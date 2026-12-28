#include "pista.h"

int pista_recortar_clip(Pista *pista, int indice,
                        int64_t desde_us, int64_t hasta_us) {
    if (!pista || indice < 0 || (size_t)indice >= pista->n_clips) return -1;
    Clip prueba = pista->clips[indice];
    prueba.desde_us = desde_us;
    prueba.hasta_us = hasta_us;
    if (!clip_valido(&prueba, pista->tipo == PISTA_VIDEO)) return -1;
    pista->clips[indice] = prueba;
    return 0;
}
