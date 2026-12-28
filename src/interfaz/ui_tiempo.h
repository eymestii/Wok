#ifndef WOK_UI_TIEMPO_H
#define WOK_UI_TIEMPO_H

#include <stddef.h>
#include <stdint.h>

/* Formatea una duración como m:ss o h:mm:ss. */
void ui_formatear_tiempo(int64_t us, char *salida, size_t tam);

/* Como ui_formatear_tiempo, pero añade décimas si el paso es menor de 1 s. */
void ui_formatear_tick(int64_t us, int64_t paso_us, char *salida, size_t tam);

#endif
