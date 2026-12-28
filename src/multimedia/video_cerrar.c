#include "video_interno.h"

#include <stdlib.h>

void video_cerrar(Video *v) {
    if (!v) return;

    sws_freeContext(v->escala);
    av_frame_free(&v->cuadro);
    av_packet_free(&v->paquete);
    avcodec_free_context(&v->codec);
    avformat_close_input(&v->formato);
    free(v->nv12);
    free(v);
}
