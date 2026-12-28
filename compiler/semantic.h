#ifndef SEMANTIC_H
#define SEMANTIC_H
#include "ast.h"
int semantic_check(const Query *q, char *error, int error_size);
#endif
