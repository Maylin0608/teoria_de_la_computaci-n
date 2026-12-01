# Guía en español: qué es el proyecto, para qué sirve y cómo probarlo

> Esta guía es solo para ti y tu equipo. Lo que se entrega (README, especificación,
> reporte, diapositivas) está en inglés, como pide el proyecto.

## 1. ¿Qué es esto?

Es un **compilador completo** para un lenguaje pequeño que se llama **Mini-Lang**.
Un compilador es un programa que lee otro programa (escrito en un lenguaje) y lo
traduce a otra forma que se puede ejecutar. Aquí:

- Tú escribes un programa en Mini-Lang, en un archivo `.src` (se parece a C:
  `int x; x = 1; while (x <= 3) { ... } print(x);`).
- Nuestro compilador **`mlc`** lo traduce a **Three-Address Code (TAC)**, un código
  intermedio donde cada línea hace una sola operación (`t1 := sum + x`).
- Nuestro intérprete **`mlrun`** (la "máquina virtual") ejecuta ese TAC y muestra el resultado.

## 2. ¿Para qué lo hacemos? (lo que dicen las diapositivas)

Es el **proyecto integrador** de Teoría de la Computación. La idea es ver que todo lo
del curso sirve para algo real:

| Tema del curso | Dónde aparece en el compilador |
|---|---|
| Expresiones regulares y autómatas (lenguajes regulares) | **Analizador léxico**: reconoce identificadores `[a-zA-Z_][a-zA-Z0-9_]*`, números `[0-9]+`, operadores |
| Gramáticas libres de contexto | **Analizador sintáctico (parser)**: comprueba que el programa siga la gramática y construye el árbol (AST) |
| Reglas semánticas / tipos | **Analizador semántico**: variables declaradas antes de usarse, sin duplicados, tipos correctos, condiciones booleanas |
| Traducción dirigida por la sintaxis | **Generación de código**: convierte cada nodo del AST en instrucciones TAC |
| Máquinas abstractas | **Intérprete de TAC**: ejecuta las instrucciones una por una |

Según el enunciado, el parser y el analizador semántico ya los tenían del tercer
parcial; lo nuevo es **integrarlos** con el resto (léxico, generación de código,
ejecución) y **demostrar con pruebas** que todo funciona. Como no tenía su código del
parcial, implementé **todas** las etapas en C siguiendo la misma especificación.
Si quieren usar su código del parcial, hay que decirlo en el reporte (dejé marcas `[TEAM: ...]`).

## 3. ¿Cómo funciona, etapa por etapa?

Usemos el ejemplo de las diapositivas (`tests/06_while_sum.src`):

```c
int x; int sum; bool ok;
x = 1; sum = 0;
while (x <= 3) { sum = sum + x; x = x + 1; }
ok = sum == 6;
if (ok) { print(sum); } else { print(0); }
```

### Etapa 1 — Análisis léxico (`src/lexer/lexer.c`)
Lee carácter por carácter y agrupa en **tokens**. Para `x = 1;` produce
`(IDENTIFIER,"x") (ASSIGN,"=") (NUMBER,"1") (SEMICOLON,";")`, cada uno con su
**línea y columna**. Ignora espacios y comentarios (`//` y `/* */`).
Si encuentra algo inválido (`@`, un `&` solo, `12abc`) da un **error léxico**.
Salida: `tokens.json`.

### Etapa 2 — Análisis sintáctico (`src/parser/parser.c`)
Recibe los tokens y verifica que sigan la **gramática** (por ejemplo
`assignment → IDENTIFIER = expression ;`). Es un parser **descendente recursivo LL(1)**:
una función en C por cada regla de la gramática. La forma de la gramática da la
**precedencia** (`*` antes que `+`, `&&` antes que `||`) y la **asociatividad**
(`20 - 5 - 3 = 12`). Construye el **AST** (árbol de sintaxis abstracta). Si falta un
`;` o un `)`, da un **error de sintaxis** con línea y columna y se **recupera** para
seguir buscando más errores. Salida: `ast.json` (o `--tree` para verlo como árbol).

### Etapa 3 — Análisis semántico (`src/semantics/semantic.c`)
Recorre el AST con una **tabla de símbolos** (nombre → tipo) y verifica:
1. que cada variable esté **declarada antes de usarse**;
2. que no se **declare dos veces** en el mismo bloque;
3. que los **tipos coincidan** (no puedes guardar `true` en un `int`);
4. que los operadores reciban el tipo correcto (`+` solo con `int`, `&&` solo con `bool`);
5. que las condiciones de `if` y `while` sean **bool**.

Le pone a cada expresión su tipo. Salida: `semantic.json` con el resumen
"SEMANTIC ANALYSIS: PASSED / Undeclared variables: 0 / ..." de las diapositivas.

### Etapa 4 — Generación de código (`src/ir/codegen.c`)
Convierte el AST validado en **TAC**:

```
    decl int x                 L1:
    decl int sum                   ifFalse x <= 3 goto L2     <- condición del while
    decl bool ok                   t1 := sum + x              <- temporal t1
    x := 1                         sum := t1
    sum := 0                       t2 := x + 1
                                   x := t2
                                   goto L1                    <- regresa al inicio del ciclo
                               L2: ...
```
- Cada operación usa un **temporal** nuevo (`t1`, `t2`, ...).
- `if` y `while` se traducen con **etiquetas** (`L1:`) y **saltos** (`goto`, `ifFalse ... goto`).
- `&&` y `||` son de **corto circuito**: en `d != 0 && n / d > 1`, si `d` es 0 ya no se
  hace la división (la prueba 08 lo demuestra).

Salida: `program.tac`.

### Etapa 5 — Ejecución (`src/runtime/vm.c`)
El intérprete lee el `.tac`, resuelve las etiquetas y ejecuta instrucción por
instrucción con un contador de programa (como un CPU muy simple). Para el ejemplo
imprime `6`. Si hay división entre cero, da un **error en tiempo de ejecución**.
Salida: `output.txt`.

## 4. Cómo compilarlo y probarlo (paso a paso)

Necesitas Linux, macOS o Windows con **WSL** (Ubuntu), con `gcc` y `make`
(en Ubuntu: `sudo apt install build-essential`).

```sh
cd minilang-compiler
make                      # compila: crea bin/mlc (compilador) y bin/mlrun (intérprete)
make test                 # corre TODAS las pruebas: debe decir 20/20 y 17/17

# compilar y ejecutar un programa
bin/mlc tests/06_while_sum.src -o out.tac     # (o scripts/compile.sh ...)
cat out.tac                                   # ver el TAC generado
bin/mlrun out.tac                             # (o scripts/run.sh out.tac)  -> imprime 6

# ver TODAS las etapas (como la tabla de las diapositivas)
scripts/minilang.sh tests/06_while_sum.src salida/
ls salida/    # tokens.json  ast.json  semantic.json  program.tac  output.txt

# ver el árbol y el resumen semántico
bin/mlc tests/06_while_sum.src --tree --summary -o /dev/null

# ver la ejecución instrucción por instrucción y los valores finales
bin/mlrun out.tac --trace --vars

# ver errores
bin/mlc tests/09_err_undeclared.src     # variables no declaradas
bin/mlc tests/10_err_type_mismatch.src  # errores de tipo
bin/mlc tests/12_err_syntax.src         # errores de sintaxis
bin/mlc tests/13_err_lexical.src        # errores léxicos
```

Para escribir tu propio programa: crea `mio.src`, luego `scripts/minilang.sh mio.src out/`.

### ¿Cómo funcionan las pruebas?
En `tests/` cada programa `NN_nombre.src` tiene sus resultados esperados:
`.tac` (código esperado), `.out` (lo que debe imprimir), `.cerr` (errores esperados del
compilador) o `.rerr` (error esperado en ejecución). `scripts/run_tests.sh` compila y
ejecuta todo, y compara con `diff`. Si algo cambia, muestra la diferencia.

| Pruebas | Qué piden | Qué tenemos |
|---|---|---|
| Básicas (declaraciones, asignaciones, aritmética) | 4 | 01–04 |
| Control de flujo (if/else, while) | 4 | 05–08 |
| Errores semánticos | 2 | 09–11 (3) |
| Integración (programas largos) | 2 | 14–16 (3) |
| Extra | — | 12 sintaxis, 13 léxico, 17 división entre cero |

Además hay 20 pruebas unitarias (`tests/unit/`) y `scripts/fuzz.sh` (entradas aleatorias
para comprobar que nunca truena).

## 5. Para la presentación (8–10 min)
1. Explicar el lenguaje y el diagrama del pipeline (`docs/design-diagram.png`).
2. Demo con un programa válido: `scripts/minilang.sh tests/14_int_primes.src demo/` y mostrar cada archivo.
3. Demo con error semántico: `bin/mlc tests/10_err_type_mismatch.src`.
4. Mostrar `make test` como evidencia. Si falla la compu, está todo en `docs/report/demo-transcript.txt`.

## 6. Qué falta que llenen ustedes
- Nombres del equipo, curso, profesor, fecha y URL del repositorio (marcados `[...]` en el reporte y README).
- Subir el repositorio a GitHub y empujar el tag: `git push origin main --tags`.
- Cada integrante debe tener **su propia versión** del reporte: edita el `.docx`, pon tu nombre en "Author of this copy" y exporta a PDF.
- Las partes `[TEAM: ...]` del reporte (qué reutilizaron del parcial, roles, ramas/PRs, bugs que ustedes encontraron).
