/* escudod.c - ESCUDOD, el Escudo al momento de Hispa-64: el servicio que
 * revisa lo que se escribe (lo que se descarga, lo que se copia de una
 * memoria) y lo que se va a ejecutar, y pone en cuarentena lo que lleve un
 * virus. Lo arranca, como uid 0, «SEGURIDAD --arranque».
 *
 *   ESCUDOD --servicio [--durante S]   (en primer plano; quien lo arranca lo suelta)
 *   ESCUDOD --sondeo ...               sin /dev/escudo aunque esté (las pruebas)
 *
 * Con el núcleo que lo sabe hacer, por /dev/escudo: el núcleo le dice
 * «E 0 PID UID RUTA» cuando se cierra un archivo después de escribirlo y
 * «X ID PID UID RUTA» cuando se va a ejecutar un programa que no es de la
 * unidad del sistema; con «veredicto=si», el núcleo espera (3 s como mucho)
 * a que se le conteste «si ID» o «no ID» (con «no», execve da EACCES).
 * Sin /dev/escudo (un núcleo de antes, o en Linux para las pruebas), mira
 * cada 3 s las Descargas de cada casa y, al aparecer una memoria USB
 * (/usb*), la revisa entera una vez.
 * Una vez al día (con «actualizar_solo»), trae las firmas nuevas en un hijo
 * (ESCUDO --actualiza) y, si cambian, las vuelve a cargar. Con SIGHUP,
 * vuelve a leer las opciones y las firmas; con SIGTERM, acaba.
 * Lo encontrado: a la cuarentena (la de su casa, o la del sistema), al
 * registro y a avisos.txt (para el escritorio).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "logica64.h"

static volatile sig_atomic_t acabar, recargar;
static void al_acabar(int s) { (void)s; acabar = 1; }
static void al_recargar(int s) { (void)s; recargar = 1; }

static u64 seg_ahora(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (u64)t.tv_sec;
}

static u32 encontrados, revisados_n;
static void quiza_actualiza(void);

/* lo que se hace con un archivo que lleva algo */
static void encontrado(const char *ruta, const char *nombre, const char *como)
{
	encontrados++;
	if (!a_cuarentena(ruta, nombre)) {
		apunta("al momento (%s): %s lleva %s: a la cuarentena", como, ruta, nombre);
		escudo_avisa(ruta, nombre, "en cuarentena");
		fprintf(stderr, "ESCUDOD: [!] %s lleva %s: en cuarentena\n", ruta, nombre);
	} else {
		apunta("al momento (%s): %s lleva %s, y no se ha podido poner en cuarentena", como, ruta, nombre);
		escudo_avisa(ruta, nombre, "no se ha podido quitar");
		fprintf(stderr, "ESCUDOD: [!] %s lleva %s: no se ha podido poner en cuarentena\n", ruta, nombre);
	}
}

/* 1 encontrado, 0 limpio (o no se puede abrir) */
static int mira(const char *ruta, const char *como)
{
	char nombre[MAX_NOMBRE_VIRUS + MAX_DENTRO + 8];
	struct stat s;
	int r;
	if (lstat(ruta, &s) || !S_ISREG(s.st_mode) || se_salta(ruta))
		return 0;
	if ((u64)s.st_size > ((u64)op.max_mb << 20))
		return 0;
	r = revisa_archivo(ruta, nombre, sizeof nombre);
	revisados_n++;
	if (r == 1) {
		encontrado(ruta, nombre, como);
		return 1;
	}
	return 0;
}

static void mira_carpeta(const char *dir, int prof, const char *como)
{
	DIR *d;
	struct dirent *e;
	char r[RUTA];
	if (prof > 24 || se_salta(dir) || acabar)
		return;
	d = opendir(dir);
	if (!d)
		return;
	while ((e = readdir(d)) && !acabar) {
		struct stat s;
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		snprintf(r, sizeof r, "%s/%s", dir, e->d_name);
		if (lstat(r, &s))
			continue;
		if (S_ISDIR(s.st_mode))
			mira_carpeta(r, prof + 1, como);
		else
			mira(r, como);
	}
	closedir(d);
}

/* ---- con /dev/escudo ---- */
static int de_nucleo(int fd, u64 hasta)
{
	static char b[16384];
	static u32 nb;
	char l[RUTA + 64];
	u64 ultima_pasada = 0;
	if (op.antes_ejecutar && write(fd, "veredicto=si\n", 13) != 13)
		apunta("al momento: el núcleo no acepta «veredicto=si»");
	fprintf(stderr, "ESCUDOD: al momento, con los avisos del núcleo (/dev/escudo)%s\n",
		op.antes_ejecutar ? "; lo que se va a ejecutar, antes" : "");
	while (!acabar && (!hasta || seg_ahora() < hasta)) {
		struct pollfd p = { fd, POLLIN, 0 };
		char *fin;
		ssize_t k;
		if (recargar)
			return 1;
		quiza_actualiza();
		if (poll(&p, 1, 1000) <= 0)
			continue;
		k = read(fd, b + nb, sizeof b - 1 - nb);
		if (k <= 0) {
			if (k < 0 && (errno == EINTR || errno == EAGAIN))
				continue;
			apunta("al momento: /dev/escudo se ha cerrado (%s)", k < 0 ? strerror(errno) : "fin");
			return -1;
		}
		nb += (u32)k;
		b[nb] = 0;
		while ((fin = strchr(b, '\n'))) {
			char tipo = 0, ruta[RUTA];
			unsigned long id = 0, pid = 0, uid = 0;
			int n = (int)(fin - b);
			snprintf(l, sizeof l, "%.*s", n, b);
			memmove(b, fin + 1, nb - (u32)n - 1);
			nb -= (u32)n + 1;
			b[nb] = 0;
			ruta[0] = 0;
			if (sscanf(l, "%c %lu %lu %lu %1023[^\n]", &tipo, &id, &pid, &uid, ruta) < 4)
				continue;
			if (tipo == 'P') {
				apunta("al momento: el núcleo ha perdido %lu avisos (demasiados a la vez)", id);
				continue;
			}
			if (tipo == 'E') {
				/* (lo del navegador por dentro y lo de /dev/shm, no) */
				if (!strncmp(ruta, "/tmp/web/", 9) || !strncmp(ruta, "/dev/", 5))
					continue;
				mira(ruta, "escrito");
			} else if (tipo == 'X') {
				char nombre[MAX_NOMBRE_VIRUS + MAX_DENTRO + 8], c[64];
				int r = 0, m;
				if (!se_salta(ruta))
					r = revisa_archivo(ruta, nombre, sizeof nombre);
				revisados_n++;
				m = snprintf(c, sizeof c, "%s %lu\n", r == 1 ? "no" : "si", id);
				if (op.antes_ejecutar && write(fd, c, (size_t)m) != m)
					apunta("al momento: no se puede contestar al núcleo");
				if (r == 1) {
					apunta("al momento: no se deja ejecutar %s (pid %lu, uid %lu): lleva %s", ruta, pid, uid, nombre);
					encontrado(ruta, nombre, "antes de ejecutar");
				}
			}
		}
		if (nb >= sizeof b - 1)	/* (una línea que no acaba) */
			nb = 0;
		(void)ultima_pasada;
	}
	return 0;
}

/* ---- sin /dev/escudo: mirar cada poco ---- */
#define MAX_VISTOS 4096
struct visto { char ruta[RUTA]; u64 tam; int64_t mtime; u32 vuelta; };
static struct visto *vistos;
static u32 n_vistos, vuelta;
static int primera = 1;

static int ya_visto(const char *r, const struct stat *s)
{
	u32 i;
	for (i = 0; i < n_vistos; i++)
		if (!strcmp(vistos[i].ruta, r)) {
			int igual = vistos[i].tam == (u64)s->st_size && vistos[i].mtime == (int64_t)s->st_mtime;
			vistos[i].tam = (u64)s->st_size, vistos[i].mtime = (int64_t)s->st_mtime, vistos[i].vuelta = vuelta;
			return igual;
		}
	if (n_vistos < MAX_VISTOS) {
		snprintf(vistos[n_vistos].ruta, RUTA, "%s", r);
		vistos[n_vistos].tam = (u64)s->st_size, vistos[n_vistos].mtime = (int64_t)s->st_mtime, vistos[n_vistos].vuelta = vuelta;
		n_vistos++;
	}
	return 0;
}

/* lo nuevo o cambiado de una carpeta (sin bajar más de 4) */
static void sondea(const char *dir, int prof)
{
	DIR *d;
	struct dirent *e;
	char r[RUTA];
	if (prof > 4 || se_salta(dir))
		return;
	d = opendir(dir);
	if (!d)
		return;
	while ((e = readdir(d)) && !acabar) {
		struct stat s;
		if (e->d_name[0] == '.' && (!e->d_name[1] || (e->d_name[1] == '.' && !e->d_name[2])))
			continue;
		snprintf(r, sizeof r, "%s/%s", dir, e->d_name);
		if (lstat(r, &s))
			continue;
		if (S_ISDIR(s.st_mode))
			sondea(r, prof + 1);
		else if (S_ISREG(s.st_mode) && !ya_visto(r, &s) && !primera)
			mira(r, "descargado");
	}
	closedir(d);
}

static char montajes_vistos[64][64];
static int n_montajes;

static void sondeo(u64 hasta)
{
	const char *raiz = getenv("ESCUDO_MONTAJES") && *getenv("ESCUDO_MONTAJES") ? getenv("ESCUDO_MONTAJES") : "/";
	vistos = calloc(MAX_VISTOS, sizeof *vistos);
	fprintf(stderr, "ESCUDOD: al momento, mirando cada 3 s las Descargas de %s y las memorias USB de %s\n", casas, raiz);
	while (!acabar && !recargar && (!hasta || seg_ahora() < hasta)) {
		DIR *d;
		struct dirent *e;
		char r[RUTA], ahora[64][64];
		int na = 0, i;
		vuelta++;
		quiza_actualiza();
		/* las Descargas de cada casa (y la de la casa de un solo usuario) */
		snprintf(r, sizeof r, "%s/Descargas", casas);
		sondea(r, 0);
		d = opendir(casas);
		while (d && (e = readdir(d))) {
			if (e->d_name[0] == '.')
				continue;
			snprintf(r, sizeof r, "%s/%s/Descargas", casas, e->d_name);
			sondea(r, 0);
		}
		if (d)
			closedir(d);
		/* las memorias USB: las nuevas, enteras */
		d = opendir(raiz);
		while (d && (e = readdir(d)) && na < 64) {
			if (strncmp(e->d_name, "usb", 3) || e->d_name[3] < '0' || e->d_name[3] > '9' || strchr(e->d_name, '.'))
				continue;
			snprintf(ahora[na++], 64, "%s", e->d_name);
			for (i = 0; i < n_montajes; i++)
				if (!strcmp(montajes_vistos[i], e->d_name))
					break;
			if (i == n_montajes && !primera) {
				u32 antes = encontrados;
				snprintf(r, sizeof r, "%s%s%s", raiz, raiz[strlen(raiz) - 1] == '/' ? "" : "/", e->d_name);
				apunta("al momento: una memoria nueva, %s: se revisa entera", r);
				fprintf(stderr, "ESCUDOD: [i] memoria nueva: %s, se revisa\n", r);
				mira_carpeta(r, 0, "memoria USB");
				apunta("al momento: %s revisada: %u encontrados", r, encontrados - antes);
				if (encontrados == antes)
					escudo_avisa(r, "", "memoria revisada: limpia");
			}
		}
		if (d)
			closedir(d);
		memcpy(montajes_vistos, ahora, sizeof ahora);
		n_montajes = na;
		/* (lo que ya no está, fuera) */
		for (i = 0; i < (int)n_vistos; )
			if (vistos[i].vuelta != vuelta)
				vistos[i] = vistos[--n_vistos];
			else
				i++;
		primera = 0;
		{
			int k;
			for (k = 0; k < 30 && !acabar && !recargar; k++)
				usleep(100000);
		}
	}
	free(vistos);
	vistos = 0;
	n_vistos = 0;
}

/* ---- las firmas, una vez al día ---- */
static pid_t hijo_act;

static void quiza_actualiza(void)
{
	char prog[RUTA];
	ssize_t n;
	if (hijo_act) {
		int st;
		if (waitpid(hijo_act, &st, WNOHANG) == hijo_act) {
			hijo_act = 0;
			if (WIFEXITED(st) && WEXITSTATUS(st) == 0) {
				apunta("al momento: firmas traídas; se cargan otra vez");
				recargar = 1;
			}
		}
		return;
	}
	lee_opciones();
	if (!op.actualizar_solo || op.ultima_act == fecha_hoy())
		return;
	op.ultima_act = fecha_hoy();
	guarda_opciones();
	/* ESCUDO, al lado de ESCUDOD */
	n = readlink("/proc/self/exe", prog, sizeof prog - 8);
	if (n > 0) {
		char *b;
		prog[n] = 0;
		b = strrchr(prog, '/');
		snprintf(b ? b + 1 : prog, 8, "ESCUDO");
	} else
		snprintf(prog, sizeof prog, "/ESCUDO");
	hijo_act = fork();
	if (hijo_act == 0) {
		int nulo = open("/dev/null", O_RDWR);
		if (nulo >= 0)
			dup2(nulo, 1);
		execl(prog, "ESCUDO", "--actualiza", (char *)0);
		_exit(127);
	}
	if (hijo_act < 0)
		hijo_act = 0;
}

int main(int argc, char **argv)
{
	int i, sin_nucleo = 0, servicio = 0;
	u64 hasta = 0;
	struct sigaction sa;
	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--servicio"))
			servicio = 1;
		else if (!strcmp(argv[i], "--sondeo"))
			sin_nucleo = 1, servicio = 1;
		else if (!strcmp(argv[i], "--durante") && i + 1 < argc)
			hasta = seg_ahora() + (u64)atoi(argv[++i]);
	}
	if (!servicio) {
		printf("ESCUDOD: el Escudo al momento (lo arranca SEGURIDAD). Uso: ESCUDOD --servicio [--durante S]\n");
		return 2;
	}
	/* [h64-prioridad-foco] (docs/64/HISPA-64.md, sección 85) el Escudo, de
	 * fondo (nice 10: FONDO en el núcleo de Hispa-64): no le quita el
	 * procesador a lo que el usuario está tocando */
	setpriority(PRIO_PROCESS, 0, 10);
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = al_acabar;
	sigaction(SIGTERM, &sa, 0);
	sigaction(SIGINT, &sa, 0);
	sa.sa_handler = al_recargar;
	sigaction(SIGHUP, &sa, 0);
	signal(SIGPIPE, SIG_IGN);
	callado = 1;
	escudo_prepara();
	lee_opciones();
	if (!op.al_momento) {
		fprintf(stderr, "ESCUDOD: el Escudo al momento está apagado (opciones): no se hace nada\n");
		return 0;
	}
	carga_firmas();
	{
		char t[400];
		int nivel;
		texto_estado(t, sizeof t, &nivel);
		fprintf(stderr, "ESCUDOD: %s\n", t);
		apunta("al momento: en marcha (%s)", t);
	}
	while (!acabar && (!hasta || seg_ahora() < hasta)) {
		int fd = sin_nucleo ? -1 : open("/dev/escudo", O_RDWR | O_CLOEXEC);
		if (recargar) {
			recargar = 0;
			escudo_prepara();
			lee_opciones();
			suelta_firmas();
			carga_firmas();
			apunta("al momento: opciones y firmas, otra vez");
		}
		if (fd >= 0) {
			int r = de_nucleo(fd, hasta);
			close(fd);
			if (r < 0)
				sleep(2);
		} else {
			if (!sin_nucleo && errno == EBUSY) {
				fprintf(stderr, "ESCUDOD: ya hay otro Escudo al momento (/dev/escudo ocupado): se acaba\n");
				return 1;
			}
			sondeo(hasta);
		}
		quiza_actualiza();
	}
	apunta("al momento: parado (%u revisados, %u encontrados)", revisados_n, encontrados);
	fprintf(stderr, "ESCUDOD: parado: %u revisados, %u encontrados\n", revisados_n, encontrados);
	return 0;
}
