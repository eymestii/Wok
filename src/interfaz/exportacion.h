#ifndef WOK_EXPORTACION_H
#define WOK_EXPORTACION_H

#include "app.h"

struct ComponenteExportacion {
    App *app;
    GtkWidget *raiz;
    GtkWidget *entrada_ruta;
    GtkWidget *spin_ancho;
    GtkWidget *spin_alto;
    GtkWidget *spin_fps;
    GtkWidget *btn_exportar;
    GtkWidget *barra;
    GtkWidget *estado;
};

ComponenteExportacion *exportacion_crear(App *app);
/* Lanza la exportación con la ruta y parámetros actuales del panel. */
void exportacion_exportar(ComponenteExportacion *c);
GtkWidget *exportacion_widget(ComponenteExportacion *c);
void exportacion_actualizar(ComponenteExportacion *c);

#endif
