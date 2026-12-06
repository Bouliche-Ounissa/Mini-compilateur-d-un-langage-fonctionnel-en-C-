/* lexer.c : l'analyseur lexical ("scanner").
   Il lit le programme caractère par caractère et regroupe les caractères
   en unités ayant un sens (tokens) : un nombre, un mot-clé, un symbole... */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "lexer.h"
#include "util.h"

/* Table des mots réservés du langage. */
static const struct { const char *word; TokKind kind; } KEYWORDS[] = {
    {"let", T_LET}, {"rec", T_REC}, {"in", T_IN}, {"if", T_IF},
    {"then", T_THEN}, {"else", T_ELSE}, {"fun", T_FUN},
    {"true", T_TRUE}, {"false", T_FALSE},
    {"int", T_TINT}, {"float", T_TFLOAT}, {"bool", T_TBOOL},
    {NULL, T_EOF}
};

/* Ajoute un token au tableau dynamique (on double la capacité si plein). */
static void push(Token **t, int *n, int *cap, TokKind k, char *text, int line) {
    if (*n >= *cap) { *cap *= 2; *t = realloc(*t, (size_t)*cap * sizeof(Token)); }
    (*t)[*n].kind = k;
    (*t)[*n].text = text;
    (*t)[*n].line = line;
    (*n)++;
}

Token *tokenize(const char *src, int *count) {
    int cap = 64, n = 0, line = 1;
    Token *toks = xmalloc((size_t)cap * sizeof(Token));
    const char *p = src;                      /* p = caractère courant */

    while (*p) {
        /* --- espaces et retours à la ligne : ignorés --- */
        if (*p == '\n') { line++; p++; continue; }
        if (isspace((unsigned char)*p)) { p++; continue; }

        /* --- commentaires de la forme (* ... *) --- */
        if (p[0] == '(' && p[1] == '*') {
            int start = line;
            p += 2;
            while (*p && !(p[0] == '*' && p[1] == ')')) { if (*p == '\n') line++; p++; }
            if (!*p) fatal(start, "commentaire non terminé");
            p += 2;
            continue;
        }

        /* --- nombres : entier (123) ou flottant (3.14) --- */
        if (isdigit((unsigned char)*p)) {
            const char *s = p;
            while (isdigit((unsigned char)*p)) p++;
            if (*p == '.' && isdigit((unsigned char)p[1])) {   /* partie décimale */
                p++;
                while (isdigit((unsigned char)*p)) p++;
                push(&toks, &n, &cap, T_FLOAT, xstrndup(s, (size_t)(p - s)), line);
            } else {
                push(&toks, &n, &cap, T_INT, xstrndup(s, (size_t)(p - s)), line);
            }
            continue;
        }

        /* --- identifiants et mots-clés --- */
        if (isalpha((unsigned char)*p) || *p == '_') {
            const char *s = p;
            while (isalnum((unsigned char)*p) || *p == '_' || *p == '\'') p++;
            char *text = xstrndup(s, (size_t)(p - s));
            TokKind k = T_IDENT;                       /* par défaut : identifiant */
            for (int i = 0; KEYWORDS[i].word; i++)     /* est-ce un mot réservé ?  */
                if (strcmp(text, KEYWORDS[i].word) == 0) { k = KEYWORDS[i].kind; break; }
            push(&toks, &n, &cap, k, text, line);
            continue;
        }

        /* --- symboles (on regarde 2 caractères pour -> <= >= == !=) --- */
        switch (*p) {
        case '(': push(&toks,&n,&cap,T_LPAREN,xstrdup("("),line); p++; break;
        case ')': push(&toks,&n,&cap,T_RPAREN,xstrdup(")"),line); p++; break;
        case ':': push(&toks,&n,&cap,T_COLON, xstrdup(":"),line); p++; break;
        case ';': push(&toks,&n,&cap,T_SEMI,  xstrdup(";"),line); p++; break;
        case '+': push(&toks,&n,&cap,T_PLUS,  xstrdup("+"),line); p++; break;
        case '*': push(&toks,&n,&cap,T_STAR,  xstrdup("*"),line); p++; break;
        case '/': push(&toks,&n,&cap,T_SLASH, xstrdup("/"),line); p++; break;
        case '-':
            if (p[1] == '>') { push(&toks,&n,&cap,T_ARROW,xstrdup("->"),line); p += 2; }
            else             { push(&toks,&n,&cap,T_MINUS,xstrdup("-"), line); p++; }
            break;
        case '=':
            if (p[1] == '=') { push(&toks,&n,&cap,T_EQEQ,xstrdup("=="),line); p += 2; }
            else             { push(&toks,&n,&cap,T_EQ,  xstrdup("="), line); p++; }
            break;
        case '<':
            if (p[1] == '=') { push(&toks,&n,&cap,T_LE,xstrdup("<="),line); p += 2; }
            else             { push(&toks,&n,&cap,T_LT,xstrdup("<"), line); p++; }
            break;
        case '>':
            if (p[1] == '=') { push(&toks,&n,&cap,T_GE,xstrdup(">="),line); p += 2; }
            else             { push(&toks,&n,&cap,T_GT,xstrdup(">"), line); p++; }
            break;
        case '!':
            if (p[1] == '=') { push(&toks,&n,&cap,T_NEQ,xstrdup("!="),line); p += 2; }
            else fatal(line, "caractère '!' isolé (vouliez-vous écrire '!=' ?)");
            break;
        default:
            fatal(line, "caractère inattendu '%c'", *p);
        }
    }
    push(&toks, &n, &cap, T_EOF, xstrdup("fin de fichier"), line);
    *count = n;
    return toks;
}
