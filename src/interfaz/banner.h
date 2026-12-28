#ifndef WOK_BANNER_H
#define WOK_BANNER_H

#include "app.h"

struct ComponenteBanner {
    App *app;
    GtkWidget *raiz;
    GtkWidget *resumen;
};

ComponenteBanner *banner_crear(App *app);
GtkWidget *banner_widget(ComponenteBanner *c);
void banner_actualizar(ComponenteBanner *c);

#endif
