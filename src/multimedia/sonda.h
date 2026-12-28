#ifndef WOK_SONDA_H
#define WOK_SONDA_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int64_t duracion_us;
    int tiene_video;
    int tiene_audio;
    int ancho;
    int alto;
    double fps;
} Sonda;

/* Lee los metadatos del archivo sin decodificarlo. */
int sonda_archivo(const char *ruta, Sonda *s, char *error, size_t error_tam);

#endif
