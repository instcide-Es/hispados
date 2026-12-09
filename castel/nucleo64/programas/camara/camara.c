/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/camara.c - CAMARA, la Cámara de Hispa-64
 * (docs/64/HISPA-64.md, sección 75): verse, hacer fotos y grabar vídeo con
 * la cámara del equipo. Con el estilo de hoy de la oficina (tema.h claro y
 * oscuro, la letra a la escala de la pantalla) y su capa «so».
 *
 * Todo se lo pide al servicio CAMARAD (cam64.h); encender la cámara lo
 * decide el usuario: al abrirse el programa pide encenderla y el sistema
 * pregunta (el escritorio: «¿Dejar que Cámara use la cámara?»). Mientras
 * está encendida lo dice aquí («● Cámara encendida») y en la barra del
 * escritorio. Al cerrar la ventana, se apaga.
 *   - la imagen, a lo grande, ajustada a la ventana;
 *   - «Hacer una foto» (Espacio): un JPEG en Imágenes, «Foto AAAA-MM-DD
 *     HH.MM.SS.jpg»;
 *   - «Grabar vídeo» (G) y «Parar»: un .AVI con las imágenes en JPEG (sin
 *     códecs con patentes y sin sonido) en Vídeos, «Vídeo AAAA-MM-DD
 *     HH.MM.SS.avi»; mientras graba, «● Grabando 0:07»;
 *   - «Apagar la cámara» / «Encender la cámara» (Intro).
 * Nada se distingue solo por el color: cada estado lleva su forma y su
 * palabra. Esc cierra. Opciones (las pruebas): «--dice» cuenta lo que hace;
 * «--espera=N» espera a tener N imágenes antes de atender; «--oscuro» y
 * «--claro»; «--apagada», sin encender al abrir; «--crudo» pide a la
 * cámara el vídeo sin comprimir (YUY2) en vez de MJPEG.
 *
 * La cámara va en un hilo aparte (pedir permiso puede tardar lo que tarde
 * el usuario en contestar): la ventana no se queda parada. Ese hilo solo
 * recoge las tramas y las guarda (la foto, el vídeo), que es rápido;
 * descomprimirlas para verlas lo hace la ventana, a lo que dé el equipo: en
 * uno lento se verán menos imágenes por segundo, pero el vídeo se graba
 * con todas. */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "so.h"
#include "ui.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"
#include "tema.h"
#include "cam64.h"
#include "uvc.h"
#include "avi.h"

#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STBI_WRITE_NO_STDIO
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

const char ofi_programa[] = "CAMARA";

enum { E_APAGADA, E_PIDIENDO, E_ENCENDIDA, E_FALLO };
enum { Q_NADA, Q_ENCENDER, Q_APAGAR, Q_SALIR };

/* ---- lo que comparten la ventana y el hilo de la cámara (con mx) ---- */
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int estado = E_APAGADA, quiere = Q_NADA;
static char fallo[200];                 /* por qué no (E_FALLO) */
static u8 *ult;                         /* la última trama tal como llega (JPEG, o YUY2), para que la ventana la pinte */
static u32 ult_n, ult_cabe, ult_formato, ult_an, ult_al;
static u32 img_num;                     /* cuántas han llegado */
static u32 *img;                        /* (solo de la ventana) la última descomprimida, 0x00RRGGBB */
static int img_an, img_al;
static u32 img_de;                      /* de qué trama es */
static int foto_pedida, graba_pedido;   /* (graba_pedido: 1 empezar, 2 parar) */
static int grabando;
static u64 graba_t0;
static u32 graba_tramas;
static char aviso[300];                 /* lo último que ha pasado (la foto guardada...) */
static u32 aviso_num;
static char nombre_cam[48];
static u32 fotos, videos;
static int pide_crudo;                  /* «--crudo»: sin comprimir */

/* ---- la ventana ---- */
static lienzo L;
static int v, U, AN, AL;
static int cara_n, cara_b;
static int capturas;
enum { Z_NADA, Z_ENCENDER, Z_FOTO, Z_GRABAR };
static struct { int x, y, an, al, que; } zs[8];
static int nz, foco = Z_FOTO;

static u64 ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (u64)t.tv_sec * 1000000000ull + (u64)t.tv_nsec;
}

/* ============================================================ los archivos */
static void pon_aviso(const char *f, const char *a, const char *b)
{
    snprintf(aviso, sizeof aviso, f, a, b);
    aviso_num++;
}

/* «CASA/Carpeta/Clase AAAA-MM-DD HH.MM.SS.ext» (la carpeta, hecha); si ya existe, con «(2)»... */
static int ruta_nueva(char *r, size_t cabe, const char *carpeta, const char *clase, const char *ext)
{
    const char *casa = getenv("HOME");
    char c[300];
    time_t t = time(NULL);
    struct tm tm;
    struct stat st;

    if (!casa || !casa[0]) casa = "/casa";
    snprintf(c, sizeof c, "%s/%s", casa, carpeta);
    if (mkdir(c, 0755) < 0 && errno != EEXIST) return -1;
    localtime_r(&t, &tm);
    for (int k = 1; k < 100; k++) {
        if (k == 1)
            snprintf(r, cabe, "%s/%s %04d-%02d-%02d %02d.%02d.%02d.%s", c, clase, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, ext);
        else
            snprintf(r, cabe, "%s/%s %04d-%02d-%02d %02d.%02d.%02d (%d).%s", c, clase, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min,
                     tm.tm_sec, k, ext);
        if (stat(r, &st) < 0) return 0;
    }
    return -1;
}

struct saco { u8 *d; u32 n, cabe; };
static void al_saco(void *c, void *datos, int n)
{
    struct saco *s = c;
    if (n > 0 && s->n + (u32)n <= s->cabe) { memcpy(s->d + s->n, datos, (size_t)n); s->n += (u32)n; }
    else if (n > 0) s->n = s->cabe + 1;
}

/* de los puntos 0x00RRGGBB a un JPEG (de malloc): lo que mide, o 0 */
static u32 a_jpeg(const u32 *px, int an, int al, u8 **sale)
{
    u8 *rgb = malloc((size_t)an * al * 3);
    struct saco s = { malloc((size_t)an * al * 3 + 4096), 0, (u32)(an * al * 3 + 4096) };
    *sale = NULL;
    if (!rgb || !s.d) { free(rgb); free(s.d); return 0; }
    for (int i = 0; i < an * al; i++) { rgb[3 * i] = (u8)(px[i] >> 16); rgb[3 * i + 1] = (u8)(px[i] >> 8); rgb[3 * i + 2] = (u8)px[i]; }
    int bien = stbi_write_jpg_to_func(al_saco, &s, an, al, 3, rgb, 90);
    free(rgb);
    if (!bien || s.n > s.cabe) { free(s.d); return 0; }
    *sale = s.d;
    return s.n;
}

/* ============================================================ el hilo de la cámara */
static struct avi video;
static char video_ruta[400];
static int hilo_acabado;

static void para_video(const char *por)
{
    /* (con mx) */
    if (!grabando) return;
    u64 dura = (ns() - graba_t0) / 1000;
    int r = avi_acaba(&video, graba_tramas > 1 ? dura * graba_tramas / (graba_tramas - 1) : dura);
    grabando = 0;
    if (r == 0 && graba_tramas) {
        videos++;
        pon_aviso("Vídeo guardado en Vídeos: «%s»%s", strrchr(video_ruta, '/') + 1, por);
    } else {
        if (!graba_tramas) remove(video_ruta);
        pon_aviso("El vídeo no se ha podido guardar%s%s", por, r ? " (¿disco lleno?)" : "");
    }
}

static void *hilo_camara(void *nada)
{
    u8 *d = NULL, *jpg = NULL;
    u32 cabe = 0, vista = 0;
    int fd = -1;
    (void)nada;

    pthread_mutex_lock(&mx);
    for (;;) {
        while (quiere == Q_NADA && estado != E_ENCENDIDA) pthread_cond_wait(&cv, &mx);
        if (quiere == Q_SALIR) break;
        if (estado != E_ENCENDIDA) {
            if (quiere != Q_ENCENDER) { quiere = Q_NADA; continue; }
            quiere = Q_NADA;
            estado = E_PIDIENDO;
            pthread_mutex_unlock(&mx);
            struct cs_estado e;
            struct cs_encendida en;
            u32 l;
            int r = -100;
            for (int i = 0; i < 30 && fd < 0; i++) {        /* (el servicio puede estar arrancando) */
                fd = cam_conecta();
                if (fd < 0) usleep(100000);
            }
            if (fd >= 0) {
                r = cam_pide(fd, CO_ESTADO, 0, 0, 0, &e, sizeof e, &l);
                if (r == CE_BIEN && l == sizeof e && !e.hay) r = CE_SIN_CAMARA;
                if (r == CE_BIEN) {
                    e.nombre[sizeof e.nombre - 1] = 0;
                    pthread_mutex_lock(&mx);
                    snprintf(nombre_cam, sizeof nombre_cam, "%s", e.nombre);
                    pthread_mutex_unlock(&mx);
                    r = cam_pide(fd, CO_ENCENDER, 640 | 480 << 16, 30, pide_crudo ? CAM_SOLO_CRUDO : CAM_MEJOR_MJPEG, &en, sizeof en, &l);
                }
            }
            pthread_mutex_lock(&mx);
            if (r == CE_BIEN) {
                estado = E_ENCENDIDA;
                vista = 0;
            } else {
                estado = E_FALLO;
                snprintf(fallo, sizeof fallo, "%s", cam_error_texto(r));
                if (fd >= 0) close(fd);
                fd = -1;
            }
            continue;
        }
        /* encendida */
        if (quiere == Q_APAGAR) {
            quiere = Q_NADA;
            para_video("");
            pthread_mutex_unlock(&mx);
            cam_pide(fd, CO_APAGAR, 0, 0, 0, NULL, 0, NULL);
            close(fd);
            fd = -1;
            pthread_mutex_lock(&mx);
            estado = E_APAGADA;
            continue;
        }
        if (quiere == Q_ENCENDER) quiere = Q_NADA;
        pthread_mutex_unlock(&mx);
        struct cs_trama t;
        int r = cam_trama(fd, vista, 500, &t, &d, &cabe);
        int vale = 0;
        if (r == 1) {
            vista = t.numero;
            vale = t.reserva > 0 && t.ancho > 0 && t.alto > 0 && t.ancho <= 8192 && t.alto <= 8192
                   && (t.formato == CF_MJPEG || (t.formato == CF_YUY2 && (u64)t.ancho * t.alto * 2 <= t.reserva));
        }
        pthread_mutex_lock(&mx);
        if (r < 0) {
            /* se ha apagado sin pedirlo (el permiso quitado, la cámara desenchufada, el servicio) */
            para_video(" (la cámara se ha apagado)");
            estado = E_FALLO;
            snprintf(fallo, sizeof fallo, "%s", cam_error_texto(r));
            close(fd);
            fd = -1;
            continue;
        }
        if (!vale) continue;
        int an = (int)t.ancho, al = (int)t.alto;
        /* la foto y el vídeo: el JPEG de la cámara tal cual; de una cruda, se hace */
        const u8 *j = d;
        u32 jn = t.reserva;
        if ((foto_pedida || grabando || graba_pedido == 1) && t.formato != CF_MJPEG) {
            u32 *px = malloc((size_t)an * al * 4);
            free(jpg);
            jpg = NULL;
            jn = 0;
            if (px) {
                cam_yuy2_a_rgb(d, t.ancho, t.alto, px, t.ancho);
                jn = a_jpeg(px, an, al, &jpg);
                free(px);
            }
            j = jpg;
        }
        if (foto_pedida) {
            char r2[400];
            FILE *f = NULL;
            int bien = 0;
            foto_pedida = 0;
            if (jn && ruta_nueva(r2, sizeof r2, "Imágenes", "Foto", "jpg") == 0 && (f = fopen(r2, "wb"))) {
                bien = fwrite(j, 1, jn, f) == jn;
                if (fclose(f) != 0) bien = 0;
                if (!bien) remove(r2);
            }
            if (bien) {
                fotos++;
                pon_aviso("Foto guardada en Imágenes: «%s»%s", strrchr(r2, '/') + 1, "");
            } else
                pon_aviso("La foto no se ha podido guardar%s%s", "", " (¿disco lleno?)");
        }
        if (graba_pedido == 1 && !grabando) {
            if (ruta_nueva(video_ruta, sizeof video_ruta, "Vídeos", "Vídeo", "avi") == 0 && avi_empieza(&video, video_ruta, (u32)an, (u32)al) == 0) {
                grabando = 1;
                graba_t0 = ns();
                graba_tramas = 0;
            } else
                pon_aviso("No se puede grabar%s%s", "", ": no se ha podido crear el archivo en Vídeos");
        }
        if (graba_pedido == 2) para_video("");
        graba_pedido = 0;
        if (grabando && jn) {
            int r3 = avi_trama(&video, j, jn);
            if (r3 == 0) graba_tramas++;
            else para_video(r3 == -2 ? " (ha llegado a lo más que cabe en un vídeo: 1,9 GB)" : " (no se podía seguir escribiendo)");
        }
        /* y para la ventana: la trama, como ha llegado */
        if (t.reserva > ult_cabe) {
            u8 *x = realloc(ult, t.reserva + 4096);
            if (x) { ult = x; ult_cabe = t.reserva + 4096; }
        }
        if (t.reserva <= ult_cabe) {
            memcpy(ult, d, t.reserva);
            ult_n = t.reserva; ult_formato = t.formato; ult_an = t.ancho; ult_al = t.alto;
            img_num++;
        }
    }
    para_video("");
    pthread_mutex_unlock(&mx);
    if (fd >= 0) { cam_pide(fd, CO_APAGAR, 0, 0, 0, NULL, 0, NULL); close(fd); }
    free(d); free(jpg);
    pthread_mutex_lock(&mx);
    hilo_acabado = 1;
    pthread_mutex_unlock(&mx);
    return NULL;
}

/* ============================================================ pintar */
static void zona(int x, int y, int an, int al, int que)
{
    if (nz < 8) { zs[nz].x = x; zs[nz].y = y; zs[nz].an = an; zs[nz].al = al; zs[nz].que = que; nz++; }
}

static int zona_en(int x, int y)
{
    for (int i = nz - 1; i >= 0; i--)
        if (x >= zs[i].x && x < zs[i].x + zs[i].an && y >= zs[i].y && y < zs[i].y + zs[i].al) return zs[i].que;
    return Z_NADA;
}

static int txt(int x, int y, const char *t, u32 c, int px, int negrita) { return lz_texto(&L, negrita ? cara_b : cara_n, px * 4, 0, x, y, t, c); }
static int ancho(const char *t, int px, int negrita) { return lz_ancho(negrita ? cara_b : cara_n, px * 4, 0, t); }

static int boton(int x, int y, const char *t, int que, int apagado, int principal)
{
    int an = ancho(t, U, principal) + 2 * U, al = U * 2 + U / 2;
    u32 fondo = principal && !apagado ? ui_t->principal : ui_t->boton;
    u32 tinta = principal && !apagado ? ui_t->sobre_acento : apagado ? ui_t->tinta_gris : ui_t->tinta;

    lz_redondeado(&L, x, y, an, al, U / 3, fondo);
    lz_marco_redondeado(&L, x, y, an, al, U / 3, apagado ? ui_t->raya : principal ? ui_t->principal_borde : ui_t->raya_fuerte);
    if (foco == que && !apagado) {
        lz_marco_grueso(&L, x - 3, y - 3, an + 6, al + 6, 2, ui_t->acento);
        lz_raya_h(&L, x + U, y + al - U / 2, an - 2 * U, tinta);
    }
    txt(x + U, y + al / 2 + U * 2 / 5, t, tinta, U, principal);
    if (!apagado) zona(x, y, an, al, que);
    return an;
}

/* el aviso de que está encendida: la bola llena y la palabra, en una pastilla con borde grueso (apagada: la bola hueca) */
static void indicador(int x1, int y, int encendida)
{
    const char *t = encendida ? "Cámara encendida" : "Cámara apagada";
    int al = U * 2, r = U / 2, an = ancho(t, U, encendida) + U * 3, x = x1 - an;

    if (encendida) {
        lz_redondeado(&L, x, y, an, al, al / 2, ui_t->fondo2);
        lz_marco_grueso(&L, x, y, an, al, 2, ui_t->tinta);
        lz_circulo(&L, (x + U + r / 2) * 16, (y + al / 2) * 16, r * 16, 0xD32F2F);
        lz_circulo(&L, (x + U + r / 2) * 16, (y + al / 2) * 16, r * 6, 0xFFFFFF);
    } else {
        lz_marco_redondeado(&L, x, y, an, al, al / 2, ui_t->raya);
        lz_circulo(&L, (x + U + r / 2) * 16, (y + al / 2) * 16, r * 16, ui_t->tinta_gris);
        lz_circulo(&L, (x + U + r / 2) * 16, (y + al / 2) * 16, (r - 2) * 16, ui_t->fondo);
    }
    txt(x + U * 2 + r / 2, y + al / 2 + U * 2 / 5, t, encendida ? ui_t->tinta : ui_t->tinta_gris, U, encendida);
}

static void centrado(int x, int y, int an, const char *t, u32 c, int px, int negrita)
{
    txt(x + (an - ancho(t, px, negrita)) / 2, y, t, c, px, negrita);
}

/* (la ventana) la última trama, descomprimida: se copia con el cerrojo y se descomprime sin él */
static void descomprime(void)
{
    static u8 *c;
    static u32 c_cabe;
    u32 n, formato, an, al, num;

    pthread_mutex_lock(&mx);
    num = img_num; n = ult_n; formato = ult_formato; an = ult_an; al = ult_al;
    if (num == img_de || !n) { pthread_mutex_unlock(&mx); return; }
    if (n > c_cabe) {
        u8 *x = realloc(c, n + 4096);
        if (x) { c = x; c_cabe = n + 4096; }
    }
    if (n > c_cabe) { pthread_mutex_unlock(&mx); return; }
    memcpy(c, ult, n);
    pthread_mutex_unlock(&mx);
    img_de = num;
    u32 *px = NULL;
    int w = 0, h = 0;
    if (formato == CF_MJPEG) {
        int k;
        u8 *rgb = stbi_load_from_memory(c, (int)n, &w, &h, &k, 3);
        if (rgb && w > 0 && h > 0 && w <= 8192 && h <= 8192 && (px = malloc((size_t)w * h * 4)))
            for (int i = 0; i < w * h; i++) px[i] = (u32)rgb[3 * i] << 16 | (u32)rgb[3 * i + 1] << 8 | rgb[3 * i + 2];
        stbi_image_free(rgb);
    } else if (formato == CF_YUY2 && (u64)an * al * 2 <= n && (px = malloc((size_t)an * al * 4))) {
        cam_yuy2_a_rgb(c, an, al, px, an);
        w = (int)an; h = (int)al;
    }
    if (!px) return;                        /* (una que no se deja descomprimir: se queda la de antes) */
    free(img);
    img = px; img_an = w; img_al = h;
}

static void pinta(void)
{
    char t[320], dicho_ahora[400];
    int x, y, ix, iy, ian, ial, e, gr, an_i, al_i;
    u32 num, seg = 0;

    descomprime();
    pthread_mutex_lock(&mx);
    e = estado; gr = grabando; num = img_num;
    if (gr) seg = (u32)((ns() - graba_t0) / 1000000000ull);
    nz = 0;
    lz_rect(&L, 0, 0, AN, AL, ui_t->fondo);
    txt(U, U * 2 + U / 2, "Cámara", ui_t->tinta, U * 3 / 2, 1);
    if (nombre_cam[0]) txt(U * 8, U * 2 + U / 2, nombre_cam, ui_t->tinta_gris, U, 0);
    indicador(AN - U, U - U / 4, e == E_ENCENDIDA);
    /* la imagen */
    ix = U; iy = U * 4; ian = AN - 2 * U; ial = AL - iy - U * 7;
    lz_rect(&L, ix, iy, ian, ial, 0x101010);
    lz_marco(&L, ix - 1, iy - 1, ian + 2, ial + 2, ui_t->raya_fuerte);
    if (e == E_ENCENDIDA && img && img_an > 0 && img_al > 0) {
        an_i = ian; al_i = (int)((long long)ian * img_al / img_an);
        if (al_i > ial) { al_i = ial; an_i = (int)((long long)ial * img_an / img_al); }
        lz_imagen(&L, img, img_an, img_al, ix + (ian - an_i) / 2, iy + (ial - al_i) / 2, an_i, al_i, 0);
        if (gr) {
            snprintf(t, sizeof t, "Grabando %u:%02u", seg / 60, seg % 60);
            int w = ancho(t, U, 1) + U * 3;
            lz_rect_a(&L, ix + U / 2, iy + U / 2, w, U * 2, 0x000000, 170);
            lz_marco(&L, ix + U / 2, iy + U / 2, w, U * 2, 0xFFFFFF);
            lz_circulo(&L, (ix + U / 2 + U) * 16, (iy + U / 2 + U) * 16, U * 8, 0xFF5252);
            txt(ix + U / 2 + U * 2, iy + U / 2 + U + U * 2 / 5, t, 0xFFFFFF, U, 1);
        }
    } else {
        const char *a = "La cámara está apagada.", *b = "Pulse «Encender la cámara» para verse.";
        if (e == E_PIDIENDO) { a = "Esperando el permiso para usar la cámara..."; b = "Conteste a la pregunta que hace el sistema."; }
        else if (e == E_FALLO) { a = fallo; b = "Pulse «Encender la cámara» para probar otra vez."; }
        else if (e == E_ENCENDIDA) { a = "Encendida: esperando la imagen..."; b = ""; }
        centrado(ix, iy + ial / 2 - U, ian, a, 0xFFFFFF, U * 5 / 4, 1);
        centrado(ix, iy + ial / 2 + U, ian, b, 0xD0D0D0, U, 0);
    }
    /* los botones */
    y = iy + ial + U;
    x = U;
    x += boton(x, y, e == E_ENCENDIDA ? "Apagar la cámara" : "Encender la cámara", Z_ENCENDER, e == E_PIDIENDO, e != E_ENCENDIDA) + U;
    x += boton(x, y, "Hacer una foto (Espacio)", Z_FOTO, e != E_ENCENDIDA || !num, e == E_ENCENDIDA) + U;
    boton(x, y, gr ? "Parar de grabar (G)" : "Grabar vídeo (G)", Z_GRABAR, e != E_ENCENDIDA || !num, 0);
    /* lo último que ha pasado */
    if (aviso[0]) txt(U, y + U * 4 + U / 2, aviso, ui_t->tinta, U, 0);
    else txt(U, y + U * 4 + U / 2, "Las fotos se guardan en Imágenes y los vídeos en Vídeos.", ui_t->tinta_gris, U, 0);
    snprintf(dicho_ahora, sizeof dicho_ahora, "camara: pinta: %s%s; %s; %s", e == E_ENCENDIDA ? "ENCENDIDA" : e == E_PIDIENDO ? "pidiendo permiso" : e == E_FALLO ? "fallo: " : "apagada",
             e == E_FALLO ? fallo : "", num ? "con imagen" : "sin imagen", gr ? "grabando" : aviso[0] ? aviso : "sin avisos");
    pthread_mutex_unlock(&mx);
    so_mapa(v, 0, 0, AN, AL, L.p, L.paso);
    if (capturas) {
        static char dicho[400];
        if (strcmp(dicho, dicho_ahora)) {
            snprintf(dicho, sizeof dicho, "%s", dicho_ahora);
            dice("%s", dicho);
        }
    }
}

static void elige_tema(const char *args)
{
    const char *t = getenv("OFI_TEMA");
    int oscuro = 0;
    char r[300], l[80];
    FILE *a;

    if (getenv("HOME")) {
        snprintf(r, sizeof r, "%s/.config/oficina/ajustes.txt", getenv("HOME"));
        a = fopen(r, "r");
        while (a && fgets(l, sizeof l, a))
            if (!strncmp(l, "tema=oscuro", 11)) oscuro = 1;
        if (a) fclose(a);
    }
    if (t && !strcmp(t, "oscuro")) oscuro = 1;
    if (t && !strcmp(t, "claro")) oscuro = 0;
    if (strstr(args, "--oscuro")) oscuro = 1;
    if (strstr(args, "--claro")) oscuro = 0;
    ui_tema_pon(oscuro ? TEMA_HOY_OSCURO : TEMA_HOY_CLARO);
}

static void haz(int que)
{
    pthread_mutex_lock(&mx);
    if (que == Z_ENCENDER && estado != E_PIDIENDO) {
        quiere = estado == E_ENCENDIDA ? Q_APAGAR : Q_ENCENDER;
        if (quiere == Q_ENCENDER) aviso[0] = 0;
    } else if (que == Z_FOTO && estado == E_ENCENDIDA && img_num)
        foto_pedida = 1;
    else if (que == Z_GRABAR && estado == E_ENCENDIDA && img_num)
        graba_pedido = grabando ? 2 : 1;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mx);
    if (capturas && que != Z_ENCENDER) {
        /* (las pruebas, con su guion: el reloj de mentira no deja pasar el tiempo de verdad) hasta que la foto
         * esté hecha, o el vídeo lleve 8 imágenes, o esté cerrado: 5 s lo más */
        u32 av;
        pthread_mutex_lock(&mx);
        av = aviso_num;
        pthread_mutex_unlock(&mx);
        for (int i = 0; i < 500; i++) {
            pthread_mutex_lock(&mx);
            int ya = aviso_num != av - (que == Z_FOTO ? 0 : 0) && !foto_pedida && !graba_pedido;
            if (que == Z_GRABAR && grabando) ya = graba_tramas >= 8;
            if (que == Z_FOTO && foto_pedida) ya = 0;
            if (que == Z_FOTO && !foto_pedida) ya = 1;
            if (estado != E_ENCENDIDA) ya = 1;
            pthread_mutex_unlock(&mx);
            if (ya) break;
            usleep(10000);
        }
    }
}

int ofi_principal(const char *args)
{
    so_suceso s;
    pthread_t h;
    pthread_attr_t at;
    int pan, pal, espera = 0;
    u32 visto_num = 0, visto_aviso = 0, visto_seg = 0;
    int visto_estado = -1, visto_gr = -1;
    const char *p;

    capturas = strstr(args, "--dice") != NULL || getenv("CAM_DICE") != NULL;
    if ((p = strstr(args, "--espera="))) espera = atoi(p + 9);
    pide_crudo = strstr(args, "--crudo") != NULL;
    elige_tema(args);
    letras_inicia();
    so_pantalla_entera(&pan, &pal);
    U = ui_letra_para(pan, pal);
    lz_ui_tamano(U);
    cara_n = letra_cara(FAM_SANS, 0, 0, NULL);
    cara_b = letra_cara(FAM_SANS, 1, 0, NULL);
    AN = U * 54; AL = U * 46;
    so_pantalla(&pan, &pal);
    if (AN > pan) AN = pan;
    if (AL > pal - 8) AL = pal - 8;
    if (!lz_nuevo(&L, AN, AL)) return 1;
    v = so_ventana("Cámara", AN, AL);
    if (!v) return 1;
    so_centra(v);
    if (!strstr(args, "--apagada")) quiere = Q_ENCENDER;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&at, 1 << 20);
    if (pthread_create(&h, &at, hilo_camara, NULL) != 0) return 1;
    pinta();
    dice("camara: abierta (%dx%d, letra %d, tema %s)", AN, AL, U, ui_t->oscuro ? "oscuro" : "claro");
    if (espera > 0) {
        /* (las pruebas) hasta tener esas imágenes, o que no se pueda: 20 s lo más */
        for (int i = 0; i < 2000; i++) {
            pthread_mutex_lock(&mx);
            int ya = img_num >= (u32)espera || estado == E_FALLO;
            pthread_mutex_unlock(&mx);
            if (ya) break;
            usleep(10000);
        }
        pinta();
    }
    for (;;) {
        int hay = so_lee_suceso_plazo(v, &s, 15), cambia = 0, e, gr;
        u32 num, av, seg = 0;

        pthread_mutex_lock(&mx);
        e = estado; gr = grabando; num = img_num; av = aviso_num;
        if (gr) seg = (u32)((ns() - graba_t0) / 1000000000ull);
        pthread_mutex_unlock(&mx);
        if (e != visto_estado || gr != visto_gr || num != visto_num || av != visto_aviso || seg != visto_seg) cambia = 1;
        visto_estado = e; visto_gr = gr; visto_num = num; visto_aviso = av; visto_seg = seg;
        if (hay) {
            cambia = 1;
            if (s.clase == SO_CERRAR) break;
            if (s.clase == SO_TAMANO && s.x > U * 20 && s.y > U * 20) {
                lienzo n;
                if (lz_nuevo(&n, s.x, s.y)) { lz_suelta(&L); L = n; AN = s.x; AL = s.y; }
            }
            if (s.clase == SO_BAJA && (s.botones & SO_BOTON_IZQ)) {
                int q = zona_en(s.x, s.y);
                if (q != Z_NADA) { foco = q; haz(q); }
            }
            if (s.clase == SO_TECLA) {
                u32 k = s.tecla;
                if (k == SO_ESC) break;
                if (k == ' ') haz(Z_FOTO);
                else if (k == 'g' || k == 'G') haz(Z_GRABAR);
                else if (k == 'e' || k == 'E') haz(Z_ENCENDER);
                else if (k == SO_TAB) foco = foco == Z_GRABAR ? Z_ENCENDER : foco + 1;
                else if (k == SO_INTRO) haz(foco);
            }
        }
        if (cambia) pinta();
    }
    pthread_mutex_lock(&mx);
    quiere = Q_SALIR;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mx);
    /* el hilo acaba enseguida (y cierra el vídeo a medias); si está esperando el permiso, no se le espera:
     * al acabar el programa, el servicio y el núcleo la dan por no pedida */
    for (int i = 0; i < 200; i++) {
        pthread_mutex_lock(&mx);
        int ya = hilo_acabado;
        pthread_mutex_unlock(&mx);
        if (ya) break;
        usleep(10000);
    }
    so_cierra_ventana(v);
    dice("camara: cerrada (%u fotos, %u vídeos)", fotos, videos);
    return 0;
}
