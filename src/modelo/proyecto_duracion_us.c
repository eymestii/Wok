#include "proyecto.h"

int64_t proyecto_duracion_us(const Proyecto *p) {
    if (!p) return 0;
    int64_t fin = 0;
    for (size_t i = 0; i < p->n_pistas; i++) {
        int64_t f = pista_duracion_us(&p->pistas[i]);
        if (f > fin) fin = f;
    }
    return fin;
}
