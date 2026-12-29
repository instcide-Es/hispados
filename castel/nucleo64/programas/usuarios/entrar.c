/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/usuarios/entrar.c - Hispa-64, etapa 13
 * (docs/64/HISPA-64.md, sección 31): ENTRAR, la entrada en la consola (sin
 * el escritorio). La arranca ORDENES cuando corre como uid 0 y hay cuentas:
 * pide el usuario y la contraseña (sin eco; Argon2id) y, si valen, el
 * proceso pasa a ser ese usuario (setgroups, setresgid y setresuid; HOME y
 * la carpeta, su casa) y ejecuta ORDENES otra vez, ya como él. El que aún
 * no tiene contraseña (el primero de una casa de antes) la pone ahí, dos
 * veces. Tras una mala, 2 s (y más con cada una seguida); sin decir si lo
 * malo es el usuario o la contraseña. Al acabarse la entrada (Ctrl+D), se
 * acaba con 1.
 * [servidor] En la edición servidor (/etc/hispa-edicion), sin cuentas no hay
 * consola de uid 0: pide crear la primera cuenta (administrador, con su
 * contraseña dos veces, de 8 letras o más); la casa de antes pasa a ser suya
 * (como «USUARIOS crea»). Sin casa en el disco no se pueden guardar cuentas:
 * la consola se queda cerrada (se apaga con el botón).
 * [Hispa-Servidor, fase 3] (docs/64/SERVIDOR.md, apartado 16)
 *  - Arrancado del CD (o la memoria) de instalación de Hispa-Servidor (en la
 *    unidad, EDICION.TXT «servidor» y HISPA64.INS; sin /sistema): no hay
 *    consola; un menú con «Instalar en un disco» (INSTALAR), «Apagar» y
 *    «Reiniciar».
 *  - En lo instalado, la PRIMERA ENTRADA GUIADA (PANEL --primera, como uid
 *    0): justo después de crear la primera cuenta y, si se cortó a medias, al
 *    entrar otra vez un administrador, hasta que se acaba (la marca
 *    /casa/.hispa/primera-entrada.txt). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "cuentas.h"

extern char **environ;

/* (el intérprete de la casa de un solo usuario; en las pruebas del anfitrión,
 * solo al compilar, otro: para ver si se llega a abrir) */
static const char *ordenes(void)
{
#ifdef CU_PRUEBA
	if (getenv("CU_PRUEBA_ORDENES"))
		return getenv("CU_PRUEBA_ORDENES");
#endif
	return "/ORDENES";
}

static int es_servidor(void)
{
	char t[16];
	FILE *f;
	size_t n;
#ifdef CU_PRUEBA
	/* (pruebas_usuarios.sh: la edición, a mano; solo al compilar) */
	if (getenv("CU_PRUEBA_EDICION"))
		return !strcmp(getenv("CU_PRUEBA_EDICION"), "servidor");
#endif
	f = fopen("/etc/hispa-edicion", "re");
	if (!f)
		return 0;
	n = fread(t, 1, sizeof t - 1, f);
	fclose(f);
	return n >= 8 && !strncmp(t, "servidor", 8);
}

/* [fase 3] un programa de la unidad, como hijo (con el mismo uid); su código */
static int corre(char *const a[])
{
	pid_t h;
	int st, r;
	void (*si)(int), (*sq)(int);

	fflush(stdout);
	/* (como system(): mientras, Ctrl+C no mata a ENTRAR, solo al hijo, si no lo ignora) */
	si = signal(SIGINT, SIG_IGN);
	sq = signal(SIGQUIT, SIG_IGN);
	h = fork();
	if (h == 0) {
		signal(SIGINT, SIG_DFL);
		signal(SIGQUIT, SIG_DFL);
		execve(a[0], a, environ);
		_exit(127);
	}
	r = -1;
	if (h > 0) {
		while ((r = (int)waitpid(h, &st, 0)) < 0 && errno == EINTR)
			;
		if (r >= 0)
			r = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
	}
	signal(SIGINT, si);
	signal(SIGQUIT, sq);
	return r;
}

static int existe(const char *r)
{
	struct stat st;

	return stat(r, &st) == 0;
}

/* [fase 3] ¿el CD (o la memoria) de instalación de Hispa-Servidor? */
static int es_instalador(void)
{
	char t[16] = "";
	FILE *f;

	if (existe("/sistema") || !existe("/HISPA64.INS") || !existe("/INSTALAR"))
		return 0;
	f = fopen("/EDICION.TXT", "re");
	if (!f)
		return 0;
	if (!fgets(t, sizeof t, f))
		t[0] = 0;
	fclose(f);
	return !strncmp(t, "servidor", 8);
}

/* [fase 3] el menú del CD de instalación: no hay consola */
static void instalador(void)
{
	char t[32];

	for (;;) {
		printf("\nHispa-Servidor: ha arrancado del CD (o de la memoria USB) de instalación.\n"
		       "Desde aquí no se entra en la consola: primero se instala en un disco.\n"
		       "  1) Instalar Hispa-Servidor en un disco de este equipo\n"
		       "  2) Apagar el equipo\n"
		       "  3) Reiniciar el equipo\n");
		if (cu_lee_linea("Escriba 1, 2 o 3 y pulse Intro: ", t, sizeof t)) {
			sleep(1);
			continue;
		}
		if (!strcmp(t, "1")) {
			char *a[] = { "/INSTALAR", NULL };

			printf("ENTRAR: INSTALAR (el instalador)\n");
			corre(a);
		} else if (!strcmp(t, "2") || !strcmp(t, "3")) {
			char *a[] = { "/SERVICIO", t[0] == '2' ? "apagar" : "reiniciar-equipo", NULL };

			printf("ENTRAR: %s\n", t[0] == '2' ? "apagar" : "reiniciar");
			if (corre(a) != 0)
				printf("No se ha podido (¿no está el gestor de servicios?). Apague con el botón.\n");
			sleep(5);
		} else if (t[0]) {
			printf("«%s» no es una de las tres.\n", t);
		}
	}
}

/* ---- [E0, 29/12/2026] poner una contraseña: con cu_cambia (cuentas.h), sobre
 * la base leída otra vez con el cerrojo. ENTRAR puede llevar días parado en
 * «Usuario:» con la base de entonces: antes la escribía entera tal como la
 * leyó, y se perdían las cuentas y las contraseñas cambiadas después ---- */
struct pone {
	int primera;		/* la primera cuenta del servidor (la única, recién pasada por el núcleo): además, administradora y su nombre visible */
	char nombre[24];	/* la cuenta (primera: aquí vuelve la que es) */
	unsigned uid;
	char visible[64];
	char clave[160];	/* la nueva, ya en PHC */
};
enum { NO_ESTA = 1, NO_YA_TIENE, NO_PUEDE, NO_OLVIDA };

static int pone(cu_usuario *u, int *n, void *dato)
{
	struct pone *p = dato;
	int k;

	if (p->primera) {
		if (*n != 1)
			return NO_ESTA;
		k = 0;
	} else {
		k = cu_busca(u, *n, p->nombre);
		if (k < 0 || u[k].uid != p->uid)
			return NO_ESTA;
	}
	if (u[k].clave[0])
		return NO_YA_TIENE;
	if (p->primera) {
		/* [E0-c] (la primera cuenta no hereda el 2FA del Panel de una de antes con su nombre) */
		if (cu_olvida(u[k].nombre) < 0)
			return NO_OLVIDA;
		u[k].admin = 1;
		snprintf(u[k].visible, sizeof u[k].visible, "%s", p->visible);
		snprintf(p->nombre, sizeof p->nombre, "%s", u[k].nombre);
	} else if (!cu_puede_poner(u, *n, k))
		return NO_PUEDE;
	snprintf(u[k].clave, sizeof u[k].clave, "%s", p->clave);
	return 0;
}

static const char *pone_porque(int r)
{
	switch (r) {
	case NO_ESTA:
		return "la cuenta ha cambiado mientras tanto (ya no está, o es otra)";
	case NO_YA_TIENE:
		return "ya tiene contraseña (se la han puesto mientras tanto): entre con ella";
	case NO_PUEDE:
		return "es de administrador y ya hay otro con contraseña: que se la ponga él (USUARIOS clave)";
	case NO_OLVIDA:
		return "no se puede quitar lo que quedaba en el Panel a nombre de una cuenta de antes";
	}
	return cu_porque(r);
}

/* [fase 3] la primera entrada guiada: en lo instalado de Hispa-Servidor (con
 * /sistema y PANEL), mientras no esté hecha */
static int toca_primera(void)
{
	return es_servidor() && existe("/sistema") && existe("/PANEL") && !existe("/casa/.hispa/primera-entrada.txt");
}

static void primera_entrada(const char *cuenta)
{
	char c[32];
	char *a[] = { "/PANEL", "--primera", c, NULL };

	snprintf(c, sizeof c, "%s", cuenta);
	printf("ENTRAR: la primera entrada guiada (PANEL --primera %s)\n", c);
	corre(a);
}

/* [servidor] la primera cuenta; 0 si se ha creado */
static int primera_cuenta(void)
{
	struct pone p;
	char vis[64], nom[24], c[200], c2[200];
	int r;
	if (toca_primera()) {
		/* [fase 3, DeepSeek 1] antes de que haya ninguna cuenta: SSH solo con
		 * llave (sin llaves, nadie entra por SSH) hasta que acabe la guía; si
		 * no se puede, no se crea la cuenta */
		char *a[] = { "/SEGURIDAD", "pon", "sshd_contrasena=no", NULL };
		int fd = open("/dev/null", O_WRONLY | O_CLOEXEC), o = dup(1), x;

		fflush(stdout);
		if (fd >= 0 && o >= 0)
			dup2(fd, 1);
		x = corre(a);
		if (o >= 0) {
			dup2(o, 1);
			close(o);
		}
		if (fd >= 0)
			close(fd);
		if (x != 0) {
			printf("\nHispa-Servidor: no se puede cerrar SSH a las contraseñas (SEGURIDAD: %d). La cuenta no se crea.\n", x);
			sleep(5);
			return 1;
		}
	}
	if (toca_primera()) {
		/* [fase 3] el principio de la primera entrada guiada */
		printf("\nBienvenido a Hispa-Servidor.\n"
		       "Vamos a prepararlo en 7 pasos cortos. Primero, la cuenta del administrador.\n"
		       "Si se para a medias, no pasa nada: lo que falte se pregunta la próxima vez.\n\n"
		       "Paso 1 de 7: la cuenta del administrador.\n"
		       "  Es la cuenta para entrar aquí, por SSH y en el Panel.\n"
		       "  La contraseña, de 8 letras o más (mejor, una frase).\n");
	} else
		printf("\nHispa-Servidor: aún no hay ninguna cuenta. Para entrar en la consola, cree antes la del administrador.\n");
	if (cu_lee_linea("Nombre (por ejemplo, Carlos): ", vis, sizeof vis))
		return -1;
	/* [E0-b] el nombre, tal cual, es el nombre visible: un campo de la base
	 * (con «:» dentro, la cuenta se quedaba con una contraseña que no era y
	 * nadie podía entrar en el servidor recién instalado) */
	if (!cu_visible_valido(vis)) {
		printf("Ese nombre no vale: sin «:» ni caracteres raros, y de 63 letras como mucho.\n");
		return 1;
	}
	cu_cuenta_de(vis, nom);
	if (!cu_nombre_valido(nom) || cu_nombre_reservado(nom)) {
		printf("«%s» no vale para una cuenta (letras sin acentos, cifras, «-» y «_»; hasta 20; empieza por una letra).\n", vis);
		return 1;
	}
	if (cu_lee_clave("Contraseña nueva (8 o más): ", c, sizeof c) || cu_lee_clave("Otra vez: ", c2, sizeof c2))
		return -1;
	if (strlen(c) < 8 || strcmp(c, c2)) {
		printf("%s\n", strlen(c) < 8 ? "Tiene que tener 8 letras o más." : "No son iguales.");
		cu_borra(c, sizeof c);
		cu_borra(c2, sizeof c2);
		return 1;
	}
	if (cu_nucleo(2, nom)) {
		/* [vps] (la otra sesión, la consola o SSH, ya la ha creado: el núcleo
		 * las pasa de una en una, Casa64.casa_migra) */
		if (errno == EEXIST)
			printf("La primera cuenta ya se ha creado (en otra sesión): entre con ella.\n");
		else
			printf("No se puede crear la cuenta (%s).\n", strerror(errno));
		return 1;
	}
	memset(&p, 0, sizeof p);
	p.primera = 1;
	snprintf(p.visible, sizeof p.visible, "%s", vis);
	r = cu_hash(c, p.clave, sizeof p.clave);
	cu_borra(c, sizeof c);
	cu_borra(c2, sizeof c2);
	if (r) {
		printf("No se puede calcular la contraseña de la cuenta nueva.\n");
		return 1;
	}
	r = cu_cambia(pone, &p);
	if (r) {
		printf("No se puede guardar la contraseña: %s.\n", pone_porque(r));
		return 1;
	}
	printf("ENTRAR: la primera cuenta, «%s» (administrador), creada; la casa de antes es ahora /casa/%s\n", p.nombre, p.nombre);
	/* [vps] la llave de antes de las cuentas (la que se dejó desde el sistema
	 * de rescate en /casa/.ssh/authorized_keys) ha pasado con la casa a
	 * /casa/CUENTA/.ssh; si se ha quedado (no se pudo mover), se aparta: con
	 * cuentas, SSHD no la mira, y así nadie la toma por una llave viva */
	if (rename("/casa/.ssh/authorized_keys", "/casa/.ssh/authorized_keys.usada") == 0)
		printf("ENTRAR: /casa/.ssh/authorized_keys (la llave de antes de las cuentas), apartada: authorized_keys.usada\n");
	/* [fase 3] y sigue la primera entrada guiada */
	if (toca_primera())
		primera_entrada(p.nombre);
	return 0;
}

int main(void)
{
	cu_usuario U[CU_MAX];
	int n, k, malas = 0, avisada = 0, sin_marca = 0;
	char nom[64], c[200], c2[200];

	/* [fase 3] el CD de instalación de Hispa-Servidor: solo instalar */
	if (es_servidor() && es_instalador())
		instalador();
	for (;;) {
		cu_leida le;
		char pq[300];
		int ida = 0;

		/* [E0-1, 29/12/2026] tres casos, no dos: hay cuentas / no existe el
		 * archivo (sin cuentas de verdad) / el archivo existe pero está
		 * dañado o no se puede leer. Antes, lo tercero era «sin cuentas»: con
		 * la base rota (un corte de luz, el disco, una edición a mano) se
		 * abría el intérprete sin contraseña (escritorio) o se ofrecía crear
		 * la cuenta del administrador (servidor). Ahora falla cerrado. Y en
		 * el servidor, si el archivo no está pero la primera entrada ya se
		 * hizo (hubo cuentas), tampoco: como SSHD */
		n = cu_hay(U, CU_MAX, &le);
		if (n == CU_MAL_ROTA)
			cu_hay_porque(&le, errno, pq, sizeof pq);
		else if (n == 0 && es_servidor() && existe(CU_CASA "/.hispa/primera-entrada.txt")) {
			snprintf(pq, sizeof pq, "el archivo ha desaparecido, y este servidor ya tenía cuentas (la primera entrada está hecha)");
			ida = 1;
		}
		if (n == CU_MAL_ROTA || ida) {
			printf("\nHispa-64: la base de cuentas (" CU_BASE ") está dañada: %s.\n"
			       "Por seguridad, así no se entra: ni se crea una cuenta nueva ni se abre el intérprete sin contraseña%s.\n"
			       "Para arreglarla: arranque el equipo desde otro medio (el de instalación u otro sistema) y\n"
			       "repare ese archivo o restáurelo de una copia. Lo demás de la casa no se ha tocado.\n",
			       pq, es_servidor() ? " (por SSH tampoco entra nadie mientras siga así)" : "");
			printf("ENTRAR: la base de cuentas está dañada (%s): no se entra\n", pq);
			fflush(stdout);
			if (getenv("HISPA_ENTRAR_SSH"))
				return 1;
			if (cu_lee_linea("Pulse Intro para mirarla otra vez: ", nom, sizeof nom))
				return 1;
			continue;
		}
		/* [E0-1] con cuentas, pero con líneas que no se entienden: se entra
		 * con las buenas, y que conste (una vez) */
		if (n >= 1 && !avisada && cu_aviso_tocada(&le, pq, sizeof pq)) {
			printf("ENTRAR: aviso: %s\n", pq);
			avisada = 1;
		}
		/* [cuentas E0] (y si no se ha podido poner la marca de que aquí hay cuentas) */
		if (n >= 1 && !sin_marca && le.marca_mal && geteuid() == 0) {
			printf("ENTRAR: aviso: no se puede poner la marca de que aquí hay cuentas (" CU_HUBO ": %s): si la base se perdiera, el equipo se tomaría por uno sin cuentas\n",
			       strerror(le.marca_mal));
			sin_marca = 1;
		}
		/* [H-3] por SSH, ENTRAR solo crea la primera cuenta: con cuentas (la
		 * acaba de crear, o la creó otra sesión), se acaba la sesión. Antes
		 * seguía con «Hispa-64: entrar. Usuario/Contraseña», la entrada de la
		 * consola, por SSH y sin la llave que pide el «solo con llave» */
		if (n >= 1 && getenv("HISPA_ENTRAR_SSH")) {
			printf("\nENTRAR: la primera entrada está hecha. Vuelva a entrar con su cuenta y su llave: ssh %s@ESTE-EQUIPO\n", U[0].nombre);
			fflush(stdout);
			return 0;
		}
		if (n < 1 && es_servidor()) {
			/* [servidor] sin cuentas: crear la primera; sin casa, nada */
			if (cu_nucleo(3, NULL) < 0) {
				printf("\nHispa-Servidor: no hay casa en el disco, y sin ella no se pueden guardar cuentas.\n"
				       "La consola se queda cerrada (se entra por SSH con llave, si la hay; se apaga con el botón).\n");
				fflush(stdout);
				for (;;)
					pause();
			}
			if (primera_cuenta() < 0)
				return 1;
			continue;
		}
		if (n < 1) {
			/* (sin cuentas: la casa de un solo usuario; que siga el intérprete de siempre) */
			char *a[] = { (char *)ordenes(), NULL };

			setenv("HISPA_SIN_ENTRADA", "1", 1);
			execve(a[0], a, environ);
			return 1;
		}
		printf("\nHispa-64: entrar. Cuentas:");
		for (k = 0; k < n; k++)
			printf(" %s", U[k].nombre);
		printf("\n");
		if (cu_lee_linea("Usuario: ", nom, sizeof nom))
			return 1;
		if (!nom[0])
			continue;
		/* [E0, 29/12/2026] la base, otra vez: ENTRAR puede llevar días parado
		 * en «Usuario:» con la de entonces. Antes se comprobaba la contraseña
		 * contra la leída al principio: valía la de antes de cambiarla, entraba
		 * una cuenta ya borrada (con su uid de entonces) y la que había dejado
		 * de administrar entraba con el grupo de los administradores */
		n = cu_lee(U, CU_MAX);
		if (n < 1)
			continue;
		k = cu_busca(U, n, nom);
		if (k >= 0 && !U[k].clave[0] && !cu_puede_poner(U, n, k)) {
			/* [etapa 13, U5] un administrador sin contraseña habiendo otro con ella */
			printf("«%s» es administrador y aún no tiene contraseña: que se la ponga otro administrador (USUARIOS clave %s).\n", U[k].visible, U[k].nombre);
			printf("ENTRAR: «%s», sin contraseña y administrador: no\n", U[k].nombre);
			sleep(2);
			continue;
		}
		if (k >= 0 && !U[k].clave[0]) {
			/* la primera vez: que la ponga */
			printf("«%s» aún no tiene contraseña: póngala ahora (dos veces).\n", U[k].visible);
			if (cu_lee_clave("Contraseña nueva: ", c, sizeof c) || cu_lee_clave("Otra vez: ", c2, sizeof c2))
				return 1;
			if (!c[0] || strcmp(c, c2)) {
				printf("%s\n", c[0] ? "No son iguales." : "No puede estar vacía.");
				cu_borra(c, sizeof c);
				cu_borra(c2, sizeof c2);
				continue;
			}
			{
				struct pone p;
				int r;

				memset(&p, 0, sizeof p);
				snprintf(p.nombre, sizeof p.nombre, "%s", U[k].nombre);
				p.uid = U[k].uid;
				r = cu_hash(c, p.clave, sizeof p.clave) ? CU_MAL_ES : cu_cambia(pone, &p);
				cu_borra(c, sizeof c);
				cu_borra(c2, sizeof c2);
				if (r) {
					printf("No se puede guardar la contraseña: %s.\n", pone_porque(r));
					continue;
				}
			}
			/* (quien entra, como está ahora en la base) */
			n = cu_lee(U, CU_MAX);
			k = n > 0 ? cu_busca(U, n, nom) : -1;
			if (k < 0 || !U[k].clave[0])
				continue;
			printf("ENTRAR: la contraseña de «%s», puesta\n", U[k].nombre);
		} else {
			int r = -1;

			if (cu_lee_clave("Contraseña: ", c, sizeof c))
				return 1;
			/* [E0] (y otra vez tras teclearla: la contraseña y la cuenta, las de ahora) */
			n = cu_lee(U, CU_MAX);
			k = n > 0 ? cu_busca(U, n, nom) : -1;
			if (k >= 0 && U[k].clave[0])
				r = cu_comprueba(c, U[k].clave);
			if (r != 1) {
				malas++;
				cu_borra(c, sizeof c);
				sleep((unsigned)(malas < 5 ? 2 * malas : 10));
				printf("ENTRAR: usuario o contraseña mala (%d seguida%s)\n", malas, malas == 1 ? "" : "s");
				continue;
			}
		}
		cu_borra(c, sizeof c);
		cu_borra(c2, sizeof c2);
		/* [fase 3] la primera entrada guiada, si se cortó: la sigue un administrador */
		if (U[k].admin && toca_primera())
			primera_entrada(U[k].nombre);
		if (cu_entra(&U[k])) {
			printf("ENTRAR: no se puede ser «%s»\n", U[k].nombre);
			return 1;
		}
		printf("ENTRAR: entra «%s» (uid %u%s), su casa /casa/%s\n", U[k].nombre, U[k].uid, U[k].admin ? ", administrador" : "", U[k].nombre);
		fflush(stdout);
		{
			char *a[] = { "/ORDENES", NULL };

			execve("/ORDENES", a, environ);
		}
		return 1;
	}
}
