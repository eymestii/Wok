#ifndef WOK_VIDEO_H
#define WOK_VIDEO_H

#include <stddef.h>
#include <stdint.h>

typedef struct Video Video;

typedef struct {
    int64_t pts_us;        /* tiempo desde el inicio del archivo */
    int ancho;
    int alto;
    const uint8_t *nv12;   /* Y (ancho*alto) seguido de UV (ancho*alto/2), sin relleno */
    size_t nv12_tam;
} Fotograma;

/* Abre el MKV y prepara los fotogramas con pts en [desde_us, hasta_us),
   escalados a ancho x alto. Si ancho y alto son 0, conserva el tamaño nativo
   del vídeo (redondeado a píxeles pares). NULL en error; el motivo queda en
   `error`. */
Video *video_abrir(const char *ruta, int64_t desde_us, int64_t hasta_us,
                   int ancho, int alto, char *error, size_t error_tam);

/* Tamaño real de los fotogramas que entrega el vídeo abierto. */
int video_ancho(const Video *v);
int video_alto(const Video *v);

/* 1 = fotograma listo, 0 = fin del rango, -1 = error.
   `fotograma->nv12` es válido hasta la próxima llamada o video_cerrar. */
int video_siguiente(Video *v, Fotograma *fotograma, char *error, size_t error_tam);

void video_cerrar(Video *v);

#endif
