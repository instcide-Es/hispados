/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo32/tls/servidor_reneg.c CERT.pem KEY.pem PUERTOS [detras]
 *
 * (AUDITORÍA 0.8.28, T1) el servidor HTTPS «de mala idea» de pruebas.sh: TLS
 * 1.2 (OpenSSL del anfitrión) en 127.0.0.1, el puerto en el archivo PUERTOS.
 * A cada conexión, con el primer pedido, le pide RENEGOCIAR (un HelloRequest)
 * y le contesta (un 200 corto, keep-alive; con «detras», al revés); desde ahí se calla:
 * lee lo que le llegue (sin contestar nada) hasta que el otro cierre. Con un
 * TLS.BIN que renegocia, el pedido siguiente por esa conexión dejaba el
 * servicio girando para siempre (enviar() sin plazo); el bueno contesta
 * «no_renegotiation», sigue y, como mucho, da la conexión por rota.
 * En la salida de errores, una línea por cosa (pruebas.sh las mira).
 * Se hace con «gcc servidor_reneg.c -lssl -lcrypto»; lo para pruebas.sh.
 */
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char RESPUESTA[] = "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 18\r\n\r\nrespuesta primera\n";

static int detras;	/* 1: el HelloRequest detrás de la respuesta (si no, delante) */

/* el HelloRequest, sin esperar la contestación (el zócalo sin bloquear) */
static int hello_request(SSL *t, int s)
{
	int f;

	if (SSL_renegotiate(t) != 1) {
		fprintf(stderr, "reneg: OpenSSL no deja renegociar\n");
		return 0;
	}
	f = fcntl(s, F_GETFL);
	fcntl(s, F_SETFL, f | O_NONBLOCK);
	SSL_do_handshake(t);
	fcntl(s, F_SETFL, f);
	fprintf(stderr, "reneg: pedido renegociar (HelloRequest); desde aquí, callado\n");
	return 1;
}

static void atiende(SSL_CTX *ctx, int s)
{
	char b[4096];
	int n, tengo = 0;
	long tras = 0;
	SSL *t = SSL_new(ctx);

	SSL_set_fd(t, s);
	if (SSL_accept(t) != 1) {
		fprintf(stderr, "reneg: sin apretón de manos\n");
		return;
	}
	/* el primer pedido, hasta la línea en blanco */
	while (tengo < (int)sizeof b - 1 && (n = SSL_read(t, b + tengo, sizeof b - 1 - tengo)) > 0) {
		tengo += n;
		b[tengo] = 0;
		if (strstr(b, "\r\n\r\n"))
			break;
	}
	if (!strstr(b, "\r\n\r\n")) {
		fprintf(stderr, "reneg: sin pedido\n");
		return;
	}
	if (!detras) {
		/* el HelloRequest delante de la respuesta: al leerla, el cliente se
		 * encuentra antes la petición de renegociar (y el pedido siguiente
		 * va ya con la renegociación a medias, si la empieza) */
		if (!hello_request(t, s))
			return;
		SSL_write(t, RESPUESTA, sizeof RESPUESTA - 1);
		fprintf(stderr, "reneg: contestado el primer pedido\n");
	} else {
		SSL_write(t, RESPUESTA, sizeof RESPUESTA - 1);
		fprintf(stderr, "reneg: contestado el primer pedido\n");
		if (!hello_request(t, s))
			return;
	}
	/* callado: se lee (y se tira) lo que llegue, hasta que el otro cierre (o 120 s) */
	for (;;) {
		struct pollfd p = { s, POLLIN, 0 };

		if (poll(&p, 1, 120000) <= 0)
			break;
		n = recv(s, b, sizeof b, 0);
		if (n <= 0)
			break;
		tras += n;
	}
	fprintf(stderr, "reneg: cerrada; %ld octetos tras el HelloRequest\n", tras);
}

int main(int argc, char **argv)
{
	struct sockaddr_in a;
	socklen_t la = sizeof a;
	SSL_CTX *ctx;
	FILE *f;
	int l, uno = 1;

	if (argc < 4)
		return 2;
	detras = argc > 4 && !strcmp(argv[4], "detras");
	signal(SIGCHLD, SIG_IGN);
	setvbuf(stderr, 0, _IONBF, 0);
	ctx = SSL_CTX_new(TLS_server_method());
	SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);
	SSL_CTX_set_max_proto_version(ctx, TLS1_2_VERSION);
	if (SSL_CTX_use_certificate_chain_file(ctx, argv[1]) != 1 || SSL_CTX_use_PrivateKey_file(ctx, argv[2], SSL_FILETYPE_PEM) != 1)
		return 3;
	l = socket(AF_INET, SOCK_STREAM, 0);
	setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (bind(l, (struct sockaddr *)&a, sizeof a) || listen(l, 8) || getsockname(l, (struct sockaddr *)&a, &la))
		return 4;
	f = fopen(argv[3], "w");
	if (!f)
		return 5;
	fprintf(f, "reneg=%u\n", ntohs(a.sin_port));
	fclose(f);
	for (;;) {
		int s = accept(l, 0, 0);

		if (s < 0)
			continue;
		if (fork() == 0) {
			close(l);
			atiende(ctx, s);
			close(s);
			_exit(0);
		}
		close(s);
	}
}
