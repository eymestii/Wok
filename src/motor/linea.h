#ifndef WOK_LINEA_H
#define WOK_LINEA_H

#include <stddef.h>
#include <stdint.h>

#include "modelo/proyecto.h"
#include "multimedia/audio.h"
#include "multimedia/lienzo.h"
#include "multimedia/video.h"

#define MOTOR_BLOQUE_AUDIO 1024

typedef struct Compositor Compositor;

typedef struct {
    int abierto;
    int terminado;
    Video *v;
    int ancho;
    int alto;
    size_t tam;
    uint8_t *buf_a;
    uint8_t *buf_b;
    uint8_t *ultimo;
    uint8_t *pendiente;
    int hay_ultimo;
    int hay_pendiente;
    int64_t ultimo_local_us;
    int64_t pendiente_local_us;
    int64_t origen_us;
    int64_t archivo_desde_us;
} ClipVideo;

typedef struct {
    int abierto;
    int terminado;
    Audio *a;
    float *buf;
    size_t cap;
    size_t n;
    int hay_bloque;
    int64_t bloque_local_inicio;
    int64_t siguiente_local;
    int64_t origen_us;
    int64_t archivo_desde_us;
} ClipAudio;

typedef struct {
    TipoPista tipo;
    ClipVideo *videos;
    ClipAudio *audios;
    size_t n_clips;
} PistaLinea;

typedef struct Linea {
    const Proyecto *proyecto;
    int ancho;
    int alto;
    PistaLinea *pistas;
    size_t n_pistas;
    Lienzo *lienzo;
    Compositor *compositor;
} Linea;

Linea *linea_crear(const Proyecto *p, int ancho, int alto,
                   char *error, size_t error_tam);
void linea_liberar(Linea *l);
void linea_reiniciar(Linea *l);

/* Compone el fotograma del timeline en `t_us`; `*nv12` vale hasta la próxima llamada. */
int linea_video(Linea *l, int64_t t_us, const uint8_t **nv12,
                char *error, size_t error_tam);

/* Mezcla `n` tramas estéreo a partir de la muestra global `g0`. */
int linea_audio(Linea *l, int64_t g0, int n, float *salida,
                char *error, size_t error_tam);

/* video_clip.c */
void clip_video_cerrar(ClipVideo *cv);
int clip_video_fotograma(ClipVideo *cv, const Clip *clip, int64_t local_us,
                         const uint8_t **salida, char *error, size_t error_tam);

/* audio_clip.c */
void clip_audio_cerrar(ClipAudio *ca);
int clip_audio_bloque(ClipAudio *ca, const Clip *clip,
                      int64_t lo_local, int64_t hi_local,
                      int64_t clip_start, int64_t g0, float *salida,
                      char *error, size_t error_tam);

/* linea_tiempo.c */
int64_t motor_total_muestras(int64_t dur_us);
int64_t motor_total_cuadros(int64_t dur_us, int fps);
int64_t motor_pts_cuadro(int64_t cuadro, int fps);

#endif
