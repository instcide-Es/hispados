/* sdpura.c - lo de la tarjeta SD que no toca el hierro (etapa 2): los campos
 * del CSD y del CID, el tamaño, el divisor del reloj y el estado R1. Sale de
 * la «SD Specifications Part 1: Physical Layer Simplified Specification»
 * (apartados 4.10 y 5) y de la «SD Host Controller Simplified Specification»
 * (el registro de reloj). Se compila igual en el anfitrión
 * (pruebas_anfitrion.c), con ASan.
 *
 * Lo que viene de la tarjeta se trata como hostil: un CSD sin sentido da
 * tamaño 0 (y la tarjeta no se usa), el nombre del CID se filtra.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sd.h"

/* el bit n (8..127) del registro de 128 bits, con el bit 8 en el bit 0 de r[0] */
static u32 bit(const u32 r[4], int n)
{
	if (n < 8 || n > 127)
		return 0;
	int k = n - 8;
	return (r[k / 32] >> (k % 32)) & 1u;
}

u32 sd_campo(const u32 r[4], int hi, int lo)
{
	u32 v = 0;
	if (hi < lo || hi - lo > 31)
		return 0;
	for (int i = hi; i >= lo; i--)
		v = (v << 1) | bit(r, i);
	return v;
}

u64 sd_csd_sectores(const u32 r[4], int *estructura)
{
	u32 e = sd_campo(r, 127, 126);
	if (estructura)
		*estructura = (int)e;
	if (e == 0) {			/* CSD 1.0: SDSC */
		u32 bl = sd_campo(r, 83, 80);		/* READ_BL_LEN: 9, 10 u 11 */
		u32 cs = sd_campo(r, 73, 62);		/* C_SIZE, 12 bits */
		u32 mu = sd_campo(r, 49, 47);		/* C_SIZE_MULT, 3 bits */
		if (bl < 9 || bl > 11)
			return 0;
		u64 octetos = (u64)(cs + 1) << (mu + 2 + bl);
		return octetos / SD_SECTOR;	/* como mucho 4 GiB / 512 */
	}
	if (e == 1) {			/* CSD 2.0: SDHC y SDXC */
		u32 cs = sd_campo(r, 69, 48);		/* C_SIZE, 22 bits */
		if (cs == 0)
			return 0;
		return (u64)(cs + 1) * 1024;	/* (C_SIZE + 1) x 512 KiB */
	}
	return 0;			/* 2 (SDUC) y 3: no se saben */
}

static char letra(u32 c)
{
	return c >= 0x20 && c < 0x7F ? (char)c : '?';
}

void sd_cid_texto(const u32 r[4], char *b, int n)
{
	char oem[3], nom[6];
	oem[0] = letra(sd_campo(r, 119, 112));
	oem[1] = letra(sd_campo(r, 111, 104));
	oem[2] = 0;
	for (int i = 0; i < 5; i++)
		nom[i] = letra(sd_campo(r, 103 - 8 * i, 96 - 8 * i));
	nom[5] = 0;
	u32 prv = sd_campo(r, 63, 56);
	u32 anio = 2000 + sd_campo(r, 19, 12), mes = sd_campo(r, 11, 8);
	formato(b, n, "0x%02x %s %s rev %u.%u (%u/%02u)", sd_campo(r, 127, 120), oem, nom,
		prv >> 4, prv & 15, anio, mes);
}

u32 sd_divisor(u32 base_hz, u32 quiero_hz, int v3, u32 *real_hz)
{
	u32 campo, real;
	if (!quiero_hz)
		quiero_hz = 1;
	if (v3) {
		u32 n = 0;
		if (base_hz > quiero_hz) {
			u64 dos = 2ull * quiero_hz;
			n = (u32)((base_hz + dos - 1) / dos);
			if (n > 1023)
				n = 1023;
		}
		real = n ? base_hz / (2 * n) : base_hz;
		campo = ((n & 0xFF) << 8) | (((n >> 8) & 3) << 6);
	} else {
		u32 d = 1;
		while (d < 256 && base_hz / d > quiero_hz)
			d <<= 1;
		real = base_hz / d;
		campo = (d >> 1) << 8;
	}
	if (real_hz)
		*real_hz = real;
	return campo;
}

const char *sd_r1_error(u32 r1)
{
	static const struct { u32 b; const char *t; } e[] = {
		{ 1u << 31, "dirección fuera de la tarjeta (OUT_OF_RANGE)" },
		{ 1u << 30, "dirección mal alineada (ADDRESS_ERROR)" },
		{ 1u << 29, "tamaño de bloque no admitido (BLOCK_LEN_ERROR)" },
		{ 1u << 26, "la tarjeta está protegida contra escritura (WP_VIOLATION)" },
		{ 1u << 25, "la tarjeta está bloqueada con contraseña (CARD_IS_LOCKED)" },
		{ 1u << 24, "fallo al bloquear o desbloquear (LOCK_UNLOCK_FAILED)" },
		{ 1u << 23, "la tarjeta recibió la orden con la suma mal (COM_CRC_ERROR)" },
		{ 1u << 22, "orden no admitida en ese estado (ILLEGAL_COMMAND)" },
		{ 1u << 21, "fallo interno de corrección (CARD_ECC_FAILED)" },
		{ 1u << 20, "fallo interno de la tarjeta (CC_ERROR)" },
		{ 1u << 19, "error general (ERROR)" },
		{ 1u << 16, "CSD_OVERWRITE" },
	};
	for (unsigned i = 0; i < sizeof e / sizeof e[0]; i++)
		if (r1 & e[i].b)
			return e[i].t;
	return 0;
}

const char *sd_r1_estado(u32 r1)
{
	static const char *const n[] = { "idle", "ready", "ident", "stby", "tran", "data", "rcv", "prg", "dis" };
	u32 e = (r1 >> 9) & 15;
	return e < 9 ? n[e] : "?";
}
