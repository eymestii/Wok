#ifndef WOK_CLIP_H
#define WOK_CLIP_H

#include <stddef.h>
#include <stdint.h>

#define MODELO_RUTA_MAX 1024

typedef struct {
    float zoom;              /* 1.0 = encaje completo, >1 acerca, <1 aleja */
    float desplazamiento_x;  /* normalizado al ancho del lienzo */
    float desplazamiento_y;  /* normalizado al alto del lienzo */
} TransformacionEncuadre;

typedef struct {
    char ruta[MODELO_RUTA_MAX];
    int64_t desde_us;   /* inicio dentro del archivo fuente */
    int64_t hasta_us;   /* fin dentro del archivo fuente (exclusivo) */
    int64_t inicio_us;  /* posición en la línea de tiempo */
    int ancho;          /* 0 = tamaño original (solo vídeo) */
    int alto;           /* 0 = tamaño original (solo vídeo) */
    float volumen;      /* 1.0 = normal (solo audio) */
    TransformacionEncuadre encuadre; /* encuadre fijo (sin animación) */
} Clip;

int64_t clip_duracion_us(const Clip *c);
int64_t clip_fin_us(const Clip *c);
int clip_valido(const Clip *c, int es_video);

#endif
