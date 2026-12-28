#include "preview_interno.h"

#include <math.h>

#include "multimedia/error.h"

int preview_buscar(Preview *pv, int64_t us, char *error, size_t error_tam) {
    if (!pv) return -1;
    if (us < 0) us = 0;
    if (us > pv->dur_us) us = pv->dur_us;

    if (pv->audio_abierto) SDL_PauseAudioDevice(pv->audio_dev, 1);

    pthread_mutex_lock(&pv->mutex);
    pv->parar = 1;
    pthread_cond_broadcast(&pv->cond);
    pthread_mutex_unlock(&pv->mutex);

    if (pv->hilo_vivo) {
        pthread_join(pv->hilo, NULL);
        pv->hilo_vivo = 0;
    }

    Linea *nueva = linea_crear(pv->proyecto, pv->ancho, pv->alto,
                               error, error_tam);
    if (!nueva) return -1;
    linea_liberar(pv->linea);
    pv->linea = nueva;

    pthread_mutex_lock(&pv->mutex);
    anillo_vaciar(&pv->anillo);
    pv->cola_cabeza = 0;
    pv->cola_n = 0;
    pv->reproducidas = 0;
    pv->inicio_muestra = (int64_t)llround((double)us * AUDIO_HZ / 1000000.0);
    pv->terminado = 0;
    pv->fin_entregado = 0;
    pv->error_hilo = 0;
    pv->error_entregado = 0;
    pv->error[0] = '\0';
    pv->muestra_siguiente = pv->inicio_muestra;
    pv->cuadro_siguiente = (us * pv->fps + 999999) / 1000000;
    pv->parar = 0;
    pthread_mutex_unlock(&pv->mutex);

    if (pthread_create(&pv->hilo, NULL, preview_hilo, pv) != 0) {
        error_texto(error, error_tam, "no se pudo crear el hilo de vista previa");
        return -1;
    }
    pv->hilo_vivo = 1;

    int reanudar = 0;
    pthread_mutex_lock(&pv->mutex);
    if (!pv->pausado) {
        while (!pv->parar && !pv->terminado && !pv->error_hilo &&
               pv->cuadro_siguiente < pv->total_cuadros && pv->cola_n < 2) {
            pthread_cond_wait(&pv->cond, &pv->mutex);
        }
        reanudar = 1;
    }
    pthread_mutex_unlock(&pv->mutex);
    if (reanudar && pv->audio_abierto) SDL_PauseAudioDevice(pv->audio_dev, 0);
    return 0;
}
