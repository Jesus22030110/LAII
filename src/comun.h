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

/* Categorías del documento: reservada, tipo, atributo, identificador,
   número, color (el # lo acepta el autómata de números), cadena,
   operador y delimitador. */
typedef enum {
    TK_EOF = 0,
    TK_IDENT,
    TK_NUMERO,
    TK_COLOR,
    TK_CADENA,
    TK_SI, TK_SINO, TK_MIENTRAS, TK_BREAK,
    TK_CREAR, TK_OCULTAR, TK_MOSTRAR, TK_MOVER, TK_ROTAR,
    TK_REFLEJAR_H, TK_REFLEJAR_V,
    TK_TIPO, TK_ATRIB,
    TK_IGUAL, TK_PLUS, TK_MINUS, TK_STAR, TK_SLASH,
    TK_GT, TK_LT, TK_GE, TK_LE, TK_EQEQ, TK_NE, TK_Y, TK_O,
    TK_LPAREN, TK_RPAREN, TK_LLLAVE, TK_RLLAVE,
    TK_PUNTO, TK_PUNTOCOMA, TK_COMA
} TipoToken;

typedef struct {
    int id;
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
    ND_PROGRAMA, ND_BLOQUE, ND_SI, ND_MIENTRAS,
    ND_CREAR, ND_OCULTAR, ND_MOSTRAR, ND_MOVER, ND_ROTAR, ND_REFLEJAR,
    ND_ASIG, ND_ATRIB, ND_BIN, ND_LIT, ND_VAR
} TipoNodo;

enum { LIT_ENT = 1, LIT_DEC, LIT_CADENA, LIT_COLOR };

typedef struct Nodo {
    TipoNodo tipo;
    int linea, columna;
    char *nombre;
    char *tipo_decl;
    int lit;
    long long ival;
    double dval;
    struct Nodo *a, *b, *c;
    struct Nodo *sig;
} Nodo;

#define MAX_ERRORES 30
#define MAX_SIMBOLOS 96

typedef struct {
    char fase[24];
    int linea, columna;
    char mensaje[240];
    char token[64];
} Error;

typedef struct {
    Error v[MAX_ERRORES + 1];
    int n;
} Errores;

void error_agregar(Errores *e, const char *fase, int linea, int columna, const char *token, const char *fmt, ...);

typedef struct {
    int id;
    char *nombre;
    char tipo[32];
    char valor[64];
    int linea;
} Simbolo;

typedef struct {
    Simbolo v[MAX_SIMBOLOS];
    int n;
} Tabla;

typedef struct {
    Arena arena;
    Errores errores;
    Tabla tabla;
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
