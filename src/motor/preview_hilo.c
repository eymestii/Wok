#include "preview_interno.h"
#include "zoom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void hilo_error(Preview *pv, const char *msg) {
    pthread_mutex_lock(&pv->mutex);
    snprintf(pv->error, sizeof pv->error, "%s", msg ? msg : "error");
    pv->error_hilo = 1;
    pv->terminado = 1;
    pthread_cond_broadcast(&pv->cond);
    pthread_mutex_unlock(&pv->mutex);
}

void *preview_hilo(void *arg) {
    Preview *pv = arg;
    float *mezcla = malloc((size_t)MOTOR_BLOQUE_AUDIO * AUDIO_CANALES * sizeof *mezcla);
    if (!mezcla) {
        hilo_error(pv, "sin memoria");
        return NULL;
    }
    char err[256] = {0};

    for (;;) {
        int hacer_audio = 0;
        int hacer_video = 0;
        int fin = 0;
        int n = 0;
        int64_t pos_a = 0;
        int64_t pos_v = 0;

        pthread_mutex_lock(&pv->mutex);
        for (;;) {
            if (pv->parar) break;

            int quedan_a = pv->muestra_siguiente < pv->total_muestras;
            int quedan_v = pv->cuadro_siguiente < pv->total_cuadros;
            if (!quedan_a && !quedan_v) {
                pv->terminado = 1;
                pthread_cond_broadcast(&pv->cond);
                fin = 1;
                break;
            }

            int puede_a = 0;
            if (quedan_a) {
                int64_t resta = pv->total_muestras - pv->muestra_siguiente;
                size_t necesita = (size_t)(resta < MOTOR_BLOQUE_AUDIO
                                           ? resta : MOTOR_BLOQUE_AUDIO);
                puede_a = anillo_libre(&pv->anillo) >= necesita;
            }
            int puede_v = quedan_v && pv->cola_n < PV_COLA;

            if (puede_a || puede_v) {
                if (puede_a) {
                    hacer_audio = 1;
                    pos_a = pv->muestra_siguiente;
                    int64_t resta = pv->total_muestras - pos_a;
                    n = (int)(resta < MOTOR_BLOQUE_AUDIO ? resta : MOTOR_BLOQUE_AUDIO);
                } else {
                    hacer_video = 1;
                    pos_v = pv->cuadro_siguiente;
                }
                break;
            }
            pthread_cond_wait(&pv->cond, &pv->mutex);
        }
        if (fin || pv->parar) {
            pthread_mutex_unlock(&pv->mutex);
            break;
        }
        pthread_mutex_unlock(&pv->mutex);

        if (hacer_audio) {
            if (linea_audio(pv->linea, pos_a, n, mezcla, err, sizeof err) < 0) {
                hilo_error(pv, err);
                break;
            }
            pthread_mutex_lock(&pv->mutex);
            anillo_escribir(&pv->anillo, mezcla, (size_t)n);
            pv->muestra_siguiente = pos_a + n;
            pthread_cond_broadcast(&pv->cond);
            pthread_mutex_unlock(&pv->mutex);
        } else if (hacer_video) {
            int64_t pts = motor_pts_cuadro(pos_v, pv->fps);
            const uint8_t *nv12 = NULL;
            int rr = pv->zoom
                ? zoom_linea_video(pv->zoom, pv->linea, pts, &nv12,
                                   err, sizeof err)
                : linea_video(pv->linea, pts, &nv12, err, sizeof err);
            if (rr < 0) {
                hilo_error(pv, err);
                break;
            }
            pthread_mutex_lock(&pv->mutex);
            int idx = (pv->cola_cabeza + pv->cola_n) % PV_COLA;
            memcpy(pv->cola[idx].nv12, nv12, pv->presentacion_tam);
            pv->cola[idx].pts_us = pts;
            pv->cola_n++;
            pv->cuadro_siguiente = pos_v + 1;
            pthread_cond_broadcast(&pv->cond);
            pthread_mutex_unlock(&pv->mutex);
        }
    }

    free(mezcla);
    return NULL;
}
