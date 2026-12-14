/* anfitrion/rc.c - (0.8.29) lo que se hace con los recursos de un módulo
 * (recursos.c: iconos, cursores, LoadImage de un recurso o de un archivo;
 * user32.c: LoadString; gdi32.c: mapa_de_dib, el de LoadBitmap) en Linux,
 * con ASan y UBSan: cada recurso pegado al final de una página con 4 MB sin
 * permiso detrás (lo que se lea de más, aunque sea lejos, falla), con lo que
 * se leía detrás en la COMPROBACIÓN 0.8.28 de Claude 1 ([RECURSOS]): un
 * bloque de textos con un largo FF FF al final, un grupo de iconos que dice
 * 0xFFFF entradas, un índice de color que no está en la tabla, un DIB de 54
 * octetos que dice 1000 x 1000, uno de cabecera vieja (12) o con
 * BI_BITFIELDS que dice más de lo que mide, un .BMP de 10 octetos, un .ICO
 * con «off + t» que da la vuelta, un cursor de 2 octetos y un archivo que
 * dice medir 4 GB; y lo normal.
 * Se incluye recursos.c; user32.c y gdi32.c van aparte (prueba.sh los
 * compila y los enlaza con este); el módulo, el disco y el montón (cada
 * bloque con una página sin permiso detrás), de mentira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../recursos.c"
API(i32) LoadStringA(HINSTANCE h, u32 id, char *d, i32 n);
HBITMAP mapa_de_dib(const u8 *p, u32 tam);

int printf(const char *, ...);
int fflush(void *);
int vsnprintf(char *, unsigned long, const char *, __builtin_va_list);
void *mmap(void *, unsigned long, int, int, int, long);
int mprotect(void *, unsigned long, int);
int atoi(const char *);

/* (la memoria del montón, por debajo de 0x7FBF0000, como en Hispa-Pentium:
 * gdi() e icono() no dan por buenos los de más arriba, que es donde pone
 * los suyos ASan en Linux. Cada bloque, al final de sus páginas y con una
 * sin permiso detrás: lo que se lea o se escriba de más, falla) */
static u32 sig_bajo = 0x60000000;
void *m_pedir(u32 n)
{
	u32 pags, r = (n + 15) & ~15u;
	u8 *p;
	if (n >= 0x10000000u)
		return 0;
	pags = (r + 4095) / 4096;
	for (;;) {
		if (sig_bajo + (pags + 1) * 4096 >= 0x7F000000u)
			return 0;
		p = mmap((void *)sig_bajo, (pags + 1) * 4096, 3, 0x22 | 0x100000, -1, 0);   /* (MAP_FIXED_NOREPLACE) */
		sig_bajo += (pags + 1) * 4096;
		if (p == (u8 *)(sig_bajo - (pags + 1) * 4096))
			break;
	}
	mprotect(p + pags * 4096, 4096, 0);
	return p + pags * 4096 - r;
}
void *m_cero(u32 n) { void *p = m_pedir(n); if (p) memset(p, 0, n); return p; }
void m_soltar(void *p) { (void)p; }
int mayus(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
u8 de_uni(u16 w) { return w < 256 ? (u8)w : '?'; }
void copia_n(char *d, const char *s, u32 cabe) { u32 k; for (k = 0; s[k] && k + 1 < cabe; k++) d[k] = s[k]; if (cabe) d[k] = 0; }
int fmt(char *d, u32 cabe, const char *f, ...) { __builtin_va_list a; int r; __builtin_va_start(a, f); r = vsnprintf(d, cabe, f, a); __builtin_va_end(a); return r; }
void traza(const char *f, ...) { (void)f; }
void aviso_serie(const char *f, ...) { (void)f; }
void pon_error(u32 e) { (void)e; }
void a437(char *d, const char *s, u32 cabe) { copia_n(d, s, cabe); }
void ruta_entera(const char *n, char *d, u32 cabe) { copia_n(d, n, cabe); }
Modulo *mod_exe;

/* ---- los recursos: uno por tipo, al final de una página con 4 MB sin
 * permiso detrás ---- */
#define DETRAS (4u << 20)
static u8 *zonas[33];
static const u8 *rec[32];
static u32 rec_tam[32];
/* «d» (n octetos) al final de la página de la zona «z» */
static u8 *al_final(u32 z, const void *d, u32 n)
{
	u8 *p;
	if (!zonas[z]) {
		zonas[z] = mmap(0, 65536 + DETRAS, 0, 0x22, -1, 0);       /* (sin permiso) */
		mprotect(zonas[z], 65536, 3);
	}
	p = zonas[z] + 65536 - n;
	memset(zonas[z], 0, 65536);
	memcpy(p, d, n);
	return p;
}
/* pone el recurso de tipo «t» (cada tipo, en su zona) */
static void pon(u32 t, const void *d, u32 n) { rec[t] = al_final(t, d, n); rec_tam[t] = n; }
void *recurso(HMODULE h, const char *tipo, const char *nombre, u32 *tam)
{
	u32 t = (u32)tipo;
	(void)h; (void)nombre;
	if (t >= 32 || !rec[t])
		return 0;
	if (tam)
		*tam = rec_tam[t];
	return (void *)rec[t];
}

/* ---- el disco: un archivo (en un bloque del montón, justo) ---- */
static const u8 *arch_d;
static u32 arch_n, arch_dice;
u32 sys_abrir(const char *n, u32 modo) { (void)n; (void)modo; return arch_d ? 3 : E_NO_HAY; }
u32 sys_largo(u32 m) { (void)m; return arch_dice; }
u32 sys_leer(u32 m, void *d, u32 n) { (void)m; if (n > arch_n) n = arch_n; memcpy(d, arch_d, n); return n; }
void sys_cerrar(u32 m) { (void)m; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}
static int solo;
static int caso(int k) { return !solo || solo == k; }
/* una cabecera BITMAPINFOHEADER */
static void bih(u8 *p, i32 an, i32 al, u16 bpp, u32 comp, u32 usados)
{
	memset(p, 0, 40);
	*(u32 *)p = 40; *(i32 *)(p + 4) = an; *(i32 *)(p + 8) = al;
	*(u16 *)(p + 12) = 1; *(u16 *)(p + 14) = bpp; *(u32 *)(p + 16) = comp; *(u32 *)(p + 32) = usados;
}

int main(int argc, char **argv)
{
	u8 b[256];
	char t[64];
	solo = argc > 1 ? atoi(argv[1]) : 0;
	if (caso(1)) {
		/* LoadString: el bloque 1 (ids 0-15): «» y «Hola»; luego, con el largo
		 * del primero FF FF y nada más (2 octetos) */
		u16 s[8] = { 0, 4, 'H', 'o', 'l', 'a', 0, 0 };
		pon(6, s, 16);
		dice(LoadStringA((HINSTANCE)1, 1, t, sizeof t) == 4 && !strcmp(t, "Hola"), "[STR] LoadString de un bloque bueno: «Hola»");
		s[1] = 40;
		pon(6, s, 16);
		dice(LoadStringA((HINSTANCE)1, 1, t, sizeof t) == 0, "[STR] un texto que dice 40 letras y el bloque acaba antes: nada, sin leer fuera");
		s[0] = 0xFFFF;
		pon(6, s, 2);
		dice(LoadStringA((HINSTANCE)1, 15, t, sizeof t) == 0, "[STR] un largo FF FF al final del bloque y el texto 15: nada, sin leer fuera (antes, 2 MB detrás)");
	}
	if (caso(2)) {
		/* un grupo de iconos que dice 0xFFFF entradas en 20 octetos; su
		 * imagen, de 8 bits con un solo color y el punto en el 255 */
		u8 g[20] = { 0, 0, 1, 0, 0xFF, 0xFF, 1, 1, 0, 0, 1, 0, 8, 0, 52, 0, 0, 0, 7, 0 };
		HICON i;
		pon(14, g, 20);
		bih(b, 1, 2, 8, 0, 1);
		*(u32 *)(b + 40) = 0x00112233;      /* el color 0 */
		b[44] = 255;                        /* el punto: el color 255 */
		memset(b + 48, 0, 4);               /* la máscara */
		pon(3, b, 52);
		i = LoadIconA((HINSTANCE)1, (const char *)7);
		dice(icono(i) && icono(i)->an == 1 && icono(i)->p[0] == 0xFF000000, "[ICO] un grupo que dice 0xFFFF iconos en 20 octetos y un punto con el color 255 de una tabla de 1: un icono negro, sin leer fuera (antes, ASan)");
	}
	if (caso(3)) {
		/* LoadImage(LR_CREATEDIBSECTION) de un recurso de 54 octetos que dice 1000 x 1000 de 24 bits */
		HANDLE h;
		bih(b, 1000, 1000, 24, 0, 0);
		pon(2, b, 54);
		h = LoadImageA((HINSTANCE)1, (const char *)5, 0, 0, 0, 0x2000);
		dice(h == 0, "[BMP] LR_CREATEDIBSECTION de 54 octetos que dicen 1000 x 1000: nada (antes, se copiaban 3 MB de detrás)");
		bih(b, 2, 2, 24, 0, 0);
		memset(b + 40, 0x7F, 16);
		pon(2, b, 56);
		h = LoadImageA((HINSTANCE)1, (const char *)5, 0, 0, 0, 0x2000);
		dice(h != 0, "[BMP] ... y uno bueno de 2 x 2, sí");
	}
	if (caso(4)) {
		/* LoadBitmap (mapa_de_dib) con la cabecera vieja (12) y con BI_BITFIELDS, diciendo más de lo que miden */
		u8 c[12] = { 12, 0, 0, 0, 0xE8, 0x03, 0xE8, 0x03, 1, 0, 24, 0 };
		pon(2, c, 12);
		dice(LoadBitmapA((HINSTANCE)1, (const char *)5) == 0, "[BMP] LoadBitmap de una cabecera de 12 que dice 1000 x 1000: nada");
		bih(b, 1000, 1000, 32, 3, 0);
		*(u32 *)(b + 40) = 0xFF0000; *(u32 *)(b + 44) = 0xFF00; *(u32 *)(b + 48) = 0xFF;
		pon(2, b, 52);
		dice(LoadBitmapA((HINSTANCE)1, (const char *)5) == 0, "[BMP] ... y una con BI_BITFIELDS de 52 octetos que dice 1000 x 1000: nada (antes, se leían 4 MB detrás)");
		bih(b, 8, 1, 1, 0, 0);
		pon(2, b, 52);
		dice(LoadBitmapA((HINSTANCE)1, (const char *)5) != 0, "[BMP] ... y una buena de 1 bit, sí");
	}
	if (caso(5)) {
		/* LoadImage de un archivo: un .BMP de 10 octetos y un .ICO con «off + t» que da la vuelta */
		static u8 bm[10] = { 'B', 'M' };
		u8 *ic = m_cero(62);
		u8 *x;
		arch_d = x = m_pedir(10); memcpy(x, bm, 10); arch_n = arch_dice = 10;
		dice(LoadImageA(0, "A.BMP", 0, 0, 0, 0x10) == 0, "[ARCH] un .BMP de 10 octetos: nada («tam - 14» daba la vuelta; antes, ASan)");
		m_soltar(x);
		*(u16 *)(ic + 2) = 1; *(u16 *)(ic + 4) = 1;
		*(u32 *)(ic + 6 + 8) = 0xFFFFFFF0;    /* el tamaño */
		*(u32 *)(ic + 6 + 12) = 22;           /* dónde */
		bih(ic + 22, 256, 512, 32, 0, 0);
		arch_d = ic; arch_n = arch_dice = 62;
		dice(LoadImageA(0, "A.ICO", 1, 0, 0, 0x10) == 0, "[ARCH] un .ICO de 62 octetos cuya imagen dice 0xFFFFFFF0 octetos: nada (antes, ASan)");
		m_soltar(ic);
		/* un archivo que dice medir 4 GB (2 menos) */
		x = m_pedir(100); memset(x, 0, 100); x[0] = 'B'; x[1] = 'M';
		arch_d = x; arch_n = 100; arch_dice = 0xFFFFFFFEu;
		dice(LoadImageA(0, "B.BMP", 0, 0, 0, 0x10) == 0, "[ARCH] un archivo que dice medir 4 GB: nada («t + 4» daba la vuelta y se leía en 2 octetos; antes, ASan)");
		m_soltar(x);
		arch_d = 0;
	}
	if (caso(6)) {
		/* un cursor de 2 octetos (CreateIconFromResource, icono_ = FALSE) */
		u8 d[2] = { 0, 0 };
		const u8 *p = al_final(32, d, 2);
		dice(CreateIconFromResource(p, 2, FALSE, 0x30000) == 0, "[CUR] un cursor de 2 octetos: nada («tam - 4» daba la vuelta; antes, se leía detrás)");
	}
	if (caso(7)) {
		/* el grupo, bueno (1 icono); la imagen, con el punto en el color 255 de una tabla de 1 */
		u8 g[20] = { 0, 0, 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 8, 0, 52, 0, 0, 0, 7, 0 };
		HICON i;
		pon(14, g, 20);
		bih(b, 1, 2, 8, 0, 1);
		*(u32 *)(b + 40) = 0x00112233;
		b[44] = 255;
		memset(b + 48, 0, 4);
		pon(3, b, 52);
		i = LoadIconA((HINSTANCE)1, (const char *)7);
		dice(icono(i) && icono(i)->p[0] == 0xFF000000, "[ICO] un punto con el color 255 de una tabla de 1 (biClrUsed 1): negro, sin leer detrás de la imagen (antes, 1 K más allá)");
	}
	printf("rc: %d mal\n", mal);
	return mal != 0;
}
