/* copiar.c - el Reproductor: «Copiar el CD» (copiar.h). Leer las pistas en
 * crudo (CD-DA: 2352 octetos por sector, que son 588 tramas estéreo de 16
 * bits) sin fiarse del todo del lector, y pasarlas al codificador (cod.h)
 * con su nombre y sus etiquetas.
 *
 * La lectura fiable (a la manera de cdparanoia, escrita aquí):
 *   - Se lee de 13 en 13 sectores (unos 30 K: lo que trae una orden por IDE
 *     y SATA; por USB el núcleo los pide de uno en uno).
 *   - Si la lectura falla (un rayón: el núcleo ya lo ha intentado dos veces),
 *     esos sectores se leen de uno en uno, hasta 20 veces cada uno, y vale
 *     el primero que sale igual en dos lecturas; si nunca salen dos iguales,
 *     se queda la última lectura buena (o silencio, si no salió ninguna) y
 *     la pista se marca como «con fallos».
 *   - Con «Lectura segura», además, cada tramo se lee dos veces (con un
 *     sector lejano en medio, para que el lector no dé lo de su caché) y los
 *     sectores que no salen iguales se tratan como los rayones. Es más
 *     lento, pero encuentra lo que el lector no dice (los lectores tapan
 *     muchos errores sin avisar: lo que solo se ve leyendo dos veces).
 * Las cuentas (sectores releídos, dudosos y sin arreglo) se enseñan al
 * acabar cada pista.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "copiar.h"
#include "util.h"

#define SECTOR 2352
#define TRAMAS_SECTOR 588
#define POR_VEZ 13
#define INTENTOS 20
#define GUARDADAS 4

int copia_prepara(copia_cd *c, char letra)
{
	int i, k = 0;

	memset(c, 0, sizeof *c);
	c->letra = letra;
	if (so_cd_toc(letra, &c->toc) || c->toc.pistas <= 0) {
		copia(c->error, sizeof c->error, "no hay un CD de música en el lector");
		return -1;
	}
	for (i = 0; i < c->toc.pistas && k < MAX_PISTAS_CD; i++) {
		u32 lba = c->toc.pista[i].lba, fin = c->toc.pista[i + 1].lba;

		if (c->toc.pista[i].control & 4)
			continue;	/* (de datos) */
		/* (un CD «mejorado»: la última de sonido acaba 11.400 sectores antes de la de datos) */
		if (i + 1 < c->toc.pistas && (c->toc.pista[i + 1].control & 4) && fin - lba > 11400)
			fin -= 11400;
		if (fin <= lba)
			continue;
		c->lba[k] = lba;
		c->sectores[k] = fin - lba;
		c->numero[k] = c->toc.pista[i].numero ? c->toc.pista[i].numero : i + 1;
		c->marcada[k] = 1;
		k++;
	}
	c->n = k;
	if (!k) {
		copia(c->error, sizeof c->error, "el CD no tiene pistas de sonido");
		return -1;
	}
	c->discid = cddb_id(&c->toc);
	cod_calidad_omision(&c->q, CF_MP3);
	c->q.kbps = 0;		/* MP3 VBR V2 de LAME: suena bien y no tarda */
	so_carpeta_musica(c->raiz, sizeof c->raiz);
	/* (sin carpeta de música, la raíz: mejor una MUSICA en ella) */
	{
		int n = (int)strlen(c->raiz);

		if (n && (c->raiz[n - 1] == so_separador() || c->raiz[n - 1] == ':'))
			anade(c->raiz, sizeof c->raiz, "MUSICA");
	}
	copia(c->servidor, sizeof c->servidor, "gnudb.gnudb.org");
	c->puerto = 8880;
	return 0;
}

int copia_nombres(copia_cd *c, int red, char *aviso, int cabe)
{
	static u8 texto[9216];
	int n;

	if (aviso && cabe)
		aviso[0] = 0;
	memset(&c->info, 0, sizeof c->info);
	n = so_cd_texto(c->letra, texto, sizeof texto);
	if (n > 0 && cdtext_lee(texto, (u32)n, c)) {
		c->info.de_donde = NOM_CDTEXT;
		return NOM_CDTEXT;
	}
	if (red) {
		char e[100];

		if (!cddb_consulta(c, e, sizeof e)) {
			c->info.de_donde = NOM_GNUDB;
			return NOM_GNUDB;
		}
		memset(&c->info, 0, sizeof c->info);
		if (aviso)
			fmt(aviso, cabe, "gnudb.org: %s", e);
	}
	return NOM_NINGUNO;
}

void copia_titulo(const copia_cd *c, int i, char *d, int cabe)
{
	if (i >= 0 && i < c->n && c->info.titulo[i][0])
		copia(d, cabe, c->info.titulo[i]);
	else
		fmt(d, cabe, "Pista %02d", i >= 0 && i < c->n ? c->numero[i] : 0);
}

const char *copia_artista(const copia_cd *c)
{
	return c->info.artista[0] ? c->info.artista : "Artista desconocido";
}

const char *copia_album(const copia_cd *c)
{
	static char t[32];

	if (c->info.album[0])
		return c->info.album;
	fmt(t, sizeof t, "CD %08x", c->discid);
	return t;
}

/* un trozo de la ruta: sin lo que no vale en un nombre de archivo (en UTF-8),
 * pasado al sistema, y sin lo que el sistema no ha sabido escribir (?) */
static void trozo_ruta(const char *utf, char *d, int cabe)
{
	char t[200], s[200];
	int i, k = 0;

	for (i = 0; utf[i] && k < (int)sizeof t - 1; i++) {
		char ch = utf[i];

		if (ch == '\\' || ch == '/' || ch == ':' || ch == '*' || ch == '?' || ch == '"' || ch == '<' || ch == '>' || ch == '|')
			ch = ch == ':' ? '-' : '_';
		if ((u8)ch < 32)
			ch = ' ';
		t[k++] = ch;
	}
	t[k] = 0;
	/* (sin espacios ni puntos al final, ni espacios delante; y no muy largo) */
	while (k > 0 && (t[k - 1] == ' ' || t[k - 1] == '.'))
		t[--k] = 0;
	i = 0;
	while (t[i] == ' ')
		i++;
	so_de_utf8(t + i, s, sizeof s);
	for (k = 0; s[k]; k++)
		if (s[k] == '?')
			s[k] = '_';
	if (k > 80) {
		s[80] = 0;
		while (k > 0 && (s[80 - 1] == ' ' || s[80 - 1] == '.'))
			s[80 - 1] = 0, k--;
	}
	copia(d, cabe, s[0] ? s : "_");
}

/* un nombre de 8+3 (el trozo de «max» letras): sin tildes, en mayúsculas,
 * solo letras y cifras */
static void corto(const char *utf, char *d, int max)
{
	int k = 0;

	while (*utf && k < max) {
		u32 u = llana(utf8_sig(&utf));

		if (u >= 'a' && u <= 'z')
			u -= 32;
		if ((u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9'))
			d[k++] = (char)u;
	}
	if (!k)
		d[k++] = '_';
	d[k] = 0;
}

static void carpeta_disco(copia_cd *c, char *d, int cabe)
{
	char a[100], b[100], sep[2] = { so_separador(), 0 };
	int n;

	if (c->cortos_carpetas) {
		corto(copia_artista(c), a, 8);
		corto(copia_album(c), b, 8);
	} else {
		trozo_ruta(copia_artista(c), a, sizeof a);
		trozo_ruta(copia_album(c), b, sizeof b);
	}
	copia(d, cabe, c->raiz);
	n = (int)strlen(d);
	if (n && d[n - 1] != sep[0])
		anade(d, cabe, sep);
	anade(d, cabe, a);
	anade(d, cabe, sep);
	anade(d, cabe, b);
}

static void ruta_sistema(copia_cd *c, int i, char *d, int cabe)
{
	char t[128], u[160], nom[120], sep[2] = { so_separador(), 0 };
	int j;

	carpeta_disco(c, d, cabe);
	copia_titulo(c, i, t, sizeof t);
	if (c->cortos_archivos) {
		char k[8], e[4];

		corto(t, k, 6);
		copia(e, sizeof e, cod_ext(c->q.formato));	/* (FLA: la extensión de 3) */
		fmt(nom, sizeof nom, "%02d%s.%s", c->numero[i] % 100, k, e);
		for (j = 0; nom[j]; j++)
			nom[j] = (char)mayus(nom[j]);
		anade(d, cabe, sep);
		anade(d, cabe, nom);
		return;
	}
	fmt(u, sizeof u, "%02d - %s", c->numero[i], t);
	trozo_ruta(u, nom, sizeof nom);
	anade(d, cabe, sep);
	anade(d, cabe, nom);
	anade(d, cabe, ".");
	anade(d, cabe, cod_ext(c->q.formato));
}

void copia_ruta_de(copia_cd *c, int i, char *d, int cabe)
{
	char s[MAX_RUTA];

	ruta_sistema(c, i, s, sizeof s);
	so_a_utf8(s, d, cabe);
}

/* ---- la lectura fiable ---- */

/* un sector, hasta que salga igual dos veces: 0 bien (dudoso, pero
 * arreglado), 1 sin arreglo. «antes»: lecturas que ya se tienen (las dos de
 * la lectura segura que no casaban), o NULL */
static int sector_fiable(copia_cd *c, u32 lba, u8 *d, const u8 *antes1, const u8 *antes2)
{
	u8 *g = c->b3;		/* GUARDADAS lecturas de antes */
	u8 *ahora = c->b3 + GUARDADAS * SECTOR;
	int n = 0, i, intento, hubo = 0;

	if (antes1)
		memcpy(g + (n++ % GUARDADAS) * SECTOR, antes1, SECTOR);
	if (antes2)
		memcpy(g + (n++ % GUARDADAS) * SECTOR, antes2, SECTOR);
	c->dudosos++;
	for (intento = 0; intento < INTENTOS; intento++) {
		c->reintentos++;
		if (so_cd_lee(c->letra, lba, 1, ahora))
			continue;
		hubo = 1;
		for (i = 0; i < n && i < GUARDADAS; i++)
			if (!memcmp(g + i * SECTOR, ahora, SECTOR)) {
				memcpy(d, ahora, SECTOR);
				return 0;
			}
		memcpy(g + (n++ % GUARDADAS) * SECTOR, ahora, SECTOR);
	}
	c->malos++;
	if (hubo)
		memcpy(d, ahora, SECTOR);	/* (la última que se pudo leer) */
	else if (n)
		memcpy(d, g + ((n - 1) % GUARDADAS) * SECTOR, SECTOR);
	else
		memset(d, 0, SECTOR);
	reg("copiar: el sector %u no sale igual dos veces (%d intentos)", lba, INTENTOS);
	return 1;
}

/* k sectores desde lba, a c->b1: los que no se han podido arreglar */
static u32 lee_tramo(copia_cd *c, u32 lba, u32 k)
{
	u32 s, malos = 0;
	int r1, r2;

	r1 = so_cd_lee(c->letra, lba, k, c->b1);
	if (!c->segura) {
		if (!r1)
			return 0;
		reg("copiar: falla la lectura de %u sectores desde el %u: de uno en uno", k, lba);
		for (s = 0; s < k; s++)
			malos += (u32)sector_fiable(c, lba + s, c->b1 + s * SECTOR, NULL, NULL);
		return malos;
	}
	/* (la segura) otra vez, con un sector lejano en medio: que no venga de la caché */
	{
		u32 fin = c->toc.pista[c->toc.pistas].lba, lejos;

		lejos = lba >= 12000 ? lba - 12000 : lba + 12000;
		if (lejos >= fin)
			lejos = fin > 1 ? fin / 2 : 0;
		so_cd_lee(c->letra, lejos, 1, c->b2);
	}
	r2 = so_cd_lee(c->letra, lba, k, c->b2);
	for (s = 0; s < k; s++) {
		u8 *a = c->b1 + s * SECTOR, *b = c->b2 + s * SECTOR;

		if (!r1 && !r2 && !memcmp(a, b, SECTOR))
			continue;
		malos += (u32)sector_fiable(c, lba + s, a, r1 ? NULL : a, r2 ? NULL : b);
	}
	return malos;
}

/* ---- las pistas ---- */
static void etiquetas_de(copia_cd *c, int i, cod_etiquetas *e)
{
	memset(e, 0, sizeof *e);
	copia_titulo(c, i, e->titulo, sizeof e->titulo);
	copia(e->artista, sizeof e->artista, c->info.artista_pista[i][0] ? c->info.artista_pista[i] : copia_artista(c));
	copia(e->artista_disco, sizeof e->artista_disco, copia_artista(c));
	copia(e->album, sizeof e->album, copia_album(c));
	copia(e->anyo, sizeof e->anyo, c->info.anyo);
	copia(e->genero, sizeof e->genero, c->info.genero);
	e->pista = c->numero[i];
	e->pistas = c->numero[c->n - 1];
	fmt(e->discid, sizeof e->discid, "%08x", c->discid);
}

static int abre_pista(copia_cd *c)
{
	cod_etiquetas e;

	ruta_sistema(c, c->actual, c->ruta, sizeof c->ruta);
	c->a = so_crea(c->ruta);
	if (!c->a && !c->cortos_archivos) {
		/* (el sistema no crea nombres largos: en 8+3) */
		c->cortos_archivos = 1;
		ruta_sistema(c, c->actual, c->ruta, sizeof c->ruta);
		c->a = so_crea(c->ruta);
		if (c->a)
			reg("copiar: sin nombres largos: %s", c->ruta);
	}
	if (!c->a) {
		char u[MAX_RUTA];

		so_a_utf8(c->ruta, u, sizeof u);
		fmt(c->error, sizeof c->error, "no se puede crear %s", u);
		return -1;
	}
	etiquetas_de(c, c->actual, &e);
	if (cod_abre(&c->cod, &c->q, c->a, &e, c->sectores[c->actual] * TRAMAS_SECTOR)) {
		fmt(c->error, sizeof c->error, "%s", c->cod.error);
		return -1;
	}
	c->sector = 0;
	c->t_pista = so_ms();
	c->resultado[c->actual] = PI_COPIANDO;
	c->malos_pista[c->actual] = 0;
	return 0;
}

static void cierra_pista(copia_cd *c, int borrar)
{
	cod_suelta(&c->cod);
	if (c->a) {
		so_cierra(c->a);
		c->a = NULL;
		if (borrar)
			so_borra(c->ruta);
	}
}

static void falla(copia_cd *c)
{
	if (c->actual >= 0 && c->actual < c->n)
		c->resultado[c->actual] = PI_MAL;
	cierra_pista(c, 1);
	c->estado = CO_ERROR;
	reg("copiar: %s", c->error);
}

/* la siguiente marcada desde «desde»; -1 si no hay */
static int siguiente(const copia_cd *c, int desde)
{
	int i;

	for (i = desde; i < c->n; i++)
		if (c->marcada[i])
			return i;
	return -1;
}

int copia_empieza(copia_cd *c)
{
	char d[MAX_RUTA], sep = so_separador();
	int i, k;

	c->total_sect = c->hechos_sect = 0;
	c->reintentos = c->dudosos = c->malos = 0;
	c->ms_leer = c->ms_codificar = c->ms_escribir = 0;
	c->hechas = 0;
	c->error[0] = 0;
	for (i = 0; i < c->n; i++) {
		c->resultado[i] = c->marcada[i] ? PI_ESPERA : PI_SALTADA;
		if (c->marcada[i])
			c->total_sect += c->sectores[i];
	}
	if (!c->total_sect) {
		copia(c->error, sizeof c->error, "no hay ninguna pista marcada");
		c->estado = CO_ERROR;
		return -1;
	}
	if (!c->b1)
		c->b1 = so_pide(POR_VEZ * SECTOR);
	if (!c->b2)
		c->b2 = so_pide(POR_VEZ * SECTOR);
	if (!c->b3)
		c->b3 = so_pide((GUARDADAS + 1) * SECTOR);
	if (!c->b1 || !c->b2 || !c->b3) {
		copia(c->error, sizeof c->error, "no hay memoria");
		c->estado = CO_ERROR;
		return -1;
	}
	/* las carpetas: Música, el artista y el disco (cada trozo, si no está);
	 * si no se pueden hacer con su nombre largo, en 8+3 */
	c->cortos_carpetas = c->cortos_archivos = 0;
	for (;;) {
		carpeta_disco(c, c->carpeta, sizeof c->carpeta);
		copia(d, sizeof d, c->carpeta);
		for (k = 1; d[k]; k++)
			if (d[k] == sep && d[k - 1] != ':' && k > 1) {
				d[k] = 0;
				if (!so_existe(d, NULL))
					so_haz_carpeta(d);
				d[k] = sep;
			}
		if (so_existe(d, NULL) || !so_haz_carpeta(d) || c->cortos_carpetas)
			break;
		c->cortos_carpetas = c->cortos_archivos = 1;
	}
	if (c->cortos_carpetas)
		reg("copiar: el sistema no hace carpetas con nombres largos: en 8+3, %s", c->carpeta);
	if (!so_existe(d, NULL)) {
		char u[MAX_RUTA];

		so_a_utf8(d, u, sizeof u);
		fmt(c->error, sizeof c->error, "no se puede hacer la carpeta %s", u);
		c->estado = CO_ERROR;
		return -1;
	}
	/* la lista del disco (.M3U), para tocarlo entero */
	{
		char m[MAX_RUTA], s2[2] = { sep, 0 }, b[100];

		copia(m, sizeof m, c->carpeta);
		anade(m, sizeof m, s2);
		if (c->cortos_carpetas) {
			corto(copia_album(c), b, 8);
			anade(m, sizeof m, b);
			anade(m, sizeof m, ".M3U");
		} else {
			trozo_ruta(copia_album(c), b, sizeof b);
			anade(m, sizeof m, b);
			anade(m, sizeof m, ".m3u");
		}
		c->lista_m3u = so_crea(m);
		if (c->lista_m3u)
			so_escribe(c->lista_m3u, "#EXTM3U\r\n", 9);
	}
	c->t0 = so_ms();
	c->actual = siguiente(c, 0);
	c->estado = CO_COPIANDO;
	if (abre_pista(c)) {
		falla(c);
		return -1;
	}
	reg("copiar: empieza (%d pistas marcadas, %u sectores) en %s", c->n, c->total_sect, c->carpeta);
	return 0;
}

static void apunta_m3u(copia_cd *c)
{
	char l[400], t[128], u[MAX_RUTA], s[MAX_RUTA];
	const char *base;

	if (!c->lista_m3u)
		return;
	copia_titulo(c, c->actual, t, sizeof t);
	fmt(l, sizeof l, "#EXTINF:%u,%s - %s\r\n", c->sectores[c->actual] / 75,
	    c->info.artista_pista[c->actual][0] ? c->info.artista_pista[c->actual] : copia_artista(c), t);
	so_a_utf8(c->ruta, u, sizeof u);
	base = base_de(u);
	/* (el nombre en UTF-8 en una .M3U, de las de siempre, en la página del sistema) */
	so_de_utf8(base, s, sizeof s);
	anade(l, sizeof l, s);
	anade(l, sizeof l, "\r\n");
	so_escribe(c->lista_m3u, l, (u32)strlen(l));
}

int copia_paso(copia_cd *c, u32 ms)
{
	u32 t0 = so_ms();

	if (c->estado != CO_COPIANDO)
		return 0;
	do {
		u32 quedan = c->sectores[c->actual] - c->sector, k = quedan > POR_VEZ ? POR_VEZ : quedan, malos, t1, t2;

		t1 = so_ms();
		malos = lee_tramo(c, c->lba[c->actual] + c->sector, k);
		t2 = so_ms();
		c->ms_leer += t2 - t1;
		if (cod_da(&c->cod, (const i16 *)c->b1, k * TRAMAS_SECTOR)) {
			fmt(c->error, sizeof c->error, "%s", c->cod.error);
			falla(c);
			return 0;
		}
		c->ms_codificar += so_ms() - t2;
		c->malos_pista[c->actual] += malos;
		c->sector += k;
		c->hechos_sect += k;
		if (c->sector >= c->sectores[c->actual]) {
			u32 t3 = so_ms();

			if (cod_acaba(&c->cod)) {
				fmt(c->error, sizeof c->error, "%s", c->cod.error);
				falla(c);
				return 0;
			}
			c->ms_codificar += so_ms() - t3;
			/* (lo de escribir en el disco, aparte) */
			c->ms_escribir += c->cod.ms_escribir;
			c->ms_codificar -= c->cod.ms_escribir < c->ms_codificar ? c->cod.ms_escribir : c->ms_codificar;
			apunta_m3u(c);
			cierra_pista(c, 0);
			c->resultado[c->actual] = c->malos_pista[c->actual] ? PI_MAL : PI_BIEN;
			c->hechas++;
			reg("copiar: pista %d hecha en %u ms (%u sectores sin arreglo)", c->numero[c->actual], so_ms() - c->t_pista, c->malos_pista[c->actual]);
			c->actual = siguiente(c, c->actual + 1);
			if (c->actual < 0) {
				if (c->lista_m3u) {
					so_cierra(c->lista_m3u);
					c->lista_m3u = NULL;
				}
				c->estado = CO_ACABADO;
				reg("copiar: acabado en %u ms (leer %u ms, codificar %u ms, escribir %u ms; %u sectores releídos, %u dudosos, %u sin arreglo)",
				    so_ms() - c->t0, c->ms_leer, c->ms_codificar, c->ms_escribir, c->reintentos, c->dudosos, c->malos);
				return 0;
			}
			if (abre_pista(c)) {
				falla(c);
				return 0;
			}
		}
	} while (so_ms() - t0 < ms);
	return 1;
}

void copia_cancela(copia_cd *c)
{
	if (c->estado != CO_COPIANDO)
		return;
	if (c->actual >= 0 && c->actual < c->n)
		c->resultado[c->actual] = PI_SALTADA;
	cierra_pista(c, 1);	/* (la pista a medias, fuera) */
	if (c->lista_m3u) {
		so_cierra(c->lista_m3u);
		c->lista_m3u = NULL;
	}
	c->estado = CO_CANCELADO;
	reg("copiar: cancelado");
}

void copia_suelta(copia_cd *c)
{
	if (c->estado == CO_COPIANDO)
		copia_cancela(c);
	cierra_pista(c, 0);
	so_suelta(c->b1);
	so_suelta(c->b2);
	so_suelta(c->b3);
	c->b1 = c->b2 = c->b3 = NULL;
}

u32 copia_va_pista(const copia_cd *c)
{
	if (c->estado != CO_COPIANDO || c->actual < 0 || !c->sectores[c->actual])
		return c->estado == CO_ACABADO ? 1000 : 0;
	return (u32)((u64)c->sector * 1000 / c->sectores[c->actual]);
}

u32 copia_va_total(const copia_cd *c)
{
	if (!c->total_sect)
		return 0;
	return (u32)((u64)c->hechos_sect * 1000 / c->total_sect);
}

u32 copia_queda_s(const copia_cd *c)
{
	u32 pasado;

	if (c->estado != CO_COPIANDO || !c->hechos_sect)
		return 0;
	pasado = so_ms() - c->t0;
	/* (hasta que haya algo que medir: 3 segundos o el 1 %) */
	if (pasado < 3000 && c->hechos_sect * 100 < c->total_sect)
		return 0;
	return (u32)((u64)pasado * (c->total_sect - c->hechos_sect) / c->hechos_sect / 1000) + 1;
}
