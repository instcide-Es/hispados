/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/latencia_v.c - Hispa-64: «ESCRITORIO
 * LATENCIA» (docs/64/HISPA-64.md, sección 85; las ideas 806 a 812 de SOMA,
 * escritas de nuevo): qué tecla, clic o programa ha causado un parón del
 * escritorio.
 *
 * Cada vuelta de VENTANAS (despertarse, leer lo que llega, mirar lo suyo,
 * componer y volcar) se mide por partes, con marcas con nombre (cuestan una
 * lectura del reloj y unas sumas): lo que va de una marca a la siguiente es
 * de la parte que dice la segunda. Pintar las ventanas va aparte por
 * programa. Lo que el hilo ha esperado en la cola del núcleo, listo pero sin
 * procesador, lo da el núcleo (la llamada 680, op 2: el tiempo en la cola y
 * la espera más larga, con el proceso que tenía el procesador): «quién usó
 * el procesador mientras el escritorio esperaba». La vuelta cuenta desde que
 * el núcleo la despierta (la espera de antes de empezar, más lo que tarda).
 * Se guardan: la peor vuelta con su desglose, la última tecla o clic y quién
 * la recibió, y un histograma (p95, de más de 16 y de más de 50 ms).
 * Lo piden (un datagrama «HLAT1» al socket abstracto «\0hispa-latencia»)
 * ESCRITORIO LATENCIA (escritorio_orden.c) y la prueba; «HLAT1 BORRA»
 * empieza de cero después de contestar.
 * [L-1, revisión de Claude 1] Sin apuntador de teclas: no se guarda qué
 * tecla («una tecla en «título»»), y con la pantalla de entrada (las
 * contraseñas) ni la ventana. Quién pregunta, por SO_PASSCRED: solo a uid 0
 * o al propio escritorio se le dan los títulos y los procesos, se le hace
 * BORRA y su consulta va al registro; a los demás, el informe sin títulos
 * ni procesos, BORRA no («ESCRITORIO: BORRA, solo ...») y nada al registro
 * (así no se saca la tecla siguiente borrando cada vez ni se llena). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/syscall.h>
#include "latencia_v.h"

#define LAT_NOMBRE "hispa-latencia"
#define LAT_BORRA_NO "ESCRITORIO: BORRA, solo como administrador (uid 0)"
#define N_PROG 8
#define N_MS 201		/* el histograma: de 0 a 199 ms, y 200 o más */

static const char *nombre_parte[LAT_N] = {
	"esperando el procesador", "leer el teclado, el ratón y los programas", "las ventanas de antes",
	"las contraseñas de administrador", "las notificaciones", "la cámara", "grabar discos",
	"los programas de fondo", "la captura", "la batería, el Wi-Fi y el reloj",
	"pintar el escritorio", "pintar las ventanas", "volcar a la pantalla"
};

typedef struct {
	char titulo[64];
	int pid;
	long long us;
} prog;

typedef struct {
	long long total, parte[LAT_N];
	prog p[N_PROG];
	int np;
	long long cola_antes, cola_medio;
	int culpa_pid;
	char culpa[16];
	long long culpa_us;
	char ent_que[32];	/* la última tecla o clic antes de acabar la vuelta: «una tecla», «un clic»... (nunca qué tecla) */
	char ent_ventana[64];	/* a qué ventana («»: no se dice, era la pantalla de entrada) */
	int ent_pid;		/* de qué proceso (0: del escritorio) */
	long long entrada_hace;	/* cuánto antes de empezar la vuelta (us; <0: durante) */
} vuelta;

static void (*di_)(const char *, ...);
static int fd = -1;
static vuelta v, peor;
static long long t_marca, t_ini, cola0, cola_ant = -1;
static unsigned long long n_vueltas, mas16, mas50, hist[N_MS];
static char ult_que[32], ult_ventana[64];
static int ult_pid;
static long long ult_entrada_t;
static int hay_kernel = 1;
static int tit_reg_;

void lat_titulos(int si)
{
	tit_reg_ = si;
}

static long long us_ahora(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long long)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

/* lo del núcleo (la 680, op 2): {t_cola, peor_cola, peor_pid, esperas_16, esperas_50, nombre[16]} */
static int del_nucleo(unsigned long long d[7])
{
	if (!hay_kernel)
		return -1;
	memset(d, 0, 7 * sizeof d[0]);
	if (syscall(680, 2, d)) {
		hay_kernel = 0;
		return -1;
	}
	return 0;
}

static void culpa_de(const unsigned long long d[7])
{
	long long us = (long long)(d[1] / 1000);

	if (us > v.culpa_us) {
		v.culpa_us = us;
		v.culpa_pid = (int)d[2];
		memcpy(v.culpa, &d[5], 15);
		v.culpa[15] = 0;
	}
}

void lat_inicia(void (*di)(const char *, ...))
{
	struct sockaddr_un a;

	di_ = di;
	fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return;
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	memcpy(a.sun_path + 1, LAT_NOMBRE, strlen(LAT_NOMBRE));
	if (bind(fd, (struct sockaddr *)&a, (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(LAT_NOMBRE)))) {
		di_("latencia: no se puede escuchar en «\\0%s» (%s)", LAT_NOMBRE, strerror(errno));
		close(fd);
		fd = -1;
		return;
	}
	{
		int si = 1;	/* [L-1] cada consulta llega con quien la manda (SCM_CREDENTIALS) */

		if (setsockopt(fd, SOL_SOCKET, SO_PASSCRED, &si, sizeof si))
			di_("latencia: sin SO_PASSCRED (%s): a todos, el informe sin títulos", strerror(errno));
	}
	di_("latencia: escuchando en «\\0%s»", LAT_NOMBRE);
}

void lat_empieza(void)
{
	unsigned long long d[7];

	memset(&v, 0, sizeof v);
	t_ini = t_marca = us_ahora();
	if (del_nucleo(d) == 0) {
		cola0 = (long long)(d[0] / 1000);
		if (cola_ant >= 0 && cola0 >= cola_ant)
			v.cola_antes = cola0 - cola_ant;
		culpa_de(d);
	}
}

void lat_marca(int parte)
{
	long long t = us_ahora();

	if (parte >= 0 && parte < LAT_N && t_ini)
		v.parte[parte] += t - t_marca;
	t_marca = t;
}

void lat_programa(const char *titulo, int pid)
{
	long long t = us_ahora(), us = t - t_marca;
	int k;

	t_marca = t;
	if (!t_ini)
		return;
	v.parte[LAT_VENTANAS] += us;
	for (k = 0; k < v.np; k++)
		if (v.p[k].pid == pid && !strcmp(v.p[k].titulo, titulo))
			break;
	if (k == v.np) {
		if (v.np == N_PROG)
			return;
		v.np++;
		snprintf(v.p[k].titulo, sizeof v.p[k].titulo, "%s", titulo);
		v.p[k].pid = pid;
		v.p[k].us = 0;
	}
	v.p[k].us += us;
}

void lat_entrada(const char *que, const char *ventana, int pid, int secreta)
{
	snprintf(ult_que, sizeof ult_que, "%s", que);
	snprintf(ult_ventana, sizeof ult_ventana, "%s", secreta || !ventana ? "" : ventana);
	ult_pid = secreta ? 0 : pid;
	ult_entrada_t = us_ahora();
}

void lat_acaba(void)
{
	unsigned long long d[7];
	long long t = us_ahora(), ms;

	if (!t_ini)
		return;
	if (del_nucleo(d) == 0) {
		long long c = (long long)(d[0] / 1000);

		if (c >= cola0)
			v.cola_medio = c - cola0;
		cola_ant = c;
		culpa_de(d);
	}
	v.parte[LAT_COLA] = v.cola_antes + v.cola_medio;
	v.total = (t - t_ini) + v.cola_antes;
	if (ult_que[0]) {
		memcpy(v.ent_que, ult_que, sizeof v.ent_que);
		memcpy(v.ent_ventana, ult_ventana, sizeof v.ent_ventana);
		v.ent_pid = ult_pid;
		v.entrada_hace = t_ini - ult_entrada_t;
	}
	n_vueltas++;
	ms = v.total / 1000;
	hist[ms < N_MS - 1 ? ms : N_MS - 1]++;
	if (v.total > 16000)
		mas16++;
	if (v.total > 50000)
		mas50++;
	if (v.total > peor.total)
		peor = v;
	t_ini = 0;
}

int lat_fd(void)
{
	return fd;
}

static int p95(void)
{
	unsigned long long n = 0, lim = (n_vueltas * 95 + 99) / 100;
	int k;

	for (k = 0; k < N_MS; k++) {
		n += hist[k];
		if (n >= lim && n)
			return k;
	}
	return 0;
}

#define MS(x) (int)((x) / 1000), (int)(((x) / 100) % 10)

int lat_informe(char *d, int cabe, int completo)
{
	int tit = completo == 1;	/* (2: los procesos, sin los títulos: el registro) */
	int n = 0, k, orden[LAT_N], i, j, dichas = 0;

#define PON(...) do { if (n < cabe) n += snprintf(d + n, (size_t)(cabe - n), __VA_ARGS__); } while (0)
	if (!n_vueltas) {
		PON("ESCRITORIO LATENCIA: aún no hay vueltas medidas");
		return n;
	}
	PON("ESCRITORIO LATENCIA: %llu vueltas; p95 %d ms; de más de 16 ms: %llu; de más de 50 ms: %llu.", n_vueltas, p95(), mas16, mas50);
	PON(" La más larga (%d,%d ms):", MS(peor.total));
	/* las partes, de más a menos (solo las de 0,1 ms o más) */
	for (k = 0; k < LAT_N; k++)
		orden[k] = k;
	for (i = 0; i < LAT_N; i++)
		for (j = i + 1; j < LAT_N; j++)
			if (peor.parte[orden[j]] > peor.parte[orden[i]]) {
				int x = orden[i];

				orden[i] = orden[j];
				orden[j] = x;
			}
	for (i = 0; i < LAT_N; i++) {
		k = orden[i];
		if (peor.parte[k] < 100)
			break;
		PON("%s %s %d,%d ms", dichas++ ? ";" : "", nombre_parte[k], MS(peor.parte[k]));
		if (k == LAT_COLA && !completo) {
			if (peor.culpa_pid > 0 || peor.culpa[0])
				PON(" (lo tenía otro proceso)");
		} else if (k == LAT_COLA) {
			if (peor.culpa_pid > 0)
				PON(" (lo tenía %s, proceso %d)", peor.culpa[0] ? peor.culpa : "?", peor.culpa_pid);
			else if (peor.culpa[0])
				PON(" (lo tenía «%s», del núcleo)", peor.culpa);
		}
		if (k == LAT_VENTANAS && peor.np && completo && !tit) {
			int m = 0;

			for (j = 1; j < peor.np; j++)
				if (peor.p[j].us > peor.p[m].us)
					m = j;
			PON(" (sobre todo el proceso %d: %d,%d ms)", peor.p[m].pid, MS(peor.p[m].us));
		} else if (k == LAT_VENTANAS && peor.np && tit) {
			int m = 0;

			for (j = 1; j < peor.np; j++)
				if (peor.p[j].us > peor.p[m].us)
					m = j;
			PON(" (sobre todo «%s», proceso %d: %d,%d ms)", peor.p[m].titulo, peor.p[m].pid, MS(peor.p[m].us));
		}
	}
	if (!dichas)
		PON(" nada que pase de 0,1 ms");
	if (peor.ent_que[0]) {
		char e[160];

		/* [L-1] nunca qué tecla; la ventana, solo con «completo» y si no era secreta */
		if (tit && peor.ent_ventana[0] && peor.ent_pid > 0)
			snprintf(e, sizeof e, "%s en «%s» (proceso %d)", peor.ent_que, peor.ent_ventana, peor.ent_pid);
		else if (!tit && completo && peor.ent_pid > 0)
			snprintf(e, sizeof e, "%s (proceso %d)", peor.ent_que, peor.ent_pid);
		else if (tit && peor.ent_ventana[0])
			snprintf(e, sizeof e, "%s en %s", peor.ent_que, peor.ent_ventana);
		else
			snprintf(e, sizeof e, "%s", peor.ent_que);
		if (peor.entrada_hace < 0)
			PON("; durante la vuelta llegó %s", e);
		else
			PON("; lo último que llegó antes: %s, %d,%d ms antes", e, MS(peor.entrada_hace));
	}
	PON(".");
	return n;
}

void lat_mira(void)
{
	char m[64], r[2048];
	struct sockaddr_un de;
	socklen_t dl;
	int n, completo;
	union {
		struct cmsghdr h;
		char b[CMSG_SPACE(sizeof(struct ucred))];
	} ctl;
	struct iovec io;
	struct msghdr mh;
	struct cmsghdr *c;
	struct ucred quien;

	if (fd < 0)
		return;
	for (;;) {
		memset(&mh, 0, sizeof mh);
		io.iov_base = m;
		io.iov_len = sizeof m - 1;
		mh.msg_name = &de;
		mh.msg_namelen = sizeof de;
		mh.msg_iov = &io;
		mh.msg_iovlen = 1;
		mh.msg_control = ctl.b;
		mh.msg_controllen = sizeof ctl.b;
		n = (int)recvmsg(fd, &mh, 0);
		if (n <= 0)
			return;
		dl = mh.msg_namelen;
		m[n] = 0;
		if (strncmp(m, "HLAT1", 5))
			continue;
		/* [L-1] quién pregunta: uid 0 o el propio escritorio, todo; los
		 * demás (o si no se sabe), sin títulos ni procesos, sin BORRA y sin
		 * registro */
		completo = 0;
		for (c = CMSG_FIRSTHDR(&mh); c; c = CMSG_NXTHDR(&mh, c))
			if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_CREDENTIALS && c->cmsg_len >= CMSG_LEN(sizeof quien)) {
				memcpy(&quien, CMSG_DATA(c), sizeof quien);
				completo = quien.uid == 0 || quien.pid == getpid();
			}
		if (strstr(m, "BORRA") && !completo) {
			if (dl > offsetof(struct sockaddr_un, sun_path))
				sendto(fd, LAT_BORRA_NO, strlen(LAT_BORRA_NO), 0, (struct sockaddr *)&de, dl);
			continue;
		}
		/* (al registro: sin títulos, salvo en depuración) */
		if (completo) {
			lat_informe(r, sizeof r, tit_reg_ ? 1 : 2);
			di_("latencia: %s", r);
		}
		lat_informe(r, sizeof r, completo);
		if (dl > offsetof(struct sockaddr_un, sun_path))
			sendto(fd, r, strlen(r), 0, (struct sockaddr *)&de, dl);
		if (strstr(m, "BORRA")) {
			memset(&peor, 0, sizeof peor);
			n_vueltas = mas16 = mas50 = 0;
			memset(hist, 0, sizeof hist);
			di_("latencia: de cero");
		}
	}
}
