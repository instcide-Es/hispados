/* logica64.h - Escudo de Hispa-64: lo común de ESCUDO (la orden y la
 * ventana) y ESCUDOD (el servicio al momento): dónde están las cosas, las
 * opciones, las firmas, revisar, la cuarentena, el registro, los avisos y
 * traer las firmas nuevas. El motor es el de Hispa-Pentium
 * (castel/nucleo32/escudo: motor.c, inflar.c, cvd.c, sumas.c), tal cual.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef ESCUDO64_LOGICA_H
#define ESCUDO64_LOGICA_H
#include "escudo.h"

#define RUTA 1024
#define ESCUDO64_VERSION "1.0"

/* ---- dónde ---- */
extern char dir_firmas[RUTA];		/* donde se leen las firmas */
extern char dir_estado[RUTA];		/* opciones, registro, avisos, serie */
extern char casas[RUTA];		/* /casa (ESCUDO_CASAS en las pruebas) */
void escudo_prepara(void);		/* lo primero: las rutas */
/* donde se escriben las firmas nuevas (uid 0: /sistema/escudo/firmas si hay /sistema) */
void dir_firmas_escribir(char *d);

/* ---- las opciones (opciones.txt de dir_estado) ---- */
typedef struct opciones {
	int al_momento;			/* ESCUDOD mira lo que se escribe y lo que se ejecuta */
	int antes_ejecutar;		/* y para lo que se va a ejecutar si lleva un virus */
	int zip;			/* mirar dentro de los ZIP */
	int cuarentena_sola;		/* poner en cuarentena sin preguntar (al momento, siempre) */
	int actualizar_solo;		/* traer las firmas una vez al día */
	u32 max_mb;			/* lo más que se lee entero de un archivo */
	u32 ultima_act;			/* AAAAMMDD: la última vez que se intentó */
} opciones;
extern opciones op;
void lee_opciones(void);
int guarda_opciones(void);

/* ---- las firmas ---- */
extern info_firmas inf;
extern int firmas_cargadas;
int carga_firmas(void);
void suelta_firmas(void);
u32 fecha_hoy(void);			/* AAAAMMDD (local) */
u32 dias_firmas(void);			/* 0xFFFF: sin fecha */
/* el estado en una frase; *nivel: 0 bien, 1 aviso, 2 mal */
void texto_estado(char *d, int cabe, int *nivel);
u32 total_firmas(void);
int versiones_firmas(char *d, int cabe);	/* «escbase 63, escmes 28190...» (0 si no hay VERSIONES.TXT) */

/* ---- revisar ---- */
#define MAX_HALLADOS 256
typedef struct hallado {
	char ruta[RUTA];
	char nombre[MAX_NOMBRE_VIRUS];
	char dentro[MAX_DENTRO];
	int aviso;			/* 1: no es un virus, un aviso (AUTORUN.INF) */
	int hecho;			/* 0 nada; 1 en cuarentena; 2 borrado; 3 permitido */
} hallado;
typedef struct revision {
	char raiz[RUTA];
	u32 contados;
	u64 octetos_total, octetos;
	u32 revisados, sin_mirar, cifrados, errores, n_hallados;
	hallado h[MAX_HALLADOS];
	int cortada, acabada, contando;
	char actual[RUTA];
	u32 empezo_ms, ms;
} revision;
extern revision rev;
extern int lista_todo;			/* una línea por archivo (--lista) */
extern int poner_en_cuarentena;		/* --cuarentena */
extern int callado;			/* sin escribir nada por la salida (ESCUDOD, la ventana) */
extern void (*al_avanzar)(void);	/* la ventana: la barra */
extern volatile int cortar;		/* la ventana: «Cancelar» */
void revisa(const char *ruta);		/* añade a rev (empezar: revisa_empieza) */
void revisa_empieza(const char *raiz);
void revisa_acaba(void);
/* un archivo solo (ESCUDOD): 1 encontrado (y nombre), 0 limpio, -1 no se puede */
int revisa_archivo(const char *ruta, char *nombre, int cabe);
int se_salta(const char *ruta);		/* la cuarentena, las firmas, lo de /dev y /proc */

/* ---- la cuarentena ----
 * Cada casa tiene la suya ($HOME/.config/escudo/cuarentena); lo que no es de
 * ninguna casa va a la del sistema (dir_estado/cuarentena). En cada una:
 * Qnnnnnnn.CUA (los octetos cambiados con XOR 0xA5, como Pentium: no se
 * abre ni se ejecuta por error, ni lo vuelve a «encontrar» nadie) e
 * INDICE.TXT: «Qnnnnnnn.CUA|de dónde|firma|AAAA-MM-DD HH:MM|octetos». */
#define MAX_CUARENTENA 400
typedef struct en_cuarentena {
	char archivo[16];
	char dir[RUTA];			/* la cuarentena en la que está */
	char ruta[RUTA];		/* de dónde salió */
	char nombre[MAX_NOMBRE_VIRUS];
	char cuando[20];
	u64 tam;
} en_cuarentena;
extern en_cuarentena cua[MAX_CUARENTENA];
extern u32 n_cua;
/* las que ve quien lo pide: la suya; con uid 0, también la del sistema y las de todas las casas */
void lee_cuarentena(void);
void cuarentena_de(const char *ruta, char *d);	/* la cuarentena que le toca a un archivo */
int a_cuarentena(const char *ruta, const char *nombre);	/* 0 bien */
int restaura(u32 i, char *donde);	/* 0 bien; «donde»: adónde ha vuelto (RUTA) */
int borra_de_cuarentena(u32 i);

/* ---- lo permitido (lo devuelto de la cuarentena: su SHA-256, para que
 * el servicio no lo vuelva a quitar) ---- */
int permitido(const char *ruta);
void permite(const char *ruta);

/* ---- el registro y los avisos ---- */
void apunta(const char *f, ...) __attribute__((format(printf, 1, 2)));
int lee_registro(char *d, u32 cabe);	/* las últimas líneas */
/* un aviso para el escritorio: avisos.txt (del sistema y de la casa del
 * archivo): «AAAA-MM-DD HH:MM|ruta|firma|qué se ha hecho» */
void escudo_avisa(const char *ruta, const char *firma, const char *hecho);

/* ---- traer las firmas (actualiza.c) ----
 * desde: «https://...», «http://...» o una carpeta (con CATALOGO.TXT y
 * CATALOGO.FIR). 0 hecho, 1 ya al día, <0 mal (y por qué, en «error») */
int actualiza_firmas(const char *desde, char *dice, int cabe);
extern volatile u32 act_hecho, act_total;	/* por dónde va (octetos) */
#define ORIGEN_FIRMAS "https://actualiza.hispados.es/pentium/"
#endif
