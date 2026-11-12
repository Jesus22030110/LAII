#include "fases.h"

void compilar(const char *fuente, Resultado *r) {
    resultado_init(r);
    lexear(r, fuente ? fuente : "");
    volcar_tokens(r);
    parsear(r);
    analizar(r);
    volcar_ast(r);
    informe(r);
    if (r->errores.n == 0 && r->arbol) generar_html(r);
    r->ok = r->errores.n == 0 && r->html.n > 0;
}
