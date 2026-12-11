/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/mcamsrv.c - MCAMSRV, la prueba del servicio de la
 * cámara de Hispa-64 (CAMARAD) sin ventana: hace de programa que usa la
 * cámara, como la Cámara (docs/64/HISPA-64.md, sección 75).
 *   MCAMSRV ver N [CARPETA] [ANCHOxALTO] [crudo]
 *        la enciende, recibe N tramas (de cada una dice lo que mide y su
 *        suma CRC-32: las pruebas las comparan con las que mandó la cámara
 *        de mentira), comprueba que mientras tanto otro programa no puede
 *        usarla y que el núcleo dice que está encendida para este, la
 *        apaga y comprueba que el núcleo dice que está apagada. Con
 *        CARPETA: guarda la primera (FOTO.JPG) y todas en un vídeo
 *        (VIDEO.AVI)
 *   MCAMSRV negado    pide encenderla y comprueba que NO se deja (sin el
 *        permiso del usuario) y que el núcleo dice que sigue apagada
 *   MCAMSRV muere     la enciende, recibe 3 tramas y acaba de golpe, sin
 *        apagarla (la tiene que apagar el sistema)
 *   MCAMSRV duerme    la enciende, recibe 10 tramas y suspende el equipo
 *        (escribe «suspender» en /dev/energia) con la cámara encendida; de
 *        vuelta (lo despierta quien prueba), comprueba que el sistema la
 *        había apagado antes de dormir, la enciende otra vez (el permiso es
 *        el mismo: no se vuelve a preguntar) y recibe otras 10
 *   MCAMSRV mandos    la enciende y prueba los mandos de la imagen (el
 *        brillo, el contraste y la saturación de la propia cámara): los
 *        dice, pone el brillo 20 por encima del de serie y lo lee, pide uno
 *        que se sale (se queda en el máximo) y los deja como de serie
 *   MCAMSRV camaras   las cámaras enchufadas; con dos, enciende la segunda
 *        (CO_ELIGE) y recibe 10 tramas, y luego la primera y otras 10
 *   MCAMSRV estado    lo que dice el núcleo: «apagada» o «ENCENDIDA para ...»
 *   MCAMSRV espera MS  no hace nada durante MS milésimas
 * Cada una acaba con «MCAMSRV X: todo bien (...)» o con sus «MAL:». */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include "cam64.h"
#include "avi.h"

static int mal;
static void comprueba(int bien, const char *que)
{
    if (!bien) { printf("MAL: %s\n", que); mal++; }
}

static uint32_t crc32(const uint8_t *d, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= d[i];
        for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

static uint64_t ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

#ifdef CAM_ANFITRION
static int nucleo(struct cam_nucleo *k, char *nombre) { memset(k, 0, sizeof *k); nombre[0] = 0; return -1; }
#else
static int nucleo(struct cam_nucleo *k, char *nombre)
{
    memset(k, 0, sizeof *k);
    memset(nombre, 0, 33);
    return (int)cam_sc(SYS_CAM_ESTADO, (long)k, (long)nombre, 0);
}
#endif

static int conecta(void)
{
    /* (el servicio puede estar arrancando) */
    for (int i = 0; i < 100; i++) {
        int fd = cam_conecta();
        if (fd >= 0) return fd;
        usleep(100000);
    }
    return -1;
}

static int estado(void)
{
    struct cam_nucleo k;
    char nombre[33];
    if (nucleo(&k, nombre) < 0) { printf("MCAMSRV estado: el núcleo no sabe de cámaras\n"); return 1; }
    if (k.encendida) printf("MCAMSRV estado: ENCENDIDA para «%s» (%llu); %llu cámaras; servicio %llu\n", nombre, (unsigned long long)k.para,
                            (unsigned long long)k.camaras, (unsigned long long)k.servicio);
    else printf("MCAMSRV estado: apagada; %llu cámaras; servicio %llu\n", (unsigned long long)k.camaras, (unsigned long long)k.servicio);
    return 0;
}

static int ver(int cuantas, const char *carpeta, unsigned ancho, unsigned alto, int crudo, int muere)
{
    struct cs_estado e;
    struct cs_encendida en;
    struct cs_trama t;
    struct cam_nucleo k;
    struct avi a;
    char nombre[33], ruta[600];
    uint8_t *d = NULL;
    uint32_t cabe = 0, vista = 0, l;
    int fd = conecta(), con_nucleo, r, hechas = 0, con_avi = 0;
    uint64_t t0, t1 = 0, primera = 0;

    if (fd < 0) { printf("MAL: no está el servicio de la cámara (CAMARAD)\n"); return 1; }
    r = cam_pide(fd, CO_ESTADO, 0, 0, 0, &e, sizeof e, &l);
    comprueba(r == CE_BIEN && l == sizeof e, "el servicio dice cómo está");
    if (!e.hay) { printf("MAL: el servicio dice que no hay cámara\n"); return 1; }
    e.nombre[sizeof e.nombre - 1] = 0;
    printf("el servicio de la cámara corre como el usuario %u\n", e.usuario);
    printf("cámara %04X:%04X «%s», %u modos:", e.fabricante, e.producto, e.nombre, e.n_modos);
    for (unsigned i = 0; i < e.n_modos && i < CS_MAX_MODOS; i++)
        printf(" %s %ux%u@%u", e.modos[i].formato == CF_MJPEG ? "MJPEG" : "YUY2", e.modos[i].ancho, e.modos[i].alto, e.modos[i].por_segundo);
    printf("\n");
    comprueba(!e.encendida, "antes de encenderla está apagada");
    t0 = ns();
    r = cam_pide(fd, CO_ENCENDER, ancho | alto << 16, 30, crudo ? 2 : 0, &en, sizeof en, &l);
    if (r != CE_BIEN) { printf("MAL: no se enciende: %s (%d)\n", cam_error_texto(r), r); return 1; }
    printf("encendida: %s a %u x %u, %u por segundo\n", en.formato == CF_MJPEG ? "MJPEG" : "YUY2", en.ancho, en.alto, en.por_segundo);
    con_nucleo = nucleo(&k, nombre) == 0;
    if (con_nucleo) comprueba(k.encendida == 1 && k.para == (uint64_t)getpid(), "el núcleo dice que está encendida, y para este programa");
    {
        /* otro programa (otra conexión) no puede usarla mientras */
        int otro = cam_conecta();
        struct cs_encendida x;
        comprueba(otro >= 0 && cam_pide(otro, CO_ENCENDER, 640 | 480 << 16, 30, 0, &x, sizeof x, &l) == CE_OCUPADA, "otro programa no puede encenderla mientras está en uso");
        comprueba(otro >= 0 && cam_trama(otro, 0, 50, &t, &d, &cabe) == CE_APAGADA, "ni llevarse sus imágenes");
        if (otro >= 0) close(otro);
    }
    if (carpeta) {
        snprintf(ruta, sizeof ruta, "%s/VIDEO.AVI", carpeta);
        con_avi = en.formato == CF_MJPEG && avi_empieza(&a, ruta, en.ancho, en.alto, 0) == 0;
        comprueba(con_avi || en.formato != CF_MJPEG, "se puede crear VIDEO.AVI");
    }
    while (hechas < cuantas) {
        r = cam_trama(fd, vista, 2000, &t, &d, &cabe);
        if (r == 0) { printf("MAL: en 2 s no ha llegado ninguna imagen (llevaba %d)\n", hechas); mal++; break; }
        if (r < 0) { printf("MAL: la cámara deja de dar imágenes: %s (%d)\n", cam_error_texto(r), r); mal++; break; }
        vista = t.numero;
        if (!hechas) primera = ns();
        t1 = ns();
        printf("trama %u: %u octetos, suma %08X\n", t.numero, t.reserva, crc32(d, t.reserva));
        if (carpeta && !hechas && t.formato == CF_MJPEG) {
            snprintf(ruta, sizeof ruta, "%s/FOTO.JPG", carpeta);
            FILE *f = fopen(ruta, "wb");
            comprueba(f && fwrite(d, 1, t.reserva, f) == t.reserva && fclose(f) == 0, "se guarda FOTO.JPG");
        }
        if (con_avi) comprueba(avi_trama(&a, d, t.reserva) == 0, "la imagen entra en VIDEO.AVI");
        hechas++;
        if (muere && hechas == 3) {
            printf("MCAMSRV muere: encendida y con 3 tramas; acabo sin apagarla\n");
            fflush(stdout);
            _exit(0);
        }
    }
    if (con_avi) comprueba(avi_acaba(&a, hechas > 1 ? (t1 - primera) / 1000 * (uint64_t)hechas / (uint64_t)(hechas - 1) : 0) == 0, "VIDEO.AVI se cierra bien");
    r = cam_pide(fd, CO_APAGAR, 0, 0, 0, NULL, 0, &l);
    comprueba(r == CE_BIEN, "se apaga");
    if (con_nucleo) comprueba(nucleo(&k, nombre) == 0 && k.encendida == 0, "el núcleo dice que está apagada");
    comprueba(cam_trama(fd, vista, 50, &t, &d, &cabe) == CE_APAGADA, "apagada, ya no da imágenes");
    close(fd);
    free(d);
    if (mal) return 1;
    printf("MCAMSRV ver: todo bien (%d tramas, %u rotas, la primera a los %llu ms, %llu ms en total)\n", hechas, t.rotas,
           (unsigned long long)((primera - t0) / 1000000), (unsigned long long)((t1 - t0) / 1000000));
    return 0;
}

static int negado(void)
{
    struct cs_encendida en;
    struct cam_nucleo k;
    char nombre[33];
    uint32_t l;
    int fd = conecta();
    if (fd < 0) { printf("MAL: no está el servicio de la cámara (CAMARAD)\n"); return 1; }
    int r = cam_pide(fd, CO_ENCENDER, 640 | 480 << 16, 30, 0, &en, sizeof en, &l);
    comprueba(r == CE_DENEGADO || r == CE_SIN_RESPUESTA, "sin el permiso del usuario, la cámara no se enciende");
    if (nucleo(&k, nombre) == 0) comprueba(k.encendida == 0, "y el núcleo dice que sigue apagada");
    close(fd);
    if (mal) { printf("(el servicio contestó %d: %s)\n", r, cam_error_texto(r)); return 1; }
    printf("MCAMSRV negado: todo bien (%s)\n", cam_error_texto(r));
    return 0;
}

/* suspender con la cámara encendida, y otra vez al volver */
static int duerme(void)
{
    struct cs_encendida en;
    struct cs_trama t;
    struct cam_nucleo k;
    char nombre[33];
    uint8_t *d = NULL;
    uint32_t cabe = 0, vista = 0, l;
    int fd = conecta(), r, n = 0, e;

    if (fd < 0) { printf("MAL: no está el servicio de la cámara (CAMARAD)\n"); return 1; }
    r = cam_pide(fd, CO_ENCENDER, 640 | 480 << 16, 30, 0, &en, sizeof en, &l);
    if (r != CE_BIEN) { printf("MAL: no se enciende: %s (%d)\n", cam_error_texto(r), r); return 1; }
    while (n < 10 && (r = cam_trama(fd, vista, 2000, &t, &d, &cabe)) == 1) {
        vista = t.numero;
        printf("trama %u: %u octetos, suma %08X\n", t.numero, t.reserva, crc32(d, t.reserva));
        n++;
    }
    comprueba(n == 10, "diez tramas antes de suspender");
    e = open("/dev/energia", O_WRONLY);
    printf("MCAMSRV duerme: con la cámara encendida, a suspender\n");
    fflush(stdout);
    if (e < 0 || write(e, "suspender", 9) != 9) { printf("MAL: no se puede suspender (/dev/energia)\n"); return 1; }
    close(e);
    /* (el equipo se duerme enseguida; al volver, la cámara ya no da imágenes: la apagó el sistema antes de dormir) */
    r = 1;
    for (int i = 0; i < 400 && r >= 0; i++) r = cam_trama(fd, vista, 100, &t, &d, &cabe);
    comprueba(r == CE_APAGADA, "de vuelta, el servicio dice que la cámara se ha apagado");
    if (nucleo(&k, nombre) == 0) comprueba(k.encendida == 0, "y el núcleo dice que está apagada");
    /* otra vez: cuando el USB la haya vuelto a ver (unos segundos) */
    r = CE_SIN_CAMARA;
    for (int i = 0; i < 60 && r != CE_BIEN; i++) {
        usleep(500000);
        r = cam_pide(fd, CO_ENCENDER, 640 | 480 << 16, 30, 0, &en, sizeof en, &l);
    }
    if (r != CE_BIEN) { printf("MAL: de vuelta de suspender no se enciende: %s (%d)\n", cam_error_texto(r), r); return 1; }
    vista = 0; n = 0;
    while (n < 10 && (r = cam_trama(fd, vista, 2000, &t, &d, &cabe)) == 1) {
        vista = t.numero;
        printf("trama %u: %u octetos, suma %08X\n", t.numero, t.reserva, crc32(d, t.reserva));
        n++;
    }
    comprueba(n == 10, "diez tramas después de volver");
    comprueba(cam_pide(fd, CO_APAGAR, 0, 0, 0, NULL, 0, &l) == CE_BIEN, "se apaga");
    close(fd);
    free(d);
    if (mal) return 1;
    printf("MCAMSRV duerme: todo bien (10 tramas, suspender con la cámara encendida, y otras 10 al volver)\n");
    return 0;
}

/* con poca luz: lo que da la cámara con cada elección (más clara, que es lo de serie; más fluida) */
static unsigned por_segundo_x10(int fd, uint32_t *vista, unsigned ms)
{
    struct cs_trama t;
    uint8_t *d = NULL;
    uint32_t cabe = 0, n = 0;
    uint64_t t0 = ns(), primera = 0, ultima = 0;
    while (ns() - t0 < (uint64_t)ms * 1000000ull) {
        int r = cam_trama(fd, *vista, 500, &t, &d, &cabe);
        if (r < 0) break;
        if (r == 1) {
            *vista = t.numero;
            if (!n) primera = t.ns;
            ultima = t.ns;
            n++;
        }
    }
    free(d);
    return n > 1 && ultima > primera ? (unsigned)((uint64_t)(n - 1) * 10000000000ull / (ultima - primera)) : 0;
}

static int luz(void)
{
    struct cs_encendida en;
    uint32_t l, v = 9, vista = 0;
    int fd = conecta(), r;
    unsigned clara, fluida, otra;

    if (fd < 0) { printf("MAL: no está el servicio de la cámara (CAMARAD)\n"); return 1; }
    comprueba(cam_pide(fd, CO_POCA_LUZ, 2, 0, 0, &v, sizeof v, &l) == CE_APAGADA, "apagada, no se le puede decir nada de la luz");
    r = cam_pide(fd, CO_ENCENDER, 640 | 480 << 16, 30, 0, &en, sizeof en, &l);
    if (r != CE_BIEN) { printf("MAL: no se enciende: %s (%d)\n", cam_error_texto(r), r); return 1; }
    r = cam_pide(fd, CO_POCA_LUZ, 2, 0, 0, &v, sizeof v, &l);
    if (r == CE_PEDIDO) {
        printf("MCAMSRV luz: la cámara no deja elegir (no tiene ese mando)\n");
        cam_pide(fd, CO_APAGAR, 0, 0, 0, NULL, 0, &l);
        close(fd);
        return 0;
    }
    comprueba(r == CE_BIEN && l == sizeof v && v == 1, "de serie, con poca luz la cámara prefiere la imagen clara (prioridad de exposición 1)");
    clara = por_segundo_x10(fd, &vista, 4000);
    r = cam_pide(fd, CO_POCA_LUZ, 0, 0, 0, &v, sizeof v, &l);
    comprueba(r == CE_BIEN && l == sizeof v && v == 0, "se le pide más fluida, y lo acepta");
    por_segundo_x10(fd, &vista, 700);       /* (lo que tarda en cambiar) */
    fluida = por_segundo_x10(fd, &vista, 4000);
    r = cam_pide(fd, CO_POCA_LUZ, 1, 0, 0, &v, sizeof v, &l);
    comprueba(r == CE_BIEN && l == sizeof v && v == 1, "y otra vez más clara");
    por_segundo_x10(fd, &vista, 700);
    otra = por_segundo_x10(fd, &vista, 3000);
    printf("MCAMSRV luz: dijo %u por segundo; más clara, %u,%u; más fluida, %u,%u; más clara otra vez, %u,%u\n", en.por_segundo, clara / 10, clara % 10,
           fluida / 10, fluida % 10, otra / 10, otra % 10);
    comprueba(cam_pide(fd, CO_APAGAR, 0, 0, 0, NULL, 0, &l) == CE_BIEN, "se apaga");
    close(fd);
    if (mal) return 1;
    printf("MCAMSRV luz: todo bien\n");
    return 0;
}

/* los mandos de la imagen */
static void dice_mandos(const char *que, const struct cs_mandos *m)
{
    static const char *const N[CM_N] = { "brillo", "contraste", "saturación" };
    printf("MCAMSRV mandos: %s:", que);
    for (int i = 0; i < CM_N; i++)
        if (m->m[i].hay) printf(" %s %d (de %d a %d, de serie %d, de %d en %d);", N[i], m->m[i].ahora, m->m[i].min, m->m[i].max, m->m[i].serie, m->m[i].paso, m->m[i].paso);
        else printf(" %s, no;", N[i]);
    printf("\n");
}

static int mandos_prueba(void)
{
    struct cs_encendida en;
    struct cs_mandos m, x;
    uint32_t l;
    int fd = conecta(), r;
    if (fd < 0) { printf("MAL: no está el servicio de la cámara (CAMARAD)\n"); return 1; }
    comprueba(cam_pide(fd, CO_MANDOS, 0, 0, 0, &m, sizeof m, &l) == CE_APAGADA, "apagada, no se le puede tocar el brillo");
    r = cam_pide(fd, CO_ENCENDER, 640 | 480 << 16, 30, 0, &en, sizeof en, &l);
    if (r != CE_BIEN) { printf("MAL: no se enciende: %s (%d)\n", cam_error_texto(r), r); return 1; }
    r = cam_pide(fd, CO_MANDOS, 0, 0, 0, &m, sizeof m, &l);
    comprueba(r == CE_BIEN && l == sizeof m, "dice sus mandos");
    dice_mandos("los de la cámara", &m);
    if (!m.m[CM_BRILLO].hay) {
        printf("MCAMSRV mandos: la cámara no tiene brillo\n");
    } else {
        int32_t quiero = m.m[CM_BRILLO].serie + 20;
        r = cam_pide(fd, CO_MANDO, CM_BRILLO, (uint32_t)quiero, 0, &x, sizeof x, &l);
        comprueba(r == CE_BIEN && l == sizeof x && x.m[CM_BRILLO].ahora == quiero, "el brillo, 20 por encima del de serie");
        r = cam_pide(fd, CO_MANDO, CM_BRILLO, (uint32_t)(m.m[CM_BRILLO].max + 1000), 0, &x, sizeof x, &l);
        comprueba(r == CE_BIEN && x.m[CM_BRILLO].ahora == m.m[CM_BRILLO].max, "uno que se sale se queda en el máximo");
        dice_mandos("cambiado", &x);
        for (int i = 0; i < CM_N; i++)
            if (m.m[i].hay) comprueba(cam_pide(fd, CO_MANDO, (uint32_t)i, (uint32_t)m.m[i].serie, 0, &x, sizeof x, &l) == CE_BIEN && x.m[i].ahora == m.m[i].serie, "y como de serie");
        dice_mandos("restablecido", &x);
    }
    comprueba(cam_pide(fd, CO_MANDO, 7, 0, 0, &x, sizeof x, &l) == CE_PEDIDO, "un mando que no hay: no se entiende");
    comprueba(cam_pide(fd, CO_APAGAR, 0, 0, 0, NULL, 0, &l) == CE_BIEN, "se apaga");
    close(fd);
    if (mal) return 1;
    printf("MCAMSRV mandos: todo bien\n");
    return 0;
}

/* con dos cámaras: cada una la suya */
static int camaras_prueba(void)
{
    struct cs_camaras cs;
    struct cs_encendida en;
    struct cs_trama t;
    uint8_t *d = NULL;
    uint32_t cabe = 0, l;
    int fd = conecta(), r;
    if (fd < 0) { printf("MAL: no está el servicio de la cámara (CAMARAD)\n"); return 1; }
    r = cam_pide(fd, CO_CAMARAS, 0, 0, 0, &cs, sizeof cs, &l);
    comprueba(r == CE_BIEN && l == sizeof cs, "dice las cámaras");
    printf("MCAMSRV camaras: %u:", cs.n);
    for (uint32_t i = 0; i < cs.n && i < CS_MAX_CAMARAS; i++) printf(" %u «%s» %04X:%04X%s;", cs.c[i].indice, cs.c[i].nombre, cs.c[i].fabricante, cs.c[i].producto, cs.c[i].indice == cs.elegida ? " (la elegida)" : "");
    printf("\n");
    for (int vuelta = 0; vuelta < 2 && cs.n >= 2; vuelta++) {
        const struct cs_camara *c = &cs.c[vuelta == 0 ? 1 : 0];
        uint32_t vista = 0;
        int n = 0;
        r = cam_pide(fd, CO_ELIGE, c->indice, 0, 0, NULL, 0, &l);
        comprueba(r == CE_BIEN, "se elige otra cámara");
        r = cam_pide(fd, CO_ENCENDER, 640 | 480 << 16, 30, 0, &en, sizeof en, &l);
        if (r != CE_BIEN) { printf("MAL: «%s» no se enciende: %s (%d)\n", c->nombre, cam_error_texto(r), r); break; }
        comprueba(cam_pide(fd, CO_ELIGE, cs.c[0].indice, 0, 0, NULL, 0, &l) == CE_OCUPADA, "encendida, no se deja cambiar de cámara");
        while (n < 10 && (r = cam_trama(fd, vista, 2000, &t, &d, &cabe)) == 1) {
            vista = t.numero;
            printf("trama %u: %u octetos, suma %08X\n", t.numero, t.reserva, crc32(d, t.reserva));
            n++;
        }
        comprueba(n == 10, "diez tramas de esa cámara");
        printf("MCAMSRV camaras: «%s»: %d tramas\n", c->nombre, n);
        comprueba(cam_pide(fd, CO_APAGAR, 0, 0, 0, NULL, 0, &l) == CE_BIEN, "se apaga");
    }
    comprueba(cam_pide(fd, CO_ELIGE, 9, 0, 0, NULL, 0, &l) == CE_SIN_CAMARA, "una cámara que no está no se elige");
    close(fd);
    free(d);
    if (mal) return 1;
    printf("MCAMSRV camaras: todo bien (%u cámaras)\n", cs.n);
    return 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc >= 3 && !strcmp(argv[1], "ver")) {
        unsigned an = 640, al = 480;
        const char *carpeta = NULL;
        int crudo = 0;
        for (int i = 3; i < argc; i++) {
            if (!strcmp(argv[i], "crudo")) crudo = 1;
            else if (sscanf(argv[i], "%ux%u", &an, &al) == 2) ;
            else carpeta = argv[i];
        }
        return ver(atoi(argv[2]) > 0 ? atoi(argv[2]) : 10, carpeta, an & 0xFFFF, al & 0xFFFF, crudo, 0);
    }
    if (argc >= 2 && !strcmp(argv[1], "muere")) return ver(1000, NULL, 640, 480, 0, 1);
    if (argc >= 2 && !strcmp(argv[1], "negado")) return negado();
    if (argc >= 2 && !strcmp(argv[1], "estado")) return estado();
    if (argc >= 2 && !strcmp(argv[1], "duerme")) return duerme();
    if (argc >= 2 && !strcmp(argv[1], "luz")) return luz();
    if (argc >= 2 && !strcmp(argv[1], "mandos")) return mandos_prueba();
    if (argc >= 2 && !strcmp(argv[1], "camaras")) return camaras_prueba();
    if (argc >= 3 && !strcmp(argv[1], "espera")) { usleep((useconds_t)atoi(argv[2]) * 1000u); return 0; }
    printf("uso: MCAMSRV ver N [CARPETA] [ANCHOxALTO] [crudo] | negado | muere | duerme | luz | mandos | camaras | estado | espera MS\n");
    return 2;
}
