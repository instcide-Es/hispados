/*
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 * nucleo64/paquetes/mariadb/mariadb-servicio.c - Hispa-Servidor, fase 1,
 * etapa 5 (docs/64/SERVIDOR.md, «La base de datos: MariaDB»):
 * MARIADB-SERVICIO, lo que arranca el servicio «mariadb».
 *
 *   MARIADB-SERVICIO [--carpeta CARPETA] [-- OPCIONES DE MARIADBD...]
 *
 * 1. La carpeta del servicio (por omisión /casa/.servicios/mariadb; el gestor
 *    la crea, del usuario «datos», 0700) y su tmp/, si no están.
 * 2. La primera vez (sin CARPETA/datos/mysql): crea la base del sistema como
 *    mariadb-install-db, pero sin intérprete de órdenes: en CARPETA/datos.nuevo,
 *    con «MARIADBD --bootstrap» y por su entrada MARIADB-SISTEMA.SQL (de la
 *    unidad) y la contraseña de root (24 letras al azar, de getrandom), que
 *    se guarda antes en CARPETA/root.cnf ([client], 0600: para «MARIADB
 *    --defaults-extra-file=CARPETA/root.cnf»). Si todo va bien, datos.nuevo
 *    pasa a ser datos (renombrar: o está entera o no está; si se corta a
 *    medias, la vez siguiente se empieza otra vez).
 * 3. Se convierte (execve) en MARIADBD --defaults-file=/bin/MARIADB.CNF, en
 *    primer plano, como lo quiere el gestor (SERVICIO).
 * Con uid 0 (antes de los usuarios de servicio), MARIADBD necesita
 * «--user=root»; con otro uid, corre con el suyo.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define CARPETA_STD "/casa/.servicios/mariadb"
#define MARIADBD "/bin/MARIADBD"
#define CNF "/bin/MARIADB.CNF"
#define SISTEMA_SQL "/bin/MARIADB-SISTEMA.SQL"
#define MAX_OPC 64

static const char *carpeta = CARPETA_STD;

static void dice(const char *f, const char *a, const char *b)
{
	fprintf(stderr, "mariadb-servicio: ");
	fprintf(stderr, f, a, b);
	fputc('\n', stderr);
}

static int carpeta_de(const char *r)
{
	struct stat st;

	/* (si ya está, sin mkdir: en Hispa-64, mkdir de una que está, en una
	 * carpeta donde no se puede escribir, da EACCES y no EEXIST) */
	if (stat(r, &st) == 0 && S_ISDIR(st.st_mode))
		return 0;
	if (mkdir(r, 0700) == 0 || errno == EEXIST)
		return 0;
	dice("no se puede crear %s: %s", r, strerror(errno));
	return -1;
}

static int quita(const char *r, const struct stat *st, int tipo, struct FTW *f)
{
	(void)st; (void)f;
	if (tipo == FTW_DP)
		return rmdir(r) ? -1 : 0;
	return unlink(r) ? -1 : 0;
}

static int borra_arbol(const char *r)
{
	struct stat st;

	if (lstat(r, &st))
		return errno == ENOENT ? 0 : -1;
	return nftw(r, quita, 16, FTW_DEPTH | FTW_PHYS);
}

/* 24 letras y cifras al azar (sin sesgo: se descarta lo que no cabe) */
static int clave_al_azar(char *c, int n)
{
	static const char abc[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
	const int m = (int)sizeof abc - 1;
	int i = 0;

	while (i < n) {
		unsigned char b[64];
		ssize_t k = getrandom(b, sizeof b, 0);
		int j;

		if (k <= 0) {
			if (k < 0 && errno == EINTR)
				continue;
			return -1;
		}
		for (j = 0; j < k && i < n; j++)
			if (b[j] < 256 / m * m)
				c[i++] = abc[b[j] % m];
	}
	c[n] = 0;
	return 0;
}

static int escribe_todo(int fd, const char *d, size_t n)
{
	while (n) {
		ssize_t k = write(fd, d, n);
		if (k < 0) {
			if (errno == EINTR)
				continue;
			return -1;
		}
		d += k;
		n -= (size_t)k;
	}
	return 0;
}

/* escribir aparte, fsync y renombrar */
static int guarda(const char *r, const char *d, mode_t modo)
{
	char t[1200];
	int fd;

	snprintf(t, sizeof t, "%s.nuevo", r);
	fd = open(t, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, modo);
	if (fd < 0)
		return -1;
	if (escribe_todo(fd, d, strlen(d)) || fsync(fd)) {
		close(fd);
		unlink(t);
		return -1;
	}
	close(fd);
	return rename(t, r);
}

static int pon_opciones(const char **v, int n, int primera, const char *datadir)
{
	static char o_dd[1100], o_sock[1100], o_pid[1100], o_tmp[1100];

	v[n++] = "MARIADBD";
	v[n++] = "--defaults-file=" CNF;
	if (geteuid() == 0)
		v[n++] = "--user=root";
	if (strcmp(carpeta, CARPETA_STD) || primera) {
		snprintf(o_dd, sizeof o_dd, "--datadir=%s", datadir);
		v[n++] = o_dd;
	}
	if (strcmp(carpeta, CARPETA_STD)) {
		snprintf(o_sock, sizeof o_sock, "--socket=%s/mariadb.sock", carpeta);
		snprintf(o_pid, sizeof o_pid, "--pid-file=%s/mariadb.pid", carpeta);
		snprintf(o_tmp, sizeof o_tmp, "--tmpdir=%s/tmp", carpeta);
		v[n++] = o_sock;
		v[n++] = o_pid;
		v[n++] = o_tmp;
	}
	return n;
}

/* la primera vez: la base del sistema en datos.nuevo, y luego datos */
static int crea_base(const char *datos)
{
	char nuevo[1100], cnf[1100], clave[25], sql[800], cuerpo[1400];
	const char *v[MAX_OPC];
	int n, tubo[2], fd, est;
	pid_t p;
	struct stat st;

	snprintf(nuevo, sizeof nuevo, "%s.nuevo", datos);
	snprintf(cnf, sizeof cnf, "%s/root.cnf", carpeta);
	if (stat(SISTEMA_SQL, &st)) {
		dice("falta %s%s: el paquete no está entero", SISTEMA_SQL, "");
		return -1;
	}
	if (borra_arbol(nuevo)) {
		dice("no se puede quitar %s (de una vez anterior): %s", nuevo, strerror(errno));
		return -1;
	}
	if (carpeta_de(nuevo))
		return -1;
	if (clave_al_azar(clave, 24)) {
		dice("sin azar (getrandom): %s%s", strerror(errno), "");
		return -1;
	}
	snprintf(cuerpo, sizeof cuerpo,
		 "# la cuenta de administrador de MariaDB (la crea MARIADB-SERVICIO la primera vez)\n"
		 "# MARIADB --defaults-extra-file=%s\n[client]\nuser=root\npassword=%s\n", cnf, clave);
	if (guarda(cnf, cuerpo, 0600)) {
		dice("no se puede guardar %s: %s", cnf, strerror(errno));
		return -1;
	}
	dice("la primera vez: se crea la base del sistema en %s%s", nuevo, "");

	n = pon_opciones(v, 0, 1, nuevo);
	v[n++] = "--bootstrap";
	v[n++] = "--log-warnings=0";
	v[n++] = "--enforce-storage-engine=";
	v[n++] = "--max_allowed_packet=8M";
	v[n++] = "--net_buffer_length=16K";
	v[n] = NULL;
	if (pipe2(tubo, O_CLOEXEC))
		return -1;
	p = fork();
	if (p < 0)
		return -1;
	if (p == 0) {
		dup2(tubo[0], 0);
		execv(MARIADBD, (char *const *)v);
		dice("no se puede arrancar %s: %s", MARIADBD, strerror(errno));
		_exit(127);
	}
	close(tubo[0]);
	signal(SIGPIPE, SIG_IGN);
	fd = open(SISTEMA_SQL, O_RDONLY | O_CLOEXEC);
	est = fd < 0;
	while (!est) {
		char b[16384];
		ssize_t k = read(fd, b, sizeof b);

		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0) {
			est = k < 0;
			break;
		}
		est = escribe_todo(tubo[1], b, (size_t)k);
	}
	if (fd >= 0)
		close(fd);
	/* la contraseña de root (en las tres de «localhost», 127.0.0.1 y ::1):
	 * mysql_native_password, que entiende todo cliente (también mysqlnd de
	 * PHP); la del nombre del equipo, fuera (con skip-name-resolve no vale) */
	snprintf(sql, sizeof sql,
		 "\nUPDATE mysql.global_priv SET priv=JSON_SET(priv, '$.plugin', 'mysql_native_password', "
		 "'$.authentication_string', PASSWORD('%s')) WHERE User='root';\n"
		 "DELETE FROM mysql.global_priv WHERE Host NOT IN ('localhost', '127.0.0.1', '::1');\n"
		 "DELETE FROM mysql.proxies_priv WHERE Host NOT IN ('localhost', '127.0.0.1', '::1');\n", clave);
	if (!est)
		est = escribe_todo(tubo[1], sql, strlen(sql));
	close(tubo[1]);
	memset(sql, 0, sizeof sql);
	memset(clave, 0, sizeof clave);
	memset(cuerpo, 0, sizeof cuerpo);
	while (waitpid(p, &n, 0) < 0 && errno == EINTR)
		;
	if (est || !WIFEXITED(n) || WEXITSTATUS(n) != 0) {
		dice("la base del sistema no se ha podido crear (MARIADBD --bootstrap: %s%s); se volverá a intentar",
		     WIFEXITED(n) ? "acaba con error" : "muerto por una señal", est ? ", y no se le ha podido dar todo" : "");
		return -1;
	}
	sync();
	if (rename(nuevo, datos)) {
		dice("no se puede renombrar %s: %s", nuevo, strerror(errno));
		return -1;
	}
	dice("la base del sistema, creada; la cuenta «root», con su contraseña en %s%s", cnf, "");
	return 0;
}

int main(int argc, char **argv)
{
	char datos[1024], tmp[1024], mysql[1100];
	const char *v[MAX_OPC];
	int i, n;
	struct stat st;

	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--carpeta") && i + 1 < argc)
			carpeta = argv[++i];
		else if (!strcmp(argv[i], "--")) {
			i++;
			break;
		} else {
			fprintf(stderr, "uso: MARIADB-SERVICIO [--carpeta CARPETA] [-- OPCIONES DE MARIADBD...]\n");
			return 2;
		}
	}
	if (strlen(carpeta) > 400) {
		dice("la carpeta es demasiado larga%s%s", "", "");
		return 2;
	}
	umask(077);
	snprintf(datos, sizeof datos, "%s/datos", carpeta);
	snprintf(tmp, sizeof tmp, "%s/tmp", carpeta);
	snprintf(mysql, sizeof mysql, "%s/mysql", datos);
	if (carpeta_de(carpeta) || carpeta_de(tmp))
		return 1;
	if (stat(mysql, &st) || !S_ISDIR(st.st_mode)) {
		if (stat(datos, &st) == 0) {
			/* datos sin «mysql»: no es nuestra o está rota; no se toca */
			dice("%s está, pero sin la base del sistema (mysql): no se toca; si sobra, quítela%s", datos, "");
			return 1;
		}
		if (crea_base(datos))
			return 1;
	}
	n = pon_opciones(v, 0, 0, datos);
	for (; i < argc && n < MAX_OPC - 1; i++)
		v[n++] = argv[i];
	v[n] = NULL;
	execv(MARIADBD, (char *const *)v);
	dice("no se puede arrancar %s: %s", MARIADBD, strerror(errno));
	return 1;
}
