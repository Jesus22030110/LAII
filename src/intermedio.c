#include "intermedio.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* Posfijo: postorden del árbol (tema 5.1). La pila solo corre si todo es constante. */

static Valor nada(void) {
    Valor v;
    memset(&v, 0, sizeof v);
    v.c = V_NO;
    return v;
}
static Valor cero(void) {
    Valor v = nada();
    v.c = V_CERO;
    return v;
}
static Valor ent(long long n) {
    Valor v = nada();
    v.c = V_ENT;
    v.ent = n;
    return v;
}
static Valor dec(double n) {
    Valor v = nada();
    v.c = V_DEC;
    v.dec = n;
    return v;
}
static Valor bol(int n) {
    Valor v = nada();
    v.c = V_BOOL;
    v.bol = n ? 1 : 0;
    return v;
}
static Valor strv(const char *s) {
    Valor v = nada();
    v.c = V_STR;
    v.str = s ? s : "";
    return v;
}
static int es_num(Valor v) { return v.c == V_ENT || v.c == V_DEC; }
static double num(Valor v) { return v.c == V_ENT ? (double)v.ent : v.dec; }

Valor evaluar(Arena *a, Nodo *n) {
    if (!n) return nada();
    if (n->tipo == ND_LIT) {
        if (n->lit == LIT_ENT) return ent(n->ival);
        if (n->lit == LIT_DEC) return dec(n->dval);
        if (n->lit == LIT_BOOL) return bol((int)n->ival);
        return strv(n->nombre);
    }
    if (n->tipo == ND_VAR) {
        if (n->nombre && strcmp(n->nombre, "PI") == 0) return dec(acos(-1.0));
        return nada();
    }
    if (n->tipo == ND_UNARIA) {
        Valor v = evaluar(a, n->a);
        if (v.c == V_CERO) return cero();
        if (v.c == V_NO) return nada();
        if (strcmp(n->nombre, "-") == 0) {
            if (v.c == V_ENT) return ent(-v.ent);
            if (v.c == V_DEC) return dec(-v.dec);
            return nada();
        }
        if (strcmp(n->nombre, "no") == 0 && v.c == V_BOOL) return bol(!v.bol);
        return nada();
    }
    if (n->tipo == ND_LLAMADA) {
        if (strcmp(n->nombre, "aleatorio") == 0) return nada();
        Valor arg = evaluar(a, n->a);
        if (arg.c == V_CERO) return cero();
        if (!es_num(arg)) return nada();
        double x = num(arg);
        if (strcmp(n->nombre, "cos") == 0) return dec(cos(x));
        if (strcmp(n->nombre, "sen") == 0) return dec(sin(x));
        if (strcmp(n->nombre, "abs") == 0) {
            if (arg.c == V_ENT) return ent(arg.ent < 0 ? -arg.ent : arg.ent);
            return dec(fabs(x));
        }
        return nada();
    }
    if (n->tipo != ND_BIN) return nada();
    const char *op = n->nombre;
    if (strcmp(op, "/") == 0 || strcmp(op, "%") == 0) {
        Valor b = evaluar(a, n->b);
        if (b.c == V_CERO) return cero();
        if ((b.c == V_ENT && b.ent == 0) || (b.c == V_DEC && b.dec == 0.0)) return cero();
        Valor iz = evaluar(a, n->a);
        if (iz.c == V_CERO) return cero();
        if (!es_num(iz) || !es_num(b)) return nada();
        if (strcmp(op, "%") == 0) {
            if (iz.c == V_ENT && b.c == V_ENT) {
                long long q = iz.ent / b.ent;
                return ent(iz.ent - q * b.ent);
            }
            double av = num(iz), bv = num(b);
            return dec(av - trunc(av / bv) * bv);
        }
        if (iz.c == V_ENT && b.c == V_ENT) return ent(iz.ent / b.ent);
        return dec(num(iz) / num(b));
    }
    Valor iz = evaluar(a, n->a);
    Valor de = evaluar(a, n->b);
    if (iz.c == V_CERO || de.c == V_CERO) return cero();
    if (iz.c == V_NO || de.c == V_NO) return nada();
    if (strcmp(op, "&&") == 0 && iz.c == V_BOOL && de.c == V_BOOL) return bol(iz.bol && de.bol);
    if (strcmp(op, "||") == 0 && iz.c == V_BOOL && de.c == V_BOOL) return bol(iz.bol || de.bol);
    if (strcmp(op, "+") == 0 && iz.c == V_STR && de.c == V_STR)
        return strv(arena_fmt(a, "%s%s", iz.str, de.str));
    if (strcmp(op, "+") == 0 && es_num(iz) && es_num(de)) {
        if (iz.c == V_ENT && de.c == V_ENT) return ent(iz.ent + de.ent);
        return dec(num(iz) + num(de));
    }
    if (strcmp(op, "-") == 0 && es_num(iz) && es_num(de)) {
        if (iz.c == V_ENT && de.c == V_ENT) return ent(iz.ent - de.ent);
        return dec(num(iz) - num(de));
    }
    if (strcmp(op, "*") == 0 && es_num(iz) && es_num(de)) {
        if (iz.c == V_ENT && de.c == V_ENT) return ent(iz.ent * de.ent);
        return dec(num(iz) * num(de));
    }
    if ((strcmp(op, "==") == 0 || strcmp(op, "!=") == 0)) {
        int eq = 0;
        if (es_num(iz) && es_num(de)) eq = num(iz) == num(de);
        else if (iz.c == V_BOOL && de.c == V_BOOL) eq = iz.bol == de.bol;
        else if (iz.c == V_STR && de.c == V_STR) eq = strcmp(iz.str, de.str) == 0;
        else return nada();
        return bol(strcmp(op, "==") == 0 ? eq : !eq);
    }
    if (es_num(iz) && es_num(de)) {
        double x = num(iz), y = num(de);
        if (strcmp(op, "<") == 0) return bol(x < y);
        if (strcmp(op, ">") == 0) return bol(x > y);
        if (strcmp(op, "<=") == 0) return bol(x <= y);
        if (strcmp(op, ">=") == 0) return bol(x >= y);
    }
    return nada();
}

static int interesante(Nodo *n) {
    if (!n) return 0;
    if (n->tipo == ND_BIN || n->tipo == ND_UNARIA || n->tipo == ND_LLAMADA) return 1;
    return interesante(n->a) || interesante(n->b) || interesante(n->c) || interesante(n->d);
}

static void pos(Buf *b, Nodo *n, int *primero) {
    if (!n) return;
    if (n->tipo == ND_BIN) {
        pos(b, n->a, primero);
        pos(b, n->b, primero);
    } else if (n->tipo == ND_UNARIA) {
        pos(b, n->a, primero);
    } else if (n->tipo == ND_LLAMADA) {
        for (Nodo *a = n->a; a; a = a->sig) pos(b, a, primero);
    }
    if (*primero) *primero = 0;
    else buf_add(b, " ");
    if (n->tipo == ND_LIT && n->lit == LIT_CADENA) buf_fmt(b, "\"%s\"", n->nombre);
    else buf_add(b, n->nombre ? n->nombre : "?");
}

static const char *titulo(Nodo *n, char *tmp, size_t nt) {
    if (n->tipo == ND_DECL) {
        snprintf(tmp, nt, "%s %s", n->tipo_decl, n->nombre);
        return tmp;
    }
    if (n->tipo == ND_ASIG) {
        snprintf(tmp, nt, "%s =", n->nombre);
        return tmp;
    }
    switch (n->tipo) {
    case ND_LIENZO: return "lienzo";
    case ND_FONDO: return "fondo";
    case ND_PCOLOR: return "ponercolor";
    case ND_OPACIDAD: return "opacidad";
    case ND_GROSOR: return "grosor";
    case ND_MOVER: return "mover";
    case ND_CIRCULO: return "circulo";
    case ND_RECT: return "rectangulo";
    case ND_LINEA: return "linea";
    case ND_TEXTO: return "texto";
    case ND_SI: return "si";
    case ND_REPETIR: return "repetir";
    case ND_MIENTRAS: return "mientras";
    default: return "expr";
    }
}

static void exprs_de(Nodo *n, Nodo **v, int *nv) {
    *nv = 0;
    switch (n->tipo) {
    case ND_DECL: case ND_ASIG: case ND_FONDO: case ND_PCOLOR:
    case ND_OPACIDAD: case ND_GROSOR: case ND_SI: case ND_MIENTRAS:
        v[(*nv)++] = n->a;
        break;
    case ND_LIENZO: case ND_MOVER: case ND_REPETIR:
        v[(*nv)++] = n->a;
        v[(*nv)++] = n->b;
        break;
    case ND_CIRCULO:
        v[(*nv)++] = n->a;
        v[(*nv)++] = n->b;
        v[(*nv)++] = n->c;
        break;
    case ND_RECT: case ND_LINEA: case ND_TEXTO:
        v[(*nv)++] = n->a;
        v[(*nv)++] = n->b;
        v[(*nv)++] = n->c;
        v[(*nv)++] = n->d;
        break;
    default:
        break;
    }
}

static void walk(Resultado *r, Nodo *n, int *hay) {
    for (; n; n = n->sig) {
        Nodo *ex[4];
        int nv = 0;
        exprs_de(n, ex, &nv);
        int alguno = 0;
        for (int i = 0; i < nv; i++)
            if (interesante(ex[i])) alguno = 1;
        if (alguno) {
            char tmp[128];
            *hay = 1;
            buf_fmt(&r->texto_posfijo, "línea %d  %s\n", n->linea, titulo(n, tmp, sizeof tmp));
            for (int i = 0; i < nv; i++) {
                if (!interesante(ex[i])) continue;
                Buf linea;
                buf_init(&linea);
                int primero = 1;
                pos(&linea, ex[i], &primero);
                buf_fmt(&r->texto_posfijo, "    %s\n", linea.data);
                buf_free(&linea);
            }
        }
        if (n->tipo == ND_PROGRAMA || n->tipo == ND_BLOQUE) walk(r, n->a, hay);
        else if (n->tipo == ND_SI) {
            if (n->b) walk(r, n->b, hay);
            if (n->c) walk(r, n->c, hay);
        } else if (n->tipo == ND_REPETIR) {
            if (n->c) walk(r, n->c, hay);
        } else if (n->tipo == ND_MIENTRAS || n->tipo == ND_ANIMAR) {
            Nodo *cuerpo = n->tipo == ND_ANIMAR ? n->a : n->b;
            if (cuerpo) walk(r, cuerpo, hay);
        }
    }
}

void informe(Resultado *r) {
    int hay = 0;
    if (r->arbol) walk(r, r->arbol, &hay);
    if (!hay) buf_add(&r->texto_posfijo, "(no hay expresiones con operadores)\n");
}
