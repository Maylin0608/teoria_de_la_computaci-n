# Mini-Lang Language Specification (v1.0)

Mini-Lang is a small, statically typed, imperative language with two types
(`int`, `bool`), block scoping, `if`/`else`, `while` and `print`. It is the
source language of the `mlc` compiler, which translates it to Three-Address
Code (TAC) executed by the `mlrun` interpreter.

## 1. Lexical structure

A program is a sequence of ASCII characters. The scanner applies the
*longest-match* rule, and keywords take priority over identifiers.

| Token class     | Regular definition / spelling                         | Token kind(s)                          |
|-----------------|-------------------------------------------------------|----------------------------------------|
| Keywords        | `int bool if else while print true false`             | `INT BOOL IF ELSE WHILE PRINT TRUE FALSE` |
| Identifier      | `[a-zA-Z_][a-zA-Z0-9_]*`                              | `IDENTIFIER`                           |
| Integer literal | `[0-9]+` (value must be ≤ 2147483647)                  | `NUMBER`                               |
| Arithmetic      | `+  -  *  /  %`                                       | `PLUS MINUS STAR SLASH PERCENT`        |
| Relational      | `<  <=  >  >=  ==  !=`                                | `LESS LESS_EQUAL GREATER GREATER_EQUAL EQUAL NOT_EQUAL` |
| Logical         | `&&  \|\|  !`                                         | `AND OR NOT`                           |
| Assignment      | `=`                                                   | `ASSIGN`                               |
| Delimiters      | `;  ,  (  )  {  }`                                    | `SEMICOLON COMMA LPAREN RPAREN LBRACE RBRACE` |
| Whitespace      | space, tab, CR, LF (ignored)                          | —                                      |
| Comments        | `// …` to end of line; `/* … */` (not nested)         | —                                      |

Lexical errors (reported as `file:line:col: lexical error: …`): an unexpected
character (e.g. `@`, or a single `&`/`|`), a malformed number such as `12abc`,
an integer literal that does not fit in 32 bits, and an unterminated
`/* … */` comment. `%` and `,` are small extensions of the minimum token set
required by the project statement.

## 2. Grammar (EBNF)

`{ X }` means zero or more repetitions, `[ X ]` means optional.

```ebnf
program     = { statement } EOF ;
statement   = declaration | assignment | if_stmt | while_stmt
            | print_stmt  | block ;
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

The grammar is LL(1): every alternative is selected by the next token alone.
The bodies of `if` and `while` must be blocks, which removes the
dangling-`else` ambiguity; `else if` chains are allowed.

### Precedence and associativity (lowest to highest)

| Level | Operators              | Associativity |
|-------|------------------------|---------------|
| 1     | `\|\|`                 | left          |
| 2     | `&&`                   | left          |
| 3     | `==  !=`               | left          |
| 4     | `<  <=  >  >=`         | left          |
| 5     | `+  -`                 | left          |
| 6     | `*  /  %`              | left          |
| 7     | unary `!  -`           | right (prefix)|

Example: `20 - 5 - 3` is `(20 - 5) - 3 = 12`, and `p || q && r` is `p || (q && r)`.

## 3. Static semantics (typing rules)

Types: `int` (32-bit signed integer) and `bool`.
Γ is the symbol table (a stack of scopes); `Γ ⊢ e : T` reads "under Γ, e has type T".

| Construct | Rule |
|-----------|------|
| Literals  | `NUMBER : int`, `true : bool`, `false : bool` |
| Variable  | `x : T` if the innermost visible declaration of `x` has type `T`; otherwise **error: undeclared variable** (R1) |
| Arithmetic `e1 op e2`, op ∈ {+, -, *, /, %} | `e1 : int`, `e2 : int` ⟹ `int` |
| Negation `-e` | `e : int` ⟹ `int` |
| Relational `e1 op e2`, op ∈ {<, <=, >, >=} | `e1 : int`, `e2 : int` ⟹ `bool` |
| Equality `e1 op e2`, op ∈ {==, !=} | `e1 : T`, `e2 : T` (same T, int or bool) ⟹ `bool` |
| Logical `e1 op e2`, op ∈ {&&, \|\|} | `e1 : bool`, `e2 : bool` ⟹ `bool` |
| Not `!e` | `e : bool` ⟹ `bool` |
| Declaration `T x [= e];` | `x` must not already be declared in the *same* scope (R2); if present, `e : T` (R3). The initialiser is checked *before* `x` is visible, so `int k = k + 1;` is an error. |
| Assignment `x = e;` | `x` declared (R1) with type `T` and `e : T` (R3) |
| `if (e) …`, `while (e) …` | `e : bool` (R5) |
| `print(e);` | `e : int` or `e : bool` |

Operator/operand mismatches are rule R4. Scoping is static: each `{ … }`
block opens a new scope; an inner declaration may *shadow* an outer one (even
with a different type), and a name is not visible after its block closes.
Expressions that already contain an error get an internal `error` type that
is accepted everywhere, so one mistake produces exactly one message.

## 4. Dynamic semantics

* **Execution order.** Statements run top to bottom; there are no functions.
* **Declarations** are executable: each time a declaration runs, the
  variable is (re)initialised to its initialiser, or to `0` / `false`. A
  variable declared inside a loop body is therefore fresh on every iteration.
* **Integers** are 32-bit two's complement; `+ - *` wrap around on overflow.
  `/` truncates toward zero, `%` takes the sign of the dividend
  (`7 / -2 = -3`, `-7 % 3 = -1`). Division or modulo by zero is a
  **runtime error** that stops the program (exit status 3).
* **Short-circuit evaluation.** In `a && b`, `b` is evaluated only if `a` is
  true; in `a || b`, only if `a` is false. This holds both in conditions and
  when the result is stored in a variable.
* **print** writes an `int` in decimal, or a `bool` as `true` / `false`,
  followed by a newline.

## 5. Target: Three-Address Code

| Instruction | Meaning |
|-------------|---------|
| `decl int x` / `decl bool x` | declare `x` and set it to `0` / `false` |
| `x := a` | copy |
| `x := a op b` | `op` ∈ `+ - * / % < <= > >= == !=` (relational results are 0/1) |
| `x := op a` | `op` ∈ `-` (negate), `!` (not) |
| `goto L` | unconditional jump |
| `if a goto L` / `ifFalse a goto L` | jump if `a` is true / false |
| `if a rel b goto L` / `ifFalse a rel b goto L` | jump if `a rel b` holds / does not hold |
| `L:` | label (may prefix an instruction on the same line) |
| `print a` / `printb a` | print an int / a bool |
| `halt` | stop |

Operands are variables, temporaries `t1, t2, …`, integer constants or
`true`/`false`. A user variable that would collide with a temporary name, or
a shadowing declaration, is renamed with a dot suffix (`t1.1`, `x.1`); dots
cannot appear in source identifiers, so the renaming never clashes. Lines
starting with `#` are comments.

## 6. Diagnostics

Every error has the form `file:line:col: <phase> error: <message>`, where
`<phase>` is `lexical`, `syntax` or `semantic`, followed by a summary line
`file: compilation failed: N <phase> error(s)`. Each phase reports all of its
errors (the parser recovers in panic mode); the pipeline stops after the
first phase that reports any. Runtime errors are reported by `mlrun` as
`program.tac:line: runtime error: <message>` together with the failing
instruction.

## 7. Out of scope (non-goals)

Functions/procedures, arrays, strings, floating point, input statements,
`for`/`break`/`continue`, implicit conversions between `int` and `bool`, and
optimisation of the generated code.
