/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/ayu_mas.c - el Panel Hispa, el AYUDANTE:
 * Tareas programadas (cron.txt, que lee CRON), Bases de datos (MariaDB, con
 * su cliente como «datos»), Copias programadas (copias.txt; las hace
 * «PANEL --copia NOMBRE», que lanza CRON) e Importar de aaPanel (su
 * default.db, leído con SQLite en memoria por un hijo de uid «nadie»). */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "ayudante.h"
#include "sqlite3.h"

/* ---- Tareas programadas ---- */
const char *ruta_cron(void)
{
	static char r[400];
	const char *e = p_env("HISPA_PANEL_CRON");
	if (e && e[0])
		copia(r, e, sizeof r);
	else
		snprintf(r, sizeof r, "%s/.hispa/servicios/cron.txt", p_casa());
	return r;
}

static int linea_valida(const char *s, size_t max)
{
	size_t i;
	if (!s[0] || strlen(s) > max)
		return 0;
	for (i = 0; s[i]; i++)
		if ((unsigned char)s[i] < 0x20 || s[i] == 0x7f)
			return 0;
	return 1;
}

void a_tareas(pet *p, resp *r)
{
	char *t = lee_archivo(ruta_cron(), 1 << 20, 0), *l, *q;
	int n = 0;
	(void)p;
	jb_clave(&r->j, "tareas");
	jb_abre(&r->j, '[');
	if (t)
		for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
			cron_cuando c;
			const char *resto;
			n++;
			if (l[0] == '#' || !l[0])
				continue;
			jb_abre(&r->j, '{');
			jb_kn(&r->j, "num", n);
			jb_kc(&r->j, "linea", l);
			jb_kn(&r->j, "valida", cron_analiza(l, &c, &resto) == 0 && *resto);
			jb_cierra(&r->j, '}');
		}
	jb_cierra(&r->j, ']');
	free(t);
	jb_kn(&r->j, "cron", hay_prog("PANEL"));
	r_bien(r, "");
}

void a_tarea_pon(pet *p, resp *r)
{
	const char *cu = arg(p, "cuando"), *u = arg(p, "usuario"), *o = arg(p, "orden");
	char l[700], *t;
	cron_cuando c;
	const char *resto;
	size_t n = 0;
	jb j;
	snprintf(l, sizeof l, "%s x", cu);
	if (!linea_valida(cu, 100) || cron_analiza(l, &c, &resto) < 0 || strcmp(resto, "x")) {
		r_mal(r, "El «cuándo» no vale: cinco campos (minuto hora día mes día-de-la-semana), por ejemplo «30 3 * * *» (cada día a las 3:30) o «*/15 * * * *» (cada cuarto de hora).");
		return;
	}
	if (strcmp(u, "root") && !nombre_valido(u, 23)) {
		r_mal(r, "El usuario no vale.");
		return;
	}
	if (!linea_valida(o, 400) || o[0] == '#') {
		r_mal(r, "La orden no vale (una línea, 400 letras como mucho).");
		return;
	}
	t = lee_archivo(ruta_cron(), 1 << 20, &n);
	jb_ini(&j);
	if (t) {
		jb_pon(&j, t, n);
		if (n && t[n - 1] != '\n')
			jb_txt(&j, "\n");
		free(t);
	} else
		jb_txt(&j, "# las tareas programadas (CRON): minuto hora día mes día-de-la-semana usuario orden\n");
	jb_fmt(&j, "%s %s %s\n", cu, u, o);
	if (j.mal || escribe_archivo(ruta_cron(), j.d, j.n, 0600) < 0) {
		r_mal(r, "No se puede guardar: %s", strerror(errno));
		jb_lib(&j);
		return;
	}
	jb_lib(&j);
	auditoria(p, "tarea programada: %s %s %s", cu, u, o);
	r_bien(r, "Tarea guardada. CRON la mira cada minuto.");
}

void a_tarea_quita(pet *p, resp *r)
{
	int num = atoi(arg(p, "num")), n = 0, hecho = 0;
	const char *lin = arg(p, "linea");
	char *t = lee_archivo(ruta_cron(), 1 << 20, 0), *l, *q;
	jb j;
	if (!t) {
		r_mal(r, "No hay tareas.");
		return;
	}
	jb_ini(&j);
	for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
		n++;
		if (n == num && !strcmp(l, lin)) {
			hecho = 1;
			continue;
		}
		jb_fmt(&j, "%s\n", l);
	}
	free(t);
	if (!hecho) {
		jb_lib(&j);
		r_mal(r, "Esa tarea ya no está (vuelve a cargar la lista).");
		return;
	}
	if (j.mal || escribe_archivo(ruta_cron(), j.d ? j.d : "", j.n, 0600) < 0) {
		jb_lib(&j);
		r_mal(r, "No se puede guardar: %s", strerror(errno));
		return;
	}
	jb_lib(&j);
	auditoria(p, "tarea programada quitada: %s", lin);
	r_bien(r, "Tarea quitada.");
}

/* ---- Bases de datos (MariaDB) ---- */
#define MDB_CARPETA "/casa/.servicios/mariadb"

static const char *mdb_cnf(void)
{
	static char r[300];
	const char *e = p_env("HISPA_PANEL_MARIADB_CNF");
	snprintf(r, sizeof r, "--defaults-extra-file=%s", e && e[0] ? e : MDB_CARPETA "/root.cnf");
	return r;
}

/* el cliente, como «datos», con una sola sentencia (ya mirada) */
static int mdb(const char *sql, char *sal, size_t cabe)
{
	const char *argv[10];
	argv[0] = prog("MARIADB");
	argv[1] = mdb_cnf();
	argv[2] = "--protocol=tcp";
	argv[3] = "-h127.0.0.1";
	argv[4] = "-P3306";
	argv[5] = "-N";
	argv[6] = "-B";
	argv[7] = "-e";
	argv[8] = sql;
	argv[9] = 0;
	return ejecuta(argv, UID_DATOS, MDB_CARPETA, sal, cabe, 60);
}

static int nombre_base(const char *s)
{
	size_t i;
	if (!s[0] || strlen(s) > 32)
		return 0;
	for (i = 0; s[i]; i++)
		if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '_'))
			return 0;
	return strcmp(s, "mysql") && strcmp(s, "information_schema") && strcmp(s, "performance_schema") && strcmp(s, "sys");
}

void a_bases(pet *p, resp *r)
{
	char *s;
	(void)p;
	if (!hay_prog("MARIADB")) {
		jb_kn(&r->j, "mariadb", 0);
		r_bien(r, "MariaDB no está instalado (paquete «mariadb»).");
		return;
	}
	s = malloc(65536);
	if (!s) {
		r_mal(r, "Sin memoria.");
		return;
	}
	jb_kn(&r->j, "mariadb", 1);
	if (mdb("SELECT s.schema_name, IFNULL(SUM(t.data_length+t.index_length),0) FROM information_schema.schemata s LEFT JOIN information_schema.tables t "
		"ON t.table_schema=s.schema_name WHERE s.schema_name NOT IN ('mysql','information_schema','performance_schema','sys') GROUP BY s.schema_name",
		s, 65536) != 0) {
		r_mal(r, "MariaDB no contesta: %s", s);
		free(s);
		return;
	}
	{
		char *l, *q;
		jb_clave(&r->j, "bases");
		jb_abre(&r->j, '[');
		for (l = strtok_r(s, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
			char *t = strchr(l, '\t');
			if (!t)
				continue;
			*t = 0;
			jb_abre(&r->j, '{');
			jb_kc(&r->j, "nombre", l);
			jb_kn(&r->j, "octetos", atoll(t + 1));
			jb_cierra(&r->j, '}');
		}
		jb_cierra(&r->j, ']');
	}
	if (mdb("SELECT DISTINCT user FROM mysql.user WHERE user NOT IN ('root','mariadb.sys','') ORDER BY user", s, 65536) == 0) {
		char *l, *q;
		jb_clave(&r->j, "usuarios");
		jb_abre(&r->j, '[');
		for (l = strtok_r(s, "\n", &q); l; l = strtok_r(0, "\n", &q))
			jb_cad(&r->j, l);
		jb_cierra(&r->j, ']');
	}
	/* las copias hechas */
	{
		DIR *d = opendir(MDB_CARPETA "/copias");
		struct dirent *e;
		jb_clave(&r->j, "copias");
		jb_abre(&r->j, '[');
		while (d && (e = readdir(d)))
			if (strstr(e->d_name, ".sql"))
				jb_cad(&r->j, e->d_name);
		if (d)
			closedir(d);
		jb_cierra(&r->j, ']');
	}
	free(s);
	r_bien(r, "");
}

void a_base_crea(pet *p, resp *r)
{
	const char *n = arg(p, "nombre"), *u = arg(p, "usuario");
	char pw[33], sql[1200], s[4000];
	if (!u[0])
		u = n;
	if (!nombre_base(n) || !nombre_base(u)) {
		r_mal(r, "El nombre (de la base y del usuario): letras minúsculas sin acentos, cifras y «_», 32 como mucho.");
		return;
	}
	if (!hay_prog("MARIADB")) {
		r_mal(r, "MariaDB no está instalado (paquete «mariadb»).");
		return;
	}
	azar_hex(pw, 16);
	snprintf(sql, sizeof sql,
		 "CREATE DATABASE `%s` CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci; "
		 "CREATE USER IF NOT EXISTS '%s'@'localhost' IDENTIFIED BY '%s'; CREATE USER IF NOT EXISTS '%s'@'127.0.0.1' IDENTIFIED BY '%s'; "
		 "ALTER USER '%s'@'localhost' IDENTIFIED BY '%s'; ALTER USER '%s'@'127.0.0.1' IDENTIFIED BY '%s'; "
		 "GRANT ALL PRIVILEGES ON `%s`.* TO '%s'@'localhost'; GRANT ALL PRIVILEGES ON `%s`.* TO '%s'@'127.0.0.1'; FLUSH PRIVILEGES",
		 n, u, pw, u, pw, u, pw, u, pw, n, u, n, u);
	if (mdb(sql, s, sizeof s) != 0) {
		r_mal(r, "MariaDB dice: %s", s);
		return;
	}
	auditoria(p, "base de datos: crea %s (usuario %s)", n, u);
	jb_kc(&r->j, "base", n);
	jb_kc(&r->j, "usuario", u);
	jb_kc(&r->j, "clave", pw);
	jb_kc(&r->j, "servidor", "127.0.0.1:3306");
	r_bien(r, "Base «%s» creada, con el usuario «%s». Apunta la contraseña: no se vuelve a enseñar.", n, u);
}

void a_base_borra(pet *p, resp *r)
{
	const char *n = arg(p, "nombre");
	char sql[200], s[4000];
	if (!nombre_base(n) || strcmp(arg(p, "confirma"), n)) {
		r_mal(r, "Para borrar una base hay que escribir su nombre otra vez.");
		return;
	}
	snprintf(sql, sizeof sql, "DROP DATABASE `%s`", n);
	if (mdb(sql, s, sizeof s) != 0) {
		r_mal(r, "MariaDB dice: %s", s);
		return;
	}
	auditoria(p, "base de datos: borra %s", n);
	r_bien(r, "Base «%s» borrada.", n);
}

static int h_carpeta_copias(void *a, jb *s, char *err, size_t cabe)
{
	(void)a;
	(void)s;
	if (mkdir(MDB_CARPETA "/copias", 0700) < 0 && errno != EEXIST) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	return 0;
}

void a_base_copia(pet *p, resp *r)
{
	const char *n = arg(p, "nombre");
	char f[64], res[400];
	static char cnf[300];
	const char *argv[12];
	int k = 0, t;
	time_t ti = time(0);
	struct tm tm;
	if (!nombre_base(n)) {
		r_mal(r, "Ese nombre no vale.");
		return;
	}
	if (!hay_prog("MARIADB-DUMP")) {
		r_mal(r, "No está MARIADB-DUMP (paquete «mariadb»).");
		return;
	}
	localtime_r(&ti, &tm);
	strftime(f, sizeof f, "%Y%m%d-%H%M%S", &tm);
	snprintf(res, sizeof res, "--result-file=" MDB_CARPETA "/copias/%s-%s.sql", n, f);
	copia(cnf, mdb_cnf(), sizeof cnf);
	{
		/* (la carpeta de las copias, como «datos»: es de su carpeta) */
		jb sj;
		char e[300];
		jb_ini(&sj);
		en_hijo(UID_DATOS, h_carpeta_copias, 0, &sj, e, sizeof e);
		jb_lib(&sj);
	}
	argv[k++] = prog("MARIADB-DUMP");
	argv[k++] = cnf;
	argv[k++] = "--protocol=tcp";
	argv[k++] = "-h127.0.0.1";
	argv[k++] = "-P3306";
	argv[k++] = "--single-transaction";
	argv[k++] = "--routines";
	argv[k++] = res;
	argv[k++] = "--databases";
	argv[k++] = n;
	argv[k++] = 0;
	argv[k++] = 0;
	t = tarea_lanza("Copia de una base de datos (mariadb-dump)", argv, UID_DATOS, MDB_CARPETA, 0, 0);
	if (t < 0) {
		r_mal(r, "No se puede lanzar: hay demasiadas tareas.");
		return;
	}
	auditoria(p, "base de datos: copia %s (tarea %d)", n, t);
	jb_kn(&r->j, "tarea", t);
	r_bien(r, "Haciendo la copia de «%s» (tarea %d): queda en %s/copias.", n, t, MDB_CARPETA);
}

/* restaurar una copia hecha (de MDB_CARPETA/copias): el cliente, como «datos»,
 * con «source» (el volcado ya dice qué base es: --databases) */
void a_base_restaura(pet *p, resp *r)
{
	const char *f = arg(p, "copia");
	static char sql[300], cnf[300];
	const char *argv[12];
	size_t i, n = strlen(f);
	int k = 0, t;
	if (n < 5 || n > 100 || strcmp(f + n - 4, ".sql")) {
		r_mal(r, "¿Qué copia?");
		return;
	}
	for (i = 0; i < n; i++)
		if (!((f[i] >= 'a' && f[i] <= 'z') || (f[i] >= '0' && f[i] <= '9') || f[i] == '_' || f[i] == '-' || f[i] == '.') || (f[i] == '.' && i != n - 4)) {
			r_mal(r, "Ese nombre de copia no vale.");
			return;
		}
	if (!hay_prog("MARIADB")) {
		r_mal(r, "MariaDB no está instalado (paquete «mariadb»).");
		return;
	}
	snprintf(sql, sizeof sql, "source " MDB_CARPETA "/copias/%s", f);
	copia(cnf, mdb_cnf(), sizeof cnf);
	argv[k++] = prog("MARIADB");
	argv[k++] = cnf;
	argv[k++] = "--protocol=tcp";
	argv[k++] = "-h127.0.0.1";
	argv[k++] = "-P3306";
	argv[k++] = "-e";
	argv[k++] = sql;
	argv[k++] = 0;
	argv[k++] = 0;
	t = tarea_lanza("Restaurar una copia de una base de datos", argv, UID_DATOS, MDB_CARPETA, 0, 0);
	if (t < 0) {
		r_mal(r, "No se puede lanzar: hay demasiadas tareas.");
		return;
	}
	auditoria(p, "base de datos: restaura %s (tarea %d)", f, t);
	jb_kn(&r->j, "tarea", t);
	r_bien(r, "Restaurando %s (tarea %d).", f, t);
}

/* ---- Copias programadas (copias.txt: «nombre|web:DOMINIO o base:NOMBRE|cuándo|guardar») ---- */
static const char *ruta_copias(void)
{
	static char r[400];
	snprintf(r, sizeof r, "%s/copias.txt", p_dir_panel());
	return r;
}

void a_copias(pet *p, resp *r)
{
	char *t = lee_archivo(ruta_copias(), 1 << 20, 0), *l, *q;
	DIR *d;
	struct dirent *e;
	char dir[400];
	(void)p;
	jb_clave(&r->j, "copias");
	jb_abre(&r->j, '[');
	if (t)
		for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
			char *c[4] = { l, 0, 0, 0 };
			int k;
			if (l[0] == '#')
				continue;
			for (k = 1; k < 4; k++) {
				char *x = strchr(c[k - 1], '|');
				if (!x)
					break;
				*x = 0;
				c[k] = x + 1;
			}
			if (k < 4)
				continue;
			jb_abre(&r->j, '{');
			jb_kc(&r->j, "nombre", c[0]);
			jb_kc(&r->j, "que", c[1]);
			jb_kc(&r->j, "cuando", c[2]);
			jb_kn(&r->j, "guardar", atoi(c[3]));
			jb_kc(&r->j, "destino", strchr(c[3], '|') ? strchr(c[3], '|') + 1 : "");
			jb_cierra(&r->j, '}');
		}
	jb_cierra(&r->j, ']');
	free(t);
	snprintf(dir, sizeof dir, "%s/copias", p_casa());
	jb_kc(&r->j, "carpeta", dir);
	jb_clave(&r->j, "hechas");
	jb_abre(&r->j, '[');
	d = opendir(dir);
	while (d && (e = readdir(d))) {
		char ru[700];
		struct stat st;
		if (e->d_name[0] == '.')
			continue;
		snprintf(ru, sizeof ru, "%s/%s", dir, e->d_name);
		if (lstat(ru, &st) < 0 || !S_ISREG(st.st_mode))
			continue;
		jb_abre(&r->j, '{');
		jb_kc(&r->j, "nombre", e->d_name);
		jb_kn(&r->j, "octetos", st.st_size);
		jb_kn(&r->j, "cambiado", st.st_mtime);
		jb_cierra(&r->j, '}');
	}
	if (d)
		closedir(d);
	jb_cierra(&r->j, ']');
	r_bien(r, "");
}

/* la línea de CRON de cada copia */
static int pon_cron_copia(const char *nombre, const char *cuando, int quita)
{
	char *t = lee_archivo(ruta_cron(), 1 << 20, 0), *l, *q, marca[120];
	jb j;
	int x;
	snprintf(marca, sizeof marca, " root PANEL --copia %s", nombre);
	jb_ini(&j);
	if (t)
		for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
			char *m = strstr(l, marca);
			if (m && !m[strlen(marca)])
				continue;
			jb_fmt(&j, "%s\n", l);
		}
	else
		jb_txt(&j, "# las tareas programadas (CRON): minuto hora día mes día-de-la-semana usuario orden\n");
	free(t);
	if (!quita)
		jb_fmt(&j, "%s%s\n", cuando, marca);
	x = j.mal ? -1 : escribe_archivo(ruta_cron(), j.d, j.n, 0600);
	jb_lib(&j);
	return x;
}

void a_copia_pon(pet *p, resp *r)
{
	const char *n = arg(p, "nombre"), *que = arg(p, "que"), *cu = arg(p, "cuando");
	int g = atoi(arg(p, "guardar"));
	char l[300], *t;
	cron_cuando c;
	const char *resto;
	size_t len = 0;
	jb j;
	if (!nombre_valido(n, 31)) {
		r_mal(r, "El nombre de la copia: letras minúsculas, cifras, «-» y «_».");
		return;
	}
	if (!((!strncmp(que, "web:", 4) && dominio_valido(que + 4)) || (!strncmp(que, "base:", 5) && nombre_base(que + 5)))) {
		r_mal(r, "¿Qué se copia? Una web (web:DOMINIO) o una base de datos (base:NOMBRE).");
		return;
	}
	snprintf(l, sizeof l, "%s x", cu);
	if (!linea_valida(cu, 100) || cron_analiza(l, &c, &resto) < 0 || strcmp(resto, "x")) {
		r_mal(r, "El «cuándo» no vale (cinco campos, como en las tareas programadas).");
		return;
	}
	if (g < 1 || g > 365)
		g = 7;
	{
		const char *de = arg(p, "destino");
		int pu;
		if (de[0] && !destino_valido(de, 0, 0, &pu, 0)) {
			r_mal(r, "El destino no vale: sftp:usuario@equipo:22:/carpeta (letras sin acentos, cifras, «.», «-», «_» y «/»).");
			return;
		}
	}
	t = lee_archivo(ruta_copias(), 1 << 20, &len);
	jb_ini(&j);
	if (t) {
		char *x, *q;
		for (x = strtok_r(t, "\n", &q); x; x = strtok_r(0, "\n", &q))
			if (strncmp(x, n, strlen(n)) || x[strlen(n)] != '|')
				jb_fmt(&j, "%s\n", x);
		free(t);
	} else
		jb_txt(&j, "# las copias programadas del Panel Hispa: nombre|qué|cuándo|cuántas se guardan\n");
	if (arg(p, "destino")[0])
		jb_fmt(&j, "%s|%s|%s|%d|%s\n", n, que, cu, g, arg(p, "destino"));
	else
		jb_fmt(&j, "%s|%s|%s|%d\n", n, que, cu, g);
	if (j.mal || escribe_archivo(ruta_copias(), j.d, j.n, 0600) < 0 || pon_cron_copia(n, cu, 0) < 0) {
		jb_lib(&j);
		r_mal(r, "No se puede guardar: %s", strerror(errno));
		return;
	}
	jb_lib(&j);
	auditoria(p, "copia programada: %s %s «%s» (guardar %d)", n, que, cu, g);
	r_bien(r, "Copia «%s» programada. Se guardan las %d últimas en %s/copias.", n, g, p_casa());
}

void a_copia_quita(pet *p, resp *r)
{
	const char *n = arg(p, "nombre");
	char *t, *x, *q;
	jb j;
	if (!nombre_valido(n, 31)) {
		r_mal(r, "Ese nombre no vale.");
		return;
	}
	t = lee_archivo(ruta_copias(), 1 << 20, 0);
	jb_ini(&j);
	if (t) {
		for (x = strtok_r(t, "\n", &q); x; x = strtok_r(0, "\n", &q))
			if (strncmp(x, n, strlen(n)) || x[strlen(n)] != '|')
				jb_fmt(&j, "%s\n", x);
		free(t);
	}
	if (escribe_archivo(ruta_copias(), j.d ? j.d : "", j.n, 0600) < 0 || pon_cron_copia(n, "", 1) < 0) {
		jb_lib(&j);
		r_mal(r, "No se puede guardar: %s", strerror(errno));
		return;
	}
	jb_lib(&j);
	auditoria(p, "copia programada quitada: %s", n);
	r_bien(r, "Copia «%s» quitada (las ya hechas se quedan).", n);
}

void a_copia_ya(pet *p, resp *r)
{
	const char *n = arg(p, "nombre");
	const char *argv[5];
	int t;
	if (!nombre_valido(n, 31)) {
		r_mal(r, "Ese nombre no vale.");
		return;
	}
	argv[0] = prog("PANEL");
	argv[1] = "--copia";
	argv[2] = n;
	argv[3] = 0;
	argv[4] = 0;
	t = tarea_lanza("Copia (ahora)", argv, 0, "/", 0, 0);
	if (t < 0) {
		r_mal(r, "No se puede lanzar: hay demasiadas tareas.");
		return;
	}
	auditoria(p, "copia %s ahora (tarea %d)", n, t);
	jb_kn(&r->j, "tarea", t);
	r_bien(r, "Haciendo la copia «%s» (tarea %d).", n, t);
}

/* la llave del panel para mandar las copias (SSH --llave, como uid 0, con
 * HOME=/casa/.hispa/panel: se hace la primera vez) */
void a_copia_llave(pet *p, resp *r)
{
	const char *argv[3];
	char s[2000], *l, *q;
	(void)p;
	if (!hay_prog("SSH")) {
		r_mal(r, "No está SSH.");
		return;
	}
	argv[0] = prog("SSH");
	argv[1] = "--llave";
	argv[2] = 0;
	ejecuta(argv, 0, "/", s, sizeof s, 30);
	for (l = strtok_r(s, "\n", &q); l; l = strtok_r(0, "\n", &q))
		if (!strncmp(l, "ssh-ed25519 ", 12)) {
			jb_kc(&r->j, "llave", l);
			r_bien(r, "Pon esta línea en el archivo .ssh/authorized_keys del usuario del otro servidor.");
			return;
		}
	r_mal(r, "SSH no ha dado la llave: %.200s", s);
}

/* ---- Importar de aaPanel ---- */
struct imp {
	const char *datos;
	uint32_t n;
};

/* en el hijo (uid «nadie»): SQLite en memoria, de solo leer, sin extensiones */
static int h_importa(void *a, jb *s, char *err, size_t cabe)
{
	struct imp *im = a;
	sqlite3 *db = 0;
	sqlite3_stmt *st;
	unsigned char *b;
	int rc;
	if (im->n < 100 || memcmp(im->datos, "SQLite format 3", 16)) {
		snprintf(err, cabe, "no es una base de SQLite (el archivo default.db de aaPanel, en /www/server/panel/data/)");
		return -1;
	}
	b = sqlite3_malloc64(im->n);
	if (!b) {
		snprintf(err, cabe, "sin memoria");
		return -1;
	}
	memcpy(b, im->datos, im->n);
	if (sqlite3_open_v2(":memory:", &db, SQLITE_OPEN_READWRITE, 0) != SQLITE_OK) {
		snprintf(err, cabe, "SQLite no abre");
		return -1;
	}
	sqlite3_db_config(db, SQLITE_DBCONFIG_DEFENSIVE, 1, 0);
	sqlite3_db_config(db, SQLITE_DBCONFIG_ENABLE_TRIGGER, 0, 0);
	sqlite3_db_config(db, SQLITE_DBCONFIG_ENABLE_VIEW, 0, 0);
	sqlite3_db_config(db, SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0, 0);
	sqlite3_limit(db, SQLITE_LIMIT_LENGTH, 1 << 20);
	rc = sqlite3_deserialize(db, "main", b, im->n, im->n, SQLITE_DESERIALIZE_READONLY | SQLITE_DESERIALIZE_FREEONCLOSE);
	if (rc != SQLITE_OK) {
		snprintf(err, cabe, "no se puede leer: %s", sqlite3_errmsg(db));
		sqlite3_close(db);
		return -1;
	}
	jb_abre(s, '{');
	jb_clave(s, "webs");
	jb_abre(s, '[');
	if (sqlite3_prepare_v2(db, "SELECT id, name, path FROM sites ORDER BY id LIMIT 500", -1, &st, 0) == SQLITE_OK) {
		while (sqlite3_step(st) == SQLITE_ROW) {
			const char *nom = (const char *)sqlite3_column_text(st, 1), *ru = (const char *)sqlite3_column_text(st, 2);
			long long id = sqlite3_column_int64(st, 0);
			sqlite3_stmt *sd;
			jb_abre(s, '{');
			jb_kc(s, "nombre", nom ? nom : "");
			jb_kc(s, "ruta", ru ? ru : "");
			jb_clave(s, "dominios");
			jb_abre(s, '[');
			if (sqlite3_prepare_v2(db, "SELECT name FROM domain WHERE pid=? LIMIT 50", -1, &sd, 0) == SQLITE_OK) {
				sqlite3_bind_int64(sd, 1, id);
				while (sqlite3_step(sd) == SQLITE_ROW) {
					const char *dn = (const char *)sqlite3_column_text(sd, 0);
					jb_cad(s, dn ? dn : "");
				}
				sqlite3_finalize(sd);
			}
			jb_cierra(s, ']');
			jb_cierra(s, '}');
		}
		sqlite3_finalize(st);
	}
	jb_cierra(s, ']');
	jb_clave(s, "bases");
	jb_abre(s, '[');
	if (sqlite3_prepare_v2(db, "SELECT name, username FROM databases ORDER BY id LIMIT 500", -1, &st, 0) == SQLITE_OK) {
		while (sqlite3_step(st) == SQLITE_ROW) {
			const char *nom = (const char *)sqlite3_column_text(st, 0), *us = (const char *)sqlite3_column_text(st, 1);
			jb_abre(s, '{');
			jb_kc(s, "nombre", nom ? nom : "");
			jb_kc(s, "usuario", us ? us : "");
			jb_cierra(s, '}');
		}
		sqlite3_finalize(st);
	}
	jb_cierra(s, ']');
	jb_cierra(s, '}');
	sqlite3_close(db);
	return 0;
}

/* lo de aaPanel, mirado aquí (lo que viene del hijo tampoco se cree) */
static int dominio_de(const char *s, char *d, size_t cabe)
{
	size_t i;
	copia(d, s, cabe);
	for (i = 0; d[i]; i++) {
		if (d[i] >= 'A' && d[i] <= 'Z')
			d[i] += 32;
		if (d[i] == ':') {
			d[i] = 0;	/* («dominio:puerto») */
			break;
		}
	}
	return dominio_valido(d) && strncmp(d, "www.", 4);
}

/* (el JSON del hijo es nuestro jb: «"clave":"valor"»; se lee con lo justo) */
static const char *json_cad(const char *p, const char *clave, char *d, size_t cabe)
{
	char k[64];
	const char *x;
	size_t n = 0;
	snprintf(k, sizeof k, "\"%s\":\"", clave);
	x = strstr(p, k);
	if (!x)
		return 0;
	x += strlen(k);
	while (*x && *x != '"' && n + 1 < cabe) {
		if (*x == '\\' && x[1]) {
			x++;
			if (*x == 'u') {
				x += 5;
				d[n++] = '?';
				continue;
			}
		}
		d[n++] = *x++;
	}
	d[n] = 0;
	return x;
}

void a_importa(pet *p, resp *r)
{
	struct imp im;
	jb s;
	char err[600];
	int aplica = !strcmp(arg(p, "aplica"), "si"), nw = 0, nb = 0;
	im.datos = arg_n(p, "datos", &im.n);
	/* (28/12/2026) el mismo tope que archivo-sube (PANELD lee hasta 1 KB más) */
	if (im.n > PANEL_MAX_SUBIDA) {
		r_mal(r, "Demasiado grande (32 MB como mucho).");
		return;
	}
	jb_ini(&s);
	if (en_hijo(UID_NADIE, h_importa, &im, &s, err, sizeof err) < 0 || !s.n) {
		jb_lib(&s);
		r_mal(r, "No se puede leer: %s", err);
		return;
	}
	/* lo que se haría (y si aplica=si, se hace) */
	jb_clave(&r->j, "webs");
	jb_abre(&r->j, '[');
	{
		const char *x = strstr(s.d, "\"webs\":[");
		const char *fin = strstr(s.d, "\"bases\":[");
		while (x && (x = strstr(x, "{\"nombre\":")) && (!fin || x < fin)) {
			char nom[300], dom[260];
			int www = 0;
			const char *y = json_cad(x, "nombre", nom, sizeof nom), *z;
			if (!y)
				break;
			/* www.DOMINIO entre los dominios */
			z = strstr(y, "\"dominios\":[");
			if (z) {
				char w2[300];
				const char *e = strchr(z, ']');
				snprintf(w2, sizeof w2, "\"www.%s\"", nom);
				if (e && strstr(z, w2) && strstr(z, w2) < e)
					www = 1;
			}
			jb_abre(&r->j, '{');
			jb_kc(&r->j, "nombre", nom);
			if (dominio_de(nom, dom, sizeof dom)) {
				jb_kc(&r->j, "dominio", dom);
				jb_kn(&r->j, "www", www);
				if (aplica) {
					resp rr;
					pet q = *p;
					msg m2;
					char a1[300];
					memset(&rr, 0, sizeof rr);
					jb_ini(&rr.j);
					memset(&m2, 0, sizeof m2);
					{
						int i;
						for (i = 0; i < PANEL_CAMPOS_FIJOS; i++) {
							m2.v[i] = p->m->v[i];
							m2.l[i] = p->m->l[i];
						}
					}
					snprintf(a1, sizeof a1, "dominio=%s", dom);
					m2.v[PANEL_CAMPOS_FIJOS] = a1;
					m2.l[PANEL_CAMPOS_FIJOS] = strlen(a1);
					m2.v[PANEL_CAMPOS_FIJOS + 1] = www ? "www=si" : "www=no";
					m2.l[PANEL_CAMPOS_FIJOS + 1] = 6;
					m2.v[PANEL_CAMPOS_FIJOS + 2] = "php=si";
					m2.l[PANEL_CAMPOS_FIJOS + 2] = 6;
					m2.n = PANEL_CAMPOS_FIJOS + 3;
					q.m = &m2;
					a_web_crea(&q, &rr);
					jb_kc(&r->j, "hecho", rr.texto);
					if (!strcmp(rr.estado ? rr.estado : "", "bien"))
						nw++;
					jb_lib(&rr.j);
				}
			} else
				jb_kc(&r->j, "no", "el nombre no es un dominio que valga");
			jb_cierra(&r->j, '}');
			x = y;
		}
	}
	jb_cierra(&r->j, ']');
	jb_clave(&r->j, "bases");
	jb_abre(&r->j, '[');
	{
		const char *x = strstr(s.d, "\"bases\":[");
		while (x && (x = strstr(x, "{\"nombre\":"))) {
			char nom[100], us[100];
			const char *y = json_cad(x, "nombre", nom, sizeof nom);
			if (!y)
				break;
			if (!json_cad(y, "usuario", us, sizeof us))
				us[0] = 0;
			jb_abre(&r->j, '{');
			jb_kc(&r->j, "nombre", nom);
			jb_kc(&r->j, "usuario", us);
			if (nombre_base(nom) && (!us[0] || nombre_base(us))) {
				if (aplica) {
					resp rr;
					pet q = *p;
					msg m2;
					char a1[150], a2[150];
					int i;
					memset(&rr, 0, sizeof rr);
					jb_ini(&rr.j);
					memset(&m2, 0, sizeof m2);
					for (i = 0; i < PANEL_CAMPOS_FIJOS; i++) {
						m2.v[i] = p->m->v[i];
						m2.l[i] = p->m->l[i];
					}
					snprintf(a1, sizeof a1, "nombre=%s", nom);
					snprintf(a2, sizeof a2, "usuario=%s", us[0] ? us : nom);
					m2.v[PANEL_CAMPOS_FIJOS] = a1;
					m2.l[PANEL_CAMPOS_FIJOS] = strlen(a1);
					m2.v[PANEL_CAMPOS_FIJOS + 1] = a2;
					m2.l[PANEL_CAMPOS_FIJOS + 1] = strlen(a2);
					m2.n = PANEL_CAMPOS_FIJOS + 2;
					q.m = &m2;
					a_base_crea(&q, &rr);
					jb_kc(&r->j, "hecho", rr.texto);
					if (!strcmp(rr.estado ? rr.estado : "", "bien")) {
						char pw[64];
						nb++;
						if (json_cad(rr.j.d ? rr.j.d : "", "clave", pw, sizeof pw))
							jb_kc(&r->j, "clave", pw);
					}
					jb_lib(&rr.j);
				}
			} else
				jb_kc(&r->j, "no", "el nombre no vale aquí (letras minúsculas, cifras y «_»)");
			jb_cierra(&r->j, '}');
			x = y;
		}
	}
	jb_cierra(&r->j, ']');
	jb_lib(&s);
	if (aplica) {
		auditoria(p, "importa de aaPanel: %d webs y %d bases", nw, nb);
		r_bien(r, "Importado: %d webs y %d bases de datos (vacías: los archivos y los datos se pasan aparte; las contraseñas de las bases son nuevas).", nw, nb);
	} else
		r_bien(r, "Esto es lo que hay en ese aaPanel. Si está bien, pulsa «Importar».");
}
