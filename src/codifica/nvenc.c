#include "nvenc.h"

#include <dlfcn.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "multimedia/error.h"
#include "ffnvcodec/nvEncodeAPI.h"

typedef int (*FnCuInit)(unsigned int);
typedef int (*FnCuDeviceGet)(int *, int);
typedef int (*FnCuDevicePrimaryCtxRetain)(void **, int);
typedef int (*FnCuCtxSetCurrent)(void *);
typedef int (*FnCuDevicePrimaryCtxRelease)(int);

typedef NVENCSTATUS (NVENCAPI *FnNvEncodeAPICreateInstance)(
    NV_ENCODE_API_FUNCTION_LIST *);

struct Nvenc {
    void *lib_cuda;
    void *lib_nvenc;

    FnCuDevicePrimaryCtxRelease liberar_ctx;
    int dispositivo;
    void *contexto;
    int contexto_activo;

    NV_ENCODE_API_FUNCTION_LIST fl;
    void *enc;
    NV_ENC_INPUT_PTR entrada;
    NV_ENC_OUTPUT_PTR salida;

    uint32_t ancho;
    uint32_t alto;
    uint32_t indice;
    int64_t ultimo_pts_us;
    NV_ENC_PIC_PARAMS pic;
};

static int cargar_simbolo(void *lib, const char *nombre, void *destino,
                          size_t destino_tam, char *error, size_t error_tam) {
    dlerror();
    void *simbolo = dlsym(lib, nombre);
    const char *fallo = dlerror();
    if (fallo || !simbolo) {
        error_texto(error, error_tam, "%s: %s", nombre,
                    fallo ? fallo : "símbolo no encontrado");
        return -1;
    }
    if (destino_tam != sizeof simbolo) {
        error_texto(error, error_tam, "%s: tamaño de símbolo incompatible",
                    nombre);
        return -1;
    }
    memcpy(destino, &simbolo, sizeof simbolo);
    return 0;
}

#define CARGAR(lib, nombre, destino)                                          \
    cargar_simbolo((lib), (nombre), &(destino), sizeof(destino), error,       \
                   error_tam)

static const GUID *guid_codec(NvencCodec codec) {
    switch (codec) {
    case NVENC_H264: return &NV_ENC_CODEC_H264_GUID;
    case NVENC_HEVC: return &NV_ENC_CODEC_HEVC_GUID;
    case NVENC_AV1:  return &NV_ENC_CODEC_AV1_GUID;
    }
    return NULL;
}

static const GUID *guid_preset(NvencPreset preset) {
    switch (preset) {
    case NVENC_P1: return &NV_ENC_PRESET_P1_GUID;
    case NVENC_P2: return &NV_ENC_PRESET_P2_GUID;
    case NVENC_P3: return &NV_ENC_PRESET_P3_GUID;
    case NVENC_P4: return &NV_ENC_PRESET_P4_GUID;
    case NVENC_P5: return &NV_ENC_PRESET_P5_GUID;
    case NVENC_P6: return &NV_ENC_PRESET_P6_GUID;
    case NVENC_P7: return &NV_ENC_PRESET_P7_GUID;
    }
    return NULL;
}

static int revisar_nvenc(NVENCSTATUS estado, const char *que,
                         char *error, size_t error_tam) {
    if (estado == NV_ENC_SUCCESS) return 0;
    error_texto(error, error_tam, "%s: NVENC error %d", que, (int)estado);
    return -1;
}

static int revisar_cuda(int estado, const char *que,
                        char *error, size_t error_tam) {
    if (estado == 0) return 0;
    error_texto(error, error_tam, "%s: CUDA error %d", que, estado);
    return -1;
}

NvencConfig nvenc_config_grabacion(NvencCodec codec, uint32_t fps) {
    NvencConfig cfg;
    cfg.codec = codec;
    cfg.preset = NVENC_P5;
    cfg.baja_latencia = 0;
    cfg.bitrate = 20000000u;
    cfg.fps = fps;
    cfg.gop = fps > UINT32_MAX / 2u ? UINT32_MAX : fps * 2u;
    return cfg;
}

NvencConfig nvenc_config_streaming(NvencCodec codec, uint32_t fps) {
    NvencConfig cfg;
    cfg.codec = codec;
    cfg.preset = NVENC_P1;
    cfg.baja_latencia = 1;
    cfg.bitrate = 8000000u;
    cfg.fps = fps;
    cfg.gop = fps > UINT32_MAX / 2u ? UINT32_MAX : fps * 2u;
    return cfg;
}

static int construir_plantilla(const NV_ENCODE_API_FUNCTION_LIST *fl,
                               void *enc, const NvencConfig *cfg,
                               const GUID *codec, const GUID *preset,
                               NV_ENC_CONFIG *config_out,
                               NV_ENC_TUNING_INFO *tuning_out,
                               char *error, size_t error_tam) {
    if (!fl->nvEncGetEncodePresetConfigEx) {
        error_texto(error, error_tam,
                    "nvEncGetEncodePresetConfigEx no disponible");
        return -1;
    }

    NV_ENC_PRESET_CONFIG pre;
    memset(&pre, 0, sizeof pre);
    pre.version = NV_ENC_PRESET_CONFIG_VER;
    pre.presetCfg.version = NV_ENC_CONFIG_VER;

    NV_ENC_TUNING_INFO tuning = cfg->baja_latencia
        ? NV_ENC_TUNING_INFO_LOW_LATENCY
        : NV_ENC_TUNING_INFO_HIGH_QUALITY;
    NVENCSTATUS st = fl->nvEncGetEncodePresetConfigEx(
        enc, *codec, *preset, tuning, &pre);
    if (revisar_nvenc(st, "nvEncGetEncodePresetConfigEx", error, error_tam) < 0)
        return -1;

    pre.presetCfg.gopLength = cfg->gop < 1u ? 1u : cfg->gop;
    pre.presetCfg.frameIntervalP = 1; /* IPPP: sin reordenación */
    pre.presetCfg.rcParams.rateControlMode = NV_ENC_PARAMS_RC_CBR;
    pre.presetCfg.rcParams.averageBitRate = cfg->bitrate;
    pre.presetCfg.rcParams.maxBitRate = cfg->bitrate;
    pre.presetCfg.rcParams.vbvBufferSize = cfg->bitrate / 2u;

    *config_out = pre.presetCfg;
    *tuning_out = tuning;
    return 0;
}

static void copiar_nv12(const NvencCuadro *cuadro, uint8_t *dst,
                        size_t dst_pitch, size_t ancho, size_t alto) {
    const uint8_t *src = cuadro->datos;
    size_t src_stride = (size_t)cuadro->stride;

    if (src_stride == dst_pitch) {
        memcpy(dst, src, src_stride * alto * 3u / 2u);
        return;
    }

    for (size_t fila = 0; fila < alto; fila++)
        memcpy(dst + fila * dst_pitch, src + fila * src_stride, ancho);

    const uint8_t *uv_src = src + src_stride * alto;
    uint8_t *uv_dst = dst + dst_pitch * alto;
    for (size_t fila = 0; fila < alto / 2u; fila++)
        memcpy(uv_dst + fila * dst_pitch, uv_src + fila * src_stride, ancho);
}

Nvenc *nvenc_abrir(int ancho, int alto, NvencConfig cfg,
                   char *error, size_t error_tam) {
    if (ancho <= 0 || alto <= 0 || (ancho % 2) || (alto % 2)) {
        error_texto(error, error_tam, "dimensiones NV12 inválidas: %dx%d",
                    ancho, alto);
        return NULL;
    }
    const GUID *codec = guid_codec(cfg.codec);
    const GUID *preset = guid_preset(cfg.preset);
    if (!codec || !preset) {
        error_texto(error, error_tam, "códec o preset NVENC inválido");
        return NULL;
    }
    if (cfg.fps == 0 || cfg.bitrate == 0 || cfg.gop == 0) {
        error_texto(error, error_tam, "configuración NVENC inválida");
        return NULL;
    }

    Nvenc *n = calloc(1, sizeof *n);
    if (!n) {
        error_texto(error, error_tam, "sin memoria");
        return NULL;
    }

    FnCuInit cu_init = NULL;
    FnCuDeviceGet cu_device_get = NULL;
    FnCuDevicePrimaryCtxRetain cu_retain = NULL;
    FnCuCtxSetCurrent cu_set = NULL;

    n->lib_cuda = dlopen("libcuda.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!n->lib_cuda) {
        error_texto(error, error_tam, "libcuda.so.1: %s", dlerror());
        goto fallo;
    }
    if (CARGAR(n->lib_cuda, "cuInit", cu_init) < 0 ||
        CARGAR(n->lib_cuda, "cuDeviceGet", cu_device_get) < 0 ||
        CARGAR(n->lib_cuda, "cuDevicePrimaryCtxRetain", cu_retain) < 0 ||
        CARGAR(n->lib_cuda, "cuCtxSetCurrent", cu_set) < 0 ||
        CARGAR(n->lib_cuda, "cuDevicePrimaryCtxRelease", n->liberar_ctx) < 0)
        goto fallo;

    if (revisar_cuda(cu_init(0), "cuInit", error, error_tam) < 0) goto fallo;

    int dispositivo = 0;
    if (revisar_cuda(cu_device_get(&dispositivo, 0), "cuDeviceGet",
                     error, error_tam) < 0)
        goto fallo;

    void *contexto = NULL;
    if (revisar_cuda(cu_retain(&contexto, dispositivo),
                     "cuDevicePrimaryCtxRetain", error, error_tam) < 0)
        goto fallo;
    n->dispositivo = dispositivo;
    n->contexto = contexto;
    n->contexto_activo = 1;

    if (revisar_cuda(cu_set(contexto), "cuCtxSetCurrent",
                     error, error_tam) < 0)
        goto fallo;

    n->lib_nvenc = dlopen("libnvidia-encode.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!n->lib_nvenc) {
        error_texto(error, error_tam, "libnvidia-encode.so.1: %s", dlerror());
        goto fallo;
    }

    FnNvEncodeAPICreateInstance crear = NULL;
    if (CARGAR(n->lib_nvenc, "NvEncodeAPICreateInstance", crear) < 0)
        goto fallo;

    memset(&n->fl, 0, sizeof n->fl);
    n->fl.version = NV_ENCODE_API_FUNCTION_LIST_VER;
    NVENCSTATUS st = crear(&n->fl);
    if (revisar_nvenc(st, "NvEncodeAPICreateInstance", error, error_tam) < 0)
        goto fallo;

    NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS sesion;
    memset(&sesion, 0, sizeof sesion);
    sesion.version = NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS_VER;
    sesion.deviceType = NV_ENC_DEVICE_TYPE_CUDA;
    sesion.device = n->contexto;
    sesion.apiVersion = NVENCAPI_VERSION;
    if (!n->fl.nvEncOpenEncodeSessionEx) {
        error_texto(error, error_tam,
                    "nvEncOpenEncodeSessionEx no disponible");
        goto fallo;
    }
    st = n->fl.nvEncOpenEncodeSessionEx(&sesion, &n->enc);
    if (revisar_nvenc(st, "nvEncOpenEncodeSessionEx", error, error_tam) < 0)
        goto fallo;

    NV_ENC_CONFIG config;
    NV_ENC_TUNING_INFO tuning;
    if (construir_plantilla(&n->fl, n->enc, &cfg, codec, preset,
                            &config, &tuning, error, error_tam) < 0)
        goto fallo;

    NV_ENC_INITIALIZE_PARAMS ini;
    memset(&ini, 0, sizeof ini);
    ini.version = NV_ENC_INITIALIZE_PARAMS_VER;
    ini.encodeGUID = *codec;
    ini.presetGUID = *preset;
    ini.encodeWidth = (uint32_t)ancho;
    ini.encodeHeight = (uint32_t)alto;
    ini.darWidth = (uint32_t)ancho;
    ini.darHeight = (uint32_t)alto;
    ini.frameRateNum = cfg.fps;
    ini.frameRateDen = 1;
    ini.enablePTD = 1;
    ini.tuningInfo = tuning;
    ini.bufferFormat = NV_ENC_BUFFER_FORMAT_NV12;
    ini.encodeConfig = &config;

    if (!n->fl.nvEncInitializeEncoder) {
        error_texto(error, error_tam, "nvEncInitializeEncoder no disponible");
        goto fallo;
    }
    st = n->fl.nvEncInitializeEncoder(n->enc, &ini);
    if (revisar_nvenc(st, "nvEncInitializeEncoder", error, error_tam) < 0)
        goto fallo;

    NV_ENC_CREATE_INPUT_BUFFER ci;
    memset(&ci, 0, sizeof ci);
    ci.version = NV_ENC_CREATE_INPUT_BUFFER_VER;
    ci.width = (uint32_t)ancho;
    ci.height = (uint32_t)alto;
    ci.bufferFmt = NV_ENC_BUFFER_FORMAT_NV12;
    if (!n->fl.nvEncCreateInputBuffer) {
        error_texto(error, error_tam, "nvEncCreateInputBuffer no disponible");
        goto fallo;
    }
    st = n->fl.nvEncCreateInputBuffer(n->enc, &ci);
    if (revisar_nvenc(st, "nvEncCreateInputBuffer", error, error_tam) < 0)
        goto fallo;
    n->entrada = ci.inputBuffer;

    NV_ENC_CREATE_BITSTREAM_BUFFER cb;
    memset(&cb, 0, sizeof cb);
    cb.version = NV_ENC_CREATE_BITSTREAM_BUFFER_VER;
    if (!n->fl.nvEncCreateBitstreamBuffer) {
        error_texto(error, error_tam,
                    "nvEncCreateBitstreamBuffer no disponible");
        goto fallo;
    }
    st = n->fl.nvEncCreateBitstreamBuffer(n->enc, &cb);
    if (revisar_nvenc(st, "nvEncCreateBitstreamBuffer",
                      error, error_tam) < 0)
        goto fallo;
    n->salida = cb.bitstreamBuffer;

    n->ancho = (uint32_t)ancho;
    n->alto = (uint32_t)alto;
    n->pic.version = NV_ENC_PIC_PARAMS_VER;
    n->pic.inputWidth = n->ancho;
    n->pic.inputHeight = n->alto;
    n->pic.inputPitch = n->ancho;
    n->pic.inputBuffer = n->entrada;
    n->pic.outputBitstream = n->salida;
    n->pic.bufferFmt = NV_ENC_BUFFER_FORMAT_NV12;
    n->pic.pictureStruct = NV_ENC_PIC_STRUCT_FRAME;
    return n;

fallo:
    nvenc_cerrar(n);
    return NULL;
}

int nvenc_codificar(Nvenc *n, const NvencCuadro *cuadro, NvencPaquete *paquete,
                    char *error, size_t error_tam) {
    if (!n || !cuadro || !paquete) {
        error_texto(error, error_tam, "argumentos de codificación inválidos");
        return -1;
    }
    if (!cuadro->datos || cuadro->stride < (int)n->ancho) {
        error_texto(error, error_tam, "fotograma NV12 inválido");
        return -1;
    }
    size_t minimo = (size_t)cuadro->stride * n->alto * 3u / 2u;
    if (cuadro->tam < minimo) {
        error_texto(error, error_tam, "NV12 incompleto: %zu < %zu",
                    cuadro->tam, minimo);
        return -1;
    }

    memset(paquete, 0, sizeof *paquete);

    if (!n->fl.nvEncLockInputBuffer || !n->fl.nvEncUnlockInputBuffer ||
        !n->fl.nvEncEncodePicture || !n->fl.nvEncLockBitstream ||
        !n->fl.nvEncUnlockBitstream) {
        error_texto(error, error_tam, "funciones NVENC no disponibles");
        return -1;
    }

    NV_ENC_LOCK_INPUT_BUFFER li;
    memset(&li, 0, sizeof li);
    li.version = NV_ENC_LOCK_INPUT_BUFFER_VER;
    li.inputBuffer = n->entrada;
    NVENCSTATUS st = n->fl.nvEncLockInputBuffer(n->enc, &li);
    if (revisar_nvenc(st, "nvEncLockInputBuffer", error, error_tam) < 0)
        return -1;

    copiar_nv12(cuadro, (uint8_t *)li.bufferDataPtr, (size_t)li.pitch,
                (size_t)n->ancho, (size_t)n->alto);

    st = n->fl.nvEncUnlockInputBuffer(n->enc, n->entrada);
    if (revisar_nvenc(st, "nvEncUnlockInputBuffer", error, error_tam) < 0)
        return -1;

    n->pic.inputPitch = li.pitch;
    n->pic.frameIdx = n->indice;
    n->pic.inputTimeStamp = n->indice;
    n->pic.encodePicFlags = 0;
    st = n->fl.nvEncEncodePicture(n->enc, &n->pic);
    if (revisar_nvenc(st, "nvEncEncodePicture", error, error_tam) < 0)
        return -1;

    NV_ENC_LOCK_BITSTREAM lb;
    memset(&lb, 0, sizeof lb);
    lb.version = NV_ENC_LOCK_BITSTREAM_VER;
    lb.outputBitstream = n->salida;
    st = n->fl.nvEncLockBitstream(n->enc, &lb);
    if (revisar_nvenc(st, "nvEncLockBitstream", error, error_tam) < 0)
        return -1;

    size_t tam = (size_t)lb.bitstreamSizeInBytes;
    uint8_t *datos = NULL;
    if (tam > 0) {
        datos = malloc(tam);
        if (!datos) {
            n->fl.nvEncUnlockBitstream(n->enc, n->salida);
            error_texto(error, error_tam, "sin memoria para el paquete NVENC");
            return -1;
        }
        memcpy(datos, lb.bitstreamBufferPtr, tam);
    }
    int clave = (lb.pictureType == NV_ENC_PIC_TYPE_I ||
                 lb.pictureType == NV_ENC_PIC_TYPE_IDR);

    st = n->fl.nvEncUnlockBitstream(n->enc, n->salida);
    if (revisar_nvenc(st, "nvEncUnlockBitstream", error, error_tam) < 0) {
        free(datos);
        return -1;
    }

    n->indice++;
    n->ultimo_pts_us = cuadro->pts_us;
    paquete->pts_us = cuadro->pts_us;
    paquete->clave = clave;
    paquete->datos = datos;
    paquete->tam = tam;
    return 0;
}

static int agregar_paquete(NvencPaquete **lista, size_t *n_lista,
                           const NvencPaquete *paquete,
                           char *error, size_t error_tam) {
    NvencPaquete *nuevos = realloc(*lista, (*n_lista + 1) * sizeof **lista);
    if (!nuevos) {
        error_texto(error, error_tam, "sin memoria para los paquetes NVENC");
        return -1;
    }
    *lista = nuevos;
    (*lista)[*n_lista] = *paquete;
    (*n_lista)++;
    return 0;
}

int nvenc_secuencia(Nvenc *n, uint8_t **datos, size_t *tam,
                    char *error, size_t error_tam) {
    if (!n || !datos || !tam) {
        error_texto(error, error_tam, "argumentos de secuencia inválidos");
        return -1;
    }
    *datos = NULL;
    *tam = 0;
    if (!n->fl.nvEncGetSequenceParams) {
        error_texto(error, error_tam, "nvEncGetSequenceParams no disponible");
        return -1;
    }

    uint8_t buffer[NV_MAX_SEQ_HDR_LEN];
    memset(buffer, 0, sizeof buffer);
    uint32_t tam_salida = 0;
    NV_ENC_SEQUENCE_PARAM_PAYLOAD payload;
    memset(&payload, 0, sizeof payload);
    payload.version = NV_ENC_SEQUENCE_PARAM_PAYLOAD_VER;
    payload.inBufferSize = (uint32_t)sizeof buffer;
    payload.spsppsBuffer = buffer;
    payload.outSPSPPSPayloadSize = &tam_salida;

    NVENCSTATUS st = n->fl.nvEncGetSequenceParams(n->enc, &payload);
    if (revisar_nvenc(st, "nvEncGetSequenceParams", error, error_tam) < 0)
        return -1;
    if (tam_salida == 0 || tam_salida > sizeof buffer) {
        error_texto(error, error_tam, "secuencia NVENC inválida: %u bytes",
                    tam_salida);
        return -1;
    }
    uint8_t *copia = malloc(tam_salida);
    if (!copia) {
        error_texto(error, error_tam, "sin memoria para la secuencia NVENC");
        return -1;
    }
    memcpy(copia, buffer, tam_salida);
    *datos = copia;
    *tam = tam_salida;
    return 0;
}

int nvenc_terminar(Nvenc *n, NvencPaquete **paquetes, size_t *n_paquetes,
                   char *error, size_t error_tam) {
    if (!n || !paquetes || !n_paquetes) {
        error_texto(error, error_tam, "argumentos de fin inválidos");
        return -1;
    }
    *paquetes = NULL;
    *n_paquetes = 0;
    if (!n->fl.nvEncEncodePicture || !n->fl.nvEncLockBitstream ||
        !n->fl.nvEncUnlockBitstream) {
        error_texto(error, error_tam, "funciones NVENC no disponibles");
        return -1;
    }

    n->pic.encodePicFlags = NV_ENC_PIC_FLAG_EOS;
    NVENCSTATUS st = n->fl.nvEncEncodePicture(n->enc, &n->pic);
    if (revisar_nvenc(st, "nvEncEncodePicture(EOS)", error, error_tam) < 0)
        return -1;

    for (;;) {
        NV_ENC_LOCK_BITSTREAM lb;
        memset(&lb, 0, sizeof lb);
        lb.version = NV_ENC_LOCK_BITSTREAM_VER;
        lb.outputBitstream = n->salida;
        st = n->fl.nvEncLockBitstream(n->enc, &lb);
        if (st != NV_ENC_SUCCESS) break;

        size_t tam = (size_t)lb.bitstreamSizeInBytes;
        if (tam > 0) {
            uint8_t *datos = malloc(tam);
            if (!datos) {
                n->fl.nvEncUnlockBitstream(n->enc, n->salida);
                nvenc_paquetes_liberar(*paquetes, *n_paquetes);
                *paquetes = NULL;
                *n_paquetes = 0;
                error_texto(error, error_tam,
                            "sin memoria para el paquete NVENC");
                return -1;
            }
            memcpy(datos, lb.bitstreamBufferPtr, tam);
            NvencPaquete p;
            p.pts_us = n->ultimo_pts_us;
            p.clave = 0;
            p.datos = datos;
            p.tam = tam;
            if (agregar_paquete(paquetes, n_paquetes, &p,
                                error, error_tam) < 0) {
                free(datos);
                n->fl.nvEncUnlockBitstream(n->enc, n->salida);
                nvenc_paquetes_liberar(*paquetes, *n_paquetes);
                *paquetes = NULL;
                *n_paquetes = 0;
                return -1;
            }
        }
        st = n->fl.nvEncUnlockBitstream(n->enc, n->salida);
        if (revisar_nvenc(st, "nvEncUnlockBitstream", error, error_tam) < 0) {
            nvenc_paquetes_liberar(*paquetes, *n_paquetes);
            *paquetes = NULL;
            *n_paquetes = 0;
            return -1;
        }
        if (tam == 0) break;
    }
    return 0;
}

void nvenc_paquete_liberar(NvencPaquete *paquete) {
    if (!paquete) return;
    free(paquete->datos);
    memset(paquete, 0, sizeof *paquete);
}

void nvenc_paquetes_liberar(NvencPaquete *paquetes, size_t n_paquetes) {
    if (!paquetes) return;
    for (size_t i = 0; i < n_paquetes; i++)
        free(paquetes[i].datos);
    free(paquetes);
}

void nvenc_cerrar(Nvenc *n) {
    if (!n) return;

    if (n->enc) {
        if (n->salida && n->fl.nvEncDestroyBitstreamBuffer)
            (void)n->fl.nvEncDestroyBitstreamBuffer(n->enc, n->salida);
        if (n->entrada && n->fl.nvEncDestroyInputBuffer)
            (void)n->fl.nvEncDestroyInputBuffer(n->enc, n->entrada);
        if (n->fl.nvEncDestroyEncoder)
            (void)n->fl.nvEncDestroyEncoder(n->enc);
    }
    if (n->contexto_activo && n->liberar_ctx)
        (void)n->liberar_ctx(n->dispositivo);
    if (n->lib_nvenc) dlclose(n->lib_nvenc);
    if (n->lib_cuda) dlclose(n->lib_cuda);
    free(n);
}
