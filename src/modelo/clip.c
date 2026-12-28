#include "clip.h"

#include <string.h>

int64_t clip_duracion_us(const Clip *c) {
    if (!c || c->hasta_us <= c->desde_us) return 0;
    return c->hasta_us - c->desde_us;
}

int64_t clip_fin_us(const Clip *c) {
    if (!c) return 0;
    return c->inicio_us + clip_duracion_us(c);
}

int clip_valido(const Clip *c, int es_video) {
    if (!c) return 0;
    if (c->ruta[0] == '\0') return 0;
    if (!memchr(c->ruta, '\0', MODELO_RUTA_MAX)) return 0;
    if (c->desde_us < 0 || c->hasta_us <= c->desde_us) return 0;
    if (c->inicio_us < 0) return 0;
    if (c->volumen < 0.0f) return 0;
    if (c->ancho < 0 || c->alto < 0) return 0;
    if ((c->ancho == 0) != (c->alto == 0)) return 0;
    if (es_video && c->ancho > 0 && (c->ancho % 2 || c->alto % 2)) return 0;
    return 1;
}
