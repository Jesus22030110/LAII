#include "fases.h"
#include "intermedio.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Cada nodo emite su fragmento al visitarse: el esquema de traducción (tema 4.5).
   El mientras se corta a 100000 vueltas por cuadro para no congelar la pestaña. */

#define TOPE_MIENTRAS 100000

typedef struct {
    Arena *arena;
    Buf cuerpo;
    Buf globales;
    int indent;
    int profundidad;
    int animado;
    int guardas;
    long long ancho, alto;
} Gen;

static void emitf(Gen *g, const char *fmt, ...) {
    for (int i = 0; i < g->indent; i++) buf_add(&g->cuerpo, "  ");
    va_list ap;
    va_start(ap, fmt);
    va_list aq;
    va_copy(aq, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n > 0) {
        char *tmp = malloc((size_t)n + 1);
        vsnprintf(tmp, (size_t)n + 1, fmt, aq);
        buf_add(&g->cuerpo, tmp);
        free(tmp);
    }
    va_end(aq);
    buf_add(&g->cuerpo, "\n");
}

static char *js_str(Arena *a, const char *s) {
    Buf b;
    buf_init(&b);
    buf_add(&b, "\"");
    for (; s && *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') buf_fmt(&b, "\\%c", c);
        else if (c == '\n') buf_add(&b, "\\n");
        else if (c == '\r') buf_add(&b, "\\r");
        else if (c == '\t') buf_add(&b, "\\t");
        else if (c == '<') buf_add(&b, "\\u003c");
        else if (c == '>') buf_add(&b, "\\u003e");
        else if (c < 0x20) buf_fmt(&b, "\\u%04x", c);
        else buf_addn(&b, (char *)s, 1);
    }
    buf_add(&b, "\"");
    char *r = arena_str(a, b.data);
    buf_free(&b);
    return r;
}

static char *js_nombre(Arena *a, const char *nombre) {
    if (strcmp(nombre, "tiempo") == 0) return "tiempo";
    if (strcmp(nombre, "PI") == 0) return "Math.PI";
    return arena_fmt(a, "v_%s", nombre);
}

static char *gen_expr(Gen *g, Nodo *n) {
    if (!n) return "0";
    if (n->tipo == ND_LIT) {
        if (n->lit == LIT_BOOL) return n->ival ? "true" : "false";
        if (n->lit == LIT_ENT || n->lit == LIT_DEC) return n->nombre;
        return js_str(g->arena, n->nombre);
    }
    if (n->tipo == ND_VAR) return js_nombre(g->arena, n->nombre);
    if (n->tipo == ND_UNARIA) {
        char *e = gen_expr(g, n->a);
        if (strcmp(n->nombre, "no") == 0) return arena_fmt(g->arena, "(!%s)", e);
        return arena_fmt(g->arena, "(-%s)", e);
    }
    if (n->tipo == ND_BIN) {
        char *iz = gen_expr(g, n->a);
        char *de = gen_expr(g, n->b);
        if (strcmp(n->nombre, "/") == 0 && n->tipo_dato && strcmp(n->tipo_dato, "entero") == 0)
            return arena_fmt(g->arena, "Math.trunc((%s) / (%s))", iz, de);
        return arena_fmt(g->arena, "(%s %s %s)", iz, n->nombre, de);
    }
    if (n->tipo == ND_LLAMADA) {
        const char *fun = "Math.abs";
        if (strcmp(n->nombre, "cos") == 0) fun = "Math.cos";
        else if (strcmp(n->nombre, "sen") == 0) fun = "Math.sin";
        else if (strcmp(n->nombre, "aleatorio") == 0) fun = "Math.random";
        Buf args;
        buf_init(&args);
        for (Nodo *a = n->a; a; a = a->sig) {
            if (args.n) buf_add(&args, ", ");
            buf_add(&args, gen_expr(g, a));
        }
        char *r = arena_fmt(g->arena, "%s(%s)", fun, args.data);
        buf_free(&args);
        return r;
    }
    return "0";
}

static void gen_stmts(Gen *g, Nodo *n);
static void cuerpo(Gen *g, Nodo *bloque) {
    g->indent++;
    g->profundidad++;
    if (bloque) gen_stmts(g, bloque->a);
    g->profundidad--;
    g->indent--;
}

static void pintar_fondo(Gen *g) {
    emitf(g, "ctx.save();");
    emitf(g, "ctx.globalAlpha = 1;");
    emitf(g, "ctx.fillStyle = fondoColor;");
    emitf(g, "ctx.fillRect(0, 0, ANCHO, ALTO);");
    emitf(g, "ctx.restore();");
}

static void gen_stmt(Gen *g, Nodo *n) {
    switch (n->tipo) {
    case ND_DECL: {
        char *linea = arena_fmt(g->arena, "let %s = (%s);", js_nombre(g->arena, n->nombre), gen_expr(g, n->a));
        if (g->profundidad == 0) buf_fmt(&g->globales, "%s\n", linea);
        else emitf(g, "%s", linea);
        break;
    }
    case ND_ASIG:
        emitf(g, "%s = (%s);", js_nombre(g->arena, n->nombre), gen_expr(g, n->a));
        break;
    case ND_LIENZO: {
        Valor w = evaluar(g->arena, n->a);
        Valor h = evaluar(g->arena, n->b);
        if (w.c == V_ENT) g->ancho = w.ent;
        if (h.c == V_ENT) g->alto = h.ent;
        break;
    }
    case ND_FONDO:
        emitf(g, "fondoColor = (%s);", gen_expr(g, n->a));
        pintar_fondo(g);
        break;
    case ND_PCOLOR:
        emitf(g, "estiloColor = (%s);", gen_expr(g, n->a));
        break;
    case ND_OPACIDAD:
        emitf(g, "estiloOpacidad = (%s);", gen_expr(g, n->a));
        break;
    case ND_GROSOR:
        emitf(g, "estiloGrosor = (%s);", gen_expr(g, n->a));
        break;
    case ND_MOVER:
        emitf(g, "origenX = (%s);", gen_expr(g, n->a));
        emitf(g, "origenY = (%s);", gen_expr(g, n->b));
        break;
    case ND_LIMPIAR:
        pintar_fondo(g);
        break;
    case ND_CIRCULO:
        emitf(g, "{");
        g->indent++;
        emitf(g, "const _r = (%s);", gen_expr(g, n->c));
        emitf(g, "if (_r > 0) {");
        g->indent++;
        emitf(g, "aplicar();");
        emitf(g, "ctx.beginPath();");
        emitf(g, "ctx.arc(origenX + (%s), origenY + (%s), _r, 0, Math.PI * 2);",
              gen_expr(g, n->a), gen_expr(g, n->b));
        emitf(g, "ctx.fill();");
        g->indent--;
        emitf(g, "}");
        g->indent--;
        emitf(g, "}");
        break;
    case ND_RECT:
        emitf(g, "aplicar();");
        emitf(g, "ctx.fillRect(origenX + (%s), origenY + (%s), (%s), (%s));",
              gen_expr(g, n->a), gen_expr(g, n->b), gen_expr(g, n->c), gen_expr(g, n->d));
        break;
    case ND_LINEA:
        emitf(g, "aplicar();");
        emitf(g, "ctx.beginPath();");
        emitf(g, "ctx.moveTo(origenX + (%s), origenY + (%s));", gen_expr(g, n->a), gen_expr(g, n->b));
        emitf(g, "ctx.lineTo(origenX + (%s), origenY + (%s));", gen_expr(g, n->c), gen_expr(g, n->d));
        emitf(g, "ctx.stroke();");
        break;
    case ND_TEXTO:
        emitf(g, "aplicar();");
        emitf(g, "ctx.font = (%s) + 'px sans-serif';", gen_expr(g, n->d));
        emitf(g, "ctx.fillText(%s, origenX + (%s), origenY + (%s));",
              gen_expr(g, n->c), gen_expr(g, n->a), gen_expr(g, n->b));
        break;
    case ND_SI:
        emitf(g, "if (%s) {", gen_expr(g, n->a));
        cuerpo(g, n->b);
        if (n->c) {
            emitf(g, "} else {");
            cuerpo(g, n->c);
        }
        emitf(g, "}");
        break;
    case ND_REPETIR: {
        char *nombre = js_nombre(g->arena, n->nombre);
        emitf(g, "for (let %s = (%s); %s <= (%s); %s++) {",
              nombre, gen_expr(g, n->a), nombre, gen_expr(g, n->b), nombre);
        cuerpo(g, n->c);
        emitf(g, "}");
        break;
    }
    case ND_MIENTRAS: {
        int id = g->guardas++;
        emitf(g, "let g__%d = 0;", id);
        emitf(g, "while ((%s) && g__%d++ < %d) {", gen_expr(g, n->a), id, TOPE_MIENTRAS);
        cuerpo(g, n->b);
        emitf(g, "}");
        break;
    }
    case ND_ANIMAR:
        g->animado = 1;
        emitf(g, "{");
        cuerpo(g, n->a);
        emitf(g, "}");
        break;
    default:
        break;
    }
}

static void gen_stmts(Gen *g, Nodo *n) {
    for (; n; n = n->sig) gen_stmt(g, n);
}

void generar_html(Resultado *r) {
    Gen g;
    memset(&g, 0, sizeof g);
    g.arena = &r->arena;
    g.ancho = 800;
    g.alto = 600;
    g.indent = 1;
    buf_init(&g.cuerpo);
    buf_init(&g.globales);
    if (r->arbol) gen_stmts(&g, r->arbol->a);
    if (g.globales.n) buf_add(&g.globales, "");
    buf_add(&r->html, "<!DOCTYPE html>\n<html lang=\"es\">\n<head>\n<meta charset=\"utf-8\">\n");
    buf_add(&r->html, "<title>CanvasScript</title>\n<style>\n");
    buf_add(&r->html, "  html, body { margin: 0; height: 100%; background: #0b0d12; }\n");
    buf_add(&r->html, "  body { display: grid; place-items: center; }\n");
    buf_add(&r->html, "  canvas { background: #000; max-width: calc(100vw - 24px); max-height: calc(100vh - 24px); }\n");
    buf_add(&r->html, "</style>\n</head>\n<body>\n");
    buf_fmt(&r->html, "<canvas id=\"lienzo\" width=\"%lld\" height=\"%lld\"></canvas>\n<script>\n", g.ancho, g.alto);
    buf_add(&r->html, "\"use strict\";\n");
    buf_fmt(&r->html, "const ANCHO = %lld;\nconst ALTO = %lld;\n", g.ancho, g.alto);
    buf_add(&r->html, "const ctx = document.getElementById(\"lienzo\").getContext(\"2d\");\n");
    buf_add(&r->html, "ctx.lineCap = \"round\";\nctx.lineJoin = \"round\";\n");
    buf_add(&r->html, "let fondoColor = \"#000000\";\nlet origenX = 0;\nlet origenY = 0;\n");
    buf_add(&r->html, "let estiloColor = \"#ffffff\";\nlet estiloOpacidad = 1;\nlet estiloGrosor = 1;\n");
    buf_add(&r->html, g.globales.data);
    if (g.globales.n && g.globales.data[g.globales.n - 1] != '\n') buf_add(&r->html, "\n");
    buf_add(&r->html, "function aplicar() {\n");
    buf_add(&r->html, "  ctx.fillStyle = estiloColor;\n  ctx.strokeStyle = estiloColor;\n");
    buf_add(&r->html, "  ctx.globalAlpha = estiloOpacidad;\n  ctx.lineWidth = estiloGrosor;\n}\n");
    buf_add(&r->html, "function render(tiempo) {\n");
    buf_add(&r->html, "  ctx.clearRect(0, 0, ANCHO, ALTO);\n");
    buf_add(&r->html, "  origenX = 0;\n  origenY = 0;\n");
    buf_add(&r->html, "  estiloColor = \"#ffffff\";\n  estiloOpacidad = 1;\n  estiloGrosor = 1;\n");
    buf_add(&r->html, "  ctx.globalAlpha = 1;\n  ctx.fillStyle = fondoColor;\n");
    buf_add(&r->html, "  ctx.fillRect(0, 0, ANCHO, ALTO);\n");
    buf_add(&r->html, g.cuerpo.data);
    buf_add(&r->html, "}\n");
    if (g.animado) {
        buf_add(&r->html, "let _t0 = null;\nfunction _cuadro(ts) {\n");
        buf_add(&r->html, "  if (_t0 === null) _t0 = ts;\n");
        buf_add(&r->html, "  render((ts - _t0) / 1000);\n");
        buf_add(&r->html, "  requestAnimationFrame(_cuadro);\n}\n");
        buf_add(&r->html, "requestAnimationFrame(_cuadro);\n");
    } else {
        buf_add(&r->html, "render(0);\n");
    }
    buf_add(&r->html, "</script>\n</body>\n</html>\n");
    buf_free(&g.cuerpo);
    buf_free(&g.globales);
}
