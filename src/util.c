/* util.c : implémentation des utilitaires */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "util.h"

void *xmalloc(size_t n) {
    void *p = calloc(1, n ? n : 1);          /* calloc => tout est initialisé à 0/NULL */
    if (!p) { fprintf(stderr, "Erreur: mémoire insuffisante\n"); exit(1); }
    return p;
}

char *xstrndup(const char *s, size_t n) {
    char *r = xmalloc(n + 1);
    memcpy(r, s, n);
    r[n] = '\0';
    return r;
}

char *xstrdup(const char *s) { return xstrndup(s, strlen(s)); }

/* Comme sprintf, mais calcule la taille nécessaire puis alloue la chaîne. */
char *xsprintf(const char *fmt, ...) {
    va_list ap, ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);     /* 1er passage : on mesure */
    va_end(ap);
    char *buf = xmalloc((size_t)n + 1);
    vsnprintf(buf, (size_t)n + 1, fmt, ap2); /* 2e passage : on écrit   */
    va_end(ap2);
    return buf;
}

/* Erreur fatale (lexicale, syntaxique, de portée ou de type). */
void fatal(int line, const char *fmt, ...) {
    va_list ap;
    fprintf(stderr, "\nErreur");
    if (line > 0) fprintf(stderr, " (ligne %d)", line);
    fprintf(stderr, " : ");
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fprintf(stderr, "\n");
    exit(1);
}
