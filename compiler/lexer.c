
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "lexer.h"

static int is_keyword(const char *s) {
    const char *words[] = {
        "SELECT","FROM","WHERE","JOIN","INNER","LEFT","RIGHT","ON",
        "GROUP","BY","ORDER","ASC","DESC","AS","AND","OR","NOT",
        "NULL","IS","HAVING","DISTINCT","COUNT","SUM","AVG","MIN","MAX"
    };
    int n = (int)(sizeof(words) / sizeof(words[0]));
    for (int i = 0; i < n; i++)
        if (strcmp(s, words[i]) == 0) return 1;
    return 0;
}

const char *token_type_name(TokenType t) {
    switch (t) {
        case TOK_EOF: return "EOF";
        case TOK_IDENTIFIER: return "IDENTIFIER";
        case TOK_NUMBER: return "NUMBER";
        case TOK_STRING: return "STRING";
        case TOK_KEYWORD: return "KEYWORD";
        case TOK_OPERATOR: return "OPERATOR";
        case TOK_STAR: return "STAR";
        case TOK_COMMA: return "COMMA";
        case TOK_DOT: return "DOT";
        case TOK_LPAREN: return "LPAREN";
        case TOK_RPAREN: return "RPAREN";
        case TOK_SEMICOLON: return "SEMICOLON";
    }
    return "UNKNOWN";
}

static void set_error(char *error, int size, const char *msg,
                      int line, int col) {
    snprintf(error, size, "%s at line %d, column %d",
             msg, line, col);
}

int tokenize(const char *sql, Token tokens[], int capacity,
             char *error, int error_size) {
    int i = 0, count = 0, line = 1, col = 1;

    while (sql[i] != '\0' && sql[i] != '\n') {
        if (isspace((unsigned char)sql[i])) {
            i++;
            col++;
            continue;
        }

        if (count >= capacity - 1) {
            snprintf(error, error_size, "Too many tokens (limit %d)",
                     capacity - 1);
            return -1;
        }

        int start_col = col, j = 0;
        char value[MAX_TOKEN_LEN] = {0};
        TokenType type;
        unsigned char c = (unsigned char)sql[i];

        if (isalpha(c) || c == '_') {
            while (isalnum((unsigned char)sql[i]) || sql[i] == '_') {
                if (j < MAX_TOKEN_LEN - 1)
                    value[j++] = (char)toupper((unsigned char)sql[i]);
                i++;
                col++;
            }
            type = is_keyword(value) ? TOK_KEYWORD : TOK_IDENTIFIER;

        } else if (isdigit(c)) {
            int dots = 0;
            while (isdigit((unsigned char)sql[i]) || sql[i] == '.') {
                if (sql[i] == '.') dots++;
                if (j < MAX_TOKEN_LEN - 1) value[j++] = sql[i];
                i++;
                col++;
            }
            if (dots > 1) {
                set_error(error, error_size, "Malformed numeric literal",
                          line, start_col);
                return -1;
            }
            type = TOK_NUMBER;

        } else if (c == '\'') {
            i++;
            col++;
            int closed = 0;

            while (sql[i] != '\0' && sql[i] != '\n') {
                if (sql[i] == '\'') {
                    if (sql[i + 1] == '\'') {
                        if (j < MAX_TOKEN_LEN - 1) value[j++] = '\'';
                        i += 2;
                        col += 2;
                        continue;
                    }
                    i++;
                    col++;
                    closed = 1;
                    break;
                }
                if (j < MAX_TOKEN_LEN - 1) value[j++] = sql[i];
                i++;
                col++;
            }

            if (!closed) {
                set_error(error, error_size, "Unterminated string literal",
                          line, start_col);
                return -1;
            }
            type = TOK_STRING;

        } else if (strchr("(),.*;", c)) {
            value[0] = (char)c;
            value[1] = '\0';
            j = 1;
            i++;
            col++;

            switch (c) {
                case '*': type = TOK_STAR; break;
                case ',': type = TOK_COMMA; break;
                case '.': type = TOK_DOT; break;
                case '(': type = TOK_LPAREN; break;
                case ')': type = TOK_RPAREN; break;
                default: type = TOK_SEMICOLON; break;
            }

        } else if (strchr("=<>!", c)) {
            value[j++] = (char)c;
            i++;
            col++;

            if ((sql[i] == '=' &&
                 (c == '<' || c == '>' || c == '!')) ||
                (c == '<' && sql[i] == '>')) {
                value[j++] = sql[i++];
                col++;
            }

            value[j] = '\0';

            if (strcmp(value, "!") == 0) {
                set_error(error, error_size, "Invalid operator '!'",
                          line, start_col);
                return -1;
            }
            type = TOK_OPERATOR;

        } else if (strchr("+-/", c)) {
            value[0] = (char)c;
            value[1] = '\0';
            j = 1;
            i++;
            col++;
            type = TOK_OPERATOR;

        } else {
            char msg[80];
            snprintf(msg, sizeof(msg), "Invalid character '%c'", c);
            set_error(error, error_size, msg, line, col);
            return -1;
        }

        value[j] = '\0';
        tokens[count].type = type;
        snprintf(tokens[count].value, MAX_TOKEN_LEN, "%s", value);
        tokens[count].line = line;
        tokens[count].column = start_col;
        count++;
    }

    tokens[count].type = TOK_EOF;
    tokens[count].value[0] = '\0';
    tokens[count].line = line;
    tokens[count].column = col;

    return count + 1;
}
