#ifndef WOK_COMPOSITOR_H
#define WOK_COMPOSITOR_H

#include <stddef.h>
#include <stdint.h>

#include "multimedia/lienzo.h"

typedef struct Compositor Compositor;

Compositor *compositor_crear(void);
void compositor_liberar(Compositor *c);

/* Dibuja un fotograma NV12 (video_ancho x video_alto) sobre `lienzo`
   manteniendo su relación de aspecto (encaje contain) y aplicando la escala
   relativa y los desplazamientos normalizados de encuadre.h.
   Las zonas del lienzo fuera del vídeo no se tocan. */
int compositor_frame(Compositor *c, Lienzo *lienzo,
                     const uint8_t *nv12, int video_ancho, int video_alto,
                     float escala, float desplazamiento_x,
                     float desplazamiento_y,
                     char *error, size_t error_tam);

#endif
