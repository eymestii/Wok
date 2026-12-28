#include "video_interno.h"

#include <stdlib.h>

#include "error.h"

Video *video_abrir(const char *ruta, int64_t desde_us, int64_t hasta_us,
                   int ancho, int alto, char *error, size_t error_tam) {
    int nativo = ancho == 0 && alto == 0;
    if (!nativo && (ancho <= 0 || alto <= 0 || ancho % 2 || alto % 2)) {
        error_texto(error, error_tam, "tamaño inválido: %dx%d", ancho, alto);
        return NULL;
    }
    if (hasta_us <= desde_us) {
        error_texto(error, error_tam, "rango vacío");
        return NULL;
    }

    Video *v = calloc(1, sizeof *v);
    if (!v) {
        error_texto(error, error_tam, "sin memoria");
        return NULL;
    }

    const AVCodec *decodificador = NULL;
    int r = avformat_open_input(&v->formato, ruta, NULL, NULL);
    if (r < 0) { error_ffmpeg(error, error_tam, "no se pudo abrir", r); goto fallo; }

    r = avformat_find_stream_info(v->formato, NULL);
    if (r < 0) { error_ffmpeg(error, error_tam, "sin información de pistas", r); goto fallo; }

    v->pista = av_find_best_stream(v->formato, AVMEDIA_TYPE_VIDEO, -1, -1, &decodificador, 0);
    if (v->pista < 0) {
        error_texto(error, error_tam, "el archivo no tiene pista de vídeo");
        goto fallo;
    }

    AVStream *flujo = v->formato->streams[v->pista];
    v->tiempo = flujo->time_base;
    /* Se usa el inicio del contenedor para que audio y vídeo compartan reloj. */
    if (v->formato->start_time != AV_NOPTS_VALUE)
        v->inicio_us = v->formato->start_time;
    else if (flujo->start_time != AV_NOPTS_VALUE)
        v->inicio_us = av_rescale_q(flujo->start_time, flujo->time_base, AV_TIME_BASE_Q);
    else
        v->inicio_us = 0;

    v->codec = avcodec_alloc_context3(decodificador);
    if (!v->codec) { error_texto(error, error_tam, "sin memoria"); goto fallo; }

    r = avcodec_parameters_to_context(v->codec, flujo->codecpar);
    if (r < 0) { error_ffmpeg(error, error_tam, "parámetros del decodificador", r); goto fallo; }

    r = avcodec_open2(v->codec, decodificador, NULL);
    if (r < 0) { error_ffmpeg(error, error_tam, "no se pudo abrir el decodificador", r); goto fallo; }

    if (nativo) {
        ancho = v->codec->width & ~1;
        alto = v->codec->height & ~1;
        if (ancho < 2 || alto < 2) {
            error_texto(error, error_tam, "tamaño de vídeo inválido: %dx%d",
                        v->codec->width, v->codec->height);
            goto fallo;
        }
    }

    if (desde_us > 0) {
        int64_t ts = av_rescale_q(v->inicio_us + desde_us, AV_TIME_BASE_Q, v->tiempo);
        r = av_seek_frame(v->formato, v->pista, ts, AVSEEK_FLAG_BACKWARD);
        if (r < 0) { error_ffmpeg(error, error_tam, "no se pudo buscar el inicio", r); goto fallo; }
        avcodec_flush_buffers(v->codec);
    }

    v->escala = sws_getContext(
        v->codec->width, v->codec->height, v->codec->pix_fmt,
        ancho, alto, AV_PIX_FMT_NV12,
        SWS_BILINEAR, NULL, NULL, NULL);
    if (!v->escala) {
        error_texto(error, error_tam, "no se pudo crear el escalador");
        goto fallo;
    }

    v->paquete = av_packet_alloc();
    v->cuadro = av_frame_alloc();
    v->nv12_tam = (size_t)ancho * (size_t)alto * 3 / 2;
    v->nv12 = malloc(v->nv12_tam);
    if (!v->paquete || !v->cuadro || !v->nv12) {
        error_texto(error, error_tam, "sin memoria");
        goto fallo;
    }

    v->ancho = ancho;
    v->alto = alto;
    v->desde_us = desde_us;
    v->hasta_us = hasta_us;
    return v;

fallo:
    video_cerrar(v);
    return NULL;
}

int video_ancho(const Video *v) {
    return v ? v->ancho : 0;
}

int video_alto(const Video *v) {
    return v ? v->alto : 0;
}
