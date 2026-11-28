/*
 * unit_tests.c - Unit tests for each compiler module in isolation.
 *
 * The end-to-end suite (scripts/run_tests.sh) checks whole programs;
 * these tests pin down the contracts between modules: token kinds and
 * positions, AST shape (precedence/associativity), semantic counters,
 * exact TAC emitted for the examples in the project statement, and the
 * VM running hand-written TAC.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/common/util.h"
#include "../../src/ir/codegen.h"
#include "../../src/ir/tac.h"
#include "../../src/lexer/lexer.h"
#include "../../src/parser/parser.h"
#include "../../src/runtime/vm.h"
#include "../../src/semantics/semantic.h"

static int g_run, g_failed;

#define CHECK(cond)                                                          \
    do {                                                                     \
        g_run++;                                                             \
        if (!(cond)) {                                                       \
            g_failed++;                                                      \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                    \
    } while (0)

/* Silences diagnostics written by the module under test. */
static FILE *g_saved_stderr;
static void mute(void) {
    fflush(stderr);
    g_saved_stderr = stderr;
    stderr = fopen("/dev/null", "w");
}
static void unmute(void) {
    fclose(stderr);
    stderr = g_saved_stderr;
}

/* Captures what `fn` writes to a FILE* into a heap string. */
static char *capture_tac(const TacProgram *p) {
    FILE *f = tmpfile();
    tac_write(f, p);
    long n = ftell(f);
    rewind(f);
    char *buf = xmalloc((size_t)n + 1);
    size_t got = fread(buf, 1, (size_t)n, f);
    buf[got] = '\0';
    fclose(f);
    return buf;
}

/* Compiles `src` all the way to TAC text (NULL if any phase fails). */
static char *compile_to_text(const char *src) {
    TokenList toks = lex_source(src);
    char *text = NULL;
    if (!toks.error_count) {
        ParseResult pr = parse_program(&toks);
        if (!pr.error_count) {
            SemanticResult sr = analyze_program(pr.program);
            if (!sr.error_count) {
                TacProgram tac = generate_tac(pr.program);
                text = capture_tac(&tac);
                tac_free(&tac);
            }
            semantic_result_free(&sr);
        }
        ast_free(pr.program);
    }
    token_list_free(&toks);
    return text;
}

/* Runs TAC text and returns its standard output; *status gets the exit code. */
static char *run_tac_text(const char *text, int *status) {
    TacProgram prog;
    mute();
    int errs = tac_read(text, "<unit>", &prog);
    FILE *out = tmpfile();
    VmOptions opt = {0, 100000, 0};
    *status = errs ? VM_LOAD_ERROR : vm_run(&prog, "<unit>", out, &opt);
    unmute();
    long n = ftell(out);
    rewind(out);
    char *buf = xmalloc((size_t)n + 1);
    size_t got = fread(buf, 1, (size_t)n, out);
    buf[got] = '\0';
    fclose(out);
    tac_free(&prog);
    return buf;
}

/* ------------------------------------------------------------------ lexer */

static void test_lexer_tokens(void) {
    TokenList t = lex_source("while (x <= 3 && !done) { sum = sum + x; }");
    TokenKind want[] = {TOK_WHILE, TOK_LPAREN, TOK_ID,  TOK_LE,     TOK_INT_LIT, TOK_AND,
                        TOK_NOT,   TOK_ID,     TOK_RPAREN, TOK_LBRACE, TOK_ID,   TOK_ASSIGN,
                        TOK_ID,    TOK_PLUS,   TOK_ID,  TOK_SEMI,   TOK_RBRACE, TOK_EOF};
    int n = (int)(sizeof want / sizeof want[0]);
    CHECK(t.error_count == 0);
    CHECK(t.count == n);
    for (int i = 0; i < n && i < t.count; i++) CHECK(t.tokens[i].kind == want[i]);
    CHECK(t.tokens[4].value == 3);
    token_list_free(&t);
}

static void test_lexer_positions_and_comments(void) {
    TokenList t = lex_source("// comment\n  int /* block\n comment */ abc;\n");
    CHECK(t.error_count == 0);
    CHECK(t.count == 4);
    CHECK(t.tokens[0].kind == TOK_INT && t.tokens[0].line == 2 && t.tokens[0].col == 3);
    CHECK(t.tokens[1].kind == TOK_ID && t.tokens[1].line == 3 && t.tokens[1].col == 13);
    CHECK(strcmp(t.tokens[1].lexeme, "abc") == 0);
    token_list_free(&t);
}

static void test_lexer_keywords_vs_identifiers(void) {
    TokenList t = lex_source("int integer iff if _x x1 true truely");
    TokenKind want[] = {TOK_INT, TOK_ID, TOK_ID, TOK_IF, TOK_ID, TOK_ID, TOK_TRUE, TOK_ID, TOK_EOF};
    for (int i = 0; i < 9; i++) CHECK(t.tokens[i].kind == want[i]);
    token_list_free(&t);
}

static void test_lexer_errors(void) {
    mute();
    TokenList t = lex_source("a & b # 12x /* open");
    unmute();
    CHECK(t.error_count == 4); /* '&', '#', '12x', unterminated comment */
    token_list_free(&t);
}

/* ----------------------------------------------------------------- parser */

static ParseResult parse_text(const char *src, TokenList *toks) {
    *toks = lex_source(src);
    mute();
    ParseResult r = parse_program(toks);
    unmute();
    return r;
}

static void test_parser_precedence(void) {
    TokenList toks;
    ParseResult r = parse_text("x = 1 + 2 * 3;", &toks);
    CHECK(r.error_count == 0);
    Ast *value = r.program->children[0]->left;
    CHECK(value->kind == AST_BINARY && value->op == OP_ADD);       /* + at the root */
    CHECK(value->right->kind == AST_BINARY && value->right->op == OP_MUL);
    ast_free(r.program);
    token_list_free(&toks);
}

static void test_parser_left_associativity(void) {
    TokenList toks;
    ParseResult r = parse_text("x = 10 - 4 - 3;", &toks);
    Ast *value = r.program->children[0]->left;
    CHECK(value->op == OP_SUB && value->left->kind == AST_BINARY); /* (10-4)-3 */
    CHECK(value->right->kind == AST_INT_LIT && value->right->int_value == 3);
    ast_free(r.program);
    token_list_free(&toks);
}

static void test_parser_logical_precedence(void) {
    TokenList toks;
    ParseResult r = parse_text("b = p || q && !r;", &toks);
    Ast *value = r.program->children[0]->left;
    CHECK(value->op == OP_OR);                       /* || is the lowest */
    CHECK(value->right->op == OP_AND);
    CHECK(value->right->right->kind == AST_UNARY && value->right->right->op == OP_NOT);
    ast_free(r.program);
    token_list_free(&toks);
}

static void test_parser_recovery(void) {
    TokenList toks;
    ParseResult r = parse_text("int x\nx = ;\nprint(x;\nx = 1;", &toks);
    CHECK(r.error_count == 3);        /* all three errors are reported */
    ast_free(r.program);
    token_list_free(&toks);
}

/* --------------------------------------------------------------- semantics */

static SemanticResult check_text(const char *src) {
    TokenList toks = lex_source(src);
    mute();
    ParseResult pr = parse_program(&toks);
    SemanticResult sr = analyze_program(pr.program);
    unmute();
    ast_free(pr.program);
    token_list_free(&toks);
    return sr;
}

static void test_semantic_valid(void) {
    SemanticResult r = check_text("int x; int sum; bool ok; x = 1; sum = 0; ok = sum == 6;");
    CHECK(r.error_count == 0);
    CHECK(r.symbol_count == 3);
    CHECK(r.symbols[2].type == TYPE_BOOL);
    semantic_result_free(&r);
}

static void test_semantic_counters(void) {
    SemanticResult r = check_text("int x; bool x; y = 1; x = true; while (x) { }");
    CHECK(r.duplicates == 1);
    CHECK(r.undeclared == 1);
    CHECK(r.type_errors == 1);
    CHECK(r.bad_conditions == 1);
    CHECK(r.error_count == 4);
    semantic_result_free(&r);
}

static void test_semantic_no_cascade(void) {
    /* one undeclared name inside a big expression gives exactly one error */
    SemanticResult r = check_text("int a; a = (u + 1) * 2 - 3;");
    CHECK(r.error_count == 1 && r.undeclared == 1);
    semantic_result_free(&r);
}

static void test_semantic_shadowing(void) {
    SemanticResult r = check_text("int x; { bool x; x = true; } x = 3;");
    CHECK(r.error_count == 0);
    CHECK(r.symbol_count == 2);
    CHECK(strcmp(r.symbols[1].storage, "x.1") == 0); /* renamed for TAC */
    semantic_result_free(&r);
}

/* ----------------------------------------------------------------- codegen */

static void test_codegen_assignment_example(void) {
    /* example from the project statement: x = a + 3; */
    char *tac = compile_to_text("int a; int x; x = a + 3;");
    CHECK(tac && strstr(tac, "    t1 := a + 3\n    x := t1\n") != NULL);
    free(tac);
}

static void test_codegen_if_else_shape(void) {
    char *tac = compile_to_text("int x; int y; int z; if (x < y) { z = 1; } else { z = 0; }");
    const char *want = "    ifFalse x < y goto L1\n"
                       "    z := 1\n"
                       "    goto L2\n"
                       "L1:\n"
                       "    z := 0\n"
                       "L2:\n";
    CHECK(tac && strstr(tac, want) != NULL);
    free(tac);
}

static void test_codegen_while_shape(void) {
    char *tac = compile_to_text("int i; while (i < 3) { i = i + 1; }");
    const char *want = "L1:\n"
                       "    ifFalse i < 3 goto L2\n"
                       "    t1 := i + 1\n"
                       "    i := t1\n"
                       "    goto L1\n"
                       "L2:\n";
    CHECK(tac && strstr(tac, want) != NULL);
    free(tac);
}

static void test_codegen_short_circuit(void) {
    /* the right operand must be evaluated only after the left test */
    char *tac = compile_to_text("int d; int n; if (d != 0 && n / d > 1) { print(1); }");
    CHECK(tac != NULL);
    char *test = strstr(tac, "ifFalse d != 0 goto L1");
    char *div = strstr(tac, "t1 := n / d");
    CHECK(test && div && test < div);
    free(tac);
}

/* ---------------------------------------------------------------------- VM */

static void test_vm_statement_example(void) {
    /* hand-written TAC from the project statement (inline label form) */
    const char *prog = "decl int x\ndecl int y\ndecl int z\n"
                       "x := 1\ny := 2\n"
                       "if x < y goto L1\n"
                       "z := 0\n"
                       "goto L2\n"
                       "L1: z := 1\n"
                       "L2: print z\n"
                       "halt\n";
    int status;
    char *out = run_tac_text(prog, &status);
    CHECK(status == VM_OK);
    CHECK(strcmp(out, "1\n") == 0);
    free(out);
}

static void test_vm_arithmetic_and_bools(void) {
    int status;
    char *out = run_tac_text("t1 := 7 / -2\nprint t1\nt2 := 5 < 9\nprintb t2\nt3 := ! t2\nprintb t3\n", &status);
    CHECK(status == VM_OK);
    CHECK(strcmp(out, "-3\ntrue\nfalse\n") == 0);
    free(out);
}

static void test_vm_runtime_errors(void) {
    int status;
    char *out = run_tac_text("x := 1 / 0\n", &status);
    CHECK(status == VM_RUNTIME_ERROR);
    free(out);
    out = run_tac_text("print never_set\n", &status);
    CHECK(status == VM_RUNTIME_ERROR);
    free(out);
    out = run_tac_text("L1:\ngoto L1\n", &status); /* step limit */
    CHECK(status == VM_RUNTIME_ERROR);
    free(out);
}

static void test_vm_load_errors(void) {
    int status;
    char *out = run_tac_text("goto NOWHERE\n", &status);
    CHECK(status == VM_LOAD_ERROR);
    free(out);
    out = run_tac_text("x := 1 ** 2\n", &status);
    CHECK(status == VM_LOAD_ERROR);
    free(out);
}

/* ---------------------------------------------------------------- driver */

typedef struct {
    const char *name;
    void (*fn)(void);
} UnitTest;

int main(void) {
    UnitTest tests[] = {
        {"lexer: token kinds", test_lexer_tokens},
        {"lexer: positions and comments", test_lexer_positions_and_comments},
        {"lexer: keywords vs identifiers", test_lexer_keywords_vs_identifiers},
        {"lexer: error reporting", test_lexer_errors},
        {"parser: precedence", test_parser_precedence},
        {"parser: left associativity", test_parser_left_associativity},
        {"parser: logical precedence", test_parser_logical_precedence},
        {"parser: panic-mode recovery", test_parser_recovery},
        {"semantics: valid program", test_semantic_valid},
        {"semantics: error counters", test_semantic_counters},
        {"semantics: no error cascade", test_semantic_no_cascade},
        {"semantics: shadowing / storage names", test_semantic_shadowing},
        {"codegen: assignment example", test_codegen_assignment_example},
        {"codegen: if/else shape", test_codegen_if_else_shape},
        {"codegen: while shape", test_codegen_while_shape},
        {"codegen: short-circuit order", test_codegen_short_circuit},
        {"vm: example from statement", test_vm_statement_example},
        {"vm: arithmetic and bools", test_vm_arithmetic_and_bools},
        {"vm: runtime errors", test_vm_runtime_errors},
        {"vm: load errors", test_vm_load_errors},
    };
    int n = (int)(sizeof tests / sizeof tests[0]);
    int suites_failed = 0;
    for (int i = 0; i < n; i++) {
        int before = g_failed;
        tests[i].fn();
        int ok = g_failed == before;
        suites_failed += !ok;
        printf("[%s] %s\n", ok ? "PASS" : "FAIL", tests[i].name);
    }
    printf("\nunit tests: %d/%d passed (%d checks, %d failed)\n", n - suites_failed, n, g_run, g_failed);
    return g_failed ? 1 : 0;
}
