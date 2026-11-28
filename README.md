# Mini-Lang Compiler — from source to execution

A complete compiler, written in C11, for **Mini-Lang**, a small imperative
language with `int`/`bool` variables, arithmetic, relational and logical
expressions, `if`/`else`, `while` and `print`. The compiler (`mlc`) translates
a `.src` file into **Three-Address Code** (`.tac`), and a TAC interpreter
(`mlrun`) executes it.

```
program.src ──► lexer ──► parser ──► semantic analysis ──► code generation ──► program.tac ──► mlrun ──► output
               tokens      AST       annotated AST +          TAC                             TAC VM
                                     symbol table
```

![pipeline](docs/design-diagram.png)

*Final project, Theory of Computation — team: `[TEAM MEMBERS]` — repository:
`[REPOSITORY URL]` — release tag `v1.0`.*

---

## 1. Quick start

Requirements: a C11 compiler (`gcc` or `clang`), `make`, a POSIX shell and
`bash` (for the test harness). No other dependencies.

```sh
make                                      # builds bin/mlc and bin/mlrun
make test                                 # 20 unit tests + 17 end-to-end tests

scripts/compile.sh tests/06_while_sum.src -o out.tac   # compile
scripts/run.sh out.tac                                 # run  -> prints 6

scripts/minilang.sh tests/06_while_sum.src build/demo  # compile + run, keep every stage's artifact
```

`scripts/minilang.sh` writes one artifact per stage, as in the project slides:

| Stage              | Input         | Output file              | Content                          |
|--------------------|---------------|--------------------------|----------------------------------|
| Lexical analysis   | program.src   | `tokens.json`            | token kind, lexeme, line, column |
| Syntactic analysis | tokens        | `ast.json`               | abstract syntax tree             |
| Semantic analysis  | AST           | `semantic.json`          | symbol table, types, error counters |
| Code generation    | validated AST | `program.tac`            | Three-Address Code               |
| Execution          | program.tac   | `output.txt`             | program output                   |

### Command-line reference

```
mlc [options] input.src
  -o FILE          write TAC to FILE (default: standard output)
  --tokens FILE    write the token stream as JSON
  --ast FILE       write the annotated AST as JSON
  --sem FILE       write the symbol table + error counters as JSON
  --emit-dir DIR   write tokens.json, ast.json, semantic.json, program.tac into DIR
  --stage S        stop after stage S: lex | parse | sem | tac
  --tree           print the AST as an indented tree (stderr)
  --summary        print the semantic-analysis summary (stderr)
  exit status: 0 ok, 1 compilation errors, 2 usage / I/O error

mlrun [options] program.tac
  --trace          print every executed instruction (stderr)
  --vars           print the final value of every variable (stderr)
  --max-steps N    abort after N instructions (default 100000000; 0 = unlimited)
  exit status: 0 ok, 2 malformed TAC, 3 runtime error
```

## 2. The language in one example

```c
int x;
int sum;
bool ok;

x = 1;
sum = 0;
while (x <= 3) {
  sum = sum + x;
  x = x + 1;
}
ok = sum == 6;
if (ok) { print(sum); } else { print(0); }   // prints 6
```

Supported: `int` and `bool` declarations (with optional initialisers and
several variables per declaration: `int a, b = 2;`), assignment, `+ - * / %`,
`< <= > >= == !=`, `&& || !` with short-circuit evaluation, unary `-`,
`if`/`else`/`else if`, `while`, nested blocks with their own scope, `print`,
and `//` and `/* */` comments. Full definition: [docs/language-spec.md](docs/language-spec.md).

## 3. Module overview

| Directory        | Module | Responsibility | Interface (header) |
|------------------|--------|----------------|--------------------|
| `src/lexer`      | Scanner | characters → `Token[]` (kind, lexeme, value, line, col); comments; lexical errors | `lexer.h` |
| `src/parser`     | Parser + AST | LL(1) recursive descent over the token array → AST; panic-mode error recovery | `parser.h`, `ast.h` |
| `src/semantics`  | Semantic analyzer | scoped symbol table, type checking, annotates each node with its `type` and each variable with its unique `storage` name | `semantic.h` |
| `src/ir`         | IR + code generator | TAC data structures, writer and reader; AST → TAC translation (temporaries, labels, jumping code) | `tac.h`, `codegen.h` |
| `src/runtime`    | TAC interpreter | links labels/variables, then runs a fetch–decode–execute loop | `vm.h` |
| `src/common`     | Utilities | allocation, file reading, uniform diagnostics, JSON helpers | `util.h` |
| `src/main.c`     | Driver `mlc` | runs the phases in order and stops at the first phase with errors | — |

> **Note on reuse.** The project statement assumes the parser and semantic
> analyzer built for the third partial exam are reused. `[TEAM: state here
> whether src/parser and src/semantics are your exam code or this C
> implementation of the same specification.]`

**Contracts between modules.** The token stream always ends with exactly one
`EOF` token. The parser leaves `type` and `storage` empty; the semantic
analyzer fills them on every expression and variable. The code generator is
only called when the analyzer reported zero errors, so it never needs to
check types. `src/ir/tac.h` is the only format shared by `mlc` and `mlrun`.

## 4. Instruction set (TAC)

| Instruction | Meaning |
|-------------|---------|
| `decl int x` / `decl bool x` | declare `x`, initialise to 0 / false |
| `x := a` | copy |
| `x := a op b` | `op` ∈ `+ - * / % < <= > >= == !=` |
| `x := op a` | `op` ∈ `-` (negate) or `!` (not) |
| `goto L` | jump |
| `if a goto L` / `ifFalse a goto L` | jump when `a` is true / false |
| `if a rel b goto L` / `ifFalse a rel b goto L` | jump when `a rel b` holds / does not hold |
| `L:` | label (may also prefix an instruction: `L1: z := 1`) |
| `print a` / `printb a` | print an int / a bool (`true`/`false`) |
| `halt` | stop |

Operands are variables, temporaries (`t1`, `t2`, …), integer constants and
`true`/`false`. Values are 32-bit signed integers (bools are 0/1).

## 5. Worked examples

### 5.1 Assignment — `x = a + 3;`

```
int a = 4;          │      decl int a
int x;              │      a := 4
x = a + 3;          │      decl int x
print(x);           │      t1 := a + 3
                    │      x := t1
                    │      print x
                    │      halt
```

Output: `7`. Every binary operator produces one instruction whose result
goes to a fresh temporary.

### 5.2 Conditional — `if (x < y) { z = 1; } else { z = 0; }`

```
    ifFalse x < y goto L1      # condition false -> else part
    z := 1                     # then part
    goto L2
L1:
    z := 0                     # else part
L2:
```

This is equivalent to the TAC in the project statement (`if x < y goto L1 …`)
but places the *then* part first, which needs one jump fewer on the
fall-through path.

### 5.3 Loop and full trace — `tests/06_while_sum.src`

```
    decl int x                 L1:                          L2:
    decl int sum                   ifFalse x <= 3 goto L2       t3 := sum == 6
    decl bool ok                   t1 := sum + x                ok := t3
    x := 1                         sum := t1                    ifFalse ok goto L3
    sum := 0                       t2 := x + 1                  print sum
                                   x := t2                      goto L4
                                   goto L1                  L3:
                                                                print 0
                                                            L4:
                                                                halt
```

`scripts/run.sh --trace --vars` shows each executed instruction and the final
values (`x = 4`, `sum = 6`, `ok = true`). The program prints `6`.

### 5.4 Short-circuit — `tests/08_short_circuit.src`

```c
if (d != 0 && n / d > 1) { print(1); } else { print(0); }    // d == 0
```
```
    ifFalse d != 0 goto L1     # left operand false -> skip the division
    t1 := n / d
    ifFalse t1 > 1 goto L1
    print 1
    goto L2
L1:
    print 0
L2:
```

Without short-circuit code generation this program would stop with a
division-by-zero runtime error; with it, it prints `0`.

## 6. Error handling

Every diagnostic has the form `file:line:col: <phase> error: <message>`.
Each phase reports **all** of its errors, then the pipeline stops, so the
next phase never sees invalid input.

```
$ bin/mlc tests/10_err_type_mismatch.src
tests/10_err_type_mismatch.src:4:1: semantic error: cannot assign a value of type bool to int 'n'
tests/10_err_type_mismatch.src:5:1: semantic error: cannot assign a value of type int to bool 'b'
tests/10_err_type_mismatch.src:6:5: semantic error: operator '+' expects int operands, but this operand is bool
tests/10_err_type_mismatch.src:7:5: semantic error: condition of 'if' must be bool, but it is int (hint: compare it, e.g. 'x != 0')
tests/10_err_type_mismatch.src: compilation failed: 4 semantic error(s)
```

* **Lexical**: unexpected characters (with a hint for `&`/`|`), malformed or
  too-large numbers, unterminated comments.
* **Syntax**: `expected X, found Y`. A missing `;` is reported right after the
  previous token; the parser then recovers (it inserts the `;` when the next
  token is on a new line, otherwise it skips to the next `;`, `}` or statement
  keyword) and continues.
* **Semantic**: undeclared variables, duplicate declarations in the same
  scope, type mismatches, non-bool conditions. Errors inside an expression do
  not cascade.
* **Runtime** (`mlrun`): division/modulo by zero, reading an undefined
  variable in hand-written TAC, step limit exceeded; the failing TAC line and
  instruction are printed and the exit status is 3.

## 7. Tests

```sh
make test                      # everything
make unit                      # unit tests only (tests/unit/unit_tests.c)
scripts/run_tests.sh           # end-to-end tests only
scripts/run_tests.sh -v err    # only tests whose name contains "err", showing diagnostics
```

Each `tests/NAME.src` comes with its expected results: `NAME.tac` (exact TAC),
`NAME.out` (program output), `NAME.cerr` (exact compiler diagnostics, for
negative tests) or `NAME.rerr` (expected runtime error). Actual results are
written to `tests/out/` and compared with `diff`.

| # | Test | Category | What it checks |
|---|------|----------|----------------|
| 01 | declarations | basic | declarations, initialisers, default values |
| 02 | arithmetic | basic | precedence of `* / %` over `+ -`, parentheses, unary minus |
| 03 | associativity | basic | left associativity, truncating division, 32-bit wrap-around |
| 04 | booleans | basic | relational/logical operators as values, `&&` over `\|\|` |
| 05 | if_else | control flow | if/else, if without else, else-if chain |
| 06 | while_sum | control flow | the example program from the course slides |
| 07 | nested_loops | control flow | nested `while` with `if` inside |
| 08 | short_circuit | control flow | `&&`/`\|\|` never evaluate a division by zero |
| 09 | err_undeclared | semantic error | undeclared identifiers |
| 10 | err_type_mismatch | semantic error | bad assignments, operands and conditions |
| 11 | err_scope_duplicate | semantic error | duplicates, block scope, self-reference in initialiser |
| 12 | err_syntax | syntax error | four syntax errors with recovery |
| 13 | err_lexical | lexical error | invalid characters, malformed/overflowing numbers |
| 14 | int_primes | integration | primes below 50 (nested loops, `%`, bool flags) |
| 15 | int_fib_gcd | integration | Fibonacci, Euclid's GCD, Collatz, leap year |
| 16 | int_scopes | integration | shadowing, per-iteration variables, `t1` name clash |
| 17 | runtime_div_zero | runtime error | division by zero detected at run time |

The expected outputs of the integration tests were computed independently
(with a short Python reference), not copied from the compiler.

## 8. Project layout

```
src/            compiler and interpreter sources (one directory per phase)
tests/          *.src programs with expected *.tac / *.out / *.cerr / *.rerr
tests/unit/     unit tests of each module
scripts/        compile.sh, run.sh, minilang.sh, run_tests.sh, fuzz.sh, ci.yml
docs/           language-spec.md, design-diagram.svg/.png, report/ (final report, demo transcript)
tests/fuzz/     random program generator used by scripts/fuzz.sh
.github/        CI workflow (gcc and clang, build + all tests)
Makefile
```

## 9. Limitations

No functions, arrays, strings, floating point or input statements; no
`for`/`break`/`continue`; no optimisation of the generated TAC (each operator
gets its own temporary). Runtime errors are reported against the TAC line,
not the source line. Partially built AST nodes are not freed when the parser
aborts on a syntax error (the process exits immediately afterwards).

## 10. Extending the compiler (example: a `for` loop)

1. **Lexer**: add `TOK_FOR` to `TokenKind` and `{"for", TOK_FOR}` to `KEYWORDS`.
2. **Parser/AST**: add `AST_FOR` (init, cond, step, body) and a `parse_for()` case.
3. **Semantics**: open a scope for the init declaration; require a `bool` condition.
4. **Codegen**: emit `init; Lbegin: <cond, false → Lend>; body; step; goto Lbegin; Lend:`.
5. **Tests**: add `tests/NN_for.src` + `.out`, run `scripts/run_tests.sh --update`, review the `.tac`.

No change is needed in the TAC format or in the interpreter.
