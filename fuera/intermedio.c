#include "comun.h"

#include <stdio.h>
#include <string.h>

/* Posfijo de las expresiones con operador. La tabla de símbolos
   la escribe el análisis semántico. */

static int interesante(Nodo *n) {
    if (!n) return 0;
    if (n->tipo == ND_BIN) return 1;
    return interesante(n->a) || interesante(n->b);
}

static void pos(Buf *b, Nodo *n, int *primero) {
    if (!n) return;
    if (n->tipo == ND_BIN) {
        pos(b, n->a, primero);
        pos(b, n->b, primero);
    }
    if (*primero) *primero = 0;
    else buf_add(b, " ");
    if (n->tipo == ND_LIT && n->lit == LIT_CADENA) buf_fmt(b, "\"%s\"", n->nombre);
    else buf_add(b, n->nombre ? n->nombre : "?");
}

static void emitir(Resultado *r, int linea, const char *titulo, Nodo *e, int *hay) {
    if (!interesante(e)) return;
    *hay = 1;
    Buf linea_txt;
    buf_init(&linea_txt);
    int primero = 1;
    pos(&linea_txt, e, &primero);
    buf_fmt(&r->texto_posfijo, "línea %d  %s\n    %s\n", linea, titulo, linea_txt.data);
    buf_free(&linea_txt);
}

static void walk(Resultado *r, Nodo *n, int *hay) {
    for (; n; n = n->sig) {
        switch (n->tipo) {
        case ND_PROGRAMA:
        case ND_BLOQUE:
            walk(r, n->a, hay);
            break;
        case ND_SI:
            emitir(r, n->linea, "si", n->a, hay);
            if (n->b) walk(r, n->b, hay);
            if (n->c) walk(r, n->c, hay);
            break;
        case ND_MIENTRAS:
            emitir(r, n->linea, "mientras", n->a, hay);
            if (n->b) walk(r, n->b, hay);
            break;
        case ND_ASIG:
            emitir(r, n->linea, n->nombre, n->a, hay);
            break;
        case ND_ATRIB: {
            char tmp[96];
            snprintf(tmp, sizeof tmp, "%s.%s", n->nombre, n->tipo_decl);
            emitir(r, n->linea, tmp, n->a, hay);
            break;
        }
        case ND_MOVER:
            emitir(r, n->linea, "mover", n->a, hay);
            emitir(r, n->linea, "mover", n->b, hay);
            break;
        case ND_ROTAR:
            emitir(r, n->linea, "rotar", n->a, hay);
            break;
        default:
            break;
        }
    }
}

void informe(Resultado *r) {
    int hay = 0;
    if (r->arbol) walk(r, r->arbol, &hay);
    if (!hay) buf_add(&r->texto_posfijo, "(no hay expresiones con operadores)\n");
}
