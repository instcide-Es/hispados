/* msimg32.c - WIN32.BIN (INSTALA): MSIMG32.DLL y lo de GDI32 que pedía el
 * instalador de Carlos (Inno Setup 5 en Unicode, 11/12/2026).
 *
 *   - MSIMG32: AlphaBlend (la transparencia constante y la de cada punto, con
 *     el alfa premultiplicado, como dice MSDN; estirando si hace falta),
 *     TransparentBlt (la de GDI32 de siempre) y GradientFill (rectángulos en
 *     horizontal y en vertical, y triángulos);
 *   - GDI32: GdiAlphaBlend y GdiGradientFill (las mismas), ExtFloodFill y
 *     FloodFill (rellenar hasta un borde o lo que es de un color, con la
 *     brocha del DC), LineDDA (los puntos de una recta, para la función del
 *     programa), GetDCOrgEx (dónde cae el DC en la pantalla),
 *     GetTextExtentPointW, EnumFontsW y EnumFontFamilies(Ex)W, y las letras
 *     de los archivos: AddFontResource(Ex) lee el .TTF, el .OTF, la colección
 *     .TTC o el .FON y apunta sus caras (las enumeran EnumFonts...); dibujar,
 *     se dibuja con la letra de siempre (como hace Windows con una cara que
 *     no tiene: la sustituye).
 * Sala limpia: de la documentación pública de Win32 y del formato TrueType
 * (la tabla «name»); nada de Wine ni de ReactOS.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ventanas.h"
#include "k32.h"

#define API(t) t WINAPI
Dc *dc(HDC h);
const Region *dc_clip(Dc *d);
int dc_lee(Dc *d, i32 x, i32 y, u32 *v);
int dc_pon(Dc *d, const Region *c, i32 x, i32 y, u32 v);
void dc_limites(Dc *d, i32 *x0, i32 *y0, i32 *x1, i32 *y1);
void dc_ensucia(Dc *d);
u32 dc_brocha(Dc *d);
u32 rgb(COLORREF c);
BOOL WINAPI ClientToScreen(HWND h, POINT *p);
BOOL WINAPI TransparentBlt(HDC hd, i32 xd, i32 yd, i32 wd, i32 hd_, HDC hs, i32 xs, i32 ys, i32 ws, i32 hs_, u32 clave);
BOOL WINAPI GetTextExtentPoint32W(HDC h, const WCHAR *t, i32 n, SIZE *s);
u32 WINAPI GetFileAttributesA(const char *n);

/* == MSIMG32 == */
/* ---------------------------------------------------------------------------
 *  AlphaBlend
 * ------------------------------------------------------------------------- */
/* BLENDFUNCTION, por valor: BlendOp (AC_SRC_OVER, 0), BlendFlags (0),
 * SourceConstantAlpha y AlphaFormat (AC_SRC_ALPHA, 1: el alfa de cada punto,
 * premultiplicado) */
API(BOOL) AlphaBlend(HDC hd, i32 xd, i32 yd, i32 wd, i32 hd_, HDC hs, i32 xs, i32 ys, i32 ws, i32 hs_, u32 bf)
{
	Dc *d = dc(hd), *s = dc(hs);
	u32 op = bf & 0xFF, sca = (bf >> 16) & 0xFF, fmt_ = (bf >> 24) & 0xFF;
	const Region *c;
	i32 x, y, x0a, y0a, x1a, y1a;
	if (!d || !s || !d->s || !s->s) {
		pon_error(6);
		return FALSE;
	}
	/* lo que no vale: tamaños negativos, salirse del origen, otra operación */
	if (op != 0 || wd < 0 || hd_ < 0 || ws < 0 || hs_ < 0 || xs < 0 || ys < 0 ||
	    ws > s->s->an - xs || hs_ > s->s->al - ys || (fmt_ & ~1u)) {      /* (AUDITORÍA 0.8.25) restando */
		pon_error(87);
		return FALSE;
	}
	if (!wd || !hd_ || !ws || !hs_)
		return TRUE;
	if ((fmt_ & 1) && s->s->bpp != 32) {
		pon_error(87);                 /* (el alfa de cada punto pide 32 bits) */
		return FALSE;
	}
	c = dc_clip(d);
	/* (AUDITORÍA 0.8.25) solo lo que cae en el destino (con un ancho de
	 * 2^31, eran miles de millones de vueltas), y en 64 bits */
	{
		i32 lx0, ly0, lx1, ly1;
		dc_limites(d, &lx0, &ly0, &lx1, &ly1);
		x0a = (i64)lx0 > (i64)xd ? (i32)((i64)lx0 - xd) : 0;
		y0a = (i64)ly0 > (i64)yd ? (i32)((i64)ly0 - yd) : 0;
		x1a = (i64)xd + wd > lx1 ? (i32)((i64)lx1 - xd) : wd;
		y1a = (i64)yd + hd_ > ly1 ? (i32)((i64)ly1 - yd) : hd_;
	}
	for (y = y0a; y < y1a; y++)
		for (x = x0a; x < x1a; x++) {
			u32 sp, dp, r, g, b, a;
			i32 ox = xs + (i32)((i64)x * ws / wd), oy = ys + (i32)((i64)y * hs_ / hd_);
			if (!dc_lee(s, ox, oy, &sp) || !dc_lee(d, xd + x, yd + y, &dp))
				continue;
			if (fmt_ & 1) {
				/* premultiplicado: S' = S·SCA/255; D = S' + D·(255 − A')/255 */
				u32 sr = ((sp >> 16) & 255) * sca / 255, sg = ((sp >> 8) & 255) * sca / 255, sb = (sp & 255) * sca / 255;
				u32 sa = (sp >> 24) * sca / 255, q = 255 - sa;
				r = sr + ((dp >> 16) & 255) * q / 255;
				g = sg + ((dp >> 8) & 255) * q / 255;
				b = sb + (dp & 255) * q / 255;
				a = sa + (dp >> 24) * q / 255;
			} else {
				u32 q = 255 - sca;
				r = (((sp >> 16) & 255) * sca + ((dp >> 16) & 255) * q) / 255;
				g = (((sp >> 8) & 255) * sca + ((dp >> 8) & 255) * q) / 255;
				b = ((sp & 255) * sca + (dp & 255) * q) / 255;
				a = ((sp >> 24) * sca + (dp >> 24) * q) / 255;
			}
			dc_pon(d, c, xd + x, yd + y, (MIN(a, 255u) << 24) | (MIN(r, 255u) << 16) | (MIN(g, 255u) << 8) | MIN(b, 255u));
		}
	dc_ensucia(d);
	return TRUE;
}
/* EXPORTA TransparentBlt=TransparentBlt */

/* ---------------------------------------------------------------------------
 *  GradientFill
 * ------------------------------------------------------------------------- */
/* TRIVERTEX: x, y y el color en 16 bits por canal (R, G, B, A) */
typedef struct { i32 x, y; u16 r, g, b, a; } TRIVERTEX;
static u32 mezcla(const TRIVERTEX *a, const TRIVERTEX *b, i64 k, i64 n)
{
	u32 r, g, bl, al;
	if (n <= 0)
		n = 1;
	r = (u32)(((i64)a->r * (n - k) + (i64)b->r * k) / n) >> 8;
	g = (u32)(((i64)a->g * (n - k) + (i64)b->g * k) / n) >> 8;
	bl = (u32)(((i64)a->b * (n - k) + (i64)b->b * k) / n) >> 8;
	al = (u32)(((i64)a->a * (n - k) + (i64)b->a * k) / n) >> 8;
	return (al << 24) | (r << 16) | (g << 8) | bl;
}
static i64 area2(i64 ax, i64 ay, i64 bx, i64 by, i64 cx, i64 cy) { return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax); }   /* (AUDITORÍA 0.8.25) en 64 bits */
API(BOOL) GradientFill(HDC h, const TRIVERTEX *v, u32 nv, const void *malla, u32 nm, u32 modo)
{
	Dc *d = dc(h);
	const Region *c;
	u32 k;
	i32 lx0, ly0, lx1, ly1;
	if (!d || !d->s) {
		pon_error(6);
		return FALSE;
	}
	if (!v || !malla || modo > 2) {
		pon_error(87);
		return FALSE;
	}
	c = dc_clip(d);
	dc_limites(d, &lx0, &ly0, &lx1, &ly1);
	for (k = 0; k < nm; k++) {
		if (modo < 2) {
			/* GRADIENT_RECT: los dos vértices (arriba a la izquierda y abajo a la derecha) */
			const u32 *g = (const u32 *)malla + 2 * k;
			const TRIVERTEX *a, *b;
			i32 x0, y0, x1, y1, x, y;
			if (g[0] >= nv || g[1] >= nv) {
				pon_error(87);
				return FALSE;
			}
			a = &v[g[0]];
			b = &v[g[1]];
			x0 = MIN(a->x, b->x); x1 = MAX(a->x, b->x);
			y0 = MIN(a->y, b->y); y1 = MAX(a->y, b->y);
			/* el color va del vértice de arriba a la izquierda al otro */
			if (a->x > b->x || (modo == 1 && a->y > b->y)) {
				const TRIVERTEX *t = a;
				a = b;
				b = t;
			}
			/* (AUDITORÍA 0.8.25) solo lo que cae en la superficie, y en 64 bits */
			for (y = MAX(y0, ly0); y < MIN(y1, ly1); y++)
				for (x = MAX(x0, lx0); x < MIN(x1, lx1); x++)
					dc_pon(d, c, x, y, modo == 0 ? mezcla(a, b, (i64)x - x0, (i64)x1 - x0) : mezcla(a, b, (i64)y - y0, (i64)y1 - y0));
		} else {
			/* GRADIENT_TRIANGLE: con las coordenadas baricéntricas */
			const u32 *g = (const u32 *)malla + 3 * k;
			const TRIVERTEX *a, *b, *e;
			i32 x0, y0, x1, y1, x, y;
			i64 t;
			if (g[0] >= nv || g[1] >= nv || g[2] >= nv) {
				pon_error(87);
				return FALSE;
			}
			a = &v[g[0]]; b = &v[g[1]]; e = &v[g[2]];
			t = area2(a->x, a->y, b->x, b->y, e->x, e->y);
			if (!t)
				continue;
			x0 = MIN(a->x, MIN(b->x, e->x)); x1 = MAX(a->x, MAX(b->x, e->x));
			y0 = MIN(a->y, MIN(b->y, e->y)); y1 = MAX(a->y, MAX(b->y, e->y));
			for (y = MAX(y0, ly0); y <= MIN(y1, ly1 - 1); y++)
				for (x = MAX(x0, lx0); x <= MIN(x1, lx1 - 1); x++) {
					i64 w0 = area2(b->x, b->y, e->x, e->y, x, y), w1 = area2(e->x, e->y, a->x, a->y, x, y), w2 = area2(a->x, a->y, b->x, b->y, x, y);
					u32 r, gg, bl, al;
					if ((t > 0 && (w0 < 0 || w1 < 0 || w2 < 0)) || (t < 0 && (w0 > 0 || w1 > 0 || w2 > 0)))
						continue;
					r = (u32)(((double)a->r * w0 + (double)b->r * w1 + (double)e->r * w2) / (double)t) >> 8;
					gg = (u32)(((double)a->g * w0 + (double)b->g * w1 + (double)e->g * w2) / (double)t) >> 8;
					bl = (u32)(((double)a->b * w0 + (double)b->b * w1 + (double)e->b * w2) / (double)t) >> 8;
					al = (u32)(((double)a->a * w0 + (double)b->a * w1 + (double)e->a * w2) / (double)t) >> 8;
					dc_pon(d, c, x, y, ((al & 255) << 24) | ((r & 255) << 16) | ((gg & 255) << 8) | (bl & 255));
				}
		}
	}
	dc_ensucia(d);
	return TRUE;
}
/* (lo que exporta MSIMG32 de Windows además: DllInitialize y vSetDdrawflag, sin uso) */
API(void) vSetDdrawflag(void) { }

/* == GDI32 == */
/* EXPORTA GdiAlphaBlend=AlphaBlend */
/* EXPORTA GdiGradientFill=GradientFill */

/* ---------------------------------------------------------------------------
 *  ExtFloodFill y FloodFill: por líneas, con una pila y lo visto
 * ------------------------------------------------------------------------- */
API(BOOL) ExtFloodFill(HDC h, i32 x, i32 y, COLORREF col, u32 tipo)
{
	Dc *d = dc(h);
	const Region *c;
	u32 v, ref = rgb(col) & 0xFFFFFF, tinta;
	i32 an, al, x0, y0, *pila, n = 0, cabe;
	u8 *visto;
	if (!d || !d->s)
		return FALSE;
	if (!dc_lee(d, x, y, &v))
		return FALSE;
	/* FLOODFILLBORDER (0): hasta el borde de ese color; FLOODFILLSURFACE (1): lo que es de ese color */
	if ((tipo == 0 && (v & 0xFFFFFF) == ref) || (tipo == 1 && (v & 0xFFFFFF) != ref) || tipo > 1)
		return FALSE;
	c = dc_clip(d);
	{
		/* el (0,0) de la superficie, en las coordenadas del DC: dc_lee(x0+i, y0+j) recorre toda la superficie */
		i32 a = 0, b = 0;
		u32 t;
		x0 = x; y0 = y;
		while (dc_lee(d, x0 - 1, y, &t))
			x0--;
		while (dc_lee(d, x, y0 - 1, &t))
			y0--;
		(void)a; (void)b;
	}
	an = d->s->an;
	al = d->s->al;
	visto = m_cero((u32)(an * al + 7) / 8);
	cabe = 4096;
	pila = m_pedir(cabe * 2 * sizeof(i32));
	if (!visto || !pila) {
		m_soltar(visto);
		m_soltar(pila);
		pon_error(8);
		return FALSE;
	}
	tinta = dc_brocha(d);
	pila[n++] = x;
	pila[n++] = y;
	while (n) {
		i32 py = pila[--n], px = pila[--n], i, ini, fin, k;
		/* ¿se rellena este punto? */
#define ENTRA(X, Y) (dc_lee(d, (X), (Y), &v) && !(visto[(((Y) - y0) * an + ((X) - x0)) >> 3] & (1 << ((((Y) - y0) * an + ((X) - x0)) & 7))) && \
		     (tipo == 0 ? (v & 0xFFFFFF) != ref : (v & 0xFFFFFF) == ref))
		if (!ENTRA(px, py))
			continue;
		ini = px;
		while (ENTRA(ini - 1, py))
			ini--;
		fin = px;
		while (ENTRA(fin + 1, py))
			fin++;
		for (i = ini; i <= fin; i++) {
			u32 o = (u32)((py - y0) * an + (i - x0));
			visto[o >> 3] |= 1 << (o & 7);
			dc_pon(d, c, i, py, tinta);
		}
		for (k = -1; k <= 1; k += 2)
			for (i = ini; i <= fin; i++)
				if (ENTRA(i, py + k) && (i == ini || !ENTRA(i - 1, py + k))) {
					if (n + 2 > 2 * cabe) {
						i32 *np = m_cambiar(pila, cabe * 4 * sizeof(i32));
						if (!np)
							break;
						pila = np;
						cabe *= 2;
					}
					pila[n++] = i;
					pila[n++] = py + k;
				}
#undef ENTRA
	}
	m_soltar(visto);
	m_soltar(pila);
	(void)al;
	dc_ensucia(d);
	return TRUE;
}
API(BOOL) FloodFill(HDC h, i32 x, i32 y, COLORREF col) { return ExtFloodFill(h, x, y, col, 0); }

/* LineDDA: cada punto de la recta, sin el último (como LineTo) */
typedef void (WINAPI *DDAPROC)(i32, i32, LPARAM);
API(BOOL) LineDDA(i32 x1, i32 y1, i32 x2, i32 y2, DDAPROC f, LPARAM lp)
{
	i32 dx = x2 - x1, dy = y2 - y1, adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy, sx_ = dx < 0 ? -1 : 1, sy_ = dy < 0 ? -1 : 1, e, k;
	if (!f)
		return FALSE;
	if (adx >= ady) {
		e = adx / 2;
		for (k = 0; k < adx; k++) {
			f(x1, y1, lp);
			x1 += sx_;
			e -= ady;
			if (e < 0) {
				y1 += sy_;
				e += adx;
			}
		}
	} else {
		e = ady / 2;
		for (k = 0; k < ady; k++) {
			f(x1, y1, lp);
			y1 += sy_;
			e -= adx;
			if (e < 0) {
				x1 += sx_;
				e += ady;
			}
		}
	}
	return TRUE;
}
/* GetDCOrgEx: el (0,0) de la superficie del DC, en la pantalla (en uno de memoria, 0,0) */
API(BOOL) GetDCOrgEx(HDC h, POINT *p)
{
	Dc *d = dc(h);
	if (!d || !p)
		return FALSE;
	p->x = d->origen_x;
	p->y = d->origen_y;
	if (d->w) {
		Wnd *r = raiz_de(d->w);
		POINT o = { 0, 0 }, e;
		if (r && r != escritorio) {
			ClientToScreen((HWND)r, &o);       /* lo de dentro de la ventana, en la pantalla */
			dentro_en_lienzo(r, &e);          /* y en el lienzo */
			p->x += o.x - e.x;
			p->y += o.y - e.y;
		}
	}
	return TRUE;
}
API(BOOL) GetTextExtentPointW(HDC h, const WCHAR *t, i32 n, SIZE *s) { return GetTextExtentPoint32W(h, t, n, s); }

/* ---------------------------------------------------------------------------
 *  Las letras de los archivos (AddFontResource)
 * ------------------------------------------------------------------------- */
#define MAX_LETRAS 64
static struct { char cara[32]; char archivo[128]; u32 veces; } letras[MAX_LETRAS];
static u32 n_letras;
const char *letra_anadida(u32 k) { return k < n_letras ? letras[k].cara : 0; }
static u16 be16(const u8 *p) { return (u16)(p[0] << 8 | p[1]); }
static u32 be32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
/* la familia (el nombre 1) de la tabla «name» de una cara TrueType u OpenType en «o» */
static int cara_ttf(const u8 *f, u32 tam, u32 o, char *d, u32 cabe)
{
	u32 nt, k, nm = 0, nl = 0;
	/* (AUDITORÍA 0.8.25) todo restando: el desplazamiento de una cara de un
	 * .TTC (0xFFFFFFF8) daba la vuelta en «o + 12» y se leía fuera */
	if (o > tam || tam - o < 12)
		return 0;
	nt = be16(f + o + 4);
	for (k = 0; k < nt && o + 12 + 16 * k + 16 <= tam; k++)
		if (!memcmp(f + o + 12 + 16 * k, "name", 4)) {
			nm = be32(f + o + 12 + 16 * k + 8);
			nl = be32(f + o + 12 + 16 * k + 12);
		}
	if (!nm || nm > tam || tam - nm < 6 || nl > tam - nm)
		return 0;
	{
		u32 cuantos = be16(f + nm + 2), base = nm + be16(f + nm + 4), mejor = 0xFFFFFFFF, puntos = 0;
		for (k = 0; k < cuantos && nm + 6 + 12 * k + 12 <= tam; k++) {
			const u8 *r = f + nm + 6 + 12 * k;
			u32 pl = be16(r), en = be16(r + 2), id = be16(r + 6), p;
			if (id != 1)
				continue;
			/* Windows (3) en inglés de EE. UU. antes; luego cualquier Windows; luego Mac Roman */
			p = pl == 3 && be16(r + 4) == 0x409 ? 3 : pl == 3 ? 2 : pl == 1 && en == 0 ? 1 : 0;
			if (p > puntos) {
				puntos = p;
				mejor = k;
			}
		}
		if (mejor == 0xFFFFFFFF)
			return 0;
		{
			const u8 *r = f + nm + 6 + 12 * mejor;
			u32 l = be16(r + 8), off = base + be16(r + 10), j, o2 = 0;
			if (off > tam || l > tam - off)
				return 0;
			/* (en UTF-16, de dos en dos: con un largo impar se leía uno más) */
			for (j = 0; (be16(r) == 3 ? j + 1 < l : j < l) && o2 + 1 < cabe; j += be16(r) == 3 ? 2 : 1)
				d[o2++] = be16(r) == 3 ? (char)de_uni(be16(f + off + j)) : (char)f[off + j];
			d[o2] = 0;
			return o2 > 0;
		}
	}
}
/* cuántas caras trae el archivo (y sus nombres) */
static u32 caras_de(const char *ruta, char caras[][32], u32 caben)
{
	char r[300];
	u32 fd, tam, n = 0;
	u8 *f;
	a437(r, ruta, sizeof r);
	fd = sys_abrir(r, 0);
	if (ES_ERROR(fd))
		return 0;
	tam = sys_largo(fd);
	f = tam >= 12 && tam < (32u << 20) ? m_pedir(tam) : 0;
	if (!f || sys_leer(fd, f, tam) != tam) {
		m_soltar(f);
		sys_cerrar(fd);
		return 0;
	}
	sys_cerrar(fd);
	if (be32(f) == 0x00010000 || !memcmp(f, "OTTO", 4) || !memcmp(f, "true", 4)) {
		if (cara_ttf(f, tam, 0, caras[0], 32))
			n = 1;
	} else if (!memcmp(f, "ttcf", 4)) {
		u32 k, nf = be32(f + 8);
		for (k = 0; k < nf && k < caben && 12 + 4 * k + 4 <= tam; k++)
			if (cara_ttf(f, tam, be32(f + 12 + 4 * k), caras[n], 32))
				n++;
	} else if (f[0] == 'M' && f[1] == 'Z' && tam >= 0x40) {
		/* un .FON (NE con letras de mapa de bits): la cara, de su FONTDIR (o su nombre).
		 * (AUDITORÍA 0.8.25) Con 0x40 octetos al menos (un «MZ» de 12 leía
		 * f + 0x3C fuera), y restando */
		u32 ne = *(u32 *)(f + 0x3C);
		if (ne < tam && tam - ne > 2 && f[ne] == 'N' && f[ne + 1] == 'E') {
			const char *b = strrchr(ruta, '\\');
			u32 k;
			copia_n(caras[0], b ? b + 1 : ruta, 32);
			for (k = 0; caras[0][k]; k++)
				if (caras[0][k] == '.')
					caras[0][k] = 0;
			n = 1;
		}
	}
	m_soltar(f);
	return n;
}
/* el archivo: tal cual, o en la carpeta de las letras (CSIDL_FONTS) */
static int ruta_letra(const char *n, char *d, u32 cabe)
{
	extern i32 WINAPI SHGetFolderPathA(HWND h, i32 c, HANDLE t, u32 f, char *d);
	char t[300];
	ruta_entera(n, d, cabe);
	if (GetFileAttributesA(d) != 0xFFFFFFFF)
		return 1;
	if (!strchr(n, '\\') && !SHGetFolderPathA(0, 0x14, 0, 0, t)) {
		fmt(d, cabe, "%s\\%s", t, n);
		return GetFileAttributesA(d) != 0xFFFFFFFF;
	}
	return 0;
}
API(i32) AddFontResourceExA(const char *n, u32 fl, void *r)
{
	char ruta[300], caras[16][32];
	u32 k, j, hechas;
	(void)fl;
	if (!n || r) {
		pon_error(87);
		return 0;
	}
	if (!ruta_letra(n, ruta, sizeof ruta)) {
		pon_error(2);
		return 0;
	}
	hechas = caras_de(ruta, caras, 16);
	if (!hechas) {
		pon_error(87);                  /* (no es una letra que se sepa leer) */
		return 0;
	}
	for (k = 0; k < hechas; k++) {
		for (j = 0; j < n_letras; j++)
			if (!stricmp_(letras[j].archivo, ruta) && !strcmp(letras[j].cara, caras[k]))
				break;
		if (j < n_letras) {
			letras[j].veces++;
			continue;
		}
		if (n_letras >= MAX_LETRAS)
			break;
		copia_n(letras[n_letras].cara, caras[k], 32);
		copia_n(letras[n_letras].archivo, ruta, 128);
		letras[n_letras].veces = 1;
		n_letras++;
	}
	traza("AddFontResource(%s): %u caras (se dibujan con la de siempre)", ruta, hechas);
	return hechas;
}
API(i32) AddFontResourceA(const char *n) { return AddFontResourceExA(n, 0, 0); }
API(i32) AddFontResourceExW(const WCHAR *n, u32 fl, void *r) { char b[300]; if (!n) { pon_error(87); return 0; } de_w(b, n, sizeof b); return AddFontResourceExA(b, fl, r); }
API(i32) AddFontResourceW(const WCHAR *n) { return AddFontResourceExW(n, 0, 0); }
API(BOOL) RemoveFontResourceExA(const char *n, u32 fl, void *r)
{
	char ruta[300];
	u32 j, quitadas = 0;
	(void)fl; (void)r;
	if (!n)
		return FALSE;
	ruta_entera(n, ruta, sizeof ruta);
	for (j = 0; j < n_letras; ) {
		const char *a = strrchr(letras[j].archivo, '\\');
		if (!stricmp_(letras[j].archivo, ruta) || (a && !strchr(n, '\\') && !stricmp_(a + 1, n))) {
			quitadas++;
			if (--letras[j].veces == 0) {
				memmove(&letras[j], &letras[j + 1], (n_letras - j - 1) * sizeof letras[0]);
				n_letras--;
				continue;
			}
		}
		j++;
	}
	if (!quitadas)
		pon_error(2);
	return quitadas != 0;
}
API(BOOL) RemoveFontResourceA(const char *n) { return RemoveFontResourceExA(n, 0, 0); }
API(BOOL) RemoveFontResourceExW(const WCHAR *n, u32 fl, void *r) { char b[300]; if (!n) return FALSE; de_w(b, n, sizeof b); return RemoveFontResourceExA(b, fl, r); }
API(BOOL) RemoveFontResourceW(const WCHAR *n) { return RemoveFontResourceExW(n, 0, 0); }

/* ---------------------------------------------------------------------------
 *  EnumFontsW, EnumFontFamiliesW y EnumFontFamiliesExW: las de la A, con
 *  LOGFONTW (92 octetos), ENUMLOGFONTEXW (348) y TEXTMETRICW
 * ------------------------------------------------------------------------- */
typedef i32 (WINAPI *FONTPROC)(const void *, const void *, u32, LPARAM);
i32 WINAPI EnumFontFamiliesExA(HDC h, const void *l, FONTPROC f, LPARAM lp, u32 fl);
BOOL WINAPI GetTextMetricsW(HDC h, u8 *t);
static struct { FONTPROC f; LPARAM lp; HDC h; } en_w;
static i32 WINAPI de_a_w(const void *elf, const void *tm, u32 tipo, LPARAM lp)
{
	u8 w[348], t[96];
	const u8 *a = elf;
	u32 k;
	(void)tm; (void)lp;
	memset(w, 0, sizeof w);
	memset(t, 0, sizeof t);
	memcpy(w, a, 28);                                   /* lo de antes de la cara */
	for (k = 0; k < 32 && a[28 + k]; k++)
		((WCHAR *)(w + 28))[k] = a_uni(a[28 + k]);       /* lfFaceName */
	for (k = 0; k < 63 && a[60 + k]; k++)
		((WCHAR *)(w + 92))[k] = a_uni(a[60 + k]);       /* elfFullName */
	{
		static const char est[] = "Normal";
		for (k = 0; est[k]; k++)
			((WCHAR *)(w + 220))[k] = (WCHAR)est[k];        /* elfStyle */
	}
	GetTextMetricsW(en_w.h, t);
	return en_w.f(w, t, tipo, en_w.lp);
}
API(i32) EnumFontFamiliesExW(HDC h, const void *l, FONTPROC f, LPARAM lp, u32 fl)
{
	u8 a[60];
	i32 r;
	u32 k;
	typeof(en_w) antes = en_w;
	if (!f)
		return 0;
	memset(a, 0, sizeof a);
	if (l) {
		memcpy(a, l, 28);
		for (k = 0; k < 31 && ((const WCHAR *)((const u8 *)l + 28))[k]; k++)
			a[28 + k] = de_uni(((const WCHAR *)((const u8 *)l + 28))[k]);
	}
	en_w.f = f;
	en_w.lp = lp;
	en_w.h = h;
	r = EnumFontFamiliesExA(h, a, de_a_w, lp, fl);
	en_w = antes;
	return r;
}
API(i32) EnumFontFamiliesW(HDC h, const WCHAR *c, FONTPROC f, LPARAM lp)
{
	u8 l[92];
	memset(l, 0, sizeof l);
	if (c) {
		u32 k;
		for (k = 0; k < 31 && c[k]; k++)
			((WCHAR *)(l + 28))[k] = c[k];
	}
	return EnumFontFamiliesExW(h, l, f, lp, 0);
}
API(i32) EnumFontsW(HDC h, const WCHAR *c, FONTPROC f, LPARAM lp) { return EnumFontFamiliesW(h, c, f, lp); }
