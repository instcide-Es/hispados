/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/grabar.c - GRABAR, la orden de la consola para
 * grabar discos (docs/64/HISPA-64.md, sección 78); lo mismo que la ventana
 * «Grabar disco» (GRABADISCO), hablando con el servicio GRABAD:
 *
 *   GRABAR                      qué grabadora hay, qué sabe grabar y qué disco tiene
 *   GRABAR IMAGEN archivo.iso   grabar la imagen en el disco vacío y comprobarlo
 *   GRABAR BORRAR               borrar el regrabable (CD-RW, DVD-RW, DVD+RW, BD-RE)
 *   GRABAR COMPROBAR archivo.iso   comparar el disco con la imagen (SHA-256)
 *   GRABAR SACAR | METER        la bandeja
 *   GRABAR LISTA [/carpeta]     lo que hay en un disco de datos (ISO 9660, Joliet, UDF)
 *   GRABAR COPIAR /ruta destino copiar un archivo del disco
 * Opciones de IMAGEN: --sin-comprobar, --tao (los CD, pista a pista),
 * --despacio; --si (no pregunta: las pruebas). Antes de grabar o borrar
 * dice lo que va a pasar y pide que se escriba SI; si el disco no está
 * vacío, lo dice y no lo toca. La última línea dice cómo ha acabado. */
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "graba64.h"
#include "mmc.h"
#include "discofs.h"

static int fd;
static int sin_preguntar;
static int dicho_no;            /* ha acabado con «GRABAR: NO» (no se puede: no se ha tocado nada) */

static int estado(struct gs_estado *e, int mirar)
{
    uint32_t n;
    int r = gr_pide(fd, GO_ESTADO, (uint32_t)mirar, 0, NULL, 0, -1, e, sizeof *e, &n);
    if (r == GE_BIEN && n < sizeof *e) r = -100;
    return r;
}

static const char *bandeja_texto(uint32_t b)
{
    switch (b) {
    case MB_ABIERTA: return "la bandeja está abierta";
    case MB_SIN_DISCO: return "no hay disco";
    case MB_PREPARANDOSE: return "el disco se está poniendo en marcha";
    case MB_CON_DISCO: return "hay un disco";
    }
    return "la grabadora no contesta";
}

static void cuenta_disco(const struct gs_estado *e)
{
    if (e->bandeja != MB_CON_DISCO) { printf("El disco: %s.\n", bandeja_texto(e->bandeja)); return; }
    printf("El disco: %s", e->tipo);
    if (e->sobrescribible) printf(e->con_datos ? ", con datos" : (e->sin_formato ? ", nuevo (sin formatear)" : ", vacío"));
    else printf(e->estado == MD_VACIO ? ", vacío" : e->estado == MD_ABIERTO ? ", con algo grabado (sin cerrar)" : ", grabado y cerrado");
    if (e->volumen[0]) printf(" («%s»)", e->volumen);
    if (e->la_graba && (e->estado == MD_VACIO || e->sobrescribible)) printf("; caben %u MB", e->libres / 512);
    if (e->usados) printf("; ocupa %u MB", e->usados / 512);
    if (e->borrable) printf("; regrabable");
    printf(".\n");
    if (!e->la_graba) printf("  Esta grabadora no puede grabar este disco (solo leerlo).\n");
}

static int info(void)
{
    struct gs_estado e;
    char t[300];
    int r = estado(&e, 1);
    if (r != GE_BIEN) { printf("%s\n", gr_error_texto(r)); return 1; }
    if (!e.hay_unidad) { printf("No hay ninguna grabadora.\n"); return 1; }
    printf("La grabadora: %s %s (versión %s); el núcleo la ve como «%s».\n", e.fabricante, e.modelo, e.version, e.id_ata);
    mmc_clases_texto(e.graba, t, sizeof t);
    printf("  Graba: %s.\n", t);
    mmc_clases_texto(e.lee, t, sizeof t);
    printf("  Lee: %s.\n", t);
    printf("  CD: disco de una vez (SAO) %s, pista a pista (TAO) %s, protección contra cortes (BUF) %s.\n",
           e.cd_sao ? "sí" : "no", e.cd_tao ? "sí" : "no", e.cd_buf ? "sí" : "no");
    printf("  Los perfiles (MMC):");
    for (uint32_t i = 0; i < e.n_perfiles && i < 32; i++) printf(" %04X", e.perfiles[i]);
    printf("\n");
    cuenta_disco(&e);
    printf("GRABAR: INFO bien\n");
    return 0;
}

static int pregunta(const char *texto)
{
    char l[64];
    if (sin_preguntar) { printf("%s\n(--si: sin preguntar)\n", texto); return 1; }
    printf("%s\n¿Seguro? Escriba SI y pulse Intro para seguir (otra cosa, no): ", texto);
    fflush(stdout);
    if (!fgets(l, sizeof l, stdin)) return 0;
    for (char *p = l; *p; p++) *p = (char)toupper((unsigned char)*p);
    return !strncmp(l, "SI", 2) || !strncmp(l, "SÍ", 3) || !strncmp(l, "S\xc3\x8d", 3);
}

/* sigue el trabajo hasta que acabe, con la barra */
static int sigue(uint32_t numero)
{
    static const char *const fases[] = { "", "Preparando", "Grabando", "Cerrando el disco", "Comprobando", "Borrando", "Formateando" };
    struct gs_estado e;
    int ultimo = -1;
    for (;;) {
        int r = estado(&e, 0);
        if (r != GE_BIEN) { printf("\n%s\n", gr_error_texto(r)); return 1; }
        if (e.numero == numero && e.acabado) break;
        {
            int pc = e.total > 65536 ? (int)(e.hecho * 100 / (e.total ? e.total : 1)) : e.total == 65536 ? (int)(e.hecho * 100 / 65536) : 0;
            int marca = (int)e.fase * 1000 + pc;
            if (marca != ultimo) {
                char barra[31];
                for (int i = 0; i < 30; i++) barra[i] = i < pc * 30 / 100 ? '#' : '.';
                barra[30] = 0;
                if (e.total > 65536) printf("\r%-18s [%s] %3d %%  %llu de %llu MB   ", e.fase < 7 ? fases[e.fase] : "", barra, pc,
                                            (unsigned long long)(e.hecho >> 20), (unsigned long long)(e.total >> 20));
                else printf("\r%-18s [%s] %3d %%                    ", e.fase < 7 ? fases[e.fase] : "", barra, pc);
                fflush(stdout);
                ultimo = marca;
            }
        }
        usleep(300000);
    }
    printf("\n");
    if (e.resultado == MG_BIEN) {
        if (e.trabajo == GT_GRABAR && e.sha_disco[0]) {
            printf("Grabado y comprobado: correcto (%s; %u s).\n  SHA-256 de la imagen: %s\n  SHA-256 del disco:    %s\n", e.modo, e.segundos, e.sha_imagen, e.sha_disco);
            printf("GRABAR: GRABADO Y COMPROBADO: CORRECTO\n");
        } else if (e.trabajo == GT_GRABAR) {
            printf("Grabado (%s; %u s), sin comprobar.\nGRABAR: GRABADO\n", e.modo, e.segundos);
        } else if (e.trabajo == GT_COMPROBAR) {
            printf("El disco es igual que la imagen.\n  SHA-256: %s\nGRABAR: COMPROBADO: IGUAL\n", e.sha_disco);
        } else {
            printf("Borrado (%u s).\nGRABAR: BORRADO\n", e.segundos);
        }
        return 0;
    }
    printf("No ha ido bien: %s\n", mmc_error_texto(e.resultado));
    if (e.motivo[0]) printf("  (%s)\n", e.motivo);
    printf("GRABAR: MAL: %s\n", mmc_error_texto(e.resultado));
    return 1;
}

static int graba(const char *ruta, uint32_t flags, int comprobar_solo)
{
    struct gs_estado e;
    char m[600];
    const char *nombre = strrchr(ruta, '/');
    uint32_t n;
    int img, r;
    nombre = nombre ? nombre + 1 : ruta;
    img = open(ruta, O_RDONLY | O_CLOEXEC);
    if (img < 0) { printf("No se puede abrir «%s»: %s\nGRABAR: MAL: la imagen\n", ruta, strerror(errno)); return 1; }
    r = estado(&e, 1);
    if (r != GE_BIEN || !e.hay_unidad) { printf("%s\n", gr_error_texto(r != GE_BIEN ? r : GE_SIN_UNIDAD)); close(img); return 1; }
    cuenta_disco(&e);
    if (!comprobar_solo) {
        struct stat st;
        char t[400];
        fstat(img, &st);
        /* lo que no se pregunta: si no se puede, se dice y ya */
        if (e.bandeja != MB_CON_DISCO || !e.la_graba || (e.sobrescribible ? e.con_datos : e.estado != MD_VACIO)) {
            /* (el servicio da el porqué exacto, sin tocar el disco) */
        } else {
            snprintf(t, sizeof t, "Se va a grabar «%s» (%llu MB) en el %s vacío. %s", nombre, (unsigned long long)((st.st_size + (1 << 19)) >> 20), e.tipo,
                     e.borrable ? "Después se podrá borrar." : "Lo grabado ya no se podrá cambiar.");
            if (!pregunta(t)) { printf("No se graba.\nGRABAR: NO\n"); close(img); return 1; }
        }
    }
    r = gr_pide(fd, comprobar_solo ? GO_COMPRUEBA : GO_GRABAR, flags, 0, nombre, (uint32_t)strlen(nombre) + 1, img, m, sizeof m - 1, &n);
    close(img);
    m[n < sizeof m ? n : sizeof m - 1] = 0;
    if (r != GE_BIEN) {
        printf("%s\n", n ? m : gr_error_texto(r));
        printf("GRABAR: NO: %s\n", n ? m : gr_error_texto(r));
        dicho_no = 1;
        return 1;
    }
    estado(&e, 0);
    return sigue(e.numero);
}

static int borra(void)
{
    struct gs_estado e;
    char m[400];
    uint32_t n;
    int r = estado(&e, 1);
    if (r != GE_BIEN) { printf("%s\n", gr_error_texto(r)); return 1; }
    cuenta_disco(&e);
    if (e.bandeja == MB_CON_DISCO && e.borrable && e.la_graba) {
        char t[300];
        snprintf(t, sizeof t, "Se va a BORRAR todo lo que tiene el %s%s%s%s. No se podrá recuperar.", e.tipo, e.volumen[0] ? " («" : "", e.volumen, e.volumen[0] ? "»)" : "");
        if (!pregunta(t)) { printf("No se borra.\nGRABAR: NO\n"); return 1; }
    }
    r = gr_pide(fd, GO_BORRAR, 0, 0, NULL, 0, -1, m, sizeof m - 1, &n);
    m[n < sizeof m ? n : sizeof m - 1] = 0;
    if (r != GE_BIEN) { printf("%s\nGRABAR: NO: %s\n", n ? m : gr_error_texto(r), n ? m : gr_error_texto(r)); dicho_no = 1; return 1; }
    estado(&e, 0);
    return sigue(e.numero);
}

/* el disco de datos, por el servicio */
static int lee_sec(void *yo, uint32_t lba, uint32_t n, void *d)
{
    (void)yo;
    while (n) {
        uint32_t k = n > 32 ? 32 : n, l;
        if (gr_pide(fd, GO_SECTORES, lba, k, NULL, 0, -1, d, k * 2048, &l) != GE_BIEN || l != k * 2048) return -1;
        lba += k; n -= k;
        d = (uint8_t *)d + k * 2048;
    }
    return 0;
}

static int muestra(void *yo, const struct dfs_entrada *e)
{
    (void)yo;
    if (e->carpeta) printf("  [carpeta]     %s\n", e->nombre);
    else printf("  %12llu  %s\n", (unsigned long long)e->tamano, e->nombre);
    return 0;
}

static int lista(const char *ruta)
{
    dfs_volumen v;
    if (dfs_abre(&v, lee_sec, NULL)) { printf("En el disco no hay un sistema de archivos que se sepa leer (ISO 9660, Joliet o UDF).\nGRABAR: MAL\n"); return 1; }
    printf("El disco: %s, «%s». %s:\n", dfs_tipo(&v), v.volumen, ruta);
    if (dfs_lista(&v, ruta, muestra, NULL)) { printf("No está «%s».\nGRABAR: MAL\n", ruta); return 1; }
    printf("GRABAR: LISTA bien\n");
    return 0;
}

static int copia(const char *ruta, const char *destino)
{
    static uint8_t b[1 << 20];
    dfs_volumen v;
    struct dfs_entrada e;
    uint64_t k = 0;
    FILE *o;
    if (dfs_abre(&v, lee_sec, NULL) || dfs_busca(&v, ruta, &e) || e.carpeta) { printf("No está el archivo «%s» en el disco.\nGRABAR: MAL\n", ruta); return 1; }
    o = fopen(destino, "wb");
    if (!o) { printf("No se puede crear «%s»: %s\nGRABAR: MAL\n", destino, strerror(errno)); return 1; }
    while (k < e.tamano) {
        int64_t n = dfs_lee(&v, &e, k, b, sizeof b);
        if (n <= 0 || fwrite(b, 1, (size_t)n, o) != (size_t)n) break;
        k += (uint64_t)n;
    }
    fclose(o);
    if (k != e.tamano) { printf("No se ha podido leer entero (%llu de %llu).\nGRABAR: MAL\n", (unsigned long long)k, (unsigned long long)e.tamano); return 1; }
    printf("Copiado: «%s» (%llu octetos) a «%s».\nGRABAR: COPIAR bien\n", ruta, (unsigned long long)e.tamano, destino);
    return 0;
}

static void ayuda(void)
{
    printf("GRABAR: grabar CD, DVD y Blu-ray\n"
           "  GRABAR                       qué grabadora hay y qué disco tiene\n"
           "  GRABAR IMAGEN archivo.iso    grabar la imagen en el disco vacío y comprobarlo\n"
           "        (--sin-comprobar, --tao, --despacio)\n"
           "  GRABAR BORRAR                borrar un regrabable (CD-RW, DVD-RW, DVD+RW, BD-RE)\n"
           "  GRABAR COMPROBAR archivo.iso comparar el disco con la imagen\n"
           "  GRABAR SACAR | METER         la bandeja\n"
           "  GRABAR LISTA [/carpeta]      lo que hay en un disco de datos\n"
           "  GRABAR COPIAR /ruta destino  copiar un archivo del disco\n");
}

static int orden(int argc, char **argv);
static int espera_no;

/* (las pruebas) «--espera-no»: bien (0) si acaba diciendo que no se puede, sin tocar nada */
int main(int argc, char **argv)
{
    int r;
    for (int i = 2; i < argc; i++) if (!strcmp(argv[i], "--espera-no")) espera_no = 1;
    r = orden(argc, argv);
    if (espera_no) return dicho_no ? 0 : 1;
    return r;
}

static int orden(int argc, char **argv)
{
    const char *o = argc > 1 ? argv[1] : "INFO";
    uint32_t flags = 0;
    const char *args[4] = { 0 };
    int na = 0;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--si")) sin_preguntar = 1;
        else if (!strcmp(argv[i], "--espera-no")) continue;
        else if (!strcmp(argv[i], "--sin-comprobar")) flags |= GG_SIN_COMPROBAR;
        else if (!strcmp(argv[i], "--tao")) flags |= GG_TAO;
        else if (!strcmp(argv[i], "--despacio")) flags |= GG_DESPACIO;
        else if (na < 4) args[na++] = argv[i];
    }
    if (!strcasecmp(o, "PRUEBA-NUCLEO")) {
        /* (las pruebas) quien no es el servicio no manda paquetes ni se hace el servicio */
        struct opt_orden q;
        long r1, r2;
        memset(&q, 0, sizeof q);
        q.ncdb = 12;
        q.cdb[0] = 0x2A;
        r1 = opt_sc(SYS_OPT_PAQUETE, 0, (long)&q, 0);
        r2 = opt_sc(SYS_OPT_APUNTA, 0, 0, 0);
        printf("GRABAR PRUEBA-NUCLEO: un paquete de otro programa: %ld; hacerse el servicio: %ld; %s\n", r1, r2,
               r1 == -EPERM && (r2 == -EPERM || r2 == -EBUSY) ? "bien" : "MAL");
        return r1 == -EPERM && (r2 == -EPERM || r2 == -EBUSY) ? 0 : 1;
    }
    if (!strcasecmp(o, "AYUDA") || !strcmp(o, "--ayuda") || !strcmp(o, "-h")) { ayuda(); return 0; }
    for (int vez = 0; (fd = gr_conecta()) < 0 && vez < 20; vez++) usleep(250000);
    if (fd < 0) { printf("%s\nGRABAR: MAL: sin servicio\n", gr_error_texto(-100)); return 1; }
    if (!strcasecmp(o, "INFO")) return info();
    if (!strcasecmp(o, "IMAGEN") && na >= 1) return graba(args[0], flags, 0);
    if (!strcasecmp(o, "COMPROBAR") && na >= 1) return graba(args[0], 0, 1);
    if (!strcasecmp(o, "BORRAR")) return borra();
    if (!strcasecmp(o, "SACAR") || !strcasecmp(o, "METER")) {
        char m[300];
        uint32_t n;
        int r = gr_pide(fd, GO_BANDEJA, !strcasecmp(o, "SACAR"), 0, NULL, 0, -1, m, sizeof m - 1, &n);
        m[n < sizeof m ? n : sizeof m - 1] = 0;
        printf("%s\nGRABAR: %s %s\n", r == GE_BIEN ? "Hecho." : (n ? m : gr_error_texto(r)), o, r == GE_BIEN ? "bien" : "MAL");
        return r != GE_BIEN;
    }
    if (!strcasecmp(o, "LISTA")) return lista(na ? args[0] : "/");
    if (!strcasecmp(o, "COPIAR") && na >= 2) return copia(args[0], args[1]);
    ayuda();
    return 2;
}
