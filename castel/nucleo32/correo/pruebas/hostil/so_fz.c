/* so_anfitrion.c - Correo en Linux: lo de so.h con POSIX y OpenSSL, para
 * las pruebas (con ASan) y como modelo para Hispa-64. El STARTTLS lo hace
 * aquí lo mismo que TLS.BIN en Hispa-Pentium (lo plano de antes, sin que lo
 * vea el resto del programa). Las autoridades: las del sistema, o la del
 * archivo de CORREO_CA (la raíz de prueba). La carpeta del correo: la de
 * CORREO_DATOS (o ./correo-datos). La ventana (ui.h), nada.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <poll.h>
#include <netdb.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "so.h"
#include "ui.h"

/* ---- la memoria ---- */
static u32 usada;
void *so_pide(size_t n) { return malloc(n ? n : 1); }
void *so_repide(void *p, size_t n) { return realloc(p, n ? n : 1); }
void so_suelta(void *p) { free(p); }
u32 so_memoria_usada(void) { return usada; }

/* ---- los archivos ---- */
char so_barra(void) { return '/'; }

u8 *so_lee_archivo(const char *ruta, u32 *largo, u32 max)
{
	FILE *f = fopen(ruta, "rb");
	long n;
	u8 *d;

	*largo = 0;
	if (!f)
		return NULL;
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (n < 0 || (unsigned long)n > max) {
		fclose(f);
		return NULL;
	}
	d = malloc((size_t)n + 1);
	if (!d) {
		fclose(f);
		return NULL;
	}
	if (fread(d, 1, (size_t)n, f) != (size_t)n) {
		fclose(f);
		free(d);
		return NULL;
	}
	fclose(f);
	d[n] = 0;
	*largo = (u32)n;
	return d;
}

void *so_abre(const char *ruta, int modo)
{
	int fl = modo == SO_CREAR ? O_RDWR | O_CREAT | O_TRUNC : modo == SO_ANADIR ? O_WRONLY | O_CREAT | O_APPEND :
		 modo == SO_CAMBIAR ? O_RDWR | O_CREAT : O_RDONLY;
	int fd = open(ruta, fl, 0600);

	if (fd < 0)
		return NULL;
	return (void *)(intptr_t)(fd + 1);
}
#define FD(f) ((int)(intptr_t)(f) - 1)
int so_lee(void *f, void *d, u32 n) { ssize_t r = read(FD(f), d, n); return r < 0 ? -1 : (int)r; }
int so_escribe(void *f, const void *d, u32 n)
{
	const u8 *p = d;

	while (n) {
		ssize_t r = write(FD(f), p, n);

		if (r <= 0)
			return -1;
		p += r;
		n -= (u32)r;
	}
	return 0;
}
int so_posicion(void *f, u32 pos) { return lseek(FD(f), pos, SEEK_SET) == (off_t)pos ? 0 : -1; }
u32 so_largo(void *f) { struct stat s; return fstat(FD(f), &s) ? 0 : (u32)s.st_size; }
int so_cierra(void *f) { return f ? close(FD(f)) : -1; }
int so_borra(const char *ruta) { return unlink(ruta); }
int so_renombra(const char *de, const char *a) { return rename(de, a); }
int so_haz_carpeta(const char *ruta) { return mkdir(ruta, 0700) == 0 || errno == EEXIST ? 0 : -1; }
int so_existe(const char *ruta, int *es_carpeta)
{
	struct stat s;

	if (stat(ruta, &s))
		return 0;
	if (es_carpeta)
		*es_carpeta = S_ISDIR(s.st_mode);
	return 1;
}
int so_carpeta(const char *ruta, int (*f)(void *u, const char *nombre, u32 tam, int es_carpeta), void *u)
{
	DIR *d = opendir(ruta);
	struct dirent *e;

	if (!d)
		return -1;
	while ((e = readdir(d))) {
		char r[1024];
		struct stat s;

		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		snprintf(r, sizeof r, "%s/%s", ruta, e->d_name);
		if (stat(r, &s))
			continue;
		if (f(u, e->d_name, (u32)s.st_size, S_ISDIR(s.st_mode)))
			break;
	}
	closedir(d);
	return 0;
}

int so_carpeta_datos(char *d, int cabe)
{
	const char *e = getenv("CORREO_DATOS");

	snprintf(d, (size_t)cabe, "%s", e && e[0] ? e : "correo-datos");
	return so_haz_carpeta(d);
}
int so_carpeta_paso(char *d, int cabe)
{
	char t[200];

	so_carpeta_datos(t, sizeof t);
	snprintf(d, (size_t)cabe, "%s/paso", t);
	return so_haz_carpeta(d);
}
int so_carpeta_documentos(char *d, int cabe)
{
	char t[200];

	so_carpeta_datos(t, sizeof t);
	snprintf(d, (size_t)cabe, "%s/documentos", t);
	return so_haz_carpeta(d);
}

/* ---- el tiempo ---- */
static u64 ms_ahora(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (u64)t.tv_sec * 1000 + (u64)t.tv_nsec / 1000000;
}
u32 so_tics(void) { return (u32)(ms_ahora() / 10); }
u32 so_hz(void) { return 100; }
void so_duerme(u32 ms) { usleep(ms * 1000); }
i64 so_ahora(void)
{
	const char *e = getenv("CORREO_AHORA");

	return e ? strtoll(e, NULL, 10) : (i64)time(NULL);
}
int so_zona(i64 cuando)
{
	(void)cuando;
	return 60;
}
void so_azar(void *d, u32 n)
{
	static int ini;
	u8 *p = d;

	if (!ini) {
		srandom((unsigned)ms_ahora() ^ (unsigned)getpid());
		ini = 1;
	}
	while (n--)
		*p++ = (u8)random();
}

void so_apunta(const char *f, ...)
{
	va_list a;

	if (getenv("CORREO_CALLA"))
		return;
	va_start(a, f);
	fputs("correo: ", stderr);
	vfprintf(stderr, f, a);
	fputc('\n', stderr);
	va_end(a);
}
void so_dice(const char *t) { fputs(t, stdout); fflush(stdout); }

/* ==== (arnes) la red: un bufer en memoria ==== */
const u8 *fz_red; size_t fz_red_n, fz_red_p;
char fz_et[32] = "c0";
int fz_conexiones, fz_lanzados;
char fz_ultimo_lanzado[1400];
int so_conecta(const char *servidor, u32 puerto, int modo, u32 espera_ms, char *error, int cabe)
{
	(void)servidor; (void)puerto; (void)modo; (void)espera_ms; (void)error; (void)cabe;
	fz_conexiones++;
	return 1;
}
int so_envia(int c, const void *d, u32 n)
{
	const char *p = d; u32 i = 0;
	(void)c;
	if (getenv("FZ_VER")) { fprintf(stderr, "C: "); fwrite(d, 1, n > 300 ? 300 : n, stderr); if (n && p[n-1] != '\n') fputc('\n', stderr); }
	if (n > 2 && p[0] == 'c' && p[1] >= '0' && p[1] <= '9') {
		while (i < n && i < 30 && p[i] != ' ') i++;
		if (i < n && p[i] == ' ') { memcpy(fz_et, p, i); fz_et[i] = 0; }
	}
	return 0;
}
/* un renglon cada vez (o lo que quepa); un octeto 0x01 al principio de un renglon es la etiqueta de la ultima orden */
int so_recibe(int c, void *d, u32 cabe, u32 espera_ms)
{
	u8 *o = d; u32 k = 0;
	(void)c; (void)espera_ms;
	if (fz_red_p >= fz_red_n || !cabe) return 0;
	/* un octeto 0x02 al principio de un renglon: «ahora no hay mas» (una vez) */
	if (fz_red[fz_red_p] == 2 && (fz_red_p == 0 || fz_red[fz_red_p - 1] == '\n')) { fz_red_p++; return SO_E_ESPERA; }
	if (fz_red[fz_red_p] == 1 && (fz_red_p == 0 || fz_red[fz_red_p - 1] == '\n' || fz_red[fz_red_p - 1] == 2)) {
		u32 l = (u32)strlen(fz_et);
		if (l <= cabe) { memcpy(o, fz_et, l); k = l; fz_red_p++; }
	}
	while (k < cabe && fz_red_p < fz_red_n) {
		u8 x = fz_red[fz_red_p++];
		o[k++] = x;
		if (x == '\n') break;
	}
	if (getenv("FZ_VER")) { fprintf(stderr, "S: "); fwrite(o, 1, k > 300 ? 300 : k, stderr); if (k && o[k-1] != '\n') fputc('\n', stderr); }
	return (int)k;
}
void so_cierra_con(int c) { (void)c; }
int so_cifrado(int c, char *d, int cabe) { (void)c; snprintf(d, (size_t)cabe, "TLS de mentira"); return 1; }
int so_dns(const u8 *pregunta, u32 n, u8 *respuesta, u32 cabe, u32 espera_ms)
{
	(void)pregunta, (void)n, (void)respuesta, (void)cabe, (void)espera_ms;
	return -1;
}

int so_hay_red(void) { return 1; }

/* ---- los otros programas ---- */
int so_lanza_espera_del_proyecto(const char *programa, const char *argumentos)
{
	char t[1200];
	int r;

	snprintf(t, sizeof t, "%s %s", programa, argumentos ? argumentos : "");
	r = system(t);
	return r < 0 ? -1 : WEXITSTATUS(r);
}
int so_lanza_del_proyecto(const char *programa, const char *argumentos)
{
	(void)programa;
	(void)argumentos;
	return -1;
}
int so_programa(const char *nombre, char *ruta, int cabe)
{
	const char *e = getenv("CORREO_PROGRAMAS");

	if (!e)
		return 0;
	snprintf(ruta, (size_t)cabe, "%s/%s", e, nombre);
	return access(ruta, X_OK) == 0;
}
static int argc_;
static char **argv_;
int so_argumentos(char *d, int cabe)
{
	int i, k = 0;

	d[0] = 0;
	for (i = 1; i < argc_ && k < cabe; i++)
		k += snprintf(d + k, (size_t)(cabe - k), strchr(argv_[i], ' ') ? "%s\"%s\"" : "%s%s", i > 1 ? " " : "", argv_[i]);
	return k;
}
int so_al_portapapeles(const char *t, u32 n) { (void)t; (void)n; return 0; }
void so_puntero_zona(int x, int y, int an, int al, int forma) { (void)x; (void)y; (void)an; (void)al; (void)forma; }     /* (PUNTEROS) */
int so_bloq_mayus(void) { return 0; }
char *so_del_portapapeles(u32 *n) { *n = 0; return NULL; }

/* ---- la ventana: nada ---- */
int ui_abre(const char *t, int an, int al) { (void)t, (void)an, (void)al; return -1; }
int ui_abre_aviso(int an, int al) { (void)an, (void)al; return -1; }
void ui_cierra(void) {}
void ui_titulo(const char *t) { (void)t; }
void ui_pantalla(int *an, int *al) { *an = 1024; *al = 570; }
void ui_maximiza(void) {}
int ui_soltado(char *ruta, int cabe) { (void)cabe; ruta[0] = 0; return 0; }
int ui_suceso(Suceso *s, u32 espera_ms) { (void)s; if (espera_ms) usleep(espera_ms * 1000); return 0; }
int ui_espera(Suceso *s, u32 espera_ms) { return ui_suceso(s, espera_ms ? espera_ms : 1000); }
void ui_vuelca(void) {}
void ui_callado(int si) { (void)si; }
void ui_ensucia(int y, int al) { (void)y, (void)al; }
void ui_cuenta_raton(u32 *m, u32 *r, u32 *v) { *m = *r = *v = 0; }
void ui_rect(int x, int y, int an, int al, u32 c) { (void)x, (void)y, (void)an, (void)al, (void)c; }
void ui_degradado(int x, int y, int an, int al, u32 a, u32 b) { (void)x, (void)y, (void)an, (void)al, (void)a, (void)b; }
void ui_redondo(int x, int y, int an, int al, int r, u32 a, u32 b) { (void)x, (void)y, (void)an, (void)al, (void)r, (void)a, (void)b; }
void ui_marco(int x, int y, int an, int al, u32 c) { (void)x, (void)y, (void)an, (void)al, (void)c; }
void ui_linea(int x1, int y1, int x2, int y2, u32 c) { (void)x1, (void)y1, (void)x2, (void)y2, (void)c; }
void ui_mapa(int x, int y, int an, int al, const u32 *p) { (void)x, (void)y, (void)an, (void)al, (void)p; }
void ui_texto(int x, int y, const char *t, u32 n, int max, u32 c, int negrita) { (void)x, (void)y, (void)t, (void)n, (void)max, (void)c, (void)negrita; }
void ui_menu(int x, int y, const char *o, u32 g, u32 e) { (void)x, (void)y, (void)o, (void)g, (void)e; }

/* (arnes) lanzar un programa: solo se apunta */
int so_lanza_espera(const char *programa, const char *argumentos)
{
	fz_lanzados++;
	snprintf(fz_ultimo_lanzado, sizeof fz_ultimo_lanzado, "%s|%s", programa, argumentos ? argumentos : "");
	if (getenv("FZ_VER")) fprintf(stderr, "LANZA-ESPERA %s\n", fz_ultimo_lanzado);
	return 0;
}
int so_lanza(const char *programa, const char *argumentos)
{
	fz_lanzados++;
	snprintf(fz_ultimo_lanzado, sizeof fz_ultimo_lanzado, "%s|%s", programa, argumentos ? argumentos : "");
	if (getenv("FZ_VER")) fprintf(stderr, "LANZA %s\n", fz_ultimo_lanzado);
	return 0;
}
