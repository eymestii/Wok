#include "pista.h"

#include <stdlib.h>

static int comparar_clips(const void *a, const void *b) {
    const Clip *ca = a;
    const Clip *cb = b;
    if (ca->inicio_us < cb->inicio_us) return -1;
    if (ca->inicio_us > cb->inicio_us) return 1;
    return 0;
}

void pista_ordenar_clips(Pista *pista) {
    if (!pista || pista->n_clips < 2) return;
    qsort(pista->clips, pista->n_clips, sizeof *pista->clips, comparar_clips);
}
