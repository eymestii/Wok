#include "salida.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/mem.h>
#include <libswresample/swresample.h>

#include "codifica/nvenc.h"
#include "error.h"

struct Salida {
    AVFormatContext *formato;
    AVCodecContext *audio;
    AVStream *sv;
    AVStream *sa;
    SwrContext *swr;
    AVFrame *cuadro_a;
    AVPacket *paquete;
    Nvenc *nvenc;
    float *pendiente;
    float *plano;
    int frame_size;
    int pendiente_n;
    int64_t audio_muestras;
    int64_t siguiente_pts_video_us;
    int ancho;
    int alto;
    int fps;
    int canales;
    int cabecera_escrita;
};

static int abrir_audio(Salida *s, int hz, char *error, size_t error_tam) {
    const AVCodec *cod = avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (!cod) {
        error_texto(error, error_tam, "no hay codificador AAC");
        return -1;
    }

    s->sa = avformat_new_stream(s->formato, NULL);
    if (!s->sa) { error_texto(error, error_tam, "sin memoria"); return -1; }

    s->audio = avcodec_alloc_context3(cod);
    if (!s->audio) { error_texto(error, error_tam, "sin memoria"); return -1; }

    s->audio->sample_rate = hz;
    av_channel_layout_default(&s->audio->ch_layout, s->canales);
    s->audio->sample_fmt = AV_SAMPLE_FMT_FLTP;
    s->audio->bit_rate = 128000;
    s->audio->time_base = (AVRational){1, hz};
    s->audio->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;

    int r = avcodec_open2(s->audio, cod, NULL);
    if (r < 0) { error_ffmpeg(error, error_tam, "no se pudo abrir AAC", r); return -1; }

    r = avcodec_parameters_from_context(s->sa->codecpar, s->audio);
    if (r < 0) { error_ffmpeg(error, error_tam, "parámetros de audio", r); return -1; }
    s->sa->time_base = s->audio->time_base;
    s->frame_size = s->audio->frame_size;
    if (s->frame_size <= 0) s->frame_size = 1024;

    AVChannelLayout salida;
    av_channel_layout_default(&salida, s->canales);
    r = swr_alloc_set_opts2(&s->swr,
                            &salida, AV_SAMPLE_FMT_FLTP, hz,
                            &salida, AV_SAMPLE_FMT_FLT, hz,
                            0, NULL);
    av_channel_layout_uninit(&salida);
    if (r < 0) { error_ffmpeg(error, error_tam, "conversor de audio", r); return -1; }
    r = swr_init(s->swr);
    if (r < 0) { error_ffmpeg(error, error_tam, "inicio del conversor de audio", r); return -1; }

    size_t n = (size_t)s->frame_size * (size_t)s->canales;
    s->pendiente = calloc(n, sizeof *s->pendiente);
    s->plano = calloc(n, sizeof *s->plano);
    s->cuadro_a = av_frame_alloc();
    if (!s->pendiente || !s->plano || !s->cuadro_a) {
        error_texto(error, error_tam, "sin memoria");
        return -1;
    }
    s->cuadro_a->format = AV_SAMPLE_FMT_FLTP;
    s->cuadro_a->sample_rate = hz;
    s->cuadro_a->nb_samples = s->frame_size;
    av_channel_layout_default(&s->cuadro_a->ch_layout, s->canales);
    r = av_frame_get_buffer(s->cuadro_a, 0);
    if (r < 0) { error_ffmpeg(error, error_tam, "búfer de audio", r); return -1; }
    return 0;
}

/* Recorre NAL units Annex B (00 00 01 o 00 00 00 01). */
static int siguiente_nal(const uint8_t *buf, size_t tam, size_t *pos,
                         const uint8_t **nal, size_t *nal_tam) {
    while (*pos + 3 <= tam) {
        size_t i = *pos;
        while (i + 3 <= tam &&
               !(buf[i] == 0 && buf[i + 1] == 0 && buf[i + 2] == 1))
            i++;
        if (i + 3 > tam) {
            *pos = tam;
            return 0;
        }
        size_t inicio = i + 3;
        size_t j = inicio;
        while (j + 3 <= tam &&
               !(buf[j] == 0 && buf[j + 1] == 0 && buf[j + 2] == 1))
            j++;
        int hay_mas = j + 3 <= tam;
        size_t fin = hay_mas ? j : tam;
        while (fin > inicio && buf[fin - 1] == 0) fin--;
        *pos = hay_mas ? j : tam;
        if (fin > inicio) {
            *nal = buf + inicio;
            *nal_tam = fin - inicio;
            return 1;
        }
    }
    *pos = tam;
    return 0;
}

static void poner_u16(uint8_t *dst, size_t v) {
    dst[0] = (uint8_t)((v >> 8) & 0xFF);
    dst[1] = (uint8_t)(v & 0xFF);
}

/* Construye el extradata avcC a partir de la secuencia Annex B de NVENC. */
static int construir_avcc(const uint8_t *secuencia, size_t secuencia_tam,
                          uint8_t **extradata, size_t *extradata_tam,
                          char *error, size_t error_tam) {
    const uint8_t *sps = NULL, *pps = NULL;
    size_t sps_tam = 0, pps_tam = 0;
    size_t pos = 0;
    const uint8_t *nal = NULL;
    size_t nal_tam = 0;
    while (siguiente_nal(secuencia, secuencia_tam, &pos, &nal, &nal_tam)) {
        int tipo = nal[0] & 0x1F;
        if (tipo == 7 && !sps) {
            sps = nal;
            sps_tam = nal_tam;
        } else if (tipo == 8 && !pps) {
            pps = nal;
            pps_tam = nal_tam;
        }
    }
    if (!sps || !pps || sps_tam < 4 || sps_tam > 0xFFFFu ||
        pps_tam == 0 || pps_tam > 0xFFFFu) {
        error_texto(error, error_tam, "secuencia H.264 inválida para MP4");
        return -1;
    }

    int perfil_alto = sps[1] != 0x42 && sps[1] != 0x4D && sps[1] != 0x58;
    size_t total = 6 + 2 + sps_tam + 1 + 2 + pps_tam +
                   (perfil_alto ? 4 : 0);
    uint8_t *buf = av_mallocz(total + AV_INPUT_BUFFER_PADDING_SIZE);
    if (!buf) {
        error_texto(error, error_tam, "sin memoria para avcC");
        return -1;
    }

    size_t o = 0;
    buf[o++] = 1;           /* configurationVersion */
    buf[o++] = sps[1];      /* AVCProfileIndication */
    buf[o++] = sps[2];      /* profile_compatibility */
    buf[o++] = sps[3];      /* AVCLevelIndication */
    buf[o++] = 0xFF;        /* lengthSizeMinusOne = 3 (4 bytes) */
    buf[o++] = 0xE1;        /* numOfSequenceParameterSets = 1 */
    poner_u16(buf + o, sps_tam);
    o += 2;
    memcpy(buf + o, sps, sps_tam);
    o += sps_tam;
    buf[o++] = 1;           /* numOfPictureParameterSets */
    poner_u16(buf + o, pps_tam);
    o += 2;
    memcpy(buf + o, pps, pps_tam);
    o += pps_tam;
    if (perfil_alto) {
        /* NV12: chroma_format_idc = 1, profundidad 8 bits. */
        buf[o++] = 0xFD;
        buf[o++] = 0xF8;
        buf[o++] = 0xF8;
        buf[o++] = 0x00;
    }

    *extradata = buf;
    *extradata_tam = total;
    return 0;
}

/* Convierte un paquete Annex B a longitud-prefijado (AVCC) para MP4. */
static int convertir_avcc(const uint8_t *datos, size_t tam,
                          uint8_t **salida, size_t *salida_tam,
                          char *error, size_t error_tam) {
    *salida = NULL;
    *salida_tam = 0;
    uint8_t *buf = av_mallocz(tam * 2 + AV_INPUT_BUFFER_PADDING_SIZE);
    if (!buf) {
        error_texto(error, error_tam, "sin memoria para el paquete AVCC");
        return -1;
    }

    size_t pos = 0, o = 0;
    const uint8_t *nal = NULL;
    size_t nal_tam = 0;
    while (siguiente_nal(datos, tam, &pos, &nal, &nal_tam)) {
        int tipo = nal[0] & 0x1F;
        /* SPS/PPS van en avcC; AUD no hace falta dentro del sample. */
        if (tipo == 7 || tipo == 8 || tipo == 9) continue;
        if (nal_tam > 0xFFFFFFFFu) {
            av_free(buf);
            error_texto(error, error_tam, "NAL demasiado grande");
            return -1;
        }
        buf[o++] = (uint8_t)((nal_tam >> 24) & 0xFF);
        buf[o++] = (uint8_t)((nal_tam >> 16) & 0xFF);
        buf[o++] = (uint8_t)((nal_tam >> 8) & 0xFF);
        buf[o++] = (uint8_t)(nal_tam & 0xFF);
        memcpy(buf + o, nal, nal_tam);
        o += nal_tam;
    }
    *salida = buf;
    *salida_tam = o;
    return 0;
}

Salida *salida_abrir(const char *ruta, int ancho, int alto, int fps,
                     int hz, int canales, char *error, size_t error_tam) {
    if (!ruta || ancho <= 0 || alto <= 0 || (ancho % 2) || (alto % 2) ||
        fps <= 0 || hz <= 0 || canales <= 0) {
        error_texto(error, error_tam, "parámetros de salida inválidos");
        return NULL;
    }

    Salida *s = calloc(1, sizeof *s);
    if (!s) { error_texto(error, error_tam, "sin memoria"); return NULL; }
    s->ancho = ancho;
    s->alto = alto;
    s->fps = fps;
    s->canales = canales;

    int r = avformat_alloc_output_context2(&s->formato, NULL, NULL, ruta);
    if (r < 0 || !s->formato) {
        error_ffmpeg(error, error_tam, "no se pudo crear la salida", r);
        goto fallo;
    }

    NvencConfig cfg = nvenc_config_grabacion(NVENC_H264, (uint32_t)fps);
    s->nvenc = nvenc_abrir(ancho, alto, cfg, error, error_tam);
    if (!s->nvenc) goto fallo;

    uint8_t *secuencia = NULL;
    size_t secuencia_tam = 0;
    if (nvenc_secuencia(s->nvenc, &secuencia, &secuencia_tam,
                        error, error_tam) < 0)
        goto fallo;

    s->sv = avformat_new_stream(s->formato, NULL);
    if (!s->sv) {
        free(secuencia);
        error_texto(error, error_tam, "sin memoria");
        goto fallo;
    }
    s->sv->codecpar->codec_type = AVMEDIA_TYPE_VIDEO;
    s->sv->codecpar->codec_id = AV_CODEC_ID_H264;
    s->sv->codecpar->width = ancho;
    s->sv->codecpar->height = alto;
    s->sv->codecpar->format = AV_PIX_FMT_NV12;
    s->sv->codecpar->bit_rate = cfg.bitrate;
    s->sv->time_base = (AVRational){1, fps};

    uint8_t *avcc = NULL;
    size_t avcc_tam = 0;
    int ra = construir_avcc(secuencia, secuencia_tam, &avcc, &avcc_tam,
                            error, error_tam);
    free(secuencia);
    if (ra < 0) goto fallo;
    s->sv->codecpar->extradata = avcc;
    s->sv->codecpar->extradata_size = (int)avcc_tam;

    if (abrir_audio(s, hz, error, error_tam) < 0) goto fallo;

    s->paquete = av_packet_alloc();
    if (!s->paquete) { error_texto(error, error_tam, "sin memoria"); goto fallo; }

    r = avio_open(&s->formato->pb, ruta, AVIO_FLAG_WRITE);
    if (r < 0) { error_ffmpeg(error, error_tam, "no se pudo crear el archivo", r); goto fallo; }

    r = avformat_write_header(s->formato, NULL);
    if (r < 0) { error_ffmpeg(error, error_tam, "cabecera del MP4", r); goto fallo; }
    s->cabecera_escrita = 1;
    return s;

fallo:
    salida_cerrar(s, NULL, 0);
    return NULL;
}

static int enviar_cuadro_audio(Salida *s, AVFrame *cuadro,
                               char *error, size_t error_tam) {
    int r = avcodec_send_frame(s->audio, cuadro);
    if (r < 0 && r != AVERROR_EOF) {
        error_ffmpeg(error, error_tam, "al codificar audio", r);
        return -1;
    }
    for (;;) {
        av_packet_unref(s->paquete);
        r = avcodec_receive_packet(s->audio, s->paquete);
        if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) return 0;
        if (r < 0) {
            error_ffmpeg(error, error_tam, "al recibir paquete de audio", r);
            return -1;
        }
        s->paquete->stream_index = s->sa->index;
        av_packet_rescale_ts(s->paquete, s->audio->time_base, s->sa->time_base);
        r = av_interleaved_write_frame(s->formato, s->paquete);
        if (r < 0) {
            error_ffmpeg(error, error_tam, "al escribir audio en el MP4", r);
            return -1;
        }
    }
}

static int escribir_paquete_video(Salida *s, const NvencPaquete *p,
                                  int64_t pts_us, char *error, size_t error_tam) {
    uint8_t *datos_avcc = NULL;
    size_t tam_avcc = 0;
    if (convertir_avcc(p->datos, p->tam, &datos_avcc, &tam_avcc,
                       error, error_tam) < 0)
        return -1;
    if (tam_avcc == 0) {
        av_free(datos_avcc);
        return 0;
    }
    if (tam_avcc > (size_t)INT_MAX) {
        av_free(datos_avcc);
        error_texto(error, error_tam, "paquete de vídeo demasiado grande");
        return -1;
    }

    av_packet_unref(s->paquete);
    int r = av_packet_from_data(s->paquete, datos_avcc, (int)tam_avcc);
    if (r < 0) {
        av_free(datos_avcc);
        error_ffmpeg(error, error_tam, "no se pudo crear el paquete de vídeo", r);
        return -1;
    }
    s->paquete->stream_index = s->sv->index;
    s->paquete->pts = av_rescale_q(pts_us, (AVRational){1, 1000000},
                                   s->sv->time_base);
    s->paquete->dts = s->paquete->pts;
    s->paquete->duration = av_rescale_q(1, (AVRational){1, s->fps},
                                        s->sv->time_base);
    s->paquete->flags = p->clave ? AV_PKT_FLAG_KEY : 0;
    s->paquete->pos = -1;
    r = av_interleaved_write_frame(s->formato, s->paquete);
    av_packet_unref(s->paquete);
    if (r < 0) {
        error_ffmpeg(error, error_tam, "al escribir vídeo en el MP4", r);
        return -1;
    }
    return 0;
}

int salida_video(Salida *s, int64_t pts_us, const uint8_t *nv12,
                 char *error, size_t error_tam) {
    if (!s || !nv12 || !s->nvenc) {
        error_texto(error, error_tam, "salida de vídeo no abierta");
        return -1;
    }

    NvencCuadro cuadro;
    cuadro.datos = nv12;
    cuadro.tam = (size_t)s->ancho * (size_t)s->alto * 3 / 2;
    cuadro.stride = s->ancho;
    cuadro.pts_us = pts_us;

    NvencPaquete p;
    if (nvenc_codificar(s->nvenc, &cuadro, &p, error, error_tam) < 0)
        return -1;
    int r = escribir_paquete_video(s, &p, pts_us, error, error_tam);
    nvenc_paquete_liberar(&p);
    if (r < 0) return -1;

    s->siguiente_pts_video_us = pts_us + 1000000 / s->fps;
    return 0;
}

static int codificar_audio(Salida *s, char *error, size_t error_tam) {
    int r = av_frame_make_writable(s->cuadro_a);
    if (r < 0) {
        error_ffmpeg(error, error_tam, "cuadro de audio", r);
        return -1;
    }

    for (int ch = 0; ch < s->canales; ch++) {
        memcpy(s->cuadro_a->extended_data[ch],
               s->pendiente + (size_t)ch * s->frame_size,
               (size_t)s->frame_size * sizeof(float));
    }
    s->cuadro_a->pts = s->audio_muestras;
    s->audio_muestras += s->frame_size;
    return enviar_cuadro_audio(s, s->cuadro_a, error, error_tam);
}

int salida_audio(Salida *s, int64_t pts_us, const float *pcm, size_t muestras,
                 char *error, size_t error_tam) {
    (void)pts_us;
    if (!s || !pcm || !s->audio) {
        error_texto(error, error_tam, "salida de audio no abierta");
        return -1;
    }

    const float *in = pcm;
    size_t restantes = muestras;
    while (restantes > 0) {
        size_t libre = (size_t)s->frame_size - (size_t)s->pendiente_n;
        size_t k = restantes < libre ? restantes : libre;

        uint8_t *out[2] = {
            (uint8_t *)s->plano,
            (uint8_t *)(s->plano + s->frame_size),
        };
        const uint8_t *inp = (const uint8_t *)in;
        int r = swr_convert(s->swr, out, (int)k, &inp, (int)k);
        if (r < 0) { error_ffmpeg(error, error_tam, "al convertir audio", r); return -1; }

        for (int ch = 0; ch < s->canales; ch++) {
            memcpy(s->pendiente + (size_t)ch * s->frame_size + s->pendiente_n,
                   s->plano + (size_t)ch * s->frame_size,
                   (size_t)r * sizeof(float));
        }
        s->pendiente_n += r;
        in += k * (size_t)s->canales;
        restantes -= k;

        if (s->pendiente_n == s->frame_size) {
            if (codificar_audio(s, error, error_tam) < 0) return -1;
            s->pendiente_n = 0;
        }
    }
    return 0;
}

int salida_cerrar(Salida *s, char *error, size_t error_tam) {
    if (!s) return 0;
    int fallo = 0;

    if (s->cabecera_escrita) {
        if (s->pendiente_n > 0 && s->audio) {
            memset(s->pendiente + (size_t)s->pendiente_n, 0,
                   (size_t)(s->frame_size - s->pendiente_n) * sizeof(float));
            /* Los canales van en planos separados: rellenar cada uno. */
            for (int ch = 1; ch < s->canales; ch++) {
                memset(s->pendiente + (size_t)ch * s->frame_size + s->pendiente_n,
                       0, (size_t)(s->frame_size - s->pendiente_n) * sizeof(float));
            }
            s->pendiente_n = s->frame_size;
            if (codificar_audio(s, error, error_tam) < 0) fallo = 1;
            s->pendiente_n = 0;
        }

        if (s->nvenc) {
            NvencPaquete *resto = NULL;
            size_t n_resto = 0;
            if (nvenc_terminar(s->nvenc, &resto, &n_resto,
                               error, error_tam) < 0) {
                fallo = 1;
            } else {
                for (size_t i = 0; i < n_resto; i++) {
                    if (!fallo && resto[i].tam > 0) {
                        if (escribir_paquete_video(s, &resto[i],
                                                   s->siguiente_pts_video_us,
                                                   error, error_tam) < 0) {
                            fallo = 1;
                        } else {
                            s->siguiente_pts_video_us += 1000000 / s->fps;
                        }
                    }
                }
                nvenc_paquetes_liberar(resto, n_resto);
            }
        }

        if (s->audio && enviar_cuadro_audio(s, NULL, error, error_tam) < 0)
            fallo = 1;
        if (!fallo) {
            int r = av_write_trailer(s->formato);
            if (r < 0) {
                error_ffmpeg(error, error_tam, "trailer del MP4", r);
                fallo = 1;
            }
        }
        if (s->formato && s->formato->pb) avio_closep(&s->formato->pb);
    }

    av_packet_free(&s->paquete);
    av_frame_free(&s->cuadro_a);
    swr_free(&s->swr);
    nvenc_cerrar(s->nvenc);
    avcodec_free_context(&s->audio);
    if (s->formato) avformat_free_context(s->formato);
    free(s->pendiente);
    free(s->plano);
    free(s);
    return fallo ? -1 : 0;
}
