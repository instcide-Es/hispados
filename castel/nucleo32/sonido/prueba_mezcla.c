/* prueba_mezcla.c - (AUDITORÍA 0.8.29, aparatos 2) la prueba de las voces de
 * mezcla.c en el anfitrión: un programa que pide .WAV sin parar por la llamada
 * 194 no se queda con las 16 voces (antes, sí: los canales de los demás
 * programas, y los sonidos del sistema, se quedaban mudos). mezcla.c entero,
 * con lo poco del servicio que usa imitado aquí (el «sc» de los archivos).
 * Las direcciones van a sc() en 32 bits, como en Hispa-Pentium: por eso se
 * enlaza sin PIE (lo estático, por debajo de 4 GB).
 *   gcc -no-pie -fno-pie -DSONIDO_ANFITRION -Ianfitrion -I. prueba_mezcla.c wav.c -o p && ./p
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sonido.h"
#include <stdint.h>
#define SC_ABRIR 7
#define SC_LEER 8
#define SC_CERRAR 9
#define ES_ERROR(r) ((u32)(r) >= 0xFFFFFFE0u)
u32 sc(u32 n, u32 a, u32 b, u32 c);
#include "mezcla.c"

u32 hz_salida = 48000;
u32 divide64(u64 n, u32 d) { return (u32)(n / d); }

/* un archivo: un .WAV de 8 bits, mono, a 11.025 Hz, de 4000 muestras */
static u8 wav[44 + 4000];
static int abiertos;
static void pon32(u8 *p, u32 v) { p[0] = v, p[1] = v >> 8, p[2] = v >> 16, p[3] = v >> 24; }

u32 sc(u32 n, u32 a, u32 b, u32 c)
{
	if (n == SC_ABRIR)
		return ++abiertos + 10;
	if (n == SC_LEER) {
		u32 k = c < sizeof wav ? c : sizeof wav;
		memcpy((void *)(uintptr_t)b, wav, k);	/* (estático: por debajo de 4 GB) */
		return k;
	}
	if (n == SC_CERRAR)
		return 0;
	return 0xFFFFFFFF;
}

static int bien, mal;
static void mira(const char *q, int c)
{
	printf("  %s %s\n", c ? "OK" : "FAIL", q);
	if (c) bien++; else mal++;
}

int main(void)
{
	static struct para_servicio p;
	static u8 buf[64];
	int i, n = 0, otro = 0, canal = 0;

	memcpy(wav, "RIFF", 4), pon32(wav + 4, sizeof wav - 8), memcpy(wav + 8, "WAVEfmt ", 8), pon32(wav + 16, 16);
	wav[20] = 1, wav[22] = 1, pon32(wav + 24, 11025), pon32(wav + 28, 11025), wav[32] = 1, wav[34] = 8;
	memcpy(wav + 36, "data", 4), pon32(wav + 40, 4000);
	memset(wav + 44, 128, 4000);
	mezcla_prepara();
	/* el programa 7 pide 20 .WAV seguidos (la 194) */
	for (i = 0; i < 20; i++)
		n += voz_archivo("A:\\X.WAV", 100 + i, 7);
	mira("un programa no se queda con todas las voces: algunas de sus 20 peticiones no van", n < MAX_VOCES);
	mira("y le van unas cuantas (lo de siempre: varios .WAV a la vez)", n >= 2);
	/* otro programa, el 9, también puede tocar el suyo */
	otro = voz_archivo("A:\\Y.WAV", 200, 9);
	mira("otro programa todavía puede tocar un .WAV", otro == 1);
	/* y los sonidos del sistema (voz_memoria, dueño 0) */
	mira("los sonidos del sistema todavía suenan", voz_memoria(wav, sizeof wav, 0, 0, 3, 100) == 1);
	/* los 8 canales del núcleo (programas que tocan con la 190): cada uno, su voz */
	for (i = 0; i < MAX_CANALES; i++) {
		p.canales[i].dueno = 20 + i, p.canales[i].hz = 22050, p.canales[i].canales = 2, p.canales[i].bits = 16, p.canales[i].volumen = 100;
		p.canales[i].en_cola = 1;
	}
	mezcla_canales(&p);
	for (i = 0; i < MAX_VOCES; i++)
		canal += voces[i].clase == V_CANAL;
	mira("los 8 canales del núcleo, cada uno con su voz", canal == MAX_CANALES);
	(void)buf;
	printf("prueba_mezcla: %d bien, %d mal (el programa 7 ha tenido %d voces)\n", bien, mal, n);
	return mal != 0;
}
