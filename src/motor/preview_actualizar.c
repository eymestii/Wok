#include "preview_interno.h"

#include <string.h>

void preview_actualizar(Preview *pv) {
    if (!pv) return;

    char msg[256];
    int hay_error = 0;
    int hay_fotograma = 0;
    int hay_fin = 0;
    Fotograma f;

    pthread_mutex_lock(&pv->mutex);

    if (pv->error_hilo && !pv->error_entregado) {
        pv->error_entregado = 1;
        memcpy(msg, pv->error, sizeof msg);
        hay_error = 1;
    }

    if (!hay_error) {
        int64_t clock_us = (pv->inicio_muestra + pv->reproducidas)
                         * 1000000 / AUDIO_HZ;
        int64_t cuadro_us = pv->fps > 0 ? 1000000 / pv->fps : 33333;
        int64_t tolerancia = cuadro_us * 2;

        while (pv->cola_n > 1) {
            CuadroCola *frente = &pv->cola[pv->cola_cabeza];
            if (frente->pts_us + tolerancia < clock_us) {
                pv->cola_cabeza = (pv->cola_cabeza + 1) % PV_COLA;
                pv->cola_n--;
            } else {
                break;
            }
        }

        if (pv->cola_n > 0) {
            CuadroCola *frente = &pv->cola[pv->cola_cabeza];
            /* Pequeña tolerancia para fps que no dividen exactamente 1 s:
               el reloj de audio y el pts del fotograma pueden diferir en
               microsegundos y el primer fotograma debe mostrarse en pausa. */
            if (frente->pts_us <= clock_us + 1000) {
                memcpy(pv->presentacion, frente->nv12, pv->presentacion_tam);
                f.pts_us = frente->pts_us;
                f.ancho = pv->ancho;
                f.alto = pv->alto;
                f.nv12 = pv->presentacion;
                f.nv12_tam = pv->presentacion_tam;
                pv->cola_cabeza = (pv->cola_cabeza + 1) % PV_COLA;
                pv->cola_n--;
                hay_fotograma = 1;
            }
        }

        if (!hay_fotograma && pv->terminado && pv->cola_n == 0 &&
            !pv->fin_entregado && clock_us + 1000 >= pv->dur_us) {
            pv->fin_entregado = 1;
            hay_fin = 1;
        }
    }

    pthread_cond_broadcast(&pv->cond);
    pthread_mutex_unlock(&pv->mutex);

    if (hay_error) {
        if (pv->oyente.error) pv->oyente.error(pv->oyente.ctx, msg);
        return;
    }
    if (hay_fotograma && pv->oyente.fotograma)
        pv->oyente.fotograma(pv->oyente.ctx, &f);
    if (hay_fin && pv->oyente.fin)
        pv->oyente.fin(pv->oyente.ctx);
}
