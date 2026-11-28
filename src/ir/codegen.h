/*
 * codegen.h - Translation of a validated AST into Three-Address Code.
 *
 * Precondition: analyze_program() returned error_count == 0 for `program`,
 * so every expression has a type and every variable has a storage name.
 *
 * Translation scheme (syntax-directed):
 *   expressions in a value context  -> gen_value(): returns an operand,
 *                                      emitting temporaries t1, t2, ...
 *   expressions in a control context-> gen_cond(): jumping code with
 *                                      short-circuit && / || / !
 *   statements                      -> gen_stmt(): labels L1, L2, ...
 */
#ifndef MINILANG_CODEGEN_H
#define MINILANG_CODEGEN_H

#include "../parser/ast.h"
#include "tac.h"

TacProgram generate_tac(const Ast *program);

#endif
