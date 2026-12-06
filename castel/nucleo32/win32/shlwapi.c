/* shlwapi.c - WIN32.BIN (HL-ANTOLOGÍA): SHLWAPI.DLL, que pedía vgui2.dll del
 * Half-Life 1 de Carlos (una función: WIN32 COMPRUEBA no dice cuál cuando
 * falta la DLL entera, así que están las de siempre): las rutas (Path...),
 * los textos (Str..., wnsprintf), el registro (SHGetValue, SHSetValue,
 * SHDeleteKey...). Cada una, en Unicode (lo de dentro) y en la 1252 (la A:
 * se pasa a Unicode, se hace y se vuelve: sin perder nada).
 * Con la documentación pública de Win32 (sala limpia).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"
#include "k32.h"
#define API(t) t WINAPI
/* == SHLWAPI == */

#define MAX_PATH 260
typedef WCHAR W;
u32 WINAPI GetFileAttributesW(const W *n);
HGLOBAL WINAPI LocalAlloc(u32 fl, u32 n);
i32 WINAPI RegOpenKeyExW(HKEY k, const W *s, u32 o, u32 a, HKEY *r);
i32 WINAPI RegQueryValueExW(HKEY k, const W *n, u32 *r, u32 *t, u8 *d, u32 *l);
i32 WINAPI RegCreateKeyExW(HKEY k, const W *s, u32 r, W *c, u32 o, u32 a, void *seg, HKEY *res, u32 *disp);
i32 WINAPI RegSetValueExW(HKEY k, const W *n, u32 r, u32 t, const u8 *d, u32 l);
i32 WINAPI RegDeleteValueW(HKEY k, const W *n);
i32 WINAPI RegDeleteKeyW(HKEY k, const W *s);
i32 WINAPI RegCloseKey(HKEY k);
WCHAR minus_w(WCHAR c);       /* user32mas.c */
WCHAR mayus_w(WCHAR c);

/* ---- lo de los textos en Unicode ---- */
static const W cero_w[1] = { 0 };
static const W exe_w[] = { '.', 'e', 'x', 'e', 0 };
static u32 wl(const W *s) { u32 n = 0; while (s && s[n]) n++; return n; }
static void wcpy(W *d, const W *s) { while ((*d++ = *s++)) ; }
static int es_barra(W c) { return c == '\\' || c == '/'; }
/* A <-> W, en un búfer de MAX_PATH (lo de la 1252 vuelve igual) */
static void aw(W *d, const char *s, u32 cabe) { u32 k; for (k = 0; s && s[k] && k + 1 < cabe; k++) d[k] = a_uni((u8)s[k]); d[k] = 0; }
static void wa(char *d, const W *s, u32 cabe) { u32 k; for (k = 0; s && s[k] && k + 1 < cabe; k++) d[k] = (char)de_uni(s[k]); d[k] = 0; }

/* =========================================================================
 *  Las rutas
 * ========================================================================= */
API(W *) PathFindFileNameW(const W *p)
{
	const W *r = p;
	if (!p)
		return 0;
	for (; *p; p++)
		if ((es_barra(*p) || *p == ':') && p[1] && !es_barra(p[1]))
			r = p + 1;
	return (W *)r;
}
API(W *) PathFindExtensionW(const W *p)
{
	const W *e = 0;
	if (!p)
		return 0;
	for (; *p; p++) {
		if (es_barra(*p) || *p == ' ')
			e = 0;
		else if (*p == '.')
			e = p;
	}
	return (W *)(e ? e : p);
}
static int es_raiz_w(const W *p)
{
	u32 n = wl(p);
	if (n == 1 && es_barra(p[0]))
		return 1;
	if (n == 3 && p[1] == ':' && es_barra(p[2]))
		return 1;
	if (n == 2 && p[1] == ':')
		return 0;
	if (n >= 2 && es_barra(p[0]) && es_barra(p[1])) {
		/* \\servidor o \\servidor\recurso */
		u32 k, barras = 0;
		for (k = 2; k < n; k++)
			if (es_barra(p[k]))
				barras++;
		return barras <= 1 && !(barras == 1 && es_barra(p[n - 1]) && 0);
	}
	return 0;
}
API(BOOL) PathIsRootW(const W *p) { return p && es_raiz_w(p); }
API(BOOL) PathRemoveFileSpecW(W *p)
{
	W *f, *ult = 0, *k;
	if (!p || !*p)
		return FALSE;
	for (k = p; *k; k++)
		if (es_barra(*k))
			ult = k;
	if (!ult) {
		/* «C:archivo» o «archivo» */
		if (p[0] && p[1] == ':') {
			if (!p[2])
				return FALSE;
			p[2] = 0;
			return TRUE;
		}
		p[0] = 0;
		return TRUE;
	}
	f = ult;
	if (f == p) {                                  /* «\archivo» -> «\» */
		if (!p[1])
			return FALSE;
		p[1] = 0;
		return TRUE;
	}
	if (f == p + 1 && es_barra(p[0])) {            /* «\\» */
		return FALSE;
	}
	if (f == p + 2 && p[1] == ':') {              /* «C:\archivo» -> «C:\» */
		if (!p[3])
			return FALSE;
		p[3] = 0;
		return TRUE;
	}
	*f = 0;
	return TRUE;
}
API(void) PathStripPathW(W *p)
{
	W *f = PathFindFileNameW(p);
	if (f && f != p)
		memmove(p, f, (wl(f) + 1) * 2);
}
API(W *) PathAddBackslashW(W *p)
{
	u32 n;
	if (!p)
		return 0;
	n = wl(p);
	if (n && es_barra(p[n - 1]))
		return p + n;
	if (n + 2 > MAX_PATH)
		return 0;
	p[n] = '\\';
	p[n + 1] = 0;
	return p + n + 1;
}
API(W *) PathRemoveBackslashW(W *p)
{
	u32 n;
	if (!p)
		return 0;
	n = wl(p);
	if (!n)
		return p;
	if (es_barra(p[n - 1]) && !es_raiz_w(p)) {
		p[n - 1] = 0;
		return p + n - 1;
	}
	return p + n - 1;
}
API(BOOL) PathIsRelativeW(const W *p)
{
	if (!p || !*p)
		return TRUE;
	return !es_barra(p[0]) && !(p[1] == ':');
}
API(BOOL) PathIsUNCW(const W *p) { return p && es_barra(p[0]) && es_barra(p[1]) && p[2] != '?'; }
/* quita «.» y «..» */
API(BOOL) PathCanonicalizeW(W *d, const W *s)
{
	W t[MAX_PATH];
	u32 o = 0, ini = 0, k = 0, n;
	if (!d || !s) {
		pon_error(87);
		return FALSE;
	}
	n = wl(s);
	if (n >= MAX_PATH) {
		pon_error(87);
		return FALSE;
	}
	/* lo de delante que no se toca: «C:\», «\\», «\» */
	if (s[0] && s[1] == ':') {
		t[o++] = s[0]; t[o++] = ':'; k = 2;
		if (es_barra(s[2])) { t[o++] = '\\'; k = 3; }
	} else if (es_barra(s[0]) && es_barra(s[1])) {
		t[o++] = '\\'; t[o++] = '\\'; k = 2;
	} else if (es_barra(s[0])) {
		t[o++] = '\\'; k = 1;
	}
	ini = o;
	while (k < n) {
		u32 j = k;
		while (j < n && !es_barra(s[j]))
			j++;
		if (j - k == 1 && s[k] == '.') {
			/* nada */
		} else if (j - k == 2 && s[k] == '.' && s[k + 1] == '.') {
			if (o > ini) {
				if (o > ini && t[o - 1] == '\\')
					o--;
				while (o > ini && t[o - 1] != '\\')
					o--;
			}
		} else {
			memcpy(t + o, s + k, (j - k) * 2);
			o += j - k;
			if (j < n)
				t[o++] = '\\';
		}
		k = j < n ? j + 1 : j;
	}
	t[o] = 0;
	if (!t[0]) {
		t[0] = '\\';
		t[1] = 0;
	}
	wcpy(d, t);
	return TRUE;
}
API(W *) PathCombineW(W *d, const W *dir, const W *f)
{
	W t[MAX_PATH * 2];
	if (!d || (!dir && !f)) {
		if (d)
			d[0] = 0;
		return 0;
	}
	if (!f || !*f)
		wcpy(t, dir ? dir : cero_w);
	else if (!dir || !*dir || (f[0] && f[1] == ':') || es_barra(f[0])) {
		if (es_barra(f[0]) && !es_barra(f[1]) && dir && dir[0] && dir[1] == ':') {
			/* «\algo» va a la raíz de la unidad de dir */
			t[0] = dir[0]; t[1] = ':';
			wcpy(t + 2, f);
		} else
			wcpy(t, f);
	} else {
		wcpy(t, dir);
		if (wl(t) + wl(f) + 2 >= MAX_PATH * 2) {
			d[0] = 0;
			return 0;
		}
		PathAddBackslashW(t);
		wcpy(t + wl(t), f);
	}
	if (wl(t) >= MAX_PATH) {
		d[0] = 0;
		return 0;
	}
	PathCanonicalizeW(d, t);
	return d;
}
API(BOOL) PathAppendW(W *p, const W *mas)
{
	W t[MAX_PATH];
	if (!p || !mas)
		return FALSE;
	while (es_barra(*mas) && !es_barra(mas[1]))
		mas++;
	if (!PathCombineW(t, p, mas))
		return FALSE;
	wcpy(p, t);
	return TRUE;
}
API(BOOL) PathFileExistsW(const W *p) { return p && GetFileAttributesW(p) != 0xFFFFFFFFu; }
API(BOOL) PathIsDirectoryW(const W *p)
{
	u32 a = p ? GetFileAttributesW(p) : 0xFFFFFFFFu;
	return a != 0xFFFFFFFFu && (a & 0x10) ? 0x10 : FALSE;
}
API(void) PathRemoveExtensionW(W *p) { W *e = PathFindExtensionW(p); if (e) *e = 0; }
API(BOOL) PathRenameExtensionW(W *p, const W *ext)
{
	W *e = PathFindExtensionW(p);
	if (!e || (e - p) + wl(ext) >= MAX_PATH)
		return FALSE;
	wcpy(e, ext);
	return TRUE;
}
API(BOOL) PathAddExtensionW(W *p, const W *ext)
{
	W *e = PathFindExtensionW(p);
	if (!e || *e)
		return FALSE;
	if (!ext || !*ext)
		ext = exe_w;
	if (wl(p) + wl(ext) >= MAX_PATH)
		return FALSE;
	wcpy(e, ext);
	return TRUE;
}
API(BOOL) PathStripToRootW(W *p)
{
	if (!p)
		return FALSE;
	while (!es_raiz_w(p))
		if (!PathRemoveFileSpecW(p))
			return FALSE;
	return TRUE;
}
API(W *) PathGetArgsW(const W *p)
{
	int dentro = 0;
	if (!p)
		return 0;
	for (; *p; p++) {
		if (*p == '"')
			dentro = !dentro;
		else if (*p == ' ' && !dentro)
			return (W *)p + 1;
	}
	return (W *)p;
}
API(W *) PathFindNextComponentW(const W *p)
{
	if (!p || !*p)
		return 0;
	while (*p && !es_barra(*p))
		p++;
	return (W *)(*p ? p + 1 : p);
}
API(void) PathRemoveBlanksW(W *p)
{
	u32 i = 0, n;
	if (!p)
		return;
	while (p[i] == ' ')
		i++;
	memmove(p, p + i, (wl(p + i) + 1) * 2);
	n = wl(p);
	while (n && p[n - 1] == ' ')
		p[--n] = 0;
}
API(BOOL) PathQuoteSpacesW(W *p)
{
	u32 n = wl(p), k;
	for (k = 0; k < n && p[k] != ' '; k++)
		;
	if (k == n || n + 3 > MAX_PATH)
		return FALSE;
	memmove(p + 1, p, (n + 1) * 2);
	p[0] = '"';
	p[n + 1] = '"';
	p[n + 2] = 0;
	return TRUE;
}
API(void) PathUnquoteSpacesW(W *p)
{
	u32 n = wl(p);
	if (n >= 2 && p[0] == '"' && p[n - 1] == '"') {
		memmove(p, p + 1, (n - 2) * 2);
		p[n - 2] = 0;
	}
}
API(BOOL) PathIsURLW(const W *p)
{
	u32 k = 0;
	if (!p)
		return FALSE;
	while ((p[k] >= 'a' && p[k] <= 'z') || (p[k] >= 'A' && p[k] <= 'Z') || (k && ((p[k] >= '0' && p[k] <= '9') || p[k] == '+' || p[k] == '-' || p[k] == '.')))
		k++;
	return k >= 2 && p[k] == ':';
}
/* los comodines de un nombre (* y ?), sin mayúsculas, con varios patrones
 * separados por «;» */
static int casa(const W *n, const W *p, const W *fin)
{
	for (; p < fin; p++) {
		if (*p == '*') {
			if (p + 1 == fin)
				return 1;
			for (; *n; n++)
				if (casa(n, p + 1, fin))
					return 1;
			return casa(n, p + 1, fin);
		}
		if (!*n)
			return 0;
		if (*p != '?' && minus_w(*p) != minus_w(*n))
			return 0;
		n++;
	}
	return !*n;
}
API(BOOL) PathMatchSpecW(const W *n, const W *spec)
{
	const W *f;
	if (!n || !spec)
		return FALSE;
	f = PathFindFileNameW(n);
	while (*spec) {
		const W *e;
		while (*spec == ' ' || *spec == ';')
			spec++;
		for (e = spec; *e && *e != ';'; e++)
			;
		if (e > spec) {
			const W *t = e;
			while (t > spec && t[-1] == ' ')
				t--;
			if ((t - spec == 3 && spec[0] == '*' && spec[1] == '.' && spec[2] == '*') || casa(f, spec, t))
				return TRUE;
		}
		spec = e;
	}
	return FALSE;
}

/* ---- las A: a Unicode, se hace y vuelve ---- */
#define PATH_A_BOOL(nombre) \
	API(BOOL) nombre##A(char *p) { W t[MAX_PATH]; BOOL r; if (!p) return FALSE; aw(t, p, MAX_PATH); r = nombre##W(t); wa(p, t, MAX_PATH); return r; }
#define PATH_A_VOID(nombre) \
	API(void) nombre##A(char *p) { W t[MAX_PATH]; if (!p) return; aw(t, p, MAX_PATH); nombre##W(t); wa(p, t, MAX_PATH); }
#define PATH_A_PTR(nombre) \
	API(char *) nombre##A(const char *p) { W t[MAX_PATH]; W *r; if (!p) return 0; aw(t, p, MAX_PATH); r = nombre##W(t); return r ? (char *)p + (r - t) : 0; }
#define PATH_A_ES(nombre) \
	API(BOOL) nombre##A(const char *p) { W t[MAX_PATH]; if (!p) return nombre##W(0); aw(t, p, MAX_PATH); return nombre##W(t); }
PATH_A_BOOL(PathRemoveFileSpec)
PATH_A_VOID(PathStripPath)
PATH_A_VOID(PathRemoveExtension)
PATH_A_VOID(PathRemoveBlanks)
PATH_A_VOID(PathUnquoteSpaces)
PATH_A_BOOL(PathQuoteSpaces)
PATH_A_BOOL(PathStripToRoot)
PATH_A_PTR(PathFindFileName)
PATH_A_PTR(PathFindExtension)
PATH_A_PTR(PathGetArgs)
PATH_A_PTR(PathFindNextComponent)
PATH_A_ES(PathIsRoot)
PATH_A_ES(PathIsRelative)
PATH_A_ES(PathIsUNC)
PATH_A_ES(PathFileExists)
PATH_A_ES(PathIsDirectory)
PATH_A_ES(PathIsURL)
/* (las de arriba, hechas con las macros: que hazexp.py las vea) */
/* EXPORTA PathRemoveFileSpecA=PathRemoveFileSpecA */
/* EXPORTA PathStripPathA=PathStripPathA */
/* EXPORTA PathRemoveExtensionA=PathRemoveExtensionA */
/* EXPORTA PathRemoveBlanksA=PathRemoveBlanksA */
/* EXPORTA PathUnquoteSpacesA=PathUnquoteSpacesA */
/* EXPORTA PathQuoteSpacesA=PathQuoteSpacesA */
/* EXPORTA PathStripToRootA=PathStripToRootA */
/* EXPORTA PathFindFileNameA=PathFindFileNameA */
/* EXPORTA PathFindExtensionA=PathFindExtensionA */
/* EXPORTA PathGetArgsA=PathGetArgsA */
/* EXPORTA PathFindNextComponentA=PathFindNextComponentA */
/* EXPORTA PathIsRootA=PathIsRootA */
/* EXPORTA PathIsRelativeA=PathIsRelativeA */
/* EXPORTA PathIsUNCA=PathIsUNCA */
/* EXPORTA PathFileExistsA=PathFileExistsA */
/* EXPORTA PathIsDirectoryA=PathIsDirectoryA */
/* EXPORTA PathIsURLA=PathIsURLA */
API(char *) PathAddBackslashA(char *p)
{
	W t[MAX_PATH];
	W *r;
	if (!p)
		return 0;
	aw(t, p, MAX_PATH);
	r = PathAddBackslashW(t);
	if (!r)
		return 0;
	wa(p, t, MAX_PATH);
	return p + (r - t);
}
API(char *) PathRemoveBackslashA(char *p)
{
	W t[MAX_PATH];
	W *r;
	if (!p)
		return 0;
	aw(t, p, MAX_PATH);
	r = PathRemoveBackslashW(t);
	wa(p, t, MAX_PATH);
	return p + (r - t);
}
API(BOOL) PathCanonicalizeA(char *d, const char *s)
{
	W a[MAX_PATH], b[MAX_PATH];
	if (!d || !s) {
		pon_error(87);
		return FALSE;
	}
	aw(a, s, MAX_PATH);
	if (!PathCanonicalizeW(b, a))
		return FALSE;
	wa(d, b, MAX_PATH);
	return TRUE;
}
API(char *) PathCombineA(char *d, const char *dir, const char *f)
{
	W a[MAX_PATH], b[MAX_PATH], c[MAX_PATH];
	if (!d)
		return 0;
	if (dir) aw(a, dir, MAX_PATH);
	if (f) aw(b, f, MAX_PATH);
	if (!PathCombineW(c, dir ? a : 0, f ? b : 0)) {
		d[0] = 0;
		return 0;
	}
	wa(d, c, MAX_PATH);
	return d;
}
API(BOOL) PathAppendA(char *p, const char *mas)
{
	W a[MAX_PATH], b[MAX_PATH];
	if (!p || !mas)
		return FALSE;
	aw(a, p, MAX_PATH);
	aw(b, mas, MAX_PATH);
	if (!PathAppendW(a, b))
		return FALSE;
	wa(p, a, MAX_PATH);
	return TRUE;
}
API(BOOL) PathRenameExtensionA(char *p, const char *e)
{
	W a[MAX_PATH], b[MAX_PATH];
	BOOL r;
	if (!p || !e)
		return FALSE;
	aw(a, p, MAX_PATH);
	aw(b, e, MAX_PATH);
	r = PathRenameExtensionW(a, b);
	if (r)
		wa(p, a, MAX_PATH);
	return r;
}
API(BOOL) PathAddExtensionA(char *p, const char *e)
{
	W a[MAX_PATH], b[MAX_PATH];
	BOOL r;
	if (!p)
		return FALSE;
	aw(a, p, MAX_PATH);
	if (e) aw(b, e, MAX_PATH);
	r = PathAddExtensionW(a, e ? b : 0);
	if (r)
		wa(p, a, MAX_PATH);
	return r;
}
API(BOOL) PathMatchSpecA(const char *n, const char *s)
{
	W a[MAX_PATH], b[MAX_PATH];
	if (!n || !s)
		return FALSE;
	aw(a, n, MAX_PATH);
	aw(b, s, MAX_PATH);
	return PathMatchSpecW(a, b);
}

/* =========================================================================
 *  Los textos
 * ========================================================================= */
static int cmp_n(const W *a, const W *b, i32 n, int sin_mayus)
{
	i32 k;
	for (k = 0; n < 0 || k < n; k++) {
		W x = a[k], y = b[k];
		if (sin_mayus) {
			x = minus_w(x);
			y = minus_w(y);
		}
		if (x != y)
			return x < y ? -1 : 1;
		if (!x)
			return 0;
	}
	return 0;
}
API(i32) StrCmpW(const W *a, const W *b) { return cmp_n(a, b, -1, 0); }
API(i32) StrCmpIW(const W *a, const W *b) { return cmp_n(a, b, -1, 1); }
API(i32) StrCmpNW(const W *a, const W *b, i32 n) { return cmp_n(a, b, n, 0); }
API(i32) StrCmpNIW(const W *a, const W *b, i32 n) { return cmp_n(a, b, n, 1); }
static W *busca(const W *s, const W *t, int sin_mayus)
{
	u32 n = wl(t);
	if (!s || !t)
		return 0;
	for (; *s; s++)
		if (!cmp_n(s, t, (i32)n, sin_mayus))
			return (W *)s;
	return n ? 0 : (W *)s;
}
API(W *) StrStrW(const W *s, const W *t) { return busca(s, t, 0); }
API(W *) StrStrIW(const W *s, const W *t) { return busca(s, t, 1); }
API(W *) StrChrW(const W *s, W c) { if (!s) return 0; for (; *s; s++) if (*s == c) return (W *)s; return 0; }
API(W *) StrChrIW(const W *s, W c) { if (!s) return 0; for (; *s; s++) if (minus_w(*s) == minus_w(c)) return (W *)s; return 0; }
API(W *) StrRChrW(const W *s, const W *fin, W c)
{
	const W *r = 0;
	if (!s)
		return 0;
	if (!fin)
		fin = s + wl(s);
	for (; s < fin; s++)
		if (*s == c)
			r = s;
	return (W *)r;
}
API(W *) StrPBrkW(const W *s, const W *set) { for (; s && *s; s++) if (StrChrW(set, *s)) return (W *)s; return 0; }
API(i32) StrSpnW(const W *s, const W *set) { i32 n = 0; while (s[n] && StrChrW(set, s[n])) n++; return n; }
API(i32) StrCSpnW(const W *s, const W *set) { i32 n = 0; while (s[n] && !StrChrW(set, s[n])) n++; return n; }
API(W *) StrCpyW(W *d, const W *s) { wcpy(d, s); return d; }
API(W *) StrCpyNW(W *d, const W *s, i32 n)
{
	i32 k;
	if (n <= 0)
		return d;
	for (k = 0; k + 1 < n && s[k]; k++)
		d[k] = s[k];
	d[k] = 0;
	return d;
}
API(W *) StrCatW(W *d, const W *s) { wcpy(d + wl(d), s); return d; }
API(W *) StrCatBuffW(W *d, const W *s, i32 n) { u32 l = wl(d); if ((i32)l < n) StrCpyNW(d + l, s, n - (i32)l); return d; }
API(W *) StrDupW(const W *s)
{
	u32 n = wl(s) + 1;
	W *d = (W *)LocalAlloc(0, n * 2);
	if (d)
		memcpy(d, s ? s : cero_w, n * 2);
	return d;
}
API(BOOL) StrToIntExW(const W *s, u32 fl, i32 *r)
{
	i32 neg = 0;
	u32 v = 0;
	const W *p = s;
	if (!s || !r)
		return FALSE;
	while (*p == ' ' || *p == '\t')
		p++;
	if (*p == '-' || *p == '+')
		neg = *p++ == '-';
	if ((fl & 1) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {   /* STIF_SUPPORT_HEX */
		const W *q = p + 2;
		while (1) {
			W c = *q;
			int x = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
			if (x < 0)
				break;
			v = v * 16 + (u32)x;
			q++;
		}
		if (q == p + 2) {
			*r = 0;
			return FALSE;
		}
		*r = neg ? -(i32)v : (i32)v;
		return TRUE;
	}
	if (*p < '0' || *p > '9') {
		*r = 0;
		return FALSE;
	}
	while (*p >= '0' && *p <= '9')
		v = v * 10 + (u32)(*p++ - '0');
	*r = neg ? -(i32)v : (i32)v;
	return TRUE;
}
API(i32) StrToIntW(const W *s) { i32 r = 0; StrToIntExW(s, 0, &r); return r; }
API(BOOL) StrTrimW(W *s, const W *quita)
{
	u32 i = 0, n;
	BOOL hecho = FALSE;
	if (!s || !quita)
		return FALSE;
	while (s[i] && StrChrW(quita, s[i]))
		i++;
	if (i) {
		memmove(s, s + i, (wl(s + i) + 1) * 2);
		hecho = TRUE;
	}
	n = wl(s);
	while (n && StrChrW(quita, s[n - 1])) {
		s[--n] = 0;
		hecho = TRUE;
	}
	return hecho;
}
/* como el Explorador: las cifras van por su valor («2» antes que «10») */
API(i32) StrCmpLogicalW(const W *a, const W *b)
{
	while (*a && *b) {
		if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9') {
			u64 x = 0, y = 0;
			while (*a >= '0' && *a <= '9') x = x * 10 + (u32)(*a++ - '0');
			while (*b >= '0' && *b <= '9') y = y * 10 + (u32)(*b++ - '0');
			if (x != y)
				return x < y ? -1 : 1;
			continue;
		}
		{
			W x = minus_w(*a), y = minus_w(*b);
			if (x != y)
				return x < y ? -1 : 1;
		}
		a++;
		b++;
	}
	return *a ? 1 : *b ? -1 : 0;
}
/* «532 octetos», «1,30 KB», «12,5 MB»: tres cifras, como el Explorador */
static void tam_texto(u64 n, char *d, u32 cabe)
{
	static const char *const u[] = { "KB", "MB", "GB", "TB", "PB" };
	u64 v100;
	int k = 0;
	if (n < 1024) {
		fmt(d, cabe, "%u bytes", (u32)n);
		return;
	}
	v100 = n * 100 / 1024;
	while (v100 >= 102400 && k < 4) {
		v100 /= 1024;
		k++;
	}
	{
		u32 e = (u32)(v100 / 100), dc = (u32)(v100 % 100);
		if (e >= 100)
			fmt(d, cabe, "%u %s", e, u[k]);
		else if (e >= 10)
			fmt(d, cabe, "%u,%u %s", e, dc / 10, u[k]);
		else
			fmt(d, cabe, "%u,%02u %s", e, dc, u[k]);
	}
}
API(char *) StrFormatByteSizeA(u32 n, char *d, u32 cabe) { if (d && cabe) tam_texto(n, d, cabe); return d; }
API(char *) StrFormatByteSize64A(u64 n, char *d, u32 cabe) { if (d && cabe) tam_texto(n, d, cabe); return d; }
API(W *) StrFormatByteSizeW(u64 n, W *d, u32 cabe) { char t[32]; if (!d || !cabe) return d; tam_texto(n, t, sizeof t); aw(d, t, cabe); return d; }

/* ---- las A ---- */
API(i32) StrCmpIA(const char *a, const char *b) { W x[MAX_PATH], y[MAX_PATH]; aw(x, a, MAX_PATH); aw(y, b, MAX_PATH); return StrCmpIW(x, y); }
API(i32) StrCmpNA(const char *a, const char *b, i32 n) { W x[MAX_PATH], y[MAX_PATH]; aw(x, a, MAX_PATH); aw(y, b, MAX_PATH); return StrCmpNW(x, y, n); }
API(i32) StrCmpNIA(const char *a, const char *b, i32 n) { W x[MAX_PATH], y[MAX_PATH]; aw(x, a, MAX_PATH); aw(y, b, MAX_PATH); return StrCmpNIW(x, y, n); }
static char *busca_a(const char *s, const char *t, int sin_mayus)
{
	u32 n = strlen(t), k;
	if (!s || !t)
		return 0;
	for (; *s; s++) {
		for (k = 0; k < n; k++) {
			char x = s[k], y = t[k];
			if (sin_mayus && minus_w(a_uni((u8)x)) != minus_w(a_uni((u8)y)))
				break;
			if (!sin_mayus && x != y)
				break;
		}
		if (k == n)
			return (char *)s;
	}
	return n ? 0 : (char *)s;
}
API(char *) StrStrA(const char *s, const char *t) { return busca_a(s, t, 0); }
API(char *) StrStrIA(const char *s, const char *t) { return busca_a(s, t, 1); }
API(char *) StrChrA(const char *s, u16 c) { if (!s) return 0; for (; *s; s++) if ((u8)*s == (c & 0xFF)) return (char *)s; return 0; }
API(char *) StrChrIA(const char *s, u16 c) { if (!s) return 0; for (; *s; s++) if (minus_w(a_uni((u8)*s)) == minus_w(a_uni((u8)c))) return (char *)s; return 0; }
API(char *) StrRChrA(const char *s, const char *fin, u16 c)
{
	const char *r = 0;
	if (!s)
		return 0;
	if (!fin)
		fin = s + strlen(s);
	for (; s < fin; s++)
		if ((u8)*s == (c & 0xFF))
			r = s;
	return (char *)r;
}
API(char *) StrRStrIA(const char *s, const char *fin, const char *t)
{
	const char *r = 0, *x;
	if (!s || !t)
		return 0;
	if (!fin)
		fin = s + strlen(s);
	for (x = s; x < fin && (x = busca_a(x, t, 1)) && x < fin; x++)
		r = x;
	return (char *)r;
}
API(char *) StrPBrkA(const char *s, const char *set) { for (; s && *s; s++) if (strchr(set, *s)) return (char *)s; return 0; }
API(i32) StrSpnA(const char *s, const char *set) { i32 n = 0; while (s[n] && strchr(set, s[n])) n++; return n; }
API(i32) StrCSpnA(const char *s, const char *set) { i32 n = 0; while (s[n] && !strchr(set, s[n])) n++; return n; }
API(char *) StrCpyNA(char *d, const char *s, i32 n) { if (n > 0) copia_n(d, s, (u32)n); return d; }
API(char *) StrCatBuffA(char *d, const char *s, i32 n) { u32 l = strlen(d); if ((i32)l < n) copia_n(d + l, s, (u32)(n - (i32)l)); return d; }
API(char *) StrDupA(const char *s)
{
	u32 n = s ? strlen(s) + 1 : 1;
	char *d = (char *)LocalAlloc(0, n);
	if (d)
		memcpy(d, s ? s : "", n);
	return d;
}
API(BOOL) StrToIntExA(const char *s, u32 fl, i32 *r) { W t[64]; if (!s) return FALSE; aw(t, s, 64); return StrToIntExW(t, fl, r); }
API(i32) StrToIntA(const char *s) { i32 r = 0; StrToIntExA(s, 0, &r); return r; }
API(BOOL) StrTrimA(char *s, const char *q)
{
	W a[MAX_PATH], b[64];
	BOOL r;
	if (!s || !q)
		return FALSE;
	aw(a, s, MAX_PATH);
	aw(b, q, 64);
	r = StrTrimW(a, b);
	wa(s, a, MAX_PATH);
	return r;
}
API(BOOL) ChrCmpIA(u16 a, u16 b) { return minus_w(a_uni((u8)a)) != minus_w(a_uni((u8)b)); }
API(BOOL) ChrCmpIW(W a, W b) { return minus_w(a) != minus_w(b); }
/* wnsprintf: wsprintf con lo que cabe (la A, la de USER32; la W, aquí) */
API(i32) wvnsprintfA(char *d, i32 n, const char *f, va_list va)
{
	char t[2048];
	va_list c;
	i32 r, todo;
	if (!d || n <= 0)
		return -1;
	va_copy(c, va);
	todo = formato_win(t, sizeof t, f, c);       /* (lo que mediría entero) */
	va_end(c);
	r = formato_win(d, (u32)n, f, va);
	return todo >= n ? -1 : r;
}
EXPC(i32) wnsprintfA(char *d, i32 n, const char *f, ...)
{
	va_list va;
	i32 r;
	va_start(va, f);
	r = wvnsprintfA(d, n, f, va);
	va_end(va);
	return r;
}
/* la W: %s es un texto de Unicode (%hs, de la 1252), %c una letra de
 * Unicode; %d %u %x %X %ld %lu %lx con su ancho, «-» y «0» */
API(i32) wvnsprintfW(W *d, i32 n, const W *f, va_list va)
{
	i32 o = 0;
	if (!d || n <= 0)
		return -1;
#define PON(c) do { if (o + 1 < n) d[o] = (W)(c); o++; } while (0)
	for (; *f; f++) {
		int izq = 0, ceros = 0, ancho = 0, prec = -1, corto = 0;
		char t[24];
		const W *sw = 0;
		const char *sa = 0;
		i32 largo, k;
		if (*f != '%') {
			PON(*f);
			continue;
		}
		f++;
		for (;; f++) {
			if (*f == '-') izq = 1;
			else if (*f == '0') ceros = 1;
			else if (*f == '#' || *f == ' ' || *f == '+') ;
			else break;
		}
		while (*f >= '0' && *f <= '9')
			ancho = ancho * 10 + (*f++ - '0');
		if (*f == '.') {
			prec = 0;
			f++;
			while (*f >= '0' && *f <= '9')
				prec = prec * 10 + (*f++ - '0');
		}
		if (*f == 'h') { corto = 1; f++; }
		else if (*f == 'l' || *f == 'w') f++;
		else if (*f == 'I' && f[1] == '6' && f[2] == '4') f += 3;
		switch (*f) {
		case 'd': case 'i': fmt(t, sizeof t, "%d", va_arg(va, i32)); sa = t; break;
		case 'u': fmt(t, sizeof t, "%u", va_arg(va, u32)); sa = t; break;
		case 'x': fmt(t, sizeof t, "%x", va_arg(va, u32)); sa = t; break;
		case 'X': fmt(t, sizeof t, "%X", va_arg(va, u32)); sa = t; break;
		case 'p': fmt(t, sizeof t, "%08X", va_arg(va, u32)); sa = t; break;
		case 'c': { static W cc[2]; cc[0] = (W)va_arg(va, u32); if (corto) cc[0] = a_uni((u8)cc[0]); cc[1] = 0; sw = cc; break; }
		case 's':
			if (corto) { sa = va_arg(va, const char *); if (!sa) sa = "(null)"; }
			else { sw = va_arg(va, const W *); if (!sw) sa = "(null)"; }
			break;
		case 'S': sa = va_arg(va, const char *); if (!sa) sa = "(null)"; break;
		case '%': PON('%'); continue;
		case 0: f--; continue;
		default: PON(*f); continue;
		}
		largo = sw ? (i32)wl(sw) : (i32)strlen(sa);
		if (*f == 'c')
			largo = 1;                      /* (también la letra 0) */
		if (prec >= 0 && (*f == 's' || *f == 'S') && largo > prec)
			largo = prec;
		if (!izq)
			for (k = largo; k < ancho; k++)
				PON(ceros && *f != 's' && *f != 'S' ? '0' : ' ');
		for (k = 0; k < largo; k++)
			PON(sw ? sw[k] : a_uni((u8)sa[k]));
		if (izq)
			for (k = largo; k < ancho; k++)
				PON(' ');
	}
#undef PON
	if (o < n) {
		d[o] = 0;
		return o;
	}
	d[n - 1] = 0;
	return -1;
}
EXPC(i32) wnsprintfW(W *d, i32 n, const W *f, ...)
{
	va_list va;
	i32 r;
	va_start(va, f);
	r = wvnsprintfW(d, n, f, va);
	va_end(va);
	return r;
}

/* =========================================================================
 *  El registro (sobre el de ADVAPI32: registro.c)
 * ========================================================================= */
API(u32) SHGetValueW(HKEY k, const W *sub, const W *v, u32 *tipo, void *d, u32 *n)
{
	HKEY h;
	i32 r = RegOpenKeyExW(k, sub, 0, 1, &h);
	if (r)
		return (u32)r;
	r = RegQueryValueExW(h, v, 0, tipo, d, n);
	RegCloseKey(h);
	return (u32)r;
}
API(u32) SHSetValueW(HKEY k, const W *sub, const W *v, u32 tipo, const void *d, u32 n)
{
	HKEY h;
	i32 r = RegCreateKeyExW(k, sub, 0, 0, 0, 2, 0, &h, 0);
	if (r)
		return (u32)r;
	r = RegSetValueExW(h, v, 0, tipo, d, n);
	RegCloseKey(h);
	return (u32)r;
}
API(u32) SHDeleteValueW(HKEY k, const W *sub, const W *v)
{
	HKEY h;
	i32 r = RegOpenKeyExW(k, sub, 0, 2, &h);
	if (r)
		return (u32)r;
	r = RegDeleteValueW(h, v);
	RegCloseKey(h);
	return (u32)r;
}
/* (RegDeleteKey de WIN32.BIN ya se lleva lo de debajo) */
API(u32) SHDeleteKeyW(HKEY k, const W *sub) { return (u32)RegDeleteKeyW(k, sub); }
API(u32) SHDeleteEmptyKeyW(HKEY k, const W *sub) { return (u32)RegDeleteKeyW(k, sub); }
#define A_W(x, b) W b[MAX_PATH]; if (x) aw(b, x, MAX_PATH)
API(u32) SHGetValueA(HKEY k, const char *sub, const char *v, u32 *tipo, void *d, u32 *n)
{
	/* (los textos vuelven en la 1252: se piden en Unicode y se pasan) */
	A_W(sub, s); A_W(v, w);
	u32 t = 0, r, cabe = n ? *n : 0;
	u8 *b;
	if (!n || !d) {
		r = SHGetValueW(k, sub ? s : 0, v ? w : 0, &t, 0, n);
		if (!r && n && (t == 1 || t == 2 || t == 7))
			*n /= 2;
		if (tipo)
			*tipo = t;
		return r;
	}
	b = m_pedir(cabe * 2 + 4);
	if (!b)
		return 8;
	*n = cabe * 2 + 2;
	r = SHGetValueW(k, sub ? s : 0, v ? w : 0, &t, b, n);
	if (!r) {
		if (t == 1 || t == 2 || t == 7) {
			u32 k2, l = *n / 2;
			if (l > cabe)
				r = 234;                           /* ERROR_MORE_DATA */
			else
				for (k2 = 0; k2 < l; k2++)
					((u8 *)d)[k2] = de_uni(((W *)b)[k2]);
			*n = l;
		} else if (*n > cabe)
			r = 234;
		else
			memcpy(d, b, *n);
	}
	m_soltar(b);
	if (tipo)
		*tipo = t;
	return r;
}
API(u32) SHSetValueA(HKEY k, const char *sub, const char *v, u32 tipo, const void *d, u32 n)
{
	A_W(sub, s); A_W(v, w);
	if (tipo == 1 || tipo == 2 || tipo == 7) {
		W *b = m_pedir(n * 2 + 2);
		u32 r, k2;
		if (!b)
			return 8;
		for (k2 = 0; k2 < n; k2++)
			b[k2] = a_uni(((const u8 *)d)[k2]);
		r = SHSetValueW(k, sub ? s : 0, v ? w : 0, tipo, b, n * 2);
		m_soltar(b);
		return r;
	}
	return SHSetValueW(k, sub ? s : 0, v ? w : 0, tipo, d, n);
}
API(u32) SHDeleteValueA(HKEY k, const char *sub, const char *v) { A_W(sub, s); A_W(v, w); return SHDeleteValueW(k, sub ? s : 0, v ? w : 0); }
API(u32) SHDeleteKeyA(HKEY k, const char *sub) { A_W(sub, s); return SHDeleteKeyW(k, sub ? s : 0); }
API(u32) SHDeleteEmptyKeyA(HKEY k, const char *sub) { A_W(sub, s); return SHDeleteEmptyKeyW(k, sub ? s : 0); }
