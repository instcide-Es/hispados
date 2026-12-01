/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/seguridad/pruebas/mseg.c - Hispa-64, tanda 7: MSEG, la
 * prueba de lo del núcleo para la seguridad (docs/64/HISPA-64.md, sección 45):
 *   MSEG tun          /dev/net/tun: la interfaz, su IP, un ping de ida y vuelta
 *                     por el túnel, UDP de ida y de vuelta, el SYN de TCP que
 *                     sale, los nombres en /etc/hosts; al cerrar, sin enlace
 *   MSEG cortafuegos  /dev/cortafuegos con el túnel «normal»: el ping (sí y
 *                     no), un SYN a un puerto que escucha (no; abierto, sí),
 *                     UDP que no se ha pedido (no) y la respuesta a lo que ha
 *                     salido (sí); lo que dice al leerlo; uid 1000 no lo cambia
 *   MSEG escudo       /dev/escudo: el aviso de un archivo escrito y cerrado, el
 *                     de uno renombrado, el de ejecutar (con «no»: EACCES; con
 *                     «si», corre; sin respuesta en 3 s, corre); un segundo
 *                     lector, EBUSY
 * Dice «MSEG: todo bien (N pruebas)» y acaba con 0, o lo que falla y 1.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define TUNSETIFF 0x400454CA
#define TUNHISPAIP 0x54E0
#define TUNHISPANOMBRES 0x54E1
#define TUNHISPARUTAS 0x54E2
#define IFF_TUN 1
#define IFF_NO_PI 0x1000

static int bien, mal;

static void mira(int c, const char *que)
{
	if (c) {
		bien++;
		printf("  %s\n", que);
	} else {
		mal++;
		printf("  MAL: %s (errno %d)\n", que, errno);
	}
	fflush(stdout);
}

static unsigned short suma(const void *d, int n, unsigned s)
{
	const unsigned char *p = d;
	while (n > 1) {
		s += p[0] << 8 | p[1];
		p += 2;
		n -= 2;
	}
	if (n)
		s += p[0] << 8;
	while (s >> 16)
		s = (s & 0xFFFF) + (s >> 16);
	return ~s & 0xFFFF;
}

/* la cabecera de IPv4 (20) en p, con su suma */
static void cab_ip(unsigned char *p, int total, int proto, const char *de, const char *a)
{
	struct in_addr x;
	unsigned short s;
	memset(p, 0, 20);
	p[0] = 0x45;
	p[2] = total >> 8, p[3] = total;
	p[6] = 0x40;
	p[8] = 64;
	p[9] = proto;
	inet_pton(AF_INET, de, &x);
	memcpy(p + 12, &x, 4);
	inet_pton(AF_INET, a, &x);
	memcpy(p + 16, &x, 4);
	s = suma(p, 20, 0);
	p[10] = s >> 8, p[11] = s;
}

/* la suma de TCP o UDP (con la pseudo-cabecera) */
static void suma_l4(unsigned char *p, int lh, int proto, int off)
{
	unsigned s = 0;
	int n = (p[2] << 8 | p[3]) - lh, i;
	unsigned short r;
	for (i = 12; i < 20; i += 2)
		s += p[i] << 8 | p[i + 1];
	s += proto + n;
	p[lh + off] = p[lh + off + 1] = 0;
	r = suma(p + lh, n, s);
	if (proto == 17 && r == 0)
		r = 0xFFFF;
	p[lh + off] = r >> 8, p[lh + off + 1] = r;
}

static int abre_tun(char *nombre)
{
	unsigned char q[40];
	int f = open("/dev/net/tun", O_RDWR | O_CLOEXEC);
	if (f < 0)
		return -1;
	memset(q, 0, sizeof q);
	q[16] = IFF_TUN;
	q[17] = IFF_NO_PI >> 8;
	if (ioctl(f, TUNSETIFF, q) < 0) {
		close(f);
		return -1;
	}
	memcpy(nombre, q, 16);
	nombre[15] = 0;
	return f;
}

static int pon_ip(int f, const char *ip, int bits)
{
	struct { unsigned ip, bits, mtu; } a;
	struct in_addr x;
	inet_pton(AF_INET, ip, &x);
	a.ip = x.s_addr;
	a.bits = bits;
	a.mtu = 1420;
	return ioctl(f, TUNHISPAIP, &a);
}

/* un paquete del túnel (hasta ms): su largo, o 0 */
static int lee_tun(int f, unsigned char *d, int cabe, int ms)
{
	struct pollfd p = { f, POLLIN, 0 };
	int r;
	if (poll(&p, 1, ms) <= 0)
		return 0;
	r = read(f, d, cabe);
	return r > 0 ? r : 0;
}

/* el primero de proto (y, si tipo >= 0, ese tipo de ICMP) que salga en ms */
static int espera_tun(int f, unsigned char *d, int proto, int tipo, int ms)
{
	struct timespec t0, t1;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	for (;;) {
		int n, pasa;
		clock_gettime(CLOCK_MONOTONIC, &t1);
		pasa = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000;
		if (pasa >= ms)
			return 0;
		n = lee_tun(f, d, 2000, ms - pasa);
		if (n >= 20 && d[9] == proto && (tipo < 0 || d[20] == tipo))
			return n;
	}
}

/* el primer segmento de TCP hacia el puerto «a_p» de 10.77.0.2 (los SYN y ACK
 * de antes, que se repiten porque nadie los confirma, no cuentan) */
static int espera_tcp_a(int f, unsigned char *d, int a_p, int ms)
{
	struct timespec t0, t1;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	for (;;) {
		int pasa, n;
		clock_gettime(CLOCK_MONOTONIC, &t1);
		pasa = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000;
		if (pasa >= ms)
			return 0;
		n = espera_tun(f, d, 6, -1, ms - pasa);
		if (n >= 40 && (d[22] << 8 | d[23]) == a_p)
			return n;
	}
}

static int eco(int f, int id, unsigned char *r)
{
	unsigned char p[64];
	memset(p, 0, sizeof p);
	cab_ip(p, 20 + 8 + 16, 1, "10.77.0.2", "10.77.0.1");
	p[20] = 8;
	p[24] = id >> 8, p[25] = id;
	p[27] = 1;
	memcpy(p + 28, "hispa-64 tunel!!", 16);
	{
		unsigned short s = suma(p + 20, 24, 0);
		p[22] = s >> 8, p[23] = s;
	}
	if (write(f, p, 44) != 44)
		return -1;
	return espera_tun(f, r, 1, 0, 1500);
}

/* un SYN de 10.77.0.2:puerto_de al puerto_a de 10.77.0.1 */
static void syn(int f, int de_p, int a_p)
{
	unsigned char p[40];
	memset(p, 0, sizeof p);
	cab_ip(p, 40, 6, "10.77.0.2", "10.77.0.1");
	p[20] = de_p >> 8, p[21] = de_p;
	p[22] = a_p >> 8, p[23] = a_p;
	p[24] = 0x11, p[25] = 0x22, p[26] = 0x33, p[27] = 0x44;
	p[32] = 5 << 4;
	p[33] = 0x02;
	p[34] = 0xFF, p[35] = 0xFF;
	suma_l4(p, 20, 6, 16);
	write(f, p, 40);
}

static void udp_entra(int f, int de_p, int a_p, const char *txt)
{
	unsigned char p[200];
	int n = strlen(txt);
	memset(p, 0, sizeof p);
	cab_ip(p, 28 + n, 17, "10.77.0.2", "10.77.0.1");
	p[20] = de_p >> 8, p[21] = de_p;
	p[22] = a_p >> 8, p[23] = a_p;
	p[24] = (8 + n) >> 8, p[25] = 8 + n;
	memcpy(p + 28, txt, n);
	suma_l4(p, 20, 17, 6);
	write(f, p, 28 + n);
}

static int udp_recibe(int s, char *d, int cabe, int ms)
{
	struct pollfd p = { s, POLLIN, 0 };
	int n;
	if (poll(&p, 1, ms) <= 0)
		return -1;
	n = recv(s, d, cabe - 1, 0);
	if (n >= 0)
		d[n] = 0;
	return n;
}

static int udp_sock(int puerto)
{
	struct sockaddr_in a;
	int s = socket(AF_INET, SOCK_DGRAM, 0);
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(puerto);
	inet_pton(AF_INET, "10.77.0.1", &a.sin_addr);
	bind(s, (struct sockaddr *)&a, sizeof a);
	return s;
}

static int lee_todo(const char *ruta, char *d, int cabe)
{
	int f = open(ruta, O_RDONLY), n, t = 0;
	if (f < 0)
		return -1;
	while (t < cabe - 1 && (n = read(f, d + t, cabe - 1 - t)) > 0)
		t += n;
	close(f);
	d[t] = 0;
	return t;
}

static int prueba_tun(void)
{
	char nombre[16], t[4096];
	unsigned char r[2048];
	int f = abre_tun(nombre), n, s;
	struct sockaddr_in a;
	const char *nom = "portatil 100.64.0.7\nservidor-casa 100.64.0.9\nmal 999.1.1.1\n";
	struct { const char *p; unsigned long n; } q = { nom, strlen(nom) };

	mira(f >= 0, "/dev/net/tun: TUNSETIFF da una interfaz");
	if (f < 0)
		return 1;
	mira(!strcmp(nombre, "tun0"), "se llama tun0");
	mira(pon_ip(f, "10.77.0.1", 24) == 0, "TUNHISPAIP: 10.77.0.1/24");
	/* el ping de ida y vuelta: la pila contesta por el túnel */
	n = eco(f, 0x4242, r);
	mira(n == 44 && r[20] == 0 && !memcmp(r + 28, "hispa-64 tunel!!", 16) && r[12] == 10 && r[15] == 1 && r[19] == 2,
	     "un ping al túnel (10.77.0.2 -> 10.77.0.1): la respuesta sale por él, con lo mismo dentro");
	/* UDP que entra */
	s = udp_sock(5000);
	udp_entra(f, 4000, 5000, "hola por el tunel");
	n = udp_recibe(s, (char *)r, sizeof r, 1500);
	mira(n == 17 && !strcmp((char *)r, "hola por el tunel"), "UDP que entra por el túnel: lo recibe el socket del puerto 5000");
	/* UDP que sale */
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(4000);
	inet_pton(AF_INET, "10.77.0.2", &a.sin_addr);
	sendto(s, "y de vuelta", 11, 0, (struct sockaddr *)&a, sizeof a);
	n = espera_tun(f, r, 17, -1, 1500);
	mira(n == 39 && r[22] == 0x0F && r[23] == 0xA0 && !memcmp(r + 28, "y de vuelta", 11), "UDP que sale hacia 10.77.0.2:4000: el paquete, por el túnel");
	close(s);
	/* TCP: el SYN de un connect hacia el otro lado */
	s = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
	a.sin_port = htons(80);
	connect(s, (struct sockaddr *)&a, sizeof a);
	n = espera_tun(f, r, 6, -1, 1500);
	mira(n >= 40 && r[22] == 0 && r[23] == 80 && (r[33] & 0x12) == 0x02, "connect a 10.77.0.2:80: el SYN sale por el túnel");
	close(s);
	/* las redes de más (TUNHISPARUTAS): 10.88.0.0/16 por el túnel */
	{
		struct in_addr x;
		unsigned ru[2];
		struct { const void *d; unsigned long n; } qr = { ru, 1 };
		inet_pton(AF_INET, "10.88.0.0", &x);
		ru[0] = x.s_addr;
		inet_pton(AF_INET, "255.255.0.0", &x);
		ru[1] = x.s_addr;
		mira(ioctl(f, TUNHISPARUTAS, &qr) == 1, "TUNHISPARUTAS: 10.88.0.0/16 por el túnel");
		s = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
		a.sin_port = htons(443);
		inet_pton(AF_INET, "10.88.7.9", &a.sin_addr);
		connect(s, (struct sockaddr *)&a, sizeof a);
		n = espera_tun(f, r, 6, -1, 1500);
		mira(n >= 40 && r[16] == 10 && r[17] == 88 && r[18] == 7 && r[19] == 9 && r[12] == 10 && r[15] == 1,
		     "connect a 10.88.7.9:443 (fuera de su subred): el SYN sale por el túnel, desde 10.77.0.1");
		close(s);
	}
	/* los nombres, en /etc/hosts */
	mira(ioctl(f, TUNHISPANOMBRES, &q) == 2, "TUNHISPANOMBRES: dos nombres buenos (y uno malo, fuera)");
	lee_todo("/etc/hosts", t, sizeof t);
	mira(strstr(t, "100.64.0.7\tportatil\n") && strstr(t, "100.64.0.9\tservidor-casa\n") && !strstr(t, "mal"), "/etc/hosts los tiene");
	{
		struct { unsigned ip, bits, mtu; } m = { 0, 0, 0 };
		mira(ioctl(f, TUNHISPAIP, &m) < 0 && errno == EINVAL, "TUNHISPAIP con 0 bits: EINVAL");
	}
	/* otro a la vez: tun1 */
	{
		char n2[16];
		int g = abre_tun(n2);
		mira(g >= 0 && !strcmp(n2, "tun1"), "otro a la vez: tun1");
		if (g >= 0)
			close(g);
	}
	lee_todo("/proc/net/dev", t, sizeof t);
	mira(strstr(t, "tun0:") != 0, "/proc/net/dev con tun0");
	close(f);
	lee_todo("/etc/hosts", t, sizeof t);
	mira(!strstr(t, "portatil"), "al cerrarlo, los nombres ya no están");
	f = abre_tun(nombre);
	mira(f >= 0 && !strcmp(nombre, "tun0"), "abierto otra vez: tun0 de nuevo (el mismo hueco)");
	if (f >= 0)
		close(f);
	return 0;
}

static int escribe_cf(const char *t)
{
	int f = open("/dev/cortafuegos", O_WRONLY), r;
	if (f < 0)
		return -1;
	r = write(f, t, strlen(t));
	close(f);
	return r == (int)strlen(t) ? 0 : -1;
}

static int prueba_cortafuegos(void)
{
	char nombre[16], t[4096];
	unsigned char r[2048];
	int f = abre_tun(nombre), n, s, l;
	struct sockaddr_in a;

	if (f < 0 || pon_ip(f, "10.77.0.1", 24) < 0) {
		mira(0, "el túnel para la prueba");
		return 1;
	}
	mira(escribe_cf("borrar\nactivo=si\ntunel=normal\nping=no\n") == 0, "/dev/cortafuegos: activo=si, tunel=normal, ping=no");
	mira(eco(f, 1, r) == 0, "el ping no pasa");
	mira(escribe_cf("ping=si\n") == 0 && eco(f, 2, r) == 44, "con ping=si, sí");
	/* TCP: alguien escucha en el 7000 */
	l = socket(AF_INET, SOCK_STREAM, 0);
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(7000);
	bind(l, (struct sockaddr *)&a, sizeof a);
	listen(l, 4);
	syn(f, 40001, 7000);
	n = espera_tcp_a(f, r, 40001, 1200);
	mira(n == 0, "un SYN al puerto 7000 (escucha, sin regla): no pasa (ni RST)");
	mira(escribe_cf("abrir=7000/tcp:tunel\n") == 0, "abrir=7000/tcp:tunel");
	syn(f, 40002, 7000);
	n = espera_tcp_a(f, r, 40002, 1500);
	mira(n >= 40 && (r[33] & 0x12) == 0x12, "con la regla, el SYN pasa: SYN y ACK por el túnel");
	mira(escribe_cf("abrir=7000/tcp:local\n") == 0, "la regla, cambiada a «local» (10.77.0.2 es de la misma subred)");
	syn(f, 40003, 7000);
	n = espera_tcp_a(f, r, 40003, 1500);
	mira(n >= 40 && (r[33] & 0x12) == 0x12, "«local», de la misma subred: pasa");
	mira(escribe_cf("cerrar=7000/tcp\n") == 0, "cerrar=7000/tcp");
	syn(f, 40004, 7000);
	mira(espera_tcp_a(f, r, 40004, 1000) == 0, "cerrado otra vez: no pasa");
	close(l);
	/* UDP: lo no pedido, no; la respuesta a lo que ha salido, sí */
	s = udp_sock(5001);
	udp_entra(f, 4001, 5001, "no pedido");
	mira(udp_recibe(s, (char *)r, sizeof r, 1000) < 0, "UDP que nadie ha pedido al 5001: no pasa");
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(4001);
	inet_pton(AF_INET, "10.77.0.2", &a.sin_addr);
	sendto(s, "pregunta", 8, 0, (struct sockaddr *)&a, sizeof a);
	espera_tun(f, r, 17, -1, 1000);
	udp_entra(f, 4001, 5001, "respuesta");
	n = udp_recibe(s, (char *)r, sizeof r, 1500);
	mira(n == 9 && !strcmp((char *)r, "respuesta"), "la respuesta a lo que ha salido (de 10.77.0.2:4001): pasa");
	udp_entra(f, 4002, 5001, "de otro puerto");
	mira(udp_recibe(s, (char *)r, sizeof r, 1000) < 0, "lo mismo desde otro puerto: no pasa");
	close(s);
	/* lo que dice */
	lee_todo("/dev/cortafuegos", t, sizeof t);
	mira(strstr(t, "activo=si\n") && strstr(t, "ping=si\n") && strstr(t, "tunel=normal\n") && strstr(t, "bloqueado=") && strstr(t, "udp 10.77.0.2:4002>5001 tun0"),
	     "leerlo: activo, ping, tunel y los últimos bloqueados (udp 10.77.0.2:4002>5001 tun0)");
	printf("%s", t);
	mira(escribe_cf("abrir=99999/tcp\n") < 0 && errno == EINVAL, "una regla mal: EINVAL");
	/* como uid 1000: leer sí, cambiarlo no */
	{
		pid_t h = fork();
		int e;
		if (!h) {
			int ok = 1;
			if (setresuid(1000, 1000, 1000) < 0)
				_exit(3);
			if (open("/dev/cortafuegos", O_WRONLY) >= 0 || errno != EACCES)
				ok = 0;
			if (open("/dev/cortafuegos", O_RDONLY) < 0)
				ok = 0;
			if (open("/dev/net/tun", O_RDWR) >= 0 || errno != EPERM)
				ok = 0;
			_exit(ok ? 0 : 2);
		}
		waitpid(h, &e, 0);
		mira(WIFEXITED(e) && WEXITSTATUS(e) == 0, "como uid 1000: leerlo sí; cambiarlo, EACCES; /dev/net/tun, EPERM");
	}
	/* con el túnel de confianza, todo */
	mira(escribe_cf("tunel=confia\nping=no\n") == 0 && eco(f, 3, r) == 44, "tunel=confia: lo del túnel pasa (también el ping, con ping=no)");
	escribe_cf("activo=no\nping=si\nborrar\n");
	close(f);
	return 0;
}

/* /dev/escudo */
static int linea(int f, char *d, int cabe, int ms)
{
	static char resto[8192];
	static int nr;
	for (;;) {
		char *z = memchr(resto, '\n', nr);
		struct pollfd p = { f, POLLIN, 0 };
		int n;
		if (z) {
			int k = z - resto + 1;
			if (k >= cabe)
				k = cabe - 1;
			memcpy(d, resto, k);
			d[k] = 0;
			memmove(resto, z + 1, nr - (z - resto + 1));
			nr -= z - resto + 1;
			return k;
		}
		if (poll(&p, 1, ms) <= 0)
			return 0;
		n = read(f, resto + nr, sizeof resto - nr);
		if (n <= 0)
			return 0;
		nr += n;
	}
}

static int busca_linea(int f, char tipo, const char *ruta, char *d, int ms)
{
	struct timespec t0, t1;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	for (;;) {
		int pasa;
		clock_gettime(CLOCK_MONOTONIC, &t1);
		pasa = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000;
		if (pasa >= ms || !linea(f, d, 600, ms - pasa))
			return 0;
		if (d[0] == tipo && strstr(d, ruta))
			return 1;
	}
}

static int copia(const char *de, const char *a)
{
	char b[65536];
	int f = open(de, O_RDONLY), g, n;
	if (f < 0)
		return -1;
	g = open(a, O_WRONLY | O_CREAT | O_TRUNC, 0755);
	if (g < 0) {
		close(f);
		return -1;
	}
	while ((n = read(f, b, sizeof b)) > 0)
		write(g, b, n);
	close(f);
	close(g);
	return 0;
}

/* el lector: un hijo (lo de él y sus hijos no se avisa); contesta a los X
 * según «resp» (s, n o nada) y escribe por la tubería lo que ha visto */
static int prueba_escudo(void)
{
	int tub[2], tub2[2], e;
	pid_t lec;
	char l[700];

	pipe(tub);
	pipe(tub2);
	lec = fork();
	if (!lec) {
		int f = open("/dev/escudo", O_RDWR | O_CLOEXEC), k;
		char d[700], orden;
		close(tub[0]);
		close(tub2[1]);
		if (f < 0) {
			dprintf(tub[1], "MAL no se abre /dev/escudo (errno %d)\n", errno);
			_exit(1);
		}
		write(f, "veredicto=si\n", 13);
		dprintf(tub[1], "listo\n");
		/* las órdenes del padre: «e RUTA» espera una E; «x RUTA s|n|-» una X y contesta */
		for (;;) {
			char ruta[300], resp[8];
			int n = 0;
			char c;
			while (n < (int)sizeof d - 1 && read(tub2[0], &c, 1) == 1 && c != '\n')
				d[n++] = c;
			d[n] = 0;
			if (!n)
				break;
			resp[0] = 0;
			if (sscanf(d, "%c %299s %7s", &orden, ruta, resp) < 2)
				break;
			if (!busca_linea(f, orden == 'e' ? 'E' : 'X', ruta, l, 5000)) {
				dprintf(tub[1], "nada %c %s\n", orden, ruta);
				continue;
			}
			if (orden == 'x' && resp[0] != '-') {
				unsigned long id = strtoul(l + 2, 0, 10);
				dprintf(f, "%s %lu\n", resp[0] == 's' ? "si" : "no", id);
			}
			k = strlen(l);
			if (k && l[k - 1] == '\n')
				l[k - 1] = 0;
			dprintf(tub[1], "visto %s\n", l);
		}
		close(f);
		_exit(0);
	}
	close(tub[1]);
	close(tub2[0]);
	{
		char d[700];
		int n = 0;
		char c;
		while (n < (int)sizeof d - 1 && read(tub[0], &c, 1) == 1 && c != '\n')
			d[n++] = c;
		d[n] = 0;
		mira(!strcmp(d, "listo"), "/dev/escudo, abierto por un lector (con «veredicto=si»)");
		if (strcmp(d, "listo"))
			return 1;
	}
	/* un segundo lector: EBUSY */
	{
		int g = open("/dev/escudo", O_RDWR);
		mira(g < 0 && errno == EBUSY, "un segundo lector: EBUSY");
		if (g >= 0)
			close(g);
	}
#define PIDE(...) dprintf(tub2[1], __VA_ARGS__)
#define RESPUESTA(d) do { int n_ = 0; char c_; while (n_ < (int)sizeof(d) - 1 && read(tub[0], &c_, 1) == 1 && c_ != '\n') (d)[n_++] = c_; (d)[n_] = 0; } while (0)
	{
		char d[700];
		pid_t h;
		struct timespec t0, t1;
		long ms;
		/* E: un archivo escrito y cerrado */
		PIDE("e /tmp/mseg-prog\n");
		copia("/MHOLA", "/tmp/mseg-prog");
		RESPUESTA(d);
		mira(!strncmp(d, "visto E 0 ", 10) && strstr(d, " /tmp/mseg-prog"), "escribir y cerrar /tmp/mseg-prog: «E 0 PID UID /tmp/mseg-prog»");
		printf("    (%s)\n", d + 6);
		/* E: renombrado */
		PIDE("e /tmp/mseg-otro\n");
		copia("/SALUDO.TXT", "/tmp/mseg.part");
		rename("/tmp/mseg.part", "/tmp/mseg-otro");
		RESPUESTA(d);
		mira(!strncmp(d, "visto E 0 ", 10) && strstr(d, "/tmp/mseg-otro"), "renombrar «.part» a /tmp/mseg-otro: su aviso, con el nombre nuevo");
		/* X con «no»: EACCES */
		PIDE("x /tmp/mseg-prog n\n");
		h = fork();
		if (!h) {
			execl("/tmp/mseg-prog", "/tmp/mseg-prog", (char *)0);
			_exit(errno == EACCES ? 77 : 78);
		}
		waitpid(h, &e, 0);
		RESPUESTA(d);
		mira(!strncmp(d, "visto X ", 8) && WIFEXITED(e) && WEXITSTATUS(e) == 77, "ejecutar /tmp/mseg-prog con «no»: execve da EACCES");
		/* X con «si»: corre */
		PIDE("x /tmp/mseg-prog s\n");
		h = fork();
		if (!h) {
			int z = open("/dev/null", O_WRONLY);
			dup2(z, 1);
			dup2(z, 2);
			execl("/tmp/mseg-prog", "/tmp/mseg-prog", (char *)0);
			_exit(78);
		}
		waitpid(h, &e, 0);
		RESPUESTA(d);
		mira(!strncmp(d, "visto X ", 8) && WIFEXITED(e) && WEXITSTATUS(e) != 78 && WEXITSTATUS(e) != 77, "con «si», corre (el programa acaba solo, no lo para execve)");
		/* X sin respuesta: a los 3 s, corre */
		PIDE("x /tmp/mseg-prog -\n");
		clock_gettime(CLOCK_MONOTONIC, &t0);
		h = fork();
		if (!h) {
			int z = open("/dev/null", O_WRONLY);
			dup2(z, 1);
			dup2(z, 2);
			execl("/tmp/mseg-prog", "/tmp/mseg-prog", (char *)0);
			_exit(78);
		}
		waitpid(h, &e, 0);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		ms = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000;
		RESPUESTA(d);
		mira(WIFEXITED(e) && WEXITSTATUS(e) != 78 && WEXITSTATUS(e) != 77 && ms >= 2900 && ms < 6000, "sin respuesta: corre a los 3 s");
		printf("    (%ld ms)\n", ms);
		/* lo de la unidad, sin aviso: /MHOLA corre enseguida */
		clock_gettime(CLOCK_MONOTONIC, &t0);
		h = fork();
		if (!h) {
			int z = open("/dev/null", O_WRONLY);
			dup2(z, 1);
			dup2(z, 2);
			execl("/MHOLA", "/MHOLA", (char *)0);
			_exit(78);
		}
		waitpid(h, &e, 0);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		ms = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000;
		mira(WIFEXITED(e) && WEXITSTATUS(e) != 78 && ms < 2000, "lo de la unidad (/MHOLA) corre sin esperar al lector");
	}
	close(tub2[1]);
	waitpid(lec, &e, 0);
	{
		int g = open("/dev/escudo", O_RDWR);
		mira(g >= 0, "el lector se ha ido: otro puede abrirlo");
		if (g >= 0)
			close(g);
	}
	unlink("/tmp/mseg-prog");
	unlink("/tmp/mseg-otro");
	return 0;
}

/* MSEG udp PUERTO SEGUNDOS: ¿llega algo por UDP a ese puerto (de fuera, por
 * la tarjeta)? 0 si llega, 1 si no */
static int espera_udp(int puerto, int seg)
{
	struct sockaddr_in a;
	char d[600];
	int s = socket(AF_INET, SOCK_DGRAM, 0), n;
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(puerto);
	if (bind(s, (struct sockaddr *)&a, sizeof a) < 0) {
		printf("MSEG udp: no se liga el puerto %d (errno %d)\n", puerto, errno);
		return 2;
	}
	printf("MSEG udp: esperando en el puerto %d (%d s)\n", puerto, seg);
	n = udp_recibe(s, d, sizeof d, seg * 1000);
	close(s);
	if (n < 0) {
		printf("MSEG udp: al puerto %d no ha llegado nada en %d s\n", puerto, seg);
		return 1;
	}
	printf("MSEG udp: al puerto %d ha llegado «%s»\n", puerto, d);
	return 0;
}

int main(int argc, char **argv)
{
	signal(SIGPIPE, SIG_IGN);
	setvbuf(stdout, 0, _IOLBF, 0);
	if (argc < 2) {
		printf("uso: MSEG tun|cortafuegos|escudo\n");
		return 2;
	}
	if (!strcmp(argv[1], "udp") && argc > 3)
		return espera_udp(atoi(argv[2]), atoi(argv[3]));
	/* MSEG nombre NOMBRE SEGUNDOS: espera a que NOMBRE esté en /etc/hosts (Tailscale) */
	if (!strcmp(argv[1], "nombre") && argc > 3) {
		char t[8192], b[100];
		int k, seg = atoi(argv[3]);
		snprintf(b, sizeof b, "\t%s\n", argv[2]);
		for (k = 0; k < seg * 2; k++) {
			if (lee_todo("/etc/hosts", t, sizeof t) > 0 && strstr(t, b)) {
				printf("MSEG nombre: «%s» está en /etc/hosts (a los %d,%d s)\n", argv[2], k / 2, k % 2 * 5);
				return 0;
			}
			usleep(500000);
		}
		printf("MSEG nombre: «%s» no está en /etc/hosts después de %d s\n", argv[2], seg);
		return 1;
	}
	printf("MSEG %s:\n", argv[1]);
	if (!strcmp(argv[1], "tun"))
		prueba_tun();
	else if (!strcmp(argv[1], "cortafuegos"))
		prueba_cortafuegos();
	else if (!strcmp(argv[1], "escudo"))
		prueba_escudo();
	else {
		printf("MSEG: ¿%s?\n", argv[1]);
		return 2;
	}
	if (mal) {
		printf("MSEG %s: %d bien, %d MAL\n", argv[1], bien, mal);
		return 1;
	}
	printf("MSEG %s: todo bien (%d pruebas)\n", argv[1], bien);
	return 0;
}
