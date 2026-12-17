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
 *   - la imagen, a lo grande, ajustada a la ventana; arriba, la cámara, la
 *     resolución de ahora y las imágenes por segundo que da de verdad;
 *   - «Hacer una foto» (Espacio): un JPEG en Imágenes, «Foto AAAA-MM-DD
 *     HH.MM.SS.jpg»; con el temporizador, después de una cuenta atrás grande
 *     en la imagen (Esc la para);
 *   - «Grabar vídeo» (G) y «Parar»: un .AVI con las imágenes en JPEG (sin
 *     códecs con patentes y sin sonido) en Vídeos, «Vídeo AAAA-MM-DD
 *     HH.MM.SS.avi»; mientras graba, «● Grabando 0:07»;
 *   - «Apagar la cámara» (A) / «Encender la cámara» (Intro);
 *   - «Espejo: sí» / «Espejo: no» (E): la imagen de la ventana, volteada de
 *     izquierda a derecha, como un espejo (lo de serie, como en todos los
 *     sistemas). Es solo lo que se ve: la foto y el vídeo se guardan sin
 *     voltear, como le ven a uno los demás (como Windows y Android);
 *   - «Girar 180°: sí / no» (V): para una cámara montada al revés: la vista,
 *     la foto y el vídeo, girados (sin descomprimir: jgira.c);
 *   - «Cuadrícula: sí / no» (C): las líneas de los tercios, para encuadrar;
 *     solo en la pantalla, nunca en la foto ni en el vídeo;
 *   - «Temporizador: sin / 3 s / 5 s / 10 s» (T), para la foto;
 *   - «Resolución» (R): las que da la cámara (MJPEG mejor; las que solo
 *     tiene sin comprimir, también), en una lista;
 *   - «Brillo y color» (I): el brillo, el contraste y la saturación con los
 *     mandos de la propia cámara (no gasta procesador), solo los que tenga,
 *     y «Restablecer» (R), que vuelve a los de serie de la cámara;
 *   - «Cámara» (M), si hay más de una enchufada: cuál.
 * Mientras se graba no se deja cambiar la resolución, la cámara ni el giro
 * (el vídeo saldría a medias), y lo dice. Todo lo elegido se guarda en
 * CASA/.config/camara.txt y la próxima vez sale igual (el brillo y lo
 * demás, para cada cámara: lo de una no vale para otra).
 * Nada se distingue solo por el color: cada estado lleva su forma y su
 * palabra, y cada botón su tecla. Esc cierra (o, antes, para la cuenta
 * atrás o cierra la lista abierta). Opciones (las pruebas): «--dice» cuenta
 * lo que hace; «--espera=N» espera a tener N imágenes antes de atender;
 * «--oscuro» y «--claro»; «--apagada», sin encender al abrir; «--crudo»
 * pide a la cámara el vídeo sin comprimir (YUY2) en vez de MJPEG.
 *
 * Revisar lo guardado no se hace aquí (las fotos se ven con el visor y los
 * vídeos con el reproductor, tal como están guardados): el espejo es solo
 * de la vista en vivo.
 *
 * Tres hilos, para que nada espere a nada:
 *   - el de la cámara recoge las tramas (pedir permiso puede tardar lo que
 *     tarde el usuario en contestar) y las reparte: la última, para la
 *     ventana; las de la foto y el vídeo, a una cola; y habla con el
 *     servicio (cambiar la resolución, los mandos, la cuenta atrás);
 *   - el que guarda saca de esa cola y escribe en el disco (la foto, el
 *     vídeo; y los gira, si toca). Escribir puede ser lento (una memoria USB
 *     tarda a ratos segundos en contestar): mientras, las imágenes esperan
 *     en la cola (hasta COLA_TOPE octetos; si ni así da abasto, se dejan sin
 *     guardar las que no caben y se dice al acabar), y ni la cámara ni la
 *     ventana se enteran. En la prueba de verdad del ASUS GL553VD (Camara-1)
 *     se escribía desde el hilo de la cámara y con el cerrojo de la ventana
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
#include "jgira.h"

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
enum { Q_NADA, Q_ENCENDER, Q_APAGAR, Q_SALIR, Q_CAMBIAR };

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
static int girar;                       /* girar 180°: la vista, la foto y el vídeo (lo lee el hilo de la cámara al encolar) */
static u64 cuenta_hasta;                /* la cuenta atrás de la foto: cuándo se hace (0: no hay) */
static int cuenta_total;                /* de cuántos segundos era */
static struct cs_encendida activa;      /* cómo está encendida ahora: la resolución, el formato, las que dijo por segundo */
static int cambiando;                   /* se está cambiando la resolución o la cámara */
static u32 cambio_an, cambio_al, cambio_formato;
static int cambio_cam = -1;             /* (Q_CAMBIAR) a qué cámara (-1: la misma) */
static struct cs_modo modos[CS_MAX_MODOS];
static int n_modos;
static struct cs_camaras camaras;
static u16 cam_fab, cam_prod;           /* la cámara de ahora (para guardar lo suyo) */
static struct cs_mandos mandos;         /* los mandos de la imagen de la cámara (lo que se ve en la ventana) */
static int32_t mando_pedido[CM_N];
static u32 mandos_pendientes;           /* (bit i: la ventana ha pedido mando_pedido[i]) */
static u32 mandos_num;                  /* sube cada vez que se sabe algo nuevo de los mandos */

/* la cola de lo que hay que guardar (con mx) */
enum { P_FOTO, P_EMPIEZA, P_TRAMA, P_PARA };
struct pieza {
    struct pieza *sig;
    int clase;
    int gira;                           /* guardarla girada 180° */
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
static int espejo = 1;                  /* la imagen se ve como en un espejo */
static int cuadricula;                  /* las líneas de los tercios, encima de la imagen */
static int temporizador;                /* segundos de la cuenta atrás de la foto (0, 3, 5, 10) */
static int img_tr;                      /* cómo está ya img: el bit 0, volteada; el 1, girada */
enum { Z_NADA, Z_ENCENDER, Z_FOTO, Z_GRABAR, Z_ESPEJO, Z_GIRAR, Z_CUADRICULA, Z_TEMPO, Z_RESOL, Z_IMAGEN, Z_LUZ, Z_CAMARA,
       Z_RESTABLECER, Z_CERRAR, Z_FILA = 100, Z_MENOS = 200, Z_MAS = 300 };
static struct { int x, y, an, al, que; } zs[48];
static int nz, foco = Z_FOTO;
static int vistos[16], n_vistos;        /* los botones de abajo que se ven, en orden (para Tab) */
enum { PANEL_NO, PANEL_IMAGEN, PANEL_RESOL, PANEL_CAMARA };
static int panel, psel;                 /* la lista abierta y la fila elegida en ella */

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
static void pon_aviso_t(const char *t) { pon_aviso("%s%s", t, ""); }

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

/* los puntos, dados la vuelta (180°): de atrás adelante */
static void da_la_vuelta(u32 *px, size_t n)
{
    if (!n) return;
    for (u32 *a = px, *b = px + n - 1; a < b; a++, b--) { u32 t = *a; *a = *b; *b = t; }
}

/* ============================================================ el hilo que guarda */
static struct avi video;
static char video_ruta[400];
static int hilo_acabado;
#define RITMO_VIDEO 30                  /* casillas por segundo del vídeo */
static struct jgira_sitio gira_sitio;   /* (solo del hilo que guarda) */
static u32 giradas_a_mano;              /* (solo del hilo que guarda) las que no se han podido girar sin descomprimir */

/* (con mx) a la cola: una imagen (o nada, d = NULL); 0 si no cabe */
static int a_la_cola(int clase, const u8 *d, u32 n, u32 formato, u32 an, u32 al, u64 t, const char *por)
{
    struct pieza *x;
    if (clase == P_TRAMA && cola_oct + n > COLA_TOPE) return 0;
    x = malloc(sizeof *x + n);
    if (!x) return 0;
    x->sig = NULL; x->clase = clase; x->n = n; x->formato = formato; x->an = an; x->al = al; x->t = t;
    x->gira = girar;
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

/* El JPEG de una pieza: el suyo, o hecho de la cruda (en *hecho, de malloc); lo que mide, o 0. Girado 180° si la
 * pieza lo pide: el de la cámara, sin descomprimirlo (jgira.c: la imagen no pierde nada y casi no se gasta); si no se
 * puede así (no mide MCU enteras, o es de otra clase), descomprimido, girado y comprimido otra vez */
static u32 jpeg_de(const struct pieza *x, const u8 **j, u8 **hecho)
{
    *hecho = NULL;
    if (x->formato == CF_MJPEG) {
        if (!x->gira) { *j = x->d; return x->n; }
        size_t cabe = (size_t)x->n + x->n / 8 + 1024;
        u8 *s = malloc(cabe);
        long r = s ? jgira_180(x->d, x->n, s, cabe, &gira_sitio) : JG_MEMORIA;
        if (r > 0) { *hecho = s; *j = s; return (u32)r; }
        free(s);
        int w = 0, h = 0, k;
        u8 *rgb = stbi_load_from_memory(x->d, (int)x->n, &w, &h, &k, 3);
        u32 *px = rgb && w > 0 && h > 0 ? malloc((size_t)w * h * 4) : NULL;
        u32 n = 0;
        if (px) {
            for (int i = 0; i < w * h; i++) px[i] = (u32)rgb[3 * i] << 16 | (u32)rgb[3 * i + 1] << 8 | rgb[3 * i + 2];
            da_la_vuelta(px, (size_t)w * h);
            n = a_jpeg(px, w, h, hecho);
        }
        stbi_image_free(rgb);
        free(px);
        if (n && giradas_a_mano++ == 0 && capturas) dice("camara: una imagen no se puede girar sin descomprimirla (%ld): se gira a mano", r);
        *j = *hecho;
        return n;
    }
    u32 *px = malloc((size_t)x->an * x->al * 4);
    u32 n = 0;
    if (px && (u64)x->an * x->al * 2 <= x->n) {
        cam_yuy2_a_rgb(x->d, x->an, x->al, px, x->an);
        if (x->gira) da_la_vuelta(px, (size_t)x->an * x->al);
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
                pon_aviso("Foto guardada en Imágenes: «%s»%s", strrchr(r2, '/') + 1, x->gira ? " (girada 180°)" : "");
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
    jgira_suelta(&gira_sitio);
    return NULL;
}

/* ============================================================ lo que se recuerda */
/* Lo que el usuario ha elegido (se guarda: no hay que decírselo cada vez), en CASA/.config/camara.txt, una línea por
 * cosa: «poca_luz=clara» o «poca_luz=fluida» (si no hay, lo que traiga la cámara); «espejo=si» o «espejo=no» (si no
 * hay, sí); «girar=si»; «cuadricula=si»; «temporizador=5»; «resolucion=1280x720» (y «resolucion_cruda=si» si es una
 * de las que la cámara solo da sin comprimir); «camara=13D3:5654» (la elegida, si hay varias); y de cada cámara, los
 * mandos de la imagen que no estén como los de serie: «mando=13D3:5654 brillo 12». Lo escriben dos hilos (la luz y
 * los mandos, el de la cámara; lo demás, la ventana): con su cerrojo, y siempre todo */
static pthread_mutex_t mx_ajustes = PTHREAD_MUTEX_INITIALIZER;
static const char *const MANDO_NOMBRE[CM_N] = { "brillo", "contraste", "saturacion" };      /* (en el archivo, sin tilde) */
static const char *const MANDO_TITULO[CM_N] = { "Brillo", "Contraste", "Saturación" };
#define AJ_MANDOS 16
static struct {
    int leidos;
    int luz;                            /* 1 más clara, 0 más fluida, -1 nada elegido */
    int espejo, girar, cuadricula, temporizador;
    u32 res_an, res_al;                 /* 0: nada elegido */
    int res_cruda;
    u16 cam_fab, cam_prod;              /* 0: nada elegido */
    int n_mandos;
    struct { u16 fab, prod; int cual; int32_t valor; } mandos[AJ_MANDOS];
} aj = { 0, -1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, { { 0, 0, 0, 0 } } };

static void ajustes_ruta(char *r, size_t cabe)
{
    const char *casa = getenv("HOME");
    snprintf(r, cabe, "%s/.config/camara.txt", casa && casa[0] ? casa : "/casa");
}
static void ajustes_lee(void)
{
    /* (con mx_ajustes) */
    char r[300], l[120], nombre[40];
    unsigned a, b, c, d;
    int x;
    FILE *f;
    if (aj.leidos) return;
    aj.leidos = 1;
    ajustes_ruta(r, sizeof r);
    f = fopen(r, "r");
    while (f && fgets(l, sizeof l, f)) {
        if (!strncmp(l, "poca_luz=fluida", 15)) aj.luz = 0;
        if (!strncmp(l, "poca_luz=clara", 14)) aj.luz = 1;
        if (!strncmp(l, "espejo=no", 9)) aj.espejo = 0;
        if (!strncmp(l, "espejo=si", 9)) aj.espejo = 1;
        if (!strncmp(l, "girar=si", 8)) aj.girar = 1;
        if (!strncmp(l, "cuadricula=si", 13)) aj.cuadricula = 1;
        if (sscanf(l, "temporizador=%d", &x) == 1 && (x == 0 || x == 3 || x == 5 || x == 10)) aj.temporizador = x;
        if (sscanf(l, "resolucion=%ux%u", &a, &b) == 2 && a && b && a <= 8192 && b <= 8192) { aj.res_an = a; aj.res_al = b; }
        if (!strncmp(l, "resolucion_cruda=si", 19)) aj.res_cruda = 1;
        if (sscanf(l, "camara=%x:%x", &a, &b) == 2) { aj.cam_fab = (u16)a; aj.cam_prod = (u16)b; }
        if (sscanf(l, "mando=%x:%x %39s %d", &c, &d, nombre, &x) == 4 && aj.n_mandos < AJ_MANDOS)
            for (int i = 0; i < CM_N; i++)
                if (!strcmp(nombre, MANDO_NOMBRE[i])) {
                    aj.mandos[aj.n_mandos].fab = (u16)c; aj.mandos[aj.n_mandos].prod = (u16)d;
                    aj.mandos[aj.n_mandos].cual = i; aj.mandos[aj.n_mandos].valor = x;
                    aj.n_mandos++;
                }
    }
    if (f) fclose(f);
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
    if (aj.luz >= 0) fprintf(f, "poca_luz=%s\n", aj.luz ? "clara" : "fluida");
    fprintf(f, "espejo=%s\n", aj.espejo ? "si" : "no");
    fprintf(f, "girar=%s\n", aj.girar ? "si" : "no");
    fprintf(f, "cuadricula=%s\n", aj.cuadricula ? "si" : "no");
    fprintf(f, "temporizador=%d\n", aj.temporizador);
    if (aj.res_an) fprintf(f, "resolucion=%ux%u\n", aj.res_an, aj.res_al);
    if (aj.res_an && aj.res_cruda) fprintf(f, "resolucion_cruda=si\n");
    if (aj.cam_fab || aj.cam_prod) fprintf(f, "camara=%04X:%04X\n", aj.cam_fab, aj.cam_prod);
    for (int i = 0; i < aj.n_mandos; i++)
        fprintf(f, "mando=%04X:%04X %s %d\n", aj.mandos[i].fab, aj.mandos[i].prod, MANDO_NOMBRE[aj.mandos[i].cual], (int)aj.mandos[i].valor);
    fclose(f);
}
static void aj_toma(void) { pthread_mutex_lock(&mx_ajustes); ajustes_lee(); }
static void aj_deja(int guarda) { if (guarda) ajustes_escribe(); pthread_mutex_unlock(&mx_ajustes); }

/* (con mx_ajustes) el mando i de esa cámara: guardado (1) o no (0) */
static int aj_mando(u16 fab, u16 prod, int i, int32_t *valor)
{
    for (int k = 0; k < aj.n_mandos; k++)
        if (aj.mandos[k].fab == fab && aj.mandos[k].prod == prod && aj.mandos[k].cual == i) { *valor = aj.mandos[k].valor; return 1; }
    return 0;
}
/* (con mx_ajustes) apunta el mando i de esa cámara; si es el de serie, se quita */
static void aj_pon_mando(u16 fab, u16 prod, int i, int32_t valor, int32_t serie)
{
    int k;
    for (k = 0; k < aj.n_mandos; k++)
        if (aj.mandos[k].fab == fab && aj.mandos[k].prod == prod && aj.mandos[k].cual == i) break;
    if (valor == serie) {
        if (k < aj.n_mandos) { aj.mandos[k] = aj.mandos[aj.n_mandos - 1]; aj.n_mandos--; }
        return;
    }
    if (k == aj.n_mandos) {
        if (aj.n_mandos == AJ_MANDOS) return;
        aj.n_mandos++;
    }
    aj.mandos[k].fab = fab; aj.mandos[k].prod = prod; aj.mandos[k].cual = i; aj.mandos[k].valor = valor;
}

/* ============================================================ el hilo de la cámara */
/* con poca luz: pregunta (2) o pone (0 más fluida, 1 más clara); lo que queda, o -1 si la cámara no deja elegir */
static int poca_luz(int fd, int que)
{
    u32 v = 0, l = 0;
    if (cam_pide(fd, CO_POCA_LUZ, (u32)que, 0, 0, &v, sizeof v, &l) != CE_BIEN || l != sizeof v) return -1;
    return v ? 1 : 0;
}

static void dice_mandos(const struct cs_mandos *m)
{
    char t[300];
    size_t k = 0;
    if (!capturas) return;
    for (int i = 0; i < CM_N; i++) {
        const struct cs_mando *x = &m->m[i];
        if (x->hay) k += (size_t)snprintf(t + k, sizeof t - k, "%s%s %d (de %d a %d, de serie %d)", k ? "; " : "", MANDO_TITULO[i], x->ahora, x->min, x->max, x->serie);
        else k += (size_t)snprintf(t + k, sizeof t - k, "%s%s, no", k ? "; " : "", MANDO_TITULO[i]);
        if (k >= sizeof t) k = sizeof t - 1;
    }
    dice("camara: mandos: %s", t);
}

/* Encender (sin mx): la cámara cam (su «indice»; -1 la que hay; -2 la que se eligió la otra vez, si está), a an x
 * al (formato: CF_YUY2 si es de las que la cámara solo da sin comprimir); luego, los mandos de la imagen que el
 * usuario dejó cambiados en esa cámara. Lo de la cámara, a lo compartido. CE_... */
static int pon_en_marcha(int fd, int cam, u32 an, u32 al, u32 formato, struct cs_encendida *en)
{
    struct cs_camaras cs;
    struct cs_estado e;
    struct cs_mandos m;
    u32 l;
    int r = cam_pide(fd, CO_CAMARAS, 0, 0, 0, &cs, sizeof cs, &l);
    if (r != CE_BIEN || l != sizeof cs) return r == CE_BIEN ? CE_PEDIDO : r;
    if (!cs.n) return CE_SIN_CAMARA;
    if (cam == -2) {
        cam = -1;
        aj_toma();
        for (u32 i = 0; i < cs.n && i < CS_MAX_CAMARAS; i++)
            if ((aj.cam_fab || aj.cam_prod) && cs.c[i].fabricante == aj.cam_fab && cs.c[i].producto == aj.cam_prod) cam = (int)cs.c[i].indice;
        aj_deja(0);
    }
    if (cam >= 0 && (u32)cam != cs.elegida) {
        r = cam_pide(fd, CO_ELIGE, (u32)cam, 0, 0, NULL, 0, &l);
        if (r != CE_BIEN) return r;
        cs.elegida = (u32)cam;
    }
    r = cam_pide(fd, CO_ESTADO, 0, 0, 0, &e, sizeof e, &l);
    if (r == CE_BIEN && (l != sizeof e || !e.hay)) r = CE_SIN_CAMARA;
    if (r != CE_BIEN) return r;
    e.nombre[sizeof e.nombre - 1] = 0;
    r = cam_pide(fd, CO_ENCENDER, an | al << 16, 30, pide_crudo || formato == CF_YUY2 ? CAM_SOLO_CRUDO : CAM_MEJOR_MJPEG, en, sizeof *en, &l);
    if (r != CE_BIEN) return r;
    /* los mandos de la imagen: los que el usuario dejó en esta cámara */
    memset(&m, 0, sizeof m);
    if (cam_pide(fd, CO_MANDOS, 0, 0, 0, &m, sizeof m, &l) == CE_BIEN && l == sizeof m) {
        for (int i = 0; i < CM_N; i++) {
            int32_t valor;
            aj_toma();
            int hay = aj_mando(e.fabricante, e.producto, i, &valor);
            aj_deja(0);
            if (hay && m.m[i].hay && valor != m.m[i].ahora) {
                struct cs_mandos x;
                if (cam_pide(fd, CO_MANDO, (u32)i, (u32)valor, 0, &x, sizeof x, &l) == CE_BIEN && l == sizeof x) m = x;
            }
        }
    } else memset(&m, 0, sizeof m);
    pthread_mutex_lock(&mx);
    camaras = cs;
    n_modos = (int)(e.n_modos < CS_MAX_MODOS ? e.n_modos : CS_MAX_MODOS);
    memcpy(modos, e.modos, sizeof modos);
    snprintf(nombre_cam, sizeof nombre_cam, "%s", e.nombre);
    cam_fab = e.fabricante; cam_prod = e.producto;
    activa = *en;
    mandos = m;
    mandos_pendientes = 0;
    mandos_num++;
    pthread_mutex_unlock(&mx);
    if (capturas) {
        dice("camara: encendida: %s %ux%u, %u por segundo (cámara %u de %u, «%s»)", en->formato == CF_MJPEG ? "MJPEG" : "YUY2", en->ancho, en->alto, en->por_segundo,
             cs.elegida, cs.n, e.nombre);
        dice_mandos(&m);
    }
    return CE_BIEN;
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
            struct cs_encendida en;
            int r = -100;
            for (int i = 0; i < 30 && fd < 0; i++) {        /* (el servicio puede estar arrancando) */
                fd = cam_conecta();
                if (fd < 0) usleep(100000);
            }
            if (fd >= 0) {
                /* la cámara y la resolución de la otra vez (si no, la que haya a 640 x 480) */
                u32 an = 640, al = 480, fo = CF_MJPEG;
                aj_toma();
                if (aj.res_an) { an = aj.res_an; al = aj.res_al; fo = aj.res_cruda ? CF_YUY2 : CF_MJPEG; }
                aj_deja(0);
                r = pon_en_marcha(fd, -2, an, al, fo, &en);
            }
            int luz = -1;
            if (r == CE_BIEN) {
                /* con poca luz: lo que el usuario eligió la otra vez (si eligió); si no, lo que traiga la cámara */
                luz = poca_luz(fd, 2);
                aj_toma();
                int guardada = aj.luz;
                aj_deja(0);
                if (luz >= 0 && guardada >= 0 && guardada != luz) luz = poca_luz(fd, guardada);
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
            cuenta_hasta = 0;
            pthread_mutex_unlock(&mx);
            cam_pide(fd, CO_APAGAR, 0, 0, 0, NULL, 0, NULL);
            close(fd);
            fd = -1;
            pthread_mutex_lock(&mx);
            estado = E_APAGADA;
            continue;
        }
        if (quiere == Q_CAMBIAR) {
            /* otra resolución u otra cámara: apagar y encender con lo nuevo (el permiso es el mismo: no se pregunta
             * otra vez). El ancho de banda del USB: al apagar se suelta el del extremo isócrono y al encender se pide
             * el de la variante que diga la cámara para lo nuevo; si no lo hay (u otra cosa falla), se vuelve a lo
             * de antes y se dice */
            struct cs_encendida antes = activa, en;
            u32 an = cambio_an, al = cambio_al, fo = cambio_formato;
            int cam = cambio_cam, cam_antes = (int)camaras.elegida;
            char quiso[80];
            quiere = Q_NADA;
            if (grabando) { pon_aviso_t("Mientras se graba no se puede cambiar la resolución ni la cámara. Pare de grabar (G) primero."); continue; }
            cambiando = 1;
            cuenta_hasta = 0;
            pthread_mutex_unlock(&mx);
            snprintf(quiso, sizeof quiso, "%u × %u", an, al);
            cam_pide(fd, CO_APAGAR, 0, 0, 0, NULL, 0, NULL);
            int r = pon_en_marcha(fd, cam, an, al, fo, &en), r2 = CE_BIEN;
            if (r != CE_BIEN && r != -100) r2 = pon_en_marcha(fd, cam_antes, antes.ancho, antes.alto, antes.formato, &en);
            if (r == CE_BIEN) {
                aj_toma();
                aj.res_an = en.ancho; aj.res_al = en.alto; aj.res_cruda = en.formato == CF_YUY2;
                aj.cam_fab = cam_fab; aj.cam_prod = cam_prod;
                aj_deja(1);
            }
            int luz = r == CE_BIEN || r2 == CE_BIEN ? poca_luz(fd, 2) : -1;
            pthread_mutex_lock(&mx);
            cambiando = 0;
            if (r == CE_BIEN || r2 == CE_BIEN) {
                char t[200];
                vista = 0;
                ritmo_pedido = en.por_segundo; ritmo_real = 0;
                cuenta_t0 = 0; cuenta_n = 0;
                luz_hay = luz >= 0; luz_clara = luz == 1;
                if (r == CE_BIEN && cam >= 0 && cam != cam_antes)
                    snprintf(t, sizeof t, "Ahora con la cámara «%s», a %u × %u.", nombre_cam, en.ancho, en.alto);
                else if (r == CE_BIEN)
                    snprintf(t, sizeof t, "Resolución: %u × %u%s, hasta %u imágenes por segundo.", en.ancho, en.alto, en.formato == CF_YUY2 ? " (sin comprimir)" : "", en.por_segundo);
                else
                    snprintf(t, sizeof t, "No se ha podido poner %s (%s). Sigue como estaba: %u × %u.", cam >= 0 && cam != cam_antes ? "esa cámara" : quiso, cam_error_texto(r),
                             en.ancho, en.alto);
                pon_aviso_t(t);
            } else {
                estado = E_FALLO;
                snprintf(fallo, sizeof fallo, "%s", cam_error_texto(r2));
                close(fd);
                fd = -1;
            }
            continue;
        }
        if (quiere == Q_ENCENDER) quiere = Q_NADA;
        int luz_q = luz_pedida;
        luz_pedida = -1;
        u32 pend = mandos_pendientes;
        int32_t pedidos[CM_N];
        memcpy(pedidos, mando_pedido, sizeof pedidos);
        mandos_pendientes = 0;
        u16 fab = cam_fab, prod = cam_prod;
        pthread_mutex_unlock(&mx);
        if (luz_q >= 0) {
            int luz = poca_luz(fd, luz_q);
            if (luz >= 0) {
                aj_toma();
                aj.luz = luz;
                aj_deja(1);
            }
            pthread_mutex_lock(&mx);
            if (luz >= 0) { luz_clara = luz; cuenta_t0 = 0; cuenta_n = 0; ritmo_real = 0; }
            pthread_mutex_unlock(&mx);
        }
        if (pend) {
            /* los mandos de la imagen que ha pedido la ventana: a la cámara, y se apuntan para la próxima vez */
            struct cs_mandos m;
            u32 l;
            int vale = 0;
            for (int i = 0; i < CM_N; i++)
                if (pend >> i & 1 && cam_pide(fd, CO_MANDO, (u32)i, (u32)pedidos[i], 0, &m, sizeof m, &l) == CE_BIEN && l == sizeof m) vale = 1;
            if (vale) {
                aj_toma();
                for (int i = 0; i < CM_N; i++)
                    if (pend >> i & 1 && m.m[i].hay) aj_pon_mando(fab, prod, i, m.m[i].ahora, m.m[i].serie);
                aj_deja(1);
                dice_mandos(&m);
            }
            pthread_mutex_lock(&mx);
            if (vale) {
                for (int i = 0; i < CM_N; i++)
                    if (!(mandos_pendientes >> i & 1)) mandos.m[i] = m.m[i];      /* (lo que la ventana ha pedido entre tanto, no se pisa) */
                mandos_num++;
            }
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
            cuenta_hasta = 0;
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
        /* la cuenta atrás de la foto: cuando llega a cero, la foto es la imagen que llega entonces */
        if (cuenta_hasta && ns() >= cuenta_hasta) {
            cuenta_hasta = 0;
            foto_pedida = 1;
        }
        /* la foto y el vídeo: a la cola (el que guarda escribe el JPEG de la cámara tal cual o girado; de una cruda, lo hace) */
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

/* ============================================================ las resoluciones */
/* Las que da la cámara, de mayor a menor, una por tamaño: en MJPEG si la hay (gasta menos USB y deja más imágenes
 * por segundo); si de ese tamaño solo la hay sin comprimir, esa */
struct resol { u32 an, al, formato, ps; };
static int resoluciones(struct resol *r, int cabe)
{
    /* (con mx) */
    int n = 0;
    for (int i = 0; i < n_modos; i++) {
        const struct cs_modo *m = &modos[i];
        int k;
        if (pide_crudo && m->formato != CF_YUY2) continue;
        for (k = 0; k < n; k++)
            if (r[k].an == m->ancho && r[k].al == m->alto) break;
        if (k < n) {
            if (r[k].formato == CF_YUY2 && m->formato == CF_MJPEG) { r[k].formato = CF_MJPEG; r[k].ps = m->por_segundo; }
            continue;
        }
        if (n == cabe) break;
        r[n].an = m->ancho; r[n].al = m->alto; r[n].formato = m->formato; r[n].ps = m->por_segundo;
        n++;
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && (u64)r[j].an * r[j].al > (u64)r[j - 1].an * r[j - 1].al; j--) { struct resol t = r[j]; r[j] = r[j - 1]; r[j - 1] = t; }
    return n;
}

/* ============================================================ pintar */
static void zona(int x, int y, int an, int al, int que)
{
    if (nz < (int)(sizeof zs / sizeof zs[0])) { zs[nz].x = x; zs[nz].y = y; zs[nz].an = an; zs[nz].al = al; zs[nz].que = que; nz++; }
}

static int zona_en(int x, int y)
{
    for (int i = nz - 1; i >= 0; i--)
        if (x >= zs[i].x && x < zs[i].x + zs[i].an && y >= zs[i].y && y < zs[i].y + zs[i].al) return zs[i].que;
    return Z_NADA;
}

static int txt(int x, int y, const char *t, u32 c, int px, int negrita) { return lz_texto(&L, negrita ? cara_b : cara_n, px * 4, 0, x, y, t, c); }
static int ancho(const char *t, int px, int negrita) { return lz_ancho(negrita ? cara_b : cara_n, px * 4, 0, t); }

/* un botón; apagado: 1, gris y no se pulsa; 2, gris pero se pulsa (para decir por qué no se puede ahora) */
static int boton(int x, int y, const char *t, int que, int apagado, int principal)
{
    int an = ancho(t, U, principal) + 2 * U, al = U * 2 + U / 2;
    u32 fondo = principal && !apagado ? ui_t->principal : ui_t->boton;
    u32 tinta = principal && !apagado ? ui_t->sobre_acento : apagado ? ui_t->tinta_gris : ui_t->tinta;

    lz_redondeado(&L, x, y, an, al, U / 3, fondo);
    lz_marco_redondeado(&L, x, y, an, al, U / 3, apagado ? ui_t->raya : principal ? ui_t->principal_borde : ui_t->raya_fuerte);
    if (foco == que && apagado != 1) {
        lz_marco_grueso(&L, x - 3, y - 3, an + 6, al + 6, 2, ui_t->acento);
        lz_raya_h(&L, x + U, y + al - U / 2, an - 2 * U, tinta);
    }
    txt(x + U, y + al / 2 + U * 2 / 5, t, tinta, U, principal);
    if (apagado != 1) zona(x, y, an, al, que);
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
    img_tr = 0;
}

/* (la ventana) img, como se tiene que ver: volteada de izquierda a derecha si va en espejo, y girada 180° si se gira
 * (los dos: dada la vuelta de arriba abajo). Se hace sobre la que hay, una vez por imagen: en la ventana, no en el hilo
 * de la cámara; lo que se guarda no se toca aquí */
static void voltea_si_toca(void)
{
    int quiero = (espejo ? 1 : 0) | (girar ? 2 : 0), cambia = img_tr ^ quiero;
    if (!img || !cambia) return;
    if (cambia & 1)
        for (int y = 0; y < img_al; y++) {
            u32 *a = img + (size_t)y * img_an, *b = a + img_an - 1;
            while (a < b) { u32 t = *a; *a++ = *b; *b-- = t; }
        }
    if (cambia & 2) da_la_vuelta(img, (size_t)img_an * img_al);
    img_tr = quiero;
}

/* las líneas de los tercios, encima de la imagen: una raya blanca con su sombra a cada lado, para que se vea sobre lo
 * claro y sobre lo oscuro */
static void pinta_cuadricula(int x, int y, int an, int al)
{
    for (int i = 1; i <= 2; i++) {
        int cx = x + an * i / 3, cy = y + al * i / 3;
        lz_rect_a(&L, cx - 1, y, 3, al, 0x000000, 120);
        lz_raya_v(&L, cx, y, al, 0xFFFFFF);
        lz_rect_a(&L, x, cy - 1, an, 3, 0x000000, 120);
        lz_raya_h(&L, x, cy, an, 0xFFFFFF);
    }
}

/* la cuenta atrás: el número, grande, en el centro de la imagen, y debajo qué va a pasar y cómo pararlo */
static void pinta_cuenta(int x, int y, int an, int al, int quedan)
{
    char n[8];
    const char *t = "Foto en camino · Esc: no hacerla";
    snprintf(n, sizeof n, "%d", quedan);
    int g = U * 6, lado = g * 2, w = ancho(t, U, 1) + 2 * U;
    if (w < lado) w = lado;
    int cx = x + an / 2, cy = y + al / 2;
    lz_rect_a(&L, cx - w / 2, cy - lado / 2 - U, w, lado + U * 3, 0x000000, 170);
    lz_marco_grueso(&L, cx - w / 2, cy - lado / 2 - U, w, lado + U * 3, 2, 0xFFFFFF);
    centrado(cx - w / 2, cy + g / 2, w, n, 0xFFFFFF, g, 1);
    centrado(cx - w / 2, cy + lado / 2 + U, w, t, 0xFFFFFF, U, 1);
}

/* el panel de una lista, encima de la imagen: su caja, su título; da dónde empieza lo de dentro */
static int caja_panel(int x, int y, int an, int al, const char *titulo)
{
    lz_rect(&L, x, y, an, al, ui_t->fondo2);
    lz_marco_grueso(&L, x, y, an, al, 2, ui_t->raya_fuerte);
    txt(x + U, y + U * 2, titulo, ui_t->tinta, U * 5 / 4, 1);
    return y + U * 3;
}

/* una fila de una lista: con la elegida, la flecha delante, la letra gruesa y su marco (no solo el color) */
static void fila_panel(int x, int y, int an, const char *t, int elegida, int que)
{
    int al = U * 2 + U / 2;
    if (elegida) {
        lz_rect(&L, x, y, an, al, ui_t->fondo);
        lz_marco_grueso(&L, x, y, an, al, 2, ui_t->acento);
        txt(x + U / 2, y + al / 2 + U * 2 / 5, "▶", ui_t->tinta, U, 1);
    }
    txt(x + U * 2, y + al / 2 + U * 2 / 5, t, ui_t->tinta, U, elegida);
    zona(x, y, an, al, que);
}

static void pinta_panel(int ix, int iy, int ian, int ial, const struct cs_mandos *m, const struct resol *rs, int nr, const struct cs_camaras *cs,
                        const struct cs_encendida *ac)
{
    char t[160];
    int w = ian - 2 * U < U * 40 ? ian - 2 * U : U * 40, x = ix + (ian - w) / 2, filas, y, al;
    if (panel == PANEL_IMAGEN) {
        int hay = 0;
        for (int i = 0; i < CM_N; i++) hay += m->m[i].hay != 0;
        filas = hay ? hay : 1;
        al = U * 3 + filas * U * 3 + U * 7;
        y = caja_panel(x, iy + ial - al - U, w, al, "Brillo y color");
        if (!hay) {
            txt(x + U, y + U * 2, "Esta cámara no deja cambiar el brillo, el contraste ni la saturación.", ui_t->tinta, U, 0);
            y += U * 3;
        }
        for (int i = 0, fila = 0; i < CM_N; i++) {
            const struct cs_mando *k = &m->m[i];
            if (!k->hay) continue;
            int el = psel == fila, fy = y, bw = ancho("−", U, 0) + 2 * U, pista = w - U * 12 - 2 * bw - U * 2 - ancho("-64 (de serie: -64)", U, 0) - U * 2;
            if (el) {
                lz_rect(&L, x + U / 2, fy, w - U, U * 2 + U / 2, ui_t->fondo);
                lz_marco_grueso(&L, x + U / 2, fy, w - U, U * 2 + U / 2, 2, ui_t->acento);
                txt(x + U, fy + U * 2 - U / 4, "▶", ui_t->tinta, U, 1);
            }
            txt(x + U * 3, fy + U * 2 - U / 4, MANDO_TITULO[i], ui_t->tinta, U, el);
            zona(x + U / 2, fy, U * 11, U * 2 + U / 2, Z_FILA + fila);
            /* [−] la pista [+] y el valor */
            int bx = x + U * 12;
            boton(bx, fy, "−", Z_MENOS + i, 0, 0);
            int px0 = bx + bw + U / 2, pl = pista > U * 4 ? pista : U * 4;
            int64_t rango = (int64_t)k->max - k->min;
            int lleno = rango > 0 ? (int)((int64_t)(k->ahora - k->min) * pl / rango) : 0, serie = rango > 0 ? (int)((int64_t)(k->serie - k->min) * pl / rango) : 0;
            lz_rect(&L, px0, fy + U, pl, U / 2, ui_t->raya);
            lz_rect(&L, px0, fy + U, lleno, U / 2, ui_t->tinta);
            lz_rect(&L, px0 + serie - 1, fy + U / 2, 3, U * 3 / 2, ui_t->tinta_gris);      /* la marca de lo de serie */
            lz_marco(&L, px0, fy + U, pl, U / 2, ui_t->raya_fuerte);
            boton(px0 + pl + U / 2, fy, "+", Z_MAS + i, 0, 0);
            snprintf(t, sizeof t, k->ahora == k->serie ? "%d (de serie)" : "%d (de serie: %d)", k->ahora, k->serie);
            txt(px0 + pl + U / 2 + bw + U, fy + U * 2 - U / 4, t, ui_t->tinta, U, 0);
            y += U * 3;
            fila++;
        }
        y += U / 2;
        int bx = x + U;
        if (hay) bx += boton(bx, y, "Restablecer (R)", Z_RESTABLECER, 0, 0) + U;
        boton(bx, y, "Cerrar (Esc)", Z_CERRAR, 0, 0);
        txt(x + U, y + U * 4 + U / 4, hay ? "Flechas arriba y abajo: cuál. Izquierda y derecha: menos y más." : "", ui_t->tinta_gris, U, 0);
    } else if (panel == PANEL_RESOL) {
        filas = nr ? nr : 1;
        al = U * 3 + filas * U * 2 + filas * U / 2 + U * 4;
        if (al > ial - U) al = ial - U;
        y = caja_panel(x, iy + ial - al - U / 2, w, al, "Resolución");
        for (int i = 0; i < nr && y + U * 5 < iy + ial; i++) {
            int ahora = rs[i].an == ac->ancho && rs[i].al == ac->alto;
            snprintf(t, sizeof t, "%u × %u · hasta %u por segundo%s%s", rs[i].an, rs[i].al, rs[i].ps, rs[i].formato == CF_YUY2 ? " · sin comprimir" : "",
                     ahora ? " · la de ahora" : "");
            fila_panel(x + U / 2, y, w - U, t, psel == i, Z_FILA + i);
            y += U * 2 + U / 2;
        }
        txt(x + U, y + U * 2, "Flechas y Intro, o con el ratón. Esc: dejarla como está.", ui_t->tinta_gris, U, 0);
    } else if (panel == PANEL_CAMARA) {
        filas = (int)cs->n;
        al = U * 3 + filas * U * 3 + U * 4;
        y = caja_panel(x, iy + ial - al - U, w, al, "Cámara");
        for (u32 i = 0; i < cs->n && i < CS_MAX_CAMARAS; i++) {
            snprintf(t, sizeof t, "%s%s", cs->c[i].nombre, cs->c[i].indice == cs->elegida ? " · la de ahora" : "");
            fila_panel(x + U / 2, y, w - U, t, psel == (int)i, Z_FILA + (int)i);
            y += U * 2 + U / 2;
        }
        txt(x + U, y + U * 2, "Flechas y Intro, o con el ratón. Esc: dejarla como está.", ui_t->tinta_gris, U, 0);
    }
}

static const char *nombre_panel(int p)
{
    return p == PANEL_IMAGEN ? "brillo y color" : p == PANEL_RESOL ? "resolución" : p == PANEL_CAMARA ? "cámara" : "cerrado";
}

static void pinta(void)
{
    char t[320], dicho_ahora[400];
    int y, ix, iy, ian, ial, e, gr, an_i = 0, al_i = 0, lenta, quedan = 0, cambiando_c, ncam, nr;
    u32 num, seg = 0;

    /* lo que se comparte con los otros hilos, copiado de una vez: mientras se pinta (que tarda: ajustar la imagen
     * a la ventana) el cerrojo está suelto y la cámara sigue recogiendo. Con él tomado todo el pintado, en un equipo
     * lento la cámara perdía las tramas que llegaban mientras */
    char aviso_c[sizeof aviso], fallo_c[sizeof fallo], nombre_c[sizeof nombre_cam];
    int guardando_c, luz_hay_c, luz_clara_c, aviso_vivo;
    u32 ritmo_real_c, ritmo_pedido_c;
    struct cs_mandos mandos_c;
    struct cs_camaras cams_c;
    struct cs_encendida activa_c;
    struct resol rs[CS_MAX_MODOS];

    descomprime();
    voltea_si_toca();
    pthread_mutex_lock(&mx);
    e = estado; gr = grabando; num = img_num;
    if (gr) seg = (u32)((ns() - graba_t0) / 1000000000ull);
    memcpy(aviso_c, aviso, sizeof aviso_c); memcpy(fallo_c, fallo, sizeof fallo_c); memcpy(nombre_c, nombre_cam, sizeof nombre_c);
    guardando_c = guardando; luz_hay_c = luz_hay; luz_clara_c = luz_clara; ritmo_real_c = ritmo_real; ritmo_pedido_c = ritmo_pedido;
    aviso_vivo = aviso[0] && (guardando || ns() - aviso_ns < 12000000000ull);
    if (cuenta_hasta) { u64 a = ns(); quedan = a >= cuenta_hasta ? 1 : (int)((cuenta_hasta - a + 999999999ull) / 1000000000ull); }
    cambiando_c = cambiando;
    mandos_c = mandos; cams_c = camaras; activa_c = activa;
    ncam = (int)camaras.n;
    nr = resoluciones(rs, CS_MAX_MODOS);
    pthread_mutex_unlock(&mx);
    nz = 0;
    lz_rect(&L, 0, 0, AN, AL, ui_t->fondo);
    txt(U, U * 2 + U / 2, "Cámara", ui_t->tinta, U * 3 / 2, 1);
    /* la cámara, la resolución de ahora y las imágenes por segundo que da de verdad */
    lenta = e == E_ENCENDIDA && ritmo_real_c && ritmo_pedido_c && ritmo_real_c < ritmo_pedido_c * 7;      /* (menos del 70 % de lo que dijo) */
    if (nombre_c[0]) {
        if (e == E_ENCENDIDA && cambiando_c) snprintf(t, sizeof t, "%s · cambiando...", nombre_c);
        else if (e == E_ENCENDIDA && ritmo_real_c)
            snprintf(t, sizeof t, "%s · %u × %u · %u por segundo", nombre_c, activa_c.ancho, activa_c.alto, (ritmo_real_c + 5) / 10);
        else if (e == E_ENCENDIDA && activa_c.ancho) snprintf(t, sizeof t, "%s · %u × %u", nombre_c, activa_c.ancho, activa_c.alto);
        else snprintf(t, sizeof t, "%s", nombre_c);
        /* (si no cabe antes de la pastilla de «Cámara encendida», el nombre de la cámara se acorta por el final, con «...») */
        int cabe = AN - U * 8 - ancho("Cámara encendida", U, 1) - U * 6;
        size_t ln = strlen(nombre_c);
        while (ancho(t, U, 0) > cabe && ln > 4) {
            char corto[sizeof nombre_cam + 4];
            do ln--; while (ln > 0 && ((unsigned char)nombre_c[ln] & 0xC0) == 0x80);     /* (sin partir una letra de UTF-8) */
            snprintf(corto, sizeof corto, "%.*s...", (int)ln, nombre_c);
            const char *resto = strstr(t, " · ");
            char nuevo[320];
            snprintf(nuevo, sizeof nuevo, "%s%s", corto, resto ? resto : "");
            snprintf(t, sizeof t, "%s", nuevo);
        }
        txt(U * 8, U * 2 + U / 2, t, ui_t->tinta_gris, U, 0);
    }
    indicador(AN - U, U - U / 4, e == E_ENCENDIDA);

    /* los botones de abajo, en filas (las acciones; cómo se ve; la cámara): se miden antes para saber cuánto queda para
     * la imagen; si una fila no cabe en el ancho de la ventana, sigue en la de debajo */
    struct bot { char t[64]; int que, apagado, principal, grupo, x, fila; } b[16];
    int nb = 0, enc = e == E_ENCENDIDA && !cambiando_c;
#define BOTON(tx, q, ap, pr, g) do { snprintf(b[nb].t, sizeof b[nb].t, "%s", tx); b[nb].que = q; b[nb].apagado = ap; b[nb].principal = pr; b[nb].grupo = g; nb++; } while (0)
    BOTON(e == E_ENCENDIDA ? "Apagar la cámara (A)" : "Encender la cámara (Intro)", Z_ENCENDER, e == E_PIDIENDO || cambiando_c, e != E_ENCENDIDA, 0);
    BOTON(quedan ? "No hacer la foto (Esc)" : temporizador ? (temporizador == 3 ? "Hacer una foto en 3 s (Espacio)" : temporizador == 5 ? "Hacer una foto en 5 s (Espacio)"
                                                                                                                                 : "Hacer una foto en 10 s (Espacio)")
                 : "Hacer una foto (Espacio)",
          Z_FOTO, !enc || !num, enc && !quedan, 0);
    BOTON(gr ? "Parar de grabar (G)" : "Grabar vídeo (G)", Z_GRABAR, !enc || !num, 0, 0);
    BOTON(espejo ? "Espejo: sí (E)" : "Espejo: no (E)", Z_ESPEJO, 0, 0, 1);
    BOTON(girar ? "Girar 180°: sí (V)" : "Girar 180°: no (V)", Z_GIRAR, gr ? 2 : 0, 0, 1);
    BOTON(cuadricula ? "Cuadrícula: sí (C)" : "Cuadrícula: no (C)", Z_CUADRICULA, 0, 0, 1);
    snprintf(t, sizeof t, temporizador ? "Temporizador: %d s (T)" : "Temporizador: sin (T)", temporizador);
    BOTON(t, Z_TEMPO, 0, 0, 1);
    if (activa_c.ancho) snprintf(t, sizeof t, "Resolución: %u × %u (R)", activa_c.ancho, activa_c.alto);
    else snprintf(t, sizeof t, "Resolución (R)");
    BOTON(t, Z_RESOL, !enc || nr < 2 ? 1 : gr ? 2 : 0, 0, 2);
    BOTON("Brillo y color (I)", Z_IMAGEN, !enc, 0, 2);
    if (enc && luz_hay_c) BOTON(luz_clara_c ? "Más fluida (L)" : "Más clara (L)", Z_LUZ, 0, 0, 2);
    if (ncam > 1) {
        snprintf(t, sizeof t, "Cámara: %s (M)", nombre_c);
        BOTON(t, Z_CAMARA, !enc ? 1 : gr ? 2 : 0, 0, 2);
    }
#undef BOTON
    int fila = 0, x = U, grupo = -1;
    n_vistos = 0;
    for (int i = 0; i < nb; i++) {
        int w = ancho(b[i].t, U, b[i].principal) + 2 * U;
        if (i && (b[i].grupo != grupo || x + w > AN - U)) { fila++; x = U; }
        b[i].x = x; b[i].fila = fila;
        x += w + U;
        grupo = b[i].grupo;
        if (n_vistos < 16) vistos[n_vistos++] = b[i].que;
    }
    int filas = fila + 1, paso = U * 3 + U / 2;

    /* la imagen */
    ix = U; iy = U * 4; ian = AN - 2 * U; ial = AL - iy - filas * paso - U * 4 - U / 2;
    if (ial < U * 8) ial = U * 8;
    lz_rect(&L, ix, iy, ian, ial, 0x101010);
    lz_marco(&L, ix - 1, iy - 1, ian + 2, ial + 2, ui_t->raya_fuerte);
    if (e == E_ENCENDIDA && img && img_an > 0 && img_al > 0) {
        an_i = ian; al_i = (int)((long long)ian * img_al / img_an);
        if (al_i > ial) { al_i = ial; an_i = (int)((long long)ial * img_an / img_al); }
        int x0 = ix + (ian - an_i) / 2, y0 = iy + (ial - al_i) / 2;
        lz_imagen(&L, img, img_an, img_al, x0, y0, an_i, al_i, 0);
        if (cuadricula) pinta_cuadricula(x0, y0, an_i, al_i);
        if (capturas) {
            /* (las pruebas: dónde está la imagen en la ventana, para mirar si va volteada) */
            static int dicha[4];
            int r[4] = { x0, y0, an_i, al_i };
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
        if (quedan) pinta_cuenta(x0, y0, an_i, al_i, quedan);
    } else {
        const char *a = "La cámara está apagada.", *bb = "Pulse «Encender la cámara» para verse.";
        if (e == E_PIDIENDO) { a = "Esperando el permiso para usar la cámara..."; bb = "Conteste a la pregunta que hace el sistema."; }
        else if (e == E_FALLO) { a = fallo_c; bb = "Pulse «Encender la cámara» para probar otra vez."; }
        else if (e == E_ENCENDIDA) { a = "Encendida: esperando la imagen..."; bb = ""; }
        centrado(ix, iy + ial / 2 - U, ian, a, 0xFFFFFF, U * 5 / 4, 1);
        centrado(ix, iy + ial / 2 + U, ian, bb, 0xD0D0D0, U, 0);
    }
    /* los botones */
    y = iy + ial + U;
    for (int i = 0; i < nb; i++) boton(b[i].x, y + b[i].fila * paso, b[i].t, b[i].que, b[i].apagado, b[i].principal);
    /* la lista abierta, encima de la imagen (y sus zonas, las últimas: ganan a las de debajo) */
    if (panel && e == E_ENCENDIDA) pinta_panel(ix, iy, ian, ial, &mandos_c, rs, nr, &cams_c, &activa_c);
    /* lo último que ha pasado (un rato; «Guardando el vídeo», mientras dure); si no, lo que conviene saber */
    y += filas * paso + U;
    if (aviso_vivo) txt(U, y, aviso_c, ui_t->tinta, U, 0);
    else if (lenta && luz_hay_c && luz_clara_c)
        txt(U, y, "Hay poca luz y la cámara va despacio. Con «Más fluida» (L) irá deprisa, algo más oscura.", ui_t->tinta, U, 0);
    else if (lenta)
        txt(U, y, "Hay poca luz y la cámara da menos imágenes por segundo. Con más luz irá mejor.", ui_t->tinta, U, 0);
    else if (girar)
        txt(U, y, espejo ? "Girada 180°. Aquí se ve como en un espejo; las fotos y los vídeos se guardan girados, sin espejo."
                         : "Girada 180°: las fotos y los vídeos se guardan girados.", ui_t->tinta_gris, U, 0);
    else if (espejo)
        txt(U, y, "Aquí se ve como en un espejo. Las fotos y los vídeos se guardan como le ven los demás.", ui_t->tinta_gris, U, 0);
    else txt(U, y, "Las fotos se guardan en Imágenes y los vídeos en Vídeos.", ui_t->tinta_gris, U, 0);
    snprintf(dicho_ahora, sizeof dicho_ahora, "camara: pinta: %s%s; %s; %s", e == E_ENCENDIDA ? "ENCENDIDA" : e == E_PIDIENDO ? "pidiendo permiso" : e == E_FALLO ? "fallo: " : "apagada",
             e == E_FALLO ? fallo_c : "", num ? "con imagen" : "sin imagen", gr ? "grabando" : aviso_c[0] ? aviso_c : "sin avisos");
    so_mapa(v, 0, 0, AN, AL, L.p, L.paso);
    if (capturas) {
        static char dicho[400];
        static int cuenta_dicha;
        if (strcmp(dicho, dicho_ahora)) {
            snprintf(dicho, sizeof dicho, "%s", dicho_ahora);
            dice("%s", dicho);
        }
        if (quedan != cuenta_dicha) {
            cuenta_dicha = quedan;
            if (quedan) dice("camara: cuenta atrás: %d", quedan);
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

/* (las pruebas, en Linux, con su guion: lo que se espera antes de seguir con la línea siguiente) */
static void espera_que(int (*ya)(void), int ms)
{
    for (int i = 0; i < ms / 10; i++) {
        pthread_mutex_lock(&mx);
        int r = ya();
        pthread_mutex_unlock(&mx);
        if (r) return;
        usleep(10000);
    }
}
static int ya_cambiado(void) { return quiere != Q_CAMBIAR && !cambiando && (estado != E_ENCENDIDA || ult_an == activa.ancho); }
static int ya_mandos(void) { return !mandos_pendientes; }
static int ya_sin_cuenta(void) { return !cuenta_hasta && !foto_pedida; }
static u64 cuenta_espera;
static int ya_un_segundo(void) { return !cuenta_hasta || ns() >= cuenta_espera; }

/* un mando de la imagen: un paso más (+1) o menos (-1), o al de serie (0) */
static void mueve_mando(int i, int hacia)
{
    /* (con mx) */
    if (i < 0 || i >= CM_N || !mandos.m[i].hay) return;
    struct cs_mando *k = &mandos.m[i];
    int32_t paso = (k->max - k->min) / 20, v;
    if (paso < k->paso) paso = k->paso;
    paso = paso / k->paso * k->paso;
    v = hacia ? k->ahora + hacia * paso : k->serie;
    if (v < k->min) v = k->min;
    if (v > k->max) v = k->max;
    k->ahora = v;                       /* (se ve enseguida; el hilo de la cámara se lo dice y trae lo que queda) */
    mando_pedido[i] = v;
    mandos_pendientes |= 1u << i;
}

/* el mando de la fila elegida del panel (solo cuentan los que hay) */
static int mando_de_fila(int fila)
{
    for (int i = 0, f = 0; i < CM_N; i++)
        if (mandos.m[i].hay && f++ == fila) return i;
    return -1;
}

static void abre_panel(int p)
{
    /* (con mx) */
    struct resol rs[CS_MAX_MODOS];
    panel = panel == p ? PANEL_NO : p;
    psel = 0;
    if (panel == PANEL_RESOL) {
        int nr = resoluciones(rs, CS_MAX_MODOS);
        for (int i = 0; i < nr; i++)
            if (rs[i].an == activa.ancho && rs[i].al == activa.alto) psel = i;
    } else if (panel == PANEL_CAMARA) {
        for (u32 i = 0; i < camaras.n && i < CS_MAX_CAMARAS; i++)
            if (camaras.c[i].indice == camaras.elegida) psel = (int)i;
    }
    if (capturas) dice("camara: lista: %s", nombre_panel(panel));
}

/* elegir la fila f del panel de la resolución o de la cámara (con mx) */
static void elige_fila(int f)
{
    struct resol rs[CS_MAX_MODOS];
    if (panel == PANEL_RESOL) {
        int nr = resoluciones(rs, CS_MAX_MODOS);
        if (f < 0 || f >= nr) return;
        panel = PANEL_NO;
        if (rs[f].an == activa.ancho && rs[f].al == activa.alto) return;
        cambio_an = rs[f].an; cambio_al = rs[f].al; cambio_formato = rs[f].formato; cambio_cam = -1;
        quiere = Q_CAMBIAR;
        if (capturas) dice("camara: resolución pedida: %ux%u", cambio_an, cambio_al);
    } else if (panel == PANEL_CAMARA) {
        if (f < 0 || (u32)f >= camaras.n) return;
        panel = PANEL_NO;
        if (camaras.c[f].indice == camaras.elegida) return;
        cambio_an = activa.ancho; cambio_al = activa.alto; cambio_formato = activa.formato; cambio_cam = (int)camaras.c[f].indice;
        quiere = Q_CAMBIAR;
        if (capturas) dice("camara: cámara pedida: «%s»", camaras.c[f].nombre);
    }
    if (capturas) dice("camara: lista: %s", nombre_panel(panel));
}

static void haz(int que)
{
    int espera_cambio = 0, espera_mandos = 0, empieza_cuenta = 0;
    pthread_mutex_lock(&mx);
    int enc = estado == E_ENCENDIDA && !cambiando;
    if (que == Z_ENCENDER && estado != E_PIDIENDO && !cambiando) {
        quiere = estado == E_ENCENDIDA ? Q_APAGAR : Q_ENCENDER;
        if (quiere == Q_ENCENDER) aviso[0] = 0;
        panel = PANEL_NO;
    } else if (que == Z_FOTO && enc && img_num) {
        if (cuenta_hasta) {
            cuenta_hasta = 0;
            pon_aviso_t("Foto cancelada.");
            if (capturas) dice("camara: foto cancelada");
        } else if (temporizador) {
            cuenta_hasta = ns() + (u64)temporizador * 1000000000ull;
            cuenta_total = temporizador;
            empieza_cuenta = 1;
        } else
            foto_pedida = 1;
    } else if (que == Z_GRABAR && enc && img_num)
        graba_pedido = grabando ? 2 : 1;
    else if (que == Z_LUZ && enc && luz_hay)
        luz_pedida = !luz_clara;
    else if (que == Z_GIRAR) {
        if (grabando) {
            pon_aviso_t("Mientras se graba no se puede girar la imagen: el vídeo saldría a medias. Pare de grabar (G) primero.");
            if (capturas) dice("camara: no se deja: %s", aviso);
        } else {
            girar = !girar;
            aj_toma(); aj.girar = girar; aj_deja(1);
            if (capturas) dice("camara: girar: %s", girar ? "sí" : "no");
        }
    } else if (que == Z_RESOL || que == Z_CAMARA) {
        if (grabando) {
            pon_aviso_t(que == Z_RESOL ? "Mientras se graba no se puede cambiar la resolución. Pare de grabar (G) y cámbiela."
                                       : "Mientras se graba no se puede cambiar de cámara. Pare de grabar (G) primero.");
            if (capturas) dice("camara: no se deja: %s", aviso);
        } else if (enc) abre_panel(que == Z_RESOL ? PANEL_RESOL : PANEL_CAMARA);
    } else if (que == Z_IMAGEN && enc)
        abre_panel(PANEL_IMAGEN);
    else if (que == Z_CERRAR) {
        panel = PANEL_NO;
        if (capturas) dice("camara: lista: cerrado");
    } else if (que == Z_RESTABLECER && panel == PANEL_IMAGEN) {
        for (int i = 0; i < CM_N; i++) mueve_mando(i, 0);
        pon_aviso_t("El brillo y el color, como vienen de serie en la cámara.");
        espera_mandos = 1;
    } else if (que >= Z_MENOS && que < Z_MENOS + CM_N) {
        mueve_mando(que - Z_MENOS, -1);
        espera_mandos = 1;
    } else if (que >= Z_MAS && que < Z_MAS + CM_N) {
        mueve_mando(que - Z_MAS, 1);
        espera_mandos = 1;
    } else if (que >= Z_FILA && que < Z_FILA + 64) {
        if (panel == PANEL_IMAGEN) psel = que - Z_FILA;
        else elige_fila(que - Z_FILA);
    }
    espera_cambio = quiere == Q_CAMBIAR;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mx);
    if (que == Z_ESPEJO) {
        /* (solo la ventana: ni la cámara ni lo que se guarda se enteran) */
        espejo = !espejo;
        aj_toma(); aj.espejo = espejo; aj_deja(1);
        if (capturas) dice("camara: espejo: %s", espejo ? "sí" : "no");
        return;
    }
    if (que == Z_CUADRICULA) {
        cuadricula = !cuadricula;
        aj_toma(); aj.cuadricula = cuadricula; aj_deja(1);
        if (capturas) dice("camara: cuadrícula: %s", cuadricula ? "sí" : "no");
        return;
    }
    if (que == Z_TEMPO) {
        temporizador = temporizador == 0 ? 3 : temporizador == 3 ? 5 : temporizador == 5 ? 10 : 0;
        aj_toma(); aj.temporizador = temporizador; aj_deja(1);
        if (capturas) dice("camara: temporizador: %d s", temporizador);
        return;
    }
#ifdef CAM_ANFITRION
    /* (las pruebas en Linux, con su guion: lo que se acaba de pedir, hecho antes de la línea siguiente) */
    if (capturas && espera_cambio) espera_que(ya_cambiado, 10000);
    if (capturas && espera_mandos) espera_que(ya_mandos, 5000);
    if (capturas && empieza_cuenta) {
        /* hasta que la cuenta vaya por el penúltimo número: la captura de después la tiene que ver */
        cuenta_espera = ns() + 1200000000ull;
        espera_que(ya_un_segundo, 3000);
    }
#else
    (void)espera_cambio; (void)espera_mandos;
#endif
    if (capturas && !empieza_cuenta && (que == Z_FOTO || que == Z_GRABAR)) {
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

/* una tecla con la lista abierta: 1 si era suya */
static int tecla_panel(u32 k)
{
    int r = 1, n = 0, hacer = 0, mueve = 0;
    pthread_mutex_lock(&mx);
    if (panel == PANEL_IMAGEN) for (int i = 0; i < CM_N; i++) n += mandos.m[i].hay != 0;
    else if (panel == PANEL_RESOL) { struct resol rs[CS_MAX_MODOS]; n = resoluciones(rs, CS_MAX_MODOS); }
    else if (panel == PANEL_CAMARA) n = (int)camaras.n;
    if (k == SO_ESC) { panel = PANEL_NO; if (capturas) dice("camara: lista: cerrado"); }
    else if (k == SO_T_ARRIBA) { if (psel > 0) psel--; }
    else if (k == SO_T_ABAJO) { if (psel + 1 < n) psel++; }
    else if (panel == PANEL_IMAGEN && (k == SO_T_IZQUIERDA || k == SO_T_DERECHA)) { mueve = k == SO_T_DERECHA ? 1 : -1; }
    else if (panel == PANEL_IMAGEN && (k == 'r' || k == 'R')) hacer = Z_RESTABLECER;
    else if (panel == PANEL_IMAGEN && (k == 'i' || k == 'I' || k == SO_INTRO)) { panel = PANEL_NO; if (capturas) dice("camara: lista: cerrado"); }
    else if (panel != PANEL_IMAGEN && k == SO_INTRO) hacer = Z_FILA + psel;
    else if (panel == PANEL_RESOL && (k == 'r' || k == 'R')) { panel = PANEL_NO; if (capturas) dice("camara: lista: cerrado"); }
    else if (panel == PANEL_CAMARA && (k == 'm' || k == 'M')) { panel = PANEL_NO; if (capturas) dice("camara: lista: cerrado"); }
    else r = 0;
    int i = mueve ? mando_de_fila(psel) : -1;
    pthread_mutex_unlock(&mx);
    if (mueve && i >= 0) haz((mueve > 0 ? Z_MAS : Z_MENOS) + i);
    if (hacer) haz(hacer);
    return r;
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
    aj_toma();
    espejo = aj.espejo; girar = aj.girar; cuadricula = aj.cuadricula; temporizador = aj.temporizador;
    aj_deja(0);
    letras_inicia();
    so_pantalla_entera(&pan, &pal);
    U = ui_letra_para(pan, pal);
    lz_ui_tamano(U);
    cara_n = letra_cara(FAM_SANS, 0, 0, NULL);
    cara_b = letra_cara(FAM_SANS, 1, 0, NULL);
    AN = U * 56; AL = U * 52;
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
    if (capturas) {
        dice("camara: espejo: %s", espejo ? "sí" : "no");
        dice("camara: girar: %s; cuadrícula: %s; temporizador: %d s", girar ? "sí" : "no", cuadricula ? "sí" : "no", temporizador);
    }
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
        int hay = so_lee_suceso_plazo(v, &s, 15), cambia = 0, e, gr, quedan = 0;
        u32 num, av, seg = 0, otros;

#ifdef CAM_ANFITRION
        /* (las pruebas en Linux: un «pasa» del guion con la cuenta atrás en marcha es esperar a que se haga la foto) */
        if (!hay && capturas) espera_que(ya_sin_cuenta, 15000);
#endif
        pthread_mutex_lock(&mx);
        e = estado; gr = grabando; num = img_num; av = aviso_num;
        if (gr) seg = (u32)((ns() - graba_t0) / 1000000000ull);
        if (cuenta_hasta) { u64 a = ns(); quedan = a >= cuenta_hasta ? 1 : (int)((cuenta_hasta - a + 999999999ull) / 1000000000ull); }
        /* (lo demás que se pinta: las imágenes por segundo, lo de la luz, si se está guardando, el aviso, que caduca, la
         * cuenta atrás, si se está cambiando y los mandos) */
        otros = (ritmo_real + 5) / 10 << 8 | (u32)luz_hay << 2 | (u32)luz_clara << 1 | (u32)(guardando != 0);
        otros ^= (u32)(aviso[0] && ns() - aviso_ns < 12000000000ull) << 3;
        otros ^= (u32)quedan << 4 ^ (u32)cambiando << 20 ^ mandos_num << 21 ^ (u32)activa.ancho << 12;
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
                if (q != Z_NADA) {
                    if (q < Z_RESTABLECER) foco = q;
                    haz(q);
                } else {
                    /* (fuera de todo: la lista abierta se cierra) */
                    pthread_mutex_lock(&mx);
                    if (panel) { panel = PANEL_NO; if (capturas) dice("camara: lista: cerrado"); }
                    pthread_mutex_unlock(&mx);
                }
            }
            if (s.clase == SO_TECLA) {
                u32 k = s.tecla;
                pthread_mutex_lock(&mx);
                int con_panel = panel != PANEL_NO, con_cuenta = cuenta_hasta != 0;
                pthread_mutex_unlock(&mx);
                if (k == SO_ESC && con_cuenta) haz(Z_FOTO);         /* (Esc, primero, para la cuenta atrás) */
                else if (con_panel && tecla_panel(k)) ;
                else if (k == SO_ESC) break;
                else if (k == ' ') haz(Z_FOTO);
                else if (k == 'g' || k == 'G') haz(Z_GRABAR);
                else if (k == 'e' || k == 'E') haz(Z_ESPEJO);
                else if (k == 'v' || k == 'V') haz(Z_GIRAR);
                else if (k == 'c' || k == 'C') haz(Z_CUADRICULA);
                else if (k == 't' || k == 'T') haz(Z_TEMPO);
                else if (k == 'r' || k == 'R') haz(Z_RESOL);
                else if (k == 'i' || k == 'I') haz(Z_IMAGEN);
                else if (k == 'm' || k == 'M') haz(Z_CAMARA);
                else if (k == 'a' || k == 'A') haz(Z_ENCENDER);
                else if (k == 'l' || k == 'L') haz(Z_LUZ);
                else if (k == SO_TAB && n_vistos) {
                    int i = 0;
                    while (i < n_vistos && vistos[i] != foco) i++;
                    foco = vistos[i < n_vistos ? (i + 1) % n_vistos : 0];
                } else if (k == SO_INTRO) {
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
