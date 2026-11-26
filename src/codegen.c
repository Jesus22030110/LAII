#include "comun.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Dibuja los objetos del documento sobre un lienzo fijo.
   El tope de 10000 vueltas evita que un mientras mal escrito
   congele el navegador. */

typedef struct {
    Arena *arena;
    Buf *js;
} Gen;

static void emitf(Gen *g, const char *fmt, ...) {
    va_list ap, aq;
    va_start(ap, fmt);
    va_copy(aq, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n < 0) {
        va_end(aq);
        return;
    }
    char *tmp = malloc((size_t)n + 1);
    vsnprintf(tmp, (size_t)n + 1, fmt, aq);
    va_end(aq);
    buf_add(g->js, tmp);
    free(tmp);
}

static char *js_str(Arena *a, const char *s) {
    Buf b;
    buf_init(&b);
    buf_add(&b, "\"");
    for (; s && *s; s++) {
        if (*s == '\\' || *s == '"') {
            buf_add(&b, "\\");
            buf_addn(&b, s, 1);
        } else if (*s == '\n') buf_add(&b, "\\n");
        else if (*s == '<') buf_add(&b, "\\u003c");
        else buf_addn(&b, s, 1);
    }
    buf_add(&b, "\"");
    char *r = arena_str(a, b.data);
    buf_free(&b);
    return r;
}

static char *js_var(Arena *a, const char *nombre) {
    char tmp[160];
    snprintf(tmp, sizeof tmp, "v_%s", nombre ? nombre : "");
    for (char *p = tmp; *p; p++)
        if (*p == '-') *p = '_';
    return arena_str(a, tmp);
}

static const char *campo(const char *attr) {
    if (!strcmp(attr, "fill_color")) return "fondo";
    if (!strcmp(attr, "stroke_color")) return "borde";
    if (!strcmp(attr, "stroke_width")) return "grosor";
    if (!strcmp(attr, "radius")) return "radio";
    if (!strcmp(attr, "width")) return "ancho";
    if (!strcmp(attr, "height")) return "alto";
    if (!strcmp(attr, "end_x")) return "fin_x";
    if (!strcmp(attr, "end_y")) return "fin_y";
    if (!strcmp(attr, "message")) return "mensaje";
    if (!strcmp(attr, "sides")) return "lados";
    return attr;
}

static char *gen_expr(Gen *g, Nodo *n) {
    if (!n) return arena_str(g->arena, "0");
    if (n->tipo == ND_LIT) {
        if (n->lit == LIT_CADENA || n->lit == LIT_COLOR) return js_str(g->arena, n->nombre);
        return arena_str(g->arena, n->nombre);
    }
    if (n->tipo == ND_VAR) return js_var(g->arena, n->nombre);
    if (n->tipo == ND_BIN) {
        char *a = gen_expr(g, n->a);
        char *b = gen_expr(g, n->b);
        return arena_fmt(g->arena, "(%s %s %s)", a, n->nombre, b);
    }
    return arena_str(g->arena, "0");
}

static void gen_stmt(Gen *g, Nodo *n);

static void gen_lista(Gen *g, Nodo *n) {
    for (; n; n = n->sig) gen_stmt(g, n);
}

static void gen_stmt(Gen *g, Nodo *n) {
    if (!n) return;
    switch (n->tipo) {
    case ND_BLOQUE:
        gen_lista(g, n->a);
        break;
    case ND_SI:
        emitf(g, "if (%s) {\n", gen_expr(g, n->a));
        gen_stmt(g, n->b);
        if (n->c) {
            buf_add(g->js, "} else {\n");
            gen_stmt(g, n->c);
        }
        buf_add(g->js, "}\n");
        break;
    case ND_MIENTRAS:
        emitf(g, "while ((%s) && __sigue()) {\n", gen_expr(g, n->a));
        gen_stmt(g, n->b);
        buf_add(g->js, "}\n");
        break;
    case ND_CREAR:
        emitf(g, "crear(%s, %s);\n", js_str(g->arena, n->nombre), js_str(g->arena, n->tipo_decl));
        break;
    case ND_OCULTAR:
        emitf(g, "escena[%s].visible = false;\n", js_str(g->arena, n->nombre));
        break;
    case ND_MOVER:
        emitf(g, "escena[%s].x = %s;\n", js_str(g->arena, n->nombre), gen_expr(g, n->a));
        emitf(g, "escena[%s].y = %s;\n", js_str(g->arena, n->nombre), gen_expr(g, n->b));
        break;
    case ND_ROTAR:
        emitf(g, "escena[%s].rot += %s;\n", js_str(g->arena, n->nombre), gen_expr(g, n->a));
        break;
    case ND_REFLEJAR:
        emitf(g, "escena[%s].%s = true;\n", js_str(g->arena, n->nombre),
              n->tipo_decl && n->tipo_decl[0] == 'h' ? "flipH" : "flipV");
        break;
    case ND_ASIG:
        emitf(g, "%s = %s;\n", js_var(g->arena, n->nombre), gen_expr(g, n->a));
        break;
    case ND_ATRIB:
        emitf(g, "escena[%s].%s = %s;\n", js_str(g->arena, n->nombre), campo(n->tipo_decl), gen_expr(g, n->a));
        if (!strcmp(n->tipo_decl, "width"))
            emitf(g, "if (escena[%s].tipo == \"square\") escena[%s].alto = escena[%s].ancho;\n",
                  js_str(g->arena, n->nombre), js_str(g->arena, n->nombre), js_str(g->arena, n->nombre));
        break;
    default:
        break;
    }
}

void generar_html(Resultado *r) {
    Buf js;
    buf_init(&js);
    Gen g = {&r->arena, &js};
    for (int i = 0; i < r->tabla.n; i++) {
        Simbolo *s = &r->tabla.v[i];
        if (!strcmp(s->tipo, "numero"))
            emitf(&g, "let %s = 0;\n", js_var(&r->arena, s->nombre));
        else if (!strcmp(s->tipo, "cadena"))
            emitf(&g, "let %s = \"\";\n", js_var(&r->arena, s->nombre));
        else if (!strcmp(s->tipo, "color"))
            emitf(&g, "let %s = \"#000000\";\n", js_var(&r->arena, s->nombre));
    }
    if (r->arbol) gen_lista(&g, r->arbol->a);
    buf_add(g.js, "dibujar();\n");

    buf_add(&r->html, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"></head><body>\n");
    buf_add(&r->html, "<style>html,body{margin:0;height:100%;background:#eef2f6;}");
    buf_add(&r->html, "body{display:grid;place-items:center;}canvas{background:#fff;border-radius:12px;");
    buf_add(&r->html, "box-shadow:0 8px 24px rgba(15,23,42,.08);}</style>\n");
    buf_add(&r->html, "<canvas id=\"lienzo\" width=\"640\" height=\"360\"></canvas>\n<script>\n");
    buf_add(&r->html, "const ctx = document.getElementById(\"lienzo\").getContext(\"2d\");\n");
    buf_add(&r->html, "const escena = {};\nconst orden = [];\nlet __pasos = 0;\n");
    buf_add(&r->html, "function __sigue(){ return ++__pasos <= 10000; }\n");
    buf_add(&r->html, "function crear(nombre, tipo){\n");
    buf_add(&r->html, "  const o = {tipo:tipo, x:0, y:0, rot:0, flipH:false, flipV:false, visible:true,\n");
    buf_add(&r->html, "    fondo:null, borde:\"#000000\", grosor:4, radio:30, ancho:80, alto:50,\n");
    buf_add(&r->html, "    fin_x:80, fin_y:0, mensaje:\"\", base:60, altura:50, lados:5};\n");
    buf_add(&r->html, "  escena[nombre] = o; orden.push(o);\n}\n");
    buf_add(&r->html, "function pintar(o){\n");
    buf_add(&r->html, "  if (o.fondo){ ctx.fillStyle = o.fondo; ctx.fill(); }\n");
    buf_add(&r->html, "  ctx.strokeStyle = o.borde; ctx.lineWidth = o.grosor; ctx.stroke();\n");
    buf_add(&r->html, "}\n");
    buf_add(&r->html, "function dibujar(){\n");
    buf_add(&r->html, "  ctx.clearRect(0,0,640,360);\n");
    buf_add(&r->html, "  ctx.fillStyle = \"#ffffff\"; ctx.fillRect(0,0,640,360);\n");
    buf_add(&r->html, "  for (const o of orden){\n");
    buf_add(&r->html, "    if (!o.visible) continue;\n");
    buf_add(&r->html, "    ctx.save();\n");
    buf_add(&r->html, "    ctx.translate(o.x, o.y);\n");
    buf_add(&r->html, "    ctx.rotate(-o.rot * Math.PI / 180);\n");
    buf_add(&r->html, "    ctx.scale(o.flipV ? -1 : 1, o.flipH ? -1 : 1);\n");
    buf_add(&r->html, "    ctx.beginPath();\n");
    buf_add(&r->html, "    if (o.tipo == \"circle\") ctx.arc(0,0,o.radio,0,Math.PI*2);\n");
    buf_add(&r->html, "    else if (o.tipo == \"rectangle\" || o.tipo == \"square\") ctx.rect(0,0,o.ancho,o.alto);\n");
    buf_add(&r->html, "    else if (o.tipo == \"line\"){ ctx.moveTo(0,0); ctx.lineTo(o.fin_x - o.x, o.fin_y - o.y); }\n");
    buf_add(&r->html, "    else if (o.tipo == \"triangle\"){\n");
    buf_add(&r->html, "      ctx.moveTo(0, -o.altura/2); ctx.lineTo(-o.base/2, o.altura/2); ctx.lineTo(o.base/2, o.altura/2); ctx.closePath();\n");
    buf_add(&r->html, "    } else if (o.tipo == \"polygon\"){\n");
    buf_add(&r->html, "      const n = Math.max(3, o.lados|0);\n");
    buf_add(&r->html, "      for (let i = 0; i < n; i++){\n");
    buf_add(&r->html, "        const a = -Math.PI/2 + i * 2 * Math.PI / n;\n");
    buf_add(&r->html, "        const px = Math.cos(a) * o.ancho/2, py = Math.sin(a) * o.alto/2;\n");
    buf_add(&r->html, "        if (i == 0) ctx.moveTo(px, py); else ctx.lineTo(px, py);\n");
    buf_add(&r->html, "      }\n");
    buf_add(&r->html, "      ctx.closePath();\n");
    buf_add(&r->html, "    } else if (o.tipo == \"text\"){\n");
    buf_add(&r->html, "      ctx.font = \"24px sans-serif\"; ctx.fillStyle = o.borde; ctx.fillText(o.mensaje, 0, 0);\n");
    buf_add(&r->html, "    }\n");
    buf_add(&r->html, "    if (o.tipo != \"text\") pintar(o);\n");
    buf_add(&r->html, "    ctx.restore();\n");
    buf_add(&r->html, "  }\n");
    buf_add(&r->html, "}\n");
    buf_add(&r->html, js.data);
    buf_add(&r->html, "</script></body></html>\n");
    buf_free(&js);
}
