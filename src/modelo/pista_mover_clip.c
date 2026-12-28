#include "pista.h"

int pista_mover_clip(Pista *pista, int indice, int64_t inicio_us) {
    if (!pista || indice < 0 || (size_t)indice >= pista->n_clips) return -1;
    if (inicio_us < 0) return -1;
    pista->clips[indice].inicio_us = inicio_us;
    pista_ordenar_clips(pista);
    return 0;
}
