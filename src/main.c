/* main.c : programme principal = enchaîne toutes les étapes du compilateur. */
#include <stdio.h>
#include <stdlib.h>
#include "util.h"
#include "lexer.h"
#include "parser.h"
#include "ast.h"
#include "sema.h"
#include "typecheck.h"
#include "codegen.h"

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "Impossible d'ouvrir '%s'\n", path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *buf = xmalloc((size_t)n + 1);
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) { fprintf(stderr, "Erreur de lecture\n"); exit(1); }
    fclose(f);
    return buf;
}

static void banner(const char *s) { printf("\n==================== %s ====================\n\n", s); }

int main(int argc, char **argv) {
    const char *in  = argc > 1 ? argv[1] : "tests/exemple.mf";
    const char *out = argc > 2 ? argv[2] : "intermediate_code.txt";

    char *src = read_file(in);
    printf("Fichier source : %s\n\n%s\n", in, src);

    /* 1. Construction de l'AST (lexer puis parser) */
    banner("1. Construction de l'AST (analyse lexicale + syntaxique)");
    int ntok;
    Token *toks = tokenize(src, &ntok);
    Program *prog = parse_program(toks);
    printf("%d tokens lus, %d déclarations construites.\n", ntok - 1, prog->n);

    /* 2. Affichage de l'AST */
    banner("2. Arbre syntaxique abstrait");
    print_ast(stdout, prog);

    /* 3. Environnement des identificateurs */
    banner("3. Environnement des identificateurs (table des symboles)");
    build_environment(prog);
    print_environment(stdout);

    /* 4 et 5. Inférence/vérification des types, puis affichage */
    banner("4-5. Inférence et vérification des types");
    typecheck_program(prog);
    print_types(stdout, prog);

    /* 6 à 9. Génération du code intermédiaire */
    banner("6-9. Code à trois adresses");
    generate_code(prog);
    write_tac(stdout);

    /* 10. Sauvegarde dans un fichier */
    FILE *f = fopen(out, "w");
    if (!f) { fprintf(stderr, "Impossible d'écrire '%s'\n", out); return 1; }
    write_tac(f);
    fclose(f);
    printf("==> Code sauvegardé dans '%s'\n", out);
    return 0;
}
