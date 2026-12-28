#include "lienzo.h"

#include <stdlib.h>
#include <string.h>

#include "error.h"

struct Lienzo {
    int ancho;
    int alto;
    size_t tam;
    uint8_t *datos;
};

Lienzo *lienzo_crear(int ancho, int alto, char *error, size_t error_tam) {
    if (ancho <= 0 || alto <= 0 || (ancho % 2) || (alto % 2)) {
        error_texto(error, error_tam, "lienzo inválido: %dx%d", ancho, alto);
        return NULL;
    }

    Lienzo *l = calloc(1, sizeof *l);
    if (!l) {
        error_texto(error, error_tam, "sin memoria");
        return NULL;
    }
    l->ancho = ancho;
    l->alto = alto;
    l->tam = (size_t)ancho * (size_t)alto * 3 / 2;
    l->datos = malloc(l->tam);
    if (!l->datos) {
        free(l);
        error_texto(error, error_tam, "sin memoria");
        return NULL;
    }
    lienzo_rellenar(l, 0, 128, 128);
    return l;
}

void lienzo_rellenar(Lienzo *l, uint8_t y, uint8_t u, uint8_t v) {
    if (!l) return;
    size_t plano_y = (size_t)l->ancho * (size_t)l->alto;
    memset(l->datos, y, plano_y);
    uint8_t *uv = l->datos + plano_y;
    size_t pares = plano_y / 4;
    for (size_t i = 0; i < pares; i++) {
        uv[i * 2] = u;
        uv[i * 2 + 1] = v;
    }
}

void lienzo_pegar(Lienzo *l, const uint8_t *nv12, int src_ancho, int src_alto,
                  int x, int y) {
    if (!l || !nv12 || src_ancho <= 0 || src_alto <= 0) return;
    if (x < 0 || y < 0 || (x % 2) || (y % 2)) return;
    if (x >= l->ancho || y >= l->alto) return;

    int ancho = src_ancho < l->ancho - x ? src_ancho : l->ancho - x;
    int alto = src_alto < l->alto - y ? src_alto : l->alto - y;

    const uint8_t *src_y = nv12;
    const uint8_t *src_uv = nv12 + (size_t)src_ancho * (size_t)src_alto;
    uint8_t *dst_y = l->datos + (size_t)y * l->ancho + x;
    uint8_t *dst_uv = l->datos + (size_t)l->ancho * l->alto
                    + (size_t)(y / 2) * l->ancho + x;

    for (int fila = 0; fila < alto; fila++) {
        memcpy(dst_y + (size_t)fila * l->ancho,
               src_y + (size_t)fila * src_ancho, (size_t)ancho);
    }
    for (int fila = 0; fila < alto / 2; fila++) {
        memcpy(dst_uv + (size_t)fila * l->ancho,
               src_uv + (size_t)fila * src_ancho, (size_t)ancho);
    }
}

void lienzo_liberar(Lienzo *l) {
    if (!l) return;
    free(l->datos);
    free(l);
}

const uint8_t *lienzo_datos(const Lienzo *l) {
    return l ? l->datos : NULL;
}

int lienzo_ancho(const Lienzo *l) {
    return l ? l->ancho : 0;
}

int lienzo_alto(const Lienzo *l) {
    return l ? l->alto : 0;
}

size_t lienzo_tam(const Lienzo *l) {
    return l ? l->tam : 0;
}
