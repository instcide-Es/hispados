/* sshd64.c - Hispa-64: SSHD, el servidor de SSH (docs/64/HISPA-64.md, la
 * sección de la seguridad). El transporte es el de Hispa-Pentium
 * (castel/nucleo32/ssh/ssh.c, tal cual, con la capa de seguridad/comun);
 * esto es el servidor, nuevo, para los usuarios de Hispa-64:
 *
 *   SSHD --servicio     el servicio (lo arranca «SEGURIDAD --arranque» si en
 *                       /casa/.hispa/seguridad.txt dice «sshd=si»): escucha en
 *                       «sshd_puerto=» (22) y atiende hasta 4 conexiones a la vez
 *   SSHD --una          atiende una conexión y acaba (las pruebas)
 *   SSHD --puerto N     (con las dos de arriba) otro puerto
 *   SSHD --llaves ARCHIVO   (sin cuentas) las llaves que entran, de ese archivo
 *                       en vez de /casa/.ssh/authorized_keys (las pruebas)
 *   SSHD                el estado: encendido o no, el puerto, la huella de la llave
 *
 * Apagado hasta que se enciende en Ajustes › Seguridad (eso escribe «sshd=si»).
 * Lo que lee de seguridad.txt (o del archivo de HISPA_SEGURIDAD=):
 *   sshd=si|no              (solo --servicio lo mira)
 *   sshd_puerto=22
 *   sshd_contrasena=si|no   entrar con contraseña (si no, solo con llave)
 *
 * - La llave del equipo: Ed25519, en /casa/.hispa/ssh/llave_equipo (el formato
 *   de OpenSSH, 0600; solo la lee uid 0), hecha la primera vez. Sin /casa (la
 *   memoria USB, las pruebas), en /tmp/hispa-sshd/llave_equipo, y se dice.
 * - Quién entra: con cuentas (/casa/.hispa/usuarios), cada uno con SU
 *   contraseña (Argon2id, programas/usuarios/cuentas.c; las cuentas aún sin
 *   contraseña no entran con contraseña) o con una llave de SU
 *   /casa/NOMBRE/.ssh/authorized_keys. Sin cuentas (la casa de un solo
 *   usuario, uid 0), solo con una llave de /casa/.ssh/authorized_keys.
 *   Tras una contraseña mala, 2 s, 4, 6...; 3 malas o 6 fallos, fuera; 2
 *   minutos para entrar; más de 10 conexiones en un minuto desde la misma IP,
 *   fuera sin hablar.
 * - Dentro: un proceso del usuario (setgroups, setresgid, setresuid; HOME=
 *   /casa/NOMBRE, USER, LOGNAME, HISPA_SIN_ENTRADA=1, SSH_CONNECTION) con el
 *   intérprete ORDENES («shell») o la orden («exec»: un programa de la unidad o
 *   una orden del intérprete). Con /dev/ptmx (las terminales virtuales, que
 *   trae otra rama), en una terminal de verdad; sin ella, por tuberías: SSHD
 *   hace de terminal (el eco, Retroceso, Ctrl+C al grupo, Ctrl+D, los saltos
 *   de línea).
 * - El registro, por la salida de errores: «sshd: entra ana (uid 1000) desde
 *   10.0.2.2 con su llave»...
 * - [servidor] Los vetos (como fail2ban): las conexiones que acaban sin entrar
 *   por no saber entrar (llave o contraseña que no valen, o el tiempo) se
 *   cuentan por IP; con 5 en 10 minutos, la IP se veta en el cortafuegos del
 *   núcleo (/dev/cortafuegos, «veta=IP:S») 10 minutos, y cada vez que vuelve
 *   a pasar, el doble (hasta 24 h). «--veta N/S» (N fallos, S segundos;
 *   «--veta no», sin vetos) o «sshd_veta=N/S» en los ajustes. Y el tope de
 *   conexiones por minuto desde una IP (10): «--por-minuto N».
 * - [servidor] En la edición servidor (HISPA_EDICION=servidor) lo arranca el
 *   gestor de servicios (el servicio «sshd») y está encendido si los ajustes
 *   no dicen «sshd=no».
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <signal.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "ssh.h"
#include "llaves.h"
#include "cuentas.h"
#include "monocypher.h"
#include "monocypher-ed25519.h"

#define VENTANA 262144
#define MAX_TROZO 32768
#define MAX_A_LA_VEZ 4

extern char **environ;

static struct ssh S;
static u8 m[SSH_CABE];
static char casa_raiz[200] = "/casa", ruta_seg[300], ruta_llave[300], ip_otro[20], llaves_arg[300];
static u32 puerto = 22;
static int con_contrasena = 1;
static cu_usuario U[CU_MAX];
static int n_usuarios = -1;		/* -1: sin cuentas */
static int quien = -1;			/* el usuario que ha entrado (con cuentas) */
static char nombre_quien[64];

/* ---- los ajustes ---- */
static int lee_ajuste(const char *clave, char *v, int cabe)
{
	static char t[4096];
	int n = h_lee_archivo(ruta_seg, t, sizeof t - 1);
	if (n <= 0)
		return 0;
	t[n] = 0;
	return h_ini(t, clave, v, cabe);
}

static void lee_ajustes(void)
{
	char v[32];
	if (lee_ajuste("sshd_puerto", v, sizeof v) && atoi(v) > 0 && atoi(v) < 65536)
		puerto = atoi(v);
	if (lee_ajuste("sshd_contrasena", v, sizeof v))
		con_contrasena = !(v[0] == 'n' || v[0] == 'N' || v[0] == '0');
}

/* [servidor] ¿la edición servidor? lo dice el núcleo (/etc/hispa-edicion; no
 * se puede falsear); si no lo tiene (Linux: las pruebas), HISPA_EDICION */
static int servidor(void)
{
	char t[32];
	const char *e;
	int f = open("/etc/hispa-edicion", O_RDONLY | O_CLOEXEC), n;
	if (f >= 0) {
		n = read(f, t, sizeof t - 1);
		close(f);
		return n >= 8 && !strncmp(t, "servidor", 8);
	}
	e = getenv("HISPA_EDICION");
	return e && !strcmp(e, "servidor");
}

static int encendido(void)
{
	char v[32];
	/* [servidor] en la edición servidor, encendido salvo «sshd=no» */
	if (!lee_ajuste("sshd", v, sizeof v))
		return servidor();
	return v[0] == 's' || v[0] == 'S' || v[0] == '1';
}

/* ---- [servidor] los vetos ---- */
static int veta_n = 5, veta_s = 600;
static struct { u32 ip, n, desde, nivel, ultimo; } malos[64];

static void lee_veta(const char *v)
{
	int n, s;
	if (!strcmp(v, "no") || !strcmp(v, "0")) {
		veta_n = 0;
		return;
	}
	if (sscanf(v, "%d/%d", &n, &s) == 2 && n >= 1 && n <= 100 && s >= 10 && s <= 86400)
		veta_n = n, veta_s = s;
}

static void veta(u32 ip, u32 s)
{
	char t[64], l[80];
	int f, k;
	h_ip_a_texto(ip, t);
	k = snprintf(l, sizeof l, "veta=%s:%u\n", t, s);
	f = open("/dev/cortafuegos", O_WRONLY | O_CLOEXEC);
	if (f < 0 || write(f, l, k) != k)
		h_apunta("%s: no se puede vetar en el cortafuegos (%s)", t, strerror(errno));
	if (f >= 0)
		close(f);
}

/* una conexión de ip acabada sin entrar */
static void fallo_de(u32 ip)
{
	u32 ahora = h_tics(), i, viejo = 0;
	char t[16];
	if (!veta_n)
		return;
	for (i = 0; i < 64; i++)
		if (malos[i].ip == ip)
			break;
	if (i == 64) {
		for (i = 1; i < 64; i++)
			if (malos[i].ultimo < malos[viejo].ultimo)
				viejo = i;
		i = viejo;
		memset(&malos[i], 0, sizeof malos[i]);
		malos[i].ip = ip;
	}
	/* (la reincidencia se olvida tras un día sin fallos) */
	if (malos[i].ultimo && ahora - malos[i].ultimo > 86400u * h_hz)
		malos[i].nivel = 0;
	malos[i].ultimo = ahora;
	if (!malos[i].n || ahora - malos[i].desde > (u32)veta_s * h_hz) {
		malos[i].n = 0;
		malos[i].desde = ahora;
	}
	if (++malos[i].n >= (u32)veta_n) {
		u32 s = veta_s, k;
		for (k = 0; k < malos[i].nivel && s < 86400; k++)
			s *= 2;
		if (s > 86400)
			s = 86400;
		h_ip_a_texto(ip, t);
		h_apunta("%s: %u intentos fallidos: vetada %u s en el cortafuegos (la %u.ª vez)", t, malos[i].n, s, malos[i].nivel + 1);
		veta(ip, s);
		malos[i].nivel++;
		malos[i].n = 0;
	}
}

/* ---- la llave del equipo ---- */
static int llave_equipo(int hacer)
{
	u8 sem[32], pub[32], sc[32];
	char d[300];
	int r;

	snprintf(ruta_llave, sizeof ruta_llave, "%s/.hispa/ssh/llave_equipo", casa_raiz);
	snprintf(d, sizeof d, "%s/.hispa", casa_raiz);
	if (!h_existe(d)) {
		snprintf(ruta_llave, sizeof ruta_llave, "/tmp/hispa-sshd/llave_equipo");
		if (hacer)
			h_apunta("sin %s (¿sin la casa en el disco?): la llave del equipo, en %s (se pierde al apagar)", d, ruta_llave);
	}
	r = llave_lee(ruta_llave, sem, pub);
	if (r && !hacer)
		return -1;
	if (r) {
		char eq[64] = "hispa64", c[100];
		h_azar(sem, 32);
		memcpy(sc, sem, 32);
		crypto_ed25519_key_pair(S.host_secreta, pub, sc);
		gethostname(eq, sizeof eq - 1);
		snprintf(c, sizeof c, "root@%s", eq);
		if (llave_escribe(ruta_llave, sem, pub, c)) {
			h_apunta("no se puede guardar la llave del equipo en %s", ruta_llave);
			crypto_wipe(sem, 32);
			return -1;
		}
		h_apunta("llave del equipo nueva (ssh-ed25519) en %s", ruta_llave);
	}
	crypto_ed25519_key_pair(S.host_secreta, S.host_publica, sem);
	return 0;
}

static void huella(char *t)
{
	u8 blob[51];
	ssh_blob_ed25519(S.host_publica, blob);
	ssh_huella(blob, 51, t);
}

/* ---- entrar ---- */
static int envia_fallo(void)
{
	struct sbuf b;
	sb_inicia(&b, m, sizeof m);
	sb_u8(&b, SSH_USERAUTH_FAILURE);
	sb_texto(&b, n_usuarios >= 0 && con_contrasena ? "publickey,password" : "publickey");
	sb_u8(&b, 0);
	return ssh_envia(&S, m, b.n);
}

static int casa_de(char *d, int cabe)
{
	if (quien >= 0)
		return snprintf(d, cabe, "%s/%s", casa_raiz, U[quien].nombre);
	return snprintf(d, cabe, "%s", casa_raiz);
}

/* ¿puede entrar «usuario» con la llave «blob»? */
static int llave_vale(const char *usuario, const u8 *blob, u32 nb)
{
	char r[400];
	if (n_usuarios >= 0) {
		int k = cu_busca(U, n_usuarios, usuario);
		if (k < 0)
			return 0;
		snprintf(r, sizeof r, "%s/%s/.ssh/authorized_keys", casa_raiz, U[k].nombre);
	} else if (llaves_arg[0])
		h_copia(r, llaves_arg, sizeof r);
	else
		snprintf(r, sizeof r, "%s/.ssh/authorized_keys", casa_raiz);
	return llave_autorizada(r, blob, nb);
}

static int autentica(void)
{
	const u8 *pl;
	u32 n, limite = h_tics() + 120 * h_hz;
	int r, fallos = 0, malas = 0;
	struct sbuf b;

	for (;;) {
		r = ssh_lee(&S, &pl, &n, 50);
		if (r < 0)
			return -1;
		if ((int)(limite - h_tics()) <= 0)
			return -1;
		if (r == 0)
			continue;
		if (*pl == SSH_SERVICE_REQUEST) {
			struct slee l;
			const u8 *c;
			u32 nc;
			sl_inicia(&l, pl + 1, n - 1);
			c = sl_cad(&l, &nc);
			if (!sl_cad_es(c, nc, "ssh-userauth")) {
				ssh_corta(&S, 7, "solo ssh-userauth");
				return -1;
			}
			sb_inicia(&b, m, sizeof m);
			sb_u8(&b, SSH_SERVICE_ACCEPT);
			sb_texto(&b, "ssh-userauth");
			if (ssh_envia(&S, m, b.n) < 0)
				return -1;
			break;
		}
	}
	for (;;) {
		struct slee l;
		const u8 *srv, *met, *alg, *blob, *firma;
		u32 ns, nm, na, nb, nf;
		char usuario[64];
		r = ssh_lee(&S, &pl, &n, 50);
		if (r < 0)
			return -1;
		if ((int)(limite - h_tics()) <= 0) {
			ssh_corta(&S, 2, "demasiado tiempo sin entrar");
			h_apunta("%s: demasiado tiempo sin entrar", ip_otro);
			return -1;
		}
		if (r == 0 || *pl != SSH_USERAUTH_REQUEST)
			continue;
		sl_inicia(&l, pl + 1, n - 1);
		sl_texto(&l, usuario, sizeof usuario);
		srv = sl_cad(&l, &ns);
		met = sl_cad(&l, &nm);
		if (l.mal || !sl_cad_es(srv, ns, "ssh-connection") || sl_cad_es(met, nm, "none")) {
			envia_fallo();
			continue;
		}
		if (sl_cad_es(met, nm, "publickey")) {
			int con_firma = sl_u8(&l);
			alg = sl_cad(&l, &na);
			blob = sl_cad(&l, &nb);
			if (l.mal || !sl_cad_es(alg, na, "ssh-ed25519") || nb != 51 || !llave_vale(usuario, blob, nb)) {
				envia_fallo();
				if (++fallos >= 6)
					goto fuera;
				continue;
			}
			if (!con_firma) {
				sb_inicia(&b, m, sizeof m);
				sb_u8(&b, SSH_USERAUTH_PK_OK);
				sb_cad(&b, alg, na);
				sb_cad(&b, blob, nb);
				if (ssh_envia(&S, m, b.n) < 0)
					return -1;
				continue;
			}
			firma = sl_cad(&l, &nf);
			{
				static u8 f[1024];
				struct slee fl;
				const u8 *fa, *fs;
				u32 nfa, nfs, nlf;
				nlf = ssh_lo_firmado(&S, f, sizeof f, usuario, alg, na, blob, nb);
				sl_inicia(&fl, firma, nf);
				fa = sl_cad(&fl, &nfa);
				fs = sl_cad(&fl, &nfs);
				if (!l.mal && !fl.mal && nlf && sl_cad_es(fa, nfa, "ssh-ed25519") && nfs == 64 && !crypto_ed25519_check(fs, blob + 19, f, nlf)) {
					quien = n_usuarios >= 0 ? cu_busca(U, n_usuarios, usuario) : -1;
					h_copia(nombre_quien, usuario, sizeof nombre_quien);
					h_apunta("entra %s (uid %u) desde %s con su llave", usuario, quien >= 0 ? U[quien].uid : 0, ip_otro);
					goto dentro;
				}
			}
			h_apunta("%s: firma que no vale (%s)", ip_otro, usuario);
			envia_fallo();
			if (++fallos >= 6)
				goto fuera;
			continue;
		}
		if (sl_cad_es(met, nm, "password") && n_usuarios >= 0 && con_contrasena) {
			const u8 *c;
			u32 nc;
			int k, bien = 0;
			char clave[256];
			sl_u8(&l);
			c = sl_cad(&l, &nc);
			k = cu_busca(U, n_usuarios, usuario);
			if (!l.mal && k >= 0 && U[k].clave[0] && nc < sizeof clave) {
				memcpy(clave, c, nc);
				clave[nc] = 0;
				bien = cu_comprueba(clave, U[k].clave) == 1;
				cu_borra(clave, sizeof clave);
			}
			if (bien) {
				quien = k;
				h_copia(nombre_quien, usuario, sizeof nombre_quien);
				h_apunta("entra %s (uid %u) desde %s con su contraseña", usuario, U[k].uid, ip_otro);
				goto dentro;
			}
			malas++;
			h_apunta("%s: contraseña que no vale para «%s» (%d.ª)", ip_otro, usuario, malas);
			h_dormir(2 * malas * h_hz);
			envia_fallo();
			if (malas >= 3 || ++fallos >= 6)
				goto fuera;
			continue;
		}
		envia_fallo();
		if (++fallos >= 6)
			goto fuera;
	}
fuera:
	h_apunta("%s: demasiados intentos: fuera", ip_otro);
	ssh_corta(&S, 14, "demasiados intentos");
	return -1;
dentro:
	m[0] = SSH_USERAUTH_SUCCESS;
	return ssh_envia(&S, m, 1);
}

/* ---- el canal ---- */
static u32 suyo, ventana_suya, max_suyo = MAX_TROZO, consumido;
static int abierto, quiere_pty, pid_hijo = -1, codigo_hijo = -1;
static int fd_ent = -1, fd_sal = -1, fd_err = -1, con_pty, hacer_de_terminal, filtra_ordenes;
static char term[64] = "vt100";
static struct winsize tam = { 25, 80, 0, 0 };
static char linea[1024], eco_pend[1100];
static int n_linea, n_eco;
static char orden_exec[4096];

static int envia_canal(u32 tipo)
{
	struct sbuf b;
	sb_inicia(&b, m, sizeof m);
	sb_u8(&b, tipo);
	sb_u32(&b, suyo);
	return ssh_envia(&S, m, b.n);
}

static int atiende_ventana(const u8 *pl, u32 n);

static int envia_datos(int ext, const u8 *d, u32 n)
{
	struct sbuf b;
	while (n) {
		u32 k = n;
		if (k > max_suyo)
			k = max_suyo;
		if (k > ventana_suya)
			k = ventana_suya;
		if (!k) {
			const u8 *pl;
			u32 np;
			int r = ssh_lee(&S, &pl, &np, 100);
			if (r < 0)
				return -1;
			if (r > 0)
				atiende_ventana(pl, np);
			continue;
		}
		sb_inicia(&b, m, sizeof m);
		sb_u8(&b, ext ? SSH_CHANNEL_EXTENDED_DATA : SSH_CHANNEL_DATA);
		sb_u32(&b, suyo);
		if (ext)
			sb_u32(&b, 1);
		sb_cad(&b, d, k);
		if (ssh_envia(&S, m, b.n) < 0)
			return -1;
		ventana_suya -= k;
		d += k;
		n -= k;
	}
	return 0;
}

static int atiende_ventana(const u8 *pl, u32 n)
{
	struct slee l;
	if (*pl != SSH_CHANNEL_WINDOW_ADJUST)
		return 0;
	sl_inicia(&l, pl + 1, n - 1);
	sl_u32(&l);
	ventana_suya += sl_u32(&l);
	return 1;
}

/* lo que dice el hijo, al otro lado: sin terminal de verdad y con pty-req, «\n» → «\r\n»;
 * sin el eco de la línea que repite ORDENES (ya la ha visto) */
static int al_otro(int ext, const u8 *d, u32 n)
{
	static u8 o[MAX_TROZO * 2 + 16];
	u32 i, k = 0;
	for (i = 0; i < n; i++) {
		if (n_eco) {
			if (d[i] == (u8)eco_pend[0]) {
				memmove(eco_pend, eco_pend + 1, --n_eco);
				continue;
			}
			n_eco = 0;
		}
		if (hacer_de_terminal && quiere_pty && d[i] == '\n')
			o[k++] = '\r';
		o[k++] = d[i];
	}
	return k ? envia_datos(ext, o, k) : 0;
}

/* (exec de una orden del intérprete) lo de ORDENES que no es de la orden: el
 * saludo y las líneas del indicador («/casa/ana> ...») */
static int filtra(const u8 *d, u32 n)
{
	static char l[4096];
	static int nl;
	u32 i;
	if (!n && nl) {
		int k = nl;
		nl = 0;
		return envia_datos(0, (u8 *)l, k);
	}
	for (i = 0; i < n; i++) {
		if (nl < (int)sizeof l - 1)
			l[nl++] = d[i];
		if (d[i] == '\n' || i + 1 == n) {
			char *p;
			int quita = 0;
			if (d[i] != '\n' && i + 1 == n)
				break;	/* (la línea, a medias: luego) */
			l[nl] = 0;
			if (!strncmp(l, "ORDENES, ", 9))
				quita = 1;
			else if (l[0] == '/' && (p = strstr(l, "> ")) && (!strcmp(p + 2, "salir\n") || !strncmp(p + 2, orden_exec, strlen(orden_exec))))
				quita = 1;
			if (!quita && envia_datos(0, (u8 *)l, nl) < 0)
				return -1;
			nl = 0;
		}
	}
	return 0;
}

static void a_hijo(const void *d, u32 n)
{
	const u8 *p = d;
	if (fd_ent < 0)
		return;
	while (n) {
		ssize_t k = write(fd_ent, p, n);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return;
		p += k;
		n -= k;
	}
}

static void cierra_ent(void)
{
	if (fd_ent >= 0 && !con_pty)
		close(fd_ent);
	if (!con_pty)
		fd_ent = -1;
}

/* sin terminal de verdad: SSHD hace de terminal (lo que teclea el otro) */
static int teclea(const u8 *d, u32 n)
{
	u32 i;
	for (i = 0; i < n; i++) {
		u8 c = d[i];
		if (c == 3) {			/* Ctrl+C */
			if (pid_hijo > 0)
				kill(-pid_hijo, SIGINT);
			n_linea = 0;
			if (envia_datos(0, (const u8 *)"^C\r\n", 4) < 0)
				return -1;
		} else if (c == 4) {		/* Ctrl+D */
			if (!n_linea)
				cierra_ent();
		} else if (c == 127 || c == 8) {
			if (n_linea) {
				do
					n_linea--;
				while (n_linea && ((u8)linea[n_linea] & 0xC0) == 0x80);
				if (envia_datos(0, (const u8 *)"\b \b", 3) < 0)
					return -1;
			}
		} else if (c == 21) {		/* Ctrl+U */
			while (n_linea) {
				do
					n_linea--;
				while (n_linea && ((u8)linea[n_linea] & 0xC0) == 0x80);
				if (envia_datos(0, (const u8 *)"\b \b", 3) < 0)
					return -1;
			}
		} else if (c == '\r' || c == '\n') {
			if (c == '\n' && i > 0 && d[i - 1] == '\r')
				continue;
			linea[n_linea++] = '\n';
			if (envia_datos(0, (const u8 *)"\r\n", 2) < 0)
				return -1;
			a_hijo(linea, n_linea);
			/* (ORDENES, sin terminal, repite la línea: no se manda otra vez) */
			memcpy(eco_pend, linea, n_linea);
			n_eco = n_linea;
			n_linea = 0;
		} else if (c == 27) {
			/* (las secuencias de las flechas: sin edición de la línea, fuera) */
			while (i + 1 < n && !((d[i + 1] >= 'A' && d[i + 1] <= 'Z') || (d[i + 1] >= 'a' && d[i + 1] <= 'z') || d[i + 1] == '~'))
				i++;
			if (i + 1 < n)
				i++;
		} else if (c >= 32 || c == 9) {
			if (n_linea < (int)sizeof linea - 2) {
				linea[n_linea++] = c;
				if (envia_datos(0, &c, 1) < 0)
					return -1;
			}
		}
	}
	return 0;
}

static const char *shell_de(void)
{
	const char *s = getenv("HISPA_SSHD_SHELL");
	return s && *s ? s : "/ORDENES";
}

/* «palabras» de la orden (con comillas): cuántas */
static int parte(char *t, char **a, int max)
{
	int n = 0;
	while (*t && n < max - 1) {
		char q = 0, *d;
		while (*t == ' ' || *t == '\t')
			t++;
		if (!*t)
			break;
		a[n++] = d = t;
		while (*t && (q || (*t != ' ' && *t != '\t'))) {
			if (!q && (*t == '"' || *t == '\'')) {
				q = *t++;
				continue;
			}
			if (q && *t == q) {
				q = 0;
				t++;
				continue;
			}
			*d++ = *t++;
		}
		if (*t)
			t++;
		*d = 0;
	}
	a[n] = 0;
	return n;
}

/* el programa de la unidad que se llama así (o la ruta): 1 si lo hay */
static int programa(const char *p, char *r, int cabe)
{
	struct stat s;
	int i;
	if (strchr(p, '/')) {
		snprintf(r, cabe, "%s", p);
		return stat(r, &s) == 0 && S_ISREG(s.st_mode);
	}
	snprintf(r, cabe, "/%s", p);
	if (stat(r, &s) == 0 && S_ISREG(s.st_mode))
		return 1;
	for (i = 1; r[i]; i++)
		if (r[i] >= 'a' && r[i] <= 'z')
			r[i] -= 32;
	return stat(r, &s) == 0 && S_ISREG(s.st_mode);
}

static int lanza(int es_exec)
{
	int ent[2] = { -1, -1 }, sal[2] = { -1, -1 }, err[2] = { -1, -1 }, maestra = -1;
	char casa[300], *esclava = 0, ruta[300], *args[64], copia_orden[4096];
	int directo = 0;

	casa_de(casa, sizeof casa);
	con_pty = 0;
	if (quiere_pty && !getenv("HISPA_SSHD_SIN_PTY")) {
		maestra = posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC);
		if (maestra >= 0 && (grantpt(maestra) || unlockpt(maestra) || !(esclava = ptsname(maestra)))) {
			close(maestra);
			maestra = -1;
		}
		if (maestra >= 0) {
			con_pty = 1;
			ioctl(maestra, TIOCSWINSZ, &tam);
		}
	}
	filtra_ordenes = 0;
	if (es_exec && !getenv("HISPA_SSHD_SHELL")) {
		h_copia(copia_orden, orden_exec, sizeof copia_orden);
		if (parte(copia_orden, args, 64) > 0 && programa(args[0], ruta, sizeof ruta))
			directo = 1;
		else
			filtra_ordenes = 1;
	}
	if (!con_pty) {
		if (pipe2(ent, O_CLOEXEC) || pipe2(sal, O_CLOEXEC) || (es_exec && pipe2(err, O_CLOEXEC)))
			return -1;
	}
	pid_hijo = fork();
	if (pid_hijo < 0)
		return -1;
	if (pid_hijo == 0) {
		char e[12][400];
		char *env[14], *argv_sh[4];
		int k = 0, i;
		signal(SIGPIPE, SIG_DFL);
		signal(SIGCHLD, SIG_DFL);
		setsid();
		if (con_pty) {
			int s = open(esclava, O_RDWR);
			if (s < 0)
				_exit(126);
			ioctl(s, TIOCSCTTY, 0);
			dup2(s, 0), dup2(s, 1), dup2(s, 2);
			if (s > 2)
				close(s);
		} else {
			dup2(ent[0], 0);
			dup2(sal[1], 1);
			dup2(es_exec ? err[1] : sal[1], 2);
		}
		if (quien >= 0) {
			gid_t g[2];
			int ng = 0;
			g[ng++] = U[quien].uid;
			if (U[quien].admin)
				g[ng++] = CU_GRUPO_ADMIN;
			if (setgroups(ng, g) || setresgid(U[quien].uid, U[quien].uid, U[quien].uid) ||
			    setresuid(U[quien].uid, U[quien].uid, U[quien].uid) || getuid() != U[quien].uid || geteuid() != U[quien].uid) {
				fprintf(stderr, "sshd: no se puede pasar a ser %s\n", U[quien].nombre);
				_exit(126);
			}
		}
		if (chdir(casa))
			chdir("/");
		snprintf(e[k], 400, "HOME=%s", casa), env[k] = e[k], k++;
		snprintf(e[k], 400, "USER=%s", quien >= 0 ? U[quien].nombre : "root"), env[k] = e[k], k++;
		snprintf(e[k], 400, "LOGNAME=%s", quien >= 0 ? U[quien].nombre : "root"), env[k] = e[k], k++;
		snprintf(e[k], 400, "PATH=/:/bin:/usr/bin"), env[k] = e[k], k++;
		snprintf(e[k], 400, "TERM=%s", term), env[k] = e[k], k++;
		snprintf(e[k], 400, "HISPA_SIN_ENTRADA=1"), env[k] = e[k], k++;
		snprintf(e[k], 400, "SSH_CONNECTION=%s 0 0 %u", ip_otro, puerto), env[k] = e[k], k++;
		snprintf(e[k], 400, "LANG=es_ES.UTF-8"), env[k] = e[k], k++;
		/* [servidor] la zona horaria y la edición, como las tiene SSHD */
		if (getenv("TZ"))
			snprintf(e[k], 400, "TZ=%s", getenv("TZ")), env[k] = e[k], k++;
		if (getenv("HISPA_EDICION"))
			snprintf(e[k], 400, "HISPA_EDICION=%s", getenv("HISPA_EDICION")), env[k] = e[k], k++;
		env[k] = 0;
		for (i = 3; i < 1024; i++)
			close(i);
		if (directo) {
			execve(ruta, args, env);
			fprintf(stderr, "%s: no se puede ejecutar (%s)\n", args[0], strerror(errno));
			_exit(126);
		}
		argv_sh[0] = (char *)shell_de();
		argv_sh[1] = 0;
		if (es_exec && getenv("HISPA_SSHD_SHELL")) {
			argv_sh[1] = "-c";
			argv_sh[2] = orden_exec;
			argv_sh[3] = 0;
		}
		execve(argv_sh[0], argv_sh, env);
		fprintf(stderr, "%s: no se puede ejecutar (%s)\n", argv_sh[0], strerror(errno));
		_exit(127);
	}
	if (con_pty) {
		fd_ent = fd_sal = maestra;
		fd_err = -1;
		hacer_de_terminal = 0;
	} else {
		close(ent[0]), close(sal[1]);
		fd_ent = ent[1];
		fd_sal = sal[0];
		if (es_exec)
			close(err[1]), fd_err = err[0];
		hacer_de_terminal = !es_exec && quiere_pty;
		if (filtra_ordenes) {
			/* la orden del intérprete, por su entrada, y fin */
			a_hijo(orden_exec, strlen(orden_exec));
			a_hijo("\n", 1);
			cierra_ent();
		}
	}
	h_apunta("%s (%s): %s%s%s", nombre_quien, ip_otro, es_exec ? "la orden «" : "el intérprete", es_exec ? orden_exec : "",
		 es_exec ? "»" : (con_pty ? ", en una terminal" : ", por tuberías (sin terminales virtuales)"));
	return 0;
}

static int termina(void)
{
	struct sbuf b;
	if (codigo_hijo >= 0) {
		sb_inicia(&b, m, sizeof m);
		sb_u8(&b, SSH_CHANNEL_REQUEST);
		sb_u32(&b, suyo);
		if (WIFSIGNALED(codigo_hijo)) {
			const char *s = WTERMSIG(codigo_hijo) == SIGINT ? "INT" : WTERMSIG(codigo_hijo) == SIGKILL ? "KILL" :
					WTERMSIG(codigo_hijo) == SIGHUP ? "HUP" : WTERMSIG(codigo_hijo) == SIGSEGV ? "SEGV" : "TERM";
			sb_texto(&b, "exit-signal");
			sb_u8(&b, 0);
			sb_texto(&b, s);
			sb_u8(&b, 0);
			sb_texto(&b, "");
			sb_texto(&b, "");
		} else {
			sb_texto(&b, "exit-status");
			sb_u8(&b, 0);
			sb_u32(&b, WEXITSTATUS(codigo_hijo));
		}
		ssh_envia(&S, m, b.n);
	}
	envia_canal(SSH_CHANNEL_EOF);
	return envia_canal(SSH_CHANNEL_CLOSE);
}

static int sesion(void)
{
	static u8 d[MAX_TROZO];
	struct sbuf b;
	int fd = h_descriptor(S.sock), cerrando = 0;

	for (;;) {
		struct pollfd p[3];
		const u8 *pl;
		u32 n;
		int r, np = 1;

		for (;;) {
			struct slee l;
			r = ssh_lee(&S, &pl, &n, 0);
			if (r < 0)
				return -1;
			if (r == 0)
				break;
			sl_inicia(&l, pl + 1, n - 1);
			switch (*pl) {
			case SSH_CHANNEL_OPEN: {
				const u8 *tipo;
				u32 nt, su;
				tipo = sl_cad(&l, &nt);
				su = sl_u32(&l);
				if (!abierto && sl_cad_es(tipo, nt, "session")) {
					abierto = 1;
					suyo = su;
					ventana_suya = sl_u32(&l);
					max_suyo = sl_u32(&l);
					if (!max_suyo || max_suyo > MAX_TROZO)
						max_suyo = MAX_TROZO;
					sb_inicia(&b, m, sizeof m);
					sb_u8(&b, SSH_CHANNEL_OPEN_CONFIRMATION);
					sb_u32(&b, suyo);
					sb_u32(&b, 0);
					sb_u32(&b, VENTANA);
					sb_u32(&b, MAX_TROZO);
				} else {
					sb_inicia(&b, m, sizeof m);
					sb_u8(&b, SSH_CHANNEL_OPEN_FAILURE);
					sb_u32(&b, su);
					sb_u32(&b, 1);
					sb_texto(&b, abierto ? "una sesión por conexión" : "solo «session» (sin túneles)");
					sb_texto(&b, "");
				}
				if (ssh_envia(&S, m, b.n) < 0)
					return -1;
				break;
			}
			case SSH_CHANNEL_REQUEST: {
				const u8 *q;
				u32 nq;
				int quiere, bien = 0;
				sl_u32(&l);
				q = sl_cad(&l, &nq);
				quiere = sl_u8(&l);
				if (sl_cad_es(q, nq, "pty-req") && pid_hijo < 0) {
					sl_texto(&l, term, sizeof term);
					tam.ws_col = sl_u32(&l);
					tam.ws_row = sl_u32(&l);
					if (!tam.ws_col || tam.ws_col > 1000)
						tam.ws_col = 80;
					if (!tam.ws_row || tam.ws_row > 1000)
						tam.ws_row = 25;
					quiere_pty = bien = 1;
				} else if (sl_cad_es(q, nq, "window-change")) {
					tam.ws_col = sl_u32(&l);
					tam.ws_row = sl_u32(&l);
					if (con_pty && fd_sal >= 0)
						ioctl(fd_sal, TIOCSWINSZ, &tam);
					quiere = 0;
				} else if ((sl_cad_es(q, nq, "shell") || sl_cad_es(q, nq, "exec")) && pid_hijo < 0 && abierto) {
					int es_exec = sl_cad_es(q, nq, "exec");
					if (es_exec) {
						const u8 *o;
						u32 no;
						o = sl_cad(&l, &no);
						if (l.mal || no >= sizeof orden_exec)
							goto no_vale;
						memcpy(orden_exec, o, no);
						orden_exec[no] = 0;
					}
					if (quiere && envia_canal(SSH_CHANNEL_SUCCESS) < 0)
						return -1;
					quiere = 0;
					if (lanza(es_exec) < 0) {
						static const char t[] = "SSHD: no se ha podido arrancar\r\n";
						envia_datos(1, (const u8 *)t, sizeof t - 1);
						codigo_hijo = 127 << 8;
						return termina();
					}
					bien = 1;
				} else if (sl_cad_es(q, nq, "signal") && pid_hijo > 0) {
					char s[16];
					sl_texto(&l, s, sizeof s);
					kill(-pid_hijo, !strcmp(s, "KILL") ? SIGKILL : !strcmp(s, "TERM") ? SIGTERM : !strcmp(s, "HUP") ? SIGHUP : SIGINT);
					bien = 1;
				}
			no_vale:
				if (quiere && envia_canal(bien ? SSH_CHANNEL_SUCCESS : SSH_CHANNEL_FAILURE) < 0)
					return -1;
				break;
			}
			case SSH_CHANNEL_DATA: {
				const u8 *dd;
				u32 nd;
				sl_u32(&l);
				dd = sl_cad(&l, &nd);
				if (l.mal)
					break;
				if (hacer_de_terminal) {
					if (teclea(dd, nd) < 0)
						return -1;
				} else if (!filtra_ordenes)
					a_hijo(dd, nd);
				consumido += nd;
				if (consumido >= VENTANA / 2) {
					sb_inicia(&b, m, sizeof m);
					sb_u8(&b, SSH_CHANNEL_WINDOW_ADJUST);
					sb_u32(&b, suyo);
					sb_u32(&b, consumido);
					consumido = 0;
					if (ssh_envia(&S, m, b.n) < 0)
						return -1;
				}
				break;
			}
			case SSH_CHANNEL_WINDOW_ADJUST:
				atiende_ventana(pl, n);
				break;
			case SSH_CHANNEL_EOF:
				if (con_pty)
					a_hijo("\x04", 1);
				else
					cierra_ent();
				break;
			case SSH_CHANNEL_CLOSE:
				if (pid_hijo > 0)
					kill(-pid_hijo, SIGHUP);
				if (!cerrando)
					envia_canal(SSH_CHANNEL_CLOSE);
				return 0;
			case SSH_GLOBAL_REQUEST: {
				u32 nq;
				sl_cad(&l, &nq);
				if (sl_u8(&l)) {
					m[0] = SSH_REQUEST_FAILURE;
					if (ssh_envia(&S, m, 1) < 0)
						return -1;
				}
				break;
			}
			}
		}
		/* el hijo: lo que dice y si ha acabado */
		if (pid_hijo > 0 && codigo_hijo < 0 && fd_sal < 0 && fd_err < 0) {
			if (waitpid(pid_hijo, &codigo_hijo, 0) == pid_hijo) {
				cerrando = 1;
				termina();
			}
		}
		p[0].fd = fd, p[0].events = POLLIN;
		if (fd_sal >= 0)
			p[np].fd = fd_sal, p[np++].events = POLLIN;
		if (fd_err >= 0)
			p[np].fd = fd_err, p[np++].events = POLLIN;
		if (poll(p, np, cerrando ? 200 : 1000) < 0 && errno != EINTR)
			return -1;
		if (cerrando && !(p[0].revents & POLLIN))
			return 0;
		for (r = 1; r < np; r++) {
			if (p[r].revents & (POLLIN | POLLHUP | POLLERR)) {
				ssize_t k = read(p[r].fd, d, sizeof d);
				int ext = p[r].fd == fd_err;
				if (k > 0) {
					if (filtra_ordenes && !ext ? filtra(d, k) < 0 : al_otro(ext, d, k) < 0)
						return -1;
				} else if (k == 0 || (errno != EINTR && errno != EAGAIN)) {
					/* (con pty, EIO cuando el hijo acaba) */
					if (ext) {
						close(fd_err);
						fd_err = -1;
					} else {
						if (con_pty)
							close(fd_sal), fd_ent = -1;
						else
							close(fd_sal);
						fd_sal = -1;
						if (filtra_ordenes)
							filtra((const u8 *)"\n", 0);
					}
				}
			}
		}
	}
}

/* ---- una conexión ---- */
static int conexion(u32 s, u32 ip)
{
	int r;
	h_ip_a_texto(ip, ip_otro);
	ssh_prepara(&S, 1, s);
	if (ssh_empieza(&S) < 0) {
		h_apunta("%s: %s", ip_otro, S.error);
		h_cerrar_red(s);
		return 1;
	}
	n_usuarios = cu_lee(U, CU_MAX);
	if (n_usuarios < 0)
		n_usuarios = -1;
	if (autentica() < 0) {
		if (S.error[0])
			h_apunta("%s: %s", ip_otro, S.error);
		h_cerrar_red(s);
		return 2;	/* [servidor] (no ha sabido entrar: cuenta para los vetos) */
	}
	r = sesion();
	if (pid_hijo > 0 && codigo_hijo < 0) {
		kill(-pid_hijo, SIGHUP);
		waitpid(pid_hijo, &codigo_hijo, 0);
	}
	h_apunta("sale %s (%s)%s%s", nombre_quien, ip_otro, r < 0 ? ": " : "", r < 0 ? S.error : "");
	h_cerrar_red(s);
	cu_borra(U, sizeof U);
	return 0;
}

/* ---- el servicio ---- */
static struct { u32 ip; u32 veces; u32 desde; } vistas[64];

static u32 por_minuto = 10;	/* [servidor] --por-minuto N / sshd_por_minuto=N */

static int demasiadas(u32 ip)
{
	u32 ahora = h_tics(), i, viejo = 0;
	for (i = 0; i < 64; i++)
		if (vistas[i].ip == ip) {
			if (ahora - vistas[i].desde > 60 * h_hz)
				vistas[i].desde = ahora, vistas[i].veces = 0;
			return ++vistas[i].veces > por_minuto;
		}
	for (i = 1; i < 64; i++)
		if (vistas[i].desde < vistas[viejo].desde)
			viejo = i;
	vistas[viejo].ip = ip, vistas[viejo].veces = 1, vistas[viejo].desde = ahora;
	return 0;
}

static int servicio(int una)
{
	u32 l = h_escuchar(puerto), s, ip, pu;
	int hijos = 0;
	char h[64];
	static struct { pid_t pid; u32 ip; } de_quien[MAX_A_LA_VEZ * 4];

	if (ES_ERROR(l)) {
		h_apunta("no se puede escuchar en el puerto %u (¿ya hay otro?)", puerto);
		return 1;
	}
	huella(h);
	h_apunta("escuchando en el puerto %u; la llave del equipo: ssh-ed25519 %s%s", puerto, h, con_contrasena && !una ? "" : "");
	signal(SIGPIPE, SIG_IGN);
	/* [servidor] SIGTERM (el gestor, SEGURIDAD) lo para (h_inicia lo dejaba
	 * en una marca que aquí nadie miraba: no se paraba nunca) */
	signal(SIGTERM, SIG_DFL);
	signal(SIGINT, SIG_DFL);
	if (!una && veta_n)
		h_apunta("vetos: %d intentos fallidos en %d s desde la misma IP la vetan %d s (y el doble si vuelve)", veta_n, veta_s, veta_s);
	for (;;) {
		int st;
		pid_t q;
		while (hijos > 0 && (q = waitpid(-1, &st, WNOHANG)) > 0) {
			unsigned k;
			hijos--;
			for (k = 0; k < sizeof de_quien / sizeof *de_quien; k++)
				if (de_quien[k].pid == q) {
					if (WIFEXITED(st) && WEXITSTATUS(st) == 2)
						fallo_de(de_quien[k].ip);
					de_quien[k].pid = 0;
					break;
				}
		}
		s = h_aceptar(l, 100, &ip, &pu);
		if (s == TIEMPO)
			continue;
		if (ES_ERROR(s))
			continue;
		if (una) {
			h_cerrar_red(l);
			return conexion(s, ip);
		}
		if (demasiadas(ip) || hijos >= MAX_A_LA_VEZ) {
			char t[16];
			h_ip_a_texto(ip, t);
			if (hijos >= MAX_A_LA_VEZ)
				h_apunta("%s: ya hay 4 a la vez: no se atiende", t);
			else
				h_apunta("%s: más de %u conexiones en un minuto: no se atiende", t, por_minuto);
			h_cerrar_red(s);
			continue;
		}
		{
			pid_t p = fork();
			if (p == 0) {
				h_cerrar_red(l);
				_exit(conexion(s, ip));
			}
			if (p > 0) {
				unsigned k;
				hijos++;
				for (k = 0; k < sizeof de_quien / sizeof *de_quien; k++)
					if (!de_quien[k].pid) {
						de_quien[k].pid = p;
						de_quien[k].ip = ip;
						break;
					}
			}
			h_cerrar_red(s);
		}
	}
}

static void ayuda(void)
{
	printf("SSHD, el servidor de SSH de Hispa-64.\n"
	       "  SSHD                 cómo está (encendido o no, el puerto, la huella)\n"
	       "  SSHD --servicio      el servicio (lo arranca Ajustes › Seguridad al encenderlo)\n"
	       "  SSHD --una           atiende una conexión y acaba\n"
	       "  --puerto N           otro puerto (si no, «sshd_puerto=» de los ajustes, o 22)\n"
	       "  --llaves ARCHIVO     (sin cuentas) las llaves que entran, de ese archivo\n"
	       "  --veta N/S           N conexiones sin entrar en S s vetan la IP S s (5/600; «no»: sin vetos)\n"
	       "  --por-minuto N       más de N conexiones en un minuto desde una IP no se atienden (10)\n"
	       "Se entra con la contraseña de su cuenta o con una llave de su ~/.ssh/authorized_keys.\n");
}

int main(int argc, char **argv)
{
	int i, modo = 0;
	u32 p_arg = 0;
	const char *c, *veta_arg = 0;

	h_inicia("sshd");
	setvbuf(stderr, 0, _IOLBF, 0);
	c = getenv("HISPA_CASA");
	if (c && *c)
		h_copia(casa_raiz, c, sizeof casa_raiz);
	c = getenv("HISPA_SEGURIDAD");
	snprintf(ruta_seg, sizeof ruta_seg, "%s", c && *c ? c : "/casa/.hispa/seguridad.txt");
	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--servicio"))
			modo = 1;
		else if (!strcmp(argv[i], "--una"))
			modo = 2;
		else if (!strcmp(argv[i], "--puerto") && i + 1 < argc)
			p_arg = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--llaves") && i + 1 < argc)
			h_copia(llaves_arg, argv[++i], sizeof llaves_arg);
		else if (!strcmp(argv[i], "--veta") && i + 1 < argc)
			veta_arg = argv[++i];
		else if (!strcmp(argv[i], "--por-minuto") && i + 1 < argc && atoi(argv[i + 1]) > 0 && atoi(argv[i + 1]) <= 10000)
			por_minuto = atoi(argv[++i]);
		else {
			ayuda();
			return !strcmp(argv[i], "--ayuda") ? 0 : 2;
		}
	}
	lee_ajustes();
	{
		char v[32];
		if (lee_ajuste("sshd_veta", v, sizeof v))
			lee_veta(v);
	}
	if (veta_arg)
		lee_veta(veta_arg);
	if (p_arg)
		puerto = p_arg;
	if (!modo) {
		char h[64];
		printf("SSHD: %s; puerto %u; %s.\n", encendido() ? "encendido" : "apagado (se enciende en Ajustes › Seguridad)", puerto,
		       con_contrasena ? "se entra con contraseña o con llave" : "se entra solo con llave");
		if (geteuid() == 0 && llave_equipo(0) == 0) {
			huella(h);
			printf("La llave del equipo: ssh-ed25519 %s\n", h);
		}
		return 0;
	}
	if (geteuid() != 0) {
		fprintf(stderr, "sshd: tiene que correr como administrador (uid 0): «ADMIN SSHD ...»\n");
		return 1;
	}
	if (modo == 1 && !encendido()) {
		h_apunta("apagado (en %s no dice «sshd=si»): no se arranca", ruta_seg);
		return 0;
	}
	if (llave_equipo(1))
		return 1;
	return servicio(modo == 2);
}
