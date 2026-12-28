#ifndef WOK_MEZCLADOR_H
#define WOK_MEZCLADOR_H

#include <stddef.h>

/* Pone a cero `muestras` valores (muestras = floats, no cuadros). */
void mezcla_silenciar(float *destino, size_t muestras);

/* Suma `fuente` sobre `destino` con ganancia `volumen` y satura a [-1, 1]. */
void mezcla_sumar(float *destino, const float *fuente, size_t muestras,
                  float volumen);

#endif
