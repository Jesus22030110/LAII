#include "comun.h"
#include "simbolos.h"

#include <stdio.h>
#include <string.h>

/* Semántica: un nombre se declara con crear o con una asignación.
   Los atributos dependen del tipo de objeto. La tabla queda plana. */

typedef struct {
    Resultado *r;
} Sem;

static void err(Sem *s, Nodo *n, const char *tok, const char *msg) {
    int linea = n ? n->linea : 1;
    int col = n ? n->columna : 1;
    error_agregar(&s->r->errores, "semántico", linea, col, tok, "%s", msg);
}

static int es_objeto(const char *tipo) {
    return tipo && (!strcmp(tipo, "circulo") || !strcmp(tipo, "rectangulo") ||
                    !strcmp(tipo, "cuadrado") || !strcmp(tipo, "linea") ||
                    !strcmp(tipo, "texto") || !strcmp(tipo, "triangulo") ||
                    !strcmp(tipo, "poligono"));
}

static int atributo_vale(const char *tipo, const char *attr) {
    if (!strcmp(attr, "x") || !strcmp(attr, "y") || !strcmp(attr, "color_fondo") ||
        !strcmp(attr, "color_borde") || !strcmp(attr, "grosor_borde") || !strcmp(attr, "mensaje"))
        return 1;
    if (!strcmp(tipo, "circulo")) return !strcmp(attr, "radio");
    if (!strcmp(tipo, "rectangulo") || !strcmp(tipo, "cuadrado"))
        return !strcmp(attr, "ancho") || !strcmp(attr, "alto");
    if (!strcmp(tipo, "linea")) return !strcmp(attr, "fin_x") || !strcmp(attr, "fin_y");
    if (!strcmp(tipo, "texto"))
        return !strcmp(attr, "mensaje") || !strcmp(attr, "ancho") || !strcmp(attr, "alto");
    if (!strcmp(tipo, "triangulo")) return !strcmp(attr, "base") || !strcmp(attr, "altura");
    if (!strcmp(tipo, "poligono"))
        return !strcmp(attr, "numero_lados") || !strcmp(attr, "ancho") || !strcmp(attr, "alto");
    return 0;
}

static const char *tipo_atributo(const char *attr) {
    if (!strcmp(attr, "mensaje")) return "cadena";
    if (!strcmp(attr, "color_fondo") || !strcmp(attr, "color_borde")) return "color";
    return "numero";
}

static const char *tipo_lit(Nodo *n) {
    if (n->lit == LIT_CADENA) return "cadena";
    if (n->lit == LIT_COLOR) return "color";
    return "numero";
}

static void poner_valor(Simbolo *s, Nodo *e) {
    if (e && e->tipo == ND_LIT)
        snprintf(s->valor, sizeof s->valor, "%s", e->nombre);
    else
        snprintf(s->valor, sizeof s->valor, "expresion");
}

static const char *visitar_expr(Sem *s, Nodo *n);

static void visitar(Sem *s, Nodo *n);

static const char *visitar_expr(Sem *s, Nodo *n) {
    if (!n) return NULL;
    if (n->tipo == ND_LIT) return tipo_lit(n);
    if (n->tipo == ND_VAR) {
        Simbolo *sim = tabla_buscar(&s->r->tabla, n->nombre);
        if (!sim || !sim->tipo[0]) {
            err(s, n, n->nombre, "no está declarada");
            return NULL;
        }
        if (es_objeto(sim->tipo)) {
            err(s, n, n->nombre, "un objeto no es un valor");
            return NULL;
        }
        return sim->tipo;
    }
    if (n->tipo == ND_BIN) {
        const char *iz = visitar_expr(s, n->a);
        const char *de = visitar_expr(s, n->b);
        if (iz && strcmp(iz, "numero")) err(s, n->a, n->nombre, "se esperaba un número");
        if (de && strcmp(de, "numero")) err(s, n->b, n->nombre, "se esperaba un número");
        if (n->nombre && n->nombre[0] == '/' && n->b && n->b->tipo == ND_LIT &&
            n->b->lit != LIT_CADENA && n->b->lit != LIT_COLOR && n->b->dval == 0)
            err(s, n, "/", "división entre cero");
        return "numero";
    }
    return NULL;
}

static int expr_es(Sem *s, Nodo *e, const char *esperado, const char *tok) {
    const char *t = visitar_expr(s, e);
    if (t && strcmp(t, esperado)) {
        char msg[80];
        snprintf(msg, sizeof msg, "se esperaba %s", esperado);
        err(s, e, tok, msg);
        return 0;
    }
    return t != NULL;
}

static Simbolo *objeto(Sem *s, Nodo *n, const char *nombre) {
    Simbolo *sim = tabla_buscar(&s->r->tabla, nombre);
    if (!sim || !es_objeto(sim->tipo)) {
        err(s, n, nombre, "no es un objeto");
        return NULL;
    }
    return sim;
}

static void visitar(Sem *s, Nodo *n) {
    for (; n; n = n->sig) {
        switch (n->tipo) {
        case ND_PROGRAMA:
        case ND_BLOQUE:
            visitar(s, n->a);
            break;
        case ND_SI:
            visitar_expr(s, n->a);
            if (n->b) visitar(s, n->b);
            if (n->c) visitar(s, n->c);
            break;
        case ND_MIENTRAS:
            visitar_expr(s, n->a);
            if (n->b) visitar(s, n->b);
            break;
        case ND_CREAR: {
            Simbolo *sim = tabla_buscar(&s->r->tabla, n->nombre);
            if (sim && sim->tipo[0]) {
                err(s, n, n->nombre, "ya está declarada");
                break;
            }
            if (!sim) tabla_poner(&s->r->tabla, &s->r->arena, n->nombre, n->linea);
            sim = tabla_buscar(&s->r->tabla, n->nombre);
            if (!sim) break;
            snprintf(sim->tipo, sizeof sim->tipo, "%s", n->tipo_decl);
            snprintf(sim->valor, sizeof sim->valor, "visible");
            break;
        }
        case ND_OCULTAR: {
            Simbolo *sim = objeto(s, n, n->nombre);
            if (sim) snprintf(sim->valor, sizeof sim->valor, "oculto");
            break;
        }
        case ND_MOSTRAR: {
            Simbolo *sim = objeto(s, n, n->nombre);
            if (sim) snprintf(sim->valor, sizeof sim->valor, "visible");
            break;
        }
        case ND_MOVER:
            if (objeto(s, n, n->nombre)) {
                expr_es(s, n->a, "numero", "x");
                expr_es(s, n->b, "numero", "y");
            }
            break;
        case ND_ROTAR:
            if (objeto(s, n, n->nombre)) expr_es(s, n->a, "numero", "rotar");
            break;
        case ND_REFLEJAR:
            objeto(s, n, n->nombre);
            break;
        case ND_ASIG: {
            const char *t = visitar_expr(s, n->a);
            Simbolo *sim = tabla_buscar(&s->r->tabla, n->nombre);
            if (sim && es_objeto(sim->tipo)) {
                err(s, n, n->nombre, "no se asigna un objeto con =");
                break;
            }
            if (!t) break;
            if (!sim) tabla_poner(&s->r->tabla, &s->r->arena, n->nombre, n->linea);
            sim = tabla_buscar(&s->r->tabla, n->nombre);
            if (!sim) break;
            if (sim->tipo[0] && strcmp(sim->tipo, t)) {
                err(s, n, n->nombre, "el tipo no coincide");
                break;
            }
            snprintf(sim->tipo, sizeof sim->tipo, "%s", t);
            poner_valor(sim, n->a);
            break;
        }
        case ND_ATRIB: {
            Simbolo *sim = objeto(s, n, n->nombre);
            if (!sim) break;
            if (!atributo_vale(sim->tipo, n->tipo_decl)) {
                char msg[96];
                snprintf(msg, sizeof msg, "%s no es atributo de %s", n->tipo_decl, sim->tipo);
                err(s, n, n->tipo_decl, msg);
                break;
            }
            expr_es(s, n->a, tipo_atributo(n->tipo_decl), n->tipo_decl);
            break;
        }
        default:
            break;
        }
    }
}

void analizar(Resultado *r) {
    Sem s = {r};
    if (r->arbol) visitar(&s, r->arbol);
    tabla_volcar(&r->tabla, &r->texto_simbolos);
}
