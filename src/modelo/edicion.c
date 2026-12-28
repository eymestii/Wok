#include "edicion.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char ruta[MODELO_RUTA_MAX];
    int64_t desde_us;
    int64_t hasta_us;
    KeyframeZoom *kf;
    size_t n;
    size_t cap;
} TramoZoom;

struct Edicion {
    TramoZoom *tramos;
    size_t n_tramos;
    size_t cap_tramos;
};

static size_t tramo_indice(const Edicion *e, const char *ruta,
                           int64_t desde_us, int64_t hasta_us) {
    if (!e || !ruta) return (size_t)-1;
    for (size_t i = 0; i < e->n_tramos; i++) {
        const TramoZoom *t = &e->tramos[i];
        if (t->desde_us == desde_us && t->hasta_us == hasta_us &&
            strcmp(t->ruta, ruta) == 0)
            return i;
    }
    return (size_t)-1;
}

static TramoZoom *tramo_obtener(Edicion *e, const char *ruta,
                                int64_t desde_us, int64_t hasta_us) {
    size_t i = tramo_indice(e, ruta, desde_us, hasta_us);
    if (i != (size_t)-1) return &e->tramos[i];

    size_t len = strlen(ruta);
    if (len >= MODELO_RUTA_MAX) return NULL;

    if (e->n_tramos == e->cap_tramos) {
        size_t cap = e->cap_tramos ? e->cap_tramos * 2 : 4;
        TramoZoom *nuevos = realloc(e->tramos, cap * sizeof *nuevos);
        if (!nuevos) return NULL;
        e->tramos = nuevos;
        e->cap_tramos = cap;
    }

    TramoZoom *t = &e->tramos[e->n_tramos++];
    memset(t, 0, sizeof *t);
    memcpy(t->ruta, ruta, len + 1);
    t->desde_us = desde_us;
    t->hasta_us = hasta_us;
    return t;
}

static int tramo_agregar_copia(Edicion *e, const char *ruta,
                               int64_t desde_us, int64_t hasta_us,
                               const KeyframeZoom *kf, size_t n) {
    if (n == 0 || !kf) return 0;

    size_t i = tramo_indice(e, ruta, desde_us, hasta_us);
    if (i != (size_t)-1 && e->tramos[i].n > 0) return 0; /* ya existía */

    TramoZoom *t;
    int nuevo = 0;
    if (i != (size_t)-1) {
        t = &e->tramos[i];
    } else {
        t = tramo_obtener(e, ruta, desde_us, hasta_us);
        if (!t) return -1;
        nuevo = 1;
    }

    KeyframeZoom *copia = malloc(n * sizeof *copia);
    if (!copia) {
        if (nuevo) e->n_tramos--;
        return -1;
    }
    memcpy(copia, kf, n * sizeof *copia);
    free(t->kf);
    t->kf = copia;
    t->n = n;
    t->cap = n;
    return 0;
}

Edicion *edicion_crear(void) {
    return calloc(1, sizeof(Edicion));
}

void edicion_liberar(Edicion *e) {
    if (!e) return;
    for (size_t i = 0; i < e->n_tramos; i++)
        free(e->tramos[i].kf);
    free(e->tramos);
    free(e);
}

static int transformacion_valida(TransformacionEncuadre tr) {
    if (!isfinite(tr.zoom) || !isfinite(tr.desplazamiento_x) ||
        !isfinite(tr.desplazamiento_y))
        return 0;
    if (tr.zoom < EDICION_ZOOM_MIN || tr.zoom > EDICION_ZOOM_MAX) return 0;
    if (tr.desplazamiento_x < -EDICION_DESPLAZAMIENTO_MAX ||
        tr.desplazamiento_x > EDICION_DESPLAZAMIENTO_MAX)
        return 0;
    if (tr.desplazamiento_y < -EDICION_DESPLAZAMIENTO_MAX ||
        tr.desplazamiento_y > EDICION_DESPLAZAMIENTO_MAX)
        return 0;
    return 1;
}

int edicion_keyframe_poner_encuadre(Edicion *e, const Clip *clip,
                                    int64_t tiempo_archivo_us,
                                    TransformacionEncuadre transformacion) {
    if (!e || !clip) return -1;
    if (tiempo_archivo_us < clip->desde_us ||
        tiempo_archivo_us > clip->hasta_us)
        return -1;
    if (!transformacion_valida(transformacion)) return -1;

    TramoZoom *t = tramo_obtener(e, clip->ruta, clip->desde_us, clip->hasta_us);
    if (!t) return -1;

    size_t pos = 0;
    while (pos < t->n && t->kf[pos].tiempo_us < tiempo_archivo_us) pos++;

    if (pos < t->n && t->kf[pos].tiempo_us == tiempo_archivo_us) {
        t->kf[pos].zoom = transformacion.zoom;
        t->kf[pos].desplazamiento_x = transformacion.desplazamiento_x;
        t->kf[pos].desplazamiento_y = transformacion.desplazamiento_y;
        return 0;
    }

    if (t->n == t->cap) {
        size_t cap = t->cap ? t->cap * 2 : 4;
        KeyframeZoom *nuevos = realloc(t->kf, cap * sizeof *nuevos);
        if (!nuevos) return -1;
        t->kf = nuevos;
        t->cap = cap;
    }

    if (pos < t->n)
        memmove(&t->kf[pos + 1], &t->kf[pos],
                (t->n - pos) * sizeof *t->kf);

    t->kf[pos].tiempo_us = tiempo_archivo_us;
    t->kf[pos].zoom = transformacion.zoom;
    t->kf[pos].desplazamiento_x = transformacion.desplazamiento_x;
    t->kf[pos].desplazamiento_y = transformacion.desplazamiento_y;
    t->n++;
    return 0;
}

int edicion_keyframe_poner(Edicion *e, const Clip *clip,
                           int64_t tiempo_archivo_us, float zoom) {
    if (!e || !clip) return -1;
    TransformacionEncuadre actual = { 1.0f, 0.0f, 0.0f };
    edicion_encuadre_en(e, clip, tiempo_archivo_us, &actual);
    actual.zoom = zoom;
    return edicion_keyframe_poner_encuadre(e, clip, tiempo_archivo_us, actual);
}

int edicion_keyframe_quitar(Edicion *e, const Clip *clip,
                            int64_t tiempo_archivo_us) {
    if (!e || !clip) return -1;
    size_t idx = tramo_indice(e, clip->ruta, clip->desde_us, clip->hasta_us);
    if (idx == (size_t)-1) return -1;

    TramoZoom *t = &e->tramos[idx];
    for (size_t i = 0; i < t->n; i++) {
        if (t->kf[i].tiempo_us != tiempo_archivo_us) continue;
        if (i + 1 < t->n)
            memmove(&t->kf[i], &t->kf[i + 1],
                    (t->n - i - 1) * sizeof *t->kf);
        t->n--;
        return 0;
    }
    return -1;
}

void edicion_keyframes_limpiar(Edicion *e, const Clip *clip) {
    if (!e || !clip) return;
    size_t idx = tramo_indice(e, clip->ruta, clip->desde_us, clip->hasta_us);
    if (idx == (size_t)-1) return;
    TramoZoom *t = &e->tramos[idx];
    free(t->kf);
    t->kf = NULL;
    t->n = 0;
    t->cap = 0;
}

const KeyframeZoom *edicion_keyframes(const Edicion *e, const Clip *clip,
                                      size_t *n) {
    if (n) *n = 0;
    if (!e || !clip) return NULL;
    size_t idx = tramo_indice(e, clip->ruta, clip->desde_us, clip->hasta_us);
    if (idx == (size_t)-1) return NULL;
    const TramoZoom *t = &e->tramos[idx];
    if (n) *n = t->n;
    return t->kf;
}

int edicion_encuadre_en(const Edicion *e, const Clip *clip,
                        int64_t tiempo_archivo_us,
                        TransformacionEncuadre *salida) {
    if (!salida) return -1;
    salida->zoom = 1.0f;
    salida->desplazamiento_x = 0.0f;
    salida->desplazamiento_y = 0.0f;
    if (!clip) return 0;
    if (transformacion_valida(clip->encuadre)) *salida = clip->encuadre;
    if (!e) return 0;
    size_t idx = tramo_indice(e, clip->ruta, clip->desde_us, clip->hasta_us);
    if (idx == (size_t)-1) return 0;

    const TramoZoom *t = &e->tramos[idx];
    if (t->n == 0 || !t->kf) return 0;

    const KeyframeZoom *k = t->kf;
    size_t n = t->n;
    if (tiempo_archivo_us <= k[0].tiempo_us) {
        salida->zoom = k[0].zoom;
        salida->desplazamiento_x = k[0].desplazamiento_x;
        salida->desplazamiento_y = k[0].desplazamiento_y;
        return 0;
    }
    if (tiempo_archivo_us >= k[n - 1].tiempo_us) {
        salida->zoom = k[n - 1].zoom;
        salida->desplazamiento_x = k[n - 1].desplazamiento_x;
        salida->desplazamiento_y = k[n - 1].desplazamiento_y;
        return 0;
    }

    size_t i = 1;
    while (i < n && k[i].tiempo_us < tiempo_archivo_us) i++;

    const KeyframeZoom *a = &k[i - 1];
    const KeyframeZoom *b = &k[i];
    double f = (double)(tiempo_archivo_us - a->tiempo_us) /
               (double)(b->tiempo_us - a->tiempo_us);
    salida->zoom = (float)((double)a->zoom + f * ((double)b->zoom - (double)a->zoom));
    salida->desplazamiento_x = (float)((double)a->desplazamiento_x +
        f * ((double)b->desplazamiento_x - (double)a->desplazamiento_x));
    salida->desplazamiento_y = (float)((double)a->desplazamiento_y +
        f * ((double)b->desplazamiento_y - (double)a->desplazamiento_y));
    return 0;
}

float edicion_zoom_en(const Edicion *e, const Clip *clip,
                      int64_t tiempo_archivo_us) {
    TransformacionEncuadre tr;
    if (edicion_encuadre_en(e, clip, tiempo_archivo_us, &tr) < 0)
        return 1.0f;
    return tr.zoom;
}

int edicion_dividir_clip(Edicion *e, Pista *pista, int indice, int64_t t_us,
                         int *indice_derecho) {
    if (!e || !pista || indice < 0 || (size_t)indice >= pista->n_clips)
        return -1;

    Clip *izq = &pista->clips[indice];
    int64_t inicio = izq->inicio_us;
    int64_t fin = clip_fin_us(izq);
    if (t_us <= inicio || t_us >= fin) return -1;

    int64_t local = t_us - inicio;
    if (local <= 0 || local >= clip_duracion_us(izq)) return -1;

    int64_t orig_desde = izq->desde_us;
    int64_t orig_hasta = izq->hasta_us;
    int64_t corte = orig_desde + local;

    char ruta[MODELO_RUTA_MAX];
    memcpy(ruta, izq->ruta, sizeof ruta);

    Clip der = *izq;
    der.desde_us = corte;
    der.inicio_us = t_us;
    if (!clip_valido(&der, pista->tipo == PISTA_VIDEO)) return -1;

    /* Copia temporal de los keyframes del tramo original. */
    KeyframeZoom *copia = NULL;
    size_t n_copia = 0;
    size_t idx_tramo = tramo_indice(e, ruta, orig_desde, orig_hasta);
    if (idx_tramo != (size_t)-1) {
        const TramoZoom *t = &e->tramos[idx_tramo];
        n_copia = t->n;
        if (n_copia > 0) {
            copia = malloc(n_copia * sizeof *copia);
            if (!copia) return -1;
            memcpy(copia, t->kf, n_copia * sizeof *copia);
        }
    }

    if (pista->n_clips == pista->cap_clips) {
        size_t cap = pista->cap_clips ? pista->cap_clips * 2 : 4;
        Clip *nuevos = realloc(pista->clips, cap * sizeof *nuevos);
        if (!nuevos) { free(copia); return -1; }
        pista->clips = nuevos;
        pista->cap_clips = cap;
    }

    /* Ambos tramos heredan la curva de zoom; los tiempos son de archivo fuente. */
    if (n_copia > 0) {
        if (tramo_agregar_copia(e, ruta, orig_desde, corte,
                                copia, n_copia) < 0 ||
            tramo_agregar_copia(e, ruta, corte, orig_hasta,
                                copia, n_copia) < 0) {
            free(copia);
            return -1;
        }
    }
    free(copia);

    if ((size_t)indice + 1 < pista->n_clips) {
        memmove(&pista->clips[indice + 2], &pista->clips[indice + 1],
                (pista->n_clips - (size_t)indice - 1) * sizeof *pista->clips);
    }
    pista->clips[indice].hasta_us = corte;
    pista->clips[indice + 1] = der;
    pista->n_clips++;

    if (indice_derecho) *indice_derecho = indice + 1;
    return 0;
}

static int proyecto_usa_tramo(const Proyecto *p, const TramoZoom *t) {
    for (size_t pi = 0; pi < p->n_pistas; pi++) {
        const Pista *pista = &p->pistas[pi];
        for (size_t ci = 0; ci < pista->n_clips; ci++) {
            const Clip *c = &pista->clips[ci];
            if (c->desde_us == t->desde_us && c->hasta_us == t->hasta_us &&
                strcmp(c->ruta, t->ruta) == 0)
                return 1;
        }
    }
    return 0;
}

void edicion_podar(Edicion *e, const Proyecto *p) {
    if (!e) return;
    size_t w = 0;
    for (size_t i = 0; i < e->n_tramos; i++) {
        if (!p || proyecto_usa_tramo(p, &e->tramos[i])) {
            e->tramos[w++] = e->tramos[i];
        } else {
            free(e->tramos[i].kf);
        }
    }
    e->n_tramos = w;
}
