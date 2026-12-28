#include "pista.h"
#include "interno.h"

#include <stdlib.h>
#include <string.h>

int pista_agregar_clip(Pista *pista, const char *ruta,
                       int64_t desde_us, int64_t hasta_us,
                       int64_t inicio_us, int ancho, int alto, float volumen) {
    if (!pista) return -1;

    Clip nuevo;
    memset(&nuevo, 0, sizeof nuevo);
    if (copiar_texto(nuevo.ruta, sizeof nuevo.ruta, ruta) < 0) return -1;

    nuevo.desde_us  = desde_us;
    nuevo.hasta_us  = hasta_us;
    nuevo.inicio_us = inicio_us;
    nuevo.ancho     = ancho;
    nuevo.alto      = alto;
    nuevo.volumen   = volumen;
    nuevo.encuadre  = (TransformacionEncuadre){ 1.0f, 0.0f, 0.0f };

    if (!clip_valido(&nuevo, pista->tipo == PISTA_VIDEO)) return -1;

    if (pista->n_clips == pista->cap_clips) {
        size_t cap = pista->cap_clips ? pista->cap_clips * 2 : 4;
        Clip *nuevos = realloc(pista->clips, cap * sizeof *nuevos);
        if (!nuevos) return -1;
        pista->clips = nuevos;
        pista->cap_clips = cap;
    }

    pista->clips[pista->n_clips] = nuevo;
    pista->n_clips++;
    return (int)(pista->n_clips - 1);
}
