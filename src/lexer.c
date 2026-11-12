#include "comun.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Análisis léxico: el texto se parte en tokens. */

typedef struct {
    const char *src;
    size_t n, i;
    int linea, col;
    Arena *arena;
    Errores *err;
    ListaTok *out;
} Lexer;

static int ver(Lexer *L, int k) {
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
    t->tipo = tipo;
    t->lexema = arena_str(L->arena, lex);
    t->linea = linea;
    t->columna = col;
}

static TipoToken palabra(const char *s) {
    static const struct {
        const char *s;
        TipoToken t;
    } k[] = {
        {"lienzo", TK_LIENZO},     {"fondo", TK_FONDO},
        {"entero", TK_KW_ENTERO},  {"decimal", TK_KW_DECIMAL},
        {"cadena", TK_KW_CADENA},  {"color", TK_KW_COLOR},
        {"opacidad", TK_OPACIDAD}, {"grosor", TK_GROSOR},
        {"circulo", TK_CIRCULO},   {"rectangulo", TK_RECTANGULO},
        {"linea", TK_LINEA},       {"texto", TK_TEXTO},
        {"limpiar", TK_LIMPIAR},   {"dibujar", TK_DIBUJAR},
        {"mover", TK_MOVER},       {"si", TK_SI},
        {"sino", TK_SINO},         {"repetir", TK_REPETIR},
        {"desde", TK_DESDE},       {"hasta", TK_HASTA},
        {"mientras", TK_MIENTRAS}, {"animar", TK_ANIMAR},
        {"cos", TK_COS},           {"sen", TK_SEN},
        {"abs", TK_ABS},           {"aleatorio", TK_ALEATORIO},
        {"no", TK_NO},             {"verdadero", TK_VERDADERO},
        {"falso", TK_FALSO},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++)
        if (strcmp(s, k[i].s) == 0) return k[i].t;
    return TK_IDENT;
}

static int es_letra(int c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 128;
}

static int es_digito(int c) { return c >= '0' && c <= '9'; }

static int es_hex(int c) {
    return es_digito(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static void identificador(Lexer *L, int linea, int col) {
    char tmp[256];
    size_t n = 0;
    while (es_letra(ver(L, 0)) || es_digito(ver(L, 0))) {
        if (n + 1 < sizeof tmp) tmp[n++] = (char)avanza(L);
        else avanza(L);
    }
    tmp[n] = 0;
    push(L, palabra(tmp), tmp, linea, col);
}

static void numero(Lexer *L, int linea, int col) {
    char tmp[128];
    size_t n = 0;
    while (es_digito(ver(L, 0)) && n + 1 < sizeof tmp) tmp[n++] = (char)avanza(L);
    if (ver(L, 0) == '.' && es_digito(ver(L, 1))) {
        tmp[n++] = (char)avanza(L);
        while (es_digito(ver(L, 0)) && n + 1 < sizeof tmp) tmp[n++] = (char)avanza(L);
        tmp[n] = 0;
        push(L, TK_DECIMAL, tmp, linea, col);
        return;
    }
    tmp[n] = 0;
    push(L, TK_ENTERO, tmp, linea, col);
}

static void cadena(Lexer *L, int linea, int col) {
    avanza(L);
    Buf b;
    buf_init(&b);
    while (1) {
        int c = ver(L, 0);
        if (c == 0 || c == '\n') {
            error_agregar(L->err, "léxico", linea, col, "cadena sin cerrar");
            break;
        }
        if (c == '"') {
            avanza(L);
            break;
        }
        if (c == '\\') {
            avanza(L);
            int e = ver(L, 0);
            char out = 0;
            int ok = 1;
            if (e == 'n') out = '\n';
            else if (e == 't') out = '\t';
            else if (e == '"') out = '"';
            else if (e == '\\') out = '\\';
            else ok = 0;
            if (ok) {
                buf_addn(&b, &out, 1);
                if (e) avanza(L);
            } else {
                error_agregar(L->err, "léxico", L->linea, L->col, "escape desconocido");
                if (e && e != '\n') avanza(L);
            }
            continue;
        }
        char ch = (char)avanza(L);
        buf_addn(&b, &ch, 1);
    }
    push(L, TK_CADENA, b.data, linea, col);
    buf_free(&b);
}

static void color(Lexer *L, int linea, int col) {
    avanza(L);
    char hex[8];
    int n = 0;
    while (es_hex(ver(L, 0)) && n < 8) hex[n++] = (char)avanza(L);
    if (n != 3 && n != 6) {
        error_agregar(L->err, "léxico", linea, col, "el color se escribe #RGB o #RRGGBB");
        return;
    }
    char full[8];
    if (n == 3) {
        full[0] = hex[0]; full[1] = hex[0];
        full[2] = hex[1]; full[3] = hex[1];
        full[4] = hex[2]; full[5] = hex[2];
        full[6] = 0;
    } else {
        memcpy(full, hex, 6);
        full[6] = 0;
    }
    for (int i = 0; full[i]; i++) {
        if (full[i] >= 'A' && full[i] <= 'F') full[i] = (char)(full[i] - 'A' + 'a');
    }
    char lex[9];
    snprintf(lex, sizeof lex, "#%s", full);
    push(L, TK_COLOR, lex, linea, col);
}

static void simbolo(Lexer *L, int ch, int linea, int col) {
    int dos = ch * 256 + ver(L, 1);
    if (dos == '=' * 256 + '=') { avanza(L); avanza(L); push(L, TK_EQEQ, "==", linea, col); return; }
    if (dos == '!' * 256 + '=') { avanza(L); avanza(L); push(L, TK_NE, "!=", linea, col); return; }
    if (dos == '<' * 256 + '=') { avanza(L); avanza(L); push(L, TK_LE, "<=", linea, col); return; }
    if (dos == '>' * 256 + '=') { avanza(L); avanza(L); push(L, TK_GE, ">=", linea, col); return; }
    if (ch == '&') {
        if (ver(L, 1) == '&') {
            avanza(L); avanza(L); push(L, TK_Y, "&&", linea, col);
        } else {
            avanza(L);
            error_agregar(L->err, "léxico", linea, col, "se esperaba &&");
        }
        return;
    }
    if (ch == '|') {
        if (ver(L, 1) == '|') {
            avanza(L); avanza(L); push(L, TK_O, "||", linea, col);
        } else {
            avanza(L);
            error_agregar(L->err, "léxico", linea, col, "se esperaba ||");
        }
        return;
    }
    if (ch == '!') { avanza(L); push(L, TK_NOT, "!", linea, col); return; }
    TipoToken t = TK_EOF;
    const char *lex = NULL;
    switch (ch) {
    case '+': t = TK_PLUS; lex = "+"; break;
    case '-': t = TK_MINUS; lex = "-"; break;
    case '*': t = TK_STAR; lex = "*"; break;
    case '/': t = TK_SLASH; lex = "/"; break;
    case '%': t = TK_PERCENT; lex = "%"; break;
    case '=': t = TK_IGUAL; lex = "="; break;
    case '<': t = TK_LT; lex = "<"; break;
    case '>': t = TK_GT; lex = ">"; break;
    case '(': t = TK_LPAREN; lex = "("; break;
    case ')': t = TK_RPAREN; lex = ")"; break;
    case '{': t = TK_LLLAVE; lex = "{"; break;
    case '}': t = TK_RLLAVE; lex = "}"; break;
    case ',': t = TK_COMA; lex = ","; break;
    case ';': t = TK_PUNTOCOMA; lex = ";"; break;
    }
    if (lex) {
        avanza(L);
        push(L, t, lex, linea, col);
        return;
    }
    char malo[2] = {(char)ch, 0};
    avanza(L);
    error_agregar(L->err, "léxico", linea, col, "símbolo no reconocido: '%s'", malo);
}

void lexear(Resultado *r, const char *fuente) {
    Lexer L = {0};
    L.src = fuente ? fuente : "";
    L.n = strlen(L.src);
    L.linea = 1;
    L.col = 1;
    L.arena = &r->arena;
    L.err = &r->errores;
    L.out = &r->tokens;
    if (L.n >= 3 && (unsigned char)L.src[0] == 0xEF &&
        (unsigned char)L.src[1] == 0xBB && (unsigned char)L.src[2] == 0xBF)
        L.i = 3;
    while (L.i < L.n) {
        int c = ver(&L, 0);
        while (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            avanza(&L);
            c = ver(&L, 0);
        }
        if (L.i >= L.n) break;
        int linea = L.linea, col = L.col;
        c = ver(&L, 0);
        if (c == '/' && ver(&L, 1) == '/') {
            while (ver(&L, 0) && ver(&L, 0) != '\n') avanza(&L);
            continue;
        }
        if (c == '/' && ver(&L, 1) == '*') {
            avanza(&L);
            avanza(&L);
            while (!(ver(&L, 0) == '*' && ver(&L, 1) == '/')) {
                if (!ver(&L, 0)) {
                    error_agregar(L.err, "léxico", linea, col, "comentario sin cerrar");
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
        if (es_letra(c)) { identificador(&L, linea, col); continue; }
        if (es_digito(c)) { numero(&L, linea, col); continue; }
        if (c == '"') { cadena(&L, linea, col); continue; }
        if (c == '#') { color(&L, linea, col); continue; }
        simbolo(&L, c, linea, col);
    }
    push(&L, TK_EOF, "fin de archivo", L.linea, L.col);
}

void volcar_tokens(Resultado *r) {
    for (int i = 0; i < r->tokens.n; i++) {
        Token *t = &r->tokens.v[i];
        if (t->tipo == TK_EOF) continue;
        if (t->tipo == TK_CADENA)
            buf_fmt(&r->texto_tokens, "%3d:%-3d %-12s \"%s\"\n", t->linea, t->columna, token_nombre(t->tipo), t->lexema);
        else
            buf_fmt(&r->texto_tokens, "%3d:%-3d %-12s %s\n", t->linea, t->columna, token_nombre(t->tipo), t->lexema);
    }
}
