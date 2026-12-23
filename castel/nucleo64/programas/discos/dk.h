/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/discos/dk.h - Hispa-64, h64-discos (docs/64/HISPA-64.md,
 * «Discos: particionar y formatear»): lo que DISCOS pide al sistema. En
 * Hispa-64, la llamada 602 del núcleo (Partes64: dk_hispa64.c); en Linux,
 * imágenes de disco (dk_anfitrion.c: las pruebas y las capturas), con las
 * mismas reglas: lo de las particiones de antes, protegido. */
#ifndef DK_H
#define DK_H
#include <stdint.h>
#include "disco.h"

/* la ficha de un disco o una partición: la de la llamada 602 (256 octetos) */
typedef struct {
	char nombre[16];	/* «sata0», «sata0p2», «usb0» */
	char modelo[48];	/* del disco: el modelo; de la partición: lo que dice su tabla */
	uint64_t sectores, base;	/* base: el primero, en el disco de abajo */
	uint32_t sector, clase;	/* clase: 1 NVMe, 2 SATA, 3 partición, 4 USB, 7 virtio */
	uint32_t padre, num;	/* padre: su disco (el número de ficha); num: en la tabla */
	uint32_t tabla, marcas;	/* (del disco) 0 nada, 1 MBR, 2 GPT, 3 un volumen sin tabla; DM_* */
	uint64_t escribible;
	char ruta[32];		/* dónde está montada («» si no) */
	char fs[16];		/* «FAT32», «exFAT», «NTFS»... («» si no se sabe leer) */
	uint64_t solo_leer, oct_cum, cumulos, libres;	/* libres: 0xFFFFFFFF si no se sabe */
	char etiqueta[16];
	char motivo[48];	/* por qué es de solo leer (si se sabe) */
} dk_ficha;

#define DK_MAX 64
#define DK_CLASE_NVME 1
#define DK_CLASE_SATA 2
#define DK_CLASE_PARTE 3
#define DK_CLASE_USB 4
#define DK_CLASE_VIRTIO 7	/* virtio-blk o virtio-scsi (las máquinas virtuales y los VPS) */

/* los discos y sus particiones (cada disco, seguido de las suyas); cuántas o -1 */
int dk_info(dk_ficha *f, int cabe);
/* ¿se pueden cambiar los discos? (el modo administrador: uid efectivo 0) */
int dk_admin(void);
/* tomar el disco para cambiarlo, decir qué partición se va a borrar entera
 * (formatear) y soltarlo (la tabla se vuelve a leer y se monta lo que haya).
 * 0 si va bien; si no, -1 y errno (EPERM: el del sistema o no es
 * administrador; EBUSY: con archivos abiertos o ya tomado) */
int dk_toma(const char *disco);
int dk_permite(uint64_t ini, uint64_t n);
int dk_suelta(void);
/* la carpeta donde se ve lo que hay en el volumen (para la lista de lo que
 * hay dentro): en Hispa-64, donde está montado; en el anfitrión, la que
 * diga HDISCOS_VER_<nombre>. NULL si no se ve */
const char *dk_carpeta(const dk_ficha *f);
/* para disco.c: leer de cualquier disco y escribir en el tomado */
extern const h_es dk_es;
/* (anfitrión) para las pruebas: lo que se ha querido escribir donde no se deja */
extern int dk_negadas;

#endif
