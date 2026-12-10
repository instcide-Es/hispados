/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/avi.c - Hispa-64, la cámara: el escritor de
 * vídeo .AVI con las imágenes en JPEG (avi.h). */
#include <stdlib.h>
#include <string.h>
#include "avi.h"

#define CABECERA 224                /* hasta el primer trozo de «movi» */

static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void p16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

/* la cabecera entera (CABECERA octetos), con lo que se sabe */
static void cabecera(const struct avi *a, uint8_t *c, uint64_t dura_us, uint32_t movi, uint32_t total)
{
    uint32_t us = 33333, ritmo = 30000;         /* (por imagen; y las imágenes por cada 1.000 segundos) */
    if (a->ritmo) {
        /* (un ritmo fijo: cada imagen, en su casilla; las casillas sin imagen, trozos vacíos) */
        ritmo = a->ritmo < 100 ? 100 : a->ritmo > 1000000 ? 1000000 : a->ritmo;
        us = (uint32_t)(1000000000ull / ritmo);
    } else if (a->tramas && dura_us) {
        uint64_t x = dura_us / a->tramas;
        us = x < 1000 ? 1000 : x > 10000000 ? 10000000 : (uint32_t)x;
        x = (uint64_t)a->tramas * 1000000000ull / dura_us;
        ritmo = x < 100 ? 100 : x > 1000000 ? 1000000 : (uint32_t)x;
    }
    memset(c, 0, CABECERA);
    memcpy(c, "RIFF", 4); p32(c + 4, total - 8); memcpy(c + 8, "AVI ", 4);
    memcpy(c + 12, "LIST", 4); p32(c + 16, 192); memcpy(c + 20, "hdrl", 4);
    /* avih */
    memcpy(c + 24, "avih", 4); p32(c + 28, 56);
    p32(c + 32, us);                            /* dwMicroSecPerFrame */
    p32(c + 36, (uint32_t)((uint64_t)a->mayor * ritmo / 1000));     /* dwMaxBytesPerSec */
    p32(c + 44, 0x10);                          /* dwFlags: tiene índice */
    p32(c + 48, a->tramas);                     /* dwTotalFrames */
    p32(c + 56, 1);                             /* dwStreams */
    p32(c + 60, a->mayor);                      /* dwSuggestedBufferSize */
    p32(c + 64, a->ancho); p32(c + 68, a->alto);
    /* el flujo de vídeo */
    memcpy(c + 88, "LIST", 4); p32(c + 92, 116); memcpy(c + 96, "strl", 4);
    memcpy(c + 100, "strh", 4); p32(c + 104, 56);
    memcpy(c + 108, "vids", 4); memcpy(c + 112, "MJPG", 4);
    p32(c + 128, 1000);                         /* dwScale */
    p32(c + 132, ritmo);                        /* dwRate: ritmo / 1000 imágenes por segundo */
    p32(c + 140, a->tramas);                    /* dwLength */
    p32(c + 144, a->mayor);                     /* dwSuggestedBufferSize */
    p32(c + 148, 0xFFFFFFFFu);                  /* dwQuality: la de serie */
    p16(c + 160, a->ancho); p16(c + 162, a->alto);          /* rcFrame (derecha y abajo) */
    memcpy(c + 164, "strf", 4); p32(c + 168, 40);
    p32(c + 172, 40); p32(c + 176, a->ancho); p32(c + 180, a->alto);
    p16(c + 184, 1); p16(c + 186, 24);          /* un plano, 24 bits */
    memcpy(c + 188, "MJPG", 4);
    p32(c + 192, a->ancho * a->alto * 3);
    /* movi */
    memcpy(c + 212, "LIST", 4); p32(c + 216, movi); memcpy(c + 220, "movi", 4);
}

int avi_empieza(struct avi *a, const char *ruta, uint32_t ancho, uint32_t alto, uint32_t ritmo)
{
    uint8_t c[CABECERA];
    memset(a, 0, sizeof *a);
    a->ancho = ancho; a->alto = alto; a->ritmo = ritmo;
    a->f = fopen(ruta, "wb");
    if (!a->f) return -1;
    /* a trozos grandes: en una memoria USB, muchas escrituras pequeñas son mucho más lentas que pocas grandes */
    a->saco = malloc(AVI_SACO);
    if (a->saco) setvbuf(a->f, a->saco, _IOFBF, AVI_SACO);
    cabecera(a, c, 0, 4, CABECERA);
    if (fwrite(c, 1, CABECERA, a->f) != CABECERA) { fclose(a->f); a->f = NULL; free(a->saco); a->saco = NULL; return -1; }
    a->escrito = CABECERA;
    return 0;
}

int avi_trama(struct avi *a, const uint8_t *jpg, uint32_t n)
{
    uint8_t t[8];
    uint32_t relleno = n & 1;
    if (!a->f || a->mal) return -1;
    /* lo que quedaría: esta imagen y el índice entero */
    if (a->escrito + 8 + n + relleno + 16ull * (a->tramas + 1) + 8 > AVI_TOPE) return -2;
    if (a->tramas == a->cabe) {
        uint32_t m = a->cabe ? a->cabe * 2 : 1024;
        uint32_t *x = realloc(a->indice, (size_t)m * 2 * sizeof *x);
        if (!x) { a->mal = 1; return -1; }
        a->indice = x; a->cabe = m;
    }
    memcpy(t, "00dc", 4); p32(t + 4, n);
    if (fwrite(t, 1, 8, a->f) != 8 || (n && fwrite(jpg, 1, n, a->f) != n) || (relleno && fputc(0, a->f) == EOF)) { a->mal = 1; return -1; }
    a->indice[2 * a->tramas] = (uint32_t)(a->escrito - (CABECERA - 4));     /* desde la palabra «movi» */
    a->indice[2 * a->tramas + 1] = n;
    a->tramas++;
    if (n) a->con_imagen++;
    if (n > a->mayor) a->mayor = n;
    a->escrito += 8 + n + relleno;
    return 0;
}

int avi_acaba(struct avi *a, uint64_t dura_us)
{
    uint8_t c[CABECERA], t[16];
    int bien;
    if (!a->f) return -1;
    bien = !a->mal;
    uint32_t movi = (uint32_t)(a->escrito - (CABECERA - 4));
    memcpy(t, "idx1", 4); p32(t + 4, a->tramas * 16);
    if (bien && fwrite(t, 1, 8, a->f) != 8) bien = 0;
    for (uint32_t i = 0; bien && i < a->tramas; i++) {
        memcpy(t, "00dc", 4); p32(t + 4, a->indice[2 * i + 1] ? 0x10 : 0);   /* AVIIF_KEYFRAME: todas lo son (las vacías, no) */
        p32(t + 8, a->indice[2 * i]); p32(t + 12, a->indice[2 * i + 1]);
        if (fwrite(t, 1, 16, a->f) != 16) bien = 0;
    }
    cabecera(a, c, dura_us, movi, (uint32_t)(a->escrito + 8 + 16ull * a->tramas));
    if (bien && (fseek(a->f, 0, SEEK_SET) != 0 || fwrite(c, 1, CABECERA, a->f) != CABECERA)) bien = 0;
    if (fclose(a->f) != 0) bien = 0;
    a->f = NULL;
    free(a->saco); a->saco = NULL;
    free(a->indice); a->indice = NULL; a->cabe = 0;
    return bien ? 0 : -1;
}
