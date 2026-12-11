/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/mgrabar.c - MGRABAR, la prueba de la lógica de
 * grabar (docs/64/HISPA-64.md, sección 76): mmc.c contra la grabadora de
 * mentira (mmc_modelo.c), en Linux (con ASan y UBSan) y dentro de Hispa-64
 * (con musl). Que lo grabado sea la imagen octeto a octeto, que un disco con
 * algo no se toque nunca, los fallos (el corte, «espere», un defecto, lo
 * leído distinto, la bandeja abierta, el disco cambiado) y una unidad hostil.
 * También el lector de ISO 9660, Joliet y UDF (discofs.c) con imágenes
 * hechas aquí. La última línea: «MGRABAR: N bien, M mal». */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mmc.h"
#include "mmc_modelo.h"
#include "discofs.h"

static int bien, mal;
#define MIRA(c, ...) do { if (c) bien++; else { mal++; printf("  MAL (línea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct { const uint8_t *d; uint64_t n; } imagen;

static int lee_img(void *yo, uint64_t desde, void *d, uint32_t n)
{
    imagen *i = yo;
    if (desde + n > i->n) return -1;
    memcpy(d, i->d + desde, n);
    return 0;
}

static uint8_t *hace_imagen(uint64_t n, uint32_t semilla)
{
    uint8_t *d = malloc(n);
    for (uint64_t i = 0; i < n; i++) { semilla = semilla * 1664525u + 1013904223u; d[i] = (uint8_t)(semilla >> 24); }
    if (n >= 18 * 2048) {
        memset(d + 16 * 2048, 0, 2048);
        d[16 * 2048] = 1; memcpy(d + 16 * 2048 + 1, "CD001", 5);
        memset(d + 16 * 2048 + 40, ' ', 32); memcpy(d + 16 * 2048 + 40, "PRUEBA_HISPA", 12);
        memset(d + 17 * 2048, 0, 2048);
        d[17 * 2048] = 255; memcpy(d + 17 * 2048 + 1, "CD001", 5);
    }
    return d;
}

static int igual_en_disco(modelo *m, const uint8_t *d, uint64_t n)
{
    uint8_t *x = malloc(n);
    int r;
    mod_lee(m, 0, x, (uint32_t)n);
    r = !memcmp(x, d, n);
    free(x);
    return r;
}

static int fases[8];
static void progreso(void *yo, int fase, uint64_t h, uint64_t t) { (void)yo; (void)h; (void)t; if (fase >= 0 && fase < 8) fases[fase]++; }

/* grabar y comprobar una imagen de n octetos en el disco «disco» de la unidad «unidad» */
static int graba_y_mira(const char *unidad, const char *disco, uint64_t n, int tao, const char *que)
{
    modelo m;
    mmc_unidad u;
    imagen im;
    uint8_t sha[32], sha2[32], shaimg[32];
    sha256_ctx c;
    struct mmc_disco d;
    int r, ok = 1;
    mod_prepara(&m, unidad);
    mod_mete(&m, disco, 0);
    mmc_prepara(&u, mod_manda, &m);
    u.forzar_tao = (uint32_t)tao;
    im.n = n;
    im.d = hace_imagen(n, (uint32_t)n);
    memset(fases, 0, sizeof fases);
    r = mmc_graba(&u, lee_img, &im, n, progreso, NULL, sha);
    MIRA(r == MG_BIEN, "%s: grabar da %d (%s)", que, r, u.motivo);
    if (r == MG_BIEN) {
        sha256_empieza(&c); sha256_suma(&c, im.d, n); sha256_acaba(&c, shaimg);
        MIRA(!memcmp(sha, shaimg, 32), "%s: el SHA-256 de lo mandado no es el de la imagen", que);
        MIRA(igual_en_disco(&m, im.d, n), "%s: lo grabado no es la imagen", que);
        MIRA(m.estado == 2 || m.estado == 3, "%s: el disco no ha quedado cerrado (estado %d)", que, m.estado);
        MIRA(fases[MF_GRABA] > 0 && fases[MF_CIERRA] > 0, "%s: la barra no ha avanzado", que);
        r = mmc_comprueba(&u, lee_img, &im, n, progreso, NULL, sha2);
        MIRA(r == MG_BIEN && !memcmp(sha2, shaimg, 32), "%s: la comprobación da %d (%s)", que, r, u.motivo);
        mmc_mira_disco(&u, &d);
        MIRA(d.con_datos && !strcmp(d.volumen, "PRUEBA_HISPA"), "%s: después, el disco no dice que tenga datos («%s»)", que, d.volumen);
        MIRA(m.bloqueada == 0, "%s: la bandeja se ha quedado bloqueada", que);
        printf("  %s: %s, %llu octetos, %s, %u reintentos\n", que, disco, (unsigned long long)n, u.modo_usado, u.reintentos);
    } else ok = 0;
    free((void *)im.d);
    mod_suelta(&m);
    return ok;
}

/* un disco que no se puede o no se debe grabar: el error, y nada escrito */
static void no_graba(const char *unidad, const char *disco, int con_datos, int abierta, int esperado, const char *que)
{
    modelo m;
    mmc_unidad u;
    imagen im;
    uint8_t sha[32];
    int r;
    mod_prepara(&m, unidad);
    if (disco) mod_mete(&m, disco, con_datos);
    if (abierta) m.bandeja_abierta = 1;
    mmc_prepara(&u, mod_manda, &m);
    im.n = 1 << 20;
    im.d = hace_imagen(im.n, 3);
    r = mmc_graba(&u, lee_img, &im, im.n, NULL, NULL, sha);
    MIRA(r == esperado, "%s: da %d y se esperaba %d (%s)", que, r, esperado, u.motivo);
    MIRA(m.de_escribir == 0, "%s: ha mandado %u órdenes de escribir", que, m.de_escribir);
    printf("  %s: «%s» %s\n", que, mmc_error_texto(r), u.motivo);
    free((void *)im.d);
    mod_suelta(&m);
}

static void prueba_unidad(void)
{
    modelo m;
    mmc_unidad u;
    struct mmc_disco d;
    char t[200];
    mod_prepara(&m, "dvdram");
    mmc_prepara(&u, mod_manda, &m);
    MIRA(mmc_pregunta(&u) == MG_BIEN, "la unidad no contesta");
    MIRA(!strcmp(u.info.fabricante, "HL-DT-ST") && !strcmp(u.info.modelo, "DVDRAM GUE1N"), "el nombre: «%s» «%s»", u.info.fabricante, u.info.modelo);
    mmc_clases_texto(u.info.graba, t, sizeof t);
    printf("  la unidad: %s %s %s; graba %s; SAO %d, TAO %d, BUF %d\n", u.info.fabricante, u.info.modelo, u.info.version, t, u.info.cd_sao, u.info.cd_tao, u.info.cd_buf);
    MIRA((u.info.graba & (MS_CDR | MS_CDRW | MS_DVDR | MS_DVDRW | MS_DVDPR | MS_DVDPRW | MS_DVDPRDL | MS_DVDRAM)) == (MS_CDR | MS_CDRW | MS_DVDR | MS_DVDRW | MS_DVDPR | MS_DVDPRW | MS_DVDPRDL | MS_DVDRAM),
         "lo que graba: %s", t);
    MIRA(!(u.info.graba & (MS_BDR | MS_BDRE)) && !(u.info.lee & MS_BD), "dice que sabe de Blu-ray");
    MIRA(u.info.cd_sao && u.info.cd_tao && u.info.cd_buf, "SAO/TAO/BUF");
    /* sin disco, bandeja abierta, con disco */
    mmc_mira_disco(&u, &d);
    MIRA(d.bandeja == MB_SIN_DISCO, "sin disco: bandeja %d", d.bandeja);
    m.bandeja_abierta = 1;
    mmc_mira_disco(&u, &d);
    MIRA(d.bandeja == MB_ABIERTA, "abierta: bandeja %d", d.bandeja);
    mod_mete(&m, "cd-r", 0);
    mmc_mira_disco(&u, &d);
    MIRA(d.bandeja == MB_CON_DISCO && d.perfil == 0x09 && d.estado == MD_VACIO && d.la_graba && d.libres == 359847, "CD-R vacío: %d %x %d %d %u", d.bandeja, d.perfil, d.estado, d.la_graba, d.libres);
    mod_mete(&m, "cd-rw", 1);
    mmc_mira_disco(&u, &d);
    MIRA(d.perfil == 0x0A && d.estado == MD_CERRADO && d.borrable && d.con_datos && !strcmp(d.volumen, "VIEJO"), "CD-RW con datos: %x %d %d %d «%s»", d.perfil, d.estado, d.borrable, d.con_datos, d.volumen);
    mod_mete(&m, "dvd+rw", 0);
    mmc_mira_disco(&u, &d);
    MIRA(d.sobrescribible && d.sin_formato && !d.con_datos, "DVD+RW nuevo: %d %d %d", d.sobrescribible, d.sin_formato, d.con_datos);
    /* la bandeja */
    MIRA(mmc_bandeja(&u, 1) == MG_BIEN && m.bandeja_abierta, "sacar la bandeja");
    MIRA(mmc_bandeja(&u, 0) == MG_BIEN && !m.bandeja_abierta, "meter la bandeja");
    mmc_bloquea(&u, 1);
    MIRA(mmc_bandeja(&u, 1) != MG_BIEN && !m.bandeja_abierta, "con la bandeja bloqueada, sale");
    mmc_bloquea(&u, 0);
    mod_suelta(&m);
    /* las demás unidades */
    mod_prepara(&m, "dvdrom");
    mmc_prepara(&u, mod_manda, &m);
    mmc_pregunta(&u);
    MIRA(u.info.graba == 0 && (u.info.lee & MS_DVD), "el DVD-ROM de QEMU: graba %x lee %x", u.info.graba, u.info.lee);
    mod_prepara(&m, "bd");
    mmc_prepara(&u, mod_manda, &m);
    mmc_pregunta(&u);
    MIRA((u.info.graba & (MS_BDR | MS_BDRE)) == (MS_BDR | MS_BDRE), "la de Blu-ray no graba BD");
}

static void prueba_fallos(void)
{
    modelo m;
    mmc_unidad u;
    imagen im;
    uint8_t sha[32];
    int r;
    im.n = 3u << 20;
    im.d = hace_imagen(im.n, 9);
    /* el corte con BUFE: la unidad lo salva */
    mod_prepara(&m, "dvdram"); mod_mete(&m, "cd-r", 0); m.corte_en = 700;
    mmc_prepara(&u, mod_manda, &m);
    r = mmc_graba(&u, lee_img, &im, im.n, NULL, NULL, sha);
    MIRA(r == MG_BIEN && m.cortes_salvados == 1 && igual_en_disco(&m, im.d, im.n), "corte con BUFE: %d (%s), salvados %u", r, u.motivo, m.cortes_salvados);
    mod_suelta(&m);
    /* sin BUF: el disco se pierde y se dice por qué */
    mod_prepara(&m, "dvdram-sin-buf"); mod_mete(&m, "cd-r", 0); m.corte_en = 700;
    mmc_prepara(&u, mod_manda, &m);
    r = mmc_graba(&u, lee_img, &im, im.n, NULL, NULL, sha);
    MIRA(r == MG_CORTE && m.bloqueada == 0, "corte sin BUF: %d (%s)", r, u.motivo);
    printf("  corte sin BUF: «%s» %s\n", mmc_error_texto(r), u.motivo);
    mod_suelta(&m);
    /* «espere» (02/04/08) cada 5 escrituras */
    mod_prepara(&m, "dvdram"); mod_mete(&m, "dvd-r", 0); m.espere_cada = 5;
    mmc_prepara(&u, mod_manda, &m);
    r = mmc_graba(&u, lee_img, &im, im.n, NULL, NULL, sha);
    MIRA(r == MG_BIEN && u.reintentos > 5 && igual_en_disco(&m, im.d, im.n), "«espere»: %d, %u reintentos (%s)", r, u.reintentos, u.motivo);
    mod_suelta(&m);
    /* un defecto del disco */
    mod_prepara(&m, "dvdram"); mod_mete(&m, "dvd+r", 0); m.defecto_en = 1000;
    mmc_prepara(&u, mod_manda, &m);
    r = mmc_graba(&u, lee_img, &im, im.n, NULL, NULL, sha);
    MIRA(r == MG_DISCO_MAL, "defecto: %d (%s)", r, u.motivo);
    mod_suelta(&m);
    /* el disco cambiado a mitad */
    mod_prepara(&m, "dvdram"); mod_mete(&m, "cd-r", 0); m.cambia_en = 500;
    mmc_prepara(&u, mod_manda, &m);
    r = mmc_graba(&u, lee_img, &im, im.n, NULL, NULL, sha);
    MIRA(r == MG_CAMBIADO, "cambiado: %d (%s)", r, u.motivo);
    mod_suelta(&m);
    /* grabado bien, pero al leerlo un sector sale distinto */
    mod_prepara(&m, "dvdram"); mod_mete(&m, "cd-r", 0); m.distinto_en = 1234;
    mmc_prepara(&u, mod_manda, &m);
    r = mmc_graba(&u, lee_img, &im, im.n, NULL, NULL, sha);
    if (r == MG_BIEN) r = mmc_comprueba(&u, lee_img, &im, im.n, NULL, NULL, sha);
    MIRA(r == MG_DISTINTO && strstr(u.motivo, "1234"), "distinto: %d (%s)", r, u.motivo);
    printf("  distinto: «%s» %s\n", mmc_error_texto(r), u.motivo);
    mod_suelta(&m);
    /* no cabe */
    {
        imagen g;
        g.n = (uint64_t)360000 * 2048;
        g.d = NULL;
        mod_prepara(&m, "dvdram"); mod_mete(&m, "cd-r", 0);
        mmc_prepara(&u, mod_manda, &m);
        r = mmc_graba(&u, lee_img, &g, g.n, NULL, NULL, sha);
        MIRA(r == MG_NO_CABE && m.de_escribir == 0, "no cabe: %d (%s)", r, u.motivo);
        mod_suelta(&m);
    }
    /* la imagen que no se puede leer a mitad */
    {
        imagen g = im;
        mod_prepara(&m, "dvdram"); mod_mete(&m, "dvd+r", 0);
        mmc_prepara(&u, mod_manda, &m);
        g.n = 1u << 20;
        r = mmc_graba(&u, lee_img, &g, 2u << 20, NULL, NULL, sha);
        MIRA(r == MG_IMAGEN, "la imagen corta: %d", r);
        mod_suelta(&m);
    }
    free((void *)im.d);
}

static void prueba_borrar(void)
{
    static const char *const d[] = { "cd-rw", "dvd-rw", "dvd+rw", "bd-re" };
    for (int i = 0; i < 4; i++) {
        modelo m;
        mmc_unidad u;
        struct mmc_disco x;
        imagen im;
        uint8_t sha[32];
        int r;
        mod_prepara(&m, i == 3 ? "bd" : "dvdram");
        mod_mete(&m, d[i], 1);
        mmc_prepara(&u, mod_manda, &m);
        im.n = 2u << 20;
        im.d = hace_imagen(im.n, (uint32_t)i + 40);
        r = mmc_graba(&u, lee_img, &im, im.n, NULL, NULL, sha);
        MIRA(r == MG_NO_VACIO && m.de_escribir == 0, "%s con datos: grabar da %d y %u órdenes de escribir", d[i], r, m.de_escribir);
        memset(fases, 0, sizeof fases);
        r = mmc_borra(&u, progreso, NULL);
        MIRA(r == MG_BIEN, "%s: borrar da %d (%s)", d[i], r, u.motivo);
        mmc_mira_disco(&u, &x);
        MIRA(!x.con_datos && (x.estado == MD_VACIO || x.sobrescribible), "%s: después de borrar: estado %d, datos %d", d[i], x.estado, x.con_datos);
        r = mmc_graba(&u, lee_img, &im, im.n, NULL, NULL, sha);
        MIRA(r == MG_BIEN && igual_en_disco(&m, im.d, im.n), "%s: grabar después de borrar da %d (%s)", d[i], r, u.motivo);
        printf("  %s: con datos, no se toca; borrado (%u veces BLANK, %u FORMAT) y grabado: %s\n", d[i], m.borrados, m.formateos, u.modo_usado);
        free((void *)im.d);
        mod_suelta(&m);
    }
    {
        modelo m;
        mmc_unidad u;
        mod_prepara(&m, "dvdram"); mod_mete(&m, "cd-r", 1);
        mmc_prepara(&u, mod_manda, &m);
        MIRA(mmc_borra(&u, NULL, NULL) == MG_NO_BORRABLE && m.de_escribir == 0, "un CD-R se deja borrar");
        mod_suelta(&m);
    }
}

static void prueba_hostil(void)
{
    modelo m;
    mmc_unidad u;
    struct mmc_disco d;
    imagen im;
    uint8_t sha[32];
    im.n = 200000;
    im.d = hace_imagen(im.n, 5);
    for (uint32_t s = 1; s <= 3000; s++) {
        mod_prepara(&m, "dvdram");
        mod_mete(&m, "cd-r", 0);
        m.hostil = 1;
        m.semilla = s;
        mmc_prepara(&u, mod_manda, &m);
        mmc_pregunta(&u);
        mmc_mira_disco(&u, &d);
        if (s % 10 == 0) { mmc_graba(&u, lee_img, &im, im.n, NULL, NULL, sha); mmc_borra(&u, NULL, NULL); }
        mod_suelta(&m);
    }
    MIRA(1, "hostil");
    printf("  la unidad hostil: 3.000 vueltas sin caerse\n");
    free((void *)im.d);
}

/* ------------------------------------------------------------ discofs */
static uint8_t *disco_mem;
static uint32_t disco_sec;
static int lee_mem(void *yo, uint32_t lba, uint32_t n, void *d)
{
    (void)yo;
    if (lba + n > disco_sec) return -1;
    memcpy(d, disco_mem + (size_t)lba * 2048, (size_t)n * 2048);
    return 0;
}

static int vistos;
static char visto_nombre[8][300];
static int cuenta(void *yo, const struct dfs_entrada *e) { (void)yo; if (vistos < 8) snprintf(visto_nombre[vistos], 300, "%s", e->nombre); vistos++; return 0; }

static void prueba_discofs(const char *carpeta)
{
    static const char *const imgs[] = { "iso9660.iso", "joliet.iso", "udf.iso" };
    for (int i = 0; i < 3; i++) {
        char r[600];
        FILE *f;
        long n;
        dfs_volumen v;
        struct dfs_entrada e;
        snprintf(r, sizeof r, "%s/%s", carpeta, imgs[i]);
        f = fopen(r, "rb");
        if (!f) { printf("  (sin %s: no se prueba)\n", r); continue; }
        fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
        disco_mem = malloc((size_t)n); disco_sec = (uint32_t)(n / 2048);
        if (fread(disco_mem, 1, (size_t)n, f) != (size_t)n) n = 0;
        fclose(f);
        MIRA(dfs_abre(&v, lee_mem, NULL) == 0, "%s: no se abre", imgs[i]);
        printf("  %s: %s, volumen «%s»\n", imgs[i], dfs_tipo(&v), v.volumen);
        vistos = 0;
        MIRA(dfs_lista(&v, "/", cuenta, NULL) == 0 && vistos >= 2, "%s: la raíz (%d)", imgs[i], vistos);
        MIRA(dfs_busca(&v, "/Carpeta con ñ/Señales y acentos áéíóú.txt", &e) == 0 || i == 0, "%s: el nombre largo con ñ", imgs[i]);
        if (i == 0) MIRA(dfs_busca(&v, "/CARPETA/LEEME.TXT", &e) == 0 && e.tamano == 23, "iso9660: /CARPETA/LEEME.TXT");
        else {
            char t[64];
            MIRA(dfs_busca(&v, "/Carpeta con ñ/LEEME.txt", &e) == 0 && e.tamano == 23, "%s: /Carpeta con ñ/LEEME.txt", imgs[i]);
            memset(t, 0, sizeof t);
            MIRA(dfs_lee(&v, &e, 0, t, 23) == 23 && !strcmp(t, "Hola desde Hispa-64 ñ\n"), "%s: lo que dice LEEME.txt: «%s»", imgs[i], t);
        }
        MIRA(dfs_busca(&v, "/no/existe", &e) != 0, "%s: encuentra lo que no hay", imgs[i]);
        /* el archivo grande, entero, con su suma */
        if (dfs_busca(&v, i == 0 ? "/GRANDE.BIN" : "/grande.bin", &e) == 0) {
            uint8_t *x = malloc(e.tamano);
            uint32_t ok = 1;
            int64_t h = dfs_lee(&v, &e, 0, x, e.tamano);
            for (uint32_t k = 0; k < e.tamano; k++) if (x[k] != (uint8_t)(k * 7 + k / 4096)) { ok = 0; break; }
            MIRA(h == (int64_t)e.tamano && ok, "%s: grande.bin (%lld de %llu)", imgs[i], (long long)h, (unsigned long long)e.tamano);
            free(x);
        } else MIRA(0, "%s: sin grande.bin", imgs[i]);
        free(disco_mem);
    }
    /* hostil: discos de basura no lo tumban */
    disco_sec = 600;
    disco_mem = malloc(600 * 2048);
    for (uint32_t s = 1; s <= 2000; s++) {
        dfs_volumen v;
        uint32_t x = s;
        for (uint32_t k = 0; k < 600 * 2048; k++) { x = x * 1103515245u + 12345u; disco_mem[k] = (uint8_t)(x >> 16); }
        if (s % 2) { disco_mem[16 * 2048] = 1; memcpy(disco_mem + 16 * 2048 + 1, "CD001", 5); }
        else { memcpy(disco_mem + 16 * 2048 + 1, "BEA01", 5); memcpy(disco_mem + 17 * 2048 + 1, "NSR02", 5); disco_mem[256 * 2048] = 2; disco_mem[256 * 2048 + 1] = 0; }
        if (dfs_abre(&v, lee_mem, NULL) == 0) { struct dfs_entrada e; vistos = 0; dfs_lista(&v, "/", cuenta, NULL); dfs_busca(&v, "/a/b", &e); }
    }
    free(disco_mem);
    MIRA(1, "discofs hostil");
    printf("  discofs: 2.000 discos de basura sin caerse\n");
}

int main(int argc, char **argv)
{
    printf("MGRABAR: la lógica de grabar (mmc.c) contra la grabadora de mentira\n");
    prueba_unidad();
    graba_y_mira("dvdram", "cd-r", 5u << 20, 0, "CD-R, SAO");
    graba_y_mira("dvdram", "cd-r", (5u << 20) + 1000, 0, "CD-R, SAO, sin redondear");
    graba_y_mira("dvdram", "cd-r", 40 * 2048, 0, "CD-R, SAO, pequeña");
    graba_y_mira("dvdram", "cd-r", 5u << 20, 1, "CD-R, TAO forzado");
    graba_y_mira("dvdram-sin-sao", "cd-r", 3u << 20, 0, "CD-R, unidad sin SAO");
    graba_y_mira("dvdram", "cd-rw", 3u << 20, 0, "CD-RW vacío");
    graba_y_mira("dvdram", "dvd-r", 9u << 20, 0, "DVD-R");
    graba_y_mira("dvdram", "dvd-rw", 4u << 20, 0, "DVD-RW vacío");
    graba_y_mira("dvdram", "dvd+r", 9u << 20, 0, "DVD+R");
    graba_y_mira("dvdram", "dvd+r-dl", 4u << 20, 0, "DVD+R DL");
    graba_y_mira("dvdram", "dvd+rw", 4u << 20, 0, "DVD+RW sin formatear");
    graba_y_mira("bd", "bd-r", 9u << 20, 0, "BD-R");
    graba_y_mira("bd", "bd-re", 4u << 20, 0, "BD-RE sin formatear");
    no_graba("dvdram", "cd-r", 1, 0, MG_NO_VACIO, "CD-R ya grabado");
    no_graba("dvdram", "dvd+rw", 1, 0, MG_NO_VACIO, "DVD+RW con datos");
    no_graba("dvdram", "cd-r", 0, 1, MG_BANDEJA, "bandeja abierta");
    no_graba("dvdram", NULL, 0, 0, MG_SIN_DISCO, "sin disco");
    no_graba("dvdram", "dvd-rom", 1, 0, MG_NO_GRABA, "DVD-ROM");
    no_graba("dvdram", "bd-r", 0, 0, MG_NO_GRABA, "un BD-R en una unidad de DVD");
    no_graba("dvdrom", "cd-r", 0, 0, MG_NO_GRABA, "un CD-R en un lector");
    prueba_fallos();
    prueba_borrar();
    prueba_hostil();
    prueba_discofs(argc > 1 ? argv[1] : ".");
    printf("MGRABAR: %d bien, %d mal\n", bien, mal);
    return mal ? 1 : 0;
}
