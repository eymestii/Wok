#include "compositor.h"

#include <stdlib.h>
#include <string.h>

#include <libswscale/swscale.h>

#include "encuadre.h"
#include "multimedia/error.h"

#define COMPOSITOR_CACHE 8

typedef struct {
    int sw;
    int sh;
    int dw;
    int dh;
    unsigned long uso;
    struct SwsContext *ctx;
} CacheSws;

struct Compositor {
    uint8_t *buf;
    size_t cap;
    unsigned long reloj;
    CacheSws cache[COMPOSITOR_CACHE];
};

Compositor *compositor_crear(void) {
    return calloc(1, sizeof(Compositor));
}

void compositor_liberar(Compositor *c) {
    if (!c) return;
    for (int i = 0; i < COMPOSITOR_CACHE; i++)
        if (c->cache[i].ctx) sws_freeContext(c->cache[i].ctx);
    free(c->buf);
    free(c);
}

static struct SwsContext *obtener_sws(Compositor *c, int sw, int sh,
                                      int dw, int dh,
                                      char *error, size_t error_tam) {
    CacheSws *libre = NULL;
    CacheSws *viejo = &c->cache[0];

    for (int i = 0; i < COMPOSITOR_CACHE; i++) {
        CacheSws *entrada = &c->cache[i];
        if (!entrada->ctx) {
            if (!libre) libre = entrada;
            continue;
        }
        if (entrada->sw == sw && entrada->sh == sh &&
            entrada->dw == dw && entrada->dh == dh) {
            entrada->uso = ++c->reloj;
            return entrada->ctx;
        }
        if (entrada->uso < viejo->uso) viejo = entrada;
    }

    CacheSws *slot = libre ? libre : viejo;
    if (slot->ctx) {
        sws_freeContext(slot->ctx);
        slot->ctx = NULL;
    }

    struct SwsContext *ctx = sws_getContext(sw, sh, AV_PIX_FMT_NV12,
                                            dw, dh, AV_PIX_FMT_NV12,
                                            SWS_BILINEAR, NULL, NULL, NULL);
    if (!ctx) {
        error_texto(error, error_tam,
                    "no se pudo crear el escalador %dx%d -> %dx%d",
                    sw, sh, dw, dh);
        return NULL;
    }

    slot->sw = sw;
    slot->sh = sh;
    slot->dw = dw;
    slot->dh = dh;
    slot->ctx = ctx;
    slot->uso = ++c->reloj;
    return ctx;
}

int compositor_frame(Compositor *c, Lienzo *lienzo,
                     const uint8_t *nv12, int video_ancho, int video_alto,
                     float escala, float desplazamiento_x,
                     float desplazamiento_y,
                     char *error, size_t error_tam) {
    if (!c || !lienzo || !nv12 || video_ancho <= 0 || video_alto <= 0) {
        error_texto(error, error_tam, "fotograma inválido para componer");
        return -1;
    }

    Encuadre encuadre = {
        video_ancho, video_alto,
        lienzo_ancho(lienzo), lienzo_alto(lienzo),
        escala, desplazamiento_x, desplazamiento_y,
    };
    EncuadreRect r;
    if (encuadre_calcular(&encuadre, &r) < 0) {
        error_texto(error, error_tam, "encuadre inválido (%dx%d)",
                    video_ancho, video_alto);
        return -1;
    }
    if (r.ancho <= 0 || r.alto <= 0) return 0;

    int procedencia_completa = r.origen_x == 0 && r.origen_y == 0 &&
                               r.origen_ancho == video_ancho &&
                               r.origen_alto == video_alto;
    int destino_completo = r.x == 0 && r.y == 0 &&
                           r.ancho == lienzo_ancho(lienzo) &&
                           r.alto == lienzo_alto(lienzo);
    if (procedencia_completa && destino_completo) {
        lienzo_pegar(lienzo, nv12, video_ancho, video_alto, 0, 0);
        return 0;
    }

    size_t necesario = (size_t)r.ancho * (size_t)r.alto * 3 / 2;
    if (c->cap < necesario) {
        uint8_t *nuevo = realloc(c->buf, necesario);
        if (!nuevo) {
            error_texto(error, error_tam, "sin memoria para componer");
            return -1;
        }
        c->buf = nuevo;
        c->cap = necesario;
    }

    const uint8_t *src_y = nv12
        + (size_t)r.origen_y * (size_t)video_ancho
        + (size_t)r.origen_x;
    const uint8_t *src_uv = nv12
        + (size_t)video_ancho * (size_t)video_alto
        + (size_t)(r.origen_y / 2) * (size_t)video_ancho
        + (size_t)r.origen_x;
    const uint8_t *src_datos[4] = { src_y, src_uv, NULL, NULL };
    int src_lineas[4] = { video_ancho, video_ancho, 0, 0 };

    uint8_t *dst_y = c->buf;
    uint8_t *dst_uv = c->buf + (size_t)r.ancho * (size_t)r.alto;
    uint8_t *dst_datos[4] = { dst_y, dst_uv, NULL, NULL };
    int dst_lineas[4] = { r.ancho, r.ancho, 0, 0 };

    struct SwsContext *ctx = obtener_sws(c, r.origen_ancho, r.origen_alto,
                                         r.ancho, r.alto, error, error_tam);
    if (!ctx) return -1;

    int escaladas = sws_scale(ctx, src_datos, src_lineas, 0, r.origen_alto,
                              dst_datos, dst_lineas);
    if (escaladas != r.alto) {
        error_texto(error, error_tam, "escalado incompleto (%d/%d)",
                    escaladas, r.alto);
        return -1;
    }

    lienzo_pegar(lienzo, c->buf, r.ancho, r.alto, r.x, r.y);
    return 0;
}
