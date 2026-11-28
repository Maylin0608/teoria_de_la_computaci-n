/*
 * mlrun.c - Command-line front end of the TAC interpreter.
 *
 *   usage: mlrun [--trace] [--vars] [--max-steps N] program.tac
 *
 * Exit status: 0 success, 2 cannot load / malformed TAC, 3 runtime error.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../common/util.h"
#include "../ir/tac.h"
#include "vm.h"

static void usage(void) {
    fprintf(stderr,
            "usage: mlrun [options] program.tac\n"
            "  --trace         print every executed instruction to stderr\n"
            "  --vars          print final variable values to stderr\n"
            "  --max-steps N   abort after N instructions (default 100000000, 0 = no limit)\n");
}

int main(int argc, char **argv) {
    VmOptions opt = {.trace = 0, .max_steps = 100000000L, .dump_vars = 0};
    const char *path = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--trace") == 0) opt.trace = 1;
        else if (strcmp(argv[i], "--vars") == 0) opt.dump_vars = 1;
        else if (strcmp(argv[i], "--max-steps") == 0 && i + 1 < argc) opt.max_steps = atol(argv[++i]);
        else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage();
            return 0;
        } else if (argv[i][0] == '-' && argv[i][1]) {
            fprintf(stderr, "mlrun: unknown option '%s'\n", argv[i]);
            usage();
            return 2;
        } else path = argv[i];
    }
    if (!path) {
        usage();
        return 2;
    }
    char *text = strcmp(path, "-") == 0 ? NULL : read_file(path);
    if (!text) {
        fprintf(stderr, "mlrun: cannot read '%s'\n", path);
        return 2;
    }
    TacProgram prog;
    int errors = tac_read(text, path, &prog);
    free(text);
    if (errors) {
        tac_free(&prog);
        return VM_LOAD_ERROR;
    }
    int status = vm_run(&prog, path, stdout, &opt);
    tac_free(&prog);
    return status;
}
