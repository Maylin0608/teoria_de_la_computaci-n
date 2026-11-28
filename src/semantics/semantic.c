/*
 * semantic.c - Scoped symbol table and bottom-up type checking.
 *
 * Scopes are kept as a stack: entering a block pushes a marker, leaving
 * it pops every symbol declared since the marker. Lookup walks the stack
 * from the top, so the innermost declaration wins (static scoping).
 *
 * To avoid cascades of messages, an expression whose type cannot be
 * determined gets TYPE_ERROR, and TYPE_ERROR is silently accepted
 * wherever a type is checked.
 */
#include "semantic.h"

#include <stdlib.h>
#include <string.h>

#include "../common/util.h"

typedef struct {
    SemanticResult *res;
    int *stack;      /* indices into res->symbols that are visible */
    int stack_len, stack_cap;
    int *scope_marks;
    int depth;
    int mark_cap;
} Analyzer;

/* ------------------------------------------------------------ symbols */

static int name_is_reserved_for_temps(const char *name) {
    /* TAC temporaries are t1, t2, ...; a user variable with such a name
     * is given a different storage name so the two never collide. */
    if (name[0] != 't' || !name[1]) return 0;
    for (const char *c = name + 1; *c; c++)
        if (*c < '0' || *c > '9') return 0;
    return 1;
}

static int storage_taken(const SemanticResult *r, const char *storage) {
    for (int i = 0; i < r->symbol_count; i++)
        if (strcmp(r->symbols[i].storage, storage) == 0) return 1;
    return 0;
}

static char *make_storage(const SemanticResult *r, const char *name) {
    if (!name_is_reserved_for_temps(name) && !storage_taken(r, name)) return xstrdup(name);
    char buf[300];
    for (int k = 1;; k++) {
        snprintf(buf, sizeof buf, "%s.%d", name, k);
        if (!storage_taken(r, buf)) return xstrdup(buf);
    }
}

static Symbol *lookup(Analyzer *a, const char *name) {
    for (int i = a->stack_len - 1; i >= 0; i--) {
        Symbol *s = &a->res->symbols[a->stack[i]];
        if (strcmp(s->name, name) == 0) return s;
    }
    return NULL;
}

static Symbol *lookup_current_scope(Analyzer *a, const char *name) {
    int base = a->depth > 0 ? a->scope_marks[a->depth - 1] : 0;
    for (int i = a->stack_len - 1; i >= base; i--) {
        Symbol *s = &a->res->symbols[a->stack[i]];
        if (strcmp(s->name, name) == 0) return s;
    }
    return NULL;
}

static Symbol *declare(Analyzer *a, Ast *decl) {
    SemanticResult *r = a->res;
    r->symbols = xrealloc(r->symbols, sizeof(Symbol) * (size_t)(r->symbol_count + 1));
    Symbol *s = &r->symbols[r->symbol_count];
    s->name = xstrdup(decl->name);
    s->storage = make_storage(r, decl->name);
    s->type = decl->decl_type;
    s->scope_depth = a->depth;
    s->line = decl->line;
    s->col = decl->col;
    if (a->stack_len == a->stack_cap) {
        a->stack_cap = a->stack_cap ? a->stack_cap * 2 : 32;
        a->stack = xrealloc(a->stack, sizeof(int) * (size_t)a->stack_cap);
    }
    a->stack[a->stack_len++] = r->symbol_count++;
    return s;
}

static void enter_scope(Analyzer *a) {
    if (a->depth == a->mark_cap) {
        a->mark_cap = a->mark_cap ? a->mark_cap * 2 : 16;
        a->scope_marks = xrealloc(a->scope_marks, sizeof(int) * (size_t)a->mark_cap);
    }
    a->scope_marks[a->depth++] = a->stack_len;
}

static void leave_scope(Analyzer *a) { a->stack_len = a->scope_marks[--a->depth]; }

/* ------------------------------------------------------------- errors */

static void error_undeclared(Analyzer *a, const Ast *n) {
    diag_error("semantic", n->line, n->col, "undeclared variable '%s' (declare it first, e.g. 'int %s;')",
               n->name, n->name);
    a->res->undeclared++;
}

static void error_type(Analyzer *a, const Ast *n, const char *fmt, const char *x, const char *y) {
    char msg[512];
    snprintf(msg, sizeof msg, fmt, x, y);
    diag_error("semantic", n->line, n->col, "%s", msg);
    a->res->type_errors++;
}

/* --------------------------------------------------------- expressions */

static Type check_expr(Analyzer *a, Ast *e);

/* Requires `e` to have type `want`; returns 1 if it does (or is an error). */
static int expect_operand(Analyzer *a, Ast *op_node, Ast *e, Type want) {
    Type t = check_expr(a, e);
    if (t == TYPE_ERROR || t == want) return 1;
    char what[128];
    snprintf(what, sizeof what, "operator '%s' expects %s operands", op_spelling(op_node->op), type_name(want));
    error_type(a, e, "%s, but this operand is %s", what, type_name(t));
    return 0;
}

static Type check_expr(Analyzer *a, Ast *e) {
    switch (e->kind) {
    case AST_INT_LIT:
        return e->type = TYPE_INT;
    case AST_BOOL_LIT:
        return e->type = TYPE_BOOL;
    case AST_VAR: {
        Symbol *s = lookup(a, e->name);
        if (!s) {
            error_undeclared(a, e);
            return e->type = TYPE_ERROR;
        }
        e->storage = xstrdup(s->storage);
        return e->type = s->type;
    }
    case AST_UNARY: {
        Type want = e->op == OP_NOT ? TYPE_BOOL : TYPE_INT;
        int ok = expect_operand(a, e, e->left, want);
        return e->type = ok && e->left->type != TYPE_ERROR ? want : TYPE_ERROR;
    }
    case AST_BINARY: {
        switch (e->op) {
        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV: case OP_MOD: {
            int ok = expect_operand(a, e, e->left, TYPE_INT);
            ok &= expect_operand(a, e, e->right, TYPE_INT);
            return e->type = ok ? TYPE_INT : TYPE_ERROR;
        }
        case OP_LT: case OP_LE: case OP_GT: case OP_GE: {
            int ok = expect_operand(a, e, e->left, TYPE_INT);
            ok &= expect_operand(a, e, e->right, TYPE_INT);
            return e->type = ok ? TYPE_BOOL : TYPE_ERROR;
        }
        case OP_AND: case OP_OR: {
            int ok = expect_operand(a, e, e->left, TYPE_BOOL);
            ok &= expect_operand(a, e, e->right, TYPE_BOOL);
            return e->type = ok ? TYPE_BOOL : TYPE_ERROR;
        }
        case OP_EQ: case OP_NE: {
            Type l = check_expr(a, e->left);
            Type r = check_expr(a, e->right);
            if (l == TYPE_ERROR || r == TYPE_ERROR) return e->type = TYPE_ERROR;
            if (l != r) {
                error_type(a, e, "cannot compare %s with %s using ==/!= (both sides must have the same type)",
                           type_name(l), type_name(r));
                return e->type = TYPE_ERROR;
            }
            return e->type = TYPE_BOOL;
        }
        default:
            break;
        }
    }
    default:
        break;
    }
    return e->type = TYPE_ERROR;
}

/* ---------------------------------------------------------- statements */

static void check_stmt(Analyzer *a, Ast *s);

static void check_list(Analyzer *a, Ast *list) {
    for (int i = 0; i < list->child_count; i++) check_stmt(a, list->children[i]);
}

static void check_condition(Analyzer *a, Ast *cond, const char *keyword) {
    Type t = check_expr(a, cond);
    if (t != TYPE_BOOL && t != TYPE_ERROR) {
        diag_error("semantic", cond->line, cond->col,
                   "condition of '%s' must be bool, but it is %s (hint: compare it, e.g. 'x != 0')",
                   keyword, type_name(t));
        a->res->bad_conditions++;
    }
}

static void check_stmt(Analyzer *a, Ast *s) {
    switch (s->kind) {
    case AST_DECL: {
        /* The initialiser is checked before the name becomes visible,
         * so "int x = x;" is reported as a use of an undeclared x. */
        if (s->left) {
            Type t = check_expr(a, s->left);
            if (t != TYPE_ERROR && t != s->decl_type)
                error_type(a, s->left, "cannot initialise a %s variable with a value of type %s",
                           type_name(s->decl_type), type_name(t));
        }
        Symbol *prev = lookup_current_scope(a, s->name);
        if (prev) {
            diag_error("semantic", s->line, s->col,
                       "duplicate declaration of '%s' (first declared at line %d, column %d)", s->name,
                       prev->line, prev->col);
            a->res->duplicates++;
            s->storage = xstrdup(prev->storage);
            return;
        }
        s->storage = xstrdup(declare(a, s)->storage);
        return;
    }
    case AST_ASSIGN: {
        Symbol *sym = lookup(a, s->name);
        Type t = check_expr(a, s->left);
        if (!sym) {
            error_undeclared(a, s);
            return;
        }
        s->storage = xstrdup(sym->storage);
        s->type = sym->type;
        if (t != TYPE_ERROR && t != sym->type) {
            char target[300];
            snprintf(target, sizeof target, "%s '%s'", type_name(sym->type), s->name);
            error_type(a, s, "cannot assign a value of type %s to %s", type_name(t), target);
        }
        return;
    }
    case AST_IF:
        check_condition(a, s->left, "if");
        check_stmt(a, s->body);
        if (s->else_body) check_stmt(a, s->else_body);
        return;
    case AST_WHILE:
        check_condition(a, s->left, "while");
        check_stmt(a, s->body);
        return;
    case AST_PRINT:
        check_expr(a, s->left);
        return;
    case AST_BLOCK:
        enter_scope(a);
        check_list(a, s);
        leave_scope(a);
        return;
    case AST_PROGRAM:
        enter_scope(a);
        check_list(a, s);
        leave_scope(a);
        return;
    default:
        return;
    }
}

SemanticResult analyze_program(Ast *program) {
    SemanticResult res = {0};
    Analyzer a = {.res = &res};
    check_stmt(&a, program);
    res.error_count = res.undeclared + res.duplicates + res.type_errors + res.bad_conditions;
    free(a.stack);
    free(a.scope_marks);
    return res;
}

void semantic_result_free(SemanticResult *r) {
    for (int i = 0; i < r->symbol_count; i++) {
        free(r->symbols[i].name);
        free(r->symbols[i].storage);
    }
    free(r->symbols);
    r->symbols = NULL;
    r->symbol_count = 0;
}

void semantic_write_json(FILE *out, const SemanticResult *r) {
    fprintf(out, "{\n  \"status\": \"%s\",\n", r->error_count ? "FAILED" : "PASSED");
    fprintf(out,
            "  \"errors\": {\"undeclaredVariables\": %d, \"duplicateDeclarations\": %d, "
            "\"typeErrors\": %d, \"invalidConditions\": %d},\n",
            r->undeclared, r->duplicates, r->type_errors, r->bad_conditions);
    fputs("  \"symbolTable\": [", out);
    for (int i = 0; i < r->symbol_count; i++) {
        const Symbol *s = &r->symbols[i];
        fputs(i ? ",\n    " : "\n    ", out);
        fputs("{\"name\": ", out);
        json_string(out, s->name);
        fputs(", \"storage\": ", out);
        json_string(out, s->storage);
        fprintf(out, ", \"type\": \"%s\", \"scopeDepth\": %d, \"line\": %d, \"col\": %d}", type_name(s->type),
                s->scope_depth, s->line, s->col);
    }
    fputs(r->symbol_count ? "\n  ]\n}\n" : "]\n}\n", out);
}

void semantic_write_summary(FILE *out, const SemanticResult *r) {
    fprintf(out, "SEMANTIC ANALYSIS: %s\n\n", r->error_count ? "FAILED" : "PASSED");
    fprintf(out, "Undeclared variables: %d\n", r->undeclared);
    fprintf(out, "Duplicate declarations: %d\n", r->duplicates);
    fprintf(out, "Type errors: %d\n", r->type_errors);
    fprintf(out, "Invalid conditions: %d\n", r->bad_conditions);
}
