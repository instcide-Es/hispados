/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/jgira.c - Hispa-64, la cámara: girar 180° un
 * JPEG sin descomprimirlo (ver jgira.h: el porqué y la cuenta). Escrito desde
 * ITU-T T.81 (los apartados entre corchetes son suyos): los marcadores
 * (B.1), la codificación de Huffman de las diferencias del DC y de las
 * series del AC (F.1.2), cómo se descodifica (F.2.2), cómo salen los códigos
 * de las tablas (anexo C) y el orden de los bloques en las MCU (A.2). */
#include <stdlib.h>
#include <string.h>
#include "jgira.h"
#include "uvc.h"

/* el orden en zigzag [figura A.6]: el coeficiente k va en la fila ZZ[k] / 8 y la columna ZZ[k] % 8 */
static const uint8_t ZZ[64] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63
};

struct huff {
    int hay;
    uint8_t largos[17];             /* [1..16]: cuántos códigos de cada largo */
    uint8_t valores[256];
    int n;
    int32_t maxcode[18], mincode[17], valptr[17];   /* para descodificar [F.2.2.3] */
    uint16_t codigo[256];           /* para codificar [C.2]: el código de cada valor y su largo (0: no lo hay) */
    uint8_t tam[256];
};

/* los códigos de una tabla [anexo C]. -1 si la tabla no puede ser */
static int huff_prepara(struct huff *h)
{
    uint32_t code = 0;
    int k = 0;
    memset(h->tam, 0, sizeof h->tam);
    for (int l = 1; l <= 16; l++) {
        h->valptr[l] = k;
        h->mincode[l] = (int32_t)code;
        for (int i = 0; i < h->largos[l]; i++) {
            if (k >= h->n) return -1;
            uint8_t v = h->valores[k++];
            h->codigo[v] = (uint16_t)code;
            h->tam[v] = (uint8_t)l;
            code++;
        }
        h->maxcode[l] = h->largos[l] ? (int32_t)code - 1 : -1;
        if (code > (1u << l)) return -1;
        code <<= 1;
    }
    h->maxcode[17] = 0x7FFFFFFF;
    h->hay = 1;
    return 0;
}

/* un segmento DHT (sin el marcador ni el largo) [B.2.4.2]: puede llevar varias tablas */
static int lee_dht(const uint8_t *p, size_t n, struct huff t[2][4])
{
    size_t o = 0;
    while (o < n) {
        if (n - o < 17) return -1;
        uint8_t clase = p[o] >> 4, cual = p[o] & 15;
        if (clase > 1 || cual > 3) return -1;
        struct huff *h = &t[clase][cual];
        int total = 0;
        memset(h, 0, sizeof *h);
        for (int l = 1; l <= 16; l++) { h->largos[l] = p[o + (size_t)l]; total += h->largos[l]; }
        o += 17;
        if (total > 256 || (size_t)total > n - o) return -1;
        memcpy(h->valores, p + o, (size_t)total);
        h->n = total;
        o += (size_t)total;
        if (huff_prepara(h)) return -1;
    }
    return 0;
}

/* ---------------------------------------------------------------- leer los bits */
struct lector {
    const uint8_t *d;
    size_t n, o;
    uint32_t buf;
    int bits;
    int marca;                      /* se ha llegado a un marcador: de ahí no se pasa */
    int pasado;                     /* se han pedido bits de detrás de él: los datos no llegaban */
};

static int bit(struct lector *l)
{
    if (!l->bits) {
        uint32_t b = 0;
        if (!l->marca && l->o < l->n) {
            b = l->d[l->o];
            if (b == 0xFF) {
                if (l->o + 1 < l->n && l->d[l->o + 1] == 0x00) l->o += 2;     /* FF 00: un FF de los datos [F.1.2.3] */
                else { l->marca = 1; b = 0; l->pasado = 1; }
            } else l->o++;
        } else l->pasado = 1;
        l->buf = b;
        l->bits = 8;
    }
    l->bits--;
    return (int)((l->buf >> l->bits) & 1u);
}

static int32_t recibe(struct lector *l, int s)
{
    int32_t v = 0;
    while (s--) v = v << 1 | bit(l);
    return v;
}

/* [F.2.2.1, figura F.12] */
static int32_t extiende(int32_t v, int s)
{
    return s && v < (1 << (s - 1)) ? v - (1 << s) + 1 : v;
}

/* un valor de la tabla [F.2.2.3, figura F.16]; -1 si no hay código así */
static int descodifica(struct lector *l, const struct huff *h)
{
    int len = 1;
    int32_t code = bit(l);
    while (code > h->maxcode[len]) {
        if (++len > 16) return -1;
        code = code << 1 | bit(l);
    }
    int32_t j = h->valptr[len] + code - h->mincode[len];
    if (j < 0 || j >= h->n) return -1;
    return h->valores[j];
}

/* el marcador de reinicio que toca [F.2.2.5]: se dejan los bits que sobraban del octeto */
static int salta_reinicio(struct lector *l)
{
    l->bits = 0;
    if (l->o + 1 < l->n && l->d[l->o] == 0xFF && l->d[l->o + 1] >= 0xD0 && l->d[l->o + 1] <= 0xD7) {
        l->o += 2;
        l->marca = 0;
        return 0;
    }
    return -1;
}

/* ---------------------------------------------------------------- escribir los bits */
struct escritor {
    uint8_t *s;
    size_t cabe, o;
    uint32_t buf;
    int bits;
    int lleno;
};

static void octeto(struct escritor *w, uint8_t b)
{
    if (w->o + 2 > w->cabe) { w->lleno = 1; return; }
    w->s[w->o++] = b;
    if (b == 0xFF) w->s[w->o++] = 0x00;
}

static void pon_bits(struct escritor *w, uint32_t v, int n)
{
    if (!n) return;
    w->buf = w->buf << n | (v & ((1u << n) - 1u));
    w->bits += n;
    while (w->bits >= 8) {
        w->bits -= 8;
        octeto(w, (uint8_t)(w->buf >> w->bits));
    }
    w->buf &= (1u << w->bits) - 1u;
}

/* lo que queda del octeto, con unos [F.1.2.3] */
static void vacia(struct escritor *w)
{
    if (w->bits) pon_bits(w, 0x7F, 8 - w->bits);
}

static void marca(struct escritor *w, uint8_t m)
{
    if (w->o + 2 > w->cabe) { w->lleno = 1; return; }
    w->s[w->o++] = 0xFF;
    w->s[w->o++] = m;
}

static int categoria(int32_t v)
{
    uint32_t a = (uint32_t)(v < 0 ? -v : v);
    int s = 0;
    while (a) { s++; a >>= 1; }
    return s;
}

/* un valor con su código; 0 bien, -1 si la tabla no lo tiene */
static int codifica(struct escritor *w, const struct huff *h, int v)
{
    if (!h->tam[v]) return -1;
    pon_bits(w, h->codigo[v], h->tam[v]);
    return 0;
}

/* ---------------------------------------------------------------- girar */
void jgira_suelta(struct jgira_sitio *w)
{
    free(w->coef);
    w->coef = NULL;
    w->cabe = 0;
}

struct comp {
    uint8_t id, h, v, tq, td, ta;
    uint32_t bw, bh;                /* los bloques de su rejilla */
    size_t base;                    /* el primero suyo en w->coef (en bloques) */
};

long jgira_180(const uint8_t *e, size_t n, uint8_t *s, size_t cabe, struct jgira_sitio *w)
{
    return jgira_recodifica(e, n, s, cabe, w, 1, -1);
}

long jgira_recodifica(const uint8_t *e, size_t n, uint8_t *s, size_t cabe, struct jgira_sitio *w, int gira, int reinicio)
{
    static struct huff serie[2][4];
    static int serie_lista;
    struct huff t[2][4];
    struct comp c[4];
    int nc = 0, ns = 0, orden[4] = { 0, 0, 0, 0 };
    uint32_t ancho = 0, alto = 0, ri = 0;
    size_t o = 2, sos = 0, datos = 0;
    int hmax = 1, vmax = 1;

    if (n < 4 || e[0] != 0xFF || e[1] != 0xD8) return JG_NO_SE;
    /* las tablas de serie (las que usan las cámaras que no mandan las suyas): las de uvc.c, leídas como un DHT */
    if (!serie_lista) {
        uint8_t b[CAM_TABLAS_LARGO];
        size_t l = cam_tablas_huffman(b), p = 0;
        while (p + 4 <= l) {
            size_t largo = (size_t)b[p + 2] << 8 | b[p + 3];
            lee_dht(b + p + 4, largo - 2, serie);
            p += 2 + largo;
        }
        serie_lista = 1;
    }
    memcpy(t, serie, sizeof t);
    /* 1. los marcadores hasta el barrido [B.2] */
    while (!sos) {
        if (n - o < 4 || e[o] != 0xFF) return JG_ROTA;
        uint8_t m = e[o + 1];
        if (m == 0xFF) { o++; continue; }
        if (m == 0xD8 || m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { o += 2; continue; }
        if (m == 0xD9) return JG_ROTA;
        size_t largo = (size_t)e[o + 2] << 8 | e[o + 3];
        if (largo < 2 || largo > n - o - 2) return JG_ROTA;
        const uint8_t *p = e + o + 4;
        size_t pl = largo - 2;
        if (m == 0xC0 || m == 0xC1) {
            /* [B.2.2] 8 bits, el alto, el ancho, los colores: su número, su muestreo y su tabla de cuantificación */
            if (nc || pl < 6 || p[0] != 8) return JG_NO_SE;
            alto = (uint32_t)p[1] << 8 | p[2];
            ancho = (uint32_t)p[3] << 8 | p[4];
            nc = p[5];
            if (!ancho || !alto || nc < 1 || nc > 4 || pl < 6 + 3 * (size_t)nc) return JG_NO_SE;
            for (int i = 0; i < nc; i++) {
                memset(&c[i], 0, sizeof c[i]);
                c[i].id = p[6 + 3 * i];
                c[i].h = p[7 + 3 * i] >> 4;
                c[i].v = p[7 + 3 * i] & 15;
                c[i].tq = p[8 + 3 * i];
                if (c[i].h < 1 || c[i].h > 4 || c[i].v < 1 || c[i].v > 4) return JG_NO_SE;
                if (c[i].h > hmax) hmax = c[i].h;
                if (c[i].v > vmax) vmax = c[i].v;
            }
        } else if ((m >= 0xC2 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) || m == 0xDE || m == 0xDC) {
            return JG_NO_SE;            /* progresivo, sin pérdida, aritmético, jerárquico, DNL */
        } else if (m == 0xC4) {
            if (lee_dht(p, pl, t)) return JG_ROTA;
        } else if (m == 0xDD) {
            if (pl < 2) return JG_ROTA;
            ri = (uint32_t)p[0] << 8 | p[1];
        } else if (m == 0xDA) {
            /* [B.2.3] el barrido: qué colores, con qué tablas; Ss 0, Se 63, Ah y Al 0 */
            if (!nc || pl < 1) return JG_ROTA;
            ns = p[0];
            if (ns != nc || pl < 1 + 2 * (size_t)ns + 3) return JG_NO_SE;
            for (int i = 0; i < ns; i++) {
                int k = -1;
                for (int j = 0; j < nc; j++)
                    if (c[j].id == p[1 + 2 * i]) k = j;
                if (k < 0) return JG_ROTA;
                for (int j = 0; j < i; j++)
                    if (orden[j] == k) return JG_ROTA;
                orden[i] = k;
                c[k].td = p[2 + 2 * i] >> 4;
                c[k].ta = p[2 + 2 * i] & 15;
                if (c[k].td > 3 || c[k].ta > 3 || !t[0][c[k].td].hay || !t[1][c[k].ta].hay) return JG_ROTA;
            }
            if (p[1 + 2 * ns] != 0 || p[2 + 2 * ns] != 63 || p[3 + 2 * ns] != 0) return JG_NO_SE;
            sos = o;
            datos = o + 2 + largo;
            break;
        }
        o += 2 + largo;
    }
    /* 2. las rejillas de bloques [A.2]. Con un solo color, sin MCU: sus bloques; con varios, las MCU enteras */
    uint32_t mcux, mcuy;
    if (ns == 1) {
        uint32_t cw = (ancho * c[0].h + (uint32_t)hmax - 1) / (uint32_t)hmax, ch = (alto * c[0].v + (uint32_t)vmax - 1) / (uint32_t)vmax;
        if (gira && (cw % 8 || ch % 8)) return JG_BORDES;
        c[0].bw = (cw + 7) / 8;
        c[0].bh = (ch + 7) / 8;
        mcux = c[0].bw;
        mcuy = c[0].bh;
    } else {
        if (gira && (ancho % (8u * (uint32_t)hmax) || alto % (8u * (uint32_t)vmax))) return JG_BORDES;
        mcux = (ancho + 8u * (uint32_t)hmax - 1) / (8u * (uint32_t)hmax);
        mcuy = (alto + 8u * (uint32_t)vmax - 1) / (8u * (uint32_t)vmax);
        for (int i = 0; i < nc; i++) { c[i].bw = mcux * c[i].h; c[i].bh = mcuy * c[i].v; }
    }
    size_t bloques = 0;
    for (int i = 0; i < nc; i++) {
        c[i].base = bloques;
        bloques += (size_t)c[i].bw * c[i].bh;
    }
    if (bloques > (64u << 20) / 128) return JG_MEMORIA;        /* (hasta 64 MB de coeficientes: de sobra para 4K) */
    if (w->cabe < bloques * 64) {
        int16_t *x = realloc(w->coef, bloques * 64 * sizeof *x);
        if (!x) return JG_MEMORIA;
        w->coef = x;
        w->cabe = bloques * 64;
    }
    memset(w->coef, 0, bloques * 64 * sizeof *w->coef);

    /* 3. descodificar todos los bloques [F.2.2] */
    struct lector l = { e, n, datos, 0, 0, 0, 0 };
    int32_t pred[4] = { 0, 0, 0, 0 };
    uint32_t total = mcux * mcuy, hechas = 0;
    for (uint32_t my = 0; my < mcuy; my++)
        for (uint32_t mx = 0; mx < mcux; mx++, hechas++) {
            if (ri && hechas && hechas % ri == 0) {
                if (salta_reinicio(&l)) return JG_ROTA;
                pred[0] = pred[1] = pred[2] = pred[3] = 0;
            }
            for (int i = 0; i < ns; i++) {
                struct comp *k = &c[orden[i]];
                int hh = ns == 1 ? 1 : k->h, vv = ns == 1 ? 1 : k->v;
                for (int v = 0; v < vv; v++)
                    for (int h = 0; h < hh; h++) {
                        uint32_t bx = mx * (uint32_t)hh + (uint32_t)h, by = my * (uint32_t)vv + (uint32_t)v;
                        int16_t *b = w->coef + (k->base + (size_t)by * k->bw + bx) * 64;
                        int sz = descodifica(&l, &t[0][k->td]);
                        if (sz < 0 || sz > 11) return JG_ROTA;
                        pred[orden[i]] += extiende(recibe(&l, sz), sz);
                        if (pred[orden[i]] < -32768 || pred[orden[i]] > 32767) return JG_ROTA;
                        b[0] = (int16_t)pred[orden[i]];
                        for (int q = 1; q < 64;) {
                            int rs = descodifica(&l, &t[1][k->ta]);
                            if (rs < 0) return JG_ROTA;
                            int r = rs >> 4, sa = rs & 15;
                            if (!sa) {
                                if (r != 15) break;             /* EOB */
                                q += 16;                        /* ZRL */
                                continue;
                            }
                            q += r;
                            if (q > 63 || sa > 10) return JG_ROTA;
                            b[q++] = (int16_t)extiende(recibe(&l, sa), sa);
                        }
                    }
            }
            if (l.pasado) return JG_ROTA;
        }
    (void)total;

    /* 4. la cabecera: la misma (sin su DRI y con otro, si se pide) */
    if (reinicio >= 0) ri = (uint32_t)reinicio;
    struct escritor wr = { s, cabe, 0, 0, 0, 0 };
    for (o = 0; o < sos;) {
        size_t largo;
        if (o == 0) largo = 0;
        else if (e[o + 1] == 0xFF) { o++; continue; }
        else if (e[o + 1] == 0x01 || (e[o + 1] >= 0xD0 && e[o + 1] <= 0xD7)) largo = 0;
        else largo = (size_t)e[o + 2] << 8 | e[o + 3];
        if (!(reinicio >= 0 && o && e[o + 1] == 0xDD)) {
            if (wr.o + 2 + largo > cabe) return JG_NO_CABE;
            memcpy(s + wr.o, e + o, 2 + largo);
            wr.o += 2 + largo;
        }
        o += 2 + largo;
    }
    if (reinicio > 0) {
        if (wr.o + 6 > cabe) return JG_NO_CABE;
        uint8_t dri[6] = { 0xFF, 0xDD, 0, 4, (uint8_t)(ri >> 8), (uint8_t)ri };
        memcpy(s + wr.o, dri, 6);
        wr.o += 6;
    }
    if (wr.o + (datos - sos) > cabe) return JG_NO_CABE;
    memcpy(s + wr.o, e + sos, datos - sos);
    wr.o += datos - sos;

    /* 5. codificar los bloques [F.1.2]: el de (x, y) es el de (an − 1 − x, al − 1 − y), con el signo de los
     * coeficientes impares cambiado */
    int8_t signo[64];
    for (int q = 0; q < 64; q++) signo[q] = (int8_t)(gira && ((ZZ[q] >> 3) + (ZZ[q] & 7)) & 1 ? -1 : 1);
    pred[0] = pred[1] = pred[2] = pred[3] = 0;
    uint32_t rst = 0;
    hechas = 0;
    for (uint32_t my = 0; my < mcuy; my++)
        for (uint32_t mx = 0; mx < mcux; mx++, hechas++) {
            if (ri && hechas && hechas % ri == 0) {
                vacia(&wr);
                marca(&wr, (uint8_t)(0xD0 + (rst++ & 7)));
                pred[0] = pred[1] = pred[2] = pred[3] = 0;
            }
            for (int i = 0; i < ns; i++) {
                struct comp *k = &c[orden[i]];
                int hh = ns == 1 ? 1 : k->h, vv = ns == 1 ? 1 : k->v;
                for (int v = 0; v < vv; v++)
                    for (int h = 0; h < hh; h++) {
                        uint32_t bx = mx * (uint32_t)hh + (uint32_t)h, by = my * (uint32_t)vv + (uint32_t)v;
                        if (gira) { bx = k->bw - 1 - bx; by = k->bh - 1 - by; }
                        const int16_t *b = w->coef + (k->base + (size_t)by * k->bw + bx) * 64;
                        int32_t dc = b[0], dif = dc - pred[orden[i]];
                        pred[orden[i]] = dc;
                        int sz = categoria(dif);
                        if (sz > 11) return JG_ROTA;
                        if (codifica(&wr, &t[0][k->td], sz)) return JG_TABLA;
                        pon_bits(&wr, (uint32_t)(dif < 0 ? dif - 1 : dif), sz);
                        int r = 0;
                        for (int q = 1; q < 64; q++) {
                            int32_t a = b[q] * signo[q];
                            if (!a) { r++; continue; }
                            while (r > 15) {
                                if (codifica(&wr, &t[1][k->ta], 0xF0)) return JG_TABLA;
                                r -= 16;
                            }
                            int sa = categoria(a);
                            if (sa > 10) return JG_ROTA;
                            if (codifica(&wr, &t[1][k->ta], r << 4 | sa)) return JG_TABLA;
                            pon_bits(&wr, (uint32_t)(a < 0 ? a - 1 : a), sa);
                            r = 0;
                        }
                        if (r && codifica(&wr, &t[1][k->ta], 0x00)) return JG_TABLA;
                    }
            }
            if (wr.lleno) return JG_NO_CABE;
        }
    vacia(&wr);
    marca(&wr, 0xD9);
    if (wr.lleno) return JG_NO_CABE;
    return (long)wr.o;
}
