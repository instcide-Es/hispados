/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/mapuro.c - Hispa-64 (docs/64/HISPA-64.md, sección
 * 77): MAPURO, la memoria apurada. El fallo: en un equipo de 128 MB, un
 * pread de sqlite fallaba una vez (y a la siguiente iba) porque el núcleo se
 * quedaba sin marcos libres con megas esperando en la cuarentena de su
 * montón (los búferes de 16 KB de cada read y write, ya liberados, que
 * aguardan un vaciado de la TLB): solo el fallo de página de un programa los
 * devolvía; una llamada al sistema que necesitase un marco, no, y fallaba
 * (ENOMEM, EFAULT, EIO).
 *
 * Aquí se provoca eso mismo, sin azar:
 *   1. se mira la memoria libre (sysinfo) y se ocupa (mmap y tocarla) hasta
 *      dejar solo 3 MB: menos de lo que cabe en la cuarentena (8 MB);
 *   2. sin tocar ya ninguna página nueva (ningún fallo de página que la
 *      vacíe), 120 veces: un pread y un pwrite de 16 KB en un archivo de
 *      /tmp (cada uno pide en el núcleo un búfer de 5 páginas y lo deja en
 *      la cuarentena), y un pread a una página aún sin poner (copia_a la
 *      pone: otro marco). A las 80 vueltas, o antes, no queda un marco libre;
 *   3. las páginas puestas en la ronda se devuelven (madvise) y otra vez
 *      desde 1 (8 rondas): si en medio la cuarentena se llenó y se devolvió
 *      sola, la ronda siguiente empieza con ella casi vacía.
 * Ninguna llamada puede fallar: todas han de dar lo pedido, con sus octetos.
 * Con «prueba=cuarentenavieja» (el núcleo de antes) fallan (ENOMEM).
 * Solo en Hispa-64 (en Linux no hace nada: allí ocuparía toda la memoria).
 * Acaba con «MAPURO: todo bien (N pruebas)» y 0, o «MAPURO: K mal» y 1. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

#define MARGEN (3L << 20)
#define RONDAS 8
#define VUELTAS 120
#define TROZO 16384

static int bien, mal;
static void mira(int c, const char *qué)
{
	if (c) bien++;
	else { mal++; printf("  MAL: %s\n", qué); }
}

static long libre(void)
{
	struct sysinfo s;
	if (sysinfo(&s) != 0) return -1;
	return (long)s.freeram * (long)s.mem_unit;
}

/* «MAPURO lastre MB /PROGRAMA args...»: ocupa la memoria hasta dejar MB megas
 * libres y, con eso puesto, corre el programa (y acaba con su código). Para
 * ver otro programa (sqlite, en MLIBS) con la memoria justa: es como se
 * reprodujo el fallo de la sección 77 */
static int lastre(int argc, char **argv)
{
	long quedan = atol(argv[2]) << 20, l = libre(), n = 0;
	pid_t h;
	int st = 0;
	if (l > quedan + (64 << 10)) {
		n = (l - quedan) & ~4095L;
		char *p = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (p == MAP_FAILED) n = 0;
		for (long i = 0; i < n; i += 4096) p[i] = 1;
	}
	printf("MAPURO: lastre: %ld MB ocupados; quedan %ld KB libres para «%s»\n", n >> 20, libre() >> 10, argv[3]);
	if (posix_spawn(&h, argv[3], NULL, NULL, argv + 3, environ) != 0) { printf("MAPURO: lastre: «%s» no arranca (errno %d)\n", argv[3], errno); return 1; }
	if (waitpid(h, &st, 0) != h) return 1;
	printf("MAPURO: lastre: «%s» acaba con %d%s; quedan %ld KB libres\n", argv[3], WIFEXITED(st) ? WEXITSTATUS(st) : WTERMSIG(st), WIFEXITED(st) ? "" : " (señal)", libre() >> 10);
	return WIFEXITED(st) ? WEXITSTATUS(st) : 1;
	(void)argc;
}

int main(int argc, char **argv)
{
	static char buf[TROZO], patrón[4 * TROZO];
	static char dicho[8][160];
	struct utsname u;
	long ocupado = 0, mínimo = -1, fallos = 0, hechas = 0, distintos = 0;
	int n_dicho = 0;
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (uname(&u) != 0 || strcmp(u.sysname, "Hispa-64") != 0) {
		printf("MAPURO: solo en Hispa-64 (aquí, %s): nada que probar\n", u.sysname);
		return 0;
	}
	if (argc >= 4 && strcmp(argv[1], "lastre") == 0) return lastre(argc, argv);
	printf("MAPURO: las llamadas al sistema con la memoria apurada (lo que espera en la cuarentena del montón se devuelve)\n");
	for (int i = 0; i < 4 * TROZO; i++) patrón[i] = (char)(i * 31 + (i >> 8));
	memset(buf, 1, sizeof buf);
	const char *ruta = "/tmp/mapuro.dat";
	unlink(ruta);
	int fd = open(ruta, O_RDWR | O_CREAT | O_TRUNC, 0600);
	mira(fd >= 0 && write(fd, patrón, sizeof patrón) == (ssize_t)sizeof patrón, "el archivo de /tmp");
	/* las páginas aún sin poner, para los pread que las ponen (una por vuelta) */
	long n_frescas = (long)RONDAS * VUELTAS;
	char *frescas = mmap(NULL, n_frescas * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	mira(frescas != MAP_FAILED, "mmap de las páginas sin poner");
	if (fd < 0 || frescas == MAP_FAILED) { printf("MAPURO: %d mal (y %d bien)\n", mal, bien); return 1; }
	/* (sus tablas de páginas, ya: una página puesta cada 2 MB) */
	for (long i = 0; i < n_frescas; i += 512) frescas[i * 4096] = 1;
	long fresca = 0;
	for (int r = 0; r < RONDAS; r++) {
		/* 1. ocupar hasta dejar MARGEN */
		long l = libre();
		if (l > MARGEN + (64 << 10)) {
			long n = (l - MARGEN) & ~4095L;
			char *p = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
			if (p != MAP_FAILED) {
				for (long i = 0; i < n; i += 4096) p[i] = 1;
				ocupado += n;
			}
		}
		/* 2. las llamadas, sin tocar páginas nuevas */
		for (int i = 0; i < VUELTAS; i++) {
			off_t pos = (off_t)(i % 4) * TROZO;
			ssize_t k;
			errno = 0;
			k = pread(fd, buf, TROZO, pos);
			hechas++;
			if (k != TROZO) {
				fallos++;
				if (n_dicho < 8) snprintf(dicho[n_dicho++], 160, "ronda %d, vuelta %d: pread da %ld (errno %d: %s)", r, i, (long)k, errno, strerror(errno));
			} else if (memcmp(buf, patrón + pos, TROZO) != 0) distintos++;
			errno = 0;
			k = pwrite(fd, patrón + pos, TROZO, pos);
			hechas++;
			if (k != TROZO) {
				fallos++;
				if (n_dicho < 8) snprintf(dicho[n_dicho++], 160, "ronda %d, vuelta %d: pwrite da %ld (errno %d: %s)", r, i, (long)k, errno, strerror(errno));
			}
			/* a una página sin poner: la pone el núcleo (copia_a) */
			if (fresca < (long)(r + 1) * VUELTAS && fresca % 512 != 0) {
				errno = 0;
				k = pread(fd, frescas + fresca * 4096, 4096, pos);
				hechas++;
				if (k != 4096) {
					fallos++;
					if (n_dicho < 8) snprintf(dicho[n_dicho++], 160, "ronda %d, vuelta %d: pread a una página sin poner da %ld (errno %d: %s)", r, i, (long)k, errno, strerror(errno));
				} else if (memcmp(frescas + fresca * 4096, patrón + pos, 4096) != 0) distintos++;
			}
			fresca++;
		}
		l = libre();
		if (mínimo < 0 || l < mínimo) mínimo = l;
		/* las páginas puestas en esta ronda (120: 480 KB), devueltas: si no,
		 * en 8 rondas se comerían ellas solas el margen (3,7 MB) y lo que
		 * faltase sería memoria de verdad, no la de la cuarentena */
		madvise(frescas + (long)r * VUELTAS * 4096, (long)(fresca - (long)r * VUELTAS) * 4096, MADV_DONTNEED);
		fresca = (long)(r + 1) * VUELTAS;
	}
	for (int i = 0; i < n_dicho; i++) printf("MAPURO: %s\n", dicho[i]);
	mira(fallos == 0, "ninguna llamada falla con la memoria apurada");
	mira(distintos == 0, "lo leído, lo escrito");
	close(fd);
	unlink(ruta);
	printf("  la memoria apurada: %ld MB ocupados hasta dejar 3 MB libres, %d rondas de %d vueltas; %ld llamadas (pread, pwrite y pread a una página sin poner), %ld fallos, %ld lecturas distintas; al acabar las rondas, como poco %ld KB libres\n",
	       ocupado >> 20, RONDAS, VUELTAS, hechas, fallos, distintos, mínimo >> 10);
	if (mal) { printf("MAPURO: %d mal (y %d bien)\n", mal, bien); return 1; }
	printf("MAPURO: todo bien (%d pruebas)\n", bien);
	return 0;
}
