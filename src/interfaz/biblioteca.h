#ifndef WOK_BIBLIOTECA_H
#define WOK_BIBLIOTECA_H

#include "app.h"
#include "multimedia/sonda.h"

typedef struct {
    char ruta[1024];
    char nombre[160];
    Sonda sonda;
} Media;

struct ComponenteBiblioteca {
    App *app;
    GtkWidget *raiz;
    GtkWidget *lista;
    GtkWidget *estado;
    Media *items;
    size_t n;
    size_t cap;
    int seleccionado;
};

ComponenteBiblioteca *biblioteca_crear(App *app);
GtkWidget *biblioteca_widget(ComponenteBiblioteca *c);
void biblioteca_actualizar(ComponenteBiblioteca *c);
void biblioteca_importar(ComponenteBiblioteca *c);
void biblioteca_agregar_ruta(ComponenteBiblioteca *c, const char *ruta);
const Media *biblioteca_buscar_ruta(const ComponenteBiblioteca *c,
                                    const char *ruta);
void biblioteca_liberar(ComponenteBiblioteca *c);

#endif
