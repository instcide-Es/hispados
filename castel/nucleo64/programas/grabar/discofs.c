/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/discofs.c - Hispa-64: leer ISO 9660, Joliet y
 * UDF (docs/64/HISPA-64.md, sección 76; discofs.h). Desde ECMA-119,
 * ECMA-167 y OSTA UDF 2.01; nuestro. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "discofs.h"

#define SEC 2048u
#define MAX_CARPETA (16u << 20)         /* una carpeta de más de 16 MB no se cree */
#define MAX_EXT 512                     /* los trozos de un archivo de UDF */

static uint32_t le16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | le16(p + 2) << 16; }
static uint64_t le64(const uint8_t *p) { return le32(p) | (uint64_t)le32(p + 4) << 32; }
static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }

static int sec(dfs_volumen *v, uint32_t lba, void *d) { return v->lee(v->yo, lba, 1, d); }

/* un carácter Unicode a UTF-8 (sin pasarse de «cabe») */
static unsigned utf8(char *t, unsigned k, unsigned cabe, uint32_t c)
{
    if (c == '/' || c == 0) c = '_';
    if (c < 0x80) { if (k + 1 < cabe) t[k++] = (char)c; }
    else if (c < 0x800) { if (k + 2 < cabe) { t[k++] = (char)(0xC0 | c >> 6); t[k++] = (char)(0x80 | (c & 63)); } }
    else if (c < 0x10000) { if (k + 3 < cabe) { t[k++] = (char)(0xE0 | c >> 12); t[k++] = (char)(0x80 | ((c >> 6) & 63)); t[k++] = (char)(0x80 | (c & 63)); } }
    else if (k + 4 < cabe) {
        t[k++] = (char)(0xF0 | c >> 18); t[k++] = (char)(0x80 | ((c >> 12) & 63));
        t[k++] = (char)(0x80 | ((c >> 6) & 63)); t[k++] = (char)(0x80 | (c & 63));
    }
    return k;
}

/* UCS-2/UTF-16 BE (Joliet, y UDF con 16) */
static void de_ucs2(const uint8_t *s, unsigned n, char *t, unsigned cabe)
{
    unsigned k = 0;
    for (unsigned i = 0; i + 1 < n; i += 2) {
        uint32_t c = be16(s + i);
        if (c >= 0xD800 && c < 0xDC00 && i + 3 < n && be16(s + i + 2) >= 0xDC00 && be16(s + i + 2) < 0xE000) {
            c = 0x10000 + ((c - 0xD800) << 10) + (be16(s + i + 2) - 0xDC00);
            i += 2;
        }
        k = utf8(t, k, cabe, c);
    }
    t[k] = 0;
}

static void de_latin1(const uint8_t *s, unsigned n, char *t, unsigned cabe)
{
    unsigned k = 0;
    for (unsigned i = 0; i < n; i++) k = utf8(t, k, cabe, s[i]);
    t[k] = 0;
}

/* OSTA CS0 comprimido: el primer octeto dice 8 (un octeto) o 16 (dos) */
static void de_cs0(const uint8_t *s, unsigned n, char *t, unsigned cabe)
{
    t[0] = 0;
    if (!n) return;
    if (s[0] == 16) de_ucs2(s + 1, n - 1, t, cabe);
    else de_latin1(s + 1, n - 1, t, cabe);
}

static void quita_blancos(char *t)
{
    size_t n = strlen(t);
    while (n && t[n - 1] == ' ') t[--n] = 0;
}

/* ------------------------------------------------------------------ UDF */
static int etiqueta(const uint8_t *s, uint32_t id, uint32_t donde)
{
    unsigned suma = 0;
    for (int i = 0; i < 16; i++) if (i != 4) suma += s[i];
    if ((suma & 0xFF) != s[4]) return 0;
    if (id && le16(s) != id) return 0;
    if (donde != 0xFFFFFFFFu && le32(s + 12) != donde) return 0;
    return 1;
}

static int abre_udf(dfs_volumen *v)
{
    uint8_t s[SEC];
    uint32_t vds, vds_n, fsd = 0, i;
    int hay_nsr = 0, hay_part = 0, hay_lvd = 0;
    for (i = 16; i < 32; i++) {
        if (sec(v, i, s)) return -1;
        if (!memcmp(s + 1, "NSR02", 5) || !memcmp(s + 1, "NSR03", 5)) hay_nsr = 1;
        if (!memcmp(s + 1, "TEA01", 5) || (s[1] == 0 && s[2] == 0)) break;
    }
    if (!hay_nsr) return -1;
    if (sec(v, 256, s) || !etiqueta(s, 2, 256)) return -1;
    vds_n = le32(s + 16) / SEC;
    vds = le32(s + 20);
    if (vds_n > 64) vds_n = 64;
    for (i = 0; i < vds_n; i++) {
        uint32_t id;
        if (sec(v, vds + i, s) || !etiqueta(s, 0, vds + i)) break;
        id = le16(s);
        if (id == 8) break;
        if (id == 5 && !hay_part) {
            v->part_inicio = le32(s + 188);
            v->part_largo = le32(s + 192);
            hay_part = 1;
        } else if (id == 6 && !hay_lvd) {
            uint32_t mapas = le32(s + 268);
            if (le32(s + 212) != SEC) return -1;
            /* solo mapas de tipo 1 (UDF 2.50 con «metadatos», aún no: se lee por ISO/Joliet) */
            if (mapas < 1 || s[440] != 1) return -1;
            de_cs0(s + 84 + 0, s[84 + 127] < 127 ? s[84 + 127] : 127, v->volumen, sizeof v->volumen);
            fsd = le32(s + 248 + 4);
            hay_lvd = 1;
        }
    }
    if (!hay_part || !hay_lvd) return -1;
    if (sec(v, v->part_inicio + fsd, s) || !etiqueta(s, 256, fsd)) return -1;
    v->raiz_icb = le32(s + 400 + 4);
    v->tipo = DFS_UDF;
    return 0;
}

typedef struct { uint32_t lba, largo; int grabado; } trozo;

/* la entrada de archivo de UDF (ICB) en «icb»: su tipo, su tamaño y sus trozos
 * (o los datos dentro, en «dentro»). 0 bien */
static int entrada_udf(dfs_volumen *v, uint32_t icb, int *carpeta, uint64_t *tam, trozo *t, int *nt, uint8_t *dentro, uint32_t *n_dentro)
{
    uint8_t s[SEC];
    uint32_t id, lea, lad, base, tipo_ad, i;
    if (icb >= v->part_largo || sec(v, v->part_inicio + icb, s) || !etiqueta(s, 0, icb)) return -1;
    id = le16(s);
    if (id != 261 && id != 266) return -1;
    *carpeta = s[16 + 11] == 4;
    *tam = le64(s + 56);
    tipo_ad = le16(s + 16 + 18) & 7;
    if (id == 261) { lea = le32(s + 168); lad = le32(s + 172); base = 176; }
    else { lea = le32(s + 208); lad = le32(s + 212); base = 216; }
    if (lea > SEC || lad > SEC || base + lea + lad > SEC) return -1;
    base += lea;
    *nt = 0;
    *n_dentro = 0;
    if (tipo_ad == 3) {
        memcpy(dentro, s + base, lad);
        *n_dentro = lad;
        if (*tam > lad) *tam = lad;
        return 0;
    }
    for (i = 0; *nt < MAX_EXT;) {
        uint32_t l, p, k = tipo_ad == 0 ? 8 : 16;
        if (tipo_ad > 1 || i + k > lad) break;
        l = le32(s + base + i);
        p = le32(s + base + i + 4);
        if ((l & 0x3FFFFFFF) == 0) break;
        if ((l >> 30) == 3) break;                     /* (la siguiente tanda de trozos: no se sigue) */
        t[*nt].lba = p;
        t[*nt].largo = l & 0x3FFFFFFF;
        t[*nt].grabado = (l >> 30) == 0;
        (*nt)++;
        i += k;
    }
    return 0;
}

/* n octetos desde «desde» de una entrada de UDF */
static int64_t lee_udf(dfs_volumen *v, uint32_t icb, uint64_t desde, uint8_t *d, uint64_t n)
{
    static trozo t[MAX_EXT];
    static uint8_t dentro[SEC], s[SEC];
    uint32_t nd;
    uint64_t tam, pos = 0, hecho = 0;
    int carpeta, nt;
    if (entrada_udf(v, icb, &carpeta, &tam, t, &nt, dentro, &nd)) return -1;
    if (desde >= tam) return 0;
    if (n > tam - desde) n = tam - desde;
    if (nd) { memcpy(d, dentro + desde, n); return (int64_t)n; }
    for (int i = 0; i < nt && hecho < n; i++) {
        uint64_t fin = pos + t[i].largo;
        while (desde + hecho < fin && hecho < n) {
            uint64_t o = desde + hecho - pos;
            uint32_t lba = t[i].lba + (uint32_t)(o / SEC), off = (uint32_t)(o % SEC);
            uint64_t k = SEC - off;
            if (k > n - hecho) k = n - hecho;
            if (k > fin - (desde + hecho)) k = fin - (desde + hecho);
            if (!t[i].grabado) memset(d + hecho, 0, k);
            else if (off == 0 && k == SEC && n - hecho >= SEC * 8 && fin - (desde + hecho) >= SEC * 8 && lba + 8 <= v->part_largo) {
                /* de 8 en 8 sectores, de una vez */
                if (v->lee(v->yo, v->part_inicio + lba, 8, d + hecho)) return -1;
                k = SEC * 8;
            } else {
                if (lba >= v->part_largo || sec(v, v->part_inicio + lba, s)) return -1;
                memcpy(d + hecho, s + off, k);
            }
            hecho += k;
        }
        pos = fin;
    }
    return (int64_t)hecho;
}

static int lista_udf(dfs_volumen *v, uint32_t icb, int (*f)(void *, const struct dfs_entrada *), void *yo)
{
    static trozo t[MAX_EXT];
    static uint8_t dentro[SEC];
    uint32_t nd, i;
    uint64_t tam;
    int carpeta, nt, r = 0;
    uint8_t *b;
    if (entrada_udf(v, icb, &carpeta, &tam, t, &nt, dentro, &nd) || !carpeta || tam > MAX_CARPETA) return -1;
    b = malloc(tam + 1);
    if (!b) return -1;
    if (lee_udf(v, icb, 0, b, tam) != (int64_t)tam) { free(b); return -1; }
    for (i = 0; i + 38 <= tam;) {
        struct dfs_entrada e;
        uint32_t lfi, liu, largo, ficb, tam2;
        int carp2, nt2;
        uint64_t tamf;
        if (le16(b + i) != 257) break;
        lfi = b[i + 19];
        liu = le16(b + i + 36);
        largo = (38 + liu + lfi + 3) & ~3u;
        if (i + 38 + liu + lfi > tam) break;
        ficb = le32(b + i + 20 + 4);
        if (!(b[i + 18] & 0x0C) && lfi) {          /* ni la de arriba, ni borrada */
            memset(&e, 0, sizeof e);
            de_cs0(b + i + 38 + liu, lfi, e.nombre, sizeof e.nombre);
            e.lba = ficb;
            e.carpeta = (b[i + 18] & 2) != 0;
            if (entrada_udf(v, ficb, &carp2, &tamf, t, &nt2, dentro, &tam2) == 0) { e.tamano = e.carpeta ? 0 : tamf; e.carpeta = carp2; }
            if (f && (r = f(yo, &e)) != 0) break;
        }
        i += largo;
    }
    free(b);
    return r ? 0 : 0;
}

/* ------------------------------------------------------------------ ISO 9660 y Joliet */
static int abre_iso(dfs_volumen *v)
{
    uint8_t s[SEC];
    int hay = 0;
    for (uint32_t i = 16; i < 64; i++) {
        if (sec(v, i, s) || memcmp(s + 1, "CD001", 5)) break;
        if (s[0] == 255) break;
        if (s[0] == 1 && !hay) {
            v->raiz_lba = le32(s + 156 + 2);
            v->raiz_tam = le32(s + 156 + 10);
            de_latin1(s + 40, 32, v->volumen, sizeof v->volumen);
            quita_blancos(v->volumen);
            v->tipo = DFS_ISO;
            hay = 1;
        } else if (s[0] == 2 && s[88] == 0x25 && s[89] == 0x2F && (s[90] == 0x40 || s[90] == 0x43 || s[90] == 0x45)) {
            v->raiz_lba = le32(s + 156 + 2);
            v->raiz_tam = le32(s + 156 + 10);
            de_ucs2(s + 40, 32, v->volumen, sizeof v->volumen);
            quita_blancos(v->volumen);
            v->tipo = DFS_JOLIET;
            hay = 1;
            break;
        }
    }
    return hay ? 0 : -1;
}

static int lista_iso(dfs_volumen *v, uint32_t lba, uint32_t tam, int (*f)(void *, const struct dfs_entrada *), void *yo)
{
    uint8_t *b;
    uint32_t i, n = (tam + SEC - 1) / SEC;
    struct dfs_entrada antes;
    int hay_antes = 0, r = 0;
    if (tam > MAX_CARPETA || !n) return -1;
    b = malloc((size_t)n * SEC);
    if (!b) return -1;
    if (v->lee(v->yo, lba, n, b)) { free(b); return -1; }
    for (i = 0; i < tam;) {
        uint32_t l = b[i], ln;
        struct dfs_entrada e;
        if (l == 0) { i = (i / SEC + 1) * SEC; continue; }
        if (l < 34 || i + l > n * SEC || (i % SEC) + l > SEC) break;
        ln = b[i + 32];
        if (33 + ln > l) break;
        if (!(ln == 1 && (b[i + 33] == 0 || b[i + 33] == 1))) {
            memset(&e, 0, sizeof e);
            if (v->tipo == DFS_JOLIET) de_ucs2(b + i + 33, ln, e.nombre, sizeof e.nombre);
            else de_latin1(b + i + 33, ln, e.nombre, sizeof e.nombre);
            {
                char *p = strrchr(e.nombre, ';');
                size_t k;
                if (p) *p = 0;
                k = strlen(e.nombre);
                if (k && e.nombre[k - 1] == '.' && v->tipo == DFS_ISO) e.nombre[k - 1] = 0;
            }
            e.lba = le32(b + i + 2);
            e.tamano = le32(b + i + 10);
            e.carpeta = (b[i + 25] & 2) != 0;
            /* un archivo de varios trozos (más de 4 GB): los trozos seguidos, juntos */
            if (hay_antes && !strcmp(antes.nombre, e.nombre) && !e.carpeta) {
                antes.tamano += e.tamano;
            } else {
                if (hay_antes && f && (r = f(yo, &antes)) != 0) { hay_antes = 0; break; }
                antes = e;
                hay_antes = 1;
            }
            if (!(b[i + 25] & 0x80) && hay_antes && f && !strcmp(antes.nombre, e.nombre) && antes.tamano != e.tamano) {
                /* (acaba de juntarse el último trozo) */
            }
        }
        i += l;
    }
    if (hay_antes && f && !r) r = f(yo, &antes);
    free(b);
    return 0;
}

/* ------------------------------------------------------------------ lo común */
int dfs_abre(dfs_volumen *v, dfs_lee_fn lee, void *yo)
{
    memset(v, 0, sizeof *v);
    v->lee = lee;
    v->yo = yo;
    if (abre_udf(v) == 0) {
        /* si el ISO de al lado tiene nombre y UDF no, el de ISO */
        if (!v->volumen[0]) { dfs_volumen w; memset(&w, 0, sizeof w); w.lee = lee; w.yo = yo; if (abre_iso(&w) == 0) memcpy(v->volumen, w.volumen, sizeof v->volumen); }
        return 0;
    }
    memset(v, 0, sizeof *v);
    v->lee = lee;
    v->yo = yo;
    return abre_iso(v);
}

const char *dfs_tipo(const dfs_volumen *v)
{
    switch (v->tipo) {
    case DFS_ISO: return "ISO 9660";
    case DFS_JOLIET: return "ISO 9660 con Joliet";
    case DFS_UDF: return "UDF";
    }
    return "sin sistema de archivos conocido";
}

struct busca { const char *nombre; size_t n; struct dfs_entrada e; int hay, iso; };

static int compara(void *yo, const struct dfs_entrada *e)
{
    struct busca *b = yo;
    if (strlen(e->nombre) == b->n && (b->iso ? !strncasecmp(e->nombre, b->nombre, b->n) : !strncmp(e->nombre, b->nombre, b->n))) {
        b->e = *e;
        b->hay = 1;
        return 1;
    }
    return 0;
}

static int lista_de(dfs_volumen *v, const struct dfs_entrada *c, int (*f)(void *, const struct dfs_entrada *), void *yo)
{
    if (v->tipo == DFS_UDF) return lista_udf(v, c->lba, f, yo);
    return lista_iso(v, c->lba, (uint32_t)c->tamano, f, yo);
}

int dfs_busca(dfs_volumen *v, const char *ruta, struct dfs_entrada *e)
{
    struct dfs_entrada c;
    int pasos = 0;
    memset(&c, 0, sizeof c);
    c.carpeta = 1;
    c.lba = v->tipo == DFS_UDF ? v->raiz_icb : v->raiz_lba;
    c.tamano = v->raiz_tam;
    snprintf(c.nombre, sizeof c.nombre, "/");
    if (v->tipo == DFS_NADA) return -1;
    while (*ruta) {
        struct busca b;
        while (*ruta == '/') ruta++;
        if (!*ruta) break;
        if (!c.carpeta || ++pasos > 64) return -1;
        memset(&b, 0, sizeof b);
        b.nombre = ruta;
        b.n = strcspn(ruta, "/");
        b.iso = v->tipo == DFS_ISO;
        if (lista_de(v, &c, compara, &b) != 0 || !b.hay) return -1;
        c = b.e;
        ruta += b.n;
    }
    *e = c;
    return 0;
}

int dfs_lista(dfs_volumen *v, const char *ruta, int (*f)(void *, const struct dfs_entrada *), void *yo)
{
    struct dfs_entrada c;
    if (dfs_busca(v, ruta, &c) || !c.carpeta) return -1;
    return lista_de(v, &c, f, yo);
}

int64_t dfs_lee(dfs_volumen *v, const struct dfs_entrada *e, uint64_t desde, void *d, uint64_t n)
{
    static uint8_t s[SEC];
    uint64_t hecho = 0;
    if (e->carpeta) return -1;
    if (v->tipo == DFS_UDF) return lee_udf(v, e->lba, desde, d, n);
    if (desde >= e->tamano) return 0;
    if (n > e->tamano - desde) n = e->tamano - desde;
    while (hecho < n) {
        uint64_t o = desde + hecho;
        uint32_t lba = e->lba + (uint32_t)(o / SEC), off = (uint32_t)(o % SEC);
        uint64_t k = SEC - off;
        if (off == 0 && n - hecho >= SEC * 16) {
            if (v->lee(v->yo, lba, 16, (uint8_t *)d + hecho)) return -1;
            k = SEC * 16;
        } else {
            if (k > n - hecho) k = n - hecho;
            if (sec(v, lba, s)) return -1;
            memcpy((uint8_t *)d + hecho, s + off, k);
        }
        hecho += k;
    }
    return (int64_t)hecho;
}
