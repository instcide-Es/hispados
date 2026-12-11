/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/mmc_modelo.c - una grabadora de mentira para
 * las pruebas (docs/64/HISPA-64.md, sección 76; mmc_modelo.h). Contesta
 * como dice MMC-6 y es estricta: lo que una unidad de verdad rechazaría,
 * aquí también se rechaza, con su sentido. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mmc_modelo.h"

#define SECTOR 2048u
#define TROZO 32u

static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void pon16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void pon32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

static int es_cd(uint16_t p) { return p >= 0x08 && p <= 0x0A; }
static int es_dvdr(uint16_t p) { return p == 0x11 || p == 0x14 || p == 0x15 || p == 0x16; }
static int es_seguido(uint16_t p) { return p == 0x1B || p == 0x2B || p == 0x41; }
static int es_sobre(uint16_t p) { return p == 0x12 || p == 0x13 || p == 0x1A || p == 0x2A || p == 0x43; }
static int de_solo_leer(uint16_t p) { return p == 0x08 || p == 0x10 || p == 0x40; }

static int sentido(uint8_t *s, int clave, int asc, int ascq)
{
    memset(s, 0, 18);
    s[0] = 0x70;
    s[2] = (uint8_t)clave;
    s[7] = 10;
    s[12] = (uint8_t)asc;
    s[13] = (uint8_t)ascq;
    return 1;
}

static uint32_t azar(modelo *m)
{
    m->semilla = m->semilla * 1103515245u + 12345u;
    return m->semilla >> 8;
}

void mod_prepara(modelo *m, const char *u)
{
    static const uint16_t dvdram[] = { 0x12, 0x11, 0x15, 0x16, 0x14, 0x13, 0x1A, 0x1B, 0x2B, 0x10, 0x09, 0x0A, 0x08 };
    static const uint16_t bd[] = { 0x43, 0x41, 0x42, 0x40, 0x12, 0x11, 0x15, 0x14, 0x13, 0x1A, 0x1B, 0x2B, 0x10, 0x09, 0x0A, 0x08 };
    static const uint16_t dvdrom[] = { 0x10, 0x08 };
    const uint16_t *p = dvdram;
    int n = (int)(sizeof dvdram / sizeof dvdram[0]);
    memset(m, 0, sizeof *m);
    m->corte_en = m->defecto_en = m->distinto_en = m->cambia_en = -1;
    m->semilla = 7;
    m->sabe_sao = m->sabe_tao = m->sabe_buf = 1;
    snprintf(m->inquiry, sizeof m->inquiry, "%-8s%-16s%-4s", "HL-DT-ST", "DVDRAM GUE1N", "1.02");
    if (!strcmp(u, "bd")) { p = bd; n = (int)(sizeof bd / sizeof bd[0]); snprintf(m->inquiry, sizeof m->inquiry, "%-8s%-16s%-4s", "HISPA", "BD GRABADORA", "1.00"); }
    else if (!strcmp(u, "dvdrom") || !strcmp(u, "cdrom")) {
        p = dvdrom; n = !strcmp(u, "cdrom") ? 1 : 2;
        if (n == 1) p = dvdrom + 1;
        m->sabe_sao = m->sabe_tao = m->sabe_buf = 0;
        snprintf(m->inquiry, sizeof m->inquiry, "%-8s%-16s%-4s", "QEMU", "QEMU DVD-ROM", "2.5+");
    } else if (!strcmp(u, "dvdram-sin-sao")) m->sabe_sao = 0;
    else if (!strcmp(u, "dvdram-sin-buf")) m->sabe_buf = 0;
    memcpy(m->perfiles, p, (size_t)n * sizeof *p);
    m->n_perfiles = n;
}

static void suelta_trozos(modelo *m)
{
    for (uint32_t i = 0; i < m->n_trozos; i++) free(m->trozos[i]);
    free(m->trozos);
    m->trozos = NULL;
    m->n_trozos = 0;
}

void mod_suelta(modelo *m) { suelta_trozos(m); }

static void pon_sector(modelo *m, uint32_t lba, const uint8_t *d)
{
    uint32_t t = lba / TROZO;
    if (t >= m->n_trozos) return;
    if (!m->trozos[t]) m->trozos[t] = calloc(TROZO, SECTOR);
    memcpy(m->trozos[t] + (lba % TROZO) * SECTOR, d, SECTOR);
}

static void saca_sector(modelo *m, uint32_t lba, uint8_t *d)
{
    uint32_t t = lba / TROZO;
    if (t < m->n_trozos && m->trozos[t]) memcpy(d, m->trozos[t] + (lba % TROZO) * SECTOR, SECTOR);
    else memset(d, 0, SECTOR);
}

int mod_lee(modelo *m, uint32_t lba, void *d, uint32_t n)
{
    uint8_t s[SECTOR], *o = d;
    while (n) {
        uint32_t k = n > SECTOR ? SECTOR : n;
        saca_sector(m, lba++, s);
        memcpy(o, s, k);
        o += k;
        n -= k;
    }
    return 0;
}

void mod_carga(modelo *m, const void *d, uint32_t sectores)
{
    if (sectores > m->capacidad) sectores = m->capacidad;
    for (uint32_t i = 0; i < m->n_trozos; i++) { free(m->trozos[i]); m->trozos[i] = NULL; }
    for (uint32_t i = 0; i < sectores; i++) pon_sector(m, i, (const uint8_t *)d + (size_t)i * SECTOR);
    m->escritos = sectores;
    m->estado = 2;
}

void mod_saca(modelo *m)
{
    suelta_trozos(m);
    m->hay_disco = 0;
    m->perfil = 0;
}

void mod_mete(modelo *m, const char *d, int con_datos)
{
    static const struct { const char *n; uint16_t p; uint32_t cap; } T[] = {
        { "cd-r", 0x09, 359847 }, { "cd-rw", 0x0A, 359847 }, { "cd-rom", 0x08, 0 }, { "dvd-r", 0x11, 2298496 },
        { "dvd-rw", 0x14, 2298496 }, { "dvd+r", 0x1B, 2295104 }, { "dvd+r-dl", 0x2B, 4173824 }, { "dvd+rw", 0x1A, 2295104 },
        { "dvd-rom", 0x10, 0 }, { "bd-r", 0x41, 12219392 }, { "bd-re", 0x43, 11826176 }, { "dvd-ram", 0x12, 2236704 },
    };
    unsigned i;
    mod_saca(m);
    for (i = 0; i < sizeof T / sizeof T[0]; i++)
        if (!strcmp(T[i].n, d)) break;
    if (i == sizeof T / sizeof T[0]) i = 0;
    m->perfil = T[i].p;
    m->capacidad = T[i].cap ? T[i].cap : 300000;
    m->n_trozos = (m->capacidad + TROZO - 1) / TROZO;
    m->trozos = calloc(m->n_trozos, sizeof *m->trozos);
    m->hay_disco = 1;
    m->bandeja_abierta = 0;
    m->aviso = 1;
    m->estado = 0;
    m->escritos = 0;
    m->pistas = 1;
    m->sesiones = 1;
    m->formateado = m->perfil == 0x12;
    m->p05_tipo = 1; m->p05_modo = 4; m->p05_bloque = 8; m->p05_bufe = 0;
    m->pliego = 0; m->reservado = 0; m->grabando = 0;
    if (de_solo_leer(m->perfil)) con_datos = 1;
    if (con_datos) {
        uint8_t s[SECTOR];
        memset(s, 0, sizeof s);
        for (uint32_t k = 0; k < 300; k++) { memset(s, (int)(k & 0xFF), sizeof s); if (k != 16 && k != 17) pon_sector(m, k, s); }
        memset(s, 0, sizeof s);
        s[0] = 1; memcpy(s + 1, "CD001", 5); s[6] = 1;
        memset(s + 40, ' ', 32); memcpy(s + 40, "VIEJO", 5);
        pon_sector(m, 16, s);
        memset(s, 0, sizeof s);
        s[0] = 255; memcpy(s + 1, "CD001", 5); s[6] = 1;
        pon_sector(m, 17, s);
        m->escritos = 300;
        m->estado = 2;
        m->formateado = 1;
    }
    if (es_sobre(m->perfil) && m->formateado) m->estado = 3;
}

static int perfil_conocido(modelo *m, uint16_t p)
{
    for (int i = 0; i < m->n_perfiles; i++)
        if (m->perfiles[i] == p) return 1;
    return 0;
}

static uint32_t copia(void *datos, uint32_t largo, const uint8_t *b, uint32_t n)
{
    if (n > largo) n = largo;
    if (datos && n) memcpy(datos, b, n);
    return n;
}

/* las órdenes que cambian el disco (las que el núcleo solo deja con el permiso) */
static int de_escribir(uint8_t op)
{
    return op == 0x2A || op == 0xAA || op == 0x35 || op == 0x5B || op == 0x53 || op == 0x5D || op == 0x55 || op == 0xA1 || op == 0x04 || op == 0x54;
}

int mod_manda(void *yo, const uint8_t *c, int ncdb, int dir, void *datos, uint32_t largo, uint32_t plazo, uint32_t *hecho, uint8_t s[18])
{
    modelo *m = yo;
    static uint8_t b[65536];
    uint8_t op = c[0];
    (void)ncdb; (void)plazo;
    *hecho = 0;
    m->ordenes++;
    snprintf(m->ultima, sizeof m->ultima, "%02X", op);
    if (de_escribir(op)) m->de_escribir++;
    if (m->hostil) {
        /* lo que sea: datos al azar, de un largo al azar, y a veces que no */
        if (dir == 1 && datos && largo) {
            uint32_t n = azar(m) % (largo + 1);
            for (uint32_t i = 0; i < n; i++) ((uint8_t *)datos)[i] = (uint8_t)azar(m);
            *hecho = n;
        }
        if (azar(m) % 4 == 0) return sentido(s, (int)(azar(m) % 16), (int)(azar(m) % 256), (int)(azar(m) % 256));
        return 0;
    }
    /* las que no piden disco */
    switch (op) {
    case 0x12: {                                        /* INQUIRY */
        memset(b, 0, 36);
        b[0] = 5; b[2] = 5; b[3] = 0x32; b[4] = 31;
        memcpy(b + 8, m->inquiry, 28);
        *hecho = copia(datos, largo, b, 36);
        return 0;
    }
    case 0x03:
        memset(b, 0, 18); b[0] = 0x70; b[7] = 10;
        *hecho = copia(datos, largo, b, 18);
        return 0;
    case 0x1E:
        m->bloqueada = c[4] & 1;
        return 0;
    case 0x1B:
        if (c[4] & 2) {
            if (!(c[4] & 1)) {
                if (m->bloqueada) return sentido(s, 5, 0x53, 0x02);
                m->bandeja_abierta = 1;
            } else {
                if (m->bandeja_abierta && m->hay_disco) m->aviso = 1;
                m->bandeja_abierta = 0;
            }
        }
        return 0;
    case 0x46: {                                        /* GET CONFIGURATION */
        uint32_t n = 8;
        int rt = c[1] & 3;
        memset(b, 0, 2048);
        if (m->hay_disco && !m->bandeja_abierta && perfil_conocido(m, m->perfil)) pon16(b + 6, m->perfil);
        if (rt != 1 || be16(c + 2) == 0) {
            /* el rasgo 0: los perfiles */
            pon16(b + n, 0); b[n + 2] = 3; b[n + 3] = (uint8_t)(4 * m->n_perfiles);
            for (int i = 0; i < m->n_perfiles; i++) {
                pon16(b + n + 4 + 4 * i, m->perfiles[i]);
                b[n + 4 + 4 * i + 2] = m->perfiles[i] == be16(b + 6) && m->hay_disco;
            }
            n += 4 + 4u * (uint32_t)m->n_perfiles;
        }
        if (rt == 0) {
            pon16(b + n, 1); b[n + 2] = 0x0B; b[n + 3] = 8; b[n + 7] = 2; n += 12;      /* el núcleo: ATAPI */
            if (m->sabe_tao) { pon16(b + n, 0x2D); b[n + 2] = 5; b[n + 3] = 4; b[n + 4] = (uint8_t)(m->sabe_buf ? 0x46 : 0x06); n += 8; }
            if (m->sabe_sao) { pon16(b + n, 0x2E); b[n + 2] = 5; b[n + 3] = 4; b[n + 4] = (uint8_t)((m->sabe_buf ? 0x40 : 0) | 0x26); n += 8; }
            if (perfil_conocido(m, 0x11)) { pon16(b + n, 0x2F); b[n + 2] = 5; b[n + 3] = 4; b[n + 4] = (uint8_t)(m->sabe_buf ? 0x46 : 0x06); n += 8; }
        }
        pon32(b, n - 4);
        *hecho = copia(datos, largo, b, n);
        return 0;
    }
    case 0x5A: {                                        /* MODE SENSE(10) */
        if ((c[2] & 0x3F) != 0x05) return sentido(s, 5, 0x24, 0);
        memset(b, 0, 8 + 0x34);
        pon16(b, 6 + 0x34);
        b[8] = 0x05; b[9] = 0x32;
        b[10] = (uint8_t)((m->p05_bufe ? 0x40 : 0) | m->p05_tipo);
        b[11] = (uint8_t)m->p05_modo; b[12] = (uint8_t)m->p05_bloque;
        pon16(b + 22, 150);
        *hecho = copia(datos, largo, b, 8 + 0x34);
        return 0;
    }
    case 0x55: {                                        /* MODE SELECT(10) */
        const uint8_t *p = datos;
        uint32_t bdl;
        int tipo;
        if (dir != 2 || !p || largo < 8 + 8) return sentido(s, 5, 0x24, 0);
        bdl = be16(p + 6);
        if (largo < 8 + bdl + 8) return sentido(s, 5, 0x26, 0);
        p += 8 + bdl;
        if ((p[0] & 0x3F) != 5) return sentido(s, 5, 0x26, 0);
        tipo = p[2] & 15;
        if (tipo > 3 || (tipo == 2 && es_cd(m->perfil) && !m->sabe_sao) || ((p[2] & 0x40) && !m->sabe_buf)) return sentido(s, 5, 0x26, 0);
        if (es_cd(m->perfil) && ((p[3] & 15) != 4 || (p[4] & 15) != 8)) return sentido(s, 5, 0x26, 0);
        m->p05_tipo = tipo;
        m->p05_bufe = (p[2] & 0x40) != 0;
        m->p05_modo = p[3] & 15;
        m->p05_bloque = p[4] & 15;
        *hecho = largo;
        return 0;
    }
    case 0xBB: case 0xB6: case 0x5C:
        if (op == 0x5C) { memset(b, 0, 12); pon32(b + 4, 2u << 20); pon32(b + 8, 1u << 20); *hecho = copia(datos, largo, b, 12); }
        return 0;
    }
    /* las demás piden disco */
    if (m->bandeja_abierta) return sentido(s, 2, 0x3A, 0x02);
    if (!m->hay_disco) return sentido(s, 2, 0x3A, 0x01);
    if (!perfil_conocido(m, m->perfil)) return sentido(s, 2, 0x30, 0x00);
    switch (op) {
    case 0x00:                                          /* TEST UNIT READY */
        if (m->aviso) { m->aviso = 0; return sentido(s, 6, 0x28, 0); }
        if (m->ocupada > 0) {
            m->ocupada--;
            sentido(s, 2, 0x04, m->ocupada_asc);
            s[15] = 0x80; pon16(s + 16, (uint32_t)(65536 - 65536 / (m->ocupada + 2)));
            return 1;
        }
        return 0;
    case 0x51: {                                        /* READ DISC INFORMATION */
        memset(b, 0, 34);
        pon16(b, 32);
        b[2] = (uint8_t)((m->estado & 3) | (m->perfil == 0x0A || m->perfil == 0x14 || m->perfil == 0x13 || es_sobre(m->perfil) ? 0x10 : 0)
                         | (m->estado == 0 ? 0 : m->estado == 1 ? 1 << 2 : 3 << 2));
        b[3] = 1; b[4] = (uint8_t)m->sesiones; b[5] = (uint8_t)m->pistas; b[6] = (uint8_t)m->pistas;
        *hecho = copia(datos, largo, b, 34);
        return 0;
    }
    case 0x52: {                                        /* READ TRACK INFORMATION */
        uint32_t pista = be32(c + 2);
        int abierta = m->estado == 0 || m->estado == 1;
        if ((c[1] & 3) != 1 || (pista != m->pistas && pista != 0xFF)) return sentido(s, 5, 0x24, 0);
        memset(b, 0, 40);
        pon16(b, 38);
        b[2] = (uint8_t)pista; b[3] = 1; b[5] = 4; b[6] = (uint8_t)(1 | (m->estado == 0 ? 0x40 : 0));
        b[7] = (uint8_t)(abierta ? 1 : 0);
        pon32(b + 8, 0);
        pon32(b + 12, abierta ? m->escritos : 0);
        pon32(b + 16, abierta ? m->capacidad - m->escritos : 0);
        pon32(b + 24, m->estado == 0 ? m->capacidad : m->escritos);
        *hecho = copia(datos, largo, b, 40);
        return 0;
    }
    case 0x25: {                                        /* READ CAPACITY */
        uint32_t n = m->estado == 3 ? m->capacidad : m->escritos;
        if (!n) return sentido(s, 5, 0x24, 0);
        pon32(b, n - 1); pon32(b + 4, SECTOR);
        *hecho = copia(datos, largo, b, 8);
        return 0;
    }
    case 0x23: {                                        /* READ FORMAT CAPACITIES */
        uint32_t n = 12;
        memset(b, 0, 64);
        pon32(b + 4, m->capacidad);
        b[8] = (uint8_t)(es_sobre(m->perfil) ? (m->formateado ? 2 : 1) : 2);
        pon16(b + 10, SECTOR);
        if (m->perfil == 0x1A || m->perfil == 0x2A) { pon32(b + n, m->capacidad); b[n + 4] = 0x26 << 2; n += 8; }
        if (m->perfil == 0x43) { pon32(b + n, m->capacidad); b[n + 4] = 0x30 << 2; pon16(b + n + 6, 0x3000); n += 8; }
        if (m->perfil == 0x12 || m->perfil == 0x13) { pon32(b + n, m->capacidad); b[n + 4] = 0; n += 8; }
        b[3] = (uint8_t)(n - 4);
        *hecho = copia(datos, largo, b, n);
        return 0;
    }
    case 0x04: {                                        /* FORMAT UNIT */
        const uint8_t *p = datos;
        int tipo;
        if (!es_sobre(m->perfil) || dir != 2 || !p || largo < 12 || (c[1] & 0x17) != 0x11) return sentido(s, 5, 0x24, 0);
        tipo = p[8] >> 2;
        if ((m->perfil == 0x1A && tipo != 0x26) || (m->perfil == 0x43 && tipo != 0x30 && tipo != 0)) return sentido(s, 5, 0x26, 0);
        suelta_trozos(m);
        m->n_trozos = (m->capacidad + TROZO - 1) / TROZO;
        m->trozos = calloc(m->n_trozos, sizeof *m->trozos);
        m->formateado = 1; m->estado = 3; m->escritos = 0;
        m->formateos++;
        if (p[1] & 2) { m->ocupada = 5; m->ocupada_asc = 4; }
        return 0;
    }
    case 0xA1:                                          /* BLANK */
        if (m->perfil != 0x0A && m->perfil != 0x14 && m->perfil != 0x13) return sentido(s, 5, 0x30, 0x05);
        if (m->bloqueada == 0) { /* (da igual) */ }
        suelta_trozos(m);
        m->n_trozos = (m->capacidad + TROZO - 1) / TROZO;
        m->trozos = calloc(m->n_trozos, sizeof *m->trozos);
        if (m->perfil == 0x13) m->perfil = 0x14;
        m->estado = 0; m->escritos = 0; m->pistas = 1; m->sesiones = 1; m->grabando = 0;
        m->borrados++;
        if (c[1] & 0x10) { m->ocupada = 6; m->ocupada_asc = 7; }
        return 0;
    case 0x53:                                          /* RESERVE TRACK */
        if (!es_dvdr(m->perfil) || m->estado != 0 || m->p05_tipo != 2) return sentido(s, 5, 0x2C, 0);
        m->reservado = be32(c + 5);
        if (!m->reservado || m->reservado > m->capacidad) return sentido(s, 5, 0x24, 0);
        return 0;
    case 0x5D: {                                        /* SEND CUE SHEET */
        const uint8_t *p = datos;
        uint32_t n = (uint32_t)c[6] << 16 | (uint32_t)c[7] << 8 | c[8];
        if (!es_cd(m->perfil) || m->estado != 0 || m->p05_tipo != 2) return sentido(s, 5, 0x2C, 0);
        if (dir != 2 || !p || n != largo || n % 8 || n < 32) return sentido(s, 5, 0x26, 0);
        /* lo que se espera de un CD de datos de una pista */
        if (p[0] != 0x41 || p[1] != 0 || p[3] != 0x14 || p[8] != 0x41 || p[9] != 1 || p[10] != 0 || p[11] != 0x10
            || p[13] != 0 || p[14] != 0 || p[15] != 0 || p[16] != 0x41 || p[17] != 1 || p[18] != 1 || p[19] != 0x10
            || p[21] != 0 || p[22] != 2 || p[23] != 0 || p[n - 8 + 1] != 0xAA)
            return sentido(s, 5, 0x26, 0);
        m->pliego_salida = (int32_t)(p[n - 3] * 60 * 75 + p[n - 2] * 75 + p[n - 1]) - 150;
        if (m->pliego_salida < 300 || (uint32_t)m->pliego_salida > m->capacidad) return sentido(s, 5, 0x26, 0);
        m->pliego = 1;
        m->sao_siguiente = -150;
        return 0;
    }
    case 0x2A: case 0xAA: {                             /* WRITE */
        int32_t lba = (int32_t)be32(c + 2);
        uint32_t n = op == 0x2A ? be16(c + 7) : be32(c + 6);
        const uint8_t *p = datos;
        if (dir != 2 || !p || largo != n * SECTOR || !n) return sentido(s, 5, 0x24, 0);
        if (m->estado == 2 || de_solo_leer(m->perfil)) return sentido(s, 5, 0x21, 0x02);
        if (es_sobre(m->perfil)) {
            if (!m->formateado) return sentido(s, 5, 0x30, 0x10);
            if (lba < 0 || (uint32_t)lba + n > m->capacidad) return sentido(s, 5, 0x21, 0);
        } else if (es_cd(m->perfil)) {
            if (m->p05_tipo == 2) {
                if (!m->pliego) return sentido(s, 5, 0x2C, 0);
                if (lba != m->sao_siguiente || lba + (int32_t)n > m->pliego_salida) return sentido(s, 5, 0x21, 0x02);
            } else if (m->p05_tipo == 1) {
                if (lba != (int32_t)m->escritos) return sentido(s, 5, 0x21, 0x02);
            } else return sentido(s, 5, 0x2C, 0);
        } else if (es_dvdr(m->perfil)) {
            if (m->p05_tipo != 2 || !m->reservado) return sentido(s, 5, 0x2C, 0);
            if (lba != (int32_t)m->escritos || (uint32_t)lba + n > m->reservado) return sentido(s, 5, 0x21, 0x02);
        } else if (es_seguido(m->perfil)) {
            if (lba != (int32_t)m->escritos) return sentido(s, 5, 0x21, 0x02);
        } else return sentido(s, 5, 0x30, 0x05);
        if (lba >= 0 && (uint32_t)lba + n > m->capacidad) return sentido(s, 5, 0x21, 0);
        if (m->espere_cada && (m->escrituras + 1) % (uint32_t)m->espere_cada == 0 && m->esperes < m->escrituras + 1) {
            m->esperes = m->escrituras + 1;
            return sentido(s, 2, 0x04, 0x08);
        }
        if (m->cambia_en >= 0 && lba <= m->cambia_en && m->cambia_en < lba + (int32_t)n) { m->cambia_en = -1; return sentido(s, 6, 0x28, 0); }
        if (m->defecto_en >= 0 && lba <= m->defecto_en && m->defecto_en < lba + (int32_t)n) { m->estado = 1; return sentido(s, 3, 0x0C, 0); }
        if (m->corte_en >= 0 && lba <= m->corte_en && m->corte_en < lba + (int32_t)n) {
            if (m->p05_bufe || es_seguido(m->perfil) || es_sobre(m->perfil)) { m->cortes_salvados++; m->corte_en = -1; }
            else { m->estado = 1; m->grabando = 0; return sentido(s, 3, 0x0C, 0x09); }
        }
        for (uint32_t i = 0; i < n; i++)
            if (lba + (int32_t)i >= 0) pon_sector(m, (uint32_t)(lba + (int32_t)i), p + i * SECTOR);
        if (es_cd(m->perfil) && m->p05_tipo == 2) m->sao_siguiente = lba + (int32_t)n;
        if (lba + (int32_t)n > (int32_t)m->escritos) m->escritos = (uint32_t)(lba + (int32_t)n);
        if (!es_sobre(m->perfil)) { m->estado = 1; m->grabando = 1; }
        m->escrituras++;
        *hecho = largo;
        return 0;
    }
    case 0x35:                                          /* SYNCHRONIZE CACHE */
        if (m->grabando && es_cd(m->perfil) && m->p05_tipo == 2) {
            if (m->sao_siguiente != m->pliego_salida) return sentido(s, 5, 0x72, 0x00);
            m->estado = 2; m->grabando = 0; m->pliego = 0;
        } else if (m->grabando && es_dvdr(m->perfil)) {
            if (m->escritos != m->reservado) return sentido(s, 5, 0x72, 0x00);
            m->estado = 2; m->grabando = 0;
        }
        if (c[1] & 2) { m->ocupada = 3; m->ocupada_asc = 8; }
        return 0;
    case 0x5B: {                                        /* CLOSE TRACK/SESSION */
        int f = c[2] & 7;
        if (es_sobre(m->perfil)) { if (c[1] & 1) { m->ocupada = 2; m->ocupada_asc = 7; } return 0; }
        if (m->estado != 1) return sentido(s, 5, 0x2C, 0);
        if (f == 1) { if (be16(c + 4) != m->pistas) return sentido(s, 5, 0x24, 0); }
        else if (f == 2 && es_cd(m->perfil)) { m->estado = 2; m->grabando = 0; }
        else if (f == 2) { m->sesiones++; m->grabando = 0; }
        else if (f == 6 && (es_seguido(m->perfil))) { m->estado = 2; m->grabando = 0; }
        else return sentido(s, 5, 0x24, 0);
        if (c[1] & 1) { m->ocupada = 4; m->ocupada_asc = 7; }
        return 0;
    }
    case 0x28: case 0xA8: {                             /* READ */
        uint32_t lba = be32(c + 2), n = op == 0x28 ? be16(c + 7) : be32(c + 6);
        uint32_t legibles = m->estado == 3 ? m->capacidad : m->escritos;
        if (dir != 1 || largo < n * SECTOR) return sentido(s, 5, 0x24, 0);
        if (m->estado == 0 || lba + n > legibles) return sentido(s, 5, 0x21, 0);
        for (uint32_t i = 0; i < n; i++) {
            uint8_t *d = (uint8_t *)datos + i * SECTOR;
            saca_sector(m, lba + i, d);
            if ((int32_t)(lba + i) == m->distinto_en) d[100] ^= 0x5A;
        }
        *hecho = n * SECTOR;
        return 0;
    }
    }
    return sentido(s, 5, 0x20, 0);
}
