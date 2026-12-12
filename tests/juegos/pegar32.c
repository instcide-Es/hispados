/* pegar32.c - (SELECCIÓN, ICONOS-EXE) el portapapeles entre Mi equipo y un
 * programa de Windows: una ventana con un EDIT (como el de la carpeta de
 * destino de un instalador de Inno Setup), con el foco. La prueba copia la
 * ruta en Mi equipo (F4 y Ctrl+C), arranca este y le pulsa Ctrl+V: a los
 * 10 segundos deja en C:\PEGAR.TXT lo que tiene el EDIT (en Unicode, por
 * GetWindowTextW) y lo que da el portapapeles por CF_TEXT y por
 * CF_UNICODETEXT; y pone en el portapapeles, por CF_UNICODETEXT, un texto
 * con ñ, á y € (para pegarlo luego en Mi equipo).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "j.h"

typedef u16 WCHAR;
HWND WINAPI CreateWindowExW(u32, const WCHAR *, const WCHAR *, u32, int, int, int, int, HWND, HANDLE, HINSTANCE, void *);
int WINAPI GetWindowTextW(HWND, WCHAR *, int);
u32 WINAPI SetTimer(HWND, u32, u32, void *);
BOOL WINAPI OpenClipboard(HWND);
BOOL WINAPI CloseClipboard(void);
BOOL WINAPI EmptyClipboard(void);
HANDLE WINAPI GetClipboardData(u32);
HANDLE WINAPI SetClipboardData(u32, HANDLE);
BOOL WINAPI IsClipboardFormatAvailable(u32);
HANDLE WINAPI GlobalAlloc(u32, u32);
void *WINAPI GlobalLock(HANDLE);
BOOL WINAPI GlobalUnlock(HANDLE);
#define WS_CHILD 0x40000000u
#define WS_BORDER 0x00800000u
#define ES_AUTOHSCROLL 0x80
#define CF_TEXT 1
#define CF_UNICODETEXT 13

static HWND edit;
static int tics;

static void hex(FILE *f, const WCHAR *w)
{
	int k;

	fprintf(f, "[");
	for (k = 0; w && w[k] && k < 200; k++)
		fprintf(f, "%s%04x", k ? "." : "", w[k]);
	fprintf(f, "]");
}

static void acaba(void)
{
	static WCHAR t[300];
	FILE *f = fopen("C:\\PEGAR.TXT", "w");
	const char *a;
	const WCHAR *u;
	int n;

	n = GetWindowTextW(edit, t, 300);
	fprintf(f, "edit: %d ", n);
	hex(f, t);
	fprintf(f, "\n");
	OpenClipboard(0);
	fprintf(f, "formatos: %d %d\n", IsClipboardFormatAvailable(CF_TEXT), IsClipboardFormatAvailable(CF_UNICODETEXT));
	a = GetClipboardData(CF_TEXT);
	fprintf(f, "cf_text: [%s]\n", a ? a : "(nada)");
	u = GetClipboardData(CF_UNICODETEXT);
	fprintf(f, "cf_unicodetext: ");
	hex(f, u);
	fprintf(f, "\n");
	/* y al revés: un texto con ñ, á y € por CF_UNICODETEXT */
	{
		static const WCHAR otro[] = { 'C', ':', '\\', 'A', 0x00F1, 'O', 0x20AC, 0x00E1, 0 };
		HANDLE h = GlobalAlloc(2, sizeof otro);
		WCHAR *p = GlobalLock(h);

		memcpy(p, otro, sizeof otro);
		GlobalUnlock(h);
		EmptyClipboard();
		SetClipboardData(CF_UNICODETEXT, h);
	}
	CloseClipboard();
	fprintf(f, "FIN PEGAR\n");
	fclose(f);
	PostQuitMessage(0);
}

static i32 WINAPI proc(HWND w, u32 m, u32 wp, i32 lp)
{
	if (m == WM_TIMER && ++tics == 20)
		acaba();
	if (m == WM_DESTROY)
		PostQuitMessage(0);
	return DefWindowProcA(w, m, wp, lp);
}

int main(void)
{
	static const WCHAR cl_edit[] = { 'E', 'D', 'I', 'T', 0 }, vacio[] = { 0 };
	WNDCLASSA wc;
	HWND w;
	MSG m;

	memset(&wc, 0, sizeof wc);
	wc.proc = proc;
	wc.inst = GetModuleHandleA(0);
	wc.clase = "Pegar32";
	RegisterClassA(&wc);
	w = CreateWindowExA(0, "Pegar32", "Pegar la ruta", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 480, 160, 0, 0, wc.inst, 0);
	edit = CreateWindowExW(0, cl_edit, vacio, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 16, 40, 420, 24, w, (HANDLE)100, wc.inst, 0);
	ShowWindow(w, 1);
	UpdateWindow(w);
	SetFocus(edit);
	SetTimer(w, 1, 500, 0);
	while (GetMessageA(&m, 0, 0, 0) > 0) {
		TranslateMessage(&m);
		DispatchMessageA(&m);
	}
	return 0;
}
