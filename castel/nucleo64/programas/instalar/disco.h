/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/disco.h - Hispa-64, etapa 12 (docs/64/HISPA-64.md,
 * sección 29): lo común de INSTALAR y ACTUALIZAR: la llamada 600 del núcleo
 * (Instala64), las tablas de particiones (GPT y MBR), el FAT32 hecho a pelo
 * (como mkfs.fat), el tar de HISPA64.INS, el grubenv y las entradas de
 * arranque de UEFI. */
#ifndef DISCO_H
#define DISCO_H
#include <stdint.h>
#include <stddef.h>

/* ---- la llamada 600 ---- */
enum {
	H_DISCOS = 1, H_LEE, H_ABRE, H_ESCRIBE, H_CEROS, H_RELEE, H_ESCRIBIBLE, H_CIERRA,
	H_VAR_LEE, H_VAR_ESCRIBE, H_ESTADO
};
long hi(long op, long a, long b, long c, long d);

/* las marcas de un disco (Instala64.marcas_de) */
#define DM_ARRANQUE 1		/* tiene /boot/HISPA64.BIN: la memoria del arranque */
#define DM_CASA 2		/* la casa en uso */
#define DM_OCUPADO 4		/* con archivos abiertos */
#define DM_ABIERTO 8
#define DM_SISTEMA 16		/* el sistema instalado en marcha */

typedef struct {
	char nombre[16];
	char modelo[48];
	uint64_t sectores;
	uint32_t sector, clase;	/* clase: 1 NVMe, 2 SATA, 4 USB, 7 virtio */
	uint32_t tabla, marcas;	/* tabla: 0 ninguna, 1 MBR, 2 GPT, 3 un volumen */
	uint64_t n_partes;
	uint64_t nada[4];
} h_disco;

int lista_discos(h_disco *d, int cabe);
int lee_sectores(const char *disco, uint64_t lba, uint32_t n, void *d);
int escribe_sectores(uint64_t lba, uint32_t n, const void *d);	/* en el disco abierto */
int ceros_sectores(uint64_t lba, uint64_t n);
int estado_de(const char *clave, char *d, int cabe);	/* de la línea de H_ESTADO */
/* [h64-discos] otro que lea y escriba los sectores (DISCOS: la llamada 602
 * del núcleo, o imágenes en el anfitrión); NULL (lo de siempre), la 600.
 * Devuelven 0 si va bien (y errno si no) */
typedef struct {
	int (*lee)(const char *disco, uint64_t lba, uint32_t n, void *d);
	int (*escribe)(uint64_t lba, uint32_t n, const void *d);
	int (*ceros)(uint64_t lba, uint64_t n);
} h_es;
extern const h_es *disco_es;

/* ---- las particiones ---- */
#define MAX_PARTES 128
typedef struct {
	int num;		/* el de la tabla (GPT: la entrada + 1; MBR: 1-4, 5... las lógicas) */
	uint64_t ini, n;	/* en sectores */
	uint8_t tipo[16], unica[16];	/* GPT */
	int tipo_mbr, activa;
	char nombre[80];	/* GPT: su nombre, en UTF-8 */
	char que[64];		/* lo que es, en palabras */
	int es_efi, es_ntfs, es_fat, es_windows, extendida;
	uint8_t crudo[128];	/* GPT: la entrada de antes, tal cual (se vuelve a escribir igual) */
	int con_crudo;
} h_parte;

typedef struct {
	char disco[16];
	uint64_t sectores;
	uint32_t sector;
	int tabla;		/* 0 nada, 1 MBR, 2 GPT */
	uint8_t guid[16];	/* GPT: el del disco */
	uint64_t primero, ultimo;	/* GPT: lo utilizable */
	int n;
	h_parte p[MAX_PARTES];
	int entradas_libres;	/* GPT: las de las 128 sin usar; MBR: las primarias sin usar */
	uint64_t libre_ini, libre_n;	/* el hueco libre más grande (alineado a 1 MB) */
	uint64_t hueco_mbr;	/* MBR: los sectores libres entre la MBR y la primera partición */
	int con_windows;
} h_tabla;

int lee_tabla(const char *disco, uint64_t sectores, uint32_t sector, h_tabla *t);
extern const uint8_t TIPO_EFI[16], TIPO_DATOS[16], TIPO_BIOS[16];
void guid_azar(uint8_t g[16]);
void guid_texto(const uint8_t g[16], char *d);
uint32_t crc32_(const void *d, size_t n);

/* la GPT nueva (o la de antes con las nuevas): partes[n], en t (las de
 * antes se conservan tal cual si «conserva»); escribe la de delante y la del
 * final, y la MBR protectora (con el código de arranque de GRUB si mbr_codigo) */
int escribe_gpt(h_tabla *t, const uint8_t *mbr_codigo);
/* MBR: las particiones primarias nuevas (en t, con su número), conservando el
 * resto de la MBR; con el código de arranque de GRUB si se da */
int escribe_mbr(h_tabla *t, const uint8_t *mbr_codigo);

/* el FAT32 de una partición (del disco abierto): cúmulos de spc sectores,
 * res sectores reservados, las FAT para «hasta_cum» cúmulos (0: los de la
 * partición); con la marca de la casa (Casa64) si casa */
int formatea_fat32(uint64_t ini, uint64_t n, int spc, int res, uint64_t hasta_cum, const char *etiqueta, uint32_t serie, int casa);

/* ---- el tar (ustar) ---- */
typedef struct {
	char nombre[101];
	uint64_t tam, pos;	/* pos: dónde empiezan sus datos */
} h_tar;
int tar_lista(const uint8_t *d, size_t n, h_tar *t, int cabe);
const uint8_t *tar_busca(const uint8_t *d, size_t n, const char *nombre, uint64_t *tam);

/* ---- archivos ---- */
uint8_t *lee_todo(const char *ruta, size_t *n);
int escribe_todo(const char *ruta, const void *d, size_t n);
int haz_carpetas(const char *ruta);	/* como mkdir -p (la última también) */
int copia_archivo(const char *de, const char *a, uint64_t *hecho);
int borra_arbol(const char *ruta);

/* ---- el grubenv (1024 octetos: «clave=valor» y relleno de «#») ---- */
int grubenv_lee(const char *ruta, const char *clave, char *d, int cabe);
int grubenv_pon(const char *ruta, const char **claves, const char **valores, int n);	/* las demás, fuera */

/* ---- UEFI ---- */
/* la entrada «Hispa-64» (Boot####) para \EFI\HISPA64\GRUBX64.EFI de la
 * partición EFI p (GPT) del disco, primera en BootOrder; su número o -1 */
int entrada_uefi(const h_parte *p, const char *descripcion, const char *ruta, char *msj, int cabe);

/* ---- texto ---- */
void tam_legible(uint64_t octetos, char *d, int cabe);
#endif
