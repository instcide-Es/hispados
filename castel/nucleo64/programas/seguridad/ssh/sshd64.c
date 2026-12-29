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
 *   intérprete ORDENES («shell»), el subsistema «sftp» (SFTPD) o la orden («exec»: un programa de la unidad o
 *   una orden del intérprete). Con /dev/ptmx (las terminales virtuales, que
 *   trae otra rama), en una terminal de verdad; sin ella, por tuberías: SSHD
 *   hace de terminal (el eco, Retroceso, Ctrl+C al grupo, Ctrl+D, los saltos
 *   de línea).
 * - El registro, por la salida de errores: «sshd: entra ana (uid 1000) desde
 *   10.0.2.2 con su llave»...
 * - [servidor] Los vetos (como fail2ban): las conexiones que acaban sin entrar
 *   por no saber entrar (llave o contraseña que no valen, o el tiempo) se
 *   cuentan por IP; con 5 en 10 minutos, la IP se veta en el cortafuegos del
 *   núcleo (/dev/cortafuegos, «veta=IP:S:PUERTO/tcp»: solo el puerto de
 *   SSH; el ping y lo demás siguen) 10 minutos, y cada vez que vuelve
 *   a pasar, el doble (hasta 24 h). [H-1] Las que se cierran sin haber pedido
 *   entrar (un sondeo del puerto, «ssh-keyscan», el cliente que no se fía de
 *   la llave del equipo) cuentan una cuarta parte: hacen falta 20. El veto se
 *   dice también por la consola del equipo. «--veta N/S» (N fallos, S segundos;
 *   «--veta no», sin vetos) o «sshd_veta=N/S» en los ajustes. Y el tope de
 *   conexiones por minuto desde una IP (10): «--por-minuto N». En IPv6, con
 *   3 direcciones vetadas del mismo /64 en la ventana, el /64 entero
 *   («veta=[PREFIJO::]/64:S»).
 * - [servidor] En la edición servidor (HISPA_EDICION=servidor) lo arranca el
 *   gestor de servicios (el servicio «sshd») y está encendido si los ajustes
 *   no dicen «sshd=no».
 * - [servidor, fase 1] SEPARACIÓN DE PRIVILEGIOS (como OpenSSH): por cada
 *   conexión, un monitor (uid 0) y un hijo de la red que baja a «sshd» (uid
 *   110, sin grupos, PR_SET_NO_NEW_PRIVS; un uid de servicio: el núcleo no le
 *   deja escribir nada) y es el único que habla con la otra punta: el saludo,
 *   el intercambio de claves y la entrada. Lo que pide uid 0 se lo pregunta al
 *   monitor por un socketpair, con mensajes pequeños: firmar el resumen del
 *   intercambio con la llave del equipo (que el hijo no tiene), si una llave
 *   vale para un usuario y su firma (el monitor rehace lo firmado con SU
 *   identificador de la sesión, el primer resumen que firmó), y una
 *   contraseña (Argon2id: la base de las cuentas solo la lee uid 0). Al
 *   entrar, el hijo le pasa al monitor el estado del transporte (sin
 *   secretos del equipo) y acaba; el monitor abre la sesión en un proceso que
 *   ya es del usuario (setgroups, setresgid, setresuid), que para volver a
 *   intercambiar claves también le pide la firma. Sin ser uid 0 (las pruebas
 *   en el anfitrión), sin separar.
 * - [servidor, fase 1] IPv6: escucha en IPv6 y en IPv4 a la vez (un socket
 *   AF_INET6 sin IPV6_V6ONLY; si no hay IPv6, solo IPv4); los vetos y los
 *   topes por minuto, también por dirección IPv6.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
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
/* (auditoría 07/12/2026, ALTO) antes, 4 para todo el equipo, y una IP los
 * ocupaba sin mandar nada (60 s cada vez) sin que contara para los vetos:
 * nadie más entraba. Ahora 8 en total (cada entrada hace un Argon2id de
 * 64 MB: 8 son 512 MB como mucho), 2 por IP, y lo que se queda callado
 * cuenta para los vetos (monitor) */
#define MAX_A_LA_VEZ 8	/* sin haber entrado todavía */
#define MAX_POR_IP 2	/* sin haber entrado, de la misma IP (IPv6: del mismo /64) */
#define MAX_POR_IP_TODAS 16	/* con las sesiones ya dentro, de la misma IP (o /64) */
#define MAX_TOTAL 64	/* con las sesiones ya dentro */
/* (tras DeepSeek) los Argon2id de 64 MB, de uno en uno en todo el equipo
 * (un candado con flock): 8 a la vez eran 512 MB */

extern char **environ;

static struct ssh S;
static u8 m[SSH_CABE];
static int fd_dentro = -1;	/* (auditoría 07/12/2026) al padre: «ya ha entrado» */
/* [H-1] si la otra punta ha llegado a pedir entrar (un SSH_MSG_USERAUTH_REQUEST):
 * las conexiones que se cierran antes (un sondeo del puerto, «ssh-keyscan», un
 * cliente que no se fía de la llave del equipo porque ha cambiado) pesan menos
 * en los vetos que un intento fallido de verdad */
static int intento_entrar;
static void avisa_dentro(void);
/* (auditoría 07/12/2026, MEDIO) una contraseña de mentira, hecha una vez al
 * arrancar: con un usuario que no existe (o sin contraseña) se comprueba
 * contra ella, para que tarde lo mismo (antes no se hacía el Argon2id y se
 * sabía por el tiempo qué cuentas hay) */
static char phc_falso[200];
static int comprueba_en_fila(const char *clave, const char *hash);
static char casa_raiz[200] = "/casa", ruta_seg[300], ruta_llave[300], ip_otro[64], llaves_arg[300];

/* [fase 1] una dirección, IPv4 (como ::ffff:a.b.c.d) o IPv6 */
typedef struct { u8 a[16]; } dirip;

static int es_v4(const dirip *d)
{
	static const u8 pre[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF };
	return !memcmp(d->a, pre, 12);
}

static void dir_a_texto(const dirip *d, char *t, int cabe)
{
	if (es_v4(d))
		inet_ntop(AF_INET, d->a + 12, t, cabe);
	else
		inet_ntop(AF_INET6, d->a, t, cabe);
}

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
/* [H-1] n, los puntos en la ventana: un intento fallido de verdad, PESO_INTENTO;
 * una conexión cerrada sin pedir entrar, 1 (con «--veta 5/600», 5 intentos
 * vetan, o 20 sondeos, y no 4 sondeos y uno más, que dejaban un VPS recién
 * instalado mudo 10 minutos por mirar si ya contestaba) */
#define PESO_INTENTO 4
static struct { dirip ip; u32 n, intentos, sondeos, desde, nivel, ultimo; } malos[64];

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

/* la orden l (de k octetos) a /dev/cortafuegos; t, lo vetado (para decirlo).
 * (auditoría 07/12/2026) Las pruebas en el anfitrión (sin separar), con
 * HISPA_SSHD_CORTAFUEGOS=ARCHIVO, la apuntan ahí en vez de mandarla */
static void orden_cf(const char *l, int k, const char *t)
{
	const char *e = getenv("HISPA_SSHD_CORTAFUEGOS");
	int f;
	if (e && e[0] && getenv("HISPA_SSHD_SIN_SEPARAR"))
		f = open(e, O_WRONLY | O_CLOEXEC | O_APPEND | O_CREAT, 0600);
	else
		f = open("/dev/cortafuegos", O_WRONLY | O_CLOEXEC);
	if (f < 0 || write(f, l, k) != k)
		h_apunta("%s: no se puede vetar en el cortafuegos (%s)", t, strerror(errno));
	if (f >= 0)
		close(f);
}

static void veta(const dirip *ip, u32 s)
{
	char t[64], l[100];
	int k;
	dir_a_texto(ip, t, sizeof t);
	/* (auditoría 07/12/2026, ALTO) la IPv6, entre corchetes: es lo que
	 * entiende /dev/cortafuegos (cortaf64.cas, orden_veto); sin ellos, los
	 * segundos se leían como un grupo más de la dirección, la orden daba
	 * EINVAL y una IPv6 no se vetaba nunca */
	/* (Claude 1, 23/12/2026) solo el puerto de SSH (TCP): el ping, el Panel
	 * y las webs siguen contestando a esa IP («vetado», no «caído»; y los
	 * demás de detrás de la misma IP no se quedan sin nada) */
	k = snprintf(l, sizeof l, es_v4(ip) ? "veta=%s:%u:%u/tcp\n" : "veta=[%s]:%u:%u/tcp\n", t, s, puerto);
	orden_cf(l, k, t);
}

/* (auditoría 07/12/2026, M4) en IPv6, quien tiene una dirección tiene su /64
 * entero (2^64), y vetarlas una a una no le frena: con VETA64_N direcciones
 * distintas del mismo /64 vetadas en la ventana de los vetos (veta_s), el /64
 * entero, «veta=[PREFIJO::]/64:S» (cortaf64.cas), lo mismo de tiempo que el
 * de una IP (y el doble cada vez que vuelve, hasta 24 h). Las de enlace
 * (fe80::/10) no: son de todos los de la red (también del router) */
#define VETA64_N 3
#define VETA64_MAX_S 3600	/* (tras DeepSeek) un /64 puede ser de mucha gente: como mucho 1 h, sin doblar */
static struct { u8 p[8], ids[VETA64_N][8]; u32 usada, n, desde, nivel, ultimo; } red64[32];
/* (tras DeepSeek) los /64 por los que se llega a este equipo (getsockname de
 * cada conexión aceptada): nunca se vetan (serían su propia red, y la de su
 * router) */
static u8 mis64[8][8];
static u32 n_mis64;

static void apunta_mi64(int s)
{
	struct sockaddr_in6 a;
	socklen_t la = sizeof a;
	u32 k;
	if (getsockname(s, (struct sockaddr *)&a, &la) < 0 || a.sin6_family != AF_INET6)
		return;
	if (IN6_IS_ADDR_V4MAPPED(&a.sin6_addr))
		return;
	for (k = 0; k < n_mis64; k++)
		if (!memcmp(mis64[k], a.sin6_addr.s6_addr, 8))
			return;
	memcpy(mis64[n_mis64 % 8], a.sin6_addr.s6_addr, 8);
	if (n_mis64 < 8)
		n_mis64++;
}

static void cuenta_64(const dirip *ip)
{
	u32 ahora = h_tics(), i, viejo = 0, k, s;
	dirip p;
	char t[64], l[100];
	int n;
	if (es_v4(ip) || (ip->a[0] == 0xFE && (ip->a[1] & 0xC0) == 0x80))
		return;
	for (k = 0; k < 8 && !ip->a[k]; k++)
		;
	if (k == 8)
		return;	/* (::/64: ::1 y las de IPv4 de dentro) */
	for (k = 0; k < n_mis64; k++)
		if (!memcmp(mis64[k], ip->a, 8))
			return;	/* (la red de este equipo: nunca entera) */
	for (i = 0; i < 32; i++)
		if (red64[i].usada && !memcmp(red64[i].p, ip->a, 8))
			break;
	if (i == 32) {
		for (i = 0; i < 32 && red64[i].usada; i++)
			;
		if (i == 32) {
			for (i = 1; i < 32; i++)
				if (red64[i].ultimo < red64[viejo].ultimo)
					viejo = i;
			i = viejo;
		}
		memset(&red64[i], 0, sizeof red64[i]);
		red64[i].usada = 1;
		memcpy(red64[i].p, ip->a, 8);
	}
	if (red64[i].ultimo && ahora - red64[i].ultimo > 86400u * h_hz)
		red64[i].nivel = 0;
	red64[i].ultimo = ahora;
	if (!red64[i].n || ahora - red64[i].desde > (u32)veta_s * h_hz) {
		red64[i].n = 0;
		red64[i].desde = ahora;
	}
	for (k = 0; k < red64[i].n; k++)
		if (!memcmp(red64[i].ids[k], ip->a + 8, 8))
			return;	/* (la misma otra vez: no suma) */
	memcpy(red64[i].ids[red64[i].n++], ip->a + 8, 8);
	if (red64[i].n < VETA64_N)
		return;
	s = veta_s;
	if (s > VETA64_MAX_S)
		s = VETA64_MAX_S;	/* (tras DeepSeek: sin doblar y como mucho 1 h) */
	p = *ip;
	memset(p.a + 8, 0, 8);
	inet_ntop(AF_INET6, p.a, t, sizeof t);
	h_apunta("[%s]/64: %u direcciones distintas vetadas en %u s: el /64 entero, vetado %u s en el cortafuegos (la %u.ª vez)", t, red64[i].n, (u32)veta_s, s, red64[i].nivel + 1);
	n = snprintf(l, sizeof l, "veta=[%s]/64:%u:%u/tcp\n", t, s, puerto);
	orden_cf(l, n, t);
	red64[i].nivel++;
	red64[i].n = 0;
}

static void a_consola(const char *fmt, ...);

/* una conexión de ip acabada sin entrar (intento: había pedido entrar, o se le
 * acabó el tiempo; si no, un sondeo) */
static void fallo_de(const dirip *ip, int intento)
{
	u32 ahora = h_tics(), i, viejo = 0;
	char t[64];
	if (!veta_n)
		return;
	for (i = 0; i < 64; i++)
		if (!memcmp(&malos[i].ip, ip, sizeof *ip))
			break;
	if (i == 64) {
		for (i = 1; i < 64; i++)
			if (malos[i].ultimo < malos[viejo].ultimo)
				viejo = i;
		i = viejo;
		memset(&malos[i], 0, sizeof malos[i]);
		malos[i].ip = *ip;
	}
	/* (la reincidencia se olvida tras un día sin fallos) */
	if (malos[i].ultimo && ahora - malos[i].ultimo > 86400u * h_hz)
		malos[i].nivel = 0;
	malos[i].ultimo = ahora;
	if (!malos[i].n || ahora - malos[i].desde > (u32)veta_s * h_hz) {
		malos[i].n = malos[i].intentos = malos[i].sondeos = 0;
		malos[i].desde = ahora;
	}
	malos[i].n += intento ? PESO_INTENTO : 1;
	if (intento)
		malos[i].intentos++;
	else
		malos[i].sondeos++;
	if (malos[i].n >= (u32)veta_n * PESO_INTENTO) {
		u32 s = veta_s, k;
		char q[96];
		for (k = 0; k < malos[i].nivel && s < 86400; k++)
			s *= 2;
		if (s > 86400)
			s = 86400;
		dir_a_texto(ip, t, sizeof t);
		if (!malos[i].sondeos)
			snprintf(q, sizeof q, "%u intentos fallidos", malos[i].intentos);
		else if (!malos[i].intentos)
			snprintf(q, sizeof q, "%u conexiones cerradas sin pedir entrar", malos[i].sondeos);
		else
			snprintf(q, sizeof q, "%u intentos fallidos y %u conexiones cerradas sin pedir entrar", malos[i].intentos, malos[i].sondeos);
		h_apunta("%s: %s: vetada %u s en el cortafuegos (la %u.ª vez)", t, q, s, malos[i].nivel + 1);
		/* [H-1] y por la consola: quien mira la del VPS sabe por qué no
		 * le contesta el SSH (el veto es solo para el puerto de SSHD) */
		a_consola("SSHD: %s, vetada %u s en el cortafuegos (%s en %u s); no le contesta el SSH hasta entonces (el ping y lo demás, sí; SERVICIO registro sshd)", t, s, q, (ahora - malos[i].desde) / h_hz);
		veta(ip, s);
		malos[i].nivel++;
		malos[i].n = malos[i].intentos = malos[i].sondeos = 0;
		cuenta_64(ip);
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

/* ---- [fase 1] la separación de privilegios: lo que se habla con el monitor ----
 * Cada mensaje: el largo (u32, de la máquina), el tipo (u8) y lo suyo. */
#define UID_SSHD 110
#define MP_MAX (sizeof(struct ssh) + 256)
static int mon_fd = -1;			/* (el hijo de la red y la sesión) al monitor */

static int todo_escribe(int fd, const void *d, size_t n)
{
	const u8 *p = d;
	while (n) {
		ssize_t k = write(fd, p, n);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return -1;
		p += k, n -= k;
	}
	return 0;
}

/* lee n octetos, con un plazo (ms; <0 sin plazo) */
static int todo_lee(int fd, void *d, size_t n, int ms)
{
	u8 *p = d;
	while (n) {
		ssize_t k;
		if (ms >= 0) {
			struct pollfd q = { fd, POLLIN, 0 };
			int r = poll(&q, 1, ms);
			if (r < 0 && errno == EINTR)
				continue;
			if (r <= 0)
				return -1;
		}
		k = read(fd, p, n);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return -1;
		p += k, n -= k;
	}
	return 0;
}

static int mp_envia(int fd, u8 tipo, const void *d1, u32 n1, const void *d2, u32 n2)
{
	u8 c[5];
	u32 n = 1 + n1 + n2;
	memcpy(c, &n, 4);
	c[4] = tipo;
	if (todo_escribe(fd, c, 5) || (n1 && todo_escribe(fd, d1, n1)) || (n2 && todo_escribe(fd, d2, n2)))
		return -1;
	return 0;
}

/* un mensaje en d (cabe); su tipo y su largo (sin el tipo); -1 mal o cortado */
static int mp_lee(int fd, u8 *tipo, u8 *d, u32 cabe, u32 *n, int ms)
{
	u32 l;
	if (todo_lee(fd, &l, 4, ms) || l < 1 || l - 1 > cabe || todo_lee(fd, tipo, 1, 5000))
		return -1;
	*n = l - 1;
	if (*n && todo_lee(fd, d, *n, 5000))
		return -1;
	return 0;
}

/* (el hijo y la sesión) una pregunta al monitor y su respuesta de un octeto */
static int pregunta(u8 tipo, const void *d1, u32 n1, const void *d2, u32 n2, u8 *resp, u32 cabe, u32 *nr)
{
	u8 t;
	if (mp_envia(mon_fd, tipo, d1, n1, d2, n2) || mp_lee(mon_fd, &t, resp, cabe, nr, -1) || t != tipo + 32)
		return -1;
	return 0;
}

/* (ssh.c) la firma del resumen del intercambio: la hace el monitor */
static int firma_por_monitor(struct ssh *s, const u8 h[32], u8 firma[64])
{
	u32 nr;
	(void)s;
	if (pregunta('F', h, 32, 0, 0, firma, 64, &nr) || nr != 64)
		return -1;
	return 0;
}

static int llave_ok(const char *usuario, const u8 *blob, u32 nb)
{
	u8 r[4];
	u32 nr;
	if (mon_fd < 0)
		return llave_vale(usuario, blob, nb);
	if (nb != 51 || pregunta('P', usuario, strlen(usuario) + 1, blob, nb, r, sizeof r, &nr) || nr != 1)
		return 0;
	return r[0] == 1;
}

static int firma_ok(const char *usuario, const u8 *alg, u32 na, const u8 *blob, u32 nb, const u8 *fs)
{
	u8 r[4], x[51 + 64];
	u32 nr;
	if (mon_fd < 0) {
		static u8 f[1024];
		u32 nlf = ssh_lo_firmado(&S, f, sizeof f, usuario, alg, na, blob, nb);
		return nlf && !crypto_ed25519_check(fs, blob + 19, f, nlf);
	}
	if (nb != 51)
		return 0;
	memcpy(x, blob, 51);
	memcpy(x + 51, fs, 64);
	if (pregunta('K', usuario, strlen(usuario) + 1, x, sizeof x, r, sizeof r, &nr) || nr != 1)
		return 0;
	return r[0] == 1;
}

/* 1 vale; 0 no; 2 no, y fuera (demasiadas) */
static int clave_ok(const char *usuario, const u8 *c, u32 nc, int *k_)
{
	u8 r[4];
	u32 nr;
	int k, bien = 0;
	char clave[256];
	*k_ = -1;
	if (mon_fd >= 0) {
		if (nc >= 256 || pregunta('C', usuario, strlen(usuario) + 1, c, nc, r, sizeof r, &nr) || nr != 1)
			return 2;
		return r[0];
	}
	k = cu_busca(U, n_usuarios, usuario);
	if (nc < sizeof clave) {
		memcpy(clave, c, nc);
		clave[nc] = 0;
		if (k >= 0 && U[k].clave[0])
			bien = comprueba_en_fila(clave, U[k].clave) == 1;
		else if (phc_falso[0])
			comprueba_en_fila(clave, phc_falso);	/* (lo mismo de tiempo) */
		cu_borra(clave, sizeof clave);
	}
	*k_ = k;
	return bien;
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
		if (!intento_entrar) {
			/* [H-1] (con el monitor, se lo dice: él es quien lo cuenta) */
			intento_entrar = 1;
			if (mon_fd >= 0 && mp_envia(mon_fd, 'U', 0, 0, 0, 0))
				return -1;
		}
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
			if (l.mal || !sl_cad_es(alg, na, "ssh-ed25519") || nb != 51 || !llave_ok(usuario, blob, nb)) {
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
				struct slee fl;
				const u8 *fa, *fs;
				u32 nfa, nfs;
				sl_inicia(&fl, firma, nf);
				fa = sl_cad(&fl, &nfa);
				fs = sl_cad(&fl, &nfs);
				if (!l.mal && !fl.mal && sl_cad_es(fa, nfa, "ssh-ed25519") && nfs == 64 && firma_ok(usuario, alg, na, blob, nb, fs)) {
					h_copia(nombre_quien, usuario, sizeof nombre_quien);
					if (mon_fd < 0) {
						quien = n_usuarios >= 0 ? cu_busca(U, n_usuarios, usuario) : -1;
						h_apunta("entra %s (uid %u) desde %s con su llave", usuario, quien >= 0 ? U[quien].uid : 0, ip_otro);
					}
					goto dentro;
				}
			}
			if (mon_fd < 0)
				h_apunta("%s: firma que no vale (%s)", ip_otro, usuario);
			envia_fallo();
			if (++fallos >= 6)
				goto fuera;
			continue;
		}
		if (sl_cad_es(met, nm, "password") && n_usuarios >= 0 && con_contrasena) {
			const u8 *c;
			u32 nc;
			int k, bien;
			sl_u8(&l);
			c = sl_cad(&l, &nc);
			bien = l.mal ? 0 : clave_ok(usuario, c, nc, &k);
			if (bien == 1) {
				h_copia(nombre_quien, usuario, sizeof nombre_quien);
				if (mon_fd < 0) {
					quien = k;
					h_apunta("entra %s (uid %u) desde %s con su contraseña", usuario, U[k].uid, ip_otro);
				}
				goto dentro;
			}
			malas++;
			if (mon_fd < 0) {
				/* (con el monitor, la espera y el registro son suyos) */
				h_apunta("%s: contraseña que no vale para «%s» (%d.ª)", ip_otro, usuario, malas);
				h_dormir(2 * malas * h_hz);
			}
			envia_fallo();
			if (bien == 2 || malas >= 3 || ++fallos >= 6)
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

/* [vps] lo instalado de la edición servidor (con /sistema y PANEL), sin
 * ninguna cuenta y con la primera entrada guiada por hacer (la imagen ya
 * instalada de un VPS, con la llave que se dejó en /casa/.ssh/authorized_keys
 * desde el sistema de rescate; docs/64/SERVIDOR.md, apartado 20): no hay
 * intérprete de uid 0, como en la consola; la sesión es ENTRAR, que crea la
 * primera cuenta y sigue con la primera entrada guiada. Las órdenes sueltas
 * («exec») y sftp, no: lanza() da -2. (Lo mismo que mira ENTRAR, toca_primera;
 * sin /sistema, la casa de un solo usuario de siempre: uid 0 con la llave) */
static int instalado_servidor(void)
{
	struct stat s;
	return servidor() && !llaves_arg[0] && stat("/sistema", &s) == 0;
}

static int sin_cuentas_servidor(void)
{
	struct stat s;
	return servidor() && n_usuarios < 0 && !llaves_arg[0] && !getenv("HISPA_SSHD_SHELL") && stat("/sistema", &s) == 0 &&
	       stat("/PANEL", &s) == 0 && stat("/casa/.hispa/primera-entrada.txt", &s) != 0;
}

static const char aun_sin_cuenta[] = "SSHD: aún no hay ninguna cuenta. Entre sin orden (ssh -t) para crear la del administrador.\r\n";

static int lanza(int es_exec)
{
	int ent[2] = { -1, -1 }, sal[2] = { -1, -1 }, err[2] = { -1, -1 }, maestra = -1;
	char casa[300], *esclava = 0, ruta[300], *args[64], copia_orden[4096];
	int directo = 0;

	casa_de(casa, sizeof casa);
	if (sin_cuentas_servidor() && es_exec) {
		h_apunta("%s: sin cuentas: solo la primera (ENTRAR), sin órdenes sueltas ni sftp", ip_otro);
		return -2;
	}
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
		char e[14][400];
		char *env[16], *argv_sh[4];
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
		if (quien >= 0 && geteuid() == 0) {	/* ([fase 1] con el monitor, la sesión ya es del usuario) */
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
		/* [H-3] ENTRAR por SSH (la primera cuenta): al acabar, se cierra la
		 * sesión; nunca el «Usuario/Contraseña» de la consola por SSH */
		if (sin_cuentas_servidor())
			snprintf(e[k], 400, "HISPA_ENTRAR_SSH=1"), env[k] = e[k], k++;
		env[k] = 0;
		for (i = 3; i < 1024; i++)
			close(i);
		if (directo) {
			execve(ruta, args, env);
			fprintf(stderr, "%s: no se puede ejecutar (%s)\n", args[0], strerror(errno));
			_exit(126);
		}
		argv_sh[0] = (char *)(sin_cuentas_servidor() ? "/ENTRAR" : shell_de());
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
		int r, np = 1, lz;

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
					if ((lz = lanza(es_exec)) < 0) {
						static const char t[] = "SSHD: no se ha podido arrancar\r\n";
						if (lz == -2)
							envia_datos(1, (const u8 *)aun_sin_cuenta, sizeof aun_sin_cuenta - 1);
						else
							envia_datos(1, (const u8 *)t, sizeof t - 1);
						codigo_hijo = 127 << 8;
						return termina();
					}
					bien = 1;
				} else if (sl_cad_es(q, nq, "subsystem") && pid_hijo < 0 && abierto) {
					/* [Panel Hispa] el subsistema «sftp»: SFTPD (sftpd.c), como el usuario,
					 * en su casa y solo dentro de ella; sin terminal */
					char sub[32];
					sl_texto(&l, sub, sizeof sub);
					if (l.mal || strcmp(sub, "sftp"))
						goto no_vale;
					h_copia(orden_exec, "SFTPD", sizeof orden_exec);
					quiere_pty = 0;
					if (quiere && envia_canal(SSH_CHANNEL_SUCCESS) < 0)
						return -1;
					quiere = 0;
					h_apunta("%s: sftp", ip_otro);
					if ((lz = lanza(1)) < 0) {
						if (lz == -2)
							envia_datos(1, (const u8 *)aun_sin_cuenta, sizeof aun_sin_cuenta - 1);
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
/* [fase 1] el proceso pasa a ser el usuario k (con sus grupos) o a uid «uid»
 * sin grupos (k < 0); sin vuelta atrás; 0 o -1 */
static int baja_a(int k, unsigned uid)
{
	gid_t g[2];
	int ng = 0;
	if (k >= 0) {
		uid = U[k].uid;
		g[ng++] = uid;
		if (U[k].admin)
			g[ng++] = CU_GRUPO_ADMIN;
	}
	if (setgroups(ng, g) || setresgid(uid, uid, uid) || setresuid(uid, uid, uid) || getuid() != uid || geteuid() != uid)
		return -1;
	if (uid != 0 && (setuid(0) == 0 || seteuid(0) == 0))
		return -1;
	/* (auditoría 07/12/2026) el hijo de la red, PR_SET_NO_NEW_PRIVS, y
	 * comprobado: con él, el núcleo no eleva al ejecutar (ADMIN, USUARIOS);
	 * antes lo aceptaba sin guardarlo. La sesión de un usuario, no: ahora que
	 * vale, le quitaría ADMIN (como sudo por SSH) */
	if (k < 0 && uid != 0 && (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0 || prctl(PR_GET_NO_NEW_PRIVS, 0, 0, 0, 0) != 1))
		return -1;
	return 0;
}

/* lo de después de entrar: la sesión, y salir */
static int dentro_sesion(u32 s)
{
	int r = sesion();
	if (pid_hijo > 0 && codigo_hijo < 0) {
		kill(-pid_hijo, SIGHUP);
		waitpid(pid_hijo, &codigo_hijo, 0);
	}
	h_apunta("sale %s (%s)%s%s", nombre_quien, ip_otro, r < 0 ? ": " : "", r < 0 ? S.error : "");
	h_cerrar_red(s);
	cu_borra(U, sizeof U);
	return 0;
}

/* [fase 1] el usuario NUL-terminado del principio de d[0..n) (hasta 63); su largo con el NUL, o 0 */
static u32 usuario_de(const u8 *d, u32 n, char *u)
{
	u32 i;
	for (i = 0; i < n && i < 63 && d[i]; i++)
		u[i] = d[i];
	if (i >= n || d[i])
		return 0;
	u[i] = 0;
	return i + 1;
}

/* [fase 1] el monitor (uid 0) de una conexión: atiende al hijo de la red
 * («red») por mfd hasta que entra alguien; luego abre la sesión, ya como el
 * usuario, y le sigue firmando (si vuelve a intercambiar claves) */
static int monitor(int mfd, pid_t red, u32 s)
{
	static u8 d[MP_MAX];
	static struct ssh T;
	u8 t, sesion_id[32], hs[64], firma[64], r;
	u32 n, limite = h_tics() + 125 * h_hz;
	int hay_sesion = 0, entra = -2, malas = 0, firmas = 0, st;
	int intento = 0;	/* [H-1] ha pedido entrar (o se le ha acabado el tiempo) */
	char u[64];
	pid_t ses;

	for (;;) {
		int ms = (int)(limite - h_tics()) * (int)(1000 / h_hz);
		if (ms <= 0 || mp_lee(mfd, &t, d, sizeof d, &n, ms)) {
			if (ms <= 0) {
				h_apunta("%s: demasiado tiempo sin entrar", ip_otro);
				hay_sesion = 1;
				intento = 1;
			}
			break;
		}
		if (t == 'P' || t == 'K' || t == 'C' || t == 'U')
			intento = 1;
		if (t == 'U') {
			/* [H-1] el hijo dice que la otra punta ha pedido entrar (sin respuesta) */
			continue;
		} else if (t == 'F') {
			/* firmar el resumen del intercambio (el primero: el identificador de la sesión) */
			if (n != 32 || ++firmas > 4)
				break;
			crypto_ed25519_sign(firma, S.host_secreta, d, 32);
			if (!hay_sesion) {
				memcpy(sesion_id, d, 32);
				hay_sesion = 1;
			}
			if (mp_envia(mfd, 'F' + 32, firma, 64, 0, 0))
				break;
		} else if (t == 'P') {
			u32 k = usuario_de(d, n, u);
			if (!k || n - k != 51)
				break;
			r = llave_vale(u, d + k, 51) ? 1 : 0;
			if (mp_envia(mfd, 'P' + 32, &r, 1, 0, 0))
				break;
		} else if (t == 'K') {
			static u8 f[1024];
			u32 k = usuario_de(d, n, u), nlf;
			if (!k || n - k != 51 + 64 || !hay_sesion)
				break;
			memcpy(S.sesion, sesion_id, 32);
			S.hay_sesion = 1;
			nlf = ssh_lo_firmado(&S, f, sizeof f, u, (const u8 *)"ssh-ed25519", 11, d + k, 51);
			r = nlf && llave_vale(u, d + k, 51) && !crypto_ed25519_check(d + k + 51, d + k + 19, f, nlf);
			if (r) {
				entra = n_usuarios >= 0 ? cu_busca(U, n_usuarios, u) : -1;
				h_copia(nombre_quien, u, sizeof nombre_quien);
				h_apunta("entra %s (uid %u) desde %s con su llave", u, entra >= 0 ? U[entra].uid : 0, ip_otro);
			} else
				h_apunta("%s: firma que no vale (%s)", ip_otro, u);
			if (mp_envia(mfd, 'K' + 32, &r, 1, 0, 0))
				break;
		} else if (t == 'C') {
			char clave[256];
			u32 k = usuario_de(d, n, u);
			int ku;
			if (!k || n - k >= sizeof clave)
				break;
			r = 0;
			ku = n_usuarios >= 0 && con_contrasena ? cu_busca(U, n_usuarios, u) : -1;
			memcpy(clave, d + k, n - k);
			clave[n - k] = 0;
			if (ku >= 0 && U[ku].clave[0])
				r = comprueba_en_fila(clave, U[ku].clave) == 1;
			else if (phc_falso[0])
				comprueba_en_fila(clave, phc_falso);	/* (lo mismo de tiempo) */
			cu_borra(clave, sizeof clave);
			cu_borra(d, n);
			if (r) {
				entra = ku;
				h_copia(nombre_quien, u, sizeof nombre_quien);
				h_apunta("entra %s (uid %u) desde %s con su contraseña", u, U[ku].uid, ip_otro);
			} else {
				malas++;
				h_apunta("%s: contraseña que no vale para «%s» (%d.ª)", ip_otro, u, malas);
				h_dormir(2 * malas * h_hz);
				if (malas >= 3)
					r = 2;
			}
			if (mp_envia(mfd, 'C' + 32, &r, 1, 0, 0))
				break;
		} else if (t == 'S') {
			/* ha entrado: el estado del transporte (sin secretos del equipo) */
			if (entra == -2 || n < sizeof T)
				break;
			memcpy(&T, d, sizeof T);
			break;
		} else
			break;
	}
	if (entra == -2 || t != 'S') {
		kill(red, SIGKILL);
		waitpid(red, &st, 0);
		h_cerrar_red(s);
		close(mfd);
		cu_borra(U, sizeof U);
		/* (auditoría 07/12/2026, tras DeepSeek) sin entrar: SIEMPRE cuenta
		 * para los vetos. Antes no contaba si no llegaba al intercambio (y
		 * así una IP ocupaba los huecos callada, gratis, cerrando antes de
		 * cualquier plazo) */
		(void)hay_sesion;
		/* [H-1] 2, un intento fallido de verdad; 3, cerrada antes de pedir
		 * entrar (pesa menos: un sondeo, la llave del equipo cambiada) */
		return intento ? 2 : 3;
	}
	waitpid(red, &st, 0);
	quien = entra;
	/* la sesión: el transporte del hijo, con el socket de aquí y sin la llave del equipo */
	memcpy(hs, S.host_secreta, 64);
	memcpy(&S, &T, sizeof S);
	crypto_wipe(&T, sizeof T);
	S.sock = s;
	S.servidor = 1;
	crypto_wipe(S.host_secreta, 64);
	ses = fork();
	if (ses == 0) {
		int k;
		crypto_wipe(hs, 64);
		for (k = 0; k < CU_MAX; k++)
			cu_borra(U[k].clave, sizeof U[k].clave);
		if (quien >= 0 && baja_a(quien, 0)) {
			h_apunta("%s: no se puede pasar a ser %s", ip_otro, nombre_quien);
			_exit(1);
		}
		mon_fd = mfd;
		S.firma_fuera = firma_por_monitor;
		if (fd_dentro >= 0)
			close(fd_dentro), fd_dentro = -1;
		_exit(dentro_sesion(s));
	}
	h_cerrar_red(s);
	if (ses < 0) {
		crypto_wipe(hs, 64);
		close(mfd);
		return 1;
	}
	avisa_dentro();	/* (auditoría 07/12/2026) ya no ocupa un hueco de «sin entrar» */
	/* (el monitor, mientras dure: solo firma, y como mucho una vez por minuto) */
	{
		u32 ultima = 0;
		while (!mp_lee(mfd, &t, d, sizeof d, &n, -1)) {
			if (t != 'F' || n != 32 || (ultima && h_tics() - ultima < 60 * h_hz))
				break;
			ultima = h_tics();
			crypto_ed25519_sign(firma, hs, d, 32);
			if (mp_envia(mfd, 'F' + 32, firma, 64, 0, 0))
				break;
		}
	}
	crypto_wipe(hs, 64);
	close(mfd);
	waitpid(ses, &st, 0);
	cu_borra(U, sizeof U);
	return 0;
}

static int conexion(u32 s, const dirip *ip)
{
	int par[2];
	pid_t red;
	dir_a_texto(ip, ip_otro, sizeof ip_otro);
	errno = 0;
	{
		/* [E0-1, 29/12/2026] la base, con cómo ha ido la lectura; y con la
		 * misma regla que ENTRAR, VENTANAS y USUARIOS (cu_hay): hay cuentas /
		 * no existe / existe pero está dañada o no se puede leer. «No existe»
		 * es que no haya NADA con ese nombre (lstat): un enlace que no lleva
		 * a ningún sitio, puesto donde la base, antes era «no existe» (fopen
		 * da ENOENT) y, fuera del servidor instalado, valía la llave de
		 * /casa/.ssh para un intérprete de uid 0 */
		cu_leida le;
		char pq[300];
		int e;

		n_usuarios = cu_hay(U, CU_MAX, &le);
		e = errno;
		if (n_usuarios == CU_MAL_ROTA && e) {
			/* (no se puede leer: una carpeta en su sitio, un enlace colgante,
			 * un fallo del disco; o ha desaparecido y aquí hubo cuentas, CU_HUBO:
			 * nadie entra EN NINGUNA EDICIÓN) */
			h_apunta("%s: el archivo de cuentas no se puede leer (%s): no entra nadie", ip_otro, cu_hay_porque(&le, e, pq, sizeof pq));
			h_cerrar_red(s);
			return 1;
		}
		if (n_usuarios == CU_MAL_ROTA) {
			/* (el archivo existe y no da ninguna cuenta: está dañado. Con
			 * n_usuarios = 0 nadie se autentica: ni cuentas, ni la llave de
			 * /casa/.ssh, ni ENTRAR) */
			h_apunta("%s: la base de cuentas está dañada (%s): no entra nadie", ip_otro, cu_hay_porque(&le, 0, pq, sizeof pq));
			n_usuarios = 0;
		} else if (n_usuarios > 0 && cu_aviso_tocada(&le, pq, sizeof pq))
			h_apunta("aviso: %s", pq);
		else if (n_usuarios == 0) {
			n_usuarios = -1;	/* (no existe: sin cuentas) */
			/* [vps] en lo instalado de la edición servidor, sin archivo de
			 * cuentas solo se entra a ENTRAR (la primera cuenta, con la guía
			 * por hacer). Si no hay cuentas con la guía ya hecha, nadie entra */
			if (instalado_servidor() && !sin_cuentas_servidor()) {
				h_apunta("%s: sin cuentas y con la primera entrada ya hecha: no entra nadie", ip_otro);
				h_cerrar_red(s);
				return 1;
			}
		}
	}
	if (geteuid() != 0 || getenv("HISPA_SSHD_SIN_SEPARAR")) {
		/* sin separar (sin ser uid 0: las pruebas en el anfitrión) */
		ssh_prepara(&S, 1, s);
		if (ssh_empieza(&S) < 0) {
			h_apunta("%s: %s", ip_otro, S.error);
			h_cerrar_red(s);
			return 3;	/* [H-1] (sin separar, como con el monitor: cuenta, poco) */
		}
		if (autentica() < 0) {
			if (S.error[0])
				h_apunta("%s: %s", ip_otro, S.error);
			h_cerrar_red(s);
			/* [servidor] (no ha sabido entrar: cuenta para los vetos; [H-1] menos sin haberlo pedido) */
			return intento_entrar ? 2 : 3;
		}
		avisa_dentro();
		return dentro_sesion(s);
	}
	/* [fase 1] la separación de privilegios */
	if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, par)) {
		h_apunta("%s: sin socketpair (%s): no se atiende", ip_otro, strerror(errno));
		h_cerrar_red(s);
		return 1;
	}
	red = fork();
	if (red == 0) {
		/* el hijo de la red: sin la llave del equipo, sin las contraseñas, uid 110 */
		close(par[0]);
		if (fd_dentro >= 0)	/* (que no pueda decir «ya ha entrado») */
			close(fd_dentro), fd_dentro = -1;
		mon_fd = par[1];
		crypto_wipe(S.host_secreta, 64);
		cu_borra(U, sizeof U);
		if (baja_a(-1, UID_SSHD)) {
			h_apunta("%s: el hijo de la red no puede pasar a uid %d: no se atiende", ip_otro, UID_SSHD);
			_exit(1);
		}
		h_apunta("%s: la red, en el proceso %d (uid %u/%u, sin grupos)", ip_otro, (int)getpid(), (unsigned)getuid(), (unsigned)geteuid());
		ssh_prepara(&S, 1, s);
		S.firma_fuera = firma_por_monitor;
		if (ssh_empieza(&S) < 0) {
			h_apunta("%s: %s", ip_otro, S.error);
			_exit(1);
		}
		if (autentica() < 0) {
			if (S.error[0])
				h_apunta("%s: %s", ip_otro, S.error);
			_exit(2);
		}
		S.firma_fuera = 0;
		if (mp_envia(mon_fd, 'S', &S, sizeof S, 0, 0))
			_exit(1);
		_exit(0);
	}
	close(par[1]);
	if (red < 0) {
		close(par[0]);
		h_cerrar_red(s);
		return 1;
	}
	return monitor(par[0], red, s);
}

/* ---- el servicio ---- */
static struct { dirip ip; u32 veces; u32 desde; } vistas[64];

static u32 por_minuto = 10;	/* [servidor] --por-minuto N / sshd_por_minuto=N */

/* [H-1] una línea por la consola del equipo (/dev/console: la pantalla del
 * VPS, el puerto serie), además del registro. Solo SSHD de verdad (uid 0,
 * separado): en las pruebas del anfitrión, no */
static void a_consola(const char *fmt, ...)
{
	char t[400];
	va_list a;
	int n, f;
	if (geteuid() != 0 || getenv("HISPA_SSHD_SIN_SEPARAR"))
		return;
	va_start(a, fmt);
	n = vsnprintf(t, sizeof t - 1, fmt, a);
	va_end(a);
	if (n < 0)
		return;
	if (n > (int)sizeof t - 2)
		n = sizeof t - 2;
	t[n++] = '\n';
	f = open("/dev/console", O_WRONLY | O_NOCTTY | O_CLOEXEC);
	if (f < 0)
		return;
	if (write(f, t, n) < 0) {}
	close(f);
}

static int demasiadas(const dirip *ip)
{
	u32 ahora = h_tics(), i, viejo = 0;
	for (i = 0; i < 64; i++)
		if (vistas[i].veces && !memcmp(&vistas[i].ip, ip, sizeof *ip)) {
			if (ahora - vistas[i].desde > 60 * h_hz)
				vistas[i].desde = ahora, vistas[i].veces = 0;
			return ++vistas[i].veces > por_minuto;
		}
	for (i = 1; i < 64; i++)
		if (vistas[i].desde < vistas[viejo].desde)
			viejo = i;
	vistas[viejo].ip = *ip, vistas[viejo].veces = 1, vistas[viejo].desde = ahora;
	return 0;
}

/* [fase 1] escuchar en IPv6 y en IPv4 a la vez (si no hay IPv6, solo en IPv4); el socket o -1 */
static int con_v6;
static int escucha(u32 pu)
{
	struct sockaddr_in6 a6;
	struct sockaddr_in a4;
	int s, uno = 1, cero = 0;
	if (!getenv("HISPA_SSHD_SOLO_IPV4")) {
		s = socket(AF_INET6, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
		if (s >= 0) {
			setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
			setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, &cero, sizeof cero);
			memset(&a6, 0, sizeof a6);
			a6.sin6_family = AF_INET6;
			a6.sin6_port = htons(pu);
			if (bind(s, (struct sockaddr *)&a6, sizeof a6) == 0 && listen(s, 8) == 0) {
				con_v6 = 1;
				return s;
			}
			close(s);
		}
	}
	s = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (s < 0)
		return -1;
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
	memset(&a4, 0, sizeof a4);
	a4.sin_family = AF_INET;
	a4.sin_port = htons(pu);
	if (bind(s, (struct sockaddr *)&a4, sizeof a4) < 0 || listen(s, 8) < 0) {
		close(s);
		return -1;
	}
	return s;
}

/* una conexión (hasta ms); su socket y de dónde (IPv4 como ::ffff:a.b.c.d); -1 nada */
static int acepta(int l, int ms, dirip *ip)
{
	struct sockaddr_storage a;
	socklen_t n = sizeof a;
	struct pollfd q = { l, POLLIN, 0 };
	int s;
	if (poll(&q, 1, ms) <= 0)
		return -1;
	s = accept4(l, (struct sockaddr *)&a, &n, SOCK_CLOEXEC | SOCK_NONBLOCK);
	if (s < 0)
		return -1;
	memset(ip, 0, sizeof *ip);
	if (a.ss_family == AF_INET6)
		memcpy(ip->a, &((struct sockaddr_in6 *)&a)->sin6_addr, 16);
	else {
		ip->a[10] = ip->a[11] = 0xFF;
		memcpy(ip->a + 12, &((struct sockaddr_in *)&a)->sin_addr, 4);
	}
	return s;
}

/* (auditoría 07/12/2026) cada conexión viva: de qué IP, y si ya ha entrado
 * (lo dice el monitor por la tubería fd: «S»); las que han entrado no
 * cuentan para MAX_A_LA_VEZ ni MAX_POR_IP (un administrador con varias
 * sesiones), como MaxStartups de OpenSSH */
struct hueco { pid_t pid; dirip ip; int fd; int dentro; };

static void avisa_dentro(void)
{
	if (fd_dentro >= 0) {
		if (write(fd_dentro, "S", 1) < 0) {}
		close(fd_dentro);
		fd_dentro = -1;
	}
}

/* (tras DeepSeek) la misma IPv4, o el mismo /64 de IPv6 (quien tiene una
 * IPv6 suele tener el /64 entero) */
static int misma_red(const dirip *a, const dirip *b)
{
	if (es_v4(a) || es_v4(b))
		return !memcmp(a, b, sizeof *a);
	return !memcmp(a->a, b->a, 8);
}

/* cuántas hay de esa red (ip NULL: de todas); solo_fuera: solo las que no
 * han entrado */
static int cuantas(const struct hueco *q, unsigned n, const dirip *ip, int solo_fuera)
{
	unsigned k;
	int c = 0;
	for (k = 0; k < n; k++)
		if (q[k].pid && (!solo_fuera || !q[k].dentro) && (!ip || misma_red(&q[k].ip, ip)))
			c++;
	return c;
}

/* los hijos acabados: sus huecos, libres, y los que no entraron, a los vetos */
static void recoge(struct hueco *q, unsigned n, int *hijos)
{
	int st;
	pid_t p;
	while (*hijos > 0 && (p = waitpid(-1, &st, WNOHANG)) > 0) {
		unsigned k;
		(*hijos)--;
		for (k = 0; k < n; k++)
			if (q[k].pid == p) {
				if (WIFEXITED(st) && (WEXITSTATUS(st) == 2 || WEXITSTATUS(st) == 3))
					fallo_de(&q[k].ip, WEXITSTATUS(st) == 2);
				q[k].pid = 0;
				if (q[k].fd >= 0)
					close(q[k].fd);
				q[k].fd = -1;
				q[k].dentro = 0;
				break;
			}
	}
}

/* un Argon2id, con el candado de todo el equipo */
static int comprueba_en_fila(const char *clave, const char *hash)
{
	char r[320];
	int f, b;
	snprintf(r, sizeof r, "%s/.hispa/ssh/argon2.candado", casa_raiz);
	f = open(r, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (f >= 0 && flock(f, LOCK_EX) < 0) {
		close(f);
		f = -1;
	}
	b = cu_comprueba(clave, hash);
	if (f >= 0)
		close(f);	/* (suelta el candado) */
	return b;
}

static int servicio(int una)
{
	int l = escucha(puerto), s;
	dirip ip;
	int hijos = 0;
	char h[64];
	static struct hueco de_quien[MAX_TOTAL];
	{	/* la contraseña de mentira (ver phc_falso), con una clave al azar */
		u8 az[16];
		char c[33];
		int i;
		h_azar(az, sizeof az);
		for (i = 0; i < 16; i++)
			snprintf(c + 2 * i, 3, "%02x", az[i]);
		if (cu_hash(c, phc_falso, sizeof phc_falso))
			phc_falso[0] = 0;
		cu_borra(c, sizeof c);
		cu_borra(az, sizeof az);
	}

	if (l < 0) {
		h_apunta("no se puede escuchar en el puerto %u (¿ya hay otro?)", puerto);
		return 1;
	}
	huella(h);
	h_apunta("escuchando en el puerto %u%s; la llave del equipo: ssh-ed25519 %s%s", puerto, con_v6 ? " (IPv6 e IPv4)" : " (solo IPv4)", h,
		 geteuid() == 0 && !getenv("HISPA_SSHD_SIN_SEPARAR") ? "; con separación de privilegios (la red, uid 110)" : "");
	signal(SIGPIPE, SIG_IGN);
	/* [servidor] SIGTERM (el gestor, SEGURIDAD) lo para (h_inicia lo dejaba
	 * en una marca que aquí nadie miraba: no se paraba nunca) */
	signal(SIGTERM, SIG_DFL);
	signal(SIGINT, SIG_DFL);
	if (!una && veta_n)
		h_apunta("vetos: %d intentos fallidos (o %d conexiones cerradas sin pedir entrar) en %d s desde la misma IP la vetan %d s (y el doble si vuelve)", veta_n, veta_n * PESO_INTENTO, veta_s, veta_s);
	for (;;) {
		recoge(de_quien, MAX_TOTAL, &hijos);
		s = acepta(l, 1000, &ip);
		if (s < 0)
			continue;
		apunta_mi64(s);	/* (tras DeepSeek: la red de este equipo, nunca entera) */
		if (una) {
			close(l);
			return conexion(s, &ip);
		}
		/* [H-1] las acabadas mientras se esperaba esta, recogidas ANTES de
		 * mirar los huecos (si no, una conexión que llega justo tras otra que
		 * acaba de cerrarse se encontraba su hueco aún ocupado: «ya tiene 2
		 * sin entrar: no se atiende») */
		recoge(de_quien, MAX_TOTAL, &hijos);
		/* (tras DeepSeek) el límite por minuto cuenta SIEMPRE (también las
		 * rechazadas por los huecos) */
		int mucho = demasiadas(&ip);
		/* [Q-1, Claude 1] si ESA IP tiene sus huecos llenos, como mucho 2
		 * vueltas de 30 ms a que acaben las suyas que ya se están cerrando
		 * (antes, hasta 0,3 s: el único hilo que acepta dormía por cada
		 * llamada de una IP que siguiera llamando, y los demás esperaban);
		 * nunca con el tope por minuto ya pasado */
		{
			int e;
			for (e = 0; e < 2 && !mucho && cuantas(de_quien, MAX_TOTAL, &ip, 1) >= MAX_POR_IP; e++) {
				struct timespec ts = { 0, 30000000 };
				nanosleep(&ts, 0);
				recoge(de_quien, MAX_TOTAL, &hijos);
			}
		}
		/* (auditoría 07/12/2026) primero los huecos (si no, los reintentos
		 * rechazados contaban para el límite por minuto de esa IP) */
		{	/* las que ya han entrado (el monitor lo ha dicho) */
			unsigned k;
			for (k = 0; k < MAX_TOTAL; k++)
				if (de_quien[k].pid && !de_quien[k].dentro && de_quien[k].fd >= 0) {
					char c;
					if (read(de_quien[k].fd, &c, 1) == 1) {
						de_quien[k].dentro = 1;
						close(de_quien[k].fd);
						de_quien[k].fd = -1;
					}
				}
		}
		/* (el registro de rechazos, como mucho uno por segundo) */
		if (hijos >= MAX_TOTAL || cuantas(de_quien, MAX_TOTAL, NULL, 1) >= MAX_A_LA_VEZ
		    || cuantas(de_quien, MAX_TOTAL, &ip, 1) >= MAX_POR_IP
		    || cuantas(de_quien, MAX_TOTAL, &ip, 0) >= MAX_POR_IP_TODAS || mucho) {
			static u32 ultimo_dicho;
			char t[64];
			dir_a_texto(&ip, t, sizeof t);
			if (h_tics() - ultimo_dicho >= h_hz) {
				ultimo_dicho = h_tics();
				if (hijos >= MAX_TOTAL)
					h_apunta("%s: ya hay %d a la vez: no se atiende", t, MAX_TOTAL);
				else if (cuantas(de_quien, MAX_TOTAL, NULL, 1) >= MAX_A_LA_VEZ)
					h_apunta("%s: ya hay %d sin entrar: no se atiende", t, MAX_A_LA_VEZ);
				else if (cuantas(de_quien, MAX_TOTAL, &ip, 1) >= MAX_POR_IP)
					h_apunta("%s: ya tiene %d sin entrar: no se atiende", t, MAX_POR_IP);
				else if (cuantas(de_quien, MAX_TOTAL, &ip, 0) >= MAX_POR_IP_TODAS)
					h_apunta("%s: ya tiene %d a la vez: no se atiende", t, MAX_POR_IP_TODAS);
				else
					h_apunta("%s: más de %u conexiones en un minuto: no se atiende", t, por_minuto);
			}
			/* [Q-1] la rechazada porque esa IP ya tiene sus huecos sin
			 * entrar llenos cuenta como un sondeo (peso 1): el veto llega
			 * antes a quien no para de llamar */
			if (!mucho && cuantas(de_quien, MAX_TOTAL, &ip, 1) >= MAX_POR_IP)
				fallo_de(&ip, 0);
			h_cerrar_red(s);
			continue;
		}
		{
			int pd[2] = { -1, -1 };
			pid_t p;
			if (pipe2(pd, O_CLOEXEC | O_NONBLOCK))
				pd[0] = pd[1] = -1;
			p = fork();
			if (p == 0) {
				unsigned k;
				close(l);
				if (pd[0] >= 0)
					close(pd[0]);
				/* (tras DeepSeek) las tuberías de las otras conexiones, fuera:
				 * O_CLOEXEC no hace nada sin exec */
				for (k = 0; k < MAX_TOTAL; k++)
					if (de_quien[k].fd >= 0 && de_quien[k].pid)
						close(de_quien[k].fd);
				fd_dentro = pd[1];
				_exit(conexion(s, &ip));
			}
			if (pd[1] >= 0)
				close(pd[1]);
			if (p > 0) {
				unsigned k;
				hijos++;
				for (k = 0; k < MAX_TOTAL; k++)
					if (!de_quien[k].pid) {
						de_quien[k].pid = p;
						de_quien[k].ip = ip;
						de_quien[k].fd = pd[0];
						de_quien[k].dentro = 0;
						pd[0] = -1;
						break;
					}
			}
			if (pd[0] >= 0)
				close(pd[0]);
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
