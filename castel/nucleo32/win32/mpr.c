/* mpr.c - WIN32.BIN (INSTALA): MPR.DLL, las unidades y los recursos de la
 * red de Windows (WNet...).
 *
 * Hispa-Pentium no tiene la red de Windows (ni SMB ni proveedores de red):
 * aquí no hay unidades de red ni recursos compartidos. Cada función
 * contesta lo que contesta Windows sin red de Windows:
 *   - lo que pregunta por la red (WNetOpenEnum, WNetAddConnection...,
 *     WNetGetUser, los cuadros): ERROR_NO_NETWORK (1222);
 *   - lo que pregunta por una unidad (WNetGetConnection,
 *     WNetGetUniversalName): si es una unidad que hay, es local:
 *     ERROR_NOT_CONNECTED (2250); si no la hay, ERROR_BAD_DEVICE (1200);
 *   - WNetCancelConnection: ERROR_NOT_CONNECTED;
 *   - WNetGetLastError: el último error ampliado (ninguno: «Sin red de
 *     Windows»).
 * El instalador de Carlos (Inno Setup) las usa en el árbol de carpetas de
 * «Examinar» (WNetOpenEnumW, WNetEnumResourceW, WNetCloseEnum,
 * WNetGetConnectionW y WNetGetUniversalNameW) y sigue sin ellas.
 * Sala limpia: de la documentación pública de Win32.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#include "k32.h"

#define API(t) t WINAPI
u32 WINAPI GetLogicalDrives(void);
#define ERROR_NO_NETWORK 1222
#define ERROR_NOT_CONNECTED 2250
#define ERROR_BAD_DEVICE 1200
#define ERROR_INVALID_HANDLE 6
#define ERROR_INVALID_PARAMETER 87
#define ERROR_NO_MORE_ITEMS 259

/* == MPR == */
static u32 sin_red(void) { pon_error(ERROR_NO_NETWORK); return ERROR_NO_NETWORK; }
/* una unidad «X:» (con o sin barra): local si la hay */
static u32 de_unidad_ruta(const char *l, int ruta)
{
	u32 r;
	if (!l || !l[0] || l[1] != ':' || (!ruta && l[2] && !(l[2] == '\\' && !l[3])) || (ruta && l[2] && l[2] != '\\')) {
		/* (una ruta UNC o un nombre que no es una unidad) */
		if (l && l[0] == '\\' && l[1] == '\\')
			return sin_red();
		pon_error(ERROR_BAD_DEVICE);
		return ERROR_BAD_DEVICE;
	}
	r = (u32)mayus(l[0]) - 'A';
	if (r >= 26 || !(GetLogicalDrives() & (1u << r))) {
		pon_error(ERROR_BAD_DEVICE);
		return ERROR_BAD_DEVICE;
	}
	pon_error(ERROR_NOT_CONNECTED);
	return ERROR_NOT_CONNECTED;
}
static u32 de_unidad(const char *l) { return de_unidad_ruta(l, 0); }
static u32 de_unidad_w(const WCHAR *l)
{
	char b[8];
	if (!l)
		return de_unidad(0);
	de_w(b, l, sizeof b);
	return de_unidad(b);
}
static u32 de_ruta_w(const WCHAR *l)
{
	char b[300];
	if (!l)
		return de_unidad(0);
	de_w(b, l, sizeof b);
	return de_unidad_ruta(b, 1);
}
API(u32) WNetGetConnectionA(const char *l, char *r, u32 *n) { (void)r; if (!n) { pon_error(87); return 87; } return de_unidad(l); }
API(u32) WNetGetConnectionW(const WCHAR *l, WCHAR *r, u32 *n) { (void)r; if (!n) { pon_error(87); return 87; } return de_unidad_w(l); }
API(u32) WNetGetUniversalNameA(const char *l, u32 nivel, void *b, u32 *n) { (void)b; if (!n || (nivel != 1 && nivel != 2)) { pon_error(87); return 87; } return de_unidad_ruta(l, 1); }
API(u32) WNetGetUniversalNameW(const WCHAR *l, u32 nivel, void *b, u32 *n) { (void)b; if (!n || (nivel != 1 && nivel != 2)) { pon_error(87); return 87; } return de_ruta_w(l); }
API(u32) WNetOpenEnumA(u32 a, u32 t, u32 u, void *r, HANDLE *h) { (void)a; (void)t; (void)u; (void)r; if (h) *h = 0; return sin_red(); }
API(u32) WNetOpenEnumW(u32 a, u32 t, u32 u, void *r, HANDLE *h) { (void)a; (void)t; (void)u; (void)r; if (h) *h = 0; return sin_red(); }
API(u32) WNetEnumResourceA(HANDLE h, u32 *c, void *b, u32 *n) { (void)h; (void)b; (void)n; if (c) *c = 0; pon_error(ERROR_INVALID_HANDLE); return ERROR_INVALID_HANDLE; }
API(u32) WNetEnumResourceW(HANDLE h, u32 *c, void *b, u32 *n) { (void)h; (void)b; (void)n; if (c) *c = 0; pon_error(ERROR_INVALID_HANDLE); return ERROR_INVALID_HANDLE; }
API(u32) WNetCloseEnum(HANDLE h) { (void)h; pon_error(ERROR_INVALID_HANDLE); return ERROR_INVALID_HANDLE; }
API(u32) WNetAddConnectionA(const char *r, const char *c, const char *l) { (void)r; (void)c; (void)l; return sin_red(); }
API(u32) WNetAddConnectionW(const WCHAR *r, const WCHAR *c, const WCHAR *l) { (void)r; (void)c; (void)l; return sin_red(); }
API(u32) WNetAddConnection2A(void *r, const char *c, const char *u, u32 f) { (void)r; (void)c; (void)u; (void)f; return sin_red(); }
API(u32) WNetAddConnection2W(void *r, const WCHAR *c, const WCHAR *u, u32 f) { (void)r; (void)c; (void)u; (void)f; return sin_red(); }
API(u32) WNetAddConnection3A(HWND h, void *r, const char *c, const char *u, u32 f) { (void)h; (void)r; (void)c; (void)u; (void)f; return sin_red(); }
API(u32) WNetAddConnection3W(HWND h, void *r, const WCHAR *c, const WCHAR *u, u32 f) { (void)h; (void)r; (void)c; (void)u; (void)f; return sin_red(); }
API(u32) WNetUseConnectionA(HWND h, void *r, const char *c, const char *u, u32 f, char *a, u32 *n, u32 *res) { (void)h; (void)r; (void)c; (void)u; (void)f; (void)a; (void)n; if (res) *res = 0; return sin_red(); }
API(u32) WNetUseConnectionW(HWND h, void *r, const WCHAR *c, const WCHAR *u, u32 f, WCHAR *a, u32 *n, u32 *res) { (void)h; (void)r; (void)c; (void)u; (void)f; (void)a; (void)n; if (res) *res = 0; return sin_red(); }
API(u32) WNetCancelConnectionA(const char *n, BOOL f) { (void)n; (void)f; pon_error(ERROR_NOT_CONNECTED); return ERROR_NOT_CONNECTED; }
API(u32) WNetCancelConnectionW(const WCHAR *n, BOOL f) { (void)n; (void)f; pon_error(ERROR_NOT_CONNECTED); return ERROR_NOT_CONNECTED; }
API(u32) WNetCancelConnection2A(const char *n, u32 fl, BOOL f) { (void)n; (void)fl; (void)f; pon_error(ERROR_NOT_CONNECTED); return ERROR_NOT_CONNECTED; }
API(u32) WNetCancelConnection2W(const WCHAR *n, u32 fl, BOOL f) { (void)n; (void)fl; (void)f; pon_error(ERROR_NOT_CONNECTED); return ERROR_NOT_CONNECTED; }
API(u32) WNetGetUserA(const char *n, char *u, u32 *l) { (void)n; (void)u; (void)l; return sin_red(); }
API(u32) WNetGetUserW(const WCHAR *n, WCHAR *u, u32 *l) { (void)n; (void)u; (void)l; return sin_red(); }
API(u32) WNetConnectionDialog(HWND h, u32 t) { (void)h; (void)t; return sin_red(); }
API(u32) WNetDisconnectDialog(HWND h, u32 t) { (void)h; (void)t; return sin_red(); }
API(u32) WNetConnectionDialog1A(void *d) { (void)d; return sin_red(); }
API(u32) WNetConnectionDialog1W(void *d) { (void)d; return sin_red(); }
API(u32) WNetGetResourceInformationA(void *r, void *b, u32 *n, char **s) { (void)r; (void)b; (void)n; (void)s; return sin_red(); }
API(u32) WNetGetResourceInformationW(void *r, void *b, u32 *n, WCHAR **s) { (void)r; (void)b; (void)n; (void)s; return sin_red(); }
API(u32) WNetGetResourceParentA(void *r, void *b, u32 *n) { (void)r; (void)b; (void)n; return sin_red(); }
API(u32) WNetGetResourceParentW(void *r, void *b, u32 *n) { (void)r; (void)b; (void)n; return sin_red(); }
API(u32) WNetGetProviderNameA(u32 t, char *b, u32 *n) { (void)t; (void)b; (void)n; return sin_red(); }
API(u32) WNetGetProviderNameW(u32 t, WCHAR *b, u32 *n) { (void)t; (void)b; (void)n; return sin_red(); }
API(u32) WNetGetNetworkInformationA(const char *p, void *i) { (void)p; (void)i; return sin_red(); }
API(u32) WNetGetNetworkInformationW(const WCHAR *p, void *i) { (void)p; (void)i; return sin_red(); }
API(u32) MultinetGetConnectionPerformanceA(void *r, void *i) { (void)r; (void)i; return sin_red(); }
API(u32) MultinetGetConnectionPerformanceW(void *r, void *i) { (void)r; (void)i; return sin_red(); }
/* WNetGetLastError: el último error ampliado de un proveedor (no hay ninguno) */
API(u32) WNetGetLastErrorA(u32 *e, char *b, u32 n, char *p, u32 np)
{
	if (e)
		*e = 0;
	if (b && n)
		copia_n(b, "Sin red de Windows", n);
	if (p && np)
		copia_n(p, "", np);
	return 0;
}
API(u32) WNetGetLastErrorW(u32 *e, WCHAR *b, u32 n, WCHAR *p, u32 np)
{
	if (e)
		*e = 0;
	if (b && n)
		a_w(b, "Sin red de Windows", n);
	if (p && np)
		p[0] = 0;
	return 0;
}
