#include "nv12_rgb.h"

#include <stdlib.h>

#include <libavutil/pixfmt.h>
#include <libswscale/swscale.h>

#include "error.h"

struct Nv12Rgb {
    struct SwsContext *ctx;
    int ancho;
    int alto;
};

Nv12Rgb *nv12_rgb_crear(int ancho, int alto, char *error, size_t error_tam) {
    if (ancho <= 0 || alto <= 0) {
        error_texto(error, error_tam, "tamaño inválido: %dx%d", ancho, alto);
        return NULL;
    }
    Nv12Rgb *c = calloc(1, sizeof *c);
    if (!c) { error_texto(error, error_tam, "sin memoria"); return NULL; }
    c->ctx = sws_getContext(ancho, alto, AV_PIX_FMT_NV12,
                            ancho, alto, AV_PIX_FMT_BGR0,
                            SWS_BILINEAR, NULL, NULL, NULL);
    if (!c->ctx) {
        free(c);
        error_texto(error, error_tam, "no se pudo crear el conversor NV12->RGB");
        return NULL;
    }
    c->ancho = ancho;
    c->alto = alto;
    return c;
}

int nv12_rgb_convertir(Nv12Rgb *c, const uint8_t *nv12,
                       uint8_t *rgb, int stride, char *error, size_t error_tam) {
    if (!c || !nv12 || !rgb) return -1;
    const uint8_t *src[4] = {
        nv12,
        nv12 + (size_t)c->ancho * (size_t)c->alto,
        NULL, NULL,
    };
    int src_lineas[4] = { c->ancho, c->ancho, 0, 0 };
    uint8_t *dst[4] = { rgb, NULL, NULL, NULL };
    int dst_lineas[4] = { stride, 0, 0, 0 };
    int r = sws_scale(c->ctx, src, src_lineas, 0, c->alto, dst, dst_lineas);
    if (r < 0) {
        error_texto(error, error_tam, "fallo al convertir NV12 a RGB");
        return -1;
    }
    return 0;
}

void nv12_rgb_liberar(Nv12Rgb *c) {
    if (!c) return;
    sws_freeContext(c->ctx);
    free(c);
}
