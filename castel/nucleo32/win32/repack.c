/* repack.c - WIN32.BIN (REPACK): lo que piden los instaladores «repack»
 * (Inno Setup con ISDone.dll, unarc.dll de FreeArc y los códecs cls-*.dll)
 * y el compilador de Inno Setup (ISCC.EXE y su ISPP.DLL): KERNEL32 (mover y
 * llenar memoria como RtlMoveMemory, las versiones Unicode de lo que ya
 * había, recorrer los recursos de un módulo, el tamaño de trabajo del
 * proceso), NTDLL (NtQueryInformationFile y NtQuerySystemInformation, con
 * lo que de verdad sabe WIN32.BIN) y USER32 (las ventanas de una «estación»).
 * Hecho con la documentación pública de Win32 y del formato PE/COFF (sala
 * limpia: Wine y ReactOS, solo de referencia para el comportamiento).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#include "k32.h"
#define API(t) t WINAPI

void pon_error(u32 e);
void ruta_entera(const char *r, char *d, u32 cabe);
u32 WINAPI SearchPathA(const char *ruta, const char *n, const char *ext, u32 cabe, char *d, char **parte);
u32 WINAPI GetTempFileNameA(const char *ruta, const char *pre, u32 u, char *d);
u32 WINAPI ExpandEnvironmentStringsA(const char *s, char *d, u32 cabe);
u32 WINAPI GetConsoleTitleA(char *d, u32 n);
BOOL WINAPI SetConsoleTitleA(const char *t);
void WINAPI GetSystemInfo(void *s);
BOOL WINAPI DosDateTimeToFileTime(u16 fe, u16 ho, void *f);
const char *obj_ruta_de(HANDLE h);        /* kernel32.c: la ruta con la que se abrió un archivo */

/* ---------------------------------------------------------------------------
 *  La memoria, como las de NTDLL que KERNEL32 reenvía (RtlMoveMemory...):
 *  las importan los programas de Delphi (MoveMemory, FillChar de Windows.pas)
 * ------------------------------------------------------------------------- */
API(void) RtlMoveMemory(void *d, const void *s, u32 n) { memmove(d, s, n); }
API(void) RtlFillMemory(void *d, u32 n, u8 c) { memset(d, c, n); }
API(void) RtlZeroMemory(void *d, u32 n) { memset(d, 0, n); }

/* ---------------------------------------------------------------------------
 *  Las versiones Unicode de lo que ya había
 * ------------------------------------------------------------------------- */
/* (ISCC: ISPP.DLL busca así sus #include) */
API(u32) SearchPathW(const WCHAR *ruta, const WCHAR *n, const WCHAR *ext, u32 cabe, WCHAR *d, WCHAR **parte)
{
	char r[300], a[300], e[16], b[300], *p = 0;
	u32 l;
	if (!n) {
		pon_error(87);
		return 0;
	}
	if (ruta)
		de_w(r, ruta, sizeof r);
	de_w(a, n, sizeof a);
	if (ext)
		de_w(e, ext, sizeof e);
	l = SearchPathA(ruta ? r : 0, a, ext ? e : 0, sizeof b, b, &p);
	if (!l || l >= sizeof b)
		return l;
	if (cabe <= l)
		return l + 1;               /* (lo que hace falta, con el 0) */
	a_w(d, b, cabe);
	if (parte)
		*parte = p ? d + (p - b) : 0;
	return l;
}
API(u32) GetTempFileNameW(const WCHAR *ruta, const WCHAR *pre, u32 u, WCHAR *d)
{
	char r[300], p[8], b[300];
	u32 v;
	if (!ruta || !d) {
		pon_error(87);
		return 0;
	}
	de_w(r, ruta, sizeof r);
	if (pre)
		de_w(p, pre, sizeof p);
	b[0] = 0;
	v = GetTempFileNameA(r, pre ? p : 0, u, b);
	if (b[0])
		a_w(d, b, 260);
	return v;
}
API(u32) ExpandEnvironmentStringsW(const WCHAR *s, WCHAR *d, u32 cabe)
{
	char a[1024], b[2048];
	u32 r;
	if (!s) {
		pon_error(87);
		return 0;
	}
	de_w(a, s, sizeof a);
	r = ExpandEnvironmentStringsA(a, b, sizeof b);
	if (!r || r > sizeof b)
		return r;
	/* (de la 1252 a UTF-16, letra a letra: los mismos caracteres) */
	if (d && cabe >= r)
		a_w(d, b, cabe);
	return r;
}
static WCHAR titulo_w[128];
API(u32) GetConsoleTitleW(WCHAR *d, u32 n)
{
	char b[128];
	if (!d || !n) {
		pon_error(87);
		return 0;
	}
	if (titulo_w[0]) {
		u32 k;
		for (k = 0; titulo_w[k] && k + 1 < n; k++)
			d[k] = titulo_w[k];
		d[k] = 0;
		return k;
	}
	GetConsoleTitleA(b, sizeof b);
	a_w(d, b, n);
	for (n = 0; d[n]; n++)
		;
	return n;
}
API(BOOL) SetConsoleTitleW(const WCHAR *t)
{
	u32 k;
	char b[128];
	for (k = 0; t && t[k] && k + 1 < sizeof titulo_w / 2; k++)
		titulo_w[k] = t[k];
	titulo_w[k] = 0;
	de_w(b, t, sizeof b);
	return SetConsoleTitleA(b);
}

/* ---------------------------------------------------------------------------
 *  El proceso
 * ------------------------------------------------------------------------- */
/* (unarc.dll mira cuánta memoria puede tener) Los de Windows por omisión:
 * 200 K y 1380 K (no se cambian: aquí la memoria no se recorta) */
static u32 ws_min = 204800, ws_max = 1413120;
API(BOOL) GetProcessWorkingSetSize(HANDLE p, u32 *mn, u32 *mx)
{
	(void)p;
	if (!mn || !mx) {
		pon_error(998);           /* ERROR_NOACCESS */
		return FALSE;
	}
	*mn = ws_min;
	*mx = ws_max;
	return TRUE;
}
API(BOOL) GetProcessWorkingSetSizeEx(HANDLE p, u32 *mn, u32 *mx, u32 *fl)
{
	if (fl)
		*fl = 0;
	return GetProcessWorkingSetSize(p, mn, mx);
}
API(BOOL) SetProcessWorkingSetSize(HANDLE p, u32 mn, u32 mx)
{
	(void)p;
	if (mn == 0xFFFFFFFF && mx == 0xFFFFFFFF)
		return TRUE;             /* (recortar: nada que recortar) */
	if (mn > mx) {
		pon_error(87);
		return FALSE;
	}
	ws_min = mn;
	ws_max = mx;
	return TRUE;
}
/* (el SetupLdr de Inno Setup: el orden de búsqueda seguro) */
API(BOOL) SetSearchPathMode(u32 f)
{
	u32 m = f & ~0x8000u;          /* BASE_SEARCH_PATH_PERMANENT */
	if (m != 1 && m != 0x10000) {  /* ENABLE_SAFE_SEARCHMODE, DISABLE_SAFE_SEARCHMODE */
		pon_error(87);
		return FALSE;
	}
	return TRUE;
}
/* en un sistema de 32 bits, la misma que GetSystemInfo */
API(void) GetNativeSystemInfo(void *s) { GetSystemInfo(s); }

/* ---------------------------------------------------------------------------
 *  Los recursos: buscarlos por idioma y recorrerlos (la sección .rsrc del
 *  formato PE: directorios de 16 octetos con sus entradas de 8 detrás, las
 *  de nombre primero; un nombre, u16 largo y sus letras UTF-16)
 * ------------------------------------------------------------------------- */
typedef BOOL (WINAPI *ENUM_TIPO)(HMODULE, void *, i32);
typedef BOOL (WINAPI *ENUM_NOMBRE)(HMODULE, const void *, void *, i32);
typedef BOOL (WINAPI *ENUM_IDIOMA)(HMODULE, const void *, const void *, u16, i32);

static Modulo *mod_rsrc(HMODULE h)
{
	Modulo *m = mod_de(h);
	if (!m) {
		pon_error(6);
		return 0;
	}
	if (!m->rsrc || m->rsrc_tam < 16) {
		pon_error(1812);          /* ERROR_RESOURCE_DATA_NOT_FOUND */
		return 0;
	}
	return m;
}
/* (AUDITORÍA 0.8.26, [2]) Todo lo que se lee de la sección, dentro de ella:
 * antes se recorría sin mirar m->rsrc_tam (un directorio que dice 1000
 * entradas en 32 octetos, un nombre o un directorio con el desplazamiento
 * fuera, una ficha de datos que apunta a 2 GB más allá). Todo va por
 * desplazamientos desde el principio de .rsrc y se mide antes de leer.
 * ¿caben «n» octetos desde «off»? */
static int rs_cabe(const Modulo *m, u32 off, u32 n)
{
	return off <= m->rsrc_tam && n <= m->rsrc_tam - off;
}
/* el directorio de «off»: cuántas entradas tiene (en *nn, las de nombre);
 * 0 si él o sus entradas no caben en la sección */
static u32 rs_dir(const Modulo *m, u32 off, u32 *nn)
{
	u32 t;
	if (!rs_cabe(m, off, 16))
		return 0;
	t = (u32)*(u16 *)(m->rsrc + off + 12) + *(u16 *)(m->rsrc + off + 14);
	if (!rs_cabe(m, off + 16, t * 8))
		return 0;
	if (nn)
		*nn = *(u16 *)(m->rsrc + off + 12);
	return t;
}
/* el nombre de la entrada «e» (u16 largo y sus letras), o 0 si no cabe */
static const u16 *rs_nombre(const Modulo *m, u32 e)
{
	u32 off = e & 0x7FFFFFFF;
	if (!rs_cabe(m, off, 2) || !rs_cabe(m, off, 2 + 2u * *(u16 *)(m->rsrc + off)))
		return 0;
	return (const u16 *)(m->rsrc + off);
}
/* la ficha de datos de «off» (RVA, tamaño, página de códigos, 0): su
 * dirección si cabe en la sección y lo que dice está dentro de la imagen */
static u32 rs_ficha(const Modulo *m, u32 off)
{
	u32 f, rva, t;
	if ((off & 0x80000000) || !rs_cabe(m, off, 16))
		return 0;
	f = m->rsrc + off;
	rva = *(u32 *)f;
	t = *(u32 *)(f + 4);
	if (rva > m->tam || t > m->tam - rva)
		return 0;
	return f;
}
/* ¿es «n» (número si < 0x10000; si no, texto UTF-16 o de la 1252) el nombre de la entrada «e»? */
static int casa(const Modulo *m, u32 e, const void *n, int ancho)
{
	const u16 *s;
	u32 k;
	if ((u32)n < 0x10000)
		return !(e & 0x80000000) && (e & 0xFFFF) == (u32)n;
	if (!(e & 0x80000000) || !(s = rs_nombre(m, e)))
		return 0;
	if (ancho) {
		const WCHAR *w = n;
		for (k = 0; k < s[0]; k++)
			if (!w[k] || mayus(de_uni(w[k])) != mayus(de_uni(s[1 + k])))
				return 0;
		return !w[k];
	} else {
		const char *a = n;
		for (k = 0; k < s[0]; k++)
			if (!a[k] || mayus((u8)a[k]) != mayus(de_uni(s[1 + k])))
				return 0;
		return !a[k];
	}
}
/* «#123» (como en Windows) es el número 123 */
static const void *nombre_o_numero(const void *n, int ancho)
{
	u32 v = 0, k;
	if ((u32)n < 0x10000)
		return n;
	if (ancho ? ((const WCHAR *)n)[0] != '#' : ((const char *)n)[0] != '#')
		return n;
	for (k = 1;; k++) {
		u32 c = ancho ? ((const WCHAR *)n)[k] : (u8)((const char *)n)[k];
		if (c < '0' || c > '9')
			break;
		v = v * 10 + (c - '0');
	}
	return (const void *)(v & 0xFFFF);
}
/* la entrada del directorio de «off» que se llama «n»: su valor (0 si no está) */
static u32 entrada(const Modulo *m, u32 off, const void *n, int ancho)
{
	u32 t = rs_dir(m, off, 0), k, *e = (u32 *)(m->rsrc + off + 16);
	n = nombre_o_numero(n, ancho);
	for (k = 0; k < t; k++)
		if (casa(m, e[k * 2], n, ancho))
			return e[k * 2 + 1];
	return 0;
}
/* (0.8.28) el recurso (tipo, nombre, idioma) de «m»: su ficha de datos, o 0
 * con *error (1813, 1814 o 1815). Idioma 0: el que haya (el primero). Lo
 * usan también FindResource, LoadString, LoadIcon... (kernel32.c) */
u32 rs_busca_ficha(Modulo *m, const void *tipo, const void *nombre, u16 idioma, int ancho, u32 *error)
{
	u32 e, d, k, t, *en, primero = 0, f;
	*error = 1812;
	if (!m || !m->rsrc)
		return 0;
	e = entrada(m, 0, tipo, ancho);
	if (!(e & 0x80000000)) {
		*error = 1813;            /* ERROR_RESOURCE_TYPE_NOT_FOUND */
		return 0;
	}
	e = entrada(m, e & 0x7FFFFFFF, nombre, ancho);
	if (!(e & 0x80000000)) {
		*error = 1814;            /* ERROR_RESOURCE_NAME_NOT_FOUND */
		return 0;
	}
	d = e & 0x7FFFFFFF;
	t = rs_dir(m, d, 0);
	en = (u32 *)(m->rsrc + d + 16);
	for (k = 0; k < t; k++) {
		if (!(f = rs_ficha(m, en[k * 2 + 1])))
			continue;
		if (!primero)
			primero = f;
		if ((en[k * 2] & 0xFFFF) == idioma)
			return f;
	}
	/* sin ese idioma: el neutro (0) lo busca en cualquiera, como Windows;
	 * uno concreto que no está, ERROR_RESOURCE_LANG_NOT_FOUND */
	if (idioma == 0 && primero)
		return primero;
	*error = 1815;
	return 0;
}
static HRSRC busca_idioma(HMODULE h, const void *tipo, const void *nombre, u16 idioma, int ancho)
{
	Modulo *m = mod_rsrc(h);
	u32 error, f;
	if (!m)
		return 0;
	f = rs_busca_ficha(m, tipo, nombre, idioma, ancho, &error);
	if (!f)
		pon_error(error);
	return (HRSRC)f;
}
API(HRSRC) FindResourceExW(HMODULE h, const WCHAR *tipo, const WCHAR *nombre, u16 idioma) { return busca_idioma(h, tipo, nombre, idioma, 1); }

/* el nombre de la entrada «e» para dárselo al que enumera: un número
 * (MAKEINTRESOURCE) o el texto, en «b» (UTF-16 o la 1252; vacío si su
 * nombre se sale de la sección) */
static void *nombre_de(const Modulo *m, u32 e, void *b, u32 cabe, int ancho)
{
	const u16 *s;
	u32 k = 0;
	if (!(e & 0x80000000))
		return (void *)(e & 0xFFFF);
	s = rs_nombre(m, e);
	for (; s && k < s[0] && k + 1 < cabe; k++) {
		if (ancho)
			((WCHAR *)b)[k] = s[1 + k];
		else
			((char *)b)[k] = de_uni(s[1 + k]);
	}
	if (ancho)
		((WCHAR *)b)[k] = 0;
	else
		((char *)b)[k] = 0;
	return b;
}
static BOOL enum_tipos(HMODULE h, ENUM_TIPO f, i32 lp, int ancho)
{
	Modulo *m = mod_rsrc(h);
	u32 *e, k, t;
	WCHAR b[128];
	if (!m || !f) {
		if (!f)
			pon_error(87);
		return FALSE;
	}
	t = rs_dir(m, 0, 0);
	e = (u32 *)(m->rsrc + 16);
	for (k = 0; k < t; k++)
		if (!f(h ? h : (HMODULE)m->base, nombre_de(m, e[k * 2], b, 128, ancho), lp))
			return FALSE;
	return TRUE;
}
static BOOL enum_nombres(HMODULE h, const void *tipo, ENUM_NOMBRE f, i32 lp, int ancho)
{
	Modulo *m = mod_rsrc(h);
	u32 e, d, *en, k, t;
	WCHAR b[128];
	if (!m || !f) {
		if (!f)
			pon_error(87);
		return FALSE;
	}
	e = entrada(m, 0, tipo, ancho);
	if (!(e & 0x80000000)) {
		pon_error(1813);
		return FALSE;
	}
	d = e & 0x7FFFFFFF;
	t = rs_dir(m, d, 0);
	en = (u32 *)(m->rsrc + d + 16);
	for (k = 0; k < t; k++)
		if (!f(h ? h : (HMODULE)m->base, tipo, nombre_de(m, en[k * 2], b, 128, ancho), lp))
			return FALSE;
	return TRUE;
}
static BOOL enum_idiomas(HMODULE h, const void *tipo, const void *nombre, ENUM_IDIOMA f, i32 lp, int ancho)
{
	Modulo *m = mod_rsrc(h);
	u32 e, d, *en, k, t;
	if (!m || !f) {
		if (!f)
			pon_error(87);
		return FALSE;
	}
	e = entrada(m, 0, tipo, ancho);
	if (!(e & 0x80000000)) {
		pon_error(1813);
		return FALSE;
	}
	e = entrada(m, e & 0x7FFFFFFF, nombre, ancho);
	if (!(e & 0x80000000)) {
		pon_error(1814);
		return FALSE;
	}
	d = e & 0x7FFFFFFF;
	t = rs_dir(m, d, 0);
	en = (u32 *)(m->rsrc + d + 16);
	for (k = 0; k < t; k++)
		if (!f(h ? h : (HMODULE)m->base, tipo, nombre, (u16)(en[k * 2] & 0xFFFF), lp))
			return FALSE;
	return TRUE;
}
API(BOOL) EnumResourceTypesA(HMODULE h, ENUM_TIPO f, i32 lp) { return enum_tipos(h, f, lp, 0); }
API(BOOL) EnumResourceTypesW(HMODULE h, ENUM_TIPO f, i32 lp) { return enum_tipos(h, f, lp, 1); }
API(BOOL) EnumResourceNamesA(HMODULE h, const char *t, ENUM_NOMBRE f, i32 lp) { return enum_nombres(h, t, f, lp, 0); }
API(BOOL) EnumResourceNamesW(HMODULE h, const WCHAR *t, ENUM_NOMBRE f, i32 lp) { return enum_nombres(h, t, f, lp, 1); }
API(BOOL) EnumResourceLanguagesA(HMODULE h, const char *t, const char *n, ENUM_IDIOMA f, i32 lp) { return enum_idiomas(h, t, n, f, lp, 0); }
API(BOOL) EnumResourceLanguagesW(HMODULE h, const WCHAR *t, const WCHAR *n, ENUM_IDIOMA f, i32 lp) { return enum_idiomas(h, t, n, f, lp, 1); }

/* ---------------------------------------------------------------------------
 *  NTDLL: lo que pide ISDone.dll (de qué archivo es un HANDLE: la lista de
 *  los abiertos y el nombre de cada uno). Dan un NTSTATUS
 * ------------------------------------------------------------------------- */
#define ST_BIEN 0
#define ST_DESBORDA 0x80000005u           /* STATUS_BUFFER_OVERFLOW */
#define ST_CLASE 0xC0000003u              /* STATUS_INVALID_INFO_CLASS */
#define ST_LARGO 0xC0000004u              /* STATUS_INFO_LENGTH_MISMATCH */
#define ST_HANDLE 0xC0000008u             /* STATUS_INVALID_HANDLE */
#define ST_PARAM 0xC000000Du              /* STATUS_INVALID_PARAMETER */
#define ST_TIPO 0xC0000024u               /* STATUS_OBJECT_TYPE_MISMATCH */
#define ST_ACCESO 0xC0000005u

/* IO_STATUS_BLOCK: el estado y lo escrito */
API(u32) NtQueryInformationFile(HANDLE h, u32 *io, void *d, u32 n, u32 clase)
{
	Obj *o = obj(h);
	u32 tam, pos, dato = 0;
	u8 *b = d;
	struct { u32 lo, hi; } ft;
	u32 st = ST_BIEN;
	if (!io || (!d && n))
		return ST_ACCESO;
	if (!o)
		return ST_HANDLE;
	if (o->tipo != O_ARCHIVO)
		return ST_TIPO;
	tam = o->fd == 0xFFFFFFFF ? 0 : sys_largo(o->fd);
	switch (clase) {
	case 4:                       /* FileBasicInformation: 4 fechas y los atributos */
		if (n < 40)
			return ST_LARGO;
		memset(b, 0, 40);
		DosDateTimeToFileTime(0x5B75, 0, &ft);    /* (el núcleo no da la fecha de un archivo abierto) */
		for (pos = 0; pos < 32; pos += 8)
			memcpy(b + pos, &ft, 8);
		*(u32 *)(b + 32) = 0x20;  /* FILE_ATTRIBUTE_ARCHIVE */
		dato = 40;
		break;
	case 5:                       /* FileStandardInformation */
		if (n < 24)
			return ST_LARGO;
		memset(b, 0, 24);
		*(u32 *)(b + 0) = (tam + 4095) & ~4095u;  /* AllocationSize */
		*(u32 *)(b + 8) = tam;    /* EndOfFile */
		*(u32 *)(b + 16) = 1;     /* NumberOfLinks */
		dato = 24;
		break;
	case 9: {                     /* FileNameInformation: la ruta sin la unidad («\JUEGOS\A.BIN») */
		const char *r = obj_ruta_de(h);
		u32 l, k;
		if (n < 4)
			return ST_LARGO;
		if (!r)
			r = "";
		if (r[0] && r[1] == ':')
			r += 2;
		l = strlen(r);
		*(u32 *)b = l * 2;
		for (k = 0; k < l && 4 + k * 2 + 2 <= n; k++)
			*(u16 *)(b + 4 + k * 2) = a_uni((u8)r[k]);
		dato = 4 + k * 2;
		if (k < l)
			st = ST_DESBORDA;
		break;
	}
	case 14:                      /* FilePositionInformation */
		if (n < 8)
			return ST_LARGO;
		pos = o->fd == 0xFFFFFFFF ? 0 : sys_mover(o->fd, 0, 1);
		*(u32 *)b = ES_ERROR(pos) ? 0 : pos;
		*(u32 *)(b + 4) = 0;
		dato = 8;
		break;
	case 16:                      /* FileModeInformation */
	case 17:                      /* FileAlignmentInformation (FILE_BYTE_ALIGNMENT) */
		if (n < 4)
			return ST_LARGO;
		*(u32 *)b = 0;
		dato = 4;
		break;
	case 34:                      /* FileNetworkOpenInformation */
		if (n < 56)
			return ST_LARGO;
		memset(b, 0, 56);
		DosDateTimeToFileTime(0x5B75, 0, &ft);
		for (pos = 0; pos < 32; pos += 8)
			memcpy(b + pos, &ft, 8);
		*(u32 *)(b + 32) = (tam + 4095) & ~4095u;
		*(u32 *)(b + 40) = tam;
		*(u32 *)(b + 48) = 0x20;
		dato = 56;
		break;
	case 35:                      /* FileAttributeTagInformation */
		if (n < 8)
			return ST_LARGO;
		*(u32 *)b = 0x20;
		*(u32 *)(b + 4) = 0;
		dato = 8;
		break;
	default:
		return ST_CLASE;
	}
	io[0] = st;
	io[1] = dato;
	return st;
}

/* lo que se sabe del sistema: lo básico, la hora, los procesadores y los
 * HANDLE abiertos (los de archivos de este programa). Cada una, su tamaño:
 * si no cabe, STATUS_INFO_LENGTH_MISMATCH y en *dev lo que hace falta */
API(u32) NtQuerySystemInformation(u32 clase, void *d, u32 n, u32 *dev)
{
	u8 *b = d;
	u32 hace = 0, k;
	switch (clase) {
	case 0:                       /* SystemBasicInformation */
		hace = 44;
		if (n < hace)
			break;
		memset(b, 0, 44);
		*(u32 *)(b + 4) = 156250;            /* TimerResolution (15,625 ms) */
		*(u32 *)(b + 8) = 4096;              /* PageSize */
		*(u32 *)(b + 12) = sys_dato(1);      /* NumberOfPhysicalPages */
		*(u32 *)(b + 16) = 1;                /* LowestPhysicalPageNumber */
		*(u32 *)(b + 20) = sys_dato(1);      /* HighestPhysicalPageNumber */
		*(u32 *)(b + 24) = 0x10000;          /* AllocationGranularity */
		*(u32 *)(b + 28) = 0x10000;          /* MinimumUserModeAddress */
		*(u32 *)(b + 32) = 0x7FFEFFFF;       /* MaximumUserModeAddress */
		*(u32 *)(b + 36) = 1;                /* ActiveProcessorsAffinityMask */
		b[40] = 1;                           /* NumberOfProcessors */
		break;
	case 3: {                     /* SystemTimeOfDayInformation: el arranque y la hora */
		extern void WINAPI GetSystemTimeAsFileTime(void *f);
		u64 ahora;
		hace = 48;
		if (n < hace)
			break;
		memset(b, 0, 48);
		GetSystemTimeAsFileTime(&ahora);
		*(u64 *)(b + 8) = ahora;                                     /* CurrentTime */
		*(u64 *)b = ahora - (u64)sys_tics() * 10000ull * 10;         /* BootTime (tics de 10 ms) */
		break;
	}
	case 8:                       /* SystemProcessorPerformanceInformation: un procesador */
		hace = 48;
		if (n < hace)
			break;
		memset(b, 0, 48);
		*(u64 *)(b + 8) = (u64)sys_tics() * 100000ull;               /* KernelTime (con la de reposo) */
		break;
	case 16: {                    /* SystemHandleInformation: los archivos abiertos */
		u32 c = 0, *p;
		for (k = 3; k < MAX_OBJ; k++)
			if (objs_(k).tipo == O_ARCHIVO)
				c++;
		hace = 4 + c * 16;
		if (n < hace)
			break;
		p = (u32 *)b;
		p[0] = c;
		p++;
		for (k = 3; k < MAX_OBJ; k++)
			if (objs_(k).tipo == O_ARCHIVO) {
				p[0] = sys_tarea();              /* UniqueProcessId */
				p[1] = 28 | ((0x1000 + k * 4) << 16);   /* ObjectTypeNumber (Archivo), Flags, Handle */
				p[2] = (u32)&objs_(k);            /* Object */
				p[3] = 0x12019F;                 /* GrantedAccess (FILE_ALL de lectura y escritura) */
				p += 4;
			}
		break;
	}
	default:
		if (dev)
			*dev = 0;
		return ST_CLASE;
	}
	if (dev)
		*dev = hace;
	return n < hace ? ST_LARGO : ST_BIEN;
}

/* ---------------------------------------------------------------------------
 *  USER32: la estación de ventanas y el escritorio del proceso (uno de cada:
 *  «WinSta0» y «Default», como los de una sesión de Windows)
 * ------------------------------------------------------------------------- */
/* == USER32 == */
#define ESTACION ((HANDLE)0x7E570001)
#define ESCRITORIO ((HANDLE)0x7E570002)
API(HANDLE) GetProcessWindowStation(void) { return ESTACION; }
API(HANDLE) GetThreadDesktop(u32 hilo) { (void)hilo; return ESCRITORIO; }
static BOOL info_objeto(HANDLE h, i32 que, void *d, u32 n, u32 *hace, int ancho)
{
	const char *t;
	u32 l, k;
	if (h != ESTACION && h != ESCRITORIO) {
		pon_error(6);
		return FALSE;
	}
	if (que == 1) {               /* UOI_FLAGS: fInherit, fReserved, dwFlags (WSF_VISIBLE) */
		if (hace)
			*hace = 12;
		if (n < 12 || !d) {
			pon_error(122);
			return FALSE;
		}
		((u32 *)d)[0] = 0;
		((u32 *)d)[1] = 0;
		((u32 *)d)[2] = 1;
		return TRUE;
	}
	if (que == 2)                 /* UOI_NAME */
		t = h == ESTACION ? "WinSta0" : "Default";
	else if (que == 3)            /* UOI_TYPE */
		t = h == ESTACION ? "WindowStation" : "Desktop";
	else {
		pon_error(87);
		return FALSE;
	}
	l = (strlen(t) + 1) * (ancho ? 2 : 1);
	if (hace)
		*hace = l;
	if (n < l || !d) {
		pon_error(122);
		return FALSE;
	}
	for (k = 0; k <= strlen(t); k++) {
		if (ancho)
			((WCHAR *)d)[k] = (u8)t[k];
		else
			((char *)d)[k] = t[k];
	}
	return TRUE;
}
API(BOOL) GetUserObjectInformationA(HANDLE h, i32 que, void *d, u32 n, u32 *hace) { return info_objeto(h, que, d, n, hace, 0); }
API(BOOL) GetUserObjectInformationW(HANDLE h, i32 que, void *d, u32 n, u32 *hace) { return info_objeto(h, que, d, n, hace, 1); }
