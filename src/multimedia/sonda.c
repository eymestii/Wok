#include "sonda.h"

#include <string.h>

#include <libavformat/avformat.h>
#include <libavutil/avutil.h>

#include "error.h"

int sonda_archivo(const char *ruta, Sonda *s, char *error, size_t error_tam) {
    if (!ruta || !s) return -1;
    memset(s, 0, sizeof *s);

    AVFormatContext *formato = NULL;
    int r = avformat_open_input(&formato, ruta, NULL, NULL);
    if (r < 0) {
        error_ffmpeg(error, error_tam, "no se pudo abrir", r);
        return -1;
    }
    r = avformat_find_stream_info(formato, NULL);
    if (r < 0) {
        error_ffmpeg(error, error_tam, "sin información de pistas", r);
        avformat_close_input(&formato);
        return -1;
    }

    if (formato->duration != AV_NOPTS_VALUE && formato->duration > 0)
        s->duracion_us = formato->duration;

    int v = av_find_best_stream(formato, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    int a = av_find_best_stream(formato, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);
    s->tiene_video = v >= 0;
    s->tiene_audio = a >= 0;

    if (v >= 0) {
        AVStream *st = formato->streams[v];
        s->ancho = st->codecpar->width;
        s->alto = st->codecpar->height;
        if (st->avg_frame_rate.num > 0 && st->avg_frame_rate.den > 0)
            s->fps = av_q2d(st->avg_frame_rate);
        if (s->duracion_us <= 0 && st->duration != AV_NOPTS_VALUE)
            s->duracion_us = av_rescale_q(st->duration, st->time_base,
                                          AV_TIME_BASE_Q);
    }
    if (a >= 0 && s->duracion_us <= 0) {
        AVStream *st = formato->streams[a];
        if (st->duration != AV_NOPTS_VALUE)
            s->duracion_us = av_rescale_q(st->duration, st->time_base,
                                          AV_TIME_BASE_Q);
    }

    avformat_close_input(&formato);
    return 0;
}
