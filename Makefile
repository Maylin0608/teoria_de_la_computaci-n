# Makefile - builds the Mini-Lang compiler (mlc) and TAC runner (mlrun).
#
#   make            build bin/mlc and bin/mlrun
#   make test       build, run unit tests and the end-to-end test suite
#   make unit       run only the unit tests
#   make clean      remove build artifacts

CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
CPPFLAGS += -D_POSIX_C_SOURCE=200809L
BIN     := bin
OBJDIR  := build

COMMON_SRC   := src/common/util.c
FRONT_SRC    := src/lexer/lexer.c src/parser/ast.c src/parser/parser.c \
                src/semantics/semantic.c src/ir/codegen.c
TAC_SRC      := src/ir/tac.c
VM_SRC       := src/runtime/vm.c

MLC_SRC   := src/main.c $(COMMON_SRC) $(FRONT_SRC) $(TAC_SRC)
MLRUN_SRC := src/runtime/mlrun.c $(COMMON_SRC) $(TAC_SRC) $(VM_SRC)
UNIT_SRC  := tests/unit/unit_tests.c $(COMMON_SRC) $(FRONT_SRC) $(TAC_SRC) $(VM_SRC)

obj = $(patsubst %.c,$(OBJDIR)/%.o,$(1))

.PHONY: all test unit e2e clean

all: $(BIN)/mlc $(BIN)/mlrun

$(OBJDIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(BIN)/mlc: $(call obj,$(MLC_SRC))
	@mkdir -p $(BIN)
	$(CC) $(CFLAGS) $^ -o $@

$(BIN)/mlrun: $(call obj,$(MLRUN_SRC))
	@mkdir -p $(BIN)
	$(CC) $(CFLAGS) $^ -o $@

$(BIN)/unit_tests: $(call obj,$(UNIT_SRC))
	@mkdir -p $(BIN)
	$(CC) $(CFLAGS) $^ -o $@

unit: $(BIN)/unit_tests
	./$(BIN)/unit_tests

e2e: all
	./scripts/run_tests.sh

test: unit e2e

clean:
	rm -rf $(BIN) $(OBJDIR) tests/out

-include $(shell find $(OBJDIR) -name '*.d' 2>/dev/null)
