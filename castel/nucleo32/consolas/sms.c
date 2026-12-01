/* sms.c - (CONSOLAS) Hispa-System: la consola entera (consola_sms, de
 * consola.h) alrededor del Z80 (z80.c) y del SN76489 (psg.c). Traducido a C
 * de programas/hispasms/vdp.inc, mapas.inc y datos.inc (Hispa-386), con el
 * mismo comportamiento. Escrito, como aquellos, desde la documentación
 * pública del hardware:
 * - el VDP (315-5124 y 315-5246, el TMS9918 con un modo más, el «modo 4»):
 *   16 KB de memoria de imagen; un fondo de 32x28 dibujos de 8x8 con 16
 *   colores, dos paletas, espejos y prioridad, desplazamiento horizontal
 *   (las dos filas de arriba pueden quedar fijas) y vertical (las ocho
 *   columnas de la derecha pueden quedar fijas); 64 objetos de 8x8 u 8x16
 *   (o al doble), ocho por línea, con la bandera de «más de ocho» y la de
 *   choque; la paleta de 32 colores de 6 bits; la interrupción de cuadro y
 *   la de línea; y los modos del TMS9918 (gráfico I y II, texto y
 *   multicolor, con sus 32 objetos y su paleta fija);
 * - los puertos: 3Eh y 3Fh (memoria y patillas de los mandos), 7Eh y 7Fh
 *   (los contadores de línea y de punto; 7Fh también el sonido), BEh y BFh
 *   (el VDP), DCh y DDh (los mandos). El botón de pausa da una NMI;
 * - los cartuchos: el mapeador de Sega (FFFDh-FFFFh los bancos de 16 KB de
 *   0000h, 4000h y 8000h, el primer KB siempre del banco 0; FFFCh la RAM del
 *   cartucho en 8000h) y el de Codemasters (el banco se escribe en 0000h,
 *   4000h u 8000h; sus juegos llevan en 7FE0h una cabecera con una suma y su
 *   contraria); la cabecera de 512 octetos de las copiadoras se salta.
 * Se dibuja por líneas: cada línea se pinta de una vez al empezarla, con lo
 * que hay en ese momento, y luego corre el procesador sus 228 ciclos.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "z80.h"
#include "psg.h"
#include "sms.h"

#define CICLOS_LINEA 228
#define ROM_MIN 0x4000
#define ROM_MAX (4 * 1024 * 1024)
#define RELOJ_NTSC 3579545
#define RELOJ_PAL 3546893

/* ---- la memoria de la consola ---- */
static c_u8 ram[0x2000];
static c_u8 sram[0x8000];		/* la del cartucho (la de la pila): dos bancos de 16 KB */
static c_u8 vram[0x4000];
static c_u8 cram[32];
static c_u8 basura[0x400];		/* (lo que se escribe en la ROM) */
static c_u8 parche[48][0x400];		/* (los trozos de 1 KB de ROM que cruzan su final: de la repetición) */
static c_u8 imagen[256 * 192];		/* el cuadro: colores de la consola (0-63) */
static c_u32 imagen_rgb[256 * 192];
static c_u32 paleta[64];
static int rgb_al_dia;

/* ---- el cartucho ---- */
static const c_u8 *rom;
static c_u32 rom_tam, rom_mask;		/* (bancos de 16 KB - 1, de la potencia de 2) */
static int map_tipo;			/* 1 el de Sega, 2 el de Codemasters, 0 memoria plana (CP/M) */
static int map_forzar;			/* 0 averiguarlo, 1 Sega, 2 Codemasters */
static c_u8 map_reg[4];			/* FFFC, FFFD, FFFE, FFFF (o -, 0000h, 4000h y 8000h) */
static int sram_usada;			/* el juego ha encendido alguna vez la RAM del cartucho */
static c_u32 sram_cambios;
static int sram_puesta;			/* la RAM del cartucho está en 8000h ahora */

/* ---- el VDP ---- */
static c_u8 vdp_reg[16];
static c_u32 vdp_dir;			/* (14 bits) */
static c_u8 vdp_cod, vdp_segundo, vdp_primero, vdp_buf, vdp_st, vdp_linpend, vdp_cnt, vdp_vs;
static int linea, lineas = 262, pal;
static c_u8 io_ctl, mem_ctl, pausa_ant;
static c_u8 pad_estado[2];		/* bit 0 arriba, 1 abajo, 2 izquierda, 3 derecha, 4 botón 1, 5 botón 2 */
static c_u8 lin_buf[256 + 32];		/* la línea: número de color (0-31), +40h si va delante */
static c_u8 spr_buf[256 + 32];		/* 1 donde ya hay un objeto en la línea */
static c_u32 son_hz = 44100;

/* los colores del TMS9918, en los de la consola (0: el del fondo) */
static const c_u8 tms_pal[16] = { 0x00, 0x00, 0x08, 0x0C, 0x10, 0x30, 0x01, 0x3C, 0x02, 0x03, 0x05, 0x0F, 0x04, 0x33, 0x15, 0x3F };

/* la patilla de interrupción, según el estado y los registros 0 y 1 */
static void vdp_irq(void)
{
	c_u8 v = ((vdp_st & 0x80) && (vdp_reg[1] & 0x20)) || (vdp_linpend && (vdp_reg[0] & 0x10));

	if (v != Z.irq) {
		Z.irq = v;
		Z.mira = 1;
	}
}

static void vdp_reiniciar(void)
{
	memset(vdp_reg, 0, sizeof vdp_reg);
	vdp_dir = 0;
	vdp_cod = vdp_segundo = vdp_buf = vdp_st = vdp_linpend = 0;
	vdp_reg[10] = 0xFF;
	vdp_cnt = 0xFF;
	linea = 0;
}

/* =========================================================== los puertos */
static void sms_out(c_u16 puerto, c_u8 v)
{
	int p = puerto & 0xC1;

	if (p < 0x40) {
		if (p & 1)
			io_ctl = v;
		else
			mem_ctl = v;
	} else if (p < 0x80)
		psg_escribe(v);
	else if (p == 0x80) {			/* los datos */
		vdp_segundo = 0;
		vdp_buf = v;
		if (vdp_cod == 3)
			cram[vdp_dir & 31] = v & 0x3F;
		else
			vram[vdp_dir] = v;
		vdp_dir = (vdp_dir + 1) & 0x3FFF;
	} else if (p == 0x81) {			/* el control */
		if (!vdp_segundo) {
			vdp_primero = v;
			vdp_segundo = 1;
			vdp_dir = (vdp_dir & ~0xFFu) | v;	/* (el octeto bajo de la dirección, ya) */
			return;
		}
		vdp_segundo = 0;
		vdp_cod = v >> 6;
		vdp_dir = (c_u32)(v & 0x3F) << 8 | vdp_primero;
		if (vdp_cod == 2) {
			vdp_reg[v & 0x0F] = vdp_primero;
			vdp_irq();
		} else if (vdp_cod == 0) {	/* leer: el búfer se llena ya */
			vdp_buf = vram[vdp_dir];
			vdp_dir = (vdp_dir + 1) & 0x3FFF;
		}
	}
}

static c_u8 sms_in(c_u16 puerto)
{
	int p = puerto & 0xC1;
	c_u8 v;

	if (p < 0x40)
		return 0xFF;
	if (p == 0x40) {			/* el contador de líneas */
		if (pal)			/* (PAL, 192 líneas: 00h-F2h y luego BAh-FFh) */
			return (c_u8)(linea > 0xF2 ? linea - 0x39 : linea);
		return (c_u8)(linea > 0xDA ? linea - 6 : linea);	/* (NTSC: 00h-DAh y luego D5h-FFh) */
	}
	if (p == 0x41) {			/* el de puntos: por dónde va la línea */
		int h = CICLOS_LINEA - z80_t;
		if (h < 0)
			h = 0;
		if (h >= CICLOS_LINEA)
			h = CICLOS_LINEA - 1;
		return (c_u8)((h * 3) >> 2);	/* (171 por línea: 3/4 de ciclo) */
	}
	if (p == 0x80) {
		vdp_segundo = 0;
		v = vdp_buf;
		vdp_buf = vram[vdp_dir];
		vdp_dir = (vdp_dir + 1) & 0x3FFF;
		return v;
	}
	if (p == 0x81) {
		v = vdp_st;
		if (vdp_reg[0] & 0x04)
			v |= 0x1F;		/* (en el modo 4, los bits bajos no dicen nada) */
		vdp_st = 0;
		vdp_linpend = 0;
		vdp_segundo = 0;
		vdp_irq();
		return v;
	}
	if (p == 0xC0) {			/* DCh: los mandos (0 = pulsado) */
		v = (c_u8)~((pad_estado[0] & 0x3F) | (pad_estado[1] << 6));
		if (!(io_ctl & 0x01)) {		/* TR del primero, si es salida */
			v &= (c_u8)~0x20;
			if (io_ctl & 0x10)
				v |= 0x20;
		}
		return v;
	}
	v = (c_u8)(~((pad_estado[1] >> 2) & 0x0F) | 0xF0);	/* DDh (el reinicio, suelto) */
	if (!(io_ctl & 0x02)) {			/* TH del primero: si es salida, lo que se le ha puesto (fuera de Japón) */
		v &= (c_u8)~0x40;
		if (io_ctl & 0x20)
			v |= 0x40;
	}
	if (!(io_ctl & 0x08)) {			/* TH del segundo */
		v &= (c_u8)~0x80;
		if (io_ctl & 0x80)
			v |= 0x80;
	}
	if (!(io_ctl & 0x04)) {			/* TR del segundo */
		v &= (c_u8)~0x08;
		if (io_ctl & 0x40)
			v |= 0x08;
	}
	return v;
}

/* ================================================================ la imagen */
/* los ocho puntos de una fila de un dibujo del modo 4 (cuatro planos) */
static inline void puntos4(const c_u8 *f, int girado, c_u8 *d)
{
	int x, b;

	for (x = 0; x < 8; x++) {
		b = girado ? x : 7 - x;
		d[x] = (c_u8)(((f[0] >> b) & 1) | ((f[1] >> b) & 1) << 1 | ((f[2] >> b) & 1) << 2 | ((f[3] >> b) & 1) << 3);
	}
}

static void objetos4(void)
{
	int sat = (vdp_reg[5] & 0x7E) << 7, alto = (vdp_reg[1] & 0x02) ? 16 : 8, n = 0, i, k;
	int obj[8];

	if (vdp_reg[1] & 0x01)
		alto <<= 1;
	for (i = 0; i < 64; i++) {
		int y = vram[sat + i], fila;
		if (y == 0xD0)		/* el final de la lista */
			break;
		fila = (linea - y - 1) & 0xFF;
		if (fila >= alto)
			continue;
		if (n >= 8) {
			vdp_st |= 0x40;	/* más de ocho */
			break;
		}
		obj[n++] = fila << 8 | i;
	}
	if (!n)
		return;
	memset(spr_buf, 0, 256);
	for (k = 0; k < n; k++) {
		int o = obj[k] & 0xFF, fila = obj[k] >> 8, x = vram[sat + 0x80 + o * 2], t = vram[sat + 0x81 + o * 2], c, r, rep;
		c_u8 px[8];

		if (vdp_reg[0] & 0x08)
			x -= 8;
		if (vdp_reg[6] & 0x04)
			t |= 0x100;
		if (vdp_reg[1] & 0x01)
			fila >>= 1;
		if (vdp_reg[1] & 0x02) {
			t &= 0x1FE;
			if (fila >= 8) {
				t++;
				fila -= 8;
			}
		}
		puntos4(vram + t * 32 + fila * 4, 0, px);
		rep = (vdp_reg[1] & 0x01) ? 2 : 1;
		for (c = 0; c < 8; c++)
			for (r = 0; r < rep; r++, x++) {
				if (!px[c] || (unsigned)x >= 256)
					continue;	/* (fuera: a la izquierda o a la derecha) */
				if (spr_buf[x]) {
					vdp_st |= 0x20;	/* choque */
					continue;
				}
				spr_buf[x] = 1;
				if (!(lin_buf[x] & 0x40))
					lin_buf[x] = px[c] | 0x10;
			}
	}
}

static void linea4(void)
{
	c_u8 *d = imagen + linea * 256;
	int hs, fino, col, nt, t, x;

	if (!(vdp_reg[1] & 0x40)) {		/* la imagen apagada: el color del borde */
		memset(d, cram[16 + (vdp_reg[7] & 0x0F)], 256);
		return;
	}
	/* el fondo */
	hs = vdp_reg[8];
	if ((vdp_reg[0] & 0x40) && linea < 16)
		hs = 0;
	fino = hs & 7;
	col = -(hs >> 3) & 31;
	nt = (vdp_reg[2] & 0x0E) << 10;
	for (t = 0; t < 32; t++) {
		int y = vdp_vs, fila, cas;
		c_u8 px[8], *o = lin_buf + fino + t * 8;

		if (t >= 24 && (vdp_reg[0] & 0x80))
			y = 0;		/* las columnas de la derecha, fijas */
		y += linea;
		while (y >= 224)
			y -= 224;
		fila = y & 7;
		cas = vram[nt + ((y >> 3) * 32 + col) * 2] | vram[nt + ((y >> 3) * 32 + col) * 2 + 1] << 8;
		if (cas & 0x400)
			fila ^= 7;	/* girado arriba-abajo */
		puntos4(vram + (cas & 0x1FF) * 32 + fila * 4, cas & 0x200, px);
		for (x = 0; x < 8; x++) {
			c_u8 c = px[x];
			if ((cas & 0x1000) && c)
				c |= 0x40;	/* delante de los objetos */
			if (cas & 0x800)
				c |= 0x10;	/* la segunda paleta */
			o[x] = c;
		}
		col = (col + 1) & 31;
	}
	memcpy(lin_buf, lin_buf + 256, (size_t)fino);	/* lo que se ha salido por la derecha, a la izquierda */
	objetos4();
	if (vdp_reg[0] & 0x20)			/* la columna de la izquierda, tapada */
		memset(lin_buf, (vdp_reg[7] & 0x0F) | 0x10, 8);
	for (x = 0; x < 256; x++)
		d[x] = cram[lin_buf[x] & 0x1F];
}

/* ---- los modos del TMS9918 ---- */
static c_u8 tms_fondo;

/* «n» puntos de «pat» (bit 7 el primero) con los colores de «col» (alto: el 1, bajo: el 0) */
static c_u8 *tms_puntos(c_u8 *d, c_u8 pat, c_u8 col, int n)
{
	while (n--) {
		int c = (pat & 0x80) ? col >> 4 : col & 0x0F;
		pat = (c_u8)(pat << 1);
		*d++ = c ? tms_pal[c] : tms_fondo;
	}
	return d;
}

static void objetos_tms(void)
{
	int sat = (vdp_reg[5] & 0x7F) << 7, alto = (vdp_reg[1] & 0x02) ? 16 : 8, n = 0, i, k;
	int obj[4];

	if (vdp_reg[1] & 0x10)
		return;		/* (en el de texto no hay) */
	if (vdp_reg[1] & 0x01)
		alto <<= 1;
	for (i = 0; i < 32; i++) {
		int y = vram[sat + i * 4], fila;
		if (y == 0xD0)
			break;
		fila = (linea - y - 1) & 0xFF;
		if (fila >= alto)
			continue;
		if (n >= 4) {
			if (!(vdp_st & 0x40))	/* el quinto: su número */
				vdp_st = (c_u8)((vdp_st & 0xE0) | 0x40 | i);
			break;
		}
		obj[n++] = fila << 8 | i;
	}
	if (!n)
		return;
	memset(spr_buf, 0, 256);
	for (k = 0; k < n; k++) {
		int o = obj[k] & 0xFF, fila = obj[k] >> 8, e = sat + o * 4;
		int x = vram[e + 1], c = vram[e + 3], t = vram[e + 2], base = (vdp_reg[6] & 7) << 11, ancho = 8, rep, a, j, r;
		unsigned m;

		if (c & 0x80)
			x -= 32;	/* 32 puntos a la izquierda */
		c &= 0x0F;
		if (vdp_reg[1] & 0x01)
			fila >>= 1;
		if (vdp_reg[1] & 0x02) {
			t &= 0xFC;
			ancho = 16;
		}
		a = base + t * 8 + fila;
		m = (unsigned)vram[a & 0x3FFF] << 8 | vram[(a + 16) & 0x3FFF];
		rep = (vdp_reg[1] & 0x01) ? 2 : 1;
		for (j = 0; j < ancho; j++, m <<= 1)
			for (r = 0; r < rep; r++, x++) {
				if (!(m & 0x8000) || (unsigned)x >= 256)
					continue;
				if (spr_buf[x]) {
					vdp_st |= 0x20;
					continue;
				}
				spr_buf[x] = 1;
				if (c)
					imagen[linea * 256 + x] = tms_pal[c];
			}
	}
}

static void linea_tms(void)
{
	c_u8 *d = imagen + linea * 256;
	int nt, i;

	if (!(vdp_reg[1] & 0x40)) {
		memset(d, tms_pal[vdp_reg[7] & 0x0F], 256);
		return;
	}
	tms_fondo = tms_pal[vdp_reg[7] & 0x0F];
	nt = (vdp_reg[2] & 0x0F) << 10;
	if (vdp_reg[1] & 0x10) {		/* texto: 40 columnas de 6 puntos */
		memset(d, tms_fondo, 8);
		d += 8;
		nt += (linea >> 3) * 40;
		for (i = 0; i < 40; i++) {
			int n = vram[nt + i];
			d = tms_puntos(d, vram[((vdp_reg[4] & 7) << 11) + n * 8 + (linea & 7)], vdp_reg[7], 6);
		}
		memset(d, tms_fondo, 8);
		return;		/* (en el modo de texto no hay objetos) */
	}
	nt += (linea >> 3) * 32;
	for (i = 0; i < 32; i++) {
		int n = vram[nt + i];
		c_u8 pat, c;
		if (vdp_reg[1] & 0x08) {		/* multicolor: bloques de 4x4 */
			c = vram[((vdp_reg[4] & 7) << 11) + n * 8 + ((linea >> 3) & 3) * 2 + ((linea >> 2) & 1)];
			pat = 0xF0;
		} else if (!(vdp_reg[0] & 0x02)) {	/* gráfico I: el color, cada ocho nombres */
			c = vram[(vdp_reg[3] << 6) + (n >> 3)];
			pat = vram[((vdp_reg[4] & 7) << 11) + n * 8 + (linea & 7)];
		} else {				/* gráfico II: un tercio de la pantalla por cada 256 nombres */
			n += (linea >> 6) << 8;
			pat = vram[((vdp_reg[4] & 4) << 11) + ((((vdp_reg[4] & 3) << 8) | 0xFF) & n) * 8 + (linea & 7)];
			c = vram[((vdp_reg[3] & 0x80) << 6) + ((((vdp_reg[3] & 0x7F) << 3) | 7) & n) * 8 + (linea & 7)];
		}
		d = tms_puntos(d, pat, c, 8);
	}
	objetos_tms();
}

/* ========================================================== los cartuchos */
/* 16 KB de ROM (el banco b) en los trozos de 1 KB desde «p» */
static void rom16(int b, int p)
{
	int k;

	for (k = 0; k < 16; k++, p++) {
		c_u32 pos = (((c_u32)b & rom_mask) << 14) + (c_u32)k * 0x400, o = pos % rom_tam;
		if (o + 0x400 <= rom_tam)
			z80_lee[p] = (c_u8 *)rom + o;
		else {		/* (cruza el final: la ROM se repite desde el principio) */
			int j;
			for (j = 0; j < 0x400; j++)
				parche[p][j] = rom[(o + (c_u32)j) % rom_tam];
			z80_lee[p] = parche[p];
		}
		z80_esc[p] = basura;
	}
}

/* la tabla de la memoria, según los registros del mapeador */
static void map_pon(void)
{
	int k;

	if (!map_tipo)
		return;		/* (memoria plana: la pone quien la usa) */
	rom16(map_reg[1], 0);	/* 0000h-3FFFh */
	if (map_tipo == 2)
		z80_esc[0] = 0;
	else
		z80_lee[0] = (c_u8 *)rom;	/* el primer KB, siempre del banco 0 */
	rom16(map_reg[2], 16);	/* 4000h-7FFFh */
	if (map_tipo == 2)
		z80_esc[16] = 0;
	sram_puesta = map_tipo != 2 && (map_reg[0] & 0x08);
	if (sram_puesta) {	/* 8000h-BFFFh: la RAM del cartucho */
		sram_usada = 1;
		for (k = 0; k < 16; k++) {
			z80_lee[32 + k] = sram + ((map_reg[0] & 0x04) ? 0x4000 : 0) + k * 0x400;
			z80_esc[32 + k] = 0;	/* (por sms_fuera: así se cuentan los cambios) */
		}
	} else {
		rom16(map_reg[3], 32);
		if (map_tipo == 2)
			z80_esc[32] = 0;
	}
	for (k = 48; k < 64; k++)	/* C000h-FFFFh: la RAM, dos veces */
		z80_lee[k] = z80_esc[k] = ram + ((k - 48) & 7) * 0x400;
	if (map_tipo == 1)
		z80_esc[63] = 0;	/* (los registros del mapeador) */
}

/* lo que no va derecho a la memoria */
static void sms_fuera(c_u16 a, c_u8 v)
{
	if (a >= 0xC000) {
		ram[a & 0x1FFF] = v;
		if (a >= 0xFFFC && map_tipo == 1) {
			map_reg[a - 0xFFFC] = v;
			map_pon();
		}
		return;
	}
	if (a >= 0x8000 && sram_puesta) {
		sram[((map_reg[0] & 0x04) ? 0x4000 : 0) + (a & 0x3FFF)] = v;
		sram_cambios++;
		return;
	}
	if (map_tipo == 2 && !(a & 0x3FFF)) {	/* Codemasters: 0000h, 4000h u 8000h */
		map_reg[1 + (a >> 14)] = v;
		map_pon();
	}
}

static void sms_reiniciar(void)
{
	map_reg[0] = 0;
	map_reg[1] = 0;
	map_reg[2] = 1;
	map_reg[3] = map_tipo == 2 ? 0 : 2;
	map_pon();
	z80_reiniciar();
	vdp_reiniciar();
	io_ctl = 0xFF;
	mem_ctl = 0;
	pausa_ant = 0;
	Z.nmi = 0;
	Z.irq = 0;
}

static void pon_ritmo(void)
{
	lineas = pal ? 313 : 262;
	psg_frecuencia(son_hz, pal ? 15557 : 15700, pal ? RELOJ_PAL : RELOJ_NTSC);
}

static int sms_cargar(const c_u8 *r, c_u32 n, char *error, int cabe)
{
	c_u32 pot;
	int i;
	const char *motivo = 0;

	if (n && (n & 0x3FFF) == 512) {	/* la cabecera de las copiadoras */
		r += 512;
		n -= 512;
	}
	if (!n)
		motivo = "El archivo está vacío: no es un cartucho.";
	else if (n > ROM_MAX)
		motivo = "El cartucho mide más de 4 MB: no es de la consola.";
	if (motivo) {
		for (i = 0; motivo[i] && i < cabe - 1; i++)
			error[i] = motivo[i];
		if (cabe > 0)
			error[i] = 0;
		rom = 0;
		return 1;
	}
	rom = r;
	rom_tam = n;
	for (pot = ROM_MIN; pot < n; pot <<= 1)
		;
	rom_mask = (pot >> 14) - 1;
	/* el mapeador */
	map_tipo = map_forzar;
	if (!map_tipo) {
		map_tipo = 1;
		if (n > 0x8000) {
			c_u16 s = (c_u16)(r[0x7FE6] | r[0x7FE7] << 8), t = (c_u16)(r[0x7FE8] | r[0x7FE9] << 8);
			if (s && !(c_u16)(s + t))
				map_tipo = 2;
		}
	}
	/* encender la consola: la memoria a cero (la del cartucho, también: el
	 * frontal pone luego el .SAV con sms_pila_dentro) */
	memset(ram, 0, sizeof ram);
	memset(vram, 0, sizeof vram);
	memset(cram, 0, sizeof cram);
	memset(sram, 0, sizeof sram);
	memset(imagen, 0, sizeof imagen);
	rgb_al_dia = 0;
	sram_usada = 0;
	sram_cambios = 0;
	z80_tablas();
	z80_in = sms_in;
	z80_out = sms_out;
	z80_fuera = sms_fuera;
	pon_ritmo();
	psg_reiniciar();
	sms_reiniciar();
	return 0;
}

static void sms_reset(void)
{
	if (rom) {
		pon_ritmo();
		sms_reiniciar();
	}
}

/* =============================================================== un cuadro */
static void sms_cuadro(c_u32 m1, c_u32 m2)
{
	c_u8 pausa = (m1 & CB_START) || (m2 & CB_START) ? 1 : 0;

	if (!rom)
		return;
	/* los botones: CB_B es el botón 1 (el de la izquierda) y CB_A el 2 */
	pad_estado[0] = (c_u8)((m1 & 0x0F) | ((m1 & CB_B) ? 0x10 : 0) | ((m1 & CB_A) ? 0x20 : 0));
	pad_estado[1] = (c_u8)((m2 & 0x0F) | ((m2 & CB_B) ? 0x10 : 0) | ((m2 & CB_A) ? 0x20 : 0));
	if (pausa != pausa_ant) {	/* el botón de pausa: una NMI al pulsarlo */
		pausa_ant = pausa;
		if (pausa)
			Z.nmi = 1;
	}
	vdp_vs = vdp_reg[9];		/* el desplazamiento vertical vale para todo el cuadro */
	for (linea = 0; linea < lineas; linea++) {
		if (linea < 192) {
			if (vdp_reg[0] & 0x04)
				linea4();
			else
				linea_tms();
		}
		/* el contador de líneas: baja en 0-192 y al pasar de 0 avisa */
		if (linea > 192 || vdp_cnt-- == 0) {
			if (linea <= 192)
				vdp_linpend = 1;
			vdp_cnt = vdp_reg[10];
		}
		if (linea == 0xC1)	/* la interrupción de cuadro */
			vdp_st |= 0x80;
		vdp_irq();
		z80_correr(CICLOS_LINEA);
		psg_linea();
	}
	rgb_al_dia = 0;
}

/* ============================================================ lo demás */
static const c_u32 *sms_imagen(void)
{
	int i;

	if (!paleta[63]) {
		for (i = 0; i < 64; i++)	/* 2 bits de rojo, de verde y de azul: 0, 85, 170 o 255 */
			paleta[i] = (c_u32)((i & 3) * 85) << 16 | (c_u32)(((i >> 2) & 3) * 85) << 8 | (c_u32)(((i >> 4) & 3) * 85);
	}
	if (!rgb_al_dia) {
		for (i = 0; i < 256 * 192; i++)
			imagen_rgb[i] = paleta[imagen[i] & 63];
		rgb_al_dia = 1;
	}
	return imagen_rgb;
}

static const c_u8 *sms_puntos(void) { return imagen; }
static c_u32 sms_hz_mil(void) { return pal ? 49701 : 59922; }

static void sms_sonido_hz(c_u32 hz)
{
	son_hz = hz;
	pon_ritmo();
}

static int sms_sonido(c_i16 *d, int cabe)
{
	int n = psg_n < cabe ? psg_n : cabe;

	memcpy(d, psg_buf, (size_t)n * sizeof *d);
	if (n < psg_n)
		memmove(psg_buf, psg_buf + n, (size_t)(psg_n - n) * sizeof *d);
	psg_n -= n;
	return n;
}

static c_u8 *sms_pila(c_u32 *largo)
{
	if (!rom || !sram_usada)
		return 0;
	*largo = sizeof sram;
	return sram;
}

static c_u32 sms_pila_cambios(void) { return sram_cambios; }

c_u8 *sms_pila_dentro(c_u32 *largo)
{
	*largo = sizeof sram;
	return sram;
}

void sms_pila_usada(void) { sram_usada = 1; }
c_u8 sms_ram(c_u16 dir) { return ram[dir & 0x1FFF]; }
c_u8 *sms_ram_entera(void) { return ram; }

static int sms_opcion(const char *clave, int valor)
{
	if (!strcmp(clave, "pal")) {
		pal = valor != 0;
		pon_ritmo();
		return 1;
	}
	if (!strcmp(clave, "mapeador")) {
		map_forzar = valor >= 0 && valor <= 2 ? valor : 0;
		return 1;
	}
	return 0;
}

static const char *sms_descripcion(void)
{
	static char t[64];
	const char *a = map_tipo == 2 ? "mapeador de Codemasters, " : "mapeador de Sega, ";
	char n[12];
	int i = 0, k = 0;
	c_u32 kb = (rom_tam + 1023) / 1024;

	if (!rom)
		return "sin cartucho";
	while (*a)
		t[i++] = *a++;
	do
		n[k++] = (char)('0' + kb % 10);
	while ((kb /= 10) && k < 11);
	while (k)
		t[i++] = n[--k];
	t[i++] = ' ';
	t[i++] = 'K';
	t[i++] = 'B';
	if (pal) {
		const char *p = ", PAL";
		while (*p)
			t[i++] = *p++;
	}
	t[i] = 0;
	return t;
}

const struct consola consola_sms = {
	"Hispa-System", "SMS", 256, 192,
	sms_cargar, sms_reset, sms_cuadro, sms_imagen, sms_puntos, sms_hz_mil, sms_sonido_hz, sms_sonido,
	sms_pila, sms_pila_cambios, sms_opcion, sms_descripcion,
};

/* ============================================ (las pruebas) CP/M en plano */
static c_u8 cpm_mem[0x10000];
static void (*cpm_letra)(char c);
static int cpm_fin;

static c_u8 cpm_in(c_u16 p)
{
	(void)p;
	return 0xFF;
}

static void cpm_out(c_u16 p, c_u8 v)
{
	(void)v;
	if ((p & 0xFF) == 0xFE) {
		cpm_fin = 1;
		return;
	}
	if (Z.bc.b.l == 2)
		cpm_letra((char)Z.de.b.l);
	else if (Z.bc.b.l == 9) {
		c_u16 a = Z.de.w;
		while (cpm_mem[a] != '$')
			cpm_letra((char)cpm_mem[a++]);
	}
}

static void cpm_fuera(c_u16 a, c_u8 v) { cpm_mem[a] = v; }

int sms_cpm(const c_u8 *prog, c_u32 largo, void (*letra)(char c), unsigned long long tope)
{
	int k;
	unsigned long long hecho = 0;

	if (largo > 0xE000)
		largo = 0xE000;
	memset(cpm_mem, 0, sizeof cpm_mem);
	memcpy(cpm_mem + 0x100, prog, largo);
	cpm_letra = letra;
	cpm_fin = 0;
	z80_tablas();
	z80_reiniciar();
	Z.irq = Z.nmi = 0;
	map_tipo = 0;
	rom = 0;
	for (k = 0; k < 64; k++)
		z80_lee[k] = z80_esc[k] = cpm_mem + k * 0x400;
	z80_in = cpm_in;
	z80_out = cpm_out;
	z80_fuera = cpm_fuera;
	cpm_mem[0] = 0xD3;		/* 0: OUT (FEh),A ; HALT */
	cpm_mem[1] = 0xFE;
	cpm_mem[2] = 0x76;
	cpm_mem[5] = 0xC3;		/* 5: JP F000h (y en 6, la cima) */
	cpm_mem[6] = 0x00;
	cpm_mem[7] = 0xF0;
	cpm_mem[0xF000] = 0xD3;		/* OUT (FFh),A ; RET */
	cpm_mem[0xF001] = 0xFF;
	cpm_mem[0xF002] = 0xC9;
	Z.pc = 0x100;
	Z.sp = 0xF000;
	while (!cpm_fin) {
		z80_correr(1000000);
		hecho += 1000000;
		if (tope && hecho > tope)
			return 1;
	}
	return 0;
}
