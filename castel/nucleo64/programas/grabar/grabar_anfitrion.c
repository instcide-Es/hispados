/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/grabar_anfitrion.c - el núcleo de mentira para
 * probar GRABAD en Linux (docs/64/HISPA-64.md, sección 78): las llamadas
 * 650 a 656 como las de optico64.cas (con la misma regla: las órdenes que
 * cambian el disco solo pasan con el permiso), contra la grabadora de
 * mentira (mmc_modelo.c). Lo que se quiere, por variables de entorno:
 *   GRABAR_UNIDAD   «dvdram» (la de serie), «bd», «dvdrom»...
 *   GRABAR_DISCO    «cd-r», «dvd+rw:datos»... (nada: sin disco)
 *   GRABAR_PERMISO  «si» (lo de serie), «no», «nadie»; [0.17, H17-6]
 *                   «cambia=DISCO»: sí, pero mientras se pregunta se cambia
 *                   el disco por DISCO (como «cd-rw:datos»)
 *   GRABAR_FALLO    «corte=N», «distinto=N», «defecto=N», «espere=N»
 *   GRABAR_CUENTAS  un archivo donde se apunta lo contado (órdenes, las de
 *                   cambiar el disco que han pasado y las negadas, permisos)
 *   GRABAR_VOLCADO  un archivo donde se vuelca lo grabado (los «escritos») */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "graba64.h"
#include "mmc_modelo.h"

static modelo M;
static int listo, grabando, permisos, negadas, pasan;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;

static int clase_de(uint8_t op)
{
    static const uint8_t leer[] = { 0x00, 0x03, 0x12, 0x1A, 0x5A, 0x1B, 0x1E, 0x25, 0x28, 0xA8, 0x43, 0x46, 0x4A, 0x51, 0x52, 0x5C,
                                    0xAD, 0x23, 0xAC, 0xBB, 0xB6, 0xBE, 0xB9, 0x42, 0x2B, 0xBD };
    static const uint8_t cambia[] = { 0x2A, 0xAA, 0x2E, 0x35, 0x5B, 0x53, 0x5D, 0x55, 0x15, 0xA1, 0x04, 0x54, 0xBF };
    for (unsigned i = 0; i < sizeof leer; i++) if (leer[i] == op) return 0;
    for (unsigned i = 0; i < sizeof cambia; i++) if (cambia[i] == op) return 1;
    return 2;
}

static void cuenta(void)
{
    const char *f = getenv("GRABAR_CUENTAS");
    FILE *o;
    if (!f) return;
    o = fopen(f, "w");
    if (!o) return;
    fprintf(o, "ordenes=%u\nde_escribir=%u\npasan=%d\nnegadas=%d\npermisos=%d\nestado=%d\nescritos=%u\nesperes=%u\ncortes_salvados=%u\nbloqueada=%d\nbandeja_abierta=%d\n",
            M.ordenes, M.de_escribir, pasan, negadas, permisos, M.estado, M.escritos, M.esperes, M.cortes_salvados, M.bloqueada, M.bandeja_abierta);
    fclose(o);
    if ((f = getenv("GRABAR_VOLCADO")) && M.escritos) {
        uint8_t *b = malloc(2048);
        o = fopen(f, "wb");
        for (uint32_t i = 0; o && b && i < M.escritos; i++) { mod_lee(&M, i, b, 2048); fwrite(b, 1, 2048, o); }
        if (o) fclose(o);
        free(b);
    }
}

static void prepara(void)
{
    const char *u = getenv("GRABAR_UNIDAD"), *d = getenv("GRABAR_DISCO"), *f = getenv("GRABAR_FALLO");
    char x[64];
    mod_prepara(&M, u ? u : "dvdram");
    if (d && *d) {
        snprintf(x, sizeof x, "%s", d);
        char *dos = strchr(x, ':');
        if (dos) *dos++ = 0;
        mod_mete(&M, x, dos && !strcmp(dos, "datos"));
    }
    if ((d = getenv("GRABAR_CARGA")) && *d) {
        FILE *c = fopen(d, "rb");
        if (c) {
            long n;
            uint8_t *b;
            fseek(c, 0, SEEK_END); n = ftell(c); fseek(c, 0, SEEK_SET);
            b = calloc(1, (size_t)n + 2048);
            if (b && fread(b, 1, (size_t)n, c) == (size_t)n) mod_carga(&M, b, (uint32_t)((n + 2047) / 2048));
            free(b);
            fclose(c);
        }
    }
    if (f) {
        int n = atoi(strchr(f, '=') ? strchr(f, '=') + 1 : "0");
        if (!strncmp(f, "corte", 5)) M.corte_en = n;
        else if (!strncmp(f, "distinto", 8)) M.distinto_en = n;
        else if (!strncmp(f, "defecto", 7)) M.defecto_en = n;
        else if (!strncmp(f, "espere", 6)) M.espere_cada = n;
        else if (!strncmp(f, "abierta", 7)) M.bandeja_abierta = 1;
    }
    listo = 1;
}

long grabar_falso(long n, long a, long b, long c)
{
    long r = -EINVAL;
    pthread_mutex_lock(&mu);
    if (!listo) prepara();
    switch (n) {
    case SYS_OPT_APUNTA: r = 0; break;
    case SYS_OPT_INFO: {
        struct opt_info *i = (struct opt_info *)b;
        if (i) { memset(i, 0, sizeof *i); i->puerto = 2; snprintf(i->modelo, sizeof i->modelo, "%.8s %.16s", M.inquiry, M.inquiry + 8);
            for (int k = (int)strlen(i->modelo) - 1; k >= 0 && i->modelo[k] == ' '; k--) i->modelo[k] = 0; }
        r = 1;
        break;
    }
    case SYS_OPT_PAQUETE: {
        struct opt_orden *o = (struct opt_orden *)b;
        int k = clase_de(o->cdb[0]);
        if (k == 2 || (k == 1 && !grabando)) { negadas++; r = k == 2 ? -EPERM : -EACCES; break; }
        if (k == 1) pasan++;
        if (o->largo > 65536) { r = -EINVAL; break; }
        if (getenv("GRABAR_LENTO") && (o->cdb[0] == 0x2A || o->cdb[0] == 0x28)) {
            /* (las capturas: que la barra se vea avanzar) */
            pthread_mutex_unlock(&mu);
            usleep((useconds_t)atoi(getenv("GRABAR_LENTO")) * 1000);
            pthread_mutex_lock(&mu);
        }
        r = mod_manda(&M, o->cdb, o->ncdb, o->dir, (void *)(uintptr_t)o->datos, o->largo, o->plazo_ms, &o->hecho, o->sentido);
        if (k == 1 || o->cdb[0] == 0x1B) cuenta();
        break;
    }
    case SYS_OPT_PERMISO: {
        const char *p = getenv("GRABAR_PERMISO");
        permisos++;
        fprintf(stderr, "núcleo de mentira: la pregunta para el proceso %ld: «%s»\n", a, c ? (const char *)c : "");
        if (p && !strcmp(p, "no")) r = -13;
        else if (p && !strcmp(p, "nadie")) r = -110;
        else if (p && !strncmp(p, "cambia=", 7)) {
            char x[64], *dos;
            snprintf(x, sizeof x, "%s", p + 7);
            dos = strchr(x, ':');
            if (dos) *dos++ = 0;
            mod_saca(&M);
            mod_mete(&M, x, dos && !strcmp(dos, "datos"));
            fprintf(stderr, "núcleo de mentira: mientras se pregunta, el disco pasa a ser «%s»\n", p + 7);
            grabando = 1;
            r = 1;
        }
        else { grabando = 1; r = 1; }
        cuenta();
        break;
    }
    case SYS_OPT_ACABA: grabando = 0; r = 0; cuenta(); break;
    case SYS_OPT_ESTADO: r = 0; break;
    }
    (void)c;
    pthread_mutex_unlock(&mu);
    return r;
}
