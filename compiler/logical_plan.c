
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "logical_plan.h"

static int same_text(const char *a, const char *b)
{
    while (*a && *b) {
        if (toupper((unsigned char)*a) !=
            toupper((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int column_exists(char columns[][MAX_NAME],
                         int count, const char *name)
{
    for (int i = 0; i < count; i++) {
        if (same_text(columns[i], name))
            return 1;
    }
    return 0;
}

static void add_required_column(char columns[][MAX_NAME],
                                int *count, const char *name)
{
    if (!name[0] || strchr(name, '*'))
        return;

    if (column_exists(columns, *count, name))
        return;

    if (*count < MAX_COLUMNS) {
        snprintf(columns[*count], MAX_NAME, "%s", name);
        (*count)++;
    }
}

void logical_plan_print(const Query *q)
{
    printf("Project [");
    for (int i = 0; i < q->select_count; i++) {
        printf("%s%s", i ? ", " : "",
               q->select_items[i].text);
    }
    printf("]\n");

    if (q->order_count > 0) {
        printf("  Sort [");
        for (int i = 0; i < q->order_count; i++) {
            printf("%s%s %s",
                   i ? ", " : "",
                   q->order_by[i],
                   q->order_dir[i]);
        }
        printf("]\n");
    }

    if (q->group_count > 0) {
        printf("  Group By [");
        for (int i = 0; i < q->group_count; i++) {
            printf("%s%s", i ? ", " : "", q->group_by[i]);
        }
        printf("]\n");
    }

    if (q->condition_count > 0) {
        printf("  Filter [");
        for (int i = 0; i < q->condition_count; i++) {
            printf("%s%s %s %s",
                   i ? " AND " : "",
                   q->conditions[i].left,
                   q->conditions[i].op,
                   q->conditions[i].right);
        }
        printf("]\n");
    }

    for (int i = 0; i < q->table_count; i++) {
        if (i == 0) {
            printf("  Scan[%s AS %s]\n",
                   q->tables[i].table,
                   q->tables[i].alias);
        } else {
            printf("  %s JOIN Scan[%s AS %s] ON %s %s %s\n",
                   q->tables[i].join_type,
                   q->tables[i].table,
                   q->tables[i].alias,
                   q->tables[i].join_left,
                   q->tables[i].join_op,
                   q->tables[i].join_right);
        }
    }

    printf("Plan note: logical plan display only; SQL is not executed.\n");
}


void logical_plan_print_optimized(const Query *q)
{
    char required[MAX_COLUMNS][MAX_NAME];
    int count = 0;
    int select_all = 0;

    printf("\n=== OPTIMIZED LOGICAL PLAN ===\n");

    /*
       Multi-table queries:
       Display the original logical plan without claiming
       that JOIN reordering has been applied.
    */
    if (q->table_count != 1) {
        logical_plan_print(q);
        printf("Optimization note: multi-table JOIN order analysis "
               "is provided separately by the optimizer.\n");
        return;
    }

    /* Identify columns required by SELECT. */
    for (int i = 0; i < q->select_count; i++) {
        if (strchr(q->select_items[i].text, '*')) {
            select_all = 1;
            break;
        }

        add_required_column(required, &count,
                            q->select_items[i].text);
    }

    /* Include columns required by WHERE conditions. */
    for (int i = 0; i < q->condition_count; i++) {
        add_required_column(required, &count,
                            q->conditions[i].left);

        if (!q->conditions[i].right_is_literal) {
            add_required_column(required, &count,
                                q->conditions[i].right);
        }
    }

    /* Include GROUP BY and ORDER BY columns. */
    for (int i = 0; i < q->group_count; i++) {
        add_required_column(required, &count, q->group_by[i]);
    }

    for (int i = 0; i < q->order_count; i++) {
        add_required_column(required, &count, q->order_by[i]);
    }

    printf("Project [");
    for (int i = 0; i < q->select_count; i++) {
        printf("%s%s", i ? ", " : "",
               q->select_items[i].text);
    }
    printf("]\n");

    if (q->condition_count > 0) {
        printf("  Filter [");
        for (int i = 0; i < q->condition_count; i++) {
            printf("%s%s %s %s",
                   i ? " AND " : "",
                   q->conditions[i].left,
                   q->conditions[i].op,
                   q->conditions[i].right);
        }
        printf("]\n");
    }

    printf("    Scan[%s columns={", q->tables[0].table);

    if (select_all) {
        printf("*");
    } else {
        for (int i = 0; i < count; i++) {
            printf("%s%s", i ? ", " : "", required[i]);
        }
    }

    printf("}]\n");
    printf("Projection pruning: required scan columns identified.\n");
    printf("Note: this displayed plan does not execute SQL.\n");
}
