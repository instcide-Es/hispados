/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/graba64.h - grabar discos en Hispa-64
 * (docs/64/HISPA-64.md, sección 78): las llamadas 650 a 656 del núcleo
 * (castel/nucleo64/optico64.cas), que usa el servicio GRABAD (grabad.c); la
 * 655 y la 656, el escritorio (VENTANAS: la pregunta «¿Grabar el disco?»);
 * y lo que se dicen el servicio y los programas (GRABAR, la ventana «Grabar
 * disco» y la orden de la consola) por el enchufe «\0hispa-grabar». */
#ifndef HISPA64_GRABA64_H
#define HISPA64_GRABA64_H
#include <stdint.h>

/* ---------------------------------------------------------------- el núcleo */
#define SYS_OPT_APUNTA 650      /* (GRABAD) soy el servicio -> 0 */
#define SYS_OPT_INFO 651        /* el lector, struct opt_info * -> cuántos hay */
#define SYS_OPT_PAQUETE 652     /* 0, struct opt_orden * -> 0 bien; 1 la unidad dice que no (sentido) */
#define SYS_OPT_PERMISO 653     /* el proceso, ms, el texto -> 1 sí; -13 no; -110 nadie contesta */
#define SYS_OPT_ACABA 654       /* la grabación ha acabado */
#define SYS_OPT_ESCRITORIO 655  /* (VENTANAS) 0, struct opt_pide * -> 1 hay quien pide; 1, el proceso, sí o no; 2, la cuenta, ms; 3 */
#define SYS_OPT_ESTADO 656      /* (cualquiera) struct opt_nucleo *, el nombre de para quién se graba (32) */

static inline long opt_sc(long n, long a, long b, long c)
{
    long r;
    __asm__ __volatile__("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return r;
}

struct opt_info {
    uint8_t lector, puerto, reserva[6];
    char modelo[40];                /* el de IDENTIFY PACKET DEVICE */
    uint8_t reserva2[16];
};

struct opt_orden {                  /* 64 octetos, como los lee el núcleo */
    uint8_t lector, dir, ncdb, reserva;
    uint32_t largo, plazo_ms, hecho;
    uint8_t cdb[16];
    uint8_t sentido[18];
    uint8_t reserva2[6];
    uint64_t datos;
};

struct opt_pide {                   /* quién pide permiso para grabar (816 octetos) */
    uint64_t proceso, usuario;
    char nombre[32];
    char ruta[256];
    char texto[512];                /* lo que va a pasar (lo escribe el servicio) */
};

struct opt_nucleo {
    uint64_t servicio, lectores, grabando, para, pide, ordenes, fallos, grabando_ns;
};

/* ---------------------------------------------------------------- el servicio */
#define GRABA_ENCHUFE "hispa-grabar"    /* (abstracto: con un 0 delante) */

#define GO_ESTADO 1         /* a = 1: mirar el disco otra vez -> struct gs_estado */
#define GO_GRABAR 2         /* con el descriptor de la imagen (SCM_RIGHTS); a: GG_...; los datos: el nombre que se enseña -> nada
                             * (el trabajo empieza; se sigue con GO_ESTADO). Pregunta al usuario antes */
#define GO_BORRAR 3         /* borrar el regrabable (pregunta al usuario antes) */
#define GO_BANDEJA 4        /* a = 1 sacarla, 0 meterla */
#define GO_SECTORES 5       /* a: el primero; b: cuántos (hasta 32) -> los sectores de 2048 */
#define GO_COMPRUEBA 6      /* con el descriptor de la imagen: solo comparar el disco con ella */

#define GG_SIN_COMPROBAR 1  /* (a de GO_GRABAR) no leerlo después */
#define GG_TAO 2            /* los CD, pista a pista aunque la unidad sepa SAO */
#define GG_DESPACIO 4       /* a la velocidad más baja segura (4x en CD, 2x en DVD) */

#define GE_BIEN 0
#define GE_SIN_UNIDAD -1    /* no hay grabadora */
#define GE_DENEGADO -2      /* el usuario ha dicho que no */
#define GE_OCUPADA -3       /* ya está grabando o borrando */
#define GE_FALLO -4         /* no se puede (el motivo, en la respuesta: texto) */
#define GE_SIN_RESPUESTA -5 /* nadie ha contestado a la pregunta */
#define GE_PEDIDO -7        /* no se entiende lo pedido */

enum { GT_NADA, GT_GRABAR, GT_BORRAR, GT_COMPROBAR };

struct gs_pedido { uint32_t orden, a, b, largo; };     /* y «largo» octetos detrás */
struct gs_respuesta { uint32_t orden; int32_t estado; uint32_t largo, reserva; };

struct gs_estado {
    uint32_t hay_unidad, usuario;
    char fabricante[12], modelo[20], version[8];
    char id_ata[44];                /* lo que dice IDENTIFY PACKET DEVICE */
    uint32_t lee, graba;            /* MS_... (mmc.h) */
    uint32_t cd_sao, cd_tao, cd_buf, dvdr_buf;
    uint32_t n_perfiles;
    uint16_t perfiles[32];
    /* el disco */
    uint32_t bandeja;               /* MB_... */
    uint32_t perfil;
    char tipo[32];
    uint32_t estado;                /* MD_... */
    uint32_t borrable, sobrescribible, sin_formato, con_datos, la_graba;
    uint32_t libres, usados, sesiones, pistas;
    char volumen[64];
    /* el trabajo */
    uint32_t trabajo;               /* GT_... */
    uint32_t numero;                /* sube con cada trabajo */
    uint32_t fase;                  /* MF_... */
    uint32_t acabado;               /* 1: ha acabado (resultado) */
    int32_t resultado;              /* MG_... */
    uint32_t segundos;              /* lo que lleva */
    uint64_t hecho, total;
    char nombre[128];               /* la imagen */
    char motivo[200];               /* por qué ha fallado */
    char modo[32];
    char sha_imagen[68], sha_disco[68];
};

const char *gr_error_texto(int estado);
/* (los programas) grab_cliente.c */
int gr_conecta(void);                   /* el descriptor, o -1 */
/* una petición (con «datos» detrás y, si fd_pasa >= 0, ese descriptor); la respuesta
 * en resp (hasta «cabe»; en *largo lo que mide). El estado (GE_...); -100 si se corta */
int gr_pide(int fd, uint32_t orden, uint32_t a, uint32_t b, const void *datos, uint32_t n, int fd_pasa,
            void *resp, uint32_t cabe, uint32_t *largo);
#endif
