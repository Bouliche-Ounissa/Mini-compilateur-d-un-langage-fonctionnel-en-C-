/* typecheck.c : INFÉRENCE DE TYPES par unification (principe de Hindley-Milner).
   Idée : un paramètre de fonction anonyme n'a pas de type écrit (fun x -> x + 1).
   On lui donne une variable de type inconnue 't0, puis chaque utilisation ajoute
   une contrainte (ex: x + 1 impose x : int). unify() résout ces contraintes. */
#include <stdlib.h>
#include "typecheck.h"
#include "sema.h"
#include "util.h"

/* La variable v apparaît-elle dans t ? (interdit les types infinis : 't0 = 't0 -> int) */
static int occurs(Type *v, Type *t) {
    t = ty_prune(t);
    if (t == v) return 1;
    if (t->kind == TY_FUN) return occurs(v, t->from) || occurs(v, t->to);
    return 0;
}

/* UNIFICATION : rend les types a et b identiques, ou signale une erreur. */
static void unify(Type *a, Type *b, int line, const char *ctx) {
    a = ty_prune(a); b = ty_prune(b);
    if (a == b) return;                                   /* déjà identiques */
    if (a->kind == TY_VAR) {                              /* a inconnue : a := b */
        if (occurs(a, b)) fatal(line, "type récursif infini (%s)", ctx);
        a->ref = b;
        return;
    }
    if (b->kind == TY_VAR) { unify(b, a, line, ctx); return; }   /* symétrique */
    if (a->kind != b->kind)
        fatal(line, "types incompatibles dans %s : '%s' et '%s'", ctx, ty_to_string(a), ty_to_string(b));
    if (a->kind == TY_FUN) {                              /* a1->r1  avec  a2->r2 */
        unify(a->from, b->from, line, ctx);
        unify(a->to,   b->to,   line, ctx);
    }
}

/* Calcule (et mémorise dans e->type) le type de l'expression e. */
static Type *infer(Expr *e) {
    Type *t = NULL;
    switch (e->kind) {
    case E_INT:   t = ty_int();   break;
    case E_FLOAT: t = ty_float(); break;
    case E_BOOL:  t = ty_bool();  break;

    case E_VAR:   t = e->sym->type; break;           /* type enregistré dans l'environnement */

    case E_BINOP: {
        Type *l = infer(e->a), *r = infer(e->b);
        unify(l, r, e->line, xsprintf("l'opérateur '%s'", binop_str(e->op)));  /* mêmes types */
        Type *o = ty_prune(l);
        if (o->kind == TY_VAR) { unify(o, ty_int(), e->line, "opérande numérique"); o = ty_int(); }
        int is_cmp = e->op >= OP_LT;
        int eq_op  = (e->op == OP_EQ || e->op == OP_NE);   /* == et != acceptent aussi bool */
        if (!(o->kind == TY_INT || o->kind == TY_FLOAT || (eq_op && o->kind == TY_BOOL)))
            fatal(e->line, "l'opérateur '%s' ne s'applique pas au type '%s'",
                  binop_str(e->op), ty_to_string(o));
        t = is_cmp ? ty_bool() : o;                   /* comparaison -> bool ; sinon même type */
        break;
    }
    case E_IF: {
        unify(infer(e->a), ty_bool(), e->line, "la condition du if");   /* condition : bool */
        Type *tt = infer(e->b), *te = infer(e->c);
        unify(tt, te, e->line, "les branches then/else");               /* branches égales */
        t = tt;
        break;
    }
    case E_FUN: {
        Type *body = infer(e->a);                      /* le paramètre a un type 'tN */
        t = ty_fun(e->sym->type, body);                /* type = paramètre -> corps */
        e->fun->type = t;
        break;
    }
    case E_LET: {
        unify(e->sym->type, infer(e->a), e->line,      /* annotation (ou 'tN) = valeur */
              xsprintf("la définition de '%s'", e->name));
        t = infer(e->b);
        break;
    }
    case E_APP: {                                      /* f a */
        Type *tf = infer(e->a), *ta = infer(e->b);
        Type *res = ty_fresh();                        /* type du résultat : inconnu */
        unify(tf, ty_fun(ta, res), e->line, "l'application d'une fonction");
        t = res;                                       /* f doit être de type ta -> res */
        break;
    }
    }
    e->type = t;
    return t;
}

void typecheck_program(Program *p) {
    for (int i = 0; i < p->n; i++) {
        Decl *d = p->decls[i];
        switch (d->kind) {
        case DECL_LET:
            unify(d->sym->type, infer(d->expr), d->line,
                  xsprintf("la déclaration de '%s'", d->name));
            break;
        case DECL_REC:
            /* le type de la fonction est annoté : le corps doit avoir le type de retour */
            unify(infer(d->expr), d->ret, d->line,
                  xsprintf("le corps de la fonction '%s'", d->name));
            d->fun->type = d->sym->type;
            break;
        case DECL_EXPR:
            infer(d->expr);
            break;
        }
    }
}

void print_types(FILE *f, Program *p) {
    fprintf(f, "Types des déclarations du programme :\n");
    for (int i = 0; i < p->n; i++) {
        Decl *d = p->decls[i];
        switch (d->kind) {
        case DECL_LET: fprintf(f, "  val %-8s : %s\n", d->name, ty_to_string(d->sym->type)); break;
        case DECL_REC: fprintf(f, "  val %-8s : %s   (fonction récursive)\n", d->name, ty_to_string(d->sym->type)); break;
        default:       fprintf(f, "  -  (ligne %d) : %s   (expression)\n", d->line, ty_to_string(d->expr->type)); break;
        }
    }
    fprintf(f, "\nTable des symboles avec types déduits :\n");
    fprintf(f, "%-4s %-12s %-12s %s\n", "id", "nom", "genre", "type");
    fprintf(f, "-----------------------------------------------\n");
    for (int i = 0; i < sym_count; i++) {
        Symbol *s = sym_table[i];
        const char *kind = s->kind == SYM_FUNC ? "fonction" : s->kind == SYM_PARAM ? "paramètre" : "variable";
        fprintf(f, "%-4d %-12s %-12s %s\n", s->id, s->tac_name, kind, ty_to_string(s->type));
    }
    fprintf(f, "\nFonctions (anonymes et récursives) :\n");
    for (int i = 1; i < fun_count; i++)
        fprintf(f, "  %-10s : %s\n", fun_table[i]->name, ty_to_string(fun_table[i]->type));
}
