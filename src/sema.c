/* sema.c : CONSTRUCTION DE L'ENVIRONNEMENT DES IDENTIFICATEURS.
   Cette passe parcourt l'AST et :
     - crée un Symbol pour chaque variable / paramètre / fonction déclaré(e) ;
     - relie chaque utilisation d'un identifiant (E_VAR) à son Symbol (résolution
       de portée) et signale les identifiants non déclarés ;
     - repère les variables "capturées" par les fonctions anonymes (fermetures). */
#include <stdlib.h>
#include <string.h>
#include "sema.h"
#include "util.h"

Symbol  **sym_table = NULL; int sym_count = 0;
FunInfo **fun_table = NULL; int fun_count = 0;
static int sym_cap = 0, fun_cap = 0;
static FunInfo *cur_fun;        /* fonction dont on analyse le corps actuellement */
static int lambda_count = 0;

/* ---------- Environnement = liste chaînée (pile) de symboles visibles ----------
   Étendre l'environnement = ajouter un maillon en tête. L'ancien environnement
   n'est pas modifié : quand on sort d'une portée, on "oublie" simplement le nouveau
   maillon. La recherche part de la tête => la déclaration la plus récente masque
   les anciennes (shadowing). */
typedef struct Env { Symbol *sym; struct Env *next; } Env;

static Env *env_extend(Env *e, Symbol *s) {
    Env *n = xmalloc(sizeof(Env));
    n->sym = s; n->next = e;
    return n;
}
static Symbol *env_lookup(Env *e, const char *name) {
    for (; e; e = e->next)
        if (strcmp(e->sym->name, name) == 0) return e->sym;
    return NULL;
}

/* ---------- création de fonctions et de symboles ---------- */
static FunInfo *new_fun(char *name, FunInfo *parent) {
    FunInfo *f = xmalloc(sizeof(FunInfo));
    f->id = fun_count; f->name = name; f->parent = parent;
    if (fun_count >= fun_cap) { fun_cap = fun_cap ? fun_cap * 2 : 8; fun_table = realloc(fun_table, (size_t)fun_cap * sizeof(FunInfo *)); }
    fun_table[fun_count++] = f;
    return f;
}

static Symbol *new_symbol(const char *name, SymKind kind, Type *type, int owner, int global) {
    Symbol *s = xmalloc(sizeof(Symbol));
    int same = 0;                                   /* combien de symboles ont déjà ce nom ? */
    for (int i = 0; i < sym_count; i++) if (strcmp(sym_table[i]->name, name) == 0) same++;
    s->id = sym_count; s->name = xstrdup(name); s->kind = kind; s->type = type;
    s->owner = owner; s->is_global = global;
    /* nom unique pour le code 3 adresses : x, puis x_1, x_2 en cas de masquage */
    s->tac_name = same == 0 ? xstrdup(name) : xsprintf("%s_%d", name, same);
    if (sym_count >= sym_cap) { sym_cap = sym_cap ? sym_cap * 2 : 16; sym_table = realloc(sym_table, (size_t)sym_cap * sizeof(Symbol *)); }
    sym_table[sym_count++] = s;
    return s;
}

static void add_capture(FunInfo *f, Symbol *s) {
    for (int i = 0; i < f->ncaps; i++) if (f->caps[i] == s) return;   /* déjà présent */
    f->caps = realloc(f->caps, (size_t)(f->ncaps + 1) * sizeof(Symbol *));
    f->caps[f->ncaps++] = s;
}

/* ---------- parcours des expressions ---------- */
static void resolve_expr(Expr *e, Env *env) {
    switch (e->kind) {
    case E_INT: case E_FLOAT: case E_BOOL: break;       /* constantes : rien à faire */

    case E_VAR: {                                       /* utilisation d'un identifiant */
        Symbol *s = env_lookup(env, e->name);
        if (!s) fatal(e->line, "identifiant '%s' non déclaré", e->name);
        e->sym = s;
        /* Si la variable est locale à une AUTRE fonction que celle où on est, elle est
           capturée : on l'ajoute aux captures de toutes les fonctions traversées. */
        if (!s->is_global)
            for (FunInfo *f = cur_fun; f && f->id != s->owner; f = f->parent) add_capture(f, s);
        break;
    }
    case E_BINOP: case E_APP:
        resolve_expr(e->a, env);
        resolve_expr(e->b, env);
        break;
    case E_IF:
        resolve_expr(e->a, env);
        resolve_expr(e->b, env);
        resolve_expr(e->c, env);
        break;
    case E_FUN: {                                       /* fun x -> corps */
        FunInfo *f = new_fun(xsprintf("__lambda%d", ++lambda_count), cur_fun);
        e->fun = f;
        FunInfo *saved = cur_fun;
        cur_fun = f;                                    /* on entre dans la fonction */
        Symbol *p = new_symbol(e->name, SYM_PARAM, ty_fresh(), f->id, 0);
        e->sym = p;                                     /* type du paramètre : inconnu 'tN */
        resolve_expr(e->a, env_extend(env, p));         /* le corps voit le paramètre */
        cur_fun = saved;                                /* on sort */
        break;
    }
    case E_LET: {                                       /* let x = a in b */
        resolve_expr(e->a, env);                        /* x n'est PAS visible dans a */
        Symbol *s = new_symbol(e->name, SYM_VAR, e->annot ? e->annot : ty_fresh(), cur_fun->id, 0);
        e->sym = s;
        resolve_expr(e->b, env_extend(env, s));         /* x est visible dans b       */
        break;
    }
    }
}

/* ---------- parcours du programme ---------- */
void build_environment(Program *p) {
    FunInfo *main_fun = new_fun(xstrdup("main"), NULL);  /* id 0 : le niveau supérieur */
    cur_fun = main_fun;
    Env *env = NULL;                                     /* environnement global qui grandit */

    for (int i = 0; i < p->n; i++) {
        Decl *d = p->decls[i];
        switch (d->kind) {
        case DECL_LET: {
            resolve_expr(d->expr, env);                  /* d'abord la valeur... */
            d->sym = new_symbol(d->name, SYM_VAR, d->annot ? d->annot : ty_fresh(), 0, 1);
            env = env_extend(env, d->sym);               /* ...puis le nom devient visible */
            break;
        }
        case DECL_REC: {
            /* La fonction est visible dans son propre corps (récursion) : on l'ajoute
               à l'environnement AVANT de parcourir le corps. */
            d->sym = new_symbol(d->name, SYM_FUNC, ty_fun(d->ptype, d->ret), 0, 1);
            env = env_extend(env, d->sym);
            d->fun = new_fun(d->name, main_fun);
            cur_fun = d->fun;
            d->psym = new_symbol(d->param, SYM_PARAM, d->ptype, d->fun->id, 0);
            resolve_expr(d->expr, env_extend(env, d->psym));
            cur_fun = main_fun;
            break;
        }
        case DECL_EXPR:
            resolve_expr(d->expr, env);
            break;
        }
    }
}

/* Affiche la table des symboles (le type n'est connu qu'après l'inférence). */
void print_environment(FILE *f) {
    fprintf(f, "%-4s %-12s %-12s %-22s %s\n", "id", "nom", "genre", "portée", "nom TAC");
    fprintf(f, "------------------------------------------------------------------\n");
    for (int i = 0; i < sym_count; i++) {
        Symbol *s = sym_table[i];
        const char *kind = s->kind == SYM_FUNC ? "fonction" : s->kind == SYM_PARAM ? "paramètre" : "variable";
        char *scope = s->is_global ? xstrdup("globale")
                                   : xsprintf("locale à %s", fun_table[s->owner]->name);
        fprintf(f, "%-4d %-12s %-12s %-22s %s\n", s->id, s->name, kind, scope, s->tac_name);
    }
    int any = 0;
    for (int i = 0; i < fun_count; i++) if (fun_table[i]->ncaps) any = 1;
    if (any) {
        fprintf(f, "\nVariables capturées (fermetures) :\n");
        for (int i = 0; i < fun_count; i++) {
            FunInfo *fi = fun_table[i];
            if (!fi->ncaps) continue;
            fprintf(f, "  %s capture :", fi->name);
            for (int j = 0; j < fi->ncaps; j++) fprintf(f, " %s", fi->caps[j]->tac_name);
            fprintf(f, "\n");
        }
    }
}
