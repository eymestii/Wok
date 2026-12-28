#include "preview_interno.h"
#include "preview_zoom.h"
#include <stdlib.h>
#include <string.h>

#include "multimedia/error.h"

Preview *preview_abrir(const Proyecto *p, const OyentePreview *oyente,
                       char *error, size_t error_tam) {
    if (!p) {
        error_texto(error, error_tam, "proyecto nulo");
        return NULL;
    }
    if (p->ancho <= 0 || p->alto <= 0 || p->fps <= 0) {
        error_texto(error, error_tam, "configuración de salida inválida");
        return NULL;
    }

    int64_t dur_us = proyecto_duracion_us(p);
    if (dur_us <= 0) {
        error_texto(error, error_tam, "el proyecto está vacío");
        return NULL;
    }

    Preview *pv = calloc(1, sizeof *pv);
    if (!pv) { error_texto(error, error_tam, "sin memoria"); return NULL; }

    pv->proyecto = p;
    if (oyente) pv->oyente = *oyente;
    pv->ancho = p->ancho;
    pv->alto = p->alto;
    pv->fps = p->fps;
    pv->dur_us = dur_us;
    pv->total_muestras = motor_total_muestras(dur_us);
    pv->total_cuadros = motor_total_cuadros(dur_us, p->fps);
    pv->presentacion_tam = (size_t)p->ancho * (size_t)p->alto * 3 / 2;
    pv->pausado = 1;

    if (pthread_mutex_init(&pv->mutex, NULL) != 0) {
        error_texto(error, error_tam, "no se pudo crear el mutex");
        goto fallo;
    }
    pv->mutex_ok = 1;
    if (pthread_cond_init(&pv->cond, NULL) != 0) {
        error_texto(error, error_tam, "no se pudo crear la condición");
        goto fallo;
    }
    pv->cond_ok = 1;

    pv->presentacion = malloc(pv->presentacion_tam);
    if (!pv->presentacion) { error_texto(error, error_tam, "sin memoria"); goto fallo; }
    for (int i = 0; i < PV_COLA; i++) {
        pv->cola[i].nv12 = malloc(pv->presentacion_tam);
        if (!pv->cola[i].nv12) { error_texto(error, error_tam, "sin memoria"); goto fallo; }
    }
    if (anillo_iniciar(&pv->anillo, PV_ANILLO) < 0) {
        error_texto(error, error_tam, "sin memoria");
        goto fallo;
    }

    pv->linea = linea_crear(p, p->ancho, p->alto, error, error_tam);
    if (!pv->linea) goto fallo;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        error_texto(error, error_tam, "SDL audio: %s", SDL_GetError());
        goto fallo;
    }
    pv->sdl_ok = 1;

    SDL_AudioSpec quiero;
    memset(&quiero, 0, sizeof quiero);
    quiero.freq = AUDIO_HZ;
    quiero.format = AUDIO_F32SYS;
    quiero.channels = AUDIO_CANALES;
    quiero.samples = 1024;
    quiero.callback = preview_audio_cb;
    quiero.userdata = pv;

    pv->audio_dev = SDL_OpenAudioDevice(NULL, 0, &quiero, NULL, 0);
    if (pv->audio_dev == 0) {
        error_texto(error, error_tam, "SDL audio: %s", SDL_GetError());
        goto fallo;
    }
    pv->audio_abierto = 1;
    preview_zoom_iniciar(pv);
    if (pthread_create(&pv->hilo, NULL, preview_hilo, pv) != 0) {
        error_texto(error, error_tam, "no se pudo crear el hilo de vista previa");
        goto fallo;
    }
    pv->hilo_vivo = 1;
    return pv;

fallo:
    preview_cerrar(pv);
    return NULL;
}
