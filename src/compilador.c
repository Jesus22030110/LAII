#include "fases.h"
#include "simbolos.h"

/* Esta entrega se queda en el léxico: autómatas, tokens y pila de errores.
   El parser, la semántica y el lienzo no corren. */

void compilar(const char *fuente, Resultado *r) {
    resultado_init(r);
    lexear(r, fuente ? fuente : "");
    volcar_tokens(r);
    tabla_volcar(&r->tabla, &r->texto_simbolos);
    r->ok = r->errores.n == 0;
}
