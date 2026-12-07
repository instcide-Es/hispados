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
 *                         RLIMIT_NOFILE y bifurcar hasta RLIMIT_NPROC; y
 *                         (auditoría 07/12/2026) que no puede subir el
 *                         máximo de RLIMIT_NOFILE (EPERM)
 *   MSERV privs           (auditoría 07/12/2026; como uid 0) PR_SET_NO_NEW_PRIVS
 *                         y PR_GET_NO_NEW_PRIVS, heredado al bifurcar y al
 *                         ejecutar; /ADMIN como uid 1000 con y sin él, y como
 *                         uid de servicio (130); sin cuentas, lo que abre un
 *                         uid de servicio (110): /casa/.hispa, la consola, el
 *                         teclado, /dev/energia; y uno normal (1000)
 *   MSERV privs-get       lo que dice PR_GET_NO_NEW_PRIVS
 *   MSERV con6 IP PUERTO  (auditoría 07/12/2026) una conexión TCP por IPv6
 *                         (4 s de plazo), manda «hola6» y espera lo mismo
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
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/prctl.h>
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

/* (auditoría 07/12/2026) en un hijo, como uid «uid» (0: el que es) y con
 * PR_SET_NO_NEW_PRIVS o no: si «admin», /ADMIN MSERV cuenta (¿corre con el
 * efectivo 0?); si no, /MSERV privs-get. Lo que dice, en t (15 s como mucho) */
static void hijo_como(unsigned uid, int nnp, int admin, char *t, int cabe)
{
	int p[2], n = 0, r;
	pid_t h;
	t[0] = 0;
	if (pipe(p) < 0) {
		snprintf(t, cabe, "pipe: %s", strerror(errno));
		return;
	}
	h = fork();
	if (h == 0) {
		char *aa[] = { "/ADMIN", "MSERV", "cuenta", 0 }, *ag[] = { "/MSERV", "privs-get", 0 }, *e[] = { "PATH=/", 0 };
		dup2(p[1], 1);
		dup2(p[1], 2);
		close(p[0]);
		close(p[1]);
		close(0);
		open("/dev/null", O_RDONLY);
		if (uid && (setgroups(0, 0) || setresgid(uid, uid, uid) || setresuid(uid, uid, uid))) {
			dprintf(1, "setresuid: %s\n", strerror(errno));
			_exit(1);
		}
		if (nnp && prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)) {
			dprintf(1, "prctl: %s\n", strerror(errno));
			_exit(1);
		}
		execve(admin ? aa[0] : ag[0], admin ? aa : ag, e);
		dprintf(1, "execve: %s\n", strerror(errno));
		_exit(1);
	}
	close(p[1]);
	for (;;) {
		struct pollfd q = { p[0], POLLIN, 0 };
		if (n >= cabe - 1 || poll(&q, 1, 15000) <= 0 || (r = read(p[0], t + n, cabe - 1 - n)) <= 0)
			break;
		n += r;
	}
	t[n] = 0;
	if (h > 0) {
		kill(h, SIGKILL);
		waitpid(h, 0, 0);
	}
	close(p[0]);
}

/* ¿eleva ADMIN? (si no corre con el efectivo 0, lo dice y acaba) */
static const char *eleva(const char *t)
{
	if (strstr(t, "no corre como uid 0"))
		return "no eleva";
	if (strstr(t, "execve:") || strstr(t, "setresuid:") || strstr(t, "prctl:") || !t[0])
		return "error";
	return "eleva";
}

/* como uid «uid» (en un hijo), abrir ruta con «marcas»: «bien» o el error */
static void abre_como(unsigned uid, const char *nombre, const char *ruta, int marcas)
{
	int p[2];
	char t[200];
	ssize_t n;
	pid_t h;
	if (pipe(p) < 0)
		return;
	h = fork();
	if (h == 0) {
		int f;
		close(p[0]);
		if (setgroups(0, 0) || setresgid(uid, uid, uid) || setresuid(uid, uid, uid)) {
			dprintf(p[1], "setresuid: %s", strerror(errno));
			_exit(1);
		}
		f = open(ruta, marcas | O_NONBLOCK);
		dprintf(p[1], "%s", f >= 0 ? "bien" : strerror(errno));
		_exit(0);
	}
	close(p[1]);
	n = read(p[0], t, sizeof t - 1);
	t[n > 0 ? n : 0] = 0;
	close(p[0]);
	if (h > 0)
		waitpid(h, 0, 0);
	printf("privs: %s=%s\n", nombre, t);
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
		/* (auditoría 07/12/2026) subir el máximo de RLIMIT_NOFILE, sin ser uid 0: EPERM */
		{
			struct rlimit s = { 65536, 65536 }, d;
			int r = setrlimit(RLIMIT_NOFILE, &s);
			printf("limites: subir_nofile=%s\n", r == 0 ? "bien (MAL)" : strerror(errno));
			getrlimit(RLIMIT_NOFILE, &d);
			if (r == 0) {
				/* (lo de antes: que lo de abajo pruebe con el de antes, si se puede) */
				setrlimit(RLIMIT_NOFILE, &f);
			}
			printf("limites: nofile_ahora=%lld/%lld\n", (long long)d.rlim_cur, (long long)d.rlim_max);
		}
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
	if (argc >= 2 && !strcmp(argv[1], "privs-get")) {
		printf("privs-get: %d\n", prctl(PR_GET_NO_NEW_PRIVS, 0, 0, 0, 0));
		return 0;
	}
	if (argc >= 2 && !strcmp(argv[1], "privs")) {
		char t[2000];
		pid_t h;
		printf("privs: get=%d\n", prctl(PR_GET_NO_NEW_PRIVS, 0, 0, 0, 0));
		printf("privs: set2=%s\n", prctl(PR_SET_NO_NEW_PRIVS, 2, 0, 0, 0) == 0 ? "bien" : strerror(errno));
		/* heredado: en un hijo con él, su hijo (fork) ejecuta /MSERV privs-get */
		h = fork();
		if (h == 0) {
			if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)) {
				printf("privs: hereda=prctl %s\n", strerror(errno));
				_exit(1);
			}
			hijo_como(0, 0, 0, t, sizeof t);
			t[strcspn(t, "\n")] = 0;
			printf("privs: hereda=%s\n", t);
			_exit(0);
		}
		waitpid(h, 0, 0);
		hijo_como(0, 0, 0, t, sizeof t);
		t[strcspn(t, "\n")] = 0;
		printf("privs: sin=%s\n", t);
		hijo_como(1000, 0, 1, t, sizeof t);
		printf("privs: admin_1000=%s\n", eleva(t));
		hijo_como(1000, 1, 1, t, sizeof t);
		printf("privs: admin_1000_nnp=%s\n", eleva(t));
		hijo_como(130, 0, 1, t, sizeof t);
		printf("privs: admin_130=%s\n", eleva(t));
		/* sin cuentas (us_n = 0): un uid de servicio, nada fuera de lo suyo */
		abre_como(110, "servicio_hispa", "/casa/.hispa/servicios/eco.servicio", O_RDONLY);
		abre_como(110, "servicio_consola", "/dev/console", O_RDONLY);
		abre_como(110, "servicio_teclado", "/dev/input/event0", O_RDONLY);
		abre_como(110, "servicio_energia", "/dev/energia", O_WRONLY);
		abre_como(1000, "normal_hispa", "/casa/.hispa/servicios/eco.servicio", O_RDONLY);
		printf("privs: fin\n");
		return 0;
	}
	if (argc >= 4 && !strcmp(argv[1], "con6")) {
		struct sockaddr_in6 a;
		char b[16];
		int fd = socket(AF_INET6, SOCK_STREAM | SOCK_NONBLOCK, 0), n = 0, e = 0;
		struct pollfd q;
		socklen_t l = sizeof e;
		memset(&a, 0, sizeof a);
		a.sin6_family = AF_INET6;
		a.sin6_port = htons(atoi(argv[3]));
		if (fd < 0 || inet_pton(AF_INET6, argv[2], &a.sin6_addr) != 1) {
			printf("con6: %s\n", fd < 0 ? strerror(errno) : "dirección mala");
			return 1;
		}
		if (connect(fd, (struct sockaddr *)&a, sizeof a) < 0 && errno != EINPROGRESS) {
			printf("con6: connect: %s\n", strerror(errno));
			return 1;
		}
		q.fd = fd;
		q.events = POLLOUT;
		if (poll(&q, 1, 4000) <= 0) {
			printf("con6: no contesta (4 s)\n");
			return 1;
		}
		if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &l) < 0 || e) {
			printf("con6: connect: %s\n", strerror(e ? e : errno));
			return 1;
		}
		if (write(fd, "hola6", 5) != 5) {
			printf("con6: write: %s\n", strerror(errno));
			return 1;
		}
		q.events = POLLIN;
		while (n < 5 && poll(&q, 1, 4000) > 0) {
			int r = read(fd, b + n, 5 - n);
			if (r <= 0)
				break;
			n += r;
		}
		b[n] = 0;
		printf("con6: %s\n", n == 5 && !memcmp(b, "hola6", 5) ? "bien (hola6)" : "sin eco");
		close(fd);
		return n == 5 ? 0 : 1;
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
