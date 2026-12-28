#include "pista.h"

int pista_cerrar_hueco(Pista *pista, int64_t desde_us, int64_t hasta_us) {
    if (!pista || desde_us < 0 || hasta_us <= desde_us) return -1;

    for (size_t i = 0; i < pista->n_clips; i++) {
        const Clip *c = &pista->clips[i];
        int64_t fin = clip_fin_us(c);
        if (c->inicio_us < hasta_us && fin > desde_us) return -1;
    }

    int64_t ancho = hasta_us - desde_us;
    for (size_t i = 0; i < pista->n_clips; i++) {
        Clip *c = &pista->clips[i];
        if (c->inicio_us >= hasta_us) c->inicio_us -= ancho;
    }
    return 0;
}
