#ifndef WOK_ERROR_H
#define WOK_ERROR_H

#include <stddef.h>

void error_texto(char *error, size_t tam, const char *formato, ...);
void error_ffmpeg(char *error, size_t tam, const char *que, int codigo);

#endif
