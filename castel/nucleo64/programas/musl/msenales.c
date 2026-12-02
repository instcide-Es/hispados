/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/msenales.c - Hispa-64, etapa 7 (docs/64/
 * HISPA-64.md, sección 13): las señales de verdad: sigaction con
 * SA_SIGINFO (si_signo, si_code, si_pid), raise y kill, la máscara
 * (sigprocmask, sigpending), los fallos del procesador atendidos (SIGSEGV
 * con si_addr, SIGFPE, SIGILL) y salir de ellos con siglongjmp, la pila de
 * las señales (sigaltstack), los registros de coma flotante intactos al
 * volver, SA_RESTART y EINTR, SIGCHLD, sigsuspend, SIG_IGN, SIGPIPE,
 * pthread_kill (tgkill) y un hijo que no llama al sistema cerrado con kill
 * (SIGTERM y SIGINT: le llega en el tic); [etapa 10] alarm y setitimer
 * (SIGALRM: una vez y con intervalo, getitimer, lo que quedaba, quitarla,
 * y que el hijo de fork no la hereda); [etapa 11] ITIMER_VIRTUAL e
 * ITIMER_PROF, getrusage y CLOCK_PROCESS_CPUTIME_ID; [0.14.1] ppoll,
 * pselect y epoll_pwait con su máscara, y la señal que llega justo cuando
 * el hilo va a dormirse; [0.15] a qué hilo va la señal del proceso (al
 * principal; y si está en su función, a él al volver, sin sacar a otro de
 * su espera). Estático y dinámico. */
#define _GNU_SOURCE
#include "comun.h"
#include <stdlib.h>
#include <signal.h>
#include <setjmp.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <pthread.h>
#include <sys/wait.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/epoll.h>
#include <sys/utsname.h>
#include <poll.h>

static volatile sig_atomic_t veces, último, código_, pid_;
static volatile void *dir_;
static volatile long tid_;
static volatile int en_alt;
static sigjmp_buf salto;
static char *alt;
static volatile int estado_hijo;

/* [0.14.1] (sección 53) ppoll con su máscara y la señal que llega justo
 * cuando el hilo va a dormirse: el hilo de la carrera (con SIGUSR2
 * bloqueada, abierta solo dentro de ppoll) */
static volatile sig_atomic_t n_usr2;
static void al_usr2(int s) { (void)s; n_usr2++; }
static int carrera_fd;
static sigset_t carrera_sin;
static volatile long carrera_lista, carrera_vuelta;
static volatile int carrera_fin;
static void *en_ppoll(void *a)
{
	struct pollfd pf;
	long v = 0;
	char c;

	(void)a;
	pf.fd = carrera_fd;
	pf.events = POLLIN;
	for (;;) {
		v++;
		carrera_lista = v;
		if (ppoll(&pf, 1, 0, &carrera_sin) == 1) read(carrera_fd, &c, 1);
		if (carrera_fin) break;
		carrera_vuelta = v;
	}
	return 0;
}

/* [0.14.1] (docs/64/HISPA-64.md, sección 53) Una señal mandada al PROCESO
 * mientras un hilo la tiene bloqueada despierta a otro hilo que espera sin
 * plazo (poll, select, epoll_wait); si el primero la desbloquea y se la lleva
 * justo entonces, al que esperaba no le queda señal: su llamada tiene que
 * seguir esperando (o dar EINTR), nunca volver con 0 («se acabó el plazo» que
 * no tenía). Con 0, el Hub de Ladybird creía que la interfaz había acabado y
 * cerraba el Navegador. Aquí: un hilo que espera en una tubería en la que no
 * hay nada y el principal que bloquea SIGUSR1, se la manda al proceso y la
 * desbloquea al cabo de un rato distinto cada vez (de 0 a unos 100 µs). */
static int tubo_e[2], ep_e;
static volatile int espera_qué, espera_fin, espera_va;
static volatile long ceros_e, eintr_e, vueltas_e;
static volatile sig_atomic_t usr1_e;

static void al_usr1(int s) { (void)s; usr1_e++; }

static void *el_que_espera(void *x)
{
	(void)x;
	espera_va = 1;
	while (!espera_fin) {
		int r;
		if (espera_qué == 0) {
			struct pollfd p = { tubo_e[0], POLLIN, 0 };
			r = poll(&p, 1, -1);
		} else if (espera_qué == 1) {
			fd_set f;
			FD_ZERO(&f);
			FD_SET(tubo_e[0], &f);
			r = select(tubo_e[0] + 1, &f, 0, 0, 0);
		} else {
			struct epoll_event e;
			r = epoll_wait(ep_e, &e, 1, -1);
		}
		vueltas_e++;
		if (r == 0) ceros_e++;
		else if (r < 0 && errno == EINTR) eintr_e++;
		else if (r > 0) break;          /* (el principal ha escrito: se acabó) */
	}
	return 0;
}

/* qué: 0 poll, 1 select, 2 epoll_wait; devuelve cuántas veces ha vuelto con 0 */
static long sin_plazo(int qué, long *señales, long *eintr)
{
	pthread_t h;
	sigset_t m;
	struct timespec t0, t1;
	struct epoll_event e = { .events = EPOLLIN };
	volatile unsigned gira;
	unsigned semilla = 12345 + qué, k;
	long n = 0;
	char c = 1;

	if (pipe(tubo_e)) return -1;
	ep_e = epoll_create1(0);
	epoll_ctl(ep_e, EPOLL_CTL_ADD, tubo_e[0], &e);
	espera_qué = qué;
	espera_fin = espera_va = 0;
	ceros_e = eintr_e = vueltas_e = 0;
	usr1_e = 0;
	sigemptyset(&m);
	sigaddset(&m, SIGUSR1);
	if (pthread_create(&h, 0, el_que_espera, 0)) return -1;
	while (!espera_va) sched_yield();
	usleep(2000);
	clock_gettime(CLOCK_MONOTONIC, &t0);
	do {
		for (k = 0; k < 200; k++, n++) {
			pthread_sigmask(SIG_BLOCK, &m, 0);
			kill(getpid(), SIGUSR1);
			semilla = semilla * 1103515245 + 12345;
			for (gira = (semilla >> 16) % 4000; gira; gira--) ;
			pthread_sigmask(SIG_UNBLOCK, &m, 0);
		}
		clock_gettime(CLOCK_MONOTONIC, &t1);
	} while (n < 60000 && (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000 < 1500);
	espera_fin = 1;
	write(tubo_e[1], &c, 1);
	pthread_join(h, 0);
	close(tubo_e[0]);
	close(tubo_e[1]);
	close(ep_e);
	*señales = n;
	*eintr = eintr_e;
	return ceros_e;
}

static void atiende(int s, siginfo_t *i, void *uc)
{
	(void)uc;
	veces++;
	último = s;
	código_ = i->si_code;
	pid_ = i->si_pid;
	tid_ = syscall(SYS_gettid);
	{ char x; en_alt = alt && &x >= alt && &x < alt + 65536; }
	/* coma flotante en la función: lo de fuera no debe cambiar */
	{ volatile double a = 1.0; int k; for (k = 0; k < 10; k++) a = a * 3.7 + 0.1; }
}

static void al_fallo(int s, siginfo_t *i, void *uc)
{
	(void)uc;
	último = s;
	código_ = i->si_code;
	dir_ = i->si_addr;
	siglongjmp(salto, 1);
}

static void al_hijo(int s, siginfo_t *i, void *uc)
{
	(void)uc;
	último = s;
	código_ = i->si_code;
	pid_ = i->si_pid;
	estado_hijo = i->si_status;
}

static void pon(int s, void (*f)(int, siginfo_t *, void *), int marcas)
{
	struct sigaction a;
	memset(&a, 0, sizeof a);
	a.sa_sigaction = f;
	a.sa_flags = SA_SIGINFO | marcas;
	sigemptyset(&a.sa_mask);
	sigaction(s, &a, 0);
}

static void *hilo_espera(void *a)
{
	(void)a;
	tid_ = 0;
	*(volatile long *)a = syscall(SYS_gettid);
	while (!veces) usleep(1000);
	return 0;
}

/* [0.15] el reparto de la señal del proceso entre sus hilos */
static volatile sig_atomic_t rep_veces, rep_otro;
static volatile int rep_dentro, rep_suelta, rep_listo, rep_eintr, rep_mandada;
static void al_reparto(int s)
{
	(void)s;
	if (syscall(SYS_gettid) != getpid()) rep_otro++;
	rep_veces++;
	/* la primera vez se queda en la función hasta que llega la segunda */
	if (rep_veces == 1) {
		rep_dentro = 1;
		while (!rep_suelta) __asm__ volatile ("pause");
	}
}
static void *rep_duerme(void *a)
{
	struct timespec d = { 0, 500000000 }, r;
	(void)a;
	rep_listo = 1;
	if (nanosleep(&d, &r) != 0) rep_eintr = 1;
	return 0;
}
static void *rep_manda(void *a)
{
	sigset_t m;
	(void)a;
	sigemptyset(&m);
	sigaddset(&m, SIGUSR1);
	pthread_sigmask(SIG_BLOCK, &m, 0);
	while (!rep_dentro) usleep(1000);
	kill(getpid(), SIGUSR1);
	rep_mandada = 1;
	usleep(50000);
	rep_suelta = 1;
	return 0;
}

int main(void)
{
	sigset_t ms, pend;
	volatile double d = 1.5;
	volatile int cero = 0, x = 0;
	volatile int *volatile mala = (volatile int *)0x10;
	pid_t h;
	int st, tubo[2];
	char c;
	ssize_t n;
	stack_t ss;
	struct timespec dur = { 2, 0 }, resto;
	pthread_t ph;
	volatile long su_tid = 0;

	printf("MSENALES: las señales de verdad; %s\n", cómo());
	/* raise (tkill) y kill */
	pon(SIGUSR1, atiende, 0);
	pon(SIGUSR2, atiende, 0);
	raise(SIGUSR1);
	MIRA(veces == 1 && último == SIGUSR1 && código_ == SI_TKILL, "raise(SIGUSR1): su función, con SI_TKILL");
	MIRA(d == 1.5, "la coma flotante, intacta al volver de la señal");
	kill(getpid(), SIGUSR2);
	MIRA(veces == 2 && último == SIGUSR2 && código_ == SI_USER && pid_ == getpid(), "kill(getpid(), SIGUSR2): SI_USER y si_pid");
	printf("  raise y kill: la función de la señal, con su siginfo; la coma flotante, intacta\n");
	/* la máscara */
	sigemptyset(&ms);
	sigaddset(&ms, SIGUSR1);
	sigprocmask(SIG_BLOCK, &ms, 0);
	raise(SIGUSR1);
	MIRA(veces == 2, "bloqueada: no llega");
	sigpending(&pend);
	MIRA(sigismember(&pend, SIGUSR1), "sigpending la tiene");
	sigprocmask(SIG_UNBLOCK, &ms, 0);
	MIRA(veces == 3 && último == SIGUSR1, "al desbloquearla, llega ya");
	printf("  sigprocmask: bloqueada no llega (sigpending la tiene); al desbloquearla, llega\n");
	/* los fallos del procesador, atendidos */
	pon(SIGSEGV, al_fallo, SA_NODEFER);
	pon(SIGFPE, al_fallo, SA_NODEFER);
	pon(SIGILL, al_fallo, SA_NODEFER);
	if (!sigsetjmp(salto, 1)) { *mala = 5; MIRA(0, "escribir en 0x10 sin fallo"); }
	MIRA(último == SIGSEGV && dir_ == (void *)0x10 && código_ == SEGV_MAPERR, "SIGSEGV: si_addr 0x10, SEGV_MAPERR");
	if (!sigsetjmp(salto, 1)) { x = 7 / cero; MIRA(0, "dividir entre cero sin fallo"); }
	MIRA(último == SIGFPE && código_ == FPE_INTDIV && x == 0, "SIGFPE: FPE_INTDIV");
	if (!sigsetjmp(salto, 1)) { __builtin_trap(); }
	MIRA(último == SIGILL && código_ == ILL_ILLOPN, "SIGILL: ILL_ILLOPN");
	if (!sigsetjmp(salto, 1)) { *(volatile int *)(void *)main = 1; MIRA(0, "escribir en el código sin fallo"); }
	MIRA(último == SIGSEGV && dir_ == (void *)main && código_ == SEGV_ACCERR, "SIGSEGV al escribir en el código: SEGV_ACCERR");
	printf("  los fallos (SIGSEGV en 0x10 y en su código, SIGFPE, SIGILL), atendidos y salidos con siglongjmp\n");
	/* la pila de las señales */
	alt = malloc(65536);
	ss.ss_sp = alt;
	ss.ss_size = 65536;
	ss.ss_flags = 0;
	MIRA(sigaltstack(&ss, 0) == 0, "sigaltstack");
	pon(SIGUSR1, atiende, SA_ONSTACK);
	raise(SIGUSR1);
	MIRA(en_alt, "SA_ONSTACK: en la pila de las señales");
	pon(SIGUSR1, atiende, 0);
	raise(SIGUSR1);
	MIRA(!en_alt, "sin SA_ONSTACK: en la de siempre");
	printf("  sigaltstack y SA_ONSTACK: la función corre en la pila de las señales\n");
	/* SA_RESTART y EINTR: read de una tubería, interrumpido por el hijo */
	pipe(tubo);
	pon(SIGUSR2, atiende, SA_RESTART);
	h = fork();
	if (h == 0) { usleep(50000); kill(getppid(), SIGUSR2); usleep(50000); write(tubo[1], "x", 1); _exit(0); }
	veces = 0;
	n = read(tubo[0], &c, 1);
	MIRA(n == 1 && c == 'x' && veces == 1, "SA_RESTART: read se repite tras la señal");
	waitpid(h, &st, 0);
	pon(SIGUSR2, atiende, 0);
	h = fork();
	if (h == 0) { usleep(50000); kill(getppid(), SIGUSR2); _exit(0); }
	veces = 0;
	n = read(tubo[0], &c, 1);
	MIRA(n == -1 && errno == EINTR && veces == 1, "sin SA_RESTART: read da EINTR");
	waitpid(h, &st, 0);
	printf("  read de una tubería interrumpido: con SA_RESTART se repite; sin él, EINTR\n");
	/* nanosleep interrumpido */
	h = fork();
	if (h == 0) { usleep(30000); kill(getppid(), SIGUSR2); _exit(0); }
	MIRA(nanosleep(&dur, &resto) == -1 && errno == EINTR && resto.tv_sec >= 1, "nanosleep de 2 s interrumpido: EINTR y lo que quedaba");
	waitpid(h, &st, 0);
	/* SIGCHLD */
	pon(SIGCHLD, al_hijo, 0);
	h = fork();
	if (h == 0) _exit(3);
	MIRA(waitpid(h, &st, 0) == h && WIFEXITED(st) && WEXITSTATUS(st) == 3, "waitpid: el hijo acaba con 3");
	MIRA(último == SIGCHLD && código_ == CLD_EXITED && pid_ == h && estado_hijo == 3, "SIGCHLD: CLD_EXITED, si_pid y si_status");
	signal(SIGCHLD, SIG_DFL);
	printf("  SIGCHLD al acabar un hijo: CLD_EXITED, con su pid y su código\n");
	/* un hijo que no llama al sistema, cerrado con kill (la señal le llega en el tic) */
	h = fork();
	if (h == 0) { volatile unsigned long k = 0; for (;;) k++; }
	usleep(50000);
	kill(h, SIGTERM);
	MIRA(waitpid(h, &st, 0) == h && WIFSIGNALED(st) && WTERMSIG(st) == SIGTERM, "un hijo que solo cuenta, cerrado con SIGTERM");
	h = fork();
	if (h == 0) { volatile unsigned long k = 0; for (;;) k++; }
	usleep(30000);
	kill(h, SIGINT);
	MIRA(waitpid(h, &st, 0) == h && WIFSIGNALED(st) && WTERMSIG(st) == SIGINT, "un hijo que solo cuenta, cerrado con SIGINT (lo de Ctrl+C)");
	printf("  un hijo que no llama al sistema, cerrado con SIGTERM y con SIGINT\n");
	/* sigsuspend */
	sigprocmask(SIG_BLOCK, &ms, 0);
	pon(SIGUSR1, atiende, 0);
	h = fork();
	if (h == 0) { usleep(30000); kill(getppid(), SIGUSR1); _exit(0); }
	veces = 0;
	sigemptyset(&pend);
	MIRA(sigsuspend(&pend) == -1 && errno == EINTR && veces == 1, "sigsuspend: espera la señal");
	sigprocmask(SIG_SETMASK, 0, &pend);
	MIRA(sigismember(&pend, SIGUSR1), "tras sigsuspend, la máscara de antes");
	sigprocmask(SIG_UNBLOCK, &ms, 0);
	waitpid(h, &st, 0);
	/* SIG_IGN y SIGPIPE */
	signal(SIGUSR1, SIG_IGN);
	veces = 0;
	raise(SIGUSR1);
	MIRA(veces == 0, "SIG_IGN: no pasa nada");
	signal(SIGPIPE, SIG_IGN);
	close(tubo[0]);
	MIRA(write(tubo[1], "y", 1) == -1 && errno == EPIPE, "escribir sin quien lea: EPIPE (SIGPIPE ignorada)");
	close(tubo[1]);
	pipe(tubo);
	close(tubo[0]);	/* antes del fork: si no, el hijo podría escribir mientras el padre aún lee */
	h = fork();
	if (h == 0) { signal(SIGPIPE, SIG_DFL); write(tubo[1], "z", 1); _exit(0); }
	close(tubo[1]);
	MIRA(waitpid(h, &st, 0) == h && WIFSIGNALED(st) && WTERMSIG(st) == SIGPIPE, "sin ignorarla, SIGPIPE cierra al hijo");
	printf("  SIG_IGN; SIGPIPE: ignorada, EPIPE; sin ignorarla, cierra el proceso\n");
	/* pthread_kill: a un hilo (tgkill) */
	pon(SIGUSR2, atiende, 0);
	veces = 0;
	pthread_create(&ph, 0, hilo_espera, (void *)&su_tid);
	while (!su_tid) usleep(1000);
	pthread_kill(ph, SIGUSR2);
	pthread_join(ph, 0);
	MIRA(veces == 1 && tid_ == su_tid, "pthread_kill: la atiende ese hilo");
	printf("  pthread_kill (tgkill): la señal la atiende el hilo %ld\n", (long)su_tid);
	/* [etapa 10] alarm y setitimer (ITIMER_REAL) */
	{
		struct itimerval it, vi;
		struct timespec a, b;
		long ms;
		unsigned q;
		pon(SIGALRM, atiende, 0);
		veces = 0;
		MIRA(alarm(0) == 0, "alarm(0) sin alarma: 0");
		clock_gettime(CLOCK_MONOTONIC, &a);
		alarm(1);
		while (!veces) pause();
		clock_gettime(CLOCK_MONOTONIC, &b);
		ms = (b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000;
		MIRA(veces == 1 && último == SIGALRM && código_ == SI_KERNEL && ms >= 990 && ms < 3000, "alarm(1): SIGALRM al segundo");
		q = alarm(5);
		MIRA(q == 0, "alarm: la de antes ya había vencido (0)");
		q = alarm(0);
		MIRA(q >= 4 && q <= 5, "alarm(0): lo que le quedaba a la de 5 s, y quitada");
		memset(&it, 0, sizeof it);
		it.it_value.tv_usec = 50000;
		it.it_interval.tv_usec = 20000;
		veces = 0;
		clock_gettime(CLOCK_MONOTONIC, &a);
		MIRA(setitimer(ITIMER_REAL, &it, 0) == 0, "setitimer: 50 ms y luego cada 20 ms");
		MIRA(getitimer(ITIMER_REAL, &vi) == 0 && vi.it_interval.tv_usec == 20000 && vi.it_value.tv_sec == 0 && vi.it_value.tv_usec > 0 && vi.it_value.tv_usec <= 50000, "getitimer: el intervalo y lo que queda");
		while (veces < 5) pause();
		clock_gettime(CLOCK_MONOTONIC, &b);
		memset(&it, 0, sizeof it);
		MIRA(setitimer(ITIMER_REAL, &it, &vi) == 0 && vi.it_interval.tv_usec == 20000, "setitimer a cero: la quita y da la de antes");
		ms = (b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000;
		MIRA(ms >= 125, "cinco SIGALRM con intervalo: 50 + 4 x 20 ms como poco");
		veces = 0;
		usleep(100000);
		MIRA(veces == 0, "quitada: no llega ninguna más");
		/* [etapa 11] las de tiempo de procesador: ITIMER_VIRTUAL (el del
		 * programa) e ITIMER_PROF; dormir no cuenta; getrusage y
		 * CLOCK_PROCESS_CPUTIME_ID, con lo gastado */
		{
			struct timespec c0, c1, w0, w1;
			struct rusage ru;
			long cpu_ms, vueltas = 0, j, ru_ms, ru_s_ms;
			volatile unsigned long k = 0;
			pon(SIGVTALRM, atiende, 0);
			pon(SIGPROF, atiende, 0);
			memset(&it, 0, sizeof it);
			it.it_value.tv_usec = 50000;
			veces = 0;
			MIRA(setitimer(ITIMER_VIRTUAL, &it, 0) == 0, "setitimer ITIMER_VIRTUAL: 50 ms del programa");
			usleep(150000);
			MIRA(veces == 0, "ITIMER_VIRTUAL: durmiendo no cuenta");
			clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &c0);
			clock_gettime(CLOCK_MONOTONIC, &w0);
			/* (el trabajo, en el programa: el reloj, de vez en cuando) */
			do {
				for (j = 0; j < 100000 && !veces; j++) k++;
				clock_gettime(CLOCK_MONOTONIC, &w1);
			} while (!veces && w1.tv_sec - w0.tv_sec < 20);
			clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &c1);
			cpu_ms = (c1.tv_sec - c0.tv_sec) * 1000 + (c1.tv_nsec - c0.tv_nsec) / 1000000;
			MIRA(veces == 1 && último == SIGVTALRM && código_ == SI_KERNEL, "ITIMER_VIRTUAL: SIGVTALRM al gastar 50 ms");
			MIRA(cpu_ms >= 30 && cpu_ms <= 2000, "CLOCK_PROCESS_CPUTIME_ID: lo gastado (unos 50 ms)");
			memset(&it, 0, sizeof it);
			it.it_value.tv_usec = 30000;
			it.it_interval.tv_usec = 30000;
			veces = 0;
			MIRA(setitimer(ITIMER_PROF, &it, 0) == 0, "setitimer ITIMER_PROF: 30 ms y luego cada 30");
			MIRA(getitimer(ITIMER_PROF, &vi) == 0 && vi.it_interval.tv_usec == 30000 && vi.it_value.tv_usec > 0 && vi.it_value.tv_usec <= 30000, "getitimer ITIMER_PROF");
			clock_gettime(CLOCK_MONOTONIC, &w0);
			do {
				for (j = 0; j < 100000 && veces < 3; j++) k++;
				getppid();      /* (también lo del núcleo por él) */
				clock_gettime(CLOCK_MONOTONIC, &w1);
			} while (veces < 3 && w1.tv_sec - w0.tv_sec < 20);
			MIRA(veces >= 3 && último == SIGPROF, "ITIMER_PROF: tres SIGPROF, una cada 30 ms gastados");
			memset(&it, 0, sizeof it);
			MIRA(setitimer(ITIMER_PROF, &it, &vi) == 0 && vi.it_interval.tv_usec == 30000, "ITIMER_PROF quitada");
			vueltas = veces;
			usleep(50000);
			MIRA(veces == vueltas, "quitada: ninguna más");
			/* [etapa 11 b] lo del programa, 50 ms como poco (ITIMER_VIRTUAL);
			 * y con lo del núcleo por él, 50 + 90 (ITIMER_PROF), menos lo
			 * que se va en contar de 10 en 10 ms. Antes se pedían 80 ms del
			 * programa solo, y con KVM falló una vez: allí leer el HPET
			 * (clock_gettime) es salir a QEMU, y mucho de lo de ITIMER_PROF
			 * es del núcleo */
			getrusage(RUSAGE_SELF, &ru);
			ru_ms = ru.ru_utime.tv_sec * 1000 + ru.ru_utime.tv_usec / 1000;
			ru_s_ms = ru.ru_stime.tv_sec * 1000 + ru.ru_stime.tv_usec / 1000;
			MIRA(ru_ms >= 40 && ru_ms + ru_s_ms >= 110, "getrusage: el tiempo del programa (50 ms o más) y, con el del núcleo por él, 140 ms o más");
			MIRA(setitimer(3, &it, 0) == -1 && errno == EINVAL, "setitimer de una que no hay: EINVAL");
			printf("  ITIMER_VIRTUAL y ITIMER_PROF: SIGVTALRM y SIGPROF al gastar el procesador (%ld ms medidos con CLOCK_PROCESS_CPUTIME_ID)\n", cpu_ms);
			printf("  getrusage: %ld ms del programa y %ld del núcleo por él\n", ru_ms, ru_s_ms);
		}
		alarm(10);
		h = fork();
		if (h == 0) _exit(alarm(0) == 0 ? 0 : 1);
		MIRA(waitpid(h, &st, 0) == h && WIFEXITED(st) && WEXITSTATUS(st) == 0, "fork: el hijo no hereda la alarma");
		MIRA(alarm(0) >= 9, "y la del padre sigue");
		printf("  alarm y setitimer: SIGALRM a su tiempo (%ld ms las cinco del intervalo)\n", ms);
	}
	/* [0.14.1] la señal al proceso que se lleva otro hilo: el que espera sin plazo no vuelve con 0 */
	{
		struct sigaction sa;
		long c0, c1, c2, n0, n1, n2, e0, e1, e2;

		memset(&sa, 0, sizeof sa);
		sa.sa_handler = al_usr1;
		sigaction(SIGUSR1, &sa, 0);
		c0 = sin_plazo(0, &n0, &e0);
		c1 = sin_plazo(1, &n1, &e1);
		c2 = sin_plazo(2, &n2, &e2);
		MIRA(c0 == 0, "poll sin plazo no vuelve con 0 cuando otro hilo se lleva la señal del proceso");
		MIRA(c1 == 0, "select sin plazo, tampoco");
		MIRA(c2 == 0, "epoll_wait sin plazo, tampoco");
		printf("  la señal del proceso que se lleva otro hilo: %ld, %ld y %ld señales; poll, select y epoll_wait sin plazo vuelven con 0 %ld, %ld y %ld veces (con EINTR, %ld, %ld y %ld)\n",
		       n0, n1, n2, c0, c1, c2, e0, e1, e2);
		signal(SIGUSR1, SIG_DFL);
	}
	/* [0.14.1] ppoll, pselect y epoll_pwait con su máscara, y la señal que
	 * llega justo cuando el hilo va a dormirse (sección 53) */
	{
		struct sigaction sa;
		sigset_t con, sin, ahora;
		struct pollfd pf;
		struct epoll_event ev;
		fd_set fs;
		int t[2], ep, r, e;
		char c = 'x';
		pthread_t th;
		struct timespec t0, t1;
		long rondas = 0, colgadas = 0, vuelta;
		unsigned long az = 12345;

		memset(&sa, 0, sizeof sa);
		sa.sa_handler = al_usr2;
		sigaction(SIGUSR2, &sa, 0);
		sigemptyset(&con);
		sigaddset(&con, SIGUSR2);
		sigprocmask(SIG_BLOCK, &con, &sin);     /* (sin: la de antes, con SIGUSR2 abierta) */
		sigdelset(&sin, SIGUSR2);
		pipe(t);
		pf.fd = t[0];
		pf.events = POLLIN;
		/* bloqueada fuera y pendiente: la llamada la abre, se entrega y da EINTR; al volver, bloqueada otra vez */
		n_usr2 = 0;
		raise(SIGUSR2);
		r = ppoll(&pf, 1, 0, &sin);
		e = errno;
		sigprocmask(SIG_BLOCK, 0, &ahora);
		MIRA(r == -1 && e == EINTR && n_usr2 == 1 && sigismember(&ahora, SIGUSR2), "ppoll con su máscara: la señal pendiente la interrumpe (EINTR), se atiende y la máscara de antes vuelve");
		n_usr2 = 0;
		raise(SIGUSR2);
		FD_ZERO(&fs);
		FD_SET(t[0], &fs);
		r = pselect(t[0] + 1, &fs, 0, 0, 0, &sin);
		e = errno;
		sigprocmask(SIG_BLOCK, 0, &ahora);
		MIRA(r == -1 && e == EINTR && n_usr2 == 1 && sigismember(&ahora, SIGUSR2), "pselect con su máscara: lo mismo");
		ep = epoll_create1(0);
		ev.events = EPOLLIN;
		ev.data.fd = t[0];
		epoll_ctl(ep, EPOLL_CTL_ADD, t[0], &ev);
		n_usr2 = 0;
		raise(SIGUSR2);
		r = epoll_pwait(ep, &ev, 1, -1, &sin);
		e = errno;
		sigprocmask(SIG_BLOCK, 0, &ahora);
		MIRA(r == -1 && e == EINTR && n_usr2 == 1 && sigismember(&ahora, SIGUSR2), "epoll_pwait con su máscara: lo mismo (antes la señal se quedaba sin entregar)");
		close(ep);
		/* con algo listo, la llamada da su resultado y la señal sigue pendiente y bloqueada */
		n_usr2 = 0;
		write(t[1], &c, 1);
		raise(SIGUSR2);
		r = ppoll(&pf, 1, 0, &sin);
		sigpending(&ahora);
		MIRA(r == 1 && n_usr2 == 0 && sigismember(&ahora, SIGUSR2), "ppoll con algo listo: da su resultado y la señal sigue pendiente, sin entregar");
		read(t[0], &c, 1);
		sigprocmask(SIG_UNBLOCK, &con, 0);
		sigprocmask(SIG_BLOCK, &con, 0);
		MIRA(n_usr2 == 1, "y se entrega al abrirla");
		/* la carrera: un hilo espera en ppoll (la señal, abierta solo en la
		 * espera) y este se la manda justo cuando entra: siempre lo
		 * interrumpe. Antes, la que llegaba entre mirar las señales y
		 * dormirse no lo despertaba, y se quedaba esperando para siempre */
		carrera_fd = t[0];
		carrera_sin = sin;
		carrera_fin = 0;
		carrera_lista = carrera_vuelta = 0;
		pthread_create(&th, 0, en_ppoll, 0);
		clock_gettime(CLOCK_MONOTONIC, &t0);
		for (;;) {
			vuelta = rondas + 1;
			while (carrera_lista != vuelta) ;
			az = az * 6364136223846793005UL + 1442695040888963407UL;
			for (r = (int)((az >> 33) % 3000); r > 0; r--) __asm__ volatile ("pause");
			pthread_kill(th, SIGUSR2);
			clock_gettime(CLOCK_MONOTONIC, &t1);
			while (carrera_vuelta != vuelta) {
				struct timespec t2;
				clock_gettime(CLOCK_MONOTONIC, &t2);
				if ((t2.tv_sec - t1.tv_sec) * 1000 + (t2.tv_nsec - t1.tv_nsec) / 1000000 > 1500) {
					/* (colgado: se le saca con un octeto por la tubería) */
					colgadas++;
					write(t[1], &c, 1);
					while (carrera_vuelta != vuelta) ;
					break;
				}
			}
			rondas++;
			clock_gettime(CLOCK_MONOTONIC, &t1);
			if (rondas >= 40000 || colgadas >= 3 || (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000 > 2500) break;
		}
		carrera_fin = 1;
		while (carrera_lista != rondas + 1) ;
		pthread_kill(th, SIGUSR2);
		pthread_join(th, 0);
		MIRA(colgadas == 0 && rondas > 0, "la señal que llega justo cuando el hilo va a dormirse en ppoll lo interrumpe siempre");
		printf("  ppoll, pselect y epoll_pwait con su máscara; la señal justo al dormirse: %ld rondas, %ld colgadas\n", rondas, colgadas);
		sigprocmask(SIG_UNBLOCK, &con, 0);
		signal(SIGUSR2, SIG_DFL);
		close(t[0]);
		close(t[1]);
	}
	/* [0.15] la señal del proceso: al hilo principal (que no la bloquea),
	 * aunque otro esté durmiendo; y la que llega mientras el principal está
	 * en su función (la tiene bloqueada por eso), para él al volver: el
	 * otro sigue durmiendo (antes se la llevaba él y nanosleep volvía con
	 * EINTR: el Hub de Ladybird acababa con 1). Linux se la da al otro: la
	 * prueba es solo de Hispa-64 */
	{
		struct utsname u;
		pthread_t td, tm;
		uname(&u);
		if (strstr(u.sysname, "Hispa")) {
			sigset_t con;
			sigemptyset(&con);
			sigaddset(&con, SIGUSR1);
			sigprocmask(SIG_UNBLOCK, &con, 0);
			signal(SIGUSR1, al_reparto);
			pthread_create(&td, 0, rep_duerme, 0);	/* (este, con SIGUSR1 sin bloquear: lo que se prueba) */
			while (!rep_listo) usleep(1000);
			usleep(20000);
			/* (auditoría 02/12/2026) rep_manda nace con SIGUSR1 ya bloqueada
			 * (la hereda): si no, entre pthread_create y su pthread_sigmask,
			 * el kill del principal (que deja la señal pendiente en el
			 * proceso) se la podía llevar él, y se quedaba en al_reparto
			 * esperando un rep_suelta que solo pone él: la batería se
			 * colgaba en pthread_join (2 de 8 arranques, 8 procesadores).
			 * Y la espera de después, con plazo */
			sigprocmask(SIG_BLOCK, &con, 0);
			pthread_create(&tm, 0, rep_manda, 0);
			sigprocmask(SIG_UNBLOCK, &con, 0);
			kill(getpid(), SIGUSR1);
			pthread_join(tm, 0);
			{
				int plazo = 5000;

				while (rep_veces < 2 && !rep_eintr && plazo-- > 0)
					usleep(1000);
			}
			pthread_join(td, 0);
			MIRA(rep_otro == 0, "la señal del proceso, al hilo principal");
			MIRA(rep_veces == 2, "la que llega mientras está en su función, también a él, al volver");
			MIRA(rep_eintr == 0, "y el otro hilo sigue durmiendo (nanosleep sin EINTR)");
			printf("  el reparto de la señal del proceso: %d veces en el principal, %d en otro; el que dormía, %s\n",
				(int)rep_veces - (int)rep_otro, (int)rep_otro, rep_eintr ? "despertado (EINTR)" : "sin despertar");
			signal(SIGUSR1, SIG_DFL);
		}
	}
	return acaba("MSENALES");
}
