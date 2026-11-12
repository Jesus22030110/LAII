#ifndef CANVAS_INTERMEDIO_H
#define CANVAS_INTERMEDIO_H

#include "comun.h"

typedef enum { V_NO, V_ENT, V_DEC, V_BOOL, V_STR, V_CERO } VClase;

typedef struct {
    VClase c;
    long long ent;
    double dec;
    int bol;
    const char *str;
} Valor;

Valor evaluar(Arena *a, Nodo *n);

#endif
