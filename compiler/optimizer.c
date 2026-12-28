
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include "logical_plan.h"
#include "optimizer.h"
#include "catalog.h"

/* ============================================================
   Utility: case-insensitive string comparison
   ============================================================ */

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

/* ============================================================
   Projection pruning analysis
   ============================================================ */

static void add_required(char columns[][MAX_NAME],
                         int *count,
                         const char *column)
{
    if (!column[0] || strchr(column, '*'))
        return;

    for (int i = 0; i < *count; i++) {
        if (same_text(columns[i], column))
            return;
    }

    if (*count < MAX_COLUMNS) {
        snprintf(columns[*count], MAX_NAME, "%s", column);
        (*count)++;
    }
}

static void projection_pruning(const Query *q)
{
    char required[MAX_COLUMNS][MAX_NAME];
    int count = 0;
    int all_columns = 0;

    printf("\n--- Projection Pruning Analysis ---\n");

    for (int i = 0; i < q->select_count; i++) {
        if (strchr(q->select_items[i].text, '*'))
            all_columns = 1;
        else
            add_required(required, &count,
                         q->select_items[i].text);
    }

    for (int i = 0; i < q->condition_count; i++) {
        add_required(required, &count,
                     q->conditions[i].left);

        if (!q->conditions[i].right_is_literal)
            add_required(required, &count,
                         q->conditions[i].right);
    }

    for (int i = 1; i < q->table_count; i++) {
        add_required(required, &count,
                     q->tables[i].join_left);
        add_required(required, &count,
                     q->tables[i].join_right);
    }

    for (int i = 0; i < q->group_count; i++)
        add_required(required, &count, q->group_by[i]);

    for (int i = 0; i < q->order_count; i++)
        add_required(required, &count, q->order_by[i]);

    if (all_columns) {
        printf("SELECT * detected: all columns must be retained.\n");
        return;
    }

    printf("Required column expressions:\n");

    for (int i = 0; i < count; i++)
        printf("  %s\n", required[i]);

    printf("Projection-pruning analysis completed.\n");
}

/* ============================================================
   Constant folding
   ============================================================ */

static int fold_numeric_expression(const char *expression,
                                   double *result)
{
    char *end;
    double value = strtod(expression, &end);

    if (end == expression)
        return 0;

    while (isspace((unsigned char)*end))
        end++;

    while (*end) {
        char op = *end++;

        if (op != '+' && op != '-' &&
            op != '*' && op != '/')
            return 0;

        while (isspace((unsigned char)*end))
            end++;

        char *number_end;
        double number = strtod(end, &number_end);

        if (number_end == end)
            return 0;

        if (op == '+')
            value += number;
        else if (op == '-')
            value -= number;
        else if (op == '*')
            value *= number;
        else {
            if (number == 0.0)
                return 0;

            value /= number;
        }

        end = number_end;

        while (isspace((unsigned char)*end))
            end++;
    }

    *result = value;
    return 1;
}

static void fold_constants(Query *q)
{
    printf("\n--- Constant Folding Optimization ---\n");

    int folded_count = 0;

    for (int i = 0; i < q->condition_count; i++) {
        Condition *condition = &q->conditions[i];

        if (!condition->right_is_literal ||
            !same_text(condition->right_type, "NUMBER"))
            continue;

        if (!strpbrk(condition->right, "+-*/"))
            continue;

        double value;

        if (!fold_numeric_expression(condition->right, &value))
            continue;

        snprintf(condition->original_right,
                 sizeof(condition->original_right),
                 "%s", condition->right);

        printf("Original condition: %s %s %s\n",
               condition->left,
               condition->op,
               condition->original_right);

        snprintf(condition->right,
                 sizeof(condition->right),
                 "%.10g", value);

        condition->constant_folded = 1;
        folded_count++;

        printf("Optimized condition: %s %s %s\n",
               condition->left,
               condition->op,
               condition->right);
    }

    if (folded_count == 0)
        printf("No numeric constant expressions to fold.\n");
    else
        printf("Constant folding completed: %d expression(s) simplified.\n",
               folded_count);
}

/* ============================================================
   Filter cost estimation
   ============================================================ */

static void estimate_filter_cost(const Query *q)
{
    printf("\n--- Basic Cost Estimation ---\n");

    if (q->table_count == 0) {
        printf("No table available for estimation.\n");
        return;
    }

    if (q->condition_count == 0) {
        const TableInfo *table =
            catalog_find_table(q->tables[0].table);

        if (table) {
            printf("Table: %s\n", table->name);
            printf("Input rows: %d\n", table->row_count);
            printf("Estimated output rows: %.2f\n",
                   (double)table->row_count);
        } else {
            printf("Table statistics unavailable.\n");
        }

        printf("No conditions to estimate.\n");
        return;
    }

    for (int i = 0; i < q->condition_count; i++) {
        const Condition *condition = &q->conditions[i];
        char column_name[MAX_NAME];
        char qualifier[MAX_NAME] = "";
        const char *dot = strrchr(condition->left, '.');

        if (dot) {
            size_t length = (size_t)(dot - condition->left);

            if (length >= MAX_NAME)
                length = MAX_NAME - 1;

            memcpy(qualifier, condition->left, length);
            qualifier[length] = '\0';

            snprintf(column_name, sizeof(column_name),
                     "%s", dot + 1);
        } else {
            snprintf(column_name, sizeof(column_name),
                     "%s", condition->left);
        }

        const TableInfo *table = NULL;
        const ColumnInfo *column = NULL;

        for (int j = 0; j < q->table_count; j++) {
            const TableInfo *candidate =
                catalog_find_table(q->tables[j].table);

            if (!candidate)
                continue;

            if (qualifier[0] &&
                !same_text(qualifier, q->tables[j].table) &&
                !same_text(qualifier, q->tables[j].alias))
                continue;

            const ColumnInfo *candidate_column =
                catalog_find_column(candidate, column_name);

            if (candidate_column) {
                table = candidate;
                column = candidate_column;
                break;
            }
        }

        printf("\nCondition: %s %s %s\n",
               condition->left,
               condition->op,
               condition->right);

        if (!table || !column) {
            printf("Cannot estimate: matching table or column statistics unavailable.\n");
            continue;
        }

        double selectivity = 0.5;
        int used_histogram = 0;

        if (condition->right_is_literal &&
            same_text(condition->right_type, "NUMBER") &&
            (same_text(condition->op, "<") ||
             same_text(condition->op, "<=") ||
             same_text(condition->op, ">") ||
             same_text(condition->op, ">="))) {

            char *end = NULL;
            double value = strtod(condition->right, &end);

            if (end != condition->right && *end == '\0') {
                double histogram_selectivity =
                    catalog_estimate_histogram_selectivity(
                        column, condition->op, value);

                if (histogram_selectivity >= 0.0) {
                    selectivity = histogram_selectivity;
                    used_histogram = 1;
                }
            }
        }

        if (!used_histogram) {
            if (same_text(condition->op, "=") &&
                column->distinct_count > 0) {
                selectivity = 1.0 / column->distinct_count;
            } else if ((same_text(condition->op, "!=") ||
                        same_text(condition->op, "<>")) &&
                       column->distinct_count > 1) {
                selectivity =
                    1.0 - 1.0 / column->distinct_count;
            }
        }

        if (selectivity < 0.0)
            selectivity = 0.0;

        if (selectivity > 1.0)
            selectivity = 1.0;

        double estimated_rows =
            (double)table->row_count * selectivity;

        printf("Table: %s\n", table->name);
        printf("Input rows: %d\n", table->row_count);
        printf("Estimation method: %s\n",
               used_histogram
                   ? "histogram-based numeric range estimate"
                   : "distinct-count/default estimate");
        printf("Estimated selectivity: %.4f\n", selectivity);
        printf("Estimated output rows: %.2f\n", estimated_rows);
    }

    printf("\nNote: estimates use simplified uniform-distribution assumptions.\n");
}

/* ============================================================
   Resolve an expression to a table index
   ============================================================ */

static int resolve_expression_table(const Query *q,
                                    const char *expression)
{
    const char *dot = strrchr(expression, '.');

    if (dot != NULL) {
        char qualifier[MAX_NAME];
        size_t length = (size_t)(dot - expression);

        if (length >= sizeof(qualifier))
            length = sizeof(qualifier) - 1;

        memcpy(qualifier, expression, length);
        qualifier[length] = '\0';

        for (int i = 0; i < q->table_count; i++) {
            if (same_text(qualifier, q->tables[i].table) ||
                (q->tables[i].alias[0] &&
                 same_text(qualifier, q->tables[i].alias)))
                return i;
        }

        return -1;
    }

    int found = -1;

    for (int i = 0; i < q->table_count; i++) {
        const TableInfo *table =
            catalog_find_table(q->tables[i].table);

        if (table && catalog_find_column(table, expression)) {
            if (found != -1)
                return -1;

            found = i;
        }
    }

    return found;
}

static int expression_distinct_count(const Query *q,
                                     const char *expression)
{
    const char *dot = strrchr(expression, '.');
    const char *column_name = dot ? dot + 1 : expression;
    int table_index = resolve_expression_table(q, expression);

    if (table_index < 0)
        return 0;

    const TableInfo *table =
        catalog_find_table(q->tables[table_index].table);

    const ColumnInfo *column =
        table ? catalog_find_column(table, column_name) : NULL;

    return column ? column->distinct_count : 0;
}

/* ============================================================
   Dynamic programming JOIN-order cost analysis
   ============================================================ */

static void analyze_join_order(const Query *q,
                               int recommended_order[],
                               int *recommended_count)
{
    enum { MAX_DP_STATES = 1 << MAX_TABLES };

    typedef struct {
        double cost;
        double rows;
        int valid;
        int previous_left;
        int previous_right;
    } DPState;

    printf("\n--- Dynamic Programming JOIN-Order Cost Analysis ---\n");

    int n = q->table_count;
    *recommended_count = 0;

    if (n < 2) {
        printf("JOIN-order analysis requires at least two tables.\n");
        return;
    }

    if (n > MAX_TABLES) {
        printf("Too many tables for join-order analysis (maximum %d).\n",
               MAX_TABLES);
        return;
    }

    double base_rows[MAX_TABLES] = {0};
    double join_selectivity[MAX_TABLES][MAX_TABLES];

    for (int i = 0; i < MAX_TABLES; i++)
        for (int j = 0; j < MAX_TABLES; j++)
            join_selectivity[i][j] = 1.0;

    for (int i = 0; i < n; i++) {
        const TableInfo *table =
            catalog_find_table(q->tables[i].table);

        if (!table) {
            printf("Statistics unavailable for table %s; analysis stopped.\n",
                   q->tables[i].table);
            return;
        }

        base_rows[i] =
            table->row_count > 0 ? (double)table->row_count : 1.0;

        printf("Input %d: %s (alias %s), rows = %.0f\n",
               i + 1, q->tables[i].table,
               q->tables[i].alias[0] ? q->tables[i].alias : "-",
               base_rows[i]);
    }

    int edge_count = 0;

    for (int i = 1; i < n; i++) {
        const TableRef *ref = &q->tables[i];

        if (!ref->join_left[0] || !ref->join_right[0])
            continue;

        int left_table =
            resolve_expression_table(q, ref->join_left);
        int right_table =
            resolve_expression_table(q, ref->join_right);

        if (left_table < 0 || right_table < 0 ||
            left_table == right_table) {
            printf("Could not map JOIN predicate: %s %s %s\n",
                   ref->join_left, ref->join_op, ref->join_right);
            continue;
        }

        int d1 = expression_distinct_count(q, ref->join_left);
        int d2 = expression_distinct_count(q, ref->join_right);

        double sel = (d1 > 0 && d2 > 0)
            ? 1.0 / (double)(d1 > d2 ? d1 : d2)
            : 0.1;

        if (sel < 0.000001)
            sel = 0.000001;

        if (sel > 1.0)
            sel = 1.0;

        join_selectivity[left_table][right_table] *= sel;
        join_selectivity[right_table][left_table] *= sel;
        edge_count++;

        printf("JOIN predicate: %s %s %s; estimated selectivity = %.6f\n",
               ref->join_left, ref->join_op, ref->join_right, sel);
    }

    /* Greedy fallback for 7 or 8 tables. */
    if (n > 6) {
        int order[MAX_TABLES];
        int order_count = 0;
        int used[MAX_TABLES] = {0};
        double current_rows = 0.0;
        double greedy_cost = 0.0;

        int first = 0;

        for (int i = 1; i < n; i++) {
            if (base_rows[i] < base_rows[first])
                first = i;
        }

        order[order_count++] = first;
        used[first] = 1;
        current_rows = base_rows[first];

        while (order_count < n) {
            int best = -1;
            double best_rows = 0.0;

            for (int candidate = 0; candidate < n; candidate++) {
                if (used[candidate])
                    continue;

                double selectivity = 1.0;
                int has_join = 0;

                for (int k = 0; k < order_count; k++) {
                    int joined = order[k];

                    if (join_selectivity[joined][candidate] < 1.0) {
                        selectivity *=
                            join_selectivity[joined][candidate];
                        has_join = 1;
                    }
                }

                if (!has_join)
                    selectivity = 1.0;

                double rows =
                    current_rows * base_rows[candidate] * selectivity;

                if (rows < 1.0)
                    rows = 1.0;

                if (best < 0 || rows < best_rows) {
                    best = candidate;
                    best_rows = rows;
                }
            }

            if (best < 0)
                break;

            greedy_cost += best_rows;
            current_rows = best_rows;
            used[best] = 1;
            order[order_count++] = best;
        }

        *recommended_count = order_count;

        for (int i = 0; i < order_count; i++)
            recommended_order[i] = order[i];

        printf("\nGreedy fallback recommended join order: ");

        for (int i = 0; i < order_count; i++) {
            if (i)
                printf(" -> ");

            printf("%s", q->tables[order[i]].table);

            if (q->tables[order[i]].alias[0])
                printf(" (%s)", q->tables[order[i]].alias);
        }

        printf("\nEstimated greedy cumulative cost: %.2f\n",
               greedy_cost);
        printf("Estimated final intermediate rows: %.2f\n",
               current_rows);
        printf("Greedy fallback used because table count (%d) exceeds DP threshold (6).\n",
               n);
        return;
    }

    DPState dp[MAX_DP_STATES];

    for (int i = 0; i < MAX_DP_STATES; i++) {
        dp[i].cost = 0.0;
        dp[i].rows = 0.0;
        dp[i].valid = 0;
        dp[i].previous_left = 0;
        dp[i].previous_right = 0;
    }

    for (int i = 0; i < n; i++) {
        int mask = 1 << i;
        dp[mask].valid = 1;
        dp[mask].rows = base_rows[i];
        dp[mask].cost = 0.0;
    }

    int full_mask = (1 << n) - 1;

    for (int subset_size = 2; subset_size <= n; subset_size++) {
        for (int mask = 1; mask <= full_mask; mask++) {
            int bits = 0;

            for (int i = 0; i < n; i++)
                if (mask & (1 << i))
                    bits++;

            if (bits != subset_size)
                continue;

            int lowest_bit = mask & -mask;

            for (int left = (mask - 1) & mask;
                 left;
                 left = (left - 1) & mask) {

                int right = mask ^ left;

                if (!right || !(left & lowest_bit))
                    continue;

                if (!dp[left].valid || !dp[right].valid)
                    continue;

                double selectivity = 1.0;
                int has_crossing_join = 0;

                for (int i = 0; i < n; i++) {
                    if (!(left & (1 << i)))
                        continue;

                    for (int j = 0; j < n; j++) {
                        if (!(right & (1 << j)))
                            continue;

                        if (join_selectivity[i][j] < 1.0) {
                            selectivity *=
                                join_selectivity[i][j];
                            has_crossing_join = 1;
                        }
                    }
                }

                if (!has_crossing_join)
                    selectivity = 1.0;

                double output_rows =
                    dp[left].rows * dp[right].rows * selectivity;

                if (output_rows < 1.0)
                    output_rows = 1.0;

                double candidate_cost =
                    dp[left].cost + dp[right].cost + output_rows;

                if (!dp[mask].valid ||
                    candidate_cost < dp[mask].cost) {
                    dp[mask].valid = 1;
                    dp[mask].cost = candidate_cost;
                    dp[mask].rows = output_rows;
                    dp[mask].previous_left = left;
                    dp[mask].previous_right = right;
                }
            }
        }
    }

    if (!dp[full_mask].valid) {
        printf("DP could not find a valid join order.\n");
        return;
    }

    int order[MAX_TABLES];
    int order_count = 0;
    int stack[MAX_DP_STATES];
    int stack_size = 0;

    stack[stack_size++] = full_mask;

    while (stack_size > 0) {
        int mask = stack[--stack_size];

        if ((mask & (mask - 1)) == 0) {
            for (int i = 0; i < n; i++) {
                if (mask & (1 << i)) {
                    if (order_count < MAX_TABLES)
                        order[order_count++] = i;
                    break;
                }
            }
        } else {
            int left = dp[mask].previous_left;
            int right = dp[mask].previous_right;

            if (right)
                stack[stack_size++] = right;

            if (left)
                stack[stack_size++] = left;
        }
    }

    *recommended_count = order_count;

    for (int i = 0; i < order_count; i++)
        recommended_order[i] = order[i];

    printf("\nDP recommended join order: ");

    for (int i = 0; i < order_count; i++) {
        if (i)
            printf(" -> ");

        printf("%s", q->tables[order[i]].table);

        if (q->tables[order[i]].alias[0])
            printf(" (%s)", q->tables[order[i]].alias);
    }

    printf("\nEstimated DP total cost: %.2f\n",
           dp[full_mask].cost);
    printf("Estimated final intermediate rows: %.2f\n",
           dp[full_mask].rows);
    printf("DP states considered: %d\n", (1 << n) - 1);
    printf("JOIN predicates mapped: %d\n", edge_count);
}

/* ============================================================
   Predicate pushdown analysis
   ============================================================ */

static void analyze_predicate_pushdown(const Query *q)
{
    printf("\n--- Predicate Pushdown Analysis ---\n");

    if (q->condition_count == 0) {
        printf("No WHERE conditions found.\n");
        return;
    }

    for (int i = 0; i < q->condition_count; i++) {
        const Condition *condition = &q->conditions[i];
        char qualifier[MAX_NAME] = "";
        char column_name[MAX_NAME];
        const char *dot = strrchr(condition->left, '.');
        const TableInfo *target_table = NULL;
        int ambiguous = 0;

        if (dot != NULL) {
            size_t length = (size_t)(dot - condition->left);

            if (length >= MAX_NAME)
                length = MAX_NAME - 1;

            memcpy(qualifier, condition->left, length);
            qualifier[length] = '\0';

            snprintf(column_name, sizeof(column_name),
                     "%s", dot + 1);

            for (int j = 0; j < q->table_count; j++) {
                const char *table_name = q->tables[j].table;
                const char *alias = q->tables[j].alias;

                if (same_text(qualifier, table_name) ||
                    (alias[0] != '\0' &&
                     same_text(qualifier, alias))) {
                    target_table = catalog_find_table(table_name);
                    break;
                }
            }
        } else {
            snprintf(column_name, sizeof(column_name),
                     "%s", condition->left);

            for (int j = 0; j < q->table_count; j++) {
                const TableInfo *candidate =
                    catalog_find_table(q->tables[j].table);

                if (candidate &&
                    catalog_find_column(candidate, column_name)) {
                    if (target_table != NULL) {
                        ambiguous = 1;
                        target_table = NULL;
                        break;
                    }

                    target_table = candidate;
                }
            }
        }

        printf("Condition: %s %s %s\n",
               condition->left,
               condition->op,
               condition->right);

        if (ambiguous) {
            printf("Recommendation: Column is ambiguous across tables; resolve it before predicate pushdown.\n");
        } else if (target_table != NULL && q->table_count > 1) {
            printf("Target table: %s\n", target_table->name);
            printf("Recommendation: This condition references one table; consider applying it before the JOIN when valid.\n");
        } else if (target_table != NULL) {
            printf("Target table: %s\n", target_table->name);
            printf("Recommendation: Apply this filter early when valid.\n");
        } else {
            printf("Recommendation: Target table could not be resolved; safe pushdown cannot be confirmed.\n");
        }
    }

    printf("Note: Predicate pushdown is analyzed only; the executable plan is not rewritten.\n");
}

/* ============================================================
   Physical operator selection recommendations
   ============================================================ */

static void select_physical_operators(const Query *q)
{
    printf("\n--- Physical Operator Selection ---\n");

    if (q->table_count <= 0) {
        printf("No tables available for operator selection.\n");
        return;
    }

    for (int i = 0; i < q->table_count; i++) {
        const TableInfo *table =
            catalog_find_table(q->tables[i].table);

        if (!table) {
            printf("Table access for %s: statistics unavailable.\n",
                   q->tables[i].table);
            continue;
        }

        printf("Table access: %s -> TABLE SCAN (estimated input rows: %d)\n",
               table->name, table->row_count);

        printf("Reason: index availability is not recorded in the current catalog.\n");
    }

    for (int i = 1; i < q->table_count; i++) {
        const TableInfo *left =
            catalog_find_table(q->tables[i - 1].table);
        const TableInfo *right =
            catalog_find_table(q->tables[i].table);

        if (!left || !right) {
            printf("JOIN %s: insufficient statistics to select an operator.\n",
                   q->tables[i].table);
            continue;
        }

        printf("JOIN: %s with %s\n", left->name, right->name);

        if (left->row_count <= 100 || right->row_count <= 100) {
            printf("Recommended operator: NESTED-LOOP JOIN\n");
            printf("Reason: at least one input has at most 100 estimated rows.\n");
        } else {
            printf("Recommended operator: HASH JOIN\n");
            printf("Reason: both inputs are larger; a hash join may avoid repeated full scans.\n");
        }
    }

    if (q->order_count > 0)
        printf("ORDER BY: SORT operator required.\n");
    else
        printf("ORDER BY: no explicit sorting required.\n");

    if (q->group_count > 0) {
        printf("GROUP BY: HASH AGGREGATION or SORT-BASED AGGREGATION may be used.\n");
        printf("Note: the best aggregation method needs additional cost estimates.\n");
    } else {
        printf("GROUP BY: no grouping operator required.\n");
    }

    printf("Physical operator selection analysis completed.\n");
    printf("Note: these are recommendations; operators are not yet executed by this optimizer.\n");
}

/* ============================================================
   Recommended JOIN order display
   ============================================================ */

static void display_recommended_join_plan(
    const Query *q,
    const int recommended_order[],
    int recommended_count)
{
    printf("\n--- Recommended Join Plan ---\n");

    printf("Original table order: ");

    for (int i = 0; i < q->table_count; i++) {
        if (i > 0)
            printf(" -> ");

        printf("%s", q->tables[i].table);
    }

    printf("\n");

    if (recommended_count != q->table_count) {
        printf("Recommended order unavailable: cost analysis did not produce a complete order.\n");
        return;
    }

    printf("Cost-based recommended order: ");

    for (int i = 0; i < recommended_count; i++) {
        if (i > 0)
            printf(" -> ");

        int index = recommended_order[i];

        printf("%s", q->tables[index].table);

        if (q->tables[index].alias[0])
            printf(" (%s)", q->tables[index].alias);
    }

    printf("\n");
}

/* ============================================================
   Optimized plan display
   ============================================================ */

/*
 * Displays the table order recommended by the optimizer.
 *
 * This is a display-only representation. It does not modify the
 * parser's AST, execute the query, or claim that every JOIN
 * predicate has been safely remapped for arbitrary join orders.
 */

static void display_optimized_join_plan(
    const Query *q,
    const int recommended_order[],
    int recommended_count)
{
    printf("\n=== OPTIMIZED LOGICAL PLAN ===\n");

    if (q->table_count <= 0) {
        printf("No tables available.\n");
        return;
    }

    if (recommended_count != q->table_count) {
        printf("No complete recommended order; displaying original logical plan.\n");
        logical_plan_print(q);
        return;
    }

    printf("Project [");

    for (int i = 0; i < q->select_count; i++) {
        if (i > 0)
            printf(", ");

        printf("%s", q->select_items[i].text);
    }

    printf("]\n");

    int first = recommended_order[0];

    if (first < 0 || first >= q->table_count) {
        printf("Invalid recommended table index; displaying original plan.\n");
        logical_plan_print(q);
        return;
    }

    printf("    Scan[%s", q->tables[first].table);

    if (q->tables[first].alias[0])
        printf(" AS %s", q->tables[first].alias);

    printf("]\n");

    int joined[MAX_TABLES] = {0};
    joined[first] = 1;

    for (int i = 1; i < recommended_count; i++) {
        int current = recommended_order[i];

        if (current < 0 || current >= q->table_count) {
            printf("Invalid recommended table index; plan display stopped.\n");
            return;
        }

        printf("    JOIN Scan[%s", q->tables[current].table);

        if (q->tables[current].alias[0])
            printf(" AS %s", q->tables[current].alias);

        printf("]");

        int found_condition = 0;

        /*
         * Find a stored JOIN predicate that connects the table being
         * added to any table already in the displayed join prefix.
         */
        for (int j = 1; j < q->table_count; j++) {
            const TableRef *ref = &q->tables[j];

            if (!ref->join_left[0] || !ref->join_right[0])
                continue;

            int left_table =
                resolve_expression_table(q, ref->join_left);
            int right_table =
                resolve_expression_table(q, ref->join_right);

            if (left_table < 0 || right_table < 0)
                continue;

            int connects_current =
                (left_table == current && joined[right_table]) ||
                (right_table == current && joined[left_table]);

            if (connects_current) {
                if (!found_condition)
                    printf(" ON ");
                else
                    printf(" AND ");

                printf("%s %s %s",
                       ref->join_left,
                       ref->join_op,
                       ref->join_right);

                found_condition = 1;
            }
        }

        if (!found_condition) {
            printf(" /* no mapped JOIN predicate for this step */");
        }

        printf("\n");
        joined[current] = 1;
    }

    printf("Plan note: this is a recommended reordered plan display.\n");
    printf("It does not execute SQL or rewrite the original parser AST.\n");
}

/* ============================================================
   Main optimizer entry point
   ============================================================ */

void optimize_logical_plan(Query *query)
{
    int recommended_order[MAX_TABLES];
    int recommended_count = 0;

    if (query == NULL) {
        printf("Optimizer error: query is NULL.\n");
        return;
    }

    analyze_predicate_pushdown(query);
    fold_constants(query);
    projection_pruning(query);
    estimate_filter_cost(query);

    analyze_join_order(
        query,
        recommended_order,
        &recommended_count
    );

    display_recommended_join_plan(
        query,
        recommended_order,
        recommended_count
    );

    select_physical_operators(query);

    display_optimized_join_plan(
        query,
        recommended_order,
        recommended_count
    );
}
