/* codegen.c : GÉNÉRATION DU CODE À TROIS ADRESSES (TAC).
   Chaque instruction a au plus 3 "adresses" (variables/constantes), ex :  t1 = a + b
   Les expressions complexes sont décomposées avec des variables temporaires t1, t2...
   Principe : gen_expr(e) émet les instructions de e et RETOURNE le nom de la variable
   (ou constante) qui contient son résultat. */
#include <stdlib.h>
#include <string.h>
#include "codegen.h"
#include "sema.h"
#include "util.h"

typedef enum {
    I_ASSIGN,   /* res = a                  */
    I_BIN,      /* res = a op b             */
    I_LABEL,    /* res:                     */
    I_GOTO,     /* goto res                 */
    I_IFFALSE,  /* ifFalse a goto res       */
    I_PARAM,    /* param a                  */
    I_CALL,     /* res = call a, 1          */
    I_RETURN,   /* return a                 */
    I_CLOSURE,  /* res = closure a [b]      */
    I_PRINT,    /* print a                  */
    I_COMMENT   /* ; res                    */
} IKind;

typedef struct { IKind kind; char *res, *a, *b, *op; } Instr;

typedef struct {            /* une fonction = une liste d'instructions */
    char  *name, *param, *caps;
    Instr *code; int n, cap;
    int    ntemp;           /* compteur de temporaires (propre à chaque fonction) */
} Function;

static Function **funcs; static int nfuncs, funcs_cap;
static Function *cur;       /* fonction dans laquelle on émet actuellement */
static int nlabel = 0;      /* compteur de labels (global au programme)    */

/* ---------- outils ---------- */
static Function *add_function(const char *name, const char *param, const char *caps) {
    Function *f = xmalloc(sizeof(Function));
    f->name = xstrdup(name); f->param = param ? xstrdup(param) : NULL; f->caps = xstrdup(caps);
    if (nfuncs >= funcs_cap) { funcs_cap = funcs_cap ? funcs_cap * 2 : 8; funcs = realloc(funcs, (size_t)funcs_cap * sizeof(Function *)); }
    funcs[nfuncs++] = f;
    return f;
}

static void emit(IKind k, char *res, char *a, char *op, char *b) {
    if (cur->n >= cur->cap) { cur->cap = cur->cap ? cur->cap * 2 : 16; cur->code = realloc(cur->code, (size_t)cur->cap * sizeof(Instr)); }
    Instr *i = &cur->code[cur->n++];
    i->kind = k; i->res = res; i->a = a; i->op = op; i->b = b;
}

static char *new_temp(void)  { return xsprintf("t%d", ++cur->ntemp); }
static char *new_label(void) { return xsprintf("L%d", ++nlabel); }

/* "[x, y]" : liste des variables capturées par une fonction anonyme */
static char *caps_string(FunInfo *f) {
    char *s = xstrdup("[");
    for (int i = 0; i < f->ncaps; i++)
        s = xsprintf("%s%s%s", s, i ? ", " : "", f->caps[i]->tac_name);
    return xsprintf("%s]", s);
}

/* ---------- génération pour les expressions ---------- */
static char *gen_expr(Expr *e) {
    switch (e->kind) {

    /* Constantes et variables : aucune instruction, on retourne directement leur nom. */
    case E_INT: case E_FLOAT: return e->name;
    case E_BOOL:              return e->bval ? "true" : "false";
    case E_VAR:               return e->sym->tac_name;

    /* ETAPE 6 : opérations binaires.  a + b * c  ->  t1 = b * c ; t2 = a + t1 */
    case E_BINOP: {
        char *l = gen_expr(e->a);
        char *r = gen_expr(e->b);
        char *t = new_temp();
        char *op = xstrdup(binop_str(e->op));
        /* sur des flottants, les opérateurs arithmétiques sont notés +. -. *. /. */
        if (e->op <= OP_DIV && ty_prune(e->a->type)->kind == TY_FLOAT) op = xsprintf("%s.", op);
        emit(I_BIN, t, l, op, r);
        return t;
    }

    /* ETAPE 6 : if c then a else b  ->  tests + sauts (labels) */
    case E_IF: {
        char *c = gen_expr(e->a);
        char *t = new_temp();                       /* contiendra le résultat du if */
        char *l_else = new_label(), *l_end = new_label();
        emit(I_IFFALSE, l_else, c, NULL, NULL);     /* condition fausse -> branche else */
        emit(I_ASSIGN, t, gen_expr(e->b), NULL, NULL);   /* branche then */
        emit(I_GOTO, l_end, NULL, NULL, NULL);           /* saute le else */
        emit(I_LABEL, l_else, NULL, NULL, NULL);
        emit(I_ASSIGN, t, gen_expr(e->c), NULL, NULL);   /* branche else */
        emit(I_LABEL, l_end, NULL, NULL, NULL);
        return t;
    }

    /* ETAPE 6 : let x = v in corps  ->  x = v ; (code du corps) */
    case E_LET: {
        char *v = gen_expr(e->a);
        emit(I_ASSIGN, e->sym->tac_name, v, NULL, NULL);
        return gen_expr(e->b);
    }

    /* ETAPE 7 : fonction anonyme  fun x -> corps
       Le corps est compilé dans une NOUVELLE fonction (__lambdaN) ; à l'endroit où
       l'expression apparaît, on crée une "fermeture" (closure) = la fonction + les
       variables extérieures qu'elle utilise. */
    case E_FUN: {
        FunInfo *fi = e->fun;
        char *caps = caps_string(fi);
        Function *f = add_function(fi->name, e->sym->tac_name, caps);
        Function *saved = cur;
        cur = f;                                    /* on écrit dans la nouvelle fonction */
        char *r = gen_expr(e->a);
        emit(I_RETURN, NULL, r, NULL, NULL);
        cur = saved;                                /* retour à la fonction d'origine */
        char *t = new_temp();
        emit(I_CLOSURE, t, fi->name, NULL, caps);
        return t;
    }

    /* ETAPE 8 : application  f a  ->  param a ; t = call f, 1
       Une application a UN seul argument ; f a b = (f a) b donne deux appels successifs. */
    case E_APP: {
        char *fn  = gen_expr(e->a);                 /* la fonction (nom ou fermeture) */
        char *arg = gen_expr(e->b);                 /* l'argument                      */
        emit(I_PARAM, NULL, arg, NULL, NULL);
        char *t = new_temp();
        emit(I_CALL, t, fn, NULL, NULL);
        return t;
    }
    }
    return NULL;
}

/* ---------- génération pour le programme ---------- */
void generate_code(Program *p) {
    cur = add_function("main", NULL, "");           /* funcs[0] = le programme principal */
    Function *main_fn = cur;

    for (int i = 0; i < p->n; i++) {
        Decl *d = p->decls[i];
        switch (d->kind) {
        case DECL_LET: {
            emit(I_COMMENT, xsprintf("déclaration : let %s (ligne %d)", d->name, d->line), NULL, NULL, NULL);
            char *v = gen_expr(d->expr);
            emit(I_ASSIGN, d->sym->tac_name, v, NULL, NULL);
            break;
        }
        /* ETAPE 9 : fonction récursive (ex. fact). Elle devient une fonction à part ;
           l'appel récursif fact(n-1) est un simple "call fact" comme les autres. */
        case DECL_REC: {
            emit(I_COMMENT, xsprintf("fonction récursive %s définie ci-dessus (ligne %d)", d->name, d->line), NULL, NULL, NULL);
            Function *f = add_function(d->name, d->psym->tac_name, "[]");
            cur = f;
            char *r = gen_expr(d->expr);
            emit(I_RETURN, NULL, r, NULL, NULL);
            cur = main_fn;
            break;
        }
        case DECL_EXPR: {
            emit(I_COMMENT, xsprintf("expression (ligne %d)", d->line), NULL, NULL, NULL);
            emit(I_PRINT, NULL, gen_expr(d->expr), NULL, NULL);
            break;
        }
        }
    }
}

/* ---------- écriture du code ---------- */
static void print_instr(FILE *f, Instr *i) {
    switch (i->kind) {
    case I_ASSIGN:  fprintf(f, "    %s = %s\n", i->res, i->a); break;
    case I_BIN:     fprintf(f, "    %s = %s %s %s\n", i->res, i->a, i->op, i->b); break;
    case I_LABEL:   fprintf(f, "  %s:\n", i->res); break;
    case I_GOTO:    fprintf(f, "    goto %s\n", i->res); break;
    case I_IFFALSE: fprintf(f, "    ifFalse %s goto %s\n", i->a, i->res); break;
    case I_PARAM:   fprintf(f, "    param %s\n", i->a); break;
    case I_CALL:    fprintf(f, "    %s = call %s, 1\n", i->res, i->a); break;
    case I_RETURN:  fprintf(f, "    return %s\n", i->a); break;
    case I_CLOSURE: fprintf(f, "    %s = closure %s %s\n", i->res, i->a, i->b); break;
    case I_PRINT:   fprintf(f, "    print %s\n", i->a); break;
    case I_COMMENT: fprintf(f, "    ; %s\n", i->res); break;
    }
}

void write_tac(FILE *f) {
    fprintf(f, "; ===== Code à trois adresses (code intermédiaire) =====\n\n");
    /* d'abord les fonctions (lambdas et récursives), puis le programme principal */
    for (int k = 1; k <= nfuncs; k++) {
        Function *fn = funcs[k % nfuncs];           /* k = nfuncs  ->  funcs[0] = main */
        if (k == nfuncs) fprintf(f, "main:\n");
        else fprintf(f, "function %s(%s)  ; captures: %s\n", fn->name, fn->param, fn->caps);
        for (int i = 0; i < fn->n; i++) print_instr(f, &fn->code[i]);
        fprintf(f, "end %s\n\n", fn->name);
    }
}
