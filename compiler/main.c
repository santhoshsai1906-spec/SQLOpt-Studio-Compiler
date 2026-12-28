
#include <stdio.h>
#include <string.h>

#include "lexer.h"
#include "parser.h"
#include "catalog.h"
#include "semantic.h"
#include "logical_plan.h"
#include "optimizer.h"

#define MAX_INPUT 2048

#define MAX_ERROR 256

int main(void)
{
    char sql[MAX_INPUT];
    char error[MAX_ERROR] = "";

    Token tokens[MAX_TOKENS];
    int token_count;

    Query query;

    /* Initialize the mock database catalog. */
    catalog_init();

    printf("============================================\n");
    printf(" SQL Query Compiler and Optimizer - SQLOpt\n");
    printf("============================================\n");

    printf("Supported features:\n");
    printf("SELECT, FROM, WHERE, INNER JOIN ... ON,\n");
    printf("GROUP BY, ORDER BY\n");

    printf("\nEnter your SQL query below.\n");
    printf("> ");

    if (fgets(sql, sizeof(sql), stdin) == NULL) {
        printf("ERROR: Could not read SQL input.\n");
        return 1;
    }

    /* =========================================
       1. LEXICAL ANALYSIS
       ========================================= */

    printf("\n=== 1. LEXER OUTPUT ===\n");

    token_count = tokenize(
        sql,
        tokens,
        MAX_TOKENS,
        error,
        MAX_ERROR
    );

    if (token_count < 0) {
        printf("LEXICAL ERROR: %s\n", error);
        return 1;
    }

    printf("Tokens generated: %d\n", token_count);

    for (int i = 0; i < token_count; i++) {
        printf("%-4d %s\n", i + 1, tokens[i].value);
    }

    /* =========================================
       2. SYNTAX ANALYSIS
       ========================================= */

    printf("\n=== 2. PARSER OUTPUT ===\n");

    memset(&query, 0, sizeof(query));
    error[0] = '\0';

    if (!parse_query(
            tokens,
            token_count,
            &query,
            error,
            MAX_ERROR)) {
        printf("PARSER ERROR: %s\n", error);
        return 1;
    }

    printf("Syntax analysis successful.\n");
    print_query(&query);

    /* =========================================
       3. CATALOG INFORMATION
       ========================================= */

    printf("\n=== 3. CATALOG INFORMATION ===\n");
    catalog_print();

    /* =========================================
       4. SEMANTIC ANALYSIS
       ========================================= */

    printf("\n=== 4. SEMANTIC ANALYSIS ===\n");

    error[0] = '\0';

    if (!semantic_check(&query, error, MAX_ERROR)) {
        printf("SEMANTIC ERROR: %s\n", error);
        return 1;
    }

    printf("Semantic analysis successful.\n");

    /* =========================================
       5. LOGICAL PLAN GENERATION
       ========================================= */

    printf("\n=== 5. LOGICAL QUERY PLAN ===\n");
    logical_plan_print(&query);

    /* =========================================
       6. QUERY OPTIMIZATION
       ========================================= */

    printf("\n=== 6. QUERY OPTIMIZATION ===\n");

    /*
       The optimizer displays its own analysis and
       recommended plan. Do not call another optimized
       plan printer here, as that can duplicate output.
    */
    optimize_logical_plan(&query);

    /* =========================================
       7. OPTIMIZATION SUMMARY
       ========================================= */

    printf("\n=== 7. OPTIMIZATION SUMMARY ===\n");
    printf("Query parsing completed successfully.\n");
    printf("Semantic analysis completed successfully.\n");
    printf("Logical query plan generated.\n");
    printf("Optimization analysis completed.\n");
    printf("Review the optimizer output above for its recommendations.\n");
    printf("This version does not execute SQL against a real database.\n");

    printf("\n============================================\n");
    printf(" SQLOpt processing completed.\n");
    printf("============================================\n");

    return 0;
}
