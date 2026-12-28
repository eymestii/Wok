#ifndef WOK_EDICION_H
#define WOK_EDICION_H

#include <stddef.h>
#include <stdint.h>

#include "proyecto.h"

#define EDICION_ZOOM_MIN 0.05f
#define EDICION_ZOOM_MAX 20.0f
#define EDICION_DESPLAZAMIENTO_MAX 1.0f

typedef struct {
    int64_t tiempo_us; /* tiempo dentro del archivo fuente */
    float zoom;        /* 1.0 = encaje, >1 acerca, <1 aleja */
    float desplazamiento_x;
    float desplazamiento_y;
} KeyframeZoom;

typedef struct Edicion Edicion;

Edicion *edicion_crear(void);
void edicion_liberar(Edicion *e);

/* Keyframes de zoom de un clip (identificado por ruta + desde + hasta). */
int edicion_keyframe_poner(Edicion *e, const Clip *clip,
                           int64_t tiempo_archivo_us, float zoom);
/* Fija zoom y desplazamientos del keyframe en `tiempo_archivo_us`. */
int edicion_keyframe_poner_encuadre(Edicion *e, const Clip *clip,
                                    int64_t tiempo_archivo_us,
                                    TransformacionEncuadre transformacion);
int edicion_keyframe_quitar(Edicion *e, const Clip *clip,
                            int64_t tiempo_archivo_us);
void edicion_keyframes_limpiar(Edicion *e, const Clip *clip);
float edicion_zoom_en(const Edicion *e, const Clip *clip,
                      int64_t tiempo_archivo_us);
/* Encuadre en `tiempo_archivo_us`: interpola keyframes si el clip está
   animado; si no tiene keyframes devuelve el encuadre fijo del clip. */
int edicion_encuadre_en(const Edicion *e, const Clip *clip,
                        int64_t tiempo_archivo_us,
                        TransformacionEncuadre *salida);
const KeyframeZoom *edicion_keyframes(const Edicion *e, const Clip *clip,
                                      size_t *n);

/* Divide el clip seleccionado en el cursor, sin tocar los archivos del modelo. */
int edicion_dividir_clip(Edicion *e, Pista *pista, int indice, int64_t t_us,
                         int *indice_derecho);

/* Elimina keyframes huérfanos de clips que ya no existen en el proyecto. */
void edicion_podar(Edicion *e, const Proyecto *p);

#endif
