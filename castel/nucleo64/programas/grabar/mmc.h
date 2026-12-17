/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/mmc.h - Hispa-64, grabar CD, DVD y Blu-ray
 * (docs/64/HISPA-64.md, sección 78): la lógica de los lectores y grabadores
 * según «SCSI Multimedia Commands» (MMC-6), escrita por nosotros desde la
 * norma. No sabe de dónde salen los paquetes: se le da la función que los
 * manda (en Hispa-64, la llamada 652 del núcleo, que los lleva por AHCI con
 * la orden PACKET; en las pruebas, la unidad de mentira de mmc_modelo.c).
 * C portable (C11 con POSIX: nanosleep), sin memoria del montón. */
#ifndef HISPA64_MMC_H
#define HISPA64_MMC_H
#include <stdint.h>

/* el transporte: manda el paquete cdb (12 o 16 octetos); dir 0 sin datos,
 * 1 del aparato (leer), 2 al aparato (escribir); «largo» octetos en
 * «datos»; «plazo» en milésimas. En *hecho, los octetos que han pasado; en
 * sentido, lo que dice el aparato si falla (los 18 de REQUEST SENSE).
 * Devuelve 0 bien; 1 el aparato dice que no (CHECK CONDITION: el sentido);
 * -1 el transporte (no hay aparato, no contesta) */
typedef int (*mmc_manda_fn)(void *yo, const uint8_t *cdb, int ncdb, int dir, void *datos, uint32_t largo,
                            uint32_t plazo_ms, uint32_t *hecho, uint8_t sentido[18]);

/* los tipos de disco (bits): lo que la unidad lee y lo que graba */
enum {
    MS_CD = 1u << 0, MS_CDR = 1u << 1, MS_CDRW = 1u << 2,
    MS_DVD = 1u << 3, MS_DVDR = 1u << 4, MS_DVDRW = 1u << 5, MS_DVDRDL = 1u << 6,
    MS_DVDPR = 1u << 7, MS_DVDPRW = 1u << 8, MS_DVDPRDL = 1u << 9, MS_DVDRAM = 1u << 10,
    MS_BD = 1u << 11, MS_BDR = 1u << 12, MS_BDRE = 1u << 13
};
#define MS_GRABABLES (MS_CDR | MS_CDRW | MS_DVDR | MS_DVDRW | MS_DVDRDL | MS_DVDPR | MS_DVDPRW | MS_DVDPRDL | MS_DVDRAM | MS_BDR | MS_BDRE)

struct mmc_unidad_info {
    char fabricante[9], modelo[17], version[5];     /* de INQUIRY, sin los blancos del final */
    uint32_t lee, graba;            /* MS_... (de la lista de perfiles de GET CONFIGURATION) */
    uint16_t perfiles[32];          /* los perfiles tal cual (para el taller) */
    int n_perfiles;
    int cd_tao, cd_sao, cd_buf;     /* rasgos 002Dh y 002Eh: pista a pista, disco de una vez, sin cortes (BUF) */
    int cd_prueba;                  /* sabe grabar «de prueba» (sin láser fuerte) */
    int dvdr_buf, dvdr_prueba;      /* rasgo 002Fh */
    int mmc_rasgos;                 /* cuántos rasgos ha dado */
};

/* la bandeja y el disco */
enum { MB_NADA, MB_ABIERTA, MB_SIN_DISCO, MB_PREPARANDOSE, MB_CON_DISCO };
enum { MD_DESCONOCIDO, MD_VACIO, MD_ABIERTO, MD_CERRADO, MD_SOBRESCRIBIBLE };

struct mmc_disco {
    int bandeja;                    /* MB_... */
    uint16_t perfil;                /* el perfil de ahora (0: ninguno) */
    const char *tipo;               /* «CD-R», «DVD+RW»... */
    uint32_t clase;                 /* su bit MS_ */
    int estado;                     /* MD_... (de READ DISC INFORMATION) */
    int borrable;                   /* regrabable (CD-RW, DVD-RW, DVD+RW, BD-RE, DVD-RAM) */
    int sobrescribible;             /* se escribe en cualquier sitio (DVD+RW, BD-RE, DVD-RAM, DVD-RW «restricted overwrite») */
    int sin_formato;                /* (los sobrescribibles) aún sin formatear */
    int con_datos;                  /* tiene un sistema de archivos (ISO 9660 o UDF) */
    int la_graba;                   /* la unidad sabe grabar este tipo */
    uint32_t sesiones, pistas;
    uint32_t libres;                /* sectores de 2048 que caben si se graba ahora */
    uint32_t usados;                /* sectores con algo (lo que ocupa) */
    uint32_t capacidad;             /* (READ CAPACITY) el último sector legible + 1 */
    char volumen[64];               /* el nombre del volumen (UTF-8), si se sabe */
};

/* lo que pasa (para la barra de progreso) */
enum { MF_NADA, MF_PREPARA, MF_GRABA, MF_CIERRA, MF_COMPRUEBA, MF_BORRA, MF_FORMATEA };
typedef void (*mmc_progreso_fn)(void *yo, int fase, uint64_t hecho, uint64_t total);
/* la imagen: n octetos desde «desde» a d; 0 si va bien */
typedef int (*mmc_lee_fn)(void *yo, uint64_t desde, void *d, uint32_t n);

/* cómo acaba lo que se pide */
enum {
    MG_BIEN = 0,
    MG_SIN_UNIDAD = -1,         /* no hay unidad o no contesta */
    MG_SIN_DISCO = -2,          /* no hay disco */
    MG_BANDEJA = -3,            /* la bandeja está abierta */
    MG_NO_VACIO = -4,           /* el disco no está vacío: no se toca */
    MG_NO_GRABA = -5,           /* esta unidad no graba este disco, o es de solo leer */
    MG_NO_CABE = -6,            /* la imagen no cabe */
    MG_CORTE = -7,              /* se ha cortado el chorro de datos (buffer underrun) */
    MG_DISCO_MAL = -8,          /* el disco da un error al grabar (defectuoso, sucio) */
    MG_FALLO = -9,              /* la unidad dice que no (otra cosa: el motivo) */
    MG_DISTINTO = -10,          /* grabado, pero al leerlo no es igual */
    MG_IMAGEN = -11,            /* no se puede leer la imagen */
    MG_NO_BORRABLE = -12,       /* el disco no se puede borrar (no es regrabable) */
    MG_CAMBIADO = -13           /* han cambiado el disco a mitad */
};

#define MMC_MOTIVO 200
typedef struct {
    mmc_manda_fn manda;
    void *yo;
    struct mmc_unidad_info info;
    int sabe;                       /* ya se le ha preguntado */
    uint8_t sentido[18];            /* el último que ha dado */
    char motivo[MMC_MOTIVO];        /* por qué ha fallado lo último (en español) */
    uint32_t reintentos;            /* veces que ha dicho «espere» al grabar */
    uint32_t forzar_tao;            /* (pruebas, o si el disco de una vez falla) pista a pista en los CD */
    uint32_t velocidad;             /* 0: la que elija la unidad; si no, kB/s para SET CD SPEED / SET STREAMING */
    uint32_t bloques_vez;           /* sectores por WRITE (32 de serie: 64 KB) */
    char modo_usado[32];            /* «disco de una vez (SAO)»... (para el informe) */
} mmc_unidad;

void mmc_prepara(mmc_unidad *u, mmc_manda_fn manda, void *yo);
/* un paquete tal cual (0, 1, -1 como el transporte; el sentido, en u->sentido) */
int mmc_paquete(mmc_unidad *u, const uint8_t *cdb, int ncdb, int dir, void *d, uint32_t n, uint32_t plazo_ms, uint32_t *hecho);
/* quién es y qué sabe (INQUIRY y GET CONFIGURATION). MG_BIEN o MG_SIN_UNIDAD */
int mmc_pregunta(mmc_unidad *u);
/* cómo está la bandeja y qué disco tiene. MG_BIEN aunque no haya disco (d->bandeja) */
int mmc_mira_disco(mmc_unidad *u, struct mmc_disco *d);
/* grabar una imagen (sectores de 2048: «octetos» se redondea con ceros) en el
 * disco vacío de ahora, de una vez y cerrándolo. Nunca escribe si el disco
 * no está vacío (o, si es sobrescribible, si tiene datos). En sha (si no es
 * NULL), el SHA-256 de la imagen tal como se ha mandado */
int mmc_graba(mmc_unidad *u, mmc_lee_fn lee, void *yo_lee, uint64_t octetos, mmc_progreso_fn pr, void *yo_pr, uint8_t sha[32]);
/* leer el disco (los «octetos» primeros) y comparar con la imagen: el SHA-256
 * de lo leído en sha_leido; MG_BIEN si es igual octeto a octeto */
int mmc_comprueba(mmc_unidad *u, mmc_lee_fn lee, void *yo_lee, uint64_t octetos, mmc_progreso_fn pr, void *yo_pr, uint8_t sha_leido[32]);
/* borrar un regrabable: CD-RW y DVD-RW, BLANK rápido; DVD+RW y BD-RE,
 * formatear si no lo está y, si lo está, dejarlo sin sistema de archivos */
int mmc_borra(mmc_unidad *u, mmc_progreso_fn pr, void *yo_pr);
/* leer n sectores de 2048 desde lba */
int mmc_lee(mmc_unidad *u, uint32_t lba, uint32_t n, void *d);
/* la bandeja: sacar (1) o meter (0); y no dejar sacarla (1) o dejar (0) */
int mmc_bandeja(mmc_unidad *u, int sacar);
int mmc_bloquea(mmc_unidad *u, int si);

/* textos */
const char *mmc_perfil_texto(uint16_t perfil);
uint32_t mmc_perfil_clase(uint16_t perfil);
const char *mmc_error_texto(int e);
/* lo que quiere decir un sentido (clave, ASC, ASCQ) en español */
void mmc_sentido_texto(const uint8_t s[18], char *t, unsigned cabe);
/* las clases MS_ en texto: «CD-R, CD-RW, DVD-R...» */
void mmc_clases_texto(uint32_t c, char *t, unsigned cabe);

/* sha256.c */
typedef struct { uint32_t h[8]; uint64_t n; uint8_t b[64]; uint32_t bn; } sha256_ctx;
void sha256_empieza(sha256_ctx *c);
void sha256_suma(sha256_ctx *c, const void *d, uint64_t n);
void sha256_acaba(sha256_ctx *c, uint8_t r[32]);
void sha256_hex(const uint8_t r[32], char h[65]);
#endif
