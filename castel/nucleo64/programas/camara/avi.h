/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/avi.h - Hispa-64, la cámara: grabar vídeo en un
 * archivo .AVI con las imágenes en JPEG («Motion JPEG», MJPG): el formato
 * más sencillo que abren todos los reproductores (VLC, el de Windows,
 * ffmpeg, el Reproductor de Hispa), sin códecs con patentes. Sin sonido.
 * Escrito según la descripción pública del formato (el «AVI RIFF File
 * Reference» de Microsoft): RIFF «AVI », la lista «hdrl» (avih, y un flujo
 * de vídeo: strh y strf), la lista «movi» con un trozo «00dc» por imagen y
 * el índice «idx1». Hasta 2 GB (lo que da el AVI de siempre).
 * Con un ritmo fijo (avi_empieza con «ritmo»), cada imagen va en la casilla
 * de su momento y las casillas sin imagen (la cámara da menos de las que
 * dijo: con poca luz, por ejemplo; o se ha perdido alguna) son trozos
 * vacíos, que para todos los reproductores quieren decir «la de antes
 * sigue»: el vídeo dura lo que duró y no da saltos. */
#ifndef HISPA_CAMARA_AVI_H
#define HISPA_CAMARA_AVI_H
#include <stdint.h>
#include <stdio.h>

#define AVI_TOPE 1900000000u        /* de aquí no se pasa (el RIFF mide con 32 bits) */
#define AVI_SACO (1u << 20)         /* se escribe a trozos de 1 MB */

struct avi {
    FILE *f;
    uint32_t ancho, alto, tramas, mayor;    /* (tramas: las casillas, con imagen o sin ella) */
    uint32_t con_imagen;            /* las que llevan imagen */
    uint32_t ritmo;                 /* imágenes por cada 1.000 s, fijo (0: el que salga de lo que dure) */
    char *saco;
    uint32_t *indice;               /* por imagen: dónde (desde «movi») y cuánto */
    uint32_t cabe;
    uint64_t escrito;               /* lo que mide el archivo */
    int mal;
};

/* Empieza el archivo. «ritmo»: imágenes por cada 1.000 segundos (30000: 30
 * por segundo), o 0 para que salga de lo que dure (avi_acaba). 0 bien; -1 si
 * no se puede crear o escribir. */
int avi_empieza(struct avi *a, const char *ruta, uint32_t ancho, uint32_t alto, uint32_t ritmo);
/* Una imagen JPEG entera, o (n = 0) una casilla vacía: sigue la de antes.
 * 0 bien; -1 no se puede escribir (el disco lleno); -2 el archivo ha llegado
 * a su tope (hay que acabarlo). */
int avi_trama(struct avi *a, const uint8_t *jpg, uint32_t n);
/* Acaba: el índice y las cabeceras, con lo que ha durado (en microsegundos:
 * de ahí sale el ritmo, si no era fijo). 0 bien; -1 si algo no se ha podido
 * escribir. */
int avi_acaba(struct avi *a, uint64_t dura_us);
#endif
