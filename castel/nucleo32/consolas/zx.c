/* zx.c - (CONSOLAS) Hispa-Spectrum: el ZX Spectrum 48K y 128K (consola.h,
 * zx.h), escrito desde la documentación pública del ordenador (el mapa de
 * la memoria y de los puertos, la ULA y su temporización, la paginación del
 * 128K en 7FFDh, el AY-3-8912 en FFFDh y BFFDh) y de los formatos públicos
 * de sus archivos (.Z80 en sus versiones 1, 2 y 3, .SNA, .TAP y .TZX). El
 * procesador es el Z80 de Hispa-System (z80.c). Las ROM no van aquí: las
 * da el frontal (las del usuario).
 *
 * Cómo va un cuadro: 312 líneas de 224 ciclos (48K) o 311 de 228 (128K); la
 * interrupción, los primeros 32 (o 36) ciclos de la línea 0; cada línea se
 * corre de una vez y luego se pinta (el borde, del color que tenga al acabar
 * la línea; la pantalla, de la memoria). Con la contención de la ULA: en
 * las 192 líneas de la imagen, los primeros 128 ciclos de cada una, un
 * acceso del procesador a la memoria lenta (4000h-7FFFh; en el 128K,
 * también los bancos impares en C000h) o a un puerto de la ULA espera según
 * el ciclo (6, 5, 4, 3, 2, 1, 0, 0 de cada 8), desde el 14.335 (48K) o el
 * 14.361 (128K). El momento de cada acceso dentro de la instrucción se
 * estima (el código en su ciclo 0; los demás, de 3 en 3 desde el 4).
 * El sonido: el altavoz (EAR y MIC del puerto FEh) y el AY, con la hora de
 * cada cambio; al acabar el cuadro se hacen las muestras pasando por el AY a
 * su ritmo (un paso cada 16 ciclos) y haciendo la media de cada muestra.
 * La cinta (.TAP, .TZX): la carga rápida, una trampa en LD-BYTES (0556h de
 * la ROM del 48K) que copia el bloque de una vez; y, al poner la cinta, se
 * teclea solo LOAD "" (48K) o Intro (el «Tape Loader» del 128K).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "zx.h"
#include "z80.h"
#include "ay.h"

#define AN 320
#define AL 240

static c_u8 rom48[16384], rom0[16384], rom1[16384];
static int hay48, hay128;
static c_u8 ram[8][16384];
static c_u8 nada[1024];			/* (lo que se escribe en la ROM se pierde) */
static int modelo = 48, modelo_pedido = 48;
static int p7ffd, bloqueado;
static int borde, borde_linea;
static c_u8 filas_teclas[8], inyecta[8];
static int joystick;
static c_u32 mando;
static c_u32 cuadros, desde_carga;
static int ear_mic;
static c_u32 imagen[AN * AL];
static c_u8 puntos[AN * AL];
static char descripcion[96];
static int formato;			/* 0 se mira; 1 Z80; 2 SNA; 3 TAP; 4 TZX */
static int con_rom;
static int contencion = 1;		/* (opcion «contencion»: 0 sin ella, para comparar) */

/* la temporización del modelo */
static int lineas, t_linea, t_int, primera, t_lento;	/* (t_lento: el primer ciclo con contención) */
static c_u32 reloj, t_cuadro;

/* la cinta: los bloques de datos (el octeto de bandera y lo demás) */
#define MAX_BLOQUES 512
static const c_u8 *cinta_dato[MAX_BLOQUES];
static c_u32 cinta_largo[MAX_BLOQUES];
static int n_bloques, bloque;

static const c_u32 paleta[16] = {
	0x000000, 0x0000D0, 0xD00000, 0xD000D0, 0x00D000, 0x00D0D0, 0xD0D000, 0xD0D0D0,
	0x000000, 0x0000FF, 0xFF0000, 0xFF00FF, 0x00FF00, 0x00FFFF, 0xFFFF00, 0xFFFFFF,
};

/* ---------------------------------------------------------------- la memoria */
static void no_escribe(c_u16 d, c_u8 v)
{
	(void)d;
	(void)v;
}

static const c_u8 *rom_ahora(void)
{
	if (modelo == 128)
		return (p7ffd & 0x10) ? rom1 : rom0;
	return rom48;
}

static void mapea(void)
{
	int k, b = modelo == 128 ? (p7ffd & 7) : 0;
	const c_u8 *r = rom_ahora();

	for (k = 0; k < 16; k++) {
		z80_lee[k] = (c_u8 *)(r + k * 1024);
		z80_esc[k] = 0;
		z80_lee[16 + k] = z80_esc[16 + k] = ram[5] + k * 1024;
		z80_lee[32 + k] = z80_esc[32 + k] = ram[2] + k * 1024;
		z80_lee[48 + k] = z80_esc[48 + k] = ram[b] + k * 1024;
	}
	/* la memoria lenta (la de la ULA): 4000h-7FFFh (el banco 5) y, en el
	 * 128K, C000h-FFFFh si lleva un banco impar */
	for (k = 0; k < 16; k++) {
		z80_lento[k] = 0;
		z80_lento[16 + k] = (c_u8)contencion;
		z80_lento[32 + k] = 0;
		z80_lento[48 + k] = (c_u8)(contencion && modelo == 128 && (b & 1));
	}
	/* la carga rápida, solo con la ROM del BASIC del 48K puesta */
	z80_trampa = (n_bloques && (modelo == 48 || (p7ffd & 0x10))) ? 0x0556 : 0;
}

c_u8 zx_ram(c_u16 d) { return z80_lee[d >> 10][d & 0x3FF]; }
const c_u8 *zx_banco(int n) { return ram[n & 7]; }

static void pon_modelo(int m)
{
	modelo = m;
	if (m == 128) {
		lineas = 311, t_linea = 228, t_int = 36, primera = 63, reloj = 3546900, t_lento = 14361;
	} else {
		lineas = 312, t_linea = 224, t_int = 32, primera = 64, reloj = 3500000, t_lento = 14335;
	}
	t_cuadro = (c_u32)(lineas * t_linea);
	con_rom = m == 128 ? hay128 : hay48;
}

/* ---------------------------------------------------------------- el sonido */
#define MAX_SUCESOS 8192
static struct { c_u32 t; c_u8 que, r, v; } suceso[MAX_SUCESOS];
static int n_sucesos;
static c_u32 tramo_fin;			/* el ciclo del cuadro en que acaba el tramo que corre */
static c_u32 hz = 44100;
static c_i16 muestras[8192];
static int n_muestras;
static c_u32 paso_muestra, acum;	/* (16.16) pasos del AY por muestra */
static int suma_m, n_m, nivel_altavoz;
static int dc_x, dc_y;
static int tic_fase;			/* ciclos del cuadro hasta el siguiente paso del AY */

static c_u32 ahora(void)
{
	int t = (int)tramo_fin - z80_t;

	if (t < 0)
		t = 0;
	if (t >= (int)t_cuadro)
		t = (int)t_cuadro - 1;
	return (c_u32)t;
}

static void apunta(c_u8 que, c_u8 r, c_u8 v)
{
	if (n_sucesos < MAX_SUCESOS) {
		suceso[n_sucesos].t = ahora();
		suceso[n_sucesos].que = que;
		suceso[n_sucesos].r = r;
		suceso[n_sucesos].v = v;
		n_sucesos++;
	} else if (que == 1)
		ay_escribe(r, v);
}

static void sonido_hz(c_u32 h)
{
	if (h < 8000)
		h = 8000;
	if (h > 48000)
		h = 48000;
	hz = h;
	paso_muestra = 0;
}

/* las muestras del cuadro: un paso del AY cada 16 ciclos */
static void haz_muestras(void)
{
	int e = 0;
	c_u32 t;

	if (!paso_muestra)
		paso_muestra = (c_u32)(((reloj / 16u) << 8) / hz) << 8;
	for (t = (c_u32)tic_fase; t < t_cuadro; t += 16) {
		int v;

		while (e < n_sucesos && suceso[e].t <= t) {
			if (suceso[e].que == 0)
				nivel_altavoz = (suceso[e].v & 0x10 ? 7000 : 0) + (suceso[e].v & 0x08 ? 700 : 0);
			else
				ay_escribe(suceso[e].r, suceso[e].v);
			e++;
		}
		v = nivel_altavoz;
		if (modelo == 128)
			v += ay_paso() * 3 / 4;
		suma_m += v;
		n_m++;
		acum += 65536;
		if (acum >= paso_muestra) {
			int x = suma_m / n_m, y;

			acum -= paso_muestra;
			suma_m = n_m = 0;
			/* (sin la continua: un paso alto de un polo) */
			y = x - dc_x + ((dc_y * 32604) >> 15);
			dc_x = x;
			dc_y = y;
			if (y > 32767)
				y = 32767;
			if (y < -32767)
				y = -32767;
			if (n_muestras < (int)(sizeof muestras / sizeof muestras[0]))
				muestras[n_muestras++] = (c_i16)y;
		}
	}
	tic_fase = (int)(t - t_cuadro);
	while (e < n_sucesos) {
		if (suceso[e].que == 0)
			nivel_altavoz = (suceso[e].v & 0x10 ? 7000 : 0) + (suceso[e].v & 0x08 ? 700 : 0);
		else
			ay_escribe(suceso[e].r, suceso[e].v);
		e++;
	}
	n_sucesos = 0;
}

static int sonido(c_i16 *d, int cabe)
{
	int n = n_muestras < cabe ? n_muestras : cabe;

	memcpy(d, muestras, (size_t)n * 2);
	if (n < n_muestras)
		memmove(muestras, muestras + n, (size_t)(n_muestras - n) * 2);
	n_muestras -= n;
	return n;
}

/* ---------------------------------------------------------------- la contención */

/* lo que espera un acceso en el ciclo t del cuadro */
static int retraso(int t)
{
	static const c_u8 patron[8] = { 6, 5, 4, 3, 2, 1, 0, 0 };
	int d = t - t_lento, x;

	if (d < 0 || d >= 192 * t_linea)
		return 0;
	x = d % t_linea;
	return x < 128 ? patron[x & 7] : 0;
}

static void contiende(int k)
{
	int t = (int)tramo_fin - z80_t + (k ? 1 + 3 * k : 0);

	z80_t -= retraso(t);
}

/* la de los puertos: el byte alto de 40h a 7Fh, como si fuera memoria lenta;
 * los pares, la ULA (N:1 C:3 o C:1 C:3; los impares lentos, C:1 cuatro veces) */
static void contiende_puerto(c_u16 p)
{
	int t, d, lento = contencion && (p >> 14) == 1, ula = !(p & 1), i;

	if (!contencion || (!lento && !ula))
		return;
	t = (int)tramo_fin - z80_t + 1 + 3 * z80_acceso;
	if (ula) {
		d = lento ? retraso(t) : 0;
		d += retraso(t + d + 1);
	} else
		for (d = i = 0; i < 4; i++)
			d += retraso(t + d + i);
	z80_t -= d;
}

/* ---------------------------------------------------------------- los puertos */
static c_u8 teclado(c_u16 p)
{
	c_u8 m[8], r = 0;
	int k;

	for (k = 0; k < 8; k++)
		m[k] = filas_teclas[k] | inyecta[k];
	/* los joysticks que son teclas */
	if (joystick == 1) {
		if (mando & CB_IZQ) m[4] |= 0x10;
		if (mando & CB_DER) m[4] |= 0x08;
		if (mando & CB_ABAJO) m[4] |= 0x04;
		if (mando & CB_ARRIBA) m[4] |= 0x02;
		if (mando & (CB_A | CB_B)) m[4] |= 0x01;
	} else if (joystick == 2) {
		if (mando & CB_IZQ) m[3] |= 0x10;
		if (mando & CB_ABAJO) m[4] |= 0x10;
		if (mando & CB_ARRIBA) m[4] |= 0x08;
		if (mando & CB_DER) m[4] |= 0x04;
		if (mando & (CB_A | CB_B)) m[4] |= 0x01;
	}
	for (k = 0; k < 8; k++)
		if (!((p >> (8 + k)) & 1))
			r |= m[k];
	return (c_u8)(~r & 0x1F);
}

static c_u8 entra(c_u16 p)
{
	contiende_puerto(p);
	if (!(p & 1))
		return (c_u8)(teclado(p) | 0xA0);	/* (EAR, bit 6: nada en la cinta) */
	if (!(p & 0xE0)) {			/* Kempston (1Fh) */
		c_u8 k = 0;

		if (joystick != 0)
			return 0;
		if (mando & CB_DER) k |= 1;
		if (mando & CB_IZQ) k |= 2;
		if (mando & CB_ABAJO) k |= 4;
		if (mando & CB_ARRIBA) k |= 8;
		if (mando & (CB_A | CB_B)) k |= 16;
		return k;
	}
	if (modelo == 128 && (p & 0xC002) == 0xC000)	/* FFFDh: el registro del AY */
		return AY.reg[AY.elegido & 15];
	return 0xFF;
}

static void sale(c_u16 p, c_u8 v)
{
	contiende_puerto(p);
	if (!(p & 1)) {
		borde = v & 7;
		if ((v & 0x18) != ear_mic) {
			ear_mic = v & 0x18;
			apunta(0, 0, (c_u8)ear_mic);
		}
	}
	if (modelo == 128 && !(p & 0x8002)) {		/* 7FFDh */
		if (!bloqueado) {
			p7ffd = v;
			bloqueado = (v & 0x20) != 0;
			mapea();
		}
	}
	if (modelo == 128 && (p & 0xC002) == 0xC000)	/* FFFDh: elegir el registro */
		AY.elegido = v & 15;
	if (modelo == 128 && (p & 0xC002) == 0x8000)	/* BFFDh: escribirlo */
		apunta(1, AY.elegido, v);
}

/* ---------------------------------------------------------------- la imagen */
static void pinta_linea(int L)
{
	int y = L - (primera - 24), s = L - primera, x;
	c_u32 *d;
	c_u8 *q;

	if (y < 0 || y >= AL)
		return;
	d = imagen + y * AN;
	q = puntos + y * AN;
	if (s < 0 || s >= 192) {
		for (x = 0; x < AN; x++)
			q[x] = (c_u8)borde_linea;
	} else {
		const c_u8 *pan = ram[(modelo == 128 && (p7ffd & 8)) ? 7 : 5];
		const c_u8 *pix = pan + (((s & 0xC0) << 5) | ((s & 7) << 8) | ((s & 0x38) << 2));
		const c_u8 *atr = pan + 0x1800 + (s >> 3) * 32;
		int flash = (cuadros >> 4) & 1;

		for (x = 0; x < 32; x++)
			q[x] = q[AN - 32 + x] = (c_u8)borde_linea;
		for (x = 0; x < 32; x++) {
			c_u8 a = atr[x], b = pix[x];
			c_u8 tinta = (c_u8)((a & 7) | ((a >> 3) & 8)), papel = (c_u8)(((a >> 3) & 7) | ((a >> 3) & 8));
			int k;

			if ((a & 0x80) && flash) {
				c_u8 t = tinta;

				tinta = papel;
				papel = t;
			}
			for (k = 0; k < 8; k++)
				q[32 + x * 8 + k] = (b & (0x80 >> k)) ? tinta : papel;
		}
	}
	for (x = 0; x < AN; x++)
		d[x] = paleta[q[x]];
}

/* ---------------------------------------------------------------- la cinta */
static int es_tzx(const c_u8 *r)
{
	/* (0.8.16) con su 0 detrás: GCC 15 avisa de un texto que no cabe con él */
	static const char m[9] = "ZXTape!\x1A";
	int i;

	for (i = 0; i < 8; i++)
		if (r[i] != (c_u8)m[i])
			return 0;
	return 1;
}

static int pop16(void)
{
	int v = zx_ram(Z.sp) | zx_ram((c_u16)(Z.sp + 1)) << 8;

	Z.sp = (c_u16)(Z.sp + 2);
	return v;
}

/* LD-BYTES (0556h): A, la bandera que se busca; IX, adónde; DE, cuántos;
 * el acarreo, cargar (o, sin él, comprobar). Vuelve con el acarreo si va bien */
static void carga_rapida(void)
{
	c_u8 bandera = Z.af.b.h;
	int cargar = Z.af.b.l & 1, bien = 0;

	if (bloque < n_bloques) {
		const c_u8 *d = cinta_dato[bloque];
		c_u32 n = cinta_largo[bloque], i, quiere = Z.de.w;

		if (n && d[0] == bandera) {
			c_u32 hay = n - 1 < quiere ? n - 1 : quiere;

			for (i = 0; i < hay; i++) {
				c_u16 a = (c_u16)(Z.ix.w + i);
				c_u8 *p = z80_esc[a >> 10];

				if (cargar && p)
					p[a & 0x3FF] = d[1 + i];
			}
			Z.ix.w = (c_u16)(Z.ix.w + hay);
			Z.de.w = (c_u16)(quiere - hay);
			bien = hay == quiere;
		}
		bloque++;
	}
	if (bien)
		Z.af.b.l |= 1;
	else
		Z.af.b.l &= (c_u8)~1;
	Z.pc = (c_u16)pop16();
	Z.iff1 = Z.iff2 = 1;		/* (como acaba LD-BYTES: SA/LD-RET hace EI) */
	if (bloque >= n_bloques)
		z80_trampa = 0;
}

static void corre(int ciclos)
{
	tramo_fin += (c_u32)ciclos;
	z80_atrapado = 0;
	z80_correr(ciclos);
	while (z80_atrapado) {
		z80_atrapado = 0;
		carga_rapida();
		z80_correr(0);
	}
}

/* ---------------------------------------------------------------- un cuadro */
/* lo que se teclea solo al poner una cinta (frame desde, hasta, fila, bits) */
static const struct { c_u16 de, a; c_u8 f, b; } auto48[] = {
	{ 150, 156, 6, 0x08 },				/* J: LOAD */
	{ 166, 172, 7, 0x02 }, { 166, 172, 5, 0x01 },	/* Símbolo + P: " */
	{ 182, 188, 7, 0x02 }, { 182, 188, 5, 0x01 },
	{ 198, 204, 6, 0x01 },				/* Intro */
}, auto128[] = {
	{ 100, 106, 6, 0x01 },				/* Intro: «Tape Loader» */
};

static void cuadro(c_u32 m1, c_u32 m2)
{
	int L;

	(void)m2;
	mando = m1;
	memset(inyecta, 0, sizeof inyecta);
	if (n_bloques && bloque == 0) {
		int i, n = modelo == 128 ? 1 : 6;

		for (i = 0; i < n; i++) {
			c_u16 de = modelo == 128 ? auto128[i].de : auto48[i].de, a = modelo == 128 ? auto128[i].a : auto48[i].a;

			if (desde_carga >= de && desde_carga < a)
				inyecta[modelo == 128 ? auto128[i].f : auto48[i].f] |= modelo == 128 ? auto128[i].b : auto48[i].b;
		}
	}
	desde_carga++;
	if (!con_rom)
		return;
	tramo_fin = 0;
	for (L = 0; L < lineas; L++) {
		if (L == 0) {
			Z.irq = 1;
			corre(t_int);
			Z.irq = 0;
			corre(t_linea - t_int);
		} else
			corre(t_linea);
		borde_linea = borde;
		pinta_linea(L);
	}
	cuadros++;
	haz_muestras();
}

/* ---------------------------------------------------------------- encender */
static void enciende(int m)
{
	z80_tablas();
	z80_fuera = no_escribe;
	z80_in = entra;
	z80_out = sale;
	z80_contiende = contiende;
	pon_modelo(m);
	p7ffd = bloqueado = 0;
	memset(ram, 0, sizeof ram);
	ay_reiniciar();
	z80_reiniciar();
	Z.sp = 0xFFFF;
	z80_lee[0] = rom48;	/* (por si acaso: mapea lo pone bien) */
	mapea();
	borde = borde_linea = 7;
	ear_mic = 0;
	n_sucesos = 0;
	nivel_altavoz = 0;
	desde_carga = 0;
}

static void reiniciar(void)
{
	enciende(modelo_pedido == 128 && hay128 ? 128 : (modelo_pedido == 128 && !hay128 && hay48 ? 48 : modelo_pedido));
	bloque = 0;
	mapea();
}

/* ---------------------------------------------------------------- los archivos */
static void pon_error(char *e, int cabe, const char *t)
{
	int i;

	for (i = 0; i < cabe - 1 && t[i]; i++)
		e[i] = t[i];
	if (cabe > 0)
		e[i] = 0;
}

static int falta_rom(int m, char *e, int cabe)
{
	if (m == 128 && !hay128) {
		pon_error(e, cabe, "Este archivo es de 128K y falta la ROM del 128K (128-0.rom y 128-1.rom, o 128.rom).");
		return 1;
	}
	if (m == 48 && !hay48) {
		pon_error(e, cabe, "Este archivo es de 48K y falta la ROM del 48K (48.rom).");
		return 1;
	}
	return 0;
}

/* el descompresor del .Z80: ED ED n v = n veces v. Da los octetos leídos (o -1) */
static int z80_descomprime(const c_u8 *o, c_u32 n, c_u8 *d, c_u32 cabe, int fin_v1)
{
	c_u32 i = 0, k = 0;

	while (i < n && k < cabe) {
		if (fin_v1 && i + 3 < n && o[i] == 0 && o[i + 1] == 0xED && o[i + 2] == 0xED && o[i + 3] == 0)
			break;
		if (i + 3 < n + 0 && o[i] == 0xED && o[i + 1] == 0xED) {
			c_u32 c = o[i + 2];

			while (c-- && k < cabe)
				d[k++] = o[i + 3];
			i += 4;
		} else
			d[k++] = o[i++];
	}
	return k == cabe ? (int)i : -1;
}

static void regs_z80(const c_u8 *h)
{
	Z.af.b.h = h[0];
	Z.af.b.l = h[1];
	Z.bc.w = (c_u16)(h[2] | h[3] << 8);
	Z.hl.w = (c_u16)(h[4] | h[5] << 8);
	Z.pc = (c_u16)(h[6] | h[7] << 8);
	Z.sp = (c_u16)(h[8] | h[9] << 8);
	Z.i = h[10];
	Z.r = h[11] & 0x7F;
	Z.r7 = (c_u8)((h[12] == 0xFF ? 1 : h[12] & 1) << 7);
	borde = ((h[12] == 0xFF ? 1 : h[12]) >> 1) & 7;
	Z.de.w = (c_u16)(h[13] | h[14] << 8);
	Z.bc2 = (c_u16)(h[15] | h[16] << 8);
	Z.de2 = (c_u16)(h[17] | h[18] << 8);
	Z.hl2 = (c_u16)(h[19] | h[20] << 8);
	Z.af2 = (c_u16)(h[22] | h[21] << 8);
	Z.iy.w = (c_u16)(h[23] | h[24] << 8);
	Z.ix.w = (c_u16)(h[25] | h[26] << 8);
	Z.iff1 = h[27] ? 1 : 0;
	Z.iff2 = h[28] ? 1 : 0;
	Z.im = h[29] & 3;
	Z.wz = Z.pc;
}

static int carga_z80(const c_u8 *r, c_u32 n, char *e, int cabe)
{
	int m = 48, v = 1, i;
	c_u32 pos;

	if (n < 30) {
		pon_error(e, cabe, "El archivo .Z80 está cortado.");
		return 1;
	}
	if (r[6] | r[7]) {
		/* versión 1: 48K, la memoria detrás de la cabecera */
		if (falta_rom(48, e, cabe))
			return 1;
		enciende(48);
		if (r[12] != 0xFF && (r[12] & 0x20)) {
			static c_u8 t[49152];

			if (z80_descomprime(r + 30, n - 30, t, 49152, 1) < 0) {
				pon_error(e, cabe, "El archivo .Z80 está mal (la memoria comprimida no llega a 48 KB).");
				return 1;
			}
			memcpy(ram[5], t, 16384);
			memcpy(ram[2], t + 16384, 16384);
			memcpy(ram[0], t + 32768, 16384);
		} else {
			if (n < 30 + 49152) {
				pon_error(e, cabe, "El archivo .Z80 está cortado.");
				return 1;
			}
			memcpy(ram[5], r + 30, 16384);
			memcpy(ram[2], r + 30 + 16384, 16384);
			memcpy(ram[0], r + 30 + 32768, 16384);
		}
		regs_z80(r);
		mapea();
		return 0;
	} else {
		c_u32 extra = r[30] | r[31] << 8;
		c_u8 hw;

		if (n < 32 + extra || extra < 23) {
			pon_error(e, cabe, "El archivo .Z80 está cortado.");
			return 1;
		}
		v = extra == 23 ? 2 : 3;
		hw = r[34];
		if (v == 2)
			m = (hw == 3 || hw == 4) ? 128 : 48;
		else
			m = (hw >= 4 && hw <= 13 && hw != 10 && hw != 11) ? 128 : 48;
		if (hw == 2 || hw == 10 || hw == 11 || hw == 14 || hw == 15 || hw == 128) {
			pon_error(e, cabe, "Este .Z80 es de un ordenador que Hispa-Spectrum no tiene (solo el 48K y el 128K).");
			return 1;
		}
		if (falta_rom(m, e, cabe))
			return 1;
		enciende(m);
		regs_z80(r);
		Z.pc = Z.wz = (c_u16)(r[32] | r[33] << 8);
		if (m == 128) {
			p7ffd = r[35];
			bloqueado = (p7ffd & 0x20) != 0;
			for (i = 0; i < 16; i++)
				ay_escribe(i, r[39 + i]);
			AY.elegido = r[38] & 15;
		}
		pos = 32 + extra;
		while (pos + 3 <= n) {
			c_u32 largo = r[pos] | r[pos + 1] << 8;
			int pag = r[pos + 2], banco = -1;

			pos += 3;
			if (m == 48)
				banco = pag == 4 ? 2 : pag == 5 ? 0 : pag == 8 ? 5 : -1;
			else if (pag >= 3 && pag <= 10)
				banco = pag - 3;
			if (largo == 0xFFFF) {
				if (pos + 16384 > n)
					break;
				if (banco >= 0)
					memcpy(ram[banco], r + pos, 16384);
				pos += 16384;
			} else {
				if (pos + largo > n)
					break;
				if (banco >= 0 && z80_descomprime(r + pos, largo, ram[banco], 16384, 0) < 0) {
					pon_error(e, cabe, "El archivo .Z80 está mal (un bloque comprimido no llega a 16 KB).");
					return 1;
				}
				pos += largo;
			}
		}
		mapea();
	}
	return 0;
}

static int carga_sna(const c_u8 *r, c_u32 n, char *e, int cabe)
{
	int m = n == 49179 ? 48 : (n == 131103 || n == 147487) ? 128 : 0, k;

	if (!m) {
		pon_error(e, cabe, "Este .SNA no mide lo que debe (49.179 octetos el de 48K; 131.103 o 147.487 el de 128K).");
		return 1;
	}
	if (falta_rom(m, e, cabe))
		return 1;
	enciende(m);
	Z.i = r[0];
	Z.hl2 = (c_u16)(r[1] | r[2] << 8);
	Z.de2 = (c_u16)(r[3] | r[4] << 8);
	Z.bc2 = (c_u16)(r[5] | r[6] << 8);
	Z.af2 = (c_u16)(r[7] | r[8] << 8);
	Z.hl.w = (c_u16)(r[9] | r[10] << 8);
	Z.de.w = (c_u16)(r[11] | r[12] << 8);
	Z.bc.w = (c_u16)(r[13] | r[14] << 8);
	Z.iy.w = (c_u16)(r[15] | r[16] << 8);
	Z.ix.w = (c_u16)(r[17] | r[18] << 8);
	Z.iff1 = Z.iff2 = (r[19] & 4) ? 1 : 0;
	Z.r = r[20] & 0x7F;
	Z.r7 = r[20] & 0x80;
	Z.af.w = (c_u16)(r[21] | r[22] << 8);
	Z.sp = (c_u16)(r[23] | r[24] << 8);
	Z.im = r[25] & 3;
	borde = r[26] & 7;
	memcpy(ram[5], r + 27, 16384);
	memcpy(ram[2], r + 27 + 16384, 16384);
	if (m == 48) {
		memcpy(ram[0], r + 27 + 32768, 16384);
		mapea();
		Z.pc = (c_u16)pop16();		/* (el de 48K guarda el PC en la pila) */
	} else {
		const c_u8 *q = r + 27 + 49152;
		int b;

		Z.pc = (c_u16)(q[0] | q[1] << 8);
		p7ffd = q[2];
		bloqueado = (p7ffd & 0x20) != 0;
		b = p7ffd & 7;
		memcpy(ram[b], r + 27 + 32768, 16384);
		q += 4;
		for (k = 0; k < 8; k++) {
			if (k == 5 || k == 2 || k == b)
				continue;
			if (q + 16384 > r + n)
				break;
			memcpy(ram[k], q, 16384);
			q += 16384;
		}
		mapea();
	}
	Z.wz = Z.pc;
	return 0;
}

static int carga_cinta(const c_u8 *r, c_u32 n, int tzx, char *e, int cabe)
{
	c_u32 p = 0;

	n_bloques = 0;
	if (tzx) {
		if (n < 10 || !es_tzx(r)) {
			pon_error(e, cabe, "Este .TZX no empieza como debe («ZXTape!»).");
			return 1;
		}
		p = 10;
		while (p < n && n_bloques < MAX_BLOQUES) {
			c_u8 id = r[p++];
			c_u32 l = 0, cab = 0;

#define L16(o) ((c_u32)r[p + (o)] | (c_u32)r[p + (o) + 1] << 8)
#define L24(o) (L16(o) | (c_u32)r[p + (o) + 2] << 16)
#define L32(o) (L24(o) | (c_u32)r[p + (o) + 3] << 24)
			if (p + 8 > n && id != 0x22 && id != 0x25 && id != 0x27)
				break;
			switch (id) {
			case 0x10: cab = 4; l = L16(2); break;
			case 0x11: cab = 0x12; l = L24(0x0F); break;
			case 0x14: cab = 0x0A; l = L24(7); break;
			case 0x12: cab = 4; break;
			case 0x13: cab = 1 + 2 * r[p]; break;
			case 0x15: cab = 8 + L24(5); break;
			case 0x18: case 0x19: cab = 4 + L32(0); break;
			case 0x20: case 0x23: case 0x24: cab = 2; break;
			case 0x21: case 0x30: cab = 1 + r[p]; break;
			case 0x22: case 0x25: case 0x27: cab = 0; break;
			case 0x26: cab = 2 + 2 * L16(0); break;
			case 0x28: case 0x32: cab = 2 + L16(0); break;
			case 0x2A: cab = 4; break;
			case 0x2B: cab = 5; break;
			case 0x31: cab = 2 + r[p + 1]; break;
			case 0x33: cab = 1 + 3 * r[p]; break;
			case 0x35: cab = 0x14 + L32(0x10); break;
			case 0x5A: cab = 9; break;
			default: {
				static char t[80];
				static const char hex[] = "0123456789ABCDEF";
				const char *a = "Este .TZX lleva un bloque que Hispa-Spectrum no sabe leer (el ";
				int i = 0, j;

				for (j = 0; a[j] && i < 70; j++)
					t[i++] = a[j];
				t[i++] = hex[id >> 4];
				t[i++] = hex[id & 15];
				t[i++] = 'h';
				t[i++] = ')';
				t[i++] = '.';
				t[i] = 0;
				pon_error(e, cabe, t);
				return 1;
			}
			}
			if (p + cab + l > n)
				break;
			if (l) {
				cinta_dato[n_bloques] = r + p + cab;
				cinta_largo[n_bloques] = l;
				n_bloques++;
			}
			p += cab + l;
		}
	} else {
		while (p + 2 <= n && n_bloques < MAX_BLOQUES) {
			c_u32 l = r[p] | r[p + 1] << 8;

			p += 2;
			if (p + l > n)
				break;
			cinta_dato[n_bloques] = r + p;
			cinta_largo[n_bloques] = l;
			n_bloques++;
			p += l;
		}
	}
	if (!n_bloques) {
		pon_error(e, cabe, "En esta cinta no hay ningún bloque de datos.");
		return 1;
	}
	{
		int m = modelo_pedido == 128 && hay128 ? 128 : hay48 ? 48 : 128;

		if (falta_rom(m, e, cabe)) {
			/* (auditoría 02/12/2026, BAJO-MEDIO) los bloques apuntan dentro de
			 * r, que quien llama suelta al ver el error: sin esto, encender
			 * luego un 48K los copiaba de la memoria ya soltada */
			n_bloques = 0;
			return 1;
		}
		enciende(m);
	}
	bloque = 0;
	mapea();
	return 0;
}

static int cargar(const c_u8 *r, c_u32 n, char *e, int cabe)
{
	int f = formato, res;
	const char *nombre[] = { "", "instantánea .Z80", "instantánea .SNA", "cinta .TAP", "cinta .TZX" };

	if (!f) {
		if (n >= 8 && es_tzx(r))
			f = 4;
		else if (n == 49179 || n == 131103 || n == 147487)
			f = 2;
		else
			f = 1;
	}
	if (e && cabe)
		e[0] = 0;
	n_bloques = 0;
	z80_tablas();
	z80_fuera = no_escribe;
	z80_in = entra;
	z80_out = sale;
	z80_contiende = contiende;
	if (f == 1)
		res = carga_z80(r, n, e, cabe);
	else if (f == 2)
		res = carga_sna(r, n, e, cabe);
	else
		res = carga_cinta(r, n, f == 4, e, cabe);
	formato = 0;
	/* (auditoría 02/12/2026, BAJO) en cualquier error, sin bloques: apuntan
	 * dentro de r, que quien llama suelta (un .TZX con un bloque bueno y luego
	 * uno que no se conoce salía con n_bloques > 0) */
	if (res) {
		n_bloques = 0;
		return res;
	}
	cuadros = 0;
	{
		const char *a = nombre[f];
		int i = 0, j;

		for (j = 0; a[j] && i < 60; j++)
			descripcion[i++] = a[j];
		descripcion[i++] = ',';
		descripcion[i++] = ' ';
		descripcion[i++] = modelo == 128 ? '1' : '4';
		descripcion[i++] = modelo == 128 ? '2' : '8';
		if (modelo == 128)
			descripcion[i++] = '8';
		descripcion[i++] = 'K';
		descripcion[i] = 0;
	}
	(void)nada;
	return 0;
}

void zx_formato(const char *x)
{
	formato = 0;
	if (!x)
		return;
	if ((x[0] | 32) == 'z' && (x[1] | 32) == '8')
		formato = 1;
	else if ((x[0] | 32) == 's' && (x[1] | 32) == 'n')
		formato = 2;
	else if ((x[0] | 32) == 't' && (x[1] | 32) == 'a')
		formato = 3;
	else if ((x[0] | 32) == 't' && (x[1] | 32) == 'z')
		formato = 4;
}

void zx_teclas(const c_u8 f[8]) { memcpy(filas_teclas, f, 8); }

int zx_pon_roms(const c_u8 *r48, const c_u8 *r0, const c_u8 *r1)
{
	hay48 = hay128 = 0;
	if (r0 && r1) {
		memcpy(rom0, r0, 16384);
		memcpy(rom1, r1, 16384);
		hay128 = 1;
	}
	if (r48 || r1) {
		memcpy(rom48, r48 ? r48 : r1, 16384);
		hay48 = 1;
	}
	con_rom = modelo == 128 ? hay128 : hay48;
	return (hay48 ? ZX_HAY_48 : 0) | (hay128 ? ZX_HAY_128 : 0);
}

int zx_con_rom(void) { return con_rom; }

static int opcion(const char *c, int v)
{
	if (!strcmp(c, "joystick")) {
		if (v >= 0 && v <= 2)
			joystick = v;
		return 1;
	}
	if (!strcmp(c, "contencion")) {
		if (v == 0 || v == 1)
			contencion = v;
		mapea();
		return contencion;
	}
	if (!strcmp(c, "modelo")) {
		if (v == 48 || v == 128)
			modelo_pedido = v;
		return modelo;
	}
	return 0;
}

static const c_u32 *imagen_f(void) { return imagen; }
static const c_u8 *puntos_f(void) { return puntos; }
static c_u32 hz_mil(void) { return modelo == 128 ? 50021 : 50080; }
static c_u8 *pila(c_u32 *n) { *n = 0; return 0; }
static c_u32 pila_cambios(void) { return 0; }
static const char *describe(void) { return descripcion[0] ? descripcion : "sin nada"; }

const struct consola consola_zx = {
	"Hispa-Spectrum", "Z80", AN, AL, cargar, reiniciar, cuadro, imagen_f, puntos_f, hz_mil,
	sonido_hz, sonido, pila, pila_cambios, opcion, describe,
};
