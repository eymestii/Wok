#include "proyecto.h"

#include <string.h>

int proyecto_mover_pista(Proyecto *p, int indice, int nuevo_indice) {
    if (!p || indice < 0 || nuevo_indice < 0) return -1;
    if ((size_t)indice >= p->n_pistas ||
        (size_t)nuevo_indice >= p->n_pistas)
        return -1;
    if (indice == nuevo_indice) return 0;

    Pista movida = p->pistas[indice];
    if (indice < nuevo_indice) {
        memmove(&p->pistas[indice], &p->pistas[indice + 1],
                (size_t)(nuevo_indice - indice) * sizeof *p->pistas);
    } else {
        memmove(&p->pistas[nuevo_indice + 1], &p->pistas[nuevo_indice],
                (size_t)(indice - nuevo_indice) * sizeof *p->pistas);
    }
    p->pistas[nuevo_indice] = movida;
    return 0;
}
