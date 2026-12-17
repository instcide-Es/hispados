/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/pe64.c - WDDMD: el cargador de un .sys de Windows
 * (PE32+ de x86-64, «nativo»). Pone las secciones en memoria, aplica las
 * reubicaciones y resuelve las importaciones contra lo nuestro (ntos.c). Lo
 * que no tenemos se queda en un tropiezo que dice su nombre si el driver
 * llega a llamarlo: así el informe puede decir «pide N, faltan estas».
 * El formato PE está en la especificación pública de Microsoft (PE/COFF).
 * No se mira el código del driver: solo sus tablas.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "wd.h"

const char *pe_error = "";

/* Topes de las importaciones: un driver de verdad pide unos cientos de
 * funciones de unas pocas bibliotecas; más que esto es un archivo roto. */
#define PE_DLLS    64        /* descriptores de importación */
#define PE_IMPORTA 16384     /* funciones en total (y n_imp, un int, no se desborda) */
#define PE_NOMBRE  512       /* largo máximo de un nombre, con su cero */

static uint16_t l16(const unsigned char *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t l32(const unsigned char *p) { return l16(p) | (uint32_t)l16(p + 2) << 16; }
static uint64_t l64(const unsigned char *p) { return l32(p) | (uint64_t)l32(p + 4) << 32; }

/* el tropiezo de una función que falta: «mov rcx, nombre; mov rax, falta; jmp rax» */
static unsigned char *tropiezos; static size_t trop_n;
static MS void falta(const char *nombre)
{
    wd_muere("el driver ha llamado a «%s», que WDDMD todavía no tiene", nombre);
}
/* Cada función de Windows que el driver importa pasa por un «paso»: apunta
 * la llamada en una rueda (las últimas 4096, por orden), la cuenta y salta a
 * la nuestra. Así, si el driver se para o dice que no, se sabe qué pidió a
 * Windows justo antes; y al acabar, cuáles ha usado de verdad. (Es mirar qué
 * pide el driver, no su código.) */
volatile int pe_ultima = -1;
int wd_ultimas = 60;
#define PE_RUEDA 4096
static uint32_t pe_rueda[PE_RUEDA]; static uint64_t pe_rueda_n;      /* las últimas llamadas, por orden */
static void *paso(struct imagen *im, int i, void *destino)
{
    /*  mov r11, &n; mov r10, [r11]; inc qword [r11]; and r10d, 0FFFh; mov r11, &rueda; mov dword [r11 + r10*4], i;
     *  mov r11, &cuenta[i]; inc dword [r11]; mov r11, destino; jmp r11        (r10 y r11: de usar y tirar) */
    if (!tropiezos || trop_n + 72 > (1 << 20)) return destino;
    unsigned char *t = tropiezos + trop_n; trop_n += 72;
    uint64_t pn = (uint64_t)(uintptr_t)&pe_rueda_n, pr = (uint64_t)(uintptr_t)pe_rueda, c = (uint64_t)(uintptr_t)&im->imp_cuenta[i], d = (uint64_t)(uintptr_t)destino;
    uint32_t idx = (uint32_t)i, masc = PE_RUEDA - 1; unsigned char *p = t;
    *p++ = 0x49; *p++ = 0xBB; memcpy(p, &pn, 8); p += 8;
    *p++ = 0x4D; *p++ = 0x8B; *p++ = 0x13;
    *p++ = 0x49; *p++ = 0xFF; *p++ = 0x03;
    *p++ = 0x41; *p++ = 0x81; *p++ = 0xE2; memcpy(p, &masc, 4); p += 4;
    *p++ = 0x49; *p++ = 0xBB; memcpy(p, &pr, 8); p += 8;
    *p++ = 0x43; *p++ = 0xC7; *p++ = 0x04; *p++ = 0x93; memcpy(p, &idx, 4); p += 4;
    *p++ = 0x49; *p++ = 0xBB; memcpy(p, &c, 8); p += 8;
    *p++ = 0x41; *p++ = 0xFF; *p++ = 0x03;
    *p++ = 0x49; *p++ = 0xBB; memcpy(p, &d, 8); p += 8;
    *p++ = 0x41; *p++ = 0xFF; *p++ = 0xE3;
    return t;
}
/* una función que el driver pide por su nombre mientras corre (MmGetSystemRoutineAddress): también por un paso,
 * para que salga en la rueda y en la cuenta. Cada una en su página (se escribe y luego pasa a ser de ejecutar) */
static struct imagen *im_cargada;
void *pe_paso_nombre(const char *nombre, void *destino)
{
    struct imagen *im = im_cargada;
    if (!im || !destino || nt_es_dato(nombre) || im->n_imp >= PE_IMPORTA) return destino;
    for (int i = 0; i < im->n_imp; i++) if (im->imp_dinamica && im->imp_dinamica[i] && !strcmp(im->imp_nombre[i], nombre)) return im->imp_dinamica[i];
    unsigned char *antes = tropiezos; size_t antes_n = trop_n;
    tropiezos = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (tropiezos == MAP_FAILED) { tropiezos = antes; return destino; }
    trop_n = 0;
    int i = im->n_imp; im->imp_nombre[i] = strdup(nombre);
    void *p = paso(im, i, destino);
    mprotect(tropiezos, 4096, PROT_READ | PROT_EXEC);
    tropiezos = antes; trop_n = antes_n;
    if (!im->imp_dinamica) im->imp_dinamica = calloc(PE_IMPORTA, sizeof *im->imp_dinamica);
    if (im->imp_dinamica) im->imp_dinamica[i] = p;
    im->n_imp++; im->n_dinamicas++;
    return p;
}
struct imagen *pe_im;                                   /* la del driver en marcha (para decir sus últimas llamadas desde cualquier sitio) */
void pe_ultimas_ya(int cuantas) { if (pe_im) pe_ultimas(pe_im, cuantas); }
/* las últimas «cuantas» llamadas del driver a Windows, por orden (las repetidas seguidas, juntas) */
void pe_ultimas(struct imagen *im, int cuantas)
{
    pe_im = im;
    uint64_t n = pe_rueda_n; if (!n) return;
    if ((uint64_t)cuantas > n) cuantas = (int)n;
    if (cuantas > PE_RUEDA) cuantas = PE_RUEDA;
    char l[900]; size_t k = 0; uint32_t antes = 0xFFFFFFFF; int rep = 0;
    wd_di("las últimas %d llamadas del driver a Windows, por orden (de %llu):", cuantas, (unsigned long long)n);
    for (uint64_t q = n - (uint64_t)cuantas; q <= n; q++) {
        uint32_t i = q < n ? pe_rueda[q & (PE_RUEDA - 1)] : 0xFFFFFFFE;
        if (i == antes) { rep++; continue; }
        if (antes != 0xFFFFFFFF && antes < (uint32_t)im->n_imp) {
            if (rep > 1) k += (size_t)snprintf(l + k, sizeof l - k, "%s%s x%d", k ? " > " : "", im->imp_nombre[antes], rep);
            else k += (size_t)snprintf(l + k, sizeof l - k, "%s%s", k ? " > " : "", im->imp_nombre[antes]);
            if (k > 760) { wd_di("  %s", l); k = 0; }
        }
        antes = i; rep = 1;
    }
    if (k) wd_di("  %s", l);
    pe_ultima = (int)pe_rueda[(n - 1) & (PE_RUEDA - 1)];
}
static void *tropiezo(const char *nombre)
{
    /* (B7) se escriben con la memoria de leer y escribir; al acabar de
     * cargar pasa a ser de leer y ejecutar: nunca las dos cosas a la vez */
    if (!tropiezos) {
        tropiezos = mmap(NULL, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (tropiezos == MAP_FAILED) { tropiezos = NULL; return NULL; }
    }
    if (trop_n + 32 > (1 << 20)) return NULL;
    unsigned char *t = tropiezos + trop_n; trop_n += 32;
    uint64_t n = (uint64_t)(uintptr_t)strdup(nombre), f = (uint64_t)(uintptr_t)falta;
    t[0] = 0x48; t[1] = 0xB9; memcpy(t + 2, &n, 8);
    t[10] = 0x48; t[11] = 0xB8; memcpy(t + 12, &f, 8);
    t[20] = 0xFF; t[21] = 0xE0;
    return t;
}

static int dentro(size_t tam, uint64_t rva, uint64_t n) { return rva <= tam && n <= tam - rva; }
/* ¿hay un nombre (con su cero) en m+rva, de PE_NOMBRE octetos como mucho? */
static int nombre_en(const unsigned char *m, size_t tam, uint64_t rva)
{
    if (!dentro(tam, rva, 1)) return 0;
    size_t n = tam - rva; if (n > PE_NOMBRE) n = PE_NOMBRE;
    return memchr(m + rva, 0, n) != NULL;
}

int pe_carga(const char *ruta, struct imagen *im, busca_fn busca, int solo_mirar)
{
    memset(im, 0, sizeof *im);
    tropiezos = NULL; trop_n = 0;
    if (!solo_mirar) { tropiezos = mmap(NULL, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (tropiezos == MAP_FAILED) tropiezos = NULL; }
    im->imp_nombre = calloc(PE_IMPORTA, sizeof *im->imp_nombre); im->imp_cuenta = calloc(PE_IMPORTA, sizeof *im->imp_cuenta);
    if (!im->imp_nombre || !im->imp_cuenta) { pe_error = "sin memoria"; return -1; }
    long nf; unsigned char *a; int a_mia = 1;
    size_t npre; const unsigned char *dpre = wd_octetos(ruta, &npre);
    if (dpre) {                                         /* leído antes de enjaularse: tal cual, sin copia */
        nf = (long)npre; a = (unsigned char *)dpre; a_mia = 0;
        if (nf < 0x200 || nf > (512L << 20)) { pe_error = "tamaño raro"; return -1; }
    } else {
        FILE *f = fopen(ruta, "rb");
        if (!f) { pe_error = "no se puede abrir"; return -1; }
        fseek(f, 0, SEEK_END); nf = ftell(f); rewind(f);
        if (nf < 0x200 || nf > (512L << 20)) { fclose(f); pe_error = "tamaño raro"; return -1; }
        a = malloc((size_t)nf);
        if (!a || fread(a, 1, (size_t)nf, f) != (size_t)nf) { fclose(f); free(a); pe_error = "no se puede leer"; return -1; }
        fclose(f);
    }
    const char *barra = strrchr(ruta, '/');
    snprintf(im->nombre, sizeof im->nombre, "%s", barra ? barra + 1 : ruta);

    pe_error = "no es un PE de 64 bits";
    if (l16(a) != 0x5A4D) goto mal;
    uint32_t pe = l32(a + 0x3C);
    if (pe > (uint32_t)nf - 0x108 || l32(a + pe) != 0x4550) goto mal;
    if (l16(a + pe + 4) != 0x8664) { pe_error = "no es de x86-64"; goto mal; }
    unsigned nsec = l16(a + pe + 6), topc = l16(a + pe + 20);
    unsigned char *op = a + pe + 24;
    if (l16(op) != 0x20B) goto mal;
    uint64_t base = l64(op + 24);
    uint32_t tam = l32(op + 56), cab = l32(op + 60), entrada = l32(op + 16);
    uint32_t ndir = l32(op + 108);
    if (tam < 0x1000 || tam > (512u << 20) || cab > (uint32_t)nf || cab > tam) goto mal;
    /* los directorios que dice NumberOfRvaAndSizes tienen que caber en
     * SizeOfOptionalHeader (112 octetos fijos + 8 por directorio); de los
     * que haya, solo se miran los 16 que define la especificación */
    if (topc < 112 || ndir > (topc - 112u) / 8) { pe_error = "directorios de datos mal"; goto mal; }
    if (ndir > 16) ndir = 16;
    unsigned char *sec = op + topc;
    if ((size_t)(sec - a) + nsec * 40u > (size_t)nf) goto mal;

    /* (B7) la imagen se prepara de leer y escribir; al final cada sección
     * queda con lo suyo (código: leer y ejecutar; datos: leer y escribir; lo
     * demás: leer). Nunca de escribir y ejecutar a la vez. */
    unsigned char *m = mmap(NULL, ((size_t)tam + 0xFFF) & ~(size_t)0xFFF, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m == MAP_FAILED) { pe_error = "sin memoria"; goto mal; }
    memcpy(m, a, cab);
    pe_error = "sección fuera del archivo";
    int entrada_bien = 0;
    for (unsigned i = 0; i < nsec; i++) {
        unsigned char *s = sec + 40 * i;
        uint32_t vt = l32(s + 8), va = l32(s + 12), rt = l32(s + 16), ro = l32(s + 20), car = l32(s + 36);
        uint32_t n = rt < vt ? rt : vt;
        if (!dentro(tam, va, vt) || ro > (uint32_t)nf || n > (uint32_t)nf - ro) { munmap(m, tam); goto mal; }
        memcpy(m + va, a + ro, n);
        /* IMAGE_SCN_MEM_EXECUTE (20000000h) */
        if ((car & 0x20000000u) && entrada >= va && entrada - va < vt) entrada_bien = 1;
    }
    /* el punto de entrada (DriverEntry), dentro de la imagen y de una
     * sección ejecutable; si no, no se carga (ni se salta allí) */
    if (!entrada || entrada >= tam || !entrada_bien) { pe_error = "punto de entrada fuera del código"; munmap(m, tam); goto mal; }
    /* las reubicaciones (directorio 5): solo las de 64 bits (tipo 10) */
    uint64_t delta = (uint64_t)(uintptr_t)m - base;
    uint32_t rr = ndir > 5 ? l32(op + 112 + 5 * 8) : 0, rn = ndir > 5 ? l32(op + 112 + 5 * 8 + 4) : 0;
    /* cargada en otra base y sin reubicaciones (el directorio 5 falta o
     * está a cero): las direcciones de dentro serían las de la base pedida,
     * así que no se carga */
    if (delta && (!rr || !rn)) { pe_error = "sin reubicaciones"; munmap(m, tam); goto mal; }
    if (rr && rn) {
        pe_error = "reubicaciones mal";
        if (!dentro(tam, rr, rn)) { munmap(m, tam); goto mal; }
        for (uint32_t o = 0; o + 8 <= rn;) {
            uint32_t pag = l32(m + rr + o), blo = l32(m + rr + o + 4);
            if (blo < 8 || blo > rn - o) break;
            for (uint32_t k = 8; k + 2 <= blo; k += 2) {
                unsigned e = l16(m + rr + o + k), tipo = e >> 12;
                if (tipo == 0) continue;
                if (tipo != 10 || !dentro(tam, (uint64_t)pag + (e & 0xFFF), 8)) { munmap(m, tam); goto mal; }
                uint64_t *p = (uint64_t *)(m + pag + (e & 0xFFF));
                uint64_t v; memcpy(&v, p, 8); v += delta; memcpy(p, &v, 8);
            }
            o += blo;
        }
    }
    /* las importaciones (directorio 1) */
    if (ndir > 1) {
        uint32_t ir = l32(op + 112 + 8);
        pe_error = "importaciones mal";
        /* con topes: PE_DLLS descriptores y PE_IMPORTA funciones en total
         * (un .sys fabricado podía pedir miles de millones y no acabar) */
        unsigned ndll = 0;
        for (uint32_t d = ir; ir && dentro(tam, d, 20); d += 20) {
            uint32_t ilt = l32(m + d), nom = l32(m + d + 12), iat = l32(m + d + 16);
            if (!nom) break;
            if (++ndll > PE_DLLS) { pe_error = "importaciones mal: demasiadas bibliotecas"; munmap(m, tam); goto mal; }
            if (!nombre_en(m, tam, nom)) { munmap(m, tam); goto mal; }
            const char *dll = (const char *)m + nom;
            if (!ilt) ilt = iat;
            for (uint32_t k = 0; dentro(tam, (uint64_t)ilt + k, 8) && dentro(tam, (uint64_t)iat + k, 8); k += 8) {
                uint64_t v = l64(m + ilt + k);
                if (!v) break;
                if (im->n_imp >= PE_IMPORTA) { pe_error = "importaciones mal: demasiadas funciones"; munmap(m, tam); goto mal; }
                char num[24]; const char *n;
                if (v >> 63) { snprintf(num, sizeof num, "#%u", (unsigned)(v & 0xFFFF)); n = num; }
                else {
                    if (!nombre_en(m, tam, (v & 0x7FFFFFFF) + 2)) { munmap(m, tam); goto mal; }
                    n = (const char *)m + (v & 0x7FFFFFFF) + 2;
                }
                void *p = busca ? busca(dll, n) : NULL;
                int este = im->n_imp;
                im->imp_nombre[este] = strdup(n);
                im->n_imp++;
                if (p && nt_compromiso(n)) im->n_compromiso++;
                if (!p) {
                    im->n_faltan++;
                    if (solo_mirar || wd_charla) wd_di("  falta: %s de %s", n, dll);
                    char entero[160]; snprintf(entero, sizeof entero, "%s (%s)", n, dll);
                    p = tropiezo(entero);
                } else if (solo_mirar > 1) wd_di("  tiene: %s de %s%s", n, dll, nt_compromiso(n) ? " (de compromiso)" : "");
                if (!solo_mirar && !nt_es_dato(n)) p = paso(im, este, p);
                uint64_t q = (uint64_t)(uintptr_t)p; memcpy(m + iat + k, &q, 8);
            }
        }
    }
    /* La «galleta» de la pila (directorio 10, configuración de carga, campo
     * SecurityCookie): Windows le pone un valor al azar al cargar el driver, y
     * el driver se para solo si se encuentra el de fábrica. */
    if (ndir > 10) {
        uint32_t cr = l32(op + 112 + 10 * 8), cn = l32(op + 112 + 10 * 8 + 4);
        if (cr && cn >= 0x60 && dentro(tam, cr, 0x60)) {
            uint64_t donde = l64(m + cr + 0x58);
            if (donde >= (uint64_t)(uintptr_t)m && donde - (uint64_t)(uintptr_t)m <= tam - 8) {
                uint64_t g = 0;
                wd_azar(&g, 8);
                g = (g ^ (uint64_t)(uintptr_t)m ^ 0x5DEECE66Dull) & 0x0000FFFFFFFFFFFFull;
                if (!g || g == 0x2B992DDFA232ull) g = 0x1F2E3D4C5B6Aull;
                memcpy((void *)(uintptr_t)donde, &g, 8);
            }
        }
    }
    /* (B7) los permisos de cada sección. Una sección que pide escribir y
     * ejecutar a la vez se queda sin ejecutar (y se dice): ningún driver de
     * hoy la trae. Solo mirando no se toca nada (no se va a ejecutar). */
    if (!solo_mirar) {
        mprotect(m, 0x1000, PROT_READ);
        for (unsigned i = 0; i < nsec; i++) {
            unsigned char *s = sec + 40 * i;
            uint32_t vt = l32(s + 8), va = l32(s + 12), car = l32(s + 36);
            if (!vt || (va & 0xFFF)) continue;
            int prot = PROT_READ;
            if (car & 0x80000000u) prot |= PROT_WRITE;
            else if (car & 0x20000000u) prot |= PROT_EXEC;
            if ((car & 0x80000000u) && (car & 0x20000000u)) {
                char ns[9]; memcpy(ns, s, 8); ns[8] = 0;
                wd_di("la sección «%s» del driver pide escribir y ejecutar a la vez: se deja sin ejecutar", ns);
            }
            if (mprotect(m + va, ((size_t)vt + 0xFFF) & ~(size_t)0xFFF, prot)) { pe_error = "no se pueden poner los permisos de una sección"; munmap(m, tam); goto mal; }
        }
        if (tropiezos && mprotect(tropiezos, 1 << 20, PROT_READ | PROT_EXEC)) { pe_error = "no se pueden poner los permisos de los tropiezos"; munmap(m, tam); goto mal; }
    }
    if (a_mia) free(a);
    im->base = m; im->tam = tam; im->base_pedida = base;
    if (!solo_mirar) im_cargada = im;
    im->entrada = entrada ? m + entrada : NULL;
    pe_error = "";
    return 0;
mal:
    if (a_mia) free(a);
    return -1;
}

/* lo que el driver ha usado de Windows, por orden de veces */
void pe_usadas(struct imagen *im)
{
    int usadas = 0, comp = 0;
    for (int i = 0; i < im->n_imp; i++) if (im->imp_cuenta[i]) { usadas++; comp += nt_compromiso(im->imp_nombre[i]); }
    wd_di("de las %d funciones de Windows que pide (%d de ellas, por su nombre al correr), el driver ha llamado a %d (%d de ellas, de compromiso):", im->n_imp, im->n_dinamicas, usadas, comp);
    char l[900]; size_t k = 0;
    for (int i = 0; i < im->n_imp; i++) {
        if (!im->imp_cuenta[i]) continue;
        k += (size_t)snprintf(l + k, sizeof l - k, "%s%s%s x%u", k ? ", " : "", im->imp_nombre[i], nt_compromiso(im->imp_nombre[i]) ? "*" : "", im->imp_cuenta[i]);
        if (k > 700) { wd_di("  %s", l); k = 0; }
    }
    if (k) wd_di("  %s", l);
    pe_ultimas(im, wd_ultimas);
}
