/* anfitrion/il.c - (AUDITORÍA 0.8.25) las listas de imágenes de COMCTL32
 * (w32/comctl32.c) en Linux, con ASan y UBSan: ImageList_SetImageCount
 * (0x7FFFFFFF), ImageList_Create enorme, DrawIndirect con un xBitmap
 * negativo, Merge con un desplazamiento enorme, ImageList_Read de un BMP de 2
 * bits, de una cabecera de 32767 x 32767 y (0.8.28) de un BMP con biHeight
 * 0x80000000, lo normal (Write y Read de vuelta)
 * y 5.000 flujos al azar. Se incluye comctl32.c; GDI, de mentira (las
 * secciones DIB, en el montón de aquí).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "comctl32.c"

int printf(const char *, ...);
void *malloc(unsigned long);
void *calloc(unsigned long, unsigned long);
void free(void *);
int rand(void);
void srand(unsigned);
void *memcpy(void *, const void *, unsigned long);
void *memset(void *, int, unsigned long);

HANDLE WINAPI GetProcessHeap(void) { return (HANDLE)1; }
void *WINAPI HeapAlloc(HANDLE h, u32 f, u32 n) { (void)h; (void)f; return calloc(1, n ? n : 1); }
int WINAPI HeapFree(HANDLE h, u32 f, void *p) { (void)h; (void)f; free(p); return 1; }
HANDLE WINAPI CreateDIBSection(HANDLE dc, const void *b, u32 u, void **bits, HANDLE s, u32 o)
{
	const BIH *h = b;
	int al = h->al < 0 ? -h->al : h->al;
	(void)dc; (void)u; (void)s; (void)o;
	*bits = calloc((unsigned long)h->an * al, 4);
	return *bits;
}
int WINAPI DeleteObject(HANDLE h) { free(h); return 1; }
HANDLE WINAPI GetDC(HANDLE w) { (void)w; return (HANDLE)2; }
int WINAPI ReleaseDC(HANDLE w, HANDLE d) { (void)w; (void)d; return 1; }
HANDLE WINAPI CreateCompatibleDC(HANDLE d) { (void)d; return (HANDLE)3; }
int WINAPI DeleteDC(HANDLE d) { (void)d; return 1; }
HANDLE WINAPI SelectObject(HANDLE d, HANDLE o) { (void)d; (void)o; return 0; }
int WINAPI BitBlt(HANDLE a, int b, int c, int d, int e, HANDLE f, int g, int h, u32 i) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)i; return 1; }
u32 WINAPI GetSysColor(int i) { (void)i; return 0; }

/* un IStream de mentira: Read (3) y Write (4) sobre un búfer */
typedef struct { void **vt; u8 *d; u32 n, pos, cabe; } FLUJO;
static int WINAPI f_lee(void *o, void *p, u32 n, u32 *h)
{
	FLUJO *f = o;
	if (n > f->n - f->pos) n = f->n - f->pos;
	memcpy(p, f->d + f->pos, n);
	f->pos += n;
	*h = n;
	return 0;
}
static int WINAPI f_es(void *o, void *p, u32 n, u32 *h)
{
	FLUJO *f = o;
	if (n > f->cabe - f->n) n = f->cabe - f->n;
	memcpy(f->d + f->n, p, n);
	f->n += n;
	*h = n;
	return 0;
}
static void *vt[5] = { 0, 0, 0, (void *)f_lee, (void *)f_es };

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	if (!bien)
		mal = 1;
}
int main(void)
{
	HANDLE l, m;
	IMAGELISTDRAWPARAMS p;
	FLUJO f;
	u8 *buf = malloc(1 << 20), c[28], *x;
	u32 k, j, n;

	l = ImageList_Create(16, 16, ILC_MASK | ILC_COLOR32, 4, 4);
	dice(l && ImageList_SetImageCount(l, 3) && ImageList_GetImageCount(l) == 3, "il: lo normal, 16 x 16 con máscara, 3 imágenes");
	dice(!ImageList_SetImageCount(l, 0x7FFFFFFFu) && ImageList_GetImageCount(l) == 3, "il: SetImageCount(0x7FFFFFFF): no (antes, la tira daba la vuelta y se escribía fuera)");
	dice(!ImageList_Create(0x7FFF, 0x7FFF, ILC_COLOR32, 4, 4), "il: Create de 32767 x 32767: nulo");
	memset(&p, 0, sizeof p);
	p.cbSize = 56; p.himl = l; p.i = 1; p.hdcDst = (HANDLE)5; p.xBitmap = -100000; p.yBitmap = -5;
	dice(!ImageList_DrawIndirect(&p), "il: DrawIndirect con xBitmap -100000: no (antes, leía fuera)");
	p.xBitmap = 0; p.yBitmap = 0;
	dice(ImageList_DrawIndirect(&p), "il: y con 0, sí");
	dice(!ImageList_Merge(l, 0, l, 1, 0x7FFFFFF0, 0), "il: Merge con dx 0x7FFFFFF0: nulo (antes, el ancho daba la vuelta)");
	m = ImageList_Merge(l, 0, l, 1, 4, 4);
	dice(m && ImageList_Destroy(m), "il: Merge con (4, 4): sí");
	/* Write y Read de vuelta */
	f.vt = vt; f.d = buf; f.n = 0; f.pos = 0; f.cabe = 1 << 20;
	dice(ImageList_Write(l, &f) && f.n > 28, "il: Write");
	f.pos = 0;
	m = ImageList_Read(&f);
	dice(m && ImageList_GetImageCount(m) == 3 && ImageList_Destroy(m), "il: y Read de vuelta: 3 imágenes");
	n = f.n;
	x = malloc(n);
	memcpy(x, buf, n);
	/* una cabecera de 32767 x 32767 */
	memcpy(c, x, 28);
	c[10] = 0xFF; c[11] = 0x7F; c[12] = 0xFF; c[13] = 0x7F;
	memcpy(buf, c, 28);
	f.pos = 0;
	dice(!ImageList_Read(&f), "il: Read de una cabecera de 32767 x 32767: nulo");
	/* el BMP, de 2 bits */
	memcpy(buf, x, n);
	buf[28 + 28] = 2; buf[28 + 29] = 0;
	f.pos = 0;
	dice(!ImageList_Read(&f), "il: Read de un BMP de 2 bits por punto: nulo (antes, la fila era más corta de lo que se leía)");
	/* (AUDITORÍA 0.8.26) el BMP con biHeight = 0x80000000 */
	memcpy(buf, x, n);
	buf[28 + 22] = 0; buf[28 + 23] = 0; buf[28 + 24] = 0; buf[28 + 25] = 0x80;
	f.pos = 0;
	dice(!ImageList_Read(&f), "il: Read de un BMP con biHeight 0x80000000: nulo (antes, «-al» seguía negativo y leía fuera)");
	memcpy(buf, x, n);
	buf[28 + 22] = 0xFF; buf[28 + 23] = 0xFF; buf[28 + 24] = 0xFF; buf[28 + 25] = 0xFF;
	f.pos = 0;
	m = ImageList_Read(&f);
	dice(1, "il: Read de un BMP con biHeight -1 (de arriba abajo): sin leer fuera");
	if (m)
		ImageList_Destroy(m);
	/* al azar */
	srand(17);
	for (k = 0; k < 5000; k++) {
		memcpy(buf, x, n);
		for (j = 0; j < 1 + (u32)rand() % 6; j++)
			buf[rand() % (k % 2 ? 90 : n)] = rand() % 3 ? (u8)rand() : 0xFF;
		f.n = k % 7 ? n : (u32)rand() % n;
		f.pos = 0;
		m = ImageList_Read(&f);
		if (m) {
			p.himl = m; p.i = 0; p.xBitmap = rand() % 40 - 20; p.yBitmap = rand() % 40 - 20; p.cx = rand() % 40 - 20; p.cy = rand() % 40 - 20;
			ImageList_DrawIndirect(&p);
			ImageList_Destroy(m);
		}
	}
	dice(1, "il: 5.000 flujos al azar (Read y dibujar): ni una lectura ni una escritura fuera");
	ImageList_Destroy(l);
	free(x);
	free(buf);
	printf("%s\n", mal ? "il: HAY FALLOS" : "il: todo bien");
	return mal;
}
