#include "simbolos.h"

#include <stdio.h>
#include <string.h>

void tabla_init(Tabla *t, Buf *traza) {
    memset(t, 0, sizeof *t);
    t->traza = traza;
    buf_add(traza, "ámbito global 0\n");
}

int tabla_abrir(Tabla *t) {
    if (t->tope + 1 >= MAX_AMBITOS) return 0;
    int padre = t->pila[t->tope].id;
    t->tope++;
    t->siguiente++;
    t->pila[t->tope].n = 0;
    t->pila[t->tope].id = t->siguiente;
    buf_fmt(t->traza, "abrir ámbito %d (dentro de %d)\n", t->siguiente, padre);
    return 1;
}

void tabla_cerrar(Tabla *t) {
    if (t->tope <= 0) return;
    int id = t->pila[t->tope].id;
    t->tope--;
    buf_fmt(t->traza, "cerrar ámbito %d\n", id);
}

int tabla_insertar(Tabla *t, char *nombre, char *tipo, int linea, int reservado, Info **prev) {
    Ambito *c = &t->pila[t->tope];
    for (int i = 0; i < c->n; i++) {
        if (strcmp(c->v[i].nombre, nombre) == 0) {
            if (prev) *prev = &c->v[i];
            return 1;
        }
    }
    if (c->n >= MAX_NOMBRES) return -1;
    Info *info = &c->v[c->n++];
    info->nombre = nombre;
    info->tipo = tipo;
    info->linea = linea;
    info->ambito = c->id;
    info->reservado = reservado;
    if (linea == 0)
        buf_fmt(t->traza, "insertar '%s' tipo=%s ámbito=%d predefinido\n", nombre, tipo, c->id);
    else
        buf_fmt(t->traza, "insertar '%s' tipo=%s ámbito=%d línea %d\n", nombre, tipo, c->id, linea);
    if (prev) *prev = NULL;
    return 0;
}

Info *tabla_buscar(Tabla *t, const char *nombre) {
    for (int nivel = t->tope; nivel >= 0; nivel--) {
        Ambito *c = &t->pila[nivel];
        for (int i = 0; i < c->n; i++) {
            if (strcmp(c->v[i].nombre, nombre) == 0) {
                Info *info = &c->v[i];
                if (info->linea == 0)
                    buf_fmt(t->traza, "buscar '%s' → %s , ámbito %d , predefinido\n",
                            nombre, info->tipo, c->id);
                else
                    buf_fmt(t->traza, "buscar '%s' → %s , ámbito %d , línea %d\n",
                            nombre, info->tipo, c->id, info->linea);
                return info;
            }
        }
    }
    buf_fmt(t->traza, "buscar '%s' → no está\n", nombre);
    return NULL;
}
