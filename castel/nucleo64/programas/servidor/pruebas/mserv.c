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
 *   MSERV carpeta OTRA    [fase 1] dónde puede escribir un servicio: en su
 *                         carpeta (HISPA_CARPETA) y su TMPDIR sí; en /tmp, en
 *                         la casa, en /casa/.servicios/OTRA y en su alias 8.3,
 *                         no; ni leer OTRA; y lo que dice stat de la suya
 *   MSERV banner6 PUERTO  [fase 1] el saludo de lo que escucha en [::1]:PUERTO
 *   MSERV limites         [fase 1] sus límites (getrlimit) y que se cumplen:
 *                         un mmap más grande que RLIMIT_AS, abrir hasta
 *                         RLIMIT_NOFILE y bifurcar hasta RLIMIT_NPROC
 */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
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
	if (argc >= 3 && !strcmp(argv[1], "carpeta")) {
		const char *c = getenv("HISPA_CARPETA"), *td = getenv("TMPDIR");
		char r[600];
		struct stat st;
		DIR *d;
		int fd;
#define PRUEBA(nombre, ruta) do { fd = open(ruta, O_WRONLY | O_CREAT | O_TRUNC, 0600); \
		printf("carpeta: %s=%s\n", nombre, fd >= 0 ? "bien" : strerror(errno)); if (fd >= 0) { if (write(fd, "x\n", 2) != 2) printf("carpeta: write mal\n"); close(fd); } } while (0)
		if (!c || !td) {
			printf("carpeta: sin HISPA_CARPETA o TMPDIR\n");
			return 1;
		}
		printf("carpeta: HOME=%s TMPDIR=%s\n", getenv("HOME") ? getenv("HOME") : "-", td);
		snprintf(r, sizeof r, "%s/datos.txt", c);
		PRUEBA("propia", r);
		snprintf(r, sizeof r, "%s/sub", c);
		printf("carpeta: mkdir=%s\n", mkdir(r, 0700) == 0 || errno == EEXIST ? "bien" : strerror(errno));
		snprintf(r, sizeof r, "%s/x.txt", td);
		PRUEBA("tmpdir", r);
		PRUEBA("tmp", "/tmp/de-un-servicio.txt");
		PRUEBA("casa", "/casa/de-un-servicio.txt");
		snprintf(r, sizeof r, "/casa/.servicios/%s/intruso.txt", argv[2]);
		PRUEBA("otra", r);
		PRUEBA("alias", "/casa/.servicios/CARPET~1/intruso.txt");
		snprintf(r, sizeof r, "/casa/.servicios/%s", argv[2]);
		d = opendir(r);
		printf("carpeta: leer_otra=%s\n", d ? "bien" : strerror(errno));
		if (d)
			closedir(d);
		printf("carpeta: borrar_la_suya=%s\n", rmdir(c) == 0 ? "bien" : strerror(errno));
		if (stat(c, &st) == 0)
			printf("carpeta: stat uid %u modo %o\n", (unsigned)st.st_uid, (unsigned)(st.st_mode & 07777));
		printf("carpeta: fin\n");
		return 0;
	}
	if (argc >= 3 && !strcmp(argv[1], "banner6")) {
		struct sockaddr_in6 a;
		char b[256];
		int fd = socket(AF_INET6, SOCK_STREAM, 0), n;
		memset(&a, 0, sizeof a);
		a.sin6_family = AF_INET6;
		a.sin6_port = htons(atoi(argv[2]));
		a.sin6_addr = in6addr_loopback;
		if (fd < 0 || connect(fd, (struct sockaddr *)&a, sizeof a) < 0) {
			printf("banner6: %s\n", strerror(errno));
			return 1;
		}
		n = read(fd, b, sizeof b - 1);
		b[n > 0 ? n : 0] = 0;
		b[strcspn(b, "\r\n")] = 0;
		printf("banner6: %s\n", b);
		close(fd);
		return 0;
	}
	if (argc >= 2 && !strcmp(argv[1], "limites")) {
		struct rlimit a, f, n;
		void *m;
		int k, abiertos = 0, hijos = 0, e_fork = 0;
		pid_t ps[64];
		getrlimit(RLIMIT_AS, &a);
		getrlimit(RLIMIT_NOFILE, &f);
		getrlimit(RLIMIT_NPROC, &n);
		printf("limites: as=%lld nofile=%lld nproc=%lld\n", (long long)a.rlim_cur, (long long)f.rlim_cur, (long long)n.rlim_cur);
		m = mmap(0, a.rlim_cur != RLIM_INFINITY ? a.rlim_cur + 4096 : 1, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		printf("limites: mmap_grande=%s\n", m == MAP_FAILED ? strerror(errno) : "bien");
		m = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		printf("limites: mmap_1MB=%s\n", m == MAP_FAILED ? strerror(errno) : "bien");
		for (k = 0; k < 70000; k++) {
			if (open("/dev/null", O_RDONLY) < 0) {
				printf("limites: abiertos=%d (%s)\n", abiertos + 3, strerror(errno));
				break;
			}
			abiertos++;
		}
		for (k = 3; k < abiertos + 3; k++)
			close(k);
		for (k = 0; k < 64; k++) {
			pid_t p = fork();
			if (p == 0) {
				sleep(30);
				_exit(0);
			}
			if (p < 0) {
				e_fork = errno;
				break;
			}
			ps[hijos++] = p;
		}
		printf("limites: hijos=%d (%s)\n", hijos, e_fork ? strerror(e_fork) : "sin tope");
		for (k = 0; k < hijos; k++) {
			kill(ps[k], SIGKILL);
			waitpid(ps[k], 0, 0);
		}
		printf("limites: fin\n");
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
