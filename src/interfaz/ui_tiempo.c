#include "ui_tiempo.h"

#include <stdio.h>

void ui_formatear_tiempo(int64_t us, char *salida, size_t tam) {
    if (!salida || tam == 0) return;
    if (us < 0) us = 0;
    int64_t total_s = us / 1000000;
    int64_t h = total_s / 3600;
    int m = (int)((total_s / 60) % 60);
    int s = (int)(total_s % 60);
    if (h > 0)
        snprintf(salida, tam, "%lld:%02d:%02d", (long long)h, m, s);
    else
        snprintf(salida, tam, "%d:%02d", m, s);
}

void ui_formatear_tick(int64_t us, int64_t paso_us, char *salida, size_t tam) {
    if (!salida || tam == 0) return;
    if (us < 0) us = 0;
    if (paso_us >= 1000000) {
        ui_formatear_tiempo(us, salida, tam);
        return;
    }
    int64_t total_s = us / 1000000;
    int m = (int)(total_s / 60);
    int s = (int)(total_s % 60);
    int dec = (int)((us % 1000000) / 100000);
    if (paso_us < 100000)
        snprintf(salida, tam, "%d:%02d.%02d", m, s,
                 (int)((us % 1000000) / 10000));
    else
        snprintf(salida, tam, "%d:%02d.%d", m, s, dec);
}
