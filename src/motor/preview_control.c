#include "preview_interno.h"

int preview_reproducir(Preview *pv) {
    if (!pv) return -1;
    pthread_mutex_lock(&pv->mutex);
    pv->pausado = 0;
    /* Esperar a que haya unos cuadros listos antes de arrancar el reloj,
       para no perder el principio mientras se abren los decodificadores. */
    while (!pv->parar && !pv->terminado && !pv->error_hilo &&
           pv->cuadro_siguiente < pv->total_cuadros && pv->cola_n < 2) {
        pthread_cond_wait(&pv->cond, &pv->mutex);
    }
    pthread_mutex_unlock(&pv->mutex);
    if (pv->audio_abierto) SDL_PauseAudioDevice(pv->audio_dev, 0);
    return 0;
}

void preview_pausar(Preview *pv) {
    if (!pv) return;
    pthread_mutex_lock(&pv->mutex);
    pv->pausado = 1;
    pthread_mutex_unlock(&pv->mutex);
    if (pv->audio_abierto) SDL_PauseAudioDevice(pv->audio_dev, 1);
}

int64_t preview_posicion_us(Preview *pv) {
    if (!pv) return 0;
    pthread_mutex_lock(&pv->mutex);
    int64_t us = (pv->inicio_muestra + pv->reproducidas) * 1000000 / AUDIO_HZ;
    pthread_mutex_unlock(&pv->mutex);
    if (us > pv->dur_us) us = pv->dur_us;
    return us;
}

int64_t preview_duracion_us(const Preview *pv) {
    return pv ? pv->dur_us : 0;
}
