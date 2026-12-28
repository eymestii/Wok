#include "audio_interno.h"

#include <string.h>

#include "error.h"

/* Lee paquetes hasta enviar uno de audio al decodificador.
   Al acabar el archivo, envía el vaciado (NULL) y marca `fin_entrada`. */
static int leer_paquete(Audio *a, char *error, size_t error_tam) {
    for (;;) {
        int r = av_read_frame(a->formato, a->paquete);

        if (r == AVERROR_EOF) {
            a->fin_entrada = 1;
            avcodec_send_packet(a->codec, NULL);
            return 0;
        }
        if (r < 0) {
            error_ffmpeg(error, error_tam, "al leer el archivo", r);
            return -1;
        }
        if (a->paquete->stream_index != a->pista) {
            av_packet_unref(a->paquete);
            continue;
        }

        r = avcodec_send_packet(a->codec, a->paquete);
        av_packet_unref(a->paquete);
        if (r == AVERROR_EOF) {
            a->fin_entrada = 1;
            return 0;
        }
        if (r < 0) {
            error_ffmpeg(error, error_tam, "al enviar el paquete", r);
            return -1;
        }
        return 0;
    }
}

/* Índice de la primera muestra cuyo tiempo es >= `us`, relativo a `base_us`. */
static int64_t indice_limite(const Audio *a, int64_t us) {
    int64_t diferencia = us - a->base_us;
    if (diferencia <= 0) return 0;
    return (diferencia * AUDIO_HZ + 1000000 - 1) / 1000000;
}

/* Recorta las `n` muestras recién convertidas (que empiezan en `a->producidas`)
   al rango [desde, hasta). Devuelve 1 si hay bloque que entregar. */
static int recortar(Audio *a, int n, BloqueAudio *bloque) {
    int64_t desde_i = indice_limite(a, a->desde_us);
    int64_t hasta_i = indice_limite(a, a->hasta_us);

    int64_t inicio = a->producidas;
    int64_t fin = inicio + n;
    a->producidas = fin;

    if (inicio >= hasta_i) {
        a->terminado = 1;
        return 0;
    }

    int64_t uso_inicio = inicio < desde_i ? desde_i : inicio;
    int64_t uso_fin = fin > hasta_i ? hasta_i : fin;
    if (uso_fin <= uso_inicio) return 0;

    size_t corrimiento = (size_t)(uso_inicio - inicio);
    size_t muestras = (size_t)(uso_fin - uso_inicio);
    if (corrimiento > 0) {
        memmove(a->pcm, a->pcm + corrimiento * AUDIO_CANALES,
                muestras * AUDIO_CANALES * sizeof(float));
    }

    bloque->pts_us = a->base_us + uso_inicio * 1000000 / AUDIO_HZ;
    bloque->hz = AUDIO_HZ;
    bloque->canales = AUDIO_CANALES;
    bloque->pcm = a->pcm;
    bloque->muestras = muestras;
    return 1;
}

int audio_siguiente(Audio *a, BloqueAudio *bloque, char *error, size_t error_tam) {
    if (!a || a->terminado) return 0;

    for (;;) {
        int r = avcodec_receive_frame(a->codec, a->cuadro);

        if (r == 0) {
            int64_t ts = a->cuadro->best_effort_timestamp;
            if (ts == AV_NOPTS_VALUE) ts = a->cuadro->pts;

            if (!a->hay_base) {
                a->base_us = ts == AV_NOPTS_VALUE
                    ? 0
                    : av_rescale_q(ts, a->tiempo, AV_TIME_BASE_Q) - a->inicio_us;
                a->hay_base = 1;
            }

            int max = swr_get_out_samples(a->resampler, a->cuadro->nb_samples);
            int n = audio_convertir(a, a->cuadro, max, error, error_tam);
            av_frame_unref(a->cuadro);
            if (n < 0) return -1;

            if (recortar(a, n, bloque) == 1) return 1;
            if (a->terminado) return 0;
            continue;
        }

        if (r == AVERROR_EOF) {
            /* Vaciar lo que retenga el resampler. */
            int max = (int)swr_get_delay(a->resampler, AUDIO_HZ) + 64;
            int n = audio_convertir(a, NULL, max, error, error_tam);
            if (n < 0) return -1;
            a->terminado = 1;
            if (n > 0 && recortar(a, n, bloque) == 1) return 1;
            return 0;
        }

        if (r != AVERROR(EAGAIN)) {
            error_ffmpeg(error, error_tam, "al decodificar audio", r);
            return -1;
        }
        if (a->fin_entrada) {
            a->terminado = 1;
            return 0;
        }

        if (leer_paquete(a, error, error_tam) < 0) return -1;
    }
}
