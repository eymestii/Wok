#ifndef WOK_ZOOM_H
#define WOK_ZOOM_H

#include <stddef.h>
#include <stdint.h>

#include "linea.h"
#include "modelo/edicion.h"

typedef struct ZoomRender ZoomRender;

ZoomRender *zoom_render_crear(const Edicion *ed);
void zoom_render_liberar(ZoomRender *zr);

/* Igual que linea_video(), pero aplica el zoom de los keyframes de `ed`. */
int zoom_linea_video(ZoomRender *zr, Linea *l, int64_t t_us,
                     const uint8_t **nv12, char *error, size_t error_tam);

#endif
