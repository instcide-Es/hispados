/* sd.h - la tarjeta micro-SD de la Raspberry Pi 3 (etapa 2): el lector EMMC
 * (el Arasan SDHCI del BCM2837, en 0x3F300000) en sd.c, y lo que no toca el
 * hierro (leer el CSD y el CID, el divisor del reloj, el estado R1) en
 * sdpura.c, que se prueba en el anfitrión.
 *
 * Todo por sondeo y por PIO (sin DMA ni interrupciones): no hay nada que
 * parar antes del salto en caliente (K-5) y cada espera tiene su tope de
 * tiempo. Sectores de 512 octetos.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_SD_H
#define HISPA_SD_H
#include "hispa.h"

#define SD_SECTOR 512u

enum { SD_SIN = 0, SD_SDSC, SD_SDHC, SD_SDXC };

typedef struct {
	int lista;		/* 1: iniciada y seleccionada */
	int tipo;		/* SD_SDSC (direcciones en octetos) / SDHC / SDXC (en sectores) */
	int v2;			/* contestó a CMD8 (especificación 2.00 o posterior) */
	int ancho;		/* 1 o 4 hilos de datos */
	u32 rca;		/* la dirección relativa que dio la tarjeta (CMD3) */
	u64 sectores;		/* de 512, según el CSD */
	u32 base_hz;		/* el reloj del lector */
	u32 reloj_hz;		/* el de la tarjeta (el que de verdad sale del divisor) */
	u32 version_hc;		/* SLOTISR_VER: versión de SDHCI (byte 2) y del fabricante (byte 3) */
	u32 cid[4], csd[4];	/* tal como los da el lector (bit 0 de [0] = bit 8 del registro) */
	u32 lecturas, escrituras, fallos;
	char fabricante[48];	/* del CID: «0x03 SD SU08G rev 8.0 (2019/04)» */
} SdInfo;
extern SdInfo sd_info;

/* sd.c: lo que toca el hierro */
int  sd_inicia(void);				/* 1 si la tarjeta queda lista */
int  sd_lee(u32 lba, u8 *b);			/* un sector; 1 si bien */
int  sd_escribe(u32 lba, const u8 *b);		/* un sector; 1 si bien (y la tarjeta ha acabado de grabarlo) */
const char *sd_motivo(void);			/* por qué falló lo último (texto) */
const char *sd_tipo_texto(int tipo);

#ifdef PRUEBA_CORTE
int  sd_corte_antes_de_escribir(void);	/* tarjeta.c: el corte de luz simulado (QEMU) */
#endif

/* sdpura.c: lo que no toca el hierro */
/* un campo [hi:lo] (hi - lo < 32) del CSD/CID de 128 bits, tal como lo deja
 * el lector SDHCI (sin la suma CRC: el bit 0 de r[0] es el bit 8) */
u32 sd_campo(const u32 r[4], int hi, int lo);
/* el tamaño, en sectores de 512, del CSD (estructura 1.0 o 2.0); 0 si el CSD
 * no tiene sentido. *estructura = 0 (SDSC) o 1 (SDHC/SDXC). */
u64 sd_csd_sectores(const u32 r[4], int *estructura);
/* el CID, en letras (el nombre de 5 letras filtrado: solo ASCII que se ve) */
void sd_cid_texto(const u32 r[4], char *b, int n);
/* el divisor para no pasar de quiero_hz con el reloj base (SDHCI 3.00: modo
 * de 10 bits, f = base / (2 N), N = 0 da la base; SDHCI 2.00: potencias de
 * 2 de 1 a 256). Devuelve los bits de CONTROL1 (8-15 y 6-7) y el reloj real. */
u32 sd_divisor(u32 base_hz, u32 quiero_hz, int v3, u32 *real_hz);
/* los errores del estado de la tarjeta (R1): 0 si no hay; si no, el primero, en texto */
const char *sd_r1_error(u32 r1);
/* el estado (bits 12:9 de R1): «tran», «prg»…  */
const char *sd_r1_estado(u32 r1);

#endif
