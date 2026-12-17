/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/maq_linux.c - WDDMD: la «máquina» cuando corre
 * en un Linux (el banco de pruebas, como root): la tarjeta se toma por
 * /sys (se le quita el driver de Linux, se enciende, se ven sus BAR), y la
 * memoria que ve el driver es un bloque de páginas grandes (2 MB seguidos
 * cada una) del que se lee la dirección física en /proc/self/pagemap.
 * En Hispa-64 esto mismo lo dará una llamada del núcleo (etapa W1), como la
 * 610 del Wi-Fi.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/io.h>
#include "wd.h"

static struct maquina m_;
struct maquina *maq;
static char dir[300];
static int conf_fd = -1, mapa_fd = -1;
static void *bar_v[6];
static FISICA *fis_cache;

static int lee_num(const char *nombre, unsigned long long *v)
{
    char r[400], t[64]; snprintf(r, sizeof r, "%s/%s", dir, nombre);
    FILE *f = fopen(r, "r"); if (!f) return -1;
    int bien = fgets(t, sizeof t, f) != NULL; fclose(f);
    if (bien) *v = strtoull(t, NULL, 0);
    return bien ? 0 : -1;
}
static int escribe(const char *ruta, const char *t)
{
    int f = open(ruta, O_WRONLY); if (f < 0) return -1;
    int r = write(f, t, strlen(t)) < 0 ? -1 : 0; close(f); return r;
}
static int l_conf_lee(unsigned d, void *b, unsigned n) { return pread(conf_fd, b, n, d) == (ssize_t)n ? 0 : -1; }
static int l_conf_pon(unsigned d, const void *b, unsigned n) { return pwrite(conf_fd, b, n, d) == (ssize_t)n ? 0 : -1; }
static void *l_mapea(FISICA f, uint64_t n)
{
    for (int i = 0; i < 6; i++) {
        if (!m_.bar[i].n || m_.bar[i].es_io || f < m_.bar[i].f || f + n > m_.bar[i].f + m_.bar[i].n) continue;
        if (!bar_v[i]) {
            char r[400]; snprintf(r, sizeof r, "%s/resource%d", dir, i);
            int fd = open(r, O_RDWR | O_SYNC);
            if (fd < 0) { wd_di("no se puede abrir %s: %s", r, strerror(errno)); return NULL; }
            void *v = mmap(NULL, m_.bar[i].n, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            close(fd);
            if (v == MAP_FAILED) { wd_di("no se puede ver la BAR %d: %s", i, strerror(errno)); return NULL; }
            bar_v[i] = v;
        }
        return (unsigned char *)bar_v[i] + (f - m_.bar[i].f);
    }
    wd_di("el driver pide ver %llX (%llu octetos), que no es de ninguna BAR suya", (unsigned long long)f, (unsigned long long)n);
    return NULL;
}
/* La dirección física de memoria nuestra; 0 si no la hay: fuera de la arena,
 * página sin presente o marco 0 (el que da pagemap sin ser root). Nunca
 * «el marco 0 + desplazamiento». */
static FISICA l_fisica(const void *v)
{
    const unsigned char *p = v;
    if (!m_.arena || !fis_cache || p < m_.arena || p >= m_.arena + m_.arena_n) return 0;
    size_t pag = (size_t)(p - m_.arena) >> 12;
    if (!fis_cache[pag]) {
        uint64_t e = 0;
        if (pread(mapa_fd, &e, 8, (off_t)(((uintptr_t)p >> 12) * 8)) != 8 || !(e >> 63)) return 0;
        uint64_t marco = e & ((1ull << 55) - 1);
        if (!marco) return 0;
        fis_cache[pag] = marco << 12;
    }
    return fis_cache[pag] | ((uintptr_t)p & 0xFFF);
}

int maq_linux(unsigned fabricante, unsigned aparato)
{
    DIR *d = opendir("/sys/bus/pci/devices");
    if (!d) { wd_di("no hay /sys/bus/pci (¿sin /sys?)"); return -1; }
    int hallado = 0;
    for (struct dirent *e; !hallado && (e = readdir(d));) {
        if (e->d_name[0] == '.') continue;
        unsigned long long v = 0, a = 0;
        snprintf(dir, sizeof dir, "/sys/bus/pci/devices/%s", e->d_name);
        if (!lee_num("vendor", &v) && !lee_num("device", &a) && v == fabricante && a == aparato) hallado = 1;
    }
    closedir(d);
    if (!hallado) { wd_di("no hay ninguna tarjeta %04X:%04X en el PCI", fabricante, aparato); return -1; }
    const char *bdf = strrchr(dir, '/') + 1;
    /* Antes de tocarla (quitarle el driver de Linux, encenderla), que sea
     * una tarjeta de pantalla: clase PCI 03h. Si no (un disco, la red...),
     * no se hace nada. */
    unsigned long long clase = 0;
    if (lee_num("class", &clase) || (clase >> 16) != 0x03) {
        wd_di("%s (%04X:%04X) no es una tarjeta de pantalla (clase PCI %06llX, hace falta la 03): no se toca", bdf, fabricante, aparato, clase);
        return -1;
    }
    char r[400];
    snprintf(r, sizeof r, "%s/driver/unbind", dir);
    if (!access(r, F_OK)) { if (escribe(r, bdf)) wd_di("no se le puede quitar el driver de Linux: %s", strerror(errno)); else wd_traza("maq: quitado el driver de Linux de %s", bdf); }
    snprintf(r, sizeof r, "%s/enable", dir); escribe(r, "1");
    snprintf(r, sizeof r, "%s/config", dir);
    conf_fd = open(r, O_RDWR);
    if (conf_fd < 0) { wd_di("no se puede abrir la configuración PCI: %s", strerror(errno)); return -1; }
    uint16_t orden = 0; l_conf_lee(4, &orden, 2); orden |= 0x0006; l_conf_pon(4, &orden, 2);   /* memoria y «bus master» */
    snprintf(r, sizeof r, "%s/resource", dir);
    FILE *f = fopen(r, "r");
    for (int i = 0; f && i < 6; i++) {
        unsigned long long ini, fin, fl;
        if (fscanf(f, "%llx %llx %llx", &ini, &fin, &fl) != 3) break;
        if (!fin) continue;
        m_.bar[i].f = ini; m_.bar[i].n = fin - ini + 1; m_.bar[i].es_io = (fl & 0x100) != 0;
        wd_traza("maq: BAR %d: %llX, %llu octetos%s", i, ini, fin - ini + 1, (fl & 0x100) ? " (puertos)" : "");
    }
    if (f) fclose(f);
    m_.nbar = 6;
    if (iopl(3)) wd_traza("maq: sin permiso de puertos (iopl): %s", strerror(errno));

    /* la arena: 64 MB de páginas de 2 MB; si no las hay, páginas normales sujetas */
    size_t n = 64u << 20;
    unsigned char *a = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB | MAP_POPULATE, -1, 0);
    m_.trozo_seguido = 2u << 20;
    if (a == MAP_FAILED) {
        escribe("/proc/sys/vm/nr_hugepages", "40");
        a = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB | MAP_POPULATE, -1, 0);
    }
    if (a == MAP_FAILED) {
        wd_di("maq: sin páginas grandes (%s): la memoria «seguida» será de 4 KB como mucho", strerror(errno));
        a = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_POPULATE | MAP_LOCKED, -1, 0);
        m_.trozo_seguido = 4096;
        if (a == MAP_FAILED) { wd_di("maq: sin memoria para la arena"); return -1; }
    }
    memset(a, 0, n); mlock(a, n);
    m_.arena = a; m_.arena_n = n;
    fis_cache = calloc(n >> 12, sizeof *fis_cache);
    mapa_fd = open("/proc/self/pagemap", O_RDONLY);
    if (mapa_fd < 0 || !fis_cache) { wd_di("maq: no se puede leer /proc/self/pagemap: %s", strerror(errno)); return -1; }
    m_.nombre = "Linux (banco de pruebas)";
    m_.conf_lee = l_conf_lee; m_.conf_pon = l_conf_pon; m_.mapea = l_mapea; m_.fisica = l_fisica;
    maq = &m_;
    if (!l_fisica(a)) { wd_di("maq: el sistema no da direcciones físicas (¿sin ser root?)"); maq = NULL; return -1; }
    wd_di("tarjeta %04X:%04X en %s; memoria para el driver: %zu MB en trozos seguidos de %zu KB", fabricante, aparato, bdf, n >> 20, m_.trozo_seguido >> 10);
    return 0;
}
