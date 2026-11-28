/*
 * tac.c - TAC construction, printing and parsing.
 */
#include "tac.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "../common/util.h"

static const char *OP_SPELL[] = {
    [TOP_ADD] = "+", [TOP_SUB] = "-", [TOP_MUL] = "*", [TOP_DIV] = "/", [TOP_MOD] = "%",
    [TOP_LT] = "<",  [TOP_LE] = "<=", [TOP_GT] = ">",  [TOP_GE] = ">=", [TOP_EQ] = "==",
    [TOP_NE] = "!=", [TOP_NEG] = "-", [TOP_NOT] = "!",
};

const char *tac_operator_spelling(TacOperator op) { return OP_SPELL[op]; }

void tac_emit(TacProgram *p, TacInstr instr) {
    if (p->count == p->cap) {
        p->cap = p->cap ? p->cap * 2 : 64;
        p->code = xrealloc(p->code, sizeof(TacInstr) * (size_t)p->cap);
    }
    p->code[p->count++] = instr;
}

Operand tac_var(const char *name) {
    Operand o = {.kind = OPND_VAR, .name = xstrdup(name), .slot = -1};
    return o;
}

Operand tac_const(long value) {
    Operand o = {.kind = OPND_CONST, .value = value, .slot = -1};
    return o;
}

Operand tac_bool(int value) {
    Operand o = {.kind = OPND_CONST, .value = value != 0, .is_bool = 1, .slot = -1};
    return o;
}

/* --------------------------------------------------------------- writer */

static void write_operand(FILE *out, const Operand *o) {
    if (o->kind == OPND_VAR) fputs(o->name, out);
    else if (o->is_bool) fputs(o->value ? "true" : "false", out);
    else fprintf(out, "%ld", o->value);
}

void tac_write(FILE *out, const TacProgram *p) {
    for (int i = 0; i < p->count; i++) {
        const TacInstr *in = &p->code[i];
        if (in->opcode == TAC_LABEL) {
            fprintf(out, "%s:\n", in->label);
            continue;
        }
        fputs("    ", out);
        switch (in->opcode) {
        case TAC_DECL:
            fprintf(out, "decl %s %s", in->decl_is_bool ? "bool" : "int", in->dst);
            break;
        case TAC_COPY:
            fprintf(out, "%s := ", in->dst);
            write_operand(out, &in->a);
            break;
        case TAC_BINARY:
            fprintf(out, "%s := ", in->dst);
            write_operand(out, &in->a);
            fprintf(out, " %s ", OP_SPELL[in->op]);
            write_operand(out, &in->b);
            break;
        case TAC_UNARY:
            fprintf(out, "%s := %s ", in->dst, OP_SPELL[in->op]);
            write_operand(out, &in->a);
            break;
        case TAC_GOTO:
            fprintf(out, "goto %s", in->label);
            break;
        case TAC_IF:
        case TAC_IFFALSE:
            fputs(in->opcode == TAC_IF ? "if " : "ifFalse ", out);
            write_operand(out, &in->a);
            fprintf(out, " goto %s", in->label);
            break;
        case TAC_IF_REL:
        case TAC_IFFALSE_REL:
            fputs(in->opcode == TAC_IF_REL ? "if " : "ifFalse ", out);
            write_operand(out, &in->a);
            fprintf(out, " %s ", OP_SPELL[in->op]);
            write_operand(out, &in->b);
            fprintf(out, " goto %s", in->label);
            break;
        case TAC_PRINT:
        case TAC_PRINTB:
            fputs(in->opcode == TAC_PRINT ? "print " : "printb ", out);
            write_operand(out, &in->a);
            break;
        case TAC_HALT:
            fputs("halt", out);
            break;
        default:
            break;
        }
        fputc('\n', out);
    }
}

/* --------------------------------------------------------------- reader */

#define MAX_WORDS 8

typedef struct {
    const char *file;
    int line;
    int errors;
} ReadCtx;

static void read_error(ReadCtx *c, const char *msg, const char *arg) {
    fprintf(stderr, "%s:%d: tac error: ", c->file, c->line);
    fprintf(stderr, msg, arg);
    fputc('\n', stderr);
    c->errors++;
}

static int is_ident(const char *w) {
    if (!(isalpha((unsigned char)w[0]) || w[0] == '_')) return 0;
    for (const char *s = w + 1; *s; s++)
        if (!(isalnum((unsigned char)*s) || *s == '_' || *s == '.')) return 0;
    return 1;
}

static int is_number(const char *w) {
    const char *s = w;
    if (*s == '-') s++;
    if (!*s) return 0;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

static int parse_operand(ReadCtx *c, const char *w, Operand *o) {
    if (strcmp(w, "true") == 0 || strcmp(w, "false") == 0) {
        *o = tac_bool(w[0] == 't');
        return 1;
    }
    if (is_number(w)) {
        *o = tac_const(strtol(w, NULL, 10));
        return 1;
    }
    if (is_ident(w)) {
        *o = tac_var(w);
        return 1;
    }
    read_error(c, "invalid operand '%s'", w);
    return 0;
}

static int find_op(const char *w, int unary) {
    if (unary) {
        if (strcmp(w, "-") == 0) return TOP_NEG;
        if (strcmp(w, "!") == 0) return TOP_NOT;
        return -1;
    }
    for (int i = TOP_ADD; i <= TOP_NE; i++)
        if (strcmp(w, OP_SPELL[i]) == 0) return i;
    return -1;
}

static int is_relational(int op) { return op >= TOP_LT && op <= TOP_NE; }

/* Parses one instruction from its whitespace-separated words. */
static void parse_words(ReadCtx *c, char **w, int n, TacProgram *out) {
    TacInstr in;
    memset(&in, 0, sizeof in);
    in.text_line = c->line;
    in.dst_slot = -1;
    in.a.slot = in.b.slot = -1;

    if (n == 3 && strcmp(w[0], "decl") == 0) {
        if (strcmp(w[1], "int") && strcmp(w[1], "bool")) {
            read_error(c, "unknown type '%s' in decl", w[1]);
            return;
        }
        if (!is_ident(w[2])) {
            read_error(c, "invalid variable name '%s'", w[2]);
            return;
        }
        in.opcode = TAC_DECL;
        in.decl_is_bool = w[1][0] == 'b';
        in.dst = xstrdup(w[2]);
    } else if (n >= 3 && strcmp(w[1], ":=") == 0) {
        if (!is_ident(w[0])) {
            read_error(c, "invalid assignment target '%s'", w[0]);
            return;
        }
        int ok = 1;
        if (n == 3) {
            in.opcode = TAC_COPY;
            ok = parse_operand(c, w[2], &in.a);
        } else if (n == 4) {
            int op = find_op(w[2], 1);
            if (op < 0) {
                read_error(c, "unknown unary operator '%s'", w[2]);
                return;
            }
            in.opcode = TAC_UNARY;
            in.op = (TacOperator)op;
            ok = parse_operand(c, w[3], &in.a);
        } else if (n == 5) {
            int op = find_op(w[3], 0);
            if (op < 0) {
                read_error(c, "unknown binary operator '%s'", w[3]);
                return;
            }
            in.opcode = TAC_BINARY;
            in.op = (TacOperator)op;
            ok = parse_operand(c, w[2], &in.a) && parse_operand(c, w[4], &in.b);
        } else {
            read_error(c, "malformed assignment%s", "");
            return;
        }
        if (!ok) return;
        in.dst = xstrdup(w[0]);
    } else if (n == 2 && strcmp(w[0], "goto") == 0) {
        in.opcode = TAC_GOTO;
        in.label = xstrdup(w[1]);
    } else if ((strcmp(w[0], "if") == 0 || strcmp(w[0], "ifFalse") == 0) && (n == 4 || n == 6) &&
               strcmp(w[n - 2], "goto") == 0) {
        int negate = w[0][2] == 'F';
        if (n == 4) {
            in.opcode = negate ? TAC_IFFALSE : TAC_IF;
            if (!parse_operand(c, w[1], &in.a)) return;
        } else {
            int op = find_op(w[2], 0);
            if (op < 0 || !is_relational(op)) {
                read_error(c, "expected a relational operator, found '%s'", w[2]);
                return;
            }
            in.opcode = negate ? TAC_IFFALSE_REL : TAC_IF_REL;
            in.op = (TacOperator)op;
            if (!parse_operand(c, w[1], &in.a) || !parse_operand(c, w[3], &in.b)) return;
        }
        in.label = xstrdup(w[n - 1]);
    } else if (n == 2 && (strcmp(w[0], "print") == 0 || strcmp(w[0], "printb") == 0)) {
        in.opcode = w[0][5] == 'b' ? TAC_PRINTB : TAC_PRINT;
        if (!parse_operand(c, w[1], &in.a)) return;
    } else if (n == 1 && strcmp(w[0], "halt") == 0) {
        in.opcode = TAC_HALT;
    } else {
        read_error(c, "unrecognised instruction starting with '%s'", w[0]);
        return;
    }
    tac_emit(out, in);
}

int tac_read(const char *text, const char *filename, TacProgram *out) {
    ReadCtx c = {.file = filename, .line = 0, .errors = 0};
    memset(out, 0, sizeof *out);
    const char *p = text;
    while (*p) {
        c.line++;
        const char *end = strchr(p, '\n');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        char *line = xstrndup(p, len);
        p += len + (end ? 1 : 0);

        char *hash = strchr(line, '#');
        if (hash) *hash = '\0';

        char *words[MAX_WORDS + 1];
        int n = 0;
        for (char *tok = strtok(line, " \t\r"); tok; tok = strtok(NULL, " \t\r")) {
            if (n == MAX_WORDS) {
                n++;
                break;
            }
            words[n++] = tok;
        }
        int first = 0;
        /* optional leading label "L1:" */
        if (n > 0) {
            size_t wl = strlen(words[0]);
            if (wl > 1 && words[0][wl - 1] == ':' && strcmp(words[0], ":=") != 0) {
                words[0][wl - 1] = '\0';
                if (!is_ident(words[0])) {
                    read_error(&c, "invalid label name '%s'", words[0]);
                } else {
                    TacInstr lab;
                    memset(&lab, 0, sizeof lab);
                    lab.opcode = TAC_LABEL;
                    lab.label = xstrdup(words[0]);
                    lab.text_line = c.line;
                    lab.a.slot = lab.b.slot = lab.dst_slot = -1;
                    tac_emit(out, lab);
                }
                first = 1;
            }
        }
        if (n > MAX_WORDS) read_error(&c, "too many words on one line%s", "");
        else if (n - first > 0) parse_words(&c, words + first, n - first, out);
        free(line);
    }
    return c.errors;
}

static void free_operand(Operand *o) { free(o->name); }

void tac_free(TacProgram *p) {
    for (int i = 0; i < p->count; i++) {
        free(p->code[i].dst);
        free(p->code[i].label);
        free_operand(&p->code[i].a);
        free_operand(&p->code[i].b);
    }
    free(p->code);
    memset(p, 0, sizeof *p);
}
