#ifndef WOK_AUDIO_H
#define WOK_AUDIO_H

#include <stddef.h>
#include <stdint.h>

#define AUDIO_HZ 48000
#define AUDIO_CANALES 2

typedef struct Audio Audio;

typedef struct {
    int64_t pts_us;        /* tiempo de la primera muestra, desde el inicio del archivo */
    int hz;                /* AUDIO_HZ */
    int canales;           /* AUDIO_CANALES */
    const float *pcm;      /* entrelazado: L R L R ... */
    size_t muestras;       /* tramas estéreo (cada una son 2 floats) */
} BloqueAudio;

/* Abre el MKV y prepara el audio de [desde_us, hasta_us) como f32 entrelazado
   a AUDIO_HZ / AUDIO_CANALES. NULL en error; el motivo queda en `error`. */
Audio *audio_abrir(const char *ruta, int64_t desde_us, int64_t hasta_us,
                   char *error, size_t error_tam);

/* 1 = bloque listo, 0 = fin del rango, -1 = error.
   `bloque->pcm` es válido hasta la próxima llamada o audio_cerrar. */
int audio_siguiente(Audio *a, BloqueAudio *bloque, char *error, size_t error_tam);

void audio_cerrar(Audio *a);

#endif
