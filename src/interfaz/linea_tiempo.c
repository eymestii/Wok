#include "linea_tiempo.h"
#include "app_edicion.h"
#include "biblioteca.h"
#include "modelo/edicion.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <cairo.h>
#include <gtk/gtk.h>
#include "ui_tiempo.h"

#define LT_X0 96.0
#define LT_MARGEN_DER 12.0
#define LT_REGLA 24.0
#define LT_PISTA 54.0
#define LT_HUECO 6.0
#define LT_MARGEN_INF 8.0
#define LT_PI 3.14159265358979323846

typedef struct {
    double x0;
    double usable;
    double px_us;
    int ruler_h;
    int track_h;
    int gap;
    int y_pistas;
    int64_t dur;
} Layout;

static void calc_layout(ComponenteLineaTiempo *c, Layout *l) {
    int ancho = gtk_widget_get_width(c->area);
    if (ancho < 10) ancho = 900;
    l->x0 = LT_X0;
    l->usable = (double)ancho - l->x0 - LT_MARGEN_DER;
    if (l->usable < 40.0) l->usable = 40.0;
    l->ruler_h = (int)LT_REGLA;
    l->track_h = (int)LT_PISTA;
    l->gap = (int)LT_HUECO;
    l->y_pistas = (int)LT_REGLA;
    l->dur = c->arrastrando ? c->drag_dur : proyecto_duracion_us(&c->app->proyecto);
    if (l->dur <= 0) l->dur = 10000000;
    l->px_us = l->usable / (double)l->dur;
}

static void ajustar_altura(ComponenteLineaTiempo *c) {
    size_t n = c->app ? c->app->proyecto.n_pistas : 0;
    int alto = (int)(LT_REGLA + (double)n * (LT_PISTA + LT_HUECO) +
                     LT_MARGEN_INF + 2.0);
    if (alto < 100) alto = 100;
    gtk_widget_set_size_request(c->area, -1, alto);
}

static void rect_redondeado(cairo_t *cr, double x, double y, double w, double h,
                            double r) {
    if (r > w / 2.0) r = w / 2.0;
    if (r > h / 2.0) r = h / 2.0;
    if (r < 0.0) r = 0.0;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -LT_PI / 2.0, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, LT_PI / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, LT_PI / 2.0, LT_PI);
    cairo_arc(cr, x + r, y + r, r, LT_PI, 3.0 * LT_PI / 2.0);
    cairo_close_path(cr);
}

static int64_t elegir_paso(int64_t dur, double usable) {
    static const int64_t pasos[] = {
        100000, 200000, 500000, 1000000, 2000000, 5000000, 10000000,
        15000000, 30000000, 60000000, 120000000, 300000000, 600000000,
        900000000, 1800000000LL, 3600000000LL
    };
    double max_marcas = usable / 90.0;
    if (max_marcas < 2.0) max_marcas = 2.0;
    size_t n = sizeof pasos / sizeof pasos[0];
    for (size_t i = 0; i < n; i++) {
        if ((double)dur / (double)pasos[i] <= max_marcas) return pasos[i];
    }
    return pasos[n - 1];
}

static const char *nombre_base(const char *ruta) {
    const char *base = strrchr(ruta, '/');
    return base ? base + 1 : ruta;
}

static void on_dibujar(GtkDrawingArea *area, cairo_t *cr, int ancho, int alto,
                       gpointer data) {
    (void)area;
    (void)ancho;
    ComponenteLineaTiempo *c = data;
    App *app = c->app;
    Layout l;
    calc_layout(c, &l);

    cairo_set_source_rgb(cr, 0.075, 0.082, 0.094);
    cairo_paint(cr);

    double x_fin = l.x0 + l.usable;

    /* Fondo de la regla. */
    cairo_set_source_rgb(cr, 0.095, 0.103, 0.117);
    cairo_rectangle(cr, 0, 0, ancho, l.ruler_h);
    cairo_fill(cr);

    /* Regla y rejilla. */
    int64_t paso = elegir_paso(l.dur, l.usable);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 10);
    for (int64_t t = 0; t <= l.dur; t += paso) {
        double x = l.x0 + (double)t * l.px_us;
        if (x > x_fin + 0.5) break;

        cairo_set_source_rgba(cr, 0.35, 0.38, 0.44, 0.45);
        cairo_set_line_width(cr, 1.0);
        cairo_move_to(cr, x + 0.5, (double)l.ruler_h);
        cairo_line_to(cr, x + 0.5, (double)alto);
        cairo_stroke(cr);

        cairo_set_source_rgb(cr, 0.72, 0.75, 0.81);
        cairo_move_to(cr, x + 0.5, 0.0);
        cairo_line_to(cr, x + 0.5, 6.0);
        cairo_stroke(cr);

        char etiqueta[32];
        ui_formatear_tick(t, paso, etiqueta, sizeof etiqueta);
        cairo_set_source_rgb(cr, 0.62, 0.66, 0.73);
        cairo_move_to(cr, x + 4.0, 15.0);
        cairo_show_text(cr, etiqueta);
    }

    /* Línea del canal de nombres. */
    cairo_set_source_rgb(cr, 0.24, 0.26, 0.30);
    cairo_set_line_width(cr, 1.0);
    cairo_move_to(cr, l.x0 - 0.5, 0.0);
    cairo_line_to(cr, l.x0 - 0.5, (double)alto);
    cairo_stroke(cr);

    /* Pistas y clips. */
    size_t n_pistas = app->proyecto.n_pistas;
    for (size_t i = 0; i < n_pistas; i++) {
        const Pista *pista = &app->proyecto.pistas[i];
        double ty = (double)l.y_pistas + (double)i * (l.track_h + l.gap);

        cairo_set_source_rgb(cr, 0.105, 0.114, 0.130);
        cairo_rectangle(cr, l.x0, ty, l.usable, l.track_h);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 0.18, 0.20, 0.24);
        cairo_set_line_width(cr, 1.0);
        cairo_rectangle(cr, l.x0 + 0.5, ty + 0.5, l.usable - 1.0,
                        l.track_h - 1.0);
        cairo_stroke(cr);

        const char *nombre = pista->nombre[0] ? pista->nombre
                           : (pista->tipo == PISTA_VIDEO ? "Vídeo" : "Audio");
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                               CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 12);
        if (app->pista_sel == (int)i && app->clip_sel < 0)
            cairo_set_source_rgb(cr, 0.93, 0.68, 0.16);
        else
            cairo_set_source_rgb(cr, 0.78, 0.81, 0.86);
        cairo_move_to(cr, 10.0, ty + l.track_h / 2.0 + 4.0);
        cairo_show_text(cr, nombre);

        if (app->hueco_pista == (int)i &&
            app->hueco_hasta_us > app->hueco_desde_us) {
            double hx = l.x0 + (double)app->hueco_desde_us * l.px_us;
            double hw = (double)(app->hueco_hasta_us -
                                 app->hueco_desde_us) * l.px_us;
            cairo_set_source_rgba(cr, 0.93, 0.68, 0.16, 0.28);
            rect_redondeado(cr, hx, ty + 5.0, hw, (double)l.track_h - 10.0,
                            6.0);
            cairo_fill_preserve(cr);
            cairo_set_source_rgb(cr, 1.0, 0.86, 0.48);
            cairo_set_line_width(cr, 2.0);
            cairo_stroke(cr);
        }

        for (size_t j = 0; j < pista->n_clips; j++) {
            const Clip *cl = &pista->clips[j];
            double cx = l.x0 + (double)cl->inicio_us * l.px_us;
            double cw = (double)clip_duracion_us(cl) * l.px_us;
            if (cw < 4.0) cw = 4.0;
            if (cx + cw < l.x0 || cx > x_fin) continue;
            double cy = ty + 5.0;
            double ch = (double)l.track_h - 10.0;
            int sel = (app->pista_sel == (int)i && app->clip_sel == (int)j);

            if (sel) {
                cairo_set_source_rgb(cr, 0.93, 0.68, 0.16);
            } else if (pista->tipo == PISTA_VIDEO) {
                cairo_set_source_rgb(cr, 0.23, 0.44, 0.83);
            } else {
                cairo_set_source_rgb(cr, 0.18, 0.62, 0.42);
            }
            rect_redondeado(cr, cx, cy, cw, ch, 6.0);
            cairo_fill_preserve(cr);
            if (sel) {
                cairo_set_source_rgb(cr, 1.0, 0.86, 0.48);
                cairo_set_line_width(cr, 2.0);
            } else {
                cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.30);
                cairo_set_line_width(cr, 1.0);
            }
            cairo_stroke(cr);

            cairo_save(cr);
            cairo_rectangle(cr, cx + 1.0, cy, cw - 2.0, ch);
            cairo_clip(cr);
            cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                                   CAIRO_FONT_WEIGHT_NORMAL);
            cairo_set_font_size(cr, 11);
            if (sel) cairo_set_source_rgb(cr, 0.10, 0.08, 0.04);
            else cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
            cairo_move_to(cr, cx + 8.0, cy + ch / 2.0 + 4.0);
            cairo_show_text(cr, nombre_base(cl->ruta));
            cairo_restore(cr);

            if (pista->tipo == PISTA_VIDEO && app->edicion) {
                size_t nk = 0;
                const KeyframeZoom *kf =
                    edicion_keyframes(app->edicion, cl, &nk);
                double ky = cy + ch - 9.0;
                for (size_t k = 0; k < nk; k++) {
                    int64_t rel = kf[k].tiempo_us - cl->desde_us;
                    if (rel < 0 || rel > clip_duracion_us(cl)) continue;
                    double kx = l.x0 + (double)(cl->inicio_us + rel) * l.px_us;
                    if (kx < cx - 1.0 || kx > cx + cw + 1.0) continue;
                    if (kx < cx + 5.0) kx = cx + 5.0;
                    if (kx > cx + cw - 5.0) kx = cx + cw - 5.0;

                    const double r = 4.5;
                    cairo_move_to(cr, kx, ky - r);
                    cairo_line_to(cr, kx + r, ky);
                    cairo_line_to(cr, kx, ky + r);
                    cairo_line_to(cr, kx - r, ky);
                    cairo_close_path(cr);
                    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
                    cairo_fill_preserve(cr);
                    cairo_set_source_rgb(cr, 0.06, 0.07, 0.09);
                    cairo_set_line_width(cr, 1.0);
                    cairo_stroke(cr);
                }
            }
        }
    }

    /* Cabezal de reproducción. */
    double px = l.x0 + (double)app->posicion_us * l.px_us;
    if (px < l.x0) px = l.x0;
    if (px > x_fin) px = x_fin;
    cairo_set_source_rgb(cr, 1.0, 0.36, 0.36);
    cairo_set_line_width(cr, 1.5);
    cairo_move_to(cr, px, 0.0);
    cairo_line_to(cr, px, (double)alto);
    cairo_stroke(cr);
    cairo_move_to(cr, px - 5.0, 0.0);
    cairo_line_to(cr, px + 5.0, 0.0);
    cairo_line_to(cr, px, 9.0);
    cairo_close_path(cr);
    cairo_fill(cr);
}

static int hit_clip(ComponenteLineaTiempo *c, const Layout *l, double x,
                    double y, int *pista_out, int *clip_out) {
    App *app = c->app;
    if (y < l->y_pistas) return 0;
    int encontrado = 0;
    for (size_t i = 0; i < app->proyecto.n_pistas; i++) {
        double ty = (double)l->y_pistas + (double)i * (l->track_h + l->gap);
        if (y < ty || y > ty + l->track_h) continue;
        const Pista *pista = &app->proyecto.pistas[i];
        for (size_t j = 0; j < pista->n_clips; j++) {
            const Clip *cl = &pista->clips[j];
            double cx = l->x0 + (double)cl->inicio_us * l->px_us;
            double cw = (double)clip_duracion_us(cl) * l->px_us;
            if (cw < 4.0) cw = 4.0;
            if (x >= cx && x <= cx + cw) {
                *pista_out = (int)i;
                *clip_out = (int)j;
                encontrado = 1;
            }
        }
    }
    return encontrado;
}

static int64_t tiempo_en_x(const Layout *l, double x) {
    double t = (x - l->x0) / l->px_us;
    if (t < 0.0) t = 0.0;
    int64_t us = (int64_t)llround(t);
    if (us > l->dur) us = l->dur;
    if (us < 0) us = 0;
    return us;
}

/* 1 si (x, y) cae en un espacio vacío entre clips (o antes del primero). */
static int hit_hueco(ComponenteLineaTiempo *c, const Layout *l, double x,
                     double y, int *pista_out, int64_t *desde_out,
                     int64_t *hasta_out) {
    App *app = c->app;
    if (y < l->y_pistas || x < l->x0) return 0;
    int64_t t = tiempo_en_x(l, x);
    for (size_t i = 0; i < app->proyecto.n_pistas; i++) {
        double ty = (double)l->y_pistas + (double)i * (l->track_h + l->gap);
        if (y < ty || y > ty + l->track_h) continue;
        const Pista *pista = &app->proyecto.pistas[i];
        int64_t prev_fin = 0;
        for (size_t j = 0; j < pista->n_clips; j++) {
            const Clip *cl = &pista->clips[j];
            int64_t ini = cl->inicio_us;
            int64_t fin = clip_fin_us(cl);
            if (ini > prev_fin && t >= prev_fin && t < ini) {
                *pista_out = (int)i;
                *desde_out = prev_fin;
                *hasta_out = ini;
                return 1;
            }
            if (fin > prev_fin) prev_fin = fin;
        }
    }
    return 0;
}

static void on_press(GtkGestureClick *gesto, int n_press, double x, double y,
                     gpointer data) {
    (void)n_press;
    if (gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(gesto)) != 1)
        return;
    ComponenteLineaTiempo *c = data;
    App *app = c->app;
    gtk_widget_grab_focus(c->area);

    Layout l;
    calc_layout(c, &l);

    if (y < l.ruler_h) {
        app_buscar(app, tiempo_en_x(&l, x));
        return;
    }

    if (x < l.x0) {
        /* Clic en el nombre de una pista: la selecciona (para reordenarla). */
        for (size_t i = 0; i < app->proyecto.n_pistas; i++) {
            double ty = (double)l.y_pistas +
                        (double)i * (l.track_h + l.gap);
            if (y >= ty && y <= ty + l.track_h) {
                if (!app->exportando) app_seleccionar(app, (int)i, -1);
                return;
            }
        }
        return; /* columna de nombres: no mueve el cursor */
    }

    int pi = -1, ci = -1;
    if (hit_clip(c, &l, x, y, &pi, &ci)) {
        app_seleccionar(app, pi, ci);
        if (app->exportando) return;
        c->arrastrando = 1;
        c->drag_pista = pi;
        c->drag_clip = ci;
        c->drag_inicio_orig = app->proyecto.pistas[pi].clips[ci].inicio_us;
        c->drag_x = x;
        c->drag_px_us = l.px_us;
        c->drag_dur = l.dur;
        c->drag_movido = 0;
    } else {
        int hp = -1;
        int64_t hd = 0, hh = 0;
        if (hit_hueco(c, &l, x, y, &hp, &hd, &hh)) {
            app_seleccionar_hueco(app, hp, hd, hh);
        } else {
            app_seleccionar(app, -1, -1);
            app_buscar(app, tiempo_en_x(&l, x));
        }
    }
}

static void on_motion(GtkEventControllerMotion *control, double x, double y,
                      gpointer data) {
    (void)control;
    (void)y;
    ComponenteLineaTiempo *c = data;
    if (!c->arrastrando) return;
    App *app = c->app;
    if (app->exportando) return;
    if (c->drag_pista < 0 || (size_t)c->drag_pista >= app->proyecto.n_pistas) {
        c->arrastrando = 0;
        return;
    }
    Pista *pista = &app->proyecto.pistas[c->drag_pista];
    if (c->drag_clip < 0 || (size_t)c->drag_clip >= pista->n_clips) {
        c->arrastrando = 0;
        return;
    }

    double dx = x - c->drag_x;
    int64_t delta = (int64_t)llround(dx / c->drag_px_us);
    int64_t nuevo = c->drag_inicio_orig + delta;
    if (nuevo < 0) nuevo = 0;
    Clip *cl = &pista->clips[c->drag_clip];
    if (nuevo != cl->inicio_us) {
        cl->inicio_us = nuevo;
        c->drag_movido = 1;
        gtk_widget_queue_draw(c->area);
    }
}

static void on_release(GtkGestureClick *gesto, int n_press, double x, double y,
                       gpointer data) {
    (void)n_press;
    (void)x;
    (void)y;
    if (gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(gesto)) != 1)
        return;
    ComponenteLineaTiempo *c = data;
    if (!c->arrastrando) return;
    c->arrastrando = 0;

    App *app = c->app;
    if (c->drag_movido) {
        if (!app->exportando && c->drag_pista >= 0 &&
            (size_t)c->drag_pista < app->proyecto.n_pistas) {
            pista_ordenar_clips(&app->proyecto.pistas[c->drag_pista]);
        }
        c->drag_movido = 0;
        app_editar_hecho(app);
    } else {
        gtk_widget_queue_draw(c->area);
    }
}

static void aplicar_zoom_entrada(ComponenteLineaTiempo *c);

static gboolean on_key(GtkEventControllerKey *control, guint keyval,
                       guint keycode, GdkModifierType estado, gpointer data) {
    (void)control;
    (void)keycode;
    (void)estado;
    ComponenteLineaTiempo *c = data;
    if (keyval == GDK_KEY_Delete || keyval == GDK_KEY_BackSpace) {
        if (c->app->hueco_pista >= 0)
            app_quitar_hueco_seleccionado(c->app);
        else
            app_quitar_clip_seleccionado(c->app);
        return TRUE;
    }
    if (keyval == GDK_KEY_c || keyval == GDK_KEY_C) {
        app_cortar_en_cursor(c->app);
        return TRUE;
    }
    if (keyval == GDK_KEY_k || keyval == GDK_KEY_K) {
        app_poner_animacion_en_cursor(c->app, !app_clip_animado(c->app));
        return TRUE;
    }
    if (keyval == GDK_KEY_q || keyval == GDK_KEY_Q) {
        app_keyframe_quitar_en_cursor(c->app);
        return TRUE;
    }
    return FALSE;
}

static void poner_texto_zoom(ComponenteLineaTiempo *c, float zoom) {
    if (!c->entrada_zoom) return;
    char texto[32];
    snprintf(texto, sizeof texto, "%.0f", (double)zoom * 100.0);
    if (strcmp(gtk_editable_get_text(GTK_EDITABLE(c->entrada_zoom)), texto) != 0)
        gtk_editable_set_text(GTK_EDITABLE(c->entrada_zoom), texto);
}

static int parsear_zoom_entrada(ComponenteLineaTiempo *c, float *zoom_out) {
    if (!c->entrada_zoom || !zoom_out) return -1;
    const char *texto = gtk_editable_get_text(GTK_EDITABLE(c->entrada_zoom));
    if (!texto) return -1;

    char *fin = NULL;
    double valor = g_ascii_strtod(texto, &fin);
    if (fin == texto) return -1;
    while (*fin == ' ' || *fin == '\t') fin++;
    if (*fin == '%') {
        fin++;
        while (*fin == ' ' || *fin == '\t') fin++;
    }
    if (*fin != '\0') return -1;
    if (!isfinite(valor)) return -1;

    double minimo = (double)EDICION_ZOOM_MIN * 100.0;
    double maximo = (double)EDICION_ZOOM_MAX * 100.0;
    if (valor < minimo - 1e-6 || valor > maximo + 1e-6) return -1;

    float zoom = (float)(valor / 100.0);
    if (zoom < EDICION_ZOOM_MIN) zoom = EDICION_ZOOM_MIN;
    if (zoom > EDICION_ZOOM_MAX) zoom = EDICION_ZOOM_MAX;
    *zoom_out = zoom;
    return 0;
}

static void aplicar_zoom_entrada(ComponenteLineaTiempo *c) {
    if (!c || !c->entrada_zoom) return;
    float zoom = 1.0f;
    if (parsear_zoom_entrada(c, &zoom) < 0 || !c->app ||
        app_poner_zoom_en_cursor(c->app, zoom) < 0) {
        if (c->app) poner_texto_zoom(c, app_zoom_en_cursor(c->app));
        return;
    }
    poner_texto_zoom(c, zoom);
}

static void on_zoom_activada(GtkEntry *entrada, gpointer data) {
    (void)entrada;
    aplicar_zoom_entrada(data);
}

static void on_zoom_foco_salir(GtkEventControllerFocus *control, gpointer data) {
    (void)control;
    aplicar_zoom_entrada(data);
}

static void on_cortar(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_cortar_en_cursor(c->app);
}

static void on_animar_cambiada(GtkCheckButton *chk, gpointer data) {
    ComponenteLineaTiempo *c = data;
    if (c->actualizando_animacion) return;
    int activar = gtk_check_button_get_active(chk);
    if (app_poner_animacion_en_cursor(c->app, activar) < 0)
        linea_tiempo_actualizar(c);
}

static void on_quitar_keyframe(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_keyframe_quitar_en_cursor(c->app);
}

#define PASO_ENCUADRE 0.05f

static void on_mover_izq(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_mover_encuadre_en_cursor(c->app, -PASO_ENCUADRE, 0.0f);
}

static void on_mover_der(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_mover_encuadre_en_cursor(c->app, PASO_ENCUADRE, 0.0f);
}

static void on_mover_arr(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_mover_encuadre_en_cursor(c->app, 0.0f, -PASO_ENCUADRE);
}

static void on_mover_abajo(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_mover_encuadre_en_cursor(c->app, 0.0f, PASO_ENCUADRE);
}

static void on_centrar(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_centrar_encuadre_en_cursor(c->app);
}

static void on_agregar_video(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_agregar_pista(c->app, PISTA_VIDEO);
}

static void on_agregar_audio(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_agregar_pista(c->app, PISTA_AUDIO);
}

static void on_subir_pista(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_mover_pista(c->app, -1);
}

static void on_bajar_pista(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteLineaTiempo *c = data;
    app_mover_pista(c->app, 1);
}

static gboolean on_drop(GtkDropTarget *destino, const GValue *valor,
                        double x, double y, gpointer data) {
    (void)destino;
    (void)x;
    ComponenteLineaTiempo *c = data;
    App *app = c->app;
    if (!app || app->exportando || !G_VALUE_HOLDS_STRING(valor)) return FALSE;

    const char *ruta = g_value_get_string(valor);
    if (!ruta || !*ruta || !app->biblioteca) return FALSE;
    const Media *m = biblioteca_buscar_ruta(app->biblioteca, ruta);
    if (!m) return FALSE;

    /* Pista concreta bajo el puntero; si no, zona vacía/regla. */
    int pista_destino = -1;
    Layout l;
    calc_layout(c, &l);
    if (y >= l.y_pistas && x >= l.x0) {
        for (size_t i = 0; i < app->proyecto.n_pistas; i++) {
            double ty = (double)l.y_pistas + (double)i * (l.track_h + l.gap);
            if (y >= ty && y <= ty + l.track_h) {
                pista_destino = (int)i;
                break;
            }
        }
    }

    if (pista_destino >= 0) {
        const Pista *pd = &app->proyecto.pistas[pista_destino];
        int es_video = pd->tipo == PISTA_VIDEO;
        if ((es_video && !m->sonda.tiene_video) ||
            (!es_video && !m->sonda.tiene_audio))
            return FALSE;
        return app_anadir_clip_en_pista(app, pista_destino, m->ruta,
                                        m->sonda.duracion_us) == 0;
    }

    int tipo = -1;
    int anadido = 0;
    if ((tipo < 0 || tipo == PISTA_VIDEO) && m->sonda.tiene_video) {
        if (app_anadir_clip(app, m->ruta, 1, m->sonda.duracion_us) == 0)
            anadido = 1;
    }
    if ((tipo < 0 || tipo == PISTA_AUDIO) && m->sonda.tiene_audio) {
        if (app_anadir_clip(app, m->ruta, 0, m->sonda.duracion_us) == 0)
            anadido = 1;
    }
    return anadido ? TRUE : FALSE;
}

ComponenteLineaTiempo *linea_tiempo_crear(App *app) {
    ComponenteLineaTiempo *c = g_new0(ComponenteLineaTiempo, 1);
    c->app = app;
    c->drag_pista = -1;
    c->drag_clip = -1;

    c->raiz = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(c->raiz, "panel");
    gtk_widget_set_margin_top(c->raiz, 6);
    gtk_widget_set_margin_bottom(c->raiz, 6);
    gtk_widget_set_margin_start(c->raiz, 8);
    gtk_widget_set_margin_end(c->raiz, 8);

    GtkWidget *fila_edicion = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);

    GtkWidget *btn_video = gtk_button_new_with_label("+ Vídeo");
    gtk_widget_set_tooltip_text(btn_video, "Crear una pista de vídeo");
    g_signal_connect(btn_video, "clicked", G_CALLBACK(on_agregar_video), c);
    gtk_box_append(GTK_BOX(fila_edicion), btn_video);

    GtkWidget *btn_audio = gtk_button_new_with_label("+ Audio");
    gtk_widget_set_tooltip_text(btn_audio, "Crear una pista de audio");
    g_signal_connect(btn_audio, "clicked", G_CALLBACK(on_agregar_audio), c);
    gtk_box_append(GTK_BOX(fila_edicion), btn_audio);

    c->btn_subir_pista = gtk_button_new_with_label("Subir pista");
    gtk_widget_set_tooltip_text(c->btn_subir_pista,
                                "Subir la pista de vídeo seleccionada");
    g_signal_connect(c->btn_subir_pista, "clicked",
                     G_CALLBACK(on_subir_pista), c);
    gtk_box_append(GTK_BOX(fila_edicion), c->btn_subir_pista);

    c->btn_bajar_pista = gtk_button_new_with_label("Bajar pista");
    gtk_widget_set_tooltip_text(c->btn_bajar_pista,
                                "Bajar la pista de vídeo seleccionada");
    g_signal_connect(c->btn_bajar_pista, "clicked",
                     G_CALLBACK(on_bajar_pista), c);
    gtk_box_append(GTK_BOX(fila_edicion), c->btn_bajar_pista);

    c->btn_cortar = gtk_button_new_with_label("Cortar [C]");
    gtk_widget_set_tooltip_text(c->btn_cortar, "Dividir el clip en el cursor");
    g_signal_connect(c->btn_cortar, "clicked", G_CALLBACK(on_cortar), c);
    gtk_box_append(GTK_BOX(fila_edicion), c->btn_cortar);

    c->entrada_zoom = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(c->entrada_zoom), "100");
    gtk_editable_set_width_chars(GTK_EDITABLE(c->entrada_zoom), 5);
    gtk_entry_set_max_length(GTK_ENTRY(c->entrada_zoom), 8);
    gtk_widget_set_size_request(c->entrada_zoom, 64, -1);
    gtk_widget_set_margin_start(c->entrada_zoom, 12);
    gtk_widget_set_tooltip_text(c->entrada_zoom,
        "Zoom en % (5–2000). Pulsa Intro o sal del campo para aplicar");
    g_signal_connect(c->entrada_zoom, "activate",
                     G_CALLBACK(on_zoom_activada), c);
    GtkEventController *foco_zoom = gtk_event_controller_focus_new();
    g_signal_connect(foco_zoom, "leave",
                     G_CALLBACK(on_zoom_foco_salir), c);
    gtk_widget_add_controller(c->entrada_zoom, foco_zoom);
    gtk_box_append(GTK_BOX(fila_edicion), c->entrada_zoom);

    c->btn_mover_izq = gtk_button_new_with_label("←");
    gtk_widget_set_tooltip_text(c->btn_mover_izq, "Mover el vídeo a la izquierda");
    gtk_widget_set_size_request(c->btn_mover_izq, 36, -1);
    g_signal_connect(c->btn_mover_izq, "clicked", G_CALLBACK(on_mover_izq), c);
    gtk_box_append(GTK_BOX(fila_edicion), c->btn_mover_izq);

    c->btn_mover_arr = gtk_button_new_with_label("↑");
    gtk_widget_set_tooltip_text(c->btn_mover_arr, "Mover el vídeo hacia arriba");
    gtk_widget_set_size_request(c->btn_mover_arr, 36, -1);
    g_signal_connect(c->btn_mover_arr, "clicked", G_CALLBACK(on_mover_arr), c);
    gtk_box_append(GTK_BOX(fila_edicion), c->btn_mover_arr);

    c->btn_mover_abajo = gtk_button_new_with_label("↓");
    gtk_widget_set_tooltip_text(c->btn_mover_abajo, "Mover el vídeo hacia abajo");
    gtk_widget_set_size_request(c->btn_mover_abajo, 36, -1);
    g_signal_connect(c->btn_mover_abajo, "clicked",
                     G_CALLBACK(on_mover_abajo), c);
    gtk_box_append(GTK_BOX(fila_edicion), c->btn_mover_abajo);

    c->btn_mover_der = gtk_button_new_with_label("→");
    gtk_widget_set_tooltip_text(c->btn_mover_der, "Mover el vídeo a la derecha");
    gtk_widget_set_size_request(c->btn_mover_der, 36, -1);
    g_signal_connect(c->btn_mover_der, "clicked", G_CALLBACK(on_mover_der), c);
    gtk_box_append(GTK_BOX(fila_edicion), c->btn_mover_der);

    c->btn_centrar = gtk_button_new_with_label("Centrar");
    gtk_widget_set_tooltip_text(c->btn_centrar,
                                "Volver a centrar el vídeo sin cambiar el zoom");
    gtk_widget_set_margin_start(c->btn_centrar, 6);
    g_signal_connect(c->btn_centrar, "clicked", G_CALLBACK(on_centrar), c);
    gtk_box_append(GTK_BOX(fila_edicion), c->btn_centrar);

    c->chk_animar = gtk_check_button_new_with_label("Animar [K]");
    gtk_widget_set_tooltip_text(c->chk_animar,
        "Activar/desactivar la animación por keyframes del clip");
    gtk_widget_set_margin_start(c->chk_animar, 10);
    g_signal_connect(c->chk_animar, "toggled",
                     G_CALLBACK(on_animar_cambiada), c);
    gtk_box_append(GTK_BOX(fila_edicion), c->chk_animar);

    c->btn_quitar_keyframe = gtk_button_new_with_label("Quitar keyframe [Q]");
    gtk_widget_set_tooltip_text(c->btn_quitar_keyframe,
                                "Eliminar el keyframe bajo el cursor");
    g_signal_connect(c->btn_quitar_keyframe, "clicked",
                     G_CALLBACK(on_quitar_keyframe), c);
    gtk_box_append(GTK_BOX(fila_edicion), c->btn_quitar_keyframe);

    gtk_box_append(GTK_BOX(c->raiz), fila_edicion);

    c->area = gtk_drawing_area_new();
    gtk_widget_set_hexpand(c->area, TRUE);
    gtk_widget_set_vexpand(c->area, TRUE);
    gtk_widget_set_vexpand(c->raiz, TRUE);
    gtk_widget_set_focusable(c->area, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(c->area), on_dibujar, c, NULL);

    GtkGesture *click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), 1);
    g_signal_connect(click, "pressed", G_CALLBACK(on_press), c);
    g_signal_connect(click, "released", G_CALLBACK(on_release), c);
    gtk_widget_add_controller(c->area, GTK_EVENT_CONTROLLER(click));

    GtkEventController *motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "motion", G_CALLBACK(on_motion), c);
    gtk_widget_add_controller(c->area, motion);

    GtkEventController *teclas = gtk_event_controller_key_new();
    g_signal_connect(teclas, "key-pressed", G_CALLBACK(on_key), c);
    gtk_widget_add_controller(c->area, teclas);

    GtkDropTarget *drop = gtk_drop_target_new(G_TYPE_STRING, GDK_ACTION_COPY);
    g_signal_connect(drop, "drop", G_CALLBACK(on_drop), c);
    gtk_widget_add_controller(c->area, GTK_EVENT_CONTROLLER(drop));

    gtk_box_append(GTK_BOX(c->raiz), c->area);
    ajustar_altura(c);
    linea_tiempo_actualizar(c);
    return c;
}

GtkWidget *linea_tiempo_widget(ComponenteLineaTiempo *c) {
    return c ? c->raiz : NULL;
}

static int puede_mover_pista(const App *app, int delta) {
    if (!app || app->exportando) return 0;
    int i = app_pista_activa(app);
    if (i < 0) return 0;
    size_t n_video = 0;
    for (size_t k = 0; k < app->proyecto.n_pistas; k++) {
        if (app->proyecto.pistas[k].tipo == PISTA_VIDEO) n_video++;
    }
    if ((size_t)i >= n_video) return 0;
    int j = i + delta;
    return j >= 0 && (size_t)j < n_video;
}

void linea_tiempo_actualizar(ComponenteLineaTiempo *c) {
    if (!c) return;
    ajustar_altura(c);
    if (c->area) gtk_widget_queue_draw(c->area);

    App *app = c->app;
    Clip *clip = NULL;
    int es_video = 0;
    if (app && app->pista_sel >= 0 && app->clip_sel >= 0 &&
        (size_t)app->pista_sel < app->proyecto.n_pistas) {
        Pista *p = &app->proyecto.pistas[app->pista_sel];
        if ((size_t)app->clip_sel < p->n_clips) {
            clip = &p->clips[app->clip_sel];
            es_video = (p->tipo == PISTA_VIDEO);
        }
    }

    int ocupado = app && app->exportando;
    int seleccionado = clip && !ocupado;
    int editable = seleccionado && es_video;
    int64_t inicio = clip ? clip->inicio_us : 0;
    int64_t fin = clip ? clip_fin_us(clip) : 0;
    int64_t pos = app ? app->posicion_us : 0;
    int en_clip = editable && pos >= inicio && pos <= fin;
    int en_medio = seleccionado && pos > inicio && pos < fin;

    if (c->btn_subir_pista)
        gtk_widget_set_sensitive(c->btn_subir_pista,
                                 puede_mover_pista(app, -1));
    if (c->btn_bajar_pista)
        gtk_widget_set_sensitive(c->btn_bajar_pista,
                                 puede_mover_pista(app, 1));
    if (c->btn_cortar)
        gtk_widget_set_sensitive(c->btn_cortar, en_medio);
    GtkWidget *controles_encuadre[] = {
        c->entrada_zoom,
        c->btn_mover_izq, c->btn_mover_arr,
        c->btn_mover_abajo, c->btn_mover_der,
        c->btn_centrar, c->chk_animar,
    };
    for (size_t i = 0; i < sizeof controles_encuadre / sizeof controles_encuadre[0]; i++)
        if (controles_encuadre[i])
            gtk_widget_set_sensitive(controles_encuadre[i], en_clip);
    if (c->btn_quitar_keyframe)
        gtk_widget_set_sensitive(c->btn_quitar_keyframe,
                                 en_clip && app_hay_keyframe_en_cursor(app));
    if (c->chk_animar) {
        c->actualizando_animacion = 1;
        gtk_check_button_set_active(GTK_CHECK_BUTTON(c->chk_animar),
                                    editable && app_clip_animado(app));
        c->actualizando_animacion = 0;
    }
    if (c->entrada_zoom) {
        if (!gtk_widget_has_focus(c->entrada_zoom)) {
            float z = en_clip ? app_zoom_en_cursor(app) : 1.0f;
            poner_texto_zoom(c, z);
        }
    }
}
