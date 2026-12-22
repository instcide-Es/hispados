/* registro.h - SMB.BIN: el registro del servicio (RED REGISTRO), con el dueño
 * de cada línea. Aparte de servicio.c para poder probarlo en Linux
 * (pruebas/vectores.c) con dos usuarios.
 *
 * (SM-15, SM-18) Cada línea lleva delante ocho letras con su dueño: el
 * usuario del pedido que se atendía al apuntarla (su número ENTERO, los 32
 * bits que da el núcleo, en hexadecimal: dos usuarios no comparten líneas),
 * o «--------» si no se atendía ninguno (buscar en la red, el arranque).
 * reg_da da a cada usuario sus líneas y las de todos; al sistema (uid 0),
 * todas: las rutas, los equipos y las letras de un usuario no los ve otro.
 * Cuentas: una línea ocupa N_DUENO + n + 2 con n <= MAX_LINEA_REG; antes de
 * escribirla se hace sitio (se tira la mitad vieja, hasta un fin de línea):
 * registro_largo + N_DUENO + MAX_LINEA_REG + 2 <= CABE_REG siempre.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_SMB_REGISTRO_H
#define HISPA_SMB_REGISTRO_H
#include "cripto.h"

void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
int memcmp(const void *, const void *, size_t);

#define N_DUENO 8
#define CABE_REG 6000
#define MAX_LINEA_REG 399
#define DE_TODOS 0xFFFFFFFFu
_Static_assert(CABE_REG / 2 + N_DUENO + MAX_LINEA_REG + 2 <= CABE_REG, "tras tirar la mitad vieja, la línea más larga cabe");
static u8 registro[CABE_REG];
static u32 registro_largo;

static void dueno_de(u8 d[N_DUENO], u32 uid)
{
	int i;

	for (i = 0; i < N_DUENO; i++)
		d[i] = uid == DE_TODOS ? '-' : (u8)"0123456789ABCDEF"[(uid >> (28 - 4 * i)) & 15];
}

/* apunta la línea l (n letras, sin saltos dentro) de ese usuario (DE_TODOS: de nadie) */
static void reg_pon(u32 uid, const char *l, u32 n)
{
	if (n > MAX_LINEA_REG)
		n = MAX_LINEA_REG;
	if (registro_largo + N_DUENO + n + 2 > CABE_REG) {
		/* se tira la mitad vieja, y lo que quede de la línea partida */
		u32 q = CABE_REG / 2;
		while (q < registro_largo && registro[q - 1] != '\n')
			q++;
		memmove(registro, registro + q, registro_largo - q);
		registro_largo -= q;
	}
	dueno_de(registro + registro_largo, uid);
	registro_largo += N_DUENO;
	memcpy(registro + registro_largo, l, n);
	registro_largo += n;
	registro[registro_largo++] = '\r';
	registro[registro_largo++] = '\n';
}

/* las líneas de ese usuario y las de todos (al sistema, uid 0, todas), sin
 * las letras del dueño, en resp (caben «cabe»); si no caben, las últimas:
 * primero se cuenta, luego se copia desde donde quepan. Da cuántos octetos */
static u32 reg_da(u32 uid, u8 *resp, u32 cabe)
{
	u32 q, total = 0, salta, n = 0;
	u8 yo[N_DUENO];
	int pasada;

	dueno_de(yo, uid);
	for (pasada = 0; pasada < 2; pasada++) {
		salta = total > cabe ? total - cabe : 0;
		total = 0;
		for (q = 0; q + N_DUENO <= registro_largo;) {
			u32 e = q + N_DUENO, k;
			int mio = uid == 0 || registro[q] == '-' || !memcmp(registro + q, yo, N_DUENO);
			while (e < registro_largo && registro[e] != '\n')
				e++;
			if (e < registro_largo)
				e++;		/* (con su fin de línea) */
			if (mio)
				for (k = q + N_DUENO; k < e; k++, total++)
					if (pasada && total >= salta && n < cabe)
						resp[n++] = registro[k];
			q = e;
		}
	}
	return n;
}
#endif
