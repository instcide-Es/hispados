/* anfitrion/uni.c - (AUDITORÍA 0.8.25, B7, B8 y B9) la traducción de ANSI a
 * Unicode de los mensajes (unicode.c) en Linux, con ASan y UBSan:
 * WM_GETTEXT con wParam 0xFFFFFFFF y 0x7FFFFFFF (B7); WM_NCCREATE de una
 * ventana con WS_EX_MDICHILD cuyo lpCreateParams no es un MDICREATESTRUCT
 * (B8: pegado al final de una página sin permiso detrás) y el que sí lo es
 * (el de proc_mdi); GetMenuItemInfoW con cch 0x7FFFFFFF y 0xFFFFFFFF,
 * LB_GETTEXT con un largo enorme y GetMenuStringW (B9). Se incluye unicode.c.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../unicode.c"

int printf(const char *, ...);
void *malloc(unsigned long);
void free(void *);
void *mmap(void *, unsigned long, int, int, int, long);
int mprotect(void *, unsigned long, int);

/* el montón de WIN32.BIN no da más de 1 GB */
void *m_pedir(u32 n) { return n >= 0x3F000000u ? 0 : malloc(n < 16 ? 16 : n); }
void *m_cero(u32 n) { void *p = m_pedir(n); if (p) memset(p, 0, n); return p; }
void m_soltar(void *p) { free(p); }
static const u16 u80[32] = { 0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F,
	0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178 };
u16 a_uni(u8 c) { return c >= 0x80 && c < 0xA0 ? u80[c - 0x80] : c; }
u8 de_uni(u16 w)
{
	int k;
	if (w < 0x80 || (w >= 0xA0 && w < 0x100))
		return (u8)w;
	for (k = 0; k < 32; k++)
		if (u80[k] == w)
			return 0x80 + k;
	return '?';
}
void de_w(char *d, const WCHAR *s, u32 cabe)
{
	u32 k;
	for (k = 0; s && s[k] && k + 1 < cabe; k++)
		d[k] = de_uni(s[k]);
	d[k] = 0;
}
void a_w(WCHAR *d, const char *s, u32 cabe)
{
	u32 k;
	for (k = 0; s[k] && k + 1 < cabe; k++)
		d[k] = a_uni(s[k]);
	d[k] = 0;
}
void copia_n(char *d, const char *s, u32 cabe)
{
	u32 i;
	if (!cabe)
		return;
	for (i = 0; i + 1 < cabe && s && s[i]; i++)
		d[i] = s[i];
	d[i] = 0;
}
int stricmp_(const char *a, const char *b) { while (*a && (*a | 32) == (*b | 32)) a++, b++; return (*a | 32) - (*b | 32); }
void pon_error(u32 e) { (void)e; }
void traza(const char *f, ...) { (void)f; }
Wnd *wnd(HWND h) { (void)h; return 0; }
Clase *clase_de(const char *n) { (void)n; return 0; }
#define NADA(n) LRESULT WINAPI n(HWND h, u32 m, WPARAM wp, LPARAM lp) { (void)h; (void)m; (void)wp; (void)lp; return 0; }
NADA(proc_edicion) NADA(proc_combo) NADA(proc_rico)
static const char TEXTO[] = "Un titulo de ventana de cuarenta letras..";
/* una lista de dentro que dice que su texto mide 0x7FFFFFFF */
LRESULT WINAPI proc_lista(HWND h, u32 m, WPARAM wp, LPARAM lp)
{
	(void)h; (void)wp; (void)lp;
	return m == LB_GETTEXTLEN ? 0x7FFFFFFF : 0;
}
/* como el WM_GETTEXT de DefWindowProcA (user32.c): hasta wp, con su 0 */
LRESULT WINAPI DefWindowProcA(HWND h, u32 m, WPARAM wp, LPARAM lp)
{
	(void)h;
	if (m == WM_GETTEXTLENGTH)
		return sizeof TEXTO - 1;
	if (m == WM_GETTEXT) {
		if (!wp)
			return 0;
		copia_n((char *)lp, TEXTO, wp);
		return strlen((char *)lp);
	}
	return 0;
}
/* uno de Unicode del programa, que no contesta WM_GETTEXTLENGTH */
static LRESULT WINAPI proc_w(HWND h, u32 m, WPARAM wp, LPARAM lp)
{
	u32 k;
	(void)h;
	if (m == WM_GETTEXT) {
		for (k = 0; k + 1 < wp && TEXTO[k]; k++)
			((WCHAR *)lp)[k] = TEXTO[k];
		((WCHAR *)lp)[k] = 0;
		return k;
	}
	return 0;
}
/* el que recibe WM_NCCREATE: mira lo que le llega en lpCreateParams */
static u32 visto_cp, visto_clase0, visto_letras;
static LRESULT WINAPI proc_crea(HWND h, u32 m, WPARAM wp, LPARAM lp)
{
	(void)h; (void)m; (void)wp;
	visto_cp = ((const u32 *)lp)[0];
	visto_clase0 = 0;
	visto_letras = 0;
	if (mdi_creando) {                      /* (solo entonces es un MDICREATESTRUCT: se mira) */
		visto_clase0 = ((const u32 *)visto_cp)[0];
		visto_letras = visto_clase0 ? ((const WCHAR *)visto_clase0)[0] | (u32)((const WCHAR *)visto_clase0)[3] << 16 : 0;
	}
	return 1;
}
/* como menus.c: con texto y cch, copia hasta cch + 1; sin texto, da el largo */
BOOL WINAPI GetMenuItemInfoA(HMENU h, u32 cual, BOOL pos, MII *mi)
{
	(void)h; (void)cual; (void)pos;
	if ((mi->mask & 0x50) && mi->texto && mi->cch)
		copia_n(mi->texto, TEXTO, mi->cch + 1);
	else if (mi->mask & 0x50)
		mi->cch = strlen(TEXTO);
	return 1;
}
i32 WINAPI GetMenuStringA(HMENU h, u32 id, char *d, i32 n, u32 fl)
{
	(void)h; (void)id; (void)fl;
	if (!d)
		return 0x7FFFFFFF;               /* (miente: un largo enorme) */
	copia_n(d, TEXTO, n);
	return strlen(d);
}

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	if (!bien)
		mal = 1;
}
static int es_texto_w(const WCHAR *w) { u32 k; for (k = 0; TEXTO[k]; k++) if (w[k] != (u8)TEXTO[k]) return 0; return !w[k]; }
static int es_texto_a(const char *a) { return !strcmp(a, TEXTO); }

int main(void)
{
	WCHAR *bw = malloc(2 * 64);
	char *ba = malloc(64), *pg;
	LRESULT r;
	MII mi;
	u32 cs[12], *par;
	MCS mc;
	static const char clase[] = "Hija", titulo[] = "Titulo";

	/* B7 */
	r = llama_proc(DefWindowProcA, 0, 0, 0, WM_GETTEXT, 64, (LPARAM)bw, 1);
	dice(r == 41 && es_texto_w(bw), "uni: WM_GETTEXT en Unicode a un procedimiento de ANSI, lo normal (64)");
	r = llama_proc(proc_w, 1, 0, 0, WM_GETTEXT, 64, (LPARAM)ba, 0);
	dice(r == 41 && es_texto_a(ba), "uni: WM_GETTEXT en ANSI a uno de Unicode, lo normal (64)");
	memset(bw, 0, 2 * 64);
	r = llama_proc(DefWindowProcA, 0, 0, 0, WM_GETTEXT, 0xFFFFFFFFu, (LPARAM)bw, 1);
	dice(r == 41 && es_texto_w(bw), "uni: (B7) WM_GETTEXT en Unicode con wParam 0xFFFFFFFF: el búfer de paso, de lo que mide el título (antes, de 0 octetos)");
	memset(ba, 0, 64);
	r = llama_proc(proc_w, 1, 0, 0, WM_GETTEXT, 0x7FFFFFFFu, (LPARAM)ba, 0);
	dice(r == 41 && es_texto_a(ba), "uni: (B7) WM_GETTEXT en ANSI con wParam 0x7FFFFFFF a uno que no dice su largo: 4096, y el título entero");

	/* B8: lpCreateParams, 8 octetos al final de una página (la siguiente, sin permiso) */
	pg = mmap(0, 8192, 3, 0x22, -1, 0);
	par = (u32 *)(pg + 4096 - 8);
	mprotect(pg + 4096, 4096, 0);
	par[0] = par[1] = 0;
	memset(cs, 0, sizeof cs);
	cs[0] = (u32)par;
	cs[11] = 0x40;                          /* WS_EX_MDICHILD */
	visto_cp = 0;
	llama_proc(proc_crea, 1, 0, 0, WM_NCCREATE, 0, (LPARAM)cs, 0);
	dice(visto_cp == (u32)par, "uni: (B8) WM_NCCREATE con WS_EX_MDICHILD y un lpCreateParams del programa (8 octetos): llega tal cual, sin leerlo como MDICREATESTRUCT");
	/* el de proc_mdi: sí se traduce */
	memset(&mc, 0, sizeof mc);
	mc.c[0] = (u32)clase;
	mc.c[1] = (u32)titulo;
	cs[0] = (u32)&mc;
	mdi_creando = &mc;
	llama_proc(proc_crea, 1, 0, 0, WM_NCCREATE, 0, (LPARAM)cs, 0);
	mdi_creando = 0;
	dice(visto_cp && visto_cp != (u32)&mc && visto_clase0 && visto_letras == ('H' | (u32)'a' << 16),
		"uni: (B8) y el MDICREATESTRUCT que pone proc_mdi: traducido (la clase, en Unicode)");

	/* B9 */
	memset(&mi, 0, sizeof mi);
	mi.tam = 48;
	mi.mask = 0x40;
	mi.texto = (char *)bw;
	mi.cch = 0x7FFFFFFFu;
	memset(bw, 0, 2 * 64);
	dice(GetMenuItemInfoW(0, 0, 0, &mi) && es_texto_w(bw) && mi.cch == 41, "uni: (B9) GetMenuItemInfoW con cch 0x7FFFFFFF: el búfer de paso, de lo que mide el texto");
	mi.cch = 0xFFFFFFFFu;
	memset(bw, 0, 2 * 64);
	dice(GetMenuItemInfoW(0, 0, 0, &mi) && es_texto_w(bw), "uni: (B9) y con 0xFFFFFFFF («cch + 1» daba 0)");
	mi.cch = 6;
	dice(GetMenuItemInfoW(0, 0, 0, &mi) && bw[4] == 'i' && !bw[5], "uni: (B9) y con 6: «Un ti» (lo que cabe)");
	r = llama_proc(proc_lista, 0, 0, 0, LB_GETTEXT, 0, (LPARAM)bw, 1);
	dice(r == -1, "uni: (B9) LB_GETTEXT de una lista que dice medir 0x7FFFFFFF: LB_ERR (antes, «2 * (n + 2)» daba la vuelta; en Unicode a una de dentro)");
	dice(GetMenuStringW(0, 0, bw, 64, 0) == 0, "uni: (B9) GetMenuStringW con un largo enorme: 0, sin pedir memoria que no hay");
	free(bw);
	free(ba);
	printf("%s\n", mal ? "uni: HAY FALLOS" : "uni: todo bien");
	return mal;
}
