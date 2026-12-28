#include "pista.h"

#include <string.h>

int pista_quitar_clip(Pista *pista, int indice) {
    if (!pista || indice < 0 || (size_t)indice >= pista->n_clips) return -1;
    size_t i = (size_t)indice;
    if (i + 1 < pista->n_clips) {
        memmove(&pista->clips[i], &pista->clips[i + 1],
                (pista->n_clips - i - 1) * sizeof *pista->clips);
    }
    pista->n_clips--;
    return 0;
}
