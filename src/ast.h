/* ast.h : structures de données de tout le compilateur :
   types, symboles, arbre syntaxique abstrait (AST). */
#ifndef AST_H
#define AST_H
#include <stdio.h>

/* ===================== TYPES ===================== */
typedef enum { TY_INT, TY_FLOAT, TY_BOOL, TY_FUN, TY_VAR } TypeKind;

typedef struct Type Type;
struct Type {
    TypeKind kind;
    Type *from, *to;  /* TY_FUN : type du paramètre (from) -> type du résultat (to) */
    Type *ref;        /* TY_VAR : NULL = inconnue ; sinon pointe vers le type trouvé */
    int   id;         /* TY_VAR : numéro de la variable de type ('t0, 't1...)       */
};
Type *ty_int(void);
Type *ty_float(void);
Type *ty_bool(void);
Type *ty_fun(Type *from, Type *to);
Type *ty_fresh(void);              /* nouvelle variable de type inconnue          */
Type *ty_prune(Type *t);           /* suit les liens des variables résolues       */
char *ty_to_string(Type *t);       /* ex: "int -> int"                            */

/* ============ SYMBOLES et FONCTIONS (environnement) ============ */
typedef enum { SYM_VAR, SYM_FUNC, SYM_PARAM } SymKind;

typedef struct FunInfo FunInfo;
typedef struct Symbol Symbol;

struct Symbol {
    int      id;         /* numéro unique                                         */
    char    *name;       /* nom dans le source                                    */
    char    *tac_name;   /* nom unique utilisé dans le code 3 adresses            */
    SymKind  kind;       /* variable, fonction ou paramètre                       */
    Type    *type;       /* type (rempli/complété par l'inférence)                */
    int      is_global;  /* 1 = déclaré au niveau supérieur du programme          */
    int      owner;      /* id de la fonction (FunInfo) dans laquelle il est défini */
};

struct FunInfo {         /* une fonction du programme : main, lambda ou fonction rec */
    int       id;
    char     *name;      /* "main", "__lambda1", "fact"...                        */
    FunInfo  *parent;    /* fonction englobante                                   */
    Symbol  **caps;      /* variables capturées (fermeture)                       */
    int       ncaps;
    Type     *type;      /* type de la fonction (rempli par l'inférence)          */
};

/* ===================== EXPRESSIONS ===================== */
typedef enum { E_INT, E_FLOAT, E_BOOL, E_VAR, E_BINOP, E_IF, E_FUN, E_LET, E_APP } ExprKind;
typedef enum { OP_ADD, OP_SUB, OP_MUL, OP_DIV,            /* arithmétiques   */
               OP_LT, OP_GT, OP_LE, OP_GE, OP_EQ, OP_NE   /* comparaisons    */
} BinOp;
const char *binop_str(BinOp op);

typedef struct Expr Expr;
struct Expr {
    ExprKind kind;
    int      line;
    /* Selon `kind`, les champs utilisés sont :
       E_INT, E_FLOAT : name = texte du nombre
       E_BOOL         : bval = 0/1
       E_VAR          : name = identifiant
       E_BINOP        : op, a = gauche, b = droite
       E_IF           : a = condition, b = then, c = else
       E_FUN          : name = paramètre, a = corps
       E_LET          : name = variable, annot = type écrit (ou NULL), a = valeur, b = corps
       E_APP          : a = fonction, b = argument                      */
    char    *name;
    int      bval;
    BinOp    op;
    Expr    *a, *b, *c;
    Type    *annot;
    /* Informations ajoutées par les passes suivantes : */
    Symbol  *sym;    /* E_VAR : symbole référencé ; E_FUN/E_LET : symbole créé  */
    FunInfo *fun;    /* E_FUN : informations sur la fonction anonyme            */
    Type    *type;   /* type inféré de l'expression                             */
};
Expr *mk_expr(ExprKind kind, int line);

/* ===================== DÉCLARATIONS ===================== */
typedef enum { DECL_LET, DECL_REC, DECL_EXPR } DeclKind;

typedef struct {
    DeclKind kind;
    int      line;
    char    *name;    /* DECL_LET / DECL_REC : nom déclaré                       */
    Type    *annot;   /* DECL_LET : type annoté (ou NULL)                        */
    char    *param;   /* DECL_REC : nom du paramètre                             */
    Type    *ptype;   /* DECL_REC : type du paramètre                            */
    Type    *ret;     /* DECL_REC : type de retour                               */
    Expr    *expr;    /* valeur (LET), corps (REC) ou expression (EXPR)          */
    Symbol  *sym;     /* symbole de la variable / fonction                       */
    Symbol  *psym;    /* symbole du paramètre (REC)                              */
    FunInfo *fun;     /* informations de fonction (REC)                          */
} Decl;

typedef struct { Decl **decls; int n; } Program;

void print_ast(FILE *f, Program *p);   /* affichage arborescent de l'AST */
#endif
