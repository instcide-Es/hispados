/* wav.c - (SONIDO) la cabecera de un .WAV: dónde empiezan las muestras, su
 * frecuencia, canales, bits y largo. Lo usan la llamada 194 (voz_archivo y
 * voz_memoria, en mezcla.c) y los sonidos del sistema (servicio.c). Va
 * aparte, sin nada más de SONIDO.BIN, para poder probarlo en el anfitrión
 * (prueba_wav.c): todo lo que lee lo dice el fichero de un programa.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sonido.h"

u32 wav_cabecera(const u8 *d, u32 n, u32 *hz, u32 *canales, u32 *bits, u32 *largo)
{
	u32 k = 12, fmt = 0;

	if (n < 44 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4))
		return 0;
	*hz = *canales = *bits = 0;
	while (k + 8 <= n) {
		u32 t = d[k + 4] | d[k + 5] << 8 | d[k + 6] << 16 | (u32)d[k + 7] << 24;

		if (!memcmp(d + k, "fmt ", 4) && k + 24 <= n) {
			fmt = d[k + 8] | d[k + 9] << 8;
			*canales = d[k + 10] | d[k + 11] << 8;
			*hz = d[k + 12] | d[k + 13] << 8 | d[k + 14] << 16;
			*bits = d[k + 22] | d[k + 23] << 8;
		} else if (!memcmp(d + k, "data", 4)) {
			if ((fmt != 1 && fmt != 0xFFFE) || (*canales != 1 && *canales != 2) || (*bits != 8 && *bits != 16) ||
			    *hz < 4000 || *hz > 96000)
				return 0;
			*largo = t;
			return k + 8;
		}
		/* (AUDITORÍA 0.8.29, AP2-4) t lo dice el fichero (32 bits): con FFFFFFF8h, «8 + t» daba 0 y k no
		 * avanzaba (SONIDO.BIN colgado, y con él el sonido de todo el sistema); con FFFFFFF0h volvía atrás.
		 * Un trozo que no cabe en lo que queda no deja nada detrás que leer: no es un .WAV que sirva. Así
		 * k + 8 + t <= n y k siempre avanza (al menos 8) sin dar la vuelta */
		if (t > n - k - 8)
			return 0;
		k += 8 + t + (t & 1);
	}
	return 0;
}
