/* INSVEN.EXE - (INSTALA) prueba de las ventanas en Unicode y de lo de USER32,
 * GDI32, MSIMG32, COMDLG32 y SHELL32 que pedía el instalador de Carlos (Inno
 * Setup 5 en Unicode, hecho con Delphi 2009): la ventana de Unicode y los
 * textos entre ANSI y Unicode (WM_SETTEXT, WM_GETTEXT, WM_CHAR, EM_ y LB_
 * por CallWindowProcW, como subclasifica Delphi: GetClassInfoW de LISTBOX y
 * una clase suya), los menús en W, las clases, buscar ventanas, DrawTextExW,
 * los ganchos (WH_CBT, WH_GETMESSAGE, WH_KEYBOARD), el teclado, el MDI, el
 * RichEdit (EM_STREAMIN con RTF), AlphaBlend, TransparentBlt, GradientFill,
 * ExtFloodFill, LineDDA, GetDCOrgEx, las letras de un .TTF (AddFontResourceW
 * y EnumFontsW), GetOpenFileNameW y SHBrowseForFolderW (contestados por un
 * temporizador) y la versión de Windows que ve un programa en Unicode (XP).
 * En el escritorio; lo que ve, en INSVEN.TXT, en su carpeta.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ins.h"

/* USER32 */
i32 WINAPI SendMessageW(HWND, u32, u32, i32);
i32 WINAPI SendMessageA(HWND, u32, u32, i32);
BOOL WINAPI PostMessageW(HWND, u32, u32, i32);
BOOL WINAPI GetMessageW(MSG *, HWND, u32, u32);
BOOL WINAPI PeekMessageW(MSG *, HWND, u32, u32, u32);
i32 WINAPI DispatchMessageW(const MSG *);
i32 WINAPI DispatchMessageA(const MSG *);
i32 WINAPI CallWindowProcW(WNDPROC, HWND, u32, u32, i32);
i32 WINAPI SetWindowLongW(HWND, int, i32);
i32 WINAPI GetWindowLongW(HWND, int);
BOOL WINAPI IsWindowUnicode(HWND);
BOOL WINAPI IsWindow(HWND);
BOOL WINAPI SetWindowTextW(HWND, const WCHAR *);
int WINAPI GetWindowTextW(HWND, WCHAR *, int);
int WINAPI GetWindowTextA(HWND, char *, int);
BOOL WINAPI SetWindowTextA(HWND, const char *);
HWND WINAPI GetDlgItem(HWND, int);
WCHAR *WINAPI CharNextW(const WCHAR *);
HANDLE WINAPI CreateMenu(void);
HANDLE WINAPI CreatePopupMenu(void);
BOOL WINAPI DestroyMenu(HANDLE);
BOOL WINAPI InsertMenuW(HANDLE, u32, u32, u32, const WCHAR *);
typedef struct { u32 tam, mask, tipo, estado, id; HANDLE sub, mc, mn; u32 dato; WCHAR *texto; u32 cch; HANDLE mapa; } MENUITEMINFOW;
BOOL WINAPI InsertMenuItemW(HANDLE, u32, BOOL, const MENUITEMINFOW *);
BOOL WINAPI GetMenuItemInfoW(HANDLE, u32, BOOL, MENUITEMINFOW *);
BOOL WINAPI SetMenuItemInfoW(HANDLE, u32, BOOL, const MENUITEMINFOW *);
int WINAPI GetMenuStringW(HANDLE, u32, WCHAR *, int, u32);
int WINAPI GetMenuItemCount(HANDLE);
u32 WINAPI GetClassLongW(HWND, int);
u32 WINAPI SetClassLongW(HWND, int, i32);
i32 WINAPI SendMessageTimeoutW(HWND, u32, u32, i32, u32, u32, u32 *);
BOOL WINAPI SendNotifyMessageW(HWND, u32, u32, i32);
u32 WINAPI RegisterClipboardFormatW(const WCHAR *);
u32 WINAPI RegisterClipboardFormatA(const char *);
HWND WINAPI FindWindowW(const WCHAR *, const WCHAR *);
HWND WINAPI FindWindowExW(HWND, HWND, const WCHAR *, const WCHAR *);
typedef struct { u32 tam; int tab, izq, der; u32 dibujado; } DRAWTEXTPARAMS;
int WINAPI DrawTextExW(HDC, WCHAR *, int, RECT *, u32, DRAWTEXTPARAMS *);
typedef i32 (WINAPI *HOOKPROC)(int, u32, i32);
HANDLE WINAPI SetWindowsHookExW(int, HOOKPROC, HINSTANCE, u32);
BOOL WINAPI UnhookWindowsHookEx(HANDLE);
i32 WINAPI CallNextHookEx(HANDLE, int, u32, i32);
HANDLE WINAPI LoadKeyboardLayoutW(const WCHAR *, u32);
BOOL WINAPI GetKeyboardLayoutNameW(WCHAR *);
int WINAPI GetKeyboardLayoutList(int, HANDLE *);
HANDLE WINAPI ActivateKeyboardLayout(HANDLE, u32);
int WINAPI GetKeyNameTextW(i32, WCHAR *, int);
i32 WINAPI DefFrameProcW(HWND, HWND, u32, u32, i32);
i32 WINAPI DefMDIChildProcW(HWND, u32, u32, i32);
HWND WINAPI CreateMDIWindowW(const WCHAR *, const WCHAR *, u32, int, int, int, int, HWND, HINSTANCE, i32);
u32 WINAPI SetTimer(HWND, u32, u32, void *);
BOOL WINAPI KillTimer(HWND, u32);
BOOL WINAPI MoveWindow(HWND, int, int, int, int, BOOL);
BOOL WINAPI GetWindowRect(HWND, RECT *);
HWND WINAPI GetParent(HWND);
/* GDI32 y MSIMG32 */
typedef struct { u32 tam; i32 an, al; u16 planos, bits; u32 comp, tamimg; i32 xpm, ypm; u32 usados, imp; } BITMAPINFOHEADER;
HANDLE WINAPI CreateDIBSection(HDC, const void *, u32, void **, HANDLE, u32);
HANDLE WINAPI SelectObject(HDC, HANDLE);
HANDLE WINAPI CreateSolidBrush(u32);
int WINAPI FillRect(HDC, const RECT *, HANDLE);
u32 WINAPI GetPixel(HDC, int, int);
u32 WINAPI SetPixel(HDC, int, int, u32);
BOOL WINAPI Rectangle(HDC, int, int, int, int);
HANDLE WINAPI GetStockObject(int);
BOOL WINAPI AlphaBlend(HDC, int, int, int, int, HDC, int, int, int, int, u32);
BOOL WINAPI TransparentBlt(HDC, int, int, int, int, HDC, int, int, int, int, u32);
typedef struct { i32 x, y; u16 r, g, b, a; } TRIVERTEX;
BOOL WINAPI GradientFill(HDC, TRIVERTEX *, u32, void *, u32, u32);
BOOL WINAPI ExtFloodFill(HDC, int, int, u32, u32);
BOOL WINAPI LineDDA(int, int, int, int, void (WINAPI *)(int, int, i32), i32);
BOOL WINAPI GetDCOrgEx(HDC, POINT *);
int WINAPI AddFontResourceW(const WCHAR *);
BOOL WINAPI RemoveFontResourceW(const WCHAR *);
typedef int (WINAPI *FONTENUMPROCW)(const void *, const void *, u32, i32);
int WINAPI EnumFontsW(HDC, const WCHAR *, FONTENUMPROCW, i32);
typedef struct { i32 cx, cy; } SIZE_;
BOOL WINAPI GetTextExtentPointW(HDC, const WCHAR *, int, SIZE_ *);

static FILE *sal;
#define DI(...) do { fprintf(sal, __VA_ARGS__); fflush(sal); } while (0)

/* ---- la ventana de Unicode: apunta lo que le llega ---- */
static WCHAR visto_settext[64];
static u32 visto_char, visto_crea;
static WCHAR visto_crea_titulo[64];
static i32 WINAPI proc_w(HWND h, u32 m, u32 wp, i32 lp)
{
	if (m == 0x0C && lp)                       /* WM_SETTEXT */
		lstrcpynW(visto_settext, (const WCHAR *)lp, 64);
	if (m == WM_CHAR)
		visto_char = wp;
	if (m == 0x81 && lp) {                     /* WM_NCCREATE: CREATESTRUCTW */
		const u32 *cs = (const u32 *)lp;
		visto_crea++;
		if (cs[9])
			lstrcpynW(visto_crea_titulo, (const WCHAR *)cs[9], 64);
	}
	return DefWindowProcW(h, m, wp, lp);
}
/* ---- una subclase de EDIT, como las de Delphi (SetWindowLongW y CallWindowProcW) ---- */
static WNDPROC edit_antes;
static WCHAR edit_visto[64];
static i32 WINAPI proc_edit(HWND h, u32 m, u32 wp, i32 lp)
{
	if (m == 0x0C && lp)
		lstrcpynW(edit_visto, (const WCHAR *)lp, 64);
	return CallWindowProcW(edit_antes, h, m, wp, lp);
}
/* ---- una clase propia con el procedimiento de LISTBOX debajo (GetClassInfoW) ---- */
static WNDPROC lista_base;
static int lista_mensajes;
static i32 WINAPI proc_lista(HWND h, u32 m, u32 wp, i32 lp)
{
	lista_mensajes++;
	return CallWindowProcW(lista_base, h, m, wp, lp);
}
/* ---- los ganchos ---- */
static HANDLE g_cbt, g_msg, g_tec;
static int cbt_crea, cbt_no, msg_vistos, tec_vistas;
static HWND cbt_ultima;
static i32 WINAPI gancho_cbt(int c, u32 wp, i32 lp)
{
	if (c == 3) {                              /* HCBT_CREATEWND */
		const u32 *cs = *(const u32 **)lp;
		cbt_crea++;
		cbt_ultima = (HWND)wp;
		if (cs && cs[9] && !memcmp((const void *)cs[9], u"NO", 4) == 0 && 0)
			return 1;
		if (cs && cs[9] && ((const WCHAR *)cs[9])[0] == 'N' && ((const WCHAR *)cs[9])[1] == 'O' && ((const WCHAR *)cs[9])[2] == 0) {
			cbt_no++;
			return 1;                          /* que no se cree */
		}
	}
	return CallNextHookEx(g_cbt, c, wp, lp);
}
static i32 WINAPI gancho_msg(int c, u32 wp, i32 lp)
{
	const MSG *m = (const MSG *)lp;
	if (m->message == 0x8123)
		msg_vistos++;
	return CallNextHookEx(g_msg, c, wp, lp);
}
static i32 WINAPI gancho_tec(int c, u32 wp, i32 lp)
{
	if (wp == 0x7B)                            /* F12 */
		tec_vistas++;
	return CallNextHookEx(g_tec, c, wp, lp);
}
/* ---- MDI ---- */
static HWND mdi_cliente;
static i32 WINAPI proc_marco(HWND h, u32 m, u32 wp, i32 lp) { return DefFrameProcW(h, mdi_cliente, m, wp, lp); }
static int hija_creada;
static i32 WINAPI proc_hija(HWND h, u32 m, u32 wp, i32 lp)
{
	if (m == 1)
		hija_creada++;
	return DefMDIChildProcW(h, m, wp, lp);
}
/* ---- lo que contesta los cuadros (temporizadores) ---- */
static int t_archivo, t_carpeta;
static void WINAPI tic_archivo(HWND w, u32 m, u32 id, u32 t)
{
	HWND d = FindWindowW(0, W("Elija el archivo de prueba"));
	(void)w; (void)m; (void)t;
	if (!d)
		return;
	KillTimer(0, id);
	t_archivo++;
	SetWindowTextW(GetDlgItem(d, 1103), W("INSK32.EXE"));
	PostMessageW(d, 0x111, 1, 0);           /* WM_COMMAND IDOK */
}
static void WINAPI tic_carpeta(HWND w, u32 m, u32 id, u32 t)
{
	HWND d = FindWindowW(0, W("Buscar carpeta"));
	(void)w; (void)m; (void)t;
	if (!d)
		return;
	KillTimer(0, id);
	t_carpeta++;
	PostMessageW(d, 0x111, 1, 0);
}
static int bff_init;
static i32 WINAPI bff(HWND h, u32 m, i32 lp, i32 dato)
{
	if (m == 1) {                              /* BFFM_INITIALIZED */
		bff_init = dato;
		SendMessageW(h, 0x467, 1, (i32)W("C:\\JUEGOS"));   /* BFFM_SETSELECTIONW */
	}
	return 0;
}
static int ddas;
static void WINAPI dda(int x, int y, i32 lp) { (void)x; (void)y; (void)lp; ddas++; }
static int letra_vista;
static int WINAPI letra(const void *lf, const void *tm, u32 t, i32 lp)
{
	(void)tm; (void)t; (void)lp;
	if (!strcmp(aa((const WCHAR *)((const u8 *)lf + 28)), "Letra de Prueba"))
		letra_vista++;
	return 1;
}
static void bombea(int ms)
{
	MSG msg;
	u32 t = GetTickCount();
	while (GetTickCount() - t < (u32)ms) {
		while (PeekMessageW(&msg, 0, 0, 0, PM_REMOVE))
			DispatchMessageW(&msg);
		Sleep(20);
	}
}
/* lee un punto de una sección DIB de 32 bits */
static u32 punto(u32 *b, int an, int x, int y) { return b[y * an + x] & 0xFFFFFF; }
static HDC dib(int an, int al, u32 **bits)
{
	BITMAPINFOHEADER bi;
	HDC d = CreateCompatibleDC(0);
	memset(&bi, 0, sizeof bi);
	bi.tam = sizeof bi; bi.an = an; bi.al = -al; bi.planos = 1; bi.bits = 32;
	SelectObject(d, CreateDIBSection(d, &bi, 0, (void **)bits, 0, 0));
	return d;
}

int main(void)
{
	WNDCLASSW wc, li;
	HWND v, e, l;
	WCHAR w[300];
	char b[300];
	u32 r, n;
	MSG msg;
	sal = fopen("C:\\JUEGOS\\INSVEN.TXT", "w");
	if (!sal)
		return 1;
	/* ---- la versión: un programa en Unicode ve un XP SP3 ---- */
	{
		u8 ex[284];
		u32 g = GetVersion();
		memset(ex, 0, sizeof ex);
		*(u32 *)ex = sizeof ex;
		GetVersionExW(ex);
		DI("version: %u.%u %s %u | ex: %u.%u %u %u [%s] %u %x %u\n", g & 0xFF, (g >> 8) & 0xFF, g & 0x80000000u ? "9x" : "nt", g >> 16,
		   *(u32 *)(ex + 4), *(u32 *)(ex + 8), *(u32 *)(ex + 12), *(u32 *)(ex + 16), aa((WCHAR *)(ex + 20)), *(u16 *)(ex + 276), *(u16 *)(ex + 280), ex[282]);
	}
	/* ---- los ganchos, antes de crear nada ---- */
	g_cbt = SetWindowsHookExW(5, gancho_cbt, 0, GetCurrentThreadId());
	g_msg = SetWindowsHookExW(3, gancho_msg, 0, GetCurrentThreadId());
	g_tec = SetWindowsHookExW(2, gancho_tec, 0, GetCurrentThreadId());
	/* ---- la ventana de Unicode ---- */
	memset(&wc, 0, sizeof wc);
	wc.proc = proc_w;
	wc.clase = W("InsVentanaW");
	wc.fondo = (HANDLE)(5 + 1);
	RegisterClassW(&wc);
	v = CreateWindowExW(0, W("InsVentanaW"), W("Instalación – Prueba €"), WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 560, 420, 0, 0, 0, 0);
	DI("ventana: %s %u %u [%s]\n", v ? "si" : "no", IsWindowUnicode(v), visto_crea, hx(visto_crea_titulo, 22));
	DI("cbt: %d %s\n", cbt_crea, cbt_ultima == v ? "la_ventana" : "otra");
	{
		HWND no = CreateWindowExW(0, W("InsVentanaW"), W("NO"), WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, 0, 0, 0, 0);
		DI("cbt_no: %s %d\n", no ? "creada" : "nulo", cbt_no);
	}
	r = SetWindowTextW(v, W("Señal €"));
	n = GetWindowTextW(v, w, 300);
	DI("settextw: %u [%s] | gettextw: %u [%s]", r, hx(visto_settext, 7), n, hx(w, 7));
	n = GetWindowTextA(v, b, sizeof b);
	DI(" | gettexta: %u %02x %02x\n", n, (u8)b[2], (u8)b[6]);
	SetWindowTextA(v, "Ma\xF1" "ana \x80");
	DI("settexta: [%s]\n", hx(visto_settext, 7));
	/* WM_CHAR: lo que se manda en Unicode llega en Unicode; GetMessageW lo da en Unicode */
	PostMessageW(v, WM_CHAR, 0x20AC, 1);
	r = 0;
	while (PeekMessageW(&msg, v, WM_CHAR, WM_CHAR, PM_REMOVE)) {
		r = msg.wParam;
		DispatchMessageW(&msg);
	}
	DI("wm_char: %04x %04x", r, visto_char);
	SendMessageA(v, WM_CHAR, 0xF1, 1);
	DI(" | desde_a: %04x\n", visto_char);
	/* ---- un EDIT subclasificado por la W ---- */
	e = CreateWindowExW(0x200, W("EDIT"), W("Línea"), 0x50010080, 10, 10, 200, 24, v, (HANDLE)7, 0, 0);
	r = IsWindowUnicode(e);
	edit_antes = (WNDPROC)SetWindowLongW(e, -4, (i32)proc_edit);
	DI("edit: %u %u", r, IsWindowUnicode(e));
	SetWindowTextW(e, W("Año ñandú"));
	GetWindowTextA(e, b, sizeof b);
	DI(" | settext [%s] [%02x %02x]", hx(edit_visto, 9), (u8)b[1], (u8)b[4]);
	SendMessageW(e, 0xB1, 9, 9);           /* EM_SETSEL al final */
	SendMessageW(e, 0xC2, 0, (i32)W(" €"));    /* EM_REPLACESEL */
	n = GetWindowTextW(e, w, 300);
	DI(" | replacesel %u [%s]", n, hx(w + 9, 2));
	{
		WCHAR ln[32];
		*(u16 *)ln = 30;
		n = SendMessageW(e, 0xC4, 0, (i32)ln);        /* EM_GETLINE */
		DI(" | getline %u %04x\n", n, ln[1]);
	}
	/* ---- una clase con LISTBOX debajo (como TListBox de Delphi) ---- */
	memset(&li, 0, sizeof li);
	r = GetClassInfoW(0, W("LISTBOX"), &li);
	lista_base = li.proc;
	li.proc = proc_lista;
	li.clase = W("InsLista");
	RegisterClassW(&li);
	l = CreateWindowExW(0x200, W("InsLista"), W(""), 0x50A10001 | 0x40, 10, 40, 200, 120, v, (HANDLE)8, 0, 0);
	SendMessageW(l, 0x180, 0, (i32)W("Opción ñ"));             /* LB_ADDSTRING */
	SendMessageW(l, 0x180, 0, (i32)W("Segunda €"));
	n = SendMessageW(l, 0x18A, 1, 0);                          /* LB_GETTEXTLEN */
	memset(w, 0, sizeof w);
	r = SendMessageW(l, 0x189, 1, (i32)w);                     /* LB_GETTEXT */
	DI("lista: %u %s %u %u [%s]", IsWindowUnicode(l), lista_mensajes > 3 ? "pasan" : "no", n, r, hx(w, 9));
	r = SendMessageW(l, 0x1A2, (u32)-1, (i32)W("opción Ñ"));   /* LB_FINDSTRINGEXACT */
	SendMessageA(l, 0x189, 0, (i32)b);
	DI(" | find %d | a [%02x]\n", (int)r, (u8)b[6]);
	/* ---- los menús en W ---- */
	{
		HANDLE mb = CreateMenu(), mp = CreatePopupMenu();
		MENUITEMINFOW mi;
		r = InsertMenuW(mp, (u32)-1, 0x400, 101, W("&Abrir…"));
		memset(&mi, 0, sizeof mi);
		mi.tam = sizeof mi; mi.mask = 0x40 | 2; mi.id = 102; mi.texto = (WCHAR *)W("&Señal");
		n = InsertMenuItemW(mp, 1, TRUE, &mi);
		DI("menuw: %u %u %d", r, n, GetMenuItemCount(mp));
		n = GetMenuStringW(mp, 101, w, 300, 0);
		DI(" | string %u [%s]", n, hx(w, 7));
		memset(&mi, 0, sizeof mi);
		mi.tam = sizeof mi; mi.mask = 0x40; mi.texto = w; mi.cch = 300;
		r = GetMenuItemInfoW(mp, 102, FALSE, &mi);
		DI(" | iteminfo %u %u [%s]", r, mi.cch, hx(w, 6));
		mi.mask = 0x40; mi.texto = (WCHAR *)W("Otro €");
		SetMenuItemInfoW(mp, 1, TRUE, &mi);
		GetMenuStringW(mp, 1, w, 300, 0x400);
		DI(" | setitem [%s]", hx(w, 6));
		memset(&mi, 0, sizeof mi);
		mi.tam = sizeof mi; mi.mask = 0x40; mi.texto = 0;
		GetMenuItemInfoW(mp, 1, TRUE, &mi);
		DI(" | largo %u\n", mi.cch);
		DestroyMenu(mb);
		DestroyMenu(mp);
	}
	/* ---- las clases, buscar ventanas, mandar ---- */
	{
		u32 c0 = GetClassLongW(v, -10);
		u32 a = SetClassLongW(v, -10, 16);
		DI("classlongw: %u %u %u", c0, a, GetClassLongW(v, -10));
		DI(" | wndproc %s", GetClassLongW(v, -24) == (u32)proc_w ? "el_suyo" : "otro");
		r = SendMessageTimeoutW(v, 0x0E, 0, 0, 2, 1000, &n);  /* WM_GETTEXTLENGTH */
		DI(" | timeout %u %u", r, n);
		r = SendMessageTimeoutW((HWND)0x12345678, 0x0E, 0, 0, 2, 1000, &n);
		DI(" | ajena %u %u", r, GetLastError());
		r = SendNotifyMessageW(v, 0x0E, 0, 0);
		DI(" | notify %u", r);
		r = SendNotifyMessageW((HWND)0x20000400, 0x0E, 0, 0);
		DI(" %u %u\n", r, GetLastError());
		DI("clipboardformatw: %s\n", RegisterClipboardFormatW(W("Formato de Inno")) == RegisterClipboardFormatA("Formato de Inno") ? "igual" : "distinto");
		DI("findwindoww: %s %s %s", FindWindowW(W("InsVentanaW"), 0) == v ? "la_ventana" : "otra", FindWindowW(0, W("MAÑANA €")) == v ? "sin_mayusculas" : "no",
		   FindWindowW(W("NoHayClase"), 0) ? "algo" : "nulo");
		DI(" | ex %s %s\n", FindWindowExW(v, 0, W("EDIT"), 0) == e ? "el_edit" : "otro", FindWindowExW(v, e, W("InsLista"), 0) == l ? "la_lista" : "otra");
		DI("charnextw: %d %d\n", (int)(CharNextW(W("ab")) - W("ab")), *CharNextW(W("")) == 0);
	}
	/* ---- DrawTextExW ---- */
	{
		HDC d = GetDC(v);
		RECT rc = { 0, 0, 200, 0 };
		WCHAR t[64];
		DRAWTEXTPARAMS p = { sizeof p, 4, 0, 0, 0 };
		int al = DrawTextExW(d, (WCHAR *)W("Una línea\nOtra línea"), -1, &rc, 0x400, &p);   /* DT_CALCRECT */
		DI("drawtextexw: %d %d", al, rc.bottom);
		lstrcpynW(t, W("Un texto muy largo que no cabe"), 64);
		rc.left = 0; rc.top = 0; rc.right = 80; rc.bottom = 20;
		DrawTextExW(d, t, -1, &rc, 0x8000 | 0x10000 | 0x20, 0);   /* DT_END_ELLIPSIS | DT_MODIFYSTRING | DT_SINGLELINE */
		DI(" | elipsis [%s]\n", aa(t));
		ReleaseDC(v, d);
	}
	/* ---- el teclado ---- */
	{
		HANDLE hk = LoadKeyboardLayoutW(W("0000040A"), 1), lst[4];
		int k = GetKeyboardLayoutList(4, lst);
		GetKeyboardLayoutNameW(w);
		DI("teclado: %08x [%s] %d %08x %08x", (u32)hk, aa(w), k, (u32)lst[0], (u32)ActivateKeyboardLayout((HANDLE)1, 0));
		GetKeyNameTextW(0x1C << 16, w, 300);
		DI(" | intro [%s]", aa(w));
		GetKeyNameTextW(0x1E << 16, w, 300);
		DI(" [%s]\n", aa(w));
	}
	/* ---- ganchos: WH_GETMESSAGE y WH_KEYBOARD ---- */
	PostMessageW(v, 0x8123, 0, 0);
	PostMessageW(v, 0x100, 0x7B, 0x00580001);
	bombea(200);
	DI("ganchos: msg %d tecla %d", msg_vistos, tec_vistas);
	r = UnhookWindowsHookEx(g_msg);
	n = UnhookWindowsHookEx(g_msg);
	DI(" | quitar %u %u %u\n", r, n, GetLastError());
	UnhookWindowsHookEx(g_tec);
	UnhookWindowsHookEx(g_cbt);
	/* ---- MDI ---- */
	{
		WNDCLASSW mc;
		HWND marco, hija;
		u32 cc[2] = { 0, 5000 };
		memset(&mc, 0, sizeof mc);
		mc.proc = proc_marco; mc.clase = W("InsMarco"); mc.fondo = (HANDLE)(12 + 1);
		RegisterClassW(&mc);
		mc.proc = proc_hija; mc.clase = W("InsHija");
		RegisterClassW(&mc);
		marco = CreateWindowExW(0, W("InsMarco"), W("Marco MDI"), WS_OVERLAPPEDWINDOW | WS_VISIBLE, 120, 80, 400, 300, 0, 0, 0, 0);
		mdi_cliente = CreateWindowExW(0, W("MDICLIENT"), 0, 0x50000000 | 0x02000000, 0, 0, 0, 0, marco, 0, 0, cc);
		MoveWindow(marco, 120, 80, 420, 320, TRUE);
		{
			RECT rm, rc;
			GetClientRect(marco, &rm);
			GetClientRect(mdi_cliente, &rc);
			DI("mdi: %s %s", mdi_cliente ? "cliente" : "sin", rc.right == rm.right && rc.bottom == rm.bottom ? "llena_el_marco" : "no_llena");
		}
		hija = CreateMDIWindowW(W("InsHija"), W("Hija ñ"), 0, 10, 10, 200, 150, mdi_cliente, 0, 0);
		DI(" | hija %s %d %s", hija ? "si" : "no", hija_creada, (HWND)SendMessageW(mdi_cliente, 0x229, 0, 0) == hija ? "activa" : "no");
		GetWindowTextW(hija, w, 300);
		DI(" [%s]", hx(w, 6));
		SendMessageW(hija, WM_CLOSE, 0, 0);
		DI(" | cerrar %s\n", IsWindow(hija) ? "sigue" : "cerrada");
		DestroyWindow(marco);
	}
	/* ---- RichEdit20W ---- */
	{
		HMODULE m = LoadLibraryW(W("RICHED20.DLL"));
		HWND re = CreateWindowExW(0x200, W("RichEdit20W"), W(""), 0x50200804, 220, 10, 300, 100, v, (HANDLE)9, 0, 0);
		static const char rtf[] = "{\\rtf1\\ansi{\\fonttbl{\\f0 Arial;}}{\\colortbl;\\red0\\green0\\blue0;}\\f0 Licencia {\\b de} prueba\\par Se\\'f1al \\u8364? fin}";
		struct { u32 cookie, error; void *f; } es;
		static u32 pos;
		u32 WINAPI lee_rtf(u32 c, u8 *bf, int nn, int *hecho);
		pos = 0;
		es.cookie = (u32)&pos; es.error = 0; es.f = (void *)lee_rtf;
		r = SendMessageW(re, 0x449, 2, (i32)&es);                   /* EM_STREAMIN, SF_RTF */
		n = GetWindowTextW(re, w, 300);
		DI("richedit: %s %s %u | texto %u [%s] %s", m ? "dll" : "sin_dll", re ? "ventana" : "no", r, n, aa(w), hx(w + 27, 1));
		{
			struct { i32 a, b; WCHAR *t; } tr = { 9, 11, w };
			r = SendMessageW(re, 0x44B, 0, (i32)&tr);               /* EM_GETTEXTRANGE */
			DI(" | rango %u [%s]", r, aa(w));
		}
		r = SendMessageW(re, 0x445, 0, 1);
		n = SendMessageW(re, 0x43B, 0, 0);
		DI(" | eventmask %u %u\n", r, n);
		DestroyWindow(re);
	}
	/* ---- MSIMG32 y GDI32 ---- */
	{
		u32 *ba, *bb;
		HDC da = dib(16, 16, &ba), db = dib(16, 16, &bb);
		RECT rr = { 0, 0, 16, 16 };
		int x;
		FillRect(da, &rr, CreateSolidBrush(0xFF0000));          /* azul (BGR) */
		FillRect(db, &rr, CreateSolidBrush(0x0000FF));          /* rojo */
		r = AlphaBlend(da, 0, 0, 8, 8, db, 0, 0, 8, 8, 128 << 16);   /* la mitad, constante */
		DI("alphablend: %u %06x %06x", r, punto(ba, 16, 2, 2), punto(ba, 16, 12, 12));
		for (x = 0; x < 256; x++)
			bb[x] = 0x80000000u | 0x00400000u;                  /* premultiplicado: rojo 0x40 con alfa 0x80 */
		FillRect(da, &rr, CreateSolidBrush(0xFF0000));
		r = AlphaBlend(da, 0, 0, 16, 16, db, 0, 0, 16, 16, (255 << 16) | (1 << 24));
		DI(" | por_punto %u %06x", r, punto(ba, 16, 5, 5));
		r = AlphaBlend(da, 0, 0, 16, 16, db, 0, 0, 32, 32, 128 << 16);
		DI(" | fuera %u %u\n", r, GetLastError());
		/* TransparentBlt: el color clave no se copia */
		FillRect(da, &rr, CreateSolidBrush(0x00FF00));
		FillRect(db, &rr, CreateSolidBrush(0xFF00FF));
		SetPixel(db, 3, 3, 0x0000FF);
		r = TransparentBlt(da, 0, 0, 16, 16, db, 0, 0, 16, 16, 0xFF00FF);
		DI("transparentblt: %u %06x %06x\n", r, punto(ba, 16, 3, 3), punto(ba, 16, 8, 8));
		/* GradientFill: de negro a blanco, en horizontal; y un triángulo */
		{
			TRIVERTEX tv[3] = { { 0, 0, 0, 0, 0, 0 }, { 16, 16, 0xFF00, 0xFF00, 0xFF00, 0 }, { 0, 16, 0, 0, 0xFF00, 0 } };
			u32 rect[2] = { 0, 1 }, tri[3] = { 0, 1, 2 };
			r = GradientFill(da, tv, 2, rect, 1, 0);
			DI("gradientfill: %u %06x %06x %06x", r, punto(ba, 16, 0, 5), punto(ba, 16, 8, 5), punto(ba, 16, 15, 5));
			FillRect(da, &rr, CreateSolidBrush(0));
			r = GradientFill(da, tv, 2, rect, 1, 1);
			DI(" | v %06x %06x", punto(ba, 16, 5, 0), punto(ba, 16, 5, 15));
			FillRect(da, &rr, CreateSolidBrush(0x808080));
			r = GradientFill(da, tv, 3, tri, 1, 2);
			DI(" | triangulo %u %06x %06x", r, punto(ba, 16, 1, 14), punto(ba, 16, 14, 1));
			r = GradientFill(da, tv, 2, tri, 1, 2);
			DI(" | malo %u %u\n", r, GetLastError());
		}
		/* ExtFloodFill: un cuadro con borde negro, rellenar dentro */
		FillRect(da, &rr, CreateSolidBrush(0xFFFFFF));
		SelectObject(da, CreateSolidBrush(0x0000FF));
		SelectObject(da, GetStockObject(5));            /* NULL_BRUSH, para el rectángulo */
		Rectangle(da, 2, 2, 12, 12);
		SelectObject(da, CreateSolidBrush(0xFF0000));
		r = ExtFloodFill(da, 5, 5, 0x000000, 0);        /* FLOODFILLBORDER */
		DI("extfloodfill: %u %06x %06x %06x", r, punto(ba, 16, 5, 5), punto(ba, 16, 2, 5), punto(ba, 16, 14, 14));
		r = ExtFloodFill(da, 14, 14, 0xFFFFFF, 1);      /* FLOODFILLSURFACE: lo blanco de fuera */
		DI(" | superficie %u %06x %06x", r, punto(ba, 16, 14, 14), punto(ba, 16, 5, 5));
		r = ExtFloodFill(da, 2, 2, 0x000000, 0);
		DI(" | en_el_borde %u\n", r);
		ddas = 0;
		LineDDA(0, 0, 10, 3, dda, 0);
		DI("linedda: %d", ddas);
		ddas = 0;
		LineDDA(5, 5, 5, -3, dda, 0);
		DI(" %d\n", ddas);
		{
			HDC d = GetDC(v);
			POINT o, c = { 0, 0 };
			GetDCOrgEx(d, &o);
			ClientToScreen(v, &c);
			DI("getdcorgex: %s", o.x == c.x && o.y == c.y ? "lo_de_dentro" : "otro");
			GetDCOrgEx(da, &o);
			DI(" | memoria %d %d\n", o.x, o.y);
			{
				SIZE_ s1, s2;
				GetTextExtentPointW(d, W("Hola"), 4, &s1);
				GetTextExtentPointW(d, W("Hola mundo"), 10, &s2);
				DI("textextentpointw: %s %s\n", s1.cx > 0 && s1.cy > 0 ? "mide" : "no", s2.cx > s1.cx ? "mas_largo" : "no");
			}
			/* las letras de un .TTF */
			r = AddFontResourceW(W("C:\\JUEGOS\\PRUEBA.TTF"));
			letra_vista = 0;
			EnumFontsW(d, 0, letra, 0);
			DI("addfontresourcew: %u %d", r, letra_vista);
			letra_vista = 0;
			EnumFontsW(d, W("Letra de Prueba"), letra, 0);
			DI(" %d", letra_vista);
			r = RemoveFontResourceW(W("C:\\JUEGOS\\PRUEBA.TTF"));
			letra_vista = 0;
			EnumFontsW(d, 0, letra, 0);
			DI(" | quitar %u %d %u", r, letra_vista, RemoveFontResourceW(W("C:\\JUEGOS\\PRUEBA.TTF")));
			DI(" | no_es_letra %u\n", AddFontResourceW(W("C:\\JUEGOS\\INSK32.EXE")));
			ReleaseDC(v, d);
		}
	}
	/* ---- COMDLG32 y SHELL32: los cuadros, contestados por un temporizador ---- */
	{
		OPENFILENAMEW of;
		WCHAR arch[260], tit[64];
		memset(&of, 0, sizeof of);
		arch[0] = 0;
		of.tam = 76; of.dueno = v; of.filtro = W("Programas (*.EXE)\0*.EXE\0Todo (*.*)\0*.*\0");
		of.archivo = arch; of.max_archivo = 260; of.titulo_arch = tit; of.max_titulo = 64;
		of.carpeta = W("C:\\JUEGOS"); of.titulo = W("Elija el archivo de prueba"); of.fl = 0x1000;
		SetTimer(0, 0, 300, (void *)tic_archivo);
		r = GetOpenFileNameW(&of);
		DI("getopenfilenamew: %u %d [%s] [%s] %u %u\n", r, t_archivo, aa(arch), aa(tit), of.desp_nombre, of.desp_ext);
	}
	{
		BROWSEINFOW bi;
		WCHAR nom[260];
		void *pl;
		memset(&bi, 0, sizeof bi);
		bi.dueno = v; bi.nombre = nom; bi.titulo = W("Elija la carpeta de instalación:"); bi.f = (void *)bff; bi.lp = 77;
		SetTimer(0, 0, 300, (void *)tic_carpeta);
		pl = SHBrowseForFolderW(&bi);
		w[0] = 0;
		SHGetPathFromIDListW(pl, w);
		DI("shbrowseforfolderw: %s %d %d [%s] [%s]\n", pl ? "pidl" : "nulo", t_carpeta, bff_init, aa(w), aa(nom));
	}
	DI("FIN INSVEN\n");
	fclose(sal);
	DestroyWindow(v);
	return 0;
}
u32 WINAPI lee_rtf(u32 c, u8 *bf, int nn, int *hecho)
{
	static const char rtf[] = "{\\rtf1\\ansi{\\fonttbl{\\f0 Arial;}}{\\colortbl;\\red0\\green0\\blue0;}\\f0 Licencia {\\b de} prueba\\par Se\\'f1al \\u8364? fin}";
	u32 *pos = (u32 *)c, quedan = sizeof rtf - 1 - *pos;
	if (quedan > (u32)nn)
		quedan = nn;
	memcpy(bf, rtf + *pos, quedan);
	*pos += quedan;
	*hecho = quedan;
	return 0;
}
