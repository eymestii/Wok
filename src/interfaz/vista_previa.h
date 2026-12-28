#ifndef WOK_VISTA_PREVIA_H
#define WOK_VISTA_PREVIA_H

#include "app.h"

struct ComponenteVistaPrevia {
    App *app;
    GtkWidget *raiz;
    GtkWidget *area;
    GtkWidget *escala;

    uint8_t *rgb;
    int ancho;
    int alto;
    int stride;
    void *surf; /* cairo_surface_t* */
    void *conv; /* Nv12Rgb* */
    int tiene_imagen;
    int actualizando_escala;
    int64_t dur_mostrada;
    char error_msg[256];

    guint seek_timeout;
    int64_t seek_pendiente_us;
};

ComponenteVistaPrevia *vista_previa_crear(App *app);
GtkWidget *vista_previa_widget(ComponenteVistaPrevia *c);
int vista_previa_abrir(ComponenteVistaPrevia *c, int64_t desde_us,
                       char *error, size_t error_tam);
void vista_previa_actualizar(ComponenteVistaPrevia *c);
void vista_previa_cancelar_seek(ComponenteVistaPrevia *c);
void vista_previa_limpiar(ComponenteVistaPrevia *c);
void vista_previa_destruir(ComponenteVistaPrevia *c);

#endif
