/* anfitrion/lnk.c - (AUDITORÍA 0.8.25, B6) el acceso directo de OLE32.DLL
 * (w32/dx/ole32.c) en Linux, con ASan y UBSan: lnk_lee (lo que lee
 * IPersistFile::Load) con un LinkInfoSize de 0xFFFFFFF0, uno honrado, y
 * 20.000 .LNK al azar; y linea() (las líneas del .MNU) con unos argumentos
 * que llevan «\r\n»: no añaden líneas. Se incluye ole32.c entero.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ole32.c"

int printf(const char *, ...);
void *malloc(unsigned long);
void *calloc(unsigned long, unsigned long);
void free(void *);
void *memcpy(void *, const void *, unsigned long);
int rand(void);
void srand(unsigned);

HANDLE WINAPI LoadLibraryA(const char *n) { (void)n; return 0; }
int WINAPI WideCharToMultiByte(u32 cp, u32 fl, const WCHAR *s, int n, char *d, int cabe, const char *x, int *y)
{
	int k;
	(void)cp; (void)fl; (void)n; (void)x; (void)y;
	for (k = 0; s[k] && k + 1 < cabe; k++)
		d[k] = s[k] < 256 ? (char)s[k] : '?';
	d[k] = 0;
	return k + 1;
}
int WINAPI MultiByteToWideChar(u32 cp, u32 fl, const char *s, int n, WCHAR *d, int cabe)
{
	int k;
	(void)cp; (void)fl; (void)n;
	for (k = 0; s[k] && k + 1 < cabe; k++)
		d[k] = (u8)s[k];
	d[k] = 0;
	return k + 1;
}

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	if (!bien)
		mal = 1;
}
/* un .LNK con LinkInfo: «tam» su LinkInfoSize; la ruta «C:\X.EX» si honrado */
static u8 *lnk(u32 *n, u32 tam, int honrado)
{
	u8 *d;
	*n = 0x4C + 0x1C + (honrado ? 8 : 0);
	d = calloc(1, *n);
	*(u32 *)d = 0x4C;
	memcpy(d + 4, &CLSID_ShellLink_, 16);
	*(u32 *)(d + 0x14) = SLDF_HAS_LINK_INFO;
	*(u32 *)(d + 0x4C) = tam;
	*(u32 *)(d + 0x4C + 8) = 1;
	*(u32 *)(d + 0x4C + 0x10) = honrado ? 0x1C : 0x10000;
	*(u32 *)(d + 0x4C + 0x18) = honrado ? 0x1C + 7 : 0;
	if (honrado)
		memcpy(d + 0x4C + 0x1C, "C:\\X.EX", 8);
	return d;
}
int main(void)
{
	Enlace *e = calloc(1, sizeof *e);
	u8 *d;
	u32 n, k, j;
	char t[1200];
	WCHAR a[80];
	static const char malos[] = "/x\r\nprograma=\\USUARIOS\\ANA\\MALO.BIN\r\nunica=si";

	d = lnk(&n, 0x1C + 8, 1);
	dice(lnk_lee(e, d, n) && e->ruta[0] == 'C' && e->ruta[3] == 'X' && e->ruta[6] == 'X' && !e->ruta[7], "lnk: un .LNK honrado (LinkInfo con «C:\\X.EX»): se lee");
	free(d);
	d = lnk(&n, 0xFFFFFFF0u, 0);
	dice(!lnk_lee(e, d, n), "lnk: (B6) LinkInfoSize 0xFFFFFFF0 (o + tam daba la vuelta): no vale, sin leer fuera");
	free(d);
	/* al azar */
	srand(6);
	for (k = 0; k < 20000; k++) {
		u32 m = 1 + rand() % 6;
		d = lnk(&n, 0x1C + 8, 1);
		*(u32 *)(d + 0x14) = rand() & 0xFF;
		for (j = 0; j < m; j++)
			d[0x14 + rand() % (n - 0x14)] = rand() % 3 ? (u8)rand() : 0xFF;
		lnk_lee(e, d, n);
		free(d);
	}
	dice(1, "lnk: 20.000 .LNK al azar: ni una lectura fuera");
	/* linea(): unos argumentos con saltos de línea */
	for (k = 0; malos[k]; k++)
		a[k] = (u8)malos[k];
	a[k] = 0;
	n = linea(t, "argumentos", a, 80);
	t[n] = 0;
	for (k = j = 0; k < n; k++)
		if (t[k] == '\r' || t[k] == '\n')
			j++;
	dice(j == 2 && t[n - 2] == '\r' && t[n - 1] == '\n', "lnk: (B6) linea() con unos argumentos con «\\r\\n»: una sola línea en el .MNU (los saltos, en espacios)");
	free(e);
	printf("%s\n", mal ? "lnk: HAY FALLOS" : "lnk: todo bien");
	return mal;
}
