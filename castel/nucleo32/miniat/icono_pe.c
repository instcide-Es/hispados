/* icono_pe.c - el icono de un programa de Windows o de un .ICO, sin fiarse
 * de nada de lo que trae el archivo (icono_pe.h).
 *
 * Lo que se lee, y hasta dónde:
 *   - la cabecera de DOS (MZ) y su e_lfanew: «PE\0\0» (Windows de 32 o 64
 *     bits), «NE» (Windows 3.x) o nada más (DOS);
 *   - la cabecera del PE, la opcional (PE32 o PE32+) y su directorio de
 *     recursos, y hasta 96 secciones (para pasar de RVA a la posición);
 *   - el árbol de recursos a tres niveles fijos (tipo, nombre, idioma: el
 *     primero), como mucho 4096 entradas por directorio: RT_GROUP_ICON, el
 *     primero; de sus imágenes, la más cercana a 32 y a 16 (mejor de más
 *     que de menos, y de más colores), y su RT_ICON;
 *   - la imagen: BMP de 1, 4, 8, 24 o 32 bits (con su máscara o con su
 *     canal alfa), o un PNG (hasta 256 x 256), y como mucho 1 MB.
 * Toda cuenta con lo del archivo se hace restando (a <= largo y n <= largo - a),
 * nunca sumando lo que viene de fuera.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "icono_pe.h"

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

#define FALLO 0xFFFFFFFFu
#define CUALQUIERA 0xFFFFFFFFu
#define MAX_LADO 256u
#define MAX_IMAGEN (1u << 20)           /* lo que puede medir la imagen de un icono */
#define MAX_GRUPO (6u + 14u * 256u)     /* un RT_GROUP_ICON con 256 imágenes */
#define MAX_SECCIONES 96u
#define MAX_ENTRADAS 4096u              /* las que se miran de un directorio de recursos */
#define MAX_INTENTOS 6u                 /* imágenes que se prueban si la elegida no se lee */

static u32 l16(const u8 *p)
{
	return (u32)p[0] | (u32)p[1] << 8;
}

static u32 l32(const u8 *p)
{
	return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

static u32 b32(const u8 *p)
{
	return (u32)p[3] | (u32)p[2] << 8 | (u32)p[1] << 16 | (u32)p[0] << 24;
}

/* n octetos desde pos, todos o nada */
static int lee(const Fuente *f, u32 pos, void *b, u32 n)
{
	if (pos > f->largo || n > f->largo - pos)
		return 0;
	if (n == 0)
		return 1;
	return f->lee(f->ctx, pos, b, n) == n;
}

/* ===================================================================== */
/*  La imagen de un icono: a 0xAARRGGBB, de w x h                         */
/* ===================================================================== */

/* lo de un BMP de icono (BITMAPINFOHEADER, la imagen y la máscara) */
static u32 *de_bmp(const u8 *d, u32 n, u32 *an, u32 *al)
{
	u32 hs, w, hh, h, bpp, comp, npal, xs, ms, xo, xt, mo, x, y, i, *p;
	int con_mascara, con_alfa = 0;
	const u8 *pal, *fila, *mfila;

	if (n < 40)
		return NULL;
	hs = l32(d);
	if (hs < 40 || hs > 1024 || hs > n)
		return NULL;
	w = l32(d + 4);
	hh = l32(d + 8);
	bpp = l16(d + 14);
	comp = l32(d + 16);
	/* (como enteros con signo: lo negativo, al ser > 0x7FFFFFFF, no pasa) */
	if (w == 0 || w > MAX_LADO || hh == 0 || hh > 2 * MAX_LADO)
		return NULL;
	h = hh / 2;                     /* la imagen y la máscara, una encima de otra */
	if (h == 0)
		return NULL;
	if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32)
		return NULL;
	if (!(comp == 0 || (comp == 3 && bpp == 32)))
		return NULL;
	npal = 0;
	if (bpp <= 8) {
		npal = l32(d + 32);
		if (npal == 0)
			npal = 1u << bpp;
		if (npal > 256)
			return NULL;
	}
	if (npal * 4 > n - hs)
		return NULL;
	pal = d + hs;
	xo = hs + npal * 4;             /* <= 1024 + 1024 */
	xs = (w * bpp + 31) / 32 * 4;   /* <= 1024 */
	ms = (w + 31) / 32 * 4;         /* <= 32 */
	xt = xs * h;                    /* <= 256 K */
	if (xt > n - xo)
		return NULL;
	mo = xo + xt;
	con_mascara = ms * h <= n - mo;
	p = malloc(w * h * 4);
	if (!p)
		return NULL;
	for (y = 0; y < h; y++) {
		fila = d + xo + (h - 1 - y) * xs;       /* de abajo arriba */
		mfila = con_mascara ? d + mo + (h - 1 - y) * ms : NULL;
		for (x = 0; x < w; x++) {
			u32 c = 0, a = 255;

			switch (bpp) {
			case 32:
				c = (u32)fila[x * 4 + 2] << 16 | (u32)fila[x * 4 + 1] << 8 | fila[x * 4];
				a = fila[x * 4 + 3];
				if (a)
					con_alfa = 1;
				break;
			case 24:
				c = (u32)fila[x * 3 + 2] << 16 | (u32)fila[x * 3 + 1] << 8 | fila[x * 3];
				break;
			default:
				i = (u32)fila[x * bpp / 8] >> (8 - bpp - (x * bpp) % 8) & ((1u << bpp) - 1);
				if (i < npal)
					c = (u32)pal[i * 4 + 2] << 16 | (u32)pal[i * 4 + 1] << 8 | pal[i * 4];
				break;
			}
			if (bpp != 32 && mfila && (mfila[x / 8] >> (7 - x % 8) & 1))
				a = 0;
			p[y * w + x] = a << 24 | c;
		}
	}
	/* los de 32 bits sin alfa (los de antes de Windows XP): con su máscara */
	if (bpp == 32 && !con_alfa)
		for (y = 0; y < h; y++) {
			mfila = con_mascara ? d + mo + (h - 1 - y) * ms : NULL;
			for (x = 0; x < w; x++) {
				u32 a = mfila && (mfila[x / 8] >> (7 - x % 8) & 1) ? 0 : 255;

				p[y * w + x] = a << 24 | (p[y * w + x] & 0xFFFFFF);
			}
		}
	*an = w;
	*al = h;
	return p;
}

/* un PNG dentro del icono (los de Windows Vista en adelante, los de 256) */
static u32 *de_png(const u8 *d, u32 n, u32 *an, u32 *al)
{
	u32 w, h, i, *p;
	int iw = 0, ih = 0;
	u8 *rgba;

	if (n < 33 || memcmp(d + 12, "IHDR", 4))
		return NULL;
	w = b32(d + 16);
	h = b32(d + 20);
	if (w == 0 || h == 0 || w > MAX_LADO || h > MAX_LADO)
		return NULL;
	rgba = icono_png(d, n, &iw, &ih);
	if (!rgba)
		return NULL;
	if ((u32)iw != w || (u32)ih != h) {
		free(rgba);
		return NULL;
	}
	p = malloc(w * h * 4);
	if (p)
		for (i = 0; i < w * h; i++)
			p[i] = (u32)rgba[i * 4 + 3] << 24 | (u32)rgba[i * 4] << 16 | (u32)rgba[i * 4 + 1] << 8 | rgba[i * 4 + 2];
	free(rgba);
	*an = w;
	*al = h;
	return p;
}

static u32 *decodifica(const u8 *d, u32 n, u32 *an, u32 *al)
{
	if (n >= 8 && !memcmp(d, "\x89PNG\r\n\x1a\n", 8))
		return de_png(d, n, an, al);
	return de_bmp(d, n, an, al);
}

/* de w x h a t x t (la media de lo que le toca, pesada por lo que se ve) */
static void escala(const u32 *s, u32 w, u32 h, u32 *o, u32 t)
{
	u32 x, y, xx, yy;

	for (y = 0; y < t; y++) {
		u32 y0 = y * h / t, y1 = (y + 1) * h / t;

		if (y1 <= y0)
			y1 = y0 + 1;
		for (x = 0; x < t; x++) {
			u32 x0 = x * w / t, x1 = (x + 1) * w / t;
			u32 sa = 0, sr = 0, sg = 0, sb = 0, k = 0;

			if (x1 <= x0)
				x1 = x0 + 1;
			for (yy = y0; yy < y1; yy++)
				for (xx = x0; xx < x1; xx++) {
					u32 c = s[yy * w + xx], a = c >> 24;

					sa += a;
					sr += (c >> 16 & 255) * a;
					sg += (c >> 8 & 255) * a;
					sb += (c & 255) * a;
					k++;
				}
			if (sa == 0)
				o[y * t + x] = 0;
			else
				o[y * t + x] = (sa / k) << 24 | (sr / sa) << 16 | (sg / sa) << 8 | (sb / sa);
		}
	}
}

/* ===================================================================== */
/*  Elegir la imagen: la más cercana a t (de más mejor que de menos)      */
/* ===================================================================== */
typedef struct {
	u32 lado, bpp;
} Cand;

static u32 nota(const Cand *c, u32 t)
{
	u32 d = c->lado >= t ? c->lado - t : (t - c->lado) * 4;
	u32 b = c->bpp > 32 ? 0 : c->bpp;

	return d * 64 + (32 - b);
}

/* el orden en que se prueban: idx[0] el mejor (hasta MAX_INTENTOS) */
static u32 ordena(const Cand *c, u32 n, u32 t, u32 *idx)
{
	u32 i, j, k, m = 0;

	for (i = 0; i < n; i++) {
		u32 v = nota(&c[i], t);

		for (j = 0; j < m && nota(&c[idx[j]], t) <= v; j++)
			;
		if (j >= MAX_INTENTOS)
			continue;
		if (m < MAX_INTENTOS)
			m++;
		for (k = m - 1; k > j; k--)
			idx[k] = idx[k - 1];
		idx[j] = i;
	}
	return m;
}

static void cand_de(const u8 *e, Cand *c)
{
	u32 cc = e[2];

	c->lado = e[0] ? e[0] : 256;
	c->bpp = l16(e + 6);
	if (c->bpp == 0)
		c->bpp = cc == 2 ? 1 : cc == 16 ? 4 : 8;
}

/* ===================================================================== */
/*  Un .ICO                                                               */
/* ===================================================================== */
static int de_ico(const Fuente *f, u32 *p32, u32 *p16)
{
	u8 cab[6], *dir;
	Cand c[256];
	u32 n, i, k, m, idx[MAX_INTENTOS], t, *out, lados[2] = { 32, 16 };
	int hecho[2] = { 0, 0 };

	if (!lee(f, 0, cab, 6) || l16(cab) != 0 || l16(cab + 2) != 1)
		return 0;
	n = l16(cab + 4);
	if (n == 0 || n > 256)
		return 0;
	dir = malloc(n * 16);
	if (!dir)
		return 0;
	if (!lee(f, 6, dir, n * 16)) {
		free(dir);
		return 0;
	}
	for (i = 0; i < n; i++)
		cand_de(dir + i * 16, &c[i]);
	for (k = 0; k < 2; k++) {
		t = lados[k];
		out = k ? p16 : p32;
		m = ordena(c, n, t, idx);
		for (i = 0; i < m && !hecho[k]; i++) {
			const u8 *e = dir + idx[i] * 16;
			u32 tam = l32(e + 8), pos = l32(e + 12), w, h, *img;
			u8 *b;

			if (tam == 0 || tam > MAX_IMAGEN || pos > f->largo || tam > f->largo - pos)
				continue;
			b = malloc(tam);
			if (!b)
				continue;
			if (lee(f, pos, b, tam) && (img = decodifica(b, tam, &w, &h)) != NULL) {
				escala(img, w, h, out, t);
				hecho[k] = 1;
				free(img);
			}
			free(b);
		}
	}
	free(dir);
	return hecho[0] && hecho[1];
}

/* ===================================================================== */
/*  Un ejecutable                                                         */
/* ===================================================================== */
typedef struct {
	u32 va, vtam, raw, rawtam;
} Seccion;

typedef struct {
	const Fuente *f;
	Seccion s[MAX_SECCIONES];
	u32 ns;
	u32 rsrc, rsrc_tam;
} Pe;

/* dónde están en el archivo los n octetos de la RVA rva (FALLO si no enteros) */
static u32 rva_pos(const Pe *pe, u32 rva, u32 n)
{
	u32 i, d, lim, pos;

	for (i = 0; i < pe->ns; i++) {
		const Seccion *s = &pe->s[i];

		if (rva < s->va)
			continue;
		d = rva - s->va;
		lim = s->rawtam;
		if (s->vtam && s->vtam < lim)
			lim = s->vtam;
		if (d >= lim)
			continue;
		if (n > lim - d)
			return FALLO;
		if (s->raw > pe->f->largo || d > pe->f->largo - s->raw)
			return FALLO;
		pos = s->raw + d;
		if (n > pe->f->largo - pos)
			return FALLO;
		return pos;
	}
	return FALLO;
}

static int rva_lee(const Pe *pe, u32 rva, void *b, u32 n)
{
	u32 pos = rva_pos(pe, rva, n);

	return pos != FALLO && lee(pe->f, pos, b, n);
}

/* n octetos en «rel» (desde el principio de los recursos) */
static int rel_lee(const Pe *pe, u32 rel, void *b, u32 n)
{
	if (rel > 0x7FFFFFFFu || n > 0x7FFFFFFFu)
		return 0;
	if (pe->rsrc_tam && (rel > pe->rsrc_tam || n > pe->rsrc_tam - rel))
		return 0;
	if (rel > 0xFFFFFFFFu - pe->rsrc)
		return 0;
	return rva_lee(pe, pe->rsrc + rel, b, n);
}

/* en el directorio de recursos de «dir», la entrada con ese número
 * (CUALQUIERA: la primera que sea de la clase pedida); sub: que sea otro
 * directorio (si no, un dato). Da su desplazamiento, o FALLO */
static u32 busca(const Pe *pe, u32 dir, u32 id, int sub)
{
	u8 h[16], e[8];
	u32 n, i, nombre, o;

	if (!rel_lee(pe, dir, h, 16))
		return FALLO;
	n = l16(h + 12) + l16(h + 14);
	if (n > MAX_ENTRADAS)
		n = MAX_ENTRADAS;
	for (i = 0; i < n; i++) {
		if (dir > 0x7FFFFFFFu - 16 - i * 8 || !rel_lee(pe, dir + 16 + i * 8, e, 8))
			return FALLO;
		nombre = l32(e);
		o = l32(e + 4);
		if (id != CUALQUIERA && ((nombre & 0x80000000u) || nombre != id))
			continue;
		if (((o & 0x80000000u) != 0) != (sub != 0)) {
			if (id == CUALQUIERA)
				continue;
			return FALLO;
		}
		o &= 0x7FFFFFFFu;
		if (sub && o == dir)    /* (uno que se apunta a sí mismo) */
			return FALLO;
		return o;
	}
	return FALLO;
}

/* el dato (su RVA y lo que mide) del recurso tipo/nombre (el primer idioma) */
static int recurso(const Pe *pe, u32 tipo, u32 nombre, u32 *rva, u32 *tam)
{
	u32 a, b, c;
	u8 e[16];

	a = busca(pe, 0, tipo, 1);
	if (a == FALLO)
		return 0;
	b = busca(pe, a, nombre, 1);
	if (b == FALLO)
		return 0;
	c = busca(pe, b, CUALQUIERA, 0);
	if (c == FALLO || !rel_lee(pe, c, e, 16))
		return 0;
	*rva = l32(e);
	*tam = l32(e + 4);
	return 1;
}

static int de_pe(Pe *pe, u32 *p32, u32 *p16)
{
	u32 rva, tam, n, i, k, m, idx[MAX_INTENTOS], *out, lados[2] = { 32, 16 };
	u8 *g;
	Cand c[256];
	int hecho[2] = { 0, 0 };

	if (!recurso(pe, 14, CUALQUIERA, &rva, &tam))    /* RT_GROUP_ICON, el primero */
		return 0;
	if (tam < 6 || tam > MAX_GRUPO)
		return 0;
	g = malloc(tam);
	if (!g)
		return 0;
	if (!rva_lee(pe, rva, g, tam)) {
		free(g);
		return 0;
	}
	n = l16(g + 4);
	if (l16(g + 2) != 1 || n == 0 || n > 256 || n * 14 > tam - 6) {
		free(g);
		return 0;
	}
	for (i = 0; i < n; i++)
		cand_de(g + 6 + i * 14, &c[i]);
	for (k = 0; k < 2; k++) {
		out = k ? p16 : p32;
		m = ordena(c, n, lados[k], idx);
		for (i = 0; i < m && !hecho[k]; i++) {
			u32 id = l16(g + 6 + idx[i] * 14 + 12), irva, itam, w, h, *img;
			u8 *b;

			if (!recurso(pe, 3, id, &irva, &itam))  /* RT_ICON */
				continue;
			if (itam == 0 || itam > MAX_IMAGEN)
				continue;
			b = malloc(itam);
			if (!b)
				continue;
			if (rva_lee(pe, irva, b, itam) && (img = decodifica(b, itam, &w, &h)) != NULL) {
				escala(img, w, h, out, lados[k]);
				hecho[k] = 1;
				free(img);
			}
			free(b);
		}
	}
	free(g);
	return hecho[0] && hecho[1];
}

int icono_de_archivo(const Fuente *f, int es_ico, u32 *p32, u32 *p16)
{
	u8 mz[64], sig[4], coff[20], opt[240], sec[40];
	u32 lf, nopt, ns, dd, nrva, sp, i;
	Pe *pe;
	int r;

	if (es_ico)
		return de_ico(f, p32, p16) ? ICP_ICONO : ICP_NADA;
	if (!lee(f, 0, mz, 2) || !((mz[0] == 'M' && mz[1] == 'Z') || (mz[0] == 'Z' && mz[1] == 'M')))
		return ICP_NADA;
	if (!lee(f, 0, mz, 64))
		return ICP_DOS;                         /* un MZ diminuto: de DOS */
	lf = l32(mz + 0x3C);
	if (lf < 4 || !lee(f, lf, sig, 2))
		return ICP_DOS;
	if (sig[0] == 'N' && sig[1] == 'E')
		return ICP_WIN16;
	if (!lee(f, lf, sig, 4) || memcmp(sig, "PE\0\0", 4))
		return ICP_DOS;
	if (lf > f->largo - 4 || !lee(f, lf + 4, coff, 20))
		return ICP_WINDOWS;
	ns = l16(coff + 2);
	nopt = l16(coff + 16);
	if (ns > MAX_SECCIONES)
		ns = MAX_SECCIONES;
	memset(opt, 0, sizeof opt);
	if (lf > f->largo - 24 || !lee(f, lf + 24, opt, nopt < sizeof opt ? nopt : sizeof opt))
		return ICP_WINDOWS;
	if (l16(opt) == 0x10B) {
		dd = 96;
		nrva = l32(opt + 92);
	} else if (l16(opt) == 0x20B) {
		dd = 112;
		nrva = l32(opt + 108);
	} else
		return ICP_WINDOWS;
	if (nrva < 3 || nopt < dd + 24)
		return ICP_WINDOWS;
	pe = malloc(sizeof *pe);
	if (!pe)
		return ICP_WINDOWS;
	memset(pe, 0, sizeof *pe);
	pe->f = f;
	pe->rsrc = l32(opt + dd + 16);
	pe->rsrc_tam = l32(opt + dd + 20);
	if (pe->rsrc == 0) {
		free(pe);
		return ICP_WINDOWS;
	}
	/* las secciones: lf + 24 + nopt, sin dar la vuelta */
	sp = lf + 24;                           /* (lf <= largo - 24: mirado arriba) */
	for (i = 0; i < ns; i++) {
		if (nopt > f->largo - sp || i * 40 > f->largo - sp - nopt)
			break;
		if (!lee(f, sp + nopt + i * 40, sec, 40))
			break;
		pe->s[pe->ns].vtam = l32(sec + 8);
		pe->s[pe->ns].va = l32(sec + 12);
		pe->s[pe->ns].rawtam = l32(sec + 16);
		pe->s[pe->ns].raw = l32(sec + 20);
		pe->ns++;
	}
	r = de_pe(pe, p32, p16);
	free(pe);
	return r ? ICP_ICONO : ICP_WINDOWS;
}
