/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/musuarios.c - Hispa-64, etapa 13
 * (docs/64/HISPA-64.md, sección 31): MUSUARIOS, las pruebas de los
 * usuarios en el núcleo (pruebas.sh):
 *
 *   MUSUARIOS ids
 *       (como uid 0) getuid y compañía, el vector auxiliar (AT_UID...),
 *       /proc/self/status, y en un hijo: setgroups, setresgid, setresuid,
 *       lo que ya no puede (EPERM), seteuid entre los suyos, setreuid,
 *       execve (lo guarda), kill a uid 0 (EPERM), las llamadas 600 y 601
 *       (EPERM)
 *   MUSUARIOS casa UID|- PROPIO OTRO [ALIAS]
 *       la casa: como UID (desde uid 0: un hijo que pasa a serlo) o como el
 *       que lo corre («-»): en /casa/PROPIO, todo; en /casa/OTRO (y su
 *       alias 8.3, ALIAS), EACCES (abrir, listar, crear, borrar, renombrar,
 *       entrar, stat de lo de dentro, por «..», en mayúsculas, por un
 *       enlace de /tmp y con openat); /casa/OTRO misma se ve (stat: su uid,
 *       0700); /casa/firmware y /casa/.hispa
 *   MUSUARIOS raiz OTRO
 *       (como uid 0: con ADMIN) lee y lista la casa de OTRO
 * Cada prueba, «  bien: ...» o «  MAL: ...»; al final, «MUSUARIOS: todo bien
 * (N pruebas)» o «MUSUARIOS: N MAL». */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <grp.h>
#include <signal.h>
#include <unistd.h>
#include <sys/auxv.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>

static int bien_n, mal_n;

static void mira(int c, const char *f, ...) __attribute__((format(printf, 2, 3)));
#include <stdarg.h>
static void mira(int c, const char *f, ...)
{
	va_list a;

	va_start(a, f);
	fputs(c ? "  bien: " : "  MAL:  ", stdout);
	vprintf(f, a);
	fputs("\n", stdout);
	fflush(stdout);
	va_end(a);
	if (c)
		bien_n++;
	else
		mal_n++;
}

/* ¿falla con ese errno? */
static int falla(long r, int e)
{
	return r < 0 && errno == e;
}

static int acaba(void)
{
	if (mal_n)
		printf("MUSUARIOS: %d MAL (de %d)\n", mal_n, bien_n + mal_n);
	else
		printf("MUSUARIOS: todo bien (%d pruebas)\n", bien_n);
	fflush(stdout);
	return mal_n ? 1 : 0;
}

static void linea_status(const char *clave, char *d, size_t cabe)
{
	FILE *f = fopen("/proc/self/status", "r");
	char l[200];

	d[0] = 0;
	if (!f)
		return;
	while (fgets(l, sizeof l, f))
		if (!strncmp(l, clave, strlen(clave))) {
			l[strcspn(l, "\n")] = 0;
			snprintf(d, cabe, "%s", l + strlen(clave));
			while (*d == '\t' || *d == ' ')
				memmove(d, d + 1, strlen(d));
			break;
		}
	fclose(f);
}

/* ---- ids ---- */
static int ids(int argc, char **argv)
{
	uid_t r, e, s;
	gid_t gr, ge, gs, g[8];
	char st[120];
	pid_t h;
	int est, n;

	if (argc > 2 && !strcmp(argv[2], "hijo-exec")) {
		/* (el programa nuevo de execve: lo de antes, y el vector auxiliar) */
		getresuid(&r, &e, &s);
		mira(r == 1001 && e == 1001 && s == 1001, "execve guarda el uid: %u %u %u", r, e, s);
		mira(getauxval(AT_UID) == 1001 && getauxval(AT_EUID) == 1001 && getauxval(AT_GID) == 1001 && getauxval(AT_SECURE) == 0,
		     "el vector auxiliar del programa nuevo: AT_UID %lu, AT_EUID %lu, AT_GID %lu, AT_SECURE %lu",
		     getauxval(AT_UID), getauxval(AT_EUID), getauxval(AT_GID), getauxval(AT_SECURE));
		n = getgroups(8, g);
		mira(n == 2 && ((g[0] == 1001 && g[1] == 10) || (g[0] == 10 && g[1] == 1001)), "execve guarda los grupos (%d: %u %u)", n, n > 0 ? g[0] : 0, n > 1 ? g[1] : 0);
		return acaba();
	}
	getresuid(&r, &e, &s);
	getresgid(&gr, &ge, &gs);
	mira(getuid() == 0 && geteuid() == 0 && getgid() == 0 && getegid() == 0 && r == 0 && e == 0 && s == 0 && gr == 0 && gs == 0,
	     "como uid 0: getuid, geteuid, getgid, getegid, getresuid y getresgid, 0");
	mira(getauxval(AT_UID) == 0 && getauxval(AT_EUID) == 0 && getauxval(AT_SECURE) == 0, "el vector auxiliar: AT_UID 0, AT_EUID 0, AT_SECURE 0");
	linea_status("Uid:", st, sizeof st);
	mira(!strcmp(st, "0\t0\t0\t0"), "/proc/self/status: «Uid: %s»", st);
	h = fork();
	if (h == 0) {
		/* el hijo: pasa a ser 1001 (como lo hace la entrada) */
		g[0] = 1001;
		g[1] = 10;
		mira(setgroups(2, g) == 0 && getgroups(0, NULL) == 2, "setgroups (1001, 10) y getgroups: 2");
		mira(getgroups(1, g) < 0 && errno == EINVAL, "getgroups con sitio para menos: EINVAL");
		mira(setresgid(1001, 1001, 1001) == 0 && getgid() == 1001 && getegid() == 1001, "setresgid(1001, 1001, 1001)");
		/* primero solo el efectivo (el guardado sigue 0: puede volver) */
		mira(setresuid(1001, 1001, 0) == 0 && geteuid() == 1001, "setresuid(1001, 1001, 0): el efectivo, 1001; el guardado, 0");
		mira(falla(open("/casa/.hispa/usuarios", O_RDONLY), EACCES) || access("/casa", F_OK), "con el efectivo 1001, la base de los usuarios: EACCES");
		mira(seteuid(0) == 0 && geteuid() == 0, "seteuid(0): vuelve (era el guardado)");
		mira(setreuid(1001, 1001) == 0 && geteuid() == 1001 && getuid() == 1001, "setreuid(1001, 1001)");
		getresuid(&r, &e, &s);
		mira(s == 1001, "setreuid con el real puesto: el guardado, el efectivo nuevo (%u)", s);
		mira(falla(setuid(0), EPERM) && falla(seteuid(0), EPERM), "ya sin 0 en ninguno: setuid(0) y seteuid(0), EPERM");
		mira(falla(setresuid(0, -1, -1), EPERM) && falla(setreuid(0, -1), EPERM), "setresuid(0, ...) y setreuid(0, ...): EPERM");
		mira(falla(setgid(0), EPERM) && falla(setresgid(-1, 0, -1), EPERM), "setgid(0) y setresgid(-1, 0, -1): EPERM");
		mira(falla(setgroups(1, g), EPERM), "setgroups sin ser uid 0: EPERM");
		mira(setuid(1001) == 0 && setresuid(-1, 1001, -1) == 0, "setuid y setresuid a uno de los suyos: valen");
		linea_status("Uid:", st, sizeof st);
		mira(!strcmp(st, "1001\t1001\t1001\t1001"), "/proc/self/status: «Uid: %s»", st);
		linea_status("Groups:", st, sizeof st);
		mira(!strcmp(st, "1001 10 ") || !strcmp(st, "1001 10") || !strcmp(st, "10 1001 ") || !strcmp(st, "10 1001"), "/proc/self/status: «Groups: %s»", st);
		mira(falla(kill(getppid(), 0), EPERM), "kill al padre (uid 0): EPERM");
		mira(falla(syscall(600, 0, 0, 0, 0, 0), EPERM), "la llamada 600 (instalar) sin ser uid 0: EPERM");
		mira(falla(syscall(601, 1, 0), EPERM) && falla(syscall(601, 2, 0), EPERM), "la llamada 601 (la tabla, migrar) sin ser uid 0: EPERM");
		fflush(stdout);
		{
			char *a[] = { argv[0], "ids", "hijo-exec", NULL };

			execv("/proc/self/exe", a);
			execv("/MUSUARIOS", a);
		}
		mira(0, "execve");
		_exit(acaba());
	}
	waitpid(h, &est, 0);
	mira(WIFEXITED(est) && WEXITSTATUS(est) == 0, "el hijo (1001), todo bien");
	return acaba();
}

/* ---- casa ---- */
static void casa_de_otro(const char *otro, const char *alias)
{
	char r[300];
	struct stat st;
	DIR *d;
	int fd, k0;

	snprintf(r, sizeof r, "/casa/%s", otro);
	memset(&st, 0, sizeof st);
	k0 = stat(r, &st);
	mira(k0 == 0 && st.st_uid != getuid() && st.st_uid >= 1000 && (st.st_mode & 0777) == 0700 && S_ISDIR(st.st_mode),
	     "stat de %s (la casa de otro, se ve): uid %u, %o", r, (unsigned)st.st_uid, (unsigned)(st.st_mode & 0777));
	d = opendir(r);
	mira(!d && errno == EACCES, "listar %s: EACCES", r);
	if (d)
		closedir(d);
	mira(falla(chdir(r), EACCES), "cd %s: EACCES", r);
	snprintf(r, sizeof r, "/casa/%s/Documentos", otro);
	mira(falla(stat(r, &st), EACCES), "stat de %s: EACCES", r);
	mira(falla(mkdir(r, 0700), EACCES), "mkdir en ella: EACCES");
	snprintf(r, sizeof r, "/casa/%s/Documentos/carta.txt", otro);
	mira(falla(open(r, O_RDONLY), EACCES), "leer %s: EACCES", r);
	mira(falla(open(r, O_WRONLY | O_TRUNC), EACCES), "escribir en él: EACCES");
	mira(falla(unlink(r), EACCES), "borrarlo: EACCES");
	snprintf(r, sizeof r, "/casa/%s/nuevo.txt", otro);
	mira(falla(open(r, O_WRONLY | O_CREAT, 0600), EACCES), "crear %s: EACCES", r);
	snprintf(r, sizeof r, "/casa/%s/.config", otro);
	mira(falla(rename(r, "/tmp/robado"), EACCES), "sacar su .config (rename): EACCES");
	/* en mayúsculas (FAT no las mira), con «..», con un enlace, con openat */
	{
		char m[64];
		int k;

		snprintf(m, sizeof m, "/CASA/%s/Documentos", otro);
		for (k = 6; m[k]; k++)
			if (m[k] >= 'a' && m[k] <= 'z')
				m[k] -= 32;
		mira(falla(open(m, O_RDONLY | O_DIRECTORY), EACCES), "%s (en mayúsculas): EACCES", m);
	}
	snprintf(r, sizeof r, "/casa/firmware/../%s/Documentos", otro);
	mira(falla(open(r, O_RDONLY | O_DIRECTORY), EACCES), "%s: EACCES", r);
	unlink("/tmp/enl13");
	snprintf(r, sizeof r, "/casa/%s/Documentos", otro);
	if (symlink(r, "/tmp/enl13") == 0) {
		mira(falla(open("/tmp/enl13/carta.txt", O_RDONLY), EACCES), "por un enlace de /tmp (/tmp/enl13 -> %s): EACCES", r);
		unlink("/tmp/enl13");
	} else {
		mira(0, "symlink en /tmp (%s)", strerror(errno));
	}
	fd = open("/casa", O_RDONLY | O_DIRECTORY);
	snprintf(r, sizeof r, "%s/Documentos/carta.txt", otro);
	mira(fd >= 0 && falla(openat(fd, r, O_RDONLY), EACCES), "openat(/casa, «%s»): EACCES", r);
	if (fd >= 0)
		close(fd);
	if (alias && alias[0]) {
		snprintf(r, sizeof r, "/casa/%s/Documentos", alias);
		mira(falla(open(r, O_RDONLY | O_DIRECTORY), EACCES), "por su nombre 8.3 (%s): EACCES", r);
	}
}

static void casa_propia(const char *propio)
{
	char r[300], r2[300], b[64];
	struct stat st;
	DIR *d;
	int fd, n = 0;

	snprintf(r, sizeof r, "/casa/%s/prueba13.txt", propio);
	fd = open(r, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	mira(fd >= 0 && write(fd, "de la casa propia\n", 18) == 18, "crear y escribir %s", r);
	if (fd >= 0)
		close(fd);
	fd = open(r, O_RDONLY);
	mira(fd >= 0 && read(fd, b, sizeof b) == 18, "leerlo");
	if (fd >= 0)
		close(fd);
	memset(&st, 0, sizeof st);
	fd = stat(r, &st);
	mira(fd == 0 && st.st_uid == getuid() && st.st_gid == getuid() && (st.st_mode & 0777) == 0600,
	     "stat: suyo (uid %u, gid %u), %o", (unsigned)st.st_uid, (unsigned)st.st_gid, (unsigned)(st.st_mode & 0777));
	snprintf(r2, sizeof r2, "/casa/%s/Documentos/prueba13.txt", propio);
	mira(rename(r, r2) == 0, "renombrarlo dentro de su casa");
	mira(falla(rename(r2, "/casa/firmware/prueba13.txt"), EACCES), "sacarlo a /casa/firmware: EACCES");
	mira(unlink(r2) == 0, "borrarlo");
	snprintf(r, sizeof r, "/casa/%s/Documentos", propio);
	d = opendir(r);
	if (d) {
		while (readdir(d))
			n++;
		closedir(d);
	}
	mira(d != NULL, "listar su %s (%d)", r, n);
	snprintf(r, sizeof r, "/casa/%s", propio);
	mira(chdir(r) == 0, "cd %s", r);
	mira(falla(rename(r, "/casa/otra"), EACCES) && falla(rmdir(r), EACCES), "su casa misma, ni renombrarla ni borrarla: EACCES");
	mira(falla(mkdir("/casa/nueva13", 0700), EACCES), "crear en /casa (la de todos): EACCES");
	mira(falla(open("/casa/firmware/x13", O_WRONLY | O_CREAT, 0644), EACCES), "escribir en /casa/firmware: EACCES");
	d = opendir("/casa/firmware");
	mira(d != NULL, "leer /casa/firmware: se puede");
	if (d)
		closedir(d);
	mira(falla(open("/casa/.hispa/usuarios", O_RDONLY), EACCES), "leer /casa/.hispa/usuarios: EACCES");
	d = opendir("/casa");
	mira(d != NULL, "listar /casa: se puede");
	if (d)
		closedir(d);
	mira(falla(symlink("/tmp", "/MUSUARIOSX"), EACCES), "un enlace en «/» (la unidad): EACCES");
}

static int casa(int argc, char **argv)
{
	const char *quien = argv[2], *propio = argv[3], *otro = argv[4], *alias = argc > 5 ? argv[5] : NULL;

	if (strcmp(quien, "-")) {
		unsigned u = (unsigned)atoi(quien);
		gid_t g[1];
		pid_t h;
		int est;

		h = fork();
		if (h == 0) {
			g[0] = u;
			if (setgroups(1, g) || setresgid(u, u, u) || setresuid(u, u, u)) {
				mira(0, "pasar a ser %u (%s)", u, strerror(errno));
				_exit(acaba());
			}
			mira(getuid() == u, "como %u (%s), contra la casa de %s", u, propio, otro);
			casa_de_otro(otro, alias);
			casa_propia(propio);
			_exit(acaba());
		}
		waitpid(h, &est, 0);
		mira(WIFEXITED(est) && WEXITSTATUS(est) == 0, "el hijo (%u), todo bien", u);
		return acaba();
	}
	mira(getuid() >= 1000, "como %u (%s), contra la casa de %s", (unsigned)getuid(), propio, otro);
	casa_de_otro(otro, alias);
	casa_propia(propio);
	return acaba();
}

static int raiz(char **argv)
{
	char r[300], b[200];
	DIR *d;
	int fd, n = 0;
	ssize_t l;

	mira(geteuid() == 0 && getuid() == 0, "como uid 0 (con ADMIN)");
	snprintf(r, sizeof r, "/casa/%s/Documentos", argv[2]);
	d = opendir(r);
	if (d) {
		while (readdir(d))
			n++;
		closedir(d);
	}
	mira(d != NULL, "uid 0 lista %s (%d)", r, n);
	snprintf(r, sizeof r, "/casa/%s/Documentos/carta.txt", argv[2]);
	fd = open(r, O_RDONLY);
	l = fd >= 0 ? read(fd, b, sizeof b - 1) : -1;
	mira(l > 0, "uid 0 lee %s (%ld octetos)", r, (long)l);
	if (fd >= 0)
		close(fd);
	fd = open("/casa/.hispa/usuarios", O_RDONLY);
	mira(fd >= 0, "uid 0 lee /casa/.hispa/usuarios");
	if (fd >= 0)
		close(fd);
	return acaba();
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc > 1 && !strcmp(argv[1], "ids"))
		return ids(argc, argv);
	if (argc > 4 && !strcmp(argv[1], "casa"))
		return casa(argc, argv);
	if (argc > 2 && !strcmp(argv[1], "raiz"))
		return raiz(argv);
	fprintf(stderr, "uso: MUSUARIOS ids | casa UID|- PROPIO OTRO [ALIAS] | raiz OTRO\n");
	return 2;
}
