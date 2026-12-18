/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/ventanas.c - Hispa-64, etapa 8: VENTANAS, el
 * servidor de ventanas y el escritorio (docs/64/HISPA-64.md, sección 14),
 * un programa del anillo 3 con musl:
 *
 *  - tiene la pantalla (/dev/fb0, con su búfer de atrás: compone ahí y
 *    copia a la pantalla solo lo que cambia, con FBIO_HISPA_COPIA) y el
 *    teclado y el puntero (/dev/input/event0, agarrados con EVIOCGRAB);
 *  - las ventanas de los programas (el protocolo de hv.h, por memoria
 *    compartida): con su marco y su título (la activa, oscura y en negrita;
 *    las demás, claras: se distinguen por la luz y la letra, no por el
 *    color), los botones de minimizar, maximizar y cerrar (dibujados: _ □ X),
 *    arrastrarlas por el título, cambiarles el tamaño por la esquina de
 *    abajo a la derecha, el foco al pulsar, el doble clic en el título
 *    (maximizar), Alt+F4, los menús emergentes de los programas y el
 *    portapapeles;
 *  - el escritorio, al estilo del de Hispa-Pentium: el tapiz, la barra de
 *    abajo con el botón «Inicio», un botón por ventana (pulsarlo la trae
 *    delante o la minimiza) y el reloj; la tecla del logo o Ctrl+Esc abren
 *    el menú Inicio ([h64-menu-inicio] aparte, en inicio.c: el usuario,
 *    buscar, fijados, usados hace poco, todos por categorías, y Consola,
 *    Bloquear, Cerrar la sesión, Suspender, Reiniciar y Apagar).
 * Las letras, las DejaVu con suavizado (oficina/comun: letras y lienzo).
 *   VENTANAS [PROGRAMA[=ARGUMENTO] ...]   (los programas, arrancados al
 *                                         empezar: «NOTAS=/sata1/A.TXT»)
 * Lo que pasa lo dice por la salida (el puerto serie): lo miran las pruebas.
 * [etapa 10 i] (docs/64/HISPA-64.md, sección 26) Control llega también con
 * las teclas que no son letras (Ctrl + y Ctrl - del zoom del Navegador), y
 * los menús emergentes se llevan con el teclado (↑ ↓, Inicio, Fin, Intro).
 * [etapa 11 a] (sección 27) La energía, de /dev/energia (cada 2 s): la
 * batería en la barra (un icono con lo que queda, en verde, ámbar o rojo, el
 * rayo si carga, y el tanto por ciento), el aviso de «queda poca batería» al
 * 10 % (y el de «se apaga» al 3 %, que apaga el núcleo), el brillo cuando
 * cambia (con las teclas Fn) y «Suspender» en el menú Inicio si el equipo
 * sabe.
 * [etapa 12] (sección 29) En la cabecera del menú Inicio, «Instalar…»
 * (desde la memoria o el CD) o «Actualizar…» (con Hispa-64 instalado), y el
 * nombre del primer usuario.
 * [etapa 13] (sección 31) Varios usuarios: con cuentas en la casa
 * (/casa/.hispa/usuarios), el escritorio empieza con la pantalla de entrada
 * (los usuarios, la contraseña, «Entrar»; el que aún no la tiene, la pone
 * dos veces); VENTANAS sigue siendo uid 0 (tiene la pantalla y el teclado),
 * y los programas arrancan como el que ha entrado (clone con CLONE_VM y
 * CLONE_VFORK, como posix_spawn, y en el hijo setgroups, setresgid y
 * setresuid antes de execve), con HOME=/casa/NOMBRE. «Instalar…» y
 * «Actualizar…» pasan por ADMIN (la contraseña de un administrador, en una
 * ventanita); «Cerrar la sesión» vuelve a la entrada. Con Hispa-64
 * instalado y una casa de antes (sin cuentas), la primera vez pasa al primer
 * usuario (el núcleo: la llamada 601), que pone su contraseña al entrar.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <time.h>
#include <unistd.h>
#include <sys/utsname.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <poll.h>
#include <pthread.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"
#include "hv.h"
#include "wifi64.h"		/* [etapa 13] el icono del Wi-Fi (la llamada 610) */
#include "hdisp.h"
#include <sched.h>
#include <sys/syscall.h>
#include "cuentas.h"
#include "avisos.h"		/* [h64-terminal] las notificaciones */
#include "captura_v.h"		/* [h64-terminal] la captura de pantalla */
#include "camara_v.h"		/* [la cámara] la pregunta del permiso y el aviso de la barra */
#include "grabar_v.h"		/* [grabar] la pregunta «¿Grabar el disco?» y el aviso de la barra */
#include "inicio.h"		/* [h64-menu-inicio] el menú Inicio */
#include "latencia_v.h"		/* [h64-prioridad-foco] ESCRITORIO LATENCIA */
#ifndef CLONE_VM			/* (sin _GNU_SOURCE: lo de clone, de Linux) */
#define CLONE_VM 0x00000100
#define CLONE_VFORK 0x00004000
int clone(int (*)(void *), void *, int, void *, ...);
#endif

#ifndef KEY_COMPOSE
#define KEY_COMPOSE 127			/* [h64-menu-inicio] la tecla del menú */
#endif
#ifndef KEY_SYSRQ
#define KEY_SYSRQ 99			/* [h64-terminal] Impr Pant */
#endif

/* (las formas del puntero de so.h, por si la de esta rama aún no las trae) */
#ifndef SO_P_TEXTO
#define SO_P_FLECHA 0
#define SO_P_TEXTO 7
#endif

extern char **environ;

/* ---- las medidas y los colores (la luz distingue lo activo, no el tono) ---- */
#define BORDE 1
#define TITULO 28			/* el alto del título (con el borde de arriba) */
#define BARRA 34
#define BOTON 22
#define ESQUINA 14			/* la esquina para cambiar el tamaño */
#define C_TITULO_ACT 0x1F3F6E
#define C_TITULO_INACT 0xD9DDE3
#define C_BORDE_ACT 0x0E2440
#define C_BORDE_INACT 0x8A929C
#define C_FONDO_VENTANA 0xF4F4F4
#define C_BARRA 0x1E2A36
#define C_INICIO 0x2E7D32
#define C_MENU 0xFAFAFA
#define C_MENU_SEL 0x1F3F6E

static void di(const char *f, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void di(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	fputs("VENTANAS: ", stdout);
	vprintf(f, a);
	fputs("\n", stdout);
	fflush(stdout);
	va_end(a);
}

static void di_cam(const char *t) { di("%s", t); }	/* [la cámara] (camara_v.c) */

/* ---- la pantalla ---- */
static int fb = -1, ev = -1;
static u8 *fbm;
static size_t fbl;
static u32 *atras;
static int AN, AL, PASO;
static lienzo L;
static u32 *tapiz;
static hv_control *ctl;

/* ---- las ventanas ---- */
typedef struct {
	int usada, hueco;
	hv_ventana *h;			/* [estable, U2] su hueco: el de ctl->v[hueco] o una ranura de su programa */
	int cli, ranura;		/* (su programa en cli[]: -1 si es de los de antes) */
	u32 pon;			/* lo que lleva puesto en su cola (lo de VENTANAS: no se lee de la memoria compartida) */
	int x, y, an, al;		/* lo de dentro, en la pantalla */
	u32 *px;			/* el búfer del programa */
	int ban, bal;
	size_t largo;
	u32 gen;
	int min, max;
	int rx, ry, ran, ral;		/* para restaurar */
	char titulo[160];
	int pid;
	int crudas;			/* [juegos] quiere las teclas tal cual (HV_SO_CRUDA) */
	int completa;			/* [juegos] a pantalla completa */
	int cx, cy, can, cal;		/* [juegos] para volver de la pantalla completa */
} ven;
static ven W[HV_MAX];
static int orden_[HV_MAX], n_orden;	/* de abajo arriba */

/* [estable, U2] los programas arrancados por VENTANAS, cada uno con su
 * socket y su bloque de ranuras (hv.h); y lo que ha mandado para cada
 * ranura y aún no se ha puesto (los puntos de un búfer nuevo) */
#define MAX_CLI 24
#ifndef F_ADD_SEALS
#define F_ADD_SEALS 1033
#define F_GET_SEALS 1034
#define F_SEAL_SEAL 1
#define F_SEAL_SHRINK 2
#define F_SEAL_GROW 4
#endif
typedef struct {
	pid_t pid;
	int sock;			/* el lado de VENTANAS (o -1: libre) */
	hv_bloque *b;
	struct {
		u32 *px;
		size_t largo;
		u32 gen;
		int an, al;
	} nuevo[HV_RANURAS];
} cliente;
static cliente cli[MAX_CLI];
static u64 marca_cli;
static int foco = -1;

/* ---- el puntero, el teclado ---- */
static int px_ = 0, py_ = 0, nx, ny, botones, botones_nuevos;
static int shift, ctrl, alt, logo;
static int altgr;			/* [etapa 10 i] (con AltGr, Control no cuenta: hay quien lo manda con Ctrl izquierdo, como Windows a VirtualBox) */
static int arrastra = -1, ax, ay;	/* una ventana que se mueve: lo que va del puntero a su esquina */
static int estira = -1;			/* una que cambia de tamaño */
static int captura = -1;		/* la que recibe el ratón mientras se pulsa */
static u32 ult_clic_t;
static int ult_clic_x, ult_clic_y, ult_veces, ult_boton;
static int forma_puntero;

/* ---- los menús ---- */
/* [h64-menu-inicio] el menú Inicio, aparte (inicio.c: los programas, las
 * categorías, buscar, lo fijado...): aquí, «inicio_abierto» es si se ve (el
 * menú, o lo que pregunta antes de apagar) */
#define inicio_abierto ini_abierto()
static void suena(const char *wav);
static int sis_op;			/* 0 nada, 1 Instalar, 2 Actualizar */
static int emerg = -1;			/* la ventana del menú emergente abierto */
static int em_x, em_y, em_an, em_n, em_sel = -1;
static char em_op[32][120];
static u32 em_grises, em_etiqueta;
static void mueve_emerg(u32 t);		/* [etapa 10 i] */
static int saliendo;
static int reloj_min = -1;

/* ---- [etapa 13] las cuentas y la pantalla de entrada ---- */
static int con_cuentas;			/* hay cuentas en la casa */
static int entrada;			/* la pantalla de entrada, a la vista */
/* [revisión de Claude 1] los títulos de las ventanas en el registro (que va
 * en los informes: dicen documentos y páginas): solo con «ventanas=titulos»
 * en la línea del núcleo (el modo de depuración; las imágenes de prueba de
 * imagen.sh lo llevan, salvo con «ventanas=sintitulos»). Si no, el proceso */
static int tit_reg;
static cu_usuario cu[CU_MAX];
static int n_cu, ent_sel, ent_campo, ent_nueva;
static char ent_clave[2][128];		/* lo escrito (la contraseña; o la nueva y otra vez) */
static char ent_aviso[160];
static int sesion = -1;			/* el que ha entrado (en cu), o -1 */
static cu_usuario ses;
static char args_luego[1024];		/* los programas de la línea: al entrar */
/* [etapa 13, U2] «como administrador»: la contraseña la pide VENTANAS en su
 * pantalla de entrada (las teclas de /dev/input/event0, sin pasar por la
 * memoria compartida de las ventanas, que leen todos los programas) y, si
 * vale, VENTANAS arranca el programa como uid 0 */
static int ent_admin;
static char ent_luego[300];
/* [0.13.0, U2] lo que destruye, otra vez con la contraseña: a lo que arranca
 * como uid 0 (lanza_root), VENTANAS le da dos tubos (el 3, para pedir; el 4,
 * para la respuesta; HISPA_CONFIRMA=3,4): antes de borrar un disco, INSTALAR
 * pide aquí la contraseña de un administrador, que se escribe en la pantalla
 * de VENTANAS (no en la ventana: las teclas de la ventana van por la memoria
 * compartida, que pueden escribir todos los programas de la sesión), y la
 * respuesta va por el tubo, que solo tiene VENTANAS. ent_admin = 2 */
#define N_CONF 4
static struct {
	pid_t pid;
	int pide, responde;
} conf[N_CONF];
static int conf_sel = -1;		/* el de conf que espera ahora la contraseña */
static char conf_que[160];		/* lo que va a hacer (lo dice él) */
static int intenta_salir(void);
static void pinta_entrada(void);
static void ent_intenta_entrar(void);
static void lanza(const char *ruta_);

/* ---- [etapa 11 a] la energía (/dev/energia) ---- */
static struct {
	int hay, baterias, pct, cable, cargando, minutos, aviso, tapa, brillo, suspender;
} en;
static time_t en_leido;
static int aviso_oculto = -1;		/* el aviso que se ha quitado con un clic (su nivel) */
static time_t brillo_hasta;		/* hasta cuándo se ve «Brillo: N %» */
#define AVISO_AN 400
#define AVISO_AL 62

/* ---- lo que hay que volver a componer: rectángulos ---- */
#define MAX_DANO 24
static int dano[MAX_DANO][4], n_dano;

static void dana(int x, int y, int an, int al)
{
	int i;

	if (x < 0) { an += x; x = 0; }
	if (y < 0) { al += y; y = 0; }
	if (x + an > AN) an = AN - x;
	if (y + al > AL) al = AL - y;
	if (an <= 0 || al <= 0)
		return;
	/* (junto a otro que lo toque, o todo junto si ya hay muchos) */
	for (i = 0; i < n_dano; i++) {
		int *d = dano[i];

		if (x <= d[0] + d[2] && d[0] <= x + an && y <= d[1] + d[3] && d[1] <= y + al) {
			int x1 = x + an > d[0] + d[2] ? x + an : d[0] + d[2];
			int y1 = y + al > d[1] + d[3] ? y + al : d[1] + d[3];

			d[0] = x < d[0] ? x : d[0];
			d[1] = y < d[1] ? y : d[1];
			d[2] = x1 - d[0];
			d[3] = y1 - d[1];
			return;
		}
	}
	if (n_dano == MAX_DANO) {
		n_dano = 1;
		dano[0][0] = 0;
		dano[0][1] = 0;
		dano[0][2] = AN;
		dano[0][3] = AL;
		return;
	}
	dano[n_dano][0] = x;
	dano[n_dano][1] = y;
	dano[n_dano][2] = an;
	dano[n_dano][3] = al;
	n_dano++;
}

static void dana_todo(void)
{
	dana(0, 0, AN, AL);
}

/* el marco entero de la ventana (con el título y el borde) */
static void marco(ven *w, int *x, int *y, int *an, int *al)
{
	if (w->completa) {		/* [juegos] sin marco */
		*x = w->x;
		*y = w->y;
		*an = w->an;
		*al = w->al;
		return;
	}
	*x = w->x - BORDE;
	*y = w->y - TITULO;
	*an = w->an + 2 * BORDE;
	*al = w->al + TITULO + BORDE;
}

static void dana_ventana(int i)
{
	int x, y, an, al;

	marco(&W[i], &x, &y, &an, &al);
	dana(x, y, an, al);
}

/* ---- los sucesos a un programa ---- */
static void manda(int i, hv_suceso s)
{
	hv_ventana *h;

	if (i < 0 || !W[i].usada)
		return;
	h = W[i].h;
	/* ([estable] lo puesto, de VENTANAS: ev_toma lo cambia el programa, y si
	 * es un disparate, la cola sale llena) */
	if (W[i].pon - h->ev_toma >= HV_COLA)
		return;
	h->ev[W[i].pon % HV_COLA] = s;
	__sync_synchronize();
	h->ev_pon = ++W[i].pon;
	__sync_fetch_and_add(&h->ev_aviso, 1);
	hv_despierta(&h->ev_aviso);
}

static void manda_clase(int i, int clase, int a, int b)
{
	hv_suceso s;

	memset(&s, 0, sizeof s);
	s.clase = clase;
	s.x = a;
	s.y = b;
	s.foco = a;
	manda(i, s);
}

static void pon_foco(int i)
{
	if (i == foco)
		return;
	if (foco >= 0 && W[foco].usada) {
		manda_clase(foco, SO_FOCO, 0, 0);
		dana_ventana(foco);
	}
	foco = i;
	if (i >= 0) {
		manda_clase(i, SO_FOCO, 1, 0);
		dana_ventana(i);
	}
	dana(0, AL - BARRA, AN, BARRA);
	/* [h64-prioridad-foco] (docs/64/HISPA-64.md, sección 85) el núcleo sube
	 * el hilo principal del programa con el foco a INTERACTIVO y baja el del
	 * que lo tenía (la llamada 680, op 1: solo el escritorio) */
	{
		static const char *pn[] = { "tiempo real", "interactiva", "normal", "de fondo" };
		int pid = i >= 0 ? W[i].pid : 0;
		long r = syscall(680, 1, (long)(pid > 0 ? pid : 0));

		/* [revisión de Claude 1] sin el título: el registro va en los
		 * informes, y los títulos dicen documentos y páginas */
		if (i >= 0 && pid > 0)
			di("foco: proceso %d, prioridad %s", pid, r >= 0 && r <= 3 ? pn[r] : "(el núcleo no lo hace)");
		if (i >= 0 && pid > 0 && tit_reg)
			di("foco: «%s»", W[i].titulo);
	}
}

static void arriba_del_todo(int i)
{
	int k, j = -1;

	for (k = 0; k < n_orden; k++)
		if (orden_[k] == i)
			j = k;
	if (j < 0)
		return;
	for (k = j; k < n_orden - 1; k++)
		orden_[k] = orden_[k + 1];
	orden_[n_orden - 1] = i;
	dana_ventana(i);
}

/* ---- las ventanas: nuevas, cambios, fuera ---- */
/* [estable] ¿es «/hv-PID-N» con el pid del dueño? (el nombre lo escribe el
 * programa: VENTANAS, uid 0, no abre ni borra otro por él) */
static int buf_suyo(const char *b, int pid)
{
	char pre[24];
	size_t n;

	fmt(pre, sizeof pre, "/hv-%d-", pid);
	n = strlen(pre);
	return strncmp(b, pre, n) == 0 && memchr(b, 0, 48) != NULL && b[n] >= '0' && b[n] <= '9';
}

static int mapea_bufer(ven *w, hv_ventana *h)
{
	int fd, an, al;
	size_t l;
	u32 *p;
	struct stat st;

	if (w->cli >= 0) {
		/* [estable, U2] lo que ha mandado por el socket para esa ranura */
		cliente *c = &cli[w->cli];

		if (!c->nuevo[w->ranura].px || c->nuevo[w->ranura].gen != h->gen)
			return 0;
		if (w->px)
			munmap(w->px, w->largo);
		w->px = c->nuevo[w->ranura].px;
		w->largo = c->nuevo[w->ranura].largo;
		w->ban = c->nuevo[w->ranura].an;
		w->bal = c->nuevo[w->ranura].al;
		w->gen = c->nuevo[w->ranura].gen;
		c->nuevo[w->ranura].px = NULL;
		return 1;
	}
	an = h->an;
	al = h->al;
	if (an <= 0 || al <= 0 || an > HV_LADO_MAX || al > HV_LADO_MAX || !buf_suyo(h->buf, w->pid))
		return 0;
	fd = shm_open(h->buf, O_RDONLY, 0);
	if (fd < 0)
		return 0;
	l = (size_t)an * al * 4;
	/* (si es más pequeña, las páginas de más no estarían: un fallo al componer) */
	if (fstat(fd, &st) || (size_t)st.st_size < l) {
		close(fd);
		return 0;
	}
	p = mmap(0, l, PROT_READ, MAP_SHARED, fd, 0);
	close(fd);
	if (p == MAP_FAILED)
		return 0;
	if (w->px)
		munmap(w->px, w->largo);
	w->px = p;
	w->largo = l;
	w->ban = an;
	w->bal = al;
	w->gen = h->gen;
	return 1;
}

static void maximiza(int i, int si)
{
	ven *w = &W[i];

	dana_ventana(i);
	if (si && !w->max) {
		w->rx = w->x;
		w->ry = w->y;
		w->ran = w->an;
		w->ral = w->al;
		w->x = BORDE;
		w->y = TITULO;
		w->an = AN - 2 * BORDE;
		w->al = AL - BARRA - TITULO - BORDE;
		w->max = 1;
	} else if (!si && w->max) {
		w->x = w->rx;
		w->y = w->ry;
		w->an = w->ran;
		w->al = w->ral;
		w->max = 0;
	}
	dana_ventana(i);
	if (w->an != w->ban || w->al != w->bal)
		manda_clase(i, SO_TAMANO, w->an, w->al);
}

/* [juegos] a pantalla completa (sin marco ni barra), o de vuelta */
static void completa(int i, int si)
{
	ven *w = &W[i];

	dana_ventana(i);
	if (si && !w->completa) {
		w->cx = w->x;
		w->cy = w->y;
		w->can = w->an;
		w->cal = w->al;
		w->x = 0;
		w->y = 0;
		w->an = AN;
		w->al = AL;
		w->completa = 1;
		w->min = 0;
		arriba_del_todo(i);
		pon_foco(i);
		if (tit_reg) di("«%s», a pantalla completa (%dx%d)", w->titulo, AN, AL);
		else di("proceso %d, a pantalla completa (%dx%d)", w->pid, AN, AL);
	} else if (!si && w->completa) {
		w->x = w->cx;
		w->y = w->cy;
		w->an = w->can;
		w->al = w->cal;
		w->completa = 0;
		if (tit_reg) di("«%s», en su ventana (%dx%d)", w->titulo, w->an, w->al);
		else di("proceso %d, en su ventana (%dx%d)", w->pid, w->an, w->al);
		dana_todo();
	}
	dana_ventana(i);
	if (w->an != w->ban || w->al != w->bal)
		manda_clase(i, SO_TAMANO, w->an, w->al);
}

/* [juegos] la de arriba del todo, si está a pantalla completa (y no minimizada): su número, o -1 */
static int completa_arriba(void)
{
	int i;

	if (!n_orden)
		return -1;
	i = orden_[n_orden - 1];
	return W[i].completa && !W[i].min ? i : -1;
}

static int lee_clientes(void);
static u32 ms_ahora(void);
static u32 lista_desde[MAX_CLI][HV_RANURAS];	/* [estable] (nueva) desde cuándo espera su búfer cada ranura LISTA */

/* un hueco LISTA: el k de ctl->v (c = -1) o la ranura k del programa c */
static void nueva(int c, int k)
{
	hv_ventana *h = c < 0 ? &ctl->v[k] : &cli[c].b->v[k];
	int i, n = 0;
	ven *w;

	for (i = 0; i < HV_MAX && W[i].usada; i++)
		;
	if (i >= HV_MAX)
		return;
	w = &W[i];
	memset(w, 0, sizeof *w);
	w->h = h;
	w->cli = c;
	w->ranura = c < 0 ? -1 : k;
	w->hueco = c < 0 ? k : -1;
	w->pid = c < 0 ? h->pid : cli[c].pid;
	w->pon = h->ev_pon;
	if (!mapea_bufer(w, h) && c >= 0) {
		/* [estable] el búfer de un programa con socket llega por él
		 * (HV_M_BUFER) justo antes de que ponga el hueco LISTA: si lo ha
		 * hecho entre lee_clientes y mira_huecos de esta vuelta, aún no
		 * se ha leído. Se lee ya; y si no está, el hueco se queda LISTA
		 * para la vuelta siguiente (el mensaje despierta a poll), hasta
		 * 3 s. Antes se daba el hueco por malo a la primera: el programa
		 * se quedaba sin ventana para siempre (lo vio la prueba de
		 * aguante, una vez de cada 700: «no se puede poner el búfer de
		 * la ventana «Cuentas»», al dar el reloj el minuto en ese momento) */
		u32 *desde = &lista_desde[c][k];

		lee_clientes();
		if (cli[c].sock < 0) {
			*desde = 0;
			return;
		}
		if (!mapea_bufer(w, h)) {
			if (!*desde)
				*desde = ms_ahora() | 1;
			if (ms_ahora() - *desde < 3000)
				return;
			*desde = 0;
			if (tit_reg) di("no se puede poner el búfer de la ventana «%s» (no llega por su socket)", h->titulo);
			else di("no se puede poner el búfer de la ventana del proceso %d (no llega por su socket)", (int)h->pid);
			h->estado = HV_LIBRE;
			return;
		}
		*desde = 0;
	} else if (!w->px) {
		if (tit_reg) di("no se puede poner el búfer de la ventana «%s» (%s)", h->titulo, h->buf);
		else di("no se puede poner el búfer de la ventana del proceso %d (%s)", (int)h->pid, h->buf);
		h->estado = HV_LIBRE;
		return;
	}
	w->usada = 1;
	w->an = w->ban;
	w->al = w->bal;
	copia(w->titulo, h->titulo, sizeof w->titulo);
	for (int j = 0; j < HV_MAX; j++)
		if (W[j].usada)
			n++;
	/* (en cascada) */
	w->x = 40 + 28 * ((n - 1) % 8);
	w->y = 20 + TITULO + 28 * ((n - 1) % 8);
	if (w->x + w->an + BORDE > AN)
		w->x = AN - w->an - BORDE;
	if (w->y + w->al + BORDE > AL - BARRA)
		w->y = AL - BARRA - w->al - BORDE;
	if (w->x < BORDE)
		w->x = BORDE;
	if (w->y < TITULO)
		w->y = TITULO;
	orden_[n_orden++] = i;
	h->estado = HV_VIVA;
	if (tit_reg)
		di("ventana nueva «%s» del proceso %d: %dx%d%s", w->titulo, w->pid, w->an, w->al,
		   c >= 0 ? " (por su socket: solo suya)" : " (en el bloque común)");
	else
		di("ventana nueva del proceso %d: %dx%d%s", w->pid, w->an, w->al,
		   c >= 0 ? " (por su socket: solo suya)" : " (en el bloque común)");
	pon_foco(i);
	dana_ventana(i);
}

static void quita(int i, const char *por)
{
	int k, j;
	hv_ventana *h = W[i].h;

	dana_ventana(i);
	if (tit_reg) di("ventana fuera «%s» (%s)", W[i].titulo, por);
	else di("ventana fuera del proceso %d (%s)", W[i].pid, por);
	if (W[i].px)
		munmap(W[i].px, W[i].largo);
	if (W[i].cli < 0 && buf_suyo(h->buf, W[i].pid))
		shm_unlink(h->buf);
	if (W[i].cli >= 0 && cli[W[i].cli].nuevo[W[i].ranura].px) {
		cliente *c = &cli[W[i].cli];

		munmap(c->nuevo[W[i].ranura].px, c->nuevo[W[i].ranura].largo);
		c->nuevo[W[i].ranura].px = NULL;
	}
	W[i].usada = 0;
	W[i].px = NULL;
	for (k = j = 0; k < n_orden; k++)
		if (orden_[k] != i)
			orden_[j++] = orden_[k];
	n_orden = j;
	if (captura == i) captura = -1;
	if (arrastra == i) arrastra = -1;
	if (estira == i) estira = -1;
	if (emerg == i) emerg = -1;
	if (foco == i) {
		foco = -1;
		for (k = n_orden - 1; k >= 0; k--)
			if (!W[orden_[k]].min) {
				pon_foco(orden_[k]);
				break;
			}
	}
	memset((void *)h, 0, sizeof *h);
	h->estado = HV_LIBRE;
	dana(0, AL - BARRA, AN, BARRA);
}

static void abre_menu(int i)
{
	hv_ventana *h = W[i].h;
	static char menu[sizeof h->menu];
	const char *s = menu;
	int n = 0, an = 0;

	copia(menu, h->menu, sizeof menu);		/* ([estable] acotado: lo escribe el programa) */
	while (*s && n < 32) {
		int k = 0;

		while (*s && *s != '|' && k < 119)
			em_op[n][k++] = *s++;
		em_op[n][k] = 0;
		if (*s == '|')
			s++;
		if (lz_ui_ancho(em_op[n]) > an)
			an = lz_ui_ancho(em_op[n]);
		n++;
	}
	if (emerg >= 0)
		dana(em_x, em_y, em_an, em_n * 26 + 8);
	emerg = i;
	em_n = n;
	em_an = an + 40;
	em_x = W[i].x + h->menu_x;
	em_y = W[i].y + h->menu_y;
	em_grises = h->menu_grises;
	em_etiqueta = h->menu_etiqueta;
	em_sel = -1;
	if (em_x + em_an > AN)
		em_x = AN - em_an;
	if (em_y + em_n * 26 + 8 > AL - BARRA)
		em_y = AL - BARRA - em_n * 26 - 8;
	if (em_x < 0) em_x = 0;
	if (em_y < 0) em_y = 0;
	dana(em_x, em_y, em_an, em_n * 26 + 8);
}

static void cierra_emerg(int opcion)
{
	hv_suceso s;

	if (emerg < 0)
		return;
	memset(&s, 0, sizeof s);
	s.clase = SO_MENU;
	s.opcion = opcion;
	s.etiqueta = em_etiqueta;
	manda(emerg, s);
	dana(em_x, em_y, em_an, em_n * 26 + 8);
	emerg = -1;
}

/* lo que piden los programas */
static u32 ms_ahora(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (u32)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

static void mira_huecos(void)
{
	int k, i, c;
	static u32 mirado;
	int mira_vivos = 0;

	/* ([estable] ¿sigue vivo cada programa? cada segundo, ya no cada 64
	 * vueltas: ahora el bucle duerme hasta que pasa algo) */
	if (ms_ahora() - mirado >= 1000) {
		mirado = ms_ahora();
		mira_vivos = 1;
	}
	for (k = 0; k < HV_MAX; k++) {
		hv_ventana *h = &ctl->v[k];

		if (h->estado == HV_LISTA)
			nueva(-1, k);
	}
	for (c = 0; c < MAX_CLI; c++)
		if (cli[c].sock >= 0)
			/* ([estable] nueva puede leer su socket y ver que ha acabado) */
			for (k = 0; k < HV_RANURAS && cli[c].sock >= 0; k++)
				if (cli[c].b->v[k].estado == HV_LISTA)
					nueva(c, k);
	for (i = 0; i < HV_MAX; i++) {
		ven *w = &W[i];
		hv_ventana *h;
		u32 p;

		if (!w->usada)
			continue;
		h = w->h;
		p = __sync_lock_test_and_set(&h->pide, 0);
		if (p & HV_P_CIERRA) {
			quita(i, "la cierra el programa");
			continue;
		}
		if (p & HV_P_TITULO) {
			copia(w->titulo, h->titulo, sizeof w->titulo);
			dana(w->x, w->y - TITULO, w->an, TITULO);
			dana(0, AL - BARRA, AN, BARRA);
		}
		if ((p & HV_P_BUFER) || h->gen != w->gen) {
			mapea_bufer(w, h);
			/* [juegos] un búfer de otro tamaño que no viene de SO_TAMANO (el
			 * programa cambia su ventana: SDL_SetWindowSize): la ventana, a él */
			if ((p & HV_P_CRUDAS) || w->crudas) {
				if (!w->max && !w->completa && (w->ban != w->an || w->bal != w->al)) {
					dana_ventana(i);
					w->an = w->ban;
					w->al = w->bal;
				}
			}
			dana_ventana(i);
		}
		if (p & HV_P_CRUDAS)		/* [juegos] */
			w->crudas = 1;
		if (p & HV_P_COMPLETA)
			completa(i, 1);
		if (p & HV_P_VENTANA)
			completa(i, 0);
		if (p & HV_P_MAXIMIZA)
			maximiza(i, 1);
		if (p & HV_P_CENTRA) {
			dana_ventana(i);
			w->x = (AN - w->an) / 2;
			w->y = (AL - BARRA - w->al + TITULO) / 2;
			if (w->y < TITULO)
				w->y = TITULO;
			dana_ventana(i);
		}
		if (p & HV_P_SUCIO) {
			int x0, y0, x1, y1;

			/* ([estable] con límite: lo tiene también el programa) */
			if (hv_toma_hasta(&h->s_cerrojo, 2000000)) {
				x0 = h->sx0; y0 = h->sy0; x1 = h->sx1; y1 = h->sy1;
				h->sx0 = h->sy0 = h->sx1 = h->sy1 = 0;
				hv_suelta(&h->s_cerrojo);
			} else {
				x0 = y0 = 0;
				x1 = w->an;
				y1 = w->al;
			}
			if (x0 < 0) x0 = 0;
			if (y0 < 0) y0 = 0;
			if (x1 > w->an) x1 = w->an;
			if (y1 > w->al) y1 = w->al;
			/* [W10] y a lo que el programa tiene DIBUJADO (su búfer; lo de
			 * fuera es el fondo de la ventana, que no cambia por lo que
			 * dibuje): con un búfer más pequeño que la ventana (aún sin
			 * rehacer tras agrandarla), no se recompone de más */
			if (w->px && x1 > w->ban) x1 = w->ban;
			if (w->px && y1 > w->bal) y1 = w->bal;
			if (!w->min && x1 > x0 && y1 > y0)
				dana(w->x + x0, w->y + y0, x1 - x0, y1 - y0);
		}
		if (p & HV_P_MENU) {
			abre_menu(i);
			if (tit_reg) di("menú emergente de «%s» (%d opciones)", w->titulo, em_n);
			else di("menú emergente del proceso %d (%d opciones)", w->pid, em_n);
		}
		/* (cada segundo: ¿sigue vivo el programa?) */
		if (mira_vivos && kill(w->pid, 0) && errno == ESRCH)
			quita(i, "el programa ha acabado");
	}
}

/* ---- dibujar ---- */
/* una raya suavizada de 2 puntos (lz_linea va en dieciseisavos) */
static void raya_g(int x0, int y0, int x1, int y1, u32 c)
{
	lz_linea(&L, x0 * 16 + 8, y0 * 16 + 8, x1 * 16 + 8, y1 * 16 + 8, 32, c);
}

/* los botones del título: minimizar, maximizar, cerrar (de derecha a izquierda: cerrar el último) */
static void boton_titulo(int x, int y, int cual, u32 c)
{
	int cx = x + BOTON / 2, cy = y + 13;

	if (cual == 2) {	/* cerrar: una X */
		raya_g(cx - 5, cy - 5, cx + 5, cy + 5, c);
		raya_g(cx - 5, cy + 5, cx + 5, cy - 5, c);
	} else if (cual == 1) {	/* maximizar: un cuadro */
		lz_marco(&L, cx - 6, cy - 5, 12, 11, c);
		lz_rect(&L, cx - 6, cy - 5, 12, 2, c);
	} else {		/* minimizar: una raya abajo */
		lz_rect(&L, cx - 6, cy + 4, 12, 2, c);
	}
}

static void pinta_ventana(int i)
{
	ven *w = &W[i];
	int act = i == foco, x, y, an, al, f, tx;
	u32 ct = act ? C_TITULO_ACT : C_TITULO_INACT, cl = act ? 0xFFFFFF : 0x30343A;

	marco(w, &x, &y, &an, &al);
	if (w->completa)		/* [juegos] sin marco ni título */
		goto dentro;
	/* el marco y el título */
	lz_rect(&L, x, y, an, TITULO, ct);
	lz_marco(&L, x, y, an, al, act ? C_BORDE_ACT : C_BORDE_INACT);
	/* (la activa lleva además una raya clara debajo del título: se ve sin colores) */
	if (act)
		lz_rect(&L, x + 1, y + TITULO - 3, an - 2, 2, 0x9CC2F0);
	tx = x + 10;
	{
		lienzo t = L;
		int r0 = x + an - 3 * BOTON - 10;

		if (t.rx1 > r0) t.rx1 = r0;
		if (act)
			lz_ui_negrita(&t, tx, y + 19, w->titulo, cl);
		else
			lz_ui(&t, tx, y + 19, w->titulo, cl);
	}
	for (f = 0; f < 3; f++)
		boton_titulo(x + an - (3 - f) * BOTON - 4, y + 1, f, cl);
dentro:
	/* lo de dentro: el búfer del programa */
	if (w->px) {
		int van = w->ban < w->an ? w->ban : w->an, val = w->bal < w->al ? w->bal : w->al;
		int y0 = w->y > L.ry0 ? w->y : L.ry0, y1 = w->y + val < L.ry1 ? w->y + val : L.ry1;
		int x0 = w->x > L.rx0 ? w->x : L.rx0, x1 = w->x + van < L.rx1 ? w->x + van : L.rx1;
		int fy;

		for (fy = y0; fy < y1 && x1 > x0; fy++)
			memcpy(atras + (size_t)fy * PASO + x0, w->px + (size_t)(fy - w->y) * w->ban + (x0 - w->x), (size_t)(x1 - x0) * 4);
		if (van < w->an)
			lz_rect(&L, w->x + van, w->y, w->an - van, w->al, C_FONDO_VENTANA);
		if (val < w->al)
			lz_rect(&L, w->x, w->y + val, van, w->al - val, C_FONDO_VENTANA);
	} else {
		lz_rect(&L, w->x, w->y, w->an, w->al, C_FONDO_VENTANA);
	}
	/* la esquina de cambiar el tamaño: tres rayitas */
	if (!w->max && !w->completa)
		for (f = 0; f < 3; f++)
			lz_linea(&L, (w->x + w->an - 3 - f * 4) * 16, (w->y + w->al - 2) * 16, (w->x + w->an - 2) * 16, (w->y + w->al - 3 - f * 4) * 16, 16, 0x80868E);
}

static char reloj_dicho[8];

/* [etapa 11 a] la batería, a la izquierda del reloj (acaba en x1): el icono
 * (lo que queda, en verde; en ámbar al 20 % o menos, en rojo al 10 %), el
 * rayo si carga, y el tanto por ciento */
static char bat_dicha[80];

static int pinta_bateria(int x1, int y)
{
	char t[16], d[80];
	int an, x, lleno, bx, by = y + 10;
	u32 c;

	if (!en.hay || en.baterias <= 0 || en.pct < 0)
		return x1;
	fmt(t, sizeof t, "%d %%", en.pct);
	an = lz_ui_ancho(t);
	x = x1 - an;
	lz_ui(&L, x, y + 22, t, 0xFFFFFF);
	bx = x - 36;
	c = en.pct <= 10 ? 0xE04848 : en.pct <= 20 ? 0xF0A030 : 0x58C060;
	lz_marco(&L, bx, by, 26, 14, 0xFFFFFF);
	lz_rect(&L, bx + 26, by + 4, 3, 6, 0xFFFFFF);
	lleno = (22 * en.pct + 50) / 100;
	if (lleno > 0)
		lz_rect(&L, bx + 2, by + 2, lleno, 10, c);
	if (en.cargando || en.cable == 1) {
		/* el rayo (dieciseisavos) */
		int r[] = { (bx + 15) * 16, (by - 1) * 16, (bx + 8) * 16, (by + 8) * 16, (bx + 12) * 16, (by + 8) * 16,
			    (bx + 10) * 16, (by + 15) * 16, (bx + 18) * 16, (by + 5) * 16, (bx + 14) * 16, (by + 5) * 16 };

		lz_poligono(&L, r, 6, 0x202428);
		{
			int q[] = { (bx + 14) * 16, (by + 1) * 16, (bx + 10) * 16, (by + 7) * 16, (bx + 13) * 16, (by + 7) * 16,
				    (bx + 11) * 16, (by + 13) * 16, (bx + 16) * 16, (by + 6) * 16, (bx + 13) * 16, (by + 6) * 16 };

			lz_poligono(&L, q, 6, 0xFFE060);
		}
	}
	fmt(d, sizeof d, "%d %%%s%s", en.pct, en.cable == 1 ? ", con el cable" : ", sin el cable", en.cargando ? ", cargando" : "");
	if (strcmp(d, bat_dicha)) {
		strcpy(bat_dicha, d);
		di("la barra: la batería, %s", d);
	}
	return bx - 10;
}

/* [etapa 13] el Wi-Fi, a la izquierda de la batería: lo que dice el núcleo
 * (la llamada 610, HW_NUCLEO: sin esperar al servicio): si hay servicio, el
 * enlace de wlan0 y la señal. Tres arcos y un punto; con enlace, en blanco
 * los que da la señal; sin él, en gris (y una raya si no hay radio). Un clic
 * abre REDWIFI */
static long long wf_v[8];
static int wf_hay, wf_x0 = -1, wf_x1 = -1;
static char wf_dicho[80];

static int lee_wifi(void)
{
	long long v[8];
	int c;

	if (hw_610(HW_NUCLEO, (long)v, 0, 0, 0) < 0)
		v[0] = 0;
	c = !wf_hay || v[0] != wf_v[0] || v[2] != wf_v[2] || v[3] / 8 != wf_v[3] / 8;
	memcpy(wf_v, v, sizeof v);
	wf_hay = 1;
	return c;
}

static int pinta_wifi(int x1, int y)
{
	int cx, cy = y + 25, k, b = 0;
	char d[80];

	wf_x0 = wf_x1 = -1;
	if (!wf_hay || !wf_v[0])
		return x1;
	if (wf_v[2])
		b = wf_v[3] >= -55 ? 3 : wf_v[3] >= -67 ? 2 : wf_v[3] >= -78 ? 1 : 0;
	cx = x1 - 14;
	lz_circulo(&L, cx * 16, cy * 16, 2 * 16 + 8, wf_v[2] ? 0xFFFFFF : 0x8A96A2);
	for (k = 1; k <= 3; k++) {
		u32 c = wf_v[2] && k <= b ? 0xFFFFFF : 0x6A7682;
		int r = 5 * k + 1;
		/* (los arcos, de 45 en 45 grados hacia arriba: tres rayas cada uno) */
		lz_linea(&L, (cx - r) * 16, (cy - r * 4 / 10) * 16, (cx - r * 7 / 10) * 16, (cy - r * 8 / 10) * 16, 26, c);
		lz_linea(&L, (cx - r * 7 / 10) * 16, (cy - r * 8 / 10) * 16, (cx + r * 7 / 10) * 16, (cy - r * 8 / 10) * 16, 26, c);
		lz_linea(&L, (cx + r * 7 / 10) * 16, (cy - r * 8 / 10) * 16, (cx + r) * 16, (cy - r * 4 / 10) * 16, 26, c);
	}
	wf_x0 = cx - 18;
	wf_x1 = cx + 18;
	fmt(d, sizeof d, "%s%s", wf_v[2] ? "con enlace" : "sin conectar", wf_v[2] ? (b >= 3 ? ", 3 rayas" : b == 2 ? ", 2 rayas" : b == 1 ? ", 1 raya" : ", sin rayas") : "");
	if (strcmp(d, wf_dicho)) {
		strcpy(wf_dicho, d);
		di("la barra: el Wi-Fi, %s (de x %d a %d)", d, wf_x0, wf_x1);
	}
	return wf_x0 - 6;
}

/* [etapa 11 a] el aviso de la batería (encima de la barra, a la derecha) y
 * el brillo (lo mismo, un momento) */
static void caja_aviso(int *x, int *y)
{
	*x = AN - AVISO_AN - 10;
	*y = AL - BARRA - AVISO_AL - 10;
}

static int aviso_visible(void)
{
	return en.hay && en.aviso > 0 && aviso_oculto != en.aviso;
}

static void pinta_aviso(void)
{
	int x, y;
	char t[120];

	caja_aviso(&x, &y);
	if (aviso_visible()) {
		u32 c = en.aviso >= 2 ? 0xB02828 : 0xC07818;

		lz_redondeado(&L, x, y, AVISO_AN, AVISO_AL, 10, c);
		lz_marco_redondeado(&L, x, y, AVISO_AN, AVISO_AL, 10, 0xFFFFFF);
		if (en.aviso >= 2) {
			fmt(t, sizeof t, "Batería al %d %%: se apaga el equipo", en.pct);
			lz_ui_negrita(&L, x + 16, y + 24, t, 0xFFFFFF);
			lz_ui(&L, x + 16, y + 46, "Todo lo guardado queda en el disco.", 0xFFFFFF);
		} else {
			fmt(t, sizeof t, "Queda poca batería (%d %%)", en.pct);
			lz_ui_negrita(&L, x + 16, y + 24, t, 0xFFFFFF);
			lz_ui(&L, x + 16, y + 46, "Enchufe el cargador. (Un clic aquí lo quita.)", 0xFFFFFF);
		}
	} else if (en.hay && en.brillo >= 0 && time(NULL) < brillo_hasta) {
		int an = 220;

		x = AN - an - 10;
		lz_redondeado(&L, x, y + AVISO_AL - 40, an, 40, 10, 0x2C3946);
		fmt(t, sizeof t, "Brillo: %d %%", en.brillo);
		lz_ui_negrita(&L, x + 16, y + AVISO_AL - 14, t, 0xFFFFFF);
		lz_rect(&L, x + 130, y + AVISO_AL - 24, 74, 8, 0x55606C);
		lz_rect(&L, x + 130, y + AVISO_AL - 24, 74 * en.brillo / 100, 8, 0xFFE060);
	}
}

static int valor_de(const char *t, const char *k)
{
	char c[24];
	const char *p;

	fmt(c, sizeof c, "%s=", k);
	for (p = t; (p = strstr(p, c)); p++)
		if (p == t || p[-1] == ' ')
			return atoi(p + strlen(c));
	return -1;
}

/* lee /dev/energia; ¿ha cambiado algo que se vea? */
static int lee_energia(void)
{
	char t[300];
	int fd = open("/dev/energia", O_RDONLY), n, cambia = 0, antes_aviso = en.aviso, antes_brillo = en.brillo;

	if (fd < 0)
		return 0;
	n = (int)read(fd, t, sizeof t - 1);
	close(fd);
	if (n <= 0)
		return 0;
	t[n] = 0;
#define PON(campo, clave) do { int v_ = valor_de(t, clave); if (v_ != en.campo) { en.campo = v_; cambia = 1; } } while (0)
	PON(baterias, "baterias");
	PON(pct, "bateria");
	PON(cable, "cable");
	PON(cargando, "cargando");
	PON(minutos, "minutos");
	PON(aviso, "aviso");
	PON(tapa, "tapa");
	PON(brillo, "brillo");
	PON(suspender, "suspender");
#undef PON
	if (!en.hay)
		cambia = 1, antes_brillo = en.brillo;
	en.hay = 1;
	if (en.aviso != antes_aviso) {
		if (en.aviso == 1) {
			di("aviso: queda poca batería (%d %%)", en.pct);
			suena("AVISO.WAV");
		} else if (en.aviso >= 2)
			di("aviso: batería al %d %%, se apaga el equipo", en.pct);
		else
			di("aviso: la batería, sin aviso (%d %%)", en.pct);
		if (en.aviso == 0)
			aviso_oculto = -1;
	}
	if (en.brillo != antes_brillo && en.brillo >= 0) {
		brillo_hasta = time(NULL) + 3;
		di("el brillo: %d %%", en.brillo);
	}
	return cambia;
}

static void pinta_barra(void)
{
	int y = AL - BARRA, x, k, an;
	char t[64];
	time_t s = time(NULL);
	struct tm m;

	lz_rect(&L, 0, y, AN, BARRA, C_BARRA);
	lz_raya_h(&L, 0, y, AN, 0x4A5866);
	/* Inicio: verde, redondeado, con su texto (y abierto, hundido: con un marco claro) */
	lz_redondeado(&L, 4, y + 4, 92, BARRA - 8, 8, C_INICIO);
	if (inicio_abierto)
		lz_marco_redondeado(&L, 4, y + 4, 92, BARRA - 8, 8, 0xFFFFFF);
	lz_rect(&L, 14, y + 11, 12, 12, 0xFFFFFF);	/* (el disquete de la casa, sencillo) */
	lz_rect(&L, 17, y + 11, 6, 4, C_INICIO);
	lz_ui_negrita(&L, 32, y + 22, "Inicio", 0xFFFFFF);
	/* un botón por ventana */
	x = 108;
	for (k = 0; k < HV_MAX; k++) {
		ven *w = &W[k];
		lienzo b;

		if (!w->usada)
			continue;
		an = 170;
		if (x + an > AN - 90)
			break;
		lz_redondeado(&L, x, y + 4, an, BARRA - 8, 5, k == foco ? 0x46586B : 0x2C3946);
		if (k == foco)
			lz_rect(&L, x + 6, y + BARRA - 7, an - 12, 3, 0xFFFFFF);	/* (la activa: subrayada) */
		b = L;
		if (b.rx1 > x + an - 6) b.rx1 = x + an - 6;
		if (w->min)
			lz_ui(&b, x + 8, y + 22, "(", 0xC8D0D8), lz_ui(&b, x + 8 + lz_ui_ancho("("), y + 22, w->titulo, 0xC8D0D8);
		else
			lz_ui(&b, x + 8, y + 22, w->titulo, 0xFFFFFF);
		x += an + 6;
	}
	/* el reloj, en la hora local (la zona llega en TZ y /etc/localtime) */
	localtime_r(&s, &m);
	fmt(t, sizeof t, "%02d:%02d", m.tm_hour, m.tm_min);
	if (strcmp(t, reloj_dicho)) {	/* (para las pruebas: lo que se pinta, por el puerto serie) */
		strcpy(reloj_dicho, t);
		di("la barra: el reloj, las %s", t);
	}
	lz_ui_negrita(&L, AN - 12 - lz_ui_ancho_negrita(t), y + 22, t, 0xFFFFFF);
	/* [h64-terminal] la campana; [la cámara] y, mientras está encendida, su aviso */
	grabv_barra(&L, camv_barra(&L, avisos_barra(&L, pinta_wifi(pinta_bateria(AN - 24 - lz_ui_ancho_negrita("00:00"), y), y), y), y), y);	/* [grabar] y el suyo */
}

static void pinta_emerg(void)
{
	int k, y = em_y + 4;

	lz_rect(&L, em_x, em_y, em_an, em_n * 26 + 8, C_MENU);
	lz_marco(&L, em_x, em_y, em_an, em_n * 26 + 8, 0x5A6470);
	for (k = 0; k < em_n; k++) {
		int gris = (em_grises >> k) & 1;

		if (!strcmp(em_op[k], "-")) {
			lz_raya_h(&L, em_x + 6, y + 13, em_an - 12, 0xB0B6BE);
		} else if (em_sel == k && !gris) {
			lz_rect(&L, em_x + 3, y, em_an - 6, 26, C_MENU_SEL);
			lz_ui_negrita(&L, em_x + 16, y + 18, em_op[k], 0xFFFFFF);
		} else {
			lz_ui(&L, em_x + 16, y + 18, em_op[k], gris ? 0xA0A4AA : 0x1A1E24);
		}
		y += 26;
	}
}

/* el puntero: la flecha (negra con borde blanco) o la I del texto */
static const char *flecha[] = {
	"X", "XX", "X.X", "X..X", "X...X", "X....X", "X.....X", "X......X", "X.......X",
	"X........X", "X.....XXXXX", "X..X..X", "X.X X..X", "XX  X..X", "X    X..X", "     X..X", "      XX", 0
};

static void pinta_puntero(void)
{
	int f, c;

	if (forma_puntero == SO_P_TEXTO) {
		lz_rect(&L, px_ - 1, py_ - 8, 3, 17, 0xFFFFFF);
		lz_rect(&L, px_ - 4, py_ - 9, 9, 3, 0xFFFFFF);
		lz_rect(&L, px_ - 4, py_ + 7, 9, 3, 0xFFFFFF);
		lz_rect(&L, px_, py_ - 7, 1, 15, 0);
		lz_rect(&L, px_ - 3, py_ - 8, 7, 1, 0);
		lz_rect(&L, px_ - 3, py_ + 8, 7, 1, 0);
		return;
	}
	for (f = 0; flecha[f]; f++)
		for (c = 0; flecha[f][c]; c++) {
			if (flecha[f][c] == 'X')
				lz_punto(&L, px_ + c, py_ + f, 0x000000);
			else if (flecha[f][c] == '.')
				lz_punto(&L, px_ + c, py_ + f, 0xFFFFFF);
		}
}

static void compone(int x, int y, int an, int al)
{
	int k, f, ca;
	u32 r[4];

	lz_recorte(&L, x, y, an, al);
	ca = entrada ? -1 : completa_arriba();
	if (ca < 0)		/* ([juegos] a pantalla completa, el tapiz no se ve: no se copia) */
		for (f = y; f < y + al; f++)
			memcpy(atras + (size_t)f * PASO + x, tapiz + (size_t)f * AN + x, (size_t)an * 4);
	if (entrada) {
		/* [etapa 13] la pantalla de entrada: el tapiz, la caja y el puntero */
		pinta_entrada();
		pinta_puntero();
		lz_sin_recorte(&L);
		r[0] = (u32)x;
		r[1] = (u32)y;
		r[2] = (u32)an;
		r[3] = (u32)al;
		lat_marca(LAT_ESCRITORIO);
		ioctl(fb, FBIO_HISPA_COPIA, r);
		lat_marca(LAT_VOLCAR);
		return;
	}
	for (k = ca >= 0 ? n_orden - 1 : 0; k < n_orden; k++) {
		ven *w = &W[orden_[k]];
		int mx, my, man, mal;

		if (w->min)
			continue;
		marco(w, &mx, &my, &man, &mal);
		if (mx >= x + an || my >= y + al || mx + man <= x || my + mal <= y)
			continue;
		lat_marca(LAT_ESCRITORIO);
		pinta_ventana(orden_[k]);
		lat_programa(w->titulo, w->pid);	/* [h64-prioridad-foco] pintarla, a su programa */
	}
	if (ca >= 0) {		/* [juegos] a pantalla completa: sin barra ni avisos; el puntero, si lo quiere */
		if (emerg >= 0)
			pinta_emerg();
		if (inicio_abierto)
			ini_pinta();
		if (forma_puntero != HV_FORMA_OCULTO)
			pinta_puntero();
		lz_sin_recorte(&L);
		r[0] = (u32)x;
		r[1] = (u32)y;
		r[2] = (u32)an;
		r[3] = (u32)al;
		lat_marca(LAT_ESCRITORIO);
		ioctl(fb, FBIO_HISPA_COPIA, r);
		lat_marca(LAT_VOLCAR);
		return;
	}
	if (y + al > AL - BARRA)
		pinta_barra();
	if (emerg >= 0)
		pinta_emerg();
	pinta_aviso();			/* [etapa 11 a] */
	avisos_pinta(&L);		/* [h64-terminal] */
	if (inicio_abierto)
		ini_pinta();		/* [h64-menu-inicio] (encima de los avisos: lo que pregunta oscurece todo) */
	captura_pinta(&L);
	camv_pinta(&L);			/* [la cámara] la pregunta del permiso, encima de todo */
	grabv_pinta(&L);		/* [grabar] «¿Grabar el disco?», encima de todo */
	if (!captura_sin_puntero() && forma_puntero != HV_FORMA_OCULTO)	/* [juegos] */
		pinta_puntero();
	lz_sin_recorte(&L);
	r[0] = (u32)x;
	r[1] = (u32)y;
	r[2] = (u32)an;
	r[3] = (u32)al;
	lat_marca(LAT_ESCRITORIO);
	ioctl(fb, FBIO_HISPA_COPIA, r);
	lat_marca(LAT_VOLCAR);
}

static int compone_lo_danado(void)
{
	int i, n = n_dano;

	for (i = 0; i < n; i++)
		compone(dano[i][0], dano[i][1], dano[i][2], dano[i][3]);
	n_dano = 0;
	return n;
}

/* [h64-terminal] lo que piden los avisos y la captura de pantalla */
static void dana_cb(int x, int y, int an, int al)
{
	dana(x, y, an, al);
}

static void compone_cb(void)
{
	compone_lo_danado();
}

static void hace_tapiz(void)
{
	int f, c;
	lienzo t;
	int cara;
	struct utsname u;
	char ver[48];

	for (f = 0; f < AL; f++) {
		u32 a = 0x2B5E91, b = 0x0D2238;
		int k = f * 256 / AL;
		u32 col = (((a >> 16) * (256 - k) + (b >> 16) * k) >> 8) << 16 |
			  (((a >> 8 & 255) * (256 - k) + (b >> 8 & 255) * k) >> 8) << 8 |
			  (((a & 255) * (256 - k) + (b & 255) * k) >> 8);

		for (c = 0; c < AN; c++)
			tapiz[(size_t)f * AN + c] = col;
	}
	t.p = tapiz;
	t.an = AN;
	t.al = AL;
	t.paso = AN;
	lz_sin_recorte(&t);
	/* unas olas suaves */
	for (c = 0; c < AN; c += 2) {
		int yy = AL * 2 / 3 + (int)(28.0 * sin(c / 90.0));

		lz_rect_a(&t, c, yy, 2, AL - BARRA - yy, 0x5C8FC4, 40);
	}
	cara = letra_cara(FAM_SANS, 1, 0, NULL);
	lz_texto(&t, cara, 44 * 4, 0, AN - 40 - lz_ancho(cara, 44 * 4, 0, "Hispa-64"), AL - BARRA - 40, "Hispa-64", 0xB8D0EA);
	/* la versión del sistema (la de uname: VERSIÓN del núcleo) */
	if (uname(&u) == 0)
		fmt(ver, sizeof ver, "versión %s", u.release);
	else
		strcpy(ver, "versión ?");
	di("el fondo: Hispa-64, %s", ver);
	cara = letra_cara(FAM_SANS, 0, 0, NULL);
	lz_texto(&t, cara, 13 * 4, 0, AN - 40 - lz_ancho(cara, 13 * 4, 0, ver), AL - BARRA - 18, ver, 0x9FB8D2);
}

/* ---- el ratón ---- */
/* la ventana de arriba en (x, y), o -1 */
static int ventana_en(int x, int y)
{
	int k;

	for (k = n_orden - 1; k >= 0; k--) {
		ven *w = &W[orden_[k]];
		int mx, my, man, mal;

		if (w->min)
			continue;
		marco(w, &mx, &my, &man, &mal);
		if (x >= mx && y >= my && x < mx + man && y < my + mal)
			return orden_[k];
	}
	return -1;
}

static void manda_raton(int i, int clase, int veces)
{
	hv_suceso s;

	memset(&s, 0, sizeof s);
	s.clase = clase;
	s.x = px_ - W[i].x;
	s.y = py_ - W[i].y;
	s.botones = botones;
	s.veces = veces;
	s.mods = (shift ? SO_CON_MAYUS : 0) | (ctrl ? SO_CON_CONTROL : 0);
	manda(i, s);
}

/* ---- [estable, U2] los programas de VENTANAS: su socket y su bloque ---- */
/* antes de arrancarlo: un sitio en cli, el socket (s[1], para él) y el
 * bloque sellado (*m, para él); -1 si no hay sitio (arranca como antes) */
static int cliente_prepara(int s[2], int *m, char *entorno, size_t cabe)
{
	int c, fd;
	hv_bloque *b;

	for (c = 0; c < MAX_CLI && cli[c].sock >= 0; c++)
		;
	if (c >= MAX_CLI) {
		di("sin sitio para otro programa con su socket: va por lo común");
		return -1;
	}
	if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, s)) {
		di("sin socket para el programa (%s): va por lo común", strerror(errno));
		return -1;
	}
	fd = (int)syscall(SYS_memfd_create, "hv-bloque", 3 /* MFD_CLOEXEC | MFD_ALLOW_SEALING */);
	if (fd < 0 || ftruncate(fd, sizeof(hv_bloque)) ||
	    fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_SEAL)) {
		di("sin el bloque del programa (%s): va por lo común", strerror(errno));
		if (fd >= 0)
			close(fd);
		close(s[0]);
		close(s[1]);
		return -1;
	}
	b = mmap(0, sizeof *b, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (b == MAP_FAILED) {
		di("sin el bloque del programa en la memoria (%s): va por lo común", strerror(errno));
		close(fd);
		close(s[0]);
		close(s[1]);
		return -1;
	}
	/* (lo del hijo, por encima del 64: si no, uno de ellos podía ser el 10 o
	 * el 11 y el primer dup2 del hijo lo pisaba) */
	{
		int a = fcntl(s[1], F_DUPFD_CLOEXEC, 64), m2 = fcntl(fd, F_DUPFD_CLOEXEC, 64);

		if (a < 0 || m2 < 0) {
			di("sin descriptores para el programa: va por lo común");
			if (a >= 0)
				close(a);
			if (m2 >= 0)
				close(m2);
			munmap(b, sizeof *b);
			close(fd);
			close(s[0]);
			close(s[1]);
			return -1;
		}
		close(s[1]);
		close(fd);
		s[1] = a;
		fd = m2;
	}
	marca_cli = marca_cli * 6364136223846793005ULL + 1442695040888963407ULL + (u64)ms_ahora();
	b->magia = HV_MAGIA2;
	b->version = 2;
	b->marca = marca_cli;
	fcntl(s[0], F_SETFL, O_NONBLOCK);
	cli[c].pid = 0;
	cli[c].sock = s[0];
	cli[c].b = b;
	memset(cli[c].nuevo, 0, sizeof cli[c].nuevo);
	*m = fd;
	/* (con snprintf: el fmt de la oficina no sabe de %llx) */
	snprintf(entorno, cabe, "%s=%d,%d,%llx", HV_ENTORNO, HV_FD_SOCK, HV_FD_BLOQUE, (unsigned long long)marca_cli);
	return c;
}

static void cliente_fuera(int c)
{
	int i;

	for (i = 0; i < HV_MAX; i++)
		if (W[i].usada && W[i].cli == c)
			quita(i, "el programa ha acabado");
	for (i = 0; i < HV_RANURAS; i++)
		if (cli[c].nuevo[i].px)
			munmap(cli[c].nuevo[i].px, cli[c].nuevo[i].largo);
	munmap(cli[c].b, sizeof(hv_bloque));
	close(cli[c].sock);
	memset(&cli[c], 0, sizeof cli[c]);
	memset(lista_desde[c], 0, sizeof lista_desde[c]);
	cli[c].sock = -1;
}

/* después de arrancarlo (h > 0) o de no poder (h <= 0) */
static void cliente_arrancado(int c, int s1, int m, pid_t h)
{
	if (c < 0)
		return;
	close(s1);
	close(m);
	if (h > 0)
		cli[c].pid = h;
	else
		cliente_fuera(c);
}

/* un búfer de una ranura: el memfd sellado, del tamaño dicho */
static void cliente_bufer(int c, hv_msg *m, int fd)
{
	int sellos;
	size_t l;
	struct stat st;
	u32 *p;

	if (m->ranura < 0 || m->ranura >= HV_RANURAS || m->an <= 0 || m->al <= 0 || m->an > HV_LADO_MAX || m->al > HV_LADO_MAX) {
		di("búfer malo del proceso %d (ranura %d, %dx%d): fuera", (int)cli[c].pid, m->ranura, m->an, m->al);
		return;
	}
	l = (size_t)m->an * m->al * 4;
	sellos = fcntl(fd, F_GET_SEALS);
	if (sellos < 0 || !(sellos & F_SEAL_SHRINK) || fstat(fd, &st) || (size_t)st.st_size < l) {
		di("búfer sin sellar o pequeño del proceso %d: fuera", (int)cli[c].pid);
		return;
	}
	p = mmap(0, l, PROT_READ, MAP_SHARED, fd, 0);
	if (p == MAP_FAILED)
		return;
	if (cli[c].nuevo[m->ranura].px)
		munmap(cli[c].nuevo[m->ranura].px, cli[c].nuevo[m->ranura].largo);
	cli[c].nuevo[m->ranura].px = p;
	cli[c].nuevo[m->ranura].largo = l;
	cli[c].nuevo[m->ranura].gen = m->gen;
	cli[c].nuevo[m->ranura].an = m->an;
	cli[c].nuevo[m->ranura].al = m->al;
}

/* lo que han mandado (sin esperar); el socket cerrado: el programa ha acabado */
static int lee_clientes(void)
{
	int c, hubo = 0;

	for (c = 0; c < MAX_CLI; c++) {
		int vueltas = 0;

		while (cli[c].sock >= 0 && vueltas++ < 256) {
			hv_msg m;
			struct iovec io = { &m, sizeof m };
			union {
				struct cmsghdr c;
				char b[CMSG_SPACE(sizeof(int) * 8)];
			} u;
			struct msghdr mh;
			struct cmsghdr *ch;
			int fd = -1;
			ssize_t r;

			memset(&mh, 0, sizeof mh);
			memset(&m, 0, sizeof m);
			mh.msg_iov = &io;
			mh.msg_iovlen = 1;
			mh.msg_control = u.b;
			mh.msg_controllen = sizeof u.b;
			r = recvmsg(cli[c].sock, &mh, MSG_DONTWAIT | MSG_CMSG_CLOEXEC);
			if (r < 0 && (errno == EAGAIN || errno == EINTR))
				break;
			if (r <= 0) {
				cliente_fuera(c);
				hubo++;
				break;
			}
			hubo++;
			/* (los descriptores que vengan: uno, si es un búfer; los demás, fuera) */
			for (ch = CMSG_FIRSTHDR(&mh); ch; ch = CMSG_NXTHDR(&mh, ch))
				if (ch->cmsg_level == SOL_SOCKET && ch->cmsg_type == SCM_RIGHTS) {
					int n = (int)((ch->cmsg_len - CMSG_LEN(0)) / sizeof(int)), k, f;

					for (k = 0; k < n; k++) {
						memcpy(&f, CMSG_DATA(ch) + k * sizeof(int), sizeof f);
						if (fd < 0 && m.tipo == HV_M_BUFER)
							fd = f;
						else
							close(f);
					}
				}
			if (fd >= 0) {
				if (r == (ssize_t)sizeof m && !(mh.msg_flags & MSG_CTRUNC))
					cliente_bufer(c, &m, fd);
				close(fd);
			}
		}
	}
	return hubo;
}

/* [etapa 12] (de la rama adelgaza) un sonido del sistema (INICIO.WAV,
 * APAGAR.WAV, AVISO.WAV, ERROR.WAV) con SONAR, a la vez que lo demás (la
 * mezcla del núcleo); sin SONAR o sin el .WAV, nada */
static void suena(const char *wav)
{
	char r[64], *argv[3];
	pid_t h;

	fmt(r, sizeof r, "/%s", wav);
	if (access("/SONAR", F_OK) || access(r, F_OK))
		return;
	argv[0] = "/SONAR";
	argv[1] = r;
	argv[2] = NULL;
	if (!posix_spawn(&h, "/SONAR", NULL, NULL, argv, environ))
		di("suena %s", wav);
}

/* ---- [etapa 13] arrancar un programa como el que ha entrado ----
 * Como posix_spawn de musl: clone con CLONE_VM y CLONE_VFORK (el hijo usa
 * la memoria de VENTANAS hasta execve, y VENTANAS espera), y en el hijo, con
 * las llamadas a pelo (sin tocar nada de musl: la memoria es la del padre),
 * los grupos, el gid y el uid del usuario, su casa y execve con su entorno */
static struct {
	char **argv, **envp;
	unsigned uid;
	int admin;
	char casa[64];
	int s1, m;			/* [estable, U2] su socket y su bloque (o -1) */
} hj;
static char pila_hijo[65536] __attribute__((aligned(16)));

static int hijo_(void *p)
{
	gid_t g[2];

	(void)p;
	g[0] = hj.uid;
	g[1] = CU_GRUPO_ADMIN;
	if (syscall(SYS_setgroups, hj.admin ? 2 : 1, g) || syscall(SYS_setresgid, hj.uid, hj.uid, hj.uid) ||
	    syscall(SYS_setresuid, hj.uid, hj.uid, hj.uid))
		syscall(SYS_exit, 126);
	syscall(SYS_chdir, hj.casa);
	/* ([estable, U2] en el 10 y el 11; dup2 les quita O_CLOEXEC) */
	if (hj.s1 >= 0 && (syscall(SYS_dup2, hj.s1, HV_FD_SOCK) < 0 || syscall(SYS_dup2, hj.m, HV_FD_BLOQUE) < 0))
		syscall(SYS_exit, 126);
	syscall(SYS_execve, hj.argv[0], hj.argv, hj.envp);
	syscall(SYS_exit, 127);
	return 0;
}

static int arranca_como(char **argv, pid_t *h, const char *ent_hv, int s1, int m)
{
	static char *env[96];
	static char home[80], user[48], lname[48], hv[80];
	int k, n = 0;

	fmt(home, sizeof home, "HOME=/casa/%s", ses.nombre);
	fmt(user, sizeof user, "USER=%s", ses.nombre);
	fmt(lname, sizeof lname, "LOGNAME=%s", ses.nombre);
	env[n++] = home;
	env[n++] = user;
	env[n++] = lname;
	if (ent_hv[0]) {
		copia(hv, ent_hv, sizeof hv);
		env[n++] = hv;
	}
	for (k = 0; environ[k] && n < 94; k++)
		if (strncmp(environ[k], "HOME=", 5) && strncmp(environ[k], "USER=", 5) && strncmp(environ[k], "LOGNAME=", 8) &&
		    strncmp(environ[k], HV_ENTORNO "=", sizeof HV_ENTORNO))
			env[n++] = environ[k];
	env[n] = NULL;
	hj.s1 = s1;
	hj.m = m;
	hj.argv = argv;
	hj.envp = env;
	hj.uid = ses.uid;
	hj.admin = ses.admin;
	fmt(hj.casa, sizeof hj.casa, "/casa/%s", ses.nombre);
	*h = clone(hijo_, pila_hijo + sizeof pila_hijo, CLONE_VM | CLONE_VFORK | SIGCHLD, NULL);
	return *h < 0 ? -1 : 0;
}

/* «/NOTAS», «/NOTAS=ARGUMENTO» ([etapa 13] o más, con «=» entre ellos:
 * «/ADMIN=--ventana=INSTALAR=--ventana») */
static void lanza(const char *ruta_)
{
	char ruta[300], *arg, *argv[8];
	pid_t h = 0;
	int n = 1, r, c, sv[2] = { -1, -1 }, m = -1;
	char ent_hv[80] = "";

	copia(ruta, ruta_, sizeof ruta);
	argv[0] = ruta;
	for (arg = strchr(ruta, '='); arg && n < 7; arg = strchr(arg, '=')) {
		*arg++ = 0;
		argv[n++] = arg;
	}
	argv[n] = NULL;
	/* [estable, U2] su socket y su bloque, en el 10 y el 11 */
	c = cliente_prepara(sv, &m, ent_hv, sizeof ent_hv);
	if (sesion >= 0) {
		r = arranca_como(argv, &h, ent_hv, c >= 0 ? sv[1] : -1, m);
	} else {
		static char *env[96];
		posix_spawn_file_actions_t fa;
		int k, e = 0;

		if (ent_hv[0])
			env[e++] = ent_hv;
		for (k = 0; environ[k] && e < 94; k++)
			if (strncmp(environ[k], HV_ENTORNO "=", sizeof HV_ENTORNO))
				env[e++] = environ[k];
		env[e] = NULL;
		posix_spawn_file_actions_init(&fa);
		if (c >= 0) {
			posix_spawn_file_actions_adddup2(&fa, sv[1], HV_FD_SOCK);
			posix_spawn_file_actions_adddup2(&fa, m, HV_FD_BLOQUE);
		}
		r = posix_spawn(&h, ruta, &fa, NULL, argv, env);
		posix_spawn_file_actions_destroy(&fa);
	}
	cliente_arrancado(c, sv[1], m, r ? 0 : h);
	if (r)
		di("no se puede arrancar %s", ruta);
	else if (sesion >= 0)
		di("arranca %s (proceso %d, como «%s», uid %u)", ruta, (int)h, ses.nombre, ses.uid);
	else
		di("arranca %s (proceso %d)", ruta, (int)h);
}

/* [0.14] (de Correo y Agenda 64) los programas de fondo del que entra, como
 * él: la bandeja del Correo, el vigía de la Agenda y el del Reloj, solo si
 * los hay y si tiene algo que vigilar (avisan con las notificaciones) */
static void de_fondo(void)
{
	static int hecho_para = -2;	/* la sesión para la que se han lanzado (-1: sin cuentas) */
	char casa[160], r[300];

	if (entrada) {
		/* ([h64-menu-inicio] con la sesión abierta, bloqueado o pidiendo la
		 * contraseña de un administrador, sigue lo de antes: si no, al volver
		 * se arrancaban otra vez) */
		if (sesion < 0)
			hecho_para = -2;
		return;
	}
	if (hecho_para == sesion)
		return;
	hecho_para = sesion;
	if (sesion >= 0)
		fmt(casa, sizeof casa, "/casa/%s", ses.nombre);
	else
		copia(casa, getenv("HOME") ? getenv("HOME") : "", sizeof casa);
	if (!casa[0])
		return;
	fmt(r, sizeof r, "%s/.config/correo/CUENTAS.INI", casa);
	if (access("/CORREO", X_OK) == 0 && access(r, F_OK) == 0)
		lanza("/CORREO=--bandeja");
	fmt(r, sizeof r, "%s/.config/agenda", casa);
	if (access("/AGENDA", X_OK) == 0 && access(r, F_OK) == 0)
		lanza("/AGENDA=--vigia");
	fmt(r, sizeof r, "%s/.config/reloj/alarmas.txt", casa);
	if (access("/RELOJ", X_OK) == 0 && access(r, F_OK) != 0)
		fmt(r, sizeof r, "%s/.config/reloj/cuenta.txt", casa);
	if (access("/RELOJ", X_OK) == 0 && access(r, F_OK) == 0)
		lanza("/RELOJ=--vigia");
}

/* ---- [etapa 13] la pantalla de entrada ---- */
#define ENT_AN 440
#define ENT_FILA 38

static int ent_alto(void)
{
	return 64 + n_cu * ENT_FILA + 16 + (ent_nueva ? 2 : 1) * 62 + 56 + 34;
}

static void ent_caja(int *x, int *y)
{
	*x = (AN - ENT_AN) / 2;
	*y = (AL - ent_alto()) / 2;
	if (*y < 8)
		*y = 8;
}

static void ent_elige(int k)
{
	if (k < 0 || k >= n_cu)
		return;
	ent_sel = k;
	ent_nueva = !ent_admin && !cu[k].clave[0];
	if (ent_nueva && !cu_puede_poner(cu, n_cu, k)) {
		/* [etapa 13, U5] un administrador sin contraseña habiendo otro con
		 * ella: no se la pone cualquiera */
		ent_nueva = 0;
		ent_campo = 0;
		cu_borra(ent_clave, sizeof ent_clave);
		fmt(ent_aviso, sizeof ent_aviso, "Sin contraseña: que se la ponga un administrador.");
		dana_todo();
		return;
	}
	ent_campo = 0;
	cu_borra(ent_clave, sizeof ent_clave);
	ent_aviso[0] = 0;
	if (ent_nueva)
		fmt(ent_aviso, sizeof ent_aviso, "Aún no tiene contraseña: póngala (dos veces).");
	if (ent_admin) {
		char o[200], *q;

		copia(o, ent_luego + 1, sizeof o);
		for (q = o; *q; q++)
			if (*q == '=')
				*q = ' ';
		if (!cu[k].admin)
			fmt(ent_aviso, sizeof ent_aviso, "Hace falta un administrador.");
		else if (ent_admin == 2)
			fmt(ent_aviso, sizeof ent_aviso, "%s va a %s.", o, conf_que);
		else
			fmt(ent_aviso, sizeof ent_aviso, "Para «%s» (como uid 0).", o);
	}
	dana_todo();
}

static void pinta_entrada(void)
{
	int x, y, k, f;
	char pt[200];

	ent_caja(&x, &y);
	lz_redondeado(&L, x, y, ENT_AN, ent_alto(), 10, 0xF4F5F7);
	lz_redondeado(&L, x, y, ENT_AN, 52, 10, 0x23527C);
	lz_rect(&L, x, y + 40, ENT_AN, 12, 0x23527C);
	lz_ui_negrita(&L, x + 22, y + 33, ent_admin == 3 ? "Hispa-64: bloqueado" : ent_admin ? "Hispa-64: como administrador" : "Hispa-64: entrar", 0xFFFFFF);
	y += 64;
	for (k = 0; k < n_cu; k++) {
		if (k == ent_sel) {
			lz_redondeado(&L, x + 16, y, ENT_AN - 32, ENT_FILA - 4, 6, 0x23527C);
			lz_ui_negrita(&L, x + 30, y + 23, cu[k].visible, 0xFFFFFF);
		} else {
			lz_marco_redondeado(&L, x + 16, y, ENT_AN - 32, ENT_FILA - 4, 6, 0xA0A6AE);
			lz_ui(&L, x + 30, y + 23, cu[k].visible, 0x1A1E24);
		}
		y += ENT_FILA;
	}
	y += 16;
	for (f = 0; f < (ent_nueva ? 2 : 1); f++) {
		int m = 0, i;

		lz_ui(&L, x + 22, y + 14, ent_nueva ? (f ? "Otra vez:" : "La contraseña nueva:") : "La contraseña:", 0x1A1E24);
		lz_rect(&L, x + 20, y + 22, ENT_AN - 40, 32, 0xFFFFFF);
		lz_marco(&L, x + 20, y + 22, ENT_AN - 40, 32, f == ent_campo ? 0x23527C : 0xA0A6AE);
		/* (un punto por letra: las de UTF-8, una) */
		for (i = 0; ent_clave[f][i] && m + 4 < (int)sizeof pt; i++)
			if ((ent_clave[f][i] & 0xC0) != 0x80) {
				memcpy(pt + m, "\xe2\x80\xa2", 3);
				m += 3;
			}
		pt[m] = 0;
		lz_ui(&L, x + 30, y + 43, pt, 0x1A1E24);
		if (f == ent_campo)
			lz_rect(&L, x + 30 + lz_ui_ancho(pt) + 1, y + 29, 2, 18, 0x1A1E24);
		y += 62;
	}
	if (ent_aviso[0])
		lz_ui(&L, x + 22, y + 10, ent_aviso, ent_nueva ? 0x1A1E24 : 0xA01818);
	y += 24;
	lz_redondeado(&L, x + ENT_AN - 156, y, 136, 34, 6, C_INICIO);
	{
		const char *b = ent_admin == 3 ? "Desbloquear" : ent_admin ? "Aceptar" : "Entrar";

		lz_ui_negrita(&L, x + ENT_AN - 156 + 68 - lz_ui_ancho_negrita(b) / 2, y + 23, b, 0xFFFFFF);
	}
	lz_ui(&L, x + 22, y + 23, ent_admin == 3 ? "Intro: seguir" : ent_admin ? "↑ ↓ quién; Intro; Esc: no" : "↑ ↓ el usuario; Intro: entrar", 0x5A6470);
}

/* las cuentas de la casa (y, con Hispa-64 instalado y una casa de antes, la
 * primera vez: pasa al primer usuario) */
static void lee_cuentas(void)
{
	n_cu = cu_lee(cu, CU_MAX);
	if (n_cu < 0 && access("/sistema", F_OK) == 0 && cu_nucleo(3, NULL) >= 0) {
		di("con Hispa-64 instalado y una casa de antes: pasa al primer usuario");
		if (cu_nucleo(2, NULL) == 0)
			n_cu = cu_lee(cu, CU_MAX);
		else
			di("no se puede pasar la casa al primer usuario (%s)", strerror(errno));
	}
	if (n_cu < 0)
		n_cu = 0;
	con_cuentas = n_cu > 0;
}

static void abre_entrada(void)
{
	int k;

	lee_cuentas();
	if (!con_cuentas)
		return;
	entrada = 1;
	sesion = -1;
	avisos_sesion(-2);		/* [0.14] (en la entrada, solo los del sistema) */
	camv_sesion(-2, "");		/* [la cámara] (en la entrada no se da permiso a nadie) */
	grabv_sesion(-2);		/* [grabar] (ni para grabar) */
	ent_sel = 0;
	for (k = 0; k < n_cu; k++)
		if (cu[k].admin) {		/* (empieza por el primer administrador) */
			ent_sel = k;
			break;
		}
	ent_elige(ent_sel);
	di("pantalla de entrada: %d cuentas", n_cu);
}

/* [h64-archivos] el volumen general que guardó AJUSTES ($HOME/.config/sonido.txt):
 * el núcleo lo deja al 100 % al arrancar */
static void volumen_guardado(const char *casa)
{
	char r[400], l[80];
	FILE *f;
	int v = -1, sil = 0;

	if (!casa || !casa[0])
		return;
	fmt(r, sizeof r, "%s/.config/sonido.txt", casa);
	f = fopen(r, "r");
	if (!f)
		return;
	while (fgets(l, sizeof l, f)) {
		if (!strncmp(l, "volumen=", 8))
			v = atoi(l + 8);
		else if (!strncmp(l, "silencio=", 9))
			sil = atoi(l + 9);
	}
	fclose(f);
	if (sil)
		v = 0;
	if (v >= 0 && v <= 100) {
		int fd = open("/dev/mixer", O_RDWR), x = v | v << 8;

		if (fd >= 0) {
			if (!ioctl(fd, 0xC0044D00, &x))	/* SOUND_MIXER_WRITE_VOLUME */
				di("el volumen guardado: %d %%%s", v, sil ? " (en silencio)" : "");
			close(fd);
		}
	}
}

static void entra_ya(int k)
{
	char a[1024], *p;

	ses = cu[k];
	sesion = k;
	entrada = 0;
	avisos_sesion((long)ses.uid);	/* [0.14] solo los suyos y los del sistema */
	{				/* [la cámara] el permiso lo da quien ha entrado, y para lo suyo */
		char c[120];

		fmt(c, sizeof c, "/casa/%s", ses.nombre);
		camv_sesion((long)ses.uid, c);
		grabv_sesion((long)ses.uid);	/* [grabar] */
	}
	cu_borra(ent_clave, sizeof ent_clave);
	ent_aviso[0] = 0;
	di("entra «%s» (uid %u%s), su casa /casa/%s", ses.nombre, ses.uid, ses.admin ? ", administrador" : "", ses.nombre);
	{
		char c[300];

		fmt(c, sizeof c, "/casa/%s", ses.nombre);
		volumen_guardado(c);
	}
	dana_todo();
	/* los programas de la línea, ahora (como él) */
	copia(a, args_luego, sizeof a);
	args_luego[0] = 0;
	for (p = strtok(a, " "); p; p = strtok(NULL, " ")) {
		char r[300];

		fmt(r, sizeof r, "%s%s", p[0] == '/' ? "" : "/", p);
		lanza(r);
	}
}

/* [etapa 13, U2] la pantalla «como administrador» para RUTA («/INSTALAR=--ventana») */
static void abre_admin(const char *ruta)
{
	int k, m = 0;

	lee_cuentas();
	for (k = 0; k < n_cu; k++)
		m += cu[k].admin && cu[k].clave[0];
	if (m == 0) {
		di("como administrador: ningún administrador tiene contraseña todavía");
		return;
	}
	copia(ent_luego, ruta, sizeof ent_luego);
	ent_admin = 1;
	entrada = 1;
	ent_sel = 0;
	if (sesion >= 0 && ses.admin)
		for (k = 0; k < n_cu; k++)
			if (cu[k].uid == ses.uid)
				ent_sel = k;
	if (!cu[ent_sel].admin || !cu[ent_sel].clave[0])
		for (k = 0; k < n_cu; k++)
			if (cu[k].admin && cu[k].clave[0]) {
				ent_sel = k;
				break;
			}
	ent_elige(ent_sel);
	di("como administrador: pide la contraseña de «%s» para %s", cu[ent_sel].nombre, ruta);
}

static void conf_responde(char r)
{
	if (conf_sel >= 0 && conf[conf_sel].pid) {
		if (write(conf[conf_sel].responde, &r, 1) != 1)
			di("la respuesta a %d no ha llegado", (int)conf[conf_sel].pid);
		di("confirmar como administrador: %s (proceso %d)", r == 'S' ? "sí" : "no", (int)conf[conf_sel].pid);
	}
	conf_sel = -1;
}

static void sal_admin(void)
{
	if (ent_admin == 2 && conf_sel >= 0)
		conf_responde('N');
	ent_admin = 0;
	entrada = 0;
	ent_luego[0] = 0;
	cu_borra(ent_clave, sizeof ent_clave);
	ent_aviso[0] = 0;
	dana_todo();
}

/* el programa de la unidad, como uid 0 (VENTANAS lo es), con un entorno fijo */
static void lanza_root(const char *ruta_)
{
	static char ent_hv[80];
	static char *ent[] = { "HOME=/casa", "USER=root", "LOGNAME=root", "PATH=/", "HISPA_CONFIRMA=3,4", NULL, NULL };
	char ruta[300], *arg, *argv[8];
	pid_t h;
	int n = 1, a[2] = { -1, -1 }, b[2] = { -1, -1 }, k, c, sv[2] = { -1, -1 }, m = -1;
	posix_spawn_file_actions_t fa;

	copia(ruta, ruta_, sizeof ruta);
	argv[0] = ruta;
	for (arg = strchr(ruta, '='); arg && n < 7; arg = strchr(arg, '=')) {
		*arg++ = 0;
		argv[n++] = arg;
	}
	argv[n] = NULL;
	/* ([0.13.0, U2] los dos tubos: a, de él a VENTANAS; b, al revés) */
	for (k = 0; k < N_CONF && conf[k].pid; k++)
		;
	if (k == N_CONF || pipe2(a, O_CLOEXEC) || pipe2(b, O_CLOEXEC)) {
		di("no se puede arrancar %s: sin tubos para confirmar", ruta);
		if (a[0] >= 0) {
			close(a[0]);
			close(a[1]);
		}
		return;
	}
	fcntl(a[0], F_SETFL, O_NONBLOCK);
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, a[1], 3);
	posix_spawn_file_actions_adddup2(&fa, b[0], 4);
	/* [estable, U2] su socket y su bloque, como los demás */
	ent_hv[0] = 0;
	c = cliente_prepara(sv, &m, ent_hv, sizeof ent_hv);
	ent[5] = c >= 0 ? ent_hv : NULL;
	if (c >= 0) {
		posix_spawn_file_actions_adddup2(&fa, sv[1], HV_FD_SOCK);
		posix_spawn_file_actions_adddup2(&fa, m, HV_FD_BLOQUE);
	}
	if (posix_spawn(&h, ruta, &fa, NULL, argv, ent)) {
		di("no se puede arrancar %s", ruta);
		cliente_arrancado(c, sv[1], m, 0);
		close(a[0]);
		close(b[1]);
	} else {
		cliente_arrancado(c, sv[1], m, h);
		di("arranca %s (proceso %d, como uid 0)", ruta, (int)h);
		conf[k].pid = h;
		conf[k].pide = a[0];
		conf[k].responde = b[1];
	}
	posix_spawn_file_actions_destroy(&fa);
	close(a[1]);
	close(b[0]);
}

/* [0.13.0, U2] lo que piden los de lanza_root (en cada vuelta): «QUÉ\n» abre
 * la pantalla de la contraseña; el tubo cerrado (se ha acabado), fuera */
static void mira_confirmaciones(void)
{
	int k;

	for (k = 0; k < N_CONF; k++) {
		char t[160];
		ssize_t r;

		if (!conf[k].pid)
			continue;
		r = read(conf[k].pide, t, sizeof t - 1);
		if (r < 0)
			continue;
		if (r == 0) {
			if (conf_sel == k) {
				conf_sel = -1;
				if (ent_admin == 2)
					sal_admin();
			}
			close(conf[k].pide);
			close(conf[k].responde);
			conf[k].pid = 0;
			continue;
		}
		t[r] = 0;
		if (strchr(t, '\n'))
			*strchr(t, '\n') = 0;
		if (entrada || conf_sel >= 0) {
			char n = 'N';

			di("confirmar como administrador: ya hay otra cosa en pantalla: no (proceso %d)", (int)conf[k].pid);
			if (write(conf[k].responde, &n, 1) != 1)
				di("la respuesta a %d no ha llegado", (int)conf[k].pid);
			continue;
		}
		lee_cuentas();
		{
			int j, m = 0;

			for (j = 0; j < n_cu; j++)
				m += cu[j].admin && cu[j].clave[0];
			if (!m) {
				char n = 'N';

				if (write(conf[k].responde, &n, 1) != 1)
					di("la respuesta a %d no ha llegado", (int)conf[k].pid);
				continue;
			}
		}
		conf_sel = k;
		copia(conf_que, t, sizeof conf_que);
		fmt(ent_luego, sizeof ent_luego, "/%s", "INSTALAR");
		ent_admin = 2;
		entrada = 1;
		ent_sel = 0;
		{
			int j;

			if (sesion >= 0 && ses.admin)
				for (j = 0; j < n_cu; j++)
					if (cu[j].uid == ses.uid)
						ent_sel = j;
			if (!cu[ent_sel].admin || !cu[ent_sel].clave[0])
				for (j = 0; j < n_cu; j++)
					if (cu[j].admin && cu[j].clave[0]) {
						ent_sel = j;
						break;
					}
		}
		ent_elige(ent_sel);
		di("confirmar como administrador: pide la contraseña de «%s» (proceso %d va a %s)", cu[ent_sel].nombre, (int)conf[k].pid, conf_que);
	}
}

static void ent_intenta(void)
{
	if (ent_admin == 3) {
		/* [h64-menu-inicio] bloqueado: la suya, y todo sigue */
		if (cu_comprueba(ent_clave[0], cu[0].clave) != 1) {
			di("bloqueado: contraseña mala («%s»)", cu[0].nombre);
			cu_borra(ent_clave, sizeof ent_clave);
			fmt(ent_aviso, sizeof ent_aviso, "La contraseña no es esa.");
			dana_todo();
			compone_lo_danado();
			sleep(2);
			return;
		}
		di("desbloqueado («%s»)", cu[0].nombre);
		ent_admin = 0;
		entrada = 0;
		cu_borra(ent_clave, sizeof ent_clave);
		ent_aviso[0] = 0;
		lee_cuentas();
		dana_todo();
		return;
	}
	if (ent_admin) {
		cu_usuario *a = &cu[ent_sel];
		char ruta[300];

		if (!a->admin || !a->clave[0]) {
			fmt(ent_aviso, sizeof ent_aviso, "Hace falta un administrador con contraseña.");
			dana_todo();
			return;
		}
		if (cu_comprueba(ent_clave[0], a->clave) != 1) {
			di("como administrador: contraseña mala (de «%s»): no se hace nada", a->nombre);
			cu_borra(ent_clave, sizeof ent_clave);
			fmt(ent_aviso, sizeof ent_aviso, "La contraseña no es esa: no se hace nada.");
			dana_todo();
			compone_lo_danado();
			sleep(3);
			return;
		}
		if (ent_admin == 2) {
			di("confirmar como administrador: bien («%s»)", a->nombre);
			conf_responde('S');
			sal_admin();
			return;
		}
		copia(ruta, ent_luego, sizeof ruta);
		di("como administrador: bien («%s»): %s como uid 0", a->nombre, ruta);
		sal_admin();
		lanza_root(ruta);
		return;
	}
	ent_intenta_entrar();
}

static void ent_intenta_entrar(void)
{
	cu_usuario *u = &cu[ent_sel];
	int r;

	if (ent_nueva) {
		if (ent_campo == 0) {
			if (ent_clave[0][0]) {
				ent_campo = 1;
				dana_todo();
			}
			return;
		}
		if (strcmp(ent_clave[0], ent_clave[1])) {
			fmt(ent_aviso, sizeof ent_aviso, "No son iguales: escríbala otra vez.");
			cu_borra(ent_clave, sizeof ent_clave);
			ent_campo = 0;
			di("la contraseña nueva de «%s»: no son iguales", u->nombre);
			dana_todo();
			return;
		}
		if (cu_hash(ent_clave[0], u->clave, sizeof u->clave) || cu_escribe(cu, n_cu)) {
			u->clave[0] = 0;
			fmt(ent_aviso, sizeof ent_aviso, "No se ha podido guardar la contraseña.");
			dana_todo();
			return;
		}
		di("la contraseña de «%s», puesta", u->nombre);
		entra_ya(ent_sel);
		return;
	}
	r = cu_comprueba(ent_clave[0], u->clave);
	if (r != 1) {
		di("contraseña mala para «%s»", u->nombre);
		cu_borra(ent_clave, sizeof ent_clave);
		fmt(ent_aviso, sizeof ent_aviso, "La contraseña no es esa.");
		dana_todo();
		compone_lo_danado();
		sleep(2);			/* (contra probar muchas) */
		return;
	}
	entra_ya(ent_sel);
}

static void ent_letra(u32 u)
{
	char *d = ent_clave[ent_campo];
	int n = (int)strlen(d);

	if (u == 13) {
		ent_intenta();
	} else if (u == 127 || u == 8) {
		while (n > 0 && (d[n - 1] & 0xC0) == 0x80)
			n--;
		if (n > 0)
			n--;
		d[n] = 0;
		dana_todo();
	} else if (u == 9) {
		if (ent_nueva) {
			ent_campo = !ent_campo;
			dana_todo();
		}
	} else if (u == 27) {
		if (ent_admin && ent_admin != 3) {
			di("como administrador: no (Esc)");
			sal_admin();
			return;
		}
		cu_borra(ent_clave, sizeof ent_clave);
		ent_campo = 0;
		dana_todo();
	} else if (u >= 32 && n + 4 < (int)sizeof ent_clave[0]) {
		/* (en UTF-8: la ñ, el €...) */
		if (u < 0x80) {
			d[n++] = (char)u;
		} else if (u < 0x800) {
			d[n++] = (char)(0xC0 | (u >> 6));
			d[n++] = (char)(0x80 | (u & 63));
		} else {
			d[n++] = (char)(0xE0 | (u >> 12));
			d[n++] = (char)(0x80 | ((u >> 6) & 63));
			d[n++] = (char)(0x80 | (u & 63));
		}
		d[n] = 0;
		dana_todo();
	}
}

static void ent_pulsa(int x, int y)
{
	int bx, by, k;

	ent_caja(&bx, &by);
	if (x < bx + 16 || x >= bx + ENT_AN - 16)
		return;
	k = (y - by - 64) / ENT_FILA;
	if (y >= by + 64 && k >= 0 && k < n_cu) {
		if (k != ent_sel)
			ent_elige(k);
		return;
	}
	/* «Entrar» */
	if (y >= by + ent_alto() - 34 - 24 && y < by + ent_alto() - 10 && x >= bx + ENT_AN - 156)
		ent_intenta();
}

/* «Cerrar la sesión»: que cierren los programas (como al salir) y la entrada otra vez */
static void cierra_sesion(void)
{
	if (sesion < 0)
		return;
	if (!intenta_salir())
		return;
	di("sesión cerrada («%s»)", ses.nombre);
	{
		/* [etapa 13, U4] lo que le quedaba sin ventana (un programa de
		 * fondo), acabado: un hijo que pasa a ser él y kill(-1) (el núcleo
		 * solo deja matar a los suyos) */
		/* (SIGCHLD está en SIG_IGN: lo que dice el hijo, por una tubería) */
		int tb[2];
		pid_t k;
		char r = 0;

		if (pipe(tb) == 0) {
			k = fork();
			if (k == 0) {
				close(tb[0]);
				r = 'n';
				if (syscall(SYS_setgroups, 0, NULL) == 0 && syscall(SYS_setresgid, ses.uid, ses.uid, ses.uid) == 0 &&
				    syscall(SYS_setresuid, ses.uid, ses.uid, ses.uid) == 0)
					r = kill(-1, SIGKILL) == 0 ? 's' : 'n';
				if (write(tb[1], &r, 1) != 1)
					_exit(1);
				_exit(0);
			}
			close(tb[1]);
			if (k > 0 && read(tb[0], &r, 1) == 1)
				di("los programas de «%s» que quedaban: %s", ses.nombre, r == 's' ? "acabados" : "ninguno");
			close(tb[0]);
		}
	}
	cu_borra(&ses, sizeof ses);
	sesion = -1;
	abre_entrada();
	dana_todo();
}

static void cierra_inicio(void)
{
	ini_cierra();
}

/* [h64-menu-inicio] «Bloquear»: la pantalla de entrada solo con el que está
 * (ent_admin = 3), sin cerrar nada; con su contraseña, todo sigue como
 * estaba. Las ventanas no se ven ni reciben teclas mientras tanto */
static void bloquea(void)
{
	int k, j = -1;

	if (sesion < 0)
		return;
	lee_cuentas();
	for (k = 0; k < n_cu; k++)
		if (cu[k].uid == ses.uid)
			j = k;
	if (j < 0 || !cu[j].clave[0]) {
		di("bloquear: «%s» no tiene contraseña", ses.nombre);
		ini_aviso("No se puede bloquear", "Esta cuenta aún no tiene contraseña: póngasela en Ajustes, Usuarios.");
		return;
	}
	cu[0] = cu[j];
	n_cu = 1;
	ent_admin = 3;
	entrada = 1;
	ent_sel = 0;
	ent_nueva = 0;
	ent_campo = 0;
	cu_borra(ent_clave, sizeof ent_clave);
	fmt(ent_aviso, sizeof ent_aviso, "Bloqueado: la contraseña de %s, para seguir.", ses.visible);
	di("bloqueado («%s»)", ses.nombre);
	dana_todo();
}

/* [h64-menu-inicio] quién está y qué deja hacer el equipo: al menú, que se abre */
static void abre_inicio(void)
{
	ini_sesion s;
	int k;

	memset(&s, 0, sizeof s);
	/* [etapa 12] instalado (/sistema) o no */
	sis_op = access("/sistema", F_OK) == 0 ? (access("/ACTUALIZAR", F_OK) == 0 ? 2 : 0) : (access("/INSTALAR", F_OK) == 0 ? 1 : 0);
	if (sesion >= 0) {
		/* [etapa 13] el que ha entrado */
		fmt(s.casa, sizeof s.casa, "/casa/%s", ses.nombre);
		copia(s.visible, ses.visible, sizeof s.visible);
		s.con_uid = 1;
		s.uid = ses.uid;
		s.cuentas = 1;
	} else {
		/* sin cuentas: la casa de siempre y el nombre del primer usuario (/casa/.config/usuario.txt) */
		FILE *f = fopen("/casa/.config/usuario.txt", "r");
		char l[120];

		copia(s.casa, getenv("HOME") && strcmp(getenv("HOME"), "/") ? getenv("HOME") : "/casa", sizeof s.casa);
		if (f) {
			if (fgets(l, sizeof l, f) && !strncmp(l, "nombre=", 7)) {
				l[strcspn(l, "\r\n")] = 0;
				copia(s.visible, l + 7, sizeof s.visible);
			}
			fclose(f);
		}
	}
	fmt(s.titulo, sizeof s.titulo, "Hispa-64%s%s", s.visible[0] ? " · " : "", s.visible);
	s.suspender = en.suspender == 1;
	s.sistema = sis_op;
	for (k = 0; k < HV_MAX; k++)
		s.ventanas += W[k].usada;
	ini_abre(&s);
}

/* [h64-menu-inicio] la pantalla, oscura, con «Se apaga el equipo…» */
static void pinta_despedida(const char *t)
{
	u32 r[4] = { 0, 0, (u32)AN, (u32)AL };

	lz_sin_recorte(&L);
	lz_rect(&L, 0, 0, AN, AL, 0x101820);
	lz_ui_negrita(&L, (AN - lz_ui_ancho_negrita(t)) / 2, AL / 2, t, 0xFFFFFF);
	ioctl(fb, FBIO_HISPA_COPIA, r);
}

/* [h64-menu-inicio] apagar o reiniciar (ya confirmado en el menú): que
 * cierren los programas (como al salir del escritorio); si alguno sigue
 * (pregunta si se guarda lo cambiado), no se hace y se dice; si no, al
 * núcleo (/dev/energia: «apagar» o «reiniciar»), que guarda lo de los
 * discos y cierra la casa */
static void apaga(int reinicia)
{
	const char *o = reinicia ? "reiniciar" : "apagar";
	int fd, n = (int)strlen(o);

	di("%s el equipo: se cierran los programas", o);
	if (!intenta_salir()) {
		ini_aviso(reinicia ? "No se reinicia todavía" : "No se apaga todavía",
			  "Algún programa pregunta si se guardan los cambios. Contéstele y vuelva a probar.");
		return;
	}
	suena("APAGAR.WAV");
	fd = open("/dev/energia", O_WRONLY);
	if (fd < 0 || write(fd, o, (size_t)n) != n) {
		di("no se puede %s el equipo desde aquí (%s)", o, strerror(errno));
		ini_aviso(reinicia ? "No se puede reiniciar" : "No se puede apagar",
			  "Este equipo no deja hacerlo desde el escritorio: use «Consola» y la orden «salir», o el botón de encendido.");
	} else {
		di("%s el equipo", o);
		pinta_despedida(reinicia ? "Se reinicia el equipo…" : "Se apaga el equipo…");
	}
	if (fd >= 0)
		close(fd);
}

static void bloquea(void);

/* [h64-aviso-actualizar] «Instalar ahora» en el aviso de las actualizaciones
 * (el vigía de ACTUALIZAR): lo mismo que «Actualizar…» del menú Inicio */
static void actualiza_de_aviso(void)
{
	if (access("/sistema", F_OK) || access("/ACTUALIZAR", F_OK)) {
		di("actualizar desde el aviso: Hispa-64 no está instalado");
		return;
	}
	di("actualizar Hispa-64 (desde el aviso)");
	if (sesion >= 0)
		abre_admin("/ACTUALIZAR=--ventana");
	else
		lanza("/ACTUALIZAR=--ventana");
}

/* [h64-menu-inicio] lo que se ha elegido en el menú */
static void haz_inicio(const ini_accion *a)
{
	switch (a->que) {
	case IA_LANZA:
		lanza(a->ruta);
		break;
	case IA_CONSOLA:
		saliendo = 1;
		di("salir del escritorio");
		suena("APAGAR.WAV");
		break;
	case IA_SISTEMA:
		di("%s", sis_op == 1 ? "instalar Hispa-64 en el disco" : "actualizar Hispa-64");
		/* [etapa 13] con cuentas, como administrador (ADMIN pide la contraseña) */
		if (sesion >= 0)
			abre_admin(sis_op == 1 ? "/INSTALAR=--ventana" : "/ACTUALIZAR=--ventana");	/* [etapa 13, U2] */
		else
			lanza(sis_op == 1 ? "/INSTALAR=--ventana" : "/ACTUALIZAR=--ventana");
		break;
	case IA_SESION:
		cierra_sesion();
		break;
	case IA_BLOQUEAR:
		bloquea();
		break;
	case IA_SUSPENDER: {
		int fd = open("/dev/energia", O_WRONLY);

		di("suspender el equipo");
		if (fd < 0 || write(fd, "suspender", 9) != 9)
			di("no se puede suspender (%s)", strerror(errno));
		if (fd >= 0)
			close(fd);
		break;
	}
	case IA_APAGAR:
	case IA_REINICIAR:
		apaga(a->que == IA_REINICIAR);
		break;
	}
	dana(0, AL - BARRA, 110, BARRA);	/* (el botón Inicio, hundido o no) */
}

/* el botón de la barra de la ventana k: dónde */
static int boton_barra_en(int x)
{
	int k, bx = 108;

	for (k = 0; k < HV_MAX; k++) {
		if (!W[k].usada)
			continue;
		if (bx + 170 > AN - 90)
			break;
		if (x >= bx && x < bx + 170)
			return k;
		bx += 176;
	}
	return -1;
}

static void pulsa(int b)
{
	int i, x = px_, y = py_;
	u32 t = so_tics();

	/* (las veces: dos o tres pulsaciones seguidas en el mismo sitio) */
	if (b == ult_boton && t - ult_clic_t < 450 && abs(x - ult_clic_x) < 5 && abs(y - ult_clic_y) < 5 && ult_veces < 3)
		ult_veces++;
	else
		ult_veces = 1;
	ult_boton = b;
	ult_clic_t = t;
	ult_clic_x = x;
	ult_clic_y = y;
	{			/* [h64-prioridad-foco] el último clic y dónde */
		int wv = entrada ? -1 : ventana_en(x, y);

		/* [L-1] en la pantalla de entrada (las contraseñas) o con una
		 * pregunta de permiso a la vista (la cámara, grabar), ni dónde */
		if (entrada || camv_pregunta() || grabv_pregunta())
			lat_entrada(b == 1 ? "un clic" : "un clic de otro botón", NULL, 0, 1);
		else if (wv >= 0)
			lat_entrada(b == 1 ? "un clic" : "un clic de otro botón", W[wv].titulo, W[wv].pid, 0);
		else
			lat_entrada(b == 1 ? "un clic" : "un clic de otro botón", y >= AL - BARRA ? "la barra" : "el escritorio", 0, 0);
	}
	if (b == 1 && camv_pulsa(x, y))		/* [la cámara] la pregunta del permiso y el aviso de la barra */
		return;
	if (b == 1 && grabv_pulsa(x, y))	/* [grabar] la pregunta de grabar */
		return;
	if (!entrada && (captura_pulsa(x, y) || avisos_pulsa(x, y)))	/* [h64-terminal] */
		return;
	if (entrada) {			/* [etapa 13] */
		if (b == 1)
			ent_pulsa(x, y);
		return;
	}
	if (emerg >= 0) {
		if (x >= em_x && x < em_x + em_an && y >= em_y && y < em_y + em_n * 26 + 8) {
			int k = (y - em_y - 4) / 26;

			if (k >= 0 && k < em_n && strcmp(em_op[k], "-") && !((em_grises >> k) & 1))
				cierra_emerg(k);
			return;
		}
		cierra_emerg(-1);
	}
	if (aviso_visible() && completa_arriba() < 0) {		/* [etapa 11 a] un clic en el aviso lo quita */
		int ax_, ay_;

		caja_aviso(&ax_, &ay_);
		if (x >= ax_ && x < ax_ + AVISO_AN && y >= ay_ && y < ay_ + AVISO_AL) {
			aviso_oculto = en.aviso;
			dana(ax_, ay_, AVISO_AN, AVISO_AL);
			di("aviso de la batería, quitado");
			return;
		}
	}
	if (inicio_abierto) {
		/* [h64-menu-inicio] lo del menú (o lo que pregunta), al menú; fuera, se cierra */
		ini_accion a;

		if (b == 4)
			return;
		if (ini_pulsa(x, y, b == 2 ? 2 : 1, &a)) {
			haz_inicio(&a);
			return;
		}
		dana(0, AL - BARRA, 110, BARRA);
		if (y >= AL - BARRA && x < 100)
			return;
	}
	if (y >= AL - BARRA && completa_arriba() < 0) {	/* ([juegos] a pantalla completa no hay barra) */
		if (x < 100) {
			if (b == 1)
				abre_inicio();
			return;
		}
		if (wf_x0 >= 0 && x >= wf_x0 && x < wf_x1) {	/* [etapa 13] el icono del Wi-Fi */
			di("el icono del Wi-Fi: REDWIFI");
			lanza("/REDWIFI");
			return;
		}
		i = boton_barra_en(x);
		if (i >= 0) {
			if (W[i].min) {
				W[i].min = 0;
				arriba_del_todo(i);
				pon_foco(i);
			} else if (i == foco) {
				W[i].min = 1;
				dana_ventana(i);
				pon_foco(-1);
			} else {
				arriba_del_todo(i);
				pon_foco(i);
			}
			dana(0, AL - BARRA, AN, BARRA);
		}
		return;
	}
	i = ventana_en(x, y);
	if (i < 0) {
		pon_foco(-1);
		return;
	}
	arriba_del_todo(i);
	pon_foco(i);
	if (y < W[i].y) {
		int mx, my, man, mal;

		marco(&W[i], &mx, &my, &man, &mal);
		/* los botones del título */
		if (x >= mx + man - 3 * BOTON - 4) {
			int f = (x - (mx + man - 3 * BOTON - 4)) / BOTON;

			if (f >= 2) {
				if (tit_reg) di("cerrar «%s»", W[i].titulo);
				else di("cerrar la ventana del proceso %d", W[i].pid);
				manda_clase(i, SO_CERRAR, 0, 0);
			} else if (f == 1) {
				maximiza(i, !W[i].max);
			} else {
				W[i].min = 1;
				dana_ventana(i);
				pon_foco(-1);
			}
			return;
		}
		if (ult_veces == 2 && b == 1) {
			maximiza(i, !W[i].max);
			return;
		}
		if (b == 1 && !W[i].max) {
			arrastra = i;
			ax = x - W[i].x;
			ay = y - W[i].y;
		}
		return;
	}
	if (b == 1 && !W[i].max && x >= W[i].x + W[i].an - ESQUINA && y >= W[i].y + W[i].al - ESQUINA) {
		estira = i;
		return;
	}
	if (x >= W[i].x && x < W[i].x + W[i].an && y < W[i].y + W[i].al) {
		captura = i;
		manda_raton(i, SO_BAJA, ult_veces);
	}
}

static void suelta_boton(void)
{
	if (captura_suelta(px_, py_))		/* [h64-terminal] */
		return;
	if (arrastra >= 0) {
		if (tit_reg) di("ventana «%s» movida a (%d, %d)", W[arrastra].titulo, W[arrastra].x, W[arrastra].y);
		else di("ventana del proceso %d movida a (%d, %d)", W[arrastra].pid, W[arrastra].x, W[arrastra].y);
		arrastra = -1;
	}
	if (estira >= 0) {
		ven *w = &W[estira];

		if (tit_reg) di("ventana «%s» de %dx%d", w->titulo, w->an, w->al);
		else di("ventana del proceso %d de %dx%d", w->pid, w->an, w->al);
		if (w->an != w->ban || w->al != w->bal)
			manda_clase(estira, SO_TAMANO, w->an, w->al);
		estira = -1;
	}
	if (captura >= 0) {
		manda_raton(captura, SO_SUBE, ult_veces);
		if (!botones)
			captura = -1;
	}
}

static int forma_en(int i, int x, int y)
{
	hv_ventana *h = W[i].h;
	int k, f = h->forma;

	x -= W[i].x;
	y -= W[i].y;
	for (k = 0; k < h->n_zonas && k < 16; k++)
		if (x >= h->zona[k][0] && y >= h->zona[k][1] && x < h->zona[k][0] + h->zona[k][2] && y < h->zona[k][1] + h->zona[k][3])
			f = h->zona[k][4];
	return f;
}

static void mueve(void)
{
	int i, ox = px_, oy = py_, f = SO_P_FLECHA;

	px_ = nx < 0 ? 0 : nx >= AN ? AN - 1 : nx;
	py_ = ny < 0 ? 0 : ny >= AL ? AL - 1 : ny;
	if (px_ == ox && py_ == oy)
		return;
	dana(ox - 10, oy - 10, 24, 28);
	dana(px_ - 10, py_ - 10, 24, 28);
	if (captura_mueve(px_, py_))		/* [h64-terminal] */
		return;
	if (arrastra >= 0) {
		ven *w = &W[arrastra];

		dana_ventana(arrastra);
		w->x = px_ - ax;
		w->y = py_ - ay;
		if (w->y < TITULO) w->y = TITULO;
		if (w->y > AL - BARRA - 8) w->y = AL - BARRA - 8;
		dana_ventana(arrastra);
		return;
	}
	if (estira >= 0) {
		ven *w = &W[estira];

		dana_ventana(estira);
		w->an = px_ - w->x + 4;
		w->al = py_ - w->y + 4;
		if (w->an < 160) w->an = 160;
		if (w->al < 100) w->al = 100;
		dana_ventana(estira);
		return;
	}
	if (inicio_abierto)
		ini_mueve(px_, py_);	/* [h64-menu-inicio] lo de encima, elegido */
	if (emerg >= 0) {
		int s = -1;

		if (px_ >= em_x && px_ < em_x + em_an && py_ >= em_y + 4 && py_ < em_y + 4 + em_n * 26)
			s = (py_ - em_y - 4) / 26;
		if (s != em_sel) {
			em_sel = s;
			dana(em_x, em_y, em_an, em_n * 26 + 8);
		}
	}
	i = captura >= 0 ? captura : ventana_en(px_, py_);
	if (i >= 0 && (captura >= 0 || (px_ >= W[i].x && py_ >= W[i].y && px_ < W[i].x + W[i].an && py_ < W[i].y + W[i].al))) {
		manda_raton(i, SO_MUEVE, 1);
		f = forma_en(i, px_, py_);
	}
	forma_puntero = f;
}

/* ---- el teclado ---- */
static void manda_tecla(u32 t, int mods)
{
	hv_suceso s;

	if (foco < 0)
		return;
	memset(&s, 0, sizeof s);
	s.clase = SO_TECLA;
	s.tecla = t;
	s.mods = mods | (shift ? SO_CON_MAYUS : 0);
	manda(foco, s);
}

static void tecla(int codigo, int valor)
{
	int abajo = valor != 0;
	u32 t = 0;

	if (valor == 1) {	/* [h64-prioridad-foco] la última tecla y quién la recibe */
		/* [L-1, Claude 1] nunca qué tecla; y en la pantalla de entrada (las
		 * contraseñas: entrar, «como administrador», bloquear, lo que
		 * confirman los de lanza_root) o con una pregunta de permiso a la
		 * vista (la cámara, grabar), ni dónde */
		if (entrada || camv_pregunta() || grabv_pregunta())
			lat_entrada("una tecla", NULL, 0, 1);
		else if (foco >= 0)
			lat_entrada("una tecla", W[foco].titulo, W[foco].pid, 0);
		else
			lat_entrada("una tecla", "el escritorio", 0, 0);
	}

	/* [juegos] tal cual, a la activa que lo ha pedido (los juegos: pulsada y soltada) */
	if (foco >= 0 && W[foco].crudas && !entrada && !inicio_abierto && emerg < 0) {
		hv_suceso s;

		memset(&s, 0, sizeof s);
		s.clase = HV_SO_CRUDA;
		s.tecla = (u32)codigo;
		s.veces = valor;
		manda(foco, s);
	}

	switch (codigo) {
	case KEY_LEFTSHIFT: case KEY_RIGHTSHIFT: shift = abajo; return;
	case KEY_LEFTCTRL: case KEY_RIGHTCTRL: ctrl = abajo; ctl->control = (u32)abajo; return;
	case KEY_LEFTALT: alt = abajo; return;
	case KEY_RIGHTALT: altgr = abajo; return;
	case KEY_SYSRQ:
		/* [h64-terminal] Impr Pant: la pantalla; Alt, la ventana activa; Mayús, una zona */
		if (valor == 1 && !entrada) {
			int mx = 0, my = 0, man = AN, mal = AL;

			if (alt && foco >= 0 && !W[foco].min)
				marco(&W[foco], &mx, &my, &man, &mal);
			captura_tecla(alt && foco >= 0 ? 1 : shift ? 2 : 0, mx, my, man, mal);
		}
		return;
	case KEY_LEFTMETA: case KEY_RIGHTMETA:
		if (entrada)
			return;
		if (valor == 1)
			logo = 1;
		if (valor == 0 && logo) {
			logo = 0;
			if (ini_menu_abierto()) cierra_inicio(); else if (!inicio_abierto) abre_inicio();
		}
		return;
	case KEY_COMPOSE:
		/* [h64-menu-inicio] la tecla del menú: en el menú Inicio, el del botón derecho */
		if (valor == 1 && inicio_abierto && !entrada) {
			ini_accion a;

			ini_tecla(0xFFFFFFFFu, 0, &a);
			haz_inicio(&a);
		}
		return;
	}
	logo = 0;
	if (!abajo)
		return;
	switch (codigo) {
	case KEY_UP: t = SO_T_ARRIBA; break;
	case KEY_DOWN: t = SO_T_ABAJO; break;
	case KEY_LEFT: t = SO_T_IZQUIERDA; break;
	case KEY_RIGHT: t = SO_T_DERECHA; break;
	case KEY_HOME: t = SO_T_INICIO; break;
	case KEY_END: t = SO_T_FIN; break;
	case KEY_PAGEUP: t = SO_T_RE_PAG; break;
	case KEY_PAGEDOWN: t = SO_T_AV_PAG; break;
	case KEY_DELETE: t = SO_T_SUPR; break;
	case KEY_INSERT: t = SO_T_INSERTAR; break;
	case KEY_F11: t = SO_T_F11; break;
	case KEY_F12: t = SO_T_F12; break;
	default:
		if (codigo >= KEY_F1 && codigo <= KEY_F10)
			t = SO_T_F1 + (codigo - KEY_F1);
	}
	if (!t)
		return;
	if (entrada) {			/* [etapa 13] las flechas: el usuario */
		if (t == SO_T_ARRIBA && ent_sel > 0)
			ent_elige(ent_sel - 1);
		else if (t == SO_T_ABAJO && ent_sel < n_cu - 1)
			ent_elige(ent_sel + 1);
		return;
	}
	if (inicio_abierto) {
		/* [h64-menu-inicio] con el menú abierto, las teclas son suyas */
		ini_accion a;

		ini_tecla(t, (shift ? SO_CON_MAYUS : 0) | (ctrl ? SO_CON_CONTROL : 0), &a);
		haz_inicio(&a);
		return;
	}
	/* [etapa 10 i] el menú emergente, con las flechas */
	if (emerg >= 0 && (t == SO_T_ARRIBA || t == SO_T_ABAJO || t == SO_T_INICIO || t == SO_T_FIN)) {
		mueve_emerg(t);
		return;
	}
	if (t == SO_T_F4 && alt) {
		if (foco >= 0) {
			if (tit_reg) di("Alt+F4: cerrar «%s»", W[foco].titulo);
			else di("Alt+F4: cerrar la ventana del proceso %d", W[foco].pid);
			manda_clase(foco, SO_CERRAR, 0, 0);
		}
		return;
	}
	manda_tecla(t, ctrl ? SO_CON_CONTROL : 0);
}

/* [etapa 10 i] la opción elegida del menú emergente, con el teclado (sin las
 * rayas ni las grises) */
static int em_vale(int k)
{
	return k >= 0 && k < em_n && strcmp(em_op[k], "-") && !((em_grises >> k) & 1);
}

static void mueve_emerg(u32 t)
{
	int k = em_sel, paso = (t == SO_T_ARRIBA || t == SO_T_FIN) ? -1 : 1, i;

	if (t == SO_T_INICIO)
		k = -1;
	if (t == SO_T_FIN)
		k = em_n;
	if (k < -1)
		k = -1;
	for (i = 0; i < em_n; i++) {
		k += paso;
		if (k < 0)
			k = em_n - 1;
		if (k >= em_n)
			k = 0;
		if (em_vale(k))
			break;
	}
	if (em_vale(k) && k != em_sel) {
		em_sel = k;
		dana(em_x, em_y, em_an, em_n * 26 + 8);
	}
}

static void letra(u32 u)
{
	if (camv_letra(u))		/* [la cámara] con la pregunta del permiso abierta, las teclas son suyas */
		return;
	if (grabv_letra(u))		/* [grabar] y con la de grabar */
		return;
	if (!entrada && captura_letra(u))	/* [h64-terminal] */
		return;
	if (entrada) {			/* [etapa 13] */
		ent_letra(u);
		return;
	}
	/* [h64-menu-inicio] Ctrl+Esc lo cierra; lo demás, al menú (lo escrito busca) */
	if (u == 27 && ctrl && ini_menu_abierto()) {
		cierra_inicio();
		dana(0, AL - BARRA, 110, BARRA);
		return;
	}
	if (inicio_abierto) {
		ini_accion a;

		ini_letra(u, (shift ? SO_CON_MAYUS : 0) | (ctrl ? SO_CON_CONTROL : 0) | (alt ? SO_CON_CONTROL : 0), &a);
		haz_inicio(&a);
		return;
	}
	if (u == 27 && avisos_esc())
		return;
	if (u == 27 && ctrl) {
		abre_inicio();
		return;
	}
	if (emerg >= 0 && u == 27) {
		cierra_emerg(-1);
		return;
	}
	if (emerg >= 0 && u == 13) {
		/* [etapa 10 i] Intro: la elegida con las flechas */
		cierra_emerg(em_vale(em_sel) ? em_sel : -1);
		return;
	}
	if (u == 13) {
		manda_tecla(SO_INTRO, 0);
	} else if (u == 127 || (u == 8 && !ctrl)) {
		manda_tecla(SO_RETROCESO, 0);
	} else if (u == 9) {
		if (ctrl)
			manda_tecla(SO_T_CTRL_TAB, 0);
		else if (shift)
			manda_tecla(SO_T_MAYUS_TAB, 0);
		else
			manda_tecla(SO_TAB, 0);
	} else if (u == 27) {
		manda_tecla(SO_ESC, 0);
	} else if (u >= 1 && u <= 26) {
		manda_tecla(u, SO_CON_CONTROL);
	} else if (alt && ((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z'))) {
		manda_tecla(SO_T_ALT + ((u | 32) - 'a'), 0);
	} else if (u >= 32) {
		/* [etapa 10 i] con Control, que lo sepa el programa (Ctrl +, Ctrl -, Ctrl 0) */
		manda_tecla(u, ctrl && !altgr ? SO_CON_CONTROL : 0);
	}
}

static void rueda(int pasos)
{
	int i = ventana_en(px_, py_);
	hv_suceso s;

	if (!entrada && inicio_abierto) {
		ini_rueda(px_, py_, pasos);	/* [h64-menu-inicio] */
		return;
	}
	if (entrada || i < 0 || py_ < W[i].y)
		return;
	memset(&s, 0, sizeof s);
	s.clase = SO_RUEDA;
	s.x = px_ - W[i].x;
	s.y = py_ - W[i].y;
	s.pasos = pasos;
	s.mods = (shift ? SO_CON_MAYUS : 0) | (ctrl ? SO_CON_CONTROL : 0);
	manda(i, s);
}

/* [WDDM] La pantalla ha cambiado de medida (EV_PANTALLA: el driver de
 * gráficos del fabricante ha puesto otro modo, lo pide Ajustes): /dev/fb0
 * otra vez en la memoria con sus medidas nuevas, el tapiz, la barra y el
 * menú a su sitio; las ventanas maximizadas o a pantalla completa, a la
 * medida nueva; las demás, donde estaban si caben, y si no, dentro. */
static void cambia_pantalla(void)
{
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	u8 *m;
	u32 *t;
	int k, an0 = AN, al0 = AL;

	if (ioctl(fb, FBIOGET_VSCREENINFO, &v) || ioctl(fb, FBIOGET_FSCREENINFO, &f) || v.bits_per_pixel != 32) {
		di("la pantalla ha cambiado y no es de 32 bits por punto: se sigue con la de antes");
		return;
	}
	m = mmap(0, f.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb, 0);
	t = malloc((size_t)v.xres * v.yres * 4);
	if (m == MAP_FAILED || !t) {
		di("la pantalla ha cambiado a %ux%u y no se puede poner en la memoria (%s): se sigue con la de antes", v.xres, v.yres,
		   strerror(errno));
		if (m != MAP_FAILED)
			munmap(m, f.smem_len);
		free(t);
		return;
	}
	munmap(fbm, fbl);
	free(tapiz);
	fbm = m;
	fbl = f.smem_len;
	tapiz = t;
	AN = (int)v.xres;
	AL = (int)v.yres;
	PASO = (int)(f.line_length / 4);
	atras = (u32 *)(fbm + fbl / 2);
	L.p = atras;
	L.an = AN;
	L.al = AL;
	L.paso = PASO;
	lz_sin_recorte(&L);
	ctl->pant_an = AN;
	ctl->pant_al = AL;
	ctl->libre_an = AN;
	ctl->libre_al = AL - BARRA;
	hace_tapiz();
	avisos_pantalla(AN, AL);
	{
		ini_entorno ie = { &L, AN, AL, BARRA, dana, di };

		ini_pantalla(&ie);
	}
	captura_inicia(atras, PASO, AN, AL, dana_cb, compone_cb, lanza);
	for (k = 0; k < HV_MAX; k++) {
		ven *w = &W[k];

		if (!w->usada)
			continue;
		if (w->completa) {
			w->x = 0;
			w->y = 0;
			w->an = AN;
			w->al = AL;
			manda_clase(k, SO_TAMANO, w->an, w->al);
		} else if (w->max || (w->an >= an0 - 2 * BORDE - 4 && w->al >= al0 - BARRA - TITULO - BORDE - 4)) {
			/* (las maximizadas, y las que ya llenaban la pantalla de antes sin estarlo: a toda la nueva) */
			w->x = BORDE;
			w->y = TITULO;
			w->an = AN - 2 * BORDE;
			w->al = AL - BARRA - TITULO - BORDE;
			manda_clase(k, SO_TAMANO, w->an, w->al);
		} else {
			if (w->x + 120 > AN)
				w->x = AN - 120 > BORDE ? AN - 120 : BORDE;
			if (w->y + TITULO > AL - BARRA)
				w->y = AL - BARRA - 2 * TITULO > TITULO ? AL - BARRA - 2 * TITULO : TITULO;
		}
	}
	if (nx >= AN) nx = AN - 1;
	if (ny >= AL) ny = AL - 1;
	if (px_ >= AN) px_ = AN - 1;
	if (py_ >= AL) py_ = AL - 1;
	dana_todo();
	compone_lo_danado();
	di("la pantalla ha cambiado: %dx%d, %d puntos por línea", AN, AL, PASO);
}

/* lee lo que haya en /dev/input/event0 (sin esperar); cuántos */
static int lee_sucesos(void)
{
	struct input_event e[64];
	int n, k, total = 0;

	while ((n = (int)read(ev, e, sizeof e)) > 0) {
		n /= (int)sizeof e[0];
		for (k = 0; k < n; k++) {
			switch (e[k].type) {
			case EV_ABS:
				if (e[k].code == ABS_X) nx = e[k].value;
				else if (e[k].code == ABS_Y) ny = e[k].value;
				break;
			case EV_KEY:
				if (e[k].code >= BTN_LEFT && e[k].code <= BTN_MIDDLE) {
					int bit = e[k].code == BTN_LEFT ? 1 : e[k].code == BTN_RIGHT ? 2 : 4;

					if (e[k].value) botones_nuevos |= bit; else botones_nuevos &= ~bit;
				} else {
					tecla(e[k].code, e[k].value);
				}
				break;
			case EV_REL:
				if (e[k].code == REL_WHEEL)
					rueda(e[k].value);
				break;
			case EV_LETRA:
				letra((u32)e[k].value);
				break;
			case EV_PANTALLA:	/* [WDDM] */
				cambia_pantalla();
				break;
			case EV_SYN:
				mueve();
				if (botones_nuevos != botones) {
					int antes = botones, b;

					botones = botones_nuevos;
					for (b = 1; b <= 4; b <<= 1) {
						if ((botones & b) && !(antes & b))
							pulsa(b);
						else if (!(botones & b) && (antes & b))
							suelta_boton();
					}
				}
				break;
			}
		}
		total += n;
	}
	return total;
}

/* salir del escritorio: que cierren los programas (2 s); si alguno sigue
 * (pregunta si se guarda lo cambiado), no se sale: se le deja contestar */
static int intenta_salir(void)
{
	int k, vuelta, quedan = 0;

	for (k = 0; k < HV_MAX; k++)
		if (W[k].usada)
			manda_clase(k, SO_CERRAR, 0, 0);
	for (vuelta = 0; vuelta < 200; vuelta++) {
		quedan = 0;
		mira_huecos();
		for (k = 0; k < HV_MAX; k++)
			if (W[k].usada) {
				if (kill(W[k].pid, 0) && errno == ESRCH)
					quita(k, "el programa ha acabado");
				else
					quedan++;
			}
		compone_lo_danado();
		if (!quedan)
			return 1;
		so_duerme(10);
	}
	di("no se sale: %d programas siguen abiertos (quizá preguntan si se guarda lo cambiado)", quedan);
	return 0;
}

static void al_acabar(int s)
{
	(void)s;
	saliendo = 1;
}

/* ---- [estable] esperar sin dar vueltas ----
 * Antes, el bucle miraba cada 10 ms (100 veces por segundo, sin nada que
 * hacer). Ahora duerme en poll() hasta que pasa algo: el teclado o el ratón
 * (el núcleo despierta a quien espera en /dev/input/event0), un programa
 * (su socket), una confirmación (sus tubos) o el futex común de los
 * programas de antes, que un hilo pasa a un tubo; y, como mucho, hasta el
 * minuto siguiente (el reloj de la barra) o 2 s (la batería y el Wi-Fi). */
static int tubo_aviso[2] = { -1, -1 };
static volatile u32 aviso_pend;

static void *hilo_aviso(void *x)
{
	u32 dicho = ctl->aviso;

	(void)x;
	for (;;) {
		u32 v = ctl->aviso;

		if (v != dicho) {
			dicho = v;
			if (!__sync_lock_test_and_set(&aviso_pend, 1)) {
				char c = 1;

				if (write(tubo_aviso[1], &c, 1) < 0) {
				}
			}
		}
		hv_espera(&ctl->aviso, v, 1000);
		/* (uno que lo suba sin parar: como mucho, 500 vueltas por segundo) */
		if (aviso_pend)
			so_duerme(2);
	}
	return NULL;
}

static void vacia_aviso(void)
{
	char b[64];

	if (tubo_aviso[0] < 0)
		return;
	aviso_pend = 0;
	while (read(tubo_aviso[0], b, sizeof b) > 0)
		;
}

static void espera_algo(void)
{
	struct pollfd p[3 + MAX_CLI + N_CONF];
	int n = 0, k, ms;
	time_t t = time(NULL);

	p[n].fd = ev;
	p[n++].events = POLLIN;
	if (tubo_aviso[0] >= 0) {
		p[n].fd = tubo_aviso[0];
		p[n++].events = POLLIN;
	}
	for (k = 0; k < MAX_CLI; k++)
		if (cli[k].sock >= 0) {
			p[n].fd = cli[k].sock;
			p[n++].events = POLLIN;
		}
	for (k = 0; k < N_CONF; k++)
		if (conf[k].pid) {
			p[n].fd = conf[k].pide;
			p[n++].events = POLLIN;
		}
	if (lat_fd() >= 0) {		/* [h64-prioridad-foco] ESCRITORIO LATENCIA */
		p[n].fd = lat_fd();
		p[n++].events = POLLIN;
	}
	/* hasta el minuto siguiente (el reloj), o 2 s (la energía); y 1 s si hay
	 * ventanas de programas de antes (¿siguen vivos?: mira_huecos) */
	ms = (int)(60 - t % 60) * 1000 + 20;
	if (ms > 2000)
		ms = 2000;
	for (k = 0; k < HV_MAX; k++)
		if (W[k].usada && W[k].cli < 0 && ms > 1000)
			ms = 1000;
	poll(p, (nfds_t)n, ms);
}

int ofi_principal(const char *args)
{
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	int fd;
	char a[1024], *s;

	letras_inicia();
	for (int c = 0; c < MAX_CLI; c++)
		cli[c].sock = -1;
	fb = open("/dev/fb0", O_RDWR | O_CLOEXEC);	/* ([etapa 13] que no lo hereden los programas) */
	if (fb < 0) {
		di("no hay pantalla gráfica (/dev/fb0: %s)", strerror(errno));
		return 1;
	}
	if (ioctl(fb, FBIOGET_VSCREENINFO, &v) || ioctl(fb, FBIOGET_FSCREENINFO, &f) || v.bits_per_pixel != 32) {
		di("la pantalla no es de 32 bits por punto");
		return 1;
	}
	AN = (int)v.xres;
	AL = (int)v.yres;
	PASO = (int)(f.line_length / 4);
	fbl = f.smem_len;
	fbm = mmap(0, fbl, PROT_READ | PROT_WRITE, MAP_SHARED, fb, 0);
	if (fbm == MAP_FAILED) {
		di("no se puede poner la pantalla en la memoria (%s)", strerror(errno));
		return 1;
	}
	atras = (u32 *)(fbm + fbl / 2);
	L.p = atras;
	L.an = AN;
	L.al = AL;
	L.paso = PASO;
	lz_sin_recorte(&L);
	tapiz = malloc((size_t)AN * AL * 4);
	if (!tapiz)
		return 1;
	ev = open("/dev/input/event0", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (ev < 0 || ioctl(ev, EVIOCGRAB, 1)) {
		di("no se puede tener el teclado y el ratón (/dev/input/event0)");
		return 1;
	}
	/* el sitio de las ventanas */
	shm_unlink(HV_NOMBRE);
	fd = shm_open(HV_NOMBRE, O_CREAT | O_EXCL | O_RDWR, 0666);
	if (fd < 0 || ftruncate(fd, sizeof(hv_control))) {
		di("no se puede hacer %s", HV_NOMBRE);
		return 1;
	}
	ctl = mmap(0, sizeof(hv_control), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (ctl == MAP_FAILED)
		return 1;
	memset(ctl, 0, sizeof *ctl);
	ctl->version = 1;
	ctl->servidor = getpid();
	ctl->pant_an = AN;
	ctl->pant_al = AL;
	ctl->libre_an = AN;
	ctl->libre_al = AL - BARRA;
	__sync_synchronize();
	ctl->magia = HV_MAGIA;
	signal(SIGCHLD, SIG_IGN);
	signal(SIGTERM, al_acabar);
	nx = px_ = AN / 2;
	ny = py_ = AL / 2;
	hace_tapiz();
	avisos_inicia(dana_cb, AN, AL, BARRA);		/* [h64-terminal] */
	avisos_ayudas(lanza, suena);			/* [0.14] las órdenes de los botones y el sonido */
	avisos_sistema(actualiza_de_aviso);		/* [h64-aviso-actualizar] */
	{	/* [revisión de Claude 1] ¿los títulos en el registro? (ventanas=titulos
		 * en la línea del núcleo: la 680, op 5) */
		tit_reg = syscall(680, 5) == 1;
		di("registro: %s", tit_reg ? "con los títulos de las ventanas (ventanas=titulos: depuración)" : "sin los títulos de las ventanas");
	}
	lat_inicia(di);					/* [h64-prioridad-foco] ESCRITORIO LATENCIA */
	lat_titulos(tit_reg);
	/* [h64-prioridad-foco] (docs/64/HISPA-64.md, sección 85) el escritorio,
	 * INTERACTIVO: pasa por delante de los programas al despertar (el
	 * envejecimiento del núcleo no deja sin procesador a los demás) */
	if (syscall(680, 0) == 0)
		di("prioridad: el escritorio, interactiva");
	else
		di("prioridad: el núcleo no sube el escritorio (%s)", strerror(errno));
	{
		/* [h64-menu-inicio] el menú Inicio */
		ini_entorno ie = { &L, AN, AL, BARRA, dana, di };

		ini_inicia(&ie);
	}
	captura_inicia(atras, PASO, AN, AL, dana_cb, compone_cb, lanza);
	dana_todo();
	compone_lo_danado();
	di("en marcha: %dx%d, %d puntos por línea; el protocolo en /dev/shm%s (%d KB)", AN, AL, PASO, HV_NOMBRE,
	   (int)(sizeof(hv_control) / 1024));
	/* [h64-archivos] sin cuentas, el volumen de la casa de siempre (con cuentas: al entrar) */
	volumen_guardado(getenv("HOME") && strcmp(getenv("HOME"), "/") ? getenv("HOME") : "/casa");
	suena("INICIO.WAV");		/* [etapa 12] (de la rama adelgaza) */
	/* [tanda 7] la seguridad, como uid 0 y antes de la entrada: el cortafuegos
	 * y sus servicios (ESCUDOD, SSHD, TAILSCALE, WG), lo guardado en
	 * /casa/.hispa/seguridad.txt (programas/seguridad/ajustes/seguridad.c) */
	if (access("/SEGURIDAD", X_OK) == 0) {
		char *sa[] = { "/SEGURIDAD", "--arranque", NULL };
		pid_t h;

		if (!posix_spawn(&h, sa[0], NULL, NULL, sa, environ))
			di("la seguridad: SEGURIDAD --arranque (proceso %d)", (int)h);
	}
	/* [h64-aviso-actualizar] con Hispa-64 instalado, el vigía de las
	 * actualizaciones (ACTUALIZAR --vigia: una vez al día mira el catálogo
	 * firmado y, si hay algo nuevo, lo aconseja con un aviso; nunca baja ni
	 * instala nada solo). Empieza como uid 0 (lee y apunta en /sistema) y lo
	 * de la red lo hace un hijo sin privilegios; uno solo aunque VENTANAS
	 * vuelva a arrancar */
	if (access("/sistema", F_OK) == 0 && access("/ACTUALIZAR", X_OK) == 0) {
		char *va[] = { "/ACTUALIZAR", "--vigia", NULL };
		pid_t h;

		if (!posix_spawn(&h, va[0], NULL, NULL, va, environ))
			di("las actualizaciones: ACTUALIZAR --vigia (proceso %d)", (int)h);
	}
	/* [juegos] la configuración de los mandos (MANDOS.INI), al núcleo */
	if (access("/MANDOS", X_OK) == 0)
		lanza("/MANDOS=--carga");
	/* [etapa 13] con cuentas, antes la entrada (y los programas de la línea, al entrar) */
	abre_entrada();
	if (entrada) {
		copia(args_luego, args, sizeof args_luego);
		dana_todo();
		compone_lo_danado();
	}
	/* los programas de la línea */
	copia(a, entrada ? "" : args, sizeof a);
	for (s = strtok(a, " "); s; s = strtok(NULL, " ")) {
		char r[300];

		fmt(r, sizeof r, "%s%s", s[0] == '/' ? "" : "/", s);
		lanza(r);
	}
	{
		pthread_t hl;

		if (pipe2(tubo_aviso, O_CLOEXEC | O_NONBLOCK) || pthread_create(&hl, NULL, hilo_aviso, NULL)) {
			di("sin el hilo del aviso: se mira cada 10 ms, como antes");
			tubo_aviso[0] = -1;
		}
	}
	camv_inicia(dana_cb, AN, AL, BARRA, tubo_aviso[0] >= 0 ? tubo_aviso[1] : -1, di_cam);	/* [la cámara] */
	grabv_inicia(dana_cb, AN, AL, BARRA, tubo_aviso[0] >= 0 ? tubo_aviso[1] : -1, di_cam);	/* [grabar] */
	for (;;) {
		while (!saliendo) {
			u32 visto = ctl->aviso;
			int hubo = 0;
			time_t t = time(NULL);
			/* [la cámara, Camara-1] cuánto tarda la vuelta: si el escritorio se queda
			 * parado (ni el puntero se mueve), que quede dicho en el registro, y dónde */
			u32 v0 = ms_ahora(), v1, v2, v3;

			lat_empieza();			/* [h64-prioridad-foco] las marcas de la vuelta */
			vacia_aviso();
			hubo += lee_sucesos();
			hubo += lee_clientes();
			lat_marca(LAT_LEER);
			v1 = ms_ahora();
			mira_huecos();
			lat_marca(LAT_HUECOS);
			mira_confirmaciones();		/* [0.13.0, U2] */
			lat_marca(LAT_CONFIRMA);
			avisos_mira();			/* [h64-terminal] */
			lat_mira();			/* [h64-prioridad-foco] */
			lat_marca(LAT_AVISOS);
			camv_mira();			/* [la cámara] */
			lat_marca(LAT_CAMARA);
			grabv_mira();			/* [grabar] */
			lat_marca(LAT_GRABAR);
			de_fondo();			/* [0.14] */
			lat_marca(LAT_FONDO);
			captura_mira();
			lat_marca(LAT_CAPTURA);
			if ((int)(t / 60) != reloj_min) {
				reloj_min = (int)(t / 60);
				dana(AN - 90, AL - BARRA, 90, BARRA);
			}
			/* [etapa 11 a] la energía, cada 2 s (y el brillo, que se quite) */
			if (t - en_leido >= 2 || t < en_leido) {
				int x, y, ah = brillo_hasta;

				en_leido = t;
				if (lee_wifi())		/* [etapa 13] el icono del Wi-Fi */
					dana(AN - 260, AL - BARRA, 260, BARRA);
				if (lee_energia() || (ah && t >= ah)) {
					if (ah && t >= ah)
						brillo_hasta = 0;
					caja_aviso(&x, &y);
					dana(AN - 220, AL - BARRA, 220, BARRA);
					dana(x, y, AVISO_AN, AVISO_AL);
				}
			}
			lat_marca(LAT_BARRA);
			v2 = ms_ahora();
			hubo += compone_lo_danado();
			v3 = ms_ahora();
			lat_acaba();
			if (v3 - v0 >= 300) {
				static u32 paradas, dichas;

				paradas++;
				if (dichas < 40) {
					dichas++;
					di("una vuelta del escritorio ha tardado %u ms (lo que llega del teclado, el ratón y los programas, %u; lo demás, %u; pintar, %u); van %u",
					   v3 - v0, v1 - v0, v2 - v1, v3 - v2, paradas);
				}
			}
			if (!hubo && visto == ctl->aviso) {
				if (tubo_aviso[0] >= 0)
					espera_algo();
				else
					hv_espera(&ctl->aviso, visto, 10);
			}
		}
		if (intenta_salir())
			break;
		saliendo = 0;
	}
	ctl->magia = 0;
	shm_unlink(HV_NOMBRE);
	di("fuera; la pantalla vuelve a la consola");
	return 0;
}
