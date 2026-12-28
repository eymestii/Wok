#include "app_edicion.h"

#include <math.h>
#include <stdlib.h>

#include "modelo/edicion.h"
#include "vista_previa.h"

static Clip *clip_sel_mutable(App *app) {
    if (!app || app->pista_sel < 0 || app->clip_sel < 0) return NULL;
    if ((size_t)app->pista_sel >= app->proyecto.n_pistas) return NULL;
    Pista *p = &app->proyecto.pistas[app->pista_sel];
    if ((size_t)app->clip_sel >= p->n_clips) return NULL;
    return &p->clips[app->clip_sel];
}

static const Clip *clip_sel_const(const App *app) {
    if (!app || app->pista_sel < 0 || app->clip_sel < 0) return NULL;
    if ((size_t)app->pista_sel >= app->proyecto.n_pistas) return NULL;
    const Pista *p = &app->proyecto.pistas[app->pista_sel];
    if ((size_t)app->clip_sel >= p->n_clips) return NULL;
    return &p->clips[app->clip_sel];
}

const Clip *app_clip_seleccionado(const App *app) {
    return clip_sel_const(app);
}

static int es_video_seleccionado(const App *app) {
    if (!app || app->pista_sel < 0) return 0;
    if ((size_t)app->pista_sel >= app->proyecto.n_pistas) return 0;
    return app->proyecto.pistas[app->pista_sel].tipo == PISTA_VIDEO;
}

static void invalidar_vista(App *app) {
    if (app->preview) {
        preview_cerrar(app->preview);
        app->preview = NULL;
    }
    app->reproduciendo = 0;
    app->preview_sucio = 1;
    if (app->vista) vista_previa_limpiar(app->vista);
}

static int64_t tolerancia_us(const App *app) {
    int fps = app->proyecto.fps;
    int64_t t = fps > 0 ? 1000000 / fps : 40000;
    return t > 0 ? t : 1;
}

/* Tiempo del archivo fuente correspondiente al cursor, si cae en el clip. */
static int archivo_en_cursor(const App *app, const Clip *clip, int64_t *out) {
    if (!clip) return -1;
    int64_t inicio = clip->inicio_us;
    int64_t fin = clip_fin_us(clip);
    if (app->posicion_us < inicio || app->posicion_us > fin) return -1;

    int64_t t = clip->desde_us + (app->posicion_us - inicio);
    if (t < clip->desde_us) t = clip->desde_us;
    if (t > clip->hasta_us) t = clip->hasta_us;
    *out = t;
    return 0;
}

/* Devuelve el índice del keyframe más cercano a `t`, si está a <= 1 fotograma. */
static int keyframe_cercano(const App *app, const Clip *clip, int64_t t,
                            int64_t *tiempo_out) {
    if (!app->edicion) return -1;
    size_t n = 0;
    const KeyframeZoom *kf = edicion_keyframes(app->edicion, clip, &n);
    if (!kf || n == 0) return -1;

    size_t mejor = 0;
    int64_t mejor_d = llabs(kf[0].tiempo_us - t);
    for (size_t i = 1; i < n; i++) {
        int64_t d = llabs(kf[i].tiempo_us - t);
        if (d < mejor_d) {
            mejor_d = d;
            mejor = i;
        }
    }
    if (mejor_d > tolerancia_us(app)) return -1;
    if (tiempo_out) *tiempo_out = kf[mejor].tiempo_us;
    return (int)mejor;
}

int app_hay_keyframe_en_cursor(const App *app) {
    if (!app || !app->edicion || !es_video_seleccionado(app)) return 0;
    const Clip *clip = clip_sel_const(app);
    int64_t t_archivo = 0;
    if (archivo_en_cursor(app, clip, &t_archivo) < 0) return 0;
    return keyframe_cercano(app, clip, t_archivo, NULL) >= 0;
}

float app_zoom_en_cursor(const App *app) {
    if (!app || !app->edicion || !es_video_seleccionado(app)) return 1.0f;
    const Clip *clip = clip_sel_const(app);
    int64_t t_archivo = 0;
    if (archivo_en_cursor(app, clip, &t_archivo) < 0) return 1.0f;
    return edicion_zoom_en(app->edicion, clip, t_archivo);
}

int app_encuadre_en_cursor(const App *app, TransformacionEncuadre *salida) {
    if (!salida) return -1;
    salida->zoom = 1.0f;
    salida->desplazamiento_x = 0.0f;
    salida->desplazamiento_y = 0.0f;
    if (!app || !app->edicion || !es_video_seleccionado(app)) return -1;
    const Clip *clip = clip_sel_const(app);
    int64_t t_archivo = 0;
    if (archivo_en_cursor(app, clip, &t_archivo) < 0) return -1;
    return edicion_encuadre_en(app->edicion, clip, t_archivo, salida);
}

typedef struct {
    Clip *clip;
    int64_t t_archivo;
    int64_t t_uso;
    int animado;
} ObjetivoEncuadre;

/* Prepara una edición de encuadre en el cursor. Si el clip está animado, el
   destino es el keyframe cercano (o el tiempo del cursor si no hay). */
static int preparar_encuadre(App *app, ObjetivoEncuadre *o) {
    if (!app || app->exportando || !app->edicion || !o) return -1;
    if (!es_video_seleccionado(app)) return -1;
    Clip *clip = clip_sel_mutable(app);
    int64_t t_archivo = 0;
    if (archivo_en_cursor(app, clip, &t_archivo) < 0) return -1;
    size_t n = 0;
    edicion_keyframes(app->edicion, clip, &n);
    int64_t t_uso = t_archivo;
    int64_t existente = 0;
    if (n > 0 && keyframe_cercano(app, clip, t_archivo, &existente) >= 0)
        t_uso = existente;
    o->clip = clip;
    o->t_archivo = t_archivo;
    o->t_uso = t_uso;
    o->animado = n > 0;
    return 0;
}

static float limitar(float v, float min, float max) {
    if (v < min) return min;
    if (v > max) return max;
    return v;
}

/* Guarda el encuadre en el keyframe (clip animado) o como encuadre fijo. */
static int guardar_encuadre(App *app, const ObjetivoEncuadre *o,
                            TransformacionEncuadre tr) {
    if (!isfinite(tr.zoom) || !isfinite(tr.desplazamiento_x) ||
        !isfinite(tr.desplazamiento_y))
        return -1;
    tr.zoom = limitar(tr.zoom, EDICION_ZOOM_MIN, EDICION_ZOOM_MAX);
    tr.desplazamiento_x = limitar(tr.desplazamiento_x,
                                  -EDICION_DESPLAZAMIENTO_MAX,
                                  EDICION_DESPLAZAMIENTO_MAX);
    tr.desplazamiento_y = limitar(tr.desplazamiento_y,
                                  -EDICION_DESPLAZAMIENTO_MAX,
                                  EDICION_DESPLAZAMIENTO_MAX);

    if (o->animado) {
        if (edicion_keyframe_poner_encuadre(app->edicion, o->clip,
                                            o->t_uso, tr) < 0)
            return -1;
    } else {
        o->clip->encuadre = tr;
    }

    app_rehacer_vista(app);
    app_notificar(app);
    return 0;
}

int app_ajustar_zoom_en_cursor(App *app, float factor) {
    if (!isfinite(factor) || factor <= 0.0f) return -1;
    ObjetivoEncuadre o;
    if (preparar_encuadre(app, &o) < 0) return -1;

    TransformacionEncuadre tr;
    edicion_encuadre_en(app->edicion, o.clip, o.t_uso, &tr);
    tr.zoom = limitar(tr.zoom * factor, EDICION_ZOOM_MIN, EDICION_ZOOM_MAX);
    return guardar_encuadre(app, &o, tr);
}

int app_poner_zoom_en_cursor(App *app, float zoom) {
    if (!isfinite(zoom)) return -1;
    ObjetivoEncuadre o;
    if (preparar_encuadre(app, &o) < 0) return -1;

    TransformacionEncuadre tr;
    edicion_encuadre_en(app->edicion, o.clip, o.t_uso, &tr);
    tr.zoom = zoom;
    return guardar_encuadre(app, &o, tr);
}

int app_mover_encuadre_en_cursor(App *app, float dx, float dy) {
    if (!isfinite(dx) || !isfinite(dy)) return -1;
    ObjetivoEncuadre o;
    if (preparar_encuadre(app, &o) < 0) return -1;

    TransformacionEncuadre tr;
    edicion_encuadre_en(app->edicion, o.clip, o.t_uso, &tr);
    tr.desplazamiento_x += dx;
    tr.desplazamiento_y += dy;
    return guardar_encuadre(app, &o, tr);
}

int app_centrar_encuadre_en_cursor(App *app) {
    ObjetivoEncuadre o;
    if (preparar_encuadre(app, &o) < 0) return -1;

    TransformacionEncuadre tr;
    edicion_encuadre_en(app->edicion, o.clip, o.t_uso, &tr);
    tr.desplazamiento_x = 0.0f;
    tr.desplazamiento_y = 0.0f;
    return guardar_encuadre(app, &o, tr);
}

int app_clip_animado(const App *app) {
    if (!app || !app->edicion || !es_video_seleccionado(app)) return 0;
    const Clip *clip = clip_sel_const(app);
    if (!clip) return 0;
    size_t n = 0;
    edicion_keyframes(app->edicion, clip, &n);
    return n > 0;
}

int app_poner_animacion_en_cursor(App *app, int activar) {
    if (!app || app->exportando || !app->edicion) return -1;
    if (!es_video_seleccionado(app)) return -1;
    Clip *clip = clip_sel_mutable(app);
    if (!clip) return -1;
    int64_t t_archivo = 0;
    if (archivo_en_cursor(app, clip, &t_archivo) < 0) return -1;

    size_t n = 0;
    edicion_keyframes(app->edicion, clip, &n);

    if (activar) {
        if (n > 0) return 0;
        TransformacionEncuadre tr;
        edicion_encuadre_en(app->edicion, clip, t_archivo, &tr);
        if (edicion_keyframe_poner_encuadre(app->edicion, clip, t_archivo,
                                            tr) < 0)
            return -1;
    } else {
        if (n == 0) return 0;
        TransformacionEncuadre tr;
        edicion_encuadre_en(app->edicion, clip, t_archivo, &tr);
        if (!isfinite(tr.zoom) || !isfinite(tr.desplazamiento_x) ||
            !isfinite(tr.desplazamiento_y))
            return -1;
        clip->encuadre = tr;
        edicion_keyframes_limpiar(app->edicion, clip);
    }

    app_rehacer_vista(app);
    app_notificar(app);
    return 0;
}

int app_cortar_en_cursor(App *app) {
    if (!app || app->exportando || !app->edicion) return -1;
    if (app->pista_sel < 0 || (size_t)app->pista_sel >= app->proyecto.n_pistas)
        return -1;

    Pista *pista = &app->proyecto.pistas[app->pista_sel];
    int nuevo = -1;
    if (edicion_dividir_clip(app->edicion, pista, app->clip_sel,
                             app->posicion_us, &nuevo) < 0)
        return -1;

    invalidar_vista(app);
    app->clip_sel = nuevo; /* se selecciona la mitad derecha */
    edicion_podar(app->edicion, &app->proyecto);
    app_notificar(app);
    return 0;
}

int app_keyframe_quitar_en_cursor(App *app) {
    if (!app || app->exportando || !app->edicion) return -1;
    if (!es_video_seleccionado(app)) return -1;

    Clip *clip = clip_sel_mutable(app);
    int64_t t_archivo = 0;
    if (archivo_en_cursor(app, clip, &t_archivo) < 0) return -1;

    int64_t existente = 0;
    if (keyframe_cercano(app, clip, t_archivo, &existente) < 0) return -1;

    size_t n = 0;
    edicion_keyframes(app->edicion, clip, &n);
    TransformacionEncuadre visible;
    edicion_encuadre_en(app->edicion, clip, t_archivo, &visible);
    if (edicion_keyframe_quitar(app->edicion, clip, existente) < 0) return -1;
    if (n <= 1) {
        clip->encuadre = visible;
        edicion_keyframes_limpiar(app->edicion, clip);
    }

    app_rehacer_vista(app);
    app_notificar(app);
    return 0;
}
