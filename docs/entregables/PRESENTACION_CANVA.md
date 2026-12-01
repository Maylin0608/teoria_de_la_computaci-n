# Presentación para Canva: Compilador Mini-Lang

**Duración sugerida:** 8–10 minutos · **15 láminas** · Texto listo para copiar y pegar.

Cada lámina tiene:
- **Título** y **Texto en la lámina** (corto, para pegar tal cual),
- **Visual sugerido** (qué elemento o imagen poner en Canva),
- **Notas del orador** (lo que dices en voz alta; en Canva van en "Notas", abajo de la lámina).

> **Estilo sugerido en Canva:** busca la plantilla "Tech presentation" o "Minimalist dark".
> Usa una tipografía de código (ej. *Courier Prime* o *Roboto Mono*) para todo lo que sea
> código, y una paleta de 5 colores, **uno por etapa** del compilador, que repites en todas
> las láminas:
> Léxico = azul · Sintáctico = verde · Semántico = amarillo · Código TAC = naranja · Ejecución = morado.
>
> **Imágenes que ya tienes:** `minilang-compiler/docs/design-diagram.png` (diagrama del
> pipeline). Súbela a Canva en **Uploads**.
>
> **Para capturas de pantalla de la terminal:** corre los comandos de la guía
> (`GUIA_PRUEBAS.md`) en VS Code y toma captura (Windows: `Win+Shift+S`; Mac: `Cmd+Shift+4`).

> **Ojo:** según el enunciado, las entregas van en inglés. Este texto está en español para
> que lo entiendas y lo practiques; si la presentación debe ir en inglés, pídelo y te paso la
> misma presentación traducida.

---

## Lámina 1 — Portada

**Título:** Mini-Lang: un compilador completo, de código fuente a ejecución

**Texto en la lámina:**
> Proyecto integrador · Teoría de la Computación
> [Nombres del equipo] · [Profesor] · [Fecha]

**Visual sugerido:** fondo oscuro; a un lado, un fragmento de código Mini-Lang
(`while (x <= 3) { sum = sum + x; }`) con una flecha que se convierte en `6`.

**Notas del orador:**
"Hola, somos [equipo]. Nuestro proyecto fue construir un compilador completo, escrito en C,
para un lenguaje pequeño que llamamos Mini-Lang. En los próximos minutos les vamos a contar
qué hicimos, qué conceptos del curso hay detrás de cada parte y les vamos a mostrar cómo
funciona en vivo."

---

## Lámina 2 — ¿Qué es un compilador?

**Título:** ¿Qué es un compilador?

**Texto en la lámina:**
> Un programa que **lee otro programa** y lo **traduce** a una forma que la máquina puede ejecutar.
> - Entrada: código que escribe una persona (`programa.src`)
> - Salida: instrucciones simples que ejecuta una máquina (`programa.tac`)
> - Y en el camino: **detecta errores** antes de ejecutar

**Visual sugerido:** tres cajas en fila: "Código humano" → "Compilador (engranes)" → "Instrucciones de máquina".
Usa el elemento "flecha" de Canva.

**Notas del orador:**
"Un compilador es un traductor. Las personas escribimos código que se entiende, como `sum = sum + x`,
pero una máquina solo entiende operaciones muy simples. El compilador hace esa traducción
y, muy importante, revisa que el programa tenga sentido antes de ejecutarlo. Eso que hace
paso a paso es justo lo que vimos en el curso."

---

## Lámina 3 — El lenguaje Mini-Lang

**Título:** Mini-Lang en un ejemplo

**Texto en la lámina (como bloque de código):**
```c
int x;  int sum;  bool ok;
x = 1;  sum = 0;
while (x <= 3) {
  sum = sum + x;
  x = x + 1;
}
ok = sum == 6;
if (ok) { print(sum); } else { print(0); }   // imprime 6
```
> Tipos `int` y `bool` · `+ - * / %` · `< <= > >= == !=` · `&& || !` · `if/else` · `while` · `print` · bloques con su propio alcance

**Visual sugerido:** el código grande al centro con fondo tipo editor (rectángulo oscuro con
esquinas redondeadas); debajo, las características como "etiquetas" (chips de colores).

**Notas del orador:**
"Este es nuestro lenguaje. Se parece a C pero es pequeño: tiene enteros y booleanos,
operaciones aritméticas, comparaciones, operadores lógicos, if, while y print. Este programa
suma 1 más 2 más 3 y, como la suma da 6, imprime 6. Vamos a seguir a este mismo programa por
todas las etapas del compilador."

---

## Lámina 4 — El pipeline: 5 etapas

**Título:** Cómo funciona: 5 etapas en cadena

**Texto en la lámina:**
> `programa.src` → **1. Léxico** → tokens → **2. Sintáctico** → árbol (AST) → **3. Semántico** → árbol con tipos → **4. Generación de código** → `programa.tac` → **5. Ejecución** → salida

> Si una etapa encuentra errores, el proceso **se detiene ahí** y los reporta con línea y columna.

**Visual sugerido:** la imagen `docs/design-diagram.png`, o recrearlo con 5 cajas de los
5 colores de la paleta. Debajo de cada caja, el archivo que produce:
`tokens.json`, `ast.json`, `semantic.json`, `program.tac`, `output.txt`.

**Notas del orador:**
"El compilador funciona como una línea de producción con cinco estaciones. Cada una recibe
el resultado de la anterior. Primero se separa el texto en palabras, luego se revisa que la
estructura sea correcta, después que tenga sentido, luego se traduce a código intermedio y
finalmente se ejecuta. Cada etapa deja un archivo, así podemos ver exactamente qué pasó en
cada paso. Y si una etapa encuentra errores, no se continúa."

---

## Lámina 5 — Etapa 1: Análisis léxico = autómatas finitos

**Título:** 1. Análisis léxico: expresiones regulares y autómatas

**Texto en la lámina:**
> Lee **carácter por carácter** y agrupa en **tokens**.
> `x = 1;` → `IDENTIFIER(x)` `ASSIGN(=)` `NUMBER(1)` `SEMICOLON(;)`
> - Identificador: `[a-zA-Z_][a-zA-Z0-9_]*`
> - Número: `[0-9]+`
> - Cada token guarda **línea y columna**
> - Ignora espacios y comentarios `//` `/* */`
> Teoría: **lenguajes regulares → AFD** (autómata finito determinista)

**Visual sugerido:** un diagrama de autómata: círculo **q0** (inicio) → con "letra o _" va a
**q1** (doble círculo = aceptación, "IDENTIFIER") que tiene un lazo "letra, dígito, _";
desde q0 con "dígito" va a **q2** (doble círculo, "NUMBER") con lazo "dígito".
En Canva: círculos + flechas curvas + texto. Al lado, un recorte de `tokens.json`.

**Notas del orador:**
"La primera etapa es el analizador léxico, o scanner. Aquí aparece el primer tema del
curso: los lenguajes regulares. Cada tipo de token se describe con una expresión regular, por
ejemplo un identificador es una letra seguida de letras o dígitos. Y toda expresión regular
se puede reconocer con un autómata finito determinista. Nuestro lexer, en `src/lexer/lexer.c`,
está escrito a mano como un AFD: cada rama del código corresponde a un estado del autómata.
Lo que no reconoce ningún estado es un error léxico, por ejemplo un `@`, un `&` solo o `12abc`."

---

## Lámina 6 — Etapa 2: Análisis sintáctico = gramáticas libres de contexto

**Título:** 2. Análisis sintáctico: gramáticas libres de contexto

**Texto en la lámina:**
```
while_stmt = "while" "(" expression ")" block ;
additive   = term   { ("+" | "-") term } ;
term       = unary  { ("*" | "/" | "%") unary } ;
```
> - Parser **descendente recursivo LL(1)**: una función en C por cada regla
> - La gramática define **precedencia** (`*` antes que `+`) y **asociatividad** (`20 - 5 - 3 = 12`)
> - Construye el **AST** (árbol de sintaxis abstracta)
> - **Recuperación de errores**: reporta todos los errores, no solo el primero

**Visual sugerido:** a la izquierda las reglas de la gramática; a la derecha un árbol pequeño
para `sum = sum + x` (nodo "Assignment sum" → hijo "BinaryOp +" → hijos "sum" y "x").
Usa el elemento "árbol/organigrama" de Canva o líneas y cajas.

**Notas del orador:**
"Los tokens por sí solos no bastan: hay que comprobar que estén en un orden válido. Eso ya
no lo puede hacer un autómata finito, porque hay estructuras anidadas, como paréntesis y
bloques dentro de bloques. Por eso usamos una gramática libre de contexto, el siguiente nivel
en la jerarquía de Chomsky. Nuestra gramática es LL(1), es decir, con ver un solo token sabemos
qué regla aplicar, y la implementamos con un parser descendente recursivo: cada regla es una
función que se llama a sí misma o a otras. La forma de la gramática decide la precedencia y la
asociatividad. El resultado es un árbol de sintaxis abstracta."

---

## Lámina 7 — Etapa 3: Análisis semántico

**Título:** 3. Análisis semántico: ¿tiene sentido?

**Texto en la lámina:**
> Recorre el árbol con una **tabla de símbolos** (nombre → tipo, por bloque) y verifica:
> 1. Variables **declaradas antes de usarse**
> 2. **Sin declaraciones duplicadas** en el mismo bloque
> 3. **Tipos compatibles** en asignaciones (`int x = true;` ❌)
> 4. Operadores con el tipo correcto (`+` solo con `int`, `&&` solo con `bool`)
> 5. Condiciones de `if` / `while` deben ser **bool**
>
> `SEMANTIC ANALYSIS: PASSED · Undeclared: 0 · Duplicates: 0 · Type errors: 0 · Invalid conditions: 0`

**Visual sugerido:** una tabla de Canva con 3 columnas (Nombre · Tipo · Alcance):
`x | int | 1`, `sum | int | 1`, `ok | bool | 1`. Al lado, el "resumen semántico" como captura
de pantalla de la terminal.

**Notas del orador:**
"Un programa puede ser gramaticalmente correcto y aun así no tener sentido; por ejemplo,
`n = true` cuando `n` es un entero. Eso es lo que revisa el análisis semántico. Usamos una
tabla de símbolos que funciona como una pila de alcances: cada bloque con llaves abre un
alcance nuevo. Revisamos cinco reglas y además le ponemos a cada nodo del árbol su tipo.
Estas reglas son sensibles al contexto, por eso no se pueden expresar con la gramática y
necesitan esta etapa aparte."

---

## Lámina 8 — Etapa 4: Generación de código (TAC)

**Título:** 4. Generación de código de tres direcciones (TAC)

**Texto en la lámina:**
| Mini-Lang | TAC generado |
|---|---|
| `while (x <= 3) {` | `L1:` <br> `ifFalse x <= 3 goto L2` |
| `  sum = sum + x;` | `t1 := sum + x` <br> `sum := t1` |
| `  x = x + 1;` | `t2 := x + 1` <br> `x := t2` |
| `}` | `goto L1` <br> `L2:` |

> - Cada instrucción hace **una sola operación** (máximo 3 "direcciones")
> - **Temporales** `t1, t2…` para resultados intermedios
> - `if` / `while` → **etiquetas** y **saltos**
> - `&&` y `||` con **corto circuito**

**Visual sugerido:** dos columnas tipo editor de código, con líneas de colores que conectan cada
línea de Mini-Lang con sus instrucciones TAC.

**Notas del orador:**
"Con el árbol ya validado, lo traducimos a código de tres direcciones, un lenguaje intermedio
donde cada instrucción hace una sola cosa. Es una traducción dirigida por la sintaxis: cada tipo
de nodo del árbol sabe qué instrucciones producir. Aquí se ve cómo el while se convierte en una
etiqueta, una comparación con salto y un salto de regreso. También implementamos corto
circuito: en `d != 0 && n / d > 1`, si `d` es cero, la división nunca se ejecuta."

---

## Lámina 9 — Etapa 5: Ejecución en una máquina abstracta

**Título:** 5. Ejecución: nuestra máquina virtual

**Texto en la lámina:**
> `mlrun` lee el `.tac` y lo ejecuta como un CPU muy simple:
> **buscar → decodificar → ejecutar**, con un **contador de programa**
> ```
> [   6]  ifFalse x <= 3 goto L2
> [   7]  t1 := sum + x
> [   8]  sum := t1
> ...
> 6
> --- final variable values ---
> x = 4   sum = 6   ok = true
> ```
> Detecta errores en ejecución: **división entre cero**

**Visual sugerido:** un ciclo de 3 flechas (Buscar → Decodificar → Ejecutar) al centro, con la
traza de la terminal (`bin/mlrun out.tac --trace --vars`) como captura.

**Notas del orador:**
"La última etapa es la ejecución. Escribimos un intérprete, `mlrun`, que es una máquina
abstracta: tiene memoria para las variables y un contador de programa que dice qué instrucción
sigue. Primero resuelve dónde está cada etiqueta y luego repite: tomar instrucción, ver qué es,
ejecutarla. Con la opción `--trace` vemos cada paso; aquí se ve el ciclo repetirse tres veces
y al final imprime 6. Es la misma idea que un autómata o una máquina de Turing: estados,
transiciones y un programa que las controla."

---

## Lámina 10 — Lo que el curso explica de cada etapa

**Título:** Teoría de la computación detrás de cada etapa

**Texto en la lámina (tabla):**
| Etapa | Concepto del curso | Modelo |
|---|---|---|
| Léxico | Lenguajes regulares, expresiones regulares | Autómata finito determinista |
| Sintáctico | Gramáticas libres de contexto, LL(1) | Autómata de pila (implícito en la recursión) |
| Semántico | Reglas de tipos, dependientes del contexto | Tabla de símbolos con alcances |
| Código TAC | Traducción dirigida por la sintaxis | Recorrido del árbol |
| Ejecución | Máquinas abstractas | Máquina de registros / fetch-decode-execute |

**Visual sugerido:** una pirámide o escalera de la **jerarquía de Chomsky** (Regular ⊂ Libre de
contexto ⊂ Sensible al contexto ⊂ Recursivamente enumerable), con cada nivel coloreado con el
color de la etapa que le corresponde.

**Notas del orador:**
"Esta lámina resume la idea central del proyecto. Cada etapa del compilador corresponde a un
nivel de la teoría. El léxico usa lenguajes regulares y autómatas finitos. El sintáctico,
gramáticas libres de contexto, que se reconocen con autómatas de pila; en nuestro parser la
pila es la propia pila de llamadas recursivas. Las reglas semánticas necesitan contexto, como
recordar qué variables existen. Y la ejecución es una máquina abstracta. Ver todo junto es lo
que justifica el proyecto: la teoría del curso sirve para construir una herramienta real."

---

## Lámina 11 — Errores: el compilador como guardián

**Título:** Detectamos errores en cada etapa

**Texto en la lámina:**
> **Léxico:** `3:9: lexical error: malformed number '12abc'`
> **Sintáctico:** `2:6: syntax error: expected ';' after declaration`
> **Semántico:** `4:1: semantic error: cannot assign a value of type bool to int 'n'`
> **Ejecución:** `runtime error: division by zero (operator '/')`
>
> Siempre con **archivo : línea : columna** y una sugerencia

**Visual sugerido:** 4 tarjetas con los 4 colores de etapa (azul, verde, amarillo, morado), cada
una con su mensaje en fuente de código y un ícono de "alerta".

**Notas del orador:**
"Un buen compilador no solo traduce, también protege. Detectamos errores en cuatro niveles
y siempre decimos exactamente dónde están. Además, el parser se recupera y reporta todos los
errores de sintaxis de una vez, no solo el primero, y el semántico evita errores en cascada:
si una variable no existe, no reporta diez errores derivados de lo mismo."

---

## Lámina 12 — Cómo lo probamos

**Título:** Pruebas: 37 de 37 pasan

**Texto en la lámina:**
> **20 pruebas unitarias** (71 verificaciones): cada etapa por separado
> **17 pruebas de punta a punta**: compilar + ejecutar + comparar con lo esperado
> - 4 básicas · 4 de control de flujo · 3 de errores semánticos
> - 3 de integración (primos, Fibonacci/MCD, alcances)
> - Extra: error léxico, sintáctico y división entre cero
> **Fuzzing**: cientos de entradas aleatorias; el compilador nunca se cae
>
> `unit tests: 20/20 passed` · `end-to-end tests: 17/17 passed`

**Visual sugerido:** captura de pantalla de `make test` con la lista de `PASS` en verde; o tres
"tarjetas de número grande": **20/20**, **17/17**, **0 caídas**.

**Notas del orador:**
"Para demostrar que funciona, escribimos pruebas automáticas. Las unitarias revisan cada etapa
aislada. Las de punta a punta toman un programa, lo compilan, lo ejecutan y comparan el
resultado, línea por línea, con lo esperado: el código TAC, lo que imprime y hasta los
mensajes de error exactos. Y con fuzzing le metimos cientos de programas aleatorios para
asegurar que nunca truena. Todo se corre con un solo comando: `make test`."

---

## Lámina 13 — Demo en vivo

**Título:** Demo

**Texto en la lámina:**
```sh
make test                                          # 1. evidencia
scripts/minilang.sh tests/06_while_sum.src salida   # 2. programa válido → 6
ls salida                                          #    un archivo por etapa
bin/mlrun salida/program.tac --trace --vars        # 3. la máquina ejecutando
scripts/minilang.sh tests/14_int_primes.src demo    # 4. primos < 50
bin/mlc tests/10_err_type_mismatch.src -o /dev/null # 5. errores de tipo
```

**Visual sugerido:** lámina sencilla, fondo oscuro, los comandos en fuente de código y un ícono
de "play". Durante la demo cambias a VS Code.

**Notas del orador (guion de la demo, ~3 minutos):**
1. *(Abrir VS Code ya conectado al contenedor, terminal abierta, parado en `minilang-compiler`,
   y con `make` ya corrido antes de presentar.)*
2. "Primero, la evidencia de que todo funciona:" → `make test` → señalar **20/20** y **17/17**.
3. "Ahora seguimos el programa de la suma por las 5 etapas:" →
   `scripts/minilang.sh tests/06_while_sum.src salida` → señalar `SEMANTIC ANALYSIS: PASSED`
   y el `6`.
4. `ls salida` → "un archivo por etapa". Abrir `salida/tokens.json` en VS Code ("los tokens del
   léxico") y `salida/program.tac` ("el código de tres direcciones; aquí están L1, el ifFalse y el goto").
5. `bin/mlrun salida/program.tac --trace --vars` → "la máquina ejecutando instrucción por
   instrucción; el ciclo se repite tres veces y al final sum vale 6".
6. "Un programa más grande:" → `scripts/minilang.sh tests/14_int_primes.src demo` → "los 15
   primos menores que 50".
7. "Y si el programa está mal:" → `bin/mlc tests/10_err_type_mismatch.src -o /dev/null` →
   leer un error en voz alta con su línea y columna.

**Plan B:** si algo falla en vivo, abre `docs/report/demo-transcript.txt` (es una demo real ya
grabada) o muestra capturas de pantalla que tomaste antes.

---

## Lámina 14 — Qué aprendimos / retos

**Título:** Retos y aprendizajes

**Texto en la lámina:**
> - **Integrar** etapas: cada una depende de un "contrato" con la siguiente (tokens → AST → AST con tipos → TAC)
> - **Precedencia y asociatividad** salen de la forma de la gramática
> - **Errores útiles** cuestan más que el caso feliz: recuperación y sin cascadas
> - **Corto circuito** cambia el significado: no es solo optimización
> - **Probar automáticamente** cada cambio nos dio confianza

**Visual sugerido:** 5 íconos simples (piezas de rompecabezas, árbol, señal de alerta, rayo,
check) en una cuadrícula.

**Notas del orador:**
"Lo más difícil no fue cada etapa por separado sino integrarlas. Definimos contratos claros:
por ejemplo, el generador de código solo se llama si el semántico no encontró errores, así
nunca tiene que revisar tipos. Aprendimos que la gramática misma resuelve la precedencia, que
reportar errores bien es más trabajo que compilar programas correctos, y que tener pruebas
automáticas nos permitió cambiar cosas sin miedo. [Aquí cada integrante puede agregar una
experiencia propia.]"

---

## Lámina 15 — Cierre

**Título:** Gracias · ¿Preguntas?

**Texto en la lámina:**
> Mini-Lang: de `programa.src` a ejecución en 5 etapas
> Léxico (autómatas) · Sintáctico (gramáticas) · Semántico (tipos) · TAC · Máquina virtual
> ~2,400 líneas de C11 · 37 pruebas automáticas · 0 dependencias externas
> Repositorio: [URL del repositorio]

**Visual sugerido:** repetir el diagrama del pipeline pequeño, con los 5 colores; un código QR
del repositorio (Canva tiene la app "QR Code" en **Apps**).

**Notas del orador:**
"En resumen: construimos un compilador completo que recorre toda la teoría del curso, desde
autómatas hasta máquinas abstractas, y lo validamos con 37 pruebas automáticas. Gracias,
¿preguntas?"

---

## Preguntas que les pueden hacer (y cómo responder)

| Pregunta | Respuesta corta |
|---|---|
| ¿Por qué no usaron Flex/Bison? | Para ver la teoría directamente: el lexer es un AFD escrito a mano y el parser es descendente recursivo LL(1). No hay dependencias externas. |
| ¿Por qué el léxico no puede revisar los paréntesis? | Porque emparejar paréntesis anidados no es un lenguaje regular (lema de bombeo); se necesita una gramática libre de contexto / autómata de pila. |
| ¿Qué significa LL(1)? | Se lee de izquierda a derecha (L), se construye la derivación más a la izquierda (L) y basta **1** token de anticipación para decidir la regla. |
| ¿Dónde está la pila del autómata de pila? | En la pila de llamadas de C: cada regla es una función que llama a otras recursivamente. |
| ¿Por qué el análisis semántico es aparte? | Reglas como "declarar antes de usar" dependen del contexto; una gramática libre de contexto no las puede expresar. |
| ¿Qué es el TAC y por qué usarlo? | Código intermedio donde cada instrucción tiene a lo más 3 operandos; es fácil de generar desde el árbol y fácil de ejecutar o de traducir a ensamblador. |
| ¿Qué pasa con un ciclo infinito? | `mlrun` se detiene solo tras 100 millones de instrucciones (configurable con `--max-steps`). |
| ¿Cómo saben que funciona? | 20 pruebas unitarias + 17 de punta a punta que comparan la salida exacta, más fuzzing. Todo con `make test`. |
