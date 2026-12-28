#include "proyecto.h"

#include <string.h>

void proyecto_iniciar(Proyecto *p) {
    if (!p) return;
    memset(p, 0, sizeof *p);
    p->ancho = 1920;
    p->alto = 1080;
    p->fps = 30;
}
