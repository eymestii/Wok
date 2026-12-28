#include "proyecto.h"

int proyecto_agregar_pista(Proyecto *p, TipoPista tipo, const char *nombre) {
    if (!p) return -1;
    return proyecto_insertar_pista(p, p->n_pistas, tipo, nombre);
}
