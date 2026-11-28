/*
 * parser.c - LL(1) recursive-descent parser.
 *
 * Grammar implemented (one function per non-terminal):
 *
 *   program    -> stmt* EOF
 *   stmt       -> decl | assign | if | while | print | block
 *   decl       -> type declarator { "," declarator } ";"
 *   declarator -> ID [ "=" expr ]
 *   type       -> "int" | "bool"
 *   assign     -> ID "=" expr ";"
 *   if         -> "if" "(" expr ")" block [ "else" ( block | if ) ]
 *   while      -> "while" "(" expr ")" block
 *   print      -> "print" "(" expr ")" ";"
 *   block      -> "{" stmt* "}"
 *
 *   expr       -> or
 *   or         -> and { "||" and }
 *   and        -> equality { "&&" equality }
 *   equality   -> relational { ("==" | "!=") relational }
 *   relational -> additive { ("<" | "<=" | ">" | ">=") additive }
 *   additive   -> term { ("+" | "-") term }
 *   term       -> unary { ("*" | "/" | "%") unary }
 *   unary      -> ("!" | "-") unary | primary
 *   primary    -> INT_LIT | "true" | "false" | ID | "(" expr ")"
 *
 * The { ... } loops build left-leaning trees, which gives every binary
 * operator left associativity; the nesting of the rules gives precedence.
 */
#include "parser.h"

#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include "../common/util.h"

#define MAX_SYNTAX_ERRORS 20

typedef struct {
    const Token *toks;
    int pos;
    int error_count;
    jmp_buf recover; /* jump target used for panic-mode recovery */
} Parser;

static const Token *cur(Parser *p) { return &p->toks[p->pos]; }
static int check(Parser *p, TokenKind k) { return cur(p)->kind == k; }

static const Token *advance(Parser *p) {
    const Token *t = cur(p);
    if (t->kind != TOK_EOF) p->pos++;
    return t;
}

static int match(Parser *p, TokenKind k) {
    if (!check(p, k)) return 0;
    advance(p);
    return 1;
}

static void describe(const Token *t, char *buf, size_t n) {
    if (t->kind == TOK_EOF) snprintf(buf, n, "end of file");
    else if (t->kind == TOK_ID) snprintf(buf, n, "identifier '%s'", t->lexeme);
    else if (t->kind == TOK_INT_LIT) snprintf(buf, n, "number '%s'", t->lexeme);
    else snprintf(buf, n, "'%s'", t->lexeme);
}

/* Reports a syntax error at the current token and unwinds to the
 * statement loop, which resynchronises. Never returns. */
static void syntax_error_at(Parser *p, int line, int col, const char *expected) {
    char found[160];
    describe(cur(p), found, sizeof found);
    diag_error("syntax", line, col, "expected %s, found %s", expected, found);
    p->error_count++;
    longjmp(p->recover, 1);
}

static void syntax_error(Parser *p, const char *expected) {
    syntax_error_at(p, cur(p)->line, cur(p)->col, expected);
}

static const Token *expect(Parser *p, TokenKind k, const char *context) {
    if (!check(p, k)) {
        char what[160];
        snprintf(what, sizeof what, "%s%s", token_kind_spelling(k), context);
        if (k == TOK_SEMI && p->pos > 0) {
            /* A missing ';' is reported right after the previous token,
             * which is where the programmer forgot it. If the next token
             * is already on a new line, we assume the ';' was simply
             * forgotten (phrase-level recovery: insert it virtually) and
             * keep parsing without skipping any tokens. */
            const Token *prev = &p->toks[p->pos - 1];
            int line = prev->line, col = prev->col + (int)strlen(prev->lexeme);
            if (cur(p)->line > prev->line) {
                char found[160];
                describe(cur(p), found, sizeof found);
                diag_error("syntax", line, col, "expected %s, found %s", what, found);
                p->error_count++;
                if (p->error_count >= MAX_SYNTAX_ERRORS) longjmp(p->recover, 1);
                return prev;
            }
            syntax_error_at(p, line, col, what);
        }
        syntax_error(p, what);
    }
    return advance(p);
}

/* ------------------------------------------------------------ expressions */

static Ast *parse_expr(Parser *p);

static Ast *make_binary(OpKind op, const Token *t, Ast *l, Ast *r) {
    Ast *n = ast_new(AST_BINARY, t->line, t->col);
    n->op = op;
    n->left = l;
    n->right = r;
    return n;
}

static Ast *parse_primary(Parser *p) {
    const Token *t = cur(p);
    switch (t->kind) {
    case TOK_INT_LIT: {
        advance(p);
        Ast *n = ast_new(AST_INT_LIT, t->line, t->col);
        n->int_value = t->value;
        return n;
    }
    case TOK_TRUE:
    case TOK_FALSE: {
        advance(p);
        Ast *n = ast_new(AST_BOOL_LIT, t->line, t->col);
        n->int_value = t->kind == TOK_TRUE;
        return n;
    }
    case TOK_ID: {
        advance(p);
        Ast *n = ast_new(AST_VAR, t->line, t->col);
        n->name = xstrdup(t->lexeme);
        return n;
    }
    case TOK_LPAREN: {
        advance(p);
        Ast *e = parse_expr(p);
        expect(p, TOK_RPAREN, " to close '('");
        return e;
    }
    default:
        syntax_error(p, "an expression (number, true, false, identifier or '(')");
        return NULL; /* unreachable */
    }
}

static Ast *parse_unary(Parser *p) {
    const Token *t = cur(p);
    if (t->kind == TOK_NOT || t->kind == TOK_MINUS) {
        advance(p);
        Ast *n = ast_new(AST_UNARY, t->line, t->col);
        n->op = t->kind == TOK_NOT ? OP_NOT : OP_NEG;
        n->left = parse_unary(p);
        return n;
    }
    return parse_primary(p);
}

/* Table-driven binary levels, from lowest to highest precedence. */
typedef struct {
    TokenKind tok;
    OpKind op;
} OpMap;

static const OpMap LEVEL_OR[] = {{TOK_OR, OP_OR}};
static const OpMap LEVEL_AND[] = {{TOK_AND, OP_AND}};
static const OpMap LEVEL_EQ[] = {{TOK_EQ, OP_EQ}, {TOK_NE, OP_NE}};
static const OpMap LEVEL_REL[] = {{TOK_LT, OP_LT}, {TOK_LE, OP_LE}, {TOK_GT, OP_GT}, {TOK_GE, OP_GE}};
static const OpMap LEVEL_ADD[] = {{TOK_PLUS, OP_ADD}, {TOK_MINUS, OP_SUB}};
static const OpMap LEVEL_MUL[] = {{TOK_STAR, OP_MUL}, {TOK_SLASH, OP_DIV}, {TOK_PERCENT, OP_MOD}};

static const struct {
    const OpMap *ops;
    int count;
} LEVELS[] = {
    {LEVEL_OR, 1}, {LEVEL_AND, 1}, {LEVEL_EQ, 2}, {LEVEL_REL, 4}, {LEVEL_ADD, 2}, {LEVEL_MUL, 3},
};
#define LEVEL_COUNT ((int)(sizeof LEVELS / sizeof LEVELS[0]))

static Ast *parse_level(Parser *p, int level) {
    if (level == LEVEL_COUNT) return parse_unary(p);
    Ast *left = parse_level(p, level + 1);
    for (;;) {
        const Token *t = cur(p);
        int found = -1;
        for (int i = 0; i < LEVELS[level].count; i++)
            if (LEVELS[level].ops[i].tok == t->kind) found = i;
        if (found < 0) return left;
        advance(p);
        Ast *right = parse_level(p, level + 1);
        left = make_binary(LEVELS[level].ops[found].op, t, left, right);
    }
}

static Ast *parse_expr(Parser *p) { return parse_level(p, 0); }

/* ------------------------------------------------------------- statements */

static void parse_statement(Parser *p, Ast *list);

static Ast *parse_block(Parser *p) {
    const Token *open = expect(p, TOK_LBRACE, " to start a block");
    Ast *block = ast_new(AST_BLOCK, open->line, open->col);
    while (!check(p, TOK_RBRACE) && !check(p, TOK_EOF)) parse_statement(p, block);
    expect(p, TOK_RBRACE, " to close the block");
    return block;
}

static Ast *parse_condition(Parser *p, const char *keyword) {
    char ctx[64];
    snprintf(ctx, sizeof ctx, " after '%s'", keyword);
    expect(p, TOK_LPAREN, ctx);
    Ast *cond = parse_expr(p);
    expect(p, TOK_RPAREN, " after the condition");
    return cond;
}

static Ast *parse_if(Parser *p) {
    const Token *kw = advance(p); /* 'if' */
    Ast *n = ast_new(AST_IF, kw->line, kw->col);
    n->left = parse_condition(p, "if");
    n->body = parse_block(p);
    if (match(p, TOK_ELSE)) n->else_body = check(p, TOK_IF) ? parse_if(p) : parse_block(p);
    return n;
}

static void parse_declaration(Parser *p, Ast *list) {
    const Token *ty = advance(p); /* 'int' | 'bool' */
    do {
        const Token *id = expect(p, TOK_ID, " (variable name) in declaration");
        Ast *d = ast_new(AST_DECL, id->line, id->col);
        d->decl_type = ty->kind == TOK_INT ? TYPE_INT : TYPE_BOOL;
        d->name = xstrdup(id->lexeme);
        if (match(p, TOK_ASSIGN)) d->left = parse_expr(p);
        ast_add_child(list, d);
    } while (match(p, TOK_COMMA));
    expect(p, TOK_SEMI, " after declaration");
}

/* Parses one statement and appends it (or, for multi-variable
 * declarations, several Declaration nodes) to `list`. */
static void parse_statement_inner(Parser *p, Ast *list) {
    const Token *t = cur(p);
    switch (t->kind) {
    case TOK_INT:
    case TOK_BOOL:
        parse_declaration(p, list);
        return;
    case TOK_ID: {
        advance(p);
        Ast *n = ast_new(AST_ASSIGN, t->line, t->col);
        n->name = xstrdup(t->lexeme);
        expect(p, TOK_ASSIGN, " in assignment");
        n->left = parse_expr(p);
        expect(p, TOK_SEMI, " after assignment");
        ast_add_child(list, n);
        return;
    }
    case TOK_IF:
        ast_add_child(list, parse_if(p));
        return;
    case TOK_WHILE: {
        advance(p);
        Ast *n = ast_new(AST_WHILE, t->line, t->col);
        n->left = parse_condition(p, "while");
        n->body = parse_block(p);
        ast_add_child(list, n);
        return;
    }
    case TOK_PRINT: {
        advance(p);
        Ast *n = ast_new(AST_PRINT, t->line, t->col);
        expect(p, TOK_LPAREN, " after 'print'");
        n->left = parse_expr(p);
        expect(p, TOK_RPAREN, " after print argument");
        expect(p, TOK_SEMI, " after print statement");
        ast_add_child(list, n);
        return;
    }
    case TOK_LBRACE:
        ast_add_child(list, parse_block(p));
        return;
    default:
        syntax_error(p, "a statement (declaration, assignment, if, while, print or block)");
    }
}

/* Panic-mode recovery: skip tokens until a likely statement boundary. */
static void synchronize(Parser *p) {
    while (!check(p, TOK_EOF)) {
        TokenKind k = cur(p)->kind;
        if (k == TOK_SEMI) {
            advance(p);
            return;
        }
        if (k == TOK_RBRACE || k == TOK_IF || k == TOK_WHILE || k == TOK_PRINT ||
            k == TOK_INT || k == TOK_BOOL || k == TOK_LBRACE)
            return;
        advance(p);
    }
}

static void parse_statement(Parser *p, Ast *list) {
    jmp_buf saved;
    memcpy(saved, p->recover, sizeof saved);
    int start = p->pos;
    if (setjmp(p->recover) == 0) {
        parse_statement_inner(p, list);
    } else {
        if (p->error_count >= MAX_SYNTAX_ERRORS) {
            memcpy(p->recover, saved, sizeof saved);
            longjmp(p->recover, 2);
        }
        if (p->pos == start) advance(p); /* guarantee progress */
        synchronize(p);
    }
    memcpy(p->recover, saved, sizeof saved);
}

ParseResult parse_program(const TokenList *tokens) {
    Parser p = {.toks = tokens->tokens, .pos = 0, .error_count = 0};
    Ast *prog = ast_new(AST_PROGRAM, 1, 1);
    if (setjmp(p.recover) == 0) {
        while (!check(&p, TOK_EOF)) {
            if (check(&p, TOK_RBRACE)) {
                /* stray '}' at top level */
                char found[16];
                snprintf(found, sizeof found, "'}'");
                diag_error("syntax", cur(&p)->line, cur(&p)->col,
                           "unmatched %s (no block is open)", found);
                p.error_count++;
                advance(&p);
                continue;
            }
            parse_statement(&p, prog);
        }
    } else {
        fprintf(stderr, "%s: too many syntax errors, stopping\n", g_source_name);
    }
    ParseResult r = {prog, p.error_count};
    return r;
}
