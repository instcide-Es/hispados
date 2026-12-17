/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/camarad.c - CAMARAD, el servicio de la cámara de
 * Hispa-64 (docs/64/HISPA-64.md, sección 75).
 *
 * Lo lanza el núcleo cuando hay una cámara USB (usbcam64.cas): se apunta
 * (la llamada 640), abre su enchufe de Unix («\0hispa-camara») y deja de
 * ser administrador (no le hace falta para nada más: si una cámara hostil
 * lo engaña, no tiene con qué hacer daño). Con la lógica de uvc.c:
 *   - lee lo que ofrece la cámara (la 641 y la 642) y lo cuenta a quien
 *     pregunta (CO_ESTADO);
 *   - cuando un programa pide encenderla (CO_ENCENDER): pide al núcleo el
 *     permiso del usuario para ESE programa (la 647: lo pregunta el
 *     escritorio), hace el trato con la cámara (la 643: «probe» y «commit»),
 *     elige el camino y pide al núcleo que la encienda (la 644: solo él
 *     puede, y solo con el permiso);
 *   - un hilo recoge los paquetes (la 645), junta las tramas, les pone las
 *     tablas de Huffman a las MJPEG y guarda la última entera; los
 *     programas se la llevan cuando quieren (CO_TRAMA);
 *   - la apaga (la 646) cuando el programa lo pide o se va;
 *   - con varias cámaras (el núcleo lleva dos), la que elija el programa
 *     (CO_CAMARAS, CO_ELIGE);
 *   - los mandos de la imagen de la propia cámara (CO_MANDOS, CO_MANDO):
 *     el brillo, el contraste y la saturación de su unidad de proceso
 *     (GET_MIN, GET_MAX, GET_DEF, GET_RES, GET_CUR y SET_CUR), solo los que
 *     tenga; así no se gasta procesador en retocar cada imagen.
 * Un programa a la vez. Sin opciones; «--serie», lo dice todo por la salida.
 *
 * Con -DCAM_ANFITRION (las pruebas en Linux, sin núcleo): las llamadas van a
 * una cámara de mentira dentro del propio programa (camara_anfitrion.c). */
#define _GNU_SOURCE
#include <errno.h>
#include <grp.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "cam64.h"
#include "uvc.h"

#ifdef CAM_ANFITRION
long cam_falsa(long n, long a, long b, long c);
#define SC cam_falsa
#else
#define SC cam_sc
#endif

#define USUARIO_SIN_NADA 65534      /* «nadie»: el usuario del servicio */
#define MAX_TRAMA (16u << 20)       /* de aquí no pasa una trama */
#define MAX_CLIENTES 4

static int por_serie;
static volatile sig_atomic_t acabar;

/* lo de la cámara (con m) */
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t hay_trama = PTHREAD_COND_INITIALIZER;
static uint8_t desc[16384];
static struct cam_info info;
static struct cam_camara cam;
static int hay_camara, volcada;
static uint32_t cambios_vistos = 0xFFFFFFFFu;
static int cam_k, cam_k_visto = -1;   /* la cámara con la que se trabaja (el número del núcleo) y la que está leída */
static struct cs_mandos mandos;     /* los mandos de la imagen (se leen al encender) */

static int encendida;               /* la tiene «dueno» */
static int dueno = -1;              /* el descriptor del programa que la tiene */
static int parar_hilo;
static pthread_t hilo;
static struct cs_encendida modo;
static int es_granel;
static uint32_t carga_granel;       /* lo que mide un envío a granel (el trato) */
static struct cam_juntador junta;
static uint8_t *sitio[2], *ultima;  /* los dos del juntador y la última entera, lista para darse */
static uint32_t cabe_trama, ultima_n, ultima_num, rotas;
static uint64_t ultima_ns;
static uint64_t ritmo_t0;           /* para decir las imágenes por segundo que da de verdad: desde cuándo */
static uint32_t ritmo_n0;           /* y cuántas llevaba */
static int clientes;

static void dice(const char *f, ...)
{
    va_list va;
    if (!por_serie) return;
    va_start(va, f);
    printf("CAMARAD: ");
    vprintf(f, va);
    printf("\n");
    va_end(va);
    fflush(stdout);
}

/* unos octetos en hexadecimal (el descriptor, el trato): para el registro del taller */
static void dice_hex(const char *que, const uint8_t *d, size_t n)
{
    char t[3 * 32 + 1];
    for (size_t o = 0; o < n; o += 32) {
        size_t k = 0;
        for (size_t i = o; i < n && i < o + 32; i++) k += (size_t)snprintf(t + k, sizeof t - k, "%02X ", d[i]);
        dice("%s %04zX: %s", que, o, t);
    }
}

static uint64_t ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

/* ---------------------------------------------------------------- la cámara */
/* lo que ofrece la cámara elegida (si ha cambiado lo enchufado, otra vez). Si la elegida ya no está y no está
 * encendida, la primera que haya */
static int info_de(int k, struct cam_info *i)
{
    memset(i, 0, sizeof *i);
    long n = SC(SYS_CAM_INFO, k, (long)i, 0);
    return n > 0 && i->descriptor > 0;
}
static void mira_camara(void)
{
    struct cam_info i;
    int k;
    if (!info_de(cam_k, &i) && dueno < 0) {
        for (k = 0; k < CS_MAX_CAMARAS; k++)
            if (info_de(k, &i)) { cam_k = k; break; }
        if (k == CS_MAX_CAMARAS) info_de(cam_k, &i);
    }
    if (!i.descriptor) {
        if (hay_camara) dice("ya no hay cámara");
        hay_camara = 0;
        cambios_vistos = i.cambios;
        return;
    }
    if (hay_camara && i.cambios == cambios_vistos && cam_k == cam_k_visto) return;
    cambios_vistos = i.cambios;
    cam_k_visto = cam_k;
    hay_camara = 0;
    info = i;
    info.nombre[sizeof info.nombre - 1] = 0;
    long l = SC(SYS_CAM_DESCRIPTOR, cam_k, (long)desc, sizeof desc);
    if (l < 9) { dice("la cámara no da su descriptor (%ld)", l); return; }
    if (l > (long)sizeof desc) l = sizeof desc;
    if (cam_lee_descriptor(desc, (size_t)l, &cam) <= 0) { dice("%04X:%04X: en su descriptor (%ld octetos) no hay vídeo que se entienda", info.fabricante, info.producto, l); return; }
    hay_camara = 1;
    volcada = 0;
    dice("cámara %d, %04X:%04X «%s»: UVC %x.%02x, %d modos, %d caminos", cam_k, info.fabricante, info.producto, info.nombre, cam.version >> 8, cam.version & 255,
         cam.n_modos, cam.n_caminos);
}

/* para el taller: todo lo que ofrece la cámara, y su descriptor tal cual. (La primera vez que se pide
 * encenderla, no al arrancar: entonces el núcleo aún escribe lo suyo y las letras se mezclan.) */
static void vuelca_camara(void)
{
    size_t l = info.descriptor < sizeof desc ? info.descriptor : sizeof desc;
    if (volcada) return;
    volcada = 1;
    dice("la cámara %04X:%04X «%s», entera (UVC %x.%02x):", info.fabricante, info.producto, info.nombre, cam.version >> 8, cam.version & 255);
    for (int i = 0; i < cam.n_modos; i++) {
        const struct cam_modo *q = &cam.modos[i];
        dice("  modo %d: %s %u x %u, hasta %u por segundo (formato %u, tamaño %u, interfaz %u; trama de hasta %u octetos)", i,
             q->clase == CAM_MJPEG ? "MJPEG" : q->letras, q->ancho, q->alto, q->ritmo_min ? 10000000u / q->ritmo_min : 0u, q->formato, q->tamano, q->interfaz, q->trama_max);
    }
    for (int i = 0; i < cam.n_caminos; i++) {
        const struct cam_camino *q = &cam.caminos[i];
        dice("  camino %d: interfaz %u, variante %u, extremo %02X, %s, paquete %04X (%u octetos), intervalo %u", i, q->interfaz, q->variante, q->extremo,
             q->granel ? "a granel" : "isócrono", q->paquete, q->octetos, q->intervalo);
    }
    if (cam.modos_fuera || cam.caminos_fuera) dice("  (no han cabido %u modos y %u caminos)", cam.modos_fuera, cam.caminos_fuera);
    dice("  velocidad %u, interfaz de control %u, de flujo %u, extremo a granel %02X", info.velocidad, info.control, info.flujo, info.granel);
    dice_hex("  descriptor", desc, l);
}

static long control(int tipo, int peticion, int valor, int indice, uint8_t *d, int n)
{
    return SC(SYS_CAM_CONTROL, cam_k | tipo << 8 | peticion << 16, (long)((uint64_t)(uint16_t)valor | (uint64_t)(uint16_t)indice << 16 | (uint64_t)n << 32), (long)d);
}

/* Con poca luz [UVC 1.1, 4.2.2.1.3, «Auto-Exposure Priority»]: con la exposición automática, la cámara puede
 * alargar la de cada imagen para que se vea más clara, y entonces da menos por segundo de las que dijo (la del
 * ASUS GL553VD, de noche, 7,5 en vez de 30: la prueba Camara-1); o dejar el ritmo como está y que la imagen
 * salga más oscura. Lo elige quien la usa: que 1, más clara; 0, más fluida; 2, solo preguntar. Lo que queda (1
 * o 0), o -1 si la cámara no tiene ese mando. (Con m) */
#define CT_AE_PRIORIDAD 0x03
static int poca_luz(int que)
{
    uint8_t b[4] = { 0 };
    int indice;
    if (!hay_camara || !cam.terminal_camara || !(cam.mandos_camara & 4)) return -1;
    indice = cam.terminal_camara << 8 | info.control;
    if (que == 0 || que == 1) {
        b[0] = (uint8_t)que;
        if (control(0x21, 0x01, CT_AE_PRIORIDAD << 8, indice, b, 1) < 0) dice("la cámara no acepta la prioridad de exposición %d", que);
    }
    b[0] = 0;
    if (control(0xA1, 0x81, CT_AE_PRIORIDAD << 8, indice, b, 1) < 1) return -1;
    if (que == 0 || que == 1) dice("con poca luz: %s (prioridad de exposición %u)", b[0] ? "más clara, aunque dé menos imágenes por segundo" : "más fluida, aunque se vea más oscura", b[0]);
    return b[0] ? 1 : 0;
}

/* Los mandos de la imagen [UVC 1.5, 4.2.2.3: el brillo (PU_BRIGHTNESS_CONTROL, 0x02: dos octetos con
 * signo), el contraste (0x03) y la saturación (0x07: sin signo)], de la unidad de proceso de la cámara (a su
 * interfaz de control). De cada uno: si lo tiene (bmControls, y GET_INFO dice que se lee y se cambia y que no lo
 * lleva un automático), su mínimo, su máximo, el de serie, el paso y el de ahora. (Con m) */
static const uint8_t PU_MANDO[CM_N] = { 0x02, 0x03, 0x07 }, PU_BIT[CM_N] = { 0, 1, 3 }, PU_CON_SIGNO[CM_N] = { 1, 0, 0 };
static const char *const PU_NOMBRE[CM_N] = { "brillo", "contraste", "saturación" };
static int lee_mando(int i, int peticion, int32_t *v)
{
    uint8_t b[2] = { 0, 0 };
    if (control(0xA1, peticion, PU_MANDO[i] << 8, cam.unidad_proceso << 8 | info.control, b, 2) < 2) return -1;
    uint32_t x = (uint32_t)b[0] | (uint32_t)b[1] << 8;
    *v = PU_CON_SIGNO[i] ? (int32_t)(int16_t)x : (int32_t)x;
    return 0;
}
static void lee_mandos(void)
{
    char t[300];
    size_t k = 0;
    memset(&mandos, 0, sizeof mandos);
    for (int i = 0; i < CM_N; i++) {
        struct cs_mando *x = &mandos.m[i];
        uint8_t inf = 0;
        if (!hay_camara || !cam.unidad_proceso || !(cam.mandos_proceso >> PU_BIT[i] & 1)) continue;
        /* GET_INFO: el bit 0, se lee; el 1, se cambia; el 2, ahora lo lleva un automático (si no lo contesta, se prueba igual) */
        if (control(0xA1, 0x86, PU_MANDO[i] << 8, cam.unidad_proceso << 8 | info.control, &inf, 1) == 1 && ((inf & 3) != 3 || (inf & 4))) continue;
        if (lee_mando(i, 0x82, &x->min) || lee_mando(i, 0x83, &x->max) || lee_mando(i, 0x87, &x->serie) || lee_mando(i, 0x81, &x->ahora)) continue;
        if (lee_mando(i, 0x84, &x->paso) || x->paso <= 0) x->paso = 1;
        if (x->min >= x->max) continue;
        if (x->serie < x->min) x->serie = x->min;
        if (x->serie > x->max) x->serie = x->max;
        x->hay = 1;
    }
    for (int i = 0; i < CM_N; i++) {
        const struct cs_mando *x = &mandos.m[i];
        if (x->hay) k += (size_t)snprintf(t + k, sizeof t - k, "%s%s de %d a %d (de serie %d, de %d en %d), ahora %d", k ? "; " : "", PU_NOMBRE[i], x->min, x->max, x->serie,
                                          x->paso, x->paso, x->ahora);
        else k += (size_t)snprintf(t + k, sizeof t - k, "%s%s, no", k ? "; " : "", PU_NOMBRE[i]);
        if (k >= sizeof t) k = sizeof t - 1;
    }
    dice("  los mandos de la imagen (la unidad de proceso %u, sus mandos %06X): %s", cam.unidad_proceso, cam.mandos_proceso, t);
}
/* pone el mando i a v (dentro de lo que deja, en su paso); 0 bien, -1 si no lo tiene. (Con m) */
static int pon_mando(int i, int32_t v)
{
    struct cs_mando *x;
    uint8_t b[2];
    if (i < 0 || i >= CM_N || !mandos.m[i].hay) return -1;
    x = &mandos.m[i];
    if (v < x->min) v = x->min;
    if (v > x->max) v = x->max;
    v = x->min + (v - x->min) / x->paso * x->paso;
    b[0] = (uint8_t)v; b[1] = (uint8_t)((uint32_t)v >> 8);
    if (control(0x21, 0x01, PU_MANDO[i] << 8, cam.unidad_proceso << 8 | info.control, b, 2) < 0) dice("la cámara no acepta %s %d", PU_NOMBRE[i], v);
    if (lee_mando(i, 0x81, &x->ahora)) x->ahora = v;
    dice("  %s: %d (pedido %d)", PU_NOMBRE[i], x->ahora, v);
    return 0;
}

/* el compañero de USB 3 del extremo de esa variante: la ráfaga, el
 * multiplicador y los octetos por intervalo (0 si no lo hay) */
static void companero(uint8_t interfaz, uint8_t variante, uint8_t extremo, unsigned *rafaga, unsigned *mult, unsigned *octetos)
{
    size_t o = 0, n = info.descriptor < sizeof desc ? info.descriptor : sizeof desc;
    int aqui = 0, este = 0;
    *rafaga = *mult = *octetos = 0;
    while (o + 2 <= n && desc[o] >= 2 && o + desc[o] <= n) {
        const uint8_t *x = desc + o;
        if (x[1] == 4 && x[0] >= 9) { aqui = x[2] == interfaz && x[3] == variante; este = 0; }
        else if (x[1] == 5 && x[0] >= 7) este = aqui && x[2] == extremo;
        else if (x[1] == 0x30 && x[0] >= 6 && este) {
            *rafaga = x[2] & 15; *mult = x[3] & 3; *octetos = (unsigned)x[4] | (unsigned)x[5] << 8;
            return;
        }
        o += x[0];
    }
}

/* juntar lo que llega a granel: cada envío lleva su cabecera solo al
 * principio; si no ha cabido en una lectura, lo que sigue son datos */
static uint32_t gr_falta;           /* lo que queda del envío a medias */
static uint8_t gr_cab, gr_fin;      /* la cabecera del envío a medias (sin su «fin de trama») y si lo llevaba */
static int paquete_granel(const uint8_t *p, size_t n)
{
    static uint8_t t[32768 + 16];
    if (!gr_falta) {
        if (n >= 2 && carga_granel > n && n >= 32768) {
            /* sigue en la lectura siguiente: el fin de trama, si lo lleva, es del final */
            if (n > sizeof t) n = sizeof t;
            memcpy(t, p, n);
            gr_fin = t[1] & 2;
            gr_cab = (uint8_t)(t[1] & ~2);
            t[1] = gr_cab;
            gr_falta = carga_granel - (uint32_t)n;
            return cam_juntador_paquete(&junta, t, n);
        }
        return cam_juntador_paquete(&junta, p, n);
    }
    if (n > sizeof t - 2) n = sizeof t - 2;
    int ultimo = n >= gr_falta || n < 32768;
    t[0] = 2;
    t[1] = (uint8_t)(gr_cab | (ultimo ? gr_fin : 0));
    memcpy(t + 2, p, n);
    gr_falta = ultimo ? 0 : gr_falta - (uint32_t)n;
    return cam_juntador_paquete(&junta, t, n + 2);
}

/* el hilo que recoge: los paquetes, las tramas */
static void *recoge(void *nada)
{
    static uint8_t b[65536];
    uint64_t dicho_ns = ns();
    (void)nada;
    for (;;) {
        if (ns() - dicho_ns > 5000000000ull) {
            /* cada 5 s, cómo va (para el taller) */
            dicho_ns = ns();
            pthread_mutex_lock(&m);
            unsigned dec = ritmo_t0 && dicho_ns > ritmo_t0 ? (unsigned)((uint64_t)(ultima_num - ritmo_n0) * 10000000000ull / (dicho_ns - ritmo_t0)) : 0;
            dice("  va: %u tramas buenas, %u rotas; %u paquetes (%u vacíos, %u con la cabecera mal, %u con error); tramas cortas %u, largas %u; %u,%u por segundo (dijo %u)",
                 ultima_num, rotas, junta.cuenta.paquetes, junta.cuenta.vacios, junta.cuenta.cabeceras_malas, junta.cuenta.con_error, junta.cuenta.cortas,
                 junta.cuenta.largas, dec / 10, dec % 10, modo.por_segundo);
            ritmo_t0 = dicho_ns; ritmo_n0 = ultima_num;
            pthread_mutex_unlock(&m);
        }
        pthread_mutex_lock(&m);
        int fin = parar_hilo;
        pthread_mutex_unlock(&m);
        if (fin) break;
        long r = SC(SYS_CAM_RECIBE, (long)b, sizeof b, 100);
        if (r == -EINTR) continue;
        if (r < 0) {
            /* el núcleo la ha apagado (se ha quitado el permiso, el programa ha acabado, se ha desenchufado) */
            pthread_mutex_lock(&m);
            if (!parar_hilo) {
                dice("la cámara se ha apagado desde el núcleo (%ld)", r);
                encendida = 0;
                pthread_cond_broadcast(&hay_trama);
            }
            pthread_mutex_unlock(&m);
            break;
        }
        size_t o = 0;
        while (o + 2 <= (size_t)r) {
            unsigned n = (unsigned)b[o] | (unsigned)b[o + 1] << 8;
            o += 2;
            int x;
            if (n == 0xFFFF) {
                /* aquí se ha perdido algo: la trama a medias no vale */
                if (junta.empezada) junta.rota = 1;
                continue;
            }
            if (o + n > (size_t)r) break;
            x = es_granel ? paquete_granel(b + o, n) : cam_juntador_paquete(&junta, b + o, n);
            o += n;
            if (x == CAM_ROTA) {
                pthread_mutex_lock(&m);
                rotas++;
                pthread_mutex_unlock(&m);
            } else if (x == CAM_TRAMA) {
                pthread_mutex_lock(&m);
                long l = -1;
                if (modo.formato == CF_MJPEG) {
                    if (cam_mjpeg_entera(junta.trama, junta.largo)) l = cam_mjpeg_con_tablas(junta.trama, junta.largo, ultima, cabe_trama);
                } else if (junta.largo <= cabe_trama) {
                    memcpy(ultima, junta.trama, junta.largo);
                    l = (long)junta.largo;
                }
                if (l > 0) {
                    ultima_n = (uint32_t)l;
                    ultima_num++;
                    ultima_ns = ns();
                    pthread_cond_broadcast(&hay_trama);
                } else
                    rotas++;
                pthread_mutex_unlock(&m);
            }
        }
    }
    return NULL;
}

/* apaga (con m): el hilo, el núcleo, la memoria */
static void apaga(const char *por)
{
    if (dueno < 0) return;
    int estaba = encendida;
    parar_hilo = 1;
    SC(SYS_CAM_APAGAR, 0, 0, 0);
    pthread_mutex_unlock(&m);
    pthread_join(hilo, NULL);
    pthread_mutex_lock(&m);
    encendida = 0;
    dueno = -1;
    free(sitio[0]); free(sitio[1]); free(ultima);
    sitio[0] = sitio[1] = ultima = NULL;
    pthread_cond_broadcast(&hay_trama);
    dice("apagada (%s%s): %u tramas, %u rotas; %u paquetes (%u vacíos, %u con la cabecera mal, %u con error)", por, estaba ? "" : "; ya lo estaba", ultima_num, rotas,
         junta.cuenta.paquetes, junta.cuenta.vacios, junta.cuenta.cabeceras_malas, junta.cuenta.con_error);
}

/* enciende para el programa del descriptor fd (con m). CE_... */
static int enciende(int fd, uint32_t ancho, uint32_t alto, uint32_t por_segundo, uint32_t pref)
{
    struct ucred quien;
    socklen_t lq = sizeof quien;
    struct cam_pedido pide = { (uint16_t)ancho, (uint16_t)alto, (uint16_t)por_segundo, (uint8_t)(pref > 2 ? CAM_MEJOR_MJPEG : pref) };
    struct cam_eleccion e;
    struct cam_trato t, dicho;
    uint8_t neg[64];
    long r;

    if (dueno >= 0) return dueno == fd ? CE_BIEN : CE_OCUPADA;
    mira_camara();
    if (!hay_camara) return CE_SIN_CAMARA;
    vuelca_camara();
    if (cam_elige(&cam, &pide, &e) != 0) { dice("la cámara no tiene ningún modo que se sepa usar"); return CE_FALLO; }
    memset(&quien, 0, sizeof quien);
    if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &quien, &lq) < 0 || quien.pid <= 0) return CE_FALLO;
    /* 1. el permiso del usuario para ese programa: antes de decirle nada a la cámara */
    pthread_mutex_unlock(&m);
    r = SC(SYS_CAM_PERMISO, quien.pid, 60000, 0);
    pthread_mutex_lock(&m);
    if (r != 1) {
        dice("el proceso %d no tiene permiso (%ld)", (int)quien.pid, r);
        return r == -ETIMEDOUT ? CE_SIN_RESPUESTA : CE_DENEGADO;
    }
    if (dueno >= 0) return CE_OCUPADA;
    /* [0.17, H17-9 a] la pregunta puede tardar hasta 60 s sin el cerrojo: la
     * cámara puede haber cambiado (otra enchufada, otra desenchufada): se
     * mira otra vez y se elige otra vez, con la de ahora */
    mira_camara();
    if (!hay_camara) return CE_SIN_CAMARA;
    if (cam_elige(&cam, &pide, &e) != 0) { dice("la cámara no tiene ningún modo que se sepa usar"); return CE_FALLO; }
    /* 2. el trato: se le dice lo que se quiere, contesta con lo que da, y se cierra */
    const struct cam_modo *mo = &cam.modos[e.modo];
    memset(&t, 0, sizeof t);
    t.formato = mo->formato; t.tamano = mo->tamano; t.ritmo = e.ritmo;
    size_t l = cam_trato_escribe(neg, sizeof neg, cam.version, &t);
    if (!l) return CE_FALLO;
    dice_hex("  el trato, lo pedido", neg, l);
    if (control(0x21, 0x01, 0x0100, mo->interfaz, neg, (int)l) < 0) { dice("la cámara no acepta el trato (probe)"); return CE_FALLO; }
    r = control(0xA1, 0x81, 0x0100, mo->interfaz, neg, (int)l);
    if (r < 26 || cam_trato_lee(neg, (size_t)r, &dicho) != 0) { dice("la cámara no contesta al trato (%ld)", r); return CE_FALLO; }
    dice_hex("  el trato, lo que contesta", neg, (size_t)r);
    if (dicho.formato != mo->formato || dicho.tamano != mo->tamano) {
        /* da otro modo: el suyo, si se conoce */
        int k, otro = -1;
        for (k = 0; k < cam.n_modos; k++)
            if (cam.modos[k].interfaz == mo->interfaz && cam.modos[k].formato == dicho.formato && cam.modos[k].tamano == dicho.tamano) otro = k;
        if (otro < 0 || (cam.modos[otro].clase == CAM_CRUDO && strcmp(cam.modos[otro].letras, "YUY2"))) { dice("la cámara contesta con un modo que no se sabe usar"); return CE_FALLO; }
        mo = &cam.modos[otro];
    }
    if (control(0x21, 0x01, 0x0200, mo->interfaz, neg, (int)r) < 0) { dice("la cámara no cierra el trato (commit)"); return CE_FALLO; }
    /* 3. el camino */
    int k, camino = -1;
    for (k = 0; k < cam.n_caminos; k++)
        if (cam.caminos[k].granel && cam.caminos[k].interfaz == mo->interfaz && cam.caminos[k].extremo == info.granel) camino = k;
    es_granel = camino >= 0;
    if (!es_granel) camino = cam_camino_para(&cam, mo->interfaz, dicho.paquete_max);
    if (camino < 0) { dice("la cámara no tiene por dónde mandar el vídeo"); return CE_FALLO; }
    const struct cam_camino *c = &cam.caminos[camino];
    unsigned rafaga, mult, octetos;
    companero(c->interfaz, c->variante, c->extremo, &rafaga, &mult, &octetos);
    /* 4. la memoria de las tramas */
    /* [0.17, H17-9 b] en 64 bits: 46341 x 46341 x 2 no cabe en 32 */
    uint64_t esperado64 = mo->clase == CAM_CRUDO ? (uint64_t)mo->ancho * mo->alto * 2 : 0;
    if (esperado64 > MAX_TRAMA) { dice("una trama de %llu octetos no cabe (como mucho %u)", (unsigned long long)esperado64, (unsigned)MAX_TRAMA); return CE_FALLO; }
    uint32_t esperado = (uint32_t)esperado64;
    cabe_trama = dicho.trama_max;
    if (cabe_trama < esperado) cabe_trama = esperado;
    if (cabe_trama < 65536) cabe_trama = 65536;
    if (cabe_trama > MAX_TRAMA) cabe_trama = MAX_TRAMA;
    if (esperado > cabe_trama) return CE_FALLO;
    cabe_trama += CAM_TABLAS_LARGO + 64;
    sitio[0] = malloc(cabe_trama); sitio[1] = malloc(cabe_trama); ultima = malloc(cabe_trama);
    if (!sitio[0] || !sitio[1] || !ultima) {
        free(sitio[0]); free(sitio[1]); free(ultima);
        sitio[0] = sitio[1] = ultima = NULL;
        return CE_FALLO;
    }
    cam_juntador_prepara(&junta, sitio[0], sitio[1], cabe_trama - CAM_TABLAS_LARGO - 64, esperado);
    gr_falta = 0;
    carga_granel = dicho.paquete_max;
    /* 5. encender: lo hace el núcleo, y solo con el permiso */
    r = SC(SYS_CAM_ENCENDER,
           (long)((uint64_t)cam_k | (uint64_t)(es_granel ? 0 : c->variante) << 8 | (uint64_t)c->extremo << 16 | (uint64_t)c->paquete << 24 | (uint64_t)c->intervalo << 40
                  | (uint64_t)rafaga << 48 | (uint64_t)mult << 56),
           (long)octetos, quien.pid);
    if (r < 0) {
        dice("el núcleo no la enciende (%ld)", r);
        free(sitio[0]); free(sitio[1]); free(ultima);
        sitio[0] = sitio[1] = ultima = NULL;
        return r == -EACCES ? CE_DENEGADO : r == -EBUSY ? CE_OCUPADA : r == -ENODEV ? CE_SIN_CAMARA : CE_FALLO;
    }
    modo.ancho = mo->ancho; modo.alto = mo->alto;
    modo.formato = mo->clase == CAM_MJPEG ? CF_MJPEG : CF_YUY2;
    modo.por_segundo = dicho.ritmo ? 10000000u / dicho.ritmo : 0;
    ultima_n = 0; ultima_num = 0; rotas = 0;
    parar_hilo = 0;
    encendida = 1;
    dueno = fd;
    if (pthread_create(&hilo, NULL, recoge, NULL) != 0) {
        SC(SYS_CAM_APAGAR, 0, 0, 0);
        encendida = 0; dueno = -1;
        free(sitio[0]); free(sitio[1]); free(ultima);
        sitio[0] = sitio[1] = ultima = NULL;
        return CE_FALLO;
    }
    dice("encendida para el proceso %d: %s a %u x %u, %u por segundo; %s, %u octetos por %s", (int)quien.pid, modo.formato == CF_MJPEG ? "MJPEG" : "YUY2",
         modo.ancho, modo.alto, modo.por_segundo, es_granel ? "a granel" : "isócrono", es_granel ? dicho.paquete_max : c->octetos, es_granel ? "envío" : "microtrama");
    dice("  la cámara pide %u octetos por microtrama y da tramas de hasta %u; camino: variante %u, extremo %02X, paquete %04X, intervalo %u (USB 3: ráfaga %u, mult %u, %u)",
         dicho.paquete_max, dicho.trama_max, c->variante, c->extremo, c->paquete, c->intervalo, rafaga, mult, octetos);
    {
        int luz = poca_luz(2);
        dice("  con poca luz: %s (el terminal de la cámara, %u; sus mandos, %06X)",
             luz < 0 ? "la cámara no deja elegir" : luz ? "la cámara baja el ritmo para dar más luz a cada imagen (prioridad de exposición 1)" : "la cámara no baja el ritmo (prioridad de exposición 0)",
             cam.terminal_camara, cam.mandos_camara);
    }
    lee_mandos();
    ritmo_t0 = ns(); ritmo_n0 = 0;
    return CE_BIEN;
}

/* ---------------------------------------------------------------- los programas */
static int todo(int fd, const void *b, size_t n)
{
    const uint8_t *p = b;
    while (n) {
        ssize_t r = send(fd, p, n, MSG_NOSIGNAL);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return -1;
        p += r; n -= (size_t)r;
    }
    return 0;
}

static int responde(int fd, uint32_t orden, int estado, const void *d, uint32_t n, const void *d2, uint32_t n2)
{
    struct cs_respuesta r = { orden, estado, n + n2, 0 };
    if (todo(fd, &r, sizeof r)) return -1;
    if (n && todo(fd, d, n)) return -1;
    if (n2 && todo(fd, d2, n2)) return -1;
    return 0;
}

static void *atiende(void *arg)
{
    int fd = (int)(intptr_t)arg;
    struct cs_pedido p;
    uint8_t *copia = NULL;
    uint32_t cabe = 0;
    for (;;) {
        size_t o = 0;
        while (o < sizeof p) {
            ssize_t r = recv(fd, (uint8_t *)&p + o, sizeof p - o, 0);
            if (r < 0 && errno == EINTR) continue;
            if (r <= 0) goto fuera;
            o += (size_t)r;
        }
        if (p.orden == CO_ESTADO) {
            struct cs_estado e;
            memset(&e, 0, sizeof e);
            pthread_mutex_lock(&m);
            mira_camara();
            if (hay_camara) {
                e.hay = 1;
                e.fabricante = info.fabricante; e.producto = info.producto;
                memcpy(e.nombre, info.nombre, sizeof e.nombre);
                for (int i = 0; i < cam.n_modos && e.n_modos < CS_MAX_MODOS; i++) {
                    const struct cam_modo *q = &cam.modos[i];
                    if (q->clase == CAM_CRUDO && strcmp(q->letras, "YUY2")) continue;
                    struct cs_modo *s = &e.modos[e.n_modos++];
                    s->ancho = q->ancho; s->alto = q->alto;
                    s->formato = q->clase == CAM_MJPEG ? CF_MJPEG : CF_YUY2;
                    uint32_t ps = q->ritmo_min ? 10000000u / q->ritmo_min : 0;
                    s->por_segundo = (uint8_t)(ps > 255 ? 255 : ps);
                }
            }
            e.encendida = dueno >= 0;
            e.tuya = dueno == fd;
            e.usuario = (uint32_t)getuid();
            e.elegida = (uint32_t)cam_k;
            pthread_mutex_unlock(&m);
            if (responde(fd, p.orden, CE_BIEN, &e, sizeof e, NULL, 0)) goto fuera;
        } else if (p.orden == CO_ENCENDER) {
            pthread_mutex_lock(&m);
            int r = enciende(fd, p.a & 0xFFFF, p.a >> 16, p.b, p.c);
            struct cs_encendida en = modo;
            pthread_mutex_unlock(&m);
            if (responde(fd, p.orden, r, &en, r == CE_BIEN ? sizeof en : 0, NULL, 0)) goto fuera;
        } else if (p.orden == CO_APAGAR) {
            pthread_mutex_lock(&m);
            if (dueno == fd) apaga("lo pide el programa");
            pthread_mutex_unlock(&m);
            if (responde(fd, p.orden, CE_BIEN, NULL, 0, NULL, 0)) goto fuera;
        } else if (p.orden == CO_POCA_LUZ) {
            uint32_t v = 0;
            int r = CE_APAGADA;
            pthread_mutex_lock(&m);
            if (dueno == fd && encendida) {
                int luz = poca_luz(p.a > 2 ? 2 : (int)p.a);
                r = luz < 0 ? CE_PEDIDO : CE_BIEN;
                v = luz > 0;
            }
            pthread_mutex_unlock(&m);
            if (responde(fd, p.orden, r, &v, r == CE_BIEN ? sizeof v : 0, NULL, 0)) goto fuera;
        } else if (p.orden == CO_CAMARAS) {
            struct cs_camaras cs;
            struct cam_info i;
            memset(&cs, 0, sizeof cs);
            pthread_mutex_lock(&m);
            mira_camara();
            for (int k = 0; k < CS_MAX_CAMARAS; k++)
                if (info_de(k, &i)) {
                    struct cs_camara *x = &cs.c[cs.n++];
                    x->fabricante = i.fabricante; x->producto = i.producto; x->indice = (uint32_t)k;
                    memcpy(x->nombre, i.nombre, sizeof x->nombre);
                    x->nombre[sizeof x->nombre - 1] = 0;
                }
            cs.elegida = (uint32_t)cam_k;
            pthread_mutex_unlock(&m);
            if (responde(fd, p.orden, CE_BIEN, &cs, sizeof cs, NULL, 0)) goto fuera;
        } else if (p.orden == CO_ELIGE) {
            struct cam_info i;
            int r = CE_BIEN;
            pthread_mutex_lock(&m);
            if (dueno >= 0) r = CE_OCUPADA;
            else if (p.a >= CS_MAX_CAMARAS || !info_de((int)p.a, &i)) r = CE_SIN_CAMARA;
            else if ((int)p.a != cam_k) {
                cam_k = (int)p.a;
                hay_camara = 0;
                mira_camara();
                dice("elegida la cámara %d («%s»)", cam_k, info.nombre);
            }
            pthread_mutex_unlock(&m);
            if (responde(fd, p.orden, r, NULL, 0, NULL, 0)) goto fuera;
        } else if (p.orden == CO_MANDOS || p.orden == CO_MANDO) {
            struct cs_mandos x;
            int r = CE_APAGADA;
            pthread_mutex_lock(&m);
            if (dueno == fd && encendida) {
                r = CE_BIEN;
                if (p.orden == CO_MANDO && pon_mando((int)p.a, (int32_t)p.b)) r = CE_PEDIDO;
            }
            x = mandos;
            pthread_mutex_unlock(&m);
            if (responde(fd, p.orden, r, &x, r == CE_BIEN ? sizeof x : 0, NULL, 0)) goto fuera;
        } else if (p.orden == CO_TRAMA) {
            struct cs_trama t;
            struct timespec hasta;
            int estado = 0;
            uint32_t n = 0, ms = p.b > 2000 ? 2000 : p.b;
            clock_gettime(CLOCK_REALTIME, &hasta);
            hasta.tv_sec += ms / 1000;
            hasta.tv_nsec += (long)(ms % 1000) * 1000000L;
            if (hasta.tv_nsec >= 1000000000L) { hasta.tv_sec++; hasta.tv_nsec -= 1000000000L; }
            pthread_mutex_lock(&m);
            while (dueno == fd && encendida && (ultima_num == p.a || !ultima_n)) {
                if (pthread_cond_timedwait(&hay_trama, &m, &hasta) != 0) break;
            }
            if (dueno != fd) estado = CE_APAGADA;
            else if (!encendida) { estado = CE_APAGADA; apaga("la ha apagado el núcleo"); }
            else if (ultima_num != p.a && ultima_n) {
                if (ultima_n > cabe) {
                    uint8_t *x = realloc(copia, ultima_n);
                    if (x) { copia = x; cabe = ultima_n; }
                }
                if (ultima_n <= cabe) {
                    memcpy(copia, ultima, ultima_n);
                    n = ultima_n;
                    t.numero = ultima_num; t.ancho = modo.ancho; t.alto = modo.alto; t.formato = modo.formato;
                    t.ns = ultima_ns; t.rotas = rotas; t.reserva = 0;
                    estado = 1;
                }
            }
            pthread_mutex_unlock(&m);
            if (estado == 1) {
                if (responde(fd, p.orden, 1, &t, sizeof t, copia, n)) goto fuera;
            } else if (responde(fd, p.orden, estado, NULL, 0, NULL, 0)) goto fuera;
        } else if (responde(fd, p.orden, CE_PEDIDO, NULL, 0, NULL, 0))
            goto fuera;
    }
fuera:
    pthread_mutex_lock(&m);
    if (dueno == fd) apaga("el programa se ha ido");
    clientes--;
    pthread_mutex_unlock(&m);
    close(fd);
    free(copia);
    return NULL;
}

static void al_acabar(int s) { (void)s; acabar = 1; }

int main(int argc, char **argv)
{
    struct sockaddr_un d;
    struct sigaction sa;
    int i, e;
    long r;

    for (i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--serie")) por_serie = 1;
    setvbuf(stdout, NULL, _IOLBF, 0);
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = al_acabar;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    r = SC(SYS_CAM_APUNTA, 0, 0, 0);
    if (r < 0) {
        fprintf(stderr, "CAMARAD: no se puede ser el servicio de la cámara (%ld): ¿ya hay uno, o no lo ha lanzado el sistema?\n", r);
        return 1;
    }
    e = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (e < 0 || bind(e, (struct sockaddr *)&d, cam_enchufe(&d)) < 0 || listen(e, 4) < 0) {
        fprintf(stderr, "CAMARAD: no se puede abrir el enchufe del servicio (%s)\n", strerror(errno));
        return 1;
    }
#ifndef CAM_ANFITRION
    /* ya está apuntado y con su enchufe: no hace falta ser administrador para nada más */
    if (getuid() == 0) {
        gid_t ninguno = USUARIO_SIN_NADA;
        if (setgroups(1, &ninguno) < 0 || setgid(USUARIO_SIN_NADA) < 0 || setuid(USUARIO_SIN_NADA) < 0 || getuid() == 0 || geteuid() == 0) {
            fprintf(stderr, "CAMARAD: no se ha podido dejar de ser administrador (%s): no se sigue\n", strerror(errno));
            return 1;
        }
    }
#endif
    pthread_mutex_lock(&m);
    mira_camara();
    pthread_mutex_unlock(&m);
    dice("en marcha (usuario %d)%s", (int)getuid(), hay_camara ? "" : "; sin cámara que se entienda");
    while (!acabar) {
        int c = accept4(e, NULL, NULL, SOCK_CLOEXEC);
        if (c < 0) {
            if (errno == EINTR) continue;
            usleep(100000);
            continue;
        }
        pthread_mutex_lock(&m);
        int caben = clientes < MAX_CLIENTES;
        if (caben) clientes++;
        pthread_mutex_unlock(&m);
        pthread_t h;
        pthread_attr_t at;
        pthread_attr_init(&at);
        pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        if (!caben || pthread_create(&h, &at, atiende, (void *)(intptr_t)c) != 0) {
            if (caben) {
                pthread_mutex_lock(&m);
                clientes--;
                pthread_mutex_unlock(&m);
            }
            close(c);
        }
        pthread_attr_destroy(&at);
    }
    pthread_mutex_lock(&m);
    apaga("el servicio acaba");
    pthread_mutex_unlock(&m);
    return 0;
}
