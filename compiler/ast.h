
#ifndef AST_H
#define AST_H

#define MAX_COLUMNS 32
#define MAX_TABLES 8
#define MAX_CONDITIONS 32
#define MAX_NAME 128

typedef struct {
    char text[MAX_NAME];
} SelectItem;

typedef struct {
    char table[MAX_NAME];
    char alias[MAX_NAME];
    char join_type[MAX_NAME];
    char join_left[MAX_NAME];
    char join_op[8];
    char join_right[MAX_NAME];
} TableRef;

typedef struct {
    char left[MAX_NAME];
    char op[8];
    char right[MAX_NAME];
    int right_is_literal;
    char right_type[16];

    /* Original and simplified right-hand expressions */
    char original_right[MAX_NAME];
    int constant_folded;
} Condition;

typedef struct {
    SelectItem select_items[MAX_COLUMNS];
    int select_count;
    int distinct;

    TableRef tables[MAX_TABLES];
    int table_count;

    Condition conditions[MAX_CONDITIONS];
    int condition_count;

    char group_by[MAX_COLUMNS][MAX_NAME];
    int group_count;

    char order_by[MAX_COLUMNS][MAX_NAME];
    char order_dir[MAX_COLUMNS][8];
    int order_count;
} Query;

#endif
