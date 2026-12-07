/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/horad.c - Hispa-Servidor, fase 0: HORAD, la
 * hora por la red como servicio (docs/64/SERVIDOR.md).
 *
 *   HORAD --servicio             el servicio (lo arranca el gestor, «hora», como uid 0)
 *   HORAD --una [-n] [--confirma]  una ronda, lo dice y acaba (-n: sin tocar la
 *                                hora; --confirma: el administrador, en la
 *                                consola, deja dar un salto de más de 30 días)
 *   HORAD                        lo configurado
 *
 * SNTP (RFC 4330) a los servidores de /casa/.hispa/hora.txt
 * («servidores=a,b,c»; si no dice nada, 0.es.pool.ntp.org, 1.es.pool.ntp.org,
 * 2.es.pool.ntp.org y time.cloudflare.com; «puerto=123»; «sondeo_min=64» y
 * «sondeo_max=1024» en segundos). Con separación de privilegios: un hijo baja
 * a «hora» (uid 120) y es el único que habla con la red (el DNS y las
 * consultas); al padre (uid 0) solo le manda, por ronda, una línea por
 * servidor que ha contestado («S desfase_ns ida_vuelta_ns estrato raíz_ns
 * servidor ip»), los KoD («K servidor CÓDIGO») y el final («F»; o «N porqué»
 * si nadie ha contestado); el padre mira que tenga sentido y corrige el reloj
 * (auditoría 07/12/2026, M4 y B5):
 *  - lo que se cree es el grupo más grande de servidores que coinciden (a
 *    menos de 1 s uno de otro), no la mediana: con 4 servidores, uno que
 *    miente no mueve nada;
 *  - hasta 0,5 s, suave (adjtime: el núcleo corrige 500 µs por segundo);
 *  - más, de golpe (clock_settime), pero solo si lo dicen dos rondas seguidas
 *    (una respuesta falsa sola no mueve el reloj; al arrancar, la segunda a
 *    los 10 s) y la mitad o más de los que han contestado;
 *  - más de 1 h, solo si coincide la mayoría de los servidores configurados
 *    (3 de 4 por omisión);
 *  - nunca a antes de la fecha en que se compiló HORAD;
 *  - más de 30 días con el reloj del equipo en una fecha razonable (entre la
 *    de compilación y 20 años después), no: hay que confirmarlo en la consola
 *    («ADMIN HORAD --una --confirma»). Con el reloj CMOS sin pila (antes de la
 *    fecha de compilación), sí: es lo que hace falta al encender;
 *  - el sondeo, de 64 s, se dobla hasta 1024 s mientras se vaya menos de 50
 *    ms; sin respuesta, también se dobla (no se insiste); con un KoD RATE, el
 *    más largo.
 * El núcleo escribe la hora en el reloj CMOS al ponerla y al acabar cada
 * corrección suave.
 * En cada consulta: la marca de transmisión que se manda es al azar y tiene que
 * volver como «origen»; la respuesta, de esa IP y del puerto 123; modo 4,
 * versión 3 o 4, estrato de 1 a 15, sin «sin sincronizar» (LI = 3), y la
 * distancia a la raíz (retardo raíz / 2 + dispersión raíz) de menos de 1 s.
 * Un KoD (estrato 0) se lee: DENY y RSTR, a ese servidor no se le pregunta
 * más en 24 h; RATE, 15 minutos sin preguntarle y el sondeo, el más largo.
 * Por ronda: la primera, hasta 4 consultas (la de menor ida y vuelta); las
 * demás, 1; la segunda dirección de un nombre, solo si la primera no contesta;
 * y la ronda entera, como mucho 60 s (el padre espera 120). */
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
#define HORA (3600 * SEG)
#define DIA (86400 * SEG)
#define MAX_SERV 6
#define RONDA_MAX (60 * SEG)		/* una ronda del hijo, como mucho */
#define SIN_CONFIRMAR (30 * DIA)	/* más que esto, con el reloj razonable: en la consola */
#define RAIZ_MAX SEG			/* distancia a la raíz, como mucho */

static char servidores[MAX_SERV][100];
static int n_servidores, puerto = 123, sondeo_min = 64, sondeo_max = 1024;
static int prueba;			/* HISPA_HORA_PRUEBA: el reloj no se toca (las pruebas en el anfitrión) */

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
	/* con coma decimal: «+3,2 ms», «-1,25 s»; más de un día, en días */
	int64_t a = ns < 0 ? -ns : ns;
	if (a >= 2 * DIA)
		snprintf(d, cabe, "%c%lld días", ns < 0 ? '-' : '+', (long long)(a / DIA));
	else if (a >= SEG)
		snprintf(d, cabe, "%c%lld,%02lld s", ns < 0 ? '-' : '+', (long long)(a / SEG), (long long)((a % SEG) / 10000000));
	else
		snprintf(d, cabe, "%c%lld,%lld ms", ns < 0 ? '-' : '+', (long long)(a / 1000000), (long long)((a % 1000000) / 100000));
}

/* la fecha en que se compiló (__DATE__, la hora local de quien compila: un
 * día antes, por los husos), en ns desde 1970: la hora nunca va a antes de
 * esto (con SOURCE_DATE_EPOCH, la de las fuentes) */
static int64_t compilado_ns(void)
{
	static const char *meses = "JanFebMarAprMayJunJulAugSepOctNovDec";
	const char *d = __DATE__, *m;
	struct tm t;
	char mes[4];
	time_t s;
	if (prueba && getenv("HISPA_HORA_COMPILADO"))
		return (int64_t)atoll(getenv("HISPA_HORA_COMPILADO")) * SEG;
	memset(&t, 0, sizeof t);
	memcpy(mes, d, 3);
	mes[3] = 0;
	m = strstr(meses, mes);
	t.tm_mon = m ? (int)(m - meses) / 3 : 0;
	t.tm_mday = atoi(d + 4);
	t.tm_year = atoi(d + 7) - 1900;
	s = timegm(&t);
	return s > 86400 ? (int64_t)(s - 86400) * SEG : 0;
}

static void lee_conf(void)
{
	const char *e = getenv("HISPA_HORA");
	char l[400];
	FILE *f = fopen(e && e[0] ? e : "/casa/.hispa/hora.txt", "re");
	int mn = prueba ? 1 : 16;	/* (las pruebas: rondas de 1 s) */
	n_servidores = 0;
	if (f) {
		while (fgets(l, sizeof l, f)) {
			char *v = strchr(l, '='), *p, *q;
			if (!v || l[0] == '#')
				continue;
			*v++ = 0;
			v[strcspn(v, "\r\n")] = 0;
			if (!strcmp(l, "servidores")) {
				for (p = strtok_r(v, ", ", &q); p && n_servidores < MAX_SERV; p = strtok_r(0, ", ", &q)) {
					int i, ya = 0;
					/* (el mismo dos veces no cuenta dos veces para la mayoría) */
					for (i = 0; i < n_servidores; i++)
						ya |= !strcmp(servidores[i], p);
					if (!ya && strlen(p) < sizeof servidores[0] && !strchr(p, ' '))
						strcpy(servidores[n_servidores++], p);
				}
			} else if (!strcmp(l, "puerto")) {
				int x = atoi(v);
				if (x > 0 && x < 65536)
					puerto = x;
			} else if (!strcmp(l, "sondeo_min")) {
				int x = atoi(v);
				if (x >= mn && x <= 86400)
					sondeo_min = x;
			} else if (!strcmp(l, "sondeo_max")) {
				int x = atoi(v);
				if (x >= mn && x <= 86400)
					sondeo_max = x;
			}
		}
		fclose(f);
	}
	if (!n_servidores) {
		/* (por omisión, varios: con uno solo, la mayoría no protege de nada) */
		static const char *d[] = { "0.es.pool.ntp.org", "1.es.pool.ntp.org", "2.es.pool.ntp.org", "time.cloudflare.com" };
		unsigned i;
		for (i = 0; i < sizeof d / sizeof *d; i++)
			strcpy(servidores[n_servidores++], d[i]);
	}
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

static uint32_t lee32(const unsigned char *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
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

/* de 16.16 (los segundos de la raíz) a ns */
static int64_t de_16_16(uint32_t v)
{
	return (int64_t)(((uint64_t)v * (uint64_t)SEG) >> 16);
}

enum { C_BIEN, C_MAL, C_NO_CONTESTA, C_KOD };

/* una consulta a sa: C_BIEN (desfase, ida y vuelta, estrato, raíz), C_KOD (el
 * código, en kod) o C_MAL / C_NO_CONTESTA con el porqué */
static int consulta(const struct sockaddr_in *sa, int64_t *off, int64_t *rtt, int *estrato, int64_t *raiz, char *kod, const char **porque)
{
	unsigned char pq[48], rp[128];
	unsigned char azar[8];
	struct sockaddr_in de;
	socklen_t ld = sizeof de;
	int fd, n, i;
	int64_t t1, t4, t2, t3, fin;

	*porque = "no contesta";
	fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	if (fd < 0) {
		*porque = "sin socket";
		return C_MAL;
	}
	memset(pq, 0, sizeof pq);
	pq[0] = (0 << 6) | (4 << 3) | 3;	/* LI 0, versión 4, modo 3 (cliente) */
	if (getrandom(azar, sizeof azar, 0) != (ssize_t)sizeof azar) {
		close(fd);
		*porque = "sin azar";
		return C_MAL;
	}
	memcpy(pq + 40, azar, 8);
	t1 = real_ns();
	if (sendto(fd, pq, sizeof pq, 0, (const struct sockaddr *)sa, sizeof *sa) != (ssize_t)sizeof pq) {
		close(fd);
		*porque = "no se puede mandar";
		return C_MAL;
	}
	fin = mono_ns() + 2 * SEG;
	for (;;) {
		struct pollfd p = { fd, POLLIN, 0 };
		int64_t q = fin - mono_ns();
		if (q <= 0) {
			close(fd);
			return C_NO_CONTESTA;
		}
		if (poll(&p, 1, (int)(q / 1000000) + 1) <= 0)
			continue;
		ld = sizeof de;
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
		return C_MAL;
	}
	if (rp[1] == 0) {
		/* KoD: el código, en el identificador de referencia (4 letras ASCII) */
		for (i = 0; i < 4; i++)
			kod[i] = (rp[12 + i] >= 'A' && rp[12 + i] <= 'Z') || (rp[12 + i] >= '0' && rp[12 + i] <= '9') ? (char)rp[12 + i] : '?';
		kod[4] = 0;
		*porque = "el servidor dice que no (KoD)";
		return C_KOD;
	}
	if (rp[1] > 15 || (rp[0] >> 6) == 3) {
		*porque = "el servidor no está en hora (sin sincronizar)";
		return C_MAL;
	}
	if (!lee64(rp + 32) || !lee64(rp + 40)) {
		*porque = "respuesta sin marcas";
		return C_MAL;
	}
	/* la distancia a la raíz: retardo raíz (con signo) / 2 + dispersión raíz */
	{
		int32_t rd = (int32_t)lee32(rp + 4);
		*raiz = (rd < 0 ? 0 : de_16_16((uint32_t)rd)) / 2 + de_16_16(lee32(rp + 8));
		if (*raiz > RAIZ_MAX) {
			*porque = "su distancia a la hora buena (la raíz) pasa de 1 s";
			return C_MAL;
		}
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
		return C_MAL;
	}
	return C_BIEN;
}

static int64_t no_hasta[MAX_SERV];	/* (el hijo) a ese no se le pregunta hasta entonces (KoD) */
static int rondas_hijo;

/* una ronda: las líneas para el padre, a fd */
static void ronda(int fd)
{
	int i, nm = 0;
	char porque[200] = "sin servidores", l[400];
	int64_t fin = mono_ns() + RONDA_MAX;
	int por_dir = rondas_hijo++ ? 1 : 4;	/* (la primera, una ráfaga corta; luego, de una en una) */
	for (i = 0; i < n_servidores; i++) {
		struct addrinfo h, *r = 0, *a;
		int k = 0, e, hay = 0, kod_visto = 0;
		int64_t moff = 0, mrtt = 0, mraiz = 0;
		int mest = 0;
		char mip[INET_ADDRSTRLEN] = "";
		char pu[8];
		if (mono_ns() >= fin) {
			snprintf(porque, sizeof porque, "la ronda pasa de %lld s: los demás servidores, en la siguiente", (long long)(RONDA_MAX / SEG));
			break;
		}
		if (no_hasta[i] && mono_ns() < no_hasta[i]) {
			snprintf(porque, sizeof porque, "%s: dijo que no (KoD): aún no se le pregunta", servidores[i]);
			continue;
		}
		memset(&h, 0, sizeof h);
		h.ai_family = AF_INET;
		h.ai_socktype = SOCK_DGRAM;
		snprintf(pu, sizeof pu, "%d", puerto);
		e = getaddrinfo(servidores[i], pu, &h, &r);
		if (e) {
			snprintf(porque, sizeof porque, "%s: no se encuentra (%s)", servidores[i], gai_strerror(e));
			continue;
		}
		for (a = r; a && k < 2 && !hay && !kod_visto; a = a->ai_next, k++) {
			int j;
			for (j = 0; j < por_dir && mono_ns() < fin; j++) {
				int64_t off, rtt, raiz = 0;
				int est, c;
				char kod[5];
				const char *pq;
				c = consulta((struct sockaddr_in *)a->ai_addr, &off, &rtt, &est, &raiz, kod, &pq);
				if (c == C_KOD) {
					/* DENY y RSTR: no más (24 h); RATE: 15 minutos; los demás, como un «no» */
					if (!strcmp(kod, "DENY") || !strcmp(kod, "RSTR"))
						no_hasta[i] = mono_ns() + 24 * HORA;
					else if (!strcmp(kod, "RATE"))
						no_hasta[i] = mono_ns() + 900 * SEG;
					snprintf(l, sizeof l, "K %s %s\n", servidores[i], kod);
					if (write(fd, l, strlen(l)) < 0)
						_exit(0);
					snprintf(porque, sizeof porque, "%s: KoD «%s»", servidores[i], kod);
					kod_visto = 1;
					break;
				}
				if (c != C_BIEN) {
					snprintf(porque, sizeof porque, "%s: %s", servidores[i], pq);
					if (c == C_NO_CONTESTA)
						break;	/* (la siguiente dirección) */
					continue;
				}
				if (!hay || rtt < mrtt) {
					moff = off;
					mrtt = rtt;
					mest = est;
					mraiz = raiz;
					inet_ntop(AF_INET, &((struct sockaddr_in *)a->ai_addr)->sin_addr, mip, sizeof mip);
				}
				hay = 1;
				if (j + 1 < por_dir)
					usleep(200000);
			}
		}
		freeaddrinfo(r);
		if (hay) {
			snprintf(l, sizeof l, "S %lld %lld %d %lld %s %s\n", (long long)moff, (long long)mrtt, mest, (long long)mraiz, servidores[i], mip);
			if (write(fd, l, strlen(l)) < 0)
				_exit(0);
			nm++;
		}
	}
	if (!nm)
		snprintf(l, sizeof l, "N %s\n", porque);
	else
		snprintf(l, sizeof l, "F %d\n", nm);
	if (write(fd, l, strlen(l)) < 0)
		_exit(0);
}

static void hijo(int fd)
{
	char c;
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
		ronda(fd);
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

struct muestra {
	int64_t off, rtt, raiz;
	int estrato;
	char nombre[100], ip[48];
};

/* lo de una ronda */
struct ronda_r {
	struct muestra m[MAX_SERV];
	int nm;
	int rate;		/* algún KoD RATE */
	char kods[200];		/* los KoD, para decirlo */
};

static int es_servidor(const char *s)
{
	int i;
	for (i = 0; i < n_servidores; i++)
		if (!strcmp(servidores[i], s))
			return 1;
	return 0;
}

/* pide una ronda al hijo; 1 con muestras, 0 sin (con el porqué), -1 el hijo no está */
static int pide(struct ronda_r *rr, char *porque, size_t cp)
{
	char b[4096];
	int k = 0, hecho = 0;
	int64_t fin = mono_ns() + 2 * RONDA_MAX;
	memset(rr, 0, sizeof *rr);
	porque[0] = 0;
	if (write(fd_hijo, "C", 1) != 1)
		return -1;
	while (!hecho) {
		struct pollfd p = { fd_hijo, POLLIN, 0 };
		int64_t q = fin - mono_ns();
		ssize_t r;
		char *l, *f;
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
		/* las líneas enteras (lo que manda el hijo, mirado: que tenga sentido) */
		for (l = b; !hecho && (f = strchr(l, '\n')); l = f + 1) {
			*f = 0;
			if (l[0] == 'N' && l[1] == ' ') {
				snprintf(porque, cp, "%.180s", l + 2);
				hecho = 1;
			} else if (l[0] == 'F')
				hecho = 1;
			else if (l[0] == 'K' && l[1] == ' ') {
				char s[100], c[8];
				if (sscanf(l, "K %99s %7s", s, c) == 2 && es_servidor(s)) {
					size_t n = strlen(rr->kods);
					snprintf(rr->kods + n, sizeof rr->kods - n, "%s%s «%.4s»", n ? ", " : "", s, c);
					if (!strcmp(c, "RATE"))
						rr->rate = 1;
				}
			} else if (l[0] == 'S' && l[1] == ' ') {
				long long o, r2, z;
				int e, i, ya = 0;
				char s[100], i2[48];
				if (sscanf(l, "S %lld %lld %d %lld %99s %47s", &o, &r2, &e, &z, s, i2) != 6 || e < 1 || e > 15 || r2 < 0 || r2 > 2 * SEG || z < 0 ||
				    z > RAIZ_MAX || o > 3650LL * DIA || o < -3650LL * DIA || !es_servidor(s)) {
					snprintf(porque, cp, "el hijo manda algo que no se entiende");
					continue;
				}
				/* (cada servidor configurado, una vez como mucho: la mayoría es de servidores) */
				for (i = 0; i < rr->nm; i++)
					ya |= !strcmp(rr->m[i].nombre, s);
				if (ya || rr->nm >= MAX_SERV)
					continue;
				rr->m[rr->nm].off = o;
				rr->m[rr->nm].rtt = r2;
				rr->m[rr->nm].raiz = z;
				rr->m[rr->nm].estrato = e;
				strcpy(rr->m[rr->nm].nombre, s);
				strcpy(rr->m[rr->nm].ip, i2);
				rr->nm++;
			}
		}
		k = (int)strlen(l);
		memmove(b, l, k + 1);
		if (!hecho && k >= (int)sizeof b - 1)
			return -1;
	}
	if (!rr->nm && !porque[0])
		snprintf(porque, cp, "nadie contesta");
	return rr->nm > 0;
}

/* el grupo más grande de los que coinciden (a menos de 1 s del elegido); el
 * elegido, en *e (en empate, el de menos desfase); cuántos, lo que devuelve */
static int coinciden(const struct ronda_r *rr, int *e)
{
	int i, j, mejor = 0;
	*e = 0;
	for (i = 0; i < rr->nm; i++) {
		int n = 0;
		for (j = 0; j < rr->nm; j++)
			if (rr->m[j].off - rr->m[i].off < SEG && rr->m[i].off - rr->m[j].off < SEG)
				n++;
		if (n > mejor || (n == mejor && llabs(rr->m[i].off) < llabs(rr->m[*e].off))) {
			mejor = n;
			*e = i;
		}
	}
	return mejor;
}

static int salta(int64_t off)
{
	struct timespec t;
	int64_t n = real_ns() + off;
	if (prueba)
		return 0;	/* (las pruebas: el reloj del anfitrión, sin tocar) */
	t.tv_sec = n / SEG;
	t.tv_nsec = n % SEG;
	return clock_settime(CLOCK_REALTIME, &t);
}

static int suave(int64_t off)
{
	struct timeval tv;
	int64_t us = off / 1000;
	if (prueba)
		return 0;
	tv.tv_sec = us / 1000000;
	tv.tv_usec = us % 1000000;
	if (tv.tv_usec < 0) {
		tv.tv_sec--;
		tv.tv_usec += 1000000;
	}
	return adjtime(&tv, 0);
}

static int servicio(int una, int sin_poner, int confirma)
{
	int primera = 1, sondeo = sondeo_min, i, sin_red = 0, rechazado = 0;
	int mayoria = n_servidores / 2 + 1;
	int64_t salto_antes = 0, compilado = compilado_ns();
	struct sigaction sa;

	memset(&sa, 0, sizeof sa);
	sa.sa_handler = al_term;
	sigaction(SIGTERM, &sa, 0);
	sigaction(SIGINT, &sa, 0);
	signal(SIGPIPE, SIG_IGN);
	if (!una && geteuid() != 0 && !prueba) {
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
	printf(" (puerto %d); sondeo de %d a %d s; el hijo de la red, como «hora» (uid %d)%s\n", puerto, sondeo_min, sondeo_max, UID_HORA,
	       prueba ? "; PRUEBA: el reloj no se toca" : "");
	while (!acabar) {
		struct ronda_r rr;
		char porque[200], t1[40], t2[40], tx[200];
		const char *hecho = "nada";
		int r = pide(&rr, porque, sizeof porque);
		if (r < 0) {
			if (acabar)
				break;
			printf("horad: el hijo de la red no contesta: se acaba (el gestor lo vuelve a arrancar)\n");
			return 1;
		}
		if (rr.kods[0])
			printf("horad: KoD (el servidor no quiere contestar): %s; %s\n", rr.kods,
			       rr.rate ? "se le pregunta menos (y el sondeo, el más largo)" : "a ese no se le pregunta más en un día");
		if (r == 0) {
			printf("horad: sin hora de la red: %s\n", porque);
			if (una)
				return 3;
			/* (al arrancar puede no haber red aún: las primeras, antes) */
			if (primera && ++sin_red <= 6 && !rr.rate) {
				int64_t fin = mono_ns() + (int64_t)(sondeo_min < 10 ? sondeo_min : 10) * SEG;
				while (!acabar && mono_ns() < fin)
					usleep(prueba ? 100000 : 500000);
				continue;
			}
			/* (sin respuesta, no se insiste: el sondeo se dobla) */
			sondeo = sondeo * 2 > sondeo_max ? sondeo_max : sondeo * 2;
			salto_antes = 0;
		} else {
			int e, nc = coinciden(&rr, &e);
			struct muestra *m = &rr.m[e];
			int64_t off = m->off, a = off < 0 ? -off : off, ahora = real_ns();
			int razonable = ahora >= compilado && ahora - compilado < 20 * 365 * DIA;
			ms_texto(t1, sizeof t1, off);
			ms_texto(t2, sizeof t2, m->rtt);
			rechazado = 0;
			if (sin_poner)
				hecho = "sin tocar la hora (-n)";
			else if (a <= SEG / 2) {
				hecho = suave(off) == 0 ? "corrección suave" : "no se deja corregir";
				salto_antes = 0;
			} else if (compilado && ahora + off < compilado) {
				/* (nunca a antes de la fecha de compilación: eso es mentira seguro) */
				hecho = "NO SE TOCA: sería antes de la fecha en que se compiló HORAD";
				salto_antes = 0;
				rechazado = 1;
			} else if (nc * 2 < rr.nm) {
				snprintf(tx, sizeof tx, "NO SE TOCA: no coinciden ni la mitad de los que contestan (%d de %d)", nc, rr.nm);
				hecho = tx;
				salto_antes = 0;
				rechazado = 1;
			} else if (a > HORA && nc < mayoria) {
				snprintf(tx, sizeof tx, "NO SE TOCA: más de 1 h y solo lo dicen %d de %d servidores (hace falta la mayoría, %d)", nc, n_servidores,
					 mayoria);
				hecho = tx;
				salto_antes = 0;
				rechazado = 1;
			} else if (a > SIN_CONFIRMAR && razonable && !confirma) {
				hecho = "NO SE TOCA: más de 30 días con el reloj del equipo en una fecha razonable; si es así de verdad, en la consola: "
					"ADMIN HORAD --una --confirma";
				salto_antes = 0;
				rechazado = 1;
			} else if (salto_antes && ((salto_antes > 0) == (off > 0)) && (salto_antes - off < SEG && off - salto_antes < SEG)) {
				hecho = salta(off) == 0 ? (confirma ? "puesta en hora de golpe (dos rondas seguidas lo dicen; confirmado en la consola)"
							: primera ? "puesta en hora de golpe (dos rondas seguidas lo dicen)"
								  : "PUESTA EN HORA DE GOLPE (dos rondas seguidas lo dicen)")
							: "no se deja poner en hora";
				salto_antes = 0;
				primera = 0;
			} else {
				/* (una respuesta sola no mueve el reloj de golpe: otra ronda) */
				hecho = primera ? "se va más de 0,5 s: otra ronda para creérselo" : "SE VA MÁS DE 0,5 s: otra ronda para creérselo";
				salto_antes = off;
			}
			if (rr.nm > 1)
				snprintf(t2 + strlen(t2), sizeof t2 - strlen(t2), "; coinciden %d de %d", nc, rr.nm);
			printf("horad: %s (%s), estrato %d: desfase %s, ida y vuelta %s; %s\n", m->nombre, m->ip, m->estrato, t1, t2, hecho);
			if (!salto_antes && !rechazado)
				primera = 0;
			if (una && !salto_antes)
				return rechazado ? 4 : 0;
			if (a < 50000000 && !salto_antes)
				sondeo = sondeo * 2 > sondeo_max ? sondeo_max : sondeo * 2;
			else
				sondeo = sondeo_min;
		}
		/* con un KoD RATE, el sondeo más largo */
		if (rr.rate)
			sondeo = sondeo_max;
		/* a esperar (despierta con SIGTERM) */
		{
			int64_t fin = mono_ns() + (int64_t)(salto_antes ? (primera ? (sondeo_min < 10 ? sondeo_min : 10) : sondeo_min) : sondeo) * SEG;
			while (!acabar && mono_ns() < fin) {
				int st;
				if (waitpid(pid_hijo, &st, WNOHANG) == pid_hijo) {
					printf("horad: el hijo de la red ha acabado: se acaba (el gestor lo vuelve a arrancar)\n");
					return 1;
				}
				usleep(prueba ? 100000 : 500000);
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
	prueba = getenv("HISPA_HORA_PRUEBA") != 0;
	lee_conf();
	if (argc >= 2 && !strcmp(argv[1], "--servicio"))
		return servicio(0, 0, 0);
	if (argc >= 2 && !strcmp(argv[1], "--una")) {
		int n = 0, c = 0;
		for (i = 2; i < argc; i++) {
			if (!strcmp(argv[i], "-n"))
				n = 1;
			else if (!strcmp(argv[i], "--confirma"))
				c = 1;
		}
		if (!n && geteuid() != 0 && !prueba) {
			printf("HORAD: para poner la hora hace falta ser administrador (o «HORAD --una -n», solo mirar)\n");
			return 1;
		}
		return servicio(1, n, c && !n);
	}
	printf("HORAD, la hora por la red de Hispa-Servidor (el servicio «hora»).\n  Servidores:");
	for (i = 0; i < n_servidores; i++)
		printf(" %s", servidores[i]);
	printf(" (puerto %d)\n  Sondeo: de %d a %d s\n  Se cambia en /casa/.hispa/hora.txt (servidores=a,b,c).\n"
	       "  HORAD --una -n           una consulta, sin tocar la hora\n"
	       "  ADMIN HORAD --una --confirma   ponerla aunque sea un salto de más de 30 días\n"
	       "  SERVICIO estado hora     cómo va; SERVICIO registro hora: lo que ha hecho\n", puerto, sondeo_min, sondeo_max);
	return 0;
}
