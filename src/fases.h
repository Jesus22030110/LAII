#ifndef CANVAS_FASES_H
#define CANVAS_FASES_H

#include "comun.h"

void lexear(Resultado *r, const char *fuente);
void volcar_tokens(Resultado *r);
void parsear(Resultado *r);
void volcar_ast(Resultado *r);
void analizar(Resultado *r);
void informe(Resultado *r);
void generar_html(Resultado *r);

#endif
