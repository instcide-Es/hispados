/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/primera.c - Hispa-Servidor, fase 3: la
 * PRIMERA ENTRADA GUIADA (docs/64/SERVIDOR.md, apartado 16).
 *
 *   PANEL --primera CUENTA     (uid 0; la arranca ENTRAR al crear la primera
 *                              cuenta, o al entrar un administrador si se
 *                              cortó; a mano: ADMIN PANEL primera)
 *
 * En la consola del servidor, en español, paso a paso y con frases cortas:
 *   1. la cuenta del administrador (la crea ENTRAR: aquí solo se dice);
 *   2. el 2FA del Panel: el QR en texto y el secreto; hasta que no se
 *      escribe un código bueno no se sigue; los códigos de recuperación;
 *   3. la llave SSH (ed25519): pegarla, o de un archivo .pub de una memoria
 *      USB; y si se entra por SSH solo con llave;
 *   4. el nombre del equipo y el dominio (los dos, opcionales); con dominio,
 *      si el Panel va también en panel.DOMINIO con Let's Encrypt;
 *   5. qué paquetes de la pila se instalan (los del CD: ACTUALIZAR instala-cd);
 *   6. desde dónde se abre el Panel: solo Tailscale (por omisión), la red de
 *      casa (sin Internet: también una máquina virtual con reenvío de
 *      puertos) o Internet;
 *   7. el resumen; se aplica lo que abre algo y se pone la marca
 *      (/casa/.hispa/primera-entrada.txt): no se vuelve a preguntar.
 *
 * Si se corta a medias (Ctrl+D, la luz), el equipo no queda abierto: al
 * empezar, SSH pasa a «solo con llave» (sin llaves, nadie entra por SSH);
 * el Panel y su ayudante no arrancan (arranque=no) hasta el paso 7; los
 * puertos de la web y del Panel se abren en el paso 7. Lo hecho antes (el
 * 2FA, la llave, los paquetes) no abre nada. La próxima vez que entre un
 * administrador, se sigue (lo hecho se ve como hecho).
 *
 * Lo que necesita un paquete instalado (nginx delante del Panel, con su
 * certificado propio hecho con OPENSSL; y el certificado de Let's Encrypt de
 * panel.DOMINIO, con acme.sh) se apunta en /casa/.hispa/panel/pendiente.txt
 * («clave=valor») y lo hace el ayudante: al arrancar (ayudante_pendiente),
 * tras el reinicio que pone en marcha los paquetes, y, lo de Let's Encrypt,
 * al minuto y luego cada hora hasta que salga (ayudante_pendiente_tic). */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "ayudante.h"
#include "cuentas.h"

int ayudante_2fa_primera(const char *cuenta);
int ayudante_desde(const char *desde, char *msg, size_t cabe);
const char *desde_texto(const char *d);

#define PASOS 7

/* ---- lo pendiente (/casa/.hispa/panel/pendiente.txt: «clave=valor») ---- */
static const char *ruta_pendiente(void)
{
	static char r[300];
	snprintf(r, sizeof r, "%s/pendiente.txt", p_dir_panel());
	return r;
}

/* 1 si está (su valor en d) */
static int pendiente_valor(const char *clave, char *d, size_t cabe)
{
	char *t = lee_archivo(ruta_pendiente(), 4096, 0), *l, *q;
	size_t n = strlen(clave);
	int r = 0;
	if (d && cabe)
		d[0] = 0;
	for (l = t ? strtok_r(t, "\n", &q) : 0; l && !r; l = strtok_r(0, "\n", &q)) {
		l[strcspn(l, "\r")] = 0;
		if (!strncmp(l, clave, n) && l[n] == '=') {
			if (d && cabe)
				copia(d, l + n + 1, cabe);
			r = 1;
		}
	}
	free(t);
	return r;
}

/* pone clave=valor (valor nulo: la quita); sin nada pendiente, sin archivo */
void pendiente_pon(const char *clave, const char *valor)
{
	char *t = lee_archivo(ruta_pendiente(), 4096, 0), *l, *q, n[4600];
	size_t nc = strlen(clave), k = 0;
	int quedan = 0;
	k += snprintf(n + k, sizeof n - k, "# lo que el ayudante del Panel tiene pendiente (la primera entrada)\n");
	for (l = t ? strtok_r(t, "\n", &q) : 0; l; l = strtok_r(0, "\n", &q)) {
		l[strcspn(l, "\r")] = 0;
		if (l[0] == '#' || !l[0] || (!strncmp(l, clave, nc) && l[nc] == '='))
			continue;
		if (k + strlen(l) + 2 < sizeof n) {
			k += snprintf(n + k, sizeof n - k, "%s\n", l);
			quedan++;
		}
	}
	free(t);
	if (valor && k + nc + strlen(valor) + 3 < sizeof n) {
		k += snprintf(n + k, sizeof n - k, "%s=%s\n", clave, valor);
		quedan++;
	}
	if (!quedan)
		unlink(ruta_pendiente());
	else
		escribe_archivo(ruta_pendiente(), n, k, 0600);
}

/* ---- preguntar ---- */
static int parado;

static int pregunta(const char *q, char *d, size_t cabe)
{
	if (parado || cu_lee_linea(q, d, cabe)) {
		parado = 1;
		return -1;
	}
	/* (sin espacios a los lados) */
	{
		size_t n = strlen(d), i = 0;
		while (n && (d[n - 1] == ' ' || d[n - 1] == '\t'))
			d[--n] = 0;
		while (d[i] == ' ' || d[i] == '\t')
			i++;
		if (i)
			memmove(d, d + i, n - i + 1);
	}
	return 0;
}

/* s/n; Intro: def; -1 si se para */
static int si_no(const char *q, int def)
{
	char t[32], p[400];
	snprintf(p, sizeof p, "%s [%s]: ", q, def ? "S/n" : "s/N");
	for (;;) {
		if (pregunta(p, t, sizeof t))
			return -1;
		if (!t[0])
			return def;
		if (!strcasecmp(t, "s") || !strcasecmp(t, "si") || !strcasecmp(t, "sí"))
			return 1;
		if (!strcasecmp(t, "n") || !strcasecmp(t, "no"))
			return 0;
		printf("  Escriba s (sí) o n (no).\n");
	}
}

/* un número de 1 a n; Intro: def (0: no vale Intro); -1 si se para */
static int elige(const char *q, int n, int def)
{
	char t[32];
	for (;;) {
		int k;
		if (pregunta(q, t, sizeof t))
			return -1;
		if (!t[0] && def)
			return def;
		k = atoi(t);
		if (k >= 1 && k <= n && strlen(t) <= 2)
			return k;
		printf("  Escriba un número del 1 al %d.\n", n);
	}
}

static void paso(int n, const char *titulo)
{
	printf("\n---------------------------------------------------------------\n");
	printf("Paso %d de %d: %s\n", n, PASOS, titulo);
	fflush(stdout);
}

static int existe(const char *r)
{
	struct stat st;
	return stat(r, &st) == 0;
}

/* ---- las acciones del ayudante, aquí mismo (como uid 0, desde la consola) ---- */
static void accion(void (*fn)(pet *, resp *), resp *r, const char *const *kv)
{
	msg m;
	pet p;
	int i;
	memset(&m, 0, sizeof m);
	memset(&p, 0, sizeof p);
	memset(r, 0, sizeof *r);
	jb_ini(&r->j);
	r->estado = "mal";
	for (i = 0; i < PANEL_CAMPOS_FIJOS; i++) {
		m.v[i] = "-";
		m.l[i] = 1;
	}
	for (; kv && kv[i - PANEL_CAMPOS_FIJOS] && i < PANEL_MAX_CAMPOS; i++) {
		m.v[i] = kv[i - PANEL_CAMPOS_FIJOS];
		m.l[i] = (uint32_t)strlen(kv[i - PANEL_CAMPOS_FIJOS]);
	}
	m.n = i;
	p.m = &m;
	p.accion = "consola";
	p.ip = "la consola";
	p.nav = "";
	p.s = 0;
	fn(&p, r);
}

static void accion_lib(resp *r)
{
	jb_lib(&r->j);
	free(r->cuerpo);
	r->cuerpo = 0;
}

/* una orden de la unidad (uid 0), con lo que dice en sal; su código */
static int orden(const char *a0, const char *a1, const char *a2, const char *a3, char *sal, size_t cabe, int plazo)
{
	const char *argv[6];
	char r[300];
	snprintf(r, sizeof r, "%s", prog(a0));
	argv[0] = r;
	argv[1] = a1;
	argv[2] = a2;
	argv[3] = a3;
	argv[4] = 0;
	return ejecuta(argv, 0, "/", sal, cabe, plazo);
}

/* la última línea con algo de lo que ha dicho un programa */
static const char *ultima(const char *s)
{
	static char l[300];
	const char *p = s + strlen(s), *f;
	while (p > s && (p[-1] == '\n' || p[-1] == '\r' || p[-1] == ' '))
		p--;
	f = p;
	while (p > s && p[-1] != '\n')
		p--;
	snprintf(l, sizeof l, "%.*s", (int)(f - p), p);
	return l;
}

/* ---- la llave SSH ---- */
static int b64_val(int c)
{
	if (c >= 'A' && c <= 'Z')
		return c - 'A';
	if (c >= 'a' && c <= 'z')
		return c - 'a' + 26;
	if (c >= '0' && c <= '9')
		return c - '0' + 52;
	if (c == '+')
		return 62;
	if (c == '/')
		return 63;
	return -1;
}

static int b64_dec(const char *s, size_t n, uint8_t *d, size_t cabe)
{
	uint32_t acc = 0;
	int bits = 0;
	size_t i, k = 0;
	for (i = 0; i < n; i++) {
		int v;
		if (s[i] == '=')
			break;
		v = b64_val((unsigned char)s[i]);
		if (v < 0)
			return -1;
		acc = (acc << 6) | (uint32_t)v;
		bits += 6;
		if (bits >= 8) {
			bits -= 8;
			if (k >= cabe)
				return -1;
			d[k++] = (uint8_t)(acc >> bits);
		}
	}
	return (int)k;
}

/* «ssh-ed25519 AAAA... comentario»: la línea limpia en d (sin el comentario
 * raro); 1 si vale (SSHD de Hispa-64 solo sabe de ed25519) */
static int llave_valida(const char *l, char *d, size_t cabe)
{
	const char *b, *e, *fb;
	uint8_t blob[64];
	char com[100];
	size_t k = 0;
	int n;
	while (*l == ' ')
		l++;
	if (strncmp(l, "ssh-ed25519 ", 12))
		return 0;
	b = l + 12;
	while (*b == ' ')
		b++;
	e = b;
	while (*e && *e != ' ' && *e != '\r' && *e != '\n')
		e++;
	fb = e;
	/* (la llave ed25519 entera, y nada detrás: 19 octetos de cabecera y 32 de
	 * llave son 51, que en base64 son 68 letras justas, SIN «=» de relleno
	 * (51 es múltiplo de 3). [DeepSeek 6] pedía «un = al final»: con eso no
	 * valía ninguna llave de verdad (lo vio la prueba al pegar la de ssh-keygen) */
	if (e - b != 68 || memchr(b, '=', 68))
		return 0;
	n = b64_dec(b, 68, blob, sizeof blob);
	if (n != 51 || memcmp(blob, "\0\0\0\x0bssh-ed25519\0\0\0\x20", 19))
		return 0;
	/* el comentario: solo lo imprimible, sin «:» raros (va en una línea) */
	while (*e == ' ')
		e++;
	for (; *e && *e != '\r' && *e != '\n' && k + 1 < sizeof com; e++)
		if ((unsigned char)*e >= 32 && *e != 127)
			com[k++] = *e;
	com[k] = 0;
	snprintf(d, cabe, "ssh-ed25519 %.*s%s%s", (int)(fb - b), b, com[0] ? " " : "", com);
	return 1;
}

/* la llave, a /casa/CUENTA/.ssh/authorized_keys (si no estaba ya); 1 nueva, 0 ya estaba, -1 mal */
static int pon_llave(const char *cuenta, const char *linea)
{
	char r[300], *t, cuerpo[120];
	const char *b = linea + 12;
	size_t nb = strcspn(b, " ");
	struct stat st;
	cu_usuario u[CU_MAX];
	int n = cu_lee(u, CU_MAX), k = n > 0 ? cu_busca(u, n, cuenta) : -1, fd, x = 0;
	uid_t uid = k >= 0 ? (uid_t)u[k].uid : 0;
	snprintf(cuerpo, sizeof cuerpo, "%.*s", (int)nb, b);
	/* [auditoría B7] como root en la casa de la cuenta: sin seguir enlaces
	 * (.ssh, una carpeta de verdad; authorized_keys, un archivo de verdad), y
	 * .ssh y la llave, de la cuenta (en Linux; en Hispa-64 lo dice la ruta) */
	snprintf(r, sizeof r, "%s/%s/.ssh", p_casa(), cuenta);
	if (lstat(r, &st) < 0) {
		if (mkdir(r, 0700) < 0 || lstat(r, &st) < 0)
			return -1;
	}
	if (!S_ISDIR(st.st_mode))
		return -1;
	if (uid && geteuid() == 0)
		(void)!chown(r, uid, uid);
	snprintf(r, sizeof r, "%s/%s/.ssh/authorized_keys", p_casa(), cuenta);
	t = lee_archivo(r, 1 << 20, 0);
	if (t && strstr(t, cuerpo)) {
		free(t);
		return 0;
	}
	fd = open(r, O_WRONLY | O_APPEND | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (fd < 0 || fstat(fd, &st) < 0 || !S_ISREG(st.st_mode)) {
		if (fd >= 0)
			close(fd);
		free(t);
		return -1;
	}
	if (t && t[0] && t[strlen(t) - 1] != '\n')
		x |= escribe_todo(fd, "\n", 1);
	free(t);
	x |= escribe_todo(fd, linea, strlen(linea));
	x |= escribe_todo(fd, "\n", 1);
	if (uid && geteuid() == 0)
		(void)!fchown(fd, uid, uid);
	if (x || fsync(fd) < 0) {
		close(fd);
		return -1;
	}
	return close(fd) < 0 ? -1 : 1;
}

static int cuantas_llaves(const char *cuenta)
{
	char r[300], *t, *p;
	int n = 0;
	snprintf(r, sizeof r, "%s/%s/.ssh/authorized_keys", p_casa(), cuenta);
	t = lee_archivo(r, 1 << 20, 0);
	for (p = t; p && (p = strstr(p, "ssh-ed25519 ")); p += 12)
		n++;
	free(t);
	return n;
}

/* los .pub de las memorias (y discos) montados: en su raíz, ssh/ y .ssh/ */
static int busca_pub(char lista[][300], int max)
{
	static const char *no[] = { "casa", "sistema", "proc", "dev", "etc", "tmp", "lib", "usr", "bin", "sys", "paquetes", "run", "var" };
	static const char *sub[] = { "", "/ssh", "/.ssh" };
	DIR *d = opendir("/");
	struct dirent *e;
	int n = 0;
	while (d && (e = readdir(d)) && n < max) {
		char r[300];
		struct stat st;
		size_t i;
		int j;
		if (e->d_name[0] == '.')
			continue;
		for (i = 0; i < sizeof no / sizeof *no; i++)
			if (!strcmp(e->d_name, no[i]))
				break;
		if (i < sizeof no / sizeof *no)
			continue;
		snprintf(r, sizeof r, "/%s", e->d_name);
		if (stat(r, &st) || !S_ISDIR(st.st_mode))
			continue;
		for (j = 0; j < 3 && n < max; j++) {
			char c[300];
			DIR *d2;
			struct dirent *e2;
			snprintf(c, sizeof c, "/%s%s", e->d_name, sub[j]);
			d2 = opendir(c);
			while (d2 && (e2 = readdir(d2)) && n < max) {
				size_t l = strlen(e2->d_name);
				if (l > 4 && !strcasecmp(e2->d_name + l - 4, ".pub")) {
					snprintf(lista[n], 300, "%s/%s", c, e2->d_name);
					n++;
				}
			}
			if (d2)
				closedir(d2);
		}
	}
	if (d)
		closedir(d);
	return n;
}

/* la primera línea con una llave buena de un archivo */
static int llave_de_archivo(const char *ruta, char *d, size_t cabe)
{
	char *t = lee_archivo(ruta, 65536, 0), *l, *q;
	int r = 0;
	if (!t)
		return -1;
	for (l = strtok_r(t, "\n", &q); l && !r; l = strtok_r(0, "\n", &q))
		r = llave_valida(l, d, cabe);
	free(t);
	return r;
}

/* ---- los paquetes del CD ---- */
struct paq {
	char nombre[16], version[24], archivo[64], desc[160];
	int hay, instalado, quiere;
};

static int lee_paquetes(struct paq *P, int max)
{
	char *t = lee_archivo("/PAQUETES.TXT", 1 << 16, 0), *l, *q;
	int n = 0;
	for (l = t ? strtok_r(t, "\n", &q) : 0; l && n < max; l = strtok_r(0, "\n", &q)) {
		struct paq *x = &P[n];
		unsigned long long tam;
		char sha[80], r[300];
		int k = 0;
		if (strncmp(l, "paquete=", 8))
			continue;
		memset(x, 0, sizeof *x);
		if (sscanf(l + 8, "%15s %23s %63s %llu %79s %n", x->nombre, x->version, x->archivo, &tam, sha, &k) < 5 || !nombre_valido(x->nombre, 15))
			continue;
		copia(x->desc, k ? l + 8 + k : "", sizeof x->desc);
		x->desc[strcspn(x->desc, "\r")] = 0;
		snprintf(r, sizeof r, "/sistema/paquetes-cd/%s", x->archivo);
		x->hay = existe(r);
		snprintf(r, sizeof r, "/sistema/paquetes/%s/INFO.TXT", x->nombre);
		x->instalado = existe(r);
		n++;
	}
	free(t);
	return n;
}

static struct paq *paq_de(struct paq *P, int n, const char *nombre)
{
	int i;
	for (i = 0; i < n; i++)
		if (!strcmp(P[i].nombre, nombre))
			return &P[i];
	return 0;
}

/* lo que se dice de cada uno, en corto */
static const char *para_que(const char *n)
{
	if (!strcmp(n, "nginx"))
		return "el servidor web (también va delante del Panel)";
	if (!strcmp(n, "php"))
		return "PHP para las webs (PHP-FPM)";
	if (!strcmp(n, "acme"))
		return "los certificados (acme.sh y Let's Encrypt)";
	if (!strcmp(n, "mariadb"))
		return "la base de datos (MariaDB)";
	return "";
}

/* ---- la marca ---- */
static const char *ruta_marca(void)
{
	static char r[300];
	snprintf(r, sizeof r, "%s/.hispa/primera-entrada.txt", p_casa());
	return r;
}

static void fecha(char *d, size_t cabe)
{
	time_t t = time(0);
	struct tm tm;
	localtime_r(&t, &tm);
	strftime(d, cabe, "%Y-%m-%d %H:%M", &tm);
}

/* ---- la primera entrada ---- */
int primera_main(int argc, char **argv)
{
	cu_usuario U[CU_MAX];
	int n, k, i, r;
	char cuenta[24] = "", t[600], sal[8192];
	/* lo que se va a hacer */
	int solo_llave = 0, n_llaves, n_paq, reiniciar = 0, con_nginx, fallos = 0, panel_le = 0;
	char equipo[64] = "", dominio[254] = "";
	const char *desde = "tunel";
	struct paq P[16];
	resp rr;

	if (geteuid() != 0 && !p_prueba()) {
		printf("PANEL: la primera entrada, como administrador: «ADMIN PANEL primera»\n");
		return 1;
	}
	signal(SIGINT, SIG_IGN);
	signal(SIGQUIT, SIG_IGN);
	signal(SIGTSTP, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);
	umask(022);
	/* lo de dentro (los avisos de las acciones), a su registro, no a la pantalla */
	{
		char rg[300];
		int fd;
		snprintf(rg, sizeof rg, "%s/primera.log", p_registros());
		mkdir(p_registros(), 0700);
		fd = open(rg, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
		if (fd >= 0) {
			dup2(fd, 2);
			close(fd);
		}
	}
	n = cu_lee(U, CU_MAX);
	if (argc >= 1 && argv[0] && argv[0][0])
		copia(cuenta, argv[0], sizeof cuenta);
	k = n > 0 && cuenta[0] ? cu_busca(U, n, cuenta) : -1;
	if (k < 0)
		for (i = 0; i < n && k < 0; i++)
			if (U[i].admin)
				k = i;
	if (k < 0 || !U[k].admin) {
		printf("PANEL: no hay ninguna cuenta de administrador (la primera la crea ENTRAR, en la consola).\n");
		return 1;
	}
	copia(cuenta, U[k].nombre, sizeof cuenta);
	p_apunta("la primera entrada guiada, para «%s»", cuenta);
	mkdir(p_dir_panel(), 0700);

	/* lo primero: SSH, solo con llave mientras tanto (si se corta, nadie entra por SSH sin llave) */
	r = orden("SEGURIDAD", "pon", "sshd_contrasena=no", 0, sal, sizeof sal, 60);
	p_apunta("mientras tanto, SSH solo con llave: %s", r == 0 ? "bien" : sal);
	if (r != 0) {
		printf("No se puede cerrar SSH a las contraseñas (%s). Sin eso no se sigue.\n", ultima(sal));
		return 1;
	}
	/* [DeepSeek 3] si una vez anterior llegó a ponerlo en marcha y no acabó: el Panel, parado */
	if (!existe(ruta_marca())) {
		static const char *sv[] = { "cron", "panel", "panel-ayudante" };
		for (i = 0; i < 3; i++) {
			snprintf(t, sizeof t, "desactiva %s", sv[i]);
			gestor(t, sal, sizeof sal);
		}
	}

	printf("\nHispa-Servidor: la primera entrada, paso a paso.\n");
	printf("Para parar: Ctrl+D. Lo que falte se pregunta la próxima vez que entre.\n");
	printf("Mientras no se acabe, por SSH solo se entra con llave y el Panel está parado.\n");

	/* ---- 1. la cuenta ---- */
	paso(1, "la cuenta del administrador");
	printf("  Hecho: «%s» (%s). Es la cuenta para la consola, SSH y el Panel.\n", U[k].nombre, U[k].visible);

	/* ---- 2. el 2FA ---- */
	paso(2, "el 2FA del PANEL (solo para entrar en el Panel web)");
	/* (H-3, Claude 1) que nadie crea que protege SSH o la consola */
	printf("  Ojo: este 2FA es SOLO PARA EL PANEL. SSH entra con su llave (paso 3) y la\n"
	       "  consola con la contraseña; ninguno de los dos pide este código.\n");
	r = ayudante_2fa_primera(cuenta);
	if (r < 0)
		goto corta;

	/* ---- 3. la llave SSH ---- */
	paso(3, "la llave SSH (para entrar desde otro ordenador)");
	n_llaves = cuantas_llaves(cuenta);
	if (n_llaves)
		printf("  «%s» ya tiene %d llave%s.\n", cuenta, n_llaves, n_llaves == 1 ? "" : "s");
	printf("  Solo llaves ed25519 (en el otro ordenador: ssh-keygen -t ed25519).\n");
	printf("    1) Pegarla aquí (la línea que empieza por «ssh-ed25519»)\n");
	printf("    2) Leerla de un archivo .pub de una memoria USB\n");
	printf("    3) Ahora no\n");
	for (;;) {
		char l[1200], linea[600];
		int e = elige(n_llaves ? "Escriba 1, 2 o 3 [3]: " : "Escriba 1, 2 o 3: ", 3, n_llaves ? 3 : 0);
		if (e < 0)
			goto corta;
		if (e == 3)
			break;
		if (e == 1) {
			if (pregunta("Pegue la llave y pulse Intro:\n", l, sizeof l))
				goto corta;
			if (!llave_valida(l, linea, sizeof linea)) {
				printf("  Esa no es una llave ed25519 buena. Mire que esté entera, en una sola línea.\n");
				continue;
			}
		} else {
			char lista[9][300], ru[300];
			int m = busca_pub(lista, 9), j;
			if (!m) {
				printf("  No encuentro archivos .pub en las memorias USB (en su raíz, ssh/ o .ssh/).\n");
				printf("  Ponga la memoria y vuelva a elegir 2, o escriba la ruta:\n");
				if (pregunta("Ruta del archivo (Intro: volver): ", ru, sizeof ru))
					goto corta;
				if (!ru[0])
					continue;
			} else {
				printf("  He encontrado:\n");
				for (j = 0; j < m; j++) {
					char vis[300];
					size_t z;
					/* (lo que no se imprime, «?»: nada de secuencias de la consola desde una memoria) */
					copia(vis, lista[j], sizeof vis);
					for (z = 0; vis[z]; z++)
						if ((unsigned char)vis[z] < 32 || vis[z] == 127)
							vis[z] = '?';
					printf("    %d) %s\n", j + 1, vis);
				}
				printf("    %d) Otra (escribir la ruta)\n", m + 1);
				j = elige("¿Cuál? ", m + 1, 0);
				if (j < 0)
					goto corta;
				if (j == m + 1) {
					if (pregunta("Ruta del archivo: ", ru, sizeof ru))
						goto corta;
				} else
					copia(ru, lista[j - 1], sizeof ru);
			}
			j = llave_de_archivo(ru, linea, sizeof linea);
			if (j <= 0) {
				printf("  %s\n", j < 0 ? "No puedo leer ese archivo." : "Ese archivo no tiene una llave ed25519 buena.");
				continue;
			}
		}
		r = pon_llave(cuenta, linea);
		if (r < 0) {
			printf("  No se puede guardar la llave: %s\n", strerror(errno));
			continue;
		}
		printf("  %s: %.60s...\n", r ? "Llave guardada" : "Esa llave ya estaba", linea);
		p_apunta("llave SSH de «%s»: %s", cuenta, r ? "nueva" : "ya estaba");
		n_llaves = cuantas_llaves(cuenta);
		r = si_no("¿Añadir otra llave?", 0);
		if (r < 0)
			goto corta;
		if (!r)
			break;
	}
	if (n_llaves) {
		printf("  Por SSH se puede entrar solo con llave (sin contraseña). Es lo más seguro.\n");
		r = si_no("¿Solo con llave?", 1);
		if (r < 0)
			goto corta;
		solo_llave = r;
	} else {
		printf("  Sin llave: por SSH se entrará con la contraseña.\n");
		solo_llave = 0;
	}
	/* (Claude 1, 23/12/2026) el 2FA del paso 2 es solo del Panel */
	if (!solo_llave)
		printf("  AVISO: SSH con contraseña NO lleva segundo factor: el 2FA del paso 2 es solo\n"
		       "  para el Panel, y por SSH se entrará con la contraseña sola. Lo más seguro es\n"
		       "  solo con llave (después: ADMIN SEGURIDAD pon sshd_contrasena=no).\n");

	/* ---- 4. el nombre y el dominio ---- */
	paso(4, "el nombre del equipo y el dominio (los dos, si quiere)");
	printf("  Intro sin nada: ninguno.\n");
	for (;;) {
		if (pregunta("Nombre del equipo (por ejemplo, servidor-casa): ", equipo, sizeof equipo))
			goto corta;
		for (i = 0; equipo[i]; i++)
			if (equipo[i] >= 'A' && equipo[i] <= 'Z')
				equipo[i] += 32;
		if (!equipo[0] || (nombre_valido(equipo, 63) && equipo[0] != '-' && !strchr(equipo, '_')))
			break;
		printf("  Solo letras sin acentos, cifras y «-» (sin espacios).\n");
	}
	for (;;) {
		if (pregunta("Dominio de la web (por ejemplo, ejemplo.es): ", dominio, sizeof dominio))
			goto corta;
		for (i = 0; dominio[i]; i++)
			if (dominio[i] >= 'A' && dominio[i] <= 'Z')
				dominio[i] += 32;
		if (!strncmp(dominio, "www.", 4))
			memmove(dominio, dominio + 4, strlen(dominio + 4) + 1);
		if (!dominio[0] || dominio_valido(dominio))
			break;
		printf("  Ese dominio no vale (por ejemplo: ejemplo.es o web.ejemplo.es).\n");
	}
	if (dominio[0]) {
		printf("  Se prepara la web de %s (nginx) y acme.sh para pedir su certificado.\n"
		       "  Hace falta que el dominio apunte a la IP de este servidor.\n", dominio);
		/* el Panel, también en panel.DOMINIO con Let's Encrypt (lo decidido el 07/12) */
		snprintf(t, sizeof t, "panel.%s", dominio);
		if (dominio_valido(t)) {
			printf("  El Panel lleva un certificado propio (el navegador avisa la primera vez).\n"
			       "  Con panel.%s puede llevar uno de Let's Encrypt, sin aviso.\n"
			       "  Hace falta que panel.%s apunte también a este servidor.\n", dominio, dominio);
			snprintf(t, sizeof t, "¿El Panel en panel.%s, con Let's Encrypt?", dominio);
			r = si_no(t, 0);
			if (r < 0)
				goto corta;
			panel_le = r;
		}
	}

	/* ---- 5. los paquetes ---- */
	paso(5, "los programas del servidor (vienen en el CD: sin Internet)");
	n_paq = lee_paquetes(P, 16);
	for (i = 0, r = 0; i < n_paq; i++)
		r += P[i].hay || P[i].instalado;
	if (!r) {
		printf("  Este sistema no trae paquetes del CD. Se instalan luego con ACTUALIZAR o en el Panel.\n");
	} else {
		printf("  Para cada uno, s (sí) o n (no). Intro: lo de [S] o [N].\n");
		for (i = 0; i < n_paq; i++) {
			struct paq *x = &P[i];
			int def;
			char q[300];
			if (!x->hay && !x->instalado)
				continue;
			if (x->instalado) {
				printf("  %s: ya está instalado.\n", x->nombre);
				x->quiere = 1;
				continue;
			}
			if (!strcmp(x->nombre, "acme"))
				continue;	/* (va con nginx) */
			def = !strcmp(x->nombre, "nginx") || !strcmp(x->nombre, "php");
			snprintf(q, sizeof q, "  %s %s, %s", x->nombre, x->version, para_que(x->nombre)[0] ? para_que(x->nombre) : x->desc);
			r = si_no(q, def);
			if (r < 0)
				goto corta;
			x->quiere = r;
		}
		{
			struct paq *ng = paq_de(P, n_paq, "nginx"), *ac = paq_de(P, n_paq, "acme"), *ph = paq_de(P, n_paq, "php");
			if (ng && ng->quiere && ac && (ac->hay || ac->instalado) && !ac->instalado) {
				ac->quiere = 1;
				printf("  acme va con nginx: hace falta para el certificado del Panel y el de la web.\n");
			}
			if (ph && ph->quiere && !(ng && ng->quiere))
				printf("  (PHP sin nginx no sirve webs: se instala igual.)\n");
		}
		for (i = 0; i < n_paq; i++) {
			struct paq *x = &P[i];
			if (!x->quiere || x->instalado)
				continue;
			printf("  Instalando %s... ", x->nombre);
			fflush(stdout);
			r = orden("ACTUALIZAR", "instala-cd", x->nombre, "--si", sal, sizeof sal, 900);
			if (r == 0) {
				printf("hecho.\n");
				x->instalado = 1;
				reiniciar = 1;
				p_apunta("paquete %s, instalado del CD", x->nombre);
			} else {
				printf("no se ha podido.\n  ACTUALIZAR dice: %s\n", ultima(sal));
				p_apunta("paquete %s: no se ha podido (%d): %s", x->nombre, r, ultima(sal));
			}
		}
	}
	{
		struct paq *ng = paq_de(P, n_paq, "nginx"), *ac = paq_de(P, n_paq, "acme");
		con_nginx = (ng && ng->instalado) || hay_prog("NGINX");
		if (con_nginx && !((ac && ac->instalado) || hay_prog("OPENSSL")))
			printf("  (Sin acme no hay OPENSSL para el certificado del Panel: se pone luego.)\n");
		if (panel_le && !(con_nginx && ((ac && ac->instalado) || hay_prog("BUSYBOX")))) {
			printf("  (Sin nginx y acme no se puede pedir el certificado de panel.%s:\n"
			       "   luego, en el Panel, Seguridad.)\n", dominio);
			panel_le = 0;
		}
	}

	/* ---- 6. el Panel ---- */
	paso(6, "desde dónde se abre el Panel (la web de administración)");
	printf("  El Panel va en el puerto %d, con contraseña y 2FA.\n", panel_puerto_publico());
	printf("    1) Solo por Tailscale (lo recomendado: desde Internet, el puerto ni contesta)\n");
	/* (VPS, 27/12/2026) sin Tailscale en marcha, la 1 deja el Panel sin abrirse desde fuera */
	printf("       (este equipo tiene que estar en su red de Tailscale: «ADMIN TAILSCALE conectar»)\n");
	printf("    2) Solo desde la red de casa (los ordenadores de su red; desde Internet, no)\n");
	printf("       (también si este servidor es una máquina virtual: VirtualBox, QEMU...)\n");
	printf("       (en un servidor alquilado en Internet, un VPS, NO: sus vecinos de red\n"
	       "        también contarían como «de casa»; ahí, la 1)\n");
	printf("    3) Desde cualquier sitio (Internet: con contraseña, 2FA y vetos)\n");
	r = elige("Escriba 1, 2 o 3 [1]: ", 3, 1);
	if (r < 0)
		goto corta;
	if (r == 2)
		desde = "local";
	if (r == 3) {
		printf("  El Panel quedará a la vista de todo Internet (con contraseña y 2FA).\n");
		if (pregunta("Para confirmarlo, escriba SI (en mayúsculas); otra cosa, solo Tailscale: ", t, sizeof t))
			goto corta;
		if (!strcmp(t, "SI") || !strcmp(t, "SÍ"))
			desde = "todos";
	}
	if (!con_nginx)
		printf("  Ojo: sin nginx, el Panel no se puede abrir (nginx va delante, con TLS).\n");

	/* ---- 7. el resumen, y hacerlo ---- */
	paso(7, "el resumen");
	printf("  Esto es lo que se hace ahora:\n");
	printf("   - SSH: %s.\n", solo_llave ? "solo con llave" : "con contraseña o con llave");
	if (dominio[0])
		printf("   - La web de %s, con nginx%s; los puertos 80 y 443, abiertos a Internet.\n", dominio,
		       paq_de(P, n_paq, "php") && paq_de(P, n_paq, "php")->instalado ? " y PHP" : "");
	printf("   - El Panel: %s.\n", desde_texto(desde));
	if (panel_le)
		printf("   - El Panel, también en panel.%s: se pide su certificado a Let's Encrypt.\n", dominio);
	printf("   - Se pone en marcha el Panel (y su ayudante, y las tareas programadas).\n");
	if (reiniciar)
		printf("   - Al acabar, el equipo se reinicia (para poner en marcha lo instalado).\n");
	r = si_no("¿Lo hago?", 1);
	if (r <= 0)
		goto corta;

	printf("\n");
	/* SSH */
	snprintf(t, sizeof t, "sshd_contrasena=%s", solo_llave ? "no" : "si");
	r = orden("SEGURIDAD", "pon", t, 0, sal, sizeof sal, 60);
	printf("  SSH, %s: %s\n", solo_llave ? "solo con llave" : "con contraseña o llave", r == 0 ? "hecho." : ultima(sal));
	if (r != 0)
		fallos++;
	/* el nombre y el dominio */
	{
		char e[600], re[300];
		int ne = snprintf(e, sizeof e, "# lo del equipo (la primera entrada; se cambia aquí o en el Panel)\nnombre=%s\ndominio=%s\n", equipo, dominio);
		snprintf(re, sizeof re, "%s/.hispa/equipo.txt", p_casa());
		if (escribe_archivo(re, e, ne, 0644) < 0) {
			printf("  El nombre y el dominio no se pueden guardar: %s\n", strerror(errno));
			fallos++;
		} else if (equipo[0]) {
			/* el núcleo lo toma de equipo.txt al montar la casa (al reiniciar); y ya, con sethostname */
			if (sethostname(equipo, strlen(equipo)) < 0 && !p_prueba())
				printf("  El equipo se llamará «%s» al reiniciar (ahora no se puede: %s).\n", equipo, strerror(errno));
			else
				printf("  El equipo se llama «%s».\n", equipo);
			p_apunta("el equipo se llama «%s»", equipo);
		}
	}
	if (dominio[0]) {
		struct paq *ph = paq_de(P, n_paq, "php");
		const char *kv[] = { 0, 0, "www=si", 0 };
		char a1[300];
		snprintf(a1, sizeof a1, "dominio=%s", dominio);
		kv[0] = a1;
		kv[1] = (ph && ph->instalado) || hay_prog("PHP-FPM") ? "php=si" : "php=no";
		carpeta_servicio("nginx", UID_WEB);
		carpeta_servicio("acme", UID_WEB);
		{
			char rw[600];
			snprintf(rw, sizeof rw, "%s/%s", p_webs(), dominio);
			if (existe(rw)) {
				printf("  La web de %s: ya estaba.\n", dominio);
			} else {
				accion(a_web_crea, &rr, kv);
				printf("  La web de %s: %s\n", dominio, rr.texto);
				accion_lib(&rr);
			}
		}
		r = cortafuegos_abre(80, "tcp", "todos", sal, sizeof sal);
		if (r == 0)
			r = cortafuegos_abre(443, "tcp", "todos", sal, sizeof sal);
		printf("  Los puertos 80 y 443 (la web), abiertos a Internet: %s\n", r == 0 ? "hecho." : ultima(sal));
		if (r != 0)
			fallos++;
		printf("  El certificado de %s, cuando el dominio apunte aquí: en el Panel, Webs, «Pedir certificado».\n", dominio);
	}
	/* el Panel */
	r = ayudante_desde(desde, t, sizeof t);
	printf("  El Panel, %s: %s\n", desde_texto(desde), r == 0 ? "hecho." : t);
	if (r != 0)
		fallos++;
	if (con_nginx)
		pendiente_pon("panel_nginx", "si");
	pendiente_pon("panel_dominio", panel_le ? dominio : 0);
	if (panel_le)
		printf("  El certificado de panel.%s (Let's Encrypt): se pide solo, en cuanto\n"
		       "  panel.%s apunte aquí (se prueba cada hora). Mientras, el propio.\n", dominio, dominio);
	{
		static const char *sv[] = { "panel-ayudante", "panel", "cron" };
		/* (con paquetes recién instalados, sin «lee»: sus programas no están en la
		 * unidad hasta reiniciar, y el gestor arrancaría nginx y php-fpm para
		 * nada, seis veces, hasta darlos por fallidos; al reiniciar los lee) */
		if (!reiniciar)
			gestor("lee", sal, sizeof sal);
		for (i = 0; i < 3; i++) {
			snprintf(t, sizeof t, "activa %s", sv[i]);
			r = gestor(t, sal, sizeof sal);
			p_apunta("SERVICIO activa %s: %s", sv[i], r == 0 ? "bien" : sal);
			if (r != 0) {
				printf("  «%s» no se pone en marcha: %s\n", sv[i], sal);
				fallos++;
			}
		}
		if (!fallos)
			printf("  El Panel, en marcha.\n");
	}
	/* [DeepSeek 3] con algo mal, sin marca: el Panel, parado otra vez, y se repite la próxima vez */
	if (fallos) {
		static const char *sv[] = { "cron", "panel", "panel-ayudante" };
		for (i = 0; i < 3; i++) {
			snprintf(t, sizeof t, "desactiva %s", sv[i]);
			gestor(t, sal, sizeof sal);
		}
		printf("\nAlgo no ha salido bien (%d cosa%s; lo de arriba). El Panel se queda parado.\n"
		       "La próxima vez que entre (o con «ADMIN PANEL primera») se repite la guía.\n", fallos, fallos == 1 ? "" : "s");
		p_apunta("la primera entrada guiada: %d fallos en el paso 7: sin marca", fallos);
		return 3;
	}
	/* la marca */
	{
		char f[40], m[1600];
		int nm;
		fecha(f, sizeof f);
		nm = snprintf(m, sizeof m,
			      "# Hispa-Servidor: la primera entrada guiada, hecha (no se vuelve a preguntar;\n"
			      "# para repetirla: ADMIN PANEL primera)\nhecha=%s\ncuenta=%s\nssh=%s\nllaves=%d\nequipo=%s\ndominio=%s\npanel=%s\npanel_dominio=%s%s\npaquetes=",
			      f, cuenta, solo_llave ? "solo-llave" : "contrasena", n_llaves, equipo, dominio, desde,
			      panel_le ? "panel." : "", panel_le ? dominio : "");
		for (i = 0; i < n_paq; i++)
			if (P[i].instalado)
				nm += snprintf(m + nm, sizeof m - nm, "%s ", P[i].nombre);
		nm += snprintf(m + nm, sizeof m - nm, "\n");
		if (escribe_archivo(ruta_marca(), m, nm, 0600) < 0)
			printf("  (No se puede guardar la marca: %s. La próxima vez se preguntará otra vez.)\n", strerror(errno));
	}
	p_apunta("la primera entrada guiada, hecha");

	printf("\n===============================================================\n");
	printf("Hecho. Hispa-Servidor está preparado.\n");
	printf("  Cuenta: %s.  SSH: %s (sin 2FA).\n", cuenta, solo_llave ? "solo con llave" : "con contraseña o llave");
	if (!solo_llave)
		printf("  AVISO: SSH con contraseña NO lleva segundo factor.\n");
	printf("  2FA: solo para el Panel (SSH y la consola no lo piden).\n");
	printf("  Panel: https://IP-DEL-SERVIDOR:%d/ (%s).\n", panel_puerto_publico(), desde_texto(desde));
	if (con_nginx)
		printf("  El Panel lleva un certificado propio: el navegador avisa la primera vez.\n"
		       "  Compare su huella (SHA-256) con la de «ADMIN PANEL huella» antes de seguir.\n"
		       "  (Desde otro ordenador, por SSH y sin ADMIN: ssh %s@IP-DEL-SERVIDOR PANEL huella)\n", cuenta);
	if (!strcmp(desde, "tunel"))
		printf("  Solo por Tailscale: si este equipo aún no está en su red, «ADMIN TAILSCALE conectar».\n");
	if (panel_le)
		printf("  Con el certificado de Let's Encrypt: https://panel.%s:%d/\n", dominio, panel_puerto_publico());
	if (dominio[0])
		printf("  Web: http://%s/\n", dominio);
	printf("\nTodo se puede cambiar después, en el Panel o con órdenes:\n");
	printf("  - el 2FA del Panel:     ADMIN PANEL 2fa %s   (Panel: Seguridad; solo el Panel)\n", cuenta);
	printf("  - las llaves SSH:       /casa/%s/.ssh/authorized_keys\n", cuenta);
	printf("  - SSH solo con llave:   ADMIN SEGURIDAD pon sshd_contrasena=no   (o =si)\n");
	printf("  - los paquetes:         ADMIN ACTUALIZAR instala-cd NOMBRE   (Panel: Actualizaciones)\n");
	printf("  - las webs y su certificado: Panel, Webs\n");
	printf("  - desde dónde, el Panel: ADMIN PANEL desde tunel   (o local, o todos; Panel: Seguridad)\n");
	printf("  - nginx delante del Panel: ADMIN PANEL nginx\n");
	printf("  - la huella del certificado del Panel: ADMIN PANEL huella\n");
	printf("  - el Panel en panel.DOMINIO (Let's Encrypt): Panel, Seguridad\n");
	printf("  - repetir esta guía:    ADMIN PANEL primera\n");
	if (reiniciar) {
		printf("\nAhora se reinicia el equipo, para poner en marcha lo instalado.\n");
		if (pregunta("Pulse Intro para reiniciar (o escriba «luego»): ", t, sizeof t) == 0 && strcasecmp(t, "luego")) {
			printf("Reiniciando...\n");
			fflush(stdout);
			p_apunta("se reinicia el equipo (lo instalado)");
			if (equipo_energia("reiniciar-equipo", sal, sizeof sal) != 0)
				printf("No se puede reiniciar: %s. Hágalo con «ADMIN SERVICIO reiniciar-equipo».\n", sal);
			else
				sleep(120);
		} else
			printf("Reinicie cuando quiera: «ADMIN SERVICIO reiniciar-equipo».\n");
	}
	fflush(stdout);
	return 0;

corta:
	printf("\n\nSe para aquí. No se ha abierto nada más.\n"
	       "Por SSH solo se entra con llave, y el Panel sigue parado.\n"
	       "La próxima vez que entre (o con «ADMIN PANEL primera») se sigue.\n");
	p_apunta("la primera entrada guiada, parada a medias");
	fflush(stdout);
	return 2;
}

/* ---- lo pendiente: al arrancar el ayudante ---- */
void ayudante_pendiente(void)
{
	resp rr;
	if (!pendiente_valor("panel_nginx", 0, 0))
		return;
	if (!hay_prog("NGINX") || !hay_prog("OPENSSL")) {
		p_apunta("pendiente: nginx delante del panel, cuando estén NGINX y OPENSSL (aún no)");
		return;
	}
	accion(a_panel_nginx, &rr, 0);
	p_apunta("pendiente: nginx delante del panel: %s (%s)", rr.estado, rr.texto);
	if (!strcmp(rr.estado, "bien"))
		pendiente_pon("panel_nginx", 0);
	accion_lib(&rr);
}

/* ---- lo pendiente que pide la red: el certificado de Let's Encrypt de
 * panel.DOMINIO (panel_dominio=DOMINIO). En el bucle del ayudante: la primera
 * vez al minuto de arrancar (la red, antes) y luego cada hora, hasta 24 veces
 * por arranque (Let's Encrypt deja 5 fallos por hora y nombre). Cuando sale
 * (panel_dom_acaba, también si se pide desde la web), se quita. ---- */
void ayudante_pendiente_tic(void)
{
	static int64_t proxima;
	static int veces;
	char dom[260], a1[300];
	const char *kv[2] = { a1, 0 };
	resp rr;
	int64_t ah = ahora_s();
	if (!proxima)
		proxima = ah + 60;
	if (ah < proxima || veces >= 24)
		return;
	proxima = ah + 3600;
	if (!pendiente_valor("panel_dominio", dom, sizeof dom))
		return;
	if (!dominio_valido(dom)) {
		pendiente_pon("panel_dominio", 0);
		return;
	}
	if (pendiente_valor("panel_nginx", 0, 0))
		return;		/* (antes, nginx delante del panel) */
	veces++;
	snprintf(a1, sizeof a1, "dominio=%s", dom);
	accion(a_panel_dominio, &rr, kv);
	p_apunta("pendiente: el certificado de panel.%s (Let's Encrypt), intento %d: %s (%s)", dom, veces, rr.estado, rr.texto);
	accion_lib(&rr);
}

/* ---- ADMIN PANEL nginx: nginx delante del panel, desde la consola ---- */
int primera_nginx(void)
{
	resp rr;
	int x;
	accion(a_panel_nginx, &rr, 0);
	printf("%s\n", rr.texto);
	x = strcmp(rr.estado, "bien") ? 1 : 0;
	accion_lib(&rr);
	return x;
}
