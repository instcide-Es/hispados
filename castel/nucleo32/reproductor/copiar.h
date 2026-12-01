/* copiar.h - el Reproductor: «Copiar el CD» (pasar las pistas de un CD de
 * música a MP3, FLAC, OGG Vorbis o WAV, con sus nombres y etiquetas). Lo usan
 * la ventana (vista.c: «Copiar el CD…») y la Consola (REPRODUCE /COPIAR, en
 * principal.c). Portable: lo del sistema, por so.h (so_cd_lee, so_cd_texto,
 * so_red_*). El diseño, en docs/MULTIMEDIA.md («Copiar el CD»).
 *
 * Se usa así: copia_prepara() (la tabla de las pistas), copia_nombres() (el
 * CD-Text, gnudb.org o «Pista 01»), se marcan las pistas y se elige el
 * formato, copia_empieza() y copia_paso() una y otra vez (cada vez trabaja
 * como mucho lo que se le diga y vuelve: así la ventana sigue viva y se puede
 * cancelar) hasta que da 0.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef REPRO_COPIAR_H
#define REPRO_COPIAR_H
#include "so.h"
#include "cod.h"

#define MAX_PISTAS_CD 99

/* de dónde han salido los nombres */
enum { NOM_NINGUNO, NOM_CDTEXT, NOM_GNUDB };

typedef struct {
	char artista[128], album[128], anyo[16], genero[48];
	char titulo[MAX_PISTAS_CD][128];
	char artista_pista[MAX_PISTAS_CD][128];	/* (vacío: el del disco) */
	int de_donde;
	char categoria[24];		/* (gnudb) */
} disco_info;

/* lo que se sabe de cómo ha ido cada pista */
enum { PI_ESPERA, PI_COPIANDO, PI_BIEN, PI_DUDOSA, PI_MAL, PI_SALTADA };

enum { CO_LISTO, CO_COPIANDO, CO_ACABADO, CO_CANCELADO, CO_ERROR };

typedef struct {
	char letra;
	so_toc toc;
	int n;					/* las pistas de sonido */
	u32 lba[MAX_PISTAS_CD], sectores[MAX_PISTAS_CD];
	int numero[MAX_PISTAS_CD];		/* (el del disco: 1, 2...) */
	int marcada[MAX_PISTAS_CD];
	u32 discid;				/* el identificador de CDDB (FreeDB, gnudb) */
	disco_info info;

	cod_calidad q;
	int segura;				/* leerlo todo dos veces y comparar */
	char raiz[MAX_RUTA];			/* dónde (en el sistema): la carpeta Música */
	char servidor[64];			/* gnudb.gnudb.org */
	u32 puerto;				/* 8880 (CDDBP) */

	/* cómo va */
	int estado;
	int actual;				/* la pista que se copia (índice) */
	u32 sector;				/* por dónde va dentro de ella */
	u32 total_sect, hechos_sect;		/* de lo marcado */
	u32 t0, t_pista;			/* (so_ms) al empezar todo y la pista */
	u32 ms_leer, ms_codificar, ms_escribir;	/* (para medir: codificar, sin lo de escribir) */
	u32 reintentos, dudosos, malos;		/* sectores: releídos, que no salían iguales, sin arreglo */
	int resultado[MAX_PISTAS_CD];		/* PI_... */
	u32 malos_pista[MAX_PISTAS_CD];
	char carpeta[MAX_RUTA];			/* la del disco (en el sistema) */
	char ruta[MAX_RUTA];			/* el archivo de ahora (en el sistema) */
	char error[160];
	codificador cod;
	so_archivo *a;
	u8 *b1, *b2, *b3;			/* lo leído (y las otras lecturas) */
	so_archivo *lista_m3u;
	int hechas;
	/* (si el sistema no sabe crear nombres largos —el FAT de Hispa-Pentium,
	 * de momento, solo crea 8+3—: «ORQUESTA\TONOSDEP\01LAPRIM.MP3»; las
	 * etiquetas llevan los nombres enteros) */
	int cortos_carpetas, cortos_archivos;
} copia_cd;

/* lee la tabla del CD de la letra; 0 si es un CD de música */
int copia_prepara(copia_cd *c, char letra);
/* los nombres: el CD-Text, y si no (y con «red»), gnudb.org; si no, «Pista 01».
 * Da de dónde (NOM_...); en «aviso», lo que ha pasado con la red */
int copia_nombres(copia_cd *c, int red, char *aviso, int cabe);
/* el título de la pista i (UTF-8): el que haya, o «Pista 01» */
void copia_titulo(const copia_cd *c, int i, char *d, int cabe);
const char *copia_artista(const copia_cd *c);	/* «Artista desconocido» si no hay */
const char *copia_album(const copia_cd *c);
/* la ruta (en UTF-8, para enseñarla) del archivo de la pista i */
void copia_ruta_de(copia_cd *c, int i, char *d, int cabe);

int copia_empieza(copia_cd *c);		/* 0 si va bien */
/* trabaja como mucho «ms» milésimas: 1 si sigue, 0 si se ha acabado */
int copia_paso(copia_cd *c, u32 ms);
void copia_cancela(copia_cd *c);
void copia_suelta(copia_cd *c);
/* lo que va (en milésimas: de 0 a 1000) de la pista y del total, y los
 * segundos que quedan (0 si aún no se sabe) */
u32 copia_va_pista(const copia_cd *c);
u32 copia_va_total(const copia_cd *c);
u32 copia_queda_s(const copia_cd *c);

/* (cddb.c) el identificador de CDDB, la consulta a gnudb.org y el CD-Text */
u32 cddb_id(const so_toc *t);
int cddb_consulta(copia_cd *c, char *error, int cabe);	/* 0 si ha encontrado el disco */
int cdtext_lee(const u8 *d, u32 n, copia_cd *c);	/* 1 si había algo (en c->info) */
#endif
