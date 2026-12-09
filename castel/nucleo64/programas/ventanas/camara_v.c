/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/camara_v.c - Hispa-64, la cámara en VENTANAS
 * (docs/64/HISPA-64.md, sección 75): lo que el usuario ve y decide.
 *
 * El núcleo (usbcam64.cas) no enciende la cámara para un programa sin el
 * permiso del usuario, y solo el escritorio que él ha lanzado (este) puede
 * contestar por el usuario (la llamada 648). Aquí:
 *  - LA PREGUNTA. Cuando un programa pide la cámara, un cuadro encima de
 *    todo: «¿Dejar que «CAMARA» use la cámara?», con «No» (lo de serie:
 *    Intro o Esc), «Sí, esta vez» (S) y «Sí, siempre a este programa» (se
 *    apunta su ruta en CASA/.config/hispa/camara.txt: la próxima vez no se
 *    pregunta, pero el aviso sale igual). El permiso es para ese programa y
 *    dura lo que él. En la pantalla de entrada, o a un programa de otro
 *    usuario, no: sin preguntar.
 *  - EL AVISO. Mientras la cámara está encendida, en la barra, a la vista
 *    siempre: el dibujo de la cámara con su punto, y «Cámara encendida»
 *    (la forma y la palabra, no solo el color). Al pulsarlo: quién la usa y
 *    «Apagar la cámara» (se le quita el permiso: el núcleo la apaga).
 * Un hilo espera las novedades en el núcleo (la 648 con 2: sin dar vueltas)
 * y despierta a VENTANAS por su tubo. */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "camara_v.h"
#include "../camara/cam64.h"

enum { C_NADA, C_PREGUNTA, C_QUIEN };       /* el cuadro abierto */
enum { B_NO, B_SI, B_SIEMPRE, B_APAGAR, B_CERRAR };

static void (*dana)(int, int, int, int);
static void (*di)(const char *);
static int AN, AL, BARRA, tubo = -1;
static long uid = -1;
static char casa[200] = "/casa";
static volatile int novedad = 1;
static int sin_camara;                      /* el núcleo no sabe de cámaras: nada de esto */

static struct cam_nucleo nuc;
static char usa[33];                        /* el programa que la usa */
static struct cam_pide pide;                /* quién pide */
static int cuadro, foco;
static int bx[3], bw[3], by, bh;            /* los botones del cuadro */
static int ax, aw;                          /* el aviso de la barra */

#define CUADRO_AN 600
#define CUADRO_AL 250

static void dice(const char *f, const char *a, long n)
{
    char t[400];
    snprintf(t, sizeof t, f, a, n);
    if (di) di(t);
}

static void *hilo(void *nada)
{
    long visto = -1;
    (void)nada;
    for (;;) {
        long r = cam_sc(SYS_CAM_ESCRITORIO, 2, visto, 10000);
        if (r == -ENODEV || r == -ENOSYS || r == -EPERM) { sleep(5); continue; }
        if (r < 0) { usleep(200000); continue; }
        if (r != visto) {
            visto = r;
            novedad = 1;
            if (tubo >= 0) { char c = 'c'; if (write(tubo, &c, 1) < 0) { /* (lleno: ya está avisado) */ } }
        }
    }
    return NULL;
}

void camv_inicia(void (*d)(int, int, int, int), int an, int al, int barra, int t, void (*dice_)(const char *))
{
    pthread_t h;
    pthread_attr_t at;
    struct cam_nucleo k;
    dana = d; AN = an; AL = al; BARRA = barra; tubo = t; di = dice_;
    if (cam_sc(SYS_CAM_ESTADO, (long)&k, 0, 0) < 0) { sin_camara = 1; return; }
    /* (si el núcleo no ha lanzado este VENTANAS, sino alguien desde la consola: se presenta) */
    cam_sc(SYS_CAM_ESCRITORIO, 3, 0, 0);
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 65536);
    if (pthread_create(&h, &at, hilo, NULL) != 0) tubo = -1;    /* (sin hilo: se mira en cada vuelta) */
    pthread_attr_destroy(&at);
}

void camv_sesion(long u, const char *c)
{
    uid = u;
    snprintf(casa, sizeof casa, "%s", c && c[0] ? c : "/casa");
    novedad = 1;
}

/* ---- «siempre»: las rutas de los programas con permiso, en la casa del usuario ---- */
static void ruta_lista(char *r, size_t n) { snprintf(r, n, "%s/.config/hispa/camara.txt", casa); }

static int en_la_lista(const char *exe)
{
    char r[300], l[300];
    FILE *f;
    int si = 0;
    if (!exe[0]) return 0;
    ruta_lista(r, sizeof r);
    f = fopen(r, "r");
    while (f && fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0;
        if (!strcmp(l, exe)) si = 1;
    }
    if (f) fclose(f);
    return si;
}

static void a_la_lista(const char *exe)
{
    char r[300], c[300];
    FILE *f;
    if (!exe[0] || en_la_lista(exe)) return;
    snprintf(c, sizeof c, "%s/.config", casa);
    mkdir(c, 0700);
    if (uid >= 0 && chown(c, (uid_t)uid, (gid_t)uid) < 0) { /* (ya era suya) */ }
    snprintf(c, sizeof c, "%s/.config/hispa", casa);
    mkdir(c, 0700);
    if (uid >= 0 && chown(c, (uid_t)uid, (gid_t)uid) < 0) { }
    ruta_lista(r, sizeof r);
    f = fopen(r, "a");
    if (!f) return;
    fprintf(f, "%s\n", exe);
    fclose(f);
    if (uid >= 0 && chown(r, (uid_t)uid, (gid_t)uid) < 0) { }
}

static void caja(int *x, int *y)
{
    *x = (AN - CUADRO_AN) / 2;
    *y = (AL - BARRA - CUADRO_AL) / 2;
    if (*x < 0) *x = 0;
    if (*y < 0) *y = 0;
}

static void dana_cuadro(void)
{
    if (dana) dana(0, 0, AN, AL);           /* (oscurece todo) */
}

static void contesta(int si, int siempre)
{
    pide.nombre[sizeof pide.nombre - 1] = 0;
    pide.ruta[sizeof pide.ruta - 1] = 0;
    if (si && siempre) a_la_lista(pide.ruta);
    cam_sc(SYS_CAM_ESCRITORIO, 1, (long)pide.proceso, si ? 1 : 0);
    dice(si ? (siempre ? "la cámara: permiso a «%s» (%ld), y para siempre" : "la cámara: permiso a «%s» (%ld), esta vez") : "la cámara: NO se da permiso a «%s» (%ld)",
         pide.nombre, (long)pide.proceso);
    cuadro = C_NADA;
    dana_cuadro();
    novedad = 1;
}

void camv_mira(void)
{
    struct cam_nucleo k;
    struct cam_pide p;
    char n[33];
    if (sin_camara || (!novedad && tubo >= 0)) return;
    novedad = 0;
    memset(&k, 0, sizeof k);
    memset(n, 0, sizeof n);
    if (cam_sc(SYS_CAM_ESTADO, (long)&k, (long)n, 0) < 0) return;
    if (k.encendida != nuc.encendida || k.para != nuc.para) {
        if (k.encendida) dice("la cámara: ENCENDIDA, la usa «%s» (%ld): el aviso, en la barra", n, (long)k.para);
        else dice("la cámara: apagada: el aviso se quita%s", "", 0);
        if (!k.encendida && cuadro == C_QUIEN) { cuadro = C_NADA; dana_cuadro(); }
        if (dana) dana(0, AL - BARRA, AN, BARRA);
    }
    nuc = k;
    memcpy(usa, n, sizeof usa);
    usa[32] = 0;
    /* ¿pide alguien permiso? */
    memset(&p, 0, sizeof p);
    if (cam_sc(SYS_CAM_ESCRITORIO, 0, (long)&p, 0) == 1) {
        p.nombre[sizeof p.nombre - 1] = 0;
        p.ruta[sizeof p.ruta - 1] = 0;
        if (cuadro == C_PREGUNTA && p.proceso == pide.proceso) return;
        pide = p;
        if (uid == -2 || (uid >= 0 && p.usuario != (uint64_t)uid)) {
            /* en la pantalla de entrada, o de otro usuario: no, sin preguntar */
            dice("la cámara: la pide «%s» (%ld), que no es de quien está delante: no", p.nombre, (long)p.proceso);
            cam_sc(SYS_CAM_ESCRITORIO, 1, (long)p.proceso, 0);
            return;
        }
        if (en_la_lista(p.ruta)) {
            dice("la cámara: «%s» (%ld) tiene permiso de siempre", p.nombre, (long)p.proceso);
            cam_sc(SYS_CAM_ESCRITORIO, 1, (long)p.proceso, 1);
            return;
        }
        cuadro = C_PREGUNTA;
        foco = B_NO;
        dice("la cámara: se pregunta «¿Dejar que «%s» use la cámara?» (proceso %ld)", p.nombre, (long)p.proceso);
        dana_cuadro();
    } else if (cuadro == C_PREGUNTA) {
        /* ya no pide (ha acabado, o se ha cansado de esperar) */
        cuadro = C_NADA;
        dice("la cámara: la pregunta se quita (ya no la pide nadie)%s", "", 0);
        dana_cuadro();
    }
}

/* el dibujo de la cámara: la caja, el objetivo y el punto */
static void dibujo(lienzo *l, int x, int y, int t, u32 tinta, u32 fondo, int con_punto)
{
    lz_redondeado(l, x, y + t / 5, t, t * 3 / 5, t / 8, tinta);
    lz_rect(l, x + t / 5, y + t / 10, t / 4, t / 8 + 1, tinta);
    lz_circulo(l, (x + t / 2) * 16, (y + t / 2) * 16, t * 16 / 5, fondo);
    lz_circulo(l, (x + t / 2) * 16, (y + t / 2) * 16, t * 16 / 9, tinta);
    if (con_punto) {
        lz_circulo(l, (x + t) * 16, (y + t / 5) * 16, t * 16 / 5, 0xFFFFFF);
        lz_circulo(l, (x + t) * 16, (y + t / 5) * 16, t * 16 / 7, 0xD32F2F);
    }
}

static int boton(lienzo *l, int x, int y, const char *t, int k, int cual)
{
    int an = lz_ui_ancho_negrita(t) + 28, al = 34;
    lz_redondeado(l, x, y, an, al, 6, cual == foco ? 0x1F4E8C : 0xE7ECF1);
    lz_marco_redondeado(l, x, y, an, al, 6, 0x33414E);
    if (cual == foco) {
        lz_marco_grueso(l, x - 3, y - 3, an + 6, al + 6, 2, 0x1F4E8C);
        lz_ui_negrita(l, x + 14, y + 22, t, 0xFFFFFF);
        lz_raya_h(l, x + 14, y + 27, an - 28, 0xFFFFFF);
    } else
        lz_ui(l, x + 14 + (lz_ui_ancho_negrita(t) - lz_ui_ancho(t)) / 2, y + 22, t, 0x10181F);
    bx[k] = x; bw[k] = an; by = y; bh = al;
    return an;
}

void camv_pinta(lienzo *l)
{
    char t[300];
    int x, y, xx;
    if (cuadro == C_NADA) return;
    caja(&x, &y);
    lz_rect_a(l, 0, 0, AN, AL, 0x000000, 110);
    lz_redondeado(l, x, y, CUADRO_AN, CUADRO_AL, 10, 0xFFFFFF);
    lz_marco_grueso(l, x, y, CUADRO_AN, CUADRO_AL, 2, 0x33414E);
    dibujo(l, x + 24, y + 24, 44, 0x10181F, 0xFFFFFF, cuadro == C_QUIEN);
    if (cuadro == C_PREGUNTA) {
        snprintf(t, sizeof t, "¿Dejar que «%s» use la cámara?", pide.nombre);
        lz_ui_negrita(l, x + 88, y + 46, t, 0x10181F);
        snprintf(t, sizeof t, "El programa «%s» quiere encender la cámara de este equipo.", pide.ruta[0] ? pide.ruta : pide.nombre);
        lz_ui(l, x + 88, y + 82, t, 0x10181F);
        lz_ui(l, x + 88, y + 106, "Si dice que sí, podrá verle. Mientras la cámara esté encendida", 0x10181F);
        lz_ui(l, x + 88, y + 128, "saldrá el aviso «Cámara encendida» en la barra de abajo.", 0x10181F);
        xx = x + 24;
        xx += boton(l, xx, y + CUADRO_AL - 58, "No", 0, B_NO) + 14;
        xx += boton(l, xx, y + CUADRO_AL - 58, "Sí, esta vez", 1, B_SI) + 14;
        boton(l, xx, y + CUADRO_AL - 58, "Sí, siempre a este programa", 2, B_SIEMPRE);
        lz_ui(l, x + 24, y + CUADRO_AL - 76, "Teclas: N, no; S, sí esta vez; Tab cambia de botón; Intro lo pulsa.", 0x4A5866);
    } else {
        lz_ui_negrita(l, x + 88, y + 46, "La cámara está encendida", 0x10181F);
        snprintf(t, sizeof t, "La está usando el programa «%s».", usa[0] ? usa : "?");
        lz_ui(l, x + 88, y + 82, t, 0x10181F);
        lz_ui(l, x + 88, y + 106, "Si la apaga aquí, ese programa se queda sin permiso para usarla.", 0x10181F);
        xx = x + 24;
        xx += boton(l, xx, y + CUADRO_AL - 58, "Cerrar", 0, B_CERRAR) + 14;
        boton(l, xx, y + CUADRO_AL - 58, "Apagar la cámara", 1, B_APAGAR);
        bw[2] = 0;
    }
}

int camv_barra(lienzo *l, int x1, int y)
{
    const char *t = "Cámara encendida";
    int an, x;
    aw = 0;
    if (sin_camara || !nuc.encendida) return x1;
    an = lz_ui_ancho_negrita(t) + 26 + 30;
    x = x1 - an - 8;
    if (x < 110) return x1;
    lz_redondeado(l, x, y + 4, an, BARRA - 8, 6, 0xFFFFFF);
    lz_marco_grueso(l, x, y + 4, an, BARRA - 8, 2, 0xD32F2F);
    dibujo(l, x + 8, y + (BARRA - 22) / 2, 22, 0x10181F, 0xFFFFFF, 1);
    lz_ui_negrita(l, x + 40, y + 22, t, 0x10181F);
    ax = x; aw = an;
    return x - 4;
}

static void pulsa_boton(int cual)
{
    switch (cual) {
    case B_NO: contesta(0, 0); break;
    case B_SI: contesta(1, 0); break;
    case B_SIEMPRE: contesta(1, 1); break;
    case B_CERRAR: cuadro = C_NADA; dana_cuadro(); break;
    case B_APAGAR:
        cam_sc(SYS_CAM_ESCRITORIO, 1, (long)nuc.para, 0);
        dice("la cámara: el usuario la apaga desde la barra (se quita el permiso a «%s», %ld)", usa, (long)nuc.para);
        cuadro = C_NADA;
        dana_cuadro();
        novedad = 1;
        break;
    }
}

int camv_pulsa(int x, int y)
{
    if (sin_camara) return 0;
    if (cuadro == C_NADA) {
        if (aw && x >= ax && x < ax + aw && y >= AL - BARRA) {
            cuadro = C_QUIEN;
            foco = B_CERRAR;
            dana_cuadro();
            return 1;
        }
        return 0;
    }
    if (y >= by && y < by + bh)
        for (int k = 0; k < 3; k++)
            if (bw[k] && x >= bx[k] && x < bx[k] + bw[k]) {
                pulsa_boton(cuadro == C_PREGUNTA ? (k == 0 ? B_NO : k == 1 ? B_SI : B_SIEMPRE) : (k == 0 ? B_CERRAR : B_APAGAR));
                break;
            }
    return 1;                                /* (con el cuadro abierto, todos los clics son suyos) */
}

int camv_letra(unsigned u)
{
    if (sin_camara || cuadro == C_NADA) return 0;
    if (cuadro == C_PREGUNTA) {
        if (u == 'n' || u == 'N' || u == 27) contesta(0, 0);
        else if (u == 's' || u == 'S') contesta(1, 0);
        else if (u == 9) { foco = foco == B_NO ? B_SI : foco == B_SI ? B_SIEMPRE : B_NO; dana_cuadro(); }
        else if (u == 10 || u == 13) pulsa_boton(foco);
    } else {
        if (u == 27) pulsa_boton(B_CERRAR);
        else if (u == 9) { foco = foco == B_CERRAR ? B_APAGAR : B_CERRAR; dana_cuadro(); }
        else if (u == 10 || u == 13) pulsa_boton(foco);
    }
    return 1;
}

int camv_pregunta(void) { return cuadro == C_PREGUNTA; }
int camv_encendida(void) { return !sin_camara && nuc.encendida != 0; }
