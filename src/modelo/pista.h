#ifndef WOK_PISTA_H
#define WOK_PISTA_H

#include "clip.h"

#define MODELO_NOMBRE_MAX 64

typedef enum {
    PISTA_VIDEO = 0,
    PISTA_AUDIO = 1,
} TipoPista;

typedef struct {
    TipoPista tipo;
    char nombre[MODELO_NOMBRE_MAX];
    Clip *clips;
    size_t n_clips;
    size_t cap_clips;
} Pista;

int pista_iniciar(Pista *pista, TipoPista tipo, const char *nombre);
void pista_liberar(Pista *pista);

int pista_agregar_clip(Pista *pista, const char *ruta,
                       int64_t desde_us, int64_t hasta_us,
                       int64_t inicio_us, int ancho, int alto, float volumen);
int pista_agregar_clip_al_final(Pista *pista, const char *ruta,
                                int64_t desde_us, int64_t hasta_us,
                                int ancho, int alto, float volumen);
void pista_ordenar_clips(Pista *pista);
int64_t pista_duracion_us(const Pista *pista);
int pista_quitar_clip(Pista *pista, int indice);
int pista_mover_clip(Pista *pista, int indice, int64_t inicio_us);
int pista_recortar_clip(Pista *pista, int indice,
                        int64_t desde_us, int64_t hasta_us);
/* Cierra el hueco [desde_us, hasta_us): los clips que empiezan en hasta_us
   o después se desplazan a la izquierda. Falla si el intervalo pisa un clip. */
int pista_cerrar_hueco(Pista *pista, int64_t desde_us, int64_t hasta_us);

#endif
