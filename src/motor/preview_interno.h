#ifndef WOK_PREVIEW_INTERNO_H
#define WOK_PREVIEW_INTERNO_H

#include "linea.h"
#include "preview.h"

#include <pthread.h>

#include <SDL2/SDL.h>

#define PV_COLA 12
#define PV_ANILLO AUDIO_HZ /* 1 segundo de margen de audio */

typedef struct {
    int64_t pts_us;
    uint8_t *nv12;
} CuadroCola;

typedef struct {
    float *datos;
    size_t cap;   /* en tramas estéreo */
    size_t inicio;
    size_t n;
} Anillo;

typedef struct ZoomRender ZoomRender;

struct Preview {
    const Proyecto *proyecto;
    OyentePreview oyente;
    int ancho;
    int alto;
    int fps;
    int64_t dur_us;
    int64_t total_muestras;
    int64_t total_cuadros;

    SDL_AudioDeviceID audio_dev;
    int audio_abierto;
    int sdl_ok;

    pthread_mutex_t mutex;
    pthread_cond_t cond;
    int mutex_ok;
    int cond_ok;

    pthread_t hilo;
    int hilo_vivo;
    int parar;
    int pausado;
    int terminado;
    int fin_entregado;
    int error_hilo;
    int error_entregado;
    char error[256];

    int64_t reproducidas;   /* tramas consumidas por el callback de audio */
    int64_t inicio_muestra; /* muestra global donde arranca la reproducción */

    Anillo anillo;

    CuadroCola cola[PV_COLA];
    int cola_cabeza;
    int cola_n;
    uint8_t *presentacion;
    size_t presentacion_tam;

    int64_t cuadro_siguiente;
    int64_t muestra_siguiente;
    Linea *linea;
    ZoomRender *zoom;
};

/* preview_anillo.c */
int anillo_iniciar(Anillo *an, size_t cap);
void anillo_liberar(Anillo *an);
size_t anillo_libre(const Anillo *an);
size_t anillo_escribir(Anillo *an, const float *datos, size_t frames);
size_t anillo_leer(Anillo *an, float *destino, size_t frames);
void anillo_vaciar(Anillo *an);

/* preview_reloj.c */
void preview_audio_cb(void *ud, Uint8 *stream, int len);

/* preview_hilo.c */
void *preview_hilo(void *arg);

#endif
