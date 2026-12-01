/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/bloc/bloc.c - BLOC, el Bloc de notas de Hispa-64
 * (docs/64/HISPA-64.md, «Los accesorios de Hispa-64»): el de Hispa-Pentium
 * (bloc*.cas) hecho otra vez en C, más allá de NOTAS (el sencillo de la
 * etapa 8), con la cara de la Oficina 64:
 *
 *   - pestañas: varios textos a la vez (con «•» si tienen cambios sin
 *     guardar; Ctrl+Tab pasa de uno a otro, Ctrl+W cierra);
 *   - buscar y reemplazar (Ctrl+F y Ctrl+H; también Ctrl+B y Ctrl+L, como
 *     Pluma), con mayúsculas o sin ellas, la palabra entera y las
 *     expresiones regulares (las de POSIX, con \1...\9 y & al reemplazar);
 *     lo encontrado, recuadrado y subrayado (la forma, no solo el color),
 *     y «3 de 12»;
 *   - los colores de cada lenguaje (las tablas .LEN de Hispa-Pentium: C,
 *     Castel, Python, JavaScript, HTML, CSS, INI, BAT, NASM, BASIC; y las
 *     que se pongan en $HOME/.config/bloc/lenguajes): las palabras clave y
 *     los tipos además en negrita, los comentarios en cursiva;
 *   - UTF-8 (y los de antes en Latin-1 / Windows-1252, que se abren bien y
 *     se guardan como estaban), el BOM, los saltos de Unix o de Windows;
 *   - comparar dos textos (dos pestañas, o una con un archivo): una pestaña
 *     nueva con las líneas quitadas («−») y añadidas («+»), y F7 para ir de
 *     un cambio a otro;
 *   - el guardado automático y recuperar: a los 5 s de dejar de escribir
 *     (o al minuto de escribir sin parar) una copia de cada texto con
 *     cambios en la carpeta de la oficina (recupera/), sin tocar el
 *     archivo; si se va la luz, la vez siguiente el Bloc ofrece las copias;
 *   - los números de línea, la línea del cursor, ir a una línea, deshacer y
 *     rehacer sin límite práctico, sangrar y quitar sangría a varias líneas,
 *     la fecha y la hora (F5), la letra del texto más grande o más pequeña
 *     (Ctrl+rueda).
 *
 *   BLOC [ARCHIVO...]
 *   BLOC --compara A B          (abre la comparación)
 *   BLOC --diferencias A B      (sin ventana: las diferencias, en el formato de diff -u, sin las cabeceras)
 *   BLOC --colores ARCHIVO      (sin ventana: los tramos de color de cada línea)
 */
#define _GNU_SOURCE
#include <errno.h>
#include <dirent.h>
#include <regex.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "ap.h"
#include "archivo_hoy.h"
#include "texto_bloc.h"
#include "lenguajes.h"
#include "difer.h"

const char ofi_programa[] = "BLOC";

#define MAX_DOCS 32
#define MAX_ARCHIVO (64u * 1024 * 1024)

typedef struct {
	tb_texto t;
	char ruta[800];
	char titulo[160];
	int len;			/* el lenguaje (o -1) */
	int crlf, bom, latin1;
	u32 v_guardada, v_copia;
	u64 ms_cambio, ms_primero;	/* el último cambio y el primero sin copia */
	int arriba, izq;		/* lo que se ve: la primera línea y lo corrido a la izquierda (puntos) */
	int solo_leer;
	int n_copia;			/* el número de su copia de recuperación */
	unsigned char *marca;		/* (las comparaciones) por línea: 0 igual, 1 quitada, 2 añadida, 3 cabecera */
	int n_marca;
} documento;

static documento *docs[MAX_DOCS];
static int n_docs, activo, sin_titulo;
static documento *D;			/* el activo */

/* ---- la vista ---- */
static int tam = 14;			/* la letra del texto (puntos) */
static int ver_numeros = 1;
static int ancho_c, alto_l;		/* lo que mide una letra y una línea */
static int ancho100;			/* lo que miden cien letras (el avance de verdad, con sus decimales) */
#define XC(col) ((int)((long)(col) * ancho100 / 100))
static int ex, ey, ew, eh, gutter;	/* el editor */
static int ty_pest, alto_pest;		/* las pestañas de los textos */
static int by_bus, alto_bus;		/* la barra de buscar */
static int encima = -1, pulsado = -1;
static int arrastra;			/* eligiendo con el ratón */
static ui_desp desp_v, desp_h;
static int arrastra_desp, arr_de;
static i32 arr_pos0;
static int tabulador = 4;
static u32 n_copia_sig = 1;

/* ---- buscar ---- */
static int buscando;			/* la barra abierta (1 buscar, 2 y reemplazar) */
static char q_buscar[256], q_cambiar[256];
static int foco_bus;			/* 0 el campo de buscar, 1 el de cambiar, -1 el texto */
static int cur_bus[2];			/* el cursor en cada campo (octetos) */
static int con_caja, con_palabra, con_expr;
static int n_hallados, hallado_n;	/* cuántos y cuál es el de ahora */
static char error_expr[160];
static regex_t expr;
static int expr_lista;

/* las zonas que se pulsan (pestañas, botones de la barra de buscar) */
#define MAX_ZN 96
static struct { int id, x, y, an, al; } zn[MAX_ZN];
static int n_zn;
enum { Z_PEST = 100, Z_CIERRA = 200, Z_NUEVA = 300, Z_B_CAMPO, Z_C_CAMPO, Z_B_CAJA, Z_B_PALABRA, Z_B_EXPR, Z_B_ANT, Z_B_SIG, Z_B_UNO, Z_B_TODOS, Z_B_CIERRA };

/* ---- las órdenes ---- */
enum {
	O_NUEVO = 1, O_ABRIR, O_GUARDAR, O_GUARDAR_COMO, O_CERRAR, O_COMPARAR, O_RECUPERAR,
	O_DESHACER, O_REHACER, O_CORTAR, O_COPIAR, O_PEGAR, O_TODO, O_IR_A, O_FECHA, O_SANGRAR, O_DESANGRAR,
	O_MAYUS, O_MINUS, O_ORDENAR, O_ESPACIOS,
	O_BUSCAR, O_REEMPLAZAR, O_SIGUIENTE, O_ANTERIOR, O_CAMBIO_SIG, O_CAMBIO_ANT,
	O_NUMEROS, O_LENGUAJE, O_SALTOS, O_CODIF, O_LETRA_MAS, O_LETRA_MENOS
};

static void avisa(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	vfmt(A.aviso, sizeof A.aviso, f, a);
	va_end(a);
	dice("bloc: aviso: %s", A.aviso);
	A.sucio = 1;
}

static int cambiado(const documento *d)
{
	return !d->solo_leer && d->t.version != d->v_guardada;
}

/* ---- leer y escribir ---- */
static const u16 cp1252[32] = {
	0x20AC, 0x81, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x8D, 0x017D, 0x8F,
	0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D, 0x017E, 0x0178
};

static int utf8_valido(const u8 *s, size_t n)
{
	size_t i = 0;

	while (i < n) {
		u8 c = s[i];
		int k;

		if (c < 0x80) {
			i++;
			continue;
		}
		k = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
		if (k < 0 || c == 0xC0 || c == 0xC1 || i + (size_t)k >= n)
			return 0;
		while (k-- > 0)
			if ((s[++i] & 0xC0) != 0x80)
				return 0;
		i++;
	}
	return 1;
}

static char *de_latin1(const u8 *s, size_t n, size_t *sal)
{
	char *r = malloc(n * 3 + 1);
	size_t i, k = 0;

	if (!r)
		return NULL;
	for (i = 0; i < n; i++) {
		u32 c = s[i];

		if (c >= 0x80 && c < 0xA0)
			c = cp1252[c - 0x80];
		k += (size_t)utf8_pon(c, r + k);
	}
	r[k] = 0;
	*sal = k;
	return r;
}

/* de UTF-8 a Latin-1 (Windows-1252); NULL si hay letras que no caben */
static char *a_latin1(const char *s, size_t n, size_t *sal)
{
	char *r = malloc(n + 1);
	size_t i = 0, k = 0;

	if (!r)
		return NULL;
	while (i < n) {
		u32 c;
		int j;

		i += (size_t)utf8_lee((const u8 *)s + i, (u32)(n - i), &c);
		if (c < 0x80 || (c >= 0xA0 && c < 0x100))
			r[k++] = (char)c;
		else {
			for (j = 0; j < 32; j++)
				if (cp1252[j] == c)
					break;
			if (j == 32) {
				free(r);
				return NULL;
			}
			r[k++] = (char)(0x80 + j);
		}
	}
	*sal = k;
	return r;
}

static documento *doc_nuevo(void)
{
	documento *d;

	if (n_docs >= MAX_DOCS) {
		avisa("Ya hay %d pestañas: cierre alguna", MAX_DOCS);
		return NULL;
	}
	d = calloc(1, sizeof *d);
	if (!d)
		return NULL;
	tb_nuevo(&d->t);
	d->len = -1;
	d->n_copia = (int)n_copia_sig++;
	fmt(d->titulo, sizeof d->titulo, "Sin título %d", ++sin_titulo);
	docs[n_docs++] = d;
	return d;
}

static void pon_activo(int i)
{
	if (i < 0 || i >= n_docs)
		return;
	activo = i;
	D = docs[i];
	A.sucio = 1;
	{
		char t[300];

		fmt(t, sizeof t, "%s%s \xe2\x80\x94 Bloc de notas", cambiado(D) ? "\xe2\x80\xa2 " : "", D->titulo);
		so_titulo(A.v, t);
	}
}

static int abre_en(documento *d, const char *ruta)
{
	u32 n;
	const char *err = NULL;
	u8 *s = so_lee_archivo(ruta, &n, MAX_ARCHIVO, &err);
	size_t m = n;
	const u8 *p;

	if (!s) {
		avisa("No se puede abrir %s: %s", sin_carpeta(ruta), err ? err : "?");
		return 0;
	}
	p = s;
	d->bom = n >= 3 && s[0] == 0xEF && s[1] == 0xBB && s[2] == 0xBF;
	if (d->bom) {
		p += 3;
		m -= 3;
	}
	d->latin1 = !utf8_valido(p, m);
	if (d->latin1) {
		size_t k;
		char *u = de_latin1(p, m, &k);

		if (u) {
			tb_pon(&d->t, u, k);
			free(u);
		}
	} else
		tb_pon(&d->t, (const char *)p, m);
	{
		const u8 *z = memchr(p, '\n', m);

		d->crlf = z && z > p && z[-1] == '\r';
	}
	so_suelta(s);
	copia(d->ruta, ruta, sizeof d->ruta);
	copia(d->titulo, sin_carpeta(ruta), sizeof d->titulo);
	d->len = len_de_archivo(ruta);
	d->v_guardada = d->t.version;
	d->v_copia = d->t.version;
	d->t.cur.l = d->t.cur.c = d->t.ancla.l = d->t.ancla.c = 0;
	d->arriba = d->izq = 0;
	dice("bloc: abierto %s (%d líneas, %s%s, %s, %s)", ruta, d->t.n, d->latin1 ? "Latin-1" : "UTF-8", d->bom ? " con BOM" : "", d->crlf ? "CRLF" : "LF",
	     d->len >= 0 ? lenguajes[d->len].nombre : "texto");
	return 1;
}

static void abre(const char *ruta)
{
	documento *d;
	int i;

	/* ya abierto: a él */
	for (i = 0; i < n_docs; i++)
		if (docs[i]->ruta[0] && iguales(docs[i]->ruta, ruta)) {
			pon_activo(i);
			return;
		}
	/* el «Sin título» vacío y sin tocar, se aprovecha */
	if (D && !D->ruta[0] && !cambiado(D) && D->t.n == 1 && !D->t.ln[0].n && !D->solo_leer)
		d = D;
	else
		d = doc_nuevo();
	if (!d)
		return;
	if (!abre_en(d, ruta) && d != D) {
		tb_suelta(&d->t);
		free(d);
		n_docs--;
		return;
	}
	for (i = 0; i < n_docs; i++)
		if (docs[i] == d)
			pon_activo(i);
}

static void quita_copia(documento *d);

static int guarda_en(documento *d, const char *ruta)
{
	size_t n, k;
	char *s = tb_saca(&d->t, d->crlf ? "\r\n" : "\n", &n), *l1 = NULL;
	void *f;
	const char *err = NULL, *datos = s;
	char tmp[900];

	if (!s)
		return 0;
	if (d->latin1) {
		l1 = a_latin1(s, n, &k);
		if (l1) {
			datos = l1;
			n = k;
		} else {
			d->latin1 = 0;
			avisa("Hay letras que no caben en Latin-1: se guarda en UTF-8");
		}
	}
	/* a otro y luego el nombre: nunca a medias */
	fmt(tmp, sizeof tmp, "%s.guardando", ruta);
	f = so_crea(tmp, &err);
	if (!f) {
		avisa("No se puede guardar en %s: %s", ruta, err ? err : "?");
		free(s);
		free(l1);
		return 0;
	}
	if ((d->bom && !d->latin1 && so_escribe(f, "\xEF\xBB\xBF", 3)) || so_escribe(f, datos, (u32)n) || so_cierra(f)) {
		avisa("No se ha podido escribir %s", ruta);
		so_borra(tmp);
		free(s);
		free(l1);
		return 0;
	}
	if (so_renombra(tmp, ruta)) {
		so_borra(ruta);
		if (so_renombra(tmp, ruta)) {
			avisa("No se ha podido escribir %s", ruta);
			free(s);
			free(l1);
			return 0;
		}
	}
	free(s);
	free(l1);
	copia(d->ruta, ruta, sizeof d->ruta);
	copia(d->titulo, sin_carpeta(ruta), sizeof d->titulo);
	if (d->len < 0)
		d->len = len_de_archivo(ruta);
	d->v_guardada = d->t.version;
	quita_copia(d);
	dice("bloc: guardado %s (%u octetos)", ruta, (u32)n);
	avisa("Guardado: %s", d->titulo);
	return 1;
}

/* ---- el guardado automático (las copias en la carpeta de la oficina) ---- */
static const char *carpeta_rec(void)
{
	static char r[400];

	if (!r[0]) {
		fmt(r, sizeof r, "%s/recupera", hoy_carpeta());
		mkdir(r, 0700);
	}
	return r;
}

static void ruta_copia(const documento *d, char *r, u32 cabe, const char *ext)
{
	fmt(r, cabe, "%s/bloc-%u-%d.%s", carpeta_rec(), (u32)getpid(), d->n_copia, ext);
}

static void haz_copia(documento *d)
{
	char r[600], ri[600], t[1200];
	size_t n;
	char *s = tb_saca(&d->t, "\n", &n);
	FILE *f;

	if (!s)
		return;
	ruta_copia(d, r, sizeof r, "txt");
	ruta_copia(d, ri, sizeof ri, "inf");
	f = fopen(r, "w");
	if (f) {
		fwrite(s, 1, n, f);
		fclose(f);
		fmt(t, sizeof t, "copia=%s\noriginal=%s\nformato=0\ntitulo=%s\ncuando=%lld\n", r, d->ruta, d->titulo, (long long)ap_ahora());
		f = fopen(ri, "w");
		if (f) {
			fputs(t, f);
			fclose(f);
		}
		d->v_copia = d->t.version;
		d->ms_primero = 0;
		dice("bloc: copia de recuperación: %s", r);
	}
	free(s);
}

static void quita_copia(documento *d)
{
	char r[600];

	ruta_copia(d, r, sizeof r, "txt");
	unlink(r);
	ruta_copia(d, r, sizeof r, "inf");
	unlink(r);
	d->v_copia = d->t.version;
	d->ms_primero = 0;
}

/* lo que falta para la copia siguiente (ms; 0 ya; -1 nada) */
static i64 plazo_copias(void)
{
	i64 mejor = -1;
	u64 ahora = ap_ms();
	int i;

	for (i = 0; i < n_docs; i++) {
		documento *d = docs[i];
		i64 p;

		if (!cambiado(d) || d->t.version == d->v_copia)
			continue;
		p = (i64)(d->ms_cambio + 5000) - (i64)ahora;
		if (d->ms_primero && (i64)(d->ms_primero + 60000) - (i64)ahora < p)
			p = (i64)(d->ms_primero + 60000) - (i64)ahora;
		if (p < 0)
			p = 0;
		if (mejor < 0 || p < mejor)
			mejor = p;
	}
	return mejor;
}

static void copias_ahora(void)
{
	u64 ahora = ap_ms();
	int i;

	for (i = 0; i < n_docs; i++) {
		documento *d = docs[i];

		if (!cambiado(d) || d->t.version == d->v_copia)
			continue;
		if (ahora >= d->ms_cambio + 5000 || (d->ms_primero && ahora >= d->ms_primero + 60000))
			haz_copia(d);
	}
}

/* las copias que quedaron de otra vez */
#define MAX_REC 16
static struct {
	char copia[600], inf[600], original[600], titulo[200];
	long long cuando;
} rec[MAX_REC];
static int n_rec;

static void busca_copias(void)
{
	DIR *dd = opendir(carpeta_rec());
	struct dirent *e;

	n_rec = 0;
	if (!dd)
		return;
	while ((e = readdir(dd)) && n_rec < MAX_REC) {
		char r[700], *t, v[600];
		long pid;
		u32 n;
		size_t k = strlen(e->d_name);

		if (strncmp(e->d_name, "bloc-", 5) || k < 5 || strcmp(e->d_name + k - 4, ".inf"))
			continue;
		pid = atol(e->d_name + 5);
		if (pid <= 1 || pid == (long)getpid() || !kill((pid_t)pid, 0) || errno != ESRCH)
			continue;
		fmt(r, sizeof r, "%s/%s", carpeta_rec(), e->d_name);
		t = (char *)so_lee_archivo(r, &n, 65536, NULL);
		if (!t)
			continue;
		copia(rec[n_rec].inf, r, sizeof rec[0].inf);
		rec[n_rec].copia[0] = rec[n_rec].original[0] = rec[n_rec].titulo[0] = 0;
		if (ap_valor(t, "copia", v, sizeof v))
			copia(rec[n_rec].copia, v, sizeof rec[0].copia);
		if (ap_valor(t, "original", v, sizeof v))
			copia(rec[n_rec].original, v, sizeof rec[0].original);
		if (ap_valor(t, "titulo", v, sizeof v))
			copia(rec[n_rec].titulo, v, sizeof rec[0].titulo);
		rec[n_rec].cuando = ap_valor(t, "cuando", v, sizeof v) ? atoll(v) : 0;
		so_suelta(t);
		if (rec[n_rec].copia[0] && !access(rec[n_rec].copia, R_OK))
			n_rec++;
		else
			unlink(r);
	}
	closedir(dd);
}

static void al_recuperar(int r)
{
	int i;

	if (r == 0) {
		for (i = 0; i < n_rec; i++) {
			documento *d = doc_nuevo();
			u32 n;
			u8 *s;

			if (!d)
				break;
			s = so_lee_archivo(rec[i].copia, &n, MAX_ARCHIVO, NULL);
			if (s) {
				tb_pon(&d->t, (const char *)s, n);
				so_suelta(s);
			}
			copia(d->ruta, rec[i].original, sizeof d->ruta);
			copia(d->titulo, rec[i].titulo[0] ? rec[i].titulo : "Recuperado", sizeof d->titulo);
			d->len = d->ruta[0] ? len_de_archivo(d->ruta) : -1;
			d->v_guardada = d->t.version - 1;	/* (con cambios: hay que guardarlo) */
			/* la copia pasa a ser la de este Bloc */
			{
				char r1[600], r2[600];

				ruta_copia(d, r1, sizeof r1, "txt");
				rename(rec[i].copia, r1);
				unlink(rec[i].inf);
				ruta_copia(d, r2, sizeof r2, "inf");
				(void)r2;
				haz_copia(d);
			}
			dice("bloc: recuperado %s de %s", d->titulo, rec[i].copia);
			pon_activo(n_docs - 1);
		}
		avisa("Recuperado: guárdelo para quedárselo");
	} else if (r == 2) {
		for (i = 0; i < n_rec; i++) {
			unlink(rec[i].copia);
			unlink(rec[i].inf);
		}
		avisa("Las copias, tiradas");
	}
	n_rec = 0;
}

static void ofrece_copias(void)
{
	char t[1200];
	int i;

	busca_copias();
	if (!n_rec)
		return;
	if (n_rec == 1) {
		struct tm m;

		ap_local((i64)rec[0].cuando, &m);
		fmt(t, sizeof t, "El Bloc guardó una copia de «%s» a las %02d:%02d, pero no llegó a guardarse con su nombre (se cerró antes).\n¿Quiere abrir esa copia?", rec[0].titulo, m.tm_hour, m.tm_min);
	} else {
		fmt(t, sizeof t, "El Bloc guardó copias de %d textos que no llegaron a guardarse con su nombre (se cerró antes):", n_rec);
		for (i = 0; i < n_rec && i < 6; i++) {
			anade(t, i ? ", «" : " «", sizeof t);
			anade(t, rec[i].titulo, sizeof t);
			anade(t, "»", sizeof t);
		}
		anade(t, ".\n¿Quiere abrirlas?", sizeof t);
	}
	ap_pregunta("Recuperar", t, n_rec == 1 ? "&Abrir la copia|Ahora &no|&Tirarla" : "&Abrirlas|Ahora &no|&Tirarlas", al_recuperar);
}

/* ---- la geometría y las columnas ---- */
static void medidas(void)
{
	{
		char cien[101];

		memset(cien, 'M', 100);
		cien[100] = 0;
		ancho100 = lz_ancho(ap_cara_mono(0), tam * 4, 0, cien);
	}
	if (ancho100 < 400)
		ancho100 = 400;
	ancho_c = (ancho100 + 50) / 100;
	alto_l = tam * 96 / 72 + ui_esc(5);
}

/* la columna (en letras, con los tabuladores) del octeto c de la línea */
static int columna(const tb_linea *l, int c)
{
	int i, k = 0;

	for (i = 0; i < c && i < l->n; i++) {
		unsigned char b = (unsigned char)l->t[i];

		if (b == '\t')
			k = (k / tabulador + 1) * tabulador;
		else if ((b & 0xC0) != 0x80)
			k++;
	}
	return k;
}

/* el octeto que cae en la columna k (lo más cerca) */
static int octeto_en_columna(const tb_linea *l, int k)
{
	int i = 0, col = 0;

	while (i < l->n) {
		unsigned char b = (unsigned char)l->t[i];
		int sig = b == '\t' ? (col / tabulador + 1) * tabulador : col + 1;

		if (k < sig) {
			if (k - col > (sig - col) / 2 && b != '\t')
				break;
			if (b == '\t' && k - col >= (sig - col + 1) / 2) {
				i++;
				col = sig;
				break;
			}
			break;
		}
		col = sig;
		i++;
		while (i < l->n && ((unsigned char)l->t[i] & 0xC0) == 0x80)
			i++;
	}
	if (k > col) {
		/* (más allá del final) */
	}
	return i;
}

static int lineas_vis(void)
{
	return eh > 0 ? eh / alto_l : 1;
}

static void al_cursor(void)
{
	int vis = lineas_vis(), x;

	if (D->t.cur.l < D->arriba)
		D->arriba = D->t.cur.l;
	if (D->t.cur.l >= D->arriba + vis)
		D->arriba = D->t.cur.l - vis + 1;
	if (D->arriba < 0)
		D->arriba = 0;
	x = XC(columna(&D->t.ln[D->t.cur.l], D->t.cur.c));
	if (x < D->izq)
		D->izq = x - ew / 3 > 0 ? x - ew / 3 : 0;
	if (x > D->izq + ew - gutter - 2 * ancho_c)
		D->izq = x - (ew - gutter) * 2 / 3;
	if (D->izq < 0)
		D->izq = 0;
}

/* ---- buscar ---- */
static void prepara_expr(void)
{
	int r;

	if (expr_lista) {
		regfree(&expr);
		expr_lista = 0;
	}
	error_expr[0] = 0;
	if (!con_expr || !q_buscar[0])
		return;
	r = regcomp(&expr, q_buscar, REG_EXTENDED | (con_caja ? 0 : REG_ICASE));
	if (r) {
		char e[120];

		regerror(r, &expr, e, sizeof e);
		fmt(error_expr, sizeof error_expr, "La expresión no vale: %s", e);
		return;
	}
	expr_lista = 1;
}

static int palabra_en(const char *s, int n, int a, int b)
{
	u32 c;

	if (a > 0) {
		int k = a - 1;

		while (k > 0 && ((unsigned char)s[k] & 0xC0) == 0x80)
			k--;
		utf8_lee((const u8 *)s + k, (u32)(n - k), &c);
		if (tb_es_de_palabra(c))
			return 0;
	}
	if (b < n) {
		utf8_lee((const u8 *)s + b, (u32)(n - b), &c);
		if (tb_es_de_palabra(c))
			return 0;
	}
	return 1;
}

/* lo siguiente que se encuentra en la línea s desde «desde»: 1 y [*a, *b) */
static int busca_en(const char *s, int n, int desde, int *a, int *b, regmatch_t *m)
{
	int i;

	if (!q_buscar[0])
		return 0;
	if (con_expr) {
		regmatch_t mm[10];
		char *t;

		if (!expr_lista)
			return 0;
		t = malloc((size_t)n + 1);
		if (!t)
			return 0;
		memcpy(t, s, (size_t)n);
		t[n] = 0;
		for (i = desde; i <= n;) {
			if (regexec(&expr, t + i, 10, mm, i ? REG_NOTBOL : 0))
				break;
			*a = i + (int)mm[0].rm_so;
			*b = i + (int)mm[0].rm_eo;
			if (*b == *a && *a >= n && n > 0)
				break;
			if (!con_palabra || palabra_en(s, n, *a, *b)) {
				if (m) {
					int k;

					for (k = 0; k < 10; k++) {
						m[k] = mm[k];
						if (mm[k].rm_so >= 0) {
							m[k].rm_so += i;
							m[k].rm_eo += i;
						}
					}
				}
				free(t);
				return 1;
			}
			i = *a + 1;
		}
		free(t);
		return 0;
	}
	{
		int k = (int)largo(q_buscar);

		for (i = desde; i + k <= n; i++) {
			int j, si = 1, x = i, y = 0;

			if (con_caja)
				si = !memcmp(s + i, q_buscar, (size_t)k);
			else {
				/* sin mirar mayúsculas (ni la ñ: Ñ = ñ) */
				while (y < k && x < n) {
					u32 c1, c2;

					x += utf8_lee((const u8 *)s + x, (u32)(n - x), &c1);
					y += utf8_lee((const u8 *)q_buscar + y, (u32)(k - y), &c2);
					if (minuscula(c1) != minuscula(c2)) {
						si = 0;
						break;
					}
				}
				if (y < k)
					si = 0;
				j = x;
				if (si) {
					*a = i;
					*b = j;
					if (!con_palabra || palabra_en(s, n, *a, *b))
						return 1;
				}
				continue;
			}
			if (si && (!con_palabra || palabra_en(s, n, i, i + k))) {
				*a = i;
				*b = i + k;
				return 1;
			}
		}
	}
	return 0;
}

static void cuenta_hallados(void)
{
	int l, a, b, desde;

	n_hallados = hallado_n = 0;
	if (!q_buscar[0] || (con_expr && !expr_lista))
		return;
	for (l = 0; l < D->t.n && n_hallados < 100000; l++) {
		const tb_linea *ln = &D->t.ln[l];

		desde = 0;
		while (desde <= ln->n && busca_en(ln->t, ln->n, desde, &a, &b, NULL)) {
			n_hallados++;
			if (l < D->t.cur.l || (l == D->t.cur.l && a < D->t.cur.c) || (l == D->t.cur.l && a == D->t.ancla.c && b == D->t.cur.c))
				hallado_n = n_hallados;
			desde = b > a ? b : a + 1;
		}
	}
}

/* el siguiente (o el anterior) desde el cursor; 1 si hay */
static int busca_sig(int atras)
{
	int l, a = 0, b = 0, vueltas;
	tb_pos ini = D->t.cur, x, y;

	if (!q_buscar[0])
		return 0;
	if (tb_eleccion(&D->t, &x, &y))
		ini = atras ? x : y;
	for (vueltas = 0; vueltas <= D->t.n; vueltas++) {
		l = atras ? (ini.l - vueltas + D->t.n * 2) % D->t.n : (ini.l + vueltas) % D->t.n;
		{
			const tb_linea *ln = &D->t.ln[l];

			if (!atras) {
				int desde = vueltas == 0 ? ini.c : 0;

				if (busca_en(ln->t, ln->n, desde, &a, &b, NULL)) {
					D->t.ancla.l = D->t.cur.l = l;
					D->t.ancla.c = a;
					D->t.cur.c = b;
					break;
				}
			} else {
				/* el último antes de ini (en su línea) */
				int desde = 0, hay = 0, ha = 0, hb = 0, tope = vueltas == 0 ? ini.c : ln->n + 1;

				while (desde <= ln->n && busca_en(ln->t, ln->n, desde, &a, &b, NULL) && a < tope) {
					hay = 1;
					ha = a;
					hb = b;
					desde = b > a ? b : a + 1;
				}
				if (hay) {
					D->t.ancla.l = D->t.cur.l = l;
					D->t.ancla.c = ha;
					D->t.cur.c = hb;
					break;
				}
			}
		}
	}
	if (vueltas > D->t.n) {
		avisa("No se encuentra «%s»", q_buscar);
		return 0;
	}
	tb_corta(&D->t);
	al_cursor();
	cuenta_hallados();
	A.sucio = 1;
	return 1;
}

/* el texto con lo de la expresión (\1...\9 y &) */
static void cambio_de(const char *s, regmatch_t *m, bufer *b)
{
	const char *p;

	if (!con_expr) {
		buf_txt(b, q_cambiar);
		return;
	}
	for (p = q_cambiar; *p; p++) {
		if (*p == '\\' && p[1] >= '0' && p[1] <= '9') {
			int k = p[1] - '0';

			if (m[k].rm_so >= 0)
				buf_pon(b, s + m[k].rm_so, (u32)(m[k].rm_eo - m[k].rm_so));
			p++;
		} else if (*p == '\\' && p[1] == 'n') {
			buf_c(b, '\n');
			p++;
		} else if (*p == '\\' && p[1]) {
			buf_c(b, (u8)p[1]);
			p++;
		} else if (*p == '&')
			buf_pon(b, s + m[0].rm_so, (u32)(m[0].rm_eo - m[0].rm_so));
		else
			buf_c(b, (u8)*p);
	}
}

static void reemplaza_uno(void)
{
	tb_pos x, y;
	int a, b;
	regmatch_t m[10];

	if (D->solo_leer)
		return;
	/* si lo elegido es lo buscado, se cambia; luego, al siguiente */
	if (tb_eleccion(&D->t, &x, &y) && x.l == y.l) {
		tb_linea *ln = &D->t.ln[x.l];

		if (busca_en(ln->t, ln->n, x.c, &a, &b, m) && a == x.c && b == y.c) {
			bufer nb = { 0 };

			cambio_de(ln->t, m, &nb);
			tb_corta(&D->t);
			tb_quita(&D->t, x, y);
			D->t.cur = tb_inserta(&D->t, x, nb.d ? (char *)nb.d : "", nb.n);
			D->t.ancla = D->t.cur;
			buf_suelta(&nb);
			tb_corta(&D->t);
			D->ms_cambio = ap_ms();
			if (!D->ms_primero)
				D->ms_primero = D->ms_cambio;
		}
	}
	busca_sig(0);
}

static void reemplaza_todos(void)
{
	int l, n = 0;

	if (D->solo_leer || !q_buscar[0])
		return;
	tb_corta(&D->t);
	/* de abajo arriba y de derecha a izquierda: lo de antes no se mueve */
	for (l = D->t.n - 1; l >= 0; l--) {
		int hall[512][2], nh = 0, desde = 0, a, b, k;
		regmatch_t mm[512][10];
		tb_linea *ln = &D->t.ln[l];

		while (nh < 512 && desde <= ln->n && busca_en(ln->t, ln->n, desde, &a, &b, mm[nh])) {
			hall[nh][0] = a;
			hall[nh][1] = b;
			nh++;
			desde = b > a ? b : a + 1;
		}
		for (k = nh - 1; k >= 0; k--) {
			bufer nb = { 0 };
			tb_pos p0 = { l, hall[k][0] }, p1 = { l, hall[k][1] };

			ln = &D->t.ln[l];
			cambio_de(ln->t, mm[k], &nb);
			tb_quita(&D->t, p0, p1);
			D->t.juntar = 0;
			if (nb.n)
				tb_inserta(&D->t, p0, (char *)nb.d, nb.n);
			D->t.juntar = 0;
			buf_suelta(&nb);
			n++;
		}
	}
	tb_corta(&D->t);
	if (D->t.cur.l >= D->t.n)
		D->t.cur.l = D->t.n - 1;
	if (D->t.cur.c > D->t.ln[D->t.cur.l].n)
		D->t.cur.c = D->t.ln[D->t.cur.l].n;
	D->t.ancla = D->t.cur;
	D->ms_cambio = ap_ms();
	if (!D->ms_primero)
		D->ms_primero = D->ms_cambio;
	cuenta_hallados();
	avisa("Reemplazados: %d", n);
	dice("bloc: reemplazados %d", n);
}

/* ---- comparar ---- */
static documento *compara(documento *a, documento *b)
{
	u32 *ha, *hb;
	int i, n_tr = 0, r, quitadas = 0, puestas = 0, k;
	dif_trozo *tr = NULL;
	documento *d;
	bufer t = { 0 };
	unsigned char *marca;
	int n_m = 0;

	ha = malloc(sizeof *ha * (size_t)a->t.n);
	hb = malloc(sizeof *hb * (size_t)b->t.n);
	if (!ha || !hb) {
		free(ha);
		free(hb);
		return NULL;
	}
	for (i = 0; i < a->t.n; i++)
		ha[i] = dif_hash(a->t.ln[i].t, a->t.ln[i].n);
	for (i = 0; i < b->t.n; i++)
		hb[i] = dif_hash(b->t.ln[i].t, b->t.ln[i].n);
	r = dif_compara(ha, a->t.n, hb, b->t.n, 3000, &tr, &n_tr);
	free(ha);
	free(hb);
	if (r < 0)
		return NULL;
	marca = malloc((size_t)(a->t.n + b->t.n + 4));
	if (!marca) {
		free(tr);
		return NULL;
	}
	for (i = 0; i < n_tr; i++) {
		quitadas += tr[i].clase == D_QUITADO ? tr[i].an : 0;
		puestas += tr[i].clase == D_ANADIDO ? tr[i].bn : 0;
	}
	buf_fmt(&t, "\xe2\x88\x92 %s   \xe2\x86\x92   + %s:  %d línea%s quitada%s y %d añadida%s%s\n", a->titulo, b->titulo, quitadas, quitadas == 1 ? "" : "s",
		quitadas == 1 ? "" : "s", puestas, puestas == 1 ? "" : "s", r == 0 ? " (demasiados cambios: el trozo de en medio, entero)" : "");
	marca[n_m++] = 3;
	for (i = 0; i < n_tr; i++) {
		dif_trozo *z = &tr[i];

		if (z->clase == D_IGUAL)
			for (k = 0; k < z->an; k++) {
				buf_txt(&t, "  ");
				buf_pon(&t, a->t.ln[z->a0 + k].t, (u32)a->t.ln[z->a0 + k].n);
				buf_c(&t, '\n');
				marca[n_m++] = 0;
			}
		else if (z->clase == D_QUITADO)
			for (k = 0; k < z->an; k++) {
				buf_txt(&t, "\xe2\x88\x92 ");
				buf_pon(&t, a->t.ln[z->a0 + k].t, (u32)a->t.ln[z->a0 + k].n);
				buf_c(&t, '\n');
				marca[n_m++] = 1;
			}
		else
			for (k = 0; k < z->bn; k++) {
				buf_txt(&t, "+ ");
				buf_pon(&t, b->t.ln[z->b0 + k].t, (u32)b->t.ln[z->b0 + k].n);
				buf_c(&t, '\n');
				marca[n_m++] = 2;
			}
	}
	free(tr);
	if (t.n && t.d[t.n - 1] == '\n')
		t.n--;
	d = doc_nuevo();
	if (!d) {
		buf_suelta(&t);
		free(marca);
		return NULL;
	}
	tb_pon(&d->t, t.d ? (char *)t.d : "", t.n);
	buf_suelta(&t);
	fmt(d->titulo, sizeof d->titulo, "%s \xe2\x86\x94 %s", a->titulo, b->titulo);
	d->solo_leer = 1;
	d->marca = marca;
	d->n_marca = n_m;
	d->len = a->len;
	d->v_guardada = d->t.version;
	dice("bloc: comparado %s con %s: %d quitadas, %d añadidas", a->titulo, b->titulo, quitadas, puestas);
	return d;
}

static void cambio_sig(int atras)
{
	int l;

	if (!D->marca)
		return;
	for (l = D->t.cur.l + (atras ? -1 : 1); l >= 0 && l < D->t.n && l < D->n_marca; l += atras ? -1 : 1)
		if ((D->marca[l] == 1 || D->marca[l] == 2) && (l == 0 || D->marca[l - 1] != D->marca[l] || (atras && 0))) {
			D->t.cur.l = D->t.ancla.l = l;
			D->t.cur.c = D->t.ancla.c = 0;
			al_cursor();
			A.sucio = 1;
			return;
		}
	avisa(atras ? "No hay más cambios arriba" : "No hay más cambios abajo");
}

/* ---- pintar ---- */
static u32 color_clase(int c)
{
	int o = ui_t->oscuro;

	switch (c) {
	case C_CLAVE: return o ? 0x9CC3FF : 0x1F4FA8;
	case C_TIPO: return o ? 0x7FD1C1 : 0x0F6B5C;
	case C_PROPIA: return o ? 0xD7B8FF : 0x6A2DA8;
	case C_COMENT: return o ? 0x9AA4B2 : 0x5D6876;
	case C_CADENA: return o ? 0xF0B37E : 0x9A4A00;
	case C_NUMERO: return o ? 0xF29CB2 : 0xA0204A;
	case C_DIRECTIVA: return o ? 0xE5C07B : 0x7A5A00;
	case C_ETIQUETA: return o ? 0x9CC3FF : 0x1F4FA8;
	}
	return UI_TINTA;
}

static int estado_de(int l)
{
	int i, e = 0;

	if (!D || D->len < 0 || l <= 0)
		return 0;
	/* desde la última línea con su estado bien */
	for (i = l; i > 0 && !D->t.ln[i].estado_bien; i--)
		;
	e = i == 0 ? 0 : D->t.ln[i].estado;
	for (; i < l; i++) {
		tramo tr[256];
		int n;

		D->t.ln[i].estado = e;
		D->t.ln[i].estado_bien = 1;
		e = len_colorea(&lenguajes[D->len], D->t.ln[i].t, D->t.ln[i].n, e, tr, 256, &n);
	}
	D->t.ln[l].estado = e;
	D->t.ln[l].estado_bien = 1;
	return e;
}

/* dibuja un trozo (de a a b octetos) de la línea, con los tabuladores en su sitio */
static void pinta_trozo(const tb_linea *ln, int a, int b, int x0, int base, int cara, int falsas, u32 c)
{
	int i = a;

	while (i < b) {
		int j = i;
		char t[1024];
		int k;

		while (j < b && ln->t[j] != '\t' && j - i < 1000)
			j++;
		if (j > i) {
			k = j - i;
			memcpy(t, ln->t + i, (size_t)k);
			t[k] = 0;
			lz_texto(&A.l, cara, tam * 4, falsas, x0 + XC(columna(ln, i)) - D->izq, base, t, c);
		}
		i = j;
		if (i < b && ln->t[i] == '\t')
			i++;
	}
}

static void pinta_editor(void)
{
	lienzo *l = &A.l;
	int vis = lineas_vis(), i, digitos = 1, n, tx;
	tb_pos ea, eb;
	int hay_el = tb_eleccion(&D->t, &ea, &eb);
	char num[16];
	int cm = ap_cara_mono(0), cmn = ap_cara_mono(1);

	for (n = D->t.n; n >= 10; n /= 10)
		digitos++;
	if (digitos < 3)
		digitos = 3;
	gutter = ver_numeros ? (digitos + 2) * ancho_c : ui_esc(8);
	tx = ex + gutter;
	lz_rect(l, ex, ey, ew, eh, ui_t->campo);
	if (ver_numeros) {
		lz_rect(l, ex, ey, gutter - ui_esc(6), eh, UI_FONDO);
		lz_raya_v(l, ex + gutter - ui_esc(6), ey, eh, UI_RAYA);
	}
	if (D->arriba > D->t.n - 1)
		D->arriba = D->t.n - 1;
	if (D->arriba < 0)
		D->arriba = 0;
	for (i = 0; i <= vis && D->arriba + i < D->t.n; i++) {
		int li = D->arriba + i, y = ey + i * alto_l, base = y + alto_l - ui_esc(5) - tam * 96 / 72 / 5;
		tb_linea *ln = &D->t.ln[li];
		int es_cur = li == D->t.cur.l;
		int marca = D->marca && li < D->n_marca ? D->marca[li] : 0;

		/* la línea del cursor: un fondo suave y su número en negrita */
		if (marca == 1 || marca == 2) {
			u32 f = marca == 1 ? (ui_t->oscuro ? 0x4A2328 : 0xFBE3E5) : (ui_t->oscuro ? 0x1E4030 : 0xDFF3E4);

			lz_rect(l, tx - ui_esc(4), y, ew - gutter + ui_esc(4), alto_l, f);
		} else if (marca == 3)
			lz_rect(l, tx - ui_esc(4), y, ew - gutter + ui_esc(4), alto_l, UI_FONDO);
		else if (es_cur && !hay_el)
			lz_rect(l, tx - ui_esc(4), y, ew - gutter + ui_esc(4), alto_l, ui_t->oscuro ? ui_mezcla(ui_t->campo, 0xFFFFFF, 14) : 0xF3F6FA);
		if (ver_numeros) {
			int w;

			fmt(num, sizeof num, "%d", li + 1);
			w = lz_ancho(es_cur ? cmn : cm, tam * 4 * 85 / 100, 0, num);
			lz_texto(l, es_cur ? cmn : cm, tam * 4 * 85 / 100, 0, ex + gutter - ui_esc(14) - w, base, num, es_cur ? UI_TINTA : UI_TINTA_GRIS);
		}
		lz_recorte(l, tx - ui_esc(2), y, ew - gutter + ui_esc(2), alto_l);
		/* lo elegido */
		if (hay_el && li >= ea.l && li <= eb.l) {
			int c0 = li == ea.l ? columna(ln, ea.c) : 0, c1 = li == eb.l ? columna(ln, eb.c) : columna(ln, ln->n) + 1;

			lz_rect(l, tx + XC(c0) - D->izq, y, XC(c1) - XC(c0), alto_l, ui_t->oscuro ? 0x2A4A78 : 0xC9DBF5);
		}
		/* lo encontrado: recuadrado y subrayado */
		if (buscando && q_buscar[0] && (!con_expr || expr_lista)) {
			int desde = 0, a, b, veces = 0;

			while (desde <= ln->n && veces < 200 && busca_en(ln->t, ln->n, desde, &a, &b, NULL)) {
				int x0 = tx + XC(columna(ln, a)) - D->izq, w = XC(columna(ln, b)) - XC(columna(ln, a));

				if (w < 2)
					w = 2;
				lz_rect(l, x0, y + 1, w, alto_l - 2, ui_t->oscuro ? 0x5A4A10 : 0xFFF1B8);
				lz_marco(l, x0, y + 1, w, alto_l - 2, ui_t->oscuro ? 0xE5C07B : 0x8A6A00);
				lz_rect(l, x0, y + alto_l - 3, w, 2, ui_t->oscuro ? 0xE5C07B : 0x8A6A00);
				desde = b > a ? b : a + 1;
				veces++;
			}
		}
		/* el texto, por tramos de color */
		if (D->len >= 0 && !D->marca) {
			tramo tr[512];
			int nt, k, p = 0, e = estado_de(li), e2;

			e2 = len_colorea(&lenguajes[D->len], ln->t, ln->n, e, tr, 512, &nt);
			if (li + 1 < D->t.n && (!D->t.ln[li + 1].estado_bien || D->t.ln[li + 1].estado != e2)) {
				D->t.ln[li + 1].estado = e2;
				D->t.ln[li + 1].estado_bien = 1;
				/* (lo de debajo puede cambiar: que se mire) */
				if (li + 2 < D->t.n)
					D->t.ln[li + 2].estado_bien = 0;
			}
			for (k = 0; k < nt; k++) {
				int c = tr[k].clase, neg = c == C_CLAVE || c == C_TIPO || c == C_ETIQUETA;

				if (tr[k].ini > p)
					pinta_trozo(ln, p, tr[k].ini, tx, base, cm, 0, UI_TINTA);
				pinta_trozo(ln, tr[k].ini, tr[k].fin, tx, base, neg ? cmn : cm, c == C_COMENT ? FALSA_CURSIVA : 0, color_clase(c));
				p = tr[k].fin;
			}
			if (p < ln->n)
				pinta_trozo(ln, p, ln->n, tx, base, cm, 0, UI_TINTA);
		} else
			pinta_trozo(ln, 0, ln->n, tx, base, marca == 3 ? cmn : cm, 0, UI_TINTA);
		/* el cursor: una raya de dos puntos */
		if (es_cur && !A.cuadro && foco_bus < 0) {
			int cx = tx + XC(columna(ln, D->t.cur.c)) - D->izq;

			lz_rect(l, cx - 1, y + ui_esc(2), ui_esc(2) > 1 ? ui_esc(2) : 2, alto_l - ui_esc(4), UI_TINTA);
		}
		lz_sin_recorte(l);
	}
	/* las barras de desplazamiento */
	{
		int ancho_max = 0;

		for (i = 0; i <= vis && D->arriba + i < D->t.n; i++) {
			int w = XC(columna(&D->t.ln[D->arriba + i], D->t.ln[D->arriba + i].n));

			if (w > ancho_max)
				ancho_max = w;
		}
		desp_v.x = ex + ew;
		desp_v.y = ey;
		desp_v.an = UI_DESP;
		desp_v.al = eh;
		desp_v.total = D->t.n + vis - 1;
		desp_v.visto = vis;
		desp_v.pos = D->arriba;
		ui_desp_pinta(l, &desp_v, encima == 900);
		desp_h.x = ex;
		desp_h.y = ey + eh;
		desp_h.an = ew;
		desp_h.al = UI_DESP;
		desp_h.total = (ancho_max > D->izq + ew - gutter ? ancho_max : D->izq + ew - gutter) + ancho_c * 4;
		desp_h.visto = ew - gutter;
		desp_h.pos = D->izq;
		ui_desp_pinta(l, &desp_h, encima == 901);
	}
}

static void zona(int id, int x, int y, int an, int al)
{
	if (n_zn < MAX_ZN) {
		zn[n_zn].id = id;
		zn[n_zn].x = x;
		zn[n_zn].y = y;
		zn[n_zn].an = an;
		zn[n_zn].al = al;
		n_zn++;
	}
}

static void pinta_pestanas(int y)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), x = ui_esc(8), i;

	lz_rect(l, 0, y, l->an, alto_pest, UI_FONDO);
	lz_raya_h(l, 0, y + alto_pest - 1, l->an, UI_RAYA);
	for (i = 0; i < n_docs; i++) {
		char t[200];
		int act = i == activo, w, cw = ui_esc(22);

		fmt(t, sizeof t, "%s%s", cambiado(docs[i]) ? "\xe2\x80\xa2 " : "", docs[i]->titulo);
		w = (act ? lz_ui_ancho_negrita(t) : lz_ui_ancho(t)) + ui_esc(24) + cw;
		if (w > ui_esc(260))
			w = ui_esc(260);
		if (x + w > l->an - ui_esc(40))
			break;
		if (act) {
			lz_redondeado(l, x, y + ui_esc(4), w, alto_pest - ui_esc(4) + ui_esc(6), ui_esc(6), ui_t->campo);
			lz_rect(l, x + ui_esc(10), y + alto_pest - ui_esc(4), w - cw - ui_esc(16), ui_esc(3), UI_ACENTO);
		} else if (encima == Z_PEST + i)
			lz_redondeado(l, x, y + ui_esc(4), w, alto_pest - ui_esc(8), ui_esc(6), UI_ENCIMA);
		lz_recorte(l, x + ui_esc(10), y, w - cw - ui_esc(14), alto_pest);
		if (act)
			lz_ui_negrita(l, x + ui_esc(12), y + (alto_pest - U) / 2 + lz_ui_base() + 1, t, UI_TINTA);
		else
			lz_ui(l, x + ui_esc(12), y + (alto_pest - U) / 2 + lz_ui_base() + 1, t, UI_TINTA);
		lz_sin_recorte(l);
		zona(Z_PEST + i, x, y, w - cw, alto_pest);
		/* la × de cerrar */
		{
			int qx = x + w - cw - ui_esc(4), qy = y + (alto_pest - cw) / 2 + 1;

			if (encima == Z_CIERRA + i)
				lz_redondeado(l, qx, qy, cw, cw, ui_esc(5), UI_PULSADO);
			ap_centrado(l, qx + cw / 2, qy + (cw - U) / 2 + lz_ui_base(), "\xc3\x97", UI_TINTA_GRIS, 0);
			zona(Z_CIERRA + i, qx, qy, cw, cw);
		}
		x += w + ui_esc(4);
	}
	/* «+»: otro texto */
	{
		int cw = alto_pest - ui_esc(10);

		if (encima == Z_NUEVA)
			lz_redondeado(l, x, y + ui_esc(5), cw, cw, ui_esc(6), UI_ENCIMA);
		ap_centrado(l, x + cw / 2, y + ui_esc(5) + (cw - U) / 2 + lz_ui_base(), "+", UI_TINTA, 1);
		zona(Z_NUEVA, x, y + ui_esc(5), cw, cw);
	}
}

static void campo(int id, int x, int y, int an, int al, const char *etiqueta, const char *t, int foco, int cur)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), ew_ = lz_ui_ancho(etiqueta) + ui_esc(10), w;
	char a[256];

	lz_ui(l, x, y + (al - U) / 2 + lz_ui_base(), etiqueta, UI_TINTA);
	x += ew_;
	an -= ew_;
	lz_redondeado(l, x, y, an, al, ui_esc(6), ui_t->campo);
	lz_marco_redondeado(l, x, y, an, al, ui_esc(6), foco ? UI_ACENTO : UI_RAYA_FUERTE);
	if (foco)
		lz_marco_redondeado(l, x + 1, y + 1, an - 2, al - 2, ui_esc(5), UI_ACENTO);
	lz_recorte(l, x + ui_esc(6), y, an - ui_esc(12), al);
	w = lz_texto(l, ap_cara_mono(0), lz_ui_alto() * 3, 0, x + ui_esc(8), y + (al - U) / 2 + lz_ui_base(), t, UI_TINTA);
	if (foco) {
		copia(a, t, (u32)(cur + 1 < (int)sizeof a ? cur + 1 : (int)sizeof a));
		w = lz_ancho(ap_cara_mono(0), lz_ui_alto() * 3, 0, a);
		lz_rect(l, x + ui_esc(8) + w, y + ui_esc(4), 2, al - ui_esc(8), UI_TINTA);
	}
	(void)w;
	lz_sin_recorte(l);
	zona(id, x, y, an, al);
}

static void boton_b(int id, int x, int y, int an, int al, const char *t, int activo_)
{
	ap_boton(&A.l, x, y, an, al, t, AB_NORMAL, encima == id, pulsado == id, 0, activo_);
	zona(id, x, y, an, al);
}

static void pinta_buscar(int y)
{
	lienzo *l = &A.l;
	int h = ui_alto_control(), x = ui_esc(12), an = l->an, w1 = an * 42 / 100, bw = ui_esc(44), g = ui_esc(6);
	char t[120];

	lz_rect(l, 0, y, an, alto_bus, UI_FONDO);
	lz_raya_h(l, 0, y, an, UI_RAYA);
	y += ui_esc(6);
	campo(Z_B_CAMPO, x, y, w1, h, "Buscar", q_buscar, foco_bus == 0, cur_bus[0]);
	x += w1 + g;
	boton_b(Z_B_CAJA, x, y, bw, h, "Aa", con_caja);
	boton_b(Z_B_PALABRA, x + bw + g, y, bw + ui_esc(10), h, "\xe2\x80\x9c\xe2\x80\x9d", con_palabra);
	boton_b(Z_B_EXPR, x + 2 * bw + 2 * g + ui_esc(10), y, bw, h, ".*", con_expr);
	x += 3 * bw + 3 * g + ui_esc(10);
	boton_b(Z_B_ANT, x, y, bw, h, "\xe2\x80\xb9", 0);
	boton_b(Z_B_SIG, x + bw + g, y, bw, h, "\xe2\x80\xba", 0);
	x += 2 * bw + 2 * g + ui_esc(6);
	if (error_expr[0])
		copia(t, error_expr, sizeof t);
	else if (!q_buscar[0])
		t[0] = 0;
	else if (!n_hallados)
		copia(t, "Ninguno", sizeof t);
	else if (hallado_n)
		fmt(t, sizeof t, "%d de %d", hallado_n, n_hallados);
	else
		fmt(t, sizeof t, "%d", n_hallados);
	lz_recorte(l, x, y, an - x - bw - ui_esc(16), h);
	lz_ui(l, x, y + (h - lz_ui_alto()) / 2 + lz_ui_base(), t, error_expr[0] ? UI_TINTA : UI_TINTA_GRIS);
	lz_sin_recorte(l);
	boton_b(Z_B_CIERRA, an - bw - ui_esc(12), y, bw, h, "\xc3\x97", 0);
	if (buscando == 2) {
		y += h + ui_esc(6);
		x = ui_esc(12);
		campo(Z_C_CAMPO, x, y, w1, h, "Cambiar", q_cambiar, foco_bus == 1, cur_bus[1]);
		x += w1 + g;
		boton_b(Z_B_UNO, x, y, ui_esc(130), h, "Reemplazar", 0);
		boton_b(Z_B_TODOS, x + ui_esc(130) + g, y, ui_esc(110), h, "Todos", 0);
		if (con_expr)
			lz_ui(l, x + ui_esc(250) + 2 * g, y + (h - lz_ui_alto()) / 2 + lz_ui_base(), "\\1 a \\9 y &: lo encontrado", UI_TINTA_GRIS);
	}
}

/* ---- la cinta ---- */
#define B(i, t, ic, ay, ro) { .id = (i), .tipo = (t), .icono = (ic), .ayuda = (ay), .rotulo = (ro) }
#define S { .tipo = UB_SEPARA }
static ui_boton c_archivo[] = {
	B(O_NUEVO, UB_BOTON, IC_NUEVO, "Un texto nuevo, en otra pestaña (Ctrl+N)", "Nuevo"),
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir un archivo (Ctrl+O)", "Abrir"),
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G o Ctrl+S)", "Guardar"),
	B(O_GUARDAR_COMO, UB_BOTON, IC_NADA, "Guardar con otro nombre", "Guardar como"),
	B(O_CERRAR, UB_BOTON, IC_NADA, "Cerrar esta pestaña (Ctrl+W)", "Cerrar"),
	S,
	B(O_COMPARAR, UB_BOTON, IC_NADA, "Comparar este texto con otra pestaña o con un archivo", "Comparar"),
	B(O_RECUPERAR, UB_BOTON, IC_RECUPERAR, "Las copias del guardado automático que quedaron", "Recuperar"),
};
static ui_boton c_editar[] = {
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z)", "Deshacer"),
	B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL),
	S,
	B(O_CORTAR, UB_BOTON, IC_CORTAR, "Cortar (Ctrl+X)", NULL),
	B(O_COPIAR, UB_BOTON, IC_COPIAR, "Copiar (Ctrl+C)", NULL),
	B(O_PEGAR, UB_BOTON, IC_PEGAR, "Pegar (Ctrl+V)", "Pegar"),
	B(O_TODO, UB_BOTON, IC_NADA, "Elegirlo todo (Ctrl+A)", "Todo"),
	S,
	B(O_SANGRAR, UB_BOTON, IC_SANGRIA_MAS, "Sangrar las líneas elegidas (Tab)", NULL),
	B(O_DESANGRAR, UB_BOTON, IC_SANGRIA_MENOS, "Quitar la sangría (Mayús+Tab)", NULL),
	B(O_MAYUS, UB_BOTON, IC_NADA, "Lo elegido, en MAYÚSCULAS", "ABC"),
	B(O_MINUS, UB_BOTON, IC_NADA, "Lo elegido, en minúsculas", "abc"),
	B(O_ORDENAR, UB_BOTON, IC_ORDEN_ASC, "Ordenar las líneas elegidas (o todas)", "Ordenar"),
	B(O_ESPACIOS, UB_BOTON, IC_NADA, "Quitar los espacios del final de las líneas", "Espacios del final"),
	S,
	B(O_FECHA, UB_BOTON, IC_NADA, "La fecha y la hora de ahora (F5)", "Fecha y hora"),
	B(O_IR_A, UB_BOTON, IC_NADA, "Ir a una línea (Ctrl+I)", "Ir a"),
};
static ui_boton c_buscar[] = {
	B(O_BUSCAR, UB_BOTON, IC_BUSCAR, "Buscar (Ctrl+F o Ctrl+B)", "Buscar"),
	B(O_REEMPLAZAR, UB_BOTON, IC_NADA, "Buscar y cambiar por otra cosa (Ctrl+H o Ctrl+L)", "Reemplazar"),
	S,
	B(O_ANTERIOR, UB_BOTON, IC_NADA, "El anterior (Mayús+F3)", "Anterior"),
	B(O_SIGUIENTE, UB_BOTON, IC_NADA, "El siguiente (F3)", "Siguiente"),
	S,
	B(O_CAMBIO_ANT, UB_BOTON, IC_NADA, "(En una comparación) el cambio de antes (Mayús+F7)", "Cambio anterior"),
	B(O_CAMBIO_SIG, UB_BOTON, IC_NADA, "(En una comparación) el cambio siguiente (F7)", "Cambio siguiente"),
};
static ui_boton c_ver[] = {
	B(O_NUMEROS, UB_CONMUTA, IC_NUMEROS, "Los números de línea", "Números"),
	{ .id = O_LENGUAJE, .tipo = UB_LISTA, .ayuda = "Los colores de qué lenguaje", .ancho = 140 },
	{ .id = O_SALTOS, .tipo = UB_LISTA, .ayuda = "Los saltos de línea al guardar: LF (Unix, Hispa) o CRLF (Windows)", .ancho = 120 },
	{ .id = O_CODIF, .tipo = UB_LISTA, .ayuda = "Cómo se guardan las letras: UTF-8 o Latin-1 (los de antes)", .ancho = 110 },
	S,
	B(O_LETRA_MENOS, UB_BOTON, IC_NADA, "La letra del texto, más pequeña (Ctrl+rueda)", "Letra \xe2\x88\x92"),
	B(O_LETRA_MAS, UB_BOTON, IC_NADA, "La letra del texto, más grande (Ctrl+rueda)", "Letra +"),
};
static ui_boton rapidos[12] = {
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", NULL),
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z)", NULL),
	B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL),
	B(O_BUSCAR, UB_BOTON, IC_BUSCAR, "Buscar (Ctrl+F)", NULL),
};
#undef B
#undef S
#define NP(a) ((int)(sizeof a / sizeof a[0]))
static ui_pestana pestanas[] = {
	{ "&Archivo", c_archivo, NP(c_archivo) }, { "&Editar", c_editar, NP(c_editar) }, { "&Buscar", c_buscar, NP(c_buscar) }, { "&Ver", c_ver, NP(c_ver) },
};

static void estado_cinta(void)
{
	tb_pos a, b;
	int hay = tb_eleccion(&D->t, &a, &b), k, i;

	for (k = -1; k < A.cinta.n; k++) {
		ui_boton *d = k < 0 ? A.cinta.rapidos : A.cinta.p[k].b;
		int nd = k < 0 ? A.cinta.n_rapidos : A.cinta.p[k].n;

		for (i = 0; i < nd; i++)
			switch (d[i].id) {
			case O_DESHACER: d[i].apagado = !tb_se_deshace(&D->t); break;
			case O_REHACER: d[i].apagado = !tb_se_rehace(&D->t); break;
			case O_CORTAR: d[i].apagado = !hay || D->solo_leer; break;
			case O_COPIAR: d[i].apagado = !hay; break;
			case O_MAYUS:
			case O_MINUS: d[i].apagado = !hay || D->solo_leer; break;
			case O_GUARDAR: d[i].apagado = D->solo_leer && D->ruta[0]; break;
			case O_CAMBIO_ANT:
			case O_CAMBIO_SIG: d[i].apagado = !D->marca; break;
			case O_NUMEROS: d[i].activo = ver_numeros; break;
			case O_LENGUAJE: copia(d[i].texto, D->len >= 0 ? lenguajes[D->len].nombre : "Texto", sizeof d[i].texto); break;
			case O_SALTOS: copia(d[i].texto, D->crlf ? "CRLF (Windows)" : "LF (Unix)", sizeof d[i].texto); break;
			case O_CODIF: copia(d[i].texto, D->latin1 ? "Latin-1" : D->bom ? "UTF-8 con BOM" : "UTF-8", sizeof d[i].texto); break;
			case O_RECUPERAR: d[i].apagado = 0; break;
			}
	}
}

static void pinta(void)
{
	lienzo *l = &A.l;
	int y0, U = lz_ui_alto();
	char est[300];

	lz_sin_recorte(l);
	lz_rect(l, 0, 0, l->an, l->al, ui_t->fondo2);
	n_zn = 0;
	medidas();
	estado_cinta();
	y0 = ap_cinta_pinta();
	alto_pest = U + ui_esc(16);
	ty_pest = y0;
	pinta_pestanas(y0);
	alto_bus = buscando ? (buscando == 2 ? 2 : 1) * (ui_alto_control() + ui_esc(6)) + ui_esc(6) : 0;
	ex = 0;
	ey = y0 + alto_pest;
	ew = l->an - UI_DESP;
	eh = l->al - ap_estado_alto() - alto_bus - ey - UI_DESP;
	pinta_editor();
	by_bus = l->al - ap_estado_alto() - alto_bus;
	if (buscando)
		pinta_buscar(by_bus);
	{
		tb_linea *ln = &D->t.ln[D->t.cur.l];
		tb_pos a, b;
		char el[80] = "";

		if (tb_eleccion(&D->t, &a, &b)) {
			int letras = 0, li;

			for (li = a.l; li <= b.l; li++) {
				int c0 = li == a.l ? a.c : 0, c1 = li == b.l ? b.c : D->t.ln[li].n;

				letras += tb_letras(D->t.ln[li].t + c0, c1 - c0) + (li < b.l);
			}
			fmt(el, sizeof el, "  \xc2\xb7  %d elegidas", letras);
		}
		fmt(est, sizeof est, "Lín %d, col %d%s|%d líneas  \xc2\xb7  %s  \xc2\xb7  %s  \xc2\xb7  %s%s", D->t.cur.l + 1, columna(ln, D->t.cur.c) + 1, el, D->t.n,
		    D->latin1 ? "Latin-1" : "UTF-8", D->crlf ? "CRLF" : "LF", D->len >= 0 ? lenguajes[D->len].nombre : "Texto", D->solo_leer ? "  \xc2\xb7  solo leer" : "");
	}
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
}

/* ---- los cuadros: abrir, guardar como, ir a, comparar ---- */
static ah_dialogo dlg;
static const char *const EXT_TODOS[] = { "", "TXT MD LOG CSV INI CFG", "C H CPP HPP CAS PY JS HTML HTM CSS BAT SH ASM S BAS LUA JSON XML" };
static const char *const TIPOS = "Todos los archivos|Textos (TXT, MD, LOG, CSV, INI)|Programas (C, CAS, PY, JS, HTML, CSS...)";
static int dlg_modo;		/* 0 abrir, 1 guardar como, 2 comparar con un archivo */
static int orden_luego;		/* (tras guardar como: cerrar, salir) */

static void dlg_abre(void);

static void al_dlg(int id)
{
	int r = ah_cerrado(&dlg, id);

	if (r == 2) {
		dlg_abre();
		return;
	}
	if (r != 1) {
		orden_luego = 0;
		return;
	}
	if (dlg_modo == 0)
		abre(dlg.ruta);
	else if (dlg_modo == 1) {
		if (guarda_en(D, dlg.ruta)) {
			pon_activo(activo);
			if (orden_luego) {
				int o = orden_luego;

				orden_luego = 0;
				if (o == O_CERRAR) {
					extern void bloc_cierra_activo(int sin_preguntar);

					bloc_cierra_activo(1);
				} else if (o == -1)
					A.sale = 1;
			}
		}
	} else {
		documento *o = doc_nuevo(), *base = D, *c;

		if (!o)
			return;
		if (!abre_en(o, dlg.ruta)) {
			tb_suelta(&o->t);
			free(o);
			n_docs--;
			return;
		}
		n_docs--;	/* (el archivo no se queda en una pestaña) */
		c = compara(base, o);
		tb_suelta(&o->t);
		free(o);
		if (c)
			pon_activo(n_docs - 1);
	}
}

static void al_cambiar_dlg(void)
{
	if (ah_cambia(&dlg))
		A.sucio = 1;
}

static void dlg_abre(void)
{
	ap_cuadro_abre(ah_cuadro(&dlg), al_dlg);
	A.al_cambiar = al_cambiar_dlg;
	if (dlg.guardar)
		{
			/* el foco, en el nombre, todo elegido: lo que se escribe lo sustituye */
			int k;

			for (k = 0; k < dlg.q.n; k++)
				if (dlg.q.c[k].tipo == UC_CAMPO) {
					dlg.q.foco = k;
					dlg.q.c[k].ancla = 0;
					dlg.q.c[k].cursor = (int)utf8_cuenta(dlg.q.c[k].valor, largo(dlg.q.c[k].valor));
				}
		}
}

static void pide_archivo(int modo)
{
	memset(&dlg, 0, sizeof dlg);
	dlg_modo = modo;
	dlg.guardar = modo == 1;
	dlg.titulo = modo == 0 ? "Abrir" : modo == 1 ? "Guardar como" : "Comparar con un archivo";
	dlg.tipos = TIPOS;
	dlg.exts = EXT_TODOS;
	if (D->ruta[0]) {
		const char *s = sin_carpeta(D->ruta);

		copia(dlg.carpeta, D->ruta, sizeof dlg.carpeta);
		if (s > D->ruta)
			dlg.carpeta[s - D->ruta - 1] = 0;
		if (modo == 1)
			copia(dlg.nombre, s, sizeof dlg.nombre);
	} else if (modo == 1)
		copia(dlg.nombre, "nota.txt", sizeof dlg.nombre);
	dlg_abre();
}

static void guarda(int luego)
{
	if (D->solo_leer && !D->ruta[0]) {
		D->solo_leer = 0;	/* (una comparación se puede guardar como texto) */
		free(D->marca);
		D->marca = NULL;
	}
	if (!D->ruta[0]) {
		orden_luego = luego;
		pide_archivo(1);
		return;
	}
	if (guarda_en(D, D->ruta)) {
		pon_activo(activo);
		if (luego == O_CERRAR) {
			extern void bloc_cierra_activo(int sin_preguntar);

			bloc_cierra_activo(1);
		} else if (luego == -1)
			A.sale = 1;
	}
}

static ui_control ir_c[4];
static ui_cuadro ir_q;

static void al_ir(int id)
{
	int n = atoi(ir_c[1].valor);

	if (id != 1 || n < 1)
		return;
	if (n > D->t.n)
		n = D->t.n;
	D->t.cur.l = D->t.ancla.l = n - 1;
	D->t.cur.c = D->t.ancla.c = 0;
	tb_corta(&D->t);
	al_cursor();
}

static void cuadro_ir(void)
{
	int H = ui_alto_control(), U = lz_ui_alto(), an = ui_esc(360);

	memset(ir_c, 0, sizeof ir_c);
	memset(&ir_q, 0, sizeof ir_q);
	ir_c[0].tipo = UC_ROTULO;
	ir_c[0].x = ui_esc(16);
	ir_c[0].y = ui_esc(14) + (H - U) / 2;
	ir_c[0].rotulo = "&Línea:";
	ir_c[1].tipo = UC_CAMPO;
	ir_c[1].id = 2;
	ir_c[1].x = ui_esc(100);
	ir_c[1].y = ui_esc(14);
	ir_c[1].an = an - ui_esc(116);
	fmt(ir_c[1].valor, sizeof ir_c[1].valor, "%d", D->t.cur.l + 1);
	ir_c[2].tipo = UC_BOTON;
	ir_c[2].id = 1;
	ir_c[2].x = an - ui_esc(16) - 2 * ui_esc(100) - ui_esc(10);
	ir_c[2].y = ui_esc(26) + H;
	ir_c[2].an = ui_esc(100);
	ir_c[2].rotulo = "&Ir";
	ir_c[2].principal = 1;
	ir_c[3].tipo = UC_BOTON;
	ir_c[3].id = 0;
	ir_c[3].x = an - ui_esc(16) - ui_esc(100);
	ir_c[3].y = ui_esc(26) + H;
	ir_c[3].an = ui_esc(100);
	ir_c[3].rotulo = "Cancelar";
	ir_c[3].cancela = 1;
	ir_q.titulo = "Ir a una línea";
	ir_q.an = an;
	ir_q.al = ui_esc(40) + 2 * H;
	ir_q.c = ir_c;
	ir_q.n = 4;
	ap_cuadro_abre(&ir_q, al_ir);
	ir_c[1].ancla = 0;
}

static int cmp_otras[MAX_DOCS], n_cmp_otras;

static void menu_comparar(void)
{
	char t[3000];
	int i;
	ui_boton *b = ui_cinta_boton(&A.cinta, O_COMPARAR);

	copia(t, "Con un archivo…", sizeof t);
	n_cmp_otras = 0;
	for (i = 0; i < n_docs; i++)
		if (i != activo && !docs[i]->marca) {
			char x[200];

			fmt(x, sizeof x, "|Con «%s»", docs[i]->titulo);
			anade(t, x, sizeof t);
			cmp_otras[n_cmp_otras++] = i;
		}
	if (!n_cmp_otras)
		pide_archivo(2);
	else
		so_menu(A.v, b && b->an ? b->x : ui_esc(20), b && b->an ? b->y + b->al : ui_esc(60), t, 0, 0x6300);
}

/* ---- cerrar ---- */
static void doc_suelta(int i)
{
	documento *d = docs[i];

	quita_copia(d);
	tb_suelta(&d->t);
	free(d->marca);
	free(d);
	memmove(&docs[i], &docs[i + 1], (size_t)(n_docs - i - 1) * sizeof docs[0]);
	n_docs--;
}

static int saliendo;
static void sigue_saliendo(void);

void bloc_cierra_activo(int sin_preguntar);

static void al_pregunta_cerrar(int r)
{
	if (r == 0)
		guarda(saliendo ? -1 : O_CERRAR);
	else if (r == 1) {
		D->v_guardada = D->t.version;	/* (no: se tira) */
		bloc_cierra_activo(1);
	} else
		saliendo = 0;
}

void bloc_cierra_activo(int sin_preguntar)
{
	if (!sin_preguntar && cambiado(D)) {
		char t[400];

		fmt(t, sizeof t, "«%s» tiene cambios sin guardar. ¿Guardarlos?", D->titulo);
		ap_pregunta("Cerrar", t, "&Guardar|&No guardar|Cancelar", al_pregunta_cerrar);
		return;
	}
	dice("bloc: cerrada la pestaña %s", D->titulo);
	doc_suelta(activo);
	if (!n_docs) {
		if (saliendo) {
			A.sale = 1;
			return;
		}
		doc_nuevo();
	}
	pon_activo(activo >= n_docs ? n_docs - 1 : activo);
	if (saliendo)
		sigue_saliendo();
}

/* salir: los que tienen cambios, uno a uno */
static void sigue_saliendo(void)
{
	int i;

	for (i = 0; i < n_docs; i++)
		if (cambiado(docs[i])) {
			pon_activo(i);
			bloc_cierra_activo(0);
			return;
		}
	A.sale = 1;
}

/* ---- editar ---- */
static void cambio(void)
{
	D->ms_cambio = ap_ms();
	if (!D->ms_primero)
		D->ms_primero = D->ms_cambio;
	al_cursor();
	if (buscando)
		cuenta_hallados();
	pon_activo(activo);
}

static void escribe(const char *s, size_t n)
{
	if (D->solo_leer) {
		avisa("Es una comparación: solo para leer (Guardar como, para tenerla en un archivo)");
		return;
	}
	tb_escribe(&D->t, s, n);
	cambio();
}

static void copia_eleccion(int cortar)
{
	tb_pos a, b;
	char *s;

	if (!tb_eleccion(&D->t, &a, &b))
		return;
	s = tb_trozo(&D->t, a, b);
	if (s) {
		so_al_portapapeles(s, largo(s));
		free(s);
	}
	if (cortar && !D->solo_leer) {
		tb_corta(&D->t);
		tb_escribe(&D->t, NULL, 0);
		tb_corta(&D->t);
		cambio();
	}
}

static void pega(void)
{
	u32 n;
	char *s = so_del_portapapeles(&n), *d;
	u32 i, k = 0;

	if (!s)
		return;
	/* (los \r de Windows, fuera) */
	d = s;
	for (i = 0; i < n; i++)
		if (s[i] != '\r' || (i + 1 < n && s[i + 1] != '\n' && (s[i] = '\n')))
			d[k++] = s[i];
	tb_corta(&D->t);
	escribe(d, k);
	tb_corta(&D->t);
	so_suelta(s);
}

/* las líneas de lo elegido (o la del cursor) */
static void lineas_eleccion(int *a, int *b)
{
	tb_pos x, y;

	if (tb_eleccion(&D->t, &x, &y)) {
		*a = x.l;
		*b = y.c == 0 && y.l > x.l ? y.l - 1 : y.l;
	} else
		*a = *b = D->t.cur.l;
}

static void sangra(int quitar)
{
	int a, b, l;

	if (D->solo_leer)
		return;
	lineas_eleccion(&a, &b);
	tb_corta(&D->t);
	for (l = a; l <= b; l++) {
		tb_pos p = { l, 0 };

		if (!quitar)
			tb_inserta(&D->t, p, "\t", 1);
		else {
			tb_linea *ln = &D->t.ln[l];
			int k = 0;

			if (ln->n && ln->t[0] == '\t')
				k = 1;
			else
				while (k < ln->n && k < tabulador && ln->t[k] == ' ')
					k++;
			if (k) {
				tb_pos q = { l, k };

				tb_quita(&D->t, p, q);
			}
		}
		D->t.juntar = 0;
	}
	tb_corta(&D->t);
	D->t.ancla.l = a;
	D->t.ancla.c = 0;
	D->t.cur.l = b;
	D->t.cur.c = D->t.ln[b].n;
	cambio();
}

static void caja(int mayus)
{
	tb_pos a, b;
	char *s;
	bufer o = { 0 };
	u32 i = 0, n;

	if (D->solo_leer || !tb_eleccion(&D->t, &a, &b))
		return;
	s = tb_trozo(&D->t, a, b);
	if (!s)
		return;
	n = largo(s);
	while (i < n) {
		u32 c;

		i += (u32)utf8_lee((const u8 *)s + i, n - i, &c);
		buf_u32(&o, mayus ? mayuscula(c) : minuscula(c));
	}
	tb_corta(&D->t);
	tb_escribe(&D->t, (char *)o.d, o.n);
	D->t.ancla = a;
	tb_corta(&D->t);
	free(s);
	buf_suelta(&o);
	cambio();
}

static int cmp_lineas(const void *x, const void *y)
{
	return strcoll(*(char *const *)x, *(char *const *)y);
}

static void ordena(void)
{
	int a, b, l, n;
	char **v;
	bufer o = { 0 };
	tb_pos p0, p1;

	if (D->solo_leer)
		return;
	lineas_eleccion(&a, &b);
	if (a == b) {
		a = 0;
		b = D->t.n - 1;
	}
	n = b - a + 1;
	v = malloc(sizeof *v * (size_t)n);
	if (!v)
		return;
	for (l = a; l <= b; l++)
		v[l - a] = D->t.ln[l].t;
	qsort(v, (size_t)n, sizeof *v, cmp_lineas);
	for (l = 0; l < n; l++) {
		buf_txt(&o, v[l]);
		if (l + 1 < n)
			buf_c(&o, '\n');
	}
	free(v);
	p0.l = a;
	p0.c = 0;
	p1.l = b;
	p1.c = D->t.ln[b].n;
	tb_corta(&D->t);
	D->t.ancla = p0;
	D->t.cur = p1;
	tb_escribe(&D->t, o.d ? (char *)o.d : "", o.n);
	tb_corta(&D->t);
	buf_suelta(&o);
	avisa("Ordenadas %d líneas", n);
	cambio();
}

static void quita_espacios(void)
{
	int l, n = 0;

	if (D->solo_leer)
		return;
	tb_corta(&D->t);
	for (l = 0; l < D->t.n; l++) {
		tb_linea *ln = &D->t.ln[l];
		int k = ln->n;

		while (k > 0 && (ln->t[k - 1] == ' ' || ln->t[k - 1] == '\t'))
			k--;
		if (k < ln->n) {
			tb_pos a = { l, k }, b = { l, ln->n };

			tb_quita(&D->t, a, b);
			n++;
		}
	}
	tb_corta(&D->t);
	if (D->t.cur.c > D->t.ln[D->t.cur.l].n)
		D->t.cur.c = D->t.ln[D->t.cur.l].n;
	D->t.ancla = D->t.cur;
	avisa("Espacios del final quitados de %d líneas", n);
	cambio();
}

static void fecha(void)
{
	struct tm m;
	char t[80];
	static const char *const ms[12] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };

	ap_local(ap_ahora(), &m);
	fmt(t, sizeof t, "%02d:%02d %d de %s de %d", m.tm_hour, m.tm_min, m.tm_mday, ms[m.tm_mon], m.tm_year + 1900);
	tb_corta(&D->t);
	escribe(t, largo(t));
	tb_corta(&D->t);
}

static void abre_buscar(int con_cambiar)
{
	tb_pos a, b;

	buscando = con_cambiar ? 2 : (buscando ? buscando : 1);
	foco_bus = 0;
	if (tb_eleccion(&D->t, &a, &b) && a.l == b.l && b.c - a.c < (int)sizeof q_buscar - 1) {
		memcpy(q_buscar, D->t.ln[a.l].t + a.c, (size_t)(b.c - a.c));
		q_buscar[b.c - a.c] = 0;
		prepara_expr();
	}
	cur_bus[0] = (int)largo(q_buscar);
	cur_bus[1] = (int)largo(q_cambiar);
	cuenta_hallados();
	A.sucio = 1;
}

static void menu_lista(int id)
{
	ui_boton *b = ui_cinta_boton(&A.cinta, id);
	int x = b && b->an ? b->x : ui_esc(20), y = b && b->an ? b->y + b->al : ui_esc(60);

	if (id == O_LENGUAJE) {
		char t[2000];
		int i;

		copia(t, "Texto (sin colores)", sizeof t);
		for (i = 0; i < n_lenguajes; i++) {
			anade(t, "|", sizeof t);
			anade(t, lenguajes[i].nombre, sizeof t);
		}
		so_menu(A.v, x, y, t, 0, 0x6400);
	} else if (id == O_SALTOS)
		so_menu(A.v, x, y, "LF (Unix, Hispa, Linux, Mac)|CRLF (Windows)", 0, 0x6401);
	else if (id == O_CODIF)
		so_menu(A.v, x, y, "UTF-8|UTF-8 con BOM|Latin-1 (Windows-1252)", 0, 0x6402);
}

static void orden(int o)
{
	switch (o) {
	case O_NUEVO:
		if (doc_nuevo())
			pon_activo(n_docs - 1);
		break;
	case O_ABRIR: pide_archivo(0); break;
	case O_GUARDAR: guarda(0); break;
	case O_GUARDAR_COMO:
		if (D->marca) {
			D->solo_leer = 0;
			free(D->marca);
			D->marca = NULL;
		}
		pide_archivo(1);
		break;
	case O_CERRAR: bloc_cierra_activo(0); break;
	case O_COMPARAR: menu_comparar(); break;
	case O_RECUPERAR:
		ofrece_copias();
		if (!n_rec)
			avisa("No hay copias que recuperar");
		break;
	case O_DESHACER:
		if (tb_deshace(&D->t))
			cambio();
		break;
	case O_REHACER:
		if (tb_rehace(&D->t))
			cambio();
		break;
	case O_CORTAR: copia_eleccion(1); break;
	case O_COPIAR: copia_eleccion(0); break;
	case O_PEGAR: pega(); break;
	case O_TODO:
		D->t.ancla.l = D->t.ancla.c = 0;
		D->t.cur.l = D->t.n - 1;
		D->t.cur.c = D->t.ln[D->t.n - 1].n;
		break;
	case O_IR_A: cuadro_ir(); break;
	case O_FECHA: fecha(); break;
	case O_SANGRAR: sangra(0); break;
	case O_DESANGRAR: sangra(1); break;
	case O_MAYUS: caja(1); break;
	case O_MINUS: caja(0); break;
	case O_ORDENAR: ordena(); break;
	case O_ESPACIOS: quita_espacios(); break;
	case O_BUSCAR: abre_buscar(0); break;
	case O_REEMPLAZAR: abre_buscar(1); break;
	case O_SIGUIENTE: busca_sig(0); break;
	case O_ANTERIOR: busca_sig(1); break;
	case O_CAMBIO_SIG: cambio_sig(0); break;
	case O_CAMBIO_ANT: cambio_sig(1); break;
	case O_NUMEROS: ver_numeros = !ver_numeros; break;
	case O_LENGUAJE:
	case O_SALTOS:
	case O_CODIF: menu_lista(o); break;
	case O_LETRA_MAS:
	case O_LETRA_MENOS:
		tam += o == O_LETRA_MAS ? 2 : -2;
		if (tam < 8)
			tam = 8;
		if (tam > 40)
			tam = 40;
		avisa("Letra del texto: %d puntos", tam);
		break;
	default:
		ap_orden_comun(o);
		break;
	}
	A.sucio = 1;
}

/* ---- el ratón ---- */
static tb_pos pos_en(int x, int y)
{
	tb_pos p;
	int l = D->arriba + (y - ey) / alto_l, col;

	if (l < 0)
		l = 0;
	if (l >= D->t.n)
		l = D->t.n - 1;
	p.l = l;
	col = (int)(((long)(x - ex - gutter + D->izq) * 100 + ancho100 / 2) / ancho100);
	if (col < 0)
		col = 0;
	p.c = octeto_en_columna(&D->t.ln[l], col);
	return p;
}

static int zona_en(int x, int y)
{
	int i;

	for (i = n_zn - 1; i >= 0; i--)
		if (ap_en(x, y, zn[i].x, zn[i].y, zn[i].an, zn[i].al))
			return zn[i].id;
	if (ap_en(x, y, desp_v.x, desp_v.y, desp_v.an, desp_v.al))
		return 900;
	if (ap_en(x, y, desp_h.x, desp_h.y, desp_h.an, desp_h.al))
		return 901;
	return -1;
}

static void pulsa_zona(int z)
{
	if (z >= Z_PEST && z < Z_PEST + MAX_DOCS) {
		pon_activo(z - Z_PEST);
		if (buscando)
			cuenta_hallados();
	} else if (z >= Z_CIERRA && z < Z_CIERRA + MAX_DOCS) {
		pon_activo(z - Z_CIERRA);
		bloc_cierra_activo(0);
	} else
		switch (z) {
		case Z_NUEVA: orden(O_NUEVO); break;
		case Z_B_CAMPO: foco_bus = 0; break;
		case Z_C_CAMPO: foco_bus = 1; break;
		case Z_B_CAJA: con_caja = !con_caja; prepara_expr(); cuenta_hallados(); break;
		case Z_B_PALABRA: con_palabra = !con_palabra; cuenta_hallados(); break;
		case Z_B_EXPR: con_expr = !con_expr; prepara_expr(); cuenta_hallados(); break;
		case Z_B_ANT: busca_sig(1); break;
		case Z_B_SIG: busca_sig(0); break;
		case Z_B_UNO: reemplaza_uno(); break;
		case Z_B_TODOS: reemplaza_todos(); break;
		case Z_B_CIERRA: buscando = 0; foco_bus = -1; break;
		}
	A.sucio = 1;
}

static void raton(const so_suceso *s)
{
	int id, z;

	if (arrastra_desp) {
		if (s->clase == SO_MUEVE && (s->botones & SO_BOTON_IZQ)) {
			if (arrastra_desp == 1)
				D->arriba = ui_desp_arrastra(&desp_v, arr_pos0, arr_de, s->y);
			else
				D->izq = ui_desp_arrastra(&desp_h, arr_pos0, arr_de, s->x);
			A.sucio = 1;
		} else if (s->clase == SO_SUBE)
			arrastra_desp = 0;
		return;
	}
	if (arrastra) {
		if (s->clase == SO_MUEVE) {
			D->t.cur = pos_en(s->x, s->y);
			al_cursor();
			A.sucio = 1;
		} else if (s->clase == SO_SUBE)
			arrastra = 0;
		return;
	}
	if (ap_raton_cinta(s, &id)) {
		if (id == AP_AYUDA)
			ap_aviso_cuadro("Las teclas del Bloc de notas", "Ctrl+N nuevo, Ctrl+O abrir, Ctrl+G (o Ctrl+S) guardar, Ctrl+W cerrar la pestaña, Ctrl+Tab la pestaña siguiente.\nCtrl+Z deshacer, Ctrl+Y rehacer, Ctrl+X Ctrl+C Ctrl+V, Ctrl+A todo, Tab y Mayús+Tab sangrar las líneas elegidas.\nCtrl+F (o Ctrl+B) buscar, Ctrl+H (o Ctrl+L) reemplazar, F3 y Mayús+F3 el siguiente y el anterior, Ctrl+I ir a una línea, F5 la fecha y la hora, F7 el cambio siguiente de una comparación.\nCtrl+rueda: la letra del texto. Se guarda una copia sola cada pocos segundos: si se va la luz, se recupera.");
		else if (id >= 0)
			orden(id);
		return;
	}
	z = zona_en(s->x, s->y);
	if (s->clase == SO_MUEVE) {
		if (z != encima) {
			encima = z;
			A.sucio = 1;
		}
		return;
	}
	if (s->clase == SO_BAJA && (s->botones & SO_BOTON_IZQ)) {
		if (z == 900 || z == 901) {
			ui_desp *d = z == 900 ? &desp_v : &desp_h;
			int q = ui_desp_en(d, s->x, s->y), *pos = z == 900 ? &D->arriba : &D->izq, paso = z == 900 ? 1 : ancho_c * 4;

			if (q == 5) {
				arrastra_desp = z == 900 ? 1 : 2;
				arr_de = z == 900 ? s->y : s->x;
				arr_pos0 = *pos;
			} else if (q == 1 || q == 3)
				*pos -= q == 1 ? paso : d->visto;
			else if (q == 2 || q == 4)
				*pos += q == 2 ? paso : d->visto;
			if (*pos < 0)
				*pos = 0;
			A.sucio = 1;
			return;
		}
		if (z >= 0) {
			pulsado = z;
			if (z == Z_B_CAMPO || z == Z_C_CAMPO)
				pulsa_zona(z);
			A.sucio = 1;
			return;
		}
		if (ap_en(s->x, s->y, ex, ey, ew, eh)) {
			tb_pos p = pos_en(s->x, s->y);

			foco_bus = -1;
			tb_corta(&D->t);
			if (s->veces == 2) {
				/* la palabra */
				D->t.ancla = tb_palabra_ant(&D->t, (tb_pos){ p.l, tb_sig(&D->t, p.l, p.c) });
				if (D->t.ancla.l != p.l)
					D->t.ancla = p;
				D->t.cur = p;
				while (D->t.cur.c < D->t.ln[p.l].n) {
					u32 c;

					utf8_lee((const u8 *)D->t.ln[p.l].t + D->t.cur.c, (u32)(D->t.ln[p.l].n - D->t.cur.c), &c);
					if (!tb_es_de_palabra(c))
						break;
					D->t.cur.c = tb_sig(&D->t, p.l, D->t.cur.c);
				}
			} else if (s->veces >= 3) {
				D->t.ancla.l = p.l;
				D->t.ancla.c = 0;
				D->t.cur.l = p.l + 1 < D->t.n ? p.l + 1 : p.l;
				D->t.cur.c = p.l + 1 < D->t.n ? 0 : D->t.ln[p.l].n;
			} else {
				D->t.cur = p;
				if (!(s->mods & SO_CON_MAYUS))
					D->t.ancla = p;
				arrastra = 1;
			}
			if (buscando)
				cuenta_hallados();
			A.sucio = 1;
		}
		return;
	}
	if (s->clase == SO_SUBE) {
		if (pulsado >= 0 && pulsado == z && z != Z_B_CAMPO && z != Z_C_CAMPO)
			pulsa_zona(z);
		pulsado = -1;
		A.sucio = 1;
	}
}

/* ---- el teclado ---- */
static void tecla_campo(u32 t, const so_suceso *s)
{
	char *q = foco_bus == 0 ? q_buscar : q_cambiar;
	int *c = &cur_bus[foco_bus], n = (int)largo(q);

	if (*c > n)
		*c = n;
	if (t == SO_RETROCESO) {
		if (*c > 0) {
			int k = *c - 1;

			while (k > 0 && ((u8)q[k] & 0xC0) == 0x80)
				k--;
			memmove(q + k, q + *c, (size_t)(n - *c + 1));
			*c = k;
		}
	} else if (t == SO_T_SUPR) {
		if (*c < n) {
			int k = *c + 1;

			while (k < n && ((u8)q[k] & 0xC0) == 0x80)
				k++;
			memmove(q + *c, q + k, (size_t)(n - k + 1));
		}
	} else if (t == SO_T_IZQUIERDA) {
		while (*c > 0 && ((u8)q[--*c] & 0xC0) == 0x80)
			;
	} else if (t == SO_T_DERECHA) {
		if (*c < n)
			for ((*c)++; *c < n && ((u8)q[*c] & 0xC0) == 0x80; (*c)++)
				;
	} else if (t == SO_T_INICIO)
		*c = 0;
	else if (t == SO_T_FIN)
		*c = n;
	else if (t == 18) {
		/* Ctrl+R: las expresiones regulares, sí o no */
		con_expr = !con_expr;
		avisa(con_expr ? "Con expresiones regulares (\\1 a \\9 y & al reemplazar)" : "Sin expresiones regulares");
	} else if (t == SO_INTRO) {
		if (foco_bus == 1 && (s->mods & SO_CON_CONTROL))
			reemplaza_todos();
		else if (foco_bus == 1)
			reemplaza_uno();
		else
			busca_sig((s->mods & SO_CON_MAYUS) != 0);
		return;
	} else if (t == SO_TAB) {
		foco_bus = buscando == 2 ? !foco_bus : 0;
	} else if (t == SO_ESC) {
		buscando = 0;
		foco_bus = -1;
	} else if (t >= 0x20 && t < SO_T_BASE) {
		char b[8];
		int k = utf8_pon(t, b);

		if (n + k < 250) {
			memmove(q + *c + k, q + *c, (size_t)(n - *c + 1));
			memcpy(q + *c, b, (size_t)k);
			*c += k;
		}
	} else
		return;
	if (foco_bus == 0 || t == SO_ESC) {
		prepara_expr();
		cuenta_hallados();
		/* buscar mientras se escribe: el primero desde donde se estaba */
		if (q_buscar[0] && t != SO_ESC && t != SO_TAB && (t >= 0x20 || t == SO_RETROCESO || t == SO_T_SUPR) && (!con_expr || expr_lista)) {
			tb_pos a, b;

			if (tb_eleccion(&D->t, &a, &b))
				D->t.cur = D->t.ancla = a;
			busca_sig(0);
		}
	}
	A.sucio = 1;
}

static void mueve(tb_pos p, int extiende)
{
	D->t.cur = p;
	if (!extiende)
		D->t.ancla = p;
	tb_corta(&D->t);
	al_cursor();
	A.sucio = 1;
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;
	int ext = (s->mods & SO_CON_MAYUS) != 0, ctrl = (s->mods & SO_CON_CONTROL) != 0;
	tb_texto *x = &D->t;
	tb_pos p = x->cur;

	/* Ctrl+Tab: el texto siguiente (no la pestaña de la cinta) */
	if (t == SO_T_CTRL_TAB || (t == SO_TAB && ctrl)) {
		pon_activo((activo + (ext ? n_docs - 1 : 1)) % n_docs);
		return;
	}
	if (t >= SO_T_ALT && t < SO_T_ALT + 26) {
		ap_tecla_cinta(s);
		return;
	}
	if (t == SO_T_F10) {
		ap_tecla_cinta(s);
		return;
	}
	if (t == SO_T_F1) {
		so_suceso a = { .clase = SO_NADA };
		int id;

		(void)a;
		(void)id;
		ap_aviso_cuadro("Las teclas del Bloc de notas", "Ctrl+N nuevo, Ctrl+O abrir, Ctrl+G (o Ctrl+S) guardar, Ctrl+W cerrar la pestaña, Ctrl+Tab la pestaña siguiente.\nCtrl+Z deshacer, Ctrl+Y rehacer, Ctrl+X Ctrl+C Ctrl+V, Ctrl+A todo, Tab y Mayús+Tab sangrar las líneas elegidas.\nCtrl+F (o Ctrl+B) buscar, Ctrl+H (o Ctrl+L) reemplazar, F3 y Mayús+F3 el siguiente y el anterior, Ctrl+I ir a una línea, F5 la fecha y la hora, F7 el cambio siguiente de una comparación.\nCtrl+rueda: la letra del texto. Se guarda una copia sola cada pocos segundos: si se va la luz, se recupera.");
		return;
	}
	if (t == SO_T_F3) {
		busca_sig(ext);
		return;
	}
	if (t == SO_T_F5) {
		orden(O_FECHA);
		return;
	}
	if (t == SO_T_F7) {
		cambio_sig(ext);
		return;
	}
	if (ctrl && t < 32) {
		switch (t + 'a' - 1) {
		case 'n': case 'u': orden(O_NUEVO); return;
		case 'o': orden(O_ABRIR); return;
		case 'g': case 's': orden(O_GUARDAR); return;
		case 'w': orden(O_CERRAR); return;
		case 'z': orden(O_DESHACER); return;
		case 'y': orden(O_REHACER); return;
		case 'x': orden(O_CORTAR); return;
		case 'c': orden(O_COPIAR); return;
		case 'v': orden(O_PEGAR); return;
		case 'a': case 'e': orden(O_TODO); return;
		case 'f': case 'b': orden(O_BUSCAR); return;
		case 'h': case 'l': orden(O_REEMPLAZAR); return;
		case 'i': orden(O_IR_A); return;
		}
	}
	if (buscando && foco_bus >= 0) {
		tecla_campo(t, s);
		return;
	}
	switch (t) {
	case SO_T_IZQUIERDA:
		if (!ext && tb_eleccion(x, &p, &p)) {
			tb_pos a, b;

			tb_eleccion(x, &a, &b);
			mueve(a, 0);
			return;
		}
		p = x->cur;
		if (ctrl)
			p = tb_palabra_ant(x, p);
		else if (p.c > 0)
			p.c = tb_ant(x, p.l, p.c);
		else if (p.l > 0) {
			p.l--;
			p.c = x->ln[p.l].n;
		}
		x->col_x = -1;
		mueve(p, ext);
		return;
	case SO_T_DERECHA:
		if (!ext && tb_compara(x->cur, x->ancla)) {
			tb_pos a, b;

			tb_eleccion(x, &a, &b);
			mueve(b, 0);
			return;
		}
		if (ctrl)
			p = tb_palabra_sig(x, p);
		else if (p.c < x->ln[p.l].n)
			p.c = tb_sig(x, p.l, p.c);
		else if (p.l + 1 < x->n) {
			p.l++;
			p.c = 0;
		}
		x->col_x = -1;
		mueve(p, ext);
		return;
	case SO_T_ARRIBA:
	case SO_T_ABAJO:
	case SO_T_RE_PAG:
	case SO_T_AV_PAG: {
		int col = x->col_x >= 0 ? x->col_x : columna(&x->ln[p.l], p.c), d = t == SO_T_ARRIBA ? -1 : t == SO_T_ABAJO ? 1 : t == SO_T_RE_PAG ? -lineas_vis() + 1 : lineas_vis() - 1;

		if (ctrl && (t == SO_T_ARRIBA || t == SO_T_ABAJO)) {
			D->arriba += d;
			if (D->arriba < 0)
				D->arriba = 0;
			A.sucio = 1;
			return;
		}
		p.l += d;
		if (p.l < 0)
			p.l = 0;
		if (p.l >= x->n)
			p.l = x->n - 1;
		p.c = octeto_en_columna(&x->ln[p.l], col);
		if (t == SO_T_RE_PAG || t == SO_T_AV_PAG)
			D->arriba += d;
		mueve(p, ext);
		x->col_x = col;
		return;
	}
	case SO_T_INICIO: {
		/* al primer carácter que no es blanco; otra vez, a la columna 0 */
		int k = 0;
		tb_linea *ln = &x->ln[p.l];

		if (ctrl) {
			p.l = 0;
			p.c = 0;
		} else {
			while (k < ln->n && (ln->t[k] == ' ' || ln->t[k] == '\t'))
				k++;
			p.c = p.c == k ? 0 : k;
		}
		x->col_x = -1;
		mueve(p, ext);
		return;
	}
	case SO_T_FIN:
		if (ctrl)
			p.l = x->n - 1;
		p.c = x->ln[p.l].n;
		x->col_x = -1;
		mueve(p, ext);
		return;
	case SO_RETROCESO:
	case SO_T_SUPR: {
		tb_pos a, b;

		if (D->solo_leer)
			return;
		if (!tb_eleccion(x, &a, &b)) {
			if (t == SO_RETROCESO) {
				a = ctrl ? tb_palabra_ant(x, p) : p;
				if (!ctrl) {
					if (p.c > 0)
						a.c = tb_ant(x, p.l, p.c);
					else if (p.l > 0) {
						a.l--;
						a.c = x->ln[a.l].n;
					} else
						return;
				}
				b = p;
			} else {
				a = p;
				b = ctrl ? tb_palabra_sig(x, p) : p;
				if (!ctrl) {
					if (p.c < x->ln[p.l].n)
						b.c = tb_sig(x, p.l, p.c);
					else if (p.l + 1 < x->n) {
						b.l++;
						b.c = 0;
					} else
						return;
				}
			}
		}
		if (x->n_hz && x->hz[x->n_hz - 1].puesto)
			tb_corta(x);
		tb_quita(x, a, b);
		x->cur = x->ancla = a;
		cambio();
		return;
	}
	case SO_INTRO: {
		/* la sangría de la línea, también en la nueva */
		char b[260];
		int k = 0;
		tb_linea *ln = &x->ln[p.l];

		b[k++] = '\n';
		while (k < 250 && k - 1 < ln->n && k - 1 < p.c && (ln->t[k - 1] == ' ' || ln->t[k - 1] == '\t')) {
			b[k] = ln->t[k - 1];
			k++;
		}
		tb_corta(x);
		escribe(b, (size_t)k);
		tb_corta(x);
		return;
	}
	case SO_TAB:
	case SO_T_MAYUS_TAB: {
		tb_pos a, b;

		if (t == SO_T_MAYUS_TAB || ext) {
			sangra(1);
			return;
		}
		if (tb_eleccion(x, &a, &b) && a.l != b.l) {
			sangra(0);
			return;
		}
		escribe("\t", 1);
		return;
	}
	case SO_ESC:
		if (buscando) {
			buscando = 0;
			foco_bus = -1;
			A.sucio = 1;
		} else if (tb_compara(x->cur, x->ancla)) {
			x->ancla = x->cur;
			A.sucio = 1;
		}
		return;
	}
	if (t >= 0x20 && t < SO_T_BASE && !ctrl) {
		char b[8];
		int k = utf8_pon(t, b);

		escribe(b, (size_t)k);
	}
}

static void menu_elegido(const so_suceso *s)
{
	if (s->opcion < 0)
		return;
	switch (s->etiqueta) {
	case 0x6300:
		if (s->opcion == 0)
			pide_archivo(2);
		else if (s->opcion - 1 < n_cmp_otras) {
			documento *c = compara(D, docs[cmp_otras[s->opcion - 1]]);

			if (c)
				pon_activo(n_docs - 1);
		}
		break;
	case 0x6400:
		D->len = s->opcion - 1;
		{
			int i;

			for (i = 0; i < D->t.n; i++)
				D->t.ln[i].estado_bien = 0;
		}
		avisa("Los colores de %s", D->len >= 0 ? lenguajes[D->len].nombre : "texto (ninguno)");
		break;
	case 0x6401:
		D->crlf = s->opcion == 1;
		D->v_guardada = D->t.version - 1;
		D->t.version++;
		break;
	case 0x6402:
		D->latin1 = s->opcion == 2;
		D->bom = s->opcion == 1;
		D->t.version++;
		break;
	case AP_ETIQ_FUERA:
		if (s->opcion < 64) {
			ui_pestana *pe = &A.cinta.p[A.cinta.activa];
			int k = A.fuera_orden[s->opcion];

			if (k >= 0 && k < pe->n)
				orden(pe->b[k].id);
		}
		break;
	case AP_ETIQ_MENU:
		if (s->opcion == 0)
			ap_acerca("Varios textos a la vez, buscar y reemplazar (con expresiones), los colores de cada lenguaje, comparar dos textos y el guardado automático con recuperación.");
		break;
	}
	pon_activo(activo);
	A.sucio = 1;
}

/* ---- sin ventana ---- */
static int por_diferencias(const char *a, const char *b)
{
	documento *x = doc_nuevo(), *y = doc_nuevo(), *c;
	int i;

	if (!x || !y || !abre_en(x, a) || !abre_en(y, b))
		return 2;
	c = compara(x, y);
	if (!c)
		return 2;
	for (i = 1; i < c->t.n; i++)
		if (c->marca[i])
			printf("%s\n", c->t.ln[i].t);
	return 0;
}

static int por_colores(const char *a)
{
	documento *x = doc_nuevo();
	int l, e = 0;
	static const char *const nom[C_N] = { "texto", "clave", "tipo", "propia", "comentario", "cadena", "número", "directiva", "etiqueta", "signo" };

	if (!x || !abre_en(x, a))
		return 2;
	printf("lenguaje: %s\n", x->len >= 0 ? lenguajes[x->len].nombre : "ninguno");
	for (l = 0; l < x->t.n && x->len >= 0; l++) {
		tramo tr[256];
		int n, k;

		e = len_colorea(&lenguajes[x->len], x->t.ln[l].t, x->t.ln[l].n, e, tr, 256, &n);
		printf("%d:", l + 1);
		for (k = 0; k < n; k++)
			printf(" %s«%.*s»", nom[tr[k].clase], tr[k].fin - tr[k].ini, x->t.ln[l].t + tr[k].ini);
		printf("\n");
	}
	return 0;
}

int ofi_principal(const char *args)
{
	so_suceso s;
	char a[2000], *w[16], lenc[600];
	int nw = 0, i, n;

	ap_mira_args(args);

	copia(a, args ? args : "", sizeof a);
	/* las palabras (con las comillas de so_argumentos) */
	{
		char *p = a;

		while (*p && nw < 16) {
			while (*p == ' ')
				p++;
			if (!*p)
				break;
			if (*p == '"') {
				w[nw++] = ++p;
				while (*p && *p != '"')
					p++;
			} else {
				w[nw++] = p;
				while (*p && *p != ' ')
					p++;
			}
			if (*p)
				*p++ = 0;
		}
	}
	A.prog = "bloc";
	fmt(lenc, sizeof lenc, "%s/lenguajes", ap_carpeta());
	len_carga(lenc);
	if (nw == 3 && iguales(w[0], "--diferencias"))
		return por_diferencias(w[1], w[2]);
	if (nw == 2 && iguales(w[0], "--colores"))
		return por_colores(w[1]);
	memset(&rapidos[4], 0, sizeof rapidos - 4 * sizeof rapidos[0]);
	n = ap_rapidos(rapidos, 4);
	if (!ap_inicia("bloc", "Bloc de notas", 1000, 680))
		return 1;
	A.con_cinta = 1;
	A.cinta.p = pestanas;
	A.cinta.n = NP(pestanas);
	A.cinta.activa = 0;
	A.cinta.rapidos = rapidos;
	A.cinta.n_rapidos = n;
	A.menu = "Acerca del Bloc de notas";
	tam = hoy_letra_actual() > 0 ? hoy_letra_actual() : 14;
	{
		char *t = ap_lee("ajustes.txt"), v[40];

		if (t) {
			if (ap_valor(t, "letra", v, sizeof v) && atoi(v) >= 8)
				tam = atoi(v);
			if (ap_valor(t, "numeros", v, sizeof v))
				ver_numeros = atoi(v);
			so_suelta(t);
		}
	}
	foco_bus = -1;
	if (nw == 3 && iguales(w[0], "--compara")) {
		documento *x = doc_nuevo(), *y = doc_nuevo();

		if (x && y && abre_en(x, w[1]) && abre_en(y, w[2]) && compara(x, y))
			pon_activo(n_docs - 1);
	} else
		for (i = 0; i < nw; i++)
			if (w[i][0] != '-') {
				documento *d = doc_nuevo();

				if (d && !abre_en(d, w[i])) {
					/* (no existe: uno nuevo con ese nombre) */
					copia(d->ruta, w[i], sizeof d->ruta);
					copia(d->titulo, sin_carpeta(w[i]), sizeof d->titulo);
					d->len = len_de_archivo(w[i]);
				}
			}
	if (!n_docs)
		doc_nuevo();
	pon_activo(n_docs - 1);
	medidas();
	dice("bloc: lista (%dx%d), %d pestañas, %d lenguajes, tema %s", A.l.an, A.l.al, n_docs, n_lenguajes, ui_t->nombre);
	ofrece_copias();
	while (!A.sale) {
		i64 pl = plazo_copias();
		int hay;

		if (pl == 0) {
			copias_ahora();
			continue;
		}
		hay = ap_espera(&s, pl > 0 ? (u32)pl : 0);
		if (!hay) {
			if (A.sucio)
				pinta();
			else
				copias_ahora();
			continue;
		}
		if (ap_cuadro_suceso(&s))
			continue;
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA:
		case SO_SUBE:
		case SO_MUEVE: raton(&s); break;
		case SO_RUEDA:
			if (so_control() || (s.mods & SO_CON_CONTROL))
				orden(s.pasos > 0 ? O_LETRA_MAS : O_LETRA_MENOS);
			else {
				D->arriba -= s.pasos * 3;
				if (D->arriba < 0)
					D->arriba = 0;
			}
			A.sucio = 1;
			break;
		case SO_MENU: menu_elegido(&s); break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_SALE:
			encima = -1;
			A.c_encima = A.c_encima_p = A.c_encima_r = -1;
			A.ayuda_encima = NULL;
			A.sucio = 1;
			break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR:
			saliendo = 1;
			sigue_saliendo();
			break;
		}
	}
	{
		char t[80];

		fmt(t, sizeof t, "letra=%d\nnumeros=%d\n", tam, ver_numeros);
		ap_guarda("ajustes.txt", t, largo(t));
	}
	for (i = n_docs - 1; i >= 0; i--)
		if (!cambiado(docs[i]))
			doc_suelta(i);
	dice("bloc: adiós");
	ap_fin();
	return 0;
}
