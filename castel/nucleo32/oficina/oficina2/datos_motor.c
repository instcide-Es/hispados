/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/datos_motor.c - Datos: el motor, sin ventana
 * (datos.h). SQLite (terceros/sqlite, de dominio público) por debajo; los
 * nombres de las tablas y los campos van siempre entre comillas dobles (con
 * las suyas dobladas) y los valores, siempre con «?» (nunca pegados al SQL).
 * Para buscar y ordenar en español: la función hispa_pliega (minúsculas y
 * sin tildes, la ñ aparte) y la intercalación ES (la ñ después de la n). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "sqlite3.h"
#include "texto.h"
#include "datos.h"
#include "datos_int.h"
#include "o64.h"

const char *const dm_tipo_nombre[TC_N] = { "Texto", "Número", "Fecha", "Sí/No", "Moneda" };
static const char *const tipo_clave[TC_N] = { "texto", "numero", "fecha", "sino", "moneda" };
static const char *const tipo_sql[TC_N] = { "TEXT", "REAL", "TEXT", "INTEGER", "REAL" };
const char *const dm_cond_nombre[CO_N] = { "es igual a", "no es igual a", "contiene", "empieza por", "es mayor que",
					   "es menor que", "está entre", "está vacío", "no está vacío" };

static sqlite3 *db;
static char ruta_db[1000];
static char ultimo_error[300];

#ifdef OFI_PENTIUM
/* (Hispa-Pentium) el tope de la base: va entera en la memoria y cada cambio
 * la escribe entera (más abajo, «la base») */
#ifndef DM_TOPE_MB
#define DM_TOPE_MB 64
#endif
#define DM_CADENA_(x) #x
#define DM_CADENA(x) DM_CADENA_(x)
/* (Hispa-Pentium) lo que dice SQLite cuando se llega al tope, en español */
const char *dm_traduce(const char *e)
{
	if (e && strstr(e, "full"))
		return "la base está llena (en Hispa-Pentium no puede pasar de " DM_CADENA(DM_TOPE_MB) " MB)";
	if (e && strstr(e, "out of memory"))
		return "no hay memoria";
	return e;
}
#endif

const char *dm_error(void)
{
	return ultimo_error;
}

static int mal(const char *que)
{
	const char *e = db ? sqlite3_errmsg(db) : "no hay base abierta";

	if (strstr(e, "already exists"))
		e = "ya hay una con ese nombre";
	else if (strstr(e, "no such"))
		e = "no está";
	else if (strstr(e, "duplicate column"))
		e = "ya hay un campo con ese nombre";
	else if (strstr(e, "readonly") || strstr(e, "read-only"))
		e = "la base es de solo leer";
	else if (strstr(e, "locked") || strstr(e, "busy"))
		e = "la base la está usando otro programa";
	else if (strstr(e, "not a database") || strstr(e, "malformed"))
		e = "no es una base de datos (o está dañada)";
	else if (strstr(e, "disk") || strstr(e, "full"))
#ifdef OFI_PENTIUM
		e = strstr(e, "full") ? dm_traduce(e) : "no cabe en el disco";
#else
		e = "no cabe en el disco";
#endif
	fmt(ultimo_error, sizeof ultimo_error, "%s: %s", que, e);
	return -1;
}

/* ---- el español: plegar y ordenar ---- */
/* la letra para buscar: minúscula y sin tilde (la ñ se queda) */
static u32 pliega_letra(u32 c)
{
	c = minuscula(c);
	if (c == 0xF1)
		return c;
	if (c == 0xFC)
		return 'u';
	return sin_tilde(c);
}

static char *pliega(const char *s, int n)
{
	char *d = malloc((size_t)n * 3 + 8);	/* (auditoría 06/12/2026: un octeto malo da U+FFFD, 3 octetos; con 2 se desbordaba) */
	int i = 0, k = 0;

	if (!d)
		return NULL;
	while (i < n) {
		u32 c;

		i += utf8_lee((const u8 *)s + i, (u32)(n - i), &c);
		k += utf8_pon(pliega_letra(c), d + k);
	}
	d[k] = 0;
	return d;
}

static void f_pliega(sqlite3_context *cx, int argc, sqlite3_value **argv)
{
	const char *s;
	char *d;

	(void)argc;
	if (sqlite3_value_type(argv[0]) == SQLITE_NULL) {
		sqlite3_result_null(cx);
		return;
	}
	s = (const char *)sqlite3_value_text(argv[0]);
	d = pliega(s ? s : "", sqlite3_value_bytes(argv[0]));
	if (!d) {
		sqlite3_result_error_nomem(cx);
		return;
	}
	sqlite3_result_text(cx, d, -1, free);
}

/* el peso de una letra para ordenar: las letras sin tilde, y la ñ entre la n y la o */
static u32 peso(u32 c)
{
	c = pliega_letra(c);
	if (c == 0xF1)
		return 'n' * 2 + 1;
	return c * 2;
}

static int ordena_es(void *u, int n1, const void *a, int n2, const void *b)
{
	int i = 0, j = 0;

	(void)u;
	while (i < n1 && j < n2) {
		u32 c1, c2, p1, p2;

		i += utf8_lee((const u8 *)a + i, (u32)(n1 - i), &c1);
		j += utf8_lee((const u8 *)b + j, (u32)(n2 - j), &c2);
		p1 = peso(c1);
		p2 = peso(c2);
		if (p1 != p2)
			return p1 < p2 ? -1 : 1;
	}
	if (i < n1)
		return 1;
	if (j < n2)
		return -1;
	/* (iguales al plegar: lo de siempre, para que no salgan al azar) */
	{
		int m = memcmp(a, b, (size_t)(n1 < n2 ? n1 : n2));

		return m ? m : n1 - n2;
	}
}

/* ---- la base ---- */
static int ejecuta(const char *sql)
{
	char *e = NULL;

	if (sqlite3_exec(db, sql, NULL, NULL, &e) != SQLITE_OK) {
#ifdef OFI_PENTIUM
		fmt(ultimo_error, sizeof ultimo_error, "%s", e ? dm_traduce(e) : "error de SQLite");
#else
		fmt(ultimo_error, sizeof ultimo_error, "%s", e ? e : "error de SQLite");
#endif
		sqlite3_free(e);
		return -1;
	}
	return 0;
}

/* La base se lee entera a la memoria (sqlite3_deserialize) y, tras cada
 * cambio, se escribe entera de una vez (a otro archivo y se renombra: nunca
 * a medias; dm_guarda). Así valen las rutas de la oficina («C:\DOCUMENT\x»,
 * que pasa a la casa en Hispa-64), no hacen falta los cerrojos de fcntl y
 * un corte de luz deja la de antes o la de después, nunca una rota. */
static int sin_guardar;

#ifdef OFI_PENTIUM
/* (Hispa-Pentium) La base entera está en la memoria y cada cambio la
 * escribe entera: con un tope, para que quepa (al abrir hay un momento con
 * dos copias) y para que guardar no tarde una eternidad. */
#define DM_TOPE ((u32)DM_TOPE_MB * 1024 * 1024)

/* El renombrar de Hispa-Pentium no pisa uno que ya está (YA_EXISTE), así
 * que guardar va en tres pasos: lo nuevo, entero, a «RUTA.tmp»; la de
 * antes pasa a «RUTA.ant»; «RUTA.tmp» pasa a RUTA; y se borra «RUTA.ant».
 * Si se va la luz entre el segundo y el tercero no hay RUTA, pero están
 * las dos enteras («.ant», la de antes, y «.tmp», la de después): dm_abre
 * lo arregla al abrir (pentium_recupera). Nunca queda una a medias con su
 * nombre. */
static void pentium_otra(const char *ruta, const char *ext, char *d, u32 cabe)
{
	fmt(d, cabe, "%s%s", ruta, ext);
}

static int pentium_escribe(const char *ruta, const void *d, u32 n, const char **error)
{
	static char err[1100];
	char tmp[1010], ant[1010];
	const char *e = NULL;
	void *f;
	int mal_, habia;

	if (strlen(ruta) + 8 >= sizeof tmp) {
		*error = "la ruta es demasiado larga";
		return -1;
	}
	pentium_otra(ruta, ".tmp", tmp, sizeof tmp);
	pentium_otra(ruta, ".ant", ant, sizeof ant);
	f = so_crea(tmp, &e);
	if (!f) {
		*error = e ? e : "no se puede crear";
		return -1;
	}
	mal_ = so_escribe(f, d, n) != 0;
	mal_ |= so_cierra(f) != 0;
	if (mal_) {
		so_borra(tmp);
		*error = "no cabe en el disco o no se puede escribir";
		return -1;
	}
	habia = so_existe(ruta) == 1;
	if (habia) {
		if (so_existe(ant))
			so_borra(ant);
		if (so_renombra(ruta, ant)) {
			so_borra(tmp);
			*error = "no se puede cambiar la de antes (¿el disco es de solo leer?)";
			return -1;
		}
	}
	if (so_renombra(tmp, ruta)) {
		/* la de antes, a su sitio; lo nuevo se queda en el «.tmp» */
		if (habia)
			so_renombra(ant, ruta);
		fmt(err, sizeof err, "no se puede poner con su nombre (lo guardado está en %s)", tmp);
		*error = err;
		return -1;
	}
	if (habia)
		so_borra(ant);
	return 0;
}

/* al abrir: si la última vez se cortó a medio guardar (no está RUTA y sí
 * «RUTA.tmp», lo último, o «RUTA.ant», lo de antes), se pone en su sitio */
static void pentium_recupera(const char *ruta)
{
	char tmp[1010], ant[1010];
	u32 n = 0;
	u8 *d;

	if (strlen(ruta) + 8 >= sizeof tmp || so_existe(ruta))
		return;
	pentium_otra(ruta, ".tmp", tmp, sizeof tmp);
	pentium_otra(ruta, ".ant", ant, sizeof ant);
	if (so_existe(ant) != 1)
		return;		/* (sin «.ant» no fue un guardado cortado en ese punto) */
	/* el «.tmp» solo vale si está entero: una base de SQLite con todas sus páginas */
	d = so_existe(tmp) == 1 ? so_lee_archivo(tmp, &n, DM_TOPE, NULL) : NULL;
	if (d && n >= 100 && !memcmp(d, "SQLite format 3", 16)) {
		u32 pag = (u32)d[16] << 8 | d[17], cuantas = (u32)d[28] << 24 | (u32)d[29] << 16 | (u32)d[30] << 8 | d[31];

		if (pag == 1)
			pag = 65536;
		if (pag >= 512 && cuantas && n / pag == cuantas && n % pag == 0 && so_renombra(tmp, ruta) == 0) {
			so_suelta(d);
			so_borra(ant);
			dice("datos: recuperado lo último guardado de %s", ruta);
			return;
		}
	}
	so_suelta(d);
	if (so_renombra(ant, ruta) == 0) {
		so_borra(tmp);
		dice("datos: recuperada la de antes de %s", ruta);
	}
}
#endif

int dm_guarda(void)
{
	sqlite3_int64 n = 0;
	unsigned char *p;
	const char *e = NULL;
	int copia_hecha = 0, r;

	if (!db || !ruta_db[0])
		return -1;
	p = sqlite3_serialize(db, "main", &n, SQLITE_SERIALIZE_NOCOPY);
	if (!p) {
		p = sqlite3_serialize(db, "main", &n, 0);
		copia_hecha = 1;
	}
	if (!p || n <= 0 || n > 0x7FFFFFFF) {
		fmt(ultimo_error, sizeof ultimo_error, "No se ha podido guardar: no hay memoria");
		sin_guardar = 1;
		return -1;
	}
#ifdef OFI_PENTIUM
	r = pentium_escribe(ruta_db, p, (u32)n, &e);
#else
	r = o64_escribe(ruta_db, p, (u32)n, &e);
#endif
	if (copia_hecha)
		sqlite3_free(p);
	if (r) {
		fmt(ultimo_error, sizeof ultimo_error, "No se ha podido guardar en «%s»: %s", sin_carpeta(ruta_db), e ? e : "no se puede escribir");
		sin_guardar = 1;
		return -1;
	}
	sin_guardar = 0;
	return 0;
}

int dm_sin_guardar(void)
{
	return sin_guardar;
}

/* tras un cambio que ha ido bien, a disco */
static int fin_cambio(int r)
{
	return r ? r : dm_guarda();
}

int dm_abre(const char *ruta, int crear, const char **error)
{
	u32 n = 0;
	u8 *d;
	int r;

	dm_cierra();
#ifdef OFI_PENTIUM
	{
		const char *e = NULL;

		pentium_recupera(ruta);
		d = so_existe(ruta) == 1 ? so_lee_archivo(ruta, &n, DM_TOPE, &e) : NULL;
		if (!d && e && (strstr(e, "grande") || strstr(e, "memoria"))) {
			if (strstr(e, "grande"))
				fmt(ultimo_error, sizeof ultimo_error,
				    "«%s» mide más de %d MB: es demasiado grande para Datos en Hispa-Pentium (la base se lleva entera en la memoria)",
				    sin_carpeta(ruta), DM_TOPE_MB);
			else
				fmt(ultimo_error, sizeof ultimo_error, "No se puede abrir «%s»: no hay memoria para leerla entera", sin_carpeta(ruta));
			if (error)
				*error = ultimo_error;
			return -1;
		}
	}
#else
	d = so_existe(ruta) == 1 ? o64_lee(ruta, &n, 1024u * 1024 * 1024) : NULL;
#endif
	if (!d && !crear) {
		fmt(ultimo_error, sizeof ultimo_error, "No se puede abrir «%s»: no está o no se puede leer", sin_carpeta(ruta));
		if (error)
			*error = ultimo_error;
		return -1;
	}
	if (d && crear) {
		so_suelta(d);
		fmt(ultimo_error, sizeof ultimo_error, "Ya hay un archivo «%s»: ábralo con «Abrir» o elija otro nombre", sin_carpeta(ruta));
		if (error)
			*error = ultimo_error;
		return -1;
	}
	if (d && n && (n < 100 || memcmp(d, "SQLite format 3", 16))) {
		so_suelta(d);
		fmt(ultimo_error, sizeof ultimo_error, "«%s» no es una base de datos", sin_carpeta(ruta));
		if (error)
			*error = ultimo_error;
		return -1;
	}
	r = sqlite3_open_v2(":memory:", &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL);
	if (r != SQLITE_OK) {
		so_suelta(d);
		mal("No se puede abrir");
		sqlite3_close(db);
		db = NULL;
		if (error)
			*error = ultimo_error;
		return -1;
	}
	if (d && n) {
		unsigned char *m = sqlite3_malloc64(n);

		if (!m || (memcpy(m, d, n), sqlite3_deserialize(db, "main", m, n, n, SQLITE_DESERIALIZE_FREEONCLOSE | SQLITE_DESERIALIZE_RESIZEABLE)) != SQLITE_OK) {
			so_suelta(d);
			fmt(ultimo_error, sizeof ultimo_error, "No se puede abrir «%s»: no hay memoria", sin_carpeta(ruta));
			sqlite3_close(db);
			db = NULL;
			if (error)
				*error = ultimo_error;
			return -1;
		}
	}
	so_suelta(d);
	/* (revisión 10/12/2026) una base ajena es de fiar lo justo: lo de su
	 * esquema (vistas, disparadores, índices) no llama a funciones que no
	 * sean inocuas (TRUSTED_SCHEMA apagado), y nada de escribir a mano en
	 * sqlite_master ni de estropear la base a propósito (DEFENSIVE) */
	sqlite3_db_config(db, SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0, (int *)NULL);
	sqlite3_db_config(db, SQLITE_DBCONFIG_DEFENSIVE, 1, (int *)NULL);
	sqlite3_create_function(db, "hispa_pliega", 1, SQLITE_UTF8 | SQLITE_DETERMINISTIC | SQLITE_INNOCUOUS, NULL, f_pliega, NULL, NULL);
	sqlite3_create_collation(db, "ES", SQLITE_UTF8, NULL, ordena_es);
	if (ejecuta("PRAGMA temp_store=MEMORY") || ejecuta("SELECT count(*) FROM sqlite_master") ||
	    ejecuta("CREATE TABLE IF NOT EXISTS _hispa_campos (tabla TEXT, campo TEXT, tipo TEXT, PRIMARY KEY (tabla, campo))") ||
	    ejecuta("CREATE TABLE IF NOT EXISTS _hispa_consultas (nombre TEXT PRIMARY KEY, tabla TEXT, definicion TEXT)")) {
		fmt(ultimo_error, sizeof ultimo_error, "No se puede abrir «%s»: no es una base de datos (o está dañada)", sin_carpeta(ruta));
		sqlite3_close(db);
		db = NULL;
		if (error)
			*error = ultimo_error;
		return -1;
	}
#ifdef OFI_PENTIUM
	/* el tope: que la base no crezca más de lo que luego se podrá abrir */
	{
		sqlite3_stmt *st = NULL;
		u32 pag = 4096;
		char sql[64];

		if (sqlite3_prepare_v2(db, "PRAGMA page_size", -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW &&
		    sqlite3_column_int(st, 0) >= 512)
			pag = (u32)sqlite3_column_int(st, 0);
		sqlite3_finalize(st);
		fmt(sql, sizeof sql, "PRAGMA max_page_count=%u", DM_TOPE / pag);
		ejecuta(sql);
	}
#endif
	copia(ruta_db, ruta, sizeof ruta_db);
	dm_olvida_deshacer();
	if (crear && dm_guarda()) {
		if (error)
			*error = ultimo_error;
		sqlite3_close(db);
		db = NULL;
		ruta_db[0] = 0;
		return -1;
	}
#ifdef OFI_PENTIUM
	/* una base recién hecha, otra vez desde el archivo: así queda como las
	 * abiertas (deserializada) y guardar no pide cada vez una copia entera
	 * (sqlite3_serialize sin copiar solo vale con esas) */
	if (crear) {
		char r2[sizeof ruta_db];

		copia(r2, ruta, sizeof r2);
		return dm_abre(r2, 0, error);
	}
#endif
	return 0;
}

void dm_cierra(void)
{
	if (db)
		sqlite3_close(db);
	db = NULL;
	ruta_db[0] = 0;
	dm_olvida_deshacer();
}

int dm_abierta(void)
{
	return db != NULL;
}

const char *dm_ruta(void)
{
	return ruta_db;
}

/* un nombre entre comillas dobles (con las suyas dobladas) */
static void cita(char *d, u32 cabe, const char *n)
{
	u32 k = 0;

	if (cabe < 3)
		return;
	d[k++] = '"';
	for (; *n && k + 3 < cabe; n++) {
		if (*n == '"')
			d[k++] = '"';
		d[k++] = *n;
	}
	d[k++] = '"';
	d[k] = 0;
}

int dm_nombre_valido(const char *n)
{
	u32 l = largo(n);
	const char *p;

	if (!l || l >= DM_NOMBRE)
		return 0;
	if (empieza(n, "_hispa_") || empieza(n, "sqlite_"))
		return 0;
	for (p = n; *p; p++)
		if (*p == '"' || (u8)*p < 32)
			return 0;
	if (n[0] == ' ' || n[l - 1] == ' ')
		return 0;
	return 1;
}

/* (revisión 10/12/2026) el texto de una columna, «» si es NULL: en una base
 * ajena (_hispa_consultas escrita a mano) nombre, tabla o definición pueden
 * serlo, y copia() no admite NULL */
static const char *col_txt(sqlite3_stmt *st, int i)
{
	const char *s = (const char *)sqlite3_column_text(st, i);

	return s ? s : "";
}

int dm_tablas(char nombres[][DM_NOMBRE], int max)
{
	sqlite3_stmt *st;
	int n = 0;

	if (!db)
		return 0;
	if (sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite\\_%' ESCAPE '\\' AND name NOT LIKE '\\_hispa\\_%' ESCAPE '\\' ORDER BY name COLLATE ES", -1, &st, NULL) != SQLITE_OK)
		return 0;
	/* (revisión 10/12/2026) un nombre de más de 63 octetos no cabe: cortado,
	 * se confundía con otra tabla que se llamara como el trozo (y al
	 * borrarla se borraba LA OTRA). La que no cabe no se enseña */
	while (n < max && sqlite3_step(st) == SQLITE_ROW)
		if (largo(col_txt(st, 0)) < DM_NOMBRE)
			copia(nombres[n++], col_txt(st, 0), DM_NOMBRE);
		else
			dice("datos: la tabla «%.40s…» tiene un nombre de más de %d letras: no se enseña", col_txt(st, 0), DM_NOMBRE - 1);
	sqlite3_finalize(st);
	return n;
}

static int tipo_de_clave(const char *k)
{
	int i;

	for (i = 0; i < TC_N; i++)
		if (k && iguales(k, tipo_clave[i]))
			return i;
	return -1;
}

/* el tipo que se le supone a una columna de otra base (sin _hispa_campos) */
static int tipo_de_sql(const char *d)
{
	char u[64];
	int i;

	copia(u, d ? d : "", sizeof u);
	for (i = 0; u[i]; i++)
		if (u[i] >= 'a' && u[i] <= 'z')
			u[i] -= 32;
	if (strstr(u, "BOOL"))
		return TC_SINO;
	if (strstr(u, "DATE") || strstr(u, "TIME"))
		return TC_FECHA;
	if (strstr(u, "MONEY") || strstr(u, "DECIMAL"))
		return TC_MONEDA;
	if (strstr(u, "INT") || strstr(u, "REAL") || strstr(u, "FLOA") || strstr(u, "DOUB") || strstr(u, "NUM"))
		return TC_NUMERO;
	return TC_TEXTO;
}

int dm_lee_tabla(const char *nombre, dm_tabla *t)
{
	sqlite3_stmt *st, *m;
	char sql[300], q[150];

	memset(t, 0, sizeof *t);
	if (!db)
		return -1;
	cita(q, sizeof q, nombre);
	fmt(sql, sizeof sql, "PRAGMA table_info(%s)", q);
	if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK)
		return mal("La tabla");
	if (sqlite3_prepare_v2(db, "SELECT tipo FROM _hispa_campos WHERE tabla=? AND campo=?", -1, &m, NULL) != SQLITE_OK) {
		sqlite3_finalize(st);
		return mal("La tabla");
	}
	copia(t->nombre, nombre, sizeof t->nombre);
	while (t->n < DM_MAX_CAMPOS && sqlite3_step(st) == SQLITE_ROW) {
		dm_campo *c = &t->c[t->n++];
		int tp = -1;

		if (largo(col_txt(st, 1)) >= sizeof c->nombre || largo(nombre) >= sizeof t->nombre) {
			/* (revisión 10/12/2026) cortado se confundiría con otro */
			sqlite3_finalize(m);
			sqlite3_finalize(st);
			fmt(ultimo_error, sizeof ultimo_error, "La tabla «%.40s» tiene un nombre o un campo de más de %d letras: Datos no la abre", nombre, DM_NOMBRE - 1);
			memset(t, 0, sizeof *t);
			return -1;
		}
		copia(c->nombre, col_txt(st, 1), sizeof c->nombre);
		sqlite3_reset(m);
		sqlite3_bind_text(m, 1, nombre, -1, SQLITE_TRANSIENT);
		sqlite3_bind_text(m, 2, c->nombre, -1, SQLITE_TRANSIENT);
		if (sqlite3_step(m) == SQLITE_ROW)
			tp = tipo_de_clave((const char *)sqlite3_column_text(m, 0));
		c->tipo = tp >= 0 ? tp : tipo_de_sql((const char *)sqlite3_column_text(st, 2));
	}
	sqlite3_finalize(m);
	sqlite3_finalize(st);
	if (!t->n) {
		fmt(ultimo_error, sizeof ultimo_error, "No está la tabla «%s»", nombre);
		return -1;
	}
	return 0;
}

int dm_cuenta(const char *tabla)
{
	sqlite3_stmt *st;
	char sql[200], q[150];
	int n = 0;

	cita(q, sizeof q, tabla);
	fmt(sql, sizeof sql, "SELECT count(*) FROM %s", q);
	if (db && sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
		if (sqlite3_step(st) == SQLITE_ROW)
			n = sqlite3_column_int(st, 0);
		sqlite3_finalize(st);
	}
	return n;
}

static int pon_tipo(const char *tabla, const char *campo, int tipo)
{
	sqlite3_stmt *st;
	int r;

	if (sqlite3_prepare_v2(db, "INSERT OR REPLACE INTO _hispa_campos (tabla, campo, tipo) VALUES (?, ?, ?)", -1, &st, NULL) != SQLITE_OK)
		return -1;
	sqlite3_bind_text(st, 1, tabla, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 2, campo, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 3, tipo_clave[tipo], -1, SQLITE_STATIC);
	r = sqlite3_step(st) == SQLITE_DONE ? 0 : -1;
	sqlite3_finalize(st);
	return r;
}

int dm_crea_tabla(const dm_tabla *t)
{
	bufer b = { 0 };
	char q[150];
	int i, j, r;

	if (!db)
		return mal("Crear la tabla");
	if (!dm_nombre_valido(t->nombre)) {
		fmt(ultimo_error, sizeof ultimo_error, "El nombre de la tabla no vale (sin comillas, ni vacío, ni «_hispa_»)");
		return -1;
	}
	if (!t->n) {
		fmt(ultimo_error, sizeof ultimo_error, "La tabla necesita al menos un campo");
		return -1;
	}
	for (i = 0; i < t->n; i++) {
		if (!dm_nombre_valido(t->c[i].nombre)) {
			fmt(ultimo_error, sizeof ultimo_error, "El nombre del campo %d no vale", i + 1);
			return -1;
		}
		for (j = 0; j < i; j++)
			if (iguales_sin_caja(t->c[i].nombre, t->c[j].nombre)) {
				fmt(ultimo_error, sizeof ultimo_error, "Hay dos campos que se llaman «%s»", t->c[i].nombre);
				return -1;
			}
	}
	cita(q, sizeof q, t->nombre);
	buf_fmt(&b, "CREATE TABLE %s (", q);
	for (i = 0; i < t->n; i++) {
		cita(q, sizeof q, t->c[i].nombre);
		buf_fmt(&b, "%s%s %s", i ? ", " : "", q, tipo_sql[t->c[i].tipo]);
	}
	buf_txt(&b, ")");
	buf_c(&b, 0);
	if (b.mal) {
		buf_suelta(&b);
		return -1;
	}
	ejecuta("BEGIN");
	r = ejecuta((const char *)b.d);
	buf_suelta(&b);
	for (i = 0; !r && i < t->n; i++)
		r = pon_tipo(t->nombre, t->c[i].nombre, t->c[i].tipo);
	if (r) {
		char e[300];

		copia(e, ultimo_error, sizeof e);
		ejecuta("ROLLBACK");
		fmt(ultimo_error, sizeof ultimo_error, "No se ha podido crear la tabla: %s", strstr(e, "already exists") ? "ya hay una con ese nombre" : e);
		return -1;
	}
	return fin_cambio(ejecuta("COMMIT"));
}

int dm_anade_campo(const char *tabla, const char *campo, int tipo)
{
	char sql[400], q1[150], q2[150];

	if (!dm_nombre_valido(campo)) {
		fmt(ultimo_error, sizeof ultimo_error, "El nombre del campo no vale");
		return -1;
	}
	cita(q1, sizeof q1, tabla);
	cita(q2, sizeof q2, campo);
	fmt(sql, sizeof sql, "ALTER TABLE %s ADD COLUMN %s %s", q1, q2, tipo_sql[tipo]);
	ejecuta("BEGIN");
	if (ejecuta(sql) || pon_tipo(tabla, campo, tipo)) {
		char e[300];

		copia(e, ultimo_error, sizeof e);
		ejecuta("ROLLBACK");
		fmt(ultimo_error, sizeof ultimo_error, "No se ha podido añadir el campo: %s", strstr(e, "duplicate") ? "ya hay uno con ese nombre" : e);
		return -1;
	}
	dm_olvida_deshacer();
	return fin_cambio(ejecuta("COMMIT"));
}

/* el cambio de _hispa_campos y _hispa_consultas al cambiar un nombre */
static int meta(const char *sql, const char *a, const char *b, const char *c)
{
	sqlite3_stmt *st;
	int r;

	if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK)
		return -1;
	sqlite3_bind_text(st, 1, a, -1, SQLITE_TRANSIENT);
	if (b)
		sqlite3_bind_text(st, 2, b, -1, SQLITE_TRANSIENT);
	if (c)
		sqlite3_bind_text(st, 3, c, -1, SQLITE_TRANSIENT);
	r = sqlite3_step(st) == SQLITE_DONE ? 0 : -1;
	sqlite3_finalize(st);
	return r;
}

static int estructura(const char *sql, const char *m1, const char *a, const char *b, const char *c, const char *que)
{
	ejecuta("BEGIN");
	if (ejecuta(sql) || (m1 && meta(m1, a, b, c))) {
		char e[300];

		copia(e, ultimo_error, sizeof e);
		ejecuta("ROLLBACK");
		fmt(ultimo_error, sizeof ultimo_error, "%s: %s", que, e);
		return -1;
	}
	dm_olvida_deshacer();
	return fin_cambio(ejecuta("COMMIT"));
}

int dm_renombra_campo(const char *tabla, const char *de, const char *a)
{
	char sql[500], q1[150], q2[150], q3[150];

	if (!dm_nombre_valido(a)) {
		fmt(ultimo_error, sizeof ultimo_error, "El nombre nuevo no vale");
		return -1;
	}
	cita(q1, sizeof q1, tabla);
	cita(q2, sizeof q2, de);
	cita(q3, sizeof q3, a);
	fmt(sql, sizeof sql, "ALTER TABLE %s RENAME COLUMN %s TO %s", q1, q2, q3);
	return estructura(sql, "UPDATE _hispa_campos SET campo=?3 WHERE tabla=?1 AND campo=?2", tabla, de, a, "No se ha podido cambiar el nombre");
}

int dm_quita_campo(const char *tabla, const char *campo)
{
	char sql[400], q1[150], q2[150];

	cita(q1, sizeof q1, tabla);
	cita(q2, sizeof q2, campo);
	fmt(sql, sizeof sql, "ALTER TABLE %s DROP COLUMN %s", q1, q2);
	return estructura(sql, "DELETE FROM _hispa_campos WHERE tabla=?1 AND campo=?2", tabla, campo, NULL, "No se ha podido quitar el campo");
}

int dm_cambia_tipo(const char *tabla, const char *campo, int tipo)
{
	char sql[600], q1[150], q2[150];

	/* lo que ya hay, convertido a lo nuevo cuando se puede (lo que no, se queda) */
	cita(q1, sizeof q1, tabla);
	cita(q2, sizeof q2, campo);
	if (tipo == TC_NUMERO || tipo == TC_MONEDA)
		fmt(sql, sizeof sql, "UPDATE %s SET %s=CAST(%s AS REAL) WHERE typeof(%s)='integer' OR (typeof(%s)='text' AND trim(%s) GLOB '[-0-9]*' AND CAST(%s AS REAL)||''<>'0.0')", q1, q2, q2, q2, q2, q2, q2);
	else if (tipo == TC_TEXTO)
		fmt(sql, sizeof sql, "UPDATE %s SET %s=CAST(%s AS TEXT) WHERE %s IS NOT NULL", q1, q2, q2, q2);
	else
		fmt(sql, sizeof sql, "SELECT 1");
	ejecuta("BEGIN");
	if (ejecuta(sql) || pon_tipo(tabla, campo, tipo)) {
		ejecuta("ROLLBACK");
		return -1;
	}
	dm_olvida_deshacer();
	return fin_cambio(ejecuta("COMMIT"));
}

int dm_renombra_tabla(const char *de, const char *a)
{
	char sql[400], q1[150], q2[150];

	if (!dm_nombre_valido(a)) {
		fmt(ultimo_error, sizeof ultimo_error, "El nombre nuevo no vale");
		return -1;
	}
	cita(q1, sizeof q1, de);
	cita(q2, sizeof q2, a);
	fmt(sql, sizeof sql, "ALTER TABLE %s RENAME TO %s", q1, q2);
	if (estructura(sql, "UPDATE _hispa_campos SET tabla=?2 WHERE tabla=?1", de, a, NULL, "No se ha podido cambiar el nombre"))
		return -1;
	meta("UPDATE _hispa_consultas SET tabla=?2 WHERE tabla=?1", de, a, NULL);
	return dm_guarda();
}

int dm_borra_tabla(const char *tabla)
{
	char sql[300], q[150];

	cita(q, sizeof q, tabla);
	fmt(sql, sizeof sql, "DROP TABLE %s", q);
	if (estructura(sql, "DELETE FROM _hispa_campos WHERE tabla=?1", tabla, NULL, NULL, "No se ha podido borrar la tabla"))
		return -1;
	meta("DELETE FROM _hispa_consultas WHERE tabla=?1", tabla, NULL, NULL);
	return dm_guarda();
}

/* ---- los formatos de España ---- */
void dm_formatea_numero(double v, int dec_fijos, char *d, u32 cabe)
{
	char t[64], ent[100], *p;	/* (auditoría 06/12/2026: 63 cifras y sus 20 puntos; con 64, 1e300 pisaba la pila) */
	int neg = v < 0, dec = dec_fijos >= 0 ? dec_fijos : 6, k, n, j;

	if (isnan(v) || isinf(v)) {
		copia(d, "—", cabe);
		return;
	}
	if (neg)
		v = -v;
	snprintf(t, sizeof t, "%.*f", dec, v);
	p = strchr(t, '.');
	if (p) {
		*p++ = 0;
		if (dec_fijos < 0) {
			/* (sin los ceros de la cola) */
			k = (int)strlen(p);
			while (k > 0 && p[k - 1] == '0')
				p[--k] = 0;
		}
	}
	/* los millares con punto */
	n = (int)strlen(t);
	for (k = 0, j = 0; k < n; k++) {
		if (k && (n - k) % 3 == 0)
			ent[j++] = '.';
		ent[j++] = t[k];
	}
	ent[j] = 0;
	if (iguales(ent, "0") && p && *p && neg && !strpbrk(p, "123456789"))
		neg = 0;
	if (p && *p)
		fmt(d, cabe, "%s%s,%s", neg ? "−" : "", ent, p);
	else
		fmt(d, cabe, "%s%s", neg && !iguales(ent, "0") ? "−" : "", ent);
}

/* (vuelta del 10/12/2026) los INTEGER, enteros: con double, más allá de
 * 2^53 (9007199254740993, 1234567890123456789) se veían y se guardaban mal */
void dm_formatea_entero(i64 v, int millares, char *d, u32 cabe)
{
	char t[32], r[48];
	unsigned long long u = v < 0 ? 0ULL - (unsigned long long)v : (unsigned long long)v;
	int n = 0, j = 0, k;

	do {
		t[n++] = (char)('0' + (int)(u % 10));
		u /= 10;
	} while (u);
	for (k = n - 1; k >= 0; k--) {
		r[j++] = t[k];
		if (millares && k && k % 3 == 0)
			r[j++] = '.';
	}
	r[j] = 0;
	fmt(d, cabe, "%s%s", v < 0 ? (millares ? "−" : "-") : "", r);
}

int dm_lee_entero(const char *s, i64 *v)
{
	unsigned long long u = 0;
	int neg = 0, cifras = 0, grupo = -1, puntos = 0;
	const char *p = s;

	while (*p == ' ' || *p == '\t')
		p++;
	if (*p == '-' || *p == '+') {
		neg = *p == '-';
		p++;
	} else if (!strncmp(p, "−", 3)) {
		neg = 1;
		p += 3;
	}
	for (; *p; p++) {
		if (*p >= '0' && *p <= '9') {
			unsigned d = (unsigned)(*p - '0');

			if (u > (9223372036854775808ULL - d) / 10)
				return 0;
			u = u * 10 + d;
			cifras++;
			if (grupo >= 0)
				grupo++;
		} else if (*p == '.') {
			/* (los millares: grupos de tres) */
			if (!cifras || (grupo >= 0 && grupo != 3) || (grupo < 0 && cifras > 3))
				return 0;
			grupo = 0;
			puntos++;
		} else if (*p == ' ' || *p == '\t') {
			while (*p == ' ' || *p == '\t')
				p++;
			if (*p)
				return 0;
			break;
		} else
			return 0;
	}
	if (!cifras || (puntos && grupo != 3))
		return 0;
	if (!neg && u > 9223372036854775807ULL)
		return 0;
	*v = neg ? (i64)(0ULL - u) : (i64)u;
	return 1;
}

int dm_lee_numero(const char *s, double *v)
{
	char t[100];
	int k = 0, comas = 0, puntos = 0, cifras = 0;
	const char *p;
	char *fin;

	/* fuera los espacios, el «€» y el «%»; el signo menos de verdad (−) también vale */
	for (p = s; *p && k < 90; p++) {
		if (*p == ' ' || *p == '\t')
			continue;
		if (!strncmp(p, "€", 3)) {
			p += 2;
			continue;
		}
		if (!strncmp(p, "−", 3)) {
			t[k++] = '-';
			p += 2;
			continue;
		}
		if (!strncmp(p, "\xc2\xa0", 2)) {
			p++;
			continue;
		}
		if (*p == ',')
			comas++;
		else if (*p == '.')
			puntos++;
		else if (*p >= '0' && *p <= '9')
			cifras++;
		else if (*p != '-' && *p != '+' && *p != 'e' && *p != 'E')
			return 0;
		t[k++] = *p;
	}
	t[k] = 0;
	if (!cifras)
		return 0;
	/* «1.234,5» (lo de aquí): fuera los puntos, la coma es la de los decimales;
	 * «1,234.5» o «1234.5» (lo de fuera): fuera las comas */
	if (comas == 1 && (puntos == 0 || strrchr(t, ',') > strrchr(t, '.'))) {
		char *a, *b;

		for (a = b = t; *a; a++)
			if (*a != '.')
				*b++ = *a == ',' ? '.' : *a;
		*b = 0;
	} else if (comas) {
		char *a, *b;

		for (a = b = t; *a; a++)
			if (*a != ',')
				*b++ = *a;
		*b = 0;
	} else if (puntos > 1) {
		/* «1.234.567» */
		char *a, *b;

		for (a = b = t; *a; a++)
			if (*a != '.')
				*b++ = *a;
		*b = 0;
	}
	*v = strtod(t, &fin);
	return *fin == 0 && fin != t;
}

static int dias_mes(int a, int m)
{
	static const int d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

	return m == 2 && ((a % 4 == 0 && a % 100) || a % 400 == 0) ? 29 : d[m - 1];
}

int dm_lee_fecha(const char *s, char iso[11])
{
	int v[3] = { 0, 0, 0 }, n = 0, cif[3] = { 0, 0, 0 }, a, m, d;
	const char *p = s;

	while (*p == ' ')
		p++;
	for (; *p && n < 3; p++) {
		if (*p >= '0' && *p <= '9') {
			v[n] = v[n] * 10 + (*p - '0');
			if (++cif[n] > 4)
				return 0;
		} else if (*p == '/' || *p == '-' || *p == '.') {
			if (!cif[n])
				return 0;
			n++;
		} else if (*p == ' ' || *p == 'T')
			break;
		else
			return 0;
	}
	if (n < 3 && cif[n])
		n++;
	if (n != 3)
		return 0;
	if (cif[0] == 4) {
		a = v[0];
		m = v[1];
		d = v[2];
	} else {
		d = v[0];
		m = v[1];
		a = v[2];
		if (cif[2] <= 2)
			a += a < 70 ? 2000 : 1900;
	}
	if (a < 1 || a > 9999 || m < 1 || m > 12 || d < 1 || d > dias_mes(a, m))
		return 0;
	fmt(iso, 11, "%04d-%02d-%02d", a, m, d);
	return 1;
}

int dm_lee_sino(const char *s, int *v)
{
	char t[16];
	u32 n = 0;
	const char *p;

	for (p = s; *p && n < 15; p++)
		if (*p != ' ')
			t[n++] = (char)(*p >= 'A' && *p <= 'Z' ? *p + 32 : *p);
	t[n] = 0;
	if (iguales(t, "sí") || iguales(t, "sÍ") || iguales(t, "si") || iguales(t, "s") || iguales(t, "1") || iguales(t, "x") ||
	    iguales(t, "verdadero") || iguales(t, "true") || iguales(t, "yes") || iguales(t, "y") || iguales(t, "✓")) {
		*v = 1;
		return 1;
	}
	if (iguales(t, "no") || iguales(t, "n") || iguales(t, "0") || iguales(t, "") || iguales(t, "falso") || iguales(t, "false")) {
		*v = 0;
		return 1;
	}
	return 0;
}

/* lo que se ve de un valor de la base */
static char *formatea(int tipo, sqlite3_stmt *st, int col)
{
	char t[100];
	int ty = sqlite3_column_type(st, col);

	if (ty == SQLITE_NULL)
		return strdup("");
	switch (tipo) {
	case TC_NUMERO:
	case TC_MONEDA:
		if (ty == SQLITE_INTEGER) {
			/* (vuelta del 10/12/2026) entero, exacto */
			dm_formatea_entero(sqlite3_column_int64(st, col), 1, t, sizeof t);
			if (tipo == TC_MONEDA)
				anade(t, ",00 €", sizeof t);
			return strdup(t);
		}
		if (ty == SQLITE_FLOAT) {
			dm_formatea_numero(sqlite3_column_double(st, col), tipo == TC_MONEDA ? 2 : -1, t, sizeof t);
			if (tipo == TC_MONEDA)
				anade(t, " €", sizeof t);
			return strdup(t);
		}
		break;
	case TC_FECHA:
		if (ty == SQLITE_TEXT) {
			const char *s = (const char *)sqlite3_column_text(st, col);
			char iso[11];

			if (largo(s) >= 10 && s[4] == '-' && s[7] == '-' && dm_lee_fecha(s, iso)) {
				fmt(t, sizeof t, "%c%c/%c%c/%c%c%c%c", s[8], s[9], s[5], s[6], s[0], s[1], s[2], s[3]);
				return strdup(t);
			}
		}
		break;
	case TC_SINO:
		if (ty == SQLITE_INTEGER || ty == SQLITE_FLOAT)
			return strdup(sqlite3_column_double(st, col) != 0 ? "Sí" : "No");
		break;
	}
	{
		const char *s = (const char *)sqlite3_column_text(st, col);

		return strdup(s ? s : "");
	}
}

/* ---- las consultas ---- */
static int campo_de(const dm_tabla *t, const char *n)
{
	int i;

	for (i = 0; i < t->n; i++)
		if (iguales(t->c[i].nombre, n))
			return i;
	for (i = 0; i < t->n; i++)
		if (iguales_sin_caja(t->c[i].nombre, n))
			return i;
	return -1;
}

/* un valor escrito, para comparar con un campo de ese tipo (en «b»: lo
 * que se enlaza); 0 si no vale */
typedef struct {
	int es_num;
	double num;
	char txt[128];
} valor_t;

static int valor_para(int tipo, const char *s, valor_t *v)
{
	memset(v, 0, sizeof *v);
	switch (tipo) {
	case TC_NUMERO:
	case TC_MONEDA:
		v->es_num = 1;
		return dm_lee_numero(s, &v->num);
	case TC_SINO: {
		int b;

		v->es_num = 1;
		if (!dm_lee_sino(s, &b))
			return 0;
		v->num = b;
		return 1;
	}
	case TC_FECHA:
		return dm_lee_fecha(s, v->txt);
	}
	copia(v->txt, s, sizeof v->txt);
	return 1;
}

typedef struct {
	valor_t v[DM_MAX_FILTROS * 2];
	int n;
} enlaces;

/* el WHERE y el ORDER BY de la consulta (en b) */
static int sql_consulta(const dm_consulta *q, const dm_tabla *t, bufer *b, enlaces *e)
{
	int i;

	e->n = 0;
	for (i = 0; i < q->nf; i++) {
		const dm_filtro *f = &q->f[i];
		int c = campo_de(t, f->campo), tp;
		char qc[150];

		if (c < 0) {
			fmt(ultimo_error, sizeof ultimo_error, "No hay ningún campo «%s» en «%s»", f->campo, t->nombre);
			return -1;
		}
		tp = t->c[c].tipo;
		cita(qc, sizeof qc, t->c[c].nombre);
		buf_txt(b, i ? " AND " : " WHERE ");
		if (f->cond == CO_VACIO) {
			buf_fmt(b, "(%s IS NULL OR %s = '')", qc, qc);
			continue;
		}
		if (f->cond == CO_NO_VACIO) {
			buf_fmt(b, "(%s IS NOT NULL AND %s <> '')", qc, qc);
			continue;
		}
		if (f->cond == CO_CONTIENE || f->cond == CO_EMPIEZA || (tp == TC_TEXTO && (f->cond == CO_IGUAL || f->cond == CO_DISTINTO))) {
			/* (como texto, sin mirar mayúsculas ni tildes) */
			copia(e->v[e->n].txt, f->valor, sizeof e->v[0].txt);
			e->v[e->n++].es_num = 0;
			if (f->cond == CO_CONTIENE)
				buf_fmt(b, "instr(hispa_pliega(%s), hispa_pliega(?)) > 0", qc);
			else if (f->cond == CO_EMPIEZA)
				buf_fmt(b, "instr(hispa_pliega(%s), hispa_pliega(?)) = 1", qc);
			else
				buf_fmt(b, "coalesce(hispa_pliega(%s), '') %s hispa_pliega(?)", qc, f->cond == CO_IGUAL ? "=" : "<>");
			continue;
		}
		if (!valor_para(tp, f->valor, &e->v[e->n])) {
			fmt(ultimo_error, sizeof ultimo_error, "«%s» no vale para %s (%s)", f->valor, t->c[c].nombre, dm_tipo_nombre[tp]);
			return -1;
		}
		e->n++;
		{
			const char *col = tp == TC_TEXTO ? " COLLATE ES" : "";

			switch (f->cond) {
			case CO_IGUAL: buf_fmt(b, "%s = ?", qc); break;
			case CO_DISTINTO: buf_fmt(b, "coalesce(%s <> ?, 1)", qc); break;
			case CO_MAYOR: buf_fmt(b, "%s%s > ?", qc, col); break;
			case CO_MENOR: buf_fmt(b, "%s%s < ?", qc, col); break;
			case CO_ENTRE:
				if (!valor_para(tp, f->valor2, &e->v[e->n])) {
					fmt(ultimo_error, sizeof ultimo_error, "«%s» no vale para %s (%s)", f->valor2, t->c[c].nombre, dm_tipo_nombre[tp]);
					return -1;
				}
				e->n++;
				buf_fmt(b, "%s%s BETWEEN ? AND ?", qc, col);
				break;
			default: buf_txt(b, "1"); break;
			}
		}
	}
	if (q->orden[0]) {
		int c = campo_de(t, q->orden);
		char qc[150];

		if (c < 0) {
			fmt(ultimo_error, sizeof ultimo_error, "No hay ningún campo «%s» para ordenar", q->orden);
			return -1;
		}
		cita(qc, sizeof qc, t->c[c].nombre);
		/* (los vacíos, al final) */
		buf_fmt(b, " ORDER BY (%s IS NULL OR %s = '')%s, %s%s%s, rowid", qc, qc, q->desc ? " DESC" : "", qc,
			t->c[c].tipo == TC_TEXTO ? " COLLATE ES" : "", q->desc ? " DESC" : "");
	} else
		buf_txt(b, " ORDER BY rowid");
	return 0;
}

static sqlite3_stmt *prepara(const dm_consulta *q, const dm_tabla *t, const char *que)
{
	bufer b = { 0 };
	enlaces e;
	sqlite3_stmt *st = NULL;
	char qt[150];
	int i;

	cita(qt, sizeof qt, t->nombre);
	buf_fmt(&b, "SELECT rowid, %s FROM %s", que, qt);
	if (sql_consulta(q, t, &b, &e)) {
		buf_suelta(&b);
		return NULL;
	}
	buf_c(&b, 0);
	if (b.mal || sqlite3_prepare_v2(db, (const char *)b.d, -1, &st, NULL) != SQLITE_OK) {
		mal("La consulta");
		buf_suelta(&b);
		return NULL;
	}
	buf_suelta(&b);
	for (i = 0; i < e.n; i++)
		if (e.v[i].es_num)
			sqlite3_bind_double(st, i + 1, e.v[i].num);
		else
			sqlite3_bind_text(st, i + 1, e.v[i].txt, -1, SQLITE_TRANSIENT);
	return st;
}

int dm_ejecuta(const dm_consulta *q, dm_resultado *r)
{
	sqlite3_stmt *st;
	int i;

	dm_suelta(r);
	if (!db)
		return mal("La consulta");
	if (dm_lee_tabla(q->tabla, &r->t))
		return -1;
	st = prepara(q, &r->t, "*");
	if (!st)
		return -1;
	while (sqlite3_step(st) == SQLITE_ROW) {
		if (r->n == r->cabe) {
			int nc = r->cabe ? r->cabe * 2 : 256;
			i64 *id = realloc(r->id, (size_t)nc * sizeof *id);
			char **v;
			double *nu;

			if (!id)
				break;
			r->id = id;
			v = realloc(r->v, (size_t)nc * r->t.n * sizeof *v);
			if (!v)
				break;
			r->v = v;
			nu = realloc(r->num, (size_t)nc * r->t.n * sizeof *nu);
			if (!nu)
				break;
			r->num = nu;
			{
				i64 *en = realloc(r->ent, (size_t)nc * r->t.n * sizeof *en);
				unsigned char *ee;

				if (!en)
					break;
				r->ent = en;
				ee = realloc(r->es_ent, (size_t)nc * r->t.n);
				if (!ee)
					break;
				r->es_ent = ee;
			}
			r->cabe = nc;
		}
		r->id[r->n] = sqlite3_column_int64(st, 0);
		for (i = 0; i < r->t.n; i++) {
			size_t k = (size_t)r->n * r->t.n + i;
			int tp = r->t.c[i].tipo, ty = sqlite3_column_type(st, i + 1);

			r->v[k] = formatea(tp, st, i + 1);
			/* (revisión 10/12/2026) el valor, aparte de lo que se ve */
			r->num[k] = (tp == TC_NUMERO || tp == TC_MONEDA) && (ty == SQLITE_INTEGER || ty == SQLITE_FLOAT) ? sqlite3_column_double(st, i + 1) : NAN;
			/* (vuelta del 10/12/2026) y el entero, exacto (sqlite3_column_int64) */
			r->es_ent[k] = (tp == TC_NUMERO || tp == TC_MONEDA) && ty == SQLITE_INTEGER;
			r->ent[k] = r->es_ent[k] ? sqlite3_column_int64(st, i + 1) : 0;
		}
		r->n++;
	}
	sqlite3_finalize(st);
	return 0;
}

void dm_suelta(dm_resultado *r)
{
	size_t i;

	if (r->v)
		for (i = 0; i < (size_t)r->n * r->t.n; i++)
			free(r->v[i]);
	free(r->v);
	free(r->num);
	free(r->ent);
	free(r->es_ent);
	free(r->id);
	memset(r, 0, sizeof *r);
}

const char *dm_celda(const dm_resultado *r, int fila, int campo)
{
	if (fila < 0 || fila >= r->n || campo < 0 || campo >= r->t.n)
		return "";
	return r->v[(size_t)fila * r->t.n + campo];
}

/* (revisión 10/12/2026) lo que se ve no se vuelve a leer: «1.234» (mil
 * doscientos treinta y cuatro, con el punto de los millares) dm_lee_numero
 * lo lee como 1,234 (el punto de fuera), así que F2 + Intro cambiaba el dato
 * y los totales del informe sumaban mal. El valor va aparte (r->num) */
int dm_celda_numero(const dm_resultado *r, int fila, int campo, double *v)
{
	double x;

	if (fila < 0 || fila >= r->n || campo < 0 || campo >= r->t.n || !r->num)
		return 0;
	x = r->num[(size_t)fila * r->t.n + campo];
	if (isnan(x))
		return 0;
	*v = x;
	return 1;
}

void dm_celda_editable(const dm_resultado *r, int fila, int campo, char *d, u32 cabe)
{
	double x;

	if (!cabe)
		return;
	if (fila >= 0 && fila < r->n && campo >= 0 && campo < r->t.n && r->es_ent && r->es_ent[(size_t)fila * r->t.n + campo]) {
		/* (vuelta del 10/12/2026) un INTEGER, tal cual: todas sus cifras */
		dm_formatea_entero(r->ent[(size_t)fila * r->t.n + campo], 0, d, cabe);
		return;
	}
	if (dm_celda_numero(r, fila, campo, &x)) {
		/* sin millares, con la coma, y todas sus cifras: lo que vuelve a dar
		 * el mismo número al leerlo («1234,5», «-0,125», «1e+20»). Hasta 17
		 * cifras (auditoría 10/12/2026): con 15 siempre, F2 e Intro cambiaban
		 * 1234567890123456789 y 9007199254740992 (2^53) sin tocarlos; se
		 * prueba con 15, 16 y 17 y vale la primera que vuelve a dar x (así
		 * 0,1 sigue siendo «0,1» y no «0,10000000000000001») */
		char t[64], *p;
		int pr;

		for (pr = 15; pr <= 17; pr++) {
			snprintf(t, sizeof t, "%.*g", pr, x);
			if (strtod(t, NULL) == x)
				break;
		}
		if ((p = strchr(t, '.')))
			*p = ',';
		copia(d, t, cabe);
		return;
	}
	copia(d, dm_celda(r, fila, campo), cabe);
}

/* ---- deshacer: los cambios de los registros, con lo de antes y lo de después ---- */
typedef struct {
	int t;			/* 0 nulo, 1 entero, 2 real, 3 texto */
	i64 i;
	double r;
	char *s;
} dval;

enum { OP_PON, OP_NUEVO, OP_BORRA };
typedef struct {
	int tipo;
	int grupo;		/* los del mismo grupo van juntos */
	char tabla[DM_NOMBRE];
	i64 id;
	char campo[DM_NOMBRE];
	dval antes, despues;	/* (OP_PON) */
	int nfila;		/* (OP_NUEVO, OP_BORRA) el registro entero */
	char (*campos)[DM_NOMBRE];
	dval *fila;
} op_t;

static op_t *ops;
static int n_ops, cabe_ops, hechas;	/* [0, hechas) hechas; [hechas, n_ops) para rehacer */
static int grupo_ahora, grupo_abierto, grupo_sig = 1;

static void dval_suelta(dval *v)
{
	free(v->s);
	v->s = NULL;
}

static void op_suelta(op_t *o)
{
	int i;

	dval_suelta(&o->antes);
	dval_suelta(&o->despues);
	for (i = 0; i < o->nfila; i++)
		dval_suelta(&o->fila[i]);
	free(o->fila);
	free(o->campos);
	memset(o, 0, sizeof *o);
}

void dm_olvida_deshacer(void)
{
	int i;

	for (i = 0; i < n_ops; i++)
		op_suelta(&ops[i]);
	n_ops = hechas = 0;
}

int dm_puede_deshacer(void)
{
	return hechas > 0;
}

int dm_puede_rehacer(void)
{
	return hechas < n_ops;
}

void dm_grupo_empieza(void)
{
	grupo_abierto = 1;
	grupo_ahora = grupo_sig++;
}

void dm_grupo_acaba(void)
{
	grupo_abierto = 0;
}

static op_t *op_nueva(int tipo, const char *tabla, i64 id)
{
	int i;

	for (i = hechas; i < n_ops; i++)
		op_suelta(&ops[i]);
	n_ops = hechas;
	if (n_ops == cabe_ops) {
		int nc = cabe_ops ? cabe_ops * 2 : 64;
		op_t *n = realloc(ops, (size_t)nc * sizeof *n);

		if (!n)
			return NULL;
		ops = n;
		cabe_ops = nc;
	}
	memset(&ops[n_ops], 0, sizeof ops[0]);
	ops[n_ops].tipo = tipo;
	ops[n_ops].grupo = grupo_abierto ? grupo_ahora : grupo_sig++;
	copia(ops[n_ops].tabla, tabla, DM_NOMBRE);
	ops[n_ops].id = id;
	return &ops[n_ops];
}

static void dval_de(dval *v, sqlite3_stmt *st, int col)
{
	memset(v, 0, sizeof *v);
	switch (sqlite3_column_type(st, col)) {
	case SQLITE_INTEGER: v->t = 1; v->i = sqlite3_column_int64(st, col); break;
	case SQLITE_FLOAT: v->t = 2; v->r = sqlite3_column_double(st, col); break;
	case SQLITE_NULL: v->t = 0; break;
	default: {
		const char *s = (const char *)sqlite3_column_text(st, col);

		v->t = 3;
		v->s = strdup(s ? s : "");
	}
	}
}

static void dval_enlaza(sqlite3_stmt *st, int i, const dval *v)
{
	switch (v->t) {
	case 1: sqlite3_bind_int64(st, i, v->i); break;
	case 2: sqlite3_bind_double(st, i, v->r); break;
	case 3: sqlite3_bind_text(st, i, v->s, -1, SQLITE_TRANSIENT); break;
	default: sqlite3_bind_null(st, i); break;
	}
}

/* el valor de un campo de un registro */
static int lee_valor(const char *tabla, i64 id, const char *campo, dval *v)
{
	char sql[400], qt[150], qc[150];
	sqlite3_stmt *st;
	int r = -1;

	cita(qt, sizeof qt, tabla);
	cita(qc, sizeof qc, campo);
	fmt(sql, sizeof sql, "SELECT %s FROM %s WHERE rowid=?", qc, qt);
	memset(v, 0, sizeof *v);
	if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK)
		return -1;
	sqlite3_bind_int64(st, 1, id);
	if (sqlite3_step(st) == SQLITE_ROW) {
		dval_de(v, st, 0);
		r = 0;
	}
	sqlite3_finalize(st);
	return r;
}

static int escribe_valor(const char *tabla, i64 id, const char *campo, const dval *v)
{
	char sql[400], qt[150], qc[150];
	sqlite3_stmt *st;
	int r;

	cita(qt, sizeof qt, tabla);
	cita(qc, sizeof qc, campo);
	fmt(sql, sizeof sql, "UPDATE %s SET %s=? WHERE rowid=?", qt, qc);
	if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK)
		return mal("Cambiar el valor");
	dval_enlaza(st, 1, v);
	sqlite3_bind_int64(st, 2, id);
	r = sqlite3_step(st) == SQLITE_DONE ? 0 : mal("Cambiar el valor");
	sqlite3_finalize(st);
	return r;
}

/* el registro entero (para volver a ponerlo) */
static int lee_fila(op_t *o)
{
	char sql[200], qt[150];
	sqlite3_stmt *st;
	int i, n;

	cita(qt, sizeof qt, o->tabla);
	fmt(sql, sizeof sql, "SELECT * FROM %s WHERE rowid=?", qt);
	if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK)
		return -1;
	sqlite3_bind_int64(st, 1, o->id);
	if (sqlite3_step(st) != SQLITE_ROW) {
		sqlite3_finalize(st);
		return -1;
	}
	n = sqlite3_column_count(st);
	o->fila = calloc((size_t)n, sizeof *o->fila);
	o->campos = calloc((size_t)n, sizeof *o->campos);
	if (!o->fila || !o->campos) {
		sqlite3_finalize(st);
		return -1;
	}
	for (i = 0; i < n; i++) {
		copia(o->campos[i], sqlite3_column_name(st, i), DM_NOMBRE);
		dval_de(&o->fila[i], st, i);
	}
	o->nfila = n;
	sqlite3_finalize(st);
	return 0;
}

static int pon_fila(const op_t *o)
{
	bufer b = { 0 };
	char q[150];
	sqlite3_stmt *st;
	int i, r;

	cita(q, sizeof q, o->tabla);
	buf_fmt(&b, "INSERT INTO %s (rowid", q);
	for (i = 0; i < o->nfila; i++) {
		cita(q, sizeof q, o->campos[i]);
		buf_fmt(&b, ", %s", q);
	}
	buf_txt(&b, ") VALUES (?");
	for (i = 0; i < o->nfila; i++)
		buf_txt(&b, ", ?");
	buf_txt(&b, ")");
	buf_c(&b, 0);
	if (b.mal || sqlite3_prepare_v2(db, (const char *)b.d, -1, &st, NULL) != SQLITE_OK) {
		buf_suelta(&b);
		return mal("Volver a poner el registro");
	}
	buf_suelta(&b);
	sqlite3_bind_int64(st, 1, o->id);
	for (i = 0; i < o->nfila; i++)
		dval_enlaza(st, i + 2, &o->fila[i]);
	r = sqlite3_step(st) == SQLITE_DONE ? 0 : mal("Volver a poner el registro");
	sqlite3_finalize(st);
	return r;
}

static int quita_fila(const char *tabla, i64 id)
{
	char sql[200], q[150];
	sqlite3_stmt *st;
	int r;

	cita(q, sizeof q, tabla);
	fmt(sql, sizeof sql, "DELETE FROM %s WHERE rowid=?", q);
	if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK)
		return mal("Borrar el registro");
	sqlite3_bind_int64(st, 1, id);
	r = sqlite3_step(st) == SQLITE_DONE ? 0 : mal("Borrar el registro");
	sqlite3_finalize(st);
	return r;
}

int dm_pon_valor(const char *tabla, i64 id, const char *campo, const char *texto, const char **error)
{
	dm_tabla t;
	dval v = { 0 }, antes;
	op_t *o;
	int c, tp;

	if (dm_lee_tabla(tabla, &t) || (c = campo_de(&t, campo)) < 0) {
		if (error)
			*error = "no está ese campo";
		return -1;
	}
	tp = t.c[c].tipo;
	while (*texto == ' ')
		texto++;
	if (!*texto && tp != TC_TEXTO)
		v.t = 0;
	else
		switch (tp) {
		case TC_NUMERO:
		case TC_MONEDA:
			/* (vuelta del 10/12/2026) un número entero se guarda como
			 * entero (INTEGER), exacto; con double, más allá de 2^53 cambiaba.
			 * (2.ª) también en una cantidad: un MONEY de otra base con
			 * 9007199254740993 quedaba en ...992 (una cantidad con céntimos,
			 * «12,50», no es un entero: sigue como REAL, redondeada) */
			if (dm_lee_entero(texto, &v.i)) {
				v.t = 1;
				break;
			}
			v.t = 2;
			if (!dm_lee_numero(texto, &v.r)) {
				if (error)
					*error = tp == TC_MONEDA ? "no es una cantidad (por ejemplo, 12,50)" : "no es un número (por ejemplo, 1.234,5)";
				return -1;
			}
			if (tp == TC_MONEDA)
				v.r = round(v.r * 100) / 100;
			break;
		case TC_FECHA: {
			char iso[11];

			if (!dm_lee_fecha(texto, iso)) {
				if (error)
					*error = "no es una fecha (por ejemplo, 4/12/2026)";
				return -1;
			}
			v.t = 3;
			v.s = strdup(iso);
			break;
		}
		case TC_SINO: {
			int b;

			if (!dm_lee_sino(texto, &b)) {
				if (error)
					*error = "tiene que ser «sí» o «no»";
				return -1;
			}
			v.t = 1;
			v.i = b;
			break;
		}
		default:
			v.t = 3;
			v.s = strdup(texto);
		}
	if (lee_valor(tabla, id, t.c[c].nombre, &antes)) {
		dval_suelta(&v);
		if (error)
			*error = "no está ese registro";
		return -1;
	}
	if (escribe_valor(tabla, id, t.c[c].nombre, &v)) {
		dval_suelta(&v);
		dval_suelta(&antes);
		if (error)
			*error = ultimo_error;
		return -1;
	}
	o = op_nueva(OP_PON, tabla, id);
	if (o) {
		copia(o->campo, t.c[c].nombre, DM_NOMBRE);
		o->antes = antes;
		o->despues = v;
		n_ops++;
		hechas = n_ops;
	} else {
		dval_suelta(&v);
		dval_suelta(&antes);
	}
	if (dm_guarda()) {
		if (error)
			*error = ultimo_error;
		return -1;
	}
	return 0;
}

i64 dm_nuevo_registro(const char *tabla)
{
	char sql[200], q[150];
	i64 id;
	op_t *o;

	cita(q, sizeof q, tabla);
	fmt(sql, sizeof sql, "INSERT INTO %s DEFAULT VALUES", q);
	if (ejecuta(sql))
		return -1;
	id = sqlite3_last_insert_rowid(db);
	o = op_nueva(OP_NUEVO, tabla, id);
	if (o) {
		n_ops++;
		hechas = n_ops;
	}
	dm_guarda();
	return id;
}

int dm_borra_registro(const char *tabla, i64 id)
{
	op_t *o = op_nueva(OP_BORRA, tabla, id);

	if (!o)
		return -1;
	if (lee_fila(o)) {
		op_suelta(o);
		fmt(ultimo_error, sizeof ultimo_error, "No está ese registro");
		return -1;
	}
	if (quita_fila(tabla, id)) {
		op_suelta(o);
		return -1;
	}
	n_ops++;
	hechas = n_ops;
	return dm_guarda();
}

static void que_op(const op_t *o, char *d, u32 cabe)
{
	if (o->tipo == OP_PON)
		fmt(d, cabe, "el cambio de «%s»", o->campo);
	else if (o->tipo == OP_NUEVO)
		fmt(d, cabe, "el registro nuevo");
	else
		fmt(d, cabe, "el registro borrado");
}

static int deshaz_una(op_t *o)
{
	switch (o->tipo) {
	case OP_PON: return escribe_valor(o->tabla, o->id, o->campo, &o->antes);
	case OP_NUEVO:
		/* (guarda cómo quedó, para rehacerlo igual) */
		if (!o->fila)
			lee_fila(o);
		return quita_fila(o->tabla, o->id);
	case OP_BORRA: return pon_fila(o);
	}
	return -1;
}

static int rehaz_una(op_t *o)
{
	switch (o->tipo) {
	case OP_PON: return escribe_valor(o->tabla, o->id, o->campo, &o->despues);
	case OP_NUEVO: return o->fila ? pon_fila(o) : -1;
	case OP_BORRA: return quita_fila(o->tabla, o->id);
	}
	return -1;
}

int dm_deshace(char *que, u32 cabe)
{
	int g, n = 0, nuevo = 0;

	if (!db || hechas <= 0)
		return 0;
	g = ops[hechas - 1].grupo;
	que_op(&ops[hechas - 1], que, cabe);
	ejecuta("BEGIN");
	while (hechas > 0 && ops[hechas - 1].grupo == g) {
		if (ops[hechas - 1].tipo == OP_NUEVO)
			nuevo = 1;
		if (deshaz_una(&ops[hechas - 1])) {
			ejecuta("ROLLBACK");
			return 0;
		}
		hechas--;
		n++;
	}
	ejecuta("COMMIT");
	dm_guarda();
	if (nuevo && n > 1 && n <= 1 + DM_MAX_CAMPOS)
		fmt(que, cabe, "el registro nuevo");
	else if (n > 1)
		fmt(que, cabe, "%d cambios", n);
	return 1;
}

int dm_rehace(char *que, u32 cabe)
{
	int g, n = 0, nuevo = 0;

	if (!db || hechas >= n_ops)
		return 0;
	g = ops[hechas].grupo;
	que_op(&ops[hechas], que, cabe);
	ejecuta("BEGIN");
	while (hechas < n_ops && ops[hechas].grupo == g) {
		if (ops[hechas].tipo == OP_NUEVO)
			nuevo = 1;
		if (rehaz_una(&ops[hechas])) {
			ejecuta("ROLLBACK");
			return 0;
		}
		hechas++;
		n++;
	}
	ejecuta("COMMIT");
	dm_guarda();
	if (nuevo && n > 1 && n <= 1 + DM_MAX_CAMPOS)
		fmt(que, cabe, "el registro nuevo");
	else if (n > 1)
		fmt(que, cabe, "%d cambios", n);
	return 1;
}

/* ---- las consultas guardadas: «tabla», y una línea por filtro y el orden ----
 *   f<TAB>campo<TAB>cond<TAB>valor<TAB>valor2
 *   o<TAB>campo<TAB>0|1 */
static void limpia(char *d, const char *s, u32 cabe)
{
	u32 k = 0;

	for (; *s && k + 1 < cabe; s++)
		d[k++] = (*s == '\t' || *s == '\n' || *s == '\r') ? ' ' : *s;
	d[k] = 0;
}

int dm_guarda_consulta(const dm_consulta *q)
{
	bufer b = { 0 };
	sqlite3_stmt *st;
	char t1[130], t2[130], t3[70];
	int i, r;

	if (!dm_nombre_valido(q->nombre)) {
		fmt(ultimo_error, sizeof ultimo_error, "El nombre de la consulta no vale");
		return -1;
	}
	for (i = 0; i < q->nf; i++) {
		limpia(t3, q->f[i].campo, sizeof t3);
		limpia(t1, q->f[i].valor, sizeof t1);
		limpia(t2, q->f[i].valor2, sizeof t2);
		buf_fmt(&b, "f\t%s\t%d\t%s\t%s\n", t3, q->f[i].cond, t1, t2);
	}
	if (q->orden[0]) {
		limpia(t3, q->orden, sizeof t3);
		buf_fmt(&b, "o\t%s\t%d\n", t3, q->desc);
	}
	buf_c(&b, 0);
	if (b.mal || sqlite3_prepare_v2(db, "INSERT OR REPLACE INTO _hispa_consultas (nombre, tabla, definicion) VALUES (?, ?, ?)", -1, &st, NULL) != SQLITE_OK) {
		buf_suelta(&b);
		return mal("Guardar la consulta");
	}
	sqlite3_bind_text(st, 1, q->nombre, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 2, q->tabla, -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(st, 3, (const char *)b.d, -1, SQLITE_TRANSIENT);
	r = sqlite3_step(st) == SQLITE_DONE ? 0 : mal("Guardar la consulta");
	sqlite3_finalize(st);
	buf_suelta(&b);
	return fin_cambio(r);
}

int dm_consultas(char nombres[][DM_NOMBRE], int max)
{
	sqlite3_stmt *st;
	int n = 0;

	if (!db || sqlite3_prepare_v2(db, "SELECT nombre FROM _hispa_consultas ORDER BY nombre COLLATE ES", -1, &st, NULL) != SQLITE_OK)
		return 0;
	while (n < max && sqlite3_step(st) == SQLITE_ROW)
		if (sqlite3_column_type(st, 0) != SQLITE_NULL && largo(col_txt(st, 0)) < DM_NOMBRE)
			copia(nombres[n++], col_txt(st, 0), DM_NOMBRE);
	sqlite3_finalize(st);
	return n;
}

/* el trozo k (separados por tabuladores) de la línea */
static void trozo(const char *l, int k, char *d, u32 cabe)
{
	u32 n = 0;

	while (k > 0 && *l && *l != '\n') {
		if (*l == '\t')
			k--;
		l++;
	}
	while (*l && *l != '\t' && *l != '\n' && n + 1 < cabe)
		d[n++] = *l++;
	d[n] = 0;
}

int dm_lee_consulta(const char *nombre, dm_consulta *q)
{
	sqlite3_stmt *st;
	int r = -1;

	memset(q, 0, sizeof *q);
	if (!db || sqlite3_prepare_v2(db, "SELECT tabla, definicion FROM _hispa_consultas WHERE nombre=?", -1, &st, NULL) != SQLITE_OK)
		return mal("La consulta");
	sqlite3_bind_text(st, 1, nombre, -1, SQLITE_TRANSIENT);
	if (sqlite3_step(st) == SQLITE_ROW) {
		const char *d = (const char *)sqlite3_column_text(st, 1);

		copia(q->nombre, nombre, sizeof q->nombre);
		copia(q->tabla, col_txt(st, 0), sizeof q->tabla);
		while (d && *d) {
			char t[20];

			if (d[0] == 'f' && q->nf < DM_MAX_FILTROS) {
				dm_filtro *f = &q->f[q->nf++];

				trozo(d, 1, f->campo, sizeof f->campo);
				trozo(d, 2, t, sizeof t);
				f->cond = atoi(t);
				if (f->cond < 0 || f->cond >= CO_N)
					f->cond = CO_IGUAL;
				trozo(d, 3, f->valor, sizeof f->valor);
				trozo(d, 4, f->valor2, sizeof f->valor2);
			} else if (d[0] == 'o') {
				trozo(d, 1, q->orden, sizeof q->orden);
				trozo(d, 2, t, sizeof t);
				q->desc = atoi(t) != 0;
			}
			d = strchr(d, '\n');
			if (d)
				d++;
		}
		r = 0;
	} else
		fmt(ultimo_error, sizeof ultimo_error, "No hay ninguna consulta «%s»", nombre);
	sqlite3_finalize(st);
	return r;
}

int dm_borra_consulta(const char *nombre)
{
	return fin_cambio(meta("DELETE FROM _hispa_consultas WHERE nombre=?1", nombre, NULL, NULL));
}

void dm_describe(const dm_consulta *q, char *d, u32 cabe)
{
	int i;

	d[0] = 0;
	for (i = 0; i < q->nf; i++) {
		char t[400];
		const dm_filtro *f = &q->f[i];

		if (f->cond == CO_VACIO || f->cond == CO_NO_VACIO)
			fmt(t, sizeof t, "%s%s %s", i ? " y " : "", f->campo, dm_cond_nombre[f->cond]);
		else if (f->cond == CO_ENTRE)
			fmt(t, sizeof t, "%s%s está entre «%s» y «%s»", i ? " y " : "", f->campo, f->valor, f->valor2);
		else
			fmt(t, sizeof t, "%s%s %s «%s»", i ? " y " : "", f->campo, dm_cond_nombre[f->cond], f->valor);
		anade(d, t, cabe);
	}
	if (q->orden[0]) {
		char t[120];

		fmt(t, sizeof t, "%spor %s %s", d[0] ? " · " : "", q->orden, q->desc ? "↓ (de mayor a menor)" : "↑ (de menor a mayor)");
		anade(d, t, cabe);
	}
	if (!d[0])
		copia(d, "todos los registros", cabe);
}

int dm_filtro_de_texto(const char *s, dm_filtro *f)
{
	static const struct {
		const char *op;
		int cond;
	} ops_txt[] = { { "!=", CO_DISTINTO }, { ">", CO_MAYOR }, { "<", CO_MENOR }, { "~", CO_CONTIENE }, { "^", CO_EMPIEZA }, { "=", CO_IGUAL } };
	const char *mejor = NULL;
	int i, k = -1;

	memset(f, 0, sizeof *f);
	for (i = 0; i < 6; i++) {
		const char *p = strstr(s, ops_txt[i].op);

		if (p && (!mejor || p < mejor || (p == mejor && largo(ops_txt[i].op) > largo(ops_txt[k].op)))) {
			mejor = p;
			k = i;
		}
	}
	if (!mejor || mejor == s)
		return 0;
	{
		u32 n = (u32)(mejor - s);

		if (n >= sizeof f->campo)
			n = sizeof f->campo - 1;
		memcpy(f->campo, s, n);
		f->campo[n] = 0;
	}
	f->cond = ops_txt[k].cond;
	s = mejor + largo(ops_txt[k].op);
	if (f->cond == CO_IGUAL && !*s)
		f->cond = CO_VACIO;
	else if (f->cond == CO_DISTINTO && !*s)
		f->cond = CO_NO_VACIO;
	else if (f->cond == CO_IGUAL && empieza(s, "entre ")) {
		const char *y = strstr(s + 6, " y ");

		if (!y)
			return 0;
		f->cond = CO_ENTRE;
		copia(f->valor, s + 6, sizeof f->valor);
		f->valor[y - (s + 6) < (int)sizeof f->valor ? y - (s + 6) : (int)sizeof f->valor - 1] = 0;
		copia(f->valor2, y + 3, sizeof f->valor2);
	} else
		copia(f->valor, s, sizeof f->valor);
	return 1;
}

/* (para datos_csv.c y datos_informe.c) */
sqlite3 *dm_sqlite(void)
{
	return db;
}

sqlite3_stmt *dm_prepara(const dm_consulta *q, const dm_tabla *t)
{
	return prepara(q, t, "*");
}

void dm_cita(char *d, u32 cabe, const char *n)
{
	cita(d, cabe, n);
}

int dm_pon_tipo(const char *tabla, const char *campo, int tipo)
{
	return pon_tipo(tabla, campo, tipo);
}

int dm_sql(const char *sql)
{
	return ejecuta(sql);
}
