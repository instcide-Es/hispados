/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/mtormenta.c - Hispa-64 0.14.1 (docs/64/HISPA-64.md,
 * sección 53): la tormenta de procesos e hilos. Varios hilos a la vez, cada
 * uno sin parar: posix_spawn de un programa que no existe (clone con CLONE_VM
 * y CLONE_VFORK, execve que falla y _exit(127): lo que hace el Hub de
 * Ladybird al arrancar), posix_spawn de uno que sí (MHOLA -q), fork con
 * _exit, hilos que nacen y acaban (con y sin pthread_join), una señal al
 * que duerme, y descriptores que se abren y se cierran mientras otro hilo
 * hace fork o posix_spawn (sockets de UDP y de TCP, de Unix, eventfd y
 * tuberías: el hijo no puede quedarse con uno que el padre ya ha cerrado). Es la prueba de aguante de crear y acabar hilos y procesos en
 * varios procesadores: el núcleo no puede soltar el bloque de un hilo (ni
 * su pila) mientras otro procesador aún lo usa.
 * Uso: MTORMENTA [segundos [hilos]]   (5 s y 6 hilos si no se dice; con
 * 1000 + segundos, solo sockets de red que nacen y mueren contra fork; con
 * 2000 + segundos, unos abren y cierran descriptores y otros los usan a la
 * vez por su número) */
#define _GNU_SOURCE
#include "comun.h"
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <pthread.h>
#include <time.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <sys/eventfd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <poll.h>
#include <netinet/in.h>

extern char **environ;
static volatile int fin_;
static int modo_;
static volatile char vistos_[64];
static pthread_t hilos_g[32];
static volatile int n_hilos_g, listos_g;
static long descr, spawn_no, spawn_sí, forks, hilos_, sueltos, señales, malos;
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;

static void *nada(void *a) { return a; }
static void *duerme(void *a) { struct timespec t = { 0, 200000 }; nanosleep(&t, 0); return a; }
static void trata(int s) { (void)s; }

static void *vuelta(void *a)
{
	long yo = (long)a, n = 0, ds = 0, sn = 0, ss = 0, fk = 0, hl = 0, su = 0, se = 0, ml = 0;
	char *no[] = { "NOEXISTE", 0 }, *sí[] = { "MHOLA", "-q", 0 };
	pid_t h;
	int st, r, fd[8], sp[2], k;
	pthread_t t;
	pthread_attr_t at;
	void *v;

	pthread_attr_init(&at);
	pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
	pthread_attr_setstacksize(&at, 65536);
	while (!fin_ && modo_ == 2) {
		/* (2000 + segundos) unos abren y cierran descriptores sin parar y
		 * otros los usan a la vez por su número (read, write, fstat, lseek,
		 * poll, dup, fcntl): lo que dé cada llamada da igual (lo normal es
		 * EBADF o lo de otro descriptor); el núcleo no se puede parar */
		n++;
		if (yo % 3 == 0) {
			fd[0] = open("/SALUDO.TXT", O_RDONLY);
			if (pipe(sp) == 0) { fd[1] = sp[0]; fd[2] = sp[1]; } else fd[1] = fd[2] = -1;
			fd[3] = socket(AF_INET, SOCK_DGRAM, 0);
			if (socketpair(AF_UNIX, SOCK_STREAM, 0, sp) == 0) { fd[4] = sp[0]; fd[5] = sp[1]; } else fd[4] = fd[5] = -1;
			fd[6] = eventfd(1, EFD_NONBLOCK);
			for (k = 0; k < 7; k++) if (fd[k] >= 0) { if (fd[k] < 64) vistos_[fd[k]] = 1; close(fd[k]); }
			/* (el que se haya quedado esperando en un read de algo que ya
			 * no es lo que era, fuera: EINTR, como en Linux) */
			if (listos_g) for (k = 0; k < n_hilos_g; k++) if (k % 3) pthread_kill(hilos_g[k], SIGUSR1);
			ds++;
		} else {
			char t[32];
			struct stat est;
			struct pollfd pf;
			for (k = 3; k < 40; k++) {
				if (!vistos_[k]) continue;
				fcntl(k, F_SETFL, O_NONBLOCK);
				read(k, t, sizeof t);
				fstat(k, &est);
				lseek(k, 0, SEEK_SET);
				pf.fd = k; pf.events = POLLIN | POLLOUT;
				poll(&pf, 1, 0);
				r = dup(k);
				if (r >= 0) close(r);
				fcntl(k, F_GETFL);
				write(k, "", 0);
			}
			sn++;
		}
	}
	while (!fin_ && modo_ == 1) {
		/* (1000 + segundos) solo sockets de red contra fork: sin tuberías */
		n++;
		if (yo & 1) {
			for (r = 0; r < 16; r++) {
				fd[0] = socket(AF_INET, SOCK_DGRAM, 0);
				fd[1] = socket(AF_INET, SOCK_STREAM, 0);
				if (fd[0] < 0 || fd[1] < 0) ml++;
				close(fd[1]);
				close(fd[0]);
			}
			ds++;
		} else {
			h = fork();
			if (h == 0) _exit(3);
			if (h < 0 || waitpid(h, &st, 0) != h || !WIFEXITED(st) || WEXITSTATUS(st) != 3) ml++;
			fk++;
		}
	}
	while (!fin_) {
		n++;
		/* el que no existe: tres seguidos, como el Hub */
		for (r = 0; r < 3; r++) {
			if (posix_spawn(&h, "/NOEXISTE", 0, 0, no, environ) != ENOENT) ml++;
			sn++;
		}
		/* descriptores que nacen y mueren mientras los demás hacen fork */
		for (r = 0; r < 4; r++) {
			fd[0] = socket(AF_INET, SOCK_DGRAM, 0);
			fd[1] = socket(AF_INET, SOCK_STREAM, 0);
			fd[2] = eventfd(0, 0);
			if (socketpair(AF_UNIX, SOCK_STREAM, 0, sp) == 0) { fd[3] = sp[0]; fd[4] = sp[1]; } else fd[3] = fd[4] = -1;
			if (pipe(sp) == 0) { fd[5] = sp[0]; fd[6] = sp[1]; } else fd[5] = fd[6] = -1;
			for (k = 0; k < 7; k++) { if (fd[k] < 0) ml++; else close(fd[k]); }
			ds++;
		}
		/* un hilo que acaba en el acto y otro que duerme un poco */
		if (pthread_create(&t, 0, (n & 1) ? nada : duerme, (void *)n) == 0) {
			if ((n + yo) % 5 == 0) { pthread_kill(t, SIGUSR1); se++; }
			if (pthread_join(t, &v) != 0 || v != (void *)n) ml++;
			hl++;
		} else ml++;
		if (pthread_create(&t, &at, nada, 0) == 0) su++;
		if (n % 4 == yo % 4) {
			h = fork();
			if (h == 0) _exit(3);
			if (h < 0 || waitpid(h, &st, 0) != h || !WIFEXITED(st) || WEXITSTATUS(st) != 3) ml++;
			fk++;
		}
		if (n % 16 == yo) {
			if (posix_spawn(&h, "/MHOLA", 0, 0, sí, environ) != 0) ml++;
			else if (waitpid(h, &st, 0) != h || !WIFEXITED(st) || WEXITSTATUS(st) != 0) ml++;
			ss++;
		}
	}
	pthread_mutex_lock(&mx);
	descr += ds; spawn_no += sn; spawn_sí += ss; forks += fk; hilos_ += hl; sueltos += su; señales += se; malos += ml;
	pthread_mutex_unlock(&mx);
	return 0;
}

int main(int argc, char **argv)
{
	int seg = argc > 1 ? atoi(argv[1]) : 5, nh = argc > 2 ? atoi(argv[2]) : 6, i;
	pthread_t t[32];
	struct sigaction sa;

	if (seg >= 2000) { modo_ = 2; seg -= 2000; signal(SIGPIPE, SIG_IGN); }      /* (escribir en lo que sea: sin SIGPIPE) */
	else if (seg >= 1000) { modo_ = 1; seg -= 1000; }
	if (nh < 1) nh = 1;
	if (nh > 32) nh = 32;
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = trata;
	sigaction(SIGUSR1, &sa, 0);
	printf("MTORMENTA: %d s, %d hilos a la vez creando y acabando procesos e hilos; %s\n", seg, nh, cómo());
	fflush(stdout);
	for (i = 0; i < nh; i++) {
		MIRA(pthread_create(&t[i], 0, vuelta, (void *)(long)i) == 0, "pthread_create");
		hilos_g[i] = t[i];
	}
	n_hilos_g = nh;
	listos_g = 1;
	sleep(seg);
	fin_ = 1;
	listos_g = 0;
	usleep(20000);
	for (i = 0; i < nh; i++) {
		/* (con 2000 + N, el que espere en un read: una señal y fuera) */
		if (modo_ == 2) {
			struct timespec ts;
			int r = EBUSY, v;
			for (v = 0; v < 500 && r != 0; v++) {
				pthread_kill(t[i], SIGUSR1);
				clock_gettime(CLOCK_REALTIME, &ts);
				ts.tv_nsec += 20000000;
				if (ts.tv_nsec >= 1000000000) { ts.tv_sec++; ts.tv_nsec -= 1000000000; }
				r = pthread_timedjoin_np(t[i], 0, &ts);
			}
			MIRA(r == 0, "pthread_join");
		} else MIRA(pthread_join(t[i], 0) == 0, "pthread_join");
	}
	usleep(100000);         /* (los sueltos, que acaben) */
	MIRA(malos == 0, "algo ha salido mal en la tormenta");
	MIRA(modo_ == 2 ? descr > 0 && spawn_no > 0 : modo_ == 1 ? forks > 0 && descr > 0 : spawn_no > 0 && hilos_ > 0 && forks > 0, "se ha hecho de todo");
	printf("  posix_spawn de lo que no existe: %ld; de MHOLA: %ld; fork: %ld; hilos con join: %ld; sueltos: %ld; señales: %ld; tandas de descriptores: %ld; mal: %ld\n",
	       spawn_no, spawn_sí, forks, hilos_, sueltos, señales, descr, malos);
	return acaba("MTORMENTA");
}
