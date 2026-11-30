/* exif.h - Hispa-64, multimedia: los datos EXIF de una foto (la cámara, la
 * fecha, la exposición, el GPS...), leídos del bloque que da mm_lee
 * (imagenes.h): «Exif\0\0» + TIFF, o el TIFF solo. Sin memoria nueva: todo
 * en la estructura. Lo que no está queda a 0 o vacío.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef MM_EXIF_H
#define MM_EXIF_H
#include <stdint.h>

typedef struct {
	int hay;			/* 1 si se ha leído algo */
	int orientacion;		/* 1 a 8 (0 si no lo dice) */
	char marca[48], modelo[64], objetivo[80], programa[64];
	char fecha[24];			/* «2026:11:30 18:05:12», la de la foto (DateTimeOriginal) o la del archivo */
	int exp_num, exp_den;		/* la exposición: 1/250 */
	int f_num, f_den;		/* el número f: 18/10 = f/1,8 */
	int iso;
	int focal_num, focal_den;	/* mm */
	int focal35;			/* equivalente en 35 mm (0 si no) */
	int flash;			/* -1 no lo dice; 0 no saltó; 1 saltó */
	int an, al;			/* lo que dice la cámara (PixelXDimension) */
	int gps;			/* 1 si hay latitud y longitud */
	double lat, lon, alt;		/* grados (negativos al S y al O), metros */
} mm_exif;

/* lee el bloque; 0 si va bien (aunque no lleve nada útil), -1 si no es EXIF */
int mm_exif_lee(const uint8_t *d, uint32_t n, mm_exif *e);

/* las líneas para enseñar («Cámara: Apple iPhone 15», «Exposición: 1/120 s,
 * f/1,8, ISO 64»...), separadas por «\n», en español y con la coma decimal.
 * Da cuántas líneas */
int mm_exif_texto(const mm_exif *e, char *d, int cabe);

#endif
