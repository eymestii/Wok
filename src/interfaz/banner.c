#include "banner.h"

#include <stdio.h>

#include <gtk/gtk.h>

#include "biblioteca.h"
#include "exportacion.h"
#include "ui_tiempo.h"

ComponenteBanner *banner_crear(App *app) {
    ComponenteBanner *c = g_new0(ComponenteBanner, 1);
    c->app = app;

    c->raiz = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(c->raiz, "banner");

    GtkWidget *titulo = gtk_label_new("Wok");
    gtk_widget_add_css_class(titulo, "titulo");
    gtk_box_append(GTK_BOX(c->raiz), titulo);

    c->resumen = gtk_label_new("");
    gtk_widget_set_hexpand(c->resumen, TRUE);
    gtk_widget_set_halign(c->resumen, GTK_ALIGN_END);
    gtk_widget_add_css_class(c->resumen, "dim");
    gtk_box_append(GTK_BOX(c->raiz), c->resumen);

    banner_actualizar(c);
    return c;
}

GtkWidget *banner_widget(ComponenteBanner *c) {
    return c ? c->raiz : NULL;
}

void banner_actualizar(ComponenteBanner *c) {
    if (!c || !c->resumen) return;
    App *app = c->app;
    int64_t dur = proyecto_duracion_us(&app->proyecto);
    char tiempo[32];
    ui_formatear_tiempo(dur, tiempo, sizeof tiempo);
    char texto[160];
    if (dur > 0) {
        snprintf(texto, sizeof texto, "%dx%d · %d fps · %s",
                 app->proyecto.ancho, app->proyecto.alto,
                 app->proyecto.fps, tiempo);
    } else {
        snprintf(texto, sizeof texto, "%dx%d · %d fps · vacío",
                 app->proyecto.ancho, app->proyecto.alto,
                 app->proyecto.fps);
    }
    gtk_label_set_text(GTK_LABEL(c->resumen), texto);
}
