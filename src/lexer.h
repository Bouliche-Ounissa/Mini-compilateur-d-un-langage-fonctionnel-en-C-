/* lexer.h : analyse lexicale = transformer le texte en liste de "tokens" */
#ifndef LEXER_H
#define LEXER_H

typedef enum {
    T_INT, T_FLOAT, T_IDENT,                       /* littéraux et identifiants   */
    T_LET, T_REC, T_IN, T_IF, T_THEN, T_ELSE, T_FUN, /* mots-clés                 */
    T_TRUE, T_FALSE, T_TINT, T_TFLOAT, T_TBOOL,    /* true false int float bool   */
    T_LPAREN, T_RPAREN, T_COLON, T_EQ, T_ARROW,    /* ( ) : = ->                  */
    T_PLUS, T_MINUS, T_STAR, T_SLASH,              /* + - * /                     */
    T_LT, T_GT, T_LE, T_GE, T_EQEQ, T_NEQ,         /* < > <= >= == !=             */
    T_SEMI,                                        /* ; (séparateur optionnel)    */
    T_EOF                                          /* fin du fichier              */
} TokKind;

typedef struct {
    TokKind kind;   /* type du token                          */
    char   *text;   /* texte exact lu dans le source          */
    int     line;   /* numéro de ligne (pour les erreurs)     */
} Token;

/* Découpe `src` en tokens. Le tableau se termine par un token T_EOF.
   *count reçoit le nombre de tokens. */
Token *tokenize(const char *src, int *count);
#endif
