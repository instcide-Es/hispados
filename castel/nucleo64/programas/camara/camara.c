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
 *   - «Apagar la cámara» (A) / «Encender la cámara» (Intro);
 *   - «Espejo: sí» / «Espejo: no» (E): la imagen de la ventana, volteada de
 *     izquierda a derecha, como un espejo (lo de serie, como en todos los
 *     sistemas: si uno se echa a su derecha, se ve a la derecha). Es solo lo
 *     que se ve: la foto y el vídeo se guardan sin voltear, como le ven a uno
 *     los demás (como Windows y Android), y lo dice abajo. Lo elegido se
 *     guarda, como lo de la poca luz, en CASA/.config/camara.txt.
 * Nada se distingue solo por el color: cada estado lleva su forma y su
 * palabra. Esc cierra. Opciones (las pruebas): «--dice» cuenta lo que hace;
 * «--espera=N» espera a tener N imágenes antes de atender; «--oscuro» y
 * «--claro»; «--apagada», sin encender al abrir; «--crudo» pide a la
 * cámara el vídeo sin comprimir (YUY2) en vez de MJPEG.
 *
 * Tres hilos, para que nada espere a nada:
 *   - el de la cámara recoge las tramas (pedir permiso puede tardar lo que
 *     tarde el usuario en contestar) y las reparte: la última, para la
 *     ventana; las de la foto y el vídeo, a una cola;
 *   - el que guarda saca de esa cola y escribe en el disco (la foto, el
 *     vídeo). Escribir puede ser lento (una memoria USB tarda a ratos
 *     segundos en contestar): mientras, las imágenes esperan en la cola
 *     (hasta COLA_TOPE octetos; si ni así da abasto, se dejan sin guardar
 *     las que no caben y se dice al acabar), y ni la cámara ni la ventana
 *     se enteran. En la prueba de verdad del ASUS GL553VD (Camara-1) se
 *     escribía desde el hilo de la cámara y con el cerrojo de la ventana
 *     tomado: el vídeo perdía más de la mitad de las imágenes y la ventana
 *     se quedaba parada cada vez que la memoria tardaba;
 *   - la ventana pinta (descomprimir para verlas lo hace ella, a lo que dé
 *     el equipo: en uno lento se verán menos imágenes por segundo, pero el
 *     vídeo se graba con todas) y atiende.
 * El vídeo va a 30 casillas por segundo: cada imagen, en la casilla de su
 * momento (avi.h); si la cámara da menos (con poca luz muchas bajan a 7 o
 * 15 por segundo para dar más luz a cada una), las casillas de en medio
 * van vacías y el vídeo dura lo que duró. */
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
static int grabando;                    /* se está grabando (lo que llega va a la cola) */
static int guardando;                   /* vídeos parados que aún se están acabando de escribir */
static u64 graba_t0;
static u32 graba_tramas;                /* las ya escritas del vídeo de ahora */
static u32 graba_perdidas;              /* las que no han cabido en la cola */
static char aviso[300];                 /* lo último que ha pasado (la foto guardada...) */
static u32 aviso_num;
static u64 aviso_ns;                    /* cuándo */
static u32 ritmo_real;                  /* décimas de imagen por segundo que da la cámara de verdad (0: aún no se sabe) */
static u32 ritmo_pedido;                /* las que dijo que daría */
static int luz_hay, luz_clara;          /* con poca luz: ¿se puede elegir?; 1: más clara (y más lenta), 0: más fluida */
static int luz_pedida = -1;             /* (la ventana pide cambiarlo: 0 o 1) */
static int espejo = 1;                  /* (solo de la ventana) la imagen se ve como en un espejo */
static int img_volteada;                /* (solo de la ventana) img ya está volteada */

/* la cola de lo que hay que guardar (con mx) */
enum { P_FOTO, P_EMPIEZA, P_TRAMA, P_PARA };
struct pieza {
    struct pieza *sig;
    int clase;
    u32 n, formato, an, al;
    u64 t;                              /* cuándo llegó la imagen (o cuándo se paró) */
    char por[100];                      /* (P_PARA) por qué */
    u8 d[];
};
#define COLA_TOPE (96u << 20)
static struct pieza *cola_1, *cola_n;
static u64 cola_oct;
static pthread_cond_t cv_cola = PTHREAD_COND_INITIALIZER;
static int cola_fin, guarda_acabado;
static char nombre_cam[48];
static u32 fotos, videos;
static int pide_crudo;                  /* «--crudo»: sin comprimir */

/* ---- la ventana ---- */
static lienzo L;
static int v, U, AN, AL;
static int cara_n, cara_b;
static int capturas;
enum { Z_NADA, Z_ENCENDER, Z_FOTO, Z_GRABAR, Z_ESPEJO, Z_LUZ };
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
    /* (con mx) */
    snprintf(aviso, sizeof aviso, f, a, b);
    aviso_num++;
    aviso_ns = ns();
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

/* ============================================================ el hilo que guarda */
static struct avi video;
static char video_ruta[400];
static int hilo_acabado;
#define RITMO_VIDEO 30                  /* casillas por segundo del vídeo */

/* (con mx) a la cola: una imagen (o nada, d = NULL); 0 si no cabe */
static int a_la_cola(int clase, const u8 *d, u32 n, u32 formato, u32 an, u32 al, u64 t, const char *por)
{
    struct pieza *x;
    if (clase == P_TRAMA && cola_oct + n > COLA_TOPE) return 0;
    x = malloc(sizeof *x + n);
    if (!x) return 0;
    x->sig = NULL; x->clase = clase; x->n = n; x->formato = formato; x->an = an; x->al = al; x->t = t;
    snprintf(x->por, sizeof x->por, "%s", por ? por : "");
    if (n) memcpy(x->d, d, n);
    if (cola_n) cola_n->sig = x; else cola_1 = x;
    cola_n = x;
    cola_oct += n;
    pthread_cond_signal(&cv_cola);
    return 1;
}

/* (con mx) deja de grabar: lo que queda en la cola se acaba de escribir y el archivo se cierra (el hilo que guarda) */
static void para_video(const char *por)
{
    if (!grabando) return;
    grabando = 0;
    guardando++;
    a_la_cola(P_PARA, NULL, 0, 0, 0, 0, ns(), por);
    pon_aviso("Guardando el vídeo...%s%s", "", "");
}

/* el JPEG de una pieza: el suyo, o hecho de la cruda (en *hecho, de malloc); lo que mide, o 0 */
static u32 jpeg_de(const struct pieza *x, const u8 **j, u8 **hecho)
{
    *hecho = NULL;
    if (x->formato == CF_MJPEG) { *j = x->d; return x->n; }
    u32 *px = malloc((size_t)x->an * x->al * 4);
    u32 n = 0;
    if (px && (u64)x->an * x->al * 2 <= x->n) {
        cam_yuy2_a_rgb(x->d, x->an, x->al, px, x->an);
        n = a_jpeg(px, (int)x->an, (int)x->al, hecho);
    }
    free(px);
    *j = *hecho;
    return n;
}

static void *hilo_guarda(void *nada)
{
    int abierto = 0;                    /* hay un vídeo a medias */
    u64 t0 = 0;                         /* cuándo llegó su primera imagen */
    u64 casilla = 0;                    /* las que lleva (la siguiente libre) */
    u32 escritas = 0, perdidas = 0;
    (void)nada;

    pthread_mutex_lock(&mx);
    for (;;) {
        while (!cola_1 && !cola_fin) pthread_cond_wait(&cv_cola, &mx);
        if (!cola_1) break;
        struct pieza *x = cola_1;
        cola_1 = x->sig;
        if (!cola_1) cola_n = NULL;
        cola_oct -= x->n;
        if (x->clase == P_PARA) perdidas = graba_perdidas;
        pthread_mutex_unlock(&mx);
        /* (sin mx: escribir tarda lo que tarde el disco) */
        const u8 *j;
        u8 *hecho;
        if (x->clase == P_FOTO) {
            char r2[400];
            FILE *f = NULL;
            int bien = 0;
            u32 jn = jpeg_de(x, &j, &hecho);
            if (jn && ruta_nueva(r2, sizeof r2, "Imágenes", "Foto", "jpg") == 0 && (f = fopen(r2, "wb"))) {
                bien = fwrite(j, 1, jn, f) == jn;
                if (fclose(f) != 0) bien = 0;
                if (!bien) remove(r2);
            }
            free(hecho);
            pthread_mutex_lock(&mx);
            if (bien) {
                fotos++;
                pon_aviso("Foto guardada en Imágenes: «%s»%s", strrchr(r2, '/') + 1, "");
            } else
                pon_aviso("La foto no se ha podido guardar%s%s", "", " (¿disco lleno?)");
        } else if (x->clase == P_EMPIEZA) {
            abierto = ruta_nueva(video_ruta, sizeof video_ruta, "Vídeos", "Vídeo", "avi") == 0 && avi_empieza(&video, video_ruta, x->an, x->al, RITMO_VIDEO * 1000) == 0;
            t0 = x->t; casilla = 0; escritas = 0;
            pthread_mutex_lock(&mx);
            if (!abierto) {
                grabando = 0;
                pon_aviso("No se puede grabar%s%s", "", ": no se ha podido crear el archivo en Vídeos");
            }
        } else if (x->clase == P_TRAMA) {
            int r3 = 0;
            if (abierto) {
                u32 jn = jpeg_de(x, &j, &hecho);
                /* su casilla: la de su momento (las de en medio, vacías: sigue la de antes) */
                u64 c = x->t > t0 ? ((x->t - t0) * RITMO_VIDEO + 500000000ull) / 1000000000ull : 0;
                while (r3 == 0 && jn && casilla < c) { r3 = avi_trama(&video, NULL, 0); casilla++; }
                if (r3 == 0 && jn) { r3 = avi_trama(&video, j, jn); casilla++; escritas++; }
                free(hecho);
            }
            pthread_mutex_lock(&mx);
            if (abierto) graba_tramas = escritas;
            if (r3 != 0) {
                /* no se puede seguir: se cierra con lo que lleva (lo que quede en la cola de este vídeo se deja) */
                int r = avi_acaba(&video, 0);
                abierto = 0;
                grabando = 0;           /* (si ya se había parado, su P_PARA no tendrá nada que cerrar) */
                if (r == 0 && escritas) {
                    videos++;
                    pon_aviso("Vídeo guardado en Vídeos: «%s»%s", strrchr(video_ruta, '/') + 1,
                              r3 == -2 ? " (ha llegado a lo más que cabe en un vídeo: 1,9 GB)" : " (no se podía seguir escribiendo: ¿disco lleno?)");
                } else {
                    remove(video_ruta);
                    pon_aviso("El vídeo no se ha podido guardar%s%s", "", " (¿disco lleno?)");
                }
            }
        } else {                        /* P_PARA */
            int r = -1;
            if (abierto) {
                /* hasta el momento de parar: la última imagen sigue hasta entonces */
                u64 c = x->t > t0 ? ((x->t - t0) * RITMO_VIDEO + 500000000ull) / 1000000000ull : 0;
                int r3 = 0;
                while (r3 == 0 && escritas && casilla < c) { r3 = avi_trama(&video, NULL, 0); casilla++; }
                r = avi_acaba(&video, 0);
            }
            pthread_mutex_lock(&mx);
            if (guardando) guardando--;
            if (abierto) {
                char mas[160];
                if (perdidas) snprintf(mas, sizeof mas, "%s (%u imágenes sin guardar: el disco no daba para más)", x->por, perdidas);
                else snprintf(mas, sizeof mas, "%s", x->por);
                if (r == 0 && escritas) {
                    videos++;
                    pon_aviso("Vídeo guardado en Vídeos: «%s»%s", strrchr(video_ruta, '/') + 1, mas);
                } else {
                    remove(video_ruta);
                    pon_aviso("El vídeo no se ha podido guardar%s%s", x->por, r ? " (¿disco lleno?)" : "");
                }
                if (capturas) dice("camara: vídeo cerrado: %u imágenes en %u casillas de 1/%d s; %u que no cupieron en la cola", escritas, (unsigned)casilla, RITMO_VIDEO, perdidas);
            }
            abierto = 0;
        }
        free(x);
    }
    guarda_acabado = 1;
    pthread_mutex_unlock(&mx);
    return NULL;
}

/* ============================================================ el hilo de la cámara */
/* lo que el usuario ha elegido (se guarda: no hay que decírselo cada vez), en CASA/.config/camara.txt, una
 * línea por cosa: «poca_luz=clara» o «poca_luz=fluida» (si no hay, lo que traiga la cámara) y «espejo=si» o
 * «espejo=no» (si no hay, sí). Lo escriben dos hilos (la luz, el de la cámara; el espejo, la ventana): con su
 * cerrojo, y siempre las dos cosas */
static pthread_mutex_t mx_ajustes = PTHREAD_MUTEX_INITIALIZER;
static int luz_elegida = -2;            /* 1 más clara, 0 más fluida, -1 nada elegido, -2 sin leer */
static int espejo_elegido = 1;
static void ajustes_ruta(char *r, size_t cabe)
{
    const char *casa = getenv("HOME");
    snprintf(r, cabe, "%s/.config/camara.txt", casa && casa[0] ? casa : "/casa");
}
static void ajustes_lee(void)
{
    /* (con mx_ajustes) */
    if (luz_elegida == -2) {
        char r[300], l[80];
        FILE *f;
        luz_elegida = -1;
        ajustes_ruta(r, sizeof r);
        f = fopen(r, "r");
        while (f && fgets(l, sizeof l, f)) {
            if (!strncmp(l, "poca_luz=fluida", 15)) luz_elegida = 0;
            if (!strncmp(l, "poca_luz=clara", 14)) luz_elegida = 1;
            if (!strncmp(l, "espejo=no", 9)) espejo_elegido = 0;
            if (!strncmp(l, "espejo=si", 9)) espejo_elegido = 1;
        }
        if (f) fclose(f);
    }
}
static void ajustes_escribe(void)
{
    /* (con mx_ajustes) */
    char r[300], c[300];
    const char *casa = getenv("HOME");
    FILE *f;
    snprintf(c, sizeof c, "%s/.config", casa && casa[0] ? casa : "/casa");
    mkdir(c, 0755);
    ajustes_ruta(r, sizeof r);
    f = fopen(r, "w");
    if (!f) return;
    if (luz_elegida >= 0) fprintf(f, "poca_luz=%s\n", luz_elegida ? "clara" : "fluida");
    fprintf(f, "espejo=%s\n", espejo_elegido ? "si" : "no");
    fclose(f);
}
static int luz_guardada(void)
{
    pthread_mutex_lock(&mx_ajustes);
    ajustes_lee();
    int r = luz_elegida;
    pthread_mutex_unlock(&mx_ajustes);
    return r;
}
static void luz_guarda(int clara)
{
    pthread_mutex_lock(&mx_ajustes);
    ajustes_lee();
    luz_elegida = clara;
    ajustes_escribe();
    pthread_mutex_unlock(&mx_ajustes);
}
static int espejo_guardado(void)
{
    pthread_mutex_lock(&mx_ajustes);
    ajustes_lee();
    int r = espejo_elegido;
    pthread_mutex_unlock(&mx_ajustes);
    return r;
}
static void espejo_guarda(int si)
{
    pthread_mutex_lock(&mx_ajustes);
    ajustes_lee();
    espejo_elegido = si;
    ajustes_escribe();
    pthread_mutex_unlock(&mx_ajustes);
}

/* con poca luz: pregunta (2) o pone (0 más fluida, 1 más clara); lo que queda, o -1 si la cámara no deja elegir */
static int poca_luz(int fd, int que)
{
    u32 v = 0, l = 0;
    if (cam_pide(fd, CO_POCA_LUZ, (u32)que, 0, 0, &v, sizeof v, &l) != CE_BIEN || l != sizeof v) return -1;
    return v ? 1 : 0;
}

static void *hilo_camara(void *nada)
{
    u8 *d = NULL;
    u32 cabe = 0, vista = 0;
    int fd = -1;
    u64 cuenta_t0 = 0;                  /* para medir las que da de verdad: desde cuándo */
    u32 cuenta_n = 0;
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
            int luz = -1;
            if (r == CE_BIEN) {
                /* con poca luz: lo que el usuario eligió la otra vez (si eligió); si no, lo que traiga la cámara */
                luz = poca_luz(fd, 2);
                if (luz >= 0 && luz_guardada() >= 0 && luz_guardada() != luz) luz = poca_luz(fd, luz_guardada());
            }
            pthread_mutex_lock(&mx);
            if (r == CE_BIEN) {
                estado = E_ENCENDIDA;
                vista = 0;
                ritmo_pedido = en.por_segundo; ritmo_real = 0;
                luz_hay = luz >= 0; luz_clara = luz == 1;
                cuenta_t0 = 0; cuenta_n = 0;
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
        int luz_q = luz_pedida;
        luz_pedida = -1;
        pthread_mutex_unlock(&mx);
        if (luz_q >= 0) {
            int luz = poca_luz(fd, luz_q);
            if (luz >= 0) luz_guarda(luz);
            pthread_mutex_lock(&mx);
            if (luz >= 0) { luz_clara = luz; cuenta_t0 = 0; cuenta_n = 0; ritmo_real = 0; }
            pthread_mutex_unlock(&mx);
        }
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
        /* las que da de verdad (cada 2 s) */
        if (!cuenta_t0) { cuenta_t0 = t.ns; cuenta_n = 0; }
        else {
            cuenta_n++;
            if (t.ns - cuenta_t0 >= 2000000000ull) {
                ritmo_real = (u32)((u64)cuenta_n * 10000000000ull / (t.ns - cuenta_t0));
                cuenta_t0 = t.ns; cuenta_n = 0;
            }
        }
        /* la foto y el vídeo: a la cola (el que guarda escribe el JPEG de la cámara tal cual; de una cruda, lo hace) */
        if (foto_pedida) {
            foto_pedida = 0;
            if (!a_la_cola(P_FOTO, d, t.reserva, t.formato, t.ancho, t.alto, t.ns, NULL)) pon_aviso("La foto no se ha podido guardar%s%s", "", " (falta memoria)");
        }
        if (graba_pedido == 1 && !grabando) {
            if (a_la_cola(P_EMPIEZA, NULL, 0, t.formato, t.ancho, t.alto, t.ns, NULL)) {
                grabando = 1;
                graba_t0 = ns();
                graba_tramas = 0;
                graba_perdidas = 0;
            }
        }
        if (graba_pedido == 2) para_video("");
        graba_pedido = 0;
        if (grabando && !a_la_cola(P_TRAMA, d, t.reserva, t.formato, t.ancho, t.alto, t.ns, NULL)) graba_perdidas++;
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
    free(d);
    pthread_mutex_lock(&mx);
    hilo_acabado = 1;
    cola_fin = 1;                       /* (el que guarda acaba lo que le quede, y fuera) */
    pthread_cond_broadcast(&cv_cola);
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
    img_volteada = 0;
}

/* (la ventana) img, como se tiene que ver: volteada de izquierda a derecha si va en espejo (se voltea la que hay,
 * una vez: en la ventana, no en el hilo de la cámara, y nunca lo que se guarda) */
static void voltea_si_toca(void)
{
    if (!img || img_volteada == espejo) return;
    for (int y = 0; y < img_al; y++) {
        u32 *a = img + (size_t)y * img_an, *b = a + img_an - 1;
        while (a < b) { u32 t = *a; *a++ = *b; *b-- = t; }
    }
    img_volteada = espejo;
}

static void pinta(void)
{
    char t[320], dicho_ahora[400];
    int x, y, ix, iy, ian, ial, e, gr, an_i, al_i, lenta;
    u32 num, seg = 0;

    /* lo que se comparte con los otros hilos, copiado de una vez: mientras se pinta (que tarda: ajustar la imagen
     * a la ventana) el cerrojo está suelto y la cámara sigue recogiendo. Con él tomado todo el pintado, en un equipo
     * lento la cámara perdía las tramas que llegaban mientras */
    char aviso_c[sizeof aviso], fallo_c[sizeof fallo], nombre_c[sizeof nombre_cam];
    int guardando_c, luz_hay_c, luz_clara_c, aviso_vivo;
    u32 ritmo_real_c, ritmo_pedido_c;

    descomprime();
    voltea_si_toca();
    pthread_mutex_lock(&mx);
    e = estado; gr = grabando; num = img_num;
    if (gr) seg = (u32)((ns() - graba_t0) / 1000000000ull);
    memcpy(aviso_c, aviso, sizeof aviso_c); memcpy(fallo_c, fallo, sizeof fallo_c); memcpy(nombre_c, nombre_cam, sizeof nombre_c);
    guardando_c = guardando; luz_hay_c = luz_hay; luz_clara_c = luz_clara; ritmo_real_c = ritmo_real; ritmo_pedido_c = ritmo_pedido;
    aviso_vivo = aviso[0] && (guardando || ns() - aviso_ns < 12000000000ull);
    pthread_mutex_unlock(&mx);
    nz = 0;
    lz_rect(&L, 0, 0, AN, AL, ui_t->fondo);
    txt(U, U * 2 + U / 2, "Cámara", ui_t->tinta, U * 3 / 2, 1);
    /* la cámara, y las imágenes por segundo que da de verdad */
    lenta = e == E_ENCENDIDA && ritmo_real_c && ritmo_pedido_c && ritmo_real_c < ritmo_pedido_c * 7;      /* (menos del 70 % de lo que dijo) */
    if (nombre_c[0]) {
        if (e == E_ENCENDIDA && ritmo_real_c) snprintf(t, sizeof t, "%s · %d × %d · %u por segundo", nombre_c, img_an, img_al, (ritmo_real_c + 5) / 10);
        else snprintf(t, sizeof t, "%s", nombre_c);
        txt(U * 8, U * 2 + U / 2, t, ui_t->tinta_gris, U, 0);
    }
    indicador(AN - U, U - U / 4, e == E_ENCENDIDA);
    /* la imagen */
    ix = U; iy = U * 4; ian = AN - 2 * U; ial = AL - iy - U * 10 - U / 2;
    lz_rect(&L, ix, iy, ian, ial, 0x101010);
    lz_marco(&L, ix - 1, iy - 1, ian + 2, ial + 2, ui_t->raya_fuerte);
    if (e == E_ENCENDIDA && img && img_an > 0 && img_al > 0) {
        an_i = ian; al_i = (int)((long long)ian * img_al / img_an);
        if (al_i > ial) { al_i = ial; an_i = (int)((long long)ial * img_an / img_al); }
        lz_imagen(&L, img, img_an, img_al, ix + (ian - an_i) / 2, iy + (ial - al_i) / 2, an_i, al_i, 0);
        if (capturas) {
            /* (las pruebas: dónde está la imagen en la ventana, para mirar si va volteada) */
            static int dicha[4];
            int r[4] = { ix + (ian - an_i) / 2, iy + (ial - al_i) / 2, an_i, al_i };
            if (memcmp(r, dicha, sizeof r)) { memcpy(dicha, r, sizeof r); dice("camara: la imagen, en %d %d %d %d", r[0], r[1], r[2], r[3]); }
        }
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
        else if (e == E_FALLO) { a = fallo_c; b = "Pulse «Encender la cámara» para probar otra vez."; }
        else if (e == E_ENCENDIDA) { a = "Encendida: esperando la imagen..."; b = ""; }
        centrado(ix, iy + ial / 2 - U, ian, a, 0xFFFFFF, U * 5 / 4, 1);
        centrado(ix, iy + ial / 2 + U, ian, b, 0xD0D0D0, U, 0);
    }
    /* los botones */
    y = iy + ial + U;
    x = U;
    x += boton(x, y, e == E_ENCENDIDA ? "Apagar la cámara (A)" : "Encender la cámara (Intro)", Z_ENCENDER, e == E_PIDIENDO, e != E_ENCENDIDA) + U;
    x += boton(x, y, "Hacer una foto (Espacio)", Z_FOTO, e != E_ENCENDIDA || !num, e == E_ENCENDIDA) + U;
    boton(x, y, gr ? "Parar de grabar (G)" : "Grabar vídeo (G)", Z_GRABAR, e != E_ENCENDIDA || !num, 0);
    /* la segunda fila: cómo se ve. El espejo dice cómo está (con la palabra); lo de la poca luz (si la cámara deja
     * elegir), lo que hará */
    y += U * 3 + U / 2;
    x = U;
    x += boton(x, y, espejo ? "Espejo: sí (E)" : "Espejo: no (E)", Z_ESPEJO, 0, 0) + U;
    if (e == E_ENCENDIDA && luz_hay_c) boton(x, y, luz_clara_c ? "Más fluida (L)" : "Más clara (L)", Z_LUZ, 0, 0);
    /* lo último que ha pasado (un rato; «Guardando el vídeo», mientras dure); si no, lo que conviene saber */
    if (aviso_vivo) txt(U, y + U * 4 + U / 2, aviso_c, ui_t->tinta, U, 0);
    else if (lenta && luz_hay_c && luz_clara_c)
        txt(U, y + U * 4 + U / 2, "Hay poca luz y la cámara va despacio. Con «Más fluida» (L) irá deprisa, algo más oscura.", ui_t->tinta, U, 0);
    else if (lenta)
        txt(U, y + U * 4 + U / 2, "Hay poca luz y la cámara da menos imágenes por segundo. Con más luz irá mejor.", ui_t->tinta, U, 0);
    else if (espejo)
        txt(U, y + U * 4 + U / 2, "Aquí se ve como en un espejo. Las fotos y los vídeos se guardan como le ven los demás.", ui_t->tinta_gris, U, 0);
    else txt(U, y + U * 4 + U / 2, "Las fotos se guardan en Imágenes y los vídeos en Vídeos.", ui_t->tinta_gris, U, 0);
    snprintf(dicho_ahora, sizeof dicho_ahora, "camara: pinta: %s%s; %s; %s", e == E_ENCENDIDA ? "ENCENDIDA" : e == E_PIDIENDO ? "pidiendo permiso" : e == E_FALLO ? "fallo: " : "apagada",
             e == E_FALLO ? fallo_c : "", num ? "con imagen" : "sin imagen", gr ? "grabando" : aviso_c[0] ? aviso_c : "sin avisos");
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
    else if (que == Z_LUZ && estado == E_ENCENDIDA && luz_hay)
        luz_pedida = !luz_clara;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mx);
    if (que == Z_ESPEJO) {
        /* (solo la ventana: ni la cámara ni lo que se guarda se enteran) */
        espejo = !espejo;
        espejo_guarda(espejo);
        if (capturas) dice("camara: espejo: %s", espejo ? "sí" : "no");
        return;
    }
    if (capturas && que != Z_ENCENDER && que != Z_LUZ) {
        /* (las pruebas, con su guion: el reloj de mentira no deja pasar el tiempo de verdad) hasta que la foto
         * esté hecha, o el vídeo lleve 8 imágenes, o esté cerrado: 5 s lo más */
        u32 av;
        pthread_mutex_lock(&mx);
        av = aviso_num;
        pthread_mutex_unlock(&mx);
        for (int i = 0; i < 500; i++) {
            pthread_mutex_lock(&mx);
            int ya = aviso_num != av && !foto_pedida && !graba_pedido && !guardando;
            if (que == Z_GRABAR && grabando) ya = graba_tramas >= 8;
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
    u32 visto_num = 0, visto_aviso = 0, visto_seg = 0, visto_otros = 0;
    int visto_estado = -1, visto_gr = -1;
    const char *p;

    capturas = strstr(args, "--dice") != NULL || getenv("CAM_DICE") != NULL;
    if ((p = strstr(args, "--espera="))) espera = atoi(p + 9);
    pide_crudo = strstr(args, "--crudo") != NULL;
    elige_tema(args);
    espejo = espejo_guardado();
    letras_inicia();
    so_pantalla_entera(&pan, &pal);
    U = ui_letra_para(pan, pal);
    lz_ui_tamano(U);
    cara_n = letra_cara(FAM_SANS, 0, 0, NULL);
    cara_b = letra_cara(FAM_SANS, 1, 0, NULL);
    AN = U * 54; AL = U * 49;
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
    if (pthread_create(&h, &at, hilo_guarda, NULL) != 0) return 1;
    if (pthread_create(&h, &at, hilo_camara, NULL) != 0) return 1;
    pinta();
    dice("camara: abierta (%dx%d, letra %d, tema %s)", AN, AL, U, ui_t->oscuro ? "oscuro" : "claro");
    if (capturas) dice("camara: espejo: %s", espejo ? "sí" : "no");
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
        u32 num, av, seg = 0, otros;

        pthread_mutex_lock(&mx);
        e = estado; gr = grabando; num = img_num; av = aviso_num;
        if (gr) seg = (u32)((ns() - graba_t0) / 1000000000ull);
        /* (lo demás que se pinta: las imágenes por segundo, lo de la luz, si se está guardando, y el aviso, que caduca) */
        otros = (ritmo_real + 5) / 10 << 8 | (u32)luz_hay << 2 | (u32)luz_clara << 1 | (u32)(guardando != 0);
        otros ^= (u32)(aviso[0] && ns() - aviso_ns < 12000000000ull) << 3;
        pthread_mutex_unlock(&mx);
        if (e != visto_estado || gr != visto_gr || num != visto_num || av != visto_aviso || seg != visto_seg || otros != visto_otros) cambia = 1;
        visto_estado = e; visto_gr = gr; visto_num = num; visto_aviso = av; visto_seg = seg; visto_otros = otros;
        if (hay) {
            if (s.clase != SO_MUEVE) cambia = 1;        /* (mover el ratón por encima no cambia nada: no se pinta por eso) */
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
                else if (k == 'e' || k == 'E') haz(Z_ESPEJO);
                else if (k == 'a' || k == 'A') haz(Z_ENCENDER);
                else if (k == 'l' || k == 'L') haz(Z_LUZ);
                else if (k == SO_TAB) foco = foco >= Z_LUZ ? Z_ENCENDER : foco + 1;
                else if (k == SO_INTRO) {
                    /* (apagada, Intro la enciende, sea cual sea el botón señalado) */
                    pthread_mutex_lock(&mx);
                    int apagada = estado == E_APAGADA || estado == E_FALLO;
                    pthread_mutex_unlock(&mx);
                    haz(apagada ? Z_ENCENDER : foco);
                }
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
    /* lo que quede por guardar (el vídeo, si la memoria va lenta): hasta que esté, sin la ventana ya (un cuarto
     * de hora lo más) */
    pthread_mutex_lock(&mx);
    cola_fin = 1;
    pthread_cond_broadcast(&cv_cola);
    pthread_mutex_unlock(&mx);
    for (int i = 0; i < 90000; i++) {
        pthread_mutex_lock(&mx);
        int ya = guarda_acabado;
        pthread_mutex_unlock(&mx);
        if (ya) break;
        usleep(10000);
    }
    dice("camara: cerrada (%u fotos, %u vídeos)", fotos, videos);
    return 0;
}
