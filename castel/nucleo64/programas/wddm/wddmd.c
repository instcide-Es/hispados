/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/wddmd.c - WDDMD: el servicio que carga un driver
 * de gráficos de Windows (WDDM) del fabricante. Etapa W0: el banco de
 * pruebas (un Linux en QEMU con la gráfica virtual y viogpudo.sys de Red
 * Hat) y el informe de lo que pide un driver cualquiera.
 *
 *   wddmd --prueba                     las pruebas de lo nuestro, sin driver ni tarjeta
 *   wddmd --mira DRIVER.sys            solo lee el driver: qué pide y qué falta
 *   wddmd DRIVER.sys [DRIVER.inf]      lo arranca y pinta la carta de ajuste
 *     --modo ANCHOxALTO   el modo que se deja puesto (si no, 1024x768)
 *     --charla[=2]        cuenta cada paso (2: y lo que dice el propio driver)
 *     --informe ARCHIVO   lo dicho, también a un archivo
 *     --espera            al acabar, se queda con la imagen puesta
 * Como /init de un disco de arranque en memoria (el banco): monta /proc,
 * /sys y /dev, y lee las opciones de la línea del núcleo (wddm.modo=…,
 * wddm.charla=…); el driver, en /driver.sys y /driver.inf.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/reboot.h>
#include "wd.h"

void wd_a_archivo(const char *ruta);

/* los modos que se pueden pedir: el mayor, 8192x8192 (256 MB de carta) */
#define MODO_MIN 16u
#define MODO_MAX 8192u

/* La carta de ajuste: ocho barras de color arriba, un degradado abajo y un
 * marco blanco. La prueba mira estos mismos colores en la captura. */
static const uint32_t barras[8] = { 0xFFFFFF, 0xFFFF00, 0x00FFFF, 0x00FF00, 0xFF00FF, 0xFF0000, 0x0000FF, 0x202020 };
static void carta(uint32_t *px, unsigned an, unsigned al)
{
    for (unsigned y = 0; y < al; y++) for (unsigned x = 0; x < an; x++) {
        uint32_t c;
        if (x < 4 || y < 4 || x >= an - 4 || y >= al - 4) c = 0xFFFFFF;
        else if (y < al * 3 / 4) c = barras[x * 8 / an];
        else { unsigned g = x * 255 / (an - 1); c = g << 16 | g << 8 | g; }
        px[y * an + x] = 0xFF000000u | c;
    }
}

/* una línea de .inf sin el comentario (desde un «;» fuera de comillas) ni
 * los espacios de los lados */
static char *inf_limpia(char *s)
{
    int comillas = 0;
    for (char *p = s; *p; p++) { if (*p == '"') comillas = !comillas; else if (*p == ';' && !comillas) { *p = 0; break; } }
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s); while (e > s && strchr(" \t\r\n", e[-1])) *--e = 0;
    return s;
}
static char *inf_seccion(char *p)                    /* «[Nombre]» → «Nombre»; si no, NULL */
{
    if (*p != '[') return NULL;
    char *q = strchr(p, ']'); if (!q) return NULL;
    *q = 0; p++; while (*p == ' ' || *p == '\t') p++;
    char *e = p + strlen(p); while (e > p && (e[-1] == ' ' || e[-1] == '\t')) *--e = 0;
    return p;
}
static int hex4(const char *p, unsigned *v)
{
    unsigned r = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i]; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return -1;
        r = r << 4 | (unsigned)d;
    }
    *v = r; return 0;
}
/* Los IDs PCI de la tarjeta, SOLO de las secciones de modelos: las que nombra
 * [Manufacturer] («%Fabricante% = Modelos, NTamd64...» da «Modelos» y
 * «Modelos.NTamd64...»), en sus líneas «Descripción = Instalación,
 * PCI\VEN_xxxx&DEV_yyyy...». Un PCI\VEN_ en un comentario, en [Strings] o en
 * cualquier otra sección no cuenta. */
static int ids_del_inf(const char *inf, unsigned *fab, unsigned *apa)
{
    FILE *f = fopen(inf, "r"); if (!f) return -1;
    static char modelos[32][128]; int nm = 0, en = 0, r = -1;
    char l[1024];
    while (fgets(l, sizeof l, f)) {
        char *p = inf_limpia(l), *s = inf_seccion(p);
        if (s) { en = !strcasecmp(s, "Manufacturer"); continue; }
        char *eq = en ? strchr(p, '=') : NULL;
        if (!eq) continue;
        char *campo[9]; int nc = 0;
        for (char *q = eq + 1; q && nc < 9; nc++) { campo[nc] = q; q = strchr(q, ','); if (q) *q++ = 0; }
        for (int i = 0; i < nc; i++) campo[i] = inf_limpia(campo[i]);
        if (!*campo[0]) continue;
        if (nm < 32) snprintf(modelos[nm++], sizeof modelos[0], "%s", campo[0]);
        for (int i = 1; i < nc && nm < 32; i++) if (*campo[i]) snprintf(modelos[nm++], sizeof modelos[0], "%s.%s", campo[0], campo[i]);
    }
    rewind(f); en = 0;
    while (r && nm && fgets(l, sizeof l, f)) {
        char *p = inf_limpia(l), *s = inf_seccion(p);
        if (s) { en = 0; for (int i = 0; i < nm; i++) if (!strcasecmp(s, modelos[i])) en = 1; continue; }
        char *eq = en ? strchr(p, '=') : NULL, *coma = eq ? strchr(eq, ',') : NULL;
        if (!coma) continue;
        char *v = strcasestr(coma, "PCI\\VEN_"), *d = v ? strcasestr(v, "&DEV_") : NULL;
        unsigned vf, va;
        if (d && d == v + 12 && !hex4(v + 8, &vf) && !hex4(d + 5, &va)) { *fab = vf; *apa = va; r = 0; }
    }
    fclose(f); return r;
}

int main(int argc, char **argv)
{
    const char *sys = NULL, *inf = NULL, *informe = NULL;
    int mira = 0, espera = 0, soy_init = getpid() == 1;
    unsigned an = 1024, al = 768;
    static char linea[2048];
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (soy_init) {
        mkdir("/proc", 0555); mkdir("/sys", 0555); mkdir("/dev", 0755);
        mount("proc", "/proc", "proc", 0, NULL); mount("sysfs", "/sys", "sysfs", 0, NULL); mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
        FILE *f = fopen("/proc/cmdline", "r"); if (f) { if (!fgets(linea, sizeof linea, f)) linea[0] = 0; fclose(f); }
        sys = "/driver.sys"; inf = "/driver.inf"; espera = 1;
        char *p;
        if ((p = strstr(linea, "wddm.modo="))) sscanf(p + 10, "%ux%u", &an, &al);
        if ((p = strstr(linea, "wddm.charla="))) wd_charla = atoi(p + 12);
    }
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--prueba")) { nt_inicia(); int r = nt_prueba(); wd_di("RESULTADO de --prueba: %s", r ? "MAL" : "bien"); return r != 0; }
        else if (!strcmp(argv[i], "--mira")) mira = 1;
        else if (!strcmp(argv[i], "--mira=todo")) mira = 2;
        else if (!strcmp(argv[i], "--espera")) espera = 1;
        else if (!strncmp(argv[i], "--charla", 8)) wd_charla = argv[i][8] == '=' ? atoi(argv[i] + 9) : 1;
        else if (!strcmp(argv[i], "--modo") && i + 1 < argc) sscanf(argv[++i], "%ux%u", &an, &al);
        else if (!strcmp(argv[i], "--informe") && i + 1 < argc) informe = argv[++i];
        else if (!sys) sys = argv[i];
        else if (!inf) inf = argv[i];
    }
    if (!sys) { fprintf(stderr, "uso: wddmd [--mira] DRIVER.sys [DRIVER.inf] [--modo ANCHOxALTO] [--charla[=2]] [--informe ARCHIVO]\n"); return 2; }
    if (informe) wd_a_archivo(informe);
    wd_di("WDDMD de Hispa-64, etapa W0: cargar un driver de gráficos de Windows");

    struct imagen im;
    if (mira) {
        if (pe_carga(sys, &im, nt_busca, mira)) { wd_di("%s: %s", sys, pe_error); return 1; }
        wd_di("driver %s: %zu KB en memoria; pide %d funciones de Windows; tenemos %d, faltan %d",
              im.nombre, im.tam >> 10, im.n_imp, im.n_imp - im.n_faltan, im.n_faltan);
        wd_di(im.n_faltan ? "RESUMEN: a este driver le faltan %d funciones para poder arrancar" : "RESUMEN: este driver tiene todo lo que pide para arrancar", im.n_faltan);
        return 0;
    }
    /* el modo pedido (de --modo o de wddm.modo=), con topes, antes de tocar
     * nada: la carta de ajuste se pinta en un búfer de ancho × alto × 4 */
    if (an < MODO_MIN || al < MODO_MIN || an > MODO_MAX || al > MODO_MAX) {
        wd_di("el modo %ux%u no vale: de %ux%u a %ux%u", an, al, MODO_MIN, MODO_MIN, MODO_MAX, MODO_MAX);
        pe_error = "modo que no vale"; goto mal;
    }
    nt_inicia();
    if (pe_carga(sys, &im, nt_busca, 0)) { wd_di("%s: %s", sys, pe_error); goto mal; }
    wd_di("driver %s: %zu KB en memoria; pide %d funciones de Windows; tenemos %d, faltan %d",
          im.nombre, im.tam >> 10, im.n_imp, im.n_imp - im.n_faltan, im.n_faltan);
    nt_imagen(im.base, im.tam);

    unsigned fab = 0x1AF4, apa = 0x1050;
    if (inf && !ids_del_inf(inf, &fab, &apa)) wd_traza("del .inf: la tarjeta es la %04X:%04X", fab, apa);
    else if (inf) wd_di("del .inf: sin IDs PCI en sus secciones de modelos; se busca la %04X:%04X", fab, apa);
    if (inf) { int n = nt_registro_inf(inf); if (n >= 0) wd_di("del .inf: %d valores del registro", n); }
    if (maq_linux(fab, apa)) goto mal;

    char servicio[64]; snprintf(servicio, sizeof servicio, "%s", im.nombre);
    char *pt = strrchr(servicio, '.'); if (pt) *pt = 0;
    if (dx_arranca(&im, servicio)) goto mal;

    struct modo m[64]; int n = dx_modos(m, 64);
    char t[600] = ""; size_t k = 0;
    for (int i = 0; i < n && k + 16 < sizeof t; i++) k += (size_t)snprintf(t + k, sizeof t - k, "%s%ux%u", i ? ", " : "", m[i].ancho, m[i].alto);
    wd_di("paso 5: los modos que ofrece el driver (%d): %s", n, t);
    if (!n) goto mal;

    /* dos cambios de modo: primero uno distinto y luego el pedido, para ver
     * que el driver cambia de resolución de verdad */
    unsigned otro_an = an == 800 ? 1024 : 800, otro_al = an == 800 ? 768 : 600;
    /* el búfer, del tamaño del mayor de los dos modos (los dos ya con tope) */
    size_t px_n = (size_t)an * al > (size_t)otro_an * otro_al ? (size_t)an * al : (size_t)otro_an * otro_al;
    uint32_t *px = malloc(px_n * 4);
    if (!px) { wd_di("sin memoria para la carta de ajuste (%zu octetos)", px_n * 4); goto mal; }
    wd_di("paso 6: poner %ux%u y pintar", otro_an, otro_al);
    if (!dx_pon_modo(otro_an, otro_al)) {
        carta(px, otro_an, otro_al);
        if (dx_pinta(px, otro_an, otro_al, otro_an * 4, 0, 0, (int)otro_an, (int)otro_al)) goto mal;
        usleep(200000);
    } else wd_di("  (sin %ux%u: se sigue)", otro_an, otro_al);
    wd_di("paso 7: cambiar a %ux%u y pintar la carta de ajuste", an, al);
    if (dx_pon_modo(an, al)) goto mal;
    carta(px, an, al);
    if (dx_pinta(px, an, al, an * 4, 0, 0, (int)an, (int)al)) goto mal;
    usleep(300000);
    wd_di("RESUMEN: %s: %s; modo %ux%u puesto y pintado por el driver", im.nombre, dx_resumen, an, al);
    wd_di("LISTO %u %u", an, al);
    if (espera) for (;;) pause();
    dx_para();
    return 0;
mal:
    wd_di("RESUMEN: %s: NO ha ido: %s", sys, dx_resumen[0] ? dx_resumen : pe_error);
    wd_di("MAL");
    if (soy_init) for (;;) pause();
    return 1;
}
