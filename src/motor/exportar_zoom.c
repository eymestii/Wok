#include "exportar_zoom.h"

#include <stdlib.h>

#include "linea.h"
#include "zoom.h"
#include "multimedia/error.h"
#include "multimedia/salida.h"

int motor_exportar_edicion(const Proyecto *p, const Edicion *ed,
                           const char *ruta_salida,
                           MotorProgreso progreso, void *ctx,
                           char *error, size_t error_tam) {
    if (!p || !ruta_salida || !*ruta_salida) {
        error_texto(error, error_tam, "proyecto o ruta inválidos");
        return -1;
    }
    if (p->ancho <= 0 || p->alto <= 0 || p->fps <= 0) {
        error_texto(error, error_tam, "configuración de salida inválida");
        return -1;
    }

    int64_t dur_us = proyecto_duracion_us(p);
    if (dur_us <= 0) {
        error_texto(error, error_tam, "el proyecto está vacío");
        return -1;
    }

    Linea *l = linea_crear(p, p->ancho, p->alto, error, error_tam);
    if (!l) return -1;

    ZoomRender *zr = zoom_render_crear(ed);
    if (!zr) {
        error_texto(error, error_tam, "sin memoria para el zoom");
        linea_liberar(l);
        return -1;
    }

    Salida *s = salida_abrir(ruta_salida, p->ancho, p->alto, p->fps,
                             AUDIO_HZ, AUDIO_CANALES, error, error_tam);
    if (!s) {
        zoom_render_liberar(zr);
        linea_liberar(l);
        return -1;
    }

    int64_t total_cuadros = motor_total_cuadros(dur_us, p->fps);
    int64_t total_muestras = motor_total_muestras(dur_us);
    int64_t cuadro = 0;
    int64_t muestra = 0;
    float *mezcla = malloc((size_t)MOTOR_BLOQUE_AUDIO * AUDIO_CANALES * sizeof *mezcla);
    if (!mezcla) {
        error_texto(error, error_tam, "sin memoria");
        goto fallo;
    }

    while (cuadro < total_cuadros || muestra < total_muestras) {
        int64_t pts_v = cuadro < total_cuadros
            ? motor_pts_cuadro(cuadro, p->fps) : INT64_MAX;
        int64_t pts_a = muestra < total_muestras
            ? muestra * 1000000 / AUDIO_HZ : INT64_MAX;

        if (pts_v <= pts_a) {
            const uint8_t *nv12 = NULL;
            if (zoom_linea_video(zr, l, pts_v, &nv12, error, error_tam) < 0)
                goto fallo;
            if (salida_video(s, pts_v, nv12, error, error_tam) < 0)
                goto fallo;
            cuadro++;
            if (progreso && total_cuadros > 0 &&
                (cuadro == total_cuadros || cuadro % p->fps == 0))
                progreso(ctx, (double)cuadro / (double)total_cuadros);
        } else {
            int64_t restantes = total_muestras - muestra;
            int n = restantes < MOTOR_BLOQUE_AUDIO
                ? (int)restantes : MOTOR_BLOQUE_AUDIO;
            if (linea_audio(l, muestra, n, mezcla, error, error_tam) < 0)
                goto fallo;
            if (salida_audio(s, pts_a, mezcla, (size_t)n, error, error_tam) < 0)
                goto fallo;
            muestra += n;
        }
    }

    free(mezcla);
    zoom_render_liberar(zr);
    linea_liberar(l);
    return salida_cerrar(s, error, error_tam);

fallo:
    free(mezcla);
    zoom_render_liberar(zr);
    linea_liberar(l);
    salida_cerrar(s, NULL, 0);
    return -1;
}
