#include "linea.h"

int64_t motor_total_muestras(int64_t dur_us) {
    if (dur_us <= 0) return 0;
    return (dur_us * AUDIO_HZ + 500000) / 1000000;
}

int64_t motor_total_cuadros(int64_t dur_us, int fps) {
    if (dur_us <= 0 || fps <= 0) return 0;
    return (dur_us * fps + 999999) / 1000000;
}

int64_t motor_pts_cuadro(int64_t cuadro, int fps) {
    if (fps <= 0) return 0;
    return cuadro * 1000000 / fps;
}
