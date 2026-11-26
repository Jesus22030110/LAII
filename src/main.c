#include "comun.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

int servir(void);

static void uso(void) {
    fprintf(stderr, "uso: canvasscript archivo.canvas [-o salida.html] [--fases]\n");
    fprintf(stderr, "     canvasscript servir\n");
}

static void destino_por_defecto(const char *ruta, char *dst, size_t n) {
    const char *base = ruta;
    for (const char *p = ruta; *p; p++)
        if (*p == '/') base = p + 1;
    snprintf(dst, n, "salida/%s", base);
    size_t len = strlen(dst);
    if (len >= 7 && strcmp(dst + len - 7, ".canvas") == 0)
        memcpy(dst + len - 7, ".html", 6);
    else
        snprintf(dst, n, "salida/%s.html", base);
}

static void imprimir_fases(Resultado *r) {
    printf("=== LÉXICO ===\n%s\n", r->texto_tokens.data);
    printf("\n=== SINTÁCTICO (AST) ===\n%s\n", r->texto_ast.data);
    printf("\n=== SEMÁNTICO (tabla de símbolos) ===\n%s\n", r->texto_simbolos.data);
    printf("\n=== CÓDIGO INTERMEDIO (posfijo) ===\n%s\n", r->texto_posfijo.data);
    printf("\n");
}

static void imprimir_errores(Resultado *r) {
    for (int i = 0; i < r->errores.n; i++) {
        Error *e = &r->errores.v[i];
        if (e->token[0])
            printf("[%s] línea %d, columna %d, token '%s': %s\n", e->fase, e->linea, e->columna, e->token, e->mensaje);
        else
            printf("[%s] línea %d, columna %d: %s\n", e->fase, e->linea, e->columna, e->mensaje);
    }
}

int main(int argc, char **argv) {
    if (argc < 2) {
        uso();
        return 1;
    }
    if (strcmp(argv[1], "servir") == 0) return servir();

    const char *salida = NULL;
    int fases = 0;
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--fases") == 0) fases = 1;
        else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) salida = argv[++i];
        else {
            uso();
            return 1;
        }
    }

    char *fuente = leer_archivo(argv[1]);
    if (!fuente) {
        fprintf(stderr, "no se pudo leer %s\n", argv[1]);
        return 1;
    }
    Resultado r;
    compilar(fuente, &r);
    free(fuente);
    if (fases) imprimir_fases(&r);
    if (!r.ok) {
        imprimir_errores(&r);
        resultado_free(&r);
        return 1;
    }
    if (r.html.n == 0) {
        printf("análisis léxico sin errores\n");
        resultado_free(&r);
        return 0;
    }

    char automatica[512];
    const char *destino = salida;
    if (!destino) {
        destino_por_defecto(argv[1], automatica, sizeof automatica);
        destino = automatica;
        mkdir("salida", 0755);
    } else {
        char dir[512];
        snprintf(dir, sizeof dir, "%s", destino);
        char *slash = strrchr(dir, '/');
        if (slash && slash != dir) {
            *slash = 0;
            mkdir(dir, 0755);
        }
    }
    FILE *f = fopen(destino, "wb");
    if (!f) {
        fprintf(stderr, "no se pudo escribir %s\n", destino);
        resultado_free(&r);
        return 1;
    }
    fwrite(r.html.data, 1, r.html.n, f);
    fclose(f);
    printf("Listo: %s\n", destino);
    resultado_free(&r);
    return 0;
}
