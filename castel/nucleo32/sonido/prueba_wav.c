/* prueba_wav.c - (AUDITORÍA 0.8.29, AP2-4) la prueba de wav_cabecera (wav.c)
 * en el anfitrión, con ASan y UBSan: los .WAV buenos se leen como siempre y
 * los largos de trozo que da el fichero (cualquier programa llega con un
 * fichero suyo por la llamada 194) no cuelgan SONIDO.BIN. Antes, un trozo
 * con largo FFFFFFF8h dejaba «k» quieto (8 + t daba 0) y el bucle no acababa
 * nunca; con FFFFFFF0h volvía 8 octetos atrás, al «fmt », y de ahí otra vez
 * adelante. Cada caso con su alarma: si no vuelve en 2 s, FALLA y se acaba.
 *   gcc -DSONIDO_ANFITRION -Ianfitrion -I. prueba_wav.c wav.c -o p && ./p
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sonido.h"
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

static int bien, mal;
static const char *caso;

static void cuelga(int s)
{
	(void)s;
	printf("  FAIL %s: wav_cabecera no vuelve (bucle sin fin)\n", caso);
	printf("prueba_wav: %d bien, %d mal (colgada)\n", bien, mal + 1);
	fflush(stdout);
	_exit(1);
}

static void mira(const char *q, int c)
{
	printf("  %s %s\n", c ? "OK" : "FAIL", q);
	if (c) bien++; else mal++;
}

static u32 pon32(u8 *p, u32 v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; return 4; }

/* un .WAV: RIFF/WAVE, «fmt » de 16, un trozo de relleno (nombre y largo dados, con «relleno» octetos
 * de verdad detrás) y «data» de «datos» octetos; devuelve lo escrito */
static u32 hazwav(u8 *d, const char *otro, u32 otro_t, u32 relleno, u32 datos)
{
	u32 k = 0;

	memcpy(d, "RIFF", 4); k = 4;
	k += pon32(d + k, 0);
	memcpy(d + k, "WAVEfmt ", 8); k += 8;
	k += pon32(d + k, 16);
	d[k++] = 1; d[k++] = 0;			/* PCM */
	d[k++] = 2; d[k++] = 0;			/* estéreo */
	k += pon32(d + k, 22050);
	k += pon32(d + k, 22050 * 4);
	d[k++] = 4; d[k++] = 0;
	d[k++] = 16; d[k++] = 0;
	if (otro) {
		memcpy(d + k, otro, 4); k += 4;
		k += pon32(d + k, otro_t);
		memset(d + k, 'x', relleno); k += relleno;
	}
	memcpy(d + k, "data", 4); k += 4;
	k += pon32(d + k, datos);
	memset(d + k, 0, datos); k += datos;
	pon32(d + 4, k - 8);
	return k;
}

static u32 prueba(const char *q, const u8 *d, u32 n, u32 *largo)
{
	u32 hz = 0, can = 0, bits = 0, r;

	caso = q;
	alarm(2);
	r = wav_cabecera(d, n, &hz, &can, &bits, largo);
	alarm(0);
	return r;
}

int main(void)
{
	static u8 d[8192];
	u32 n, r, largo;
	static const u32 malos[] = { 0xFFFFFFF8u, 0xFFFFFFF7u, 0xFFFFFFF0u, 0xFFFFFFE0u, 0x80000000u, 0xFFFFFFFFu, 5000 };
	unsigned i;
	char q[120];

	signal(SIGALRM, cuelga);
	n = hazwav(d, 0, 0, 0, 400);
	r = prueba("un .WAV sencillo", d, n, &largo);
	mira("un .WAV sencillo: las muestras en el octeto 44 y 400 de largo", r == 44 && largo == 400);
	n = hazwav(d, "LIST", 7, 8, 100);
	r = prueba("un trozo LIST de largo impar (con su octeto de relleno)", d, n, &largo);
	mira("un trozo LIST de largo impar (con su octeto de relleno) se salta bien", r == 60 && largo == 100);
	n = hazwav(d, 0, 0, 0, 100);
	pon32(d + 40, 100000);
	r = prueba("data más largo que lo leído", d, n, &largo);
	mira("un «data» más largo que lo leído vale (el que llama lo recorta)", r == 44 && largo == 100000);
	for (i = 0; i < sizeof malos / sizeof malos[0]; i++) {
		n = hazwav(d, "junk", malos[i], 8, 100);
		snprintf(q, sizeof q, "un trozo «junk» con largo %08Xh (más que lo que queda)", malos[i]);
		r = prueba(q, d, n, &largo);
		mira(q, r == 0);
	}
	n = hazwav(d, "junk", 8, 8, 100);
	r = prueba("un trozo «junk» justo hasta «data»", d, n, &largo);
	mira("un trozo «junk» justo hasta «data»", r == 60 && largo == 100);
	/* el último trozo acaba justo en el final y no hay «data»: nada */
	n = hazwav(d, "junk", 9, 9, 0) - 8;
	r = prueba("sin «data» y el último trozo, impar, hasta el final", d, n, &largo);
	mira("sin «data» y el último trozo, impar, hasta el final: nada", r == 0);
	printf("prueba_wav: %d bien, %d mal\n", bien, mal);
	return mal != 0;
}
