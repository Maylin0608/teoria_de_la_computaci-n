/*
 * lexer.h - Lexical analyzer (scanner) for Mini-Lang.
 *
 * The scanner turns the characters of a .src file into a flat array of
 * tokens. Every token carries its kind, its exact spelling (lexeme), the
 * integer value for literals, and the line/column where it starts.
 *
 * Regular definitions recognised (longest match, keywords win over IDs):
 *   ID      = [a-zA-Z_][a-zA-Z0-9_]*
 *   INT_LIT = [0-9]+
 *   ops     = + - * / % < <= > >= == != = && || ! ; , ( ) { }
 *   comment = "//" ...end of line   |   "/" "*" ... "*" "/"
 *
 * The token stream always ends with exactly one TOK_EOF token.
 */
#ifndef MINILANG_LEXER_H
#define MINILANG_LEXER_H

#include <stdio.h>

typedef enum {
    /* keywords */
    TOK_INT, TOK_BOOL, TOK_IF, TOK_ELSE, TOK_WHILE, TOK_PRINT,
    TOK_TRUE, TOK_FALSE,
    /* identifiers and literals */
    TOK_ID, TOK_INT_LIT,
    /* arithmetic operators */
    TOK_PLUS, TOK_MINUS, TOK_STAR, TOK_SLASH, TOK_PERCENT,
    /* relational operators */
    TOK_LT, TOK_LE, TOK_GT, TOK_GE, TOK_EQ, TOK_NE,
    /* logical operators */
    TOK_AND, TOK_OR, TOK_NOT,
    /* assignment and delimiters */
    TOK_ASSIGN, TOK_SEMI, TOK_COMMA, TOK_LPAREN, TOK_RPAREN,
    TOK_LBRACE, TOK_RBRACE,
    TOK_EOF,
    TOK_COUNT
} TokenKind;

typedef struct {
    TokenKind kind;
    char *lexeme;   /* exact source spelling, heap allocated */
    long value;     /* numeric value for TOK_INT_LIT, else 0  */
    int line;       /* 1-based */
    int col;        /* 1-based */
} Token;

typedef struct {
    Token *tokens;
    int count;
    int error_count; /* number of lexical errors reported */
} TokenList;

/* Scans the whole source text. Errors are reported to stderr and counted;
 * scanning continues after an error so that several can be reported. */
TokenList lex_source(const char *source);

void token_list_free(TokenList *list);

/* Symbolic name of a token kind, e.g. "IDENTIFIER", "LESS_EQUAL". */
const char *token_kind_name(TokenKind kind);

/* Human-readable spelling for messages, e.g. "'<='", "identifier". */
const char *token_kind_spelling(TokenKind kind);

/* Writes the token list as a JSON array (the tokens.json artifact). */
void tokens_write_json(FILE *out, const TokenList *list);

#endif
