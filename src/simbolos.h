#ifndef CANVAS_SIMBOLOS_H
#define CANVAS_SIMBOLOS_H

#include "comun.h"

void tabla_poner(Tabla *t, Arena *a, const char *nombre, int linea);
Simbolo *tabla_buscar(Tabla *t, const char *nombre);
void tabla_volcar(const Tabla *t, Buf *b);

#endif
