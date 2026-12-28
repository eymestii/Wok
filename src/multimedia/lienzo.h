#ifndef WOK_LIENZO_H
#define WOK_LIENZO_H

#include <stddef.h>
#include <stdint.h>

typedef struct Lienzo Lienzo;

Lienzo *lienzo_crear(int ancho, int alto, char *error, size_t error_tam);
void lienzo_rellenar(Lienzo *l, uint8_t y, uint8_t u, uint8_t v);
/* Pega un NV12 de src_ancho x src_alto en (x, y); x e y deben ser pares. */
void lienzo_pegar(Lienzo *l, const uint8_t *nv12, int src_ancho, int src_alto,
                  int x, int y);
void lienzo_liberar(Lienzo *l);

const uint8_t *lienzo_datos(const Lienzo *l);
int lienzo_ancho(const Lienzo *l);
int lienzo_alto(const Lienzo *l);
size_t lienzo_tam(const Lienzo *l);

#endif
