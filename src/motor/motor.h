#ifndef WOK_MOTOR_H
#define WOK_MOTOR_H

#include <stddef.h>

#include "modelo/proyecto.h"

typedef void (*MotorProgreso)(void *ctx, double fraccion);

/* Exporta el proyecto a un MP4 (H.264 + AAC). Devuelve 0 o -1. */
int motor_exportar(const Proyecto *p, const char *ruta_salida,
                   MotorProgreso progreso, void *ctx,
                   char *error, size_t error_tam);

#endif
