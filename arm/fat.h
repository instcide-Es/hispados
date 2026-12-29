/* fat.h - FAT32 y FAT16 de la primera partición MBR (etapa 2): listar la
 * raíz, leer un archivo, escribir uno nuevo, sustituir uno (con UNA
 * escritura de un sector para el cambio), borrar, y escribir un sector de un
 * archivo que ya existe sin tocar nada más. Solo la carpeta raíz; nombres 8.3
 * para escribir (los largos se leen y se buscan).
 *
 * No toca el hierro: trabaja sobre un «disco» de sectores de 512 octetos con
 * dos funciones (leer, escribir). En la placa es la micro-SD (tarjeta.c); en
 * el anfitrión, una imagen en memoria (pruebas_tarjeta.c), con ASan.
 *
 * TODO LO QUE VIENE DEL DISCO ES HOSTIL: cada número se mira antes de usarlo
 * (tamaños, sectores por grupo, la FAT que cabe, los grupos dentro de la
 * partición, la partición dentro del disco), las cadenas tienen tope (un
 * ciclo se ve), un archivo cuyo tamaño no cuadra con su cadena no se lee, y
 * ninguna operación da más vueltas que grupos tiene el disco.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_FAT_H
#define HISPA_FAT_H
#include "hispa.h"

#define FAT_SECTOR 512u

typedef struct {
	int (*lee)(void *ctx, u32 lba, u8 *b);		/* 1 si bien */
	int (*escribe)(void *ctx, u32 lba, const u8 *b);	/* 1 si bien */
	void (*paso)(void);		/* cada 32 sectores (el vigilante); puede ser 0 */
	void *ctx;
	u32 sectores;			/* los del disco (0: no se sabe) */
	u32 lecturas, escrituras;	/* las cuenta fat.c */
} FatDisco;

typedef struct {
	char nombre[13];		/* 8.3, con el punto y las minúsculas de NT */
	char largo[128];		/* el nombre largo en UTF-8 (o vacío) */
	u8 atributos;
	u32 primero;			/* el primer grupo (0: archivo vacío) */
	u32 tam;
	u32 lba;			/* dónde está su entrada: sector y número (0-15) */
	int ind;
	int n_lfn;			/* las entradas del nombre largo que la preceden */
	u32 lfn_lba[20];
	u8 lfn_ind[20];
} FatEntrada;

typedef struct {
	FatDisco *d;
	int tipo;			/* 16 o 32 */
	u32 part_ini, part_tam;		/* la partición (sectores absolutos) */
	u32 spc;			/* sectores por grupo */
	u32 fat_ini, fat_tam, nfats;	/* absolutos */
	int fat_activa;			/* FAT32 sin espejo: solo esa */
	int espejo;
	u32 raiz_ini, raiz_sec;		/* FAT16: la raíz fija */
	u32 raiz_grupo;			/* FAT32 */
	u32 datos_ini;
	u32 grupos;			/* los grupos de datos (del 2 al grupos + 1) */
	u32 fsinfo;			/* FAT32: el sector de FSInfo (absoluto; 0: no hay) */
	u32 libres;			/* los libres CONTADOS (0xFFFFFFFF: aún no se sabe) */
	u32 libres_dice;		/* lo que dice FSInfo (no se cree: H5) */
	u32 proximo;
	char etiqueta[12];
	char motivo[160];
	/* el sector de la FAT en memoria (para leer y escribir cadenas) */
	u32 fc_lba;
	int fc_sucio;
	u8 fc[FAT_SECTOR];
	u8 s[FAT_SECTOR];		/* el de trabajo (directorio, datos) */
	u32 s_lba;
	u32 puestos, quitados;		/* grupos ocupados y liberados (para FSInfo) */
	int sucio_mio;			/* el bit de «sucio» de FAT[1] lo ha puesto esta operación */
} Fat;

enum {
	FAT_BIEN = 0, FAT_E_DISCO = -1, FAT_E_MBR = -2, FAT_E_BPB = -3, FAT_E_NO_HAY = -4,
	FAT_E_CADENA = -5, FAT_E_LLENO = -6, FAT_E_NOMBRE = -7, FAT_E_EXISTE = -8, FAT_E_ROTO = -9,
	FAT_E_GRANDE = -10, FAT_E_NO_ES = -11,
};

int  fat_monta(Fat *f, FatDisco *d);
/* la raíz: cb devuelve 0 para seguir, otro para parar. Devuelve las entradas o <0 */
int  fat_lista(Fat *f, int (*cb)(void *dato, const FatEntrada *e), void *dato);
/* busca en la raíz por el nombre 8.3 o por el largo (sin distinguir mayúsculas
 * en ASCII). 1 encontrado, 0 no, <0 error */
int  fat_busca(Fat *f, const char *nombre, FatEntrada *e);
/* lee desde «desde» hasta n octetos. Devuelve los leídos o <0. Si la cadena no
 * cuadra con el tamaño, FAT_E_CADENA (no se lee nada a medias en silencio). */
int  fat_lee(Fat *f, const FatEntrada *e, u32 desde, u8 *b, u32 n);
/* el archivo entero, trozo a trozo (para sumas sin búfer grande) */
int  fat_recorre(Fat *f, const FatEntrada *e, void (*cb)(void *dato, const u8 *d, u32 n), void *dato);
/* el sector absoluto del sector k del archivo (para escribirlo en su sitio) */
int  fat_sector_de(Fat *f, const FatEntrada *e, u32 k, u32 *lba);
/* escribir: nuevo (FAT_E_EXISTE si ya está) o sustituir (cadena nueva; el
 * cambio, UNA escritura del sector de su entrada; luego se libera la vieja).
 * Escribir y borrar marcan el volumen «sucio» (FAT[1]) al empezar, si estaba
 * limpio, y lo dejan limpio al acabar BIEN; si fallan, se queda sucio */
int  fat_escribe(Fat *f, const char *nombre, const u8 *d, u32 n, int sustituir);
int  fat_borra(Fat *f, const char *nombre);
/* escribe EN SU SITIO el sector k de un archivo que ya existe (no cambia ni
 * la cadena ni la entrada): una escritura de un sector, y nada más (ni FSInfo
 * ni el bit de «sucio») */
int  fat_escribe_sector(Fat *f, const FatEntrada *e, u32 k, const u8 *b);
/* FSInfo al día (lo que se ha ocupado y liberado); al acabar de escribir.
 * No limpia el bit de «sucio» (eso, solo una operación que acaba bien) */
int  fat_cierra(Fat *f);
/* «config.txt» -> «CONFIG  TXT»; 1 si es un nombre 8.3 que se puede escribir */
int  fat_nombre83(const char *s, char n[11]);
const char *fat_error(int e);
u32  fat_grupo_octetos(const Fat *f);
/* el bit de «sucio» de FAT[1], solo leído: 1 sucio, 0 limpio, <0 error */
int  fat_volumen_sucio(Fat *f);
/* cuenta los grupos libres de la FAT (f->libres); lee la FAT entera */
int  fat_cuenta_libres(Fat *f);

#endif
