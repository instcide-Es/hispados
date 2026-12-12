/* unicode.c - WIN32.BIN (INSTALA): los programas de Windows en Unicode.
 *
 * Un programa hecho con Delphi 2009 o posterior (como los instaladores de
 * Inno Setup) es Unicode de arriba abajo: registra sus clases con
 * RegisterClassW, manda WM_SETTEXT con textos de 16 bits (SendMessageW,
 * CallWindowProcW, DefWindowProcW) y espera recibirlos así. Por dentro,
 * WIN32.BIN guarda los textos en la 1252 (los controles, los títulos, los
 * menús) y sus procedimientos (BUTTON, EDIT, LISTBOX, DefWindowProcA...) son
 * de ANSI. Como hace Windows, cada procedimiento es de una clase o de la
 * otra, y al pasar un mensaje de un lado al otro se traducen los textos que
 * lleva (WM_SETTEXT, WM_GETTEXT, WM_CHAR, CREATESTRUCT, LB_ADDSTRING...):
 *   - una ventana es de Unicode si su clase se registró con RegisterClassW o
 *     si su procedimiento se puso con SetWindowLongW (Wnd.unicode);
 *   - lo de dentro de WIN32.BIN es siempre de ANSI; de los procedimientos
 *     del programa se apunta de qué clase son al registrarlos (proc_apunta);
 *   - CallWindowProcW con un procedimiento que no se sabe: de Unicode (y
 *     CallWindowProcA: de ANSI), que es lo que hace un programa que guarda
 *     el de antes con GetWindowLongW y lo llama con CallWindowProcW.
 * Lo que no cabe en la 1252 se queda en «?» (los textos de dentro son de la
 * 1252): en español, todo cabe.
 *
 * Y lo de USER32 que pedía el instalador de Carlos (11/12/2026): las W que
 * faltaban (menús, clases, buscar ventanas, DrawTextExW...), los ganchos de
 * verdad (SetWindowsHookEx: WH_CBT, WH_GETMESSAGE, WH_KEYBOARD, WH_MOUSE,
 * WH_CALLWNDPROC y WH_CALLWNDPROCRET), la distribución del teclado (solo la
 * española, la de Hispa-Pentium) y el MDI (MDICLIENT, DefFrameProc,
 * DefMDIChildProc).
 *
 * Sala limpia: de la documentación pública de Win32 (Wine y ReactOS, solo
 * para saber cómo se porta Windows; nada copiado).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ventanas.h"
#include "k32.h"

#define API(t) t WINAPI
extern char _fin_imagen[];
LRESULT WINAPI DefWindowProcA(HWND h, u32 m, WPARAM wp, LPARAM lp);
LRESULT WINAPI SendMessageA(HWND h, u32 m, WPARAM wp, LPARAM lp);
BOOL WINAPI PostMessageA(HWND h, u32 m, WPARAM wp, LPARAM lp);
BOOL WINAPI MoveWindow(HWND h, i32 x, i32 y, i32 an, i32 al, BOOL pintar);
HWND WINAPI SetFocus(HWND h);
BOOL WINAPI DestroyWindow(HWND h);
BOOL WINAPI ShowWindow(HWND h, i32 c);
BOOL WINAPI IsWindow(HWND h);
BOOL WINAPI GetClientRect(HWND h, RECT *r);
BOOL WINAPI SetWindowPos(HWND h, HWND tras, i32 x, i32 y, i32 an, i32 al, u32 fl);
HWND WINAPI CreateWindowExA(u32 ex, const char *cn, const char *nombre, u32 estilo, i32 x, i32 y, i32 an, i32 al, HWND hp, HMENU hmenu, HINSTANCE inst, void *param);
HWND WINAPI CreateWindowExW(u32 ex, const WCHAR *cn, const WCHAR *nombre, u32 estilo, i32 x, i32 y, i32 an, i32 al, HWND hp, HMENU menu, HINSTANCE inst, void *param);
Clase *clase_de(const char *n);
u16 WINAPI GlobalAddAtomA(const char *n);

/* ---------------------------------------------------------------------------
 *  Los textos
 * ------------------------------------------------------------------------- */
u32 wlen(const WCHAR *s)
{
	u32 n = 0;
	while (s && s[n])
		n++;
	return n;
}
WCHAR *w_dup(const char *s)
{
	u32 n = s ? strlen(s) : 0, k;
	WCHAR *d = m_pedir(2 * (n + 1));
	if (!d)
		return 0;
	for (k = 0; k < n; k++)
		d[k] = a_uni((u8)s[k]);
	d[n] = 0;
	return d;
}
char *a_dup(const WCHAR *s)
{
	u32 n = wlen(s), k;
	char *d = m_pedir(n + 1);
	if (!d)
		return 0;
	for (k = 0; k < n; k++)
		d[k] = (char)de_uni(s[k]);
	d[n] = 0;
	return d;
}
/* un nombre que puede ser un átomo (MAKEINTATOM) o un texto */
static const char *nombre_a(const WCHAR *n, char *b, u32 cabe)
{
	if (!n || (u32)n < 0x10000)
		return (const char *)n;
	de_w(b, n, cabe);
	return b;
}

/* ---------------------------------------------------------------------------
 *  De qué clase es cada procedimiento
 * ------------------------------------------------------------------------- */
#define MAX_PROCS 192
static struct { void *p; u8 w; } procs[MAX_PROCS];
static u32 n_procs, sig_proc;
static int de_dentro(void *p) { return (u32)p < (u32)_fin_imagen; }
void proc_apunta(void *p, int w)
{
	u32 k;
	if (!p || de_dentro(p))
		return;
	for (k = 0; k < n_procs; k++)
		if (procs[k].p == p) {
			procs[k].w = (u8)w;
			return;
		}
	if (n_procs < MAX_PROCS)
		k = n_procs++;
	else
		k = sig_proc++ % MAX_PROCS;     /* (lleno: se olvida el más viejo) */
	procs[k].p = p;
	procs[k].w = (u8)w;
}
int proc_es_w(void *p)
{
	u32 k;
	if (!p || de_dentro(p))
		return 0;
	for (k = 0; k < n_procs; k++)
		if (procs[k].p == p)
			return procs[k].w;
	return -1;
}

/* ---------------------------------------------------------------------------
 *  Traducir un mensaje
 * ------------------------------------------------------------------------- */
#define WM_SETTINGCHANGE 0x001A
#define WM_DEVMODECHANGE 0x001B
#define WM_CHARTOITEM 0x002F
#define WM_DEADCHAR 0x0103
#define WM_SYSDEADCHAR 0x0107
#define WM_MENUCHAR 0x0120
#define WM_IME_CHAR 0x0286
#define WM_MDICREATE 0x0220
#define EM_REPLACESEL 0x00C2
#define EM_GETLINE 0x00C4
#define EM_SETPASSWORDCHAR 0x00CC
#define EM_GETPASSWORDCHAR 0x00D2
#define LB_ADDSTRING 0x0180
#define LB_INSERTSTRING 0x0181
#define LB_GETTEXT 0x0189
#define LB_GETTEXTLEN 0x018A
#define LB_SELECTSTRING 0x018C
#define LB_DIR 0x018D
#define LB_FINDSTRING 0x018F
#define LB_ADDFILE 0x0196
#define LB_FINDSTRINGEXACT 0x01A2
#define CB_ADDSTRING 0x0143
#define CB_DIR 0x0145
#define CB_GETLBTEXT 0x0148
#define CB_GETLBTEXTLEN 0x0149
#define CB_INSERTSTRING 0x014A
#define CB_FINDSTRING 0x014C
#define CB_SELECTSTRING 0x014D
#define CB_FINDSTRINGEXACT 0x0158

enum { T_OTRA, T_EDIT, T_LISTA, T_COMBO };
/* qué control de dentro hay debajo: el procedimiento al que se llama, o el
 * de la clase de la ventana (las subclases de un programa: un TEdit de
 * Delphi es una clase suya cuyo procedimiento llama al de EDIT) */
static int tipo_de(WNDPROC p, Wnd *w)
{
	extern LRESULT WINAPI proc_rico(HWND, u32, WPARAM, LPARAM);
	WNDPROC c = w && w->clase ? w->clase->proc : 0;
	if (p == proc_edicion || c == proc_edicion || p == proc_rico || c == proc_rico) return T_EDIT;
	if (p == proc_lista || c == proc_lista) return T_LISTA;
	if (p == proc_combo || c == proc_combo) return T_COMBO;
	return w ? w->tipo_ctl : T_OTRA;      /* (el que se vio pasar: una subclase de Delphi) */
}
/* LB_ y CB_ llevan textos si no es de dibujo propio o si dice HASSTRINGS */
static int con_textos(Wnd *w, int tipo)
{
	u32 e = w ? w->estilo : 0;
	if (tipo == T_LISTA)
		return !(e & 0x30) || (e & 0x40);
	if (tipo == T_COMBO)
		return !(e & 0x30) || (e & 0x200);
	return 0;
}
static int mensaje_de_texto_entra(u32 m, int tipo, Wnd *w)
{
	switch (m) {
	case WM_SETTEXT: case WM_SETTINGCHANGE: case WM_DEVMODECHANGE:
		return 1;
	case EM_REPLACESEL:
		return tipo == T_EDIT || tipo == T_COMBO;
	case LB_ADDSTRING: case LB_INSERTSTRING: case LB_SELECTSTRING: case LB_FINDSTRING: case LB_FINDSTRINGEXACT:
		return tipo == T_LISTA && con_textos(w, tipo);
	case LB_DIR: case LB_ADDFILE:
		return tipo == T_LISTA;
	case CB_ADDSTRING: case CB_INSERTSTRING: case CB_SELECTSTRING: case CB_FINDSTRING: case CB_FINDSTRINGEXACT:
		return tipo == T_COMBO && con_textos(w, tipo);
	case CB_DIR:
		return tipo == T_COMBO;
	}
	return 0;
}
static int es_de_letra(u32 m)
{
	return m == WM_CHAR || m == WM_DEADCHAR || m == WM_SYSCHAR || m == WM_SYSDEADCHAR || m == WM_IME_CHAR;
}
/* CREATESTRUCT: 12 palabras; el nombre en la 9 y la clase en la 10 */
typedef struct { u32 c[12]; } CS;
/* MDICREATESTRUCT: la clase, el título, la instancia, x, y, cx, cy, el estilo y lParam */
typedef struct { u32 c[9]; } MCS;
/* (AUDITORÍA 0.8.25, B8) el MDICREATESTRUCT de la hija que está creando
 * proc_mdi (el lpParam de su CreateWindowExA), o nulo: solo ese se traduce */
static const void *mdi_creando;

/* (AUDITORÍA 0.8.25, B7) Lo que cabe en el búfer de paso de WM_GETTEXT: lo
 * que dice el programa (wp), como mucho lo que mide el texto (si wp es muy
 * grande: con wp = 0xFFFFFFFF o 0x7FFFFFFF, «2 * (wp + 1)» pedía 0 octetos y
 * se copiaba el título entero encima). Si no lo dice, 4096 */
static u32 cabe_texto(WNDPROC p, HWND h, WPARAM wp)
{
	LRESULT l;
	u32 c;
	if (wp <= 4096)
		return wp;
	l = p(h, WM_GETTEXTLENGTH, 0, 0);
	c = l > 0 && (u32)l < 0x100000 ? (u32)l + 1 : 4096;
	return c < wp ? c : wp;
}
/* un mensaje de ANSI a un procedimiento de Unicode */
static LRESULT de_a_a_w(WNDPROC p, Wnd *w, HWND h, u32 m, WPARAM wp, LPARAM lp)
{
	int tipo = tipo_de(0, w);
	LRESULT r;
	if (es_de_letra(m))
		return p(h, m, a_uni((u8)wp) | (wp & 0xFFFF0000u & 0), lp);
	if (m == WM_MENUCHAR || m == WM_CHARTOITEM)
		return p(h, m, (wp & 0xFFFF0000u) | a_uni((u8)wp), lp);
	if (m == EM_SETPASSWORDCHAR && tipo == T_EDIT)
		return p(h, m, wp ? a_uni((u8)wp) : 0, lp);
	if (m == EM_GETPASSWORDCHAR && tipo == T_EDIT) {
		r = p(h, m, wp, lp);
		return r ? de_uni((u16)r) : 0;
	}
	if (lp && mensaje_de_texto_entra(m, tipo, w)) {
		WCHAR *s = w_dup((const char *)lp);
		r = p(h, m, wp, (LPARAM)s);
		m_soltar(s);
		return r;
	}
	if ((m == WM_NCCREATE || m == WM_CREATE) && lp) {
		CS c = *(const CS *)lp;
		WCHAR *n = c.c[9] >= 0x10000 ? w_dup((const char *)c.c[9]) : 0;
		WCHAR *k = c.c[10] >= 0x10000 ? w_dup((const char *)c.c[10]) : 0;
		MCS mc;
		WCHAR *mn = 0, *mk = 0;
		if (n) c.c[9] = (u32)n;
		if (k) c.c[10] = (u32)k;
		/* (una hija de MDI: lpCreateParams es su MDICREATESTRUCT; (AUDITORÍA
		 * 0.8.25, B8) solo si la crea proc_mdi: con CreateWindowExA y
		 * WS_EX_MDICHILD, el programa pone lo que quiere en lpParam) */
		if ((c.c[11] & 0x40) && c.c[0] && c.c[0] == (u32)mdi_creando) {
			mc = *(const MCS *)c.c[0];
			if (mc.c[0] >= 0x10000) mc.c[0] = (u32)(mk = w_dup((const char *)mc.c[0]));
			if (mc.c[1] >= 0x10000) mc.c[1] = (u32)(mn = w_dup((const char *)mc.c[1]));
			c.c[0] = (u32)&mc;
		}
		r = p(h, m, wp, (LPARAM)&c);
		m_soltar(n); m_soltar(k); m_soltar(mn); m_soltar(mk);
		return r;
	}
	if (m == WM_MDICREATE && lp) {
		MCS mc = *(const MCS *)lp;
		WCHAR *mn = 0, *mk = 0;
		if (mc.c[0] >= 0x10000) mc.c[0] = (u32)(mk = w_dup((const char *)mc.c[0]));
		if (mc.c[1] >= 0x10000) mc.c[1] = (u32)(mn = w_dup((const char *)mc.c[1]));
		r = p(h, m, wp, (LPARAM)&mc);
		m_soltar(mn); m_soltar(mk);
		return r;
	}
	if (m == WM_GETTEXT && wp && lp) {
		u32 cabe = cabe_texto(p, h, wp), k;
		WCHAR *b = m_cero(2 * (cabe + 1));
		char *d = (char *)lp;
		if (!b)
			return 0;
		r = p(h, m, cabe, (LPARAM)b);
		for (k = 0; k + 1 < cabe && b[k]; k++)
			d[k] = (char)de_uni(b[k]);
		d[k] = 0;
		m_soltar(b);
		return k;
	}
	if (((m == LB_GETTEXT && tipo == T_LISTA) || (m == CB_GETLBTEXT && tipo == T_COMBO)) && lp && con_textos(w, tipo)) {
		LRESULT n = p(h, m == LB_GETTEXT ? LB_GETTEXTLEN : CB_GETLBTEXTLEN, wp, 0);
		WCHAR *b;
		if (n < 0)
			return n;
		/* (AUDITORÍA 0.8.25, B9) un largo enorme no da la vuelta; y sin memoria, LB_ERR */
		b = n < 0x1000000 ? m_cero(2 * (n + 2)) : 0;
		if (!b)
			return -1;
		r = p(h, m, wp, (LPARAM)b);
		if (r >= 0) {
			u32 k;
			for (k = 0; k < (u32)r && b[k]; k++)
				((char *)lp)[k] = (char)de_uni(b[k]);
			((char *)lp)[k] = 0;
		}
		m_soltar(b);
		return r;
	}
	if (m == EM_GETLINE && tipo == T_EDIT && lp) {
		u32 n = *(u16 *)lp, k;
		WCHAR *b = m_cero(2 * (n + 2));
		if (!b)
			return 0;                        /* (AUDITORÍA 0.8.25, B9) */
		*(u16 *)b = (u16)n;
		r = p(h, m, wp, (LPARAM)b);
		for (k = 0; k < (u32)r && k < n; k++)
			((char *)lp)[k] = (char)de_uni(b[k]);
		m_soltar(b);
		return r;
	}
	return p(h, m, wp, lp);
}
/* un mensaje de Unicode a un procedimiento de ANSI */
static LRESULT de_w_a_a(WNDPROC p, Wnd *w, HWND h, u32 m, WPARAM wp, LPARAM lp)
{
	int tipo = tipo_de(p, w);
	LRESULT r;
	if (es_de_letra(m))
		return p(h, m, (wp & 0xFFFF) < 0x80 ? wp : de_uni((u16)wp), lp);
	if (m == WM_MENUCHAR || m == WM_CHARTOITEM)
		return p(h, m, (wp & 0xFFFF0000u) | de_uni((u16)wp), lp);
	if (m == EM_SETPASSWORDCHAR && tipo == T_EDIT)
		return p(h, m, wp ? de_uni((u16)wp) : 0, lp);
	if (m == EM_GETPASSWORDCHAR && tipo == T_EDIT) {
		r = p(h, m, wp, lp);
		return r ? a_uni((u8)r) : 0;
	}
	if (lp && mensaje_de_texto_entra(m, tipo, w)) {
		char *s = a_dup((const WCHAR *)lp);
		r = p(h, m, wp, (LPARAM)s);
		m_soltar(s);
		return r;
	}
	if ((m == WM_NCCREATE || m == WM_CREATE) && lp) {
		CS c = *(const CS *)lp;
		char *n = c.c[9] >= 0x10000 ? a_dup((const WCHAR *)c.c[9]) : 0;
		char *k = c.c[10] >= 0x10000 ? a_dup((const WCHAR *)c.c[10]) : 0;
		MCS mc;
		char *mn = 0, *mk = 0;
		if (n) c.c[9] = (u32)n;
		if (k) c.c[10] = (u32)k;
		if ((c.c[11] & 0x40) && c.c[0] && c.c[0] == (u32)mdi_creando) {      /* (AUDITORÍA 0.8.25, B8) */
			mc = *(const MCS *)c.c[0];
			if (mc.c[0] >= 0x10000) mc.c[0] = (u32)(mk = a_dup((const WCHAR *)mc.c[0]));
			if (mc.c[1] >= 0x10000) mc.c[1] = (u32)(mn = a_dup((const WCHAR *)mc.c[1]));
			c.c[0] = (u32)&mc;
		}
		r = p(h, m, wp, (LPARAM)&c);
		m_soltar(n); m_soltar(k); m_soltar(mn); m_soltar(mk);
		return r;
	}
	if (m == WM_MDICREATE && lp) {
		MCS mc = *(const MCS *)lp;
		char *mn = 0, *mk = 0;
		if (mc.c[0] >= 0x10000) mc.c[0] = (u32)(mk = a_dup((const WCHAR *)mc.c[0]));
		if (mc.c[1] >= 0x10000) mc.c[1] = (u32)(mn = a_dup((const WCHAR *)mc.c[1]));
		r = p(h, m, wp, (LPARAM)&mc);
		m_soltar(mn); m_soltar(mk);
		return r;
	}
	if (m == WM_GETTEXT && wp && lp) {
		u32 cabe = cabe_texto(p, h, wp), k;
		char *b = m_cero(cabe + 1);
		WCHAR *d = (WCHAR *)lp;
		if (!b)
			return 0;
		r = p(h, m, cabe, (LPARAM)b);
		for (k = 0; k + 1 < cabe && b[k]; k++)
			d[k] = a_uni((u8)b[k]);
		d[k] = 0;
		m_soltar(b);
		return k;
	}
	if (((m == LB_GETTEXT && tipo == T_LISTA) || (m == CB_GETLBTEXT && tipo == T_COMBO)) && lp && con_textos(w, tipo)) {
		LRESULT n = p(h, m == LB_GETTEXT ? LB_GETTEXTLEN : CB_GETLBTEXTLEN, wp, 0);
		char *b;
		if (n < 0)
			return n;
		b = n < 0x1000000 ? m_cero(n + 2) : 0;      /* (AUDITORÍA 0.8.25, B9) */
		if (!b)
			return -1;
		r = p(h, m, wp, (LPARAM)b);
		if (r >= 0) {
			u32 k;
			for (k = 0; k < (u32)r && b[k]; k++)
				((WCHAR *)lp)[k] = a_uni((u8)b[k]);
			((WCHAR *)lp)[k] = 0;
		}
		m_soltar(b);
		return r;
	}
	if (m == EM_GETLINE && tipo == T_EDIT && lp) {
		u32 n = *(u16 *)lp, k;
		char *b = m_cero(n + 4);
		if (!b)
			return 0;                        /* (AUDITORÍA 0.8.25, B9) */
		*(u16 *)b = (u16)n;
		r = p(h, m, wp, (LPARAM)b);
		for (k = 0; k < (u32)r && k < n; k++)
			((WCHAR *)lp)[k] = a_uni((u8)b[k]);
		m_soltar(b);
		return r;
	}
	return p(h, m, wp, lp);
}
/* llama a p (de Unicode si pw) con un mensaje que viene en Unicode (viene_w) o en ANSI */
LRESULT llama_proc(WNDPROC p, int pw, Wnd *w, HWND h, u32 m, WPARAM wp, LPARAM lp, int viene_w)
{
	if (!p)
		return 0;
	/* el control de dentro de esta ventana (para traducir LB_, CB_ y EM_ aunque
	 * el mensaje llegue antes al procedimiento del programa) */
	if (w && !w->tipo_ctl && de_dentro((void *)p)) {
		int t = tipo_de(p, 0);
		if (t != T_OTRA)
			w->tipo_ctl = t;
	}
	if (!pw == !viene_w)
		return p(h, m, wp, lp);
	return viene_w ? de_w_a_a(p, w, h, m, wp, lp) : de_a_a_w(p, w, h, m, wp, lp);
}

/* ---------------------------------------------------------------------------
 *  Los ganchos (SetWindowsHookEx)
 * ------------------------------------------------------------------------- */
typedef LRESULT (WINAPI *HOOKPROC)(i32, WPARAM, LPARAM);
#define MAX_GANCHOS 32
static struct { int tipo; HOOKPROC f; u32 orden; int w; } ganchos[MAX_GANCHOS];
static u32 orden_gancho, hay_tipo[32];
#define GANCHO_H(k) ((HANDLE)(0x48000000u + (k) + 1))
static int gancho_de(HANDLE h)
{
	u32 k = (u32)h - 0x48000001u;
	return k < MAX_GANCHOS && ganchos[k].f ? (int)k : -1;
}
int ganchos_hay(int tipo) { return tipo + 1 >= 0 && tipo + 1 < 32 && hay_tipo[tipo + 1]; }
/* el siguiente de la cadena de ese tipo: el más nuevo de los que son más viejos que «antes» */
static int siguiente(int tipo, u32 antes)
{
	int k, mejor = -1;
	for (k = 0; k < MAX_GANCHOS; k++)
		if (ganchos[k].f && ganchos[k].tipo == tipo && ganchos[k].orden < antes && (mejor < 0 || ganchos[k].orden > ganchos[mejor].orden))
			mejor = k;
	return mejor;
}
LRESULT ganchos_llama(int tipo, int cod, WPARAM wp, LPARAM lp, int *hay)
{
	int k;
	if (hay)
		*hay = 0;
	if (!ganchos_hay(tipo) || (k = siguiente(tipo, 0xFFFFFFFFu)) < 0)
		return 0;
	if (hay)
		*hay = 1;
	if (tipo == 5 && cod == 3 && ganchos[k].w && lp && *(u32 **)lp) {
		/* HCBT_CREATEWND a un gancho de Unicode: su CREATESTRUCTW */
		CS c = **(CS **)lp;
		struct { CS *cs; HWND tras; } cbt = { &c, ((HWND *)lp)[1] };
		WCHAR *n = c.c[9] >= 0x10000 ? w_dup((const char *)c.c[9]) : 0, *k2 = c.c[10] >= 0x10000 ? w_dup((const char *)c.c[10]) : 0;
		LRESULT r;
		if (n) c.c[9] = (u32)n;
		if (k2) c.c[10] = (u32)k2;
		r = ganchos[k].f(cod, wp, (LPARAM)&cbt);
		m_soltar(n);
		m_soltar(k2);
		return r;
	}
	return ganchos[k].f(cod, wp, lp);
}
static HANDLE pon_gancho(i32 tipo, void *f, int w)
{
	int k;
	if (!f || tipo < -1 || tipo > 14) {
		pon_error(tipo < -1 || tipo > 14 ? 1426 : 1427);   /* ERROR_INVALID_HOOK_FILTER, _HANDLE */
		return 0;
	}
	for (k = 0; k < MAX_GANCHOS; k++)
		if (!ganchos[k].f) {
			ganchos[k].tipo = tipo;
			ganchos[k].f = (HOOKPROC)f;
			ganchos[k].orden = ++orden_gancho;
			ganchos[k].w = w;
			hay_tipo[tipo + 1]++;
			traza("SetWindowsHookEx(%d) = %x", tipo, (u32)GANCHO_H(k));
			return GANCHO_H(k);
		}
	pon_error(8);
	return 0;
}
API(HANDLE) SetWindowsHookExA(i32 i, void *f, HINSTANCE m, u32 t) { (void)m; (void)t; return pon_gancho(i, f, 0); }
API(HANDLE) SetWindowsHookExW(i32 i, void *f, HINSTANCE m, u32 t) { (void)m; (void)t; return pon_gancho(i, f, 1); }
API(HANDLE) SetWindowsHookA(i32 i, void *f) { return pon_gancho(i, f, 0); }
API(HANDLE) SetWindowsHookW(i32 i, void *f) { return pon_gancho(i, f, 1); }
API(BOOL) UnhookWindowsHookEx(HANDLE h)
{
	int k = gancho_de(h);
	if (k < 0) {
		pon_error(1404);              /* ERROR_INVALID_HOOK_HANDLE */
		return FALSE;
	}
	hay_tipo[ganchos[k].tipo + 1]--;
	ganchos[k].f = 0;
	return TRUE;
}
API(BOOL) UnhookWindowsHook(i32 i, void *f)
{
	int k;
	for (k = 0; k < MAX_GANCHOS; k++)
		if (ganchos[k].f == (HOOKPROC)f && ganchos[k].tipo == i)
			return UnhookWindowsHookEx(GANCHO_H(k));
	return FALSE;
}
API(LRESULT) CallNextHookEx(HANDLE h, i32 c, WPARAM wp, LPARAM lp)
{
	int k = gancho_de(h), s;
	if (k < 0)
		return 0;
	s = siguiente(ganchos[k].tipo, ganchos[k].orden);
	return s < 0 ? 0 : ganchos[s].f(c, wp, lp);
}
API(LRESULT) DefHookProc(i32 c, WPARAM wp, LPARAM lp, HANDLE *h) { return h ? CallNextHookEx(*h, c, wp, lp) : 0; }

/* ---------------------------------------------------------------------------
 *  Las W de USER32 que faltaban
 * ------------------------------------------------------------------------- */
API(WCHAR *) CharNextW(const WCHAR *s) { return (WCHAR *)(s && *s ? s + 1 : s); }
API(WCHAR *) CharPrevW(const WCHAR *a, const WCHAR *s) { return (WCHAR *)(s > a ? s - 1 : a); }
API(LRESULT) SendMessageTimeoutW(HWND h, u32 m, WPARAM wp, LPARAM lp, u32 f, u32 t, u32 *r)
{
	extern LRESULT WINAPI SendMessageW(HWND, u32, WPARAM, LPARAM);
	LRESULT v;
	(void)f; (void)t;
	if (h != (HWND)0xFFFF && !wnd(h)) {
		pon_error(1400);              /* ERROR_INVALID_WINDOW_HANDLE */
		return 0;
	}
	v = SendMessageW(h, m, wp, lp);  /* (todo es del mismo proceso: contesta enseguida) */
	if (r)
		*r = v;
	return 1;
}
API(BOOL) SendNotifyMessageW(HWND h, u32 m, WPARAM wp, LPARAM lp)
{
	extern LRESULT WINAPI SendMessageW(HWND, u32, WPARAM, LPARAM);
	if (h != (HWND)0xFFFF && !wnd(h)) {
		pon_error(1400);
		return FALSE;
	}
	SendMessageW(h, m, wp, lp);
	return TRUE;
}
API(u32) RegisterClipboardFormatW(const WCHAR *n)
{
	extern u32 WINAPI RegisterClipboardFormatA(const char *n);
	char b[256];
	if (!n || !*n) {
		pon_error(87);
		return 0;
	}
	de_w(b, n, sizeof b);
	return RegisterClipboardFormatA(b);
}
API(i32) GetClipboardFormatNameW(u32 f, WCHAR *d, i32 n)
{
	extern u32 WINAPI GetAtomNameA(u16 a, char *d, i32 n);
	char b[256];
	u32 r;
	if (f < 0xC000 || n <= 0)
		return 0;
	r = GetAtomNameA((u16)f, b, sizeof b);
	if (!r)
		return 0;
	a_w(d, b, n);
	return wlen(d);
}
/* las clases: GetClassLongW y SetClassLongW (el procedimiento: de Unicode) */
API(u32) GetClassLongW(HWND h, i32 i)
{
	extern u32 WINAPI GetClassLongA(HWND h, i32 i);
	return GetClassLongA(h, i);
}
API(u32) SetClassLongW(HWND h, i32 i, i32 v)
{
	extern u32 WINAPI SetClassLongA(HWND h, i32 i, i32 v);
	Wnd *w = wnd(h);
	u32 r = SetClassLongA(h, i, v);
	if (w && i == -24) {              /* GCL_WNDPROC */
		int e = proc_es_w((void *)v);
		w->clase->unicode = e != 0 && !de_dentro((void *)v);
		if (e < 0)
			proc_apunta((void *)v, 1);
	}
	return r;
}
API(i32) GetClassNameW(HWND h, WCHAR *d, i32 n)
{
	Wnd *w = wnd(h);
	if (!w || n <= 0)
		return 0;
	a_w(d, w->clase->nombre, n);
	return wlen(d);
}
/* buscar ventanas: el título no distingue mayúsculas, como en Windows */
API(HWND) FindWindowW(const WCHAR *c, const WCHAR *n)
{
	extern HWND WINAPI FindWindowA(const char *c, const char *n);
	char bc[64], bn[256];
	return FindWindowA(nombre_a(c, bc, sizeof bc), n ? (de_w(bn, n, sizeof bn), bn) : 0);
}
API(HWND) FindWindowExW(HWND p, HWND tras, const WCHAR *c, const WCHAR *n)
{
	extern HWND WINAPI FindWindowExA(HWND p, HWND tras, const char *c, const char *n);
	char bc[64], bn[256];
	return FindWindowExA(p, tras, nombre_a(c, bc, sizeof bc), n ? (de_w(bn, n, sizeof bn), bn) : 0);
}
/* DrawTextExW: con DT_MODIFYSTRING (y DT_END_ELLIPSIS o DT_PATH_ELLIPSIS),
 * lo que queda se devuelve en el texto del programa */
API(i32) DrawTextExW(HDC h, WCHAR *t, i32 n, RECT *r, u32 f, void *p)
{
	extern i32 WINAPI DrawTextExA(HDC h, char *t, i32 n, RECT *r, u32 f, void *p);
	u32 l = n < 0 ? wlen(t) : (u32)n, k;
	char *b = l < 0x1000000 ? m_cero(l + 8) : 0;
	i32 res;
	if (!b)
		return 0;                            /* (AUDITORÍA 0.8.25, B9) */
	for (k = 0; k < l; k++)
		b[k] = (char)de_uni(t[k]);
	res = DrawTextExA(h, b, (i32)l, r, f, p);
	if ((f & 0x10000) && (f & 0xC000))      /* DT_MODIFYSTRING con DT_END/PATH_ELLIPSIS */
		for (k = 0; k <= l + 4 && k < l + 4; k++) {
			t[k] = a_uni((u8)b[k]);
			if (!b[k])
				break;
		}
	m_soltar(b);
	return res;
}

/* ---- los menús en W ---- */
typedef struct { u32 tam, mask, tipo, estado, id; HMENU sub; HBITMAP mc, mn; u32 dato; char *texto; u32 cch; HBITMAP mapa; } MII;
BOOL WINAPI GetMenuItemInfoA(HMENU h, u32 cual, BOOL pos, MII *mi);
BOOL WINAPI SetMenuItemInfoA(HMENU h, u32 cual, BOOL pos, const MII *mi);
BOOL WINAPI InsertMenuItemA(HMENU h, u32 cual, BOOL pos, const MII *mi);
BOOL WINAPI InsertMenuA(HMENU h, u32 pos, u32 fl, u32 id, const char *t);
BOOL WINAPI ModifyMenuA(HMENU h, u32 pos, u32 fl, u32 id, const char *t);
i32 WINAPI GetMenuStringA(HMENU h, u32 id, char *d, i32 n, u32 fl);
/* ¿lleva texto? (MIIM_STRING, o MIIM_TYPE con MFT_STRING) */
static int mii_texto(const MII *mi)
{
	if (mi->mask & 0x40)
		return 1;
	return (mi->mask & 0x10) && !(mi->tipo & (0x800 | 4 | 0x100));
}
static BOOL mii_w(HMENU h, u32 cual, BOOL pos, const MII *mi, int insertar)
{
	MII a;
	char *t = 0;
	BOOL r;
	if (!mi || (mi->tam != 48 && mi->tam != 44)) {
		pon_error(87);
		return FALSE;
	}
	a = *mi;
	if (a.tam == 44)
		a.mapa = 0;
	if (mii_texto(mi) && mi->texto && (u32)mi->texto >= 0x10000)
		a.texto = t = a_dup((const WCHAR *)mi->texto);
	r = insertar ? InsertMenuItemA(h, cual, pos, &a) : SetMenuItemInfoA(h, cual, pos, &a);
	m_soltar(t);
	return r;
}
API(BOOL) SetMenuItemInfoW(HMENU h, u32 cual, BOOL pos, const MII *mi) { return mii_w(h, cual, pos, mi, 0); }
API(BOOL) InsertMenuItemW(HMENU h, u32 cual, BOOL pos, const MII *mi) { return mii_w(h, cual, pos, mi, 1); }
API(BOOL) GetMenuItemInfoW(HMENU h, u32 cual, BOOL pos, MII *mi)
{
	MII a;
	char *b = 0;
	u32 cch;
	BOOL r;
	if (!mi || (mi->tam != 48 && mi->tam != 44)) {
		pon_error(87);
		return FALSE;
	}
	a = *mi;
	a.tam = 48;
	cch = mi->cch;
	if ((mi->mask & 0x50) && mi->texto && cch) {
		/* (AUDITORÍA 0.8.25, B9) el búfer de paso, de lo que mide el texto
		 * (antes, de cch: con 0x7FFFFFFF o 0xFFFFFFFF, «cch + 1» no cabía o
		 * daba la vuelta) */
		MII q = *mi;
		u32 cabe;
		q.tam = 48;
		q.texto = 0;
		q.cch = 0;
		cabe = GetMenuItemInfoA(h, cual, pos, &q) && q.cch < 0x100000 ? q.cch + 1 : 1;
		if (cabe > cch)
			cabe = cch;
		b = m_cero(cabe + 1);
		if (!b) {
			pon_error(8);
			return FALSE;
		}
		a.texto = b;
		a.cch = cabe;
	} else
		a.texto = 0;
	r = GetMenuItemInfoA(h, cual, pos, &a);
	if (r) {
		char *keep = (char *)mi->texto;
		u32 tam = mi->tam;
		*mi = a;
		mi->tam = tam;
		mi->texto = keep;
		if ((mi->mask & 0x50) && keep && cch) {
			a_w((WCHAR *)keep, b, cch);
			mi->cch = wlen((WCHAR *)keep);
		}
	}
	m_soltar(b);
	return r;
}
API(BOOL) InsertMenuW(HMENU h, u32 pos, u32 fl, u32 id, const WCHAR *t)
{
	char *b = 0;
	BOOL r;
	if (t && (u32)t >= 0x10000 && !(fl & (0x800 | 4 | 0x100)))
		b = a_dup(t);
	r = InsertMenuA(h, pos, fl, id, b ? b : (const char *)t);
	m_soltar(b);
	return r;
}
API(BOOL) ModifyMenuW(HMENU h, u32 pos, u32 fl, u32 id, const WCHAR *t)
{
	char *b = 0;
	BOOL r;
	if (t && (u32)t >= 0x10000 && !(fl & (0x800 | 4 | 0x100)))
		b = a_dup(t);
	r = ModifyMenuA(h, pos, fl, id, b ? b : (const char *)t);
	m_soltar(b);
	return r;
}
API(i32) GetMenuStringW(HMENU h, u32 id, WCHAR *d, i32 n, u32 fl)
{
	i32 l = GetMenuStringA(h, id, 0, 0, fl);
	char *b;
	if (!d || n <= 0)
		return l;
	b = l >= 0 && l < 0x100000 ? m_cero(l + 2) : 0;
	if (!b)
		return 0;                            /* (AUDITORÍA 0.8.25, B9) */
	GetMenuStringA(h, id, b, l + 1, fl);
	a_w(d, b, n);
	m_soltar(b);
	return wlen(d);
}

/* ---- el teclado: Hispa-Pentium tiene una distribución, la española
 * (KLID 0000040A, HKL 0C0A0C0A: español con el orden moderno, como un
 * Windows en español de España) ---- */
#define HKL_ES ((HANDLE)0x0C0A0C0A)
static int klid_es(const char *n)
{
	/* la española (tradicional y moderna) */
	return !stricmp_(n, "0000040A") || !stricmp_(n, "00000C0A") || !stricmp_(n, "0000040a");
}
API(HANDLE) LoadKeyboardLayoutA(const char *n, u32 f)
{
	(void)f;
	if (!n) {
		pon_error(87);
		return 0;
	}
	/* otra distribución no la hay; con KLF_SUBSTITUTE_OK o sin ella, Windows
	 * da entonces la que hay (la de por defecto) */
	if (!klid_es(n))
		traza("LoadKeyboardLayout(%s): solo está la española", n);
	return HKL_ES;
}
API(HANDLE) LoadKeyboardLayoutW(const WCHAR *n, u32 f)
{
	char b[16];
	if (!n) {
		pon_error(87);
		return 0;
	}
	de_w(b, n, sizeof b);
	return LoadKeyboardLayoutA(b, f);
}
API(BOOL) GetKeyboardLayoutNameW(WCHAR *d)
{
	if (!d) {
		pon_error(87);
		return FALSE;
	}
	a_w(d, "0000040A", 9);
	return TRUE;
}
API(i32) GetKeyboardLayoutList(i32 n, HANDLE *l)
{
	if (n == 0 || !l)
		return 1;
	l[0] = HKL_ES;
	return 1;
}
API(HANDLE) ActivateKeyboardLayout(HANDLE hkl, u32 f)
{
	(void)f;
	/* HKL_NEXT (1) y HKL_PREV (0): con una sola, es la misma */
	if (hkl == HKL_ES || hkl == (HANDLE)0 || hkl == (HANDLE)1 || ((u32)hkl & 0xFFFF) == 0x0C0A || ((u32)hkl & 0xFFFF) == 0x040A)
		return HKL_ES;
	pon_error(87);
	return 0;
}
API(BOOL) UnloadKeyboardLayout(HANDLE hkl) { (void)hkl; return FALSE; }   /* (la única no se quita) */
API(i32) GetKeyNameTextW(i32 lp, WCHAR *d, i32 n)
{
	extern i32 WINAPI GetKeyNameTextA(i32 lp, char *d, i32 n);
	char b[64];
	if (!d || n <= 0)
		return 0;
	GetKeyNameTextA(lp, b, sizeof b);
	a_w(d, b, n);
	return wlen(d);
}

/* ---------------------------------------------------------------------------
 *  MDI: la ventana de dentro (MDICLIENT), DefFrameProc y DefMDIChildProc
 * ------------------------------------------------------------------------- */
#define WM_MDIDESTROY 0x0221
#define WM_MDIACTIVATE 0x0222
#define WM_MDIRESTORE 0x0223
#define WM_MDINEXT 0x0224
#define WM_MDIMAXIMIZE 0x0225
#define WM_MDITILE 0x0226
#define WM_MDICASCADE 0x0227
#define WM_MDIICONARRANGE 0x0228
#define WM_MDISETMENU 0x0230
#define WM_CHILDACTIVATE 0x0022
#define WS_EX_MDICHILD 0x40
typedef struct { HANDLE menu_ventana; u32 primer_id; Wnd *activa; u32 n; } Mdi;
static Mdi *mdi_de(Wnd *w) { return w && w->clase && !stricmp_(w->clase->nombre, "MDICLIENT") ? (Mdi *)w->ctl : 0; }
static void mdi_activa(Wnd *c, Wnd *h)
{
	Mdi *m = mdi_de(c);
	Wnd *antes;
	if (!m || m->activa == h)
		return;
	antes = m->activa;
	m->activa = h;
	if (antes && wnd((HWND)antes))
		SendMessageA((HWND)antes, WM_MDIACTIVATE, (WPARAM)antes, (LPARAM)h);
	if (h) {
		SetWindowPos((HWND)h, 0, 0, 0, 0, 0, 3);     /* encima de sus hermanas */
		SendMessageA((HWND)h, WM_MDIACTIVATE, (WPARAM)antes, (LPARAM)h);
		SetFocus((HWND)h);
	}
}
static LRESULT WINAPI proc_mdi(HWND h, u32 msg, WPARAM wp, LPARAM lp)
{
	Wnd *w = wnd(h);
	Mdi *m;
	if (!w)
		return 0;
	if (msg == WM_CREATE) {
		const u32 *cs = (const u32 *)lp, *cc = cs ? (const u32 *)cs[0] : 0;
		w->ctl = m_cero(sizeof(Mdi));
		if (!w->ctl)
			return -1;                       /* (AUDITORÍA 0.8.25, B9) sin memoria: no se crea */
		if (cc) {
			((Mdi *)w->ctl)->menu_ventana = (HANDLE)cc[0];
			((Mdi *)w->ctl)->primer_id = cc[1];
		}
		return 0;
	}
	m = mdi_de(w);
	if (!m)
		return DefWindowProcA(h, msg, wp, lp);
	switch (msg) {
	case WM_MDICREATE: {
		const u32 *c = (const u32 *)lp;
		HWND n;
		u32 st;
		if (!c)
			return 0;
		st = WS_CHILD | WS_CLIPSIBLINGS | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | (c[7] & ~(WS_POPUP)) | WS_VISIBLE;
		{
			const void *antes = mdi_creando;
			mdi_creando = c;                 /* (AUDITORÍA 0.8.25, B8) */
			n = CreateWindowExA(WS_EX_MDICHILD, (const char *)c[0], (const char *)c[1], st, (i32)c[3], (i32)c[4], (i32)c[5], (i32)c[6],
				h, (HMENU)(m->primer_id + m->n), (HINSTANCE)c[2], (void *)c);
			mdi_creando = antes;
		}
		if (n) {
			m->n++;
			mdi_activa(w, wnd(n));
		}
		return (LRESULT)n;
	}
	case WM_MDIDESTROY: {
		Wnd *x = wnd((HWND)wp);
		if (x && x->padre == w) {
			if (m->activa == x)
				m->activa = 0;
			DestroyWindow((HWND)x);
			if (m->n)
				m->n--;
			if (!m->activa && w->hijas)
				mdi_activa(w, w->hijas);
		}
		return 0;
	}
	case WM_MDIACTIVATE:
		mdi_activa(w, wnd((HWND)wp));
		return 0;
	case WM_MDIGETACTIVE:
		if (lp)
			*(BOOL *)lp = m->activa && m->activa->maxi;
		return (LRESULT)m->activa;
	case WM_MDINEXT: {
		Wnd *x = m->activa ? m->activa->sig : 0;
		if (!x)
			x = w->hijas;
		if (x)
			mdi_activa(w, x);
		return 0;
	}
	case WM_MDIMAXIMIZE: {
		Wnd *x = wnd((HWND)wp);
		RECT r;
		if (x) {
			GetClientRect(h, &r);
			MoveWindow((HWND)x, 0, 0, r.right, r.bottom, TRUE);
			x->maxi = 1;
		}
		return 0;
	}
	case WM_MDIRESTORE: {
		Wnd *x = wnd((HWND)wp);
		if (x)
			x->maxi = 0;
		return 0;
	}
	case WM_MDICASCADE: case WM_MDITILE: {
		/* en cascada (o una debajo de otra, con MDITILE) */
		RECT r;
		Wnd *x;
		u32 k = 0, n = 0;
		GetClientRect(h, &r);
		for (x = w->hijas; x; x = x->sig)
			n++;
		for (x = w->hijas; x; x = x->sig, k++) {
			if (msg == WM_MDICASCADE)
				MoveWindow((HWND)x, k * 24, k * 24, r.right * 2 / 3, r.bottom * 2 / 3, TRUE);
			else
				MoveWindow((HWND)x, 0, n ? k * r.bottom / n : 0, r.right, n ? r.bottom / n : r.bottom, TRUE);
		}
		return n != 0;
	}
	case WM_MDIICONARRANGE:
		return 0;
	case WM_MDISETMENU:
		return 0;                         /* (la barra es la del marco; no hay menú «Ventana») */
	case WM_DESTROY:
		m_soltar(w->ctl);
		w->ctl = 0;
		return 0;
	}
	return DefWindowProcA(h, msg, wp, lp);
}
void registrar_mdi(void)
{
	extern u16 WINAPI RegisterClassA(const void *w);
	struct { u32 estilo; WNDPROC proc; i32 extra_c, extra; HINSTANCE inst; HICON ic; HCURSOR cur; HBRUSH fondo; const char *menu, *nombre; } c;
	Clase *k;
	memset(&c, 0, sizeof c);
	c.proc = proc_mdi;
	c.fondo = (HBRUSH)(12 + 1);           /* COLOR_APPWORKSPACE */
	c.nombre = "MDICLIENT";
	RegisterClassA(&c);
	if ((k = clase_de("MDICLIENT")))
		k->propia = 1;
}
API(LRESULT) DefFrameProcA(HWND h, HWND cliente, u32 m, WPARAM wp, LPARAM lp)
{
	Wnd *c = wnd(cliente);
	Mdi *x = mdi_de(c);
	switch (m) {
	case WM_SIZE:
		if (c) {
			RECT r;
			GetClientRect(h, &r);
			MoveWindow(cliente, 0, 0, r.right, r.bottom, TRUE);
		}
		return 0;
	case WM_SETFOCUS:
		if (c)
			SetFocus(x && x->activa ? (HWND)x->activa : cliente);
		return 0;
	case WM_COMMAND:
		/* lo del menú que no es del marco, a la hija activa */
		if (x && x->activa && LOWORD(wp) < 0xF000)
			return SendMessageA((HWND)x->activa, m, wp, lp);
		break;
	case WM_NCACTIVATE:
		if (x && x->activa)
			SendMessageA((HWND)x->activa, m, wp, lp);
		break;
	}
	return DefWindowProcA(h, m, wp, lp);
}
API(LRESULT) DefFrameProcW(HWND h, HWND cliente, u32 m, WPARAM wp, LPARAM lp)
{
	extern LRESULT WINAPI DefWindowProcW(HWND h, u32 m, WPARAM wp, LPARAM lp);
	switch (m) {
	case WM_SIZE: case WM_SETFOCUS: case WM_COMMAND: case WM_NCACTIVATE:
		return DefFrameProcA(h, cliente, m, wp, lp);
	}
	return DefWindowProcW(h, m, wp, lp);
}
static LRESULT hija_mdi(HWND h, u32 m, WPARAM wp, LPARAM lp, int w_)
{
	extern LRESULT WINAPI DefWindowProcW(HWND h, u32 m, WPARAM wp, LPARAM lp);
	Wnd *w = wnd(h), *c = w ? w->padre : 0;
	switch (m) {
	case WM_CHILDACTIVATE:
	case WM_MOUSEACTIVATE:
		if (c)
			mdi_activa(c, w);
		return m == WM_MOUSEACTIVATE ? 1 : 0;
	case WM_SYSCOMMAND:
		switch (wp & 0xFFF0) {
		case 0xF060:                     /* SC_CLOSE */
			SendMessageA(h, WM_CLOSE, 0, 0);
			return 0;
		case 0xF030:                     /* SC_MAXIMIZE */
			if (c)
				SendMessageA((HWND)c, WM_MDIMAXIMIZE, (WPARAM)h, 0);
			return 0;
		case 0xF040:                     /* SC_NEXTWINDOW */
			if (c)
				SendMessageA((HWND)c, WM_MDINEXT, 0, 0);
			return 0;
		}
		break;
	case WM_CLOSE:
		if (c && mdi_de(c)) {
			SendMessageA((HWND)c, WM_MDIDESTROY, (WPARAM)h, 0);
			return 0;
		}
		break;
	}
	return w_ ? DefWindowProcW(h, m, wp, lp) : DefWindowProcA(h, m, wp, lp);
}
API(LRESULT) DefMDIChildProcA(HWND h, u32 m, WPARAM wp, LPARAM lp) { return hija_mdi(h, m, wp, lp, 0); }
API(LRESULT) DefMDIChildProcW(HWND h, u32 m, WPARAM wp, LPARAM lp) { return hija_mdi(h, m, wp, lp, 1); }
API(HWND) CreateMDIWindowA(const char *cl, const char *ti, u32 st, i32 x, i32 y, i32 an, i32 al, HWND cliente, HINSTANCE in, LPARAM lp)
{
	u32 c[9] = { (u32)cl, (u32)ti, (u32)in, (u32)x, (u32)y, (u32)an, (u32)al, st, (u32)lp };
	return (HWND)SendMessageA(cliente, WM_MDICREATE, 0, (LPARAM)c);
}
API(HWND) CreateMDIWindowW(const WCHAR *cl, const WCHAR *ti, u32 st, i32 x, i32 y, i32 an, i32 al, HWND cliente, HINSTANCE in, LPARAM lp)
{
	char bc[64];
	char *t = ti ? a_dup(ti) : 0;
	HWND r = CreateMDIWindowA(nombre_a(cl, bc, sizeof bc), t, st, x, y, an, al, cliente, in, lp);
	m_soltar(t);
	return r;
}
API(BOOL) TranslateMDISysAccel(HWND h, MSG *m)
{
	/* Ctrl+F4 cierra la hija activa y Ctrl+F6 pasa a la siguiente */
	Mdi *x = mdi_de(wnd(h));
	extern int teclas_control(void);
	if (!x || !m || m->message != 0x100 || !teclas_control() || !x->activa)
		return FALSE;
	if (m->wParam == 0x73) {
		SendMessageA((HWND)x->activa, WM_SYSCOMMAND, 0xF060, 0);
		return TRUE;
	}
	if (m->wParam == 0x75) {
		SendMessageA(h, WM_MDINEXT, 0, 0);
		return TRUE;
	}
	return FALSE;
}
