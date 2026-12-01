/* logica64.c - Escudo de Hispa-64: la plataforma del motor (pl_* con POSIX
 * y musl) y lo común de ESCUDO y ESCUDOD (logica64.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "logica64.h"
#include "avisa.h"		/* [0.14] las notificaciones del escritorio (oficina/comun/avisa.c) */

/* ------------------------------------------------------------ la plataforma */
void *pl_reserva(u32 n) { return malloc(n ? n : 1); }
void *pl_rereserva(void *p, u32 n) { return realloc(p, n ? n : 1); }
void pl_libera(void *p) { free(p); }
int pl_abrir(const char *r) { return open(r, O_RDONLY | O_CLOEXEC); }
int pl_crear(const char *r) { return open(r, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600); }
int pl_leer(int h, void *d, u32 n)
{
	u32 k = 0;
	while (k < n) {
		ssize_t r = read(h, (char *)d + k, n - k);
		if (r < 0 && errno == EINTR)
			continue;
		if (r < 0)
			return k ? (int)k : -1;
		if (r == 0)
			break;
		k += (u32)r;
	}
	return (int)k;
}
int pl_escribir(int h, const void *d, u32 n)
{
	u32 k = 0;
	while (k < n) {
		ssize_t r = write(h, (const char *)d + k, n - k);
		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return k ? (int)k : -1;
		k += (u32)r;
	}
	return (int)k;
}
int pl_mover(int h, u32 p) { return lseek(h, p, SEEK_SET) < 0 ? -1 : 0; }
u32 pl_largo(int h)
{
	struct stat s;
	if (fstat(h, &s))
		return 0;
	return s.st_size > 0xFFFFFFFFll ? 0xFFFFFFFFu : (u32)s.st_size;
}
void pl_cerrar(int h) { close(h); }
u32 pl_ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (u32)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}
volatile int cortar;
int pl_cortar(void) { return cortar; }
int callado;
void pl_apunta(const char *f, ...)
{
	va_list va;
	if (!getenv("ESCUDO_TRAZA"))
		return;
	va_start(va, f);
	vfprintf(stderr, f, va);
	va_end(va);
	fputc('\n', stderr);
}

/* ------------------------------------------------------------ dónde */
char dir_firmas[RUTA], dir_estado[RUTA], casas[RUTA];

static int es_dir(const char *r)
{
	struct stat s;
	return !stat(r, &s) && S_ISDIR(s.st_mode);
}

static int existe(const char *r)
{
	struct stat s;
	return !stat(r, &s);
}

/* hace la carpeta y las de antes (0700) */
static void hace_carpetas(const char *r)
{
	char t[RUTA];
	size_t i;
	snprintf(t, sizeof t, "%s", r);
	for (i = 1; t[i]; i++)
		if (t[i] == '/') {
			t[i] = 0;
			mkdir(t, 0700);
			t[i] = '/';
		}
	mkdir(t, 0700);
}

static int escribible(const char *dir)
{
	return es_dir(dir) && !access(dir, W_OK);
}

void dir_firmas_escribir(char *d)
{
	const char *e = getenv("ESCUDO_FIRMAS");
	if (e && *e)
		snprintf(d, RUTA, "%s", e);
	else if (geteuid() == 0 && escribible("/sistema"))
		snprintf(d, RUTA, "/sistema/escudo/firmas");
	else if (geteuid() == 0 && es_dir("/casa/.hispa"))
		snprintf(d, RUTA, "/casa/.hispa/escudo/firmas");
	else
		snprintf(d, RUTA, "/tmp/escudo-firmas");
}

void escudo_prepara(void)
{
	const char *e = getenv("ESCUDO_FIRMAS"), *h = getenv("HOME");
	static const char *const sitios[] = { "/sistema/escudo/firmas", "/casa/.hispa/escudo/firmas", "/tmp/escudo-firmas" };
	u32 i;
	snprintf(casas, sizeof casas, "%s", getenv("ESCUDO_CASAS") && *getenv("ESCUDO_CASAS") ? getenv("ESCUDO_CASAS") : "/casa");
	if (e && *e)
		snprintf(dir_firmas, sizeof dir_firmas, "%s", e);
	else {
		snprintf(dir_firmas, sizeof dir_firmas, "%s", sitios[0]);
		for (i = 0; i < 3; i++)
			if (es_dir(sitios[i])) {
				snprintf(dir_firmas, sizeof dir_firmas, "%s", sitios[i]);
				break;
			}
	}
	e = getenv("ESCUDO_ESTADO");
	if (e && *e)
		snprintf(dir_estado, sizeof dir_estado, "%s", e);
	else if (geteuid() == 0 && es_dir("/casa/.hispa"))
		snprintf(dir_estado, sizeof dir_estado, "/casa/.hispa/escudo");
	else if (h && *h && strcmp(h, "/"))
		snprintf(dir_estado, sizeof dir_estado, "%s/.config/escudo", h);
	else
		snprintf(dir_estado, sizeof dir_estado, "/tmp/escudo-%u", (unsigned)geteuid());
	hace_carpetas(dir_estado);
}

static void en(char *d, const char *dir, const char *nombre)
{
	snprintf(d, RUTA, "%s/%s", dir, nombre);
}

static int lee_todo(const char *r, char *d, u32 cabe)
{
	int h = pl_abrir(r), n;
	if (h < 0)
		return -1;
	n = pl_leer(h, d, cabe);
	pl_cerrar(h);
	return n;
}

/* escribe entero por un .nue y rename (o todo o nada) */
static int escribe_todo(const char *r, const char *d, u32 n)
{
	char t[RUTA + 8];
	int h;
	snprintf(t, sizeof t, "%s.nue", r);
	h = pl_crear(t);
	if (h < 0)
		return -1;
	if (pl_escribir(h, d, n) != (int)n) {
		pl_cerrar(h);
		unlink(t);
		return -1;
	}
	pl_cerrar(h);
	if (rename(t, r)) {
		unlink(t);
		return -1;
	}
	return 0;
}

/* ------------------------------------------------------------ las opciones */
opciones op;

static int valor(const char *t, const char *clave, char *v, int cabe)
{
	size_t n = strlen(clave);
	const char *p = t;
	while (p && *p) {
		if (!strncmp(p, clave, n) && p[n] == '=') {
			int k = 0;
			p += n + 1;
			while (*p && *p != '\n' && *p != '\r' && k < cabe - 1)
				v[k++] = *p++;
			v[k] = 0;
			return 1;
		}
		p = strchr(p, '\n');
		if (p)
			p++;
	}
	return 0;
}

static int si_no(const char *t, const char *clave, int defecto)
{
	char v[16];
	if (!valor(t, clave, v, sizeof v))
		return defecto;
	return !strcmp(v, "si") || !strcmp(v, "sí") || !strcmp(v, "1");
}

void lee_opciones(void)
{
	char r[RUTA], t[2048], v[32];
	int n;
	en(r, dir_estado, "opciones.txt");
	n = lee_todo(r, t, sizeof t - 1);
	t[n > 0 ? n : 0] = 0;
	op.al_momento = si_no(t, "al_momento", 1);
	op.antes_ejecutar = si_no(t, "antes_ejecutar", 1);
	op.zip = si_no(t, "zip", 1);
	op.cuarentena_sola = si_no(t, "cuarentena_sola", 1);
	op.actualizar_solo = si_no(t, "actualizar_solo", 1);
	op.max_mb = valor(t, "max_mb", v, sizeof v) ? (u32)atoi(v) : 64;
	if (op.max_mb < 1 || op.max_mb > 1024)
		op.max_mb = 64;
	op.ultima_act = valor(t, "ultima_act", v, sizeof v) ? (u32)atoi(v) : 0;
	motor_zip = op.zip;
	motor_max_archivo = op.max_mb << 20;
}

int guarda_opciones(void)
{
	char r[RUTA], t[512];
	int n = snprintf(t, sizeof t,
			 "# Escudo de Hispa-64: las opciones (las escribe la ventana)\n"
			 "al_momento=%s\nantes_ejecutar=%s\nzip=%s\ncuarentena_sola=%s\nactualizar_solo=%s\nmax_mb=%u\nultima_act=%u\n",
			 op.al_momento ? "si" : "no", op.antes_ejecutar ? "si" : "no", op.zip ? "si" : "no",
			 op.cuarentena_sola ? "si" : "no", op.actualizar_solo ? "si" : "no", op.max_mb, op.ultima_act);
	en(r, dir_estado, "opciones.txt");
	return escribe_todo(r, t, (u32)n);
}

/* ------------------------------------------------------------ el registro */
static void fecha_texto(char *d, int cabe)
{
	time_t t = time(0);
	struct tm m;
	localtime_r(&t, &m);
	snprintf(d, cabe, "%04d-%02d-%02d %02d:%02d", m.tm_year + 1900, m.tm_mon + 1, m.tm_mday, m.tm_hour, m.tm_min);
}

u32 fecha_hoy(void)
{
	time_t t = time(0);
	struct tm m;
	localtime_r(&t, &m);
	return (u32)((m.tm_year + 1900) * 10000 + (m.tm_mon + 1) * 100 + m.tm_mday);
}

void apunta(const char *f, ...)
{
	char l[1400], r[RUTA], c[24];
	va_list va;
	int h, n;
	struct stat s;
	va_start(va, f);
	vsnprintf(l, sizeof l, f, va);
	va_end(va);
	fecha_texto(c, sizeof c);
	en(r, dir_estado, "registro.txt");
	/* (no más de 256 K: el de antes pasa a registro.ant) */
	if (!stat(r, &s) && s.st_size > 262144) {
		char a[RUTA];
		en(a, dir_estado, "registro.ant");
		rename(r, a);
	}
	h = open(r, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
	if (h >= 0) {
		char t[1500];
		n = snprintf(t, sizeof t, "%s %s\n", c, l);
		pl_escribir(h, t, (u32)(n < (int)sizeof t ? n : (int)sizeof t - 1));
		close(h);
	}
	if (getenv("ESCUDO_TRAZA") || (callado && !isatty(2)))
		fprintf(stderr, "escudo: %s\n", l);
}

int lee_registro(char *d, u32 cabe)
{
	char r[RUTA];
	int h, n;
	u32 l;
	en(r, dir_estado, "registro.txt");
	h = pl_abrir(r);
	if (h < 0) {
		d[0] = 0;
		return 0;
	}
	l = pl_largo(h);
	if (l > cabe - 1)
		pl_mover(h, l - (cabe - 1));
	n = pl_leer(h, d, cabe - 1);
	pl_cerrar(h);
	if (n < 0)
		n = 0;
	d[n] = 0;
	if (l > cabe - 1) {	/* desde la primera línea entera */
		char *p = strchr(d, '\n');
		if (p)
			memmove(d, p + 1, strlen(p + 1) + 1);
	}
	return (int)strlen(d);
}

/* el usuario de una ruta de una casa: «/casa/NOMBRE/...» (0 si no es de una) */
static int casa_de(const char *ruta, char *casa, int cabe)
{
	size_t n = strlen(casas);
	const char *p, *q;
	if (strncmp(ruta, casas, n) || ruta[n] != '/')
		return 0;
	p = ruta + n + 1;
	q = strchr(p, '/');
	if (!q || q == p || *p == '.')
		return 0;
	snprintf(casa, cabe, "%.*s", (int)(q - ruta), ruta);
	return 1;
}

/* [0.14] y en el escritorio: el globo del Escudo (el de todo el sistema,
 * oficina/comun/avisa.c; ESCUDOD es del sistema, uid 0: lo ve quien haya
 * entrado). Un clic, la página de la seguridad */
static void al_escritorio(const char *ruta, const char *firma, const char *hecho)
{
	avisa_dato d;
	char tit[120], tex[400];
	const char *nom = strrchr(ruta, '/');

	nom = nom ? nom + 1 : ruta;
	memset(&d, 0, sizeof d);
	d.programa = "Escudo";
	d.icono = AV_ESCUDO;
	if (!strcmp(hecho, "en cuarentena")) {
		snprintf(tit, sizeof tit, "Peligro quitado: «%s», a la cuarentena", nom);
		snprintf(tex, sizeof tex, "Lleva %s. Está apartado y no se puede abrir; desde Seguridad se puede borrar o devolver.",
			 firma[0] ? firma : "algo peligroso");
		d.fijo = 1;
	} else if (!strcmp(hecho, "no se ha podido quitar")) {
		d.icono = AV_ERROR;
		snprintf(tit, sizeof tit, "Peligro en «%s»: no se ha podido apartar", nom);
		snprintf(tex, sizeof tex, "Lleva %s (%s). No lo abra; mírelo en Seguridad.", firma[0] ? firma : "algo peligroso", ruta);
		d.fijo = 1;
	} else {
		snprintf(tit, sizeof tit, "Escudo: %s", hecho);
		snprintf(tex, sizeof tex, "%s", ruta);
	}
	d.titulo = tit;
	d.texto = tex;
	d.orden[2] = "/SEGURIDAD=--ventana";
	avisa_envia(&d, 0);
}

void escudo_avisa(const char *ruta, const char *firma, const char *hecho)
{
	char l[RUTA * 2], c[24], r[RUTA], casa[RUTA];
	int h, n;
	al_escritorio(ruta, firma, hecho);
	fecha_texto(c, sizeof c);
	n = snprintf(l, sizeof l, "%s|%s|%s|%s\n", c, ruta, firma, hecho);
	if (n >= (int)sizeof l)
		n = sizeof l - 1;
	en(r, dir_estado, "avisos.txt");
	h = open(r, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
	if (h >= 0) {
		pl_escribir(h, l, (u32)n);
		close(h);
	}
	/* y en la casa del archivo, para que lo vea su dueño */
	if (casa_de(ruta, casa, sizeof casa)) {
		char d[RUTA];
		snprintf(d, sizeof d, "%s/.config/escudo", casa);
		if (strcmp(d, dir_estado)) {
			hace_carpetas(d);
			en(r, d, "avisos.txt");
			h = open(r, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
			if (h >= 0) {
				pl_escribir(h, l, (u32)n);
				close(h);
			}
		}
	}
}

/* ------------------------------------------------------------ las firmas */
info_firmas inf;
int firmas_cargadas;

static int compara_txt(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

int carga_firmas(void)
{
	static const char *const orden[3] = { "DIA.ESC", "MES.ESC", "BASE.ESC" };
	char r[RUTA];
	DIR *d;
	struct dirent *e;
	char *nombres[256];
	int nn = 0, k;
	u32 t0 = pl_ms();
	if (firmas_cargadas)
		return 0;
	memset(&inf, 0, sizeof inf);
	motor_inicia();
	lee_opciones();
	/* primero lo más nuevo (el día, el mes) y luego la base; después lo demás
	 * (los .ESC que haya, las firmas propias en texto de ClamAV, un .cvd) */
	for (k = 0; k < 3; k++) {
		en(r, dir_firmas, orden[k]);
		if (existe(r) && motor_carga_como(r, orden[k], &inf) < 0)
			apunta("firmas: %s", inf.error);
	}
	d = opendir(dir_firmas);
	while (d && (e = readdir(d)) && nn < 256) {
		const char *x = strrchr(e->d_name, '.');
		if (e->d_name[0] == '.' || !x)
			continue;
		if (!strcasecmp(e->d_name, "DIA.ESC") || !strcasecmp(e->d_name, "MES.ESC") || !strcasecmp(e->d_name, "BASE.ESC"))
			continue;
		if (strcasecmp(x, ".esc") && strcasecmp(x, ".hdb") && strcasecmp(x, ".hsb") && strcasecmp(x, ".mdb") &&
		    strcasecmp(x, ".msb") && strcasecmp(x, ".ndb") && strcasecmp(x, ".ldb") && strcasecmp(x, ".fp") &&
		    strcasecmp(x, ".sfp") && strcasecmp(x, ".ign2") && strcasecmp(x, ".cvd") && strcasecmp(x, ".cld"))
			continue;
		nombres[nn++] = strdup(e->d_name);
	}
	if (d)
		closedir(d);
	qsort(nombres, (size_t)nn, sizeof nombres[0], compara_txt);
	for (k = 0; k < nn; k++) {
		en(r, dir_firmas, nombres[k]);
		if (motor_carga_como(r, nombres[k], &inf) < 0)
			apunta("firmas: %s", inf.error);
		free(nombres[k]);
	}
	motor_prepara(&inf);
	firmas_cargadas = 1;
	pl_apunta("escudo: firmas cargadas en %u ms", pl_ms() - t0);
	return 0;
}

void suelta_firmas(void)
{
	if (firmas_cargadas)
		motor_suelta();
	firmas_cargadas = 0;
}

u32 total_firmas(void) { return inf.sumas + inf.cuerpo + inf.logicas; }

static u32 dias_desde_1970(u32 f)
{
	i32 y = (i32)(f / 10000), m = (i32)(f / 100 % 100), d = (i32)(f % 100), era, yoe, doy, doe;
	if (m <= 2)
		y--;
	era = y / 400;
	yoe = y - era * 400;
	doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
	doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return (u32)(era * 146097 + doe - 719468);
}

u32 dias_firmas(void)
{
	u32 h = fecha_hoy();
	if (!inf.fecha)
		return 0xFFFF;
	if (h < inf.fecha)
		return 0;
	return dias_desde_1970(h) - dias_desde_1970(inf.fecha);
}

/* 1.234.567 */
static void miles(char *d, int cabe, u32 v)
{
	char t[16];
	int n = snprintf(t, sizeof t, "%u", v), i, k = 0;
	for (i = 0; i < n && k < cabe - 1; i++) {
		if (i && (n - i) % 3 == 0 && k < cabe - 1)
			d[k++] = '.';
		d[k++] = t[i];
	}
	d[k] = 0;
}

void texto_estado(char *d, int cabe, int *nivel)
{
	u32 dias = dias_firmas(), total = total_firmas();
	char m[16];
	miles(m, sizeof m, total);
	if (!total) {
		snprintf(d, cabe, "Sin firmas de virus todavía: pulse «Actualizar firmas». (Solo reconoce el archivo de prueba EICAR.)");
		*nivel = 2;
	} else if (!inf.fecha) {
		snprintf(d, cabe, "Firmas sin fecha (propias o de prueba): %s. Las de ClamAV se traen con «Actualizar firmas».", m);
		*nivel = 1;
	} else if (dias > 7) {
		snprintf(d, cabe, "Firmas del %02u/%02u/%u: tienen %u días. Conviene actualizarlas. (%s firmas)", inf.fecha % 100,
			 inf.fecha / 100 % 100, inf.fecha / 10000, dias, m);
		*nivel = 1;
	} else {
		snprintf(d, cabe, "Firmas al día: del %02u/%02u/%u (%s firmas de ClamAV).", inf.fecha % 100, inf.fecha / 100 % 100,
			 inf.fecha / 10000, m);
		*nivel = 0;
	}
}

int versiones_firmas(char *d, int cabe)
{
	char r[RUTA], t[512];
	int n, i, k = 0;
	en(r, dir_firmas, "VERSIONES.TXT");
	n = lee_todo(r, t, sizeof t - 1);
	d[0] = 0;
	if (n <= 0)
		return 0;
	t[n] = 0;
	while (n > 0 && (t[n - 1] == '\n' || t[n - 1] == '\r'))
		t[--n] = 0;
	for (i = 0; i < n && k < cabe - 3; i++) {
		if (t[i] == '\r')
			continue;
		if (t[i] == '\n') {
			d[k++] = ',';
			d[k++] = ' ';
		} else
			d[k++] = t[i];
	}
	d[k] = 0;
	return 1;
}

/* ------------------------------------------------------------ revisar */
revision rev;
int lista_todo, poner_en_cuarentena;
void (*al_avanzar)(void);

static void avanza(void)
{
	if (al_avanzar)
		al_avanzar();
}

int se_salta(const char *ruta)
{
	char c[RUTA];
	size_t n;
	if (!strncmp(ruta, "/dev/", 5) || !strcmp(ruta, "/dev") || !strncmp(ruta, "/proc", 5) || !strncmp(ruta, "/sys/", 5))
		return 1;
	n = strlen(dir_firmas);
	if (!strncmp(ruta, dir_firmas, n) && (ruta[n] == '/' || !ruta[n]))
		return 1;
	if (strstr(ruta, "/.config/escudo/cuarentena"))
		return 1;
	snprintf(c, sizeof c, "%s/cuarentena", dir_estado);
	n = strlen(c);
	return !strncmp(ruta, c, n) && (ruta[n] == '/' || !ruta[n]);
}

static void nuevo_hallado(const char *ruta, const char *nombre, const char *dentro, int aviso)
{
	hallado *h;
	if (rev.n_hallados >= MAX_HALLADOS)
		return;
	h = &rev.h[rev.n_hallados++];
	memset(h, 0, sizeof *h);
	snprintf(h->ruta, RUTA, "%s", ruta);
	snprintf(h->nombre, sizeof h->nombre, "%s", nombre);
	snprintf(h->dentro, sizeof h->dentro, "%s", dentro);
	h->aviso = aviso;
}

static void revisa_uno(const char *ruta, u64 tam)
{
	resultado r;
	int x;
	snprintf(rev.actual, RUTA, "%s", ruta);
	avanza();
	x = motor_revisa_archivo(ruta, ruta, &r);
	if (x < 0) {
		rev.errores++;
		if (lista_todo && !callado)
			printf("%s: no se puede abrir\n", ruta);
		return;
	}
	rev.revisados++;
	rev.octetos += tam;
	rev.sin_mirar += (u32)r.sin_mirar;
	rev.cifrados += (u32)r.cifrados;
	if (r.cortado)
		rev.cortada = 1;
	if (r.hallado) {
		if (permitido(ruta)) {
			if (lista_todo && !callado)
				printf("%s: %s, pero permitido (devuelto de la cuarentena)\n", ruta, r.nombre);
			return;
		}
		nuevo_hallado(ruta, r.nombre, r.dentro, 0);
		apunta("encontrado: %s%s%s: %s", ruta, r.dentro[0] ? " > " : "", r.dentro, r.nombre);
		if (!callado)
			printf("[!] %s%s%s: %s ENCONTRADO\n", ruta, r.dentro[0] ? " > " : "", r.dentro, r.nombre);
		if (poner_en_cuarentena && !a_cuarentena(ruta, r.nombre)) {
			rev.h[rev.n_hallados - 1].hecho = 1;
			if (!callado)
				printf("    en cuarentena (se puede devolver: ESCUDO --restaura)\n");
		}
	} else if (lista_todo && !callado)
		printf("%s: limpio%s%s\n", ruta, r.cifrados ? " (con partes cifradas sin mirar)" : "",
		       r.sin_mirar ? " (con partes sin mirar)" : "");
}

static void recorre(const char *carpeta, int prof, int contar)
{
	DIR *d;
	struct dirent *e;
	char r[RUTA];
	if (prof > 32 || se_salta(carpeta) || rev.cortada)
		return;
	d = opendir(carpeta);
	if (!d) {
		if (!contar)
			rev.errores++;
		return;
	}
	while ((e = readdir(d))) {
		struct stat s;
		if (e->d_name[0] == '.' && (!e->d_name[1] || (e->d_name[1] == '.' && !e->d_name[2])))
			continue;
		if (strlen(carpeta) + strlen(e->d_name) + 2 >= RUTA)
			continue;
		snprintf(r, RUTA, "%s%s%s", carpeta, carpeta[strlen(carpeta) - 1] == '/' ? "" : "/", e->d_name);
		if (lstat(r, &s))
			continue;
		if (S_ISDIR(s.st_mode))
			recorre(r, prof + 1, contar);
		else if (!S_ISREG(s.st_mode))
			continue;
		else if (contar) {
			rev.contados++;
			rev.octetos_total += (u64)s.st_size;
			if ((rev.contados & 63) == 0)
				avanza();
		} else {
			/* AUTORUN.INF en la raíz de una memoria: en Hispa-64 no hace nada; en
			 * un Windows viejo podría lanzar un programa al meterla */
			if (prof == 0 && !strcasecmp(e->d_name, "AUTORUN.INF"))
				nuevo_hallado(r, "AUTORUN.INF", "", 1);
			revisa_uno(r, (u64)s.st_size);
		}
		if (pl_cortar()) {
			rev.cortada = 1;
			break;
		}
	}
	closedir(d);
}

void revisa_empieza(const char *raiz)
{
	memset(&rev, 0, sizeof rev);
	snprintf(rev.raiz, RUTA, "%s", raiz);
	rev.empezo_ms = pl_ms();
	cortar = 0;
	carga_firmas();
}

void revisa(const char *ruta)
{
	struct stat s;
	if (stat(ruta, &s)) {
		rev.errores++;
		if (!callado)
			printf("%s: no está\n", ruta);
		return;
	}
	if (S_ISDIR(s.st_mode)) {
		rev.contando = 1;
		recorre(ruta, 0, 1);
		rev.contando = 0;
		if (!rev.cortada)
			recorre(ruta, 0, 0);
	} else {
		rev.contados++;
		rev.octetos_total += (u64)s.st_size;
		revisa_uno(ruta, (u64)s.st_size);
	}
}

void revisa_acaba(void)
{
	rev.acabada = 1;
	rev.ms = pl_ms() - rev.empezo_ms;
	apunta("revisado %s: %u archivos (%llu K) en %u s; %u encontrados%s", rev.raiz, rev.revisados,
	       (unsigned long long)(rev.octetos / 1024), rev.ms / 1000, rev.n_hallados, rev.cortada ? " (cancelado)" : "");
}

int revisa_archivo(const char *ruta, char *nombre, int cabe)
{
	resultado r;
	carga_firmas();
	if (se_salta(ruta))
		return 0;
	if (motor_revisa_archivo(ruta, ruta, &r) < 0)
		return -1;
	if (!r.hallado)
		return 0;
	if (permitido(ruta))
		return 0;
	snprintf(nombre, cabe, "%s%s%s", r.nombre, r.dentro[0] ? " en " : "", r.dentro);
	return 1;
}

/* ------------------------------------------------------------ la cuarentena */
en_cuarentena cua[MAX_CUARENTENA];
u32 n_cua;

void cuarentena_de(const char *ruta, char *d)
{
	char casa[RUTA];
	const char *e = getenv("ESCUDO_CUARENTENA");
	if (e && *e)
		snprintf(d, RUTA, "%s", e);
	else if (casa_de(ruta, casa, sizeof casa))
		snprintf(d, RUTA, "%s/.config/escudo/cuarentena", casa);
	else
		snprintf(d, RUTA, "%s/cuarentena", dir_estado);
}

static void lee_una(const char *dir)
{
	static char t[200 * 1024];
	char r[RUTA], *p, *q;
	int n;
	u32 i;
	for (i = 0; i < n_cua; i++)	/* (ya leída) */
		if (!strcmp(cua[i].dir, dir))
			return;
	en(r, dir, "INDICE.TXT");
	n = lee_todo(r, t, sizeof t - 1);
	if (n <= 0)
		return;
	t[n] = 0;
	for (p = t; *p && n_cua < MAX_CUARENTENA; p = q) {
		char *campo[5];
		int k = 0;
		q = p;
		while (*q && *q != '\n')
			q++;
		if (*q)
			*q++ = 0;
		campo[k++] = p;
		while (k < 5 && (p = strchr(p, '|'))) {
			*p++ = 0;
			campo[k++] = p;
		}
		if (k < 5)
			continue;
		snprintf(cua[n_cua].archivo, sizeof cua[0].archivo, "%s", campo[0]);
		snprintf(cua[n_cua].dir, RUTA, "%s", dir);
		snprintf(cua[n_cua].ruta, RUTA, "%s", campo[1]);
		snprintf(cua[n_cua].nombre, sizeof cua[0].nombre, "%s", campo[2]);
		snprintf(cua[n_cua].cuando, sizeof cua[0].cuando, "%s", campo[3]);
		cua[n_cua].tam = strtoull(campo[4], 0, 10);
		n_cua++;
	}
}

void lee_cuarentena(void)
{
	char d[RUTA];
	const char *e = getenv("ESCUDO_CUARENTENA"), *h = getenv("HOME");
	n_cua = 0;
	if (e && *e) {
		lee_una(e);
		return;
	}
	if (h && *h && strcmp(h, "/") && strcmp(h, casas)) {
		snprintf(d, sizeof d, "%s/.config/escudo/cuarentena", h);
		lee_una(d);
	}
	snprintf(d, sizeof d, "%s/cuarentena", dir_estado);
	lee_una(d);
	if (geteuid() == 0) {
		DIR *c = opendir(casas);
		struct dirent *x;
		while (c && (x = readdir(c))) {
			if (x->d_name[0] == '.')
				continue;
			snprintf(d, sizeof d, "%s/%s/.config/escudo/cuarentena", casas, x->d_name);
			if (es_dir(d))
				lee_una(d);
		}
		if (c)
			closedir(c);
	}
}

static int escribe_indice(const char *dir)
{
	char r[RUTA], l[RUTA * 2 + 200], *t = 0;
	u32 i, n = 0;
	int k;
	for (i = 0; i < n_cua; i++) {
		if (strcmp(cua[i].dir, dir))
			continue;
		k = snprintf(l, sizeof l, "%s|%s|%s|%s|%llu\n", cua[i].archivo, cua[i].ruta, cua[i].nombre, cua[i].cuando,
			     (unsigned long long)cua[i].tam);
		t = realloc(t, n + (u32)k + 1);
		memcpy(t + n, l, (size_t)k);
		n += (u32)k;
	}
	en(r, dir, "INDICE.TXT");
	k = escribe_todo(r, t ? t : "", n);
	free(t);
	return k;
}

/* copia cambiando los octetos (XOR 0xA5): para entrar y para salir */
static int copia_xor(const char *de, const char *a)
{
	static u8 b[65536];
	int h = pl_abrir(de), g, n, bien = 1;
	if (h < 0)
		return -1;
	g = pl_crear(a);
	if (g < 0) {
		pl_cerrar(h);
		return -1;
	}
	while ((n = pl_leer(h, b, sizeof b)) > 0) {
		int i;
		for (i = 0; i < n; i++)
			b[i] ^= 0xA5;
		if (pl_escribir(g, b, (u32)n) != n) {
			bien = 0;
			break;
		}
	}
	if (n < 0)
		bien = 0;
	pl_cerrar(h);
	if (fsync(g) && errno != EINVAL && errno != ENOSYS)
		bien = 0;
	pl_cerrar(g);
	if (!bien)
		unlink(a);
	return bien ? 0 : -1;
}

int a_cuarentena(const char *ruta, const char *nombre)
{
	char dir[RUTA], a[RUTA], cual[16], c[24];
	u32 i, mayor = 0;
	struct stat s;
	en_cuarentena *q;
	cuarentena_de(ruta, dir);
	hace_carpetas(dir);
	lee_cuarentena();
	lee_una(dir);
	if (n_cua >= MAX_CUARENTENA) {
		apunta("la cuarentena está llena: %s se queda donde está", ruta);
		return -1;
	}
	for (i = 0; i < n_cua; i++)
		if (!strcmp(cua[i].dir, dir)) {
			u32 k = (u32)atoi(cua[i].archivo + 1);
			if (k > mayor)
				mayor = k;
		}
	/* (y los que haya sin índice: no pisar nunca uno) */
	do {
		snprintf(cual, sizeof cual, "Q%07u.CUA", ++mayor);
		en(a, dir, cual);
	} while (existe(a));
	if (stat(ruta, &s))
		return -1;
	if (copia_xor(ruta, a)) {
		apunta("no se puede poner en cuarentena %s (¿no queda sitio?)", ruta);
		return -1;
	}
	if (unlink(ruta)) {
		unlink(a);
		apunta("no se puede quitar %s de su sitio: %s", ruta, strerror(errno));
		return -1;
	}
	q = &cua[n_cua++];
	snprintf(q->archivo, sizeof q->archivo, "%s", cual);
	snprintf(q->dir, RUTA, "%s", dir);
	snprintf(q->ruta, RUTA, "%s", ruta);
	snprintf(q->nombre, sizeof q->nombre, "%s", nombre);
	for (i = 0; q->nombre[i]; i++)
		if (q->nombre[i] == '|' || q->nombre[i] == '\n')
			q->nombre[i] = ' ';
	fecha_texto(c, sizeof c);
	snprintf(q->cuando, sizeof q->cuando, "%s", c);
	q->tam = (u64)s.st_size;
	escribe_indice(dir);
	apunta("en cuarentena: %s (%s) -> %s/%s", ruta, nombre, dir, cual);
	return 0;
}

int restaura(u32 i, char *donde)
{
	char a[RUTA], destino[RUTA], dir[RUTA];
	u32 k;
	if (i >= n_cua)
		return -1;
	snprintf(dir, sizeof dir, "%s", cua[i].dir);
	en(a, dir, cua[i].archivo);
	snprintf(destino, RUTA, "%s", cua[i].ruta);
	/* si ya hay otro con ese nombre: «nombre (devuelto 2).ext» */
	for (k = 2; existe(destino) && k < 100; k++) {
		const char *b = strrchr(cua[i].ruta, '/'), *p = strrchr(cua[i].ruta, '.');
		if (!p || (b && p < b))
			snprintf(destino, RUTA, "%s (devuelto %u)", cua[i].ruta, k);
		else
			snprintf(destino, RUTA, "%.*s (devuelto %u)%s", (int)(p - cua[i].ruta), cua[i].ruta, k, p);
	}
	{	/* la carpeta de antes, si ya no está */
		char c[RUTA], *b;
		snprintf(c, sizeof c, "%s", destino);
		b = strrchr(c, '/');
		if (b && b != c) {
			*b = 0;
			hace_carpetas(c);
		}
	}
	if (copia_xor(a, destino)) {
		apunta("no se puede devolver %s a %s", cua[i].archivo, destino);
		return -1;
	}
	permite(destino);
	unlink(a);
	apunta("devuelto de la cuarentena: %s (%s); queda permitido", destino, cua[i].nombre);
	if (donde)
		snprintf(donde, RUTA, "%s", destino);
	for (k = i; k + 1 < n_cua; k++)
		cua[k] = cua[k + 1];
	n_cua--;
	escribe_indice(dir);
	return 0;
}

int borra_de_cuarentena(u32 i)
{
	char a[RUTA], dir[RUTA];
	u32 k;
	if (i >= n_cua)
		return -1;
	snprintf(dir, sizeof dir, "%s", cua[i].dir);
	en(a, dir, cua[i].archivo);
	if (unlink(a) && errno != ENOENT)
		return -1;
	apunta("borrado de la cuarentena: %s (%s, de %s)", cua[i].archivo, cua[i].nombre, cua[i].ruta);
	for (k = i; k + 1 < n_cua; k++)
		cua[k] = cua[k + 1];
	n_cua--;
	escribe_indice(dir);
	return 0;
}

/* ------------------------------------------------------------ lo permitido
 * permitidos.txt (de la casa del archivo, o del sistema): un SHA-256 por línea */
static int suma_archivo(const char *ruta, char hex[65])
{
	static u8 b[65536];
	sha256_ctx c;
	u8 s[32];
	int h = pl_abrir(ruta), n, i;
	if (h < 0)
		return -1;
	sha256_inicia(&c);
	while ((n = pl_leer(h, b, sizeof b)) > 0)
		sha256_suma(&c, b, (u32)n);
	pl_cerrar(h);
	sha256_acaba(&c, s);
	for (i = 0; i < 32; i++)
		snprintf(hex + 2 * i, 3, "%02x", s[i]);
	return 0;
}

static void lista_permitidos(const char *ruta, char *r)
{
	char casa[RUTA];
	if (casa_de(ruta, casa, sizeof casa))
		snprintf(r, RUTA, "%s/.config/escudo/permitidos.txt", casa);
	else
		snprintf(r, RUTA, "%s/permitidos.txt", dir_estado);
}

int permitido(const char *ruta)
{
	char r[RUTA], hex[65];
	static char t[64 * 1024];
	int n;
	lista_permitidos(ruta, r);
	n = lee_todo(r, t, sizeof t - 1);
	if (n <= 0 || suma_archivo(ruta, hex))
		return 0;
	t[n] = 0;
	return strstr(t, hex) != 0;
}

void permite(const char *ruta)
{
	char r[RUTA], hex[66], dir[RUTA], *b;
	int h;
	if (suma_archivo(ruta, hex))
		return;
	lista_permitidos(ruta, r);
	snprintf(dir, sizeof dir, "%s", r);
	b = strrchr(dir, '/');
	if (b) {
		*b = 0;
		hace_carpetas(dir);
	}
	h = open(r, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
	if (h < 0)
		return;
	hex[64] = '\n';
	pl_escribir(h, hex, 65);
	close(h);
}
