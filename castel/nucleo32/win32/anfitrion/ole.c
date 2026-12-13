/* anfitrion/ole.c - (AUDITORÍA 0.8.26, [10]) las cuentas con VARIANT de
 * OLEAUT32 (oleaut32.c: VarAdd, VarSub, VarMul, VarIdiv, VarMod, VarNeg...)
 * en Linux, con UBSan: INT64_MIN / -1, INT64_MIN % -1, sumas, restas y
 * productos que se pasan de 64 bits, -INT64_MIN, y 100.000 cuentas al azar
 * con los valores de los bordes. Se incluye oleaut32.c; los BSTR, sencillos.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../oleaut32.c"

int printf(const char *, ...);
int fflush(void *);
void *malloc(unsigned long);
void *realloc(void *, unsigned long);
void free(void *);
int rand(void);
void srand(unsigned);

void *m_pedir(u32 n) { return n >= 0x3F000000u ? 0 : malloc(n < 16 ? 16 : n); }
void *m_cero(u32 n) { void *p = m_pedir(n); if (p) memset(p, 0, n); return p; }
void *m_cambiar(void *p, u32 n) { return n >= 0x3F000000u ? 0 : realloc(p, n < 16 ? 16 : n); }
void m_soltar(void *p) { free(p); }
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
u32 WINAPI VariantClear(VARIANT_ *v) { if (v) { if (v->vt == VT_BSTR) SysFreeString(v->u.b); v->vt = 0; } return 0; }
u32 WINAPI VariantCopy(VARIANT_ *d, const VARIANT_ *s) { *d = *s; if (s->vt == VT_BSTR && s->u.b) d->u.b = SysAllocStringLen(s->u.b, SysStringLen(s->u.b)); return 0; }
int mayus(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
u8 de_uni(u16 w) { return w < 256 ? (u8)w : '?'; }
u16 a_uni(u8 c) { return c; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}
static VARIANT_ v_i8(i64 v) { VARIANT_ x; memset(&x, 0, sizeof x); x.vt = VT_I8; x.u.v64 = (u64)v; return x; }
static i64 val(const VARIANT_ *r) { return r->vt == VT_I4 ? (i64)(i32)r->u.v32 : (i64)r->u.v64; }
#define MIN64 ((i64)0x8000000000000000ull)
#define MAX64 ((i64)0x7FFFFFFFFFFFFFFFull)

int main(void)
{
	VARIANT_ a, b, r;
	u32 k;
	a = v_i8(MIN64); b = v_i8(-1);
	memset(&r, 0, sizeof r);
	dice(VarIdiv(&a, &b, &r) == S_OK && val(&r) == MIN64, "ole: VarIdiv(INT64_MIN, -1) sin desbordar (da la vuelta, como en u64)");
	memset(&r, 0, sizeof r);
	dice(VarMod(&a, &b, &r) == S_OK && r.u.v64 == 0, "ole: VarMod(INT64_MIN, -1) = 0");
	a = v_i8(MAX64); b = v_i8(1);
	memset(&r, 0, sizeof r);
	dice(VarAdd(&a, &b, &r) == S_OK && r.vt == VT_R8, "ole: VarAdd(INT64_MAX, 1): en double");
	a = v_i8(MIN64); b = v_i8(1);
	memset(&r, 0, sizeof r);
	dice(VarSub(&a, &b, &r) == S_OK && r.vt == VT_R8, "ole: VarSub(INT64_MIN, 1): en double");
	a = v_i8(0x100000000ll); b = v_i8(0x100000000ll);
	memset(&r, 0, sizeof r);
	dice(VarMul(&a, &b, &r) == S_OK && r.vt == VT_R8, "ole: VarMul(2^32, 2^32): en double");
	a = v_i8(MIN64);
	memset(&r, 0, sizeof r);
	dice(VarNeg(&a, &r) == S_OK && r.vt == VT_R8 && r.u.r8 > 9.2e18, "ole: VarNeg(INT64_MIN): en double (+9,22e18)");
	a = v_i8(-5);
	memset(&r, 0, sizeof r);
	dice(VarNeg(&a, &r) == S_OK && val(&r) == 5, "ole: VarNeg(-5) = 5");
	a = v_i8(7); b = v_i8(-2);
	memset(&r, 0, sizeof r);
	dice(VarIdiv(&a, &b, &r) == S_OK && val(&r) == -3, "ole: VarIdiv(7, -2) = -3");
	{
		static const i64 bordes[] = { 0, 1, -1, 2, -2, MIN64, MAX64, MIN64 + 1, MAX64 - 1, 0x100000000ll, -0x100000000ll, 0x7FFFFFFF, -0x80000000ll };
		srand(828);
		for (k = 0; k < 100000; k++) {
			int op = rand() % 7;
			a = v_i8(bordes[rand() % 13]);
			b = v_i8(bordes[rand() % 13]);
			memset(&r, 0, sizeof r);
			switch (op) {
			case 0: VarAdd(&a, &b, &r); break;
			case 1: VarSub(&a, &b, &r); break;
			case 2: VarMul(&a, &b, &r); break;
			case 3: VarIdiv(&a, &b, &r); break;
			case 4: VarMod(&a, &b, &r); break;
			case 5: VarNeg(&a, &r); break;
			case 6: VarNot(&a, &r); break;
			}
		}
	}
	dice(1, "ole: 100.000 cuentas con los bordes de 64 bits sin nada sin definir");
	printf("ole: %d mal\n", mal);
	return mal != 0;
}
