/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/seguridad/ajustes/seguridad.c - Hispa-64, tanda 7:
 * SEGURIDAD, los ajustes de la seguridad y la red privada (docs/64/HISPA-64.md,
 * sección 45): el cortafuegos, el Escudo al momento, entrar por SSH y
 * Tailscale. Es la página «Seguridad» de Ajustes (mientras no haya Ajustes,
 * su ventana: Inicio › Seguridad) y lo que lo pone todo en marcha al arrancar.
 *
 *   SEGURIDAD                    cómo está todo
 *   SEGURIDAD --ventana          la ventana (cambiar algo pide la contraseña
 *                                de un administrador: ADMIN --ventana)
 *   SEGURIDAD pon CLAVE=VALOR... (uid 0) lo cambia, lo guarda y lo aplica ya
 *   SEGURIDAD cortafuegos        lo que dice el núcleo (/dev/cortafuegos)
 *   SEGURIDAD --arranque         (VENTANAS, al arrancar, como uid 0) aplica lo
 *                                guardado: el cortafuegos y los servicios
 *                                (ESCUDOD, SSHD, TAILSCALE, WG)
 *   SEGURIDAD --cortafuegos      [servidor] solo el cortafuegos (el servicio
 *                                «cortafuegos» del gestor, al arrancar)
 *
 * [servidor] En la edición servidor (HISPA_EDICION=servidor), lo de por
 * omisión cambia: sshd=si y sshd_desde=todos (el cortafuegos, encendido, deja
 * entrar solo por SSH y lo que se abra con cf_abrir); y SSHD no lo arranca ni
 * lo para SEGURIDAD sino el gestor de servicios (SERVICIO arranca|para sshd).
 *
 * Lo guardado: /casa/.hispa/seguridad.txt (solo uid 0; HISPA_SEGURIDAD=ruta
 * para las pruebas), «clave=valor»:
 *   cortafuegos=si|no   (si)     lo que entra sin pedirlo se queda fuera
 *   cf_ping=si|no       (si)     contestar al ping
 *   cf_tunel=confia|normal (confia)  lo que llega por Tailscale o WireGuard, todo
 *   cf_abrir=22/tcp:local,...    puertos abiertos (todos|local|tunel)
 *   cf_reserva=8443/tcp:150,...  [servidor] puertos TCP que solo puede ligar ese
 *                                uid (y uid 0): en la edición servidor, por
 *                                omisión, el del Panel (8443) y el de su reto
 *                                de acme (8089), para el nginx del panel (150);
 *                                lo cambia el ayudante del Panel con el puerto
 *   escudo=si|no        (si)     el Escudo al momento (ESCUDOD)
 *   sshd=si|no          (no)     dejar entrar por SSH (SSHD)
 *   sshd_puerto=22
 *   sshd_desde=local|tunel|todos (local)  desde dónde (el cortafuegos)
 *   sshd_contrasena=si|no (si)   con contraseña (si no, solo con llave)
 * Los servicios que arranca, con su pid en /casa/.hispa/seg/NOMBRE.pid (sin
 * casa, /tmp/.hispa-seg; solo si la carpeta es de uid 0 y nadie más escribe;
 * los pid de Hispa-64 no se repiten: parar es mandar SIGTERM a ese, si es de
 * ese programa, y nada más) y lo que dicen en .../NOMBRE.txt.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"
#include "estilo.h"

/* ---- lo guardado ---- */
#define MAX_CLAVES 24
static char claves[MAX_CLAVES][24], valores[MAX_CLAVES][160];
static int n_claves;
static const char *conf_ruta(void)
{
	static char r[300];
	const char *e = getenv("HISPA_SEGURIDAD");
	if (e && e[0])
		return e;
	if (access("/casa/.hispa", F_OK) == 0)
		return "/casa/.hispa/seguridad.txt";
	return "/tmp/.hispa/seguridad.txt";
	(void)r;
}

/* [servidor] ¿la edición servidor? lo dice el núcleo (/etc/hispa-edicion; no
 * se puede falsear, ni se pierde por el camino: ADMIN, SSH...); si no lo
 * tiene (Linux: las pruebas), HISPA_EDICION */
static int servidor(void)
{
	static int v = -1;
	char t[32];
	const char *e;
	int f, n;
	if (v >= 0)
		return v;
	f = open("/etc/hispa-edicion", O_RDONLY | O_CLOEXEC);
	if (f >= 0) {
		n = read(f, t, sizeof t - 1);
		close(f);
		v = n >= 8 && !strncmp(t, "servidor", 8);
		return v;
	}
	e = getenv("HISPA_EDICION");
	v = e && !strcmp(e, "servidor");
	return v;
}

/* [servidor] (Claude 1, 23/12/2026) las cuentas con el 2FA del Panel dado de
 * alta (en /casa/.hispa/panel/2fa.txt, «CUENTA:SECRETO:...»; HISPA_PANEL_DIR
 * en las pruebas), separadas por comas, en l; cuántas */
static int cuentas_con_2fa(char *l, size_t cabe)
{
	char r[400], t[256];
	const char *d = getenv("HISPA_PANEL_DIR");
	FILE *f;
	int n = 0;
	l[0] = 0;
	if (d && d[0])
		snprintf(r, sizeof r, "%s/2fa.txt", d);
	else
		snprintf(r, sizeof r, "%s/.hispa/panel/2fa.txt", access("/casa/.hispa", F_OK) == 0 ? "/casa" : "/tmp");
	f = fopen(r, "re");
	if (!f)
		return 0;
	while (fgets(t, sizeof t, f)) {
		char *c = strchr(t, ':');
		if (t[0] == '#' || !c || c == t || !strncmp(t, "alta:", 5) || c[1] == ':' || c[1] == '\n' || !c[1])
			continue;
		*c = 0;
		if (strlen(l) + strlen(t) + 3 < cabe)
			snprintf(l + strlen(l), cabe - strlen(l), "%s%s", n ? ", " : "", t);
		n++;
	}
	fclose(f);
	return n;
}

static int si(const char *c);

/* [servidor] el aviso, si con la contraseña por SSH hay cuentas con 2FA (que
 * es solo del Panel): por SSH, la contraseña sola basta */
static void avisa_contrasena_sin_2fa(void)
{
	char l[200];
	if (!servidor() || !si("sshd_contrasena") || !cuentas_con_2fa(l, sizeof l))
		return;
	printf("SEGURIDAD: AVISO: SSH con contraseña NO lleva segundo factor. El 2FA de «%s» es solo\n"
	       "  para el Panel: por SSH se entra con la contraseña sola. Lo más seguro, solo con llave:\n"
	       "  ADMIN SEGURIDAD pon sshd_contrasena=no\n", l);
}

static const char *pord(const char *c)
{
	if (servidor() && !strcmp(c, "sshd"))
		return "si";
	if (servidor() && !strcmp(c, "sshd_desde"))
		return "todos";
	/* (07/12/2026) el puerto del Panel y el de su reto, solo del nginx del
	 * panel (uid 150), aunque esté parado: ni PHP ni el nginx de las webs */
	if (!strcmp(c, "cf_reserva"))
		return servidor() ? "8443/tcp:150,8089/tcp:150" : "";
	static const char *d[][2] = { { "cortafuegos", "si" }, { "cf_ping", "si" }, { "cf_tunel", "confia" }, { "cf_abrir", "" },
		{ "escudo", "si" }, { "sshd", "no" }, { "sshd_puerto", "22" }, { "sshd_desde", "local" }, { "sshd_contrasena", "si" } };
	unsigned i;
	for (i = 0; i < sizeof d / sizeof d[0]; i++)
		if (!strcmp(d[i][0], c))
			return d[i][1];
	return 0;
}

static void lee_conf(void)
{
	FILE *f = fopen(conf_ruta(), "r");
	char l[220];
	n_claves = 0;
	if (!f)
		return;
	while (fgets(l, sizeof l, f) && n_claves < MAX_CLAVES) {
		char *e = strchr(l, '=');
		int n = strlen(l);
		while (n && (l[n - 1] == '\n' || l[n - 1] == '\r' || l[n - 1] == ' '))
			l[--n] = 0;
		if (l[0] == '#' || !e || e - l >= 24)
			continue;
		*e = 0;
		if (!pord(l))
			continue;
		copia(claves[n_claves], l, sizeof claves[0]);
		copia(valores[n_claves], e + 1, sizeof valores[0]);
		n_claves++;
	}
	fclose(f);
}

static const char *val(const char *c)
{
	int i;
	for (i = 0; i < n_claves; i++)
		if (!strcmp(claves[i], c))
			return valores[i];
	return pord(c) ? pord(c) : "";
}

static int si(const char *c) { return !strcmp(val(c), "si"); }

static int pon_val(const char *c, const char *v)
{
	int i;
	if (!pord(c))
		return -1;
	for (i = 0; i < n_claves; i++)
		if (!strcmp(claves[i], c)) {
			copia(valores[i], v, sizeof valores[0]);
			return 0;
		}
	if (n_claves >= MAX_CLAVES)
		return -1;
	copia(claves[n_claves], c, sizeof claves[0]);
	copia(valores[n_claves++], v, sizeof valores[0]);
	return 0;
}

static int guarda_conf(void)
{
	char t[400];
	FILE *f;
	int i;
	const char *r = conf_ruta();
	snprintf(t, sizeof t, "%s.nue", r);
	{
		/* (la carpeta, si no está: /tmp/.hispa) */
		char c[300], *b;
		copia(c, r, sizeof c);
		b = strrchr(c, '/');
		if (b && b != c) {
			*b = 0;
			mkdir(c, 0700);
		}
	}
	f = fopen(t, "w");
	if (!f)
		return -1;
	fchmod(fileno(f), 0600);
	fprintf(f, "# Hispa-64: la seguridad (SEGURIDAD; docs/64/HISPA-64.md, sección 45)\n");
	for (i = 0; i < n_claves; i++)
		fprintf(f, "%s=%s\n", claves[i], valores[i]);
	if (fclose(f) != 0)
		return -1;
	return rename(t, r);
}

/* ¿vale el valor para la clave? */
static int vale(const char *c, const char *v)
{
	if (!strcmp(c, "cortafuegos") || !strcmp(c, "cf_ping") || !strcmp(c, "escudo") || !strcmp(c, "sshd") || !strcmp(c, "sshd_contrasena"))
		return !strcmp(v, "si") || !strcmp(v, "no");
	if (!strcmp(c, "cf_tunel"))
		return !strcmp(v, "confia") || !strcmp(v, "normal");
	if (!strcmp(c, "sshd_desde"))
		return !strcmp(v, "local") || !strcmp(v, "tunel") || !strcmp(v, "todos");
	if (!strcmp(c, "sshd_puerto")) {
		int p = atoi(v);
		return p > 0 && p < 65536 && strspn(v, "0123456789") == strlen(v);
	}
	if (!strcmp(c, "cf_abrir"))
		return strspn(v, "0123456789/tcpudp:todosloaclunel,") == strlen(v) && strlen(v) < 150;
	if (!strcmp(c, "cf_reserva"))
		return strspn(v, "0123456789/tcp:,") == strlen(v) && strlen(v) < 150;
	return 0;
}

/* ---- los servicios ---- */
/* (07/12/2026, MEDIO) Los pid, donde solo llega uid 0: antes, en
 * /tmp/.hispa-seg, que cualquier cuenta podía crear antes o escribir (en
 * Hispa-64 los permisos van por la ruta, y /tmp lo escribe cualquiera): una
 * cuenta ponía en ESCUDOD.pid el pid del gestor de servicios y, al apagar el
 * Escudo, SEGURIDAD (uid 0) le mandaba SIGTERM. Ahora, con casa,
 * /casa/.hispa/seg (el núcleo no deja ni verla a las cuentas); sin casa no hay
 * cuentas y sigue en /tmp. En los dos casos, antes de fiarse: una carpeta de
 * verdad, del mismo uid y sin escritura para el grupo ni los demás (si no,
 * no se usa); y antes de mandar una señal, que el pid sea de ese programa
 * (/proc/PID/exe, si el sistema lo dice; si no, que sea el primero de su
 * sesión, como los arranca SEGURIDAD). */
static const char *carpeta_serv(void)
{
	return access("/casa/.hispa", F_OK) == 0 ? "/casa/.hispa/seg" : "/tmp/.hispa-seg";
}

/* ¿se puede fiar uno de la carpeta? (crear: la crea si no está) */
static int carpeta_buena(int crear)
{
	struct stat s;
	const char *c = carpeta_serv();
	if (crear)
		mkdir(c, 0700);
	/* (una carpeta de verdad, no un enlace; nuestra y que nadie más escriba) */
	if (lstat(c, &s) < 0)
		return 0;
	if (!S_ISDIR(s.st_mode) || s.st_uid != geteuid() || (s.st_mode & 022)) {
		if (crear)
			fprintf(stderr, "SEGURIDAD: %s no es una carpeta de uid %d solo suya (dueño %d, modo %o): no se usa\n", c, (int)geteuid(),
				(int)s.st_uid, (unsigned)(s.st_mode & 07777));
		return 0;
	}
	return 1;
}

static const char *ruta_prog(const char *nombre, char *d, int cabe)
{
	const char *b = getenv("HISPA_PROGS");
	snprintf(d, cabe, "%s/%s", b && b[0] ? b : "", nombre);
	return d;
}

/* ¿es p de verdad «nombre» (el que arrancó SEGURIDAD)? */
static int es_el_programa(int p, const char *nombre)
{
	char e[64], r[300], v[300];
	ssize_t n;
	pid_t s;
	snprintf(e, sizeof e, "/proc/%d/exe", p);
	n = readlink(e, v, sizeof v - 1);
	if (n > 0) {
		const char *b;
		v[n] = 0;
		/* (Linux: « (deleted)» si se ha cambiado el programa debajo) */
		if (n > 10 && !strcmp(v + n - 10, " (deleted)"))
			v[n - 10] = 0;
		ruta_prog(nombre, r, sizeof r);
		b = strrchr(v, '/');
		return !strcmp(v, r) || !strcmp(b ? b + 1 : v, nombre);
	}
	/* (Hispa-64: /proc/PID/exe y getsid de otro proceso no se pueden mirar
	 * hoy; ahí vale la carpeta, de solo uid 0, y que los pid no se repiten)
	 * el primero de su sesión: SEGURIDAD los arranca con setsid */
	s = getsid(p);
	return s < 0 || s == p;
}

static int pid_de(const char *nombre)
{
	char r[200], t[32];
	int f, n;
	if (!carpeta_buena(0))
		return 0;
	snprintf(r, sizeof r, "%s/%s.pid", carpeta_serv(), nombre);
	f = open(r, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
	if (f < 0)
		return 0;
	n = read(f, t, sizeof t - 1);
	close(f);
	if (n <= 0)
		return 0;
	t[n] = 0;
	n = atoi(t);
	if (n > 1 && kill(n, 0) == 0 && es_el_programa(n, nombre))
		return n;
	return 0;
}

/* [servidor] SSHD, por el gestor de servicios: «SERVICIO orden sshd» */
static int corre(const char *nombre, const char *a1, char *d, int cabe);
static int por_gestor(const char *nombre, const char *orden)
{
	char r[300], t[400];
	pid_t h;
	int e, p[2];
	if (!servidor() || strcmp(nombre, "SSHD"))
		return -1;
	ruta_prog("SERVICIO", r, sizeof r);
	if (access(r, X_OK) < 0 || pipe2(p, O_CLOEXEC) < 0)
		return -1;
	h = fork();
	if (h < 0)
		return -1;
	if (!h) {
		dup2(p[1], 1);
		execl(r, r, orden, "sshd", (char *)0);
		_exit(127);
	}
	close(p[1]);
	e = read(p[0], t, sizeof t - 1);
	close(p[0]);
	waitpid(h, &e, 0);
	return WIFEXITED(e) && WEXITSTATUS(e) == 0 ? 0 : 1;
}

/* [servidor] ¿está en marcha SSHD según el gestor? */
static int sshd_en_marcha_gestor(void)
{
	char r[300], t[2000];
	pid_t h;
	int e, p[2], n = 0, k;
	ruta_prog("SERVICIO", r, sizeof r);
	if (pipe2(p, O_CLOEXEC) < 0)
		return 0;
	h = fork();
	if (h < 0)
		return 0;
	if (!h) {
		dup2(p[1], 1);
		execl(r, r, "estado", "sshd", (char *)0);
		_exit(127);
	}
	close(p[1]);
	while (n < (int)sizeof t - 1 && (k = read(p[0], t + n, sizeof t - 1 - n)) > 0)
		n += k;
	t[n] = 0;
	close(p[0]);
	waitpid(h, &e, 0);
	return strstr(t, "Estado:      en marcha") != 0;
}

/* arranca «nombre args...» suelto (en su sesión), con su pid apuntado */
static int arranca(const char *nombre, const char *a1, const char *a2)
{
	char r[300], pr[200], lg[200];
	pid_t h;
	int f;
	if (por_gestor(nombre, "arranca") >= 0)
		return 0;
	if (pid_de(nombre))
		return 0;	/* (ya está) */
	ruta_prog(nombre, r, sizeof r);
	if (access(r, X_OK) < 0)
		return -1;
	/* (sin una carpeta de fiar, no se arranca: luego no se podría parar) */
	if (!carpeta_buena(1)) {
		printf("SEGURIDAD: %s no se arranca: la carpeta de los pid (%s) no es de fiar\n", nombre, carpeta_serv());
		return -1;
	}
	snprintf(lg, sizeof lg, "%s/%s.txt", carpeta_serv(), nombre);
	h = fork();
	if (h < 0)
		return -1;
	if (!h) {
		int z = open("/dev/null", O_RDONLY), g = open(lg, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
		setsid();
		signal(SIGCHLD, SIG_DFL);
		if (z >= 0)
			dup2(z, 0);
		if (g >= 0) {
			dup2(g, 1);
			dup2(g, 2);
		}
		execl(r, r, a1, a2, (char *)0);
		_exit(127);
	}
	snprintf(pr, sizeof pr, "%s/%s.pid", carpeta_serv(), nombre);
	f = open(pr, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (f >= 0) {
		dprintf(f, "%d\n", (int)h);
		close(f);
	}
	printf("SEGURIDAD: %s en marcha (proceso %d)\n", nombre, (int)h);
	return 0;
}

static void para(const char *nombre)
{
	char pr[200];
	int p;
	if (por_gestor(nombre, "para") >= 0) {
		printf("SEGURIDAD: %s, parado (el gestor de servicios)\n", nombre);
		return;
	}
	/* (pid_de: solo de una carpeta de fiar y si el pid es de ese programa) */
	p = pid_de(nombre);
	if (p > 1) {
		kill(p, SIGTERM);
		printf("SEGURIDAD: %s, parado (proceso %d)\n", nombre, p);
	}
	if (carpeta_buena(0)) {
		snprintf(pr, sizeof pr, "%s/%s.pid", carpeta_serv(), nombre);
		unlink(pr);
	}
}

/* una orden y su salida (para TAILSCALE ...): lo que dice, en d */
static int corre(const char *nombre, const char *a1, char *d, int cabe)
{
	char r[300];
	int t[2], n = 0, e;
	pid_t h;
	d[0] = 0;
	ruta_prog(nombre, r, sizeof r);
	/* (con O_CLOEXEC: un servicio que la orden deje suelto no se queda con la
	 * tubería, y la lectura acaba cuando acaba la orden) */
	if (pipe2(t, O_CLOEXEC) < 0)
		return -1;
	h = fork();
	if (h < 0)
		return -1;
	if (!h) {
		dup2(t[1], 1);
		close(t[0]);
		execl(r, r, a1, (char *)0);
		_exit(127);
	}
	close(t[1]);
	for (;;) {
		int k = read(t[0], d + n, cabe - 1 - n);
		if (k <= 0)
			break;
		n += k;
		if (n >= cabe - 1)
			break;
	}
	d[n] = 0;
	close(t[0]);
	waitpid(h, &e, 0);
	return WIFEXITED(e) ? WEXITSTATUS(e) : -1;
}

/* ---- el cortafuegos ---- */
static int aplica_cortafuegos(void)
{
	char t[1200], ab[200], *c, *s;
	int k = 0, f, r;
#define PON(...) do { if (k < (int)sizeof t) k += snprintf(t + k, sizeof t - k, __VA_ARGS__); } while (0)
	PON("borrar\nactivo=%s\nping=%s\ntunel=%s\n", si("cortafuegos") ? "si" : "no", si("cf_ping") ? "si" : "no",
		      !strcmp(val("cf_tunel"), "normal") ? "normal" : "confia");
	copia(ab, val("cf_abrir"), sizeof ab);
	for (c = strtok_r(ab, ",", &s); c; c = strtok_r(0, ",", &s))
		if (c[0])
			PON("abrir=%s\n", c);
	if (si("sshd"))
		PON("abrir=%s/tcp:%s\n", val("sshd_puerto"), val("sshd_desde"));
	/* (las reservas: «borrar» no las quita; una mal escrita, el núcleo la rechaza) */
	copia(ab, val("cf_reserva"), sizeof ab);
	for (c = strtok_r(ab, ",", &s); c; c = strtok_r(0, ",", &s))
		if (c[0])
			PON("reserva=%s\n", c);
#undef PON
	if (k >= (int)sizeof t) {
		printf("SEGURIDAD: demasiadas reglas para el cortafuegos\n");
		return -1;
	}
	f = open("/dev/cortafuegos", O_WRONLY | O_CLOEXEC);
	if (f < 0) {
		printf("SEGURIDAD: no se abre /dev/cortafuegos: %s\n", strerror(errno));
		return -1;
	}
	r = write(f, t, k);
	close(f);
	if (r != k) {
		printf("SEGURIDAD: el núcleo no acepta las reglas: %s\n", strerror(errno));
		return -1;
	}
	return 0;
}

static int lee_cortafuegos(char *d, int cabe)
{
	/* (HISPA_CORTAFUEGOS=archivo: lo que diría el núcleo, para las capturas en el anfitrión) */
	const char *e = getenv("HISPA_CORTAFUEGOS");
	int f = open(e && e[0] ? e : "/dev/cortafuegos", O_RDONLY | O_CLOEXEC), n;
	d[0] = 0;
	if (f < 0)
		return -1;
	n = read(f, d, cabe - 1);
	close(f);
	if (n < 0)
		n = 0;
	d[n] = 0;
	return n;
}

static int campo(const char *t, const char *c, char *d, int cabe)
{
	int n = strlen(c);
	const char *p = t;
	while (p && *p) {
		if (!strncmp(p, c, n) && p[n] == '=') {
			int k = 0;
			p += n + 1;
			while (*p && *p != '\n' && k < cabe - 1)
				d[k++] = *p++;
			d[k] = 0;
			return 1;
		}
		p = strchr(p, '\n');
		if (p)
			p++;
	}
	d[0] = 0;
	return 0;
}

static const char *ambito_txt(const char *a)
{
	return !strcmp(a, "local") ? "la red de casa" : !strcmp(a, "tunel") ? "Tailscale o WireGuard" : "cualquier sitio";
}

/* ---- la orden ---- */
static int aplica_servicios(int al_arrancar)
{
	if (si("escudo"))
		arranca("ESCUDOD", "--servicio", 0);
	else
		para("ESCUDOD");
	if (si("sshd"))
		arranca("SSHD", "--servicio", 0);
	else
		para("SSHD");
	if (al_arrancar) {
		char d[200];
		corre("TAILSCALE", "--arranque", d, sizeof d);
		corre("WG", "--arranque", d, sizeof d);
	}
	return 0;
}

static void enseña(void)
{
	char t[4096], v[200];
	int hay_cf = lee_cortafuegos(t, sizeof t) >= 0;
	/* [fase 3] sin ser uid 0 no se ve /casa/.hispa (lo niega el núcleo): lo
	 * guardado no se puede leer, y lo que saldría de ahí serían los valores de
	 * por omisión (p. ej. «con contraseña o con llave» con SSH solo con llave).
	 * Se dice, y lo que sale de lo guardado no se enseña */
	int a_ciegas = geteuid() != 0 && !getenv("HISPA_SEGURIDAD") && access("/casa", F_OK) == 0 && access("/casa/.hispa", F_OK) != 0;
	if (a_ciegas)
		printf("Seguridad de este equipo (lo que se ve sin ser administrador; lo guardado y entero: ADMIN SEGURIDAD):\n\n");
	else
		printf("Seguridad de este equipo (lo guardado en %s):\n\n", conf_ruta());
	if (hay_cf) {
		campo(t, "activo", v, sizeof v);
		printf("  Cortafuegos: %s\n", !strcmp(v, "si") ? "[OK] encendido: lo que llega sin pedirlo se queda fuera" : "[!] apagado: todo lo que llega, pasa");
		campo(t, "bloqueados", v, sizeof v);
		printf("    bloqueados desde el arranque: %s; ping: %s; Tailscale y WireGuard: %s\n", v, si("cf_ping") ? "contesta" : "no contesta",
		       !strcmp(val("cf_tunel"), "normal") ? "con las mismas reglas" : "se confía en todo lo que llega");
		{
			const char *p = t;
			while ((p = strstr(p, "abrir="))) {
				char r[80], *dp;
				int k = 0;
				p += 6;
				while (*p && *p != '\n' && k < 79)
					r[k++] = *p++;
				r[k] = 0;
				dp = strrchr(r, ':');
				if (dp)
					*dp++ = 0;
				printf("    abierto: %s, desde %s\n", r, ambito_txt(dp ? dp : "todos"));
			}
		}
	} else
		printf("  Cortafuegos: [!] este núcleo no lo tiene (/dev/cortafuegos)\n");
	/* (los pid están en /casa/.hispa/seg: sin ser uid 0, no se ven) */
	if (a_ciegas)
		printf("  Escudo al momento: [i] sin ser administrador no se ve (ADMIN SEGURIDAD)\n");
	else
		printf("  Escudo al momento: %s\n", si("escudo") ? (pid_de("ESCUDOD") ? "[OK] encendido (ESCUDOD en marcha)" : "[!] encendido, pero ESCUDOD no está en marcha")
								 : "[!] apagado");
	if (a_ciegas && !servidor())
		printf("  Entrar por SSH: [i] sin ser administrador no se ve (ADMIN SEGURIDAD)\n");
	else
		printf("  Entrar por SSH: %s\n", si("sshd") ? ((servidor() ? sshd_en_marcha_gestor() : pid_de("SSHD")) ? "[OK] sí" : "[!] sí, pero SSHD no está en marcha") : "[i] no (apagado)");
	if (hay_cf) {
		campo(t, "vetos", v, sizeof v);
		if (v[0] && strcmp(v, "0"))
			printf("    IP vetadas ahora por intentos fallidos: %s (SEGURIDAD cortafuegos: cuáles)\n", v);
	}
	if (si("sshd") && !a_ciegas)
		printf("    puerto %s, desde %s, %s\n", val("sshd_puerto"), ambito_txt(val("sshd_desde")),
		       si("sshd_contrasena") ? "con contraseña o con llave" : "solo con llave");
	if (corre("TAILSCALE", "", t, sizeof t) >= 0 && t[0]) {
		char *l = strtok(t, "\n");
		printf("  Tailscale: %s\n", l ? l : "");
	}
}

static int orden_pon(int argc, char **argv)
{
	int i, cambia_sshd = 0, cambia_escudo = 0;
	if (geteuid() != 0) {
		printf("SEGURIDAD: hace falta ser administrador (ADMIN SEGURIDAD pon ...).\n");
		return 1;
	}
	lee_conf();
	for (i = 0; i < argc; i++) {
		char c[40], *e = strchr(argv[i], '=');
		if (!e || e - argv[i] >= (int)sizeof c) {
			printf("SEGURIDAD: «%s» no es CLAVE=VALOR\n", argv[i]);
			return 1;
		}
		memcpy(c, argv[i], e - argv[i]);
		c[e - argv[i]] = 0;
		if (!pord(c) || !vale(c, e + 1)) {
			printf("SEGURIDAD: «%s» no vale\n", argv[i]);
			return 1;
		}
		if (!strncmp(c, "sshd", 4))
			cambia_sshd = 1;
		if (!strcmp(c, "escudo"))
			cambia_escudo = 1;
		pon_val(c, e + 1);
	}
	if (guarda_conf() < 0) {
		printf("SEGURIDAD: no se puede guardar %s: %s\n", conf_ruta(), strerror(errno));
		return 1;
	}
	aplica_cortafuegos();
	avisa_contrasena_sin_2fa();
	if (cambia_sshd) {
		para("SSHD");
		if (si("sshd")) {
			sleep(1);
			arranca("SSHD", "--servicio", 0);
		}
	}
	if (cambia_escudo)
		si("escudo") ? arranca("ESCUDOD", "--servicio", 0) : (para("ESCUDOD"), 0);
	printf("SEGURIDAD: guardado y aplicado\n");
	return 0;
}

static int orden(int argc, char **argv)
{
	signal(SIGCHLD, SIG_DFL);
	setvbuf(stdout, 0, _IOLBF, 0);
	if (argc >= 1 && !strcmp(argv[0], "--arranque")) {
		if (geteuid() != 0)
			return 1;
		lee_conf();
		aplica_cortafuegos();
		aplica_servicios(1);
		return 0;
	}
	if (argc >= 1 && !strcmp(argv[0], "--cortafuegos")) {
		/* [servidor] el servicio «cortafuegos»: lo guardado, solo el cortafuegos */
		char t[4096], v[64];
		if (geteuid() != 0) {
			printf("SEGURIDAD: hace falta ser administrador\n");
			return 1;
		}
		lee_conf();
		if (aplica_cortafuegos() < 0)
			return 1;
		printf("SEGURIDAD: el cortafuegos, %s", si("cortafuegos") ? "encendido" : "APAGADO");
		if (lee_cortafuegos(t, sizeof t) >= 0) {
			const char *p = t;
			int n = 0;
			while ((p = strstr(p, "abrir="))) {
				int k = 0;
				p += 6;
				printf("%s", n++ ? ", " : "; abierto: ");
				while (p[k] && p[k] != '\n' && k < 60)
					putchar(p[k++]);
			}
			if (!n)
				printf("; nada abierto");
			campo(t, "ping", v, sizeof v);
			printf("; ping: %s\n", v);
		} else
			printf("\n");
		return 0;
	}
	if (argc >= 1 && !strcmp(argv[0], "pon"))
		return orden_pon(argc - 1, argv + 1);
	if (argc >= 1 && !strcmp(argv[0], "cortafuegos")) {
		char t[4096];
		if (lee_cortafuegos(t, sizeof t) < 0) {
			printf("SEGURIDAD: no está /dev/cortafuegos\n");
			return 1;
		}
		fputs(t, stdout);
		return 0;
	}
	if (argc >= 1 && argv[0][0]) {
		printf("SEGURIDAD: la seguridad de este equipo.\n"
		       "  SEGURIDAD                   cómo está\n"
		       "  SEGURIDAD --ventana         la ventana\n"
		       "  SEGURIDAD pon CLAVE=VALOR   cambiarlo (administrador): cortafuegos, cf_ping, cf_tunel,\n"
		       "                              cf_abrir, cf_reserva, escudo, sshd, sshd_puerto, sshd_desde, sshd_contrasena\n"
		       "  SEGURIDAD cortafuegos       lo que dice el núcleo del cortafuegos\n");
		return argv[0][0] == '-' && strcmp(argv[0], "--ayuda") ? 1 : 0;
	}
	lee_conf();
	enseña();
	return 0;
}

/* ===================== la ventana ===================== */
#define AN_V 660
#define AL_V 650
static lienzo L;
static int v, sucio = 1, foco, n_ctl, mira_t;
static char aviso[200], cf_txt[4096], ts_txt[4096], ts_eq[4096];
static u32 t_mira;

enum { C_CF, C_PING, C_TUNEL, C_ESCUDO, C_ABRIR_ESCUDO, C_SSHD, C_DESDE_LOCAL, C_DESDE_TUNEL, C_DESDE_TODOS, C_CONTRASENA, C_TS, C_N };
struct ctl { int x, y, an, al, vivo; };
static struct ctl ctl[C_N];

static int dentro(const struct ctl *b, int x, int y)
{
	return b->vivo && x >= b->x && x < b->x + b->an && y >= b->y && y < b->y + b->al;
}

/* el icono de «bien» (círculo con ✓) o «cuidado» (triángulo con !): forma y color */
static void icono(int x, int y, int bien)
{
	if (bien) {
		lz_circulo(&L, (x + 9) * 16, (y + 9) * 16, 9 * 16, es->bien);
		lz_linea(&L, (x + 5) * 16, (y + 9) * 16, (x + 8) * 16, (y + 13) * 16, 40, es->campo);
		lz_linea(&L, (x + 8) * 16, (y + 13) * 16, (x + 14) * 16, (y + 5) * 16, 40, es->campo);
	} else {
		int xy[6] = { (x + 9) * 16, y * 16, (x + 18) * 16, (y + 17) * 16, x * 16, (y + 17) * 16 };
		lz_poligono(&L, xy, 3, es->mal);
		lz_rect(&L, x + 8, y + 5, 2, 7, es->campo);
		lz_rect(&L, x + 8, y + 13, 2, 2, es->campo);
	}
}

/* (lo que no es ni bueno ni malo: un círculo con una «i») */
static void icono_info(int x, int y)
{
	lz_circulo(&L, (x + 9) * 16, (y + 9) * 16, 9 * 16, es->tinta_gris);
	lz_circulo(&L, (x + 9) * 16, (y + 9) * 16, 7 * 16, es->fondo2);
	lz_rect(&L, x + 8, y + 4, 2, 2, es->tinta_gris);
	lz_rect(&L, x + 8, y + 7, 2, 7, es->tinta_gris);
}

static int ts_desconectado(void)
{
	return !strncmp(ts_txt, "Tailscale: desconectado", 23) || !ts_txt[0];
}

static void marca_foco(int k)
{
	if (foco == k && ctl[k].vivo)
		lz_marco_grueso(&L, ctl[k].x - 3, ctl[k].y - 3, ctl[k].an + 6, ctl[k].al + 6, 2, es->acento);
}

static void casilla(int k, int x, int y, const char *t, int marcada, int activa)
{
	struct ctl *c = &ctl[k];
	c->x = x, c->y = y, c->an = 26 + lz_ui_ancho(t), c->al = 22, c->vivo = activa;
	lz_rect(&L, x, y + 3, 16, 16, es->campo);
	lz_marco_grueso(&L, x, y + 3, 16, 16, marcada ? 2 : 1, activa ? es->raya_fuerte : es->raya);
	if (marcada) {
		lz_linea(&L, (x + 3) * 16, (y + 11) * 16, (x + 7) * 16, (y + 15) * 16, 36, activa ? es->acento : es->tinta_gris);
		lz_linea(&L, (x + 7) * 16, (y + 15) * 16, (x + 13) * 16, (y + 7) * 16, 36, activa ? es->acento : es->tinta_gris);
	}
	lz_ui(&L, x + 24, y + 17, t, activa ? es->tinta : es->tinta_gris);
	marca_foco(k);
}

/* una opción de un grupo (el círculo con su punto) */
static void opcion(int k, int x, int y, const char *t, int elegida, int activa)
{
	struct ctl *c = &ctl[k];
	c->x = x, c->y = y, c->an = 24 + lz_ui_ancho(t), c->al = 22, c->vivo = activa;
	lz_circulo(&L, (x + 8) * 16, (y + 11) * 16, 8 * 16, activa ? es->raya_fuerte : es->raya);
	lz_circulo(&L, (x + 8) * 16, (y + 11) * 16, 6 * 16, es->campo);
	if (elegida)
		lz_circulo(&L, (x + 8) * 16, (y + 11) * 16, 4 * 16, activa ? es->acento : es->tinta_gris);
	(elegida ? lz_ui_negrita : lz_ui)(&L, x + 22, y + 17, t, activa ? es->tinta : es->tinta_gris);
	marca_foco(k);
}

static void boton(int k, int x, int y, const char *t)
{
	struct ctl *c = &ctl[k];
	c->x = x, c->y = y, c->an = lz_ui_ancho(t) + 28, c->al = 30, c->vivo = 1;
	lz_redondeado(&L, x, y, c->an, c->al, 6, es->fondo2);
	lz_marco_redondeado(&L, x, y, c->an, c->al, 6, es->raya_fuerte);
	lz_ui(&L, x + 14, y + 20, t, es->tinta);
	marca_foco(k);
}

/* una tarjeta: el fondo, el borde y el título; da la «y» de dentro */
static int tarjeta(int y, int al, const char *titulo)
{
	lz_redondeado(&L, 16, y, L.an - 32, al, 8, es->fondo2);
	lz_marco_redondeado(&L, 16, y, L.an - 32, al, 8, es->raya);
	lz_ui_negrita(&L, 30, y + 24, titulo, es->tinta);
	return y + 34;
}

static void lee_todo(void)
{
	lee_conf();
	if (lee_cortafuegos(cf_txt, sizeof cf_txt) < 0)
		cf_txt[0] = 0;
	if (corre("TAILSCALE", "", ts_txt, sizeof ts_txt) < 0)
		ts_txt[0] = 0;
	if (corre("TAILSCALE", "equipos", ts_eq, sizeof ts_eq) < 0)
		ts_eq[0] = 0;
	sucio = 1;
}

static void pinta(void)
{
	char t[400], v1[100];
	int y, x, k;
	int cf = si("cortafuegos"), ssh = si("sshd");

	lz_sin_recorte(&L);
	lz_rect(&L, 0, 0, L.an, L.al, es->fondo);
	/* la cabecera: un escudo de una tinta y el título */
	{
		/* (un escudo de una tinta, con su ✓ en el color del fondo) */
		int e[12] = { 30 * 16, 14 * 16, 48 * 16, 20 * 16, 46 * 16, 38 * 16, 30 * 16, 50 * 16, 14 * 16, 38 * 16, 12 * 16, 20 * 16 };
		lz_poligono(&L, e, 6, es->acento);
		lz_linea(&L, 23 * 16, 32 * 16, 28 * 16, 37 * 16, 48, es->fondo);
		lz_linea(&L, 28 * 16, 37 * 16, 37 * 16, 26 * 16, 48, es->fondo);
	}
	lz_ui_tamano(20);
	lz_ui_negrita(&L, 62, 36, "Seguridad", es->tinta);
	lz_ui_tamano(13);
	lz_ui(&L, 62, 54, "El cortafuegos, el Escudo, entrar por SSH y Tailscale", es->tinta_gris);
	y = 70;
	/* el cortafuegos */
	k = tarjeta(y, 152, "Cortafuegos");
	campo(cf_txt, "bloqueados", v1, sizeof v1);
	if (!cf_txt[0])
		copia(t, "Este núcleo no tiene cortafuegos (/dev/cortafuegos)", sizeof t);
	else if (cf)
		fmt(t, sizeof t, "Encendido: lo que llega sin pedirlo se queda fuera (%s bloqueados)", v1[0] ? v1 : "0");
	else
		copia(t, "Apagado: todo lo que llega de la red, pasa", sizeof t);
	icono(30, k, cf && cf_txt[0]);
	lz_ui(&L, 56, k + 14, t, es->tinta);
	casilla(C_CF, 30, k + 26, "Bloquear lo que llega sin pedirlo", cf, 1);
	casilla(C_PING, 30, k + 52, "Contestar al «ping» (que otros vean que el equipo está)", si("cf_ping"), cf);
	casilla(C_TUNEL, 30, k + 78, "Dejar pasar todo lo que llega por Tailscale o WireGuard", strcmp(val("cf_tunel"), "normal") != 0, cf);
	y += 162;
	/* el Escudo */
	k = tarjeta(y, 96, "Escudo (antivirus)");
	if (si("escudo"))
		copia(t, "Revisa al momento lo que se descarga, se copia y se va a ejecutar", sizeof t);
	else
		copia(t, "Al momento, apagado: solo revisa cuando se le pide", sizeof t);
	icono(30, k, si("escudo"));
	lz_ui(&L, 56, k + 14, t, es->tinta);
	casilla(C_ESCUDO, 30, k + 26, "Revisar al momento", si("escudo"), 1);
	boton(C_ABRIR_ESCUDO, L.an - 32 - 16 - lz_ui_ancho("Abrir el Escudo") - 28, k + 22, "Abrir el Escudo");
	y += 106;
	/* SSH */
	k = tarjeta(y, 130, "Entrar por SSH");
	if (ssh)
		fmt(t, sizeof t, "Se puede entrar desde %s (puerto %s), %s", ambito_txt(val("sshd_desde")), val("sshd_puerto"),
		    si("sshd_contrasena") ? "con contraseña o llave" : "solo con llave");
	else
		copia(t, "Nadie puede entrar en este equipo por SSH", sizeof t);
	if (ssh)
		icono(30, k, 1);
	else
		icono_info(30, k);
	lz_ui(&L, 56, k + 14, t, es->tinta);
	casilla(C_SSHD, 30, k + 26, "Dejar entrar por SSH", ssh, 1);
	lz_ui(&L, 50, k + 70, "Desde:", ssh ? es->tinta : es->tinta_gris);
	x = 50 + lz_ui_ancho("Desde:") + 12;
	opcion(C_DESDE_LOCAL, x, k + 54, "la red de casa", !strcmp(val("sshd_desde"), "local"), ssh);
	x += ctl[C_DESDE_LOCAL].an + 14;
	opcion(C_DESDE_TUNEL, x, k + 54, "Tailscale", !strcmp(val("sshd_desde"), "tunel"), ssh);
	x += ctl[C_DESDE_TUNEL].an + 14;
	opcion(C_DESDE_TODOS, x, k + 54, "cualquier sitio", !strcmp(val("sshd_desde"), "todos"), ssh);
	casilla(C_CONTRASENA, 50, k + 80, "Con contraseña (si no, solo con llave)", si("sshd_contrasena"), ssh);
	y += 140;
	/* Tailscale */
	k = tarjeta(y, L.al - y - 30, "Tailscale (la red privada)");
	{
		char l1[200];
		int i = 0, n = 0, conectado = strstr(ts_txt, "Este equipo:") != 0;
		const char *p = ts_txt, *b = ts_desconectado() ? "Conectar" : "Desconectar";
		while (*p && *p != '\n' && i < (int)sizeof l1 - 1)
			l1[i++] = *p++;
		l1[i] = 0;
		if (!ts_txt[0])
			copia(l1, "No está TAILSCALE en este equipo", sizeof l1);
		if (conectado)
			icono(30, k, 1);
		else
			icono_info(30, k);
		lz_ui(&L, 56, k + 14, l1, es->tinta);
		boton(C_TS, L.an - 32 - 16 - lz_ui_ancho(b) - 28, k - 30, b);
		/* los equipos («nombre|ip|estado|sistema|...»): el nombre, la IP y si
		 * está (un círculo lleno con «en línea», vacío con «desconectado») */
		p = ts_eq;
		while (*p && n < 4) {
			char l[300], *c[6];
			int j = 0, yy = k + 28 + n * 22, en_linea;
			i = 0;
			while (*p && *p != '\n' && i < (int)sizeof l - 1)
				l[i++] = *p++;
			if (*p)
				p++;
			l[i] = 0;
			c[0] = l;
			for (i = 0; l[i] && j < 5; i++)
				if (l[i] == '|')
					l[i] = 0, c[++j] = l + i + 1;
			if (j < 3)
				continue;
			en_linea = !strcmp(c[2], "en línea");
			lz_circulo(&L, 64 * 16, (yy + 11) * 16, 5 * 16, en_linea ? es->bien : es->tinta_gris);
			if (!en_linea)
				lz_circulo(&L, 64 * 16, (yy + 11) * 16, 3 * 16, es->fondo2);
			lz_ui_negrita(&L, 78, yy + 16, c[0], es->tinta);
			lz_ui(&L, 290, yy + 16, c[1], es->tinta);
			lz_ui(&L, 420, yy + 16, c[2], en_linea ? es->tinta : es->tinta_gris);
			lz_ui(&L, 530, yy + 16, c[3], es->tinta_gris);
			n++;
		}
		if (conectado && !n)
			lz_ui(&L, 56, k + 44, "(no hay más equipos en la red)", es->tinta_gris);
	}
	/* abajo: lo último que ha pasado */
	lz_ui(&L, 18, L.al - 16, aviso[0] ? aviso : "Tab: siguiente · Espacio: cambiar · Esc: cerrar", es->tinta_gris);
	so_mapa(v, 0, 0, L.an, L.al, L.p, L.paso);
	sucio = 0;
}

/* cambia algo: SEGURIDAD pon (con ADMIN si no se es administrador) */
static void cambia(const char *a1, const char *a2)
{
	char r[300], ra[300];
	pid_t h;
	int e = 1;
	ruta_prog("SEGURIDAD", r, sizeof r);
	ruta_prog("ADMIN", ra, sizeof ra);
	signal(SIGCHLD, SIG_DFL);
	h = fork();
	if (!h) {
		int z = open("/dev/null", O_WRONLY);
		if (z >= 0)
			dup2(z, 1);
		if (geteuid() == 0)
			execl(r, r, "pon", a1, a2, (char *)0);
		else
			execl(ra, ra, "--ventana", "SEGURIDAD", "pon", a1, a2, (char *)0);
		_exit(127);
	}
	if (h > 0)
		waitpid(h, &e, 0);
	signal(SIGCHLD, SIG_IGN);
	if (h > 0 && WIFEXITED(e) && WEXITSTATUS(e) == 0)
		fmt(aviso, sizeof aviso, "Hecho: %s%s%s", a1, a2 ? " " : "", a2 ? a2 : "");
	else
		fmt(aviso, sizeof aviso, "No se ha cambiado (hace falta la contraseña de un administrador)");
	dice("SEGURIDAD: %s", aviso);
	lee_todo();
}

static void activa(int k)
{
	char t[60];
	switch (k) {
	case C_CF: cambia(si("cortafuegos") ? "cortafuegos=no" : "cortafuegos=si", 0); break;
	case C_PING: cambia(si("cf_ping") ? "cf_ping=no" : "cf_ping=si", 0); break;
	case C_TUNEL: cambia(strcmp(val("cf_tunel"), "normal") ? "cf_tunel=normal" : "cf_tunel=confia", 0); break;
	case C_ESCUDO: cambia(si("escudo") ? "escudo=no" : "escudo=si", 0); break;
	case C_SSHD: cambia(si("sshd") ? "sshd=no" : "sshd=si", 0); break;
	case C_DESDE_LOCAL: cambia("sshd_desde=local", 0); break;
	case C_DESDE_TUNEL: cambia("sshd_desde=tunel", 0); break;
	case C_DESDE_TODOS: cambia("sshd_desde=todos", 0); break;
	case C_CONTRASENA: cambia(si("sshd_contrasena") ? "sshd_contrasena=no" : "sshd_contrasena=si", 0); break;
	case C_ABRIR_ESCUDO:
		so_lanza("ESCUDO", "--ventana");
		copia(aviso, "Abriendo el Escudo...", sizeof aviso);
		break;
	case C_TS: {
		char r[300], ra[300];
		pid_t h;
		int e;
		const char *o = ts_desconectado() ? "conectar" : "desconectar";
		ruta_prog("TAILSCALE", r, sizeof r);
		ruta_prog("ADMIN", ra, sizeof ra);
		signal(SIGCHLD, SIG_DFL);
		h = fork();
		if (!h) {
			int z = open("/dev/null", O_WRONLY);
			if (z >= 0)
				dup2(z, 1);
			if (geteuid() == 0)
				execl(r, r, o, (char *)0);
			else
				execl(ra, ra, "--ventana", "TAILSCALE", o, (char *)0);
			_exit(127);
		}
		if (h > 0)
			waitpid(h, &e, 0);
		signal(SIGCHLD, SIG_IGN);
		fmt(t, sizeof t, "Tailscale: %s", o);
		copia(aviso, t, sizeof aviso);
		lee_todo();
		break;
	}
	}
	sucio = 1;
}

static void siguiente(int paso)
{
	int i;
	for (i = 0; i < C_N; i++) {
		foco = (foco + paso + C_N) % C_N;
		if (ctl[foco].vivo)
			break;
	}
	sucio = 1;
}

static int ventana(void)
{
	so_suceso s;
	signal(SIGCHLD, SIG_IGN);
	estilo_elige();
	letras_inicia();
	v = so_ventana("Seguridad", AN_V, AL_V);
	if (!v || !lz_nuevo(&L, AN_V, AL_V))
		return 1;
	so_centra(v);
	lee_todo();
	n_ctl = C_N;
	foco = C_CF;
	dice("SEGURIDAD: la ventana (tema %s)", es->nombre);
	while (v > 0) {
		if ((int)(so_tics() - t_mira) >= 0) {
			/* (cada 5 s: lo que cuenta el cortafuegos y Tailscale) */
			t_mira = so_tics() + 5 * so_hz();
			if (mira_t++)
				lee_todo();
		}
		if (sucio)
			pinta();
#ifdef OFI_HISPA64
		/* (sin esperar: cada 5 s se mira otra vez lo que cuenta el núcleo) */
		if (!so_lee_suceso(v, &s, 0)) {
			so_duerme(so_hz() / 20 ? so_hz() / 20 : 1);
			continue;
		}
#else
		/* (en el anfitrión, el guion avanza al esperar) */
		if (!so_lee_suceso(v, &s, 1))
			continue;
#endif
		switch (s.clase) {
		case SO_TECLA:
			if (s.tecla == SO_ESC)
				v = -v;
			else if (s.tecla == SO_TAB)
				siguiente(1);
			else if (s.tecla == SO_T_MAYUS_TAB)
				siguiente(-1);
			else if (s.tecla == ' ' || s.tecla == SO_INTRO)
				activa(foco);
			break;
		case SO_BAJA: {
			int k;
			for (k = 0; k < C_N; k++)
				if (dentro(&ctl[k], s.x, s.y)) {
					foco = k;
					activa(k);
					break;
				}
			break;
		}
		case SO_FOCO: sucio = 1; break;
		case SO_TAMANO: sucio = 1; break;
		case SO_CERRAR:
		case SO_SALE: v = -v; break;
		}
	}
	so_cierra_ventana(-v);
	return 0;
}

int ofi_principal(const char *args)
{
	char a[600], *argv[16];
	int argc = 0;
	char *s, *p;
	copia(a, args ? args : "", sizeof a);
	/* (los argumentos, separados; «...» juntos) */
	for (p = a; *p && argc < 15;) {
		while (*p == ' ')
			p++;
		if (!*p)
			break;
		if (*p == '"') {
			s = ++p;
			while (*p && *p != '"')
				p++;
		} else {
			s = p;
			while (*p && *p != ' ')
				p++;
		}
		if (*p)
			*p++ = 0;
		argv[argc++] = s;
	}
	argv[argc] = 0;
	if (argc >= 1 && !strcmp(argv[0], "--ventana"))
		return ventana();
	return orden(argc, argv);
}
