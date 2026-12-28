#ifndef WOK_MODELO_INTERNO_H
#define WOK_MODELO_INTERNO_H

#include <stddef.h>

/* Copia `src` en `dst`; falla si está vacío o no cabe. */
int copiar_texto(char *dst, size_t tam, const char *src);

#endif
