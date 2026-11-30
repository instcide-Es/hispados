/* hispa_posix.c - Hispa-64: las funciones h_* de hispa.h (la de 64) con POSIX
 * y musl: el registro (a la salida de errores, con el nombre del programa
 * delante), los archivos, el azar (getrandom), la red con sockets de verdad
 * y TLS 1.2 con BearSSL (terceros/bearssl) y las autoridades de siempre
 * (w32/tls/anclas.h). Es lo que hacía hispac/hispa.c en Hispa-Pentium por
 * las llamadas de su núcleo y los servicios RED.BIN y TLS.BIN.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <unistd.h>
#include <netdb.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include "hispa.h"
#include "bearssl.h"
#include "anclas.h"

u32 h_hz = 100;
char h_nombre_prog[16] = "c";
int h_registro_serie = 1;
#define CABE_REG 6000
char h_registro[CABE_REG];
u32 h_registro_largo;
char h_sistema = 'C';
u32 h_cab[8];
int h_tunel_espera_ms;
int h_cortado;
char h_args[600];
static char carpeta_datos[256];

/* las rutas de Pentium («\\») como las de aquí */
static const char *r64(const char *ruta, char *d, int cabe)
{
	int i;
	for (i = 0; ruta[i] && i < cabe - 1; i++)
		d[i] = ruta[i] == '\\' ? '/' : ruta[i];
	d[i] = 0;
	return d;
}

int vformatear(char *d, int cabe, const char *p, __builtin_va_list va)
{
	int n = vsnprintf(d, cabe, p, va);
	if (n < 0)
		n = 0;
	if (n >= cabe)
		n = cabe - 1;
	return n;
}

int formatear(char *d, int cabe, const char *p, ...)
{
	va_list va;
	int n;
	va_start(va, p);
	n = vformatear(d, cabe, p, va);
	va_end(va);
	return n;
}

static u64 ms_ahora(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (u64)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

u32 h_tics(void) { return (u32)(ms_ahora() / 10); }

void h_dormir(u32 t)
{
	struct timespec d = { t / 100, (long)(t % 100) * 10000000L };
	while (nanosleep(&d, &d) && errno == EINTR) ;
}

/* la fecha a la manera de FAT (lo que daba la llamada 15 de Pentium), en UTC */
u32 h64_sc(u32 n, u32 a, u32 b, u32 c)
{
	(void)b, (void)c;
	if (n == SC_DATO && a == DATO_HZ)
		return h_hz;
	if (n == SC_DATO && a == DATO_FECHA) {
		time_t t = time(0);
		struct tm m;
		gmtime_r(&t, &m);
		if (m.tm_year < 80)
			m.tm_year = 80;
		return (u32)((m.tm_year - 80) << 9 | (m.tm_mon + 1) << 5 | m.tm_mday) << 16 |
		       (u32)(m.tm_hour << 11 | m.tm_min << 5 | m.tm_sec / 2);
	}
	if (n == SC_DATO && a == DATO_VERSION)
		return 64;
	/* el nombre del equipo (ts.c: lo pide para su nombre en la red; «b» es un
	 * arreglo estático: los programas se enlazan sin PIE, por debajo de 4 GB) */
	if (n == SC_AJUSTES && a == 3 && b) {
		char *d = (char *)(uintptr_t)b;
		if (gethostname(d, 63) < 0 || !d[0] || !strcmp(d, "hispa-64"))
			strcpy(d, "hispa-64");
		d[63] = 0;
		return 0;
	}
	if (n == SC_ATENDER_CORTE)
		return 0;		/* (lo atiende h_inicia: SIGINT y SIGTERM) */
	if (n == SC_HUBO_CORTE) {
		int r = h_cortado;
		h_cortado = 0;
		return r;
	}
	return NO_VALE;
}

void h_salir(int codigo)
{
	fflush(stdout);
	_exit(codigo);
}

void h_escribe(const char *t)
{
	fputs(t, stdout);
	fflush(stdout);
}

void h_escribef(const char *f, ...)
{
	va_list va;
	va_start(va, f);
	vprintf(f, va);
	va_end(va);
	fflush(stdout);
}

void h_apunta(const char *f, ...)
{
	char l[400];
	va_list va;
	u32 n;

	va_start(va, f);
	n = vformatear(l, sizeof l, f, va);
	va_end(va);
	/* (lo de Pentium que dice su nombre: aquí, el de 64) */
	if (!strncmp(l, "Hispa-Pentium: ", 15)) {
		memmove(l + 10, l + 15, n - 15 + 1);
		memcpy(l, "Hispa-64: ", 10);
		n -= 5;
	}
	if (h_registro_largo + n + 2 > CABE_REG) {
		memmove(h_registro, h_registro + CABE_REG / 2, h_registro_largo - CABE_REG / 2);
		h_registro_largo -= CABE_REG / 2;
	}
	memcpy(h_registro + h_registro_largo, l, n);
	h_registro_largo += n;
	h_registro[h_registro_largo++] = '\r';
	h_registro[h_registro_largo++] = '\n';
	if (h_registro_serie)
		fprintf(stderr, "%s: %s\n", h_nombre_prog, l);
}

void *h_memoria(u32 n)
{
	return calloc(1, n ? n : 1);
}

static int minus(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

int h_es_ascii_igual(const char *a, const char *b)
{
	while (*a && minus((u8)*a) == minus((u8)*b))
		a++, b++;
	return *a == 0 && *b == 0;
}

int h_empieza(const char *t, const char *p)
{
	while (*p && minus((u8)*t) == minus((u8)*p))
		t++, p++;
	return *p == 0;
}

void h_copia(char *d, const char *o, int cabe)
{
	int i;
	for (i = 0; i < cabe - 1 && o[i]; i++)
		d[i] = o[i];
	d[i] = 0;
}

int h_hex(const u8 *d, int n, char *t)
{
	static const char x[] = "0123456789abcdef";
	int i;
	for (i = 0; i < n; i++) {
		t[2 * i] = x[d[i] >> 4];
		t[2 * i + 1] = x[d[i] & 15];
	}
	t[2 * n] = 0;
	return 2 * n;
}

static int cifra_hex(int c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

int h_de_hex(const char *t, u8 *d, int n)
{
	int i;
	for (i = 0; i < n; i++) {
		int a = cifra_hex((u8)t[2 * i]), b = a < 0 ? -1 : cifra_hex((u8)t[2 * i + 1]);
		if (a < 0 || b < 0)
			return 0;
		d[i] = a << 4 | b;
	}
	return 1;
}

static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int h_base64(const u8 *d, int n, char *t, int cabe)
{
	int i, k = 0;
	for (i = 0; i < n; i += 3) {
		u32 v = (u32)d[i] << 16 | (i + 1 < n ? (u32)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
		if (k + 5 > cabe)
			break;
		t[k++] = b64[v >> 18 & 63];
		t[k++] = b64[v >> 12 & 63];
		t[k++] = i + 1 < n ? b64[v >> 6 & 63] : '=';
		t[k++] = i + 2 < n ? b64[v & 63] : '=';
	}
	t[k] = 0;
	return k;
}

int h_de_base64(const char *t, int n, u8 *d, int cabe)
{
	u32 v = 0;
	int bits = 0, k = 0, i;
	for (i = 0; i < n; i++) {
		const char *p;
		if (t[i] == '=' || t[i] == '\r' || t[i] == '\n' || t[i] == ' ')
			continue;
		p = memchr(b64, t[i], 64);
		if (!p)
			return -1;
		v = v << 6 | (u32)(p - b64);
		bits += 6;
		if (bits >= 8) {
			bits -= 8;
			if (k >= cabe)
				return -1;
			d[k++] = v >> bits & 255;
		}
	}
	return k;
}

/* ---- los archivos ---- */
int h_lee_archivo(const char *ruta_, void *d, u32 cabe)
{
	char ruta[512];
	int f = open(r64(ruta_, ruta, sizeof ruta), O_RDONLY | O_CLOEXEC);
	u32 total = 0;
	if (f < 0)
		return -1;
	while (total < cabe) {
		ssize_t n = read(f, (u8 *)d + total, cabe - total);
		if (n < 0 && errno == EINTR)
			continue;
		if (n < 0) {
			close(f);
			return -1;
		}
		if (n == 0)
			break;
		total += n;
	}
	close(f);
	return total;
}

int h_escribe_archivo(const char *ruta_, const void *d, u32 n)
{
	char t[520], ruta[512];
	int f, bien = 1;
	u32 hecho = 0;
	r64(ruta_, ruta, sizeof ruta);
	snprintf(t, sizeof t, "%s.nue", ruta);
	f = open(t, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (f < 0)
		return -1;
	while (hecho < n) {
		ssize_t k = write(f, (const u8 *)d + hecho, n - hecho);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0) {
			bien = 0;
			break;
		}
		hecho += k;
	}
	if (fsync(f) < 0 && errno != EINVAL && errno != ENOSYS)
		bien = 0;
	close(f);
	if (!bien || rename(t, ruta) < 0) {
		unlink(t);
		return -1;
	}
	return 0;
}

int h_existe(const char *ruta_)
{
	char ruta[512];
	struct stat s;
	return stat(r64(ruta_, ruta, sizeof ruta), &s) == 0;
}

void h_carpeta(const char *ruta_)
{
	char ruta[512];
	mkdir(r64(ruta_, ruta, sizeof ruta), 0700);
}

/* ---- la carpeta de los datos (lo de \HISPA de Pentium) ---- */
void h_pon_carpeta(const char *c)
{
	snprintf(carpeta_datos, sizeof carpeta_datos, "%s", c);
}

void h_ruta(char *d, int cabe, const char *dentro)
{
	if (!carpeta_datos[0]) {
		const char *e = getenv("HISPA_DATOS");
		if (e && e[0])
			h_pon_carpeta(e);
		else if (access("/casa/.hispa", W_OK) == 0)
			h_pon_carpeta("/casa/.hispa");
		else {
			mkdir("/tmp/.hispa", 0700);
			h_pon_carpeta("/tmp/.hispa");
		}
	}
	snprintf(d, cabe, "%s/%s", carpeta_datos, dentro);
}

int h_argumentos(char *d, int cabe)
{
	h_copia(d, h_args, cabe);
	return strlen(d);
}

int h_ini(const char *t, const char *clave, char *valor, int cabe)
{
	int n = strlen(clave), i = 0;
	while (t[i]) {
		while (t[i] == ' ' || t[i] == '\t')
			i++;
		if (h_empieza(t + i, clave)) {
			int j = i + n, k = 0;
			while (t[j] == ' ' || t[j] == '\t')
				j++;
			if (t[j] == '=') {
				j++;
				while (t[j] == ' ' || t[j] == '\t')
					j++;
				while (t[j] && t[j] != '\r' && t[j] != '\n' && k < cabe - 1)
					valor[k++] = t[j++];
				while (k > 0 && (valor[k - 1] == ' ' || valor[k - 1] == '\t'))
					k--;
				valor[k] = 0;
				return 1;
			}
		}
		while (t[i] && t[i] != '\n')
			i++;
		if (t[i])
			i++;
	}
	return 0;
}

/* ---- el azar: el del núcleo (getrandom; en Hispa-64, ChaCha20 con RDSEED) ---- */
void h_azar(void *d, u32 n)
{
	u8 *p = d;
	while (n) {
		ssize_t k = getrandom(p, n, 0);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0) {
			/* (no debe pasar: sin azar no se sigue) */
			fprintf(stderr, "%s: sin azar del sistema (getrandom): se para\n", h_nombre_prog);
			_exit(70);
		}
		p += k;
		n -= k;
	}
}

void h_ruido(void) {}

static void al_cortar(int s)
{
	(void)s;
	h_cortado = 1;
}

void h_inicia(const char *nombre)
{
	struct sigaction a;
	h_copia(h_nombre_prog, nombre, sizeof h_nombre_prog);
	h_hz = 100;
	memset(&a, 0, sizeof a);
	a.sa_handler = al_cortar;
	sigaction(SIGINT, &a, 0);
	sigaction(SIGTERM, &a, 0);
	signal(SIGPIPE, SIG_IGN);
}

/* ---- lo de las ventanas de Pentium: en 64 no se llama (los programas de 64
 * tienen las suyas) ---- */
int h_hay_escritorio(void) { return 0; }
u32 h_ventana(const char *n, u32 a, u32 b) { (void)n, (void)a, (void)b; return NO_VALE; }
int h_suceso(u32 v, struct suceso *s, int e) { (void)v, (void)s, (void)e; return 0; }
void h_rectangulo(u32 v, int x, int y, int a, int b, u32 c) { (void)v, (void)x, (void)y, (void)a, (void)b, (void)c; }
void h_texto_fondo(u32 v, int x, int y, const char *t, int n, u32 a, u32 b) { (void)v, (void)x, (void)y, (void)t, (void)n, (void)a, (void)b; }
void h_titulo(u32 v, const char *t) { (void)v, (void)t; }
int h_437_de_unicode(u32 u) { return u < 128 ? (int)u : '?'; }

u32 h_tecla(int espera)
{
	unsigned char c;
	struct pollfd p = { 0, POLLIN, 0 };
	if (poll(&p, 1, espera ? -1 : 0) <= 0 || read(0, &c, 1) != 1)
		return 0;
	return c;
}

/* ---- el túnel (lo que en Pentium era la interfaz del túnel de RED.BIN):
 * /dev/net/tun de Hispa-64, con sus ioctl propios (tun64.cas) ---- */
#define TUNSETIFF 0x400454CA
#define TUNHISPAIP 0x54E0
#define TUNHISPANOMBRES 0x54E1
#define TUNHISPARUTAS 0x54E2
static int tun = -1;
static u32 tun_ip;

int h_tun_fd(void) { return tun; }

static int bits_de(u32 m)
{
	int b = 0;
	m = ntohl(m);
	while (m & 0x80000000u) {
		b++;
		m <<= 1;
	}
	return b;
}

static u32 pon_tunel(u32 ip, const u32 *r, u32 n)
{
	struct { u32 ip, bits, mtu; } a;
	struct { const void *d; unsigned long n; } q;
	if (tun < 0) {
		unsigned char f[40];
		tun = open("/dev/net/tun", O_RDWR | O_CLOEXEC | O_NONBLOCK);
		if (tun < 0) {
			h_apunta("no se abre /dev/net/tun: %s", strerror(errno));
			return NO_VALE;
		}
		memset(f, 0, sizeof f);
		f[16] = 1;		/* IFF_TUN */
		f[17] = 0x10;		/* IFF_NO_PI */
		if (ioctl(tun, TUNSETIFF, f) < 0) {
			h_apunta("TUNSETIFF: %s", strerror(errno));
			close(tun);
			tun = -1;
			return NO_VALE;
		}
		h_apunta("el túnel: %s", (char *)f);
	}
	a.ip = ip;
	a.bits = n ? bits_de(r[1]) : 32;
	if (!a.bits)
		a.bits = 32;
	a.mtu = 1280;
	if (ioctl(tun, TUNHISPAIP, &a) < 0) {
		h_apunta("TUNHISPAIP: %s", strerror(errno));
		return NO_VALE;
	}
	tun_ip = ip;
	/* las demás redes (la primera es la de la IP propia) */
	q.d = n > 1 ? r + 2 : r;
	q.n = n > 1 ? n - 1 : 0;
	if (ioctl(tun, TUNHISPARUTAS, &q) < 0)
		h_apunta("TUNHISPARUTAS: %s (las redes de más no irán por el túnel)", strerror(errno));
	return 0;
}

u32 h_red(u32 orden, u32 a, u32 b, u32 c, const void *d, u32 largo, void *dest, u32 cabe)
{
	(void)b, (void)c;
	h_cab[0] = orden, h_cab[1] = a, h_cab[2] = b, h_cab[3] = c;
	switch (orden) {
	case O_TUNEL:
		return pon_tunel(a, d, largo / 8);
	case O_TUNEL_ENTRA:
		if (tun < 0)
			return NO_CONEXION;
		if (write(tun, d, largo) < 0)
			return CORTADA_RED;
		return largo;
	case O_TUNEL_LEER: {
		ssize_t n;
		if (tun < 0)
			return NO_CONEXION;
		n = read(tun, dest, cabe);
		if (n < 0 && errno == EAGAIN && h_tunel_espera_ms > 0) {
			struct pollfd p = { tun, POLLIN, 0 };
			if (poll(&p, 1, h_tunel_espera_ms) > 0)
				n = read(tun, dest, cabe);
		}
		if (n < 0)
			return errno == EAGAIN ? 0 : CORTADA_RED;
		return n;
	}
	case O_TUNEL_QUITAR:
		if (tun >= 0)
			close(tun);
		tun = -1;
		tun_ip = 0;
		return 0;
	case O_TUNEL_DNS: {
		struct { const void *d; unsigned long n; } q = { d, largo };
		if (tun < 0)
			return NO_CONEXION;
		return ioctl(tun, TUNHISPANOMBRES, &q) < 0 ? NO_VALE : 0;
	}
	}
	return NO_VALE;
}

/* ---- la red ---- */
const char *h_texto_error_red(u32 e)
{
	switch (e) {
	case TLS_CERTIFICADO: return "el certificado del servidor no vale";
	case TLS_FALLO: return "no se ha podido hacer la conexión segura";
	case SIN_TLS: return "no hay TLS";
	case TLS_SIN_HORA: return "no se sabe la fecha: no se pueden comprobar los certificados";
	case SIN_RED: return "no hay red";
	case SIN_TARJETA: return "no hay ninguna tarjeta de red";
	case SIN_CABLE: return "la tarjeta de red no tiene enlace (¿está enchufado el cable?)";
	case SIN_IP: return "todavía no hay IP (nadie ha contestado por DHCP)";
	case TIEMPO: return "no ha contestado a tiempo";
	case RECHAZADA: return "no hay nadie en ese puerto (conexión rechazada)";
	case NO_RESUELVE: return "ese nombre no existe";
	case CORTADA_RED: return "la conexión se ha cortado";
	case NO_CONEXION: return "esa conexión no existe (o no quedan)";
	case INALCANZABLE: return "no se llega";
	}
	return "no puede ser";
}

int h_texto_a_ip(const char *t, u32 *ip)
{
	struct in_addr a;
	if (inet_pton(AF_INET, t, &a) != 1)
		return 0;
	*ip = a.s_addr;
	return 1;
}

void h_ip_a_texto(u32 ip, char *t)
{
	snprintf(t, 16, "%u.%u.%u.%u", ip & 255, ip >> 8 & 255, ip >> 16 & 255, ip >> 24);
}

static u32 de_errno(int e)
{
	switch (e) {
	case ECONNREFUSED: return RECHAZADA;
	case ETIMEDOUT: return TIEMPO;
	case ENETUNREACH: case EHOSTUNREACH: return INALCANZABLE;
	case ECONNRESET: case EPIPE: return CORTADA_RED;
	case EBADF: case ENOTSOCK: return NO_CONEXION;
	}
	return CORTADA_RED;
}

u32 h_resolver(const char *nombre, u32 *ip)
{
	struct addrinfo p, *r = 0;
	if (h_texto_a_ip(nombre, ip))
		return 0;
	memset(&p, 0, sizeof p);
	p.ai_family = AF_INET;
	p.ai_socktype = SOCK_STREAM;
	if (getaddrinfo(nombre, 0, &p, &r) || !r)
		return NO_RESUELVE;
	*ip = ((struct sockaddr_in *)r->ai_addr)->sin_addr.s_addr;
	freeaddrinfo(r);
	return 0;
}

/* espera (en tics) a que fd esté para «ev»: 1 sí, 0 tiempo */
static int espera_fd(int fd, short ev, u32 espera)
{
	struct pollfd p = { fd, ev, 0 };
	int r;
	u64 fin = ms_ahora() + (u64)espera * 10;
	for (;;) {
		u64 ah = ms_ahora();
		int ms = ah >= fin ? 0 : (int)(fin - ah);
		r = poll(&p, 1, ms);
		if (r < 0 && errno == EINTR)
			continue;
		return r > 0;
	}
}

u32 h_conectar(u32 ip, u32 puerto, u32 espera)
{
	struct sockaddr_in a;
	int s = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0), e, uno = 1;
	socklen_t l = sizeof e;
	if (s < 0)
		return SIN_RED;
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(puerto);
	a.sin_addr.s_addr = ip;
	if (connect(s, (struct sockaddr *)&a, sizeof a) < 0) {
		if (errno != EINPROGRESS) {
			e = errno;
			close(s);
			return de_errno(e);
		}
		if (!espera_fd(s, POLLOUT, espera ? espera : 15 * h_hz)) {
			close(s);
			return TIEMPO;
		}
		if (getsockopt(s, SOL_SOCKET, SO_ERROR, &e, &l) < 0 || e) {
			close(s);
			return de_errno(e);
		}
	}
	setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &uno, sizeof uno);
	return (u32)s;
}

/* ---- TLS (BearSSL) ---- */
#define MAX_TLS 16
struct tls {
	int fd, en_uso;
	br_ssl_client_context cc;
	br_x509_minimal_context xc;
	unsigned char io[BR_SSL_BUFSIZE_BIDI];
};
static struct tls *tlss[MAX_TLS];
static br_x509_trust_anchor *anclas;
static size_t n_anclas;

struct trozos { unsigned char *p; size_t n; };
static void junta(void *c, const void *b, size_t n)
{
	struct trozos *t = c;
	t->p = realloc(t->p, t->n + n);
	memcpy(t->p + t->n, b, n);
	t->n += n;
}

static void *copia_mem(const void *p, size_t n)
{
	void *q = malloc(n ? n : 1);
	memcpy(q, p, n);
	return q;
}

static void ancla_der(const unsigned char *der, size_t n)
{
	br_x509_decoder_context dc;
	struct trozos dn = { 0, 0 };
	br_x509_pkey *pk;
	br_x509_trust_anchor *ta;
	br_x509_decoder_init(&dc, junta, &dn);
	br_x509_decoder_push(&dc, der, n);
	pk = br_x509_decoder_get_pkey(&dc);
	if (!pk) {
		free(dn.p);
		return;
	}
	anclas = realloc(anclas, (n_anclas + 1) * sizeof *anclas);
	ta = &anclas[n_anclas++];
	memset(ta, 0, sizeof *ta);
	ta->dn.data = dn.p;
	ta->dn.len = dn.n;
	ta->flags = br_x509_decoder_isCA(&dc) ? BR_X509_TA_CA : 0;
	ta->pkey.key_type = pk->key_type;
	if (pk->key_type == BR_KEYTYPE_RSA) {
		ta->pkey.key.rsa.n = copia_mem(pk->key.rsa.n, pk->key.rsa.nlen);
		ta->pkey.key.rsa.nlen = pk->key.rsa.nlen;
		ta->pkey.key.rsa.e = copia_mem(pk->key.rsa.e, pk->key.rsa.elen);
		ta->pkey.key.rsa.elen = pk->key.rsa.elen;
	} else {
		ta->pkey.key.ec.curve = pk->key.ec.curve;
		ta->pkey.key.ec.q = copia_mem(pk->key.ec.q, pk->key.ec.qlen);
		ta->pkey.key.ec.qlen = pk->key.ec.qlen;
	}
}

/* las de anclas.h y, para las pruebas, las de HISPA_CA (PEM) */
static void prepara_anclas(void)
{
	const char *ruta = getenv("HISPA_CA");
	static int hecho;
	FILE *f;
	char l[256];
	unsigned char *der = 0;
	size_t nd = 0;
	int dentro = 0;
	u32 v = 0;
	int bits = 0;

	if (hecho)
		return;
	hecho = 1;
	anclas = malloc(TAs_NUM * sizeof *anclas);
	memcpy(anclas, TAs, TAs_NUM * sizeof *anclas);
	n_anclas = TAs_NUM;
	if (!ruta || !(f = fopen(ruta, "r")))
		return;
	while (fgets(l, sizeof l, f)) {
		if (!strncmp(l, "-----BEGIN CERTIFICATE", 22)) {
			dentro = 1, nd = 0, v = 0, bits = 0;
			continue;
		}
		if (!strncmp(l, "-----END", 8)) {
			if (dentro && nd)
				ancla_der(der, nd);
			dentro = 0;
			continue;
		}
		if (dentro) {
			char *q;
			for (q = l; *q; q++) {
				const char *p = memchr(b64, *q, 64);
				if (!p)
					continue;
				v = v << 6 | (u32)(p - b64);
				bits += 6;
				if (bits >= 8) {
					bits -= 8;
					der = realloc(der, nd + 1);
					der[nd++] = v >> bits & 255;
				}
			}
		}
	}
	fclose(f);
	free(der);
}

/* BearSSL pregunta por el azar del sistema: se le da a mano (inject_entropy) */
br_prng_seeder br_prng_seeder_system(const char **nombre)
{
	if (nombre)
		*nombre = "ninguno";
	return 0;
}

static struct tls *de_s(u32 s)
{
	if (s < PRIMERA_SEGURA || s >= PRIMERA_SEGURA + MAX_TLS)
		return 0;
	return tlss[s - PRIMERA_SEGURA];
}

/* mueve los registros de TLS por el socket hasta que «quiere» (BR_SSL_SENDAPP o
 * RECVAPP) esté, se cierre o pase el plazo (ms): 1 sí, 0 tiempo, -1 cerrada o error */
static int bombea(struct tls *t, unsigned quiere, u64 fin)
{
	br_ssl_engine_context *e = &t->cc.eng;
	for (;;) {
		unsigned st = br_ssl_engine_current_state(e);
		struct pollfd p = { t->fd, 0, 0 };
		u64 ah;
		int r;
		if (st & BR_SSL_CLOSED)
			return -1;
		if (st & BR_SSL_SENDREC) {
			size_t n;
			unsigned char *b = br_ssl_engine_sendrec_buf(e, &n);
			ssize_t k = write(t->fd, b, n);
			if (k > 0) {
				br_ssl_engine_sendrec_ack(e, k);
				continue;
			}
			if (k < 0 && errno != EAGAIN && errno != EINTR) {
				br_ssl_engine_close(e);
				return -1;
			}
			p.events |= POLLOUT;
		}
		if (st & quiere)
			return 1;
		if (st & BR_SSL_RECVREC) {
			size_t n;
			unsigned char *b = br_ssl_engine_recvrec_buf(e, &n);
			ssize_t k = read(t->fd, b, n);
			if (k > 0) {
				br_ssl_engine_recvrec_ack(e, k);
				continue;
			}
			if (k == 0) {
				br_ssl_engine_close(e);
				return -1;
			}
			if (errno != EAGAIN && errno != EINTR)
				return -1;
			p.events |= POLLIN;
		}
		if (!p.events)
			return -1;
		ah = ms_ahora();
		if (ah >= fin)
			return 0;
		r = poll(&p, 1, (int)(fin - ah));
		if (r < 0 && errno != EINTR)
			return -1;
	}
}

u32 h_conectar_seguro(const char *nombre, u32 ip, u32 puerto, u32 espera)
{
	struct tls *t;
	u32 s;
	int k, r;
	u64 fin;

	prepara_anclas();
	if (time(0) < 1700000000)
		return TLS_SIN_HORA;
	for (k = 0; k < MAX_TLS && tlss[k]; k++) ;
	if (k == MAX_TLS)
		return NO_CONEXION;
	s = h_conectar(ip, puerto, espera);
	if (ES_ERROR(s))
		return s;
	t = calloc(1, sizeof *t);
	if (!t) {
		close(s);
		return NO_CONEXION;
	}
	t->fd = s;
	{
		/* el perfil de DESCARGA y de TLS.BIN de Pentium (la BearSSL pequeña de
		 * hazred.sh: sin br_ssl_client_init_full) */
		static const uint16_t suites[] = {
			BR_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256, BR_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256,
			BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256, BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
			BR_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384, BR_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384
		};
		br_ssl_engine_context *e = &t->cc.eng;
		br_ssl_client_zero(&t->cc);
		br_ssl_engine_set_versions(e, BR_TLS12, BR_TLS12);
		br_ssl_engine_set_suites(e, suites, sizeof suites / sizeof suites[0]);
		br_ssl_engine_set_default_rsavrfy(e);
		br_ssl_engine_set_default_ecdsa(e);
		br_ssl_engine_set_ec(e, &br_ec_all_m31);
		br_ssl_engine_set_hash(e, br_sha256_ID, &br_sha256_vtable);
		br_ssl_engine_set_hash(e, br_sha384_ID, &br_sha384_vtable);
		br_ssl_engine_set_prf_sha256(e, &br_tls12_sha256_prf);
		br_ssl_engine_set_prf_sha384(e, &br_tls12_sha384_prf);
		br_ssl_engine_set_chacha20(e, &br_chacha20_ct_run);
		br_ssl_engine_set_poly1305(e, &br_poly1305_ctmul32_run);
		br_ssl_engine_set_chapol(e, &br_sslrec_in_chapol_vtable, &br_sslrec_out_chapol_vtable);
		br_ssl_engine_set_aes_ctr(e, &br_aes_big_ctr_vtable);
		br_ssl_engine_set_ghash(e, &br_ghash_ctmul32);
		br_ssl_engine_set_gcm(e, &br_sslrec_in_gcm_vtable, &br_sslrec_out_gcm_vtable);
		br_x509_minimal_init(&t->xc, &br_sha256_vtable, anclas, n_anclas);
		br_x509_minimal_set_rsa(&t->xc, &br_rsa_i31_pkcs1_vrfy);
		br_x509_minimal_set_ecdsa(&t->xc, &br_ec_all_m31, &br_ecdsa_i31_vrfy_asn1);
		br_x509_minimal_set_hash(&t->xc, br_sha256_ID, &br_sha256_vtable);
		br_x509_minimal_set_hash(&t->xc, br_sha384_ID, &br_sha384_vtable);
		br_x509_minimal_set_hash(&t->xc, br_sha512_ID, &br_sha512_vtable);
		br_ssl_engine_set_x509(e, &t->xc.vtable);
	}
	br_x509_minimal_set_time(&t->xc, (uint32_t)(time(0) / 86400 + 719528), (uint32_t)(time(0) % 86400));
	br_ssl_engine_set_buffer(&t->cc.eng, t->io, sizeof t->io, 1);
	{
		u8 sem[32];
		h_azar(sem, sizeof sem);
		br_ssl_engine_inject_entropy(&t->cc.eng, sem, sizeof sem);
	}
	br_ssl_client_reset(&t->cc, nombre, 0);
	fin = ms_ahora() + (u64)(espera ? espera : 15 * h_hz) * 10;
	r = bombea(t, BR_SSL_SENDAPP, fin);
	if (r <= 0) {
		int err = br_ssl_engine_last_error(&t->cc.eng);
		h_apunta("TLS con %s: %s (BearSSL %d)", nombre, r == 0 ? "sin respuesta a tiempo" : "no se hace", err);
		close(t->fd);
		free(t);
		if (r == 0)
			return TIEMPO;
		return err >= BR_ERR_X509_OK && err < BR_ERR_X509_OK + 64 ? TLS_CERTIFICADO : TLS_FALLO;
	}
	tlss[k] = t;
	return PRIMERA_SEGURA + k;
}

int h_descriptor(u32 s)
{
	struct tls *t = de_s(s);
	if (t)
		return t->fd;
	return s < PRIMERA_SEGURA ? (int)s : -1;
}

int h_pendiente(u32 s)
{
	struct tls *t = de_s(s);
	size_t n = 0;
	if (!t)
		return 0;
	if (br_ssl_engine_current_state(&t->cc.eng) & BR_SSL_RECVAPP)
		br_ssl_engine_recvapp_buf(&t->cc.eng, &n);
	return (int)n;
}

u32 h_enviar(u32 s, const void *d, u32 n)
{
	struct tls *t = de_s(s);
	u32 hecho = 0;
	if (t) {
		br_ssl_engine_context *e = &t->cc.eng;
		while (hecho < n) {
			size_t q;
			unsigned char *b;
			if (bombea(t, BR_SSL_SENDAPP, ms_ahora() + 30000) <= 0)
				return CORTADA_RED;
			b = br_ssl_engine_sendapp_buf(e, &q);
			if (q > n - hecho)
				q = n - hecho;
			memcpy(b, (const u8 *)d + hecho, q);
			br_ssl_engine_sendapp_ack(e, q);
			hecho += q;
		}
		br_ssl_engine_flush(e, 0);
		if (bombea(t, BR_SSL_SENDAPP, ms_ahora() + 30000) < 0)
			return CORTADA_RED;
		return n;
	}
	while (hecho < n) {
		ssize_t k = send(s, (const u8 *)d + hecho, n - hecho, MSG_NOSIGNAL);
		if (k > 0) {
			hecho += k;
			continue;
		}
		if (k < 0 && errno == EINTR)
			continue;
		if (k < 0 && errno == EAGAIN) {
			if (!espera_fd(s, POLLOUT, 30 * h_hz))
				return TIEMPO;
			continue;
		}
		return de_errno(errno);
	}
	return n;
}

u32 h_recibir(u32 s, void *d, u32 cabe, u32 espera)
{
	struct tls *t = de_s(s);
	ssize_t k;
	if (cabe > MAX_DATOS)
		cabe = MAX_DATOS;
	if (t) {
		br_ssl_engine_context *e = &t->cc.eng;
		size_t q;
		unsigned char *b;
		int r = bombea(t, BR_SSL_RECVAPP, ms_ahora() + (u64)espera * 10);
		if (r == 0)
			return TIEMPO;
		if (r < 0)
			return 0;
		b = br_ssl_engine_recvapp_buf(e, &q);
		if (q > cabe)
			q = cabe;
		memcpy(d, b, q);
		br_ssl_engine_recvapp_ack(e, q);
		return q;
	}
	for (;;) {
		k = recv(s, d, cabe, MSG_DONTWAIT);
		if (k >= 0)
			return k;
		if (errno == EINTR)
			continue;
		if (errno != EAGAIN)
			return errno == ECONNRESET ? 0 : de_errno(errno);
		if (!espera || !espera_fd(s, POLLIN, espera))
			return TIEMPO;
	}
}

void h_cerrar_red(u32 s)
{
	struct tls *t = de_s(s);
	if (t) {
		br_ssl_engine_close(&t->cc.eng);
		bombea(t, 0, ms_ahora() + 500);
		close(t->fd);
		tlss[s - PRIMERA_SEGURA] = 0;
		free(t);
		return;
	}
	if (s < PRIMERA_SEGURA)
		close(s);
}

u32 h_escuchar(u32 puerto)
{
	struct sockaddr_in a;
	int s = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0), uno = 1;
	if (s < 0)
		return SIN_RED;
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(puerto);
	if (bind(s, (struct sockaddr *)&a, sizeof a) < 0 || listen(s, 8) < 0) {
		close(s);
		return NO_VALE;
	}
	return (u32)s;
}

u32 h_aceptar(u32 l, u32 espera, u32 *ip, u32 *puerto)
{
	struct sockaddr_in a;
	socklen_t n = sizeof a;
	int s;
	for (;;) {
		s = accept4(l, (struct sockaddr *)&a, &n, SOCK_CLOEXEC | SOCK_NONBLOCK);
		if (s >= 0)
			break;
		if (errno == EINTR)
			continue;
		if (errno != EAGAIN)
			return de_errno(errno);
		if (!espera || !espera_fd(l, POLLIN, espera))
			return TIEMPO;
	}
	if (ip)
		*ip = a.sin_addr.s_addr;
	if (puerto)
		*puerto = ntohs(a.sin_port);
	return (u32)s;
}

u32 h_udp_abrir(u32 puerto)
{
	struct sockaddr_in a;
	int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (s < 0)
		return SIN_RED;
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(puerto);
	if (bind(s, (struct sockaddr *)&a, sizeof a) < 0) {
		close(s);
		return NO_VALE;
	}
	return (u32)s;
}

u32 h_udp_enviar(u32 s, u32 ip, u32 puerto, const void *d, u32 n)
{
	struct sockaddr_in a;
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(puerto);
	a.sin_addr.s_addr = ip;
	if (sendto(s, d, n, MSG_NOSIGNAL, (struct sockaddr *)&a, sizeof a) < 0)
		return de_errno(errno);
	return n;
}

u32 h_udp_recibir(u32 s, void *d, u32 cabe, u32 espera, u32 *ip, u32 *puerto)
{
	struct sockaddr_in a;
	socklen_t l;
	ssize_t k;
	if (cabe > 65536)
		cabe = 65536;
	for (;;) {
		l = sizeof a;
		k = recvfrom(s, d, cabe, MSG_DONTWAIT, (struct sockaddr *)&a, &l);
		if (k >= 0)
			break;
		if (errno == EINTR)
			continue;
		if (errno != EAGAIN)
			return de_errno(errno);
		if (!espera || !espera_fd(s, POLLIN, espera))
			return TIEMPO;
	}
	if (ip)
		*ip = a.sin_addr.s_addr;
	if (puerto)
		*puerto = ntohs(a.sin_port);
	return k;
}

/* la IP de la interfaz por la que se sale (un UDP «conectado» a fuera: no manda nada) */
u32 h_mi_ip(void)
{
	struct sockaddr_in a;
	socklen_t l = sizeof a;
	int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	u32 r = 0;
	if (s < 0)
		return 0;
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(53);
	a.sin_addr.s_addr = htonl(0x01010101);
	if (connect(s, (struct sockaddr *)&a, sizeof a) == 0 && getsockname(s, (struct sockaddr *)&a, &l) == 0)
		r = a.sin_addr.s_addr;
	close(s);
	return r;
}
