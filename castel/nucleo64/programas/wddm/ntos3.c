/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/ntos3.c - WDDMD, etapa W2: la «biblioteca» de
 * ntoskrnl.exe que pide un driver grande (lo que no toca la máquina): las
 * cadenas (Rtl*), los mapas de bits, las tablas genéricas, lo de seguridad
 * (SID, ACL y descriptores), la versión de Windows que decimos ser, y las
 * funciones de C de Microsoft (strcpy_s, _snwprintf...).
 * Todo escrito de cero desde la documentación pública (Microsoft Learn).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "nt.h"

/* ---- cadenas ---- */
static WCHAR mayus(WCHAR c)
{
    if (c >= 'a' && c <= 'z') return (WCHAR)(c - 32);
    if ((c >= 0xE0 && c <= 0xFE && c != 0xF7)) return (WCHAR)(c - 32);      /* las letras con tilde de Latin-1 */
    return c;
}
static MS WCHAR RtlUpcaseUnicodeChar(WCHAR c) { return mayus(c); }
static MS WCHAR RtlAnsiCharToUnicodeChar(unsigned char **p) { return *(*p)++; }
static MS LONG RtlCompareUnicodeString(const UNICODE_STRING *a, const UNICODE_STRING *b, BOOLEAN sin_mayus)
{
    size_t na = a->Length / 2u, nb = b->Length / 2u, n = na < nb ? na : nb;
    for (size_t i = 0; i < n; i++) {
        WCHAR x = a->Buffer[i], y = b->Buffer[i];
        if (sin_mayus) { x = mayus(x); y = mayus(y); }
        if (x != y) return (LONG)x - (LONG)y;
    }
    return (LONG)na - (LONG)nb;
}
static MS BOOLEAN RtlEqualUnicodeString(const UNICODE_STRING *a, const UNICODE_STRING *b, BOOLEAN sin_mayus)
{ return a->Length == b->Length && !RtlCompareUnicodeString(a, b, sin_mayus); }
static MS void RtlCopyUnicodeString(UNICODE_STRING *d, const UNICODE_STRING *s)
{
    if (!s) { d->Length = 0; return; }
    USHORT n = s->Length < d->MaximumLength ? s->Length : d->MaximumLength;
    memcpy(d->Buffer, s->Buffer, n); d->Length = n;
    if (n + 2u <= d->MaximumLength) d->Buffer[n / 2] = 0;
}
static MS NTSTATUS RtlAppendUnicodeStringToString(UNICODE_STRING *d, const UNICODE_STRING *s)
{
    if ((unsigned)d->Length + s->Length > d->MaximumLength) return STATUS_BUFFER_TOO_SMALL;
    memcpy((char *)d->Buffer + d->Length, s->Buffer, s->Length); d->Length = (USHORT)(d->Length + s->Length);
    if (d->Length + 2u <= d->MaximumLength) d->Buffer[d->Length / 2] = 0;
    return STATUS_SUCCESS;
}
static MS NTSTATUS RtlAppendUnicodeToString(UNICODE_STRING *d, const WCHAR *w)
{ UNICODE_STRING s; RtlInitUnicodeString(&s, w); return w ? RtlAppendUnicodeStringToString(d, &s) : STATUS_SUCCESS; }
static MS BOOLEAN RtlCreateUnicodeString(UNICODE_STRING *d, const WCHAR *w)
{
    size_t n = wlargo(w) * 2;
    d->Buffer = ar_pide(n + 2, 16, 0); if (!d->Buffer) return 0;
    memcpy(d->Buffer, w, n); d->Buffer[n / 2] = 0; d->Length = (USHORT)n; d->MaximumLength = (USHORT)(n + 2);
    return 1;
}
static MS NTSTATUS RtlUnicodeStringToAnsiString(ANSI_STRING *a, const UNICODE_STRING *u, BOOLEAN pide)
{
    size_t n = u->Length / 2u;
    if (pide) { a->Buffer = ar_pide(n + 1, 16, 0); if (!a->Buffer) return STATUS_NO_MEMORY; a->MaximumLength = (USHORT)(n + 1); }
    else if (a->MaximumLength < n + 1) return STATUS_BUFFER_OVERFLOW;
    for (size_t i = 0; i < n; i++) a->Buffer[i] = u->Buffer[i] < 256 ? (char)u->Buffer[i] : '?';
    a->Buffer[n] = 0; a->Length = (USHORT)n;
    return STATUS_SUCCESS;
}
static MS void RtlFreeAnsiString(ANSI_STRING *a) { ar_suelta(a->Buffer); a->Buffer = NULL; a->Length = a->MaximumLength = 0; }
static MS NTSTATUS RtlUnicodeToMultiByteN(char *d, ULONG cabe, ULONG *puestos, const WCHAR *w, ULONG octetos)
{
    ULONG n = octetos / 2; if (n > cabe) n = cabe;
    for (ULONG i = 0; i < n; i++) d[i] = w[i] < 256 ? (char)w[i] : '?';
    if (puestos) *puestos = n;
    return n < octetos / 2 ? STATUS_BUFFER_OVERFLOW : STATUS_SUCCESS;
}
static MS NTSTATUS RtlUnicodeToMultiByteSize(ULONG *n, const WCHAR *w, ULONG octetos) { *n = octetos / 2; return STATUS_SUCCESS; }
static MS NTSTATUS RtlMultiByteToUnicodeN(WCHAR *d, ULONG cabe, ULONG *puestos, const char *s, ULONG n)
{
    ULONG k = cabe / 2 < n ? cabe / 2 : n;
    for (ULONG i = 0; i < k; i++) d[i] = (unsigned char)s[i];
    if (puestos) *puestos = k * 2;
    return k < n ? STATUS_BUFFER_OVERFLOW : STATUS_SUCCESS;
}
static MS NTSTATUS RtlUnicodeStringToInteger(const UNICODE_STRING *u, ULONG base, ULONG *v)
{
    size_t n = u->Length / 2u, i = 0; int neg = 0; ULONG r = 0;
    while (i < n && u->Buffer[i] <= ' ') i++;
    if (i < n && (u->Buffer[i] == '+' || u->Buffer[i] == '-')) neg = u->Buffer[i++] == '-';
    if (!base) {
        base = 10;
        if (i + 1 < n && u->Buffer[i] == '0') {
            WCHAR c = u->Buffer[i + 1];
            if (c == 'x' || c == 'X') { base = 16; i += 2; } else if (c == 'o' || c == 'O') { base = 8; i += 2; } else if (c == 'b' || c == 'B') { base = 2; i += 2; }
        }
    }
    if (base != 2 && base != 8 && base != 10 && base != 16) return STATUS_INVALID_PARAMETER;
    for (; i < n; i++) {
        WCHAR c = u->Buffer[i]; ULONG d = c >= '0' && c <= '9' ? (ULONG)(c - '0') : c >= 'a' && c <= 'f' ? (ULONG)(c - 'a' + 10) : c >= 'A' && c <= 'F' ? (ULONG)(c - 'A' + 10) : 99;
        if (d >= base) break;
        r = r * base + d;
    }
    *v = neg ? (ULONG)-(LONG)r : r;
    return STATUS_SUCCESS;
}
/* las de UTF-8 (Windows 10 de 2019 en adelante): un driver de hoy las busca por su nombre */
static MS void RtlInitUTF8String(ANSI_STRING *a, const char *s) { size_t n = s ? strlen(s) : 0; a->Buffer = (char *)s; a->Length = (USHORT)n; a->MaximumLength = (USHORT)(s ? n + 1 : 0); }
static MS NTSTATUS RtlUTF8StringToUnicodeString(UNICODE_STRING *u, const ANSI_STRING *a, BOOLEAN pide)
{
    size_t n = a->Length, k = 0; WCHAR *w;
    if (pide) { u->Buffer = ar_pide(n * 2 + 2, 16, 0); if (!u->Buffer) return STATUS_NO_MEMORY; u->MaximumLength = (USHORT)(n * 2 + 2); }
    w = u->Buffer;
    for (size_t i = 0; i < n; i++) {
        unsigned c = (unsigned char)a->Buffer[i];
        if (c >= 0xF0 && i + 3 < n) { c = (c & 7) << 18 | ((unsigned char)a->Buffer[i + 1] & 63u) << 12 | ((unsigned char)a->Buffer[i + 2] & 63u) << 6 | ((unsigned char)a->Buffer[i + 3] & 63u); i += 3; }
        else if (c >= 0xE0 && i + 2 < n) { c = (c & 15) << 12 | ((unsigned char)a->Buffer[i + 1] & 63u) << 6 | ((unsigned char)a->Buffer[i + 2] & 63u); i += 2; }
        else if (c >= 0xC0 && i + 1 < n) { c = (c & 31) << 6 | ((unsigned char)a->Buffer[i + 1] & 63u); i++; }
        if (c >= 0x10000) {
            if ((k + 2) * 2 > u->MaximumLength) return STATUS_BUFFER_OVERFLOW;
            c -= 0x10000; w[k++] = (WCHAR)(0xD800 | c >> 10); w[k++] = (WCHAR)(0xDC00 | (c & 0x3FF));
        } else { if ((k + 1) * 2 > u->MaximumLength) return STATUS_BUFFER_OVERFLOW; w[k++] = (WCHAR)c; }
    }
    u->Length = (USHORT)(k * 2); if (u->MaximumLength >= k * 2 + 2) w[k] = 0;
    return STATUS_SUCCESS;
}
static MS SIZE_T RtlCompareMemory(const unsigned char *a, const unsigned char *b, SIZE_T n) { SIZE_T i = 0; while (i < n && a[i] == b[i]) i++; return i; }
static MS void RtlZeroMemory_(PVOID p, SIZE_T n) { memset(p, 0, n); }

/* ---- las de C de Microsoft ---- */
static MS int snprintf_s_(char *d, size_t cabe, size_t cuantos, const char *fmt, ...)
{
    if (!d || !cabe) return -1;
    __builtin_ms_va_list ap; __builtin_ms_va_start(ap, fmt);
    size_t tope = cuantos == (size_t)-1 || cuantos >= cabe ? cabe - 1 : cuantos;
    struct sal s = { NULL, d, tope + 1, 0 }; nt_formato(&s, 0, fmt, ap);
    __builtin_ms_va_end(ap);
    d[s.n < tope ? s.n : tope] = 0;
    return s.n <= tope ? (int)s.n : -1;
}
static MS int sprintf_s_(char *d, size_t cabe, const char *fmt, ...)
{
    if (!d || !cabe) return -1;
    __builtin_ms_va_list ap; __builtin_ms_va_start(ap, fmt);
    struct sal s = { NULL, d, cabe, 0 }; nt_formato(&s, 0, fmt, ap);
    __builtin_ms_va_end(ap);
    d[s.n < cabe ? s.n : cabe - 1] = 0;
    return s.n < cabe ? (int)s.n : -1;
}
static MS int snwprintf_(WCHAR *d, size_t cabe, const WCHAR *fmt, ...)
{
    __builtin_ms_va_list ap; __builtin_ms_va_start(ap, fmt);
    int r = ms_vsnwprintf(d, cabe, fmt, ap);
    __builtin_ms_va_end(ap);
    return r;
}
static MS int strcpy_s_(char *d, size_t cabe, const char *s)
{ if (!d || !cabe) return 22; size_t n = s ? strlen(s) : 0; if (!s || n >= cabe) { d[0] = 0; return 34; } memcpy(d, s, n + 1); return 0; }
static MS int strcat_s_(char *d, size_t cabe, const char *s)
{ if (!d || !cabe) return 22; size_t k = strnlen(d, cabe), n = s ? strlen(s) : 0; if (!s || k + n >= cabe) { d[0] = 0; return 34; } memcpy(d + k, s, n + 1); return 0; }
static MS int strncpy_s_(char *d, size_t cabe, const char *s, size_t cuantos)
{
    if (!d || !cabe) return 22;
    size_t n = s ? strnlen(s, cuantos == (size_t)-1 ? cabe - 1 : cuantos) : 0;
    if (!s) { d[0] = 0; return 22; }
    if (n >= cabe) { if (cuantos == (size_t)-1) n = cabe - 1; else { d[0] = 0; return 34; } }
    memcpy(d, s, n); d[n] = 0; return 0;
}
static size_t wnlargo(const WCHAR *w, size_t tope) { size_t n = 0; while (n < tope && w[n]) n++; return n; }
static MS int wcscpy_s_(WCHAR *d, size_t cabe, const WCHAR *s)
{ if (!d || !cabe) return 22; size_t n = s ? wlargo(s) : 0; if (!s || n >= cabe) { d[0] = 0; return 34; } memcpy(d, s, (n + 1) * 2); return 0; }
static MS int wcscat_s_(WCHAR *d, size_t cabe, const WCHAR *s)
{ if (!d || !cabe) return 22; size_t k = wnlargo(d, cabe), n = s ? wlargo(s) : 0; if (!s || k + n >= cabe) { d[0] = 0; return 34; } memcpy(d + k, s, (n + 1) * 2); return 0; }
static MS int wcsncpy_s_(WCHAR *d, size_t cabe, const WCHAR *s, size_t cuantos)
{
    if (!d || !cabe) return 22;
    if (!s) { d[0] = 0; return 22; }
    size_t n = wnlargo(s, cuantos == (size_t)-1 ? cabe - 1 : cuantos);
    if (n >= cabe) { if (cuantos == (size_t)-1) n = cabe - 1; else { d[0] = 0; return 34; } }
    memcpy(d, s, n * 2); d[n] = 0; return 0;
}
static MS int wcsncat_s_(WCHAR *d, size_t cabe, const WCHAR *s, size_t cuantos)
{
    if (!d || !cabe) return 22;
    size_t k = wnlargo(d, cabe); if (k >= cabe || !s) { d[0] = 0; return 22; }
    size_t n = wnlargo(s, cuantos == (size_t)-1 ? cabe - k - 1 : cuantos);
    if (k + n >= cabe) { if (cuantos == (size_t)-1) n = cabe - k - 1; else { d[0] = 0; return 34; } }
    memcpy(d + k, s, n * 2); d[k + n] = 0; return 0;
}
static MS WCHAR *wcschr_(const WCHAR *w, WCHAR c) { for (;; w++) { if (*w == c) return (WCHAR *)w; if (!*w) return NULL; } }

/* ---- la hora en campos, el azar, la versión ---- */
struct campos { int16_t ano, mes, dia, hora, minuto, segundo, milis, dia_semana; };
static MS void RtlTimeToTimeFields(const LONGLONG *t, struct campos *c)
{
    LONGLONG ms = *t / 10000, s = ms / 1000; time_t u = (time_t)(s - 11644473600LL); struct tm tm;
    gmtime_r(&u, &tm);
    c->ano = (int16_t)(tm.tm_year + 1900); c->mes = (int16_t)(tm.tm_mon + 1); c->dia = (int16_t)tm.tm_mday; c->hora = (int16_t)tm.tm_hour;
    c->minuto = (int16_t)tm.tm_min; c->segundo = (int16_t)tm.tm_sec; c->milis = (int16_t)(ms % 1000); c->dia_semana = (int16_t)tm.tm_wday;
}
static MS ULONG RtlRandomEx(ULONG *semilla) { ULONG v; wd_azar(&v, 4); v &= 0x7FFFFFFF; if (semilla) *semilla = v; return v; }
static MS NTSTATUS ExUuidCreate(unsigned char *u) { wd_azar(u, 16); u[7] = (unsigned char)((u[7] & 0x0F) | 0x40); u[8] = (unsigned char)((u[8] & 0x3F) | 0x80); return STATUS_SUCCESS; }
static MS NTSTATUS ZwAllocateLocallyUniqueId(LUID *l) { static ULONG n = 0x1000; l->LowPart = __atomic_add_fetch(&n, 1, __ATOMIC_RELAXED); l->HighPart = 0; return STATUS_SUCCESS; }
static MS NTSTATUS BCryptGenRandom(PVOID alg, PVOID b, ULONG n, ULONG fl) { wd_azar(b, n); return STATUS_SUCCESS; }
/* decimos ser Windows 10 de 64 bits, versión 22H2 (10.0.19045): la última
 * de Windows 10, la que piden los drivers de hoy */
#define W_MAYOR 10
#define W_MENOR 0
#define W_HECHURA 19045
static MS NTSTATUS RtlGetVersion(ULONG *v)
{
    ULONG tam = v[0];
    v[1] = W_MAYOR; v[2] = W_MENOR; v[3] = W_HECHURA; v[4] = 2;
    if (tam >= 276) memset(v + 5, 0, 256);
    if (tam >= 284) { unsigned char *b = (unsigned char *)v; memset(b + 276, 0, 8); b[280] = 0x00; b[281] = 0x01; b[282] = 1; }
    return STATUS_SUCCESS;
}
static MS BOOLEAN PsGetVersion(ULONG *mayor, ULONG *menor, ULONG *hechura, UNICODE_STRING *csd)
{ if (mayor) *mayor = W_MAYOR; if (menor) *menor = W_MENOR; if (hechura) *hechura = W_HECHURA; if (csd) csd->Length = 0; return 0; }
static MS BOOLEAN IoIsWdmVersionAvailable(UCHAR mayor, UCHAR menor) { return mayor < 6 || (mayor == 6 && menor == 0); }
/* (el driver pide la pila de llamadas cuando apunta un error suyo: no se le da ninguna, pero con «charla=2» se dice
 * que la ha pedido: marca en el registro el sitio donde algo no le ha gustado) */
static MS USHORT RtlCaptureStackBackTrace(ULONG salta, ULONG cuantos, PVOID *d, ULONG *suma)
{
    static ULONGLONG antes; ULONGLONG ahora = nt_tiempo_100ns();
    if (wd_charla >= 2 && ahora - antes > 2000) wd_di("  [el driver apunta un error suyo aquí (pide la pila de llamadas)]");
    antes = ahora;
    if (suma) *suma = 0;
    return 0;
}
static MS void RtlRaiseException(ULONG *e) { wd_muere("el driver ha levantado una excepción (RtlRaiseException, código %08X): aún no se despachan", e ? e[0] : 0); }

/* ---- los mapas de bits (RTL_BITMAP: cuántos bits y dónde están) ---- */
struct mapa { ULONG n; ULONG r_; ULONG *b; };
static int bit(const struct mapa *m, ULONG i) { return (m->b[i >> 5] >> (i & 31)) & 1; }
static void pon_bit(struct mapa *m, ULONG i, int v) { if (v) m->b[i >> 5] |= 1u << (i & 31); else m->b[i >> 5] &= ~(1u << (i & 31)); }
static MS void RtlInitializeBitMap(struct mapa *m, ULONG *b, ULONG n) { m->n = n; m->b = b; }
static MS void RtlClearBit(struct mapa *m, ULONG i) { if (i < m->n) pon_bit(m, i, 0); }
static MS void RtlSetBit(struct mapa *m, ULONG i) { if (i < m->n) pon_bit(m, i, 1); }
static MS BOOLEAN RtlTestBit(struct mapa *m, ULONG i) { return i < m->n && bit(m, i); }
static MS void RtlClearAllBits(struct mapa *m) { memset(m->b, 0, ((size_t)m->n + 31) / 32 * 4); }
static MS void RtlClearBits(struct mapa *m, ULONG d, ULONG n) { for (ULONG i = 0; i < n && d + i < m->n; i++) pon_bit(m, d + i, 0); }
static MS void RtlSetBits(struct mapa *m, ULONG d, ULONG n) { for (ULONG i = 0; i < n && d + i < m->n; i++) pon_bit(m, d + i, 1); }
static int todos(const struct mapa *m, ULONG d, ULONG n, int v)
{ if (!n || d > m->n || n > m->n - d) return 0; for (ULONG i = 0; i < n; i++) if (bit(m, d + i) != v) return 0; return 1; }
static MS BOOLEAN RtlAreBitsClear(struct mapa *m, ULONG d, ULONG n) { return (BOOLEAN)todos(m, d, n, 0); }
static MS BOOLEAN RtlAreBitsSet(struct mapa *m, ULONG d, ULONG n) { return (BOOLEAN)todos(m, d, n, 1); }
/* la primera racha de n bits a «v», empezando a mirar en la pista (y dando la vuelta) */
static ULONG racha(const struct mapa *m, ULONG n, ULONG pista, int v)
{
    if (!n || n > m->n) return 0xFFFFFFFF;
    if (pista >= m->n) pista = 0;
    for (int vuelta = 0; vuelta < 2; vuelta++) {
        ULONG ini = vuelta ? 0 : pista, fin = vuelta ? (pista + n - 1 < m->n ? pista + n - 1 : m->n) : m->n, seguidos = 0;
        for (ULONG i = ini; i < fin; i++) {
            if (bit(m, i) == v) { if (++seguidos == n) return i + 1 - n; } else seguidos = 0;
        }
    }
    return 0xFFFFFFFF;
}
static MS ULONG RtlFindClearBits(struct mapa *m, ULONG n, ULONG pista) { return racha(m, n, pista, 0); }
static MS ULONG RtlFindSetBits(struct mapa *m, ULONG n, ULONG pista) { return racha(m, n, pista, 1); }
static MS ULONG RtlFindClearBitsAndSet(struct mapa *m, ULONG n, ULONG pista)
{ ULONG d = racha(m, n, pista, 0); if (d != 0xFFFFFFFF) RtlSetBits(m, d, n); return d; }
static MS ULONG RtlFindNextForwardRunClear(struct mapa *m, ULONG desde, ULONG *empieza)
{
    ULONG i = desde; while (i < m->n && bit(m, i)) i++;
    *empieza = i; ULONG n = 0; while (i + n < m->n && !bit(m, i + n)) n++;
    return n;
}

/* ---- las tablas genéricas (RTL_GENERIC_TABLE): el driver da la función
 * de comparar y las de pedir y soltar memoria. Aquí, una lista (en el orden
 * de meter); delante de cada dato va nuestra cabecera ---- */
struct tabla {
    PVOID raiz; LIST_ENTRY orden; LIST_ENTRY *puntero; ULONG cual, n;
    MS int (*compara)(struct tabla *, PVOID, PVOID); MS PVOID (*pide)(struct tabla *, ULONG); MS void (*suelta)(struct tabla *, PVOID); PVOID ctx;
};
struct nudo { PVOID r_[3]; LIST_ENTRY l; };             /* 40 octetos, como la cabecera de Windows; el dato, detrás (a 16) */
#define NUDO_TAM 48
static MS void RtlInitializeGenericTable(struct tabla *t, PVOID compara, PVOID pide, PVOID suelta, PVOID ctx)
{ memset(t, 0, sizeof *t); t->orden.Flink = t->orden.Blink = &t->orden; t->puntero = &t->orden; t->compara = compara; t->pide = pide; t->suelta = suelta; t->ctx = ctx; }
static struct nudo *tabla_busca(struct tabla *t, PVOID dato)
{
    for (LIST_ENTRY *e = t->orden.Flink; e != &t->orden; e = e->Flink) {
        struct nudo *n = (struct nudo *)((char *)e - offsetof(struct nudo, l));
        if (t->compara(t, dato, (char *)n + NUDO_TAM) == 2) return n;                   /* GenericEqual */
    }
    return NULL;
}
static MS PVOID RtlLookupElementGenericTable(struct tabla *t, PVOID dato) { struct nudo *n = tabla_busca(t, dato); return n ? (char *)n + NUDO_TAM : NULL; }
static MS PVOID RtlInsertElementGenericTable(struct tabla *t, PVOID dato, ULONG tam, BOOLEAN *nuevo)
{
    struct nudo *n = tabla_busca(t, dato);
    if (n) { if (nuevo) *nuevo = 0; return (char *)n + NUDO_TAM; }
    n = t->pide(t, tam + NUDO_TAM);
    if (!n) { if (nuevo) *nuevo = 0; return NULL; }
    memset(n, 0, NUDO_TAM); memcpy((char *)n + NUDO_TAM, dato, tam);
    n->l.Flink = &t->orden; n->l.Blink = t->orden.Blink; t->orden.Blink->Flink = &n->l; t->orden.Blink = &n->l;
    t->n++; if (nuevo) *nuevo = 1;
    return (char *)n + NUDO_TAM;
}
static MS BOOLEAN RtlDeleteElementGenericTable(struct tabla *t, PVOID dato)
{
    struct nudo *n = tabla_busca(t, dato); if (!n) return 0;
    n->l.Blink->Flink = n->l.Flink; n->l.Flink->Blink = n->l.Blink; t->n--;
    t->suelta(t, n); return 1;
}
static MS PVOID RtlEnumerateGenericTableWithoutSplaying(struct tabla *t, PVOID *sigue)
{
    LIST_ENTRY *e = *sigue ? ((LIST_ENTRY *)*sigue)->Flink : t->orden.Flink;
    if (e == &t->orden) return NULL;
    *sigue = e;
    return (char *)e - offsetof(struct nudo, l) + NUDO_TAM;
}

/* ---- seguridad: SID, ACL y descriptores, con su forma pública ---- */
struct sid { UCHAR rev, n; UCHAR autoridad[6]; ULONG sub[8]; };
struct acl { UCHAR rev, r_; USHORT tam, n, r2; };
struct descr { UCHAR rev, r_; USHORT control; PVOID dueno, grupo, sacl, dacl; };          /* absoluto: 40 */
static struct sid sid_sistema = { 1, 1, { 0, 0, 0, 0, 0, 5 }, { 18 } }, sid_mundo = { 1, 1, { 0, 0, 0, 0, 0, 1 }, { 0 } },
    sid_admins = { 1, 2, { 0, 0, 0, 0, 0, 5 }, { 32, 544 } }, sid_usuarios = { 1, 2, { 0, 0, 0, 0, 0, 5 }, { 32, 545 } },
    sid_nulo = { 1, 1, { 0, 0, 0, 0, 0, 0 }, { 0 } }, sid_local = { 1, 1, { 0, 0, 0, 0, 0, 2 }, { 0 } },
    sid_autenticados = { 1, 1, { 0, 0, 0, 0, 0, 5 }, { 11 } }, sid_nt = { 1, 0, { 0, 0, 0, 0, 0, 5 }, { 0 } },
    sid_interactivo = { 1, 1, { 0, 0, 0, 0, 0, 5 }, { 4 } }, sid_servicio_local = { 1, 1, { 0, 0, 0, 0, 0, 5 }, { 19 } },
    sid_servicio_red = { 1, 1, { 0, 0, 0, 0, 0, 5 }, { 20 } };
static ULONG sid_largo(const struct sid *s) { return 8 + 4u * s->n; }
static MS ULONG RtlLengthSid(const struct sid *s) { return sid_largo(s); }
static MS BOOLEAN RtlValidSid(const struct sid *s) { return s && s->rev == 1 && s->n <= 15; }
static MS BOOLEAN RtlEqualSid(const struct sid *a, const struct sid *b) { return a->n == b->n && !memcmp(a, b, sid_largo(a)); }
static MS NTSTATUS RtlConvertSidToUnicodeString(UNICODE_STRING *u, const struct sid *s, BOOLEAN pide)
{
    char t[200]; int k = snprintf(t, sizeof t, "S-%u-%llu", s->rev, (unsigned long long)s->autoridad[5] | (unsigned long long)s->autoridad[4] << 8 | (unsigned long long)s->autoridad[3] << 16 | (unsigned long long)s->autoridad[2] << 24);
    for (int i = 0; i < s->n && i < 8 && k < 180; i++) k += snprintf(t + k, sizeof t - (size_t)k, "-%u", s->sub[i]);
    if (pide) { u->Buffer = ar_pide((size_t)k * 2 + 2, 16, 0); if (!u->Buffer) return STATUS_NO_MEMORY; u->MaximumLength = (USHORT)(k * 2 + 2); }
    else if (u->MaximumLength < k * 2) return STATUS_BUFFER_OVERFLOW;
    for (int i = 0; i < k; i++) u->Buffer[i] = (WCHAR)t[i];
    u->Length = (USHORT)(k * 2); if (u->MaximumLength >= k * 2 + 2) u->Buffer[k] = 0;
    return STATUS_SUCCESS;
}
static MS NTSTATUS RtlCreateSecurityDescriptor(struct descr *d, ULONG rev) { memset(d, 0, sizeof *d); d->rev = 1; return STATUS_SUCCESS; }
static MS NTSTATUS RtlSetDaclSecurityDescriptor(struct descr *d, BOOLEAN hay, struct acl *a, BOOLEAN de_serie)
{
    if (d->control & 0x8000) return (NTSTATUS)0xC0000079;                              /* es relativo: no se toca */
    d->control = (USHORT)(d->control & ~0x000C); if (hay) { d->control |= 4; d->dacl = a; } else d->dacl = NULL;
    if (de_serie) d->control |= 8;
    return STATUS_SUCCESS;
}
static void *descr_parte(struct descr *d, int cual)
{
    if (d->control & 0x8000) { ULONG *o = (ULONG *)((char *)d + 4); return o[cual] ? (char *)d + o[cual] : NULL; }
    PVOID *p = &d->dueno; return p[cual];
}
static MS NTSTATUS RtlGetDaclSecurityDescriptor(struct descr *d, BOOLEAN *hay, struct acl **a, BOOLEAN *de_serie)
{ *hay = (d->control & 4) != 0; if (*hay) { *a = descr_parte(d, 3); *de_serie = (d->control & 8) != 0; } return STATUS_SUCCESS; }
static MS NTSTATUS RtlGetSaclSecurityDescriptor(struct descr *d, BOOLEAN *hay, struct acl **a, BOOLEAN *de_serie)
{ *hay = (d->control & 0x10) != 0; if (*hay) { *a = descr_parte(d, 2); *de_serie = (d->control & 0x20) != 0; } return STATUS_SUCCESS; }
static MS NTSTATUS RtlGetOwnerSecurityDescriptor(struct descr *d, PVOID *s, BOOLEAN *de_serie) { *s = descr_parte(d, 0); *de_serie = (d->control & 1) != 0; return STATUS_SUCCESS; }
static MS NTSTATUS RtlGetGroupSecurityDescriptor(struct descr *d, PVOID *s, BOOLEAN *de_serie) { *s = descr_parte(d, 1); *de_serie = (d->control & 2) != 0; return STATUS_SUCCESS; }
static ULONG cuatro(ULONG n) { return (n + 3) & ~3u; }
static MS ULONG RtlLengthSecurityDescriptor(struct descr *d)
{
    ULONG n = 20; struct sid *s; struct acl *a;
    if ((s = descr_parte(d, 0))) n += cuatro(sid_largo(s));
    if ((s = descr_parte(d, 1))) n += cuatro(sid_largo(s));
    if ((a = descr_parte(d, 2))) n += cuatro(a->tam);
    if ((a = descr_parte(d, 3))) n += cuatro(a->tam);
    return n;
}
static MS NTSTATUS RtlAbsoluteToSelfRelativeSD(struct descr *d, unsigned char *b, ULONG *cabe)
{
    ULONG n = RtlLengthSecurityDescriptor(d);
    if (*cabe < n) { *cabe = n; return STATUS_BUFFER_TOO_SMALL; }
    memset(b, 0, n); b[0] = 1; USHORT c = (USHORT)(d->control | 0x8000); memcpy(b + 2, &c, 2);
    ULONG o = 20;
    for (int i = 0; i < 4; i++) {
        void *p = descr_parte(d, i); if (!p) continue;
        ULONG t = i < 2 ? sid_largo(p) : ((struct acl *)p)->tam;
        memcpy(b + o, p, t); memcpy(b + 4 + 4 * i, &o, 4); o += cuatro(t);
    }
    *cabe = n; return STATUS_SUCCESS;
}
/* una copia del descriptor, en memoria del driver y «relativa» (todo seguido): el driver la suelta luego con
 * SeReleaseSecurityDescriptor o, si pidió la copia a la fuerza, con ExFreePool. (Antes se le devolvía el mismo puntero y
 * el driver de NVIDIA soltaba así un descriptor que tenía en su pila: «el driver suelta ..., que no se le dio») */
static MS NTSTATUS SeCaptureSecurityDescriptor(struct descr *de, int modo, int reserva, BOOLEAN fuerza, PVOID *a)
{
    if (!de) { *a = NULL; return STATUS_SUCCESS; }
    if (!modo && !fuerza) { *a = de; return STATUS_SUCCESS; }                         /* del núcleo y sin forzar: el mismo */
    ULONG n = RtlLengthSecurityDescriptor(de);
    unsigned char *c = ar_pide(n, 16, 0); if (!c) return STATUS_NO_MEMORY;
    if (de->control & 0x8000) memcpy(c, de, n);
    else if (RtlAbsoluteToSelfRelativeSD(de, c, &n)) { ar_suelta(c); return STATUS_INVALID_PARAMETER; }
    *a = c; return STATUS_SUCCESS;
}
static MS void SeReleaseSecurityDescriptor(PVOID capturado, int modo, BOOLEAN fuerza) { if (capturado && (modo || fuerza)) ar_suelta(capturado); }
/* (por su nombre) vaciar y tirar lo que la caché de archivos tenga de un trozo de un archivo: aquí no hay caché de archivos */
static MS void CcCoherencyFlushAndPurgeCache(PVOID secciones, PVOID desde, ULONG largo, IO_STATUS_BLOCK *e, ULONG marcas) { if (e) { e->Status = STATUS_SUCCESS; e->Information = 0; } }
static MS NTSTATUS RtlAddAccessAllowedAce(struct acl *a, ULONG rev, ULONG mascara, struct sid *s)
{
    /* dónde acaban las entradas que hay */
    unsigned char *p = (unsigned char *)(a + 1), *fin = (unsigned char *)a + a->tam;
    for (int i = 0; i < a->n; i++) { USHORT t; memcpy(&t, p + 2, 2); if (t < 4 || p + t > fin) return STATUS_INVALID_PARAMETER; p += t; }
    USHORT t = (USHORT)(8 + sid_largo(s));
    if (p + t > fin) return (NTSTATUS)0xC0000099;                                       /* STATUS_ALLOTTED_SPACE_EXCEEDED */
    p[0] = 0; p[1] = 0; memcpy(p + 2, &t, 2); memcpy(p + 4, &mascara, 4); memcpy(p + 8, s, sid_largo(s));
    a->n++; return STATUS_SUCCESS;
}
static MS BOOLEAN SeTokenIsAdmin(PVOID t) { return 1; }
/* SeExports: los privilegios (23 LUID) y, detrás, los SID de siempre; lo que no se sabe, al de «sistema» */
static PVOID se_exports_p; static uint64_t se_exports[160];
static void se_prepara(void)
{
    for (int i = 0; i < 23; i++) se_exports[i] = (uint64_t)(i + 2);
    for (int i = 23; i < 160; i++) se_exports[i] = (uint64_t)(uintptr_t)&sid_sistema;
    static struct sid *const orden[] = { &sid_nulo, &sid_mundo, &sid_local, &sid_sistema /* creador dueño */, &sid_sistema /* creador grupo */, &sid_nt,
        &sid_usuarios /* marcación */, &sid_usuarios /* red */, &sid_usuarios /* lotes */, &sid_interactivo, &sid_sistema, &sid_admins, &sid_usuarios,
        &sid_usuarios /* invitados */, &sid_usuarios, &sid_admins, &sid_admins, &sid_admins, &sid_admins, &sid_autenticados };
    for (size_t i = 0; i < sizeof orden / sizeof orden[0]; i++) se_exports[23 + i] = (uint64_t)(uintptr_t)orden[i];
    se_exports[23 + 22 + 3] = (uint64_t)(uintptr_t)&sid_servicio_local; se_exports[23 + 22 + 4] = (uint64_t)(uintptr_t)&sid_servicio_red;
    se_exports_p = se_exports;
}

/* ---- los recursos de memoria y puertos con sus tamaños grandes ---- */
static MS ULONGLONG RtlCmDecodeMemIoResource(RECURSO *r, ULONGLONG *empieza)
{
    ULONGLONG n = r->u.Memory.Length;
    if (r->Type == REC_MEMORIA || r->Type == 7) { if (r->Flags & 0x200) n <<= 8; else if (r->Flags & 0x400) n <<= 16; else if (r->Flags & 0x800) n <<= 32; }
    if (empieza) *empieza = r->u.Memory.Start;
    return n;
}
static MS NTSTATUS RtlCmEncodeMemIoResource(RECURSO *r, UCHAR tipo, ULONGLONG n, ULONGLONG empieza)
{
    r->Type = tipo; r->u.Memory.Start = empieza; r->Flags = (USHORT)(r->Flags & ~0xE00);
    if (n <= 0xFFFFFFFFull) r->u.Memory.Length = (ULONG)n;
    else if (!(n & 0xFF) && (n >> 8) <= 0xFFFFFFFFull) { r->Flags |= 0x200; r->u.Memory.Length = (ULONG)(n >> 8); }
    else if (!(n & 0xFFFF) && (n >> 16) <= 0xFFFFFFFFull) { r->Flags |= 0x400; r->u.Memory.Length = (ULONG)(n >> 16); }
    else { r->Flags |= 0x800; r->u.Memory.Length = (ULONG)(n >> 32); }
    return STATUS_SUCCESS;
}
#pragma pack(push, 4)
struct pide_rec { UCHAR opcion, tipo, reparto, r_; USHORT marcas, r2; ULONG largo, alin; ULONGLONG min, max; };   /* IO_RESOURCE_DESCRIPTOR: 32 */
#pragma pack(pop)
static MS ULONGLONG RtlIoDecodeMemIoResource(struct pide_rec *r, ULONGLONG *alin, ULONGLONG *min, ULONGLONG *max)
{
    ULONGLONG n = r->largo, a = r->alin; int d = (r->marcas & 0x200) ? 8 : (r->marcas & 0x400) ? 16 : (r->marcas & 0x800) ? 32 : 0;
    if (r->tipo != REC_MEMORIA && r->tipo != 7) d = 0;
    if (alin) *alin = a << d;
    if (min) *min = r->min;
    if (max) *max = r->max;
    return n << d;
}
static MS NTSTATUS RtlIoEncodeMemIoResource(struct pide_rec *r, UCHAR tipo, ULONGLONG n, ULONGLONG alin, ULONGLONG min, ULONGLONG max)
{
    r->tipo = tipo; r->min = min; r->max = max; r->marcas = (USHORT)(r->marcas & ~0xE00);
    int d = n <= 0xFFFFFFFFull ? 0 : (n >> 8) <= 0xFFFFFFFFull ? 8 : (n >> 16) <= 0xFFFFFFFFull ? 16 : 32;
    if (d) r->marcas |= d == 8 ? 0x200 : d == 16 ? 0x400 : 0x800;
    r->largo = (ULONG)(n >> d); r->alin = (ULONG)(alin >> d);
    return STATUS_SUCCESS;
}

/* ---- la tabla ---- */
static uint64_t bug_datos[5];
#define F(x) { #x, (void *)x, 0, NULL }
#define C(nombre, f) { nombre, (void *)f, 0, NULL }
const struct exporta nt3_tabla[] = {
    F(RtlUpcaseUnicodeChar), F(RtlAnsiCharToUnicodeChar), F(RtlCompareUnicodeString), F(RtlEqualUnicodeString), F(RtlCopyUnicodeString),
    F(RtlAppendUnicodeStringToString), F(RtlAppendUnicodeToString), F(RtlCreateUnicodeString), F(RtlUnicodeStringToAnsiString),
    F(RtlFreeAnsiString), F(RtlUnicodeToMultiByteN), F(RtlUnicodeToMultiByteSize), F(RtlMultiByteToUnicodeN), F(RtlUnicodeStringToInteger),
    F(RtlCompareMemory), C("RtlZeroMemory", RtlZeroMemory_), F(RtlInitUTF8String), F(RtlUTF8StringToUnicodeString),
    C("_snprintf_s", snprintf_s_), C("sprintf_s", sprintf_s_), C("_snwprintf", snwprintf_), C("strcpy_s", strcpy_s_), C("strcat_s", strcat_s_),
    C("strncpy_s", strncpy_s_), C("wcscpy_s", wcscpy_s_), C("wcscat_s", wcscat_s_), C("wcsncpy_s", wcsncpy_s_), C("wcsncat_s", wcsncat_s_), C("wcschr", wcschr_),
    F(RtlTimeToTimeFields), F(RtlRandomEx), F(ExUuidCreate), F(ZwAllocateLocallyUniqueId), F(RtlGetVersion), F(PsGetVersion), F(IoIsWdmVersionAvailable),
    { "RtlCaptureStackBackTrace", (void *)RtlCaptureStackBackTrace, 1, NULL }, F(RtlRaiseException),
    F(RtlInitializeBitMap), F(RtlClearBit), F(RtlSetBit), F(RtlTestBit), F(RtlClearAllBits), F(RtlClearBits), F(RtlSetBits), F(RtlAreBitsClear),
    F(RtlAreBitsSet), F(RtlFindClearBits), F(RtlFindSetBits), F(RtlFindClearBitsAndSet), F(RtlFindNextForwardRunClear),
    F(RtlInitializeGenericTable), F(RtlLookupElementGenericTable), F(RtlInsertElementGenericTable), F(RtlDeleteElementGenericTable),
    F(RtlEnumerateGenericTableWithoutSplaying),
    F(RtlLengthSid), F(RtlValidSid), F(RtlEqualSid), F(RtlConvertSidToUnicodeString), F(RtlCreateSecurityDescriptor), F(RtlSetDaclSecurityDescriptor),
    F(RtlGetDaclSecurityDescriptor), F(RtlGetSaclSecurityDescriptor), F(RtlGetOwnerSecurityDescriptor), F(RtlGetGroupSecurityDescriptor),
    F(RtlLengthSecurityDescriptor), F(RtlAbsoluteToSelfRelativeSD), F(RtlAddAccessAllowedAce),
    F(SeCaptureSecurityDescriptor), F(SeReleaseSecurityDescriptor), F(CcCoherencyFlushAndPurgeCache),
    { "SeTokenIsAdmin", (void *)SeTokenIsAdmin, 1, NULL }, { "SeExports", &se_exports_p, 1, NULL },
    F(RtlCmDecodeMemIoResource), F(RtlCmEncodeMemIoResource), F(RtlIoDecodeMemIoResource), F(RtlIoEncodeMemIoResource),
    { "KiBugCheckData", bug_datos, 1, NULL },
    { "BCryptGenRandom", (void *)BCryptGenRandom, 0, "ksecdd.sys" },
};
const int nt3_n = (int)(sizeof nt3_tabla / sizeof nt3_tabla[0]);
void nt3_inicia(void) { se_prepara(); }
