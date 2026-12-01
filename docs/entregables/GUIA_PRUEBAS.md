# Guía paso a paso: compilar y probar el compilador Mini-Lang en Docker con VS Code

Esta guía está pensada para alguien que **nunca** ha hecho esto. Sigue los pasos en orden y
compara lo que ves en tu pantalla con la "salida esperada" de cada paso.

> Todos los comandos de esta guía se ejecutaron de verdad en un contenedor Linux
> (Ubuntu 24.04, gcc 13, GNU Make 4.3) el 30 de noviembre de 2026. Las salidas que ves
> aquí son copias reales.

---

## Índice

0. [Qué vas a hacer (resumen en 30 segundos)](#0-qué-vas-a-hacer-resumen-en-30-segundos)
1. [Lo que necesitas antes de empezar](#1-lo-que-necesitas-antes-de-empezar)
2. [Preparar la carpeta del proyecto](#2-preparar-la-carpeta-del-proyecto)
3. [Abrir la carpeta dentro del contenedor con VS Code](#3-abrir-la-carpeta-dentro-del-contenedor-con-vs-code)
4. [Abrir la terminal dentro del contenedor](#4-abrir-la-terminal-dentro-del-contenedor)
5. [Instalar las herramientas (gcc y make)](#5-instalar-las-herramientas-gcc-y-make)
6. [Arreglar permisos y fines de línea (muy importante si usas Windows)](#6-arreglar-permisos-y-fines-de-línea-muy-importante-si-usas-windows)
7. [Compilar el compilador](#7-compilar-el-compilador)
8. [Correr todas las pruebas](#8-correr-todas-las-pruebas)
9. [Probar un programa a mano, etapa por etapa](#9-probar-un-programa-a-mano-etapa-por-etapa)
10. [Ver los errores que detecta el compilador](#10-ver-los-errores-que-detecta-el-compilador)
11. [Escribir y correr tu propio programa](#11-escribir-y-correr-tu-propio-programa)
12. [Prueba extra: fuzzing](#12-prueba-extra-fuzzing)
13. [Errores comunes y cómo resolverlos](#13-errores-comunes-y-cómo-resolverlos)
14. [Hoja de referencia rápida (para la demo)](#14-hoja-de-referencia-rápida-para-la-demo)

---

## 0. Qué vas a hacer (resumen en 30 segundos)

```
Tu computadora  ──►  Docker (un "mini Linux")  ──►  VS Code conectado a ese Linux
                                                     │
                                                     ├─ make        → construye el compilador (bin/mlc y bin/mlrun)
                                                     ├─ make test   → corre 20 pruebas unitarias + 17 de punta a punta
                                                     └─ scripts/minilang.sh programa.src → compila y ejecuta un programa
```

- **`mlc`** es nuestro compilador: lee un programa Mini-Lang (`.src`) y lo traduce a
  código de tres direcciones (`.tac`).
- **`mlrun`** es nuestro intérprete: ejecuta ese `.tac` e imprime el resultado.

---

## 1. Lo que necesitas antes de empezar

| Qué | Para qué | Cómo saber si ya lo tienes |
|---|---|---|
| **Docker Desktop** (Windows/Mac) o Docker Engine (Linux) | Crea el contenedor Linux | Abre una terminal y escribe `docker --version`. Debe mostrar algo como `Docker version 2x.x.x`. Docker Desktop debe estar **abierto** (ícono de la ballena sin errores). |
| **Visual Studio Code** | El editor | Lo abres y ya. |
| Extensión **Dev Containers** de VS Code (de Microsoft, id `ms-vscode-remote.remote-containers`) | Permite a VS Code "meterse" al contenedor | En VS Code: barra izquierda → ícono de cuadritos (Extensiones) → busca "Dev Containers" → **Install**. |
| La carpeta del proyecto **`minilang-compiler`** | El código | Viene en `minilang-compiler.zip` en la carpeta del proyecto. |

> **Nota:** "Visual Studio" (el morado, para Windows) y "Visual Studio **Code**" (el azul) son
> programas distintos. Esta guía usa **VS Code**. Si tú ya tienes VS Code conectado a un
> contenedor Linux, vas bien: salta directo al [paso 3, opción B](#opción-b-ya-tengo-un-contenedor-corriendo-attach).

---

## 2. Preparar la carpeta del proyecto

1. Descarga `minilang-compiler.zip`.
2. Descomprímelo en una ruta **sin espacios ni acentos**, por ejemplo:
   - Windows: `C:\proyectos\minilang-compiler`
   - Mac/Linux: `~/proyectos/minilang-compiler`
3. Abre la carpeta y verifica que adentro ves esto (si ves otra carpeta `minilang-compiler`
   dentro, entra a esa):

```
minilang-compiler/
├── Makefile          ← receta para compilar
├── README.md
├── docs/             ← especificación del lenguaje, diagrama, reporte
├── scripts/          ← compile.sh, run.sh, minilang.sh, run_tests.sh, fuzz.sh
├── src/              ← el código del compilador en C
│   ├── lexer/        ← análisis léxico
│   ├── parser/       ← análisis sintáctico + AST
│   ├── semantics/    ← análisis semántico
│   ├── ir/           ← generación de código TAC
│   ├── runtime/      ← intérprete de TAC (mlrun)
│   └── common/       ← utilidades
└── tests/            ← 17 programas de prueba + resultados esperados + pruebas unitarias
```

---

## 3. Abrir la carpeta dentro del contenedor con VS Code

Elige **una** de las dos opciones.

### Opción A (recomendada): que VS Code cree el contenedor por ti

1. Abre VS Code → **File → Open Folder…** → elige la carpeta `minilang-compiler` → **Open**.
2. Presiona **F1** (o `Ctrl+Shift+P`; en Mac `Cmd+Shift+P`) para abrir la paleta de comandos.
3. Escribe **`Dev Containers: Reopen in Container`** y presiona Enter.
4. Si pregunta *"Add Dev Container Configuration Files"* / *"Select a container configuration template"*:
   - Elige **"C++"** (de Microsoft; trae `gcc` y `make` ya instalados).
     Si no aparece, elige **"Ubuntu"** (también trae `gcc` y `make`; lo comprobé).
   - Si pregunta por versión, deja la que propone (la de arriba). Si pregunta por "features"
     adicionales, no marques nada y presiona **OK**.
   - Si pregunta dónde guardar la configuración, elige **"Workspace"** (la carpeta del proyecto).
5. Espera. La primera vez descarga la imagen (puede tardar de 1 a 5 minutos). Abajo a la
   derecha sale "Starting Dev Container (show log)".
6. **Cómo sabes que funcionó:** en la esquina **inferior izquierda** de VS Code aparece un
   recuadro de color que dice algo como **`Dev Container: C++`**.

> **Alternativa sin asistente:** crea a mano el archivo `.devcontainer/devcontainer.json`
> dentro de `minilang-compiler` con este contenido y luego haz el paso 3:
>
> ```json
> {
>   "name": "MiniLang",
>   "image": "mcr.microsoft.com/devcontainers/cpp:ubuntu",
>   "postCreateCommand": "chmod +x scripts/*.sh"
> }
> ```

En esta opción tu carpeta de Windows/Mac aparece dentro del contenedor en
**`/workspaces/minilang-compiler`**. Lo que edites en un lado se ve en el otro.

### Opción B: ya tengo un contenedor corriendo (Attach)

Si ya tienes un contenedor Linux funcionando (por ejemplo, uno que creaste con `docker run`):

1. En VS Code presiona **F1** → **`Dev Containers: Attach to Running Container…`** → elige tu contenedor.
2. Se abre una ventana nueva conectada al contenedor (abajo a la izquierda dice
   `Container …`).
3. Ahora hay que **meter el proyecto** al contenedor. Dos maneras:
   - **Arrastrar:** en la ventana conectada, **File → Open Folder** → `/root` (o tu carpeta de
     usuario) → OK. Luego arrastra la carpeta `minilang-compiler` desde tu explorador de
     archivos al panel izquierdo de VS Code.
   - **Con `docker cp`** (desde una terminal de tu computadora, **no** del contenedor):
     ```sh
     docker ps                                   # mira el NOMBRE de tu contenedor (última columna)
     docker cp ./minilang-compiler NOMBRE:/root/minilang-compiler
     ```
4. **File → Open Folder** → `/root/minilang-compiler` → OK.

> Si prefieres crear el contenedor tú con la carpeta ya montada (desde la terminal de tu
> computadora, estando en la carpeta que **contiene** `minilang-compiler`):
>
> ```sh
> docker run -it --name minilang -v "$PWD/minilang-compiler:/workspaces/minilang-compiler" -w /workspaces/minilang-compiler ubuntu:24.04 bash
> ```
> En PowerShell de Windows cambia `$PWD` por `${PWD}`. Después haz "Attach" como arriba.

---

## 4. Abrir la terminal dentro del contenedor

1. En VS Code: menú **Terminal → New Terminal** (o `` Ctrl+` ``, la tecla de la tilde invertida).
2. Se abre un panel abajo. Debe verse algo así:
   ```
   vscode ➜ /workspaces/minilang-compiler $
   ```
   o (si eres root)
   ```
   root@a1b2c3d4:/workspaces/minilang-compiler#
   ```
3. Comprueba que estás en Linux y en la carpeta correcta:
   ```sh
   uname -a
   pwd
   ls
   ```
   **Salida esperada:** `uname` dice `Linux …`; `pwd` termina en `minilang-compiler`; `ls`
   muestra `Makefile  README.md  docs  scripts  src  tests`.

   Si `ls` no muestra el `Makefile`, no estás en la carpeta correcta: usa
   `cd /workspaces/minilang-compiler` (opción A) o `cd /root/minilang-compiler` (opción B).

> **Todos** los comandos que siguen se escriben en **esta** terminal (la del contenedor),
> y siempre parados en la carpeta `minilang-compiler`.

---

## 5. Instalar las herramientas (gcc y make)

El proyecto solo necesita: **un compilador de C (`gcc`)**, **`make`** y **`bash`**.
Para la prueba opcional de *fuzzing* también **`python3`**. No necesita ninguna librería extra.

1. Revisa si ya los tienes:
   ```sh
   gcc --version
   make --version
   ```
   - Si ambos responden con una versión (ej. `gcc (Ubuntu 13.3.0…) 13.3.0` y `GNU Make 4.3`),
     **salta al paso 6**. (Con las imágenes "C++" y "Ubuntu" de Dev Containers ya vienen.)
   - Si sale `command not found`, instálalos:

2. Instalar (Ubuntu/Debian):
   ```sh
   sudo apt-get update
   sudo apt-get install -y build-essential python3
   ```
   - Si responde `sudo: command not found`, eres **root**: escribe los mismos comandos **sin** `sudo`:
     ```sh
     apt-get update
     apt-get install -y build-essential python3
     ```
   - `build-essential` instala `gcc`, `make` y lo demás para compilar C.
   - Tarda 1–3 minutos. Al final no debe decir `E:` (error).

3. Verifica otra vez `gcc --version` y `make --version`.

> ¿Tu contenedor no es Ubuntu/Debian? En Alpine: `apk add build-base bash python3`.
> En Fedora: `dnf install -y gcc make python3`.

---

## 6. Arreglar permisos y fines de línea (muy importante si usas Windows)

Cuando descomprimes el `.zip` en Windows pasan dos cosas que **sí** rompen las pruebas
(lo comprobé):

1. Los scripts pierden el permiso de ejecución → `Permission denied`.
2. Si el proyecto pasó por Git en Windows, los archivos pueden quedar con fines de línea de
   Windows (`\r\n`) → `env: 'bash\r': No such file or directory` y **las 17 pruebas fallan**.

Corre esto **una vez** (no hace daño si no hacía falta):

```sh
chmod +x scripts/*.sh
find . -path ./.git -prune -o -type f \( -name "*.sh" -o -name "*.src" -o -name "*.out" -o -name "*.tac" -o -name "*.cerr" -o -name "*.rerr" -o -name "Makefile" \) -exec sed -i 's/\r$//' {} +
```

Comprueba que ya no quedan archivos con fines de línea de Windows:

```sh
grep -rlI $'\r' --exclude-dir=.git . | wc -l
```

**Salida esperada:** `0`.

> Para que no vuelva a pasar: en VS Code, abajo a la derecha, cada archivo dice `LF` o
> `CRLF`. Debe decir **LF**. Y si usas Git en Windows: `git config --global core.autocrlf input`.

---

## 7. Compilar el compilador

```sh
make
```

**Qué hace:** compila cada archivo `.c` de `src/` a un `.o` (dentro de `build/`) y los une en
dos programas: `bin/mlc` (compilador) y `bin/mlrun` (intérprete). Usa `-Wall -Wextra -Werror`,
o sea, **cualquier advertencia se trata como error**: si compila, el código está limpio.

**Salida esperada** (las últimas líneas):

```
cc -D_POSIX_C_SOURCE=200809L -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -MMD -MP -c src/runtime/vm.c -o build/src/runtime/vm.o
cc -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror build/src/runtime/mlrun.o build/src/common/util.o build/src/ir/tac.o build/src/runtime/vm.o -o bin/mlrun
```

Verifica:

```sh
ls bin
```

**Salida esperada:**

```
mlc
mlrun
```

> Si quieres empezar de cero en cualquier momento: `make clean` (borra `bin/`, `build/` y
> `tests/out/`) y luego `make` otra vez.

---

## 8. Correr todas las pruebas

```sh
make test
```

**Qué hace:**

1. **Pruebas unitarias** (`tests/unit/unit_tests.c`): prueban cada etapa por separado
   (léxico, parser, semántico, generación de código, máquina virtual).
2. **Pruebas de punta a punta** (`scripts/run_tests.sh`): para cada `tests/NN_nombre.src`
   compila, ejecuta y compara con `diff` contra los resultados esperados:
   - `.tac` → el código intermedio que se debe generar,
   - `.out` → lo que el programa debe imprimir,
   - `.cerr` → los errores exactos (con línea y columna) que debe reportar el compilador,
   - `.rerr` → el error exacto en tiempo de ejecución.

**Salida esperada** (resumida; la de verdad es más larga):

```
./bin/unit_tests
[PASS] lexer: token kinds
[PASS] lexer: positions and comments
[PASS] lexer: keywords vs identifiers
[PASS] lexer: error reporting
[PASS] parser: precedence
[PASS] parser: left associativity
[PASS] parser: logical precedence
[PASS] parser: panic-mode recovery
[PASS] semantics: valid program
[PASS] semantics: error counters
[PASS] semantics: no error cascade
[PASS] semantics: shadowing / storage names
[PASS] codegen: assignment example
[PASS] codegen: if/else shape
[PASS] codegen: while shape
[PASS] codegen: short-circuit order
[PASS] vm: example from statement
[PASS] vm: arithmetic and bools
[PASS] vm: runtime errors
[PASS] vm: load errors

unit tests: 20/20 passed (71 checks, 0 failed)
./scripts/run_tests.sh
PASS  01_declarations              (run)
PASS  02_arithmetic                (run)
PASS  03_associativity             (run)
PASS  04_booleans                  (run)
PASS  05_if_else                   (run)
PASS  06_while_sum                 (run)
PASS  07_nested_loops              (run)
PASS  08_short_circuit             (run)
PASS  09_err_undeclared            (compile-error)
PASS  10_err_type_mismatch         (compile-error)
PASS  11_err_scope_duplicate       (compile-error)
PASS  12_err_syntax                (compile-error)
PASS  13_err_lexical               (compile-error)
PASS  14_int_primes                (run)
PASS  15_int_fib_gcd               (run)
PASS  16_int_scopes                (run)
PASS  17_runtime_div_zero          (runtime-error)

end-to-end tests: 17/17 passed
```

**Lo importante:** `20/20 passed` y `17/17 passed`.

Qué cubre cada prueba:

| Prueba | Qué demuestra | Tipo |
|---|---|---|
| 01 – 04 | Declaraciones, aritmética, asociatividad (`20 - 5 - 3 = 12`), booleanos | Básicas |
| 05 – 08 | `if/else`, `while`, ciclos anidados, corto circuito de `&&` y `||` | Control de flujo |
| 09 – 11 | Variables no declaradas, tipos incorrectos, duplicados y alcance (scope) | Errores semánticos |
| 12 | Errores de sintaxis (falta `;`, falta `)`) y recuperación | Error sintáctico |
| 13 | Caracteres inválidos (`@`, `&` solo), números mal formados (`12abc`) | Error léxico |
| 14 – 16 | Programas completos: primos < 50, Fibonacci y MCD, bloques anidados | Integración |
| 17 | División entre cero mientras corre | Error en ejecución |

Comandos útiles del arnés de pruebas:

```sh
make unit                          # solo las 20 unitarias
make e2e                           # solo las 17 de punta a punta
scripts/run_tests.sh while         # solo las pruebas cuyo nombre contiene "while"
```

Si una prueba falla, el script imprime `FAIL` y el `diff` (las líneas con `-` son lo
esperado y las de `+` lo que salió). Los resultados reales quedan en `tests/out/`.

---

## 9. Probar un programa a mano, etapa por etapa

Usaremos `tests/06_while_sum.src`, que suma 1 + 2 + 3:

```sh
cat tests/06_while_sum.src
```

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

if (ok) {
   print(sum);
} else {
   print(0);
}
```

### 9.1 Compilar a TAC y ejecutar (2 comandos)

```sh
bin/mlc tests/06_while_sum.src -o out.tac
cat out.tac
```

**Salida esperada** (`out.tac`, el código de tres direcciones):

```
    decl int x
    decl int sum
    decl bool ok
    x := 1
    sum := 0
L1:
    ifFalse x <= 3 goto L2
    t1 := sum + x
    sum := t1
    t2 := x + 1
    x := t2
    goto L1
L2:
    t3 := sum == 6
    ok := t3
    ifFalse ok goto L3
    print sum
    goto L4
L3:
    print 0
L4:
    halt
```

Fíjate: el `while` se convirtió en una **etiqueta** `L1`, un **salto condicional**
`ifFalse … goto L2` y un **salto de regreso** `goto L1`. Cada operación usa un temporal (`t1`, `t2`, `t3`).

```sh
bin/mlrun out.tac
```

**Salida esperada:**

```
6
```

(También existen atajos equivalentes: `scripts/compile.sh tests/06_while_sum.src -o out.tac`
y `scripts/run.sh out.tac`.)

### 9.2 Todas las etapas de una sola vez

```sh
scripts/minilang.sh tests/06_while_sum.src salida
```

**Salida esperada:**

```
SEMANTIC ANALYSIS: PASSED

Undeclared variables: 0
Duplicate declarations: 0
Type errors: 0
Invalid conditions: 0
--- running salida/program.tac ---
6
--- artifacts written to salida/ ---
```

```sh
ls salida
```

```
ast.json  output.txt  program.tac  semantic.json  tokens.json
```

| Archivo | Etapa | Qué contiene |
|---|---|---|
| `tokens.json` | 1. Léxico | cada token con tipo, texto, línea y columna |
| `ast.json` | 2. Sintáctico | el árbol de sintaxis abstracta |
| `semantic.json` | 3. Semántico | tabla de símbolos y contadores de errores |
| `program.tac` | 4. Generación de código | el código de tres direcciones |
| `output.txt` | 5. Ejecución | lo que imprimió el programa |

Puedes abrirlos con doble clic en el panel izquierdo de VS Code. Ejemplo del inicio de
`tokens.json`:

```json
[
  {"type": "INT", "lexeme": "int", "line": 1, "col": 1},
  {"type": "IDENTIFIER", "lexeme": "x", "line": 1, "col": 5},
  {"type": "SEMICOLON", "lexeme": ";", "line": 1, "col": 6},
  ...
```

Y `semantic.json`:

```json
{
  "status": "PASSED",
  "errors": {"undeclaredVariables": 0, "duplicateDeclarations": 0, "typeErrors": 0, "invalidConditions": 0},
  "symbolTable": [
    {"name": "x", "storage": "x", "type": "int", "scopeDepth": 1, "line": 1, "col": 5},
    {"name": "sum", "storage": "sum", "type": "int", "scopeDepth": 1, "line": 2, "col": 5},
    {"name": "ok", "storage": "ok", "type": "bool", "scopeDepth": 1, "line": 3, "col": 6}
  ]
}
```

### 9.3 Ver el árbol sintáctico (AST) bonito

```sh
bin/mlc tests/06_while_sum.src --tree --summary -o /dev/null
```

**Salida esperada** (inicio):

```
`-- Program
    |-- Declaration int x
    |-- Declaration int sum
    |-- Declaration bool ok
    |-- Assignment x
    |   `-- value: IntegerLiteral 1 : int
    |-- Assignment sum
    |   `-- value: IntegerLiteral 0 : int
    |-- While
    |   |-- cond: BinaryOp '<=' : bool
    |   |   |-- Variable x : int
    |   |   `-- IntegerLiteral 3 : int
    |   `-- body: Block
    ...
```

El `: int` / `: bool` al lado de cada nodo es el **tipo** que le puso el análisis semántico.

### 9.4 Ver la ejecución instrucción por instrucción

```sh
bin/mlrun out.tac --trace --vars
```

**Salida esperada** (resumida):

```
[   0]     decl int x
[   1]     decl int sum
[   2]     decl bool ok
[   3]     x := 1
[   4]     sum := 0
[   6]     ifFalse x <= 3 goto L2
[   7]     t1 := sum + x
...                                  (el ciclo se repite 3 veces)
[   6]     ifFalse x <= 3 goto L2    (la 4ª vez x = 4, así que salta a L2)
[  13]     t3 := sum == 6
[  14]     ok := t3
[  15]     ifFalse ok goto L3
[  16]     print sum
[  17]     goto L4
[  21]     halt
6
--- final variable values ---
x = 4
sum = 6
ok = true
t1 = 6
t2 = 4
t3 = 1
```

El número entre corchetes es el **contador de programa** (qué instrucción se ejecuta).

### 9.5 Detenerse en una etapa concreta

```sh
bin/mlc tests/06_while_sum.src --stage lex   --tokens tokens.json   # solo léxico
bin/mlc tests/06_while_sum.src --stage parse --ast ast.json         # hasta el parser
bin/mlc tests/06_while_sum.src --stage sem   --sem sem.json         # hasta el semántico
```

### 9.6 Un programa más grande (ideal para la demo)

```sh
scripts/minilang.sh tests/14_int_primes.src demo
```

Imprime los primos menores que 50 y al final cuántos son:

```
2
3
5
7
11
13
17
19
23
29
31
37
41
43
47
15
```

---

## 10. Ver los errores que detecta el compilador

Un compilador también debe **rechazar** programas incorrectos, con mensajes claros
(archivo:línea:columna). Prueba cada uno:

### Error léxico (caracteres que no existen en el lenguaje)

```sh
bin/mlc tests/13_err_lexical.src -o /dev/null
```

```
tests/13_err_lexical.src:2:11: lexical error: unexpected character '&' (did you mean '&&' or '||'?)
tests/13_err_lexical.src:3:9: lexical error: malformed number '12abc' (identifiers cannot start with a digit)
tests/13_err_lexical.src:4:9: lexical error: integer literal '99999999999' is too large (max 2147483647)
tests/13_err_lexical.src:5:9: lexical error: unexpected character '@'
tests/13_err_lexical.src: compilation failed: 4 lexical error(s)
```

### Error sintáctico (no sigue la gramática)

```sh
bin/mlc tests/12_err_syntax.src -o /dev/null
```

```
tests/12_err_syntax.src:2:6: syntax error: expected ';' after declaration, found identifier 'x'
tests/12_err_syntax.src:4:11: syntax error: expected ')' after the condition, found '{'
tests/12_err_syntax.src:5:8: syntax error: expected ')' after print argument, found ';'
tests/12_err_syntax.src:6:9: syntax error: expected an expression (number, true, false, identifier or '('), found ';'
tests/12_err_syntax.src: compilation failed: 4 syntax error(s)
```

Encuentra **los 4** errores y no se detiene en el primero: eso es la **recuperación de errores**
(modo pánico).

### Errores semánticos (la gramática está bien, pero no tiene sentido)

```sh
bin/mlc tests/09_err_undeclared.src -o /dev/null
```

```
tests/09_err_undeclared.src:4:1: semantic error: undeclared variable 'y' (declare it first, e.g. 'int y;')
tests/09_err_undeclared.src:5:7: semantic error: undeclared variable 'z' (declare it first, e.g. 'int z;')
tests/09_err_undeclared.src: compilation failed: 2 semantic error(s)
```

```sh
bin/mlc tests/10_err_type_mismatch.src -o /dev/null
```

```
tests/10_err_type_mismatch.src:4:1: semantic error: cannot assign a value of type bool to int 'n'
tests/10_err_type_mismatch.src:5:1: semantic error: cannot assign a value of type int to bool 'b'
tests/10_err_type_mismatch.src:6:5: semantic error: operator '+' expects int operands, but this operand is bool
tests/10_err_type_mismatch.src:7:5: semantic error: condition of 'if' must be bool, but it is int (hint: compare it, e.g. 'x != 0')
tests/10_err_type_mismatch.src: compilation failed: 4 semantic error(s)
```

```sh
bin/mlc tests/11_err_scope_duplicate.src -o /dev/null
```

```
tests/11_err_scope_duplicate.src:3:6: semantic error: duplicate declaration of 'x' (first declared at line 2, column 5)
tests/11_err_scope_duplicate.src:9:7: semantic error: undeclared variable 'inner' (declare it first, e.g. 'int inner;')
tests/11_err_scope_duplicate.src:10:9: semantic error: undeclared variable 'k' (declare it first, e.g. 'int k;')
tests/11_err_scope_duplicate.src: compilation failed: 3 semantic error(s)
```

### Error en tiempo de ejecución (compila bien, pero falla al correr)

```sh
bin/mlc tests/17_runtime_div_zero.src -o dz.tac
bin/mlrun dz.tac
```

```
20
30
60
dz.tac:7: runtime error: division by zero (operator '/')
  in instruction:    t1 := total / n
```

(El mensaje de error puede aparecer antes o después de los números: son dos salidas distintas,
la normal y la de errores.)

### Códigos de salida (para saber si algo salió bien)

Después de cualquier comando escribe `echo $?`:

| Programa | 0 | 1 | 2 | 3 |
|---|---|---|---|---|
| `mlc` | compiló bien | errores en el programa | error de uso / archivo no encontrado | — |
| `mlrun` | ejecutó bien | — | el `.tac` está mal formado | error en ejecución (ej. división entre 0) |

---

## 11. Escribir y correr tu propio programa

1. En el panel izquierdo de VS Code: clic derecho → **New Folder** → `mis_programas`.
2. Dentro: clic derecho → **New File** → `hola.src`. Pega esto y guarda (`Ctrl+S`):

```c
// Mi primer programa en Mini-Lang
int a = 7;
int b = 5;
int mayor;
if (a > b) { mayor = a; } else { mayor = b; }
print(mayor);
print(a * b);
bool par = a % 2 == 0;
print(par);
```

3. En la terminal:

```sh
scripts/minilang.sh mis_programas/hola.src mis_programas/salida_hola
```

**Salida esperada:**

```
SEMANTIC ANALYSIS: PASSED

Undeclared variables: 0
Duplicate declarations: 0
Type errors: 0
Invalid conditions: 0
--- running mis_programas/salida_hola/program.tac ---
7
35
false
--- artifacts written to mis_programas/salida_hola/ ---
```

4. Ahora **rómpelo a propósito** para ver los errores. Por ejemplo cambia `print(mayor);` por
   `print(menor);` y vuelve a correr: debe decir `undeclared variable 'menor'`.

**Lo que el lenguaje permite** (para que no te frustres):

- Tipos: `int` y `bool`. Declarar: `int x;`, `int a, b = 2;`, `bool ok = true;`
- Operadores: `+ - * / %`, `< <= > >= == !=`, `&& || !`, y `-` unario
- `if (...) { ... } else { ... }`, `else if`, `while (...) { ... }`, bloques `{ ... }`
- `print(expresión);`
- Comentarios `// ...` y `/* ... */`
- Las llaves `{ }` son **obligatorias** en `if` y `while`.
- **No** hay: `for`, funciones, `printf`, cadenas de texto (`"hola"`), `++`, `+=`, arreglos.
  La especificación completa está en `docs/language-spec.md`.

---

## 12. Prueba extra: fuzzing

Mete cientos de entradas aleatorias al compilador para comprobar que **nunca se cae**
(necesita `python3`):

```sh
scripts/fuzz.sh 50
```

**Salida esperada:**

```
random streams: 50/50 handled without crashing
generated programs: 50/50 compiled and ran
```

(Sin número usa 300 por defecto; tarda un poco más.)

---

## 13. Errores comunes y cómo resolverlos

| Lo que ves | Por qué pasa | Cómo arreglarlo |
|---|---|---|
| `make: command not found` o `gcc: command not found` | El contenedor no tiene las herramientas | Paso 5: `sudo apt-get update && sudo apt-get install -y build-essential` (sin `sudo` si eres root) |
| `sudo: command not found` | Eres root dentro del contenedor | Quita `sudo` de los comandos |
| `make: ./scripts/run_tests.sh: Permission denied` y `Error 127` | El `.zip` perdió los permisos de ejecución | `chmod +x scripts/*.sh` |
| `bash: scripts/minilang.sh: Permission denied` | Igual que arriba | `chmod +x scripts/*.sh` (o ejecútalo como `sh scripts/minilang.sh …`) |
| `env: 'bash\r': No such file or directory` o `env: 'sh\r'…` | Fines de línea de Windows (CRLF) | El comando `find … sed -i 's/\r$//'` del paso 6 |
| `make test` dice `0/17 passed` y los diffs parecen iguales | Los archivos esperados de `tests/` tienen CRLF | El mismo comando del paso 6 |
| `make: *** No targets specified and no makefile found` | No estás en la carpeta del proyecto | `cd /workspaces/minilang-compiler` (o donde la tengas) y `ls` para ver el `Makefile` |
| `bin/mlc: No such file or directory` | No has compilado o hiciste `make clean` | `make` |
| `Cannot connect to the Docker daemon` / VS Code no puede abrir el contenedor | Docker Desktop no está abierto | Abre Docker Desktop y espera a que la ballena esté en verde |
| VS Code no muestra "Reopen in Container" | Falta la extensión | Instala **Dev Containers** (paso 1) |
| Errores de compilación de C nuevos después de editar `src/` | `-Werror` convierte las advertencias en errores | Lee la primera línea del error (archivo:línea) y corrígela; o deshaz tu cambio |
| `make` dice `Nothing to be done for 'all'` | Ya está compilado y nada cambió | Es normal. Para forzar: `make clean && make` |
| `mlc: cannot read 'x.src': No such file or directory` | Ruta mal escrita | Revisa con `ls` dónde está el archivo |
| El programa propio da `syntax error` en un `if` | Falta llaves o paréntesis | En Mini-Lang las llaves son obligatorias: `if (x > 0) { print(x); }` |
| Se queda "pensando" con un ciclo infinito | Tu `while` nunca termina | `Ctrl+C`. `mlrun` también se detiene solo tras 100 millones de instrucciones (`--max-steps N` para cambiarlo) |
| Las carpetas `salida/`, `demo/` ensucian el proyecto | Son resultados de las pruebas | Bórralas cuando quieras: `rm -rf salida demo out.tac dz.tac` |

---

## 14. Hoja de referencia rápida (para la demo)

```sh
# 0) Una sola vez
chmod +x scripts/*.sh
make clean && make

# 1) Evidencia: todas las pruebas pasan
make test                                         # 20/20 y 17/17

# 2) Programa válido, todas las etapas
scripts/minilang.sh tests/06_while_sum.src salida # imprime 6
ls salida                                         # tokens.json ast.json semantic.json program.tac output.txt
cat salida/program.tac                            # el TAC
bin/mlc tests/06_while_sum.src --tree -o /dev/null   # el árbol
bin/mlrun salida/program.tac --trace --vars       # la máquina ejecutando

# 3) Programa más grande
scripts/minilang.sh tests/14_int_primes.src demo  # primos < 50, y 15

# 4) Errores: léxico, sintáctico, semántico, ejecución
bin/mlc tests/13_err_lexical.src -o /dev/null
bin/mlc tests/12_err_syntax.src -o /dev/null
bin/mlc tests/10_err_type_mismatch.src -o /dev/null
bin/mlc tests/17_runtime_div_zero.src -o dz.tac && bin/mlrun dz.tac
```

> **Plan B para la presentación:** si algo falla en vivo, la transcripción completa de una
> demo real está en `docs/report/demo-transcript.txt`. Puedes mostrar ese archivo.
