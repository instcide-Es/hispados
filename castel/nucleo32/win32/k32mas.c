/* k32mas.c - WIN32.BIN (HL-ANTOLOGÍA): lo de KERNEL32 (y una de ADVAPI32)
 * que pedía el Half-Life 1 de Carlos, la «Anthology» con SDL2 y steamclient
 * (WIN32 COMPRUEBA en el Acer One 10, 06/12/2026): el motor (hw.dll, sw.dll),
 * vstdlib, tier0, avcodec, SDL2 y steamclient. Cada función hace lo que dice
 * MSDN con lo que el sistema sabe hacer; si de verdad no se puede, falla con
 * el error documentado (nunca un «bien» de mentira).
 * Con la documentación pública de Win32 (sala limpia: nada de Wine ni de
 * ReactOS).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#include "k32.h"
#define API(t) t WINAPI

#define ERROR_INVALID_FUNCTION 1
#define ERROR_INVALID_HANDLE 6
#define ERROR_NOT_SUPPORTED 50
#define ERROR_INVALID_PARAMETER 87
#define ERROR_INSUFFICIENT_BUFFER 122
#define ERROR_MOD_NOT_FOUND 126
#define ERROR_INVALID_ADDRESS 487
#define ERROR_INVALID_FLAGS 1004
#define ERROR_OLD_WIN_VERSION 1150

typedef struct { u32 lo, hi; } FILETIME;
u64 k32_inicio_ft(void);               /* kernel32.c */
u32 WINAPI FormatMessageA(u32 fl, const void *f, u32 id, u32 l, char *d, u32 n, va_list *a);
u32 WINAPI GetSystemDirectoryA(char *d, u32 n);
u32 WINAPI GetPrivateProfileStringA(const char *sec, const char *clave, const char *def, char *d, u32 cabe, const char *archivo);
HANDLE WINAPI CreateFileMappingA(HANDLE f, void *s, u32 prot, u32 alto, u32 bajo, const char *n);
void *WINAPI MapViewOfFile(HANDLE h, u32 a, u32 alto, u32 bajo, u32 n);
BOOL WINAPI UnmapViewOfFile(const void *p);
BOOL WINAPI FreeLibrary(HMODULE h);
void WINAPI ExitThread(u32 c);
u32 WINAPI GetCurrentProcessId(void);
HMODULE WINAPI GetModuleHandleA(const char *n);

static void ft_pon(FILETIME *f, u64 v) { if (f) { f->lo = (u32)v; f->hi = (u32)(v >> 32); } }

/* ---------------------------------------------------------------------------
 *  Los tiempos del proceso (GetProcessTimes; GetThreadTimes en hilos.c)
 * ------------------------------------------------------------------------- */
/* los tics (de 10 ms) que ha corrido el hilo «tid» (0: el que corre;
 * 0xFFFFFFFF: el proceso con sus hilos vivos): la 183, 10 del núcleo; con uno
 * de antes, los del hilo que corre (la 15, DATO_MIS_TICS) o «no se sabe» */
int k32_tics_de(u32 tid, u32 *tics)
{
	u32 r = sc(183, 10, tid, 0);
	if (!ES_ERROR(r)) {
		*tics = r;
		return 1;
	}
	if (tid == 0 || tid == 0xFFFFFFFFu) {
		r = sys_dato(16);
		if (!ES_ERROR(r)) {
			*tics = r;
			return 1;
		}
	}
	return 0;
}
/* el núcleo no separa lo que corre en el anillo 0 por una llamada de lo del
 * programa: todo va como tiempo de usuario y el del núcleo es 0 */
API(BOOL) GetProcessTimes(HANDLE h, FILETIME *creado, FILETIME *acabado, FILETIME *nucleo, FILETIME *usuario)
{
	u32 t;
	if (h != (HANDLE)-1) {
		Obj *o = obj(h);
		if (!o || o->tipo != O_PROCESO) {
			pon_error(ERROR_INVALID_HANDLE);
			return FALSE;
		}
		/* (de otro proceso el núcleo no da sus tiempos) */
		pon_error(5);                          /* ERROR_ACCESS_DENIED */
		return FALSE;
	}
	if (!creado || !acabado || !nucleo || !usuario) {
		pon_error(998);                         /* ERROR_NOACCESS */
		return FALSE;
	}
	if (!k32_tics_de(0xFFFFFFFFu, &t)) {
		pon_error(ERROR_NOT_SUPPORTED);
		return FALSE;
	}
	ft_pon(creado, k32_inicio_ft());
	ft_pon(acabado, 0);
	ft_pon(nucleo, 0);
	ft_pon(usuario, (u64)t * 100000u);
	return TRUE;
}

/* ---------------------------------------------------------------------------
 *  La batería (la 154: lo último que ha leído el servicio de ACPI)
 * ------------------------------------------------------------------------- */
typedef struct { u8 ca, bandera, pct, sistema; u32 vida, vida_llena; } SYSTEM_POWER_STATUS;
API(BOOL) GetSystemPowerStatus(SYSTEM_POWER_STATUS *s)
{
	u32 e[40];
	if (!s) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	memset(e, 0, sizeof e);
	s->sistema = 0;
	s->vida = s->vida_llena = 0xFFFFFFFFu;
	if (sc(154, LIN(e), 0, 0) != 1) {
		/* sin servicio de ACPI: no se sabe */
		s->ca = 255;
		s->bandera = 255;
		s->pct = 255;
		return TRUE;
	}
	/* e: versión, fase, nbat, pct, ca, cargando, minutos (energia.cas) */
	s->ca = e[4] == 1 ? 1 : e[4] == 0 ? 0 : 255;
	if (!e[2]) {
		s->bandera = 128;                       /* sin batería */
		s->pct = 255;
		if (s->ca == 255)
			s->ca = 1;                          /* (sin batería, va enchufado) */
		return TRUE;
	}
	if (e[3] > 100) {
		s->bandera = 255;
		s->pct = 255;
	} else {
		s->pct = (u8)e[3];
		s->bandera = e[3] > 66 ? 1 : e[3] < 5 ? 4 | 2 : e[3] < 33 ? 2 : 0;
	}
	if (e[5] == 1 && s->bandera != 255)
		s->bandera |= 8;
	if (e[6] && e[6] < 0xFFFF && s->ca == 0)
		s->vida = e[6] * 60;
	return TRUE;
}

/* ---------------------------------------------------------------------------
 *  EncodePointer y DecodePointer: con una llave del proceso (del azar del
 *  núcleo o del TSC), como en Windows: lo codificado no se puede adivinar
 * ------------------------------------------------------------------------- */
static u32 llave_punteros;
static u32 llave(void)
{
	while (!llave_punteros) {
		u32 a, d;
		if (sc(210, LIN(&llave_punteros), 4, 0) != 4) {
			__asm__ volatile("rdtsc" : "=a"(a), "=d"(d));
			llave_punteros = a ^ (d << 13) ^ sys_tics() * 2654435761u;
		}
	}
	return llave_punteros;
}
static u32 rotr(u32 v, u32 n) { n &= 31; return n ? (v >> n) | (v << (32 - n)) : v; }
static u32 rotl(u32 v, u32 n) { n &= 31; return n ? (v << n) | (v >> (32 - n)) : v; }
API(void *) EncodePointer(void *p) { u32 k = llave(); return (void *)rotr((u32)p ^ k, k); }
API(void *) DecodePointer(void *p) { u32 k = llave(); return (void *)(rotl((u32)p, k) ^ k); }
/* las «del sistema»: con otra llave (la misma para todos los procesos en
 * Windows; aquí, una fija del sistema) */
API(void *) EncodeSystemPointer(void *p) { return (void *)rotr((u32)p ^ 0x48495350u, 7); }
API(void *) DecodeSystemPointer(void *p) { return (void *)(rotl((u32)p, 7) ^ 0x48495350u); }

/* ---------------------------------------------------------------------------
 *  FoldStringW (y la A): las cifras de otras escrituras, la zona de
 *  compatibilidad (las de ancho completo), las ligaduras y las letras con
 *  tilde compuestas o separadas
 * ------------------------------------------------------------------------- */
#define MAP_FOLDCZONE 0x10
#define MAP_PRECOMPOSED 0x20
#define MAP_COMPOSITE 0x40
#define MAP_FOLDDIGITS 0x80
#define MAP_EXPAND_LIGATURES 0x2000
/* las letras de Latin-1 con su marca: la letra y la marca que se combina */
static const struct { u16 c, base, marca; } compuestas[] = {
	{ 0xC0, 'A', 0x300 }, { 0xC1, 'A', 0x301 }, { 0xC2, 'A', 0x302 }, { 0xC3, 'A', 0x303 }, { 0xC4, 'A', 0x308 }, { 0xC5, 'A', 0x30A },
	{ 0xC7, 'C', 0x327 }, { 0xC8, 'E', 0x300 }, { 0xC9, 'E', 0x301 }, { 0xCA, 'E', 0x302 }, { 0xCB, 'E', 0x308 },
	{ 0xCC, 'I', 0x300 }, { 0xCD, 'I', 0x301 }, { 0xCE, 'I', 0x302 }, { 0xCF, 'I', 0x308 }, { 0xD1, 'N', 0x303 },
	{ 0xD2, 'O', 0x300 }, { 0xD3, 'O', 0x301 }, { 0xD4, 'O', 0x302 }, { 0xD5, 'O', 0x303 }, { 0xD6, 'O', 0x308 },
	{ 0xD9, 'U', 0x300 }, { 0xDA, 'U', 0x301 }, { 0xDB, 'U', 0x302 }, { 0xDC, 'U', 0x308 }, { 0xDD, 'Y', 0x301 },
	{ 0xE0, 'a', 0x300 }, { 0xE1, 'a', 0x301 }, { 0xE2, 'a', 0x302 }, { 0xE3, 'a', 0x303 }, { 0xE4, 'a', 0x308 }, { 0xE5, 'a', 0x30A },
	{ 0xE7, 'c', 0x327 }, { 0xE8, 'e', 0x300 }, { 0xE9, 'e', 0x301 }, { 0xEA, 'e', 0x302 }, { 0xEB, 'e', 0x308 },
	{ 0xEC, 'i', 0x300 }, { 0xED, 'i', 0x301 }, { 0xEE, 'i', 0x302 }, { 0xEF, 'i', 0x308 }, { 0xF1, 'n', 0x303 },
	{ 0xF2, 'o', 0x300 }, { 0xF3, 'o', 0x301 }, { 0xF4, 'o', 0x302 }, { 0xF5, 'o', 0x303 }, { 0xF6, 'o', 0x308 },
	{ 0xF9, 'u', 0x300 }, { 0xFA, 'u', 0x301 }, { 0xFB, 'u', 0x302 }, { 0xFC, 'u', 0x308 }, { 0xFD, 'y', 0x301 }, { 0xFF, 'y', 0x308 },
};
#define NCOMP (sizeof compuestas / sizeof compuestas[0])
/* el valor de una cifra de otra escritura (o -1) */
static int cifra_de(u16 c)
{
	static const u16 ceros[] = { 0x660, 0x6F0, 0x966, 0x9E6, 0xA66, 0xAE6, 0xB66, 0xBE6, 0xC66, 0xCE6, 0xD66, 0xE50, 0xED0, 0xF20, 0x1040, 0x17E0, 0x1810, 0xFF10, 0x2080 };
	u32 k;
	if (c == 0xB2) return 2;
	if (c == 0xB3) return 3;
	if (c == 0xB9) return 1;
	if (c == 0x2070) return 0;
	if (c >= 0x2074 && c <= 0x2079) return c - 0x2070;
	if (c >= 0x2460 && c <= 0x2468) return c - 0x245F;      /* ① a ⑨ */
	for (k = 0; k < sizeof ceros / sizeof ceros[0]; k++)
		if (c >= ceros[k] && c <= ceros[k] + 9)
			return c - ceros[k];
	return -1;
}
static const char *ligadura(u16 c)
{
	switch (c) {
	case 0xC6: return "AE";
	case 0xE6: return "ae";
	case 0xDF: return "ss";
	case 0x152: return "OE";
	case 0x153: return "oe";
	case 0x132: return "IJ";
	case 0x133: return "ij";
	case 0xFB00: return "ff";
	case 0xFB01: return "fi";
	case 0xFB02: return "fl";
	case 0xFB03: return "ffi";
	case 0xFB04: return "ffl";
	case 0xFB06: return "st";
	}
	return 0;
}
API(i32) FoldStringW(u32 fl, const WCHAR *s, i32 ns, WCHAR *d, i32 nd)
{
	i32 k, o = 0;
	if (!s || !ns || nd < 0 || (nd && !d) || (d && s == d)) {
		pon_error(ERROR_INVALID_PARAMETER);
		return 0;
	}
	if (!fl || (fl & ~(u32)(MAP_FOLDCZONE | MAP_PRECOMPOSED | MAP_COMPOSITE | MAP_FOLDDIGITS | MAP_EXPAND_LIGATURES))
	    || (fl & (MAP_PRECOMPOSED | MAP_COMPOSITE)) == (MAP_PRECOMPOSED | MAP_COMPOSITE)
	    || ((fl & MAP_EXPAND_LIGATURES) && (fl & (MAP_PRECOMPOSED | MAP_COMPOSITE)))) {
		pon_error(ERROR_INVALID_FLAGS);
		return 0;
	}
	if (ns < 0) {
		for (ns = 0; s[ns]; ns++)
			;
		ns++;                                   /* (con el 0 del final) */
	}
#define SALE(v) do { if (nd) { if (o >= nd) { pon_error(ERROR_INSUFFICIENT_BUFFER); return 0; } d[o] = (WCHAR)(v); } o++; } while (0)
	for (k = 0; k < ns; k++) {
		u16 c = s[k];
		int v;
		const char *l;
		if ((fl & MAP_FOLDCZONE) && c >= 0xFF01 && c <= 0xFF5E)
			c = c - 0xFF01 + 0x21;              /* de ancho completo a los de siempre */
		else if ((fl & MAP_FOLDCZONE) && c == 0x3000)
			c = 0x20;
		if ((fl & MAP_FOLDDIGITS) && (v = cifra_de(c)) >= 0)
			c = '0' + v;
		if ((fl & MAP_EXPAND_LIGATURES) && (l = ligadura(c))) {
			while (*l)
				SALE(*l++);
			continue;
		}
		if (fl & MAP_COMPOSITE) {
			u32 j;
			for (j = 0; j < NCOMP; j++)
				if (compuestas[j].c == c)
					break;
			if (j < NCOMP) {
				SALE(compuestas[j].base);
				SALE(compuestas[j].marca);
				continue;
			}
		}
		if ((fl & MAP_PRECOMPOSED) && k + 1 < ns && s[k + 1] >= 0x300 && s[k + 1] <= 0x36F) {
			u32 j;
			for (j = 0; j < NCOMP; j++)
				if (compuestas[j].base == c && compuestas[j].marca == s[k + 1])
					break;
			if (j < NCOMP) {
				SALE(compuestas[j].c);
				k++;
				continue;
			}
		}
		SALE(c);
	}
#undef SALE
	return o;
}
API(i32) FoldStringA(u32 fl, const char *s, i32 ns, char *d, i32 nd)
{
	WCHAR a[512], b[1024];
	i32 k, n;
	if (!s || !ns || nd < 0 || (nd && !d)) {
		pon_error(ERROR_INVALID_PARAMETER);
		return 0;
	}
	if (ns < 0)
		ns = strlen(s) + 1;
	if (ns > 512) {
		pon_error(ERROR_INVALID_PARAMETER);
		return 0;
	}
	for (k = 0; k < ns; k++)
		a[k] = a_uni((u8)s[k]);
	n = FoldStringW(fl, a, ns, b, 1024);
	if (!n)
		return 0;
	if (!nd)
		return n;
	if (n > nd) {
		pon_error(ERROR_INSUFFICIENT_BUFFER);
		return 0;
	}
	for (k = 0; k < n; k++)
		d[k] = (char)de_uni(b[k]);
	return n;
}

/* ---------------------------------------------------------------------------
 *  DeviceIoControl: los aparatos no se abren con CreateFile (\\.\...), así
 *  que con un archivo o la consola, «no es una orden que se pueda hacer»
 * ------------------------------------------------------------------------- */
API(BOOL) DeviceIoControl(HANDLE h, u32 codigo, void *ent, u32 nent, void *sal, u32 nsal, u32 *hechos, void *ov)
{
	Obj *o = obj(h);
	(void)codigo; (void)ent; (void)nent; (void)sal; (void)nsal; (void)ov;
	if (hechos)
		*hechos = 0;
	if (!o) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	pon_error(ERROR_INVALID_FUNCTION);
	return FALSE;
}

/* ---------------------------------------------------------------------------
 *  Los módulos: GetModuleHandleEx
 * ------------------------------------------------------------------------- */
#define GMH_PIN 1
#define GMH_UNCHANGED 2
#define GMH_FROM_ADDRESS 4
static Modulo *modulo_de_direccion(u32 d)
{
	Modulo *m;
	for (m = modulos; m; m = m->sig)
		if (!m->propias && m->tam && d >= m->base && d < m->base + m->tam)
			return m;
	/* una de las de dentro (están todas en WIN32.BIN): KERNEL32 */
	if (d >= 0x10000 && d < 0x400000)
		return mod_por_nombre("KERNEL32.DLL");
	return 0;
}
static BOOL modulo_ex(u32 fl, const void *n, int ancho, HMODULE *r)
{
	Modulo *m = 0;
	if (!r || (fl & ~7u) || (fl & (GMH_PIN | GMH_UNCHANGED)) == (GMH_PIN | GMH_UNCHANGED)) {
		if (r)
			*r = 0;
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	*r = 0;
	if (fl & GMH_FROM_ADDRESS)
		m = modulo_de_direccion((u32)n);
	else if (!n)
		m = mod_exe;
	else {
		char b[200];
		HMODULE h;
		if (ancho)
			de_w(b, (const WCHAR *)n, sizeof b);
		else
			copia_n(b, (const char *)n, sizeof b);
		h = GetModuleHandleA(b);
		m = h ? mod_de(h) : 0;
	}
	if (!m) {
		pon_error(ERROR_MOD_NOT_FOUND);
		return FALSE;
	}
	if (fl & GMH_PIN)
		m->refs += 0x10000000;                  /* (ya no se suelta) */
	else if (!(fl & GMH_UNCHANGED) && !m->es_exe)
		m->refs++;                              /* (como LoadLibrary: luego, FreeLibrary) */
	*r = (HMODULE)m->base;
	return TRUE;
}
API(BOOL) GetModuleHandleExA(u32 fl, const char *n, HMODULE *r) { return modulo_ex(fl, n, 0, r); }
API(BOOL) GetModuleHandleExW(u32 fl, const WCHAR *n, HMODULE *r) { return modulo_ex(fl, n, 1, r); }
API(void) FreeLibraryAndExitThread(HMODULE h, u32 c)
{
	FreeLibrary(h);
	ExitThread(c);
}

/* ---------------------------------------------------------------------------
 *  Los textos en Unicode que faltaban
 * ------------------------------------------------------------------------- */
API(void) OutputDebugStringW(const WCHAR *s)
{
	char b[300];
	if (!s)
		return;
	de_w(b, s, sizeof b);
	traza("depuración: %s", b);
}
/* FormatMessageW: de los mensajes del sistema (los de FormatMessageA) o de
 * un texto (FORMAT_MESSAGE_FROM_STRING) con sus %1...%99 (de la lista o de
 * los va_list, como texto Unicode si no se dice otro tipo: !s!, !d!, !u!,
 * !x!) */
#define FM_ALLOCATE 0x100
#define FM_IGNORE 0x200
#define FM_FROM_STRING 0x400
#define FM_FROM_HMODULE 0x800
#define FM_FROM_SYSTEM 0x1000
#define FM_ARRAY 0x2000
static void w_pon(WCHAR *d, u32 *o, u32 cabe, WCHAR c) { if (*o + 1 < cabe) d[*o] = c; (*o)++; }
static void w_pon_a(WCHAR *d, u32 *o, u32 cabe, const char *t) { while (*t) w_pon(d, o, cabe, a_uni((u8)*t++)); }
API(u32) FormatMessageW(u32 fl, const void *f, u32 id, u32 l, WCHAR *d, u32 n, va_list *a)
{
	WCHAR t[1024];
	u32 o = 0, cabe = sizeof t / 2;
	if (!d || (!(fl & FM_ALLOCATE) && !n)) {
		pon_error(ERROR_INVALID_PARAMETER);
		return 0;
	}
	if (fl & FM_FROM_STRING) {
		const WCHAR *s = f;
		u32 *lista = (fl & FM_ARRAY) ? (u32 *)a : 0;
		if (!s) {
			pon_error(ERROR_INVALID_PARAMETER);
			return 0;
		}
		while (*s) {
			if (*s != '%') {
				w_pon(t, &o, cabe, *s++);
				continue;
			}
			s++;
			if (*s >= '1' && *s <= '9') {
				u32 num = *s++ - '0';
				char tipo[8] = "s";
				const WCHAR *ini = s - 2;
				if (*s >= '0' && *s <= '9')
					num = num * 10 + (*s++ - '0');
				if (*s == '!') {
					u32 k = 0;
					s++;
					while (*s && *s != '!' && k + 1 < sizeof tipo)
						tipo[k++] = (char)*s++;
					tipo[k] = 0;
					if (*s == '!')
						s++;
				}
				if (fl & FM_IGNORE) {
					while (ini < s)
						w_pon(t, &o, cabe, *ini++);
					continue;
				}
				{
					u32 v;
					char b[24];
					if (lista)
						v = lista[num - 1];
					else if (a) {
						/* (los va_list se toman en orden: el que se pide, el siguiente) */
						v = va_arg(*a, u32);
					} else {
						pon_error(ERROR_INVALID_PARAMETER);
						return 0;
					}
					if (tipo[0] == 's' || tipo[0] == 'l' || tipo[0] == 'w') {
						const WCHAR *x = (const WCHAR *)v;
						while (x && *x)
							w_pon(t, &o, cabe, *x++);
					} else if (tipo[0] == 'h' && tipo[1] == 's') {
						w_pon_a(t, &o, cabe, (const char *)v);
					} else {
						char ft[10];
						fmt(ft, sizeof ft, "%%%s", tipo);
						fmt(b, sizeof b, ft, v);
						w_pon_a(t, &o, cabe, b);
					}
				}
				continue;
			}
			switch (*s) {
			case 'n': w_pon(t, &o, cabe, '\r'); w_pon(t, &o, cabe, '\n'); s++; break;
			case '0': goto fin;
			case 0: break;
			default: w_pon(t, &o, cabe, *s++);     /* %% %. %! %espacio... */
			}
		}
	fin:
		if (o >= cabe)
			o = cabe - 1;
		t[o] = 0;
	} else if (fl & (FM_FROM_SYSTEM | FM_FROM_HMODULE)) {
		char b[512];
		u32 r = FormatMessageA((fl & ~(FM_ALLOCATE | FM_FROM_HMODULE | FM_ARRAY)) | FM_FROM_SYSTEM | FM_IGNORE, 0, id, l, b, sizeof b, 0);
		if (!r)
			return 0;
		a_w(t, b, cabe);
		for (o = 0; t[o]; o++)
			;
	} else {
		pon_error(ERROR_INVALID_PARAMETER);
		return 0;
	}
	if (fl & FM_ALLOCATE) {
		WCHAR *p = m_pedir((o + 1) * 2 > n * 2 ? (o + 1) * 2 : n * 2);
		if (!p) {
			pon_error(8);
			return 0;
		}
		memcpy(p, t, (o + 1) * 2);
		*(WCHAR **)d = p;
		return o;
	}
	if (o + 1 > n) {
		pon_error(ERROR_INSUFFICIENT_BUFFER);
		return 0;
	}
	memcpy(d, t, (o + 1) * 2);
	return o;
}
API(u32) GetSystemDirectoryW(WCHAR *d, u32 n)
{
	char b[200];
	u32 r = GetSystemDirectoryA(b, sizeof b);
	if (!r || r >= sizeof b)
		return r;
	if (!d || n <= r)
		return r + 1;
	a_w(d, b, n);
	return r;
}
/* GetPrivateProfileStringW: con las listas de secciones o de claves (los
 * textos separados por un 0 y acabados en otro) */
API(u32) GetPrivateProfileStringW(const WCHAR *sec, const WCHAR *clave, const WCHAR *def, WCHAR *d, u32 cabe, const WCHAR *archivo)
{
	char s[128], c[128], df[300], ar[260], *b;
	u32 r, k;
	if (!d || !cabe)
		return 0;
	if (sec) de_w(s, sec, sizeof s);
	if (clave) de_w(c, clave, sizeof c);
	if (def) de_w(df, def, sizeof df);
	if (archivo) de_w(ar, archivo, sizeof ar);
	b = m_pedir(cabe + 2);
	if (!b) {
		pon_error(8);
		return 0;
	}
	r = GetPrivateProfileStringA(sec ? s : 0, clave ? c : 0, def ? df : "", b, cabe, archivo ? ar : 0);
	for (k = 0; k < r && k < cabe; k++)
		d[k] = a_uni((u8)b[k]);
	if (k < cabe)
		d[k] = 0;
	if ((!sec || !clave) && k + 1 < cabe)
		d[k + 1] = 0;
	m_soltar(b);
	return r;
}

/* ---------------------------------------------------------------------------
 *  Lo del procesador: un solo núcleo y un solo nodo
 * ------------------------------------------------------------------------- */
API(BOOL) GetNumaHighestNodeNumber(u32 *n)
{
	if (!n) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	*n = 0;
	return TRUE;
}
/* SYSTEM_LOGICAL_PROCESSOR_INFORMATION: la máscara, la relación y 16
 * octetos (24 en 32 bits). Lo que se sabe: un núcleo, un paquete y un nodo
 * (de las cachés no se dice nada: no se conocen) */
API(BOOL) GetLogicalProcessorInformation(u32 *b, u32 *n)
{
	u32 hace = 3 * 24;
	if (!n) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	if (!b || *n < hace) {
		*n = hace;
		pon_error(ERROR_INSUFFICIENT_BUFFER);
		return FALSE;
	}
	memset(b, 0, hace);
	b[0] = 1; b[1] = 0;                     /* RelationProcessorCore (sin hiperhilos) */
	b[6] = 1; b[7] = 3;                     /* RelationProcessorPackage */
	b[12] = 1; b[13] = 1; b[14] = 0;        /* RelationNumaNode, el nodo 0 */
	*n = hace;
	return TRUE;
}

/* ---------------------------------------------------------------------------
 *  Archivos: FindFirstFileEx, las tuberías y los mapas
 * ------------------------------------------------------------------------- */
typedef struct { u32 at; FILETIME c, a, e; u32 alto, bajo, r0, r1; WCHAR nombre[260]; WCHAR corto[14]; } WIN32_FIND_DATAW;
HANDLE WINAPI FindFirstFileW(const WCHAR *r, WIN32_FIND_DATAW *d);
BOOL WINAPI FindNextFileW(HANDLE h, WIN32_FIND_DATAW *d);
/* nivel 0 (FindExInfoStandard) o 1 (FindExInfoBasic: sin el nombre corto);
 * búsqueda 0 (por el nombre) o 1 (solo carpetas: es una ayuda, y como en un
 * sistema que no la sabe hacer, se devuelven también los archivos); 2
 * (aparatos), no; el filtro tiene que ser nulo */
API(HANDLE) FindFirstFileExW(const WCHAR *r, u32 nivel, WIN32_FIND_DATAW *d, u32 op, void *filtro, u32 fl)
{
	HANDLE h;
	if (nivel > 1 || op > 1 || filtro || (fl & ~7u) || !d) {
		pon_error(ERROR_INVALID_PARAMETER);
		return INVALID_HANDLE_VALUE;
	}
	h = FindFirstFileW(r, d);
	if (h != INVALID_HANDLE_VALUE && nivel == 1)
		d->corto[0] = 0;
	return h;
}
/* PeekNamedPipe: aquí no hay tuberías (CreatePipe no está): con un
 * archivo o la consola, como Windows con lo que no es una tubería */
API(BOOL) PeekNamedPipe(HANDLE h, void *b, u32 n, u32 *leidos, u32 *hay, u32 *queda)
{
	(void)b; (void)n;
	if (leidos) *leidos = 0;
	if (hay) *hay = 0;
	if (queda) *queda = 0;
	if (!obj(h)) {
		pon_error(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	pon_error(ERROR_INVALID_FUNCTION);
	return FALSE;
}
API(HANDLE) CreateFileMappingW(HANDLE f, void *s, u32 prot, u32 alto, u32 bajo, const WCHAR *n)
{
	char b[64];
	if (n)
		de_w(b, n, sizeof b);
	return CreateFileMappingA(f, s, prot, alto, bajo, n ? b : 0);
}
/* MapViewOfFileEx: la vista va donde la pone WIN32.BIN (en su montón); si
 * se pide otro sitio y no es ese, no se puede (ERROR_INVALID_ADDRESS, como
 * Windows cuando ese sitio no está libre) */
API(void *) MapViewOfFileEx(HANDLE h, u32 a, u32 alto, u32 bajo, u32 n, void *dir)
{
	void *p = MapViewOfFile(h, a, alto, bajo, n);
	if (!p || !dir || p == dir)
		return p;
	UnmapViewOfFile(p);
	pon_error(ERROR_INVALID_ADDRESS);
	return 0;
}

/* ---------------------------------------------------------------------------
 *  La versión: VerSetConditionMask y VerifyVersionInfo (somos un Windows 98:
 *  4.10.1998, plataforma 1, sin service pack)
 * ------------------------------------------------------------------------- */
API(u64) VerSetConditionMask(u64 m, u32 tipo, u8 cond)
{
	u32 k;
	if (!tipo)
		return m;
	for (k = 0; k < 8; k++)
		if (tipo & (1u << k)) {
			m &= ~((u64)7 << (k * 3));
			m |= (u64)(cond & 7) << (k * 3);
		}
	return m;
}
/* OSVERSIONINFOEX: tam, mayor, menor, comp, plat, csd[128 o 256], sp mayor, sp menor, suite, tipo */
static int compara(u32 a, u32 b, u32 c)
{
	switch (c) {
	case 1: return a == b;           /* VER_EQUAL */
	case 2: return a > b;            /* VER_GREATER */
	case 3: return a >= b;           /* VER_GREATER_EQUAL */
	case 4: return a < b;
	case 5: return a <= b;
	case 6: case 7: return a == b;   /* VER_AND / VER_OR (la suite) */
	}
	return 0;
}
static BOOL verifica(const u8 *v, int ancho, u32 tipo, u64 m)
{
	u32 tail = ancho ? 20 + 256 : 20 + 128;
	u32 mayor = *(const u32 *)(v + 4), menor = *(const u32 *)(v + 8), comp = *(const u32 *)(v + 12), plat = *(const u32 *)(v + 16);
	u16 spmay = *(const u16 *)(v + tail), spmen = *(const u16 *)(v + tail + 2);
	int ok = 1;
	u32 w[6];                          /* (INSTALA) la que se dice: 98 o XP SP3 (instala.c) */
	const char *csd;
	extern void version_win(u32 *v, const char **csd);
	version_win(w, &csd);
	if (!tipo || !m) {
		pon_error(ERROR_INVALID_PARAMETER);
		return FALSE;
	}
	/* mayor, menor y service pack van juntos, de lo más a lo menos (como MSDN) */
	if (tipo & (2 | 1 | 0x20 | 0x10)) {
		u32 c = (u32)(m >> 3) & 7;     /* (la del mayor manda) */
		u64 nuestra = ((u64)w[0] << 48) | ((u64)w[1] << 32) | ((u64)w[4] << 16) | w[5], pide = 0;
		if (!c) c = (u32)m & 7;
		if (!c) c = (u32)(m >> 15) & 7;
		if (tipo & 2) pide |= (u64)mayor << 48;
		else nuestra &= ~((u64)0xFFFF << 48);
		if (tipo & 1) pide |= (u64)menor << 32;
		else nuestra &= ~((u64)0xFFFF << 32);
		if (tipo & 0x20) pide |= (u64)spmay << 16;
		else nuestra &= ~((u64)0xFFFF << 16);
		if (tipo & 0x10) pide |= spmen;
		else nuestra &= ~(u64)0xFFFF;
		switch (c) {
		case 1: ok = nuestra == pide; break;
		case 2: ok = nuestra > pide; break;
		case 3: ok = nuestra >= pide; break;
		case 4: ok = nuestra < pide; break;
		case 5: ok = nuestra <= pide; break;
		default: ok = 0;
		}
	}
	if (ok && (tipo & 4))
		ok = compara(w[2], comp, (u32)(m >> 6) & 7);
	if (ok && (tipo & 8))
		ok = compara(w[3], plat, (u32)(m >> 9) & 7);
	if (ok && (tipo & 0x40))
		ok = w[3] == 2 ? ((*(const u16 *)(v + tail + 4) & ~0x100) == 0) : !*(const u16 *)(v + tail + 4);   /* (la de un XP: SINGLEUSERTS) */
	if (ok && (tipo & 0x80))
		ok = compara(1, v[tail + 6], (u32)(m >> 21) & 7);   /* VER_NT_WORKSTATION */
	if (!ok) {
		pon_error(ERROR_OLD_WIN_VERSION);
		return FALSE;
	}
	return TRUE;
}
API(BOOL) VerifyVersionInfoA(const void *v, u32 tipo, u64 m) { return verifica(v, 0, tipo, m); }
API(BOOL) VerifyVersionInfoW(const void *v, u32 tipo, u64 m) { return verifica(v, 1, tipo, m); }

/* ---------------------------------------------------------------------------
 *  ADVAPI32: SystemFunction036 (RtlGenRandom), del pozo del azar del núcleo
 * ------------------------------------------------------------------------- */
/* == ADVAPI32 == */
API(u8) SystemFunction036(void *b, u32 n)
{
	u8 *p = b;
	if (!n)
		return 1;
	if (!p)
		return 0;
	while (n) {
		u32 t = n > 256 ? 256 : n;
		if (sc(210, LIN(p), t, 0) != t)
			return 0;               /* (un núcleo sin el pozo: no hay azar de verdad) */
		p += t;
		n -= t;
	}
	return 1;
}

/* ---------------------------------------------------------------------------
 *  (0.8.29) Lo de Vista en adelante que pedían un «repack» (CLS-LOLZ.DLL):
 *  IsWow64Process (no es un proceso de 32 bits en un Windows de 64),
 *  GetLargePageMinimum (sin páginas grandes) y las de la configuración
 *  regional por su nombre («es-ES»), sobre las de LCID.
 * ------------------------------------------------------------------------- */
/* == KERNEL32 == */
API(BOOL) IsWow64Process(HANDLE h, BOOL *w) { (void)h; if (!w) { pon_error(998); return FALSE; } *w = FALSE; return TRUE; }
API(BOOL) IsWow64Process2(HANDLE h, u16 *p, u16 *n) { (void)h; if (p) *p = 0; if (n) *n = 0x014C; return TRUE; }   /* IMAGE_FILE_MACHINE_UNKNOWN / I386 */
API(u32) GetLargePageMinimum(void) { return 0; }
static const struct { const char *n; u32 lcid; } locales[] = {
	{ "es-ES", 0x0C0A }, { "es", 0x0C0A }, { "es-ES_tradnl", 0x040A }, { "ca-ES", 0x0403 }, { "ca", 0x0403 },
	{ "gl-ES", 0x0456 }, { "eu-ES", 0x042D }, { "en-US", 0x0409 }, { "en", 0x0409 }, { "en-GB", 0x0809 },
	{ "fr-FR", 0x040C }, { "de-DE", 0x0407 }, { "it-IT", 0x0410 }, { "pt-PT", 0x0816 }, { "pt-BR", 0x0416 },
	{ "es-MX", 0x080A }, { "es-AR", 0x2C0A }, { "ru-RU", 0x0419 }, { "", 0x007F },
};
static int igual_w(const WCHAR *w, const char *a)
{
	for (; *w && *a; w++, a++) {
		u32 x = *w, y = (u8)*a;
		if (x >= 'A' && x <= 'Z') x += 32;
		if (y >= 'A' && y <= 'Z') y += 32;
		if (x != y)
			return 0;
	}
	return *w == 0 && *a == 0;
}
/* el LCID de un nombre (NULL: el del usuario; «»: el invariante); 0 si no se conoce */
static u32 lcid_de(const WCHAR *n)
{
	u32 k;
	if (!n || igual_w(n, "!x-sys-default-locale"))
		return 0x0C0A;
	for (k = 0; k < sizeof locales / sizeof locales[0]; k++)
		if (igual_w(n, locales[k].n))
			return locales[k].lcid;
	return 0;
}
API(u32) LocaleNameToLCID(const WCHAR *n, u32 fl)
{
	u32 r = lcid_de(n);
	(void)fl;
	if (!r)
		pon_error(87);
	return r;
}
API(i32) LCIDToLocaleName(u32 lc, WCHAR *d, i32 cabe, u32 fl)
{
	u32 k;
	const char *n = 0;
	(void)fl;
	if (lc == 0x0400 || lc == 0x0800 || lc == 0)
		lc = 0x0C0A;
	for (k = 0; k < sizeof locales / sizeof locales[0] && !n; k++)
		if (locales[k].lcid == lc)
			n = locales[k].n;
	if (!n) {
		pon_error(87);
		return 0;
	}
	if (!cabe)
		return strlen(n) + 1;
	if ((i32)strlen(n) + 1 > cabe) {
		pon_error(122);
		return 0;
	}
	for (k = 0; n[k]; k++)
		d[k] = (u8)n[k];
	d[k] = 0;
	return k + 1;
}
API(i32) GetUserDefaultLocaleName(WCHAR *d, i32 cabe) { return LCIDToLocaleName(0x0C0A, d, cabe, 0); }
API(i32) GetSystemDefaultLocaleName(WCHAR *d, i32 cabe) { return LCIDToLocaleName(0x0C0A, d, cabe, 0); }
API(BOOL) IsValidLocaleName(const WCHAR *n) { return lcid_de(n) != 0; }
i32 WINAPI LCMapStringW(u32 lc, u32 fl, const WCHAR *s, i32 n, WCHAR *d, i32 cabe);
i32 WINAPI CompareStringW(u32 lc, u32 fl, const WCHAR *a, i32 na, const WCHAR *b, i32 nb);
i32 WINAPI GetLocaleInfoW(u32 lc, u32 t, WCHAR *d, i32 cabe);
API(i32) LCMapStringEx(const WCHAR *n, u32 fl, const WCHAR *s, i32 ns, WCHAR *d, i32 cabe, void *v, void *r, u32 h)
{
	(void)v; (void)r; (void)h;
	return LCMapStringW(lcid_de(n) ? lcid_de(n) : 0x0C0A, fl, s, ns, d, cabe);
}
API(i32) CompareStringEx(const WCHAR *n, u32 fl, const WCHAR *a, i32 na, const WCHAR *b, i32 nb, void *v, void *r, u32 h)
{
	(void)v; (void)r; (void)h;
	return CompareStringW(lcid_de(n) ? lcid_de(n) : 0x0C0A, fl, a, na, b, nb);
}
API(i32) GetLocaleInfoEx(const WCHAR *n, u32 t, WCHAR *d, i32 cabe) { return GetLocaleInfoW(lcid_de(n) ? lcid_de(n) : 0x0C0A, t, d, cabe); }
