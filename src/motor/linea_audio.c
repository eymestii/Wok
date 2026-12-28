#include "linea.h"

#include <math.h>

#include "multimedia/mezclador.h"

int linea_audio(Linea *l, int64_t g0, int n, float *salida,
                char *error, size_t error_tam) {
    mezcla_silenciar(salida, (size_t)n * AUDIO_CANALES);
    int64_t g1 = g0 + n;

    for (size_t pi = 0; pi < l->n_pistas; pi++) {
        PistaLinea *pl = &l->pistas[pi];
        if (pl->tipo != PISTA_AUDIO) continue;
        const Pista *pista = &l->proyecto->pistas[pi];

        for (size_t ci = 0; ci < pl->n_clips; ci++) {
            const Clip *clip = &pista->clips[ci];
            int64_t clip_start = llround((double)clip->inicio_us * AUDIO_HZ / 1000000.0);
            int64_t dur_s = llround((double)clip_duracion_us(clip) * AUDIO_HZ / 1000000.0);
            int64_t clip_end = clip_start + dur_s;
            ClipAudio *ca = &pl->audios[ci];

            if (g1 <= clip_start) continue;
            if (g0 >= clip_end) {
                if (ca->abierto) clip_audio_cerrar(ca);
                continue;
            }

            int64_t lo = g0 > clip_start ? g0 - clip_start : 0;
            int64_t hi = g1 < clip_end ? g1 - clip_start : dur_s;
            if (clip_audio_bloque(ca, clip, lo, hi, clip_start, g0,
                                  salida, error, error_tam) < 0)
                return -1;
        }
    }
    return 0;
}
