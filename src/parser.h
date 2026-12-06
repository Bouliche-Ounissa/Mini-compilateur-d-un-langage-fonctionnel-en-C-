/* parser.h : analyse syntaxique (construit l'AST à partir des tokens) */
#ifndef PARSER_H
#define PARSER_H
#include "ast.h"
#include "lexer.h"
Program *parse_program(Token *tokens);
#endif
