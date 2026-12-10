/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/maq_hispa.c - WDDMD: la «máquina» dentro de
 * Hispa-64 (etapa W1): todo por la llamada 640 (hispa_wddm, wddm64.cas).
 * Al apuntarse, el servicio queda ENJAULADO: deja de ser el administrador
 * y ya no puede abrir archivos ni hacer casi ninguna llamada al sistema.
 * Por eso los archivos del driver se leen antes (wd_precarga) y lo que se
 * dice se guarda en memoria y sale por la 640 (WDDM.TXT).
 * De la máquina solo se ve una tarjeta de pantalla: sus BAR, sus puertos
 * (de uno en uno, por el núcleo) y un bloque de memoria seguida para el DMA.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "wd.h"

long wd640(long op, long a, long b, long c, long d)
{
    long r;
    register long r10 __asm__("r10") = c;
    register long r8 __asm__("r8") = d;
    __asm__ __volatile__("syscall" : "=a"(r) : "a"(640L), "D"(op), "S"(a), "d"(b), "r"(r10), "r"(r8) : "rcx", "r11", "memory");
    return r;
}

static struct maquina m_;
static unsigned bus_, df_;
static FISICA arena_f;

static int h_conf_lee(unsigned d, void *b, unsigned n)
{
    unsigned char *o = b;
    for (unsigned i = 0; i < n;) {
        uint32_t v = (uint32_t)wd640(2, bus_, df_, (d + i) & ~3u, 0);
        unsigned k = (d + i) & 3;
        for (; k < 4 && i < n; k++, i++) o[i] = (unsigned char)(v >> (8 * k));
    }
    return 0;
}
static int h_conf_pon(unsigned d, const void *b, unsigned n)
{
    const unsigned char *o = b;
    for (unsigned i = 0; i < n;) {
        unsigned r = (d + i) & ~3u, k = (d + i) & 3;
        uint32_t v = (uint32_t)wd640(2, bus_, df_, r, 0);
        for (; k < 4 && i < n; k++, i++) v = (v & ~(0xFFu << (8 * k))) | (uint32_t)o[i] << (8 * k);
        long e = wd640(3, r, v, 0, 0);
        if (e < 0) { wd_traza("maq: no se deja escribir el registro PCI %02Xh (%ld)", r, e); if (e != -1) return -1; }
    }
    return 0;
}
static struct { FISICA f; uint64_t n; void *v; } vistos[32]; static int n_vistos;
static void *h_mapea(FISICA f, uint64_t n)
{
    for (int i = 0; i < n_vistos; i++)
        if (f >= vistos[i].f && f + n <= vistos[i].f + vistos[i].n) return (unsigned char *)vistos[i].v + (f - vistos[i].f);
    /* la BAR entera en la que cae (así un trozo pedido luego ya está) */
    FISICA bf = f; uint64_t bn = n;
    for (int i = 0; i < 6; i++)
        if (m_.bar[i].n && !m_.bar[i].es_io && f >= m_.bar[i].f && f + n <= m_.bar[i].f + m_.bar[i].n && m_.bar[i].n <= (256ull << 20)) { bf = m_.bar[i].f; bn = m_.bar[i].n; }
    long v = wd640(6, (long)bf, (long)bn, 0, 0);
    if (v < 0 && v > -4096 && (bf != f || bn != n)) { bf = f; bn = n; v = wd640(6, (long)bf, (long)bn, 0, 0); }
    if (v < 0 && v > -4096) {
        wd_di("el driver pide ver %llX (%llu octetos): el núcleo no lo deja (%ld): no es de ninguna BAR suya", (unsigned long long)f, (unsigned long long)n, v);
        return NULL;
    }
    if (n_vistos < 32) { vistos[n_vistos].f = bf & ~0xFFFull; vistos[n_vistos].n = bn + (bf & 0xFFF); vistos[n_vistos].v = (void *)v; n_vistos++; }
    return (unsigned char *)v + (f - (bf & ~0xFFFull));
}
static FISICA h_fisica(const void *v)
{
    const unsigned char *p = v;
    if (!m_.arena || p < m_.arena || p >= m_.arena + m_.arena_n) return 0;
    return arena_f + (FISICA)(p - m_.arena);
}
static int h_pci_lee(unsigned bus, unsigned df, unsigned d, void *b, unsigned n)
{
    unsigned char *o = b;
    if (bus > 255 || df > 255) return -1;
    for (unsigned i = 0; i < n;) {
        uint32_t v = (uint32_t)wd640(2, bus, df, (d + i) & ~3u, 0);
        unsigned k = (d + i) & 3;
        for (; k < 4 && i < n; k++, i++) o[i] = (unsigned char)(v >> (8 * k));
    }
    return 0;
}
static long h_puerto(unsigned puerto, int tam, int escribe, uint32_t v)
{
    return wd640(9, puerto, tam | (escribe ? 8 : 0), v, 0);
}
static int h_guarda(const char *nombre, const void *d, size_t n)
{
    long r = wd640(10, (long)nombre, (long)d, (long)n, 0);
    if (r >= 0) wd640(10, 0, 0, 0, 0);                 /* y ARRANQUE.TXT, otra vez */
    return r == (long)n ? 0 : -1;
}

/* [W2] el ACPI de la tarjeta tomada: lo evalúa el núcleo (la operación 20) */
static int h_acpi(void *pedido, unsigned n)
{
    return wd640(20, (long)pedido, (long)n, 0, 0) == 0 ? 0 : -1;
}

/* [W3] las interrupciones por mensaje (las pone y las recibe el núcleo: operaciones 21 y 22) y el estado (23) */
static long h_ints(int cuantos) { long r = wd640(21, cuantos, 0, 0, 0); return r < 0 ? 0 : r; }
static long h_int_espera(unsigned ms) { return wd640(22, (long)ms * 1000000L, 0, 0, 0); }
static int h_estado(const char *texto) { return wd640(23, (long)texto, 0, 0, 0) == 0 ? 0 : -1; }

int maq_hispa_guarda(const char *nombre, const void *d, size_t n) { return h_guarda(nombre, d, n); }

/* apuntarse: desde aquí, enjaulado */
int maq_hispa_apunta(void)
{
    long r = wd640(1, 0, 0, 0, 0);
    if (r < 0) { wd_di("no se puede apuntar como el servicio de los drivers de gráficos (la llamada 640: %ld)%s", r, r == -38 ? ": este núcleo no la tiene" : r == -1 ? ": hay que ser el administrador" : r == -16 ? ": ya hay otro" : ""); return -1; }
    m_.nombre = "Hispa-64"; m_.puerto = h_puerto; m_.guarda = h_guarda; m_.pci_lee = h_pci_lee;
    maq = &m_;
    return 0;
}
/* las tarjetas de pantalla que hay: fabricante, aparato y clase de la k-ésima; 0 si la hay */
int maq_hispa_tarjeta(int k, unsigned *fab, unsigned *apa, unsigned *clase)
{
    long r = wd640(4, k, 0, 0, 0);
    if (r < 0) return -1;
    *fab = (unsigned)((uint64_t)r >> 48) & 0xFFFF; *apa = (unsigned)((uint64_t)r >> 32) & 0xFFFF; *clase = (unsigned)((uint64_t)r >> 16) & 0xFFFF;
    return (int)(r & 0xFFFF);
}
int maq_hispa(int bdf, size_t arena)
{
    bus_ = (unsigned)bdf >> 8; df_ = (unsigned)bdf & 0xFF;
    long r = wd640(5, bus_, df_, 0, 0);
    if (r < 0) { wd_di("el núcleo no deja tomar la tarjeta %02X:%02X.%X (%ld)", bus_, df_ >> 3, df_ & 7, r); return -1; }
    for (int i = 0; i < 6; i++) {
        uint64_t t[3] = { 0, 0, 0 };
        if (wd640(7, i, (long)t, 0, 0) < 0 || !t[1]) continue;
        m_.bar[i].f = t[0]; m_.bar[i].n = t[1]; m_.bar[i].es_io = (int)t[2];
        wd_traza("maq: BAR %d: %llX, %llu octetos%s", i, (unsigned long long)t[0], (unsigned long long)t[1], t[2] ? " (puertos)" : "");
    }
    m_.nbar = 6;
    uint64_t dos[2] = { 0, 0 };
    r = wd640(8, (long)(arena >> 12), (long)dos, 0, 0);
    if (r < 0 && r > -4096) { wd_di("sin memoria seguida para el driver (%zu MB): %ld", arena >> 20, r); return -1; }
    m_.arena = (unsigned char *)r; m_.arena_n = (size_t)dos[1] << 12; arena_f = dos[0]; m_.trozo_seguido = m_.arena_n;
    uint64_t p[4] = { 0, 0, 0, 0 };
    if (wd640(11, (long)p, 0, 0, 0) == 0) {
        m_.pantalla_an = (unsigned)p[1]; m_.pantalla_al = (unsigned)p[2];
        if (p[0]) { m_.arranque.f = p[0]; m_.arranque.ancho = (unsigned)p[1]; m_.arranque.alto = (unsigned)p[2]; m_.arranque.paso = (unsigned)p[3]; }
    }
    m_.conf_lee = h_conf_lee; m_.conf_pon = h_conf_pon; m_.mapea = h_mapea; m_.fisica = h_fisica; m_.acpi = h_acpi;
    m_.ints = h_ints; m_.int_espera = h_int_espera; m_.estado = h_estado;
    wd_di("tarjeta en %02X:%02X.%X; memoria para el driver: %zu MB seguidos (física %llX); enjaulado, sin IOMMU", bus_, df_ >> 3, df_ & 7,
          m_.arena_n >> 20, (unsigned long long)arena_f);
    return 0;
}
