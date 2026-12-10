/* archivo_hoy.h - la Oficina 64 (y los accesorios de Hispa-64): el cuadro
 * de abrir y guardar de hoy, uno para todos los programas nuevos (hasta que
 * la tanda 1 del plan haga los diálogos comunes del sistema): a la
 * izquierda los sitios (Documentos, la casa, Descargas y los discos que
 * hay), a la derecha lo de la carpeta (las carpetas primero, con «▸»: una
 * forma, no un color), el nombre, el tipo y los botones. Es un ui_cuadro
 * (ui.h): lo abre y le pasa los sucesos el programa; cada vez que cambia
 * algo, ah_cambia (el sitio elegido manda al momento); al cerrarse,
 * ah_cerrado dice qué hacer.
 * Las rutas, como las de so.h («C:\DOCUMENT\carta.txt» o «/sata1/x»).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_ARCHIVO_HOY_H
#define OFI_ARCHIVO_HOY_H
#include "ui.h"

#define AH_MAX 400

typedef struct {
	int guardar;			/* 0 abrir, 1 guardar */
	const char *titulo;		/* «Abrir», «Guardar como» */
	const char *tipos;		/* «Textos (TXT, MD...)|Todos los archivos» */
	const char *const *exts;	/* las de cada tipo («TXT MD C H»; NULL o «»: todas) */
	char carpeta[700];
	char nombre[260];
	int tipo;
	char ruta[900];			/* lo elegido (ah_cerrado da 1) */
	/* (por dentro) */
	char ent[AH_MAX][120];
	unsigned char es_carpeta[AH_MAX];
	int n_ent;
	char ops[AH_MAX * 124];
	char sitios_ops[1200];
	char sitio_ruta[16][300];
	int n_sitios, sitio_antes, tipo_antes;
	char rot_carpeta[760];
	ui_control c[12];
	ui_cuadro q;
} ah_dialogo;

/* prepara el cuadro (con la carpeta, el nombre y el tipo de d); lo abre el
 * programa (cuadro_abre o ap_cuadro_abre) */
ui_cuadro *ah_cuadro(ah_dialogo *d);
/* después de cada suceso del cuadro: si se ha elegido otro sitio u otro
 * tipo, rehace la lista. 1 si ha cambiado algo */
int ah_cambia(ah_dialogo *d);
/* al cerrarse con «id»: 1 elegido (en d->ruta, la ruta entera), 0 nada
 * (cancelado), 2 hay que abrirlo otra vez (se ha entrado en una carpeta o
 * se ha subido: ah_cuadro y abrirlo) */
int ah_cerrado(ah_dialogo *d, int id);
/* la carpeta de Documentos: con usuarios, la suya («C:\USUARIOS\ANA\DOCUMENT»);
 * sin ellos, «C:\DOCUMENT», o «C:» si no la hay */
void ah_documentos(char *d, u32 cabe);

#endif
