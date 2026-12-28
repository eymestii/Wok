#include "pista.h"
#include "interno.h"

#include <stdio.h>
#include <string.h>

int pista_iniciar(Pista *pista, TipoPista tipo, const char *nombre) {
    if (!pista) return -1;
    if (tipo != PISTA_VIDEO && tipo != PISTA_AUDIO) return -1;

    memset(pista, 0, sizeof *pista);
    pista->tipo = tipo;

    if (nombre && *nombre) {
        if (copiar_texto(pista->nombre, sizeof pista->nombre, nombre) < 0)
            return -1;
    } else {
        snprintf(pista->nombre, sizeof pista->nombre, "%s",
                 tipo == PISTA_VIDEO ? "Vídeo" : "Audio");
    }
    return 0;
}
