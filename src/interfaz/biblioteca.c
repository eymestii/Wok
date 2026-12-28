#include "biblioteca.h"

#include <stdio.h>
#include <string.h>

#include <gtk/gtk.h>

#include "ui_tiempo.h"

static void biblioteca_poner_estado(ComponenteBiblioteca *c, const char *texto) {
    if (c->estado) gtk_label_set_text(GTK_LABEL(c->estado), texto);
}

static int biblioteca_indice_seleccionado(ComponenteBiblioteca *c) {
    if (c->seleccionado < 0 || (size_t)c->seleccionado >= c->n) return -1;
    return c->seleccionado;
}

static void biblioteca_anadir_seleccionado(ComponenteBiblioteca *c, int es_video) {
    int i = biblioteca_indice_seleccionado(c);
    if (i < 0) return;
    Media *m = &c->items[i];

    if (es_video && !m->sonda.tiene_video) return;
    if (!es_video && !m->sonda.tiene_audio) return;

    if (app_anadir_clip(c->app, m->ruta, es_video, m->sonda.duracion_us) < 0) {
        char msg[256];
        snprintf(msg, sizeof msg, "No se pudo añadir «%s» a la línea de tiempo",
                 m->nombre);
        biblioteca_poner_estado(c, msg);
    } else {
        char msg[256];
        snprintf(msg, sizeof msg, "Añadido a %s: %s",
                 es_video ? "vídeo" : "audio", m->nombre);
        biblioteca_poner_estado(c, msg);
    }
}

static GdkContentProvider *on_drag_prepare(GtkDragSource *source,
                                           double x, double y, gpointer data) {
    (void)x;
    (void)y;
    (void)data;
    const char *ruta = g_object_get_data(G_OBJECT(source), "wok-ruta");
    if (!ruta) return NULL;
    return gdk_content_provider_new_typed(G_TYPE_STRING, ruta);
}

static void on_fila_activada(GtkListBox *lista, GtkListBoxRow *fila, gpointer data) {
    (void)lista;
    ComponenteBiblioteca *c = data;
    if (!fila) return;
    int i = gtk_list_box_row_get_index(fila);
    if (i < 0 || (size_t)i >= c->n) return;
    Media *m = &c->items[i];
    biblioteca_anadir_seleccionado(c, m->sonda.tiene_video ? 1 : 0);
}

static void on_fila_seleccionada(GtkListBox *lista, GtkListBoxRow *fila,
                                 gpointer data) {
    (void)lista;
    ComponenteBiblioteca *c = data;
    c->seleccionado = fila ? gtk_list_box_row_get_index(fila) : -1;
    biblioteca_actualizar(c);
}

static void biblioteca_poner_fila(ComponenteBiblioteca *c, size_t i) {
    Media *m = &c->items[i];
    GtkWidget *fila = gtk_list_box_row_new();
    GtkWidget *caja = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_margin_top(caja, 6);
    gtk_widget_set_margin_bottom(caja, 6);
    gtk_widget_set_margin_start(caja, 8);
    gtk_widget_set_margin_end(caja, 8);

    GtkWidget *nombre = gtk_label_new(m->nombre);
    gtk_label_set_xalign(GTK_LABEL(nombre), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(nombre), PANGO_ELLIPSIZE_MIDDLE);
    gtk_box_append(GTK_BOX(caja), nombre);

    char dur[32];
    ui_formatear_tiempo(m->sonda.duracion_us, dur, sizeof dur);
    char detalle[160];
    if (m->sonda.tiene_video && m->sonda.tiene_audio) {
        snprintf(detalle, sizeof detalle, "Vídeo %dx%d + audio · %s",
                 m->sonda.ancho, m->sonda.alto, dur);
    } else if (m->sonda.tiene_video) {
        snprintf(detalle, sizeof detalle, "Vídeo %dx%d · %s",
                 m->sonda.ancho, m->sonda.alto, dur);
    } else {
        snprintf(detalle, sizeof detalle, "Audio · %s", dur);
    }
    GtkWidget *info = gtk_label_new(detalle);
    gtk_label_set_xalign(GTK_LABEL(info), 0.0f);
    gtk_widget_add_css_class(info, "dim");
    gtk_box_append(GTK_BOX(caja), info);

    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(fila), caja);
    gtk_list_box_append(GTK_LIST_BOX(c->lista), fila);

    GtkDragSource *origen = gtk_drag_source_new();
    gtk_drag_source_set_actions(origen, GDK_ACTION_COPY);
    g_object_set_data_full(G_OBJECT(origen), "wok-ruta", g_strdup(m->ruta), g_free);
    g_signal_connect(origen, "prepare", G_CALLBACK(on_drag_prepare), NULL);
    gtk_drag_source_set_icon(origen, GDK_PAINTABLE(fila), 0, 0);
    gtk_widget_add_controller(fila, GTK_EVENT_CONTROLLER(origen));
}

const Media *biblioteca_buscar_ruta(const ComponenteBiblioteca *c,
                                    const char *ruta) {
    if (!c || !ruta) return NULL;
    for (size_t i = 0; i < c->n; i++) {
        if (strcmp(c->items[i].ruta, ruta) == 0) return &c->items[i];
    }
    return NULL;
}

void biblioteca_agregar_ruta(ComponenteBiblioteca *c, const char *ruta) {
    if (!c || !ruta || !*ruta) return;

    for (size_t i = 0; i < c->n; i++) {
        if (strcmp(c->items[i].ruta, ruta) == 0) {
            GtkListBoxRow *fila = gtk_list_box_get_row_at_index(
                GTK_LIST_BOX(c->lista), (int)i);
            if (fila) gtk_list_box_select_row(GTK_LIST_BOX(c->lista), fila);
            biblioteca_poner_estado(c, "Ese medio ya está en la biblioteca");
            return;
        }
    }

    char err[256] = {0};
    Sonda sonda;
    if (sonda_archivo(ruta, &sonda, err, sizeof err) < 0) {
        char msg[320];
        snprintf(msg, sizeof msg, "No se pudo importar: %s", err);
        biblioteca_poner_estado(c, msg);
        return;
    }
    if (!sonda.tiene_video && !sonda.tiene_audio) {
        biblioteca_poner_estado(c, "El archivo no tiene vídeo ni audio");
        return;
    }
    if (sonda.duracion_us <= 0) {
        biblioteca_poner_estado(c, "No se pudo leer la duración del archivo");
        return;
    }

    if (c->n == c->cap) {
        size_t nueva_cap = c->cap ? c->cap * 2 : 8;
        Media *nuevos = g_renew(Media, c->items, nueva_cap);
        if (!nuevos) {
            biblioteca_poner_estado(c, "Sin memoria");
            return;
        }
        c->items = nuevos;
        c->cap = nueva_cap;
    }

    Media *m = &c->items[c->n];
    memset(m, 0, sizeof *m);
    snprintf(m->ruta, sizeof m->ruta, "%s", ruta);
    const char *base = strrchr(ruta, '/');
    snprintf(m->nombre, sizeof m->nombre, "%s", base ? base + 1 : ruta);
    m->sonda = sonda;

    size_t indice = c->n;
    c->n++;
    biblioteca_poner_fila(c, indice);

    GtkListBoxRow *fila = gtk_list_box_get_row_at_index(
        GTK_LIST_BOX(c->lista), (int)indice);
    if (fila) gtk_list_box_select_row(GTK_LIST_BOX(c->lista), fila);

    char msg[256];
    snprintf(msg, sizeof msg, "Importado: %s", m->nombre);
    biblioteca_poner_estado(c, msg);
    biblioteca_actualizar(c);
}

static void on_importar_terminado(GObject *origen, GAsyncResult *resultado,
                                  gpointer data) {
    ComponenteBiblioteca *c = data;
    GError *error = NULL;
    GFile *archivo = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(origen),
                                                 resultado, &error);
    if (!archivo) {
        if (error && !g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED) &&
            !g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
            char msg[320];
            snprintf(msg, sizeof msg, "No se pudo abrir el diálogo: %s",
                     error->message);
            biblioteca_poner_estado(c, msg);
        }
        if (error) g_error_free(error);
        return;
    }

    char *ruta = g_file_get_path(archivo);
    g_object_unref(archivo);
    if (!ruta) {
        biblioteca_poner_estado(c, "Solo se admiten archivos locales");
        return;
    }
    biblioteca_agregar_ruta(c, ruta);
    g_free(ruta);
}

void biblioteca_importar(ComponenteBiblioteca *c) {
    if (!c) return;
    GtkFileDialog *dialogo = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialogo, "Importar medio");
    gtk_file_dialog_open(dialogo, GTK_WINDOW(c->app->ventana), NULL,
                         on_importar_terminado, c);
    g_object_unref(dialogo);
}

ComponenteBiblioteca *biblioteca_crear(App *app) {
    ComponenteBiblioteca *c = g_new0(ComponenteBiblioteca, 1);
    c->app = app;
    c->seleccionado = -1;

    c->raiz = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(c->raiz, "panel");
    gtk_widget_set_size_request(c->raiz, 120, -1);
    gtk_widget_set_margin_top(c->raiz, 8);
    gtk_widget_set_margin_bottom(c->raiz, 8);
    gtk_widget_set_margin_start(c->raiz, 8);
    gtk_widget_set_margin_end(c->raiz, 8);

    GtkWidget *btn_importar = gtk_button_new_with_label("Importar [A]");
    g_signal_connect_swapped(btn_importar, "clicked",
                             G_CALLBACK(biblioteca_importar), c);
    gtk_box_append(GTK_BOX(c->raiz), btn_importar);
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    c->lista = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(c->lista), GTK_SELECTION_SINGLE);
    g_signal_connect(c->lista, "row-selected", G_CALLBACK(on_fila_seleccionada), c);
    g_signal_connect(c->lista, "row-activated", G_CALLBACK(on_fila_activada), c);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), c->lista);
    gtk_box_append(GTK_BOX(c->raiz), scroll);

    c->estado = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(c->estado), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(c->estado), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(c->estado), 34);
    gtk_widget_add_css_class(c->estado, "dim");
    gtk_box_append(GTK_BOX(c->raiz), c->estado);

    biblioteca_actualizar(c);
    return c;
}

GtkWidget *biblioteca_widget(ComponenteBiblioteca *c) {
    return c ? c->raiz : NULL;
}

void biblioteca_actualizar(ComponenteBiblioteca *c) {
    if (!c) return;
}

void biblioteca_liberar(ComponenteBiblioteca *c) {
    if (!c) return;
    g_free(c->items);
    c->items = NULL;
    c->n = 0;
    c->cap = 0;
    c->seleccionado = -1;
}
