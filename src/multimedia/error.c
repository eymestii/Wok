#include "error.h"

#include <stdarg.h>
#include <stdio.h>

#include <libavutil/error.h>

void error_texto(char *error, size_t tam, const char *formato, ...) {
    if (!error || tam == 0) return;

    va_list ap;
    va_start(ap, formato);
    vsnprintf(error, tam, formato, ap);
    va_end(ap);
}

void error_ffmpeg(char *error, size_t tam, const char *que, int codigo) {
    char texto[AV_ERROR_MAX_STRING_SIZE] = {0};
    av_strerror(codigo, texto, sizeof texto);
    error_texto(error, tam, "%s: %s", que, texto);
}
