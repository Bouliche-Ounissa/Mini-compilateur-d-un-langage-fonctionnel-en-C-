/* parser.c : analyseur syntaxique DESCENDANT RÉCURSIF.
   Principe : à chaque règle de la grammaire correspond UNE fonction C.
   Les priorités des opérateurs viennent de l'imbrication des règles :
       Expr > Comparaison > Addition > Multiplication > Application > Atome
   (plus on descend, plus l'opérateur est prioritaire). */
#include <stdlib.h>
#include "parser.h"
#include "util.h"

static Token *toks;   /* tableau de tokens                    */
static int    pos;    /* indice du token courant              */

/* ---------- outils de navigation dans les tokens ---------- */
static Token *peek(void)  { return &toks[pos]; }               /* regarde sans consommer */
static Token *advance(void) {                                  /* consomme le token      */
    Token *t = &toks[pos];
    if (t->kind != T_EOF) pos++;                               /* ne dépasse jamais EOF  */
    return t;
}
static int check(TokKind k) { return peek()->kind == k; }
static int match(TokKind k) { if (check(k)) { advance(); return 1; } return 0; }

/* Consomme un token d'un type précis, sinon erreur de syntaxe. */
static Token *expect(TokKind k, const char *what) {
    if (!check(k))
        fatal(peek()->line, "erreur de syntaxe : %s attendu, mais '%s' trouvé", what, peek()->text);
    return advance();
}

/* Type ::= "int" | "float" | "bool" */
static Type *parse_type(void) {
    Token *t = advance();
    switch (t->kind) {
    case T_TINT:   return ty_int();
    case T_TFLOAT: return ty_float();
    case T_TBOOL:  return ty_bool();
    default: fatal(t->line, "type attendu (int, float ou bool), mais '%s' trouvé", t->text);
    }
    return NULL;
}

static Expr *parse_expr(void);   /* déclaration anticipée (récursion mutuelle) */

/* Atom ::= INT | FLOAT | "true" | "false" | IDENT | "(" Expr ")" */
static Expr *parse_atom(void) {
    Token *t = peek();
    Expr *e;
    switch (t->kind) {
    case T_INT:   advance(); e = mk_expr(E_INT, t->line);   e->name = t->text; return e;
    case T_FLOAT: advance(); e = mk_expr(E_FLOAT, t->line); e->name = t->text; return e;
    case T_TRUE:  advance(); e = mk_expr(E_BOOL, t->line);  e->bval = 1; return e;
    case T_FALSE: advance(); e = mk_expr(E_BOOL, t->line);  e->bval = 0; return e;
    case T_IDENT: advance(); e = mk_expr(E_VAR, t->line);   e->name = t->text; return e;
    case T_LPAREN:
        advance();
        e = parse_expr();                 /* une expression complète entre parenthèses */
        expect(T_RPAREN, "')'");
        return e;
    default:
        fatal(t->line, "expression attendue, mais '%s' trouvé", t->text);
    }
    return NULL;
}

/* Un token peut-il commencer un Atom ? (sert à savoir si l'application continue) */
static int starts_atom(TokKind k) {
    return k == T_INT || k == T_FLOAT || k == T_TRUE || k == T_FALSE ||
           k == T_IDENT || k == T_LPAREN;
}

/* Application ::= Application Atom | Atom
   La règle est récursive À GAUCHE : un descendant récursif ne peut pas l'écrire
   telle quelle (boucle infinie). On la transforme en itération :
       Application ::= Atom Atom*      avec associativité à GAUCHE :
       f a b  =  (f a) b                                             */
static Expr *parse_application(void) {
    Expr *left = parse_atom();
    while (starts_atom(peek()->kind)) {
        Expr *arg = parse_atom();
        Expr *app = mk_expr(E_APP, arg->line);
        app->a = left;                    /* fonction  */
        app->b = arg;                     /* argument  */
        left = app;                       /* le résultat devient la fonction suivante */
    }
    return left;
}

/* Multiplication ::= Application (("*" | "/") Application)*   (gauche -> droite) */
static Expr *parse_mul(void) {
    Expr *left = parse_application();
    while (check(T_STAR) || check(T_SLASH)) {
        Token *op = advance();
        Expr *e = mk_expr(E_BINOP, op->line);
        e->op = (op->kind == T_STAR) ? OP_MUL : OP_DIV;
        e->a = left;
        e->b = parse_application();
        left = e;
    }
    return left;
}

/* Addition ::= Multiplication (("+" | "-") Multiplication)* */
static Expr *parse_add(void) {
    Expr *left = parse_mul();
    while (check(T_PLUS) || check(T_MINUS)) {
        Token *op = advance();
        Expr *e = mk_expr(E_BINOP, op->line);
        e->op = (op->kind == T_PLUS) ? OP_ADD : OP_SUB;
        e->a = left;
        e->b = parse_mul();
        left = e;
    }
    return left;
}

/* Comparaison ::= Addition (( "<" | ">" | "<=" | ">=" | "==" | "!=" ) Addition)?
   Le "?" : au plus UNE comparaison (a < b < c est donc refusé). */
static Expr *parse_comparison(void) {
    Expr *left = parse_add();
    BinOp op;
    switch (peek()->kind) {
    case T_LT:   op = OP_LT; break;
    case T_GT:   op = OP_GT; break;
    case T_LE:   op = OP_LE; break;
    case T_GE:   op = OP_GE; break;
    case T_EQEQ: op = OP_EQ; break;
    case T_NEQ:  op = OP_NE; break;
    default: return left;                 /* pas de comparaison */
    }
    Token *t = advance();
    Expr *e = mk_expr(E_BINOP, t->line);
    e->op = op; e->a = left; e->b = parse_add();
    return e;
}

/* IfExpr ::= "if" Expr "then" Expr "else" Expr */
static Expr *parse_if(void) {
    Token *t = expect(T_IF, "'if'");
    Expr *e = mk_expr(E_IF, t->line);
    e->a = parse_expr();
    expect(T_THEN, "'then'");
    e->b = parse_expr();
    expect(T_ELSE, "'else'");
    e->c = parse_expr();
    return e;
}

/* FunExpr ::= "fun" IDENT "->" Expr */
static Expr *parse_fun(void) {
    Token *t = expect(T_FUN, "'fun'");
    Expr *e = mk_expr(E_FUN, t->line);
    e->name = expect(T_IDENT, "un nom de paramètre")->text;
    expect(T_ARROW, "'->'");
    e->a = parse_expr();                  /* le corps s'étend le plus loin possible */
    return e;
}

/* LetInExpr ::= "let" IDENT [":" Type] "=" Expr "in" Expr */
static Expr *parse_letin(void) {
    Token *t = expect(T_LET, "'let'");
    Expr *e = mk_expr(E_LET, t->line);
    e->name = expect(T_IDENT, "un identifiant")->text;
    if (match(T_COLON)) e->annot = parse_type();
    expect(T_EQ, "'='");
    e->a = parse_expr();
    expect(T_IN, "'in'");
    e->b = parse_expr();
    return e;
}

/* Expr ::= IfExpr | FunExpr | LetInExpr | Comparaison
   Le premier token suffit à choisir la règle (grammaire LL(1)). */
static Expr *parse_expr(void) {
    switch (peek()->kind) {
    case T_IF:  return parse_if();
    case T_FUN: return parse_fun();
    case T_LET: return parse_letin();
    default:    return parse_comparison();
    }
}

/* Déclaration ::= "let" IDENT [":" Type] "=" Expr
                 | "let" "rec" IDENT "(" IDENT ":" Type ")" ":" Type "=" Expr
                 | Expr
   Difficulté : "let x = e" (déclaration) et "let x = e in e2" (expression) commencent
   pareil. On lit "let x = e" puis on regarde : si le token suivant est "in", c'était
   une expression let-in. */
static Decl *parse_decl(void) {
    Decl *d = xmalloc(sizeof(Decl));
    d->line = peek()->line;

    if (check(T_LET) && toks[pos + 1].kind == T_REC) {          /* let rec f (x : T) : T = ... */
        advance(); advance();                                   /* "let" "rec" */
        d->kind  = DECL_REC;
        d->name  = expect(T_IDENT, "un nom de fonction")->text;
        expect(T_LPAREN, "'('");
        d->param = expect(T_IDENT, "un nom de paramètre")->text;
        expect(T_COLON, "':'");
        d->ptype = parse_type();
        expect(T_RPAREN, "')'");
        expect(T_COLON, "':' (type de retour)");
        d->ret   = parse_type();
        expect(T_EQ, "'='");
        d->expr  = parse_expr();
    } else if (check(T_LET)) {                                  /* let x [: T] = e [in e2] */
        Token *t = advance();
        char *name = expect(T_IDENT, "un identifiant")->text;
        Type *annot = NULL;
        if (match(T_COLON)) annot = parse_type();
        expect(T_EQ, "'='");
        Expr *init = parse_expr();
        if (match(T_IN)) {                                      /* c'était un let ... in ... */
            Expr *e = mk_expr(E_LET, t->line);
            e->name = name; e->annot = annot; e->a = init;
            e->b = parse_expr();
            d->kind = DECL_EXPR; d->expr = e;
        } else {
            d->kind = DECL_LET; d->name = name; d->annot = annot; d->expr = init;
        }
    } else {                                                    /* simple expression */
        d->kind = DECL_EXPR;
        d->expr = parse_expr();
    }
    while (match(T_SEMI)) ;               /* séparateurs ';' optionnels */
    return d;
}

/* Programme ::= Déclaration* */
Program *parse_program(Token *tokens) {
    toks = tokens; pos = 0;
    Program *p = xmalloc(sizeof(Program));
    int cap = 8;
    p->decls = xmalloc((size_t)cap * sizeof(Decl *));
    while (match(T_SEMI)) ;
    while (!check(T_EOF)) {
        if (p->n >= cap) { cap *= 2; p->decls = realloc(p->decls, (size_t)cap * sizeof(Decl *)); }
        p->decls[p->n++] = parse_decl();
    }
    return p;
}
