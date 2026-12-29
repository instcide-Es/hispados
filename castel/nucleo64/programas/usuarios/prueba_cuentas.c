/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/usuarios/prueba_cuentas.c - Hispa-64, etapa 13: las piezas
 * de cuentas.c en el anfitrión.
 *  - Siempre (pruebas.sh): cu_puede_poner (la revisión de seguridad, U5) y,
 *    [E0-b], cu_visible_valido y cu_clave_valida.
 *  - Con -DCU_PRUEBA y -DCU_CASA (pruebas_usuarios.sh; la casa, la de la
 *    prueba), [E0-b] la defensa de fondo: por cu_cambia no llega a la base
 *    ninguna cuenta con campos que rompan el formato, ni nombres ni uid
 *    repetidos, ni una base sin administrador; y cu_lee_e cuenta lo que no
 *    entiende y lo que no cabe. Y [E0-c] cu_olvida: lo que el Panel guarda
 *    por el nombre de una cuenta (2fa.txt, conocidas.txt).
 * La última línea, «cu_puede_poner: 4 de 4» (la mira pruebas.sh). */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "cuentas.h"

static int bien, mal;
static void mira(int c, const char *que)
{
	if (c)
		bien++;
	else {
		mal++;
		printf("  MAL: %s\n", que);
	}
}

#ifdef CU_PRUEBA
static const char *PHC = "$argon2id$v=19$m=65536,t=3,p=1$c2FsZGVwcnVlYmFzYWw$aGFzaGRlcHJ1ZWJhaGFzaGRlcHJ1ZWJhaGFzaGRlcHI";

static void pon_base(const char *t)
{
	FILE *f = fopen(CU_BASE, "w");

	if (!f) {
		perror(CU_BASE);
		exit(2);
	}
	fputs(t, f);
	fclose(f);
}

static char *lee_base(void)
{
	static char t[20000];
	FILE *f = fopen(CU_BASE, "r");
	size_t n = f ? fread(t, 1, sizeof t - 1, f) : 0;

	if (f)
		fclose(f);
	t[n] = 0;
	return t;
}

struct mete {
	int que;
	const char *texto;
};

/* un cambio malo: lo que haría un programa con un fallo más arriba */
static int mete(cu_usuario *u, int *n, void *dato)
{
	struct mete *m = dato;

	switch (m->que) {
	case 'v':	/* el nombre visible de la primera */
		snprintf(u[0].visible, sizeof u[0].visible, "%s", m->texto);
		break;
	case 'c':	/* su contraseña */
		snprintf(u[0].clave, sizeof u[0].clave, "%s", m->texto);
		break;
	case 'n':	/* una cuenta nueva con ese nombre */
		memset(&u[*n], 0, sizeof u[*n]);
		snprintf(u[*n].nombre, sizeof u[*n].nombre, "%s", m->texto);
		snprintf(u[*n].visible, sizeof u[*n].visible, "Nueva");
		u[*n].uid = 1500;
		(*n)++;
		break;
	case 'u':	/* la segunda, con el uid que diga */
		u[1].uid = (unsigned)atoi(m->texto);
		break;
	case 'a':	/* nadie administra */
		u[0].admin = 0;
		break;
	case '0':	/* ninguna cuenta */
		*n = 0;
		break;
	case 'b':	/* uno bueno */
		snprintf(u[1].visible, sizeof u[1].visible, "%s", m->texto);
		break;
	}
	return 0;
}

static void defensa(void)
{
	static const struct mete malos[] = {
		{ 'v', "Ana\nmalo:1005:1::" }, { 'v', "Ana\rMaría" }, { 'v', "Ana:María" }, { 'v', "Ana\tMaría" }, { 'v', "Ana\x7f" }, { 'v', "" }, { 'v', "   " },
		{ 'v', "Ana\xc3" }, { 'v', "Ana \xe9" }, { 'v', "\xed\xa0\x80" }, { 'v', "\xc0\xaf" }, { 'v', "\xc2\x85" }, { 'v', "a\xe2\x80\xa8" "b" }, { 'v', "a\xe2\x80\xae" "b" },
		{ 'v', "\xf4\x90\x80\x80" }, { 'v', "\xe0\x80\xaf" },
		{ 'c', "$argon2id$x:y" }, { 'c', "$argon2id$x\nmalo:1005:1::" }, { 'c', "sin-dolar" }, { 'c', "$con espacio" },
		{ 'n', "Mayus" }, { 'n', "9abc" }, { 'n', "a:b" }, { 'n', "firmware" }, { 'n', "" }, { 'n', "pepe" },
		{ 'u', "999" }, { 'u', "60000" }, { 'u', "1000" }, { 'a', 0 }, { '0', 0 },
	};
	char antes[20000], t[400];
	unsigned k;
	cu_usuario u[CU_MAX];
	cu_leida e;
	int n, r;
	struct mete m = { 'b', "José Ángel Ñandú-O'Hara (el 2.º) 王小明 😀" };

	snprintf(antes, sizeof antes, "# las cuentas\nanamaria:1000:1:Ana María:%s\npepe:1001:0:Pepe:\n", PHC);
	for (k = 0; k < sizeof malos / sizeof malos[0]; k++) {
		pon_base(antes);
		m = malos[k];
		r = cu_cambia(mete, &m);
		snprintf(t, sizeof t, "defensa de fondo: el cambio malo %u («%c») no se escribe (da %d) y la base queda como estaba", k, malos[k].que, r);
		mira(r == CU_MAL_CAMPO && !strcmp(lee_base(), antes), t);
	}
	pon_base(antes);
	m.que = 'b';
	m.texto = "José Ángel Ñandú-O'Hara (el 2.º) 王小明 😀";
	r = cu_cambia(mete, &m);
	mira(r == 0 && strstr(lee_base(), "\npepe:1001:0:José Ángel Ñandú-O'Hara (el 2.º) 王小明 😀:\n"), "un nombre visible bueno (acentos, ñ, apóstrofo, chino y un emoji) se escribe tal cual");
	/* leer: lo raro se cuenta; un nombre visible de antes que no vale se lee como la cuenta */
	snprintf(t, sizeof t, "anamaria:1000:1:Ana María:%s\npepe:1001:0:Pe\tpe:\n\n# nota\nx:1002:0:Equis:\r\n", PHC);
	pon_base(t);
	n = cu_lee_e(u, CU_MAX, &e);
	mira(n == 3 && cu_entera(&e) && !strcmp(u[1].visible, "pepe") && !strcmp(u[2].nombre, "x") && !u[2].clave[0], "leer: un nombre visible con un tabulador (de antes) se lee como el de la cuenta; CRLF al final vale; la base, entera");
	snprintf(t, sizeof t, "anamaria:1000:1:Ana María:%s\nsin campos\npepe:01001:0:Pepe:\npepe:1001:2:Pepe:\npepe:1001:0:Pepe:x\npepe:1001:0:Pepe::\nanamaria:1003:0:Otra:\notro:1000:0:Otro:\nluis:1004:0:Luis:\n", PHC);
	pon_base(t);
	n = cu_lee_e(u, CU_MAX, &e);
	mira(n == 2 && e.raras == 7 && e.linea_rara == 2 && e.sobran == 0 && !cu_entera(&e) && !strcmp(u[1].nombre, "luis"),
	     "leer: sin campos, uid con cero delante, administrador «2», contraseña que no es PHC, un campo de más, nombre repetido y uid repetido: 7 raras (la primera, la línea 2), y quedan las 2 buenas");
	n = cu_lee_e(u, 1, &e);
	mira(n == 1 && e.sobran == 1 && !cu_entera(&e), "leer con sitio para una: sobra una (la base no cuenta como entera)");
	r = cu_cambia(mete, &m);
	mira(r == CU_MAL_ROTA && !strcmp(lee_base(), t) && strstr(cu_porque(r), "7 líneas que no se entienden (la 2)"), "con líneas raras, cu_cambia no escribe y dice cuántas y dónde");
}

/* [cuentas E0] «aquí hubo cuentas» (CU_HUBO), la regla de cu_hay y el contador de uid */
static void hubo(void)
{
	char antes[2000], t[400];
	cu_usuario u[CU_MAX];
	cu_leida e;
	struct mete m = { 'b', "Pepe" };
	int n, r;
	FILE *f;

	snprintf(antes, sizeof antes, "# las cuentas\nanamaria:1000:1:Ana María:%s\npepe:1001:0:Pepe:\n", PHC);
	pon_base(antes);
	unlink(CU_HUBO);
	r = cu_cambia(mete, &m);
	mira(r == 0 && access(CU_HUBO, F_OK) == 0, "hubo: quien escribe la base pone antes la marca de que aquí hay cuentas (usuarios.hubo)");
	unlink(CU_HUBO);
	n = cu_hay(u, CU_MAX, &e);
	mira(n == 2 && access(CU_HUBO, F_OK) == 0, "hubo: cu_hay con cuentas pone la marca si no estaba (una base de antes)");
	unlink(CU_BASE);
	errno = 0;
	n = cu_hay(u, CU_MAX, &e);
	mira(n == CU_MAL_ROTA && errno == ENOENT && strstr(cu_hay_porque(&e, errno, t, sizeof t), "ha desaparecido"), "hubo: sin la base pero con la marca, cu_hay no dice «sin cuentas»: dañada («ha desaparecido»)");
	unlink(CU_HUBO);
	n = cu_hay(u, CU_MAX, &e);
	mira(n == 0, "hubo: sin la base y sin la marca, sin cuentas de verdad (0)");
	/* (un enlace que no lleva a ningún sitio, donde la base: no es «no existe») */
	r = symlink(CU_CASA "/.hispa/no-existe", CU_BASE);
	errno = 0;
	n = cu_hay(u, CU_MAX, &e);
	mira(r == 0 && n == CU_MAL_ROTA && errno && errno != ENOENT && access(CU_HUBO, F_OK) == 0, "cu_hay: un enlace colgante en el sitio de la base no es «sin cuentas»: dañada (no se puede leer); y pone la marca (algo hay)");
	unlink(CU_BASE);
	/* (una base de antes, dañada y sin marca: se le pone, para que quitar el archivo roto no sea «sin cuentas») */
	unlink(CU_HUBO);
	pon_base("esto no es una cuenta\n");
	n = cu_hay(u, CU_MAX, &e);
	unlink(CU_BASE);
	r = cu_hay(u, CU_MAX, &e);
	mira(n == CU_MAL_ROTA && r == CU_MAL_ROTA && access(CU_HUBO, F_OK) == 0, "hubo: una base dañada sin marca: cu_hay se la pone, y si luego se quita el archivo roto sigue sin ser «sin cuentas»");
	/* (si la marca no se puede poner, se sabe: marca_mal) */
	unlink(CU_HUBO);
	pon_base(antes);
	if (geteuid() != 0 && chmod(CU_CASA "/.hispa", 0500) == 0) {
		n = cu_hay(u, CU_MAX, &e);
		chmod(CU_CASA "/.hispa", 0700);
		mira(n == 2 && e.marca_mal == EACCES && access(CU_HUBO, F_OK) < 0, "hubo: si la marca no se puede poner (la carpeta, de solo leer), se entra igual y queda dicho (marca_mal)");
	}
	n = cu_hay(u, CU_MAX, &e);
	mira(n == 2 && e.marca_mal == 0 && access(CU_HUBO, F_OK) == 0, "hubo: puesta, sin nada que decir");
	unlink(CU_BASE);
	unlink(CU_HUBO);
	/* el contador de uid: bien, no está, con basura, vacío */
	unlink(CU_BASE ".uid");
	mira(cu_uid_contador(t, sizeof t) == 0, "el contador de uid: si no lo hay, no es un fallo (una base de antes)");
	f = fopen(CU_BASE ".uid", "w"); fputs("1234\n", f); fclose(f);
	mira(cu_uid_contador(t, sizeof t) == 0, "el contador de uid: con un uid, bien");
	f = fopen(CU_BASE ".uid", "w"); fputs("999999\n", f); fclose(f);
	mira(cu_uid_contador(t, sizeof t) < 0 && strstr(t, "no trae un uid"), "el contador de uid: con un número que no es un uid, se dice");
	f = fopen(CU_BASE ".uid", "w"); fclose(f);
	mira(cu_uid_contador(t, sizeof t) < 0 && strstr(t, "no trae un uid"), "el contador de uid: vacío, se dice");
	unlink(CU_BASE ".uid");
	mkdir(CU_BASE ".uid", 0700);
	mira(cu_uid_contador(t, sizeof t) < 0 && strstr(t, "no se puede leer"), "el contador de uid: una carpeta en su sitio, se dice (no se puede leer)");
	rmdir(CU_BASE ".uid");
}

static void pon(const char *ruta, const char *t)
{
	FILE *f = fopen(ruta, "w");

	if (!f) {
		perror(ruta);
		exit(2);
	}
	fputs(t, f);
	fclose(f);
}

static char *lee(const char *ruta)
{
	static char t[4000];
	FILE *f = fopen(ruta, "r");
	size_t n = f ? fread(t, 1, sizeof t - 1, f) : 0;

	if (f)
		fclose(f);
	t[n] = 0;
	return t;
}

/* [E0-c] cu_olvida: lo que el Panel guarda por el nombre de una cuenta */
static void olvida(void)
{
	static const char *F2 = CU_CASA "/.hispa/panel/2fa.txt", *CO = CU_CASA "/.hispa/panel/conocidas.txt";
	static const char dosfa[] = "# el 2FA del Panel Hispa\n"
				    "ana:AAAABBBBCCCCDDDDEEEEFFFFGGGG2222:5:s$h,s$h\n"
				    "anamaria:HHHHIIIIJJJJKKKKLLLLMMMMNNNN3333:7:s$h\n"
				    "alta:ana:99999999999:s$h\n"
				    "alta:anamaria:99999999999:s$h\n"
				    "alta:OOOOPPPPQQQQRRRRSSSSTTTTUUUU4444:9:s$h\n"
				    "ana-2:VVVVWWWWXXXXYYYYZZZZ222233334444:1:\n";
	static const char conocidas[] = "ana 203.0.113.1\nanamaria 203.0.113.2\nana 2001:db8::1\nana-2 203.0.113.3\n";
	int x;

	mkdir(CU_CASA "/.hispa/panel", 0700);
	unlink(F2);
	unlink(CO);
	mira(cu_olvida("ana") == 0, "cu_olvida sin archivos del Panel: nada que quitar (0)");
	pon(F2, dosfa);
	pon(CO, conocidas);
	x = cu_olvida("ana");
	mira(x == 4 && !strcmp(lee(F2), "# el 2FA del Panel Hispa\nanamaria:HHHHIIIIJJJJKKKKLLLLMMMMNNNN3333:7:s$h\nalta:anamaria:99999999999:s$h\n"
					"alta:OOOOPPPPQQQQRRRRSSSSTTTTUUUU4444:9:s$h\nana-2:VVVVWWWWXXXXYYYYZZZZ222233334444:1:\n")
	     && !strcmp(lee(CO), "anamaria 203.0.113.2\nana-2 203.0.113.3\n"),
	     "cu_olvida(«ana»): su 2FA, su código de alta y sus dos IP (4 líneas); ni «anamaria», ni «ana-2», ni la cuenta «alta», ni los comentarios");
	mira(cu_olvida("ana") == 0, "cu_olvida(«ana») otra vez: 0");
	x = cu_olvida("alta");
	mira(x == 1 && !strstr(lee(F2), "OOOOPPPP") && strstr(lee(F2), "alta:anamaria:99999999999:s$h\n"), "cu_olvida(«alta»): la línea del 2FA de la cuenta «alta» (1), no los códigos de alta de las demás");
	mira(cu_olvida("Mal:Nombre") < 0 && cu_olvida("") < 0 && cu_olvida("../x") < 0, "cu_olvida con algo que no es un nombre: no");
	unlink(F2);
	unlink(CO);
	rmdir(CU_CASA "/.hispa/panel");
}
#endif

int main(void)
{
	cu_usuario u[3];
	int b = 0;
	char largo[80];

	/* [E0-b] el nombre visible y el campo de la contraseña */
	mira(cu_visible_valido("Ana María") && cu_visible_valido("José Ángel Ñandú-O'Hara (el 2.º)") && cu_visible_valido("王小明 😀") && cu_visible_valido("a"), "nombres visibles buenos");
	mira(!cu_visible_valido("") && !cu_visible_valido(" ") && !cu_visible_valido("a:b") && !cu_visible_valido("a\nb") && !cu_visible_valido("a\rb") && !cu_visible_valido("a\tb")
	     && !cu_visible_valido("a\x1b[2J") && !cu_visible_valido("a\x7f"), "vacío, solo espacios, «:», salto de línea, retorno de carro, tabulador, ESC y 0x7F: no");
	mira(!cu_visible_valido("a\xc3") && !cu_visible_valido("a\xe9z") && !cu_visible_valido("\xed\xa0\x80") && !cu_visible_valido("\xc0\xaf") && !cu_visible_valido("\xe0\x80\xaf")
	     && !cu_visible_valido("\xf4\x90\x80\x80") && !cu_visible_valido("\xf8\x88\x80\x80\x80") && !cu_visible_valido("\x80"), "UTF-8 cortado, Latin-1 suelto, un sustituto, formas de más, más de U+10FFFF y una continuación suelta: no");
	mira(!cu_visible_valido("\xc2\x85") && !cu_visible_valido("\xc2\x9f") && cu_visible_valido("\xc2\xa0x") && !cu_visible_valido("a\xe2\x80\xa8") && !cu_visible_valido("a\xe2\x80\xa9")
	     && !cu_visible_valido("a\xe2\x80\xae") && !cu_visible_valido("a\xe2\x81\xa6"), "los de control de U+0080 a U+009F, U+2028, U+2029 y las órdenes de sentido: no");
	memset(largo, 'a', sizeof largo);
	largo[63] = 0;
	mira(!cu_visible_valido("\xc2\xa0") && !cu_visible_valido(" \xe3\x80\x80\xe2\x80\x83") && cu_visible_valido("Ana\xc2\xa0Mar\xc3\xad" "a") && !cu_visible_valido("a\xe2\x80\x8e")
	     && !cu_visible_valido("a\xe2\x80\x8f") && !cu_visible_valido("a\xd8\x9c") && !cu_visible_valido("a\xe2\x80\x8b") && !cu_visible_valido("\xef\xbb\xbf" "a"),
	     "solo espacios de Unicode (U+00A0, U+3000, U+2003): no; con letras, sí; las marcas de sentido (U+200E, U+200F, U+061C) y lo que no se ve (U+200B, U+FEFF): no");
	mira(cu_visible_valido(largo), "63 octetos: sí");
	largo[63] = 'a';
	largo[64] = 0;
	mira(!cu_visible_valido(largo), "64 octetos: no");
	mira(cu_clave_valida("") && cu_clave_valida("$argon2id$v=19$m=65536,t=3,p=1$c2FsZGVwcnVlYmFzYWw$aGFzaGRlcHJ1ZWJhaGFzaGRlcHJ1ZWJhaGFzaGRlcHI") && !cu_clave_valida("x") && !cu_clave_valida("$a:b")
	     && !cu_clave_valida("$a\nb") && !cu_clave_valida("$a b"), "el campo de la contraseña: vacío o un PHC; con «:», salto de línea o espacio, no");
#ifdef CU_PRUEBA
	defensa();
	olvida();
	hubo();
#endif
	printf("cuentas, las piezas: %d bien, %d mal\n", bien, mal);
	memset(u, 0, sizeof u);
	u[0].admin = 1; u[1].admin = 1; u[2].admin = 0;
	b += cu_puede_poner(u, 3, 0) == 1;		/* el primero, sin ningún otro con contraseña */
	strcpy(u[1].clave, "$argon2id$x");
	b += cu_puede_poner(u, 3, 0) == 0;		/* administrador sin ella, otro con ella: no */
	b += cu_puede_poner(u, 3, 2) == 1;		/* uno normal: sí */
	b += cu_puede_poner(u, 3, 1) == 0;		/* ya la tiene */
	printf("cu_puede_poner: %d de 4\n", b);
	return b == 4 && !mal ? 0 : 1;
}
