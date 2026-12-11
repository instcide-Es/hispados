/* INCC.EXE - prueba de lo que pedía de COMCTL32.DLL el instalador de Carlos
 * (SETUP.EXE, Delphi en Unicode; el Asistente de compatibilidad, 11/12/2026):
 * las barras planas (InitializeFlatSB, FlatSB_*), _TrackMouseEvent, las
 * listas de imágenes (SetIconSize, GetBkColor, SetImageCount, DrawEx con la
 * transparencia, el fondo, la máscara y la mezcla, Write y Read en un
 * IStream, arrastrar con BeginDrag/DragEnter/DragMove/DragShowNolock/
 * DragLeave/EndDrag/GetDragImage, Copy, Merge, GetImageInfo, Duplicate,
 * ReplaceIcon) y los mensajes en Unicode de la barra de estado y de las
 * pestañas. En el escritorio; lo que ve, en INCC.TXT, en su carpeta. Una
 * línea por cosa: la prueba (parte 33) las mira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hla.h"
/* GDI32 y USER32 que no están en las cabeceras de las pruebas */
HANDLE WINAPI CreateDIBSection(HDC, const void *, u32, void **, HANDLE, u32);
HANDLE WINAPI SelectObject(HDC, HANDLE);
u32 WINAPI GetPixel(HDC, int, int);
int WINAPI FillRect(HDC, const RECT *, HANDLE);
HANDLE WINAPI GetStockObject(int);
HANDLE WINAPI LoadIconA(HINSTANCE, const char *);
i32 WINAPI SendMessageW(HWND, u32, u32, i32);
HWND WINAPI GetDesktopWindow(void);
i32 WINAPI SendMessageA(HWND, u32, u32, i32);
int WINAPI GetScrollPos(HWND, int);
/* COMCTL32 */
void WINAPI InitCommonControls(void);
BOOL WINAPI InitializeFlatSB(HWND);
u32 WINAPI UninitializeFlatSB(HWND);
BOOL WINAPI FlatSB_GetScrollInfo(HWND, int, void *);
int WINAPI FlatSB_SetScrollInfo(HWND, int, const void *, BOOL);
int WINAPI FlatSB_GetScrollPos(HWND, int);
int WINAPI FlatSB_SetScrollPos(HWND, int, int, BOOL);
BOOL WINAPI FlatSB_GetScrollRange(HWND, int, int *, int *);
int WINAPI FlatSB_SetScrollRange(HWND, int, int, int, BOOL);
BOOL WINAPI FlatSB_ShowScrollBar(HWND, int, BOOL);
BOOL WINAPI FlatSB_EnableScrollBar(HWND, int, u32);
BOOL WINAPI FlatSB_GetScrollProp(HWND, int, int *);
BOOL WINAPI FlatSB_SetScrollProp(HWND, u32, int, BOOL);
BOOL WINAPI _TrackMouseEvent(void *);
HANDLE WINAPI ImageList_Create(int, int, u32, int, int);
BOOL WINAPI ImageList_Destroy(HANDLE);
int WINAPI ImageList_AddMasked(HANDLE, HANDLE, u32);
int WINAPI ImageList_Add(HANDLE, HANDLE, HANDLE);
int WINAPI ImageList_GetImageCount(HANDLE);
BOOL WINAPI ImageList_SetImageCount(HANDLE, u32);
BOOL WINAPI ImageList_GetIconSize(HANDLE, int *, int *);
BOOL WINAPI ImageList_SetIconSize(HANDLE, int, int);
u32 WINAPI ImageList_SetBkColor(HANDLE, u32);
u32 WINAPI ImageList_GetBkColor(HANDLE);
BOOL WINAPI ImageList_DrawEx(HANDLE, int, HDC, int, int, int, int, u32, u32, u32);
BOOL WINAPI ImageList_Write(HANDLE, void *);
HANDLE WINAPI ImageList_Read(void *);
BOOL WINAPI ImageList_BeginDrag(HANDLE, int, int, int);
void WINAPI ImageList_EndDrag(void);
BOOL WINAPI ImageList_DragEnter(HWND, int, int);
BOOL WINAPI ImageList_DragLeave(HWND);
BOOL WINAPI ImageList_DragMove(int, int);
BOOL WINAPI ImageList_DragShowNolock(BOOL);
HANDLE WINAPI ImageList_GetDragImage(POINT *, POINT *);
BOOL WINAPI ImageList_Copy(HANDLE, int, HANDLE, int, u32);
HANDLE WINAPI ImageList_Merge(HANDLE, int, HANDLE, int, int, int);
HANDLE WINAPI ImageList_Duplicate(HANDLE);
typedef struct { HANDLE img, msk; int r1, r2; RECT rc; } IMAGEINFO;
BOOL WINAPI ImageList_GetImageInfo(HANDLE, int, IMAGEINFO *);
int WINAPI ImageList_ReplaceIcon(HANDLE, int, HANDLE);
HWND WINAPI CreateStatusWindowW(int, const WCHAR *, HWND, u32);
#define CLR_NONE 0xFFFFFFFFu
#define CLR_DEFAULT 0xFF000000u
#define ILC_MASK 1
#define ILC_COLOR24 0x18
#define ILD_NORMAL 0
#define ILD_TRANSPARENT 1
#define ILD_BLEND50 4
#define ILD_MASK 0x10
#define WS_CHILD 0x40000000u
#define WS_VSCROLL 0x00200000u
#define WS_HSCROLL 0x00100000u
#define SB_VERT 1

static FILE *sal;
#define DI(...) do { fprintf(sal, __VA_ARGS__); fflush(sal); } while (0)
static i32 WINAPI proc(HWND h, u32 m, u32 wp, i32 lp) { return DefWindowProcA(h, m, wp, lp); }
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
/* un mapa de 32 bits de an x al (de arriba abajo) */
static HANDLE mapa32(int an, int al, u32 **bits)
{
	u32 bi[10];
	memset(bi, 0, sizeof bi);
	bi[0] = 40; bi[1] = an; bi[2] = (u32)-al; bi[3] = 1 | (32 << 16);
	return CreateDIBSection(0, bi, 0, (void **)bits, 0, 0);
}
/* un IStream en memoria (lo justo: Read, Write y Seek) */
static u8 flujo[16384];
static u32 f_tam, f_pos;
static u32 WINAPI s_qi(void *o, const void *i, void **p) { (void)o; (void)i; *p = 0; return 0x80004002; }
static u32 WINAPI s_ar(void *o) { (void)o; return 1; }
static u32 WINAPI s_le(void *o, void *d, u32 n, u32 *h)
{
	(void)o;
	if (n > f_tam - f_pos) n = f_tam - f_pos;
	memcpy(d, flujo + f_pos, n);
	f_pos += n;
	if (h) *h = n;
	return 0;
}
static u32 WINAPI s_es(void *o, const void *d, u32 n, u32 *h)
{
	(void)o;
	if (n > sizeof flujo - f_pos) { if (h) *h = 0; return 0x80030070; }   /* STG_E_MEDIUMFULL */
	memcpy(flujo + f_pos, d, n);
	f_pos += n;
	if (f_pos > f_tam) f_tam = f_pos;
	if (h) *h = n;
	return 0;
}
static void *s_tabla[14] = { (void *)s_qi, (void *)s_ar, (void *)s_ar, (void *)s_le, (void *)s_es };
static void *corriente = s_tabla;

/* el color (COLORREF) de un punto, en hexadecimal de 6 cifras */
static u32 px(HDC d, int x, int y) { return GetPixel(d, x, y) & 0xFFFFFF; }

int main(void)
{
	WNDCLASSA wc;
	HWND w;
	int r, a, b;
	u32 *bits, *mb;
	HANDLE l, bm, m;
	HDC dm;
	sal = fopen("C:\\JUEGOS\\INCC.TXT", "w");
	InitCommonControls();
	memset(&wc, 0, sizeof wc);
	wc.proc = proc;
	wc.inst = GetModuleHandleA(0);
	wc.fondo = GetStockObject(0);          /* WHITE_BRUSH */
	wc.clase = "INCC";
	RegisterClassA(&wc);
	w = CreateWindowExA(0, "INCC", "Controles comunes", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL, 30, 30, 420, 320, 0, 0, wc.inst, 0);
	DI("ventana: %s\n", w ? "si" : "no");
	bombea(300);

	/* ---- las barras planas ---- */
	{
		u32 si[7] = { 28, 1 | 2 | 4, 0, 0, 0, 0, 0 };
		int v = 0, v2 = 0;
		r = InitializeFlatSB(w);
		FlatSB_SetScrollRange(w, SB_VERT, 0, 100, TRUE);
		a = FlatSB_SetScrollPos(w, SB_VERT, 40, TRUE);
		DI("flatsb: %d %d %d", r, a, FlatSB_GetScrollPos(w, SB_VERT));
		si[1] = 2 | 4; si[4] = 10; si[5] = 55;
		a = FlatSB_SetScrollInfo(w, SB_VERT, si, TRUE);
		memset(si + 2, 0, 20); si[1] = 1 | 2 | 4;
		b = FlatSB_GetScrollInfo(w, SB_VERT, si);
		DI(" | info: %d %d %u %u %u %u | user32: %d", a, b, si[2], si[3], si[4], si[5], GetScrollPos(w, SB_VERT));
		FlatSB_GetScrollRange(w, SB_VERT, &a, &b);
		DI(" | range: %d %d\n", a, b);
		r = FlatSB_SetScrollProp(w, 0x40, 0x123456, FALSE);         /* WSB_PROP_VBKGCOLOR */
		FlatSB_GetScrollProp(w, 0x40, &v);
		FlatSB_GetScrollProp(w, 8, &v2);                              /* WSB_PROP_CXVSCROLL */
		DI("flatsb_prop: %d %06x %s | winstyle: %d", r, v, v2 == GetSystemMetrics(2) ? "como_el_sistema" : "MAL", FlatSB_SetScrollProp(w, 0x400, 0, FALSE));
		FlatSB_GetScrollProp(w, 0x400, &v);
		DI(" %s | sin_iniciar: %d", (v & WS_VSCROLL) ? "con_vscroll" : "MAL", FlatSB_GetScrollProp(GetDesktopWindow(), 0x40, &v));
		DI(" | show: %d %d", FlatSB_ShowScrollBar(w, 0, TRUE), FlatSB_EnableScrollBar(w, SB_VERT, 0));
		a = UninitializeFlatSB(w);
		DI(" | uninitialize: %u %u\n", a, UninitializeFlatSB(w));
	}

	/* ---- _TrackMouseEvent (la de USER32) ---- */
	{
		u32 t[4] = { 16, 2, (u32)w, 400 };                            /* TME_LEAVE */
		POINT cen = { 40, 40 };
		ClientToScreen(w, &cen);
		SetCursorPos(cen.x, cen.y);                                   /* (la flecha, encima: si no, la deja al momento) */
		r = _TrackMouseEvent(t);
		t[1] = 0x40000000; t[2] = 0;                                  /* TME_QUERY */
		a = _TrackMouseEvent(t);
		DI("trackmouseevent: %d %d %s %s", r, a, (t[1] & 2) ? "leave" : "MAL", t[2] == (u32)w ? "la_ventana" : "MAL");
		t[0] = 8;
		SetLastError(0);
		r = _TrackMouseEvent(t);
		DI(" | malo: %d %u\n", r, GetLastError());
	}

	/* ---- las listas de imágenes ---- */
	/* dos de 16 x 16: la 0, roja con la esquina de 4 x 4 magenta (transparente); la 1, azul */
	bm = mapa32(32, 16, &bits);
	for (a = 0; a < 16; a++)
		for (b = 0; b < 32; b++)
			bits[a * 32 + b] = b >= 16 ? 0x0000FF : (a < 4 && b < 4) ? 0xFF00FF : 0xFF0000;
	l = ImageList_Create(16, 16, ILC_COLOR24 | ILC_MASK, 2, 2);
	r = ImageList_AddMasked(l, bm, 0xFF00FF);
	DI("imagelist: %s %d %d", l ? "si" : "no", r, ImageList_GetImageCount(l));
	a = ImageList_GetBkColor(l);
	b = ImageList_SetBkColor(l, 0x00FF00);
	DI(" | bkcolor: %08x %08x %06x", a, b, ImageList_GetBkColor(l));
	r = ImageList_SetImageCount(l, 5);
	a = ImageList_GetImageCount(l);
	ImageList_SetImageCount(l, 2);
	DI(" | setimagecount: %d %d %d\n", r, a, ImageList_GetImageCount(l));
	/* DrawEx en un mapa blanco de 32 x 32 */
	m = mapa32(32, 32, &mb);
	dm = CreateCompatibleDC(0);
	SelectObject(dm, m);
#define BLANCO() do { int k_; for (k_ = 0; k_ < 32 * 32; k_++) mb[k_] = 0xFFFFFF; } while (0)
	BLANCO();
	r = ImageList_DrawEx(l, 0, dm, 0, 0, 0, 0, CLR_NONE, CLR_NONE, ILD_TRANSPARENT);
	DI("drawex_transparente: %d %06x %06x", r, px(dm, 1, 1), px(dm, 8, 8));
	BLANCO();
	ImageList_DrawEx(l, 0, dm, 0, 0, 0, 0, 0x00FFFF, CLR_NONE, ILD_NORMAL);   /* fondo amarillo */
	DI(" | fondo: %06x %06x", px(dm, 1, 1), px(dm, 8, 8));
	BLANCO();
	ImageList_DrawEx(l, 0, dm, 0, 0, 0, 0, CLR_DEFAULT, CLR_NONE, ILD_NORMAL); /* el de la lista: verde */
	DI(" | el_de_la_lista: %06x", px(dm, 1, 1));
	BLANCO();
	ImageList_DrawEx(l, 0, dm, 0, 0, 0, 0, CLR_NONE, CLR_NONE, ILD_MASK);
	DI(" | mascara: %06x %06x", px(dm, 1, 1), px(dm, 8, 8));
	BLANCO();
	ImageList_DrawEx(l, 0, dm, 0, 0, 0, 0, CLR_NONE, 0xFF0000, ILD_BLEND50 | ILD_TRANSPARENT); /* con azul, al 50 % */
	DI(" | blend50: %06x %06x", px(dm, 8, 8), px(dm, 1, 1));
	BLANCO();
	ImageList_DrawEx(l, 1, dm, 16, 16, 8, 8, CLR_NONE, CLR_NONE, ILD_NORMAL);  /* solo 8 x 8 */
	DI(" | trozo: %06x %06x\n", px(dm, 20, 20), px(dm, 26, 26));

	/* GetImageInfo, Copy (cambiarlas), Merge, Duplicate, ReplaceIcon */
	{
		IMAGEINFO ii;
		HANDLE mg, du;
		int cx = 0, cy = 0;
		memset(&ii, 0, sizeof ii);
		r = ImageList_GetImageInfo(l, 1, &ii);
		DI("imageinfo: %d %d %d %d %d %s", r, ii.rc.left, ii.rc.top, ii.rc.right, ii.rc.bottom, ii.img && ii.msk ? "con_mapas" : "MAL");
		r = ImageList_Copy(l, 0, l, 1, 1);                            /* ILCF_SWAP */
		BLANCO();
		ImageList_DrawEx(l, 0, dm, 0, 0, 0, 0, CLR_NONE, CLR_NONE, ILD_TRANSPARENT);
		a = px(dm, 1, 1);
		ImageList_Copy(l, 0, l, 1, 1);
		DI(" | copy_swap: %d %06x", r, a);
		mg = ImageList_Merge(l, 0, l, 1, 4, 4);
		ImageList_GetIconSize(mg, &cx, &cy);
		BLANCO();
		ImageList_DrawEx(mg, 0, dm, 0, 0, 0, 0, CLR_NONE, CLR_NONE, ILD_TRANSPARENT);
		DI(" | merge: %d %d %06x %06x %06x", cx, cy, px(dm, 1, 1), px(dm, 2, 8), px(dm, 18, 18));
		ImageList_Destroy(mg);
		du = ImageList_Duplicate(l);
		DI(" | duplicate: %d %06x", ImageList_GetImageCount(du), ImageList_GetBkColor(du));
		ImageList_Destroy(du);
		du = ImageList_Create(32, 32, ILC_COLOR24 | ILC_MASK, 1, 1);
		r = ImageList_ReplaceIcon(du, -1, LoadIconA(0, (const char *)32512));   /* IDI_APPLICATION */
		DI(" | replaceicon: %d %d\n", r, ImageList_GetImageCount(du));
		ImageList_Destroy(du);
	}

	/* Write y Read en un IStream */
	{
		HANDLE l2;
		int cx = 0, cy = 0;
		f_tam = f_pos = 0;
		r = ImageList_Write(l, &corriente);
		DI("imagelist_write: %d %u %c%c %02x%02x", r, f_tam, flujo[0], flujo[1], flujo[3], flujo[2]);
		f_pos = 0;
		l2 = ImageList_Read(&corriente);
		ImageList_GetIconSize(l2, &cx, &cy);
		DI(" | read: %s %d %dx%d %06x %u", l2 ? "si" : "no", ImageList_GetImageCount(l2), cx, cy, ImageList_GetBkColor(l2), f_pos);
		BLANCO();
		ImageList_DrawEx(l2, 0, dm, 0, 0, 0, 0, CLR_NONE, CLR_NONE, ILD_TRANSPARENT);
		ImageList_DrawEx(l2, 1, dm, 16, 0, 0, 0, CLR_NONE, CLR_NONE, ILD_TRANSPARENT);
		DI(" | puntos: %06x %06x %06x\n", px(dm, 1, 1), px(dm, 8, 8), px(dm, 24, 8));
		ImageList_Destroy(l2);
		flujo[0] = 'X'; f_pos = 0;
		DI("imagelist_read_malo: %s\n", ImageList_Read(&corriente) ? "MAL" : "nulo");
	}

	/* ---- arrastrar sobre la ventana ---- */
	{
		RECT wr, cr;
		POINT o = { 0, 0 }, p, hot;
		HDC d;
		int ox, oy, X, Y;
		HANDLE di;
		GetWindowRect(w, &wr);
		ClientToScreen(w, &o);
		ox = o.x - wr.left; oy = o.y - wr.top;
		d = GetDC(w);
		GetClientRect(w, &cr);
		FillRect(d, &cr, GetStockObject(0));
		X = ox + 50; Y = oy + 50;                 /* desde la esquina de la ventana; punto caliente (2, 3) */
		r = ImageList_BeginDrag(l, 0, 2, 3);
		a = ImageList_DragEnter(w, X, Y);
		DI("drag: %d %d %06x %06x", r, a, px(d, 48 + 8, 47 + 8), px(d, 48 + 1, 47 + 1));
		di = ImageList_GetDragImage(&p, &hot);
		DI(" | getdragimage: %s %d %d %d %d", di ? "si" : "no", p.x - ox, p.y - oy, hot.x, hot.y);
		r = ImageList_DragMove(X + 40, Y);
		DI(" | dragmove: %d %06x %06x", r, px(d, 56, 55), px(d, 96, 55));
		ImageList_DragShowNolock(FALSE);
		a = px(d, 96, 55);
		ImageList_DragShowNolock(TRUE);
		DI(" | shownolock: %06x %06x", a, px(d, 96, 55));
		r = ImageList_DragLeave(w);
		DI(" | dragleave: %d %06x", r, px(d, 96, 55));
		ImageList_EndDrag();
		DI(" | enddrag: %s\n", ImageList_GetDragImage(&p, &hot) ? "MAL" : "nulo");
		ReleaseDC(w, d);
	}

	/* SetIconSize: cambia el tamaño y quita las imágenes */
	r = ImageList_SetIconSize(l, 24, 24);
	{
		int cx = 0, cy = 0;
		ImageList_GetIconSize(l, &cx, &cy);
		DI("seticonsize: %d %d %dx%d\n", r, ImageList_GetImageCount(l), cx, cy);
	}
	ImageList_Destroy(l);

	/* ---- los mensajes en Unicode de la barra de estado y de las pestañas ---- */
	{
		HWND sb = CreateStatusWindowW(WS_CHILD | WS_VISIBLE, W("Listo"), w, 1), tc;
		WCHAR wb[64];
		char ab[64];
		u32 it[7];
		memset(wb, 0, sizeof wb);
		SendMessageW(sb, 0x400 + 13, 0, (i32)wb);                       /* SB_GETTEXTW */
		DI("statusw: %s [%s]", sb ? "si" : "no", aa(wb));
		r = SendMessageW(sb, 0x400 + 11, 0, (i32)W("Señal 5 €"));       /* SB_SETTEXTW */
		a = SendMessageW(sb, 0x400 + 12, 0, 0);                         /* SB_GETTEXTLENGTHW */
		memset(wb, 0, sizeof wb);
		SendMessageW(sb, 0x400 + 13, 0, (i32)wb);
		memset(ab, 0, sizeof ab);
		SendMessageA(sb, 0x400 + 2, 0, (i32)ab);                        /* SB_GETTEXTA */
		DI(" | settextw: %d %d %04x %04x %02x\n", r, a, wb[3], wb[8], (u8)ab[8]);
		tc = CreateWindowExA(0, "SysTabControl32", "", WS_CHILD | WS_VISIBLE, 10, 10, 300, 100, w, (HANDLE)2, wc.inst, 0);
		memset(it, 0, sizeof it);
		it[0] = 1; it[3] = (u32)W("Pestaña");                            /* TCIF_TEXT */
		r = SendMessageW(tc, 0x1300 + 62, 0, (i32)it);                  /* TCM_INSERTITEMW */
		memset(wb, 0, sizeof wb);
		it[3] = (u32)wb; it[4] = 64;
		a = SendMessageW(tc, 0x1300 + 60, 0, (i32)it);                  /* TCM_GETITEMW */
		DI("tabw: %d %d [%s] %04x", r, a, aa(wb), wb[5]);
		it[3] = (u32)W("Otra");
		r = SendMessageW(tc, 0x1300 + 61, 0, (i32)it);                  /* TCM_SETITEMW */
		memset(ab, 0, sizeof ab);
		it[3] = (u32)ab; it[4] = 64;
		SendMessageA(tc, 0x1300 + 5, 0, (i32)it);                       /* TCM_GETITEMA */
		DI(" | setitemw: %d [%s]", r, ab);
		memset(wb, 0, sizeof wb);
		it[3] = (u32)wb; it[4] = 3;
		SendMessageW(tc, 0x1300 + 60, 0, (i32)it);
		DI(" | corto: [%s]\n", aa(wb));
	}
	bombea(300);
	DI("FIN INCC\n");
	fclose(sal);
	DestroyWindow(w);
	return 0;
}
