/* typecheck.h : inférence et vérification des types */
#ifndef TYPECHECK_H
#define TYPECHECK_H
#include "ast.h"
void typecheck_program(Program *p);            /* étape 4 */
void print_types(FILE *f, Program *p);         /* étape 5 */
#endif
