#ifndef CANVAS_SIMBOLOS_H
#define CANVAS_SIMBOLOS_H

#include "comun.h"

/* Lista por ámbito. 64 nombres y 32 ámbitos cubren estos programas;
   si hiciera falta más, el arreglo pasa a ser dinámico. */

#define MAX_NOMBRES 64
#define MAX_AMBITOS 32

typedef struct {
    char *nombre;
    char *tipo;
    int linea;
    int ambito;
    int reservado;
} Info;

typedef struct {
    Info v[MAX_NOMBRES];
    int n;
    int id;
} Ambito;

typedef struct {
    Ambito pila[MAX_AMBITOS];
    int tope;
    int siguiente;
    Buf *traza;
} Tabla;

void tabla_init(Tabla *t, Buf *traza);
int tabla_abrir(Tabla *t);
void tabla_cerrar(Tabla *t);
/* 0 = insertado, 1 = ya estaba (*prev), -1 = ámbito lleno. */
int tabla_insertar(Tabla *t, char *nombre, char *tipo, int linea, int reservado, Info **prev);
Info *tabla_buscar(Tabla *t, const char *nombre);

#endif
