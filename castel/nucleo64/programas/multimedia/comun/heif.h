/* heif.h - Hispa-64, multimedia: las fotos HEIC/HEIF (las de los móviles):
 * el contenedor (ISO/IEC 23008-12: las cajas meta, iinf, iloc, iprp, iref,
 * idat), nuestro, y el HEVC de cada trozo con libde265. Sabe de la imagen
 * principal sola o hecha de trozos («grid», como las de los iPhone), de la
 * transparencia (la imagen auxiliar «alpha»), de girar y voltear (irot e
 * imir, que se devuelven como la orientación de EXIF), de los colores
 * (colr nclx, o lo que diga el HEVC) y del bloque EXIF. Los trozos se
 * descodifican a la vez en varios hilos.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef MM_HEIF_H
#define MM_HEIF_H
#include <stdint.h>
#include "imagenes.h"

/* ¿es HEIF (ftyp con heic, heix, mif1...)? 1 HEIC; 2 AVIF (avif, avis, o
 * HEIF con la imagen principal en AV1: que la lea libavif); 0 no */
int heif_clase(const uint8_t *d, uint32_t n);

/* lee la imagen principal (un cuadro) en im; 0 si va bien, -1 con el porqué */
int heif_lee(const uint8_t *d, uint32_t n, mm_imagen *im, char *err, int cabe);

/* la orientación de EXIF (1 a 8) que es girar «angulo» x 90 grados al revés
 * de las agujas del reloj y luego voltear (imir: «eje» 0 arriba y abajo, 1
 * izquierda y derecha; -1 sin voltear); con «primero_voltea», al revés */
int heif_orientacion(int angulo, int eje, int primero_voltea);

#endif
