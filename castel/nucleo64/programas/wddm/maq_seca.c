/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/maq_seca.c - WDDMD: la «máquina en seco», para
 * probar un driver grande sin su tarjeta (wddmd --seco FAB:APA:SUBSIS): una
 * tarjeta de mentira que solo tiene la configuración PCI (quién es, sus
 * BAR) y unos registros que son memoria normal a ceros. El driver no puede
 * encenderla (no hay nada detrás), pero sí recorre todo lo de antes:
 * DriverEntry, apuntarse en dxgkrnl, AddDevice y el principio de
 * StartDevice. Sirve para ver qué pide de Windows antes de llevarlo al
 * equipo de verdad. Sin root y sin tocar nada del equipo.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include "wd.h"
#include "../../../../acpi/hispa64/wddm_acpi.h"

static struct maquina m_;
static unsigned char conf[4096];
static struct { FISICA f; uint64_t n; unsigned char *v; } bar[3];
#define FIS_ARENA 0x40000000ull
static int s_conf_lee(unsigned d, void *b, unsigned n) { if (d > sizeof conf || n > sizeof conf - d) return -1; memcpy(b, conf + d, n); return 0; }
static int s_conf_pon(unsigned d, const void *b, unsigned n)
{
    if (d > sizeof conf || n > sizeof conf - d) return -1;
    if (d < 0x40 && !(d == 4 || d == 5 || d == 0x0C || d == 0x3C)) return 0;       /* lo de solo leer (y las BAR) no cambia */
    memcpy(conf + d, b, n); return 0;
}
/* además de la tarjeta (01:00.0): el puente del procesador (00:00.0) y el puente PCIe del que cuelga (00:01.0), como en un portátil Intel */
static unsigned char otros_conf[2][64] = {
    { 0x86, 0x80, 0x10, 0x59, 0x06, 0, 0x90, 0x20, 0x05, 0, 0x00, 0x06, 0, 0, 0x00, 0 },
    { 0x86, 0x80, 0x01, 0x19, 0x07, 0, 0x10, 0x00, 0x05, 0, 0x04, 0x06, 0, 0, 0x01, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x00, 0x01, 0x01, 0 } };
static int s_pci_lee(unsigned bus, unsigned df, unsigned d, void *b, unsigned n)
{
    if (bus == 1 && df == 0) return s_conf_lee(d, b, n);
    memset(b, bus == 0 && (df == 0 || df == 8) ? 0 : 0xFF, n);
    if (bus == 0 && (df == 0 || df == 8)) for (unsigned i = 0; i < n; i++) if (d + i < 64) ((unsigned char *)b)[i] = otros_conf[df == 8][d + i];
    return 0;
}
static void *s_mapea(FISICA f, uint64_t n)
{
    for (int i = 0; i < 3; i++) if (bar[i].n && f >= bar[i].f && f + n <= bar[i].f + bar[i].n) {
        if (!bar[i].v) { bar[i].v = mmap(NULL, bar[i].n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); if (bar[i].v == MAP_FAILED) { bar[i].v = NULL; return NULL; } }
        return bar[i].v + (f - bar[i].f);
    }
    wd_di("el driver pide ver %llX (%llu octetos), que no es de ninguna BAR suya", (unsigned long long)f, (unsigned long long)n);
    return NULL;
}
static FISICA s_fisica(const void *v)
{
    const unsigned char *p = v;
    if (!m_.arena || p < m_.arena || p >= m_.arena + m_.arena_n) return 0;
    return FIS_ARENA + (FISICA)(p - m_.arena);
}
static long s_puerto(unsigned puerto, int tam, int escribe, uint32_t v) { return escribe ? 0 : 0xFFFFFFFFl; }

/* («--seco ...:acpi») el ACPI de un portátil con dos gráficas, de mentira: la tarjeta tiene aparato
 * (\_SB_.PCI0.PEG0.PEGP, como en el Asus GL553V), sin aparatos dentro, y de sus métodos solo _ROM (una ROM de
 * mentira de 8 KB con su firma) y _DSM (a todo, un búfer de 4 a ceros: «de esto no hay nada»). Vale para ver en
 * el banco de pruebas los pedidos de ACPI que hace el driver de verdad y lo que se le contesta */
static int s_acpi(void *pedido, unsigned n)
{
    static const char ruta[] = "\\_SB_.PCI0.PEG0.PEGP";
    struct wa_pedido *p = pedido; unsigned char *d = (unsigned char *)(p + 1); unsigned cabe = n - (unsigned)sizeof *p;
    if (n < sizeof *p) return -1;
    p->estado = WA_MAL; p->n_sal = 0; p->cuenta = 0;
    if (p->que == WA_INFO) { memcpy(d, ruta, sizeof ruta); p->n_sal = sizeof ruta; p->estado = WA_BIEN; }
    else if (p->que == WA_HIJOS) {
        p->estado = WA_BIEN;
        if (p->ruta[0]) p->estado = WA_NO_ESTA;
        else {
            /* él mismo (con cosas dentro) y sus métodos (sin nada dentro); con filtro, solo el de ese nombre */
            static const char dentro[][5] = { "", "_ADR", "_PS0", "_PS3", "_ROM", "_DSM" }; unsigned pos = 0;
            for (unsigned i = 0; i < sizeof dentro / sizeof dentro[0]; i++) {
                if (p->marcas & WA_H_FILTRO ? !i || memcmp(p->metodo, dentro[i], 4) : 0) continue;
                char nom[40]; uint32_t l = (uint32_t)snprintf(nom, sizeof nom, "%s%s%s", ruta, i ? "." : "", dentro[i]) + 1, marcas = !i;
                if (pos + 8 + l > cabe) break;
                memcpy(d + pos, &marcas, 4); memcpy(d + pos + 4, &l, 4); memcpy(d + pos + 8, nom, l); pos += 8 + l; p->cuenta++;
            }
            p->n_sal = pos;
        }
    } else if (p->que == WA_METODO) {
        if (p->ruta[0]) p->estado = WA_NO_ESTA;
        else if (!memcmp(p->metodo, "_ROM", 4) && p->n_args == 2 && p->n_ent >= 16) {
            uint32_t de, cuanto; memcpy(&de, d + 4, 4); memcpy(&cuanto, d + 12, 4);
            if (cuanto > 4096) cuanto = 4096;
            if (de >= 8192) cuanto = 0; else if (cuanto > 8192 - de) cuanto = 8192 - de;
            if (4 + cuanto > cabe) { p->estado = WA_NO_CABE; return 0; }
            memset(d, 0, cuanto + 8); d[0] = 2; d[2] = (unsigned char)cuanto; d[3] = (unsigned char)(cuanto >> 8);
            if (de == 0 && cuanto >= 2) { d[4] = 0x55; d[5] = 0xAA; }
            p->n_sal = cuanto + 4 < 8 ? 8 : cuanto + 4; p->cuenta = 1; p->estado = WA_BIEN;
        } else if (!memcmp(p->metodo, "_DSM", 4)) {
            memset(d, 0, 8); d[0] = 2; d[2] = 4; p->n_sal = 8; p->cuenta = 1; p->estado = WA_BIEN;
        } else p->estado = WA_NO_ESTA;
    }
    return 0;
}
void maq_seca_acpi(void) { m_.acpi = s_acpi; }

int maq_seca(unsigned fab, unsigned apa, unsigned subsis, unsigned rev, size_t arena)
{
    memset(conf, 0, sizeof conf);
    conf[0] = (unsigned char)fab; conf[1] = (unsigned char)(fab >> 8); conf[2] = (unsigned char)apa; conf[3] = (unsigned char)(apa >> 8);
    conf[4] = 0x07; conf[6] = 0x10; conf[8] = (unsigned char)rev; conf[0x0A] = 0x02; conf[0x0B] = 0x03;       /* clase 0302: 3D */
    memcpy(conf + 0x2C, &subsis, 4); conf[0x3C] = 0xFF; conf[0x3D] = 1;
    /* las BAR de una NVIDIA de portátil: 16 MB de registros, 256 MB y 32 MB de memoria (de 64 bits), y puertos */
    uint32_t b[6] = { 0xDE000000, 0xC000000C, 0, 0xD000000C, 0, 0xE001 }; memcpy(conf + 0x10, b, 24);
    bar[0].f = 0xDE000000; bar[0].n = 16u << 20; bar[1].f = 0xC0000000; bar[1].n = 256u << 20; bar[2].f = 0xD0000000; bar[2].n = 32u << 20;
    m_.bar[0].f = bar[0].f; m_.bar[0].n = bar[0].n; m_.bar[1].f = bar[1].f; m_.bar[1].n = bar[1].n; m_.bar[3].f = bar[2].f; m_.bar[3].n = bar[2].n;
    m_.bar[5].f = 0xE000; m_.bar[5].n = 128; m_.bar[5].es_io = 1; m_.nbar = 6;
    m_.arena = mmap(NULL, arena, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (m_.arena == MAP_FAILED) { wd_di("sin memoria para la arena"); return -1; }
    m_.arena_n = arena; m_.trozo_seguido = arena; m_.memoria = 16ull << 30;
    m_.nombre = "en seco (sin tarjeta)"; m_.conf_lee = s_conf_lee; m_.conf_pon = s_conf_pon; m_.pci_lee = s_pci_lee; m_.mapea = s_mapea; m_.fisica = s_fisica; m_.puerto = s_puerto;
    maq = &m_;
    wd_di("EN SECO: una tarjeta %04X:%04X de mentira (01:00.0, subsistema %08X), sin nada detrás; memoria para el driver: %zu MB", fab, apa, subsis, arena >> 20);
    return 0;
}
