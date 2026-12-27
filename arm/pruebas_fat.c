/* pruebas_fat.c - fat.c contra discos HOSTILES hechos a mano (segunda vuelta
 * de la etapa 2: los hallazgos H1-H6 de la auditoría; y T-2, de la sexta). Cada caso
 * comprueba lo que tiene que pasar CON el arreglo; sin él, falla.
 *
 * El disco es disperso (solo existen los sectores escritos; los demás leen a
 * cero), para poder fingir discos de cientos de GiB.
 *
 *   pruebas_fat            (todo; «N bien, M mal» y código 1 si hay MAL)
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fat.h"

static int bien_n, mal_n;
static void mira(int ok, const char *q)
{
	if (ok) { bien_n++; printf("  bien: %s\n", q); }
	else { mal_n++; printf("  MAL:  %s\n", q); }
}

/* ---- el disco disperso ---- */
#define HUECOS (1u << 17)
typedef struct {
	u32 lba[HUECOS];
	u8 *dato[HUECOS];
	u32 usados, sectores;
	u32 lecturas;
	/* fallo de lectura de un solo golpe: tras escribir «arma_lba», la
	 * siguiente lectura de «falla_lba» falla (una vez) */
	u32 arma_lba, falla_lba;
	int armado, fallado;
} Disco;

static Disco *disco_nuevo(u32 sectores)
{
	Disco *d = calloc(1, sizeof *d);
	d->sectores = sectores;
	d->arma_lba = d->falla_lba = 0xFFFFFFFFu;
	return d;
}

static void disco_libra(Disco *d)
{
	for (u32 i = 0; i < HUECOS; i++)
		free(d->dato[i]);
	free(d);
}

static u8 *sec(Disco *d, u32 lba, int crea)
{
	u32 i = (lba * 2654435761u) & (HUECOS - 1);
	while (d->dato[i]) {
		if (d->lba[i] == lba)
			return d->dato[i];
		i = (i + 1) & (HUECOS - 1);
	}
	if (!crea)
		return 0;
	if (++d->usados > HUECOS / 2) {
		fprintf(stderr, "disco disperso lleno\n");
		exit(3);
	}
	d->lba[i] = lba;
	d->dato[i] = calloc(1, 512);
	return d->dato[i];
}

static int d_lee(void *c, u32 lba, u8 *b)
{
	Disco *d = c;
	if (lba >= d->sectores)
		return 0;
	d->lecturas++;
	if (d->armado && lba == d->falla_lba && !d->fallado) {
		d->fallado = 1;
		return 0;
	}
	u8 *s = sec(d, lba, 0);
	if (s)
		memcpy(b, s, 512);
	else
		memset(b, 0, 512);
	return 1;
}

static int d_escribe(void *c, u32 lba, const u8 *b)
{
	Disco *d = c;
	if (lba >= d->sectores)
		return 0;
	if (lba == d->arma_lba)
		d->armado = 1;
	memcpy(sec(d, lba, 1), b, 512);
	return 1;
}

static void w16(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void w32(u8 *p, u32 v) { w16(p, v); w16(p + 2, v >> 16); }
static u32 r32(const u8 *p) { return p[0] | (p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static u32 r16(const u8 *p) { return p[0] | (p[1] << 8); }

/* la geometría del disco que se está haciendo */
static u32 G_FAT, G_FATSZ, G_DATOS, G_RAIZ, G_SPC;
static int G_32;

static void fat_pon(Disco *d, u32 c, u32 v)
{
	for (u32 k = 0; k < 2; k++) {
		u64 o = (u64)c * (G_32 ? 4 : 2);
		u8 *s = sec(d, G_FAT + k * G_FATSZ + (u32)(o / 512), 1);
		if (G_32)
			w32(s + o % 512, v);
		else
			w16(s + o % 512, v);
	}
}

static u32 fat_de(Disco *d, u32 c)
{
	u64 o = (u64)c * (G_32 ? 4 : 2);
	u8 *s = sec(d, G_FAT + (u32)(o / 512), 0);
	if (!s)
		return 0;
	return G_32 ? r32(s + o % 512) & 0x0FFFFFFFu : r16(s + o % 512);
}

static void cadena(Disco *d, u32 c0, u32 n)
{
	for (u32 i = 0; i < n; i++)
		fat_pon(d, c0 + i, i + 1 < n ? c0 + i + 1 : (G_32 ? 0x0FFFFFFFu : 0xFFFFu));
}

static void datos(Disco *d, u32 c0, u32 n, int letra)
{
	for (u32 i = 0; i < n * G_SPC; i++)
		memset(sec(d, G_DATOS + (c0 - 2) * G_SPC + i, 1), letra, 512);
}

static void entrada(Disco *d, u32 ind, const char *n11, u8 atr, u32 primero, u32 tam)
{
	u8 *e = sec(d, G_RAIZ + ind / 16, 1) + 32 * (ind % 16);
	memset(e, 0, 32);
	memcpy(e, n11, 11);
	e[11] = atr;
	w16(e + 20, primero >> 16);
	w16(e + 26, primero & 0xFFFF);
	w32(e + 28, tam);
}

/* FAT32 desde el sector 2048: tot sectores, spc, FAT de fatsz, FSInfo */
static Disco *haz32(u32 disco, u32 tot, u32 spc, u32 fatsz, u32 libres, u32 proximo)
{
	Disco *d = disco_nuevo(disco);
	u8 *m = sec(d, 0, 1);
	m[510] = 0x55; m[511] = 0xAA; m[446 + 4] = 0x0C;
	w32(m + 446 + 8, 2048); w32(m + 446 + 12, tot);
	u8 *b = sec(d, 2048, 1);
	w16(b + 11, 512); b[13] = (u8)spc; w16(b + 14, 32); b[16] = 2; w32(b + 32, tot); w32(b + 36, fatsz);
	w32(b + 44, 2); w16(b + 48, 1); memcpy(b + 71, "HOSTIL     ", 11); b[510] = 0x55; b[511] = 0xAA;
	u8 *f = sec(d, 2049, 1);
	w32(f, 0x41615252); w32(f + 484, 0x61417272); w32(f + 488, libres); w32(f + 492, proximo); w32(f + 508, 0xAA550000);
	G_FAT = 2048 + 32; G_FATSZ = fatsz; G_DATOS = G_FAT + 2 * fatsz; G_RAIZ = G_DATOS; G_SPC = spc; G_32 = 1;
	fat_pon(d, 0, 0x0FFFFFF8); fat_pon(d, 1, 0x0FFFFFFF); fat_pon(d, 2, 0x0FFFFFFF);
	return d;
}

/* el disco «normal»: 70000 grupos de 512 */
#define NORMAL_GRUPOS 70000u
static Disco *normal(u32 libres, u32 proximo)
{
	return haz32(2048 + 32 + 1200 + NORMAL_GRUPOS, 32 + 1200 + NORMAL_GRUPOS, 1, 600, libres, proximo);
}

static Fat F;
static FatDisco FD;

static int monta(Disco *d)
{
	memset(&FD, 0, sizeof FD);
	FD.lee = d_lee;
	FD.escribe = d_escribe;
	FD.ctx = d;
	FD.sectores = d->sectores;
	return fat_monta(&F, &FD);
}

static u8 X[1 << 16];

/* 1 si el archivo mide tam y es todo «letra» */
static int es(const char *nombre, u32 tam, int letra)
{
	FatEntrada e;
	static u8 b[1 << 16];
	if (fat_busca(&F, nombre, &e) != 1 || e.tam != tam || tam > sizeof b)
		return 0;
	if (fat_lee(&F, &e, 0, b, tam) != (int)tam)
		return 0;
	for (u32 i = 0; i < tam; i++)
		if (b[i] != letra)
			return 0;
	return 1;
}

static u32 ocupados(Disco *d, u32 hasta)
{
	u32 n = 0;
	for (u32 c = 2; c < hasta; c++)
		n += fat_de(d, c) != 0;
	return n;
}

/* ---- H1 ---- */
static void h1(void)
{
	printf("== H1: FAT32 con más grupos de los que caben en 28 bits ==\n");
	u32 discos[2] = { 0x30000000u, 0xFFFFFFFFu };
	for (int k = 0; k < 2; k++) {
		u32 tot = discos[k] - 2048 - 4096;
		Disco *d = haz32(discos[k], tot, 1, tot / 130 + 2, 0xFFFFFFFFu, 2);
		int r = monta(d);
		char q[400];
		snprintf(q, sizeof q, "disco de %u sectores (grupos de 512): no se monta (%s)", discos[k], r ? F.motivo : "¡SE MONTA!");
		mira(r == FAT_E_BPB, q);
		disco_libra(d);
	}
}

/* ---- H2 ---- */
static void h2(void)
{
	printf("== H2: el grupo de la raíz, libre o malo en la FAT ==\n");
	u32 vals[2] = { 0, 0x0FFFFFF7u };
	for (int k = 0; k < 2; k++) {
		Disco *d = normal(0xFFFFFFFFu, 2);
		fat_pon(d, 2, vals[k]);
		cadena(d, 10, 10);
		datos(d, 10, 10, 'V');
		entrada(d, 0, "VICTIMA TXT", 0x20, 10, 5120);
		int r = monta(d);
		char q[400];
		snprintf(q, sizeof q, "FAT[raíz] = 0x%x: no se monta (%s)", vals[k], r ? F.motivo : "¡SE MONTA!");
		mira(r == FAT_E_BPB, q);
		disco_libra(d);
	}
	Disco *d = normal(0xFFFFFFFFu, 2);
	mira(monta(d) == 0, "con la raíz ocupada (fin de cadena), se monta");
	disco_libra(d);
}

/* ---- H3 ---- */
static void h3(void)
{
	printf("== H3: liberar grupos de OTRO archivo (tamaño 0 con grupos, cadenas cruzadas) ==\n");
	for (int k = 0; k < 4; k++) {
		Disco *d = normal(0xFFFFFFFFu, 0xFFFFFFFFu);
		cadena(d, 10, 10);
		datos(d, 10, 10, 'V');
		entrada(d, 0, "VICTIMA TXT", 0x20, 10, 5120);
		/* k 0/1: tamaño 0 con el primer grupo de la víctima; k 2/3: la
		 * MISMA cadena entera (cruzada) */
		entrada(d, 1, "HOSTIL  TXT", 0x20, 10, k < 2 ? 0 : 5120);
		if (monta(d)) {
			mira(0, "no monta");
			disco_libra(d);
			continue;
		}
		int borrar = k & 1;
		memset(X, 'x', 3000);
		int r = borrar ? fat_borra(&F, "HOSTIL.TXT") : fat_escribe(&F, "HOSTIL.TXT", X, 3000, 1);
		monta(d);
		int vic = es("VICTIMA.TXT", 5120, 'V');
		int hos = borrar ? fat_busca(&F, "HOSTIL.TXT", &(FatEntrada){0}) == 0 : es("HOSTIL.TXT", 3000, 'x');
		char q[400];
		snprintf(q, sizeof q, "%s HOSTIL.TXT (%s): hecho (%d) y la víctima sigue entera", borrar ? "borrar" : "sustituir",
			 k < 2 ? "tamaño 0 con el grupo de otro" : "la misma cadena que otro", r);
		mira(r == 0 && vic && hos, q);
		disco_libra(d);
	}
	/* y una cadena que se une a la de otro a mitad de camino */
	Disco *d = normal(0xFFFFFFFFu, 0xFFFFFFFFu);
	cadena(d, 10, 10);
	datos(d, 10, 10, 'V');
	entrada(d, 0, "VICTIMA TXT", 0x20, 10, 5120);
	fat_pon(d, 100, 101);
	fat_pon(d, 101, 15);	/* 100 -> 101 -> 15 -> ... -> 19: 7 grupos */
	entrada(d, 1, "HOSTIL  TXT", 0x20, 100, 7 * 512);
	monta(d);
	int r = fat_escribe(&F, "HOSTIL.TXT", X, 3000, 1);
	monta(d);
	mira(r == 0 && es("VICTIMA.TXT", 5120, 'V') && es("HOSTIL.TXT", 3000, 'x'),
	     "sustituir uno cuya cadena se une a la de otro a mitad: la víctima sigue entera");
	disco_libra(d);
	/* sin cruces, la vieja SÍ se libera */
	d = normal(0xFFFFFFFFu, 0xFFFFFFFFu);
	cadena(d, 10, 10);
	datos(d, 10, 10, 'V');
	entrada(d, 0, "SOLO    TXT", 0x20, 10, 5120);
	monta(d);
	r = fat_escribe(&F, "SOLO.TXT", X, 1000, 1);
	mira(r == 0 && ocupados(d, 200) == 1 + 2, "sustituir sin cruces: la cadena vieja se libera (quedan la raíz y 2 grupos)");
	disco_libra(d);
}

/* ---- H4 ---- */
static void h4(void)
{
	printf("== H4: tamaño de 4 GiB y una cadena en ciclo ==\n");
	Disco *d = haz32(2048 + 9200000, 9200000, 1, 72000, 0xFFFFFFFFu, 0xFFFFFFFFu);
	fat_pon(d, 10, 1000);
	fat_pon(d, 1000, 10);
	entrada(d, 0, "BUCLE   TXT", 0x20, 10, 0xFFFFFFFFu);
	if (monta(d)) {
		mira(0, "no monta el disco del ciclo");
		disco_libra(d);
		return;
	}
	FatEntrada e;
	fat_busca(&F, "BUCLE.TXT", &e);
	u32 antes = d->lecturas;
	int r = fat_lee(&F, &e, 0, X, 600);
	char q[400];
	snprintf(q, sizeof q, "leer de BUCLE.TXT: error de cadena tras %u lecturas de sector (como mucho 100)", d->lecturas - antes);
	mira(r == FAT_E_CADENA && d->lecturas - antes <= 100, q);
	disco_libra(d);
}

/* ---- H5 ---- */
static void h5(void)
{
	printf("== H5: FSInfo miente ==\n");
	Disco *d = normal(0, 0xFFFFFFF0u);	/* «0 libres» en un disco vacío */
	monta(d);
	memset(X, 'x', 3000);
	int r = fat_escribe(&F, "NUEVO.TXT", X, 3000, 0);
	u32 lib = r32(sec(d, 2049, 0) + 488);
	char q[400];
	snprintf(q, sizeof q, "FSInfo dice 0 libres en un disco vacío: tras escribir 6 grupos dice %u (hay %u)", lib,
		 NORMAL_GRUPOS - 1 - 6);
	mira(r == 0 && lib == NORMAL_GRUPOS - 1 - 6, q);
	disco_libra(d);
	d = normal(NORMAL_GRUPOS - 1, 5);	/* «todo libre» en un disco casi lleno */
	for (u32 c = 3; c < NORMAL_GRUPOS + 2; c++)
		fat_pon(d, c, 0x0FFFFFFF);
	fat_pon(d, 50000, 0);
	monta(d);
	r = fat_escribe(&F, "NUEVO.TXT", X, 500, 0);
	lib = r32(sec(d, 2049, 0) + 488);
	snprintf(q, sizeof q, "FSInfo dice %u libres y queda 1: tras escribir 1 grupo dice %u (hay 0)", NORMAL_GRUPOS - 1, lib);
	mira(r == 0 && lib == 0, q);
	disco_libra(d);
}

/* ---- H6 ---- */
static void h6(void)
{
	printf("== H6: solo lectura, y un grupo huérfano si falla la FAT a medias ==\n");
	Disco *d = normal(0xFFFFFFFFu, 0xFFFFFFFFu);
	cadena(d, 10, 2);
	datos(d, 10, 2, 'R');
	entrada(d, 0, "PROTEGIDTXT", 0x21, 10, 1024);
	monta(d);
	int r = fat_borra(&F, "PROTEGID.TXT");
	monta(d);
	mira(r == FAT_E_NO_ES && es("PROTEGID.TXT", 1024, 'R'), "borrar uno de solo lectura: se niega y sigue ahí");
	disco_libra(d);

	/* solo 127 y 128 libres (la 127 en el sector 0 de la FAT, la 128 en el
	 * 1). Al enganchar 127 -> 128 hay que volver al sector 0: esa lectura
	 * falla una vez. La 128 ya está marcada «fin» y no está enganchada. */
	d = normal(0xFFFFFFFFu, 127);
	for (u32 c = 3; c < 300; c++)
		fat_pon(d, c, 0x0FFFFFFF);
	fat_pon(d, 127, 0);
	fat_pon(d, 128, 0);
	monta(d);
	u32 antes = ocupados(d, 300);
	d->arma_lba = G_FAT + 1;	/* tras escribir el sector 1 de la primera FAT */
	d->falla_lba = G_FAT;		/* falla la siguiente lectura del sector 0 */
	memset(X, 'x', 1024);
	r = fat_escribe(&F, "NUEVO.TXT", X, 1024, 0);
	u32 despues = ocupados(d, 300);
	char q[400];
	snprintf(q, sizeof q, "la FAT falla a medias (%d, «%s»): ocupados antes %u, después %u (ningún huérfano)", r, F.motivo,
		 antes, despues);
	mira(r != 0 && d->fallado && despues == antes, q);
	disco_libra(d);
}

/* ---- T-2 (sexta vuelta): el tope de la búsqueda de cruces ----
 * Con el vigilante refrescado en cada lectura (T-1), un bucle sin tope deja
 * la placa ocupada horas sin que nadie la reinicie. Aquí: 2000 entradas que
 * apuntan a la MISMA cadena de 60000 grupos (una tarjeta rota o hecha
 * adrede). Sustituir otro archivo miraba las 2000 enteras (120 millones de
 * pasos); con el tope (entre todas, f->grupos pasos) para enseguida y la
 * vieja no se libera. */
static void t2(void)
{
	printf("== T-2: sustituir con miles de cadenas cruzadas: la búsqueda de cruces tiene tope ==\n");
	Disco *d = normal(0xFFFFFFFFu, 0xFFFFFFFFu);
	const u32 N = 2000, LARGA = 60000, RAIZ = (N + 1 + 15) / 16;
	cadena(d, 2, RAIZ);		/* la raíz: los grupos 2.. seguidos (spc = 1) */
	cadena(d, 300, 10);
	datos(d, 300, 10, 'V');
	entrada(d, 0, "VIEJO   TXT", 0x20, 300, 5120);
	cadena(d, 1000, LARGA);
	for (u32 i = 1; i <= N; i++) {
		char n[12];
		snprintf(n, sizeof n, "C%07uTXT", i);
		entrada(d, i, n, 0x20, 1000, LARGA * 512);
	}
	if (monta(d)) {
		mira(0, "T-2: no monta");
		disco_libra(d);
		return;
	}
	u32 antes = d->lecturas;
	memset(X, 'x', 3000);
	int r = fat_escribe(&F, "VIEJO.TXT", X, 3000, 1);
	u32 lect = d->lecturas - antes;
	monta(d);
	char q[300];
	snprintf(q, sizeof q, "sustituir VIEJO.TXT junto a %u cadenas cruzadas de %u grupos: hecho (%d) en %u lecturas de sector "
		 "(como mucho 20000)", N, LARGA, r, lect);
	mira(r == 0 && es("VIEJO.TXT", 3000, 'x') && lect <= 20000, q);
	mira(fat_de(d, 300) != 0, "T-2: con el tope pasado, la cadena vieja NO se libera (se pierde sitio, no datos)");
	disco_libra(d);
}

/* ---- L-1 (sexta vuelta): leer el principio no lee el archivo entero ----
 * «tarjeta» mira la cabecera de cada ranura (fat_lee de 256 octetos) y luego
 * su SHA-512: antes, fat_lee recorría TODOS los sectores del archivo para
 * quedarse con los primeros (el paquete, leído dos veces). La cadena se
 * sigue comprobando entera (eso es leer la FAT, no los datos). */
static void l1(void)
{
	printf("== L-1: fat_lee del principio de un archivo grande no lee sus datos enteros ==\n");
	Disco *d = normal(0xFFFFFFFFu, 0xFFFFFFFFu);
	const u32 LARGA = 60000;
	cadena(d, 1000, LARGA);
	datos(d, 1000, 2, 'L');
	entrada(d, 0, "GRANDE  BIN", 0x20, 1000, LARGA * 512);
	if (monta(d)) {
		mira(0, "L-1: no monta");
		disco_libra(d);
		return;
	}
	FatEntrada e;
	fat_busca(&F, "GRANDE.BIN", &e);
	u32 antes = d->lecturas;
	int r = fat_lee(&F, &e, 0, X, 600);
	u32 lect = d->lecturas - antes;
	int letras = 1;
	for (int i = 0; i < 600; i++)
		letras &= X[i] == 'L';
	char q[300];
	snprintf(q, sizeof q, "leer 600 octetos de un archivo de %u grupos: %d octetos, bien, en %u lecturas (como mucho 1000)",
		 LARGA, r, lect);
	mira(r == 600 && letras && lect <= 1000, q);
	/* con la cadena rota más allá de lo leído, sigue diciendo que está rota */
	fat_pon(d, 50000, 0);
	monta(d);
	fat_busca(&F, "GRANDE.BIN", &e);
	mira(fat_lee(&F, &e, 0, X, 600) == FAT_E_CADENA, "L-1: la cadena se comprueba entera aunque se lea solo el principio");
	disco_libra(d);
}

int main(void)
{
	setvbuf(stdout, 0, _IOLBF, 0);
	printf("== fat.c contra discos hostiles (H1-H6) ==\n");
	h1();
	h2();
	h3();
	h4();
	h5();
	h6();
	t2();
	l1();
	printf("%d bien, %d mal\n", bien_n, mal_n);
	return mal_n ? 1 : 0;
}
