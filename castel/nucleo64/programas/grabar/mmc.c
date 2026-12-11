/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/mmc.c - Hispa-64, grabar CD, DVD y Blu-ray
 * (docs/64/HISPA-64.md, sección 78): la lógica, según «SCSI Multimedia
 * Commands - 6» (MMC-6, T10/1836-D) y «SCSI Primary Commands» (SPC-3).
 * Escrita por nosotros; para entender qué hacen las unidades de verdad se
 * ha estudiado libburn/cdrskin (GPL-2.0 o posterior): el pliego del disco
 * de una vez (SAO) de un CD de datos (entrada, hueco de 150 sectores que
 * manda el equipo desde el sector -150, pista 1 y salida) es el mismo.
 *
 * Cómo se graba cada disco (siempre de una vez y cerrándolo: una sesión):
 *   CD-R, CD-RW vacío   la página de escritura 05h con «disco de una vez»
 *                       (SAO), el pliego (SEND CUE SHEET), el hueco de 150
 *                       sectores desde el -150 y la imagen desde el 0; o,
 *                       si la unidad no sabe SAO, pista a pista (TAO): la
 *                       pista, cerrarla y cerrar la sesión. Con BUFE (la
 *                       protección contra los cortes) si la unidad la tiene
 *   DVD-R, DVD-RW       «disco de una vez» (DAO): página 05h, RESERVE TRACK
 *   (secuencial)        con lo que mide y escribir desde el 0
 *   DVD+R (y DL), BD-R  escribir seguido desde la siguiente dirección
 *                       escribible, CLOSE TRACK y cerrar el disco (110b)
 *   DVD+RW, BD-RE,      sobrescribibles: formatear si no lo están y
 *   DVD-RAM             escribir desde el 0
 * Después, SYNCHRONIZE CACHE (que acabe de escribir lo que tiene en su
 * memoria) y esperar a que diga que está lista. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "mmc.h"

#define SECTOR 2048u
#define MAX_VEZ 32u                 /* sectores por WRITE / READ: 64 KB */
#define PLAZO_ORDEN 60000u          /* una orden normal: hasta 60 s (la primera escritura calibra el láser) */
#define PLAZO_LARGO (40u * 60000u)  /* cerrar un DVD de doble capa, borrar entero: hasta 40 minutos */

static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void pon16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void pon32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

static void duerme_ms(unsigned ms)
{
    struct timespec t = { (time_t)(ms / 1000), (long)(ms % 1000) * 1000000L };
    nanosleep(&t, NULL);
}

static uint64_t ahora_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

static void motivo(mmc_unidad *u, const char *t)
{
    snprintf(u->motivo, sizeof u->motivo, "%.199s", t);
}

void mmc_prepara(mmc_unidad *u, mmc_manda_fn manda, void *yo)
{
    memset(u, 0, sizeof *u);
    u->manda = manda;
    u->yo = yo;
    u->bloques_vez = MAX_VEZ;
}

int mmc_paquete(mmc_unidad *u, const uint8_t *cdb, int ncdb, int dir, void *d, uint32_t n, uint32_t plazo, uint32_t *hecho)
{
    uint32_t h = 0;
    int r;
    memset(u->sentido, 0, sizeof u->sentido);
    r = u->manda(u->yo, cdb, ncdb, dir, d, n, plazo, &h, u->sentido);
    if (hecho) *hecho = h;
    return r;
}

static int clave(const mmc_unidad *u) { return u->sentido[2] & 0x0F; }
static int asc(const mmc_unidad *u) { return u->sentido[12]; }
static int ascq(const mmc_unidad *u) { return u->sentido[13]; }

/* ------------------------------------------------------------------ textos */
static const struct { uint16_t p; const char *t; uint32_t c; int graba; } PERFILES[] = {
    { 0x08, "CD-ROM", MS_CD, 0 }, { 0x09, "CD-R", MS_CDR, 1 }, { 0x0A, "CD-RW", MS_CDRW, 1 },
    { 0x10, "DVD-ROM", MS_DVD, 0 }, { 0x11, "DVD-R", MS_DVDR, 1 }, { 0x12, "DVD-RAM", MS_DVDRAM, 1 },
    { 0x13, "DVD-RW", MS_DVDRW, 1 }, { 0x14, "DVD-RW", MS_DVDRW, 1 }, { 0x15, "DVD-R DL", MS_DVDRDL, 1 },
    { 0x16, "DVD-R DL", MS_DVDRDL, 1 }, { 0x1A, "DVD+RW", MS_DVDPRW, 1 }, { 0x1B, "DVD+R", MS_DVDPR, 1 },
    { 0x2A, "DVD+RW DL", MS_DVDPRW, 1 }, { 0x2B, "DVD+R DL", MS_DVDPRDL, 1 },
    { 0x40, "BD-ROM", MS_BD, 0 }, { 0x41, "BD-R", MS_BDR, 1 }, { 0x42, "BD-R", MS_BDR, 1 }, { 0x43, "BD-RE", MS_BDRE, 1 },
};
#define N_PERFILES (sizeof PERFILES / sizeof PERFILES[0])

const char *mmc_perfil_texto(uint16_t p)
{
    for (unsigned i = 0; i < N_PERFILES; i++)
        if (PERFILES[i].p == p) return PERFILES[i].t;
    return p ? "disco de un tipo desconocido" : "ninguno";
}

uint32_t mmc_perfil_clase(uint16_t p)
{
    for (unsigned i = 0; i < N_PERFILES; i++)
        if (PERFILES[i].p == p) return PERFILES[i].c;
    return 0;
}

static int perfil_graba(uint16_t p)
{
    for (unsigned i = 0; i < N_PERFILES; i++)
        if (PERFILES[i].p == p) return PERFILES[i].graba;
    return 0;
}

void mmc_clases_texto(uint32_t c, char *t, unsigned cabe)
{
    static const char *const n[] = { "CD", "CD-R", "CD-RW", "DVD", "DVD-R", "DVD-RW", "DVD-R DL", "DVD+R", "DVD+RW",
                                     "DVD+R DL", "DVD-RAM", "Blu-ray", "BD-R", "BD-RE" };
    unsigned k = 0;
    t[0] = 0;
    for (unsigned i = 0; i < sizeof n / sizeof n[0]; i++)
        if (c & (1u << i)) {
            int w = snprintf(t + k, cabe - k, "%s%s", k ? ", " : "", n[i]);
            if (w < 0 || (unsigned)w >= cabe - k) break;
            k += (unsigned)w;
        }
    if (!k) snprintf(t, cabe, "nada");
}

const char *mmc_error_texto(int e)
{
    switch (e) {
    case MG_BIEN: return "Hecho";
    case MG_SIN_UNIDAD: return "No hay grabadora, o no contesta.";
    case MG_SIN_DISCO: return "No hay ningún disco en la unidad.";
    case MG_BANDEJA: return "La bandeja está abierta. Ciérrela con el disco dentro.";
    case MG_NO_VACIO: return "El disco no está vacío. No se ha tocado.";
    case MG_NO_GRABA: return "Esta unidad no puede grabar este disco.";
    case MG_NO_CABE: return "La imagen no cabe en este disco.";
    case MG_CORTE: return "Se ha cortado el chorro de datos a la grabadora (buffer underrun). El disco no vale.";
    case MG_DISCO_MAL: return "El disco ha dado un error al grabarlo o al leerlo: puede estar defectuoso o sucio.";
    case MG_FALLO: return "La grabadora ha dicho que no.";
    case MG_DISTINTO: return "Se ha grabado, pero al leerlo no es igual que la imagen.";
    case MG_IMAGEN: return "No se puede leer la imagen.";
    case MG_NO_BORRABLE: return "Este disco no se puede borrar: no es regrabable.";
    case MG_CAMBIADO: return "Han cambiado o sacado el disco a mitad.";
    }
    return "Error desconocido.";
}

void mmc_sentido_texto(const uint8_t s[18], char *t, unsigned cabe)
{
    int k = s[2] & 15, a = s[12], q = s[13];
    const char *x = NULL;
    if (k == 2 && a == 0x3A) x = q == 2 ? "la bandeja está abierta" : "no hay disco";
    else if (k == 2 && a == 0x04 && q == 1) x = "el disco se está poniendo en marcha";
    else if (k == 2 && a == 0x04 && q == 4) x = "está formateando";
    else if (k == 2 && a == 0x04 && q == 7) x = "está ocupada con otra cosa";
    else if (k == 2 && a == 0x04 && q == 8) x = "está acabando de escribir";
    else if (k == 2 && a == 0x30) x = "no entiende el disco";
    else if (k == 3 && a == 0x0C && q == 9) x = "se ha cortado el chorro de datos (pérdida de flujo)";
    else if (k == 3 && a == 0x0C) x = "error al escribir";
    else if (k == 3 && a == 0x11) x = "error al leer";
    else if (k == 3 && a == 0x73) x = "error de la zona de calibración o de memoria del disco (PMA/PCA)";
    else if (k == 3) x = "error del disco";
    else if (k == 4) x = "avería de la unidad";
    else if (k == 5 && a == 0x20) x = "no conoce la orden";
    else if (k == 5 && a == 0x21) x = "dirección fuera del disco o no escribible";
    else if (k == 5 && a == 0x24) x = "algo mal en la orden";
    else if (k == 5 && a == 0x26) x = "algo mal en los parámetros";
    else if (k == 5 && a == 0x30) x = "este disco no vale para esto";
    else if (k == 5 && a == 0x64) x = "modo de pista no válido";
    else if (k == 5 && a == 0x6F) x = "disco protegido";
    else if (k == 5 && a == 0x72) x = "error al cerrar la sesión";
    else if (k == 5) x = "no se puede hacer";
    else if (k == 6 && a == 0x28) x = "han cambiado el disco";
    else if (k == 6 && a == 0x29) x = "la unidad se ha reiniciado";
    else if (k == 6) x = "aviso de la unidad";
    else if (k == 7) x = "el disco está protegido contra escritura";
    else if (k == 0xB) x = "orden abandonada";
    snprintf(t, cabe, "%s (clave %X, %02X/%02X)", x ? x : "error", (unsigned)k, (unsigned)a, (unsigned)q);
}

static void motivo_sentido(mmc_unidad *u, const char *que)
{
    char s[120];
    mmc_sentido_texto(u->sentido, s, sizeof s);
    snprintf(u->motivo, sizeof u->motivo, "%s: %s", que, s);
}

/* lo que ha pasado con una orden que no ha ido bien, en MG_ */
static int clasifica(mmc_unidad *u, int r, const char *que)
{
    if (r < 0) { snprintf(u->motivo, sizeof u->motivo, "%s: la unidad no contesta", que); return MG_SIN_UNIDAD; }
    motivo_sentido(u, que);
    if (clave(u) == 2 && asc(u) == 0x3A) return ascq(u) == 2 ? MG_BANDEJA : MG_SIN_DISCO;
    if (clave(u) == 6 && asc(u) == 0x28) return MG_CAMBIADO;
    if (clave(u) == 3 && asc(u) == 0x0C && ascq(u) == 9) return MG_CORTE;
    if (clave(u) == 3) return MG_DISCO_MAL;
    if (clave(u) == 7) return MG_NO_GRABA;
    return MG_FALLO;
}

/* ------------------------------------------------------------------ órdenes */
static int tur(mmc_unidad *u)
{
    uint8_t c[12] = { 0x00 };
    return mmc_paquete(u, c, 12, 0, NULL, 0, 10000, NULL);
}

/* espera a que la unidad esté lista (para lo que se ha mandado con «Immed»):
 * mientras dice «espere» (02/04/xx) o avisa (06/xx), sigue mirando. Si pr,
 * el progreso que da en su sentido (SKSV) */
static int espera_lista(mmc_unidad *u, uint32_t plazo, int fase, mmc_progreso_fn pr, void *yo)
{
    uint64_t t0 = ahora_ms();
    int avisos = 0;
    for (;;) {
        int r = tur(u);
        if (r == 0) return MG_BIEN;
        if (r < 0) return clasifica(u, r, "esperando a la unidad");
        if (clave(u) == 2 && asc(u) == 0x04) {
            if ((u->sentido[15] & 0x80) && pr) pr(yo, fase, be16(u->sentido + 16), 65536);
        } else if (clave(u) == 6 && avisos < 8) {
            avisos++;          /* (un aviso de «ha cambiado algo» se da una vez: se lee y se sigue) */
            continue;
        } else if (clave(u) == 2 && asc(u) == 0x3A) {
            return clasifica(u, r, "esperando a la unidad");
        } else if (clave(u) != 2) {
            return clasifica(u, r, "esperando a la unidad");
        }
        if (ahora_ms() - t0 > plazo) {
            motivo_sentido(u, "la unidad no acaba");
            return MG_FALLO;
        }
        duerme_ms(100);
    }
}

int mmc_pregunta(mmc_unidad *u)
{
    uint8_t c[12], d[8192];
    uint32_t h = 0, largo, i;
    memset(&u->info, 0, sizeof u->info);
    memset(c, 0, sizeof c);
    c[0] = 0x12;                                        /* INQUIRY */
    c[4] = 36;
    memset(d, 0, 36);
    if (mmc_paquete(u, c, 12, 1, d, 36, 10000, &h) != 0) { clasifica(u, -1, "INQUIRY"); return MG_SIN_UNIDAD; }
    memcpy(u->info.fabricante, d + 8, 8);
    memcpy(u->info.modelo, d + 16, 16);
    memcpy(u->info.version, d + 32, 4);
    for (char *s = u->info.fabricante; s; s = s == u->info.fabricante ? u->info.modelo : s == u->info.modelo ? u->info.version : NULL) {
        int n = (int)strlen(s);
        for (int k = 0; k < n; k++) if ((unsigned char)s[k] < 32 || (unsigned char)s[k] > 126) s[k] = ' ';
        while (n > 0 && s[n - 1] == ' ') s[--n] = 0;
    }
    /* GET CONFIGURATION, todos los rasgos (RT = 0) desde el 0 */
    memset(c, 0, sizeof c);
    c[0] = 0x46;
    pon16(c + 7, sizeof d);
    memset(d, 0, sizeof d);
    if (mmc_paquete(u, c, 12, 1, d, sizeof d, 10000, &h) != 0 || h < 8) {
        /* una unidad de antes de MMC-2: no dice nada; se da por un lector de CD */
        u->info.lee = MS_CD;
        u->sabe = 1;
        return MG_BIEN;
    }
    largo = be32(d) + 4;
    if (largo > h) largo = h;
    if (largo > sizeof d) largo = sizeof d;
    for (i = 8; i + 4 <= largo;) {
        uint32_t cod = be16(d + i), n = d[i + 3];
        const uint8_t *f = d + i + 4;
        if (i + 4 + n > largo) break;
        u->info.mmc_rasgos++;
        if (cod == 0x0000) {
            for (uint32_t k = 0; k + 4 <= n; k += 4) {
                uint16_t p = (uint16_t)be16(f + k);
                if (u->info.n_perfiles < 32) u->info.perfiles[u->info.n_perfiles++] = p;
                u->info.lee |= mmc_perfil_clase(p);
                if (perfil_graba(p)) u->info.graba |= mmc_perfil_clase(p);
            }
        } else if (cod == 0x002D && n >= 4) {           /* CD Track at Once */
            u->info.cd_tao = 1;
            if (f[0] & 0x40) u->info.cd_buf = 1;
            if (f[0] & 0x04) u->info.cd_prueba = 1;
        } else if (cod == 0x002E && n >= 4) {           /* CD Mastering */
            if (f[0] & 0x20) u->info.cd_sao = 1;
            if (f[0] & 0x40) u->info.cd_buf = 1;
            if (f[0] & 0x04) u->info.cd_prueba = 1;
        } else if (cod == 0x002F && n >= 4) {           /* DVD-R/-RW Write */
            if (f[0] & 0x40) u->info.dvdr_buf = 1;
            if (f[0] & 0x04) u->info.dvdr_prueba = 1;
        }
        i += 4 + n;
    }
    /* lo que lee: también lo de abajo (quien lee DVD lee CD) */
    if (u->info.lee & (MS_CDR | MS_CDRW)) u->info.lee |= MS_CD;
    if (u->info.lee & (MS_DVDR | MS_DVDRW | MS_DVDPR | MS_DVDPRW | MS_DVDRDL | MS_DVDPRDL | MS_DVDRAM)) u->info.lee |= MS_DVD;
    if (u->info.lee & (MS_BDR | MS_BDRE)) u->info.lee |= MS_BD;
    u->sabe = 1;
    return MG_BIEN;
}

int mmc_lee(mmc_unidad *u, uint32_t lba, uint32_t n, void *d)
{
    uint8_t c[12];
    uint32_t h;
    int r = 0;
    while (n) {
        uint32_t k = n > MAX_VEZ ? MAX_VEZ : n;
        memset(c, 0, sizeof c);
        c[0] = 0x28;                                    /* READ(10) */
        pon32(c + 2, lba);
        pon16(c + 7, k);
        for (int vez = 0; vez < 3; vez++) {
            r = mmc_paquete(u, c, 12, 1, d, k * SECTOR, PLAZO_ORDEN, &h);
            if (r == 0) break;
            if (r < 0 || clave(u) == 5 || (clave(u) == 2 && asc(u) == 0x3A)) break;
            duerme_ms(50);
        }
        if (r != 0) return clasifica(u, r, "al leer el disco");
        lba += k;
        n -= k;
        d = (uint8_t *)d + k * SECTOR;
    }
    return MG_BIEN;
}

/* el nombre del volumen de ISO 9660 (o de Joliet, que lo da entero) */
static void nombre_iso(const uint8_t *s, int joliet, char *t, unsigned cabe)
{
    unsigned k = 0;
    if (joliet) {
        for (int i = 0; i < 32 && k + 4 < cabe; i += 2) {
            uint32_t c = be16(s + 40 + i);
            if (!c) break;
            if (c < 0x80) t[k++] = (char)c;
            else if (c < 0x800) { t[k++] = (char)(0xC0 | c >> 6); t[k++] = (char)(0x80 | (c & 63)); }
            else { t[k++] = (char)(0xE0 | c >> 12); t[k++] = (char)(0x80 | ((c >> 6) & 63)); t[k++] = (char)(0x80 | (c & 63)); }
        }
    } else
        for (int i = 0; i < 32 && k + 1 < cabe; i++) t[k++] = (char)s[40 + i];
    t[k] = 0;
    while (k > 0 && t[k - 1] == ' ') t[--k] = 0;
}

/* ¿tiene un sistema de archivos? (ISO 9660 en el 16, o la marca de UDF) */
static int mira_datos(mmc_unidad *u, struct mmc_disco *d)
{
    static uint8_t s[SECTOR * 4];
    if (mmc_lee(u, 16, 4, s) != MG_BIEN) return 0;
    if (!memcmp(s + 1, "CD001", 5) && s[0] == 1) {
        nombre_iso(s, 0, d->volumen, sizeof d->volumen);
        for (int i = 1; i < 4; i++) {
            const uint8_t *v = s + i * SECTOR;
            if (v[0] == 255 || memcmp(v + 1, "CD001", 5)) break;
            if (v[0] == 2 && v[88] == 0x25 && v[89] == 0x2F && (v[90] == 0x40 || v[90] == 0x43 || v[90] == 0x45))
                nombre_iso(v, 1, d->volumen, sizeof d->volumen);
        }
        return 1;
    }
    for (int i = 0; i < 4; i++)
        if (!memcmp(s + i * SECTOR + 1, "BEA01", 5) || !memcmp(s + i * SECTOR + 1, "NSR0", 4)) return 1;
    return 0;
}

int mmc_mira_disco(mmc_unidad *u, struct mmc_disco *d)
{
    uint8_t c[12], b[48];
    uint32_t h;
    int r, vueltas = 0;
    memset(d, 0, sizeof *d);
    d->tipo = "ninguno";
    if (!u->sabe && mmc_pregunta(u) != MG_BIEN) return MG_SIN_UNIDAD;
    for (;;) {
        r = tur(u);
        if (r < 0) { clasifica(u, r, "TEST UNIT READY"); d->bandeja = MB_NADA; return MG_SIN_UNIDAD; }
        if (r == 0) break;
        if (clave(u) == 2 && asc(u) == 0x3A) {
            d->bandeja = ascq(u) == 2 ? MB_ABIERTA : MB_SIN_DISCO;
            return MG_BIEN;
        }
        if ((clave(u) == 6 || (clave(u) == 2 && asc(u) == 0x04)) && vueltas++ < 80) { duerme_ms(100); continue; }
        if (clave(u) == 2 && asc(u) == 0x04) { d->bandeja = MB_PREPARANDOSE; return MG_BIEN; }
        if (clave(u) == 2 && asc(u) == 0x30) { d->bandeja = MB_CON_DISCO; d->tipo = "disco que la unidad no entiende"; return MG_BIEN; }
        d->bandeja = MB_PREPARANDOSE;
        return MG_BIEN;
    }
    d->bandeja = MB_CON_DISCO;
    /* el perfil de ahora: la cabecera de GET CONFIGURATION */
    memset(c, 0, sizeof c);
    c[0] = 0x46;
    c[1] = 1;
    pon16(c + 7, 8);
    memset(b, 0, sizeof b);
    if (mmc_paquete(u, c, 12, 1, b, 8, 10000, &h) == 0) d->perfil = (uint16_t)be16(b + 6);
    d->tipo = mmc_perfil_texto(d->perfil);
    d->clase = mmc_perfil_clase(d->perfil);
    d->la_graba = perfil_graba(d->perfil) && (u->info.graba & d->clase);
    d->sobrescribible = d->perfil == 0x12 || d->perfil == 0x13 || d->perfil == 0x1A || d->perfil == 0x2A || d->perfil == 0x43;
    d->borrable = d->sobrescribible || d->perfil == 0x0A || d->perfil == 0x14;
    /* READ DISC INFORMATION */
    memset(c, 0, sizeof c);
    c[0] = 0x51;
    pon16(c + 7, 34);
    memset(b, 0, sizeof b);
    if (mmc_paquete(u, c, 12, 1, b, 34, 10000, &h) == 0 && h >= 12) {
        int st = b[2] & 3;
        d->estado = st == 0 ? MD_VACIO : st == 1 ? MD_ABIERTO : st == 2 ? MD_CERRADO : MD_SOBRESCRIBIBLE;
        if (b[2] & 0x10) d->borrable = 1;
        d->sesiones = b[4] | (uint32_t)b[9] << 8;
        d->pistas = b[6] | (uint32_t)b[11] << 8;
    } else
        d->estado = MD_CERRADO;         /* (un disco prensado no siempre la contesta) */
    if (d->sobrescribible) d->estado = MD_SOBRESCRIBIBLE;
    /* lo que cabe: la información de la última pista (la «invisible» de un disco vacío) */
    if (d->estado == MD_VACIO || d->estado == MD_ABIERTO) {
        memset(c, 0, sizeof c);
        c[0] = 0x52;
        c[1] = 1;
        pon32(c + 2, d->pistas ? d->pistas : 1);
        pon16(c + 7, 40);
        memset(b, 0, sizeof b);
        if (mmc_paquete(u, c, 12, 1, b, 40, 10000, &h) == 0 && h >= 28) d->libres = be32(b + 16);
    }
    if (d->sobrescribible) {
        /* READ FORMAT CAPACITIES: ¿formateado?, y cuánto */
        memset(c, 0, sizeof c);
        c[0] = 0x23;
        pon16(c + 7, 44);
        memset(b, 0, sizeof b);
        if (mmc_paquete(u, c, 12, 1, b, 44, 10000, &h) == 0 && h >= 12) {
            d->sin_formato = (b[8] & 3) == 1;
            d->libres = be32(b + 4);
        }
    }
    /* READ CAPACITY: lo que se lee */
    memset(c, 0, sizeof c);
    c[0] = 0x25;
    memset(b, 0, sizeof b);
    if (d->estado != MD_VACIO && mmc_paquete(u, c, 12, 1, b, 8, 10000, &h) == 0 && h >= 8) d->capacidad = be32(b) + 1;
    if (d->estado == MD_CERRADO || d->estado == MD_ABIERTO) d->usados = d->capacidad;
    if (d->estado != MD_VACIO && !(d->sobrescribible && d->sin_formato)) d->con_datos = mira_datos(u, d);
    if (d->sobrescribible && d->con_datos) d->usados = d->capacidad;
    return MG_BIEN;
}

int mmc_bandeja(mmc_unidad *u, int sacar)
{
    uint8_t c[12] = { 0x1B };
    int r;
    c[4] = sacar ? 0x02 : 0x03;                         /* LoEj, y Start para meterla */
    r = mmc_paquete(u, c, 12, 0, NULL, 0, 20000, NULL);
    return r ? clasifica(u, r, sacar ? "al sacar la bandeja" : "al meter la bandeja") : MG_BIEN;
}

int mmc_bloquea(mmc_unidad *u, int si)
{
    uint8_t c[12] = { 0x1E };
    c[4] = si ? 1 : 0;
    return mmc_paquete(u, c, 12, 0, NULL, 0, 10000, NULL) ? MG_FALLO : MG_BIEN;
}

/* SYNCHRONIZE CACHE con Immed, y esperar */
static int vacia(mmc_unidad *u, mmc_progreso_fn pr, void *yo)
{
    uint8_t c[12] = { 0x35, 0x02 };
    int r = mmc_paquete(u, c, 12, 0, NULL, 0, PLAZO_ORDEN, NULL);
    if (r != 0) {
        /* (alguna no sabe Immed aquí: sin él) */
        c[1] = 0;
        r = mmc_paquete(u, c, 12, 0, NULL, 0, PLAZO_LARGO, NULL);
        if (r != 0 && !(clave(u) == 2 && asc(u) == 0x04)) return clasifica(u, r, "al acabar de escribir (SYNCHRONIZE CACHE)");
    }
    return espera_lista(u, PLAZO_LARGO, MF_CIERRA, pr, yo);
}

/* CLOSE TRACK/SESSION: «función» 1 la pista, 2 la sesión, 6 el disco (DVD+R, BD-R) */
static int cierra(mmc_unidad *u, int funcion, uint32_t pista, mmc_progreso_fn pr, void *yo)
{
    uint8_t c[12] = { 0x5B, 0x01 };
    int r;
    c[2] = (uint8_t)funcion;
    pon16(c + 4, pista);
    r = mmc_paquete(u, c, 12, 0, NULL, 0, PLAZO_ORDEN, NULL);
    if (r != 0) return clasifica(u, r, funcion == 1 ? "al cerrar la pista" : "al cerrar el disco");
    return espera_lista(u, PLAZO_LARGO, MF_CIERRA, pr, yo);
}

/* la página de escritura (05h): MODE SENSE, cambiarla y MODE SELECT */
static int pagina05(mmc_unidad *u, int tipo, int modo_pista, int bloque, int bufe)
{
    uint8_t c[12], b[8 + 64];
    uint32_t h = 0, n;
    int r;
    memset(c, 0, sizeof c);
    c[0] = 0x5A;
    c[2] = 0x05;
    pon16(c + 7, sizeof b);
    memset(b, 0, sizeof b);
    r = mmc_paquete(u, c, 12, 1, b, sizeof b, 10000, &h);
    if (r != 0 || h < 8 + 2) return clasifica(u, r ? r : 1, "al leer la página de escritura (MODE SENSE 05h)");
    {
        uint32_t desc = be16(b + 6);
        if (desc) { memmove(b + 8, b + 8 + desc, sizeof b - 8 - desc); }
    }
    n = (uint32_t)b[9] + 2;
    if (n < 0x34 || n > 64) n = 0x34;
    memset(b, 0, 8);
    b[8] = 0x05;                                        /* (sin PS) */
    b[9] = (uint8_t)(n - 2);
    b[10] = (uint8_t)((bufe ? 0x40 : 0) | (tipo & 0x0F));
    b[11] = (uint8_t)(modo_pista & 0x0F);               /* una sesión: el disco queda cerrado (multisesión 00b) */
    b[12] = (uint8_t)(bloque & 0x0F);
    b[13] = 0;                                          /* (el tamaño del enlace) */
    b[15] = 0;
    b[16] = 0;                                          /* el formato de la sesión: CD-DA o CD-ROM */
    pon32(b + 18, 0);                                   /* (el tamaño de paquete) */
    pon16(b + 22, 150);                                 /* (la pausa del sonido, la de serie) */
    memset(c, 0, sizeof c);
    c[0] = 0x55;
    c[1] = 0x10;                                        /* PF */
    pon16(c + 7, 8 + n);
    r = mmc_paquete(u, c, 12, 2, b, 8 + n, 10000, NULL);
    if (r != 0) return clasifica(u, r, "al poner la página de escritura (MODE SELECT 05h)");
    return MG_BIEN;
}

static void a_msf(int32_t lba, uint8_t *m)
{
    uint32_t l = (uint32_t)(lba + 150);
    m[0] = (uint8_t)(l / (60 * 75));
    m[1] = (uint8_t)(l / 75 % 60);
    m[2] = (uint8_t)(l % 75);
}

/* el pliego del disco de una vez: un CD de datos de una pista (modo 1, 2048) */
static int pliego(mmc_unidad *u, uint32_t sectores)
{
    uint8_t p[32], c[12];
    int r;
    memset(p, 0, sizeof p);
    /* la entrada (la genera la unidad: 14h), en el -150 */
    p[0] = 0x41; p[1] = 0x00; p[2] = 0x00; p[3] = 0x14; a_msf(-150, p + 5);
    /* la pista 1, índice 0 (el hueco: lo manda el equipo, 10h) en el -150 */
    p[8] = 0x41; p[9] = 0x01; p[10] = 0x00; p[11] = 0x10; a_msf(-150, p + 13);
    /* la pista 1, índice 1, en el 0 */
    p[16] = 0x41; p[17] = 0x01; p[18] = 0x01; p[19] = 0x10; a_msf(0, p + 21);
    /* la salida (AAh), donde acaba */
    p[24] = 0x41; p[25] = 0xAA; p[26] = 0x01; p[27] = 0x14; a_msf((int32_t)sectores, p + 29);
    memset(c, 0, sizeof c);
    c[0] = 0x5D;
    c[6] = 0; c[7] = 0; c[8] = sizeof p;
    r = mmc_paquete(u, c, 12, 2, p, sizeof p, 10000, NULL);
    if (r != 0) return clasifica(u, r, "al mandar el pliego (SEND CUE SHEET)");
    return MG_BIEN;
}

/* lo de dentro de la grabación: escribir «total» sectores desde «lba» (la
 * imagen, luego ceros hasta «total»), con los reintentos de «espere» */
typedef struct {
    mmc_lee_fn lee;
    void *yo_lee;
    uint64_t octetos;
    sha256_ctx sha;
    mmc_progreso_fn pr;
    void *yo_pr;
} trabajo;

static int escribe(mmc_unidad *u, trabajo *t, int32_t lba, uint32_t total, int de_la_imagen, uint64_t *desde, int fase)
{
    static uint8_t b[MAX_VEZ * SECTOR];
    uint8_t c[12];
    uint32_t hechos = 0, vez = u->bloques_vez ? u->bloques_vez : MAX_VEZ;
    if (vez > MAX_VEZ) vez = MAX_VEZ;
    while (hechos < total) {
        uint32_t k = total - hechos > vez ? vez : total - hechos;
        uint32_t oct = k * SECTOR;
        uint64_t t0;
        int r;
        memset(b, 0, oct);
        if (de_la_imagen && *desde < t->octetos) {
            uint64_t n = t->octetos - *desde;
            if (n > oct) n = oct;
            if (t->lee(t->yo_lee, *desde, b, (uint32_t)n) != 0) { motivo(u, "no se puede leer la imagen"); return MG_IMAGEN; }
            sha256_suma(&t->sha, b, n);
        }
        memset(c, 0, sizeof c);
        c[0] = 0x2A;                                    /* WRITE(10) */
        pon32(c + 2, (uint32_t)lba);
        pon16(c + 7, k);
        t0 = ahora_ms();
        for (;;) {
            r = mmc_paquete(u, c, 12, 2, b, oct, PLAZO_ORDEN, NULL);
            if (r == 0) break;
            /* «espere, que tengo la memoria llena» (02/04/08, 02/04/07): otra vez */
            if (r > 0 && clave(u) == 2 && asc(u) == 0x04 && (ascq(u) == 8 || ascq(u) == 7 || ascq(u) == 1) && ahora_ms() - t0 < 120000) {
                u->reintentos++;
                duerme_ms(10);
                continue;
            }
            return clasifica(u, r, "al escribir");
        }
        if (de_la_imagen) *desde += oct;
        hechos += k;
        lba += (int32_t)k;
        if (t->pr && de_la_imagen) t->pr(t->yo_pr, fase, *desde > t->octetos ? t->octetos : *desde, t->octetos);
    }
    return MG_BIEN;
}

static uint32_t redondea(uint32_t n, uint32_t m) { return (n + m - 1) / m * m; }

static int nwa(mmc_unidad *u, uint32_t pista, uint32_t *dir)
{
    uint8_t c[12], b[40];
    uint32_t h;
    memset(c, 0, sizeof c);
    c[0] = 0x52;
    c[1] = 1;
    pon32(c + 2, pista ? pista : 1);
    pon16(c + 7, 40);
    memset(b, 0, sizeof b);
    if (mmc_paquete(u, c, 12, 1, b, 40, 10000, &h) != 0 || h < 16) return clasifica(u, 1, "al pedir dónde se escribe (READ TRACK INFORMATION)");
    *dir = (b[7] & 1) ? be32(b + 12) : 0;
    return MG_BIEN;
}

/* FORMAT UNIT de un sobrescribible: el formato de READ FORMAT CAPACITIES que vale */
static int formatea(mmc_unidad *u, uint16_t perfil, mmc_progreso_fn pr, void *yo)
{
    uint8_t c[12], b[8 + 8 * 32], p[12];
    uint32_t h = 0, n, i;
    int r, elegido = -1;
    memset(c, 0, sizeof c);
    c[0] = 0x23;
    pon16(c + 7, sizeof b);
    memset(b, 0, sizeof b);
    if (mmc_paquete(u, c, 12, 1, b, sizeof b, 10000, &h) != 0 || h < 12) return clasifica(u, 1, "al pedir los formatos (READ FORMAT CAPACITIES)");
    n = b[3];
    if (12 + n - 8 > h) n = h > 12 ? h - 12 + 8 : 8;
    /* los formatos, detrás de la capacidad de ahora (desde el 12) */
    for (i = 12; i + 8 <= 4 + n && i + 8 <= sizeof b; i += 8) {
        int tipo = b[i + 4] >> 2;
        if ((perfil == 0x1A || perfil == 0x2A) && tipo == 0x26) { elegido = (int)i; break; }
        if (perfil == 0x43 && (tipo == 0x30 || tipo == 0x00)) { elegido = (int)i; break; }
        if ((perfil == 0x12 || perfil == 0x13) && tipo == 0x00 && elegido < 0) elegido = (int)i;
    }
    if (elegido < 0) { motivo(u, "la unidad no ofrece un formato para este disco"); return MG_FALLO; }
    memset(p, 0, sizeof p);
    p[1] = 0x82;                                        /* FOV e Immed */
    p[3] = 8;
    memcpy(p + 4, b + elegido, 8);
    memset(c, 0, sizeof c);
    c[0] = 0x04;
    c[1] = 0x11;                                        /* FmtData, código 001b */
    r = mmc_paquete(u, c, 6, 2, p, sizeof p, PLAZO_ORDEN, NULL);
    if (r != 0) return clasifica(u, r, "al formatear (FORMAT UNIT)");
    return espera_lista(u, PLAZO_LARGO, MF_FORMATEA, pr, yo);
}

static void velocidad(mmc_unidad *u, const struct mmc_disco *d)
{
    uint8_t c[12];
    if (!u->velocidad) return;
    memset(c, 0, sizeof c);
    c[0] = 0xBB;                                        /* SET CD SPEED: leer lo más, escribir lo pedido */
    pon16(c + 2, 0xFFFF);
    pon16(c + 4, u->velocidad > 0xFFFF ? 0xFFFF : u->velocidad);
    if (d->clase & (MS_CDR | MS_CDRW)) { mmc_paquete(u, c, 12, 0, NULL, 0, 10000, NULL); return; }
    {
        /* SET STREAMING (DVD y BD): de 0 al final, a esa velocidad */
        uint8_t p[28];
        memset(p, 0, sizeof p);
        pon32(p + 8, d->libres ? d->libres - 1 : 0x7FFFFFFF);
        pon32(p + 12, u->velocidad);
        pon32(p + 16, 1000);
        pon32(p + 20, u->velocidad);
        pon32(p + 24, 1000);
        memset(c, 0, sizeof c);
        c[0] = 0xB6;
        pon16(c + 9, sizeof p);
        mmc_paquete(u, c, 12, 2, p, sizeof p, 10000, NULL);
    }
}

int mmc_graba(mmc_unidad *u, mmc_lee_fn lee, void *yo_lee, uint64_t octetos, mmc_progreso_fn pr, void *yo_pr, uint8_t sha[32])
{
    struct mmc_disco d;
    trabajo t;
    uint32_t sectores, total, dir = 0;
    uint64_t desde = 0;
    int r;
    u->motivo[0] = 0;
    u->reintentos = 0;
    u->modo_usado[0] = 0;
    if (octetos == 0) { motivo(u, "la imagen está vacía"); return MG_IMAGEN; }
    if (pr) pr(yo_pr, MF_PREPARA, 0, octetos);
    r = mmc_mira_disco(u, &d);
    if (r != MG_BIEN) return r;
    if (d.bandeja == MB_ABIERTA) return MG_BANDEJA;
    if (d.bandeja != MB_CON_DISCO) return MG_SIN_DISCO;
    if (!d.la_graba) { snprintf(u->motivo, sizeof u->motivo, "el disco es un %s y esta unidad no lo graba", d.tipo); return MG_NO_GRABA; }
    /* lo que no se toca: un disco con algo (o un sobrescribible con datos) */
    if (d.sobrescribible ? d.con_datos : d.estado != MD_VACIO) {
        snprintf(u->motivo, sizeof u->motivo, "el %s ya tiene algo grabado%s%s%s", d.tipo,
                 d.volumen[0] ? " («" : "", d.volumen, d.volumen[0] ? "»)" : "");
        return MG_NO_VACIO;
    }
    if (octetos > (uint64_t)0xFFFFFFF0u * SECTOR) return MG_NO_CABE;
    sectores = (uint32_t)((octetos + SECTOR - 1) / SECTOR);
    memset(&t, 0, sizeof t);
    t.lee = lee; t.yo_lee = yo_lee; t.octetos = octetos; t.pr = pr; t.yo_pr = yo_pr;
    sha256_empieza(&t.sha);
    if (d.clase & (MS_CDR | MS_CDRW)) {
        int sao = u->info.cd_sao && !u->forzar_tao;
        if (!sao && !u->info.cd_tao) { motivo(u, "la unidad no dice cómo graba los CD (ni SAO ni TAO)"); return MG_NO_GRABA; }
        total = sectores < 300 ? 300 : sectores;        /* una pista de CD, de 4 s como poco */
        if (!sao) total += 150;                         /* pista a pista: 300 KB de relleno, por la lectura anticipada */
        if (d.libres && total > d.libres) { snprintf(u->motivo, sizeof u->motivo, "hacen falta %u sectores y caben %u", total, d.libres); return MG_NO_CABE; }
        mmc_bloquea(u, 1);
        velocidad(u, &d);
        if (sao) {
            snprintf(u->modo_usado, sizeof u->modo_usado, "disco de una vez (SAO)");
            r = pagina05(u, 2, 4, 8, u->info.cd_buf);
            if (r == MG_BIEN) r = pliego(u, total);
            if (r == MG_BIEN) r = escribe(u, &t, -150, 150, 0, &desde, MF_GRABA);
            if (r == MG_BIEN) r = escribe(u, &t, 0, total, 1, &desde, MF_GRABA);
            if (r == MG_BIEN) { if (pr) pr(yo_pr, MF_CIERRA, 0, 0); r = vacia(u, pr, yo_pr); }
        } else {
            snprintf(u->modo_usado, sizeof u->modo_usado, "pista a pista (TAO)");
            r = pagina05(u, 1, 4, 8, u->info.cd_buf);
            if (r == MG_BIEN) r = nwa(u, d.pistas, &dir);
            if (r == MG_BIEN) r = escribe(u, &t, (int32_t)dir, total, 1, &desde, MF_GRABA);
            if (r == MG_BIEN) { if (pr) pr(yo_pr, MF_CIERRA, 0, 0); r = vacia(u, pr, yo_pr); }
            if (r == MG_BIEN) r = cierra(u, 1, d.pistas ? d.pistas : 1, pr, yo_pr);
            if (r == MG_BIEN) r = cierra(u, 2, 0, pr, yo_pr);
        }
    } else if (d.clase & (MS_DVDR | MS_DVDRW | MS_DVDRDL) && !d.sobrescribible) {
        total = redondea(sectores, 16);
        if (d.libres && total > d.libres) { snprintf(u->motivo, sizeof u->motivo, "hacen falta %u sectores y caben %u", total, d.libres); return MG_NO_CABE; }
        mmc_bloquea(u, 1);
        velocidad(u, &d);
        snprintf(u->modo_usado, sizeof u->modo_usado, "disco de una vez (DAO)");
        r = pagina05(u, 2, 5, 8, u->info.dvdr_buf);
        if (r == MG_BIEN) {
            uint8_t c[12] = { 0x53 };
            pon32(c + 5, total);                        /* RESERVE TRACK: lo que mide */
            int q = mmc_paquete(u, c, 12, 0, NULL, 0, PLAZO_ORDEN, NULL);
            if (q != 0) r = clasifica(u, q, "al reservar la pista (RESERVE TRACK)");
        }
        if (r == MG_BIEN) r = escribe(u, &t, 0, total, 1, &desde, MF_GRABA);
        if (r == MG_BIEN) { if (pr) pr(yo_pr, MF_CIERRA, 0, 0); r = vacia(u, pr, yo_pr); }
    } else if (d.clase & (MS_DVDPR | MS_DVDPRDL | MS_BDR)) {
        total = redondea(sectores, d.clase & MS_BDR ? 32 : 16);
        if (d.libres && total > d.libres) { snprintf(u->motivo, sizeof u->motivo, "hacen falta %u sectores y caben %u", total, d.libres); return MG_NO_CABE; }
        mmc_bloquea(u, 1);
        velocidad(u, &d);
        snprintf(u->modo_usado, sizeof u->modo_usado, "seguido y cerrado");
        r = nwa(u, d.pistas, &dir);
        if (r == MG_BIEN) r = escribe(u, &t, (int32_t)dir, total, 1, &desde, MF_GRABA);
        if (r == MG_BIEN) { if (pr) pr(yo_pr, MF_CIERRA, 0, 0); r = vacia(u, pr, yo_pr); }
        if (r == MG_BIEN) r = cierra(u, 1, d.pistas ? d.pistas : 1, pr, yo_pr);
        if (r == MG_BIEN) r = cierra(u, 6, 0, pr, yo_pr);
    } else if (d.sobrescribible) {
        total = redondea(sectores, d.clase & MS_BDRE ? 32 : 16);
        mmc_bloquea(u, 1);
        r = MG_BIEN;
        if (d.sin_formato) {
            if (pr) pr(yo_pr, MF_FORMATEA, 0, 0);
            r = formatea(u, d.perfil, pr, yo_pr);
            if (r == MG_BIEN) r = mmc_mira_disco(u, &d);
        }
        if (r == MG_BIEN && d.libres && total > d.libres) { snprintf(u->motivo, sizeof u->motivo, "hacen falta %u sectores y caben %u", total, d.libres); r = MG_NO_CABE; }
        snprintf(u->modo_usado, sizeof u->modo_usado, "sobrescribir desde el principio");
        if (r == MG_BIEN) { velocidad(u, &d); r = escribe(u, &t, 0, total, 1, &desde, MF_GRABA); }
        if (r == MG_BIEN) { if (pr) pr(yo_pr, MF_CIERRA, 0, 0); r = vacia(u, pr, yo_pr); }
        if (r == MG_BIEN && (d.perfil == 0x1A || d.perfil == 0x2A)) {
            /* DVD+RW: parar el formato de fondo y dejarlo legible en cualquier lector (errores, no: es opcional) */
            uint8_t c[12] = { 0x5B, 0x01, 0x02 };
            if (mmc_paquete(u, c, 12, 0, NULL, 0, PLAZO_ORDEN, NULL) == 0) espera_lista(u, PLAZO_LARGO, MF_CIERRA, pr, yo_pr);
        }
    } else {
        snprintf(u->motivo, sizeof u->motivo, "no se sabe grabar un %s", d.tipo);
        return MG_NO_GRABA;
    }
    mmc_bloquea(u, 0);
    if (r == MG_BIEN && sha) sha256_acaba(&t.sha, sha);
    return r;
}

int mmc_comprueba(mmc_unidad *u, mmc_lee_fn lee, void *yo_lee, uint64_t octetos, mmc_progreso_fn pr, void *yo_pr, uint8_t sha_leido[32])
{
    static uint8_t a[MAX_VEZ * SECTOR], b[MAX_VEZ * SECTOR];
    sha256_ctx s;
    uint64_t hecho = 0;
    uint32_t lba = 0;
    int r, distinto = 0;
    u->motivo[0] = 0;
    r = espera_lista(u, 120000, MF_COMPRUEBA, NULL, NULL);
    if (r != MG_BIEN) return r;
    sha256_empieza(&s);
    while (hecho < octetos) {
        uint64_t n = octetos - hecho;
        uint32_t k;
        if (n > sizeof a) n = sizeof a;
        k = (uint32_t)((n + SECTOR - 1) / SECTOR);
        r = mmc_lee(u, lba, k, a);
        if (r != MG_BIEN) {
            char m[MMC_MOTIVO + 32];
            snprintf(m, sizeof m, "%.150s (sector %u)", u->motivo, lba);
            motivo(u, m);
            return r;
        }
        if (lee(yo_lee, hecho, b, (uint32_t)n) != 0) { motivo(u, "no se puede leer la imagen"); return MG_IMAGEN; }
        sha256_suma(&s, a, n);
        if (!distinto && memcmp(a, b, n)) {
            uint32_t i = 0;
            while (i < n && a[i] == b[i]) i++;
            snprintf(u->motivo, sizeof u->motivo, "el sector %u no es igual que en la imagen (octeto %llu)", lba + i / SECTOR,
                     (unsigned long long)(hecho + i));
            distinto = 1;
        }
        hecho += n;
        lba += k;
        if (pr) pr(yo_pr, MF_COMPRUEBA, hecho, octetos);
    }
    sha256_acaba(&s, sha_leido);
    return distinto ? MG_DISTINTO : MG_BIEN;
}

int mmc_borra(mmc_unidad *u, mmc_progreso_fn pr, void *yo_pr)
{
    struct mmc_disco d;
    int r;
    u->motivo[0] = 0;
    r = mmc_mira_disco(u, &d);
    if (r != MG_BIEN) return r;
    if (d.bandeja == MB_ABIERTA) return MG_BANDEJA;
    if (d.bandeja != MB_CON_DISCO) return MG_SIN_DISCO;
    if (!d.borrable) { snprintf(u->motivo, sizeof u->motivo, "el %s no es regrabable", d.tipo); return MG_NO_BORRABLE; }
    if (!d.la_graba) { snprintf(u->motivo, sizeof u->motivo, "esta unidad no graba los %s", d.tipo); return MG_NO_GRABA; }
    if (pr) pr(yo_pr, MF_BORRA, 0, 0);
    mmc_bloquea(u, 1);
    if (d.perfil == 0x0A || d.perfil == 0x13 || d.perfil == 0x14) {
        /* CD-RW, DVD-RW: BLANK rápido (01b: lo mínimo), con Immed */
        uint8_t c[12] = { 0xA1, 0x11 };
        r = mmc_paquete(u, c, 12, 0, NULL, 0, PLAZO_ORDEN, NULL);
        r = r ? clasifica(u, r, "al borrar (BLANK)") : espera_lista(u, PLAZO_LARGO, MF_BORRA, pr, yo_pr);
    } else if (d.sin_formato) {
        r = formatea(u, d.perfil, pr, yo_pr);
    } else {
        /* DVD+RW, BD-RE, DVD-RAM formateados: sin sistema de archivos (los 64 primeros sectores, a ceros:
         * el ISO 9660 del 16 y la marca de UDF), como «blank=fast» de cdrskin */
        trabajo t;
        uint64_t desde = 0;
        memset(&t, 0, sizeof t);
        r = escribe(u, &t, 0, 64, 0, &desde, MF_BORRA);
        if (r == MG_BIEN) r = vacia(u, pr, yo_pr);
    }
    mmc_bloquea(u, 0);
    return r;
}
