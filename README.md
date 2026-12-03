# CanvasScript

CanvasScript es un lenguaje sencillo para crear y manipular figuras. El editor web analiza el programa y muestra el dibujo, el léxico, la tabla de símbolos y los errores. El compilador también puede generar un archivo HTML.

## Ejecutar el editor

Se necesita Docker Desktop (o Docker Engine con Docker Compose).

```bash
git clone https://github.com/Jesus22030110/LAII.git
cd LAII
docker compose up --build
```

Abre [http://127.0.0.1:8765](http://127.0.0.1:8765). La primera ejecución descarga la imagen y compila el proyecto. Para detener el servidor, usa Ctrl+C.

Sin Docker, en Linux o macOS se necesita `make` y un compilador de C:

```bash
make
./canvasscript servir
```

El editor queda en la misma dirección. En Windows, se puede ejecutar con Docker Desktop o desde WSL.

## Usar el editor

Escribe el programa a la izquierda y pulsa **Analizar** (también puedes usar Ctrl+Enter o Cmd+Enter). El lienzo y los paneles de análisis muestran el resultado. Los botones **Info**, **About**, **Ayuda** y **Avances** abren la información del equipo y los documentos del proyecto. **Avances** muestra la documentación final (`web/documentacion_final_LYAII.pdf`) y **About** incluye el enlace al video del proyecto en YouTube.

## El lenguaje

Las variables se crean al asignarles un valor; no se escriben declaraciones de tipo. Los valores pueden ser números enteros o decimales, cadenas entre comillas dobles y colores `#RGB` o `#RRGGBB`.

```canvas
crear circulo sol;
sol.x = 120;
sol.y = 90;
sol.radio = 32;
sol.color_fondo = #fbbf24;
sol.color_borde = #92400e;

paso = 0;
mientras (paso < 4) {
    si (paso < 2) {
        mover sol (120 + paso * 24, 90);
    } sino {
        mover sol (168 + paso * 12, 90);
    }
    paso = paso + 1;
}
```

- Comentarios: `//` hasta el final de la línea y `/* ... */`.
- Figuras: `circulo`, `rectangulo`, `cuadrado`, `linea`, `texto`, `triangulo` y `poligono`. Se crean con `crear tipo nombre;`.
- Atributos comunes: `x`, `y`, `color_fondo`, `color_borde` y `grosor_borde`. Según la figura también se admiten `radio`; `ancho` y `alto`; `fin_x` y `fin_y`; `mensaje`; `base` y `altura`; o `numero_lados`.
- Acciones: `ocultar nombre;`, `mostrar nombre;`, `mover nombre (x, y);`, `rotar nombre (grados);`, `reflejar_h nombre;` y `reflejar_v nombre;`.
- Control: `si (condición) { ... }`, `sino { ... }` y `mientras (condición) { ... }`.
- Operadores: `+`, `-`, `*`, `/`; comparaciones `==`, `!=`, `<`, `>`, `<=`, `>=`; y condiciones `&&` y `||`.

El lienzo generado mide 640 × 360 píxeles. La versión actual usa instrucciones `crear` y asignaciones; no usa la sintaxis de declaraciones explícitas como `entero`, `decimal` o `lienzo(...)`.

## Compilar desde la terminal

`make` crea los ejecutables `canvasscript` y `comprobar`. Para ejecutar las pruebas:

```bash
make check
```

Para analizar un ejemplo y generar su HTML en `salida/`:

```bash
./canvasscript ejemplos/ejemplo_correcto.canvas
```

El archivo resultante es `salida/ejemplo_correcto.html`. Para imprimir también los tokens, el árbol sintáctico, la tabla de símbolos y las expresiones en posfijo:

```bash
./canvasscript ejemplos/ejemplo_correcto.canvas --fases
```

Se puede elegir otro archivo de salida con `-o`:

```bash
./canvasscript ejemplos/ejemplo_correcto.canvas -o salida/mi_dibujo.html
```

## Fases del compilador

| Fase | Archivo | Función |
| --- | --- | --- |
| Léxica | `src/lexer.c` | Reconoce identificadores, palabras reservadas, operadores, números, colores y cadenas. |
| Sintáctica | `src/parser.c` | Analizador recursivo descendente que construye el árbol sintáctico. |
| Semántica | `src/semantico.c`, `src/simbolos.c` | Comprueba declaraciones, tipos, atributos y acciones sobre figuras. |
| Intermedia | `src/intermedio.c` | Muestra las expresiones en notación posfija. |
| Generación | `src/codegen.c` | Genera el HTML y JavaScript del dibujo. |

## Límites

- Si hay errores léxicos no se ejecutan las fases siguientes; si hay errores sintácticos, no se hace el análisis semántico.
- El informe muestra hasta 30 errores y después indica que se truncó.
- Cada programa admite hasta 96 símbolos.
- Para evitar ciclos prolongados, la generación limita a 10 000 las iteraciones de `mientras` por ejecución del dibujo.

## Ejemplos

- `ejemplos/ejemplo_correcto.canvas`: figuras, atributos, condiciones y ciclo.
- `ejemplos/mosaico.canvas`: varios tipos de figuras y atributos.
- `ejemplos/orbita.canvas`: mover, rotar, reflejar y ciclo.
- `ejemplos/mandala.canvas`: condiciones y ciclos anidados.
- `ejemplos/con_errores.canvas`: errores léxicos para probar el reporte.
- `ejemplos/ejemplo_errores_lexicos.canvas`: alcanza el límite de errores léxicos.
- `ejemplos/ejemplo_errores_sintacticos.canvas`: errores de sintaxis y recuperación del parser.
- `ejemplos/ejemplo_errores_semanticos.canvas`: errores de tipos, variables, figuras y atributos.

Los ejemplos existentes se conservan porque compilan con esta versión o sirven para probar el manejo de errores.
