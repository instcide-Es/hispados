/* anfitrion/ver.c - (AUDITORÍA 0.8.25, M2 y B5) VERSION y los recursos de
 * un PE (instala.c) en Linux, con ASan y UBSan: el árbol de VS_VERSIONINFO
 * con largos que mienten, el búfer más corto que el recurso, el bloque que
 * no ha llenado GetFileVersionInfoA (el de LockResource) y miles al azar;
 * los directorios de recursos que dan la vuelta (rsrc_busca, rsrc_entrada).
 * Se incluye instala.c entero (sus funciones de dentro, static, también);
 * lo de fuera que no se usa aquí lo deja sin resolver el enlazador.
 *   ver BLOQUE.BIN    (el de tools/rcmini.py: «1.2.3.4», «Prueba»)
 * Dice «BIEN ...» o «MAL ...» por cada cosa; ASan corta si se sale.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../instala.c"

int printf(const char *, ...);
void *malloc(unsigned long);
void free(void *);
int rand(void);
void srand(unsigned);
typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
unsigned long fread(void *, unsigned long, unsigned long, FILE *);
int fclose(FILE *);

/* lo de fuera que sí se llama */
void *m_pedir(u32 n) { return malloc(n ? n : 1); }
void m_soltar(void *p) { free(p); }
void pon_error(u32 e) { (void)e; }
static const u16 u80[32] = { 0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F,
	0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178 };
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
int stricmp_(const char *a, const char *b)
{
	while (*a && (*a | 32) == (*b | 32))
		a++, b++;
	return (*a | 32) - (*b | 32);
}

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	if (!bien)
		mal = 1;
}
static int igual(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return *a == *b;
}
/* la clave «c» (en UTF-16) en el bloque: su nodo */
static u8 *nodo_de(u8 *b, u32 t, const char *c)
{
	u32 i, l = 0, k;
	while (c[l])
		l++;
	for (i = 6; i + 2 * (l + 1) <= t; i += 2) {
		for (k = 0; k <= l && b[i + 2 * k] == (u8)c[k] && b[i + 2 * k + 1] == 0; k++)
			;
		if (k > l)
			return b + i - 6;
	}
	return 0;
}
/* un búfer de verdad para el programa, justo de su tamaño (ASan ve si se sale) */
static void *pide(u32 n) { return malloc(n); }

int main(int argc, char **argv)
{
	u8 v[4096], *d, *x;
	u32 t, n, vl, k;
	void *val;
	FILE *f;
	static const WCHAR noh[] = { '\\', 'S', 't', 'r', 'i', 'n', 'g', 'F', 'i', 'l', 'e', 'I', 'n', 'f', 'o', '\\', '0', 'C', '0', 'A', '0', '4', 'B', '0', '\\', 'N', 'o', 'H', 'a', 'y', 0 };
	const char *caminos[] = { "\\", "\\VarFileInfo\\Translation", "\\StringFileInfo\\0C0A04B0\\FileVersion", "\\StringFileInfo\\0C0A04B0\\ProductVersion",
		"\\StringFileInfo\\0C0A04B0\\FileDescription", "\\StringFileInfo\\0C0A04B0\\NoHay", "\\StringFileInfo" };
	if (argc < 2 || !(f = fopen(argv[1], "rb")))
		return 2;
	t = fread(v, 1, sizeof v, f);
	fclose(f);
	n = ((t + 3) & ~3u) * 2 + 8;           /* lo que dice GetFileVersionInfoSize */

	/* 1. lo normal */
	d = pide(n);
	dice(ver_copia(v, t, n, d) && VerQueryValueA(d, "\\StringFileInfo\\0C0A04B0\\FileVersion", &val, &vl) && igual(val, "1.2.3.4")
		&& (u8 *)val >= d + ((t + 3) & ~3u) && (u8 *)val + vl <= d + n, "ver: lo normal, «1.2.3.4» (en ANSI, detrás del árbol y dentro del búfer)");
	dice(VerQueryValueA(d, "\\", &val, &vl) && vl == 52 && *(u32 *)val == 0xFEEF04BD, "ver: la raíz, VS_FIXEDFILEINFO (52 octetos, 0xFEEF04BD)");
	free(d);

	/* 2. (M2) la raíz miente: wLength 0xFFFC (antes, la copia en ANSI iba a 64 K de allí) */
	memcpy(d = pide(4096), v, t);
	*(u16 *)d = 0xFFFC;
	x = pide(n);
	k = ver_copia(d, t, n, x);
	dice(k && VerQueryValueA(x, "\\StringFileInfo\\0C0A04B0\\FileVersion", &val, &vl) && igual(val, "1.2.3.4") && *(u16 *)x == t,
		"ver: (M2) una raíz con wLength 0xFFFC: se queda en lo leído y el texto en ANSI, dentro del búfer");
	free(x);
	free(d);

	/* 3. (M2) la tabla y su última hija mienten; y un camino que no está */
	memcpy(d = pide(4096), v, t);
	*(u16 *)nodo_de(d, t, "0C0A04B0") = 0xFFFF;
	*(u16 *)nodo_de(d, t, "ProductVersion") = 0xFFF0;
	x = pide(n);
	ver_copia(d, t, n, x);
	dice(!VerQueryValueW(x, noh, &val, &vl) && !VerQueryValueA(x, "\\StringFileInfo\\0C0A04B0\\ProductVersion", &val, &vl),
		"ver: (M2) la tabla (0xFFFF) y su hija (0xFFF0) mienten: no se busca fuera de su padre, y lo que no cabe, no está");
	free(x);
	free(d);

	/* 4. (M2) el búfer, de lo justo (t, sin el sitio del ANSI): la copia, aparte */
	x = pide(t);
	dice(ver_copia(v, t, t, x) && VerQueryValueA(x, "\\StringFileInfo\\0C0A04B0\\FileVersion", &val, &vl) && igual(val, "1.2.3.4")
		&& ((u8 *)val < x || (u8 *)val >= x + t), "ver: (M2) un búfer del tamaño del recurso (sin sitio detrás): la copia en ANSI, fuera de él");
	free(x);
	x = pide(40);
	dice(ver_copia(v, t, 40, x) && *(u16 *)x == 40 && !VerQueryValueA(x, "\\StringFileInfo\\0C0A04B0\\FileVersion", &val, &vl),
		"ver: (M2) un búfer de 40 octetos: la raíz, cortada a 40, y lo de después no está");
	free(x);

	/* 5. (M2) el bloque tal cual (LockResource), sin pasar por GetFileVersionInfoA */
	memcpy(x = pide(t), v, t);
	dice(VerQueryValueA(x, "\\StringFileInfo\\0C0A04B0\\FileDescription", &val, &vl) && igual(val, "Prueba") && ((u8 *)val < x || (u8 *)val >= x + t),
		"ver: (M2) el recurso de LockResource (sin sitio detrás): «Prueba», y sin escribir detrás de él");
	free(x);

	/* 6. al azar: 30.000 bloques con octetos cambiados (largos, tipos, claves) */
	srand(25);
	for (k = 0; k < 30000; k++) {
		u32 j, m = 1 + rand() % 8, tt = t - (k % 7 == 0 ? rand() % t : 0), nn = k % 3 ? n : tt;
		memcpy(d = pide(4096), v, t);
		for (j = 0; j < m; j++) {
			u32 p = rand() % tt;
			d[p] = rand() % 4 == 0 ? 0xFF : (u8)rand();
		}
		x = pide(nn ? nn : 1);
		if (nn && ver_copia(d, tt, nn, x))
			for (j = 0; j < sizeof caminos / sizeof *caminos; j++) {
				VerQueryValueA(x, caminos[j], &val, &vl);
				VerQueryValueW(x, noh, &val, &vl);
			}
		/* y el mismo bloque, sin pasar por GetFileVersionInfoA */
		if (tt >= 6 && *(u16 *)d <= tt)
			for (j = 0; j < sizeof caminos / sizeof *caminos; j++)
				VerQueryValueA(d, caminos[j], &val, &vl);
		free(x);
		free(d);
	}
	dice(1, "ver: 30.000 bloques al azar (GetFileVersionInfoA y VerQueryValueA/W): ni una lectura ni una escritura fuera");
	printf("%s\n", mal ? "ver: HAY FALLOS" : "ver: todo bien");
	return mal;
}
