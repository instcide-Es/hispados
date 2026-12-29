/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/usuarios/usuarios.c - Hispa-64, etapa 13
 * (docs/64/HISPA-64.md, sección 31): USUARIOS, las cuentas.
 *
 *   USUARIOS [lista]                  quiénes hay
 *   USUARIOS crea NOMBRE [--admin] [--visible "Nombre visible"]
 *   USUARIOS borra NOMBRE [--casa]    (sin --casa, su casa se guarda en
 *                                     /casa/.hispa/borrados, que solo ve uid 0)
 *   USUARIOS clave [NOMBRE]           cambiar la contraseña
 *   USUARIOS admin NOMBRE si|no       hacerlo administrador (o quitárselo)
 *   USUARIOS prueba                   Argon2id con el vector de la RFC 9106
 *
 * El núcleo lo arranca con el uid efectivo 0 (como un programa setuid de
 * root: solo el de la unidad del sistema, la de GRUB, que no se puede
 * cambiar), y así puede leer y escribir la base. Quién lo pide es el uid
 * real: uid 0 (la casa de un solo usuario, de antes) lo puede todo; un
 * usuario cambia su contraseña (con la de ahora) y ve la lista; lo demás,
 * solo un administrador, y con su contraseña (como sudo). En una casa sin
 * base, «crea» pasa antes la casa de antes al primer usuario (el núcleo:
 * el nombre de usuario.txt o «usuario», administrador, sin contraseña).
 * Tras una contraseña mala, 3 s sin hacer nada.
 * [E0, 29/12/2026] La base se lee al principio para ver si lo pedido tiene
 * sentido y pedir las contraseñas; el cambio se hace después con cu_cambia
 * (cuentas.h): con el cerrojo, sobre la base leída otra vez y mirando otra
 * vez lo que importa (que la cuenta siga ahí y sea la misma, que quien lo
 * pide siga pudiendo, que quede un administrador). Así, dos órdenes a la vez
 * (o esta y el panel, o ENTRAR) no se pisan. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ftw.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "cuentas.h"

#ifdef CU_PRUEBA
/* (las pruebas del anfitrión, pruebas_usuarios.sh: solo al compilar, nunca en
 * el de verdad) quién lo pide, de CU_PRUEBA_UID (sin ella, uid 0) */
static uid_t pr_uid(void)
{
	const char *e = getenv("CU_PRUEBA_UID");

	return e ? (uid_t)atoi(e) : 0;
}
#define getuid() pr_uid()
#define geteuid() ((uid_t)0)
#endif

static cu_usuario U[CU_MAX];
static int N;

static void di(const char *f, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void di(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	fputs("USUARIOS: ", stdout);
	vprintf(f, a);
	fputs("\n", stdout);
	fflush(stdout);
	va_end(a);
}

/* la contraseña del que lo pide (k), o nada si es uid 0; 1 si vale */
static int con_su_clave(int k, const char *para)
{
	char c[200], t[200];
	int r;

	if (getuid() == 0)
		return 1;
	if (k < 0) {
		di("no está en la base (uid %u): no se puede", (unsigned)getuid());
		return 0;
	}
	if (!U[k].clave[0]) {
		di("«%s» aún no tiene contraseña: póngala antes (USUARIOS clave)", U[k].nombre);
		return 0;
	}
	snprintf(t, sizeof t, "Contraseña de %s (%s): ", U[k].nombre, para);
	if (cu_lee_clave(t, c, sizeof c))
		return 0;
	r = cu_comprueba(c, U[k].clave);
	cu_borra(c, sizeof c);
	if (r != 1) {
		sleep(3);
		di("contraseña mala: no se hace nada");
		return 0;
	}
	return 1;
}

/* una contraseña nueva, dos veces; vacía: «sin», si vale (1); 0 bien, -1 no */
static int clave_nueva(const char *para, char *phc, size_t cabe, int vale_vacia)
{
	char a[200], b[200], t[200];

	for (;;) {
		snprintf(t, sizeof t, "Contraseña nueva de %s%s: ", para, vale_vacia ? " (Intro sin nada: la pondrá al entrar)" : "");
		if (cu_lee_clave(t, a, sizeof a))
			return -1;
		if (!a[0]) {
			if (vale_vacia) {
				phc[0] = 0;
				return 0;
			}
			di("la contraseña no puede estar vacía");
			continue;
		}
		if (cu_lee_clave("Otra vez: ", b, sizeof b))
			return -1;
		if (strcmp(a, b)) {
			di("no son iguales: otra vez");
			continue;
		}
		break;
	}
	cu_borra(b, sizeof b);
	if (cu_hash(a, phc, cabe)) {
		cu_borra(a, sizeof a);
		di("no se puede calcular (¿sin memoria? Argon2id pide %d MB)", CU_ARGON2_M / 1024);
		return -1;
	}
	cu_borra(a, sizeof a);
	return 0;
}

static void lista(void)
{
	int k;

	di("%d usuarios:", N);
	for (k = 0; k < N; k++)
		printf("  %-20s uid %u%s, «%s», %s\n", U[k].nombre, U[k].uid, U[k].admin ? ", administrador" : "", U[k].visible,
		       U[k].clave[0] ? "con contraseña" : "sin contraseña (la pondrá al entrar)");
	fflush(stdout);
}

/* ---- [E0] el cambio, sobre la base recién leída (lo llama cu_cambia) ---- */
struct cambio {
	int que;		/* 'c' crea, 'p' la contraseña, 'a' admin, 'b' borra */
	cu_usuario u;		/* crea: la cuenta nueva (su uid se pone aquí); las demás: la cuenta como se vio (nombre y uid) */
	char clave[160];	/* 'p': la nueva, ya en PHC */
	int si;			/* 'a': administrador o no */
	char yo[24];		/* quien lo pide (si no es uid 0) y si tiene que seguir siendo administrador */
	int pide_admin;
	int cuantas;		/* (lo que había, para decirlo) */
	cu_usuario fuera;	/* 'b': la que se ha quitado */
	char uid_raro[300];	/* (crea, borra) el contador de uid no se entiende: para avisar */
	int uid_mal;		/* 'b': el errno de no poder apuntar su uid en el contador (0, bien) */
};
enum { NO_YA_HAY = 1, NO_CABEN, NO_ESTA, NO_OTRA, NO_YO, NO_UNICO, NO_PROPIA, NO_OLVIDA, NO_UID };

static int cambio(cu_usuario *u, int *n, void *dato)
{
	struct cambio *c = dato;
	int k, i;

	c->cuantas = *n;
	if (getuid() != 0) {
		k = cu_busca_uid(u, *n, (unsigned)getuid());
		if (k < 0 || strcmp(u[k].nombre, c->yo) || (c->pide_admin && !u[k].admin))
			return NO_YO;
	}
	if (c->que == 'c') {
		if (cu_busca(u, *n, c->u.nombre) >= 0)
			return NO_YA_HAY;
		if (*n >= CU_MAX)
			return NO_CABEN;
		/* [E0-c] una cuenta nueva no hereda nada de otra de antes con su
		 * nombre: su 2FA del Panel (el secreto TOTP, los códigos) y sus IP de
		 * siempre, fuera ANTES de que exista; si no se puede, no se crea */
		if (cu_olvida(c->u.nombre) < 0)
			return NO_OLVIDA;
		cu_uid_contador(c->uid_raro, sizeof c->uid_raro);
		c->u.uid = cu_uid_libre(u, *n);
		if (!c->u.uid)
			return NO_UID;
		u[(*n)++] = c->u;
		return 0;
	}
	k = cu_busca(u, *n, c->u.nombre);
	if (k < 0)
		return NO_ESTA;
	if (u[k].uid != c->u.uid)
		return NO_OTRA;
	if (c->que == 'p') {
		snprintf(u[k].clave, sizeof u[k].clave, "%s", c->clave);
		return 0;
	}
	if (c->que == 'b' && getuid() != 0 && u[k].uid == (unsigned)getuid())
		return NO_PROPIA;
	if (u[k].admin && (c->que == 'b' || !c->si) && cu_admins(u, *n) == 1)
		return NO_UNICO;
	if (c->que == 'a') {
		u[k].admin = c->si;
		return 0;
	}
	/* [E0-4] (su uid no se vuelve a dar: que conste aunque el contador sea de
	 * después). Si no se puede apuntar, la cuenta se borra igual (quitar una
	 * cuenta no espera), y se dice: cambia() */
	cu_uid_contador(c->uid_raro, sizeof c->uid_raro);
	if (cu_uid_apunta(u[k].uid) < 0)
		c->uid_mal = errno ? errno : EIO;
	c->fuera = u[k];
	for (i = k; i + 1 < *n; i++)
		u[i] = u[i + 1];
	(*n)--;
	return 0;
}

/* hace el cambio; 0 hecho; si no, dice por qué y devuelve 1 */
static int cambia(struct cambio *c, int yo)
{
	int r;

	if (yo >= 0)
		snprintf(c->yo, sizeof c->yo, "%s", U[yo].nombre);
	c->uid_raro[0] = 0;
	c->uid_mal = 0;
	r = cu_cambia(cambio, c);
	/* (lo del contador de uid, que conste: en la consola y en el registro) */
	if (c->uid_raro[0])
		di("aviso: %s", c->uid_raro);
	if (r == 0 && c->uid_mal)
		di("aviso: no se ha podido apuntar el uid %u de «%s» en el contador (" CU_BASE ".uid: %s): podría darse otra vez a una cuenta nueva", c->fuera.uid, c->fuera.nombre,
		   strerror(c->uid_mal));
	switch (r) {
	case 0:
		return 0;
	case NO_YA_HAY:
		di("ya hay una cuenta «%s»", c->u.nombre);
		break;
	case NO_CABEN:
		di("ya hay %d cuentas: no caben más", c->cuantas);
		break;
	case NO_ESTA:
		di("ya no hay ninguna cuenta «%s» (se ha borrado mientras tanto): no se hace nada", c->u.nombre);
		break;
	case NO_OTRA:
		di("«%s» ya no es la misma cuenta (se ha borrado y creado otra vez mientras tanto): no se hace nada", c->u.nombre);
		break;
	case NO_YO:
		di("su cuenta ha cambiado mientras tanto (ya no está, o ya no es de administrador): no se hace nada");
		break;
	case NO_UNICO:
		di("«%s» es el único administrador: hace falta otro antes", c->u.nombre);
		break;
	case NO_PROPIA:
		di("no se puede borrar la cuenta propia");
		break;
	case NO_UID:
		di("no se puede dar un uid nuevo (%s): la cuenta no se crea", errno ? strerror(errno) : "no quedan");
		break;
	case NO_OLVIDA:
		di("no se puede quitar lo que quedaba en el Panel a nombre de «%s», de una cuenta de antes (%s): la cuenta no se crea", c->u.nombre, strerror(errno));
		break;
	default:
		di("no se puede escribir la base: %s", cu_porque(r));
	}
	return 1;
}

static int borra_uno(const char *r, const struct stat *st, int tipo, struct FTW *f)
{
	(void)st;
	(void)f;
	return tipo == FTW_DP ? rmdir(r) : unlink(r);
}

int main(int argc, char **argv)
{
	const char *orden = argc > 1 ? argv[1] : "lista";
	int yo, k, i, migrada = 0;
	long hay;

	if (geteuid() != 0) {
		di("no corre como uid 0 (tiene que ser el de la unidad del sistema)");
		return 1;
	}
	if (!strcmp(orden, "prueba")) {
		char h[65];
		int b = cu_prueba_argon2(h);

		di("Argon2id (RFC 9106, 5.3): %s: %s", h, b ? "bien, el de la norma" : "MAL");
		return b ? 0 : 1;
	}
	hay = cu_nucleo(3, NULL);
	if (hay < 0) {
		di("no hay casa en el disco: sin cuentas");
		return 1;
	}
	/* [E0-1] tres casos: una base dañada no es «la casa de un solo usuario» */
	{
		cu_leida le;
		char pq[300];

		N = cu_hay(U, CU_MAX, &le);
		if (N == CU_MAL_ROTA) {
			di("la base de cuentas está dañada: %s. No se toca: repárela a mano como uid 0 (o restáurela de una copia)", cu_hay_porque(&le, errno, pq, sizeof pq));
			return 1;
		}
		if (N == 0)
			N = -1;		/* (no existe: sin cuentas de verdad) */
		else if (cu_aviso_tocada(&le, pq, sizeof pq))
			di("aviso: %s", pq);
	}
	if (N < 0) {
		/* la casa de un solo usuario (la de antes) */
		if (strcmp(orden, "crea")) {
			di("sin cuentas: la casa es de un solo usuario (con «USUARIOS crea NOMBRE», la de ahora pasa al primero)");
			return strcmp(orden, "lista") ? 1 : 0;
		}
		if (getuid() != 0)
			return 1;
		if (cu_nucleo(2, NULL)) {
			di("no se puede pasar la casa al primer usuario (%s)", strerror(errno));
			return 1;
		}
		N = cu_lee(U, CU_MAX);
		if (N < 1) {
			di("no se puede leer la base");
			return 1;
		}
		di("la casa de antes es ahora la de «%s» (administrador, sin contraseña: la pondrá al entrar)", U[0].nombre);
		migrada = 1;
		cu_olvida(U[0].nombre);		/* [E0-c] (nada de una cuenta de antes con su nombre) */
	}
	yo = cu_busca_uid(U, N, (unsigned)getuid());
	if (!strcmp(orden, "lista")) {
		lista();
		return 0;
	}
	if (!strcmp(orden, "crea")) {
		struct cambio c;
		cu_usuario u;
		const char *vis = NULL;
		int admin = 0;

		if (argc < 3) {
			di("uso: USUARIOS crea NOMBRE [--admin] [--visible \"Nombre\"]");
			return 1;
		}
		for (i = 3; i < argc; i++) {
			if (!strcmp(argv[i], "--admin"))
				admin = 1;
			else if (!strcmp(argv[i], "--visible") && i + 1 < argc)
				vis = argv[++i];
		}
		memset(&u, 0, sizeof u);
		cu_cuenta_de(argv[2], u.nombre);
		if (!cu_nombre_valido(u.nombre)) {
			di("«%s» no vale para una cuenta (letras sin acentos, cifras, «-» y «_»; hasta 20; empieza por una letra)", argv[2]);
			return 1;
		}
		if (cu_nombre_reservado(u.nombre)) {
			di("«%s» no se puede dar a una cuenta nueva (el Panel lo usa para otra cosa): elija otro nombre", u.nombre);
			return 1;
		}
		/* [E0-b] el nombre visible va a un campo de la base: ni «:», ni saltos
		 * de línea (una línea de regalo: otra cuenta), ni retornos de carro
		 * (la línea se cortaba ahí al leerla), ni otros caracteres de control,
		 * ni UTF-8 a medias, ni más de 63 octetos. No se arregla: se dice */
		if (!cu_visible_valido(vis ? vis : argv[2])) {
			di("el nombre visible no vale: de 1 a 63 octetos, en UTF-8, sin «:» y sin saltos de línea ni otros caracteres de control%s",
			   vis ? "" : " (o dé uno con --visible)");
			return 1;
		}
		if (cu_busca(U, N, u.nombre) >= 0) {
			if (migrada)
				return 0;
			di("ya hay una cuenta «%s»", u.nombre);
			return 1;
		}
		if (N >= CU_MAX) {
			di("ya hay %d cuentas: no caben más", N);
			return 1;
		}
		{
			char r[sizeof CU_CASA + 32];
			struct stat st;

			snprintf(r, sizeof r, CU_CASA "/%s", u.nombre);
			if (stat(r, &st) == 0) {
				di("ya hay algo que se llama %s en /casa: elija otro nombre", u.nombre);
				return 1;
			}
		}
		if (!con_su_clave(yo, "para crear una cuenta"))
			return 1;
		if (yo >= 0 && !U[yo].admin) {
			di("solo un administrador crea cuentas");
			return 1;
		}
		u.admin = admin;
		snprintf(u.visible, sizeof u.visible, "%s", vis ? vis : argv[2]);
		/* [etapa 13, U5] un administrador nuevo, con su contraseña: sin ella la
		 * tomaría el primero que llegara a la pantalla de entrada */
		if (clave_nueva(u.nombre, u.clave, sizeof u.clave, !admin))
			return 1;
		if (cu_crea_casa(u.nombre)) {
			di("no se puede hacer /casa/%s (%s)", u.nombre, strerror(errno));
			return 1;
		}
		memset(&c, 0, sizeof c);
		c.que = 'c';
		c.u = u;
		c.pide_admin = 1;
		if (cambia(&c, yo))
			return 1;
		u.uid = c.u.uid;
		di("cuenta «%s» creada: uid %u%s, su casa /casa/%s%s", u.nombre, u.uid, u.admin ? ", administrador" : "", u.nombre,
		   u.clave[0] ? "" : "; sin contraseña (la pondrá al entrar)");
		return 0;
	}
	if (!strcmp(orden, "clave")) {
		const char *quien = argc > 2 ? argv[2] : (yo >= 0 ? U[yo].nombre : "");
		struct cambio c;

		k = cu_busca(U, N, quien);
		if (k < 0) {
			di("no hay ninguna cuenta «%s»", quien);
			return 1;
		}
		if (k == yo) {
			/* la suya: con la de ahora (si la tiene) */
			if (U[k].clave[0] && !con_su_clave(yo, "la de ahora"))
				return 1;
		} else {
			if (!con_su_clave(yo, "para cambiar la de otro"))
				return 1;
			if (yo >= 0 && !U[yo].admin) {
				di("solo un administrador cambia la contraseña de otro");
				return 1;
			}
		}
		memset(&c, 0, sizeof c);
		c.que = 'p';
		c.u = U[k];
		c.pide_admin = k != yo;
		if (clave_nueva(U[k].nombre, c.clave, sizeof c.clave, 0))
			return 1;
		if (cambia(&c, yo))
			return 1;
		di("la contraseña de «%s», cambiada", U[k].nombre);
		return 0;
	}
	if (!strcmp(orden, "borra") || !strcmp(orden, "admin")) {
		int es_borra = orden[0] == 'b', si = 1, con_casa = 0;
		struct cambio c;

		if (argc < 3 || (!es_borra && argc < 4)) {
			di(es_borra ? "uso: USUARIOS borra NOMBRE [--casa]" : "uso: USUARIOS admin NOMBRE si|no");
			return 1;
		}
		k = cu_busca(U, N, argv[2]);
		if (k < 0) {
			di("no hay ninguna cuenta «%s»", argv[2]);
			return 1;
		}
		if (!es_borra)
			si = !strcmp(argv[3], "si") || !strcmp(argv[3], "sí");
		else
			con_casa = argc > 3 && !strcmp(argv[3], "--casa");
		if (!con_su_clave(yo, es_borra ? "para borrar una cuenta" : "para cambiar quién administra"))
			return 1;
		if (yo >= 0 && !U[yo].admin) {
			di("solo un administrador hace eso");
			return 1;
		}
		if (es_borra && k == yo) {
			di("no se puede borrar la cuenta propia");
			return 1;
		}
		if (U[k].admin && (es_borra || !si) && cu_admins(U, N) == 1) {
			di("«%s» es el único administrador: hace falta otro antes", U[k].nombre);
			return 1;
		}
		memset(&c, 0, sizeof c);
		c.que = es_borra ? 'b' : 'a';
		c.u = U[k];
		c.si = si;
		c.pide_admin = 1;
		/* [E0-c, E0-3] al borrar, lo que el Panel guarda a nombre de la cuenta
		 * (su 2FA, sus códigos de alta, sus IP de siempre) se quita en el
		 * momento, sin depender del ayudante; pero DESPUÉS de escribir la
		 * base, con el mismo cerrojo: si la base no se puede escribir (el
		 * disco lleno), la cuenta sigue con su 2FA (antes se olvidaba primero
		 * y quedaba una administradora viva y sin 2FA). Si lo que falla es el
		 * olvido, la cuenta ya está borrada: se dice, y lo recoge el repaso
		 * del ayudante */
		if (es_borra && cu_cierra() < 0) {
			di("no se puede escribir la base: %s", cu_porque(errno == EWOULDBLOCK ? CU_MAL_OCUPADA : CU_MAL_ES));
			return 1;
		}
		if (cambia(&c, yo)) {
			if (es_borra)
				cu_abre();
			return 1;
		}
		if (es_borra) {
			char de[sizeof CU_CASA + 32], a[sizeof CU_CASA + 96];
			cu_usuario fuera = c.fuera;
			int x = cu_olvida(fuera.nombre), ex = errno;

			cu_abre();
			if (x < 0)
				di("aviso: la cuenta se borra, pero queda en el Panel su 2FA o sus IP de siempre (no se han podido quitar: %s). Quítelos con: PANEL 2fa-quita %s",
				   strerror(ex), fuera.nombre);

			snprintf(de, sizeof de, CU_CASA "/%s", fuera.nombre);
			if (con_casa) {
				nftw(de, borra_uno, 16, FTW_DEPTH | FTW_PHYS);
				di("cuenta «%s» borrada, con su casa", fuera.nombre);
			} else {
				mkdir(CU_CASA "/.hispa/borrados", 0700);
				snprintf(a, sizeof a, CU_CASA "/.hispa/borrados/%s-%ld", fuera.nombre, (long)time(NULL));
				if (rename(de, a))
					di("cuenta «%s» borrada; su casa no se ha podido guardar (%s)", fuera.nombre, strerror(errno));
				else
					di("cuenta «%s» borrada; su casa, guardada en %s (solo la ve uid 0)", fuera.nombre, a);
			}
			cu_borra(&fuera, sizeof fuera);
			return 0;
		}
		di("«%s» %s administrador", U[k].nombre, si ? "es" : "ya no es");
		return 0;
	}
	di("no sé qué es «%s» (lista, crea, borra, clave, admin, prueba)", orden);
	return 1;
}
