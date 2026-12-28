#include "zoom.h"

#include <math.h>
#include <stdlib.h>

#include "compositor.h"
#include "multimedia/error.h"

struct ZoomRender {
    const Edicion *ed;
};

ZoomRender *zoom_render_crear(const Edicion *ed) {
    ZoomRender *zr = calloc(1, sizeof *zr);
    if (!zr) return NULL;
    zr->ed = ed;
    return zr;
}

void zoom_render_liberar(ZoomRender *zr) {
    free(zr);
}

int zoom_linea_video(ZoomRender *zr, Linea *l, int64_t t_us,
                     const uint8_t **nv12, char *error, size_t error_tam) {
    if (!zr || !l) {
        error_texto(error, error_tam, "render de zoom nulo");
        return -1;
    }

    lienzo_rellenar(l->lienzo, 0, 128, 128);

    /* De abajo hacia arriba: la pista superior tapa a la inferior. */
    for (size_t pi = l->n_pistas; pi-- > 0;) {
        PistaLinea *pl = &l->pistas[pi];
        if (pl->tipo != PISTA_VIDEO) continue;
        const Pista *pista = &l->proyecto->pistas[pi];

        for (size_t ci = 0; ci < pl->n_clips; ci++) {
            const Clip *clip = &pista->clips[ci];
            int64_t inicio = clip->inicio_us;
            int64_t fin = inicio + clip_duracion_us(clip);
            ClipVideo *cv = &pl->videos[ci];

            if (t_us >= fin) {
                if (cv->abierto) clip_video_cerrar(cv);
                continue;
            }
            if (t_us < inicio) continue;

            const uint8_t *frame = NULL;
            int r = clip_video_fotograma(cv, clip, t_us - inicio, &frame,
                                         error, error_tam);
            if (r < 0) return -1;
            if (r != 1) continue;

            int64_t archivo_us = clip->desde_us + (t_us - inicio);
            TransformacionEncuadre tr = { 1.0f, 0.0f, 0.0f };
            if (zr->ed)
                edicion_encuadre_en(zr->ed, clip, archivo_us, &tr);
            if (!isfinite(tr.zoom)) tr.zoom = 1.0f;
            if (tr.zoom < EDICION_ZOOM_MIN) tr.zoom = EDICION_ZOOM_MIN;
            if (tr.zoom > EDICION_ZOOM_MAX) tr.zoom = EDICION_ZOOM_MAX;
            if (!isfinite(tr.desplazamiento_x)) tr.desplazamiento_x = 0.0f;
            if (!isfinite(tr.desplazamiento_y)) tr.desplazamiento_y = 0.0f;
            if (tr.desplazamiento_x < -EDICION_DESPLAZAMIENTO_MAX)
                tr.desplazamiento_x = -EDICION_DESPLAZAMIENTO_MAX;
            if (tr.desplazamiento_x > EDICION_DESPLAZAMIENTO_MAX)
                tr.desplazamiento_x = EDICION_DESPLAZAMIENTO_MAX;
            if (tr.desplazamiento_y < -EDICION_DESPLAZAMIENTO_MAX)
                tr.desplazamiento_y = -EDICION_DESPLAZAMIENTO_MAX;
            if (tr.desplazamiento_y > EDICION_DESPLAZAMIENTO_MAX)
                tr.desplazamiento_y = EDICION_DESPLAZAMIENTO_MAX;

            if (compositor_frame(l->compositor, l->lienzo, frame,
                                 cv->ancho, cv->alto, tr.zoom,
                                 tr.desplazamiento_x, tr.desplazamiento_y,
                                 error, error_tam) < 0)
                return -1;
        }
    }

    *nv12 = lienzo_datos(l->lienzo);
    return 0;
}
