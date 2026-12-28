#include "exportacion.h"
#include "modelo/proyecto.h"
#include <stdio.h>
#include <string.h>

#include <gtk/gtk.h>

static void on_elegir_terminado(GObject *origen, GAsyncResult *resultado,
                                gpointer data) {
    ComponenteExportacion *c = data;
    GError *error = NULL;
    GFile *archivo = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(origen),
                                                 resultado, &error);
    if (error) g_error_free(error);
    if (!archivo) return;

    char *ruta = g_file_get_path(archivo);
    g_object_unref(archivo);
    if (!ruta) return;
    gtk_editable_set_text(GTK_EDITABLE(c->entrada_ruta), ruta);
    g_free(ruta);
}

static void on_elegir(GtkButton *boton, gpointer data) {
    (void)boton;
    ComponenteExportacion *c = data;
    GtkFileDialog *dialogo = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialogo, "Guardar vídeo exportado");
    gtk_file_dialog_set_initial_name(dialogo, "wok.mp4");
    gtk_file_dialog_save(dialogo, GTK_WINDOW(c->app->ventana), NULL,
                         on_elegir_terminado, c);
    g_object_unref(dialogo);
}

void exportacion_exportar(ComponenteExportacion *c) {
    if (!c || !c->app || c->app->exportando) return;
    const char *ruta = gtk_editable_get_text(GTK_EDITABLE(c->entrada_ruta));
    int ancho = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(c->spin_ancho));
    int alto = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(c->spin_alto));
    int fps = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(c->spin_fps));
    /* El lienzo de trabajo (proyecto) pasa a ser la resolución elegida,
       así la vista previa y el export coinciden. */
    if (proyecto_configurar(&c->app->proyecto, ancho, alto, fps) < 0) return;
    app_exportar(c->app, ruta, ancho, alto, fps);
    exportacion_actualizar(c);
}

static void on_exportar(GtkButton *boton, gpointer data) {
    (void)boton;
    exportacion_exportar(data);
}

static void on_dim_cambiada(GtkSpinButton *boton, gpointer data) {
    (void)boton;
    ComponenteExportacion *c = data;
    App *app = c->app;
    int ancho = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(c->spin_ancho));
    int alto = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(c->spin_alto));
    int fps = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(c->spin_fps));
    if (proyecto_configurar(&app->proyecto, ancho, alto, fps) < 0) return;
    /* La resolución/cambio de ritmo invalida la vista previa para que
       se abra con el nuevo lienzo (canvas) en el siguiente reproduce. */
    app_editar_hecho(app);
}

ComponenteExportacion *exportacion_crear(App *app) {
    ComponenteExportacion *c = g_new0(ComponenteExportacion, 1);
    c->app = app;

    c->raiz = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(c->raiz, "panel");
    gtk_widget_set_size_request(c->raiz, 160, -1);
    gtk_widget_set_margin_top(c->raiz, 8);
    gtk_widget_set_margin_bottom(c->raiz, 8);
    gtk_widget_set_margin_start(c->raiz, 8);
    gtk_widget_set_margin_end(c->raiz, 8);

    GtkWidget *fila_ruta = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    c->entrada_ruta = gtk_entry_new();
    gtk_widget_set_hexpand(c->entrada_ruta, TRUE);
    char *defecto = g_build_filename(g_get_home_dir(), "wok.mp4", NULL);
    gtk_editable_set_text(GTK_EDITABLE(c->entrada_ruta), defecto);
    g_free(defecto);
    gtk_box_append(GTK_BOX(fila_ruta), c->entrada_ruta);

    GtkWidget *btn_elegir = gtk_button_new_with_label("Elegir…");
    g_signal_connect(btn_elegir, "clicked", G_CALLBACK(on_elegir), c);
    gtk_box_append(GTK_BOX(fila_ruta), btn_elegir);
    gtk_box_append(GTK_BOX(c->raiz), fila_ruta);

    GtkWidget *rejilla = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(rejilla), 6);
    gtk_grid_set_column_spacing(GTK_GRID(rejilla), 8);

    GtkWidget *l_ancho = gtk_label_new("Ancho");
    gtk_label_set_xalign(GTK_LABEL(l_ancho), 0.0f);
    gtk_widget_add_css_class(l_ancho, "dim");
    c->spin_ancho = gtk_spin_button_new_with_range(16, 7680, 2);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(c->spin_ancho),
                              app->proyecto.ancho);
    gtk_widget_set_hexpand(c->spin_ancho, TRUE);
    gtk_grid_attach(GTK_GRID(rejilla), l_ancho, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(rejilla), c->spin_ancho, 1, 0, 1, 1);

    GtkWidget *l_alto = gtk_label_new("Alto");
    gtk_label_set_xalign(GTK_LABEL(l_alto), 0.0f);
    gtk_widget_add_css_class(l_alto, "dim");
    c->spin_alto = gtk_spin_button_new_with_range(16, 4320, 2);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(c->spin_alto),
                              app->proyecto.alto);
    gtk_widget_set_hexpand(c->spin_alto, TRUE);
    gtk_grid_attach(GTK_GRID(rejilla), l_alto, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(rejilla), c->spin_alto, 1, 1, 1, 1);

    GtkWidget *l_fps = gtk_label_new("FPS");
    gtk_label_set_xalign(GTK_LABEL(l_fps), 0.0f);
    gtk_widget_add_css_class(l_fps, "dim");
    c->spin_fps = gtk_spin_button_new_with_range(1, 120, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(c->spin_fps), app->proyecto.fps);
    gtk_widget_set_hexpand(c->spin_fps, TRUE);
    gtk_grid_attach(GTK_GRID(rejilla), l_fps, 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(rejilla), c->spin_fps, 1, 2, 1, 1);

    g_signal_connect(GTK_SPIN_BUTTON(c->spin_ancho), "value-changed",
                     G_CALLBACK(on_dim_cambiada), c);
    g_signal_connect(GTK_SPIN_BUTTON(c->spin_alto), "value-changed",
                     G_CALLBACK(on_dim_cambiada), c);
    g_signal_connect(GTK_SPIN_BUTTON(c->spin_fps), "value-changed",
                     G_CALLBACK(on_dim_cambiada), c);
    gtk_box_append(GTK_BOX(c->raiz), rejilla);

    c->btn_exportar = gtk_button_new_with_label("Exportar [E]");
    gtk_widget_add_css_class(c->btn_exportar, "sugerido");
    g_signal_connect(c->btn_exportar, "clicked", G_CALLBACK(on_exportar), c);
    gtk_box_append(GTK_BOX(c->raiz), c->btn_exportar);

    c->barra = gtk_progress_bar_new();
    gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(c->barra), FALSE);
    gtk_box_append(GTK_BOX(c->raiz), c->barra);

    return c;
}

GtkWidget *exportacion_widget(ComponenteExportacion *c) {
    return c ? c->raiz : NULL;
}

void exportacion_actualizar(ComponenteExportacion *c) {
    if (!c || !c->raiz) return;
    App *app = c->app;

    pthread_mutex_lock(&app->export_mutex);
    int exportando = app->exportando;
    int hecho = app->export_hecho;
    double progreso = app->export_progreso;
    char msg[256];
    memcpy(msg, app->export_msg, sizeof msg);
    pthread_mutex_unlock(&app->export_mutex);

    if (progreso < 0.0) progreso = 0.0;
    if (progreso > 1.0) progreso = 1.0;

    gtk_widget_set_sensitive(c->btn_exportar, !exportando);

    if (exportando) {
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(c->barra), progreso);
    } else if (hecho) {
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(c->barra), progreso);
    } else if (msg[0]) {
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(c->barra), 0.0);
    } else {
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(c->barra), 0.0);
    }
}
