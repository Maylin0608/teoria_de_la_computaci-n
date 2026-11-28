/*
 * ast.c - Construction, destruction and serialisation of AST nodes.
 */
#include "ast.h"

#include <stdlib.h>

#include "../common/util.h"

const char *type_name(Type t) {
    switch (t) {
    case TYPE_INT: return "int";
    case TYPE_BOOL: return "bool";
    case TYPE_ERROR: return "<error>";
    default: return "<unknown>";
    }
}

const char *op_spelling(OpKind op) {
    static const char *names[] = {
        [OP_ADD] = "+", [OP_SUB] = "-", [OP_MUL] = "*", [OP_DIV] = "/",
        [OP_MOD] = "%", [OP_LT] = "<", [OP_LE] = "<=", [OP_GT] = ">",
        [OP_GE] = ">=", [OP_EQ] = "==", [OP_NE] = "!=", [OP_AND] = "&&",
        [OP_OR] = "||", [OP_NEG] = "-", [OP_NOT] = "!",
    };
    return names[op];
}

static const char *kind_name(AstKind k) {
    static const char *names[] = {
        [AST_INT_LIT] = "IntegerLiteral", [AST_BOOL_LIT] = "BooleanLiteral",
        [AST_VAR] = "Variable",           [AST_UNARY] = "UnaryOp",
        [AST_BINARY] = "BinaryOp",        [AST_PROGRAM] = "Program",
        [AST_BLOCK] = "Block",            [AST_DECL] = "Declaration",
        [AST_ASSIGN] = "Assignment",      [AST_IF] = "If",
        [AST_WHILE] = "While",            [AST_PRINT] = "Print",
    };
    return names[k];
}

Ast *ast_new(AstKind kind, int line, int col) {
    Ast *n = xcalloc(1, sizeof(Ast));
    n->kind = kind;
    n->line = line;
    n->col = col;
    n->type = TYPE_UNKNOWN;
    return n;
}

void ast_add_child(Ast *parent, Ast *child) {
    parent->children = xrealloc(parent->children, sizeof(Ast *) * (size_t)(parent->child_count + 1));
    parent->children[parent->child_count++] = child;
}

void ast_free(Ast *n) {
    if (!n) return;
    ast_free(n->left);
    ast_free(n->right);
    ast_free(n->body);
    ast_free(n->else_body);
    for (int i = 0; i < n->child_count; i++) ast_free(n->children[i]);
    free(n->children);
    free(n->name);
    free(n->storage);
    free(n);
}

/* ---------------------------------------------------------------- JSON */

static void json_node(FILE *out, const Ast *n, int lvl);

static void json_field_node(FILE *out, const char *key, const Ast *child, int lvl) {
    fputs(",\n", out);
    json_indent(out, lvl);
    fprintf(out, "\"%s\": ", key);
    json_node(out, child, lvl);
}

static void json_node(FILE *out, const Ast *n, int lvl) {
    if (!n) {
        fputs("null", out);
        return;
    }
    fputs("{\n", out);
    json_indent(out, lvl + 1);
    fprintf(out, "\"node\": \"%s\", \"line\": %d, \"col\": %d", kind_name(n->kind), n->line, n->col);
    if (n->type != TYPE_UNKNOWN) fprintf(out, ", \"type\": \"%s\"", type_name(n->type));

    switch (n->kind) {
    case AST_INT_LIT:
        fprintf(out, ", \"value\": %ld", n->int_value);
        break;
    case AST_BOOL_LIT:
        fprintf(out, ", \"value\": %s", n->int_value ? "true" : "false");
        break;
    case AST_VAR:
        fputs(", \"name\": ", out);
        json_string(out, n->name);
        break;
    case AST_UNARY:
    case AST_BINARY:
        fputs(", \"op\": ", out);
        json_string(out, op_spelling(n->op));
        break;
    case AST_DECL:
        fprintf(out, ", \"varType\": \"%s\", \"name\": ", type_name(n->decl_type));
        json_string(out, n->name);
        break;
    case AST_ASSIGN:
        fputs(", \"target\": ", out);
        json_string(out, n->name);
        break;
    default:
        break;
    }
    if (n->storage) {
        fputs(", \"storage\": ", out);
        json_string(out, n->storage);
    }

    switch (n->kind) {
    case AST_UNARY:
        json_field_node(out, "operand", n->left, lvl + 1);
        break;
    case AST_BINARY:
        json_field_node(out, "left", n->left, lvl + 1);
        json_field_node(out, "right", n->right, lvl + 1);
        break;
    case AST_DECL:
        json_field_node(out, "init", n->left, lvl + 1);
        break;
    case AST_ASSIGN:
    case AST_PRINT:
        json_field_node(out, "value", n->left, lvl + 1);
        break;
    case AST_IF:
        json_field_node(out, "condition", n->left, lvl + 1);
        json_field_node(out, "then", n->body, lvl + 1);
        json_field_node(out, "else", n->else_body, lvl + 1);
        break;
    case AST_WHILE:
        json_field_node(out, "condition", n->left, lvl + 1);
        json_field_node(out, "body", n->body, lvl + 1);
        break;
    case AST_PROGRAM:
    case AST_BLOCK:
        fputs(",\n", out);
        json_indent(out, lvl + 1);
        fputs("\"statements\": [", out);
        for (int i = 0; i < n->child_count; i++) {
            fputs(i ? ",\n" : "\n", out);
            json_indent(out, lvl + 2);
            json_node(out, n->children[i], lvl + 2);
        }
        if (n->child_count) {
            fputc('\n', out);
            json_indent(out, lvl + 1);
        }
        fputc(']', out);
        break;
    default:
        break;
    }
    fputc('\n', out);
    json_indent(out, lvl);
    fputc('}', out);
}

void ast_write_json(FILE *out, const Ast *node) {
    json_node(out, node, 0);
    fputc('\n', out);
}

/* ----------------------------------------------------------- tree view */

static void tree_node(FILE *out, const Ast *n, const char *prefix, const char *label, int last);

static void tree_child(FILE *out, const Ast *child, const char *prefix, int parent_last,
                       const char *label, int last) {
    char buf[1024];
    snprintf(buf, sizeof buf, "%s%s", prefix, parent_last ? "    " : "|   ");
    tree_node(out, child, buf, label, last);
}

static void tree_node(FILE *out, const Ast *n, const char *prefix, const char *label, int last) {
    fprintf(out, "%s%s", prefix, last ? "`-- " : "|-- ");
    if (label) fprintf(out, "%s: ", label);
    if (!n) {
        fputs("(none)\n", out);
        return;
    }
    fputs(kind_name(n->kind), out);
    switch (n->kind) {
    case AST_INT_LIT: fprintf(out, " %ld", n->int_value); break;
    case AST_BOOL_LIT: fputs(n->int_value ? " true" : " false", out); break;
    case AST_VAR: fprintf(out, " %s", n->name); break;
    case AST_UNARY:
    case AST_BINARY: fprintf(out, " '%s'", op_spelling(n->op)); break;
    case AST_DECL: fprintf(out, " %s %s", type_name(n->decl_type), n->name); break;
    case AST_ASSIGN: fprintf(out, " %s", n->name); break;
    default: break;
    }
    if (n->type != TYPE_UNKNOWN && n->kind <= AST_BINARY) fprintf(out, " : %s", type_name(n->type));
    fputc('\n', out);

    switch (n->kind) {
    case AST_UNARY: tree_child(out, n->left, prefix, last, NULL, 1); break;
    case AST_BINARY:
        tree_child(out, n->left, prefix, last, NULL, 0);
        tree_child(out, n->right, prefix, last, NULL, 1);
        break;
    case AST_DECL:
        if (n->left) tree_child(out, n->left, prefix, last, "init", 1);
        break;
    case AST_ASSIGN:
    case AST_PRINT: tree_child(out, n->left, prefix, last, "value", 1); break;
    case AST_IF:
        tree_child(out, n->left, prefix, last, "cond", 0);
        tree_child(out, n->body, prefix, last, "then", n->else_body == NULL);
        if (n->else_body) tree_child(out, n->else_body, prefix, last, "else", 1);
        break;
    case AST_WHILE:
        tree_child(out, n->left, prefix, last, "cond", 0);
        tree_child(out, n->body, prefix, last, "body", 1);
        break;
    case AST_PROGRAM:
    case AST_BLOCK:
        for (int i = 0; i < n->child_count; i++)
            tree_child(out, n->children[i], prefix, last, NULL, i + 1 == n->child_count);
        break;
    default: break;
    }
}

void ast_write_tree(FILE *out, const Ast *node) { tree_node(out, node, "", NULL, 1); }
