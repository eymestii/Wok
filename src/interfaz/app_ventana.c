#include "interfaz.h"

#include <stdlib.h>

#include <gtk/gtk.h>

#include "app.h"
#include "banner.h"
#include "biblioteca.h"
#include "exportacion.h"
#include "linea_tiempo.h"
#include "ui_estilo.h"
#include "vista_previa.h"

static gboolean tick_cb(gpointer data) {
    app_tick(data);
    return G_SOURCE_CONTINUE;
}

static void on_paned_h2_map(GtkWidget *widget, gpointer data) {
    (void)data;
    int ancho = gtk_widget_get_width(widget);
    if (ancho <= 0) return;
    int pos = ancho - 344;
    if (pos < 160) pos = 160;
    gtk_paned_set_position(GTK_PANED(widget), pos);
}

static void on_paned_v_map(GtkWidget *widget, gpointer data) {
    (void)data;
    int alto = gtk_widget_get_height(widget);
    if (alto <= 0) return;
    int pos = alto - 280;
    if (pos < 100) pos = 100;
    gtk_paned_set_position(GTK_PANED(widget), pos);
}

static gboolean on_ventana_key(GtkEventControllerKey *control, guint keyval,
                               guint keycode, GdkModifierType estado,
                               gpointer data) {
    (void)control;
    (void)keycode;
    (void)estado;
    App *app = data;
    GtkWidget *foco = app->ventana
        ? gtk_root_get_focus(GTK_ROOT(app->ventana)) : NULL;
    if (foco && GTK_IS_EDITABLE(foco)) return FALSE;

    if (keyval == GDK_KEY_space) {
        app_alternar_reproduccion(app);
        return TRUE;
    }
    if (keyval == GDK_KEY_Shift_L || keyval == GDK_KEY_Shift_R) {
        app_buscar(app, 0);
        return TRUE;
    }
    if (keyval == GDK_KEY_a || keyval == GDK_KEY_A) {
        if (app->biblioteca && !app->exportando)
            biblioteca_importar(app->biblioteca);
        return TRUE;
    }
    if (keyval == GDK_KEY_e || keyval == GDK_KEY_E) {
        if (app->exportacion && !app->exportando)
            exportacion_exportar(app->exportacion);
        return TRUE;
    }
    return FALSE;
}

static gboolean close_cb(GtkWindow *win, gpointer data) {
    (void)win;
    App *app = data;
    if (app->timer_id) {
        g_source_remove(app->timer_id);
        app->timer_id = 0;
    }
    app_liberar(app);
    return FALSE;
}

int app_ventana_construir(App *app, GtkApplication *gapp) {
    ui_aplicar_estilo();

    GtkWidget *win = gtk_application_window_new(gapp);
    gtk_window_set_title(GTK_WINDOW(win), "Wok");
    gtk_window_set_default_size(GTK_WINDOW(win), 1280, 800);
    app->ventana = win;

    GtkEventController *teclas = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(teclas, GTK_PHASE_CAPTURE);
    g_signal_connect(teclas, "key-pressed", G_CALLBACK(on_ventana_key), app);
    gtk_widget_add_controller(win, teclas);

    GtkWidget *raiz = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_window_set_child(GTK_WINDOW(win), raiz);

    app->banner = banner_crear(app);
    gtk_box_append(GTK_BOX(raiz), banner_widget(app->banner));

    GtkWidget *paned_v = gtk_paned_new(GTK_ORIENTATION_VERTICAL);
    gtk_widget_set_hexpand(paned_v, TRUE);
    gtk_widget_set_vexpand(paned_v, TRUE);
    gtk_paned_set_wide_handle(GTK_PANED(paned_v), TRUE);
    gtk_paned_set_resize_start_child(GTK_PANED(paned_v), TRUE);
    gtk_paned_set_resize_end_child(GTK_PANED(paned_v), TRUE);
    gtk_paned_set_shrink_start_child(GTK_PANED(paned_v), TRUE);
    gtk_paned_set_shrink_end_child(GTK_PANED(paned_v), TRUE);
    gtk_box_append(GTK_BOX(raiz), paned_v);

    GtkWidget *paned_h1 = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_set_wide_handle(GTK_PANED(paned_h1), TRUE);
    gtk_paned_set_resize_start_child(GTK_PANED(paned_h1), TRUE);
    gtk_paned_set_resize_end_child(GTK_PANED(paned_h1), TRUE);
    gtk_paned_set_shrink_start_child(GTK_PANED(paned_h1), TRUE);
    gtk_paned_set_shrink_end_child(GTK_PANED(paned_h1), TRUE);

    GtkWidget *paned_h2 = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_set_wide_handle(GTK_PANED(paned_h2), TRUE);
    gtk_paned_set_resize_start_child(GTK_PANED(paned_h2), TRUE);
    gtk_paned_set_resize_end_child(GTK_PANED(paned_h2), TRUE);
    gtk_paned_set_shrink_start_child(GTK_PANED(paned_h2), TRUE);
    gtk_paned_set_shrink_end_child(GTK_PANED(paned_h2), FALSE);
    gtk_paned_set_end_child(GTK_PANED(paned_h1), paned_h2);
    gtk_paned_set_start_child(GTK_PANED(paned_v), paned_h1);

    app->biblioteca = biblioteca_crear(app);
    gtk_paned_set_start_child(GTK_PANED(paned_h1),
                              biblioteca_widget(app->biblioteca));

    app->vista = vista_previa_crear(app);
    GtkWidget *vw = vista_previa_widget(app->vista);
    gtk_widget_set_hexpand(vw, TRUE);
    gtk_widget_set_vexpand(vw, TRUE);
    gtk_paned_set_start_child(GTK_PANED(paned_h2), vw);

    app->exportacion = exportacion_crear(app);
    gtk_paned_set_end_child(GTK_PANED(paned_h2),
                            exportacion_widget(app->exportacion));

    app->linea = linea_tiempo_crear(app);
    gtk_paned_set_end_child(GTK_PANED(paned_v),
                            linea_tiempo_widget(app->linea));

    gtk_paned_set_position(GTK_PANED(paned_h1), 296);
    g_signal_connect(paned_h2, "map", G_CALLBACK(on_paned_h2_map), NULL);
    g_signal_connect(paned_v, "map", G_CALLBACK(on_paned_v_map), NULL);

    g_signal_connect(win, "close-request", G_CALLBACK(close_cb), app);
    app->timer_id = g_timeout_add(15, tick_cb, app);

    for (int i = 0; i < app->n_iniciales; i++)
        biblioteca_agregar_ruta(app->biblioteca, app->iniciales[i]);

    app_notificar(app);
    gtk_window_present(GTK_WINDOW(win));
    return 0;
}

static void on_activate(GtkApplication *gapp, gpointer data) {
    App *app = data;
    if (app->ventana) {
        gtk_window_present(GTK_WINDOW(app->ventana));
        return;
    }
    app_ventana_construir(app, gapp);
}

int interfaz_ejecutar(int argc, char **argv) {
    App *app = calloc(1, sizeof *app);
    if (!app) return 1;
    app_iniciar(app);

    if (argc > 1) {
        app->iniciales = g_new0(char *, (gsize)argc);
        for (int i = 1; i < argc; i++) {
            if (argv[i][0] != '-') app->iniciales[app->n_iniciales++] = argv[i];
        }
    }

    GtkApplication *gapp = gtk_application_new("org.wok.editor",
                                               G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(gapp, "activate", G_CALLBACK(on_activate), app);

    char **av = g_new0(char *, (gsize)argc + 1);
    for (int i = 0; i < argc; i++) av[i] = argv[i];
    int r = g_application_run(G_APPLICATION(gapp), 1, av);
    g_free(av);
    g_object_unref(gapp);

    app_liberar(app);
    app_liberar_ui(app);
    free(app);
    return r;
}
