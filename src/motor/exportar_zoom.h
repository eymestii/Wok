#ifndef WOK_EXPORTAR_ZOOM_H
#define WOK_EXPORTAR_ZOOM_H

#include "motor.h"
#include "modelo/edicion.h"

/* Como motor_exportar(), pero aplica los keyframes de zoom de `ed`. */
int motor_exportar_edicion(const Proyecto *p, const Edicion *ed,
                           const char *ruta_salida,
                           MotorProgreso progreso, void *ctx,
                           char *error, size_t error_tam);

#endif
