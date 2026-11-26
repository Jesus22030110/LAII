#include "simbolos.h"

#include <string.h>

/* Tabla plana: Id, Nombre, Tipo y valor. El léxico llena Id y Nombre.
   Tipo y valor los completa el análisis semántico. */

void tabla_poner(Tabla *t, Arena *a, const char *nombre, int linea) {
    if (tabla_buscar(t, nombre)) return;
    if (t->n >= MAX_SIMBOLOS) return;
    Simbolo *s = &t->v[t->n++];
    s->id = t->n;
    s->nombre = arena_str(a, nombre);
    s->tipo[0] = 0;
    s->valor[0] = 0;
    s->linea = linea;
}

Simbolo *tabla_buscar(Tabla *t, const char *nombre) {
    for (int i = 0; i < t->n; i++)
        if (strcmp(t->v[i].nombre, nombre) == 0) return &t->v[i];
    return NULL;
}

void tabla_volcar(const Tabla *t, Buf *b) {
    buf_add(b, "Id  Nombre               Tipo            valor\n");
    for (int i = 0; i < t->n; i++) {
        const Simbolo *s = &t->v[i];
        buf_fmt(b, "%-3d %-20s %-15s %s\n", s->id, s->nombre,
                s->tipo[0] ? s->tipo : "—", s->valor[0] ? s->valor : "—");
    }
    if (!t->n) buf_add(b, "(vacía)\n");
}
