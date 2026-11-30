/* car.c - el Reproductor de Hispa-64: las carátulas (y las imágenes de la
 * ventana) a un cuadrado de «lado» puntos: se recorta lo que sobra del
 * centro y se reduce con la media de los puntos (sin escalones). Lee con
 * multimedia/comun/imagenes.h (JPEG, PNG, WebP, AVIF...) si se compila con
 * RP_CON_MM; si no, con la de la oficina (comun/imagen.h: JPEG, PNG, GIF,
 * BMP), que es lo que llevan casi todas las canciones.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdlib.h>
#include <string.h>
#include "so.h"
#include "car.h"
#ifdef RP_CON_MM
#include "imagenes.h"
#else
#include "imagen.h"
#endif

/* el cuadrado del centro de px (an x al) a lado x lado, 0xFFRRGGBB (malloc) */
static u32 *cuadra(const u32 *px, int an, int al, int lado)
{
	int c = an < al ? an : al, x0 = (an - c) / 2, y0 = (al - c) / 2, x, y;
	u32 *d = malloc((size_t)lado * lado * 4);

	if (!d)
		return NULL;
	for (y = 0; y < lado; y++) {
		int sy0 = y0 + (int)((long)y * c / lado), sy1 = y0 + (int)((long)(y + 1) * c / lado);

		if (sy1 <= sy0)
			sy1 = sy0 + 1;
		for (x = 0; x < lado; x++) {
			int sx0 = x0 + (int)((long)x * c / lado), sx1 = x0 + (int)((long)(x + 1) * c / lado), i, j;
			u32 r = 0, g = 0, b = 0, n = 0;

			if (sx1 <= sx0)
				sx1 = sx0 + 1;
			for (j = sy0; j < sy1; j++)
				for (i = sx0; i < sx1; i++) {
					u32 p = px[(size_t)j * an + i], a = p >> 24;

					/* (lo transparente, sobre blanco) */
					r += (((p >> 16) & 255) * a + 255 * (255 - a)) / 255;
					g += (((p >> 8) & 255) * a + 255 * (255 - a)) / 255;
					b += ((p & 255) * a + 255 * (255 - a)) / 255;
					n++;
				}
			d[(size_t)y * lado + x] = 0xFF000000u | (r / n) << 16 | (g / n) << 8 | (b / n);
		}
	}
	return d;
}

u32 *car_lee(const u8 *d, u32 n, int lado)
{
	u32 *r = NULL;

	if (!d || !n || lado < 8)
		return NULL;
#ifdef RP_CON_MM
	{
		mm_imagen im;
		char err[120];

		memset(&im, 0, sizeof im);
		if (mm_lee(d, n, &im, 1, lado, err, sizeof err) == 0 && im.n > 0) {
			int an2 = im.an, al2 = im.al;
			u32 *o = im.orientacion > 1 ? mm_orienta(im.cuadro[0], im.an, im.al, im.orientacion, &an2, &al2) : NULL;

			r = cuadra(o ? o : im.cuadro[0], an2, al2, lado);
			free(o);
		}
		mm_suelta(&im);
	}
#else
	{
		int an, al;
		u32 *px = imagen_lee(d, n, &an, &al);

		if (px) {
			r = cuadra(px, an, al, lado);
			so_suelta(px);
		}
	}
#endif
	return r;
}
