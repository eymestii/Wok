#include "audio_interno.h"

#include <stdlib.h>

void audio_cerrar(Audio *a) {
    if (!a) return;

    swr_free(&a->resampler);
    av_frame_free(&a->cuadro);
    av_packet_free(&a->paquete);
    avcodec_free_context(&a->codec);
    avformat_close_input(&a->formato);
    free(a->pcm);
    free(a);
}
