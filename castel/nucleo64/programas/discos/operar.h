/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/discos/operar.h - Hispa-64, h64-discos: lo que hace
 * DISCOS (la ventana y la orden), sin pintar nada: los discos, el mapa de
 * cada uno (sus particiones y lo que queda sin usar) y las operaciones:
 * crear, borrar, formatear, hacer activa y poner una tabla nueva. Cada una
 * toma el disco (dk_toma), lo cambia y lo suelta: el núcleo vuelve a leer la
 * tabla y monta lo que haya. Nunca se cambia el tamaño de una partición. */
#ifndef OPERAR_H
#define OPERAR_H
#include "dk.h"
#include "formato.h"

typedef struct {
	dk_ficha f[DK_MAX];
	int n;
	/* (MBR, si se ha podido leer: el modo administrador) la extendida de
	 * cada disco, que no se puede usar para una primaria */
	uint64_t ext_ini[DK_MAX], ext_n[DK_MAX];
} op_lista;

/* un trozo del mapa de un disco: una partición (parte >= 0: su ficha) o lo
 * que no se usa (parte -1; con 1 MB o más) */
typedef struct {
	uint64_t ini, n;
	int parte;
	int extendida;		/* (lo sin usar) dentro de una extendida: no vale */
} op_trozo;
#define OP_TROZOS 80

int op_lee(op_lista *l);
/* los discos (las fichas que no son particiones) */
int op_es_disco(const op_lista *l, int i);
/* el mapa del disco i (en orden); cuántos trozos */
int op_mapa(const op_lista *l, int disco, op_trozo *t, int max);
/* por qué no se puede cambiar el disco (NULL: se puede) */
const char *op_por_que_no(const op_lista *l, int disco);
/* lo que es un disco, en palabras: «Memoria USB», «Disco SATA», «Disco NVMe» */
const char *op_clase(const dk_ficha *f);
/* la tabla, en palabras */
const char *op_tabla(int tabla);
void op_tam(uint64_t sectores, uint32_t sector, char *d, int cabe);

/* las operaciones: 0 si va bien; si no, -1 y en msj, por qué. «disco» y
 * «parte»: el número de su ficha. Lo que se crea, alineado a 1 MB */
int op_crear(const op_lista *l, int disco, uint64_t ini, uint64_t n, int fs, const char *etiqueta, char *msj, int cabe);
int op_borrar(const op_lista *l, int parte, char *msj, int cabe);
/* formatear una partición (o el disco, si es un volumen sin tabla) */
int op_formatear(const op_lista *l, int parte, int fs, const char *etiqueta, char *msj, int cabe);
int op_activa(const op_lista *l, int parte, char *msj, int cabe);
/* una tabla nueva (GPT, o MBR), vacía; con fs, además una partición con
 * todo el disco y su formato (lo de una memoria USB nueva) */
int op_tabla_nueva(const op_lista *l, int disco, int gpt, int fs, const char *etiqueta, char *msj, int cabe);
/* el formato que va bien a ese tamaño (exFAT de 32 GB arriba, como Windows) */
int op_fs_para(uint64_t sectores);

#endif
