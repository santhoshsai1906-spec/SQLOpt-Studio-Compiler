#ifndef LOGICAL_PLAN_H
#define LOGICAL_PLAN_H
#include "ast.h"
void logical_plan_print(const Query *q);
void logical_plan_print_optimized(const Query *q);
#endif
