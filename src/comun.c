#include "comun.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct BloqueMem {
    BloqueMem *sig;
    size_t n, cap;
    char data[];
};

void buf_init(Buf *b) {
    b->data = malloc(1);
    b->data[0] = 0;
    b->n = 0;
    b->cap = 1;
}

void buf_free(Buf *b) {
    free(b->data);
    b->data = NULL;
    b->n = b->cap = 0;
}

void buf_clear(Buf *b) {
    if (!b->data) buf_init(b);
    b->n = 0;
    b->data[0] = 0;
}

static void buf_crecer(Buf *b, size_t extra) {
    size_t need = b->n + extra + 1;
    if (need <= b->cap) return;
    size_t cap = b->cap ? b->cap : 64;
    while (cap < need) cap *= 2;
    b->data = realloc(b->data, cap);
    b->cap = cap;
}

void buf_addn(Buf *b, const char *s, size_t n) {
    if (!b->data) buf_init(b);
    buf_crecer(b, n);
    memcpy(b->data + b->n, s, n);
    b->n += n;
    b->data[b->n] = 0;
}

void buf_add(Buf *b, const char *s) {
    if (s) buf_addn(b, s, strlen(s));
}

void buf_fmt(Buf *b, const char *fmt, ...) {
    va_list ap, aq;
    va_start(ap, fmt);
    va_copy(aq, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n < 0) {
        va_end(aq);
        return;
    }
    if (!b->data) buf_init(b);
    buf_crecer(b, (size_t)n);
    vsnprintf(b->data + b->n, (size_t)n + 1, fmt, aq);
    va_end(aq);
    b->n += (size_t)n;
}

void arena_init(Arena *a) { a->cabeza = NULL; }

void arena_free(Arena *a) {
    BloqueMem *b = a->cabeza;
    while (b) {
        BloqueMem *sig = b->sig;
        free(b);
        b = sig;
    }
    a->cabeza = NULL;
}

void *arena_alloc(Arena *a, size_t n) {
    n = (n + 7u) & ~7u;
    if (!a->cabeza || a->cabeza->n + n > a->cabeza->cap) {
        size_t cap = 1 << 16;
        if (n > cap) cap = n;
        if (a->cabeza && a->cabeza->cap * 2 > cap && n <= a->cabeza->cap * 2)
            cap = a->cabeza->cap * 2;
        BloqueMem *b = malloc(sizeof(BloqueMem) + cap);
        b->sig = a->cabeza;
        b->n = 0;
        b->cap = cap;
        a->cabeza = b;
    }
    void *p = a->cabeza->data + a->cabeza->n;
    a->cabeza->n += n;
    return p;
}

char *arena_str(Arena *a, const char *s) {
    size_t n = s ? strlen(s) : 0;
    char *p = arena_alloc(a, n + 1);
    if (n) memcpy(p, s, n);
    p[n] = 0;
    return p;
}

char *arena_fmt(Arena *a, const char *fmt, ...) {
    va_list ap, aq;
    va_start(ap, fmt);
    va_copy(aq, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n < 0) {
        va_end(aq);
        return arena_str(a, "");
    }
    char *tmp = malloc((size_t)n + 1);
    vsnprintf(tmp, (size_t)n + 1, fmt, aq);
    va_end(aq);
    char *p = arena_str(a, tmp);
    free(tmp);
    return p;
}

Nodo *nodo_nuevo(Arena *a, TipoNodo tipo, int linea, int columna) {
    Nodo *n = arena_alloc(a, sizeof *n);
    memset(n, 0, sizeof *n);
    n->tipo = tipo;
    n->linea = linea;
    n->columna = columna;
    return n;
}

void error_agregar(Errores *e, const char *fase, int linea, int columna, const char *fmt, ...) {
    if (e->n > MAX_ERRORES) return;
    if (e->n == MAX_ERRORES) {
        Error *x = &e->v[e->n++];
        snprintf(x->fase, sizeof x->fase, "%s", fase);
        x->linea = linea;
        x->columna = columna;
        snprintf(x->mensaje, sizeof x->mensaje, "hay más errores; se detuvo el reporte");
        return;
    }
    Error *x = &e->v[e->n++];
    snprintf(x->fase, sizeof x->fase, "%s", fase);
    x->linea = linea;
    x->columna = columna;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(x->mensaje, sizeof x->mensaje, fmt, ap);
    va_end(ap);
}

void resultado_init(Resultado *r) {
    memset(r, 0, sizeof *r);
    arena_init(&r->arena);
    buf_init(&r->texto_tokens);
    buf_init(&r->texto_ast);
    buf_init(&r->texto_simbolos);
    buf_init(&r->texto_posfijo);
    buf_init(&r->html);
}

void resultado_free(Resultado *r) {
    arena_free(&r->arena);
    free(r->tokens.v);
    buf_free(&r->texto_tokens);
    buf_free(&r->texto_ast);
    buf_free(&r->texto_simbolos);
    buf_free(&r->texto_posfijo);
    buf_free(&r->html);
}

char *leer_archivo(const char *ruta) {
    FILE *f = fopen(ruta, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long sz = ftell(f);
    if (sz < 0) {
        fclose(f);
        return NULL;
    }
    rewind(f);
    char *b = malloc((size_t)sz + 1);
    size_t n = fread(b, 1, (size_t)sz, f);
    fclose(f);
    b[n] = 0;
    return b;
}

const char *token_nombre(TipoToken t) {
    switch (t) {
    case TK_EOF: return "EOF";
    case TK_IDENT: return "IDENT";
    case TK_ENTERO: case TK_KW_ENTERO: return "ENTERO";
    case TK_DECIMAL: case TK_KW_DECIMAL: return "DECIMAL";
    case TK_CADENA: case TK_KW_CADENA: return "CADENA";
    case TK_COLOR: case TK_KW_COLOR: return "COLOR";
    case TK_PLUS: return "PLUS";
    case TK_MINUS: return "MINUS";
    case TK_STAR: return "STAR";
    case TK_SLASH: return "SLASH";
    case TK_PERCENT: return "PERCENT";
    case TK_IGUAL: return "IGUAL";
    case TK_EQEQ: return "EQEQ";
    case TK_NE: return "NE";
    case TK_LT: return "LT";
    case TK_GT: return "GT";
    case TK_LE: return "LE";
    case TK_GE: return "GE";
    case TK_Y: return "Y";
    case TK_O: return "O";
    case TK_NOT: return "NOT";
    case TK_LPAREN: return "LPAREN";
    case TK_RPAREN: return "RPAREN";
    case TK_LLLAVE: return "LLLAVE";
    case TK_RLLAVE: return "RLLAVE";
    case TK_COMA: return "COMA";
    case TK_PUNTOCOMA: return "PUNTOCOMA";
    case TK_LIENZO: return "LIENZO";
    case TK_FONDO: return "FONDO";
    case TK_OPACIDAD: return "OPACIDAD";
    case TK_GROSOR: return "GROSOR";
    case TK_CIRCULO: return "CIRCULO";
    case TK_RECTANGULO: return "RECTANGULO";
    case TK_LINEA: return "LINEA";
    case TK_TEXTO: return "TEXTO";
    case TK_LIMPIAR: return "LIMPIAR";
    case TK_DIBUJAR: return "DIBUJAR";
    case TK_MOVER: return "MOVER";
    case TK_SI: return "SI";
    case TK_SINO: return "SINO";
    case TK_REPETIR: return "REPETIR";
    case TK_DESDE: return "DESDE";
    case TK_HASTA: return "HASTA";
    case TK_MIENTRAS: return "MIENTRAS";
    case TK_ANIMAR: return "ANIMAR";
    case TK_COS: return "COS";
    case TK_SEN: return "SEN";
    case TK_ABS: return "ABS";
    case TK_ALEATORIO: return "ALEATORIO";
    case TK_NO: return "NO";
    case TK_VERDADERO: return "VERDADERO";
    case TK_FALSO: return "FALSO";
    }
    return "?";
}

const char *token_esperado(TipoToken t) {
    switch (t) {
    case TK_PUNTOCOMA: return "';'";
    case TK_LPAREN: return "'('";
    case TK_RPAREN: return "')'";
    case TK_COMA: return "','";
    case TK_LLLAVE: return "'{'";
    case TK_RLLAVE: return "'}'";
    case TK_IGUAL: return "'='";
    case TK_IDENT: return "un nombre";
    case TK_DESDE: return "'desde'";
    case TK_HASTA: return "'hasta'";
    default: return token_nombre(t);
    }
}
