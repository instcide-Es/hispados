/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/c64ui.h - Correo 64: lo que comparten las
 * piezas de la ventana de hoy (ventana64.c: los tres paneles, la cinta, la
 * búsqueda y el bucle; vista64.c: el mensaje; redacta64.c: escribir;
 * cuadros64.c: los cuadros). Encima de la biblioteca de la oficina con
 * OFI_HOY (la cinta, el tema claro u oscuro, la letra a la escala) y del
 * motor del Correo de Hispa-Pentium (con sus llamadas al sistema como
 * cso_*: renombra.h).
 *
 * Carlos es daltónico: nada se distingue solo por el color. Lo no leído va
 * en negrita y con un punto delante; lo elegido, con fondo y una raya del
 * acento a la izquierda; lo destacado, con la estrella rellena; los avisos
 * (suplantación, enlaces engañosos, imágenes de fuera), con su icono y su
 * texto. */
#ifndef C64UI_H
#define C64UI_H
/* el motor (sus so_* pasan a ser cso_*) */
#include "renombra.h"
#include "motor.h"
#include "html.h"
#include "desrenombra.h"
/* la oficina */
#include "so.h"
#include "ui.h"
#include "cinta.h"
#include "hoy.h"
#include "lienzo.h"
#include "letras.h"
#include "texto.h"
#include "correo64.h"

#define C64_MAX_FILAS 20000

/* una fila de la lista (una copia de la ficha: la lista no depende del buzón) */
typedef struct {
	Ficha f;
	int car;		/* la carpeta (en la sesión de la cuenta) */
	int nivel;		/* (por hilos) la sangría */
	int hilo_n;		/* (por hilos, en la primera) cuántos hay en la conversación */
	u32 raiz;		/* (por hilos) el hilo al que pertenece */
} Fila;

enum { FOCO_CARPETAS, FOCO_LISTA, FOCO_VISTA, FOCO_BUSCAR };

typedef struct {
	int v;			/* la ventana */
	lienzo l;
	int sale, sucio;
	/* las cuentas: una sesión por cuenta (lo guardado, y conectada si se puede) */
	Sesion *ses[MAX_CUENTAS];
	int cuenta;		/* la de ahora */
	/* la geometría (coloca) */
	int y_cuerpo, al_cuerpo, y_estado;
	int x_lista, an_carpetas, x_vista, an_lista, an_vista;
	int fila_al;		/* lo alto de una fila de la lista (dos renglones) */
	int u;			/* el renglón de la letra de la interfaz */
	/* las carpetas: las filas que se ven (cuenta y carpeta; car = -1: la cuenta) */
	struct { int cuenta, car; } arbol[MAX_CUENTAS * (MAX_CARPETAS + 1)];
	int n_arbol, arbol_primera;
	/* la lista */
	Fila *filas;
	int n_filas, sel, primera;
	int hilos;		/* por conversaciones */
	/* buscar */
	char busca[200];
	int busca_cur;
	int buscando;		/* la lista es lo encontrado (en todas las carpetas de la cuenta) */
	int foco;
	/* el cuadro abierto (uno a la vez) */
	ui_cuadro *cuadro;
	void (*al_cerrar)(int id);
	/* escribir (redacta64.c): la ventana entera es la redacción */
	int redactando;
	char estado[300];
	int cancelado;
	u32 ult_pinta;		/* (tics) */
} Correo64;
extern Correo64 G;

/* ---- ventana64.c ---- */
Sesion *c64_ses(void);			/* la sesión de la cuenta de ahora */
void c64_estado(const char *f, ...);
void c64_rehaz_lista(void);		/* después de cambiar la carpeta o el buzón */
void c64_rehaz_arbol(void);
void c64_pinta(void);			/* todo, ya */
int c64_conecta(Sesion *s);		/* con la contraseña (la pide si hace falta) y los certificados */
void c64_elige_carpeta(int cuenta, int car);
int c64_espera_red(void *u);		/* (red_espera) pinta y mira «Esc» */
/* el texto de la interfaz (la letra de la oficina: lz_ui) */
#define TX_NEGRITA 1
#define TX_CURSIVA 2
#define TX_MONO 4
#define TX_SUBRAYA 8
int c64_texto(lienzo *l, int x, int base, const char *t, u32 c, int estilo, int tam);
int c64_ancho(const char *t, int estilo, int tam);
/* un texto que cabe en «an» (con «…» si no) */
int c64_texto_corta(lienzo *l, int x, int base, const char *t, int an, u32 c, int estilo, int tam);
/* los iconos del Correo (de una tinta) */
enum { CI_SOBRE, CI_SOBRE_ABIERTO, CI_ESTRELLA, CI_ESTRELLA_VACIA, CI_CLIP, CI_RESPONDIDO, CI_AVISO, CI_CANDADO, CI_CARPETA,
       CI_ENTRADA, CI_ENVIADOS, CI_BORRADORES, CI_PAPELERA, CI_BASURA, CI_ARCHIVO, CI_HILO, CI_LUPA, CI_IMAGEN, CI_PERSONA };
void c64_icono(lienzo *l, int cual, int x, int y, int t, u32 c);
/* normalizar para buscar: minúsculas y sin tildes (en d, UTF-8) */
void c64_normaliza(const char *t, char *d, int cabe);
/* las direcciones de los contactos de la Agenda (los .vcf de $HOME/.config/contactos) y la libreta */
int c64_completa(const char *escrito, char sug[][200], int max);

/* ---- vista64.c ---- */
void vista_abre_fila(const Fila *f);	/* el mensaje (o la conversación, por hilos) */
void vista_abre_eml(const char *ruta);
void vista_cierra(void);
int vista_hay(void);
void vista_pinta(lienzo *l, int x, int y, int an, int al);
int vista_raton(const so_suceso *s, int x0, int y0);
int vista_tecla(const so_suceso *s);
void vista_rueda(int pasos);
/* lo que se responde: el mensaje abierto (el último de la conversación) */
Mensaje *vista_mensaje(void);
char *vista_texto_plano(u32 *n);
u32 vista_uid(void);
int vista_car(void);

/* ---- redacta64.c ---- */
#define RD_NUEVO 0
#define RD_RESPONDER 1
#define RD_TODOS 2
#define RD_REENVIAR 3
#define RD_BORRADOR 4
void redacta_abre(int como, const char *para);
void redacta_pinta(lienzo *l);
void redacta_suceso(const so_suceso *s);
int redacta_plazo(void);		/* ms hasta la copia siguiente (0xFFFFFFFF: nada) */
void redacta_copia(void);		/* el guardado automático */
void redacta_recupera(void);		/* al abrir: si quedó una copia de otra vez */
int redacta_cierra_pregunta(void);	/* al salir: 1 si se puede (lo pregunta) */

/* ---- cuadros64.c ---- */
void cuadro_abre(ui_cuadro *q, void (*f)(int id));
/* las preguntas (con su bucle propio; lo de debajo se pinta solo) */
int pregunta(const char *titulo, const char *texto, const char *b1, const char *b2, const char *b3);
void aviso(const char *titulo, const char *texto);
int pide_clave(const char *titulo, const char *texto, char *clave, int cabe);
int pide_texto(const char *titulo, const char *texto, char *t, int cabe);
void cuadro_cuenta(int i);		/* el asistente (i < 0: una nueva) */
void cuadro_ajustes(void);
int cuadro_confia(const char *servidor);	/* «Confiar en este certificado»: 1 si se confía */
int elige_carpeta(const char *titulo);	/* una carpeta de la cuenta de ahora (-1 ninguna) */
int elige_archivo(const char *titulo, char *ruta, int cabe, int guardar);
/* el bucle de un cuadro modal: hasta que se cierra; da el id */
int cuadro_bucle(ui_cuadro *q);
#endif
