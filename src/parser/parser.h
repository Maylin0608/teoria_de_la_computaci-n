/*
 * parser.h - Recursive-descent parser for Mini-Lang.
 *
 * Consumes the token stream produced by the lexer and builds an AST
 * (see ast.h). The grammar (EBNF, see docs/language-spec.md) is LL(1),
 * so each non-terminal maps to one C function and a single token of
 * look-ahead decides every production.
 *
 * Error handling: on an unexpected token the parser reports
 *   file:line:col: syntax error: expected X, found Y
 * then recovers in panic mode (skips to the next ';' or '}' or statement
 * keyword) so that several syntax errors can be reported in one run.
 */
#ifndef MINILANG_PARSER_H
#define MINILANG_PARSER_H

#include "../lexer/lexer.h"
#include "ast.h"

typedef struct {
    Ast *program;    /* never NULL; may be partial when error_count > 0 */
    int error_count;
} ParseResult;

ParseResult parse_program(const TokenList *tokens);

#endif
