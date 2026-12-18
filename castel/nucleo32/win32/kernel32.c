/* kernel32.c - WIN32.BIN: KERNEL32 sobre las llamadas de Hispa-Pentium. Se
 * comporta como el de Windows 98 (4.10) donde importa: los archivos y las
 * carpetas (con los números de error de Win32), las búsquedas con nombres
 * largos, la consola (por la llamada 1 y las teclas), la hora (FILETIME desde
 * 1601, sin husos), la memoria (monton.c), los módulos (cargador.c), los
 * recursos, los .INI, los átomos, el entorno, los procesos (lanzar y
 * esperar) y los hilos como en HW32 de Hispa-486: uno solo (CreateThread
 * corre el hilo entero antes de volver).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#include "k32.h"
#include "../hispac/letra_sistema.h"    /* (0.8.29) la letra del sistema, la 43: hl_letra_sistema() */

#define API(t) t WINAPI
u32 ultimo_error;

/* ---- la TEB ---- */
/* (JUEGOS) la del hilo que corre (cada hilo tiene la suya: FS) */
static inline u32 *teb_de_fs(void) { u32 *t; __asm__ volatile("movl %%fs:0x18, %0" : "=r"(t)); return t; }
#define TEB teb_de_fs()
void pon_error(u32 e) { TEB[0x34 / 4] = e; }
static u32 da_error(void) { return TEB[0x34 / 4]; }

/* los errores del núcleo, como los de Win32 */
u32 error_de(u32 r)
{
	switch (r) {
	case E_NO_HAY: return 2;              /* ERROR_FILE_NOT_FOUND */
	case E_SIN_DISCO: return 15;          /* ERROR_INVALID_DRIVE */
	case E_LLENO: return 4;               /* ERROR_TOO_MANY_OPEN_FILES */
	case E_MAL: return 6;
	case E_SIN_MEMORIA: return 8;
	case E_NO_VALE: return 87;
	case E_DISCO_LLENO: return 112;
	case E_YA_EXISTE: return 183;          /* ERROR_ALREADY_EXISTS */
	case E_EN_USO: return 32;              /* ERROR_SHARING_VIOLATION */
	case E_PROTEGIDO: return 5;            /* ERROR_ACCESS_DENIED */
	case E_NO_VACIA: return 145;
	case E_NOMBRE_MALO: return 123;
	case E_ES_CARPETA: return 5;
	case E_NO_CARPETA: return 3;           /* ERROR_PATH_NOT_FOUND */
	case E_DENEGADO: return 5;             /* (PROTEGE) ERROR_ACCESS_DENIED */
	}
	return 31;
}

/* ---- las letras: la 1252 (Windows) y la del núcleo (437 con las de Ventanas) ---- */
#include "datos.h"
void a437(char *d, const char *s, u32 cabe)
{
	u32 k;
	for (k = 0; s[k] && k + 1 < cabe; k++) {
		u8 c = s[k];
		d[k] = c < 128 ? c : t1252_437[c - 128];
		if (d[k] == '/')
			d[k] = '\\';
	}
	d[k] = 0;
}
void a1252(char *d, const char *s, u32 cabe)
{
	u32 k;
	for (k = 0; s[k] && k + 1 < cabe; k++) {
		u8 c = s[k];
		d[k] = c < 128 ? c : t437_1252[c - 128];
	}
	d[k] = 0;
}
/* de la 1252 a Unicode y al revés (lo de 80h a 9Fh, con su tabla) */
static const u16 u80[32] = { 0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F,
	0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178 };
u16 a_uni(u8 c) { return c >= 0x80 && c < 0xA0 ? u80[c - 0x80] : c; }
u8 de_uni(u16 w)
{
	int k;
	if (w < 0x80 || (w >= 0xA0 && w < 0x100))
		return (u8)w;
	for (k = 0; k < 32; k++)
		if (u80[k] == w)
			return 0x80 + k;
	return '?';
}
void de_w(char *d, const WCHAR *s, u32 cabe)
{
	u32 k;
	for (k = 0; s && s[k] && k + 1 < cabe; k++)
		d[k] = de_uni(s[k]);
	d[k] = 0;
}
void a_w(WCHAR *d, const char *s, u32 cabe)
{
	u32 k;
	for (k = 0; s[k] && k + 1 < cabe; k++)
		d[k] = a_uni(s[k]);
	d[k] = 0;
}

/* ---- los objetos (HANDLE) ---- */
/* (REPACK) en trozos de OBJ_TROZO (k32.h): el primero, aquí (con la
 * consola); los demás, del montón cuando se llenan los de antes */
static Obj trozo0[OBJ_TROZO];
Obj *obj_trozos[MAX_OBJ / OBJ_TROZO] = { trozo0 };
Obj obj_vacio;                  /* (el de un trozo que no hay: tipo 0, no se escribe) */
static int avisado_lleno;
/* (REPACK) la ruta entera con la que se abrió cada archivo (CreateFileA),
 * para NtQueryInformationFile (FileNameInformation) */
void ruta_entera(const char *r, char *d, u32 cabe);
void obj_pon_ruta(HANDLE h, const char *n)
{
	char e[300];
	Obj *o = obj(h);
	if (!o)
		return;
	if (o->ruta)
		m_soltar(o->ruta);
	ruta_entera(n, e, sizeof e);
	o->ruta = m_pedir(strlen(e) + 1);
	if (o->ruta)
		strcpy(o->ruta, e);
}
const char *obj_ruta_de(HANDLE h)
{
	Obj *o = obj(h);
	return o && o->tipo == O_ARCHIVO ? o->ruta : 0;
}
HANDLE nuevo_obj(int tipo)
{
	u32 i;
	for (i = 3; i < MAX_OBJ; i++) {
		Obj *t = obj_trozos[i / OBJ_TROZO];
		if (!t) {
			t = m_cero(OBJ_TROZO * sizeof(Obj));
			if (!t)
				break;
			obj_trozos[i / OBJ_TROZO] = t;
		}
		if (!t[i % OBJ_TROZO].tipo) {
			Obj *o = &t[i % OBJ_TROZO];
			if (o->ruta)
				m_soltar(o->ruta);
			memset(o, 0, sizeof *o);
			o->tipo = tipo;
			return (HANDLE)(0x1000 + i * 4);
		}
	}
	/* sin sitio: como Windows sin memoria para otro HANDLE; queda apuntado
	 * (una vez) en WIN32.LOG, que si no el programa falla sin decir por qué */
	if (!avisado_lleno) {
		void diag_apunta(const char *f, ...);
		avisado_lleno = 1;
		diag_apunta("no quedan HANDLE: los %u están en uso (el programa no ha cerrado los suyos)", MAX_OBJ - 3);
	}
	pon_error(8);                  /* ERROR_NOT_ENOUGH_MEMORY */
	return 0;
}
Obj *obj(HANDLE h)
{
	u32 v = (u32)h;
	if (v == (u32)-10) v = 0x1000;
	else if (v == (u32)-11) v = 0x1004;
	else if (v == (u32)-12) v = 0x1008;
	if (v < 0x1000 || ((v - 0x1000) & 3) || (v - 0x1000) / 4 >= MAX_OBJ)
		return 0;
	if (!objs_((v - 0x1000) / 4).tipo)
		return 0;
	return &objs_((v - 0x1000) / 4);
}

/* ---- las rutas ---- */
/* la carpeta de trabajo, «X:\UNA\OTRA» (en la 1252) */
void carpeta_de_trabajo(char *d, u32 cabe)
{
	char c[160];
	u32 l = sys_unidad(0);
	c[0] = 0;
	sys_carpeta_actual(c, sizeof c);
	if (c[0] && c[0] != '\\') {
		/* (sin la barra delante) */
		memmove(c + 1, c, strlen(c) + 1);
		c[0] = '\\';
	}
	{
		char t[170];
		fmt(t, sizeof t, "%c:%s", (int)(ES_ERROR(l) || !l ? '?' : l), c[0] ? c : "\\");	/* (0.8.29) sin unidad de trabajo, «?» (antes «C») */
		a1252(d, t, cabe);
	}
}
/* la ruta entera (con su letra, sin «.» ni «..», con «\») */
void ruta_entera(const char *r, char *d, u32 cabe)
{
	char t[400], *p, *q;
	char partes[32][64];
	int n = 0, k;
	if (!r)
		r = "";
	if (r[0] && r[1] == ':') {
		if (r[2] == '\\' || r[2] == '/')
			fmt(t, sizeof t, "%s", r);
		else {
			char c[200];
			carpeta_de_trabajo(c, sizeof c);
			if (mayus(c[0]) == mayus(r[0]))
				fmt(t, sizeof t, "%s\\%s", c, r + 2);
			else
				fmt(t, sizeof t, "%c:\\%s", r[0], r + 2);
		}
	} else if (r[0] == '\\' || r[0] == '/') {
		char c[200];
		carpeta_de_trabajo(c, sizeof c);
		fmt(t, sizeof t, "%c:%s", c[0], r);
	} else {
		char c[200];
		carpeta_de_trabajo(c, sizeof c);
		fmt(t, sizeof t, "%s\\%s", c, r);
	}
	for (p = t; *p; p++)
		if (*p == '/')
			*p = '\\';
	/* trocear lo de detrás de «X:» */
	p = t + 2;
	while (*p) {
		while (*p == '\\')
			p++;
		if (!*p)
			break;
		q = p;
		while (*q && *q != '\\')
			q++;
		k = q - p;
		if (k == 1 && p[0] == '.')
			;
		else if (k == 2 && p[0] == '.' && p[1] == '.') {
			if (n)
				n--;
		} else if (n < 32) {
			if (k > 63)
				k = 63;
			memcpy(partes[n], p, k);
			partes[n][k] = 0;
			n++;
		}
		p = q;
	}
	{
		u32 o = 0;
		char res[400];
		res[o++] = mayus(t[0]);
		res[o++] = ':';
		if (!n)
			res[o++] = '\\';
		for (k = 0; k < n && o + 66 < sizeof res; k++) {
			res[o++] = '\\';
			strcpy(res + o, partes[k]);
			o += strlen(partes[k]);
		}
		res[o] = 0;
		copia_n(d, res, cabe);
	}
}

/* ---- buscar un nombre en su carpeta ---- */
static int casa(const char *p, const char *n)
{
	/* los comodines de Windows: * y ?, sin distinguir mayúsculas; «*.*» vale para todo */
	if (!strcmp(p, "*.*") || !strcmp(p, "*"))
		return 1;
	for (; *p; p++, n++) {
		if (*p == '*') {
			p++;
			if (!*p)
				return 1;
			if (*p == '.' && !strcmp(p, ".*"))
				return 1;
			for (; *n; n++)
				if (casa(p, n))
					return 1;
			return casa(p, n);
		}
		if (*p == '?') {
			if (!*n) {
				/* «?» al final puede no ser nada */
				continue;
			}
			continue;
		}
		if (mayus(*p) != mayus(*n)) {
			if (*p == '.' && !*n && (!p[1] || !strcmp(p + 1, "*")))
				return 1;
			return 0;
		}
	}
	return !*n;
}

/* parte «X:\A\B\patrón» en la carpeta (de la del núcleo) y el patrón */
static void partir(const char *ruta, char *carpeta, u32 cc, char *patron, u32 cp)
{
	char e[300], *b;
	ruta_entera(ruta, e, sizeof e);
	b = strrchr(e, '\\');
	if (!b) {
		copia_n(carpeta, e, cc);
		patron[0] = 0;
		return;
	}
	copia_n(patron, b + 1, cp);
	if (b == e + 2)
		b[1] = 0;
	else
		*b = 0;
	{
		char t[300];
		a437(t, e, sizeof t);
		copia_n(carpeta, t, cc);
	}
}

/* lee la entrada siguiente de una carpeta abierta: nombre (el largo, o el
 * corto) en la 1252 */
static int siguiente(u32 m, Entrada *en, char *largo, char *corto)
{
	char l[260];
	for (;;) {
		l[0] = 0;
		if (sys_entrada_larga(m, en, l) != 1)
			return 0;
		if (en->atributos & 8)
			continue;            /* la etiqueta del volumen */
		a1252(corto, en->nombre, 14);
		if (l[0])
			a1252(largo, l, 260);
		else
			strcpy(largo, corto);
		return 1;
	}
}

/* la entrada de esa ruta (falso si no está); con la raíz, una de mentira */
int entrada_de(const char *ruta, Entrada *en, char *largo)
{
	char carpeta[300], patron[260], corto[14];
	u32 m;
	partir(ruta, carpeta, sizeof carpeta, patron, sizeof patron);
	memset(en, 0, sizeof *en);
	if (!patron[0]) {
		en->atributos = 0x10;
		if (largo)
			strcpy(largo, "");
		return 1;
	}
	m = sys_abrir(carpeta, 0);
	if (ES_ERROR(m))
		return 0;
	{
		char l[260];
		while (siguiente(m, en, l, corto))
			if (!stricmp_(l, patron) || !stricmp_(corto, patron)) {
				if (largo)
					strcpy(largo, l);
				sys_cerrar(m);
				return 1;
			}
	}
	sys_cerrar(m);
	return 0;
}

/* ---- la hora ---- */
/* días desde el 1-1-1601 */
static u32 dias_de(u32 a, u32 m, u32 d)
{
	static const u16 acum[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	u32 y = a - 1601, n = y * 365 + y / 4 - y / 100 + y / 400 + acum[m - 1] + d - 1;
	if (m > 2 && ((a % 4 == 0 && a % 100) || a % 400 == 0))
		n++;
	return n;
}
typedef struct { u16 a, m, ds, d, h, mi, s, ms; } SYSTEMTIME;
typedef struct { u32 lo, hi; } FILETIME;
static void ft_de(u64 v, FILETIME *f) { f->lo = (u32)v; f->hi = (u32)(v >> 32); }
static u64 v_de(const FILETIME *f) { return ((u64)f->hi << 32) | f->lo; }
static u64 hx_div64(u64 n, u32 d)
{
	u32 hi = (u32)(n >> 32), lo = (u32)n, qh, ql, r;
	qh = hi / d; r = hi % d;
	__asm__("divl %4" : "=a"(ql), "=d"(r) : "a"(lo), "d"(r), "rm"(d));
	return ((u64)qh << 32) | ql;
}
static u64 st_a_v(const SYSTEMTIME *s)
{
	u64 dias = dias_de(s->a < 1601 ? 1601 : s->a, s->m ? s->m : 1, s->d ? s->d : 1);
	u64 seg = dias * 86400 + s->h * 3600 + s->mi * 60 + s->s;
	return seg * 10000000ull + s->ms * 10000ull;
}
static void v_a_st(u64 v, SYSTEMTIME *s)
{
	u64 seg = hx_div64(v, 10000000);
	u32 dias = (u32)hx_div64(seg, 86400), r = (u32)(seg - (u64)dias * 86400), a = 1601, m;
	static const u8 dm[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	s->ms = (u16)((u32)(v - seg * 10000000ull) / 10000);
	s->ds = (dias + 1) % 7;          /* el 1-1-1601 fue lunes */
	for (;;) {
		u32 n = ((a % 4 == 0 && a % 100) || a % 400 == 0) ? 366 : 365;
		if (dias < n)
			break;
		dias -= n;
		a++;
	}
	for (m = 0; m < 12; m++) {
		u32 n = dm[m] + (m == 1 && ((a % 4 == 0 && a % 100) || a % 400 == 0));
		if (dias < n)
			break;
		dias -= n;
	}
	s->a = a; s->m = m + 1; s->d = dias + 1;
	s->h = r / 3600; s->mi = r / 60 % 60; s->s = r % 60;
}
static void fat_a_st(u16 fe, u16 ho, SYSTEMTIME *s)
{
	memset(s, 0, sizeof *s);
	s->a = 1980 + (fe >> 9); s->m = (fe >> 5) & 15; s->d = fe & 31;
	if (!s->m) s->m = 1;
	if (!s->d) s->d = 1;
	s->h = ho >> 11; s->mi = (ho >> 5) & 63; s->s = (ho & 31) * 2;
}
static void ahora(SYSTEMTIME *s)
{
	u32 f = sys_dato(10);
	static u32 base_tic, base_f;
	u32 t = sys_tics();
	fat_a_st(f >> 16, f & 0xFFFF, s);
	if (f != base_f) { base_f = f; base_tic = t; }
	s->ms = (u16)(((t - base_tic) * 10) % 1000);
	s->ds = (dias_de(s->a, s->m, s->d) + 1) % 7;
}
u32 tics_ms(void) { return sys_tics() * 10; }

/* ---- el proceso ---- */
char linea_ordenes[700];   /* (INSTALA) eran 400 */
static WCHAR linea_w[700];   /* (INSTALA) */
static char *entorno;
static WCHAR *entorno_w;
extern void (*al_salir_user)(void);
/* (0.8.30, HL) por qué se acaba (lo dice quien llama a w32_salir_por) y la
 * pila de quien lo pidió: WIN32.LOG lo apunta, una línea («ACABA: ...») */
static const char *salida_por;
static u32 salida_esp;
void w32_salir_por(const char *por, u32 c, u32 esp)
{
	if (!salida_por) {
		salida_por = por;
		salida_esp = esp;
	}
	w32_salir(c);
}
void w32_salir(u32 c)
{
	static int saliendo;
	if (k_hilos) {
		/* (JUEGOS) como Windows: los otros hilos acaban antes que las DLL */
		u32 n = gc_suelta_todo();
		sc(183, 8, 0, 0);
		gc_retoma(n ? n : 1);
	}
	if (!saliendo) {
		void registro_guarda(void);
		void diag_fin(const char *por, u32 c, u32 esp);
		saliendo = 1;
		diag_fin(salida_por, c, salida_esp);
		mods_acabar();
		registro_guarda();          /* (JUEGOS) lo que haya cambiado del registro */
		cerrar_todo();
		if (al_salir_user)
			al_salir_user();
	}
	sys_salir(c);
}
API(void) ExitProcess(u32 c)
{
	traza("ExitProcess(%u)", c);
	w32_salir_por("ExitProcess", c, (u32)__builtin_frame_address(0));
}
API(BOOL) TerminateProcess(HANDLE h, u32 c)
{
	BOOL proceso_acaba(HANDLE h, u32 c);
	if (h == (HANDLE)-1)
		w32_salir_por("TerminateProcess (el suyo)", c, (u32)__builtin_frame_address(0));
	{
		void diag_apunta(const char *f, ...);
		Obj *o = obj(h);
		diag_nota("TerminateProcess de otro proceso (%u) con el código %u", o ? o->a : 0, c);
	}
	return proceso_acaba(h, c);      /* (HL-ANTOLOGÍA) un hijo: procesos.c */
}
API(HANDLE) GetCurrentProcess(void) { return (HANDLE)-1; }
API(u32) GetCurrentProcessId(void) { return sys_tarea(); }
API(HMODULE) GetModuleHandleA(const char *n)
{
	Modulo *m;
	if (!n)
		return (HMODULE)mod_exe->base;
	m = mod_por_nombre(n);
	if (!m) {
		/* sin «.DLL»... o el propio .EXE por su nombre */
		char b[40];
		const char *p = strrchr(n, '\\');
		copia_n(b, p ? p + 1 : n, sizeof b);
		if (!stricmp_(b, mod_exe->nombre))
			return (HMODULE)mod_exe->base;
		pon_error(126);
		return 0;
	}
	return (HMODULE)m->base;
}
API(HMODULE) GetModuleHandleW(const WCHAR *n)
{
	char b[160];
	if (!n)
		return GetModuleHandleA(0);
	de_w(b, n, sizeof b);
	return GetModuleHandleA(b);
}
API(u32) GetModuleFileNameA(HMODULE h, char *d, u32 n)
{
	Modulo *m = mod_de(h);
	if (!m || !n)
		return 0;
	copia_n(d, m->es_exe ? ruta_exe : m->ruta, n);
	return strlen(d);
}
API(u32) GetModuleFileNameW(HMODULE h, WCHAR *d, u32 n)
{
	char b[200];
	u32 r = GetModuleFileNameA(h, b, sizeof b);
	if (!n)
		return 0;
	a_w(d, b, n);
	return r < n ? r : n - 1;
}
/* (AUDITORÍA 0.8.26, [1]) LoadLibraryEx con sus banderas: las de «solo
 * mirar» (AS_DATAFILE, _EXCLUSIVE, AS_IMAGE_RESOURCE, DONT_RESOLVE_DLL_
 * REFERENCES) la ponen en memoria sin importar ni llamar a su entrada, para
 * leer sus recursos (iconos, versión) sin ejecutar nada de ella */
static HMODULE carga_lib(const char *n, u32 b)
{
	int f = 0;
	Modulo *m;
	if (!n) {
		pon_error(87);
		return 0;
	}
	m = mod_cargar_ex(n, b, &f);
	traza("LoadLibraryExA(%s, 0x%x) = %x", n, b, m ? m->base : 0);
	if (!m) {
		void diag_apunta(const char *f, ...);   /* (JUEGOS) */
		diag_apunta("LoadLibrary(%s): %s", n, f == 1 ? "no se encuentra" : f == 4 ? "le falta una DLL" : f == 3 ? "no hay memoria" : f == 5 ? "su DllMain ha fallado" : "no es una DLL de 32 bits");
		pon_error(f == 1 ? 126 : f == 5 ? 1114 : 193);     /* (REPACK) 1114: ERROR_DLL_INIT_FAILED */
		return 0;
	}
	return (HMODULE)m->base;
}
API(HMODULE) LoadLibraryA(const char *n) { return carga_lib(n, 0); }
API(HMODULE) LoadLibraryW(const WCHAR *n)
{
	char b[200];
	if (!n)
		return carga_lib(0, 0);
	de_w(b, n, sizeof b);
	return LoadLibraryA(b);
}
API(HMODULE) LoadLibraryExA(const char *n, HANDLE f, u32 b) { (void)f; return carga_lib(n, b); }
API(HMODULE) LoadLibraryExW(const WCHAR *n, HANDLE f, u32 b)
{
	char a[200];
	(void)f;
	if (!n)
		return carga_lib(0, b);
	de_w(a, n, sizeof a);
	return carga_lib(a, b);
}
API(BOOL) FreeLibrary(HMODULE h)
{
	Modulo *m = mod_de(h);
	if (m && h)
		mod_soltar(m);
	return TRUE;
}
API(void *) GetProcAddress(HMODULE h, const char *n)
{
	Modulo *m = mod_de(h);
	void *p = m ? mod_funcion(m, n) : 0;
	if ((u32)n < 0x10000)
		traza("GetProcAddress(%s, #%u) = %x", m ? m->nombre : "?", (u32)n, (u32)p);
	else
		traza("GetProcAddress(%s, %s) = %x", m ? m->nombre : "?", n, (u32)p);
	if (!p) {
		void diag_getprocaddress(const char *dll, const char *f);   /* (JUEGOS) */
		char num[12];
		if ((u32)n < 0x10000)
			fmt(num, sizeof num, "#%u", (u32)n);
		diag_getprocaddress(m ? m->nombre : "?", (u32)n < 0x10000 ? num : n);
		pon_error(127);
	}
	return p;
}
API(char *) GetCommandLineA(void) { return linea_ordenes; }
API(WCHAR *) GetCommandLineW(void)
{
	if (!linea_w[0])
		a_w(linea_w, linea_ordenes, 700);
	return linea_w;
}
typedef struct { u32 cb; char *res, *escritorio, *titulo; u32 x, y, xs, ys, xc, yc, relleno, fl; u16 show, cbr2; void *r2; HANDLE in, out, err; } STARTUPINFOA;
API(void) GetStartupInfoA(STARTUPINFOA *s)
{
	memset(s, 0, sizeof *s);
	s->cb = sizeof *s;
	s->titulo = ruta_exe;
	s->show = 1;
	s->in = (HANDLE)-10;
	s->out = (HANDLE)-11;
	s->err = (HANDLE)-12;
}
API(void) GetStartupInfoW(STARTUPINFOA *s) { GetStartupInfoA(s); s->titulo = 0; }
/* (INSTALA) Windows 98 (4.10), o un XP SP3 para un programa en Unicode
 * (instala.c, version_win) */
void version_win(u32 *v, const char **csd);
API(u32) GetVersion(void)
{
	u32 v[6];
	const char *c;
	version_win(v, &c);
	return v[3] == 2 ? v[0] | (v[1] << 8) | (v[2] << 16) : 0xC0000000u | v[0] | (v[1] << 8);
}
typedef struct { u32 tam, mayor, menor, comp, plat; char csd[128]; } OSVERSIONINFOA;
/* OSVERSIONINFO(EX): tam, mayor, menor, compilación, plataforma, el texto
 * (128 o 256 caracteres) y, si es EX (156 o 284 octetos), el service pack,
 * la suite y el tipo (VER_NT_WORKSTATION) */
static BOOL version_ex(u8 *p, int ancho)
{
	u32 v[6], tam, txt = ancho ? 256 : 128;   /* (128 caracteres) */
	const char *c;
	if (!p)
		return FALSE;
	tam = *(u32 *)p;
	if (tam != 20 + txt && tam != 20 + txt + 8) {
		pon_error(122);              /* ERROR_INSUFFICIENT_BUFFER */
		return FALSE;
	}
	version_win(v, &c);
	((u32 *)p)[1] = v[0];
	((u32 *)p)[2] = v[1];
	((u32 *)p)[3] = v[3] == 2 ? v[2] : (v[0] << 24 | v[1] << 16 | v[2]);
	((u32 *)p)[4] = v[3];
	memset(p + 20, 0, txt);
	if (ancho)
		a_w((WCHAR *)(p + 20), c, 128);
	else
		copia_n((char *)(p + 20), c, 128);
	if (tam == 20 + txt + 8) {
		*(u16 *)(p + 20 + txt) = (u16)v[4];
		*(u16 *)(p + 22 + txt) = (u16)v[5];
		*(u16 *)(p + 24 + txt) = v[3] == 2 ? 0x100 : 0;   /* VER_SUITE_SINGLEUSERTS */
		p[26 + txt] = 1;                                 /* VER_NT_WORKSTATION */
		p[27 + txt] = 0;
	}
	return TRUE;
}
API(BOOL) GetVersionExA(OSVERSIONINFOA *v) { return version_ex((u8 *)v, 0); }
API(BOOL) GetVersionExW(u32 *v) { return version_ex((u8 *)v, 1); }

/* el entorno: lo de siempre y lo de ENTORNO.TXT (carpeta de Win32) */
/* (AUDITORÍA 0.8.25, B4) la carpeta temporal: <carpeta del usuario>\TEMP
 * (hecha si no está), que solo ve y escribe él; antes, la raíz de la unidad
 * del sistema, de todos: otro usuario podía cambiar a mitad el is-XXXXX.tmp
 * de un instalador de Inno. Sin carpeta del usuario, la raíz, como antes.
 * Con la barra al final si «barra» */
/* (AUDITORÍA 0.8.26, B4) si no se puede hacer su TEMP (el disco lleno, de
 * solo lectura...), su carpeta misma (también solo suya) y no la raíz, que
 * es de todos; y se apunta en WIN32.LOG, una vez. Solo sin carpeta del
 * usuario (sin cuentas: todo es de todos), la raíz */
extern char carpeta_usuario[128];
void carpeta_temp(char *d, u32 cabe, int barra)
{
	static int avisado;
	void diag_apunta(const char *f, ...);
	Entrada e;
	if (carpeta_usuario[0]) {
		char c4[160];
		fmt(d, cabe, "%sTEMP", carpeta_usuario);
		if (!entrada_de(d, &e, 0)) {
			a437(c4, d, sizeof c4);
			sys_crear_carpeta(c4);
		}
		if (entrada_de(d, &e, 0) && (e.atributos & 0x10)) {
			if (barra)
				fmt(d, cabe, "%sTEMP\\", carpeta_usuario);
			return;
		}
		if (!avisado) {
			avisado = 1;
			diag_apunta("TEMP: no se ha podido hacer %s; los temporales van a %s", d, carpeta_usuario);
		}
		copia_n(d, carpeta_usuario, cabe);
		if (!barra && strlen(d) > 3 && d[strlen(d) - 1] == '\\')
			d[strlen(d) - 1] = 0;
		return;
	}
	/* (0.8.29, COMPROBACIÓN 0.8.28 de Claude 1) la raíz de la unidad del
	 * SISTEMA (antes la de la carpeta de Win32, que puede ser la del
	 * programa: un CD o una memoria; y «C» si no había) */
	fmt(d, cabe, "%c:\\", hl_letra_sistema());
}
void prepara_entorno(void)
{
	char t[1200], *p;
	u32 o = 0, m, n;
	char exe_dir[160], c[200];
	copia_n(exe_dir, ruta_exe, sizeof exe_dir);
	p = strrchr(exe_dir, '\\');
	if (p)
		*p = 0;
	o += fmt(t + o, sizeof t - o, "COMSPEC=%c:\\ORDENES.BIN", hl_letra_sistema()) + 1;	/* (0.8.29) la del sistema */
	o += fmt(t + o, sizeof t - o, "PATH=%s;%s", exe_dir, carpeta_w32) + 1;
	carpeta_temp(c, sizeof c, 0);       /* (AUDITORÍA 0.8.25, B4) la del usuario */
	o += fmt(t + o, sizeof t - o, "TEMP=%s", c) + 1;
	o += fmt(t + o, sizeof t - o, "TMP=%s", c) + 1;
	o += fmt(t + o, sizeof t - o, "WINDIR=%s", carpeta_w32) + 1;
	if (o > 0 && t[o - 2] == '\\') { t[o - 2] = 0; o--; }
	{
		/* (la de los .INC de FASM, si está al lado del programa) */
		Entrada e;
		fmt(c, sizeof c, "%s\\INCLUDE", exe_dir);
		if (entrada_de(c, &e, 0) && (e.atributos & 0x10))
			o += fmt(t + o, sizeof t - o, "INCLUDE=%s", c) + 1;
	}
	fmt(c, sizeof c, "%sENTORNO.TXT", carpeta_w32);
	{
		char k[160];
		a437(k, c, sizeof k);
		m = sys_abrir(k, 0);
	}
	if (!ES_ERROR(m)) {
		char b[800];
		n = sys_leer(m, b, sizeof b - 1);
		sys_cerrar(m);
		if (!ES_ERROR(n)) {
			char *l = b;
			b[n] = 0;
			while (*l) {
				char *f = l;
				while (*f && *f != '\r' && *f != '\n')
					f++;
				if (*f)
					*f++ = 0;
				if (strchr(l, '=') && *l != ';' && o + strlen(l) + 2 < sizeof t) {
					strcpy(t + o, l);
					o += strlen(l) + 1;
				}
				while (*f == '\r' || *f == '\n')
					f++;
				l = f;
			}
		}
	}
	t[o++] = 0;
	entorno = m_pedir(o + 512);
	memcpy(entorno, t, o);
}
static u32 largo_entorno(const char *e)
{
	const char *p = e;
	while (*p)
		p += strlen(p) + 1;
	return p - e + 1;
}
API(char *) GetEnvironmentStrings(void) { return entorno; }
API(char *) GetEnvironmentStringsA(void) { return entorno; }
API(WCHAR *) GetEnvironmentStringsW(void)
{
	u32 n = largo_entorno(entorno), k;
	m_soltar(entorno_w);
	entorno_w = m_pedir(n * 2);
	for (k = 0; k < n; k++)
		entorno_w[k] = a_uni(entorno[k]);
	return entorno_w;
}
API(BOOL) FreeEnvironmentStringsA(char *p) { (void)p; return TRUE; }
API(BOOL) FreeEnvironmentStringsW(WCHAR *p) { (void)p; return TRUE; }
static char *busca_var(const char *n)
{
	char *p = entorno;
	u32 l = strlen(n);
	while (*p) {
		if (!strnicmp_(p, n, l) && p[l] == '=')
			return p;
		p += strlen(p) + 1;
	}
	return 0;
}
API(u32) GetEnvironmentVariableA(const char *n, char *d, u32 cabe)
{
	char *p = busca_var(n);
	u32 l;
	if (!p) {
		pon_error(203);
		if (d && cabe)
			d[0] = 0;
		return 0;
	}
	p += strlen(n) + 1;
	l = strlen(p);
	if (!d || l + 1 > cabe)
		return l + 1;
	strcpy(d, p);
	return l;
}
API(u32) GetEnvironmentVariableW(const WCHAR *n, WCHAR *d, u32 cabe)
{
	char a[100], b[600];
	u32 r;
	de_w(a, n, sizeof a);
	r = GetEnvironmentVariableA(a, b, sizeof b);
	if (!r || r >= sizeof b)
		return r;
	if (!d || r + 1 > cabe)
		return r + 1;
	a_w(d, b, cabe);
	return r;
}
API(BOOL) SetEnvironmentVariableA(const char *n, const char *v)
{
	char *p = busca_var(n), *nuevo;
	u32 t = largo_entorno(entorno), l;
	if (p) {
		l = strlen(p) + 1;
		memmove(p, p + l, entorno + t - (p + l));
		t -= l;
	}
	if (!v)
		return TRUE;
	l = strlen(n) + strlen(v) + 2;
	nuevo = m_pedir(t + l);
	memcpy(nuevo, entorno, t - 1);
	fmt(nuevo + t - 1, l, "%s=%s", n, v);
	nuevo[t - 1 + l] = 0;
	m_soltar(entorno);
	entorno = nuevo;
	return TRUE;
}
API(BOOL) SetEnvironmentVariableW(const WCHAR *n, const WCHAR *v)      /* (HL) */
{
	char a[128], b[512];
	if (!n) {
		pon_error(87);
		return FALSE;
	}
	de_w(a, n, sizeof a);
	if (v)
		de_w(b, v, sizeof b);
	return SetEnvironmentVariableA(a, v ? b : 0);
}
API(u32) ExpandEnvironmentStringsA(const char *s, char *d, u32 cabe)
{
	char t[1024];
	u32 o = 0;
	while (*s && o + 1 < sizeof t) {
		if (*s == '%') {
			const char *f = strchr(s + 1, '%');
			if (f) {
				char n[64], v[400];
				u32 l = f - s - 1;
				if (l < sizeof n) {
					memcpy(n, s + 1, l);
					n[l] = 0;
					if (GetEnvironmentVariableA(n, v, sizeof v)) {
						copia_n(t + o, v, sizeof t - o);
						o += strlen(t + o);
						s = f + 1;
						continue;
					}
				}
			}
		}
		t[o++] = *s++;
	}
	t[o] = 0;
	if (d && cabe > o)
		strcpy(d, t);
	return o + 1;
}

/* ---- los errores y lo del depurador ---- */
API(u32) GetLastError(void) { return da_error(); }
API(void) SetLastError(u32 e) { pon_error(e); }
API(u32) SetErrorMode(u32 m) { static u32 v; u32 a = v; v = m; return a; }
API(BOOL) IsDebuggerPresent(void) { return FALSE; }
API(void) OutputDebugStringA(const char *s) { traza("depuración: %s", s); }
/* (JUEGOS) SetUnhandledExceptionFilter, RaiseException, RtlUnwind, IsBad*Ptr...: seh.c */
API(BOOL) IsProcessorFeaturePresent(u32 f) { return f == 0 || f == 2 || f == 3; }  /* FPU, RDTSC... */
API(void) SetHandleCount(u32 n) { (void)n; }
/* (0.8.30, HL) AreFileApisANSI y SetFileApisToANSI/OEM: los nombres de los
 * archivos de las funciones «A» van en la 1252 (ANSI). Se guarda lo que pida
 * el programa (la biblioteca de C de Visual C++ 2015 en adelante lo pregunta
 * por GetProcAddress), pero los nombres siguen en la 1252 */
static int apis_oem;
API(BOOL) AreFileApisANSI(void) { return !apis_oem; }
API(void) SetFileApisToANSI(void) { apis_oem = 0; }
API(void) SetFileApisToOEM(void) { apis_oem = 1; }
/* (SONIDO) Beep: un tono de verdad (cuadrado, suave), por un canal propio; sin
 * tarjeta, solo el tiempo */
API(BOOL) Beep(u32 f, u32 d)
{
	static i16 b[2 * 960];
	u32 c, hechas = 0, total, fase = 0, paso, k;
	if (f < 37 || f > 32767 || d > 60000)
		return FALSE;
	c = sc(190, 48000, 2 | 16 << 8, 0);
	if (ES_ERROR(c) || c > 64) {
		sys_dormir(d / 10);
		return TRUE;
	}
	total = 48 * d;
	paso = f * 89478u + f * 485u / 1000u;     /* (2^32 / 48.000 por hercio) */
	while (hechas < total) {
		u32 n = total - hechas > 960 ? 960 : total - hechas;
		for (k = 0; k < n; k++, fase += paso)
			b[2 * k] = b[2 * k + 1] = (fase & 0x80000000u) ? -6000 : 6000;
		if (sc(191, c, LIN(b), n * 4) != n * 4)
			break;
		hechas += n;
	}
	sc(192, c, 5, 0);
	sc(192, c, 0, 0);
	return TRUE;
}
API(void) InitializeSListHead(void *p) { memset(p, 0, 8); }
API(u32) GetTickCount(void) { return tics_ms(); }
API(u64) GetTickCount64(void) { return tics_ms(); }
static u64 rdtsc(void) { u32 a, d; __asm__ volatile("rdtsc" : "=a"(a), "=d"(d)); return ((u64)d << 32) | a; }
static u32 tsc_hz;
static void mide_tsc(void)
{
	u32 t;
	u64 a, b;
	if (tsc_hz)
		return;
	t = sys_tics();
	while (sys_tics() == t)
		;
	a = rdtsc();
	t = sys_tics();
	while (sys_tics() < t + 5)
		;
	b = rdtsc();
	tsc_hz = (u32)((b - a) * 20);       /* 5 tics = 50 ms */
	if (!tsc_hz)
		tsc_hz = 1;
}
/* (JUEGOS) el contador fino: en microsegundos (1 MHz), con los tics del
 * núcleo (10 ms, que no se adelantan ni se atrasan) y, entre tic y tic, lo
 * que ha corrido el TSC (con su ritmo medido en los tics de antes); nunca
 * va hacia atrás. Así un juego que mide sus cuadros con él va bien aunque
 * el TSC no corra igual que el reloj (QEMU, ahorro de energía). */
static u32 qpc_tic, qpc_hz = 0;
static u64 qpc_tsc, qpc_ult, qpc_ref_tsc;
static u32 qpc_ref_tic;
static u64 contador_us(void)
{
	u32 t;
	/* (MULTIMEDIA) con un núcleo de la 0.8.15: su reloj en µs (el TSC
	 * apuntado en cada tic, en la interrupción: fino de verdad, aunque no se
	 * pregunte a menudo) */
	if (sys_mm())
		return sys_reloj_us();
	t = sys_tics();
	u64 x = rdtsc(), us;
	if (!qpc_ref_tic && !qpc_ref_tsc) {
		qpc_ref_tic = t;
		qpc_ref_tsc = x;
	}
	if (t != qpc_tic) {
		/* un tic nuevo: el ritmo del TSC, desde el primero que se vio */
		if (t - qpc_ref_tic >= 2)
			qpc_hz = (u32)((x - qpc_ref_tsc) / (t - qpc_ref_tic));
		qpc_tic = t;
		qpc_tsc = x;
	}
	us = (u64)t * 10000u;
	if (qpc_hz) {
		u64 dentro = (x - qpc_tsc) * 10000u / qpc_hz;
		us += dentro > 9999 ? 9999 : dentro;
	}
	if (us < qpc_ult)
		us = qpc_ult;
	qpc_ult = us;
	return us;
}
API(BOOL) QueryPerformanceFrequency(u64 *f) { (void)mide_tsc; *f = 1000000; return TRUE; }
API(BOOL) QueryPerformanceCounter(u64 *c) { *c = contador_us(); return TRUE; }
API(void) GetSystemTime(SYSTEMTIME *s) { ahora(s); }
API(void) GetLocalTime(SYSTEMTIME *s) { ahora(s); }
API(BOOL) SetLocalTime(const SYSTEMTIME *s) { (void)s; return TRUE; }
API(BOOL) SetSystemTime(const SYSTEMTIME *s) { (void)s; return TRUE; }
API(void) GetSystemTimeAsFileTime(FILETIME *f) { SYSTEMTIME s; ahora(&s); ft_de(st_a_v(&s), f); }
API(BOOL) FileTimeToSystemTime(const FILETIME *f, SYSTEMTIME *s) { v_a_st(v_de(f), s); return TRUE; }
API(BOOL) SystemTimeToFileTime(const SYSTEMTIME *s, FILETIME *f) { ft_de(st_a_v(s), f); return TRUE; }
API(BOOL) FileTimeToLocalFileTime(const FILETIME *a, FILETIME *b) { *b = *a; return TRUE; }
API(BOOL) LocalFileTimeToFileTime(const FILETIME *a, FILETIME *b) { *b = *a; return TRUE; }
API(i32) CompareFileTime(const FILETIME *a, const FILETIME *b) { u64 x = v_de(a), y = v_de(b); return x < y ? -1 : x > y; }
API(BOOL) FileTimeToDosDateTime(const FILETIME *f, u16 *fe, u16 *ho)
{
	SYSTEMTIME s;
	v_a_st(v_de(f), &s);
	if (s.a < 1980)
		s.a = 1980;
	*fe = ((s.a - 1980) << 9) | (s.m << 5) | s.d;
	*ho = (s.h << 11) | (s.mi << 5) | (s.s / 2);
	return TRUE;
}
API(BOOL) DosDateTimeToFileTime(u16 fe, u16 ho, FILETIME *f) { SYSTEMTIME s; fat_a_st(fe, ho, &s); ft_de(st_a_v(&s), f); return TRUE; }
API(u32) GetTimeZoneInformation(void *t) { memset(t, 0, 172); return 0; }
typedef struct { u16 arq, res; u32 pag; void *min, *max; u32 cpus_masc, ncpu, tipo, gran; u16 nivel, rev; } SYSTEM_INFO;
API(void) GetSystemInfo(SYSTEM_INFO *s)
{
	memset(s, 0, sizeof *s);
	s->pag = 4096; s->min = (void *)0x10000; s->max = (void *)0x7FFEFFFF;
	s->cpus_masc = 1; s->ncpu = 1; s->tipo = 586; s->gran = 0x10000; s->nivel = 5;
}
typedef struct { u32 tam, carga, fisica, fisica_libre, pag, pag_libre, virt, virt_libre; } MEMORYSTATUS;
/* (MEMORIA ALTA, 0.8.31; MEM-2 de Claude 1) con más de 2 GB, lo de 32 bits
 * se topa en 0x7FFFFFFF, como dice Microsoft que hace GlobalMemoryStatus
 * entre 2 y 4 GB: los juegos viejos lo leen con signo (con 3 GB salía
 * 0xC0000000, negativo) y física + pag daba la vuelta. La Ex da lo de verdad */
#define TOPE_GMS 0x7FFFFFFFu
static u32 tope_gms(u32 marcos) { return marcos >= TOPE_GMS / 4096 + 1 ? TOPE_GMS : marcos * 4096; }
API(void) GlobalMemoryStatus(MEMORYSTATUS *m)
{
	u32 libres = sys_dato(0), total = sys_dato(1);
	if (ES_ERROR(libres) || ES_ERROR(total))
		libres = total = 0;
	if (libres > total)
		libres = total;
	m->tam = sizeof *m;
	m->fisica = tope_gms(total); m->fisica_libre = tope_gms(libres);
	m->carga = total ? 100 - (u32)((u64)libres * 100 / total) : 0;
	m->pag = m->fisica; m->pag_libre = m->fisica_libre;
	m->virt = 0x7FFE0000; m->virt_libre = 0x60000000;
}
API(BOOL) GlobalMemoryStatusEx(u32 *m)
{
	u32 libres = sys_dato(0), total = sys_dato(1);
	m[1] = total ? 100 - libres * 100 / total : 0;
	m[2] = total * 4096; m[3] = 0; m[4] = libres * 4096; m[5] = 0;
	m[6] = m[2]; m[7] = 0; m[8] = m[4]; m[9] = 0;
	m[10] = 0x7FFE0000; m[11] = 0; m[12] = 0x60000000; m[13] = 0; m[14] = 0; m[15] = 0;
	return TRUE;
}

/* ---- las letras y los idiomas ---- */
API(u32) GetACP(void) { return 1252; }
API(u32) GetOEMCP(void) { return 437; }
API(u32) GetConsoleCP(void) { return 437; }
API(u32) GetConsoleOutputCP(void) { return 437; }
API(BOOL) SetConsoleCP(u32 c) { (void)c; return TRUE; }
API(BOOL) SetConsoleOutputCP(u32 c) { (void)c; return TRUE; }
API(BOOL) IsValidCodePage(u32 c) { return c == 1252 || c == 437 || c == 850 || c == 65001; }
API(BOOL) GetCPInfo(u32 c, u8 *i)
{
	(void)c;
	memset(i, 0, 20);
	*(u32 *)i = 1;
	i[4] = '?';
	return TRUE;
}
API(BOOL) IsDBCSLeadByte(u8 c) { (void)c; return FALSE; }
API(BOOL) IsDBCSLeadByteEx(u32 cp, u8 c) { (void)cp; (void)c; return FALSE; }
API(i32) MultiByteToWideChar(u32 cp, u32 fl, const char *s, i32 n, WCHAR *d, i32 cabe)
{
	i32 k, l;
	(void)fl;
	if (n < 0)
		n = strlen(s) + 1;
	if (cp == 65001) {
		/* UTF-8 */
		i32 o = 0;
		for (k = 0; k < n; ) {
			u8 c = s[k];
			u32 w;
			if (c < 0x80) { w = c; k++; }
			else if ((c & 0xE0) == 0xC0 && k + 1 < n) { w = ((c & 31) << 6) | (s[k + 1] & 63); k += 2; }
			else if ((c & 0xF0) == 0xE0 && k + 2 < n) { w = ((c & 15) << 12) | ((s[k + 1] & 63) << 6) | (s[k + 2] & 63); k += 3; }
			else { w = '?'; k++; }
			if (cabe) {
				if (o >= cabe) { pon_error(122); return 0; }
				d[o] = (WCHAR)w;
			}
			o++;
		}
		return o;
	}
	l = n;
	if (!cabe)
		return l;
	if (cabe < l) {
		pon_error(122);
		return 0;
	}
	for (k = 0; k < n; k++)
		d[k] = cp == 437 || cp == 1 ? a_uni(s[k] & 0x80 ? t437_1252[(u8)s[k] - 128] : s[k]) : a_uni(s[k]);
	return l;
}
API(i32) WideCharToMultiByte(u32 cp, u32 fl, const WCHAR *s, i32 n, char *d, i32 cabe, const char *def, BOOL *usado)
{
	i32 k, o = 0;
	(void)fl; (void)def;
	if (usado)
		*usado = FALSE;
	if (n < 0) {
		for (n = 0; s[n]; n++)
			;
		n++;
	}
	for (k = 0; k < n; k++) {
		u32 w = s[k];
		char b[3];
		int nb = 1;
		if (cp == 65001) {
			if (w < 0x80) b[0] = w;
			else if (w < 0x800) { b[0] = 0xC0 | (w >> 6); b[1] = 0x80 | (w & 63); nb = 2; }
			else { b[0] = 0xE0 | (w >> 12); b[1] = 0x80 | ((w >> 6) & 63); b[2] = 0x80 | (w & 63); nb = 3; }
		} else
			b[0] = de_uni(w);
		if (cabe) {
			int j;
			if (o + nb > cabe) { pon_error(122); return 0; }
			for (j = 0; j < nb; j++)
				d[o + j] = b[j];
		}
		o += nb;
	}
	return o;
}
API(i32) lstrlenA(const char *s) { return s ? (i32)strlen(s) : 0; }
API(i32) lstrlenW(const WCHAR *s) { i32 n = 0; if (s) while (s[n]) n++; return n; }
API(char *) lstrcpyA(char *d, const char *s) { return strcpy(d, s); }
API(char *) lstrcpynA(char *d, const char *s, i32 n) { if (n > 0) copia_n(d, s, n); return d; }
API(char *) lstrcatA(char *d, const char *s) { return strcat(d, s); }
API(WCHAR *) lstrcpyW(WCHAR *d, const WCHAR *s) { WCHAR *r = d; while ((*d++ = *s++)) ; return r; }
/* (0.8.24) lstrcmp(i) con un puntero nulo, como Windows: los dos nulos son
 * iguales y el nulo va antes que cualquier texto. FASMW compara así la ruta
 * de cada pestaña al abrir un archivo, y la de «Untitled» es nula: se caía
 * (EXCEPTION_ACCESS_VIOLATION en stricmp_, al leer de 0) */
#define NULOS_CMP(a, b) do { if (!(a) || !(b)) return (a) == (b) ? 0 : (a) ? 1 : -1; } while (0)
API(i32) lstrcmpA(const char *a, const char *b) { i32 r; NULOS_CMP(a, b); r = strcmp(a, b); return r < 0 ? -1 : r > 0; }
API(i32) lstrcmpiA(const char *a, const char *b) { i32 r; NULOS_CMP(a, b); r = stricmp_(a, b); return r < 0 ? -1 : r > 0; }
API(i32) lstrcmpW(const WCHAR *a, const WCHAR *b) { NULOS_CMP(a, b); while (*a && *a == *b) a++, b++; return *a < *b ? -1 : *a > *b; }
API(i32) lstrcmpiW(const WCHAR *a, const WCHAR *b) { NULOS_CMP(a, b); while (*a && mayus(*a) == mayus(*b)) a++, b++; return mayus(*a) < mayus(*b) ? -1 : mayus(*a) > mayus(*b); }
API(i32) MulDiv(i32 a, i32 b, i32 c)
{
	i64 r;
	if (!c)
		return -1;
	r = (i64)a * b;
	if ((r < 0) != (c < 0))
		r -= c / 2;
	else
		r += c / 2;
	{
		i64 q;
		int neg = 0;
		u64 ur, uc;
		if (r < 0) { neg = !neg; ur = -r; } else ur = r;
		if (c < 0) { neg = !neg; uc = -c; } else uc = c;
		q = (i64)hx_div64(ur, (u32)uc);
		return (i32)(neg ? -q : q);
	}
}
API(BOOL) GetStringTypeA(u32 lc, u32 t, const char *s, i32 n, u16 *d)
{
	i32 k;
	(void)lc;
	if (n < 0)
		n = strlen(s);
	for (k = 0; k < n; k++) {
		u8 c = s[k];
		u16 v = 0;
		if (t == 1) {
			if (c >= 'A' && c <= 'Z') v |= 1 | 0x100;
			if (c >= 'a' && c <= 'z') v |= 2 | 0x100;
			if (c >= 0xC0 && c != 0xD7 && c != 0xF7) v |= (c < 0xE0 ? 1 : 2) | 0x100;
			if (c >= '0' && c <= '9') v |= 4;
			if (c == ' ' || (c >= 9 && c <= 13)) v |= 8;
			if (c == ' ' || c == 9) v |= 0x40;
			if ((c >= '!' && c <= '/') || (c >= ':' && c <= '@') || (c >= '[' && c <= '`') || (c >= '{' && c <= '~')) v |= 0x10;
			if (c < 32 || c == 127) v |= 0x20;
			if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')) v |= 0x80;
		}
		d[k] = v;
	}
	return TRUE;
}
API(BOOL) GetStringTypeW(u32 t, const WCHAR *s, i32 n, u16 *d)
{
	char b[512];
	i32 k;
	if (n < 0)
		for (n = 0; s[n]; n++)
			;
	if (n > 511)
		n = 511;
	for (k = 0; k < n; k++)
		b[k] = de_uni(s[k]);
	return GetStringTypeA(0, t, b, n, d);
}
API(BOOL) GetStringTypeExA(u32 lc, u32 t, const char *s, i32 n, u16 *d) { return GetStringTypeA(lc, t, s, n, d); }
API(i32) LCMapStringA(u32 lc, u32 fl, const char *s, i32 n, char *d, i32 cabe)
{
	i32 k;
	(void)lc;
	if (n < 0)
		n = strlen(s) + 1;
	if (!cabe)
		return n;
	for (k = 0; k < n && k < cabe; k++)
		d[k] = fl & 0x200 ? mayus(s[k]) : fl & 0x100 ? minus(s[k]) : s[k];
	return k;
}
API(i32) LCMapStringW(u32 lc, u32 fl, const WCHAR *s, i32 n, WCHAR *d, i32 cabe)
{
	i32 k;
	(void)lc;
	if (n < 0)
		for (n = 0; s[n++]; )
			;
	if (!cabe)
		return n;
	for (k = 0; k < n && k < cabe; k++)
		d[k] = s[k] < 256 ? (WCHAR)(fl & 0x200 ? mayus(s[k]) : fl & 0x100 ? minus(s[k]) : s[k]) : s[k];
	return k;
}
API(i32) CompareStringA(u32 lc, u32 fl, const char *a, i32 na, const char *b, i32 nb)
{
	i32 k;
	(void)lc;
	if (na < 0) na = strlen(a);
	if (nb < 0) nb = strlen(b);
	for (k = 0; k < na && k < nb; k++) {
		int x = (u8)a[k], y = (u8)b[k];
		if (fl & 1) { x = mayus(x); y = mayus(y); }
		if (x != y)
			return x < y ? 1 : 3;
	}
	return na < nb ? 1 : na > nb ? 3 : 2;
}
API(i32) CompareStringW(u32 lc, u32 fl, const WCHAR *a, i32 na, const WCHAR *b, i32 nb)
{
	i32 k;
	(void)lc;
	if (na < 0) for (na = 0; a[na]; na++) ;
	if (nb < 0) for (nb = 0; b[nb]; nb++) ;
	for (k = 0; k < na && k < nb; k++) {
		u32 x = a[k], y = b[k];
		if (fl & 1) { x = x < 256 ? (u32)mayus(x) : x; y = y < 256 ? (u32)mayus(y) : y; }
		if (x != y)
			return x < y ? 1 : 3;
	}
	return na < nb ? 1 : na > nb ? 3 : 2;
}
API(u32) GetUserDefaultLCID(void) { return 0x0C0A; }     /* español (moderno) */
API(u32) GetSystemDefaultLCID(void) { return 0x0C0A; }
API(u32) GetThreadLocale(void) { extern u32 locale_del_hilo(void); return locale_del_hilo(); }   /* (INSTALA) SetThreadLocale: instala.c */
API(u16) GetUserDefaultLangID(void) { return 0x0C0A; }
API(u16) GetSystemDefaultLangID(void) { return 0x0C0A; }
API(u16) GetUserDefaultUILanguage(void) { return 0x0C0A; }
API(BOOL) IsValidLocale(u32 l, u32 f) { (void)l; (void)f; return TRUE; }
API(i32) GetLocaleInfoA(u32 lc, u32 t, char *d, i32 cabe)
{
	const char *v = "";
	char b[16];
	(void)lc;
	switch (t & 0xFFFF) {
	case 0x01: v = "0c0a"; break;                 /* LOCALE_ILANGUAGE */
	case 0x02: v = "Español"; break;
	case 0x03: v = "ESN"; break;
	case 0x0E: v = ","; break;                    /* LOCALE_SDECIMAL */
	case 0x0F: v = "."; break;                    /* LOCALE_STHOUSAND */
	case 0x10: v = "3;0"; break;
	case 0x14: v = "€"; break;
	case 0x1D: v = "/"; break;                    /* LOCALE_SDATE */
	case 0x1E: v = ":"; break;
	case 0x1F: v = "dd/MM/yyyy"; break;
	case 0x20: v = "d' de 'MMMM' de 'yyyy"; break;
	case 0x1004: v = "1252"; break;               /* LOCALE_IDEFAULTANSICODEPAGE */
	case 0x0B: v = "437"; break;                  /* LOCALE_IDEFAULTCODEPAGE */
	case 0x5A: v = "es"; break;
	case 0x5B: v = "ES"; break;
	default:
		fmt(b, sizeof b, "%u", 0);
		v = b;
	}
	if (!cabe)
		return strlen(v) + 1;
	copia_n(d, v, cabe);
	return strlen(d) + 1;
}
API(i32) GetLocaleInfoW(u32 lc, u32 t, WCHAR *d, i32 cabe)
{
	char b[64];
	i32 r = GetLocaleInfoA(lc, t, b, sizeof b);
	if (!cabe)
		return r;
	a_w(d, b, cabe);
	return r;
}

/* ---- (JUEGOS) los cerrojos, los eventos, los hilos y TLS: hilos.c ---- */

/* ---- los procesos ---- */
typedef struct { HANDLE proc, hilo; u32 pid, tid; } PROCESS_INFORMATION;
API(BOOL) CreateProcessA(const char *app, char *linea, void *a, void *b, BOOL her, u32 fl, void *ent, const char *dir, void *si, PROCESS_INFORMATION *pi)
{
	char prog[200], args[600], c1[200], c2[600], antes[200];   /* (INSTALA) los argumentos, hasta 511 (MAX_ARGS del núcleo) */
	char r1252[200];		/* (0.8.30, HL) la ruta del que se lanza, para WIN32.LOG */
	const char *p;
	u32 t, ficha = 0;
	HANDLE h;
	(void)a; (void)b; (void)her; (void)ent; (void)si;
	args[0] = 0;
	p = linea ? linea : "";
	/* el programa: «app» o lo primero de la línea */
	{
		u32 k = 0;
		while (*p == ' ')
			p++;
		if (*p == '"') {
			p++;
			while (*p && *p != '"' && k + 1 < sizeof prog)
				prog[k++] = *p++;
			if (*p == '"')
				p++;
		} else
			while (*p && *p != ' ' && k + 1 < sizeof prog)
				prog[k++] = *p++;
		prog[k] = 0;
		while (*p == ' ')
			p++;
		copia_n(args, p, sizeof args);
	}
	if (app)
		copia_n(prog, app, sizeof prog);
	/* (AUDITORÍA 0.8.25, B9) sin strcat sobre los búferes de 200: un
	 * programa de 199 letras se salía 4 octetos con «.EXE», y la carpeta
	 * del programa más el nombre, hasta 200 */
	if (!strchr(prog, '.') && strlen(prog) + 5 <= sizeof prog)
		strcat(prog, ".EXE");
	{
		char e[200];
		Entrada en;
		ruta_entera(prog, e, sizeof e);
		if (!entrada_de(e, &en, 0) && !strchr(prog, '\\')) {
			/* en la carpeta del programa, o en la de Win32 */
			char d[200], *q;
			copia_n(d, ruta_exe, sizeof d);
			q = strrchr(d, '\\');
			if (q)
				q[1] = 0;
			if (strlen(d) + strlen(prog) < sizeof d) {
				strcat(d, prog);
				if (entrada_de(d, &en, 0))
					copia_n(e, d, sizeof e);
			}
		}
		a437(c1, e, sizeof c1);
		copia_n(r1252, e, sizeof r1252);
	}
	{
		/* (HL-ANTOLOGÍA) los argumentos, a la del núcleo sin tocar las «/»
		 * (a437 las vuelve «\»: «/HIJO» llegaba como «\HIJO») */
		u32 k;
		for (k = 0; args[k] && k + 1 < sizeof c2; k++) {
			u8 c = args[k];
			c2[k] = c < 128 ? c : t1252_437[c - 128];
		}
		c2[k] = 0;
	}
	/* (HL-ANTOLOGÍA) CREATE_SUSPENDED: la ficha que hace esperar al nuevo
	 * hasta ResumeThread (procesos.c) */
	{
		u32 proceso_ficha_nueva(void);
		if (fl & 4) {
			char c3[600];
			ficha = proceso_ficha_nueva();
			if (!ficha) {
				pon_error(5);
				return FALSE;
			}
			fmt(c3, sizeof c3, "{HISPA-ESPERA:%08X}%s%s", ficha, c2[0] ? " " : "", c2);
			copia_n(c2, c3, sizeof c2);
		}
	}
	/* (AUDITORÍA 0.8.26, [5]) los HANDLE, antes de lanzarlo: con la tabla
	 * llena, nuevo_obj da 0 y se escribía en obj(0), nulo */
	{
		HANDLE hh = 0;
		h = nuevo_obj(O_PROCESO);
		if (h && pi && !(hh = nuevo_obj(O_HILO_FUERA))) {
			obj(h)->tipo = 0;
			h = 0;
		}
		if (!h) {
			void proceso_ficha_quita(u32 f);
			if (ficha)
				proceso_ficha_quita(ficha);
			pon_error(8);
			return FALSE;
		}
		if (pi)
			pi->hilo = hh;
	}
	antes[0] = 0;
	if (dir) {
		char d[200];
		u32 WINAPI GetCurrentDirectoryA(u32 n, char *d);
		GetCurrentDirectoryA(sizeof antes, antes);
		ruta_entera(dir, d, sizeof d);
		SetCurrentDirectoryA(d);
	}
	t = sys_lanzar(c1, c2[0] ? c2 : 0, 0);
	if (antes[0])
		SetCurrentDirectoryA(antes);     /* (HL-ANTOLOGÍA) la del padre, como estaba */
	traza("CreateProcessA(%s, %s) = %x", c1, c2, t);
	{
		/* (0.8.30, HL) qué lanza el programa: un juego que arranca otro
		 * (steam.exe, su actualizador) y se cierra, queda dicho */
		void diag_apunta(const char *f, ...);
		if (ES_ERROR(t))
			diag_nota("CreateProcess: %s%s%s: no se ha podido lanzar (error %u)", r1252, args[0] ? " " : "", args, error_de(t));
		else
			diag_nota("CreateProcess: %s%s%s: lanzado (proceso %u)", r1252, args[0] ? " " : "", args, t);
	}
	if (ES_ERROR(t)) {
		void proceso_ficha_quita(u32 f);
		proceso_ficha_quita(ficha);
		obj(h)->tipo = 0;
		if (pi && obj(pi->hilo))
			obj(pi->hilo)->tipo = 0;
		pon_error(error_de(t));
		return FALSE;
	}
	obj(h)->a = t;
	if (pi) {
		pi->proc = h;
		obj(pi->hilo)->a = t;           /* (HL-ANTOLOGÍA) su hilo principal (proceso_hilo_de) */
		obj(pi->hilo)->b = ficha;
		pi->pid = t;
		pi->tid = t;
	} else if (ficha) {
		void proceso_ficha_quita(u32 f);
		proceso_ficha_quita(ficha);      /* (sin dónde dar el hilo: no se podría reanudar) */
	}
	return TRUE;
}
API(BOOL) GetExitCodeProcess(HANDLE h, u32 *c)
{
	Obj *o = obj(h);
	if (h == (HANDLE)-1) { *c = 259; return TRUE; }
	if (!o)
		return FALSE;
	if (!o->hecho) {
		u32 r = sys_esperar(o->a, 1);
		if (r == 0xFFFFFF00u) {
			*c = 259;
			return TRUE;
		}
		o->hecho = 1;
		o->codigo = r;
		{
			void proceso_acabado(u32 pid, u32 c);
			proceso_acabado(o->a, r);   /* (HL-ANTOLOGÍA) también su hilo (y otros HANDLE suyos) */
		}
	}
	*c = o->codigo;
	return TRUE;
}
API(u32) WinExec(const char *l, u32 v)
{
	PROCESS_INFORMATION pi;
	(void)v;
	if (!CreateProcessA(0, (char *)l, 0, 0, 0, 0, 0, 0, 0, &pi))
		return 2;
	return 33;
}
API(HANDLE) OpenProcess(u32 a, BOOL h, u32 id) { (void)a; (void)h; (void)id; pon_error(5); return 0; }
/* (AUDITORÍA 0.8.26, [3]) Antes hacía *d = h sin más: cerrar el duplicado
 * cerraba el original (y su número se daba luego a otro archivo), sin mirar
 * d nulo ni DUPLICATE_CLOSE_SOURCE. Ahora el duplicado es el mismo número
 * con una cuenta más (Obj.dups): CloseHandle cierra de verdad con la
 * última. Las seudo (GetCurrentProcess, GetCurrentThread) y la consola, tal
 * cual. Con DUPLICATE_CLOSE_SOURCE (1) se cierra el de origen */
BOOL WINAPI CloseHandle(HANDLE h);
API(BOOL) DuplicateHandle(HANDLE p1, HANDLE h, HANDLE p2, HANDLE *d, u32 a, BOOL her, u32 op)
{
	Obj *o = obj(h);
	(void)p1; (void)p2; (void)a; (void)her;
	if (h == (HANDLE)-1 || h == (HANDLE)-2 || (o && (u32)h < 0x100C) || (o && (u32)h >= 0xFFFFFFF4u)) {
		if (d)
			*d = h;
		return TRUE;
	}
	if (!o) {
		pon_error(6);
		return FALSE;
	}
	if (op & 1) {               /* DUPLICATE_CLOSE_SOURCE: el de origen se va y el nuevo es él */
		if (d)
			*d = h;
		else
			CloseHandle(h);
		return TRUE;
	}
	if (d) {
		o->dups++;
		*d = h;
	}
	return TRUE;
}

/* ---- los átomos ---- */
#define MAX_ATOMOS 128
static char *atomos[MAX_ATOMOS];
API(u16) FindAtomA(const char *n)
{
	int k;
	if ((u32)n < 0x10000)
		return (u16)(u32)n;
	for (k = 0; k < MAX_ATOMOS; k++)
		if (atomos[k] && !stricmp_(atomos[k], n))
			return 0xC000 + k;
	pon_error(2);
	return 0;
}
API(u16) AddAtomA(const char *n)
{
	int k;
	u16 a = (u32)n < 0x10000 ? (u16)(u32)n : 0;
	if (a)
		return a;
	if ((a = FindAtomA(n)))
		return a;
	for (k = 0; k < MAX_ATOMOS; k++)
		if (!atomos[k]) {
			atomos[k] = m_pedir(strlen(n) + 1);
			strcpy(atomos[k], n);
			return 0xC000 + k;
		}
	return 0;
}
API(u16) DeleteAtom(u16 a)
{
	if (a >= 0xC000 && a < 0xC000 + MAX_ATOMOS && atomos[a - 0xC000]) {
		m_soltar(atomos[a - 0xC000]);
		atomos[a - 0xC000] = 0;
		return 0;
	}
	return a;
}
API(u32) GetAtomNameA(u16 a, char *d, i32 n)
{
	if (a >= 0xC000 && a < 0xC000 + MAX_ATOMOS && atomos[a - 0xC000]) {
		copia_n(d, atomos[a - 0xC000], n);
		return strlen(d);
	}
	if (a < 0xC000) {
		fmt(d, n, "#%u", a);
		return strlen(d);
	}
	return 0;
}
API(u16) GlobalAddAtomA(const char *n) { return AddAtomA(n); }
API(u16) GlobalFindAtomA(const char *n) { return FindAtomA(n); }
API(u16) GlobalDeleteAtom(u16 a) { return DeleteAtom(a); }
API(u32) GlobalGetAtomNameA(u16 a, char *d, i32 n) { return GetAtomNameA(a, d, n); }

/* ---- la memoria ---- */
API(void *) VirtualAlloc(void *dir, u32 n, u32 tipo, u32 prot)
{
	u32 d = (u32)dir, r;
	(void)prot;
	if (d && (tipo & 0x1000) && !(tipo & 0x2000) && v_hay(d, n)) {
		/* poner las páginas de lo ya reservado */
		if (ES_ERROR(sys_memoria(d & ~4095u, ((d & 4095) + n + 4095) & ~4095u, 0))) {
			pon_error(8);
			return 0;
		}
		return (void *)(d & ~4095u);
	}
	if (d)
		d &= ~0xFFFFu;
	/* reservar: se ponen ya las páginas si no es muy grande */
	r = v_reservar(d, n, (tipo & 0x1000) || n <= 0x4000000);
	traza("VirtualAlloc(%x, %x, %x) = %x", (u32)dir, n, tipo, r);
	if (!r) {
		pon_error(d ? 487 : 8);
		return 0;
	}
	if (!(tipo & 0x1000) && n > 0x4000000) {
		/* (se dirá MEM_COMMIT luego) */
	}
	return (void *)r;
}
API(BOOL) VirtualFree(void *dir, u32 n, u32 tipo)
{
	if (tipo & 0x8000)
		return v_soltar((u32)dir, 0);
	/* MEM_DECOMMIT: las páginas se quedan (a cero no hace falta) */
	(void)n;
	return TRUE;
}
API(BOOL) VirtualProtect(void *d, u32 n, u32 p, u32 *antes) { (void)d; (void)n; (void)p; if (antes) *antes = 4; return TRUE; }
typedef struct { void *base, *abase; u32 aprot, tam, estado, prot, tipo; } MBI;
API(u32) VirtualQuery(const void *d, MBI *m, u32 n)
{
	u32 b = v_hay((u32)d, 1);
	extern u32 v_tam_zona(u32);
	(void)n;
	memset(m, 0, sizeof *m);
	m->base = (void *)((u32)d & ~4095u);
	if (b) {
		m->abase = (void *)b;
		m->tam = b + v_tam_zona(b) - (u32)m->base;
		m->estado = 0x1000;
		m->prot = m->aprot = 4;
		m->tipo = 0x20000;
	} else {
		m->tam = 4096;
		m->estado = 0x10000;
		m->prot = 1;
	}
	return sizeof *m;
}
API(HANDLE) GetProcessHeap(void) { return (HANDLE)0x00150000; }
API(u32) GetProcessHeaps(u32 n, HANDLE *h) { if (n) h[0] = GetProcessHeap(); return 1; }
API(HANDLE) HeapCreate(u32 o, u32 i, u32 m) { (void)o; (void)i; (void)m; return (HANDLE)0x00160000; }
API(BOOL) HeapDestroy(HANDLE h) { (void)h; return TRUE; }
API(void *) HeapAlloc(HANDLE h, u32 fl, u32 n)
{
	void *p = (fl & 8) ? m_cero(n) : m_pedir(n);
	(void)h;
	if (!p)
		pon_error(8);
	return p;
}
API(void *) HeapReAlloc(HANDLE h, u32 fl, void *p, u32 n)
{
	u32 v = m_tam(p);
	void *q;
	(void)h;
	if (fl & 0x10) {           /* HEAP_REALLOC_IN_PLACE_ONLY */
		return n <= v ? p : 0;
	}
	q = m_cambiar(p, n);
	if (q && (fl & 8) && n > v)
		memset((u8 *)q + v, 0, n - v);
	return q;
}
API(BOOL) HeapFree(HANDLE h, u32 fl, void *p) { (void)h; (void)fl; m_soltar(p); return TRUE; }
API(u32) HeapSize(HANDLE h, u32 fl, const void *p) { (void)h; (void)fl; return p ? m_tam((void *)p) : (u32)-1; }
API(BOOL) HeapValidate(HANDLE h, u32 fl, const void *p) { (void)h; (void)fl; (void)p; return TRUE; }
API(u32) HeapCompact(HANDLE h, u32 fl) { (void)h; (void)fl; return 0x100000; }
API(BOOL) HeapLock(HANDLE h) { (void)h; return TRUE; }
API(BOOL) HeapUnlock(HANDLE h) { (void)h; return TRUE; }
API(BOOL) HeapSetInformation(HANDLE h, u32 c, void *i, u32 n) { (void)h; (void)c; (void)i; (void)n; return TRUE; }
/* GlobalAlloc y LocalAlloc: el puntero es el manejador (GMEM_MOVEABLE igual) */
API(HGLOBAL) GlobalAlloc(u32 fl, u32 n) { void *p = (fl & 0x40) ? m_cero(n ? n : 1) : m_pedir(n ? n : 1); if (!p) pon_error(8); return p; }
API(HGLOBAL) GlobalReAlloc(HGLOBAL h, u32 n, u32 fl)
{
	u32 v = m_tam(h);
	void *q;
	if (fl & 0x80)               /* GMEM_MODIFY */
		return h;
	q = m_cambiar(h, n ? n : 1);
	if (q && (fl & 0x40) && n > v)
		memset((u8 *)q + v, 0, n - v);
	return q;
}
API(void *) GlobalLock(HGLOBAL h) { return h; }
API(BOOL) GlobalUnlock(HGLOBAL h) { (void)h; return TRUE; }
API(HGLOBAL) GlobalFree(HGLOBAL h) { m_soltar(h); return 0; }
API(u32) GlobalSize(HGLOBAL h) { return m_tam(h); }
API(HGLOBAL) GlobalHandle(const void *p) { return (HGLOBAL)p; }
API(u32) GlobalFlags(HGLOBAL h) { (void)h; return 0; }
API(u32) GlobalCompact(u32 n) { (void)n; return 0x1000000; }
API(HGLOBAL) LocalAlloc(u32 fl, u32 n) { return GlobalAlloc(fl, n); }
API(HGLOBAL) LocalReAlloc(HGLOBAL h, u32 n, u32 fl) { return GlobalReAlloc(h, n, fl); }
API(void *) LocalLock(HGLOBAL h) { return h; }
API(BOOL) LocalUnlock(HGLOBAL h) { (void)h; return TRUE; }
API(HGLOBAL) LocalFree(HGLOBAL h) { m_soltar(h); return 0; }
API(u32) LocalSize(HGLOBAL h) { return m_tam(h); }
API(HGLOBAL) LocalHandle(const void *p) { return (HGLOBAL)p; }

/* ---- los recursos ---- */
/* el recurso (tipo, nombre) del módulo: su ficha de datos (o 0). (AUDITORÍA
 * 0.8.26, [2]) La busca repack.c (rs_busca_ficha), con todo acotado a la
 * sección; el idioma, el primero que haya */
u32 rs_busca_ficha(Modulo *m, const void *tipo, const void *nombre, u16 idioma, int ancho, u32 *error);
u32 recurso_ficha(Modulo *m, const char *tipo, const char *nombre)
{
	u32 error;
	return rs_busca_ficha(m, tipo, nombre, 0, 0, &error);
}
void *recurso(HMODULE h, const char *tipo, const char *nombre, u32 *tam)
{
	Modulo *m = mod_de(h);
	u32 f = recurso_ficha(m, tipo, nombre);
	if (!f)
		return 0;
	if (tam)
		*tam = *(u32 *)(f + 4);
	return (void *)(m->base + *(u32 *)f);
}
API(HRSRC) FindResourceA(HMODULE h, const char *n, const char *t)
{
	Modulo *m = mod_de(h);
	u32 f = recurso_ficha(m, t, n);
	if (!f)
		pon_error(1814);
	return (HRSRC)f;
}
API(HRSRC) FindResourceExA(HMODULE h, const char *t, const char *n, u16 l) { (void)l; return FindResourceA(h, n, t); }
API(HRSRC) FindResourceW(HMODULE h, const WCHAR *n, const WCHAR *t)
{
	char a[64], b[64];
	if ((u32)n >= 0x10000) de_w(a, n, sizeof a);
	if ((u32)t >= 0x10000) de_w(b, t, sizeof b);
	return FindResourceA(h, (u32)n < 0x10000 ? (const char *)n : a, (u32)t < 0x10000 ? (const char *)t : b);
}
API(HGLOBAL) LoadResource(HMODULE h, HRSRC r)
{
	Modulo *m = mod_de(h);
	if (!r || !m)
		return 0;
	return (HGLOBAL)(m->base + *(u32 *)r);
}
API(void *) LockResource(HGLOBAL h) { return h; }
API(BOOL) FreeResource(HGLOBAL h) { (void)h; return FALSE; }
API(u32) SizeofResource(HMODULE h, HRSRC r) { (void)h; return r ? *(u32 *)((u32)r + 4) : 0; }

/* ---- los .INI ---- */
/* (INSTALA) un .INI sin carpeta (WIN.INI, el de un programa) es de la de
 * Windows, \WIN32, que es de la zona protegida: como hace Windows Vista con
 * lo que un programa no puede escribir ahí, se guarda en la carpeta del
 * usuario (la copia de él manda al leer; si no la hay, la de \WIN32) */
extern char carpeta_usuario[128];
static void ini_sitio(const char *archivo, char *r, u32 cabe, int escribir)
{
	Entrada e;
	if (strchr(archivo, '\\') || strchr(archivo, ':')) {
		copia_n(r, archivo, cabe);
		return;
	}
	if (carpeta_usuario[0]) {
		fmt(r, cabe, "%s%s", carpeta_usuario, archivo);
		if (escribir || entrada_de(r, &e, 0))
			return;
	}
	fmt(r, cabe, "%s%s", carpeta_w32, archivo);
}
static char *ini_leer(const char *archivo, u32 *n)
{
	char r[200], c[200], *b;
	u32 m, t;
	ini_sitio(archivo, r, sizeof r, 0);   /* (INSTALA) */
	a437(c, r, sizeof c);
	m = sys_abrir(c, 0);
	if (ES_ERROR(m)) {
		*n = 0;
		return 0;
	}
	t = sys_largo(m);
	b = m_pedir(t + 2);
	*n = sys_leer(m, b, t);
	sys_cerrar(m);
	if (ES_ERROR(*n))
		*n = 0;
	b[*n] = 0;
	return b;
}
static void ini_ruta(const char *archivo, char *c, u32 cabe)
{
	char r[200];
	ini_sitio(archivo, r, sizeof r, 1);   /* (INSTALA) */
	a437(c, r, cabe);
}
/* la línea siguiente (sin espacios a los lados); da dónde sigue */
static char *linea_ini(char *p, char *d, u32 cabe)
{
	u32 k = 0;
	while (*p == ' ' || *p == '\t')
		p++;
	while (*p && *p != '\r' && *p != '\n') {
		if (k + 1 < cabe)
			d[k++] = *p;
		p++;
	}
	while (k && (d[k - 1] == ' ' || d[k - 1] == '\t'))
		k--;
	d[k] = 0;
	while (*p == '\r' || *p == '\n')
		p++;
	return p;
}
static u32 pon_lista(char *d, u32 cabe, u32 o, const char *s)
{
	u32 l = strlen(s);
	if (o + l + 2 > cabe)
		return o;
	strcpy(d + o, s);
	return o + l + 1;
}
API(u32) GetPrivateProfileStringA(const char *sec, const char *clave, const char *def, char *d, u32 cabe, const char *archivo)
{
	u32 n, o = 0;
	char *b = ini_leer(archivo ? archivo : "WIN.INI", &n), *p, l[300], secact[100];
	int dentro = 0;
	if (!cabe)
		return 0;
	d[0] = 0;
	secact[0] = 0;
	if (b) {
		for (p = b; *p; ) {
			p = linea_ini(p, l, sizeof l);
			if (l[0] == '[') {
				char *f = strchr(l, ']');
				if (f)
					*f = 0;
				copia_n(secact, l + 1, sizeof secact);
				dentro = sec && !stricmp_(secact, sec);
				if (!sec)
					o = pon_lista(d, cabe, o, secact);
				continue;
			}
			if (!dentro || l[0] == ';' || !l[0])
				continue;
			{
				char *ig = strchr(l, '='), *v;
				if (!ig)
					continue;
				*ig = 0;
				v = ig + 1;
				{
					u32 k = strlen(l);
					while (k && (l[k - 1] == ' ' || l[k - 1] == '\t'))
						l[--k] = 0;
				}
				while (*v == ' ' || *v == '\t')
					v++;
				if (!clave) {
					o = pon_lista(d, cabe, o, l);
					continue;
				}
				if (!stricmp_(l, clave)) {
					u32 k = strlen(v);
					if (k >= 2 && (v[0] == '"' || v[0] == '\'') && v[k - 1] == v[0]) {
						v[k - 1] = 0;
						v++;
					}
					copia_n(d, v, cabe);
					m_soltar(b);
					return strlen(d);
				}
			}
		}
		m_soltar(b);
	}
	if (!sec || !clave) {
		if (o + 1 < cabe)
			d[o] = 0;
		else if (cabe >= 2) {
			d[cabe - 2] = d[cabe - 1] = 0;
			return cabe - 2;
		}
		return o;
	}
	copia_n(d, def ? def : "", cabe);
	{
		u32 k = strlen(d);
		while (k && d[k - 1] == ' ')
			d[--k] = 0;
	}
	return strlen(d);
}
API(u32) GetPrivateProfileIntA(const char *sec, const char *clave, i32 def, const char *archivo)
{
	char b[40], *p = b;
	i32 v = 0, neg = 0;
	if (!GetPrivateProfileStringA(sec, clave, "", b, sizeof b, archivo))
		return def;
	if (*p == '-')
		neg = 1, p++;
	if (*p < '0' || *p > '9')
		return 0;
	while (*p >= '0' && *p <= '9')
		v = v * 10 + *p++ - '0';
	return neg ? -v : v;
}
API(BOOL) WritePrivateProfileStringA(const char *sec, const char *clave, const char *val, const char *archivo)
{
	u32 n, o = 0, m;
	char *b = ini_leer(archivo ? archivo : "WIN.INI", &n), *p, l[300], *sal, c[200];
	int dentro = 0, hecho = 0, vista = 0;
	if (!sec)
		return TRUE;
	sal = m_pedir(n + 600);
	if (b) {
		for (p = b; *p; ) {
			char *ini = p;
			p = linea_ini(p, l, sizeof l);
			if (l[0] == '[') {
				char nom[100], *f;
				if (dentro && !hecho && clave && val) {
					o += fmt(sal + o, 600 + n - o, "%s=%s\r\n", clave, val);
					hecho = 1;
				}
				copia_n(nom, l + 1, sizeof nom);
				f = strchr(nom, ']');
				if (f)
					*f = 0;
				dentro = !stricmp_(nom, sec);
				if (dentro)
					vista = 1;
				if (dentro && !clave)
					continue;
			} else if (dentro) {
				char k[100], *ig = strchr(l, '=');
				if (!clave)
					continue;
				if (ig) {
					u32 t = ig - l;
					if (t >= sizeof k)
						t = sizeof k - 1;
					memcpy(k, l, t);
					k[t] = 0;
					while (t && (k[t - 1] == ' ' || k[t - 1] == '\t'))
						k[--t] = 0;
					if (!stricmp_(k, clave)) {
						if (val && !hecho)
							o += fmt(sal + o, 600 + n - o, "%s=%s\r\n", clave, val);
						hecho = 1;
						continue;
					}
				}
			}
			(void)ini;
			o += fmt(sal + o, 600 + n - o, "%s\r\n", l);
		}
		m_soltar(b);
	}
	if (!hecho && clave && val) {
		if (!vista || !dentro)
			if (!vista)
				o += fmt(sal + o, 600 + n - o, "[%s]\r\n", sec);
		if (vista && !dentro) {
			/* la sección estaba antes: se añade otra vez al final (vale igual) */
			o += fmt(sal + o, 600 + n - o, "[%s]\r\n", sec);
		}
		o += fmt(sal + o, 600 + n - o, "%s=%s\r\n", clave, val);
	}
	ini_ruta(archivo ? archivo : "WIN.INI", c, sizeof c);
	m = sys_abrir(c, 2);
	if (ES_ERROR(m)) {
		m_soltar(sal);
		pon_error(error_de(m));
		return FALSE;
	}
	sys_escribir_archivo(m, sal, o);
	sys_cerrar(m);
	m_soltar(sal);
	return TRUE;
}
API(u32) GetProfileStringA(const char *s, const char *k, const char *d, char *b, u32 n) { return GetPrivateProfileStringA(s, k, d, b, n, "WIN.INI"); }
API(u32) GetProfileIntA(const char *s, const char *k, i32 d) { return GetPrivateProfileIntA(s, k, d, "WIN.INI"); }
API(BOOL) WriteProfileStringA(const char *s, const char *k, const char *v) { return WritePrivateProfileStringA(s, k, v, "WIN.INI"); }
API(u32) GetPrivateProfileSectionA(const char *s, char *d, u32 n, const char *a)
{
	char claves[2000], *p;
	u32 o = 0;
	GetPrivateProfileStringA(s, 0, "", claves, sizeof claves, a);
	for (p = claves; *p; p += strlen(p) + 1) {
		char v[300], l[400];
		GetPrivateProfileStringA(s, p, "", v, sizeof v, a);
		fmt(l, sizeof l, "%s=%s", p, v);
		o = pon_lista(d, n, o, l);
	}
	if (o < n)
		d[o] = 0;
	return o;
}

/* ---- FormatMessage, las fechas en texto ---- */
API(u32) FormatMessageA(u32 fl, const void *f, u32 id, u32 l, char *d, u32 n, va_list *a)
{
	char t[200];
	(void)f; (void)l; (void)a;
	switch (id) {
	case 2: strcpy(t, "No se encuentra el archivo.\r\n"); break;
	case 3: strcpy(t, "No se encuentra la ruta.\r\n"); break;
	case 5: strcpy(t, "Acceso denegado.\r\n"); break;
	case 8: strcpy(t, "No hay memoria suficiente.\r\n"); break;
	default: fmt(t, sizeof t, "Error %u.\r\n", id);
	}
	if (fl & 0x100) {               /* FORMAT_MESSAGE_ALLOCATE_BUFFER */
		char *p = m_pedir(strlen(t) + 1);
		strcpy(p, t);
		*(char **)d = p;
		return strlen(t);
	}
	copia_n(d, t, n);
	return strlen(d);
}
API(i32) GetDateFormatA(u32 lc, u32 fl, const SYSTEMTIME *s, const char *f, char *d, i32 n)
{
	SYSTEMTIME h;
	char t[40];
	(void)lc; (void)fl; (void)f;
	if (!s) { ahora(&h); s = &h; }
	fmt(t, sizeof t, "%02u/%02u/%04u", s->d, s->m, s->a);
	if (!n)
		return strlen(t) + 1;
	copia_n(d, t, n);
	return strlen(d) + 1;
}
API(i32) GetTimeFormatA(u32 lc, u32 fl, const SYSTEMTIME *s, const char *f, char *d, i32 n)
{
	SYSTEMTIME h;
	char t[40];
	(void)lc; (void)fl; (void)f;
	if (!s) { ahora(&h); s = &h; }
	fmt(t, sizeof t, "%02u:%02u:%02u", s->h, s->mi, s->s);
	if (!n)
		return strlen(t) + 1;
	copia_n(d, t, n);
	return strlen(d) + 1;
}
API(BOOL) GetComputerNameA(char *d, u32 *n)
{
	char b[64], c[64];
	b[0] = 0;
	sc(68, 3, LIN(b), sizeof b);         /* (AUDITORÍA 0.8.25, M3) con el tamaño: con 0, no escribe */
	b[sizeof b - 1] = 0;
	if (!b[0])
		strcpy(b, "HISPA-PENTIUM");
	a1252(c, b, sizeof c);
	copia_n(d, c, *n);
	*n = strlen(d);
	return TRUE;
}
API(u32) GetSystemDirectoryA(char *d, u32 n)
{
	char t[160];
	copia_n(t, carpeta_w32, sizeof t);
	if (strlen(t) > 3 && t[strlen(t) - 1] == '\\')
		t[strlen(t) - 1] = 0;
	if (n <= strlen(t))
		return strlen(t) + 1;
	strcpy(d, t);
	return strlen(d);
}
API(u32) GetWindowsDirectoryA(char *d, u32 n) { return GetSystemDirectoryA(d, n); }
API(u32) GetSystemWindowsDirectoryA(char *d, u32 n) { return GetSystemDirectoryA(d, n); }
API(u32) GetTempPathA(u32 n, char *d)
{
	char t[160];
	carpeta_temp(t, sizeof t, 1);       /* (AUDITORÍA 0.8.25, B4) la del usuario */
	if (n <= strlen(t))
		return strlen(t) + 1;
	strcpy(d, t);
	return strlen(d);
}
API(u32) GetTempPathW(u32 n, WCHAR *d)
{
	char b[160];
	u32 r = GetTempPathA(sizeof b, b);
	if (n <= r)
		return r + 1;
	a_w(d, b, n);
	return r;
}

/* ---- (HL) lo que pide un juego de 1998-2000 ---- */
/* la versión de Windows para la que se hizo el programa (la de su cabecera) */
API(u32) GetProcessVersion(u32 pid)
{
	if (pid && pid != sys_tarea()) {
		pon_error(87);
		return 0;
	}
	if (!mod_exe)
		return 0x00040000;
	return mod_exe->ver_subsistema;     /* (0.8.29, N2: de la copia de la cabecera) */
}
void mensaje_fatal(const char *t);
API(void) FatalAppExitA(u32 accion, const char *m)
{
	char t[400];
	(void)accion;
	fmt(t, sizeof t, "%s ha tenido que acabar:\n\n%s", mod_exe ? mod_exe->nombre : "El programa", m ? m : "");
	{
		void diag_apunta(const char *f, ...);
		diag_apunta("FatalAppExit: %s", m ? m : "");
	}
	mensaje_fatal(t);
	w32_salir_por("FatalAppExit", 255, (u32)__builtin_frame_address(0));
}
API(void) FatalAppExitW(u32 accion, const WCHAR *m)
{
	char b[300];
	if (m)
		de_w(b, m, sizeof b);
	FatalAppExitA(accion, m ? b : 0);
}
/* las que hay: el español (moderno, el de GetUserDefaultLCID), el de España
 * (tradicional), el catalán y el inglés de EE. UU. */
static const char *const locales[] = { "00000C0A", "0000040A", "00000403", "00000409" };
typedef BOOL (WINAPI *LOCALE_A)(char *);
typedef BOOL (WINAPI *LOCALE_W)(WCHAR *);
API(BOOL) EnumSystemLocalesA(LOCALE_A f, u32 fl)
{
	u32 k;
	(void)fl;
	if (!f) {
		pon_error(87);
		return FALSE;
	}
	for (k = 0; k < sizeof locales / sizeof locales[0]; k++) {
		char b[12];
		strcpy(b, locales[k]);
		if (!f(b))
			break;
	}
	return TRUE;
}
API(BOOL) EnumSystemLocalesW(LOCALE_W f, u32 fl)
{
	u32 k;
	(void)fl;
	if (!f) {
		pon_error(87);
		return FALSE;
	}
	for (k = 0; k < sizeof locales / sizeof locales[0]; k++) {
		WCHAR b[12];
		a_w(b, locales[k], 12);
		if (!f(b))
			break;
	}
	return TRUE;
}

/* =========================================================================
 *  (HL-ANTOLOGÍA) Lo que pedía el Half-Life 1 de Carlos (la «Anthology», con
 *  SDL2 y steamclient; WIN32 COMPRUEBA en el Acer One 10, 06/12/2026): lo de
 *  la hora, que usa lo de arriba. El resto, en k32mas.c, procesos.c y
 *  colas.c. Con la documentación pública de Win32 (sala limpia).
 * ========================================================================= */
static u64 hora_inicio;           /* cuándo empezó el proceso (FILETIME) */
void k32_hora_inicio(void) { SYSTEMTIME s; ahora(&s); hora_inicio = st_a_v(&s); }
u64 k32_hora_ft(void) { SYSTEMTIME s; ahora(&s); return st_a_v(&s); }
u64 k32_inicio_ft(void) { if (!hora_inicio) k32_hora_inicio(); return hora_inicio; }

/* SystemTimeToTzSpecificLocalTime: con la zona que se da (o la del sistema:
 * GetTimeZoneInformation, sin husos: la misma hora). Bias y, si la zona
 * tiene horario de verano, sus reglas («el n-ésimo día d del mes m a las
 * h», n = 5: el último), como dice MSDN */
typedef struct { i32 bias; WCHAR n1[32]; SYSTEMTIME f1; i32 b1; WCHAR n2[32]; SYSTEMTIME f2; i32 b2; } TZI;
static u64 cambio_de(const SYSTEMTIME *r, u32 a)
{
	/* r: wMonth el mes, wDayOfWeek el día, wDay la semana (1-5), la hora */
	SYSTEMTIME s;
	u32 d, ultimo;
	static const u8 dm[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	memset(&s, 0, sizeof s);
	s.a = a; s.m = r->m; s.d = 1;
	ultimo = dm[r->m - 1] + (r->m == 2 && ((a % 4 == 0 && a % 100) || a % 400 == 0));
	d = 1 + (7 + r->ds - (dias_de(a, r->m, 1) + 1) % 7) % 7;   /* el primer «ds» del mes */
	d += 7 * ((r->d ? r->d : 1) - 1);
	while (d > ultimo)
		d -= 7;
	s.d = d; s.h = r->h; s.mi = r->mi; s.s = r->s;
	return st_a_v(&s);
}
API(BOOL) SystemTimeToTzSpecificLocalTime(const TZI *z, const SYSTEMTIME *u, SYSTEMTIME *l)
{
	TZI propia;
	u64 v;
	i64 sesgo;
	if (!u || !l || !u->m || u->m > 12 || !u->d || u->d > 31 || u->h > 23 || u->mi > 59 || u->s > 59 || u->a < 1601) {
		pon_error(87);
		return FALSE;
	}
	if (!z) {
		GetTimeZoneInformation(&propia);
		z = &propia;
	}
	v = st_a_v(u);
	sesgo = z->bias + z->b1;               /* la hora normal */
	if (z->f1.m && z->f2.m) {
		/* con horario de verano: f2 es cuándo empieza (en la hora normal) y
		 * f1 cuándo acaba (en la de verano) */
		i64 norm = (i64)v - (i64)(z->bias + z->b1) * 600000000LL;
		u64 ini = cambio_de(&z->f2, u->a), fin = cambio_de(&z->f1, u->a);
		i64 fin_norm = (i64)fin + (i64)(z->b2 - z->b1) * 600000000LL;   /* (de la hora de verano a la normal) */
		int verano = ini < (u64)fin_norm ? (norm >= (i64)ini && norm < fin_norm) : (norm >= (i64)ini || norm < fin_norm);
		if (verano)
			sesgo = z->bias + z->b2;
	}
	v = (u64)((i64)v - sesgo * 600000000LL);
	v_a_st(v, l);
	return TRUE;
}

/* GetDateFormat y GetTimeFormat con su dibujo («dd/MM/yyyy», «HH:mm»...), en
 * español; sin dibujo, los de siempre (los de las A) */
static const char *const dia_es[7] = { "domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado" };
static const char *const mes_es[12] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };
static void pon_num(char *d, u32 *o, u32 cabe, u32 v, u32 cifras)
{
	char t[12];
	fmt(t, sizeof t, cifras == 4 ? "%04u" : cifras == 2 ? "%02u" : "%u", v);
	for (u32 k = 0; t[k] && *o + 1 < cabe; k++)
		d[(*o)++] = t[k];
}
static void pon_txt(char *d, u32 *o, u32 cabe, const char *t, u32 n)
{
	for (u32 k = 0; t[k] && k < n && *o + 1 < cabe; k++)
		d[(*o)++] = t[k];
}
/* da 0 si el dibujo no vale */
static int dibuja_fecha(const char *f, const SYSTEMTIME *s, int es_hora, u32 fl, char *d, u32 cabe)
{
	u32 o = 0;
	while (*f) {
		char c = *f;
		u32 n = 1;
		if (c == '\'') {
			f++;
			while (*f && !(*f == '\'' && f[1] != '\'')) {
				if (*f == '\'')
					f++;
				if (o + 1 < cabe)
					d[o++] = *f;
				f++;
			}
			if (*f)
				f++;
			continue;
		}
		while (f[n] == c)
			n++;
		if (!es_hora && c == 'd') {
			if (n <= 2) pon_num(d, &o, cabe, s->d, n);
			else pon_txt(d, &o, cabe, dia_es[s->ds % 7], n == 3 ? 3 : 99);
		} else if (!es_hora && c == 'M') {
			if (n <= 2) pon_num(d, &o, cabe, s->m, n);
			else pon_txt(d, &o, cabe, mes_es[(s->m + 11) % 12], n == 3 ? 3 : 99);
		} else if (!es_hora && c == 'y') {
			if (n <= 2) pon_num(d, &o, cabe, s->a % 100, n);
			else pon_num(d, &o, cabe, s->a, 4);
		} else if (!es_hora && c == 'g') {
			pon_txt(d, &o, cabe, "d. C.", 99);
		} else if (es_hora && (c == 'h' || c == 'H')) {
			u32 h = c == 'h' ? (s->h % 12 ? s->h % 12 : 12) : s->h;
			pon_num(d, &o, cabe, h, n >= 2 ? 2 : 1);
		} else if (es_hora && c == 'm') {
			if (fl & 1) { f += n; continue; }        /* TIME_NOMINUTESORSECONDS */
			pon_num(d, &o, cabe, s->mi, n >= 2 ? 2 : 1);
		} else if (es_hora && c == 's') {
			if (fl & 3) { f += n; continue; }        /* TIME_NOSECONDS */
			pon_num(d, &o, cabe, s->s, n >= 2 ? 2 : 1);
		} else if (es_hora && c == 't') {
			if (!(fl & 8))                           /* TIME_NOTIMEMARKER */
				pon_txt(d, &o, cabe, s->h < 12 ? "a. m." : "p. m.", n == 1 ? 1 : 99);
		} else {
			/* lo demás, tal cual (y los separadores de detrás de lo quitado) */
			if ((es_hora && (fl & 3) && (c == ':') && (f[n] == 's' || ((fl & 1) && f[n] == 'm'))))
				{ f += n; continue; }
			for (u32 k = 0; k < n; k++)
				if (o + 1 < cabe)
					d[o++] = c;
		}
		f += n;
	}
	d[o] = 0;
	return 1;
}
static i32 fecha_w(u32 fl, const SYSTEMTIME *s, const WCHAR *fw, WCHAR *d, i32 n, int es_hora)
{
	SYSTEMTIME h;
	char f[80], t[160];
	WCHAR w[160];
	u32 l;
	if (n < 0 || (n && !d)) {
		pon_error(87);
		return 0;
	}
	if (!s) {
		ahora(&h);
		s = &h;
	} else if (es_hora ? (s->h > 23 || s->mi > 59 || s->s > 59) : (!s->m || s->m > 12 || !s->d || s->d > 31)) {
		pon_error(87);
		return 0;
	}
	if (!es_hora) {
		h = *s;                          /* el día de la semana, el de verdad */
		h.ds = (dias_de(h.a < 1601 ? 1601 : h.a, h.m, h.d) + 1) % 7;
		s = &h;
	}
	if (fw)
		de_w(f, fw, sizeof f);
	else
		strcpy(f, es_hora ? ((fl & 3) ? ((fl & 1) ? "HH" : "HH:mm") : "HH:mm:ss") : ((fl & 2) ? "dddd, d' de 'MMMM' de 'yyyy" : "dd/MM/yyyy"));
	dibuja_fecha(f, s, es_hora, es_hora ? fl : 0, t, sizeof t);
	a_w(w, t, 160);
	l = strlen(t) + 1;
	if (!n)
		return l;
	if ((u32)n < l) {
		pon_error(122);                  /* ERROR_INSUFFICIENT_BUFFER */
		return 0;
	}
	memcpy(d, w, l * 2);
	return l;
}
API(i32) GetDateFormatW(u32 lc, u32 fl, const SYSTEMTIME *s, const WCHAR *f, WCHAR *d, i32 n)
{
	(void)lc;
	if (f && (fl & 3)) {                 /* (con dibujo no se puede pedir corto ni largo) */
		pon_error(1004);                 /* ERROR_INVALID_FLAGS */
		return 0;
	}
	return fecha_w(fl, s, f, d, n, 0);
}
API(i32) GetTimeFormatW(u32 lc, u32 fl, const SYSTEMTIME *s, const WCHAR *f, WCHAR *d, i32 n)
{
	(void)lc;
	return fecha_w(fl, s, f, d, n, 1);
}
