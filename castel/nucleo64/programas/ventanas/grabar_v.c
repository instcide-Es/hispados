/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/grabar_v.c - Hispa-64, grabar discos en
 * VENTANAS (docs/64/HISPA-64.md, sección 78): la pregunta del permiso.
 *
 * El núcleo (optico64.cas) no deja pasar las órdenes que cambian un disco
 * (grabar, borrar, cerrar...) sin el permiso del usuario, y solo el
 * escritorio que él ha lanzado (este) puede contestar por el usuario (la
 * llamada 655). Aquí:
 *  - LA PREGUNTA. Cuando el servicio GRABAD va a grabar o borrar, un cuadro
 *    encima de todo: «¿Grabar el disco?» (o «¿Borrar el disco?»), con el
 *    texto de lo que va a pasar (lo escribe el servicio: qué imagen, qué
 *    disco, si se podrá cambiar, cuánto tarda) y «No» (lo de serie: Intro o
 *    Esc) y «Sí, grabar» (S). Sin «siempre»: cada disco se pregunta. En la
 *    pantalla de entrada, o para un programa de otro usuario: no, sin
 *    preguntar.
 *  - EL AVISO. Mientras se graba, en la barra: el dibujo del disco y
 *    «Grabando disco» (la forma y la palabra, no solo el color).
 * Un hilo espera las novedades en el núcleo (la 655 con 2) y despierta a
 * VENTANAS por su tubo. */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "grabar_v.h"
#include "../grabar/graba64.h"

static void (*dana)(int, int, int, int);
static void (*di)(const char *);
static int AN, AL, BARRA, tubo = -1;
static long uid = -1;
static volatile int novedad = 1;
static int sin_grabadora;

static struct opt_nucleo nuc;
static struct opt_pide pide;
static int abierta, foco;                   /* la pregunta; el botón con el foco (0 No, 1 Sí) */
static int bx[2], bw[2], by, bh;

#define CUADRO_AN 680
#define CUADRO_AL 300

static void dice(const char *f, const char *a, long n)
{
    char t[700];
    snprintf(t, sizeof t, f, a, n);
    if (di) di(t);
}

static void *hilo(void *nada)
{
    long visto = -1;
    (void)nada;
    for (;;) {
        long r = opt_sc(SYS_OPT_ESCRITORIO, 2, visto, 10000);
        if (r == -ENODEV || r == -ENOSYS || r == -EPERM) { sleep(5); continue; }
        if (r < 0) { usleep(200000); continue; }
        if (r != visto) {
            visto = r;
            novedad = 1;
            if (tubo >= 0) { char c = 'g'; if (write(tubo, &c, 1) < 0) { /* (lleno: ya está avisado) */ } }
        }
    }
    return NULL;
}

void grabv_inicia(void (*d)(int, int, int, int), int an, int al, int barra, int t, void (*dice_)(const char *))
{
    pthread_t h;
    pthread_attr_t at;
    struct opt_nucleo k;
    dana = d; AN = an; AL = al; BARRA = barra; tubo = t; di = dice_;
    if (opt_sc(SYS_OPT_ESTADO, (long)&k, 0, 0) < 0) { sin_grabadora = 1; return; }
    opt_sc(SYS_OPT_ESCRITORIO, 3, 0, 0);
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 65536);
    if (pthread_create(&h, &at, hilo, NULL) != 0) tubo = -1;
    pthread_attr_destroy(&at);
}

void grabv_sesion(long u)
{
    uid = u;
    novedad = 1;
}

static void dana_todo(void) { if (dana) dana(0, 0, AN, AL); }

static void contesta(int si)
{
    opt_sc(SYS_OPT_ESCRITORIO, 1, (long)pide.proceso, si ? 1 : 0);
    dice(si ? "grabar: el usuario dice que SÍ a «%s» (%ld)" : "grabar: el usuario dice que NO a «%s» (%ld)", pide.nombre, (long)pide.proceso);
    abierta = 0;
    dana_todo();
    novedad = 1;
}

void grabv_mira(void)
{
    struct opt_nucleo k;
    struct opt_pide p;
    if (sin_grabadora || (!novedad && tubo >= 0)) return;
    novedad = 0;
    memset(&k, 0, sizeof k);
    if (opt_sc(SYS_OPT_ESTADO, (long)&k, 0, 0) < 0) return;
    if (k.grabando != nuc.grabando) {
        dice(k.grabando ? "grabar: GRABANDO (el aviso, en la barra)%s%ld" : "grabar: ya no se graba: el aviso se quita%s%ld", "", 0);
        if (dana) dana(0, AL - BARRA, AN, BARRA);
    }
    nuc = k;
    memset(&p, 0, sizeof p);
    if (opt_sc(SYS_OPT_ESCRITORIO, 0, (long)&p, 0) == 1) {
        p.nombre[sizeof p.nombre - 1] = 0;
        p.ruta[sizeof p.ruta - 1] = 0;
        p.texto[sizeof p.texto - 1] = 0;
        if (abierta && p.proceso == pide.proceso) return;
        pide = p;
        if (uid == -2 || (uid >= 0 && p.usuario != (uint64_t)uid)) {
            dice("grabar: lo pide «%s» (%ld), que no es de quien está delante: no", p.nombre, (long)p.proceso);
            opt_sc(SYS_OPT_ESCRITORIO, 1, (long)p.proceso, 0);
            return;
        }
        abierta = 1;
        foco = 0;
        dice("grabar: se pregunta: «%s» (proceso %ld)", p.texto, (long)p.proceso);
        dana_todo();
    } else if (abierta) {
        abierta = 0;
        dice("grabar: la pregunta se quita (ya no la pide nadie)%s%ld", "", 0);
        dana_todo();
    }
}

/* el dibujo del disco: el círculo, el agujero y un brillo */
static void dibujo(lienzo *l, int x, int y, int t, u32 tinta, u32 fondo)
{
    lz_circulo(l, (x + t / 2) * 16, (y + t / 2) * 16, t * 8, tinta);
    lz_circulo(l, (x + t / 2) * 16, (y + t / 2) * 16, t * 8 - 24, fondo);
    lz_circulo(l, (x + t / 2) * 16, (y + t / 2) * 16, t * 3, tinta);
    lz_circulo(l, (x + t / 2) * 16, (y + t / 2) * 16, t, fondo);
}

static int boton(lienzo *l, int x, int y, const char *t, int k)
{
    int an = lz_ui_ancho_negrita(t) + 36, al = 38;
    lz_redondeado(l, x, y, an, al, 6, k == foco ? 0x1F4E8C : 0xE7ECF1);
    lz_marco_redondeado(l, x, y, an, al, 6, 0x33414E);
    if (k == foco) {
        lz_marco_grueso(l, x - 3, y - 3, an + 6, al + 6, 2, 0x1F4E8C);
        lz_ui_negrita(l, x + 18, y + 25, t, 0xFFFFFF);
        lz_raya_h(l, x + 18, y + 30, an - 36, 0xFFFFFF);
    } else
        lz_ui(l, x + 18 + (lz_ui_ancho_negrita(t) - lz_ui_ancho(t)) / 2, y + 25, t, 0x10181F);
    bx[k] = x; bw[k] = an; by = y; bh = al;
    return an;
}

/* el texto del servicio, partido en renglones que quepan en «an» */
static int parrafo(lienzo *l, int x, int y, int an, const char *t, int max)
{
    char r[600];
    int n = 0;
    while (*t && n < max) {
        int k = 0, corte = 0;
        while (t[k] && k < (int)sizeof r - 1) {
            r[k] = t[k];
            r[k + 1] = 0;
            if (lz_ui_ancho(r) > an) break;
            if (t[k] == ' ') corte = k;
            k++;
        }
        if (t[k] && corte > 0) k = corte;
        memcpy(r, t, (size_t)k);
        r[k] = 0;
        lz_ui(l, x, y, r, 0x10181F);
        y += 22;
        n++;
        t += k;
        while (*t == ' ') t++;
    }
    return y;
}

void grabv_pinta(lienzo *l)
{
    int x = (AN - CUADRO_AN) / 2, y = (AL - BARRA - CUADRO_AL) / 2, xx, borrar;
    if (!abierta) return;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    borrar = !strncmp(pide.texto, "Se va a BORRAR", 14);
    lz_rect_a(l, 0, 0, AN, AL, 0x000000, 110);
    lz_redondeado(l, x, y, CUADRO_AN, CUADRO_AL, 10, 0xFFFFFF);
    lz_marco_grueso(l, x, y, CUADRO_AN, CUADRO_AL, 2, 0x33414E);
    dibujo(l, x + 24, y + 24, 46, 0x10181F, 0xFFFFFF);
    lz_ui_negrita(l, x + 90, y + 48, borrar ? "¿Borrar el disco?" : "¿Grabar el disco?", 0x10181F);
    parrafo(l, x + 90, y + 84, CUADRO_AN - 110, pide.texto, 6);
    lz_ui(l, x + 24, y + CUADRO_AL - 80, "Teclas: N o Esc, no; S, sí; Tab cambia de botón; Intro lo pulsa.", 0x4A5866);
    xx = x + 24;
    xx += boton(l, xx, y + CUADRO_AL - 60, "No", 0) + 16;
    boton(l, xx, y + CUADRO_AL - 60, borrar ? "Sí, borrar" : "Sí, grabar", 1);
}

int grabv_barra(lienzo *l, int x1, int y)
{
    const char *t = "Grabando disco";
    int an, x;
    if (sin_grabadora || !nuc.grabando) return x1;
    an = lz_ui_ancho_negrita(t) + 26 + 30;
    x = x1 - an - 8;
    if (x < 110) return x1;
    lz_redondeado(l, x, y + 4, an, BARRA - 8, 6, 0xFFFFFF);
    lz_marco_grueso(l, x, y + 4, an, BARRA - 8, 2, 0x1F4E8C);
    dibujo(l, x + 8, y + (BARRA - 22) / 2, 22, 0x10181F, 0xFFFFFF);
    lz_ui_negrita(l, x + 40, y + 22, t, 0x10181F);
    return x - 4;
}

int grabv_pulsa(int x, int y)
{
    if (sin_grabadora || !abierta) return 0;
    if (y >= by && y < by + bh)
        for (int k = 0; k < 2; k++)
            if (x >= bx[k] && x < bx[k] + bw[k]) { contesta(k == 1); break; }
    return 1;
}

int grabv_letra(unsigned u)
{
    if (sin_grabadora || !abierta) return 0;
    if (u == 'n' || u == 'N' || u == 27) contesta(0);
    else if (u == 's' || u == 'S') contesta(1);
    else if (u == 9) { foco = !foco; dana_todo(); }
    else if (u == 10 || u == 13) contesta(foco == 1);
    return 1;
}

int grabv_pregunta(void) { return abierta; }
