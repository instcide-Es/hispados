/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/equipo/ops.c - Hispa-64, ARCHIVOS: lo que se hace con
 * los archivos (ops.h). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include "ops.h"
#include "piezas.h"
#include "texto.h"
#include "imagen.h"

#ifndef FS_IOC_GETFSLABEL
#define FS_IOC_GETFSLABEL 0x81009431
#endif

/* ---- las clases de archivo ---- */
static const struct {
	const char *ext;
	int k;
	const char *nombre;
} EXTS[] = {
	{ "txt", K_TEXTO, "Texto" }, { "md", K_TEXTO, "Texto (Markdown)" }, { "log", K_TEXTO, "Registro" },
	{ "ini", K_TEXTO, "Configuración" }, { "cfg", K_TEXTO, "Configuración" }, { "conf", K_TEXTO, "Configuración" },
	{ "csv", K_HOJA, "Tabla CSV" }, { "nfo", K_TEXTO, "Texto" },
	{ "plu", K_DOCUMENTO, "Documento de Pluma" }, { "odt", K_DOCUMENTO, "Documento ODT" },
	{ "docx", K_DOCUMENTO, "Documento de Word" }, { "doc", K_DOCUMENTO, "Documento de Word antiguo" },
	{ "rtf", K_DOCUMENTO, "Documento RTF" },
	{ "hoj", K_HOJA, "Hoja de Cuentas" }, { "ods", K_HOJA, "Hoja ODS" }, { "xlsx", K_HOJA, "Hoja de Excel" },
	{ "xls", K_HOJA, "Hoja de Excel antigua" },
	/* (RETRO) los de las oficinas de la familia: los de hoy y los de las gamas de antes */
	{ "cta", K_HOJA, "Hoja de Cuentas de Hispa-8086" }, { "dif", K_HOJA, "Hoja DIF" },
	{ "hpre", K_DOCUMENTO, "Presentación de Hispa" }, { "odp", K_DOCUMENTO, "Presentación ODP" },
	{ "pptx", K_DOCUMENTO, "Presentación de PowerPoint" }, { "pre", K_DOCUMENTO, "Presentación de Hispa-386" },
	{ "hpub", K_DOCUMENTO, "Publicación de Hispa" }, { "pub", K_DOCUMENTO, "Publicación de Hispa-386" },
	{ "sqlite", K_DOCUMENTO, "Base de datos" }, { "bdd", K_DOCUMENTO, "Base de Datos de Hispa-386" },
	{ "fac", K_DOCUMENTO, "Libro de facturas" },
	{ "pdf", K_PDF, "Documento PDF" },
	{ "png", K_IMAGEN, "Imagen PNG" }, { "jpg", K_IMAGEN, "Imagen JPEG" }, { "jpeg", K_IMAGEN, "Imagen JPEG" },
	{ "gif", K_IMAGEN, "Imagen GIF" }, { "bmp", K_IMAGEN, "Imagen BMP" }, { "webp", K_IMAGEN, "Imagen WebP" },
	{ "svg", K_IMAGEN, "Imagen SVG" }, { "hpm", K_IMAGEN, "Imagen de Hispa" }, { "ico", K_IMAGEN, "Icono" },
	{ "wav", K_MUSICA, "Sonido WAV" }, { "mp3", K_MUSICA, "Música MP3" }, { "ogg", K_MUSICA, "Música OGG" },
	{ "flac", K_MUSICA, "Música FLAC" }, { "mid", K_MUSICA, "Música MIDI" },
	{ "mp4", K_VIDEO, "Vídeo MP4" }, { "mkv", K_VIDEO, "Vídeo MKV" }, { "avi", K_VIDEO, "Vídeo AVI" },
	{ "webm", K_VIDEO, "Vídeo WebM" },
	{ "zip", K_COMPRIMIDO, "Comprimido ZIP" }, { "7z", K_COMPRIMIDO, "Comprimido 7z" },
	{ "gz", K_COMPRIMIDO, "Comprimido gzip" }, { "xz", K_COMPRIMIDO, "Comprimido xz" },
	{ "tar", K_COMPRIMIDO, "Archivo tar" }, { "rar", K_COMPRIMIDO, "Comprimido RAR" },
	{ "bin", K_PROGRAMA, "Programa" }, { "exe", K_PROGRAMA, "Programa de Windows" }, { "com", K_PROGRAMA, "Programa de DOS" },
	{ "sh", K_CODIGO, "Guion de órdenes" }, { "bat", K_CODIGO, "Guion de órdenes" },
	{ "html", K_WEB, "Página web" }, { "htm", K_WEB, "Página web" },
	{ "c", K_CODIGO, "Código C" }, { "h", K_CODIGO, "Cabecera C" }, { "cas", K_CODIGO, "Código Castel" },
	{ "py", K_CODIGO, "Código Python" }, { "js", K_CODIGO, "Código JavaScript" }, { "css", K_CODIGO, "Estilos CSS" },
	{ "json", K_CODIGO, "Datos JSON" }, { "xml", K_CODIGO, "Datos XML" }, { "cpp", K_CODIGO, "Código C++" },
	{ "lua", K_CODIGO, "Código Lua" }, { "bas", K_CODIGO, "Código BASIC" }, { "asm", K_CODIGO, "Ensamblador" },
	{ NULL, 0, NULL }
};

static void ext_min(const char *n, char *e)
{
	const char *p = strrchr(n, '.');
	int i;

	e[0] = 0;
	if (!p || p == n || strlen(p + 1) > 6)
		return;
	for (i = 0; p[1 + i]; i++)
		e[i] = (char)((p[1 + i] >= 'A' && p[1 + i] <= 'Z') ? p[1 + i] + 32 : p[1 + i]);
	e[i] = 0;
}

int op_clase(const char *nombre, int carpeta)
{
	char e[8];
	int i;

	if (carpeta)
		return K_CARPETA;
	ext_min(nombre, e);
	for (i = 0; EXTS[i].ext; i++)
		if (!strcmp(EXTS[i].ext, e))
			return EXTS[i].k;
	/* (los programas de la unidad de Hispa-64: en mayúsculas, sin punto) */
	return K_ARCHIVO;
}

const char *op_clase_nombre(int k, const char *nombre)
{
	static char t[64];
	char e[8];
	int i;

	if (k == K_CARPETA)
		return "Carpeta";
	ext_min(nombre ? nombre : "", e);
	for (i = 0; EXTS[i].ext; i++)
		if (!strcmp(EXTS[i].ext, e))
			return EXTS[i].nombre;
	if (e[0]) {
		for (i = 0; e[i]; i++)
			e[i] = (char)(e[i] >= 'a' && e[i] <= 'z' ? e[i] - 32 : e[i]);
		fmt(t, sizeof t, "Archivo %s", e);
		return t;
	}
	return "Archivo";
}

int op_icono_clase(int k)
{
	static const int ic[K_N] = { PI_CARPETA, PI_ARCHIVO, PI_TEXTO, PI_DOCUMENTO, PI_HOJA, PI_PDF, PI_IMAGEN, PI_MUSICA,
		PI_VIDEO, PI_COMPRIMIDO, PI_PROGRAMA, PI_WEB, PI_CODIGO };

	return k >= 0 && k < K_N ? ic[k] : PI_ARCHIVO;
}

/* ---- las listas ---- */
static void entrada_suelta(entrada *e)
{
	free(e->nombre);
	free(e->ruta);
	free(e->origen);
	free(e->info);
	free(e->mini);
	memset(e, 0, sizeof *e);
}

void ls_vacia(lista *l)
{
	int i;

	for (i = 0; i < l->n; i++)
		entrada_suelta(&l->e[i]);
	free(l->e);
	memset(l, 0, sizeof *l);
}

entrada *ls_nueva(lista *l)
{
	if (l->n >= l->cabe) {
		int c = l->cabe ? l->cabe * 2 : 64;
		entrada *n = realloc(l->e, sizeof(entrada) * (size_t)c);

		if (!n)
			return NULL;
		l->e = n;
		l->cabe = c;
	}
	memset(&l->e[l->n], 0, sizeof(entrada));
	return &l->e[l->n++];
}

void op_une(const char *a, const char *b, char *d)
{
	size_t n = strlen(a);

	if (n && a[n - 1] == '/')
		snprintf(d, RUTA, "%s%s", a, b);
	else
		snprintf(d, RUTA, "%s/%s", a, b);
}

void op_ruta_de(const char *carpeta, const entrada *e, char *d)
{
	if (e->ruta)
		snprintf(d, RUTA, "%s", e->ruta);
	else
		op_une(carpeta, e->nombre, d);
}

int op_arriba(const char *r, char *d)
{
	char *p;

	snprintf(d, RUTA, "%s", r);
	p = strrchr(d, '/');
	if (!p || (p == d && !d[1]))
		return 0;
	if (p == d)
		d[1] = 0;
	else
		*p = 0;
	return 1;
}

int op_lee_carpeta(const char *ruta, lista *l)
{
	DIR *d = opendir(ruta);
	struct dirent *de;

	ls_vacia(l);
	if (!d)
		return errno ? errno : EIO;
	while ((de = readdir(d))) {
		char r[RUTA];
		struct stat st;
		entrada *e;

		if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
			continue;
		op_une(ruta, de->d_name, r);
		e = ls_nueva(l);
		if (!e)
			break;
		e->nombre = strdup(de->d_name);
		if (!stat(r, &st)) {
			e->carpeta = S_ISDIR(st.st_mode);
			e->tam = e->carpeta ? 0 : (u64)st.st_size;
			e->mtime = st.st_mtime;
			e->modo = st.st_mode;
		} else
			e->carpeta = de->d_type == DT_DIR;
		e->oculto = de->d_name[0] == '.';
		e->clase = (u8)op_clase(de->d_name, e->carpeta);
	}
	closedir(d);
	return 0;
}

/* lo de comparar: en minúsculas y sin tildes, letra a letra */
static u32 normal(u32 c)
{
	return minuscula(sin_tilde(c));
}

int op_contiene(const char *nombre, const char *b)
{
	u32 hay[512], que[256], n = 0, m = 0, i, c;
	const u8 *s = (const u8 *)nombre;

	while (*s && n < 512) {
		s += utf8_lee(s, 8, &c);
		hay[n++] = normal(c);
	}
	s = (const u8 *)b;
	while (*s && m < 256) {
		s += utf8_lee(s, 8, &c);
		que[m++] = normal(c);
	}
	if (!m)
		return 1;
	for (i = 0; i + m <= n; i++) {
		u32 j;

		for (j = 0; j < m && hay[i + j] == que[j]; j++)
			;
		if (j == m)
			return 1;
	}
	return 0;
}

/* el orden «natural»: «foto 2» antes que «foto 10», sin mirar mayúsculas ni tildes */
static int compara_nombres(const char *a, const char *b)
{
	const u8 *p = (const u8 *)a, *q = (const u8 *)b;

	while (*p && *q) {
		if (*p >= '0' && *p <= '9' && *q >= '0' && *q <= '9') {
			const u8 *p0 = p, *q0 = q;
			size_t lp, lq;

			while (*p0 == '0' && p0[1] >= '0' && p0[1] <= '9')
				p0++;
			while (*q0 == '0' && q0[1] >= '0' && q0[1] <= '9')
				q0++;
			p = p0;
			q = q0;
			while (*p >= '0' && *p <= '9')
				p++;
			while (*q >= '0' && *q <= '9')
				q++;
			lp = (size_t)(p - p0);
			lq = (size_t)(q - q0);
			if (lp != lq)
				return lp < lq ? -1 : 1;
			{
				int r = memcmp(p0, q0, lp);

				if (r)
					return r;
			}
		} else {
			u32 c, d;

			p += utf8_lee(p, 8, &c);
			q += utf8_lee(q, 8, &d);
			c = normal(c);
			d = normal(d);
			if (c != d)
				return c < d ? -1 : 1;
		}
	}
	return *p ? 1 : *q ? -1 : strcmp(a, b);
}

static const lista *ord_l;
static int ord_k, ord_desc;

static int ord_cmp(const void *x, const void *y)
{
	const entrada *a = &ord_l->e[*(const int *)x], *b = &ord_l->e[*(const int *)y];
	int r = 0;

	if (a->carpeta != b->carpeta)
		return a->carpeta ? -1 : 1;
	switch (ord_k) {
	case ORD_TAMANO:
		r = a->tam < b->tam ? -1 : a->tam > b->tam;
		break;
	case ORD_CLASE:
		r = strcmp(op_clase_nombre(a->clase, a->nombre), op_clase_nombre(b->clase, b->nombre));
		if (!r) {
			char ea[8], eb[8];

			ext_min(a->nombre, ea);
			ext_min(b->nombre, eb);
			r = strcmp(ea, eb);
		}
		break;
	case ORD_FECHA:
		r = a->mtime < b->mtime ? -1 : a->mtime > b->mtime;
		break;
	case ORD_ORIGEN:
		r = compara_nombres(a->origen ? a->origen : "", b->origen ? b->origen : "");
		break;
	case ORD_BORRADO:
		r = a->borrado < b->borrado ? -1 : a->borrado > b->borrado;
		break;
	}
	if (!r)
		r = compara_nombres(a->nombre, b->nombre);
	return ord_desc ? -r : r;
}

void op_ordena(const lista *l, int *v, int n, int orden, int desc)
{
	ord_l = l;
	ord_k = orden;
	ord_desc = desc;
	qsort(v, (size_t)n, sizeof(int), ord_cmp);
}

static int existe(const char *r)
{
	struct stat st;

	return lstat(r, &st) == 0;
}

void op_nombre_libre(const char *carpeta, const char *nombre, char *d, const char *pegote)
{
	char base[300], ext[64], r[RUTA];
	const char *p = strrchr(nombre, '.');
	int k;

	snprintf(base, sizeof base, "%s", nombre);
	ext[0] = 0;
	if (p && p != nombre && strlen(p) < sizeof ext) {
		snprintf(ext, sizeof ext, "%s", p);
		base[p - nombre] = 0;
	}
	op_une(carpeta, nombre, r);
	if (!existe(r)) {
		snprintf(d, 300, "%s", nombre);
		return;
	}
	for (k = 1; k < 10000; k++) {
		if (pegote && k == 1)
			snprintf(d, 300, "%s %s%s", base, pegote, ext);
		else if (pegote)
			snprintf(d, 300, "%s %s %d%s", base, pegote, k, ext);
		else
			snprintf(d, 300, "%s (%d)%s", base, k + 1, ext);
		op_une(carpeta, d, r);
		if (!existe(r))
			return;
	}
}

int op_nombre_vale(const char *n, const char **por_que)
{
	const char *malas = "/\\:*?\"<>|";

	if (!n[0] || !strcmp(n, ".") || !strcmp(n, "..")) {
		*por_que = "Escriba un nombre.";
		return 0;
	}
	if (strlen(n) > 255) {
		*por_que = "El nombre es demasiado largo (255 letras como mucho).";
		return 0;
	}
	for (; *n; n++)
		if (strchr(malas, *n) || (u8)*n < 32) {
			*por_que = "Un nombre no puede llevar / \\ : * ? \" < > |";
			return 0;
		}
	return 1;
}

const char *op_error(int e)
{
	switch (e) {
	case ENOENT: return "ya no está (se ha movido o borrado)";
	case EACCES:
	case EPERM: return "no tiene permiso";
	/* (la prueba de la cámara en el ASUS GL553VD: «el disco es de solo leer» no decía qué hacer) */
	case EROFS: return "ese disco es de solo leer: en él no se puede guardar ni borrar nada. Elija otro sitio, como Mi carpeta";
	case ENOSPC: return "no queda sitio en el disco";
	case EEXIST: return "ya hay uno con ese nombre";
	case ENOTEMPTY: return "la carpeta no está vacía";
	case EBUSY: return "está en uso: hay algo abierto dentro";
	case EIO: return "el disco no responde (¿se ha quitado la memoria?)";
	case ENAMETOOLONG: return "el nombre o la ruta son demasiado largos";
	case EINVAL: return "el nombre no vale en este disco";
	case ENOTDIR: return "no es una carpeta";
	case EISDIR: return "es una carpeta";
	case ENOMEM: return "no queda memoria";
	case ENODEV:
	case ENXIO: return "el aparato no está";
	case EXDEV: return "es otro disco";
	default: return strerror(e);
	}
}

/* ---- los trabajos ---- */
static char **copia_rutas(char **r, int n)
{
	char **d = calloc((size_t)n + 1, sizeof(char *));
	int i;

	if (!d)
		return NULL;
	for (i = 0; i < n; i++)
		d[i] = strdup(r[i] ? r[i] : "");
	return d;
}

static void suelta_rutas(char **r, int n)
{
	int i;

	if (!r)
		return;
	for (i = 0; i < n; i++)
		free(r[i]);
	free(r);
}

static void apunta(trabajo *t, const char *de, const char *a)
{
	pthread_mutex_lock(&t->m);
	if (t->n_h >= t->cabe_h) {
		int c = t->cabe_h ? t->cabe_h * 2 : 16;
		char **x = realloc(t->h_de, sizeof(char *) * (size_t)c), **y;

		if (!x) {
			pthread_mutex_unlock(&t->m);
			return;
		}
		t->h_de = x;
		y = realloc(t->h_a, sizeof(char *) * (size_t)c);
		if (!y) {
			pthread_mutex_unlock(&t->m);
			return;
		}
		t->h_a = y;
		t->cabe_h = c;
	}
	t->h_de[t->n_h] = strdup(de);
	t->h_a[t->n_h] = strdup(a);
	t->n_h++;
	pthread_mutex_unlock(&t->m);
}

static void pon_actual(trabajo *t, const char *r)
{
	const char *n = strrchr(r, '/');

	pthread_mutex_lock(&t->m);
	snprintf(t->actual, sizeof t->actual, "%s", n ? n + 1 : r);
	pthread_mutex_unlock(&t->m);
}

static void falla(trabajo *t, const char *que, const char *r, int e)
{
	const char *n = strrchr(r, '/');

	pthread_mutex_lock(&t->m);
	if (!t->error[0])
		snprintf(t->error, sizeof t->error, "No se ha podido %s «%s»: %s.", que, n ? n + 1 : r, op_error(e));
	t->errores++;
	pthread_mutex_unlock(&t->m);
}

/* pregunta a la ventana y espera */
static int pregunta(trabajo *t, int clase, const char *nombre, const struct stat *nuevo, const struct stat *viejo)
{
	int r;

	if (clase == PREG_EXISTE && t->resp_todos)
		return t->resp_todos;
	pthread_mutex_lock(&t->m);
	snprintf(t->preg_nombre, sizeof t->preg_nombre, "%s", nombre);
	t->preg_tam_nuevo = nuevo ? (u64)nuevo->st_size : 0;
	t->preg_tam_viejo = viejo ? (u64)viejo->st_size : 0;
	t->preg_fecha_nuevo = nuevo ? nuevo->st_mtime : 0;
	t->preg_fecha_viejo = viejo ? viejo->st_mtime : 0;
	t->respuesta = RESP_NADA;
	t->pregunta = clase;
	while (t->respuesta == RESP_NADA && !t->cancela)
		pthread_cond_wait(&t->c, &t->m);
	r = t->cancela ? RESP_CANCELAR : t->respuesta;
	if (t->todos && r != RESP_CANCELAR)
		t->resp_todos = r;
	t->pregunta = PREG_NADA;
	pthread_mutex_unlock(&t->m);
	if (r == RESP_CANCELAR)
		t->cancela = 1;
	return r;
}

void tr_responde(trabajo *t, int r, int todos)
{
	pthread_mutex_lock(&t->m);
	t->todos = todos;
	t->respuesta = r;
	if (r == RESP_CANCELAR)
		t->cancela = 1;
	pthread_cond_broadcast(&t->c);
	pthread_mutex_unlock(&t->m);
}

/* contar lo que hay que hacer */
static void cuenta(trabajo *t, const char *r)
{
	struct stat st;

	if (t->cancela || lstat(r, &st))
		return;
	if (S_ISDIR(st.st_mode)) {
		DIR *d = opendir(r);
		struct dirent *de;

		t->arch_total++;
		if (!d)
			return;
		while ((de = readdir(d)) && !t->cancela) {
			char h[RUTA];

			if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
				continue;
			op_une(r, de->d_name, h);
			cuenta(t, h);
		}
		closedir(d);
	} else {
		t->arch_total++;
		t->total += (u64)st.st_size;
	}
}

/* ¿está a dentro de b (o es b)? */
static int dentro(const char *a, const char *b)
{
	size_t n = strlen(b);

	return !strncmp(a, b, n) && (a[n] == 0 || a[n] == '/' || (n == 1 && b[0] == '/'));
}

static void dirname_de(const char *r, char *d)
{
	if (!op_arriba(r, d))
		snprintf(d, RUTA, "/");
}

static int borra_todo(trabajo *t, const char *r)
{
	struct stat st;

	if (t && t->cancela)
		return ECANCELED;
	if (lstat(r, &st))
		return errno;
	if (S_ISDIR(st.st_mode)) {
		DIR *d = opendir(r);
		struct dirent *de;
		int e = 0;

		if (!d)
			return errno;
		while ((de = readdir(d))) {
			char h[RUTA];

			if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
				continue;
			op_une(r, de->d_name, h);
			if ((e = borra_todo(t, h)))
				break;
		}
		closedir(d);
		if (e)
			return e;
		if (t)
			pon_actual(t, r);
		if (rmdir(r))
			return errno;
	} else {
		if (t)
			pon_actual(t, r);
		if (unlink(r))
			return errno;
		if (t)
			t->hecho += (u64)st.st_size;
	}
	if (t)
		t->arch_hechos++;
	return 0;
}

/* copia un archivo de verdad (ya decidido a dónde) */
static int copia_datos(trabajo *t, const char *de, const char *a, const struct stat *st)
{
	char *buf = t->buf;
	int fi, fo, e = 0;
	ssize_t n;

	if (!buf)
		return ENOMEM;
	fi = open(de, O_RDONLY);
	if (fi < 0)
		return errno;
	fo = open(a, O_WRONLY | O_CREAT | O_EXCL, 0644);
	if (fo < 0) {
		e = errno;
		close(fi);
		return e;
	}
	while ((n = read(fi, buf, 256 * 1024)) > 0) {
		char *p = buf;

		while (n > 0) {
			ssize_t w = write(fo, p, (size_t)n);

			if (w <= 0) {
				e = w < 0 ? errno : ENOSPC;
				break;
			}
			p += w;
			n -= w;
			t->hecho += (u64)w;
		}
		if (e)
			break;
		if (t->cancela) {
			e = ECANCELED;
			break;
		}
	}
	if (n < 0 && !e)
		e = errno;
	close(fi);
	if (close(fo) && !e)
		e = errno;
	if (e)
		unlink(a);
	else {
		struct timespec ts[2];

		ts[0].tv_sec = st->st_atime;
		ts[0].tv_nsec = 0;
		ts[1].tv_sec = st->st_mtime;
		ts[1].tv_nsec = 0;
		utimensat(AT_FDCWD, a, ts, 0);	/* (si el disco no sabe, da igual) */
	}
	return e;
}

/* copia (o mueve) r dentro de la carpeta dst con el nombre n; 0 si bien, -1
 * si se ha saltado (y en mover, el original se queda) */
static int copia_r(trabajo *t, const char *r, const char *dst, const char *n, int mover, int arriba)
{
	struct stat st, st2;
	char a[RUTA], libre[300];
	int e;

	if (t->cancela)
		return ECANCELED;
	if (lstat(r, &st)) {
		falla(t, mover ? "mover" : "copiar", r, errno);
		return 0;
	}
	op_une(dst, n, a);
	pon_actual(t, r);
	if (S_ISDIR(st.st_mode)) {
		DIR *d;
		struct dirent *de;
		int saltado = 0;

		if (mkdir(a, 0755) && errno != EEXIST) {
			falla(t, "crear la carpeta", a, errno);
			return errno == ENOSPC || errno == EROFS || errno == EIO ? errno : 0;
		}
		if (arriba)
			apunta(t, r, a);
		d = opendir(r);
		if (!d) {
			falla(t, "leer la carpeta", r, errno);
			return 0;
		}
		while ((de = readdir(d))) {
			char h[RUTA];

			if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
				continue;
			/* [0.17, H17-3] segunda defensa (la primera, vfs_lista del
			 * núcleo): un nombre vacío o con «/» de un disco preparado
			 * («../../../x») escribiría fuera de la carpeta elegida */
			if (!de->d_name[0] || strchr(de->d_name, '/')) {
				falla(t, mover ? "mover" : "copiar", de->d_name, EINVAL);
				saltado = 1;
				continue;
			}
			op_une(r, de->d_name, h);
			e = copia_r(t, h, a, de->d_name, mover, 0);
			if (e > 0) {
				closedir(d);
				return e;
			}
			if (e < 0)
				saltado = 1;
		}
		closedir(d);
		t->arch_hechos++;
		if (mover && !saltado && !t->errores && rmdir(r))
			falla(t, "quitar la carpeta de antes", r, errno);
		return saltado ? -1 : 0;
	}
	if (!lstat(a, &st2)) {
		int resp = pregunta(t, PREG_EXISTE, n, &st, &st2);

		if (resp == RESP_CANCELAR)
			return ECANCELED;
		if (resp == RESP_SALTAR) {
			t->hecho += (u64)st.st_size;
			t->arch_hechos++;
			return -1;
		}
		if (resp == RESP_LOS_DOS) {
			op_nombre_libre(dst, n, libre, NULL);
			op_une(dst, libre, a);
		} else if (S_ISDIR(st2.st_mode)) {
			falla(t, "reemplazar", a, EISDIR);
			return 0;
		} else if (unlink(a)) {
			falla(t, "reemplazar", a, errno);
			return 0;
		}
	}
	e = copia_datos(t, r, a, &st);
	if (e == ECANCELED)
		return e;
	if (e) {
		falla(t, mover ? "mover" : "copiar", r, e);
		return e == ENOSPC || e == EROFS || e == EIO ? e : 0;
	}
	if (arriba)
		apunta(t, r, a);
	snprintf(t->ultimo, sizeof t->ultimo, "%s", a);
	t->arch_hechos++;
	if (mover && unlink(r))
		falla(t, "quitar el de antes", r, errno);
	return 0;
}

/* (mover) por el mismo disco: rename; EXDEV si es otro */
static int mueve_uno(trabajo *t, const char *r, const char *dst)
{
	const char *n = strrchr(r, '/');
	char a[RUTA], de_dir[RUTA], libre[300];
	struct stat st, st2;

	n = n ? n + 1 : r;
	dirname_de(r, de_dir);
	if (!strcmp(de_dir, dst))
		return 0;	/* (ya está ahí) */
	if (lstat(r, &st))
		return errno;
	op_une(dst, n, a);
	if (!lstat(a, &st2)) {
		int resp;

		if (S_ISDIR(st.st_mode) && S_ISDIR(st2.st_mode))
			return EXDEV;	/* (las dos carpetas se juntan: a mano) */
		resp = pregunta(t, PREG_EXISTE, n, &st, &st2);
		if (resp == RESP_CANCELAR)
			return ECANCELED;
		if (resp == RESP_SALTAR)
			return 0;
		if (resp == RESP_LOS_DOS) {
			op_nombre_libre(dst, n, libre, NULL);
			op_une(dst, libre, a);
		} else if (unlink(a))
			return errno;
	}
	if (rename(r, a))
		return errno;
	apunta(t, r, a);
	snprintf(t->ultimo, sizeof t->ultimo, "%s", a);
	return 0;
}

/* ---- la Papelera (freedesktop.org) ---- */
static int uid_(void)
{
	return (int)getuid();
}

static const char *casa(void)
{
	const char *h = getenv("HOME");

	return h && h[0] ? h : "/tmp";
}

static dev_t disp_de(const char *r)
{
	struct stat st;

	return stat(r, &st) ? (dev_t)-1 : st.st_dev;
}

/* la raíz del volumen de r (subiendo mientras no cambie el aparato) */
static void raiz_de(const char *r, char *d)
{
	char a[RUTA], b[RUTA];
	dev_t x = disp_de(r);
	const char *raiz = getenv("EQUIPO_RAIZ");

	snprintf(a, sizeof a, "%s", r);
	if (raiz && raiz[0] && dentro(r, raiz)) {
		/* (las pruebas: el «volumen» es la primera carpeta de EQUIPO_RAIZ) */
		size_t n = strlen(raiz);
		const char *p = r + n + (r[n] == '/');
		const char *q = strchr(p, '/');

		snprintf(d, RUTA, "%.*s", (int)(q ? (size_t)(q - r) : strlen(r)), r);
		return;
	}
	while (op_arriba(a, b) && disp_de(b) == x)
		snprintf(a, sizeof a, "%s", b);
	snprintf(d, RUTA, "%s", a);
}

static int haz_carpetas(const char *r)
{
	char a[RUTA], *p;

	snprintf(a, sizeof a, "%s", r);
	for (p = a + 1; *p; p++)
		if (*p == '/') {
			*p = 0;
			if (mkdir(a, 0700) && errno != EEXIST)
				return errno;
			*p = '/';
		}
	if (mkdir(a, 0700) && errno != EEXIST)
		return errno;
	return 0;
}

int pp_para(const char *ruta, char *d, int crea)
{
	char c[RUTA], v[RUTA];
	const char *h = casa();

	snprintf(c, sizeof c, "%s/.local/share/Trash", h);
	raiz_de(ruta, v);
	if (disp_de(ruta) == disp_de(h) && !getenv("EQUIPO_RAIZ")) {
		snprintf(d, RUTA, "%s", c);
	} else if (getenv("EQUIPO_RAIZ") && dentro(ruta, h)) {
		snprintf(d, RUTA, "%s", c);
	} else {
		if (!strcmp(v, "/"))
			return 0;	/* (la unidad del sistema: de solo leer) */
		snprintf(d, RUTA, "%s/.Trash-%d", v, uid_());
	}
	if (crea) {
		char f[RUTA];

		snprintf(f, sizeof f, "%s/files", d);
		if (haz_carpetas(f))
			return 0;
		snprintf(f, sizeof f, "%s/info", d);
		if (haz_carpetas(f))
			return 0;
	}
	return 1;
}

/* la ruta, con los %XX de una URL (lo que pide .trashinfo) */
static void a_url(const char *r, char *d, size_t cabe)
{
	size_t k = 0;

	for (; *r && k + 4 < cabe; r++) {
		u8 c = (u8)*r;

		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("/-_.~", c))
			d[k++] = (char)c;
		else
			k += (size_t)snprintf(d + k, cabe - k, "%%%02X", c);
	}
	d[k] = 0;
}

static void de_url(const char *r, char *d, size_t cabe)
{
	size_t k = 0;

	for (; *r && k + 1 < cabe; r++) {
		if (*r == '%' && r[1] && r[2]) {
			char h[3] = { r[1], r[2], 0 };

			d[k++] = (char)strtol(h, NULL, 16);
			r += 2;
		} else
			d[k++] = *r;
	}
	d[k] = 0;
}

static int a_papelera(trabajo *t, const char *r)
{
	char pp[RUTA], nombre[300], info[RUTA], dst[RUTA], url[3 * RUTA], fecha[32];
	const char *n = strrchr(r, '/');
	struct stat st;
	time_t ahora = time(NULL);
	struct tm tm;
	int fd, k;
	FILE *f;

	n = n ? n + 1 : r;
	if (lstat(r, &st))
		return errno;
	if (!pp_para(r, pp, 1))
		return EROFS;
	snprintf(nombre, sizeof nombre, "%s", n);
	for (k = 1; k < 10000; k++) {
		snprintf(info, sizeof info, "%s/info/%s.trashinfo", pp, nombre);
		fd = open(info, O_WRONLY | O_CREAT | O_EXCL, 0600);
		if (fd >= 0)
			break;
		if (errno != EEXIST)
			return errno;
		{
			char b[300];
			const char *p = strrchr(n, '.');

			if (p && p != n)
				snprintf(b, sizeof b, "%.*s.%d%s", (int)(p - n), n, k + 1, p);
			else
				snprintf(b, sizeof b, "%s.%d", n, k + 1);
			snprintf(nombre, sizeof nombre, "%s", b);
		}
	}
	if (fd < 0)
		return EEXIST;
	localtime_r(&ahora, &tm);
	strftime(fecha, sizeof fecha, "%Y-%m-%dT%H:%M:%S", &tm);
	a_url(r, url, sizeof url);
	f = fdopen(fd, "w");
	if (!f) {
		close(fd);
		unlink(info);
		return EIO;
	}
	fprintf(f, "[Trash Info]\nPath=%s\nDeletionDate=%s\n", url, fecha);
	if (fclose(f)) {
		unlink(info);
		return EIO;
	}
	snprintf(dst, sizeof dst, "%s/files/%s", pp, nombre);
	if (rename(r, dst)) {
		int e = errno;

		unlink(info);
		return e;
	}
	if (t) {
		apunta(t, r, dst);
		t->hecho += S_ISDIR(st.st_mode) ? 0 : (u64)st.st_size;
	}
	return 0;
}

static void *hilo_trabajo(void *x)
{
	trabajo *t = x;
	int i, e;

	t->buf = malloc(256 * 1024);
	t->fase = TF_CONTANDO;
	if (t->clase == TR_COPIAR || t->clase == TR_MOVER || t->clase == TR_BORRAR || t->clase == TR_VACIAR)
		for (i = 0; i < t->n && !t->cancela; i++)
			cuenta(t, t->de[i]);
	else
		t->arch_total = (u32)t->n;
	t->fase = TF_HACIENDO;
	for (i = 0; i < t->n && !t->cancela; i++) {
		const char *r = t->de[i];
		const char *n = strrchr(r, '/');

		n = n ? n + 1 : r;
		switch (t->clase) {
		case TR_COPIAR: {
			char de_dir[RUTA], libre[300];

			if (dentro(t->destino, r)) {
				falla(t, "copiar", r, EINVAL);
				snprintf(t->error, sizeof t->error, "No se puede copiar «%s» dentro de sí misma.", n);
				continue;
			}
			dirname_de(r, de_dir);
			if (!strcmp(de_dir, t->destino)) {
				/* (en la misma carpeta: «nombre (copia).ext») */
				op_nombre_libre(t->destino, n, libre, "(copia)");
				e = copia_r(t, r, t->destino, libre, 0, 1);
			} else
				e = copia_r(t, r, t->destino, n, 0, 1);
			if (e > 0)
				t->cancela = e == ECANCELED ? 1 : 2;
			break;
		}
		case TR_MOVER:
			if (dentro(t->destino, r)) {
				snprintf(t->error, sizeof t->error, "No se puede mover «%s» dentro de sí misma.", n);
				t->errores++;
				continue;
			}
			e = mueve_uno(t, r, t->destino);
			if (e == EXDEV) {
				e = copia_r(t, r, t->destino, n, 1, 1);
				if (e > 0)
					t->cancela = e == ECANCELED ? 1 : 2;
			} else if (e == ECANCELED)
				t->cancela = 1;
			else if (e)
				falla(t, "mover", r, e);
			else {
				struct stat st;

				t->arch_hechos++;
				if (!lstat(t->ultimo, &st) && !S_ISDIR(st.st_mode))
					t->hecho += (u64)st.st_size;
			}
			break;
		case TR_PAPELERA:
			pon_actual(t, r);
			e = a_papelera(t, r);
			if (e) {
				int resp = pregunta(t, PREG_SIN_PAPELERA, n, NULL, NULL);

				if (resp == RESP_BORRAR) {
					e = borra_todo(t, r);
					if (e && e != ECANCELED)
						falla(t, "borrar", r, e);
				} else if (resp == RESP_CANCELAR)
					t->cancela = 1;
			}
			t->arch_hechos++;
			break;
		case TR_BORRAR:
		case TR_VACIAR:
			e = borra_todo(t, r);
			if (e && e != ECANCELED && e != ENOENT)
				falla(t, "borrar", r, e);
			if (t->clase == TR_VACIAR && t->info && t->info[i])
				unlink(t->info[i]);
			break;
		case TR_RESTAURAR: {
			char dir[RUTA], a[RUTA], libre[300];
			struct stat st, st2;
			const char *on = strrchr(t->a[i], '/');

			pon_actual(t, t->a[i]);
			dirname_de(t->a[i], dir);
			haz_carpetas(dir);
			snprintf(a, sizeof a, "%s", t->a[i]);
			if (!lstat(a, &st2)) {
				int resp;

				lstat(r, &st);
				resp = pregunta(t, PREG_EXISTE, on ? on + 1 : a, &st, &st2);
				if (resp == RESP_CANCELAR) {
					t->cancela = 1;
					break;
				}
				if (resp == RESP_SALTAR)
					break;
				if (resp == RESP_LOS_DOS) {
					op_nombre_libre(dir, on ? on + 1 : a, libre, NULL);
					op_une(dir, libre, a);
				} else if (borra_todo(NULL, a)) {
					falla(t, "reemplazar", a, errno);
					break;
				}
			}
			if (rename(r, a)) {
				if (errno == EXDEV) {
					e = copia_r(t, r, dir, strrchr(a, '/') + 1, 1, 0);
					if (e > 0) {
						t->cancela = 1;
						break;
					}
				} else {
					falla(t, "restaurar", a, errno);
					break;
				}
			}
			apunta(t, r, a);
			snprintf(t->ultimo, sizeof t->ultimo, "%s", a);
			if (t->info && t->info[i])
				unlink(t->info[i]);
			t->arch_hechos++;
			break;
		}
		}
	}
	sync();
	free(t->buf);
	t->buf = NULL;
	pthread_mutex_lock(&t->m);
	t->fase = t->cancela == 1 ? TF_CANCELADO : (t->cancela == 2 || (t->errores && !t->n_h)) ? TF_ERROR : TF_HECHO;
	pthread_mutex_unlock(&t->m);
	return NULL;
}

static int lanza(pthread_t *h, void *(*f)(void *), void *x)
{
	pthread_attr_t a;
	int r;

	pthread_attr_init(&a);
	pthread_attr_setstacksize(&a, 2u << 20);
	r = pthread_create(h, &a, f, x);
	pthread_attr_destroy(&a);
	return r;
}

static trabajo *nuevo_trabajo(int clase, char **de, int n)
{
	trabajo *t = calloc(1, sizeof *t);

	if (!t)
		return NULL;
	t->clase = clase;
	t->n = n;
	t->de = copia_rutas(de, n);
	pthread_mutex_init(&t->m, NULL);
	pthread_cond_init(&t->c, NULL);
	return t;
}

trabajo *tr_empieza(int clase, char **de, int n, const char *destino)
{
	trabajo *t = nuevo_trabajo(clase, de, n);

	if (!t)
		return NULL;
	snprintf(t->destino, sizeof t->destino, "%s", destino ? destino : "");
	if (lanza(&t->hilo, hilo_trabajo, t)) {
		tr_suelta(t);
		return NULL;
	}
	return t;
}

trabajo *tr_restaura(char **de, char **info, char **a, int n)
{
	trabajo *t = nuevo_trabajo(TR_RESTAURAR, de, n);

	if (!t)
		return NULL;
	t->info = copia_rutas(info, n);
	t->a = copia_rutas(a, n);
	if (lanza(&t->hilo, hilo_trabajo, t)) {
		tr_suelta(t);
		return NULL;
	}
	return t;
}

int tr_acabado(trabajo *t)
{
	return t->fase >= TF_HECHO;
}

void tr_suelta(trabajo *t)
{
	if (!t)
		return;
	if (t->hilo)
		pthread_join(t->hilo, NULL);
	suelta_rutas(t->de, t->n);
	suelta_rutas(t->info, t->n);
	suelta_rutas(t->a, t->n);
	suelta_rutas(t->h_de, t->n_h);
	suelta_rutas(t->h_a, t->n_h);
	pthread_mutex_destroy(&t->m);
	pthread_cond_destroy(&t->c);
	free(t);
}

const char *tr_nombre(const trabajo *t)
{
	static const char *n[] = { "Copiando", "Moviendo", "A la Papelera", "Borrando", "Restaurando", "Vaciando la Papelera" };

	return t->clase >= 0 && t->clase <= TR_VACIAR ? n[t->clase] : "";
}

/* ---- leer la Papelera ---- */
static void lee_una(const char *pp, lista *l)
{
	char f[RUTA];
	DIR *d;
	struct dirent *de;

	snprintf(f, sizeof f, "%s/info", pp);
	d = opendir(f);
	if (!d)
		return;
	while ((de = readdir(d))) {
		char inf[RUTA], real[RUTA], lin[RUTA * 3], path[RUTA] = "", nom[300];
		size_t k = strlen(de->d_name);
		struct stat st;
		struct tm tm;
		FILE *fi;
		entrada *e;
		const char *p;

		if (k < 11 || strcmp(de->d_name + k - 10, ".trashinfo"))
			continue;
		snprintf(nom, sizeof nom, "%.*s", (int)(k - 10), de->d_name);
		snprintf(inf, sizeof inf, "%s/info/%s", pp, de->d_name);
		snprintf(real, sizeof real, "%s/files/%s", pp, nom);
		if (lstat(real, &st)) {
			unlink(inf);	/* (un .trashinfo sin su archivo: sobra) */
			continue;
		}
		e = ls_nueva(l);
		if (!e)
			break;
		memset(&tm, 0, sizeof tm);
		fi = fopen(inf, "r");
		if (fi) {
			while (fgets(lin, sizeof lin, fi)) {
				char *z = strchr(lin, '\n');

				if (z)
					*z = 0;
				if (!strncmp(lin, "Path=", 5))
					de_url(lin + 5, path, sizeof path);
				else if (!strncmp(lin, "DeletionDate=", 13)) {
					sscanf(lin + 13, "%d-%d-%dT%d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec);
					tm.tm_year -= 1900;
					tm.tm_mon -= 1;
					tm.tm_isdst = -1;
					e->borrado = mktime(&tm);
				}
			}
			fclose(fi);
		}
		if (path[0] && path[0] != '/') {	/* (relativa a la raíz del volumen) */
			char v[RUTA], b[RUTA];

			op_arriba(pp, v);
			op_une(v, path, b);
			snprintf(path, sizeof path, "%s", b);
		}
		p = strrchr(path, '/');
		e->nombre = strdup(p ? p + 1 : nom);
		e->origen = strdup(path[0] ? path : "?");
		e->ruta = strdup(real);
		e->info = strdup(inf);
		e->carpeta = S_ISDIR(st.st_mode);
		e->tam = e->carpeta ? 0 : (u64)st.st_size;
		e->mtime = st.st_mtime;
		e->oculto = 0;
		e->clase = (u8)op_clase(e->nombre, e->carpeta);
	}
	closedir(d);
}

int pp_lee(lista *l)
{
	volumen v[32];
	int n = vo_lee(v, 32), i;
	char pp[RUTA];

	ls_vacia(l);
	snprintf(pp, sizeof pp, "%s/.local/share/Trash", casa());
	lee_una(pp, l);
	for (i = 0; i < n; i++) {
		if (v[i].clase == VO_CASA)
			continue;
		snprintf(pp, sizeof pp, "%s/.Trash-%d", v[i].ruta, uid_());
		lee_una(pp, l);
	}
	return l->n;
}

int pp_hay_algo(void)
{
	lista l = { 0 };
	int n = pp_lee(&l);

	ls_vacia(&l);
	return n > 0;
}

/* ---- los volúmenes ---- */
static const char *raiz_vol(void)
{
	const char *r = getenv("EQUIPO_RAIZ");

	return r && r[0] ? r : "/";
}

static void nombre_vol(volumen *v)
{
	const char *d = v->dispositivo;

	if (v->etiqueta[0]) {
		snprintf(v->nombre, sizeof v->nombre, "%s", v->etiqueta);
		return;
	}
	switch (v->clase) {
	case VO_CASA:
		snprintf(v->nombre, sizeof v->nombre, "La casa (los documentos)");
		break;
	case VO_USB:
		snprintf(v->nombre, sizeof v->nombre, "Memoria USB");
		break;
	case VO_SISTEMA:
		snprintf(v->nombre, sizeof v->nombre, "Hispa-64 (el sistema)");
		break;
	case VO_EFI:
		snprintf(v->nombre, sizeof v->nombre, "Arranque (EFI)");
		break;
	default:
		if (v->no_lee[0])
			snprintf(v->nombre, sizeof v->nombre, "Partición de Linux");
		else if (!strncmp(v->fs, "ext", 3))
			snprintf(v->nombre, sizeof v->nombre, "Disco de Linux");
		else if (!strncmp(d, "nvme", 4))
			snprintf(v->nombre, sizeof v->nombre, "Disco NVMe");
		else if (!strncmp(d, "sata", 4))
			snprintf(v->nombre, sizeof v->nombre, "Disco local");
		else
			snprintf(v->nombre, sizeof v->nombre, "Disco");
	}
}

/* [0.14] el orden de los volúmenes: siempre el mismo, no el de readdir (en
 * cada sistema de archivos sale distinto): la casa, el sistema, los discos,
 * el de arranque, las memorias USB; y, dentro, por el nombre del dispositivo */
static int vo_rango(int c)
{
	return c == VO_CASA ? 0 : c == VO_SISTEMA ? 1 : c == VO_DISCO ? 2 : c == VO_EFI ? 3 : c == VO_USB ? 4 : 5;
}

static int vo_cmp(const void *a, const void *b)
{
	const volumen *x = a, *y = b;
	int r = vo_rango(x->clase) - vo_rango(y->clase);

	return r ? r : strcmp(x->dispositivo, y->dispositivo);
}

/* [h64-ext4] las particiones de Linux que el núcleo ha visto pero no puede
 * leer (cifradas con LUKS, LVM, un ext4 con funciones que no se leen): se
 * enseñan en Equipo, con el porqué, y no se abren. Las dice la llamada 602
 * (INFO, la de Discos: las fichas de 256 octetos; la que no tiene ruta y
 * dice «Linux» con un motivo). En las pruebas (EQUIPO_RAIZ), del archivo
 * «.linux-sin-leer» de la raíz de mentira: «dispositivo|motivo|octetos». */
static void vo_pon_sin_leer(volumen *x, const char *disp, const char *motivo, u64 total)
{
	memset(x, 0, sizeof *x);
	snprintf(x->ruta, sizeof x->ruta, "/.linux-sin-leer/%s", disp);
	snprintf(x->dispositivo, sizeof x->dispositivo, "%s", disp);
	snprintf(x->fs, sizeof x->fs, "Linux");
	snprintf(x->no_lee, sizeof x->no_lee, "%s", motivo);
	x->total = total;
	x->clase = strncmp(disp, "usb", 3) ? VO_DISCO : VO_USB;
	nombre_vol(x);
}

static int vo_linux_sin_leer(volumen *v, int n, int max, const char *raiz, int prueba)
{
	if (prueba) {
		char r[RUTA], l[300];
		FILE *f;

		op_une(raiz, ".linux-sin-leer", r);
		f = fopen(r, "r");
		while (f && n < max && fgets(l, sizeof l, f)) {
			char *a = strchr(l, '|'), *b = a ? strchr(a + 1, '|') : NULL;

			if (!b)
				continue;
			*a = *b = 0;
			vo_pon_sin_leer(&v[n++], l, a + 1, strtoull(b + 1, NULL, 10));
		}
		if (f)
			fclose(f);
		return n;
	}
#ifdef __linux__
	{
		static unsigned char fichas[64][256];
		long r, i;

		__asm__ volatile("syscall" : "=a"(r) : "a"(602L), "D"(1L), "S"((long)fichas), "d"((long)sizeof fichas) : "rcx", "r11", "memory");
		for (i = 0; i < r && i < 64 && n < max; i++) {
			unsigned char *k = fichas[i];
			u64 sectores, sector;

			k[15] = k[143] = k[159] = k[255] = 0;
			if (k[112] || !k[208] || strcmp((char *)k + 144, "Linux"))
				continue;
			memcpy(&sectores, k + 64, 8);
			memcpy(&sector, k + 80, 8);
			vo_pon_sin_leer(&v[n++], (char *)k, (char *)k + 208, sectores * (sector & 0xFFFFFFFF));
		}
	}
#endif
	return n;
}

int vo_lee(volumen *v, int max)
{
	const char *raiz = raiz_vol();
	int prueba = strcmp(raiz, "/") != 0, n = 0;
	struct stat sr;
	DIR *d = opendir(raiz);
	struct dirent *de;

	if (!d || stat(raiz, &sr)) {
		if (d)
			closedir(d);
		return 0;
	}
	while ((de = readdir(d)) && n < max) {
		char r[RUTA];
		struct stat st;
		struct statfs sf;
		volumen *x = &v[n];
		int fd;

		if (de->d_name[0] == '.')
			continue;
		op_une(raiz, de->d_name, r);
		if (stat(r, &st) || !S_ISDIR(st.st_mode))
			continue;
		if (!prueba && st.st_dev == sr.st_dev)
			continue;
		memset(x, 0, sizeof *x);
		snprintf(x->ruta, sizeof x->ruta, "%s", r);
		snprintf(x->dispositivo, sizeof x->dispositivo, "%s", de->d_name);
		if (!statfs(r, &sf)) {
			x->total = (u64)sf.f_blocks * (u64)sf.f_bsize;
			x->libre = (u64)sf.f_bavail * (u64)sf.f_bsize;
			x->solo_leer = (sf.f_flags & 1) != 0;
			switch ((u32)sf.f_type) {
			case 0x4D44:
				snprintf(x->fs, sizeof x->fs, "%s", sf.f_blocks >= 65525 ? "FAT32" : sf.f_blocks >= 4085 ? "FAT16" : "FAT12");
				break;
			case 0x2011BAB0:
				snprintf(x->fs, sizeof x->fs, "exFAT");
				break;
			case 0x5346544E:
				snprintf(x->fs, sizeof x->fs, "NTFS");
				break;
			case 0xEF53: {
				/* [h64-ext4] f_spare[1]: 2, 3 o 4; f_spare[0]: 1 si Linux no lo cerró bien */
				long ver = ((long *)&sf)[12];

				snprintf(x->fs, sizeof x->fs, "ext%d (Linux)", ver == 2 ? 2 : ver == 3 ? 3 : 4);
				x->sin_cerrar = ((long *)&sf)[11] == 1;
				break;
			}
			case 0x01021994:
				continue;	/* (/tmp: en la memoria) */
			default:
				snprintf(x->fs, sizeof x->fs, prueba ? "FAT32" : "?");
			}
		}
		if (!strcmp(de->d_name, "tmp") || !strcmp(de->d_name, "proc") || !strcmp(de->d_name, "dev"))
			continue;
		fd = prueba ? -1 : open(r, O_RDONLY | O_DIRECTORY);
		if (fd >= 0) {
			char et[256] = "";

			if (!ioctl(fd, FS_IOC_GETFSLABEL, et)) {
				int k;

				et[255] = 0;
				for (k = (int)strlen(et); k > 0 && et[k - 1] == ' '; k--)
					et[k - 1] = 0;
				snprintf(x->etiqueta, sizeof x->etiqueta, "%s", et);
			}
			close(fd);
		}
		if (prueba && !x->etiqueta[0]) {
			char e[RUTA];
			FILE *f;

			op_une(r, ".etiqueta", e);
			f = fopen(e, "r");
			if (f) {
				if (fgets(x->etiqueta, sizeof x->etiqueta, f)) {
					char *z = strchr(x->etiqueta, '\n');

					if (z)
						*z = 0;
				}
				fclose(f);
			}
		}
		if (!strcmp(de->d_name, "casa"))
			x->clase = VO_CASA;
		else if (!strcmp(de->d_name, "sistema"))
			x->clase = VO_SISTEMA;
		else if (!strncmp(de->d_name, "usb", 3))
			x->clase = VO_USB;
		else {
			char efi[RUTA];
			struct stat se;

			snprintf(efi, sizeof efi, "%s/EFI/BOOT", r);
			if (!strcasecmp(x->etiqueta, "EFI") || !strcasecmp(x->etiqueta, "ESP") || !strcasecmp(x->etiqueta, "SYSTEM")
			    || (!stat(efi, &se) && x->total < (u64)1536 << 20))
				x->clase = VO_EFI;
		}
		nombre_vol(x);
		n++;
	}
	closedir(d);
	n = vo_linux_sin_leer(v, n, max, raiz, prueba);
	qsort(v, (size_t)n, sizeof v[0], vo_cmp);
	return n;
}

int vo_de(const volumen *v, int n, const char *ruta)
{
	int i, mejor = -1;
	size_t largo_ = 0;

	for (i = 0; i < n; i++)
		if (dentro(ruta, v[i].ruta) && strlen(v[i].ruta) > largo_) {
			mejor = i;
			largo_ = strlen(v[i].ruta);
		}
	return mejor;
}

int vo_expulsa(const volumen *v)
{
	sync();
	if (strcmp(raiz_vol(), "/")) {
		char d[RUTA], a[RUTA];

		op_arriba(v->ruta, d);
		snprintf(a, sizeof a, "%s/.expulsado-%s", d, v->dispositivo);
		return rename(v->ruta, a) ? errno : 0;
	}
	if (umount2(v->ruta, 0))
		return errno;
	return 0;
}

int vo_cambio(void)
{
	static u64 antes;
	u64 h = 1469598103934665603ULL;
	const char *raiz = raiz_vol();
	DIR *d = opendir(raiz);
	struct dirent *de;

	if (!d)
		return 0;
	while ((de = readdir(d))) {
		const char *p;
		char r[RUTA];
		struct stat st;

		if (de->d_name[0] == '.')
			continue;
		for (p = de->d_name; *p; p++)
			h = (h ^ (u8)*p) * 1099511628211ULL;
		op_une(raiz, de->d_name, r);
		if (!stat(r, &st))
			h = (h ^ (u64)st.st_dev) * 1099511628211ULL;
	}
	closedir(d);
	if (h != antes) {
		antes = h;
		return 1;
	}
	return 0;
}

/* ---- buscar ---- */
static void *hilo_busca(void *x)
{
	busqueda *b = x;
	char **pila = malloc(sizeof(char *) * 4096);
	int np = 0;

	if (!pila) {
		b->acabado = 1;
		return NULL;
	}
	pila[np++] = strdup(b->carpeta);
	while (np > 0 && !b->acaba) {
		char *c = pila[--np];
		DIR *d = opendir(c);
		struct dirent *de;

		b->carpetas++;
		if (d) {
			while ((de = readdir(d)) && !b->acaba) {
				char r[RUTA];
				struct stat st;

				if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
					continue;
				if (de->d_name[0] == '.' && !b->ocultos)
					continue;
				op_une(c, de->d_name, r);
				if (lstat(r, &st))
					continue;
				if (op_contiene(de->d_name, b->que)) {
					entrada *e;

					pthread_mutex_lock(&b->m);
					if (b->hallado.n < 5000 && (e = ls_nueva(&b->hallado))) {
						e->nombre = strdup(de->d_name);
						e->ruta = strdup(r);
						e->carpeta = S_ISDIR(st.st_mode);
						e->tam = e->carpeta ? 0 : (u64)st.st_size;
						e->mtime = st.st_mtime;
						e->clase = (u8)op_clase(de->d_name, e->carpeta);
						e->origen = strdup(c);	/* (la carpeta: se ve en la columna «En») */
					}
					pthread_mutex_unlock(&b->m);
				}
				if (S_ISDIR(st.st_mode) && np < 4096)
					pila[np++] = strdup(r);
			}
			closedir(d);
		}
		free(c);
	}
	while (np > 0)
		free(pila[--np]);
	free(pila);
	b->acabado = 1;
	return NULL;
}

busqueda *bu_empieza(const char *carpeta, const char *que, int ocultos)
{
	busqueda *b = calloc(1, sizeof *b);

	if (!b)
		return NULL;
	snprintf(b->carpeta, sizeof b->carpeta, "%s", carpeta);
	snprintf(b->que, sizeof b->que, "%s", que);
	b->ocultos = ocultos;
	pthread_mutex_init(&b->m, NULL);
	if (lanza(&b->hilo, hilo_busca, b)) {
		free(b);
		return NULL;
	}
	return b;
}

void bu_para(busqueda *b)
{
	if (!b)
		return;
	b->acaba = 1;
	pthread_join(b->hilo, NULL);
	ls_vacia(&b->hallado);
	pthread_mutex_destroy(&b->m);
	free(b);
}

/* ---- medir ---- */
static void mide_r(medida *m, const char *r, int arriba)
{
	struct stat st;

	if (m->acaba || lstat(r, &st))
		return;
	if (S_ISDIR(st.st_mode)) {
		DIR *d = opendir(r);
		struct dirent *de;

		if (!arriba)
			m->carpetas++;
		if (!d)
			return;
		while ((de = readdir(d)) && !m->acaba) {
			char h[RUTA];

			if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
				continue;
			op_une(r, de->d_name, h);
			mide_r(m, h, 0);
		}
		closedir(d);
	} else {
		m->archivos++;
		m->octetos += (u64)st.st_size;
	}
}

static void *hilo_mide(void *x)
{
	medida *m = x;
	int i;

	for (i = 0; i < m->n && !m->acaba; i++)
		mide_r(m, m->rutas[i], 1);
	m->acabado = 1;
	return NULL;
}

medida *me_empieza(char **rutas, int n)
{
	medida *m = calloc(1, sizeof *m);

	if (!m)
		return NULL;
	m->rutas = copia_rutas(rutas, n);
	m->n = n;
	if (lanza(&m->hilo, hilo_mide, m)) {
		suelta_rutas(m->rutas, n);
		free(m);
		return NULL;
	}
	return m;
}

void me_para(medida *m)
{
	if (!m)
		return;
	m->acaba = 1;
	pthread_join(m->hilo, NULL);
	suelta_rutas(m->rutas, m->n);
	free(m);
}

/* ---- las miniaturas ---- */
#define MI_COLA 512
static struct {
	pthread_mutex_t m;
	pthread_cond_t c;
	int hay_hilo;
	pthread_t hilo;
	char *pide[MI_COLA];
	int lado[MI_COLA];
	int np;
	struct {
		char *ruta;
		u32 *px;
		int an, al;
	} hecho[MI_COLA];
	int nh;
	int ocupado;
} MI = { PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER };

static u64 fnv(const char *s, u64 h)
{
	for (; *s; s++)
		h = (h ^ (u8)*s) * 1099511628211ULL;
	return h;
}

static void ruta_cache(const char *r, const struct stat *st, int lado, char *d)
{
	char k[RUTA + 64];

	snprintf(k, sizeof k, "%s|%lld|%lld|%d", r, (long long)st->st_size, (long long)st->st_mtime, lado);
	snprintf(d, RUTA, "%s/.cache/miniaturas/%016llx.min", casa(), (unsigned long long)fnv(k, 1469598103934665603ULL));
}

static u32 *de_cache(const char *c, int *an, int *al)
{
	FILE *f = fopen(c, "rb");
	u8 cab[8];
	u32 *px = NULL;

	if (!f)
		return NULL;
	if (fread(cab, 1, 8, f) == 8 && !memcmp(cab, "HMIN", 4)) {
		*an = cab[4] | cab[5] << 8;
		*al = cab[6] | cab[7] << 8;
		if (*an > 0 && *al > 0 && *an <= 1024 && *al <= 1024) {
			px = malloc((size_t)*an * (size_t)*al * 4);
			if (px && fread(px, 4, (size_t)*an * (size_t)*al, f) != (size_t)*an * (size_t)*al) {
				free(px);
				px = NULL;
			}
		}
	}
	fclose(f);
	return px;
}

static void a_cache(const char *c, const u32 *px, int an, int al)
{
	char d[RUTA], t[RUTA + 8];
	u8 cab[8] = { 'H', 'M', 'I', 'N', (u8)an, (u8)(an >> 8), (u8)al, (u8)(al >> 8) };
	FILE *f;

	snprintf(d, sizeof d, "%s/.cache/miniaturas", casa());
	if (haz_carpetas(d))
		return;
	snprintf(t, sizeof t, "%s.nuevo", c);
	f = fopen(t, "wb");
	if (!f)
		return;
	fwrite(cab, 1, 8, f);
	fwrite(px, 4, (size_t)an * (size_t)al, f);
	if (fclose(f) == 0)
		rename(t, c);
	else
		unlink(t);
}

/* la imagen a lo más lado x lado (la media de los puntos de cada uno) */
static u32 *achica(const u32 *s, int an, int al, int lado, int *dan, int *dal)
{
	int w = an, h = al, x, y;
	u32 *d;

	if (w > lado || h > lado) {
		if (w >= h) {
			h = (int)((long)al * lado / an);
			w = lado;
		} else {
			w = (int)((long)an * lado / al);
			h = lado;
		}
	}
	if (w < 1)
		w = 1;
	if (h < 1)
		h = 1;
	d = malloc((size_t)w * (size_t)h * 4);
	if (!d)
		return NULL;
	for (y = 0; y < h; y++) {
		int y0 = (int)((long)y * al / h), y1 = (int)((long)(y + 1) * al / h);

		if (y1 <= y0)
			y1 = y0 + 1;
		for (x = 0; x < w; x++) {
			int x0 = (int)((long)x * an / w), x1 = (int)((long)(x + 1) * an / w), i, j, n = 0;
			u32 ra = 0, ga = 0, ba = 0, aa = 0;

			if (x1 <= x0)
				x1 = x0 + 1;
			for (j = y0; j < y1; j += (y1 - y0 > 8 ? (y1 - y0) / 8 : 1))
				for (i = x0; i < x1; i += (x1 - x0 > 8 ? (x1 - x0) / 8 : 1)) {
					u32 p = s[(size_t)j * an + i];

					aa += p >> 24;
					ra += p >> 16 & 255;
					ga += p >> 8 & 255;
					ba += p & 255;
					n++;
				}
			d[(size_t)y * w + x] = (aa / n) << 24 | (ra / n) << 16 | (ga / n) << 8 | (ba / n);
		}
	}
	*dan = w;
	*dal = h;
	return d;
}

static void *hilo_mini(void *x)
{
	(void)x;
	for (;;) {
		char *r;
		int lado, an = 0, al = 0;
		u32 *px = NULL;
		struct stat st;

		pthread_mutex_lock(&MI.m);
		while (!MI.np)
			pthread_cond_wait(&MI.c, &MI.m);
		r = MI.pide[--MI.np];
		lado = MI.lado[MI.np];
		MI.ocupado = 1;
		pthread_mutex_unlock(&MI.m);
		if (!stat(r, &st) && st.st_size > 0 && st.st_size < (40 << 20)) {
			char c[RUTA];

			ruta_cache(r, &st, lado, c);
			px = de_cache(c, &an, &al);
			if (!px) {
				u32 n = 0;
				const char *err;
				u8 *d = so_lee_archivo(r, &n, 40u << 20, &err);

				if (d) {
					int ian, ial;
					u32 *img = imagen_lee(d, n, &ian, &ial);

					so_suelta(d);
					if (img) {
						px = achica(img, ian, ial, lado, &an, &al);
						so_suelta(img);
						if (px)
							a_cache(c, px, an, al);
					}
				}
			}
		}
		pthread_mutex_lock(&MI.m);
		if (MI.nh < MI_COLA) {
			MI.hecho[MI.nh].ruta = r;
			MI.hecho[MI.nh].px = px;
			MI.hecho[MI.nh].an = an;
			MI.hecho[MI.nh].al = al;
			MI.nh++;
		} else {
			free(r);
			free(px);
		}
		MI.ocupado = 0;
		pthread_mutex_unlock(&MI.m);
	}
	return NULL;
}

void mi_pide(const char *ruta, int lado)
{
	pthread_mutex_lock(&MI.m);
	if (!MI.hay_hilo) {
		if (lanza(&MI.hilo, hilo_mini, NULL)) {
			pthread_mutex_unlock(&MI.m);
			return;
		}
		pthread_detach(MI.hilo);
		MI.hay_hilo = 1;
	}
	if (MI.np < MI_COLA) {
		MI.pide[MI.np] = strdup(ruta);
		MI.lado[MI.np] = lado;
		MI.np++;
		pthread_cond_signal(&MI.c);
	}
	pthread_mutex_unlock(&MI.m);
}

int mi_toma(char *r, u32 **px, int *an, int *al)
{
	int hay = 0;

	pthread_mutex_lock(&MI.m);
	if (MI.nh > 0) {
		MI.nh--;
		snprintf(r, RUTA, "%s", MI.hecho[MI.nh].ruta);
		free(MI.hecho[MI.nh].ruta);
		*px = MI.hecho[MI.nh].px;
		*an = MI.hecho[MI.nh].an;
		*al = MI.hecho[MI.nh].al;
		hay = 1;
	}
	pthread_mutex_unlock(&MI.m);
	return hay;
}

void mi_olvida(void)
{
	pthread_mutex_lock(&MI.m);
	while (MI.np > 0)
		free(MI.pide[--MI.np]);
	pthread_mutex_unlock(&MI.m);
}

int mi_ocupado(void)
{
	int r;

	pthread_mutex_lock(&MI.m);
	r = MI.np > 0 || MI.ocupado || MI.nh > 0;
	pthread_mutex_unlock(&MI.m);
	return r;
}
