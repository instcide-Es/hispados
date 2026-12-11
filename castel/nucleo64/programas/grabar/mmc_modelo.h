/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/mmc_modelo.h - una grabadora de mentira para
 * las pruebas (docs/64/HISPA-64.md, sección 78): como QEMU no graba (su
 * ide-cd y su scsi-cd son de solo leer), esta unidad contesta las órdenes
 * MMC como una de verdad, guarda lo grabado y es estricta (escribir donde
 * no toca, sin la página 05h, sin el pliego... da el error de una unidad).
 * Con fallos a propósito: el corte del chorro de datos, «espere», un sector
 * defectuoso, lo leído distinto, el disco cambiado a mitad. */
#ifndef HISPA64_MMC_MODELO_H
#define HISPA64_MMC_MODELO_H
#include <stdint.h>

typedef struct modelo {
    /* la unidad */
    char inquiry[29];               /* fabricante (8), modelo (16), versión (4) */
    uint16_t perfiles[24];
    int n_perfiles;
    int sabe_sao, sabe_tao, sabe_buf;
    /* el disco */
    int bandeja_abierta, hay_disco, bloqueada;
    uint16_t perfil;
    int estado;                     /* 0 vacío, 1 abierto, 2 cerrado, 3 sobrescribible */
    int formateado;
    uint32_t capacidad;             /* sectores que caben */
    uint32_t escritos;              /* hasta dónde hay algo (los secuenciales: la siguiente dirección) */
    uint32_t pistas, sesiones;
    uint8_t **trozos;               /* de 32 sectores, los escritos (NULL: ceros / sin escribir) */
    uint32_t n_trozos;
    int aviso;                      /* el siguiente TUR da 06/28 (disco nuevo) */
    /* lo que se le ha dicho */
    int p05_tipo, p05_bufe, p05_modo, p05_bloque;
    int pliego;                     /* ha llegado el pliego; donde acaba */
    int32_t pliego_salida;
    uint32_t reservado;             /* RESERVE TRACK */
    int32_t sao_siguiente;          /* (SAO) el siguiente sector que se espera, desde el -150 */
    int ocupada;                    /* TUR que quedan con «espere» (02/04/07 o 04) */
    int ocupada_asc;
    int grabando;
    /* los fallos a propósito */
    int32_t corte_en;               /* el corte al llegar a este sector (-1 no) */
    int32_t defecto_en;             /* un error del disco al escribir este sector (-1 no) */
    int32_t distinto_en;            /* al leer este sector, sale cambiado (-1 no) */
    int32_t cambia_en;              /* al escribir este sector, «han cambiado el disco» (-1 no) */
    int espere_cada;                /* cada tantas escrituras, una vez «espere» (02/04/08); 0 no */
    int hostil;                     /* lo que contesta, a voleo (para buscar fallos de la lógica) */
    uint32_t semilla;
    /* lo contado */
    uint32_t ordenes, escrituras, de_escribir;   /* de_escribir: órdenes que cambian el disco */
    uint32_t cortes_salvados, esperes, borrados, formateos;
    char ultima[64];                /* la última orden (para el informe) */
} modelo;

/* «dvdram» (como la HL-DT-ST DVDRAM GUE1N del ASUS), «dvdram-sin-sao»,
 * «dvdram-sin-buf», «bd» (graba Blu-ray), «dvdrom» (solo lee), «cdrom» */
void mod_prepara(modelo *m, const char *unidad);
/* meter un disco: «cd-r», «cd-rw», «dvd-r», «dvd-rw», «dvd+r», «dvd+r-dl»,
 * «dvd+rw», «bd-r», «bd-re», «dvd-rom», «cd-rom»; con_datos: ya grabado y
 * cerrado (con un ISO 9660 dentro: «VIEJO») */
void mod_mete(modelo *m, const char *disco, int con_datos);
void mod_saca(modelo *m);
void mod_suelta(modelo *m);
/* (las pruebas de leer) un disco ya grabado y cerrado con esta imagen dentro */
void mod_carga(modelo *m, const void *d, uint32_t sectores);
/* lo grabado: n octetos desde el sector lba (0 si se ha podido) */
int mod_lee(modelo *m, uint32_t lba, void *d, uint32_t n);
/* el transporte (mmc_manda_fn) */
int mod_manda(void *yo, const uint8_t *cdb, int ncdb, int dir, void *datos, uint32_t largo, uint32_t plazo, uint32_t *hecho, uint8_t sentido[18]);
#endif
