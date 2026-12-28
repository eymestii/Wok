#include "preview_interno.h"

#include <stdlib.h>
#include <string.h>

int anillo_iniciar(Anillo *an, size_t cap) {
    an->datos = malloc(cap * AUDIO_CANALES * sizeof *an->datos);
    if (!an->datos) return -1;
    an->cap = cap;
    an->inicio = 0;
    an->n = 0;
    return 0;
}

void anillo_liberar(Anillo *an) {
    if (!an) return;
    free(an->datos);
    memset(an, 0, sizeof *an);
}

size_t anillo_libre(const Anillo *an) {
    return an->cap - an->n;
}

size_t anillo_escribir(Anillo *an, const float *datos, size_t frames) {
    size_t escritas = 0;
    while (escritas < frames && an->n < an->cap) {
        size_t pos = (an->inicio + an->n) % an->cap;
        an->datos[pos * AUDIO_CANALES] = datos[escritas * AUDIO_CANALES];
        an->datos[pos * AUDIO_CANALES + 1] = datos[escritas * AUDIO_CANALES + 1];
        an->n++;
        escritas++;
    }
    return escritas;
}

size_t anillo_leer(Anillo *an, float *destino, size_t frames) {
    size_t leidas = 0;
    while (leidas < frames && an->n > 0) {
        memcpy(destino + leidas * AUDIO_CANALES,
               an->datos + an->inicio * AUDIO_CANALES,
               AUDIO_CANALES * sizeof(float));
        an->inicio = (an->inicio + 1) % an->cap;
        an->n--;
        leidas++;
    }
    if (leidas < frames) {
        memset(destino + leidas * AUDIO_CANALES, 0,
               (frames - leidas) * AUDIO_CANALES * sizeof(float));
    }
    return leidas;
}

void anillo_vaciar(Anillo *an) {
    an->inicio = 0;
    an->n = 0;
}
