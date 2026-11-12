#include "fases.h"
#include "intermedio.h"
#include "simbolos.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* Tipos, ámbitos y rangos. Si un operando ya falló, el padre no agrega otro error. */

#define TOPE_LIENZO 2000

typedef struct {
    Resultado *r;
    Tabla tab;
    int profundidad;
    int en_animar;
    int hay_animar;
    int hay_mover;
    int lienzo_ok;
    long long ancho, alto;
    int n_lienzo;
} Sem;

static void err(Sem *s, Nodo *n, const char *fmt, ...) {
    int linea = n ? n->linea : 1;
    int col = n ? n->columna : 1;
    char msg[240];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    error_agregar(&s->r->errores, "semántico", linea, col, "%s", msg);
}

static int hay_mover_en(Nodo *n) {
    for (; n; n = n->sig) {
        if (n->tipo == ND_MOVER) return 1;
        if (hay_mover_en(n->a) || hay_mover_en(n->b) || hay_mover_en(n->c) || hay_mover_en(n->d))
            return 1;
    }
    return 0;
}

static int es_num_tipo(const char *t) {
    return t && (strcmp(t, "entero") == 0 || strcmp(t, "decimal") == 0);
}

static void fmt_val(char *dst, size_t n, Valor v) {
    if (v.c == V_ENT) snprintf(dst, n, "%lld", v.ent);
    else if (v.c == V_DEC) snprintf(dst, n, "%.4g", v.dec);
    else snprintf(dst, n, "?");
}

static int medida_ok(Sem *s, Nodo *e) {
    Valor v = evaluar(&s->r->arena, e);
    return v.c == V_ENT && v.ent >= 1 && v.ent <= TOPE_LIENZO;
}

static const char *visitar_expr(Sem *s, Nodo *n);
static const char *visitar_bin(Sem *s, Nodo *n);
static const char *visitar_llamada(Sem *s, Nodo *n);

static void compatible(Sem *s, const char *dest, const char *orig, Nodo *nodo, const char *ctx) {
    if (!dest || !orig) return;
    if (strcmp(dest, orig) == 0) return;
    if (strcmp(dest, "decimal") == 0 && strcmp(orig, "entero") == 0) return;
    err(s, nodo, "%s: no se puede usar %s donde se espera %s", ctx, orig, dest);
}

static void declarar(Sem *s, char *nombre, char *tipo, int linea, Nodo *nodo) {
    if (strcmp(nombre, "PI") == 0 || strcmp(nombre, "tiempo") == 0) {
        err(s, nodo, "el nombre '%s' está reservado", nombre);
        return;
    }
    Info *prev = NULL;
    int rc = tabla_insertar(&s->tab, nombre, tipo, linea, 0, &prev);
    if (rc == 0) return;
    if (rc < 0) {
        err(s, nodo, "demasiados nombres en este ámbito");
        return;
    }
    if (prev && prev->reservado)
        err(s, nodo, "el nombre '%s' está reservado", nombre);
    else if (prev)
        err(s, nodo, "'%s' ya está declarada en este ámbito (línea %d)", nombre, prev->linea);
}

static const char *visitar_expr(Sem *s, Nodo *n) {
    if (!n) return NULL;
    if (n->tipo == ND_LIT) return n->tipo_dato;
    if (n->tipo == ND_VAR) {
        Info *info = tabla_buscar(&s->tab, n->nombre);
        if (!info) {
            err(s, n, "'%s' no está declarada", n->nombre);
            return NULL;
        }
        if (strcmp(n->nombre, "tiempo") == 0 && !s->en_animar)
            err(s, n, "'tiempo' solo se puede usar dentro de animar");
        n->tipo_dato = info->tipo;
        return info->tipo;
    }
    if (n->tipo == ND_UNARIA) {
        const char *t = visitar_expr(s, n->a);
        if (!t) return NULL;
        if (strcmp(n->nombre, "-") == 0) {
            if (!es_num_tipo(t)) {
                err(s, n, "el menos unario no aplica a %s", t);
                return NULL;
            }
            n->tipo_dato = (char *)t;
            return t;
        }
        if (strcmp(t, "booleano") != 0) {
            err(s, n, "'no' espera un booleano y llegó %s", t);
            return NULL;
        }
        n->tipo_dato = "booleano";
        return n->tipo_dato;
    }
    if (n->tipo == ND_LLAMADA) return visitar_llamada(s, n);
    if (n->tipo == ND_BIN) return visitar_bin(s, n);
    return NULL;
}

static const char *tipo_op(const char *op, const char *t1, const char *t2) {
    if (strcmp(op, "+") == 0 && strcmp(t1, "cadena") == 0 && strcmp(t2, "cadena") == 0)
        return "cadena";
    if (strcmp(op, "&&") == 0 || strcmp(op, "||") == 0) {
        if (strcmp(t1, "booleano") == 0 && strcmp(t2, "booleano") == 0) return "booleano";
        return NULL;
    }
    if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0) {
        if (strcmp(t1, t2) == 0) return "booleano";
        if (es_num_tipo(t1) && es_num_tipo(t2)) return "booleano";
        return NULL;
    }
    if (!strcmp(op, "<") || !strcmp(op, ">") || !strcmp(op, "<=") || !strcmp(op, ">=")) {
        if (es_num_tipo(t1) && es_num_tipo(t2)) return "booleano";
        return NULL;
    }
    if (!es_num_tipo(t1) || !es_num_tipo(t2)) return NULL;
    if (strcmp(op, "%") == 0) {
        if (strcmp(t1, "entero") == 0 && strcmp(t2, "entero") == 0) return "entero";
        return NULL;
    }
    if (strcmp(op, "/") == 0) {
        if (strcmp(t1, "entero") == 0 && strcmp(t2, "entero") == 0) return "entero";
        return "decimal";
    }
    if (!strcmp(op, "+") || !strcmp(op, "-") || !strcmp(op, "*")) {
        if (strcmp(t1, "entero") == 0 && strcmp(t2, "entero") == 0) return "entero";
        return "decimal";
    }
    return NULL;
}

static void divisor_cero(Sem *s, Nodo *n) {
    Valor d = evaluar(&s->r->arena, n->b);
    if (d.c == V_CERO || d.c == V_NO || d.c == V_BOOL || d.c == V_STR) return;
    int es_cero = (d.c == V_ENT && d.ent == 0) || (d.c == V_DEC && d.dec == 0.0);
    if (!es_cero) return;
    if (strcmp(n->nombre, "%") == 0) err(s, n, "módulo entre cero");
    else err(s, n, "división entre cero");
}

static const char *visitar_bin(Sem *s, Nodo *n) {
    const char *t1 = visitar_expr(s, n->a);
    const char *t2 = visitar_expr(s, n->b);
    if (!t1 || !t2) return NULL;
    const char *tipo = tipo_op(n->nombre, t1, t2);
    if (!tipo) {
        err(s, n, "la operación '%s' no aplica a %s y %s", n->nombre, t1, t2);
        return NULL;
    }
    n->tipo_dato = (char *)tipo;
    if (strcmp(n->nombre, "/") == 0 || strcmp(n->nombre, "%") == 0) divisor_cero(s, n);
    return n->tipo_dato;
}

static const char *cuenta(int n, char *tmp, size_t nt) {
    if (n == 1) return "1 argumento";
    snprintf(tmp, nt, "%d argumentos", n);
    return tmp;
}

static const char *visitar_llamada(Sem *s, Nodo *n) {
    int esperados = -1;
    if (strcmp(n->nombre, "cos") == 0 || strcmp(n->nombre, "sen") == 0 || strcmp(n->nombre, "abs") == 0)
        esperados = 1;
    else if (strcmp(n->nombre, "aleatorio") == 0)
        esperados = 0;
    int nargs = 0;
    for (Nodo *a = n->a; a; a = a->sig) nargs++;
    if (esperados < 0) {
        err(s, n, "no existe la función '%s'", n->nombre);
        for (Nodo *a = n->a; a; a = a->sig) visitar_expr(s, a);
        return NULL;
    }
    if (nargs != esperados) {
        char t1[32], t2[32];
        err(s, n, "%s espera %s y recibió %s", n->nombre, cuenta(esperados, t1, sizeof t1),
            cuenta(nargs, t2, sizeof t2));
    }
    const char *primero = NULL;
    int i = 0;
    for (Nodo *a = n->a; a; a = a->sig, i++) {
        const char *t = visitar_expr(s, a);
        if (i == 0) primero = t;
    }
    if (strcmp(n->nombre, "aleatorio") == 0) {
        n->tipo_dato = "decimal";
        return n->tipo_dato;
    }
    if (!primero) return NULL;
    if (!es_num_tipo(primero)) {
        err(s, n, "%s espera un número", n->nombre);
        return NULL;
    }
    if (strcmp(n->nombre, "abs") == 0 && strcmp(primero, "entero") == 0) {
        n->tipo_dato = "entero";
        return n->tipo_dato;
    }
    n->tipo_dato = "decimal";
    return n->tipo_dato;
}

static const char *numero(Sem *s, Nodo *e, const char *que) {
    const char *t = visitar_expr(s, e);
    if (t && !es_num_tipo(t)) err(s, e, "%s debe ser un número, no %s", que, t);
    return t;
}

static void entre(Sem *s, Nodo *e, const char *que, double min, double max) {
    if (!es_num_tipo(e ? e->tipo_dato : NULL)) return;
    Valor v = evaluar(&s->r->arena, e);
    if (v.c != V_ENT && v.c != V_DEC) return;
    double x = v.c == V_ENT ? (double)v.ent : v.dec;
    if (x < min || x > max) {
        char fs[32];
        fmt_val(fs, sizeof fs, v);
        err(s, e, "%s debe estar entre %.4g y %.4g (está %s)", que, min, max, fs);
    }
}

static void positivo(Sem *s, Nodo *e, const char *que) {
    if (!es_num_tipo(e ? e->tipo_dato : NULL)) return;
    Valor v = evaluar(&s->r->arena, e);
    if (v.c != V_ENT && v.c != V_DEC) return;
    double x = v.c == V_ENT ? (double)v.ent : v.dec;
    if (x <= 0) {
        char fs[32];
        fmt_val(fs, sizeof fs, v);
        err(s, e, "%s debe ser mayor que 0 (está %s)", que, fs);
    }
}

static void coord(Sem *s, Nodo *e, const char *eje, long long tope) {
    /* Si hay mover, el origen ya no es (0, 0) y esta revisión no lo sigue. */
    if (s->hay_mover || !s->lienzo_ok) return;
    if (!es_num_tipo(e ? e->tipo_dato : NULL)) return;
    Valor v = evaluar(&s->r->arena, e);
    if (v.c != V_ENT && v.c != V_DEC) return;
    double x = v.c == V_ENT ? (double)v.ent : v.dec;
    if (x < 0 || x > (double)tope) {
        char fs[32];
        fmt_val(fs, sizeof fs, v);
        err(s, e, "la coordenada %s (%s) queda fuera del lienzo (0..%lld)", eje, fs, tope);
    }
}

static void bloque(Sem *s, Nodo *b, char *var, int linea, Nodo *dueno);
static void visitar(Sem *s, Nodo *n);

static void bloque(Sem *s, Nodo *b, char *var, int linea, Nodo *dueno) {
    if (!b) return;
    s->profundidad++;
    tabla_abrir(&s->tab);
    if (var) declarar(s, var, "entero", linea, dueno);
    for (Nodo *st = b->a; st; st = st->sig) visitar(s, st);
    tabla_cerrar(&s->tab);
    s->profundidad--;
}

static void visitar(Sem *s, Nodo *n) {
    if (!n) return;
    switch (n->tipo) {
    case ND_PROGRAMA:
        for (Nodo *st = n->a; st; st = st->sig) visitar(s, st);
        break;
    case ND_DECL: {
        const char *te = visitar_expr(s, n->a);
        compatible(s, n->tipo_decl, te, n, "la declaración");
        declarar(s, n->nombre, n->tipo_decl, n->linea, n);
        break;
    }
    case ND_ASIG: {
        Info *info = tabla_buscar(&s->tab, n->nombre);
        const char *te = visitar_expr(s, n->a);
        if (!info) {
            err(s, n, "'%s' no está declarada", n->nombre);
            break;
        }
        if (info->reservado) {
            err(s, n, "no se puede asignar a '%s'", n->nombre);
            break;
        }
        compatible(s, info->tipo, te, n, "la asignación");
        break;
    }
    case ND_LIENZO: {
        const char *ta = visitar_expr(s, n->a);
        const char *tb = visitar_expr(s, n->b);
        if (s->profundidad != 0) {
            err(s, n, "lienzo solo puede ir en el nivel principal");
            break;
        }
        s->n_lienzo++;
        if (s->n_lienzo > 1) {
            err(s, n, "lienzo está repetido");
            break;
        }
        if (ta && !medida_ok(s, n->a))
            err(s, n->a, "el ancho del lienzo debe ser un entero constante entre 1 y %d", TOPE_LIENZO);
        if (tb && !medida_ok(s, n->b))
            err(s, n->b, "el alto del lienzo debe ser un entero constante entre 1 y %d", TOPE_LIENZO);
        break;
    }
    case ND_FONDO:
        compatible(s, "color", visitar_expr(s, n->a), n->a, "fondo");
        break;
    case ND_PCOLOR:
        compatible(s, "color", visitar_expr(s, n->a), n->a, "color");
        break;
    case ND_OPACIDAD:
        numero(s, n->a, "la opacidad");
        entre(s, n->a, "la opacidad", 0, 1);
        break;
    case ND_GROSOR:
        numero(s, n->a, "el grosor");
        positivo(s, n->a, "el grosor");
        break;
    case ND_MOVER:
        numero(s, n->a, "el desplazamiento x");
        numero(s, n->b, "el desplazamiento y");
        break;
    case ND_LIMPIAR:
        break;
    case ND_CIRCULO:
        numero(s, n->a, "la coordenada x");
        numero(s, n->b, "la coordenada y");
        numero(s, n->c, "el radio");
        coord(s, n->a, "x", s->ancho);
        coord(s, n->b, "y", s->alto);
        positivo(s, n->c, "el radio");
        break;
    case ND_RECT:
        numero(s, n->a, "la coordenada x");
        numero(s, n->b, "la coordenada y");
        numero(s, n->c, "el ancho");
        numero(s, n->d, "el alto");
        coord(s, n->a, "x", s->ancho);
        coord(s, n->b, "y", s->alto);
        positivo(s, n->c, "el ancho");
        positivo(s, n->d, "el alto");
        break;
    case ND_LINEA:
        numero(s, n->a, "la coordenada x");
        numero(s, n->b, "la coordenada y");
        numero(s, n->c, "la coordenada x");
        numero(s, n->d, "la coordenada y");
        coord(s, n->a, "x", s->ancho);
        coord(s, n->b, "y", s->alto);
        coord(s, n->c, "x", s->ancho);
        coord(s, n->d, "y", s->alto);
        break;
    case ND_TEXTO:
        numero(s, n->a, "la coordenada x");
        numero(s, n->b, "la coordenada y");
        compatible(s, "cadena", visitar_expr(s, n->c), n->c, "texto");
        numero(s, n->d, "el tamaño del texto");
        coord(s, n->a, "x", s->ancho);
        coord(s, n->b, "y", s->alto);
        positivo(s, n->d, "el tamaño del texto");
        break;
    case ND_SI: {
        const char *t = visitar_expr(s, n->a);
        if (t && strcmp(t, "booleano") != 0) err(s, n->a, "la condición del si debe ser booleana");
        bloque(s, n->b, NULL, 0, NULL);
        if (n->c) bloque(s, n->c, NULL, 0, NULL);
        break;
    }
    case ND_REPETIR: {
        const char *t1 = visitar_expr(s, n->a);
        const char *t2 = visitar_expr(s, n->b);
        if (t1 && strcmp(t1, "entero") != 0) err(s, n->a, "el inicio del repetir debe ser entero");
        if (t2 && strcmp(t2, "entero") != 0) err(s, n->b, "el fin del repetir debe ser entero");
        bloque(s, n->c, n->nombre, n->linea, n);
        break;
    }
    case ND_MIENTRAS: {
        const char *t = visitar_expr(s, n->a);
        if (t && strcmp(t, "booleano") != 0)
            err(s, n->a, "la condición del mientras debe ser booleana");
        bloque(s, n->b, NULL, 0, NULL);
        break;
    }
    case ND_ANIMAR:
        if (s->hay_animar) err(s, n, "solo puede haber un bloque animar");
        s->hay_animar = 1;
        s->en_animar = 1;
        bloque(s, n->a, NULL, 0, NULL);
        s->en_animar = 0;
        break;
    default:
        break;
    }
}

static void tomar_lienzo(Sem *s) {
    Nodo *primero = NULL;
    for (Nodo *st = s->r->arbol->a; st; st = st->sig) {
        if (st->tipo == ND_LIENZO) {
            primero = st;
            break;
        }
    }
    if (!primero) {
        error_agregar(&s->r->errores, "semántico", 1, 1, "falta lienzo(ancho, alto) en el programa");
        return;
    }
    Valor w = evaluar(&s->r->arena, primero->a);
    Valor h = evaluar(&s->r->arena, primero->b);
    if (w.c == V_ENT && h.c == V_ENT && w.ent >= 1 && w.ent <= TOPE_LIENZO &&
        h.ent >= 1 && h.ent <= TOPE_LIENZO) {
        s->ancho = w.ent;
        s->alto = h.ent;
        s->lienzo_ok = 1;
    }
}

void analizar(Resultado *r) {
    if (!r->arbol) return;
    Sem s;
    memset(&s, 0, sizeof s);
    s.r = r;
    s.ancho = 800;
    s.alto = 600;
    tabla_init(&s.tab, &r->texto_simbolos);
    tabla_insertar(&s.tab, "PI", "decimal", 0, 1, NULL);
    tabla_insertar(&s.tab, "tiempo", "decimal", 0, 1, NULL);
    s.hay_mover = hay_mover_en(r->arbol);
    tomar_lienzo(&s);
    visitar(&s, r->arbol);
    buf_add(&r->texto_simbolos, "estado del ámbito global:\n");
    Ambito *g = &s.tab.pila[0];
    for (int i = 0; i < g->n; i++) {
        buf_fmt(&r->texto_simbolos, "  %s: %s%s\n", g->v[i].nombre, g->v[i].tipo,
                g->v[i].reservado ? " reservado" : "");
    }
}
