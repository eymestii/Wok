#ifndef WOK_NV12_RGB_H
#define WOK_NV12_RGB_H

#include <stddef.h>
#include <stdint.h>

typedef struct Nv12Rgb Nv12Rgb;

Nv12Rgb *nv12_rgb_crear(int ancho, int alto, char *error, size_t error_tam);
/* Convierte NV12 compacto a BGRX (CAIRO_FORMAT_RGB24) con `stride` bytes. */
int nv12_rgb_convertir(Nv12Rgb *c, const uint8_t *nv12,
                       uint8_t *rgb, int stride, char *error, size_t error_tam);
void nv12_rgb_liberar(Nv12Rgb *c);

#endif
