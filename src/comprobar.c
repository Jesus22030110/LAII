#include "comun.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static int fase_presente(Resultado *r, const char *fase) {
    for (int i = 0; i < r->errores.n; i++)
        if (strcmp(r->errores.v[i].fase, fase) == 0) return 1;
    return 0;
}

static void lexico(void) {
    Resultado r;
    compilar("crear circulo sol;\nsol.radio = 3.5;\nsol.color_fondo = #abc;\nmi-objeto = 10;\n", &r);
    exigir(tiene(r.texto_tokens.data, "TIPO") && tiene(r.texto_tokens.data, "circulo"), "tipo de objeto");
    exigir(tiene(r.texto_tokens.data, "ATRIBUTO") && tiene(r.texto_tokens.data, "radio"), "atributo");
    exigir(tiene(r.texto_tokens.data, "3.5"), "decimal");
    exigir(tiene(r.texto_tokens.data, "#aabbcc"), "el color #abc se expande");
    exigir(tiene(r.texto_tokens.data, "mi-objeto"), "el guion entra en el identificador");
    exigir(tiene(r.texto_tokens.data, "q2") && tiene(r.texto_tokens.data, "q11"), "el volcado nombra los autómatas");
    exigir(fase_presente(&r, "léxico") == 0, "el fragmento léxico no debería fallar");
    exigir(r.ok && r.html.n == 0, "el léxico correcto no abre el lienzo");
    exigir(!fase_presente(&r, "sintaxis") && !fase_presente(&r, "semántico"), "no hay fases posteriores");
    resultado_free(&r);
}

static void simbolos(void) {
    Resultado r;
    compilar("coordenada_x = 40;\ncrear cuadrado cdo;\ncdo.x = coordenada_x;\n", &r);
    exigir(r.ok, "un programa válido no tiene errores léxicos");
    exigir(tiene(r.texto_simbolos.data, "coordenada_x") && tiene(r.texto_simbolos.data, "cdo"), "el léxico anota los nombres");
    exigir(r.html.n == 0 && r.texto_ast.n == 0 && r.texto_posfijo.n == 0, "no corre sintaxis, semántica ni lienzo");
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
        resultado_free(&r);
    }
}

static void errores(void) {
    char *fuente = leer("ejemplos/con_errores.canvas");
    Resultado r;
    compilar(fuente, &r);
    free(fuente);
    exigir(fase_presente(&r, "léxico"), "con_errores llena la pila léxica");
    exigir(!fase_presente(&r, "sintaxis") && !fase_presente(&r, "semántico"), "no lanza sintaxis ni semántica");
    exigir(r.errores.n >= 3, "hay un error por cada fallo léxico");
    exigir(!r.ok && r.html.n == 0, "con errores no hay lienzo");
    int token = 0;
    for (int i = 0; i < r.errores.n; i++)
        if (r.errores.v[i].token[0]) token = 1;
    exigir(token, "la pila guarda el token");
    resultado_free(&r);

    char mucho[256];
    mucho[0] = 0;
    for (int i = 0; i < 40; i++) strcat(mucho, "@\n");
    compilar(mucho, &r);
    exigir(r.errores.n == MAX_ERRORES + 1, "el reporte se corta en el límite");
    exigir(tiene(r.errores.v[r.errores.n - 1].mensaje, "el reporte se cortó"), "avisa que hay más errores");
    resultado_free(&r);
}

int main(void) {
    lexico();
    simbolos();
    ejemplos();
    errores();
    if (fallos) {
        fprintf(stderr, "comprobar: %d fallos\n", fallos);
        return 1;
    }
    printf("comprobar: ok\n");
    return 0;
}
