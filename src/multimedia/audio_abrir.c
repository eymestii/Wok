#include "audio_interno.h"

#include <stdlib.h>

#include "error.h"

Audio *audio_abrir(const char *ruta, int64_t desde_us, int64_t hasta_us,
                   char *error, size_t error_tam) {
    if (hasta_us <= desde_us) {
        error_texto(error, error_tam, "rango vacío");
        return NULL;
    }

    Audio *a = calloc(1, sizeof *a);
    if (!a) {
        error_texto(error, error_tam, "sin memoria");
        return NULL;
    }

    const AVCodec *decodificador = NULL;
    int r = avformat_open_input(&a->formato, ruta, NULL, NULL);
    if (r < 0) { error_ffmpeg(error, error_tam, "no se pudo abrir", r); goto fallo; }

    r = avformat_find_stream_info(a->formato, NULL);
    if (r < 0) { error_ffmpeg(error, error_tam, "sin información de pistas", r); goto fallo; }

    a->pista = av_find_best_stream(a->formato, AVMEDIA_TYPE_AUDIO, -1, -1, &decodificador, 0);
    if (a->pista < 0) {
        error_texto(error, error_tam, "el archivo no tiene pista de audio");
        goto fallo;
    }

    AVStream *flujo = a->formato->streams[a->pista];
    a->tiempo = flujo->time_base;
    /* Se usa el inicio del contenedor para que audio y vídeo compartan reloj. */
    if (a->formato->start_time != AV_NOPTS_VALUE)
        a->inicio_us = a->formato->start_time;
    else if (flujo->start_time != AV_NOPTS_VALUE)
        a->inicio_us = av_rescale_q(flujo->start_time, flujo->time_base, AV_TIME_BASE_Q);
    else
        a->inicio_us = 0;

    a->codec = avcodec_alloc_context3(decodificador);
    if (!a->codec) { error_texto(error, error_tam, "sin memoria"); goto fallo; }

    r = avcodec_parameters_to_context(a->codec, flujo->codecpar);
    if (r < 0) { error_ffmpeg(error, error_tam, "parámetros del decodificador", r); goto fallo; }

    r = avcodec_open2(a->codec, decodificador, NULL);
    if (r < 0) { error_ffmpeg(error, error_tam, "no se pudo abrir el decodificador", r); goto fallo; }

    AVChannelLayout salida;
    av_channel_layout_default(&salida, AUDIO_CANALES);
    r = swr_alloc_set_opts2(
        &a->resampler,
        &salida, AV_SAMPLE_FMT_FLT, AUDIO_HZ,
        &a->codec->ch_layout, a->codec->sample_fmt, a->codec->sample_rate,
        0, NULL);
    av_channel_layout_uninit(&salida);
    if (r < 0) {
        error_ffmpeg(error, error_tam, "no se pudo crear el conversor de audio", r);
        goto fallo;
    }

    r = swr_init(a->resampler);
    if (r < 0) {
        error_ffmpeg(error, error_tam, "no se pudo iniciar el conversor de audio", r);
        goto fallo;
    }

    if (desde_us > 0) {
        int64_t ts = av_rescale_q(a->inicio_us + desde_us, AV_TIME_BASE_Q, a->tiempo);
        r = av_seek_frame(a->formato, a->pista, ts, AVSEEK_FLAG_BACKWARD);
        if (r < 0) { error_ffmpeg(error, error_tam, "no se pudo buscar el inicio", r); goto fallo; }
        avcodec_flush_buffers(a->codec);
    }

    a->paquete = av_packet_alloc();
    a->cuadro = av_frame_alloc();
    if (!a->paquete || !a->cuadro) {
        error_texto(error, error_tam, "sin memoria");
        goto fallo;
    }

    a->desde_us = desde_us;
    a->hasta_us = hasta_us;
    return a;

fallo:
    audio_cerrar(a);
    return NULL;
}
