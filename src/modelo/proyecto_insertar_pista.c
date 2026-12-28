#include "proyecto.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void nombre_por_defecto(const Proyecto *p, TipoPista tipo,
                               char *buf, size_t tam) {
    const char *base = tipo == PISTA_VIDEO ? "Vídeo" : "Audio";
    for (size_t n = 1;; n++) {
        snprintf(buf, tam, "%s %zu", base, n);
        int usado = 0;
        for (size_t i = 0; i < p->n_pistas; i++) {
            if (strcmp(p->pistas[i].nombre, buf) == 0) {
                usado = 1;
                break;
            }
        }
        if (!usado) return;
    }
}

int proyecto_insertar_pista(Proyecto *p, size_t indice, TipoPista tipo,
                            const char *nombre) {
    if (!p) return -1;
    if (tipo != PISTA_VIDEO && tipo != PISTA_AUDIO) return -1;
    if (indice > p->n_pistas) return -1;

    if (p->n_pistas == p->cap_pistas) {
        size_t cap = p->cap_pistas ? p->cap_pistas * 2 : 4;
        Pista *nuevas = realloc(p->pistas, cap * sizeof *nuevas);
        if (!nuevas) return -1;
        p->pistas = nuevas;
        p->cap_pistas = cap;
    }

    char por_defecto[MODELO_NOMBRE_MAX];
    const char *usado = nombre;
    if (!nombre || !*nombre) {
        nombre_por_defecto(p, tipo, por_defecto, sizeof por_defecto);
        usado = por_defecto;
    }

    if (indice < p->n_pistas) {
        memmove(&p->pistas[indice + 1], &p->pistas[indice],
                (p->n_pistas - indice) * sizeof *p->pistas);
    }
    if (pista_iniciar(&p->pistas[indice], tipo, usado) < 0) {
        if (indice < p->n_pistas) {
            memmove(&p->pistas[indice], &p->pistas[indice + 1],
                    (p->n_pistas - indice) * sizeof *p->pistas);
        }
        return -1;
    }
    p->n_pistas++;
    return (int)indice;
}
