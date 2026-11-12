#ifndef CANVAS_COMUN_H
#define CANVAS_COMUN_H

#include <stddef.h>

typedef struct {
    char *data;
    size_t n, cap;
} Buf;

void buf_init(Buf *b);
void buf_free(Buf *b);
void buf_clear(Buf *b);
void buf_add(Buf *b, const char *s);
void buf_addn(Buf *b, const char *s, size_t n);
void buf_fmt(Buf *b, const char *fmt, ...);

typedef struct BloqueMem BloqueMem;
typedef struct {
    BloqueMem *cabeza;
} Arena;

void arena_init(Arena *a);
void arena_free(Arena *a);
void *arena_alloc(Arena *a, size_t n);
char *arena_str(Arena *a, const char *s);
char *arena_fmt(Arena *a, const char *fmt, ...);

typedef enum {
    TK_EOF = 0,
    TK_IDENT,
    TK_ENTERO,
    TK_DECIMAL,
    TK_CADENA,
    TK_COLOR,
    TK_PLUS, TK_MINUS, TK_STAR, TK_SLASH, TK_PERCENT,
    TK_IGUAL, TK_EQEQ, TK_NE, TK_LT, TK_GT, TK_LE, TK_GE,
    TK_Y, TK_O, TK_NOT,
    TK_LPAREN, TK_RPAREN, TK_LLLAVE, TK_RLLAVE, TK_COMA, TK_PUNTOCOMA,
    TK_LIENZO, TK_FONDO,
    TK_KW_ENTERO, TK_KW_DECIMAL, TK_KW_CADENA, TK_KW_COLOR,
    TK_OPACIDAD, TK_GROSOR, TK_CIRCULO, TK_RECTANGULO, TK_LINEA, TK_TEXTO,
    TK_LIMPIAR, TK_DIBUJAR, TK_MOVER, TK_SI, TK_SINO, TK_REPETIR,
    TK_DESDE, TK_HASTA, TK_MIENTRAS, TK_ANIMAR,
    TK_COS, TK_SEN, TK_ABS, TK_ALEATORIO, TK_NO,
    TK_VERDADERO, TK_FALSO
} TipoToken;

typedef struct {
    TipoToken tipo;
    char *lexema;
    int linea, columna;
} Token;

typedef struct {
    Token *v;
    int n, cap;
} ListaTok;

const char *token_nombre(TipoToken t);
const char *token_esperado(TipoToken t);

typedef enum {
    ND_PROGRAMA, ND_BLOQUE, ND_DECL, ND_ASIG, ND_LIENZO, ND_FONDO,
    ND_PCOLOR, ND_OPACIDAD, ND_GROSOR, ND_MOVER, ND_LIMPIAR,
    ND_CIRCULO, ND_RECT, ND_LINEA, ND_TEXTO, ND_SI, ND_REPETIR,
    ND_MIENTRAS, ND_ANIMAR, ND_LIT, ND_VAR, ND_BIN, ND_UNARIA, ND_LLAMADA
} TipoNodo;

enum { LIT_ENT = 1, LIT_DEC, LIT_BOOL, LIT_CADENA, LIT_COLOR };

typedef struct Nodo {
    TipoNodo tipo;
    int linea, columna;
    char *nombre;
    char *tipo_decl;
    char *tipo_dato;
    int lit;
    long long ival;
    double dval;
    struct Nodo *a, *b, *c, *d;
    struct Nodo *sig;
} Nodo;

#define MAX_ERRORES 40

typedef struct {
    char fase[24];
    int linea, columna;
    char mensaje[240];
} Error;

typedef struct {
    Error v[MAX_ERRORES + 1];
    int n;
} Errores;

void error_agregar(Errores *e, const char *fase, int linea, int columna, const char *fmt, ...);

typedef struct {
    Arena arena;
    Errores errores;
    ListaTok tokens;
    Nodo *arbol;
    Buf texto_tokens;
    Buf texto_ast;
    Buf texto_simbolos;
    Buf texto_posfijo;
    Buf html;
    int ok;
} Resultado;

void resultado_init(Resultado *r);
void resultado_free(Resultado *r);
Nodo *nodo_nuevo(Arena *a, TipoNodo tipo, int linea, int columna);
char *leer_archivo(const char *ruta);

void compilar(const char *fuente, Resultado *r);

#endif
