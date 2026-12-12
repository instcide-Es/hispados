/* anfitrion/sa.c - (AUDITORÍA 0.8.25) SAFEARRAY de OLEAUT32 (oleaut32.c) en
 * Linux, con ASan y UBSan: SafeArrayCreate de 65536 x 65536 de un octeto
 * (en 32 bits, 2^32 daba 0 y pedía 1 octeto), SafeArrayRedim a 0x40000001
 * elementos de 4 (pedía 4 y hacía un memset de tamaño negativo), lo normal,
 * y 20.000 operaciones al azar con matrices pequeñas. Se incluye oleaut32.c.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../oleaut32.c"

int printf(const char *, ...);
void *malloc(unsigned long);
void *realloc(void *, unsigned long);
void free(void *);
int rand(void);
void srand(unsigned);

/* el montón de WIN32.BIN no da más de 1 GB */
void *m_pedir(u32 n) { return n >= 0x3F000000u ? 0 : malloc(n < 16 ? 16 : n); }
void *m_cero(u32 n) { void *p = m_pedir(n); if (p) memset(p, 0, n); return p; }
void *m_cambiar(void *p, u32 n) { return n >= 0x3F000000u ? 0 : realloc(p, n < 16 ? 16 : n); }
void m_soltar(void *p) { free(p); }
/* (de pequenas.c y de otro sitio de oleaut32: los BSTR y los VARIANT, sencillos) */
void WINAPI SysFreeString(BSTR b) { if (b) free((u8 *)b - 4); }
u32 WINAPI SysStringLen(BSTR b) { return b ? *(const u32 *)((const u8 *)b - 4) / 2 : 0; }
BSTR WINAPI SysAllocStringLen(const WCHAR *s, u32 n)
{
	u8 *p = malloc(4 + 2 * n + 2);
	*(u32 *)p = 2 * n;
	if (s)
		memcpy(p + 4, s, 2 * n);
	*(WCHAR *)(p + 4 + 2 * n) = 0;
	return (BSTR)(p + 4);
}
u32 WINAPI VariantClear(VARIANT_ *v) { if (v) v->vt = 0; return 0; }
u32 WINAPI VariantCopy(VARIANT_ *d, const VARIANT_ *s) { *d = *s; return 0; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	if (!bien)
		mal = 1;
}
int main(void)
{
	SABOUND b[3] = { { 0x10000, 0 }, { 0x10000, 0 }, { 0, 0 } }, nb;
	i32 ix[3] = { 100, 1, 0 };
	u8 v = 0x41;
	i32 x, y;
	u32 k;
	SAFEARRAY_ *a, *c;

	a = SafeArrayCreate(VT_UI1, 2, b);
	dice(!a, "sa: SafeArrayCreate(VT_UI1, 65536 x 65536): nulo (4 GB no hay; antes, 1 octeto y PutElement escribía fuera)");
	b[0].n = 2; b[0].lb = 1; b[1].n = 3; b[1].lb = 0;
	a = SafeArrayCreate(VT_I4, 2, b);
	ix[0] = 2; ix[1] = 2;
	x = 77;
	y = 0;
	dice(a && !SafeArrayPutElement(a, ix, &x) && !SafeArrayGetElement(a, ix, &y) && y == 77, "sa: lo normal, 2 x 3 de VT_I4: poner y leer el (2, 2)");
	ix[1] = 3;
	dice(SafeArrayPutElement(a, ix, &x) == DISP_E_BADINDEX, "sa: y el (2, 3), fuera: DISP_E_BADINDEX");
	nb.n = 5; nb.lb = 0;
	dice(!SafeArrayRedim(a, &nb) && !SafeArrayCopy(a, &c) && c && !SafeArrayDestroy(c), "sa: Redim de la última a 5 y una copia");
	nb.n = 0x40000001; nb.lb = 0;
	dice(SafeArrayRedim(a, &nb) == E_OUTOFMEMORY, "sa: Redim a 0x40000001 (x 2 de 4 octetos): E_OUTOFMEMORY (antes, 4 octetos y un memset negativo)");
	ix[0] = 2; ix[1] = 4;
	dice(!SafeArrayGetElement(a, ix, &y), "sa: y sigue como estaba (el (2, 4) se lee)");
	SafeArrayDestroy(a);
	b[0].n = 0x1000; b[1].n = 0x1000; b[2].n = 0x1000;
	dice(!SafeArrayCreate(VT_VARIANT, 3, b), "sa: 4096 x 4096 x 4096 de VARIANT: nulo");
	a = SafeArrayCreateVector(VT_UI1, 0, 0);
	dice(a && !SafeArrayDestroy(a), "sa: un vector vacío");
	/* (informativo) un número con un exponente enorme: al momento (antes, mil millones de vueltas) */
	{
		static const WCHAR t[] = { '1', 'e', '9', '9', '9', '9', '9', '9', '9', '9', '9', 0 }, t2[] = { '2', ',', '5', 'e', '2', 0 };
		double r = 0, r2 = 0;
		dice(lee_double(t, &r) && r > 1e300 && lee_double(t2, &r2) && r2 == 250.0, "sa: (informativo) «1e999999999» al momento (infinito) y «2,5e2» = 250");
	}
	/* al azar */
	srand(8);
	for (k = 0; k < 20000; k++) {
		u32 d = 1 + rand() % 3, j;
		static const u16 tipos[] = { VT_UI1, VT_I2, VT_I4, VT_R8, VT_BSTR, VT_VARIANT };
		for (j = 0; j < d; j++) {
			b[j].n = rand() % 6 == 0 ? 0x10000u + rand() % 0x10000 : rand() % 9;   /* (los grandes: juntos pasan de 2^32) */
			b[j].lb = rand() % 5 - 2;
		}
		a = SafeArrayCreate(tipos[rand() % 6], d, b);
		if (!a)
			continue;
		for (j = 0; j < 8; j++) {
			ix[0] = rand() % 12 - 4; ix[1] = rand() % 12 - 4; ix[2] = rand() % 12 - 4;
			if (a->tam <= 8 && !(a->fl & (FADF_BSTR | FADF_VARIANT))) {
				u8 t[16] = { 0 };
				SafeArrayPutElement(a, ix, t);
				SafeArrayGetElement(a, ix, t);
			}
		}
		nb.n = rand() % 4 == 0 ? 0x40000000u + rand() % 16 : rand() % 12;   /* (el grande, más que el tope) */
		nb.lb = 0;
		SafeArrayRedim(a, &nb);
		if (!SafeArrayCopy(a, &c) && c)
			SafeArrayDestroy(c);
		SafeArrayDestroy(a);
	}
	dice(1, "sa: 20.000 matrices al azar (crear, poner, leer, Redim, copiar): ni una escritura fuera");
	printf("%s\n", mal ? "sa: HAY FALLOS" : "sa: todo bien");
	return mal;
}
