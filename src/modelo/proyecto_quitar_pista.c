#include "proyecto.h"

#include <string.h>

int proyecto_quitar_pista(Proyecto *p, int indice) {
    if (!p || indice < 0 || (size_t)indice >= p->n_pistas) return -1;
    size_t i = (size_t)indice;
    pista_liberar(&p->pistas[i]);
    if (i + 1 < p->n_pistas) {
        memmove(&p->pistas[i], &p->pistas[i + 1],
                (p->n_pistas - i - 1) * sizeof *p->pistas);
    }
    p->n_pistas--;
    return 0;
}
