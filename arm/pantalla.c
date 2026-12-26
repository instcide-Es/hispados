/* pantalla.c - la pantalla (HDMI) por el buzón de la GPU: se pide un
 * framebuffer de 32 bits por punto del tamaño que diga monitor_lee() (la
 * señal HDMI, la del monitor o la segura), y se pinta encima con la
 * letra de la familia (letra.h), que lleva tildes, eñes, ¿ y ¡.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"
#include "letra.h"

Pantalla pant;
static u32 fb_dir;

u32 pantalla_direccion(void) { return fb_dir; }

int pantalla_inicia(u32 ancho, u32 alto)
{
	static volatile u32 __attribute__((aligned(16))) m[36];
	int i = 0;
	m[i++] = 0;			/* tamaño, al final */
	m[i++] = 0;
	m[i++] = 0x00048003; m[i++] = 8; m[i++] = 0; m[i++] = ancho; m[i++] = alto; /* físico */
	m[i++] = 0x00048004; m[i++] = 8; m[i++] = 0; m[i++] = ancho; m[i++] = alto; /* virtual */
	m[i++] = 0x00048009; m[i++] = 8; m[i++] = 0; m[i++] = 0; m[i++] = 0;        /* desplaz. */
	m[i++] = 0x00048005; m[i++] = 4; m[i++] = 0; m[i++] = 32;                   /* 32 bpp */
	m[i++] = 0x00048006; m[i++] = 4; m[i++] = 0; m[i++] = 1;                    /* RGB */
	int ped = i;
	m[i++] = 0x00040001; m[i++] = 8; m[i++] = 0; m[i++] = 4096; m[i++] = 0;     /* reservar */
	int paso = i;
	m[i++] = 0x00040008; m[i++] = 4; m[i++] = 0; m[i++] = 0;                    /* paso */
	m[i++] = 0;
	m[0] = (u32)i * 4;
	if (!buzon_llama(m))
		return 0;
	u32 dir = m[ped + 3] & 0x3FFFFFFF;	/* de la GPU a la del procesador */
	if (!dir || m[20] != 32)		/* m[17..20]: la etiqueta de los bpp */
		return 0;
	pant.ancho = m[5];
	pant.alto = m[6];
	pant.paso = m[paso + 3] / 4;
	pant.rgb = m[24] == 1;		/* m[21..24]: el orden de los colores */
	pant.pix = (u32 *)(usize)dir;
	fb_dir = dir;
	if (!pant.ancho || !pant.alto || pant.paso < pant.ancho)
		return 0;
	return 1;
}

u32 color(u32 r, u32 g, u32 b)
{
	return pant.rgb ? (0xFF000000u | (b << 16) | (g << 8) | r)
			: (0xFF000000u | (r << 16) | (g << 8) | b);
}

void rect(int x, int y, int w, int h, u32 c)
{
	if (!pant.pix)
		return;
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > (int)pant.ancho) w = (int)pant.ancho - x;
	if (y + h > (int)pant.alto) h = (int)pant.alto - y;
	for (int j = 0; j < h; j++) {
		volatile u32 *p = pant.pix + (usize)(y + j) * pant.paso + x;
		for (int k = 0; k < w; k++)
			p[k] = c;
	}
}

/* el siguiente punto de código de una cadena UTF-8 (lo mal formado, «?») */
static u32 utf8(const char **ps)
{
	const u8 *s = (const u8 *)*ps;
	u32 c = *s++;
	int n = 0;
	if (c >= 0xF0) { c &= 7; n = 3; }
	else if (c >= 0xE0) { c &= 15; n = 2; }
	else if (c >= 0xC0) { c &= 31; n = 1; }
	else if (c >= 0x80) c = '?';
	while (n-- > 0) {
		if ((*s & 0xC0) != 0x80) { c = '?'; break; }
		c = (c << 6) | (*s++ & 63);
	}
	*ps = (const char *)s;
	return c;
}

static u8 codigo(u32 u)
{
	if (u < 0x80)
		return (u8)u;
	int a = 0, b = (int)(sizeof letra_unicode / sizeof letra_unicode[0]) - 1;
	while (a <= b) {
		int m = (a + b) / 2;
		if (letra_unicode[m].u == u) return letra_unicode[m].c;
		if (letra_unicode[m].u < u) a = m + 1; else b = m - 1;
	}
	return '?';
}

int texto_ancho(const char *s, int e)
{
	int n = 0;
	while (*s) { utf8(&s); n++; }
	return n * 8 * e;
}

static void pinta_codigo(int x, int y, u8 c, int e, u32 tinta, u32 fondo)
{
	const u8 *g = letra8x16[c];
	if (x < 0 || x + 8 * e > (int)pant.ancho)
		return;
	for (int fila = 0; fila < 16 * e && y + fila < (int)pant.alto; fila++) {
		if (y + fila < 0)
			continue;
		u8 bits = g[fila / e];
		volatile u32 *p = pant.pix + (usize)(y + fila) * pant.paso + x;
		for (int col = 0; col < 8 * e; col++)
			p[col] = (bits & (0x80 >> (col / e))) ? tinta : fondo;
	}
}

void letra_pinta(int x, int y, u32 unicode, int e, u32 tinta, u32 fondo)
{
	if (pant.pix)
		pinta_codigo(x, y, codigo(unicode), e, tinta, fondo);
}

int texto(int x, int y, const char *s, int e, u32 tinta, u32 fondo)
{
	if (!pant.pix)
		return x;
	while (*s) {
		u8 c = codigo(utf8(&s));
		if (x + 8 * e > (int)pant.ancho)
			break;
		pinta_codigo(x, y, c, e, tinta, fondo);
		x += 8 * e;
	}
	return x;
}
