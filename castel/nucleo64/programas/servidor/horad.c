/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/horad.c - Hispa-Servidor, fase 0: HORAD, la
 * hora por la red como servicio (docs/64/SERVIDOR.md).
 *
 *   HORAD --servicio     el servicio (lo arranca el gestor, «hora», como uid 0)
 *   HORAD --una [-n]     una ronda, lo dice y acaba (-n: sin tocar la hora)
 *   HORAD                lo configurado
 *
 * SNTP (RFC 4330) a los servidores de /casa/.hispa/hora.txt
 * («servidores=a,b,c»; es.pool.ntp.org si no dice nada; «puerto=123»;
 * «sondeo_min=64» y «sondeo_max=1024» en segundos). Con separación de
 * privilegios: un hijo baja a «hora» (uid 120) y es el único que habla con la
 * red (el DNS y las consultas); al padre (uid 0) solo le manda una línea por
 * ronda («R desfase_ns ida_vuelta_ns estrato servidor ip»), y el padre solo
 * mira que tenga sentido y corrige el reloj:
 *  - hasta 0,5 s, suave (adjtime: el núcleo corrige 500 µs por segundo);
 *  - más, de golpe (clock_settime), pero solo si lo dicen dos rondas seguidas
 *    (una respuesta falsa sola no mueve el reloj; al arrancar, la segunda a
 *    los 10 s), y después de la primera vez se dice bien claro;
 *  - el sondeo, de 64 s, se dobla hasta 1024 s mientras se vaya menos de 50 ms.
 * El núcleo escribe la hora en el reloj CMOS al ponerla y al acabar cada
 * corrección suave.
 * En cada consulta: la marca de transmisión que se manda es al azar y tiene que
 * volver como «origen»; la respuesta, de esa IP y del puerto 123; modo 4,
 * versión 3 o 4, estrato de 1 a 15, sin «sin sincronizar» (LI = 3) ni KoD.
 * 4 consultas por dirección (la de menor ida y vuelta) y, entre servidores,
 * la mediana. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <netdb.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/timex.h>
#include <sys/wait.h>

#define UID_HORA 120
#define DE_1900_A_1970 2208988800LL
#define SEG 1000000000LL
#define MAX_SERV 6

static char servidores[MAX_SERV][100];
static int n_servidores, puerto = 123, sondeo_min = 64, sondeo_max = 1024;

static int64_t real_ns(void)
{
	struct timespec t;
	clock_gettime(CLOCK_REALTIME, &t);
	return (int64_t)t.tv_sec * SEG + t.tv_nsec;
}

static int64_t mono_ns(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (int64_t)t.tv_sec * SEG + t.tv_nsec;
}

static void ms_texto(char *d, size_t cabe, int64_t ns)
{
	/* con coma decimal: «+3,2 ms», «-1,25 s» */
	int64_t a = ns < 0 ? -ns : ns;
	if (a >= SEG)
		snprintf(d, cabe, "%c%lld,%02lld s", ns < 0 ? '-' : '+', (long long)(a / SEG), (long long)((a % SEG) / 10000000));
	else
		snprintf(d, cabe, "%c%lld,%lld ms", ns < 0 ? '-' : '+', (long long)(a / 1000000), (long long)((a % 1000000) / 100000));
}

static void lee_conf(void)
{
	const char *e = getenv("HISPA_HORA");
	char l[400];
	FILE *f = fopen(e && e[0] ? e : "/casa/.hispa/hora.txt", "re");
	n_servidores = 0;
	if (f) {
		while (fgets(l, sizeof l, f)) {
			char *v = strchr(l, '='), *p, *q;
			if (!v || l[0] == '#')
				continue;
			*v++ = 0;
			v[strcspn(v, "\r\n")] = 0;
			if (!strcmp(l, "servidores")) {
				for (p = strtok_r(v, ", ", &q); p && n_servidores < MAX_SERV; p = strtok_r(0, ", ", &q))
					if (strlen(p) < sizeof servidores[0])
						strcpy(servidores[n_servidores++], p);
			} else if (!strcmp(l, "puerto")) {
				int x = atoi(v);
				if (x > 0 && x < 65536)
					puerto = x;
			} else if (!strcmp(l, "sondeo_min")) {
				int x = atoi(v);
				if (x >= 16 && x <= 86400)
					sondeo_min = x;
			} else if (!strcmp(l, "sondeo_max")) {
				int x = atoi(v);
				if (x >= 16 && x <= 86400)
					sondeo_max = x;
			}
		}
		fclose(f);
	}
	if (!n_servidores)
		strcpy(servidores[n_servidores++], "es.pool.ntp.org");
	if (sondeo_max < sondeo_min)
		sondeo_max = sondeo_min;
}

/* ---- el hijo: la red ---- */
static uint64_t lee64(const unsigned char *p)
{
	uint64_t v = 0;
	int i;
	for (i = 0; i < 8; i++)
		v = (v << 8) | p[i];
	return v;
}

/* de la marca de NTP (32.32 desde 1900, era 0 o 1) a ns desde 1970 */
static int64_t de_ntp(uint64_t m)
{
	int64_t s = (int64_t)(m >> 32);
	/* (era 1: a partir de 2036 los segundos vuelven a empezar) */
	if (s < 0x80000000LL)
		s += 0x100000000LL;
	return (s - DE_1900_A_1970) * SEG + (int64_t)(((m & 0xffffffffu) * (uint64_t)SEG) >> 32);
}

/* una consulta a sa: 0 bien (desfase, ida y vuelta, estrato) o -1 con el porqué */
static int consulta(const struct sockaddr_in *sa, int64_t *off, int64_t *rtt, int *estrato, const char **porque)
{
	unsigned char pq[48], rp[128];
	unsigned char azar[8];
	struct sockaddr_in de;
	socklen_t ld = sizeof de;
	int fd, n;
	int64_t t1, t4, t2, t3, fin;

	*porque = "no contesta";
	fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	if (fd < 0) {
		*porque = "sin socket";
		return -1;
	}
	memset(pq, 0, sizeof pq);
	pq[0] = (0 << 6) | (4 << 3) | 3;	/* LI 0, versión 4, modo 3 (cliente) */
	if (getrandom(azar, sizeof azar, 0) != (ssize_t)sizeof azar) {
		close(fd);
		*porque = "sin azar";
		return -1;
	}
	memcpy(pq + 40, azar, 8);
	t1 = real_ns();
	if (sendto(fd, pq, sizeof pq, 0, (const struct sockaddr *)sa, sizeof *sa) != (ssize_t)sizeof pq) {
		close(fd);
		*porque = "no se puede mandar";
		return -1;
	}
	fin = mono_ns() + 2 * SEG;
	for (;;) {
		struct pollfd p = { fd, POLLIN, 0 };
		int64_t q = fin - mono_ns();
		if (q <= 0) {
			close(fd);
			return -1;
		}
		if (poll(&p, 1, (int)(q / 1000000) + 1) <= 0)
			continue;
		n = recvfrom(fd, rp, sizeof rp, 0, (struct sockaddr *)&de, &ld);
		t4 = real_ns();
		if (n < 48)
			continue;
		/* de esa IP y de su puerto, y que sea la respuesta a esta (el origen) */
		if (de.sin_family != AF_INET || de.sin_addr.s_addr != sa->sin_addr.s_addr || de.sin_port != sa->sin_port)
			continue;
		if (memcmp(rp + 24, azar, 8))
			continue;
		break;
	}
	close(fd);
	if ((rp[0] & 7) != 4 || ((rp[0] >> 3) & 7) < 3 || ((rp[0] >> 3) & 7) > 4) {
		*porque = "respuesta que no es de un servidor";
		return -1;
	}
	if (rp[1] == 0) {
		*porque = "el servidor dice que no (KoD)";
		return -1;
	}
	if (rp[1] > 15 || (rp[0] >> 6) == 3) {
		*porque = "el servidor no está en hora (sin sincronizar)";
		return -1;
	}
	if (!lee64(rp + 32) || !lee64(rp + 40)) {
		*porque = "respuesta sin marcas";
		return -1;
	}
	t2 = de_ntp(lee64(rp + 32));
	t3 = de_ntp(lee64(rp + 40));
	*rtt = (t4 - t1) - (t3 - t2);
	if (*rtt < 0)
		*rtt = 0;
	*off = ((t2 - t1) + (t3 - t4)) / 2;
	*estrato = rp[1];
	if (*rtt > 2 * SEG) {
		*porque = "ida y vuelta de más de 2 s";
		return -1;
	}
	return 0;
}

struct muestra {
	int64_t off, rtt;
	int estrato;
	char nombre[100], ip[INET_ADDRSTRLEN];
};

static int cmp_off(const void *a, const void *b)
{
	const struct muestra *x = a, *y = b;
	return x->off < y->off ? -1 : x->off > y->off;
}

/* una ronda: la línea para el padre en lin */
static void ronda(char *lin, size_t cabe)
{
	struct muestra m[MAX_SERV];
	int nm = 0, i;
	char porque[200] = "sin servidores";
	for (i = 0; i < n_servidores; i++) {
		struct addrinfo h, *r = 0, *a;
		int k = 0, e;
		struct muestra mejor;
		int hay = 0;
		char pu[8];
		memset(&h, 0, sizeof h);
		h.ai_family = AF_INET;
		h.ai_socktype = SOCK_DGRAM;
		snprintf(pu, sizeof pu, "%d", puerto);
		e = getaddrinfo(servidores[i], pu, &h, &r);
		if (e) {
			snprintf(porque, sizeof porque, "%s: no se encuentra (%s)", servidores[i], gai_strerror(e));
			continue;
		}
		for (a = r; a && k < 2; a = a->ai_next, k++) {
			int j;
			for (j = 0; j < 4; j++) {
				struct muestra x;
				const char *pq;
				if (consulta((struct sockaddr_in *)a->ai_addr, &x.off, &x.rtt, &x.estrato, &pq) < 0) {
					snprintf(porque, sizeof porque, "%s: %s", servidores[i], pq);
					continue;
				}
				snprintf(x.nombre, sizeof x.nombre, "%s", servidores[i]);
				inet_ntop(AF_INET, &((struct sockaddr_in *)a->ai_addr)->sin_addr, x.ip, sizeof x.ip);
				if (!hay || x.rtt < mejor.rtt)
					mejor = x;
				hay = 1;
				usleep(200000);
			}
		}
		freeaddrinfo(r);
		if (hay && nm < MAX_SERV)
			m[nm++] = mejor;
	}
	if (!nm) {
		snprintf(lin, cabe, "N %s\n", porque);
		return;
	}
	qsort(m, nm, sizeof *m, cmp_off);
	i = nm / 2;
	snprintf(lin, cabe, "R %lld %lld %d %s %s %d\n", (long long)m[i].off, (long long)m[i].rtt, m[i].estrato, m[i].nombre, m[i].ip, nm);
}

static void hijo(int fd)
{
	char c, lin[400];
	/* a «hora»: sin vuelta atrás */
	if (getuid() == 0) {
		gid_t g = UID_HORA;
		if (setgroups(0, 0) < 0 || setresgid(g, g, g) < 0 || setresuid(UID_HORA, UID_HORA, UID_HORA) < 0) {
			dprintf(2, "horad: el hijo no puede pasar a «hora» (uid %d): %s\n", UID_HORA, strerror(errno));
			_exit(1);
		}
		if (setuid(0) == 0) {
			dprintf(2, "horad: el hijo podría volver a uid 0: no sigue\n");
			_exit(1);
		}
	}
	for (;;) {
		ssize_t n = read(fd, &c, 1);
		if (n <= 0)
			_exit(0);
		ronda(lin, sizeof lin);
		if (write(fd, lin, strlen(lin)) < 0)
			_exit(0);
	}
}

/* ---- el padre: el reloj ---- */
static pid_t pid_hijo = -1;
static int fd_hijo = -1;
static volatile sig_atomic_t acabar;

static void al_term(int s)
{
	(void)s;
	acabar = 1;
}

static int arranca_hijo(void)
{
	int sp[2];
	if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sp) < 0)
		return -1;
	pid_hijo = fork();
	if (pid_hijo < 0)
		return -1;
	if (!pid_hijo) {
		close(sp[0]);
		hijo(sp[1]);
	}
	close(sp[1]);
	fd_hijo = sp[0];
	return 0;
}

/* pide una ronda al hijo; 1 con un resultado, 0 sin (con el porqué), -1 el hijo no está */
static int pide(int64_t *off, int64_t *rtt, int *estrato, char *srv, char *ip, int *n, char *porque, size_t cp)
{
	char b[400];
	int k = 0;
	int64_t fin = mono_ns() + 120 * SEG;
	if (write(fd_hijo, "C", 1) != 1)
		return -1;
	for (;;) {
		struct pollfd p = { fd_hijo, POLLIN, 0 };
		int64_t q = fin - mono_ns();
		ssize_t r;
		if (acabar)
			return -1;
		if (q <= 0)
			return -1;
		if (poll(&p, 1, (int)(q / 1000000) + 1) <= 0)
			continue;
		r = read(fd_hijo, b + k, sizeof b - 1 - k);
		if (r <= 0)
			return -1;
		k += r;
		b[k] = 0;
		if (strchr(b, '\n') || k >= (int)sizeof b - 1)
			break;
	}
	b[strcspn(b, "\n")] = 0;
	if (b[0] == 'N' && b[1] == ' ') {
		snprintf(porque, cp, "%.180s", b + 2);
		return 0;
	}
	{
		long long o, r;
		int e, nn;
		char s[100], i2[48];
		/* (lo que manda el hijo, mirado: que tenga sentido) */
		if (sscanf(b, "R %lld %lld %d %99s %47s %d", &o, &r, &e, s, i2, &nn) != 6 || e < 1 || e > 15 || r < 0 || r > 2 * SEG ||
		    o > 3650LL * 86400 * SEG || o < -3650LL * 86400 * SEG || nn < 1) {
			snprintf(porque, cp, "el hijo manda algo que no se entiende");
			return 0;
		}
		*off = o;
		*rtt = r;
		*estrato = e;
		*n = nn;
		strcpy(srv, s);
		strcpy(ip, i2);
	}
	return 1;
}

static int salta(int64_t off)
{
	struct timespec t;
	int64_t n = real_ns() + off;
	t.tv_sec = n / SEG;
	t.tv_nsec = n % SEG;
	return clock_settime(CLOCK_REALTIME, &t);
}

static int suave(int64_t off)
{
	struct timeval tv;
	int64_t us = off / 1000;
	tv.tv_sec = us / 1000000;
	tv.tv_usec = us % 1000000;
	if (tv.tv_usec < 0) {
		tv.tv_sec--;
		tv.tv_usec += 1000000;
	}
	return adjtime(&tv, 0);
}

static int servicio(int una, int sin_poner)
{
	int primera = 1, sondeo = sondeo_min, i, sin_red = 0;
	int64_t salto_antes = 0;
	struct sigaction sa;

	memset(&sa, 0, sizeof sa);
	sa.sa_handler = al_term;
	sigaction(SIGTERM, &sa, 0);
	sigaction(SIGINT, &sa, 0);
	signal(SIGPIPE, SIG_IGN);
	if (!una && geteuid() != 0) {
		printf("horad: tiene que correr como uid 0 (el gestor lo arranca así)\n");
		return 1;
	}
	if (arranca_hijo() < 0) {
		printf("horad: no se puede arrancar el hijo: %s\n", strerror(errno));
		return 1;
	}
	printf("horad: en marcha; servidores:");
	for (i = 0; i < n_servidores; i++)
		printf(" %s", servidores[i]);
	printf(" (puerto %d); sondeo de %d a %d s; el hijo de la red, como «hora» (uid %d)\n", puerto, sondeo_min, sondeo_max, UID_HORA);
	while (!acabar) {
		int64_t off = 0, rtt = 0;
		int est = 0, n = 0, r;
		char srv[100], ip[48], porque[200], t1[40], t2[40];
		const char *hecho = "nada";
		r = pide(&off, &rtt, &est, srv, ip, &n, porque, sizeof porque);
		if (r < 0) {
			if (acabar)
				break;
			printf("horad: el hijo de la red no contesta: se acaba (el gestor lo vuelve a arrancar)\n");
			return 1;
		}
		if (r == 0) {
			printf("horad: sin hora de la red: %s\n", porque);
			if (una)
				return 3;
			sondeo = sondeo_min;
			/* (al arrancar puede no haber red aún: las primeras, antes) */
			if (primera && ++sin_red <= 6) {
				int64_t fin = mono_ns() + 10 * SEG;
				while (!acabar && mono_ns() < fin)
					usleep(500000);
				continue;
			}
		} else {
			int64_t a = off < 0 ? -off : off;
			ms_texto(t1, sizeof t1, off);
			ms_texto(t2, sizeof t2, rtt);
			if (sin_poner)
				hecho = "sin tocar la hora (-n)";
			else if (a <= SEG / 2) {
				hecho = suave(off) == 0 ? "corrección suave" : "no se deja corregir";
				salto_antes = 0;
			} else if (salto_antes && ((salto_antes > 0) == (off > 0)) && (salto_antes - off < SEG && off - salto_antes < SEG)) {
				hecho = salta(off) == 0 ? (primera ? "puesta en hora de golpe (dos rondas seguidas lo dicen)"
								   : "PUESTA EN HORA DE GOLPE (dos rondas seguidas lo dicen)")
							: "no se deja poner en hora";
				salto_antes = 0;
				primera = 0;
			} else {
				/* (una respuesta sola no mueve el reloj de golpe: otra ronda) */
				hecho = primera ? "se va más de 0,5 s: otra ronda para creérselo" : "SE VA MÁS DE 0,5 s: otra ronda para creérselo";
				salto_antes = off;
			}
			printf("horad: %s (%s), estrato %d%s: desfase %s, ida y vuelta %s; %s\n", srv, ip, est, n > 1 ? " (la mediana)" : "", t1, t2, hecho);
			if (!salto_antes)
				primera = 0;
			if (una && !salto_antes)
				return 0;
			if (a < 50000000 && !salto_antes)
				sondeo = sondeo * 2 > sondeo_max ? sondeo_max : sondeo * 2;
			else
				sondeo = sondeo_min;
		}
		/* a esperar (despierta con SIGTERM) */
		{
			int64_t fin = mono_ns() + (int64_t)(salto_antes ? (primera ? 10 : sondeo_min) : sondeo) * SEG;
			while (!acabar && mono_ns() < fin) {
				int st;
				if (waitpid(pid_hijo, &st, WNOHANG) == pid_hijo) {
					printf("horad: el hijo de la red ha acabado: se acaba (el gestor lo vuelve a arrancar)\n");
					return 1;
				}
				usleep(500000);
			}
		}
	}
	printf("horad: se para\n");
	if (pid_hijo > 0) {
		kill(pid_hijo, SIGTERM);
		waitpid(pid_hijo, 0, 0);
	}
	return 0;
}

int main(int argc, char **argv)
{
	int i;
	setvbuf(stdout, 0, _IOLBF, 0);
	lee_conf();
	if (argc >= 2 && !strcmp(argv[1], "--servicio"))
		return servicio(0, 0);
	if (argc >= 2 && !strcmp(argv[1], "--una")) {
		int n = argc >= 3 && !strcmp(argv[2], "-n");
		if (!n && geteuid() != 0) {
			printf("HORAD: para poner la hora hace falta ser administrador (o «HORAD --una -n», solo mirar)\n");
			return 1;
		}
		return servicio(1, n);
	}
	printf("HORAD, la hora por la red de Hispa-Servidor (el servicio «hora»).\n  Servidores:");
	for (i = 0; i < n_servidores; i++)
		printf(" %s", servidores[i]);
	printf(" (puerto %d)\n  Sondeo: de %d a %d s\n  Se cambia en /casa/.hispa/hora.txt (servidores=a,b,c).\n"
	       "  HORAD --una -n           una consulta, sin tocar la hora\n"
	       "  SERVICIO estado hora     cómo va; SERVICIO registro hora: lo que ha hecho\n", puerto, sondeo_min, sondeo_max);
	return 0;
}
