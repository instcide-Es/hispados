/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/programas/wddm/wddmd.c - WDDMD: el servicio que carga un driver
 * de gráficos de Windows (WDDM) del fabricante (docs/64/HISPA-64.md,
 * sección 75).
 *
 * Dentro de Hispa-64 (etapas W1 y W2; lo lanza el núcleo con «wddm=...»):
 *   WDDMD --servicio DRIVER[,ANCHOxALTO][,prueba][,apagar][,charla][,jaula][,seco|secoacpi][,sigue[=N]][,sondeo][,sinmsi]
 *     lee /DRIVER.SYS y /DRIVER.INF (o los de /casa/drivers), se apunta
 *     (llamada 640: queda enjaulado), carga el driver y lo arranca. Con un
 *     driver «de solo pantalla» toma la pantalla de Hispa-64 y atiende los
 *     cambios de modo; con uno completo (con 3D), solo lo arranca y dice
 *     hasta dónde llega. Lo dicho, a WDDM.TXT.
 * En un Linux (el banco de pruebas y los informes):
 *   wddmd --prueba                     las pruebas de lo nuestro, sin driver ni tarjeta
 *   wddmd --mira[=todo] DRIVER.sys     solo lee el driver: qué pide de Windows y qué falta
 *   wddmd DRIVER.sys [DRIVER.inf]      (root) lo arranca con la tarjeta y pinta la carta de ajuste
 *   wddmd --seco FAB:APA:SUBSIS[:REV[:acpi]] DRIVER.sys DRIVER.inf
 *                                      lo arranca con una tarjeta de mentira, sin nada detrás
 *     --modo ANCHOxALTO   el modo que se deja puesto (si no, 1024x768)
 *     --charla[=2|3]      cuenta cada paso (2: y lo que dice el propio driver; 3: y cada reserva de memoria)
 *     --ultimas N         al acabar, las últimas N llamadas del driver a Windows, por orden
 *     --vigila[=2|3]      con la memoria vigilada: qué toca el driver de lo que se le da
 *     --informe ARCHIVO   lo dicho, también a un archivo
 *     --espera            al acabar, se queda con la imagen puesta
 * Como /init de un disco de arranque en memoria (el banco): monta /proc,
 * /sys y /dev, y lee las opciones de la línea del núcleo (wddm.modo=…,
 * wddm.charla=…, wddm.seco=…); el driver, en /driver.sys y /driver.inf.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <pthread.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/reboot.h>
#include <signal.h>
#include "wd.h"
#include "nt.h"

void wd_a_archivo(const char *ruta);

/* los modos que se pueden pedir: el mayor, 8192x8192 (256 MB de carta) */
#define MODO_MIN 16u
#define MODO_MAX 8192u

/* La carta de ajuste: ocho barras de color arriba, un degradado abajo y un
 * marco blanco. La prueba mira estos mismos colores en la captura. */
static const uint32_t barras[8] = { 0xFFFFFF, 0xFFFF00, 0x00FFFF, 0x00FF00, 0xFF00FF, 0xFF0000, 0x0000FF, 0x202020 };
static void carta(uint32_t *px, unsigned an, unsigned al)
{
    for (unsigned y = 0; y < al; y++) for (unsigned x = 0; x < an; x++) {
        uint32_t c;
        if (x < 4 || y < 4 || x >= an - 4 || y >= al - 4) c = 0xFFFFFF;
        else if (y < al * 3 / 4) c = barras[x * 8 / an];
        else { unsigned g = x * 255 / (an - 1); c = g << 16 | g << 8 | g; }
        px[y * an + x] = 0xFF000000u | c;
    }
}

/* una línea de .inf sin el comentario (desde un «;» fuera de comillas) ni
 * los espacios de los lados */
static char *inf_limpia(char *s)
{
    int comillas = 0;
    for (char *p = s; *p; p++) { if (*p == '"') comillas = !comillas; else if (*p == ';' && !comillas) { *p = 0; break; } }
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s); while (e > s && strchr(" \t\r\n", e[-1])) *--e = 0;
    return s;
}
static char *inf_seccion(char *p)                    /* «[Nombre]» → «Nombre»; si no, NULL */
{
    if (*p != '[') return NULL;
    char *q = strchr(p, ']'); if (!q) return NULL;
    *q = 0; p++; while (*p == ' ' || *p == '\t') p++;
    char *e = p + strlen(p); while (e > p && (e[-1] == ' ' || e[-1] == '\t')) *--e = 0;
    return p;
}
static int hex4(const char *p, unsigned *v)
{
    unsigned r = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i]; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return -1;
        r = r << 4 | (unsigned)d;
    }
    *v = r; return 0;
}
/* Los IDs PCI de la tarjeta, SOLO de las secciones de modelos: las que nombra
 * [Manufacturer] («%Fabricante% = Modelos, NTamd64...» da «Modelos» y
 * «Modelos.NTamd64...»), en sus líneas «Descripción = Instalación,
 * PCI\VEN_xxxx&DEV_yyyy...». Un PCI\VEN_ en un comentario, en [Strings] o en
 * cualquier otra sección no cuenta. */
/* Con (bf, ba) distintos de cero: solo si ESA tarjeta está entre los modelos. */
static int ids_del_inf(const char *inf, unsigned *fab, unsigned *apa, unsigned bf, unsigned ba)
{
    FILE *f = wd_abre(inf); if (!f) return -1;
    static char modelos[32][128]; int nm = 0, en = 0, r = -1;
    char l[1024];
    while (fgets(l, sizeof l, f)) {
        char *p = inf_limpia(l), *s = inf_seccion(p);
        if (s) { en = !strcasecmp(s, "Manufacturer"); continue; }
        char *eq = en ? strchr(p, '=') : NULL;
        if (!eq) continue;
        char *campo[9]; int nc = 0;
        for (char *q = eq + 1; q && nc < 9; nc++) { campo[nc] = q; q = strchr(q, ','); if (q) *q++ = 0; }
        for (int i = 0; i < nc; i++) campo[i] = inf_limpia(campo[i]);
        if (!*campo[0]) continue;
        if (nm < 32) snprintf(modelos[nm++], sizeof modelos[0], "%s", campo[0]);
        for (int i = 1; i < nc && nm < 32; i++) if (*campo[i]) snprintf(modelos[nm++], sizeof modelos[0], "%s.%s", campo[0], campo[i]);
    }
    rewind(f); en = 0;
    while (r && nm && fgets(l, sizeof l, f)) {
        char *p = inf_limpia(l), *s = inf_seccion(p);
        if (s) { en = 0; for (int i = 0; i < nm; i++) if (!strcasecmp(s, modelos[i])) en = 1; continue; }
        char *eq = en ? strchr(p, '=') : NULL, *coma = eq ? strchr(eq, ',') : NULL;
        if (!coma) continue;
        char *v = strcasestr(coma, "PCI\\VEN_"), *d = v ? strcasestr(v, "&DEV_") : NULL;
        unsigned vf, va;
        if (d && d == v + 12 && !hex4(v + 8, &vf) && !hex4(d + 5, &va) && (!bf || (vf == bf && va == ba))) { *fab = vf; *apa = va; r = 0; }
    }
    fclose(f); return r;
}

/* Con la máquina ya puesta: quién es la tarjeta (de su configuración PCI:
 * la revisión, la clase, el subsistema) para el PnP de mentira, y el
 * registro que su instalador dejaría para ese modelo (del .inf). */
int wd_tarjeta(const char *servicio, const char *inf, unsigned bus, unsigned df)
{
    unsigned char c[0x40]; memset(c, 0, sizeof c);
    maq->conf_lee(0, c, 0x40);
    unsigned fab = c[0] | c[1] << 8, apa = c[2] | c[3] << 8, rev = c[8], clase = c[0x0B] << 8 | c[0x0A];
    unsigned subsis = c[0x2C] | c[0x2D] << 8 | c[0x2E] << 16 | (unsigned)c[0x2F] << 24;
    ntio_pci(bus, df, fab, apa, subsis, rev, clase);
    ntio_bus_explora();
    reg_prepara(servicio);
    wd_di("la tarjeta: %04X:%04X, revisión %02X, clase %04X, subsistema %04X:%04X", fab, apa, rev, clase, subsis & 0xFFFF, subsis >> 16);
    if (!inf) return 0;
    char modelo[160]; int n = reg_inf(inf, fab, apa, subsis, modelo, sizeof modelo);
    if (n <= 0) { n = nt_registro_inf(inf); if (n >= 0) wd_di("del .inf: %d valores del registro (los de «HKR» sueltos)", n); }
    return n;
}

/* si el driver no acaba un paso en su tiempo: se dice en cuál, se guarda y se sale */
static int vigia_s; static struct imagen *im_plazo;
static volatile int plazo_parado;                       /* (el driver está en marcha a propósito: no cuenta como paso que no acaba) */
static void pide_parar(int s) { dx_pide_parar = 1; }
static void *hilo_plazo(void *x)
{
    for (int i = 0; i < vigia_s;) { sleep(1); if (!plazo_parado) i++; }
    wd_di("SE HA PASADO EL TIEMPO (%d s) en el paso «%s»: el driver no vuelve", vigia_s, wd_paso);
    if (im_plazo) pe_ultimas(im_plazo, 40);
    wd_guarda();
    nt_hilos_dice();                                     /* dónde está cada hilo: quién espera a qué */
    wd_guarda();
    if (im_plazo) pe_usadas(im_plazo);
    wd_guarda();
    if (maq && maq->guarda) wd640(19, 1, 0, 0, 0);
    _exit(4);
    return NULL;
}

/* ---- el servicio, dentro de Hispa-64 (etapa W1) ----
 * «WDDMD --servicio DRIVER[,ANCHOxALTO][,prueba][,apagar][,charla]» (lo
 * lanza el núcleo con «wddm=...»), o sin nada: lo de /WDDM.CFG (una línea
 * igual). El driver, /DRIVER.SYS y /DRIVER.INF de la unidad, o los de la
 * carpeta «drivers» de la casa (/casa/drivers).
 * Por orden: se leen los archivos, se apunta (y queda ENJAULADO: ni
 * administrador ni archivos ni red; solo su tarjeta), carga el driver, lo
 * arranca, pone el modo, toma la pantalla y se queda mandándole al driver
 * lo que cambia y atendiendo los cambios de modo que pida Ajustes. */
static void mayus(char *d, size_t cabe, const char *s)
{
    size_t i = 0;
    for (; s[i] && i + 1 < cabe; i++) d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}
static int nombre_vale(const char *s)
{
    size_t n = strlen(s);
    if (!n || n > 8) return 0;
    for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-')) return 0;
    return 1;
}
/* ---- [W10] la salida a la pantalla, con reintentos acotados ----
 * «La salida» es lo que hace que se vea la pantalla de Hispa-64 por el driver: poner el modo, tomar (o cambiar) la
 * superficie del núcleo y pintarla entera. Si falla (el driver no pone el modo, no pinta, una presentación no acaba),
 * se vuelve a intentar con pausas que crecen; a la cuarta seguida que falla, el servicio se rinde: para el driver
 * (StopDevice: deja la tarjeta) y le pide al núcleo que la pantalla vuelva a la del firmware (el modo seguro). Cuenta
 * igual al arrancar (la primera salida), al volver al modo de antes tras un cambio que no sale, y si deja de pintar
 * en marcha. Un modo pedido que el driver no admite no es un fallo de la salida (se dice que no a quien lo pidió).
 * Una que sale bien pone la cuenta a cero. */
#define SALIDA_INTENTOS 4
static const unsigned salida_pausa[SALIDA_INTENTOS] = { 0, 250, 750, 1500 };   /* ms antes del intento 2.º, 3.º y 4.º */
struct salida { int seguidos; unsigned long fallos, recuperadas; int rendida; };
/* tras cada intento (contando primero el de ahora): 0 ha ido bien; > 0, los ms que esperar antes de otro; -1, rendirse */
static int salida_decide(struct salida *s, int bien)
{
    if (s->rendida) return -1;
    if (bien) { if (s->seguidos) s->recuperadas++; s->seguidos = 0; return 0; }
    s->fallos++; s->seguidos++;
    if (s->seguidos >= SALIDA_INTENTOS) { s->rendida = 1; return -1; }
    return (int)salida_pausa[s->seguidos];
}
static int falla_adrede, falla_cambio;                   /* (las pruebas) «fallasalida=N», «fallacambio=N»: las N siguientes salidas fallan a propósito */
static unsigned nucleo_an, nucleo_al;                    /* la medida de la superficie que tiene ahora el núcleo (0: aún no la ha dado) */
static long pide_superficie(unsigned an, unsigned al, long paginas)
{
    long v = wd640(12, an, al, paginas, 0);
    if (!(v < 0 && v > -4096)) { nucleo_an = an; nucleo_al = al; }
    return v;
}
/* un intento: el modo, la superficie (páginas: lo que reservar la primera vez) y pintarla entera. 0 bien */
static int salida_pon(unsigned an, unsigned al, long paginas, const uint32_t **px, const char **por)
{
    if (falla_adrede > 0) { falla_adrede--; *por = "un fallo a propósito (las pruebas)"; return -1; }
    if (dx_pon_modo(an, al)) { *por = "el driver no pone el modo"; return -1; }
    if (!*px || nucleo_an != an || nucleo_al != al) {    /* (la misma medida: no se le vuelve a pedir; el escritorio no tiene que recolocarse) */
        long v = pide_superficie(an, al, paginas);
        if (v < 0 && v > -4096) { *por = "el núcleo no da la pantalla"; return -1; }
        *px = (const uint32_t *)v;
    }
    if (dx_pinta(*px, an, al, an * 4, 0, 0, (int)an, (int)al)) { *por = "el driver no la pinta"; return -1; }
    return 0;
}
/* la salida a an x al con sus reintentos; «ya» = 1 si viene de un fallo que aún no se ha contado. 0 bien, -1 rendido */
static int salida(struct salida *s, unsigned an, unsigned al, long paginas, const uint32_t **px, int ya, const char *por_ya)
{
    int d = ya ? salida_decide(s, 0) : 0;
    if (ya) wd_di("la salida a %ux%u falla (%s): intento %d de %d", an, al, por_ya, s->seguidos, SALIDA_INTENTOS);
    for (;;) {
        if (d < 0) { wd_di("la salida a %ux%u: %d intentos seguidos sin poder: se deja", an, al, SALIDA_INTENTOS); return -1; }
        if (d > 0) usleep((useconds_t)d * 1000);
        const char *por = "";
        int bien = !salida_pon(an, al, paginas, px, &por);
        int antes = s->seguidos;
        d = salida_decide(s, bien);
        if (bien) { if (antes) wd_di("la salida a %ux%u: bien al intento %d de %d (%lu fallos y %lu recuperadas hasta ahora)", an, al, antes + 1, SALIDA_INTENTOS, s->fallos, s->recuperadas); return 0; }
        wd_di("la salida a %ux%u falla (%s): intento %d de %d", an, al, por, s->seguidos, SALIDA_INTENTOS);
    }
}
/* rendirse: el driver deja la tarjeta y la pantalla vuelve a la del firmware */
static void salida_rendida(struct salida *s)
{
    wd_di("RENDIDO: la salida por el driver no va (%lu fallos): se para el driver y la pantalla vuelve al modo seguro (la del firmware)", s->fallos);
    dx_para();
    long r = wd640(25, 0, 0, 0, 0);
    wd_di(r == 0 ? "la pantalla ha vuelto a la del firmware" : "el núcleo no ha vuelto a la pantalla del firmware (%ld: no la tenía el driver, o no la hay)", r);
}
/* las pruebas de la política (wddmd --prueba) */
static int sa_prueba(void)
{
    int mal = 0;
#define MIRA(c, t) do { if (c) wd_di("  bien: %s", t); else { wd_di("  MAL: %s", t); mal++; } } while (0)
    struct salida s; memset(&s, 0, sizeof s);
    int a = salida_decide(&s, 0), b = salida_decide(&s, 1);
    MIRA(a == 250 && b == 0 && s.seguidos == 0 && s.recuperadas == 1, "la salida: un fallo y luego bien (espera 250 ms, se recupera y la cuenta vuelve a cero)");
    memset(&s, 0, sizeof s);
    int r[4]; for (int i = 0; i < 4; i++) r[i] = salida_decide(&s, 0);
    MIRA(r[0] == 250 && r[1] == 750 && r[2] == 1500 && r[3] == -1 && s.rendida && salida_decide(&s, 1) == -1,
         "la salida: cuatro fallos seguidos (pausas de 250, 750 y 1500 ms; 2,5 s en total) y se rinde; rendida, no vuelve");
    memset(&s, 0, sizeof s);
    salida_decide(&s, 0); salida_decide(&s, 0); salida_decide(&s, 1); int c = salida_decide(&s, 0);
    MIRA(c == 250 && s.seguidos == 1 && s.fallos == 3, "la salida: lo que cuenta son los fallos SEGUIDOS (dos, uno bien, y otro: empieza de nuevo)");
#undef MIRA
    return mal;
}

static void *hilo_guarda(void *x)
{
    for (;;) { sleep(2); wd_guarda(); }
    return NULL;
}
static int servicio(const char *modo_)
{
    char modo[256] = "", nombre[16] = "", sys[64], inf[64], may[16];
    unsigned an = 0, al = 0; int progreso = 0, prueba = 0, mira_jaula = 0, en_seco = 0, prueba_acpi = 0, prueba_hilos = 0, sigue = 0; unsigned sigue_s = 0;
    if (modo_ && *modo_) snprintf(modo, sizeof modo, "%s", modo_);
    else {
        FILE *f = fopen("/WDDM.CFG", "r");
        if (f) { if (!fgets(modo, sizeof modo, f)) modo[0] = 0; fclose(f); }
        modo[strcspn(modo, "\r\n")] = 0;
    }
    for (char *p = strtok(modo, ","); p; p = strtok(NULL, ",")) {
        if (!*nombre && nombre_vale(p)) snprintf(nombre, sizeof nombre, "%s", p);
        else if (!strcmp(p, "prueba")) prueba = 1;
        else if (!strcmp(p, "jaula")) mira_jaula = 1;
        else if (!strcmp(p, "secoacpi")) en_seco = 2;     /* lo mismo, y con el ACPI de un portátil de dos gráficas, de mentira (los hijos, _ROM, _DSM) */
        else if (!strcmp(p, "seco")) en_seco = 1;         /* sin tarjeta: una GTX 1050 de portátil de mentira (para probar la memoria de prueba sin el equipo) */
        else if (!strcmp(p, "charla")) wd_charla = 1;
        else if (!strcmp(p, "charla2")) wd_charla = 2;
        else if (!strcmp(p, "sinmsi")) dx_sin_msi = 1;     /* [W3] sin las interrupciones por mensaje: se llama a la rutina del driver cada milisegundo, como antes */
        else if (!strcmp(p, "sondeo")) dx_sondeo = 1;      /* [W3] con las interrupciones de verdad, además se sondea cada cuarto de segundo (y se cuenta si había trabajo sin aviso) */
        else if (!strncmp(p, "sigue", 5)) { sigue = 1; sigue_s = p[5] == '=' ? (unsigned)atoi(p + 6) : 0; }   /* [W3] el driver completo se queda en marcha: N segundos, o hasta que se apague el equipo */
        else if (!strcmp(p, "hilos")) prueba_hilos = 1;    /* (las pruebas) con el driver ya en marcha, dónde está cada hilo (lo que se dice si un paso no acaba) */
        else if (!strcmp(p, "acpi")) prueba_acpi = 1;      /* (las pruebas) los pedidos de ACPI que haría un driver de portátil */
        else if (!strncmp(p, "fallasalida=", 12)) falla_adrede = atoi(p + 12);   /* [W10] (las pruebas) las N primeras salidas fallan a propósito */
        else if (!strncmp(p, "fallacambio=", 12)) falla_cambio = atoi(p + 12);   /* [W10] (las pruebas) al primer cambio de modo, las N salidas siguientes fallan */
        else if (!strcmp(p, "progreso")) progreso = 1;     /* [W10] (las pruebas) al driver «solo pantalla» de Red Hat: que avise al acabar cada presentación */
        else if (strchr(p, 'x')) sscanf(p, "%ux%u", &an, &al);
    }
    wd_di("WDDMD de Hispa-64: el servicio de los drivers de gráficos del fabricante (los de Windows)");
    if (!*nombre) { wd_di("no se ha dicho qué driver («wddm=DRIVER» o /WDDM.CFG)"); return 2; }
    mayus(may, sizeof may, nombre);
    /* dónde está el driver: en la unidad (/DRIVER.SYS), o donde los deja el usuario, la carpeta «drivers» de su
     * casa (/casa/drivers/DRIVER.SYS: un driver grande no cabe en la unidad, que es memoria) */
    static const char *const sitios[] = { "/%s.%s", "/casa/drivers/%s.%s", "/casa/DRIVERS/%s.%s" };
    int donde = -1;
    for (int i = 0; i < 3 && donde < 0; i++) { snprintf(sys, sizeof sys, sitios[i], may, "SYS"); if (!wd_precarga(sys)) donde = i; }
    if (donde < 0) { wd_di("no está el driver %s.SYS ni en la unidad ni en /casa/drivers", may); return 2; }
    snprintf(inf, sizeof inf, sitios[donde], may, "INF");
    wd_di("el driver: %s", sys);
    int con_inf = !wd_precarga(inf);
    if (!con_inf) wd_di("no está %s: sin su .inf no se sabe para qué tarjetas es ni su registro", inf);
    uint64_t memoria = (uint64_t)sysconf(_SC_PHYS_PAGES) * 4096;
    /* nada abierto más que la salida (lo que quede abierto se podría leer y escribir desde la jaula) */
    syscall(436 /* close_range */, 3, ~0u, 0);
    /* --- desde aquí, enjaulado --- */
    if (maq_hispa_apunta()) return 1;
    maq->memoria = memoria;
    wd_di("enjaulado: sin administrador, sin archivos ni red; del equipo, solo su tarjeta (sin IOMMU, el DMA de la tarjeta no está acotado)");
    if (mira_jaula) {
        /* (las pruebas) lo que ya no se puede: abrir un archivo, un socket, otro programa, y volver a ser el administrador */
        errno = 0; int fd = open("/SALUDO.TXT", O_RDONLY); int e1 = errno;
        errno = 0; int sk = socket(AF_INET, SOCK_STREAM, 0); int e2 = errno;
        errno = 0; pid_t h = fork(); int e3 = errno; if (h == 0) _exit(0);
        errno = 0; int su = setuid(0); int e4 = errno;
        wd_di("jaula: abrir un archivo: %s; un socket: %s; otro proceso: %s; volver a administrador: %s; soy el usuario %u",
              fd < 0 && e1 == EPERM ? "no se deja" : "SE DEJA (MAL)", sk < 0 && e2 == EPERM ? "no se deja" : "SE DEJA (MAL)",
              h < 0 && e3 == EPERM ? "no se deja" : "SE DEJA (MAL)", su < 0 && e4 == EPERM ? "no se deja" : "SE DEJA (MAL)", (unsigned)getuid());
    }
    pthread_t hg; pthread_create(&hg, NULL, hilo_guarda, NULL);
    nt_inicia();
    struct imagen im;
    if (pe_carga(sys, &im, nt_busca, 0)) { wd_di("%s: %s", sys, pe_error); goto mal; }
    wd_di("driver %s: %zu KB en memoria; pide %d funciones de Windows; tenemos %d, faltan %d",
          im.nombre, im.tam >> 10, im.n_imp, im.n_imp - im.n_faltan, im.n_faltan);
    nt_imagen2(&im);
    if (en_seco) {
        size_t arena = 64u << 20; while (arena < im.tam * 2 && arena < (512u << 20)) arena <<= 1;
        if (maq_seca(0x10DE, 0x1C8D, 0x15E01043, 0xA1, arena)) goto mal;
        maq->guarda = maq_hispa_guarda; maq->memoria = memoria;
        if (en_seco == 2) { maq_seca_acpi(); nt_acpi_aparato(); }
        snprintf(may, sizeof may, "%s", nombre);
        wd_tarjeta(may, con_inf ? inf : NULL, 1, 0);
        goto arranca;
    }
    /* la tarjeta: la primera de pantalla que esté entre los modelos del .inf */
    int bdf = -1; unsigned fab = 0, apa = 0, clase = 0, n_tarj = 0;
    for (int k = 0; k < 16; k++) {
        unsigned f, a, c, f2, a2; int b = maq_hispa_tarjeta(k, &f, &a, &c);
        if (b < 0) break;
        n_tarj++;
        int es = con_inf && !ids_del_inf(inf, &f2, &a2, f, a);
        wd_di("tarjeta de pantalla %02X:%02X.%X: %04X:%04X (clase %04X)%s", b >> 8, (b >> 3) & 31, b & 7, f, a, c, es ? ": es de este driver" : "");
        if (es && bdf < 0) { bdf = b; fab = f; apa = a; clase = c; }
    }
    if (bdf < 0) { snprintf(dx_resumen, sizeof dx_resumen, "ninguna de las %u tarjetas de pantalla del equipo es de este driver", n_tarj); goto mal; }
    size_t arena = 64u << 20;
    while (arena < im.tam * 2 && arena < (512u << 20)) arena <<= 1;
    if (maq_hispa(bdf, arena)) goto mal;
    (void)fab; (void)apa; (void)clase;
    snprintf(may, sizeof may, "%s", nombre);
    wd_tarjeta(may, con_inf ? inf : NULL, (unsigned)bdf >> 8, (unsigned)bdf & 0xFF);
    nt_acpi_aparato();
    if (prueba_acpi) nt_acpi_prueba();
    if (progreso) { nt_registro_pon("UsePresentProgress", 1); wd_di("se le pide al driver que avise al acabar cada presentación (UsePresentProgress = 1)"); }

arranca:
    im_plazo = &im; pe_im = &im; vigia_s = 150; nt_hilo_clase("el del arranque (el que llama al driver: DriverEntry, AddDevice, StartDevice, StopDevice)"); pthread_t hp; pthread_create(&hp, NULL, hilo_plazo, NULL);
    int r = dx_arranca(&im, may);
    if (r == 1) {                                        /* un driver completo (con 3D): la etapa W2 */
        r = wd_completo(&im, may, con_inf ? inf : NULL);
        pe_usadas(&im);
        nt_reg_resumen();
        nt_acpi_resumen(); dx_memoria_resumen();
        wd_di("RESUMEN: %s: %s", im.nombre, dx_resumen);
        wd_guarda();
        if (!r && sigue) {                               /* [W3] en marcha: N segundos (las pruebas) o hasta que se pida parar (SIGTERM: al apagar) */
            struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = pide_parar; sigaction(SIGTERM, &a, NULL); sigaction(SIGINT, &a, NULL);
            if (!sigue_s) wd640(19, 0, 0, 0, 0);         /* (sin plazo: el servicio ya está listo; el arranque sigue) */
            plazo_parado = 1; wd_completo_sigue(dx_tarjeta, sigue_s); plazo_parado = 0;
        }
        if (!r) wd_completo_para();
        wd_di(r ? "MAL" : "LISTO");
        wd_guarda(); if (!(sigue && !sigue_s && !r)) wd640(19, r != 0, 0, 0, 0);
        return r ? 1 : 0;
    }
    if (r) { pe_usadas(&im); goto mal; }
    vigia_s = 100000000;                                 /* arrancado: el servicio se queda, sin plazo */
    if (prueba_hilos) { usleep(300000); nt_hilos_dice(); }

    static struct modo m[64]; int n = dx_modos(m, 64);
    char t[600] = ""; size_t k = 0;
    for (int i = 0; i < n && k + 16 < sizeof t; i++) k += (size_t)snprintf(t + k, sizeof t - k, "%s%ux%u", i ? ", " : "", m[i].ancho, m[i].alto);
    wd_di("los modos que ofrece el driver (%d): %s", n, t);
    if (!n) { snprintf(dx_resumen, sizeof dx_resumen, "el driver no ofrece ningún modo"); goto mal; }
    /* los que caben en la superficie (64 MB) y son de fiar; el mayor, para reservarla */
    static uint32_t pares[128]; int np = 0; size_t mayor = 0;
    for (int i = 0; i < n && np < 64; i++) {
        size_t oct = (size_t)m[i].ancho * m[i].alto * 4;
        if (m[i].ancho < 640 || m[i].alto < 480 || m[i].ancho > 4096 || m[i].alto > 2400) continue;
        pares[np * 2] = m[i].ancho; pares[np * 2 + 1] = m[i].alto; np++;
        if (oct > mayor) mayor = oct;
    }
    /* el modo: el pedido; si no, el que tenía la pantalla al arrancar; si no, 1024x768 */
    if (!an) { an = maq->pantalla_an; al = maq->pantalla_al; }
    int esta = 0; for (int i = 0; i < np; i++) esta |= pares[i * 2] == an && pares[i * 2 + 1] == al;
    if (!esta) { wd_di("el modo %ux%u no lo ofrece el driver: se pone 1024x768", an, al); an = 1024; al = 768; }
    char nom[96]; snprintf(nom, sizeof nom, "%s: %s", im.nombre, dx_resumen);
    wd640(16, (long)pares, np, (long)nom, 0);
    /* [W10] la primera salida, con sus reintentos (antes: si fallaba una vez, el servicio se acababa) */
    struct salida sal; memset(&sal, 0, sizeof sal);
    const uint32_t *px = NULL; long paginas = (long)((mayor + 4095) >> 12);
    if (salida(&sal, an, al, paginas, &px, 0, NULL)) {
        snprintf(dx_resumen, sizeof dx_resumen, "la primera salida a %ux%u no va (%d intentos)", an, al, SALIDA_INTENTOS);
        salida_rendida(&sal); goto mal;
    }
    wd_di("RESUMEN: %s: %s; modo %ux%u puesto; la pantalla de Hispa-64 sale por el driver", im.nombre, dx_resumen, an, al);
    wd_di("LISTO %u %u", an, al);
    {   /* [W3] el estado, para quien lo pida (el programa GPU): el driver, el modo y lo que el driver cuente de la tarjeta */
        char linea[300] = "", todo[512]; dx_estado(linea, sizeof linea, prueba_hilos);
        snprintf(todo, sizeof todo, "%s: la pantalla sale por el driver de Windows, a %ux%u; %s%s%s", im.nombre, an, al, linea, linea[0] ? "; " : "", dx_interrupciones());
        if (maq->estado) maq->estado(todo);
        wd_di("%s", dx_interrupciones());
        wd_di("%s", dx_vallas());
    }
    wd_guarda();
    wd640(19, 0, 0, 0, 0);
    if (prueba) {                                        /* las pruebas: un momento con la imagen, y fuera */
        for (int i = 0; i < 20; i++) { usleep(100000); dx_pinta(px, an, al, an * 4, 0, 0, (int)an, (int)al); }
        wd_di("%s", dx_vallas());
        dx_para(); wd_guarda(); return 0;
    }
    unsigned long pintadas = 0, cambios = 0;
    {   /* [W3] al apagar el equipo el núcleo manda la señal 15: se para el driver como es debido (StopDevice) */
        struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = pide_parar; sigaction(SIGTERM, &a, NULL);
    }
    for (;;) {
        if (dx_pide_parar) { wd_di("se ha pedido parar (el equipo se apaga): se para el driver"); wd_di("%s", dx_vallas()); dx_para(); wd_di("PARADO BIEN"); wd_guarda(); return 0; }
        uint32_t e[6] = { 0 };
        long q = wd640(13, (long)e, 500000000L, 0, 0);
        if (q < 0) { usleep(20000); continue; }
        if (q & 2) {                                     /* piden otro modo */
            unsigned na = e[4], nl = e[5]; long res = -22; const char *por = "";
            if (falla_cambio > 0) { falla_adrede = falla_cambio; falla_cambio = 0; }   /* (las pruebas) */
            /* el pedido, una vez: si el driver no lo admite, no es un fallo de la salida (se dice que no) */
            if (falla_adrede > 0) { falla_adrede--; por = "un fallo a propósito (las pruebas)"; }
            else if (dx_pon_modo(na, nl)) por = "el driver no pone ese modo";
            else {
                long v2 = pide_superficie(na, nl, 0);
                if (v2 < 0 && v2 > -4096) { res = v2; por = "el núcleo no da la pantalla con esa medida"; }
                else if (dx_pinta((const uint32_t *)v2, na, nl, na * 4, 0, 0, (int)na, (int)nl)) por = "el driver no la pinta";
                else { px = (const uint32_t *)v2; an = na; al = nl; res = 0; cambios++; salida_decide(&sal, 1); }
            }
            /* si no: al modo de antes, que ES la salida (con sus reintentos; un pedido que el driver ha aceptado y
             * luego no pinta ya cuenta como fallo de la salida) */
            int rendido = 0;
            if (res) {
                wd_di("cambio de modo a %ux%u: no se ha podido (%s): se vuelve a %ux%u", na, nl, por, an, al);
                int ya = strcmp(por, "el driver no pone ese modo") != 0;
                rendido = salida(&sal, an, al, 0, &px, ya, por) != 0;
            }
            wd640(14, rendido ? -19 : res, 0, 0, 0);
            if (rendido) { snprintf(dx_resumen, sizeof dx_resumen, "tras un cambio de modo, la salida no va"); salida_rendida(&sal); goto rendido_; }
            wd_di("cambio de modo a %ux%u: %s (ahora %ux%u; %lu cambios, %lu trozos pintados)", na, nl, res ? "NO se ha podido" : "hecho", an, al, cambios, pintadas);
            continue;
        }
        int x0 = 0, y0 = 0, x1 = (int)an, y1 = (int)al;
        if (q & 4) usleep(100000);                       /* la consola: todo, diez veces por segundo */
        else if (q & 1) {
            x0 = (int)e[0]; y0 = (int)e[1]; x1 = (int)e[2]; y1 = (int)e[3];
            if (x1 > (int)an) x1 = (int)an;
            if (y1 > (int)al) y1 = (int)al;
        } else continue;
        if (x0 >= x1 || y0 >= y1) continue;
        if (!dx_pinta(px, an, al, an * 4, x0, y0, x1, y1)) { pintadas++; if (sal.seguidos) salida_decide(&sal, 1); continue; }
        /* [W10] deja de pintar en marcha: la salida otra vez, con sus reintentos */
        if (salida(&sal, an, al, 0, &px, 1, "el driver no pinta")) { snprintf(dx_resumen, sizeof dx_resumen, "en marcha, la salida dejó de ir"); salida_rendida(&sal); goto rendido_; }
    }
rendido_:
    wd_di("RESUMEN: %s: se ha rendido: %s; %s", sys, dx_resumen, dx_vallas());
    wd_di("MAL");
    wd_guarda();
    return 1;
mal:
    wd_di("RESUMEN: %s: NO ha ido: %s", sys, dx_resumen[0] ? dx_resumen : pe_error);
    wd_di("MAL");
    wd_guarda();
    wd640(19, 1, 0, 0, 0);
    return 1;
}

int main(int argc, char **argv)
{
    const char *sys = NULL, *inf = NULL, *informe = NULL;
    const char *seco = NULL;
    /* (el banco: de /init de un Linux pelado, sin argumentos; en Hispa-64 el servicio también puede ser el proceso 1) */
    int mira = 0, espera = 0, soy_init = getpid() == 1 && argc == 1;
    unsigned an = 1024, al = 768;
    static char linea[2048];
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (soy_init) {
        mkdir("/proc", 0555); mkdir("/sys", 0555); mkdir("/dev", 0755);
        mount("proc", "/proc", "proc", 0, NULL); mount("sysfs", "/sys", "sysfs", 0, NULL); mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
        FILE *f = fopen("/proc/cmdline", "r"); if (f) { if (!fgets(linea, sizeof linea, f)) linea[0] = 0; fclose(f); }
        sys = "/driver.sys"; inf = "/driver.inf"; espera = 1;
        char *p;
        if ((p = strstr(linea, "wddm.modo="))) sscanf(p + 10, "%ux%u", &an, &al);
        if ((p = strstr(linea, "wddm.charla="))) wd_charla = atoi(p + 12);
        if ((p = strstr(linea, "wddm.seco="))) { static char s[64]; sscanf(p + 10, "%63s", s); seco = s; espera = 0; }
        if (strstr(linea, "wddm.vigila")) wd_vigila = 1;
    }
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--servicio")) return servicio(i + 1 < argc ? argv[i + 1] : NULL);
        else if (!strcmp(argv[i], "--prueba")) { nt_inicia(); int r = nt_prueba(); r += es_prueba(); r += dx_prueba(); r += sa_prueba(); wd_di("RESULTADO de --prueba: %s", r ? "MAL" : "bien"); return r != 0; }
        else if (!strcmp(argv[i], "--mira")) mira = 1;
        else if (!strcmp(argv[i], "--mira=todo")) mira = 2;
        else if (!strcmp(argv[i], "--espera")) espera = 1;
        else if (!strcmp(argv[i], "--seco") && i + 1 < argc) seco = argv[++i];
        else if (!strcmp(argv[i], "--ultimas") && i + 1 < argc) wd_ultimas = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--vigila")) wd_vigila = 1;
        else if (!strcmp(argv[i], "--vigila=2")) wd_vigila = 2;        /* y el bloque del procesador (lento: lo toca a cada momento) */
        else if (!strcmp(argv[i], "--vigila=3")) wd_vigila = 3;        /* y todos los accesos, sin juntar los repetidos */
        else if (!strncmp(argv[i], "--charla", 8)) wd_charla = argv[i][8] == '=' ? atoi(argv[i] + 9) : 1;
        else if (!strcmp(argv[i], "--modo") && i + 1 < argc) sscanf(argv[++i], "%ux%u", &an, &al);
        else if (!strcmp(argv[i], "--informe") && i + 1 < argc) informe = argv[++i];
        else if (!sys) sys = argv[i];
        else if (!inf) inf = argv[i];
    }
    if (!sys) { fprintf(stderr, "uso: wddmd [--mira] DRIVER.sys [DRIVER.inf] [--modo ANCHOxALTO] [--charla[=2]] [--informe ARCHIVO]\n"); return 2; }
    if (informe) wd_a_archivo(informe);
    wd_di("WDDMD de Hispa-64: cargar un driver de gráficos de Windows");

    struct imagen im;
    if (mira) {
        if (pe_carga(sys, &im, nt_busca, mira)) { wd_di("%s: %s", sys, pe_error); return 1; }
        wd_di("driver %s: %zu KB en memoria; pide %d funciones de Windows; tenemos %d (%d hechas y %d de compromiso), faltan %d",
              im.nombre, im.tam >> 10, im.n_imp, im.n_imp - im.n_faltan, im.n_imp - im.n_faltan - im.n_compromiso, im.n_compromiso, im.n_faltan);
        wd_di(im.n_faltan ? "RESUMEN: a este driver le faltan %d funciones para poder arrancar" : "RESUMEN: este driver tiene todo lo que pide para arrancar", im.n_faltan);
        return 0;
    }
    /* el modo pedido (de --modo o de wddm.modo=), con topes, antes de tocar
     * nada: la carta de ajuste se pinta en un búfer de ancho × alto × 4 */
    if (an < MODO_MIN || al < MODO_MIN || an > MODO_MAX || al > MODO_MAX) {
        wd_di("el modo %ux%u no vale: de %ux%u a %ux%u", an, al, MODO_MIN, MODO_MIN, MODO_MAX, MODO_MAX);
        pe_error = "modo que no vale"; goto mal;
    }
    nt_inicia();
    if (pe_carga(sys, &im, nt_busca, 0)) { wd_di("%s: %s", sys, pe_error); goto mal; }
    wd_di("driver %s: %zu KB en memoria; pide %d funciones de Windows; tenemos %d, faltan %d",
          im.nombre, im.tam >> 10, im.n_imp, im.n_imp - im.n_faltan, im.n_faltan);
    nt_imagen2(&im);

    unsigned fab = 0x1AF4, apa = 0x1050;
    char servicio[64]; snprintf(servicio, sizeof servicio, "%s", im.nombre);
    char *pt = strrchr(servicio, '.'); if (pt) *pt = 0;
    if (seco) {                                          /* sin tarjeta: una de mentira */
        unsigned sub = 0, rev = 0xA1; sscanf(seco, "%x:%x:%x:%x", &fab, &apa, &sub, &rev);
        size_t arena = 64u << 20; while (arena < im.tam * 2 && arena < (512u << 20)) arena <<= 1;
        if (maq_seca(fab, apa, sub, rev, arena)) goto mal;
        if (strstr(seco, ":acpi")) { maq_seca_acpi(); nt_acpi_aparato(); }   /* y con el ACPI de un portátil de dos gráficas, de mentira */
        wd_tarjeta(servicio, inf, 1, 0);
        im_plazo = &im; pe_im = &im; vigia_s = 120; nt_hilo_clase("el del arranque (el que llama al driver: DriverEntry, AddDevice, StartDevice, StopDevice)"); pthread_t hp; pthread_create(&hp, NULL, hilo_plazo, NULL);
    } else {
        if (inf && !ids_del_inf(inf, &fab, &apa, 0, 0)) wd_traza("del .inf: la tarjeta es la %04X:%04X", fab, apa);
        else if (inf) wd_di("del .inf: sin IDs PCI en sus secciones de modelos; se busca la %04X:%04X", fab, apa);
        if (maq_linux(fab, apa)) goto mal;
        wd_tarjeta(servicio, inf, 0, 0);
    }
    { int r = dx_arranca(&im, servicio);
      if (r == 1) { r = wd_completo(&im, servicio, inf); pe_usadas(&im); nt_reg_resumen(); nt_acpi_resumen(); dx_memoria_resumen(); wd_di("RESUMEN: %s: %s", im.nombre, dx_resumen); if (!r) wd_completo_para(); wd_di(r ? "MAL" : "LISTO"); if (soy_init) { sync(); reboot(RB_POWER_OFF); } return r ? 1 : 0; }
      if (r) { pe_usadas(&im); goto mal; } }

    struct modo m[64]; int n = dx_modos(m, 64);
    char t[600] = ""; size_t k = 0;
    for (int i = 0; i < n && k + 16 < sizeof t; i++) k += (size_t)snprintf(t + k, sizeof t - k, "%s%ux%u", i ? ", " : "", m[i].ancho, m[i].alto);
    wd_di("paso 5: los modos que ofrece el driver (%d): %s", n, t);
    if (!n) goto mal;

    /* dos cambios de modo: primero uno distinto y luego el pedido, para ver
     * que el driver cambia de resolución de verdad */
    unsigned otro_an = an == 800 ? 1024 : 800, otro_al = an == 800 ? 768 : 600;
    /* el búfer, del tamaño del mayor de los dos modos (los dos ya con tope) */
    size_t px_n = (size_t)an * al > (size_t)otro_an * otro_al ? (size_t)an * al : (size_t)otro_an * otro_al;
    uint32_t *px = malloc(px_n * 4);
    if (!px) { wd_di("sin memoria para la carta de ajuste (%zu octetos)", px_n * 4); goto mal; }
    wd_di("paso 6: poner %ux%u y pintar", otro_an, otro_al);
    if (!dx_pon_modo(otro_an, otro_al)) {
        carta(px, otro_an, otro_al);
        if (dx_pinta(px, otro_an, otro_al, otro_an * 4, 0, 0, (int)otro_an, (int)otro_al)) goto mal;
        usleep(200000);
    } else wd_di("  (sin %ux%u: se sigue)", otro_an, otro_al);
    wd_di("paso 7: cambiar a %ux%u y pintar la carta de ajuste", an, al);
    if (dx_pon_modo(an, al)) goto mal;
    carta(px, an, al);
    if (dx_pinta(px, an, al, an * 4, 0, 0, (int)an, (int)al)) goto mal;
    usleep(300000);
    wd_di("RESUMEN: %s: %s; modo %ux%u puesto y pintado por el driver", im.nombre, dx_resumen, an, al);
    wd_di("LISTO %u %u", an, al);
    if (espera) for (;;) pause();
    dx_para();
    return 0;
mal:
    wd_di("RESUMEN: %s: NO ha ido: %s", sys, dx_resumen[0] ? dx_resumen : pe_error);
    wd_di("MAL");
    if (soy_init && seco) { sync(); reboot(RB_POWER_OFF); }
    if (soy_init) for (;;) pause();
    return 1;
}
