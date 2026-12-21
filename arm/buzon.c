/* buzon.c - el buzón (mailbox) de la GPU de la Raspberry Pi: el canal 8, el
 * de las «propiedades» del firmware. Se le manda la dirección de un mensaje
 * con etiquetas (pide esto, pon aquello) y la GPU lo contesta encima.
 *
 * Sin MMU ni cachés (etapa 0) no hay que limpiar la caché: lo que escribe el
 * procesador ya está en la memoria cuando la GPU lo lee. La dirección se da
 * con el alias 0xC0000000 (la memoria vista por la GPU sin su caché L2).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

#define BUZON_BASE   (PERIF_BASE + 0xB880)
#define BUZON_LEE    (BUZON_BASE + 0x00)
#define BUZON_ESTADO (BUZON_BASE + 0x18)
#define BUZON_ESCRIBE (BUZON_BASE + 0x20)
#define LLENO   0x80000000u
#define VACIO   0x40000000u
#define CANAL   8
/* Cuánto se espera a la GPU: POR EL RELOJ, no por vueltas. Hasta la 0.0.4
 * eran 2 000 000 de vueltas leyendo el estado, que en la Pi de verdad con
 * el ARM a 1200 MHz son unas décimas de segundo: de sobra para casi todo,
 * pero NO para SET_POWER_STATE del USB con «esperar» (el firmware tarda en
 * dar la corriente por estable). Se daba por no contestada, el USB no se
 * ponía en marcha y, además, la respuesta que llegaba después se quedaba
 * en el buzón y la leía la llamada siguiente. Ahora: 3 s de reloj, y antes
 * de pedir se tira lo que hubiera quedado sin leer. */
#define TOPE_US 3000000u

/* cómo fue la última llamada (para el diario del USB) */
static int ult_motivo;		/* BUZON_BIEN… */
static u32 ult_codigo, ult_ms, ult_viejas;

static u64 ahora_us(void)
{
	return reloj_cuenta() * 1000000 / reloj_frecuencia();
}

const char *buzon_ultimo(u32 *codigo, u32 *ms)
{
	static const char *const que[] = {
		"contestó bien", "el buzón no admite la petición (lleno)",
		"la GPU NO CONTESTA a tiempo", "la GPU contesta con ERROR",
		"la GPU contesta pero NO a esa etiqueta", "petición mal hecha" };
	if (codigo) *codigo = ult_codigo;
	if (ms) *ms = ult_ms;
	return que[ult_motivo];
}

int buzon_llama(volatile u32 *msg)
{
	u32 dir = (u32)(usize)msg;
	ult_codigo = 0;
	ult_ms = 0;
	if (dir & 15) {
		ult_motivo = 5;
		return 0;
	}
	barrera();
	/* lo que quedara sin leer de una llamada que se dio por perdida */
	for (int i = 0; i < 16 && !(lee32(BUZON_ESTADO) & VACIO); i++) {
		(void)lee32(BUZON_LEE);
		ult_viejas++;
	}
	u64 t0 = ahora_us();
	while (lee32(BUZON_ESTADO) & LLENO)
		if (ahora_us() - t0 > TOPE_US) {
			ult_motivo = 1;
			ult_ms = (u32)((ahora_us() - t0) / 1000);
			return 0;
		}
	escribe32(BUZON_ESCRIBE, (dir | 0xC0000000u) | CANAL);
	for (;;) {
		while (lee32(BUZON_ESTADO) & VACIO)
			if (ahora_us() - t0 > TOPE_US) {
				ult_motivo = 2;
				ult_ms = (u32)((ahora_us() - t0) / 1000);
				return 0;
			}
		u32 r = lee32(BUZON_LEE);
		if ((r & 15) == CANAL && (r & ~15u) == ((dir | 0xC0000000u) & ~15u))
			break;
		if ((r & 15) == CANAL && (r & ~15u & 0x3FFFFFFF) == (dir & ~15u))
			break;		/* alguna GPU contesta sin el alias */
	}
	barrera();
	ult_ms = (u32)((ahora_us() - t0) / 1000);
	ult_codigo = msg[1];
	ult_motivo = msg[1] == 0x80000000u ? 0 : 3;
	return msg[1] == 0x80000000u;
}

/* Una sola etiqueta: datos[] lleva n_ent palabras de entrada y vuelve con
 * n_sal palabras de respuesta. Devuelve las palabras contestadas, o -1. */
int buzon_etiqueta(u32 etiqueta, u32 *datos, int n_ent, int n_sal)
{
	static volatile u32 __attribute__((aligned(16))) m[64];
	int n = n_ent > n_sal ? n_ent : n_sal;
	if (n > 56)
		return -1;
	m[0] = (u32)(6 + n) * 4;
	m[1] = 0;
	m[2] = etiqueta;
	m[3] = (u32)n * 4;
	m[4] = 0;
	for (int i = 0; i < n; i++)
		m[5 + i] = i < n_ent ? datos[i] : 0;
	m[5 + n] = 0;
	if (!buzon_llama(m))
		return -1;
	if (!(m[4] & 0x80000000u)) {	/* contestó, pero no a esta etiqueta */
		ult_motivo = 4;
		ult_codigo = m[4];
		return -1;
	}
	int r = (int)((m[4] & 0x7FFFFFFF) / 4);
	for (int i = 0; i < n_sal; i++)
		datos[i] = m[5 + i];
	return r;
}

/* Las patas del «expansor» de la GPU (128 en adelante): en la Pi 3B el LED
 * de actividad es la 130 (en la 3B+ va a la GPIO 29 y la 130 es el de
 * encendido, que no se toca). */
void buzon_gpio_expansor(u32 pata, u32 estado)
{
	u32 d[2] = { pata, estado };
	buzon_etiqueta(0x00038041, d, 2, 2);
}
