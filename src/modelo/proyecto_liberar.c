#include "proyecto.h"

#include <stdlib.h>
#include <string.h>

void proyecto_liberar(Proyecto *p) {
    if (!p) return;
    for (size_t i = 0; i < p->n_pistas; i++)
        pista_liberar(&p->pistas[i]);
    free(p->pistas);
    memset(p, 0, sizeof *p);
}
