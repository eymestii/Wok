#include "video_interno.h"

#include "error.h"

int video_convertir(Video *v, const AVFrame *cuadro, int64_t pts_us,
                    Fotograma *salida, char *error, size_t error_tam) {
    /* El plano UV empieza justo después del plano Y; las filas van sin relleno. */
    uint8_t *destino[4] = {
        v->nv12,
        v->nv12 + (size_t)v->ancho * (size_t)v->alto,
        NULL, NULL,
    };
    int lineas[4] = { v->ancho, v->ancho, 0, 0 };

    int alto = sws_scale(
        v->escala,
        (const uint8_t *const *)cuadro->data, cuadro->linesize,
        0, cuadro->height, destino, lineas);
    if (alto < 0) {
        error_texto(error, error_tam, "fallo al convertir a NV12");
        return -1;
    }

    salida->pts_us = pts_us;
    salida->ancho = v->ancho;
    salida->alto = v->alto;
    salida->nv12 = v->nv12;
    salida->nv12_tam = v->nv12_tam;
    return 0;
}
