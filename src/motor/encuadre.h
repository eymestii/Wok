#ifndef WOK_ENCUADRE_H
#define WOK_ENCUADRE_H

/* Cálculo puro del encuadre de un vídeo dentro del lienzo de salida.
   No depende de la UI ni del decodificador: solo geometría en píxeles pares,
   que es lo que necesita NV12 para no desalinear el plano de croma. */

typedef struct {
    int video_ancho;
    int video_alto;
    int lienzo_ancho;
    int lienzo_alto;
    /* 1.0 = el vídeo encaja completo dentro del lienzo (contain), centrado. */
    float escala;
    /* Desplazamiento relativo al lienzo; 0 = centrado, valores positivos
       mueven el vídeo a la derecha/abajo. */
    float desplazamiento_x;
    float desplazamiento_y;
} Encuadre;

typedef struct {
    /* Rectángulo visible del vídeo dentro del lienzo. */
    int x;
    int y;
    int ancho;
    int alto;
    /* Región del fotograma original que corresponde a ese rectángulo. */
    int origen_x;
    int origen_y;
    int origen_ancho;
    int origen_alto;
} EncuadreRect;

/* Devuelve 0 si se pudo calcular (aunque el resultado quede vacío fuera del
   lienzo) y -1 si los datos de entrada no son válidos. Las dimensiones impares
   se normalizan hacia abajo al par más cercano. */
int encuadre_calcular(const Encuadre *encuadre, EncuadreRect *rect);

#endif
