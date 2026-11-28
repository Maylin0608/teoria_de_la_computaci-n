/*
 * util.h - Small helpers shared by every compiler phase.
 *
 * Mini-Lang compiler (Theory of Computation final project).
 * Memory helpers abort on out-of-memory so that callers never need to
 * check for NULL; diagnostics use a single uniform format:
 *
 *     <file>:<line>:<col>: <phase> error: <message>
 */
#ifndef MINILANG_UTIL_H
#define MINILANG_UTIL_H

#include <stddef.h>
#include <stdio.h>

void *xmalloc(size_t size);
void *xcalloc(size_t count, size_t size);
void *xrealloc(void *ptr, size_t size);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);

/* Reads a whole file into a NUL-terminated heap buffer, or returns NULL. */
char *read_file(const char *path);

/* Name of the source file used in diagnostics (set once by the driver). */
extern const char *g_source_name;

/* Prints "file:line:col: <phase> error: <fmt...>" to stderr. */
void diag_error(const char *phase, int line, int col, const char *fmt, ...)
    __attribute__((format(printf, 4, 5)));

/* Writes a JSON string literal (with quotes and escaping) to out. */
void json_string(FILE *out, const char *s);

/* Writes 2*level spaces, used to pretty-print JSON. */
void json_indent(FILE *out, int level);

#endif
