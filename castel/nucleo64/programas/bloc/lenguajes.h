/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/bloc/lenguajes.h - los colores de cada lenguaje en el
 * Bloc de notas de Hispa-64: las tablas .LEN de Hispa-Pentium (su formato,
 * en castel/nucleo32/bloc/lenguajes/CASTEL.LEN; las de serie van dentro,
 * hazlen.py; las propias, en $HOME/.config/bloc/lenguajes/) y lo que parte
 * una línea en tramos de cada clase. Cada línea empieza en un «estado» (lo
 * que viene de la de antes: un comentario de bloque abierto, una cadena
 * larga) y dice el suyo al acabar.
 * Nada va solo por el color: las palabras clave y los tipos, en negrita;
 * los comentarios, en cursiva.
 */
#ifndef LENGUAJES_H
#define LENGUAJES_H

enum { C_TEXTO, C_CLAVE, C_TIPO, C_PROPIA, C_COMENT, C_CADENA, C_NUMERO, C_DIRECTIVA, C_ETIQUETA, C_SIGNO, C_N };
enum { M_NADA, M_HTML, M_CSS, M_INI };

#define LEN_MAX 32

typedef struct {
	char nombre[48];
	char ext[160];			/* « C H CPP » */
	char archivos[160];		/* « CONFIG.SYS AUTOEXEC.BAT » */
	int distingue, al_principio, anida, numeros, modo;
	char coment[4][8];
	int n_coment;
	char coment_pal[4][16];
	int n_coment_pal;
	char bloque_a[8], bloque_c[8];
	char comillas[8];
	char largas[4][8];
	int n_largas;
	char escape;
	char *claves, *tipos, *propias;	/* « if else for » (de malloc) */
	char letras[24], inicio[24], prefijos[32];
	char directiva[8], directiva_pal[8];
	int etq_dospuntos, etq_delante, etq_numeros, etq_secciones;
	char variables[8];
} lenguaje;

typedef struct {
	int ini, fin, clase;
} tramo;

extern lenguaje lenguajes[LEN_MAX];
extern int n_lenguajes;

/* las de dentro y las de la carpeta; cuántas */
int len_carga(const char *carpeta);
/* el de un archivo (por la extensión o el nombre); -1 ninguno (texto) */
int len_de_archivo(const char *ruta);
/* los tramos de la línea s (n octetos) que empieza en el estado «e»: da el
 * estado del final. Lo que no va en ningún tramo es texto */
int len_colorea(const lenguaje *L, const char *s, int n, int e, tramo *tr, int max, int *n_tr);

#endif
