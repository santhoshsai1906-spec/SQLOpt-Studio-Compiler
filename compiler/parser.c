
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "parser.h"

typedef struct {
    Token *t;
    int n;
    int p;
    char *err;
    int errsz;
} Parser;

static Token *cur(Parser *p) {
    return &p->t[p->p < p->n ? p->p : p->n - 1];
}

static int is(Parser *p, const char *s) {
    return strcmp(cur(p)->value, s) == 0;
}

static int accept(Parser *p, const char *s) {
    if (is(p, s)) {
        p->p++;
        return 1;
    }
    return 0;
}

static int fail(Parser *p, const char *msg) {
    snprintf(p->err, p->errsz,
             "%s near '%s' (line %d, column %d)",
             msg, cur(p)->value, cur(p)->line, cur(p)->column);
    return 0;
}

static int expect(Parser *p, const char *s) {
    if (accept(p, s)) return 1;
    return fail(p, "Expected token");
}

static int identifier(Parser *p, char *out, size_t sz) {
    if (cur(p)->type != TOK_IDENTIFIER)
        return fail(p, "Expected identifier");

    snprintf(out, sz, "%s", cur(p)->value);
    p->p++;
    return 1;
}

static int parse_column(Parser *p, char *out, size_t sz) {
    char a[MAX_NAME];

    if (cur(p)->type == TOK_STAR) {
        snprintf(out, sz, "*");
        p->p++;
        return 1;
    }

    if (!identifier(p, a, sizeof(a))) return 0;

    if (accept(p, ".")) {
        char b[MAX_NAME];

        if (cur(p)->type == TOK_STAR) {
            p->p++;
            snprintf(out, sz, "%s.*", a);
            return 1;
        }

        if (!identifier(p, b, sizeof(b))) return 0;
        snprintf(out, sz, "%s.%s", a, b);
    } else {
        snprintf(out, sz, "%s", a);
    }

    return 1;
}

/* Parse a number or a column reference. */
static int parse_operand(Parser *p, char *out, size_t sz,
                         int *is_lit, char *lit_type) {
    if (cur(p)->type == TOK_NUMBER ||
        cur(p)->type == TOK_STRING) {
        *is_lit = 1;
        snprintf(lit_type, 16, "%s",
                 cur(p)->type == TOK_NUMBER ? "NUMBER" : "STRING");
        snprintf(out, sz, "%s", cur(p)->value);
        p->p++;
        return 1;
    }

    *is_lit = 0;
    snprintf(lit_type, 16, "IDENTIFIER");
    return parse_column(p, out, sz);
}

/*
 * Parse simple arithmetic involving numeric literals.
 * Examples: 4 + 4, 10 - 2, 3 * 5, 8 / 2.
 * Store the expression as text for the optimizer.
 */
static int parse_right_expression(Parser *p, char *out, size_t sz,
                                  int *is_lit, char *lit_type) {
    if (cur(p)->type != TOK_NUMBER &&
        cur(p)->type != TOK_STRING &&
        cur(p)->type != TOK_IDENTIFIER)
        return fail(p, "Expected condition value");

    if (cur(p)->type == TOK_IDENTIFIER) {
        if (!parse_column(p, out, sz)) return 0;
        *is_lit = 0;
        snprintf(lit_type, 16, "IDENTIFIER");
        return 1;
    }

    if (cur(p)->type == TOK_STRING) {
        snprintf(out, sz, "%s", cur(p)->value);
        p->p++;
        *is_lit = 1;
        snprintf(lit_type, 16, "STRING");
        return 1;
    }

    snprintf(out, sz, "%s", cur(p)->value);
    p->p++;
    *is_lit = 1;
    snprintf(lit_type, 16, "NUMBER");

    while (cur(p)->type == TOK_OPERATOR &&
           (strcmp(cur(p)->value, "+") == 0 ||
            strcmp(cur(p)->value, "-") == 0 ||
            strcmp(cur(p)->value, "*") == 0 ||
            strcmp(cur(p)->value, "/") == 0)) {
        char op[8];
        char number[MAX_NAME];

        snprintf(op, sizeof(op), "%s", cur(p)->value);
        p->p++;

        if (cur(p)->type != TOK_NUMBER)
            return fail(p, "Expected number after arithmetic operator");

        snprintf(number, sizeof(number), "%s", cur(p)->value);
        p->p++;

        size_t used = strlen(out);
        if (used + strlen(op) + strlen(number) + 1 >= sz)
            return fail(p, "Arithmetic expression too long");

        snprintf(out + used, sz - used, "%s%s", op, number);
    }

    return 1;
}

static int parse_condition(Parser *p, Condition *c) {
    char type[16];

    if (!parse_column(p, c->left, sizeof(c->left))) return 0;

    if (cur(p)->type != TOK_OPERATOR ||
        strcmp(cur(p)->value, "+") == 0 ||
        strcmp(cur(p)->value, "-") == 0 ||
        strcmp(cur(p)->value, "*") == 0 ||
        strcmp(cur(p)->value, "/") == 0)
        return fail(p, "Expected comparison operator");

    snprintf(c->op, sizeof(c->op), "%s", cur(p)->value);
    p->p++;

    if (!parse_right_expression(p, c->right, sizeof(c->right),
                                &c->right_is_literal, type))
        return 0;

    snprintf(c->right_type, sizeof(c->right_type), "%s", type);
    snprintf(c->original_right, sizeof(c->original_right), "%s",
             c->right);
    c->constant_folded = 0;

    return 1;
}

static int parse_conditions(Parser *p, Query *q) {
    do {
        if (q->condition_count >= MAX_CONDITIONS)
            return fail(p, "Too many conditions");

        if (!parse_condition(p, &q->conditions[q->condition_count++]))
            return 0;

        if (!accept(p, "AND")) break;
    } while (1);

    return 1;
}

int parse_query(Token tokens[], int count, Query *q,
                char *error, int error_size) {
    memset(q, 0, sizeof(*q));
    Parser p = {tokens, count, 0, error, error_size};

    if (!expect(&p, "SELECT")) return 0;
    q->distinct = accept(&p, "DISTINCT");

    do {
        if (q->select_count >= MAX_COLUMNS)
            return fail(&p, "Too many selected columns");

        char item[MAX_NAME];

        if (cur(&p)->type == TOK_KEYWORD &&
            (is(&p, "COUNT") || is(&p, "SUM") || is(&p, "AVG") ||
             is(&p, "MIN") || is(&p, "MAX"))) {
            char fn[MAX_NAME];
            snprintf(fn, sizeof(fn), "%s", cur(&p)->value);
            p.p++;

            if (!expect(&p, "(")) return 0;

            char arg[MAX_NAME];
            if (!parse_column(&p, arg, sizeof(arg))) return 0;
            if (!expect(&p, ")")) return 0;

            snprintf(item, sizeof(item), "%s(%s)", fn, arg);
        } else if (!parse_column(&p, item, sizeof(item))) {
            return 0;
        }

        snprintf(q->select_items[q->select_count++].text,
                 MAX_NAME, "%s", item);
    } while (accept(&p, ","));

    if (!expect(&p, "FROM")) return 0;
    if (q->table_count >= MAX_TABLES)
        return fail(&p, "Too many tables");

    TableRef *t = &q->tables[q->table_count++];
    if (!identifier(&p, t->table, sizeof(t->table))) return 0;

    memcpy(t->alias, t->table, strlen(t->table) + 1);
    snprintf(t->join_type, sizeof(t->join_type), "BASE");

    if (accept(&p, "AS")) {
        if (!identifier(&p, t->alias, sizeof(t->alias))) return 0;
    } else if (cur(&p)->type == TOK_IDENTIFIER) {
        snprintf(t->alias, sizeof(t->alias), "%s", cur(&p)->value);
        p.p++;
    }

    while (is(&p, "JOIN") || is(&p, "INNER") ||
           is(&p, "LEFT") || is(&p, "RIGHT")) {
        char jt[16] = "INNER";

        if (accept(&p, "LEFT")) snprintf(jt, sizeof(jt), "LEFT");
        else if (accept(&p, "RIGHT")) snprintf(jt, sizeof(jt), "RIGHT");
        else if (accept(&p, "INNER")) snprintf(jt, sizeof(jt), "INNER");

        if (!expect(&p, "JOIN")) return 0;
        if (q->table_count >= MAX_TABLES)
            return fail(&p, "Too many tables");

        t = &q->tables[q->table_count++];
        snprintf(t->join_type, sizeof(t->join_type), "%s", jt);

        if (!identifier(&p, t->table, sizeof(t->table))) return 0;

        memcpy(t->alias, t->table, strlen(t->table) + 1);

        if (accept(&p, "AS")) {
            if (!identifier(&p, t->alias, sizeof(t->alias))) return 0;
        } else if (cur(&p)->type == TOK_IDENTIFIER) {
            snprintf(t->alias, sizeof(t->alias), "%s", cur(&p)->value);
            p.p++;
        }

        if (!expect(&p, "ON")) return 0;

        Condition jc;
        memset(&jc, 0, sizeof(jc));

        if (!parse_condition(&p, &jc)) return 0;

        snprintf(t->join_left, sizeof(t->join_left), "%s", jc.left);
        snprintf(t->join_op, sizeof(t->join_op), "%s", jc.op);
        snprintf(t->join_right, sizeof(t->join_right), "%s", jc.right);
    }

    if (accept(&p, "WHERE"))
        if (!parse_conditions(&p, q)) return 0;

    if (accept(&p, "GROUP")) {
        if (!expect(&p, "BY")) return 0;

        do {
            if (q->group_count >= MAX_COLUMNS)
                return fail(&p, "Too many GROUP BY columns");

            if (!parse_column(&p, q->group_by[q->group_count++],
                              MAX_NAME))
                return 0;
        } while (accept(&p, ","));
    }

    if (accept(&p, "ORDER")) {
        if (!expect(&p, "BY")) return 0;

        do {
            if (q->order_count >= MAX_COLUMNS)
                return fail(&p, "Too many ORDER BY columns");

            int i = q->order_count++;

            if (!parse_column(&p, q->order_by[i], MAX_NAME))
                return 0;

            snprintf(q->order_dir[i], 8, "%s",
                     accept(&p, "DESC") ? "DESC" : "ASC");

            if (strcmp(q->order_dir[i], "ASC") == 0)
                accept(&p, "ASC");
        } while (accept(&p, ","));
    }

    accept(&p, ";");

    if (cur(&p)->type != TOK_EOF)
        return fail(&p, "Unexpected token");

    return 1;
}

void print_query(const Query *q) {
    printf("SELECT ");
    if (q->distinct) printf("DISTINCT ");

    for (int i = 0; i < q->select_count; i++)
        printf("%s%s", i ? ", " : "", q->select_items[i].text);

    printf("\nFROM ");

    for (int i = 0; i < q->table_count; i++) {
        if (i == 0)
            printf("%s AS %s", q->tables[i].table, q->tables[i].alias);
        else
            printf("\n  %s JOIN %s AS %s ON %s %s %s",
                   q->tables[i].join_type, q->tables[i].table,
                   q->tables[i].alias, q->tables[i].join_left,
                   q->tables[i].join_op, q->tables[i].join_right);
    }

    if (q->condition_count) {
        printf("\nWHERE ");
        for (int i = 0; i < q->condition_count; i++)
            printf("%s%s %s %s", i ? " AND " : "",
                   q->conditions[i].left, q->conditions[i].op,
                   q->conditions[i].right);
    }

    if (q->group_count) {
        printf("\nGROUP BY ");
        for (int i = 0; i < q->group_count; i++)
            printf("%s%s", i ? ", " : "", q->group_by[i]);
    }

    if (q->order_count) {
        printf("\nORDER BY ");
        for (int i = 0; i < q->order_count; i++)
            printf("%s%s %s", i ? ", " : "", q->order_by[i],
                   q->order_dir[i]);
    }

    printf("\n");
}
