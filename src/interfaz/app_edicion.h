#ifndef WOK_APP_EDICION_H
#define WOK_APP_EDICION_H

#include "app.h"
#include "modelo/edicion.h"

/* Divide el clip seleccionado en la posición del cursor. 0 = hecho. */
int app_cortar_en_cursor(App *app);

/* Fija el zoom absoluto en el cursor: en el encuadre fijo del clip o en el
   keyframe correspondiente si el clip está animado. 0 = hecho. */
int app_poner_zoom_en_cursor(App *app, float zoom);

/* Quita el keyframe más cercano al cursor (dentro de un fotograma). */
int app_keyframe_quitar_en_cursor(App *app);

/* 1 si el clip de vídeo seleccionado tiene animación por keyframes. */
int app_clip_animado(const App *app);

/* Activa o desactiva la animación del clip seleccionado en el cursor.
   Al desactivarla, el encuadre visible en el cursor pasa a ser el fijo. */
int app_poner_animacion_en_cursor(App *app, int activar);

/* 1 si hay un keyframe del clip seleccionado en el cursor (± 1 fotograma). */
int app_hay_keyframe_en_cursor(const App *app);

/* Zoom interpolado del clip seleccionado en el cursor (1.0 si no aplica). */
float app_zoom_en_cursor(const App *app);

/* Encuadre interpolado del clip seleccionado en el cursor. Devuelve -1 si no
   hay clip de vídeo seleccionado o el cursor cae fuera de él. */
int app_encuadre_en_cursor(const App *app, TransformacionEncuadre *salida);

/* Multiplica el zoom actual por `factor` creando/actualizando el keyframe
   correspondiente al cursor. Conserva el desplazamiento. 0 = hecho. */
int app_ajustar_zoom_en_cursor(App *app, float factor);

/* Suma `dx`/`dy` normalizados al desplazamiento actual creando/actualizando
   el keyframe correspondiente al cursor. Conserva el zoom. 0 = hecho. */
int app_mover_encuadre_en_cursor(App *app, float dx, float dy);

/* Pone los desplazamientos a 0 conservando el zoom actual. 0 = hecho. */
int app_centrar_encuadre_en_cursor(App *app);

const Clip *app_clip_seleccionado(const App *app);

#endif
