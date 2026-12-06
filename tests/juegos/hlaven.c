/* HLAVEN.EXE - (HL-ANTOLOGÍA) prueba de lo de las ventanas que pedían SDL2.dll,
 * vgui2.dll y steamclient.dll del Half-Life 1 «Anthology» de Carlos: una
 * clase y una ventana en Unicode (GetClassInfoW, SetPropW/GetPropW,
 * GetWindowTextLengthW, UnregisterClassW), SetWindowRgn, la entrada en crudo
 * (RegisterRawInputDevices, WM_INPUT y GetRawInputData con el ratón de QEMU
 * moviéndose), TrackMouseEvent (WM_MOUSEHOVER y WM_MOUSELEAVE), OLE32
 * (RegisterDragDrop y RevokeDragDrop con OleInitialize),
 * RegisterDeviceNotificationW y DwmGetWindowAttribute. En el escritorio; lo
 * que ve, en HLAVEN.TXT, en su carpeta.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hla.h"
#define WM_INPUT 0x00FF
#define WM_MOUSEHOVER 0x2A1
#define WM_MOUSELEAVE 0x2A3
static FILE *sal;
#define DI(...) do { fprintf(sal, __VA_ARGS__); fflush(sal); } while (0)
static int entradas, hover, leave, tipo_mal;
static i32 suma_x, suma_y;
static HANDLE ultimo_crudo;
static i32 WINAPI proc(HWND h, u32 m, u32 wp, i32 lp)
{
	if (m == WM_INPUT) {
		u32 d[10], n = sizeof d;
		if (GetRawInputData((HANDLE)lp, 0x10000003, d, &n, 16) == 40 && d[0] == 0) {
			suma_x += (i32)d[7];
			suma_y += (i32)d[8];
		} else
			tipo_mal++;
		ultimo_crudo = (HANDLE)lp;
		entradas++;
	}
	if (m == WM_MOUSEHOVER)
		hover++;
	if (m == WM_MOUSELEAVE)
		leave++;
	return DefWindowProcW(h, m, wp, lp);
}
/* un IDropTarget de mentira (solo cuenta sus AddRef y Release) */
static int refs;
static u32 WINAPI qi(void *o, const void *i, void **p) { (void)o; (void)i; *p = 0; return 0x80004002; }
static u32 WINAPI ar(void *o) { (void)o; return ++refs; }
static u32 WINAPI rl(void *o) { (void)o; return --refs; }
static void *tabla[7] = { (void *)qi, (void *)ar, (void *)rl, 0, 0, 0, 0 };
static void *destino = tabla;

static void bombea(int ms)
{
	MSG msg;
	u32 t = GetTickCount();
	while (GetTickCount() - t < (u32)ms) {
		while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE))
			DispatchMessageA(&msg);
		Sleep(20);
	}
}

int main(void)
{
	WNDCLASSW wc, ci;
	HWND w;
	RAWINPUTDEVICE rd;
	int r;
	u32 t;
	sal = fopen("C:\\JUEGOS\\HLAVEN.TXT", "w");
	memset(&wc, 0, sizeof wc);
	wc.proc = proc;
	wc.inst = GetModuleHandleA(0);
	wc.clase = W("HLAVen");
	RegisterClassW(&wc);
	w = CreateWindowExW(0, W("HLAVen"), W("Antología"), WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 400, 300, 0, 0, wc.inst, 0);
	DI("ventana: %s\n", w ? "si" : "no");
	bombea(300);
	r = SetPropW(w, W("SDL_WindowData"), (HANDLE)7);
	DI("propw: %d %u %u\n", r, (u32)GetPropW(w, W("SDL_WindowData")), (u32)GetPropA(w, "SDL_WindowData"));
	memset(&ci, 0, sizeof ci);
	r = GetClassInfoW(wc.inst, W("HLAVen"), &ci);
	DI("classinfow: %d %s [%s]\n", r, ci.proc == proc ? "su_proc" : "MAL", aa(ci.clase));
	DI("textlengthw: %d\n", GetWindowTextLengthW(w));
	{
		HANDLE e = CreateEllipticRgn(0, 0, 100, 100), cr = CreateRectRgn(0, 0, 400, 300);
		int a = SetWindowRgn(w, 0, TRUE), b, c;
		b = SetWindowRgn(w, e, TRUE);
		DI("windowrgn: %d %d %u", a, b, GetLastError());
		c = SetWindowRgn(w, cr, TRUE);
		DI(" %d\n", c);
		DeleteObject(e);
	}
	/* ---- la entrada en crudo ---- */
	rd.pagina = 1;
	rd.uso = 2;
	rd.fl = 0;
	rd.dest = w;
	r = RegisterRawInputDevices(&rd, 1, sizeof rd);
	{ int r2 = RegisterRawInputDevices(&rd, 1, 7); DI("rawinput_registro: %d %d %u\n", r, r2, GetLastError()); }
	t = GetTickCount();
	while (GetTickCount() - t < 14000 && suma_x < 400)
		bombea(100);
	/* (0.8.19) hasta que el ratón de QEMU se calle: la prueba le manda 9
	 * pasos y aquí basta con 4; con el equipo cargado, los que faltan
	 * llegaban en medio de TrackMouseEvent (la flecha se movía o salía y no
	 * había WM_MOUSEHOVER). Un segundo sin nada, como mucho 15 */
	{
		int antes;
		t = GetTickCount();
		do {
			antes = entradas;
			bombea(1000);
		} while (entradas != antes && GetTickCount() - t < 15000);
	}
	DI("rawinput: %s %s %d\n", entradas ? "llegan" : "MAL", suma_x >= 400 ? "a_la_derecha" : "MAL", tipo_mal);
	{
		u32 n = 0, d[10];
		r = (int)GetRawInputData(ultimo_crudo, 0x10000005, 0, &n, 16);
		DI("rawinput_datos: %d %u", r, n);
		n = sizeof d;
		r = (int)GetRawInputData(ultimo_crudo, 0x10000003, d, &n, 12);
		DI(" | %d %u", r, GetLastError());
		r = (int)GetRawInputData((HANDLE)0x12345, 0x10000003, d, &n, 16);
		DI(" | %d %u", r, GetLastError());
		n = 8;
		r = (int)GetRawInputData(ultimo_crudo, 0x10000003, d, &n, 16);
		DI(" | %d %u\n", r, GetLastError());
	}
	rd.fl = 1;                                   /* RIDEV_REMOVE */
	rd.dest = 0;
	RegisterRawInputDevices(&rd, 1, sizeof rd);
	/* ---- TrackMouseEvent: el ratón quieto en medio, y luego fuera ---- */
	{
		TRACKMOUSEEVENT tm;
		RECT wr;
		GetWindowRect(w, &wr);
		SetCursorPos((wr.left + wr.right) / 2, (wr.top + wr.bottom) / 2);
		bombea(200);
		tm.tam = sizeof tm;
		tm.fl = 1 | 2;                           /* TME_HOVER | TME_LEAVE */
		tm.w = w;
		tm.espera = 150;
		r = TrackMouseEvent(&tm);
		bombea(800);
		DI("trackmouseevent: %d %s", r, hover == 1 ? "hover" : "MAL");
		SetCursorPos(wr.right + 100, wr.bottom + 100);
		bombea(500);
		DI(" %s", leave == 1 ? "leave" : "MAL");
		tm.fl = 0x40000000;                      /* TME_QUERY */
		r = TrackMouseEvent(&tm);
		DI(" | query: %d %u\n", r, tm.fl);
	}
	/* ---- OLE32: arrastrar y soltar ---- */
	{
		u32 a, b, c, d;
		OleInitialize(0);
		a = RegisterDragDrop(w, &destino);
		b = RegisterDragDrop(w, &destino);
		c = RevokeDragDrop(w);
		d = RevokeDragDrop(w);
		DI("dragdrop: %x %x %x %x refs %d\n", a, b, c, d, refs);
		OleUninitialize();
	}
	/* ---- los avisos de aparatos y DWM ---- */
	{
		u32 filtro[8] = { 32, 5, 0 };
		HANDLE h = RegisterDeviceNotificationW(w, filtro, 0);
		RECT a, b;
		DI("devicenotification: %s %d\n", h ? "si" : "MAL", UnregisterDeviceNotification(h));
		r = DwmGetWindowAttribute(w, 9, &a, sizeof a);
		GetWindowRect(w, &b);
		DI("dwm: %x %s\n", r, !memcmp(&a, &b, sizeof a) ? "su_rectangulo" : "MAL");
	}
	DestroyWindow(w);
	bombea(200);
	r = UnregisterClassW(W("HLAVen"), wc.inst);
	DI("unregisterclassw: %d", r);
	r = UnregisterClassW(W("HLAVen"), wc.inst);
	DI(" %d %u\n", r, GetLastError());
	DI("FIN HLAVEN\n");
	fclose(sal);
	return 0;
}
