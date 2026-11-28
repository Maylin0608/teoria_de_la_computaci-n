/*
 * main.c - mlc, the Mini-Lang compiler driver.
 *
 * Runs the pipeline   source -> lexer -> parser -> semantics -> codegen
 * and writes the TAC program. Each phase reports *all* of its errors
 * and the pipeline stops after the first phase that reported any, so
 * later phases always receive well-formed input.
 *
 *   usage: mlc [options] input.src
 *
 * Exit status: 0 success, 1 compilation errors, 2 usage or I/O error.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "common/util.h"
#include "ir/codegen.h"
#include "ir/tac.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantics/semantic.h"

#define MLC_VERSION "1.0"

typedef enum { STAGE_LEX, STAGE_PARSE, STAGE_SEM, STAGE_TAC } Stage;

typedef struct {
    const char *input;
    const char *out_tac;
    const char *tokens_json;
    const char *ast_json;
    const char *sem_json;
    const char *emit_dir;
    Stage stop_after;
    int print_tree;
    int print_summary;
} Options;

static void usage(FILE *f) {
    fprintf(f,
            "mlc %s - Mini-Lang compiler (source -> Three-Address Code)\n"
            "usage: mlc [options] input.src\n"
            "  -o FILE          write TAC to FILE (default: standard output)\n"
            "  --tokens FILE    write the token stream as JSON      (tokens.json)\n"
            "  --ast FILE       write the annotated AST as JSON     (ast.json)\n"
            "  --sem FILE       write symbol table + error counters (semantic.json)\n"
            "  --emit-dir DIR   write tokens.json, ast.json, semantic.json and\n"
            "                   program.tac into DIR (one artifact per stage)\n"
            "  --stage S        stop after stage S: lex | parse | sem | tac\n"
            "  --tree           print the AST as an indented tree to stderr\n"
            "  --summary        print the semantic-analysis summary to stderr\n"
            "  -h, --help       show this help\n",
            MLC_VERSION);
}

static FILE *open_out(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) fprintf(stderr, "mlc: cannot write '%s': %s\n", path, strerror(errno));
    return f;
}

static char *join(const char *dir, const char *file) {
    size_t n = strlen(dir) + strlen(file) + 2;
    char *p = xmalloc(n);
    snprintf(p, n, "%s/%s", dir, file);
    return p;
}

static int parse_args(int argc, char **argv, Options *o) {
    memset(o, 0, sizeof *o);
    o->stop_after = STAGE_TAC;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        int has_next = i + 1 < argc;
        if ((!strcmp(a, "-h") || !strcmp(a, "--help"))) {
            usage(stdout);
            exit(0);
        } else if (!strcmp(a, "--version")) {
            printf("mlc %s\n", MLC_VERSION);
            exit(0);
        } else if (!strcmp(a, "-o") && has_next) o->out_tac = argv[++i];
        else if (!strcmp(a, "--tokens") && has_next) o->tokens_json = argv[++i];
        else if (!strcmp(a, "--ast") && has_next) o->ast_json = argv[++i];
        else if (!strcmp(a, "--sem") && has_next) o->sem_json = argv[++i];
        else if (!strcmp(a, "--emit-dir") && has_next) o->emit_dir = argv[++i];
        else if (!strcmp(a, "--tree")) o->print_tree = 1;
        else if (!strcmp(a, "--summary")) o->print_summary = 1;
        else if (!strcmp(a, "--stage") && has_next) {
            const char *s = argv[++i];
            if (!strcmp(s, "lex")) o->stop_after = STAGE_LEX;
            else if (!strcmp(s, "parse")) o->stop_after = STAGE_PARSE;
            else if (!strcmp(s, "sem")) o->stop_after = STAGE_SEM;
            else if (!strcmp(s, "tac")) o->stop_after = STAGE_TAC;
            else {
                fprintf(stderr, "mlc: unknown stage '%s'\n", s);
                return 0;
            }
        } else if (a[0] == '-') {
            fprintf(stderr, "mlc: unknown or incomplete option '%s'\n", a);
            return 0;
        } else if (o->input) {
            fprintf(stderr, "mlc: only one input file is allowed\n");
            return 0;
        } else o->input = a;
    }
    if (!o->input) {
        fprintf(stderr, "mlc: no input file\n");
        return 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    Options opt;
    if (!parse_args(argc, argv, &opt)) {
        usage(stderr);
        return 2;
    }
    char *source = read_file(opt.input);
    if (!source) {
        fprintf(stderr, "mlc: cannot read '%s': %s\n", opt.input, strerror(errno));
        return 2;
    }
    g_source_name = opt.input;

    char *tokens_path = opt.tokens_json ? xstrdup(opt.tokens_json) : NULL;
    char *ast_path = opt.ast_json ? xstrdup(opt.ast_json) : NULL;
    char *sem_path = opt.sem_json ? xstrdup(opt.sem_json) : NULL;
    char *tac_path = opt.out_tac ? xstrdup(opt.out_tac) : NULL;
    if (opt.emit_dir) {
        mkdir(opt.emit_dir, 0755); /* ok if it already exists */
        if (!tokens_path) tokens_path = join(opt.emit_dir, "tokens.json");
        if (!ast_path) ast_path = join(opt.emit_dir, "ast.json");
        if (!sem_path) sem_path = join(opt.emit_dir, "semantic.json");
        if (!tac_path) tac_path = join(opt.emit_dir, "program.tac");
    }

    int status = 0;
    FILE *f;

    /* 1. Lexical analysis */
    TokenList tokens = lex_source(source);
    if (tokens_path && (f = open_out(tokens_path))) {
        tokens_write_json(f, &tokens);
        fclose(f);
    }
    if (tokens.error_count) {
        fprintf(stderr, "%s: compilation failed: %d lexical error(s)\n", opt.input, tokens.error_count);
        status = 1;
        goto done_tokens;
    }
    if (opt.stop_after == STAGE_LEX) goto done_tokens;

    /* 2. Syntactic analysis */
    ParseResult parsed = parse_program(&tokens);
    if (parsed.error_count) {
        if (ast_path && (f = open_out(ast_path))) {
            ast_write_json(f, parsed.program);
            fclose(f);
        }
        fprintf(stderr, "%s: compilation failed: %d syntax error(s)\n", opt.input, parsed.error_count);
        status = 1;
        goto done_ast;
    }
    if (opt.stop_after == STAGE_PARSE) {
        if (ast_path && (f = open_out(ast_path))) {
            ast_write_json(f, parsed.program);
            fclose(f);
        }
        if (opt.print_tree) ast_write_tree(stderr, parsed.program);
        goto done_ast;
    }

    /* 3. Semantic analysis (annotates the AST in place) */
    SemanticResult sem = analyze_program(parsed.program);
    if (ast_path && (f = open_out(ast_path))) {
        ast_write_json(f, parsed.program);
        fclose(f);
    }
    if (sem_path && (f = open_out(sem_path))) {
        semantic_write_json(f, &sem);
        fclose(f);
    }
    if (opt.print_tree) ast_write_tree(stderr, parsed.program);
    if (opt.print_summary) semantic_write_summary(stderr, &sem);
    if (sem.error_count) {
        fprintf(stderr, "%s: compilation failed: %d semantic error(s)\n", opt.input, sem.error_count);
        status = 1;
        goto done_sem;
    }
    if (opt.stop_after == STAGE_SEM) goto done_sem;

    /* 4. Code generation */
    TacProgram tac = generate_tac(parsed.program);
    if (tac_path) {
        if ((f = open_out(tac_path))) {
            tac_write(f, &tac);
            fclose(f);
        } else status = 2;
    } else {
        tac_write(stdout, &tac);
    }
    tac_free(&tac);

done_sem:
    semantic_result_free(&sem);
done_ast:
    ast_free(parsed.program);
done_tokens:
    token_list_free(&tokens);
    free(source);
    free(tokens_path);
    free(ast_path);
    free(sem_path);
    free(tac_path);
    return status;
}
