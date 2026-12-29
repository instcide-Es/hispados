/* ranuras.h - el arranque con DOS COPIAS del sistema en la tarjeta (etapa 2,
 * la etapa 2): la parte que no toca el hierro (ranuras.c),
 * para el eslabón (eslabon.c) y para el núcleo (tarjeta.c, actualiza.c).
 *
 * En la tarjeta:
 *   kernel8.img    el PRIMER ESLABÓN: pequeño, no se actualiza nunca por la red
 *   NUCLEO_A.PAQ   la ranura A: un paquete de Hispa-ARM (cabecera + kernel8.img)
 *   NUCLEO_B.PAQ   la ranura B
 *   ARRANQUE.EST   el estado: dos copias de un sector (sectores 0 y 1); vale la
 *                  buena de secuencia mayor, y se escribe SIEMPRE en la otra.
 * El diseño entero, en docs/ARM.md («Arranque con dos copias»).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_RANURAS_H
#define HISPA_RANURAS_H
#include "actualiza.h"

#define RANURAS        2
#define RAN_NINGUNA    0xFFu
#define EST_ARCHIVO    "ARRANQUE.EST"
#define EST_LARGO      1024u		/* dos sectores: dos copias */
#define ESL_ARCHIVO    "kernel8.img"
extern const char *const ranura_archivo[RANURAS];	/* NUCLEO_A.PAQ, NUCLEO_B.PAQ */
static inline char ranura_letra(int r) { return r == 0 ? 'A' : r == 1 ? 'B' : '-'; }

/* el aviso del arranque: por qué se está en la copia de respaldo (la estable
 * estropeada) o por qué ha vuelto la estable (la nueva falló) */
enum {
	AV_NADA = 0,
	AV_NUEVA_SIN_CONFIRMAR,		/* la nueva arrancó en prueba y nadie la confirmó (o se colgó) */
	AV_NUEVA_ROTA,			/* la nueva está estropeada en la tarjeta */
	AV_ESTABLE_ROTA,		/* la estable está estropeada: ha arrancado la otra */
	AV_ESTADO_PERDIDO,		/* ARRANQUE.EST no vale: elegida la buena de serie mayor */
	AV_NO_SE_APUNTA,		/* no se pudo apuntar el intento: no se prueba la nueva */
	AV_OTRA_SIN_CONFIRMAR,		/* R-1: la estable rota y la única sana no se confirmó en su prueba: se queda igual */
	AV_MAX
};
const char *aviso_texto(int a);

typedef struct {
	u64 serie;
	u16 mayor, menor, parche;
	u32 tam;			/* el paquete entero: 256 + la imagen */
	u8 sha[64];			/* SHA-512 de la imagen (el de su cabecera firmada) */
} RanuraInfo;

typedef struct {
	u32 secuencia;
	u8 estable;			/* 0 = A, 1 = B, RAN_NINGUNA */
	u8 nueva;			/* la que está «por probar» (o RAN_NINGUNA) */
	u8 intentos;			/* los que le quedan a la nueva */
	u8 aviso;			/* AV_*: mientras no sea 0, hay un aviso pendiente */
	u64 aviso_serie;		/* la serie de la que falló */
	u32 suceso;			/* sube con cada aviso nuevo (el vigía no repite) */
	RanuraInfo r[RANURAS];
} Estado;

#define EST_MAGIA "HISPAEST"
void estado_escribe(u8 *b, const Estado *e);		/* un sector (512) */
int  estado_lee(const u8 *b, Estado *e);		/* 1 si vale (magia, formato, CRC, campos) */
/* de las dos copias: la buena de secuencia mayor. 1 si alguna vale; *copia =
 * cuál es (0 o 1): la próxima escritura va a la OTRA */
int  estado_elige(const u8 *c0, const u8 *c1, Estado *e, int *copia);
/* pone el aviso (si es otro distinto del que había, sube el suceso) */
void estado_avisa(Estado *e, int aviso, u64 serie);

/* ---- la decisión del eslabón ----
 * verifica(ctx, r, info): 1 si la ranura r tiene un paquete sano (cabecera,
 * SHA-512, sello; y si el estado la conoce, el mismo SHA) y deja su info. */
enum { MODO_NORMAL = 1, MODO_PRUEBA, MODO_OTRA };
#define INTENTOS_OTRA 1		/* R-1: UNA prueba (un plazo) para la «otra» que nunca se confirmó */
typedef struct {
	int ranura;			/* la que arranca (-1: ninguna sirve) */
	int modo;
	int escribe;			/* hay que escribir el estado (nuevo) antes de saltar */
	int escribe_es_intento;		/* esa escritura es la del intento: si falla, no se prueba */
	Estado nuevo;
	int vale[RANURAS];		/* lo que se supo de cada ranura (-1: no se miró) */
	RanuraInfo info[RANURAS];
} Decision;
void ranura_decide(const Estado *e, int estado_vale, int (*verifica)(void *ctx, int r, RanuraInfo *i),
		   void *ctx, Decision *d);
/* si no se pudo escribir el intento: la estable, con AV_NO_SE_APUNTA */
void ranura_sin_intento(const Estado *e, int (*verifica)(void *ctx, int r, RanuraInfo *i), void *ctx, Decision *d);

/* ---- el bloque que el eslabón deja al núcleo (en MAPA_TRASPASO) ----
 * Se entra con x1 = ESL_MAGIA y x2 = el bloque (como el traspaso en
 * caliente, con otra magia). El núcleo no se lo cree a ciegas (K-7). */
#define ESL_MAGIA 0x4C53454150534948ULL		/* «HISPAESL» en «pequeño» */
#define ESL_LARGO 96u
typedef struct {
	int ranura, modo, aviso;
	u64 aviso_serie;
	u32 suceso, secuencia;
	u64 serie[RANURAS];
	int vale[RANURAS];
	u64 dtb;
	u32 eslabon_version;
} EslBloque;
void esl_escribe(u8 *b, const EslBloque *e);
int  esl_lee(const u8 *b, EslBloque *e);		/* 1 si vale */

/* lo que se exige a un paquete de una ranura (sin la firma: eso lo miró el
 * núcleo que lo guardó). 0 si vale; si no, el motivo. imagen = p + 256. */
const char *ranura_paquete_vale(const u8 *p, u32 tam, RanuraInfo *i);
int ranura_misma(const RanuraInfo *a, const RanuraInfo *b);	/* serie, tamaño y SHA-512 */

/* ---- tarjeta.c (el núcleo): la tarjeta y las dos copias ---- */
void tarjeta_orden(int narg, char **arg);	/* «tarjeta» */
void tarjeta_ver(int narg, char **arg);		/* «ver <archivo>» */
/* guarda el paquete (cabecera + imagen, tam octetos) en la ranura que NO es
 * la estable, lo relee y lo compara, y deja el estado con ella «por probar».
 * 1 si bien; si no, el motivo en m. *ranura: la que se ha escrito. */
int  tarjeta_guarda(const u8 *paq, u32 tam, void (*paso)(void), char *m, int n, int *ranura);
int  tarjeta_confirma(int ranura, char *m, int n);	/* la ranura pasa a ser la estable */
int  tarjeta_adopta(int ranura, char *m, int n);	/* MODO_OTRA: la arrancada pasa a ser la estable */
int  tarjeta_aviso_visto(char *m, int n);
int  tarjeta_estado(Estado *e);

/* ---- aviso.c (el núcleo): el aviso al vigía de la red local ---- */
#define AVISO_PUERTO_VIGIA 7300
#define AVISO_PUERTO_PLACA 7301
void aviso_configura(void);		/* tras cmdline.txt: «hispa.vigia=IP[:puerto]» */
void aviso_pon(u32 suceso, const char *texto);	/* hay que avisar (se repite hasta el acuse) */
void aviso_resuelto(void);		/* el aviso, quitado */
void aviso_segundo(u64 seg);		/* desde el bucle */
void aviso_recibe(u32 origen, u16 puerto, const u8 *d, int n);	/* red.c: lo que llega al 7301 */
void aviso_estado(void);		/* para «actualiza» */

#endif
