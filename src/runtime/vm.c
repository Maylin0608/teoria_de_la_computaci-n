/*
 * vm.c - Fetch/decode/execute loop for Three-Address Code.
 */
#include "vm.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../common/util.h"

typedef struct {
    char **names;
    int32_t *values;
    unsigned char *defined; /* slot has been written (decl or assignment) */
    unsigned char *is_bool;
    int count, cap;
} Env;

static int env_slot(Env *e, const char *name) {
    for (int i = 0; i < e->count; i++)
        if (strcmp(e->names[i], name) == 0) return i;
    if (e->count == e->cap) {
        e->cap = e->cap ? e->cap * 2 : 32;
        e->names = xrealloc(e->names, sizeof(char *) * (size_t)e->cap);
        e->values = xrealloc(e->values, sizeof(int32_t) * (size_t)e->cap);
        e->defined = xrealloc(e->defined, (size_t)e->cap);
        e->is_bool = xrealloc(e->is_bool, (size_t)e->cap);
    }
    e->names[e->count] = xstrdup(name);
    e->values[e->count] = 0;
    e->defined[e->count] = 0;
    e->is_bool[e->count] = 0;
    return e->count++;
}

static void env_free(Env *e) {
    for (int i = 0; i < e->count; i++) free(e->names[i]);
    free(e->names);
    free(e->values);
    free(e->defined);
    free(e->is_bool);
}

static void resolve_operand(Env *env, Operand *o) {
    if (o->kind == OPND_VAR) o->slot = env_slot(env, o->name);
}

/* Pass 1: map label names to instruction indices and names to slots. */
static int link_program(TacProgram *p, Env *env, const char *file) {
    int errors = 0;
    for (int i = 0; i < p->count; i++) {
        TacInstr *in = &p->code[i];
        if (in->opcode != TAC_LABEL) continue;
        for (int j = 0; j < i; j++) {
            if (p->code[j].opcode == TAC_LABEL && strcmp(p->code[j].label, in->label) == 0) {
                fprintf(stderr, "%s:%d: tac error: label '%s' defined twice\n", file, in->text_line,
                        in->label);
                errors++;
            }
        }
    }
    for (int i = 0; i < p->count; i++) {
        TacInstr *in = &p->code[i];
        resolve_operand(env, &in->a);
        resolve_operand(env, &in->b);
        if (in->dst) in->dst_slot = env_slot(env, in->dst);
        in->target = -1;
        if (in->label && in->opcode != TAC_LABEL) {
            for (int j = 0; j < p->count; j++)
                if (p->code[j].opcode == TAC_LABEL && strcmp(p->code[j].label, in->label) == 0)
                    in->target = j;
            if (in->target < 0) {
                fprintf(stderr, "%s:%d: tac error: jump to undefined label '%s'\n", file, in->text_line,
                        in->label);
                errors++;
            }
        }
    }
    return errors;
}

typedef struct {
    const char *file;
    int line;
    const TacInstr *instr; /* instruction being executed */
    int failed;
} RunCtx;

static void runtime_error(RunCtx *c, const char *msg, const char *arg) {
    fprintf(stderr, "%s:%d: runtime error: ", c->file, c->line);
    fprintf(stderr, msg, arg);
    fputc('\n', stderr);
    if (c->instr) {
        TacProgram one = {(TacInstr *)c->instr, 1, 1};
        fputs("  in instruction:", stderr);
        tac_write(stderr, &one);
    }
    c->failed = 1;
}

static int32_t load(RunCtx *c, Env *env, const Operand *o) {
    if (o->kind == OPND_CONST) return (int32_t)o->value;
    if (!env->defined[o->slot]) {
        runtime_error(c, "read of undefined variable '%s'", o->name);
        return 0;
    }
    return env->values[o->slot];
}

/* 32-bit two's-complement arithmetic with wrap-around (no UB in C). */
static int32_t wrap(int64_t v) { return (int32_t)(uint32_t)(uint64_t)v; }

static int32_t apply_binary(RunCtx *c, TacOperator op, int32_t a, int32_t b) {
    switch (op) {
    case TOP_ADD: return wrap((int64_t)a + b);
    case TOP_SUB: return wrap((int64_t)a - b);
    case TOP_MUL: return wrap((int64_t)a * b);
    case TOP_DIV:
    case TOP_MOD:
        if (b == 0) {
            runtime_error(c, "division by zero (operator '%s')", op == TOP_DIV ? "/" : "%");
            return 0;
        }
        if (a == INT32_MIN && b == -1) return op == TOP_DIV ? INT32_MIN : 0;
        return op == TOP_DIV ? a / b : a % b;
    case TOP_LT: return a < b;
    case TOP_LE: return a <= b;
    case TOP_GT: return a > b;
    case TOP_GE: return a >= b;
    case TOP_EQ: return a == b;
    case TOP_NE: return a != b;
    default: return 0;
    }
}

static void store(Env *env, int slot, int32_t v) {
    env->values[slot] = v;
    env->defined[slot] = 1;
}

static void trace_instr(const TacInstr *in, int pc) {
    TacProgram one = {(TacInstr *)in, 1, 1};
    fprintf(stderr, "[%4d] ", pc);
    tac_write(stderr, &one);
}

int vm_run(TacProgram *p, const char *file, FILE *out, const VmOptions *opt) {
    Env env = {0};
    if (link_program(p, &env, file)) {
        env_free(&env);
        return VM_LOAD_ERROR;
    }

    RunCtx c = {.file = file};
    long steps = 0;
    int pc = 0;
    while (pc < p->count && !c.failed) {
        TacInstr *in = &p->code[pc];
        c.line = in->text_line;
        c.instr = in;
        if (opt->max_steps && ++steps > opt->max_steps) {
            char buf[32];
            snprintf(buf, sizeof buf, "%ld", opt->max_steps);
            runtime_error(&c, "step limit of %s instructions exceeded (infinite loop?)", buf);
            break;
        }
        if (opt->trace && in->opcode != TAC_LABEL) trace_instr(in, pc);
        int next = pc + 1;
        switch (in->opcode) {
        case TAC_DECL:
            store(&env, in->dst_slot, 0);
            env.is_bool[in->dst_slot] = (unsigned char)in->decl_is_bool;
            break;
        case TAC_COPY: {
            int32_t v = load(&c, &env, &in->a);
            if (!c.failed) store(&env, in->dst_slot, v);
            break;
        }
        case TAC_BINARY: {
            int32_t a = load(&c, &env, &in->a);
            int32_t b = c.failed ? 0 : load(&c, &env, &in->b);
            int32_t v = c.failed ? 0 : apply_binary(&c, in->op, a, b);
            if (!c.failed) store(&env, in->dst_slot, v);
            break;
        }
        case TAC_UNARY: {
            int32_t a = load(&c, &env, &in->a);
            if (!c.failed) store(&env, in->dst_slot, in->op == TOP_NEG ? wrap(-(int64_t)a) : !a);
            break;
        }
        case TAC_GOTO:
            next = in->target;
            break;
        case TAC_IF:
        case TAC_IFFALSE: {
            int32_t v = load(&c, &env, &in->a);
            if ((v != 0) == (in->opcode == TAC_IF)) next = in->target;
            break;
        }
        case TAC_IF_REL:
        case TAC_IFFALSE_REL: {
            int32_t a = load(&c, &env, &in->a);
            int32_t b = c.failed ? 0 : load(&c, &env, &in->b);
            int32_t v = apply_binary(&c, in->op, a, b);
            if ((v != 0) == (in->opcode == TAC_IF_REL)) next = in->target;
            break;
        }
        case TAC_LABEL:
            break;
        case TAC_PRINT: {
            int32_t v = load(&c, &env, &in->a);
            if (!c.failed) fprintf(out, "%d\n", v);
            break;
        }
        case TAC_PRINTB: {
            int32_t v = load(&c, &env, &in->a);
            if (!c.failed) fprintf(out, "%s\n", v ? "true" : "false");
            break;
        }
        case TAC_HALT:
            next = p->count;
            break;
        }
        pc = next;
    }
    fflush(out);

    if (opt->dump_vars) {
        fputs("--- final variable values ---\n", stderr);
        for (int i = 0; i < env.count; i++) {
            if (!env.defined[i]) continue;
            if (env.is_bool[i]) fprintf(stderr, "%s = %s\n", env.names[i], env.values[i] ? "true" : "false");
            else fprintf(stderr, "%s = %d\n", env.names[i], env.values[i]);
        }
    }
    env_free(&env);
    return c.failed ? VM_RUNTIME_ERROR : VM_OK;
}
