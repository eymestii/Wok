#ifndef WOK_PROYECTO_H
#define WOK_PROYECTO_H

#include "pista.h"

typedef struct {
    Pista *pistas;
    size_t n_pistas;
    size_t cap_pistas;
    int ancho;   /* lienzo de salida */
    int alto;
    int fps;     /* ritmo de salida */
} Proyecto;

void proyecto_iniciar(Proyecto *p);
void proyecto_liberar(Proyecto *p);
int proyecto_configurar(Proyecto *p, int ancho, int alto, int fps);
int proyecto_agregar_pista(Proyecto *p, TipoPista tipo, const char *nombre);
int proyecto_insertar_pista(Proyecto *p, size_t indice, TipoPista tipo,
                            const char *nombre);
/* Quita la pista en `indice` y libera sus clips. */
int proyecto_quitar_pista(Proyecto *p, int indice);
/* Reordena una pista en la lista sin tocar sus clips. */
int proyecto_mover_pista(Proyecto *p, int indice, int nuevo_indice);
int64_t proyecto_duracion_us(const Proyecto *p);

#endif
