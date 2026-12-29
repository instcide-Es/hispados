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
#include <time.h>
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

/* [E0-b] ¿vale de nombre visible? De 1 a 63 octetos de UTF-8 entero (sin
 * formas de más, sin sustitutos, hasta U+10FFFF), con algo que no sea un
 * espacio, y sin lo que rompe la base o engaña al enseñarlo: caracteres de
 * control (los de antes de U+0020, U+007F y los de U+0080 a U+009F), «:» (el
 * separador de los campos), los saltos de línea de Unicode (U+2028 y U+2029)
 * y las órdenes y marcas de sentido de la escritura y lo que no se ve (U+061C,
 * U+200B a U+200F, U+202A a U+202E, U+2060 a U+2069, U+FEFF). Los espacios de
 * Unicode (U+00A0, U+3000...) valen, pero no un nombre hecho solo de ellos */
int cu_visible_valido(const char *v)
{
	const unsigned char *s = (const unsigned char *)v;
	size_t l = strlen(v), i = 0;
	int algo = 0;

	if (l < 1 || l > sizeof ((cu_usuario *)0)->visible - 1)
		return 0;
	while (i < l) {
		unsigned c = s[i], x, min;
		int mas, k;

		if (c < 0x80) {
			mas = 0;
			x = c;
			min = 0;
		} else if (c >= 0xC2 && c <= 0xDF) {
			mas = 1;
			x = c & 0x1F;
			min = 0x80;
		} else if (c >= 0xE0 && c <= 0xEF) {
			mas = 2;
			x = c & 0x0F;
			min = 0x800;
		} else if (c >= 0xF0 && c <= 0xF4) {
			mas = 3;
			x = c & 0x07;
			min = 0x10000;
		} else {
			return 0;
		}
		if (mas && i + (size_t)mas >= l)
			return 0;	/* (cortado) */
		for (k = 1; k <= mas; k++) {
			if ((s[i + k] & 0xC0) != 0x80)
				return 0;
			x = (x << 6) | (s[i + k] & 0x3F);
		}
		if (x < min || x > 0x10FFFF || (x >= 0xD800 && x <= 0xDFFF))
			return 0;
		if (x < 0x20 || (x >= 0x7F && x <= 0x9F) || x == ':' || x == 0x2028 || x == 0x2029 || (x >= 0x202A && x <= 0x202E) || (x >= 0x2060 && x <= 0x2069)
		    || x == 0x061C || (x >= 0x200B && x <= 0x200F) || x == 0xFEFF)
			return 0;
		if (x != ' ' && x != 0xA0 && x != 0x1680 && !(x >= 0x2000 && x <= 0x200A) && x != 0x202F && x != 0x205F && x != 0x3000)
			algo = 1;
		i += (size_t)mas + 1;
	}
	return algo;
}

/* [E0-1] ¿hay cuentas? Tres casos (cuentas.h) */
static void carpeta_al_disco(const char *ruta);

/* [cuentas E0] la marca «aquí hubo cuentas» (CU_HUBO), si no está: 0 o -1 */
static int hubo_pon(void)
{
	static const char t[] = "Hispa-64: aquí hubo cuentas. Si /casa/.hispa/usuarios desaparece, con esta marca no se entra sin contraseña.\n";
	struct stat st;
	int fd, bien;

	if (lstat(CU_HUBO, &st) == 0)
		return 0;
	if (errno != ENOENT)
		return -1;
	fd = open(CU_HUBO, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (fd < 0)
		return errno == EEXIST ? 0 : -1;
	/* (lo que cuenta es que esté, no lo que diga: si escribir falla, se queda
	 * —otro que llegue a la vez ya la ha visto puesta— y se dice que ha ido mal) */
	bien = write(fd, t, sizeof t - 1) == (ssize_t)(sizeof t - 1) && fsync(fd) == 0;
	if (close(fd))
		bien = 0;
	carpeta_al_disco(CU_HUBO);
	return bien ? 0 : -1;
}

int cu_hay(cu_usuario *u, int max, cu_leida *e)
{
	cu_leida x;
	struct stat st;
	int n, er;

	errno = 0;
	n = cu_lee_e(u, max, &x);
	er = errno;
	if (n < 0 && er == ENOENT && lstat(CU_BASE, &st) < 0 && errno == ENOENT) {
		/* (sin cuentas de verdad: ni el archivo, ni nada que se llame así, ni
		 * la marca de que las hubo: con ella, la base ha desaparecido) */
		if (e)
			*e = x;
		if (lstat(CU_HUBO, &st) == 0 || errno != ENOENT) {
			errno = ENOENT;
			return CU_MAL_ROTA;
		}
		return 0;
	}
	/* (hay algo donde la base, con cuentas o dañado: aquí hay o hubo cuentas.
	 * A una base de antes de la marca se le pone ahora, también si está
	 * dañada —que quitar el archivo roto para arreglarlo no la deje en «sin
	 * cuentas»—; quien entra y quien abre la pantalla de entrada son uid 0.
	 * Si no se puede, queda dicho en marca_mal) */
	if (hubo_pon() < 0)
		x.marca_mal = errno ? errno : EIO;
	if (e)
		*e = x;
	if (n >= 1)
		return n;
	errno = n < 0 ? (er && er != ENOENT ? er : EIO) : 0;
	return CU_MAL_ROTA;
}

const char *cu_hay_porque(const cu_leida *e, int err, char *t, size_t cabe)
{
	if (err == ENOENT)
		snprintf(t, cabe, "el archivo ha desaparecido, y aquí hubo cuentas (queda la marca " CU_HUBO ")");
	else if (err)
		snprintf(t, cabe, "no se puede leer (%s)", strerror(err));
	else if (e && e->raras)
		snprintf(t, cabe, "no da ninguna cuenta y tiene %d línea%s que no se entiende%s (la primera, la %d)", e->raras, e->raras == 1 ? "" : "s", e->raras == 1 ? "" : "n",
			 e->linea_rara);
	else
		snprintf(t, cabe, "el archivo existe pero no tiene ninguna cuenta");
	return t;
}

const char *cu_aviso_tocada(const cu_leida *e, char *t, size_t cabe)
{
	if (!e || cu_entera(e))
		return NULL;
	if (e->raras)
		snprintf(t, cabe, "la base de cuentas tiene %d línea%s que no se entiende%s (la primera, la %d)%s: alguien la ha tocado o está dañada; hasta arreglarla no se puede cambiar",
			 e->raras, e->raras == 1 ? "" : "s", e->raras == 1 ? "" : "n", e->linea_rara, e->sobran ? " y más cuentas de las que caben" : "");
	else
		snprintf(t, cabe, "la base de cuentas tiene %d cuenta%s más de las que caben (%d): esas no entran; hasta arreglarla no se puede cambiar", e->sobran,
			 e->sobran == 1 ? "" : "s", CU_MAX);
	return t;
}

/* [E0-b] ¿vale para el campo de la contraseña? Vacía, o un PHC que cabe en su
 * campo: empieza por «$» y solo lleva lo de un PHC (ni «:» ni nada raro) */
int cu_clave_valida(const char *phc)
{
	size_t l = strlen(phc);

	if (!l)
		return 1;
	if (l > sizeof ((cu_usuario *)0)->clave - 1 || phc[0] != '$')
		return 0;
	return strspn(phc, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789$=,+/.-") == l;
}

/* el uid de una línea: solo cifras, de CU_PRIMER_UID a CU_TOPE_UID - 1; 0 si no */
static unsigned uid_de(const char *t)
{
	size_t l = strlen(t);

	if (l < 1 || l > 5 || t[0] == '0' || strspn(t, "0123456789") != l)
		return 0;
	return (unsigned)atoi(t) >= CU_PRIMER_UID && (unsigned)atoi(t) < CU_TOPE_UID ? (unsigned)atoi(t) : 0;
}

int cu_lee(cu_usuario *u, int max)
{
	return cu_lee_e(u, max, NULL);
}

/* [E0-b] Una línea es una cuenta solo si tiene sus cinco campos justos y
 * valen: el nombre (cu_nombre_valido), el uid (solo cifras, de 1000 a 59999,
 * lo que entiende el núcleo), administrador «0» o «1», y la contraseña vacía
 * o un PHC; y si ni su nombre ni su uid han salido ya. Lo demás que no sea un
 * comentario ni una línea vacía es una línea RARA: no da cuenta (antes un uid
 * «1012x» valía, una cuenta repetida o con el uid de otra también, a una
 * línea sin el campo de la contraseña se le daba una cuenta «sin contraseña»,
 * un retorno de carro cortaba la línea ahí —y la cuenta se quedaba «sin
 * contraseña»— y el trozo que sobraba de una línea de más de 511 octetos se
 * leía como otra línea). Las raras y las que no caben se cuentan en «e»: quien
 * va a escribir, o a hacer algo sin vuelta atrás, tiene que saber que no lo
 * ha leído todo. Un nombre visible que no vale (cu_visible_valido: de una base
 * de antes) no quita la cuenta: se lee como el nombre de la cuenta. */
int cu_lee_e(cu_usuario *u, int max, cu_leida *e)
{
	FILE *f = fopen(CU_BASE, "re");
	char *l = NULL;
	size_t cabe = 0;
	ssize_t ll;
	int n = 0, nl = 0, k;
	cu_leida x = { 0, 0, 0, 0 };

	if (e)
		*e = x;
	if (!f)
		return -1;
	errno = 0;
	while ((ll = getline(&l, &cabe, f)) >= 0) {
		char *c[5], *p = l;
		unsigned uid;
		int rara = 0;

		nl++;
		if (ll > 0 && l[ll - 1] == '\n')
			l[--ll] = 0;
		if (ll > 0 && l[ll - 1] == '\r')
			l[--ll] = 0;
		if (!ll || l[0] == '#') {
			/* (un comentario o una línea vacía; con un octeto 0 dentro, rara) */
			if (memchr(l, 0, (size_t)ll))
				goto es_rara;
			continue;
		}
		if (ll > 511 || memchr(l, 0, (size_t)ll))
			goto es_rara;
		for (k = 0; k < 5; k++) {
			c[k] = p;
			p = strchr(p, ':');
			if (k < 4) {
				if (!p)
					goto es_rara;
				*p++ = 0;
			} else if (p) {
				goto es_rara;	/* (un campo de más) */
			}
		}
		uid = uid_de(c[1]);
		if (!cu_nombre_valido(c[0]) || !uid || (strcmp(c[2], "0") && strcmp(c[2], "1")) || !cu_clave_valida(c[4]))
			goto es_rara;
		/* (repetidas: entre las leídas; las que no han cabido no se guardan,
		 * pero con «sobran» la base ya no cuenta como entera) */
		for (k = 0; k < n; k++)
			if (!strcmp(u[k].nombre, c[0]) || u[k].uid == uid)
				rara = 1;
		if (rara)
			goto es_rara;
		if (n >= max) {
			x.sobran++;
			continue;
		}
		memset(&u[n], 0, sizeof u[n]);
		snprintf(u[n].nombre, sizeof u[n].nombre, "%s", c[0]);
		u[n].uid = uid;
		u[n].admin = c[2][0] == '1';
		snprintf(u[n].visible, sizeof u[n].visible, "%s", cu_visible_valido(c[3]) ? c[3] : c[0]);
		snprintf(u[n].clave, sizeof u[n].clave, "%s", c[4]);
		n++;
		continue;
es_rara:
		if (!x.raras++)
			x.linea_rara = nl;
	}
	/* [vps, S-1] que no se pueda leer (una carpeta en su sitio, un fallo del
	 * disco) no es «sin cuentas»: -1 con su errno (nunca ENOENT) */
	if (ferror(f)) {
		int er = errno ? errno : EIO;

		free(l);
		fclose(f);
		errno = er == ENOENT ? EIO : er;
		return -1;
	}
	free(l);
	fclose(f);
	if (e)
		*e = x;
	return n;
}

/* [E0-b] ¿se puede escribir esta base sin romper su formato? Cada cuenta con
 * su nombre, su uid, su nombre visible y su contraseña como tienen que ser,
 * sin nombres ni uid repetidos, de 1 a CU_MAX, y con un administrador */
static int cu_vale(const cu_usuario *u, int n)
{
	int k, j;

#ifdef CU_MUTANTE_SIN_DEFENSA	/* (el mutante de pruebas_usuarios.sh: sin esto, alguna prueba tiene que caer) */
	return n >= 0 && u;
#endif
	if (n < 1 || n > CU_MAX || cu_admins(u, n) < 1)
		return 0;
	for (k = 0; k < n; k++) {
		if (!memchr(u[k].nombre, 0, sizeof u[k].nombre) || !memchr(u[k].visible, 0, sizeof u[k].visible) || !memchr(u[k].clave, 0, sizeof u[k].clave))
			return 0;
		if (!cu_nombre_valido(u[k].nombre) || u[k].uid < CU_PRIMER_UID || u[k].uid >= CU_TOPE_UID || !cu_visible_valido(u[k].visible) || !cu_clave_valida(u[k].clave))
			return 0;
		for (j = 0; j < k; j++)
			if (!strcmp(u[j].nombre, u[k].nombre) || u[j].uid == u[k].uid)
				return 0;
	}
	return 1;
}

/* la base (con fsync) y la tabla del núcleo; 0 o -1. [E0] Solo desde
 * cu_cambia, con el cerrojo tomado y la base recién leída */
/* tras un rename, la carpeta al disco: sin esto, con un corte de luz podía
 * volver el archivo de antes (una cuenta borrada, o el 2FA que se acababa de
 * quitar). Si el sistema de archivos no lo sabe hacer, no es un error */
static void carpeta_al_disco(const char *ruta)
{
	char c[sizeof CU_CASA + 64];
	const char *b = strrchr(ruta, '/');
	int fd;

	if (!b || (size_t)(b - ruta) >= sizeof c)
		return;
	memcpy(c, ruta, (size_t)(b - ruta));
	c[b - ruta] = 0;
	fd = open(c, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd >= 0) {
		fsync(fd);
		close(fd);
	}
}

static int cu_escribe(const cu_usuario *u, int n)
{
	const char *nue = CU_BASE ".nue";
	FILE *f;
	int k, fd, bien;

	/* [E0-b] la defensa de fondo: pase lo que pase más arriba, a la base no
	 * llega nada que rompa su formato */
	if (!cu_vale(u, n)) {
		errno = EINVAL;
		return -1;
	}
	/* [cuentas E0] antes que la base, la marca de que aquí hay cuentas: si no
	 * se puede poner, no se escribe */
	if (hubo_pon() < 0)
		return -1;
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
	carpeta_al_disco(CU_BASE);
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
	struct timespec t0, t1;

	if (cerr_n) {
		cerr_n++;
		return 0;
	}
	mkdir(CU_CASA "/.hispa", 0700);
	cerr_fd = open(CU_BASE ".cerrojo", O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (cerr_fd < 0)
		return -1;
	clock_gettime(CLOCK_MONOTONIC, &t0);
#ifndef CU_MUTANTE_SIN_CERROJO	/* (el mutante de pruebas_usuarios.sh: sin flock, alguna prueba tiene que caer) */
	for (;;) {
		int e;

		if (flock(cerr_fd, LOCK_EX | LOCK_NB) == 0)
			break;
		e = errno;
		/* (el plazo, por el reloj: un usleep cortado por una señal no lo acorta) */
		clock_gettime(CLOCK_MONOTONIC, &t1);
		if ((e != EWOULDBLOCK && e != EAGAIN && e != EINTR) || (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000 >= cerr_ms) {
			close(cerr_fd);
			cerr_fd = -1;
			errno = e == EINTR || e == EAGAIN ? EWOULDBLOCK : e;
			return -1;
		}
		usleep(50000);
	}
#else
	(void)t1;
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

static cu_leida rota;	/* (la última que no se leyó entera, para cu_porque) */

int cu_cambia(cu_cambio f, void *dato)
{
	cu_usuario u[CU_MAX];
	cu_leida le;
	int n, r, e = 0;

	if (cu_cierra() < 0)
		return errno == EWOULDBLOCK ? CU_MAL_OCUPADA : CU_MAL_ES;
	n = cu_lee_e(u, CU_MAX, &le);
	if (n < 0) {
		r = CU_MAL_ES;
		e = errno;
	} else if (!cu_entera(&le)) {
		/* [E0-b] no se ha leído entera: al escribirla se perdería lo no leído */
		r = CU_MAL_ROTA;
		rota = le;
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
		if (r == 0 && !cu_vale(u, n)) {
			r = CU_MAL_CAMPO;
		} else if (r == 0 && cu_escribe(u, n) < 0) {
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
	static char t[240];

	switch (r) {
	case CU_MAL_ROTA:
		if (rota.raras)
			snprintf(t, sizeof t, "la base de cuentas tiene %d línea%s que no se entiende%s (la %d): no se escribe, se perdería; arréglela a mano, como uid 0 (" CU_BASE ")",
				 rota.raras, rota.raras == 1 ? "" : "s", rota.raras == 1 ? "" : "n", rota.linea_rara);
		else
			snprintf(t, sizeof t, "la base de cuentas tiene %d cuentas y solo caben %d: no se escribe, se perderían las que sobran", CU_MAX + rota.sobran, CU_MAX);
		return t;
	case CU_MAL_CAMPO:
		return "algún dato de una cuenta no vale para la base (el nombre, el uid, el nombre visible o la contraseña), o no quedaría ningún administrador: no se escribe";
	case CU_MAL_OCUPADA:
		return "la base de cuentas está ocupada por otra orden (pruebe otra vez en un momento)";
	case CU_MAL_ES:
		return strerror(errno);
	}
	return "no se ha hecho";
}

/* ---- [E0-c] lo que cuelga del nombre de una cuenta ----
 * El Panel guarda por NOMBRE de cuenta, al lado de la base (CARPETA/panel):
 *   2fa.txt         «cuenta:SECRETO:paso:códigos» y «alta:cuenta:hasta:hash»
 *   conocidas.txt   «cuenta ip»
 * (servidor/panel/ayudante.c; si cambian allí, aquí también). Va aquí, y no en
 * el Panel, porque quien crea las cuentas (USUARIOS, ENTRAR) tiene que poder
 * limpiarlo en el mismo cambio y con el mismo cerrojo, esté o no el Panel. */
static int nombre_de_antes(const char *n)
{
	size_t l = strlen(n);

	/* (lo que el Panel admite como nombre: también las cuentas que ya no valdrían) */
	return l >= 1 && l <= 23 && strspn(n, "abcdefghijklmnopqrstuvwxyz0123456789-_") == l;
}

/* ¿es de «nombre» esta línea (acabada en 0)? en 2fa.txt (dosfa) o en conocidas.txt */
static int linea_de(const char *l, const char *nombre, int dosfa)
{
	size_t n = strlen(nombre);

	if (!dosfa)
		return !strncmp(l, nombre, n) && l[n] == ' ';
	if (!strncmp(l, "alta:", 5)) {
		const char *c = l + 5, *f = strchr(c, ':');
		char t[64];

		/* (más largo que un nombre y que un secreto: ni lo uno ni lo otro) */
		if (!f || (size_t)(f - c) >= sizeof t)
			return 0;
		memcpy(t, c, (size_t)(f - c));
		t[f - c] = 0;
		/* (un código de alta lleva el nombre de la cuenta; la línea del 2FA de
		 * una cuenta que se llamara «alta» lleva ahí su secreto, en base32) */
		if (nombre_de_antes(t))
			return !strcmp(t, nombre);
		return !strcmp(nombre, "alta");
	}
	return !strncmp(l, nombre, n) && l[n] == ':';
}

/* quita de un archivo las líneas de «nombre»; cuántas, o -1 */
static int quita_lineas(const char *ruta, const char *nombre, int dosfa)
{
	char nue[400], *t, *q, *l, *fin;
	struct stat st;
	FILE *f;
	size_t n, k = 0;
	int quitadas = 0, fd, bien;

	fd = open(ruta, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
	if (fd < 0)
		return errno == ENOENT ? 0 : -1;
	if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode) || st.st_size > (1 << 20)) {
		close(fd);
		errno = EFBIG;
		return -1;
	}
	n = (size_t)st.st_size;
	t = malloc(2 * n + 2);
	if (!t) {
		close(fd);
		return -1;
	}
	q = t + n + 1;
	while (k < n) {
		ssize_t r = read(fd, t + k, n - k);

		if (r <= 0)
			break;
		k += (size_t)r;
	}
	close(fd);
	if (k != n) {
		free(t);
		errno = EIO;
		return -1;
	}
	t[n] = 0;
	k = 0;
	for (l = t; l < t + n; l = fin + 1) {
		size_t ll;

		fin = memchr(l, '\n', (size_t)(t + n - l));
		if (!fin)
			fin = t + n;
		ll = (size_t)(fin - l);
		*fin = 0;
		if (linea_de(l, nombre, dosfa)) {
			quitadas++;
			cu_borra(l, ll);
			continue;
		}
		memcpy(q + k, l, ll);
		k += ll;
		q[k++] = '\n';
	}
	if (!quitadas) {
		cu_borra(t, 2 * n + 2);
		free(t);
		return 0;
	}
	snprintf(nue, sizeof nue, "%s.nue", ruta);
	unlink(nue);
	fd = open(nue, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
	f = fd >= 0 ? fdopen(fd, "w") : NULL;
	if (!f) {
		if (fd >= 0)
			close(fd);
		cu_borra(t, 2 * n + 2);
		free(t);
		return -1;
	}
	bien = fwrite(q, 1, k, f) == k && fflush(f) == 0 && fsync(fd) == 0;
	if (fclose(f))
		bien = 0;
	cu_borra(t, 2 * n + 2);
	free(t);
	if (!bien || rename(nue, ruta)) {
		int e = errno;

		unlink(nue);
		errno = e;
		return -1;
	}
	carpeta_al_disco(ruta);
	return quitadas;
}

int cu_olvida(const char *nombre)
{
	static const struct {
		const char *archivo;
		int dosfa;
	} cuelga[] = { { "2fa.txt", 1 }, { "conocidas.txt", 0 } };
	char dir[300], r[340], *b;
	unsigned k;
	int total = 0, x, e = 0;

	if (!nombre_de_antes(nombre)) {
		errno = EINVAL;
		return -1;
	}
	snprintf(dir, sizeof dir, "%s", CU_BASE);
	b = strrchr(dir, '/');
	if (!b) {
		errno = EINVAL;
		return -1;
	}
	*b = 0;
	if (cu_cierra() < 0)
		return -1;
	for (k = 0; k < sizeof cuelga / sizeof cuelga[0]; k++) {
		snprintf(r, sizeof r, "%s/panel/%s", dir, cuelga[k].archivo);
		x = quita_lineas(r, nombre, cuelga[k].dosfa);
		if (x < 0) {
			total = -1;
			e = errno;
			break;
		}
		total += x;
	}
	cu_abre();
	errno = e;
	return total;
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

int cu_nombre_reservado(const char *n)
{
	return !strcmp(n, "alta");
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

/* [E0-4] el último uid dado (usuarios.uid): 0 si no hay o no se entiende. En
 * *mal (si se pide): 0 si se entiende o no lo hay; si está pero no se puede
 * leer, su errno; y EINVAL si lo que trae no es un uid */
static unsigned uid_ultimo(int *mal)
{
	char t[32];
	FILE *f = fopen(CU_BASE ".uid", "re");
	unsigned v = 0;
	int m = 0;

	if (!f)
		m = errno == ENOENT ? 0 : errno ? errno : EIO;
	else {
		errno = 0;
		if (fgets(t, sizeof t, f)) {
			t[strcspn(t, "\r\n")] = 0;
			v = uid_de(t);
			if (!v)
				m = EINVAL;
		} else
			m = ferror(f) ? (errno ? errno : EIO) : EINVAL;
		fclose(f);
	}
	if (mal)
		*mal = m;
	return v;
}

int cu_uid_contador(char *t, size_t cabe)
{
	int mal = 0;

	uid_ultimo(&mal);
	if (!mal)
		return 0;
	if (mal == EINVAL)
		snprintf(t, cabe, "el contador de uid (" CU_BASE ".uid) no trae un uid: se cuenta desde el mayor de la base, y el uid de una cuenta borrada antes podría darse otra vez");
	else
		snprintf(t, cabe, "el contador de uid (" CU_BASE ".uid) no se puede leer (%s): se cuenta desde el mayor de la base, y el uid de una cuenta borrada antes podría darse otra vez",
			 strerror(mal));
	return -1;
}

int cu_uid_apunta(unsigned uid)
{
	const char *nue = CU_BASE ".uid.nue";
	char t[32];
	int fd, n, bien;

	if (uid < CU_PRIMER_UID || uid >= CU_TOPE_UID) {
		errno = EINVAL;
		return -1;
	}
	if (uid_ultimo(NULL) >= uid)
		return 0;
	fd = open(nue, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (fd < 0)
		return -1;
	n = snprintf(t, sizeof t, "%u\n", uid);
	bien = write(fd, t, (size_t)n) == n && fsync(fd) == 0;
	if (close(fd))
		bien = 0;
	if (!bien || rename(nue, CU_BASE ".uid")) {
		int e = errno;

		unlink(nue);
		errno = e;
		return -1;
	}
	carpeta_al_disco(CU_BASE);
	return 0;
}

unsigned cu_uid_libre(const cu_usuario *u, int n)
{
	unsigned m = CU_PRIMER_UID - 1, v = uid_ultimo(NULL);
	int k;

	for (k = 0; k < n; k++)
		if (u[k].uid > m)
			m = u[k].uid;
	if (v > m)
		m = v;
	errno = 0;
	if (m + 1 >= CU_TOPE_UID || cu_uid_apunta(m + 1) < 0)
		return 0;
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
