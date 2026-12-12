/* anfitrion/ttc.c - (AUDITORÍA 0.8.25) AddFontResourceExA de msimg32.c en
 * Linux, con ASan y UBSan: una colección .TTC cuya cara está en 0xFFFFFFF8
 * («o + 12» daba la vuelta), un «MZ» de 12 octetos (se leía f + 0x3C fuera),
 * la PRUEBA.TTF de tests/juegos/haz_ttf.py (su familia, «Letra de Prueba»)
 * y 20.000 copias suyas con octetos cambiados. Se incluye msimg32.c.
 *   ttc PRUEBA.TTF
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../msimg32.c"

int printf(const char *, ...);
void *malloc(unsigned long);
void free(void *);
int rand(void);
void srand(unsigned);
typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
unsigned long fread(void *, unsigned long, unsigned long, FILE *);
int fclose(FILE *);

/* el archivo, en memoria: lo que «lee» msimg32.c */
static u8 *archivo;
static u32 tam_archivo;
void *m_pedir(u32 n) { return malloc(n ? n : 1); }
void m_soltar(void *p) { free(p); }
u32 sys_abrir(const char *n, u32 m) { (void)n; (void)m; return 3; }
u32 sys_largo(u32 m) { (void)m; return tam_archivo; }
u32 sys_leer(u32 m, void *d, u32 n) { (void)m; if (n > tam_archivo) n = tam_archivo; memcpy(d, archivo, n); return n; }
void sys_cerrar(u32 m) { (void)m; }
u32 WINAPI GetFileAttributesA(const char *n) { (void)n; return 0x20; }
void copia_n(char *d, const char *s, u32 cabe) { u32 k = 0; if (!cabe) return; while (s[k] && k + 1 < cabe) { d[k] = s[k]; k++; } d[k] = 0; }
void ruta_entera(const char *r, char *d, u32 cabe) { copia_n(d, r, cabe); }
void a437(char *d, const char *s, u32 cabe) { copia_n(d, s, cabe); }
void pon_error(u32 e) { (void)e; }
void traza(const char *f, ...) { (void)f; }
int stricmp_(const char *a, const char *b) { while (*a && (*a | 32) == (*b | 32)) a++, b++; return (*a | 32) - (*b | 32); }
u8 de_uni(u16 w) { return w < 256 ? (u8)w : '?'; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	if (!bien)
		mal = 1;
}
/* el archivo: una copia justa (ASan ve si se lee fuera) */
static void pon(const u8 *d, u32 n)
{
	free(archivo);
	archivo = malloc(n ? n : 1);
	memcpy(archivo, d, n);
	tam_archivo = n;
}
int main(int argc, char **argv)
{
	static const u8 ttc[] = { 't', 't', 'c', 'f', 0, 1, 0, 0, 0, 0, 0, 1, 0xFF, 0xFF, 0xFF, 0xF8 };
	static const u8 mz[12] = { 'M', 'Z' };
	u8 ttf[4096], *x;
	u32 t, k, j;
	char caras[4][32];
	FILE *f;
	if (argc < 2 || !(f = fopen(argv[1], "rb")))
		return 2;
	t = fread(ttf, 1, sizeof ttf, f);
	fclose(f);
	pon(ttc, sizeof ttc);
	dice(caras_de("X.TTC", caras, 4) == 0, "ttc: una colección .TTC con su cara en 0xFFFFFFF8: ninguna (antes, leía fuera)");
	pon(mz, sizeof mz);
	dice(caras_de("X.FON", caras, 4) == 0, "ttc: un «MZ» de 12 octetos: ninguna (antes, leía f + 0x3C fuera)");
	pon(ttf, t);
	dice(caras_de("PRUEBA.TTF", caras, 4) == 1 && !strcmp(caras[0], "Letra de Prueba"), "ttc: PRUEBA.TTF (haz_ttf.py): su familia, «Letra de Prueba»");
	/* una colección con dos caras: la buena y la de 0xFFFFFFF8 */
	x = malloc(20 + t);
	memcpy(x, "ttcf\0\1\0\0\0\0\0\2", 12);
	x[12] = 0; x[13] = 0; x[14] = 0; x[15] = 20;
	x[16] = 0xFF; x[17] = 0xFF; x[18] = 0xFF; x[19] = 0xF8;
	memcpy(x + 20, ttf, t);
	/* (las tablas de la cara son relativas al archivo: se corren 20) */
	{
		u32 o = be32(x + 20 + 12 + 8) + 20;
		x[20 + 12 + 8] = o >> 24; x[20 + 12 + 9] = o >> 16; x[20 + 12 + 10] = o >> 8; x[20 + 12 + 11] = o;
	}
	pon(x, 20 + t);
	dice(caras_de("X.TTC", caras, 4) == 1 && !strcmp(caras[0], "Letra de Prueba"), "ttc: una colección con la buena y la de 0xFFFFFFF8: la buena");
	free(x);
	srand(12);
	x = malloc(t);
	for (k = 0; k < 20000; k++) {
		u32 m = 1 + rand() % 6, tt = k % 5 ? t : rand() % t;
		memcpy(x, ttf, t);
		for (j = 0; j < m; j++)
			x[rand() % t] = rand() % 3 ? (u8)rand() : 0xFF;
		pon(x, tt);
		caras_de("X.TTF", caras, 4);
	}
	free(x);
	dice(1, "ttc: 20.000 .TTF al azar (y cortados): ni una lectura fuera");
	printf("%s\n", mal ? "ttc: HAY FALLOS" : "ttc: todo bien");
	return mal;
}
