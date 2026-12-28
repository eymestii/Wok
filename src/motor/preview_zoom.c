#include "preview_zoom.h"

#include <stdio.h>

#include "preview_interno.h"
#include "zoom.h"

/* `preview_abrir()` no recibe Edicion; se la pasamos por este canal antes de
   que arranque el hilo, así el ZoomRender ya está creado cuando el hilo lee
   pv->zoom y no hay carrera. */
static _Thread_local const Edicion *edicion_pendiente;

void preview_zoom_iniciar(Preview *pv) {
    if (!pv || !edicion_pendiente) return;
    pv->zoom = zoom_render_crear(edicion_pendiente);
}

Preview *preview_abrir_con_edicion(const Proyecto *p, const Edicion *ed,
                                   const OyentePreview *oyente,
                                   char *error, size_t error_tam) {
    edicion_pendiente = ed;
    Preview *pv = preview_abrir(p, oyente, error, error_tam);
    edicion_pendiente = NULL;
    if (!pv) return NULL;

    if (!pv->zoom) {
        preview_cerrar(pv);
        snprintf(error, error_tam, "sin memoria para el zoom de vista previa");
        return NULL;
    }
    return pv;
}
