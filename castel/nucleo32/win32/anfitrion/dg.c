/* anfitrion/dg.c - (0.8.29) «WIN32 COMPRUEBA» (diagnostico.c: comprueba_pe,
 * exporta) en Linux, con ASan y UBSan: los PE de un archivo ajeno, leídos
 * enteros en un bloque justo de su tamaño, con lo que se salía de él antes:
 * e_lfanew 0xFFFFFF80 («pe + 248» daba la vuelta), un descriptor de
 * importación, una lista (ILT) sin su 0 y un nombre sin su 0 pegados al
 * final del archivo, y una DLL de fuera con su tabla de exportaciones que
 * dice 2.000 millones de nombres o una lista que se sale; y lo normal (una
 * función que está y una que falta).
 * Se incluye diagnostico.c; el disco, de mentira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../diagnostico.c"

int printf(const char *, ...);
int fflush(void *);
void *malloc(unsigned long);
void *calloc(unsigned long, unsigned long);
void free(void *);
int vsnprintf(char *, unsigned long, const char *, __builtin_va_list);

void *m_pedir(u32 n) { return n >= 0x3F000000u ? 0 : malloc(n); }
void *m_cero(u32 n) { void *p = m_pedir(n); if (p) memset(p, 0, n); return p; }
void m_soltar(void *p) { free(p); }
int mayus(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
void copia_n(char *d, const char *s, u32 cabe) { u32 k; for (k = 0; s[k] && k + 1 < cabe; k++) d[k] = s[k]; if (cabe) d[k] = 0; }
int fmt(char *d, u32 cabe, const char *f, ...) { __builtin_va_list a; int r; __builtin_va_start(a, f); r = vsnprintf(d, cabe, f, a); __builtin_va_end(a); return r; }
int formato_win(char *d, u32 cabe, const char *f, va_list va) { return vsnprintf(d, cabe, f, va); }
void aviso_serie(const char *f, ...) { (void)f; }
void traza(const char *f, ...) { (void)f; }
void a437(char *d, const char *s, u32 cabe) { copia_n(d, s, cabe); }
int stricmp_(const char *a, const char *b) { while (*a && mayus((u8)*a) == mayus((u8)*b)) a++, b++; return mayus((u8)*a) - mayus((u8)*b); }
void ruta_entera(const char *n, char *d, u32 cabe) { copia_n(d, n, cabe); }
Modulo *mod_exe;
char carpeta_w32[128];
static u32 escrito;
u32 sys_escribir(const void *b, u32 n) { (void)b; escrito += n; return n; }
/* las DLL: ninguna de dentro (todas se buscan fuera) */
int propia_tiene(const char *dll, const char *fn) { (void)dll; (void)fn; return 0; }
int propia_tiene_ord(const char *dll, u32 n) { (void)dll; (void)n; return 0; }
void nombre_dll(const char *r, char *d, u32 cabe) { u32 k; for (k = 0; r[k] && k + 1 < cabe; k++) d[k] = mayus((u8)r[k]); d[k] = 0; }

/* ---- el disco: unos archivos en memoria ---- */
typedef struct { const char *nombre; u8 *d; u32 n; } ARCH;
static ARCH archs[32];
static int narchs;
static struct { int a; u32 pos; } abiertos[16];
u32 sys_abrir(const char *nombre, u32 modo)
{
	int k, j;
	(void)modo;
	for (k = 0; k < narchs; k++)
		if (!strcmp(archs[k].nombre, nombre))
			for (j = 0; j < 16; j++)
				if (!abiertos[j].a) {
					abiertos[j].a = k + 1;
					abiertos[j].pos = 0;
					return j;
				}
	return E_NO_HAY;
}
u32 sys_largo(u32 m) { return archs[abiertos[m].a - 1].n; }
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
void sys_cerrar(u32 m) { abiertos[m].a = 0; }
u32 abrir_dll_desde(const char *carpeta, const char *nombre, char *ruta)
{
	(void)carpeta;
	copia_n(ruta, nombre, 128);
	return sys_abrir(nombre, 0);
}

/* ---- un PE de «n» octetos: cabeceras en 0 y una sección (VA 0x1000) desde
 * 0x200 hasta el final del archivo ---- */
#define SEC 0x200
static u8 *haz(u32 n)
{
	u8 *f = calloc(1, n), *pe = f + 0x40, *s;
	f[0] = 'M'; f[1] = 'Z';
	*(u32 *)(f + 0x3C) = 0x40;
	memcpy(pe, "PE\0\0", 4);
	*(u16 *)(pe + 4) = 0x14C;
	*(u16 *)(pe + 6) = 1;
	*(u16 *)(pe + 20) = 0xE0;
	*(u16 *)(pe + 22) = 0x0102;
	*(u16 *)(pe + 24) = 0x10B;
	*(u32 *)(pe + 24 + 56) = 0x3000;
	*(u32 *)(pe + 24 + 60) = SEC;
	*(u32 *)(pe + 24 + 92) = 16;
	s = pe + 24 + 0xE0;
	memcpy(s, ".datos", 6);
	*(u32 *)(s + 8) = 0x1000;             /* VirtualSize (más que lo que hay) */
	*(u32 *)(s + 12) = 0x1000;
	*(u32 *)(s + 16) = n - SEC;           /* SizeOfRawData: hasta el final */
	*(u32 *)(s + 20) = SEC;
	return f;
}
#define RVA(f, r) ((f) + SEC + (r) - 0x1000)
static void archivo(const char *nombre, u8 *d, u32 n) { archs[narchs].nombre = nombre; archs[narchs].d = d; archs[narchs].n = n; narchs++; }
static void importa_de(u8 *f, u32 dir) { *(u32 *)(f + 0x40 + 24 + 96 + 8) = dir; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}
/* mira «nombre» y da cuántas funciones faltan */
static u32 mira(const char *nombre)
{
	u32 antes = total_faltan;
	comprueba_pe(nombre, "");
	return total_faltan - antes;
}

/* (con un número, solo ese caso: para ver uno a uno lo que fallaba antes) */
static int solo;
static int caso(int k) { return !solo || solo == k; }
int atoi(const char *);

int main(int argc, char **argv)
{
	u8 *f;
	solo = argc > 1 ? atoi(argv[1]) : 0;
	/* lo normal: N.EXE importa E.DLL!Algo (que está) y E.DLL!Otra (que no) */
	if (caso(1)) {
		u8 *e = haz(0x400), *x = haz(0x400);
		u32 *d = (u32 *)RVA(e, 0x1100);
		*(u16 *)(e + 0x40 + 22) = 0x2102;
		*(u32 *)(e + 0x40 + 24 + 96) = 0x1100;            /* exportaciones */
		d[4] = 1; d[5] = 1; d[6] = 1; d[7] = 0x1140; d[8] = 0x1150; d[9] = 0x1160;
		*(u32 *)RVA(e, 0x1140) = 0x1000;
		*(u32 *)RVA(e, 0x1150) = 0x1170;
		*(u16 *)RVA(e, 0x1160) = 0;
		strcpy((char *)RVA(e, 0x1170), "Algo");
		archivo("E.DLL", e, 0x400);
		importa_de(x, 0x1100);
		*(u32 *)RVA(x, 0x1100) = 0x1140; *(u32 *)RVA(x, 0x1100 + 12) = 0x1130; *(u32 *)RVA(x, 0x1100 + 16) = 0x1140;
		strcpy((char *)RVA(x, 0x1130), "E.DLL");
		*(u32 *)RVA(x, 0x1140) = 0x1160; *(u32 *)RVA(x, 0x1144) = 0x1170;
		strcpy((char *)RVA(x, 0x1162), "Algo");
		strcpy((char *)RVA(x, 0x1172), "Otra");
		archivo("N.EXE", x, 0x400);
		dice(mira("N.EXE") == 1, "[COMPRUEBA] lo normal: E.DLL!Algo está y E.DLL!Otra falta (1)");
	}
	/* e_lfanew 0xFFFFFF80: «pe + 248» daba la vuelta y se leía 4 GB más allá */
	if (caso(2)) {
		f = haz(0x400);
		*(u32 *)(f + 0x3C) = 0xFFFFFF80;
		archivo("L.EXE", f, 0x400);
		mira("L.EXE");
		dice(1, "[COMPRUEBA] e_lfanew 0xFFFFFF80: no es un PE, sin leer fuera (antes, ASan)");
	}
	/* el descriptor de importación, en los últimos 8 octetos del archivo */
	if (caso(3)) {
		f = haz(0x400);
		importa_de(f, 0x1000 + 0x200 - 8);
		memset(RVA(f, 0x1000 + 0x200 - 8), 0x11, 8);
		archivo("D.EXE", f, 0x400);
		mira("D.EXE");
		dice(1, "[COMPRUEBA] un descriptor de importación cortado por el final del archivo: sin leer fuera (antes, ASan)");
	}
	/* la lista (ILT) sin su 0, pegada al final; y el nombre de la DLL, sin su 0 */
	if (caso(4)) {
	f = haz(0x400);
	importa_de(f, 0x1100);
	*(u32 *)RVA(f, 0x1100) = 0x11F8; *(u32 *)RVA(f, 0x1100 + 12) = 0x1130; *(u32 *)RVA(f, 0x1100 + 16) = 0x11F8;
	strcpy((char *)RVA(f, 0x1130), "NOESTA.DLL");
	*(u32 *)RVA(f, 0x11F8) = 0x80000001; *(u32 *)RVA(f, 0x11FC) = 0x80000002;
	archivo("I.EXE", f, 0x400);
	dice(mira("I.EXE") == 2, "[COMPRUEBA] una lista de funciones sin su 0 al final del archivo: las 2 que hay, sin leer fuera (antes, ASan)");
	}
	if (caso(5)) {
	f = haz(0x400);
	importa_de(f, 0x1100);
	*(u32 *)RVA(f, 0x1100) = 0x1140; *(u32 *)RVA(f, 0x1100 + 12) = 0x11FA; *(u32 *)RVA(f, 0x1100 + 16) = 0x1140;
	memcpy(RVA(f, 0x11FA), "ABCDEF", 6);
	archivo("M.EXE", f, 0x400);
	mira("M.EXE");
	dice(1, "[COMPRUEBA] el nombre de la DLL sin su 0 al final del archivo: sin leer fuera (antes, ASan)");
	}
	/* una DLL de fuera con la tabla de exportaciones mala */
	if (caso(6)) {
		u8 *e = haz(0x400), *x = haz(0x400);
		u32 *d = (u32 *)RVA(e, 0x1100);
		*(u32 *)(e + 0x40 + 24 + 96) = 0x1100;
		d[4] = 1; d[5] = 0x7FFFFFFF; d[6] = 0x7FFFFFFF; d[7] = 0x1140; d[8] = 0x11F0; d[9] = 0x1160;
		archivo("F.DLL", e, 0x400);
		e = haz(0x400);
		d = (u32 *)RVA(e, 0x1100);
		*(u32 *)(e + 0x40 + 24 + 96) = 0x1100;
		d[4] = 1; d[5] = 1; d[6] = 3; d[7] = 0x11FC; d[8] = 0x11F8; d[9] = 0x1160;   /* (3 nombres en los 8 últimos octetos) */
		*(u32 *)RVA(e, 0x11F8) = 0x11FE; *(u32 *)RVA(e, 0x11FC) = 0x1000;
		archivo("G.DLL", e, 0x400);
		importa_de(x, 0x1100);
		*(u32 *)RVA(x, 0x1100) = 0x1140; *(u32 *)RVA(x, 0x1100 + 12) = 0x1130; *(u32 *)RVA(x, 0x1100 + 16) = 0x1140;
		strcpy((char *)RVA(x, 0x1130), "F.DLL");
		*(u32 *)RVA(x, 0x1114) = 0x1150; *(u32 *)RVA(x, 0x1114 + 12) = 0x1138; *(u32 *)RVA(x, 0x1114 + 16) = 0x1150;
		strcpy((char *)RVA(x, 0x1138), "G.DLL");
		*(u32 *)RVA(x, 0x1140) = 0x1160; *(u32 *)RVA(x, 0x1144) = 0x80000005;
		*(u32 *)RVA(x, 0x1150) = 0x1160;
		strcpy((char *)RVA(x, 0x1162), "Algo");
		archivo("X.EXE", x, 0x400);
		dice(mira("X.EXE") == 3, "[COMPRUEBA] DLL de fuera con 2.000 millones de nombres, o con la lista de nombres al final del archivo: faltan las 3, sin leer fuera (antes, ASan)");
	}
	printf("dg: %d mal\n", mal);
	return mal != 0;
}
