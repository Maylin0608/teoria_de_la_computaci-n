/*
 * semantic.h - Semantic analyzer (type checker + scope resolver).
 *
 * Input : the AST produced by the parser.
 * Output: the same AST, annotated in place:
 *           - every expression node gets its `type` (int | bool),
 *           - every Declaration / Variable / Assignment gets `storage`,
 *             the unique name used for that variable in the TAC
 *             (shadowed variables are renamed "x.1", "x.2", ...),
 *         plus a symbol table listing every declared variable.
 *
 * Rules enforced (each violation is one diagnostic with line/column):
 *   R1 a variable must be declared before it is used or assigned;
 *   R2 a name cannot be declared twice in the same scope;
 *   R3 an assignment / initialiser must have the variable's type;
 *   R4 operators must be applied to operands of the right type;
 *   R5 conditions of if / while must be bool.
 */
#ifndef MINILANG_SEMANTIC_H
#define MINILANG_SEMANTIC_H

#include <stdio.h>

#include "../parser/ast.h"

typedef struct {
    char *name;     /* source name                    */
    char *storage;  /* unique TAC name                */
    Type type;
    int scope_depth;
    int line, col;  /* declaration position           */
} Symbol;

typedef struct {
    Symbol *symbols; /* every symbol ever declared, in declaration order */
    int symbol_count;
    int undeclared;  /* R1 */
    int duplicates;  /* R2 */
    int type_errors; /* R3 + R4 */
    int bad_conditions; /* R5 */
    int error_count; /* sum of the four counters */
} SemanticResult;

SemanticResult analyze_program(Ast *program);
void semantic_result_free(SemanticResult *r);

/* Writes semantic.json: status, error counters and the symbol table. */
void semantic_write_json(FILE *out, const SemanticResult *r);

/* Writes the human-readable summary shown in the course slides. */
void semantic_write_summary(FILE *out, const SemanticResult *r);

#endif
