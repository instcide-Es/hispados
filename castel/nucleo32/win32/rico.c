/* rico.c - WIN32.BIN (INSTALA): el texto «enriquecido» (RichEdit).
 *
 * Los instaladores de Inno Setup enseñan la licencia y el «léame» en un
 * RichEdit20W (lo buscan en MSFTEDIT.DLL o RICHED20.DLL y, si no lo
 * encuentran, crean la ventana de esa clase igual). Aquí es un EDIT de
 * WIN32.BIN (proc_edicion) con lo de RichEdit que usan: meter el texto por
 * un «chorro» (EM_STREAMIN, de texto o de RTF: del RTF se queda el texto,
 * sin letras ni colores), sacarlo (EM_STREAMOUT, como texto), los trozos
 * (EM_GETTEXTRANGE, EM_EXGETSEL, EM_EXSETSEL), EM_EXLIMITTEXT, la máscara de
 * avisos, el color de fondo y lo demás, que se acepta. Las clases:
 * RichEdit20A y RichEdit20W (RICHED20.DLL), RICHEDIT50W (MSFTEDIT.DLL) y
 * RICHEDIT (la 1.0, RICHED32.DLL); las «W» dan los trozos en Unicode.
 * Sala limpia: de la documentación pública de RichEdit y del formato RTF.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ventanas.h"
#include "k32.h"

#define API(t) t WINAPI
u16 WINAPI RegisterClassA(const void *w);
Clase *clase_de(const char *n);
LRESULT WINAPI SendMessageA(HWND h, u32 m, WPARAM wp, LPARAM lp);
BOOL WINAPI SetPropA(HWND h, const char *n, HANDLE v);
HANDLE WINAPI GetPropA(HWND h, const char *n);

#define EM_EXGETSEL 0x0434
#define EM_EXLIMITTEXT 0x0435
#define EM_EXSETSEL 0x0437
#define EM_GETEVENTMASK 0x043B
#define EM_HIDESELECTION 0x043F
#define EM_SETBKGNDCOLOR 0x0443
#define EM_SETCHARFORMAT 0x0444
#define EM_SETEVENTMASK 0x0445
#define EM_SETPARAFORMAT 0x0447
#define EM_SETTARGETDEVICE 0x0448
#define EM_STREAMIN 0x0449
#define EM_STREAMOUT 0x044A
#define EM_GETTEXTRANGE 0x044B
#define EM_SETOPTIONS 0x044D
#define EM_GETOPTIONS 0x044E
#define EM_GETCHARFORMAT 0x043A
#define EM_GETPARAFORMAT 0x043D
#define EM_AUTOURLDETECT 0x045B
#define EM_GETTEXTLENGTHEX 0x045F
#define EM_SETTEXTEX 0x0461
#define EM_GETTEXTEX 0x045E
#define EM_SETEDITSTYLE 0x04CC
#define EM_GETEDITSTYLE 0x04CD
#define EM_SETLANGOPTIONS 0x0478
#define EM_GETLANGOPTIONS 0x0479
#define EM_SETZOOM 0x04E1
#define EM_GETZOOM 0x04E0
#define SF_TEXT 1
#define SF_RTF 2
#define SFF_SELECTION 0x8000
#define SF_UNICODE 0x10

typedef u32 (WINAPI *ESCB)(u32 cookie, u8 *buf, i32 n, i32 *hecho);
typedef struct { u32 cookie, error; ESCB f; } EDITSTREAM;

static int es_w(Wnd *w) { u32 l = strlen(w->clase->nombre); return l && (w->clase->nombre[l - 1] == 'W' || w->clase->nombre[l - 1] == 'w'); }

/* ---- del RTF, el texto (las palabras de control que dan letras, los
 * grupos que no se ven, \'xx, \uN con su sustituto) ---- */
typedef struct { char *d; u32 n, cabe; } Buf;
static void mete(Buf *b, char c)
{
	if (b->n + 2 > b->cabe) {
		u32 nc = b->cabe ? b->cabe * 2 : 4096;
		char *x = m_cambiar(b->d, nc);
		if (!x)
			return;
		b->d = x;
		b->cabe = nc;
	}
	b->d[b->n++] = c;
	b->d[b->n] = 0;
}
static int hex(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static void de_rtf(const u8 *s, u32 n, Buf *b)
{
	u32 k = 0;
	int nivel = 0, saltar_desde = -1, uc = 1, saltar_letras = 0;
	int pila_uc[64];
	while (k < n) {
		u8 c = s[k];
		if (c == '{') {
			if (nivel < 63)
				pila_uc[nivel] = uc;
			nivel++;
			k++;
			/* {\* ...}: un grupo que no se entiende, fuera */
			if (k + 1 < n && s[k] == '\\' && s[k + 1] == '*' && saltar_desde < 0)
				saltar_desde = nivel;
			continue;
		}
		if (c == '}') {
			if (saltar_desde == nivel)
				saltar_desde = -1;
			nivel--;
			if (nivel >= 0 && nivel < 63)
				uc = pila_uc[nivel];
			k++;
			continue;
		}
		if (c == '\\') {
			char pal[32];
			u32 l = 0;
			int signo = 1, hay_num = 0;
			i32 num = 0;
			k++;
			if (k >= n)
				break;
			c = s[k];
			if (c == '\\' || c == '{' || c == '}') {
				if (saltar_desde < 0 && !saltar_letras)
					mete(b, (char)c);
				else if (saltar_letras)
					saltar_letras--;
				k++;
				continue;
			}
			if (c == '\'') {                   /* \'xx: un octeto en la 1252 */
				int h1 = k + 1 < n ? hex(s[k + 1]) : -1, h2 = k + 2 < n ? hex(s[k + 2]) : -1;
				k += 3;
				if (h1 >= 0 && h2 >= 0) {
					if (saltar_letras)
						saltar_letras--;
					else if (saltar_desde < 0)
						mete(b, (char)(h1 * 16 + h2));
				}
				continue;
			}
			if (c == '~') { if (saltar_desde < 0) mete(b, (char)0xA0); k++; continue; }
			if (c == '-' || c == '_') { k++; continue; }
			if (c == '\r' || c == '\n') { if (saltar_desde < 0) { mete(b, '\r'); mete(b, '\n'); } k++; continue; }
			while (k < n && l + 1 < sizeof pal && ((s[k] >= 'a' && s[k] <= 'z') || (s[k] >= 'A' && s[k] <= 'Z')))
				pal[l++] = (char)s[k++];
			pal[l] = 0;
			if (k < n && s[k] == '-') { signo = -1; k++; }
			while (k < n && s[k] >= '0' && s[k] <= '9') { num = num * 10 + (s[k++] - '0'); hay_num = 1; }
			num *= signo;
			if (k < n && s[k] == ' ')
				k++;
			if (!l)
				continue;
			if (saltar_desde >= 0)
				continue;
			if (!strcmp(pal, "par") || !strcmp(pal, "line")) { mete(b, '\r'); mete(b, '\n'); }
			else if (!strcmp(pal, "tab")) mete(b, '\t');
			else if (!strcmp(pal, "emdash")) mete(b, (char)0x97);
			else if (!strcmp(pal, "endash")) mete(b, (char)0x96);
			else if (!strcmp(pal, "bullet")) mete(b, (char)0x95);
			else if (!strcmp(pal, "lquote")) mete(b, (char)0x91);
			else if (!strcmp(pal, "rquote")) mete(b, (char)0x92);
			else if (!strcmp(pal, "ldblquote")) mete(b, (char)0x93);
			else if (!strcmp(pal, "rdblquote")) mete(b, (char)0x94);
			else if (!strcmp(pal, "uc")) uc = hay_num && num >= 0 && num <= 16 ? num : 1;   /* (AUDITORÍA 0.8.25) \uc-5 o enorme: 1 */
			else if (!strcmp(pal, "u")) {           /* \uN y luego uc letras de sustituto */
				u16 w = (u16)(num < 0 ? num + 65536 : num);
				mete(b, (char)de_uni(w));
				saltar_letras = uc;
			} else if (!strcmp(pal, "fonttbl") || !strcmp(pal, "colortbl") || !strcmp(pal, "stylesheet") || !strcmp(pal, "info") ||
				   !strcmp(pal, "pict") || !strcmp(pal, "header") || !strcmp(pal, "footer") || !strcmp(pal, "object") ||
				   !strcmp(pal, "listtable") || !strcmp(pal, "listoverridetable") || !strcmp(pal, "rsidtbl") || !strcmp(pal, "generator"))
				saltar_desde = nivel;
			continue;
		}
		if (c == '\r' || c == '\n') {           /* (los saltos del archivo no cuentan) */
			k++;
			continue;
		}
		if (saltar_letras) {
			saltar_letras--;
			k++;
			continue;
		}
		if (saltar_desde < 0)
			mete(b, (char)c);
		k++;
	}
}

/* EM_STREAMIN: se pide el chorro entero y se pone (todo, o en la selección) */
static LRESULT entra(HWND h, Wnd *w, u32 fl, EDITSTREAM *es)
{
	Buf crudo = { 0, 0, 0 }, t = { 0, 0, 0 };
	u8 trozo[2048];
	i32 hecho;
	u32 k;
	if (!es || !es->f)
		return 0;
	es->error = 0;
	for (;;) {
		hecho = 0;
		es->error = es->f(es->cookie, trozo, sizeof trozo, &hecho);
		if (es->error || hecho <= 0)
			break;
		if (hecho > (i32)sizeof trozo)
			hecho = sizeof trozo;           /* (AUDITORÍA 0.8.25) dice más de lo que cabe: no se lee de más */
		for (k = 0; k < (u32)hecho; k++)
			mete(&crudo, (char)trozo[k]);
	}
	if (!crudo.d)
		mete(&crudo, 0), crudo.n = 0;
	/* RTF si lo es de verdad (con SF_RTF y algo que no empieza por «{\rtf», como
	 * RichEdit: se pone como texto; Inno Setup manda así su licencia .TXT) */
	if (crudo.n > 5 && !memcmp(crudo.d, "{\\rtf", 5))
		de_rtf((const u8 *)crudo.d, crudo.n, &t);
	else if (fl & SF_UNICODE) {
		for (k = 0; k + 1 < crudo.n; k += 2)
			mete(&t, (char)de_uni(*(u16 *)(crudo.d + k)));
	} else {
		/* los saltos de línea, como \r\n (el EDIT los quiere así) */
		for (k = 0; k < crudo.n; k++) {
			if (crudo.d[k] == '\n' && (!k || crudo.d[k - 1] != '\r'))
				mete(&t, '\r');
			mete(&t, crudo.d[k]);
		}
	}
	if (!t.d)
		mete(&t, 0), t.n = 0;
	if (fl & SFF_SELECTION)
		proc_edicion(h, 0xC2, 0, (LPARAM)t.d);          /* EM_REPLACESEL */
	else
		proc_edicion(h, WM_SETTEXT, 0, (LPARAM)t.d);
	m_soltar(crudo.d);
	k = t.n;
	m_soltar(t.d);
	(void)w;
	return k;
}
static LRESULT sale(HWND h, Wnd *w, u32 fl, EDITSTREAM *es)
{
	i32 n = proc_edicion(h, WM_GETTEXTLENGTH, 0, 0), hecho, k = 0;
	char *t;
	if (!es || !es->f)
		return 0;
	t = m_cero(n + 1);
	proc_edicion(h, WM_GETTEXT, n + 1, (LPARAM)t);
	es->error = 0;
	if (fl & SF_UNICODE) {
		WCHAR *u = w_dup(t);
		while (k < n && !es->error) {
			hecho = 0;
			es->error = es->f(es->cookie, (u8 *)(u + k), 2 * MIN(n - k, 1024), &hecho);
			if (hecho <= 0)
				break;
			k += hecho / 2;
		}
		m_soltar(u);
	} else
		while (k < n && !es->error) {
			hecho = 0;
			es->error = es->f(es->cookie, (u8 *)t + k, MIN(n - k, 2048), &hecho);
			if (hecho <= 0)
				break;
			k += hecho;
		}
	m_soltar(t);
	(void)w;
	return k;
}

LRESULT WINAPI proc_rico(HWND h, u32 m, WPARAM wp, LPARAM lp)
{
	Wnd *w = wnd(h);
	if (!w)
		return 0;
	switch (m) {
	case EM_STREAMIN:
		return entra(h, w, wp, (EDITSTREAM *)lp);
	case EM_STREAMOUT:
		return sale(h, w, wp, (EDITSTREAM *)lp);
	case EM_EXLIMITTEXT:
		return proc_edicion(h, 0xC5, lp, 0);           /* EM_LIMITTEXT */
	case EM_EXGETSEL: {
		u32 a = 0, b = 0;
		proc_edicion(h, 0xB0, (WPARAM)&a, (LPARAM)&b);
		if (lp) {
			((i32 *)lp)[0] = a;
			((i32 *)lp)[1] = b;
		}
		return 0;
	}
	case EM_EXSETSEL: {
		const i32 *r = (const i32 *)lp;
		if (!r)
			return 0;
		proc_edicion(h, 0xB1, r[0], r[1]);
		return r[1] < 0 ? proc_edicion(h, WM_GETTEXTLENGTH, 0, 0) : r[1];
	}
	case EM_GETTEXTRANGE: {
		/* TEXTRANGE: cpMin, cpMax (-1: hasta el final), el búfer */
		i32 *tr = (i32 *)lp, n, a, b, k;
		char *t;
		if (!tr || !tr[2])
			return 0;
		n = proc_edicion(h, WM_GETTEXTLENGTH, 0, 0);
		a = tr[0] < 0 ? 0 : MIN(tr[0], n);
		b = tr[1] < 0 ? n : MIN(tr[1], n);
		if (b < a)
			b = a;
		t = m_cero(n + 1);
		proc_edicion(h, WM_GETTEXT, n + 1, (LPARAM)t);
		if (es_w(w)) {
			WCHAR *d = (WCHAR *)tr[2];
			for (k = a; k < b; k++)
				d[k - a] = a_uni((u8)t[k]);
			d[b - a] = 0;
		} else {
			char *d = (char *)tr[2];
			memcpy(d, t + a, b - a);
			d[b - a] = 0;
		}
		m_soltar(t);
		return b - a;
	}
	case EM_GETTEXTLENGTHEX:
		return proc_edicion(h, WM_GETTEXTLENGTH, 0, 0);
	case EM_SETTEXTEX: {
		/* SETTEXTEX: banderas (ST_SELECTION 2) y la página de códigos (1200: Unicode) */
		const u32 *st = (const u32 *)wp;
		char *t = 0;
		LRESULT r;
		if (lp && st && st[1] == 1200)
			t = a_dup((const WCHAR *)lp);
		r = proc_edicion(h, st && (st[0] & 2) ? 0xC2 : WM_SETTEXT, 0, t ? (LPARAM)t : lp);
		m_soltar(t);
		return r ? 1 : 1;
	}
	case EM_GETEVENTMASK:
		return (LRESULT)GetPropA(h, "#avisos");
	case EM_SETEVENTMASK: {
		LRESULT a = (LRESULT)GetPropA(h, "#avisos");
		SetPropA(h, "#avisos", (HANDLE)lp);
		return a;
	}
	case EM_SETBKGNDCOLOR: {
		/* (se guarda; lo pinta el EDIT con el color de siempre) */
		LRESULT a = (LRESULT)GetPropA(h, "#fondo");
		SetPropA(h, "#fondo", (HANDLE)(wp ? (u32)GetSysColor(COLOR_WINDOW) : (u32)lp));
		return a ? a : (LRESULT)GetSysColor(COLOR_WINDOW);
	}
	case EM_GETOPTIONS:
		return (LRESULT)GetPropA(h, "#opciones");
	case EM_SETOPTIONS: {
		u32 o = (u32)GetPropA(h, "#opciones");
		o = wp == 1 ? lp : wp == 2 ? (o | lp) : wp == 3 ? (o & lp) : wp == 4 ? (o & ~lp) : o;
		SetPropA(h, "#opciones", (HANDLE)o);
		return o;
	}
	case EM_AUTOURLDETECT:
		return 0;
	case EM_SETCHARFORMAT: case EM_SETPARAFORMAT: case EM_SETTARGETDEVICE: case EM_SETZOOM:
		return 1;
	case EM_GETCHARFORMAT: case EM_GETPARAFORMAT:
		return 0;
	case EM_HIDESELECTION: case EM_SETEDITSTYLE: case EM_GETEDITSTYLE: case EM_SETLANGOPTIONS: case EM_GETLANGOPTIONS: case EM_GETZOOM:
		return 0;
	}
	return proc_edicion(h, m, wp, lp);
}
void registrar_rico(void)
{
	static const char *const n[] = { "RichEdit20A", "RichEdit20W", "RICHEDIT50W", "RICHEDIT" };
	struct { u32 estilo; WNDPROC proc; i32 extra_c, extra; HINSTANCE inst; HICON ic; HCURSOR cur; HBRUSH fondo; const char *menu, *nombre; } c;
	u32 k;
	for (k = 0; k < sizeof n / sizeof n[0]; k++) {
		Clase *x;
		memset(&c, 0, sizeof c);
		c.estilo = 0x8B;
		c.proc = proc_rico;
		c.nombre = n[k];
		RegisterClassA(&c);
		if ((x = clase_de(n[k])))
			x->propia = 1;
	}
}
