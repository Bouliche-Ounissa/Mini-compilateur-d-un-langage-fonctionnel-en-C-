/* ast.c : constructeurs de types/expressions + affichage de l'AST. */
#include <stdlib.h>
#include "ast.h"
#include "util.h"

/* ---------------- Types ---------------- */
static int next_tvar = 0;                 /* compteur de variables de type */

/* int, float, bool : un seul exemplaire chacun (singletons), donc deux types
   "int" sont toujours le même pointeur : comparaison facile. */
Type *ty_int(void)   { static Type t = { .kind = TY_INT }; return &t; }
Type *ty_float(void) { static Type t = { .kind = TY_FLOAT }; return &t; }
Type *ty_bool(void)  { static Type t = { .kind = TY_BOOL }; return &t; }

Type *ty_fun(Type *from, Type *to) {
    Type *t = xmalloc(sizeof(Type));
    t->kind = TY_FUN; t->from = from; t->to = to;
    return t;
}

Type *ty_fresh(void) {                    /* "je ne connais pas encore ce type" */
    Type *t = xmalloc(sizeof(Type));
    t->kind = TY_VAR; t->ref = NULL; t->id = next_tvar++;
    return t;
}

/* Si t est une variable déjà résolue (ref != NULL), on suit la chaîne jusqu'au
   vrai type. */
Type *ty_prune(Type *t) {
    while (t->kind == TY_VAR && t->ref) t = t->ref;
    return t;
}

char *ty_to_string(Type *t) {
    t = ty_prune(t);
    switch (t->kind) {
    case TY_INT:   return xstrdup("int");
    case TY_FLOAT: return xstrdup("float");
    case TY_BOOL:  return xstrdup("bool");
    case TY_VAR:   return xsprintf("'t%d", t->id);
    case TY_FUN: {
        char *l = ty_to_string(t->from), *r = ty_to_string(t->to);
        /* (int -> int) -> int : parenthèses si le paramètre est lui-même une fonction */
        if (ty_prune(t->from)->kind == TY_FUN) return xsprintf("(%s) -> %s", l, r);
        return xsprintf("%s -> %s", l, r);
    }
    }
    return xstrdup("?");
}

/* ---------------- Expressions ---------------- */
Expr *mk_expr(ExprKind kind, int line) {
    Expr *e = xmalloc(sizeof(Expr));
    e->kind = kind; e->line = line;
    return e;
}

const char *binop_str(BinOp op) {
    static const char *names[] = { "+", "-", "*", "/", "<", ">", "<=", ">=", "==", "!=" };
    return names[op];
}

/* ---------------- Affichage de l'AST ----------------
   On dessine l'arbre avec des caractères ├── └── │.
   `prefix` = indentation héritée ; `last` = ce nœud est-il le dernier enfant ?
   `role`   = étiquette du lien (ex: "condition: "). */
static void line_out(FILE *f, const char *prefix, int last, const char *role, const char *label) {
    fprintf(f, "%s%s%s%s\n", prefix, last ? "└── " : "├── ", role, label);
}

static void pe(FILE *f, Expr *e, const char *prefix, int last, const char *role) {
    /* préfixe des enfants : on continue la barre verticale si ce n'est pas le dernier */
    char *cp = xsprintf("%s%s", prefix, last ? "    " : "│   ");
    switch (e->kind) {
    case E_INT:   line_out(f, prefix, last, role, xsprintf("Int(%s)", e->name)); break;
    case E_FLOAT: line_out(f, prefix, last, role, xsprintf("Float(%s)", e->name)); break;
    case E_BOOL:  line_out(f, prefix, last, role, xsprintf("Bool(%s)", e->bval ? "true" : "false")); break;
    case E_VAR:   line_out(f, prefix, last, role, xsprintf("Var(%s)", e->name)); break;
    case E_BINOP:
        line_out(f, prefix, last, role, xsprintf("BinOp(%s)", binop_str(e->op)));
        pe(f, e->a, cp, 0, "gauche : ");
        pe(f, e->b, cp, 1, "droite : ");
        break;
    case E_IF:
        line_out(f, prefix, last, role, xstrdup("If"));
        pe(f, e->a, cp, 0, "condition : ");
        pe(f, e->b, cp, 0, "then : ");
        pe(f, e->c, cp, 1, "else : ");
        break;
    case E_FUN:
        line_out(f, prefix, last, role, xsprintf("Fun(param=%s)", e->name));
        pe(f, e->a, cp, 1, "corps : ");
        break;
    case E_LET:
        line_out(f, prefix, last, role, e->annot
                 ? xsprintf("LetIn(%s : %s)", e->name, ty_to_string(e->annot))
                 : xsprintf("LetIn(%s)", e->name));
        pe(f, e->a, cp, 0, "valeur : ");
        pe(f, e->b, cp, 1, "corps : ");
        break;
    case E_APP:
        line_out(f, prefix, last, role, xstrdup("App"));
        pe(f, e->a, cp, 0, "fonction : ");
        pe(f, e->b, cp, 1, "argument : ");
        break;
    }
}

void print_ast(FILE *f, Program *p) {
    fprintf(f, "Programme\n");
    for (int i = 0; i < p->n; i++) {
        Decl *d = p->decls[i];
        int last = (i == p->n - 1);
        char *label;
        switch (d->kind) {
        case DECL_LET:
            label = d->annot ? xsprintf("Decl Let %s : %s", d->name, ty_to_string(d->annot))
                             : xsprintf("Decl Let %s", d->name);
            break;
        case DECL_REC:
            label = xsprintf("Decl LetRec %s (%s : %s) : %s", d->name, d->param,
                             ty_to_string(d->ptype), ty_to_string(d->ret));
            break;
        default: label = xstrdup("Decl Expr"); break;
        }
        line_out(f, "", last, "", label);
        pe(f, d->expr, last ? "    " : "│   ", 1, d->kind == DECL_REC ? "corps : " : "");
    }
}
