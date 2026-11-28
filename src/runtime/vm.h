/*
 * vm.h - TAC interpreter (the "runner" / virtual machine).
 *
 * Executes a TacProgram produced by tac_read(). Memory model: one flat
 * environment of 32-bit integer slots, one per distinct variable or
 * temporary name (bools are stored as 0 / 1). Labels are resolved to
 * instruction indices once, before execution starts.
 */
#ifndef MINILANG_VM_H
#define MINILANG_VM_H

#include <stdio.h>

#include "../ir/tac.h"

typedef struct {
    int trace;          /* print each executed instruction to stderr */
    long max_steps;     /* abort after this many steps (0 = no limit) */
    int dump_vars;      /* print final variable values to stderr     */
} VmOptions;

/* Exit statuses of vm_run(). */
enum { VM_OK = 0, VM_LOAD_ERROR = 2, VM_RUNTIME_ERROR = 3 };

/* Resolves labels/variables and executes the program, writing program
 * output to `out`. Errors go to stderr as
 *   <file>:<line>: runtime error: <message>  */
int vm_run(TacProgram *prog, const char *filename, FILE *out, const VmOptions *opt);

#endif
