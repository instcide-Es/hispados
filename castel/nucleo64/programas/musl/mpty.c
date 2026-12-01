/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/mpty.c - Hispa-64, h64-terminal: las pruebas de
 * las terminales virtuales (pty64.cas: /dev/ptmx y /dev/pts/N; docs/64/
 * HISPA-64.md, sección «El Terminal»), con musl como las usa el TERMINAL:
 * posix_openpt, unlockpt, ptsname, la disciplina de línea (el eco, ICRNL,
 * Retroceso de una letra de UTF-8, Ctrl+U, Ctrl+W, Ctrl+D), el modo crudo,
 * OPOST (\n como \r\n), el tamaño (TIOCSWINSZ y SIGWINCH), Ctrl+C con
 * SIGINT al grupo de delante, la terminal de control (setsid y abrir el
 * esclavo; /dev/tty), colgar (cerrar un lado: EIO, POLLHUP, 0 al leer), poll
 * y O_NONBLOCK y 256 KB de un lado a otro sin perder nada. Lo de editar con
 * las flechas y la historia es de Hispa-64 (en Linux, cosa de cada
 * intérprete): solo se mira en Hispa-64. Corre igual en Linux.
 *   MPTY */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include "comun.h"

static int en_hispa(void)
{
	struct utsname u;
	return uname(&u) == 0 && !strcmp(u.sysname, "Hispa-64");
}

/* lee del maestro lo que haya hasta «quiere» octetos o hasta ms sin nada */
static int lee_hasta(int fd, char *d, int quiere, int ms)
{
	int n = 0;
	struct pollfd p = { fd, POLLIN, 0 };

	while (n < quiere && poll(&p, 1, ms) > 0 && (p.revents & POLLIN)) {
		int r = (int)read(fd, d + n, (size_t)(quiere - n));
		if (r <= 0)
			break;
		n += r;
	}
	d[n] = 0;
	return n;
}

/* vacía lo que haya (el eco) */
static void vacía(int fd)
{
	char t[4096];
	lee_hasta(fd, t, sizeof t - 1, 50);
}

static int abre_par(int *m, int *e, char *nombre)
{
	char *n;

	*m = posix_openpt(O_RDWR | O_NOCTTY);
	if (*m < 0)
		return -1;
	if (grantpt(*m) || unlockpt(*m))
		return -2;
	n = ptsname(*m);
	if (!n)
		return -3;
	strcpy(nombre, n);
	*e = open(nombre, O_RDWR | O_NOCTTY);
	return *e < 0 ? -4 : 0;
}

/* una línea escrita en el maestro, leída en el esclavo */
static int línea(int m, int e, const char *teclas, const char *espera)
{
	char t[512];
	int n;
	struct pollfd p = { e, POLLIN, 0 };

	if (write(m, teclas, strlen(teclas)) != (ssize_t)strlen(teclas))
		return 0;
	if (poll(&p, 1, 2000) <= 0)
		return 0;
	n = (int)read(e, t, sizeof t - 1);
	if (n < 0)
		return 0;
	t[n] = 0;
	vacía(m);
	if (strcmp(t, espera))
		printf("  (se esperaba «%s» y llega «%s»)\n", espera, t);
	return !strcmp(t, espera);
}

static volatile sig_atomic_t vista_int, vista_winch;
static void al_int(int s) { (void)s; vista_int++; }
static void al_winch(int s) { (void)s; vista_winch++; }

int main(void)
{
	int m, e, r, k, hispa = en_hispa();
	char nombre[64], t[4096];
	struct termios tio;
	struct winsize w;
	struct stat st;

	alarm(90);			/* (si algo se queda esperando, que no se quede para siempre) */
	printf("MPTY: las terminales virtuales (/dev/ptmx y /dev/pts); %s\n", cómo());
	fflush(stdout);
	/* abrir: cerrada hasta unlockpt */
	m = posix_openpt(O_RDWR | O_NOCTTY);
	MIRA(m >= 0, "posix_openpt");
	if (m < 0)
		return acaba("MPTY");
	MIRA(grantpt(m) == 0, "grantpt");
	MIRA(ptsname(m) && !strncmp(ptsname(m), "/dev/pts/", 9), "ptsname");
	strcpy(nombre, ptsname(m) ? ptsname(m) : "/dev/pts/x");
	e = open(nombre, O_RDWR | O_NOCTTY);
	MIRA(e < 0 && errno == EIO, "el esclavo, cerrado antes de unlockpt (EIO)");
	if (e >= 0)
		close(e);
	MIRA(unlockpt(m) == 0, "unlockpt");
	e = open(nombre, O_RDWR | O_NOCTTY);
	MIRA(e >= 0, "abrir el esclavo");
	MIRA(isatty(e) && isatty(m), "isatty de los dos lados");
	MIRA(fstat(e, &st) == 0 && S_ISCHR(st.st_mode), "fstat del esclavo: un dispositivo de caracteres");
	MIRA(stat(nombre, &st) == 0 && S_ISCHR(st.st_mode), "stat de /dev/pts/N");
	MIRA(stat("/dev/ptmx", &st) == 0 && S_ISCHR(st.st_mode), "stat de /dev/ptmx");
	MIRA(tcgetattr(e, &tio) == 0 && (tio.c_lflag & (ICANON | ECHO | ISIG)) == (ICANON | ECHO | ISIG) && (tio.c_iflag & ICRNL) &&
	     (tio.c_oflag & (OPOST | ONLCR)) == (OPOST | ONLCR) && tio.c_cc[VINTR] == 3 && tio.c_cc[VERASE] == 0x7F, "termios de siempre");
	/* el modo canónico: la línea, con el eco */
	MIRA(write(m, "hola\r", 5) == 5, "escribir en el maestro");
	r = lee_hasta(m, t, 6, 1000);
	MIRA(r == 6 && !memcmp(t, "hola\r\n", 6), "el eco (con \\r\\n)");
	r = (int)read(e, t, sizeof t);
	MIRA(r == 5 && !memcmp(t, "hola\n", 5), "la línea en el esclavo (ICRNL)");
	MIRA(línea(m, e, "abc\x7f\x7fxy\r", "axy\n"), "Retroceso");
	/* (IUTF8: en Linux hace falta; Hispa-64 siempre es UTF-8) */
	tcgetattr(e, &tio);
	tio.c_iflag |= IUTF8;
	tcsetattr(e, TCSANOW, &tio);
	MIRA(línea(m, e, "\xc3\xb1u\x7f\x7f" "o\r", "o\n"), "Retroceso de una letra de UTF-8 (ñ)");
	MIRA(línea(m, e, "basura\x15" "bien\r", "bien\n"), "Ctrl+U");
	MIRA(línea(m, e, "dos palabras\x17x\r", "dos x\n"), "Ctrl+W");
	MIRA(línea(m, e, "pingüino y ñandú\r", "pingüino y ñandú\n"), "UTF-8 entero");
	/* Ctrl+D con la línea vacía: el fin del archivo */
	MIRA(write(m, "\x04", 1) == 1, "Ctrl+D");
	{
		struct pollfd p = { e, POLLIN, 0 };
		MIRA(poll(&p, 1, 1000) == 1 && read(e, t, sizeof t) == 0, "Ctrl+D: read da 0");
	}
	if (hispa) {
		/* lo de Hispa-64: editar con las flechas y la historia */
		MIRA(línea(m, e, "ac\x1b[Db\r", "abc\n"), "[Hispa-64] la flecha izquierda e insertar");
		MIRA(línea(m, e, "xyz\x1b[H-\x1b[F+\r", "-xyz+\n"), "[Hispa-64] Inicio y Fin");
		MIRA(línea(m, e, "borrar\x1b[D\x1b[D\x1b[D\x1b[3~\r", "borar\n"), "[Hispa-64] Supr");
		MIRA(línea(m, e, "uno\r", "uno\n") && línea(m, e, "\x1b[A\r", "uno\n"), "[Hispa-64] la historia (flecha arriba)");
		MIRA(línea(m, e, "\x1b[A\x1b[A\x1b[B\r", "uno\n"), "[Hispa-64] la historia (arriba, arriba, abajo)");
	}
	/* OPOST: lo que escribe el programa, con \r\n */
	MIRA(write(e, "a\nb", 3) == 3, "escribir en el esclavo");
	r = lee_hasta(m, t, 4, 1000);
	MIRA(r == 4 && !memcmp(t, "a\r\nb", 4), "OPOST y ONLCR");
	/* el modo crudo: cada octeto, sin eco */
	cfmakeraw(&tio);
	tio.c_cc[VMIN] = 1;
	tio.c_cc[VTIME] = 0;
	MIRA(tcsetattr(e, TCSANOW, &tio) == 0, "el modo crudo");
	MIRA(write(m, "\x1b[A\x03q", 5) == 5, "teclas en crudo");
	r = 0;
	for (k = 0; k < 20 && r < 5; k++) {
		struct pollfd p = { e, POLLIN, 0 };
		int x;
		if (poll(&p, 1, 200) <= 0)
			continue;
		x = (int)read(e, t + r, (size_t)(5 - r));
		if (x > 0)
			r += x;
	}
	MIRA(r == 5 && !memcmp(t, "\x1b[A\x03q", 5), "en crudo, tal cual (también Ctrl+C, sin ISIG)");
	MIRA(lee_hasta(m, t, 10, 100) == 0, "en crudo, sin eco");
	MIRA(write(e, "x\ny", 3) == 3 && lee_hasta(m, t, 3, 1000) == 3 && !memcmp(t, "x\ny", 3), "en crudo, sin OPOST");
	/* VMIN = 0 y VTIME = 0: no espera */
	tio.c_cc[VMIN] = 0;
	tcsetattr(e, TCSANOW, &tio);
	MIRA(read(e, t, 10) == 0, "VMIN 0: no espera");
	/* O_NONBLOCK y poll */
	fcntl(m, F_SETFL, O_NONBLOCK);
	MIRA(read(m, t, 10) < 0 && errno == EAGAIN, "O_NONBLOCK: EAGAIN en el maestro");
	fcntl(m, F_SETFL, 0);
	{
		struct pollfd p[2] = { { m, POLLIN, 0 }, { e, POLLOUT, 0 } };
		MIRA(poll(p, 2, 0) == 1 && !(p[0].revents & POLLIN) && (p[1].revents & POLLOUT), "poll: nada que leer, sitio para escribir");
		MIRA(write(e, "z", 1) == 1, "escribir una letra");
		p[0].revents = 0;
		MIRA(poll(p, 1, 1000) == 1 && (p[0].revents & POLLIN), "poll: algo que leer en el maestro");
		vacía(m);
	}
	{
		int n = 0;
		MIRA(ioctl(m, FIONREAD, &n) == 0 && n == 0, "FIONREAD");
	}
	/* el tamaño */
	memset(&w, 0, sizeof w);
	w.ws_row = 40;
	w.ws_col = 132;
	w.ws_xpixel = 1056;
	w.ws_ypixel = 640;
	MIRA(ioctl(m, TIOCSWINSZ, &w) == 0, "TIOCSWINSZ");
	memset(&w, 0, sizeof w);
	MIRA(ioctl(e, TIOCGWINSZ, &w) == 0 && w.ws_row == 40 && w.ws_col == 132 && w.ws_xpixel == 1056, "TIOCGWINSZ del otro lado");
	close(e);
	close(m);

	/* un intérprete de verdad: setsid, la terminal de control, Ctrl+C,
	 * SIGWINCH, /dev/tty y colgar */
	MIRA(abre_par(&m, &e, nombre) == 0, "otra terminal");
	/* (el esclavo del padre sigue abierto hasta que acaba el hijo: sin
	 * nadie al otro lado, Linux da POLLHUP al momento) */
	{
		pid_t h = fork();
		if (h == 0) {
			int fd, tty;
			char b[64];
			struct sigaction sa;

			memset(&sa, 0, sizeof sa);
			sa.sa_handler = al_int;
			sigaction(SIGINT, &sa, 0);
			sa.sa_handler = al_winch;
			sigaction(SIGWINCH, &sa, 0);
			setsid();
			fd = open(nombre, O_RDWR);		/* sin O_NOCTTY: la de control */
			if (fd < 0)
				_exit(10);
			dup2(fd, 0);
			dup2(fd, 1);
			dup2(fd, 2);
			if (fd > 2)
				close(fd);
			tty = open("/dev/tty", O_RDWR);	/* la de control: esta */
			if (tty < 0)
				_exit(11);
			if (write(tty, "por /dev/tty\n", 13) != 13)
				_exit(12);
			close(tty);
			if (tcgetpgrp(0) != getpgrp())
				_exit(13);
			if (write(1, "listo\n", 6) != 6)
				_exit(16);
			/* espera Ctrl+C y el cambio de tamaño */
			for (k = 0; k < 300 && (!vista_int || !vista_winch); k++)
				usleep(10000);
			snprintf(b, sizeof b, "visto: int %d winch %d\n", (int)vista_int, (int)vista_winch);
			if (write(1, b, strlen(b)) != (ssize_t)strlen(b))
				_exit(17);
			/* 256 KB al terminal */
			{
				static char g[262144];
				size_t i, hecho = 0;
				for (i = 0; i < sizeof g; i++)
					g[i] = (char)('a' + i % 26);
				while (hecho < sizeof g) {
					ssize_t x = write(1, g + hecho, sizeof g - hecho);
					if (x <= 0)
						_exit(14);
					hecho += (size_t)x;
				}
			}
			_exit(vista_int && vista_winch ? 0 : 15);
		}
		MIRA(h > 0, "fork");
		r = lee_hasta(m, t, 6 + 14 + 1, 3000);
		MIRA(strstr(t, "por /dev/tty\r\n") != NULL, "/dev/tty es la terminal de control");
		MIRA(strstr(t, "listo\r\n") != NULL, "el hijo, en su terminal");
		MIRA(write(m, "\x03", 1) == 1, "Ctrl+C");
		memset(&w, 0, sizeof w);
		w.ws_row = 30;
		w.ws_col = 100;
		MIRA(ioctl(m, TIOCSWINSZ, &w) == 0, "TIOCSWINSZ con el hijo");
		r = lee_hasta(m, t, 64, 4000);
		MIRA(strstr(t, "visto: int 1 winch 1") != NULL, "SIGINT (Ctrl+C) y SIGWINCH al grupo de delante");
		{
			/* los 256 KB, sin perder ni cambiar nada (con \n: no hay) */
			static char g[262144 + 100];
			size_t n = 0, i;
			int bien = 1;
			struct pollfd p = { m, POLLIN, 0 };
			const char *v = strstr(t, "winch 1\r\n");
			if (v) {
				v += 9;
				n = strlen(v);
				memcpy(g, v, n);
			}
			while (n < 262144 && poll(&p, 1, 3000) > 0) {
				ssize_t x = read(m, g + n, 262144 - n);
				if (x <= 0)
					break;
				n += (size_t)x;
			}
			for (i = 0; i < n; i++)
				if (g[i] != (char)('a' + i % 26))
					bien = 0;
			MIRA(n == 262144 && bien, "256 KB del hijo al terminal, enteros");
		}
		{
			int s = -1;
			MIRA(waitpid(h, &s, 0) == h && WIFEXITED(s) && WEXITSTATUS(s) == 0, "el hijo acaba bien");
			if (!(WIFEXITED(s) && WEXITSTATUS(s) == 0))
				printf("  (el hijo: %s %d)\n", WIFEXITED(s) ? "código" : "señal", WIFEXITED(s) ? WEXITSTATUS(s) : WTERMSIG(s));
		}
		close(e);
		/* sin nadie al otro lado: EIO y POLLHUP */
		{
			struct pollfd p = { m, POLLIN, 0 };
			MIRA(poll(&p, 1, 1000) == 1 && (p.revents & POLLHUP), "colgada por el otro lado: POLLHUP");
			MIRA(read(m, t, 10) < 0 && errno == EIO, "colgada por el otro lado: EIO");
		}
		close(m);
	}
	/* cerrar el maestro: el esclavo lee 0 y no puede escribir */
	MIRA(abre_par(&m, &e, nombre) == 0, "otra más");
	close(m);
	MIRA(read(e, t, 10) == 0, "sin el maestro, leer da 0");
	MIRA(write(e, "x", 1) < 0 && errno == EIO, "sin el maestro, escribir da EIO");
	close(e);
	/* (ya no está: se ha soltado) */
	if (hispa) {
		e = open(nombre, O_RDWR | O_NOCTTY);
		MIRA(e < 0 && errno == ENOENT, "[Hispa-64] soltada al cerrar los dos lados");
		if (e >= 0)
			close(e);
	}
	/* muchas a la vez */
	{
		int ms[40], es[40], n = 0, bien = 1;
		for (k = 0; k < 40; k++)
			if (abre_par(&ms[k], &es[k], nombre) == 0)
				n++;
		for (k = 0; k < n; k++) {
			char b[16];
			snprintf(b, sizeof b, "t%d\r", k);
			if (write(ms[k], b, strlen(b)) < 0)
				bien = 0;
		}
		for (k = 0; k < n; k++) {
			char b[16], q[16];
			int x;
			snprintf(q, sizeof q, "t%d\n", k);
			x = (int)read(es[k], b, sizeof b - 1);
			if (x < 0 || (b[x] = 0, strcmp(b, q)))
				bien = 0;
			close(es[k]);
			close(ms[k]);
		}
		MIRA(n == 40 && bien, "40 terminales a la vez, cada una lo suyo");
	}
	return acaba("MPTY");
}
