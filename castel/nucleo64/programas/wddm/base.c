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
#include <strings.h>
#include <pthread.h>
#include <unistd.h>
#include "wd.h"

int wd_charla = 0;
static FILE *wd_archivo;
static pthread_mutex_t di_m = PTHREAD_MUTEX_INITIALIZER;

void wd_a_archivo(const char *ruta) { wd_archivo = fopen(ruta, "w"); }

/* ---- los archivos leídos antes de enjaularse ---- */
#include <sys/syscall.h>
static struct { char ruta[96]; unsigned char *d; size_t n; } pre[16]; static int n_pre;
int wd_precarga(const char *ruta)
{
    if (n_pre >= 16 || strlen(ruta) >= sizeof pre[0].ruta) return -1;
    FILE *f = fopen(ruta, "rb"); if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    if (n < 0 || n > (768L << 20)) { fclose(f); return -1; }
    unsigned char *d = malloc((size_t)n + 2);
    if (!d || fread(d, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(d); return -1; }
    fclose(f);
    /* un texto en UTF-16 (los .inf de los fabricantes, con su marca FF FE): a UTF-8 */
    if (n >= 2 && d[0] == 0xFF && d[1] == 0xFE) {
        size_t nw = ((size_t)n - 2) / 2; unsigned char *u = malloc(nw * 3 + 1); size_t k = 0;
        if (!u) { free(d); return -1; }
        for (size_t i = 0; i < nw; i++) {
            unsigned c = d[2 + 2 * i] | (unsigned)d[3 + 2 * i] << 8;
            if (c < 0x80) u[k++] = (unsigned char)c;
            else if (c < 0x800) { u[k++] = (unsigned char)(0xC0 | c >> 6); u[k++] = (unsigned char)(0x80 | (c & 63)); }
            else { u[k++] = (unsigned char)(0xE0 | c >> 12); u[k++] = (unsigned char)(0x80 | ((c >> 6) & 63)); u[k++] = (unsigned char)(0x80 | (c & 63)); }
        }
        free(d); d = u; n = (long)k;
    }
    strcpy(pre[n_pre].ruta, ruta); pre[n_pre].d = d; pre[n_pre].n = (size_t)n; n_pre++;
    return 0;
}
const unsigned char *wd_octetos(const char *ruta, size_t *n)
{
    for (int i = 0; i < n_pre; i++) if (!strcmp(pre[i].ruta, ruta)) { *n = pre[i].n; return pre[i].d; }
    return NULL;
}
const unsigned char *wd_octetos_nombre(const char *nombre, size_t *n)
{
    for (int i = 0; i < n_pre; i++) {
        const char *b = strrchr(pre[i].ruta, '/'); b = b ? b + 1 : pre[i].ruta;
        if (!strcasecmp(b, nombre)) { *n = pre[i].n; return pre[i].d; }
    }
    return NULL;
}
FILE *wd_abre(const char *ruta)
{
    size_t n; const unsigned char *d = wd_octetos(ruta, &n);
    if (d) return n ? fmemopen((void *)d, n, "rb") : NULL;
    if (maq && maq->guarda) return NULL;               /* enjaulado: no hay más archivos que los precargados */
    return fopen(ruta, "rb");
}
void wd_azar(void *d, size_t n)
{
    memset(d, 0x5A, n);
#ifdef SYS_getrandom
    if (syscall(SYS_getrandom, d, n, 0) == (long)n) return;
#endif
    FILE *az = fopen("/dev/urandom", "rb");
    if (az) { if (fread(d, 1, n, az) != n) memset(d, 0x5A, n); fclose(az); }
}

/* ---- lo dicho, también en memoria: sale por maq->guarda (WDDM.TXT) ---- */
#define DICHO_MAX (3u << 20)
static char *dicho; static size_t dicho_n, dicho_guardado;
static void apunta(const char *l)
{
    if (!dicho) dicho = malloc(DICHO_MAX);
    size_t n = strlen(l);
    if (!dicho || dicho_n + n + 9 > DICHO_MAX - 200) return;   /* lleno: lo último no entra (se dice al guardar) */
    memcpy(dicho + dicho_n, "wddm: ", 6); memcpy(dicho + dicho_n + 6, l, n); memcpy(dicho + dicho_n + 6 + n, "\r\n", 2);
    dicho_n += n + 8;
}
void wd_guarda(void)
{
    if (!maq || !maq->guarda || !dicho) return;
    pthread_mutex_lock(&di_m);
    if (dicho_n != dicho_guardado) { dicho_guardado = dicho_n; maq->guarda("WDDM.TXT", dicho, dicho_n); }
    pthread_mutex_unlock(&di_m);
}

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
    apunta(l);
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
    wd_guarda();
    if (maq && maq->guarda) wd640(19, 1, 0, 0, 0);       /* al núcleo: no se ha podido (que no espere) */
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

/* ---- la arena: los trozos dados, por orden de sitio; se busca hueco desde
 * el primero que tiene hueco delante. Un driver grande
 * pide decenas de miles de trozos: la lista crece sola. ---- */
static struct trozo { size_t d, n; } *ar_t;
static int ar_n, ar_cabe, ar_pista;
static size_t ar_total;
static pthread_mutex_t ar_m = PTHREAD_MUTEX_INITIALIZER;

/* un hueco de n octetos (alineado a alin; lo «seguido», sin cruzar de un
 * trozo físico a otro) entre los trozos i-1 e i, mirando desde i = desde
 * hasta hasta; el índice donde meterlo, o -1 */
static int ar_busca(size_t n, size_t alin, int seguido, int desde, int hasta, size_t *donde)
{
    size_t ts = maq->trozo_seguido;
    for (int i = desde; i <= hasta; i++) {
        size_t d = i ? ar_t[i - 1].d + ar_t[i - 1].n : 0;
        d = (d + alin - 1) & ~(alin - 1);
        if (seguido && ts && n <= ts && d / ts != (d + n - 1) / ts) d = (d / ts + 1) * ts;
        size_t tope = i < ar_n ? ar_t[i].d : maq->arena_n;
        if (d <= tope && n <= tope - d) { *donde = d; return i; }
    }
    return -1;
}
void *ar_pide(size_t n, size_t alin, int seguido)
{
    if (!maq || !maq->arena || !n || n > maq->arena_n) return NULL;
    if (alin < 16) alin = 16;
    n = (n + 15) & ~(size_t)15;
    void *r = NULL;
    pthread_mutex_lock(&ar_m);
    if (ar_n + 1 > ar_cabe) {
        int c = ar_cabe ? ar_cabe * 2 : 4096; struct trozo *t = realloc(ar_t, (size_t)c * sizeof *t);
        if (t) { ar_t = t; ar_cabe = c; }
    }
    if (ar_n < ar_cabe && !(seguido && maq->trozo_seguido && n > maq->trozo_seguido)) {
        size_t d = 0;
        if (ar_pista > ar_n) ar_pista = ar_n;
        /* ar_pista: el primer trozo que tiene hueco delante (los de antes
         * van pegados): el primer hueco que valga, sin recorrer lo lleno */
        int i = ar_busca(n, alin, seguido, ar_pista, ar_n, &d);
        if (i >= 0) {
            memmove(&ar_t[i + 1], &ar_t[i], (size_t)(ar_n - i) * sizeof ar_t[0]);
            ar_t[i].d = d; ar_t[i].n = n; ar_n++; ar_total += n;
            r = maq->arena + d;
            while (ar_pista < ar_n && ar_t[ar_pista].d - (ar_pista ? ar_t[ar_pista - 1].d + ar_t[ar_pista - 1].n : 0) < 16) ar_pista++;
        }
    }
    pthread_mutex_unlock(&ar_m);
    if (r) memset(r, 0, n);
    else wd_di("arena: no hay %zu octetos%s (dados %zu de %zu)", n, seguido ? " seguidos" : "", ar_total, maq->arena_n);
    return r;
}
static int ar_donde(size_t d)
{
    int a = 0, b = ar_n - 1;
    while (a <= b) { int m = (a + b) / 2; if (ar_t[m].d == d) return m; if (ar_t[m].d < d) a = m + 1; else b = m - 1; }
    return -1;
}
static size_t ar_sueltos[256]; static unsigned ar_sueltos_n;   /* los últimos soltados */
void ar_suelta(void *p)
{
    if (!p || !maq) return;
    size_t d = (size_t)((unsigned char *)p - maq->arena);
    pthread_mutex_lock(&ar_m);
    int e = ar_donde(d);
    if (e >= 0) {
        ar_total -= ar_t[e].n;
        memmove(&ar_t[e], &ar_t[e + 1], (size_t)(ar_n - e - 1) * sizeof ar_t[0]); ar_n--;
        if (ar_pista > e) ar_pista = e;                /* el hueco de más abajo, lo primero */
    }
    /* si no es el principio de un trozo dado: ¿cae dentro de uno?, ¿se soltó ya? (para saber de quién es el fallo) */
    size_t dentro_d = 0, dentro_n = 0; int ya = 0;
    if (e >= 0) { ar_sueltos[ar_sueltos_n++ & 255] = d; }
    else {
        int a2 = 0, b2 = ar_n - 1, m2 = -1;
        while (a2 <= b2) { int m = (a2 + b2) / 2; if (ar_t[m].d <= d) { m2 = m; a2 = m + 1; } else b2 = m - 1; }
        if (m2 >= 0 && d < ar_t[m2].d + ar_t[m2].n) { dentro_d = ar_t[m2].d; dentro_n = ar_t[m2].n; }
        for (int i = 0; i < 256 && i < (int)ar_sueltos_n; i++) if (ar_sueltos[i] == d) ya = 1;
    }
    pthread_mutex_unlock(&ar_m);
    if (e < 0) {
        if (dentro_n) wd_di("arena: el driver suelta %p, que no es el principio de nada: cae dentro de un trozo de %zu octetos, a %zu del principio", p, dentro_n, d - dentro_d);
        else if (d >= maq->arena_n) wd_di("arena: el driver suelta %p, que no es memoria de la arena", p);
        else wd_di("arena: el driver suelta %p, que no se le dio%s", p, ya ? " (ya se había soltado: dos veces)" : "");
        static int veces; if (veces++ < 3) pe_ultimas_ya(10);
    }
}
/* lo que mide un trozo dado (0 si p no es el principio de uno) */
size_t ar_mide(const void *p)
{
    if (!p || !maq || !maq->arena) return 0;
    size_t d = (size_t)((const unsigned char *)p - maq->arena), n = 0;
    pthread_mutex_lock(&ar_m);
    int e = ar_donde(d); if (e >= 0) n = ar_t[e].n;
    pthread_mutex_unlock(&ar_m);
    return n;
}
size_t ar_usado(void) { return ar_total; }
