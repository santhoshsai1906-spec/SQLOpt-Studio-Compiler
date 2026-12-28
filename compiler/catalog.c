
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "catalog.h"

static TableInfo tables[CAT_MAX_TABLES];
static int table_count = 0;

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

static void add_table(const char *name, int rows)
{
    if (table_count >= CAT_MAX_TABLES)
        return;

    TableInfo *t = &tables[table_count++];

    snprintf(t->name, sizeof(t->name), "%s", name);
    t->row_count = rows;
    t->column_count = 0;
}

static void add_col(const char *table, const char *name,
                    const char *type, int distinct)
{
    for (int i = 0; i < table_count; i++) {
        if (!same_text(tables[i].name, table))
            continue;

        TableInfo *t = &tables[i];

        if (t->column_count >= CAT_MAX_COLS)
            return;

        ColumnInfo *c = &t->columns[t->column_count++];

        snprintf(c->name, sizeof(c->name), "%s", name);
        snprintf(c->type, sizeof(c->type), "%s", type);

        c->distinct_count = distinct;
        c->histogram_count = 0;

        return;
    }
}

static void add_histogram_bucket(
    const char *table_name,
    const char *column_name,
    double lower,
    double upper,
    int frequency)
{
    for (int i = 0; i < table_count; i++) {
        if (!same_text(tables[i].name, table_name))
            continue;

        for (int j = 0; j < tables[i].column_count; j++) {
            ColumnInfo *c = &tables[i].columns[j];

            if (!same_text(c->name, column_name))
                continue;

            if (c->histogram_count >= CAT_MAX_HISTOGRAM_BUCKETS)
                return;

            HistogramBucket *b =
                &c->histogram[c->histogram_count++];

            b->lower_bound = lower;
            b->upper_bound = upper;
            b->frequency = frequency;

            return;
        }
    }
}

void catalog_init(void)
{
    table_count = 0;

    add_table("STUDENTS", 1000);
    add_col("STUDENTS", "ID", "INT", 1000);
    add_col("STUDENTS", "NAME", "TEXT", 950);
    add_col("STUDENTS", "DEPARTMENT", "TEXT", 8);
    add_col("STUDENTS", "CGPA", "FLOAT", 401);

    /* Illustrative CGPA histogram for 1,000 students. */
    add_histogram_bucket("STUDENTS", "CGPA", 0.0, 5.0, 100);
    add_histogram_bucket("STUDENTS", "CGPA", 5.0, 6.0, 150);
    add_histogram_bucket("STUDENTS", "CGPA", 6.0, 7.0, 250);
    add_histogram_bucket("STUDENTS", "CGPA", 7.0, 8.0, 250);
    add_histogram_bucket("STUDENTS", "CGPA", 8.0, 9.0, 200);
    add_histogram_bucket("STUDENTS", "CGPA", 9.0, 10.0, 50);

    add_table("COURSES", 200);
    add_col("COURSES", "COURSE_ID", "INT", 200);
    add_col("COURSES", "TITLE", "TEXT", 190);
    add_col("COURSES", "DEPARTMENT", "TEXT", 8);

    add_table("ENROLLMENTS", 2500);
    add_col("ENROLLMENTS", "STUDENT_ID", "INT", 1000);
    add_col("ENROLLMENTS", "COURSE_ID", "INT", 200);
    add_col("ENROLLMENTS", "GRADE", "TEXT", 12);
}

const TableInfo *catalog_find_table(const char *name)
{
    for (int i = 0; i < table_count; i++) {
        if (same_text(tables[i].name, name))
            return &tables[i];
    }

    return NULL;
}

const ColumnInfo *catalog_find_column(
    const TableInfo *table,
    const char *name)
{
    if (!table)
        return NULL;

    for (int i = 0; i < table->column_count; i++) {
        if (same_text(table->columns[i].name, name))
            return &table->columns[i];
    }

    return NULL;
}

/* Estimate the selectivity of a numeric comparison using histogram buckets. */
double catalog_estimate_histogram_selectivity(
    const ColumnInfo *column,
    const char *op,
    double value)
{
    if (!column || column->histogram_count == 0)
        return -1.0;

    double total_frequency = 0.0;
    double estimated_frequency = 0.0;

    for (int i = 0; i < column->histogram_count; i++) {
        const HistogramBucket *b = &column->histogram[i];

        if (b->frequency <= 0 ||
            b->upper_bound <= b->lower_bound)
            continue;

        double fraction;

        if (value <= b->lower_bound)
            fraction = 0.0;
        else if (value >= b->upper_bound)
            fraction = 1.0;
        else
            fraction = (value - b->lower_bound) /
                       (b->upper_bound - b->lower_bound);

        if (same_text(op, ">") || same_text(op, ">="))
            fraction = 1.0 - fraction;
        else if (same_text(op, "=") ||
                 same_text(op, "!=") ||
                 same_text(op, "<>"))
            return -1.0;
        else if (!same_text(op, "<") &&
                 !same_text(op, "<="))
            return -1.0;

        estimated_frequency += b->frequency * fraction;
        total_frequency += b->frequency;
    }

    if (total_frequency <= 0.0)
        return -1.0;

    double selectivity = estimated_frequency / total_frequency;

    if (selectivity < 0.0)
        selectivity = 0.0;

    if (selectivity > 1.0)
        selectivity = 1.0;

    return selectivity;
}

void catalog_print(void)
{
    for (int i = 0; i < table_count; i++) {
        printf("Table %-12s rows=%d\n",
               tables[i].name,
               tables[i].row_count);

        for (int j = 0; j < tables[i].column_count; j++) {
            const ColumnInfo *c = &tables[i].columns[j];

            printf("  %-14s type=%-6s distinct=%d",
                   c->name, c->type, c->distinct_count);

            if (c->histogram_count > 0)
                printf(" histogram-buckets=%d", c->histogram_count);

            printf("\n");

            for (int k = 0; k < c->histogram_count; k++) {
                const HistogramBucket *b = &c->histogram[k];

                printf("      [%.2f, %.2f] frequency=%d\n",
                       b->lower_bound,
                       b->upper_bound,
                       b->frequency);
            }
        }
    }
}
