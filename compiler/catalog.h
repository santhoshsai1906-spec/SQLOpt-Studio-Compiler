
#ifndef CATALOG_H
#define CATALOG_H

#define CAT_MAX_TABLES 8
#define CAT_MAX_COLS 16
#define CAT_MAX_HISTOGRAM_BUCKETS 8

typedef struct {
    double lower_bound;
    double upper_bound;
    int frequency;
} HistogramBucket;

typedef struct {
    char name[64];
    char type[16];
    int distinct_count;

    int histogram_count;
    HistogramBucket histogram[CAT_MAX_HISTOGRAM_BUCKETS];
} ColumnInfo;

typedef struct {
    char name[64];
    int row_count;
    int column_count;
    ColumnInfo columns[CAT_MAX_COLS];
} TableInfo;

void catalog_init(void);
void catalog_print(void);

const TableInfo *catalog_find_table(const char *name);
const ColumnInfo *catalog_find_column(
    const TableInfo *table,
    const char *column
);

/* Estimate the fraction of rows satisfying a numeric comparison.
   Returns -1.0 when no usable histogram is available. */
double catalog_estimate_histogram_selectivity(
    const ColumnInfo *column,
    const char *op,
    double value
);

#endif
