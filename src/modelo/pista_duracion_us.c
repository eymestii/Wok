#include "pista.h"

int64_t pista_duracion_us(const Pista *pista) {
    if (!pista) return 0;
    int64_t fin = 0;
    for (size_t i = 0; i < pista->n_clips; i++) {
        int64_t f = clip_fin_us(&pista->clips[i]);
        if (f > fin) fin = f;
    }
    return fin;
}
