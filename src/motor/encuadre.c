#include "encuadre.h"

#include <string.h>

static int par_cercano(double v) {
    double mitad = v / 2.0;
    long k = (long)(mitad >= 0.0 ? mitad + 0.5 : mitad - 0.5);
    return (int)(k * 2);
}

static int par_minimo(double v) {
    int p = par_cercano(v);
    return p < 2 ? 2 : p;
}

static int limitar_origen(int origen, int tam_origen) {
    if (origen < 0) return 0;
    if (origen > tam_origen - 2) return tam_origen - 2;
    return origen;
}

static int limitar_recorte(int origen, int recorte, int tam_origen) {
    if (recorte < 2) recorte = 2;
    if (origen + recorte > tam_origen) recorte = tam_origen - origen;
    return recorte;
}

int encuadre_calcular(const Encuadre *encuadre, EncuadreRect *rect) {
    if (!rect) return -1;
    memset(rect, 0, sizeof *rect);
    if (!encuadre) return -1;

    /* Escala positiva y desplazamientos no NaN. */
    if (!(encuadre->escala > 0.0f)) return -1;
    if (encuadre->desplazamiento_x != encuadre->desplazamiento_x) return -1;
    if (encuadre->desplazamiento_y != encuadre->desplazamiento_y) return -1;

    int sw = encuadre->video_ancho & ~1;
    int sh = encuadre->video_alto & ~1;
    int cw = encuadre->lienzo_ancho & ~1;
    int ch = encuadre->lienzo_alto & ~1;
    if (sw < 2 || sh < 2 || cw < 2 || ch < 2) return -1;

    double escala_base_x = (double)cw / (double)sw;
    double escala_base_y = (double)ch / (double)sh;
    double escala_base = escala_base_x < escala_base_y
                       ? escala_base_x : escala_base_y;
    double escala = escala_base * (double)encuadre->escala;

    int fw = par_minimo((double)sw * escala);
    int fh = par_minimo((double)sh * escala);

    int x = par_cercano(((double)cw - (double)fw) / 2.0
                      + (double)encuadre->desplazamiento_x * (double)cw);
    int y = par_cercano(((double)ch - (double)fh) / 2.0
                      + (double)encuadre->desplazamiento_y * (double)ch);

    int dx0 = x > 0 ? x : 0;
    int dy0 = y > 0 ? y : 0;
    int dx1 = x + fw < cw ? x + fw : cw;
    int dy1 = y + fh < ch ? y + fh : ch;
    if (dx1 <= dx0 || dy1 <= dy0) return 0;

    int dw = dx1 - dx0;
    int dh = dy1 - dy0;

    int ox = par_cercano((double)(dx0 - x) * (double)sw / (double)fw);
    int oy = par_cercano((double)(dy0 - y) * (double)sh / (double)fh);
    int ow = par_cercano((double)dw * (double)sw / (double)fw);
    int oh = par_cercano((double)dh * (double)sh / (double)fh);

    ox = limitar_origen(ox, sw);
    oy = limitar_origen(oy, sh);
    ow = limitar_recorte(ox, ow, sw);
    oh = limitar_recorte(oy, oh, sh);

    rect->x = dx0;
    rect->y = dy0;
    rect->ancho = dw;
    rect->alto = dh;
    rect->origen_x = ox;
    rect->origen_y = oy;
    rect->origen_ancho = ow;
    rect->origen_alto = oh;
    return 0;
}
