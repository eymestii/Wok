#include "vista_previa.h"
#include "motor/preview_zoom.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <cairo.h>
#include <gtk/gtk.h>

#include "linea_tiempo.h"
#include "multimedia/nv12_rgb.h"

void vista_previa_cancelar_seek(ComponenteVistaPrevia *c) {
    if (!c) return;
    if (c->seek_timeout) {
        g_source_remove(c->seek_timeout);
        c->seek_timeout = 0;
    }
}

static void liberar_imagen(ComponenteVistaPrevia *c) {
    if (c->surf) {
        cairo_surface_destroy((cairo_surface_t *)c->surf);
        c->surf = NULL;
    }
    if (c->conv) {
        nv12_rgb_liberar((Nv12Rgb *)c->conv);
        c->conv = NULL;
    }
    g_free(c->rgb);
    c->rgb = NULL;
    c->ancho = 0;
    c->alto = 0;
    c->stride = 0;
    c->tiene_imagen = 0;
}

static int preparar_imagen(ComponenteVistaPrevia *c, int ancho, int alto,
                           char *error, size_t error_tam) {
    if (c->rgb && c->ancho == ancho && c->alto == alto) return 0;

    liberar_imagen(c);
    int stride = cairo_format_stride_for_width(CAIRO_FORMAT_RGB24, ancho);
    if (stride <= 0) {
        snprintf(error, error_tam, "tamaño de imagen inválido");
        return -1;
    }
    c->rgb = g_malloc0((gsize)stride * (gsize)alto);
    c->stride = stride;
    c->ancho = ancho;
    c->alto = alto;
    c->surf = cairo_image_surface_create_for_data(
        c->rgb, CAIRO_FORMAT_RGB24, ancho, alto, stride);
    if (cairo_surface_status((cairo_surface_t *)c->surf) != CAIRO_STATUS_SUCCESS) {
        snprintf(error, error_tam, "no se pudo crear la superficie de dibujo");
        liberar_imagen(c);
        return -1;
    }
    c->conv = nv12_rgb_crear(ancho, alto, error, error_tam);
    if (!c->conv) {
        liberar_imagen(c);
        return -1;
    }
    return 0;
}

static void on_fotograma(void *ctx, const Fotograma *f) {
    ComponenteVistaPrevia *c = ctx;
    char err[256] = {0};
    if (!f || !f->nv12 || f->ancho <= 0 || f->alto <= 0) return;
    if (preparar_imagen(c, f->ancho, f->alto, err, sizeof err) < 0) {
        snprintf(c->error_msg, sizeof c->error_msg, "%s", err);
        return;
    }
    if (nv12_rgb_convertir((Nv12Rgb *)c->conv, f->nv12, c->rgb, c->stride,
                           err, sizeof err) < 0) {
        snprintf(c->error_msg, sizeof c->error_msg, "%s", err);
        return;
    }
    c->tiene_imagen = 1;
    c->error_msg[0] = '\0';
    if (c->area) gtk_widget_queue_draw(c->area);
}

static void on_fin(void *ctx) {
    ComponenteVistaPrevia *c = ctx;
    App *app = c->app;
    app->reproduciendo = 0;
    app->preview_sucio = 1;
    if (app->preview) app->posicion_us = preview_duracion_us(app->preview);
    app_notificar(app);
}

static void on_error(void *ctx, const char *mensaje) {
    ComponenteVistaPrevia *c = ctx;
    App *app = c->app;
    app->reproduciendo = 0;
    app->preview_sucio = 1;
    snprintf(c->error_msg, sizeof c->error_msg, "%s",
             mensaje ? mensaje : "error desconocido");
    app_notificar(app);
}

static void on_dibujar(GtkDrawingArea *area, cairo_t *cr, int ancho, int alto,
                       gpointer data) {
    (void)area;
    ComponenteVistaPrevia *c = data;

    cairo_set_source_rgb(cr, 0.045, 0.05, 0.06);
    cairo_paint(cr);

    if (!c->tiene_imagen || !c->surf) return;

    cairo_surface_t *surf = c->surf;
    double iw = cairo_image_surface_get_width(surf);
    double ih = cairo_image_surface_get_height(surf);
    if (iw <= 0 || ih <= 0) return;

    double sx = ancho / iw;
    double sy = alto / ih;
    double s = sx < sy ? sx : sy;
    double dw = iw * s;
    double dh = ih * s;
    double dx = (ancho - dw) / 2.0;
    double dy = (alto - dh) / 2.0;

    cairo_save(cr);
    cairo_translate(cr, dx, dy);
    cairo_scale(cr, s, s);
    cairo_set_source_surface(cr, surf, 0, 0);
    cairo_paint(cr);
    cairo_restore(cr);
}

static gboolean seek_timeout_cb(gpointer data) {
    ComponenteVistaPrevia *c = data;
    c->seek_timeout = 0;
    app_buscar(c->app, c->seek_pendiente_us);
    return G_SOURCE_REMOVE;
}

static void on_escala_cambiada(GtkRange *rango, gpointer data) {
    ComponenteVistaPrevia *c = data;
    if (c->actualizando_escala) return;
    App *app = c->app;

    int64_t dur = proyecto_duracion_us(&app->proyecto);
    int64_t us = (int64_t)llround(gtk_range_get_value(rango));
    if (us < 0) us = 0;
    if (us > dur) us = dur;

    if (app->reproduciendo) {
        if (app->preview) preview_pausar(app->preview);
        app->reproduciendo = 0;
    }
    app->posicion_us = us;
    vista_previa_actualizar(c);

    vista_previa_cancelar_seek(c);
    c->seek_pendiente_us = us;
    c->seek_timeout = g_timeout_add(140, seek_timeout_cb, c);
}

static void on_area_click(GtkGestureClick *gesto, int n_press, double x, double y,
                          gpointer data) {
    (void)n_press;
    (void)x;
    (void)y;
    ComponenteVistaPrevia *c = data;
    if (gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(gesto)) != 1)
        return;
    app_alternar_reproduccion(c->app);
}

ComponenteVistaPrevia *vista_previa_crear(App *app) {
    ComponenteVistaPrevia *c = g_new0(ComponenteVistaPrevia, 1);
    c->app = app;
    c->dur_mostrada = -1;

    c->raiz = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(c->raiz, "panel");
    gtk_widget_set_hexpand(c->raiz, TRUE);
    gtk_widget_set_vexpand(c->raiz, TRUE);
    gtk_widget_set_margin_top(c->raiz, 8);
    gtk_widget_set_margin_bottom(c->raiz, 8);
    gtk_widget_set_margin_start(c->raiz, 8);
    gtk_widget_set_margin_end(c->raiz, 8);

    c->escala = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 1.0,
                                         100000.0);
    gtk_scale_set_draw_value(GTK_SCALE(c->escala), FALSE);
    gtk_widget_set_hexpand(c->escala, TRUE);
    gtk_widget_set_halign(c->escala, GTK_ALIGN_FILL);
    gtk_widget_set_valign(c->escala, GTK_ALIGN_END);
    gtk_widget_set_margin_start(c->escala, 8);
    gtk_widget_set_margin_end(c->escala, 8);
    gtk_widget_set_margin_bottom(c->escala, 6);
    g_signal_connect(c->escala, "value-changed", G_CALLBACK(on_escala_cambiada), c);

    c->area = gtk_drawing_area_new();
    gtk_widget_set_hexpand(c->area, TRUE);
    gtk_widget_set_vexpand(c->area, TRUE);
    gtk_widget_set_size_request(c->area, 160, 90);
    gtk_widget_set_cursor_from_name(c->area, "pointer");
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(c->area), on_dibujar, c, NULL);

    GtkWidget *overlay = gtk_overlay_new();
    gtk_widget_set_hexpand(overlay, TRUE);
    gtk_widget_set_vexpand(overlay, TRUE);
    gtk_overlay_set_child(GTK_OVERLAY(overlay), c->area);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), c->escala);
    gtk_box_append(GTK_BOX(c->raiz), overlay);

    GtkGesture *click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), 1);
    g_signal_connect(click, "released", G_CALLBACK(on_area_click), c);
    gtk_widget_add_controller(c->area, GTK_EVENT_CONTROLLER(click));

    vista_previa_actualizar(c);
    return c;
}

GtkWidget *vista_previa_widget(ComponenteVistaPrevia *c) {
    return c ? c->raiz : NULL;
}

int vista_previa_abrir(ComponenteVistaPrevia *c, int64_t desde_us,
                       char *error, size_t error_tam) {
    if (!c) return -1;
    App *app = c->app;

    vista_previa_cancelar_seek(c);
    if (app->preview) {
        preview_cerrar(app->preview);
        app->preview = NULL;
    }
    c->error_msg[0] = '\0';

    OyentePreview oyente = { on_fotograma, on_fin, on_error, c };
    Preview *pv = preview_abrir_con_edicion(&app->proyecto, app->edicion, &oyente, error, error_tam);
    if (!pv) {
        snprintf(c->error_msg, sizeof c->error_msg, "%s", error ? error : "");
        return -1;
    }

    int64_t dur = proyecto_duracion_us(&app->proyecto);
    int64_t inicio = desde_us;
    if (inicio < 0) inicio = 0;
    if (inicio > dur) inicio = dur;

    if (inicio > 0 && inicio < dur && app->proyecto.fps > 0) {
        int64_t fps = app->proyecto.fps;
        int64_t cuadro = (inicio * fps + 999999) / 1000000;
        int64_t ajustado = (cuadro * 1000000 + fps - 1) / fps;
        if (ajustado < dur) inicio = ajustado;
        else inicio = dur;
    }

    if (inicio > 0 && inicio < dur) {
        if (preview_buscar(pv, inicio, error, error_tam) < 0) {
            preview_cerrar(pv);
            snprintf(c->error_msg, sizeof c->error_msg, "%s", error ? error : "");
            return -1;
        }
    }

    app->preview = pv;
    app->preview_sucio = 0;
    app->posicion_us = inicio;
    return 0;
}

void vista_previa_actualizar(ComponenteVistaPrevia *c) {
    if (!c || !c->raiz) return;
    App *app = c->app;
    int64_t dur = proyecto_duracion_us(&app->proyecto);

    if (dur != c->dur_mostrada) {
        c->actualizando_escala = 1;
        gtk_range_set_range(GTK_RANGE(c->escala), 0.0, dur > 0 ? (double)dur : 1.0);
        c->dur_mostrada = dur;
        c->actualizando_escala = 0;
    }

    double pos = (double)app->posicion_us;
    if (pos < 0) pos = 0;
    if (pos > (double)dur) pos = (double)dur;
    c->actualizando_escala = 1;
    gtk_range_set_value(GTK_RANGE(c->escala), pos);
    c->actualizando_escala = 0;
}

void vista_previa_limpiar(ComponenteVistaPrevia *c) {
    if (!c) return;
    vista_previa_cancelar_seek(c);
    liberar_imagen(c);
    c->error_msg[0] = '\0';
    c->dur_mostrada = -1;
    if (c->area) gtk_widget_queue_draw(c->area);
    vista_previa_actualizar(c);
}

void vista_previa_destruir(ComponenteVistaPrevia *c) {
    if (!c) return;
    vista_previa_cancelar_seek(c);
    liberar_imagen(c);
}
