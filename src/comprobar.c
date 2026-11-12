#include "comun.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Una corrida que falla si el compilador deja de hacer lo que dice la materia. */

static int fallos;

static void exigir(int cond, const char *msg) {
    if (cond) return;
    fprintf(stderr, "fallo: %s\n", msg);
    fallos++;
}

static char *leer(const char *ruta) {
    char *s = leer_archivo(ruta);
    if (!s) {
        fprintf(stderr, "fallo: no se pudo leer %s\n", ruta);
        exit(1);
    }
    return s;
}

static int tiene(const char *s, const char *sub) {
    return s && strstr(s, sub) != NULL;
}

static void unir_errores(Resultado *r, char *dst, size_t n) {
    dst[0] = 0;
    size_t usado = 0;
    for (int i = 0; i < r->errores.n; i++) {
        int k = snprintf(dst + usado, n - usado, "[%s] %s\n", r->errores.v[i].fase, r->errores.v[i].mensaje);
        if (k < 0 || (size_t)k >= n - usado) break;
        usado += (size_t)k;
    }
}

static int fase_presente(Resultado *r, const char *fase) {
    for (int i = 0; i < r->errores.n; i++)
        if (strcmp(r->errores.v[i].fase, fase) == 0) return 1;
    return 0;
}

static int n_fase(Resultado *r, const char *fase) {
    int n = 0;
    for (int i = 0; i < r->errores.n; i++)
        if (strcmp(r->errores.v[i].fase, fase) == 0) n++;
    return n;
}

static void lexico(void) {
    Resultado r;
    compilar("circulo(10, 20, #abc);\ndecimal y = 1.5 && verdadero;\n", &r);
    exigir(tiene(r.texto_tokens.data, "IDENT") && tiene(r.texto_tokens.data, " y\n"), "el nombre y no es palabra reservada");
    exigir(tiene(r.texto_tokens.data, "#aabbcc"), "el color #abc se expande");
    exigir(tiene(r.texto_tokens.data, "Y") && tiene(r.texto_tokens.data, "&&"), "&& es el operador Y");
    exigir(n_fase(&r, "léxico") == 0, "el fragmento léxico no debería fallar");
    resultado_free(&r);
}

static void precedencia(void) {
    Resultado r;
    compilar(
        "lienzo(200, 200);\n"
        "fondo(#000000);\n"
        "decimal p = a + b * c;\n"
        "decimal q = (a + b) * c;\n"
        "circulo(400 + cos(ang) * 180, 10, 4);\n",
        &r);
    exigir(tiene(r.texto_posfijo.data, "a b c * +"), "posfijo a+b*c");
    exigir(tiene(r.texto_posfijo.data, "a b + c *"), "posfijo (a+b)*c");
    exigir(tiene(r.texto_posfijo.data, "400 ang cos 180 * +"), "posfijo con cos");
    resultado_free(&r);
}

static void ejemplos(void) {
    const char *nombres[] = {"ejemplos/mosaico.canvas", "ejemplos/orbita.canvas", "ejemplos/mandala.canvas"};
    for (int i = 0; i < 3; i++) {
        char *fuente = leer(nombres[i]);
        Resultado r;
        compilar(fuente, &r);
        free(fuente);
        if (!r.ok) {
            fprintf(stderr, "fallo: %s no compiló\n", nombres[i]);
            for (int k = 0; k < r.errores.n; k++)
                fprintf(stderr, "  [%s] %s\n", r.errores.v[k].fase, r.errores.v[k].mensaje);
            fallos++;
        }
        exigir(tiene(r.html.data, "<canvas") && tiene(r.html.data, "function render"), "el HTML de un ejemplo");
        resultado_free(&r);
    }
    char *fuente = leer("ejemplos/mosaico.canvas");
    Resultado mosaico;
    compilar(fuente, &mosaico);
    free(fuente);
    exigir(tiene(mosaico.html.data, "ctx.arc") && tiene(mosaico.html.data, "fillRect") &&
               tiene(mosaico.html.data, "fillText"),
           "mosaico dibuja círculo, rectángulo y texto");
    exigir(!tiene(mosaico.html.data, "requestAnimationFrame"), "mosaico no anima");
    resultado_free(&mosaico);

    fuente = leer("ejemplos/orbita.canvas");
    Resultado orbita;
    compilar(fuente, &orbita);
    free(fuente);
    exigir(tiene(orbita.html.data, "requestAnimationFrame") && tiene(orbita.html.data, "Math.cos"), "órbita anima");
    resultado_free(&orbita);

    fuente = leer("ejemplos/mandala.canvas");
    Resultado mandala;
    compilar(fuente, &mandala);
    free(fuente);
    exigir(tiene(mandala.html.data, "origenX"), "mandala mueve el origen");
    resultado_free(&mandala);
}

static void materia(void) {
    Resultado r;
    compilar(
        "lienzo(100, 100);\n"
        "fondo(#000000);\n"
        "entero x = 1;\n"
        "entero x = 2;\n"
        "circulo(z, 10, 4);\n"
        "opacidad(2);\n"
        "circulo(150, 10, 4);\n"
        "decimal d = 8 / 0;\n"
        "entero n = 5 / 2;\n"
        "color c = 1;\n"
        "decimal t = tiempo;\n",
        &r);
    char texto[4000];
    unir_errores(&r, texto, sizeof texto);
    exigir(tiene(texto, "ya está declarada"), "redeclaración");
    exigir(tiene(texto, "no está declarada"), "nombre sin declarar");
    exigir(tiene(texto, "opacidad debe estar entre 0 y 1"), "rango de opacidad");
    exigir(tiene(texto, "fuera del lienzo"), "coordenada fuera");
    exigir(tiene(texto, "división entre cero"), "división entre cero");
    exigir(tiene(texto, "donde se espera color"), "tipo de color");
    exigir(tiene(texto, "tiempo") && tiene(texto, "animar"), "tiempo fuera de animar");
    exigir(!r.ok && r.html.n == 0, "con errores no hay HTML");
    resultado_free(&r);

    compilar(
        "lienzo(100, 100);\n"
        "fondo(#000000);\n"
        "entero n = 5 / 2;\n"
        "circulo(10, 10, 4);\n",
        &r);
    if (!r.ok) {
        fprintf(stderr, "fallo: división entera debería compilar\n");
        fallos++;
    }
    exigir(tiene(r.html.data, "Math.trunc"), "la división de enteros trunca");
    resultado_free(&r);

    compilar(
        "lienzo(100, 100);\n"
        "fondo(#000000);\n"
        "entero x = 1;\n"
        "si (verdadero) {\n"
        "  decimal x = 2.5;\n"
        "}\n",
        &r);
    if (!r.ok) {
        fprintf(stderr, "fallo: la sombra de x debería ser válida\n");
        fallos++;
    }
    exigir(tiene(r.texto_simbolos.data, "abrir ámbito") && tiene(r.texto_simbolos.data, "cerrar ámbito") &&
               tiene(r.texto_simbolos.data, "tipo=decimal"),
           "la tabla abre y cierra el ámbito");
    resultado_free(&r);

    compilar(
        "lienzo(100, 100);\n"
        "fondo(#000000);\n"
        "animar {\n"
        "  circulo(50 + cos(tiempo) * 20, 50, 4);\n"
        "}\n",
        &r);
    if (!r.ok) {
        fprintf(stderr, "fallo: tiempo dentro de animar\n");
        for (int i = 0; i < r.errores.n; i++)
            fprintf(stderr, "  %s\n", r.errores.v[i].mensaje);
        fallos++;
    }
    resultado_free(&r);
}

static void recuperacion(void) {
    Resultado r;
    compilar(
        "lienzo(100, 100);\n"
        "fondo(#000000);\n"
        "circulo(1, 2);\n"
        "limpiar();\n",
        &r);
    exigir(n_fase(&r, "sintaxis") == 1, "el modo pánico deja un solo error de sintaxis");
    exigir(tiene(r.texto_ast.data, "Limpiar"), "limpiar sigue en el árbol");
    exigir(!r.ok, "con error de sintaxis no hay HTML");
    resultado_free(&r);

    char *fuente = leer("ejemplos/con_errores.canvas");
    compilar(fuente, &r);
    free(fuente);
    exigir(fase_presente(&r, "léxico") && fase_presente(&r, "sintaxis") && fase_presente(&r, "semántico"),
           "con_errores cubre las tres fases");
    exigir(tiene(r.texto_ast.data, "Texto"), "el texto de después del error sigue en el árbol");
    exigir(!r.ok, "con_errores no genera HTML");
    resultado_free(&r);
}

static void mientras(void) {
    Resultado r;
    compilar(
        "lienzo(100, 100);\n"
        "fondo(#000000);\n"
        "entero n = 0;\n"
        "mientras (n < 3) {\n"
        "  n = n + 1;\n"
        "}\n",
        &r);
    if (!r.ok) {
        fprintf(stderr, "fallo: mientras debería compilar\n");
        fallos++;
    }
    exigir(tiene(r.html.data, "100000"), "el mientras tiene tope de vueltas");
    resultado_free(&r);
}

int main(void) {
    lexico();
    precedencia();
    ejemplos();
    materia();
    recuperacion();
    mientras();
    if (fallos) {
        fprintf(stderr, "comprobar: %d fallos\n", fallos);
        return 1;
    }
    printf("comprobar: ok\n");
    return 0;
}
