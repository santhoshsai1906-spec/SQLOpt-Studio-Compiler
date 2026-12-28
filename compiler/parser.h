#ifndef PARSER_H
#define PARSER_H
#include "lexer.h"
#include "ast.h"
int parse_query(Token tokens[], int count, Query *q, char *error, int error_size);
void print_query(const Query *q);
#endif
