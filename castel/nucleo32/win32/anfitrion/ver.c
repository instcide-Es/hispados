/* anfitrion/ver.c - (AUDITORÍA 0.8.25, M2 y B5) VERSION y los recursos de
 * un PE (instala.c) en Linux, con ASan y UBSan: el árbol de VS_VERSIONINFO
 * con largos que mienten, el búfer más corto que el recurso, el bloque que
 * no ha llenado GetFileVersionInfoA (el de LockResource) y miles al azar;
 * (0.8.28) VerQueryValueA ya no escribe detrás del árbol;
 * (B5) los directorios de recursos que dan la vuelta (rsrc_busca,
 * rsrc_entrada) y un .ICO con su imagen más allá del final (ExtractIconA).
 * Se incluye instala.c entero (sus funciones de dentro, static, también);
 * lo de fuera que no se usa aquí lo deja sin resolver el enlazador.
 *   ver BLOQUE.BIN    (el de tools/rcmini.py: «1.2.3.4», «Prueba»)
 * Dice «BIEN ...» o «MAL ...» por cada cosa; ASan corta si se sale.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../instala.c"

int printf(const char *, ...);
void *malloc(unsigned long);
void *calloc(unsigned long, unsigned long);
void free(void *);
int rand(void);
void srand(unsigned);
typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
unsigned long fread(void *, unsigned long, unsigned long, FILE *);
int fclose(FILE *);
typedef union { char c[64]; long a; } HILO_ATR;
int pthread_attr_init(HILO_ATR *);
int pthread_attr_setstacksize(HILO_ATR *, unsigned long);
int pthread_create(unsigned long *, HILO_ATR *, void *(*)(void *), void *);
int pthread_join(unsigned long, void **);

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

/* (B5) un .ICO de mentira para ExtractIconA (en memoria) */
static u8 ico[64];
static u32 ico_tam, ico_pos;
u32 WINAPI GetFileAttributesA(const char *n) { (void)n; return 0x20; }
void a437(char *d, const char *s, u32 cabe) { u32 k; for (k = 0; s[k] && k + 1 < cabe; k++) d[k] = s[k]; d[k] = 0; }
u32 sys_abrir(const char *n, u32 m) { (void)n; (void)m; ico_pos = 0; return 3; }
u32 sys_largo(u32 m) { (void)m; return ico_tam; }
u32 sys_mover(u32 m, i32 c, u32 o) { (void)m; (void)o; ico_pos = (u32)c; return ico_pos; }
u32 sys_mover_a(u32 m, u32 pos) { (void)m; ico_pos = pos; return ico_pos; }   /* (0.8.29) */
u32 sys_leer(u32 m, void *d, u32 n) { (void)m; if (ico_pos > ico_tam) return 0; if (n > ico_tam - ico_pos) n = ico_tam - ico_pos; memcpy(d, ico + ico_pos, n); ico_pos += n; return n; }
void sys_cerrar(u32 m) { (void)m; }
static u32 icono_leido;
HICON WINAPI CreateIconFromResourceEx(const u8 *p, u32 tam, BOOL i, u32 v, i32 an, i32 al, u32 fl)
{
	u32 k, x = 0;
	(void)i; (void)v; (void)an; (void)al; (void)fl;
	for (k = 0; k < tam; k++)               /* (lo lee entero: ASan ve si se sale) */
		x += p[k];
	icono_leido = x + 1;
	return (HICON)7;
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

/* (AUDITORÍA rel-0828, R2) un árbol de 8191 nodos de 8 octetos, uno dentro
 * de otro, en un hilo con 128 K de pila (WIN32.BIN da 256 K como poco) */
static u8 *hondo_v, *hondo_d;
static BOOL hondo_r;
static void *hondo_hilo(void *a)
{
	(void)a;
	hondo_r = ver_copia(hondo_v, 0xFFF8, 2 * 0xFFF8 + 8, hondo_d);
	return 0;
}
static int prueba_honda(void)
{
	u32 o;
	unsigned long h;
	HILO_ATR at;
	hondo_v = calloc(1, 0x10000);
	hondo_d = malloc(2 * 0xFFF8 + 8);
	for (o = 0; o + 8 <= 0xFFF8; o += 8)
		*(u16 *)(hondo_v + o) = (u16)(0xFFF8 - o);     /* wLength; wValueLength 0, wType 0, clave «» */
	pthread_attr_init(&at);
	pthread_attr_setstacksize(&at, 128 * 1024);
	if (pthread_create(&h, &at, hondo_hilo, 0))
		return 0;
	pthread_join(h, 0);
	free(hondo_v);
	free(hondo_d);
	return hondo_r;
}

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

	/* 6. (AUDITORÍA 0.8.26) el búfer de GetFileVersionInfoA, y luego, en el
	 * mismo sitio, «otro» más pequeño con el mismo árbol (lo de detrás ya no
	 * es suyo): VerQueryValueA no escribe detrás del árbol (antes, ponía ahí
	 * la copia en ANSI porque reconocía el búfer por su dirección) */
	d = pide(n);
	ver_copia(v, t, n, d);
	{
		u32 tot = (*(u16 *)d + 3) & ~3u, j, igual_d = 1;
		dice(!memcmp(d + tot, "FE2X", 4), "ver: GetFileVersionInfoA deja la marca FE2X y las copias en ANSI detrás del árbol");
		memset(d + tot, 0xEE, n - tot);
		k = VerQueryValueA(d, "\\StringFileInfo\\0C0A04B0\\FileDescription", &val, &vl);
		for (j = tot; j < n; j++)
			if (d[j] != 0xEE)
				igual_d = 0;
		dice(k && igual(val, "Prueba") && igual_d, "ver: otro búfer en la misma dirección: VerQueryValueA da «Prueba» sin escribir detrás del árbol");
	}
	free(d);

	/* 7. (B5) rsrc_busca: el tamaño del dato (0xFFFFFF00) daba la vuelta y daba un puntero */
	{
		Rsrc R;
		u32 tam = 0;
		u8 *p;
		R.tam = 0x200; R.raiz = 0; R.rva = 0x1000; R.sec = calloc(1, R.tam);
		*(u16 *)(R.sec + 14) = 1; *(u32 *)(R.sec + 16) = 3; *(u32 *)(R.sec + 20) = 0x80000020;
		*(u16 *)(R.sec + 0x20 + 14) = 1; *(u32 *)(R.sec + 0x30) = 1; *(u32 *)(R.sec + 0x34) = 0x80000040;
		*(u16 *)(R.sec + 0x40 + 14) = 1; *(u32 *)(R.sec + 0x50) = 0x409; *(u32 *)(R.sec + 0x54) = 0x60;
		*(u32 *)(R.sec + 0x60) = 0x1000 + 0x100; *(u32 *)(R.sec + 0x64) = 0xFFFFFF00u;
		p = rsrc_busca(&R, 3, 1, 0, 0, &tam);
		dice(!p, "ver: (B5) rsrc_busca, un dato de 0xFFFFFF00 octetos en 0x100 de una sección de 0x200: nulo (antes, un puntero con ese tamaño)");
		*(u32 *)(R.sec + 0x64) = 0x100;
		p = rsrc_busca(&R, 3, 1, 0, 0, &tam);
		dice(p == R.sec + 0x100 && tam == 0x100, "ver: (B5) y el mismo con 0x100 octetos (cabe justo): sí");
		*(u32 *)(R.sec + 0x54) = 0x1F8;  /* la entrada del dato, a 8 del final (le faltan 8) */
		dice(!rsrc_busca(&R, 3, 1, 0, 0, &tam), "ver: (B5) la entrada del dato a 8 octetos del final: nulo");
		/* rsrc_entrada con la raíz en 0xFFFFFFF0 («dir + 16» daba 0) */
		R.raiz = 0xFFFFFFF0u;
		dice(!rsrc_entrada(&R, R.raiz, 3, 0, 0) && !rsrc_cuantos(&R, 3), "ver: (B5) rsrc_entrada y rsrc_cuantos con la raíz en 0xFFFFFFF0: nada (antes, leía fuera)");
		free(R.sec);
	}
	/* 8. (B5) ExtractIconA de un .ICO con la imagen en 0xFFFFFFF0 (con 0x20 de largo, la suma daba la vuelta) */
	memset(ico, 0, sizeof ico);
	*(u16 *)(ico + 2) = 1; *(u16 *)(ico + 4) = 1;
	*(u32 *)(ico + 6 + 8) = 0x20; *(u32 *)(ico + 6 + 12) = 0xFFFFFFF0u;
	ico_tam = 40;
	icono_leido = 0;
	dice(ExtractIconA(0, "C:\\X.ICO", 0) == 0 && !icono_leido, "ver: (B5) ExtractIconA, un .ICO con su imagen en 0xFFFFFFF0: ninguno (antes, leía fuera)");
	*(u32 *)(ico + 6 + 8) = 18; *(u32 *)(ico + 6 + 12) = 22;
	dice(ExtractIconA(0, "C:\\X.ICO", 0) == (HICON)7 && icono_leido, "ver: (B5) y con la imagen dentro (22 + 18 = 40): sí");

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
	dice(prueba_honda(), "ver: (R2) un árbol de 8191 niveles (nodos de 8 octetos) en un hilo de 128 K de pila: sin caerse (tope de 16 niveles)");
	printf("%s\n", mal ? "ver: HAY FALLOS" : "ver: todo bien");
	return mal;
}
