#include "linea.h"

#include <stdlib.h>
#include <string.h>

#include "compositor.h"
#include "multimedia/error.h"

Linea *linea_crear(const Proyecto *p, int ancho, int alto,
                   char *error, size_t error_tam) {
    if (!p) {
        error_texto(error, error_tam, "proyecto nulo");
        return NULL;
    }

    Linea *l = calloc(1, sizeof *l);
    if (!l) { error_texto(error, error_tam, "sin memoria"); return NULL; }

    l->proyecto = p;
    l->ancho = ancho;
    l->alto = alto;
    l->lienzo = lienzo_crear(ancho, alto, error, error_tam);
    if (!l->lienzo) { free(l); return NULL; }
    l->compositor = compositor_crear();
    if (!l->compositor) {
        error_texto(error, error_tam, "sin memoria para el compositor");
        lienzo_liberar(l->lienzo);
        free(l);
        return NULL;
    }

    l->n_pistas = p->n_pistas;
    if (l->n_pistas == 0) return l;

    l->pistas = calloc(l->n_pistas, sizeof *l->pistas);
    if (!l->pistas) { error_texto(error, error_tam, "sin memoria"); goto fallo; }

    for (size_t i = 0; i < l->n_pistas; i++) {
        const Pista *pi = &p->pistas[i];
        PistaLinea *pl = &l->pistas[i];
        pl->tipo = pi->tipo;
        pl->n_clips = pi->n_clips;
        if (pi->n_clips == 0) continue;

        if (pi->tipo == PISTA_VIDEO) {
            pl->videos = calloc(pi->n_clips, sizeof *pl->videos);
            if (!pl->videos) { error_texto(error, error_tam, "sin memoria"); goto fallo; }
        } else {
            pl->audios = calloc(pi->n_clips, sizeof *pl->audios);
            if (!pl->audios) { error_texto(error, error_tam, "sin memoria"); goto fallo; }
        }
    }
    return l;

fallo:
    linea_liberar(l);
    return NULL;
}

void linea_liberar(Linea *l) {
    if (!l) return;

    for (size_t i = 0; i < l->n_pistas; i++) {
        PistaLinea *pl = &l->pistas[i];
        if (pl->videos) {
            for (size_t c = 0; c < pl->n_clips; c++)
                if (pl->videos[c].abierto) clip_video_cerrar(&pl->videos[c]);
            free(pl->videos);
        }
        if (pl->audios) {
            for (size_t c = 0; c < pl->n_clips; c++)
                if (pl->audios[c].abierto) clip_audio_cerrar(&pl->audios[c]);
            free(pl->audios);
        }
    }
    free(l->pistas);
    compositor_liberar(l->compositor);
    lienzo_liberar(l->lienzo);
    free(l);
}

void linea_reiniciar(Linea *l) {
    if (!l) return;
    for (size_t i = 0; i < l->n_pistas; i++) {
        PistaLinea *pl = &l->pistas[i];
        if (pl->videos) {
            for (size_t c = 0; c < pl->n_clips; c++) {
                if (pl->videos[c].abierto) clip_video_cerrar(&pl->videos[c]);
                memset(&pl->videos[c], 0, sizeof pl->videos[c]);
            }
        }
        if (pl->audios) {
            for (size_t c = 0; c < pl->n_clips; c++) {
                if (pl->audios[c].abierto) clip_audio_cerrar(&pl->audios[c]);
                memset(&pl->audios[c], 0, sizeof pl->audios[c]);
            }
        }
    }
}
