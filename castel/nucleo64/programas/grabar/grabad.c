/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/grabad.c - GRABAD, el servicio de la grabadora
 * de CD, DVD y Blu-ray de Hispa-64 (docs/64/HISPA-64.md, sección 78).
 *
 * Lo lanza el núcleo cuando hay un lector ATAPI (optico64.cas): se apunta
 * (la 650), abre su enchufe de Unix («\0hispa-grabar») y deja de ser
 * administrador. Solo le llegan las unidades ópticas (la 652 solo va a
 * ellas), y las órdenes que cambian el disco solo pasan con el permiso del
 * usuario (la 653: el escritorio pregunta, con el texto que se escribe
 * aquí, lo que va a pasar). Con la lógica de mmc.c:
 *   - al empezar, qué unidad es y qué sabe grabar (INQUIRY, IDENTIFY
 *     PACKET DEVICE y GET CONFIGURATION), y qué disco tiene; con «--serie»
 *     lo cuenta todo para el taller (ARRANQUE.TXT), aunque no se grabe nada;
 *   - GO_ESTADO: la unidad, el disco y el trabajo de ahora (la barra);
 *   - GO_GRABAR: una imagen (el programa abre el archivo y pasa su
 *     descriptor: el servicio no puede abrir los archivos del usuario) en un
 *     disco vacío, de una vez, y luego leerlo y compararlo (SHA-256). Si el
 *     disco no está vacío, lo dice y no lo toca: ni pregunta;
 *   - GO_BORRAR: un regrabable (CD-RW, DVD-RW, DVD+RW, BD-RE);
 *   - GO_BANDEJA, GO_SECTORES (leer discos de datos: discofs.c, en el
 *     programa), GO_COMPRUEBA.
 * Un trabajo a la vez, en su hilo; mientras, quien pregunte recibe cómo va.
 *
 * Con -DGRAB_ANFITRION (las pruebas en Linux): las llamadas van a un núcleo
 * de mentira con la grabadora de mentira (grabar_anfitrion.c). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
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
#include <sys/stat.h>
#include <sys/un.h>
#include "graba64.h"
#include "mmc.h"

#ifdef GRAB_ANFITRION
long grabar_falso(long n, long a, long b, long c);
#define SC grabar_falso
#else
#define SC opt_sc
#endif

#define USUARIO_SIN_NADA 65534
#define MAX_CLIENTES 6

static int por_serie;
static mmc_unidad U;
static pthread_mutex_t m_unidad = PTHREAD_MUTEX_INITIALIZER;   /* la unidad (mmc.c no es de varios hilos) */
static pthread_mutex_t m_estado = PTHREAD_MUTEX_INITIALIZER;   /* E */
static struct gs_estado E;
static volatile int trabajando, clientes;
static uint64_t visto_ms;
static char id_ata[41];

static uint64_t ahora_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

static void di(const char *f, ...)
{
    char t[600], l[620];
    va_list a;
    int n;
    if (!por_serie) return;
    va_start(a, f);
    vsnprintf(t, sizeof t, f, a);
    va_end(a);
    /* [0.17] la línea entera en un solo write: con printf, musl la manda en
     * dos trozos (writev: el texto y el salto) y una línea del núcleo se
     * metía en medio («...de prueba noHispa-64 etapa 11: todo en orden.»,
     * con el lector de CD que trae el q35 de QEMU) */
    n = snprintf(l, sizeof l, "GRABAD: %s\n", t);
    if (n > (int)sizeof l - 1) { n = (int)sizeof l - 1; l[n - 1] = '\n'; }
    fflush(stdout);
    if (write(1, l, (size_t)n) < 0) { /* (nada que hacer) */ }
}

/* el transporte: la llamada 652 */
static int manda_k(void *yo, const uint8_t *cdb, int ncdb, int dir, void *datos, uint32_t largo, uint32_t plazo, uint32_t *hecho, uint8_t s[18])
{
    struct opt_orden o;
    long r;
    (void)yo;
    memset(&o, 0, sizeof o);
    o.lector = 0;
    o.dir = (uint8_t)dir;
    o.ncdb = (uint8_t)ncdb;
    o.largo = largo;
    o.plazo_ms = plazo;
    memcpy(o.cdb, cdb, (size_t)(ncdb > 16 ? 16 : ncdb));
    o.datos = (uint64_t)(uintptr_t)datos;
    r = SC(SYS_OPT_PAQUETE, 0, (long)&o, 0);
    *hecho = o.hecho;
    memcpy(s, o.sentido, 18);
    if (r == 0) return 0;
    if (r == 1) return 1;
    if (r == -EACCES || r == -EPERM) {
        /* el núcleo no la deja pasar: como si la unidad dijera «no se puede» */
        memset(s, 0, 18);
        s[0] = 0x70; s[2] = 5; s[7] = 10; s[12] = 0x20;
        di("el núcleo no deja pasar la orden %02X (%s)", cdb[0], r == -EACCES ? "sin permiso del usuario" : "nunca");
        return 1;
    }
    return -1;
}

/* ------------------------------------------------------------------ lo que se cuenta */
static void pon_unidad(void)
{
    pthread_mutex_lock(&m_estado);
    E.hay_unidad = 1;
    snprintf(E.fabricante, sizeof E.fabricante, "%s", U.info.fabricante);
    snprintf(E.modelo, sizeof E.modelo, "%s", U.info.modelo);
    snprintf(E.version, sizeof E.version, "%s", U.info.version);
    snprintf(E.id_ata, sizeof E.id_ata, "%s", id_ata);
    E.lee = U.info.lee;
    E.graba = U.info.graba;
    E.cd_sao = (uint32_t)U.info.cd_sao; E.cd_tao = (uint32_t)U.info.cd_tao;
    E.cd_buf = (uint32_t)U.info.cd_buf; E.dvdr_buf = (uint32_t)U.info.dvdr_buf;
    E.n_perfiles = (uint32_t)U.info.n_perfiles;
    memcpy(E.perfiles, U.info.perfiles, sizeof E.perfiles);
    E.usuario = (uint32_t)getuid();
    pthread_mutex_unlock(&m_estado);
}

static void pon_disco(const struct mmc_disco *d)
{
    pthread_mutex_lock(&m_estado);
    E.bandeja = (uint32_t)d->bandeja;
    E.perfil = d->perfil;
    snprintf(E.tipo, sizeof E.tipo, "%s", d->tipo ? d->tipo : "");
    E.estado = (uint32_t)d->estado;
    E.borrable = (uint32_t)d->borrable; E.sobrescribible = (uint32_t)d->sobrescribible;
    E.sin_formato = (uint32_t)d->sin_formato; E.con_datos = (uint32_t)d->con_datos; E.la_graba = (uint32_t)d->la_graba;
    E.libres = d->libres; E.usados = d->usados; E.sesiones = d->sesiones; E.pistas = d->pistas;
    snprintf(E.volumen, sizeof E.volumen, "%s", d->volumen);
    pthread_mutex_unlock(&m_estado);
}

static const char *bandeja_texto(int b)
{
    switch (b) {
    case MB_ABIERTA: return "la bandeja está abierta";
    case MB_SIN_DISCO: return "sin disco";
    case MB_PREPARANDOSE: return "el disco se está poniendo en marcha";
    case MB_CON_DISCO: return "con disco";
    }
    return "la unidad no contesta";
}

static const char *estado_texto(int e)
{
    switch (e) {
    case MD_VACIO: return "vacío";
    case MD_ABIERTO: return "con algo grabado y sin cerrar";
    case MD_CERRADO: return "grabado y cerrado";
    case MD_SOBRESCRIBIBLE: return "sobrescribible";
    }
    return "?";
}

static void cuenta_unidad(void)
{
    char t[300], p[400];
    unsigned k = 0;
    di("la unidad: «%s» (IDENTIFY); INQUIRY: «%s» «%s» versión «%s»", id_ata, U.info.fabricante, U.info.modelo, U.info.version);
    p[0] = 0;
    for (int i = 0; i < U.info.n_perfiles && k + 24 < sizeof p; i++)
        k += (unsigned)snprintf(p + k, sizeof p - k, "%s%04X %s", i ? ", " : "", U.info.perfiles[i], mmc_perfil_texto(U.info.perfiles[i]));
    di("GET CONFIGURATION: %d rasgos; los perfiles: %s", U.info.mmc_rasgos, p[0] ? p : "(ninguno)");
    mmc_clases_texto(U.info.lee, t, sizeof t);
    di("LEE: %s", t);
    mmc_clases_texto(U.info.graba, t, sizeof t);
    di("GRABA: %s", t);
    di("CD: pista a pista (TAO) %s, disco de una vez (SAO) %s, sin cortes (BUF) %s, de prueba %s; DVD-R: sin cortes %s, de prueba %s",
       U.info.cd_tao ? "sí" : "no", U.info.cd_sao ? "sí" : "no", U.info.cd_buf ? "sí" : "no", U.info.cd_prueba ? "sí" : "no",
       U.info.dvdr_buf ? "sí" : "no", U.info.dvdr_prueba ? "sí" : "no");
}

static void cuenta_disco(const struct mmc_disco *d)
{
    if (d->bandeja != MB_CON_DISCO) { di("el disco: %s", bandeja_texto(d->bandeja)); return; }
    di("el disco: %s (perfil %04X), %s%s%s%s; %u sesiones, %u pistas; caben %u sectores (%u MB); ocupa %u (%u MB)%s%s%s; esta unidad %s",
       d->tipo, d->perfil, estado_texto(d->estado), d->borrable ? ", regrabable" : "", d->sin_formato ? ", sin formatear" : "",
       d->con_datos ? ", con datos" : "", d->sesiones, d->pistas, d->libres, d->libres / 512, d->usados, d->usados / 512,
       d->volumen[0] ? "; volumen «" : "", d->volumen, d->volumen[0] ? "»" : "", d->la_graba ? "lo graba" : "no lo graba");
}

/* el disco otra vez (con m_unidad) */
static void mira(int contar)
{
    struct mmc_disco d;
    if (mmc_mira_disco(&U, &d) != MG_BIEN) d.bandeja = MB_NADA;
    pon_disco(&d);
    visto_ms = ahora_ms();
    if (contar) cuenta_disco(&d);
}

/* ------------------------------------------------------------------ el trabajo */
typedef struct { int tipo, fd; uint64_t tam; uint32_t flags; } trabajo;

static uint64_t ultimo_dicho;

static void progreso(void *yo, int fase, uint64_t h, uint64_t t)
{
    static const char *const fases[] = { "", "preparando", "grabando", "acabando y cerrando el disco", "comprobando", "borrando", "formateando" };
    (void)yo;
    pthread_mutex_lock(&m_estado);
    E.fase = (uint32_t)fase;
    E.hecho = h;
    E.total = t;
    pthread_mutex_unlock(&m_estado);
    if (ahora_ms() - ultimo_dicho >= 5000) {
        ultimo_dicho = ahora_ms();
        if (t > 65536) di("%s: %llu MB de %llu MB (%llu %%)", fase >= 0 && fase < 7 ? fases[fase] : "?", (unsigned long long)(h >> 20),
                         (unsigned long long)(t >> 20), (unsigned long long)(h * 100 / t));
        else di("%s...", fase >= 0 && fase < 7 ? fases[fase] : "?");
    }
}

static int lee_fd(void *yo, uint64_t desde, void *d, uint32_t n)
{
    int fd = *(int *)yo;
    uint8_t *p = d;
    while (n) {
        ssize_t r = pread(fd, p, n, (off_t)desde);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return -1;
        p += r;
        n -= (uint32_t)r;
        desde += (uint64_t)r;
    }
    return 0;
}

static void *hilo_trabajo(void *arg)
{
    trabajo *t = arg;
    uint8_t sha[32], sha2[32];
    char h1[65] = "", h2[65] = "";
    uint64_t t0 = ahora_ms();
    int r;
    pthread_mutex_lock(&m_unidad);
    ultimo_dicho = 0;
    U.forzar_tao = (t->flags & GG_TAO) != 0;
    U.velocidad = 0;
    if (t->flags & GG_DESPACIO) U.velocidad = (E.perfil >= 0x08 && E.perfil <= 0x0A) ? 706 : 2770;
    if (t->tipo == GT_GRABAR) {
        di("GRABAR: «%s», %llu octetos, en el %s", E.nombre, (unsigned long long)t->tam, E.tipo);
        r = mmc_graba(&U, lee_fd, &t->fd, t->tam, progreso, NULL, sha);
        if (r == MG_BIEN) sha256_hex(sha, h1);
        di("grabado: %s%s%s (%s; %u veces «espere»)", mmc_error_texto(r), U.motivo[0] ? " " : "", U.motivo, U.modo_usado, U.reintentos);
        SC(SYS_OPT_ACABA, 0, 0, 0);
        if (r == MG_BIEN && !(t->flags & GG_SIN_COMPROBAR)) {
            r = mmc_comprueba(&U, lee_fd, &t->fd, t->tam, progreso, NULL, sha2);
            sha256_hex(sha2, h2);
            di("comprobado: %s%s%s; SHA-256 de la imagen %s, del disco %s", mmc_error_texto(r), U.motivo[0] ? " " : "", U.motivo, h1, h2);
        }
    } else if (t->tipo == GT_BORRAR) {
        di("BORRAR el %s", E.tipo);
        r = mmc_borra(&U, progreso, NULL);
        SC(SYS_OPT_ACABA, 0, 0, 0);
        di("borrado: %s%s%s", mmc_error_texto(r), U.motivo[0] ? " " : "", U.motivo);
    } else {
        sha256_ctx c;
        static uint8_t b[65536];
        uint64_t k = 0;
        sha256_empieza(&c);
        while (k < t->tam) {
            uint32_t n = t->tam - k > sizeof b ? (uint32_t)sizeof b : (uint32_t)(t->tam - k);
            if (lee_fd(&t->fd, k, b, n)) break;
            sha256_suma(&c, b, n);
            k += n;
        }
        sha256_acaba(&c, sha);
        sha256_hex(sha, h1);
        r = mmc_comprueba(&U, lee_fd, &t->fd, t->tam, progreso, NULL, sha2);
        sha256_hex(sha2, h2);
        di("COMPROBAR: %s%s%s; SHA-256 de la imagen %s, del disco %s", mmc_error_texto(r), U.motivo[0] ? " " : "", U.motivo, h1, h2);
    }
    pthread_mutex_lock(&m_estado);
    E.acabado = 1;
    E.resultado = r;
    snprintf(E.motivo, sizeof E.motivo, "%s", U.motivo);
    snprintf(E.modo, sizeof E.modo, "%s", U.modo_usado);
    snprintf(E.sha_imagen, sizeof E.sha_imagen, "%s", h1);
    snprintf(E.sha_disco, sizeof E.sha_disco, "%s", h2);
    E.segundos = (uint32_t)((ahora_ms() - t0) / 1000);
    pthread_mutex_unlock(&m_estado);
    di("el trabajo ha acabado en %u s: %s", E.segundos, r == MG_BIEN ? (t->tipo == GT_GRABAR ? "GRABADO Y COMPROBADO: CORRECTO" : "BIEN") : mmc_error_texto(r));
    mira(1);
    pthread_mutex_unlock(&m_unidad);
    if (t->fd >= 0) close(t->fd);
    free(t);
    trabajando = 0;
    return NULL;
}

static int empieza(int tipo, int fd, uint64_t tam, uint32_t flags, const char *nombre)
{
    pthread_t h;
    pthread_attr_t at;
    trabajo *t = calloc(1, sizeof *t);
    if (!t) return GE_FALLO;
    t->tipo = tipo; t->fd = fd; t->tam = tam; t->flags = flags;
    pthread_mutex_lock(&m_estado);
    E.trabajo = (uint32_t)tipo;
    E.numero++;
    E.fase = MF_PREPARA;
    E.acabado = 0;
    E.resultado = 1;
    E.hecho = 0;
    E.total = tam;
    E.motivo[0] = 0; E.sha_imagen[0] = 0; E.sha_disco[0] = 0; E.modo[0] = 0;
    snprintf(E.nombre, sizeof E.nombre, "%s", nombre ? nombre : "");
    pthread_mutex_unlock(&m_estado);
    trabajando = 1;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&h, &at, hilo_trabajo, t) != 0) { trabajando = 0; free(t); pthread_attr_destroy(&at); return GE_FALLO; }
    pthread_attr_destroy(&at);
    return GE_BIEN;
}

/* ------------------------------------------------------------------ las peticiones */
/* [0.17, H17-8] todo lo pedido, aunque write lo dé a trozos (como todo() de camarad.c) */
static int todo(int fd, const void *d, size_t n)
{
    const uint8_t *p = d;
    while (n) {
        ssize_t k = write(fd, p, n);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return -1;
        p += k;
        n -= (size_t)k;
    }
    return 0;
}

static int responde(int fd, uint32_t orden, int estado, const void *d, uint32_t n)
{
    struct gs_respuesta r = { orden, estado, n, 0 };
    if (todo(fd, &r, sizeof r)) return -1;
    if (n && todo(fd, d, n)) return -1;
    return 0;
}

static int responde_texto(int fd, uint32_t orden, int estado, const char *t)
{
    return responde(fd, orden, estado, t, (uint32_t)strlen(t) + 1);
}

static void tamano(uint64_t n, char *t, unsigned cabe)
{
    if (n >= (1000ull << 20)) snprintf(t, cabe, "%.1f GB", (double)n / (1u << 30));
    else snprintf(t, cabe, "%llu MB", (unsigned long long)((n + (1u << 19)) >> 20));
}

/* ¿se puede grabar ahora? (con el disco recién mirado). GE_BIEN o GE_FALLO con el porqué en m */
static int se_puede(const struct mmc_disco *d, uint64_t tam, char *m, unsigned cabe)
{
    uint64_t sectores = (tam + 2047) / 2048;
    if (d->bandeja == MB_ABIERTA) { snprintf(m, cabe, "%s", mmc_error_texto(MG_BANDEJA)); return GE_FALLO; }
    if (d->bandeja == MB_PREPARANDOSE) { snprintf(m, cabe, "El disco se está poniendo en marcha. Espere unos segundos y vuelva a probar."); return GE_FALLO; }
    if (d->bandeja != MB_CON_DISCO) { snprintf(m, cabe, "No hay ningún disco en la grabadora. Meta un disco vacío."); return GE_FALLO; }
    if (!d->la_graba) { snprintf(m, cabe, "El disco es un %s: esta grabadora no puede grabarlo.", d->tipo); return GE_FALLO; }
    if (d->sobrescribible ? d->con_datos : d->estado != MD_VACIO) {
        snprintf(m, cabe, "El %s no está vacío%s%s%s. No se ha tocado.%s", d->tipo, d->volumen[0] ? " (tiene «" : "", d->volumen,
                 d->volumen[0] ? "»)" : "", d->borrable ? " Si quiere aprovecharlo, bórrelo antes con «Borrar el disco»." : " Meta un disco vacío.");
        return GE_FALLO;
    }
    if (d->libres && sectores > d->libres) {
        char a[32], b[32];
        tamano(tam, a, sizeof a);
        tamano((uint64_t)d->libres * 2048, b, sizeof b);
        snprintf(m, cabe, "La imagen (%s) no cabe en este %s (caben %s).", a, d->tipo, b);
        return GE_FALLO;
    }
    return GE_BIEN;
}

/* [0.17, H17-6] ¿sigue en la grabadora el disco por el que se preguntó? La
 * pregunta espera hasta 10 minutos: si mientras tanto se cambia el disco, lo
 * que se ha aceptado no vale para el nuevo. 1 si es el mismo (y lo de ahora, en d2) */
static int mismo_disco(const struct mmc_disco *d, struct mmc_disco *d2)
{
    pthread_mutex_lock(&m_unidad);
    if (mmc_mira_disco(&U, d2) != MG_BIEN) d2->bandeja = MB_NADA;
    pthread_mutex_unlock(&m_unidad);
    return d2->bandeja == d->bandeja && d2->perfil == d->perfil && d2->estado == d->estado && d2->usados == d->usados
           && d2->sesiones == d->sesiones && !strcmp(d2->volumen, d->volumen);
}

static const char CAMBIADO[] = "El disco de la grabadora ha cambiado mientras se preguntaba: no se ha hecho nada. Vuelva a pedirlo.";

static int pide_permiso(pid_t quien, const char *texto)
{
    char t[512];
    long r;
    memset(t, 0, sizeof t);
    snprintf(t, sizeof t, "%s", texto);
    di("se pide permiso al usuario para el proceso %d: «%s»", (int)quien, t);
    r = SC(SYS_OPT_PERMISO, quien, 600000, (long)t);
    di("el permiso: %s", r == 1 ? "sí" : r == -13 ? "no" : r == -110 ? "nadie contesta" : "fallo");
    if (r == 1) return GE_BIEN;
    if (r == -13) return GE_DENEGADO;
    if (r == -110) return GE_SIN_RESPUESTA;
    return GE_FALLO;
}

static void atiende(int fd, const struct gs_pedido *p, const char *datos, int fd_img)
{
    struct ucred quien;
    socklen_t lq = sizeof quien;
    char m[300], t[512], a[32];
    struct mmc_disco d;
    struct stat st;
    int r;
    if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &quien, &lq) < 0) quien.pid = 0;
    switch (p->orden) {
    case GO_ESTADO: {
        struct gs_estado e;
        if (!trabajando && (p->a == 1 || ahora_ms() - visto_ms > 1500)) {
            if (pthread_mutex_trylock(&m_unidad) == 0) { mira(p->a == 1); pthread_mutex_unlock(&m_unidad); }
        }
        pthread_mutex_lock(&m_estado);
        e = E;
        pthread_mutex_unlock(&m_estado);
        responde(fd, p->orden, GE_BIEN, &e, sizeof e);
        break;
    }
    case GO_GRABAR:
    case GO_COMPRUEBA:
        if (trabajando) { responde_texto(fd, p->orden, GE_OCUPADA, gr_error_texto(GE_OCUPADA)); break; }
        if (fd_img < 0 || fstat(fd_img, &st) < 0 || !S_ISREG(st.st_mode) || st.st_size <= 0) {
            responde_texto(fd, p->orden, GE_FALLO, "La imagen está vacía o no es un archivo.");
            break;
        }
        pthread_mutex_lock(&m_unidad);
        mira(1);
        if (mmc_mira_disco(&U, &d) != MG_BIEN) d.bandeja = MB_NADA;
        pthread_mutex_unlock(&m_unidad);
        if (p->orden == GO_COMPRUEBA) {
            if (d.bandeja != MB_CON_DISCO) { responde_texto(fd, p->orden, GE_FALLO, "No hay ningún disco en la unidad."); break; }
            r = empieza(GT_COMPROBAR, fd_img, (uint64_t)st.st_size, 0, datos);
            if (r == GE_BIEN) fd_img = -1;
            responde(fd, p->orden, r, NULL, 0);
            break;
        }
        if ((r = se_puede(&d, (uint64_t)st.st_size, m, sizeof m)) != GE_BIEN) {
            di("GRABAR: no: %s", m);
            responde_texto(fd, p->orden, r, m);
            break;
        }
        tamano((uint64_t)st.st_size, a, sizeof a);
        {
            uint64_t s = (uint64_t)st.st_size / (d.clase & (MS_CDR | MS_CDRW) ? 1200000u : 4000000u) + 90;
            unsigned min = (unsigned)((s + 59) / 60);
            snprintf(t, sizeof t, "Se va a grabar «%.120s» (%s) en el %s vacío que hay en la grabadora. %s Tardará unos %u minuto%s y luego se comprobará leyéndolo.",
                     datos[0] ? datos : "la imagen", a, d.tipo,
                     d.borrable ? "Después se podrá borrar y volver a usar." : "Lo que se grabe ya no se podrá cambiar ni borrar.",
                     min, min == 1 ? "" : "s");
        }
        r = pide_permiso(quien.pid, t);
        if (r != GE_BIEN) { responde_texto(fd, p->orden, r, gr_error_texto(r)); break; }
        {
            struct mmc_disco d2;
            if (trabajando || !mismo_disco(&d, &d2)) {
                di("GRABAR: el disco ha cambiado mientras se preguntaba (o hay otro trabajo): no se graba");
                SC(SYS_OPT_ACABA, 0, 0, 0);
                responde_texto(fd, p->orden, GE_FALLO, CAMBIADO);
                break;
            }
        }
        r = empieza(GT_GRABAR, fd_img, (uint64_t)st.st_size, p->a, datos);
        if (r == GE_BIEN) fd_img = -1;
        else SC(SYS_OPT_ACABA, 0, 0, 0);
        responde(fd, p->orden, r, NULL, 0);
        break;
    case GO_BORRAR:
        if (trabajando) { responde_texto(fd, p->orden, GE_OCUPADA, gr_error_texto(GE_OCUPADA)); break; }
        pthread_mutex_lock(&m_unidad);
        if (mmc_mira_disco(&U, &d) != MG_BIEN) d.bandeja = MB_NADA;
        pon_disco(&d);
        pthread_mutex_unlock(&m_unidad);
        if (d.bandeja != MB_CON_DISCO) { responde_texto(fd, p->orden, GE_FALLO, d.bandeja == MB_ABIERTA ? mmc_error_texto(MG_BANDEJA) : mmc_error_texto(MG_SIN_DISCO)); break; }
        if (!d.borrable) { snprintf(m, sizeof m, "El disco es un %s: no se puede borrar (solo se borran los regrabables: CD-RW, DVD-RW, DVD+RW, BD-RE).", d.tipo); responde_texto(fd, p->orden, GE_FALLO, m); break; }
        if (!d.la_graba) { snprintf(m, sizeof m, "Esta grabadora no puede borrar un %s.", d.tipo); responde_texto(fd, p->orden, GE_FALLO, m); break; }
        snprintf(t, sizeof t, "Se va a BORRAR todo lo que tiene el %s de la grabadora%s%s%s. Lo que tenga no se podrá recuperar.",
                 d.tipo, d.volumen[0] ? " («" : "", d.volumen, d.volumen[0] ? "»)" : "");
        r = pide_permiso(quien.pid, t);
        if (r != GE_BIEN) { responde_texto(fd, p->orden, r, gr_error_texto(r)); break; }
        {
            struct mmc_disco d2;
            if (trabajando || !mismo_disco(&d, &d2)) {
                di("BORRAR: el disco ha cambiado mientras se preguntaba (o hay otro trabajo): no se borra");
                SC(SYS_OPT_ACABA, 0, 0, 0);
                responde_texto(fd, p->orden, GE_FALLO, CAMBIADO);
                break;
            }
        }
        r = empieza(GT_BORRAR, -1, 0, 0, d.tipo);
        if (r != GE_BIEN) SC(SYS_OPT_ACABA, 0, 0, 0);
        responde(fd, p->orden, r, NULL, 0);
        break;
    case GO_BANDEJA:
        if (trabajando) { responde_texto(fd, p->orden, GE_OCUPADA, gr_error_texto(GE_OCUPADA)); break; }
        pthread_mutex_lock(&m_unidad);
        r = mmc_bandeja(&U, p->a == 1);
        snprintf(m, sizeof m, "%s", U.motivo);
        visto_ms = 0;
        pthread_mutex_unlock(&m_unidad);
        di("bandeja %s: %s", p->a == 1 ? "fuera" : "dentro", r == MG_BIEN ? "bien" : m);
        if (r == MG_BIEN) responde(fd, p->orden, GE_BIEN, NULL, 0);
        else responde_texto(fd, p->orden, GE_FALLO, m);
        break;
    case GO_SECTORES: {
        /* [0.17, H17-8] en memoria de este cliente (no estática: hay un hilo
         * por cliente) y respondiendo con m_unidad ya suelto: un cliente
         * lento no para a los demás ni al trabajo */
        uint8_t *b;
        if (trabajando) { responde_texto(fd, p->orden, GE_OCUPADA, gr_error_texto(GE_OCUPADA)); break; }
        if (p->b == 0 || p->b > 32) { responde(fd, p->orden, GE_PEDIDO, NULL, 0); break; }
        b = malloc((size_t)p->b * 2048);
        if (!b) { responde_texto(fd, p->orden, GE_FALLO, "sin memoria"); break; }
        pthread_mutex_lock(&m_unidad);
        r = mmc_lee(&U, p->a, p->b, b);
        snprintf(m, sizeof m, "%s", U.motivo);
        pthread_mutex_unlock(&m_unidad);
        if (r == MG_BIEN) responde(fd, p->orden, GE_BIEN, b, p->b * 2048);
        else responde_texto(fd, p->orden, GE_FALLO, m);
        free(b);
        break;
    }
    default:
        responde(fd, p->orden, GE_PEDIDO, NULL, 0);
    }
    if (fd_img >= 0) close(fd_img);
}

static void *cliente(void *arg)
{
    int fd = (int)(intptr_t)arg;
    for (;;) {
        struct gs_pedido p;
        char datos[260];
        struct iovec v;
        struct msghdr m;
        union { struct cmsghdr c; char b[CMSG_SPACE(sizeof(int) * 4)]; } ctl;
        struct cmsghdr *c;
        int fd_img = -1;
        ssize_t n;
        memset(&m, 0, sizeof m);
        v.iov_base = &p;
        v.iov_len = sizeof p;
        m.msg_iov = &v;
        m.msg_iovlen = 1;
        m.msg_control = ctl.b;
        m.msg_controllen = sizeof ctl.b;
        n = recvmsg(fd, &m, MSG_CMSG_CLOEXEC);
        if (n < 0 && errno == EINTR) continue;
        if (n != (ssize_t)sizeof p) break;
        for (c = CMSG_FIRSTHDR(&m); c; c = CMSG_NXTHDR(&m, c))
            if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_RIGHTS && c->cmsg_len >= CMSG_LEN(sizeof(int))) {
                int k = (int)((c->cmsg_len - CMSG_LEN(0)) / sizeof(int));
                for (int i = 0; i < k; i++) {
                    int x;
                    memcpy(&x, CMSG_DATA(c) + (size_t)i * sizeof(int), sizeof x);
                    if (fd_img < 0) fd_img = x; else close(x);
                }
            }
        memset(datos, 0, sizeof datos);
        if (p.largo > 4096) { if (fd_img >= 0) close(fd_img); break; }
        if (p.largo) {
            uint32_t k = 0;
            while (k < p.largo) {
                char x[256];
                uint32_t w = p.largo - k > sizeof x ? (uint32_t)sizeof x : p.largo - k;
                ssize_t r = read(fd, x, w);
                if (r <= 0) break;
                if (k < sizeof datos - 1) memcpy(datos + k, x, (size_t)r < sizeof datos - 1 - k ? (size_t)r : sizeof datos - 1 - k);
                k += (uint32_t)r;
            }
            if (k < p.largo) { if (fd_img >= 0) close(fd_img); break; }
        }
        /* el nombre que se enseña: sin rutas ni letras de control */
        for (char *s = datos; *s; s++) if ((unsigned char)*s < 32) *s = ' ';
        atiende(fd, &p, datos, fd_img);
    }
    close(fd);
    __atomic_sub_fetch(&clientes, 1, __ATOMIC_SEQ_CST);
    return NULL;
}

int main(int argc, char **argv)
{
    struct opt_info inf;
    struct sockaddr_un d;
    socklen_t ld;
    long r;
    int e;
    for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--serie")) por_serie = 1;
    signal(SIGPIPE, SIG_IGN);
    r = SC(SYS_OPT_APUNTA, 0, 0, 0);
    if (r < 0) { fprintf(stderr, "GRABAD: el núcleo no me deja ser el servicio (%ld)\n", r); return 1; }
    memset(&inf, 0, sizeof inf);
    r = SC(SYS_OPT_INFO, 0, (long)&inf, 0);
    if (r <= 0) { di("no hay ningún lector ni grabadora de CD/DVD"); return 0; }
    memcpy(id_ata, inf.modelo, 40);
    id_ata[40] = 0;
    di("empieza: %ld lector%s; el primero, en el puerto SATA %u: «%s»", r, r == 1 ? "" : "es", inf.puerto, id_ata);
    mmc_prepara(&U, manda_k, NULL);
    if (mmc_pregunta(&U) != MG_BIEN) di("la unidad no contesta a INQUIRY: %s", U.motivo);
    pon_unidad();
    cuenta_unidad();
    mira(1);
    {
        /* la prueba de la regla del núcleo: sin permiso, una orden de cambiar el disco
         * (SYNCHRONIZE CACHE: aunque pasara, no cambia nada) no tiene que llegar a la unidad */
        struct opt_orden o;
        long q;
        memset(&o, 0, sizeof o);
        o.ncdb = 12;
        o.cdb[0] = 0x35;
        o.plazo_ms = 10000;
        q = SC(SYS_OPT_PAQUETE, 0, (long)&o, 0);
        di("la regla del núcleo: sin permiso del usuario, una orden de cambiar el disco %s", q == -EACCES ? "no pasa: bien" : "PASA: MAL");
    }
    e = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    memset(&d, 0, sizeof d);
    d.sun_family = AF_UNIX;
    memcpy(d.sun_path + 1, GRABA_ENCHUFE, sizeof GRABA_ENCHUFE - 1);
    ld = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + sizeof GRABA_ENCHUFE - 1);
    if (e < 0 || bind(e, (struct sockaddr *)&d, ld) < 0 || listen(e, 4) < 0) { di("no se puede abrir el enchufe: %s", strerror(errno)); return 1; }
    if (geteuid() == 0) {
        gid_t ninguno = USUARIO_SIN_NADA;
        if (setgroups(1, &ninguno) < 0 || setgid(USUARIO_SIN_NADA) < 0 || setuid(USUARIO_SIN_NADA) < 0 || getuid() == 0 || geteuid() == 0) {
            di("no se puede dejar de ser administrador: no sigo");
            return 1;
        }
    }
    pthread_mutex_lock(&m_estado);
    E.usuario = (uint32_t)getuid();
    pthread_mutex_unlock(&m_estado);
    di("listo, en «\\0%s», con el usuario %u (no el administrador)", GRABA_ENCHUFE, (unsigned)getuid());
    for (;;) {
        pthread_t h;
        pthread_attr_t at;
        int c = accept4(e, NULL, NULL, SOCK_CLOEXEC);
        if (c < 0) { if (errno == EINTR) continue; usleep(100000); continue; }
        if (clientes >= MAX_CLIENTES) { close(c); continue; }
        __atomic_add_fetch(&clientes, 1, __ATOMIC_SEQ_CST);
        pthread_attr_init(&at);
        pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        pthread_attr_setstacksize(&at, 256 * 1024);
        if (pthread_create(&h, &at, cliente, (void *)(intptr_t)c) != 0) { close(c); __atomic_sub_fetch(&clientes, 1, __ATOMIC_SEQ_CST); }
        pthread_attr_destroy(&at);
    }
}
