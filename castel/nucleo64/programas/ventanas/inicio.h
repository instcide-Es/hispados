/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/inicio.h - Hispa-64: el menú Inicio del
 * escritorio (VENTANAS), aparte del servidor de ventanas (inicio.c).
 *
 * El menú no hace nada por su cuenta fuera de lo suyo: lo que se elige
 * (arrancar un programa, apagar, cerrar la sesión...) vuelve a VENTANAS en
 * un ini_accion, y VENTANAS lo hace. Lo que pinta lo pinta en el lienzo de
 * VENTANAS (en compone, encima de las ventanas y la barra), y lo que cambia
 * lo avisa con «dana» (los rectángulos que hay que volver a componer).
 * Lo que pasa lo dice con «di» (al puerto serie: lo miran las pruebas). */
#ifndef HISPA64_INICIO_H
#define HISPA64_INICIO_H
#include "so.h"
#include "lienzo.h"

/* lo que hay que hacer (ini_accion.que) */
enum {
	IA_NADA,
	IA_LANZA,		/* arrancar ini_accion.ruta («/PLUMA», «/AJUSTES=red»...) */
	IA_CONSOLA,		/* salir del escritorio a las órdenes */
	IA_SISTEMA,		/* «Instalar…» o «Actualizar…» */
	IA_SESION,		/* cerrar la sesión */
	IA_BLOQUEAR,
	IA_SUSPENDER,
	IA_APAGAR,		/* (ya confirmado) */
	IA_REINICIAR		/* (ya confirmado) */
};

typedef struct {
	int que;
	char ruta[600];
} ini_accion;

/* lo de VENTANAS que usa el menú (una vez, al empezar) */
typedef struct {
	lienzo *L;
	int an, al, barra;		/* la pantalla y lo alto de la barra de abajo */
	void (*dana)(int x, int y, int an, int al);
	void (*di)(const char *f, ...);
} ini_entorno;

/* quién está y qué deja hacer el equipo (cada vez que se abre) */
typedef struct {
	char casa[200];			/* la carpeta del usuario («» si no hay casa) */
	char visible[64];		/* su nombre, como se ve («Ana María»; «» sin nombre) */
	char titulo[96];		/* lo que se dice a las pruebas: «Hispa-64 · Ana María» */
	int con_uid;			/* con cuentas: sus archivos, de uid */
	unsigned uid;
	int cuentas;			/* hay sesión: «Bloquear» y «Cerrar la sesión» */
	int suspender;			/* el equipo sabe suspender */
	int sistema;			/* 0; 1 «Instalar…»; 2 «Actualizar…» */
	int ventanas;			/* las ventanas abiertas (lo dice al confirmar) */
} ini_sesion;

void ini_inicia(const ini_entorno *e);
void ini_pantalla(const ini_entorno *e);	/* [WDDM] la pantalla mide otra cosa */
void ini_abre(const ini_sesion *s);
void ini_cierra(void);
int ini_abierto(void);			/* el menú, o lo que pregunta, a la vista */
int ini_menu_abierto(void);		/* el menú (no la pregunta) */
void ini_pinta(void);			/* en compone (con el recorte puesto) */
int ini_dentro(int x, int y);		/* ¿es suyo ese punto? */
void ini_mueve(int x, int y);		/* el ratón encima */
/* un clic (boton: 1 el izquierdo, 2 el derecho): 1 si era suyo; 0 si ha
 * sido fuera (y el menú se ha cerrado: VENTANAS sigue con el clic) */
int ini_pulsa(int x, int y, int boton, ini_accion *a);
/* las teclas (SO_T_*: las flechas, Inicio, Fin, Re Pág, Av Pág, F10) y lo
 * escrito (Intro 13, Tab 9, Esc 27, el retroceso, las letras); mods:
 * SO_CON_MAYUS | SO_CON_CONTROL. Con el menú abierto, todas son suyas */
int ini_tecla(u32 t, int mods, ini_accion *a);
int ini_letra(u32 u, int mods, ini_accion *a);
int ini_rueda(int x, int y, int pasos);
/* un aviso con «Aceptar» (lo que no se ha podido hacer) */
void ini_aviso(const char *titulo, const char *texto);

#endif
