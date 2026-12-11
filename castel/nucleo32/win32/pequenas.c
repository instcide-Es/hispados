/* pequenas.c - WIN32.BIN (HL-ANTOLOGÍA): las DLL pequeñas que pedían SDL2.dll
 * y steamclient.dll del Half-Life 1 de Carlos y que no había: IMM32 (los
 * métodos de entrada de Asia: aquí no hay ninguno), OLEAUT32 (los BSTR y los
 * VARIANT, de verdad), XINPUT9_1_0 (y XINPUT1_3 y 1_4: los mandos de XInput;
 * aún ninguno conectado por ahí) y DWMAPI (la composición del escritorio de
 * Vista: aquí no la hay). Cada una dice lo que hay de verdad, con los
 * errores que documenta Microsoft.
 * Con la documentación pública de Win32 (sala limpia).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#include "k32.h"
#define API(t) t WINAPI

BOOL WINAPI IsWindow(HWND h);
BOOL WINAPI GetWindowRect(HWND h, RECT *r);

/* ===========================================================================
 *  IMM32: sin métodos de entrada. Cada hilo tiene sus contextos (los que se
 *  hacen con ImmCreateContext); una ventana no tiene ninguno puesto (el IME
 *  está quitado), así que ImmGetContext da nulo y lo demás, con un contexto
 *  nulo, «no hay»
 * ========================================================================= */
/* == IMM32 == */
#define IMM_ERROR_NODATA (-1)
#define IMM_ERROR_GENERAL (-2)
#define MAX_CTX 16
static struct { u32 usado, abierto, conv, frase; } ctxs[MAX_CTX];
static int ctx_n(HANDLE h)
{
	u32 k = (u32)h - 0x494D0000u;
	return k < MAX_CTX && ctxs[k].usado ? (int)k : -1;
}
API(HANDLE) ImmCreateContext(void)
{
	int k;
	for (k = 0; k < MAX_CTX; k++)
		if (!ctxs[k].usado) {
			memset(&ctxs[k], 0, sizeof ctxs[k]);
			ctxs[k].usado = 1;
			return (HANDLE)(0x494D0000u + k);
		}
	return 0;
}
API(BOOL) ImmDestroyContext(HANDLE h)
{
	int k = ctx_n(h);
	if (k < 0)
		return FALSE;
	ctxs[k].usado = 0;
	return TRUE;
}
API(HANDLE) ImmGetContext(HWND w) { (void)w; return 0; }
API(BOOL) ImmReleaseContext(HWND w, HANDLE h) { (void)w; return !h || ctx_n(h) >= 0; }
API(HANDLE) ImmAssociateContext(HWND w, HANDLE h) { (void)w; (void)h; return 0; }
API(BOOL) ImmAssociateContextEx(HWND w, HANDLE h, u32 fl) { (void)h; (void)fl; return IsWindow(w); }
API(BOOL) ImmDisableIME(u32 hilo) { (void)hilo; return TRUE; }
API(BOOL) ImmIsIME(HANDLE kl) { (void)kl; return FALSE; }
API(HWND) ImmGetDefaultIMEWnd(HWND w) { (void)w; return 0; }
API(u32) ImmGetIMEFileNameA(HANDLE kl, char *d, u32 n) { (void)kl; if (d && n) d[0] = 0; return 0; }
API(u32) ImmGetIMEFileNameW(HANDLE kl, WCHAR *d, u32 n) { (void)kl; if (d && n) d[0] = 0; return 0; }
API(u32) ImmGetDescriptionW(HANDLE kl, WCHAR *d, u32 n) { (void)kl; if (d && n) d[0] = 0; return 0; }
API(u32) ImmGetProperty(HANDLE kl, u32 i) { (void)kl; (void)i; return 0; }
/* sin composición: con un contexto de verdad, «no hay nada» (0); con uno
 * que no vale, IMM_ERROR_GENERAL */
API(i32) ImmGetCompositionStringW(HANDLE h, u32 i, void *d, u32 n) { (void)i; (void)d; (void)n; return ctx_n(h) >= 0 ? 0 : IMM_ERROR_GENERAL; }
API(i32) ImmGetCompositionStringA(HANDLE h, u32 i, void *d, u32 n) { return ImmGetCompositionStringW(h, i, d, n); }
API(BOOL) ImmSetCompositionStringW(HANDLE h, u32 i, const void *a, u32 na, const void *b, u32 nb) { (void)h; (void)i; (void)a; (void)na; (void)b; (void)nb; return FALSE; }
API(u32) ImmGetCandidateListW(HANDLE h, u32 i, void *d, u32 n) { (void)h; (void)i; (void)d; (void)n; return 0; }
API(u32) ImmGetCandidateListCountW(HANDLE h, u32 *n) { (void)h; if (n) *n = 0; return 0; }
API(BOOL) ImmNotifyIME(HANDLE h, u32 a, u32 i, u32 v) { (void)h; (void)a; (void)i; (void)v; return FALSE; }
API(BOOL) ImmSetCompositionWindow(HANDLE h, const void *c) { (void)c; return ctx_n(h) >= 0; }
API(BOOL) ImmGetCompositionWindow(HANDLE h, void *c) { (void)c; (void)h; return FALSE; }
API(BOOL) ImmSetCandidateWindow(HANDLE h, const void *c) { (void)c; return ctx_n(h) >= 0; }
API(BOOL) ImmGetConversionStatus(HANDLE h, u32 *c, u32 *f)
{
	int k = ctx_n(h);
	if (k < 0)
		return FALSE;
	if (c) *c = ctxs[k].conv;
	if (f) *f = ctxs[k].frase;
	return TRUE;
}
API(BOOL) ImmSetConversionStatus(HANDLE h, u32 c, u32 f)
{
	int k = ctx_n(h);
	if (k < 0)
		return FALSE;
	ctxs[k].conv = c;
	ctxs[k].frase = f;
	return TRUE;
}
API(BOOL) ImmGetOpenStatus(HANDLE h) { int k = ctx_n(h); return k >= 0 && ctxs[k].abierto; }
API(BOOL) ImmSetOpenStatus(HANDLE h, BOOL a) { int k = ctx_n(h); if (k < 0) return FALSE; ctxs[k].abierto = a != 0; return TRUE; }
API(u32) ImmGetVirtualKey(HWND w) { (void)w; return 0; }
API(BOOL) ImmSimulateHotKey(HWND w, u32 k) { (void)w; (void)k; return FALSE; }

/* ===========================================================================
 *  OLEAUT32: los BSTR (el largo en octetos delante, las letras y un 0) y los
 *  VARIANT. Los programas la importan por número (ord_oleaut32, abajo)
 * ========================================================================= */
/* == OLEAUT32 == */
typedef WCHAR *BSTR;
static BSTR bstr_nuevo(const void *de, u32 octetos)
{
	u8 *p = m_pedir(octetos + 4 + 2 + 2);
	if (!p)
		return 0;
	*(u32 *)p = octetos;
	if (de)
		memcpy(p + 4, de, octetos);
	else
		memset(p + 4, 0, octetos);
	p[4 + octetos] = p[5 + octetos] = p[6 + octetos] = 0;
	return (BSTR)(p + 4);
}
static u32 largo_w(const WCHAR *s) { u32 n = 0; while (s && s[n]) n++; return n; }
API(BSTR) SysAllocString(const WCHAR *s) { return s ? bstr_nuevo(s, largo_w(s) * 2) : 0; }
API(BSTR) SysAllocStringLen(const WCHAR *s, u32 n) { return bstr_nuevo(s, n * 2); }
API(BSTR) SysAllocStringByteLen(const char *s, u32 n) { return bstr_nuevo(s, n); }
API(void) SysFreeString(BSTR b) { if (b) m_soltar((u8 *)b - 4); }
API(u32) SysStringLen(BSTR b) { return b ? *(u32 *)((u8 *)b - 4) / 2 : 0; }
API(u32) SysStringByteLen(BSTR b) { return b ? *(u32 *)((u8 *)b - 4) : 0; }
API(i32) SysReAllocStringLen(BSTR *b, const WCHAR *s, u32 n)
{
	BSTR x;
	if (!b)
		return FALSE;
	x = bstr_nuevo(s, n * 2);
	if (!x)
		return FALSE;
	SysFreeString(*b);
	*b = x;
	return TRUE;
}
API(i32) SysReAllocString(BSTR *b, const WCHAR *s) { return SysReAllocStringLen(b, s, largo_w(s)); }
/* VARIANT: vt (2), tres reservados (6), el valor (8) */
typedef struct { u16 vt, r1, r2, r3; union { u32 v32; u64 v64; BSTR b; void **unk; } u; } VARIANT_;
#define VT_BSTR 8
#define VT_DISPATCH 9
#define VT_UNKNOWN 13
#define VT_BYREF 0x4000
#define VT_ARRAY 0x2000
#define DISP_E_BADVARTYPE 0x80020008u
u32 sa_variant_suelta(void *a);              /* (INSTALADOR) oleaut32.c: las SAFEARRAY */
u32 sa_variant_copia(void *a, void **r);
API(void) VariantInit(VARIANT_ *v) { if (v) v->vt = 0; }
static void suelta_iu(void **o) { if (o && *o) ((u32 (WINAPI *)(void *))(((void **)*o)[2]))(o); }
static void toma_iu(void **o) { if (o && *o) ((u32 (WINAPI *)(void *))(((void **)*o)[1]))(o); }
API(u32) VariantClear(VARIANT_ *v)
{
	if (!v)
		return 0x80070057;                        /* E_INVALIDARG */
	if (!(v->vt & VT_BYREF)) {
		if ((v->vt & VT_ARRAY)) {             /* (INSTALADOR) la matriz: oleaut32.c */
			u32 r = sa_variant_suelta(v->u.unk);
			if (r)
				return r;
		} else if (v->vt == VT_BSTR)
			SysFreeString(v->u.b);
		else if (v->vt == VT_UNKNOWN || v->vt == VT_DISPATCH)
			suelta_iu(v->u.unk);
	}
	v->vt = 0;
	return 0;
}
API(u32) VariantCopy(VARIANT_ *d, const VARIANT_ *s)
{
	u32 r;
	if (!d || !s)
		return 0x80070057;
	if (d == s)
		return 0;
	r = VariantClear(d);
	if (r)
		return r;
	*d = *s;
	if (!(s->vt & VT_BYREF)) {
		if ((s->vt & VT_ARRAY) && s->u.unk) {     /* (INSTALADOR) una copia de la matriz: oleaut32.c */
			r = sa_variant_copia(s->u.unk, (void **)&d->u.unk);
			if (r) {
				d->vt = 0;
				return r;
			}
		} else if (s->vt == VT_BSTR && s->u.b) {
			d->u.b = SysAllocStringLen(s->u.b, SysStringLen(s->u.b));
			if (!d->u.b) {
				d->vt = 0;
				return 0x8007000E;                /* E_OUTOFMEMORY */
			}
		} else if (s->vt == VT_UNKNOWN || s->vt == VT_DISPATCH)
			toma_iu(s->u.unk);
	}
	return 0;
}
/* los números de OLEAUT32 (los de siempre de Windows) */
const Ord ord_oleaut32[] = {
	{ 2, "SysAllocString" }, { 3, "SysReAllocString" }, { 4, "SysAllocStringLen" }, { 5, "SysReAllocStringLen" },
	{ 6, "SysFreeString" }, { 7, "SysStringLen" }, { 8, "VariantInit" }, { 9, "VariantClear" }, { 10, "VariantCopy" },
	{ 149, "SysStringByteLen" }, { 150, "SysAllocStringByteLen" },
	/* (INSTALA) los de oleaut32.c (SAFEARRAY, VariantChangeType, IErrorInfo, objetos activos, bibliotecas de tipos) */
	{ 11, "VariantCopyInd" }, { 12, "VariantChangeType" }, { 15, "SafeArrayCreate" }, { 16, "SafeArrayDestroy" },
	{ 17, "SafeArrayGetDim" }, { 18, "SafeArrayGetElemsize" }, { 19, "SafeArrayGetUBound" }, { 20, "SafeArrayGetLBound" },
	{ 21, "SafeArrayLock" }, { 22, "SafeArrayUnlock" }, { 23, "SafeArrayAccessData" }, { 24, "SafeArrayUnaccessData" },
	{ 25, "SafeArrayGetElement" }, { 26, "SafeArrayPutElement" }, { 27, "SafeArrayCopy" }, { 33, "RegisterActiveObject" },
	{ 34, "RevokeActiveObject" }, { 35, "GetActiveObject" }, { 36, "SafeArrayAllocDescriptor" }, { 37, "SafeArrayAllocData" },
	{ 38, "SafeArrayDestroyDescriptor" }, { 39, "SafeArrayDestroyData" }, { 40, "SafeArrayRedim" }, { 41, "SafeArrayAllocDescriptorEx" },
	{ 42, "SafeArrayCreateEx" }, { 43, "SafeArrayCreateVectorEx" }, { 77, "SafeArrayGetVartype" }, { 147, "VariantChangeTypeEx" },
	{ 148, "SafeArrayPtrOfIndex" }, { 161, "LoadTypeLib" }, { 162, "LoadRegTypeLib" }, { 163, "RegisterTypeLib" },
	{ 164, "QueryPathOfRegTypeLib" }, { 183, "LoadTypeLibEx" }, { 186, "UnRegisterTypeLib" }, { 200, "GetErrorInfo" },
	{ 201, "SetErrorInfo" }, { 202, "CreateErrorInfo" }, { 411, "SafeArrayCreateVector" }, { 0, 0 }
};

/* ===========================================================================
 *  XINPUT9_1_0 (y XINPUT1_3, XINPUT1_4): los mandos de XInput. Aún ninguno
 *  llega por aquí (los mandos del sistema van por DirectInput):
 *  ERROR_DEVICE_NOT_CONNECTED, como Windows sin mando
 * ========================================================================= */
/* == XINPUT9_1_0 == */
#define ERROR_DEVICE_NOT_CONNECTED 1167
#define ERROR_BAD_ARGUMENTS 160
API(u32) XInputGetState(u32 n, void *e) { if (n > 3 || !e) return ERROR_BAD_ARGUMENTS; return ERROR_DEVICE_NOT_CONNECTED; }
API(u32) XInputSetState(u32 n, void *v) { if (n > 3 || !v) return ERROR_BAD_ARGUMENTS; return ERROR_DEVICE_NOT_CONNECTED; }
API(u32) XInputGetCapabilities(u32 n, u32 fl, void *c) { if (n > 3 || fl > 1 || !c) return ERROR_BAD_ARGUMENTS; return ERROR_DEVICE_NOT_CONNECTED; }
API(u32) XInputGetDSoundAudioDeviceGuids(u32 n, void *a, void *b) { if (n > 3 || !a || !b) return ERROR_BAD_ARGUMENTS; return ERROR_DEVICE_NOT_CONNECTED; }
API(u32) XInputGetBatteryInformation(u32 n, u8 t, void *b) { (void)t; if (n > 3 || !b) return ERROR_BAD_ARGUMENTS; return ERROR_DEVICE_NOT_CONNECTED; }
API(u32) XInputGetKeystroke(u32 n, u32 r, void *k) { (void)r; if ((n > 3 && n != 0xFF) || !k) return ERROR_BAD_ARGUMENTS; return ERROR_DEVICE_NOT_CONNECTED; }
API(void) XInputEnable(BOOL si) { (void)si; }

/* ===========================================================================
 *  DWMAPI: no hay composición de escritorio (la de Vista y los siguientes):
 *  DwmIsCompositionEnabled dice que no y lo que la necesita da
 *  DWM_E_COMPOSITIONDISABLED. El marco de una ventana es su rectángulo.
 * ========================================================================= */
/* == DWMAPI == */
#define DWM_E_COMPOSITIONDISABLED 0x80263001u
#define E_HANDLE 0x80070006u
#define E_INVALIDARG 0x80070057u
API(u32) DwmIsCompositionEnabled(BOOL *si) { if (!si) return E_INVALIDARG; *si = FALSE; return 0; }
API(u32) DwmEnableComposition(u32 si) { return si ? DWM_E_COMPOSITIONDISABLED : 0; }
API(u32) DwmGetWindowAttribute(HWND w, u32 a, void *d, u32 n)
{
	if (!IsWindow(w))
		return E_HANDLE;
	if (!d)
		return E_INVALIDARG;
	switch (a) {
	case 1:                                       /* DWMWA_NCRENDERING_ENABLED */
	case 14:                                      /* DWMWA_CLOAKED */
		if (n < 4)
			return E_INVALIDARG;
		*(u32 *)d = 0;
		return 0;
	case 9:                                       /* DWMWA_EXTENDED_FRAME_BOUNDS */
		if (n < sizeof(RECT))
			return E_INVALIDARG;
		GetWindowRect(w, d);
		return 0;
	}
	return E_INVALIDARG;
}
API(u32) DwmSetWindowAttribute(HWND w, u32 a, const void *d, u32 n)
{
	(void)a; (void)n;
	if (!IsWindow(w))
		return E_HANDLE;
	if (!d)
		return E_INVALIDARG;
	return DWM_E_COMPOSITIONDISABLED;
}
API(u32) DwmExtendFrameIntoClientArea(HWND w, const void *m) { (void)m; return IsWindow(w) ? DWM_E_COMPOSITIONDISABLED : E_HANDLE; }
API(u32) DwmEnableBlurBehindWindow(HWND w, const void *b) { (void)b; return IsWindow(w) ? DWM_E_COMPOSITIONDISABLED : E_HANDLE; }
API(u32) DwmFlush(void) { return DWM_E_COMPOSITIONDISABLED; }
API(u32) DwmGetColorizationColor(u32 *c, BOOL *o) { (void)c; (void)o; return DWM_E_COMPOSITIONDISABLED; }
API(u32) DwmDefWindowProc(HWND w, u32 m, u32 wp, i32 lp, i32 *r) { (void)w; (void)m; (void)wp; (void)lp; if (r) *r = 0; return FALSE; }
