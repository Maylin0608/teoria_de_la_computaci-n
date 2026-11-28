/*
 * ast.h - Abstract Syntax Tree for Mini-Lang.
 *
 * Contract between phases:
 *   - The parser builds the tree and fills kind, line, col and the
 *     syntactic fields. It leaves `type` = TYPE_UNKNOWN and
 *     `storage` = NULL.
 *   - The semantic analyzer fills `type` on every expression and
 *     `storage` (the unique TAC variable name) on every declaration and
 *     variable reference. Code generation only runs on a tree where the
 *     analyzer reported zero errors, so it may rely on both fields.
 */
#ifndef MINILANG_AST_H
#define MINILANG_AST_H

#include <stdio.h>

typedef enum { TYPE_UNKNOWN, TYPE_INT, TYPE_BOOL, TYPE_ERROR } Type;

const char *type_name(Type t);

typedef enum {
    /* expressions */
    AST_INT_LIT,   /* int_value                          */
    AST_BOOL_LIT,  /* int_value (0 = false, 1 = true)    */
    AST_VAR,       /* name                               */
    AST_UNARY,     /* op, left                           */
    AST_BINARY,    /* op, left, right                    */
    /* statements */
    AST_PROGRAM,   /* children = statement list          */
    AST_BLOCK,     /* children = statement list          */
    AST_DECL,      /* decl_type, name, left = init|NULL  */
    AST_ASSIGN,    /* name, left = value                 */
    AST_IF,        /* left = cond, body = then, else_body = else|NULL */
    AST_WHILE,     /* left = cond, body = loop body      */
    AST_PRINT      /* left = value                       */
} AstKind;

typedef enum {
    OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
    OP_LT, OP_LE, OP_GT, OP_GE, OP_EQ, OP_NE,
    OP_AND, OP_OR,
    OP_NEG, OP_NOT
} OpKind;

/* Spelling of an operator in source and in TAC ("+", "<=", "&&", ...). */
const char *op_spelling(OpKind op);

typedef struct Ast Ast;
struct Ast {
    AstKind kind;
    int line, col;

    /* expression data */
    OpKind op;
    long int_value;
    Ast *left, *right;

    /* names: variable reference, assignment target, declared name */
    char *name;
    Type decl_type;

    /* statements */
    Ast *body, *else_body;
    Ast **children;
    int child_count;

    /* filled by semantic analysis */
    Type type;
    char *storage;
};

Ast *ast_new(AstKind kind, int line, int col);
void ast_add_child(Ast *parent, Ast *child);
void ast_free(Ast *node);

/* Writes the tree as JSON (the ast.json artifact). Includes semantic
 * annotations (type, storage) when they are present. */
void ast_write_json(FILE *out, const Ast *node);

/* Writes an indented tree view like the one in the course slides. */
void ast_write_tree(FILE *out, const Ast *node);

#endif
