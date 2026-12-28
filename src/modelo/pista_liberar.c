#include "pista.h"

#include <stdlib.h>
#include <string.h>

void pista_liberar(Pista *pista) {
    if (!pista) return;
    free(pista->clips);
    memset(pista, 0, sizeof *pista);
}
