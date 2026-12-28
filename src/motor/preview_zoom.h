#ifndef WOK_PREVIEW_ZOOM_H
#define WOK_PREVIEW_ZOOM_H

#include "preview.h"
#include "modelo/edicion.h"

/* Abre la vista previa igual que preview_abrir(), pero con zoom por keyframes. */
Preview *preview_abrir_con_edicion(const Proyecto *p, const Edicion *ed,
                                   const OyentePreview *oyente,
                                   char *error, size_t error_tam);

/* Lo llama preview_abrir() justo antes de lanzar el hilo de reproducción. */
void preview_zoom_iniciar(Preview *pv);

#endif
