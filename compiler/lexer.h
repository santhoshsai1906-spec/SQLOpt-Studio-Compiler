#ifndef LEXER_H
#define LEXER_H

#define MAX_TOKENS 500
#define MAX_TOKEN_LEN 128

typedef enum {
    TOK_EOF, TOK_IDENTIFIER, TOK_NUMBER, TOK_STRING,
    TOK_KEYWORD, TOK_OPERATOR, TOK_STAR, TOK_COMMA,
    TOK_DOT, TOK_LPAREN, TOK_RPAREN, TOK_SEMICOLON
} TokenType;

typedef struct {
    TokenType type;
    char value[MAX_TOKEN_LEN];
    int line;
    int column;
} Token;

int tokenize(const char *sql, Token tokens[], int capacity,
             char *error, int error_size);
const char *token_type_name(TokenType type);

#endif
