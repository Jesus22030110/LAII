#include "comun.h"
#include "simbolos.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Léxico por autómatas finitos deterministas.
   Identificador y cadena usan las tablas del documento.
   El de números también, con un ajuste: en el documento q0 con un
   dígito cae en la cuenta de 3 y 6 (la del color) y q9, el estado de
   los enteros, no tiene quién lo alcance. Aquí un dígito entra a q9,
   porque el mismo documento dice que 10 y 3.5 son números.
   q1 (identificador), q8 (número) y q2 (cadena) son sumideros de
   rechazo: tomarlos se comería el resto del texto, así que la
   coincidencia más larga se detiene antes. */

typedef struct {
    const char *src;
    size_t n, i;
    int linea, col;
    Arena *arena;
    Errores *err;
    Tabla *tabla;
    ListaTok *out;
    int siguiente_id;
} Lexer;

static int ver(const Lexer *L, int k) {
    size_t j = L->i + (size_t)k;
    if (j >= L->n) return 0;
    return (unsigned char)L->src[j];
}

static int avanza(Lexer *L) {
    unsigned char c = (unsigned char)L->src[L->i++];
    if (c == '\n') {
        L->linea++;
        L->col = 1;
    } else if ((c & 0xC0) != 0x80) {
        L->col++;
    }
    return c;
}

static void push(Lexer *L, TipoToken tipo, const char *lex, int linea, int col) {
    if (L->out->n >= L->out->cap) {
        L->out->cap = L->out->cap ? L->out->cap * 2 : 128;
        L->out->v = realloc(L->out->v, (size_t)L->out->cap * sizeof(Token));
    }
    Token *t = &L->out->v[L->out->n++];
    t->id = ++L->siguiente_id;
    t->tipo = tipo;
    t->lexema = arena_str(L->arena, lex);
    t->linea = linea;
    t->columna = col;
}

static int es_acepta(int q, const int *F, int nF) {
    for (int i = 0; i < nF; i++)
        if (F[i] == q) return 1;
    return 0;
}

/* Devuelve cuántos caracteres acepta la coincidencia más larga, o 0. */
static int caminar(const Lexer *L, const int *d, int cols, int (*clase)(int), const int *F, int nF, int sumidero) {
    int q = 0, ultimo = -1, i = 0;
    for (;;) {
        int c = ver(L, i);
        if (!c) break;
        int k = clase(c);
        if (k < 0 || k >= cols) break;
        int sig = d[q * cols + k];
        if (sig < 0 || sig == sumidero) break;
        q = sig;
        i++;
        if (es_acepta(q, F, nF)) ultimo = i;
    }
    return ultimo < 0 ? 0 : ultimo;
}

static void tomar(Lexer *L, int n, char *tmp, size_t nt) {
    size_t k = 0;
    for (int i = 0; i < n; i++) {
        int c = avanza(L);
        if (k + 1 < nt) tmp[k++] = (char)c;
    }
    tmp[k] = 0;
}

static int clase_id(int c) {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return 0;
    if (c >= '0' && c <= '9') return 1;
    if (c == '_') return 2;
    if (c == '-') return 3;
    return -1;
}

static int clase_num(int c) {
    if ((c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')) return 0;
    if (c >= '0' && c <= '9') return 1;
    if (c == '.') return 2;
    if (c == '#') return 3;
    return -1;
}

/* L D _ - */
static const int id_delta[] = {
    2, 1, 2, 1,
    1, 1, 1, 1,
    2, 2, 2, 2,
};
static const int id_F[] = {2};

/* Lhex D . #   q0-D = q9, no q2. Ver el comentario del archivo. */
static const int num_delta[] = {
    8, 9, 10, 1,
    2, 2, 8, 8,
    3, 3, 8, 8,
    4, 4, 8, 8,
    5, 5, 8, 8,
    6, 6, 8, 8,
    7, 7, 8, 8,
    8, 8, 8, 8,
    8, 8, 8, 8,
    8, 9, 10, 8,
    8, 11, 8, 8,
    8, 11, 8, 8,
};
static const int num_F[] = {4, 7, 9, 11};

static TipoToken reservada(const char *s) {
    static const struct {
        const char *s;
        TipoToken t;
    } k[] = {
        {"si", TK_SI}, {"sino", TK_SINO}, {"mientras", TK_MIENTRAS},
        {"crear", TK_CREAR}, {"ocultar", TK_OCULTAR}, {"mostrar", TK_MOSTRAR}, {"mover", TK_MOVER},
        {"rotar", TK_ROTAR}, {"reflejar_h", TK_REFLEJAR_H}, {"reflejar_v", TK_REFLEJAR_V},
        {"reflejar_y", TK_REFLEJAR_V},
        {"circulo", TK_TIPO}, {"rectangulo", TK_TIPO}, {"linea", TK_TIPO},
        {"texto", TK_TIPO}, {"triangulo", TK_TIPO}, {"poligono", TK_TIPO},
        {"cuadrado", TK_TIPO},
        {"x", TK_ATRIB}, {"y", TK_ATRIB},
        {"color_fondo", TK_ATRIB}, {"color_borde", TK_ATRIB},
        {"grosor_borde", TK_ATRIB}, {"radio", TK_ATRIB},
        {"ancho", TK_ATRIB}, {"alto", TK_ATRIB},
        {"fin_x", TK_ATRIB}, {"fin_y", TK_ATRIB},
        {"mensaje", TK_ATRIB}, {"base", TK_ATRIB},
        {"altura", TK_ATRIB}, {"numero_lados", TK_ATRIB},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++)
        if (strcmp(s, k[i].s) == 0) return k[i].t;
    return TK_IDENT;
}

static void identificador(Lexer *L, int linea, int col) {
    int n = caminar(L, id_delta, 4, clase_id, id_F, 1, 1);
    char tmp[256];
    if (n <= 0) {
        char malo[2] = {(char)avanza(L), 0};
        error_agregar(L->err, "léxico", linea, col, malo, "símbolo no reconocido: '%s'", malo);
        return;
    }
    tomar(L, n, tmp, sizeof tmp);
    TipoToken t = reservada(tmp);
    push(L, t, tmp, linea, col);
    if (t == TK_IDENT) {
        if (L->tabla->n >= MAX_SIMBOLOS && !tabla_buscar(L->tabla, tmp))
            error_agregar(L->err, "léxico", linea, col, tmp, "la tabla de símbolos está llena");
        else
            tabla_poner(L->tabla, L->arena, tmp, linea);
    }
}

static void color_lex(const char *src, char *out) {
    const char *h = src[0] == '#' ? src + 1 : src;
    int n = (int)strlen(h);
    char full[7];
    if (n == 3) {
        full[0] = h[0]; full[1] = h[0];
        full[2] = h[1]; full[3] = h[1];
        full[4] = h[2]; full[5] = h[2];
    } else {
        memcpy(full, h, 6);
    }
    full[6] = 0;
    for (int i = 0; full[i]; i++)
        if (full[i] >= 'A' && full[i] <= 'F') full[i] = (char)(full[i] - 'A' + 'a');
    snprintf(out, 9, "#%s", full);
}

static void numero(Lexer *L, int linea, int col) {
    int n = caminar(L, num_delta, 4, clase_num, num_F, 4, 8);
    if (n <= 0) {
        char tmp[32];
        int k = 0;
        int c0 = ver(L, 0);
        tmp[k++] = (char)avanza(L);
        if (c0 == '#') {
            while (clase_num(ver(L, 0)) == 0 || clase_num(ver(L, 0)) == 1) {
                if (k + 1 < (int)sizeof tmp) tmp[k++] = (char)avanza(L);
                else avanza(L);
            }
        }
        tmp[k] = 0;
        error_agregar(L->err, "léxico", linea, col, tmp, "número o color no reconocido");
        return;
    }
    char tmp[128];
    int es_color = ver(L, 0) == '#';
    tomar(L, n, tmp, sizeof tmp);
    if (es_color) {
        char full[9];
        color_lex(tmp, full);
        push(L, TK_COLOR, full, linea, col);
    } else {
        push(L, TK_NUMERO, tmp, linea, col);
    }
}

static void cadena(Lexer *L, int linea, int col) {
    int abre = ver(L, 0);
    if (abre != '"' && abre != '\xe2') {
        error_agregar(L->err, "léxico", linea, col, "\"", "se esperaba comilla de apertura");
        return;
    }
    if (abre == '\xe2') {
        /* comillas tipográficas UTF-8 “ ” */
        avanza(L);
        avanza(L);
        avanza(L);
    } else {
        avanza(L);
    }
    char tmp[512];
    int k = 0;
    while (ver(L, 0) && ver(L, 0) != '\n' && ver(L, 0) != '"' && ver(L, 0) != '\xe2') {
        if (k + 1 < (int)sizeof tmp)
            tmp[k++] = (char)avanza(L);
        else
            avanza(L);
    }
    if (ver(L, 0) == '"') {
        avanza(L);
    } else if (ver(L, 0) == '\xe2') {
        avanza(L);
        avanza(L);
        avanza(L);
    } else {
        tmp[k] = 0;
        error_agregar(L->err, "léxico", linea, col, tmp, "cadena sin cerrar");
        return;
    }
    tmp[k] = 0;
    push(L, TK_CADENA, tmp, linea, col);
}

static int operador(Lexer *L, int linea, int col) {
    int c = ver(L, 0);
    int d = ver(L, 1);
    struct {
        int a, b;
        TipoToken t;
        const char *lex;
    } dos[] = {
        {'=', '=', TK_EQEQ, "=="},
        {'!', '=', TK_NE, "!="},
        {'<', '=', TK_LE, "<="},
        {'>', '=', TK_GE, ">="},
        {'|', '|', TK_O, "||"},
        {'&', '&', TK_Y, "&&"},
    };
    for (size_t i = 0; i < sizeof dos / sizeof dos[0]; i++) {
        if (c == dos[i].a && d == dos[i].b) {
            avanza(L);
            avanza(L);
            push(L, dos[i].t, dos[i].lex, linea, col);
            return 1;
        }
    }
    TipoToken t = TK_EOF;
    const char *lex = NULL;
    switch (c) {
    case '+': t = TK_PLUS; lex = "+"; break;
    case '-': t = TK_MINUS; lex = "-"; break;
    case '*': t = TK_STAR; lex = "*"; break;
    case '/': t = TK_SLASH; lex = "/"; break;
    case '=': t = TK_IGUAL; lex = "="; break;
    case '<': t = TK_LT; lex = "<"; break;
    case '>': t = TK_GT; lex = ">"; break;
    case '&': t = TK_Y; lex = "&"; break;
    case '(': t = TK_LPAREN; lex = "("; break;
    case ')': t = TK_RPAREN; lex = ")"; break;
    case '{': t = TK_LLLAVE; lex = "{"; break;
    case '}': t = TK_RLLAVE; lex = "}"; break;
    case '.': t = TK_PUNTO; lex = "."; break;
    case ';': t = TK_PUNTOCOMA; lex = ";"; break;
    case ',': t = TK_COMA; lex = ","; break;
    }
    if (!lex) return 0;
    avanza(L);
    push(L, t, lex, linea, col);
    return 1;
}

/* Cuántos bytes saltar si aquí empieza un espacio.
   El ASCII ya se ignora; esto cubre el que se pega del navegador o de Word
   (nbsp, espacio eme, espacio de ancho cero, BOM). Un codepoint son 2 o 3
   bytes: si se leen de uno en uno salen varios "símbolo no reconocido".
   ponytail: U+2028 y U+2029 no bajan de línea; solo el \\n lo hace. */
static int bytes_blanco(const Lexer *L) {
    int c0 = ver(L, 0);
    if (c0 == ' ' || c0 == '\t' || c0 == '\r' || c0 == '\n') return 1;
    int c1 = ver(L, 1);
    if (c0 == 0xC2 && (c1 == 0x85 || c1 == 0xA0)) return 2;
    int c2 = ver(L, 2);
    if (c0 == 0xE1 && c1 == 0x9A && c2 == 0x80) return 3;
    if (c0 == 0xE2 && c1 == 0x80 &&
        ((c2 >= 0x80 && c2 <= 0x8B) || c2 == 0xA8 || c2 == 0xA9 || c2 == 0xAF))
        return 3;
    if (c0 == 0xE2 && c1 == 0x81 && (c2 == 0x9F || c2 == 0xA0)) return 3;
    if (c0 == 0xE3 && c1 == 0x80 && c2 == 0x80) return 3;
    if (c0 == 0xEF && c1 == 0xBB && c2 == 0xBF) return 3;
    return 0;
}

void lexear(Resultado *r, const char *fuente) {
    Lexer L = {0};
    L.src = fuente ? fuente : "";
    L.n = strlen(L.src);
    L.linea = 1;
    L.col = 1;
    L.arena = &r->arena;
    L.err = &r->errores;
    L.tabla = &r->tabla;
    L.out = &r->tokens;
    if (L.n >= 3 && (unsigned char)L.src[0] == 0xEF &&
        (unsigned char)L.src[1] == 0xBB && (unsigned char)L.src[2] == 0xBF)
        L.i = 3;
    while (L.i < L.n) {
        int nblanco;
        while ((nblanco = bytes_blanco(&L)) > 0)
            while (nblanco--) avanza(&L);
        if (L.i >= L.n) break;
        int linea = L.linea, col = L.col;
        int c = ver(&L, 0);
        if (c == '/' && ver(&L, 1) == '/') {
            while (ver(&L, 0) && ver(&L, 0) != '\n') avanza(&L);
            continue;
        }
        if (c == '/' && ver(&L, 1) == '*') {
            avanza(&L);
            avanza(&L);
            while (!(ver(&L, 0) == '*' && ver(&L, 1) == '/')) {
                if (!ver(&L, 0)) {
                    error_agregar(L.err, "léxico", linea, col, "/*", "comentario sin cerrar");
                    break;
                }
                avanza(&L);
            }
            if (ver(&L, 0) == '*') {
                avanza(&L);
                avanza(&L);
            }
            continue;
        }
        if (clase_id(c) == 0 || c == '_') {
            identificador(&L, linea, col);
            continue;
        }
        if ((c >= '0' && c <= '9') || c == '#' || (c == '.' && ver(&L, 1) >= '0' && ver(&L, 1) <= '9')) {
            numero(&L, linea, col);
            continue;
        }
        if (c == '"' || (c == '\xe2' && (unsigned char)ver(&L, 1) == 0x80)) {
            cadena(&L, linea, col);
            continue;
        }
        if (operador(&L, linea, col)) continue;
        char malo[2] = {(char)c, 0};
        avanza(&L);
        error_agregar(L.err, "léxico", linea, col, malo, "símbolo no reconocido: '%s'", malo);
    }
    push(&L, TK_EOF, "fin de archivo", L.linea, L.col);
}

void volcar_tokens(Resultado *r) {
    buf_add(&r->texto_tokens,
            "AFD identificador (acepta q2), número (q9 entero, q11 decimal, q4/q7 color #RGB o #RRGGBB), cadena (acepta q4)\n");
    for (int i = 0; i < r->tokens.n; i++) {
        Token *t = &r->tokens.v[i];
        if (t->tipo == TK_EOF) continue;
        if (t->tipo == TK_CADENA)
            buf_fmt(&r->texto_tokens, "%4d %3d:%-3d %-14s \"%s\"\n", t->id, t->linea, t->columna, token_nombre(t->tipo), t->lexema);
        else
            buf_fmt(&r->texto_tokens, "%4d %3d:%-3d %-14s %s\n", t->id, t->linea, t->columna, token_nombre(t->tipo), t->lexema);
    }
}
