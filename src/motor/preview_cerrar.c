#include "preview_interno.h"
#include "zoom.h"
#include <stdlib.h>

void preview_cerrar(Preview *pv) {
    if (!pv) return;

    if (pv->mutex_ok) {
        pthread_mutex_lock(&pv->mutex);
        pv->parar = 1;
        if (pv->cond_ok) pthread_cond_broadcast(&pv->cond);
        pthread_mutex_unlock(&pv->mutex);
    }

    if (pv->hilo_vivo) {
        pthread_join(pv->hilo, NULL);
        pv->hilo_vivo = 0;
    }

    if (pv->audio_abierto) {
        SDL_CloseAudioDevice(pv->audio_dev);
        pv->audio_abierto = 0;
    }
    if (pv->sdl_ok) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        pv->sdl_ok = 0;
    }

    zoom_render_liberar(pv->zoom);
    anillo_liberar(&pv->anillo);
    for (int i = 0; i < PV_COLA; i++) free(pv->cola[i].nv12);
    free(pv->presentacion);

    if (pv->cond_ok) pthread_cond_destroy(&pv->cond);
    if (pv->mutex_ok) pthread_mutex_destroy(&pv->mutex);
    free(pv);
}
