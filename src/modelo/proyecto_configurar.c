#include "proyecto.h"

int proyecto_configurar(Proyecto *p, int ancho, int alto, int fps) {
    if (!p) return -1;
    if (ancho <= 0 || alto <= 0 || (ancho % 2) || (alto % 2)) return -1;
    if (fps <= 0) return -1;
    p->ancho = ancho;
    p->alto = alto;
    p->fps = fps;
    return 0;
}
