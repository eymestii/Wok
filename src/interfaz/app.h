#ifndef WOK_APP_H
#define WOK_APP_H

#include <pthread.h>
#include <stdint.h>

#include <gtk/gtk.h>

#include "modelo/modelo.h"
#include "motor/preview.h"

typedef struct App App;
typedef struct ComponenteBanner ComponenteBanner;
typedef struct ComponenteBiblioteca ComponenteBiblioteca;
typedef struct ComponenteVistaPrevia ComponenteVistaPrevia;
typedef struct ComponenteExportacion ComponenteExportacion;
typedef struct ComponenteLineaTiempo ComponenteLineaTiempo;
typedef struct Edicion Edicion;

struct App {
    Proyecto proyecto;
    Edicion *edicion;
    Preview *preview;
    int preview_sucio;
    int reproduciendo;
    int64_t posicion_us;
    int pista_sel;
    int clip_sel;
    int hueco_pista;       /* -1 = no hay hueco seleccionado */
    int64_t hueco_desde_us;
    int64_t hueco_hasta_us;
    int exportando;
    int export_hecho;
    int export_fallo;
    double export_progreso;
    char export_msg[256];
    pthread_mutex_t export_mutex;
    pthread_t export_hilo;
    int export_hilo_vivo;

    ComponenteBanner *banner;
    ComponenteBiblioteca *biblioteca;
    ComponenteVistaPrevia *vista;
    ComponenteExportacion *exportacion;
    ComponenteLineaTiempo *linea;

    void *ventana;
    guint timer_id;
    int liberado;

    char **iniciales;
    int n_iniciales;
};

void app_iniciar(App *app);
void app_liberar(App *app);
void app_liberar_ui(App *app);
void app_notificar(App *app);
void app_editar_hecho(App *app);
/* Rehace la vista previa en la posición actual sin cambiar selección ni
   edición; conserva la reproducción si estaba activa. */
void app_rehacer_vista(App *app);
void app_tick(App *app);
int app_ventana_construir(App *app, GtkApplication *gapp);

int app_anadir_clip(App *app, const char *ruta, int es_video, int64_t dur_us);
/* Añade un clip al final de una pista concreta. 0 = hecho. */
int app_anadir_clip_en_pista(App *app, int pista, const char *ruta,
                             int64_t dur_us);
void app_quitar_clip_seleccionado(App *app);
/* Crea una pista nueva (el vídeo arriba del todo). Devuelve su índice o -1. */
int app_agregar_pista(App *app, TipoPista tipo);
/* Pista seleccionada (por un clip, un hueco o el nombre); -1 si ninguna. */
int app_pista_activa(const App *app);
/* Reordena la pista activa entre las de vídeo: delta -1 sube, +1 baja. */
int app_mover_pista(App *app, int delta);
void app_seleccionar(App *app, int pista, int clip);
/* Selecciona el hueco [desde_us, hasta_us) de una pista. */
void app_seleccionar_hueco(App *app, int pista, int64_t desde_us,
                           int64_t hasta_us);
/* Cierra el hueco seleccionado desplazando los clips de su pista. */
void app_quitar_hueco_seleccionado(App *app);
void app_buscar(App *app, int64_t us);
int app_reproducir(App *app);
void app_pausar(App *app);
void app_alternar_reproduccion(App *app);
void app_nuevo(App *app);
int app_exportar(App *app, const char *ruta, int ancho, int alto, int fps);

#endif
