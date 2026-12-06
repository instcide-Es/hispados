/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo64/programas/seguridad/tls13/mtls.c - MTLS: la prueba del
 * TLS 1.3 poscuántico de Hispa-64 (tls13.c), servidor y cliente.
 *
 *   MTLS prueba
 *	lo de dentro (HKDF, los tres grupos, el híbrido con claves que no valen)
 *   MTLS servidor PUERTO CERT.pem CLAVE.pem [-g GRUPOS] [-s SUITES] [-a ALPN] [-12] [-n N]
 *	escucha en PUERTO (IPv4 e IPv6 si hay); a cada conexión: el saludo y el
 *	eco de lo que llegue; si empieza por «GET », una respuesta HTTP con lo
 *	negociado (para curl). N conexiones (0: sin fin), una detrás de otra.
 *   MTLS cliente HOST PUERTO [-c CA.pem] [-k] [-N NOMBRE] [-g GRUPOS] [-K n]
 *	      [-s SUITES] [-a ALPN] [-b BYTES] [-e BYTES] [-r BYTES] [-m TEXTO] [-H] [-u]
 *	-b  manda BYTES (el patrón) y espera el eco: «eco de BYTES octetos: bien»
 *	-e  solo manda BYTES (y dice su sha256);  -r  solo recibe BYTES (y su sha256)
 *	-H  pide «GET /» y escribe toda la respuesta (contra openssl s_server -www)
 *	-m  manda TEXTO y escribe lo que vuelva;  -u  KeyUpdate (pidiendo el del
 *	otro) cada 1 MB;  -k  sin mirar el certificado (solo pruebas)
 *   GRUPOS: x25519mlkem768,x25519,p256 (por orden);  SUITES: aes128,aes256,chacha
 *
 * El patrón de -b, -e y -r: el octeto i es (i*7 + (i>>8)*13 + (i>>16)) & 255.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <netdb.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include "tls13.h"

static uint16_t grupos[3], suites[3];
static size_t n_grupos, n_suites;

static int lista(const char *s, int g)
{
	char b[200], *p, *q;
	snprintf(b, sizeof b, "%s", s);
	for (p = strtok_r(b, ",", &q); p; p = strtok_r(0, ",", &q)) {
		uint16_t v = 0;
		if (g) {
			if (!strcasecmp(p, "x25519mlkem768"))
				v = TLS13_X25519MLKEM768;
			else if (!strcasecmp(p, "x25519"))
				v = TLS13_X25519;
			else if (!strcasecmp(p, "p256") || !strcasecmp(p, "secp256r1"))
				v = TLS13_SECP256R1;
			if (!v || n_grupos == 3)
				return -1;
			grupos[n_grupos++] = v;
		} else {
			if (!strcasecmp(p, "aes128"))
				v = TLS13_AES_128_GCM_SHA256;
			else if (!strcasecmp(p, "aes256"))
				v = TLS13_AES_256_GCM_SHA384;
			else if (!strcasecmp(p, "chacha"))
				v = TLS13_CHACHA20_POLY1305_SHA256;
			if (!v || n_suites == 3)
				return -1;
			suites[n_suites++] = v;
		}
	}
	return 0;
}

static void patron(uint8_t *b, size_t n, uint64_t desde)
{
	size_t i;
	for (i = 0; i < n; i++) {
		uint64_t k = desde + i;
		b[i] = (uint8_t)(k * 7 + (k >> 8) * 13 + (k >> 16));
	}
}

static void hexa(const uint8_t *h, char *o)
{
	int i;
	for (i = 0; i < 32; i++)
		sprintf(o + 2 * i, "%02x", h[i]);
}

static void dice_info(const char *quien, tls13 *t)
{
	tls13_info i;
	tls13_info_de(t, &i);
	printf("MTLS: %s: %s, grupo %s, suite %s, HRR %s, ALPN «%s»%s%s\n", quien,
	       i.version == 0x0304 ? "TLS 1.3" : "TLS 1.2", i.version == 0x0304 || i.grupo ? tls13_nombre_grupo(i.grupo) : "-",
	       tls13_nombre_suite(i.suite), i.hrr ? "sí" : "no", i.alpn, i.sni[0] ? ", SNI " : "", i.sni);
	fflush(stdout);
}

/* ---- el servidor ---- */
static int servidor(int argc, char **argv)
{
	tls13_conf c;
	br_x509_certificate *cad = 0;
	size_t ncad = 0;
	br_ec_private_key k;
	int puerto, n = 0, hechas = 0, s, i, uno = 1;
	struct sockaddr_in6 a6;
	struct sockaddr_in a4;
	memset(&c, 0, sizeof c);
	if (argc < 5)
		return 2;
	puerto = atoi(argv[2]);
	if (tls13_cadena_pem(argv[3], &cad, &ncad) < 0) {
		printf("MTLS: no se lee el certificado de %s\n", argv[3]);
		return 1;
	}
	if (tls13_clave_pem(argv[4], &k) < 0) {
		printf("MTLS: no se lee la clave P-256 de %s\n", argv[4]);
		return 1;
	}
	for (i = 5; i < argc; i++) {
		if (!strcmp(argv[i], "-g") && i + 1 < argc) {
			if (lista(argv[++i], 1) < 0)
				return 2;
		} else if (!strcmp(argv[i], "-s") && i + 1 < argc) {
			if (lista(argv[++i], 0) < 0)
				return 2;
		} else if (!strcmp(argv[i], "-a") && i + 1 < argc)
			c.alpn = argv[++i];
		else if (!strcmp(argv[i], "-12"))
			c.tls12 = 1;
		else if (!strcmp(argv[i], "-n") && i + 1 < argc)
			n = atoi(argv[++i]);
		else
			return 2;
	}
	c.servidor = 1;
	c.cadena = cad;
	c.n_cadena = ncad;
	c.clave = &k;
	c.grupos = n_grupos ? grupos : 0;
	c.n_grupos = n_grupos;
	c.suites = n_suites ? suites : 0;
	c.n_suites = n_suites;
	s = socket(AF_INET6, SOCK_STREAM, 0);
	if (s >= 0) {
		int no = 0;
		setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, &no, sizeof no);
		setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
		memset(&a6, 0, sizeof a6);
		a6.sin6_family = AF_INET6;
		a6.sin6_port = htons((uint16_t)puerto);
		if (bind(s, (struct sockaddr *)&a6, sizeof a6) < 0) {
			close(s);
			s = -1;
		}
	}
	if (s < 0) {
		s = socket(AF_INET, SOCK_STREAM, 0);
		setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
		memset(&a4, 0, sizeof a4);
		a4.sin_family = AF_INET;
		a4.sin_port = htons((uint16_t)puerto);
		if (s < 0 || bind(s, (struct sockaddr *)&a4, sizeof a4) < 0) {
			printf("MTLS: no se puede escuchar en el puerto %d: %s\n", puerto, strerror(errno));
			return 1;
		}
	}
	if (listen(s, 16) < 0) {
		printf("MTLS: listen: %s\n", strerror(errno));
		return 1;
	}
	printf("MTLS: escuchando en el puerto %d\n", puerto);
	fflush(stdout);
	while (!n || hechas < n) {
		char e[256];
		static uint8_t b[65536];
		struct timeval tv = { 60, 0 };
		long r, tot = 0;
		br_sha256_context hs;
		uint8_t hh[32];
		char hx[65];
		tls13 *t;
		int f = accept(s, 0, 0);
		if (f < 0) {
			if (errno == EINTR)
				continue;
			printf("MTLS: accept: %s\n", strerror(errno));
			return 1;
		}
		hechas++;
		setsockopt(f, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
		setsockopt(f, IPPROTO_TCP, TCP_NODELAY, &uno, sizeof uno);
		t = tls13_abre(f, &c, e, sizeof e);
		if (!t) {
			printf("MTLS: servidor: el saludo falla: %s\n", e);
			fflush(stdout);
			close(f);
			continue;
		}
		dice_info("servidor", t);
		br_sha256_init(&hs);
		while ((r = tls13_lee(t, b, sizeof b)) > 0) {
			if (!tot && r >= 4 && !memcmp(b, "GET ", 4)) {
				tls13_info i;
				char cuerpo[600], cab[200];
				int cn;
				tls13_info_de(t, &i);
				cn = snprintf(cuerpo, sizeof cuerpo, "Hispa-64 MTLS: %s %s %s ALPN=%s\n",
					      i.version == 0x0304 ? "TLSv1.3" : "TLSv1.2", tls13_nombre_grupo(i.grupo), tls13_nombre_suite(i.suite), i.alpn);
				snprintf(cab, sizeof cab, "HTTP/1.1 200 Bien\r\nContent-Type: text/plain\r\nContent-Length: %d\r\nConnection: close\r\n\r\n", cn);
				tls13_escribe(t, cab, strlen(cab));
				tls13_escribe(t, cuerpo, (size_t)cn);
				tot = -1;
				break;
			}
			if (tls13_escribe(t, b, (size_t)r) < 0)
				break;
			br_sha256_update(&hs, b, (size_t)r);
			tot += r;
		}
		if (r < 0)
			printf("MTLS: servidor: %s\n", tls13_error(t));
		else {
			tls13_info i;
			tls13_info_de(t, &i);
			br_sha256_out(&hs, hh);
			hexa(hh, hx);
			printf("MTLS: servidor: conexión acabada bien (%ld octetos de eco, sha256 %s, %lu KeyUpdate)\n", tot < 0 ? 0 : tot, hx, i.actualizaciones);
		}
		fflush(stdout);
		tls13_cierra(t);
		close(f);
	}
	return 0;
}

/* ---- el cliente ---- */
static int conecta(const char *h, const char *p)
{
	struct addrinfo q, *r, *a;
	int s = -1;
	memset(&q, 0, sizeof q);
	q.ai_socktype = SOCK_STREAM;
	if (getaddrinfo(h, p, &q, &r))
		return -1;
	for (a = r; a; a = a->ai_next) {
		s = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
		if (s < 0)
			continue;
		if (!connect(s, a->ai_addr, a->ai_addrlen))
			break;
		close(s);
		s = -1;
	}
	freeaddrinfo(r);
	return s;
}

static int cliente(int argc, char **argv)
{
	tls13_conf c;
	br_x509_trust_anchor *an = 0;
	size_t nan = 0;
	long b = -1, e = -1, rr = -1;
	const char *msg = 0;
	int i, s, ku = 0, mal = 0, uno = 1, http = 0;
	char err[256];
	tls13 *t;
	struct timeval tv = { 60, 0 };
	memset(&c, 0, sizeof c);
	if (argc < 4)
		return 2;
	c.nombre = argv[2];
	for (i = 4; i < argc; i++) {
		if (!strcmp(argv[i], "-c") && i + 1 < argc) {
			if (tls13_anclas_pem(argv[++i], &an, &nan) < 0) {
				printf("MTLS: no se leen las autoridades de %s\n", argv[i]);
				return 1;
			}
		} else if (!strcmp(argv[i], "-k"))
			c.no_verifica = 1;
		else if (!strcmp(argv[i], "-N") && i + 1 < argc)
			c.nombre = argv[++i];
		else if (!strcmp(argv[i], "-g") && i + 1 < argc) {
			if (lista(argv[++i], 1) < 0)
				return 2;
		} else if (!strcmp(argv[i], "-s") && i + 1 < argc) {
			if (lista(argv[++i], 0) < 0)
				return 2;
		} else if (!strcmp(argv[i], "-K") && i + 1 < argc)
			c.n_ks = atoi(argv[++i]);
		else if (!strcmp(argv[i], "-a") && i + 1 < argc)
			c.alpn = argv[++i];
		else if (!strcmp(argv[i], "-b") && i + 1 < argc)
			b = atol(argv[++i]);
		else if (!strcmp(argv[i], "-e") && i + 1 < argc)
			e = atol(argv[++i]);
		else if (!strcmp(argv[i], "-r") && i + 1 < argc)
			rr = atol(argv[++i]);
		else if (!strcmp(argv[i], "-m") && i + 1 < argc)
			msg = argv[++i];
		else if (!strcmp(argv[i], "-u"))
			ku = 1;
		else if (!strcmp(argv[i], "-H"))
			http = 1;
		else
			return 2;
	}
	c.anclas = an;
	c.n_anclas = nan;
	c.grupos = n_grupos ? grupos : 0;
	c.n_grupos = n_grupos;
	c.suites = n_suites ? suites : 0;
	c.n_suites = n_suites;
	s = conecta(argv[2], argv[3]);
	if (s < 0) {
		printf("MTLS: no se puede conectar con %s:%s\n", argv[2], argv[3]);
		return 1;
	}
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &uno, sizeof uno);
	t = tls13_abre(s, &c, err, sizeof err);
	if (!t) {
		printf("MTLS: cliente: el saludo falla: %s\n", err);
		return 1;
	}
	dice_info("cliente", t);
	if (msg) {
		char r[4096];
		long k;
		tls13_escribe(t, msg, strlen(msg));
		k = tls13_lee(t, r, sizeof r - 1);
		if (k > 0) {
			r[k] = 0;
			printf("MTLS: vuelve: %s\n", r);
		} else
			mal = 1;
	}
	if (http) {
		/* GET / y todo lo que vuelva, hasta el final */
		static char r[65536];
		long k, n = 0;
		const char *q = "GET / HTTP/1.0\r\nHost: x\r\n\r\n";
		if (tls13_escribe(t, q, strlen(q)) < 0)
			mal = 1;
		while (!mal && n < (long)sizeof r - 1 && (k = tls13_lee(t, r + n, sizeof r - 1 - (size_t)n)) > 0)
			n += k;
		r[n] = 0;
		printf("%s\n", r);
		if (!n)
			mal = 1;
	}
	if (b >= 0) {
		/* el eco: a trozos de 64 KB (mandar uno, leer uno) */
		static uint8_t o[65536], v[65536], q[65536];
		long hecho = 0, sig_ku = 1 << 20;
		while (hecho < b && !mal) {
			long k = b - hecho > 65536 ? 65536 : b - hecho, l = 0;
			patron(o, (size_t)k, (uint64_t)hecho);
			if (tls13_escribe(t, o, (size_t)k) < 0) {
				mal = 1;
				break;
			}
			while (l < k) {
				long x = tls13_lee(t, v + l, (size_t)(k - l));
				if (x <= 0) {
					mal = 1;
					break;
				}
				l += x;
			}
			if (!mal && memcmp(o, v, (size_t)k))
				mal = 2;
			hecho += k;
			if (ku && hecho >= sig_ku) {
				if (tls13_actualiza(t, 1) < 0)
					mal = 1;
				sig_ku += 1 << 20;
			}
		}
		(void)q;
		if (mal)
			printf("MTLS: eco de %ld octetos: MAL (%s)\n", b, mal == 2 ? "no vuelve lo mismo" : tls13_error(t));
		else {
			tls13_info i;
			tls13_info_de(t, &i);
			printf("MTLS: eco de %ld octetos: bien (%lu KeyUpdate del otro)\n", b, i.actualizaciones);
		}
	}
	if (e >= 0) {
		static uint8_t o[65536];
		long hecho = 0;
		br_sha256_context h;
		uint8_t hh[32];
		char hx[65];
		br_sha256_init(&h);
		while (hecho < e) {
			long k = e - hecho > 65536 ? 65536 : e - hecho;
			patron(o, (size_t)k, (uint64_t)hecho);
			br_sha256_update(&h, o, (size_t)k);
			if (tls13_escribe(t, o, (size_t)k) < 0) {
				mal = 1;
				break;
			}
			hecho += k;
			if (ku && hecho % (1 << 20) == 0 && tls13_actualiza(t, 1) < 0) {
				mal = 1;
				break;
			}
		}
		br_sha256_out(&h, hh);
		hexa(hh, hx);
		printf("MTLS: mandados %ld octetos, sha256 %s%s\n", hecho, hx, mal ? " (MAL)" : "");
	}
	if (rr >= 0) {
		static uint8_t v[65536];
		long hecho = 0, x;
		br_sha256_context h;
		uint8_t hh[32];
		char hx[65];
		br_sha256_init(&h);
		if (ku && tls13_actualiza(t, 1) < 0)
			mal = 1;
		while (hecho < rr && (x = tls13_lee(t, v, sizeof v)) > 0) {
			br_sha256_update(&h, v, (size_t)x);
			hecho += x;
		}
		br_sha256_out(&h, hh);
		hexa(hh, hx);
		{
			tls13_info i;
			tls13_info_de(t, &i);
			printf("MTLS: recibidos %ld octetos, sha256 %s (%lu KeyUpdate del otro)\n", hecho, hx, i.actualizaciones);
		}
		if (hecho != rr)
			mal = 1;
	}
	if (mal && tls13_error(t)[0])
		printf("MTLS: cliente: %s\n", tls13_error(t));
	tls13_cierra(t);
	shutdown(s, SHUT_WR);
	close(s);
	return mal ? 1 : 0;
}

int main(int argc, char **argv)
{
	int r = 2;
	signal(SIGPIPE, SIG_IGN);
	setvbuf(stdout, 0, _IOLBF, 0);
	if (argc >= 2 && !strcmp(argv[1], "prueba")) {
		r = tls13_prueba();
		printf("MTLS: prueba de dentro: %s (%d)\n", r ? "MAL" : "bien", r);
		return r ? 1 : 0;
	}
	if (argc >= 2 && !strcmp(argv[1], "servidor"))
		r = servidor(argc, argv);
	else if (argc >= 2 && !strcmp(argv[1], "cliente"))
		r = cliente(argc, argv);
	if (r == 2)
		fprintf(stderr, "uso: MTLS prueba | servidor PUERTO CERT CLAVE [-g G] [-s S] [-a ALPN] [-12] [-n N]\n"
				"     | cliente HOST PUERTO [-c CA] [-k] [-N NOMBRE] [-g G] [-K n] [-s S] [-a ALPN] [-b N] [-e N] [-r N] [-m T] [-H] [-u]\n");
	return r;
}
