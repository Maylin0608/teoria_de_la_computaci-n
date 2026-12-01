# Guion de exposición: Compilador Mini-Lang (equipo de 4)

**Duración:** 12 a 14 minutos (unos 3 de demo en vivo) · **Sigue el orden de las 16 diapositivas** de `Presentacion_MiniLang.pptx`.

**Cómo leer este guion**

- Las líneas que empiezan con **Expositor 1 / 2 / 3 / 4** son lo que se dice en voz alta.
- Lo que va en *[corchetes y cursiva]* son acciones: cambiar de diapositiva, señalar algo, escribir un comando.
- En cada diapositiva, abajo a la izquierda, hay una etiqueta de color que dice a quién le toca hablar.
- No hace falta memorizarlo palabra por palabra. Lo importante es la idea de cada turno.

## Reparto

Cada quien presenta la parte del compilador que construyó. Escriban su nombre en la tabla (y en la diapositiva 2).

| Expositor | Parte del compilador | Diapositivas | Tiempo aprox. |
|---|---|---|---|
| Expositor 1 · [Nombre] | **main.c** (une las etapas) y la máquina virtual | 1, 2, 3, 4, 10 · teclea en la demo | 3 min |
| Expositor 2 · [Nombre] | **Analizador léxico** | 5, 6, 11 | 2.5 min |
| Expositor 3 · [Nombre] | **Analizador sintáctico** | 7, 13 | 2 min |
| Expositor 4 · [Nombre] | **Analizador semántico** (y la generación de TAC, que trabaja sobre su árbol con tipos) | 8, 9, 16 | 2.5 min |
| Todo el equipo | Errores, demo y aprendizajes: cada quien habla de su parte | 12, 14, 15 | 3 a 4 min |

**Orden de los turnos:** E1 abre y explica cómo main.c conecta todo → E2 presenta el lenguaje y el léxico → E3 el sintáctico → E4 el semántico y el TAC → E1 regresa con la ejecución → E2 resume la teoría → todos los errores → E3 las pruebas → demo → aprendizajes → E4 cierra.

---

## Antes de empezar (preparación, 5 minutos antes)

*[Expositor 1, en su Mac: abrir la Terminal (o VS Code) y dejarla lista así:]*

```sh
cd ~/soloclaude/minilang-compiler
make                      # crea bin/mlc (compilador) y bin/mlrun (intérprete)
chmod +x scripts/*.sh     # solo por si "make test" dice "Permission denied"
make test                 # comprobar que dice 20/20 y 17/17

# los 3 archivos con errores para la demo
printf 'int x;\nx = 10 @ 2;\n' > lexico.src
printf 'int x;\nx = 5\nprint(x);\n' > sintaxis.src
printf 'int edad;\nbool mayor;\nedad = 20;\nmayor = edad + 1;\nprint(total);\n' > error.src
clear
```

*[Subir el tamaño de letra de la terminal con Cmd + "+" para que se lea desde lejos. Acordar quién cambia las diapositivas: lo más cómodo es que Expositor 1 se quede en la computadora durante la demo y otra persona use el control.]*

---

## Diapositiva 1. Portada

**Expositor 1:** Buenos días a todos. Somos Lucas, Maylin, Maximiliano y Sarahi, y les vamos a presentar nuestro proyecto integrador de Teoría de la Computación: Mini-Lang, un compilador completo escrito en C.

**Expositor 1:** La idea es sencilla: escribimos un programa en un lenguaje pequeño, y nuestro compilador lo lee, lo revisa, lo traduce y lo ejecuta. En los próximos minutos cada uno de nosotros les va a contar la parte que construyó, qué tema del curso hay detrás, y al final lo van a ver funcionando en vivo.

*[Pasar a la diapositiva 2.]*

---

## Diapositiva 2. Nuestro equipo: 4 partes, 4 expositores

**Expositor 1:** Nos repartimos el compilador en cuatro partes. Yo me encargué del main, que es el programa que une todo: lee el archivo, llama a cada etapa en orden, y al final genera el código y lo ejecuta.

*[Señalar cada tarjeta mientras se nombra a cada compañero.]*

**Expositor 1:** [Expositor 2] hizo el analizador léxico, que separa el texto en palabras. [Expositor 3] hizo el analizador sintáctico, que revisa la estructura y arma un árbol. Y [Expositor 4] hizo el analizador semántico, que revisa que el programa tenga sentido. Cada uno les va a explicar su parte.

*[Pasar a la diapositiva 3.]*

---

## Diapositiva 3. ¿Qué es un compilador?

**Expositor 1:** Empecemos por lo básico. ¿Qué es un compilador? Es un traductor. Las personas escribimos código que entendemos, como "suma igual a suma más x". Pero una máquina solo sabe hacer operaciones muy simples, una a la vez.

**Expositor 1:** El compilador toma nuestro código, un archivo punto src, y lo convierte en instrucciones simples, que guardamos en un archivo punto tac. Y en el camino hace algo igual de importante: revisa que el programa tenga sentido antes de ejecutarlo. Si hay un error, nos avisa exactamente en qué línea está.

*[Pasar a la diapositiva 4.]*

---

## Diapositiva 4. Cómo funciona: 5 etapas en cadena (el papel de main.c)

**Expositor 1:** Un compilador funciona como una línea de producción con cinco estaciones, y el main es el que coordina esa línea. Nuestro programa `mlc` empieza en `src/main.c`.

*[Señalar cada caja del diagrama mientras se menciona.]*

**Expositor 1:** El main lee el archivo y se lo pasa al léxico, que lo convierte en tokens. Los tokens se los pasa al sintáctico, que arma el árbol. El árbol se lo pasa al semántico, que lo revisa y le pone tipos. Con ese árbol revisado se genera el código de tres direcciones. Y al final nuestra máquina virtual lo ejecuta.

**Expositor 1:** Dos cosas importantes del main. Primero, después de cada etapa revisa si hubo errores; si los hubo, se detiene ahí y no sigue con la siguiente. Así, por ejemplo, nunca intentamos generar código de un programa con errores de tipo. Segundo, cada etapa puede dejar un archivo: tokens, árbol, resumen semántico y código, así podemos ver exactamente qué pasó en cada paso. Ahora le paso la palabra a [Expositor 2], que les va a presentar el lenguaje y la primera etapa.

*[Pasar a la diapositiva 5.]*

---

## Diapositiva 5. El lenguaje Mini-Lang

**Expositor 2:** Gracias. Este es nuestro lenguaje, Mini-Lang. Si conocen C, lo van a reconocer: tiene dos tipos de datos, enteros con `int` y booleanos con `bool`; operaciones aritméticas, comparaciones, operadores lógicos, y tiene `if`, `while` y `print`.

*[Señalar el código de la diapositiva línea por línea.]*

**Expositor 2:** Este programa declara tres variables: `x`, `sum` y `ok`. Empieza con `x` en 1 y `sum` en 0. Mientras `x` sea menor o igual a 3, le suma `x` a `sum` y aumenta `x`. O sea, calcula 1 más 2 más 3, que da 6. Después revisa si la suma es 6 y, si sí, la imprime.

**Expositor 2:** Acuérdense de este programa, porque lo vamos a seguir por todas las etapas, y al final lo vamos a correr en vivo. Y la primera etapa que lo toca es la mía: el analizador léxico.

*[Pasar a la diapositiva 6.]*

---

## Diapositiva 6. Etapa 1: Análisis léxico

**Expositor 2:** El analizador léxico lee el archivo carácter por carácter y los agrupa en tokens, que son como las palabras del programa. Por ejemplo, de `x = 1;` salen cuatro tokens: un identificador `x`, el signo de asignación, el número 1 y el punto y coma. Cada token guarda su línea y su columna, para poder reportar errores con precisión. Los espacios y los comentarios se ignoran.

**Expositor 2:** Aquí aparece el primer tema del curso: los lenguajes regulares. Cada tipo de token se describe con una expresión regular. Un identificador es una letra o guion bajo, seguida de letras, dígitos o guiones bajos. Un número es uno o más dígitos.

*[Señalar el diagrama del autómata.]*

**Expositor 2:** Y como vimos en clase, toda expresión regular se puede reconocer con un autómata finito determinista. Eso es justo lo que hace mi código en `src/lexer/lexer.c`: empieza en un estado inicial, si ve una letra se mueve al estado de identificador y se queda ahí mientras sigan llegando letras o dígitos. Si llega un carácter que ningún estado acepta, como una arroba, es un error léxico. La lista de tokens se la regreso al main, y él se la pasa a [Expositor 3].

*[Pasar a la diapositiva 7.]*

---

## Diapositiva 7. Etapa 2: Análisis sintáctico

**Expositor 3:** Gracias. Tener los tokens no basta. Necesitamos saber si están en un orden que tenga forma de programa. Por ejemplo, `x = ;` tiene tokens válidos, pero no es una instrucción válida. Eso revisa el analizador sintáctico, que fue mi parte.

**Expositor 3:** Esto ya no lo puede hacer un autómata finito, porque los programas tienen estructuras anidadas: paréntesis dentro de paréntesis, bloques dentro de bloques. Un autómata finito no puede contar cuántos paréntesis abrió. Por eso subimos un nivel en la jerarquía de Chomsky y usamos una gramática libre de contexto.

*[Señalar las reglas de la gramática.]*

**Expositor 3:** Aquí ven algunas reglas. Por ejemplo, un `while` es la palabra `while`, un paréntesis, una expresión, otro paréntesis y un bloque. Nuestra gramática es LL(1): con ver un solo token sabemos qué regla aplicar. La implementé con un parser descendente recursivo, en `src/parser/parser.c`: cada regla de la gramática es una función en C.

**Expositor 3:** Algo interesante es que la forma de la gramática decide la precedencia: la multiplicación se hace antes que la suma. Y también la asociatividad: 20 menos 5 menos 3 da 12, no 18. El resultado es un árbol de sintaxis abstracta, o AST, como el que ven a la derecha para `sum = sum + x`. Ese árbol pasa a [Expositor 4].

*[Pasar a la diapositiva 8.]*

---

## Diapositiva 8. Etapa 3: Análisis semántico

**Expositor 4:** Gracias. Un programa puede estar bien escrito y aun así no tener sentido. Por ejemplo, `n = true` cuando `n` es un entero. Gramaticalmente es una asignación perfecta, pero no tiene sentido. Eso lo revisa el analizador semántico, que fue mi parte.

**Expositor 4:** Para eso usamos una tabla de símbolos, que es como una libreta donde anotamos cada variable con su tipo. Cada vez que abrimos llaves se abre un alcance nuevo, como una pila.

*[Señalar la lista de las 5 reglas.]*

**Expositor 4:** Revisamos cinco reglas: que cada variable se declare antes de usarse; que no se declare dos veces en el mismo bloque; que los tipos coincidan al asignar; que cada operador reciba el tipo correcto, por ejemplo la suma solo con enteros; y que las condiciones de `if` y `while` sean booleanas.

**Expositor 4:** Si todo está bien, sale este resumen: "SEMANTIC ANALYSIS: PASSED", con cero errores en cada categoría. Además, a cada nodo del árbol le pongo su tipo. Estas reglas dependen del contexto, de lo que se declaró antes, y por eso no se pueden expresar con la gramática y necesitan una etapa aparte.

*[Pasar a la diapositiva 9.]*

---

## Diapositiva 9. Etapa 4: Generación de código TAC

**Expositor 4:** Con el árbol ya revisado y con tipos, el main llama al generador de código, que lo traduce a código de tres direcciones, o TAC. Es un lenguaje intermedio donde cada instrucción hace una sola operación.

*[Señalar la tabla fila por fila.]*

**Expositor 4:** Miren cómo se traduce nuestro `while`. Primero una etiqueta, L1, que marca el inicio del ciclo. Luego "ifFalse x menor o igual a 3, goto L2": si la condición es falsa, salta al final. Dentro del ciclo, `sum = sum + x` se vuelve dos instrucciones: primero `t1 := sum + x` en una variable temporal, y luego se guarda en `sum`. Al final, `goto L1` regresa al inicio.

**Expositor 4:** O sea, los ciclos y los `if` se vuelven etiquetas y saltos, que es como funcionan las computadoras de verdad. También hay corto circuito: en "d diferente de cero y n entre d mayor que 1", si `d` es cero, la división nunca se ejecuta. Y como el semántico ya garantizó que todo está bien, el generador no tiene que revisar tipos otra vez. [Expositor 1], ¿lo ejecutamos?

*[Pasar a la diapositiva 10.]*

---

## Diapositiva 10. Etapa 5: Ejecución

**Expositor 1:** Claro. La última etapa es ejecutar el programa. Escribimos nuestra propia máquina virtual, que se llama `mlrun`. Funciona como un CPU muy simple: tiene memoria para las variables y un contador de programa que indica qué instrucción sigue.

**Expositor 1:** Primero ubica dónde está cada etiqueta. Luego repite tres pasos: buscar la instrucción, ver qué es, y ejecutarla.

*[Señalar la traza en la diapositiva.]*

**Expositor 1:** Con la opción de traza vemos cada instrucción que se ejecuta. Aquí se ve cómo el ciclo se repite tres veces, al final imprime 6, y las variables quedan con `x` igual a 4, `sum` igual a 6 y `ok` en verdadero. Esta etapa también detecta errores que solo aparecen al ejecutar, como una división entre cero.

*[Pasar a la diapositiva 11.]*

---

## Diapositiva 11. La teoría detrás de cada etapa

**Expositor 2:** Esta diapositiva resume la idea central del proyecto: cada etapa del compilador corresponde a un nivel de la teoría que vimos en el curso.

*[Señalar la tabla y la jerarquía de Chomsky de izquierda a derecha.]*

**Expositor 2:** El léxico usa lenguajes regulares y autómatas finitos, el nivel más bajo. El sintáctico usa gramáticas libres de contexto, que se reconocen con autómatas de pila; en el parser, la pila es la propia pila de llamadas recursivas de C. Las reglas semánticas necesitan contexto, como recordar qué variables existen. Y la ejecución es una máquina abstracta, con estados y transiciones, como las que estudiamos.

**Expositor 2:** Por eso el proyecto tiene sentido: demuestra que la teoría del curso sirve para construir una herramienta real.

*[Pasar a la diapositiva 12.]*

---

## Diapositiva 12. Errores en cada etapa (todo el equipo)

*[Cada quien habla de la tarjeta de su parte, en este orden.]*

**Expositor 2:** Un buen compilador no solo traduce, también protege. En el léxico detectamos caracteres que no existen en el lenguaje o números mal escritos, como `12abc`.

**Expositor 3:** En el sintáctico, por ejemplo, olvidar un punto y coma. Y el parser no se detiene en el primer error: se recupera y reporta todos los que encuentra.

**Expositor 4:** En el semántico, por ejemplo, guardar un booleano en un entero. Y evitamos los errores en cascada: si una variable no existe, no les llenamos la pantalla con diez errores que vienen de lo mismo.

**Expositor 1:** Y en la ejecución, dividir entre cero. En todos los casos decimos el archivo, la línea y la columna, y muchas veces una sugerencia para arreglarlo.

*[Pasar a la diapositiva 13.]*

---

## Diapositiva 13. Pruebas: 37 de 37

**Expositor 3:** ¿Cómo sabemos que funciona? Con pruebas automáticas. Tenemos 20 pruebas unitarias, que revisan cada etapa por separado, y 17 pruebas de punta a punta, que toman un programa completo, lo compilan, lo ejecutan y comparan el resultado línea por línea con lo esperado. Incluso comparan los mensajes de error exactos.

**Expositor 3:** Hay pruebas básicas, de control de flujo, de errores semánticos y de integración con programas más grandes, como uno que calcula números primos y otro que calcula Fibonacci y el máximo común divisor. Además hicimos fuzzing: le dimos cientos de programas aleatorios para comprobar que el compilador nunca se cae. Todo pasa: 37 de 37. Y no tienen que creernos: ahora se los mostramos.

*[Pasar a la diapositiva 14. Expositor 1 cambia a la Terminal.]*

---

## Diapositiva 14. Demo en vivo (unos 3 minutos, todo el equipo)

*[Expositor 1 escribe los comandos. Cuando aparece la salida de una etapa, la explica quien hizo esa parte.]*

### Paso 1. Compilar y correr las pruebas (Expositor 1)

**Expositor 1:** Primero compilamos el proyecto. Esto crea dos programas: `mlc`, que es el compilador, y `mlrun`, que es la máquina virtual. Y luego corremos todas las pruebas.

```sh
make
make test
```

**Expositor 1:** Aquí está: `unit tests: 20/20 passed` y `end-to-end tests: 17/17 passed`.

### Paso 2. El programa de la suma por todas las etapas (Expositores 3 y 4)

**Expositor 1:** Ahora compilamos el programa de la suma. Le pedimos que muestre el árbol y el resumen semántico, y que guarde el código en `suma.tac`.

```sh
./bin/mlc --tree --summary tests/06_while_sum.src -o suma.tac
```

**Expositor 3:** Esto es el árbol que construye mi parser. Arriba las declaraciones, aquí el `While` con su condición `<=` y su cuerpo, y abajo el `If` con sus dos ramas.

**Expositor 4:** Y fíjense que cada nodo ya tiene su tipo, `int` o `bool`: eso lo pone el semántico. Al final está el resumen: `SEMANTIC ANALYSIS: PASSED`, con cero errores en todas las categorías.

### Paso 3. El código TAC y la ejecución (Expositor 1)

```sh
cat suma.tac
./bin/mlrun suma.tac
```

**Expositor 1:** Este es el código de tres direcciones que se generó: la etiqueta `L1`, el `ifFalse`, los temporales y el `goto`. Y la máquina virtual lo ejecuta: imprime 6.

*(Opcional, si hay tiempo: `./bin/mlrun suma.tac --trace --vars` para ver cada instrucción y los valores finales `x = 4`, `sum = 6`, `ok = true`.)*

### Paso 4. Un error por etapa (Expositores 2, 3 y 4)

**Expositor 2:** Ahora veamos qué pasa si nos equivocamos. Este archivo tiene una arroba, que no existe en el lenguaje.

```sh
cat lexico.src
./bin/mlc lexico.src -o x.tac
```

```
lexico.src:2:8: lexical error: unexpected character '@'
lexico.src: compilation failed: 1 lexical error(s)
```

**Expositor 2:** El léxico la detecta en la línea 2, columna 8, y el main ya no sigue a las demás etapas.

**Expositor 3:** En este otro olvidamos un punto y coma.

```sh
cat sintaxis.src
./bin/mlc sintaxis.src -o x.tac
```

```
sintaxis.src:2:6: syntax error: expected ';' after assignment, found 'print'
sintaxis.src: compilation failed: 1 syntax error(s)
```

**Expositor 3:** El parser nos dice qué esperaba, un punto y coma, y qué encontró en su lugar, el `print` de la línea siguiente.

**Expositor 4:** Y este último está bien escrito, pero no tiene sentido: en la línea 4 guardamos un número en una variable booleana, y en la línea 5 imprimimos `total`, que nunca declaramos.

```sh
cat error.src
./bin/mlc error.src -o x.tac
```

```
error.src:4:1: semantic error: cannot assign a value of type int to bool 'mayor'
error.src:5:7: semantic error: undeclared variable 'total' (declare it first, e.g. 'int total;')
error.src: compilation failed: 2 semantic error(s)
```

**Expositor 4:** El semántico encuentra los dos errores, nos da la línea y la columna exacta, y hasta sugiere cómo arreglarlo: declarar `int total;`. Como hubo errores, no se generó código.

*[Regresar a las diapositivas y pasar a la 15.]*

**Plan B si algo falla en vivo:** decir con calma "por si acaso, tenemos la demo grabada" y abrir `docs/report/demo-transcript.txt`, o mostrar capturas tomadas antes.

---

## Diapositiva 15. Retos y aprendizajes (todo el equipo)

**Expositor 3:** ¿Qué aprendimos? Lo más difícil no fue cada parte por separado, sino integrarlas. Cada parte tiene un contrato con la siguiente: el léxico entrega tokens, el parser entrega un árbol, el semántico entrega un árbol con tipos, y el generador entrega TAC.

**Expositor 1:** Desde el main lo vimos muy claro: si un contrato no se respeta, la siguiente etapa falla. Por eso el main solo avanza si la etapa anterior terminó sin errores.

**Expositor 2:** También aprendimos que reportar bien los errores, con línea y columna, cuesta más trabajo que compilar programas correctos.

**Expositor 4:** Y que tener pruebas automáticas nos dio confianza: cada vez que alguien cambiaba su parte, corríamos `make test` y sabíamos al instante si se rompió algo de los demás.

*[Aquí cada integrante puede cambiar su frase por una experiencia propia.]*

*[Pasar a la diapositiva 16.]*

---

## Diapositiva 16. Cierre

**Expositor 4:** En resumen: construimos entre los cuatro un compilador completo que va de un archivo de código fuente hasta su ejecución en cinco etapas: léxico con autómatas, sintáctico con gramáticas, semántico con tipos, código de tres direcciones y una máquina virtual, todo coordinado por el main. Son unas 2,400 líneas de C, sin dependencias externas, y 37 pruebas automáticas que lo respaldan.

**Expositor 4:** Muchas gracias por su atención. ¿Tienen alguna pregunta?

---

## Respuestas rápidas para las preguntas

Que conteste quien hizo la parte de la que preguntan.

| Si preguntan... | Contesta | Respuesta |
|---|---|---|
| ¿Por qué no usaron Flex o Bison? | E2 / E3 | Para aplicar la teoría directamente: el léxico es un autómata escrito a mano y el parser es descendente recursivo LL(1). Así no hay dependencias externas. |
| ¿Por qué el léxico no revisa los paréntesis? | E2 | Porque emparejar paréntesis anidados no es un lenguaje regular (lema de bombeo). Se necesita una gramática libre de contexto, o sea un autómata de pila. |
| ¿Qué significa LL(1)? | E3 | Se lee de izquierda a derecha, se construye la derivación más a la izquierda, y basta 1 token de anticipación para decidir qué regla usar. |
| ¿Dónde está la pila del autómata de pila? | E3 | En la pila de llamadas de C: cada regla es una función que llama a otras recursivamente. |
| ¿Por qué el semántico es una etapa aparte? | E4 | Reglas como "declarar antes de usar" dependen del contexto, y una gramática libre de contexto no las puede expresar. |
| ¿Qué es el TAC y para qué sirve? | E4 | Código intermedio con a lo más tres operandos por instrucción. Es fácil de generar desde el árbol y fácil de ejecutar o traducir a ensamblador. |
| ¿Qué hace el main si hay errores? | E1 | Imprime los errores de esa etapa, dice "compilation failed" y termina con código 1, sin pasar a la siguiente etapa. |
| ¿Qué pasa con un ciclo infinito? | E1 | `mlrun` se detiene solo tras 100 millones de instrucciones (se puede cambiar con `--max-steps`). |
| ¿Cómo saben que funciona? | E3 | 20 pruebas unitarias y 17 de punta a punta que comparan la salida exacta, más fuzzing. Todo corre con `make test`. |

---

## Hoja de comandos para la demo (Expositor 1)

```sh
cd ~/soloclaude/minilang-compiler
make
make test                                                     # 20/20 y 17/17
./bin/mlc --tree --summary tests/06_while_sum.src -o suma.tac   # E3 árbol, E4 resumen
cat suma.tac                                                  # código TAC
./bin/mlrun suma.tac                                          # imprime 6
./bin/mlc lexico.src -o x.tac                                 # E2: error léxico
./bin/mlc sintaxis.src -o x.tac                               # E3: error de sintaxis
./bin/mlc error.src -o x.tac                                  # E4: errores semánticos
```
