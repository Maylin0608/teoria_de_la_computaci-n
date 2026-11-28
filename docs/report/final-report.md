---
title: "From Source to Execution: A Complete Mini-Lang Compiler in C"
subtitle: "Theory of Computation — Final Project Report"
---

| | |
|---|---|
| **Project title** | From Source to Execution: A Complete Mini-Lang Compiler in C |
| **Team members** | [Member 1 — ID], [Member 2 — ID], [Member 3 — ID], [Member 4 — ID] |
| **Author of this copy** | [Your name] |
| **Course** | [Course name and section], Universidad de las Américas Puebla |
| **Instructor** | [Instructor name] |
| **Date** | [Submission date] |
| **Repository** | [Repository URL] |
| **Release tag** | `v1.0` — [Repository URL]/releases/tag/v1.0 |

```{=openxml}
<w:p><w:r><w:br w:type="page"/></w:r></w:p>
```

# 1. Executive Summary

We built **mlc**, a compiler written in C11 for **Mini-Lang**, a small statically typed imperative language with `int` and `bool` variables, arithmetic, relational and logical expressions, `if`/`else`, `while`, nested block scopes and `print`. The compiler translates a `.src` file through four phases (lexical analysis, LL(1) parsing, semantic analysis and code generation) into **Three-Address Code (TAC)**, and a separate program, **mlrun**, interprets the TAC. The whole pipeline works end-to-end: `make` builds both tools with no external dependencies, `scripts/compile.sh prog.src -o prog.tac` compiles, `scripts/run.sh prog.tac` executes, and `scripts/minilang.sh prog.src out/` does both while saving the artifact of every stage (`tokens.json`, `ast.json`, `semantic.json`, `program.tac`, `output.txt`).

**Evidence of correctness.** `make test` runs **17/17 end-to-end tests passing** (4 basic, 4 control-flow, 3 semantic-error, 1 syntax-error, 1 lexical-error, 3 integration and 1 runtime-error test, so 6 of the 17 are negative tests) and **20/20 unit tests passing** (71 individual checks across lexer, parser, semantic analyzer, code generator and VM). Every end-to-end test compares the exact emitted TAC, the program output and, for negative tests, the exact diagnostics including line and column. The expected outputs of the integration programs were computed independently with a Python reference rather than copied from the compiler. In addition, the tools were run under AddressSanitizer/UndefinedBehaviorSanitizer and Valgrind (no memory errors), and `scripts/fuzz.sh` compiled and ran hundreds of random inputs (random character streams and randomly generated well-typed programs) without a crash.

**Key artifacts:** `README.md` (build, usage, instruction set, worked examples), `docs/language-spec.md` (tokens, grammar, typing rules, semantics), `tests/` (programs and expected results), `scripts/` (`compile.sh`, `run.sh`, `minilang.sh`, `run_tests.sh`, `ci.yml`), and `docs/design-diagram.png`.

# 2. Problem Framing & Scope Control (Identify)

A compiler is a textbook *complex engineering problem* in the sense of the ABET SO1 rubric: it has many component parts (five cooperating modules), the parts are coupled by contracts that can silently drift (token kinds, AST shape, type annotations, IR format), and it spans several areas of the course: regular languages (scanner), context-free grammars (parser), attribute/typing rules (semantic analysis) and an abstract machine (interpreter). The core difficulty is not any single phase but keeping all of them consistent so that a program that is accepted is also translated and executed correctly.

## 2.1 Language scope

| Feature | Supported | Notes |
|---|---|---|
| Types | `int` (32-bit signed), `bool` | no implicit conversion between them |
| Declarations | `int x;`, `bool ok = true;`, `int a, b = 2;` | default value 0 / false |
| Assignment | `x = expr;` | types must match |
| Arithmetic | `+ - * / %`, unary `-` | `%` is an extension of the minimum set |
| Relational | `< <= > >= == !=` | `==`/`!=` also compare bools |
| Logical | `&& \|\| !` | short-circuit evaluation |
| Conditionals | `if (c) {…} else {…}`, `else if` | condition must be `bool` |
| Loops | `while (c) {…}` | condition must be `bool` |
| Blocks | `{ … }` | each block is a new scope; shadowing allowed |
| Output | `print(expr);` | prints int, or bool as `true`/`false` |
| Comments | `// …`, `/* … */` | |

## 2.2 Non-goals

Functions, arrays, strings, floating point, input statements, `for`/`break`/`continue`, object orientation, exceptions, and any optimisation of the generated code (SSA, register allocation, constant folding). These were excluded explicitly by the project statement or because they add effort without adding evidence of the course concepts.

## 2.3 Constraints and assumptions

* **Platform:** any POSIX system with a C11 compiler and `make`; developed and tested on Ubuntu 24.04 (x86-64) with GCC 13.3 and Clang 18. No third-party libraries or generator tools (no Flex/Bison), so the scanner and parser show the theory directly.
* **Grammar frozen** at the start of integration (see `docs/language-spec.md`): changes after that point required updating the spec, the unit tests and the expected outputs in the same commit.
* **Integers** are 32-bit two's complement with wrap-around; division truncates toward zero.
* All artifacts are in English; the live demo may be in Spanish.

## 2.4 Risks and mitigations

| Risk | Impact | Mitigation |
|---|---|---|
| Token drift between scanner and parser (a token kind renamed or added in one place only) | parser rejects valid programs | single `TokenKind` enum in `lexer.h` used by both; unit test pinning the token stream of a sample statement |
| Semantic corner cases (shadowing, self-reference in initialisers, error cascades) | wrong acceptance or a flood of messages | explicit rules R1–R5; `TYPE_ERROR` absorbs errors; dedicated negative tests 09–11 |
| Name clashes between user variables and compiler temporaries (`t1`) | silent wrong results | analyzer assigns unique *storage* names (`t1.1`, `x.1`); test 16 |
| Short-circuit semantics lost in code generation | runtime errors in valid programs | jumping-code scheme; test 08 would crash with a division by zero if `&&` were evaluated eagerly |
| Runtime design (undefined variables, infinite loops, division by zero) | crashes or hangs during the demo | VM checks every read, has a step limit and reports errors with exit status 3; test 17 |
| Divergence between documentation and behaviour | lost points, confusion | README examples are copied from real compiler output; CI runs every test on every push |

# 3. Solution Design & Justification (Formulate)

## 3.1 Architecture overview

![Compiler pipeline, data exchanged between phases, per-stage artifacts and error kinds.](../design-diagram.png){width=100%}

```
source.src ─► lexer ─► parser ─► semantics ─► codegen ─► program.tac ─► mlrun ─► output
            Token[]     AST     annotated AST    TAC (text)            TAC VM
                                + symbol table
```

The compiler (`mlc`) and the interpreter (`mlrun`) are two separate executables that communicate only through the textual `.tac` file. This keeps the IR honest: anything the VM needs must be in the documented instruction set, and hand-written TAC (such as the examples in the project statement) can be executed directly.

## 3.2 Module interfaces

**Tokens (`src/lexer/lexer.h`).** `Token { kind, lexeme, value, line, col }`. Kinds: 8 keywords, `IDENTIFIER`, `NUMBER`, 15 operators (`+ - * / % < <= > >= == != && || ! =`), 6 delimiters and `EOF`. Contract: the array always ends with exactly one `EOF` token, so the parser never reads past the end. For `x = 1;` the scanner produces `(IDENTIFIER,"x",1:1) (ASSIGN,"=",1:3) (NUMBER,"1",1:5) (SEMICOLON,";",1:6) (EOF)`.

**AST (`src/parser/ast.h`).** One node type with a `kind` tag: expression kinds `IntegerLiteral, BooleanLiteral, Variable, UnaryOp, BinaryOp` and statement kinds `Program, Block, Declaration, Assignment, If, While, Print`. Snippet produced by `mlc --tree` for `sum = sum + x;`:

```
|-- Assignment sum
|   `-- value: BinaryOp '+' : int
|       |-- Variable sum : int
|       `-- Variable x : int
```

**Symbol table (`src/semantics/semantic.h`).** `Symbol { name, storage, type, scopeDepth, line, col }`. It is written to `semantic.json`:

```json
{"status": "PASSED",
 "errors": {"undeclaredVariables": 0, "duplicateDeclarations": 0,
            "typeErrors": 0, "invalidConditions": 0},
 "symbolTable": [
   {"name": "x",   "storage": "x",   "type": "int",  "scopeDepth": 1, "line": 1, "col": 5},
   {"name": "sum", "storage": "sum", "type": "int",  "scopeDepth": 1, "line": 2, "col": 5},
   {"name": "ok",  "storage": "ok",  "type": "bool", "scopeDepth": 1, "line": 3, "col": 6}]}
```

**IR (`src/ir/tac.h`).** Thirteen instruction forms, listed in Appendix B. Operands are variables, temporaries `t1, t2, …`, integer constants or `true`/`false`; labels are `L1, L2, …`.

## 3.3 Design choices and trade-offs

**TAC vs. bytecode.** We chose textual TAC. It is the representation used in the course slides, it is readable by humans (each line is one operation with at most three addresses), so the output of code generation can be reviewed and diffed directly in tests, and it maps one-to-one onto the AST. A stack bytecode would be more compact and faster to interpret, but its output is harder to inspect, and speed is not a goal of this project. The interpreter still gets most of the speed back by *linking* the program once before running it: every label is resolved to an instruction index and every variable name to a slot number, so the execute loop never does a string lookup.

**Control-flow representation.** Control flow is expressed only with labels and (conditional) jumps, in the style of Aho, Lam, Sethi and Ullman. Conditions are compiled as *jumping code*: `gen_cond(e, T, F)` emits code that jumps to label `T` when `e` is true and to `F` when false, where either label may be "fall through". This gives short-circuit `&&`/`||` for free, avoids materialising booleans in conditions, and lets relational tests become a single `ifFalse a < b goto L` instruction. A side effect is that the code is naturally split into basic blocks (each label starts one, each jump ends one), which a later optimiser could use.

**Type system and codegen.** The type system is deliberately strict: no implicit conversion between `int` and `bool`, conditions must be `bool`, and `==`/`!=` require both sides to have the same type. Because code generation only runs on programs that type-check, it never inspects values at run time to decide what to do; it uses the static type for two decisions: `print` vs. `printb`, and whether `&&`/`||` need jumping code. Booleans are stored as 0/1, so the VM needs only one kind of value.

**Scopes and storage names.** Block scoping with shadowing is implemented with a stack of scopes. Because TAC has a single flat namespace, the analyzer gives every declaration a unique *storage* name (`x`, then `x.1`, `x.2` for shadowing declarations; user variables called like temporaries become `t1.1`). The dot cannot appear in a source identifier, so the renaming can never clash.

**Error-handling strategy.** All diagnostics share the format `file:line:col: <phase> error: <message>`, the format used by GCC and Clang, so editors can jump to the location. Each phase reports all of its errors and the pipeline stops after the first phase that reported any, so the code generator only ever sees valid input ("fail fast" between phases, but "report many" within a phase). The parser recovers in *panic mode*: it skips to the next `;`, `}` or statement keyword. It also has one *phrase-level* repair: if a `;` is missing and the next token starts a new line, it reports the error at the end of the previous line and continues as if the `;` were there. The semantic analyzer assigns the internal type `error` to an ill-typed expression and accepts it everywhere afterwards, so one mistake produces exactly one message.

# 4. Implementation Highlights

## 4.1 Reused and implemented components

The project statement assumes that the parser and semantic analyzer from the third partial exam are reused. **[TEAM: describe here what you reused from the exam. If your exam analyzers were written in another language or with a different AST, state that the C versions in `src/parser` and `src/semantics` re-implement the same grammar and rules so that all phases share one AST and one build.]** The components implemented for the final integration are the scanner, the TAC instruction set with its reader and writer, the code generator, the TAC interpreter, the compiler driver, and the test harness and scripts. In total the project has about 3,200 lines of C (about 370 of them unit tests) and about 200 lines of shell scripts.

## 4.2 Key algorithms and patterns

**Scanner as a DFA.** `next_token()` is a hand-coded deterministic automaton: the first character selects a state (identifier, number, operator); identifiers and numbers loop while the character class allows; two-character operators are recognised with one character of look-ahead before the one-character table (maximal munch). Keywords are recognised by looking up each identifier lexeme in a keyword table, which keeps the automaton small.

**LL(1) recursive descent.** Each non-terminal is one C function. The six binary precedence levels are table-driven: `parse_level(p, i)` parses level `i+1` operands in a loop, which builds left-leaning trees and therefore gives left associativity (`20 - 5 - 3` becomes `(20 - 5) - 3`). Recovery uses `setjmp`/`longjmp`: every statement installs a recovery point, a syntax error jumps back to it, and the parser resynchronises.

**Expression code generation.** `gen_value(e)` is a post-order traversal: it generates the operands first, then emits `tK := a op b` with a fresh temporary and returns `tK` as the operand of the parent. Literals and variables generate no code; they are returned directly as operands.

**Short-circuit logic and branching.** The heart of the code generator, abridged from `src/ir/codegen.c`:

```c
/* Jumping code: go to t if e is true, to f if e is false (FALL = next). */
static void gen_cond(Gen *g, const Ast *e, int t, int f) {
    if (e->kind == AST_UNARY && e->op == OP_NOT) {
        gen_cond(g, e->left, f, t);           /* !e: swap the exits     */
        return;
    }
    if (e->kind == AST_BINARY && e->op == OP_AND) {
        /* left false => whole && false: right operand is skipped       */
        int lf = f != FALL ? f : new_label(g);
        gen_cond(g, e->left, FALL, lf);
        gen_cond(g, e->right, t, f);
        if (f == FALL) emit_label(g, lf);
        return;
    }
    if (e->kind == AST_BINARY && e->op == OP_OR) {
        /* left true => whole || true: right operand is skipped         */
        int lt = t != FALL ? t : new_label(g);
        gen_cond(g, e->left, lt, FALL);
        gen_cond(g, e->right, t, f);
        if (t == FALL) emit_label(g, lt);
        return;
    }
    /* relational or bool value: one (ifFalse) a rel b goto L ...       */
}
```

**Looping.** `while (c) S` becomes `Lbegin: <c, false → Lend>; S; goto Lbegin; Lend:`, and `if (c) S1 else S2` becomes `<c, false → Lelse>; S1; goto Lend; Lelse: S2; Lend:`. Both are generated by structural recursion, so arbitrarily nested statements need no special handling.

**Interpreter.** `mlrun` parses the text into the same `TacInstr` array used by the generator, links it (labels to indices, names to slots, rejecting duplicate or undefined labels), then runs a classic fetch–decode–execute loop with a program counter. Arithmetic is done in 64 bits and wrapped to 32 bits, which avoids undefined behaviour in C on overflow.

## 4.3 Cross-module invariants

1. The token array ends with exactly one `EOF`; the parser never advances past it.
2. The parser leaves `type = UNKNOWN` and `storage = NULL`; after a successful semantic pass every expression has `type ∈ {int, bool}` and every variable reference, assignment and declaration has a non-null, unique `storage`.
3. Code generation is called only when lexical, syntax and semantic error counts are all zero.
4. Every label used by a jump is emitted exactly once; temporaries are written once, before they are read (single assignment).
5. `src/ir/tac.h` is the only interface shared by `mlc` and `mlrun`; `tac_read(tac_write(P))` gives back `P`.

These invariants are what the unit tests pin down (Section 5).

# 5. Testing Strategy & Result Interpretation (Evaluate solutions)

## 5.1 Test plan

* **Unit tests** (`tests/unit/unit_tests.c`, 20 tests, 71 checks) exercise each module through its header only: token kinds, positions and comments; precedence, associativity and recovery in the parser; error counters, absence of cascades and storage renaming in the analyzer; the exact TAC for the assignment, if/else and while examples of the project statement; short-circuit ordering; and the VM on hand-written TAC, including runtime and load errors.
* **End-to-end tests** (`scripts/run_tests.sh`, 17 programs) run the real executables and compare the exact TAC (`.tac`), the program output (`.out`), the exact compiler diagnostics for negative tests (`.cerr`), or the runtime error (`.rerr`).
* **Robustness checks** (run before the release): all tests under AddressSanitizer + UBSan and Valgrind; `scripts/fuzz.sh 300` feeds 300 random character streams to `mlc` (it must never crash) and compiles and runs 300 randomly generated well-typed programs (seeds 1–300, `tests/fuzz/gen_programs.py`).
* **Coverage goals:** every token kind, every grammar production, every semantic rule R1–R5 in both its passing and failing form, every TAC instruction, and every error-reporting path in at least one test.

## 5.2 Test suite summary

| # | Test | Category | Expected | Result |
|---|---|---|---|---|
| 01 | declarations | basic | defaults 0/false, initialisers | PASS |
| 02 | arithmetic | basic | `14 20 4 1 5` (precedence) | PASS |
| 03 | associativity | basic | `12 5 2 7 -3 -1 -2147483648` | PASS |
| 04 | booleans | basic | 9 bool results, `&&` before `\|\|` | PASS |
| 05 | if_else | control flow | `1 200 300 10` | PASS |
| 06 | while_sum | control flow | `6` (program from the slides) | PASS |
| 07 | nested_loops | control flow | `1 4 9 16 6` | PASS |
| 08 | short_circuit | control flow | `0 2 false 2`, no division by zero | PASS |
| 09 | err_undeclared | semantic error | 2 errors: `y` at 4:1, `z` at 5:7 | PASS |
| 10 | err_type_mismatch | semantic error | 4 errors (assign ×2, operand, condition) | PASS |
| 11 | err_scope_duplicate | semantic error | duplicate `x`, `inner` out of scope, `k` in own initialiser | PASS |
| 12 | err_syntax | syntax error | 4 errors reported in one run | PASS |
| 13 | err_lexical | lexical error | `&`, `12abc`, `99999999999`, `@` | PASS |
| 14 | int_primes | integration | 15 primes below 50, then `15` | PASS |
| 15 | int_fib_gcd | integration | 12 Fibonacci numbers, `21`, `111`, `true` | PASS |
| 16 | int_scopes | integration | `2 true 102 1 105` | PASS |
| 17 | runtime_div_zero | runtime error | `20 30 60`, then division-by-zero error | PASS |

**Totals:** 17/17 end-to-end and 20/20 unit tests pass. The project requires at least 4 basic, 4 control-flow, 2 semantic-error and 2 integration tests; we have 4, 4, 3 and 3, plus 3 additional negative tests (syntax, lexical and runtime errors).

**Failures found during development and their fixes.** (1) The first version of the parser recovery lost the statement that followed a missing `;`, because panic mode skipped up to the *next* `;`; the unit test "panic-mode recovery" expected 3 errors and got 2. We added phrase-level recovery (insert the `;` when the next token is on a new line), and the test now passes. (2) Missing-`;` errors were first reported at the start of the *next* line, which is confusing; they are now reported right after the last token of the statement (`12_err_syntax.src:2:6`). (3) Diagnostics such as "cannot assign a int value" were reworded to "a value of type int". [TEAM: add any other bugs you found and fixed while integrating, for example in your exam code.]

## 5.3 Representative transcript

Source (`tests/06_while_sum.src`, the example from the course slides) → emitted TAC → runner output:

```
int x; int sum; bool ok;           |      decl int x
x = 1;                             |      decl int sum
sum = 0;                           |      decl bool ok
while (x <= 3) {                   |      x := 1
  sum = sum + x;                   |      sum := 0
  x = x + 1;                       |  L1:
}                                  |      ifFalse x <= 3 goto L2
ok = sum == 6;                     |      t1 := sum + x
if (ok) { print(sum); }            |      sum := t1
else    { print(0);   }            |      t2 := x + 1
                                   |      x := t2
                                   |      goto L1
                                   |  L2:
                                   |      t3 := sum == 6
                                   |      ok := t3
                                   |      ifFalse ok goto L3
                                   |      print sum
                                   |      goto L4
                                   |  L3:
                                   |      print 0
                                   |  L4:
                                   |      halt
```

```
$ scripts/run.sh tests/06_while_sum.tac --vars
6
--- final variable values ---
x = 4
sum = 6
ok = true
t1 = 6
t2 = 4
t3 = 1
```

Expected output `6`, actual output `6` (temporaries have no declared type, so `t3` is shown as 1). The loop runs three times (`x` = 1, 2, 3) and exits when `x <= 3` becomes false with `x = 4`.

A negative example (`tests/09_err_undeclared.src`):

```
$ bin/mlc tests/09_err_undeclared.src
tests/09_err_undeclared.src:4:1: semantic error: undeclared variable 'y' (declare it first, e.g. 'int y;')
tests/09_err_undeclared.src:5:7: semantic error: undeclared variable 'z' (declare it first, e.g. 'int z;')
tests/09_err_undeclared.src: compilation failed: 2 semantic error(s)
$ echo $?
1
```

## 5.4 Edge cases considered

* **Precedence:** `x + y * 4 = 14`; `!(a < b) || b == 9 && a > 6` parses as `… || (… && …)`.
* **Associativity:** `20 - 5 - 3 = 12`, `100 / 10 / 2 = 5`.
* **Integer semantics:** `7 / -2 = -3`, `-7 % 3 = -1`, `2147483647 + 1 = -2147483648`, literal `99999999999` rejected by the scanner.
* **Undeclared identifiers** in expressions and as assignment targets; a variable used in its own initialiser; a block-local variable used after its block.
* **Type mismatches** in assignments, initialisers, operands and conditions; comparison of `int` with `bool`.
* **Scopes:** shadowing with a different type, variables re-initialised on every loop iteration, user variable named `t1`.
* **Short-circuit:** `d != 0 && n / d > 1` with `d = 0`, both in a condition and stored in a variable.

## 5.5 What the results mean

Every requirement in the project statement is covered by at least one passing test, and each negative test checks the exact message and position, not only that the compiler failed. Together with the sanitizer runs and random testing, this gives us high confidence that (a) valid programs within the documented subset are translated and executed correctly, and (b) invalid programs are rejected with a useful message and no crash. The remaining risks are in combinations of features that no test combines, which the random generator only partly covers because it checks for crashes, not for correct output. Known limitations: runtime errors point to the TAC line, not the source line; the generated code is not optimised (one temporary per operator); and partially built AST nodes are not freed when the parser stops on syntax errors (the process exits right afterwards, so this has no visible effect).

# 6. Application of Tools & Engineering Practice (Apply resources)

**Tooling.** C11 with GCC 13.3 and Clang 18; GNU Make 4.3 with automatic header dependencies (`-MMD -MP`); everything compiles with `-Wall -Wextra -Wpedantic -Werror`. Command-line tools: `mlc` (with `--emit-dir`, `--stage`, `--tree`, `--summary`) and `mlrun` (with `--trace`, `--vars`, `--max-steps`). Valgrind and GCC's AddressSanitizer/UBSan for memory and undefined-behaviour checks; Python 3 only to compute independent expected outputs.

**Automation.** `make test` runs everything; `scripts/run_tests.sh [-v] [filter]` runs the end-to-end suite and prints a unified diff for any mismatch; `scripts/run_tests.sh --update` regenerates expected TAC and diagnostics after an intentional change, but never the expected program output, which is treated as the specification. The GitHub Actions workflow `.github/workflows/ci.yml` (a copy is kept at `scripts/ci.yml`, as in the recommended layout) builds with both GCC and Clang and runs both test suites on every push and pull request, uploading `tests/out/` when a test fails. There is no randomness in the compiler, so results are reproducible bit for bit; the program generator used for robustness testing takes an explicit seed (`python3 tests/fuzz/gen_programs.py <seed>`).

**Version control.** Git, one commit per pipeline phase so that history mirrors the architecture: build system → lexer → parser → semantic analyzer → IR and code generator → VM and driver → tests and CI → documentation. The release is the annotated tag `v1.0`. [TEAM: describe your branching model, for example feature branches per phase merged through pull requests with one reviewer, and list notable PRs.]

**Team process.** [TEAM: fill in.] Suggested split following the project statement:

| Role | Member | Main responsibility |
|---|---|---|
| Build/CI | [name] | Makefile, scripts, CI workflow, release tag |
| Runtime/VM | [name] | `src/runtime`, TAC reader |
| Codegen | [name] | `src/ir/codegen.c`, TAC design |
| Docs/Testing | [name] | README, language spec, tests, report |

Cadence: [e.g. two stand-ups per week]. Issue board snapshot: [insert screenshot of the GitHub Projects board].

# 7. Code Quality & Documentation

**Layout and rationale.** One directory per phase under `src/` (`lexer`, `parser`, `semantics`, `ir`, `runtime`, `common`), each with a header that is the module's only public interface; tests under `tests/` (one file per expectation type), scripts under `scripts/`, documentation under `docs/`. The layout follows the one recommended in the project statement, so a reader can find the code for a stage from the pipeline diagram.

**Documentation assets.** `README.md` (quick start, CLI reference, module overview, instruction set, four worked examples, error handling, test table, limitations, extension guide); `docs/language-spec.md` (token table, EBNF grammar, precedence table, typing rules, dynamic semantics, TAC summary, diagnostics); `docs/design-diagram.svg/.png`; and a header comment in every source file explaining its role and contract.

**Style and conventions.** C11, four-space indentation, `snake_case` functions, `UPPER_CASE` enum constants with a module prefix (`TOK_`, `AST_`, `TAC_`), one-line comments for intent rather than mechanics, no global mutable state except the source file name used in diagnostics, and allocation helpers (`xmalloc`, `xstrdup`) that abort on out-of-memory so callers never deal with `NULL`. Example (`src/semantics/semantic.c`, rule R5):

```c
/* R5: the condition of if/while must have type bool. An expression that
 * already produced an error has TYPE_ERROR and is not reported again. */
static void check_condition(Analyzer *a, Ast *cond, const char *keyword) {
    Type t = check_expr(a, cond);
    if (t != TYPE_BOOL && t != TYPE_ERROR) {
        diag_error("semantic", cond->line, cond->col,
                   "condition of '%s' must be bool, but it is %s "
                   "(hint: compare it, e.g. 'x != 0')",
                   keyword, type_name(t));
        a->res->bad_conditions++;
    }
}
```

**Maintainability: adding a `for` loop.** (1) Lexer: add `TOK_FOR` and the keyword entry. (2) Parser/AST: add `AST_FOR` with init, condition, step and body, and a `parse_for()` function. (3) Semantics: open a scope for the init declaration and apply rule R5 to the condition. (4) Codegen: emit `init; Lbegin: <cond, false → Lend>; body; step; goto Lbegin; Lend:`. (5) Tests: add a `.src` and `.out`, run `run_tests.sh --update`, and review the generated `.tac`. The TAC format and the interpreter do not change, which shows that the IR boundary isolates the front end from the back end.

# 8. Demonstration Plan (Presentation Readiness)

Total 8–10 minutes. [TEAM: assign presenters.]

| Time | Presenter | Content |
|---|---|---|
| 0:00–1:30 | [name] | Problem and language overview: the pipeline diagram, a one-slide grammar excerpt and the typing rules. |
| 1:30–4:30 | [name] | **Live demo 1 (valid, non-trivial program):** `scripts/minilang.sh tests/14_int_primes.src demo/`; open `tokens.json`, `ast.json` (or `--tree`), `semantic.json`, `program.tac`; point out labels, jumps and temporaries; show the output (15 primes). Optionally `scripts/run.sh demo/program.tac --trace | head`. |
| 4:30–6:30 | [name] | **Live demo 2 (semantic error):** `bin/mlc tests/10_err_type_mismatch.src`; read the four diagnostics with line/column; fix one line in the editor and recompile. **Failure demo:** `bin/mlc tests/12_err_syntax.src` shows recovery (4 errors in one run); `tests/08_short_circuit.src` shows why short-circuit matters. |
| 6:30–8:30 | [name] | Evidence of correctness: `make test` (17/17 and 20/20), CI badge, bugs found and fixed, limitations. |
| 8:30–10:00 | all | Questions. |

Backup: if the live environment fails, the same commands and their output are recorded in `docs/report/demo-transcript.txt`.

# 9. Reproducibility Appendix (Required)

**Exact commands** (copy and paste):

```sh
git clone [REPOSITORY URL] minilang && cd minilang
git checkout v1.0
make                       # builds bin/mlc and bin/mlrun
make test                  # unit tests + end-to-end tests; must print 20/20 and 17/17

# compile and run one program
bin/mlc tests/06_while_sum.src -o out.tac
bin/mlrun out.tac          # prints 6

# keep every stage's artifact
scripts/minilang.sh tests/14_int_primes.src build/primes
ls build/primes            # ast.json output.txt program.tac semantic.json tokens.json

# compare one test by hand
bin/mlc tests/15_int_fib_gcd.src -o /tmp/f.tac && diff tests/15_int_fib_gcd.tac /tmp/f.tac
bin/mlrun /tmp/f.tac | diff tests/15_int_fib_gcd.out -
```

**Environment used for the reported results:** Ubuntu 24.04.5 LTS, Linux x86-64; GCC 13.3.0 and Clang 18; GNU Make 4.3; GNU bash 5.2; Git 2.43. No other dependencies. It should also build on macOS with Xcode command-line tools and on Windows under WSL. [TEAM: add the OS and compiler versions of your own machines if they differ.]

**Inputs and expected outputs:** `tests/*.src` are the inputs. Next to each: `.tac` (expected TAC), `.out` (expected program output), `.cerr` (expected compiler diagnostics) and `.rerr` (expected runtime error). Actual results are written to `tests/out/`, and differences are shown as unified diffs (`tests/out/*.diff`).

**Release tag:** `v1.0` — [Repository URL]/releases/tag/v1.0.

# 10. References

1. A. V. Aho, M. S. Lam, R. Sethi, J. D. Ullman. *Compilers: Principles, Techniques, and Tools*, 2nd ed. Pearson, 2006. Chapters 3 (lexical analysis), 4.4 (recursive-descent parsing and error recovery), 6.2 and 6.6 (three-address code and jumping code for boolean expressions).
2. M. Sipser. *Introduction to the Theory of Computation*, 3rd ed. Cengage, 2012. Chapters 1–2 (regular and context-free languages).
3. R. Nystrom. *Crafting Interpreters*. Genever Benning, 2021. Panic-mode error recovery and the design of interpreter loops.
4. Course material: "Proyecto 2026" slides and "From Source to Execution: Building a Complete Mini-Language Compiler" project statement, Theory of Computation, UDLAP.
5. ABET Student Outcome 1 rubric, School of Engineering, UDLAP.

# Appendix A. Full grammar (EBNF)

```ebnf
program     = { statement } EOF ;
statement   = declaration | assignment | if_stmt | while_stmt | print_stmt | block ;
declaration = type declarator { "," declarator } ";" ;
declarator  = IDENTIFIER [ "=" expression ] ;
type        = "int" | "bool" ;
assignment  = IDENTIFIER "=" expression ";" ;
if_stmt     = "if" "(" expression ")" block [ "else" ( block | if_stmt ) ] ;
while_stmt  = "while" "(" expression ")" block ;
print_stmt  = "print" "(" expression ")" ";" ;
block       = "{" { statement } "}" ;
expression  = or_expr ;
or_expr     = and_expr   { "||" and_expr } ;
and_expr    = equality   { "&&" equality } ;
equality    = relational { ( "==" | "!=" ) relational } ;
relational  = additive   { ( "<" | "<=" | ">" | ">=" ) additive } ;
additive    = term       { ( "+" | "-" ) term } ;
term        = unary      { ( "*" | "/" | "%" ) unary } ;
unary       = ( "!" | "-" ) unary | primary ;
primary     = NUMBER | "true" | "false" | IDENTIFIER | "(" expression ")" ;
```

# Appendix B. TAC instruction catalog

| Instruction | Semantics | Generated for |
|---|---|---|
| `decl int x` / `decl bool x` | `x ← 0` (type recorded for debugging) | declarations |
| `x := a` | `x ← a` | assignments, initialisers, bool results |
| `x := a op b` | `x ← a op b`; relational results are 0/1; `/` and `%` by zero is a runtime error | binary operators |
| `x := - a`, `x := ! a` | negation, logical not | unary operators |
| `goto L` | `pc ← L` | end of then-part, end of loop body |
| `if a goto L` | if `a ≠ 0` then `pc ← L` | `\|\|` on bool variables |
| `ifFalse a goto L` | if `a = 0` then `pc ← L` | `if`/`while` on bool variables |
| `if a rel b goto L` | if `a rel b` then `pc ← L` | `\|\|` and `!` on comparisons |
| `ifFalse a rel b goto L` | if not `a rel b` then `pc ← L` | `if`/`while` on comparisons |
| `L:` | marks a jump target | statement boundaries |
| `print a` / `printb a` | output decimal / `true`-`false` | `print` |
| `halt` | stop | end of program |

# Appendix C. Additional test listing

`tests/14_int_primes.src` and its generated TAC (excerpt), showing nested loops, a short-circuit `&&` in a loop condition and a block-local variable that is re-declared on every iteration:

```
while (n < 50) {                         L1:
    int d = 2;                               ifFalse n < 50 goto L2
    bool prime = true;                       decl int d
    while (d * d <= n && prime) {            d := 2
        if (n % d == 0) {                    decl bool prime
            prime = false;                   prime := true
        }                                L3:
        d = d + 1;                           t1 := d * d
    }                                        ifFalse t1 <= n goto L4
    if (prime) {                             ifFalse prime goto L4
        print(n);                            t2 := n % d
        count = count + 1;                   ifFalse t2 == 0 goto L5
    }                                        prime := false
    n = n + 1;                           L5:
}                                            t3 := d + 1
print(count);                                d := t3
                                             goto L3
                                         L4:
                                             ifFalse prime goto L6
                                             print n
                                             t4 := count + 1
                                             count := t4
                                         L6:
                                             t5 := n + 1
                                             n := t5
                                             goto L1
                                         L2:
                                             print count
                                             halt
```

# Appendix D. Mapping of deliverables to the ABET SO1 rubric

| Rubric element | Where it is addressed |
|---|---|
| **Identify** (characteristics of a complex problem) | Section 2: many interdependent components, explicit scope and non-goals, constraints, risk table with mitigations. |
| **Formulate** (appropriate, principled solution) | Section 3 and `docs/language-spec.md`: regular definitions → DFA scanner, LL(1) CFG → recursive descent, typing rules → semantic analyzer, jumping-code translation scheme → TAC; justified trade-offs (TAC vs. bytecode, error strategy). |
| **Evaluate solutions** (logical, exhaustive interpretation) | Section 5: unit + end-to-end + negative + robustness tests, pass/fail matrix, transcripts, edge cases, interpretation of confidence and limitations. |
| **Apply resources** (techniques, skills, modern tools) | Section 6: C11 toolchain with warnings as errors, Make, shell harness, GitHub Actions CI with two compilers, sanitizers, Valgrind, Git history and release tag. |
