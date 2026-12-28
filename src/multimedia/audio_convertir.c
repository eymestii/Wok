#include "audio_interno.h"

#include <stdlib.h>

#include "error.h"

static int reservar(Audio *a, int max, char *error, size_t error_tam) {
    if ((size_t)max <= a->pcm_cap) return 0;

    float *nuevo = realloc(a->pcm, (size_t)max * AUDIO_CANALES * sizeof(float));
    if (!nuevo) {
        error_texto(error, error_tam, "sin memoria");
        return -1;
    }
    a->pcm = nuevo;
    a->pcm_cap = (size_t)max;
    return 0;
}

int audio_convertir(Audio *a, const AVFrame *cuadro, int max,
                    char *error, size_t error_tam) {
    if (max <= 0) return 0;
    if (reservar(a, max, error, error_tam) < 0) return -1;

    uint8_t *destino = (uint8_t *)a->pcm;
    int r = swr_convert(
        a->resampler,
        &destino, max,
        cuadro ? (const uint8_t *const *)cuadro->extended_data : NULL,
        cuadro ? cuadro->nb_samples : 0);
    if (r < 0) {
        error_ffmpeg(error, error_tam, "al convertir audio", r);
        return -1;
    }
    return r;
}
