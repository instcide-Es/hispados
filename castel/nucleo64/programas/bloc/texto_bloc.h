/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/bloc/texto_bloc.h - el texto del Bloc de notas de
 * Hispa-64: las líneas (cada una en UTF-8, sin el salto), el cursor y lo
 * elegido, y deshacer y rehacer (cada cambio es «quitar» y «poner» un trozo
 * en una posición; los de letras seguidas se juntan en uno).
 * Las posiciones son (línea, octeto dentro de la línea).
 */
#ifndef TEXTO_BLOC_H
#define TEXTO_BLOC_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
	int l;			/* la línea (desde 0) */
	int c;			/* el octeto dentro de ella */
} tb_pos;

typedef struct {
	char *t;
	int n, cabe;
	int estado;		/* (los colores) cómo empieza: dentro de un comentario... */
	int estado_bien;	/* el estado de arriba vale */
} tb_linea;

/* un cambio, para deshacer */
typedef struct {
	tb_pos en;
	char *quitado;		/* lo que había (o NULL) */
	char *puesto;		/* lo que se puso (o NULL) */
	tb_pos cur_antes;	/* el cursor de antes */
	uint32_t grupo;		/* los de un mismo grupo se deshacen juntos */
} tb_cambio;

typedef struct {
	tb_linea *ln;
	int n, cabe;
	tb_pos cur, ancla;	/* el cursor y el otro extremo de lo elegido */
	int col_x;		/* la columna (en letras) a la que se quiere volver al subir y bajar */
	tb_cambio *hz;		/* lo hecho */
	int n_hz, cabe_hz;
	int n_rehacer;		/* los de detrás de n_hz que aún se pueden rehacer */
	uint32_t grupo, version;
	int juntar;		/* el último cambio admite que se le junte una letra más */
	int mal;		/* se acabó la memoria */
} tb_texto;

void tb_nuevo(tb_texto *t);
void tb_suelta(tb_texto *t);
/* todo el texto de una vez (los saltos \n, \r\n o \r): sustituye lo de ahora */
void tb_pon(tb_texto *t, const char *s, size_t n);
/* todo, con los saltos «salto» («\n» o «\r\n»); de malloc, con su largo */
char *tb_saca(const tb_texto *t, const char *salto, size_t *n);
/* lo de entre a y b (de malloc) */
char *tb_trozo(const tb_texto *t, tb_pos a, tb_pos b);
size_t tb_octetos(const tb_texto *t);

int tb_compara(tb_pos a, tb_pos b);
/* lo elegido, en orden (0 si no hay) */
int tb_eleccion(const tb_texto *t, tb_pos *a, tb_pos *b);

/* los cambios (con deshacer): quitar de a a b, poner s en p (da dónde acaba) */
void tb_quita(tb_texto *t, tb_pos a, tb_pos b);
tb_pos tb_inserta(tb_texto *t, tb_pos p, const char *s, size_t n);
/* lo elegido, por s (o quitado, con s = NULL); el cursor, detrás */
void tb_escribe(tb_texto *t, const char *s, size_t n);
/* el grupo nuevo de deshacer (lo de antes ya no se junta con lo siguiente) */
void tb_corta(tb_texto *t);
int tb_deshace(tb_texto *t);
int tb_rehace(tb_texto *t);
int tb_se_deshace(const tb_texto *t);
int tb_se_rehace(const tb_texto *t);

/* moverse: la letra siguiente o la anterior (los octetos de UTF-8 juntos),
 * la palabra, la columna en letras */
int tb_sig(const tb_texto *t, int l, int c);
int tb_ant(const tb_texto *t, int l, int c);
int tb_letras(const char *s, int n);		/* cuántas letras en n octetos */
int tb_octeto_de(const char *s, int n, int letra);	/* el octeto de la letra k */
tb_pos tb_palabra_sig(const tb_texto *t, tb_pos p);
tb_pos tb_palabra_ant(const tb_texto *t, tb_pos p);
int tb_es_de_palabra(uint32_t c);

#endif
