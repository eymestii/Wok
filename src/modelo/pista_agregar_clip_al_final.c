#include "pista.h"

int pista_agregar_clip_al_final(Pista *pista, const char *ruta,
                                int64_t desde_us, int64_t hasta_us,
                                int ancho, int alto, float volumen) {
    if (!pista) return -1;
    return pista_agregar_clip(pista, ruta, desde_us, hasta_us,
                              pista_duracion_us(pista),
                              ancho, alto, volumen);
}
