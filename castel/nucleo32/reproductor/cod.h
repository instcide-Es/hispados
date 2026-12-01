/* cod.h - el Reproductor: los codificadores de «Copiar el CD» (copiar.c).
 * Todos reciben lo mismo, el sonido del CD tal cual (estéreo de 16 bits a
 * 44.100 Hz, entrelazado) y lo escriben, con sus etiquetas, en un archivo ya
 * creado:
 *
 *   - FLAC: el nuestro (cflac.c), sin pérdida; se comprueba que, al
 *     decodificarlo, sale lo mismo bit a bit.
 *   - MP3: LAME 3.100 (terceros/lame, LGPL-2.0 o posterior) o shine 3.1.1
 *     (terceros/shine, LGPL-2.0: coma fija, muy ligero) en cmp3.c, el único
 *     archivo que los nombra: así LAME y shine se pueden cambiar por otros
 *     (lo que pide la LGPL) sin tocar lo demás.
 *   - OGG Vorbis: libvorbis 1.3.7 y libogg 1.3.5 (terceros, BSD) en cvorbis.c.
 *   - WAV: tal cual (para quien lo quiera grabar luego en otro CD).
 *
 * Las etiquetas: ID3v2.3 (en UTF-16, la que lee todo el mundo) en los MP3;
 * los comentarios de Vorbis en los FLAC y en los OGG; LIST INFO en los WAV.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef REPRO_COD_H
#define REPRO_COD_H
#include "so.h"

enum { CF_MP3, CF_FLAC, CF_OGG, CF_WAV, CF_FORMATOS };
/* los motores de MP3 */
enum { MP3_LAME, MP3_SHINE };

/* lo que se elige: la calidad de cada formato */
typedef struct {
	int formato;		/* CF_... */
	int kbps;		/* (MP3) 128, 192, 256 o 320; 0: VBR */
	int vbr;		/* (MP3, con kbps = 0) la calidad de LAME -V: 0 (la mejor) a 9 */
	int motor_mp3;		/* MP3_LAME o MP3_SHINE */
	int lame_q;		/* (LAME) el esfuerzo: 2 (bueno y lento) a 7 (deprisa); 5 por omisión */
	int nivel_flac;		/* 0 a 8 (como «flac -0» a «flac -8»); 5 por omisión */
	int calidad_ogg;	/* 0 a 10 (como «oggenc -q»); 6 por omisión (unos 192 kbps) */
} cod_calidad;

/* las etiquetas que se escriben (UTF-8) */
typedef struct {
	char titulo[128], artista[128], album[128], artista_disco[128], anyo[16], genero[48];
	char comentario[128];
	int pista, pistas;
	char discid[16];	/* (el identificador de CDDB, para el comentario) */
} cod_etiquetas;

typedef struct codificador codificador;
struct codificador {
	so_archivo *a;
	u32 tramas;		/* las que se esperan (las de la pista: para las cabeceras) */
	u32 dadas;
	u64 octetos;		/* los escritos */
	u8 *sal;		/* lo que espera para ir al disco (de SAL_COD en SAL_COD: el FAT
				 * de Hispa-Pentium escribe en el momento, y de poco en poco es lento) */
	u32 sal_n;
	u32 ms_escribir;	/* (para medir) lo que se ha tardado en escribir */
	void *priv;
	int (*da)(codificador *c, const i16 *pcm, u32 tramas);
	int (*acaba)(codificador *c);	/* lo que falta, y las cabeceras de nuevo */
	void (*suelta)(codificador *c);
	char error[96];
};

/* la extensión de un formato («mp3») y su nombre («MP3 192 kbps (LAME)») */
const char *cod_ext(int formato);
void cod_nombre(const cod_calidad *q, char *d, int cabe);
void cod_calidad_omision(cod_calidad *q, int formato);
/* empieza a codificar en «a» (ya creado): 0 si va bien */
int cod_abre(codificador *c, const cod_calidad *q, so_archivo *a, const cod_etiquetas *e, u32 tramas);
int cod_da(codificador *c, const i16 *pcm, u32 tramas);	/* 0 si va bien */
int cod_acaba(codificador *c);
void cod_suelta(codificador *c);

/* cada uno (cflac.c, cmp3.c, cvorbis.c; el WAV, en cod.c) */
int cflac_abre(codificador *c, int nivel, const cod_etiquetas *e);
int cmp3_abre(codificador *c, const cod_calidad *q, const cod_etiquetas *e);
int cvorbis_abre(codificador *c, int calidad, const cod_etiquetas *e);
int cwav_abre(codificador *c, const cod_etiquetas *e);

/* lo común: escribir y las etiquetas */
int cod_escribe(codificador *c, const void *d, u32 n);
int cod_vacia(codificador *c);		/* lo que espera, al disco (antes de saltar atrás) */
#define SAL_COD (256u * 1024)
/* la etiqueta ID3v2.3 entera (de so_pide; *n, lo que mide) */
u8 *cod_id3v2(const cod_etiquetas *e, u32 *n);
/* los comentarios de Vorbis (sin el bit de enmarcado), de so_pide */
u8 *cod_comentarios(const cod_etiquetas *e, const char *fabricante, u32 *n);

/* MD5 (para el STREAMINFO de FLAC) */
typedef struct { u32 a, b, c, d; u64 largo; u8 buf[64]; } md5;
void md5_empieza(md5 *m);
void md5_mas(md5 *m, const void *d, u32 n);
void md5_acaba(md5 *m, u8 suma[16]);
#endif
