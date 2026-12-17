/* ssh64.c - Hispa-64: SSH, el cliente de SSH en la terminal (docs/64/
 * HISPA-64.md, la sección de la seguridad). El transporte es el de
 * Hispa-Pentium (castel/nucleo32/ssh/ssh.c: curve25519-sha256, ssh-ed25519 y
 * chacha20-poly1305@openssh.com), compilado tal cual con la capa de Hispa-64
 * (seguridad/comun); esto es el programa, nuevo:
 *
 *   SSH [-p PUERTO] [-i LLAVE] [-l USUARIO] [-t|-T] [USUARIO@]EQUIPO [ORDEN...]
 *   SSH -s [...] EQUIPO sftp   [Panel Hispa] un subsistema (sftp), por la entrada y la salida
 *   SSH --acepta-nuevo ...     un equipo nuevo, se recuerda sin preguntar
 *   SSH --llave        la llave propia (se hace si no la hay) y su línea pública
 *   SSH --ayuda
 *
 * - La llave propia: Ed25519, en $HOME/.ssh/id_ed25519 (el formato de
 *   OpenSSH, sin cifrar, solo para su dueño) y la pública en id_ed25519.pub;
 *   se hace sola la primera vez. Se prueba antes que la contraseña.
 * - Los equipos conocidos, en $HOME/.ssh/known_hosts (el formato de OpenSSH).
 *   La primera vez se enseña la huella (SHA256:...) y se pregunta; si la
 *   llave de un equipo cambia, un aviso grande y NO se entra (hay que quitar
 *   su línea a mano, sabiendo por qué ha cambiado).
 * - La contraseña, sin eco (3 intentos).
 * - Sin ORDEN: la terminal del otro equipo (pty-req y shell), en modo crudo;
 *   «~.» al principio de una línea corta la conexión. Con ORDEN: la orden,
 *   lo que dice a la salida (y sus errores a la de errores), y su código.
 * Códigos: el de la orden; 255 si no se conecta o no se entra.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <termios.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "ssh.h"
#include "llaves.h"
#include "monocypher.h"
#include "monocypher-ed25519.h"

#define VENTANA_MIA 262144
#define MAX_TROZO 32768

static struct ssh S;
static u8 m[SSH_CABE];
static char equipo[256], usuario[64], orden[4096], ruta_llave[512], ruta_conocidos[512], casa[256];
static u32 puerto = 22;
static int con_terminal = -1, crudo;
static struct termios antes;
static int salir_con = 255;
static int subsistema, acepta_nuevo;	/* [Panel Hispa] -s (ORDEN es un subsistema: sftp) y --acepta-nuevo */

static void aviso(const char *f, ...)
{
	va_list va;
	va_start(va, f);
	fputs("SSH: ", stderr);
	vfprintf(stderr, f, va);
	fputs(crudo ? "\r\n" : "\n", stderr);
	va_end(va);
}

static void vuelve_terminal(void)
{
	if (crudo) {
		tcsetattr(0, TCSAFLUSH, &antes);
		crudo = 0;
	}
}

static void pon_crudo(void)
{
	struct termios t;
	if (tcgetattr(0, &antes))
		return;
	t = antes;
	t.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN | ECHONL);
	t.c_iflag &= ~(ICRNL | INLCR | IGNCR | IXON | ISTRIP | BRKINT);
	t.c_oflag &= ~OPOST;
	t.c_cc[VMIN] = 1;
	t.c_cc[VTIME] = 0;
	if (tcsetattr(0, TCSAFLUSH, &t) == 0) {
		crudo = 1;
		atexit(vuelve_terminal);
	}
}

static void al_senal(int s)
{
	vuelve_terminal();
	signal(s, SIG_DFL);
	raise(s);
}

/* una línea de la consola (sin eco si «secreta»): su largo, o -1 */
static int lee_linea(const char *pregunta, char *d, int cabe, int secreta)
{
	struct termios t, sin;
	int tty = isatty(0) && tcgetattr(0, &t) == 0, n;
	fputs(pregunta, stderr);
	fflush(stderr);
	if (tty && secreta) {
		sin = t;
		sin.c_lflag &= ~ECHO;
		tcsetattr(0, TCSAFLUSH, &sin);
	}
	n = 0;
	for (;;) {
		char c;
		ssize_t k = read(0, &c, 1);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0) {
			if (!n) {
				n = -1;
				break;
			}
			break;
		}
		if (c == '\n' || c == '\r')
			break;
		if (n < cabe - 1)
			d[n++] = c;
	}
	if (n >= 0)
		d[n] = 0;
	if (tty && secreta) {
		tcsetattr(0, TCSAFLUSH, &t);
		fputs("\n", stderr);
	}
	return n;
}

static int si_no(const char *pregunta)
{
	char r[16];
	if (lee_linea(pregunta, r, sizeof r, 0) < 0)
		return 0;
	return !strcmp(r, "s") || !strcmp(r, "S") || !strcmp(r, "si") || !strcmp(r, "sí") || !strcmp(r, "Si") ||
	       !strcmp(r, "Sí") || !strcmp(r, "SI") || !strcmp(r, "y") || !strcmp(r, "yes");
}

/* ---- el equipo: ¿es el de siempre? ---- */
int ssh_comprueba_servidor(struct ssh *s, const u8 *blob, u32 n)
{
	char quien[300], huella[64];
	int r, linea = 0;

	if (puerto == 22)
		snprintf(quien, sizeof quien, "%s", equipo);
	else
		snprintf(quien, sizeof quien, "[%s]:%u", equipo, puerto);
	ssh_huella(blob, n, huella);
	r = conocido_mira(ruta_conocidos, quien, blob, n, &linea);
	if (r == 1)
		return 0;
	if (r < 0) {
		fprintf(stderr,
			"\n"
			"@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@\n"
			"@  ¡ATENCIÓN! LA LLAVE DE ESTE EQUIPO HA CAMBIADO            @\n"
			"@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@\n"
			"La llave de %s no es la que se guardó la otra vez.\n"
			"Ahora dice ser: ssh-ed25519 %s\n"
			"Puede que alguien se haya puesto en medio para leer lo que escriba\n"
			"(y su contraseña), o que ese equipo se haya instalado de nuevo.\n"
			"No se entra. Si sabe seguro que es lo segundo, quite la línea %d de\n"
			"%s y vuelva a probar.\n\n",
			quien, huella, linea, ruta_conocidos);
		formatear(s->error, sizeof s->error, "la llave del equipo ha cambiado: no se entra");
		return -1;
	}
	fprintf(stderr, "Es la primera vez que se entra en %s.\n"
		"Su llave: ssh-ed25519 %s\n"
		"(Si puede, compruebe esa huella en el otro equipo antes de seguir.)\n", quien, huella);
	if (acepta_nuevo)
		fprintf(stderr, "(--acepta-nuevo: se recuerda sin preguntar)\n");
	else if (!si_no("¿Seguir y recordar este equipo? (s/n) ")) {
		formatear(s->error, sizeof s->error, "no se sigue: el equipo no se ha dado por bueno");
		return -1;
	}
	if (conocido_pon(ruta_conocidos, quien, blob, n))
		fprintf(stderr, "(no se ha podido guardar en %s: se preguntará otra vez)\n", ruta_conocidos);
	else
		fprintf(stderr, "Recordado en %s.\n", ruta_conocidos);
	return 0;
}

/* ---- la llave propia ---- */
static void comentario(char *t, int cabe)
{
	char eq[64] = "hispa64";
	gethostname(eq, sizeof eq - 1);
	snprintf(t, cabe, "%s@%s", getenv("USER") ? getenv("USER") : "usuario", eq);
}

static int llave_propia(u8 sem[32], u8 pub[32], int hacer)
{
	int r = llave_lee(ruta_llave, sem, pub);
	char c[120];
	u8 s[64];
	if (r == -3) {
		aviso("la llave %s va cifrada con una frase: aún no se sabe abrir así; se sigue sin ella", ruta_llave);
		return -1;
	}
	if (r == -2) {
		aviso("la llave %s no se entiende (solo Ed25519 de OpenSSH): se sigue sin ella", ruta_llave);
		return -1;
	}
	if (r == 0)
		return 0;
	if (!hacer)
		return -1;
	h_azar(sem, 32);
	{
		u8 sc[32];
		memcpy(sc, sem, 32);
		crypto_ed25519_key_pair(s, pub, sc);
		crypto_wipe(s, 64);
	}
	comentario(c, sizeof c);
	if (llave_escribe(ruta_llave, sem, pub, c)) {
		aviso("no se puede guardar la llave nueva en %s", ruta_llave);
		crypto_wipe(sem, 32);
		return -1;
	}
	fprintf(stderr, "SSH: llave propia nueva (Ed25519) en %s; la pública, en %s.pub\n", ruta_llave, ruta_llave);
	return 0;
}

static int muestra_llave(void)
{
	u8 sem[32], pub[32];
	char l[300], c[120];
	if (llave_propia(sem, pub, 1))
		return 1;
	crypto_wipe(sem, 32);
	comentario(c, sizeof c);
	llave_linea(pub, c, l, sizeof l);
	printf("%s\n", l);
	fprintf(stderr, "(Póngala en el ~/.ssh/authorized_keys del otro equipo para entrar sin contraseña.)\n");
	return 0;
}

/* ---- entrar ---- */
static char metodos[200];

static int espera(u8 a, u8 b, const u8 **pl, u32 *n)
{
	for (;;) {
		int r = ssh_lee(&S, pl, n, 100);
		if (r < 0)
			return -1;
		if (r == 0)
			continue;
		if (**pl == SSH_USERAUTH_BANNER) {
			struct slee l;
			static char t[2048];
			sl_inicia(&l, *pl + 1, *n - 1);
			sl_texto(&l, t, sizeof t);
			fputs(t, stderr);
			continue;
		}
		if (**pl == SSH_USERAUTH_FAILURE) {
			struct slee l;
			sl_inicia(&l, *pl + 1, *n - 1);
			sl_texto(&l, metodos, sizeof metodos);
		}
		if (**pl == a || **pl == b)
			return 0;
	}
}

static int pide(const char *metodo, struct sbuf *b)
{
	sb_inicia(b, m, sizeof m);
	sb_u8(b, SSH_USERAUTH_REQUEST);
	sb_texto(b, usuario);
	sb_texto(b, "ssh-connection");
	sb_texto(b, metodo);
	return 0;
}

static int entra(void)
{
	const u8 *pl;
	u32 n;
	struct sbuf b;
	u8 sem[32], sec[64], pub[32], blob[51], firma[64];
	static u8 f[1024];
	int intentos;

	sb_inicia(&b, m, sizeof m);
	sb_u8(&b, SSH_SERVICE_REQUEST);
	sb_texto(&b, "ssh-userauth");
	if (ssh_envia(&S, m, b.n) < 0 || espera(SSH_SERVICE_ACCEPT, SSH_SERVICE_ACCEPT, &pl, &n) < 0)
		return -1;
	if (llave_propia(sem, pub, 1) == 0) {
		u32 nf;
		crypto_ed25519_key_pair(sec, pub, sem);
		ssh_blob_ed25519(pub, blob);
		nf = ssh_lo_firmado(&S, f, sizeof f, usuario, (const u8 *)"ssh-ed25519", 11, blob, 51);
		crypto_ed25519_sign(firma, sec, f, nf);
		crypto_wipe(sec, 64);
		pide("publickey", &b);
		sb_u8(&b, 1);
		sb_texto(&b, "ssh-ed25519");
		sb_cad(&b, blob, 51);
		sb_u32(&b, 4 + 11 + 4 + 64);
		sb_texto(&b, "ssh-ed25519");
		sb_cad(&b, firma, 64);
		if (ssh_envia(&S, m, b.n) < 0 || espera(SSH_USERAUTH_SUCCESS, SSH_USERAUTH_FAILURE, &pl, &n) < 0)
			return -1;
		if (*pl == SSH_USERAUTH_SUCCESS) {
			h_apunta("dentro, con la llave propia");
			return 0;
		}
	} else {
		pide("none", &b);
		if (ssh_envia(&S, m, b.n) < 0 || espera(SSH_USERAUTH_SUCCESS, SSH_USERAUTH_FAILURE, &pl, &n) < 0)
			return -1;
		if (*pl == SSH_USERAUTH_SUCCESS)
			return 0;
	}
	if (!strstr(metodos, "password")) {
		aviso("%s no deja entrar con contraseña (deja: %s).", equipo, metodos[0] ? metodos : "nada");
		aviso("Para entrar con su llave, ponga esta línea en el ~/.ssh/authorized_keys de %s@%s:", usuario, equipo);
		muestra_llave();
		formatear(S.error, sizeof S.error, "no se ha podido entrar");
		return -1;
	}
	for (intentos = 0; intentos < 3; intentos++) {
		static char clave[512], p[400];
		int nc;
		snprintf(p, sizeof p, "Contraseña de %s@%s: ", usuario, equipo);
		nc = lee_linea(p, clave, sizeof clave, 1);
		if (nc < 0)
			break;
		pide("password", &b);
		sb_u8(&b, 0);
		sb_cad(&b, clave, nc);
		crypto_wipe(clave, sizeof clave);
		if (ssh_envia(&S, m, b.n) < 0) {
			crypto_wipe(m, sizeof m);
			return -1;
		}
		crypto_wipe(m, b.n);
		if (espera(SSH_USERAUTH_SUCCESS, SSH_USERAUTH_FAILURE, &pl, &n) < 0)
			return -1;
		if (*pl == SSH_USERAUTH_SUCCESS)
			return 0;
		fprintf(stderr, "No es esa (o el usuario no existe allí).\n");
	}
	formatear(S.error, sizeof S.error, "no se ha podido entrar");
	return -1;
}

/* ---- el canal ---- */
static u32 suyo, ventana_suya, max_suyo, consumido;
static int eof_enviado, cerrado;

static int envia_datos(const u8 *d, u32 n)
{
	struct sbuf b;
	while (n) {
		u32 k = n;
		if (k > max_suyo)
			k = max_suyo;
		if (k > ventana_suya)
			k = ventana_suya;
		if (k > MAX_TROZO)
			k = MAX_TROZO;
		if (!k) {
			/* (la ventana del otro, llena: se espera a que la abra) */
			const u8 *pl;
			u32 np;
			int r = ssh_lee(&S, &pl, &np, 100);
			if (r < 0)
				return -1;
			if (r > 0 && *pl == SSH_CHANNEL_WINDOW_ADJUST) {
				struct slee l;
				sl_inicia(&l, pl + 1, np - 1);
				sl_u32(&l);
				ventana_suya += sl_u32(&l);
			}
			continue;
		}
		sb_inicia(&b, m, sizeof m);
		sb_u8(&b, SSH_CHANNEL_DATA);
		sb_u32(&b, suyo);
		sb_cad(&b, d, k);
		if (ssh_envia(&S, m, b.n) < 0)
			return -1;
		ventana_suya -= k;
		d += k;
		n -= k;
	}
	return 0;
}

static int envia_canal(u32 tipo)
{
	struct sbuf b;
	sb_inicia(&b, m, sizeof m);
	sb_u8(&b, tipo);
	sb_u32(&b, suyo);
	return ssh_envia(&S, m, b.n);
}

static void escribe_todo(int fd, const u8 *d, u32 n)
{
	while (n) {
		ssize_t k = write(fd, d, n);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return;
		d += k;
		n -= k;
	}
}

static int abre_sesion(void)
{
	struct sbuf b;
	const u8 *pl;
	u32 n;
	struct winsize w;

	sb_inicia(&b, m, sizeof m);
	sb_u8(&b, SSH_CHANNEL_OPEN);
	sb_texto(&b, "session");
	sb_u32(&b, 0);
	sb_u32(&b, VENTANA_MIA);
	sb_u32(&b, MAX_TROZO);
	if (ssh_envia(&S, m, b.n) < 0)
		return -1;
	for (;;) {
		struct slee l;
		int r = ssh_lee(&S, &pl, &n, 100);
		if (r < 0)
			return -1;
		if (r == 0)
			continue;
		if (*pl == SSH_CHANNEL_OPEN_FAILURE) {
			char t[200];
			sl_inicia(&l, pl + 1, n - 1);
			sl_u32(&l);
			sl_u32(&l);
			sl_texto(&l, t, sizeof t);
			formatear(S.error, sizeof S.error, "el otro equipo no abre la sesión: %s", t);
			return -1;
		}
		if (*pl != SSH_CHANNEL_OPEN_CONFIRMATION)
			continue;
		sl_inicia(&l, pl + 1, n - 1);
		sl_u32(&l);
		suyo = sl_u32(&l);
		ventana_suya = sl_u32(&l);
		max_suyo = sl_u32(&l);
		if (max_suyo > MAX_TROZO || !max_suyo)
			max_suyo = MAX_TROZO;
		break;
	}
	if (con_terminal) {
		const char *term = getenv("TERM");
		if (ioctl(0, TIOCGWINSZ, &w) || !w.ws_col) {
			w.ws_col = 80;
			w.ws_row = 25;
		}
		sb_inicia(&b, m, sizeof m);
		sb_u8(&b, SSH_CHANNEL_REQUEST);
		sb_u32(&b, suyo);
		sb_texto(&b, "pty-req");
		sb_u8(&b, 0);
		sb_texto(&b, term && *term ? term : "vt100");
		sb_u32(&b, w.ws_col);
		sb_u32(&b, w.ws_row);
		sb_u32(&b, 0);
		sb_u32(&b, 0);
		sb_texto(&b, "");
		if (ssh_envia(&S, m, b.n) < 0)
			return -1;
	}
	sb_inicia(&b, m, sizeof m);
	sb_u8(&b, SSH_CHANNEL_REQUEST);
	sb_u32(&b, suyo);
	if (orden[0] && subsistema) {
		sb_texto(&b, "subsystem");
		sb_u8(&b, 1);
		sb_texto(&b, orden);
	} else if (orden[0]) {
		sb_texto(&b, "exec");
		sb_u8(&b, 1);
		sb_texto(&b, orden);
	} else {
		sb_texto(&b, "shell");
		sb_u8(&b, 1);
	}
	return ssh_envia(&S, m, b.n);
}

/* lo que llega por el canal; -1 si se acaba la conexión, 1 si se cierra el canal */
static int atiende(const u8 *pl, u32 n)
{
	struct slee l;
	const u8 *d;
	u32 nd;
	struct sbuf b;

	sl_inicia(&l, pl + 1, n - 1);
	switch (*pl) {
	case SSH_CHANNEL_DATA:
	case SSH_CHANNEL_EXTENDED_DATA:
		sl_u32(&l);
		if (*pl == SSH_CHANNEL_EXTENDED_DATA)
			sl_u32(&l);
		d = sl_cad(&l, &nd);
		if (l.mal)
			break;
		escribe_todo(*pl == SSH_CHANNEL_DATA ? 1 : 2, d, nd);
		consumido += nd;
		if (consumido >= VENTANA_MIA / 2) {
			sb_inicia(&b, m, sizeof m);
			sb_u8(&b, SSH_CHANNEL_WINDOW_ADJUST);
			sb_u32(&b, suyo);
			sb_u32(&b, consumido);
			consumido = 0;
			if (ssh_envia(&S, m, b.n) < 0)
				return -1;
		}
		break;
	case SSH_CHANNEL_WINDOW_ADJUST:
		sl_u32(&l);
		ventana_suya += sl_u32(&l);
		break;
	case SSH_CHANNEL_REQUEST: {
		const u8 *q;
		u32 nq;
		int quiere;
		sl_u32(&l);
		q = sl_cad(&l, &nq);
		quiere = sl_u8(&l);
		if (sl_cad_es(q, nq, "exit-status"))
			salir_con = sl_u32(&l) & 255;
		else if (sl_cad_es(q, nq, "exit-signal")) {
			char t[32];
			sl_texto(&l, t, sizeof t);
			aviso("la orden se ha cerrado por la señal %s", t);
			salir_con = 128 + 2;
		}
		if (quiere && envia_canal(SSH_CHANNEL_FAILURE) < 0)
			return -1;
		break;
	}
	case SSH_CHANNEL_SUCCESS:
		break;
	case SSH_CHANNEL_FAILURE:
		formatear(S.error, sizeof S.error, "el otro equipo no da %s", orden[0] ? "la orden" : "la terminal");
		return -1;
	case SSH_CHANNEL_EOF:
		break;
	case SSH_CHANNEL_CLOSE:
		if (!cerrado)
			envia_canal(SSH_CHANNEL_CLOSE);
		cerrado = 1;
		return 1;
	case SSH_GLOBAL_REQUEST: {
		const u8 *q;
		u32 nq;
		q = sl_cad(&l, &nq);
		(void)q;
		if (sl_u8(&l)) {
			m[0] = SSH_REQUEST_FAILURE;
			if (ssh_envia(&S, m, 1) < 0)
				return -1;
		}
		break;
	}
	}
	return 0;
}

static int sesion(void)
{
	static u8 ent[MAX_TROZO], sale[MAX_TROZO * 2];
	int inicio_linea = 1, tilde = 0, fd = h_descriptor(S.sock);

	for (;;) {
		struct pollfd p[2];
		const u8 *pl;
		u32 n;
		int r;
		/* lo que ya está en el búfer de ssh.c */
		for (;;) {
			r = ssh_lee(&S, &pl, &n, 0);
			if (r < 0)
				return cerrado ? 0 : -1;
			if (r == 0)
				break;
			r = atiende(pl, n);
			if (r < 0)
				return -1;
			if (r > 0)
				return 0;
		}
		p[0].fd = fd, p[0].events = POLLIN;
		p[1].fd = 0, p[1].events = eof_enviado ? 0 : POLLIN;
		if (poll(p, eof_enviado ? 1 : 2, 1000) < 0 && errno != EINTR)
			return -1;
		if (!eof_enviado && (p[1].revents & (POLLIN | POLLHUP | POLLERR))) {
			ssize_t k = read(0, ent, sizeof ent);
			u32 i, j = 0;
			if (k <= 0) {
				if (k < 0 && errno == EINTR)
					continue;
				if (envia_canal(SSH_CHANNEL_EOF) < 0)
					return -1;
				eof_enviado = 1;
				continue;
			}
			if (!crudo) {
				if (envia_datos(ent, k) < 0)
					return -1;
				continue;
			}
			/* «~.» al principio de una línea: cortar */
			for (i = 0; i < (u32)k; i++) {
				u8 c = ent[i];
				if (tilde) {
					tilde = 0;
					if (c == '.') {
						fputs("\r\nSSH: cortado (~.)\r\n", stderr);
						ssh_corta(&S, 11, "cortado por el usuario");
						return 0;
					}
					if (c != '~')
						sale[j++] = '~';
				} else if (inicio_linea && c == '~') {
					tilde = 1;
					continue;
				}
				sale[j++] = c;
				inicio_linea = c == '\r' || c == '\n';
			}
			if (j && envia_datos(sale, j) < 0)
				return -1;
		}
	}
}

static void ayuda(void)
{
	printf("SSH, el cliente de SSH de Hispa-64.\n"
	       "  SSH [-p PUERTO] [-i LLAVE] [-l USUARIO] [-t|-T] [USUARIO@]EQUIPO [ORDEN...]\n"
	       "      sin ORDEN, la terminal del otro equipo («~.» al principio de una línea la corta);\n"
	       "      con ORDEN, la hace allí y acaba con su código.\n"
	       "  SSH -s [...] EQUIPO sftp   el subsistema (sftp) en vez de una orden, por la entrada y la salida\n"
	       "  --acepta-nuevo  un equipo que aún no se conoce, se recuerda sin preguntar (si cambia, no se entra)\n"
	       "  SSH --llave     la llave propia (se hace si no la hay) y su línea pública\n"
	       "La llave, en $HOME/.ssh/id_ed25519; los equipos conocidos, en $HOME/.ssh/known_hosts.\n");
}

int main(int argc, char **argv)
{
	int i, solo_llave = 0;
	u32 ip, s;
	char *dest = 0, *arroba;

	h_inicia("ssh");
	h_registro_serie = getenv("SSH_TRAZA") != 0;
	snprintf(casa, sizeof casa, "%s", getenv("HOME") && *getenv("HOME") ? getenv("HOME") : "/casa");
	snprintf(ruta_llave, sizeof ruta_llave, "%s/.ssh/id_ed25519", casa);
	snprintf(ruta_conocidos, sizeof ruta_conocidos, "%s/.ssh/known_hosts", casa);
	h_copia(usuario, getenv("USER") ? getenv("USER") : "usuario", sizeof usuario);
	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--ayuda") || !strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
			ayuda();
			return 0;
		} else if (!strcmp(argv[i], "--llave"))
			solo_llave = 1;
		else if (!strcmp(argv[i], "-p") && i + 1 < argc)
			puerto = atoi(argv[++i]);
		else if (!strcmp(argv[i], "-i") && i + 1 < argc)
			h_copia(ruta_llave, argv[++i], sizeof ruta_llave);
		else if (!strcmp(argv[i], "-l") && i + 1 < argc)
			h_copia(usuario, argv[++i], sizeof usuario);
		else if (!strcmp(argv[i], "-t"))
			con_terminal = 1;
		else if (!strcmp(argv[i], "-T"))
			con_terminal = 0;
		else if (!strcmp(argv[i], "-s"))
			subsistema = 1;
		else if (!strcmp(argv[i], "--acepta-nuevo"))
			acepta_nuevo = 1;
		else if (argv[i][0] == '-' && !dest) {
			aviso("no se entiende «%s» (SSH --ayuda)", argv[i]);
			return 255;
		} else if (!dest)
			dest = argv[i];
		else {
			size_t k = strlen(orden);
			snprintf(orden + k, sizeof orden - k, "%s%s", k ? " " : "", argv[i]);
		}
	}
	if (solo_llave)
		return muestra_llave();
	if (!dest || !puerto || puerto > 65535) {
		ayuda();
		return 255;
	}
	arroba = strrchr(dest, '@');
	if (arroba) {
		*arroba = 0;
		h_copia(usuario, dest, sizeof usuario);
		dest = arroba + 1;
	}
	h_copia(equipo, dest, sizeof equipo);
	if (con_terminal < 0)
		con_terminal = !orden[0] && isatty(0);
	s = h_resolver(equipo, &ip);
	if (s) {
		aviso("%s: %s", equipo, h_texto_error_red(s));
		return 255;
	}
	s = h_conectar(ip, puerto, 15 * h_hz);
	if (ES_ERROR(s)) {
		aviso("no se conecta con %s, puerto %u: %s", equipo, puerto, h_texto_error_red(s));
		return 255;
	}
	ssh_prepara(&S, 0, s);
	if (ssh_empieza(&S) < 0 || entra() < 0 || abre_sesion() < 0) {
		aviso("%s", S.error[0] ? S.error : "no se ha podido");
		h_cerrar_red(s);
		return 255;
	}
	signal(SIGTERM, al_senal);
	signal(SIGHUP, al_senal);
	signal(SIGPIPE, SIG_IGN);
	if (con_terminal && isatty(0))
		pon_crudo();
	if (sesion() < 0) {
		vuelve_terminal();
		aviso("%s", S.error[0] ? S.error : "la conexión se ha cortado");
		h_cerrar_red(s);
		return 255;
	}
	vuelve_terminal();
	if (!cerrado && !orden[0])
		salir_con = 0;
	if (salir_con == 255 && cerrado)
		salir_con = 0;
	ssh_corta(&S, 11, "adiós");
	h_cerrar_red(s);
	return salir_con;
}
