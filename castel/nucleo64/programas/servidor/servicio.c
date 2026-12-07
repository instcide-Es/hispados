/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/servicio.c - Hispa-Servidor, fase 0: el gestor
 * de servicios (docs/64/SERVIDOR.md). Un solo programa:
 *
 *   SERVICIO --gestor [--recupera] [--eco]   el gestor (lo arranca el núcleo
 *                                    con «servidor» en su línea, como uid 0;
 *                                    --eco, con «servicios=eco»: lo que dicen
 *                                    los servicios, también por la consola)
 *   SERVICIO [estado [NOMBRE]]       cómo están (cualquiera)
 *   SERVICIO arranca|para|reinicia NOMBRE        (administrador)
 *   SERVICIO activa|desactiva NOMBRE             (administrador: al encender
 *                                    sí o no, y ya)
 *   SERVICIO registro NOMBRE [LÍNEAS]            (administrador)
 *   SERVICIO lee                     vuelve a leer los archivos (administrador)
 *   SERVICIO apagar | reiniciar-equipo   (administrador) el equipo entero:
 *                                    los servicios se paran en orden
 *   SERVICIO --comprueba ARCHIVO     mira un archivo de servicio sin el gestor
 *
 * Los servicios: los de serie (aquí dentro: cortafuegos, hora y sshd), los de
 * /sistema/servicios/NOMBRE.servicio y los de /casa/.hispa/servicios/NOMBRE.servicio
 * (el mismo nombre sustituye al de antes). Cada uno corre con su usuario, en
 * su grupo de procesos, con la salida al registro (con la hora delante, y
 * rotado); si cae, se vuelve a arrancar con una espera que se dobla; arrancan
 * en el orden de sus dependencias y se paran al revés.
 *
 * Para las pruebas en el anfitrión (Linux), todo se puede cambiar de sitio:
 *   HISPA_SERV_DIRS=a:b     las carpetas de los archivos de servicio
 *   HISPA_SERV_ESTADO=dir   activos.txt, usuarios.txt y servicios.pids
 *   HISPA_SERV_REGISTRO=dir los registros
 *   HISPA_SERV_CONTROL=ruta el socket de control
 *   HISPA_SERV_PUBLICO=ruta el de mirar («@nombre»: un nombre abstracto; vacío: ninguno)
 *   HISPA_PROGS=dir         dónde están los programas (si no, «/»)
 *   HISPA_CASA=dir          la casa (para la base de usuarios)
 *   HISPA_SERV_SIN_SERIE=1  sin los servicios de serie
 *   HISPA_SERV_CARPETAS=dir las carpetas propias de los servicios
 *
 * [fase 1] Cada servicio que no es de root tiene su carpeta propia
 * (/casa/.servicios/NOMBRE; sin casa, /tmp/.hispa-servicios/carpetas/NOMBRE):
 * la crea el gestor y le dice al núcleo que es de su uid (la llamada 640, op
 * 4): 0700, solo suya; es su HOME, su TMPDIR (…/tmp) y donde corre (salvo
 * carpeta=). Un uid de servicio solo escribe ahí (y en /dev). Y sus límites
 * (limite_memoria=, limite_archivos=, limite_procesos=), con setrlimit antes
 * de bajar de usuario. Todos los registros juntos, como mucho
 * registros_max_mb= (de /casa/.hispa/servicios/servicios.txt; 64 MB): si se
 * pasa, se borran los rotados más viejos.
 *
 * (auditoría 07/12/2026, M5 y B1-B8) El de mirar ya no está en /tmp (ahí
 * cualquier cuenta lo quitaba): es un nombre abstracto,
 * «\0hispa-servicios-estado» (no está en ninguna carpeta: nadie lo puede
 * quitar ni cambiar; quien conecta comprueba que contesta uid 0). Los huecos
 * de los clientes: 16, y 4 solo para el de control (el de mirar, como mucho
 * 12; 3 por uid; 1 s para mandar la orden): llenar el de mirar no deja al
 * administrador sin gestor. «estado NOMBRE» por el de mirar, sin la orden ni
 * el archivo. Las carpetas propias se apuntan con su uid
 * (servicios/carpetas.txt): si el mismo nombre vuelve con otro usuario, la de
 * antes se aparta (servicios/viejas/NOMBRE.UID.FECHA, solo root) y se empieza
 * de cero; la de un servicio quitado sigue siendo de su uid (no se queda a la
 * vista de todos). --recupera no mata lo de los servicios con «matar=proceso»
 * (las sesiones de SSH): solo su proceso principal.
 */
#define _GNU_SOURCE
#include <sys/resource.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>

#define MAX_SERV 48
#define MAX_NEC 8
#define MAX_ENT 8
#define MAX_CLI 16
#define CLI_SOLO_CONTROL 4	/* (M5) huecos que el de mirar no puede ocupar */
#define CLI_POR_UID 3		/* (M5) en el de mirar, a la vez por uid */
#define MAX_REIN 64		/* (B2) los arranques que se recuerdan: intentos= cuenta hasta 63 */
#define PUBLICO_ABSTRACTO "@hispa-servicios-estado"
#define LINEA_MAX 1000
#define SEG 1000000000LL

enum { T_CONTINUO, T_UNA_VEZ };
enum { R_SI_FALLA, R_SIEMPRE, R_NUNCA };
enum { E_PARADO, E_ESPERANDO, E_EN_MARCHA, E_PARANDO, E_HECHO, E_FALLIDO, E_ACABADO };
static const char *nombre_estado[] = { "parado", "esperando", "en marcha", "parando", "hecho", "FALLIDO", "acabado" };

struct serv {
	/* la definición */
	char nombre[32], desc[160], orden[512], usuario[32], carpeta[200], origen[300];
	char nec[MAX_NEC][32];
	int n_nec;
	char ent[MAX_ENT][200];
	int n_ent;
	int tipo, reinicio, espera, espera_max, intentos, parada, registro_kb, arranque, matar_grupo;
	int carpeta_puesta;		/* [fase 1] carpeta= (si no, la propia) */
	int lim_mem, lim_arch, lim_proc;	/* [fase 1] MB, archivos, procesos (0: sin) */
	int de_serie;
	/* el estado */
	int estado, quiere, quitado, cambiado, visto;
	pid_t pid;
	int fd;			/* su salida (la tubería) */
	char resto[LINEA_MAX + 1];
	int n_resto;
	int64_t desde, prox, hasta, fin;
	int matado;
	int seguidos;		/* reinicios seguidos (la espera se dobla) */
	int64_t reinicios[MAX_REIN];
	int n_rein;
	int veces;		/* cuántas veces ha arrancado */
	int codigo;		/* el último: código (0-255) o 128+señal; -1 aún nada */
	char motivo[160];
	int log_fd;
	long log_tam;
};

static struct serv S[MAX_SERV];
static int n_serv;
static int apagando, recupera, eco;
static int fd_senal[2] = { -1, -1 };
static char dir_estado[300], dir_reg[300], ruta_ctl[300], ruta_pub[300], casa[200] = "/casa";
static int con_marcas;		/* el núcleo sabe de marcas de servicio (la llamada 640) */

/* ---- las marcas de servicio del núcleo (Hispa-64: la llamada 640) ---- */
static long marca(long op, long a, long b)
{
	return syscall(640, op, a, b);
}

/* la señal sig a todo el servicio s: con marcas, a todos los suyos (también
 * los que se han escapado de su grupo); si no, a su grupo de procesos */
static void senal_a(const struct serv *s, int sig, int todo);
static int log_gestor = -1;
static long log_gestor_tam;

/* ---- utilidades ---- */
static int64_t ahora(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (int64_t)t.tv_sec * SEG + t.tv_nsec;
}

static void copia(char *d, const char *o, size_t cabe)
{
	size_t n = strlen(o);
	if (n >= cabe)
		n = cabe - 1;
	memcpy(d, o, n);
	d[n] = 0;
}

static char *recorta(char *t)
{
	char *f;
	while (*t == ' ' || *t == '\t')
		t++;
	f = t + strlen(t);
	while (f > t && (f[-1] == ' ' || f[-1] == '\t' || f[-1] == '\r' || f[-1] == '\n'))
		*--f = 0;
	return t;
}

static int nombre_valido(const char *n)
{
	int i;
	if (!n[0] || strlen(n) > 30)
		return 0;
	for (i = 0; n[i]; i++)
		if (!(islower((unsigned char)n[i]) || isdigit((unsigned char)n[i]) || n[i] == '-' || n[i] == '_'))
			return 0;
	return islower((unsigned char)n[0]) || isdigit((unsigned char)n[0]);
}

static void sello(char *t, size_t cabe)
{
	struct timespec r;
	struct tm tm;
	clock_gettime(CLOCK_REALTIME, &r);
	localtime_r(&r.tv_sec, &tm);
	strftime(t, cabe, "%Y-%m-%d %H:%M:%S", &tm);
}

static int crea_dir(const char *d)
{
	struct stat s;
	char t[300], *p;
	copia(t, d, sizeof t);
	for (p = t + 1; *p; p++)
		if (*p == '/') {
			*p = 0;
			mkdir(t, 0700);
			*p = '/';
		}
	mkdir(t, 0700);
	if (lstat(t, &s) < 0 || !S_ISDIR(s.st_mode))
		return -1;
	return 0;
}

/* ---- el registro ---- */
static void rota(const char *base, int *fd, long *tam)
{
	char a[360], b[360];
	int i;
	if (*fd >= 0)
		close(*fd);
	*fd = -1;
	for (i = 3; i >= 1; i--) {
		if (i == 1)
			snprintf(a, sizeof a, "%s", base);
		else
			snprintf(a, sizeof a, "%s.%d", base, i - 1);
		snprintf(b, sizeof b, "%s.%d", base, i);
		rename(a, b);
	}
	*tam = 0;
}

static void escribe_reg(const char *nombre, int *fd, long *tam, long max_kb, const char *linea, int n)
{
	char ruta[340], s[32], cab[48];
	int k;
	struct stat st;
	snprintf(ruta, sizeof ruta, "%s/%s.log", dir_reg, nombre);
	if (*fd < 0) {
		crea_dir(dir_reg);
		*fd = open(ruta, O_WRONLY | O_CREAT | O_APPEND | O_NOFOLLOW | O_CLOEXEC, 0600);
		if (*fd < 0)
			return;
		*tam = fstat(*fd, &st) == 0 ? (long)st.st_size : 0;
	}
	sello(s, sizeof s);
	k = snprintf(cab, sizeof cab, "%s ", s);
	{
		/* (una sola escritura con O_APPEND por línea: el registro es solo del gestor) */
		char t[LINEA_MAX + 64];
		int m = n > LINEA_MAX ? LINEA_MAX : n;
		memcpy(t, cab, k);
		memcpy(t + k, linea, m);
		t[k + m] = '\n';
		if (write(*fd, t, k + m + 1) > 0)
			*tam += k + m + 1;
	}
	if (*tam > max_kb * 1024L)
		rota(ruta, fd, tam);
}

static void apunta(const char *fmt, ...)
{
	char t[LINEA_MAX];
	va_list a;
	int n;
	va_start(a, fmt);
	n = vsnprintf(t, sizeof t, fmt, a);
	va_end(a);
	if (n < 0)
		return;
	if (n >= (int)sizeof t)
		n = sizeof t - 1;
	escribe_reg("servicios", &log_gestor, &log_gestor_tam, 1024, t, n);
	/* y por la consola del núcleo (lo ve el puerto serie en las pruebas) */
	fprintf(stderr, "servicios: %.*s\n", n, t);
}

/* ---- los usuarios ---- */
static const struct { const char *n; unsigned uid; } sistema[] = {
	{ "hora", 120 }, { "web", 130 }, { "datos", 140 }, { "panel", 150 }, { "nadie", 65534 },
};

/* uid de NOMBRE: root, un usuario del sistema, uno de usuarios.txt o una
 * cuenta de /casa/.hispa/usuarios; -1 si no se sabe */
static long uid_de(const char *n)
{
	char r[340], l[400];
	FILE *f;
	size_t i;
	if (!strcmp(n, "root"))
		return 0;
	for (i = 0; i < sizeof sistema / sizeof *sistema; i++)
		if (!strcmp(sistema[i].n, n))
			return sistema[i].uid;
	snprintf(r, sizeof r, "%s/usuarios.txt", dir_estado);
	f = fopen(r, "re");
	if (f) {
		while (fgets(l, sizeof l, f)) {
			char *c = strchr(l, ':');
			if (!c || l[0] == '#')
				continue;
			*c = 0;
			if (!strcmp(recorta(l), n)) {
				long u = strtol(c + 1, 0, 10);
				fclose(f);
				return u >= 100 && u <= 999 ? u : -1;
			}
		}
		fclose(f);
	}
	snprintf(r, sizeof r, "%s/.hispa/usuarios", casa);
	f = fopen(r, "re");
	if (f) {
		while (fgets(l, sizeof l, f)) {
			char *c = strchr(l, ':');
			if (!c)
				continue;
			*c = 0;
			if (!strcmp(l, n)) {
				long u = strtol(c + 1, 0, 10);
				fclose(f);
				return u >= 1000 && u < 65534 ? u : -1;
			}
		}
		fclose(f);
	}
	return -1;
}

/* ---- los archivos de servicio ---- */
static void por_omision(struct serv *s)
{
	memset(s, 0, sizeof *s);
	copia(s->usuario, "root", sizeof s->usuario);
	copia(s->carpeta, "/", sizeof s->carpeta);
	s->tipo = T_CONTINUO;
	s->reinicio = R_SI_FALLA;
	s->espera = 1;
	s->espera_max = 60;
	s->intentos = 5;
	s->parada = 10;
	s->registro_kb = 512;
	s->arranque = 1;
	s->matar_grupo = 1;
	s->pid = -1;
	s->fd = -1;
	s->log_fd = -1;
	s->codigo = -1;
}

static int num(const char *v, int min, int max, int *d)
{
	char *f;
	long x = strtol(v, &f, 10);
	if (!*v || *f || x < min || x > max)
		return -1;
	*d = (int)x;
	return 0;
}

/* una línea «clave=valor»; 0 bien, -1 con el porqué en err */
static int pon_campo(struct serv *s, const char *c, const char *v, char *err, size_t ce)
{
	if (!strcmp(c, "descripcion"))
		copia(s->desc, v, sizeof s->desc);
	else if (!strcmp(c, "orden")) {
		if (!v[0] || strlen(v) >= sizeof s->orden)
			goto mal;
		copia(s->orden, v, sizeof s->orden);
	} else if (!strcmp(c, "usuario")) {
		if (!v[0] || strlen(v) >= sizeof s->usuario)
			goto mal;
		copia(s->usuario, v, sizeof s->usuario);
	} else if (!strcmp(c, "tipo")) {
		if (!strcmp(v, "continuo"))
			s->tipo = T_CONTINUO;
		else if (!strcmp(v, "una-vez"))
			s->tipo = T_UNA_VEZ;
		else
			goto mal;
	} else if (!strcmp(c, "necesita")) {
		char t[300], *p, *q;
		copia(t, v, sizeof t);
		s->n_nec = 0;
		for (p = strtok_r(t, ", ", &q); p; p = strtok_r(0, ", ", &q)) {
			if (!nombre_valido(p) || s->n_nec >= MAX_NEC)
				goto mal;
			copia(s->nec[s->n_nec++], p, 32);
		}
	} else if (!strcmp(c, "reinicio")) {
		if (!strcmp(v, "si-falla"))
			s->reinicio = R_SI_FALLA;
		else if (!strcmp(v, "siempre"))
			s->reinicio = R_SIEMPRE;
		else if (!strcmp(v, "nunca"))
			s->reinicio = R_NUNCA;
		else
			goto mal;
	} else if (!strcmp(c, "espera")) {
		if (num(v, 1, 3600, &s->espera))
			goto mal;
	} else if (!strcmp(c, "espera_max")) {
		if (num(v, 1, 3600, &s->espera_max))
			goto mal;
	} else if (!strcmp(c, "intentos")) {
		if (num(v, 0, 1000, &s->intentos))
			goto mal;
	} else if (!strcmp(c, "parada")) {
		if (num(v, 1, 300, &s->parada))
			goto mal;
	} else if (!strcmp(c, "registro_max")) {
		if (num(v, 16, 1048576, &s->registro_kb))
			goto mal;
	} else if (!strcmp(c, "arranque")) {
		if (!strcmp(v, "si"))
			s->arranque = 1;
		else if (!strcmp(v, "no"))
			s->arranque = 0;
		else
			goto mal;
	} else if (!strcmp(c, "matar")) {
		if (!strcmp(v, "grupo"))
			s->matar_grupo = 1;
		else if (!strcmp(v, "proceso"))
			s->matar_grupo = 0;
		else
			goto mal;
	} else if (!strcmp(c, "carpeta")) {
		if (v[0] != '/' || strlen(v) >= sizeof s->carpeta)
			goto mal;
		copia(s->carpeta, v, sizeof s->carpeta);
		s->carpeta_puesta = 1;
	} else if (!strcmp(c, "limite_memoria")) {
		if (num(v, 8, 1048576, &s->lim_mem))
			goto mal;
	} else if (!strcmp(c, "limite_archivos")) {
		if (num(v, 16, 65536, &s->lim_arch))
			goto mal;
	} else if (!strcmp(c, "limite_procesos")) {
		if (num(v, 1, 4096, &s->lim_proc))
			goto mal;
	} else if (!strcmp(c, "entorno")) {
		const char *e = strchr(v, '=');
		if (!e || e == v || s->n_ent >= MAX_ENT || strlen(v) >= sizeof s->ent[0])
			goto mal;
		copia(s->ent[s->n_ent++], v, sizeof s->ent[0]);
	} else {
		snprintf(err, ce, "«%s» no es un campo que se conozca", c);
		return -1;
	}
	return 0;
mal:
	snprintf(err, ce, "«%s=%s» no vale", c, v);
	return -1;
}

/* el texto de un servicio; 0 bien, -1 con el porqué en err */
static int lee_texto(struct serv *s, const char *nombre, const char *texto, char *err, size_t ce)
{
	char l[700], e2[200];
	const char *p = texto;
	int n = 0;
	por_omision(s);
	copia(s->nombre, nombre, sizeof s->nombre);
	while (*p) {
		const char *f = strchr(p, '\n');
		size_t k = f ? (size_t)(f - p) : strlen(p);
		char *t, *ig;
		n++;
		if (k >= sizeof l) {
			snprintf(err, ce, "línea %d demasiado larga", n);
			return -1;
		}
		memcpy(l, p, k);
		l[k] = 0;
		p += k + (f ? 1 : 0);
		t = recorta(l);
		if (!t[0] || t[0] == '#')
			continue;
		ig = strchr(t, '=');
		if (!ig) {
			snprintf(err, ce, "línea %d: falta «=»", n);
			return -1;
		}
		*ig = 0;
		if (pon_campo(s, recorta(t), recorta(ig + 1), e2, sizeof e2)) {
			snprintf(err, ce, "línea %d: %s", n, e2);
			return -1;
		}
	}
	if (!s->orden[0]) {
		snprintf(err, ce, "falta «orden=»");
		return -1;
	}
	if (s->espera_max < s->espera)
		s->espera_max = s->espera;
	return 0;
}

static int lee_archivo(struct serv *s, const char *ruta, const char *nombre, char *err, size_t ce)
{
	char t[16384];
	int f = open(ruta, O_RDONLY | O_CLOEXEC | O_NOFOLLOW), n, k = 0;
	if (f < 0) {
		snprintf(err, ce, "no se abre: %s", strerror(errno));
		return -1;
	}
	while ((n = read(f, t + k, sizeof t - 1 - k)) > 0)
		k += n;
	close(f);
	if (k >= (int)sizeof t - 1) {
		snprintf(err, ce, "demasiado grande");
		return -1;
	}
	t[k] = 0;
	if (lee_texto(s, nombre, t, err, ce))
		return -1;
	copia(s->origen, ruta, sizeof s->origen);
	return 0;
}

/* los de serie */
static const struct { const char *nombre, *texto; } de_serie[] = {
	{ "cortafuegos",
	  "descripcion=El cortafuegos: lo guardado en Seguridad (en la edición servidor, por omisión, solo entra SSH)\n"
	  "orden=SEGURIDAD --cortafuegos\n"
	  "tipo=una-vez\n"
	  "reinicio=nunca\n" },
	{ "hora",
	  "descripcion=La hora por la red (SNTP), con corrección suave y el reloj CMOS al día\n"
	  "orden=HORAD --servicio\n"
	  "reinicio=siempre\n"
	  "espera=5\n"
	  "espera_max=300\n"
	  "intentos=0\n" },
	{ "sshd",
	  "descripcion=Entrar por SSH (las sesiones abiertas siguen si se para)\n"
	  "orden=SSHD --servicio\n"
	  "necesita=cortafuegos\n"
	  "reinicio=siempre\n"
	  "matar=proceso\n"
	  "intentos=10\n" },
};

static struct serv *busca(const char *n)
{
	int i;
	for (i = 0; i < n_serv; i++)
		if (!S[i].quitado && !strcmp(S[i].nombre, n))
			return &S[i];
	return 0;
}

/* activos.txt: «nombre=si|no»; -1 si no dice nada */
static int activo_guardado(const char *n)
{
	char r[340], l[200];
	FILE *f;
	int v = -1;
	snprintf(r, sizeof r, "%s/activos.txt", dir_estado);
	f = fopen(r, "re");
	if (!f)
		return -1;
	while (fgets(l, sizeof l, f)) {
		char *ig = strchr(l, '=');
		if (!ig)
			continue;
		*ig = 0;
		if (!strcmp(recorta(l), n))
			v = !strcmp(recorta(ig + 1), "si");
	}
	fclose(f);
	return v;
}

static int guarda_activo(const char *n, int si)
{
	char r[340], nue[360], l[200];
	FILE *f, *g;
	int fd;
	crea_dir(dir_estado);
	snprintf(r, sizeof r, "%s/activos.txt", dir_estado);
	snprintf(nue, sizeof nue, "%s/activos.nue", dir_estado);
	fd = open(nue, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (fd < 0)
		return -1;
	g = fdopen(fd, "w");
	if (!g) {
		close(fd);
		return -1;
	}
	f = fopen(r, "re");
	if (f) {
		while (fgets(l, sizeof l, f)) {
			char c[200], *ig;
			copia(c, l, sizeof c);
			ig = strchr(c, '=');
			if (ig) {
				*ig = 0;
				if (!strcmp(recorta(c), n))
					continue;
			}
			fputs(l, g);
		}
		fclose(f);
	}
	fprintf(g, "%s=%s\n", n, si ? "si" : "no");
	if (fflush(g) || fsync(fileno(g))) {
		fclose(g);
		return -1;
	}
	fclose(g);
	return rename(nue, r);
}

/* mete o cambia la definición d (el estado se queda) */
static void pon_def(const struct serv *d)
{
	struct serv *s = busca(d->nombre);
	if (!s) {
		int i;
		for (i = 0; i < n_serv && !(S[i].quitado && S[i].pid <= 0 && S[i].fd < 0); i++)
			;
		if (i == n_serv) {
			if (n_serv >= MAX_SERV) {
				apunta("demasiados servicios: «%s» no se mete", d->nombre);
				return;
			}
			n_serv++;
		}
		S[i] = *d;
		S[i].estado = E_PARADO;
		S[i].visto = 1;
		return;
	}
	/* (lo del estado, igual; la definición nueva vale ya para el próximo arranque) */
	{
		struct serv v = *s;
		*s = *d;
		s->estado = v.estado;
		s->quiere = v.quiere;
		s->pid = v.pid;
		s->fd = v.fd;
		memcpy(s->resto, v.resto, sizeof s->resto);
		s->n_resto = v.n_resto;
		s->desde = v.desde;
		s->prox = v.prox;
		s->hasta = v.hasta;
		s->fin = v.fin;
		s->matado = v.matado;
		s->seguidos = v.seguidos;
		memcpy(s->reinicios, v.reinicios, sizeof s->reinicios);
		s->n_rein = v.n_rein;
		s->veces = v.veces;
		s->codigo = v.codigo;
		copia(s->motivo, v.motivo, sizeof s->motivo);
		s->log_fd = v.log_fd;
		s->log_tam = v.log_tam;
		s->cambiado = v.pid > 0 && strcmp(v.orden, d->orden);
		s->visto = 1;
	}
}

/* ¿hay un ciclo de dependencias que pase por s? */
static int en_ciclo(struct serv *s, struct serv *desde, int prof)
{
	int i;
	if (prof > MAX_SERV)
		return 1;
	for (i = 0; i < s->n_nec; i++) {
		struct serv *d = busca(s->nec[i]);
		if (!d)
			continue;
		if (d == desde || en_ciclo(d, desde, prof + 1))
			return 1;
	}
	return 0;
}

static int prepara_carpeta(const struct serv *s, long uid);
static void protege_huerfanas(void);

static void lee_todos(int al_arrancar)
{
	const char *dirs_env = getenv("HISPA_SERV_DIRS");
	char dirs[700], *dd, *q;
	int i;
	struct serv d;
	char err[240];

	for (i = 0; i < n_serv; i++)
		S[i].visto = 0;
	if (!getenv("HISPA_SERV_SIN_SERIE")) {
		size_t k;
		for (k = 0; k < sizeof de_serie / sizeof *de_serie; k++) {
			if (lee_texto(&d, de_serie[k].nombre, de_serie[k].texto, err, sizeof err) == 0) {
				d.de_serie = 1;
				snprintf(d.origen, sizeof d.origen, "(de serie)");
				pon_def(&d);
			}
		}
	}
	snprintf(dirs, sizeof dirs, "%s", dirs_env && dirs_env[0] ? dirs_env : "/sistema/servicios:/casa/.hispa/servicios");
	for (dd = strtok_r(dirs, ":", &q); dd; dd = strtok_r(0, ":", &q)) {
		DIR *D = opendir(dd);
		struct dirent *e;
		if (!D)
			continue;
		while ((e = readdir(D))) {
			char n[64], r[600];
			size_t l = strlen(e->d_name);
			if (l < 10 || l - 9 >= sizeof n || strcmp(e->d_name + l - 9, ".servicio"))
				continue;
			memcpy(n, e->d_name, l - 9);
			n[l - 9] = 0;
			/* (FAT: las mayúsculas no cuentan; el nombre, en minúsculas) */
			for (i = 0; n[i]; i++)
				n[i] = tolower((unsigned char)n[i]);
			if (!nombre_valido(n)) {
				apunta("%s/%s: el nombre no vale (letras sin acentos, cifras, «-» y «_»)", dd, e->d_name);
				continue;
			}
			snprintf(r, sizeof r, "%s/%s", dd, e->d_name);
			if (lee_archivo(&d, r, n, err, sizeof err)) {
				apunta("%s: %s (no se tiene en cuenta)", r, err);
				continue;
			}
			pon_def(&d);
		}
		closedir(D);
	}
	/* lo de activos.txt */
	for (i = 0; i < n_serv; i++) {
		int a;
		if (S[i].quitado)
			continue;
		a = activo_guardado(S[i].nombre);
		if (a >= 0)
			S[i].arranque = a;
	}
	/* los ciclos, fuera */
	for (i = 0; i < n_serv; i++)
		if (!S[i].quitado && en_ciclo(&S[i], &S[i], 0)) {
			apunta("«%s»: sus dependencias hacen un ciclo: no se arrancará", S[i].nombre);
			S[i].arranque = 0;
			S[i].estado = S[i].pid > 0 ? S[i].estado : E_FALLIDO;
			copia(S[i].motivo, "dependencias en ciclo", sizeof S[i].motivo);
		}
	/* los que ya no tienen archivo: fuera (se paran) */
	for (i = 0; i < n_serv; i++)
		if (!S[i].quitado && !S[i].visto) {
			S[i].quitado = 1;
			if (!al_arrancar)
				apunta("«%s»: ya no está su archivo: se para y se quita", S[i].nombre);
		}
	/* [fase 1] las carpetas propias de todos, ya (un servicio «una-vez» que
	 * prepara la de otro del mismo usuario la encuentra de ese usuario) */
	for (i = 0; i < n_serv; i++) {
		long u;
		if (S[i].quitado || (u = uid_de(S[i].usuario)) <= 0)
			continue;
		if (prepara_carpeta(&S[i], u) < 0)
			apunta("«%s»: no se puede preparar su carpeta (%s)", S[i].nombre, strerror(errno));
	}
	if (al_arrancar)
		protege_huerfanas();
}

/* ---- arrancar ---- */
static const char *base_progs(void)
{
	const char *b = getenv("HISPA_PROGS");
	return b && b[0] ? b : "";
}

static int parte_orden(char *t, char **a, int max)
{
	int n = 0;
	char *p = t;
	while (*p && n < max - 1) {
		while (*p == ' ' || *p == '\t')
			p++;
		if (!*p)
			break;
		if (*p == '"') {
			a[n++] = ++p;
			while (*p && *p != '"')
				p++;
		} else {
			a[n++] = p;
			while (*p && *p != ' ' && *p != '\t')
				p++;
		}
		if (*p)
			*p++ = 0;
	}
	a[n] = 0;
	return n;
}

/* ---- [fase 1] las carpetas propias ---- */
static char dir_carpetas[300];

static void carpeta_de(const struct serv *s, char *d, size_t cabe)
{
	snprintf(d, cabe, "%s/%s", dir_carpetas, s->nombre);
}

/* (B8) de quién es cada carpeta propia: servicios/carpetas.txt, «nombre uid»
 * (solo lo escribe el gestor; en la casa, solo uid 0 llega) */
static long uid_carpeta(const char *n)
{
	char r[340], l[200];
	FILE *f;
	long v = -1;
	snprintf(r, sizeof r, "%s/carpetas.txt", dir_estado);
	f = fopen(r, "re");
	if (!f)
		return -1;
	while (fgets(l, sizeof l, f)) {
		char nom[64];
		long u;
		if (sscanf(l, "%63s %ld", nom, &u) == 2 && !strcmp(nom, n) && u > 0)
			v = u;
	}
	fclose(f);
	return v;
}

static int apunta_carpeta(const char *n, long uid)
{
	char r[340], nue[360], l[200];
	FILE *f;
	int fd;
	crea_dir(dir_estado);
	snprintf(r, sizeof r, "%s/carpetas.txt", dir_estado);
	snprintf(nue, sizeof nue, "%s/carpetas.nue", dir_estado);
	fd = open(nue, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (fd < 0)
		return -1;
	f = fopen(r, "re");
	if (f) {
		while (fgets(l, sizeof l, f)) {
			char nom[64];
			if (sscanf(l, "%63s", nom) == 1 && !strcmp(nom, n))
				continue;
			dprintf(fd, "%s", l);
		}
		fclose(f);
	}
	dprintf(fd, "%s %ld\n", n, uid);
	if (fsync(fd) < 0) {
		close(fd);
		return -1;
	}
	close(fd);
	return rename(nue, r);
}

/* (B8) las carpetas de los servicios que ya no están (tras encender): que
 * sigan siendo de su uid (sin registrar, el núcleo las dejaría leer a todas
 * las cuentas) */
static void protege_huerfanas(void)
{
	char r[340], l[200], d[400];
	FILE *f;
	if (!con_marcas)
		return;		/* (en Linux, el dueño ya lo dice el disco) */
	snprintf(r, sizeof r, "%s/carpetas.txt", dir_estado);
	f = fopen(r, "re");
	if (!f)
		return;
	while (fgets(l, sizeof l, f)) {
		char nom[64];
		long u;
		int i, esta = 0;
		struct stat st;
		if (sscanf(l, "%63s %ld", nom, &u) != 2 || u <= 0 || u > 65534 || !nombre_valido(nom))
			continue;
		for (i = 0; i < n_serv; i++)
			if (!S[i].quitado && !strcmp(S[i].nombre, nom))
				esta = 1;
		snprintf(d, sizeof d, "%s/%s", dir_carpetas, nom);
		if (!esta && lstat(d, &st) == 0 && S_ISDIR(st.st_mode))
			syscall(640, 4L, (long)d, u);
	}
	fclose(f);
}

/* la carpeta propia de s (y su tmp), de su uid para el núcleo; 0 bien */
static int prepara_carpeta(const struct serv *s, long uid)
{
	char d[400], t[420];
	struct stat st;
	long antes;
	carpeta_de(s, d, sizeof d);
	/* (B8) el mismo nombre con otro usuario no hereda lo del de antes (sus
	 * llaves...): la de antes se aparta, en la carpeta del gestor (solo root) */
	antes = uid_carpeta(s->nombre);
	if (antes > 0 && antes != uid) {
		if (s->pid > 0)
			return 0;	/* (en marcha aún con el de antes: al volver a arrancarlo) */
		if (lstat(d, &st) == 0) {
			char v[400], a[460];
			snprintf(v, sizeof v, "%s/viejas", dir_estado);
			snprintf(a, sizeof a, "%s/%s.%ld.%lld", v, s->nombre, antes, (long long)time(0));
			if (crea_dir(v) < 0 || rename(d, a) < 0)
				return -1;
			apunta("«%s»: su carpeta era de uid %ld y ahora es de uid %ld: la de antes, apartada en %s (solo root); se empieza de cero",
			       s->nombre, antes, uid, a);
		}
	}
	if (crea_dir(d) < 0)
		return -1;
	/* (en Hispa-64, el núcleo decide el dueño por la ruta; en Linux, chown) */
	if (con_marcas) {
		if (syscall(640, 4L, (long)d, uid) < 0)
			return -1;
	} else if (geteuid() == 0 && chown(d, (uid_t)uid, (gid_t)uid) < 0)
		return -1;
	snprintf(t, sizeof t, "%s/tmp", d);
	if (con_marcas || geteuid() != 0)
		mkdir(t, 0700);
	else if (mkdir(t, 0700) == 0 && chown(t, (uid_t)uid, (gid_t)uid) < 0)
		return -1;
	if (lstat(d, &st) < 0 || !S_ISDIR(st.st_mode))
		return -1;
	if (antes != uid && apunta_carpeta(s->nombre, uid) < 0)
		return -1;
	return 0;
}

/* ---- [fase 1] la cuota de todos los registros ---- */
static long registros_max_mb = 64;
static int64_t prox_cuota;

static void mira_cuota(void)
{
	DIR *D;
	struct dirent *e;
	long long total;
	int vueltas;
	for (vueltas = 0; vueltas < 400; vueltas++) {
		char viejo[360] = "";
		time_t tv = 0;
		struct stat st;
		total = 0;
		D = opendir(dir_reg);
		if (!D)
			return;
		while ((e = readdir(D))) {
			char r[360];
			if (e->d_name[0] == '.')
				continue;
			snprintf(r, sizeof r, "%s/%s", dir_reg, e->d_name);
			if (lstat(r, &st) < 0 || !S_ISREG(st.st_mode))
				continue;
			total += st.st_size;
			/* (los rotados: NOMBRE.log.N) */
			if (strstr(e->d_name, ".log.") && (!viejo[0] || st.st_mtime < tv)) {
				copia(viejo, r, sizeof viejo);
				tv = st.st_mtime;
			}
		}
		closedir(D);
		if (total <= registros_max_mb * 1024LL * 1024 || !viejo[0])
			break;
		unlink(viejo);
		if (vueltas == 0)
			apunta("los registros pasan de %ld MB: se borran los rotados más viejos", registros_max_mb);
	}
}

static void lee_conf_gestor(void)
{
	char r[340], l[200];
	FILE *f;
	snprintf(r, sizeof r, "%s/servicios.txt", dir_estado);
	f = fopen(r, "re");
	if (!f)
		return;
	while (fgets(l, sizeof l, f)) {
		long v;
		if (!strncmp(l, "registros_max_mb=", 17) && (v = strtol(l + 17, 0, 10)) >= 1 && v <= 1048576)
			registros_max_mb = v;
	}
	fclose(f);
}

static int listo(const struct serv *s, int64_t t)
{
	return (s->estado == E_EN_MARCHA && t - s->desde >= SEG) || s->estado == E_HECHO;
}

static void lanza(struct serv *s, int64_t t)
{
	char ord[512], prog[700], *argv[64], *envp[24], env_buf[24][260], propia[400];
	int tub[2], ne = 0, i;
	long uid = uid_de(s->usuario);
	pid_t p;

	if (uid < 0) {
		s->estado = E_FALLIDO;
		snprintf(s->motivo, sizeof s->motivo, "el usuario «%s» no existe", s->usuario);
		apunta("«%s»: %s", s->nombre, s->motivo);
		return;
	}
	copia(ord, s->orden, sizeof ord);
	if (parte_orden(ord, argv, 64) < 1) {
		s->estado = E_FALLIDO;
		copia(s->motivo, "la orden está vacía", sizeof s->motivo);
		return;
	}
	if (strchr(argv[0], '/'))
		copia(prog, argv[0], sizeof prog);
	else
		snprintf(prog, sizeof prog, "%s/%s", base_progs(), argv[0]);
	/* [fase 1] su carpeta propia (si no es de root) */
	propia[0] = 0;
	if (uid != 0) {
		if (prepara_carpeta(s, uid) < 0) {
			s->estado = E_FALLIDO;
			snprintf(s->motivo, sizeof s->motivo, "no se puede preparar su carpeta (%s)", strerror(errno));
			apunta("«%s»: %s", s->nombre, s->motivo);
			return;
		}
		carpeta_de(s, propia, sizeof propia);
	}
	/* el entorno, limpio */
#define PON_ENT(...) do { if (ne < 22) { snprintf(env_buf[ne], sizeof env_buf[ne], __VA_ARGS__); envp[ne] = env_buf[ne]; ne++; } } while (0)
	PON_ENT("PATH=/");
	if (propia[0]) {
		PON_ENT("HOME=%s", propia);
		PON_ENT("TMPDIR=%s/tmp", propia);
		PON_ENT("HISPA_CARPETA=%s", propia);
	} else
		PON_ENT("HOME=%s", s->carpeta);
	if (getenv("TZ"))
		PON_ENT("TZ=%s", getenv("TZ"));
	if (getenv("HISPA_EDICION"))
		PON_ENT("HISPA_EDICION=%s", getenv("HISPA_EDICION"));
	PON_ENT("HISPA_SERVICIO=%s", s->nombre);
	PON_ENT("USER=%s", s->usuario);
	PON_ENT("LOGNAME=%s", s->usuario);
	for (i = 0; i < s->n_ent; i++)
		PON_ENT("%s", s->ent[i]);
	/* (las pruebas en el anfitrión: lo que los programas de la prueba necesitan) */
	if (getenv("HISPA_SERV_PASA")) {
		char pasa[400], *x, *y;
		copia(pasa, getenv("HISPA_SERV_PASA"), sizeof pasa);
		for (x = strtok_r(pasa, ":", &y); x; x = strtok_r(0, ":", &y))
			if (getenv(x))
				PON_ENT("%s=%s", x, getenv(x));
	}
	envp[ne] = 0;
	if (pipe2(tub, O_CLOEXEC) < 0) {
		s->estado = E_ESPERANDO;
		s->prox = t + 5 * SEG;
		apunta("«%s»: sin tubería (%s): se reintenta", s->nombre, strerror(errno));
		return;
	}
	p = fork();
	if (p < 0) {
		close(tub[0]);
		close(tub[1]);
		s->estado = E_ESPERANDO;
		s->prox = t + 5 * SEG;
		apunta("«%s»: fork falla (%s): se reintenta", s->nombre, strerror(errno));
		return;
	}
	if (p == 0) {
		int z, fd;
		sigset_t m;
		/* el hijo: las señales como al principio */
		for (i = 1; i < 32; i++)
			signal(i, SIG_DFL);
		sigemptyset(&m);
		sigprocmask(SIG_SETMASK, &m, 0);
		setsid();
		umask(022);
		/* la marca del servicio, antes de bajar de usuario (luego no se la quita) */
		if (con_marcas)
			marca(1, (long)(s - S) + 1, 0);
		z = open("/dev/null", O_RDONLY);
		if (z >= 0 && z != 0) {
			dup2(z, 0);
			close(z);
		}
		dup2(tub[1], 1);
		dup2(tub[1], 2);
		/* lo demás, cerrado (lo del gestor no se hereda) */
		for (fd = 3; fd < 1024; fd++)
			close(fd);
		/* [fase 1] sus límites, antes de bajar de usuario (luego no los sube) */
		{
			struct rlimit rl;
			if (s->lim_mem) {
				rl.rlim_cur = rl.rlim_max = (rlim_t)s->lim_mem * 1024 * 1024;
				if (setrlimit(RLIMIT_AS, &rl) < 0)
					dprintf(2, "servicio: limite_memoria: %s\n", strerror(errno));
			}
			if (s->lim_arch) {
				rl.rlim_cur = rl.rlim_max = (rlim_t)s->lim_arch;
				if (setrlimit(RLIMIT_NOFILE, &rl) < 0)
					dprintf(2, "servicio: limite_archivos: %s\n", strerror(errno));
			}
			if (s->lim_proc) {
				rl.rlim_cur = rl.rlim_max = (rlim_t)s->lim_proc;
				if (setrlimit(RLIMIT_NPROC, &rl) < 0)
					dprintf(2, "servicio: limite_procesos: %s\n", strerror(errno));
			}
		}
		if (getuid() == 0) {
			gid_t g = (gid_t)uid;
			if (setgroups(0, 0) < 0)
				_exit(126);
			if (setresgid(g, g, g) < 0 || setresuid((uid_t)uid, (uid_t)uid, (uid_t)uid) < 0) {
				dprintf(2, "servicio: no se puede pasar al usuario %s (uid %ld): %s\n", s->usuario, uid, strerror(errno));
				_exit(126);
			}
			/* y sin vuelta atrás */
			if (uid != 0 && (setuid(0) == 0 || seteuid(0) == 0)) {
				dprintf(2, "servicio: se puede volver a uid 0: no se arranca\n");
				_exit(126);
			}
		}
#ifdef PR_SET_NO_NEW_PRIVS
		if (uid != 0)
			prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
#endif
		if (chdir(propia[0] && !s->carpeta_puesta ? propia : s->carpeta) < 0) {
			dprintf(2, "servicio: no se entra en %s: %s\n", propia[0] && !s->carpeta_puesta ? propia : s->carpeta, strerror(errno));
			_exit(126);
		}
		execve(prog, argv, envp);
		dprintf(2, "servicio: no se puede ejecutar %s: %s\n", prog, strerror(errno));
		_exit(127);
	}
	close(tub[1]);
	fcntl(tub[0], F_SETFL, O_NONBLOCK);
	s->pid = p;
	s->fd = tub[0];
	s->n_resto = 0;
	s->desde = t;
	s->matado = 0;
	s->veces++;
	s->estado = E_EN_MARCHA;
	s->motivo[0] = 0;
	apunta("«%s» arranca (proceso %d, usuario %s): %s", s->nombre, (int)p, s->usuario, s->orden);
}

/* ---- la salida de los servicios ---- */
static void linea_de(struct serv *s, const char *l, int n)
{
	escribe_reg(s->nombre, &s->log_fd, &s->log_tam, s->registro_kb, l, n);
	if (eco)
		fprintf(stderr, "[%s] %.*s\n", s->nombre, n, l);
}

static void lee_salida(struct serv *s, int todo)
{
	char b[4096];
	int total = 0;
	for (;;) {
		int n, i;
		if (s->fd < 0)
			return;
		n = read(s->fd, b, sizeof b);
		if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
			if (s->n_resto)
				linea_de(s, s->resto, s->n_resto);
			s->n_resto = 0;
			close(s->fd);
			s->fd = -1;
			return;
		}
		if (n < 0)
			return;
		for (i = 0; i < n; i++) {
			if (b[i] == '\n') {
				linea_de(s, s->resto, s->n_resto);
				s->n_resto = 0;
				continue;
			}
			/* (las de más de LINEA_MAX octetos, partidas) */
			if (s->n_resto >= LINEA_MAX) {
				linea_de(s, s->resto, s->n_resto);
				s->n_resto = 0;
			}
			s->resto[s->n_resto++] = b[i];
		}
		total += n;
		/* (justo: como mucho 64 KB por vuelta de cada uno, salvo al acabar) */
		if (!todo && total >= 65536)
			return;
	}
}

/* ---- acabar ---- */
static void ha_acabado(struct serv *s, int st, int64_t t)
{
	int cod = WIFEXITED(st) ? WEXITSTATUS(st) : WIFSIGNALED(st) ? 128 + WTERMSIG(st) : 255;
	int fallo = !(WIFEXITED(st) && WEXITSTATUS(st) == 0);
	int estaba_parando = s->estado == E_PARANDO || !s->quiere;
	lee_salida(s, 1);
	if (s->fd >= 0) {
		close(s->fd);
		s->fd = -1;
	}
	/* lo que haya dejado (su grupo, o con su marca), fuera (salvo «matar=proceso») */
	if (s->matar_grupo && s->pid > 1)
		senal_a(s, SIGKILL, 1);
	s->pid = -1;
	s->codigo = cod;
	s->fin = t;
	if (estaba_parando) {
		s->estado = E_PARADO;
		apunta("«%s» parado (%s %d)", s->nombre, WIFSIGNALED(st) ? "señal" : "código", WIFSIGNALED(st) ? WTERMSIG(st) : cod);
		/* (B1) un «arranca» o «activa» que llegó mientras se paraba: ahora */
		if (s->quiere && !apagando && !s->quitado && s->prox != -1) {
			s->estado = E_ESPERANDO;
			s->prox = 0;
			apunta("«%s»: se pidió arrancarlo mientras se paraba: se arranca", s->nombre);
		}
		return;
	}
	if (s->tipo == T_UNA_VEZ && !fallo) {
		s->estado = E_HECHO;
		s->seguidos = 0;
		apunta("«%s» hecho (código 0)", s->nombre);
		return;
	}
	if (WIFSIGNALED(st))
		snprintf(s->motivo, sizeof s->motivo, "ha acabado por la señal %d", WTERMSIG(st));
	else
		snprintf(s->motivo, sizeof s->motivo, "ha acabado con el código %d", cod);
	if (s->reinicio == R_NUNCA || (s->reinicio == R_SI_FALLA && !fallo) || s->tipo == T_UNA_VEZ) {
		s->estado = fallo ? E_FALLIDO : E_ACABADO;
		s->quiere = 0;
		apunta("«%s» %s", s->nombre, s->motivo);
		return;
	}
	/* a volver a arrancarlo: la espera se dobla; tras un buen rato en marcha, de nuevo */
	if (t - s->desde >= 60 * SEG)
		s->seguidos = 0;
	s->seguidos++;
	s->reinicios[s->n_rein++ % MAX_REIN] = t;
	if (s->intentos > 0) {
		int k, n = 0;
		/* (B2) con un arreglo de 16, n no pasaba de 16 y con intentos=16 o
		 * más nunca llegaba a FALLIDO: ahora se recuerdan 64, y intentos= de
		 * más de 63 cuenta como 63 */
		int tope = s->intentos < MAX_REIN - 1 ? s->intentos : MAX_REIN - 1;
		for (k = 0; k < MAX_REIN && k < s->n_rein; k++)
			if (t - s->reinicios[k] < 600 * SEG)
				n++;
		if (n > tope) {
			s->estado = E_FALLIDO;
			s->quiere = 0;
			snprintf(s->motivo + strlen(s->motivo), sizeof s->motivo - strlen(s->motivo), "; %d veces en 10 minutos: no se vuelve a arrancar solo", n);
			apunta("«%s» FALLIDO: %s (SERVICIO reinicia %s, cuando esté arreglado)", s->nombre, s->motivo, s->nombre);
			return;
		}
	}
	{
		int64_t e = (int64_t)s->espera * SEG;
		int k;
		for (k = 1; k < s->seguidos && e < (int64_t)s->espera_max * SEG; k++)
			e *= 2;
		if (e > (int64_t)s->espera_max * SEG)
			e = (int64_t)s->espera_max * SEG;
		s->estado = E_ESPERANDO;
		s->prox = t + e;
		apunta("«%s» %s: se vuelve a arrancar en %lld s", s->nombre, s->motivo, (long long)(e / SEG));
	}
}

static void senal_a(const struct serv *s, int sig, int todo)
{
	if (s->pid <= 1)
		return;
	if (!todo) {
		kill(s->pid, sig);
		return;
	}
	if (con_marcas)
		marca(2, (long)(s - S) + 1, sig);
	kill(-s->pid, sig);
}

/* ---- el plan: qué arrancar y qué parar ---- */
static int alguien_lo_necesita_vivo(struct serv *s)
{
	int i, k;
	for (i = 0; i < n_serv; i++) {
		struct serv *o = &S[i];
		if (o->quitado || o == s || (o->pid <= 0))
			continue;
		for (k = 0; k < o->n_nec; k++)
			if (!strcmp(o->nec[k], s->nombre))
				return 1;
	}
	return 0;
}

static void quiere_con_deps(struct serv *s, int prof)
{
	int k;
	if (prof > MAX_SERV)
		return;
	s->quiere = 1;
	if (s->estado != E_EN_MARCHA && s->estado != E_PARANDO && !(s->estado == E_HECHO)) {
		s->estado = E_ESPERANDO;
		s->prox = 0;
	}
	for (k = 0; k < s->n_nec; k++) {
		struct serv *d = busca(s->nec[k]);
		if (d && !d->quiere)
			quiere_con_deps(d, prof + 1);
	}
}

static void no_quiere_con_dependientes(struct serv *s, int prof)
{
	int i, k;
	if (prof > MAX_SERV)
		return;
	s->quiere = 0;
	if (s->estado == E_ESPERANDO)
		s->estado = E_PARADO;
	for (i = 0; i < n_serv; i++) {
		struct serv *o = &S[i];
		if (o->quitado || o == s || !o->quiere)
			continue;
		for (k = 0; k < o->n_nec; k++)
			if (!strcmp(o->nec[k], s->nombre))
				no_quiere_con_dependientes(o, prof + 1);
	}
}

static void paso(int64_t t)
{
	int i, k;
	if (t >= prox_cuota) {
		mira_cuota();
		prox_cuota = t + 60 * SEG;
	}
	for (i = 0; i < n_serv; i++) {
		struct serv *s = &S[i];
		if (s->quitado && s->pid <= 0)
			continue;
		if (apagando || s->quitado)
			s->quiere = 0;
		/* parar (y, si ya se estaba parando, el SIGKILL a su hora aunque
		 * mientras tanto se haya pedido arrancarlo: B1) */
		if (s->pid > 0 && (!s->quiere || s->estado == E_PARANDO)) {
			if (s->estado != E_PARANDO) {
				if (alguien_lo_necesita_vivo(s))
					continue;	/* primero los que lo necesitan */
				s->estado = E_PARANDO;
				s->hasta = t + (int64_t)s->parada * SEG;
				apunta("«%s»: se para (SIGTERM%s)", s->nombre, s->matar_grupo ? " a todos los suyos" : "");
				senal_a(s, SIGTERM, s->matar_grupo);
			} else if (t >= s->hasta && !s->matado) {
				apunta("«%s» no se ha parado en %d s: SIGKILL", s->nombre, s->parada);
				senal_a(s, SIGKILL, s->matar_grupo);
				s->matado = 1;
			}
			continue;
		}
		if (!s->quiere && s->estado == E_ESPERANDO)
			s->estado = E_PARADO;
		/* arrancar */
		if (s->quiere && s->pid <= 0 && s->estado == E_ESPERANDO && t >= s->prox) {
			const char *falta = 0, *fallida = 0;
			for (k = 0; k < s->n_nec; k++) {
				struct serv *d = busca(s->nec[k]);
				if (!d) {
					fallida = s->nec[k];
					break;
				}
				if (d->estado == E_FALLIDO || (d->estado == E_ACABADO && d->tipo == T_CONTINUO)) {
					fallida = d->nombre;
					break;
				}
				if (!listo(d, t))
					falta = d->nombre;
			}
			if (fallida) {
				char m[160];
				snprintf(m, sizeof m, busca(fallida) ? "espera a «%s», que ha fallado" : "necesita «%s», que no existe", fallida);
				if (strcmp(m, s->motivo)) {
					copia(s->motivo, m, sizeof s->motivo);
					apunta("«%s»: %s", s->nombre, m);
				}
				continue;
			}
			if (falta) {
				snprintf(s->motivo, sizeof s->motivo, "espera a «%s»", falta);
				continue;
			}
			lanza(s, t);
		}
	}
}

/* ¿cuándo hace falta mirar otra vez? (ms) */
static int cuanto_esperar(int64_t t)
{
	int64_t m = t + 1000LL * 1000000;
	int i;
	for (i = 0; i < n_serv; i++) {
		struct serv *s = &S[i];
		if (s->estado == E_ESPERANDO && s->quiere && s->prox > t && s->prox < m)
			m = s->prox;
		if (s->estado == E_PARANDO && !s->matado && s->hasta > t && s->hasta < m)
			m = s->hasta;
		if (s->estado == E_EN_MARCHA && t - s->desde < SEG && s->desde + SEG < m)
			m = s->desde + SEG;
	}
	m -= t;
	if (m < 10 * 1000000)
		m = 10 * 1000000;
	return (int)(m / 1000000);
}

/* ---- los pid (para --recupera) ---- */
static int pids_protegidos(void)
{
	/* (en /tmp cualquiera podría escribirlos: solo si está en la casa) */
	return strncmp(dir_estado, "/tmp", 4) != 0;
}

static void guarda_pids(void)
{
	char r[340], nue[360];
	int fd, i;
	snprintf(r, sizeof r, "%s/servicios.pids", dir_estado);
	snprintf(nue, sizeof nue, "%s/servicios.pids.nue", dir_estado);
	if (crea_dir(dir_estado))
		return;
	fd = open(nue, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (fd < 0)
		return;
	dprintf(fd, "gestor %d\n", (int)getpid());
	/* nombre, pid, si se para todo el grupo y la marca (para --recupera) */
	for (i = 0; i < n_serv; i++)
		if (S[i].pid > 0)
			dprintf(fd, "%s %d %d %d\n", S[i].nombre, (int)S[i].pid, S[i].matar_grupo, i + 1);
	close(fd);
	rename(nue, r);
}

/* (B7) con marcas: los de «matar=proceso» (sshd: las sesiones abiertas son
 * suyas y tienen su marca) se quedan; de ellos, solo su proceso principal
 * (de servicios.pids, si está en la casa; los pid de Hispa-64 no se repiten) */
static int recupera_con_marcas(void)
{
	char r[340], l[200];
	FILE *f;
	int queda[MAX_SERV + 1], pid_p[MAX_SERV + 1], k, i, n_q = 0;
	long total = 0;
	memset(queda, 0, sizeof queda);
	memset(pid_p, 0, sizeof pid_p);
	snprintf(r, sizeof r, "%s/servicios.pids", dir_estado);
	if (!pids_protegidos() || !(f = fopen(r, "re")))
		return -1;
	while (fgets(l, sizeof l, f)) {
		char nom[64];
		int pid, grupo, m;
		if (sscanf(l, "%63s %d %d %d", nom, &pid, &grupo, &m) == 4 && !grupo && m >= 1 && m <= MAX_SERV && pid > 1 && pid != getpid()) {
			queda[m] = 1;
			pid_p[m] = pid;
			n_q++;
		}
	}
	fclose(f);
	if (!n_q)
		return -1;
	for (k = 1; k <= MAX_SERV; k++)
		if (!queda[k])
			total += marca(3, k, 0) > 0 ? marca(3, k, 0) : 0;
	apunta("--recupera: %ld procesos de los servicios de antes: SIGTERM (en 3 s, SIGKILL); de los de «matar=proceso», solo el principal "
	       "(sus sesiones siguen)", total);
	for (k = 1; k <= MAX_SERV; k++) {
		if (!queda[k])
			marca(2, k, SIGTERM);
		else
			kill(pid_p[k], SIGTERM);
	}
	for (i = 0; i < 30; i++) {
		long v = 0;
		for (k = 1; k <= MAX_SERV; k++)
			if (!queda[k])
				v += marca(3, k, 0) > 0 ? marca(3, k, 0) : 0;
			else if (kill(pid_p[k], 0) == 0)
				v++;
		if (!v)
			break;
		usleep(100000);
	}
	for (k = 1; k <= MAX_SERV; k++) {
		if (!queda[k])
			marca(2, k, SIGKILL);
		else if (kill(pid_p[k], 0) == 0)
			kill(pid_p[k], SIGKILL);
	}
	for (i = 0; i < 30; i++) {
		long v = 0;
		for (k = 1; k <= MAX_SERV; k++)
			if (!queda[k])
				v += marca(3, k, 0) > 0 ? marca(3, k, 0) : 0;
		if (!v)
			break;
		usleep(100000);
	}
	apunta("--recupera: quedan %ld (con las sesiones de los de «matar=proceso»)", marca(3, 0, 0));
	return 0;
}

static void recupera_viejos(void)
{
	char r[340], l[200];
	FILE *f;
	int n = 0;
	if (con_marcas) {
		/* todo lo que lleve una marca de servicio es de antes: fuera (salvo B7) */
		long k = marca(3, 0, 0), i;
		if (k > 0 && recupera_con_marcas() < 0) {
			apunta("--recupera: %ld procesos de los servicios de antes: SIGTERM (en 3 s, SIGKILL)", k);
			marca(2, 0, SIGTERM);
			for (i = 0; i < 30 && marca(3, 0, 0) > 0; i++)
				usleep(100000);
			if (marca(3, 0, 0) > 0)
				marca(2, 0, SIGKILL);
			for (i = 0; i < 30 && marca(3, 0, 0) > 0; i++)
				usleep(100000);
			apunta("--recupera: quedan %ld", marca(3, 0, 0));
		}
		return;
	}
	snprintf(r, sizeof r, "%s/servicios.pids", dir_estado);
	if (!pids_protegidos()) {
		apunta("--recupera: sin casa, los pid de antes no se miran (podría haberlos escrito cualquiera)");
		return;
	}
	f = fopen(r, "re");
	if (!f)
		return;
	while (fgets(l, sizeof l, f)) {
		char nom[64];
		int pid, grupo;
		if (sscanf(l, "%63s %d %d", nom, &pid, &grupo) == 3 && pid > 1 && pid != getpid()) {
			if (kill(grupo ? -pid : pid, SIGTERM) == 0)
				n++;
		}
	}
	fclose(f);
	if (n) {
		apunta("--recupera: %d servicios de antes, parados (SIGTERM; en 3 s, SIGKILL)", n);
		sleep(3);
		f = fopen(r, "re");
		if (f) {
			while (fgets(l, sizeof l, f)) {
				char nom[64];
				int pid, grupo;
				if (sscanf(l, "%63s %d %d", nom, &pid, &grupo) == 3 && pid > 1 && pid != getpid())
					kill(grupo ? -pid : pid, SIGKILL);
			}
			fclose(f);
		}
	}
}

/* ---- el control ---- */
struct cliente {
	int fd, publico;
	uid_t uid;
	char ent[600];
	int n_ent;
	char *sal;
	size_t n_sal, hecho, cabe;
	int64_t desde;
};
static struct cliente C[MAX_CLI];
static int fd_ctl = -1, fd_pub = -1;

static void cli_pon(struct cliente *c, const char *fmt, ...)
{
	char t[2048];
	va_list a;
	int n;
	va_start(a, fmt);
	n = vsnprintf(t, sizeof t, fmt, a);
	va_end(a);
	if (n < 0)
		return;
	if (n >= (int)sizeof t)
		n = sizeof t - 1;
	if (c->n_sal + n + 1 > c->cabe) {
		size_t nc = c->cabe ? c->cabe * 2 : 4096;
		char *x;
		while (nc < c->n_sal + n + 1)
			nc *= 2;
		if (nc > (1u << 22))
			return;
		x = realloc(c->sal, nc);
		if (!x)
			return;
		c->sal = x;
		c->cabe = nc;
	}
	memcpy(c->sal + c->n_sal, t, n);
	c->n_sal += n;
}

/* t y espacios hasta «ancho» letras (las de UTF-8 cuentan una) */
static void col(struct cliente *c, const char *t, int ancho)
{
	int n = 0;
	const char *p;
	for (p = t; *p; p++)
		if (((unsigned char)*p & 0xC0) != 0x80)
			n++;
	cli_pon(c, "%s", t);
	/* (siempre un espacio al menos: «panel-ayudante» llena la columna de 14
	 * y salía pegado al estado, «panel-ayudanteen marcha») */
	do
		cli_pon(c, " ");
	while (++n < ancho);
}

static void dura(char *d, size_t cabe, int64_t ns)
{
	long long s = ns / SEG;
	if (s < 60)
		snprintf(d, cabe, "%lld s", s);
	else if (s < 3600)
		snprintf(d, cabe, "%lld min %lld s", s / 60, s % 60);
	else if (s < 86400)
		snprintf(d, cabe, "%lld h %lld min", s / 3600, (s / 60) % 60);
	else
		snprintf(d, cabe, "%lld d %lld h", s / 86400, (s / 3600) % 24);
}

static void estado_de(struct cliente *c, struct serv *s, int largo, int64_t t)
{
	char d[48] = "";
	if (s->pid > 0)
		dura(d, sizeof d, t - s->desde);
	if (!largo) {
		char e[64];
		if (s->pid > 0)
			snprintf(e, sizeof e, "%s (%s)", nombre_estado[s->estado], d);
		else
			snprintf(e, sizeof e, "%s", nombre_estado[s->estado]);
		col(c, s->nombre, 14);
		col(c, e, 28);
		col(c, s->arranque ? "sí" : "no", 12);
		cli_pon(c, "%s\n", s->desc);
		if (s->motivo[0] && s->estado != E_EN_MARCHA)
			cli_pon(c, "%14s   [i] %s\n", "", s->motivo);
		return;
	}
	cli_pon(c, "%s: %s\n", s->nombre, s->desc[0] ? s->desc : "(sin descripción)");
	cli_pon(c, "  Estado:      %s", nombre_estado[s->estado]);
	if (s->pid > 0)
		cli_pon(c, ", desde hace %s (proceso %d)", d, (int)s->pid);
	cli_pon(c, "\n");
	if (s->motivo[0])
		cli_pon(c, "  Por qué:     %s\n", s->motivo);
	if (s->cambiado)
		cli_pon(c, "  [i] El archivo ha cambiado: lo nuevo vale al reiniciarlo.\n");
	cli_pon(c, "  Al encender: %s\n", s->arranque ? "sí" : "no");
	/* (B4) la orden (puede llevar contraseñas) y los archivos, solo a uid 0:
	 * por el de mirar, a los demás no */
	if (!c->publico || c->uid == 0)
		cli_pon(c, "  Orden:       %s\n", s->orden);
	cli_pon(c, "  Usuario:     %s\n", s->usuario);
	if (s->n_nec) {
		int k;
		cli_pon(c, "  Necesita:    ");
		for (k = 0; k < s->n_nec; k++)
			cli_pon(c, "%s%s", k ? ", " : "", s->nec[k]);
		cli_pon(c, "\n");
	}
	cli_pon(c, "  Tipo:        %s; reinicio: %s; espera %d s (hasta %d); parada %d s\n", s->tipo == T_UNA_VEZ ? "una vez" : "continuo",
		s->reinicio == R_SIEMPRE ? "siempre" : s->reinicio == R_NUNCA ? "nunca" : "si falla", s->espera, s->espera_max, s->parada);
	cli_pon(c, "  Arranques:   %d", s->veces);
	if (s->codigo >= 0)
		cli_pon(c, "; la última vez acabó con %s %d", s->codigo > 128 ? "la señal" : "el código", s->codigo > 128 ? s->codigo - 128 : s->codigo);
	cli_pon(c, "\n");
	if (c->publico && c->uid != 0) {
		cli_pon(c, "  [i] La orden y los archivos, solo al administrador: ADMIN SERVICIO estado %s\n", s->nombre);
		return;
	}
	cli_pon(c, "  Archivo:     %s\n", s->origen);
	cli_pon(c, "  Registro:    %s/%s.log\n", dir_reg, s->nombre);
}

static void orden_registro(struct cliente *c, struct serv *s, int n)
{
	char r[340], *b;
	int f;
	off_t tam, ini;
	ssize_t k;
	int lin = 0;
	snprintf(r, sizeof r, "%s/%s.log", dir_reg, s->nombre);
	f = open(r, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
	if (f < 0) {
		cli_pon(c, "(aún no hay registro de «%s»)\n", s->nombre);
		return;
	}
	tam = lseek(f, 0, SEEK_END);
	ini = tam > 262144 ? tam - 262144 : 0;
	b = malloc(262145);
	if (!b) {
		close(f);
		return;
	}
	k = pread(f, b, tam - ini, ini);
	close(f);
	if (k < 0)
		k = 0;
	b[k] = 0;
	{
		ssize_t i = k;
		while (i > 0) {
			i--;
			if (b[i] == '\n' && i != k - 1 && ++lin >= n) {
				i++;
				break;
			}
		}
		cli_pon(c, "%s", b + i);
	}
	free(b);
}

static int es_admin(struct cliente *c)
{
	/* (las pruebas en el anfitrión sin root: ese uid hace de administrador) */
	const char *pa = getenv("HISPA_SERV_PRUEBA") ? getenv("HISPA_SERV_ADMIN_UID") : 0;
	if (c->uid == 0 || (pa && (uid_t)atoi(pa) == c->uid))
		return 1;
	cli_pon(c, "MAL hace falta ser administrador: «ADMIN SERVICIO ...»\n");
	return 0;
}

static void atiende(struct cliente *c, char *l, int64_t t)
{
	char *a[8], *q;
	int n = 0, i;
	struct serv *s = 0;
	for (a[n] = strtok_r(l, " \t\r", &q); a[n] && n < 7; a[++n] = strtok_r(0, " \t\r", &q))
		;
	/* (por el socket de todos, solo mirar) */
	if (c->publico && n > 0 && strcmp(a[0], "estado") && strcmp(a[0], "lista")) {
		cli_pon(c, "MAL hace falta ser administrador: «ADMIN SERVICIO ...»\n");
		return;
	}
	if (n == 0 || !strcmp(a[0], "estado")) {
		if (n >= 2) {
			s = busca(a[1]);
			if (!s) {
				cli_pon(c, "MAL no hay ningún servicio «%s»\n", a[1]);
				return;
			}
			cli_pon(c, "BIEN\n");
			estado_de(c, s, 1, t);
			return;
		}
		cli_pon(c, "BIEN\n");
		col(c, "SERVICIO", 14);
		col(c, "ESTADO", 28);
		col(c, "AL ENCENDER", 12);
		cli_pon(c, "DESCRIPCIÓN\n");
		for (i = 0; i < n_serv; i++)
			if (!S[i].quitado)
				estado_de(c, &S[i], 0, t);
		if (apagando)
			cli_pon(c, "(se está apagando el equipo: se paran todos)\n");
		return;
	}
	if (!strcmp(a[0], "lista")) {
		/* [fase 2] para los programas (el panel): una línea por servicio,
		 * separada por tabuladores: nombre, estado, segundos en marcha (o -1),
		 * al encender (si|no), usuario, descripción y por qué */
		cli_pon(c, "BIEN\n");
		for (i = 0; i < n_serv; i++)
			if (!S[i].quitado) {
				char d[sizeof S[i].desc], m[sizeof S[i].motivo];
				size_t k;
				copia(d, S[i].desc, sizeof d);
				copia(m, S[i].motivo, sizeof m);
				for (k = 0; d[k]; k++)
					if (d[k] == '\t')
						d[k] = ' ';
				for (k = 0; m[k]; k++)
					if (m[k] == '\t')
						m[k] = ' ';
				cli_pon(c, "%s\t%s\t%lld\t%s\t%s\t%s\t%s\n", S[i].nombre, nombre_estado[S[i].estado],
					S[i].pid > 0 ? (long long)((t - S[i].desde) / SEG) : -1LL, S[i].arranque ? "si" : "no", S[i].usuario, d, m);
			}
		return;
	}
	if (!strcmp(a[0], "lee")) {
		if (!es_admin(c))
			return;
		lee_todos(0);
		for (i = 0; i < n_serv; i++)
			if (!S[i].quitado && S[i].arranque && !S[i].quiere && S[i].estado == E_PARADO && S[i].veces == 0)
				quiere_con_deps(&S[i], 0);
		cli_pon(c, "BIEN leídos otra vez (%d servicios); lo cambiado de los que están en marcha vale al reiniciarlos\n", n_serv);
		apunta("archivos leídos otra vez (pedido por uid %u)", (unsigned)c->uid);
		return;
	}
	if (n < 2) {
		cli_pon(c, "MAL falta el nombre del servicio\n");
		return;
	}
	s = busca(a[1]);
	if (!s && !strcmp(a[0], "registro") && !strcmp(a[1], "servicios")) {
		static struct serv g;
		copia(g.nombre, "servicios", sizeof g.nombre);
		s = &g;
	}
	if (!s) {
		cli_pon(c, "MAL no hay ningún servicio «%s» (SERVICIO estado: la lista)\n", a[1]);
		return;
	}
	if (!strcmp(a[0], "registro")) {
		int lin = n >= 3 ? atoi(a[2]) : 30;
		if (!es_admin(c))
			return;
		if (lin < 1)
			lin = 1;
		if (lin > 5000)
			lin = 5000;
		cli_pon(c, "BIEN\n");
		orden_registro(c, s, lin);
		return;
	}
	if (!es_admin(c))
		return;
	if (apagando) {
		cli_pon(c, "MAL se está apagando el equipo\n");
		return;
	}
	if (!strcmp(a[0], "arranca")) {
		if (s->pid > 0 && s->estado == E_EN_MARCHA) {
			cli_pon(c, "BIEN «%s» ya está en marcha\n", s->nombre);
			return;
		}
		s->seguidos = 0;
		s->n_rein = 0;
		if (s->estado == E_FALLIDO || s->estado == E_ACABADO || s->estado == E_HECHO)
			s->estado = E_PARADO;
		quiere_con_deps(s, 0);
		apunta("«%s»: arrancar (pedido por uid %u)", s->nombre, (unsigned)c->uid);
		cli_pon(c, "BIEN «%s»: se arranca\n", s->nombre);
	} else if (!strcmp(a[0], "para")) {
		no_quiere_con_dependientes(s, 0);
		apunta("«%s»: parar (pedido por uid %u)", s->nombre, (unsigned)c->uid);
		cli_pon(c, "BIEN «%s»: se para (y lo que lo necesita)\n", s->nombre);
	} else if (!strcmp(a[0], "reinicia")) {
		s->seguidos = 0;
		s->n_rein = 0;
		if (s->pid > 0) {
			/* parar y, al acabar, arrancar otra vez (en paso: quiere=1 y estado PARANDO) */
			s->estado = E_PARANDO;
			s->hasta = t + (int64_t)s->parada * SEG;
			senal_a(s, SIGTERM, s->matar_grupo);
			s->quiere = 0;
			s->cambiado = 0;
			apunta("«%s»: reiniciar (pedido por uid %u)", s->nombre, (unsigned)c->uid);
			/* (lo marca para arrancar otra vez cuando acabe) */
			s->prox = -1;
		} else {
			s->estado = E_PARADO;
			quiere_con_deps(s, 0);
			apunta("«%s»: reiniciar (no estaba en marcha: se arranca; pedido por uid %u)", s->nombre, (unsigned)c->uid);
		}
		cli_pon(c, "BIEN «%s»: se reinicia\n", s->nombre);
	} else if (!strcmp(a[0], "activa") || !strcmp(a[0], "desactiva")) {
		int si = a[0][0] == 'a';
		if (guarda_activo(s->nombre, si) < 0) {
			cli_pon(c, "MAL no se puede guardar en %s/activos.txt: %s\n", dir_estado, strerror(errno));
			return;
		}
		s->arranque = si;
		if (si) {
			if (s->estado == E_FALLIDO || s->estado == E_ACABADO)
				s->estado = E_PARADO;
			s->seguidos = 0;
			s->n_rein = 0;
			quiere_con_deps(s, 0);
		} else
			no_quiere_con_dependientes(s, 0);
		apunta("«%s»: %s (pedido por uid %u)", s->nombre, si ? "activado (y en marcha)" : "desactivado (y parado)", (unsigned)c->uid);
		cli_pon(c, "BIEN «%s»: %s\n", s->nombre, si ? "arrancará al encender; se arranca ya" : "no arrancará al encender; se para ya");
	} else
		cli_pon(c, "MAL «%s» no es una orden (estado, arranca, para, reinicia, activa, desactiva, registro, lee)\n", a[0]);
}

static void cierra_cli(struct cliente *c)
{
	close(c->fd);
	free(c->sal);
	memset(c, 0, sizeof *c);
	c->fd = -1;
}

static void acepta(int lfd, int publico, int64_t t)
{
	int fd = accept4(lfd, 0, 0, SOCK_CLOEXEC | SOCK_NONBLOCK), i;
	struct ucred u;
	socklen_t lu = sizeof u;
	if (fd < 0)
		return;
	if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &u, &lu) < 0) {
		close(fd);
		return;
	}
	/* (M5) el de mirar: no los huecos del de control, y pocos por uid; si no,
	 * cualquier cuenta dejaba al administrador sin gestor (8 conexiones
	 * calladas cada 5 s) */
	if (publico) {
		int libres = 0, suyos = 0;
		for (i = 0; i < MAX_CLI; i++) {
			if (C[i].fd < 0)
				libres++;
			else if (C[i].publico && C[i].uid == u.uid)
				suyos++;
		}
		if (libres <= CLI_SOLO_CONTROL || suyos >= CLI_POR_UID) {
			close(fd);
			return;
		}
	}
	for (i = 0; i < MAX_CLI; i++)
		if (C[i].fd < 0) {
			memset(&C[i], 0, sizeof C[i]);
			C[i].fd = fd;
			C[i].publico = publico;
			C[i].uid = u.uid;
			C[i].desde = t;
			return;
		}
	close(fd);	/* (demasiados a la vez) */
}

static void lee_cli(struct cliente *c, int64_t t)
{
	int n = read(c->fd, c->ent + c->n_ent, sizeof c->ent - 1 - c->n_ent);
	char *f;
	if (n <= 0) {
		if (n < 0 && errno == EAGAIN)
			return;
		cierra_cli(c);
		return;
	}
	c->n_ent += n;
	c->ent[c->n_ent] = 0;
	f = strchr(c->ent, '\n');
	if (!f) {
		if (c->n_ent >= (int)sizeof c->ent - 1)
			cierra_cli(c);
		return;
	}
	*f = 0;
	atiende(c, c->ent, t);
	cli_pon(c, "\n");
	shutdown(c->fd, SHUT_RD);
}

static void escribe_cli(struct cliente *c)
{
	ssize_t n = write(c->fd, c->sal + c->hecho, c->n_sal - c->hecho);
	if (n < 0 && errno == EAGAIN)
		return;
	if (n <= 0) {
		cierra_cli(c);
		return;
	}
	c->hecho += n;
	if (c->hecho >= c->n_sal)
		cierra_cli(c);
}

/* la dirección de ruta: una ruta, o «@nombre» (abstracto: «\0nombre»); su largo */
static socklen_t direccion(struct sockaddr_un *a, const char *ruta)
{
	memset(a, 0, sizeof *a);
	a->sun_family = AF_UNIX;
	if (ruta[0] == '@') {
		size_t n = strlen(ruta + 1);
		if (n > sizeof a->sun_path - 1)
			n = sizeof a->sun_path - 1;
		memcpy(a->sun_path + 1, ruta + 1, n);
		return (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + n);
	}
	copia(a->sun_path, ruta, sizeof a->sun_path);
	return sizeof *a;
}

static int abre_socket(const char *ruta, mode_t modo)
{
	struct sockaddr_un a;
	char dir[300], *b;
	struct stat st;
	int fd;
	socklen_t la;
	if (ruta[0] == '@') {
		/* (abstracto: sin carpeta ni archivo que nadie pueda quitar o poner antes) */
		fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
		if (fd < 0)
			return -1;
		la = direccion(&a, ruta);
		if (bind(fd, (struct sockaddr *)&a, la) < 0 || listen(fd, 8) < 0) {
			close(fd);
			return -1;
		}
		return fd;
	}
	copia(dir, ruta, sizeof dir);
	b = strrchr(dir, '/');
	if (b && b != dir) {
		*b = 0;
		crea_dir(dir);
		chmod(dir, modo == 0666 ? 0755 : 0700);
	}
	/* (lo que haya ahí, fuera: si es un enlace o un socket viejo) */
	if (lstat(ruta, &st) == 0)
		unlink(ruta);
	fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (fd < 0)
		return -1;
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	copia(a.sun_path, ruta, sizeof a.sun_path);
	if (bind(fd, (struct sockaddr *)&a, sizeof a) < 0 || listen(fd, 8) < 0) {
		close(fd);
		return -1;
	}
	chmod(ruta, modo);
	return fd;
}

static int64_t prox_pub;

/* el de mirar (y otra vez cada minuto si no se pudo: el nombre abstracto lo
 * podría tener otro, p. ej. tras --recupera; quien conecta no le habla) */
static void abre_publico(int64_t t)
{
	if (!ruta_pub[0] || fd_pub >= 0 || t < prox_pub)
		return;
	fd_pub = abre_socket(ruta_pub, 0666);
	if (fd_pub < 0) {
		if (!prox_pub)
			apunta("no se puede abrir el socket de mirar (%s): %s; se intenta cada minuto", ruta_pub, strerror(errno));
		prox_pub = t + 60 * SEG;
	} else if (prox_pub)
		apunta("el socket de mirar (%s), abierto", ruta_pub);
}

static int abre_control(void)
{
	fd_ctl = abre_socket(ruta_ctl, 0600);
	abre_publico(ahora());
	return fd_ctl < 0 ? -1 : 0;
}

/* ---- las señales del gestor ---- */
static void al_senal(int s)
{
	char c = (char)s;
	int e = errno;
	if (write(fd_senal[1], &c, 1) < 0) {
	}
	errno = e;
}

static void prepara_rutas(void)
{
	const char *e;
	int con_casa;
	e = getenv("HISPA_CASA");
	if (e && e[0])
		copia(casa, e, sizeof casa);
	{
		char r[300];
		snprintf(r, sizeof r, "%s/.hispa", casa);
		con_casa = access(r, F_OK) == 0;
	}
	e = getenv("HISPA_SERV_ESTADO");
	if (e && e[0])
		copia(dir_estado, e, sizeof dir_estado);
	else
		snprintf(dir_estado, sizeof dir_estado, con_casa ? "%s/.hispa/servicios" : "/tmp/.hispa-servicios/estado", casa);
	e = getenv("HISPA_SERV_REGISTRO");
	if (e && e[0])
		copia(dir_reg, e, sizeof dir_reg);
	else
		snprintf(dir_reg, sizeof dir_reg, con_casa ? "%s/.hispa/registro" : "/tmp/.hispa-servicios/registro", casa);
	/* el control: con casa, en /casa/.hispa (solo uid 0 llega) y otro, solo
	 * para mirar, en /tmp (ahí cualquiera podría quitarlo: solo mirar) */
	e = getenv("HISPA_SERV_CONTROL");
	if (e && e[0])
		copia(ruta_ctl, e, sizeof ruta_ctl);
	else
		snprintf(ruta_ctl, sizeof ruta_ctl, con_casa ? "%s/.hispa/servicios/control" : "/tmp/.hispa-servicios/control", casa);
	e = getenv("HISPA_SERV_CARPETAS");
	if (e && e[0])
		copia(dir_carpetas, e, sizeof dir_carpetas);
	else
		snprintf(dir_carpetas, sizeof dir_carpetas, con_casa ? "%s/.servicios" : "/tmp/.hispa-servicios/carpetas", casa);
	/* (M5) el de mirar, con casa: un nombre abstracto (antes,
	 * /tmp/.hispa-servicios/estado, que cualquier cuenta podía quitar). En
	 * Hispa-64, conectar a una ruta pide poder escribir en ella (lo mismo que
	 * quitarla): una carpeta de root no serviría para las cuentas. Sin casa
	 * no hay cuentas: el de control ya lo ve todo el mundo */
	e = getenv("HISPA_SERV_PUBLICO");
	if (e)
		copia(ruta_pub, e, sizeof ruta_pub);
	else if (con_casa)
		copia(ruta_pub, PUBLICO_ABSTRACTO, sizeof ruta_pub);
}

static int gestor(void)
{
	struct sigaction sa;
	int i, hubo_pids = -1;

	if (geteuid() != 0 && !getenv("HISPA_SERV_PRUEBA")) {
		fprintf(stderr, "SERVICIO --gestor: tiene que correr como uid 0 (lo arranca el núcleo)\n");
		return 1;
	}
	umask(077);
	if (pipe2(fd_senal, O_CLOEXEC | O_NONBLOCK) < 0)
		return 1;
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = al_senal;
	sa.sa_flags = SA_RESTART;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGCHLD, &sa, 0);
	sigaction(SIGTERM, &sa, 0);
	sigaction(SIGINT, &sa, 0);
	sigaction(SIGHUP, &sa, 0);
	signal(SIGPIPE, SIG_IGN);
	for (i = 0; i < MAX_CLI; i++)
		C[i].fd = -1;
	crea_dir(dir_estado);
	crea_dir(dir_reg);
	lee_conf_gestor();
	con_marcas = marca(3, 0, 0) >= 0;
	apunta("el gestor de servicios arranca (proceso %d%s); registros en %s%s", (int)getpid(), recupera ? ", recuperando" : "", dir_reg,
	       con_marcas ? "; con las marcas de servicio del núcleo" : "");
	if (recupera)
		recupera_viejos();
	if (abre_control() < 0)
		apunta("no se puede abrir el control (%s): %s; los servicios van igual", ruta_ctl, strerror(errno));
	lee_todos(1);
	for (i = 0; i < n_serv; i++)
		if (S[i].arranque && !S[i].quitado)
			quiere_con_deps(&S[i], 0);
	for (;;) {
		struct pollfd p[3 + MAX_CLI + MAX_SERV];
		struct serv *ps[MAX_SERV];
		struct cliente *pc[MAX_CLI];
		int np = 0, nc = 0, ns = 0, k, n_pids;
		int64_t t = ahora();
		char b[64];

		/* las señales */
		while ((k = read(fd_senal[0], b, sizeof b)) > 0) {
			for (i = 0; i < k; i++) {
				if ((b[i] == SIGTERM || b[i] == SIGINT) && !apagando) {
					apagando = 1;
					apunta("se apaga el equipo: se paran los servicios, en orden");
				} else if (b[i] == SIGHUP && !apagando) {
					lee_todos(0);
					apunta("archivos leídos otra vez (SIGHUP)");
				}
			}
		}
		for (;;) {
			int st;
			pid_t q = waitpid(-1, &st, WNOHANG);
			if (q <= 0)
				break;
			for (i = 0; i < n_serv; i++)
				if (S[i].pid == q) {
					int otra = S[i].prox == -1 && !apagando;	/* (reinicia) */
					ha_acabado(&S[i], st, t);
					if (otra) {
						S[i].estado = E_PARADO;
						quiere_con_deps(&S[i], 0);
					}
					break;
				}
		}
		t = ahora();
		paso(t);
		abre_publico(t);
		/* lo que hay en marcha, apuntado (si ha cambiado) */
		n_pids = 0;
		for (i = 0; i < n_serv; i++)
			if (S[i].pid > 0)
				n_pids += S[i].pid;
		if (n_pids != hubo_pids) {
			guarda_pids();
			hubo_pids = n_pids;
		}
		if (apagando) {
			int vivos = 0;
			for (i = 0; i < n_serv; i++)
				if (S[i].pid > 0)
					vivos++;
			if (!vivos) {
				apunta("todos los servicios parados: el gestor acaba");
				unlink(ruta_ctl);
				if (ruta_pub[0] && ruta_pub[0] != '@')
					unlink(ruta_pub);
				return 0;
			}
		}
		p[np].fd = fd_senal[0];
		p[np++].events = POLLIN;
		if (fd_ctl >= 0) {
			p[np].fd = fd_ctl;
			p[np++].events = POLLIN;
		}
		if (fd_pub >= 0) {
			p[np].fd = fd_pub;
			p[np++].events = POLLIN;
		}
		for (i = 0; i < MAX_CLI; i++)
			if (C[i].fd >= 0) {
				/* (M5) 5 s para todo; por el de mirar, 1 s para mandar la orden */
				if (t - C[i].desde > 5 * SEG || (C[i].publico && !C[i].n_sal && t - C[i].desde > SEG)) {
					cierra_cli(&C[i]);
					continue;
				}
				p[np].fd = C[i].fd;
				p[np].events = C[i].n_sal > C[i].hecho ? POLLOUT : POLLIN;
				pc[nc++] = &C[i];
				np++;
			}
		for (i = 0; i < n_serv; i++)
			if (S[i].fd >= 0) {
				p[np].fd = S[i].fd;
				p[np++].events = POLLIN;
				ps[ns++] = &S[i];
			}
		k = poll(p, np, cuanto_esperar(t));
		if (k <= 0)
			continue;
		t = ahora();
		{
			int j = 1;
			if (fd_ctl >= 0) {
				if (p[j].revents & POLLIN)
					acepta(fd_ctl, 0, t);
				j++;
			}
			if (fd_pub >= 0) {
				if (p[j].revents & POLLIN)
					acepta(fd_pub, 1, t);
				j++;
			}
			for (i = 0; i < nc; i++, j++) {
				if (!p[j].revents || pc[i]->fd < 0)
					continue;
				if (p[j].revents & POLLOUT)
					escribe_cli(pc[i]);
				else
					lee_cli(pc[i], t);
			}
			for (i = 0; i < ns; i++, j++)
				if (p[j].revents)
					lee_salida(ps[i], 0);
		}
	}
}

/* ---- la orden ---- */
static int conecta(const char *ruta)
{
	struct sockaddr_un a;
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	socklen_t la;
	if (fd < 0)
		return -1;
	la = direccion(&a, ruta);
	if (connect(fd, (struct sockaddr *)&a, la) < 0) {
		close(fd);
		return -1;
	}
	return fd;
}

static int orden(int argc, char **argv)
{
	struct ucred u;
	socklen_t lu = sizeof u;
	char l[600], b[8192];
	int fd, k = 0, i, n, primera = 1, r = 1;
	int64_t lim;

	l[0] = 0;
	for (i = 0; i < argc; i++) {
		if (strlen(l) + strlen(argv[i]) + 2 >= sizeof l)
			break;
		if (strchr(argv[i], '\n') || strchr(argv[i], ' ')) {
			fprintf(stderr, "SERVICIO: «%s» no vale\n", argv[i]);
			return 2;
		}
		strcat(l, i ? " " : "");
		strcat(l, argv[i]);
	}
	strcat(l, "\n");
	/* (el de uid 0, si se llega; si no, el de mirar) [fase 3] una cuenta que
	 * no es uid 0 no ve /casa/.hispa (lo niega el núcleo): rutas() cree que
	 * no hay casa y busca el control en /tmp; el de mirar del gestor con casa
	 * es siempre el nombre abstracto. (auditoría 07/12/2026) De cada uno, solo
	 * si el del otro lado es de verdad el gestor (uid 0, SO_PEERCRED): lo que
	 * haya puesto otro en /tmp (o en el nombre) no se lee, se pasa al
	 * siguiente */
	{
		const char *cand[3];
		int nc = 0, j, impostor = 0;
		cand[nc++] = ruta_ctl;
		if (ruta_pub[0])
			cand[nc++] = ruta_pub;
		if (!getenv("HISPA_SERV_PUBLICO") && !getenv("HISPA_SERV_CONTROL") && strcmp(ruta_pub, PUBLICO_ABSTRACTO))
			cand[nc++] = PUBLICO_ABSTRACTO;
		fd = -1;
		for (j = 0; j < nc && fd < 0; j++) {
			fd = conecta(cand[j]);
			if (fd < 0)
				continue;
			lu = sizeof u;
			if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &u, &lu) < 0 || (u.uid != 0 && !getenv("HISPA_SERV_PRUEBA"))) {
				close(fd);
				fd = -1;
				impostor = 1;
			}
		}
		if (fd < 0 && impostor) {
			printf("SERVICIO: el que contesta no es el gestor (no es uid 0): no se le habla.\n");
			return 3;
		}
	}
	if (fd < 0) {
		printf("SERVICIO: el gestor de servicios no está en marcha (va con la edición servidor: «servidor» en la línea del núcleo).\n");
		return 3;
	}
	if (write(fd, l, strlen(l)) != (ssize_t)strlen(l)) {
		printf("SERVICIO: no se puede hablar con el gestor: %s\n", strerror(errno));
		return 3;
	}
	lim = ahora() + 10 * SEG;
	for (;;) {
		struct pollfd p = { fd, POLLIN, 0 };
		int64_t q = lim - ahora();
		if (q <= 0) {
			printf("SERVICIO: el gestor no contesta.\n");
			return 3;
		}
		if (poll(&p, 1, (int)(q / 1000000) + 1) <= 0)
			continue;
		n = read(fd, b + k, sizeof b - 1 - k);
		if (n <= 0)
			break;
		k += n;
		b[k] = 0;
		/* lo que ya está entero, fuera (sin la primera línea, BIEN o MAL) */
		{
			char *f, *ini = b;
			while ((f = strchr(ini, '\n'))) {
				*f = 0;
				if (primera) {
					primera = 0;
					if (!strncmp(ini, "BIEN", 4)) {
						r = 0;
						if (ini[4] == ' ')
							printf("%s\n", ini + 5);
					} else if (!strncmp(ini, "MAL", 3))
						printf("SERVICIO: %s\n", ini[3] == ' ' ? ini + 4 : ini);
					else
						printf("%s\n", ini);
				} else
					printf("%s\n", ini);
				ini = f + 1;
			}
			k = (int)strlen(ini);
			memmove(b, ini, k + 1);
		}
	}
	if (k)
		printf("%s", b);
	close(fd);
	return r;
}

static void ayuda(void)
{
	printf("SERVICIO, los servicios de Hispa-Servidor.\n"
	       "  SERVICIO [estado]            cómo están todos\n"
	       "  SERVICIO estado NOMBRE       cómo está uno (y por qué)\n"
	       "  SERVICIO arranca NOMBRE      arrancarlo (y lo que necesita)\n"
	       "  SERVICIO para NOMBRE         pararlo (y lo que lo necesita)\n"
	       "  SERVICIO reinicia NOMBRE     pararlo y arrancarlo (también uno FALLIDO)\n"
	       "  SERVICIO activa NOMBRE       que arranque al encender (y ya)\n"
	       "  SERVICIO desactiva NOMBRE    que no arranque al encender (y pararlo ya)\n"
	       "  SERVICIO registro NOMBRE [N] las N últimas líneas de su registro (30)\n"
	       "  SERVICIO lee                 volver a leer los archivos de servicio\n"
	       "  SERVICIO --comprueba ARCHIVO mirar un archivo de servicio\n"
	       "  SERVICIO apagar              apagar el equipo (los servicios, en orden)\n"
	       "  SERVICIO reiniciar-equipo    reiniciarlo\n"
	       "Cambiar algo es de administrador: «ADMIN SERVICIO arranca web».\n"
	       "Los archivos: /casa/.hispa/servicios/NOMBRE.servicio (docs/64/SERVIDOR.md).\n");
}

int main(int argc, char **argv)
{
	setvbuf(stdout, 0, _IOLBF, 0);
	prepara_rutas();
	if (argc >= 2 && !strcmp(argv[1], "--gestor")) {
		int i;
		for (i = 2; i < argc; i++) {
			if (!strcmp(argv[i], "--recupera"))
				recupera = 1;
			else if (!strcmp(argv[i], "--eco"))
				eco = 1;
		}
		return gestor();
	}
	if (argc >= 2 && (!strcmp(argv[1], "--ayuda") || !strcmp(argv[1], "-h") || !strcmp(argv[1], "ayuda"))) {
		ayuda();
		return 0;
	}
	if (argc >= 3 && !strcmp(argv[1], "--comprueba")) {
		struct serv s;
		char err[240];
		const char *b = strrchr(argv[2], '/');
		char n[64];
		size_t l;
		b = b ? b + 1 : argv[2];
		l = strlen(b);
		if (l > 9 && !strcmp(b + l - 9, ".servicio"))
			l -= 9;
		if (l >= sizeof n)
			l = sizeof n - 1;
		memcpy(n, b, l);
		n[l] = 0;
		if (lee_archivo(&s, argv[2], n, err, sizeof err)) {
			printf("SERVICIO: %s: %s\n", argv[2], err);
			return 1;
		}
		if (!nombre_valido(n)) {
			printf("SERVICIO: %s: el nombre «%s» no vale (minúsculas sin acentos, cifras, «-» y «_»)\n", argv[2], n);
			return 1;
		}
		printf("SERVICIO: %s: bien («%s»: %s; usuario %s%s)\n", argv[2], n, s.orden, s.usuario, uid_de(s.usuario) < 0 ? ", QUE NO EXISTE" : "");
		return uid_de(s.usuario) < 0;
	}
	if (argc >= 2 && (!strcmp(argv[1], "apagar") || !strcmp(argv[1], "reiniciar-equipo"))) {
		const char *q = argv[1][0] == 'a' ? "apagar" : "reiniciar";
		int f;
		if (geteuid() != 0) {
			printf("SERVICIO: hace falta ser administrador: «ADMIN SERVICIO %s»\n", argv[1]);
			return 1;
		}
		f = open("/dev/energia", O_WRONLY | O_CLOEXEC);
		if (f < 0 || write(f, q, strlen(q)) < 0) {
			printf("SERVICIO: no se puede: %s\n", strerror(errno));
			return 1;
		}
		close(f);
		printf("SERVICIO: %s: los servicios se paran en orden y luego el equipo\n", argv[1][0] == 'a' ? "se apaga" : "se reinicia");
		return 0;
	}
	return orden(argc - 1, argv + 1);
}
