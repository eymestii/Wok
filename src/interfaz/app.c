#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "banner.h"
#include "biblioteca.h"
#include "exportacion.h"
#include "linea_tiempo.h"
#include "motor/motor.h"
#include "vista_previa.h"
#include "modelo/edicion.h"
#include "motor/exportar_zoom.h"

void app_iniciar(App *app) {
    memset(app, 0, sizeof *app);
    proyecto_iniciar(&app->proyecto);
    app->edicion = edicion_crear();
    app->pista_sel = -1;
    app->clip_sel = -1;
    app->hueco_pista = -1;
    app->preview_sucio = 1;
    pthread_mutex_init(&app->export_mutex, NULL);
}

void app_liberar(App *app) {
    if (!app || app->liberado) return;
    app->liberado = 1;

    if (app->preview) {
        preview_cerrar(app->preview);
        app->preview = NULL;
    }
    if (app->export_hilo_vivo) {
        pthread_join(app->export_hilo, NULL);
        app->export_hilo_vivo = 0;
    }
    if (app->edicion) {
        edicion_liberar(app->edicion);
        app->edicion = NULL;
    }
    if (app->vista) vista_previa_destruir(app->vista);
    if (app->biblioteca) biblioteca_liberar(app->biblioteca);
    proyecto_liberar(&app->proyecto);
    pthread_mutex_destroy(&app->export_mutex);
}

/* Se llama cuando la ventana ya está destruida y no quedan callbacks de GTK. */
void app_liberar_ui(App *app) {
    if (!app) return;
    g_free(app->banner);
    app->banner = NULL;
    g_free(app->biblioteca);
    app->biblioteca = NULL;
    g_free(app->vista);
    app->vista = NULL;
    g_free(app->exportacion);
    app->exportacion = NULL;
    g_free(app->linea);
    app->linea = NULL;
    g_free(app->iniciales);
    app->iniciales = NULL;
    app->n_iniciales = 0;
}

void app_notificar(App *app) {
    if (app->banner) banner_actualizar(app->banner);
    if (app->biblioteca) biblioteca_actualizar(app->biblioteca);
    if (app->vista) vista_previa_actualizar(app->vista);
    if (app->exportacion) exportacion_actualizar(app->exportacion);
    if (app->linea) linea_tiempo_actualizar(app->linea);
}

void app_editar_hecho(App *app) {
    if (app->preview) {
        preview_cerrar(app->preview);
        app->preview = NULL;
    }
    app->reproduciendo = 0;
    app->preview_sucio = 1;
    app->clip_sel = -1;
    app->hueco_pista = -1;
    int64_t dur = proyecto_duracion_us(&app->proyecto);
    if (app->posicion_us > dur) app->posicion_us = dur;
    if (app->posicion_us < 0) app->posicion_us = 0;
    if (app->vista) vista_previa_limpiar(app->vista);
    if (app->edicion) edicion_podar(app->edicion, &app->proyecto);
    app_notificar(app);
}

void app_rehacer_vista(App *app) {
    if (!app || !app->vista) return;

    int estaba = app->reproduciendo;
    int64_t pos = app->posicion_us;
    if (app->preview) {
        int64_t p = preview_posicion_us(app->preview);
        if (p >= 0) pos = p;
        preview_cerrar(app->preview);
        app->preview = NULL;
    }
    app->reproduciendo = 0;

    int64_t dur = proyecto_duracion_us(&app->proyecto);
    if (pos < 0) pos = 0;
    app->posicion_us = pos;

    if (dur <= 0 || pos >= dur) {
        app->preview_sucio = 1;
        return;
    }

    char err[256] = {0};
    if (vista_previa_abrir(app->vista, pos, err, sizeof err) < 0) {
        app->preview_sucio = 1;
        return;
    }

    if (estaba && app->preview) {
        preview_reproducir(app->preview);
        app->reproduciendo = 1;
    }
}

int app_anadir_clip(App *app, const char *ruta, int es_video, int64_t dur_us) {
    if (!app || !ruta || !*ruta || app->exportando || dur_us <= 0) return -1;

    TipoPista tipo = es_video ? PISTA_VIDEO : PISTA_AUDIO;
    int pi = -1;
    for (size_t i = 0; i < app->proyecto.n_pistas; i++) {
        if (app->proyecto.pistas[i].tipo == tipo) {
            pi = (int)i;
            break;
        }
    }
    if (pi < 0) {
        pi = proyecto_agregar_pista(&app->proyecto, tipo, NULL);
        if (pi < 0) return -1;
    }

    int r = pista_agregar_clip_al_final(&app->proyecto.pistas[pi], ruta,
                                        0, dur_us, 0, 0, 1.0f);
    if (r < 0) return -1;

    app_editar_hecho(app);
    return 0;
}

int app_anadir_clip_en_pista(App *app, int pista, const char *ruta,
                             int64_t dur_us) {
    if (!app || !ruta || !*ruta || app->exportando || dur_us <= 0) return -1;
    if (pista < 0 || (size_t)pista >= app->proyecto.n_pistas) return -1;

    if (pista_agregar_clip_al_final(&app->proyecto.pistas[pista], ruta, 0,
                                    dur_us, 0, 0, 1.0f) < 0)
        return -1;

    app_editar_hecho(app);
    return 0;
}

void app_quitar_clip_seleccionado(App *app) {
    if (!app || app->exportando) return;
    if (app->pista_sel < 0 || app->clip_sel < 0) return;
    if ((size_t)app->pista_sel >= app->proyecto.n_pistas) return;

    Pista *pista = &app->proyecto.pistas[app->pista_sel];
    if (pista_quitar_clip(pista, app->clip_sel) < 0) return;

    app->clip_sel = -1;
    app_editar_hecho(app);
}

int app_agregar_pista(App *app, TipoPista tipo) {
    if (!app || app->exportando) return -1;
    if (tipo != PISTA_VIDEO && tipo != PISTA_AUDIO) return -1;

    /* El vídeo nuevo se crea arriba del todo (para superponer); el audio
       va al final, debajo de todas las pistas de vídeo. */
    size_t indice = tipo == PISTA_VIDEO ? 0 : app->proyecto.n_pistas;
    if (proyecto_insertar_pista(&app->proyecto, indice, tipo, NULL) < 0)
        return -1;

    app->pista_sel = -1;
    app->clip_sel = -1;
    app->hueco_pista = -1;
    app_editar_hecho(app);
    return (int)indice;
}

int app_pista_activa(const App *app) {
    if (!app) return -1;
    if (app->pista_sel >= 0 &&
        (size_t)app->pista_sel < app->proyecto.n_pistas)
        return app->pista_sel;
    if (app->hueco_pista >= 0 &&
        (size_t)app->hueco_pista < app->proyecto.n_pistas)
        return app->hueco_pista;
    return -1;
}

static int indice_movido(int k, int desde, int hasta) {
    if (k == desde) return hasta;
    if (desde < hasta && k > desde && k <= hasta) return k - 1;
    if (hasta < desde && k >= hasta && k < desde) return k + 1;
    return k;
}

int app_mover_pista(App *app, int delta) {
    if (!app || app->exportando || delta == 0) return -1;
    int i = app_pista_activa(app);
    if (i < 0) return -1;

    size_t n_video = 0;
    for (size_t k = 0; k < app->proyecto.n_pistas; k++) {
        if (app->proyecto.pistas[k].tipo == PISTA_VIDEO) n_video++;
    }
    /* Solo se reordenan pistas de vídeo entre sí, siempre encima del audio. */
    if ((size_t)i >= n_video) return -1;
    int j = i + delta;
    if (j < 0 || (size_t)j >= n_video) return -1;

    if (proyecto_mover_pista(&app->proyecto, i, j) < 0) return -1;

    int ps = app->pista_sel;
    int cs = app->clip_sel;
    int hp = app->hueco_pista;
    int64_t hd = app->hueco_desde_us;
    int64_t hh = app->hueco_hasta_us;

    app_editar_hecho(app); /* invalida la vista previa (cambia la composición) */

    /* La selección sigue a la pista movida. */
    app->pista_sel = ps >= 0 ? indice_movido(ps, i, j) : ps;
    if (cs >= 0) app->clip_sel = cs;
    if (hp >= 0) {
        app->hueco_pista = indice_movido(hp, i, j);
        app->hueco_desde_us = hd;
        app->hueco_hasta_us = hh;
    }
    app_notificar(app);
    return 0;
}

void app_seleccionar(App *app, int pista, int clip) {
    if (!app) return;
    app->pista_sel = pista;
    app->clip_sel = clip;
    app->hueco_pista = -1;
    app_notificar(app);
}

void app_seleccionar_hueco(App *app, int pista, int64_t desde_us,
                           int64_t hasta_us) {
    if (!app) return;
    if (pista < 0 || (size_t)pista >= app->proyecto.n_pistas ||
        hasta_us <= desde_us) {
        app_seleccionar(app, -1, -1);
        return;
    }
    app->pista_sel = -1;
    app->clip_sel = -1;
    app->hueco_pista = pista;
    app->hueco_desde_us = desde_us;
    app->hueco_hasta_us = hasta_us;
    app_notificar(app);
}

void app_quitar_hueco_seleccionado(App *app) {
    if (!app || app->exportando) return;
    if (app->hueco_pista < 0 ||
        (size_t)app->hueco_pista >= app->proyecto.n_pistas) return;

    Pista *pista = &app->proyecto.pistas[app->hueco_pista];
    int r = pista_cerrar_hueco(pista, app->hueco_desde_us,
                               app->hueco_hasta_us);
    app->hueco_pista = -1;
    if (r < 0) {
        app_notificar(app);
        return;
    }
    app_editar_hecho(app);
}

void app_buscar(App *app, int64_t us) {
    if (!app) return;
    if (app->vista) vista_previa_cancelar_seek(app->vista);
    int64_t dur = proyecto_duracion_us(&app->proyecto);
    if (us < 0) us = 0;
    if (us > dur) us = dur;

    if (us >= dur && dur > 0) {
        /* Al final no hay fotograma que mostrar: se cierra la vista previa
           y el siguiente «reproducir» vuelve a empezar desde cero. */
        if (app->preview) {
            preview_cerrar(app->preview);
            app->preview = NULL;
        }
        app->preview_sucio = 1;
        app->reproduciendo = 0;
        app->posicion_us = dur;
        app_notificar(app);
        return;
    }

    if (app->preview && app->preview_sucio) {
        /* Vista previa terminada o invalidada: se descarta antes de buscar. */
        preview_cerrar(app->preview);
        app->preview = NULL;
        if (app->vista) vista_previa_limpiar(app->vista);
    }

    if (app->preview && !app->preview_sucio) {
        if (us > 0 && app->proyecto.fps > 0) {
            int64_t fps = app->proyecto.fps;
            int64_t cuadro = (us * fps + 999999) / 1000000;
            int64_t ajustado = (cuadro * 1000000 + fps - 1) / fps;
            us = ajustado < dur ? ajustado : dur;
        }
        app->posicion_us = us;
        char err[256];
        if (preview_buscar(app->preview, us, err, sizeof err) < 0) {
            preview_cerrar(app->preview);
            app->preview = NULL;
            app->preview_sucio = 1;
            app->reproduciendo = 0;
            if (app->vista) {
                snprintf(app->vista->error_msg, sizeof app->vista->error_msg,
                         "%s", err);
            }
        }
    } else {
        app->posicion_us = us;
    }
    app_notificar(app);
}

int app_reproducir(App *app) {
    if (!app) return -1;
    if (app->vista) vista_previa_cancelar_seek(app->vista);
    int64_t dur = proyecto_duracion_us(&app->proyecto);
    if (dur <= 0) return -1;
    if (app->posicion_us >= dur) app->posicion_us = 0;

    if (!app->preview || app->preview_sucio) {
        char err[256] = {0};
        if (!app->vista) return -1;
        if (vista_previa_abrir(app->vista, app->posicion_us, err, sizeof err) < 0) {
            snprintf(app->vista->error_msg, sizeof app->vista->error_msg, "%s", err);
            app_notificar(app);
            return -1;
        }
    }

    preview_reproducir(app->preview);
    app->reproduciendo = 1;
    app_notificar(app);
    return 0;
}

void app_pausar(App *app) {
    if (!app || !app->preview || !app->reproduciendo) return;
    preview_pausar(app->preview);
    app->reproduciendo = 0;
    app->posicion_us = preview_posicion_us(app->preview);
    app_notificar(app);
}

void app_alternar_reproduccion(App *app) {
    if (!app) return;
    if (app->reproduciendo) app_pausar(app);
    else app_reproducir(app);
}

void app_nuevo(App *app) {
    if (!app || app->exportando) return;
    if (app->preview) {
        preview_cerrar(app->preview);
        app->preview = NULL;
    }
    app->reproduciendo = 0;
    proyecto_liberar(&app->proyecto);
    proyecto_iniciar(&app->proyecto);
    if (app->edicion) {
        edicion_liberar(app->edicion);
        app->edicion = edicion_crear();
    }
    app->posicion_us = 0;
    app->pista_sel = -1;
    app->clip_sel = -1;
    app->hueco_pista = -1;
    app->preview_sucio = 1;
    if (app->vista) vista_previa_limpiar(app->vista);
    app_notificar(app);
}

typedef struct {
    App *app;
    Proyecto copia;
    char ruta[1024];
} ExportArgs;

static void export_progreso(void *ctx, double fraccion) {
    ExportArgs *a = ctx;
    pthread_mutex_lock(&a->app->export_mutex);
    a->app->export_progreso = fraccion;
    pthread_mutex_unlock(&a->app->export_mutex);
}

static void *export_hilo(void *arg) {
    ExportArgs *a = arg;
    char err[256] = {0};
    int r = motor_exportar_edicion(&a->copia, a->app->edicion, a->ruta, export_progreso, a, err, sizeof err);
    pthread_mutex_lock(&a->app->export_mutex);
    a->app->exportando = 0;
    a->app->export_hecho = 1;
    a->app->export_fallo = r < 0;
    a->app->export_progreso = r < 0 ? 0.0 : 1.0;
    if (r < 0)
        snprintf(a->app->export_msg, sizeof a->app->export_msg,
                 "Error: %.200s", err);
    else
        snprintf(a->app->export_msg, sizeof a->app->export_msg,
                 "Exportación terminada: %.180s", a->ruta);
    pthread_mutex_unlock(&a->app->export_mutex);

    free(a);
    return NULL;
}

static void export_error(App *app, const char *msg) {
    pthread_mutex_lock(&app->export_mutex);
    snprintf(app->export_msg, sizeof app->export_msg, "%s", msg);
    app->export_hecho = 0;
    app->export_progreso = 0.0;
    pthread_mutex_unlock(&app->export_mutex);
}

int app_exportar(App *app, const char *ruta, int ancho, int alto, int fps) {
    if (!app) return -1;
    if (!ruta || !*ruta) { export_error(app, "Ruta de salida vacía"); return -1; }
    if (app->exportando) return -1;
    if (proyecto_duracion_us(&app->proyecto) <= 0) {
        export_error(app, "El proyecto está vacío");
        return -1;
    }
    if (ancho <= 0 || alto <= 0 || (ancho % 2) || (alto % 2) || fps <= 0) {
        export_error(app, "Resolución o fps inválidos");
        return -1;
    }
    if (app->export_hilo_vivo) {
        pthread_join(app->export_hilo, NULL);
        app->export_hilo_vivo = 0;
    }

    ExportArgs *a = calloc(1, sizeof *a);
    if (!a) { export_error(app, "Sin memoria"); return -1; }
    a->app = app;
    a->copia = app->proyecto;
    a->copia.ancho = ancho;
    a->copia.alto = alto;
    a->copia.fps = fps;
    snprintf(a->ruta, sizeof a->ruta, "%s", ruta);

    pthread_mutex_lock(&app->export_mutex);
    app->exportando = 1;
    app->export_hecho = 0;
    app->export_fallo = 0;
    app->export_progreso = 0.0;
    snprintf(app->export_msg, sizeof app->export_msg, "Exportando…");
    pthread_mutex_unlock(&app->export_mutex);

    if (pthread_create(&app->export_hilo, NULL, export_hilo, a) != 0) {
        free(a);
        pthread_mutex_lock(&app->export_mutex);
        app->exportando = 0;
        snprintf(app->export_msg, sizeof app->export_msg,
                 "No se pudo iniciar la exportación");
        pthread_mutex_unlock(&app->export_mutex);
        return -1;
    }
    app->export_hilo_vivo = 1;
    app_notificar(app);
    return 0;
}

void app_tick(App *app) {
    if (!app) return;
    if (app->preview) preview_actualizar(app->preview);

    if (app->reproduciendo && app->preview) {
        int64_t p = preview_posicion_us(app->preview);
        if (p != app->posicion_us) app->posicion_us = p;
        if (app->vista) vista_previa_actualizar(app->vista);
        if (app->linea) linea_tiempo_actualizar(app->linea);
    }
    if (app->exportacion) exportacion_actualizar(app->exportacion);
    /* Tras terminar una exportación hay que rehabilitar los botones de la
       biblioteca aunque el hilo trabajador no pueda tocar GTK. */
    if (app->biblioteca) biblioteca_actualizar(app->biblioteca);
}
