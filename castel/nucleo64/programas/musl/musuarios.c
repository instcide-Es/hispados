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
 *   MUSUARIOS como UID PROGRAMA [ARGUMENTOS...]
 *       (desde uid 0) un hijo que pasa a ser UID (y GID = UID, sin grupos)
 *       ejecuta /PROGRAMA; espera a que acabe y da su código (para probar
 *       los programas, como WIFI, con un usuario normal)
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
#include <sys/ioctl.h>
#include <sys/sysmacros.h>
#include <termios.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <netinet/in.h>
#include <sys/mman.h>
#include <time.h>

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

/* ---- [etapa 13] la seguridad (la revisión de Fable: U1, U2/F2, F1, F3, F4,
 * F8), como uid 0 (con ADMIN), con hijos que pasan a ser 1001 y 1002 ---- */
static int (*en_hijo_f)(void);

/* fn en un hijo que pasa a ser uid (gid = uid, sin grupos): ¿devuelve 1? */
static int en_hijo(unsigned uid, int (*fn)(void))
{
	pid_t h;
	int est;

	fflush(stdout);
	en_hijo_f = fn;
	h = fork();
	if (h == 0) {
		if (setgroups(0, NULL) || setresgid(uid, uid, uid) || setresuid(uid, uid, uid))
			_exit(3);
		_exit(en_hijo_f() ? 0 : 1);
	}
	if (h < 0 || waitpid(h, &est, 0) != h)
		return 0;
	return WIFEXITED(est) && WEXITSTATUS(est) == 0;
}

static int s_disp(void)
{
	return falla(open("/dev/input/event0", O_RDONLY), EACCES) && falla(open("/dev/fb0", O_RDWR), EACCES);
}

/* [0.13.2, F18] /dev/energia: leer, sí (la batería); escribir (apagar,
 * suspender, el brillo), EACCES */
static int s_energia(void)
{
	int fd = open("/dev/energia", O_RDONLY), ok = fd >= 0;

	if (fd >= 0)
		close(fd);
	return ok && falla(open("/dev/energia", O_WRONLY), EACCES) && falla(open("/dev/energia", O_RDWR), EACCES);
}

static int s_hora(void)
{
	struct timespec t;

	clock_gettime(CLOCK_REALTIME, &t);
	return falla(clock_settime(CLOCK_REALTIME, &t), EPERM);
}

static int s_shm_raiz(void)
{
	int fd = open("/dev/shm/seg-raiz", O_RDWR);

	if (fd < 0)
		return 0;
	close(fd);
	return falla(unlink("/dev/shm/seg-raiz"), EACCES);
}

static int s_shm_crea(void)
{
	int fd = open("/dev/shm/seg-luis", O_RDWR | O_CREAT | O_EXCL, 0600);

	if (fd < 0)
		return 0;
	close(fd);
	return 1;
}

static int s_shm_otro(void)
{
	return falla(open("/dev/shm/seg-luis", O_RDWR), EACCES) && falla(unlink("/dev/shm/seg-luis"), EACCES);
}

static int s_exec_enlace(void)
{
	char *a[] = { "ADMIN", "euid", NULL };

	/* (el núcleo decide por lo que abre: un enlace que se llama ADMIN no da euid 0) */
	execv("/tmp/segu1/ADMIN", a);
	return 0;
}

static int s_peercred(void)
{
	int sv[2];
	struct ucred c;
	socklen_t l = sizeof c;

	if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv))
		return 0;
	if (getsockopt(sv[0], SOL_SOCKET, SO_PEERCRED, &c, &l))
		return 0;
	return c.uid == 1001 && c.gid == 1001 && c.pid == getpid();
}

static int s_bind(void)
{
	struct sockaddr_un a;
	int fd = socket(AF_UNIX, SOCK_STREAM, 0), r1, r2, r3;

	if (fd < 0)
		return 0;
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	strcpy(a.sun_path, "/casa/anamaria/seg.sock");
	r1 = falla(bind(fd, (struct sockaddr *)&a, sizeof a), EACCES);
	strcpy(a.sun_path, "/casa/luis/../anamaria/seg2.sock");
	r2 = falla(bind(fd, (struct sockaddr *)&a, sizeof a), EACCES);
	strcpy(a.sun_path, "/casa/luis/seg.sock");
	r3 = bind(fd, (struct sockaddr *)&a, sizeof a) == 0;
	close(fd);
	unlink("/casa/luis/seg.sock");
	fd = socket(AF_UNIX, SOCK_STREAM, 0);
	strcpy(a.sun_path, "/casa/anamaria/seg.sock");
	return r1 && r2 && r3 && falla(connect(fd, (struct sockaddr *)&a, sizeof a), EACCES);
}

static int s_bind_raiz(void)
{
	struct sockaddr_un a;
	int fd = socket(AF_UNIX, SOCK_STREAM, 0), r;

	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	strcpy(a.sun_path, "/casa/anamaria/seg-raiz.sock");
	r = bind(fd, (struct sockaddr *)&a, sizeof a) == 0;
	close(fd);
	unlink("/casa/anamaria/seg-raiz.sock");
	return r;
}

/* ---- [0.15.1] la auditoría del 02/12/2026 (CRÍTICOS 2 y 3): la terminal de
 * otro. vict_*: un «intérprete» de uid 0 con su terminal virtual (/dev/pts/N
 * de control, sesión y grupo propios) que espera; 1001 no puede entrar en su
 * grupo, ni abrir su /dev/tty, ni ponerlo delante en un /dev/ptmx suyo (con
 * eso y TIOCSIG se le mataba). Y lo de siempre sigue valiendo: una terminal
 * que abre uid 0 y pasa al usuario (sshd), con el control de trabajos ---- */
static int vict_m = -1, vict_n = -1, vict_tubo[2] = { -1, -1 };
static pid_t vict_pid = -1;

static int pty_nueva(int *n)
{
	int m = posix_openpt(O_RDWR | O_NOCTTY);

	if (m < 0)
		return -1;
	if (grantpt(m) || unlockpt(m) || ioctl(m, TIOCGPTN, n)) {
		close(m);
		return -1;
	}
	return m;
}

static int es_pts(int fd, int n)
{
	struct stat st;

	return fd >= 0 && fstat(fd, &st) == 0 && S_ISCHR(st.st_mode) && major(st.st_rdev) == 136 && (int)minor(st.st_rdev) == n;
}

static int victima(void)
{
	char r[32];
	char c;
	int s;

	vict_m = pty_nueva(&vict_n);
	if (vict_m < 0 || pipe(vict_tubo))
		return 0;
	fflush(stdout);
	vict_pid = fork();
	if (vict_pid == 0) {
		close(vict_tubo[1]);
		setsid();
		snprintf(r, sizeof r, "/dev/pts/%d", vict_n);
		s = open(r, O_RDWR);
		if (s >= 0)
			ioctl(s, TIOCSCTTY, 0);
		while (read(vict_tubo[0], &c, 1) < 0 && errno == EINTR)
			;
		_exit(0);
	}
	close(vict_tubo[0]);
	return vict_pid > 0;
}

/* (vivo: sin recoger) */
static int victima_viva(void)
{
	int est;

	return vict_pid > 0 && kill(vict_pid, 0) == 0 && waitpid(vict_pid, &est, WNOHANG) == 0;
}

static void victima_acaba(void)
{
	int est;

	if (vict_tubo[1] >= 0)
		close(vict_tubo[1]);
	if (vict_pid > 0)
		waitpid(vict_pid, &est, 0);
	if (vict_m >= 0)
		close(vict_m);
	vict_m = vict_tubo[1] = -1;
	vict_pid = -1;
}

/* (como 1001, sin lo de uid 0: ni su maestro ni el tubo) */
static void suelta_victima(void)
{
	if (vict_m >= 0)
		close(vict_m);
	if (vict_tubo[1] >= 0)
		close(vict_tubo[1]);
}

static int s_tty_robo(void)
{
	int fd, ok;

	suelta_victima();
	ok = falla(setpgid(0, vict_pid), EPERM);
	fd = open("/dev/tty", O_RDWR | O_NOCTTY);
	if (es_pts(fd, vict_n))
		ok = 0;
	if (fd >= 0)
		close(fd);
	return ok;
}

static int s_pgrp_ajeno(void)
{
	int m, n, ok;
	pid_t g = vict_pid, yo;

	suelta_victima();
	setpgid(0, 0);                  /* (un grupo suyo: el de antes es el de uid 0) */
	yo = getpgrp();
	m = pty_nueva(&n);
	if (m < 0)
		return 0;
	ok = falla(ioctl(m, TIOCSPGRP, &g), EPERM) && ioctl(m, TIOCSPGRP, &yo) == 0;
	close(m);
	return ok;
}

/* (desde uid 0) como sshd: la terminal la abre uid 0, el hijo (sesión nueva,
 * de control) pasa a ser 1001; con ella, un nieto en su grupo, delante y
 * detrás (tcsetpgrp), y /dev/tty da esa terminal */
static int tty_de_sshd(void)
{
	int m, n, s, est, a[2], b[2];
	char r[32], c;
	pid_t h, g;

	m = pty_nueva(&n);
	if (m < 0)
		return 0;
	fflush(stdout);
	h = fork();
	if (h == 0) {
		int ok, fd;

		setsid();
		snprintf(r, sizeof r, "/dev/pts/%d", n);
		s = open(r, O_RDWR);
		if (s < 0)
			_exit(2);
		ioctl(s, TIOCSCTTY, 0);
		dup2(s, 0);
		if (vict_tubo[1] >= 0)
			close(vict_tubo[1]);
		if (setgroups(0, NULL) || setresgid(1001, 1001, 1001) || setresuid(1001, 1001, 1001))
			_exit(3);
		signal(SIGTTOU, SIG_IGN);
		if (pipe(a) || pipe(b))
			_exit(4);
		g = fork();
		if (g == 0) {
			setpgid(0, 0);
			write(b[1], "l", 1);
			close(a[1]);
			while (read(a[0], &c, 1) < 0 && errno == EINTR)
				;
			_exit(0);
		}
		close(a[0]);
		close(b[1]);
		if (g < 0 || read(b[0], &c, 1) != 1)
			_exit(5);
		ok = tcsetpgrp(0, g) == 0 && tcgetpgrp(0) == g && tcsetpgrp(0, getpgrp()) == 0;
		fd = open("/dev/tty", O_RDWR | O_NOCTTY);
		ok = ok && es_pts(fd, n);
		close(a[1]);
		waitpid(g, &est, 0);
		_exit(ok ? 0 : 1);
	}
	est = -1;
	if (h > 0)
		waitpid(h, &est, 0);
	close(m);
	return h > 0 && WIFEXITED(est) && WEXITSTATUS(est) == 0;
}

static void seguridad_0151(void)
{
	int v = victima() && victima_viva();

	mira(v, "[seguridad] 0.15.1: un intérprete de uid 0 con su terminal (/dev/pts/%d), su sesión y su grupo (%d)", vict_n, (int)vict_pid);
	mira(en_hijo(1001, s_tty_robo) && victima_viva(), "[seguridad] 0.15.1: 1001 no entra en el grupo del de uid 0 (setpgid, EPERM) ni abre su terminal por /dev/tty");
	mira(en_hijo(1001, s_pgrp_ajeno) && victima_viva(), "[seguridad] 0.15.1: 1001 no pone delante el grupo del de uid 0 en un /dev/ptmx suyo (TIOCSPGRP, EPERM); el suyo, sí");
	victima_acaba();
	mira(tty_de_sshd(), "[seguridad] 0.15.1: la terminal que abre uid 0 y pasa a 1001 (sshd): tcsetpgrp a un grupo suyo, delante y detrás, y /dev/tty la da");
}

/* ---- [0.15.3] los MEDIOS de la auditoría del 02/12/2026: el ICMP crudo,
 * el socket de Unix de otro (unlink y sendto) y la consola de verdad ---- */
static int s_icmp(void)
{
	int d = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP), ok;

	ok = d >= 0 && falla(socket(AF_INET, SOCK_RAW, IPPROTO_ICMP), EPERM);
	if (d >= 0)
		close(d);
	return ok;
}

static int s_unix_ajeno(void)
{
	struct sockaddr_un a, b;
	int fd = socket(AF_UNIX, SOCK_DGRAM, 0), g = socket(AF_UNIX, SOCK_DGRAM, 0), r1, r2, r3;

	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	strcpy(a.sun_path, "/casa/anamaria/seg153.sock");
	r1 = falla(unlink(a.sun_path), EACCES);
	r2 = falla(sendto(fd, "x", 1, 0, (struct sockaddr *)&a, sizeof a), EACCES);
	/* lo suyo, como siempre: liga en su casa, se manda y lo borra */
	memset(&b, 0, sizeof b);
	b.sun_family = AF_UNIX;
	strcpy(b.sun_path, "/casa/luis/seg153.sock");
	unlink(b.sun_path);
	r3 = bind(g, (struct sockaddr *)&b, sizeof b) == 0 &&
	     sendto(fd, "y", 1, 0, (struct sockaddr *)&b, sizeof b) == 1 && unlink(b.sun_path) == 0;
	close(fd);
	close(g);
	return r1 && r2 && r3;
}

static int s_consola(void)
{
	int fd, ok, i, tty;

	ok = falla(open("/dev/console", O_RDWR), EACCES) && falla(open("/dev/tty0", O_RDWR), EACCES);
	/* el que ya tiene la consola (lo que hereda), su /dev/tty: sí */
	fd = open("/dev/tty", O_RDWR | O_NOCTTY);
	tty = fd >= 0;
	if (fd >= 0)
		close(fd);
	/* sin ningún descriptor de la consola: EACCES */
	for (i = 0; i < 256; i++)
		close(i);
	ok = ok && falla(open("/dev/tty", O_RDWR | O_NOCTTY), EACCES);
	return ok && tty;
}

static void seguridad_0153(void)
{
	struct sockaddr_un a;
	int fd, r, k, h;

	h = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
	mira(en_hijo(1001, s_icmp) && h >= 0,
	     "[seguridad] 0.15.3: SOCK_RAW de ICMP, a 1001 EPERM (el ping socket, sí); a uid 0, vale");
	if (h >= 0)
		close(h);
	fd = socket(AF_UNIX, SOCK_DGRAM, 0);
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	strcpy(a.sun_path, "/casa/anamaria/seg153.sock");
	unlink(a.sun_path);
	r = fd >= 0 && bind(fd, (struct sockaddr *)&a, sizeof a) == 0;
	k = 0;
	r = r && en_hijo(1001, s_unix_ajeno);
	/* sigue con su nombre: uid 0 se lo manda (y lo lee) y luego lo borra */
	if (r) {
		int c = socket(AF_UNIX, SOCK_DGRAM, 0);
		char x;

		k = c >= 0 && sendto(c, "z", 1, 0, (struct sockaddr *)&a, sizeof a) == 1 &&
		    recv(fd, &x, 1, MSG_DONTWAIT) == 1 && x == 'z' && unlink(a.sun_path) == 0;
		if (c >= 0)
			close(c);
	}
	if (fd >= 0)
		close(fd);
	mira(r && k, "[seguridad] 0.15.3: el socket de Unix de uid 0 en /casa/anamaria, 1001 ni le quita el nombre (unlink) ni le manda (sendto): EACCES; en su casa, sí; uid 0, sí");
	mira(en_hijo(1001, s_consola), "[seguridad] 0.15.3: /dev/console y /dev/tty0, a 1001 EACCES; /dev/tty, sí con la consola heredada y EACCES sin ella");
}

static void seguridad(void)
{
	struct timespec t;
	pid_t h;
	int est, fd;

	mira(en_hijo(1001, s_disp), "[seguridad] F1: /dev/input/event0 y /dev/fb0, a uid 1001: EACCES (el teclado y la pantalla, solo VENTANAS)");
	mira(en_hijo(1001, s_energia), "[seguridad] F18: /dev/energia, a uid 1001: leer, sí; escribir (apagar, suspender, el brillo), EACCES");
	clock_gettime(CLOCK_REALTIME, &t);
	mira(en_hijo(1001, s_hora) && clock_settime(CLOCK_REALTIME, &t) == 0, "[seguridad] F8: clock_settime a uid 1001, EPERM; a uid 0, vale");
	fd = open("/dev/shm/seg-raiz", O_RDWR | O_CREAT, 0666);
	mira(fd >= 0 && en_hijo(1001, s_shm_raiz), "[seguridad] U2/F2: la memoria compartida de uid 0, 1001 la abre pero no le quita el nombre (EACCES)");
	if (fd >= 0)
		close(fd);
	mira(en_hijo(1001, s_shm_crea) && en_hijo(1002, s_shm_otro) && (fd = open("/dev/shm/seg-luis", O_RDWR)) >= 0,
	     "[seguridad] U2/F2: la de 1001, 1002 ni la abre ni la borra (EACCES); uid 0, sí");
	if (fd >= 0)
		close(fd);
	unlink("/dev/shm/seg-luis");
	unlink("/dev/shm/seg-raiz");
	mkdir("/tmp/segu1", 0777);
	unlink("/tmp/segu1/ADMIN");
	mira(symlink("/MUSUARIOS", "/tmp/segu1/ADMIN") == 0 && en_hijo(1001, s_exec_enlace),
	     "[seguridad] U1: execve de un enlace de /tmp que se llama ADMIN (a /MUSUARIOS), como 1001: sigue con el euid 1001");
	unlink("/tmp/segu1/ADMIN");
	rmdir("/tmp/segu1");
	mira(en_hijo(1001, s_peercred), "[seguridad] F3: SO_PEERCRED de un socketpair de 1001: uid 1001, gid 1001 y su pid");
	mira(en_hijo(1001, s_bind) && s_bind_raiz(), "[seguridad] F4: 1001 no liga ni conecta un socket en /casa/anamaria (EACCES; también por «..»); en la suya, sí; uid 0, en cualquiera");
	seguridad_0151();
	seguridad_0153();
	(void)h;
	(void)est;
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
	seguridad();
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

static int como(int argc, char **argv)
{
	uid_t u = (uid_t)atoi(argv[2]);
	char ruta[80];
	int st = 0;
	pid_t h;

	snprintf(ruta, sizeof ruta, "/%s", argv[3]);
	h = fork();
	if (h == 0) {
		if (setgroups(0, NULL) || setresgid(u, u, u) || setresuid(u, u, u)) {
			printf("MUSUARIOS: MAL: no se puede pasar a uid %u (%s)\n", (unsigned)u, strerror(errno));
			_exit(1);
		}
		printf("MUSUARIOS: como uid %u (euid %u): %s\n", (unsigned)getuid(), (unsigned)geteuid(), ruta);
		argv[3] = ruta;
		execv(ruta, argv + 3);
		printf("MUSUARIOS: MAL: no se puede ejecutar %s (%s)\n", ruta, strerror(errno));
		_exit(1);
	}
	if (h < 0 || waitpid(h, &st, 0) != h)
		return 1;
	printf("MUSUARIOS: %s, como uid %u, acaba con el código %d\n", ruta, (unsigned)u, WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st));
	return WIFEXITED(st) ? WEXITSTATUS(st) : 1;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc > 1 && !strcmp(argv[1], "euid"))
		return geteuid() != 0 && getuid() != 0 ? 0 : 1;
	if (argc > 1 && !strcmp(argv[1], "ids"))
		return ids(argc, argv);
	if (argc > 4 && !strcmp(argv[1], "casa"))
		return casa(argc, argv);
	if (argc > 2 && !strcmp(argv[1], "raiz"))
		return raiz(argv);
	if (argc > 3 && !strcmp(argv[1], "como"))
		return como(argc, argv);
	fprintf(stderr, "uso: MUSUARIOS ids | casa UID|- PROPIO OTRO [ALIAS] | raiz OTRO | como UID PROGRAMA [ARGS]\n");
	return 2;
}
