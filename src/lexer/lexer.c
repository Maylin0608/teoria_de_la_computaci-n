/*
 * lexer.c - Hand-written DFA-style scanner for Mini-Lang.
 *
 * The scanner is a direct implementation of the regular definitions in
 * lexer.h: each branch of next_token() corresponds to one state of the
 * minimal DFA, and two-character operators are recognised with one
 * character of look-ahead (maximal munch).
 */
#include "lexer.h"

#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "../common/util.h"

static const struct {
    const char *name;
    const char *spelling;
} KIND_INFO[TOK_COUNT] = {
    [TOK_INT] = {"INT", "'int'"},
    [TOK_BOOL] = {"BOOL", "'bool'"},
    [TOK_IF] = {"IF", "'if'"},
    [TOK_ELSE] = {"ELSE", "'else'"},
    [TOK_WHILE] = {"WHILE", "'while'"},
    [TOK_PRINT] = {"PRINT", "'print'"},
    [TOK_TRUE] = {"TRUE", "'true'"},
    [TOK_FALSE] = {"FALSE", "'false'"},
    [TOK_ID] = {"IDENTIFIER", "identifier"},
    [TOK_INT_LIT] = {"NUMBER", "integer literal"},
    [TOK_PLUS] = {"PLUS", "'+'"},
    [TOK_MINUS] = {"MINUS", "'-'"},
    [TOK_STAR] = {"STAR", "'*'"},
    [TOK_SLASH] = {"SLASH", "'/'"},
    [TOK_PERCENT] = {"PERCENT", "'%'"},
    [TOK_LT] = {"LESS", "'<'"},
    [TOK_LE] = {"LESS_EQUAL", "'<='"},
    [TOK_GT] = {"GREATER", "'>'"},
    [TOK_GE] = {"GREATER_EQUAL", "'>='"},
    [TOK_EQ] = {"EQUAL", "'=='"},
    [TOK_NE] = {"NOT_EQUAL", "'!='"},
    [TOK_AND] = {"AND", "'&&'"},
    [TOK_OR] = {"OR", "'||'"},
    [TOK_NOT] = {"NOT", "'!'"},
    [TOK_ASSIGN] = {"ASSIGN", "'='"},
    [TOK_SEMI] = {"SEMICOLON", "';'"},
    [TOK_COMMA] = {"COMMA", "','"},
    [TOK_LPAREN] = {"LPAREN", "'('"},
    [TOK_RPAREN] = {"RPAREN", "')'"},
    [TOK_LBRACE] = {"LBRACE", "'{'"},
    [TOK_RBRACE] = {"RBRACE", "'}'"},
    [TOK_EOF] = {"EOF", "end of file"},
};

static const struct {
    const char *word;
    TokenKind kind;
} KEYWORDS[] = {
    {"int", TOK_INT},     {"bool", TOK_BOOL},   {"if", TOK_IF},
    {"else", TOK_ELSE},   {"while", TOK_WHILE}, {"print", TOK_PRINT},
    {"true", TOK_TRUE},   {"false", TOK_FALSE},
};

const char *token_kind_name(TokenKind kind) { return KIND_INFO[kind].name; }
const char *token_kind_spelling(TokenKind kind) { return KIND_INFO[kind].spelling; }

typedef struct {
    const char *src;
    size_t pos;
    int line, col;
    TokenList list;
    int cap;
} Scanner;

static char peek(const Scanner *s, int ahead) { return s->src[s->pos + ahead]; }

static char advance(Scanner *s) {
    char c = s->src[s->pos++];
    if (c == '\n') {
        s->line++;
        s->col = 1;
    } else {
        s->col++;
    }
    return c;
}

static void push(Scanner *s, TokenKind kind, size_t start, int line, int col, long value) {
    if (s->list.count == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 64;
        s->list.tokens = xrealloc(s->list.tokens, sizeof(Token) * (size_t)s->cap);
    }
    Token *t = &s->list.tokens[s->list.count++];
    t->kind = kind;
    t->lexeme = kind == TOK_EOF ? xstrdup("") : xstrndup(s->src + start, s->pos - start);
    t->value = value;
    t->line = line;
    t->col = col;
}

static void lex_error(Scanner *s, int line, int col, const char *fmt, const char *arg) {
    diag_error("lexical", line, col, fmt, arg);
    s->list.error_count++;
}

/* Skips whitespace and comments. Returns 0 on an unterminated comment. */
static void skip_trivia(Scanner *s) {
    for (;;) {
        char c = peek(s, 0);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance(s);
        } else if (c == '/' && peek(s, 1) == '/') {
            while (peek(s, 0) && peek(s, 0) != '\n') advance(s);
        } else if (c == '/' && peek(s, 1) == '*') {
            int line = s->line, col = s->col;
            advance(s);
            advance(s);
            while (peek(s, 0) && !(peek(s, 0) == '*' && peek(s, 1) == '/')) advance(s);
            if (!peek(s, 0)) {
                lex_error(s, line, col, "unterminated block comment%s",
                          " (missing '*/')");
                return;
            }
            advance(s);
            advance(s);
        } else {
            return;
        }
    }
}

/* Two-character operator table: first char, second char, kind. */
static const struct {
    char a, b;
    TokenKind kind;
} TWO_CHAR[] = {
    {'<', '=', TOK_LE}, {'>', '=', TOK_GE}, {'=', '=', TOK_EQ},
    {'!', '=', TOK_NE}, {'&', '&', TOK_AND}, {'|', '|', TOK_OR},
};

static const struct {
    char c;
    TokenKind kind;
} ONE_CHAR[] = {
    {'+', TOK_PLUS},   {'-', TOK_MINUS},  {'*', TOK_STAR},   {'/', TOK_SLASH},
    {'%', TOK_PERCENT}, {'<', TOK_LT},    {'>', TOK_GT},     {'!', TOK_NOT},
    {'=', TOK_ASSIGN}, {';', TOK_SEMI},   {',', TOK_COMMA},  {'(', TOK_LPAREN},
    {')', TOK_RPAREN}, {'{', TOK_LBRACE}, {'}', TOK_RBRACE},
};

/* Scans one token starting at the current position (trivia already skipped). */
static void next_token(Scanner *s) {
    size_t start = s->pos;
    int line = s->line, col = s->col;
    char c = peek(s, 0);

    /* Identifiers and keywords: [a-zA-Z_][a-zA-Z0-9_]* */
    if (isalpha((unsigned char)c) || c == '_') {
        while (isalnum((unsigned char)peek(s, 0)) || peek(s, 0) == '_') advance(s);
        size_t len = s->pos - start;
        TokenKind kind = TOK_ID;
        for (size_t i = 0; i < sizeof KEYWORDS / sizeof KEYWORDS[0]; i++) {
            if (strlen(KEYWORDS[i].word) == len &&
                strncmp(KEYWORDS[i].word, s->src + start, len) == 0) {
                kind = KEYWORDS[i].kind;
                break;
            }
        }
        push(s, kind, start, line, col, 0);
        return;
    }

    /* Integer literals: [0-9]+ (must fit in a 32-bit signed int) */
    if (isdigit((unsigned char)c)) {
        long value = 0;
        int overflow = 0;
        while (isdigit((unsigned char)peek(s, 0))) {
            value = value * 10 + (advance(s) - '0');
            if (value > INT_MAX) overflow = 1, value = INT_MAX;
        }
        if (isalpha((unsigned char)peek(s, 0)) || peek(s, 0) == '_') {
            /* e.g. "12abc": consume the rest so we report it once */
            while (isalnum((unsigned char)peek(s, 0)) || peek(s, 0) == '_') advance(s);
            char *bad = xstrndup(s->src + start, s->pos - start);
            lex_error(s, line, col, "malformed number '%s' (identifiers cannot start with a digit)", bad);
            free(bad);
            return;
        }
        if (overflow) {
            char *bad = xstrndup(s->src + start, s->pos - start);
            lex_error(s, line, col, "integer literal '%s' is too large (max 2147483647)", bad);
            free(bad);
        }
        push(s, TOK_INT_LIT, start, line, col, value);
        return;
    }

    /* Operators and delimiters: maximal munch on two characters first. */
    for (size_t i = 0; i < sizeof TWO_CHAR / sizeof TWO_CHAR[0]; i++) {
        if (c == TWO_CHAR[i].a && peek(s, 1) == TWO_CHAR[i].b) {
            advance(s);
            advance(s);
            push(s, TWO_CHAR[i].kind, start, line, col, 0);
            return;
        }
    }
    for (size_t i = 0; i < sizeof ONE_CHAR / sizeof ONE_CHAR[0]; i++) {
        if (c == ONE_CHAR[i].c) {
            advance(s);
            push(s, ONE_CHAR[i].kind, start, line, col, 0);
            return;
        }
    }

    advance(s);
    if (c == '&' || c == '|') {
        char buf[2] = {c, 0};
        lex_error(s, line, col, "unexpected character '%s' (did you mean '&&' or '||'?)", buf);
    } else if (isprint((unsigned char)c)) {
        char buf[2] = {c, 0};
        lex_error(s, line, col, "unexpected character '%s'", buf);
    } else {
        char buf[8];
        snprintf(buf, sizeof buf, "0x%02x", (unsigned char)c);
        lex_error(s, line, col, "unexpected byte %s", buf);
    }
}

TokenList lex_source(const char *source) {
    Scanner s = {.src = source, .pos = 0, .line = 1, .col = 1};
    for (;;) {
        skip_trivia(&s);
        if (!peek(&s, 0)) break;
        next_token(&s);
    }
    push(&s, TOK_EOF, s.pos, s.line, s.col, 0);
    return s.list;
}

void token_list_free(TokenList *list) {
    for (int i = 0; i < list->count; i++) free(list->tokens[i].lexeme);
    free(list->tokens);
    list->tokens = NULL;
    list->count = 0;
}

void tokens_write_json(FILE *out, const TokenList *list) {
    fputs("[\n", out);
    for (int i = 0; i < list->count; i++) {
        const Token *t = &list->tokens[i];
        fputs("  {\"type\": ", out);
        json_string(out, token_kind_name(t->kind));
        fputs(", \"lexeme\": ", out);
        json_string(out, t->lexeme);
        fprintf(out, ", \"line\": %d, \"col\": %d}%s\n", t->line, t->col,
                i + 1 < list->count ? "," : "");
    }
    fputs("]\n", out);
}
