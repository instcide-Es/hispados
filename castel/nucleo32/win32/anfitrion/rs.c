/* anfitrion/rs.c - (AUDITORÍA 0.8.26, [2]) los recursos de un módulo
 * (repack.c: FindResourceExW, EnumResourceTypes/Names/Languages, y
 * rs_busca_ficha, que usan también FindResource, LoadString, LoadIcon...)
 * en Linux, con ASan y UBSan: la sección .rsrc pegada al final de una página
 * sin permiso detrás, con un directorio que dice 1000 entradas en 32
 * octetos, un nombre con el desplazamiento fuera, un subdirectorio fuera,
 * una ficha que apunta 2 GB más allá; lo normal (buscar por número, por
 * nombre, «#1», por idioma, enumerar), y 20.000 secciones al azar.
 * Se incluye repack.c; el módulo, de mentira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../repack.c"

int printf(const char *, ...);
int fflush(void *);
void *malloc(unsigned long);
void free(void *);
int rand(void);
void srand(unsigned);
void *mmap(void *, unsigned long, int, int, int, long);
int mprotect(void *, unsigned long, int);
int munmap(void *, unsigned long);

void *m_pedir(u32 n) { return n >= 0x3F000000u ? 0 : malloc(n < 16 ? 16 : n); }
void *m_cero(u32 n) { void *p = m_pedir(n); if (p) memset(p, 0, n); return p; }
void m_soltar(void *p) { free(p); }
int mayus(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
u8 de_uni(u16 w) { return w < 256 ? (u8)w : '?'; }
static u32 error_puesto;
void pon_error(u32 e) { error_puesto = e; }
void traza(const char *f, ...) { (void)f; }

static Modulo falso;
Modulo *mod_de(HANDLE h) { (void)h; return &falso; }
static int vistos;
static BOOL WINAPI ve_tipo(HMODULE h, void *n, i32 lp) { (void)h; (void)n; (void)lp; vistos++; return 1; }
static BOOL WINAPI ve_nombre(HMODULE h, const void *t, void *n, i32 lp) { (void)h; (void)t; (void)n; (void)lp; vistos++; return 1; }
static BOOL WINAPI ve_idioma(HMODULE h, const void *t, const void *n, u16 i, i32 lp) { (void)h; (void)t; (void)n; (void)i; (void)lp; vistos++; return 1; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}
/* «n» octetos al final de una página, con otra sin permiso detrás */
static u8 *pagina_final(u32 n)
{
	u8 *p = mmap(0, 8192, 3, 0x22, -1, 0);
	mprotect(p + 4096, 4096, 0);
	memset(p, 0, 4096);
	return p + 4096 - n;
}
static void pon(u8 *r, u32 tam)
{
	falso.rsrc = (u32)r;
	falso.rsrc_tam = tam;
	falso.base = (u32)r;
	falso.tam = tam;
}
static const WCHAR icono_w[] = { 'I', 'C', 'O', 'N', 'O', 0 };

int main(void)
{
	u8 *r;
	HRSRC x;
	u32 k, e;
	/* lo normal: tipo 3 y «ICONO» (con nombre), nombre 1, idiomas 0x409 y 0x40A */
	r = pagina_final(176);
	*(u16 *)(r + 12) = 1; *(u16 *)(r + 14) = 1;
	*(u32 *)(r + 16) = 0x80000000 | 160; *(u32 *)(r + 20) = 0x80000000 | 32;    /* «ICONO» */
	*(u32 *)(r + 24) = 3; *(u32 *)(r + 28) = 0x80000000 | 32;
	*(u16 *)(r + 32 + 14) = 1; *(u32 *)(r + 32 + 16) = 1; *(u32 *)(r + 32 + 20) = 0x80000000 | 56;
	*(u16 *)(r + 56 + 14) = 2;
	*(u32 *)(r + 56 + 16) = 0x409; *(u32 *)(r + 56 + 20) = 88;
	*(u32 *)(r + 56 + 24) = 0x40A; *(u32 *)(r + 56 + 28) = 104;
	*(u32 *)(r + 88) = 120; *(u32 *)(r + 92) = 4;
	*(u32 *)(r + 104) = 124; *(u32 *)(r + 108) = 4;
	memcpy(r + 120, "HOLAADIO", 8);
	*(u16 *)(r + 160) = 5;
	for (k = 0; k < 5; k++)
		*(u16 *)(r + 162 + 2 * k) = "ICONO"[k];
	pon(r, 176);
	x = FindResourceExW((HMODULE)1, (const WCHAR *)3, (const WCHAR *)1, 0x40A);
	dice(x && !memcmp(r + *(u32 *)x, "ADIO", 4), "lo normal: FindResourceExW(3, 1, 0x40A)");
	x = FindResourceExW((HMODULE)1, (const WCHAR *)3, (const WCHAR *)1, 0);
	dice(x && !memcmp(r + *(u32 *)x, "HOLA", 4), "lo normal: idioma neutro, el primero");
	x = FindResourceExW((HMODULE)1, icono_w, (const WCHAR *)1, 0x409);
	dice(x != 0, "lo normal: el tipo por nombre («ICONO»)");
#ifndef VIEJO       /* (con -DVIEJO, contra el repack.c de antes) */
	e = rs_busca_ficha(&falso, "#3", "#1", 0, 0, &k);
	dice(e && !memcmp(r + *(u32 *)e, "HOLA", 4), "lo normal: «#3» y «#1» en la 1252 (como FindResourceA)");
	e = rs_busca_ficha(&falso, "icono", (const void *)1, 0, 0, &k);
	dice(e != 0, "lo normal: «icono» en minúsculas");
#endif
	x = FindResourceExW((HMODULE)1, (const WCHAR *)3, (const WCHAR *)1, 0x407);
	dice(!x && error_puesto == 1815, "lo normal: un idioma que no está, ERROR_RESOURCE_LANG_NOT_FOUND");
	vistos = 0;
	EnumResourceTypesA((HMODULE)1, ve_tipo, 0);
	EnumResourceNamesW((HMODULE)1, (const WCHAR *)3, ve_nombre, 0);
	EnumResourceLanguagesA((HMODULE)1, (const char *)3, (const char *)1, ve_idioma, 0);
	dice(vistos == 5, "lo normal: 2 tipos, 1 nombre y 2 idiomas enumerados");

	/* 1000 entradas en 32 octetos (antes, leía fuera) */
	r = pagina_final(32);
	*(u16 *)(r + 14) = 1000;
	pon(r, 32);
	vistos = 0;
	EnumResourceTypesA((HMODULE)1, ve_tipo, 0);
	dice(vistos == 0, "un directorio que dice 1000 entradas en 32 octetos: no se recorre");
	x = FindResourceExW((HMODULE)1, (const WCHAR *)3, (const WCHAR *)1, 0);
	dice(!x, "... ni se busca en él");

	/* un nombre con el desplazamiento fuera, y uno que empieza dentro y se sale */
	r = pagina_final(32);
	*(u16 *)(r + 12) = 2;
	*(u32 *)(r + 16) = 0x80000000 | 0x100000; *(u32 *)(r + 20) = 0x80000000;
	*(u32 *)(r + 24) = 0x80000000 | 30; *(u32 *)(r + 28) = 0x80000000;
	*(u16 *)(r + 30) = 0x7FFF;
	pon(r, 32);
	vistos = 0;
	EnumResourceTypesW((HMODULE)1, ve_tipo, 0);
	EnumResourceTypesA((HMODULE)1, ve_tipo, 0);
	dice(vistos == 4, "nombres fuera de la sección: se enumeran vacíos, sin leer fuera");
	x = FindResourceExW((HMODULE)1, icono_w, (const WCHAR *)1, 0);
	dice(!x, "... y buscar por nombre no los lee");

	/* un subdirectorio fuera y una ficha que apunta 2 GB más allá */
	r = pagina_final(72);
	*(u16 *)(r + 14) = 2;
	*(u32 *)(r + 16) = 10; *(u32 *)(r + 20) = 0x80000000 | 24;
	*(u32 *)(r + 24) = 11; *(u32 *)(r + 28) = 0x80000000 | 0x7FFFFFF0;
	*(u16 *)(r + 24 + 14) = 1; *(u32 *)(r + 24 + 16) = 1; *(u32 *)(r + 24 + 20) = 0x80000000 | 48;
	*(u16 *)(r + 48 + 14) = 1; *(u32 *)(r + 48 + 16) = 0x409; *(u32 *)(r + 48 + 20) = 0x7FFF0000;
	pon(r, 72);
	x = FindResourceExW((HMODULE)1, (const WCHAR *)10, (const WCHAR *)1, 0x409);
	dice(!x, "una ficha de datos fuera de la sección: no se da");
	x = FindResourceExW((HMODULE)1, (const WCHAR *)11, (const WCHAR *)1, 0);
	vistos = 0;
	EnumResourceNamesA((HMODULE)1, (const char *)11, ve_nombre, 0);
	dice(!x && vistos == 0, "un subdirectorio fuera: ni se busca ni se enumera");
	*(u32 *)(r + 48 + 20) = 56; *(u32 *)(r + 56) = 0x10; *(u32 *)(r + 60) = 0x7FFFFFFF;
	x = FindResourceExW((HMODULE)1, (const WCHAR *)10, (const WCHAR *)1, 0x409);
	dice(!x, "una ficha que dice 2 GB de datos: no se da");

	/* 20.000 secciones al azar de 16 a 256 octetos */
	srand(828);
	for (k = 0; k < 20000; k++) {
		u32 n = 16 + rand() % 241, j;
		WCHAR w[4] = { 'A', 'B', 0, 0 };
		r = pagina_final(n);
		for (j = 0; j < n; j++)
			r[j] = rand() % 4 ? rand() % 8 : rand();
		if (n >= 20 && rand() % 2)
			*(u32 *)(r + 16) = 0x80000000 | (rand() % n);
		pon(r, n);
		EnumResourceTypesA((HMODULE)1, ve_tipo, 0);
		EnumResourceTypesW((HMODULE)1, ve_tipo, 0);
		EnumResourceNamesA((HMODULE)1, (const char *)(u32)(rand() % 8), ve_nombre, 0);
		EnumResourceLanguagesW((HMODULE)1, (const WCHAR *)(u32)(rand() % 8), (const WCHAR *)(u32)(rand() % 8), ve_idioma, 0);
		FindResourceExW((HMODULE)1, rand() % 2 ? w : (const WCHAR *)(u32)(rand() % 8), (const WCHAR *)(u32)(rand() % 8), rand() % 2 ? 0 : 0x409);
#ifndef VIEJO
		rs_busca_ficha(&falso, "AB", "#2", 0, 0, &e);
#endif
		munmap((void *)(((u32)r) & ~4095u), 8192);
	}
	dice(1, "20.000 secciones al azar sin leer fuera");
	printf("rs: %d mal\n", mal);
	return mal != 0;
}
