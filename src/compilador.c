#include "fases.h"
#include "simbolos.h"

void compilar(const char *fuente, Resultado *r) {
    resultado_init(r);
    const char *src = fuente ? fuente : "";
    lexear(r, src);
    volcar_tokens(r);
    if (r->errores.n) {
        tabla_volcar(&r->tabla, &r->texto_simbolos);
        r->ok = 0;
        return;
    }
    parsear(r);
    volcar_ast(r);
    if (r->errores.n) {
        tabla_volcar(&r->tabla, &r->texto_simbolos);
        r->ok = 0;
        return;
    }
    analizar(r);
    informe(r);
    if (r->errores.n) {
        r->ok = 0;
        return;
    }
    generar_html(r);
    r->ok = r->errores.n == 0 && r->html.n > 0;
}