#include "video_interno.h"

#include "error.h"

/* Lee paquetes hasta enviar uno de vídeo al decodificador.
   Al acabar el archivo, envía el vaciado (NULL) y marca `fin_entrada`. */
static int leer_paquete(Video *v, char *error, size_t error_tam) {
    for (;;) {
        int r = av_read_frame(v->formato, v->paquete);

        if (r == AVERROR_EOF) {
            v->fin_entrada = 1;
            avcodec_send_packet(v->codec, NULL);
            return 0;
        }
        if (r < 0) {
            error_ffmpeg(error, error_tam, "al leer el archivo", r);
            return -1;
        }
        if (v->paquete->stream_index != v->pista) {
            av_packet_unref(v->paquete);
            continue;
        }

        r = avcodec_send_packet(v->codec, v->paquete);
        av_packet_unref(v->paquete);
        if (r == AVERROR_EOF) {
            v->fin_entrada = 1;
            return 0;
        }
        if (r < 0) {
            error_ffmpeg(error, error_tam, "al enviar el paquete", r);
            return -1;
        }
        return 0;
    }
}

int video_siguiente(Video *v, Fotograma *fotograma, char *error, size_t error_tam) {
    if (!v || v->terminado) return 0;

    for (;;) {
        int r = avcodec_receive_frame(v->codec, v->cuadro);

        if (r == 0) {
            int64_t ts = v->cuadro->best_effort_timestamp;
            if (ts == AV_NOPTS_VALUE) ts = v->cuadro->pts;
            int64_t pts_us = ts == AV_NOPTS_VALUE
                ? 0
                : av_rescale_q(ts, v->tiempo, AV_TIME_BASE_Q) - v->inicio_us;

            if (pts_us < v->desde_us) { av_frame_unref(v->cuadro); continue; }
            if (pts_us >= v->hasta_us) {
                av_frame_unref(v->cuadro);
                v->terminado = 1;
                return 0;
            }

            int convertido = video_convertir(v, v->cuadro, pts_us, fotograma, error, error_tam);
            av_frame_unref(v->cuadro);
            return convertido < 0 ? -1 : 1;
        }

        if (r == AVERROR_EOF) {
            v->terminado = 1;
            return 0;
        }
        if (r != AVERROR(EAGAIN)) {
            error_ffmpeg(error, error_tam, "al decodificar vídeo", r);
            return -1;
        }
        if (v->fin_entrada) {
            v->terminado = 1;
            return 0;
        }

        if (leer_paquete(v, error, error_tam) < 0) return -1;
    }
}
