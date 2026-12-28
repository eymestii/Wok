#ifndef WOK_AUDIO_INTERNO_H
#define WOK_AUDIO_INTERNO_H

#include "audio.h"

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswresample/swresample.h>

struct Audio {
    AVFormatContext *formato;
    AVCodecContext *codec;
    SwrContext *resampler;
    AVPacket *paquete;
    AVFrame *cuadro;
    int pista;
    AVRational tiempo;
    int64_t inicio_us;
    int64_t desde_us;
    int64_t hasta_us;
    int fin_entrada;
    int terminado;
    int hay_base;
    int64_t base_us;      /* pts del primer sample generado */
    int64_t producidas;   /* samples generados desde `base_us` */
    float *pcm;
    size_t pcm_cap;       /* capacidad en tramas estéreo */
};

/* audio_convertir.c: AVFrame decodificado -> PCM f32 entrelazado en `a->pcm`.
   Con `cuadro == NULL` vacía lo que retenga el resampler.
   `max` es el máximo de tramas estéreo que se pueden producir.
   Devuelve las tramas producidas, o -1 en error. */
int audio_convertir(Audio *a, const AVFrame *cuadro, int max,
                    char *error, size_t error_tam);

#endif
