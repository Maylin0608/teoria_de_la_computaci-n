/*
 * codegen.c - Syntax-directed TAC generation.
 *
 * Control flow uses the classic "jumping code" scheme (Aho, Lam, Sethi,
 * Ullman, ch. 6.6): gen_cond(e, T, F) emits code that jumps to label T
 * when e is true and to label F when e is false. Either label may be
 * FALL, meaning "fall through to the next instruction", which avoids
 * redundant jumps. && and || are therefore short-circuit: the right
 * operand is never evaluated when the left one decides the result.
 */
#include "codegen.h"

#include <stdlib.h>
#include <string.h>

#include "../common/util.h"

#define FALL 0 /* label number meaning "fall through" */

typedef struct {
    TacProgram prog;
    int temp_count;
    int label_count;
} Gen;

/* ------------------------------------------------------------- helpers */

static char *new_temp(Gen *g) {
    char buf[32];
    snprintf(buf, sizeof buf, "t%d", ++g->temp_count);
    return xstrdup(buf);
}

static int new_label(Gen *g) { return ++g->label_count; }

static char *label_name(int l) {
    char buf[32];
    snprintf(buf, sizeof buf, "L%d", l);
    return xstrdup(buf);
}

static TacInstr blank(TacOpcode op) {
    TacInstr in;
    memset(&in, 0, sizeof in);
    in.opcode = op;
    in.dst_slot = -1;
    in.a.slot = in.b.slot = -1;
    return in;
}

static void emit_label(Gen *g, int l) {
    TacInstr in = blank(TAC_LABEL);
    in.label = label_name(l);
    tac_emit(&g->prog, in);
}

static void emit_goto(Gen *g, int l) {
    TacInstr in = blank(TAC_GOTO);
    in.label = label_name(l);
    tac_emit(&g->prog, in);
}

static void emit_copy(Gen *g, const char *dst, Operand src) {
    TacInstr in = blank(TAC_COPY);
    in.dst = xstrdup(dst);
    in.a = src;
    tac_emit(&g->prog, in);
}

static TacOperator map_op(OpKind op) {
    switch (op) {
    case OP_ADD: return TOP_ADD;
    case OP_SUB: return TOP_SUB;
    case OP_MUL: return TOP_MUL;
    case OP_DIV: return TOP_DIV;
    case OP_MOD: return TOP_MOD;
    case OP_LT: return TOP_LT;
    case OP_LE: return TOP_LE;
    case OP_GT: return TOP_GT;
    case OP_GE: return TOP_GE;
    case OP_EQ: return TOP_EQ;
    case OP_NE: return TOP_NE;
    case OP_NEG: return TOP_NEG;
    default: return TOP_NOT;
    }
}

static int is_relational(OpKind op) { return op >= OP_LT && op <= OP_NE; }

/* ------------------------------------------------- value-context exprs */

static void gen_cond(Gen *g, const Ast *e, int t, int f);

/* Emits code computing e and returns the operand holding its value. */
static Operand gen_value(Gen *g, const Ast *e) {
    switch (e->kind) {
    case AST_INT_LIT:
        return tac_const(e->int_value);
    case AST_BOOL_LIT:
        return tac_bool((int)e->int_value);
    case AST_VAR:
        return tac_var(e->storage);
    case AST_UNARY: {
        Operand a = gen_value(g, e->left);
        TacInstr in = blank(TAC_UNARY);
        in.op = map_op(e->op);
        in.a = a;
        in.dst = new_temp(g);
        tac_emit(&g->prog, in);
        return tac_var(in.dst);
    }
    case AST_BINARY: {
        if (e->op == OP_AND || e->op == OP_OR) {
            /* Short-circuit in a value context:
             *        <jumping code for e, false -> Lf>
             *        t := true
             *        goto Lend
             *   Lf:  t := false
             *   Lend:                                  */
            char *t = new_temp(g);
            int lf = new_label(g), lend = new_label(g);
            gen_cond(g, e, FALL, lf);
            emit_copy(g, t, tac_bool(1));
            emit_goto(g, lend);
            emit_label(g, lf);
            emit_copy(g, t, tac_bool(0));
            emit_label(g, lend);
            Operand r = tac_var(t);
            free(t);
            return r;
        }
        Operand a = gen_value(g, e->left);
        Operand b = gen_value(g, e->right);
        TacInstr in = blank(TAC_BINARY);
        in.op = map_op(e->op);
        in.a = a;
        in.b = b;
        in.dst = new_temp(g);
        tac_emit(&g->prog, in);
        return tac_var(in.dst);
    }
    default:
        return tac_const(0); /* unreachable for validated trees */
    }
}

/* ----------------------------------------------- control-context exprs */

/* Emits a (possibly negated) conditional jump on operand(s). */
static void emit_branch(Gen *g, int jump_if_true, int label, const Ast *rel, Operand a, Operand b) {
    TacInstr in;
    if (rel) {
        in = blank(jump_if_true ? TAC_IF_REL : TAC_IFFALSE_REL);
        in.op = map_op(rel->op);
        in.b = b;
    } else {
        in = blank(jump_if_true ? TAC_IF : TAC_IFFALSE);
    }
    in.a = a;
    in.label = label_name(label);
    tac_emit(&g->prog, in);
}

/* Jumping code: go to t if e is true, to f if e is false (FALL = next). */
static void gen_cond(Gen *g, const Ast *e, int t, int f) {
    if (e->kind == AST_BOOL_LIT) {
        int target = e->int_value ? t : f;
        if (target != FALL) emit_goto(g, target);
        return;
    }
    if (e->kind == AST_UNARY && e->op == OP_NOT) {
        gen_cond(g, e->left, f, t); /* swap the exits */
        return;
    }
    if (e->kind == AST_BINARY && e->op == OP_AND) {
        /* if left is false, the whole && is false: skip right */
        int lf = f != FALL ? f : new_label(g);
        gen_cond(g, e->left, FALL, lf);
        gen_cond(g, e->right, t, f);
        if (f == FALL) emit_label(g, lf);
        return;
    }
    if (e->kind == AST_BINARY && e->op == OP_OR) {
        /* if left is true, the whole || is true: skip right */
        int lt = t != FALL ? t : new_label(g);
        gen_cond(g, e->left, lt, FALL);
        gen_cond(g, e->right, t, f);
        if (t == FALL) emit_label(g, lt);
        return;
    }

    const Ast *rel = NULL;
    Operand a, b = {0};
    if (e->kind == AST_BINARY && is_relational(e->op)) {
        rel = e;
        a = gen_value(g, e->left);
        b = gen_value(g, e->right);
    } else {
        a = gen_value(g, e); /* bool variable or other bool value */
    }

    if (t != FALL && f != FALL) {
        emit_branch(g, 1, t, rel, a, b);
        emit_goto(g, f);
    } else if (t != FALL) {
        emit_branch(g, 1, t, rel, a, b);
    } else if (f != FALL) {
        emit_branch(g, 0, f, rel, a, b);
    } else {
        /* both exits fall through: only side-effect-free code was needed */
        free(a.name);
        free(b.name);
    }
}

/* ------------------------------------------------------------ statements */

static void gen_stmt(Gen *g, const Ast *s);

static void gen_list(Gen *g, const Ast *list) {
    for (int i = 0; i < list->child_count; i++) gen_stmt(g, list->children[i]);
}

static void gen_stmt(Gen *g, const Ast *s) {
    switch (s->kind) {
    case AST_PROGRAM:
    case AST_BLOCK:
        gen_list(g, s);
        return;
    case AST_DECL: {
        TacInstr in = blank(TAC_DECL);
        in.dst = xstrdup(s->storage);
        in.decl_is_bool = s->decl_type == TYPE_BOOL;
        tac_emit(&g->prog, in);
        if (s->left) emit_copy(g, s->storage, gen_value(g, s->left));
        return;
    }
    case AST_ASSIGN:
        emit_copy(g, s->storage, gen_value(g, s->left));
        return;
    case AST_PRINT: {
        Operand v = gen_value(g, s->left);
        TacInstr in = blank(s->left->type == TYPE_BOOL ? TAC_PRINTB : TAC_PRINT);
        in.a = v;
        tac_emit(&g->prog, in);
        return;
    }
    case AST_IF: {
        /*      <cond, false -> Lelse>
         *      then-part
         *      goto Lend            (only if there is an else)
         * Lelse:
         *      else-part
         * Lend:                                                   */
        int lelse = new_label(g);
        int lend = s->else_body ? new_label(g) : lelse;
        gen_cond(g, s->left, FALL, lelse);
        gen_stmt(g, s->body);
        if (s->else_body) {
            emit_goto(g, lend);
            emit_label(g, lelse);
            gen_stmt(g, s->else_body);
        }
        emit_label(g, lend);
        return;
    }
    case AST_WHILE: {
        /* Lbegin:
         *      <cond, false -> Lend>
         *      body
         *      goto Lbegin
         * Lend:                                                   */
        int lbegin = new_label(g), lend = new_label(g);
        emit_label(g, lbegin);
        gen_cond(g, s->left, FALL, lend);
        gen_stmt(g, s->body);
        emit_goto(g, lbegin);
        emit_label(g, lend);
        return;
    }
    default:
        return;
    }
}

TacProgram generate_tac(const Ast *program) {
    Gen g = {0};
    gen_stmt(&g, program);
    tac_emit(&g.prog, blank(TAC_HALT));
    return g.prog;
}
