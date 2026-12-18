/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/escritorio_orden.c - Hispa-64: la orden
 * ESCRITORIO (docs/64/HISPA-64.md, sección 85):
 *   ESCRITORIO LATENCIA [BORRA]   qué ha causado el parón más largo del
 *                                 escritorio (la vuelta de VENTANAS por
 *                                 partes, quién tenía el procesador, la
 *                                 última tecla o clic), el p95 y las vueltas
 *                                 de más de 16 y 50 ms; con BORRA, después,
 *                                 de cero
 *   ESCRITORIO PRIORIDAD PID      la prioridad del proceso PID (el núcleo)
 * Sin VENTANAS lo dice y acaba con 3. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stddef.h>
#include <poll.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/syscall.h>

static int latencia(int borra)
{
	struct sockaddr_un a, yo;
	socklen_t l;
	struct pollfd p;
	char r[2049];
	const char *m = borra ? "HLAT1 BORRA" : "HLAT1";
	int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0), n;

	if (fd < 0) {
		printf("ESCRITORIO: no hay sockets\n");
		return 3;
	}
	memset(&yo, 0, sizeof yo);
	yo.sun_family = AF_UNIX;
	if (bind(fd, (struct sockaddr *)&yo, sizeof(sa_family_t))) {
		printf("ESCRITORIO: no se puede recibir la respuesta\n");
		return 3;
	}
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	memcpy(a.sun_path + 1, "hispa-latencia", 14);
	l = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + 14);
	if (sendto(fd, m, strlen(m), 0, (struct sockaddr *)&a, l) < 0) {
		printf("ESCRITORIO: no está el escritorio (VENTANAS)\n");
		return 3;
	}
	p.fd = fd;
	p.events = POLLIN;
	if (poll(&p, 1, 5000) <= 0) {
		printf("ESCRITORIO: el escritorio no contesta\n");
		return 3;
	}
	n = (int)recv(fd, r, sizeof r - 1, 0);
	if (n <= 0) {
		printf("ESCRITORIO: el escritorio no contesta\n");
		return 3;
	}
	r[n] = 0;
	printf("%s\n", r);
	return 0;
}

int main(int argc, char **argv)
{
	static const char *nombres[] = { "tiempo real", "interactiva", "normal", "de fondo" };

	if (argc >= 2 && !strcasecmp(argv[1], "latencia"))
		return latencia(argc >= 3 && !strcasecmp(argv[2], "borra"));
	if (argc >= 3 && !strcasecmp(argv[1], "prioridad")) {
		long r = syscall(680, 3, strtol(argv[2], NULL, 10));

		if (r < 0 || r > 3) {
			printf("ESCRITORIO: no hay el proceso %s\n", argv[2]);
			return 1;
		}
		printf("ESCRITORIO: el proceso %s tiene la prioridad %s\n", argv[2], nombres[r]);
		return 0;
	}
	printf("uso: ESCRITORIO LATENCIA [BORRA]   (qué ha causado el parón más largo del escritorio)\n"
	       "     ESCRITORIO PRIORIDAD PID      (la prioridad de un proceso)\n");
	return 2;
}
