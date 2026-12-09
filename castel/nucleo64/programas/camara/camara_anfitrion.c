/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/camara_anfitrion.c - Hispa-64, la cámara: el
 * núcleo de mentira para probar el servicio CAMARAD en Linux (con ASan y
 * UBSan), sin Hispa-64 y sin cámara: contesta a las llamadas 640 a 647 como
 * usbcam64.cas con una cámara como la de camara_falsa.py dentro:
 *   CAM_DESC      el descriptor de configuración (MCAMARA vuelca)
 *   CAM_TRAMAS    la carpeta de las tramas tNN.sin (MCAMARA tramas)
 *   CAM_PERMISO   «si» (de serie), «no», o «tarde» (nadie contesta)
 *   CAM_FALLOS    «1»: de vez en cuando una trama con el bit de error, una
 *                 con un paquete perdido (el 0xFFFF del núcleo) y basura
 *   CAM_GRANEL    «1»: el vídeo, a granel (envíos de CAM_CARGA octetos,
 *                 de serie 3.072; más de 32.768 se parten en dos lecturas)
 *   CAM_APAGA_EN  N: tras N lecturas el «núcleo» la apaga solo (como cuando
 *                 se quita el permiso)
 * Si en el trato se le pide el formato 2 (YUY2, sin comprimir), manda tramas
 * crudas de 640 x 480 (614.400 octetos; el octeto i vale i mod 251). */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "cam64.h"

static uint8_t desc[16384];
static size_t ndesc;
static uint8_t *tramas[100];
static uint32_t ltramas[100];
static int ntramas, listo;
static pthread_mutex_t mf = PTHREAD_MUTEX_INITIALIZER;
static int encendida, granel, fallos, lecturas, apaga_en;
static uint32_t carga = 3072;
static uint8_t trato[34];
static int firme, n_trama, fid;
static uint8_t cola[4u << 20];      /* lo que queda por dar: [largo de 16 bits][paquete]... (granel: envíos enteros) */
static size_t cola_n, cola_o;

static void prepara(void)
{
    const char *d = getenv("CAM_DESC"), *t = getenv("CAM_TRAMAS");
    char nombre[600];
    FILE *f;
    if (listo) return;
    listo = 1;
    granel = getenv("CAM_GRANEL") && atoi(getenv("CAM_GRANEL"));
    fallos = getenv("CAM_FALLOS") && atoi(getenv("CAM_FALLOS"));
    apaga_en = getenv("CAM_APAGA_EN") ? atoi(getenv("CAM_APAGA_EN")) : 0;
    if (getenv("CAM_CARGA")) carga = (uint32_t)atoi(getenv("CAM_CARGA"));
    if (carga < 64) carga = 64;
    if (d && (f = fopen(d, "rb"))) { ndesc = fread(desc, 1, sizeof desc, f); fclose(f); }
    if (granel && ndesc) {
        /* sin las variantes 1 a 7 y con un extremo a granel en la variante 0 de la interfaz 1 */
        static uint8_t s[16384];
        size_t o = 0, m = 0;
        int dentro = 1;
        while (o + 2 <= ndesc && desc[o] >= 2 && o + desc[o] <= ndesc) {
            if (desc[o + 1] == 4) { dentro = desc[o + 3] == 0; if (dentro && desc[o + 2] == 1) desc[o + 4] = 1; }
            if (dentro) { memcpy(s + m, desc + o, desc[o]); m += desc[o]; }
            o += desc[o];
        }
        static const uint8_t ext[7] = { 7, 5, 0x81, 2, 0x00, 0x02, 0 };
        memcpy(s + m, ext, 7); m += 7;
        s[2] = (uint8_t)m; s[3] = (uint8_t)(m >> 8);
        memcpy(desc, s, m); ndesc = m;
    }
    for (int i = 0; t && i < 100; i++) {
        snprintf(nombre, sizeof nombre, "%s/t%02d.sin", t, i);
        if (!(f = fopen(nombre, "rb"))) break;
        tramas[i] = malloc(400000);
        ltramas[i] = (uint32_t)fread(tramas[i], 1, 400000, f);
        fclose(f);
        ntramas = i + 1;
    }
}

static void mete(const uint8_t *p, size_t n)
{
    if (cola_n + 2 + n > sizeof cola) return;
    cola[cola_n] = (uint8_t)n; cola[cola_n + 1] = (uint8_t)(n >> 8);
    if (n != 0xFFFF) memcpy(cola + cola_n + 2, p, n); else n = 0;
    cola_n += 2 + n;
}

/* la trama siguiente, en paquetes (o en envíos a granel, partidos en lecturas de 32.768) */
static void otra_trama(void)
{
    static uint8_t pq[70000];
    static uint8_t cruda[640 * 480 * 2];
    int k = n_trama++;
    const uint8_t *t;
    uint32_t n, c = carga - 12;
    if (trato[2] == 2) {
        /* sin comprimir: una trama YUY2 de 640 x 480 */
        if (!cruda[1]) for (uint32_t i = 0; i < sizeof cruda; i++) cruda[i] = (uint8_t)(i % 251);
        t = cruda; n = sizeof cruda;
    } else {
        if (!ntramas) return;
        t = tramas[k % ntramas]; n = ltramas[k % ntramas];
    }
    int con_error = fallos && k % 7 == 6, pierde = fallos && k % 11 == 10, basura = fallos && k % 13 == 12;
    if (c > sizeof pq - 12) c = sizeof pq - 12;
    cola_n = cola_o = 0;
    for (uint32_t o = 0, i = 0; o < n; o += c, i++) {
        uint32_t x = n - o < c ? n - o : c;
        int ultimo = o + x >= n;
        memset(pq, 0, 12);
        pq[0] = 12;
        pq[1] = (uint8_t)(0x80 | 0x0C | fid | (ultimo ? 2 : 0) | (con_error && o == 0 ? 0x40 : 0));
        memcpy(pq + 12, t + o, x);
        if (pierde && i == 1 && !ultimo) { static const uint8_t nada = 0; mete(&nada, 0xFFFF); continue; }
        if (granel) {
            for (uint32_t d = 0; d < 12 + x; d += 32768) mete(pq + d, 12 + x - d < 32768 ? 12 + x - d : 32768);
        } else {
            mete(pq, 12 + x);
            if (i % 4 == 3) { pq[1] = (uint8_t)(0x80 | 0x0C | fid); mete(pq, 12); }     /* uno vacío, como las cámaras */
        }
    }
    if (basura) { static const uint8_t b[5] = { 99, 0xFF, 1, 2, 3 }; mete(b, 5); mete(b, 1); }      /* cabeceras que mienten */
    fid ^= 1;
}

long cam_falsa(long n, long a, long b, long c)
{
    long r = -EINVAL;
    pthread_mutex_lock(&mf);
    prepara();
    switch (n) {
    case SYS_CAM_APUNTA: r = 0; break;
    case SYS_CAM_INFO: {
        struct cam_info *i = (struct cam_info *)b;
        memset(i, 0, sizeof *i);
        if (ndesc) {
            i->fabricante = 0x13D3; i->producto = 0x5654; i->version = 0x100; i->velocidad = 3; i->control = 0; i->flujo = 1;
            i->granel = granel ? 0x81 : 0; i->descriptor = (uint32_t)ndesc; i->cambios = 1;
            snprintf(i->nombre, sizeof i->nombre, "Camara de mentira");
        }
        r = ndesc ? 1 : 0;
        break;
    }
    case SYS_CAM_DESCRIPTOR: memcpy((void *)b, desc, (size_t)c < ndesc ? (size_t)c : ndesc); r = (long)ndesc; break;
    case SYS_CAM_CONTROL: {
        int tipo = (int)(a >> 8 & 255), pet = (int)(a >> 16 & 255), valor = (int)(b & 0xFFFF), indice = (int)(b >> 16 & 0xFFFF), largo = (int)(b >> 32 & 0xFFFF);
        uint8_t *d = (uint8_t *)c;
        r = -EIO;
        if ((indice & 255) == 1 && (valor >> 8 == 1 || valor >> 8 == 2)) {
            if (tipo == 0x21 && pet == 1 && largo >= 26) {
                memset(trato, 0, sizeof trato);
                memcpy(trato, d, largo < 34 ? (size_t)largo : 34);
                if (trato[2] < 1 || trato[2] > 2) { trato[2] = 1; trato[3] = 2; }
                uint32_t mx = 614400;
                trato[18] = (uint8_t)mx; trato[19] = (uint8_t)(mx >> 8); trato[20] = (uint8_t)(mx >> 16); trato[21] = (uint8_t)(mx >> 24);
                trato[22] = (uint8_t)carga; trato[23] = (uint8_t)(carga >> 8); trato[24] = (uint8_t)(carga >> 16); trato[25] = (uint8_t)(carga >> 24);
                if (valor >> 8 == 2) firme = 1;
                r = largo;
            } else if (tipo == 0xA1 && pet == 0x81) {
                memcpy(d, trato, largo < 34 ? (size_t)largo : 34);
                r = largo < 34 ? largo : 34;
            }
        }
        break;
    }
    case SYS_CAM_PERMISO: {
        const char *p = getenv("CAM_PERMISO");
        r = !p || !strcmp(p, "si") ? 1 : !strcmp(p, "tarde") ? -ETIMEDOUT : -EACCES;
        break;
    }
    case SYS_CAM_ENCENDER:
        if (encendida) r = -EBUSY;
        else if (!firme) r = -EIO;
        else { encendida = 1; lecturas = 0; cola_n = cola_o = 0; n_trama = 0; fid = 0; r = 0; }
        break;
    case SYS_CAM_APAGAR: encendida = 0; firme = 0; r = 0; break;
    case SYS_CAM_RECIBE: {
        if (!encendida) { r = -ESHUTDOWN; break; }
        if (apaga_en && ++lecturas > apaga_en) { encendida = 0; r = -ESHUTDOWN; break; }
        if (cola_o >= cola_n) otra_trama();
        /* unos cuantos paquetes de cada vez */
        size_t o = 0;
        uint8_t *d = (uint8_t *)a;
        for (int k = 0; k < (trato[2] == 2 ? 40 : 5) && cola_o < cola_n; k++) {
            size_t l = (size_t)cola[cola_o] | (size_t)cola[cola_o + 1] << 8, m = l == 0xFFFF ? 0 : l;
            if (o + 2 + m > (size_t)b) break;
            memcpy(d + o, cola + cola_o, 2 + m);
            o += 2 + m; cola_o += 2 + m;
            if (granel) break;
        }
        r = (long)o;
        pthread_mutex_unlock(&mf);
        usleep(500);
        return r;
    }
    }
    pthread_mutex_unlock(&mf);
    return r;
}
