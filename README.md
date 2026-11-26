# CanvasScript

Mini lenguaje para dibujar en un lienzo y animar figuras. El programa se escribe en texto y un compilador lo pasa por las fases de Lenguajes y Autómatas II hasta dejar un HTML que usa canvas.

## Cómo ejecutarlo

El repositorio es [https://github.com/Jesus22030110/LAII.git](https://github.com/Jesus22030110/LAII.git).

### Con Docker

Hace falta Docker Desktop (o Docker Engine con el complemento Compose).

```bash
git clone https://github.com/Jesus22030110/LAII.git
cd LAII
docker compose up --build
```

La primera vez tarda: descarga la imagen y compila. El editor queda en [http://127.0.0.1:8765](http://127.0.0.1:8765). Ctrl+C detiene el contenedor.

### Sin Docker

Hace falta `make` y un compilador de C. En Mac, si `make` dice que no encuentra `cc`, primero se instalan las herramientas con `xcode-select --install`.

```bash
git clone https://github.com/Jesus22030110/LAII.git
cd LAII
make
./canvasscript servir
```

La dirección es la misma: [http://127.0.0.1:8765](http://127.0.0.1:8765). Ctrl+C detiene el servidor.

Para comprobar que el compilador sigue haciendo lo esperado:

```bash
make check
```

Para compilar un archivo sin abrir el editor:

```bash
./canvasscript ejemplos/mosaico.canvas --fases
```

Eso imprime el léxico y la tabla de símbolos. En esta entrega no se genera el dibujo.

En el editor, el programa va a la izquierda y el recuadro del dibujo a la derecha. Abajo están la pila de errores, el léxico y la tabla de símbolos. Ctrl+Enter (o Cmd+Enter) vuelve a analizar. El puerto es el 8765; si ya está ocupado, el servidor no arranca.

## El lenguaje

```canvas
lienzo(800, 600);
fondo(#0b1020);

entero columnas = 8;
decimal paso = 86;
color tinta = #7dd3fc;

repetir fila desde 0 hasta 5 {
    repetir col desde 0 hasta columnas {
        si ((fila + col) % 2 == 0) {
            color(tinta);
            circulo(70 + col * paso, 80 + fila * 78, 24);
        }
    }
}
```

- Tipos: `entero`, `decimal`, `cadena`, `color`. Un entero se puede guardar en un decimal. La división de dos enteros trunca hacia cero; si alguno es decimal, el resultado es decimal.
- El color se escribe `#RGB` o `#RRGGBB`, sin comillas. El texto va entre comillas.
- Figuras: `circulo(x, y, radio)`, `rectangulo(x, y, ancho, alto)`, `linea(x1, y1, x2, y2)`, `texto(x, y, cadena, tamaño)`. `dibujar` puede ir delante y no cambia nada.
- Estilo, y vale para lo que se dibuja después: `color(...)`, `opacidad(...)` entre 0 y 1, `grosor(...)`.
- `mover(x, y)` cambia el origen. `limpiar()` vuelve a pintar el fondo.
- Control: `si (cond) { } sino { }`, `repetir i desde 0 hasta n { }`, `mientras (cond) { }`.
- `&&`, `||` y `no` (también `!`). Comparaciones: `== != < > <= >=`.
- `cos`, `sen`, `abs` y `aleatorio()`. `PI` ya está declarada.
- `animar { }` redibuja el programa en cada cuadro. Ahí existe `tiempo`, en segundos. Fuera de ese bloque no se puede usar.

`lienzo(ancho, alto)` va en el nivel principal, una sola vez, con enteros constantes entre 1 y 2000. Si se omite, el programa no compila.

## Fases

| Fase | Archivo | Qué hace, y de qué tema sale |
| --- | --- | --- |
| Léxico | `src/lexer.c` | Parte el texto en tokens: palabras, números, colores, nombres. |
| Sintaxis | `src/parser.c` | Descenso recursivo. Arma el AST. Si una frase no cuadra, modo pánico hasta `;` o `}` y sigue (tema 3.6). Soltar la bandera de pánico es el papel de `yyerrok`. |
| Símbolos | `src/simbolos.c` | Pila de ámbitos. Insertar al declarar, buscar del interno hacia afuera (tema 3.5). |
| Semántico | `src/semantico.c` | Declarada antes de usarse, tipos, y rangos cuando la expresión es constante. |
| Intermedio | `src/intermedio.c` | La expresión en posfijo, que es un recorrido en postorden del árbol (tema 5.1). |
| Salida | `src/codegen.c` | Cada nodo emite su fragmento de JavaScript al ser visitado: el esquema de traducción (tema 4.5). |

La gramática es LL(1). La única mirada extra es `color`: si sigue `(`, pinta; si sigue un nombre, declara. No hace falta Bison para generar la tabla: el descenso ya es el analizador, y la acción corre cuando la construcción ya se reconoció, igual que `$$` al reducir.

## Límites

Conviene decirlos así, porque son los de la técnica y no un descuido:

- En modo pánico el borde es `;` o `}`. Si ese `;` es el de la frase siguiente, esa frase se pierde.
- La opacidad, el radio y las coordenadas solo se rechazan cuando el valor se puede calcular ya. Si depende de una variable, se deja para la ejecución.
- Si el programa usa `mover`, las coordenadas no se comparan con el borde del lienzo: el origen ya no es `(0, 0)` y la revisión no persigue ese desplazamiento.
- `mientras` se corta a 100000 vueltas por cuadro para que un ciclo mal escrito no congele la pestaña.

## Ejemplos

- `ejemplos/mosaico.canvas` — repetición, `si / sino` y figuras.
- `ejemplos/orbita.canvas` — `animar` y `tiempo`.
- `ejemplos/mandala.canvas` — `mover`, seno y coseno.
- `ejemplos/con_errores.canvas` — un error de cada fase, y una frase de después que sí se analiza.
