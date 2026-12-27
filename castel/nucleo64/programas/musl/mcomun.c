/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/mcomun.c - Hispa-64 (K-1, docs/64/SERVIDOR.md,
 * apartado 20.11): la memoria compartida anónima (mmap con MAP_SHARED |
 * MAP_ANONYMOUS) entre un proceso y los que salen de él con fork. Lo que
 * tiene que pasar, en Hispa-64 igual que en Linux (el programa corre en los
 * dos y dice lo mismo):
 *   - lo que cualquiera escribe lo leen los demás, también en las páginas
 *     que nadie había tocado antes de fork (el fallo K-1: cada uno se
 *     quedaba con su página), las toque primero el padre o el hijo;
 *   - varias generaciones (hasta el tataranieto), varias regiones a la vez,
 *     una región grande tocada a saltos (1 GB y 64 GB: las páginas se ponen
 *     al tocarlas, no al pedirla);
 *   - munmap de un trozo (antes y después de fork) no descoloca el resto;
 *   - un proceso acaba, o quita la región, y los demás siguen con ella;
 *   - una región nueva en la misma dirección no es la de antes;
 *   - mprotect (solo leer, nada, otra vez de escribir) en uno no cambia lo
 *     del otro ni pierde lo escrito;
 *   - las páginas nuevas están a cero;
 *   - los hilos de un proceso y otro proceso que tocan por primera vez la
 *     misma página a la vez se quedan todos con la misma (la suma, exacta);
 *   - un semáforo entre procesos (futex sin FUTEX_PRIVATE) en una página
 *     tocada después de fork;
 *   - execve suelta la región del que lo hace y los demás siguen con ella;
 *   - MAP_PRIVATE sigue siendo privada (copiar al escribir, en los dos
 *     sentidos), tocada antes o después de fork;
 *   - los hermanos: un memfd puesto con mmap antes de darle tamaño
 *     (ftruncate) y MAP_SHARED de escribir de un archivo, tocados después
 *     de fork; y RLIMIT_AS cuenta las regiones compartidas.
 *   - lo PRIVADO sigue privado (que el arreglo no comparta de más): el
 *     montón (brk y mmap), los datos, la pila, MAP_PRIVATE sin tocar y una
 *     región privada puesta encima de un trozo de la común; padre, hijo y
 *     nieto escriben después de fork y ninguno ve lo de otro;
 *   - un candado entre procesos (PTHREAD_PROCESS_SHARED) preparado por un
 *     hijo y un contador, en páginas tocadas después de fork: 4 procesos,
 *     ni una suma perdida (lo que falla callado si cada uno lleva su página);
 *   - (solo en Hispa-64, con 1 GB libre o menos) un hijo toca más memoria
 *     común de la que queda: se cierra él, el padre sigue con la suya, la
 *     memoria vuelve.
 * Estático (MCOMUN) y dinámico (MCOMUND). */
#define _GNU_SOURCE
#include "comun.h"
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <setjmp.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <sched.h>
#include <sys/utsname.h>
#include <sys/wait.h>

#define PG 4096L
#define RW (PROT_READ | PROT_WRITE)

static sigjmp_buf salto;
static void al_fallo(int s) { (void)s; siglongjmp(salto, 1); }
static int lee(volatile char *p) { if (sigsetjmp(salto, 1)) return 0; (void)*p; return 1; }
static int escribe(volatile char *p, char c) { if (sigsetjmp(salto, 1)) return 0; *p = c; return 1; }

static char *comun(size_t n)
{
	char *m = mmap(0, n, RW, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	if (m == MAP_FAILED) { printf("  MAL: mmap compartida de %lu octetos: errno %d\n", (unsigned long)n, errno); exit(1); }
	return m;
}

/* el código con el que acaba el hijo (128 + señal si lo cierra una) */
static int fin(pid_t h)
{
	int st;
	if (h < 0 || waitpid(h, &st, 0) != h) return -1;
	return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}

static int ceros(const char *p, size_t n)
{
	size_t i;
	for (i = 0; i < n; i++) if (p[i]) return 0;
	return 1;
}

static void dile(int fd) { char c = 1; while (write(fd, &c, 1) < 0 && errno == EINTR) ; }
static void oye(int fd) { char c; while (read(fd, &c, 1) < 0 && errno == EINTR) ; }

/* ---- lo básico: el fallo K-1 ---- */
static void basico(void)
{
	char *m = comun(64 * PG);
	int a[2], b[2], ok;
	volatile long *c;
	long i;
	pid_t h;
	pipe(a); pipe(b);
	m[0] = 'P';                                     /* tocada antes de fork */
	h = fork();
	if (h == 0) {
		ok = m[0] == 'P' && ceros(m + PG, PG);
		strcpy(m + PG, "hijo");                      /* el hijo la toca el primero */
		m[3 * PG + 100] = 'h';
		dile(a[1]);
		oye(b[0]);
		ok = ok && !strcmp(m + 2 * PG, "padre") && m[4 * PG + 7] == 'p';
		m[0] = 'H';
		_exit(ok ? 0 : 1);
	}
	oye(a[0]);
	MIRA(!strcmp(m + PG, "hijo") && m[3 * PG + 100] == 'h', "lo que el hijo escribe en páginas que nadie había tocado antes de fork, el padre lo lee");
	strcpy(m + 2 * PG, "padre");                    /* el padre la toca el primero, después de fork */
	m[4 * PG + 7] = 'p';
	dile(b[1]);
	MIRA(fin(h) == 0, "el hijo lee lo de antes de fork, ve a cero lo que nadie ha tocado y lee lo que el padre escribe después de fork");
	MIRA(m[0] == 'H', "la página tocada antes de fork sigue compartida");
	close(a[0]); close(a[1]); close(b[0]); close(b[1]);
	/* los dos suman a la vez en una página que ninguno había tocado */
	c = (volatile long *)(m + 10 * PG);
	h = fork();
	if (h == 0) {
		for (i = 0; i < 20000; i++) __atomic_add_fetch(&c[3], 1, __ATOMIC_SEQ_CST);
		_exit(0);
	}
	for (i = 0; i < 20000; i++) __atomic_add_fetch(&c[3], 1, __ATOMIC_SEQ_CST);
	MIRA(fin(h) == 0 && c[3] == 40000, "padre e hijo suman a la vez en una página nueva: la cuenta, exacta");
	MIRA(ceros(m + 5 * PG, 5 * PG) && ceros(m + 11 * PG, 53 * PG), "lo que nadie ha tocado, a cero");
	munmap(m, 64 * PG);
	printf("  padre e hijo: las páginas tocadas antes y después de fork, por uno y por otro, son las mismas para los dos\n");
}

/* ---- varias generaciones: cada una toca su página después de nacer ---- */
#define GENS 5
static int generacion(char *m, int g)
{
	pid_t h;
	int k, ok = 1, r;
	if (g == GENS) {
		for (k = 0; k < GENS; k++) if (m[(20 + k) * PG] != k + 1) ok = 0;
		m[(20 + GENS) * PG] = GENS + 1;
		return ok;
	}
	h = fork();
	if (h == 0) {
		m[(20 + g) * PG] = g + 1;                    /* (la toca el primero, recién nacido) */
		_exit(generacion(m, g + 1) ? 0 : 1);
	}
	r = fin(h);
	/* lo de todos los que han venido después, a la vista de este */
	for (k = g; k <= GENS; k++) if (m[(20 + k) * PG] != k + 1) ok = 0;
	return ok && r == 0;
}

static void generaciones(void)
{
	char *m = comun(40 * PG);
	int a[2], b[2];
	pid_t h, n;
	pipe(a); pipe(b);
	h = fork();
	if (h == 0) {
		n = fork();
		if (n == 0) {
			m[7 * PG] = 'N';
			dile(a[1]);
			oye(b[0]);
			_exit(m[8 * PG] == 'A' && m[9 * PG] == 'H' ? 0 : 1);
		}
		m[9 * PG] = 'H';
		dile(a[1]);
		_exit(fin(n));
	}
	oye(a[0]); oye(a[0]);
	MIRA(m[7 * PG] == 'N' && m[9 * PG] == 'H', "lo que escriben el nieto y el hijo, el abuelo lo lee");
	m[8 * PG] = 'A';
	dile(b[1]);
	MIRA(fin(h) == 0, "el nieto lee lo que escriben el abuelo y el hijo después de nacer él");
	close(a[0]); close(a[1]); close(b[0]); close(b[1]);
	MIRA(generacion(m, 0), "cinco generaciones encadenadas: cada una ve lo de todas las demás");
	munmap(m, 40 * PG);
	printf("  %d generaciones (fork tras fork): la región es la misma para todas\n", GENS + 1);
}

/* ---- varias regiones a la vez, y una grande ---- */
static void regiones(void)
{
	enum { R = 8, P = 16 };
	char *m[R], *g, *gg;
	int r, p, ok;
	long i;
	size_t gb = (size_t)1 << 30, gg_l = (size_t)64 << 30;
	pid_t h;
	for (r = 0; r < R; r++) m[r] = comun(P * PG);
	h = fork();
	if (h == 0) {
		for (r = 0; r < R; r++) for (p = (r & 1); p < P; p += 2) m[r][p * PG + p] = (char)(r * P + p + 1);
		_exit(0);
	}
	for (r = 0; r < R; r++) for (p = !(r & 1); p < P; p += 2) m[r][p * PG + p] = (char)(r * P + p + 1);
	ok = fin(h) == 0;
	for (r = 0; r < R; r++) for (p = 0; p < P; p++) if (m[r][p * PG + p] != (char)(r * P + p + 1)) ok = 0;
	MIRA(ok, "ocho regiones a la vez, la mitad de cada una tocada por el padre y la otra mitad por el hijo: cada página, la suya");
	for (r = 0; r < R; r++) munmap(m[r], P * PG);
	/* 1 GB, una página cada 4 MB; y 64 GB, tres páginas: se ponen al tocarlas */
	g = mmap(0, gb, RW, MAP_SHARED | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	gg = mmap(0, gg_l, RW, MAP_SHARED | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	MIRA(g != MAP_FAILED && gg != MAP_FAILED, "una región compartida de 1 GB y otra de 64 GB (sin tocar, no gastan)");
	if (g == MAP_FAILED || gg == MAP_FAILED) return;
	h = fork();
	if (h == 0) {
		for (i = 0; i < 256; i++) *(long *)(g + i * (4L << 20) + 8) = i * 7 + 1;
		gg[0] = 'a'; gg[gg_l / 2 + 5 * PG + 1] = 'b'; gg[gg_l - 1] = 'c';
		_exit(0);
	}
	ok = fin(h) == 0;
	for (i = 0; i < 256; i++) if (*(long *)(g + i * (4L << 20) + 8) != i * 7 + 1) ok = 0;
	MIRA(ok, "1 GB: lo que el hijo escribe en 256 páginas a saltos, el padre lo lee");
	MIRA(gg[0] == 'a' && gg[gg_l / 2 + 5 * PG + 1] == 'b' && gg[gg_l - 1] == 'c' && ceros(gg + PG, PG) && ceros(gg + gg_l - 2 * PG, PG),
	     "64 GB: la primera página, una del medio y la última");
	MIRA(munmap(g, gb) == 0 && munmap(gg, gg_l) == 0, "las dos grandes, soltadas");
	printf("  8 regiones a la vez; 1 GB tocado a saltos y 64 GB con tres páginas\n");
}

/* ---- munmap de un trozo; un proceso acaba o la quita; otra en su sitio ---- */
static void trozos(void)
{
	char *m = comun(8 * PG), *o, *n;
	int a[2], b[2], ok;
	pid_t h, h2;
	/* un agujero en medio antes de fork: los dos trozos siguen siendo de la misma */
	munmap(m + 2 * PG, 2 * PG);
	h = fork();
	if (h == 0) { m[1 * PG + 1] = 'u'; m[5 * PG + 5] = 'c'; m[7 * PG + 7] = 's'; _exit(0); }
	MIRA(fin(h) == 0 && m[1 * PG + 1] == 'u' && m[5 * PG + 5] == 'c' && m[7 * PG + 7] == 's' && !lee(m + 2 * PG) && !lee(m + 3 * PG),
	     "munmap de dos páginas del medio antes de fork: el resto, cada página en su sitio; el agujero, SIGSEGV");
	/* después de fork: el padre quita la primera mitad; el hijo sigue con toda */
	pipe(a); pipe(b);
	h = fork();
	if (h == 0) {
		oye(b[0]);
		ok = m[1 * PG + 1] == 'u' && escribe(m, 'z');
		m[6 * PG + 6] = 'x';
		dile(a[1]);
		_exit(ok ? 0 : 1);
	}
	munmap(m, 4 * PG);
	dile(b[1]);
	oye(a[0]);
	MIRA(fin(h) == 0 && m[6 * PG + 6] == 'x' && !lee(m + PG), "munmap de la mitad en el padre después de fork: el hijo sigue con toda y el padre lee en la otra mitad lo del hijo");
	munmap(m + 4 * PG, 4 * PG);
	close(a[0]); close(a[1]); close(b[0]); close(b[1]);
	/* un hijo escribe y acaba; otro lo lee después; el padre la quita y el segundo sigue */
	m = comun(8 * PG);
	pipe(a); pipe(b);
	h2 = fork();
	if (h2 == 0) {
		oye(b[0]);
		ok = !strcmp(m + 3 * PG, "del que acabó");
		strcpy(m + 4 * PG, "del segundo");
		dile(a[1]);
		oye(b[0]);                                   /* (el padre ya la ha quitado) */
		ok = ok && !strcmp(m + 3 * PG, "del que acabó") && !strcmp(m + 4 * PG, "del segundo") && escribe(m + 5 * PG, 'q') && m[5 * PG] == 'q';
		_exit(ok ? 0 : 1);
	}
	h = fork();
	if (h == 0) { strcpy(m + 3 * PG, "del que acabó"); _exit(0); }
	ok = fin(h) == 0;
	dile(b[1]);
	oye(a[0]);
	ok = ok && !strcmp(m + 4 * PG, "del segundo");
	munmap(m, 8 * PG);
	dile(b[1]);
	MIRA(fin(h2) == 0 && ok, "un hijo escribe y acaba, su hermano lo lee después; el padre quita la región y el hermano sigue con ella");
	close(a[0]); close(a[1]); close(b[0]); close(b[1]);
	/* otra región en la misma dirección no es la de antes */
	o = comun(4 * PG);
	o[0] = 'v';
	pipe(a); pipe(b);
	h = fork();
	if (h == 0) {
		oye(b[0]);
		ok = o[0] == 'v' && ceros(o + PG, 3 * PG);
		o[2 * PG] = 'h';
		dile(a[1]);
		_exit(ok ? 0 : 1);
	}
	n = mmap(o, 4 * PG, RW, MAP_SHARED | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	ok = n == o && ceros(n, 4 * PG);
	n[PG] = 'n'; n[0] = 'n';
	dile(b[1]);
	oye(a[0]);
	MIRA(fin(h) == 0 && ok && n[2 * PG] == 0 && n[0] == 'n', "una región nueva en la misma dirección (MAP_FIXED) no es la de antes: ni el padre ve lo del hijo ni el hijo lo del padre");
	munmap(n, 4 * PG);
	close(a[0]); close(a[1]); close(b[0]); close(b[1]);
	printf("  munmap de un trozo (antes y después de fork), un proceso que acaba, la región quitada por uno, otra en su sitio\n");
}

/* ---- mprotect ---- */
static void permisos(void)
{
	char *m = comun(8 * PG);
	int a[2], b[2], ok;
	pid_t h;
	mprotect(m + PG, PG, PROT_READ);                /* (sin tocar: de solo leer antes de fork) */
	mprotect(m + 2 * PG, PG, PROT_NONE);
	pipe(a); pipe(b);
	h = fork();
	if (h == 0) {
		ok = !escribe(m + PG, 'x') && !lee(m + 2 * PG);         /* (hereda los permisos) */
		mprotect(m + PG, 2 * PG, RW);
		m[PG + 9] = 'e'; m[2 * PG + 9] = 'f'; m[3 * PG + 9] = 'g';
		dile(a[1]);
		oye(b[0]);
		ok = ok && m[2 * PG + 10] == 'P' && m[3 * PG + 10] == 'Q';
		_exit(ok ? 0 : 1);
	}
	oye(a[0]);
	MIRA(m[PG + 9] == 'e' && !escribe(m + PG, 'x') && m[PG] == 0, "de solo leer en el padre: lee lo que escribe el hijo (que se la ha puesto de escribir) y él no puede escribir");
	MIRA(!lee(m + 2 * PG), "PROT_NONE en el padre: SIGSEGV aunque el hijo la tenga de escribir");
	mprotect(m + 2 * PG, PG, RW);
	MIRA(m[2 * PG + 9] == 'f', "otra vez de escribir: está lo que escribió el hijo mientras tanto");
	m[2 * PG + 10] = 'P';
	mprotect(m + 3 * PG, PG, PROT_NONE);            /* (ya tocada por el hijo, aún no por el padre) */
	mprotect(m + 3 * PG, PG, RW);
	MIRA(m[3 * PG + 9] == 'g', "PROT_NONE y otra vez de escribir en una página ya puesta: no se pierde nada");
	m[3 * PG + 10] = 'Q';
	dile(b[1]);
	MIRA(fin(h) == 0, "el hijo: los permisos heredados, y lee lo que el padre escribe tras cambiar los suyos");
	munmap(m, 8 * PG);
	close(a[0]); close(a[1]); close(b[0]); close(b[1]);
	printf("  mprotect (solo leer, nada, otra vez de escribir): cada uno con sus permisos, la misma memoria\n");
}

/* ---- los hilos, y varios a la vez sobre páginas nuevas ---- */
enum { NPAG = 192, VECES = 3 };
static volatile long *carrera_m;
static volatile int *salida;

static void *corredor(void *x)
{
	long i, k;
	(void)x;
	while (!__atomic_load_n(salida, __ATOMIC_SEQ_CST)) ;
	for (i = 0; i < NPAG; i++)
		for (k = 0; k < VECES; k++) __atomic_add_fetch(&carrera_m[i * (PG / 8) + (i & 255)], 1, __ATOMIC_SEQ_CST);
	return 0;
}

static void *hilo_toca(void *x) { strcpy((char *)x, "desde un hilo"); return 0; }

static void hilos(void)
{
	char *m = comun((NPAG + 4) * PG);
	pthread_t t[2];
	pid_t h[2];
	long i;
	int k, ok;
	sem_t *s;
	struct timespec ts;
	/* un hilo del hijo toca el primero */
	h[0] = fork();
	if (h[0] == 0) {
		pthread_create(&t[0], 0, hilo_toca, m + PG);
		pthread_join(t[0], 0);
		_exit(0);
	}
	MIRA(fin(h[0]) == 0 && !strcmp(m + PG, "desde un hilo"), "lo que escribe un hilo del hijo en una página nueva, el padre lo lee");
	/* dos hijos con dos hilos cada uno y el padre con dos más, todos a la vez por las mismas páginas nuevas */
	salida = (volatile int *)m;
	*salida = 0;
	carrera_m = (volatile long *)(m + 4 * PG);
	for (k = 0; k < 2; k++) {
		h[k] = fork();
		if (h[k] == 0) {
			pthread_create(&t[0], 0, corredor, 0);
			pthread_create(&t[1], 0, corredor, 0);
			pthread_join(t[0], 0);
			pthread_join(t[1], 0);
			_exit(0);
		}
	}
	pthread_create(&t[0], 0, corredor, 0);
	pthread_create(&t[1], 0, corredor, 0);
	usleep(20000);
	__atomic_store_n(salida, 1, __ATOMIC_SEQ_CST);
	pthread_join(t[0], 0);
	pthread_join(t[1], 0);
	ok = fin(h[0]) == 0;
	ok = fin(h[1]) == 0 && ok;
	for (i = 0; i < NPAG; i++) if (carrera_m[i * (PG / 8) + (i & 255)] != 6 * VECES) ok = 0;
	MIRA(ok, "seis hilos de tres procesos tocan a la vez por primera vez las mismas páginas: todos, la misma (la suma de cada una, exacta)");
	/* un semáforo entre procesos en una página que pone el hijo después de fork */
	s = (sem_t *)(m + 2 * PG);
	h[0] = fork();
	if (h[0] == 0) {
		sem_init(s, 1, 0);
		m[3 * PG] = 1;                               /* (ya está puesto) */
		usleep(50000);
		sem_post(s);
		_exit(0);
	}
	for (i = 0; i < 2000 && !m[3 * PG]; i++) usleep(1000);
	clock_gettime(CLOCK_REALTIME, &ts);
	ts.tv_sec += 10;
	MIRA(m[3 * PG] == 1 && sem_timedwait(s, &ts) == 0, "un semáforo entre procesos (futex) en una página puesta después de fork: el padre despierta");
	fin(h[0]);
	munmap(m, (NPAG + 4) * PG);
	printf("  los hilos: uno del hijo, seis de tres procesos a la vez sobre %d páginas nuevas, un semáforo entre procesos\n", (int)NPAG);
}

/* ---- execve; MAP_PRIVATE; los hermanos ---- */
static void lo_demas(const char *yo)
{
	char *m = comun(4 * PG), *p, *f;
	int a[2], b[2], ok, fd;
	pid_t h;
	struct rlimit rl;
	struct utsname un;
	/* el hijo escribe y se cambia por otro programa (este, con «nada»): la región sigue en el padre */
	h = fork();
	if (h == 0) {
		strcpy(m + PG, "antes de execve");
		execl(yo, yo, "nada", (char *)0);
		_exit(9);
	}
	MIRA(fin(h) == 0 && !strcmp(m + PG, "antes de execve"), "execve en el hijo: se cambia de programa y el padre sigue con la región y con lo escrito");
	munmap(m, 4 * PG);
	/* MAP_PRIVATE: copiar al escribir, en los dos sentidos */
	p = mmap(0, 8 * PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	strcpy(p, "antes");
	pipe(a); pipe(b);
	h = fork();
	if (h == 0) {
		ok = !strcmp(p, "antes") && ceros(p + PG, 7 * PG);
		strcpy(p, "del hijo");                       /* tocada antes de fork */
		strcpy(p + 2 * PG, "del hijo");              /* y una nueva */
		dile(a[1]);
		oye(b[0]);
		ok = ok && !strcmp(p, "del hijo") && !strcmp(p + 2 * PG, "del hijo") && p[3 * PG] == 0 && p[4 * PG] == 0;
		_exit(ok ? 0 : 1);
	}
	oye(a[0]);
	ok = !strcmp(p, "antes") && p[2 * PG] == 0;
	strcpy(p + 3 * PG, "del padre");
	strcpy(p, "del padre");
	p[4 * PG] = 'p';
	dile(b[1]);
	MIRA(fin(h) == 0 && ok && !strcmp(p, "del padre") && p[2 * PG] == 0, "MAP_PRIVATE sigue privada: ni el padre ve lo del hijo ni el hijo lo del padre (tocada antes o después de fork)");
	munmap(p, 8 * PG);
	close(a[0]); close(a[1]); close(b[0]); close(b[1]);
	/* un memfd puesto con mmap antes de darle tamaño */
	fd = memfd_create("mcomun", 0);
	f = fd >= 0 ? mmap(0, 4 * PG, RW, MAP_SHARED, fd, 0) : MAP_FAILED;
	ok = f != MAP_FAILED && ftruncate(fd, 4 * PG) == 0;
	if (ok) {
		h = fork();
		if (h == 0) { strcpy(f + PG, "memfd, del hijo"); _exit(0); }
		ok = fin(h) == 0 && !strcmp(f + PG, "memfd, del hijo") && pread(fd, f, 16, PG) == 16 && !strcmp(f, "memfd, del hijo");
	}
	MIRA(ok, "un memfd puesto con mmap antes de ftruncate: lo que el hijo escribe después, el padre lo lee (y está en el memfd)");
	if (f != MAP_FAILED) munmap(f, 4 * PG);
	if (fd >= 0) close(fd);
	/* un memfd que crece después de fork: la página nueva, la misma para los dos */
	fd = memfd_create("mcomun2", 0);
	ok = fd >= 0 && ftruncate(fd, PG) == 0;
	f = ok ? mmap(0, 4 * PG, RW, MAP_SHARED, fd, 0) : MAP_FAILED;
	ok = ok && f != MAP_FAILED;
	if (ok) {
		f[0] = 'm';
		pipe(a);
		h = fork();
		if (h == 0) {
			ok = ftruncate(fd, 3 * PG) == 0;
			if (ok) strcpy(f + 2 * PG, "crecido");
			dile(a[1]);
			_exit(ok ? 0 : 1);
		}
		oye(a[0]);
		ok = !strcmp(f + 2 * PG, "crecido") && fin(h) == 0 && f[0] == 'm';
		close(a[0]); close(a[1]);
	}
	MIRA(ok, "un memfd que crece (ftruncate) después de fork: lo que el hijo escribe en lo nuevo, el padre lo lee");
	if (f != MAP_FAILED) munmap(f, 4 * PG);
	if (fd >= 0) close(fd);
	/* MAP_SHARED de escribir de un archivo, tocado después de fork */
	fd = open("/tmp/mcomun.dat", O_RDWR | O_CREAT | O_TRUNC, 0600);
	ok = fd >= 0 && ftruncate(fd, 4 * PG) == 0;
	f = ok ? mmap(0, 4 * PG, RW, MAP_SHARED, fd, 0) : MAP_FAILED;
	ok = ok && f != MAP_FAILED;
	if (ok) {
		h = fork();
		if (h == 0) { strcpy(f + 3 * PG, "archivo, del hijo"); _exit(0); }
		ok = fin(h) == 0 && !strcmp(f + 3 * PG, "archivo, del hijo");
		munmap(f, 4 * PG);
	}
	MIRA(ok, "MAP_SHARED de escribir de un archivo: lo que el hijo escribe en una página nueva, el padre lo lee");
	if (fd >= 0) close(fd);
	unlink("/tmp/mcomun.dat");
	/* RLIMIT_AS cuenta también lo compartido (en un hijo: el límite no se quita) */
	h = fork();
	if (h == 0) {
		rl.rlim_cur = rl.rlim_max = (rlim_t)256 << 20;
		ok = setrlimit(RLIMIT_AS, &rl) == 0;
		p = mmap(0, (size_t)512 << 20, RW, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
		ok = ok && p == MAP_FAILED && errno == ENOMEM;
		p = mmap(0, (size_t)16 << 20, RW, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
		ok = ok && p != MAP_FAILED;
		_exit(ok ? 0 : 1);
	}
	MIRA(fin(h) == 0, "RLIMIT_AS: una región compartida que no cabe, ENOMEM; una que cabe, sí");
	/* (solo en Hispa-64: una región compartida pesa entera en RLIMIT_AS mientras
	 * quede algo de ella, porque sus páginas siguen ocupando memoria; así,
	 * pedir, tocar y quitar casi todo, una y otra vez, se para en el límite.
	 * En Linux, munmap devuelve ese espacio y la memoria se cuenta de otro modo) */
	uname(&un);
	if (!strcmp(un.sysname, "Hispa-64")) {
		h = fork();
		if (h == 0) {
			int k, hechas = 0;
			rl.rlim_cur = rl.rlim_max = (rlim_t)24 << 20;
			setrlimit(RLIMIT_AS, &rl);
			for (k = 0; k < 40; k++) {
				p = mmap(0, (size_t)2 << 20, RW, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
				if (p == MAP_FAILED) break;
				memset(p, 1, (size_t)2 << 20);
				munmap(p + PG, ((size_t)2 << 20) - PG);
				hechas++;
			}
			_exit(hechas >= 1 && hechas <= 8 && errno == ENOMEM ? 0 : 1);
		}
		MIRA(fin(h) == 0, "pedir 2 MB compartidos, tocarlos y quitar todo menos una página, 40 veces con RLIMIT_AS de 24 MB: se para en el límite");
	}
	printf("  execve, MAP_PRIVATE (sigue privada), memfd, MAP_SHARED de un archivo y RLIMIT_AS\n");
}

/* ---- lo privado sigue privado: que el arreglo no comparta de más ---- */
static char global_[3 * 4096] = "global";
static void lo_privado(void)
{
	char *c = comun(16 * PG), *chico, *grande, *q, *priv, local[64] = "pila";
	int a[2], b[2], ok, okp;
	pid_t h, n;
	chico = malloc(100);                      /* del montón (brk) */
	grande = malloc(4 << 20);                 /* del montón (un mmap privado), sin tocar más que el principio */
	priv = mmap(0, 8 * PG, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);        /* sin tocar */
	/* una región privada puesta ENCIMA de un trozo de la compartida (MAP_FIXED): ese trozo ya no es común */
	q = mmap(c + 4 * PG, 4 * PG, RW, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	ok = chico && grande && priv != MAP_FAILED && q == c + 4 * PG;
	if (!ok) { MIRA(0, "lo privado: no se puede preparar"); return; }
	strcpy(chico, "chico"); strcpy(grande, "grande");
	pipe(a); pipe(b);
	h = fork();
	if (h == 0) {
		/* el hijo escribe primero, en todo; y su hijo (el nieto), después */
		strcpy(chico, "H chico"); strcpy(grande, "H grande"); strcpy(grande + (3 << 20), "H grande, lejos");
		strcpy(global_, "H global"); strcpy(global_ + 2 * PG, "H global 2"); strcpy(local, "H pila");
		strcpy(priv, "H priv"); strcpy(priv + 5 * PG, "H priv 5");
		strcpy(q, "H encima"); strcpy(q + 3 * PG, "H encima 3");
		strcpy(c, "H comun");                                  /* y lo común, que sí se tiene que ver */
		strcpy(c + 9 * PG, "H comun 9");
		n = fork();
		if (n == 0) {
			ok = !strcmp(chico, "H chico") && !strcmp(priv, "H priv") && !strcmp(q, "H encima");
			strcpy(chico, "N chico"); strcpy(priv + PG, "N priv 1"); strcpy(q + PG, "N encima 1"); strcpy(global_ + PG, "N global 1");
			strcpy(c + 10 * PG, "N comun 10");
			_exit(ok ? 0 : 1);
		}
		ok = fin(n) == 0;
		dile(a[1]);
		oye(b[0]);
		/* después de que el padre haya escrito lo suyo: el hijo sigue con lo suyo, sin lo del padre ni lo del nieto */
		ok = ok && !strcmp(chico, "H chico") && !strcmp(grande, "H grande") && !strcmp(grande + (3 << 20), "H grande, lejos")
			&& grande[1 << 20] == 0 && grande[2 << 20] == 0
			&& !strcmp(global_, "H global") && global_[PG] == 0 && !strcmp(global_ + 2 * PG, "H global 2") && !strcmp(local, "H pila")
			&& !strcmp(priv, "H priv") && priv[PG] == 0 && priv[2 * PG] == 0 && !strcmp(priv + 5 * PG, "H priv 5")
			&& !strcmp(q, "H encima") && q[PG] == 0 && q[2 * PG] == 0 && !strcmp(q + 3 * PG, "H encima 3")
			&& !strcmp(c + 11 * PG, "P comun 11") && !strcmp(c + 10 * PG, "N comun 10");
		_exit(ok ? 0 : 1);
	}
	oye(a[0]);
	/* el padre no ve nada de lo privado del hijo ni del nieto (ni en páginas que él aún no había tocado)... */
	okp = !strcmp(chico, "chico") && !strcmp(grande, "grande") && grande[3 << 20] == 0
		&& !strcmp(global_, "global") && global_[PG] == 0 && global_[2 * PG] == 0 && !strcmp(local, "pila")
		&& ceros(priv, 8 * PG) && ceros(q, 4 * PG);
	/* ...y sí lo común, de los dos */
	ok = !strcmp(c, "H comun") && !strcmp(c + 9 * PG, "H comun 9") && !strcmp(c + 10 * PG, "N comun 10");
	/* ahora escribe el padre, en todo */
	strcpy(chico, "P chico"); strcpy(grande + (1 << 20), "P grande 1"); strcpy(grande + (2 << 20), "P grande 2");
	strcpy(global_ + PG, "P global 1"); strcpy(local, "P pila");
	strcpy(priv + PG, "P priv 1"); strcpy(priv + 2 * PG, "P priv 2"); strcpy(q + PG, "P encima 1"); strcpy(q + 2 * PG, "P encima 2");
	strcpy(c + 11 * PG, "P comun 11");
	dile(b[1]);
	h = fin(h);
	close(a[0]); close(a[1]); close(b[0]); close(b[1]);
	MIRA(okp, "lo privado sigue privado, del hijo al padre: el montón (brk y mmap), los datos, la pila, MAP_PRIVATE y una privada puesta encima de la común");
	MIRA(h == 0, "lo privado sigue privado, del padre al hijo y del nieto al hijo (escrito después de fork, en páginas tocadas y sin tocar)");
	MIRA(ok && c[3 * PG] == 0 && c[12 * PG] == 0, "y a la vez lo común se ve: lo del hijo y lo del nieto, en el padre (a los dos lados de la privada de en medio)");
	munmap(priv, 8 * PG); free(chico); free(grande);
	munmap(c, 16 * PG);
	printf("  lo privado sigue privado (el montón, los datos, la pila, MAP_PRIVATE), en los dos sentidos\n");
}

/* ---- un candado y un contador en la memoria común, entre procesos ---- */
struct cuenta_ { pthread_mutex_t m; long listos; };
static void candado(void)
{
	/* la región, sin tocar por el padre: el candado lo prepara el primer hijo
	 * (después de fork); el contador está en otra página, que toca por primera
	 * vez el que llegue antes. Si cada proceso llevara su página, el candado
	 * no cerraría (o cerraría el de cada uno) y la cuenta saldría corta */
	char *m = comun(8 * PG);
	struct cuenta_ *c = (struct cuenta_ *)m;
	volatile long *cuenta = (volatile long *)(m + 5 * PG), *sin = (volatile long *)(m + 6 * PG);
	pthread_mutexattr_t at;
	pid_t h[4];
	int i, k, a[2], ok = 1;
	pipe(a);
	h[0] = fork();
	if (h[0] == 0) {
		pthread_mutexattr_init(&at);
		pthread_mutexattr_setpshared(&at, PTHREAD_PROCESS_SHARED);
		pthread_mutex_init(&c->m, &at);
		__atomic_store_n(&c->listos, 1, __ATOMIC_SEQ_CST);
		dile(a[1]);
		while (__atomic_load_n(&c->listos, __ATOMIC_SEQ_CST) < 2) sched_yield();
		for (k = 0; k < 20000; k++) { pthread_mutex_lock(&c->m); *cuenta = *cuenta + 1; pthread_mutex_unlock(&c->m); __atomic_add_fetch(sin, 1, __ATOMIC_SEQ_CST); }
		_exit(0);
	}
	oye(a[0]);
	for (i = 1; i < 4; i++) {
		h[i] = fork();
		if (h[i] == 0) {
			while (__atomic_load_n(&c->listos, __ATOMIC_SEQ_CST) < 2) sched_yield();
			for (k = 0; k < 20000; k++) { pthread_mutex_lock(&c->m); *cuenta = *cuenta + 1; pthread_mutex_unlock(&c->m); __atomic_add_fetch(sin, 1, __ATOMIC_SEQ_CST); }
			_exit(0);
		}
	}
	__atomic_store_n(&c->listos, 2, __ATOMIC_SEQ_CST);
	for (i = 0; i < 4; i++) ok = fin(h[i]) == 0 && ok;
	close(a[0]); close(a[1]);
	MIRA(ok && *cuenta == 80000 && *sin == 80000, "un candado entre procesos (PTHREAD_PROCESS_SHARED) preparado por un hijo y un contador en una página nueva: 4 procesos, 80000 sumas, ni una perdida");
	munmap(m, 8 * PG);
	printf("  un candado y un contador entre cuatro procesos, en páginas tocadas después de fork\n");
}

/* ---- la memoria, justa: el que la agota se cierra y los demás siguen (solo en Hispa-64) ---- */
static void agotada(void)
{
	struct utsname un;
	struct sysinfo si;
	char *m, *g;
	size_t largo, i;
	pid_t h;
	int st = 0, a[2], ok;
	uname(&un);
	if (strcmp(un.sysname, "Hispa-64")) return;         /* (en Linux, lo que pase depende de cómo esté puesto el equipo) */
	sysinfo(&si);
	if ((unsigned long long)si.freeram * si.mem_unit > (1ULL << 30)) {
		/* (con mucha memoria se tardaría demasiado en gastarla: se prueba en los arranques de poca) */
		MIRA(1, ""); MIRA(1, "");
		printf("  (la memoria agotada no se prueba aquí: hay %llu MB libres; se prueba con 1 GB o menos)\n", (unsigned long long)si.freeram * si.mem_unit >> 20);
		return;
	}
	m = comun(64 * PG);
	strcpy(m, "del padre");
	pipe(a);
	h = fork();
	if (h == 0) {
		/* el hijo escribe en la común del padre (una página nueva) y luego pide
		 * más memoria común de la que hay y la toca toda: se queda sin memoria */
		strcpy(m + 40 * PG, "del hijo, antes de agotarla");
		dile(a[1]);
		largo = (size_t)si.freeram * si.mem_unit + ((size_t)64 << 20);
		g = mmap(0, largo, RW, MAP_SHARED | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
		if (g == MAP_FAILED) _exit(3);
		for (i = 0; i < largo; i += PG) g[i] = 1;
		_exit(4);                                   /* (no se llega: no hay tanta) */
	}
	oye(a[0]);
	while (waitpid(h, &st, 0) < 0 && errno == EINTR) ;
	ok = WIFSIGNALED(st) && WTERMSIG(st) == SIGKILL;
	MIRA(ok, "el hijo que toca más memoria común de la que queda: se cierra él (SIGKILL), no el equipo");
	/* el padre sigue: lo suyo y lo que el hijo escribió, ahí; y la memoria ha vuelto (toca páginas nuevas, y un hijo nuevo las ve) */
	ok = !strcmp(m, "del padre") && !strcmp(m + 40 * PG, "del hijo, antes de agotarla");
	for (i = 1; i < 32; i++) m[i * PG] = (char)i;
	g = comun((size_t)8 << 20);
	memset(g, 7, (size_t)8 << 20);
	h = fork();
	if (h == 0) {
		for (i = 1; i < 32; i++) if (m[i * PG] != (char)i) _exit(1);
		for (i = 0; i < ((size_t)8 << 20); i += PG) if (g[i] != 7) _exit(2);
		g[5 * PG] = 9;
		_exit(0);
	}
	MIRA(fin(h) == 0 && ok && g[5 * PG] == 9, "después: el padre sigue con su memoria común (y lo que el hijo escribió antes de cerrarse), la memoria ha vuelto y un hijo nuevo la comparte");
	munmap(g, (size_t)8 << 20);
	munmap(m, 64 * PG);
	close(a[0]); close(a[1]);
	printf("  con la memoria agotada por un hijo: se cierra él y los demás siguen\n");
}

/* ---- la tabla de procesos, llena: el fork que no cabe no se queda con nada (solo en Hispa-64) ----
 * (K1-a: el proceso nuevo ya tiene copiados los registros de los mmap del
 * padre —con su referencia al objeto común y a la memoria de /dev/shm— cuando
 * no cabe en la tabla; al deshacerlo hay que soltarlos. PRMUSL mira después
 * que no quede ningún objeto común) */
static void llena(void)
{
	struct utsname un;
	char *m, *g;
	int a[2], fd, n = 0, e = 0, i, ok;
	pid_t h;
	uname(&un);
	if (strcmp(un.sysname, "Hispa-64")) return;         /* (en Linux no hay tabla que llenar sin molestar al equipo) */
	m = comun(16 * PG);
	fd = memfd_create("llena", 0);
	ftruncate(fd, 4 * PG);
	g = mmap(0, 4 * PG, RW, MAP_SHARED, fd, 0);
	close(fd);
	strcpy(m, "antes");
	pipe(a);
	for (;;) {
		h = fork();
		if (h < 0) { e = errno; break; }
		if (h == 0) { close(a[1]); oye(a[0]); _exit(0); }   /* (hasta que el padre cierre su punta) */
		if (++n >= 2000) break;
	}
	m[3 * PG] = 'x';                                     /* (una página nueva, con la tabla llena) */
	close(a[1]);
	ok = 1;
	for (i = 0; i < n; i++) if (wait(0) < 0) ok = 0;
	close(a[0]);
	h = fork();
	if (h == 0) {
		if (strcmp(m, "antes") || m[3 * PG] != 'x') _exit(1);
		m[5 * PG] = 'y'; g[2 * PG] = 'z';
		_exit(0);
	}
	MIRA(g != MAP_FAILED && n >= 1 && n < 2000 && (e == EAGAIN || e == ENOMEM) && ok && fin(h) == 0 && m[5 * PG] == 'y' && g[2 * PG] == 'z',
	     "con la tabla de procesos llena, fork dice que no (EAGAIN) y, vaciada, la memoria común y la de memfd siguen compartidas");
	printf("  la tabla llena: %d hijos y el siguiente fork, errno %d\n", n, e);
	munmap(g, 4 * PG);
	munmap(m, 16 * PG);
}

int main(int argc, char **argv)
{
	struct sigaction s;
	char yo[256];
	ssize_t n;
	if (argc > 1 && !strcmp(argv[1], "nada")) return 0;
	setvbuf(stdout, 0, _IOLBF, 0);
	printf("MCOMUN: la memoria compartida anónima entre procesos; %s\n", cómo());
	memset(&s, 0, sizeof s);
	s.sa_handler = al_fallo;
	s.sa_flags = SA_NODEFER;
	sigaction(SIGSEGV, &s, 0);
	n = readlink("/proc/self/exe", yo, sizeof yo - 1);
	if (n <= 0) { strcpy(yo, "/MCOMUN"); n = 7; }
	yo[n] = 0;
	basico();
	generaciones();
	regiones();
	trozos();
	permisos();
	hilos();
	lo_demas(yo);
	lo_privado();
	candado();
	agotada();
	llena();
	return acaba("MCOMUN");
}
