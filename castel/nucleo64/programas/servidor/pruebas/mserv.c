/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/pruebas/mserv.c - Hispa-Servidor, fase 0: MSERV,
 * lo que usan las pruebas del servidor (pruebas_servidor.sh) dentro de
 * Hispa-64, como servicios o por SSH:
 *   MSERV eco S [TEXTO]   una línea cada S segundos («eco N TEXTO»), sin acabar
 *   MSERV cae CÓDIGO      dice «me caigo» y acaba con ese código
 *   MSERV dura S CÓDIGO   vive S segundos y acaba con ese código
 *   MSERV yo              quién es (uid, gid, grupos, carpeta, HISPA_*) y se queda
 *   MSERV lento           no hace caso de SIGTERM (para probar el SIGKILL)
 *   MSERV hora            la hora real (ns) y lo que queda de la corrección suave
 *   MSERV adj MS          pide corregir MS ms suave (adjtime) y dice lo que quedaba
 *   MSERV escribe RUTA TEXTO   escribe TEXTO (y un salto) en RUTA
 *   MSERV tcp PUERTO      escucha y devuelve lo que llega (un eco), sin acabar
 *   MSERV mata-gestor     SIGKILL al gestor de servicios (las pruebas de --recupera)
 *   MSERV pid NOMBRE      el pid de un servicio (de servicios.pids)
 *   MSERV mata NOMBRE     SIGKILL al proceso principal de un servicio (la
 *                         prueba de MariaDB: que InnoDB se recupere)
 *   MSERV cuenta          cuántos procesos hay (de /proc)
 *   MSERV cf ORDEN...     cada ORDEN a /dev/cortafuegos («bien» o el error) y
 *                         luego lo que dice (las líneas vet*)
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/timex.h>
#include <sys/wait.h>

static int pid_de(const char *n)
{
	const char *rs[] = { "/casa/.hispa/servicios/servicios.pids", "/tmp/.hispa-servicios/estado/servicios.pids" };
	char l[200];
	unsigned i;
	for (i = 0; i < 2; i++) {
		FILE *f = fopen(rs[i], "r");
		if (!f)
			continue;
		while (fgets(l, sizeof l, f)) {
			char nom[64];
			int p;
			if (sscanf(l, "%63s %d", nom, &p) == 2 && !strcmp(nom, n)) {
				fclose(f);
				return p;
			}
		}
		fclose(f);
	}
	return -1;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, 0, _IOLBF, 0);
	if (argc >= 3 && !strcmp(argv[1], "eco")) {
		int s = atoi(argv[2]), n = 0;
		for (;;) {
			printf("eco %d %s\n", n++, argc >= 4 ? argv[3] : "");
			sleep(s > 0 ? s : 1);
		}
	}
	if (argc >= 3 && !strcmp(argv[1], "cae")) {
		printf("me caigo con el código %s\n", argv[2]);
		usleep(300000);
		return atoi(argv[2]);
	}
	if (argc >= 4 && !strcmp(argv[1], "dura")) {
		printf("dura: %s s y acabo con %s\n", argv[2], argv[3]);
		sleep(atoi(argv[2]));
		return atoi(argv[3]);
	}
	if (argc >= 2 && !strcmp(argv[1], "yo")) {
		gid_t g[40];
		int n = getgroups(40, g), i;
		char c[200];
		uid_t r, e, s;
		getresuid(&r, &e, &s);
		printf("yo: uid %u/%u/%u gid %u grupos %d:", r, e, s, getgid(), n);
		for (i = 0; i < n; i++)
			printf(" %u", g[i]);
		printf(" carpeta %s HISPA_SERVICIO=%s HISPA_EDICION=%s\n", getcwd(c, sizeof c) ? c : "?", getenv("HISPA_SERVICIO") ? getenv("HISPA_SERVICIO") : "",
		       getenv("HISPA_EDICION") ? getenv("HISPA_EDICION") : "");
		printf("yo: volver a uid 0: %s\n", setuid(0) == 0 ? "SÍ (MAL)" : "no");
		for (;;)
			pause();
	}
	if (argc >= 2 && !strcmp(argv[1], "lento")) {
		signal(SIGTERM, SIG_IGN);
		printf("lento: no hago caso de SIGTERM\n");
		for (;;)
			pause();
	}
	if (argc >= 2 && !strcmp(argv[1], "hora")) {
		struct timespec t;
		struct timeval q;
		clock_gettime(CLOCK_REALTIME, &t);
		if (adjtime(0, &q) < 0) {
			printf("hora: adjtime: %s\n", strerror(errno));
			return 1;
		}
		printf("hora: %lld.%09ld queda %lld us\n", (long long)t.tv_sec, t.tv_nsec, (long long)q.tv_sec * 1000000 + q.tv_usec);
		return 0;
	}
	if (argc >= 3 && !strcmp(argv[1], "adj")) {
		struct timeval v, q;
		long long us = atoll(argv[2]) * 1000;
		v.tv_sec = us / 1000000;
		v.tv_usec = us % 1000000;
		if (v.tv_usec < 0) {
			v.tv_sec--;
			v.tv_usec += 1000000;
		}
		if (adjtime(&v, &q) < 0) {
			printf("adj: %s\n", strerror(errno));
			return 1;
		}
		printf("adj: pedido %lld us; quedaba %lld us\n", us, (long long)q.tv_sec * 1000000 + q.tv_usec);
		return 0;
	}
	if (argc >= 4 && !strcmp(argv[1], "escribe")) {
		FILE *f = fopen(argv[2], "w");
		int i;
		if (!f) {
			printf("escribe: %s: %s\n", argv[2], strerror(errno));
			return 1;
		}
		for (i = 3; i < argc; i++)
			fprintf(f, "%s%s", argv[i], i + 1 < argc ? " " : "\n");
		fclose(f);
		printf("escribe: %s, bien\n", argv[2]);
		return 0;
	}
	if (argc >= 3 && !strcmp(argv[1], "tcp")) {
		int l = socket(AF_INET, SOCK_STREAM, 0), uno = 1;
		struct sockaddr_in a;
		setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
		memset(&a, 0, sizeof a);
		a.sin_family = AF_INET;
		a.sin_port = htons(atoi(argv[2]));
		if (bind(l, (struct sockaddr *)&a, sizeof a) < 0 || listen(l, 4) < 0) {
			printf("tcp: %s\n", strerror(errno));
			return 1;
		}
		printf("tcp: escuchando en el %s\n", argv[2]);
		signal(SIGCHLD, SIG_IGN);
		for (;;) {
			int c = accept(l, 0, 0);
			char b[4096];
			ssize_t n;
			if (c < 0)
				continue;
			if (fork() == 0) {
				close(l);
				while ((n = read(c, b, sizeof b)) > 0)
					if (write(c, b, n) != n)
						break;
				_exit(0);
			}
			close(c);
		}
	}
	if (argc >= 2 && !strcmp(argv[1], "mata-gestor")) {
		int p = pid_de("gestor");
		if (p < 1) {
			printf("mata-gestor: no se sabe su pid\n");
			return 1;
		}
		printf("mata-gestor: SIGKILL al %d\n", p);
		return kill(p, SIGKILL) == 0 ? 0 : 1;
	}
	if (argc >= 3 && !strcmp(argv[1], "mata")) {
		int p = pid_de(argv[2]);
		if (p < 2) {
			printf("mata: no se sabe el pid de %s\n", argv[2]);
			return 1;
		}
		printf("mata: SIGKILL al %d (%s)\n", p, argv[2]);
		return kill(p, SIGKILL) == 0 ? 0 : 1;
	}
	if (argc >= 3 && !strcmp(argv[1], "pid")) {
		int p = pid_de(argv[2]);
		printf("pid: %s %d\n", argv[2], p);
		return p > 0 ? 0 : 1;
	}
	if (argc >= 3 && !strcmp(argv[1], "cf")) {
		int i, f, n;
		char t[8192];
		for (i = 2; i < argc; i++) {
			f = open("/dev/cortafuegos", O_WRONLY);
			n = f >= 0 ? (int)write(f, argv[i], strlen(argv[i])) : -1;
			printf("cf: «%s»: %s\n", argv[i], n >= 0 ? "bien" : strerror(errno));
			if (f >= 0)
				close(f);
		}
		f = open("/dev/cortafuegos", O_RDONLY);
		n = f >= 0 ? (int)read(f, t, sizeof t - 1) : -1;
		if (f >= 0)
			close(f);
		if (n > 0) {
			char *l, *q;
			t[n] = 0;
			for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q))
				if (!strncmp(l, "vet", 3))
					printf("cf: %s\n", l);
		}
		return 0;
	}
	if (argc >= 2 && !strcmp(argv[1], "cuenta")) {
		DIR *d = opendir("/proc");
		struct dirent *e;
		int n = 0;
		if (!d) {
			printf("cuenta: sin /proc\n");
			return 1;
		}
		while ((e = readdir(d)))
			if (e->d_name[0] >= '1' && e->d_name[0] <= '9')
				n++;
		closedir(d);
		printf("cuenta: %d procesos\n", n);
		return 0;
	}
	printf("uso: MSERV eco S | cae C | yo | lento | hora | adj MS | escribe RUTA TEXTO | tcp PUERTO | mata-gestor | mata NOMBRE | pid NOMBRE | cuenta\n");
	return 2;
}
