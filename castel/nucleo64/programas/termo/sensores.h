/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/termo/sensores.h - el Termómetro 64 (docs/64/HISPA-64.md,
 * sección 54): lo que se mide y cómo se lee, sin ventana (lo usan TERMO y
 * MTERMO, y las pruebas del anfitrión).
 *
 * De dónde sale cada cosa (todo de SOLO LEER):
 *   - el procesador: CPUID (en el programa) y sus MSR por /dev/cpu/N/msr
 *     (Termo64: como el «msr» de Linux; solo el administrador), cada núcleo
 *     en el suyo: la temperatura (19Ch y el paquete 1B1h, con la TjMax de
 *     1A2h o de la tabla de veredicto.c), la frecuencia de verdad
 *     (APERF/MPERF), por qué se frena; en AMD, el SMN (TERMO_SMN) o el PCI
 *     0:18.3 (TERMO_PCI); la potencia y los límites, potencia.c (de Pentium);
 *   - lo ocupado de cada procesador, P o E, la batería entera y los discos:
 *     /dev/termo (de todos);
 *   - los discos: SMART de los SATA y el registro de salud de los NVMe
 *     (TERMO_SALUD), entendidos por disco.c (de Pentium);
 *   - la NVIDIA: la llamada 630 (Nvidia64), su BAR0 a la vista y solo los
 *     registros de la temperatura (Maxwell, Pascal y de Turing en adelante),
 *     sin escribir nada (ni lo de encender el sensor de nouveau).
 * Con «simula» (TERMO --simula, MTERMO simula y las pruebas), todo de
 * mentira pero creíble (y lo dice): para las capturas en QEMU, que no tiene
 * sensores.
 * Las temperaturas, en décimas de grado; TM_NO, no se sabe. */
#ifndef TM_SENSORES_H
#define TM_SENSORES_H
#include <stdint.h>
#include "disco.h"

#define TM_NO ((int)0x80000000)
#define TM_CPUS 64
#define TM_GPUS 4
#define TM_DISCOS 8

typedef struct {
	int marcha;		/* 1: atiende */
	char tipo;		/* 'P', 'E' o '-' (los híbridos) */
	int temp;		/* el núcleo (décimas) */
	int mhz;		/* la frecuencia de verdad (APERF/MPERF), o 0 */
	int ocupado;		/* % (de /dev/termo), o -1 */
	int frena;		/* 19Ch: frenado ahora por temperatura o PROCHOT */
	uint64_t aperf, mperf, ocioso;	/* (lo de la vez anterior) */
} tm_cpu;

typedef struct {
	char nombre[64];	/* «NVIDIA GeForce GTX 1050 (GP107, Pascal)» */
	int temp;		/* décimas, o TM_NO */
	char porque[160];	/* si no hay temperatura: por qué (en llano) */
} tm_gpu;

typedef struct {
	int clase;		/* 1 SATA, 2 NVMe */
	int k;			/* el número en su clase */
	uint64_t sectores;	/* los suyos (de «sector» octetos): el tamaño de verdad */
	unsigned sector;
	char nombre[64];	/* «sata0», con el modelo */
	int leido;		/* 1: SMART o el registro de salud, leídos */
	int temp;		/* décimas, o TM_NO */
	struct di_disco d;	/* lo que dice disco.c */
} tm_disco;

typedef struct {
	/* el procesador */
	char fab[16], marca[64];
	int intel, amd, fam, modelo, pasos, hibrido, n_cpus;
	int dts, ptm, aperf;	/* CPUID 6: sensor, paquete, APERF/MPERF */
	int tjmax;		/* °C (0: no se sabe) */
	int tj_de_msr;		/* 1: del MSR 1A2h; 0: de la tabla (supuesta) */
	int amd_metodo;		/* 1 K8, 2 PCI 0:18.3 A4h, 3 SMN de Carrizo, 4 SMN de Zen */
	int msr;		/* 1 se leen; 0 sin permiso (no es el administrador); -1 no hay /dev/cpu */
	char no_hay[200];	/* por qué no hay temperatura del procesador (en llano), o "" */
	tm_cpu c[TM_CPUS];
	int t_paquete;		/* (1B1h o la de AMD) */
	int t_max;		/* la más alta de los núcleos y el paquete */
	int mhz_media, ocupado_medio, frenado;
	uint64_t tsc_antes;
	/* la batería (/dev/termo) */
	int bat, bat_pct, bat_cable, bat_estado, bat_min, bat_unidad;
	int bat_diseno, bat_llena, bat_queda, bat_ritmo, bat_voltaje, bat_ciclos;
	char bat_modelo[24];
	/* la NVIDIA */
	int n_gpu;
	tm_gpu g[TM_GPUS];
	char gpu_no_hay[160];
	/* los discos */
	int n_disco;
	tm_disco d[TM_DISCOS];
	/* la potencia (potencia.c, por el procesador 0) */
	int hay_rapl;
	char potencia[400];	/* lo de ahora (po_datos), sin «|» */
	int simula;
	long lecturas;		/* las veces que se ha leído todo */
} tm_estado;

extern tm_estado TM;

/* lo primero: qué hay (el procesador, la TjMax, los discos, las NVIDIA).
 * «simula»: todo de mentira (y lo dice). */
void tm_empieza(int simula);
/* cada segundo: todo lo que cambia (temperaturas, frecuencias, ocupación,
 * batería, NVIDIA); los discos, con tm_discos */
void tm_lee(void);
/* SMART y la salud de los discos (cada minuto: son órdenes al disco) */
void tm_discos(void);
/* la fase de la prueba de esfuerzo para potencia.c (0 reposo, 1 carga, 2 enfriando) */
void tm_fase(int f);
/* (la simulación) lo cargado que va el procesador (0-100): sube el calor */
void tm_simula_carga(int pct);
/* lo de cada línea: «38,5 °C» (d: 24 octetos); «—» si no se sabe */
char *tm_grados(char *d, int t);
/* la salud de la batería (% de la de fábrica), o -1 */
int tm_bat_salud(void);
/* un MSR del procesador k (1 bien; 0 no se puede): las pruebas */
int tm_msr(int k, uint32_t msr, uint64_t *v);
/* el texto del sistema (/dev/termo) o "" */
const char *tm_texto_sistema(void);
#endif
