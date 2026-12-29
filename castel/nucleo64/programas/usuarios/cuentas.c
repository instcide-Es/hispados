/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/usuarios/cuentas.c - Hispa-64, etapa 13
 * (docs/64/HISPA-64.md, sección 31): las cuentas (cuentas.h). Argon2id con
 * monocypher 4 (terceros/monocypher); la sal, de getrandom. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <termios.h>
#include <unistd.h>
#include <sys/file.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include "monocypher.h"
#include "cuentas.h"

long cu_nucleo(long op, const char *nombre)
{
#ifdef CU_PRUEBA
	/* (las pruebas del anfitrión, usuarios/pruebas_usuarios.sh: solo al
	 * compilar, nunca en el de verdad) sin núcleo: la tabla no hace falta, la
	 * casa «está» y la de antes no se pasa */
	(void)nombre;
	if (op == 2) {
		errno = ENOSYS;
		return -1;
	}
	return 0;
#else
	return syscall(601, op, nombre);
#endif
}

void cu_borra(void *p, size_t n)
{
	crypto_wipe(p, n);
}

/* ---- la base ---- */
static char *campo(char **p)
{
	char *s = *p, *f = strchr(s, ':');

	if (f) {
		*f = 0;
		*p = f + 1;
	} else {
		*p = s + strlen(s);
	}
	return s;
}

int cu_lee(cu_usuario *u, int max)
{
	FILE *f = fopen(CU_BASE, "r");
	char l[512];
	int n = 0;

	if (!f)
		return -1;
	while (n < max && fgets(l, sizeof l, f)) {
		char *p = l, *nom, *uid, *adm, *vis, *cl;

		l[strcspn(l, "\r\n")] = 0;
		if (!l[0] || l[0] == '#')
			continue;
		nom = campo(&p);
		uid = campo(&p);
		adm = campo(&p);
		vis = campo(&p);
		cl = campo(&p);
		if (!cu_nombre_valido(nom) || atoi(uid) < CU_PRIMER_UID)
			continue;
		memset(&u[n], 0, sizeof u[n]);
		snprintf(u[n].nombre, sizeof u[n].nombre, "%s", nom);
		u[n].uid = (unsigned)atoi(uid);
		u[n].admin = atoi(adm) != 0;
		snprintf(u[n].visible, sizeof u[n].visible, "%s", vis[0] ? vis : nom);
		snprintf(u[n].clave, sizeof u[n].clave, "%s", cl);
		n++;
	}
	/* [vps, S-1] que no se pueda leer (una carpeta en su sitio, un fallo del
	 * disco) no es «sin cuentas»: -1 con su errno (nunca ENOENT) */
	if (ferror(f)) {
		int e = errno ? errno : EIO;
		fclose(f);
		errno = e == ENOENT ? EIO : e;
		return -1;
	}
	fclose(f);
	return n;
}

/* la base (con fsync) y la tabla del núcleo; 0 o -1. [E0] Solo desde
 * cu_cambia, con el cerrojo tomado y la base recién leída */
static int cu_escribe(const cu_usuario *u, int n)
{
	const char *nue = CU_BASE ".nue";
	FILE *f;
	int k, fd, bien;

	fd = open(nue, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (fd < 0)
		return -1;
	f = fdopen(fd, "w");
	if (!f) {
		close(fd);
		return -1;
	}
	fprintf(f, "# Hispa-64: las cuentas (nombre:uid:administrador:nombre visible:contraseña, en Argon2id). Con USUARIOS, no a mano.\n");
	for (k = 0; k < n; k++)
		fprintf(f, "%s:%u:%d:%s:%s\n", u[k].nombre, u[k].uid, u[k].admin ? 1 : 0, u[k].visible, u[k].clave);
	bien = fflush(f) == 0 && fsync(fd) == 0;
	if (fclose(f))
		bien = 0;
	if (!bien || rename(nue, CU_BASE)) {
		int e = errno;

		unlink(nue);
		errno = e;
		return -1;
	}
	cu_nucleo(1, NULL);
	return 0;
}

/* ---- [E0] el cerrojo de la base y cu_cambia ----
 * flock en usuarios.cerrojo (al lado de la base, en la carpeta que solo ve
 * uid 0; el núcleo de Hispa-64 lo tiene: candados64.cas). Lo toma quien va a
 * escribir la base, y solo mientras la lee otra vez, la cambia y la escribe
 * (milésimas): nunca mientras se pide una contraseña ni durante el Argon2id.
 * Quien solo lee no lo toma: la base se cambia con un rename y siempre se lee
 * una entera. Si no se puede tomar (no se abre, o flock da otro error), no se
 * sigue: falla cerrado. Anidable (cu_cambia dentro de un cu_cierra). */
static int cerr_fd = -1, cerr_n, cerr_ms = 20000;

void cu_paciencia(int ms)
{
	cerr_ms = ms < 0 ? 0 : ms;
}

int cu_cierra(void)
{
	int t = 0;

	if (cerr_n) {
		cerr_n++;
		return 0;
	}
	mkdir(CU_CASA "/.hispa", 0700);
	cerr_fd = open(CU_BASE ".cerrojo", O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (cerr_fd < 0)
		return -1;
#ifndef CU_MUTANTE_SIN_CERROJO	/* (el mutante de pruebas_usuarios.sh: sin flock, alguna prueba tiene que caer) */
	for (;;) {
		int e;

		if (flock(cerr_fd, LOCK_EX | LOCK_NB) == 0)
			break;
		e = errno;
		if ((e != EWOULDBLOCK && e != EAGAIN && e != EINTR) || t >= cerr_ms) {
			close(cerr_fd);
			cerr_fd = -1;
			errno = e == EINTR || e == EAGAIN ? EWOULDBLOCK : e;
			return -1;
		}
		usleep(50000);
		t += 50;
	}
#else
	(void)t;
#endif
	cerr_n = 1;
	return 0;
}

void cu_abre(void)
{
	if (!cerr_n || --cerr_n)
		return;
	if (cerr_fd >= 0)
		close(cerr_fd);		/* (al cerrarlo se suelta) */
	cerr_fd = -1;
}

int cu_cambia(cu_cambio f, void *dato)
{
	cu_usuario u[CU_MAX];
	int n, r, e = 0;

	if (cu_cierra() < 0)
		return errno == EWOULDBLOCK ? CU_MAL_OCUPADA : CU_MAL_ES;
	n = cu_lee(u, CU_MAX);
	if (n < 0) {
		r = CU_MAL_ES;
		e = errno;
	} else {
		r = f(u, &n, dato);
#ifdef CU_PRUEBA
		{
			/* (pruebas_usuarios.sh: una pausa entre leer y escribir, para
			 * que dos a la vez se pisen seguro si el cerrojo no estuviera) */
			const char *p = getenv("CU_PRUEBA_PAUSA_MS");

			if (p && atoi(p) > 0)
				usleep((useconds_t)atoi(p) * 1000);
		}
#endif
		if (r == 0 && cu_escribe(u, n) < 0) {
			r = CU_MAL_ES;
			e = errno;
		} else if (r < 0) {
			r = CU_MAL_ES;	/* (f solo devuelve 0 o más) */
			e = EINVAL;
		}
	}
	cu_borra(u, sizeof u);
	cu_abre();
	errno = e;
	return r;
}

const char *cu_porque(int r)
{
	switch (r) {
	case CU_MAL_OCUPADA:
		return "la base de cuentas está ocupada por otra orden (pruebe otra vez en un momento)";
	case CU_MAL_ES:
		return strerror(errno);
	}
	return "no se ha hecho";
}

int cu_busca(const cu_usuario *u, int n, const char *nombre)
{
	int k;

	for (k = 0; k < n; k++)
		if (!strcasecmp(u[k].nombre, nombre))
			return k;
	return -1;
}

int cu_busca_uid(const cu_usuario *u, int n, unsigned uid)
{
	int k;

	for (k = 0; k < n; k++)
		if (u[k].uid == uid)
			return k;
	return -1;
}

int cu_admins(const cu_usuario *u, int n)
{
	int k, a = 0;

	for (k = 0; k < n; k++)
		a += u[k].admin != 0;
	return a;
}

/* [etapa 13, U5] ¿puede ponerse su primera contraseña al entrar la cuenta k
 * (que no la tiene)? Una normal, sí; una de administrador, solo si ningún
 * otro administrador tiene contraseña (el primer usuario, al pasar la casa
 * de antes): si no, la tomaría el primero que llegara */
int cu_puede_poner(const cu_usuario *u, int n, int k)
{
	int j;

	if (k < 0 || k >= n || u[k].clave[0])
		return 0;
	if (!u[k].admin)
		return 1;
	for (j = 0; j < n; j++)
		if (j != k && u[j].admin && u[j].clave[0])
			return 0;
	return 1;
}

int cu_nombre_valido(const char *n)
{
	size_t k, l = strlen(n);

	if (l < 1 || l > 20 || n[0] < 'a' || n[0] > 'z')
		return 0;
	for (k = 0; k < l; k++)
		if (!((n[k] >= 'a' && n[k] <= 'z') || (n[k] >= '0' && n[k] <= '9') || n[k] == '-' || n[k] == '_'))
			return 0;
	/* (lo que ya es de la casa de todos) */
	return strcmp(n, "firmware") != 0;
}

/* lo mismo que Casa64.cuenta_de (el núcleo, al pasar la casa de antes) */
void cu_cuenta_de(const char *v, char *c)
{
	const unsigned char *s = (const unsigned char *)v;
	int n = 0;

	for (; *s && n < 20; s++) {
		unsigned x = *s, z = 0;

		if (x >= 'A' && x <= 'Z')
			z = x + 32;
		else if ((x >= 'a' && x <= 'z') || (x >= '0' && x <= '9') || x == '-' || x == '_')
			z = x;
		else if (x == 0xC3 && s[1]) {
			x = *++s | 0x20;
			if (x >= 0xA0 && x <= 0xA6) z = 'a';
			else if (x == 0xA7) z = 'c';
			else if (x >= 0xA8 && x <= 0xAB) z = 'e';
			else if (x >= 0xAC && x <= 0xAF) z = 'i';
			else if (x == 0xB1) z = 'n';
			else if ((x >= 0xB2 && x <= 0xB6) || x == 0xB8) z = 'o';
			else if (x >= 0xB9 && x <= 0xBC) z = 'u';
			else if (x == 0xBD || x == 0xBF) z = 'y';
		}
		if (z && (n > 0 || (z >= 'a' && z <= 'z')))
			c[n++] = (char)z;
	}
	c[n] = 0;
}

unsigned cu_uid_libre(const cu_usuario *u, int n)
{
	unsigned m = CU_PRIMER_UID - 1;
	int k;

	for (k = 0; k < n; k++)
		if (u[k].uid > m)
			m = u[k].uid;
	return m + 1;
}

int cu_crea_casa(const char *nombre)
{
	static const char *dentro[] = { "", "/Documentos", "/Descargas", "/.config" };
	char r[sizeof CU_CASA + 64];
	unsigned k;

	for (k = 0; k < sizeof dentro / sizeof dentro[0]; k++) {
		snprintf(r, sizeof r, CU_CASA "/%s%s", nombre, dentro[k]);
		if (mkdir(r, 0700) && errno != EEXIST)
			return -1;
	}
	return 0;
}

/* ---- Argon2id y el formato PHC ---- */
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static void b64(const unsigned char *d, size_t n, char *s)
{
	size_t i;
	unsigned v = 0;
	int bits = 0;

	for (i = 0; i < n; i++) {
		v = (v << 8) | d[i];
		bits += 8;
		while (bits >= 6) {
			*s++ = B64[(v >> (bits - 6)) & 63];
			bits -= 6;
		}
	}
	if (bits)
		*s++ = B64[(v << (6 - bits)) & 63];
	*s = 0;
}

/* cuántos octetos, o -1 */
static int de_b64(const char *s, size_t l, unsigned char *d, size_t cabe)
{
	size_t i, n = 0;
	unsigned v = 0;
	int bits = 0;

	for (i = 0; i < l; i++) {
		const char *p = strchr(B64, s[i]);

		if (!p || !s[i])
			return -1;
		v = (v << 6) | (unsigned)(p - B64);
		bits += 6;
		if (bits >= 8) {
			if (n >= cabe)
				return -1;
			d[n++] = (unsigned char)(v >> (bits - 8));
			bits -= 8;
		}
	}
	return (int)n;
}

static int argon2id(unsigned char *h, unsigned hl, const char *clave, const unsigned char *sal, unsigned sl,
		    unsigned m, unsigned t, unsigned p, const crypto_argon2_extras *ex)
{
	crypto_argon2_config c;
	crypto_argon2_inputs in;
	void *w = malloc((size_t)m * 1024);

	if (!w)
		return -1;
	c.algorithm = CRYPTO_ARGON2_ID;
	c.nb_blocks = m;
	c.nb_passes = t;
	c.nb_lanes = p;
	in.pass = (const unsigned char *)clave;
	in.pass_size = (unsigned)strlen(clave);
	in.salt = sal;
	in.salt_size = sl;
	crypto_argon2(h, hl, w, c, in, ex ? *ex : crypto_argon2_no_extras);
	cu_borra(w, (size_t)m * 1024);
	free(w);
	return 0;
}

int cu_hash(const char *clave, char *phc, size_t cabe)
{
	unsigned char sal[16], h[32];
	char s64[32], h64[48];

	if (getrandom(sal, sizeof sal, 0) != (ssize_t)sizeof sal)
		return -1;
	if (argon2id(h, sizeof h, clave, sal, sizeof sal, CU_ARGON2_M, CU_ARGON2_T, CU_ARGON2_P, NULL))
		return -1;
	b64(sal, sizeof sal, s64);
	b64(h, sizeof h, h64);
	snprintf(phc, cabe, "$argon2id$v=19$m=%u,t=%u,p=%u$%s$%s", CU_ARGON2_M, CU_ARGON2_T, CU_ARGON2_P, s64, h64);
	cu_borra(h, sizeof h);
	return 0;
}

int cu_comprueba(const char *clave, const char *phc)
{
	unsigned m, t, p;
	unsigned char sal[64], h[32], esperado[32];
	const char *s, *e;
	int sl, hl, r;

	if (!phc || strncmp(phc, "$argon2id$v=19$", 15))
		return phc && phc[0] ? -1 : 0;
	if (sscanf(phc + 15, "m=%u,t=%u,p=%u$", &m, &t, &p) != 3)
		return -1;
	/* (unos límites, para que una base cambiada no se coma la memoria) */
	if (p < 1 || p > 8 || m < 8 * p || m > 1048576 || t < 1 || t > 20)
		return -1;
	s = strchr(phc + 15, '$');
	if (!s)
		return -1;
	s++;
	e = strchr(s, '$');
	if (!e)
		return -1;
	sl = de_b64(s, (size_t)(e - s), sal, sizeof sal);
	hl = de_b64(e + 1, strlen(e + 1), esperado, sizeof esperado);
	if (sl < 8 || hl != 32)
		return -1;
	if (argon2id(h, 32, clave, sal, (unsigned)sl, m, t, p, NULL))
		return -1;
	r = crypto_verify32(h, esperado) == 0;
	cu_borra(h, sizeof h);
	return r;
}

/* RFC 9106, 5.3: Argon2id, m=32, t=3, p=4, la contraseña 32 x 01, la sal 16
 * x 02, el secreto 8 x 03 y los datos 12 x 04 */
int cu_prueba_argon2(char *hex65)
{
	static const char norma[] = "0d640df58d78766c08c037a34a8b53c9d01ef0452d75b65eb52520e96b01e659";
	unsigned char pw[33], sal[16], sec[8], ad[12], h[32];
	crypto_argon2_extras ex;
	int k;

	memset(pw, 1, 32);
	pw[32] = 0;
	memset(sal, 2, sizeof sal);
	memset(sec, 3, sizeof sec);
	memset(ad, 4, sizeof ad);
	ex.key = sec;
	ex.key_size = sizeof sec;
	ex.ad = ad;
	ex.ad_size = sizeof ad;
	if (argon2id(h, 32, (const char *)pw, sal, sizeof sal, 32, 3, 4, &ex))
		return 0;
	for (k = 0; k < 32; k++)
		sprintf(hex65 + 2 * k, "%02x", h[k]);
	return strcmp(hex65, norma) == 0;
}

/* ---- entrar ---- */
int cu_entra(const cu_usuario *u)
{
	gid_t g[2];
	int n = 0;
	char casa[64];

	g[n++] = u->uid;
	if (u->admin)
		g[n++] = CU_GRUPO_ADMIN;
	if (setgroups((size_t)n, g) || setresgid(u->uid, u->uid, u->uid) || setresuid(u->uid, u->uid, u->uid))
		return -1;
	if (getuid() != u->uid || geteuid() != u->uid || getegid() != u->uid)
		return -1;
	snprintf(casa, sizeof casa, "/casa/%s", u->nombre);
	setenv("HOME", casa, 1);
	setenv("USER", u->nombre, 1);
	setenv("LOGNAME", u->nombre, 1);
	if (chdir(casa))
		chdir("/");
	return 0;
}

int cu_lee_linea(const char *pregunta, char *d, size_t cabe)
{
	if (pregunta) {
		fputs(pregunta, stdout);
		fflush(stdout);
	}
	if (!fgets(d, (int)cabe, stdin))
		return -1;
	d[strcspn(d, "\r\n")] = 0;
	return 0;
}

int cu_lee_clave(const char *pregunta, char *d, size_t cabe)
{
	struct termios t, sin;
	int tty = tcgetattr(0, &t) == 0, r;

	if (tty) {
		sin = t;
		sin.c_lflag &= ~(tcflag_t)ECHO;
		tcsetattr(0, TCSANOW, &sin);
	}
	r = cu_lee_linea(pregunta, d, cabe);
	if (tty) {
		tcsetattr(0, TCSANOW, &t);
		fputs("\n", stdout);
		fflush(stdout);
	}
	return r;
}
