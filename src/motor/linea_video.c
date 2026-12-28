#include "linea.h"

#include "compositor.h"
#include "multimedia/error.h"

int linea_video(Linea *l, int64_t t_us, const uint8_t **nv12,
                char *error, size_t error_tam) {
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
            if (compositor_frame(l->compositor, l->lienzo, frame,
                                 cv->ancho, cv->alto, 1.0f, 0.0f, 0.0f,
                                 error, error_tam) < 0)
                return -1;
        }
    }

    *nv12 = lienzo_datos(l->lienzo);
    return 0;
}
