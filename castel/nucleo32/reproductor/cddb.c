/* cddb.c - el Reproductor: los nombres del disco para «Copiar el CD»
 * (copiar.h). Dos sitios:
 *
 *  - El CD-Text del disco (si lo lleva y el lector lo da: READ TOC con el
 *    formato 5, so_cd_texto): paquetes de 18 octetos (el tipo —0x80 los
 *    títulos, 0x81 los intérpretes, 0x8F el juego de letras—, la pista del
 *    primer texto, el número de orden, el bloque —el idioma— y la posición,
 *    12 octetos de texto y una suma CRC-16). Los textos van uno detrás de
 *    otro, acabados en 0: el del disco (la pista 0) y luego el de cada
 *    pista; un tabulador solo quiere decir «lo mismo que el anterior». Solo
 *    el primer bloque, en ISO-8859-1 (o ASCII).
 *
 *  - gnudb.org (la base de datos libre de los discos, la heredera de
 *    FreeDB: gratuita y sin cuenta), por CDDBP, el protocolo de CDDB, por TCP
 *    (gnudb.gnudb.org, puerto 8880): «cddb hello», «proto 6» (UTF-8),
 *    «cddb query» con el identificador del disco, dónde empieza cada pista
 *    (en 75 avos de segundo, con los 2 segundos de delante) y lo que dura
 *    el disco; y «cddb read» de lo que conteste. El identificador (el de
 *    FreeDB): la suma de las cifras de los segundos en que empieza cada
 *    pista, lo que dura y cuántas pistas.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "copiar.h"
#include "util.h"

static u32 suma_cifras(u32 n)
{
	u32 s = 0;

	while (n) {
		s += n % 10;
		n /= 10;
	}
	return s;
}

u32 cddb_id(const so_toc *t)
{
	u32 n = 0, tt;
	int i;

	if (t->pistas <= 0)
		return 0;
	for (i = 0; i < t->pistas; i++)
		n += suma_cifras((t->pista[i].lba + 150) / 75);
	tt = (t->pista[t->pistas].lba + 150) / 75 - (t->pista[0].lba + 150) / 75;
	return ((n % 255) << 24) | (tt << 8) | (u32)t->pistas;
}

/* el índice (en c) de la pista que en la tabla del disco va en el puesto
 * «toc» (0, la primera); -1 si es de datos o no está */
static int indice_toc(const copia_cd *c, int toc)
{
	int k;

	if (toc < 0 || toc >= c->toc.pistas)
		return -1;
	for (k = 0; k < c->n; k++)
		if (c->lba[k] == c->toc.pista[toc].lba)
			return k;
	return -1;
}

/* el índice de la pista con ese número; -1 si no */
static int indice_numero(const copia_cd *c, int num)
{
	int k;

	for (k = 0; k < c->n; k++)
		if (c->numero[k] == num)
			return k;
	return -1;
}

/* ===================================================== el CD-Text */
static u16 crc_ccitt(const u8 *d, int n)
{
	u16 c = 0;
	int i, b;

	for (i = 0; i < n; i++) {
		c ^= (u16)(d[i] << 8);
		for (b = 0; b < 8; b++)
			c = (u16)((c & 0x8000) ? (c << 1) ^ 0x1021 : c << 1);
	}
	return c;
}

static void pon_texto(copia_cd *c, int tipo, int pista, const char *t)
{
	char u[128];
	int k;

	latin1_a_utf8((const u8 *)t, (int)strlen(t), u, sizeof u);
	if (pista == 0) {
		if (tipo == 0x80)
			copia(c->info.album, sizeof c->info.album, u);
		else
			copia(c->info.artista, sizeof c->info.artista, u);
		return;
	}
	k = indice_numero(c, pista);
	if (k < 0)
		return;
	if (tipo == 0x80)
		copia(c->info.titulo[k], sizeof c->info.titulo[k], u);
	else
		copia(c->info.artista_pista[k], sizeof c->info.artista_pista[k], u);
}

int cdtext_lee(const u8 *d, u32 n, copia_cd *c)
{
	int tipos[2] = { 0x80, 0x81 }, ti, hay = 0, k;

	for (ti = 0; ti < 2; ti++) {
		char t[160], antes[160] = "";
		int lt = 0, pista = -1;
		u32 p;

		for (p = 0; p + 18 <= n; p += 18) {
			const u8 *q = d + p;
			int i;

			if (q[0] != tipos[ti] || ((q[3] >> 4) & 7) != 0 || (q[3] & 0x80))
				continue;	/* (otro tipo, otro idioma o de dos octetos por letra) */
			if ((u16)~crc_ccitt(q, 16) != (u16)(q[16] << 8 | q[17]) && (q[16] | q[17]))
				continue;	/* (mal leído) */
			if (pista < 0)
				pista = q[1] & 0x7F;
			for (i = 4; i < 16; i++) {
				if (q[i]) {
					if (lt < (int)sizeof t - 1)
						t[lt++] = (char)q[i];
					continue;
				}
				t[lt] = 0;
				if (!strcmp(t, "\t"))
					copia(t, sizeof t, antes);
				if (t[0]) {
					pon_texto(c, tipos[ti], pista, t);
					hay = 1;
				}
				copia(antes, sizeof antes, t);
				lt = 0;
				pista++;
			}
		}
	}
	/* (el intérprete de cada pista, si es el del disco, no hace falta) */
	for (k = 0; k < c->n; k++)
		if (!strcmp(c->info.artista_pista[k], c->info.artista))
			c->info.artista_pista[k][0] = 0;
	return hay;
}

/* ===================================================== gnudb.org (CDDBP) */
typedef struct {
	int con;
	char b[2048];
	int n, p;
} linea_red;

/* la línea siguiente (sin el fin de línea); 0 si va bien */
static int linea(linea_red *r, char *d, int cabe, u32 espera)
{
	int k = 0;
	u32 t0 = so_ms();

	for (;;) {
		while (r->p < r->n) {
			char ch = r->b[r->p++];

			if (ch == '\n') {
				while (k > 0 && d[k - 1] == '\r')
					k--;
				d[k] = 0;
				return 0;
			}
			if (k < cabe - 1)
				d[k++] = ch;
		}
		{
			int m = so_red_recibe(r->con, r->b, sizeof r->b, 500);

			if (m == -2) {
				if (so_ms() - t0 > espera)
					return -1;
				continue;
			}
			if (m <= 0)
				return -1;
			r->n = m;
			r->p = 0;
		}
	}
}

static int manda(linea_red *r, const char *t)
{
	return so_red_envia(r->con, t, (u32)strlen(t));
}

/* añade «v» a «d» (los campos que vienen en varias líneas) */
static void junta(char *d, int cabe, const char *v)
{
	anade(d, cabe, v);
}

static int empieza_por(const char *l, const char *p)
{
	return !strncmp(l, p, strlen(p));
}

int cddb_consulta(copia_cd *c, char *error, int cabe)
{
	linea_red r;
	char l[600], q[700], cat[24], id[16], dtitulo[300] = "";
	static char titulos[MAX_PISTAS_CD][260];
	int i, cod, varios;

	memset(&r, 0, sizeof r);
	error[0] = 0;
	r.con = so_red_conecta(c->servidor, c->puerto, 8000, error, cabe);
	if (r.con <= 0) {
		if (!error[0])
			copia(error, cabe, "no hay red");
		return -1;
	}
	if (linea(&r, l, sizeof l, 8000) || l[0] != '2')
		goto mal;
	if (manda(&r, "cddb hello hispados hispa-pentium Reproductor 1.0\r\n") || linea(&r, l, sizeof l, 8000) || l[0] != '2')
		goto mal;
	if (manda(&r, "proto 6\r\n") || linea(&r, l, sizeof l, 8000))
		goto mal;
	fmt(q, sizeof q, "cddb query %08x %d", c->discid, c->toc.pistas);
	for (i = 0; i < c->toc.pistas; i++) {
		char o[16];

		fmt(o, sizeof o, " %u", c->toc.pista[i].lba + 150);
		anade(q, sizeof q, o);
	}
	{
		char o[24];

		fmt(o, sizeof o, " %u\r\n", (c->toc.pista[c->toc.pistas].lba + 150) / 75);
		anade(q, sizeof q, o);
	}
	if (manda(&r, q) || linea(&r, l, sizeof l, 10000))
		goto mal;
	cod = a_entero(l);
	cat[0] = id[0] = 0;
	if (cod == 200) {
		/* «200 categoría id título» */
		const char *p = l + 4;
		int k = 0;

		while (*p && *p != ' ' && k < (int)sizeof cat - 1)
			cat[k++] = *p++;
		cat[k] = 0;
		while (*p == ' ')
			p++;
		k = 0;
		while (*p && *p != ' ' && k < (int)sizeof id - 1)
			id[k++] = *p++;
		id[k] = 0;
	} else if (cod == 210 || cod == 211) {
		/* varios: el primero */
		for (;;) {
			if (linea(&r, l, sizeof l, 8000))
				goto mal;
			if (!strcmp(l, "."))
				break;
			if (!cat[0]) {
				const char *p = l;
				int k = 0;

				while (*p && *p != ' ' && k < (int)sizeof cat - 1)
					cat[k++] = *p++;
				cat[k] = 0;
				while (*p == ' ')
					p++;
				k = 0;
				while (*p && *p != ' ' && k < (int)sizeof id - 1)
					id[k++] = *p++;
				id[k] = 0;
			}
		}
	} else {
		manda(&r, "quit\r\n");
		so_red_cierra(r.con);
		copia(error, cabe, cod == 202 ? "no conoce este disco" : "no contesta lo que se esperaba");
		return -1;
	}
	if (!cat[0] || !id[0])
		goto mal;
	fmt(q, sizeof q, "cddb read %s %s\r\n", cat, id);
	if (manda(&r, q) || linea(&r, l, sizeof l, 10000) || a_entero(l) != 210)
		goto mal;
	memset(&c->info, 0, sizeof c->info);
	memset(titulos, 0, sizeof titulos);
	copia(c->info.categoria, sizeof c->info.categoria, cat);
	for (;;) {
		if (linea(&r, l, sizeof l, 10000))
			goto mal;
		if (!strcmp(l, "."))
			break;
		if (l[0] == '#')
			continue;
		if (empieza_por(l, "DTITLE="))
			junta(dtitulo, sizeof dtitulo, l + 7);
		else if (empieza_por(l, "DYEAR="))
			copia(c->info.anyo, sizeof c->info.anyo, l + 6);
		else if (empieza_por(l, "DGENRE="))
			copia(c->info.genero, sizeof c->info.genero, l + 7);
		else if (empieza_por(l, "TTITLE")) {
			int n = a_entero(l + 6);
			const char *v = strchr(l, '=');

			if (v && n >= 0 && n < MAX_PISTAS_CD)
				junta(titulos[n], sizeof titulos[n], v + 1);
		}
	}
	manda(&r, "quit\r\n");
	so_red_cierra(r.con);
	/* «Artista / Disco» */
	{
		const char *s = strstr(dtitulo, " / ");

		if (s) {
			int k = (int)(s - dtitulo);

			if (k > (int)sizeof c->info.artista - 1)
				k = (int)sizeof c->info.artista - 1;
			memcpy(c->info.artista, dtitulo, (u32)k);
			c->info.artista[k] = 0;
			copia(c->info.album, sizeof c->info.album, s + 3);
		} else {
			copia(c->info.artista, sizeof c->info.artista, dtitulo);
			copia(c->info.album, sizeof c->info.album, dtitulo);
		}
	}
	/* las pistas (TTITLEn va por el puesto en la tabla: con las de datos);
	 * en los discos de varios, «Artista / Título» */
	{
		int con = 0;

		for (i = 0; i < c->toc.pistas && i < MAX_PISTAS_CD; i++)
			if (strstr(titulos[i], " / "))
				con++;
		varios = con * 2 > c->toc.pistas;
	}
	for (i = 0; i < c->toc.pistas && i < MAX_PISTAS_CD; i++) {
		int k = indice_toc(c, i);
		const char *s = varios ? strstr(titulos[i], " / ") : NULL;

		if (k < 0)
			continue;
		if (s) {
			int m = (int)(s - titulos[i]);

			if (m > 127)
				m = 127;
			memcpy(c->info.artista_pista[k], titulos[i], (u32)m);
			c->info.artista_pista[k][m] = 0;
			copia(c->info.titulo[k], sizeof c->info.titulo[k], s + 3);
		} else
			copia(c->info.titulo[k], sizeof c->info.titulo[k], titulos[i]);
		if (!strcmp(c->info.artista_pista[k], c->info.artista))
			c->info.artista_pista[k][0] = 0;
	}
	return 0;
mal:
	so_red_cierra(r.con);
	if (!error[0])
		copia(error, cabe, "la consulta no ha ido bien");
	return -1;
}
