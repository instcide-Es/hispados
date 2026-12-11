/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/mcamara.c - MCAMARA, la prueba de la lógica de
 * las cámaras USB de Hispa-64 (uvc.c), sin ventana y sin cámara: el primer
 * paso de la cámara (Estudios/SOMA-aprovechar.md).
 *   MCAMARA logica           una cámara de mentira como las de los portátiles
 *                            (UVC 1.10, MJPEG y YUY2, siete ajustes
 *                            isócronos): se lee su descriptor, se elige el
 *                            modo, el trato, y un vídeo MJPEG de verdad (sin
 *                            tablas de Huffman, como lo mandan las cámaras),
 *                            troceado en paquetes con su cabecera, con
 *                            paquetes vacíos, una trama con error y otra sin
 *                            final: las tramas buenas se descomprimen
 *                            (stb_image) y salen iguales, punto a punto, que
 *                            el original; y una trama YUY2
 *   MCAMARA hostil [N]       una cámara que miente: N (de serie 200.000)
 *                            descriptores estropeados al azar, paquetes al
 *                            azar y JPEG rotos: nada se lee ni se escribe
 *                            fuera de su sitio (con ASan en Linux; y con
 *                            centinelas alrededor de cada sitio)
 *   MCAMARA lista ARCHIVO    lo que ofrece una cámara, en español, a partir
 *                            de su descriptor de configuración (el archivo
 *                            «descriptors» de Linux también vale)
 *   MCAMARA vuelca ARCHIVO   escribe el descriptor de la cámara de mentira
 *   MCAMARA tramas CARPETA [N]  (para la cámara de mentira de QEMU,
 *                            camara_falsa.py) escribe N tramas (de serie
 *                            24) del vídeo de la prueba: tNN.sin (sin tablas
 *                            de Huffman: lo que manda la cámara) y tNN.jpg
 *                            (con ellas: lo que tiene que dar el servicio),
 *                            de 640 x 480; y las mismas de 320 x 240 (qNN) y
 *                            de 1280 x 720 (gNN), para elegir la resolución
 *   MCAMARA gira             girar 180° un JPEG sin descomprimirlo (jgira.c):
 *                            de varios tamaños y submuestreos, con y sin
 *                            marcas de reinicio, sin tablas (como las manda
 *                            la cámara); girada se ve como la original dada
 *                            la vuelta, dos veces es la misma; los bordes
 *                            que no se pueden, se dicen; y 20.000 rotas, sin
 *                            escribir fuera de su sitio
 *   MCAMARA girala ENTRADA SALIDA  ese JPEG, girado 180° (jgira.c): para que
 *                            las pruebas sepan cómo tienen que salir la foto
 *                            y el vídeo de la Cámara con «Girar 180°»
 * Cada una dice «MCAMARA X: todo bien (...)» o sus «MAL:», y acaba con 0 o 1. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "uvc.h"
#include "jgira.h"
#include <time.h>

#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STBI_WRITE_NO_STDIO
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

static int mal, hechas;
static void comprueba(int bien, const char *qué)
{
    hechas++;
    if (!bien) { printf("MAL: %s\n", qué); mal++; }
}

/* ---------------------------------------------------------------- la cámara de mentira: su descriptor */
static uint8_t des[4096];
static uint32_t ndes;
static void pon(const uint8_t *d, uint32_t n) { if (ndes + n <= sizeof des) { memcpy(des + ndes, d, n); ndes += n; } }
static void p16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *p, uint32_t v) { p16(p, v); p16(p + 2, v >> 16); }
static void interfaz(int n, int variante, int extremos, int subclase)
{
    uint8_t d[9] = { 9, 4, (uint8_t)n, (uint8_t)variante, (uint8_t)extremos, 14, (uint8_t)subclase, 0, 0 };
    pon(d, 9);
}
static void extremo(int dir, int tipo, uint32_t paquete, int intervalo)
{
    uint8_t d[7] = { 7, 5, (uint8_t)dir, (uint8_t)tipo, 0, 0, (uint8_t)intervalo };
    p16(d + 4, paquete);
    pon(d, 7);
}
/* un tamaño (subtipo 5: sin comprimir; 7: MJPEG) con sus velocidades (en unidades de 100 ns) */
static void tamaño(int subtipo, int índice, uint32_t ancho, uint32_t alto, uint32_t máx, const uint32_t *vel, int nvel)
{
    uint8_t d[26 + 4 * 8];
    uint32_t n = 26 + 4u * (uint32_t)nvel;
    memset(d, 0, sizeof d);
    d[0] = (uint8_t)n; d[1] = 0x24; d[2] = (uint8_t)subtipo; d[3] = (uint8_t)índice;
    p16(d + 5, ancho); p16(d + 7, alto);
    p32(d + 9, máx * 8u * 5u); p32(d + 13, máx * 8u * 30u);
    p32(d + 17, máx); p32(d + 21, vel[0]); d[25] = (uint8_t)nvel;
    for (int i = 0; i < nvel; i++) p32(d + 26 + 4 * i, vel[i]);
    pon(d, n);
}
static void color(void) { uint8_t d[6] = { 6, 0x24, 0x0D, 1, 1, 4 }; pon(d, 6); }
static void haz_descriptor(void)
{
    static const uint32_t v30[] = { 333333, 400000, 500000, 666666, 1000000 }, v10[] = { 1000000, 2000000 };
    static const uint32_t paquetes[7] = { 0x00C0, 0x0180, 0x0200, 0x0280, 0x0320, 0x0B20, 0x1400 };   /* 192 a 3 x 1.024 */
    ndes = 0;
    uint8_t cab[9] = { 9, 2, 0, 0, 2, 1, 0, 0x80, 250 }; pon(cab, 9);
    uint8_t iad[8] = { 8, 11, 0, 2, 14, 3, 0, 0 }; pon(iad, 8);
    /* la interfaz de control: su cabecera (UVC 1.10), la cámara, la unidad de proceso y la salida */
    interfaz(0, 0, 1, 1);
    uint8_t vc[13] = { 13, 0x24, 1, 0x10, 0x01, 0x4E, 0, 0x00, 0x6C, 0xDC, 0x02, 1, 1 }; pon(vc, 13);
    uint8_t cam[18] = { 18, 0x24, 2, 1, 0x01, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0x0E, 0, 0 }; pon(cam, 18);
    uint8_t pro[11] = { 11, 0x24, 5, 2, 1, 0, 0, 2, 0x7F, 0x17, 0 }; pon(pro, 11);
    uint8_t sal[9] = { 9, 0x24, 3, 3, 0x01, 0x01, 0, 2, 0 }; pon(sal, 9);
    extremo(0x83, 3, 16, 6);
    uint8_t eint[5] = { 5, 0x25, 3, 16, 0 }; pon(eint, 5);
    /* la interfaz del vídeo, variante 0 (sin extremo): los formatos */
    interfaz(1, 0, 0, 2);
    uint8_t ent[15] = { 15, 0x24, 1, 2, 0, 0, 0x81, 0, 3, 1, 0, 0, 1, 0, 0 }; pon(ent, 15);
    uint8_t mjpg[11] = { 11, 0x24, 6, 1, 3, 1, 1, 0, 0, 0, 0 }; pon(mjpg, 11);
    tamaño(7, 1, 1280, 720, 1843200, v30, 5);
    tamaño(7, 2, 640, 480, 614400, v30, 5);
    tamaño(7, 3, 320, 240, 153600, v30, 5);
    uint8_t foto[10] = { 10, 0x24, 3, 0, 2, 0x00, 0x05, 0xD0, 0x02, 0 }; pon(foto, 10);   /* la foto fija: no interesa, se salta */
    color();
    uint8_t yuy2[27] = { 27, 0x24, 4, 2, 2, 'Y', 'U', 'Y', '2', 0, 0, 0x10, 0, 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71, 16, 1, 0, 0, 0, 0 };
    pon(yuy2, 27);
    tamaño(5, 1, 640, 480, 614400, v30, 5);
    tamaño(5, 2, 1280, 720, 1843200, v10, 2);
    color();
    /* las variantes 1 a 7: el extremo isócrono, cada vez con más octetos por microtrama */
    for (int v = 1; v <= 7; v++) { interfaz(1, v, 1, 2); extremo(0x81, 5, paquetes[v - 1], 1); }
    p16(des + 2, ndes);
}

/* ---------------------------------------------------------------- el vídeo de mentira */
#define ANCHO 640
#define ALTO 480
struct saco { uint8_t *d; uint32_t n, cabe; };
static void al_saco(void *c, void *datos, int n)
{
    struct saco *s = c;
    if (n > 0 && s->n + (uint32_t)n <= s->cabe) { memcpy(s->d + s->n, datos, (size_t)n); s->n += (uint32_t)n; }
}
/* el dibujo de la trama k: franjas de color que se mueven, un degradado y un cuadro; y, arriba a la izquierda, la
 * marca del espejo: un cuadrado magenta puro (255, 0, 255; ningún otro punto de la imagen tiene tanto rojo y azul
 * con tan poco verde), quieto, para ver si la Cámara la enseña volteada (a la derecha) y la guarda sin voltear */
static void dibuja_de(uint8_t *rgb, int k, int an, int al)
{
    for (int yy = 0; yy < al; yy++)
        for (int xx = 0; xx < an; xx++) {
            /* (el dibujo es el de 640 x 480, a la escala del tamaño pedido) */
            int x = xx * ANCHO / an, y = yy * ALTO / al;
            uint8_t *p = rgb + 3 * (yy * an + xx);
            int f = ((x + 8 * k) / 80) % 7;
            p[0] = (uint8_t)((f & 1 ? 200 : 40) + y / 12);
            p[1] = (uint8_t)((f & 2 ? 190 : 30) + x / 16);
            p[2] = (uint8_t)((f & 4 ? 210 : 50) - y / 16);
            if (x > 200 + 5 * k && x < 300 + 5 * k && y > 180 && y < 260) { p[0] = 250; p[1] = 250; p[2] = (uint8_t)(10 * k); }
            if (x >= 16 && x < 112 && y >= 16 && y < 112) { p[0] = 255; p[1] = 0; p[2] = 255; }
        }
}
static void dibuja(uint8_t *rgb, int k) { dibuja_de(rgb, k, ANCHO, ALTO); }
/* quita las tablas de Huffman (los segmentos FFC4 de antes de FFDA): así mandan el MJPEG las cámaras */
static uint32_t sin_tablas(const uint8_t *e, uint32_t n, uint8_t *s)
{
    uint32_t o = 2, m = 2;
    s[0] = e[0]; s[1] = e[1];
    while (o + 4 <= n && e[o] == 0xFF && e[o + 1] != 0xDA) {
        uint32_t l = 2u + ((uint32_t)e[o + 2] << 8 | e[o + 3]);
        if (o + l > n) return 0;
        if (e[o + 1] != 0xC4) { memcpy(s + m, e + o, l); m += l; }
        o += l;
    }
    memcpy(s + m, e + o, n - o);
    return m + (n - o);
}
/* una trama, en paquetes como los de un extremo isócrono: la cabecera de 12 octetos (con PTS y SCR), hasta `carga` de datos;
 * cada cuatro paquetes, uno vacío (solo la cabecera), como hacen las cámaras cuando no tienen nada. Devuelve lo último que no
 * sea CAM_NADA. error: el primer paquete lleva el bit de error. sin_final: se pierde el último paquete. */
static int manda(struct cam_juntador *a, const uint8_t *t, uint32_t n, int fid, uint32_t carga, int error, int sin_final)
{
    uint8_t pq[3072];
    int r = CAM_NADA, x, k = 0;
    for (uint32_t o = 0; o < n; o += carga, k++) {
        uint32_t m = n - o < carga ? n - o : carga;
        int último = o + m >= n;
        if (último && sin_final) break;
        memset(pq, 0, 12);
        pq[0] = 12; pq[1] = (uint8_t)(0x80 | 0x0C | fid | (último ? 2 : 0) | (error && o == 0 ? 0x40 : 0));
        memcpy(pq + 12, t + o, m);
        x = cam_juntador_paquete(a, pq, 12 + m); if (x != CAM_NADA) r = x;
        if (k % 4 == 3) {
            pq[1] = (uint8_t)(0x80 | 0x0C | fid);
            x = cam_juntador_paquete(a, pq, 12); if (x != CAM_NADA) r = x;
        }
    }
    return r;
}

static int logica(void)
{
    struct cam_camara c;
    struct cam_eleccion e;
    struct cam_pedido pide = { 640, 480, 30, CAM_MEJOR_MJPEG };
    haz_descriptor();
    /* 1. el descriptor */
    comprueba(cam_lee_descriptor(des, ndes, &c) == 5 && c.n_modos == 5 && !c.modos_fuera && !c.caminos_fuera, "en el descriptor de la cámara hay cinco modos");
    comprueba(c.terminal_camara == 1 && c.mandos_camara == 0x0E, "y el terminal de la cámara, con sus mandos (el modo, la prioridad y el tiempo de exposición)");
    comprueba(c.version == 0x0110 && c.hay_control && c.interfaz_control == 0, "UVC 1.10, con el control en la interfaz 0");
    comprueba(c.unidad_proceso == 2 && c.mandos_proceso == 0x177F, "y la unidad de proceso (la 2), con sus mandos: el brillo, el contraste, la saturación...");
    const struct cam_modo *m = c.modos;
    comprueba(m[0].clase == CAM_MJPEG && m[1].clase == CAM_MJPEG && m[2].clase == CAM_MJPEG && m[3].clase == CAM_CRUDO && m[4].clase == CAM_CRUDO
              && !strcmp(m[0].letras, "MJPG") && !strcmp(m[3].letras, "YUY2") && m[3].bits == 16 && m[0].interfaz == 1,
              "tres modos MJPEG y dos YUY2 (de 16 bits), en la interfaz 1");
    comprueba(m[0].ancho == 1280 && m[0].alto == 720 && m[1].ancho == 640 && m[1].alto == 480 && m[2].ancho == 320 && m[2].alto == 240
              && m[0].formato == 1 && m[0].tamano == 1 && m[1].tamano == 2 && m[2].tamano == 3 && m[3].formato == 2 && m[4].tamano == 2,
              "los tamaños del MJPEG (1280x720, 640x480, 320x240) con sus números");
    comprueba(m[1].n_ritmos == 5 && m[1].ritmo_min == 333333 && m[1].ritmo_max == 1000000 && m[1].ritmo_serie == 333333 && m[1].trama_max == 614400,
              "640x480: cinco ritmos, de 30 a 10 por segundo, y lo que ocupa la trama");
    comprueba(m[4].ancho == 1280 && m[4].n_ritmos == 2 && m[4].ritmos[0] == 1000000 && m[4].ritmos[1] == 2000000, "YUY2 a 1280x720: 10 y 5 por segundo");
    const struct cam_camino *k = c.caminos;
    comprueba(c.n_caminos == 7 && k[0].octetos == 192 && k[4].octetos == 800 && k[5].octetos == 2 * 800 && k[6].octetos == 3 * 1024
              && k[6].extremo == 0x81 && k[6].variante == 7 && k[6].interfaz == 1 && !k[6].granel,
              "siete caminos isócronos, de 192 a 3.072 octetos por microtrama (los de 2 y 3 transacciones)");
    /* 2. elegir */
    comprueba(cam_elige(&c, &pide, &e) == 0 && e.modo == 1 && e.ritmo == 333333, "640x480 a 30: MJPEG, el modo 1");
    int el640 = e.modo;
    pide.ancho = 1920; pide.alto = 1080;
    comprueba(cam_elige(&c, &pide, &e) == 0 && e.modo == 0, "1920x1080 no hay: el más cercano, 1280x720");
    pide.ancho = 800; pide.alto = 600;
    comprueba(cam_elige(&c, &pide, &e) == 0 && e.modo == 1, "800x600 no hay: el más cercano, 640x480");
    pide.ancho = 640; pide.alto = 480; pide.por_segundo = 12;
    comprueba(cam_elige(&c, &pide, &e) == 0 && e.ritmo == 666666, "a 12 por segundo: entre 15 y 10, a igual distancia, el más rápido");
    pide.por_segundo = 0;
    comprueba(cam_elige(&c, &pide, &e) == 0 && e.ritmo == 333333, "sin pedir ritmo: el de serie");
    pide.crudo = CAM_SOLO_CRUDO; pide.ancho = 1280; pide.alto = 720; pide.por_segundo = 30;
    comprueba(cam_elige(&c, &pide, &e) == 0 && e.modo == 4 && e.ritmo == 1000000, "solo crudo, 1280x720 a 30: YUY2, y lo más rápido que da (10)");
    struct cam_camara sin = c;
    for (int i = 0; i < sin.n_modos; i++) if (sin.modos[i].clase == CAM_CRUDO) memcpy(sin.modos[i].letras, "NV12", 5);
    comprueba(cam_elige(&sin, &pide, &e) == -1, "un crudo que no es YUY2 no se elige (no se sabe pintar)");
    pide.crudo = CAM_SOLO_MJPEG; sin = c;
    for (int i = 0; i < sin.n_modos; i++) sin.modos[i].clase = CAM_CRUDO;
    comprueba(cam_elige(&sin, &pide, &e) == -1, "sin MJPEG y pidiendo solo MJPEG: no hay elección");
    pide.crudo = CAM_MEJOR_MJPEG;
    comprueba(cam_elige(&sin, &pide, &e) == 0, "sin MJPEG, pero admitiendo crudo: lo hay");
    /* 3. el trato (34 octetos en la 1.10): lo que se pide y lo que contesta la cámara */
    uint8_t neg[48];
    struct cam_trato t = { m[el640].formato, m[el640].tamano, 333333, 0, 0 }, dice;
    memset(neg, 0x55, sizeof neg);
    comprueba(cam_trato_largo(0x0100) == 26 && cam_trato_largo(0x0110) == 34 && cam_trato_largo(0x0150) == 48, "el trato mide 26, 34 o 48 según la norma de la cámara");
    comprueba(cam_trato_escribe(neg, 30, c.version, &t) == 0 && neg[0] == 0x55, "si el trato no cabe, no se escribe");
    comprueba(cam_trato_escribe(neg, sizeof neg, c.version, &t) == 34 && neg[0] == 1 && neg[1] == 0 && neg[2] == 1 && neg[3] == 2 && neg[4] == 0x15
              && neg[5] == 0x16 && neg[6] == 0x05 && neg[7] == 0 && neg[18] == 0 && neg[33] == 0 && neg[34] == 0x55,
              "lo que se pide a la cámara: formato 1, tamaño 2, 333.333 (el resto, a cero), en 34 octetos justos");
    p32(neg + 18, 614400); p32(neg + 22, 3072);
    comprueba(cam_trato_lee(neg, 34, &dice) == 0 && dice.formato == 1 && dice.tamano == 2 && dice.ritmo == 333333 && dice.trama_max == 614400 && dice.paquete_max == 3072,
              "lo que contesta: la trama más grande y los octetos por microtrama");
    comprueba(cam_trato_lee(neg, 25, &dice) == -1, "una contestación demasiado corta no se lee");
    int cam = cam_camino_para(&c, 1, dice.paquete_max);
    comprueba(cam == 6 && k[cam].variante == 7, "el camino que da 3.072 por microtrama: la variante 7");
    comprueba(cam_camino_para(&c, 1, 800) == 4 && cam_camino_para(&c, 1, 801) == 5 && cam_camino_para(&c, 1, 5000) == 6 && cam_camino_para(&c, 2, 100) == -1,
              "el menor camino que baste; si ninguno, el mayor; en otra interfaz, ninguno");

    /* 4. el vídeo: doce tramas MJPEG de verdad, sin tablas, en paquetes */
    static uint8_t rgb[ANCHO * ALTO * 3], jpg[400000], sinh[400000], con[400000], b0[400000], b1[400000];
    struct cam_juntador a;
    cam_juntador_prepara(&a, b0, b1, sizeof b0, 0);
    int buenas = 0, iguales = 0, con_tablas = 0;
    uint32_t octetos = 0, nc = 0;
    for (int i = 0; i < 12; i++) {
        struct saco sc = { jpg, 0, sizeof jpg };
        dibuja(rgb, i);
        if (!stbi_write_jpg_to_func(al_saco, &sc, ANCHO, ALTO, 3, rgb, 80) || sc.n < 1000) { comprueba(0, "no se ha podido hacer el JPEG de la prueba"); return 1; }
        nc = sin_tablas(jpg, sc.n, sinh);
        if (!nc || nc >= sc.n) { comprueba(0, "el JPEG de la prueba no lleva tablas que quitar"); return 1; }
        int error = i == 4, sin_final = i == 8;
        int r = manda(&a, sinh, nc, i & 1, 3072 - 12, error, sin_final);
        if (sin_final) {                                           /* se sabrá con la trama siguiente (cambia el FID) */
            comprueba(r == CAM_NADA, "la trama sin final no se da por acabada antes de tiempo");
            continue;
        }
        if (i == 9) comprueba(a.cuenta.rotas == 2 && a.cuenta.cortas == 1, "la trama que se quedó sin final se tira al llegar la siguiente");
        if (error) { comprueba(r == CAM_ROTA && a.cuenta.con_error == 1, "la trama con el bit de error se tira"); continue; }
        if (r != CAM_TRAMA) { comprueba(0, "una trama buena no sale"); continue; }
        buenas++; octetos += a.largo;
        if (a.largo != nc || memcmp(a.trama, sinh, nc)) { comprueba(0, "la trama juntada no es la que mandó la cámara"); continue; }
        long nt = cam_mjpeg_con_tablas(a.trama, a.largo, con, sizeof con);
        if (nt != (long)nc + CAM_TABLAS_LARGO) { comprueba(0, "no se le ponen las tablas de Huffman"); continue; }
        con_tablas++;
        int w1, h1, c1, w2, h2, c2;
        uint8_t *p1 = stbi_load_from_memory(con, (int)nt, &w1, &h1, &c1, 3);     /* lo de la cámara, con las tablas puestas */
        uint8_t *p2 = stbi_load_from_memory(jpg, (int)sc.n, &w2, &h2, &c2, 3);   /* el original */
        if (p1 && p2 && w1 == ANCHO && h1 == ALTO && w2 == ANCHO && h2 == ALTO && !memcmp(p1, p2, ANCHO * ALTO * 3)) iguales++;
        uint8_t *p3 = stbi_load_from_memory(sinh, (int)nc, &w1, &h1, &c1, 3);    /* tal cual llega: sin tablas, o no se ve o se ve mal */
        comprueba(!p3 || !p2 || memcmp(p3, p2, ANCHO * ALTO * 3) != 0, "sin las tablas la trama ya se veía bien (la prueba no probaría nada)");
        stbi_image_free(p1); stbi_image_free(p2); stbi_image_free(p3);
    }
    comprueba(buenas == 10 && a.cuenta.tramas == 10 && a.cuenta.rotas == 2, "de 12 tramas, 10 buenas y 2 tiradas");
    comprueba(con_tablas == 10 && iguales == 10, "las 10 buenas, con las tablas puestas, se ven igual que el original, punto a punto");
    comprueba(a.cuenta.vacios > 0 && a.cuenta.cabeceras_malas == 0 && a.cuenta.largas == 0, "los paquetes vacíos se cuentan y no son un error");
    /* una imagen que ya trae sus tablas se deja como está; lo que no es JPEG, o no cabe, se dice */
    struct saco sc = { jpg, 0, sizeof jpg };
    stbi_write_jpg_to_func(al_saco, &sc, ANCHO, ALTO, 3, rgb, 80);
    comprueba(cam_mjpeg_con_tablas(jpg, sc.n, con, sizeof con) == (long)sc.n && !memcmp(con, jpg, sc.n), "una imagen que ya trae sus tablas se copia tal cual");
    comprueba(cam_mjpeg_con_tablas(rgb, 5000, con, sizeof con) == -1 && cam_mjpeg_con_tablas(sinh, nc, con, nc + 100) == -2, "lo que no es JPEG: -1; si no cabe: -2");
    comprueba(cam_mjpeg_entera(sinh, nc) && !cam_mjpeg_entera(sinh, nc - 3) && !cam_mjpeg_entera(rgb, 5000), "se sabe si una imagen está entera");
    uint8_t tablas[CAM_TABLAS_LARGO + 8];
    memset(tablas, 0xA5, sizeof tablas);
    comprueba(cam_tablas_huffman(tablas) == CAM_TABLAS_LARGO && tablas[0] == 0xFF && tablas[1] == 0xC4 && tablas[CAM_TABLAS_LARGO] == 0xA5, "las tablas de serie ocupan lo que se dice");
    /* una trama que no cabe: se tira sin escribir fuera */
    static uint8_t c0[5000 + 64], c1b[5000 + 64];
    memset(c0 + 5000, 0xA5, 64); memset(c1b + 5000, 0xA5, 64);
    cam_juntador_prepara(&a, c0, c1b, 5000, 0);
    int r = manda(&a, sinh, 60000, 0, 3060, 0, 0), intacto = 1;
    for (int i = 0; i < 64; i++) if (c0[5000 + i] != 0xA5 || c1b[5000 + i] != 0xA5) intacto = 0;
    comprueba(r == CAM_ROTA && a.cuenta.largas >= 1 && intacto, "una trama mayor que su sitio se tira sin escribir fuera");

    /* 5. YUY2 (sin comprimir): del tamaño exacto, y a colores */
    static uint8_t yuy[ANCHO * ALTO * 2], y0[ANCHO * ALTO * 2], y1[ANCHO * ALTO * 2];
    static uint32_t pant[ANCHO * ALTO];
    for (int y = 0; y < ALTO; y++)
        for (int x = 0; x < ANCHO; x += 2) {
            uint8_t *p = yuy + 2 * (y * ANCHO + x);
            int gris = (x / 2 + y / 2) & 255;
            p[0] = (uint8_t)gris; p[1] = 128; p[2] = (uint8_t)gris; p[3] = 128;
        }
    cam_juntador_prepara(&a, y0, y1, sizeof y0, ANCHO * ALTO * 2);
    comprueba(manda(&a, yuy, sizeof yuy, 0, 3060, 0, 0) == CAM_TRAMA && a.largo == sizeof yuy && !memcmp(a.trama, yuy, sizeof yuy), "la trama YUY2 entera");
    comprueba(manda(&a, yuy, sizeof yuy - 5000, 1, 3060, 0, 0) == CAM_ROTA && a.cuenta.cortas == 1, "la trama YUY2 corta se tira");
    comprueba(manda(&a, yuy, sizeof yuy, 0, 3060, 0, 1) == CAM_NADA, "una YUY2 a la que le falta el último paquete sigue a medias");
    comprueba(manda(&a, yuy, sizeof yuy, 1, 3060, 0, 0) == CAM_TRAMA && a.cuenta.rotas == 2, "y se tira al llegar la siguiente, que sale entera");
    cam_yuy2_a_rgb(yuy, ANCHO, ALTO, pant, ANCHO);
    int grises = 1;
    for (int y = 0; y < ALTO && grises; y += 7)
        for (int x = 0; x < ANCHO; x += 2) {
            uint32_t g = (uint32_t)((x / 2 + y / 2) & 255);
            if (pant[y * ANCHO + x] != (g << 16 | g << 8 | g) || pant[y * ANCHO + x + 1] != pant[y * ANCHO + x]) { grises = 0; break; }
        }
    comprueba(grises, "YUY2 a RGB: los grises salen grises");
    /* los colores puros, con los números de JPEG: rojo (76, 85, 255), verde (150, 44, 21), azul (29, 255, 107); y un ancho impar */
    static const uint8_t col[12] = { 76, 85, 76, 255, 150, 44, 150, 21, 29, 255, 29, 107 };
    uint32_t tres[6];
    cam_yuy2_a_rgb(col, 6, 1, tres, 6);
    int bien = 1;
    static const int quiere[3][3] = { { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 } };
    for (int i = 0; i < 3; i++)
        for (int q = 0; q < 3; q++) {
            int v = (int)((tres[2 * i] >> (16 - 8 * q)) & 255);
            if (v < quiere[i][q] - 3 || v > quiere[i][q] + 3 || tres[2 * i] != tres[2 * i + 1]) bien = 0;
        }
    comprueba(bien, "YUY2 a RGB: el rojo, el verde y el azul puros");
    uint32_t impar[4] = { 0, 0, 0, 0x12345678 };
    static const uint8_t yi[6] = { 200, 128, 100, 128, 50, 128 };
    cam_yuy2_a_rgb(yi, 3, 1, impar, 3);
    comprueba(impar[0] == 0xC8C8C8 && impar[1] == 0x646464 && impar[2] == 0x323232 && impar[3] == 0x12345678, "YUY2 de ancho impar: el último punto, sin pasarse");
    if (mal) { printf("MCAMARA logica: %d MAL de %d\n", mal, hechas); return 1; }
    printf("MCAMARA logica: todo bien (%d comprobaciones; el descriptor de %u octetos: 5 modos (MJPEG y YUY2), 7 caminos; 12 tramas de 640x480 en MJPEG sin tablas: 10 buenas, %u octetos, iguales que el original; 2 tiradas)\n",
           hechas, (unsigned)ndes, (unsigned)octetos);
    return 0;
}

/* ---------------------------------------------------------------- MCAMARA hostil */
static uint64_t semilla = 0x9E3779B97F4A7C15ull;
static uint32_t azar(void)
{
    semilla ^= semilla << 13; semilla ^= semilla >> 7; semilla ^= semilla << 17;
    return (uint32_t)(semilla >> 24);
}
#define GUARDA 32
static int guardas_bien(const uint8_t *p, size_t n)       /* p: el sitio; antes y después, GUARDA octetos con 0xA5 */
{
    for (int i = 0; i < GUARDA; i++) if (p[-1 - i] != 0xA5 || p[n + i] != 0xA5) return 0;
    return 1;
}
static int hostil(long veces)
{
    long leidos = 0, elegidos = 0, tramas = 0, arregladas = 0;
    haz_descriptor();
    /* 1. descriptores estropeados: cada uno en un sitio de su tamaño justo (ASan avisa si se lee un octeto de más) */
    for (long v = 0; v < veces; v++) {
        size_t n = (azar() % 8 == 0) ? azar() % (ndes + 1) : ndes;
        uint8_t *d = malloc(n ? n : 1);
        struct cam_camara c;
        if (!d) { comprueba(0, "sin memoria"); return 1; }
        memcpy(d, des, n);
        for (uint32_t q = azar() % 9; q && n; q--) d[azar() % n] = (uint8_t)azar();
        int modos = cam_lee_descriptor(d, n, &c);
        free(d);
        int bien = modos == c.n_modos && c.n_modos <= CAM_MAX_MODOS && c.n_caminos <= CAM_MAX_CAMINOS;
        for (int i = 0; bien && i < c.n_modos; i++) {
            const struct cam_modo *m = &c.modos[i];
            if (!m->ancho || !m->alto || !m->ritmo_serie || m->n_ritmos > CAM_MAX_RITMOS || m->letras[4] || (m->clase != CAM_MJPEG && m->clase != CAM_CRUDO)) bien = 0;
        }
        if (!bien) { comprueba(0, "un descriptor estropeado deja la lista de modos mal"); return 1; }
        if (modos) leidos++;
        struct cam_pedido p = { (uint16_t)azar(), (uint16_t)azar(), (uint16_t)(azar() % 200), (uint8_t)(azar() % 3) };
        struct cam_eleccion e = { -1, 0 };
        if (cam_elige(&c, &p, &e) == 0) {
            elegidos++;
            if (e.modo < 0 || e.modo >= c.n_modos || !e.ritmo) { comprueba(0, "se elige un modo que no existe, o sin ritmo"); return 1; }
        }
        int k = cam_camino_para(&c, (uint8_t)(azar() % 3), azar() % 5000);
        if (k < -1 || k >= c.n_caminos) { comprueba(0, "se da un camino que no existe"); return 1; }
    }
    hechas++;
    /* 2. paquetes al azar, en sitios pequeños con centinelas: MJPEG y crudo */
    static uint8_t zona[2 * (2000 + 2 * GUARDA)];
    for (int crudo = 0; crudo < 2; crudo++) {
        struct cam_juntador j;
        uint8_t *sa = zona + GUARDA, *sb = zona + 2000 + 3 * GUARDA, pq[400];
        memset(zona, 0xA5, sizeof zona);
        cam_juntador_prepara(&j, sa, sb, 2000, crudo ? 1500 : 0);
        for (long v = 0; v < veces; v++) {
            size_t n = azar() % sizeof pq;
            for (size_t i = 0; i < n; i++) pq[i] = (uint8_t)azar();
            if (n >= 2 && azar() % 4) {                    /* casi siempre, una cabecera que podría ser de verdad */
                pq[0] = (azar() % 3) ? 2 : 12; pq[1] = (uint8_t)((pq[0] == 12 ? 0x0C : 0) | (azar() & 0x03) | (azar() % 50 == 0 ? 0x40 : 0));
                if (!crudo && n >= 6 && azar() % 3 == 0) { pq[pq[0] < n ? pq[0] : 2] = 0xFF; if ((size_t)pq[0] + 1 < n) pq[pq[0] + 1] = 0xD8; }
                if (!crudo && n >= 6 && azar() % 3 == 0) { pq[n - 2] = 0xFF; pq[n - 1] = 0xD9; pq[1] |= 2; }
            }
            uint8_t *justo = malloc(n ? n : 1);
            if (!justo) { comprueba(0, "sin memoria"); return 1; }
            memcpy(justo, pq, n);
            int r = cam_juntador_paquete(&j, justo, n);
            free(justo);
            if (r == CAM_TRAMA) {
                tramas++;
                if (j.largo > 2000 || (j.trama != sa && j.trama != sb) || (crudo ? j.largo != 1500 : !cam_mjpeg_entera(j.trama, j.largo))) {
                    comprueba(0, "sale una trama que no es una trama"); return 1;
                }
            }
            if (j.lleva > 2000) { comprueba(0, "el juntador lleva más de lo que cabe"); return 1; }
        }
        if (!guardas_bien(sa, 2000) || !guardas_bien(sb, 2000)) { comprueba(0, "el juntador ha escrito fuera de su sitio"); return 1; }
    }
    hechas++;
    /* 3. JPEG rotos, a un sitio de tamaño al azar con centinelas */
    static uint8_t base[64] = { 0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x04, 1, 2, 0xFF, 0xDB, 0x00, 0x06, 0, 1, 2, 3, 0xFF, 0xC0, 0x00, 0x05, 8, 0, 8,
                                0xFF, 0xDA, 0x00, 0x04, 1, 0, 0x12, 0x34, 0x56, 0x78, 0x9A, 0xFF, 0xD9 };
    static uint8_t fuera[GUARDA + 600 + GUARDA];
    for (long v = 0; v < veces; v++) {
        uint8_t e[64];
        size_t n = (azar() % 4 == 0) ? azar() % 37 : 36, cabe = azar() % 600;
        memcpy(e, base, sizeof e);
        for (uint32_t q = azar() % 4; q && n; q--) e[azar() % n] = (uint8_t)azar();
        uint8_t *justo = malloc(n ? n : 1);
        if (!justo) { comprueba(0, "sin memoria"); return 1; }
        memcpy(justo, e, n);
        memset(fuera, 0xA5, sizeof fuera);
        long r = cam_mjpeg_con_tablas(justo, n, fuera + GUARDA, cabe);
        (void)cam_mjpeg_entera(justo, n);
        free(justo);
        if (r < -2 || r > (long)cabe || !guardas_bien(fuera + GUARDA, cabe)) { comprueba(0, "al poner las tablas se escribe fuera, o se devuelve un largo imposible"); return 1; }
        if (r == (long)n + CAM_TABLAS_LARGO) arregladas++;
    }
    hechas++;
    if (!leidos || !elegidos || !tramas || !arregladas) comprueba(0, "la prueba hostil no ha llegado a probar algo (ni un descriptor leído, o ni una trama, o ni un JPEG arreglado)");
    if (mal) { printf("MCAMARA hostil: %d MAL\n", mal); return 1; }
    printf("MCAMARA hostil: todo bien (%ld descriptores estropeados, %ld aún con modos y %ld con elección; %ld paquetes al azar por juntador, %ld tramas; %ld JPEG rotos, %ld arreglados; nada fuera de su sitio)\n",
           veces, leidos, elegidos, veces, tramas, veces, arregladas);
    return 0;
}

/* ---------------------------------------------------------------- MCAMARA tramas */
static int escribe_archivo(const char *nombre, const uint8_t *d, size_t n)
{
    FILE *f = fopen(nombre, "wb");
    if (!f) return 0;
    int bien = fwrite(d, 1, n, f) == n;
    return fclose(f) == 0 && bien;
}
static int tramas(const char *carpeta, int cuántas)
{
    static const struct { char letra; int an, al; } T[3] = { { 't', 640, 480 }, { 'q', 320, 240 }, { 'g', 1280, 720 } };
    static uint8_t rgb[1280 * 720 * 3], jpg[2000000], sinh[2000000], con[2000000];
    char nombre[600];
    for (int z = 0; z < 3; z++)
        for (int i = 0; i < cuántas; i++) {
            struct saco sc = { jpg, 0, sizeof jpg };
            dibuja_de(rgb, i, T[z].an, T[z].al);
            if (!stbi_write_jpg_to_func(al_saco, &sc, T[z].an, T[z].al, 3, rgb, 80) || sc.n < 1000) { printf("MAL: no se ha podido hacer el JPEG %c%d\n", T[z].letra, i); return 1; }
            uint32_t nc = sin_tablas(jpg, sc.n, sinh);
            long nt = nc ? cam_mjpeg_con_tablas(sinh, nc, con, sizeof con) : -1;
            if (nt <= 0) { printf("MAL: la trama %c%d no se deja quitar y poner las tablas\n", T[z].letra, i); return 1; }
            snprintf(nombre, sizeof nombre, "%s/%c%02d.sin", carpeta, T[z].letra, i);
            if (!escribe_archivo(nombre, sinh, nc)) { printf("MAL: no se puede escribir %s\n", nombre); return 1; }
            snprintf(nombre, sizeof nombre, "%s/%c%02d.jpg", carpeta, T[z].letra, i);
            if (!escribe_archivo(nombre, con, (size_t)nt)) { printf("MAL: no se puede escribir %s\n", nombre); return 1; }
        }
    printf("MCAMARA tramas: todo bien (%d tramas de %d x %d, y otras tantas de 320 x 240 y de 1280 x 720)\n", cuántas, ANCHO, ALTO);
    return 0;
}

/* ---------------------------------------------------------------- MCAMARA gira */
/* ¿se ve b (an x al, RGB) como a dada la vuelta? Lo más que se aparta un punto y, en milésimas, lo que se aparta de media */
static void compara_girada(const uint8_t *a, const uint8_t *b, int an, int al, int *peor, long *media)
{
    long suma = 0;
    *peor = 0;
    for (int y = 0; y < al; y++)
        for (int x = 0; x < an; x++)
            for (int q = 0; q < 3; q++) {
                int d = (int)a[3 * ((al - 1 - y) * an + (an - 1 - x)) + q] - (int)b[3 * (y * an + x) + q];
                if (d < 0) d = -d;
                if (d > *peor) *peor = d;
                suma += d;
            }
    *media = suma * 1000 / ((long)an * al * 3);
}

static uint64_t ns_ahora(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

/* dónde está la marca magenta (el centro de sus puntos, en tantos por ciento): -1 si no está */
static int marca_en(const uint8_t *p, int an, int al, int *cx, int *cy)
{
    long n = 0, sx = 0, sy = 0;
    for (int y = 0; y < al; y++)
        for (int x = 0; x < an; x++) {
            const uint8_t *q = p + 3 * (y * an + x);
            if (q[0] > 230 && q[2] > 230 && q[1] < 60) { n++; sx += x; sy += y; }
        }
    if (n < 50) return -1;
    *cx = (int)(100 * sx / n / an);
    *cy = (int)(100 * sy / n / al);
    return 0;
}

static int gira(void)
{
    static uint8_t rgb[1280 * 720 * 3], jpg[2000000], sinh[2000000], con[2000000], g1[2200000], g2[2200000], r1[2200000], r2[2200000];
    struct jgira_sitio w = { NULL, 0 };
    static const struct { int an, al, calidad; const char *que; } C[5] = {
        { 640, 480, 80, "640 x 480, el color a la cuarta parte (4:2:0)" },
        { 640, 480, 95, "640 x 480, el color entero (4:4:4)" },
        { 320, 240, 80, "320 x 240" },
        { 1280, 720, 80, "1280 x 720" },
        { 176, 144, 80, "176 x 144" },
    };
    int peor_todas = 0, cuantas = 0;
    for (int z = 0; z < 5; z++) {
        int an = C[z].an, al = C[z].al, w1, h1, k1, w2, h2, k2, peor, cx, cy;
        long media;
        char que[200];
        struct saco sc = { jpg, 0, sizeof jpg };
        dibuja_de(rgb, 3 + z, an, al);
        if (!stbi_write_jpg_to_func(al_saco, &sc, an, al, 3, rgb, C[z].calidad)) { comprueba(0, "no se ha podido hacer el JPEG de la prueba"); continue; }
        /* tal cual la manda la cámara (sin tablas) y con sus tablas puestas (como la da el servicio) */
        uint32_t nc = sin_tablas(jpg, sc.n, sinh);
        long nt = cam_mjpeg_con_tablas(sinh, nc, con, sizeof con);
        long a = jgira_180(con, (size_t)nt, g1, sizeof g1, &w);
        long b = jgira_180(sinh, nc, r1, sizeof r1, &w);
        snprintf(que, sizeof que, "%s: se gira (%ld)", C[z].que, a);
        comprueba(a > 0 && b > 0, que);
        if (a <= 0 || b <= 0) continue;
        uint8_t *o = stbi_load_from_memory(con, (int)nt, &w1, &h1, &k1, 3), *x = stbi_load_from_memory(g1, (int)a, &w2, &h2, &k2, 3);
        comprueba(o && x && w1 == an && h1 == al && w2 == an && h2 == al, "la girada se descomprime, del mismo tamaño");
        if (o && x && w2 == an && h2 == al) {
            compara_girada(o, x, an, al, &peor, &media);
            if (peor > peor_todas) peor_todas = peor;
            snprintf(que, sizeof que, "%s: girada se ve como la original dada la vuelta (se aparta %d como mucho, %ld milésimas de media)", C[z].que, peor, media);
            comprueba(peor <= 4 && media <= 300, que);
            comprueba(marca_en(o, an, al, &cx, &cy) == 0 && cx < 50 && cy < 50 && marca_en(x, an, al, &cx, &cy) == 0 && cx > 50 && cy > 50,
                      "la marca de arriba a la izquierda, girada, abajo a la derecha");
            cuantas++;
        }
        stbi_image_free(o);
        stbi_image_free(x);
        /* dos veces: la misma imagen (los mismos coeficientes, las mismas tablas), igual que codificarla otra vez sin girar */
        long c2 = jgira_180(g1, (size_t)a, g2, sizeof g2, &w), c0 = jgira_recodifica(con, (size_t)nt, r2, sizeof r2, &w, 0, -1);
        comprueba(c2 > 0 && c2 == c0 && !memcmp(g2, r2, (size_t)c2), "girada dos veces es, octeto a octeto, la misma imagen codificada otra vez");
        comprueba(c0 == nt && !memcmp(r2, con, (size_t)nt), "y codificada otra vez sin girar, la de la cámara tal cual (la codificación es la misma)");
        /* sin tablas: igual que con ellas, salvo las tablas */
        comprueba(b + CAM_TABLAS_LARGO == a && !memcmp(r1 + (b - 200), g1 + (a - 200), 200), "sin tablas (como la manda la cámara) se gira igual, con las de serie");
        /* con marcas de reinicio (muchas cámaras las ponen): cada 3 MCU */
        long d = jgira_recodifica(con, (size_t)nt, r1, sizeof r1, &w, 0, 3);
        long e = d > 0 ? jgira_180(r1, (size_t)d, r2, sizeof r2, &w) : -100;
        uint8_t *p1 = d > 0 ? stbi_load_from_memory(r1, (int)d, &w1, &h1, &k1, 3) : NULL, *p2 = e > 0 ? stbi_load_from_memory(r2, (int)e, &w2, &h2, &k2, 3) : NULL;
        uint8_t *p0 = stbi_load_from_memory(con, (int)nt, &w1, &h1, &k1, 3), *p3 = stbi_load_from_memory(g1, (int)a, &w2, &h2, &k2, 3);
        int dri = 0;
        for (long i = 0; d > 0 && i + 1 < d; i++)
            if (r1[i] == 0xFF && r1[i + 1] >= 0xD0 && r1[i + 1] <= 0xD7) dri++;
        snprintf(que, sizeof que, "%s, con marcas de reinicio cada 3 MCU (%d): se ve igual, y girada se ve igual que girada sin ellas", C[z].que, dri);
        comprueba(d > 0 && e > 0 && dri > 10 && p0 && p1 && p2 && p3 && !memcmp(p0, p1, (size_t)an * al * 3) && !memcmp(p2, p3, (size_t)an * al * 3), que);
        stbi_image_free(p0); stbi_image_free(p1); stbi_image_free(p2); stbi_image_free(p3);
    }
    /* los bordes: 100 x 100 no son MCU enteras (de 16 x 16): no se gira así */
    {
        struct saco sc = { jpg, 0, sizeof jpg };
        dibuja_de(rgb, 1, 100, 100);
        stbi_write_jpg_to_func(al_saco, &sc, 100, 100, 3, rgb, 80);
        comprueba(jgira_180(jpg, sc.n, g1, sizeof g1, &w) == JG_BORDES, "100 x 100 (no son MCU enteras): «los bordes», para girarla a mano");
        comprueba(jgira_recodifica(jpg, sc.n, g1, sizeof g1, &w, 0, -1) == (long)sc.n && !memcmp(g1, jpg, sc.n), "(y sin girar, sí: la misma)");
        comprueba(jgira_180(jpg, sc.n, g1, 500, &w) == JG_BORDES && jgira_180(rgb, 5000, g1, sizeof g1, &w) == JG_NO_SE, "lo que no es JPEG, se dice");
    }
    /* lo que tarda: 1280 x 720, como en el vídeo (comprimir otra vez cada imagen tardaría mucho más) */
    struct saco sc = { jpg, 0, sizeof jpg };
    dibuja_de(rgb, 7, 1280, 720);
    stbi_write_jpg_to_func(al_saco, &sc, 1280, 720, 3, rgb, 80);
    uint64_t t0 = ns_ahora();
    int vueltas = 0;
    long ga = 0;
    while (vueltas < 40) { ga = jgira_180(jpg, sc.n, g1, sizeof g1, &w); vueltas++; }
    uint64_t gira_us = (ns_ahora() - t0) / 1000 / (uint64_t)vueltas;
    comprueba(ga > 0 && jgira_180(jpg, sc.n, g1, (size_t)ga - 1, &w) == JG_NO_CABE, "si no cabe, se dice");
    /* rotas: cortadas, con octetos cambiados... nunca se escribe ni se lee fuera (ASan; y centinelas) */
    static uint8_t mala[400000];
    uint32_t nc = sin_tablas(jpg, sc.n, sinh);
    int rotas = 0, dichas = 0;
    for (int i = 0; i < 20000; i++) {
        size_t n = nc;
        memcpy(mala, sinh, n);
        int que = (int)(azar() % 4);
        if (que == 0) n = 2 + azar() % (uint32_t)(n - 2);
        else for (int k = 0; k < 1 + (int)(azar() % 8); k++) mala[azar() % n] = (uint8_t)azar();
        if (que == 3) mala[2 + azar() % 600] = (uint8_t)azar();             /* en la cabecera */
        memset(g2 + 300000, 0xA5, 64);
        long r = jgira_180(mala, n, g2, 300000, &w);
        if (r < 0) rotas++; else dichas++;
        for (int k = 0; k < 64; k++)
            if (g2[300000 + k] != 0xA5) { comprueba(0, "una imagen rota ha escrito fuera de su sitio"); i = 20000; break; }
    }
    jgira_suelta(&w);
    if (mal) { printf("MCAMARA gira: %d MAL de %d\n", mal, hechas); return 1; }
    printf("MCAMARA gira: todo bien (%d comprobaciones; %d imágenes giradas sin descomprimir, iguales a la original dada la vuelta (se apartan %d como mucho); "
           "1280 x 720 en %llu µs; 20.000 rotas: %d dichas y %d giradas igual, sin salirse)\n",
           hechas, cuantas, peor_todas, (unsigned long long)gira_us, rotas, dichas);
    return 0;
}

/* ---------------------------------------------------------------- MCAMARA lista */
static int lista(const char *nombre)
{
    static uint8_t d[65536];
    FILE *f = fopen(nombre, "rb");
    if (!f) { printf("MAL: no se puede abrir %s\n", nombre); return 1; }
    size_t n = fread(d, 1, sizeof d, f);
    fclose(f);
    const uint8_t *p = d;
    if (n >= 18 && p[0] == 18 && p[1] == 1) { p += 18; n -= 18; }               /* el «descriptors» de Linux: primero, el del aparato */
    struct cam_camara c;
    if (!cam_lee_descriptor(p, n, &c)) { printf("MCAMARA lista: no es una cámara (no hay vídeo USB en el descriptor)\n"); return 1; }
    printf("Cámara USB (UVC %x.%02x): %d modos\n", c.version >> 8, c.version & 255, c.n_modos);
    int formato = -1, interfaz = -1;
    for (int i = 0; i < c.n_modos; i++) {
        const struct cam_modo *m = &c.modos[i];
        if (m->formato != formato || m->interfaz != interfaz) {
            formato = m->formato; interfaz = m->interfaz;
            if (m->clase == CAM_MJPEG) printf("  Formato %d: MJPEG (comprimido)\n", m->formato);
            else printf("  Formato %d: %s sin comprimir, %d bits por punto\n", m->formato, m->letras, m->bits);
        }
        printf("    %4u x %-4u hasta %u imágenes por segundo\n", m->ancho, m->alto, m->ritmo_min ? (unsigned)(10000000u / m->ritmo_min) : 0u);
    }
    uint32_t mayor = 0; int isocronos = 0;
    for (int i = 0; i < c.n_caminos; i++) {
        if (c.caminos[i].granel) printf("  Envío a granel: paquetes de %u octetos\n", (unsigned)c.caminos[i].octetos);
        else { isocronos++; if (c.caminos[i].octetos > mayor) mayor = c.caminos[i].octetos; }
    }
    if (isocronos) printf("  Envío isócrono: %d caminos, hasta %u octetos por microtrama\n", isocronos, (unsigned)mayor);
    if (c.unidad_proceso) {
        /* los mandos de la unidad de proceso [UVC 1.5, tabla 3-8, bmControls] */
        static const char *const P[19] = { "brillo", "contraste", "tono", "saturación", "nitidez", "gamma", "temperatura del blanco",
                                           "componentes del blanco", "compensación del contraluz", "ganancia", "frecuencia de la red",
                                           "tono automático", "temperatura del blanco automática", "componentes del blanco automáticos",
                                           "multiplicador digital", "límite del multiplicador", "norma de vídeo analógico",
                                           "bloqueo del vídeo analógico", "contraste automático" };
        printf("  Unidad de proceso %u, mandos (%06X):", c.unidad_proceso, (unsigned)c.mandos_proceso);
        for (int i = 0; i < 19; i++)
            if (c.mandos_proceso >> i & 1) printf(" %s;", P[i]);
        printf("\n  La Cámara deja cambiar: %s%s%s%s\n", c.mandos_proceso & 1 ? "brillo " : "", c.mandos_proceso & 2 ? "contraste " : "",
               c.mandos_proceso & 8 ? "saturación" : "", c.mandos_proceso & 11 ? "" : "nada");
    } else printf("  Sin unidad de proceso: la Cámara no deja cambiar el brillo, el contraste ni la saturación\n");
    if (c.modos_fuera || c.caminos_fuera) printf("  (no han cabido %u modos y %u caminos)\n", c.modos_fuera, c.caminos_fuera);
    struct cam_pedido pide = { 640, 480, 30, CAM_MEJOR_MJPEG };
    struct cam_eleccion e;
    if (cam_elige(&c, &pide, &e) == 0) {
        const struct cam_modo *m = &c.modos[e.modo];
        printf("  Hispa-64 elegiría: %s a %u x %u, %u por segundo\n", m->clase == CAM_MJPEG ? "MJPEG" : m->letras, m->ancho, m->alto, (unsigned)(10000000u / e.ritmo));
    }
    printf("MCAMARA lista: todo bien\n");
    return 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc >= 2 && !strcmp(argv[1], "logica")) return logica();
    if (argc >= 2 && !strcmp(argv[1], "hostil")) return hostil(argc >= 3 && atol(argv[2]) > 0 ? atol(argv[2]) : 200000);
    if (argc >= 3 && !strcmp(argv[1], "lista")) return lista(argv[2]);
    if (argc >= 3 && !strcmp(argv[1], "vuelca")) {
        haz_descriptor();
        FILE *f = fopen(argv[2], "wb");
        if (!f || fwrite(des, 1, ndes, f) != ndes) { printf("MAL: no se puede escribir %s\n", argv[2]); return 1; }
        fclose(f);
        printf("MCAMARA vuelca: todo bien (%u octetos)\n", (unsigned)ndes);
        return 0;
    }
    if (argc >= 2 && !strcmp(argv[1], "gira")) return gira();
    if (argc >= 4 && !strcmp(argv[1], "girala")) {
        static uint8_t e[4000000], g[4600000];
        struct jgira_sitio w = { NULL, 0 };
        FILE *f = fopen(argv[2], "rb");
        size_t n = f ? fread(e, 1, sizeof e, f) : 0;
        if (f) fclose(f);
        long r = n ? jgira_180(e, n, g, sizeof g, &w) : -100;
        jgira_suelta(&w);
        if (r <= 0 || !escribe_archivo(argv[3], g, (size_t)r)) { printf("MAL: %s no se gira (%ld)\n", argv[2], r); return 1; }
        printf("MCAMARA girala: todo bien (%ld octetos)\n", r);
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "tramas")) return tramas(argv[2], argc >= 4 && atoi(argv[3]) > 0 && atoi(argv[3]) <= 99 ? atoi(argv[3]) : 24);
    printf("uso: MCAMARA logica | hostil [N] | lista ARCHIVO | vuelca ARCHIVO | tramas CARPETA [N] | gira | girala ENTRADA SALIDA\n");
    return 2;
}
