/* so_hispa64.c - la oficina (Pluma 2, Cuentas 2...) en Hispa-64: lo de so.h
 * con la capa POSIX de Hispa-64 (musl) y las ventanas de su servidor
 * (VENTANAS: castel/nucleo64/programas/ventanas/hv.h; docs/64/HISPA-64.md,
 * sección 14). Lo de los archivos y la memoria es como so_anfitrion.c (el
 * de Linux), con las unidades de DOS: «C:\DOCUMENT\x.plu» es
 * /DISCO/DOCUMENT/x.plu, con DISCO el de $HISPA_C o, si no se dice, uno de
 * los discos de «/» (sata1, nvme0p2...): el que tenga la carpeta DOCUMENT,
 * o el primero que no sea el del arranque (disco_c). [etapa 11 a] Con la
 * casa en el disco (el núcleo arranca los programas con HOME=/casa, una
 * carpeta de escribir), «C:» es la casa y «C:\DOCUMENT», su carpeta
 * Documentos; y se imprime con IMPRIMIR (IPP, sin CUPS). La ventana es un hueco del
 * servidor y sus puntos, una memoria compartida (/dev/shm/hv-PID-N).
 * [estable, U2] Si VENTANAS lo ha arrancado (HV_ENTORNO: hv.h), la ventana
 * es una ranura de su bloque (un memfd que solo tienen él y VENTANAS), los
 * puntos, un memfd sellado que se le pasa por el socket, y se avisa por el
 * socket: nadie más ve sus teclas ni sus puntos.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <signal.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "so.h"
#include "texto.h"
#include "hv.h"

extern char **environ;
static size_t tope, usado;

void *so_pide(size_t n)
{
	size_t *p;

	if (tope && usado + n > tope)
		return NULL;
	p = malloc(n + 16);
	if (!p)
		return NULL;
	p[0] = n;
	usado += n;
	return (u8 *)p + 16;
}

void so_suelta(void *q)
{
	size_t *p;

	if (!q)
		return;
	p = (size_t *)((u8 *)q - 16);
	usado -= p[0];
	free(p);
}

void *so_repide(void *q, size_t n)
{
	size_t *p, antes;

	if (!q)
		return so_pide(n);
	p = (size_t *)((u8 *)q - 16);
	antes = p[0];
	if (tope && usado - antes + n > tope)
		return NULL;
	p = realloc(p, n + 16);
	if (!p)
		return NULL;
	usado = usado - antes + n;
	p[0] = n;
	return (u8 *)p + 16;
}

u32 so_memoria_usada(void)
{
	return (u32)usado;
}

/* ---- las rutas: «C:\x\y» -> /DISCO/x/y ---- */
static char disco[256];
static int en_casa;		/* [etapa 11 a] «C:» es $HOME */

/* [etapa 11 a] la casa: $HOME, si no es «/» y es una carpeta de escribir */
static int casa_vale(const char *h)
{
	struct stat st;

	return h && h[0] == '/' && h[1] && !stat(h, &st) && S_ISDIR(st.st_mode) && !access(h, W_OK);
}

/* el disco de «C:»: $HISPA_C; si no, el primero de «/» con una carpeta
 * DOCUMENT; si no, el primero que no es el del arranque (el que tiene
 * \boot\HISPA64.BIN o \EFI\BOOT); si no, el primero */
static void disco_mira(const char *r, int *nivel, char *d)
{
	char t[400];
	struct stat st;
	int n = 1;

	fmt(t, sizeof t, "%s/DOCUMENT", r);
	if (!stat(t, &st) && S_ISDIR(st.st_mode))
		n = 3;
	else {
		fmt(t, sizeof t, "%s/boot/HISPA64.BIN", r);
		if (stat(t, &st)) {
			fmt(t, sizeof t, "%s/EFI/BOOT", r);
			if (stat(t, &st))
				n = 2;
		}
	}
	if (n > *nivel) {
		*nivel = n;
		copia(d, r, 256);
	}
}

static const char *disco_c(void)
{
	DIR *d;
	struct dirent *e;
	int nivel = 0;

	if (disco[0])
		return disco;
	if (getenv("HISPA_C") && getenv("HISPA_C")[0]) {
		copia(disco, getenv("HISPA_C"), sizeof disco);
		return disco;
	}
	if (casa_vale(getenv("HOME"))) {
		char t[300];

		copia(disco, getenv("HOME"), sizeof disco);
		fmt(t, sizeof t, "%s/Documentos", disco);
		mkdir(t, 0755);
		en_casa = 1;
		return disco;
	}
	d = opendir("/");
	if (d) {
		while ((e = readdir(d))) {
			char r[300];
			struct stat st;

			if (e->d_name[0] == '.' || !strcmp(e->d_name, "lib") || !strcmp(e->d_name, "usr") || !strcmp(e->d_name, "bin"))
				continue;
			fmt(r, sizeof r, "/%s", e->d_name);
			if (stat(r, &st) || !S_ISDIR(st.st_mode))
				continue;
			disco_mira(r, &nivel, disco);
		}
		closedir(d);
	}
	if (!disco[0])
		copia(disco, "/", sizeof disco);
	return disco;
}

static void ruta_hispa(const char *r, char *d)
{
	u32 i;

	if (((r[0] >= 'A' && r[0] <= 'Z') || (r[0] >= 'a' && r[0] <= 'z')) && r[1] == ':') {
		const char *resto = r + 2;

		copia(d, disco_c(), 1024);
		if (*resto == '\\' || *resto == '/')
			resto++;
		anade(d, "/", 1024);
		/* [etapa 11 a] en la casa, \DOCUMENT es Documentos */
		if (en_casa && (resto[0] == 'D' || resto[0] == 'd') && !strncasecmp(resto, "DOCUMENT", 8) &&
		    (resto[8] == 0 || resto[8] == '\\' || resto[8] == '/')) {
			anade(d, "Documentos", 1024);
			resto += 8;
		}
		anade(d, resto, 1024);
	} else {
		copia(d, r, 1024);
	}
	for (i = 0; d[i]; i++)
		if (d[i] == '\\')
			d[i] = '/';
	/* (sin barra al final, salvo la raíz) */
	i = largo(d);
	while (i > 1 && d[i - 1] == '/')
		d[--i] = 0;
}

/* [Oficina 64] un trozo de un archivo (so.h) */
u8 *so_lee_trozo(const char *ruta, u32 desde, u32 n)
{
	char r[1024];
	FILE *f;
	u8 *d;

	ruta_hispa(ruta, r);
	f = fopen(r, "rb");
	if (!f)
		return NULL;
	d = so_pide((size_t)n + 1);
	if (!d || fseek(f, (long)desde, SEEK_SET) != 0 || (n && fread(d, 1, (size_t)n, f) != (size_t)n)) {
		fclose(f);
		so_suelta(d);
		return NULL;
	}
	fclose(f);
	d[n] = 0;
	return d;
}

u8 *so_lee_archivo(const char *ruta, u32 *largo_, u32 max, const char **error)
{
	char r[1024];
	FILE *f;
	long n;
	u8 *d;

	ruta_hispa(ruta, r);
	f = fopen(r, "rb");
	if (!f) {
		if (error)
			*error = "no está";
		return NULL;
	}
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (n < 0 || (u32)n > max) {
		fclose(f);
		if (error)
			*error = n < 0 ? "no se puede leer" : "es demasiado grande";
		return NULL;
	}
	d = so_pide((size_t)n + 1);
	if (!d) {
		fclose(f);
		if (error)
			*error = "no hay memoria para leerlo";
		return NULL;
	}
	if (n && fread(d, 1, (size_t)n, f) != (size_t)n) {
		fclose(f);
		so_suelta(d);
		if (error)
			*error = "no se puede leer";
		return NULL;
	}
	fclose(f);
	d[n] = 0;
	*largo_ = (u32)n;
	return d;
}

void *so_crea(const char *ruta, const char **error)
{
	char r[1024];
	FILE *f;

	ruta_hispa(ruta, r);
	f = fopen(r, "wb");
	if (!f && error)
		*error = errno == EROFS ? "el disco es de solo leer" : errno == ENOSPC ? "el disco está lleno" : "no se puede crear";
	return f;
}

int so_escribe(void *f, const void *d, u32 n)
{
	return n && fwrite(d, 1, n, f) != n ? -1 : 0;
}

int so_cierra(void *f)
{
	int r = fflush(f) ? -1 : 0;

	if (fsync(fileno(f)))
		r = r ? r : 0;
	return fclose(f) ? -1 : r;
}

int so_borra(const char *ruta)
{
	char r[1024];

	ruta_hispa(ruta, r);
	return remove(r) ? -1 : 0;
}

/* (la oficina 2) hacer una carpeta */
int so_haz_carpeta(const char *ruta)
{
	char r[1024];
	struct stat st;

	ruta_hispa(ruta, r);
	if (!stat(r, &st))
		return S_ISDIR(st.st_mode) ? 0 : -1;
	return mkdir(r, 0700) ? -1 : 0;
}

int so_renombra(const char *de, const char *a)
{
	char r[1024], s[1024];

	ruta_hispa(de, r);
	ruta_hispa(a, s);
	return rename(r, s) ? -1 : 0;
}

int so_existe(const char *ruta)
{
	char r[1024];
	struct stat st;

	ruta_hispa(ruta, r);
	if (stat(r, &st))
		return 0;
	return S_ISDIR(st.st_mode) ? 2 : 1;
}

typedef struct {
	DIR *d;
	char ruta[1024];
} hcarpeta;

void *so_abre_carpeta(const char *ruta)
{
	hcarpeta *c = so_pide(sizeof *c);

	if (!c)
		return NULL;
	ruta_hispa(ruta, c->ruta);
	if (!c->ruta[0])
		copia(c->ruta, "/", sizeof c->ruta);
	c->d = opendir(c->ruta);
	if (!c->d) {
		so_suelta(c);
		return NULL;
	}
	return c;
}

int so_lee_carpeta(void *cc, so_entrada *e)
{
	hcarpeta *c = cc;
	struct dirent *de;

	while ((de = readdir(c->d))) {
		char r[1300];
		struct stat st;

		if (de->d_name[0] == '.')
			continue;
		fmt(r, sizeof r, "%s/%s", strcmp(c->ruta, "/") ? c->ruta : "", de->d_name);
		if (stat(r, &st))
			continue;
		copia(e->nombre, de->d_name, sizeof e->nombre);
		copia(e->corto, de->d_name, sizeof e->corto);
		e->tamano = (u32)st.st_size;
		e->carpeta = S_ISDIR(st.st_mode);
		return 1;
	}
	return 0;
}

void so_cierra_carpeta(void *cc)
{
	hcarpeta *c = cc;

	if (!c)
		return;
	closedir(c->d);
	so_suelta(c);
}

int so_nombres_largos(void)
{
	return 1;
}

char so_unidad_sistema(void)
{
	return 'C';
}

/* (USUARIOS) en Hispa-64 lo de cada usuario es su casa ($HOME: hoy.c) */
int so_carpeta_usuario(char *d, u32 cabe)
{
	if (cabe)
		d[0] = 0;
	return 0;
}

/* ---- lo demás ---- */
void so_dice(const char *t)
{
	fputs(t, stderr);
}

static char args_linea[4096];

int so_argumentos(char *d, int cabe)
{
	copia(d, args_linea, (u32)cabe);
	return (int)largo(d);
}

u32 so_tics(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (u32)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

u32 so_hz(void)
{
	return 1000;
}

void so_duerme(u32 t)
{
	struct timespec d;

	d.tv_sec = t / 1000;
	d.tv_nsec = (long)(t % 1000) * 1000000;
	nanosleep(&d, NULL);
}

void so_ahora(int *ano, int *mes, int *dia, int *hora, int *min, int *seg)
{
	time_t t = time(NULL);
	struct tm m;

	localtime_r(&t, &m);	/* la hora local (la zona, de TZ y /etc/localtime), la que ve quien la usa */
	*ano = m.tm_year + 1900;
	*mes = m.tm_mon + 1;
	*dia = m.tm_mday;
	*hora = m.tm_hour;
	*min = m.tm_min;
	*seg = m.tm_sec;
}

double so_raiz(double x) { return sqrt(x); }
double so_suelo(double x) { return floor(x); }
double so_techo(double x) { return ceil(x); }
double so_abs(double x) { return fabs(x); }

/* ---- las ventanas (el servidor VENTANAS) ---- */
#define MAX_V 8
static hv_control *ctl;
static struct {
	hv_ventana *h;		/* su hueco */
	u32 *px;		/* sus puntos (la memoria compartida) */
	int an, al;
	size_t largo;
	char buf[48];
	int ranura;		/* [estable, U2] la de hv_bloque, o -1 (un hueco de los de antes) */
} V[MAX_V + 1];
static int n_bufs;

/* [estable, U2] lo propio con VENTANAS: su socket y su bloque (hv.h) */
#ifndef F_ADD_SEALS
#define F_ADD_SEALS 1033
#define F_SEAL_SEAL 1
#define F_SEAL_SHRINK 2
#define F_SEAL_GROW 4
#endif
static int hv_sock = -1;
static hv_bloque *blq;
static int v2_mirado;

static void conecta_v2(void)
{
	const char *e;
	int s, m, ti;
	unsigned long long marca;
	struct stat st;
	socklen_t l = sizeof ti;
	hv_bloque *b;

	if (v2_mirado)
		return;
	v2_mirado = 1;
	e = getenv(HV_ENTORNO);
	if (!e)
		return;
	if (sscanf(e, "%d,%d,%llx", &s, &m, &marca) != 3) {
		fprintf(stderr, "(%s no vale: «%s»; la ventana, por lo común)\n", HV_ENTORNO, e);
		return;
	}
	/* (un nieto que haya heredado la variable sin los descriptores: lo que
	 * tenga en esos números no es esto) */
	if (fstat(m, &st) || st.st_size != (off_t)sizeof(hv_bloque) ||
	    getsockopt(s, SOL_SOCKET, SO_TYPE, &ti, &l) || ti != SOCK_SEQPACKET) {
		fprintf(stderr, "(%s: el %d o el %d no son los de VENTANAS; la ventana, por lo común)\n", HV_ENTORNO, s, m);
		return;
	}
	b = mmap(0, sizeof *b, PROT_READ | PROT_WRITE, MAP_SHARED, m, 0);
	if (b == MAP_FAILED)
		return;
	if (b->magia != HV_MAGIA2 || b->marca != marca) {
		fprintf(stderr, "(%s: el bloque no es el suyo; la ventana, por lo común)\n", HV_ENTORNO);
		munmap(b, sizeof *b);
		return;
	}
	close(m);
	fcntl(s, F_SETFD, FD_CLOEXEC);
	blq = b;
	hv_sock = s;
}

static int manda_msg(u32 tipo, int ranura, u32 gen, int an, int al, int fd)
{
	hv_msg m;
	struct iovec io;
	struct msghdr mh;
	union {
		struct cmsghdr c;
		char b[CMSG_SPACE(sizeof(int))];
	} u;

	memset(&m, 0, sizeof m);
	m.tipo = tipo;
	m.ranura = ranura;
	m.gen = gen;
	m.an = an;
	m.al = al;
	io.iov_base = &m;
	io.iov_len = sizeof m;
	memset(&mh, 0, sizeof mh);
	mh.msg_iov = &io;
	mh.msg_iovlen = 1;
	if (fd >= 0) {
		struct cmsghdr *c;

		memset(&u, 0, sizeof u);
		mh.msg_control = u.b;
		mh.msg_controllen = sizeof u.b;
		c = CMSG_FIRSTHDR(&mh);
		c->cmsg_level = SOL_SOCKET;
		c->cmsg_type = SCM_RIGHTS;
		c->cmsg_len = CMSG_LEN(sizeof(int));
		memcpy(CMSG_DATA(c), &fd, sizeof fd);
	}
	/* (el aviso, sin esperar: si la cola está llena, VENTANAS ya tiene algo
	 * que mirar; el búfer, esperando: no se puede perder) */
	for (;;) {
		ssize_t r = sendmsg(hv_sock, &mh, MSG_NOSIGNAL | (fd < 0 ? MSG_DONTWAIT : 0));

		if (r >= 0)
			return 1;
		if (errno != EINTR)
			return fd < 0 && errno == EAGAIN;
	}
}

static int conecta(void)
{
	int fd;

	if (ctl)
		return 1;
	fd = shm_open(HV_NOMBRE, O_RDWR, 0);
	if (fd < 0)
		return 0;
	ctl = mmap(0, sizeof(hv_control), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (ctl == MAP_FAILED || ctl->magia != HV_MAGIA) {
		ctl = NULL;
		return 0;
	}
	return 1;
}

static void avisa(void)
{
	if (hv_sock >= 0) {
		manda_msg(HV_M_AVISO, 0, 0, 0, 0, -1);
		return;
	}
	__sync_fetch_and_add(&ctl->aviso, 1);
	hv_despierta(&ctl->aviso);
}

static void pide(int v, u32 p)
{
	if (v < 1 || v > MAX_V || !V[v].h)
		return;
	__sync_fetch_and_or(&V[v].h->pide, p);
	avisa();
}

/* un búfer de an x al para la ventana v (el de antes, fuera) */
static int pon_bufer(int v, int an, int al)
{
	char nombre[48];
	size_t l = (size_t)an * al * 4;
	int fd;
	u32 *p;

	if (V[v].ranura >= 0) {
		/* [estable, U2] un memfd, sellado (VENTANAS no lo pone si no) y por el socket */
		fd = (int)syscall(SYS_memfd_create, "hv", 3 /* MFD_CLOEXEC | MFD_ALLOW_SEALING */);
		if (fd < 0)
			return 0;
		if (ftruncate(fd, (off_t)l) || fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_SEAL)) {
			close(fd);
			return 0;
		}
		p = mmap(0, l, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
		if (p == MAP_FAILED) {
			close(fd);
			return 0;
		}
		for (size_t i = 0; i < (size_t)an * al; i++)
			p[i] = 0xF4F4F4;
		if (!manda_msg(HV_M_BUFER, V[v].ranura, V[v].h->gen + 1, an, al, fd)) {
			close(fd);
			munmap(p, l);
			return 0;
		}
		close(fd);
		if (V[v].px)
			munmap(V[v].px, V[v].largo);
		V[v].px = p;
		V[v].an = an;
		V[v].al = al;
		V[v].largo = l;
		V[v].buf[0] = 0;
		V[v].h->buf[0] = 0;
		V[v].h->an = an;
		V[v].h->al = al;
		__sync_fetch_and_add(&V[v].h->gen, 1);
		return 1;
	}
	fmt(nombre, sizeof nombre, "/hv-%d-%d", (int)getpid(), ++n_bufs);
	fd = shm_open(nombre, O_CREAT | O_EXCL | O_RDWR, 0600);
	if (fd < 0)
		return 0;
	if (ftruncate(fd, (off_t)l)) {
		close(fd);
		shm_unlink(nombre);
		return 0;
	}
	p = mmap(0, l, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (p == MAP_FAILED) {
		shm_unlink(nombre);
		return 0;
	}
	/* (lo de dentro, del color de las ventanas mientras el programa pinta) */
	{
		size_t i;

		for (i = 0; i < (size_t)an * al; i++)
			p[i] = 0xF4F4F4;
	}
	if (V[v].px) {
		munmap(V[v].px, V[v].largo);
		shm_unlink(V[v].buf);
	}
	V[v].px = p;
	V[v].an = an;
	V[v].al = al;
	V[v].largo = l;
	copia(V[v].buf, nombre, sizeof V[v].buf);
	copia(V[v].h->buf, nombre, sizeof V[v].h->buf);
	V[v].h->an = an;
	V[v].h->al = al;
	__sync_fetch_and_add(&V[v].h->gen, 1);
	return 1;
}

int so_ventana(const char *titulo, int an, int al)
{
	int v, i;

	if (!conecta()) {
		fputs("(no está el servidor de ventanas: arránquelo con VENTANAS)\n", stderr);
		return 0;
	}
	for (v = 1; v <= MAX_V && V[v].h; v++)
		;
	if (v > MAX_V)
		return 0;
	if (an < 120)
		an = 120;
	if (al < 80)
		al = 80;
	if (an > ctl->libre_an)
		an = ctl->libre_an;
	if (al > ctl->libre_al - 30)
		al = ctl->libre_al - 30;
	conecta_v2();
	V[v].ranura = -1;
	if (blq) {
		/* [estable, U2] una ranura de su bloque (LIBRE: VENTANAS ya la ha soltado) */
		for (i = 0; i < HV_RANURAS; i++) {
			int k, usada = 0;

			for (k = 1; k <= MAX_V; k++)
				if (V[k].h == &blq->v[i])
					usada = 1;
			if (!usada && blq->v[i].estado == HV_LIBRE)
				break;
		}
		if (i >= HV_RANURAS)
			return 0;
		blq->v[i].estado = HV_TOMADA;
		V[v].h = &blq->v[i];
		V[v].ranura = i;
	} else {
		for (i = 0; i < HV_MAX; i++)
			if (__sync_bool_compare_and_swap(&ctl->v[i].estado, HV_LIBRE, HV_TOMADA))
				break;
		if (i >= HV_MAX)
			return 0;
		V[v].h = &ctl->v[i];
	}
	memset((void *)&V[v].h->pide, 0, sizeof(hv_ventana) - offsetof(hv_ventana, pide));
	V[v].h->pid = getpid();
	copia(V[v].h->titulo, titulo, sizeof V[v].h->titulo);
	if (!pon_bufer(v, an, al)) {
		V[v].h->estado = HV_LIBRE;
		V[v].h = NULL;
		return 0;
	}
	V[v].h->sx0 = 0;
	V[v].h->sy0 = 0;
	V[v].h->sx1 = an;
	V[v].h->sy1 = al;
	__sync_synchronize();
	V[v].h->estado = HV_LISTA;
	avisa();
	return v;
}

void so_titulo(int v, const char *t)
{
	if (v < 1 || v > MAX_V || !V[v].h)
		return;
	copia(V[v].h->titulo, t, sizeof V[v].h->titulo);
	pide(v, HV_P_TITULO);
}

void so_maximiza(int v)
{
	pide(v, HV_P_MAXIMIZA);
}

/* [Oficina 64] (HV_P_COMPLETA, lo de los juegos) */
void so_pantalla_completa(int v, int si)
{
	pide(v, si ? HV_P_COMPLETA : HV_P_VENTANA);
}

void so_centra(int v)
{
	pide(v, HV_P_CENTRA);
}

void so_cierra_ventana(int v)
{
	if (v < 1 || v > MAX_V || !V[v].h)
		return;
	pide(v, HV_P_CIERRA);
	if (V[v].px) {
		munmap(V[v].px, V[v].largo);
		if (V[v].buf[0])
			shm_unlink(V[v].buf);
	}
	memset(&V[v], 0, sizeof V[v]);
}

void so_pantalla(int *an, int *al)
{
	if (conecta()) {
		*an = ctl->libre_an;
		*al = ctl->libre_al;
	} else {
		*an = 1024;
		*al = 700;
	}
}

void so_pantalla_entera(int *an, int *al)
{
	if (conecta()) {
		*an = ctl->pant_an;
		*al = ctl->pant_al;
	} else {
		*an = 1024;
		*al = 768;
	}
}

void so_mapa(int v, int x, int y, int an, int al, const u32 *px, int paso)
{
	int tomado;
	hv_ventana *h;
	int f;

	if (v < 1 || v > MAX_V || !V[v].h || !V[v].px)
		return;
	h = V[v].h;
	/* (recortado al búfer) */
	if (x < 0) {
		px -= x;
		an += x;
		x = 0;
	}
	if (y < 0) {
		px -= (long)y * paso;
		al += y;
		y = 0;
	}
	if (x + an > V[v].an)
		an = V[v].an - x;
	if (y + al > V[v].al)
		al = V[v].al - y;
	if (an <= 0 || al <= 0)
		return;
	for (f = 0; f < al; f++)
		memcpy(V[v].px + (size_t)(y + f) * V[v].an + x, px + (size_t)f * paso, (size_t)an * 4);
	tomado = hv_toma_hasta(&h->s_cerrojo, 50000000);	/* ([estable] con límite) */
	if (h->sx1 <= h->sx0 || h->sy1 <= h->sy0) {
		h->sx0 = x;
		h->sy0 = y;
		h->sx1 = x + an;
		h->sy1 = y + al;
	} else {
		if (x < h->sx0) h->sx0 = x;
		if (y < h->sy0) h->sy0 = y;
		if (x + an > h->sx1) h->sx1 = x + an;
		if (y + al > h->sy1) h->sy1 = y + al;
	}
	if (tomado)
		hv_suelta(&h->s_cerrojo);
	pide(v, HV_P_SUCIO);
}

int so_lee_suceso(int v, so_suceso *s, int espera)
{
	hv_ventana *h;
	u32 visto;

	memset(s, 0, sizeof *s);
	if (v < 1 || v > MAX_V || !V[v].h)
		return 0;
	h = V[v].h;
	for (;;) {
		visto = h->ev_aviso;
		if (h->ev_toma != h->ev_pon)
			break;
		if (!espera)
			return 0;
		/* (si el servidor ya no está, se cierra) */
		if (ctl->servidor > 0 && kill(ctl->servidor, 0) && errno == ESRCH) {
			s->clase = SO_SALE;
			return 1;
		}
		hv_espera(&h->ev_aviso, visto, 1000);
	}
	__sync_synchronize();
	memcpy(s, (const void *)&h->ev[h->ev_toma % HV_COLA], sizeof *s);
	__sync_synchronize();
	h->ev_toma++;
	/* el tamaño nuevo: un búfer de ese tamaño antes de que el programa pinte */
	if (s->clase == SO_TAMANO && (s->x != V[v].an || s->y != V[v].al) && s->x > 0 && s->y > 0) {
		if (pon_bufer(v, s->x, s->y))
			pide(v, HV_P_BUFER);
	}
	return 1;
}

/* [Oficina 64] esperar un suceso, con un plazo */
int so_lee_suceso_plazo(int v, so_suceso *s, u32 ms)
{
	u32 t0 = so_tics();

	for (;;) {
		hv_ventana *h;
		u32 visto, pasado;

		if (v < 1 || v > MAX_V || !V[v].h)
			return 0;
		h = V[v].h;
		visto = h->ev_aviso;
		if (h->ev_toma != h->ev_pon)
			return so_lee_suceso(v, s, 0);
		pasado = so_tics() - t0;
		if (pasado >= ms) {
			memset(s, 0, sizeof *s);
			return 0;
		}
		if (ctl->servidor > 0 && kill(ctl->servidor, 0) && errno == ESRCH)
			return so_lee_suceso(v, s, 1);
		hv_espera(&h->ev_aviso, visto, (int)(ms - pasado > 1000 ? 1000 : ms - pasado));
	}
}

void so_menu(int v, int x, int y, const char *opciones, u32 grises, u32 etiqueta)
{
	hv_ventana *h;

	if (v < 1 || v > MAX_V || !V[v].h)
		return;
	h = V[v].h;
	h->menu_x = x;
	h->menu_y = y;
	h->menu_grises = grises;
	h->menu_etiqueta = etiqueta;
	copia(h->menu, opciones, sizeof h->menu);
	pide(v, HV_P_MENU);
}

int so_control(void)
{
	return ctl ? (int)ctl->control : 0;
}

void so_al_portapapeles(const char *t, u32 n)
{
	if (!conecta())
		return;
	if (n >= HV_PAPEL)
		n = HV_PAPEL - 1;
	/* ([estable] con límite: otro programa puede no soltarlo nunca) */
	if (!hv_toma_hasta(&ctl->p_cerrojo, 50000000))
		return;
	memcpy(ctl->papel, t, n);
	ctl->papel[n] = 0;
	ctl->p_n = n;
	hv_suelta(&ctl->p_cerrojo);
}

char *so_del_portapapeles(u32 *n)
{
	char *d;

	u32 l;

	if (!conecta() || !ctl->p_n)
		return NULL;
	if (!hv_toma_hasta(&ctl->p_cerrojo, 50000000))
		return NULL;
	/* ([estable] lo que dice el bloque común, acotado: lo escribe cualquiera) */
	l = ctl->p_n;
	if (l >= HV_PAPEL)
		l = HV_PAPEL - 1;
	d = so_pide(l + 1);
	if (d) {
		memcpy(d, ctl->papel, l);
		d[l] = 0;
		*n = l;
	}
	hv_suelta(&ctl->p_cerrojo);
	return d;
}

int so_fondo_escritorio(const u32 *px, int an, int al)
{
	(void)px;
	(void)an;
	(void)al;
	return -1;
}

void so_puntero(int v, int forma)
{
	if (v < 1 || v > MAX_V || !V[v].h || V[v].h->forma == forma)
		return;
	V[v].h->forma = forma;
	pide(v, HV_P_PUNTERO);
}

void so_puntero_zona(int v, int x, int y, int an, int al, int forma)
{
	hv_ventana *h;

	if (v < 1 || v > MAX_V || !V[v].h)
		return;
	h = V[v].h;
	if (an <= 0) {
		h->n_zonas = 0;
	} else if (h->n_zonas < 16) {
		h->zona[h->n_zonas][0] = x;
		h->zona[h->n_zonas][1] = y;
		h->zona[h->n_zonas][2] = an;
		h->zona[h->n_zonas][3] = al;
		h->zona[h->n_zonas][4] = forma;
		h->n_zonas++;
	}
	pide(v, HV_P_PUNTERO);
}

/* el programa (PLUMA.BIN, \HISPA\PLUMA.BIN, /PLUMA...): /PLUMA */
static void ruta_programa(const char *p, char *d, u32 cabe)
{
	const char *n = p, *q;
	u32 i = 1;

	for (q = p; *q; q++)
		if (*q == '\\' || *q == '/')
			n = q + 1;
	d[0] = '/';
	while (*n && *n != '.' && i + 1 < cabe) {
		d[i++] = (*n >= 'a' && *n <= 'z') ? (char)(*n - 32) : *n;
		n++;
	}
	d[i] = 0;
}

int so_lanza(const char *programa, const char *args)
{
	char r[300], a[1024], *argv[16];
	int n = 0;
	char *s;
	pid_t h;

	ruta_programa(programa, r, sizeof r);
	copia(a, args ? args : "", sizeof a);
	argv[n++] = r;
	for (s = strtok(a, " "); s && n < 15; s = strtok(NULL, " "))
		argv[n++] = s;
	argv[n] = NULL;
	if (posix_spawn(&h, r, NULL, NULL, argv, environ))
		return -1;
	return 0;
}

/* ---- [etapa 11 a] imprimir: con IMPRIMIR (castel/nucleo64/programas/imprimir) ---- */
/* (la de IMPRIMIR: en la casa, si es de escribir; si no, en /tmp) */
static const char *archivo_impresora(void)
{
	static char r[600];
	const char *h = getenv("HOME");

	if (casa_vale(h))
		fmt(r, sizeof r, "%s/.config/impresora.txt", h);
	else
		copia(r, "/tmp/.config/impresora.txt", sizeof r);
	return r;
}

int so_impresora(char *d, int cabe)
{
	FILE *f = fopen(archivo_impresora(), "r");
	u32 n;

	if (cabe > 0)
		d[0] = 0;
	if (!f)
		return 0;
	if (!fgets(d, cabe, f))
		d[0] = 0;
	fclose(f);
	n = largo(d);
	while (n && (d[n - 1] == '\n' || d[n - 1] == '\r' || d[n - 1] == ' '))
		d[--n] = 0;
	return n > 0;
}

/* IMPRIMIR con esos argumentos: su código, y lo que ha dicho (sin
 * «IMPRIMIR: » delante) en «msj» */
static int imprimir_(char **argv, char *msj, int cabe)
{
	int p[2], st = 0;
	u32 n = 0;
	pid_t h;
	posix_spawn_file_actions_t fa;
	void (*antes)(int);
	char t[2048];

	if (cabe > 0)
		msj[0] = 0;
	if (pipe2(p, O_CLOEXEC))
		return -1;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, p[1], 1);
	posix_spawn_file_actions_adddup2(&fa, p[1], 2);
	/* (aquí hace falta su código: SIGCHLD, el de siempre, mientras) */
	antes = signal(SIGCHLD, SIG_DFL);
	if (posix_spawn(&h, "/IMPRIMIR", &fa, NULL, argv, environ)) {
		posix_spawn_file_actions_destroy(&fa);
		close(p[0]);
		close(p[1]);
		signal(SIGCHLD, antes);
		copia(msj, "no está el programa IMPRIMIR", (u32)cabe);
		return -1;
	}
	posix_spawn_file_actions_destroy(&fa);
	close(p[1]);
	for (;;) {
		ssize_t k = read(p[0], t + n, sizeof t - 1 - n);

		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			break;
		n += (u32)k;
		if (n >= sizeof t - 1)
			break;
	}
	close(p[0]);
	t[n] = 0;
	while (waitpid(h, &st, 0) < 0 && errno == EINTR)
		;
	signal(SIGCHLD, antes);
	/* (sin «IMPRIMIR: » ni el salto del final) */
	{
		char *a = t, *b = msj;
		u32 q = 0;

		while (*a && q + 1 < (u32)cabe) {
			if (!strncmp(a, "IMPRIMIR: ", 10) && (a == t || a[-1] == '\n'))
				a += 10;
			b[q++] = *a++;
		}
		while (q && (b[q - 1] == '\n' || b[q - 1] == ' '))
			q--;
		b[q] = 0;
	}
	return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

int so_pon_impresora(const char *uri, char *msj, int cabe)
{
	char u[600];
	char *argv[] = { "/IMPRIMIR", "-g", u, NULL };

	copia(u, uri, sizeof u);
	return imprimir_(argv, msj, cabe);
}

int so_imprime(const char *pdf, const char *titulo, char *msj, int cabe)
{
	char r[1024], t[300];
	char *argv[] = { "/IMPRIMIR", "-t", t, r, NULL };

	ruta_hispa(pdf, r);
	copia(t, titulo && titulo[0] ? titulo : "Documento", sizeof t);
	return imprimir_(argv, msj, cabe);
}

static char nombre_programa[300];

void so_programa(char *d, u32 cabe)
{
	copia(d, nombre_programa, cabe);
}

static void al_salir(void)
{
	int v;

	for (v = 1; v <= MAX_V; v++)
		if (V[v].h)
			so_cierra_ventana(v);
}

int main(int argc, char **argv)
{
	int i, r;

	/* (los hijos que lance, sin zombis) */
	signal(SIGCHLD, SIG_IGN);
	copia(nombre_programa, argv[0], sizeof nombre_programa);
	args_linea[0] = 0;
	for (i = 1; i < argc; i++) {
		int esp = strchr(argv[i], ' ') != NULL;

		if (i > 1)
			anade(args_linea, " ", sizeof args_linea);
		if (esp)
			anade(args_linea, "\"", sizeof args_linea);
		anade(args_linea, argv[i], sizeof args_linea);
		if (esp)
			anade(args_linea, "\"", sizeof args_linea);
	}
	atexit(al_salir);
	r = ofi_principal(args_linea);
	return r;
}

/* (MENÚ-IMAGEN) la imagen del portapapeles del sistema: aquí, aún no */
int so_imagen_al_portapapeles(const u8 *d, u32 n)
{
	(void)d;
	(void)n;
	return -1;
}

u8 *so_imagen_del_portapapeles(u32 *n)
{
	*n = 0;
	return NULL;
}

int so_portapapeles_es_imagen(void)
{
	return 0;
}
