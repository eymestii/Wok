#include "linea.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "multimedia/error.h"
#include "multimedia/mezclador.h"

static int ca_abrir(ClipAudio *ca, const Clip *clip, int64_t local_muestra,
                    char *error, size_t error_tam) {
    int64_t origen_us = clip->desde_us
        + (int64_t)llround((double)local_muestra * 1000000.0 / AUDIO_HZ);

    ca->abierto = 1;
    if (origen_us >= clip->hasta_us) {
        ca->terminado = 1;
        return 0;
    }

    Audio *a = audio_abrir(clip->ruta, origen_us, clip->hasta_us, error, error_tam);
    if (!a) return -1;

    ca->a = a;
    ca->origen_us = origen_us;
    ca->archivo_desde_us = origen_us;
    ca->siguiente_local = local_muestra;
    ca->hay_bloque = 0;
    ca->terminado = 0;
    return 0;
}

void clip_audio_cerrar(ClipAudio *ca) {
    if (!ca) return;
    if (ca->a) audio_cerrar(ca->a);
    free(ca->buf);
    memset(ca, 0, sizeof *ca);
}

static int ca_siguiente(ClipAudio *ca, char *error, size_t error_tam) {
    if (ca->terminado) return 0;

    BloqueAudio b;
    int r = audio_siguiente(ca->a, &b, error, error_tam);
    if (r < 0) return -1;
    if (r == 0) { ca->terminado = 1; ca->hay_bloque = 0; return 0; }

    if (b.muestras > ca->cap) {
        float *nuevo = realloc(ca->buf,
                               b.muestras * AUDIO_CANALES * sizeof *nuevo);
        if (!nuevo) {
            error_texto(error, error_tam, "sin memoria");
            return -1;
        }
        ca->buf = nuevo;
        ca->cap = b.muestras;
    }
    memcpy(ca->buf, b.pcm, b.muestras * AUDIO_CANALES * sizeof *ca->buf);
    ca->n = b.muestras;
    ca->bloque_local_inicio = ca->siguiente_local;
    ca->siguiente_local += (int64_t)b.muestras;
    ca->hay_bloque = 1;
    return 0;
}

int clip_audio_bloque(ClipAudio *ca, const Clip *clip,
                      int64_t lo_local, int64_t hi_local,
                      int64_t clip_start, int64_t g0, float *salida,
                      char *error, size_t error_tam) {
    if (!ca->abierto) {
        if (ca_abrir(ca, clip, lo_local, error, error_tam) < 0) return -1;
    }

    for (;;) {
        if (!ca->hay_bloque) {
            if (ca->terminado) break;
            if (ca_siguiente(ca, error, error_tam) < 0) return -1;
            if (!ca->hay_bloque) break;
        }

        int64_t inicio = ca->bloque_local_inicio;
        int64_t fin = inicio + (int64_t)ca->n;
        if (fin <= lo_local) { ca->hay_bloque = 0; continue; }

        int64_t a = inicio > lo_local ? inicio : lo_local;
        int64_t b = fin < hi_local ? fin : hi_local;
        if (b > a) {
            size_t desp = (size_t)(a - inicio) * AUDIO_CANALES;
            size_t off = (size_t)(clip_start + a - g0) * AUDIO_CANALES;
            size_t n = (size_t)(b - a) * AUDIO_CANALES;
            mezcla_sumar(salida + off, ca->buf + desp, n, clip->volumen);
        }
        if (fin <= hi_local) { ca->hay_bloque = 0; continue; }
        break; /* bloque parcial: se conserva para la siguiente ventana */
    }
    return 0;
}
