/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/hv.h - Hispa-64, etapa 8: el protocolo de
 * las ventanas (docs/64/HISPA-64.md, sección 14), entre el servidor
 * (VENTANAS: el compositor, el escritorio y la barra) y los programas
 * (oficina/comun/so_hispa64.c), todo por memoria compartida (/dev/shm del
 * núcleo, con shm_open de musl) y futex entre procesos:
 *
 *  - /dev/shm/hispa-ventanas (hv_control): lo hace el servidor. Tiene lo
 *    que mide la pantalla, un contador «aviso» (un futex: los programas lo
 *    suben y despiertan al servidor cuando piden algo), el portapapeles y
 *    HV_MAX huecos de ventana.
 *  - Cada ventana: un hueco (hv_ventana) que el programa toma (estado de
 *    LIBRE a TOMADA, con un cmpxchg), y sus puntos en otra memoria
 *    compartida suya, /dev/shm/hv-PID-N (an x al puntos 0x00RRGGBB, de
 *    izquierda a derecha y de arriba abajo), que el servidor pone también
 *    en su memoria. El programa escribe sus puntos y dice qué rectángulo ha
 *    cambiado (sucio); el servidor lo compone en el búfer de atrás de
 *    /dev/fb0 y lo copia a la pantalla.
 *  - Los sucesos (teclas, ratón, cerrar, tamaño, foco, menú) van del
 *    servidor al programa por una cola en el hueco (ev_pon, ev_toma), con
 *    su futex («ev_aviso»).
 *  - Las peticiones del programa (título, maximizar, centrar, cerrar, un
 *    menú emergente, la forma del puntero, un búfer nuevo) son bits de
 *    «pide»: el servidor los toma con un intercambio atómico.
 * Si un programa acaba sin cerrar su ventana, el servidor lo ve (kill con
 * la señal 0 da ESRCH) y la quita.
 *
 * [estable, U2] (docs/64/HISPA-64.md, sección 37) Lo de arriba lo ve y lo
 * cambia cualquier programa: las teclas de otra ventana, también. Ahora, a
 * los programas que arranca VENTANAS (todos los que tienen ventana) les da
 * dos descriptores suyos, el 10 y el 11 (HV_ENTORNO=«10,11,MARCA»):
 *  - un socket de Unix (SOCK_SEQPACKET), el suyo con VENTANAS: por él avisa
 *    (un hv_msg HV_M_AVISO, en vez del futex común) y manda los puntos de
 *    cada ventana (HV_M_BUFER: un memfd suyo, sellado para que no encoja ni
 *    crezca, con SCM_RIGHTS); y cuando se cierra (el programa acaba),
 *    VENTANAS quita sus ventanas enseguida;
 *  - un memfd de VENTANAS, sellado (hv_bloque): sus HV_RANURAS huecos de
 *    ventana, con su cola de sucesos, que solo tienen él y VENTANAS.
 * Lo común (/dev/shm/hispa-ventanas) queda para el tamaño de la pantalla,
 * el portapapeles y los programas hechos antes (el Navegador hecho en el
 * PC, hasta que se rehaga con este so_hispa64.c: usa los huecos de antes).
 * VENTANAS no se fía de lo que lee de la memoria compartida (los tamaños,
 * los textos, los cerrojos: con límite).
 */
#ifndef HV_H
#define HV_H
#include <stdint.h>

#define HV_NOMBRE "/hispa-ventanas"
#define HV_MAGIA 0x31564848u		/* «HHV1» */
#define HV_MAX 32
#define HV_COLA 128
#define HV_PAPEL 65536

enum { HV_LIBRE, HV_TOMADA, HV_LISTA, HV_VIVA, HV_CERRADA };

/* lo que pide el programa (bits de «pide») */
#define HV_P_TITULO 1
#define HV_P_MAXIMIZA 2
#define HV_P_CENTRA 4
#define HV_P_BUFER 8			/* un búfer nuevo (buf, an, al) */
#define HV_P_MENU 16
#define HV_P_PUNTERO 32
#define HV_P_CIERRA 64
#define HV_P_SUCIO 128
/* [juegos] (SDL: los juegos y las consolas) */
#define HV_P_CRUDAS 256			/* quiere también las teclas tal cual (HV_SO_CRUDA) */
#define HV_P_COMPLETA 512		/* a pantalla completa (sin marco ni barra) */
#define HV_P_VENTANA 1024		/* de la pantalla completa, a su ventana de antes */

/* [juegos] un suceso más: una tecla tal cual, pulsada o soltada (tecla: el
 * código de Linux, KEY_*; veces: 1 pulsada, 0 soltada, 2 repetida), a la
 * ventana activa que lo ha pedido con HV_P_CRUDAS (además de SO_TECLA) */
#define HV_SO_CRUDA 100
/* [juegos] la forma del puntero sin puntero (los juegos) */
#define HV_FORMA_OCULTO 99

/* un suceso: como so_suceso (oficina/comun/so.h) */
typedef struct {
	int32_t clase, x, y;
	uint32_t tecla;
	int32_t mods, botones, veces, pasos, opcion;
	uint32_t etiqueta;
	int32_t foco;
} hv_suceso;

typedef struct {
	volatile uint32_t estado;
	volatile int32_t pid;
	volatile uint32_t pide;
	volatile uint32_t gen;		/* sube con cada búfer nuevo */
	int32_t an, al;			/* el búfer (lo de dentro de la ventana) */
	char buf[48];			/* su nombre en /dev/shm */
	char titulo[160];		/* UTF-8 */
	/* lo sucio: [sx0, sx1) x [sy0, sy1), con un cerrojo (0 libre) */
	volatile uint32_t s_cerrojo;
	int32_t sx0, sy0, sx1, sy1;
	/* el menú emergente pedido */
	int32_t menu_x, menu_y;
	uint32_t menu_grises, menu_etiqueta;
	char menu[1100];
	/* la forma del puntero: la de toda la ventana y la de hasta 16 zonas */
	int32_t forma, n_zonas;
	int32_t zona[16][5];		/* x, y, an, al, forma */
	/* los sucesos, del servidor al programa */
	volatile uint32_t ev_pon, ev_toma;
	volatile uint32_t ev_aviso;	/* (futex) */
	hv_suceso ev[HV_COLA];
} hv_ventana;

typedef struct {
	uint32_t magia, version;
	volatile int32_t servidor;	/* su pid */
	int32_t pant_an, pant_al;	/* la pantalla entera */
	int32_t libre_an, libre_al;	/* sin la barra */
	volatile uint32_t aviso;	/* (futex) los programas lo suben al pedir algo */
	volatile uint32_t p_cerrojo;	/* el portapapeles */
	uint32_t p_n;
	volatile uint32_t control;	/* 1 si Control está pulsado ahora (so_control) */
	char papel[HV_PAPEL];
	hv_ventana v[HV_MAX];
} hv_control;

/* [estable, U2] lo de cada programa que arranca VENTANAS */
#define HV_ENTORNO "HISPA_VENTANAS"
#define HV_FD_SOCK 10
#define HV_FD_BLOQUE 11
#define HV_MAGIA2 0x32564848u		/* «HHV2» */
#define HV_RANURAS 8
typedef struct {
	uint32_t magia, version;
	uint64_t marca;			/* la de HV_ENTORNO: que el bloque es el suyo */
	uint32_t nada[12];
	hv_ventana v[HV_RANURAS];
} hv_bloque;

#define HV_M_AVISO 1
#define HV_M_BUFER 2			/* con un memfd (SCM_RIGHTS): los puntos de una ranura */
typedef struct {
	uint32_t tipo;
	int32_t ranura;
	uint32_t gen;
	int32_t an, al;
} hv_msg;
#define HV_LADO_MAX 8192		/* (lo más que se acepta de ancho o de alto) */

/* ---- lo atómico y los futex, entre procesos ---- */
static inline int hv_toma(volatile uint32_t *c)
{
	while (__sync_lock_test_and_set(c, 1))
		while (*c)
			__builtin_ia32_pause();
	return 1;
}

/* [estable] con límite: el otro lado puede ser un programa que no lo suelta
 * nunca (o que lo ha puesto a 1 a propósito); 0 si no se ha tomado */
static inline int hv_toma_hasta(volatile uint32_t *c, unsigned vueltas)
{
	while (__sync_lock_test_and_set(c, 1)) {
		while (*c) {
			if (!vueltas--)
				return 0;
			__builtin_ia32_pause();
		}
	}
	return 1;
}

static inline void hv_suelta(volatile uint32_t *c)
{
	__sync_lock_release(c);
}

#include <unistd.h>
#include <sys/syscall.h>
#include <time.h>
/* (sin FUTEX_PRIVATE_FLAG: entre procesos) */
static inline void hv_despierta(volatile uint32_t *f)
{
	syscall(SYS_futex, f, 1 /* FUTEX_WAKE */, 0x7fffffff, 0, 0, 0);
}

static inline void hv_espera(volatile uint32_t *f, uint32_t visto, int ms)
{
	struct timespec t;

	t.tv_sec = ms / 1000;
	t.tv_nsec = (long)(ms % 1000) * 1000000;
	syscall(SYS_futex, f, 0 /* FUTEX_WAIT */, visto, ms >= 0 ? &t : 0, 0, 0);
}
#endif
