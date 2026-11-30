/* formatos_hoy.c - Pintura 64 (con OFI_HOY): los formatos de hoy con la
 * biblioteca de las imágenes de Hispa-64 (castel/nucleo64/programas/
 * multimedia/comun/imagenes.h, la misma del Mirador): leer WebP (el primer
 * cuadro si es animada), AVIF y HEIC (las fotos de los móviles, ya
 * giradas como dice su EXIF), y escribir WebP con pérdida (con su calidad)
 * o sin pérdida (FI_SIN_PERDIDA). Lo leído se copia a la memoria de
 * so_pide (la de las láminas).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdlib.h>
#include <string.h>
#include "so.h"
#include "texto.h"
#include "formatos.h"
#include "imagenes.h"

int fh_por_contenido(const u8 *d, u32 n)
{
	switch (mm_formato(d, n)) {
	case MM_WEBP:
		return FI_WEBP;
	case MM_AVIF:
		return FI_AVIF;
	case MM_HEIC:
		return FI_HEIC;
	}
	return FI_NADA;
}

u32 *fh_lee(int f, const u8 *d, u32 n, int *an, int *al, char *err, u32 cabe)
{
	mm_imagen im;
	char e[200];
	u32 *girada, *px;
	int a, b;

	(void)f;
	memset(&im, 0, sizeof im);
	if (mm_lee(d, n, &im, 1, 0, e, sizeof e)) {
		fmt(err, cabe, "%s", e[0] ? e : "no se puede leer la imagen");
		return NULL;
	}
	girada = mm_orienta(im.cuadro[0], im.an, im.al, im.orientacion, &a, &b);
	mm_suelta(&im);
	if (!girada) {
		fmt(err, cabe, "no hay memoria para la imagen");
		return NULL;
	}
	if (a > FI_MAX_LADO || b > FI_MAX_LADO || (u64)a * (u64)b > FI_MAX_PUNTOS) {
		free(girada);
		fmt(err, cabe, "la imagen mide %d x %d: Pintura llega hasta %d x %d", a, b, FI_MAX_LADO, FI_MAX_LADO);
		return NULL;
	}
	px = so_pide((size_t)a * (size_t)b * 4);
	if (!px) {
		free(girada);
		fmt(err, cabe, "no hay memoria para una imagen de %d x %d", a, b);
		return NULL;
	}
	memcpy(px, girada, (size_t)a * (size_t)b * 4);
	free(girada);
	*an = a;
	*al = b;
	return px;
}

int fh_webp(bufer *b, const u32 *px, int an, int al, int calidad)
{
	u8 *d = NULL;
	u32 n = 0;

	if (calidad < 1)
		calidad = 90;
	if (calidad > FI_SIN_PERDIDA)
		calidad = FI_SIN_PERDIDA;
	if (mm_webp(px, an, al, calidad, &d, &n) || !d)
		return -1;
	buf_pon(b, d, n);
	free(d);
	return 0;
}
