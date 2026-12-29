/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/panel.c - el Panel Hispa (docs/64/PANEL.md):
 *
 *   PANEL --servicio [--puerto 8090] [--directo IP:PUERTO]   PANELD (uid 150; los dos, solo pruebas)
 *   PANEL --ayudante                 el ayudante (uid 0)
 *   PANEL --cron                     CRON, las tareas programadas (uid 0)
 *   PANEL --copia NOMBRE             hacer la copia programada NOMBRE (uid 0)
 *   PANEL 2fa CUENTA                 (administrador) dar de alta el 2FA aquí
 *   PANEL alta CUENTA                (administrador) un código para darlo de alta en la web (15 minutos, una vez)
 *   PANEL huella                     la huella SHA-256 del certificado del panel
 *   PANEL 2fa-quita CUENTA           (administrador) quitar el 2FA (se perdió el móvil)
 *                                    (también el de una cuenta que ya no es de administrador o ya no existe)
 *   [fase 3, Hispa-Servidor]
 *   PANEL --primera [CUENTA]         la primera entrada guiada (uid 0; la arranca ENTRAR)
 *   PANEL primera [CUENTA]           (administrador) repetirla
 *   PANEL desde tunel|local|todos    (administrador) desde dónde se abre el panel
 *   PANEL nginx                      (administrador) nginx delante del panel (TLS, 8443)
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <stdint.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "comun.h"
#include "cuentas.h"

int paneld_main(int argc, char **argv);
int ayudante_main(void);
int ayudante_consola(int argc, char **argv);
int primera_main(int argc, char **argv);
const char *ruta_cron(void);
int nombre_valido_archivo(const char *s);

/* ---- los usuarios (como SERVICIO) ---- */
static long uid_de(const char *n, char *casa, size_t cabe)
{
	static const struct { const char *n; unsigned uid; } sis[] = {
		{ "hora", 120 }, { "web", 130 }, { "datos", 140 }, { "panel", 150 }, { "nadie", 65534 },
	};
	char r[400], l[200];
	FILE *f;
	size_t i;
	copia(casa, "/", cabe);
	if (!strcmp(n, "root"))
		return 0;
	for (i = 0; i < sizeof sis / sizeof *sis; i++)
		if (!strcmp(sis[i].n, n)) {
			snprintf(casa, cabe, "%s/.servicios", p_casa());
			return sis[i].uid;
		}
	snprintf(r, sizeof r, "%s/.hispa/servicios/usuarios.txt", p_casa());
	f = fopen(r, "re");
	if (f) {
		while (fgets(l, sizeof l, f)) {
			char *c = strchr(l, ':');
			if (!c || l[0] == '#')
				continue;
			*c = 0;
			if (!strcmp(l, n)) {
				long u = strtol(c + 1, 0, 10);
				fclose(f);
				snprintf(casa, cabe, "%s/.servicios", p_casa());
				return u >= 100 && u <= 999 ? u : -1;
			}
		}
		fclose(f);
	}
	{
		cu_usuario u[CU_MAX];
		int k = cu_lee(u, CU_MAX), j = k > 0 ? cu_busca(u, k, n) : -1;
		if (j >= 0) {
			snprintf(casa, cabe, "%s/%s", p_casa(), n);
			return u[j].uid;
		}
	}
	return -1;
}

/* las comillas agrupan; sin intérprete */
static int parte(char *t, char **a, int max)
{
	int n = 0;
	while (*t && n < max - 1) {
		while (*t == ' ' || *t == '\t')
			t++;
		if (!*t)
			break;
		if (*t == '"') {
			a[n++] = ++t;
			while (*t && *t != '"')
				t++;
		} else {
			a[n++] = t;
			while (*t && *t != ' ' && *t != '\t')
				t++;
		}
		if (*t)
			*t++ = 0;
	}
	a[n] = 0;
	return n;
}

/* ---- CRON ---- */
#define MAX_TRABAJOS 32
static struct trabajo {
	pid_t pid;
	int64_t desde;
	int avisado;
	char linea[120];
} TR[MAX_TRABAJOS];
static volatile sig_atomic_t acaba;
static void al_acabar(int s)
{
	(void)s;
	acaba = 1;
}

static void lanza_trabajo(const char *linea, const char *usuario, const char *orden)
{
	char casa[400], o[600], *a[64], ru[500];
	long uid = uid_de(usuario, casa, sizeof casa);
	int i, libre = -1;
	pid_t h;
	if (uid < 0) {
		p_apunta("«%s»: el usuario «%s» no existe", linea, usuario);
		return;
	}
	for (i = 0; i < MAX_TRABAJOS; i++)
		if (!TR[i].pid) {
			libre = i;
			break;
		}
	if (libre < 0) {
		p_apunta("«%s»: hay %d tareas en marcha: esta vez no", linea, MAX_TRABAJOS);
		return;
	}
	copia(o, orden, sizeof o);
	if (parte(o, a, 64) < 1)
		return;
	if (!strchr(a[0], '/')) {
		snprintf(ru, sizeof ru, "%s%s%s", p_progs(), p_progs()[strlen(p_progs()) - 1] == '/' ? "" : "/", a[0]);
		a[0] = ru;
	}
	h = fork();
	if (h == 0) {
		char e[6][300], *env[7];
		int nul = open("/dev/null", O_RDONLY), fd;
		setsid();
		signal(SIGPIPE, SIG_DFL);
		signal(SIGTERM, SIG_DFL);
		signal(SIGCHLD, SIG_DFL);
		if (nul >= 0)
			dup2(nul, 0);
		dup2(2, 1);
		for (fd = 3; fd < 256; fd++)
			close(fd);
		if (uid && !p_prueba()) {
			if (setgroups(0, 0) < 0 || setresgid(uid, uid, uid) < 0 || setresuid(uid, uid, uid) < 0)
				_exit(126);
			if (setresuid(0, 0, 0) == 0 || geteuid() == 0)
				_exit(126);
		}
		prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
		if (chdir(casa) < 0 && chdir("/") < 0)
			_exit(126);
		snprintf(e[0], 300, "PATH=%s", p_progs());
		snprintf(e[1], 300, "HOME=%s", casa);
		snprintf(e[2], 300, "TZ=%s", getenv("TZ") ? getenv("TZ") : "Europe/Madrid");
		snprintf(e[3], 300, "HISPA_EDICION=servidor");
		snprintf(e[4], 300, "USER=%s", usuario);
		snprintf(e[5], 300, "LOGNAME=%s", usuario);
		for (fd = 0; fd < 6; fd++)
			env[fd] = e[fd];
		env[6] = 0;
		execve(a[0], a, env);
		fprintf(stderr, "cron: no se puede ejecutar %s: %s\n", a[0], strerror(errno));
		_exit(127);
	}
	if (h < 0) {
		p_apunta("«%s»: no se puede lanzar: %s", linea, strerror(errno));
		return;
	}
	TR[libre].pid = h;
	TR[libre].desde = ahora_s();
	TR[libre].avisado = 0;
	copia(TR[libre].linea, linea, sizeof TR[libre].linea);
	p_apunta("tarea (proceso %d, como %s): %s", (int)h, usuario, linea);
}

static void mira_trabajos(void)
{
	int i, st;
	int64_t t = ahora_s();
	for (i = 0; i < MAX_TRABAJOS; i++) {
		pid_t w;
		if (TR[i].pid <= 1)
			continue;
		w = waitpid(TR[i].pid, &st, WNOHANG);
		if (w == TR[i].pid) {
			if (!WIFEXITED(st) || WEXITSTATUS(st))
				p_apunta("tarea (proceso %d) acaba con %s %d: %s", (int)TR[i].pid, WIFEXITED(st) ? "el código" : "la señal",
					 WIFEXITED(st) ? WEXITSTATUS(st) : WTERMSIG(st), TR[i].linea);
			TR[i].pid = 0;
			continue;
		}
		/* una hora como mucho: SIGTERM al grupo y, 10 s después, SIGKILL */
		if (t - TR[i].desde > 3600 && !TR[i].avisado) {
			p_apunta("tarea (proceso %d) lleva una hora: se para: %s", (int)TR[i].pid, TR[i].linea);
			kill(-TR[i].pid, SIGTERM);
			TR[i].avisado = 1;
		} else if (t - TR[i].desde > 3610 && TR[i].avisado == 1) {
			kill(-TR[i].pid, SIGKILL);
			TR[i].avisado = 2;
		}
	}
}

static void ronda_cron(const struct tm *tm)
{
	char *t = lee_archivo(ruta_cron(), 1 << 20, 0), *l, *q;
	if (!t)
		return;
	for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
		cron_cuando c;
		const char *resto;
		char us[32], *o;
		size_t k = 0;
		if (l[0] == '#' || !l[0] || cron_analiza(l, &c, &resto) < 0)
			continue;
		while (resto[k] && resto[k] != ' ' && resto[k] != '\t' && k < sizeof us - 1) {
			us[k] = resto[k];
			k++;
		}
		us[k] = 0;
		o = (char *)resto + k;
		while (*o == ' ' || *o == '\t')
			o++;
		if (!us[0] || !*o)
			continue;
		if (cron_toca(&c, tm->tm_min, tm->tm_hour, tm->tm_mday, tm->tm_mon + 1, tm->tm_wday))
			lanza_trabajo(l, us, o);
	}
	free(t);
}

static int cron_main(void)
{
	int64_t ultimo = ahora_s() / 60;
	if (geteuid() != 0 && !p_prueba()) {
		p_apunta("CRON tiene que ser uid 0");
		return 1;
	}
	signal(SIGTERM, al_acabar);
	signal(SIGINT, al_acabar);
	signal(SIGPIPE, SIG_IGN);
	p_apunta("CRON: las tareas de %s, cada minuto", ruta_cron());
	while (!acaba) {
		int64_t t = ahora_s(), m = t / 60;
		int espera = (int)(60 - t % 60);
		mira_trabajos();
		if (m != ultimo) {
			if (m < ultimo)
				p_apunta("la hora ha ido hacia atrás: no se repite nada");
			else {
				time_t tt = (time_t)(m * 60);
				struct tm tm;
				if (m > ultimo + 1)
					p_apunta("la hora ha saltado %lld minutos: no se hacen los de en medio", (long long)(m - ultimo - 1));
				localtime_r(&tt, &tm);
				ronda_cron(&tm);
			}
			ultimo = m;
		}
		poll(0, 0, (espera > 5 ? 5 : espera) * 1000);
	}
	{
		int i;
		for (i = 0; i < MAX_TRABAJOS; i++)
			if (TR[i].pid > 1)
				kill(-TR[i].pid, SIGTERM);
	}
	p_apunta("CRON acaba");
	return 0;
}

/* ---- las copias (PANEL --copia NOMBRE): un tar de la web, o el volcado de la base ---- */
static int oct(char *d, size_t n, unsigned long long v)
{
	snprintf(d, n, "%0*llo", (int)n - 1, v);
	return 0;
}

static int tar_cab(int fd, const char *nombre, const struct stat *st, char tipo)
{
	unsigned char h[512];
	size_t n = strlen(nombre);
	unsigned s = 0;
	int i;
	memset(h, 0, sizeof h);
	if (n <= 100)
		memcpy(h, nombre, n);
	else {
		/* prefijo (155) / nombre (100) */
		const char *c = nombre + n - 101, *x = 0;
		for (; *c; c++)
			if (*c == '/' && (size_t)(c - nombre) <= 155) {
				x = c;
				break;
			}
		if (!x || n - (size_t)(x - nombre) - 1 > 100)
			return 1;	/* (demasiado largo: se salta) */
		memcpy(h + 345, nombre, (size_t)(x - nombre));
		memcpy(h, x + 1, n - (size_t)(x - nombre) - 1);
	}
	oct((char *)h + 100, 8, st->st_mode & 07777);
	oct((char *)h + 108, 8, 0);
	oct((char *)h + 116, 8, 0);
	oct((char *)h + 124, 12, tipo == '0' ? (unsigned long long)st->st_size : 0);
	oct((char *)h + 136, 12, (unsigned long long)st->st_mtime);
	memset(h + 148, ' ', 8);
	h[156] = tipo;
	memcpy(h + 257, "ustar", 6);
	memcpy(h + 263, "00", 2);
	for (i = 0; i < 512; i++)
		s += h[i];
	snprintf((char *)h + 148, 8, "%06o", s);
	h[155] = ' ';
	return escribe_todo(fd, h, 512) < 0 ? -1 : 0;
}

static int tar_dir(int fd, const char *base, const char *rel, long *n)
{
	char r[1400];
	DIR *d;
	struct dirent *e;
	snprintf(r, sizeof r, "%s/%s", base, rel);
	d = opendir(r);
	if (!d)
		return -1;
	while ((e = readdir(d))) {
		char ru[1400], re[1100];
		struct stat st;
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		snprintf(re, sizeof re, "%s%s%s", rel, rel[0] ? "/" : "", e->d_name);
		snprintf(ru, sizeof ru, "%s/%s", base, re);
		if (lstat(ru, &st) < 0)
			continue;
		if (S_ISDIR(st.st_mode)) {
			char rd[1110];
			snprintf(rd, sizeof rd, "%s/", re);
			if (tar_cab(fd, rd, &st, '5') < 0)
				return -1;
			if (tar_dir(fd, base, re, n) < 0)
				return -1;
		} else if (S_ISREG(st.st_mode)) {
			int f = open(ru, O_RDONLY | O_CLOEXEC | O_NOFOLLOW), c;
			char b[65536];
			off_t q = 0;
			if (f < 0)
				continue;
			c = tar_cab(fd, re, &st, '0');
			if (c < 0) {
				close(f);
				return -1;
			}
			if (c > 0) {
				close(f);
				continue;
			}
			while (q < st.st_size) {
				ssize_t k = read(f, b, sizeof b);
				if (k <= 0)
					break;
				if (q + k > st.st_size)
					k = (ssize_t)(st.st_size - q);
				if (escribe_todo(fd, b, (size_t)k) < 0) {
					close(f);
					return -1;
				}
				q += k;
			}
			close(f);
			memset(b, 0, sizeof b);
			/* (si ha encogido mientras, con ceros hasta su tamaño; y el relleno a 512) */
			while (q < st.st_size) {
				size_t k = (size_t)(st.st_size - q) < sizeof b ? (size_t)(st.st_size - q) : sizeof b;
				if (escribe_todo(fd, b, k) < 0)
					return -1;
				q += k;
			}
			if (st.st_size % 512 && escribe_todo(fd, b, 512 - st.st_size % 512) < 0)
				return -1;
			(*n)++;
		}
		/* (los enlaces y lo demás, no: una web no los necesita y podrían llevar fuera) */
	}
	closedir(d);
	return 0;
}

static int poda(const char *dir, const char *nombre, int guardar)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	char t[400][128];
	int n = 0, i, j;
	size_t ln = strlen(nombre);
	while (d && (e = readdir(d)) && n < 400)
		if (!strncmp(e->d_name, nombre, ln) && e->d_name[ln] == '-' && strlen(e->d_name) < 128)
			copia(t[n++], e->d_name, sizeof t[0]);
	if (d)
		closedir(d);
	/* (la fecha va en el nombre: el orden de las letras es el del tiempo) */
	for (i = 0; i < n; i++)
		for (j = i + 1; j < n; j++)
			if (strcmp(t[i], t[j]) > 0) {
				char x[128];
				memcpy(x, t[i], 128);
				memcpy(t[i], t[j], 128);
				memcpy(t[j], x, 128);
			}
	for (i = 0; i < n - guardar; i++) {
		char r[600];
		snprintf(r, sizeof r, "%s/%s", dir, t[i]);
		unlink(r);
		printf("quitada la copia vieja %s\n", t[i]);
	}
	return 0;
}

/* ---- mandar una copia a otro servidor por SFTP (protocolo 3) ----
 * destino: «sftp:USUARIO@EQUIPO:PUERTO:/ruta». Por SSH -s (el cliente de
 * Hispa-64, con la llave del panel: /casa/.hispa/panel/.ssh/id_ed25519);
 * HISPA_PANEL_SFTP=programa, para las pruebas (un SFTPD directamente) */
int destino_valido(const char *d, char *us, char *eq, int *pu, char *ru)
{
	const char *a, *b, *c;
	size_t i;
	if (strncmp(d, "sftp:", 5) || strlen(d) > 290)
		return 0;
	d += 5;
	a = strchr(d, '@');
	if (!a || a == d || a - d > 31)
		return 0;
	b = strchr(a + 1, ':');
	if (!b || b == a + 1 || b - a - 1 > 200)
		return 0;
	c = strchr(b + 1, ':');
	if (!c || c[1] != '/')
		return 0;
	for (i = 0; d + i < a; i++)
		if (!((d[i] >= 'a' && d[i] <= 'z') || (d[i] >= 'A' && d[i] <= 'Z') || (d[i] >= '0' && d[i] <= '9') || d[i] == '.' || d[i] == '-' || d[i] == '_'))
			return 0;
	for (i = 1; a + i < b; i++)
		if (!((a[i] >= 'a' && a[i] <= 'z') || (a[i] >= 'A' && a[i] <= 'Z') || (a[i] >= '0' && a[i] <= '9') || a[i] == '.' || a[i] == '-'))
			return 0;
	if (a[1] == '-' || d[0] == '-')
		return 0;
	*pu = atoi(b + 1);
	if (*pu < 1 || *pu > 65535)
		return 0;
	for (i = 1; c[i]; i++)
		if (!((c[i] >= 'a' && c[i] <= 'z') || (c[i] >= 'A' && c[i] <= 'Z') || (c[i] >= '0' && c[i] <= '9') || c[i] == '.' || c[i] == '-' || c[i] == '_' || c[i] == '/'))
			return 0;
	if (strstr(c, "/..") || strstr(c, "//"))
		return 0;
	if (us) {
		memcpy(us, d, a - d);
		us[a - d] = 0;
		memcpy(eq, a + 1, b - a - 1);
		eq[b - a - 1] = 0;
		strcpy(ru, c + 1);
	}
	return 1;
}

static int sf_lee(int fd, uint8_t *t, uint8_t *b, uint32_t cabe, uint32_t *n)
{
	uint8_t c[4];
	uint32_t l;
	if (lee_todo(fd, c, 4) < 0)
		return -1;
	l = (uint32_t)c[0] << 24 | (uint32_t)c[1] << 16 | (uint32_t)c[2] << 8 | c[3];
	if (l < 1 || l > cabe + 1 || lee_todo(fd, t, 1) < 0 || (l > 1 && lee_todo(fd, b, l - 1) < 0))
		return -1;
	*n = l - 1;
	return 0;
}

static void p32(uint8_t *p, uint32_t v)
{
	p[0] = v >> 24;
	p[1] = v >> 16;
	p[2] = v >> 8;
	p[3] = v;
}

static uint32_t g32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* espera el STATUS de id; 0 si es FX_OK */
static int sf_estado(int fd, uint32_t id, uint8_t *b, uint32_t cabe)
{
	uint8_t t;
	uint32_t n;
	if (sf_lee(fd, &t, b, cabe, &n) < 0 || t != 101 || n < 8 || g32(b) != id)
		return -1;
	if (g32(b + 4)) {
		uint32_t ml = n >= 12 ? g32(b + 8) : 0;
		printf("SFTP: el otro dice %u: %.*s\n", g32(b + 4), (int)(ml < n - 12 ? ml : 0), (char *)b + 12);
		return -1;
	}
	return 0;
}

int sftp_sube(const char *local, const char *nombre, const char *destino)
{
	char us[40], eq[210], ru[300], rr[700], pu_t[16], ud[260];
	int pu, a[2], b[2], fl, r = -1;
	pid_t h;
	static uint8_t m[70000];
	uint32_t n, id = 1, hl = 0, k;
	uint8_t t, man[256];
	uint64_t of = 0;
	const char *prueba = p_prueba() ? p_env("HISPA_PANEL_SFTP") : 0;
	if (!destino_valido(destino, us, eq, &pu, ru) || !nombre_valido_archivo(nombre))
		return -1;
	snprintf(rr, sizeof rr, "%s%s%s", ru, ru[strlen(ru) - 1] == '/' ? "" : "/", nombre);
	fl = open(local, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
	if (fl < 0 || pipe2(a, O_CLOEXEC) < 0 || pipe2(b, O_CLOEXEC) < 0)
		return -1;
	snprintf(pu_t, sizeof pu_t, "%d", pu);
	snprintf(ud, sizeof ud, "%s@%s", us, eq);
	h = fork();
	if (h == 0) {
		char e0[300], *env[3];
		const char *argv[12];
		int k2 = 0;
		dup2(a[0], 0);
		dup2(b[1], 1);
		snprintf(e0, sizeof e0, "HOME=%s", p_dir_panel());
		env[0] = e0;
		env[1] = "PATH=/";
		env[2] = 0;
		if (prueba) {
			/* (las pruebas: el SFTPD de la prueba, con la carpeta de «destino» como casa) */
			snprintf(e0, sizeof e0, "HOME=%s", p_env("HISPA_PANEL_SFTP_CASA") ? p_env("HISPA_PANEL_SFTP_CASA") : "/tmp");
			argv[0] = prueba;
			argv[1] = 0;
		} else {
			static char ssh[400];
			snprintf(ssh, sizeof ssh, "%s%sSSH", p_progs(), p_progs()[strlen(p_progs()) - 1] == '/' ? "" : "/");
			argv[k2++] = ssh;
			argv[k2++] = "-s";
			argv[k2++] = "-T";
			argv[k2++] = "--acepta-nuevo";
			argv[k2++] = "-p";
			argv[k2++] = pu_t;
			argv[k2++] = ud;
			argv[k2++] = "sftp";
			argv[k2] = 0;
		}
		execve(argv[0], (char *const *)argv, env);
		_exit(127);
	}
	close(a[0]);
	close(b[1]);
	if (h < 0)
		goto fin;
	/* INIT, VERSION */
	p32(m, 5);
	m[4] = 1;
	p32(m + 5, 3);
	if (escribe_todo(a[1], m, 9) < 0 || sf_lee(b[0], &t, m, sizeof m, &n) < 0 || t != 2) {
		printf("SFTP: %s no contesta como un servidor de SFTP\n", ud);
		goto fin;
	}
	/* OPEN (escribir, crear, vaciar) */
	{
		uint32_t lr = (uint32_t)strlen(rr), l = 1 + 4 + 4 + lr + 4 + 4;
		p32(m, l);
		m[4] = 3;
		p32(m + 5, id);
		p32(m + 9, lr);
		memcpy(m + 13, rr, lr);
		p32(m + 13 + lr, 0x02 | 0x08 | 0x10);
		p32(m + 17 + lr, 0);
		if (escribe_todo(a[1], m, 4 + l) < 0 || sf_lee(b[0], &t, m, sizeof m, &n) < 0)
			goto fin;
		if (t != 102 || n < 8 || g32(m) != id || (hl = g32(m + 4)) > sizeof man || hl + 8 > n) {
			printf("SFTP: no se puede crear %s en %s\n", rr, ud);
			goto fin;
		}
		memcpy(man, m + 8, hl);
	}
	/* WRITE, a trozos de 32 KB */
	for (;;) {
		static uint8_t d[32768];
		ssize_t c = read(fl, d, sizeof d);
		uint32_t l;
		if (c < 0)
			goto fin;
		if (c == 0)
			break;
		id++;
		l = 1 + 4 + 4 + hl + 8 + 4 + (uint32_t)c;
		p32(m, l);
		m[4] = 6;
		p32(m + 5, id);
		p32(m + 9, hl);
		memcpy(m + 13, man, hl);
		k = 13 + hl;
		p32(m + k, (uint32_t)(of >> 32));
		p32(m + k + 4, (uint32_t)of);
		p32(m + k + 8, (uint32_t)c);
		memcpy(m + k + 12, d, c);
		if (escribe_todo(a[1], m, 4 + l) < 0 || sf_estado(b[0], id, m, sizeof m) < 0)
			goto fin;
		of += c;
	}
	/* CLOSE */
	id++;
	p32(m, 1 + 4 + 4 + hl);
	m[4] = 4;
	p32(m + 5, id);
	p32(m + 9, hl);
	memcpy(m + 13, man, hl);
	if (escribe_todo(a[1], m, 13 + hl) < 0 || sf_estado(b[0], id, m, sizeof m) < 0)
		goto fin;
	printf("copia mandada a %s:%s (%llu octetos, por SFTP)\n", ud, rr, (unsigned long long)of);
	r = 0;
fin:
	close(fl);
	close(a[1]);
	close(b[0]);
	if (h > 1) {
		int st;
		if (r < 0)
			kill(h, SIGTERM);
		waitpid(h, &st, 0);
	}
	return r;
}

static int copia_main(const char *nombre)
{
	char r[400], *t, *l, *q, que[300] = "", dir[400], f[32], dest[700];
	int guardar = 7, hay = 0;
	char destino[300] = "";
	time_t ti = time(0);
	struct tm tm;
	if (!nombre_valido(nombre, 31)) {
		printf("PANEL: ese nombre de copia no vale\n");
		return 2;
	}
	snprintf(r, sizeof r, "%s/copias.txt", p_dir_panel());
	t = lee_archivo(r, 1 << 20, 0);
	if (t) {
		for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
			char *c[4] = { l, 0, 0, 0 };
			int k;
			for (k = 1; k < 4; k++) {
				char *x = strchr(c[k - 1], '|');
				if (!x)
					break;
				*x = 0;
				c[k] = x + 1;
			}
			if (k == 4 && !strcmp(c[0], nombre)) {
				char *x = strchr(c[3], '|');
				copia(que, c[1], sizeof que);
				destino[0] = 0;
				if (x)
					copia(destino, x + 1, sizeof destino);
				guardar = atoi(c[3]) > 0 ? atoi(c[3]) : 7;
				hay = 1;
			}
		}
		free(t);
	}
	if (!hay) {
		printf("PANEL: no hay ninguna copia «%s» (Panel → Copias)\n", nombre);
		return 1;
	}
	snprintf(dir, sizeof dir, "%s/copias", p_casa());
	mkdir(dir, 0700);
	localtime_r(&ti, &tm);
	strftime(f, sizeof f, "%Y%m%d-%H%M%S", &tm);
	if (!strncmp(que, "web:", 4) && dominio_valido(que + 4)) {
		char base[500];
		long n = 0;
		int fd;
		snprintf(base, sizeof base, "%s/%s", p_webs(), que + 4);
		snprintf(dest, sizeof dest, "%s/%s-%s.tar", dir, nombre, f);
		fd = open(dest, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
		if (fd < 0) {
			printf("PANEL: no se puede crear %s: %s\n", dest, strerror(errno));
			return 1;
		}
		if (tar_dir(fd, base, "", &n) < 0) {
			printf("PANEL: la copia de %s se ha cortado: %s\n", base, strerror(errno));
			close(fd);
			unlink(dest);
			return 1;
		}
		{
			char fin[1024];
			memset(fin, 0, sizeof fin);
			if (escribe_todo(fd, fin, sizeof fin) < 0 || fsync(fd) < 0) {
				close(fd);
				unlink(dest);
				return 1;
			}
		}
		close(fd);
		printf("copia de la web %s: %ld archivos en %s\n", que + 4, n, dest);
	} else if (!strncmp(que, "base:", 5)) {
		/* el volcado, como «datos», en su carpeta; luego, a las copias */
		char res[600], cnf[300], tmp[600];
		const char *argv[12];
		pid_t h;
		int st;
		snprintf(tmp, sizeof tmp, "/casa/.servicios/mariadb/copias/%s-%s.sql", nombre, f);
		snprintf(res, sizeof res, "--result-file=%s", tmp);
		snprintf(cnf, sizeof cnf, "--defaults-extra-file=/casa/.servicios/mariadb/root.cnf");

		snprintf(r, sizeof r, "%s%sMARIADB-DUMP", p_progs(), p_progs()[strlen(p_progs()) - 1] == '/' ? "" : "/");
		argv[0] = r;
		argv[1] = cnf;
		argv[2] = "--protocol=tcp";
		argv[3] = "-h127.0.0.1";
		argv[4] = "-P3306";
		argv[5] = "--single-transaction";
		argv[6] = "--routines";
		argv[7] = res;
		argv[8] = "--databases";
		argv[9] = que + 5;
		argv[10] = 0;
		h = fork();
		if (h == 0) {
			if (!p_prueba() && (setgroups(0, 0) < 0 || setresgid(140, 140, 140) < 0 || setresuid(140, 140, 140) < 0))
				_exit(126);
			mkdir("/casa/.servicios/mariadb/copias", 0700);	/* (como «datos»: es de su carpeta) */
			execv(argv[0], (char *const *)argv);
			_exit(127);
		}
		if (h < 0 || waitpid(h, &st, 0) < 0 || !WIFEXITED(st) || WEXITSTATUS(st)) {
			printf("PANEL: mariadb-dump no ha ido bien\n");
			return 1;
		}
		snprintf(dest, sizeof dest, "%s/%s-%s.sql", dir, nombre, f);
		{
			size_t n;
			char *d = lee_archivo(tmp, (size_t)4 << 30, &n);
			if (!d || escribe_archivo(dest, d, n, 0600) < 0) {
				free(d);
				printf("PANEL: no se puede pasar la copia a %s\n", dest);
				return 1;
			}
			free(d);
			unlink(tmp);
		}
		printf("copia de la base %s en %s\n", que + 5, dest);
	} else {
		printf("PANEL: «%s» no se sabe copiar\n", que);
		return 1;
	}
	poda(dir, nombre, guardar);
	if (destino[0]) {
		const char *b = strrchr(dest, '/');
		if (sftp_sube(dest, b ? b + 1 : dest, destino) < 0) {
			printf("PANEL: la copia está en %s, pero no se ha podido mandar a %s\n", dest, destino);
			return 1;
		}
	}
	return 0;
}

int main(int argc, char **argv)
{
	if (argc >= 2 && !strcmp(argv[1], "--servicio"))
		return paneld_main(argc - 2, argv + 2);
	if (argc >= 2 && !strcmp(argv[1], "--ayudante"))
		return ayudante_main();
	if (argc >= 2 && !strcmp(argv[1], "--cron"))
		return cron_main();
	if (argc >= 3 && !strcmp(argv[1], "--copia")) {
		if (geteuid() != 0 && !p_prueba()) {
			printf("PANEL: hace falta ser administrador\n");
			return 1;
		}
		return copia_main(argv[2]);
	}
	if (argc >= 2 && !strcmp(argv[1], "huella"))
		return ayudante_consola(argc - 1, argv + 1);
	if (argc >= 3 && (!strcmp(argv[1], "2fa") || !strcmp(argv[1], "alta") || !strcmp(argv[1], "2fa-quita") || !strcmp(argv[1], "desde")))
		return ayudante_consola(argc - 1, argv + 1);
	/* [fase 3] la primera entrada guiada y nginx delante del panel */
	if (argc >= 2 && !strcmp(argv[1], "--primera")) {
		if (geteuid() != 0 && !p_prueba()) {
			printf("PANEL: --primera, como uid 0 (la arranca ENTRAR; a mano: ADMIN PANEL primera)\n");
			return 1;
		}
		return primera_main(argc - 2, argv + 2);
	}
	if (argc >= 2 && (!strcmp(argv[1], "primera") || !strcmp(argv[1], "nginx") || !strcmp(argv[1], "cliente")))
		return ayudante_consola(argc - 1, argv + 1);
	printf("PANEL, el Panel Hispa (la administración del servidor por la web).\n"
	       "  ADMIN PANEL 2fa CUENTA        dar de alta el segundo paso (2FA) aquí, en la consola\n"
	       "  ADMIN PANEL alta CUENTA       un código para darlo de alta en la web (15 minutos, una vez)\n"
	       "  ADMIN PANEL 2fa-quita CUENTA  quitarlo (si se ha perdido el móvil y los códigos)\n"
	       "                                (vale también para una cuenta que ya no es de administrador o ya no existe:\n"
	       "                                quita lo que quede a su nombre)\n"
	       "  ADMIN PANEL desde tunel|local|todos  desde dónde se abre el panel\n"
	       "                                (solo Tailscale, la red de casa, o Internet)\n"
	       "  ADMIN PANEL nginx             nginx delante del panel (TLS en el puerto 8443)\n"
	       "  ADMIN PANEL primera           repetir la primera entrada guiada\n"
	       "  ADMIN PANEL cliente ...       entrar con certificado de cliente (mTLS): «ADMIN PANEL cliente ayuda»\n"
	       "  PANEL huella                  la huella SHA-256 del certificado del panel\n"
	       "Los servicios: «panel» (PANEL --servicio), «panel-ayudante» (PANEL --ayudante) y «cron» (PANEL --cron).\n");
	return argc >= 2 && strcmp(argv[1], "--ayuda") ? 2 : 0;
}
