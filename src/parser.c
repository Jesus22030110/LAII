#include "comun.h"

#include <stdlib.h>
#include <string.h>

/*
 * Descenso recursivo. La gramática es LL(1).
 * `color` mira un token más: '(' pinta, un nombre declara.
 * Modo pánico (tema 3.6): se descarta hasta ';' o '}'.
 * Limpiar la bandera es el papel de yyerrok.
 * El límite es el de siempre: ese ';' puede ser el de la frase siguiente.
 */

typedef struct {
    Token *toks;
    int n, i;
    int panico;
    Arena *arena;
    Errores *err;
} Parser;

typedef struct {
    Nodo *primero;
    Nodo **cola;
} Lista;

static void lista_init(Lista *L) {
    L->primero = NULL;
    L->cola = &L->primero;
}

static void lista_add(Lista *L, Nodo *n) {
    if (!n) return;
    n->sig = NULL;
    *L->cola = n;
    L->cola = &n->sig;
}

static Token *mira(Parser *p, int k) {
    int j = p->i + k;
    if (j >= p->n) j = p->n - 1;
    return &p->toks[j];
}

static Token *ver(Parser *p) { return mira(p, 0); }

static Token *avanzar(Parser *p) {
    Token *t = ver(p);
    if (t->tipo != TK_EOF && p->i + 1 < p->n) p->i++;
    return t;
}

static void fallo(Parser *p, const char *msg) {
    if (p->panico) return;
    Token *t = ver(p);
    error_agregar(p->err, "sintaxis", t->linea, t->columna, "%s", msg);
    p->panico = 1;
}

static void fallo_fmt(Parser *p, const char *fmt, const char *a, const char *b) {
    if (p->panico) return;
    Token *t = ver(p);
    error_agregar(p->err, "sintaxis", t->linea, t->columna, fmt, a, b);
    p->panico = 1;
}

static Token *comer(Parser *p, TipoToken tipo) {
    if (p->panico) return NULL;
    if (ver(p)->tipo == tipo) return avanzar(p);
    fallo_fmt(p, "se esperaba %s y llegó '%s'", token_esperado(tipo), ver(p)->lexema);
    return NULL;
}

static void sincronizar(Parser *p) {
    while (ver(p)->tipo != TK_PUNTOCOMA && ver(p)->tipo != TK_RLLAVE && ver(p)->tipo != TK_EOF)
        p->i++;
    if (ver(p)->tipo == TK_PUNTOCOMA) p->i++;
    p->panico = 0;
}

static Nodo *sentencia(Parser *p);
static Nodo *bloque(Parser *p);
static Nodo *expresion(Parser *p);

static void una(Parser *p, Lista *dest, int conservar_llave) {
    int inicio = p->i;
    Nodo *n = sentencia(p);
    if (p->panico) sincronizar(p);
    else if (n) lista_add(dest, n);
    if (p->i != inicio) return;
    if (ver(p)->tipo == TK_EOF) return;
    if (conservar_llave && ver(p)->tipo == TK_RLLAVE) return;
    if (p->i + 1 < p->n) p->i++;
    p->panico = 0;
}

static Nodo *lit_entero(Parser *p, Token *t) {
    Nodo *n = nodo_nuevo(p->arena, ND_LIT, t->linea, t->columna);
    n->lit = LIT_ENT;
    n->ival = atoll(t->lexema);
    n->nombre = t->lexema;
    n->tipo_dato = "entero";
    return n;
}

static Nodo *lit_decimal(Parser *p, Token *t) {
    Nodo *n = nodo_nuevo(p->arena, ND_LIT, t->linea, t->columna);
    n->lit = LIT_DEC;
    n->dval = atof(t->lexema);
    n->nombre = t->lexema;
    n->tipo_dato = "decimal";
    return n;
}

static Nodo *llamada(Parser *p, Token *nombre) {
    comer(p, TK_LPAREN);
    Lista args;
    lista_init(&args);
    if (!p->panico && ver(p)->tipo != TK_RPAREN) {
        while (1) {
            Nodo *e = expresion(p);
            if (!e) {
                if (!p->panico) fallo(p, "se esperaba una expresión");
                return NULL;
            }
            lista_add(&args, e);
            if (ver(p)->tipo != TK_COMA) break;
            avanzar(p);
        }
    }
    comer(p, TK_RPAREN);
    if (p->panico) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_LLAMADA, nombre->linea, nombre->columna);
    n->nombre = nombre->lexema;
    n->a = args.primero;
    return n;
}

static Nodo *unario(Parser *p);

static Nodo *primario(Parser *p) {
    if (p->panico) return NULL;
    Token *t = ver(p);
    if (t->tipo == TK_ENTERO) { avanzar(p); return lit_entero(p, t); }
    if (t->tipo == TK_DECIMAL) { avanzar(p); return lit_decimal(p, t); }
    if (t->tipo == TK_CADENA) {
        avanzar(p);
        Nodo *n = nodo_nuevo(p->arena, ND_LIT, t->linea, t->columna);
        n->lit = LIT_CADENA;
        n->nombre = t->lexema;
        n->tipo_dato = "cadena";
        return n;
    }
    if (t->tipo == TK_COLOR) {
        avanzar(p);
        Nodo *n = nodo_nuevo(p->arena, ND_LIT, t->linea, t->columna);
        n->lit = LIT_COLOR;
        n->nombre = t->lexema;
        n->tipo_dato = "color";
        return n;
    }
    if (t->tipo == TK_VERDADERO || t->tipo == TK_FALSO) {
        avanzar(p);
        Nodo *n = nodo_nuevo(p->arena, ND_LIT, t->linea, t->columna);
        n->lit = LIT_BOOL;
        n->ival = t->tipo == TK_VERDADERO;
        n->nombre = t->lexema;
        n->tipo_dato = "booleano";
        return n;
    }
    if (t->tipo == TK_COS || t->tipo == TK_SEN || t->tipo == TK_ABS || t->tipo == TK_ALEATORIO) {
        avanzar(p);
        if (ver(p)->tipo != TK_LPAREN) {
            error_agregar(p->err, "sintaxis", t->linea, t->columna, "se esperaba '(' después de %s", t->lexema);
            p->panico = 1;
            return NULL;
        }
        return llamada(p, t);
    }
    if (t->tipo == TK_IDENT) {
        avanzar(p);
        if (ver(p)->tipo == TK_LPAREN) return llamada(p, t);
        Nodo *n = nodo_nuevo(p->arena, ND_VAR, t->linea, t->columna);
        n->nombre = t->lexema;
        return n;
    }
    if (t->tipo == TK_LPAREN) {
        avanzar(p);
        Nodo *e = expresion(p);
        comer(p, TK_RPAREN);
        if (p->panico) return NULL;
        return e;
    }
    fallo_fmt(p, "se esperaba una expresión y llegó '%s'", ver(p)->lexema, "");
    return NULL;
}

static Nodo *unario(Parser *p) {
    if (p->panico) return NULL;
    if (ver(p)->tipo == TK_MINUS || ver(p)->tipo == TK_NO || ver(p)->tipo == TK_NOT) {
        Token *t = avanzar(p);
        Nodo *e = unario(p);
        if (!e || p->panico) return NULL;
        Nodo *n = nodo_nuevo(p->arena, ND_UNARIA, t->linea, t->columna);
        n->nombre = (t->tipo == TK_MINUS) ? "-" : "no";
        n->a = e;
        return n;
    }
    return primario(p);
}

static int es_uno(TipoToken t, const TipoToken *ops, int n) {
    for (int i = 0; i < n; i++)
        if (t == ops[i]) return 1;
    return 0;
}

static Nodo *binarias(Parser *p, Nodo *(*metodo)(Parser *), const TipoToken *ops, int nops) {
    Nodo *n = metodo(p);
    while (n && !p->panico) {
        TipoToken t = ver(p)->tipo;
        if (!es_uno(t, ops, nops)) break;
        Token *op = avanzar(p);
        Nodo *der = metodo(p);
        if (!der || p->panico) return NULL;
        Nodo *bin = nodo_nuevo(p->arena, ND_BIN, op->linea, op->columna);
        bin->nombre = op->lexema;
        bin->a = n;
        bin->b = der;
        n = bin;
    }
    return n;
}

static Nodo *termino(Parser *p) {
    TipoToken ops[] = {TK_STAR, TK_SLASH, TK_PERCENT};
    return binarias(p, unario, ops, 3);
}
static Nodo *suma(Parser *p) {
    TipoToken ops[] = {TK_PLUS, TK_MINUS};
    return binarias(p, termino, ops, 2);
}
static Nodo *comparacion(Parser *p) {
    Nodo *n = suma(p);
    while (n && !p->panico) {
        TipoToken t = ver(p)->tipo;
        if (t != TK_LT && t != TK_GT && t != TK_LE && t != TK_GE) break;
        Token *op = avanzar(p);
        Nodo *der = suma(p);
        if (!der || p->panico) return NULL;
        Nodo *bin = nodo_nuevo(p->arena, ND_BIN, op->linea, op->columna);
        bin->nombre = op->lexema;
        bin->a = n;
        bin->b = der;
        n = bin;
    }
    return n;
}
static Nodo *igualdad(Parser *p) {
    Nodo *n = comparacion(p);
    while (n && !p->panico) {
        TipoToken t = ver(p)->tipo;
        if (t != TK_EQEQ && t != TK_NE) break;
        Token *op = avanzar(p);
        Nodo *der = comparacion(p);
        if (!der || p->panico) return NULL;
        Nodo *bin = nodo_nuevo(p->arena, ND_BIN, op->linea, op->columna);
        bin->nombre = op->lexema;
        bin->a = n;
        bin->b = der;
        n = bin;
    }
    return n;
}
static Nodo *conjuncion(Parser *p) {
    TipoToken ops[] = {TK_Y};
    return binarias(p, igualdad, ops, 1);
}
static Nodo *disyuncion(Parser *p) {
    TipoToken ops[] = {TK_O};
    return binarias(p, conjuncion, ops, 1);
}

static Nodo *expresion(Parser *p) {
    if (p->panico) return NULL;
    return disyuncion(p);
}

static int tomar_args(Parser *p, int n, Nodo **out) {
    *out = NULL;
    comer(p, TK_LPAREN);
    Lista L;
    lista_init(&L);
    for (int i = 0; i < n; i++) {
        if (p->panico) return 0;
        if (i) comer(p, TK_COMA);
        if (p->panico) return 0;
        Nodo *e = expresion(p);
        if (!e) {
            if (!p->panico) fallo(p, "se esperaba una expresión");
            return 0;
        }
        lista_add(&L, e);
    }
    comer(p, TK_RPAREN);
    comer(p, TK_PUNTOCOMA);
    if (p->panico) return 0;
    *out = L.primero;
    return 1;
}

static Nodo *declaracion(Parser *p) {
    Token *tipo = avanzar(p);
    Token *nombre = comer(p, TK_IDENT);
    comer(p, TK_IGUAL);
    Nodo *expr = expresion(p);
    comer(p, TK_PUNTOCOMA);
    if (p->panico || !nombre || !expr) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_DECL, tipo->linea, tipo->columna);
    n->tipo_decl = tipo->lexema;
    n->nombre = nombre->lexema;
    n->a = expr;
    return n;
}

static Nodo *asignacion(Parser *p) {
    Token *nombre = avanzar(p);
    comer(p, TK_IGUAL);
    Nodo *expr = expresion(p);
    comer(p, TK_PUNTOCOMA);
    if (p->panico || !expr) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_ASIG, nombre->linea, nombre->columna);
    n->nombre = nombre->lexema;
    n->a = expr;
    return n;
}

static Nodo *cmd1(Parser *p, TipoNodo tipo) {
    Token *t = avanzar(p);
    Nodo *args = NULL;
    if (!tomar_args(p, 1, &args)) return NULL;
    Nodo *n = nodo_nuevo(p->arena, tipo, t->linea, t->columna);
    n->a = args;
    args->sig = NULL;
    return n;
}

static Nodo *sentencia(Parser *p) {
    if (p->panico || ver(p)->tipo == TK_EOF) return NULL;
    if (ver(p)->tipo == TK_PUNTOCOMA) {
        avanzar(p);
        return NULL;
    }
    if (ver(p)->tipo == TK_DIBUJAR) {
        avanzar(p);
        TipoToken t = ver(p)->tipo;
        if (t != TK_CIRCULO && t != TK_RECTANGULO && t != TK_LINEA && t != TK_TEXTO) {
            fallo(p, "después de 'dibujar' va circulo, rectangulo, linea o texto");
            return NULL;
        }
    }
    TipoToken t = ver(p)->tipo;
    if (t == TK_KW_ENTERO || t == TK_KW_DECIMAL || t == TK_KW_CADENA) return declaracion(p);
    if (t == TK_KW_COLOR) {
        if (mira(p, 1)->tipo == TK_LPAREN) return cmd1(p, ND_PCOLOR);
        return declaracion(p);
    }
    if (t == TK_LIENZO) {
        Token *tok = avanzar(p);
        Nodo *args = NULL;
        if (!tomar_args(p, 2, &args)) return NULL;
        Nodo *n = nodo_nuevo(p->arena, ND_LIENZO, tok->linea, tok->columna);
        n->a = args;
        n->b = args->sig;
        n->a->sig = NULL;
        n->b->sig = NULL;
        return n;
    }
    if (t == TK_FONDO) return cmd1(p, ND_FONDO);
    if (t == TK_OPACIDAD) return cmd1(p, ND_OPACIDAD);
    if (t == TK_GROSOR) return cmd1(p, ND_GROSOR);
    if (t == TK_MOVER) {
        Token *tok = avanzar(p);
        Nodo *args = NULL;
        if (!tomar_args(p, 2, &args)) return NULL;
        Nodo *n = nodo_nuevo(p->arena, ND_MOVER, tok->linea, tok->columna);
        n->a = args;
        n->b = args->sig;
        n->a->sig = NULL;
        n->b->sig = NULL;
        return n;
    }
    if (t == TK_LIMPIAR) {
        Token *tok = avanzar(p);
        Nodo *args = NULL;
        if (!tomar_args(p, 0, &args)) return NULL;
        return nodo_nuevo(p->arena, ND_LIMPIAR, tok->linea, tok->columna);
    }
    if (t == TK_CIRCULO) {
        Token *tok = avanzar(p);
        Nodo *args = NULL;
        if (!tomar_args(p, 3, &args)) return NULL;
        Nodo *n = nodo_nuevo(p->arena, ND_CIRCULO, tok->linea, tok->columna);
        n->a = args;
        n->b = args->sig;
        n->c = n->b->sig;
        n->a->sig = n->b->sig = n->c->sig = NULL;
        return n;
    }
    if (t == TK_RECTANGULO || t == TK_LINEA || t == TK_TEXTO) {
        TipoNodo tipo = t == TK_RECTANGULO ? ND_RECT : t == TK_LINEA ? ND_LINEA : ND_TEXTO;
        Token *tok = avanzar(p);
        Nodo *args = NULL;
        if (!tomar_args(p, 4, &args)) return NULL;
        Nodo *n = nodo_nuevo(p->arena, tipo, tok->linea, tok->columna);
        n->a = args;
        n->b = args->sig;
        n->c = n->b->sig;
        n->d = n->c->sig;
        n->a->sig = n->b->sig = n->c->sig = n->d->sig = NULL;
        return n;
    }
    if (t == TK_SI) {
        Token *tok = avanzar(p);
        comer(p, TK_LPAREN);
        Nodo *cond = expresion(p);
        comer(p, TK_RPAREN);
        if (p->panico || !cond) return NULL;
        if (ver(p)->tipo != TK_LLLAVE) {
            fallo(p, "se esperaba '{' para abrir el si");
            return NULL;
        }
        Nodo *entonces = bloque(p);
        if (!entonces || p->panico) return NULL;
        Nodo *sino = NULL;
        if (ver(p)->tipo == TK_SINO) {
            avanzar(p);
            if (ver(p)->tipo != TK_LLLAVE) {
                fallo(p, "se esperaba '{' después de sino");
                return NULL;
            }
            sino = bloque(p);
            if (!sino || p->panico) return NULL;
        }
        Nodo *n = nodo_nuevo(p->arena, ND_SI, tok->linea, tok->columna);
        n->a = cond;
        n->b = entonces;
        n->c = sino;
        return n;
    }
    if (t == TK_REPETIR) {
        Token *tok = avanzar(p);
        Token *nombre = comer(p, TK_IDENT);
        comer(p, TK_DESDE);
        Nodo *ini = expresion(p);
        comer(p, TK_HASTA);
        Nodo *fin = expresion(p);
        if (p->panico || !nombre || !ini || !fin) return NULL;
        if (ver(p)->tipo != TK_LLLAVE) {
            fallo(p, "se esperaba '{' para abrir el repetir");
            return NULL;
        }
        Nodo *cuerpo = bloque(p);
        if (!cuerpo || p->panico) return NULL;
        Nodo *n = nodo_nuevo(p->arena, ND_REPETIR, tok->linea, tok->columna);
        n->nombre = nombre->lexema;
        n->a = ini;
        n->b = fin;
        n->c = cuerpo;
        return n;
    }
    if (t == TK_MIENTRAS) {
        Token *tok = avanzar(p);
        comer(p, TK_LPAREN);
        Nodo *cond = expresion(p);
        comer(p, TK_RPAREN);
        if (p->panico || !cond) return NULL;
        if (ver(p)->tipo != TK_LLLAVE) {
            fallo(p, "se esperaba '{' para abrir el mientras");
            return NULL;
        }
        Nodo *cuerpo = bloque(p);
        if (!cuerpo || p->panico) return NULL;
        Nodo *n = nodo_nuevo(p->arena, ND_MIENTRAS, tok->linea, tok->columna);
        n->a = cond;
        n->b = cuerpo;
        return n;
    }
    if (t == TK_ANIMAR) {
        Token *tok = avanzar(p);
        if (ver(p)->tipo != TK_LLLAVE) {
            fallo(p, "se esperaba '{' para abrir animar");
            return NULL;
        }
        Nodo *cuerpo = bloque(p);
        if (!cuerpo || p->panico) return NULL;
        Nodo *n = nodo_nuevo(p->arena, ND_ANIMAR, tok->linea, tok->columna);
        n->a = cuerpo;
        return n;
    }
    if (t == TK_IDENT) return asignacion(p);
    fallo_fmt(p, "instrucción no reconocida: '%s'", ver(p)->lexema, "");
    return NULL;
}

static Nodo *bloque(Parser *p) {
    Token *tok = comer(p, TK_LLLAVE);
    if (!tok) return NULL;
    int linea = tok->linea, col = tok->columna;
    Lista L;
    lista_init(&L);
    while (ver(p)->tipo != TK_RLLAVE && ver(p)->tipo != TK_EOF) {
        int inicio = p->i;
        una(p, &L, 1);
        if (p->i == inicio) break;
    }
    if (ver(p)->tipo != TK_RLLAVE) {
        fallo(p, "se esperaba '}' para cerrar el bloque");
        return NULL;
    }
    avanzar(p);
    if (p->panico) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_BLOQUE, linea, col);
    n->a = L.primero;
    return n;
}

void parsear(Resultado *r) {
    if (r->tokens.n == 0) return;
    Parser p = {0};
    p.toks = r->tokens.v;
    p.n = r->tokens.n;
    p.arena = &r->arena;
    p.err = &r->errores;
    Lista L;
    lista_init(&L);
    while (ver(&p)->tipo != TK_EOF) {
        int inicio = p.i;
        una(&p, &L, 0);
        if (p.i == inicio) break;
    }
    Nodo *prog = nodo_nuevo(&r->arena, ND_PROGRAMA, 1, 1);
    prog->a = L.primero;
    r->arbol = prog;
}

static const char *nombre_nodo(TipoNodo t) {
    switch (t) {
    case ND_PROGRAMA: return "Programa";
    case ND_BLOQUE: return "Bloque";
    case ND_DECL: return "Declaracion";
    case ND_ASIG: return "Asignacion";
    case ND_LIENZO: return "Lienzo";
    case ND_FONDO: return "Fondo";
    case ND_PCOLOR: return "PonerColor";
    case ND_OPACIDAD: return "Opacidad";
    case ND_GROSOR: return "Grosor";
    case ND_MOVER: return "Mover";
    case ND_LIMPIAR: return "Limpiar";
    case ND_CIRCULO: return "Circulo";
    case ND_RECT: return "Rectangulo";
    case ND_LINEA: return "Linea";
    case ND_TEXTO: return "Texto";
    case ND_SI: return "Si";
    case ND_REPETIR: return "Repetir";
    case ND_MIENTRAS: return "Mientras";
    case ND_ANIMAR: return "Animar";
    case ND_LIT: return "Literal";
    case ND_VAR: return "Variable";
    case ND_BIN: return "Binaria";
    case ND_UNARIA: return "Unaria";
    case ND_LLAMADA: return "Llamada";
    }
    return "?";
}

static void ast_uno(Buf *b, Nodo *n, int nivel);

static void ast_lista(Buf *b, Nodo *n, int nivel) {
    for (; n; n = n->sig) ast_uno(b, n, nivel);
}

static void ast_uno(Buf *b, Nodo *n, int nivel) {
    if (!n) return;
    for (int i = 0; i < nivel; i++) buf_add(b, "  ");
    buf_fmt(b, "%s @%d", nombre_nodo(n->tipo), n->linea);
    if (n->tipo == ND_DECL)
        buf_fmt(b, "(tipo_decl='%s', nombre='%s')", n->tipo_decl, n->nombre);
    else if (n->tipo == ND_ASIG || n->tipo == ND_REPETIR)
        buf_fmt(b, "(nombre='%s')", n->nombre);
    else if (n->tipo == ND_LIT) {
        if (n->lit == LIT_ENT) buf_fmt(b, "(valor=%lld, tipo=%s)", n->ival, n->tipo_dato);
        else if (n->lit == LIT_DEC) buf_fmt(b, "(valor=%s, tipo=%s)", n->nombre, n->tipo_dato);
        else if (n->lit == LIT_BOOL) buf_fmt(b, "(valor=%s, tipo=%s)", n->ival ? "verdadero" : "falso", n->tipo_dato);
        else buf_fmt(b, "(valor='%s', tipo=%s)", n->nombre, n->tipo_dato);
    } else if (n->tipo == ND_VAR) {
        buf_fmt(b, "(nombre='%s'", n->nombre);
        if (n->tipo_dato) buf_fmt(b, ", tipo=%s", n->tipo_dato);
        buf_add(b, ")");
    } else if (n->tipo == ND_BIN || n->tipo == ND_UNARIA || n->tipo == ND_LLAMADA) {
        buf_fmt(b, "(op='%s'", n->tipo == ND_LLAMADA ? "llamada" : n->nombre);
        if (n->tipo == ND_LLAMADA) buf_fmt(b, ", nombre='%s'", n->nombre);
        if (n->tipo_dato) buf_fmt(b, ", tipo=%s", n->tipo_dato);
        buf_add(b, ")");
    }
    buf_add(b, "\n");
    if (n->tipo == ND_PROGRAMA || n->tipo == ND_BLOQUE) {
        ast_lista(b, n->a, nivel + 1);
        return;
    }
    if (n->tipo == ND_LLAMADA) {
        ast_lista(b, n->a, nivel + 1);
        return;
    }
    if (n->a) ast_uno(b, n->a, nivel + 1);
    if (n->b) ast_uno(b, n->b, nivel + 1);
    if (n->c) ast_uno(b, n->c, nivel + 1);
    if (n->d) ast_uno(b, n->d, nivel + 1);
}

void volcar_ast(Resultado *r) {
    if (r->arbol) ast_uno(&r->texto_ast, r->arbol, 0);
}
