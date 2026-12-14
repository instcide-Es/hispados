/* user32mas.c - WIN32.BIN (HL-ANTOLOGÍA): lo de USER32 (y unas pocas de
 * SHELL32) que pedían SDL2.dll, vstdlib.dll y steamclient.dll del Half-Life 1
 * de Carlos (WIN32 COMPRUEBA en el Acer One 10, 06/12/2026): las de Unicode
 * que faltaban (sobre las A, con las letras de la 1252: lo que la pantalla
 * sabe escribir), la pantalla (EnumDisplayDevicesW, EnumDisplaySettingsW,
 * ChangeDisplaySettingsExW: una tarjeta con un monitor, «\\.\DISPLAY1», con
 * los modos de siempre), los avisos de aparatos, el número de cambios del
 * portapapeles y las regiones de las ventanas. Las de entrada en crudo
 * (RawInput) y TrackMouseEvent están en user32.c, junto a los sucesos.
 * Con la documentación pública de Win32 (sala limpia).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#include "k32.h"
#include "../hispac/letra_sistema.h"    /* (0.8.29) la letra del sistema, la 43: hl_letra_sistema() */
#define API(t) t WINAPI

#define ERROR_INVALID_HANDLE 6
#define ERROR_NOT_SUPPORTED 50
#define ERROR_INVALID_PARAMETER 87
#define ERROR_INVALID_DATA 13
#define ERROR_CLASS_DOES_NOT_EXIST 1411
#define PANTALLA "\\\\.\\DISPLAY1"

typedef struct { u32 estilo; WNDPROC proc; i32 extra_c, extra; HINSTANCE inst; HICON ic; HCURSOR cur; HBRUSH fondo; const void *menu, *nombre; } WNDCLASSA_;
typedef struct { u32 tam, estilo; WNDPROC proc; i32 extra_c, extra; HINSTANCE inst; HICON ic; HCURSOR cur; HBRUSH fondo; const void *menu, *nombre; HICON ic_peq; } WNDCLASSEXA_;
BOOL WINAPI SetPropA(HWND h, const char *n, HANDLE v);
HANDLE WINAPI GetPropA(HWND h, const char *n);
HANDLE WINAPI RemovePropA(HWND h, const char *n);
BOOL WINAPI UnregisterClassA(const char *n, HINSTANCE i);
BOOL WINAPI GetClassInfoA(HINSTANCE i, const char *n, WNDCLASSA_ *w);
BOOL WINAPI GetClassInfoExA(HINSTANCE i, const char *n, WNDCLASSEXA_ *w);
i32 WINAPI GetWindowTextLengthA(HWND h);
u32 WINAPI MapVirtualKeyA(u32 c, u32 t);
i32 WINAPI EnumDisplaySettingsA(const char *d, u32 n, u8 *m);
i32 WINAPI ChangeDisplaySettingsA(void *m, u32 f);
BOOL WINAPI GetMonitorInfoA(HANDLE m, u32 *i);
HANDLE WINAPI MonitorFromWindow(HWND h, u32 f);
BOOL WINAPI IsWindow(HWND h);
BOOL WINAPI GetWindowRect(HWND h, RECT *r);
BOOL WINAPI InvalidateRect(HWND h, const RECT *r, BOOL b);
BOOL WINAPI DeleteObject(HANDLE h);
i32 WINAPI GetRgnBox(HANDLE r, RECT *b);
u32 WINAPI GetCurrentDirectoryA(u32 n, char *d);
BOOL WINAPI CreateDirectoryA(const char *n, void *s);
HGLOBAL WINAPI LocalAlloc(u32 fl, u32 n);
extern char carpeta_usuario[128];

/* un nombre de Unicode a la 1252 (o el átomo tal cual) */
static const char *nombre_a(const WCHAR *n, char *b, u32 cabe)
{
	if ((u32)n < 0x10000)
		return (const char *)n;
	de_w(b, n, cabe);
	return b;
}

/* ---------------------------------------------------------------------------
 *  Las propiedades, las clases, el texto, las teclas
 * ------------------------------------------------------------------------- */
API(BOOL) SetPropW(HWND h, const WCHAR *n, HANDLE v) { char b[64]; return SetPropA(h, nombre_a(n, b, sizeof b), v); }
API(HANDLE) GetPropW(HWND h, const WCHAR *n) { char b[64]; return GetPropA(h, nombre_a(n, b, sizeof b)); }
API(HANDLE) RemovePropW(HWND h, const WCHAR *n) { char b[64]; return RemovePropA(h, nombre_a(n, b, sizeof b)); }
API(BOOL) UnregisterClassW(const WCHAR *n, HINSTANCE i)
{
	char b[64];
	if (!UnregisterClassA(nombre_a(n, b, sizeof b), i)) {
		pon_error(ERROR_CLASS_DOES_NOT_EXIST);
		return FALSE;
	}
	return TRUE;
}
/* el nombre del menú de la clase, en Unicode (se queda: la clase lo da así) */
static const void *menu_w(const void *m)
{
	static WCHAR b[4][64];
	static int k;
	if ((u32)m < 0x10000)
		return m;
	k = (k + 1) & 3;
	a_w(b[k], m, 64);
	return b[k];
}
API(BOOL) GetClassInfoW(HINSTANCE i, const WCHAR *n, WNDCLASSA_ *w)
{
	char b[64];
	if (!w) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	if (!GetClassInfoA(i, nombre_a(n, b, sizeof b), w))
		return FALSE;
	w->menu = menu_w(w->menu);
	w->nombre = n;                   /* (el que se ha pedido, como Windows) */
	return TRUE;
}
API(BOOL) GetClassInfoExW(HINSTANCE i, const WCHAR *n, WNDCLASSEXA_ *w)
{
	char b[64];
	if (!w) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	if (!GetClassInfoExA(i, nombre_a(n, b, sizeof b), w))
		return FALSE;
	w->menu = menu_w(w->menu);
	w->nombre = n;
	return TRUE;
}
/* (una letra de la 1252 es una de Unicode: el largo es el mismo) */
API(i32) GetWindowTextLengthW(HWND h)
{
	if (!IsWindow(h)) {
		pon_error(1400);                 /* ERROR_INVALID_WINDOW_HANDLE */
		return 0;
	}
	return GetWindowTextLengthA(h);
}
API(u32) MapVirtualKeyW(u32 c, u32 t)
{
	u32 r = MapVirtualKeyA(c, t);
	return t == 2 ? a_uni((u8)r) : r;    /* MAPVK_VK_TO_CHAR: la letra, en Unicode */
}
API(u32) MapVirtualKeyExW(u32 c, u32 t, HANDLE l) { (void)l; return MapVirtualKeyW(c, t); }

/* ---------------------------------------------------------------------------
 *  Mayúsculas y minúsculas en Unicode: el latín (con el extendido A), el
 *  griego y el cirílico
 * ------------------------------------------------------------------------- */
WCHAR minus_w(WCHAR c)
{
	if ((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7))
		return c + 0x20;
	if (c >= 0x100 && c <= 0x137 && !(c & 1))
		return c + 1;
	if (c >= 0x139 && c <= 0x148 && (c & 1))
		return c + 1;
	if (c >= 0x14A && c <= 0x177 && !(c & 1))
		return c + 1;
	if (c == 0x178)
		return 0xFF;
	if (c == 0x179 || c == 0x17B || c == 0x17D)
		return c + 1;
	if (c >= 0x391 && c <= 0x3AB && c != 0x3A2)
		return c + 0x20;
	if (c >= 0x410 && c <= 0x42F)
		return c + 0x20;
	if (c >= 0x400 && c <= 0x40F)
		return c + 0x50;
	if (c >= 0xFF21 && c <= 0xFF3A)
		return c + 0x20;
	return c;
}
WCHAR mayus_w(WCHAR c)
{
	if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))
		return c - 0x20;
	if (c == 0xFF)
		return 0x178;
	if (c >= 0x101 && c <= 0x137 && (c & 1))
		return c - 1;
	if (c >= 0x13A && c <= 0x148 && !(c & 1))
		return c - 1;
	if (c >= 0x14B && c <= 0x177 && (c & 1))
		return c - 1;
	if (c == 0x17A || c == 0x17C || c == 0x17E)
		return c - 1;
	if (c >= 0x3B1 && c <= 0x3CB && c != 0x3C2)
		return c - 0x20;
	if (c >= 0x430 && c <= 0x44F)
		return c - 0x20;
	if (c >= 0x450 && c <= 0x45F)
		return c - 0x50;
	if (c >= 0xFF41 && c <= 0xFF5A)
		return c - 0x20;
	return c;
}
API(WCHAR *) CharLowerW(WCHAR *s)
{
	WCHAR *p;
	if ((u32)s < 0x10000)
		return (WCHAR *)(u32)minus_w((WCHAR)(u32)s);
	for (p = s; *p; p++)
		*p = minus_w(*p);
	return s;
}
API(WCHAR *) CharUpperW(WCHAR *s)
{
	WCHAR *p;
	if ((u32)s < 0x10000)
		return (WCHAR *)(u32)mayus_w((WCHAR)(u32)s);
	for (p = s; *p; p++)
		*p = mayus_w(*p);
	return s;
}
API(u32) CharLowerBuffW(WCHAR *s, u32 n) { u32 k; for (k = 0; s && k < n; k++) s[k] = minus_w(s[k]); return s ? n : 0; }
API(u32) CharUpperBuffW(WCHAR *s, u32 n) { u32 k; for (k = 0; s && k < n; k++) s[k] = mayus_w(s[k]); return s ? n : 0; }

/* ---------------------------------------------------------------------------
 *  La pantalla: una tarjeta («\\.\DISPLAY1») con un monitor
 * ------------------------------------------------------------------------- */
static int es_la_pantalla(const char *n)
{
	return !n || !n[0] || !stricmp_(n, PANTALLA);
}
/* DISPLAY_DEVICE: cb, el nombre (32), lo que es (128), el estado, su id (128)
 * y su clave (128); en W, el doble de octetos en los textos */
static BOOL pon_aparato(u8 *d, int ancho, const char *nombre, const char *que, u32 estado, const char *id)
{
	u32 cb = *(u32 *)d, l = ancho ? 2 : 1;
	u32 o_nom = 4, o_que = 4 + 32 * l, o_est = o_que + 128 * l, o_id = o_est + 4, o_cla = o_id + 128 * l, fin = o_cla + 128 * l;
	if (cb < o_est + 4) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	memset(d + 4, 0, (cb < fin ? cb : fin) - 4);
	if (ancho) {
		a_w((WCHAR *)(d + o_nom), nombre, 32);
		a_w((WCHAR *)(d + o_que), que, 128);
	} else {
		copia_n((char *)d + o_nom, nombre, 32);
		copia_n((char *)d + o_que, que, 128);
	}
	*(u32 *)(d + o_est) = estado;
	if (cb >= o_id + 128 * l) {
		if (ancho)
			a_w((WCHAR *)(d + o_id), id, 128);
		else
			copia_n((char *)d + o_id, id, 128);
	}
	return TRUE;
}
static BOOL aparatos(const char *de, u32 n, u8 *d, int ancho)
{
	if (!d) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	if (!de) {
		/* las tarjetas: la una, la principal, puesta en el escritorio */
		if (n)
			return FALSE;
		return pon_aparato(d, ancho, PANTALLA, "Pantalla de Hispa-Pentium", 1 | 4, "HISPA\\PANTALLA");
	}
	if (!stricmp_(de, PANTALLA)) {
		/* los monitores de esa tarjeta: el uno, activo y puesto */
		if (n)
			return FALSE;
		return pon_aparato(d, ancho, PANTALLA "\\Monitor0", "Monitor", 1 | 2, "MONITOR\\HISPA");
	}
	return FALSE;
}
API(BOOL) EnumDisplayDevicesW(const WCHAR *de, u32 n, u8 *d, u32 fl)
{
	char b[64];
	(void)fl;
	return aparatos(de ? nombre_a(de, b, sizeof b) : 0, n, d, 1);
}
API(BOOL) EnumDisplayDevicesA(const char *de, u32 n, u8 *d, u32 fl) { (void)fl; return aparatos(de, n, d, 0); }
/* DEVMODEA y DEVMODEW: lo mismo, con los dos textos (el nombre, 32 letras,
 * y el del formulario) del doble. Lo de antes del formulario, 32 octetos más
 * allá; lo de después, 64 */
#define DMA 156
#define DMW 220
static void dm_a_w(const u8 *a, u8 *w)
{
	memset(w, 0, DMW);
	a_w((WCHAR *)w, PANTALLA, 32);
	memcpy(w + 64, a + 32, 70 - 32);
	memcpy(w + 166, a + 102, DMA - 102);
	*(u16 *)(w + 68) = DMW;          /* dmSize */
	*(u16 *)(w + 70) = 0;            /* dmDriverExtra */
}
static void dm_w_a(const u8 *w, u8 *a)
{
	memset(a, 0, DMA);
	de_w((char *)a, (const WCHAR *)w, 32);
	memcpy(a + 32, w + 64, 70 - 32);
	memcpy(a + 102, w + 166, DMA - 102);
	*(u16 *)(a + 36) = DMA;
}
static BOOL modos_w(const WCHAR *de, u32 n, u8 *w)
{
	char b[64];
	u8 a[DMA + 64];
	if (!w) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	if (!es_la_pantalla(de ? nombre_a(de, b, sizeof b) : 0))
		return FALSE;
	memset(a, 0, sizeof a);
	if (!EnumDisplaySettingsA(0, n, a))
		return FALSE;
	/* los campos que valen (con la del modo de ahora, que la A no pone) y
	 * dónde está la pantalla (DM_POSITION: arriba a la izquierda) */
	*(u32 *)(a + 40) |= 0x5C0000 | 0x20;
	*(u32 *)(a + 44) = 0;
	*(u32 *)(a + 48) = 0;
	dm_a_w(a, w);
	return TRUE;
}
API(BOOL) EnumDisplaySettingsW(const WCHAR *de, u32 n, u8 *w) { return modos_w(de, n, w); }
API(BOOL) EnumDisplaySettingsExW(const WCHAR *de, u32 n, u8 *w, u32 fl) { (void)fl; return modos_w(de, n, w); }
#define DISP_CHANGE_BADPARAM (-5)
#define DISP_CHANGE_BADMODE (-2)
API(i32) ChangeDisplaySettingsExW(const WCHAR *de, u8 *w, HWND h, u32 fl, void *x)
{
	char b[64];
	u8 a[DMA + 64];
	if (h || !es_la_pantalla(de ? nombre_a(de, b, sizeof b) : 0))
		return DISP_CHANGE_BADPARAM;
	(void)x;
	if (!w)
		return ChangeDisplaySettingsA(0, fl);
	if (*(u16 *)(w + 68) < 188)
		return DISP_CHANGE_BADMODE;      /* (un dmSize que no llega a los campos de la pantalla) */
	dm_w_a(w, a);
	return ChangeDisplaySettingsA(a, fl);
}
API(i32) ChangeDisplaySettingsW(u8 *w, u32 fl) { return ChangeDisplaySettingsExW(0, w, 0, fl, 0); }
/* MONITORINFOEXW: el tamaño, la pantalla, lo que queda sin la barra, las
 * banderas y (si cabe) el nombre */
API(BOOL) GetMonitorInfoW(HANDLE m, u32 *i)
{
	if (!i || i[0] < 40) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	if (!GetMonitorInfoA(m, i))
		return FALSE;
	if (i[0] >= 40 + 64)
		a_w((WCHAR *)(i + 10), PANTALLA, 32);
	return TRUE;
}
typedef BOOL (WINAPI *MONITORPROC)(HANDLE, HDC, RECT *, LPARAM);
API(BOOL) EnumDisplayMonitors(HDC d, const RECT *r, MONITORPROC f, LPARAM lp)
{
	u32 i[10];
	RECT p;
	(void)d;
	if (!f) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	i[0] = 40;
	GetMonitorInfoA(MonitorFromWindow(0, 1), i);
	p.left = (i32)i[1]; p.top = (i32)i[2]; p.right = (i32)i[3]; p.bottom = (i32)i[4];
	if (r && (r->right <= p.left || r->left >= p.right || r->bottom <= p.top || r->top >= p.bottom))
		return TRUE;
	f(MonitorFromWindow(0, 1), d, &p, lp);
	return TRUE;
}

/* ---------------------------------------------------------------------------
 *  Lo demás de USER32
 * ------------------------------------------------------------------------- */
/* los programas ven la pantalla tal cual (no se agranda nada por los PPP):
 * ya son «conscientes de los PPP» */
API(BOOL) SetProcessDPIAware(void) { return TRUE; }
API(BOOL) IsProcessDPIAware(void) { return TRUE; }
/* los avisos de aparatos (WM_DEVICECHANGE): se apuntan de verdad; aquí no
 * llegan aparatos de los que avisar a un programa de Windows (los mandos y
 * las memorias USB los lleva el sistema), así que no llega ninguno */
#define MAX_AVISOS 16
static struct { u32 usado; HANDLE dest; u32 tipo; } avisos[MAX_AVISOS];
API(HANDLE) RegisterDeviceNotificationW(HANDLE dest, const u32 *filtro, u32 fl)
{
	int k;
	if (!dest || !filtro || filtro[0] < 12 || (filtro[1] != 5 && filtro[1] != 6 && filtro[1] != 2)) {
		pon_error(filtro && filtro[0] >= 12 ? ERROR_INVALID_DATA : ERROR_INVALID_PARAMETER);
		return 0;
	}
	if (!(fl & 1) && !IsWindow((HWND)dest)) {      /* (DEVICE_NOTIFY_WINDOW_HANDLE = 0) */
		pon_error(ERROR_INVALID_HANDLE);
		return 0;
	}
	for (k = 0; k < MAX_AVISOS; k++)
		if (!avisos[k].usado) {
			avisos[k].usado = 1;
			avisos[k].dest = dest;
			avisos[k].tipo = filtro[1];
			return (HANDLE)(0x44560000u + k);
		}
	pon_error(8);
	return 0;
}
API(HANDLE) RegisterDeviceNotificationA(HANDLE dest, const u32 *filtro, u32 fl) { return RegisterDeviceNotificationW(dest, filtro, fl); }
API(BOOL) UnregisterDeviceNotification(HANDLE h)
{
	u32 k = (u32)h - 0x44560000u;
	if (k >= MAX_AVISOS || !avisos[k].usado) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	avisos[k].usado = 0;
	return TRUE;
}
/* GetClipboardSequenceNumber: cambia cada vez que cambia el portapapeles del
 * sistema (lo de este programa y lo de los demás: se mira su contenido) */
u32 pp_cambios_propios;               /* (user32.c, al vaciarlo o poner algo) */
API(u32) GetClipboardSequenceNumber(void)
{
	static u32 visto_largo = 0xFFFFFFFFu, visto_suma, visto_propios, n = 1;
	u32 l = sys_portapapeles(2, 0, 0), s = 0x811C9DC5u, k;
	if (ES_ERROR(l))
		l = 0;
	if (l) {
		char *b = m_pedir(l + 1);
		u32 r = b ? sys_portapapeles(1, b, l) : 0;
		if (!ES_ERROR(r))
			for (k = 0; k < r; k++)
				s = (s ^ (u8)b[k]) * 16777619u;
		m_soltar(b);
	}
	if (l != visto_largo || s != visto_suma || pp_cambios_propios != visto_propios) {
		if (visto_largo != 0xFFFFFFFFu)
			n++;
		visto_largo = l;
		visto_suma = s;
		visto_propios = pp_cambios_propios;
	}
	return n;
}
/* SetWindowRgn: las ventanas son rectángulos (las del núcleo). Quitar la
 * región, o una que es toda la ventana (un rectángulo que la cubre), sí;
 * otra forma, no se puede (ERROR_NOT_SUPPORTED, y la región sigue siendo
 * del programa, como dice MSDN cuando falla) */
API(i32) SetWindowRgn(HWND h, HANDLE r, BOOL pinta)
{
	RECT w, b;
	if (!IsWindow(h)) {
		pon_error(1400);
		return 0;
	}
	if (r) {
		GetWindowRect(h, &w);
		if (GetRgnBox(r, &b) != 2 || b.left > 0 || b.top > 0 || b.right < w.right - w.left || b.bottom < w.bottom - w.top) {
			pon_error(ERROR_NOT_SUPPORTED);
			return 0;
		}
		DeleteObject(r);                 /* (ahora es del sistema: la suelta él) */
	}
	if (pinta)
		InvalidateRect(h, 0, TRUE);
	return 1;
}
/* no hay región puesta: ERROR (0) como Windows sin región */
API(i32) GetWindowRgn(HWND h, HANDLE r) { (void)h; (void)r; return 0; }

/* ===========================================================================
 *  SHELL32
 * ========================================================================= */
/* == SHELL32 == */
u32 WINAPI DragQueryFileA(HANDLE d, u32 i, char *b, u32 n);
API(u32) DragQueryFileW(HANDLE d, u32 i, WCHAR *b, u32 n)
{
	char t[260];
	u32 r = DragQueryFileA(d, i, b ? t : 0, b ? (n < sizeof t ? n : sizeof t) : 0);
	if (b && n && r && i != 0xFFFFFFFFu)
		a_w(b, t, n);
	return r;
}
/* (AUDITORÍA 0.8.25, B4) «Archivos de programa»: \PROGRAMAS (de todos) solo
 * en el modo administrador (o sin cuentas: la llamada 200, 8); si no, la de
 * la carpeta del usuario (\USUARIOS\<él>\PROGRAMAS), que solo ve y escribe
 * él. Antes, \PROGRAMAS siempre: libre para todos, otro usuario podía
 * cambiar el .EXE instalado. Con un núcleo de antes (sin la 200, 8), como
 * antes. La usan SHGetFolderPath y el ProgramFilesDir de HKLM (registro.c) */
void carpeta_programas(char *d, u32 cabe)
{
	u32 r = sc(200, 8, 0, 0), l;
	if (r == 0 && carpeta_usuario[0]) {
		copia_n(d, carpeta_usuario, cabe);
		l = strlen(d);
		if (l + 10 < cabe) {
			if (l && d[l - 1] == '\\')
				d[--l] = 0;
			fmt(d + l, cabe - l, "\\PROGRAMAS");
			return;
		}
	}
	fmt(d, cabe, "%c:\\PROGRAMAS", hl_letra_sistema());	/* (0.8.29) la del sistema; «?» si no se sabe (antes «C») */
}
/* SHGetFolderPath: las carpetas de siempre, en la del usuario (la de su
 * registro y WIN32.LOG) o en la de Win32; con CSIDL_FLAG_CREATE se hacen */
static int carpeta_de(i32 csidl, char *d, u32 cabe)
{
	char u[160];
	const char *sub = 0;
	u32 l;
	copia_n(u, carpeta_usuario[0] ? carpeta_usuario : carpeta_w32, sizeof u);
	l = strlen(u);
	if (l > 3 && u[l - 1] == '\\')
		u[--l] = 0;
	switch (csidl & 0xFF) {
	case 0x00: case 0x10: case 0x19: sub = "ESCRITORIO"; break;   /* DESKTOP, DESKTOPDIRECTORY, (INSTALA) COMMON_DESKTOPDIRECTORY */
	/* (INSTALA) el menú Inicio (los accesos que se guardan aquí, ole32.c los
	 * apunta también en <usuario>\MENU, que lee el menú de Hispa) y lo demás
	 * que piden los instaladores; los «comunes», en la carpeta del usuario */
	case 0x0B: case 0x16: sub = "MENUINIC"; break;            /* STARTMENU, COMMON_STARTMENU */
	case 0x02: case 0x17: sub = "MENUINIC\\PROGRAMA"; break; /* PROGRAMS, COMMON_PROGRAMS */
	case 0x07: case 0x18: sub = "MENUINIC\\PROGRAMA\\INICIO"; break;   /* STARTUP, COMMON_STARTUP */
	case 0x30: case 0x2F: sub = "MENUINIC\\PROGRAMA\\HERRAMIE"; break; /* ADMINTOOLS, COMMON_ADMINTOOLS */
	case 0x28: case 0x2E: sub = ""; break;                    /* PROFILE, COMMON_DOCUMENTS */
	case 0x14: sub = "LETRAS"; break;                         /* FONTS */
	case 0x06: case 0x1F: sub = "FAVORITO"; break;            /* FAVORITES, COMMON_FAVORITES */
	case 0x08: sub = "RECIENTE"; break;                       /* RECENT */
	case 0x09: sub = "ENVIARA"; break;                        /* SENDTO */
	case 0x15: case 0x2D: sub = "PLANTILL"; break;            /* TEMPLATES, COMMON_TEMPLATES */
	case 0x13: sub = "APPDATA\\RED"; break;                   /* NETHOOD */
	case 0x1B: sub = "APPDATA\\IMPRESOR"; break;              /* PRINTHOOD */
	case 0x21: sub = "APPDATA\\COOKIES"; break;               /* COOKIES */
	case 0x22: sub = "APPDATA\\HISTORIA"; break;              /* HISTORY */
	case 0x3B: sub = "APPDATA\\LOCAL\\GRABAR"; break;        /* CDBURN_AREA */
	case 0x2B: case 0x2C:                                     /* PROGRAM_FILES_COMMON(X86) */
		carpeta_programas(d, cabe);                          /* (AUDITORÍA 0.8.25, B4) */
		l = strlen(d);
		fmt(d + l, cabe - l, "\\COMUNES");
		return 1;
	case 0x05: sub = ""; break;                               /* PERSONAL: Mis documentos */
	case 0x1A: sub = "APPDATA"; break;                        /* APPDATA */
	case 0x1C: sub = "APPDATA\\LOCAL"; break;                 /* LOCAL_APPDATA */
	case 0x23: sub = "APPDATA\\COMUN"; break;                 /* COMMON_APPDATA */
	case 0x20: sub = "APPDATA\\CACHE"; break;                 /* INTERNET_CACHE */
	case 0x27: case 0x0D: case 0x0E: sub = ""; break;          /* MYPICTURES, MYMUSIC, MYVIDEO */
	case 0x24: case 0x25: case 0x29:                          /* WINDOWS, SYSTEM, SYSTEMX86 */
		copia_n(d, carpeta_w32, cabe);
		l = strlen(d);
		if (l > 3 && d[l - 1] == '\\')
			d[l - 1] = 0;
		return 1;
	case 0x26: case 0x2A:                                     /* PROGRAM_FILES(X86) */
		carpeta_programas(d, cabe);                          /* (AUDITORÍA 0.8.25, B4) */
		return 1;
	default:
		return 0;
	}
	if (sub[0])
		fmt(d, cabe, "%s\\%s", u, sub);
	else
		copia_n(d, u, cabe);
	return 1;
}
static int existe_carpeta(const char *r)
{
	Entrada e;
	return entrada_de(r, &e, 0) && (e.atributos & 0x10);
}
static i32 folder_path(i32 csidl, char *d)
{
	char r[260];
	if (!carpeta_de(csidl, r, sizeof r))
		return 0x80070057;               /* E_INVALIDARG */
	if (!existe_carpeta(r) && strlen(r) > 3) {
		if (!(csidl & 0x8000)) {         /* CSIDL_FLAG_CREATE */
			copia_n(d, r, 260);
			return 0x80070002;           /* HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) */
		}
		{
			/* las de encima también */
			char p[260];
			u32 k;
			for (k = 3; r[k]; k++)
				if (r[k] == '\\') {
					memcpy(p, r, k);
					p[k] = 0;
					if (!existe_carpeta(p))
						CreateDirectoryA(p, 0);
				}
			CreateDirectoryA(r, 0);
		}
	}
	copia_n(d, r, 260);
	return 0;
}
/* (INSTALA) la A, por el mismo camino (antes daba \WIN32 para todas) */
API(i32) SHGetFolderPathA(HWND h, i32 csidl, HANDLE t, u32 f, char *d)
{
	i32 r;
	(void)h; (void)t; (void)f;
	if (!d)
		return 0x80070057;
	d[0] = 0;
	r = folder_path(csidl, d);
	if (r && r != (i32)0x80070002)
		d[0] = 0;
	return r;
}
API(BOOL) SHGetSpecialFolderPathA(HWND h, char *d, i32 csidl, BOOL crear)
{
	return SHGetFolderPathA(h, csidl | (crear ? 0x8000 : 0), 0, 0, d) == 0;
}
API(BOOL) SHGetSpecialFolderPathW(HWND h, WCHAR *d, i32 csidl, BOOL crear)
{
	char b[260];
	if (!d || SHGetFolderPathA(h, csidl | (crear ? 0x8000 : 0), 0, 0, b))
		return FALSE;
	a_w(d, b, 260);
	return TRUE;
}
API(i32) SHGetFolderPathW(HWND h, i32 csidl, HANDLE t, u32 f, WCHAR *d)
{
	char b[260];
	i32 r;
	(void)h; (void)t; (void)f;
	if (!d)
		return 0x80070057;
	b[0] = 0;
	r = folder_path(csidl, b);
	if (r && r != (i32)0x80070002) {
		d[0] = 0;
		return r;
	}
	a_w(d, b, 260);
	return r;
}
/* CommandLineToArgvW, con las reglas de MSDN: el primero (el programa)
 * entre comillas o hasta el espacio, sin más; los demás: 2n barras y
 * comillas son n barras y abrir o cerrar; 2n+1 barras y comillas, n barras
 * y unas comillas; dentro de unas comillas, «""» son unas comillas. Todo en
 * un bloque de LocalAlloc (LocalFree lo suelta entero) */
static u32 argv_trocea(const WCHAR *s, WCHAR **v, WCHAR *d)
{
	u32 n = 0, o = 0;
	/* el programa */
	if (v) v[n] = d + o;
	if (*s == '"') {
		s++;
		while (*s && *s != '"') { if (d) d[o] = *s; o++; s++; }
		if (*s == '"') s++;
	} else
		while (*s && *s != ' ' && *s != '\t') { if (d) d[o] = *s; o++; s++; }
	if (d) d[o] = 0;
	o++;
	n++;
	for (;;) {
		int dentro = 0;
		while (*s == ' ' || *s == '\t')
			s++;
		if (!*s)
			break;
		if (v) v[n] = d + o;
		while (*s && (dentro || (*s != ' ' && *s != '\t'))) {
			if (*s == '\\') {
				u32 b = 0, k;
				while (*s == '\\') { b++; s++; }
				if (*s == '"') {
					for (k = 0; k < b / 2; k++) { if (d) d[o] = '\\'; o++; }
					if (b & 1) { if (d) d[o] = '"'; o++; s++; }
				} else
					for (k = 0; k < b; k++) { if (d) d[o] = '\\'; o++; }
			} else if (*s == '"') {
				s++;
				if (dentro && *s == '"') { if (d) d[o] = '"'; o++; s++; }
				else dentro = !dentro;
			} else {
				if (d) d[o] = *s;
				o++;
				s++;
			}
		}
		if (d) d[o] = 0;
		o++;
		n++;
	}
	return v ? n : o;
}
WCHAR *WINAPI GetCommandLineW(void);
u32 WINAPI GetModuleFileNameW(HMODULE h, WCHAR *d, u32 n);
API(WCHAR **) CommandLineToArgvW(const WCHAR *l, i32 *argc)
{
	WCHAR exe[260], **v;
	u32 letras, n;
	if (!argc) {
		pon_error(ERROR_INVALID_PARAMETER);
		return 0;
	}
	if (!l || !*l) {
		/* sin nada: el programa, solo */
		GetModuleFileNameW(0, exe + 1, 258);
		exe[0] = '"';
		for (n = 1; exe[n]; n++)
			;
		exe[n] = '"';
		exe[n + 1] = 0;
		l = exe;
	}
	letras = argv_trocea(l, 0, 0);
	{
		/* cuántos: se cuentan con un trozo de prueba */
		WCHAR *t = m_pedir(letras * 2 + 2);
		WCHAR *pv[1];
		u32 cuantos = 0;
		const WCHAR *s;
		if (!t) {
			pon_error(8);
			return 0;
		}
		/* (los argumentos acaban en un 0 cada uno: se cuentan los ceros) */
		argv_trocea(l, 0, t);
		for (s = t, n = 0; n < letras; n++)
			if (!t[n])
				cuantos++;
		(void)pv; (void)s;
		m_soltar(t);
		v = (WCHAR **)LocalAlloc(0x40, (cuantos + 1) * 4 + letras * 2);
		if (!v) {
			pon_error(8);
			return 0;
		}
		n = argv_trocea(l, v, (WCHAR *)(v + cuantos + 1));
		v[n] = 0;
		*argc = (i32)n;
	}
	return v;
}
