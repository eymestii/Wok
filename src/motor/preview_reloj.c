#include "preview_interno.h"

void preview_audio_cb(void *ud, Uint8 *stream, int len) {
    Preview *pv = ud;
    float *out = (float *)stream;
    int frames = len / (int)(sizeof(float) * AUDIO_CANALES);

    pthread_mutex_lock(&pv->mutex);
    size_t tomadas = anillo_leer(&pv->anillo, out, (size_t)frames);
    pv->reproducidas += (int64_t)tomadas;
    pthread_cond_broadcast(&pv->cond);
    pthread_mutex_unlock(&pv->mutex);
}
