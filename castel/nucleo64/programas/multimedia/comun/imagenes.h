/* imagenes.h - Hispa-64, multimedia: leer y escribir las imágenes de hoy,
 * lo común del Mirador, de Pintura y de las carátulas del Reproductor.
 *
 *   leer: JPEG, PNG, GIF (también los animados), BMP, TGA, PSD, PNM (con
 *         stb_image), WebP (también los animados; libwebp), AVIF (también
 *         las secuencias; libavif con dav1d) y HEIC/HEIF (las fotos de los
 *         móviles; heif.c, nuestro, con libde265 para el HEVC);
 *   escribir: PNG, JPEG (stb_image_write) y WebP (libwebp, con o sin pérdida).
 *
 * Los puntos, 0xAARRGGBB (A = 255 opaco), fila a fila, sin huecos. La
 * orientación de la foto (la de EXIF, o la de «irot» e «imir» en HEIF) NO
 * se aplica al leer: va en «orientacion» (1 a 8, como EXIF) y la aplica
 * quien enseña la imagen (mm_orienta). Los datos EXIF, crudos (el bloque
 * «Exif\0\0» + TIFF, o el TIFF solo), en «exif»: los lee exif.h.
 * Sin estado global: se puede usar desde varios hilos.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef MM_IMAGENES_H
#define MM_IMAGENES_H
#include <stdint.h>

#define MM_MAX_LADO 16384
#define MM_MAX_PUNTOS (64u * 1024 * 1024)	/* de todos los cuadros juntos */

enum { MM_NADA, MM_JPEG, MM_PNG, MM_GIF, MM_BMP, MM_WEBP, MM_AVIF, MM_HEIC, MM_TGA, MM_PSD, MM_PNM, MM_ICO };

typedef struct {
	int an, al;		/* lo que mide (sin girar) */
	int n;			/* cuántos cuadros (1, o los de la animación) */
	uint32_t **cuadro;	/* n cuadros enteros de an x al (ya compuestos) */
	int *ms;		/* lo que dura cada uno (milésimas; 0 si no es animada) */
	int bucles;		/* las vueltas de la animación (0: sin fin) */
	int formato;		/* MM_* */
	int orientacion;	/* 1 a 8 (EXIF); 1 si no se dice */
	int alfa;		/* 1 si algo no es opaco */
	int bits;		/* por canal en el archivo (8, 10, 12, 16) */
	uint8_t *exif;		/* el bloque EXIF (o NULL) */
	uint32_t n_exif;
} mm_imagen;

/* el formato por los primeros octetos (MM_NADA si no se sabe) */
int mm_formato(const uint8_t *d, uint32_t n);
const char *mm_nombre(int formato);		/* «JPEG», «WebP»... */
/* ¿parece una imagen por la extensión? (.jpg, .heic...; para las galerías) */
int mm_extension(const char *nombre);

/* leer de la memoria: 0 si va bien; si no, -1 y el porqué (en español) en
 * «err». Con «solo_primero», solo el primer cuadro (las miniaturas). Con
 * «max_lado» > 0, si el formato lo sabe hacer barato (JPEG: a 1/2, 1/4,
 * 1/8 al descomprimir), puede dar una imagen más pequeña pero no menor que
 * max_lado por su lado mayor (para las miniaturas: rápido). */
int mm_lee(const uint8_t *d, uint32_t n, mm_imagen *im, int solo_primero, int max_lado, char *err, int cabe);
void mm_suelta(mm_imagen *im);

/* la orientación de EXIF aplicada: una imagen nueva (malloc) y lo que mide
 * ya girada en *an2 y *al2 (de 5 a 8, an y al se cambian) */
uint32_t *mm_orienta(const uint32_t *px, int an, int al, int orientacion, int *an2, int *al2);

/* escribir (malloc en *sal, el largo en *n). calidad 1-100 (JPEG y WebP);
 * en WebP, 101 = sin pérdida. 0 si va bien */
int mm_png(const uint32_t *px, int an, int al, uint8_t **sal, uint32_t *n);
int mm_jpeg(const uint32_t *px, int an, int al, int calidad, uint8_t **sal, uint32_t *n);
int mm_webp(const uint32_t *px, int an, int al, int calidad, uint8_t **sal, uint32_t *n);

/* reducir con la media de los puntos (caja; con alfa premultiplicado), a
 * dan x dal: para las miniaturas y el zoom de alejar. malloc */
uint32_t *mm_reduce(const uint32_t *px, int an, int al, int dan, int dal);

#endif
