#include "comun.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Parser recursivo descendente de la gramática del documento.
   Programa, si/sino, mientras, crear, acciones, asignación y atributo. */

typedef struct {
    Token *v;
    int n, i;
    Arena *arena;
    Errores *err;
    Nodo *arbol;
} Parser;

static Token *mira(Parser *p, int k) {
    int j = p->i + k;
    if (j >= p->n) return &p->v[p->n - 1];
    return &p->v[j];
}

static Token *ver(Parser *p) { return mira(p, 0); }

static Token *avanzar(Parser *p) {
    Token *t = ver(p);
    if (t->tipo != TK_EOF) p->i++;
    return t;
}

static void fallo(Parser *p, const char *msg) {
    Token *t = ver(p);
    error_agregar(p->err, "sintaxis", t->linea, t->columna, t->lexema, "%s", msg);
}

static Token *comer(Parser *p, TipoToken tipo) {
    Token *t = ver(p);
    if (t->tipo == tipo) return avanzar(p);
    error_agregar(p->err, "sintaxis", t->linea, t->columna, t->lexema,
                  "se esperaba %s y llegó '%s'", token_esperado(tipo), t->lexema);
    return NULL;
}

static void sincronizar(Parser *p) {
    while (ver(p)->tipo != TK_EOF && ver(p)->tipo != TK_RLLAVE) {
        if (ver(p)->tipo == TK_PUNTOCOMA) {
            avanzar(p);
            return;
        }
        avanzar(p);
    }
}

static Nodo *sentencia(Parser *p);
static Nodo *expresion(Parser *p);

static int es_comparacion(TipoToken t) {
    return t == TK_GT || t == TK_LT || t == TK_GE || t == TK_LE || t == TK_EQEQ || t == TK_NE;
}

static Nodo *primario(Parser *p) {
    Token *t = ver(p);
    if (t->tipo == TK_NUMERO || t->tipo == TK_COLOR || t->tipo == TK_CADENA) {
        avanzar(p);
        Nodo *n = nodo_nuevo(p->arena, ND_LIT, t->linea, t->columna);
        n->nombre = t->lexema;
        if (t->tipo == TK_COLOR) n->lit = LIT_COLOR;
        else if (t->tipo == TK_CADENA) n->lit = LIT_CADENA;
        else if (strchr(t->lexema, '.')) {
            n->lit = LIT_DEC;
            n->dval = atof(t->lexema);
        } else {
            n->lit = LIT_ENT;
            n->ival = atoll(t->lexema);
            n->dval = (double)n->ival;
        }
        if (n->lit == LIT_DEC) n->ival = (long long)n->dval;
        return n;
    }
    if (t->tipo == TK_IDENT) {
        avanzar(p);
        Nodo *n = nodo_nuevo(p->arena, ND_VAR, t->linea, t->columna);
        n->nombre = t->lexema;
        return n;
    }
    if (t->tipo == TK_LPAREN) {
        avanzar(p);
        Nodo *n = expresion(p);
        comer(p, TK_RPAREN);
        return n;
    }
    fallo(p, "se esperaba un valor");
    return NULL;
}

static Nodo *binaria(Parser *p, Nodo *(*mas)(Parser *), int (*op)(TipoToken)) {
    Nodo *iz = mas(p);
    if (!iz) return NULL;
    while (op(ver(p)->tipo)) {
        Token *t = avanzar(p);
        Nodo *de = mas(p);
        if (!de) return NULL;
        Nodo *n = nodo_nuevo(p->arena, ND_BIN, t->linea, t->columna);
        n->nombre = t->lexema;
        n->a = iz;
        n->b = de;
        iz = n;
    }
    return iz;
}

static int es_prod(TipoToken t) { return t == TK_STAR || t == TK_SLASH; }
static int es_suma(TipoToken t) { return t == TK_PLUS || t == TK_MINUS; }

static Nodo *termino(Parser *p) { return binaria(p, primario, es_prod); }
static Nodo *expresion(Parser *p) { return binaria(p, termino, es_suma); }

static int es_y(TipoToken t) { return t == TK_Y; }
static int es_o(TipoToken t) { return t == TK_O; }

static Nodo *comparacion(Parser *p) {
    Nodo *iz = expresion(p);
    if (!iz) return NULL;
    Token *op = ver(p);
    if (!es_comparacion(op->tipo)) {
        fallo(p, "se esperaba una comparación");
        return NULL;
    }
    avanzar(p);
    Nodo *de = expresion(p);
    if (!de) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_BIN, op->linea, op->columna);
    n->nombre = op->lexema;
    n->a = iz;
    n->b = de;
    return n;
}

static Nodo *conjuncion(Parser *p) { return binaria(p, comparacion, es_y); }

static Nodo *condicion(Parser *p) { return binaria(p, conjuncion, es_o); }

static Nodo *lista(Parser *p) {
    Nodo *primero = NULL, *ultimo = NULL;
    while (ver(p)->tipo != TK_EOF && ver(p)->tipo != TK_RLLAVE) {
        int antes = p->i;
        Nodo *s = sentencia(p);
        if (s) {
            if (!primero) primero = ultimo = s;
            else {
                ultimo->sig = s;
                ultimo = s;
            }
            continue;
        }
        sincronizar(p);
        if (p->i == antes) avanzar(p);
    }
    return primero;
}

static Nodo *bloque(Parser *p) {
    Token *t = ver(p);
    if (!comer(p, TK_LLLAVE)) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_BLOQUE, t->linea, t->columna);
    n->a = lista(p);
    comer(p, TK_RLLAVE);
    return n;
}

static Nodo *si(Parser *p) {
    Token *t = avanzar(p);
    if (!comer(p, TK_LPAREN)) return NULL;
    Nodo *cond = condicion(p);
    if (!cond || !comer(p, TK_RPAREN)) return NULL;
    Nodo *entonces = bloque(p);
    if (!entonces) return NULL;
    Nodo *sino = NULL;
    if (ver(p)->tipo == TK_SINO) {
        avanzar(p);
        sino = bloque(p);
        if (!sino) return NULL;
    }
    Nodo *n = nodo_nuevo(p->arena, ND_SI, t->linea, t->columna);
    n->a = cond;
    n->b = entonces;
    n->c = sino;
    return n;
}

static Nodo *mientras(Parser *p) {
    Token *t = avanzar(p);
    if (!comer(p, TK_LPAREN)) return NULL;
    Nodo *cond = condicion(p);
    if (!cond || !comer(p, TK_RPAREN)) return NULL;
    Nodo *cuerpo = bloque(p);
    if (!cuerpo) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_MIENTRAS, t->linea, t->columna);
    n->a = cond;
    n->b = cuerpo;
    return n;
}

static Nodo *crear(Parser *p) {
    Token *t = avanzar(p);
    Token *tipo = ver(p);
    if (tipo->tipo != TK_TIPO) {
        fallo(p, "se esperaba un tipo de objeto");
        return NULL;
    }
    avanzar(p);
    Token *id = comer(p, TK_IDENT);
    if (!id || !comer(p, TK_PUNTOCOMA)) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_CREAR, t->linea, t->columna);
    n->nombre = id->lexema;
    n->tipo_decl = tipo->lexema;
    return n;
}

static Nodo *accion_id(Parser *p, TipoNodo tipo) {
    Token *t = avanzar(p);
    Token *id = comer(p, TK_IDENT);
    if (!id || !comer(p, TK_PUNTOCOMA)) return NULL;
    Nodo *n = nodo_nuevo(p->arena, tipo, t->linea, t->columna);
    n->nombre = id->lexema;
    if (tipo == ND_REFLEJAR) n->tipo_decl = t->tipo == TK_REFLEJAR_H ? "h" : "v";
    return n;
}

static Nodo *mover(Parser *p) {
    Token *t = avanzar(p);
    Token *id = comer(p, TK_IDENT);
    if (!id || !comer(p, TK_LPAREN)) return NULL;
    Nodo *x = expresion(p);
    if (!x || !comer(p, TK_COMA)) return NULL;
    Nodo *y = expresion(p);
    if (!y || !comer(p, TK_RPAREN) || !comer(p, TK_PUNTOCOMA)) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_MOVER, t->linea, t->columna);
    n->nombre = id->lexema;
    n->a = x;
    n->b = y;
    return n;
}

static Nodo *rotar(Parser *p) {
    Token *t = avanzar(p);
    Token *id = comer(p, TK_IDENT);
    if (!id || !comer(p, TK_LPAREN)) return NULL;
    Nodo *g = expresion(p);
    if (!g || !comer(p, TK_RPAREN) || !comer(p, TK_PUNTOCOMA)) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_ROTAR, t->linea, t->columna);
    n->nombre = id->lexema;
    n->a = g;
    return n;
}

static Nodo *asignacion(Parser *p) {
    Token *id = avanzar(p);
    if (ver(p)->tipo == TK_PUNTO) {
        avanzar(p);
        Token *at = ver(p);
        if (at->tipo != TK_ATRIB) {
            fallo(p, "se esperaba un atributo");
            return NULL;
        }
        avanzar(p);
        if (!comer(p, TK_IGUAL)) return NULL;
        Nodo *e = expresion(p);
        if (!e || !comer(p, TK_PUNTOCOMA)) return NULL;
        Nodo *n = nodo_nuevo(p->arena, ND_ATRIB, id->linea, id->columna);
        n->nombre = id->lexema;
        n->tipo_decl = at->lexema;
        n->a = e;
        return n;
    }
    if (!comer(p, TK_IGUAL)) return NULL;
    Nodo *e = expresion(p);
    if (!e || !comer(p, TK_PUNTOCOMA)) return NULL;
    Nodo *n = nodo_nuevo(p->arena, ND_ASIG, id->linea, id->columna);
    n->nombre = id->lexema;
    n->a = e;
    return n;
}

static Nodo *sentencia(Parser *p) {
    switch (ver(p)->tipo) {
    case TK_SI: return si(p);
    case TK_MIENTRAS: return mientras(p);
    case TK_CREAR: return crear(p);
    case TK_OCULTAR: return accion_id(p, ND_OCULTAR);
    case TK_MOSTRAR: return accion_id(p, ND_MOSTRAR);
    case TK_REFLEJAR_H:
    case TK_REFLEJAR_V: return accion_id(p, ND_REFLEJAR);
    case TK_MOVER: return mover(p);
    case TK_ROTAR: return rotar(p);
    case TK_IDENT: return asignacion(p);
    default:
        fallo(p, "se esperaba una sentencia");
        return NULL;
    }
}

void parsear(Resultado *r) {
    if (!r->tokens.n) return;
    Parser p = {0};
    p.v = r->tokens.v;
    p.n = r->tokens.n;
    p.arena = &r->arena;
    p.err = &r->errores;
    Nodo *prog = nodo_nuevo(&r->arena, ND_PROGRAMA, 1, 1);
    prog->a = lista(&p);
    if (ver(&p)->tipo != TK_EOF)
        fallo(&p, "sobra texto al final del programa");
    r->arbol = prog;
}

static void indent(Buf *b, int nivel) {
    for (int i = 0; i < nivel; i++) buf_add(b, "  ");
}

static void uno(Buf *b, Nodo *n, int nivel);

static void lista_ast(Buf *b, Nodo *n, int nivel) {
    for (; n; n = n->sig) uno(b, n, nivel);
}

static void uno(Buf *b, Nodo *n, int nivel) {
    if (!n) return;
    indent(b, nivel);
    switch (n->tipo) {
    case ND_PROGRAMA: buf_add(b, "Programa\n"); lista_ast(b, n->a, nivel + 1); return;
    case ND_BLOQUE: buf_add(b, "Bloque\n"); lista_ast(b, n->a, nivel + 1); return;
    case ND_SI:
        buf_add(b, "Si\n");
        uno(b, n->a, nivel + 1);
        uno(b, n->b, nivel + 1);
        if (n->c) uno(b, n->c, nivel + 1);
        return;
    case ND_MIENTRAS:
        buf_add(b, "Mientras\n");
        uno(b, n->a, nivel + 1);
        uno(b, n->b, nivel + 1);
        return;
    case ND_CREAR: buf_fmt(b, "Crear %s %s\n", n->tipo_decl, n->nombre); return;
    case ND_OCULTAR: buf_fmt(b, "Ocultar %s\n", n->nombre); return;
    case ND_MOSTRAR: buf_fmt(b, "Mostrar %s\n", n->nombre); return;
    case ND_MOVER: buf_fmt(b, "Mover %s\n", n->nombre); uno(b, n->a, nivel + 1); uno(b, n->b, nivel + 1); return;
    case ND_ROTAR: buf_fmt(b, "Rotar %s\n", n->nombre); uno(b, n->a, nivel + 1); return;
    case ND_REFLEJAR: buf_fmt(b, "Reflejar %s %s\n", n->tipo_decl, n->nombre); return;
    case ND_ASIG: buf_fmt(b, "Asignacion %s\n", n->nombre); uno(b, n->a, nivel + 1); return;
    case ND_ATRIB: buf_fmt(b, "Atributo %s.%s\n", n->nombre, n->tipo_decl); uno(b, n->a, nivel + 1); return;
    case ND_BIN: buf_fmt(b, "Operacion %s\n", n->nombre); uno(b, n->a, nivel + 1); uno(b, n->b, nivel + 1); return;
    case ND_LIT:
        if (n->lit == LIT_CADENA) buf_fmt(b, "Cadena \"%s\"\n", n->nombre);
        else buf_fmt(b, "Valor %s\n", n->nombre);
        return;
    case ND_VAR: buf_fmt(b, "Identificador %s\n", n->nombre); return;
    }
}

void volcar_ast(Resultado *r) {
    if (r->arbol) uno(&r->texto_ast, r->arbol, 0);
}
