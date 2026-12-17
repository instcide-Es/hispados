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
#define TOPE    2000000		/* vueltas como mucho esperando a la GPU */

int buzon_llama(volatile u32 *msg)
{
	u32 dir = (u32)(usize)msg;
	if (dir & 15)
		return 0;
	barrera();
	int i;
	for (i = 0; i < TOPE && (lee32(BUZON_ESTADO) & LLENO); i++)
		;
	if (i == TOPE)
		return 0;
	escribe32(BUZON_ESCRIBE, (dir | 0xC0000000u) | CANAL);
	for (;;) {
		for (i = 0; i < TOPE && (lee32(BUZON_ESTADO) & VACIO); i++)
			;
		if (i == TOPE)
			return 0;
		u32 r = lee32(BUZON_LEE);
		if ((r & 15) == CANAL && (r & ~15u) == ((dir | 0xC0000000u) & ~15u))
			break;
		if ((r & 15) == CANAL && (r & ~15u & 0x3FFFFFFF) == (dir & ~15u))
			break;		/* alguna GPU contesta sin el alias */
	}
	barrera();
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
	if (!buzon_llama(m) || !(m[4] & 0x80000000u))
		return -1;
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
