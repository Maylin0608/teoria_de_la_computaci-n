/*
 * tac.h - Three-Address Code (TAC): the intermediate representation.
 *
 * This header is the single contract shared by the code generator
 * (which builds a TacProgram and writes it as a .tac file) and the
 * runtime (which reads a .tac file back into a TacProgram and runs it).
 *
 * Textual instruction set (one instruction per line, '#' starts a comment):
 *
 *   decl int x | decl bool x     declare x and set it to 0 / false
 *   x := a                       copy
 *   x := a OP b                  OP in + - * / % < <= > >= == !=
 *   x := OP a                    OP in - (negate) ! (logical not)
 *   goto L                       unconditional jump
 *   if a goto L                  jump when a is true (non-zero)
 *   ifFalse a goto L             jump when a is false (zero)
 *   if a REL b goto L            jump when (a REL b),  REL in < <= > >= == !=
 *   ifFalse a REL b goto L       jump when !(a REL b)
 *   L:                           label (may prefix an instruction: "L1: x := 1")
 *   print a                      print an int followed by a newline
 *   printb a                     print a bool as "true"/"false" + newline
 *   halt                         stop execution
 *
 * Operands a, b are variables (user variables or temporaries t1, t2, ...)
 * or constants: decimal integers (optionally negative), true, false.
 */
#ifndef MINILANG_TAC_H
#define MINILANG_TAC_H

#include <stdio.h>

typedef enum {
    TAC_DECL,      /* decl <type> dst                  */
    TAC_COPY,      /* dst := a                         */
    TAC_BINARY,    /* dst := a op b                    */
    TAC_UNARY,     /* dst := op a                      */
    TAC_GOTO,      /* goto label                       */
    TAC_IF,        /* if a goto label                  */
    TAC_IFFALSE,   /* ifFalse a goto label             */
    TAC_IF_REL,    /* if a op b goto label             */
    TAC_IFFALSE_REL, /* ifFalse a op b goto label      */
    TAC_LABEL,     /* label:                           */
    TAC_PRINT,     /* print a                          */
    TAC_PRINTB,    /* printb a                         */
    TAC_HALT       /* halt                             */
} TacOpcode;

typedef enum {
    TOP_ADD, TOP_SUB, TOP_MUL, TOP_DIV, TOP_MOD,
    TOP_LT, TOP_LE, TOP_GT, TOP_GE, TOP_EQ, TOP_NE,
    TOP_NEG, TOP_NOT
} TacOperator;

typedef enum { OPND_NONE, OPND_VAR, OPND_CONST } OperandKind;

typedef struct {
    OperandKind kind;
    char *name;   /* OPND_VAR                                    */
    long value;   /* OPND_CONST                                  */
    int is_bool;  /* OPND_CONST written as true/false            */
    int slot;     /* runtime: index of the variable (-1 = none)  */
} Operand;

typedef struct {
    TacOpcode opcode;
    TacOperator op;     /* TAC_BINARY, TAC_UNARY, TAC_IF*_REL */
    char *dst;          /* TAC_DECL, TAC_COPY, TAC_BINARY, TAC_UNARY */
    int dst_slot;       /* runtime slot for dst                     */
    int decl_is_bool;   /* TAC_DECL                                 */
    Operand a, b;
    char *label;        /* TAC_GOTO, TAC_IF*, TAC_LABEL            */
    int target;         /* runtime: instruction index of label      */
    int text_line;      /* line in the .tac file (reader only)      */
} TacInstr;

typedef struct {
    TacInstr *code;
    int count, cap;
} TacProgram;

const char *tac_operator_spelling(TacOperator op);

void tac_emit(TacProgram *p, TacInstr instr);
Operand tac_var(const char *name);
Operand tac_const(long value);
Operand tac_bool(int value);

/* Writes the program in the textual format described above. */
void tac_write(FILE *out, const TacProgram *p);

/* Parses a .tac text. On error prints "file:line: tac error: ..." and
 * returns the number of errors (0 on success). */
int tac_read(const char *text, const char *filename, TacProgram *out);

void tac_free(TacProgram *p);

#endif
