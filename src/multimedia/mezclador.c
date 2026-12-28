#include "mezclador.h"

#include <string.h>

void mezcla_silenciar(float *destino, size_t muestras) {
    if (destino && muestras) memset(destino, 0, muestras * sizeof *destino);
}

void mezcla_sumar(float *destino, const float *fuente, size_t muestras,
                  float volumen) {
    if (!destino || !fuente) return;
    for (size_t i = 0; i < muestras; i++) {
        float v = destino[i] + fuente[i] * volumen;
        if (v > 1.0f) v = 1.0f;
        if (v < -1.0f) v = -1.0f;
        destino[i] = v;
    }
}
