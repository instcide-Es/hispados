/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/mprocesos.c - Hispa-64, etapa 7 (docs/64/
 * HISPA-64.md, sección 13): procesos con musl: fork con copiar al escribir
 * (16 MB: el hijo cambia lo suyo, el padre no lo ve, y al revés), execve
 * con la salida por una tubería (dup2), posix_spawn (clone con CLONE_VM y
 * CLONE_VFORK), wait de varios, tuberías (100 KB, el fin de archivo, poll,
 * O_CLOEXEC al hacer execve), fork con varios hilos y execve con varios
 * hilos; [etapa 11] select y poll de 100 tuberías (descriptores más allá
 * del 200). Estático (MPROCESOS) y dinámico (MPROCESOSD). */
#define _GNU_SOURCE
#include "comun.h"
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/epoll.h>
#include <spawn.h>
#include <pthread.h>
#include <sys/wait.h>
#include <sys/select.h>
#include <signal.h>
#include <sched.h>
#include <time.h>
#include <sys/syscall.h>
#define FUTEX_WAIT 0
#define FUTEX_WAKE 1

extern char **environ;
#define GRANDE (16 << 20)
static int global = 10;

static long lee_todo(int fd, char *t, long máx)
{
	long n = 0, r;
	while (n < máx - 1 && (r = read(fd, t + n, máx - 1 - n)) > 0) n += r;
	t[n] = 0;
	return n;
}

static void *dormilón(void *a) { (void)a; for (;;) sleep(10); return 0; }

/* [0.14.1] el futex compartido en memoria privada (abajo): en su página */
static struct { volatile int palabra, otra, despierto; } __attribute__((aligned(4096))) fx;
static void nada_s(int s) { (void)s; }

/* [0.14.1] CLONE_VFORK desde dos hilos (abajo) */
static volatile long vf_ms;
static int hijo_lento(void *a)
{
	struct timespec t = { 0, 400000000 };
	(void)a;
	syscall(SYS_nanosleep, &t, 0);
	syscall(SYS_exit_group, 0);
	return 0;
}
static int hijo_rápido(void *a) { (void)a; syscall(SYS_exit_group, 0); return 0; }
static void *vfork_lento(void *a)
{
	static char pila_l[16384];
	struct timespec t0, t1;
	pid_t h;
	int st;

	(void)a;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	h = clone(hijo_lento, pila_l + sizeof pila_l, CLONE_VM | CLONE_VFORK | SIGCHLD, 0);
	clock_gettime(CLOCK_MONOTONIC, &t1);
	vf_ms = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000;
	if (h > 0) waitpid(h, &st, 0);
	return 0;
}
static void *espera_futex(void *a)
{
	(void)a;
	while (fx.palabra == 1)
		if (syscall(SYS_futex, &fx.palabra, FUTEX_WAIT, 1, 0, 0, 0) == 0) fx.despierto = 1;
	return 0;
}

int main(int argc, char **argv)
{
	unsigned char *g;
	pid_t h, hs[5];
	int st, i, ok, t[2], u[2];
	long n, suma;
	char buf[4096], *texto;
	char *args[] = { "MHOLA", "-q", 0 };
	posix_spawn_file_actions_t fa;
	struct pollfd pf;
	pthread_t th;

	/* (los hijos con execve: MPROCESOS cierra-fd N, mira que N no esté) */
	if (argc == 3 && !strcmp(argv[1], "cierra-fd")) return fcntl(atoi(argv[2]), F_GETFD) == -1 && errno == EBADF ? 0 : 1;
	printf("MPROCESOS: fork, execve, wait, tuberías y posix_spawn; %s\n", cómo());
	/* fork con copiar al escribir */
	g = malloc(GRANDE);
	for (i = 0; i < GRANDE; i += 4096) g[i] = (unsigned char)(i >> 12);
	h = fork();
	if (h == 0) {
		ok = getppid() > 1;
		for (i = 0; i < GRANDE; i += 4096) if (g[i] != (unsigned char)(i >> 12)) ok = 0;
		for (i = 0; i < GRANDE; i += 4096) g[i] = 0xEE;
		global = 99;
		_exit(ok ? 7 : 1);
	}
	MIRA(h > 0, "fork");
	MIRA(waitpid(h, &st, 0) == h && WIFEXITED(st) && WEXITSTATUS(st) == 7, "el hijo ve la memoria del padre y acaba con 7");
	ok = global == 10;
	for (i = 0; i < GRANDE; i += 4096) if (g[i] != (unsigned char)(i >> 12)) ok = 0;
	MIRA(ok, "copiar al escribir: lo que escribe el hijo, el padre no lo ve");
	h = fork();
	if (h == 0) { usleep(30000); _exit(g[4096 * 5] == 5 ? 0 : 1); }
	g[4096 * 5] = 77;
	MIRA(waitpid(h, &st, 0) == h && WEXITSTATUS(st) == 0, "lo que escribe el padre después, el hijo no lo ve");
	free(g);
	printf("  fork con 16 MB: el hijo los lee y los cambia (copiar al escribir); el padre no ve sus cambios, ni el hijo los del padre\n");
	/* una tubería: 100 KB del padre al hijo, la suma de vuelta */
	pipe(t);
	pipe(u);
	h = fork();
	if (h == 0) {
		close(t[1]);
		close(u[0]);
		suma = 0;
		while ((n = read(t[0], buf, sizeof buf)) > 0) for (i = 0; i < n; i++) suma += (unsigned char)buf[i];
		write(u[1], &suma, sizeof suma);
		_exit(0);
	}
	close(t[0]);
	close(u[1]);
	suma = 0;
	for (i = 0; i < 100000; i++) { buf[i % 4096] = (char)(i * 31); suma += (unsigned char)(i * 31); if (i % 4096 == 4095) write(t[1], buf, 4096); }
	write(t[1], buf, 100000 % 4096);
	close(t[1]);
	n = 0;
	MIRA(read(u[0], &n, sizeof n) == sizeof n && n == suma, "100 KB por una tubería, la suma de vuelta por otra");
	MIRA(read(u[0], buf, 1) == 0, "y luego, fin de archivo");
	close(u[0]);
	waitpid(h, &st, 0);
	printf("  100 KB por una tubería (y la suma de vuelta por otra, y el fin de archivo)\n");
	/* poll de una tubería */
	pipe(t);
	pf.fd = t[0];
	pf.events = POLLIN;
	MIRA(poll(&pf, 1, 50) == 0, "poll de una tubería vacía: 0 al acabar el plazo");
	write(t[1], "x", 1);
	MIRA(poll(&pf, 1, 50) == 1 && (pf.revents & POLLIN), "poll: POLLIN cuando hay algo");
	close(t[0]);
	close(t[1]);
	/* [etapa 11] select y poll con muchos descriptores: 100 tuberías (200
	 * descriptores, hasta más allá del 200), algo en la última */
	{
		int tt[100][2], k, hechas = 0, alto = 0, bien_sel, bien_pol;
		fd_set rs;
		struct timeval tv = { 0, 50000 };
		struct pollfd *pp = calloc(100, sizeof *pp);
		for (k = 0; k < 100; k++) {
			if (pipe(tt[k]) != 0) break;
			hechas++;
			if (tt[k][0] > alto) alto = tt[k][0];
		}
		MIRA(hechas == 100 && alto > 200, "100 tuberías a la vez (descriptores hasta más allá del 200)");
		if (hechas == 100) {
			write(tt[99][1], "z", 1);
			FD_ZERO(&rs);
			for (k = 0; k < 100; k++) FD_SET(tt[k][0], &rs);
			bien_sel = select(alto + 1, &rs, 0, 0, &tv) == 1 && FD_ISSET(tt[99][0], &rs) && !FD_ISSET(tt[0][0], &rs);
			MIRA(bien_sel, "select de 100 descriptores (hasta más allá del 200): solo el que tiene algo");
			for (k = 0; k < 100; k++) { pp[k].fd = tt[k][0]; pp[k].events = POLLIN; }
			bien_pol = poll(pp, 100, 50) == 1 && (pp[99].revents & POLLIN) && pp[0].revents == 0;
			MIRA(bien_pol, "poll de 100 descriptores: solo el que tiene algo");
			FD_ZERO(&rs);
			FD_SET(250, &rs);
			MIRA(select(251, &rs, 0, 0, &tv) == -1 && errno == EBADF, "select de uno sin abrir (el 250): EBADF");
			printf("  select y poll de 100 tuberías (descriptores hasta el %d)\n", alto);
		}
		for (k = 0; k < hechas; k++) { close(tt[k][0]); close(tt[k][1]); }
		free(pp);
	}
	/* epoll de una tubería */
	{
		int ep = epoll_create1(EPOLL_CLOEXEC);
		struct epoll_event ev, sal[4];
		pipe(t);
		ev.events = EPOLLIN;
		ev.data.u64 = 0x1234567890ABCDEFUL;
		MIRA(ep >= 0 && epoll_ctl(ep, EPOLL_CTL_ADD, t[0], &ev) == 0, "epoll_create1 y EPOLL_CTL_ADD");
		MIRA(epoll_ctl(ep, EPOLL_CTL_ADD, t[0], &ev) == -1 && errno == EEXIST, "EPOLL_CTL_ADD dos veces: EEXIST");
		MIRA(epoll_wait(ep, sal, 4, 50) == 0, "epoll_wait de una tubería vacía: 0 al acabar el plazo");
		write(t[1], "x", 1);
		MIRA(epoll_wait(ep, sal, 4, 50) == 1 && (sal[0].events & EPOLLIN) && sal[0].data.u64 == 0x1234567890ABCDEFUL, "epoll_wait: EPOLLIN y su dato");
		ev.events = EPOLLIN | EPOLLONESHOT;
		epoll_ctl(ep, EPOLL_CTL_MOD, t[0], &ev);
		MIRA(epoll_wait(ep, sal, 4, 0) == 1 && epoll_wait(ep, sal, 4, 0) == 0, "EPOLLONESHOT: una vez");
		close(t[1]);
		ev.events = EPOLLIN;
		epoll_ctl(ep, EPOLL_CTL_MOD, t[0], &ev);
		read(t[0], buf, 1);
		MIRA(epoll_wait(ep, sal, 4, 0) == 1 && (sal[0].events & EPOLLHUP), "sin quien escriba: EPOLLHUP");
		MIRA(epoll_ctl(ep, EPOLL_CTL_DEL, t[0], 0) == 0 && epoll_wait(ep, sal, 4, 0) == 0, "EPOLL_CTL_DEL");
		close(t[0]);
		close(ep);
		printf("  epoll de una tubería: el plazo, EPOLLIN con su dato, EPOLLONESHOT, EPOLLHUP, EPOLL_CTL_DEL\n");
	}
	/* fork, dup2 y execve: la salida de MHOLA por una tubería */
	texto = malloc(65536);
	pipe(t);
	h = fork();
	if (h == 0) {
		dup2(t[1], 1);
		close(t[0]);
		close(t[1]);
		execve("/MHOLA", args, environ);
		_exit(127);
	}
	close(t[1]);
	n = lee_todo(t[0], texto, 65536);
	close(t[0]);
	MIRA(waitpid(h, &st, 0) == h && WIFEXITED(st) && WEXITSTATUS(st) == 0, "execve de /MHOLA: acaba con 0");
	MIRA(strstr(texto, "MHOLA (por una tubería): estático, argc 2") != 0, "lo que escribe MHOLA, por la tubería");
	printf("  fork, dup2 y execve de /MHOLA: «%.*s»\n", (int)strcspn(texto, "\n"), texto);
	/* posix_spawn (clone con CLONE_VM y CLONE_VFORK) */
	pipe(t);
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, t[1], 1);
	posix_spawn_file_actions_addclose(&fa, t[0]);
	MIRA(posix_spawn(&h, "/MHOLA", &fa, 0, args, environ) == 0, "posix_spawn");
	close(t[1]);
	n = lee_todo(t[0], texto, 65536);
	close(t[0]);
	MIRA(waitpid(h, &st, 0) == h && WIFEXITED(st) && WEXITSTATUS(st) == 0 && strstr(texto, "MHOLA (por una tubería)"), "posix_spawn de /MHOLA, con su salida");
	MIRA(posix_spawn(&h, "/NOESTA", 0, 0, args, environ) == ENOENT, "posix_spawn de uno que no está: ENOENT");
	printf("  posix_spawn (clone con CLONE_VM y CLONE_VFORK) de /MHOLA, con su salida por una tubería; y de uno que no está, ENOENT\n");
	/* O_CLOEXEC al hacer execve */
	pipe2(t, O_CLOEXEC);
	h = fork();
	if (h == 0) {
		char n_[12], *a2[] = { "MPROCESOS", "cierra-fd", n_, 0 };
		snprintf(n_, sizeof n_, "%d", t[0]);
		execve("/MPROCESOS", a2, environ);
		execve("/MPROCESOSD", a2, environ);
		_exit(127);
	}
	MIRA(waitpid(h, &st, 0) == h && WEXITSTATUS(st) == 0, "pipe2 con O_CLOEXEC: cerrado en el programa nuevo");
	close(t[0]);
	close(t[1]);
	/* cinco hijos, y wait de todos */
	for (i = 0; i < 5; i++) { hs[i] = fork(); if (hs[i] == 0) { usleep(10000 * (5 - i)); _exit(20 + i); } }
	suma = 0;
	for (i = 0; i < 5; i++) { h = wait(&st); if (h > 0 && WIFEXITED(st)) suma += WEXITSTATUS(st); }
	MIRA(suma == 20 + 21 + 22 + 23 + 24 && wait(&st) == -1 && errno == ECHILD, "cinco hijos con wait, y luego ECHILD");
	/* fork con varios hilos: el hijo, solo con el que lo hace */
	pthread_create(&th, 0, dormilón, 0);
	h = fork();
	if (h == 0) { printf("  (el hijo de un proceso con 2 hilos: sigue con uno)\n"); fflush(stdout); _exit(5); }
	MIRA(waitpid(h, &st, 0) == h && WEXITSTATUS(st) == 5, "fork con 2 hilos");
	/* execve con varios hilos: los demás acaban */
	h = fork();
	if (h == 0) {
		pthread_t a, b;
		pthread_create(&a, 0, dormilón, 0);
		pthread_create(&b, 0, dormilón, 0);
		usleep(10000);
		pipe(t);
		dup2(t[1], 1);
		execve("/MHOLA", args, environ);
		_exit(127);
	}
	MIRA(waitpid(h, &st, 0) == h && WIFEXITED(st) && WEXITSTATUS(st) == 0, "execve con 3 hilos: los otros dos acaban");
	printf("  fork y execve con varios hilos; cinco hijos con wait\n");
	/* [0.14.1] (sección 53) un futex sin FUTEX_PRIVATE en memoria privada, con
	 * un fork entre el que espera y el que despierta: la página pasa a ser
	 * de copiar al escribir y el padre, al escribir en ella, se queda con
	 * otra; el que esperaba tiene que despertar igual (es lo que hace musl
	 * con el cerrojo de la lista de hilos, que el núcleo suelta y despierta
	 * al acabar cada hilo: con la clave por la página, los hilos que acababan
	 * mientras otro hacía fork se quedaban esperando para siempre) */
	{
		pthread_t fa;
		struct sigaction sa;
		long r;

		memset(&sa, 0, sizeof sa);
		sa.sa_handler = nada_s;
		sigaction(SIGUSR1, &sa, 0);
		fx.palabra = 1;
		fx.despierto = 0;
		pthread_create(&fa, 0, espera_futex, 0);
		usleep(50000);
		h = fork();
		if (h == 0) { usleep(300000); _exit(0); }
		fx.otra = 7;                    /* (la página, ya otra en el padre) */
		fx.palabra = 0;
		r = syscall(SYS_futex, &fx.palabra, FUTEX_WAKE, 1, 0, 0, 0);
		usleep(50000);
		MIRA(r == 1 && fx.despierto == 1, "FUTEX_WAKE sin FUTEX_PRIVATE despierta al que esperaba antes de un fork (la página es otra)");
		if (!fx.despierto) pthread_kill(fa, SIGUSR1);
		pthread_join(fa, 0);
		waitpid(h, &st, 0);
		signal(SIGUSR1, SIG_DFL);
		printf("  un futex compartido en memoria privada, con un fork entre medias: %ld despertado\n", r);
	}
	/* [0.14.1] (sección 53) dos hilos con un hijo de CLONE_VFORK cada uno: el
	 * que acaba pronto no suelta al hilo que espera al otro (antes la espera
	 * era del proceso entero: el primero que acababa soltaba a todos, con el
	 * otro hijo todavía en la memoria del padre) */
	{
		pthread_t fl;
		static char pila_r[16384];
		struct timespec a0, a1;
		long ms_r;

		vf_ms = -1;
		pthread_create(&fl, 0, vfork_lento, 0);
		usleep(60000);
		clock_gettime(CLOCK_MONOTONIC, &a0);
		h = clone(hijo_rápido, pila_r + sizeof pila_r, CLONE_VM | CLONE_VFORK | SIGCHLD, 0);
		clock_gettime(CLOCK_MONOTONIC, &a1);
		ms_r = (a1.tv_sec - a0.tv_sec) * 1000 + (a1.tv_nsec - a0.tv_nsec) / 1000000;
		if (h > 0) waitpid(h, &st, 0);
		pthread_join(fl, 0);
		MIRA(h > 0 && vf_ms >= 300 && ms_r < 200, "dos hilos con un hijo de CLONE_VFORK cada uno: cada uno espera al suyo");
		printf("  CLONE_VFORK desde dos hilos: el del hijo lento espera %ld ms (su hijo duerme 400); el del rápido, %ld\n", vf_ms, ms_r);
	}
	free(texto);
	return acaba("MPROCESOS");
}
