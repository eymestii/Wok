#ifndef WOK_VIDEO_INTERNO_H
#define WOK_VIDEO_INTERNO_H

#include "video.h"

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>

struct Video {
    AVFormatContext *formato;
    AVCodecContext *codec;
    struct SwsContext *escala;
    AVPacket *paquete;
    AVFrame *cuadro;
    int pista;
    AVRational tiempo;
    int64_t inicio_us;
    int ancho;
    int alto;
    int64_t desde_us;
    int64_t hasta_us;
    int fin_entrada;
    int terminado;
    uint8_t *nv12;
    size_t nv12_tam;
};

/* video_convertir.c: AVFrame decodificado -> NV12 compacto en `salida`. */
int video_convertir(Video *v, const AVFrame *cuadro, int64_t pts_us,
                    Fotograma *salida, char *error, size_t error_tam);

#endif
