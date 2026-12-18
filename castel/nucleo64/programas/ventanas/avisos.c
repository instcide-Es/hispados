/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/avisos.c - Hispa-64: las notificaciones del
 * sistema en VENTANAS (docs/64/HISPA-64.md, «Las notificaciones»): lo que
 * mandan los programas con oficina/comun/avisa.c (un datagrama al socket de
 * Unix abstracto «\0hispa-avisos») se ve
 *  - en un globo abajo a la derecha, encima de la barra (hasta tres, uno
 *    sobre otro): el icono (cada uno con su forma: el círculo con la «i»,
 *    el visto bueno, el triángulo con «!», el octógono con la «×», el
 *    sobre, el calendario, la flecha, la cámara, la pila, el reloj, el
 *    escudo; así no depende del color), el programa y la hora en pequeño, el
 *    título en negrita, el texto (hasta tres renglones) y hasta dos botones
 *    (el principal, relleno); la «×» lo quita; se va solo a los 7 s (con
 *    botones, a los 20 s); un clic en él lo quita;
 *  - y en la lista de los de hoy: la campana de la barra (con cuántos hay
 *    sin ver, en cifras), que la abre y la cierra; en la lista, «Borrar
 *    todos» y «No molestar» (con su casilla: con él, no salen globos, pero
 *    se apuntan).
 * Con el tema claro o el oscuro del que avisa (el mensaje lo dice). Lo que
 * pasa lo dice por la salida («VENTANAS: aviso de ...»): lo miran las pruebas.
 *
 * [0.14] El único sistema de avisos (antes había tres: este, el de Correo y
 * Agenda por memoria compartida y la ventanita del Reloj). De los otros:
 *  - los avisos «fijos» (las citas de la Agenda, las alarmas del Reloj) no
 *    se van solos y salen también con «No molestar»;
 *  - «clave»: uno nuevo con la misma clave sustituye al de antes, y
 *    «HAV1Q» quita los de una clave (la Agenda, al posponer o dar por hecha
 *    una cita);
 *  - las órdenes del clic y de los botones, que VENTANAS lanza como el
 *    usuario (lanza de ventanas.c) aunque el que avisó ya no esté; solo las
 *    de la lista (vale_orden: cualquiera puede mandar un aviso);
 *  - el sonido (AVISO.WAV) al llegar; con «insiste», otra vez cada 5 s
 *    mientras se ve (hasta 12: las alarmas);
 *  - quién lo manda (SO_PASSCRED): con alguien dentro, solo los suyos y los
 *    del sistema (uid 0); al entrar otro, la lista empieza de cero.
 * [h64-aviso-actualizar] Los del sistema con «sesion=1» (el aviso de las
 * actualizaciones) que llegan con la pantalla de entrada se guardan (hasta
 * N_ESPERAN) y salen al entrar alguien; y su orden «/ACTUALIZAR=--ventana»
 * (solo de uno del sistema) la lanza VENTANAS como «Actualizar…» del menú
 * Inicio (con cuentas, por la contraseña de un administrador).
 */
#define _GNU_SOURCE		/* [0.14] struct ucred (SO_PASSCRED) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/uio.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "avisa.h"
#include "avisos.h"

#define N_HIST 60
#define N_GLOBOS 3
#define GLOBO_AN 400
#define LISTA_AN 440
#define FILA_LISTA 70

typedef struct {
	int icono, oscuro, visto;
	char programa[48], titulo[120], texto[400];
	char boton[2][40];
	char orden[3][200];		/* [0.14] la de cada botón y la del clic */
	char clave[64];			/* [0.14] (vacía: ninguna) */
	int fijo, insiste;		/* [0.14] */
	int sesion;			/* [h64-aviso-actualizar] (del sistema) con la entrada, espera a que entre alguien */
	long uid;			/* [0.14] quién lo manda (-1: no se sabe) */
	unsigned id;
	struct sockaddr_un de;
	socklen_t de_l;
	time_t cuando;
	int contestado;
} aviso;

/* los colores de la Oficina 64 (tema.h: los del claro y el oscuro) */
typedef struct {
	u32 fondo, raya, tinta, gris, acento, sobre_acento, encima, error;
} colores;
static const colores C_CLARO = { 0xFFFFFF, 0x767F8C, 0x1A212B, 0x5D6876, 0x1F5FC4, 0xFFFFFF, 0xE8EEF7, 0xB3261E };
static const colores C_OSCURO = { 0x262B32, 0x8B95A3, 0xE6EAF0, 0x9AA4B2, 0x74AAFF, 0x0C1424, 0x2D343E, 0xFF7B72 };

static int fd = -1;
static void (*dana_)(int, int, int, int);
static int AN, AL, BARRA;
static aviso hist[N_HIST];
static int n_hist;			/* los de hoy (el último, el más nuevo) */
static struct {
	int k;				/* el índice en hist (-1: nada) */
	long hasta;			/* (ms; 0: fijo, sin plazo) */
	int y, al;			/* dónde está */
	int sonado;			/* [0.14] las veces que ha sonado (los que insisten) */
	long prox;			/* [0.14] (ms) cuándo otra vez */
} globo[N_GLOBOS];
static int no_molestar, lista_abierta;
static int camp_x0 = -1, camp_x1 = -1;	/* la campana en la barra */
static int dia_de_hoy = -1;
static void (*lanza_)(const char *);	/* [0.14] (ventanas.c) */
static void (*suena_)(const char *);
static long ses_uid = -1;		/* [0.14] el que ha entrado (-1: nadie, sin cuentas) */
static void (*sistema_)(void);		/* [h64-aviso-actualizar] «Actualizar…» del menú Inicio (ventanas.c) */
#define N_ESPERAN 4
static aviso espera_[N_ESPERAN];		/* [h64-aviso-actualizar] los que esperan a que entre alguien */
static int n_espera;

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

static long ms_ahora(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

static const colores *col(const aviso *a)
{
	return a && a->oscuro ? &C_OSCURO : &C_CLARO;
}

/* el nombre del socket (AVISA_NOMBRE en las pruebas) */
static const char *nombre(void)
{
	const char *e = getenv("AVISA_NOMBRE");

	return e && e[0] && strlen(e) < 90 ? e : AVISOS_NOMBRE;
}

void avisos_ayudas(void (*lanza)(const char *), void (*suena)(const char *))
{
	lanza_ = lanza;
	suena_ = suena;
}

void avisos_pantalla(int an, int al)
{
	AN = an;
	AL = al;
}

void avisos_inicia(void (*dana)(int, int, int, int), int an, int al, int barra)
{
	struct sockaddr_un a;
	int k, uno = 1;
	const char *nom = nombre();

	dana_ = dana;
	AN = an;
	AL = al;
	BARRA = barra;
	for (k = 0; k < N_GLOBOS; k++)
		globo[k].k = -1;
	fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	if (fd < 0) {
		di("avisos: sin socket (%s)", strerror(errno));
		return;
	}
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	memcpy(a.sun_path + 1, nom, strlen(nom));
	if (bind(fd, (struct sockaddr *)&a, (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(nom)))) {
		di("avisos: no se puede escuchar en «%s» (%s)", nom, strerror(errno));
		close(fd);
		fd = -1;
		return;
	}
	/* [0.14] con cada aviso, quién lo manda */
	if (setsockopt(fd, SOL_SOCKET, SO_PASSCRED, &uno, sizeof uno))
		di("avisos: sin SO_PASSCRED (%s)", strerror(errno));
	di("avisos: escuchando en «\\0%s»", nom);
}

/* ---- el mensaje ---- */
static const char *valor(const char *m, const char *clave, char *d, int cabe)
{
	char k[24];
	const char *p;
	int n = 0;

	snprintf(k, sizeof k, "\n%s=", clave);
	p = strstr(m, k);
	d[0] = 0;
	if (!p)
		return d;
	p += strlen(k);
	while (*p && *p != '\n' && n < cabe - 1) {
		d[n++] = *p == '\x1f' ? '\n' : *p;	/* (\x1f: un salto de línea del texto) */
		p++;
	}
	/* (sin cortar una letra de UTF-8 por la mitad) */
	while (n > 0 && *p && *p != '\n' && ((u8)d[n] & 0xC0) == 0x80)
		n--;
	d[n] = 0;
	return d;
}

static void dana_globos(void)
{
	int y0 = AL - BARRA - 12 - N_GLOBOS * 160;

	if (y0 < 0)
		y0 = 0;
	dana_(AN - GLOBO_AN - 24, y0, GLOBO_AN + 24, AL - BARRA - y0);
}

static void dana_lista(void)
{
	dana_(AN - LISTA_AN - 16, 0, LISTA_AN + 16, AL - BARRA);
}

static void dana_campana(void)
{
	if (camp_x0 >= 0)
		dana_(camp_x0 - 4, AL - BARRA, camp_x1 - camp_x0 + 8, BARRA);
	else
		dana_(AN - 320, AL - BARRA, 320, BARRA);
}

static void contesta(aviso *a, int boton)
{
	char m[64];
	int n;

	if (a->contestado || !a->id || !a->de_l)
		return;
	a->contestado = 1;
	n = snprintf(m, sizeof m, "HAV1R\nid=%u\nboton=%d\n", a->id, boton);
	if (sendto(fd, m, (size_t)n, MSG_DONTWAIT, (struct sockaddr *)&a->de, a->de_l) != n)
		di("avisos: no se puede contestar a «%s» (%s)", a->programa, strerror(errno));
}

static void quita_globo(int g, int boton)
{
	int k = globo[g].k;

	if (k < 0)
		return;
	if (hist[k].boton[0][0])
		contesta(&hist[k], boton);
	globo[g].k = -1;
	/* (los de encima bajan) */
	for (; g + 1 < N_GLOBOS; g++)
		globo[g] = globo[g + 1];
	globo[N_GLOBOS - 1].k = -1;
	dana_globos();
}

/* uno nuevo (el más viejo se va si no cabe) */
static int apunta(const aviso *a)
{
	int k;

	if (n_hist == N_HIST) {
		/* (el más viejo fuera; los globos que lo señalan, uno menos) */
		int g;

		for (g = 0; g < N_GLOBOS; g++)
			if (globo[g].k == 0)
				quita_globo(g, 0), g--;
		memmove(&hist[0], &hist[1], sizeof hist[0] * (N_HIST - 1));
		n_hist--;
		for (g = 0; g < N_GLOBOS; g++)
			if (globo[g].k > 0)
				globo[g].k--;
	}
	k = n_hist++;
	hist[k] = *a;
	return k;
}

/* [0.14] quita el k de los de hoy (y su globo, si lo tiene) */
static void quita_hist(int k)
{
	int g;

	for (g = 0; g < N_GLOBOS; g++)
		if (globo[g].k == k)
			quita_globo(g, 0), g--;
	memmove(&hist[k], &hist[k + 1], sizeof hist[0] * (size_t)(n_hist - k - 1));
	n_hist--;
	for (g = 0; g < N_GLOBOS; g++)
		if (globo[g].k > k)
			globo[g].k--;
}

/* [0.14] los de esa clave y de ese usuario, fuera; cuántos */
static int quita_clave(const char *clave, long uid)
{
	int k, n = 0;

	for (k = n_hist - 1; k >= 0; k--)
		if (hist[k].clave[0] && !strcmp(hist[k].clave, clave) && hist[k].uid == uid) {
			quita_hist(k);
			n++;
		}
	if (n) {
		dana_globos();
		dana_campana();
		if (lista_abierta)
			dana_lista();
	}
	return n;
}

/* [0.14] lo que se puede lanzar desde un aviso: solo los programas de la
 * casa, sin nada detrás, y las dos órdenes de los avisos de la Agenda
 * (posponer y hecho: letras y números de un UID). Cualquiera puede mandar
 * un aviso: que no pueda hacer que se arranque otra cosa (ADMIN, INSTALAR,
 * un archivo cualquiera) con un clic */
static int vale_orden(const char *o)
{
	static const char *const vale[] = { "/CORREO", "/AGENDA", "/PLUMA", "/CUENTAS", "/NOTAS", "/BLOC", "/NAVEGADOR", "/REDWIFI",
		"/RELOJ", "/CALCULADORA", "/EQUIPO", "/AJUSTES", "/TERMINAL", "/MIRADOR", "/REPRODUC", "/SEGURIDAD=--ventana",
		"/AJUSTES=actualizaciones" };
	unsigned i;
	const char *p;

	for (i = 0; i < sizeof vale / sizeof vale[0]; i++)
		if (!strcmp(o, vale[i]))
			return 1;
	if (strncmp(o, "/AGENDA=--pospon=", 17) && strncmp(o, "/AGENDA=--hecho=", 16))
		return 0;
	for (p = strchr(o + 9, '=') + 1; *p; p++)
		if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '-' || *p == '_' ||
		      *p == '.' || *p == '@' || *p == '='))
			return 0;
	return 1;
}

/* [arranque seguro] «Volver a activarlo» del aviso del driver desactivado:
 * no se lanza nada (no es una orden de la lista): VENTANAS se lo pide al
 * núcleo (la llamada 681, op 1; VENTANAS es uid 0) */
#define ORDEN_REACTIVA "/ARRANQUE=reactivar="
static int (*reactiva_)(const char *);

/* [h64-aviso-actualizar] la orden de las actualizaciones: solo si la manda el
 * sistema (uid 0: el vigía de ACTUALIZAR), y no se lanza tal cual: es
 * «Actualizar…» del menú Inicio (ADMIN, con cuentas) */
#define ORDEN_ACTUALIZAR "/ACTUALIZAR=--ventana"

static void lanza_orden(const aviso *a, const char *o)
{
	if (!o[0])
		return;
	if (!strncmp(o, ORDEN_REACTIVA, strlen(ORDEN_REACTIVA))) {
		if (a->uid != 0 || !reactiva_)
			di("aviso «%s»: «%s» no se lanza (solo desde el aviso del arranque seguro)", a->titulo, o);
		else if (reactiva_(o + strlen(ORDEN_REACTIVA)) >= 0)
			di("aviso «%s»: %s, activado otra vez (en el próximo arranque)", a->titulo, o + strlen(ORDEN_REACTIVA));
		else
			di("aviso «%s»: %s no se ha podido activar otra vez", a->titulo, o + strlen(ORDEN_REACTIVA));
		return;
	}
	if (!strcmp(o, ORDEN_ACTUALIZAR)) {
		if (a->uid != 0)
			di("aviso «%s»: «%s» no se lanza (solo desde un aviso del sistema)", a->titulo, o);
		else if (sistema_) {
			di("aviso «%s»: actualizar (como «Actualizar…» del menú Inicio)", a->titulo);
			sistema_();
		}
		return;
	}
	if (!vale_orden(o))
		di("aviso «%s»: «%s» no se lanza (no es una orden de las de los avisos)", a->titulo, o);
	else if (lanza_)
		lanza_(o);
}

/* [0.14] el mensaje y quién lo manda (SO_PASSCRED: su uid; -1 si no viene) */
static int recibe_de(char *m, int cabe, struct sockaddr_un *de, socklen_t *dl, long *uid)
{
	struct iovec io = { m, (size_t)cabe };
	union {
		struct cmsghdr c;
		char b[CMSG_SPACE(sizeof(struct ucred))];
	} ctl;
	struct msghdr h;
	struct cmsghdr *c;
	int n;

	memset(&h, 0, sizeof h);
	h.msg_name = de;
	h.msg_namelen = *dl;
	h.msg_iov = &io;
	h.msg_iovlen = 1;
	h.msg_control = ctl.b;
	h.msg_controllen = sizeof ctl.b;
	*uid = -1;
	n = (int)recvmsg(fd, &h, 0);
	if (n <= 0)
		return n;
	*dl = h.msg_namelen;
	for (c = CMSG_FIRSTHDR(&h); c; c = CMSG_NXTHDR(&h, c))
		if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_CREDENTIALS && c->cmsg_len >= CMSG_LEN(sizeof(struct ucred))) {
			struct ucred u;

			memcpy(&u, CMSG_DATA(c), sizeof u);
			*uid = (long)u.uid;
		}
	return n;
}

static void llega(aviso *ap);

static void recibe(void)
{
	char m[AVISOS_MAX + 1], v[400];
	aviso a;
	struct sockaddr_un de;
	socklen_t dl = sizeof de;
	int n;
	long uid;

	n = recibe_de(m, AVISOS_MAX, &de, &dl, &uid);
	if (n <= 0)
		return;
	m[n] = 0;
	/* [0.14] con alguien dentro, solo lo suyo y lo del sistema */
	if (ses_uid >= 0 && uid != ses_uid && uid != 0) {
		di("avisos: uno del uid %ld, que no es el de la sesión (%ld): fuera", uid, ses_uid);
		return;
	}
	if (!strncmp(m, "HAV1Q\n", 6)) {
		valor(m, "clave", v, sizeof v);
		if (v[0])
			di("avisos: quitados %d de la clave «%s»", quita_clave(v, uid), v);
		return;
	}
	if (strncmp(m, "HAV1\n", 5)) {
		di("avisos: un mensaje que no es de avisos (%d octetos): fuera", n);
		return;
	}
	memset(&a, 0, sizeof a);
	a.uid = uid;
	a.icono = avisa_icono_de(valor(m, "icono", v, sizeof v));
	if (a.icono < 0)
		a.icono = AV_INFO;
	copia(a.programa, valor(m, "programa", v, sizeof v), sizeof a.programa);
	copia(a.titulo, valor(m, "titulo", v, sizeof v), sizeof a.titulo);
	copia(a.texto, valor(m, "texto", v, sizeof v), sizeof a.texto);
	copia(a.boton[0], valor(m, "boton1", v, sizeof v), sizeof a.boton[0]);
	copia(a.boton[1], valor(m, "boton2", v, sizeof v), sizeof a.boton[1]);
	a.oscuro = !strcmp(valor(m, "tema", v, sizeof v), "oscuro");
	copia(a.orden[0], valor(m, "orden1", v, sizeof v), sizeof a.orden[0]);
	copia(a.orden[1], valor(m, "orden2", v, sizeof v), sizeof a.orden[1]);
	copia(a.orden[2], valor(m, "orden", v, sizeof v), sizeof a.orden[2]);
	copia(a.clave, valor(m, "clave", v, sizeof v), sizeof a.clave);
	a.fijo = !strcmp(valor(m, "fijo", v, sizeof v), "1");
	a.insiste = !strcmp(valor(m, "insiste", v, sizeof v), "1");
	a.id = (unsigned)strtoul(valor(m, "id", v, sizeof v), NULL, 10);
	if (dl > offsetof(struct sockaddr_un, sun_path) && dl <= sizeof de) {
		a.de = de;
		a.de_l = dl;
	}
	a.sesion = a.uid == 0 && !strcmp(valor(m, "sesion", v, sizeof v), "1");
	if (!a.titulo[0])
		copia(a.titulo, a.programa[0] ? a.programa : "Aviso", sizeof a.titulo);
	if (!a.programa[0])
		copia(a.programa, "Hispa-64", sizeof a.programa);
	a.cuando = time(NULL);
	/* [h64-aviso-actualizar] con la pantalla de entrada (-2), el del sistema
	 * con «sesion=1», guardado hasta que entre alguien (el de la misma clave,
	 * sustituido) */
	if (ses_uid == -2 && a.sesion) {
		int e;

		for (e = 0; e < n_espera; e++)
			if (a.clave[0] && !strcmp(espera_[e].clave, a.clave))
				break;
		if (e == n_espera) {
			if (n_espera == N_ESPERAN) {
				memmove(&espera_[0], &espera_[1], sizeof espera_[0] * (N_ESPERAN - 1));
				n_espera--;
			}
			e = n_espera++;
		}
		espera_[e] = a;
		espera_[e].de_l = 0;	/* (sin respuesta: quien avisó no espera tanto) */
		espera_[e].id = 0;
		di("aviso de «%s» (%s): «%s» — espera a que entre alguien", a.programa, avisa_iconos[a.icono], a.titulo);
		return;
	}
	llega(&a);
}

/* un aviso que llega (o que esperaba a la sesión): a la lista y, si se
 * puede, a un globo */
static void llega(aviso *ap)
{
	aviso a = *ap;
	int k, g;
	struct tm t;

	localtime_r(&a.cuando, &t);
	/* (otro día: la lista empieza de nuevo) */
	if (dia_de_hoy != t.tm_yday) {
		if (dia_de_hoy >= 0 && !lista_abierta)
			n_hist = 0;
		dia_de_hoy = t.tm_yday;
	}
	/* [0.14] el de la misma clave, sustituido */
	if (a.clave[0])
		quita_clave(a.clave, a.uid);
	k = apunta(&a);
	di("aviso de «%s» (%s): «%s»%s%s%s%s", a.programa, avisa_iconos[a.icono], a.titulo, a.texto[0] ? " — " : "", a.texto,
	   a.fijo ? " (fijo)" : "", no_molestar && !a.fijo ? " (no molestar: sin globo)" : "");
	if ((no_molestar && !a.fijo) || lista_abierta) {
		if (a.boton[0][0] && no_molestar)
			contesta(&hist[k], 0);
		dana_campana();
		if (lista_abierta) {
			hist[k].visto = 1;
			dana_lista();
		}
		return;
	}
	/* el globo: abajo del todo (los de antes suben); si no caben, se va el
	 * más viejo que no sea fijo (o el más viejo) */
	if (globo[N_GLOBOS - 1].k >= 0) {
		for (g = N_GLOBOS - 1; g >= 0 && hist[globo[g].k].fijo; g--)
			;
		quita_globo(g >= 0 ? g : N_GLOBOS - 1, 0);
	}
	for (g = N_GLOBOS - 1; g > 0; g--)
		globo[g] = globo[g - 1];
	globo[0].k = k;
	globo[0].hasta = a.fijo ? 0 : ms_ahora() + (a.boton[0][0] ? 20000 : 7000);
	globo[0].sonado = 1;
	globo[0].prox = ms_ahora() + 5000;
	if (suena_)
		suena_("AVISO.WAV");
	dana_globos();
	dana_campana();
}

/* [arranque seguro] el aviso del driver desactivado (lo hace VENTANAS al
 * empezar, con lo que dice el núcleo): fijo, del sistema; con la pantalla
 * de entrada, espera a que entre alguien */
void avisos_arranque(const char *driver, const char *que_es, int varios, int (*reactiva)(const char *))
{
	aviso a;

	reactiva_ = reactiva;
	memset(&a, 0, sizeof a);
	a.uid = 0;
	a.icono = AV_AVISO;
	copia(a.programa, "Arranque seguro", sizeof a.programa);
	snprintf(a.titulo, sizeof a.titulo, "%s (%s) se ha desactivado", driver, que_es);
	snprintf(a.texto, sizeof a.texto, "El equipo no llegó a arrancar dos veces seguidas mientras se cargaba.%s Si ya está arreglado, vuelva a activarlo (o en la consola: ADMIN ARRANQUE REACTIVAR %s).",
		 varios ? " Se estaban cargando otros a la vez: puede que no sea este." : "", driver);
	copia(a.boton[0], "Volver a activarlo", sizeof a.boton[0]);
	copia(a.boton[1], "Aceptar", sizeof a.boton[1]);
	snprintf(a.orden[0], sizeof a.orden[0], "%s%s", ORDEN_REACTIVA, driver);
	snprintf(a.clave, sizeof a.clave, "arranque-seguro");
	a.fijo = 1;
	a.sesion = 1;
	a.cuando = time(NULL);
	if (ses_uid == -2) {
		if (n_espera < N_ESPERAN)
			espera_[n_espera++] = a;
		di("aviso de «%s» (%s): «%s» — espera a que entre alguien", a.programa, avisa_iconos[a.icono], a.titulo);
		return;
	}
	llega(&a);
}

/* [0.14] entra alguien (uid) o sale (-1): la lista, de cero */
void avisos_sesion(long uid)
{
	int g;

	for (g = 0; g < N_GLOBOS; g++)
		if (globo[g].k >= 0)
			quita_globo(g, 0), g--;
	n_hist = 0;
	ses_uid = uid;
	if (lista_abierta)
		lista_abierta = 0;
	di("avisos: la sesión del uid %ld (la lista, de cero)", uid);
	dana_lista();
	dana_campana();
	/* [h64-aviso-actualizar] los del sistema que esperaban, ahora */
	if (uid >= 0) {
		int e, n = n_espera;

		n_espera = 0;
		for (e = 0; e < n; e++) {
			di("avisos: «%s», que esperaba a que entrase alguien, ahora", espera_[e].titulo);
			llega(&espera_[e]);
		}
	}
}

/* [h64-aviso-actualizar] lo que hace «Actualizar…» del menú Inicio */
void avisos_sistema(void (*sistema)(void))
{
	sistema_ = sistema;
}

void avisos_mira(void)
{
	int g, vueltas = 0;
	long t = ms_ahora();

	if (fd < 0)
		return;
	while (vueltas++ < 16) {
		char x;

		if (recv(fd, &x, 1, MSG_PEEK | MSG_DONTWAIT) < 0)
			break;
		recibe();
	}
	for (g = N_GLOBOS - 1; g >= 0; g--)
		if (globo[g].k >= 0 && globo[g].hasta && t >= globo[g].hasta) {
			di("aviso «%s»: se va solo", hist[globo[g].k].titulo);
			quita_globo(g, 0);
		} else if (globo[g].k >= 0 && hist[globo[g].k].insiste && globo[g].sonado < 12 && t >= globo[g].prox) {
			/* [0.14] (las alarmas) el sonido otra vez */
			globo[g].sonado++;
			globo[g].prox = t + 5000;
			if (suena_ && !no_molestar)
				suena_("AVISO.WAV");
		}
}

int avisos_hoy(void)
{
	return n_hist;
}

/* ================================================================ el dibujo */
/* los iconos: de una tinta, en un cuadrado de lado t, cada uno con su forma */
static void icono(lienzo *l, int ic, int x, int y, int t, u32 c, u32 fondo)
{
	int cx = x + t / 2, cy = y + t / 2, r = t / 2 - 1, g = t >= 28 ? 40 : 28;
	int xy[16];

	switch (ic) {
	case AV_HECHO:		/* el círculo con el visto bueno */
		lz_circulo(l, cx * 16, cy * 16, r * 16, c);
		lz_linea(l, (cx - r / 2) * 16, cy * 16, (cx - r / 8) * 16, (cy + r * 2 / 5) * 16, g + 12, fondo);
		lz_linea(l, (cx - r / 8) * 16, (cy + r * 2 / 5) * 16, (cx + r / 2) * 16, (cy - r * 2 / 5) * 16, g + 12, fondo);
		break;
	case AV_AVISO:		/* el triángulo con «!» */
		xy[0] = cx * 16, xy[1] = (y + 1) * 16;
		xy[2] = (x + t) * 16, xy[3] = (y + t - 2) * 16;
		xy[4] = x * 16, xy[5] = (y + t - 2) * 16;
		lz_poligono(l, xy, 3, c);
		lz_rect(l, cx - 1, y + t / 3, 3, t / 3, fondo);
		lz_rect(l, cx - 1, y + t * 3 / 4 - 1, 3, 3, fondo);
		break;
	case AV_ERROR: {	/* el octógono con la «×» */
		int k, a = r * 41 / 100;
		int px[8] = { -a, a, r, r, a, -a, -r, -r }, py[8] = { -r, -r, -a, a, r, r, a, -a };

		for (k = 0; k < 8; k++)
			xy[k * 2] = (cx + px[k]) * 16, xy[k * 2 + 1] = (cy + py[k]) * 16;
		lz_poligono(l, xy, 8, c);
		lz_linea(l, (cx - r / 3) * 16, (cy - r / 3) * 16, (cx + r / 3) * 16, (cy + r / 3) * 16, g + 12, fondo);
		lz_linea(l, (cx - r / 3) * 16, (cy + r / 3) * 16, (cx + r / 3) * 16, (cy - r / 3) * 16, g + 12, fondo);
		break;
	}
	case AV_CORREO:		/* el sobre */
		lz_marco_grueso(l, x + 1, y + t / 5, t - 2, t * 3 / 5, 2, c);
		lz_linea(l, (x + 2) * 16, (y + t / 5 + 1) * 16, cx * 16, (cy + 1) * 16, g, c);
		lz_linea(l, cx * 16, (cy + 1) * 16, (x + t - 2) * 16, (y + t / 5 + 1) * 16, g, c);
		break;
	case AV_CALENDARIO: {	/* la hoja con las anillas y la cuadrícula */
		int k;

		lz_marco_grueso(l, x + 2, y + 4, t - 4, t - 6, 2, c);
		lz_rect(l, x + 2, y + 4, t - 4, t / 4, c);
		lz_rect(l, x + t / 3, y + 1, 2, 5, c);
		lz_rect(l, x + t * 2 / 3 - 1, y + 1, 2, 5, c);
		for (k = 0; k < 6; k++)
			lz_rect(l, x + 6 + (k % 3) * (t - 12) / 3 + 1, y + t / 4 + 8 + (k / 3) * (t / 4), 3, 3, c);
		break;
	}
	case AV_DESCARGA:	/* la flecha a la bandeja */
		lz_rect(l, cx - 1, y + 2, 3, t / 2, c);
		xy[0] = (cx - t / 4) * 16, xy[1] = (y + t / 2) * 16;
		xy[2] = (cx + t / 4 + 1) * 16, xy[3] = xy[1];
		xy[4] = (cx + 1) * 16 - 8, xy[5] = (y + t * 3 / 4) * 16;
		lz_poligono(l, xy, 3, c);
		lz_rect(l, x + 2, y + t - 4, t - 4, 3, c);
		lz_rect(l, x + 2, y + t * 2 / 3, 3, t / 3 - 2, c);
		lz_rect(l, x + t - 5, y + t * 2 / 3, 3, t / 3 - 2, c);
		break;
	case AV_CAPTURA: {	/* las cuatro esquinas de un recorte, con el punto de la cámara */
		int e = t / 3;

		lz_rect(l, x + 1, y + 1, e, 3, c), lz_rect(l, x + 1, y + 1, 3, e, c);
		lz_rect(l, x + t - 1 - e, y + 1, e, 3, c), lz_rect(l, x + t - 4, y + 1, 3, e, c);
		lz_rect(l, x + 1, y + t - 4, e, 3, c), lz_rect(l, x + 1, y + t - 1 - e, 3, e, c);
		lz_rect(l, x + t - 1 - e, y + t - 4, e, 3, c), lz_rect(l, x + t - 4, y + t - 1 - e, 3, e, c);
		lz_circulo(l, cx * 16, cy * 16, (t / 6) * 16, c);
		break;
	}
	case AV_BATERIA:	/* la pila */
		lz_marco_grueso(l, x + 1, y + t / 4, t - 6, t / 2, 2, c);
		lz_rect(l, x + t - 5, cy - t / 8, 3, t / 4, c);
		lz_rect(l, x + 4, y + t / 4 + 3, (t - 12) / 3, t / 2 - 6, c);
		break;
	case AV_RELOJ:		/* la esfera con las agujas */
		lz_circulo(l, cx * 16, cy * 16, r * 16, c);
		lz_circulo(l, cx * 16, cy * 16, (r - 3) * 16, fondo);
		lz_linea(l, cx * 16, cy * 16, cx * 16, (cy - r * 2 / 3) * 16, g, c);
		lz_linea(l, cx * 16, cy * 16, (cx + r / 2) * 16, cy * 16, g, c);
		break;
	case AV_ESCUDO:		/* el escudo */
		xy[0] = cx * 16, xy[1] = (y + 1) * 16;
		xy[2] = (x + t - 2) * 16, xy[3] = (y + t / 5) * 16;
		xy[4] = (x + t - 3) * 16, xy[5] = (y + t * 3 / 5) * 16;
		xy[6] = cx * 16, xy[7] = (y + t - 1) * 16;
		xy[8] = (x + 3) * 16, xy[9] = (y + t * 3 / 5) * 16;
		xy[10] = (x + 2) * 16, xy[11] = (y + t / 5) * 16;
		lz_poligono(l, xy, 6, c);
		break;
	default:		/* AV_INFO: el círculo con la «i» */
		lz_circulo(l, cx * 16, cy * 16, r * 16, c);
		lz_rect(l, cx - 1, cy - r / 6, 3, r * 2 / 3, fondo);
		lz_rect(l, cx - 1, cy - r / 2 - 1, 3, 3, fondo);
		break;
	}
}

/* parte el texto en renglones de «an» puntos (hasta max); cuántos */
static int renglones(const char *t, int an, int max, char d[][160])
{
	int n = 0;

	while (*t && n < max) {
		int i = 0, corte = -1, k = 0;
		char r[160];

		while (t[i] && t[i] != '\n' && i < 150) {
			int m = 1;

			while (t[i + m] && ((u8)t[i + m] & 0xC0) == 0x80)
				m++;
			memcpy(r, t, (size_t)(i + m));
			r[i + m] = 0;
			if (lz_ui_ancho(r) > an)
				break;
			if (t[i] == ' ')
				corte = i;
			i += m;
		}
		if (t[i] && t[i] != '\n' && corte > 0)
			i = corte;
		k = i;
		memcpy(d[n], t, (size_t)k);
		d[n][k] = 0;
		/* (el último, si no cabe todo: con «…») */
		if (n == max - 1 && t[i] && t[i] != '\n' && t[i + 1]) {
			while (k > 0 && lz_ui_ancho(d[n]) + lz_ui_ancho("…") > an) {
				do
					k--;
				while (k > 0 && ((u8)d[n][k] & 0xC0) == 0x80);
				d[n][k] = 0;
			}
			strcat(d[n], "…");
		}
		n++;
		t += i;
		while (*t == ' ' || *t == '\n')
			t++;
	}
	return n;
}

static void hora_de(const aviso *a, char *d, int cabe)
{
	struct tm t;
	long s = (long)(time(NULL) - a->cuando);

	if (s < 60)
		copia(d, "ahora", (u32)cabe);
	else if (s < 3600)
		fmt(d, (u32)cabe, "hace %ld min", s / 60);
	else {
		localtime_r(&a->cuando, &t);
		fmt(d, (u32)cabe, "a las %02d:%02d", t.tm_hour, t.tm_min);
	}
}

/* lo alto de un globo */
static int alto_globo(const aviso *a)
{
	char r[3][160];
	int n = a->texto[0] ? renglones(a->texto, GLOBO_AN - 76, 3, r) : 0;

	return 14 + 18 + 22 + n * 19 + (a->boton[0][0] ? 42 : 0) + 12;
}

static int boton_an(const char *t)
{
	return lz_ui_ancho(t) + 28;
}

/* un globo en (x, y); «pinta» 0: solo mide los botones (en bx, by) */
static void pinta_globo(lienzo *l, const aviso *a, int x, int y, int al)
{
	const colores *c = col(a);
	char r[3][160], h[40], cab[100];
	int n, k, ty;

	/* (la sombra, el fondo y el borde: se distingue del fondo por el borde) */
	lz_rect_a(l, x + 3, y + 4, GLOBO_AN, al, 0x000000, 60);
	lz_redondeado(l, x, y, GLOBO_AN, al, 10, c->fondo);
	lz_marco_redondeado(l, x, y, GLOBO_AN, al, 10, c->raya);
	icono(l, a->icono, x + 16, y + 18, 34, a->icono == AV_ERROR ? c->error : c->acento, c->fondo);
	/* el programa y la hora, en pequeño */
	hora_de(a, h, sizeof h);
	fmt(cab, sizeof cab, "%s · %s", a->programa, h);
	ty = y + 14 + lz_ui_base() - 2;
	lz_ui(l, x + 62, ty, cab, c->gris);
	/* la × */
	lz_linea(l, (x + GLOBO_AN - 24) * 16, (y + 12) * 16, (x + GLOBO_AN - 14) * 16, (y + 22) * 16, 28, c->tinta);
	lz_linea(l, (x + GLOBO_AN - 24) * 16, (y + 22) * 16, (x + GLOBO_AN - 14) * 16, (y + 12) * 16, 28, c->tinta);
	/* el título y el texto */
	{
		lienzo q = *l;

		if (q.rx1 > x + GLOBO_AN - 30)
			q.rx1 = x + GLOBO_AN - 30;
		ty += 22;
		lz_ui_negrita(&q, x + 62, ty, a->titulo, c->tinta);
	}
	n = a->texto[0] ? renglones(a->texto, GLOBO_AN - 76, 3, r) : 0;
	for (k = 0; k < n; k++) {
		ty += 19;
		lz_ui(l, x + 62, ty, r[k], c->tinta);
	}
	/* los botones (de derecha a izquierda: el primero, el principal, relleno) */
	if (a->boton[0][0]) {
		int bx = x + GLOBO_AN - 14, by = y + al - 12 - 30, b;

		for (b = 0; b < 2; b++) {
			int w;

			if (!a->boton[b][0])
				continue;
			w = boton_an(a->boton[b]);
			bx -= w;
			if (b == 0) {
				lz_redondeado(l, bx, by, w, 30, 6, c->acento);
				lz_ui_negrita(l, bx + 14, by + 15 + lz_ui_base() / 2 - 2, a->boton[b], c->sobre_acento);
			} else {
				lz_marco_redondeado(l, bx, by, w, 30, 6, c->raya);
				lz_ui(l, bx + 14, by + 15 + lz_ui_base() / 2 - 2, a->boton[b], c->tinta);
			}
			bx -= 8;
		}
	}
}

/* el botón del globo en (px, py): 1, 2 o 0 */
static int boton_en(const aviso *a, int x, int y, int al, int px, int py)
{
	int bx = x + GLOBO_AN - 14, by = y + al - 12 - 30, b;

	if (!a->boton[0][0] || py < by || py >= by + 30)
		return 0;
	for (b = 0; b < 2; b++) {
		int w;

		if (!a->boton[b][0])
			continue;
		w = boton_an(a->boton[b]);
		bx -= w;
		if (px >= bx && px < bx + w)
			return b + 1;
		bx -= 8;
	}
	return 0;
}

static void coloca_globos(void)
{
	int g, y = AL - BARRA - 12;

	for (g = 0; g < N_GLOBOS; g++) {
		if (globo[g].k < 0)
			continue;
		globo[g].al = alto_globo(&hist[globo[g].k]);
		y -= globo[g].al;
		globo[g].y = y;
		y -= 10;
	}
}

/* ---- la lista de hoy ---- */
static int lista_al(void)
{
	int n = n_hist ? n_hist : 1, al = 58 + n * FILA_LISTA + 12, max = AL - BARRA - 20;

	return al > max ? max : al;
}

static void lista_xy(int *x, int *y)
{
	*x = AN - LISTA_AN - 8;
	*y = AL - BARRA - 8 - lista_al();
}

static const colores *col_lista(void)
{
	return n_hist ? col(&hist[n_hist - 1]) : &C_CLARO;
}

static void pinta_lista(lienzo *l)
{
	const colores *c = col_lista();
	int x, y, al = lista_al(), k, fy;
	char t[80];

	lista_xy(&x, &y);
	lz_rect_a(l, x + 3, y + 4, LISTA_AN, al, 0x000000, 60);
	lz_redondeado(l, x, y, LISTA_AN, al, 10, c->fondo);
	lz_marco_redondeado(l, x, y, LISTA_AN, al, 10, c->raya);
	lz_ui_negrita(l, x + 16, y + 26, "Avisos de hoy", c->tinta);
	/* «No molestar», con su casilla (marcada: el visto bueno dentro) */
	{
		int cx = x + LISTA_AN - 16 - lz_ui_ancho("No molestar") - 26;

		lz_rect(l, cx, y + 12, 18, 18, c->fondo);
		lz_marco_grueso(l, cx, y + 12, 18, 18, 2, c->tinta);
		if (no_molestar) {
			lz_linea(l, (cx + 4) * 16, (y + 21) * 16, (cx + 8) * 16, (y + 25) * 16, 40, c->tinta);
			lz_linea(l, (cx + 8) * 16, (y + 25) * 16, (cx + 15) * 16, (y + 15) * 16, 40, c->tinta);
		}
		lz_ui(l, cx + 26, y + 26, "No molestar", c->tinta);
	}
	/* «Borrar todos» */
	if (n_hist) {
		int bw = lz_ui_ancho("Borrar todos") + 20;

		lz_marco_redondeado(l, x + 16 + lz_ui_ancho_negrita("Avisos de hoy") + 14, y + 9, bw, 26, 6, c->raya);
		lz_ui(l, x + 16 + lz_ui_ancho_negrita("Avisos de hoy") + 24, y + 26, "Borrar todos", c->tinta);
	}
	lz_raya_h(l, x + 8, y + 46, LISTA_AN - 16, c->raya);
	fy = y + 54;
	if (!n_hist)
		lz_ui(l, x + 16, fy + 24, "No hay avisos hoy.", c->gris);
	for (k = n_hist - 1; k >= 0 && fy + FILA_LISTA <= y + al; k--, fy += FILA_LISTA) {
		const aviso *a = &hist[k];
		char r[1][160], h[40];
		lienzo q = *l;

		icono(l, a->icono, x + 16, fy + 10, 28, a->icono == AV_ERROR ? c->error : c->acento, c->fondo);
		hora_de(a, h, sizeof h);
		fmt(t, sizeof t, "%s · %s", a->programa, h);
		if (q.rx1 > x + LISTA_AN - 12)
			q.rx1 = x + LISTA_AN - 12;
		lz_ui(&q, x + 56, fy + 4 + lz_ui_base(), t, c->gris);
		lz_ui_negrita(&q, x + 56, fy + 24 + lz_ui_base(), a->titulo, c->tinta);
		if (a->texto[0] && renglones(a->texto, LISTA_AN - 72, 1, r))
			lz_ui(&q, x + 56, fy + 43 + lz_ui_base(), r[0], c->tinta);
		if (k)
			lz_raya_h(l, x + 56, fy + FILA_LISTA - 2, LISTA_AN - 72, c->raya);
	}
}

void avisos_pinta(lienzo *l)
{
	int g;

	if (lista_abierta) {
		pinta_lista(l);
		return;
	}
	coloca_globos();
	for (g = N_GLOBOS - 1; g >= 0; g--)
		if (globo[g].k >= 0)
			pinta_globo(l, &hist[globo[g].k], AN - GLOBO_AN - 12, globo[g].y, globo[g].al);
}

/* la campana: blanca (la barra es oscura), con las cifras de los que no se
 * han visto en un círculo; con «No molestar», tachada */
int avisos_barra(lienzo *l, int x1, int y)
{
	int sin_ver = 0, k, t = 18, x, cy = y + BARRA / 2;
	int xy[14];
	char n[8];

	for (k = 0; k < n_hist; k++)
		sin_ver += !hist[k].visto;
	x = x1 - 8 - t - (sin_ver ? 14 : 0);
	if (camp_x0 != x - 4)		/* (dónde está: lo usan las pruebas) */
		di("avisos: la campana en x=%d y=%d", x + t / 2, cy);
	camp_x0 = x - 4;
	camp_x1 = x1 - 4;
	if (lista_abierta)
		lz_redondeado(l, camp_x0, y + 4, camp_x1 - camp_x0, BARRA - 8, 5, 0x46586B);
	/* el cuerpo de la campana */
	xy[0] = (x + t / 2) * 16, xy[1] = (cy - t / 2 + 1) * 16;
	xy[2] = (x + t / 2 + 5) * 16, xy[3] = (cy - t / 2 + 4) * 16;
	xy[4] = (x + t - 3) * 16, xy[5] = (cy + 3) * 16;
	xy[6] = (x + t) * 16, xy[7] = (cy + 5) * 16;
	xy[8] = x * 16, xy[9] = (cy + 5) * 16;
	xy[10] = (x + 3) * 16, xy[11] = (cy + 3) * 16;
	xy[12] = (x + t / 2 - 5) * 16, xy[13] = (cy - t / 2 + 4) * 16;
	lz_poligono(l, xy, 7, 0xFFFFFF);
	lz_circulo(l, (x + t / 2) * 16, (cy + 7) * 16, 2 * 16 + 8, 0xFFFFFF);
	if (no_molestar)
		lz_linea(l, (x - 2) * 16, (cy - t / 2) * 16, (x + t + 2) * 16, (cy + t / 2 + 2) * 16, 40, 0xFFFFFF);
	if (sin_ver) {
		fmt(n, sizeof n, "%d", sin_ver > 99 ? 99 : sin_ver);
		lz_circulo(l, (x + t + 7) * 16, (cy - 4) * 16, 9 * 16, 0xFFFFFF);
		lz_ui_negrita(l, x + t + 7 - lz_ui_ancho_negrita(n) / 2, cy - 4 + lz_ui_base() / 2 - 1, n, 0x1E2A36);
	}
	return camp_x0 - 4;
}

static void abre_lista(int si)
{
	int k;

	lista_abierta = si;
	if (si) {
		for (k = 0; k < N_GLOBOS; k++)
			if (globo[k].k >= 0)
				quita_globo(k, 0), k--;
		for (k = 0; k < n_hist; k++)
			hist[k].visto = 1;
	}
	di("avisos: la lista de hoy, %s (%d)", si ? "abierta" : "cerrada", n_hist);
	dana_lista();
	dana_globos();
	dana_campana();
}

int avisos_pulsa(int x, int y)
{
	int g;

	/* la campana */
	if (camp_x0 >= 0 && y >= AL - BARRA && x >= camp_x0 && x < camp_x1) {
		abre_lista(!lista_abierta);
		return 1;
	}
	if (lista_abierta) {
		int lx, ly, al = lista_al();

		lista_xy(&lx, &ly);
		if (x >= lx && x < lx + LISTA_AN && y >= ly && y < ly + al) {
			int cx = lx + LISTA_AN - 16 - lz_ui_ancho("No molestar") - 26;
			int bx = lx + 16 + lz_ui_ancho_negrita("Avisos de hoy") + 14;

			if (y < ly + 40 && x >= cx - 4) {
				no_molestar = !no_molestar;
				di("avisos: no molestar, %s", no_molestar ? "sí" : "no");
				dana_lista();
				dana_campana();
			} else if (y < ly + 40 && n_hist && x >= bx && x < bx + lz_ui_ancho("Borrar todos") + 20) {
				n_hist = 0;
				di("avisos: borrados todos");
				dana_(lx - 8, 0, LISTA_AN + 16, AL - BARRA);
				dana_campana();
			} else if (y >= ly + 54) {
				/* [0.14] un clic en uno de la lista: su orden (abrir el correo, la cita...) */
				int k = n_hist - 1 - (y - ly - 54) / FILA_LISTA;

				if (k >= 0 && k < n_hist && hist[k].orden[2][0]) {
					char o[200];

					copia(o, hist[k].orden[2], sizeof o);
					di("aviso «%s»: abierto desde la lista", hist[k].titulo);
					abre_lista(0);
					lanza_orden(&hist[k], o);
				}
			}
			return 1;
		}
		abre_lista(0);
		return 0;
	}
	coloca_globos();
	for (g = 0; g < N_GLOBOS; g++) {
		int gx = AN - GLOBO_AN - 12, b, equis;
		aviso *a;
		char o[200];

		if (globo[g].k < 0 || x < gx || x >= gx + GLOBO_AN || y < globo[g].y || y >= globo[g].y + globo[g].al)
			continue;
		a = &hist[globo[g].k];
		a->visto = 1;
		b = boton_en(a, gx, globo[g].y, globo[g].al, x, y);
		/* [0.14] la «×» lo quita sin más; un clic en él, su orden (si la tiene) */
		equis = !b && x >= gx + GLOBO_AN - 34 && y < globo[g].y + 34;
		copia(o, b ? a->orden[b - 1] : equis ? "" : a->orden[2], sizeof o);
		di("aviso «%s»: %s", a->titulo, b ? a->boton[b - 1] : equis ? "quitado con la ×" : "quitado con un clic");
		quita_globo(g, b);
		lanza_orden(a, o);
		dana_campana();
		return 1;
	}
	return 0;
}

int avisos_boton_xy(int g, int b, int *px, int *py)
{
	int bx, k;
	const aviso *a;

	coloca_globos();
	if (g < 0 || g >= N_GLOBOS || globo[g].k < 0 || b < 1 || b > 2)
		return 0;
	a = &hist[globo[g].k];
	bx = AN - GLOBO_AN - 12 + GLOBO_AN - 14;
	for (k = 0; k < b; k++) {
		if (!a->boton[k][0])
			return 0;
		bx -= boton_an(a->boton[k]);
		if (k < b - 1)
			bx -= 8;
	}
	*px = bx + 4;
	*py = globo[g].y + globo[g].al - 12 - 15;
	return 1;
}

int avisos_esc(void)
{
	if (!lista_abierta)
		return 0;
	abre_lista(0);
	return 1;
}
