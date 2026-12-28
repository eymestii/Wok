#ifndef WOK_LINEA_TIEMPO_H
#define WOK_LINEA_TIEMPO_H

#include "app.h"

struct ComponenteLineaTiempo {
    App *app;
    GtkWidget *raiz;
    GtkWidget *area;
    int arrastrando;
    int drag_pista;
    int drag_clip;
    int64_t drag_inicio_orig;
    double drag_x;
    double drag_px_us;
    int64_t drag_dur;
    int drag_movido;
    GtkWidget *btn_cortar;
    GtkWidget *entrada_zoom;
    GtkWidget *btn_mover_izq;
    GtkWidget *btn_mover_arr;
    GtkWidget *btn_mover_abajo;
    GtkWidget *btn_mover_der;
    GtkWidget *btn_centrar;
    GtkWidget *chk_animar;
    GtkWidget *btn_quitar_keyframe;
    GtkWidget *btn_subir_pista;
    GtkWidget *btn_bajar_pista;
    int actualizando_animacion;
};

ComponenteLineaTiempo *linea_tiempo_crear(App *app);
GtkWidget *linea_tiempo_widget(ComponenteLineaTiempo *c);
void linea_tiempo_actualizar(ComponenteLineaTiempo *c);

#endif
