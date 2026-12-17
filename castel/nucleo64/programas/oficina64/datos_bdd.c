/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * datos_bdd.c - Datos: las bases de Datos de Hispa-386 y Hispa-486 (.BDD,
 * con su diario .BDJ: programas/datos.asm) pasadas a una base de hoy
 * (SQLite): cada gama abre lo de las anteriores (comun/retro.h). El mismo
 * fuente para Datos 2 de Hispa-Pentium y para Datos de la Oficina 64.
 *
 * EL .BDD (versión 1; los números, con el octeto bajo delante):
 *   cabecera (32): «HBDD», dd versión, dd tamaño de todo, dd suma de lo de
 *   detrás de la cabecera, dd cuántas tablas (hasta 16), dd la que se veía;
 *   cada tabla: dd su tamaño, dd cuántos registros, db cuántos campos (1 a
 *   32), db el campo del orden, db orden al revés, db la vista, 4 a cero, el
 *   nombre (24), y los campos, de 32 octetos: el nombre (20), db tipo (0
 *   texto, 1 número, 2 fecha, 3 sí o no, 4 texto largo), db decimales, dw
 *   ancho de la columna, db tabla de la que viene + 1, db su campo; y los
 *   registros: dw su tamaño y un valor por campo (texto: dw largo y las
 *   letras, en la página 437; número: dd entero por 10^decimales, 80000000h
 *   vacío; fecha: dd aaaammdd, 0 vacía; sí o no: db).
 * EL DIARIO (.BDJ): «HBDJ», dd versión, dd tamaño y dd suma del .BDD al que
 *   pertenece, y los apuntes: db 'P' (poner) o 'Q' (quitar), db la tabla,
 *   dw octetos de datos, dd el registro (-1: uno nuevo), los datos y dd la
 *   suma del apunte. Son cambios que AÚN NO están en el .BDD: si no se
 *   aplicaran, se perderían los últimos registros tecleados.
 * LO QUE SE CONSERVA: todas las tablas con sus nombres, sus campos en su
 * orden con su tipo (el texto largo pasa a texto; el número, con sus
 * decimales) y todos los registros en el orden en que se escribieron, con
 * los cambios del diario aplicados. LO QUE NO TIENE SITIO en Datos de hoy y
 * se deja: el ancho de las columnas, el orden y la vista que se veían, y
 * que un campo «venga de otra tabla» (queda su valor, como texto).
 * Se lee sin fiarse: tamaños y sumas comprobados, todo con topes; un archivo
 * cortado o estropeado no se convierte (y se dice por qué), y no deja una
 * base nueva a medias (dm_convierte_bdd la borra si algo falla). El .BDD y
 * su .BDJ no se tocan nunca: solo se leen. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "datos_int.h"
#include "texto.h"
#include "retro.h"

#define B_CAB 32
#define B_TCAB 40
#define B_CAMPO 32
#define B_MAX_TAB 16
#define B_MAX_CAM 32
#define B_MAX_REG 200000	/* (el programa de entonces: 8.000 por tabla) */

typedef struct {
	const u8 *p;
	u32 n;
} reg;

typedef struct {
	char nombre[DM_NOMBRE];
	int ncam;
	u8 tipo[B_MAX_CAM], dec[B_MAX_CAM];
	char campo[B_MAX_CAM][DM_NOMBRE];
	reg *r;
	u32 nr, cabe;
} tab;

static char err[240];

static u32 suma(const u8 *p, u32 n, u32 s)
{
	u32 i;

	for (i = 0; i < n; i++) {
		s += p[i];
		s = s << 1 | s >> 31;
	}
	return s;
}

int dm_es_bdd(const u8 *d, u32 n)
{
	return retro_clase(d, n) == RETRO_BDD386;
}

/* ¿el registro (n octetos, con los dos de su tamaño) cuadra con los campos? */
static int reg_vale(const tab *t, const u8 *p, u32 n)
{
	u32 o = 2;
	int i;

	if (n < 2 || retro_16(p) != n)
		return 0;
	for (i = 0; i < t->ncam; i++) {
		switch (t->tipo[i]) {
		case 0:
		case 4: {
			u32 l;

			if (o + 2 > n)
				return 0;
			l = retro_16(p + o);
			if (l > n - o - 2)
				return 0;
			o += 2 + l;
			break;
		}
		case 1:
		case 2:
			if (o + 4 > n)
				return 0;
			o += 4;
			break;
		default:
			if (o + 1 > n)
				return 0;
			o += 1;
			break;
		}
	}
	return o == n;
}

static int reg_mas(tab *t, const u8 *p, u32 n, u32 donde)
{
	if (t->nr >= B_MAX_REG)
		return -1;
	if (t->nr == t->cabe) {
		u32 nc = t->cabe ? t->cabe * 2 : 64;
		reg *nr = realloc(t->r, nc * sizeof *nr);

		if (!nr)
			return -1;
		t->r = nr;
		t->cabe = nc;
	}
	if (donde > t->nr)
		donde = t->nr;
	memmove(t->r + donde + 1, t->r + donde, (t->nr - donde) * sizeof *t->r);
	t->r[donde].p = p;
	t->r[donde].n = n;
	t->nr++;
	return 0;
}

/* un nombre de entonces (437, acabado en 0 o en «cabe») que valga hoy y no
 * se repita entre los «n» de «otros» (de DM_NOMBRE cada uno) */
static void nombre_de(const u8 *s, u32 cabe, const char *si_no, int k, const char *otros, int n, char *d)
{
	char t[DM_NOMBRE];
	u32 l = 0;
	int i, vez = 1;

	while (l < cabe && s[l])
		l++;
	retro_a_utf8(s, l, 437, t, sizeof t - 8);
	/* (sin comillas ni controles; sin blancos en los extremos) */
	for (i = 0; t[i]; i++)
		if (t[i] == '"' || (u8)t[i] < 32)
			t[i] = ' ';
	while (t[0] == ' ')
		memmove(t, t + 1, strlen(t));
	while (t[0] && t[strlen(t) - 1] == ' ')
		t[strlen(t) - 1] = 0;
	if (!dm_nombre_valido(t))
		fmt(t, sizeof t, "%s %d", si_no, k + 1);
	copia(d, t, DM_NOMBRE);
	for (;;) {
		for (i = 0; i < n; i++)
			if (iguales(otros + (u32)i * DM_NOMBRE, d))
				break;
		if (i == n)
			return;
		fmt(d, DM_NOMBRE, "%s (%d)", t, ++vez);
	}
}

static void suelta(tab *T, int nt)
{
	int i;

	for (i = 0; i < nt; i++)
		free(T[i].r);
	free(T);
}

/* lee el .BDD (y aplica su diario, si lo hay y es el suyo) en tablas con sus
 * registros (que apuntan a d y a dj). NULL si no vale (en err, por qué) */
static tab *lee(const u8 *d, u32 n, const u8 *dj, u32 ndj, int *nt, int *del_diario)
{
	u32 tam, ntab, o, i;
	tab *T;

	*nt = 0;
	*del_diario = 0;
	if (!dm_es_bdd(d, n)) {
		copia(err, "No es una base de Datos de Hispa-386.", sizeof err);
		return NULL;
	}
	if (n < B_CAB) {
		copia(err, "La base está cortada (no llega ni a su cabecera). Pruebe con su copia de antes (.ANT).", sizeof err);
		return NULL;
	}
	if (retro_32(d + 4) != 1) {
		fmt(err, sizeof err, "Es una base de Datos de una versión más nueva (%u) que la que se sabe leer.", (unsigned)retro_32(d + 4));
		return NULL;
	}
	tam = retro_32(d + 8);
	ntab = retro_32(d + 16);
	if (n < B_CAB || tam < B_CAB || tam > n || ntab > B_MAX_TAB) {
		copia(err, "La base está cortada o estropeada (no mide lo que dice su cabecera). Pruebe con su copia de antes (.ANT).", sizeof err);
		return NULL;
	}
	if (suma(d + B_CAB, tam - B_CAB, 0) != retro_32(d + 12)) {
		copia(err, "La base está estropeada (su suma de comprobación no cuadra). Pruebe con su copia de antes (.ANT).", sizeof err);
		return NULL;
	}
	T = calloc(ntab ? ntab : 1, sizeof *T);
	if (!T) {
		copia(err, "No hay memoria para abrirla.", sizeof err);
		return NULL;
	}
	o = B_CAB;
	for (i = 0; i < ntab; i++) {
		tab *t = &T[i];
		u32 tt, nr, k, q;
		char otros[B_MAX_TAB][DM_NOMBRE];

		if (o + B_TCAB > tam)
			goto mal;
		tt = retro_32(d + o);
		nr = retro_32(d + o + 4);
		t->ncam = d[o + 8];
		if (tt < B_TCAB || tt > tam - o || t->ncam < 1 || t->ncam > B_MAX_CAM || B_TCAB + (u32)t->ncam * B_CAMPO > tt || nr > B_MAX_REG)
			goto mal;
		for (k = 0; k < i; k++)
			copia(otros[k], T[k].nombre, DM_NOMBRE);
		nombre_de(d + o + 16, 24, "Tabla", (int)i, otros[0], (int)i, t->nombre);
		*nt = (int)i + 1;
		for (k = 0; k < (u32)t->ncam; k++) {
			const u8 *c = d + o + B_TCAB + k * B_CAMPO;

			t->tipo[k] = c[20];
			t->dec[k] = c[21];
			if (t->tipo[k] > 4 || t->dec[k] > 9)
				goto mal;
			nombre_de(c, 20, "Campo", (int)k, t->campo[0], (int)k, t->campo[k]);
		}
		q = o + B_TCAB + (u32)t->ncam * B_CAMPO;
		for (k = 0; k < nr; k++) {
			u32 l;

			if (q + 2 > o + tt)
				goto mal;
			l = retro_16(d + q);
			if (l < 2 || l > o + tt - q || !reg_vale(t, d + q, l))
				goto mal;
			if (reg_mas(t, d + q, l, t->nr))
				goto sin;
			q += l;
		}
		if (q != o + tt)
			goto mal;
		o += tt;
	}
	if (o != tam)
		goto mal;
	/* el diario: solo si es el de este .BDD (su tamaño y su suma); se aplica
	 * hasta el último apunte entero (uno a medias, de un corte de luz, no) */
	if (dj && ndj >= 16 && !memcmp(dj, "HBDJ", 4) && retro_32(dj + 4) == 1 && retro_32(dj + 8) == tam && retro_32(dj + 12) == retro_32(d + 12)) {
		o = 16;
		while (o + 12 <= ndj) {
			u32 l = retro_16(dj + o + 2), nreg = retro_32(dj + o + 4);
			tab *t;

			if (o + 12 + l > ndj || suma(dj + o, 8 + l, 0) != retro_32(dj + o + 8 + l) || dj[o + 1] >= ntab)
				break;
			t = &T[dj[o + 1]];
			if (dj[o] == 'P') {
				if (!reg_vale(t, dj + o + 8, l))
					break;
				if (nreg == 0xFFFFFFFFu) {
					if (reg_mas(t, dj + o + 8, l, t->nr))
						goto sin;
				} else if (nreg < t->nr) {
					t->r[nreg].p = dj + o + 8;
					t->r[nreg].n = l;
				} else
					break;
			} else if (dj[o] == 'Q') {
				if (nreg >= t->nr)
					break;
				memmove(t->r + nreg, t->r + nreg + 1, (t->nr - nreg - 1) * sizeof *t->r);
				t->nr--;
			} else
				break;
			(*del_diario)++;
			o += 12 + l;
		}
	}
	return T;
mal:
	copia(err, "La base está cortada o estropeada (una tabla o un registro no cuadran). Pruebe con su copia de antes (.ANT).", sizeof err);
	suelta(T, (int)ntab);
	*nt = 0;
	return NULL;
sin:
	copia(err, "No hay memoria para abrirla (o tiene demasiados registros).", sizeof err);
	suelta(T, (int)ntab);
	*nt = 0;
	return NULL;
}

int dm_importa_bdd(const u8 *d, u32 n, const u8 *dj, u32 ndj, int *tablas, int *registros, const char **error)
{
	int nt = 0, i, j, del_diario = 0, r = -1, abierta = 0;
	tab *T = lee(d, n, dj, ndj, &nt, &del_diario);
	sqlite3_stmt *st = NULL;
	bufer b;
	static const int TIPO[5] = { TC_TEXTO, TC_NUMERO, TC_FECHA, TC_SINO, TC_TEXTO };

	memset(&b, 0, sizeof b);
	*tablas = *registros = 0;
	*error = err;
	if (!T)
		return -1;
	for (i = 0; i < nt; i++) {
		tab *t = &T[i];
		dm_tabla tb;
		char q[DM_NOMBRE * 2 + 8];
		u32 k;

		memset(&tb, 0, sizeof tb);
		copia(tb.nombre, t->nombre, sizeof tb.nombre);
		for (j = 0; j < t->ncam; j++) {
			copia(tb.c[j].nombre, t->campo[j], sizeof tb.c[j].nombre);
			tb.c[j].tipo = TIPO[t->tipo[j]];
		}
		tb.n = t->ncam;
		if (dm_crea_tabla(&tb)) {
			fmt(err, sizeof err, "La tabla «%s» no se ha podido hacer: %s", t->nombre, dm_error());
			goto fin;
		}
		dm_cita(q, sizeof q, t->nombre);
		b.n = 0;
		buf_fmt(&b, "INSERT INTO %s VALUES (?", q);
		for (j = 1; j < t->ncam; j++)
			buf_txt(&b, ", ?");
		buf_txt(&b, ")");
		buf_c(&b, 0);
		if (b.mal || sqlite3_prepare_v2(dm_sqlite(), (const char *)b.d, -1, &st, NULL) != SQLITE_OK) {
			fmt(err, sizeof err, "La tabla «%s» no se ha podido llenar: %s", t->nombre, sqlite3_errmsg(dm_sqlite()));
			goto fin;
		}
		dm_sql("BEGIN");
		abierta = 1;
		for (k = 0; k < t->nr; k++) {
			const u8 *p = t->r[k].p;
			u32 o = 2;

			sqlite3_reset(st);
			sqlite3_clear_bindings(st);
			for (j = 0; j < t->ncam; j++) {
				switch (t->tipo[j]) {
				case 0:
				case 4: {
					u32 l = retro_16(p + o);
					char *u = malloc((size_t)l * 3 + 1);

					if (!u) {
						copia(err, "No hay memoria para convertirla.", sizeof err);
						goto fin;
					}
					retro_a_utf8(p + o + 2, l, 437, u, l * 3 + 1);
					sqlite3_bind_text(st, j + 1, u, -1, SQLITE_TRANSIENT);
					free(u);
					o += 2 + l;
					break;
				}
				case 1: {
					i32 v = (i32)retro_32(p + o);

					if ((u32)v != 0x80000000u) {
						double x = v;
						int e;

						for (e = 0; e < t->dec[j]; e++)
							x /= 10;
						sqlite3_bind_double(st, j + 1, x);
					}
					o += 4;
					break;
				}
				case 2: {
					u32 v = retro_32(p + o);

					if (v) {
						char iso[16];

						fmt(iso, sizeof iso, "%04u-%02u-%02u", (unsigned)(v / 10000 % 10000), (unsigned)(v / 100 % 100), (unsigned)(v % 100));
						sqlite3_bind_text(st, j + 1, iso, -1, SQLITE_TRANSIENT);
					}
					o += 4;
					break;
				}
				default:
					sqlite3_bind_int(st, j + 1, p[o] != 0);
					o += 1;
					break;
				}
			}
			if (sqlite3_step(st) != SQLITE_DONE) {
				fmt(err, sizeof err, "El registro %u de «%s» no se ha podido meter: %s", (unsigned)k + 1, t->nombre, sqlite3_errmsg(dm_sqlite()));
				goto fin;
			}
			(*registros)++;
		}
		sqlite3_finalize(st);
		st = NULL;
		if (dm_sql("COMMIT")) {
			fmt(err, sizeof err, "No se ha podido guardar: %s", dm_error());
			goto fin;
		}
		abierta = 0;
		(*tablas)++;
	}
	if (dm_guarda()) {
		fmt(err, sizeof err, "No se ha podido guardar: %s", dm_error());
		goto fin;
	}
	dm_olvida_deshacer();
	r = 0;
	*error = NULL;
fin:
	if (st)
		sqlite3_finalize(st);
	if (abierta)
		dm_sql("ROLLBACK");
	buf_suelta(&b);
	suelta(T, nt);
	return r;
}

/* el .BDD de «ruta» (con su diario .BDJ, si está a su lado) a una base
 * nueva en «nueva» (que no tiene que existir); la deja abierta. Si algo
 * falla, no queda base nueva. 0 si va bien */
int dm_convierte_bdd(const char *ruta, const char *nueva, int *tablas, int *registros, const char **error)
{
	const char *e = NULL;
	u32 n = 0, ndj = 0, l;
	u8 *d = so_lee_archivo(ruta, &n, 64u * 1024 * 1024, &e), *dj = NULL;
	char rj[1000];
	int r, nt = 0, del = 0;
	tab *T;

	*tablas = *registros = 0;
	*error = err;
	if (!d) {
		fmt(err, sizeof err, "No se puede leer %s: %s.", sin_carpeta(ruta), e ? e : "?");
		return -1;
	}
	/* (antes de hacer nada: ¿se entiende?) */
	T = lee(d, n, NULL, 0, &nt, &del);
	if (!T) {
		so_suelta(d);
		return -1;
	}
	suelta(T, nt);
	if (so_existe(nueva) == 1) {
		fmt(err, sizeof err, "Ya hay un archivo «%s»: no se pisa.", sin_carpeta(nueva));
		so_suelta(d);
		return -1;
	}
	/* su diario: el mismo nombre con .BDJ (o .bdj) */
	copia(rj, ruta, sizeof rj);
	l = largo(rj);
	if (l > 4 && rj[l - 4] == '.') {
		rj[l - 1] = rj[l - 1] == 'd' ? 'j' : 'J';
		if (so_existe(rj) == 1)
			dj = so_lee_archivo(rj, &ndj, 16u * 1024 * 1024, &e);
	}
	if (dm_abre(nueva, 1, &e)) {
		fmt(err, sizeof err, "No se puede hacer «%s»: %s", sin_carpeta(nueva), e ? e : "?");
		so_suelta(d);
		so_suelta(dj);
		return -1;
	}
	r = dm_importa_bdd(d, n, dj, ndj, tablas, registros, error);
	so_suelta(d);
	so_suelta(dj);
	if (r) {
		dm_cierra();
		so_borra(nueva);
	}
	return r;
}
