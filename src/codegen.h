/* codegen.h : génération du code intermédiaire (code à trois adresses) */
#ifndef CODEGEN_H
#define CODEGEN_H
#include "ast.h"
void generate_code(Program *p);        /* étapes 6 à 9 */
void write_tac(FILE *f);               /* écrit le code (écran ou fichier) : étape 10 */
#endif
