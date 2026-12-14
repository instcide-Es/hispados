/* anfitrion/carga.c - (AUDITORÍA 0.8.26) el cargador de PE (cargador.c) en
 * Linux, con ASan y UBSan, con imágenes PE hechas aquí mismo:
 *  [1] LoadLibraryEx con LOAD_LIBRARY_AS_DATAFILE / _EXCLUSIVE /
 *      AS_IMAGE_RESOURCE / DONT_RESOLVE_DLL_REFERENCES: se pone en memoria
 *      sin importar (aunque le falte una DLL), sin llamar a su entrada (ni
 *      la DllMain ni el punto de entrada de un .EXE) y, como datos, sin
 *      reubicar; GetProcAddress no da nada de una de datos; FreeLibrary la
 *      quita; una normal del mismo nombre se carga aparte.
 *  [2] los recursos que dice la cabecera, recortados a la imagen.
 *  [6] una DllMain que dice FALSE suelta las DLL que su DLL cargó al
 *      importar; una que se carga a sí misma en su DllMain y luego falla no
 *      deja una cuenta a memoria soltada; una DllMain que hace FreeLibrary
 *      de sí misma mientras se recorre la lista (como dll_hilos).
 * Se incluye cargador.c; el disco y la memoria virtual, de mentira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../cargador.c"
/* (con -DVIEJO compila contra el cargador de antes, para ver que fallaba) */
#ifdef VIEJO
#define mod_cargar_ex(n, b, f) mod_cargar(n, f)
#define SV(m) 0
#else
#define SV(m) ((m)->solo_ver)
#endif

int printf(const char *, ...);
int fflush(void *);
void *malloc(unsigned long);
void *calloc(unsigned long, unsigned long);
void free(void *);
int posix_memalign(void **, unsigned long, unsigned long);
int vsnprintf(char *, unsigned long, const char *, __builtin_va_list);

void *m_pedir(u32 n) { return n >= 0x3F000000u ? 0 : malloc(n < 16 ? 16 : n); }
void *m_cero(u32 n) { void *p = m_pedir(n); if (p) memset(p, 0, n); return p; }
void m_soltar(void *p) { free(p); }
int mayus(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
void copia_n(char *d, const char *s, u32 cabe) { u32 k; for (k = 0; s[k] && k + 1 < cabe; k++) d[k] = s[k]; if (cabe) d[k] = 0; }
int fmt(char *d, u32 cabe, const char *f, ...) { __builtin_va_list a; int r; __builtin_va_start(a, f); r = vsnprintf(d, cabe, f, a); __builtin_va_end(a); return r; }
void traza(const char *f, ...) { (void)f; }
void aviso_serie(const char *f, ...) { (void)f; }
void diag_apunta(const char *f, ...) { (void)f; }
void diag_donde(u32 dir, char *d, u32 cabe) { (void)dir; copia_n(d, "?", cabe); }
void diag_falta_dll(const char *q, const char *d) { (void)q; (void)d; }
void diag_falta_importada(const char *q, const char *d, const char *f) { (void)q; (void)d; (void)f; }
void error_carga(const char *t) { (void)t; }
void a437(char *d, const char *s, u32 cabe) { copia_n(d, s, cabe); }
u32 WINAPI GetEnvironmentVariableA(const char *n, char *d, u32 cabe) { (void)n; if (cabe) d[0] = 0; return 0; }
int traza_si;
/* (la carpeta de trabajo: D:\ ) */
void ruta_entera(const char *n, char *d, u32 cabe) { if (strchr(n, ':')) copia_n(d, n, cabe); else fmt(d, cabe, "D:\\%s", n); }

/* ---- la memoria virtual: cada reserva, en el montón de aquí (ASan ve
 * lo que se lee o se escribe fuera, y lo que se usa tras soltarla) ---- */
static u32 reservas[64], tams[64];
static int quitadas;
u32 v_reservar(u32 dir, u32 n, int poner)
{
	void *p = 0;
	int k;
	(void)poner;
	if (dir)
		return 0;                /* (donde pide la cabecera, nunca: se reubica) */
	if (posix_memalign(&p, 4096, n))
		return 0;
	memset(p, 0, n);
	for (k = 0; k < 64; k++)
		if (!reservas[k]) {
			reservas[k] = (u32)p;
			tams[k] = n;
			break;
		}
	return (u32)p;
}
int v_soltar(u32 dir, u32 n)
{
	int k;
	(void)n;
	for (k = 0; k < 64; k++)
		if (reservas[k] == dir) {
			reservas[k] = 0;
			free((void *)dir);
			quitadas++;
			return 1;
		}
	return 0;
}
u32 v_tam_zona(u32 base) { int k; for (k = 0; k < 64; k++) if (reservas[k] == base) return tams[k]; return 0; }

/* ---- el disco: unos archivos en memoria ---- */
typedef struct { const char *nombre; u8 *d; u32 n; } ARCH;
static ARCH archs[32];
static int narchs;
static struct { int a; u32 pos; } abiertos[16];
u32 sys_abrir(const char *nombre, u32 modo)
{
	const char *b = nombre, *p;
	int k, j;
	(void)modo;
	for (p = nombre; *p; p++)
		if (*p == '\\' || *p == '/' || *p == ':')
			b = p + 1;
	for (k = 0; k < narchs; k++)
		if (strchr(archs[k].nombre, '\\') ? !strcmp(archs[k].nombre, nombre) : !strcmp(archs[k].nombre, b))
			for (j = 0; j < 16; j++)
				if (!abiertos[j].a) {
					abiertos[j].a = k + 1;
					abiertos[j].pos = 0;
					return j;
				}
	return E_NO_HAY;
}
u32 sys_leer(u32 m, void *d, u32 n)
{
	ARCH *a = &archs[abiertos[m].a - 1];
	u32 q = abiertos[m].pos < a->n ? a->n - abiertos[m].pos : 0;
	if (n > q)
		n = q;
	memcpy(d, a->d + abiertos[m].pos, n);
	abiertos[m].pos += n;
	return n;
}
u32 sys_mover(u32 m, i32 cuanto, u32 origen) { (void)origen; abiertos[m].pos = (u32)cuanto; return (u32)cuanto; }
void sys_cerrar(u32 m) { abiertos[m].a = 0; }

/* ---- un PE de 32 bits: cabeceras en 0, una sección en 0x1000 (en el
 * archivo, en 0x200) con lo que se le ponga ---- */
#define SEC 0x200
static u8 *haz_pe(int dll, u32 entrada, u32 imp, u32 rsrc, u32 rsrc_tam)
{
	u8 *f = calloc(1, SEC + 0x1000);
	u8 *pe = f + 0x40;
	f[0] = 'M'; f[1] = 'Z';
	*(u32 *)(f + 0x3C) = 0x40;
	memcpy(pe, "PE\0\0", 4);
	*(u16 *)(pe + 4) = 0x14C;
	*(u16 *)(pe + 6) = 1;                 /* una sección */
	*(u16 *)(pe + 20) = 0xE0;
	*(u16 *)(pe + 22) = dll ? 0x2102 : 0x0102;
	*(u16 *)(pe + 24) = 0x10B;
	*(u32 *)(pe + 24 + 16) = entrada;
	*(u32 *)(pe + 24 + 28) = 0x10000000;  /* (ImageBase: aquí nunca se da) */
	*(u32 *)(pe + 24 + 56) = 0x3000;      /* SizeOfImage */
	*(u32 *)(pe + 24 + 60) = SEC;         /* SizeOfHeaders */
	*(u32 *)(pe + 24 + 92) = 16;
	*(u32 *)(pe + 24 + 96 + 8) = imp;
	*(u32 *)(pe + 24 + 96 + 16) = rsrc;
	*(u32 *)(pe + 24 + 96 + 20) = rsrc_tam;
	{
		u8 *s = pe + 24 + 0xE0;
		memcpy(s, ".datos", 6);
		*(u32 *)(s + 8) = 0x1000;         /* VirtualSize */
		*(u32 *)(s + 12) = 0x1000;        /* VirtualAddress */
		*(u32 *)(s + 16) = 0x1000;        /* SizeOfRawData */
		*(u32 *)(s + 20) = SEC;           /* PointerToRawData */
	}
	return f;
}
/* en la sección, la importación de «dll» (sin funciones) en 0x1000 */
static void pon_import(u8 *f, const char *dll)
{
	u8 *s = f + SEC;                      /* VA 0x1000 */
	*(u32 *)(s + 0) = 0x1100;             /* OriginalFirstThunk: vacía */
	*(u32 *)(s + 12) = 0x1080;            /* el nombre */
	*(u32 *)(s + 16) = 0x1110;            /* FirstThunk */
	strcpy((char *)s + 0x80, dll);
}
/* en la sección, un .rsrc en 0x1200: tipo 3, nombre 1, idioma 0x409, 4 octetos en 0x1300 */
static void pon_rsrc(u8 *f)
{
	u8 *r = f + SEC + 0x200;
	*(u16 *)(r + 14) = 1; *(u32 *)(r + 16) = 3; *(u32 *)(r + 20) = 0x80000000 | 24;
	*(u16 *)(r + 24 + 14) = 1; *(u32 *)(r + 24 + 16) = 1; *(u32 *)(r + 24 + 20) = 0x80000000 | 48;
	*(u16 *)(r + 48 + 14) = 1; *(u32 *)(r + 48 + 16) = 0x409; *(u32 *)(r + 48 + 20) = 72;
	*(u32 *)(r + 72) = 0x1300; *(u32 *)(r + 76) = 4;
	memcpy(f + SEC + 0x300, "HOLA", 4);
}
static void archivo(const char *n, u8 *d) { archs[narchs].nombre = n; archs[narchs].d = d; archs[narchs].n = SEC + 0x1000; narchs++; }

/* ---- la DllMain de cada una, de mentira ---- */
static int llamadas_x, b_entra, b_sale, a_modo;
static Modulo *a_misma;
u32 seh_llama_dllmain(void *f, HANDLE h, u32 por_que, void *res, u32 *exc)
{
	Modulo *m;
	(void)f; (void)res; (void)exc;
	for (m = modulos; m && m->base != (u32)h; m = m->sig)
		;
	if (!m)
		return 1;
	if (!strcmp(m->nombre, "X.EXE") || !strcmp(m->nombre, "X2.EXE"))
		llamadas_x++;
	if (!strcmp(m->nombre, "B.DLL"))
		por_que == 1 ? b_entra++ : por_que == 0 ? b_sale++ : 0;
	if (!strcmp(m->nombre, "A.DLL") && por_que == 1) {
		if (a_modo == 1) {
			int fl;
			a_misma = mod_cargar("A.DLL", &fl);     /* (se carga a sí misma) */
		}
		return 0;                                /* FALSE */
	}
	if (!strcmp(m->nombre, "C.DLL") && por_que == 2)
		mod_soltar(m);                           /* (FreeLibrary de sí misma en DLL_THREAD_ATTACH) */
	return 1;
}

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}

int main(void)
{
	int f = 0;
	Modulo *m, *m2;
	u8 *x = haz_pe(0, 0x1400, 0x1000, 0x1200, 0x100), *x2 = haz_pe(0, 0x1400, 0, 0, 0);
	u8 *a = haz_pe(1, 0x1400, 0x1000, 0, 0), *b = haz_pe(1, 0x1400, 0, 0, 0), *c = haz_pe(1, 0x1400, 0, 0, 0);
	u8 *g = haz_pe(1, 0, 0, 0x1200, 0x7FFFFF00);
	pon_import(x, "NOEXISTE.DLL");
	pon_rsrc(x);
	pon_import(a, "B.DLL");
	pon_rsrc(g);
	archivo("X.EXE", x); archivo("X2.EXE", x2); archivo("A.DLL", a); archivo("B.DLL", b); archivo("C.DLL", c); archivo("G.DLL", g);

	/* [1] como datos: un .EXE ajeno con una importación que no está y su entrada */
	m = mod_cargar_ex("C:\\OTRO\\X.EXE", 2, &f);
	dice(m != 0, "[1] LoadLibraryEx(X.EXE, AS_DATAFILE) se carga aunque le falte NOEXISTE.DLL (no importa)");
	dice(llamadas_x == 0, "[1] ... y no se llama a su punto de entrada");
	if (m) {
		dice(m->entrada == 0 && SV(m) == 2, "[1] ... sin entrada, marcada como de datos");
		dice(*(u32 *)(m->base + 0x40 + 24 + 28) == 0x10000000, "[1] ... sin reubicar (la cabecera dice su ImageBase de siempre)");
		dice(m->rsrc == m->base + 0x1200 && !memcmp((void *)(m->base + 0x1300), "HOLA", 4), "[1] ... sus recursos, en su sitio");
		dice(mod_funcion(m, "Algo") == 0, "[1] ... GetProcAddress no da nada de una de datos");
		dice(mod_por_nombre("X.EXE") == 0, "[1] ... GetModuleHandle no la ve");
		m2 = mod_cargar_ex("X.EXE", 0x20, &f);
		dice(m2 == m && m->refs == 2, "[1] otra vez como datos (AS_IMAGE_RESOURCE): la misma, con una cuenta más");
		{
			u32 base = m->base;
			mod_soltar(m2);
			mod_soltar(m);
			dice(mod_de((HANDLE)base) == 0, "[1] FreeLibrary dos veces: se va");
		}
	}
	f = 0;
	m = mod_cargar_ex("X2.EXE", 0x40, &f);
	dice(m && llamadas_x == 0, "[1] LoadLibraryEx(X2.EXE, AS_DATAFILE_EXCLUSIVE): sin importar nada, no se llama a su entrada");
	if (m) {
		u32 base = m->base;
		mod_soltar(m);
		dice(mod_de((HANDLE)base) == 0, "[1] ... y FreeLibrary la quita de la lista");
	}
	m = mod_cargar_ex("X2.EXE", 1, &f);
	dice(m && llamadas_x == 0 && SV(m) == 1, "[1] LoadLibraryEx(X2.EXE, DONT_RESOLVE_DLL_REFERENCES): sin llamar a su entrada");
	if (m) {
		dice(*(u32 *)(m->base + 0x40 + 24 + 28) == m->base, "[1] ... esa sí, reubicada");
		mod_soltar(m);
	}
	m = mod_cargar_ex("X.EXE", 2, &f);
	m2 = mod_cargar("X2.EXE", &f);
	/* (AUDITORÍA rel-0828, C4: antes, LoadLibrary de un .EXE llamaba a su
	 * entrada como si fuera una DllMain: llamadas_x era 1) */
	dice(m2 && m2 != m && llamadas_x == 0, "[1] la normal (LoadLibrary) de otra no reutiliza la de datos; (C4) y, siendo un .EXE sin la marca de DLL, no se llama a su entrada");
	if (m2)
		mod_soltar(m2);
	if (m)
		mod_soltar(m);

	/* [2] la cabecera dice un .rsrc de casi 2 GB: se recorta a la imagen */
	m = mod_cargar_ex("G.DLL", 2, &f);
	dice(m && m->rsrc_tam == 0x3000 - 0x1200, "[2] un .rsrc que dice 0x7FFFFF00 octetos, recortado a lo que queda de la imagen");
	if (m)
		mod_soltar(m);

	/* [6] la DllMain de A.DLL dice FALSE: B.DLL, que cargó al importar, se suelta */
	b_entra = b_sale = 0;
	f = 0;
	m = mod_cargar("A.DLL", &f);
	dice(!m && f == 5, "[6] LoadLibrary(A.DLL) con su DllMain FALSE: falla (ERROR_DLL_INIT_FAILED)");
	dice(b_entra == 1 && b_sale == 1 && mod_por_nombre("B.DLL") == 0, "[6] ... y B.DLL, que A importaba, se ha soltado (DLL_PROCESS_DETACH y fuera de la lista)");
	dice(mod_por_nombre("A.DLL") == 0, "[6] ... y A.DLL no se queda en la lista");

	/* [6] A.DLL se carga a sí misma en su DllMain y luego dice FALSE */
	a_modo = 1;
	a_misma = 0;
	quitadas = 0;
	m = mod_cargar("A.DLL", &f);
	dice(!m && a_misma, "[6] A.DLL se carga a sí misma en su DllMain y falla");
	if (a_misma) {
		/* (antes: a_misma apuntaba a un Modulo ya soltado) */
		dice(a_misma->refs == 1 && !strcmp(a_misma->nombre, "A.DLL"), "[6] ... la cuenta que tomó de sí misma sigue siendo válida");
		dice(*(u8 *)a_misma->base == 'M', "[6] ... y su imagen sigue en memoria (por si dejó algo apuntando ahí)");
		quitadas = 0;
		mod_soltar(a_misma);
		dice(quitadas == 0, "[6] ... al soltarla, la imagen no se quita (se queda fija)");
	}

	/* [6] una DllMain que se suelta a sí misma mientras se recorre la lista */
#ifndef VIEJO
	m = mod_cargar("C.DLL", &f);
	m2 = mod_cargar("B.DLL", &f);
	if (m && m2) {
		Modulo **v;
		u32 n = mods_toma(&v), k, vistas = 0;
		for (k = 0; k < n; k++)
			if (v[k]->entrada && v[k]->iniciada) {
				seh_llama_dllmain((void *)v[k]->entrada, (HANDLE)v[k]->base, 2, 0, 0);
				vistas++;
			}
		mods_suelta(v, n);
		dice(vistas == 2 && mod_por_nombre("C.DLL") == 0 && mod_por_nombre("B.DLL") == m2, "[6] FreeLibrary de sí misma desde DLL_THREAD_ATTACH: se recorre todo y luego se va");
		mod_soltar(m2);
	}
#endif
	/* (AUDITORÍA rel-0828) las cabeceras de un PE ajeno, acotadas */
	{
		/* C1: una segunda sección con VirtualAddress 0xFFFFFFF0 y 0x20 octetos:
		 * «va + traw» daba la vuelta y se escribía 16 octetos ANTES de la imagen */
		u8 *h = haz_pe(1, 0x1400, 0, 0, 0), *pe = h + 0x40, *s2 = pe + 24 + 0xE0 + 40;
		*(u16 *)(pe + 6) = 2;
		memcpy(s2, ".malo", 5);
		*(u32 *)(s2 + 8) = 0x20; *(u32 *)(s2 + 12) = 0xFFFFFFF0; *(u32 *)(s2 + 16) = 0x20; *(u32 *)(s2 + 20) = SEC;
		archivo("H1.DLL", h);
		m = mod_cargar_ex("H1.DLL", 2, &f);
		dice(1, "[C1] una sección con VirtualAddress 0xFFFFFFF0 (como datos): sin escribir delante de la imagen (con el de antes, ASan: heap-buffer-overflow WRITE)");
		if (m)
			mod_soltar(m);
	}
	{
		/* C1: SizeOfImage de 0x200, más pequeño que lo que se lee de cabeceras (0x400) */
		u8 *h = haz_pe(1, 0, 0, 0, 0), *pe = h + 0x40;
		*(u32 *)(pe + 24 + 56) = 0x200;
		*(u32 *)(pe + 24 + 60) = 0x400;
		archivo("H2.DLL", h);
		m = mod_cargar_ex("H2.DLL", 2, &f);
		dice(m == 0 && f == 2, "[C1] SizeOfImage de 0x200 (menos que las cabeceras): no es un PE que se cargue (antes, se escribían 0x400 en 0x200)");
		/* la entrada fuera de la imagen, y un opcional sin el directorio de reubicaciones */
		*(u32 *)(pe + 24 + 56) = 0x3000;
		*(u32 *)(pe + 24 + 16) = 0x7FFFFFF0;
		f = 0;
		m = mod_cargar_ex("H2.DLL", 0, &f);
		dice(m == 0 && f == 2, "[C1] la entrada fuera de la imagen: no se carga");
		*(u32 *)(pe + 24 + 16) = 0;
		*(u16 *)(pe + 20) = 96 + 2 * 8;
		f = 0;
		m = mod_cargar_ex("H2.DLL", 2, &f);
		dice(m == 0 && f == 2, "[C1] un opcional que no llega al directorio de reubicaciones: no se carga");
	}
	{
		/* C2: reubicaciones que apuntan fuera (pg = 0x7FFFFFF0) y una tabla que
		 * dice ser más grande que la imagen; con DONT_RESOLVE_DLL_REFERENCES */
		u8 *h = haz_pe(1, 0, 0, 0, 0), *pe = h + 0x40, *r = h + SEC + 0x400;   /* (RVA 0x1400) */
		*(u32 *)(pe + 24 + 96 + 40) = 0x1400;
		*(u32 *)(pe + 24 + 96 + 44) = 0x7FFFF000;
		*(u32 *)(r + 0) = 0x7FFFFFF0; *(u32 *)(r + 4) = 12; *(u16 *)(r + 8) = 0x3FF0; *(u16 *)(r + 10) = 0x3000;
		*(u32 *)(r + 12) = 0x2000; *(u32 *)(r + 16) = 0x7FFFFFF0;          /* (un bloque que dice medir casi 2 GB) */
		archivo("H3.DLL", h);
		f = 0;
		m = mod_cargar_ex("H3.DLL", 1, &f);
		dice(m != 0, "[C2] reubicaciones con pg 0x7FFFFFF0 y una tabla de 0x7FFFF000: se carga sin escribir fuera (con el de antes, ASan)");
		if (m)
			mod_soltar(m);
		/* y las buenas siguen: una en 0x1800, dentro */
		*(u32 *)(pe + 24 + 96 + 44) = 12;
		*(u32 *)(r + 0) = 0x1000; *(u32 *)(r + 4) = 12; *(u16 *)(r + 8) = 0x3800; *(u16 *)(r + 10) = 0;
		*(u32 *)(h + SEC + 0x800) = 0x10001234;
		f = 0;
		m = mod_cargar_ex("H3.DLL", 1, &f);
		dice(m && *(u32 *)(m->base + 0x1800) == 0x10001234 - 0x10000000 + m->base, "[C2] una reubicación buena (0x1800) se sigue aplicando");
		if (m)
			mod_soltar(m);
	}
	{
		/* C3: una sección con VirtualAddress 0 pisa la cabecera en memoria (con
		 * ceros): los recursos se toman de la copia leída del archivo */
		u8 *h = haz_pe(1, 0, 0, 0x1200, 0x100), *pe = h + 0x40, *s2 = pe + 24 + 0xE0 + 40;
		pon_rsrc(h);
		*(u16 *)(pe + 6) = 2;
		memcpy(s2, ".pisa", 5);
		*(u32 *)(s2 + 8) = 0x400; *(u32 *)(s2 + 12) = 0; *(u32 *)(s2 + 16) = 0x400; *(u32 *)(s2 + 20) = SEC + 0xA00;   /* (ceros) */
		archivo("H4.DLL", h);
		f = 0;
		m = mod_cargar_ex("H4.DLL", 2, &f);
		dice(m && m->rsrc == m->base + 0x1200, "[C3] la cabecera en memoria pisada por una sección en 0: los recursos, los de la cabecera del archivo (antes, ninguno)");
		if (m)
			mod_soltar(m);
	}
	{
		/* (AUDITORÍA rel-0828) S.DLL en la carpeta de trabajo (D:\, un USB) y
		 * en la del sistema (C:\WIN32\): se toma la del sistema */
		char r[128];
		u32 a;
		archs[narchs].nombre = "D:\\S.DLL"; archs[narchs].d = x2; archs[narchs].n = SEC + 0x1000; narchs++;
		archs[narchs].nombre = "C:\\WIN32\\S.DLL"; archs[narchs].d = x2; archs[narchs].n = SEC + 0x1000; narchs++;
		copia_n(carpeta_w32, "C:\\WIN32\\", sizeof carpeta_w32);
		r[0] = 0;
		a = abrir_dll_desde("", "S.DLL", r);
		dice(!ES_ERROR(a) && !strcmp(r, "C:\\WIN32\\S.DLL"), "[DLL] S.DLL en la carpeta de trabajo y en \\WIN32: la del sistema primero (antes, la de trabajo)");
		if (!ES_ERROR(a))
			sys_cerrar(a);
		r[0] = 0;
		a = abrir_dll_desde("", "T.DLL", r);
		dice(ES_ERROR(a), "[DLL] una que no está en ninguna: no se abre");
	}
	{
		/* (AUDITORÍA 0.8.28) la tabla de exportaciones de un archivo ajeno:
		 * NumberOfFunctions enorme y un nombre en 0x7FFFFFF0 (GetProcAddress
		 * leía fuera), y una función reenviada a sí misma («E2.Algo», sin fin) */
		u8 *h = haz_pe(1, 0, 0, 0, 0), *pe = h + 0x40, *e = h + SEC + 0xC00;     /* (RVA 0x1C00) */
		int f = 0;
		*(u32 *)(pe + 24 + 96) = 0x1C00; *(u32 *)(pe + 24 + 96 + 4) = 0x100;
		*(u32 *)(e + 16) = 1;                       /* Base */
		*(u32 *)(e + 20) = 0x7FFFFFFF;              /* NumberOfFunctions */
		*(u32 *)(e + 24) = 1;                       /* NumberOfNames */
		*(u32 *)(e + 28) = 0x1D00; *(u32 *)(e + 32) = 0x1D40; *(u32 *)(e + 36) = 0x1D80;
		*(u32 *)(h + SEC + 0xD40) = 0x7FFFFFF0;     /* el nombre, muy lejos */
		archivo("E1.DLL", h);
		m = mod_cargar_ex("E1.DLL", 1, &f);
		dice(m && mod_funcion(m, "Algo") == 0 && mod_funcion(m, (const char *)0x7000) == 0, "[EXP] exportaciones que se salen de la imagen (un nombre en 0x7FFFFFF0, 2.000 millones de funciones): GetProcAddress no lee fuera, da 0 (con el de antes, ASan)");
		if (m)
			mod_soltar(m);
	}
	{
		u8 *h = haz_pe(1, 0, 0, 0, 0), *pe = h + 0x40, *e = h + SEC + 0xC00;
		int f = 0;
		*(u32 *)(pe + 24 + 96) = 0x1C00; *(u32 *)(pe + 24 + 96 + 4) = 0x200;
		*(u32 *)(e + 16) = 1; *(u32 *)(e + 20) = 1; *(u32 *)(e + 24) = 1;
		*(u32 *)(e + 28) = 0x1D00; *(u32 *)(e + 32) = 0x1D40; *(u32 *)(e + 36) = 0x1D80;
		*(u32 *)(h + SEC + 0xD00) = 0x1D90;          /* la función: dentro de la tabla, reenviada */
		*(u32 *)(h + SEC + 0xD40) = 0x1DC0;          /* su nombre */
		*(u16 *)(h + SEC + 0xD80) = 0;
		strcpy((char *)h + SEC + 0xD90, "E2.Algo");
		strcpy((char *)h + SEC + 0xDC0, "Algo");
		archivo("E2.DLL", h);
		archivo("E2", h);
		m = mod_cargar("E2.DLL", &f);
		dice(m && mod_funcion(m, "Algo") == 0, "[EXP] una función reenviada a sí misma («E2.Algo»): da 0 tras unas vueltas (con el de antes, sin fin: se acaba la pila)");
	}
	printf("carga: %d mal\n", mal);
	return mal != 0;
}
