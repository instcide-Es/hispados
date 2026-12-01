/* rp_so64.c - el Reproductor de Hispa-64: lo de castel/nucleo32/reproductor/so.h
 * (lo que pide el motor de Hispa-Pentium: archivos, carpetas, el tiempo, el
 * sonido y el CD de música) con la capa POSIX de Hispa-64 (musl). Va en el
 * «mundo del motor» (haz64.sh lo junta con el motor en un solo objeto y
 * deja a la vista solo lo de puente.h: los nombres so_* de aquí no chocan con
 * los de la oficina). La ventana no es de aquí: la pinta ventana64.c con la
 * biblioteca de la oficina.
 *
 * El sonido, por /dev/dsp (como OSS: el núcleo de Hispa-64, disp64.cas):
 * estéreo de 16 bits a la frecuencia de la tarjeta (48 kHz), sin esperar
 * (O_NONBLOCK: se da lo que cabe), lo que falta por sonar con
 * SNDCTL_DSP_GETODELAY, el volumen de este programa en la mezcla con
 * SNDCTL_DSP_SETPLAYVOL, y SNDCTL_DSP_SETFRAGMENT (unos 64 ms de bloques;
 * con la rama h64-juegos el núcleo lo respeta como tope de lo adelantado).
 * OSS no sabe «vaciar» ni «pausa» sin esperar: vaciar se hace como si se
 * hubiera tirado lo de la cola (lo que aún suena, unos 250 ms, no cuenta
 * para el motor) y la pausa deja sonar lo que ya estaba dado.
 * Con REPRO_DSP=archivo (el anfitrión, las pruebas), el sonido va a ese
 * .WAV y la «tarjeta» se lo lleva a su paso (con el reloj de la oficina,
 * so_tics: el «pasa N» de los guiones también cuenta aquí).
 *
 * El CD de música: los ioctl de Linux sobre /dev/sr0 ... /dev/sr3
 * (CDROMREADTOCHDR, CDROMREADTOCENTRY, CDROMREADAUDIO, CDROMEJECT). Hoy el
 * núcleo de 64 no lee CD (no hay ATAPI): no se abre y «no hay lectores»; el
 * día que los tenga, va solo. Con REPRO_CD y REPRO_TOC (como en el
 * anfitrión de Pentium), una imagen en crudo, para probar.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include "so.h"

/* (de la oficina: el reloj de la ventana; en el anfitrión, con el «pasa») */
extern u32 so_tics(void);
extern u32 so_hz(void);

void *so_pide(size_t n) { return n > 0x30000000u ? NULL : malloc(n ? n : 1); }
void *so_repide(void *p, size_t n) { return realloc(p, n ? n : 1); }
void so_suelta(void *p) { free(p); }
u32 so_memoria_usada(void) { return 0; }

/* ---- los archivos ---- */
struct so_archivo { int fd; u64 largo; };

so_archivo *so_abre(const char *ruta)
{
	int fd = open(ruta, O_RDONLY | O_CLOEXEC);
	so_archivo *a;
	struct stat st;

	if (fd < 0)
		return NULL;
	if (fstat(fd, &st) || S_ISDIR(st.st_mode) || !(a = malloc(sizeof *a))) {
		close(fd);
		return NULL;
	}
	a->fd = fd;
	a->largo = (u64)st.st_size;
	return a;
}

int so_lee(so_archivo *a, void *d, u32 n)
{
	u32 k = 0;

	while (k < n) {
		ssize_t r = read(a->fd, (u8 *)d + k, n - k);

		if (r < 0) {
			if (errno == EINTR)
				continue;
			return k ? (int)k : -1;
		}
		if (r == 0)
			break;
		k += (u32)r;
	}
	return (int)k;
}

int so_salta_a(so_archivo *a, u64 pos) { return lseek(a->fd, (off_t)pos, SEEK_SET) < 0 ? -1 : 0; }
u64 so_largo(so_archivo *a) { return a->largo; }
u64 so_donde(so_archivo *a) { off_t p = lseek(a->fd, 0, SEEK_CUR); return p < 0 ? 0 : (u64)p; }
void so_cierra(so_archivo *a) { if (a) { close(a->fd); free(a); } }

so_archivo *so_crea(const char *ruta)
{
	int fd = open(ruta, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
	so_archivo *a;

	if (fd < 0)
		return NULL;
	if (!(a = malloc(sizeof *a))) {
		close(fd);
		return NULL;
	}
	a->fd = fd;
	a->largo = 0;
	return a;
}

int so_escribe(so_archivo *a, const void *d, u32 n)
{
	u32 k = 0;

	while (k < n) {
		ssize_t r = write(a->fd, (const u8 *)d + k, n - k);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return -1;
		k += (u32)r;
	}
	return 0;
}

int so_borra(const char *ruta) { return unlink(ruta); }
int so_haz_carpeta(const char *ruta) { return mkdir(ruta, 0755); }

int so_existe(const char *ruta, int *c)
{
	struct stat st;

	if (stat(ruta, &st))
		return 0;
	if (c)
		*c = S_ISDIR(st.st_mode);
	return 1;
}

u8 *so_lee_todo(const char *ruta, u32 *largo, u32 max)
{
	so_archivo *a = so_abre(ruta);
	u8 *d;
	int k;

	if (!a)
		return NULL;
	if (a->largo > max || !(d = malloc(a->largo + 1))) {
		so_cierra(a);
		return NULL;
	}
	k = so_lee(a, d, (u32)a->largo);
	so_cierra(a);
	if (k < 0) {
		free(d);
		return NULL;
	}
	*largo = (u32)k;
	d[k] = 0;
	return d;
}

/* ---- las carpetas ---- */
typedef struct { DIR *d; char ruta[MAX_RUTA]; } carpeta;

void *so_abre_carpeta(const char *ruta)
{
	carpeta *c = malloc(sizeof *c);

	if (!c)
		return NULL;
	c->d = opendir(ruta);
	if (!c->d) {
		free(c);
		return NULL;
	}
	snprintf(c->ruta, sizeof c->ruta, "%s", ruta);
	return c;
}

int so_siguiente(void *cc, so_entrada *e)
{
	carpeta *c = cc;
	struct dirent *de;

	while ((de = readdir(c->d))) {
		struct stat st;
		char r[MAX_RUTA * 2];

		if (de->d_name[0] == '.')
			continue;		/* (., .. y los escondidos) */
		memset(e, 0, sizeof *e);
		snprintf(e->nombre, sizeof e->nombre, "%s", de->d_name);
		snprintf(e->visto, sizeof e->visto, "%s", de->d_name);
		snprintf(r, sizeof r, "%s/%s", c->ruta, de->d_name);
		if (de->d_type == DT_DIR)
			e->carpeta = 1;
		else if (de->d_type == DT_UNKNOWN || de->d_type == DT_LNK) {
			if (!stat(r, &st))
				e->carpeta = S_ISDIR(st.st_mode);
		}
		if (!e->carpeta && !stat(r, &st))
			e->tam = (u64)st.st_size;
		return 1;
	}
	return 0;
}

void so_cierra_carpeta(void *cc)
{
	carpeta *c = cc;

	if (c) {
		closedir(c->d);
		free(c);
	}
}

int so_unidades(char *letras, char *que, int cabe)
{
	if (cabe < 1)
		return 0;
	letras[0] = '/';
	que[0] = 'C';
	return 1;
}

char so_separador(void) { return '/'; }

/* $HOME/.config/reproductor/ (hecha si no está) */
void so_carpeta_propia(char *d, int cabe)
{
	const char *h = getenv("REPRO_CARPETA");
	char r[MAX_RUTA];

	if (h && h[0]) {
		snprintf(d, (size_t)cabe, "%s/", h);
		mkdir(h, 0700);
		return;
	}
	h = getenv("HOME");
	if (!h || !h[0] || access(h, W_OK))
		h = "/tmp";
	snprintf(r, sizeof r, "%s/.config", h);
	mkdir(r, 0700);
	snprintf(r, sizeof r, "%s/.config/reproductor", h);
	mkdir(r, 0700);
	snprintf(d, (size_t)cabe, "%s/", r);
}

/* la música: $REPRO_MUSICA, o $HOME/Música, $HOME/MUSICA, $HOME/DOCUMENT/MUSICA... o $HOME */
void so_carpeta_musica(char *d, int cabe)
{
	static const char *const sitios[] = { "Música", "Musica", "MUSICA", "musica", "Music", "DOCUMENT/MUSICA", "DOCUMENT/Música", "DOCUMENT", NULL };
	const char *h = getenv("REPRO_MUSICA");
	int i, c;

	if (h && h[0]) {
		snprintf(d, (size_t)cabe, "%s", h);
		return;
	}
	h = getenv("HOME");
	if (!h || !h[0])
		h = "/";
	for (i = 0; sitios[i]; i++) {
		snprintf(d, (size_t)cabe, "%s/%s", h, sitios[i]);
		if (so_existe(d, &c) && c)
			return;
	}
	snprintf(d, (size_t)cabe, "%s", h);
}

void so_a_utf8(const char *s, char *d, int cabe) { snprintf(d, (size_t)cabe, "%s", s); }
void so_de_utf8(const char *s, char *d, int cabe) { snprintf(d, (size_t)cabe, "%s", s); }

/* ---- el tiempo ---- */
u32 so_ms(void)
{
	u32 hz = so_hz();

	return hz == 1000 ? so_tics() : (u32)((u64)so_tics() * 1000 / (hz ? hz : 1000));
}

void so_duerme(u32 ms)
{
	struct timespec t = { ms / 1000, (long)(ms % 1000) * 1000000 };

	nanosleep(&t, NULL);
}

u32 so_ms_propios(void)
{
	struct timespec t;

	clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
	return (u32)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

u32 so_ciclos(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (u32)(t.tv_sec * 1000000 + t.tv_nsec / 1000);
}

void so_dice(const char *t) { fputs(t, stderr); }
void so_registro(const char *t) { if (getenv("REPRO_REGISTRO")) fputs(t, stderr); }
int so_argumentos(char *d, int cabe) { if (cabe > 0) d[0] = 0; return 0; }
int so_en_consola(void) { return 0; }
int so_tecla(void) { return 0; }

/* ---- el sonido ---- */
#define DSP_RESET 0x5000
#define DSP_SPEED 0xC0045002
#define DSP_SETFMT 0xC0045005
#define DSP_CHANNELS 0xC0045006
#define DSP_SETFRAGMENT 0xC004500A
#define DSP_GETODELAY 0x80045017
#define DSP_SETPLAYVOL 0xC0045018
#define AFMT_S16_LE 0x10

static int dsp = -1;		/* /dev/dsp */
static FILE *wav;		/* (REPRO_DSP: el de mentira) */
static u32 hz_son = 48000;
static u64 dadas;		/* las tramas dadas (las que cuenta el motor) */
static u64 tiradas;		/* (OSS) las que siguen en la cola tras «vaciar»: no cuentan */
/* el de mentira: la tarjeta, a su paso */
static int pausa_sim;
static u32 ms_ultimo, ms_sim;
static u64 vaciadas_sim;

static void cabecera_wav(void)
{
	u8 c[44];
	u32 datos = (u32)(dadas * 4);

	memcpy(c, "RIFF", 4);
	c[4] = (u8)(datos + 36); c[5] = (u8)((datos + 36) >> 8); c[6] = (u8)((datos + 36) >> 16); c[7] = (u8)((datos + 36) >> 24);
	memcpy(c + 8, "WAVEfmt ", 8);
	c[16] = 16; c[17] = c[18] = c[19] = 0;
	c[20] = 1; c[21] = 0; c[22] = 2; c[23] = 0;
	c[24] = (u8)hz_son; c[25] = (u8)(hz_son >> 8); c[26] = (u8)(hz_son >> 16); c[27] = 0;
	c[28] = (u8)(hz_son * 4); c[29] = (u8)(hz_son * 4 >> 8); c[30] = (u8)(hz_son * 4 >> 16); c[31] = 0;
	c[32] = 4; c[33] = 0; c[34] = 16; c[35] = 0;
	memcpy(c + 36, "data", 4);
	c[40] = (u8)datos; c[41] = (u8)(datos >> 8); c[42] = (u8)(datos >> 16); c[43] = (u8)(datos >> 24);
	fseek(wav, 0, SEEK_SET);
	fwrite(c, 1, 44, wav);
	fseek(wav, 0, SEEK_END);
}

u32 so_hz_tarjeta(void)
{
	const char *h = getenv("REPRO_HZ");

	return h ? (u32)atoi(h) : 48000;
}

int so_sonido_abre(u32 hz)
{
	const char *r = getenv("REPRO_DSP");
	int x;

	hz_son = hz;
	dadas = tiradas = 0;
	if (r && r[0]) {
		wav = fopen(r, "wb+");
		if (!wav)
			return 0;
		cabecera_wav();
		ms_ultimo = so_ms();
		return 1;
	}
	dsp = open("/dev/dsp", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
	if (dsp < 0)
		return 0;
	x = AFMT_S16_LE;
	ioctl(dsp, DSP_SETFMT, &x);
	x = 2;
	ioctl(dsp, DSP_CHANNELS, &x);
	x = (int)hz;
	if (ioctl(dsp, DSP_SPEED, &x) == 0 && x > 0)
		hz_son = (u32)x;
	/* 16 bloques de 4 KB como mucho por delante (unos 340 ms a 48 kHz) */
	x = 16 << 16 | 12;
	ioctl(dsp, DSP_SETFRAGMENT, &x);
	return 1;
}

static u64 tocadas_sim(void)
{
	u32 ahora = so_ms();
	u64 t;

	if (!pausa_sim)
		ms_sim += ahora - ms_ultimo;
	ms_ultimo = ahora;
	t = (u64)ms_sim * hz_son / 1000 + vaciadas_sim;
	return t > dadas ? dadas : t;
}

static u32 pendientes_dsp(void)
{
	int d = 0;

	if (dsp < 0 || ioctl(dsp, DSP_GETODELAY, &d) || d < 0)
		return 0;
	return (u32)d / 4;
}

u32 so_sonido_da(const i16 *d, u32 n)
{
	if (wav) {
		fwrite(d, 4, n, wav);
		dadas += n;
		return n;
	}
	if (dsp >= 0) {
		ssize_t r = write(dsp, d, (size_t)n * 4);

		if (r <= 0)
			return 0;
		dadas += (u64)r / 4;
		return (u32)(r / 4);
	}
	dadas += n;
	return n;
}

u32 so_sonido_en_cola(void)
{
	if (wav)
		return (u32)(dadas - tocadas_sim());
	if (dsp >= 0) {
		u32 p = pendientes_dsp();

		/* (lo «tirado» sigue en la cola de verdad: para el motor, no está) */
		if (p <= tiradas) {
			tiradas = p;
			return 0;
		}
		return p - (u32)tiradas;
	}
	return 0;
}

u64 so_sonido_tocadas(void)
{
	if (wav)
		return tocadas_sim();
	return dadas - so_sonido_en_cola();
}

void so_sonido_vacia(void)
{
	if (wav) {
		vaciadas_sim += dadas - tocadas_sim();
		return;
	}
	if (dsp >= 0) {
		u32 p = pendientes_dsp();

		tiradas = p;
	}
}

void so_sonido_pausa(int si)
{
	if (wav) {
		tocadas_sim();
		pausa_sim = si;
	}
}

void so_sonido_volumen(int v)
{
	int x;

	if (v < 0)
		v = 0;
	if (v > 100)
		v = 100;
	x = v | v << 8;
	if (dsp >= 0)
		ioctl(dsp, DSP_SETPLAYVOL, &x);
}

int so_sonido_volumen_general(int v) { return v < 0 ? 80 : v; }

void so_sonido_cierra(void)
{
	if (wav) {
		cabecera_wav();
		fclose(wav);
		wav = NULL;
	}
	if (dsp >= 0) {
		close(dsp);
		dsp = -1;
	}
}

/* ---- el CD de música ---- */
#define CDROMEJECT 0x5309
#define CDROMREADTOCHDR 0x5305
#define CDROMREADTOCENTRY 0x5306
#define CDROMREADAUDIO 0x530e
#define CDROM_LBA 1
#define CDROM_LEADOUT 0xAA
struct cd_tochdr { u8 primera, ultima; };
struct cd_tocentry { u8 pista; u8 adr_ctrl; u8 formato; union { struct { u8 m, s, f; } msf; int lba; } dir; u8 modo; };
struct cd_lee_audio { union { struct { u8 m, s, f; } msf; int lba; } dir; u8 formato; int n; u8 *buf; };

static int abre_lector(char letra)
{
	char r[24];

	if (letra < 'D' || letra > 'G')
		return -1;
	snprintf(r, sizeof r, "/dev/sr%d", letra - 'D');
	return open(r, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
}

int so_lectores_cd(char *letras, int cabe)
{
	int n = 0, i;

	if (getenv("REPRO_CD")) {
		if (cabe > 0)
			letras[n++] = 'D';
		return n;
	}
	for (i = 0; i < 4 && n < cabe; i++) {
		char r[24];

		snprintf(r, sizeof r, "/dev/sr%d", i);
		if (!access(r, R_OK))
			letras[n++] = (char)('D' + i);
	}
	return n;
}

int so_cd_toc(char letra, so_toc *t)
{
	const char *p = getenv("REPRO_TOC");
	struct cd_tochdr h;
	int fd, i, n = 0;

	memset(t, 0, sizeof *t);
	if (getenv("REPRO_CD") && p) {
		while (*p && n < 100) {
			t->pista[n].lba = (u32)atoi(p);
			t->pista[n].numero = (u8)(n + 1);
			n++;
			p = strchr(p, ',');
			if (!p)
				break;
			p++;
		}
		t->pistas = n - 1;
		t->primera = 1;
		return 0;
	}
	fd = abre_lector(letra);
	if (fd < 0)
		return -1;
	if (ioctl(fd, CDROMREADTOCHDR, &h) || h.ultima < h.primera || h.ultima > 99) {
		close(fd);
		return -1;
	}
	t->primera = h.primera;
	for (i = h.primera; i <= h.ultima + 1 && n < 99; i++) {
		struct cd_tocentry e;

		memset(&e, 0, sizeof e);
		e.pista = (u8)(i > h.ultima ? CDROM_LEADOUT : i);
		e.formato = CDROM_LBA;
		if (ioctl(fd, CDROMREADTOCENTRY, &e))
			break;
		t->pista[n].lba = (u32)e.dir.lba;
		t->pista[n].control = (u8)(e.adr_ctrl >> 4);	/* (cdte_adr:4, cdte_ctrl:4) */
		t->pista[n].numero = (u8)i;
		n++;
	}
	close(fd);
	if (n < 2)
		return -1;
	t->pistas = n - 1;
	return 0;
}

int so_cd_lee(char letra, u32 lba, u32 n, void *d)
{
	struct cd_lee_audio a;
	int fd, r;

	if (getenv("REPRO_CD")) {
		FILE *f = fopen(getenv("REPRO_CD"), "rb");
		size_t k;

		if (!f)
			return -1;
		fseeko(f, (off_t)lba * 2352, SEEK_SET);
		k = fread(d, 2352, n, f);
		fclose(f);
		return k == n ? 0 : -1;
	}
	fd = abre_lector(letra);
	if (fd < 0)
		return -1;
	memset(&a, 0, sizeof a);
	a.dir.lba = (int)lba;
	a.formato = CDROM_LBA;
	a.n = (int)n;
	a.buf = d;
	r = ioctl(fd, CDROMREADAUDIO, &a);
	close(fd);
	return r ? -1 : 0;
}

int so_cd_lee_crudo(char letra, u32 lba, u32 n, void *d) { return so_cd_lee(letra, lba, n, d); }

int so_cd_expulsa(char letra)
{
	int fd = abre_lector(letra), r;

	if (fd < 0)
		return -1;
	r = ioctl(fd, CDROMEJECT, 0);
	close(fd);
	return r;
}
