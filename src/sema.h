/* sema.h : analyse sémantique (portée) = construction de l'environnement */
#ifndef SEMA_H
#define SEMA_H
#include "ast.h"

extern Symbol  **sym_table;  extern int sym_count;   /* tous les symboles   */
extern FunInfo **fun_table;  extern int fun_count;   /* toutes les fonctions */

void build_environment(Program *p);                  /* étape 3 */
void print_environment(FILE *f);                     /* affiche la table des symboles */
#endif
