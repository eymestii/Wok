#ifndef WOK_PREVIEW_H
#define WOK_PREVIEW_H

#include <stddef.h>
#include <stdint.h>

#include "modelo/proyecto.h"
#include "multimedia/video.h"

typedef struct Preview Preview;

typedef struct {
    void (*fotograma)(void *ctx, const Fotograma *f);
    void (*fin)(void *ctx);
    void (*error)(void *ctx, const char *mensaje);
    void *ctx;
} OyentePreview;

Preview *preview_abrir(const Proyecto *p, const OyentePreview *oyente,
                       char *error, size_t error_tam);
int preview_reproducir(Preview *pv);
void preview_pausar(Preview *pv);
int preview_buscar(Preview *pv, int64_t us, char *error, size_t error_tam);

/* Llamar desde el hilo de la interfaz: entrega el fotograma que toca. */
void preview_actualizar(Preview *pv);

int64_t preview_posicion_us(Preview *pv);
int64_t preview_duracion_us(const Preview *pv);
void preview_cerrar(Preview *pv);

#endif
