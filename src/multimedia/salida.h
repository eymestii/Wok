#ifndef WOK_SALIDA_H
#define WOK_SALIDA_H

#include <stddef.h>
#include <stdint.h>

typedef struct Salida Salida;

/* Crea un MP4 (H.264 + AAC) en `ruta`. */
Salida *salida_abrir(const char *ruta, int ancho, int alto, int fps,
                     int hz, int canales, char *error, size_t error_tam);

/* Añade un fotograma NV12 con su pts (µs desde el inicio). */
int salida_video(Salida *s, int64_t pts_us, const uint8_t *nv12,
                 char *error, size_t error_tam);

/* Añade audio f32 entrelazado (48 kHz estéreo); `muestras` son tramas estéreo. */
int salida_audio(Salida *s, int64_t pts_us, const float *pcm, size_t muestras,
                 char *error, size_t error_tam);

/* Vacía codificadores, escribe el trailer y libera. Devuelve 0 o -1. */
int salida_cerrar(Salida *s, char *error, size_t error_tam);

#endif
