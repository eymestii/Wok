#include "interno.h"

#include <string.h>

int copiar_texto(char *dst, size_t tam, const char *src) {
    if (!dst || tam == 0 || !src || !*src) return -1;
    size_t n = strlen(src);
    if (n >= tam) return -1;
    memcpy(dst, src, n + 1);
    return 0;
}
