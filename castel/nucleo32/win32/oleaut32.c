/* oleaut32.c - WIN32.BIN: (INSTALADOR) lo que faltaba de OLEAUT32 (los BSTR
 * y los VARIANT de siempre están en pequenas.c): las matrices SAFEARRAY,
 * VariantChangeType y VariantCopyInd, los errores de COM (IErrorInfo), la
 * tabla de objetos activos y las bibliotecas de tipos. Lo pedía el SETUP.EXE
 * de Carlos (un instalador hecho con Delphi: su unidad Variants usa las
 * SAFEARRAY y VariantChangeType; Asistente de compatibilidad, 11/12/2026).
 *
 * Las formas (SAFEARRAY, SAFEARRAYBOUND, VARIANT, TLIBATTR), los números de
 * error y lo que hace cada una, de la documentación pública de Microsoft.
 * Lo que no hay: un lector de bibliotecas de tipos (.TLB, o la de dentro de
 * una DLL): LoadTypeLib dice TYPE_E_CANTLOADLIBRARY, como Windows cuando no
 * puede; RegisterTypeLib sí apunta en el registro una que le den hecha.
 * VariantChangeType desde un objeto (IDispatch: su propiedad de por
 * defecto) dice DISP_E_TYPEMISMATCH. Los textos de los números y las fechas,
 * en español (el de GetLocaleInfo: coma decimal, punto de miles,
 * dd/mm/aaaa), como un Windows en español.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
/* == OLEAUT32 == */
#include "w32.h"
#include "k32.h"
#define API(t) t WINAPI
typedef i32 HRESULT;
typedef WCHAR *BSTR;
typedef struct { u32 d1; u16 d2, d3; u8 d4[8]; } GUID_;
typedef struct { u16 vt, r1, r2, r3; union { u32 v32; u64 v64; double r8; float r4; i16 i2; u16 bol; BSTR b; void **unk; void *p; } u; } VARIANT_;
typedef struct { u32 n; i32 lb; } SABOUND;
typedef struct { u16 dims, fl; u32 tam, locks; u8 *datos; SABOUND b[1]; } SAFEARRAY_;

BSTR WINAPI SysAllocString(const WCHAR *s);
BSTR WINAPI SysAllocStringLen(const WCHAR *s, u32 n);
void WINAPI SysFreeString(BSTR b);
u32 WINAPI SysStringLen(BSTR b);
u32 WINAPI VariantClear(VARIANT_ *v);
u32 WINAPI VariantCopy(VARIANT_ *d, const VARIANT_ *s);
u32 WINAPI GetFileAttributesW(const WCHAR *n);
u32 WINAPI GetCurrentThreadId(void);
i32 WINAPI RegOpenKeyExA(HKEY k, const char *s, u32 o, u32 a, HKEY *r);
i32 WINAPI RegCreateKeyExA(HKEY k, const char *s, u32 res, char *cl, u32 o, u32 a, void *sg, HKEY *r, u32 *d);
i32 WINAPI RegCloseKey(HKEY k);
i32 WINAPI RegQueryValueExA(HKEY k, const char *n, u32 *r, u32 *t, u8 *d, u32 *l);
i32 WINAPI RegSetValueExA(HKEY k, const char *n, u32 r, u32 t, const u8 *d, u32 l);
u32 WINAPI SHDeleteKeyA(HKEY k, const char *sub);

#define S_OK 0
#define S_FALSE 1
#define E_NOTIMPL ((HRESULT)0x80004001)
#define E_NOINTERFACE ((HRESULT)0x80004002)
#define E_POINTER ((HRESULT)0x80004003)
#define E_UNEXPECTED ((HRESULT)0x8000FFFF)
#define E_OUTOFMEMORY ((HRESULT)0x8007000E)
#define E_INVALIDARG ((HRESULT)0x80070057)
#define DISP_E_BADVARTYPE ((HRESULT)0x80020008)
#define DISP_E_OVERFLOW ((HRESULT)0x8002000A)
#define DISP_E_BADINDEX ((HRESULT)0x8002000B)
#define DISP_E_ARRAYISLOCKED ((HRESULT)0x8002000D)
#define DISP_E_TYPEMISMATCH ((HRESULT)0x80020005)
#define MK_E_UNAVAILABLE ((HRESULT)0x800401E3)
#define TYPE_E_LIBNOTREGISTERED ((HRESULT)0x8002801D)
#define TYPE_E_REGISTRYACCESS ((HRESULT)0x8002801C)
#define TYPE_E_CANTLOADLIBRARY ((HRESULT)0x80029C4A)
#define HKCR ((HKEY)0x80000000)

enum { VT_EMPTY = 0, VT_NULL, VT_I2, VT_I4, VT_R4, VT_R8, VT_CY, VT_DATE, VT_BSTR, VT_DISPATCH, VT_ERROR, VT_BOOL, VT_VARIANT,
	VT_UNKNOWN, VT_DECIMAL, VT_I1 = 16, VT_UI1, VT_UI2, VT_UI4, VT_I8, VT_UI8, VT_INT, VT_UINT };
#define VT_ARRAY 0x2000
#define VT_BYREF 0x4000
#define VT_TIPO 0x0FFF
enum { FADF_AUTO = 1, FADF_STATIC = 2, FADF_EMBEDDED = 4, FADF_FIXEDSIZE = 0x10, FADF_HAVEIID = 0x40, FADF_HAVEVARTYPE = 0x80,
	FADF_BSTR = 0x100, FADF_UNKNOWN = 0x200, FADF_DISPATCH = 0x400, FADF_VARIANT = 0x800 };

static void com_suelta(void *o) { if (o) ((u32 (WINAPI *)(void *))(((void **)*(void **)o)[2]))(o); }
static void com_toma(void *o) { if (o) ((u32 (WINAPI *)(void *))(((void **)*(void **)o)[1]))(o); }
static u32 wlargo(const WCHAR *s) { u32 n = 0; while (s && s[n]) n++; return n; }
static int igual_guid(const GUID_ *a, const GUID_ *b) { return !memcmp(a, b, 16); }

/* ===========================================================================
 *  SAFEARRAY: el descriptor (con 16 octetos delante: el IID en -16 y el tipo
 *  en -4, como FADF_HAVEVARTYPE), las cotas al revés (b[0] es la última
 *  dimensión) y los datos por columnas (la primera dimensión, la de paso 1)
 * ========================================================================= */
static u32 tam_de_vt(u32 vt)
{
	switch (vt) {
	case VT_I1: case VT_UI1: return 1;
	case VT_I2: case VT_UI2: case VT_BOOL: return 2;
	case VT_I4: case VT_UI4: case VT_R4: case VT_INT: case VT_UINT: case VT_ERROR: case VT_BSTR: case VT_DISPATCH: case VT_UNKNOWN: return 4;
	case VT_R8: case VT_CY: case VT_DATE: case VT_I8: case VT_UI8: return 8;
	case VT_VARIANT: case VT_DECIMAL: return 16;
	}
	return 0;
}
static u32 fl_de_vt(u32 vt)
{
	switch (vt) {
	case VT_BSTR: return FADF_BSTR | FADF_HAVEVARTYPE;
	case VT_UNKNOWN: return FADF_UNKNOWN | FADF_HAVEIID;
	case VT_DISPATCH: return FADF_DISPATCH | FADF_HAVEIID;
	case VT_VARIANT: return FADF_VARIANT | FADF_HAVEVARTYPE;
	}
	return FADF_HAVEVARTYPE;
}
/* (AUDITORÍA 0.8.25) Las cuentas, en 64 bits y con tope: en 32, SafeArrayCreate
 * con 65536 x 65536 de un octeto pedía 1 octeto (2^32 da 0) y Redim a
 * 0x40000001 elementos de 4, otro tanto (y un memset de tamaño negativo).
 * Más de SA_TOPE octetos (512 MB, más de lo que tiene WIN32.BIN) no se pide */
#define SA_TOPE 0x20000000u
static u64 sa_cuantos64(const SAFEARRAY_ *a)
{
	u64 n = 1;
	u32 k;
	for (k = 0; k < a->dims; k++)
		if (!a->b[k].n)
			return 0;                        /* (una dimensión vacía: ninguno) */
	for (k = 0; k < a->dims; k++) {
		n *= a->b[k].n;
		if (n > 0xFFFFFFFFu)
			return 0x100000000ull;           /* (demasiados: y sin dar la vuelta) */
	}
	return a->dims ? n : 0;
}
/* cuántos (si pasan de 2^32, 0xFFFFFFFF: solo para lo que ya tiene sus datos) */
static u32 sa_cuantos(const SAFEARRAY_ *a)
{
	u64 n = sa_cuantos64(a);
	return n > 0xFFFFFFFFu ? 0xFFFFFFFFu : (u32)n;
}
/* sus octetos, si caben en el tope (si no, 0) */
static int sa_octetos(const SAFEARRAY_ *a, u32 *oct)
{
	u64 n = sa_cuantos64(a);
	if (n > SA_TOPE || n * a->tam > SA_TOPE)
		return 0;
	n *= a->tam;
	*oct = (u32)n;
	return 1;
}
static u32 sa_vt(const SAFEARRAY_ *a)
{
	if (a->fl & FADF_BSTR) return VT_BSTR;
	if (a->fl & FADF_UNKNOWN) return VT_UNKNOWN;
	if (a->fl & FADF_DISPATCH) return VT_DISPATCH;
	if (a->fl & FADF_VARIANT) return VT_VARIANT;
	if (a->fl & FADF_HAVEVARTYPE) return *(const u32 *)((const u8 *)a - 4);
	return VT_EMPTY;
}
/* suelta lo que llevan n elementos (BSTR, interfaces, VARIANT) */
static void sa_limpia(SAFEARRAY_ *a, u8 *p, u32 n)
{
	u32 k;
	for (k = 0; k < n; k++, p += a->tam) {
		if (a->fl & FADF_BSTR) { SysFreeString(*(BSTR *)p); *(BSTR *)p = 0; }
		else if (a->fl & (FADF_UNKNOWN | FADF_DISPATCH)) { com_suelta(*(void **)p); *(void **)p = 0; }
		else if (a->fl & FADF_VARIANT) VariantClear((VARIANT_ *)p);
	}
}
API(HRESULT) SafeArrayAllocDescriptor(u32 dims, SAFEARRAY_ **r)
{
	u8 *p;
	if (!r) return E_POINTER;
	*r = 0;
	if (!dims || dims > 0xFFFF) return E_INVALIDARG;
	p = m_cero(16 + sizeof(SAFEARRAY_) + (dims - 1) * sizeof(SABOUND));
	if (!p) return E_UNEXPECTED;
	*r = (SAFEARRAY_ *)(p + 16);
	(*r)->dims = (u16)dims;
	return S_OK;
}
API(HRESULT) SafeArrayAllocDescriptorEx(u16 vt, u32 dims, SAFEARRAY_ **r)
{
	HRESULT h;
	if (!tam_de_vt(vt)) return E_INVALIDARG;
	h = SafeArrayAllocDescriptor(dims, r);
	if (h) return h;
	(*r)->fl = (u16)fl_de_vt(vt);
	(*r)->tam = tam_de_vt(vt);
	*(u32 *)((u8 *)*r - 4) = vt;
	return S_OK;
}
API(HRESULT) SafeArrayAllocData(SAFEARRAY_ *a)
{
	u32 n;
	if (!a) return E_INVALIDARG;
	if (!sa_octetos(a, &n))
		return E_OUTOFMEMORY;                /* (AUDITORÍA 0.8.25) */
	a->datos = m_cero(n ? n : 1);
	return a->datos ? S_OK : E_UNEXPECTED;
}
API(HRESULT) SafeArrayDestroyData(SAFEARRAY_ *a)
{
	if (!a) return E_INVALIDARG;
	if (a->locks) return DISP_E_ARRAYISLOCKED;
	if (a->datos) {
		sa_limpia(a, a->datos, sa_cuantos(a));
		if (!(a->fl & (FADF_STATIC | FADF_AUTO | FADF_EMBEDDED))) {
			m_soltar(a->datos);
			a->datos = 0;
		}
	}
	return S_OK;
}
API(HRESULT) SafeArrayDestroyDescriptor(SAFEARRAY_ *a)
{
	if (!a) return S_OK;
	if (a->locks) return DISP_E_ARRAYISLOCKED;
	if (!(a->fl & (FADF_STATIC | FADF_AUTO | FADF_EMBEDDED)))
		m_soltar((u8 *)a - 16);
	return S_OK;
}
API(HRESULT) SafeArrayDestroy(SAFEARRAY_ *a)
{
	HRESULT h;
	if (!a) return S_OK;
	if (a->locks) return DISP_E_ARRAYISLOCKED;
	h = SafeArrayDestroyData(a);
	return h ? h : SafeArrayDestroyDescriptor(a);
}
/* las cotas que da el programa van en su orden (la primera dimensión primero) */
API(SAFEARRAY_ *) SafeArrayCreate(u16 vt, u32 dims, const SABOUND *b)
{
	SAFEARRAY_ *a;
	u32 k;
	if (!b || !dims || SafeArrayAllocDescriptorEx(vt, dims, &a))
		return 0;
	for (k = 0; k < dims; k++)
		a->b[dims - 1 - k] = b[k];
	if (SafeArrayAllocData(a)) {
		SafeArrayDestroyDescriptor(a);
		return 0;
	}
	return a;
}
API(SAFEARRAY_ *) SafeArrayCreateEx(u16 vt, u32 dims, const SABOUND *b, void *extra)
{
	SAFEARRAY_ *a = SafeArrayCreate(vt, dims, b);
	if (a && extra && (a->fl & FADF_HAVEIID))
		memcpy((u8 *)a - 16, extra, 16);
	return a;
}
API(SAFEARRAY_ *) SafeArrayCreateVector(u16 vt, i32 lb, u32 n)
{
	SABOUND b;
	b.n = n;
	b.lb = lb;
	return SafeArrayCreate(vt, 1, &b);
}
API(SAFEARRAY_ *) SafeArrayCreateVectorEx(u16 vt, i32 lb, u32 n, void *extra)
{
	SABOUND b;
	b.n = n;
	b.lb = lb;
	return SafeArrayCreateEx(vt, 1, &b, extra);
}
API(u32) SafeArrayGetDim(SAFEARRAY_ *a) { return a ? a->dims : 0; }
API(u32) SafeArrayGetElemsize(SAFEARRAY_ *a) { return a ? a->tam : 0; }
API(HRESULT) SafeArrayGetVartype(SAFEARRAY_ *a, u16 *vt)
{
	if (!a || !vt) return E_INVALIDARG;
	*vt = (u16)sa_vt(a);
	return *vt || (a->fl & FADF_HAVEVARTYPE) ? S_OK : E_INVALIDARG;
}
API(HRESULT) SafeArrayGetLBound(SAFEARRAY_ *a, u32 d, i32 *r)
{
	if (!a || !r) return E_INVALIDARG;
	if (!d || d > a->dims) return DISP_E_BADINDEX;
	*r = a->b[a->dims - d].lb;
	return S_OK;
}
API(HRESULT) SafeArrayGetUBound(SAFEARRAY_ *a, u32 d, i32 *r)
{
	if (!a || !r) return E_INVALIDARG;
	if (!d || d > a->dims) return DISP_E_BADINDEX;
	*r = a->b[a->dims - d].lb + (i32)a->b[a->dims - d].n - 1;
	return S_OK;
}
API(HRESULT) SafeArrayLock(SAFEARRAY_ *a)
{
	if (!a) return E_INVALIDARG;
	if (a->locks >= 0xFFFF) return E_UNEXPECTED;
	a->locks++;
	return S_OK;
}
API(HRESULT) SafeArrayUnlock(SAFEARRAY_ *a)
{
	if (!a) return E_INVALIDARG;
	if (!a->locks) return E_UNEXPECTED;
	a->locks--;
	return S_OK;
}
API(HRESULT) SafeArrayAccessData(SAFEARRAY_ *a, void **p)
{
	HRESULT h;
	if (!a || !p) return E_INVALIDARG;
	h = SafeArrayLock(a);
	*p = h ? 0 : a->datos;
	return h;
}
API(HRESULT) SafeArrayUnaccessData(SAFEARRAY_ *a) { return SafeArrayUnlock(a); }
/* dónde está un elemento: los índices en el orden de las dimensiones */
static HRESULT sa_sitio(SAFEARRAY_ *a, const i32 *ix, u8 **r)
{
	u32 cel = 0, paso = 1, d, oct;
	if (!a || !ix || !r) return E_INVALIDARG;
	if (!a->datos || !sa_octetos(a, &oct)) return E_INVALIDARG;   /* (AUDITORÍA 0.8.25) dentro del tope: sin vueltas */
	for (d = 0; d < a->dims; d++) {
		const SABOUND *b = &a->b[a->dims - 1 - d];
		i32 c = ix[d] - b->lb;
		if (c < 0 || (u32)c >= b->n) return DISP_E_BADINDEX;
		cel += (u32)c * paso;
		paso *= b->n;
	}
	*r = a->datos + cel * a->tam;
	return S_OK;
}
API(HRESULT) SafeArrayPtrOfIndex(SAFEARRAY_ *a, const i32 *ix, void **r)
{
	u8 *p;
	HRESULT h;
	if (!r) return E_INVALIDARG;
	h = sa_sitio(a, ix, &p);
	*r = h ? 0 : p;
	return h;
}
/* el elemento, copiado: un BSTR nuevo, la interfaz con AddRef, el VARIANT con VariantCopy */
API(HRESULT) SafeArrayGetElement(SAFEARRAY_ *a, const i32 *ix, void *d)
{
	u8 *p;
	HRESULT h;
	if (!d) return E_INVALIDARG;
	h = sa_sitio(a, ix, &p);
	if (h) return h;
	a->locks++;
	if (a->fl & FADF_BSTR) {
		BSTR s = *(BSTR *)p;
		*(BSTR *)d = s ? SysAllocStringLen(s, SysStringLen(s)) : 0;
		if (s && !*(BSTR *)d) h = E_OUTOFMEMORY;
	} else if (a->fl & (FADF_UNKNOWN | FADF_DISPATCH)) {
		*(void **)d = *(void **)p;
		com_toma(*(void **)p);
	} else if (a->fl & FADF_VARIANT) {
		((VARIANT_ *)d)->vt = VT_EMPTY;
		h = (HRESULT)VariantCopy((VARIANT_ *)d, (VARIANT_ *)p);
	} else
		memcpy(d, p, a->tam);
	a->locks--;
	return h;
}
/* poner: el BSTR y la interfaz se pasan tal cual (no un puntero a ellos) */
API(HRESULT) SafeArrayPutElement(SAFEARRAY_ *a, const i32 *ix, void *v)
{
	u8 *p;
	HRESULT h = sa_sitio(a, ix, &p);
	if (h) return h;
	a->locks++;
	if (a->fl & FADF_BSTR) {
		BSTR n = v ? SysAllocStringLen((BSTR)v, SysStringLen((BSTR)v)) : 0;
		if (v && !n) h = E_OUTOFMEMORY;
		else { SysFreeString(*(BSTR *)p); *(BSTR *)p = n; }
	} else if (a->fl & (FADF_UNKNOWN | FADF_DISPATCH)) {
		com_toma(v);
		com_suelta(*(void **)p);
		*(void **)p = v;
	} else if (a->fl & FADF_VARIANT) {
		h = v ? (HRESULT)VariantCopy((VARIANT_ *)p, (VARIANT_ *)v) : E_INVALIDARG;
	} else if (v)
		memcpy(p, v, a->tam);
	else
		h = E_INVALIDARG;
	a->locks--;
	return h;
}
/* copia todo, con los BSTR, las interfaces y los VARIANT de dentro */
static HRESULT sa_copia_datos(SAFEARRAY_ *s, SAFEARRAY_ *d)
{
	u32 n = sa_cuantos(s), k, oct;
	if (!s->datos) return S_OK;
	if (!sa_octetos(s, &oct)) return E_OUTOFMEMORY;   /* (AUDITORÍA 0.8.25) */
	if (s->fl & FADF_BSTR) {
		for (k = 0; k < n; k++) {
			BSTR b = ((BSTR *)s->datos)[k];
			((BSTR *)d->datos)[k] = b ? SysAllocStringLen(b, SysStringLen(b)) : 0;
			if (b && !((BSTR *)d->datos)[k]) return E_OUTOFMEMORY;
		}
	} else if (s->fl & (FADF_UNKNOWN | FADF_DISPATCH)) {
		for (k = 0; k < n; k++) {
			((void **)d->datos)[k] = ((void **)s->datos)[k];
			com_toma(((void **)s->datos)[k]);
		}
	} else if (s->fl & FADF_VARIANT) {
		for (k = 0; k < n; k++) {
			HRESULT h = (HRESULT)VariantCopy((VARIANT_ *)d->datos + k, (VARIANT_ *)s->datos + k);
			if (h) return h;
		}
	} else
		memcpy(d->datos, s->datos, n * s->tam);
	return S_OK;
}
API(HRESULT) SafeArrayCopy(SAFEARRAY_ *s, SAFEARRAY_ **r)
{
	SAFEARRAY_ *d;
	HRESULT h;
	if (!r) return E_INVALIDARG;
	*r = 0;
	if (!s) return S_OK;
	h = SafeArrayAllocDescriptor(s->dims, &d);
	if (h) return h;
	memcpy((u8 *)d - 16, (u8 *)s - 16, 16);           /* el IID o el tipo */
	d->fl = s->fl & ~(FADF_STATIC | FADF_AUTO | FADF_EMBEDDED | FADF_FIXEDSIZE);
	d->tam = s->tam;
	memcpy(d->b, s->b, s->dims * sizeof(SABOUND));
	h = SafeArrayAllocData(d);
	if (!h) h = sa_copia_datos(s, d);
	if (h) { SafeArrayDestroy(d); return h; }
	*r = d;
	return S_OK;
}
API(HRESULT) SafeArrayCopyData(SAFEARRAY_ *s, SAFEARRAY_ *d)
{
	if (!s || !d || s->dims != d->dims || s->tam != d->tam || sa_cuantos(s) != sa_cuantos(d)) return E_INVALIDARG;
	sa_limpia(d, d->datos, sa_cuantos(d));
	return sa_copia_datos(s, d);
}
/* cambia la última dimensión (la de más a la derecha, la de paso mayor) */
API(HRESULT) SafeArrayRedim(SAFEARRAY_ *a, const SABOUND *nb)
{
	u32 antes, ahora;
	u64 resto, nuevo;
	u8 *p;
	if (!a || !nb) return E_INVALIDARG;
	if (a->locks || (a->fl & FADF_FIXEDSIZE)) return DISP_E_ARRAYISLOCKED;
	if (!sa_octetos(a, &antes)) return E_INVALIDARG;
	antes = sa_cuantos(a);
	/* (AUDITORÍA 0.8.25) en 64 bits y con tope: Redim a 0x40000001 de 4
	 * octetos pedía 4 y hacía un memset de tamaño negativo */
	{
		u32 k;
		resto = 1;
		for (k = 1; k < a->dims; k++) {
			resto *= a->b[k].n;
			if (resto > 0xFFFFFFFFu) return E_OUTOFMEMORY;
		}
	}
	nuevo = resto * nb->n;
	if (nuevo > SA_TOPE || nuevo * a->tam > SA_TOPE) return E_OUTOFMEMORY;
	ahora = (u32)nuevo;
	if (ahora < antes)
		sa_limpia(a, a->datos + ahora * a->tam, antes - ahora);
	{
		u32 oct = ahora * a->tam;
		if (!oct)
			oct = 1;
		p = a->datos ? m_cambiar(a->datos, oct) : m_cero(oct);
	}
	if (!p) return E_OUTOFMEMORY;
	if (ahora > antes)
		memset(p + antes * a->tam, 0, (ahora - antes) * a->tam);
	a->datos = p;
	a->b[0] = *nb;
	return S_OK;
}

/* ===========================================================================
 *  VariantChangeType: por un número (double o entero de 64 bits) o un texto
 * ========================================================================= */
static double redondea(double x) { double r; __asm__("frndint" : "=t"(r) : "0"(x)); return r; }   /* (al par, como Windows) */
static i64 a_entero(double x) { i64 r; __asm__("fistpll %0" : "=m"(r) : "t"(x) : "st"); return r; }
/* las fechas de OLE: días desde el 30/12/1899 y la parte del día */
static i32 dias_de(i32 a, u32 m, u32 d)
{
	i32 y = a - (m <= 2);
	i32 era = (y >= 0 ? y : y - 399) / 400;
	u32 yoe = (u32)(y - era * 400);
	u32 doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	u32 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * 146097 + (i32)doe - 719468 + 25569;   /* (25569: del 30/12/1899 al 1/1/1970) */
}
static void fecha_de(i32 n, i32 *a, u32 *m, u32 *d)
{
	i32 z = n - 25569 + 719468;
	i32 era = (z >= 0 ? z : z - 146096) / 146097;
	u32 doe = (u32)(z - era * 146097);
	u32 yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	u32 doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	u32 mp = (5 * doy + 2) / 153;
	*d = doy - (153 * mp + 2) / 5 + 1;
	*m = mp < 10 ? mp + 3 : mp - 9;
	*a = (i32)yoe + era * 400 + (*m <= 2);
}
static int pon_txt(WCHAR *d, int o, const char *s) { while (*s) d[o++] = (u8)*s++; return o; }
static int pon_num(WCHAR *d, int o, u64 v, int min)
{
	char t[24];
	int n = 0;
	do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v || n < min);
	while (n) d[o++] = t[--n];
	return o;
}
/* un double en texto: hasta 15 cifras significativas, coma decimal */
static int pon_double(WCHAR *d, int o, double x)
{
	int e = 0, k, cifras[16], n, punto;
	if (x != x) return pon_txt(d, o, "NaN");
	if (x < 0) { d[o++] = '-'; x = -x; }
	if (x == 0) { d[o++] = '0'; return o; }
	while (x >= 1e15) { x /= 10; e++; }
	while (x < 1e14) { x *= 10; e--; }
	{
		i64 m = a_entero(redondea(x));
		if (m >= 1000000000000000LL) { m /= 10; e++; }
		for (k = 14; k >= 0; k--) { cifras[k] = (int)(m % 10); m /= 10; }
	}
	n = 15;
	while (n > 1 && cifras[n - 1] == 0) n--;
	punto = 15 + e;                        /* cuántas cifras van antes de la coma */
	if (punto > 15 || punto < -4) {        /* (con exponente, como «1E+20») */
		d[o++] = (WCHAR)('0' + cifras[0]);
		if (n > 1) { d[o++] = ','; for (k = 1; k < n; k++) d[o++] = (WCHAR)('0' + cifras[k]); }
		d[o++] = 'E';
		d[o++] = punto - 1 < 0 ? '-' : '+';
		return pon_num(d, o, (u64)(punto - 1 < 0 ? 1 - punto : punto - 1), 2);
	}
	if (punto <= 0) {
		d[o++] = '0';
		d[o++] = ',';
		for (k = punto; k < 0; k++) d[o++] = '0';
		for (k = 0; k < n; k++) d[o++] = (WCHAR)('0' + cifras[k]);
		return o;
	}
	for (k = 0; k < punto; k++) d[o++] = (WCHAR)('0' + (k < 15 ? cifras[k] : 0));
	if (n > punto) {
		d[o++] = ',';
		for (k = punto; k < n; k++) d[o++] = (WCHAR)('0' + cifras[k]);
	}
	return o;
}
static int pon_fecha(WCHAR *d, int o, double f)
{
	i32 dia = (i32)a_entero(redondea(f)), a;   /* (la parte entera, hacia el 0) */
	double fr;
	u32 m, dd, s;
	if (f >= 0 && dia > f) dia--;
	if (f < 0 && dia < f) dia++;
	fr = f - dia;
	if (fr < 0) fr = -fr;
	s = (u32)a_entero(redondea(fr * 86400.0));
	if (s >= 86400) { s = 0; dia++; }
	if (dia || !s) {
		fecha_de(dia, &a, &m, &dd);
		o = pon_num(d, o, dd, 2); d[o++] = '/';
		o = pon_num(d, o, m, 2); d[o++] = '/';
		o = pon_num(d, o, (u64)a, 4);
	}
	if (s) {
		if (dia) d[o++] = ' ';
		o = pon_num(d, o, s / 3600, 1); d[o++] = ':';
		o = pon_num(d, o, s / 60 % 60, 2); d[o++] = ':';
		o = pon_num(d, o, s % 60, 2);
	}
	return o;
}
/* un número de un texto (en español: coma decimal, punto de miles) */
static int lee_double(const WCHAR *s, double *r)
{
	double v = 0, esc = 1;
	int neg = 0, hay = 0, dec = 0, ex = 0, exneg = 0;
	while (*s == ' ' || *s == '\t') s++;
	if (*s == '-' || *s == '+') neg = *s++ == '-';
	if ((s[0] == '&') && (s[1] == 'H' || s[1] == 'h')) {          /* «&H1F»: en hexadecimal */
		s += 2;
		while (*s) {
			int h = *s >= '0' && *s <= '9' ? *s - '0' : (*s | 32) >= 'a' && (*s | 32) <= 'f' ? (*s | 32) - 'a' + 10 : -1;
			if (h < 0) break;
			v = v * 16 + h;
			hay = 1;
			s++;
		}
	} else
		for (; *s; s++) {
			if (*s >= '0' && *s <= '9') {
				if (dec) { esc /= 10; v += (*s - '0') * esc; } else v = v * 10 + (*s - '0');
				hay = 1;
			} else if (*s == ',' && !dec) dec = 1;
			else if (*s == '.' && !dec) ;                          /* (los miles) */
			else break;
		}
	if (hay && (*s == 'e' || *s == 'E')) {
		s++;
		if (*s == '-' || *s == '+') exneg = *s++ == '-';
		if (*s < '0' || *s > '9') return 0;
		/* (AUDITORÍA 0.8.25) «1e999999999»: mil millones de vueltas (y el int
		 * se salía); pasado de 400 ya es infinito (o cero) */
		while (*s >= '0' && *s <= '9') { if (ex < 100000) ex = ex * 10 + (*s - '0'); s++; }
		if (ex > 400) ex = 400;
		while (ex--) v = exneg ? v / 10 : v * 10;
	}
	while (*s == ' ' || *s == '\t') s++;
	if (!hay || *s) return 0;
	*r = neg ? -v : v;
	return 1;
}
static int lee_numero_txt(const WCHAR **s, u32 *v)
{
	u32 n = 0, k = 0;
	while (**s >= '0' && **s <= '9' && k < 9) { n = n * 10 + (u32)(**s - '0'); (*s)++; k++; }
	*v = n;
	return k > 0;
}
/* una fecha: «dd/mm/aaaa», «aaaa-mm-dd», con «hh:mm[:ss]» detrás (o sola) */
static int lee_fecha(const WCHAR *s, double *r)
{
	u32 a = 0, b = 0, c = 0, h = 0, mi = 0, se = 0;
	int hay_f = 0, hay_h = 0;
	i32 dia = 0;
	while (*s == ' ') s++;
	if (lee_numero_txt(&s, &a)) {
		if (*s == '/' || *s == '-' || *s == '.') {
			WCHAR sep = *s++;
			if (!lee_numero_txt(&s, &b) || *s++ != sep || !lee_numero_txt(&s, &c)) return 0;
			if (sep == '-' && a > 31) { u32 t = a; a = c; c = t; }   /* aaaa-mm-dd */
			if (c < 100) c += c < 30 ? 2000 : 1900;
			if (!a || a > 31 || !b || b > 12) return 0;
			dia = dias_de((i32)c, b, a);
			hay_f = 1;
			while (*s == ' ') s++;
			if (*s && !lee_numero_txt(&s, &h)) return 0;
			else if (*s == ':' || h) hay_h = 1;
		} else if (*s == ':') {
			h = a;
			hay_h = 1;
		} else
			return 0;
		if (hay_h) {
			if (*s++ != ':' || !lee_numero_txt(&s, &mi)) return 0;
			if (*s == ':') { s++; if (!lee_numero_txt(&s, &se)) return 0; }
			if (h > 23 || mi > 59 || se > 59) return 0;
		}
	}
	while (*s == ' ') s++;
	if (*s || (!hay_f && !hay_h)) return 0;
	*r = dia + (dia < 0 ? -1.0 : 1.0) * (h * 3600 + mi * 60 + se) / 86400.0;
	return 1;
}
/* el valor de un VARIANT de número como double; 0 si no es de número */
static int como_double(const VARIANT_ *v, double *r)
{
	switch (v->vt) {
	case VT_EMPTY: *r = 0; return 1;
	case VT_I1: *r = (i8)v->u.v32; return 1;
	case VT_UI1: *r = (u8)v->u.v32; return 1;
	case VT_I2: *r = v->u.i2; return 1;
	case VT_UI2: *r = (u16)v->u.v32; return 1;
	case VT_I4: case VT_INT: case VT_ERROR: *r = (i32)v->u.v32; return 1;
	case VT_UI4: case VT_UINT: *r = v->u.v32; return 1;
	case VT_I8: *r = (double)(i64)v->u.v64; return 1;
	case VT_UI8: *r = (double)(i64)(v->u.v64 >> 1) * 2.0 + (double)(v->u.v64 & 1); return 1;
	case VT_R4: *r = v->u.r4; return 1;
	case VT_R8: case VT_DATE: *r = v->u.r8; return 1;
	case VT_CY: *r = (double)(i64)v->u.v64 / 10000.0; return 1;
	case VT_BOOL: *r = v->u.i2 ? -1 : 0; return 1;
	}
	return 0;
}
static int es_entera(u32 vt) { return vt == VT_I1 || vt == VT_UI1 || vt == VT_I2 || vt == VT_UI2 || vt == VT_I4 || vt == VT_UI4 || vt == VT_INT || vt == VT_UINT || vt == VT_I8 || vt == VT_UI8 || vt == VT_ERROR; }
/* un double en el tipo pedido, mirando que quepa */
static HRESULT de_double(double x, u32 vt, VARIANT_ *d)
{
	double r = redondea(x);
	d->u.v64 = 0;
	switch (vt) {
	case VT_I1: if (r < -128 || r > 127) return DISP_E_OVERFLOW; d->u.v32 = (u8)(i8)a_entero(r); break;
	case VT_UI1: if (r < 0 || r > 255) return DISP_E_OVERFLOW; d->u.v32 = (u8)a_entero(r); break;
	case VT_I2: if (r < -32768 || r > 32767) return DISP_E_OVERFLOW; d->u.i2 = (i16)a_entero(r); break;
	case VT_UI2: if (r < 0 || r > 65535) return DISP_E_OVERFLOW; d->u.v32 = (u16)a_entero(r); break;
	case VT_I4: case VT_INT: if (r < -2147483648.0 || r > 2147483647.0) return DISP_E_OVERFLOW; d->u.v32 = (u32)a_entero(r); break;
	case VT_UI4: case VT_UINT: if (r < 0 || r > 4294967295.0) return DISP_E_OVERFLOW; d->u.v32 = (u32)a_entero(r); break;
	case VT_I8: if (r < -9223372036854775808.0 || r >= 9223372036854775808.0) return DISP_E_OVERFLOW; d->u.v64 = (u64)a_entero(r); break;
	case VT_UI8: if (r < 0 || r >= 18446744073709551616.0) return DISP_E_OVERFLOW;
		d->u.v64 = r >= 9223372036854775808.0 ? (u64)a_entero(r - 9223372036854775808.0) + 0x8000000000000000ull : (u64)a_entero(r); break;
	case VT_R4: if (x > 3.402823466e38 || x < -3.402823466e38) return DISP_E_OVERFLOW; d->u.r4 = (float)x; break;
	case VT_R8: d->u.r8 = x; break;
	case VT_DATE: if (x < -657434.0 || x >= 2958466.0) return DISP_E_OVERFLOW; d->u.r8 = x; break;   /* del año 100 al 9999 */
	case VT_CY: if (x * 10000.0 < -9223372036854775808.0 || x * 10000.0 >= 9223372036854775808.0) return DISP_E_OVERFLOW;
		d->u.v64 = (u64)a_entero(redondea(x * 10000.0)); break;
	case VT_BOOL: d->u.i2 = x != 0 ? -1 : 0; break;
	default: return DISP_E_TYPEMISMATCH;
	}
	d->vt = (u16)vt;
	return S_OK;
}
#define VARIANT_LOCALBOOL 0x10
static HRESULT cambia(VARIANT_ *d, const VARIANT_ *s, u32 lc, u32 fl, u32 vt)
{
	double x;
	WCHAR t[64];
	int n = 0;
	(void)lc;
	if (vt == VT_EMPTY) { d->vt = VT_EMPTY; d->u.v64 = 0; return S_OK; }
	if (s->vt == VT_NULL || vt == VT_NULL) {
		if (s->vt == VT_NULL && vt == VT_NULL) { d->vt = VT_NULL; return S_OK; }
		return DISP_E_TYPEMISMATCH;
	}
	if (s->vt == VT_DISPATCH || s->vt == VT_UNKNOWN || vt == VT_DISPATCH || vt == VT_UNKNOWN || vt == VT_ERROR || s->vt == VT_ERROR)
		return DISP_E_TYPEMISMATCH;              /* (la propiedad de por defecto de un objeto: no se llama) */
	if (vt == VT_BSTR) {
		if (s->vt == VT_EMPTY) n = 0;
		else if (s->vt == VT_BOOL)
			n = pon_txt(t, 0, s->u.i2 ? (fl & VARIANT_LOCALBOOL ? "Verdadero" : "True") : (fl & VARIANT_LOCALBOOL ? "Falso" : "False"));
		else if (s->vt == VT_DATE)
			n = pon_fecha(t, 0, s->u.r8);
		else if (s->vt == VT_I8) {
			i64 v = (i64)s->u.v64;
			if (v < 0) { t[n++] = '-'; v = -v; }
			n = pon_num(t, n, (u64)v, 1);
		} else if (s->vt == VT_UI8)
			n = pon_num(t, 0, s->u.v64, 1);
		else if (como_double(s, &x)) {
			if (es_entera(s->vt)) {
				if (x < 0) { t[n++] = '-'; x = -x; }
				n = pon_num(t, n, (u64)a_entero(x), 1);
			} else
				n = pon_double(t, 0, s->vt == VT_R4 ? (double)(float)x : x);
		} else
			return DISP_E_TYPEMISMATCH;
		d->u.b = SysAllocStringLen(t, (u32)n);
		if (!d->u.b) return E_OUTOFMEMORY;
		d->vt = VT_BSTR;
		return S_OK;
	}
	if (s->vt == VT_BSTR) {
		const WCHAR *w = s->u.b ? s->u.b : (const WCHAR *)u"";
		if (vt == VT_BOOL) {
			static const char *const si[] = { "True", "Verdadero", "#TRUE#" }, *const no[] = { "False", "Falso", "#FALSE#" };
			u32 k, j;
			for (k = 0; k < 3; k++) {
				for (j = 0; si[k][j] && (w[j] | 32) == (si[k][j] | 32); j++) ;
				if (!si[k][j] && !w[j]) { d->vt = VT_BOOL; d->u.v64 = 0; d->u.i2 = -1; return S_OK; }
				for (j = 0; no[k][j] && (w[j] | 32) == (no[k][j] | 32); j++) ;
				if (!no[k][j] && !w[j]) { d->vt = VT_BOOL; d->u.v64 = 0; return S_OK; }
			}
		}
		if (vt == VT_DATE && lee_fecha(w, &x))
			return de_double(x, vt, d);
		if (!lee_double(w, &x))
			return DISP_E_TYPEMISMATCH;
		return de_double(x, vt, d);
	}
	if (!como_double(s, &x))
		return DISP_E_BADVARTYPE;
	if (s->vt == VT_I8 && (vt == VT_I8 || vt == VT_UI8)) {     /* (sin pasar por double: los 64 bits enteros) */
		if (vt == VT_UI8 && (i64)s->u.v64 < 0) return DISP_E_OVERFLOW;
		d->vt = (u16)vt; d->u.v64 = s->u.v64; return S_OK;
	}
	if (s->vt == VT_UI8 && vt == VT_I8) {
		if ((i64)s->u.v64 < 0) return DISP_E_OVERFLOW;
		d->vt = VT_I8; d->u.v64 = s->u.v64; return S_OK;
	}
	return de_double(x, vt, d);
}
API(HRESULT) VariantCopyInd(VARIANT_ *d, const VARIANT_ *s);
API(HRESULT) VariantChangeTypeEx(VARIANT_ *d, const VARIANT_ *s, u32 lc, u16 fl, u16 vt)
{
	VARIANT_ t, src;
	HRESULT h;
	if (!d || !s) return E_INVALIDARG;
	if (vt & (VT_BYREF | VT_ARRAY))
		return DISP_E_TYPEMISMATCH;
	if (vt > VT_UINT || vt == 15)
		return DISP_E_BADVARTYPE;
	/* lo de un VT_BYREF, primero, con su valor */
	src.vt = VT_EMPTY;
	h = VariantCopyInd(&src, s);
	if (h) return h;
	if (src.vt == VT_VARIANT || (src.vt & VT_ARRAY)) { VariantClear(&src); return DISP_E_TYPEMISMATCH; }
	t.vt = VT_EMPTY;
	t.r1 = t.r2 = t.r3 = 0;
	t.u.v64 = 0;
	if (src.vt == vt)
		h = (HRESULT)VariantCopy(&t, &src);
	else
		h = cambia(&t, &src, lc, fl, vt);
	VariantClear(&src);
	if (h) return h;
	h = (HRESULT)VariantClear(d);
	if (h) { VariantClear(&t); return h; }
	*d = t;
	return S_OK;
}
API(HRESULT) VariantChangeType(VARIANT_ *d, const VARIANT_ *s, u16 fl, u16 vt) { return VariantChangeTypeEx(d, s, 0x400, fl, vt); }
/* VariantCopyInd: como VariantCopy, pero de un VT_BYREF copia el valor */
API(HRESULT) VariantCopyInd(VARIANT_ *d, const VARIANT_ *s)
{
	VARIANT_ t;
	u32 base, n;
	HRESULT h = S_OK;
	if (!d || !s) return E_INVALIDARG;
	if (!(s->vt & VT_BYREF))
		return (HRESULT)VariantCopy(d, s);
	base = s->vt & ~VT_BYREF;
	t.vt = (u16)base;
	t.r1 = t.r2 = t.r3 = 0;
	t.u.v64 = 0;
	if (!s->u.p) return E_INVALIDARG;
	if (base == VT_VARIANT) {
		const VARIANT_ *v = s->u.p;
		if (v->vt == (VT_VARIANT | VT_BYREF)) return E_INVALIDARG;
		t.vt = VT_EMPTY;
		h = VariantCopyInd(&t, v);
	} else if (base & VT_ARRAY) {
		h = SafeArrayCopy(*(SAFEARRAY_ **)s->u.p, (SAFEARRAY_ **)&t.u.p);
	} else if (base == VT_BSTR) {
		BSTR b = *(BSTR *)s->u.p;
		t.u.b = b ? SysAllocStringLen(b, SysStringLen(b)) : 0;
		if (b && !t.u.b) h = E_OUTOFMEMORY;
	} else if (base == VT_UNKNOWN || base == VT_DISPATCH) {
		t.u.p = *(void **)s->u.p;
		com_toma(t.u.p);
	} else if ((n = tam_de_vt(base)) != 0 || base == VT_EMPTY || base == VT_NULL) {
		if (n == 16) return DISP_E_BADVARTYPE;     /* (VT_DECIMAL por referencia: no) */
		memcpy(&t.u, s->u.p, n);
	} else
		return DISP_E_BADVARTYPE;
	if (h) return h;
	if (d != s) {
		h = (HRESULT)VariantClear(d);
		if (h) { VariantClear(&t); return h; }
	}
	*d = t;
	return S_OK;
}
/* pequenas.c: VariantClear y VariantCopy con una matriz dentro */
u32 sa_variant_suelta(void *a) { return (u32)SafeArrayDestroy(a); }
u32 sa_variant_copia(void *a, void **r) { return (u32)SafeArrayCopy(a, (SAFEARRAY_ **)r); }

/* ===========================================================================
 *  (REPACK) Las cuentas con VARIANT (VarAdd, VarCmp...) y las conversiones
 *  de texto (VarI4FromStr...): las busca por GetProcAddress la unidad
 *  Variants de Delphi (el SETUP.EXE de Inno Setup y su Pascal Script). Los
 *  enteros, en 64 bits (I4 si cabe; si no, I8); con coma, en double (R8);
 *  CY con CY o enteros, CY; una fecha más o menos un número, fecha; dos
 *  textos que se suman, juntos; NULL con cualquiera, NULL.
 * =========================================================================== */
#define DISP_E_DIVBYZERO ((HRESULT)0x80020012)
enum { OP_SUMA, OP_RESTA, OP_POR, OP_ENTRE, OP_DIV, OP_MOD, OP_Y, OP_O, OP_XO };
/* el valor de un VARIANT (VT_BYREF quitado) para las cuentas: 1 entero, 2 double, 0 no vale */
static int valor_op(const VARIANT_ *v, VARIANT_ *t, i64 *e, double *x)
{
	t->vt = VT_EMPTY;
	if (VariantCopyInd(t, v))
		return 0;
	if (t->vt == VT_BSTR) {
		VARIANT_ r;
		r.vt = VT_EMPTY;
		if (cambia(&r, t, 0x400, 0, VT_R8))
			return 0;
		*x = r.u.r8;
		return 2;
	}
	if (t->vt == VT_I8 || t->vt == VT_UI8) {
		*e = (i64)t->u.v64;
		*x = (double)*e;
		return 1;
	}
	if (!como_double(t, x))
		return 0;
	if (t->vt == VT_EMPTY || t->vt == VT_BOOL || es_entera(t->vt)) {
		*e = a_entero(*x);
		return 1;
	}
	return 2;
}
static void pon_entero(VARIANT_ *r, i64 v)
{
	r->r1 = r->r2 = r->r3 = 0;
	r->u.v64 = 0;
	if (v >= -2147483647LL - 1 && v <= 2147483647LL) {
		r->vt = VT_I4;
		r->u.v32 = (u32)(i32)v;
	} else {
		r->vt = VT_I8;
		r->u.v64 = (u64)v;
	}
}
static HRESULT var_op(const VARIANT_ *a, const VARIANT_ *b, VARIANT_ *r, int op)
{
	VARIANT_ ta, tb;
	i64 ea = 0, eb = 0;
	double xa = 0, xb = 0;
	int ka, kb;
	u32 va, vb;
	HRESULT h = S_OK;
	if (!a || !b || !r)
		return E_INVALIDARG;
	va = (a->vt & VT_BYREF) ? a->vt & ~VT_BYREF : a->vt;
	vb = (b->vt & VT_BYREF) ? b->vt & ~VT_BYREF : b->vt;
	if (va == VT_NULL || vb == VT_NULL) {
		r->vt = VT_NULL;
		return S_OK;
	}
	/* dos textos que se suman: juntos */
	if (op == OP_SUMA && va == VT_BSTR && vb == VT_BSTR) {
		const WCHAR *x = (a->vt & VT_BYREF) ? *(BSTR *)a->u.p : a->u.b, *y = (b->vt & VT_BYREF) ? *(BSTR *)b->u.p : b->u.b;
		u32 lx = x ? SysStringLen((BSTR)x) : 0, ly = y ? SysStringLen((BSTR)y) : 0;
		BSTR n = SysAllocStringLen(0, lx + ly);
		if (!n)
			return E_OUTOFMEMORY;
		if (lx)
			memcpy(n, x, lx * 2);
		if (ly)
			memcpy(n + lx, y, ly * 2);
		r->vt = VT_BSTR;
		r->u.b = n;
		return S_OK;
	}
	ka = valor_op(a, &ta, &ea, &xa);
	kb = valor_op(b, &tb, &eb, &xb);
	VariantClear(&ta);
	VariantClear(&tb);
	if (!ka || !kb)
		return DISP_E_TYPEMISMATCH;
	if (op >= OP_DIV) {
		/* los de enteros: con los double redondeados */
		if (ka == 2) ea = a_entero(redondea(xa));
		if (kb == 2) eb = a_entero(redondea(xb));
		if ((op == OP_Y || op == OP_O || op == OP_XO) && va == VT_BOOL && vb == VT_BOOL) {
			i16 v = (i16)(op == OP_Y ? ea & eb : op == OP_O ? ea | eb : ea ^ eb);
			r->vt = VT_BOOL;
			r->u.v64 = 0;
			r->u.i2 = v ? -1 : 0;
			return S_OK;
		}
		if ((op == OP_DIV || op == OP_MOD) && eb == 0)
			return DISP_E_DIVBYZERO;
		/* (AUDITORÍA 0.8.26, [10]) INT64_MIN / -1 no cabe (en C, sin
		 * definir; en el 386, una excepción): entre -1, en u64 */
		if ((op == OP_DIV || op == OP_MOD) && eb == -1) {
			pon_entero(r, op == OP_MOD ? 0 : (i64)(0 - (u64)ea));
			return S_OK;
		}
		pon_entero(r, op == OP_DIV ? ea / eb : op == OP_MOD ? ea % eb : op == OP_Y ? ea & eb : op == OP_O ? ea | eb : ea ^ eb);
		return S_OK;
	}
	if (op == OP_ENTRE) {
		if (xb == 0)
			return DISP_E_DIVBYZERO;
		r->vt = VT_R8;
		r->u.r8 = xa / xb;
		return S_OK;
	}
	if (ka == 1 && kb == 1) {
		/* ((AUDITORÍA 0.8.26, [10]) en u64: si se pasa de 64 bits no es
		 * C sin definir; ese caso va en double, aquí debajo) */
		i64 v = (i64)(op == OP_SUMA ? (u64)ea + (u64)eb : op == OP_RESTA ? (u64)ea - (u64)eb : (u64)ea * (u64)eb);
		/* (si no cabe en 64 bits, en double) */
		double d = op == OP_SUMA ? xa + xb : op == OP_RESTA ? xa - xb : xa * xb;
		if (d > 9.2e18 || d < -9.2e18) {
			r->vt = VT_R8;
			r->u.r8 = d;
		} else
			pon_entero(r, v);
		return S_OK;
	}
	{
		double d = op == OP_SUMA ? xa + xb : op == OP_RESTA ? xa - xb : xa * xb;
		u32 vt = VT_R8;
		if ((va == VT_DATE) != (vb == VT_DATE) && op != OP_POR)
			vt = VT_DATE;                    /* fecha ± número */
		else if ((va == VT_CY || vb == VT_CY) && va != VT_R4 && va != VT_R8 && vb != VT_R4 && vb != VT_R8 && va != VT_BSTR && vb != VT_BSTR)
			vt = VT_CY;
		h = de_double(d, vt, r);
		if (h == DISP_E_OVERFLOW && vt != VT_R8)
			h = de_double(d, VT_R8, r);
	}
	return h;
}
API(HRESULT) VarAdd(const VARIANT_ *a, const VARIANT_ *b, VARIANT_ *r) { return var_op(a, b, r, OP_SUMA); }
API(HRESULT) VarSub(const VARIANT_ *a, const VARIANT_ *b, VARIANT_ *r) { return var_op(a, b, r, OP_RESTA); }
API(HRESULT) VarMul(const VARIANT_ *a, const VARIANT_ *b, VARIANT_ *r) { return var_op(a, b, r, OP_POR); }
API(HRESULT) VarDiv(const VARIANT_ *a, const VARIANT_ *b, VARIANT_ *r) { return var_op(a, b, r, OP_ENTRE); }
API(HRESULT) VarIdiv(const VARIANT_ *a, const VARIANT_ *b, VARIANT_ *r) { return var_op(a, b, r, OP_DIV); }
API(HRESULT) VarMod(const VARIANT_ *a, const VARIANT_ *b, VARIANT_ *r) { return var_op(a, b, r, OP_MOD); }
API(HRESULT) VarAnd(const VARIANT_ *a, const VARIANT_ *b, VARIANT_ *r) { return var_op(a, b, r, OP_Y); }
API(HRESULT) VarOr(const VARIANT_ *a, const VARIANT_ *b, VARIANT_ *r) { return var_op(a, b, r, OP_O); }
API(HRESULT) VarXor(const VARIANT_ *a, const VARIANT_ *b, VARIANT_ *r) { return var_op(a, b, r, OP_XO); }
static HRESULT var_uno(const VARIANT_ *a, VARIANT_ *r, int no)
{
	VARIANT_ t;
	i64 e = 0;
	double x = 0;
	int k;
	u32 va;
	if (!a || !r)
		return E_INVALIDARG;
	va = (a->vt & VT_BYREF) ? a->vt & ~VT_BYREF : a->vt;
	if (va == VT_NULL) {
		r->vt = VT_NULL;
		return S_OK;
	}
	k = valor_op(a, &t, &e, &x);
	VariantClear(&t);
	if (!k)
		return DISP_E_TYPEMISMATCH;
	if (no) {
		if (k == 2)
			e = a_entero(redondea(x));
		if (va == VT_BOOL) {
			r->vt = VT_BOOL;
			r->u.v64 = 0;
			r->u.i2 = e ? 0 : -1;
			return S_OK;
		}
		pon_entero(r, ~e);
		return S_OK;
	}
	if (va == VT_BOOL || k == 1) {
		i64 n;
		/* (AUDITORÍA 0.8.26, [10]) -INT64_MIN no cabe en 64 bits: en double */
		if (e == (i64)0x8000000000000000ull)
			return de_double(9223372036854775808.0, VT_R8, r);
		n = (i64)(0 - (u64)e);
		pon_entero(r, n);
		if (va == VT_I2 && n >= -32768 && n <= 32767) {
			r->vt = VT_I2;
			r->u.v64 = 0;
			r->u.i2 = (i16)n;
		}
		return S_OK;
	}
	return de_double(-x, va == VT_BSTR ? VT_R8 : va, r);
}
API(HRESULT) VarNeg(const VARIANT_ *a, VARIANT_ *r) { return var_uno(a, r, 0); }
API(HRESULT) VarNot(const VARIANT_ *a, VARIANT_ *r) { return var_uno(a, r, 1); }
/* VARCMP_LT 0, VARCMP_EQ 1, VARCMP_GT 2, VARCMP_NULL 3; con NORM_IGNORECASE (1), sin mayúsculas */
API(HRESULT) VarCmp(const VARIANT_ *a, const VARIANT_ *b, u32 lc, u32 fl)
{
	VARIANT_ ta, tb;
	i64 ea = 0, eb = 0;
	double xa = 0, xb = 0;
	int ka, kb;
	u32 va, vb;
	(void)lc;
	if (!a || !b)
		return E_INVALIDARG;
	va = (a->vt & VT_BYREF) ? a->vt & ~VT_BYREF : a->vt;
	vb = (b->vt & VT_BYREF) ? b->vt & ~VT_BYREF : b->vt;
	if (va == VT_NULL || vb == VT_NULL)
		return 3;
	if (va == VT_BSTR && vb == VT_BSTR) {
		const WCHAR *x = (a->vt & VT_BYREF) ? *(BSTR *)a->u.p : a->u.b, *y = (b->vt & VT_BYREF) ? *(BSTR *)b->u.p : b->u.b;
		u32 lx = x ? SysStringLen((BSTR)x) : 0, ly = y ? SysStringLen((BSTR)y) : 0, k;
		for (k = 0; k < lx && k < ly; k++) {
			u32 cx = x[k], cy = y[k];
			if (fl & 1) {
				cx = mayus(de_uni((u16)cx));
				cy = mayus(de_uni((u16)cy));
			}
			if (cx != cy)
				return cx < cy ? 0 : 2;
		}
		return lx == ly ? 1 : lx < ly ? 0 : 2;
	}
	/* un texto con un número: el texto es mayor (como Windows) */
	if (va == VT_BSTR)
		return 2;
	if (vb == VT_BSTR)
		return 0;
	ka = valor_op(a, &ta, &ea, &xa);
	kb = valor_op(b, &tb, &eb, &xb);
	VariantClear(&ta);
	VariantClear(&tb);
	if (!ka || !kb)
		return DISP_E_TYPEMISMATCH;
	if (ka == 1 && kb == 1)
		return ea < eb ? 0 : ea == eb ? 1 : 2;
	return xa < xb ? 0 : xa == xb ? 1 : 2;
}
/* de un texto: como VariantChangeTypeEx de un VT_BSTR */
static HRESULT de_texto(const WCHAR *s, u32 lc, u32 fl, u32 vt, VARIANT_ *r)
{
	VARIANT_ v;
	if (!s || !r)
		return E_INVALIDARG;
	v.vt = VT_BSTR;
	v.r1 = v.r2 = v.r3 = 0;
	v.u.b = (BSTR)s;
	r->vt = VT_EMPTY;
	r->u.v64 = 0;
	return cambia(r, &v, lc, fl, vt);
}
API(HRESULT) VarI4FromStr(const WCHAR *s, u32 lc, u32 fl, i32 *o) { VARIANT_ r; HRESULT h; if (!o) return E_INVALIDARG; h = de_texto(s, lc, fl, VT_I4, &r); if (!h) *o = (i32)r.u.v32; return h; }
API(HRESULT) VarR4FromStr(const WCHAR *s, u32 lc, u32 fl, float *o) { VARIANT_ r; HRESULT h; if (!o) return E_INVALIDARG; h = de_texto(s, lc, fl, VT_R4, &r); if (!h) *o = r.u.r4; return h; }
API(HRESULT) VarR8FromStr(const WCHAR *s, u32 lc, u32 fl, double *o) { VARIANT_ r; HRESULT h; if (!o) return E_INVALIDARG; h = de_texto(s, lc, fl, VT_R8, &r); if (!h) *o = r.u.r8; return h; }
API(HRESULT) VarDateFromStr(const WCHAR *s, u32 lc, u32 fl, double *o) { VARIANT_ r; HRESULT h; if (!o) return E_INVALIDARG; h = de_texto(s, lc, fl, VT_DATE, &r); if (!h) *o = r.u.r8; return h; }
API(HRESULT) VarCyFromStr(const WCHAR *s, u32 lc, u32 fl, u64 *o) { VARIANT_ r; HRESULT h; if (!o) return E_INVALIDARG; h = de_texto(s, lc, fl, VT_CY, &r); if (!h) *o = r.u.v64; return h; }
API(HRESULT) VarBoolFromStr(const WCHAR *s, u32 lc, u32 fl, i16 *o) { VARIANT_ r; HRESULT h; if (!o) return E_INVALIDARG; h = de_texto(s, lc, fl, VT_BOOL, &r); if (!h) *o = r.u.i2; return h; }
/* a texto: como VariantChangeTypeEx a VT_BSTR */
static HRESULT a_texto(VARIANT_ *v, u32 lc, u32 fl, BSTR *o)
{
	VARIANT_ r;
	HRESULT h;
	if (!o)
		return E_INVALIDARG;
	v->r1 = v->r2 = v->r3 = 0;
	r.vt = VT_EMPTY;
	h = cambia(&r, v, lc, fl, VT_BSTR);
	if (!h)
		*o = r.u.b;
	return h;
}
API(HRESULT) VarBstrFromCy(u64 cy, u32 lc, u32 fl, BSTR *o) { VARIANT_ v; v.vt = VT_CY; v.u.v64 = cy; return a_texto(&v, lc, fl, o); }
API(HRESULT) VarBstrFromDate(double f, u32 lc, u32 fl, BSTR *o) { VARIANT_ v; v.vt = VT_DATE; v.u.r8 = f; return a_texto(&v, lc, fl, o); }
API(HRESULT) VarBstrFromBool(i16 b, u32 lc, u32 fl, BSTR *o) { VARIANT_ v; v.vt = VT_BOOL; v.u.v64 = 0; v.u.i2 = b; return a_texto(&v, lc, fl, o); }

/* ===========================================================================
 *  Los errores de COM: CreateErrorInfo (un objeto con ICreateErrorInfo e
 *  IErrorInfo) y el de cada hilo (SetErrorInfo, GetErrorInfo)
 * ========================================================================= */
static const GUID_ IID_IUnknown_ = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID_ IID_IErrorInfo_ = { 0x1CF2B120, 0x547D, 0x101B, { 0x8E, 0x65, 0x08, 0x00, 0x2B, 0x2B, 0xD1, 0x19 } };
static const GUID_ IID_ICreateErrorInfo_ = { 0x22F03340, 0x547D, 0x101B, { 0x8E, 0x65, 0x08, 0x00, 0x2B, 0x2B, 0xD1, 0x19 } };
typedef struct {
	const void *vt_e, *vt_c;          /* IErrorInfo, ICreateErrorInfo */
	u32 refs;
	GUID_ guid;
	BSTR fuente, texto, ayuda;
	u32 contexto;
} ErrInfo;
#define EI_E(p) ((ErrInfo *)(p))
#define EI_C(p) ((ErrInfo *)((u8 *)(p) - 4))
static HRESULT ei_qi(ErrInfo *e, const GUID_ *i, void **p)
{
	if (!p) return E_POINTER;
	if (igual_guid(i, &IID_IUnknown_) || igual_guid(i, &IID_IErrorInfo_)) *p = &e->vt_e;
	else if (igual_guid(i, &IID_ICreateErrorInfo_)) *p = &e->vt_c;
	else { *p = 0; return E_NOINTERFACE; }
	e->refs++;
	return S_OK;
}
static u32 ei_suelta(ErrInfo *e)
{
	if (--e->refs) return e->refs;
	SysFreeString(e->fuente);
	SysFreeString(e->texto);
	SysFreeString(e->ayuda);
	m_soltar(e);
	return 0;
}
static HRESULT bstr_de(BSTR s, BSTR *r)
{
	if (!r) return E_INVALIDARG;
	*r = s ? SysAllocStringLen(s, SysStringLen(s)) : 0;
	return s && !*r ? E_OUTOFMEMORY : S_OK;
}
static HRESULT WINAPI ee_qi(void *o, const GUID_ *i, void **p) { return ei_qi(EI_E(o), i, p); }
static u32 WINAPI ee_ref(void *o) { return ++EI_E(o)->refs; }
static u32 WINAPI ee_rel(void *o) { return ei_suelta(EI_E(o)); }
static HRESULT WINAPI ee_guid(void *o, GUID_ *g) { if (!g) return E_INVALIDARG; *g = EI_E(o)->guid; return S_OK; }
static HRESULT WINAPI ee_fuente(void *o, BSTR *r) { return bstr_de(EI_E(o)->fuente, r); }
static HRESULT WINAPI ee_texto(void *o, BSTR *r) { return bstr_de(EI_E(o)->texto, r); }
static HRESULT WINAPI ee_ayuda(void *o, BSTR *r) { return bstr_de(EI_E(o)->ayuda, r); }
static HRESULT WINAPI ee_contexto(void *o, u32 *r) { if (!r) return E_INVALIDARG; *r = EI_E(o)->contexto; return S_OK; }
static void *const vt_ee[] = { ee_qi, ee_ref, ee_rel, ee_guid, ee_fuente, ee_texto, ee_ayuda, ee_contexto };
static HRESULT WINAPI ec_qi(void *o, const GUID_ *i, void **p) { return ei_qi(EI_C(o), i, p); }
static u32 WINAPI ec_ref(void *o) { return ++EI_C(o)->refs; }
static u32 WINAPI ec_rel(void *o) { return ei_suelta(EI_C(o)); }
static HRESULT pon_bstr(BSTR *d, const WCHAR *s)
{
	BSTR n = s ? SysAllocString(s) : 0;
	if (s && !n) return E_OUTOFMEMORY;
	SysFreeString(*d);
	*d = n;
	return S_OK;
}
static HRESULT WINAPI ec_guid(void *o, const GUID_ *g) { if (!g) return E_INVALIDARG; EI_C(o)->guid = *g; return S_OK; }
static HRESULT WINAPI ec_fuente(void *o, const WCHAR *s) { return pon_bstr(&EI_C(o)->fuente, s); }
static HRESULT WINAPI ec_texto(void *o, const WCHAR *s) { return pon_bstr(&EI_C(o)->texto, s); }
static HRESULT WINAPI ec_ayuda(void *o, const WCHAR *s) { return pon_bstr(&EI_C(o)->ayuda, s); }
static HRESULT WINAPI ec_contexto(void *o, u32 c) { EI_C(o)->contexto = c; return S_OK; }
static void *const vt_ec[] = { ec_qi, ec_ref, ec_rel, ec_guid, ec_fuente, ec_texto, ec_ayuda, ec_contexto };
API(HRESULT) CreateErrorInfo(void **r)
{
	ErrInfo *e;
	if (!r) return E_INVALIDARG;
	*r = 0;
	e = m_cero(sizeof *e);
	if (!e) return E_OUTOFMEMORY;
	e->vt_e = vt_ee;
	e->vt_c = vt_ec;
	e->refs = 1;
	*r = &e->vt_c;
	return S_OK;
}
/* el de cada hilo (por su número) */
#define MAX_HILOS_ERR 32
static struct { u32 hilo; void *ei; } errores[MAX_HILOS_ERR];
API(HRESULT) SetErrorInfo(u32 r, void *ei)
{
	u32 h = GetCurrentThreadId(), k, libre = MAX_HILOS_ERR;
	if (r) return E_INVALIDARG;
	for (k = 0; k < MAX_HILOS_ERR; k++) {
		if (errores[k].ei && errores[k].hilo == h) {
			com_suelta(errores[k].ei);
			errores[k].ei = 0;
		}
		if (!errores[k].ei && libre == MAX_HILOS_ERR) libre = k;
	}
	if (!ei) return S_OK;
	if (libre == MAX_HILOS_ERR) return E_OUTOFMEMORY;
	com_toma(ei);
	errores[libre].hilo = h;
	errores[libre].ei = ei;
	return S_OK;
}
/* se lo lleva quien lo pide (y se olvida: GetErrorInfo otra vez, S_FALSE) */
API(HRESULT) GetErrorInfo(u32 r, void **ei)
{
	u32 h = GetCurrentThreadId(), k;
	if (!ei) return E_INVALIDARG;
	*ei = 0;
	if (r) return E_INVALIDARG;
	for (k = 0; k < MAX_HILOS_ERR; k++)
		if (errores[k].ei && errores[k].hilo == h) {
			*ei = errores[k].ei;
			errores[k].ei = 0;
			return S_OK;
		}
	return S_FALSE;
}

/* ===========================================================================
 *  La tabla de objetos activos (los programas que se anuncian para que otros
 *  los usen: Word.Application...): de este proceso
 * ========================================================================= */
#define MAX_ACTIVOS 16
static struct { GUID_ clsid; void *o; int fuerte, usado; } activos[MAX_ACTIVOS];
API(HRESULT) RegisterActiveObject(void *o, const GUID_ *c, u32 fl, u32 *reg)
{
	u32 k;
	if (!o || !c || !reg) return E_INVALIDARG;
	for (k = 0; k < MAX_ACTIVOS; k++)
		if (!activos[k].usado) {
			activos[k].usado = 1;
			activos[k].clsid = *c;
			activos[k].o = o;
			activos[k].fuerte = !(fl & 1);       /* ACTIVEOBJECT_WEAK */
			if (activos[k].fuerte) com_toma(o);
			*reg = k + 1;
			return S_OK;
		}
	return E_OUTOFMEMORY;
}
API(HRESULT) RevokeActiveObject(u32 reg, void *r)
{
	(void)r;
	if (!reg || reg > MAX_ACTIVOS || !activos[reg - 1].usado) return E_INVALIDARG;
	activos[reg - 1].usado = 0;
	if (activos[reg - 1].fuerte) com_suelta(activos[reg - 1].o);
	return S_OK;
}
API(HRESULT) GetActiveObject(const GUID_ *c, void *r, void **p)
{
	u32 k;
	(void)r;
	if (!p) return E_INVALIDARG;
	*p = 0;
	if (!c) return E_INVALIDARG;
	for (k = 0; k < MAX_ACTIVOS; k++)
		if (activos[k].usado && igual_guid(&activos[k].clsid, c)) {
			typedef HRESULT (WINAPI *QI)(void *, const GUID_ *, void **);
			return ((QI)(((void **)*(void **)activos[k].o)[0]))(activos[k].o, &IID_IUnknown_, p);
		}
	return MK_E_UNAVAILABLE;
}

/* ===========================================================================
 *  Las bibliotecas de tipos. No hay lector: LoadTypeLib no puede
 *  (TYPE_E_CANTLOADLIBRARY, lo que da Windows cuando no puede cargar una,
 *  también si no está). RegisterTypeLib apunta en HKCR\TypeLib la que le
 *  den hecha (por su GetLibAttr y GetDocumentation)
 * ========================================================================= */
API(HRESULT) LoadTypeLibEx(const WCHAR *f, u32 reg, void **r)
{
	char b[300];
	(void)reg;
	if (!r) return E_INVALIDARG;
	*r = 0;
	if (!f) return E_INVALIDARG;
	de_w(b, f, sizeof b);
	traza("LoadTypeLib(%s): %s; no hay lector de bibliotecas de tipos", b, GetFileAttributesW(f) == 0xFFFFFFFFu ? "no está" : "está");
	return TYPE_E_CANTLOADLIBRARY;
}
API(HRESULT) LoadTypeLib(const WCHAR *f, void **r) { return LoadTypeLibEx(f, 0 /* REGKIND_DEFAULT */, r); }
static void clave_tlb(char *d, u32 cabe, const GUID_ *g, u32 ma, u32 mi)
{
	fmt(d, cabe, "TypeLib\\{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}\\%x.%x", g->d1, g->d2, g->d3, g->d4[0], g->d4[1],
	    g->d4[2], g->d4[3], g->d4[4], g->d4[5], g->d4[6], g->d4[7], ma, mi);
}
API(HRESULT) QueryPathOfRegTypeLib(const GUID_ *g, u16 ma, u16 mi, u32 lc, BSTR *r)
{
	char c[160], v[300];
	WCHAR w[300];
	HKEY k;
	u32 t = 0, n = sizeof v;
	(void)lc;
	if (!g || !r) return E_INVALIDARG;
	*r = 0;
	clave_tlb(c, sizeof c, g, ma, mi);
	strcat(c, "\\0\\win32");
	if (RegOpenKeyExA(HKCR, c, 0, 0x20019, &k)) return TYPE_E_LIBNOTREGISTERED;
	if (RegQueryValueExA(k, 0, 0, &t, (u8 *)v, &n) || (t != 1 && t != 2)) { RegCloseKey(k); return TYPE_E_LIBNOTREGISTERED; }
	RegCloseKey(k);
	v[sizeof v - 1] = 0;
	a_w(w, v, 300);
	*r = SysAllocString(w);
	return *r ? S_OK : E_OUTOFMEMORY;
}
API(HRESULT) LoadRegTypeLib(const GUID_ *g, u16 ma, u16 mi, u32 lc, void **r)
{
	BSTR p = 0;
	HRESULT h;
	if (!r) return E_INVALIDARG;
	*r = 0;
	h = QueryPathOfRegTypeLib(g, ma, mi, lc, &p);
	if (h) return h;
	h = LoadTypeLib(p, r);
	SysFreeString(p);
	return h;
}
/* TLIBATTR: guid, lcid, syskind, mayor, menor, banderas */
typedef struct { GUID_ guid; u32 lcid, sys; u16 ma, mi, fl; } TLIBATTR_;
API(HRESULT) RegisterTypeLib(void *tl, const WCHAR *ruta, const WCHAR *ayuda)
{
	typedef HRESULT (WINAPI *ATTR)(void *, TLIBATTR_ **);
	typedef void (WINAPI *SUELTA)(void *, TLIBATTR_ *);
	typedef HRESULT (WINAPI *DOC)(void *, i32, BSTR *, BSTR *, u32 *, BSTR *);
	TLIBATTR_ *a = 0;
	BSTR nombre = 0;
	char c[160], v[300];
	HKEY k;
	HRESULT h = S_OK;
	if (!tl || !ruta) return E_INVALIDARG;
	if (((ATTR)(((void **)*(void **)tl)[7]))(tl, &a) || !a) return TYPE_E_REGISTRYACCESS;
	clave_tlb(c, sizeof c, &a->guid, a->ma, a->mi);
	((DOC)(((void **)*(void **)tl)[9]))(tl, -1, &nombre, 0, 0, 0);
	if (RegCreateKeyExA(HKCR, c, 0, 0, 0, 0xF003F, 0, &k, 0)) h = TYPE_E_REGISTRYACCESS;
	else {
		v[0] = 0;
		if (nombre) de_w(v, nombre, sizeof v);
		RegSetValueExA(k, 0, 0, 1, (const u8 *)v, strlen(v) + 1);
		fmt(v, sizeof v, "%u", a->fl);
		{ HKEY f; if (!RegCreateKeyExA(k, "FLAGS", 0, 0, 0, 0xF003F, 0, &f, 0)) { RegSetValueExA(f, 0, 0, 1, (const u8 *)v, strlen(v) + 1); RegCloseKey(f); } }
		if (ayuda) {
			HKEY f;
			de_w(v, ayuda, sizeof v);
			if (!RegCreateKeyExA(k, "HELPDIR", 0, 0, 0, 0xF003F, 0, &f, 0)) { RegSetValueExA(f, 0, 0, 1, (const u8 *)v, strlen(v) + 1); RegCloseKey(f); }
		}
		{
			HKEY f;
			fmt(c, sizeof c, "%x\\win32", a->lcid);
			de_w(v, ruta, sizeof v);
			if (RegCreateKeyExA(k, c, 0, 0, 0, 0xF003F, 0, &f, 0)) h = TYPE_E_REGISTRYACCESS;
			else { RegSetValueExA(f, 0, 0, 1, (const u8 *)v, strlen(v) + 1); RegCloseKey(f); }
		}
		RegCloseKey(k);
	}
	SysFreeString(nombre);
	((SUELTA)(((void **)*(void **)tl)[12]))(tl, a);
	return h;
}
API(HRESULT) UnRegisterTypeLib(const GUID_ *g, u16 ma, u16 mi, u32 lc, u32 sys)
{
	char c[160];
	HKEY k;
	(void)lc; (void)sys;
	if (!g) return E_INVALIDARG;
	clave_tlb(c, sizeof c, g, ma, mi);
	if (RegOpenKeyExA(HKCR, c, 0, 0x20019, &k)) return TYPE_E_LIBNOTREGISTERED;
	RegCloseKey(k);
	return SHDeleteKeyA(HKCR, c) ? TYPE_E_REGISTRYACCESS : S_OK;
}
