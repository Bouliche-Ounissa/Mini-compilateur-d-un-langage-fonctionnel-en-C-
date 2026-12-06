/* util.h : petites fonctions utilitaires (mémoire, chaînes, erreurs) */
#ifndef UTIL_H
#define UTIL_H
#include <stddef.h>

void *xmalloc(size_t n);                 /* malloc qui met à zéro et quitte si échec   */
char *xstrdup(const char *s);            /* copie d'une chaîne                          */
char *xstrndup(const char *s, size_t n); /* copie des n premiers caractères             */
char *xsprintf(const char *fmt, ...);    /* sprintf qui alloue la chaîne résultat       */
void  fatal(int line, const char *fmt, ...); /* affiche une erreur et arrête le programme */
#endif
