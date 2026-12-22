/* =============================================================================
 *  gestdesc/cola.c - (GESTOR, 22/12/2026) la lista del gestor de descargas
 *  (cola.h): las descargas y sus paquetes, la cola con el motor común,
 *  comprobar lo bajado, guardarla y lo que mandan los demás.
 *  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 *  Lo que se guarda (GESTOR.LST, en la carpeta del motor del usuario: con
 *  usuarios, X:\USUARIOS\<suya>\AJUSTES\DESCARGAS; sin ellos,
 *  X:\DESCARGA\TRABAJOS), en UTF-8:
 *      GESTDESC 1
 *      simultaneas=2  limite=0  vigila=1      (una por línea)
 *      P <tab> abierto <tab> nombre           (los paquetes, por orden)
 *      D <tab> estado <tab> paquete <tab> fijo <tab> resultado <tab> escudo
 *        <tab> hecho <tab> total <tab> max <tab> huella <tab> destino <tab>
 *        dirección <tab> galleta <tab> error  (las descargas, por orden)
 *  Se escribe en GESTOR.NUE y luego pasa a llamarse GESTOR.LST (si se va la
 *  luz a medias, queda la de antes o la nueva entera).
 * ============================================================================= */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cola.h"

gd_item *gd[GD_MAX];
int gd_n;
gd_paquete gd_paq[GD_PAQ + 1];
int gd_simultaneas = 2;
unsigned gd_limite;
int gd_vigila = 1;
int gd_sucio;
const char *gd_error = "";

static char carpeta_lista[DSC_RUTA];
static dsc_info info;			/* (grande: fuera de la pila) */

/* ---- lo poco de textos ---- */
static void cp(char *d, const char *t, int cabe)
{
	int k = 0;
	if (cabe <= 0) return;
	while (t && t[k] && k < cabe - 1) { d[k] = t[k]; k++; }
	d[k] = 0;
}
static void cat(char *d, const char *t, int cabe) { int n = (int)strlen(d); if (n < cabe) cp(d + n, t, cabe - n); }
static int minus(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int iguales_sin_caja(const char *a, const char *b)
{
	while (*a && *b && minus((unsigned char)*a) == minus((unsigned char)*b)) { a++; b++; }
	return !*a && !*b;
}
static int empieza_sin_caja(const char *t, const char *p)
{
	while (*p) { if (minus((unsigned char)*t) != minus((unsigned char)*p)) return 0; t++; p++; }
	return 1;
}
static unsigned a_num(const char *t) { unsigned v = 0; while (*t >= '0' && *t <= '9') v = v * 10 + (unsigned)(*t++ - '0'); return v; }
/* sin letras de control (lo que va en un campo de GESTOR.LST) */
static void limpio(char *d, const char *t, int cabe)
{
	int k = 0;
	if (cabe <= 0) return;
	while (t && *t && k < cabe - 1) { d[k++] = (unsigned char)*t < ' ' || *t == 0x7F ? ' ' : *t; t++; }
	d[k] = 0;
}
static void serie(const char *f, const char *a, const char *b)
{
	char t[DSC_URL + DSC_RUTA + 200];
	snprintf(t, sizeof t, f, a ? a : "", b ? b : "");
	gd_serie(t);
}

const char *gd_nombre(const gd_item *it)
{
	const char *p = strrchr(it->destino, '\\');
	return p ? p + 1 : it->destino;
}
void gd_carpeta_de(const gd_item *it, char *d, int cabe)
{
	const char *p = strrchr(it->destino, '\\');
	int n = p ? (int)(p - it->destino) : 0;
	if (n == 2 && it->destino[1] == ':') n = 3;	/* («C:\») */
	if (n >= cabe) n = cabe - 1;
	memcpy(d, it->destino, (size_t)n);
	d[n] = 0;
}

/* =============================================================================
 *  La lista en el disco
 * ============================================================================= */
static void ruta_lista(char *d, int cabe, const char *ext)
{
	cp(d, carpeta_lista, cabe);
	cat(d, "\\GESTOR.", cabe);
	cat(d, ext, cabe);
}

int gd_inicia(void)
{
	if (dsc_carpeta(carpeta_lista, sizeof carpeta_lista)) { gd_error = "no se puede hacer la carpeta de las descargas del usuario"; return -1; }
	return 0;
}

static gd_item *nuevo_item(void)
{
	gd_item *it = calloc(1, sizeof *it);
	if (!it) return 0;
	it->motor = -1;
	it->c_m = -1;
	it->esc_t = -1;
	return it;
}
static void suelta_item(gd_item *it)
{
	if (!it) return;
	if (it->c_m >= 0) gd_cierra_archivo(it->c_m);
	free(it->galleta);
	free(it);
}

/* (GD-3) la galleta de la página (la sesión de una web, en claro) solo hace
 * falta para bajar: se suelta en cuanto la descarga acaba, falla sin reintento
 * posible (Escudo) o se cancela; así tampoco se queda en GESTOR.LST */
static void suelta_galleta(gd_item *it)
{
	if (!it->galleta) return;
	memset(it->galleta, 0, strlen(it->galleta));
	free(it->galleta);
	it->galleta = 0;
	gd_sucio = 1;
}
static int sin_galleta(const gd_item *it)
{
	return it->est == GD_HECHA || it->est == GD_CANCELADA || (it->est == GD_FALLIDA && it->res == GD_R_VIRUS);
}

/* (GD-5) el archivo de destino: con su unidad, sin letras de control ni
 * comillas (va entre comillas a Escudo) y sin pasarse de largo */
int gd_destino_vale(const char *r)
{
	int i;
	if (!r || !r[0]) { gd_error = "falta el archivo de destino"; return -1; }
	if (strlen(r) >= DSC_RUTA - 12) { gd_error = "la ruta del archivo es demasiado larga"; return -1; }
	if (!(((r[0] >= 'A' && r[0] <= 'Z') || (r[0] >= 'a' && r[0] <= 'z')) && r[1] == ':' && r[2] == '\\' && r[3])) { gd_error = "el archivo tiene que ir con su unidad (C:\\...)"; return -1; }
	for (i = 0; r[i]; i++) if ((unsigned char)r[i] < ' ' || r[i] == 0x7F || r[i] == '"') { gd_error = "la ruta del archivo lleva letras que no valen"; return -1; }
	return 0;
}

/* (J-2 de Claude 1) lo apartado de una descarga («mal») lo BORRA «Reintentar»:
 * de la lista guardada solo se toma si es lo que el gestor habría puesto, un
 * NOMBRE.MAL en la misma carpeta que el destino (nunca otra ruta cualquiera) */
static int mal_vale(const char *destino, const char *mal)
{
	const char *bd = strrchr(destino, '\\'), *bm = strrchr(mal, '\\');
	size_t l = strlen(mal);
	if (!bd || !bm || bd - destino != bm - mal) return 0;
	if (l < 5 || !iguales_sin_caja(mal + l - 4, ".MAL") || bm[1] == '.') return 0;
	{
		char a[DSC_RUTA], b[DSC_RUTA];
		size_t n = (size_t)(bd - destino);
		if (n >= sizeof a) return 0;
		memcpy(a, destino, n); a[n] = 0;
		memcpy(b, mal, n); b[n] = 0;
		return iguales_sin_caja(a, b);
	}
}

/* el campo k (desde 0) de una línea partida por tabuladores */
static const char *campo(char **f, int n, int k) { return k < n ? f[k] : ""; }

int gd_carga(void)
{
	char r[DSC_RUTA], *t, *p, *f[16];
	int largo, nf, mapa[GD_PAQ + 1], np = 0, k;
	ruta_lista(r, sizeof r, "LST");
	largo = dsc_largo(r);
	if (largo < 0) {
		ruta_lista(r, sizeof r, "NUE");	/* (se fue la luz entre guardar y cambiar el nombre) */
		largo = dsc_largo(r);
	}
	if (largo <= 0) return 0;
	if (largo > 8 << 20) { gd_error = "la lista guardada es demasiado grande"; return -1; }
	t = malloc((size_t)largo + 1);
	if (!t) { gd_error = "no hay memoria para la lista"; return -1; }
	if (dsc_lee_todo(r, t, largo + 1) < 0) { free(t); gd_error = "no se puede leer la lista"; return -1; }
	if (strncmp(t, "GESTDESC 1", 10)) { free(t); gd_error = "la lista guardada no es del gestor"; return -1; }
	for (k = 0; k <= GD_PAQ; k++) mapa[k] = 0;
	p = t;
	while (*p) {
		char *l = p, *q;
		while (*p && *p != '\n') p++;
		if (*p) *p++ = 0;
		q = l + strlen(l);
		if (q > l && q[-1] == '\r') q[-1] = 0;
		if (!strncmp(l, "simultaneas=", 12)) { k = (int)a_num(l + 12); gd_simultaneas = k < 1 ? 1 : k > 4 ? 4 : k; continue; }
		if (!strncmp(l, "limite=", 7)) { gd_limite = a_num(l + 7); if (gd_limite > 40000) gd_limite = 40000; continue; }
		if (!strncmp(l, "vigila=", 7)) { gd_vigila = l[7] == '1'; continue; }
		/* partirla */
		nf = 0;
		f[nf++] = l;
		for (q = l; *q && nf < 16; q++) if (*q == '\t') { *q = 0; f[nf++] = q + 1; }
		if (!strcmp(f[0], "P") && nf >= 3) {
			np++;
			if (np <= GD_PAQ) {
				int n = gd_paquete_nuevo(f[2]);
				mapa[np] = n;
				if (n) gd_paq[n].abierto = f[1][0] == '1';
			}
		} else if (!strcmp(f[0], "D") && nf >= 12 && gd_n < GD_MAX) {
			gd_item *it;
			unsigned e = a_num(campo(f, nf, 1)), pq = a_num(campo(f, nf, 2));
			if (!dsc_es_url(campo(f, nf, 11)) || !campo(f, nf, 10)[0] || strlen(campo(f, nf, 11)) >= DSC_URL - 1) continue;
			/* (GD-5) el destino, como al añadir (y lo apartado, igual) */
			if (gd_destino_vale(campo(f, nf, 10)) || (campo(f, nf, 14)[0] && gd_destino_vale(campo(f, nf, 14)))) {
				serie("gestdesc: de la lista guardada no se toma una descarga: %s", gd_error, 0);
				continue;
			}
			if (!(it = nuevo_item())) break;
			it->est = e == GD_BAJANDO ? GD_COLA : e == GD_ESCUDO ? GD_COMPRUEBA : e >= GD_COLA && e <= GD_CANCELADA ? (int)e : GD_COLA;
			it->paq = pq <= (unsigned)GD_PAQ ? mapa[pq] : 0;
			it->fijo = campo(f, nf, 3)[0] == '1';
			it->res = (int)a_num(campo(f, nf, 4));
			it->escudo = (int)a_num(campo(f, nf, 5));
			it->hecho = a_num(campo(f, nf, 6));
			it->total = a_num(campo(f, nf, 7));
			it->max = a_num(campo(f, nf, 8));
			cp(it->sha, campo(f, nf, 9), sizeof it->sha);
			cp(it->destino, campo(f, nf, 10), sizeof it->destino);
			cp(it->url, campo(f, nf, 11), sizeof it->url);
			/* (GD-3) la galleta, solo si aún hace falta (las listas de antes la guardaban siempre) */
			if (campo(f, nf, 12)[0]) {
				if (sin_galleta(it)) gd_sucio = 1;
				else { it->galleta = malloc(strlen(campo(f, nf, 12)) + 1); if (it->galleta) strcpy(it->galleta, campo(f, nf, 12)); }
			}
			cp(it->error, campo(f, nf, 13), sizeof it->error);
			cp(it->mal, campo(f, nf, 14), sizeof it->mal);
			/* (J-2) lo apartado: solo un NOMBRE.MAL de la carpeta del destino */
			if (it->mal[0] && !mal_vale(it->destino, it->mal)) {
				serie("gestdesc: de la lista guardada no se toma lo apartado de %s (no es un .MAL de su carpeta): %s", it->destino, it->mal);
				it->mal[0] = 0;
				gd_sucio = 1;
			}
			/* (GD-1) una lista de antes con «hecha» y la huella o el tamaño distintos: no es hecha */
			if (it->est == GD_HECHA && (it->res == GD_R_HUELLA_MAL || it->res == GD_R_TAMANO_MAL)) { it->est = GD_COMPRUEBA; gd_sucio = 1; }
			it->programa = dsc_es_programa(gd_nombre(it));
			if (it->est == GD_COMPRUEBA) it->c_hecho = 0;
			gd[gd_n++] = it;
		}
	}
	free(t);
	/* (un paquete sin descargas, fuera) */
	for (k = 1; k <= GD_PAQ; k++) if (gd_paq[k].usado) {
		int i, hay = 0;
		for (i = 0; i < gd_n; i++) if (gd[i]->paq == k) hay = 1;
		if (!hay) gd_paq[k].usado = 0;
	}
	{
		char n[16];
		snprintf(n, sizeof n, "%d", gd_n);
		serie("gestdesc: lista cargada, %s descargas", n, 0);
	}
	return 0;
}

int gd_guarda(void)
{
	char r[DSC_RUTA], nue[DSC_RUTA], err[260], *t;
	size_t cabe = 200, l = 0;
	int i, k, num[GD_PAQ + 1], np = 0, e;
	for (i = 0; i < gd_n; i++) cabe += strlen(gd[i]->url) + strlen(gd[i]->destino) + strlen(gd[i]->mal) + (gd[i]->galleta ? strlen(gd[i]->galleta) : 0) + 420;
	cabe += GD_PAQ * 110;
	t = malloc(cabe);
	if (!t) { gd_error = "no hay memoria para guardar la lista"; return -1; }
	l += (size_t)snprintf(t + l, cabe - l, "GESTDESC 1\r\nsimultaneas=%d\r\nlimite=%u\r\nvigila=%d\r\n", gd_simultaneas, gd_limite, gd_vigila);
	for (k = 1; k <= GD_PAQ; k++) {
		num[k] = 0;
		if (!gd_paq[k].usado) continue;
		num[k] = ++np;
		l += (size_t)snprintf(t + l, cabe - l, "P\t%d\t%s\r\n", gd_paq[k].abierto, gd_paq[k].nombre);
	}
	for (i = 0; i < gd_n && l < cabe - 1; i++) {
		gd_item *it = gd[i];
		limpio(err, it->error, sizeof err);
		/* (lo que estaba bajando, como en la cola: al abrir, sigue) */
		e = it->est == GD_BAJANDO ? GD_COLA : it->est == GD_ESCUDO ? GD_COMPRUEBA : it->est;
		l += (size_t)snprintf(t + l, cabe - l, "D\t%d\t%d\t%d\t%d\t%d\t%u\t%u\t%u\t%s\t%s\t%s\t%s\t%s\t%s\r\n", e,
				      it->paq >= 1 && it->paq <= GD_PAQ ? num[it->paq] : 0, it->fijo, it->res, it->escudo,
				      it->hecho, it->total, it->max, it->sha, it->destino, it->url,
				      it->galleta && !sin_galleta(it) ? it->galleta : "", err, it->mal);
	}
	if (l >= cabe) l = cabe - 1;
	ruta_lista(nue, sizeof nue, "NUE");
	ruta_lista(r, sizeof r, "LST");
	if (dsc_escribe_todo(nue, t, (unsigned)l)) { free(t); gd_error = "no se puede escribir la lista"; return -1; }
	free(t);
	dsc_borra(r);
	if (dsc_renombra(nue, r)) { gd_error = "no se puede poner la lista en su sitio"; return -1; }
	gd_sucio = 0;
	return 0;
}

/* =============================================================================
 *  Añadir
 * ============================================================================= */
static int es_hex(int c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

int gd_linea(const char *l, char *url, int cabe, char *sha)
{
	const char *p = l, *q;
	int n, k;
	url[0] = sha[0] = 0;
	while (*p == ' ' || *p == '\t' || *p == '\r') p++;
	if (!*p || *p == '\n' || *p == '#') return 0;
	for (q = p; *q && *q != ' ' && *q != '\t' && *q != '\r' && *q != '\n'; q++) ;
	n = (int)(q - p);
	if (n >= cabe || n >= DSC_URL - 1) return -1;
	memcpy(url, p, (size_t)n);
	url[n] = 0;
	if (!dsc_es_url(url)) { url[0] = 0; return -1; }
	/* (el servidor: algo detrás de «//», sin espacios ni letras de control) */
	p = strchr(url, ':');
	if (!p || p[1] != '/' || p[2] != '/' || !p[3] || p[3] == '/') { url[0] = 0; return -1; }
	for (k = 0; url[k]; k++) if ((unsigned char)url[k] < ' ' || url[k] == 0x7F) { url[0] = 0; return -1; }
	/* la huella, si la hay */
	p = q;
	while (*p == ' ' || *p == '\t') p++;
	if (!*p || *p == '\r' || *p == '\n') return 1;
	if (empieza_sin_caja(p, "sha256:") || empieza_sin_caja(p, "sha256=")) p += 7;
	else if (empieza_sin_caja(p, "sha-256:")) p += 8;
	else if (empieza_sin_caja(p, "sha256 ")) { p += 7; while (*p == ' ') p++; }
	for (k = 0; k < 64 && es_hex((unsigned char)p[k]); k++) sha[k] = (char)minus((unsigned char)p[k]);
	sha[k] = 0;
	q = p + k;
	while (*q == ' ' || *q == '\t' || *q == '\r') q++;
	if (k != 64 || (*q && *q != '\n')) { sha[0] = 0; return -2; }
	return 1;
}

int gd_paquete_nuevo(const char *nombre)
{
	int k;
	for (k = 1; k <= GD_PAQ; k++) if (!gd_paq[k].usado) {
		gd_paq[k].usado = 1;
		gd_paq[k].abierto = 1;
		limpio(gd_paq[k].nombre, nombre && nombre[0] ? nombre : "Paquete", sizeof gd_paq[k].nombre);
		gd_sucio = 1;
		return k;
	}
	gd_error = "hay demasiados paquetes (64)";
	return 0;
}

/* ¿lo tiene ya otra descarga de la lista (el mismo archivo o el mismo .PAR)? */
static int en_lista(const char *ruta)
{
	char a[DSC_RUTA + 8], b[DSC_RUTA + 8];
	int i;
	dsc_a_medias(ruta, ".PAR", a, sizeof a);
	for (i = 0; i < gd_n; i++) {
		if (iguales_sin_caja(gd[i]->destino, ruta)) return 1;
		dsc_a_medias(gd[i]->destino, ".PAR", b, sizeof b);
		if (iguales_sin_caja(a, b)) return 1;
	}
	return 0;
}
/* un nombre libre en el disco y en la lista: «foto.jpg», «foto (2).jpg»... */
static int libre(char *ruta, int cabe)
{
	char base[DSC_RUTA], ext[40], t[DSC_RUTA + 48];
	const char *e = strrchr(ruta, '.'), *b = strrchr(ruta, '\\');
	int k;
	if (!dsc_existe(ruta) && !en_lista(ruta)) return 0;
	cp(base, ruta, sizeof base);
	ext[0] = 0;
	if (e && (!b || e > b) && strlen(e) < 30) { cp(ext, e, sizeof ext); base[strlen(base) - strlen(ext)] = 0; }
	for (k = 2; k < 1000; k++) {
		snprintf(t, sizeof t, "%s (%d)%s", base, k, ext);
		if ((int)strlen(t) >= cabe || strlen(t) >= DSC_RUTA - 6) return -1;
		if (!dsc_existe(t) && !en_lista(t)) { cp(ruta, t, cabe); return 0; }
	}
	return -1;
}

int gd_anade(const char *url, const char *carpeta, const char *destino, const char *sha,
	     const char *galleta, unsigned max, int paq)
{
	char r[DSC_RUTA], n[220];
	gd_item *it;
	int i, donde;
	if (gd_n >= GD_MAX) { gd_error = "la lista está llena (256 descargas): quite las acabadas"; return -1; }
	while (url && *url == ' ') url++;
	if (!url || !dsc_es_url(url)) { gd_error = "solo se bajan direcciones http:// o https://"; return -1; }
	if (strlen(url) >= DSC_URL - 1) { gd_error = "la dirección es demasiado larga"; return -1; }
	for (i = 0; url[i]; i++) if ((unsigned char)url[i] < ' ' || url[i] == 0x7F) { gd_error = "la dirección lleva letras que no valen"; return -1; }
	if (destino && destino[0]) {
		cp(r, destino, sizeof r);
	} else {
		int l;
		if (!carpeta || !carpeta[0]) { gd_error = "falta la carpeta"; return -1; }
		cp(r, carpeta, sizeof r);
		l = (int)strlen(r);
		while (l > 3 && r[l - 1] == '\\') r[--l] = 0;
		if (l < 3 || r[1] != ':') { gd_error = "la carpeta tiene que ir con su unidad (C:\\...)"; return -1; }
		dsc_nombre_de_url(url, n, sizeof n);
		if (r[l - 1] != '\\') cat(r, "\\", sizeof r);
		cat(r, n, sizeof r);
	}
	if (gd_destino_vale(r)) return -1;	/* (GD-5) la misma que mira la lista guardada */
	if (r[0] >= 'a' && r[0] <= 'z' && r[1] == ':') r[0] = (char)(r[0] - 32);	/* (la unidad, en mayúscula) */
	if (libre(r, sizeof r)) { gd_error = "ya hay demasiados archivos con ese nombre"; return -1; }
	if (!(it = nuevo_item())) { gd_error = "no hay memoria"; return -1; }
	it->est = GD_COLA;
	it->fijo = destino && destino[0];
	it->paq = paq >= 1 && paq <= GD_PAQ && gd_paq[paq].usado ? paq : 0;
	it->max = max;
	cp(it->url, url, sizeof it->url);
	cp(it->destino, r, sizeof it->destino);
	if (sha) cp(it->sha, sha, sizeof it->sha);
	if (galleta && galleta[0] && (it->galleta = malloc(strlen(galleta) + 1))) limpio(it->galleta, galleta, (int)strlen(galleta) + 1);
	it->programa = dsc_es_programa(gd_nombre(it));
	/* (las de un paquete, juntas: detrás de la última suya) */
	donde = gd_n;
	if (it->paq) for (i = 0; i < gd_n; i++) if (gd[i]->paq == it->paq) donde = i + 1;
	for (i = gd_n; i > donde; i--) gd[i] = gd[i - 1];
	gd[donde] = it;
	gd_n++;
	gd_sucio = 1;
	serie("gestdesc: a la cola %s -> %s", url, r);
	return donde;
}

int gd_entrada(const char *texto)
{
	static char url[DSC_URL], gal[DSC_URL];
	char destino[DSC_RUTA], carpeta[DSC_RUTA], sha[80], paq[300], v[40];
	const char *p = texto;
	unsigned max = 0;
	int k, n;
	url[0] = gal[0] = destino[0] = carpeta[0] = sha[0] = paq[0] = 0;
	while (*p) {
		const char *l = p, *q;
		char *d = 0;
		int cabe = 0;
		while (*p && *p != '\n') p++;
		q = p;
		if (*p) p++;
		if (q > l && q[-1] == '\r') q--;
		if (!strncmp(l, "url=", 4)) { d = url; cabe = sizeof url; l += 4; }
		else if (!strncmp(l, "destino=", 8)) { d = destino; cabe = sizeof destino; l += 8; }
		else if (!strncmp(l, "carpeta=", 8)) { d = carpeta; cabe = sizeof carpeta; l += 8; }
		else if (!strncmp(l, "galleta=", 8)) { d = gal; cabe = sizeof gal; l += 8; }
		else if (!strncmp(l, "sha=", 4)) { d = sha; cabe = sizeof sha; l += 4; }
		else if (!strncmp(l, "paquete=", 8)) { d = paq; cabe = sizeof paq; l += 8; }
		else if (!strncmp(l, "max=", 4)) { d = v; cabe = sizeof v; l += 4; }
		if (!d) continue;
		n = (int)(q - l);
		/* (nada se recorta en silencio: una dirección o una ruta cortada sería otra) */
		if (n >= cabe) { gd_error = d == url ? "la dirección es demasiado larga" : d == paq ? "el nombre del paquete es demasiado largo (95 letras como mucho)" : "un valor de la entrada es demasiado largo"; return -1; }
		memcpy(d, l, (size_t)n);
		d[n] = 0;
		if (d == v) max = a_num(v);
	}
	if (sha[0]) {
		for (k = 0; k < 64 && es_hex((unsigned char)sha[k]); k++) sha[k] = (char)minus((unsigned char)sha[k]);
		if (k != 64 || sha[64]) sha[0] = 0;
	}
	if (!destino[0] && !carpeta[0] && dsc_carpeta_descargas(carpeta, sizeof carpeta)) { gd_error = "no se puede hacer la carpeta de las descargas"; return -1; }
	k = 0;
	/* (GD-8) el nombre del paquete: lo que cabe en la lista, y si no, se dice (nada se recorta en silencio) */
	if (strlen(paq) >= sizeof gd_paq[0].nombre) { gd_error = "el nombre del paquete es demasiado largo (95 letras como mucho)"; return -1; }
	if (paq[0]) {
		int j;
		for (j = 1; j <= GD_PAQ; j++) if (gd_paq[j].usado && iguales_sin_caja(gd_paq[j].nombre, paq)) k = j;
		if (!k) k = gd_paquete_nuevo(paq);
	}
	return gd_anade(url, carpeta, destino, sha, gal, max, k);
}

/* =============================================================================
 *  La cola: el motor, lo que acaba y lo que toca empezar
 * ============================================================================= */
static void a_medias_fuera(const gd_item *it)
{
	char p[DSC_RUTA + 8];
	dsc_a_medias(it->destino, ".PAR", p, sizeof p); dsc_borra(p);
	dsc_a_medias(it->destino, ".PAI", p, sizeof p); dsc_borra(p);
}

/* al acabar bien: el nombre que da el servidor (si no se ha dado uno), y la
 * extensión de su tipo si no la trae */
static void nombre_del_servidor(gd_item *it, const char *nombre, const char *tipo)
{
	char n[220], r[DSC_RUTA + 8], c[DSC_RUTA];
	const char *ext;
	if (it->fijo) return;
	/* (lo pone el servidor: saneado otra vez, sin carpetas, letras de control
	 * ni nombres del DOS; espacios, « (2)» y alias 8.3 como X~1.EXE valen) */
	dsc_nombre_seguro(nombre && nombre[0] ? nombre : gd_nombre(it), n, sizeof n);
	if (!n[0]) return;
	if (!strchr(n, '.') && (ext = dsc_ext_de_tipo(tipo))) { cat(n, ".", sizeof n); cat(n, ext, sizeof n); }
	if (!strcmp(n, gd_nombre(it))) return;
	gd_carpeta_de(it, c, sizeof c);
	cp(r, c, sizeof r);
	if (r[strlen(r) - 1] != '\\') cat(r, "\\", sizeof r);
	cat(r, n, sizeof r);
	if (strlen(r) >= DSC_RUTA - 12 || libre(r, sizeof r)) return;
	if (dsc_renombra(it->destino, r)) return;
	serie("gestdesc: con el nombre del servidor: %s -> %s", it->destino, r);
	cp(it->destino, r, sizeof it->destino);
	it->programa = dsc_es_programa(gd_nombre(it));
}

static void empieza_comprobar(gd_item *it)
{
	it->est = GD_COMPRUEBA;
	it->c_hecho = 0;
	it->res = GD_R_NADA;
	it->escudo = GD_E_NADA;
	if (it->c_m >= 0) gd_cierra_archivo(it->c_m);
	it->c_m = -1;
	sha256_empieza(&it->c_sha);
}

/* (GD-1) lo bajado no es lo que se pidió (la huella o el tamaño): se aparta
 * con otro nombre, NOMBRE.MAL (sin su extensión: ya no es un .EXE con su
 * nombre en la carpeta de descargas), sin pisar nada; si no se puede cambiar
 * el nombre, se borra. La descarga queda FALLIDA; «Reintentar» lo borra */
static void aparta(gd_item *it)
{
	char base[DSC_RUTA + 8], m[DSC_RUTA + 48], n[DSC_RUTA + 80];
	int k;
	it->mal[0] = 0;
	/* (un nombre que no esté en el disco: «X.MAL», «X (2).MAL»...) */
	dsc_a_medias(it->destino, "", base, sizeof base);
	snprintf(m, sizeof m, "%s.MAL", base);
	for (k = 2; k < 100 && dsc_existe(m); k++) snprintf(m, sizeof m, "%s (%d).MAL", base, k);
	if (k < 100 && strlen(m) < DSC_RUTA - 12 && !dsc_renombra(it->destino, m)) {
		cp(it->mal, m, sizeof it->mal);
		snprintf(n, sizeof n, ": apartado como %s (no lo abra)", strrchr(m, '\\') ? strrchr(m, '\\') + 1 : m);
		serie("gestdesc: apartado %s -> %s", it->destino, m);
	} else {
		dsc_borra(it->destino);
		snprintf(n, sizeof n, ": lo bajado se ha borrado");
		serie("gestdesc: no se puede apartar %s: borrado", it->destino, 0);
	}
	cat(it->error, n, sizeof it->error);
	it->est = GD_FALLIDA;
	it->escudo = GD_E_NADA;
	gd_sucio = 1;
}

static void acaba_comprobar(gd_item *it)
{
	char t[40], u[40];
	int e;
	if (it->c_m >= 0) gd_cierra_archivo(it->c_m);
	it->c_m = -1;
	if (it->total && it->c_hecho != it->total) {
		it->res = GD_R_TAMANO_MAL;
		gd_texto_tamano(it->c_hecho, t, sizeof t);
		gd_texto_tamano(it->total, u, sizeof u);
		snprintf(it->error, sizeof it->error, "el tamaño no coincide: tiene %s y el servidor dijo %s", t, u);
		serie("gestdesc: tamaño mal %s (%s)", it->destino, t);
	} else if (it->sha[0]) {
		unsigned char h[32];
		char x[65];
		sha256_acaba(&it->c_sha, h);
		sha256_hex(h, x);
		if (!strcmp(x, it->sha)) { it->res = GD_R_HUELLA_BIEN; serie("gestdesc: huella bien %s", it->destino, 0); }
		else {
			it->res = GD_R_HUELLA_MAL;
			snprintf(it->error, sizeof it->error, "la huella SHA-256 no coincide (da %s)", x);
			serie("gestdesc: huella mal %s (da %s)", it->destino, x);
		}
	} else it->res = GD_R_BIEN;
	if (!it->total) it->total = it->c_hecho;
	it->hecho = it->c_hecho;
	/* (GD-1) con la huella o el tamaño distintos NO es «hecha» ni se queda con
	 * su nombre: fallida y apartada (antes seguía, y quedaba como hecha) */
	if (it->res == GD_R_HUELLA_MAL || it->res == GD_R_TAMANO_MAL) { aparta(it); return; }
	/* Escudo, si está (sin esperar: se mira en gd_atiende) */
	e = gd_escudo_lanza(it->destino);
	if (e == -1) {
		it->escudo = GD_E_SIN;
		it->est = GD_HECHA;
		suelta_galleta(it);
		serie("gestdesc: hecha %s (sin Escudo)", it->destino, 0);
	} else if (e < 0) {
		it->escudo = GD_E_NO_REVISADO;	/* (JUNTA-0831, GD-4) Escudo está, pero no se ha revisado: no es «no está instalado» */
		it->est = GD_HECHA;
		suelta_galleta(it);
		serie("gestdesc: hecha %s (Escudo no se ha podido lanzar: NO revisada)", it->destino, 0);
	} else {
		it->esc_t = e;
		it->est = GD_ESCUDO;
	}
	gd_sucio = 1;
}

/* comprobar: un trozo cada vez (no se para la ventana con un archivo grande) */
static unsigned char trozo[32768];
static int comprueba(gd_item *it, int *presupuesto)
{
	int n;
	if (it->c_m < 0) {
		it->c_m = gd_abre_leer(it->destino);
		if (it->c_m < 0) {
			it->est = GD_FALLIDA;
			cp(it->error, "no se puede abrir lo bajado para comprobarlo", sizeof it->error);
			serie("gestdesc: no se puede comprobar %s", it->destino, 0);
			gd_sucio = 1;
			return 1;
		}
		/* (GD-1) al abrirlo se empieza siempre de cero: una descarga que se
		 * estaba comprobando al cerrar (o al cargar la lista) no traía la
		 * huella empezada, y daría «distinta» una que es buena */
		it->c_hecho = 0;
		sha256_empieza(&it->c_sha);
	}
	while (*presupuesto > 0) {
		n = gd_lee(it->c_m, trozo, sizeof trozo);
		if (n < 0) {
			gd_cierra_archivo(it->c_m);
			it->c_m = -1;
			it->est = GD_FALLIDA;
			cp(it->error, "no se puede leer lo bajado para comprobarlo", sizeof it->error);
			gd_sucio = 1;
			return 1;
		}
		if (n == 0) { acaba_comprobar(it); return 1; }
		if (it->sha[0]) sha256_da(&it->c_sha, trozo, (unsigned)n);
		it->c_hecho += (unsigned)n;
		*presupuesto -= n;
	}
	return 1;
}

static int activas(void)
{
	int i, n = 0;
	for (i = 0; i < gd_n; i++) if (gd[i]->motor >= 0) n++;
	return n;
}

int gd_atiende(void)
{
	int i, cambio = 0, act, presupuesto = 512 * 1024;
	unsigned ahora = gd_tics(), hz = gd_hz(), por;
	dsc_atiende();
	for (i = 0; i < gd_n; i++) {
		gd_item *it = gd[i];
		if (it->motor >= 0) {
			if (dsc_info_de(it->motor, &info)) { it->motor = -1; it->est = GD_FALLIDA; cp(it->error, "el motor la ha perdido", sizeof it->error); cambio = 1; continue; }
			if (info.hecho != it->hecho || info.total != it->total || strcmp(info.texto, it->texto)) cambio = 1;
			it->hecho = info.hecho;
			if (info.total) it->total = info.total;
			cp(it->texto, info.texto, sizeof it->texto);
			/* la velocidad: cada segundo, suavizada */
			if (!it->v_t || it->hecho < it->v_hecho) { it->v_t = ahora ? ahora : 1; it->v_hecho = it->hecho; }
			else if (ahora - it->v_t >= hz) {
				unsigned inst = (unsigned)((unsigned long long)(it->hecho - it->v_hecho) * hz / (ahora - it->v_t));
				it->vel = it->vel ? (it->vel * 2 + inst) / 3 : inst;
				it->v_t = ahora;
				it->v_hecho = it->hecho;
				cambio = 1;
			}
			switch (info.estado) {
			case DSC_HECHA:
				dsc_olvida(it->motor);
				it->motor = -1;
				it->vel = 0;
				serie("gestdesc: bajada %s", it->destino, 0);
				nombre_del_servidor(it, info.nombre, info.tipo);
				empieza_comprobar(it);
				cambio = gd_sucio = 1;
				break;
			case DSC_FALLIDA:
				dsc_olvida(it->motor);
				it->motor = -1;
				it->vel = 0;
				it->est = GD_FALLIDA;
				cp(it->error, info.error[0] ? info.error : "no se ha podido bajar", sizeof it->error);
				serie("gestdesc: no se ha podido %s: %s", it->destino, it->error);
				cambio = gd_sucio = 1;
				break;
			case DSC_CANCELADA:
				dsc_olvida(it->motor);
				it->motor = -1;
				it->vel = 0;
				it->est = GD_CANCELADA;
				it->hecho = 0;
				suelta_galleta(it);	/* (GD-3) */
				serie("gestdesc: cancelada %s", it->destino, 0);
				cambio = gd_sucio = 1;
				break;
			case DSC_PAUSADA:
				dsc_olvida(it->motor);
				it->motor = -1;
				it->vel = 0;
				it->est = it->al_cerrar ? GD_COLA : GD_PAUSA;
				serie(it->al_cerrar ? "gestdesc: parada al cerrar %s" : "gestdesc: en pausa %s", it->destino, 0);
				cambio = gd_sucio = 1;
				break;
			}
		} else if (it->est == GD_COMPRUEBA) {
			if (presupuesto > 0) cambio |= comprueba(it, &presupuesto);
		} else if (it->est == GD_ESCUDO) {
			int r = gd_escudo_acabado(it->esc_t);
			if (r < 0) continue;
			it->esc_t = -1;
			suelta_galleta(it);	/* (GD-3) acabada (o con algo malo: no se reintenta) */
			if (r == 1) {
				it->est = GD_FALLIDA;
				it->res = GD_R_VIRUS;
				cp(it->error, "Escudo ha encontrado algo malo: lo ha apartado (en la cuarentena)", sizeof it->error);
				serie("gestdesc: Escudo ha encontrado algo en %s", it->destino, 0);
			} else if (r == 0) {
				it->est = GD_HECHA;
				it->escudo = GD_E_LIMPIO;
				serie("gestdesc: hecha %s (Escudo: limpio)", it->destino, 0);
			} else {
				/* (cualquier otro código: Escudo no lo ha podido mirar; nunca «limpio») */
				char c[16];
				snprintf(c, sizeof c, "%d", r);
				it->est = GD_HECHA;
				/* (J-3 de Claude 1) el 5: «revisar las descargas» apagado en Escudo; se dice eso */
				it->escudo = r == 5 ? GD_E_APAGADO : GD_E_NO_REVISADO;
				if (r == 5) serie("gestdesc: hecha %s (Escudo tiene apagado revisar las descargas: sin revisar)", it->destino, 0);
				else serie("gestdesc: hecha %s (Escudo no ha podido revisarlo: código %s)", it->destino, c);
			}
			cambio = gd_sucio = 1;
		}
	}
	/* lo que toca empezar, por orden */
	act = activas();
	for (i = 0; i < gd_n && act < gd_simultaneas; i++) {
		gd_item *it = gd[i];
		if (it->est != GD_COLA || it->motor >= 0) continue;
		it->res = GD_R_NADA;	/* (se baja otra vez: lo de la comprobación de antes ya no vale) */
		it->motor = dsc_nueva(it->url, it->destino, it->max, it->galleta, 0);
		if (it->motor < 0) {
			it->est = GD_FALLIDA;
			cp(it->error, dsc_ultimo_error(), sizeof it->error);
			serie("gestdesc: no se puede empezar %s: %s", it->destino, it->error);
		} else {
			it->est = GD_BAJANDO;
			it->al_cerrar = 0;
			it->vel = it->v_t = 0;
			it->vel_puesta = 0;
			it->error[0] = 0;
			cp(it->texto, "Conectando", sizeof it->texto);
			serie("gestdesc: empieza %s", it->destino, 0);
			act++;
		}
		cambio = gd_sucio = 1;
	}
	/* el límite, repartido entre las que bajan */
	por = gd_limite && act ? gd_limite / (unsigned)act : 0;
	if (gd_limite && !por) por = 1;
	for (i = 0; i < gd_n; i++) {
		gd_item *it = gd[i];
		if (it->motor < 0 || it->vel_puesta == por + 1) continue;
		dsc_pon_velocidad(it->motor, por);
		it->vel_puesta = por + 1;	/* (+1: 0 es «sin poner») */
	}
	return cambio;
}

void gd_cierra(void)
{
	int i, quedan;
	unsigned t0 = gd_tics(), hz = gd_hz();
	for (i = 0; i < gd_n; i++) {
		gd_item *it = gd[i];
		if (it->motor >= 0 && it->est == GD_BAJANDO) { it->al_cerrar = 1; dsc_pausa(it->motor); }
		if (it->est == GD_ESCUDO && it->esc_t >= 0) it->est = GD_COMPRUEBA;	/* (se vuelve a comprobar al abrir) */
		if (it->c_m >= 0) { gd_cierra_archivo(it->c_m); it->c_m = -1; }
	}
	/* (el motor las acaba él si no paran en 3 s: lo bajado se queda) */
	for (;;) {
		dsc_atiende();
		quedan = 0;
		for (i = 0; i < gd_n; i++) {
			gd_item *it = gd[i];
			int e;
			if (it->motor < 0) continue;
			e = dsc_info_de(it->motor, &info) ? DSC_LIBRE : info.estado;
			if (e == DSC_BAJANDO) { quedan++; continue; }
			if (e == DSC_HECHA) it->est = GD_COMPRUEBA;	/* (acabó justo: se comprueba al abrir) */
			else if (it->est == GD_BAJANDO) { it->est = GD_COLA; serie("gestdesc: parada al cerrar %s", it->destino, 0); }
			if (e != DSC_LIBRE) it->hecho = info.hecho;
			dsc_olvida(it->motor);
			it->motor = -1;
		}
		if (!quedan || gd_tics() - t0 > hz * 5) break;
		gd_duerme();
	}
	for (i = 0; i < gd_n; i++) if (gd[i]->est == GD_BAJANDO) { gd[i]->est = GD_COLA; serie("gestdesc: parada al cerrar %s", gd[i]->destino, 0); }
	gd_guarda();
}

/* =============================================================================
 *  Lo que hace el usuario
 * ============================================================================= */
int gd_se_puede(int i, int que)
{
	gd_item *it;
	if (i < 0 || i >= gd_n) return 0;
	it = gd[i];
	switch (que) {
	case 'p': return it->est == GD_COLA || (it->est == GD_BAJANDO && it->motor >= 0);
	case 'r': return it->est == GD_PAUSA;
	case 'c': return it->est == GD_COLA || it->est == GD_BAJANDO || it->est == GD_PAUSA || (it->est == GD_FALLIDA && it->res != GD_R_VIRUS);
	case 'i': return (it->est == GD_FALLIDA && it->res != GD_R_VIRUS) || it->est == GD_CANCELADA;
	}
	return 0;
}
int gd_pausa(int i)
{
	if (!gd_se_puede(i, 'p')) return -1;
	if (gd[i]->est == GD_COLA) { gd[i]->est = GD_PAUSA; serie("gestdesc: en pausa %s", gd[i]->destino, 0); }
	else { dsc_pausa(gd[i]->motor); cp(gd[i]->texto, "Parando", sizeof gd[i]->texto); }
	gd_sucio = 1;
	return 0;
}
int gd_reanuda(int i)
{
	if (!gd_se_puede(i, 'r')) return -1;
	gd[i]->est = GD_COLA;
	gd[i]->error[0] = 0;
	serie("gestdesc: reanudada %s", gd[i]->destino, 0);
	gd_sucio = 1;
	return 0;
}
int gd_cancela(int i)
{
	gd_item *it;
	if (!gd_se_puede(i, 'c')) return -1;
	it = gd[i];
	if (it->motor >= 0) { dsc_cancela(it->motor); cp(it->texto, "Cancelando", sizeof it->texto); }
	else {
		a_medias_fuera(it);
		it->est = GD_CANCELADA;
		it->hecho = 0;
		suelta_galleta(it);	/* (GD-3) */
		serie("gestdesc: cancelada %s", it->destino, 0);
	}
	gd_sucio = 1;
	return 0;
}
int gd_reintenta(int i)
{
	gd_item *it;
	if (!gd_se_puede(i, 'i')) return -1;
	it = gd[i];
	/* (GD-1) lo apartado por la huella o el tamaño, fuera: se baja entero otra vez */
	if (it->mal[0] && mal_vale(it->destino, it->mal)) { dsc_borra(it->mal); serie("gestdesc: borrado lo apartado %s", it->mal, 0); it->mal[0] = 0; it->hecho = 0; }
	it->est = GD_COLA;
	it->res = GD_R_NADA;
	it->escudo = GD_E_NADA;
	it->error[0] = 0;
	serie("gestdesc: otra vez %s", it->destino, 0);
	gd_sucio = 1;
	return 0;
}
int gd_quita(int i)
{
	gd_item *it;
	int k, p;
	if (i < 0 || i >= gd_n) return -1;
	it = gd[i];
	if (it->motor >= 0) { dsc_olvida(it->motor); it->motor = -1; }	/* (acaba DESCARGA y borra lo de a medias) */
	if (it->est == GD_COLA || it->est == GD_BAJANDO || it->est == GD_PAUSA || it->est == GD_FALLIDA || it->est == GD_CANCELADA) a_medias_fuera(it);
	if (it->est == GD_ESCUDO && it->esc_t >= 0) it->esc_t = -1;	/* (Escudo acaba solo) */
	serie("gestdesc: quitada de la lista %s", it->destino, 0);
	p = it->paq;
	suelta_item(it);
	for (k = i; k < gd_n - 1; k++) gd[k] = gd[k + 1];
	gd_n--;
	if (p) {
		for (k = 0; k < gd_n; k++) if (gd[k]->paq == p) break;
		if (k == gd_n) gd_paq[p].usado = 0;
	}
	gd_sucio = 1;
	return 0;
}
void gd_quita_paquete(int p)
{
	int i;
	for (i = gd_n; i-- > 0;) if (gd[i]->paq == p) gd_quita(i);
	if (p >= 1 && p <= GD_PAQ) gd_paq[p].usado = 0;
	gd_sucio = 1;
}

/* el bloque de la descarga i: ella sola, o su paquete entero */
static void bloque(int i, int *a, int *b)
{
	int p = gd[i]->paq;
	*a = *b = i;
	if (p) {
		while (*a > 0 && gd[*a - 1]->paq == p) (*a)--;
		while (*b < gd_n - 1 && gd[*b + 1]->paq == p) (*b)++;
	}
	(*b)++;
}
/* [a, b) delante de [c, a) (c < a < b) */
static void gira(int c, int a, int b)
{
	static gd_item *t[GD_MAX];
	int k, n = 0;
	for (k = a; k < b; k++) t[n++] = gd[k];
	for (k = c; k < a; k++) t[n++] = gd[k];
	for (k = 0; k < n; k++) gd[c + k] = t[k];
}
int gd_mueve(int i, int paq, int arriba)
{
	int a, b, c, d;
	if (paq) {
		for (i = 0; i < gd_n && gd[i]->paq != paq; i++) ;
		if (i == gd_n) return 0;
	} else if (i < 0 || i >= gd_n) return 0;
	if (!paq && gd[i]->paq) {
		/* dentro de su paquete */
		int j = arriba ? i - 1 : i + 1;
		gd_item *t;
		if (j < 0 || j >= gd_n || gd[j]->paq != gd[i]->paq) return 0;
		t = gd[i]; gd[i] = gd[j]; gd[j] = t;
		gd_sucio = 1;
		return 1;
	}
	bloque(i, &a, &b);
	if (arriba) {
		if (a == 0) return 0;
		bloque(a - 1, &c, &d);
		gira(c, a, b);
	} else {
		if (b >= gd_n) return 0;
		bloque(b, &c, &d);
		gira(a, b, d);
	}
	gd_sucio = 1;
	return 1;
}

/* =============================================================================
 *  Los textos
 * ============================================================================= */
void gd_texto_tamano(unsigned n, char *d, int cabe)
{
	if (n >= 1024u * 1024 * 1024) snprintf(d, (size_t)cabe, "%u,%u GB", n >> 30, (unsigned)(((unsigned long long)(n & 0x3FFFFFFF) * 10) >> 30));
	else if (n >= 1024 * 1024) snprintf(d, (size_t)cabe, "%u,%u MB", n >> 20, ((n & 0xFFFFF) * 10) >> 20);
	else if (n >= 1024) snprintf(d, (size_t)cabe, "%u KB", (n + 1023) / 1024);
	else if (!n) snprintf(d, (size_t)cabe, "0 KB");
	else snprintf(d, (size_t)cabe, "0,%u KB", (n * 10 + 1023) / 1024 > 9 ? 9 : (n * 10 + 1023) / 1024);	/* (cabe en la columna: «0,6 KB») */
}
void gd_texto_tiempo(unsigned s, char *d, int cabe)
{
	if (s >= 3600) snprintf(d, (size_t)cabe, "%u h %u min", s / 3600, s % 3600 / 60);
	else if (s >= 60) snprintf(d, (size_t)cabe, "%u min %u s", s / 60, s % 60);
	else snprintf(d, (size_t)cabe, "%u s", s);
}
void gd_texto_estado(const gd_item *it, char *d, int cabe)
{
	switch (it->est) {
	case GD_COLA: cp(d, it->hecho ? "En cola (sigue donde iba)" : "En cola", cabe); break;
	case GD_BAJANDO: cp(d, it->texto[0] ? it->texto : "Bajando", cabe); break;
	case GD_PAUSA: cp(d, "En pausa", cabe); break;
	case GD_COMPRUEBA:
		snprintf(d, (size_t)cabe, "%s (%u %%)", it->sha[0] ? "Calculando la huella" : "Comprobando",
			 it->total ? (unsigned)((unsigned long long)it->c_hecho * 100 / it->total) : 0);
		break;
	case GD_ESCUDO: cp(d, "Escudo la revisa", cabe); break;
	case GD_HECHA:
		switch (it->res) {
		case GD_R_HUELLA_BIEN: cp(d, "Hecha: huella correcta", cabe); break;
		default: cp(d, it->programa ? "Hecha (programa: no se abre)" : "Hecha", cabe); break;
		}
		break;
	case GD_FALLIDA:
		if (it->res == GD_R_VIRUS) cp(d, "¡Escudo: algo malo!", cabe);
		else if (it->res == GD_R_HUELLA_MAL) cp(d, "Fallida: huella distinta", cabe);	/* (GD-1; el porqué y dónde queda apartada, abajo: it->error) */
		else if (it->res == GD_R_TAMANO_MAL) cp(d, "Fallida: tamaño distinto", cabe);
		else { cp(d, "No se ha podido: ", cabe); cat(d, it->error[0] ? it->error : "error", cabe); }
		break;
	case GD_CANCELADA: cp(d, "Cancelada", cabe); break;
	default: cp(d, "?", cabe); break;
	}
}
void gd_suma_paquete(int p, int *n, unsigned *hecho, unsigned *total, unsigned *vel, int *bajando, int *cola, int *hechas, int *mal)
{
	int i;
	*n = *bajando = *cola = *hechas = *mal = 0;
	*hecho = *total = *vel = 0;
	for (i = 0; i < gd_n; i++) {
		gd_item *it = gd[i];
		if (it->paq != p) continue;
		(*n)++;
		*hecho += it->est == GD_HECHA ? (it->total ? it->total : it->hecho) : it->hecho;
		*total += it->total;
		*vel += it->vel;
		if (it->est == GD_BAJANDO || it->est == GD_COMPRUEBA || it->est == GD_ESCUDO) (*bajando)++;
		else if (it->est == GD_COLA || it->est == GD_PAUSA) (*cola)++;
		else if (it->est == GD_HECHA && (it->res == GD_R_BIEN || it->res == GD_R_HUELLA_BIEN || it->res == GD_R_NADA)) (*hechas)++;
		else (*mal)++;
	}
}
