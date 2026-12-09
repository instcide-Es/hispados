/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/base.c - WDDMD: lo que se dice (a la salida y,
 * si se pide, a un archivo) y la «arena»: la memoria que ve el driver.
 * Toda la memoria que el driver pide a Windows (el «pool», la memoria
 * seguida para el DMA) sale de un solo bloque fijo del que se sabe la
 * dirección física de cada página: así MmGetPhysicalAddress vale para
 * cualquier cosa que el driver le pase a la tarjeta.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include "wd.h"

int wd_charla = 0;
static FILE *wd_archivo;
static pthread_mutex_t di_m = PTHREAD_MUTEX_INITIALIZER;

void wd_a_archivo(const char *ruta) { wd_archivo = fopen(ruta, "w"); }

/* Lo que se dice lleva a menudo texto que viene del .sys (nombres de
 * importaciones, lo que imprime el driver, el nombre del monitor): los
 * saltos de línea y los caracteres de control (también los C1 de UTF-8,
 * C2 80..9F) salen como \xNN. Así cada wd_di es UNA línea y el driver no
 * puede escribir una línea «wddm: ...» que parezca nuestra ni mandar
 * secuencias de escape a la terminal. */
static void escapa(char *d, size_t cabe, const char *s)
{
    size_t k = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p && k + 9 < cabe; p++) {
        if (*p < 0x20 || *p == 0x7F) k += (size_t)snprintf(d + k, cabe - k, "\\x%02X", *p);
        else if (*p == 0xC2 && p[1] >= 0x80 && p[1] <= 0x9F) { k += (size_t)snprintf(d + k, cabe - k, "\\xC2\\x%02X", p[1]); p++; }
        else d[k++] = (char)*p;
    }
    d[k] = 0;
}
static void di_v(const char *fmt, va_list ap)
{
    char t[1024], l[4096];
    vsnprintf(t, sizeof t, fmt, ap);
    escapa(l, sizeof l, t);
    pthread_mutex_lock(&di_m);
    printf("wddm: %s\n", l); fflush(stdout);
    if (wd_archivo) { fprintf(wd_archivo, "wddm: %s\r\n", l); fflush(wd_archivo); }
    pthread_mutex_unlock(&di_m);
}
void wd_di(const char *fmt, ...) { va_list ap; va_start(ap, fmt); di_v(fmt, ap); va_end(ap); }
void wd_traza(const char *fmt, ...)
{
    if (!wd_charla) return;
    va_list ap; va_start(ap, fmt); di_v(fmt, ap); va_end(ap);
}
void wd_muere(const char *fmt, ...)
{
    char l[900]; va_list ap; va_start(ap, fmt); vsnprintf(l, sizeof l, fmt, ap); va_end(ap);
    wd_di("PARADO: %s", l);
    if (wd_archivo) fclose(wd_archivo);
    _exit(3);
}
void wd_letras(char *d, size_t cabe, const WCHAR *w, size_t n)
{
    size_t k = 0;
    for (size_t i = 0; w && i < n && w[i] && k + 4 < cabe; i++) {
        unsigned c = w[i];
        if (c < 0x80) d[k++] = (char)c;
        else if (c < 0x800) { d[k++] = (char)(0xC0 | c >> 6); d[k++] = (char)(0x80 | (c & 63)); }
        else { d[k++] = (char)(0xE0 | c >> 12); d[k++] = (char)(0x80 | ((c >> 6) & 63)); d[k++] = (char)(0x80 | (c & 63)); }
    }
    if (cabe) d[k] = 0;
}

/* ---- la arena: lista de trozos dados, por orden; primer hueco que valga ---- */
#define AR_MAX 8192
static struct { size_t d, n; } ar_t[AR_MAX];
static int ar_n;
static size_t ar_total;
static pthread_mutex_t ar_m = PTHREAD_MUTEX_INITIALIZER;

void *ar_pide(size_t n, size_t alin, int seguido)
{
    if (!maq || !maq->arena || !n) return NULL;
    if (alin < 16) alin = 16;
    n = (n + 15) & ~(size_t)15;
    size_t ts = maq->trozo_seguido;
    void *r = NULL;
    pthread_mutex_lock(&ar_m);
    size_t d = 0; int i = 0;
    for (;;) {
        d = (d + alin - 1) & ~(alin - 1);
        /* lo «seguido» no puede cruzar de un trozo físico a otro */
        if (seguido && ts && n <= ts && d / ts != (d + n - 1) / ts) d = (d / ts + 1) * ts;
        size_t tope = i < ar_n ? ar_t[i].d : maq->arena_n;
        if (d + n <= tope) break;
        if (i >= ar_n) { d = (size_t)-1; break; }
        d = ar_t[i].d + ar_t[i].n; i++;
    }
    if (d != (size_t)-1 && ar_n < AR_MAX && !(seguido && ts && n > ts)) {
        memmove(&ar_t[i + 1], &ar_t[i], (size_t)(ar_n - i) * sizeof ar_t[0]);
        ar_t[i].d = d; ar_t[i].n = n; ar_n++; ar_total += n;
        r = maq->arena + d;
    }
    pthread_mutex_unlock(&ar_m);
    if (r) memset(r, 0, n);
    else wd_di("arena: no hay %zu octetos%s (dados %zu de %zu)", n, seguido ? " seguidos" : "", ar_total, maq->arena_n);
    return r;
}
void ar_suelta(void *p)
{
    if (!p || !maq) return;
    size_t d = (size_t)((unsigned char *)p - maq->arena);
    pthread_mutex_lock(&ar_m);
    int a = 0, b = ar_n - 1, e = -1;
    while (a <= b) { int m = (a + b) / 2; if (ar_t[m].d == d) { e = m; break; } if (ar_t[m].d < d) a = m + 1; else b = m - 1; }
    if (e >= 0) {
        ar_total -= ar_t[e].n;
        memmove(&ar_t[e], &ar_t[e + 1], (size_t)(ar_n - e - 1) * sizeof ar_t[0]); ar_n--;
    }
    pthread_mutex_unlock(&ar_m);
    if (e < 0) wd_di("arena: el driver suelta %p, que no se le dio", p);
}
size_t ar_usado(void) { return ar_total; }
