#ifndef WOK_NVENC_H
#define WOK_NVENC_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    NVENC_H264 = 0,
    NVENC_HEVC,
    NVENC_AV1,
} NvencCodec;

typedef enum {
    NVENC_P1 = 1,
    NVENC_P2,
    NVENC_P3,
    NVENC_P4,
    NVENC_P5,
    NVENC_P6,
    NVENC_P7,
} NvencPreset;

typedef struct {
    NvencCodec codec;
    NvencPreset preset;
    int baja_latencia;
    uint32_t bitrate;
    uint32_t gop;
    uint32_t fps;
} NvencConfig;

/* Configuración de grabación: P5, alta calidad, CBR 20 Mbps. */
NvencConfig nvenc_config_grabacion(NvencCodec codec, uint32_t fps);

/* Configuración de streaming: P1, baja latencia, CBR 8 Mbps. */
NvencConfig nvenc_config_streaming(NvencCodec codec, uint32_t fps);

/* Fotograma NV12 con stride en bytes por fila. */
typedef struct {
    const uint8_t *datos;
    size_t tam;
    int stride;
    int64_t pts_us;
} NvencCuadro;

typedef struct {
    int64_t pts_us;
    int clave;
    uint8_t *datos; /* propiedad del llamador; liberar con nvenc_paquete_liberar */
    size_t tam;
} NvencPaquete;

typedef struct Nvenc Nvenc;

/* Abre una sesión NVENC usando CUDA y libnvidia-encode por dlopen. */
Nvenc *nvenc_abrir(int ancho, int alto, NvencConfig cfg,
                   char *error, size_t error_tam);

/* Codifica un fotograma NV12. Devuelve paquete Annex B en `paquete`. */
int nvenc_codificar(Nvenc *n, const NvencCuadro *cuadro, NvencPaquete *paquete,
                    char *error, size_t error_tam);

/* Obtiene la cabecera de secuencia (SPS/PPS en Annex B para H.264). */
int nvenc_secuencia(Nvenc *n, uint8_t **datos, size_t *tam,
                    char *error, size_t error_tam);

/* Vacía el encoder y devuelve los paquetes restantes (puede ser vacío). */
int nvenc_terminar(Nvenc *n, NvencPaquete **paquetes, size_t *n_paquetes,
                   char *error, size_t error_tam);

void nvenc_paquete_liberar(NvencPaquete *paquete);
void nvenc_paquetes_liberar(NvencPaquete *paquetes, size_t n_paquetes);

/* Destruye buffers, encoder, contexto y bibliotecas cargadas. */
void nvenc_cerrar(Nvenc *n);

#endif
