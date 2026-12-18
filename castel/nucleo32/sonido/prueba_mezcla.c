/* prueba_mezcla.c - (AUDITORÍA 0.8.29, aparatos 2) la prueba de las voces de
 * mezcla.c en el anfitrión: un programa que pide .WAV sin parar por la llamada
 * 194 no se queda con las 16 voces (antes, sí: los canales de los demás
 * programas, y los sonidos del sistema, se quedaban mudos). mezcla.c entero,
 * con lo poco del servicio que usa imitado aquí (el «sc» de los archivos).
 * (MEZCLA-80) Y el «hueco al empezar»: un canal que da 25 ms y luego el
 * resto no empieza hasta tener 80 ms (o hasta que su programa espera, o deja
 * de dar), y entonces suena seguido, sin silencios por medio.
 * Las direcciones van a sc() en 32 bits, como en Hispa-Pentium: por eso se
 * enlaza sin PIE (lo estático, por debajo de 4 GB).
 *   gcc -no-pie -fno-pie -DSONIDO_ANFITRION -Ianfitrion -I. prueba_mezcla.c wav.c -o p && ./p
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sonido.h"
#include <stdint.h>
#define SC_ABRIR 7
#define SC_LEER 8
#define SC_CERRAR 9
#define SC_SACAR 199
#define ES_ERROR(r) ((u32)(r) >= 0xFFFFFFE0u)
u32 sc(u32 n, u32 a, u32 b, u32 c);
#include "mezcla.c"

u32 hz_salida = 48000;
u32 divide64(u64 n, u32 d) { return (u32)(n / d); }

/* un archivo: un .WAV de 8 bits, mono, a 11.025 Hz, de 4000 muestras */
static u8 wav[44 + 4000];
static int abiertos;
static void pon32(u8 *p, u32 v) { p[0] = v, p[1] = v >> 8, p[2] = v >> 16, p[3] = v >> 24; }

/* (MEZCLA-80) la cola de un canal del núcleo, de mentira (48.000 Hz, estéreo, 16 bits) */
static u8 cola[256 * 1024];
static u32 cola_lee, cola_escribe;
static void cola_da(u32 ms)
{
	u32 i, n = 48 * ms;
	static u32 fase;

	for (i = 0; i < n; i++, fase++) {
		i16 s = (i16)((fase / 24) % 2 ? 8000 : -8000);	/* (1 kHz, cuadrada) */
		memcpy(cola + cola_escribe, &s, 2);
		memcpy(cola + cola_escribe + 2, &s, 2);
		cola_escribe += 4;
	}
}

u32 sc(u32 n, u32 a, u32 b, u32 c)
{
	if (n == SC_SACAR) {
		u32 k = cola_escribe - cola_lee < c ? cola_escribe - cola_lee : c;
		memcpy((void *)(uintptr_t)b, cola + cola_lee, k);
		cola_lee += k;
		return k;
	}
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
	/* (MEZCLA-80) el hueco al empezar: todo de nuevo, con un canal solo */
	{
		static i16 sal[2 * 48 * 400];
		static struct para_servicio q;
		u32 k, hueco = 0, sonando = 0, mayor = 0, primero = 0xFFFFFFFF;

		memset(voces, 0, sizeof voces);
		memset(&q, 0, sizeof q);
		q.canales[0].dueno = 30, q.canales[0].hz = 48000, q.canales[0].canales = 2, q.canales[0].bits = 16, q.canales[0].volumen = 100;
		/* da 25 ms; el servicio da una vuelta (mezcla 80 ms por delante) */
		cola_da(25);
		q.canales[0].en_cola = cola_escribe - cola_lee;
		mezcla_canales(&q);
		mezcla(sal, 48 * 80);
		for (k = 0; k < 2 * 48 * 80; k++)
			if (sal[k])
				break;
		mira("(MEZCLA-80) un canal con 25 ms aún no suena: espera a tener 80 ms", k == 2 * 48 * 80 && cola_lee == 0);
		/* da el resto (300 ms): ahora sí, y seguido */
		cola_da(300);
		q.canales[0].en_cola = cola_escribe - cola_lee;
		mezcla_canales(&q);
		for (i = 0; i < 4; i++) {
			mezcla(sal + 2 * 48 * 80 * i, 48 * 80);
			q.canales[0].en_cola = cola_escribe - cola_lee;
			mezcla_canales(&q);
		}
		for (k = 0; k < 48 * 320; k++) {
			if (sal[2 * k]) {
				if (primero == 0xFFFFFFFF)
					primero = k;
				sonando++;
				if (hueco > mayor)
					mayor = hueco;
				hueco = 0;
			} else if (primero != 0xFFFFFFFF)
				hueco++;
		}
		printf("  (suena desde la trama %u: %u tramas con sonido; el mayor silencio por medio, %u tramas)\n", primero, sonando, mayor);
		mira("(MEZCLA-80) con sus 80 ms empieza ya y suena los 320 ms seguidos, sin silencios por medio", primero <= 1 && mayor < 48 * 3 && sonando >= 48 * 318);
		/* otro canal da 30 ms y nada más: empieza a las dos vueltas sin crecer */
		memset(voces, 0, sizeof voces);
		cola_lee = cola_escribe = 0;
		cola_da(30);
		q.canales[0].en_cola = cola_escribe - cola_lee;
		mezcla_canales(&q);
		mezcla(sal, 48 * 10);
		k = voces[0].arrancada;
		mezcla_canales(&q);
		mezcla(sal, 48 * 10);
		mezcla_canales(&q);
		mezcla(sal, 48 * 10);
		mira("(MEZCLA-80) un sonido corto (30 ms) que no crece empieza a las dos vueltas", !k && voces[0].arrancada && sal[2 * 48 * 5] != 0);
		/* y si su programa espera (C_ESPERAR: el bit 2), ya */
		memset(voces, 0, sizeof voces);
		cola_lee = cola_escribe = 0;
		cola_da(20);
		q.canales[0].en_cola = cola_escribe - cola_lee;
		q.canales[0].pausa = 4;
		mezcla_canales(&q);
		mezcla(sal, 48 * 10);
		mira("(MEZCLA-80) con su programa en C_ESPERAR, lo que haya suena ya", voces[0].arrancada && sal[2 * 48 * 5] != 0);
		mira("(MEZCLA-80) la voz de un canal saca de la cola a trozos de 512 octetos (lo que queda en la cola es casi todo lo que falta por mezclar)", voces[0].n <= TROZO_CANAL + 4 && cola_lee > 0);
		/* (R-1) con el servicio en reposo, un canal con menos de 80 ms no lo
		 * despierta a mezclar (silencio por delante), pero sí a mirar cada tic */
		memset(voces, 0, sizeof voces);
		cola_lee = cola_escribe = 0;
		q.canales[0].pausa = 0;
		cola_da(25);
		q.canales[0].en_cola = cola_escribe - cola_lee;
		mezcla_canales(&q);
		mira("(MEZCLA-80, R-1) un canal con 25 ms sin empezar: no hay que mezclar (nada de silencio por delante), pero el servicio mira cada tic",
		     !mezcla_activa() && mezcla_por_empezar());
		/* (R-2) el mismo canal: suena, se calla 500 ms y vuelve a trozos de 25 ms */
		cola_da(300);
		q.canales[0].en_cola = cola_escribe - cola_lee;
		mezcla_canales(&q);
		for (i = 0; i < 4; i++) {
			mezcla(sal, 48 * 80);
			q.canales[0].en_cola = cola_escribe - cola_lee;
			mezcla_canales(&q);
		}
		for (i = 0; i < 52; i++) {		/* (500 ms callado: vueltas de 10 ms) */
			mezcla_ms += 10;
			mezcla(sal, 48 * 10);
			q.canales[0].en_cola = cola_escribe - cola_lee;
			mezcla_canales(&q);
		}
		k = voces[0].arrancada;
		cola_da(25);
		q.canales[0].en_cola = cola_escribe - cola_lee;
		mezcla_canales(&q);
		mezcla(sal, 48 * 80);
		{
			u32 z;

			for (z = 0; z < 2 * 48 * 80 && !sal[z]; z++)
				;
			mira("(MEZCLA-80, R-2) callado 500 ms, el canal vuelve a esperar sus 80 ms: con los primeros 25 ms no mezcla (no habrá hueco)",
			     !k && z == 2 * 48 * 80 && !voces[0].arrancada);
		}
		cola_da(300);
		q.canales[0].en_cola = cola_escribe - cola_lee;
		mezcla_canales(&q);
		for (i = 0; i < 4; i++) {
			mezcla(sal + 2 * 48 * 80 * i, 48 * 80);
			q.canales[0].en_cola = cola_escribe - cola_lee;
			mezcla_canales(&q);
		}
		hueco = mayor = sonando = 0;
		primero = 0xFFFFFFFF;
		for (k = 0; k < 48 * 320; k++) {
			if (sal[2 * k]) {
				if (primero == 0xFFFFFFFF)
					primero = k;
				sonando++;
				if (hueco > mayor)
					mayor = hueco;
				hueco = 0;
			} else if (primero != 0xFFFFFFFF)
				hueco++;
		}
		mira("(MEZCLA-80, R-2) y el segundo sonido del mismo canal suena seguido desde el principio, sin hueco", primero <= 1 && mayor < 48 * 3 && sonando >= 48 * 318);
		/* (Claude 1, DirectSound) un sonido seguido que se queda corto un
		 * momento (40 ms sin nada): sigue en cuanto llega más, sin esperar otra
		 * vez sus 80 ms (antes, a las 3 vueltas, un corte de 80 ms de más) */
		cola_da(300);
		q.canales[0].en_cola = cola_escribe - cola_lee;
		for (i = 0; i < 40; i++) {		/* (hasta vaciarse: 400 ms en vueltas de 10) */
			mezcla_ms += 10;
			mezcla(sal, 48 * 10);
			q.canales[0].en_cola = cola_escribe - cola_lee;
			mezcla_canales(&q);
		}
		for (i = 0; i < 4; i++) {		/* (40 ms sin nada) */
			mezcla_ms += 10;
			mezcla(sal, 48 * 10);
			q.canales[0].en_cola = cola_escribe - cola_lee;
			mezcla_canales(&q);
		}
		k = voces[0].arrancada;
		cola_da(25);
		q.canales[0].en_cola = cola_escribe - cola_lee;
		mezcla_ms += 10;
		mezcla_canales(&q);
		mezcla(sal, 48 * 10);
		mira("(MEZCLA-80) un sonido seguido que se queda corto 40 ms sigue en cuanto llega más (sin esperar otra vez sus 80 ms: ningún corte de más)",
		     k && voces[0].arrancada && sal[0] != 0 && sal[2 * 48 * 5] != 0);
	}
	printf("prueba_mezcla: %d bien, %d mal (el programa 7 ha tenido %d voces)\n", bien, mal, n);
	return mal != 0;
}
