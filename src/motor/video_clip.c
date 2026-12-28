#include "linea.h"

#include <stdlib.h>
#include <string.h>

#include "multimedia/error.h"

/* Al abrir a mitad de un clip se retrocede este margen para capturar el
   fotograma que ya estaba en pantalla. */
#define MARGEN_US 500000

static int cv_abrir(ClipVideo *cv, const Clip *clip, int64_t local_us,
                    char *error, size_t error_tam) {
    int64_t origen = local_us > MARGEN_US ? local_us - MARGEN_US : 0;
    int64_t desde = clip->desde_us + origen;
    /* 0x0 = tamaño nativo del archivo; el clip ya no se escala al lienzo. */
    int ancho = clip->ancho;
    int alto = clip->alto;

    if (desde >= clip->hasta_us) {
        cv->abierto = 1;
        cv->terminado = 1;
        return 0;
    }

    Video *v = video_abrir(clip->ruta, desde, clip->hasta_us, ancho, alto,
                           error, error_tam);
    if (!v) return -1;

    int ancho_real = video_ancho(v);
    int alto_real = video_alto(v);
    size_t tam = (size_t)ancho_real * (size_t)alto_real * 3 / 2;
    uint8_t *buf_a = malloc(tam);
    uint8_t *buf_b = malloc(tam);
    if (!buf_a || !buf_b) {
        video_cerrar(v);
        free(buf_a);
        free(buf_b);
        error_texto(error, error_tam, "sin memoria");
        return -1;
    }

    cv->v = v;
    cv->buf_a = buf_a;
    cv->buf_b = buf_b;
    cv->tam = tam;
    cv->ancho = ancho_real;
    cv->alto = alto_real;
    cv->origen_us = origen;
    cv->archivo_desde_us = desde;
    cv->abierto = 1;
    return 0;
}

void clip_video_cerrar(ClipVideo *cv) {
    if (!cv) return;
    if (cv->v) video_cerrar(cv->v);
    free(cv->buf_a);
    free(cv->buf_b);
    memset(cv, 0, sizeof *cv);
}

static int cv_siguiente(ClipVideo *cv, char *error, size_t error_tam) {
    if (cv->hay_pendiente || cv->terminado) return 0;

    Fotograma f;
    int r = video_siguiente(cv->v, &f, error, error_tam);
    if (r < 0) return -1;
    if (r == 0) { cv->terminado = 1; return 0; }

    uint8_t *libre = (cv->ultimo == cv->buf_a) ? cv->buf_b : cv->buf_a;
    memcpy(libre, f.nv12, cv->tam);
    cv->pendiente = libre;
    cv->pendiente_local_us = cv->origen_us + (f.pts_us - cv->archivo_desde_us);
    cv->hay_pendiente = 1;
    return 0;
}

int clip_video_fotograma(ClipVideo *cv, const Clip *clip, int64_t local_us,
                         const uint8_t **salida, char *error, size_t error_tam) {
    if (!cv->abierto) {
        if (cv_abrir(cv, clip, local_us, error, error_tam) < 0)
            return -1;
    }

    for (;;) {
        if (cv_siguiente(cv, error, error_tam) < 0) return -1;
        if (cv->hay_pendiente && cv->pendiente_local_us <= local_us) {
            cv->ultimo = cv->pendiente;
            cv->hay_ultimo = 1;
            cv->ultimo_local_us = cv->pendiente_local_us;
            cv->hay_pendiente = 0;
            continue;
        }
        break;
    }

    if (cv->hay_ultimo) {
        *salida = cv->ultimo;
        return 1;
    }
    return 0;
}
