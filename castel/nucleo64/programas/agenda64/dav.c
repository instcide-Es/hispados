/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/agenda64/dav.c - Agenda 64: sincronizar con el móvil
 * por un servidor CalDAV (RFC 4791) y CardDAV (RFC 6352) que elija el
 * usuario (Nextcloud, Radicale, Baïkal, Fastmail, iCloud con contraseña de
 * aplicación...): HTTP/1.1 con Basic, siempre sobre TLS (comun64/tls64.h)
 * salvo un servidor de casa (localhost, 192.168..., 10..., .local).
 *
 *  1. Descubrir: PROPFIND current-user-principal en la dirección dada y en
 *     /.well-known/caldav y /.well-known/carddav (con sus redirecciones);
 *     del principal, calendar-home-set y addressbook-home-set; de ahí,
 *     PROPFIND Depth 1: los calendarios (con su nombre, color y getctag) y
 *     la primera libreta.
 *  2. Por cada calendario (y la libreta), por ETag: REPORT calendar-query
 *     (addressbook-query) con getetag (o PROPFIND si el servidor no sabe);
 *     lo de aquí en <carpeta>/.etags (archivo|href|etag|mtime):
 *       - nuevo allí: se trae (calendar-multiget / addressbook-multiget, de
 *         50 en 50; o GET uno a uno);
 *       - cambiado allí y no aquí: se trae; cambiado aquí y no allí: PUT con
 *         If-Match; cambiado en los dos: gana el más nuevo (LAST-MODIFIED;
 *         si no se sabe, el servidor) y se apunta en conflictos.txt;
 *       - nuevo aquí: PUT con If-None-Match: *; borrado aquí: DELETE con
 *         If-Match; borrado allí: se borra aquí (si aquí no ha cambiado; si
 *         ha cambiado, se vuelve a subir).
 *     Si el getctag no ha cambiado y aquí no hay nada nuevo, nada.
 *  3. Si el certificado es de una autoridad que no se conoce, se para y lo
 *     dice (dav_cert_desconocido): la ventana ofrece «Confiar en este
 *     certificado» (tls64_confia) y se prueba otra vez.
 * La contraseña, en cuenta.txt (0600) en la carpeta de la agenda. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <ctype.h>
#include <stdarg.h>
#include <dirent.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include "agenda.h"
#include "tls64.h"
#include "so.h"
#include "texto.h"
#include "xml.h"

CuentaDav cuenta;
void (*dav_dice)(const char *t);
char dav_error[400];
int dav_cert_desconocido;

static void di(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void di(const char *f, ...)
{
	char t[600];
	va_list a;

	va_start(a, f);
	vsnprintf(t, sizeof t, f, a);
	va_end(a);
	if (dav_dice)
		dav_dice(t);
	else
		fprintf(stderr, "agenda: %s\n", t);
}

/* ---- la cuenta ---- */
static void valor(const char *t, const char *k, char *d, size_t cabe)
{
	size_t n = strlen(k);
	const char *p = t;

	d[0] = 0;
	while (p && *p) {
		if (!strncmp(p, k, n) && p[n] == '=') {
			size_t j = 0;

			p += n + 1;
			while (*p && *p != '\n' && *p != '\r' && j + 1 < cabe)
				d[j++] = *p++;
			d[j] = 0;
			return;
		}
		p = strchr(p, '\n');
		if (p)
			p++;
	}
}

int cuenta_lee(void)
{
	char r[600], *t;
	size_t n;

	memset(&cuenta, 0, sizeof cuenta);
	snprintf(r, sizeof r, "%s/cuenta.txt", carpeta_agenda());
	t = lee_archivo(r, &n);
	if (!t)
		return -1;
	valor(t, "url", cuenta.url, sizeof cuenta.url);
	valor(t, "usuario", cuenta.usuario, sizeof cuenta.usuario);
	valor(t, "clave", cuenta.clave, sizeof cuenta.clave);
	valor(t, "calendarios", cuenta.cal_home, sizeof cuenta.cal_home);
	valor(t, "libreta", cuenta.libreta, sizeof cuenta.libreta);
	memset(t, 0, n);
	free(t);
	return cuenta.url[0] ? 0 : -1;
}

int cuenta_guarda(void)
{
	char r[600], t[1800];
	int k;

	snprintf(r, sizeof r, "%s/cuenta.txt", carpeta_agenda());
	k = snprintf(t, sizeof t, "url=%s\nusuario=%s\nclave=%s\ncalendarios=%s\nlibreta=%s\n", cuenta.url, cuenta.usuario, cuenta.clave,
		     cuenta.cal_home, cuenta.libreta);
	k = escribe_archivo(r, t, (size_t)k);
	memset(t, 0, sizeof t);
	return k;
}

/* ---- HTTP ---- */
typedef struct {
	char esquema[8], host[256], ruta[1200];
	unsigned puerto;
} Url;

static int parte_url(const char *u, Url *x)
{
	const char *p;
	size_t k;

	memset(x, 0, sizeof *x);
	if (!strncasecmp(u, "https://", 8)) {
		strcpy(x->esquema, "https");
		x->puerto = 443;
		u += 8;
	} else if (!strncasecmp(u, "http://", 7)) {
		strcpy(x->esquema, "http");
		x->puerto = 80;
		u += 7;
	} else {
		/* sin esquema: https */
		strcpy(x->esquema, "https");
		x->puerto = 443;
	}
	p = u;
	k = 0;
	if (*p == '[') {	/* IPv6 */
		p++;
		while (*p && *p != ']' && k + 1 < sizeof x->host)
			x->host[k++] = *p++;
		if (*p == ']')
			p++;
	} else
		while (*p && *p != '/' && *p != ':' && *p != '?' && k + 1 < sizeof x->host)
			x->host[k++] = *p++;
	x->host[k] = 0;
	if (*p == ':') {
		x->puerto = (unsigned)atoi(p + 1);
		while (*p && *p != '/')
			p++;
	}
	snprintf(x->ruta, sizeof x->ruta, "%s", *p == '/' ? p : "/");
	return x->host[0] && x->puerto ? 0 : -1;
}

/* ¿un servidor de casa? (donde se deja http:// sin cifrar): localhost, las
 * IP privadas de verdad (inet_pton, no por cómo empieza el nombre) y .local */
static int de_casa(const char *h)
{
	size_t n = strlen(h);
	unsigned char a[16];

	if (!strcmp(h, "localhost") || (n > 6 && !strcasecmp(h + n - 6, ".local")))
		return 1;
	if (inet_pton(AF_INET, h, a) == 1)
		return a[0] == 127 || a[0] == 10 || (a[0] == 192 && a[1] == 168) || (a[0] == 172 && (a[1] & 0xF0) == 16);
	if (inet_pton(AF_INET6, h, a) == 1)
		return !memcmp(a, "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\1", 16) || (a[0] & 0xFE) == 0xFC;
	return 0;
}

/* ¿es del mismo sitio que la cuenta? (solo ahí va la contraseña) */
static int mismo_origen(const Url *u)
{
	Url c;
	char b[500];

	if (strncasecmp(cuenta.url, "http://", 7) && strncasecmp(cuenta.url, "https://", 8))
		snprintf(b, sizeof b, "https://%s", cuenta.url);
	else
		snprintf(b, sizeof b, "%s", cuenta.url);
	if (parte_url(b, &c))
		return 0;
	return !strcasecmp(c.host, u->host) && c.puerto == u->puerto && !strcmp(c.esquema, u->esquema);
}

typedef struct {
	int estado;
	char etag[256];
	char location[1200];
	char *cuerpo;
	size_t n;
} Resp;

static void resp_suelta(Resp *r)
{
	free(r->cuerpo);
	memset(r, 0, sizeof *r);
}

static void b64(const char *s, char *d, size_t cabe)
{
	static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	size_t n = strlen(s), i, k = 0;

	for (i = 0; i < n && k + 5 < cabe; i += 3) {
		unsigned v = (unsigned)(unsigned char)s[i] << 16 | (i + 1 < n ? (unsigned)(unsigned char)s[i + 1] << 8 : 0) |
			     (i + 2 < n ? (unsigned char)s[i + 2] : 0);

		d[k++] = t[v >> 18 & 63];
		d[k++] = t[v >> 12 & 63];
		d[k++] = i + 1 < n ? t[v >> 6 & 63] : '=';
		d[k++] = i + 2 < n ? t[v & 63] : '=';
	}
	d[k] = 0;
}

typedef struct {
	int fd;
	tls64 *t;
} Con;

static int con_envia(Con *c, const void *d, size_t n)
{
	const char *p = d;

	if (c->t)
		return tls64_envia(c->t, d, n);
	while (n) {
		ssize_t r = write(c->fd, p, n);

		if (r <= 0) {
			if (r < 0 && errno == EINTR)
				continue;
			return -1;
		}
		p += r;
		n -= (size_t)r;
	}
	return 0;
}

static int con_recibe(Con *c, void *d, size_t n)
{
	if (c->t)
		return tls64_recibe(c->t, d, n, 30000);
	{
		ssize_t r;

		do
			r = read(c->fd, d, n);
		while (r < 0 && errno == EINTR);
		return (int)r;
	}
}

static void con_cierra(Con *c)
{
	if (c->t)
		tls64_cierra(c->t);
	else if (c->fd >= 0)
		close(c->fd);
	c->t = NULL;
	c->fd = -1;
}

static char *cabecera(char *cab, const char *nombre)
{
	size_t n = strlen(nombre);
	char *p = cab;

	while ((p = strchr(p, '\n'))) {
		p++;
		if (!strncasecmp(p, nombre, n) && p[n] == ':') {
			p += n + 1;
			while (*p == ' ' || *p == '\t')
				p++;
			return p;
		}
	}
	return NULL;
}

static void copia_valor(const char *p, char *d, size_t cabe)
{
	size_t k = 0;

	while (p && *p && *p != '\r' && *p != '\n' && k + 1 < cabe)
		d[k++] = *p++;
	d[k] = 0;
}

/* «chunked», en su sitio: el largo de lo que queda */
static size_t sin_trozos(char *d, size_t n)
{
	size_t i = 0, o = 0;

	while (i < n) {
		unsigned long t = strtoul(d + i, NULL, 16);
		char *e = memchr(d + i, '\n', n - i);

		if (!e)
			break;
		i = (size_t)(e - d) + 1;
		if (!t || t > n - i)
			break;
		memmove(d + o, d + i, t);
		o += t;
		i += t;
		if (i < n && d[i] == '\r')
			i++;
		if (i < n && d[i] == '\n')
			i++;
	}
	return o;
}

#define MAX_RESP (32u << 20)

/* una petición; 0 si ha llegado respuesta (r->estado), <0 si no */
static int pide(const char *metodo, const char *url, const char *cabs, const char *cuerpo, size_t n, Resp *r)
{
	Url u;
	Con c = { -1, NULL };
	char auth[400], cred[300], *pet, *buf = NULL, *fin_cab;
	size_t lp, tot = 0, cabe = 0;
	int k, cod;

	memset(r, 0, sizeof *r);
	if (parte_url(url, &u)) {
		snprintf(dav_error, sizeof dav_error, "La dirección «%s» no vale.", url);
		return -1;
	}
	for (const char *q = u.ruta; *q; q++)
		if ((unsigned char)*q < 32 || *q == 127) {
			snprintf(dav_error, sizeof dav_error, "El servidor da una dirección con caracteres raros: no se sigue.");
			return -1;
		}
	if (!mismo_origen(&u)) {
		snprintf(dav_error, sizeof dav_error, "El servidor manda a otro sitio (%s): no se le da la contraseña.", u.host);
		return -1;
	}
	if (!strcmp(u.esquema, "http") && !de_casa(u.host)) {
		snprintf(dav_error, sizeof dav_error, "«%s» va sin cifrar (http://): la contraseña iría a la vista. Use https://.", u.host);
		return -1;
	}
	c.fd = red64_tcp(u.host, u.puerto, 15000, dav_error, sizeof dav_error);
	if (c.fd < 0)
		return -1;
	if (!strcmp(u.esquema, "https")) {
		c.t = tls64_abre(c.fd, u.host, 15000, &cod, dav_error, sizeof dav_error);
		if (!c.t) {
			close(c.fd);
			if (cod == TLS64_E_DESCONOCIDO) {
				dav_cert_desconocido = 1;
				snprintf(cuenta.cert_dudoso, sizeof cuenta.cert_dudoso, "%s", u.host);
			}
			return -2;
		}
	}
	snprintf(cred, sizeof cred, "%s:%s", cuenta.usuario, cuenta.clave);
	b64(cred, auth, sizeof auth);
	memset(cred, 0, sizeof cred);
	lp = strlen(u.ruta) + strlen(u.host) + strlen(auth) + (cabs ? strlen(cabs) : 0) + 400;
	pet = malloc(lp);
	if (!pet) {
		con_cierra(&c);
		return -1;
	}
	{
		char hp[300];

		if (u.puerto == 443 || u.puerto == 80)
			snprintf(hp, sizeof hp, strchr(u.host, ':') ? "[%s]" : "%s", u.host);
		else
			snprintf(hp, sizeof hp, strchr(u.host, ':') ? "[%s]:%u" : "%s:%u", u.host, u.puerto);
		k = snprintf(pet, lp,
			     "%s %s HTTP/1.1\r\nHost: %s\r\nAuthorization: Basic %s\r\nUser-Agent: Hispa-64 Agenda/" AGENDA_VERSION
			     "\r\nAccept: */*\r\nConnection: close\r\nContent-Length: %zu\r\n%s\r\n",
			     metodo, u.ruta, hp, auth, n, cabs ? cabs : "");
	}
	memset(auth, 0, sizeof auth);
	if (con_envia(&c, pet, (size_t)k) || (n && con_envia(&c, cuerpo, n))) {
		memset(pet, 0, lp);
		free(pet);
		con_cierra(&c);
		snprintf(dav_error, sizeof dav_error, "Se ha cortado la conexión con %s.", u.host);
		return -1;
	}
	memset(pet, 0, lp);
	free(pet);
	for (;;) {
		int g;

		if (tot + 65536 + 1 > cabe) {
			char *q;

			if (cabe >= MAX_RESP)
				break;
			cabe = cabe ? cabe * 2 : 131072;
			q = realloc(buf, cabe);
			if (!q)
				break;
			buf = q;
		}
		g = con_recibe(&c, buf + tot, 65536);
		if (g <= 0)
			break;
		tot += (size_t)g;
	}
	con_cierra(&c);
	if (!buf || tot < 12 || strncmp(buf, "HTTP/1.", 7)) {
		free(buf);
		snprintf(dav_error, sizeof dav_error, "%s no contesta como un servidor web.", u.host);
		return -1;
	}
	buf[tot] = 0;
	r->estado = atoi(buf + 9);
	fin_cab = strstr(buf, "\r\n\r\n");
	if (!fin_cab) {
		free(buf);
		snprintf(dav_error, sizeof dav_error, "La respuesta de %s llega cortada.", u.host);
		return -1;
	}
	*fin_cab = 0;
	copia_valor(cabecera(buf, "ETag"), r->etag, sizeof r->etag);
	copia_valor(cabecera(buf, "Location"), r->location, sizeof r->location);
	{
		char *te = cabecera(buf, "Transfer-Encoding");
		char *cl = cabecera(buf, "Content-Length");
		size_t largo = tot - (size_t)(fin_cab + 4 - buf);

		r->cuerpo = malloc(largo + 1);
		if (r->cuerpo) {
			memcpy(r->cuerpo, fin_cab + 4, largo);
			if (te && !strncasecmp(te, "chunked", 7))
				largo = sin_trozos(r->cuerpo, largo);
			else if (cl && (size_t)atol(cl) < largo)
				largo = (size_t)atol(cl);
			r->cuerpo[largo] = 0;
			r->n = largo;
		}
	}
	free(buf);
	return 0;
}

/* la dirección entera de un href (que puede ser una ruta o una URL) desde la de «base» */
static void absoluta(const char *base, const char *href, char *d, size_t cabe)
{
	Url u;

	if (!strncasecmp(href, "http://", 7) || !strncasecmp(href, "https://", 8)) {
		snprintf(d, cabe, "%s", href);
		return;
	}
	parte_url(base, &u);
	if (href[0] == '/')
		snprintf(d, cabe, "%s://%s%s%s:%u%s", u.esquema, strchr(u.host, ':') ? "[" : "", u.host, strchr(u.host, ':') ? "]" : "",
			 u.puerto, href);
	else {
		char r[1200], *p;

		snprintf(r, sizeof r, "%s", u.ruta);
		p = strrchr(r, '/');
		if (p)
			p[1] = 0;
		snprintf(d, cabe, "%s://%s:%u%s%s", u.esquema, u.host, u.puerto, r, href);
	}
}

/* solo la ruta de un href (para compararlos) */
static void ruta_de(const char *href, char *d, size_t cabe)
{
	if (!strncasecmp(href, "http://", 7) || !strncasecmp(href, "https://", 8)) {
		Url u;

		parte_url(href, &u);
		snprintf(d, cabe, "%s", u.ruta);
	} else
		snprintf(d, cabe, "%s", href);
}

static const char *const XCAB = "Content-Type: application/xml; charset=utf-8\r\n";

static int propfind(const char *url, int hondo, const char *props, Resp *r)
{
	char cab[160], *cu;
	size_t n;
	int k, i;

	n = strlen(props) + 400;
	cu = malloc(n);
	if (!cu)
		return -1;
	k = snprintf(cu, n,
		     "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<d:propfind xmlns:d=\"DAV:\" xmlns:c=\"urn:ietf:params:xml:ns:caldav\" "
		     "xmlns:card=\"urn:ietf:params:xml:ns:carddav\" xmlns:cs=\"http://calendarserver.org/ns/\" "
		     "xmlns:ic=\"http://apple.com/ns/ical/\"><d:prop>%s</d:prop></d:propfind>",
		     props);
	snprintf(cab, sizeof cab, "%sDepth: %d\r\n", XCAB, hondo);
	/* (con las redirecciones: hasta 5) */
	{
		char u[1200];

		snprintf(u, sizeof u, "%s", url);
		for (i = 0; i < 5; i++) {
			int e = pide("PROPFIND", u, cab, cu, (size_t)k, r);

			if (e) {
				free(cu);
				return e;
			}
			if ((r->estado == 301 || r->estado == 302 || r->estado == 307 || r->estado == 308) && r->location[0]) {
				char nu[1200];

				absoluta(u, r->location, nu, sizeof nu);
				snprintf(u, sizeof u, "%s", nu);
				resp_suelta(r);
				continue;
			}
			break;
		}
		if (i == 5) {
			free(cu);
			snprintf(dav_error, sizeof dav_error, "Demasiadas redirecciones desde %s.", url);
			return -1;
		}
		/* (la dirección final, en location: para lo relativo) */
		snprintf(r->location, sizeof r->location, "%s", u);
	}
	free(cu);
	return 0;
}

/* el texto de un nodo (malloc) */
static char *texto_de(const xml_nodo *n)
{
	bufer b = { 0 };
	char *t;

	if (!n)
		return strdup("");
	xml_texto(n, &b);
	t = malloc(b.n + 1);
	if (t) {
		if (b.n)
			memcpy(t, b.d, b.n);
		t[b.n] = 0;
	}
	buf_suelta(&b);
	/* (sin los espacios de alrededor) */
	if (t) {
		char *p = t, *e;

		while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')
			p++;
		memmove(t, p, strlen(p) + 1);
		e = t + strlen(t);
		while (e > t && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '\t'))
			*--e = 0;
	}
	return t;
}

/* lo que hay en una respuesta: por cada <response>, su href y su <prop> de 200 */
typedef void (*cada_resp)(void *u, const char *href, const xml_nodo *prop);

static int recorre(const Resp *r, cada_resp f, void *u)
{
	xml_doc *x;
	xml_nodo *raiz, *re;
	int n = 0;

	if (r->estado != 207 || !r->cuerpo)
		return -1;
	x = xml_lee(r->cuerpo, (u32)r->n);
	if (!x)
		return -1;
	raiz = xml_raiz(x);
	if (!raiz || !xml_es(raiz, "multistatus")) {
		xml_suelta(x);
		return -1;
	}
	for (re = xml_hijo(raiz, "response"); re; re = xml_sig(re, "response")) {
		xml_nodo *ps, *h = xml_hijo(re, "href");
		char *href = texto_de(h);

		for (ps = xml_hijo(re, "propstat"); ps; ps = xml_sig(ps, "propstat")) {
			xml_nodo *st = xml_hijo(ps, "status");
			char *s = texto_de(st);

			if (!st || strstr(s, " 200"))
				f(u, href, xml_hijo(ps, "prop"));
			free(s);
		}
		n++;
		free(href);
	}
	xml_suelta(x);
	return n;
}

typedef struct {
	char principal[1200], cal_home[1200], libreta_home[1200];
} Desc;

static void de_principal(void *u, const char *href, const xml_nodo *p)
{
	Desc *d = u;
	xml_nodo *n;

	(void)href;
	if (!p)
		return;
	if ((n = xml_hijo(p, "current-user-principal")) && (n = xml_hijo(n, "href"))) {
		char *t = texto_de(n);

		snprintf(d->principal, sizeof d->principal, "%s", t);
		free(t);
	}
	if ((n = xml_hijo(p, "calendar-home-set")) && (n = xml_hijo(n, "href"))) {
		char *t = texto_de(n);

		snprintf(d->cal_home, sizeof d->cal_home, "%s", t);
		free(t);
	}
	if ((n = xml_hijo(p, "addressbook-home-set")) && (n = xml_hijo(n, "href"))) {
		char *t = texto_de(n);

		snprintf(d->libreta_home, sizeof d->libreta_home, "%s", t);
		free(t);
	}
}

static int descubre(void)
{
	Desc d;
	Resp r;
	char u[1200], base[1200];
	const char *pruebas[3];
	int i, e;
	Url x;

	memset(&d, 0, sizeof d);
	if (strncasecmp(cuenta.url, "http://", 7) && strncasecmp(cuenta.url, "https://", 8))
		snprintf(base, sizeof base, "https://%s", cuenta.url);	/* (sin esquema) */
	else
		snprintf(base, sizeof base, "%s", cuenta.url);
	if (parte_url(base, &x)) {
		snprintf(dav_error, sizeof dav_error, "La dirección del servidor no vale.");
		return -1;
	}
	pruebas[0] = base;
	pruebas[1] = "/.well-known/caldav";
	pruebas[2] = "/.well-known/carddav";
	for (i = 0; i < 3 && !d.principal[0]; i++) {
		absoluta(base, pruebas[i], u, sizeof u);
		e = propfind(u, 0, "<d:current-user-principal/>", &r);
		if (e == -2)
			return -1;
		if (e)
			continue;
		if (r.estado == 401) {
			resp_suelta(&r);
			snprintf(dav_error, sizeof dav_error, "El servidor no acepta el usuario o la contraseña.");
			return -1;
		}
		recorre(&r, de_principal, &d);
		if (d.principal[0]) {
			char a[1200];

			absoluta(r.location, d.principal, a, sizeof a);
			snprintf(d.principal, sizeof d.principal, "%s", a);
		}
		resp_suelta(&r);
	}
	if (!d.principal[0]) {
		if (!dav_error[0])
			snprintf(dav_error, sizeof dav_error, "No se encuentra el calendario en %s (¿es la dirección de CalDAV?).", x.host);
		return -1;
	}
	di("el principal: %s", d.principal);
	e = propfind(d.principal, 0, "<c:calendar-home-set/><card:addressbook-home-set/>", &r);
	if (e)
		return -1;
	recorre(&r, de_principal, &d);
	if (d.cal_home[0])
		absoluta(r.location, d.cal_home, cuenta.cal_home, sizeof cuenta.cal_home);
	if (d.libreta_home[0])
		absoluta(r.location, d.libreta_home, cuenta.libreta, sizeof cuenta.libreta);
	resp_suelta(&r);
	di("los calendarios: %s; los contactos: %s", cuenta.cal_home[0] ? cuenta.cal_home : "(ninguno)",
	   cuenta.libreta[0] ? cuenta.libreta : "(ninguno)");
	return cuenta.cal_home[0] || cuenta.libreta[0] ? 0 : -1;
}

/* ---- las colecciones ---- */
typedef struct {
	char href[1200], nombre[96], ctag[128];
	uint32_t color;
	int es_cal, es_libreta;
} Coleccion;

typedef struct {
	Coleccion v[24];
	int n;
} Colecciones;

static void de_coleccion(void *u, const char *href, const xml_nodo *p)
{
	Colecciones *l = u;
	xml_nodo *rt, *n;
	Coleccion *c;
	int i;

	if (!p || !(rt = xml_hijo(p, "resourcetype")))
		return;
	for (i = 0; i < l->n; i++)
		if (!strcmp(l->v[i].href, href))
			break;
	if (i == l->n) {
		if (l->n >= 24)
			return;
		memset(&l->v[l->n], 0, sizeof l->v[0]);
		snprintf(l->v[l->n].href, sizeof l->v[0].href, "%s", href);
		l->n++;
	}
	c = &l->v[i];
	if (xml_hijo(rt, "calendar"))
		c->es_cal = 1;
	if (xml_hijo(rt, "addressbook"))
		c->es_libreta = 1;
	if ((n = xml_hijo(p, "displayname"))) {
		char *t = texto_de(n);

		snprintf(c->nombre, sizeof c->nombre, "%s", t);
		free(t);
	}
	if ((n = xml_hijo(p, "getctag"))) {
		char *t = texto_de(n);

		snprintf(c->ctag, sizeof c->ctag, "%s", t);
		free(t);
	}
	if ((n = xml_hijo(p, "calendar-color"))) {
		char *t = texto_de(n);

		if (t[0] == '#' && strlen(t) >= 7) {
			char h[7];

			memcpy(h, t + 1, 6);
			h[6] = 0;
			c->color = (uint32_t)strtoul(h, NULL, 16);
		}
		free(t);
	}
}

static int colecciones(const char *home, Colecciones *l)
{
	Resp r;

	memset(l, 0, sizeof *l);
	if (propfind(home, 1, "<d:resourcetype/><d:displayname/><cs:getctag/><ic:calendar-color/>", &r))
		return -1;
	if (r.estado != 207) {
		snprintf(dav_error, sizeof dav_error, "El servidor dice %d al pedir las colecciones.", r.estado);
		resp_suelta(&r);
		return -1;
	}
	recorre(&r, de_coleccion, l);
	{
		int i;

		for (i = 0; i < l->n; i++) {
			char a[1200];

			absoluta(r.location, l->v[i].href, a, sizeof a);
			snprintf(l->v[i].href, sizeof l->v[i].href, "%s", a);
		}
	}
	resp_suelta(&r);
	return 0;
}

/* ---- el índice de una carpeta (.etags) ---- */
typedef struct {
	char archivo[200], href[600], etag[200];
	long mtime;
	int visto;		/* (está en el servidor ahora) */
} Entrada;

typedef struct {
	Entrada *v;
	int n, cabe;
} Indice;

static Entrada *entrada_nueva(Indice *x)
{
	if (x->n == x->cabe) {
		int c = x->cabe ? x->cabe * 2 : 32;
		Entrada *q = realloc(x->v, (size_t)c * sizeof *q);

		if (!q)
			return NULL;
		x->v = q;
		x->cabe = c;
	}
	memset(&x->v[x->n], 0, sizeof x->v[0]);
	return &x->v[x->n++];
}

static void indice_lee(const char *dir, Indice *x)
{
	char r[700], *t, *p;
	size_t n;

	memset(x, 0, sizeof *x);
	snprintf(r, sizeof r, "%s/.etags", dir);
	t = lee_archivo(r, &n);
	for (p = t; p && *p;) {
		char *e = strchr(p, '\n'), *a, *b, *c;
		Entrada *z;

		if (e)
			*e = 0;
		a = strchr(p, '|');
		b = a ? strchr(a + 1, '|') : NULL;
		c = b ? strrchr(b + 1, '|') : NULL;
		if (a && b && c && (z = entrada_nueva(x))) {
			*a = *b = *c = 0;
			snprintf(z->archivo, sizeof z->archivo, "%s", p);
			snprintf(z->href, sizeof z->href, "%s", a + 1);
			snprintf(z->etag, sizeof z->etag, "%s", b + 1);
			z->mtime = atol(c + 1);
		}
		p = e ? e + 1 : NULL;
	}
	free(t);
}

static void indice_guarda(const char *dir, const Indice *x)
{
	char r[700];
	size_t cabe = 64, k = 0;
	char *t;
	int i;

	for (i = 0; i < x->n; i++)
		cabe += strlen(x->v[i].archivo) + strlen(x->v[i].href) + strlen(x->v[i].etag) + 32;
	t = malloc(cabe);
	if (!t)
		return;
	for (i = 0; i < x->n; i++)
		if (x->v[i].archivo[0])
			k += (size_t)snprintf(t + k, cabe - k, "%s|%s|%s|%ld\n", x->v[i].archivo, x->v[i].href, x->v[i].etag, x->v[i].mtime);
	snprintf(r, sizeof r, "%s/.etags", dir);
	escribe_archivo(r, t, k);
	free(t);
}

static long mtime_de(const char *dir, const char *archivo)
{
	char r[900];
	struct stat s;

	snprintf(r, sizeof r, "%s/%s", dir, archivo);
	return stat(r, &s) ? -1 : (long)s.st_mtime;
}

static void conflicto(const char *que)
{
	char r[600];
	FILE *f;
	time_t t = (time_t)ahora();
	struct tm m;
	char h[32];

	snprintf(r, sizeof r, "%s/conflictos.txt", carpeta_agenda());
	f = fopen(r, "a");
	if (!f)
		return;
	localtime_r(&t, &m);
	strftime(h, sizeof h, "%d/%m/%Y %H:%M", &m);
	fprintf(f, "%s %s\n", h, que);
	fclose(f);
	di("conflicto: %s", que);
}

/* lo que dice el servidor que hay: href y etag */
typedef struct {
	char href[600], etag[200];
	char *datos;		/* (de multiget) */
} Remoto;

typedef struct {
	Remoto *v;
	int n, cabe;
	int libreta;
	const char *col;	/* la ruta de la colección (para no contarla) */
} Remotos;

static void de_remoto(void *u, const char *href, const xml_nodo *p)
{
	Remotos *l = u;
	xml_nodo *n;
	char ruta[600], col[600];
	Remoto *z;
	int i;

	ruta_de(href, ruta, sizeof ruta);
	ruta_de(l->col, col, sizeof col);
	if (!strcmp(ruta, col) || !p)
		return;
	if ((n = xml_hijo(p, "resourcetype")) && xml_primero(n))
		return;	/* (una colección dentro) */
	for (i = 0; i < l->n; i++)
		if (!strcmp(l->v[i].href, ruta))
			break;
	if (i == l->n) {
		if (l->n == l->cabe) {
			int c = l->cabe ? l->cabe * 2 : 64;
			Remoto *q = realloc(l->v, (size_t)c * sizeof *q);

			if (!q)
				return;
			l->v = q;
			l->cabe = c;
		}
		memset(&l->v[l->n], 0, sizeof l->v[0]);
		snprintf(l->v[l->n].href, sizeof l->v[0].href, "%s", ruta);
		l->n++;
	}
	z = &l->v[i];
	if ((n = xml_hijo(p, "getetag"))) {
		char *t = texto_de(n);

		snprintf(z->etag, sizeof z->etag, "%s", t);
		free(t);
	}
	if ((n = xml_hijo(p, l->libreta ? "address-data" : "calendar-data"))) {
		free(z->datos);
		z->datos = texto_de(n);
	}
}

static void remotos_suelta(Remotos *l)
{
	int i;

	for (i = 0; i < l->n; i++)
		free(l->v[i].datos);
	free(l->v);
	memset(l, 0, sizeof *l);
}

static int lista_remota(const char *col, int libreta, Remotos *l)
{
	Resp r;
	char cab[160];
	const char *q = libreta ? "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<card:addressbook-query xmlns:d=\"DAV:\" "
				  "xmlns:card=\"urn:ietf:params:xml:ns:carddav\"><d:prop><d:getetag/></d:prop></card:addressbook-query>"
				: "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<c:calendar-query xmlns:d=\"DAV:\" "
				  "xmlns:c=\"urn:ietf:params:xml:ns:caldav\"><d:prop><d:getetag/></d:prop><c:filter><c:comp-filter "
				  "name=\"VCALENDAR\"><c:comp-filter name=\"VEVENT\"/></c:comp-filter></c:filter></c:calendar-query>";

	memset(l, 0, sizeof *l);
	l->libreta = libreta;
	l->col = col;
	snprintf(cab, sizeof cab, "%sDepth: 1\r\n", XCAB);
	if (pide("REPORT", col, cab, q, strlen(q), &r))
		return -1;
	if (r.estado != 207) {
		/* (el servidor no sabe REPORT: PROPFIND) */
		resp_suelta(&r);
		if (propfind(col, 1, "<d:getetag/><d:resourcetype/>", &r))
			return -1;
	}
	if (recorre(&r, de_remoto, l) < 0) {
		snprintf(dav_error, sizeof dav_error, "El servidor dice %d al pedir la lista de %s.", r.estado, col);
		resp_suelta(&r);
		return -1;
	}
	resp_suelta(&r);
	return 0;
}

/* trae los datos de esos (multiget de 50 en 50; o GET) */
static int trae(const char *col, int libreta, Remotos *l, int *que, int n)
{
	int i, j;
	Url u;

	parte_url(col, &u);
	for (i = 0; i < n; i += 50) {
		bufer b = { 0 };
		char cab[160], *q;
		size_t k;
		Resp r;
		Remotos tmp;

		buf_txt(&b, "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<");
		buf_txt(&b, libreta ? "card:addressbook-multiget" : "c:calendar-multiget");
		buf_txt(&b, " xmlns:d=\"DAV:\" xmlns:c=\"urn:ietf:params:xml:ns:caldav\" xmlns:card=\"urn:ietf:params:xml:ns:carddav\"><d:prop><d:getetag/><");
		buf_txt(&b, libreta ? "card:address-data" : "c:calendar-data");
		buf_txt(&b, "/></d:prop>");
		for (j = i; j < n && j < i + 50; j++) {
			buf_txt(&b, "<d:href>");
			buf_xml(&b, l->v[que[j]].href, (u32)strlen(l->v[que[j]].href));
			buf_txt(&b, "</d:href>");
		}
		buf_txt(&b, "</");
		buf_txt(&b, libreta ? "card:addressbook-multiget" : "c:calendar-multiget");
		buf_txt(&b, ">");
		if (b.mal) {
			buf_suelta(&b);
			return -1;
		}
		k = b.n;
		q = malloc(k + 1);
		if (!q) {
			buf_suelta(&b);
			return -1;
		}
		memcpy(q, b.d, k);
		buf_suelta(&b);
		snprintf(cab, sizeof cab, "%sDepth: 1\r\n", XCAB);
		if (pide("REPORT", col, cab, q, k, &r)) {
			free(q);
			return -1;
		}
		free(q);
		memset(&tmp, 0, sizeof tmp);
		tmp.libreta = libreta;
		tmp.col = col;
		if (r.estado == 207)
			recorre(&r, de_remoto, &tmp);
		resp_suelta(&r);
		for (j = i; j < n && j < i + 50; j++) {
			Remoto *z = &l->v[que[j]];
			int m;

			for (m = 0; m < tmp.n; m++)
				if (!strcmp(tmp.v[m].href, z->href) && tmp.v[m].datos) {
					z->datos = tmp.v[m].datos;
					tmp.v[m].datos = NULL;
					if (tmp.v[m].etag[0])
						snprintf(z->etag, sizeof z->etag, "%s", tmp.v[m].etag);
				}
			if (!z->datos) {
				/* (uno a uno) */
				char a[1200];

				absoluta(col, z->href, a, sizeof a);
				if (!pide("GET", a, NULL, NULL, 0, &r) && r.estado == 200) {
					z->datos = r.cuerpo;
					r.cuerpo = NULL;
					if (r.etag[0])
						snprintf(z->etag, sizeof z->etag, "%s", r.etag);
				}
				resp_suelta(&r);
			}
		}
		remotos_suelta(&tmp);
	}
	return 0;
}

/* lo más nuevo de un archivo (LAST-MODIFIED de sus citas; REV en los contactos: 0) */
static i64 modificado_de(const char *d, size_t n, int libreta)
{
	Cita *v;
	int k, i;
	i64 m = 0;

	if (libreta || !d)
		return 0;
	k = ical_lee(d, n, &v);
	for (i = 0; i < k; i++) {
		if (v[i].modificado > m)
			m = v[i].modificado;
		cita_limpia(&v[i]);
	}
	free(v);
	return m;
}

static void nombre_de_href(const char *href, const char *ext, char *d, size_t cabe)
{
	const char *p = strrchr(href, '/');
	char t[200];
	size_t k = 0;

	p = p ? p + 1 : href;
	for (; *p && k + 1 < 120; p++) {
		if (*p == '%' && p[1] && p[2]) {
			t[k++] = '_';
			p += 2;
		} else
			t[k++] = (isalnum((unsigned char)*p) || *p == '-' || *p == '_' || *p == '.' || *p == '@') ? *p : '_';
	}
	t[k] = 0;
	if (k < 4 || strcasecmp(t + k - 4, ext))
		snprintf(d, cabe, "%s%s", t[0] && t[0] != '.' ? t : "x", ext);
	else
		snprintf(d, cabe, "%s", t[0] != '.' ? t : ext[1] == 'v' ? "x.vcf" : "x.ics");
}

typedef struct {
	int traidos, subidos, borrados_aqui, borrados_alli, conflictos;
} Cuenta_sinc;

static int sube(const char *dir, const char *col, Entrada *z, int libreta, int nuevo, Cuenta_sinc *cu)
{
	char r[900], a[1200], cab[400];
	char *d;
	size_t n;
	Resp re;

	snprintf(r, sizeof r, "%s/%s", dir, z->archivo);
	d = lee_archivo(r, &n);
	if (!d)
		return -1;
	if (nuevo) {
		char ruta[700];
		Url u;

		parte_url(col, &u);
		snprintf(ruta, sizeof ruta, "%s%s%s", u.ruta, u.ruta[strlen(u.ruta) - 1] == '/' ? "" : "/", z->archivo);
		snprintf(z->href, sizeof z->href, "%s", ruta);
		snprintf(cab, sizeof cab, "Content-Type: %s; charset=utf-8\r\nIf-None-Match: *\r\n", libreta ? "text/vcard" : "text/calendar");
	} else
		snprintf(cab, sizeof cab, "Content-Type: %s; charset=utf-8\r\nIf-Match: %s\r\n", libreta ? "text/vcard" : "text/calendar", z->etag);
	absoluta(col, z->href, a, sizeof a);
	if (pide("PUT", a, cab, d, n, &re)) {
		free(d);
		return -1;
	}
	free(d);
	if (re.estado == 412) {
		/* (ha cambiado allí entre tanto, o ya hay uno con ese nombre: la próxima vez) */
		resp_suelta(&re);
		if (nuevo)
			z->href[0] = 0, z->mtime = -3;
		di("%s ha cambiado en el servidor mientras tanto: la próxima vez", z->archivo);
		return 1;
	}
	if (re.estado < 200 || re.estado > 299) {
		snprintf(dav_error, sizeof dav_error, "El servidor no acepta %s (dice %d).", z->archivo, re.estado);
		resp_suelta(&re);
		return -1;
	}
	snprintf(z->etag, sizeof z->etag, "%s", re.etag);	/* (si no lo da, vacío: se mira la próxima vez) */
	z->mtime = mtime_de(dir, z->archivo);
	z->visto = 1;
	cu->subidos++;
	resp_suelta(&re);
	return 0;
}

static int sincroniza_coleccion(const char *dir, const char *col, int libreta, Cuenta_sinc *cu)
{
	Indice x;
	Remotos l;
	int i, j, *que, nq = 0, mal = 0;
	const char *ext = libreta ? ".vcf" : ".ics";
	DIR *d;
	struct dirent *e;

	if (lista_remota(col, libreta, &l))
		return -1;
	indice_lee(dir, &x);
	que = malloc((size_t)(l.n + 1) * sizeof *que);
	if (!que) {
		remotos_suelta(&l);
		free(x.v);
		return -1;
	}
	/* lo de allí */
	for (i = 0; i < l.n; i++) {
		Remoto *z = &l.v[i];
		Entrada *en = NULL;
		char rz[600];

		for (j = 0; j < x.n; j++) {
			ruta_de(x.v[j].href, rz, sizeof rz);
			if (!strcmp(rz, z->href)) {
				en = &x.v[j];
				break;
			}
		}
		if (!en) {
			que[nq++] = i;
			continue;
		}
		en->visto = 1;
		{
			long mt = mtime_de(dir, en->archivo);

			if (!strcmp(en->etag, z->etag) && en->etag[0]) {
				if (mt < 0) {
					/* borrado aquí */
					char a[1200], cab[300];
					Resp re;

					absoluta(col, en->href, a, sizeof a);
					snprintf(cab, sizeof cab, "If-Match: %s\r\n", en->etag);
					if (!pide("DELETE", a, cab, NULL, 0, &re) && (re.estado / 100 == 2 || re.estado == 404)) {
						cu->borrados_alli++;
						en->archivo[0] = 0;
					}
					resp_suelta(&re);
				} else if (mt != en->mtime) {
					int r = sube(dir, col, en, libreta, 0, cu);

					if (r < 0)
						mal++;
				}
			} else if (mt < 0) {
				char t[400];

				snprintf(t, sizeof t, "%s: borrado aquí pero cambiado en el servidor; se trae otra vez lo del servidor", en->archivo);
				conflicto(t);
				cu->conflictos++;
				que[nq++] = i;
			} else if (mt != en->mtime) {
				/* los dos: gana el más nuevo */
				que[nq++] = i;
				en->mtime = -2;	/* (marca: mirar el conflicto al traer) */
			} else
				que[nq++] = i;
		}
	}
	if (nq && trae(col, libreta, &l, que, nq))
		mal++;
	for (i = 0; i < nq; i++) {
		Remoto *z = &l.v[que[i]];
		Entrada *en = NULL;
		char rz[600], ruta[900];

		if (!z->datos)
			continue;
		for (j = 0; j < x.n; j++) {
			ruta_de(x.v[j].href, rz, sizeof rz);
			if (!strcmp(rz, z->href)) {
				en = &x.v[j];
				break;
			}
		}
		if (en && en->mtime == -2) {
			char r[900], *loc;
			size_t n;
			i64 ma, ml;

			snprintf(r, sizeof r, "%s/%s", dir, en->archivo);
			loc = lee_archivo(r, &n);
			ml = modificado_de(loc, n, libreta);
			ma = modificado_de(z->datos, strlen(z->datos), libreta);
			free(loc);
			if (ml > ma && ma) {
				char t[400];

				snprintf(t, sizeof t, "%s: cambiado aquí y en el servidor; gana lo de aquí (más nuevo)", en->archivo);
				conflicto(t);
				snprintf(en->etag, sizeof en->etag, "%s", z->etag);
				cu->conflictos++;
				if (sube(dir, col, en, libreta, 0, cu) < 0)
					mal++;
				continue;
			} else {
				char t[700], cc[600], *loc2;
				size_t n2;

				/* (lo de aquí no se pierde: una copia en conflictos/) */
				snprintf(cc, sizeof cc, "%s/conflictos", carpeta_agenda());
				mkdir(cc, 0700);
				snprintf(cc, sizeof cc, "%s/conflictos/%ld-%s", carpeta_agenda(), (long)ahora(), en->archivo);
				loc2 = lee_archivo(r, &n2);
				if (loc2)
					escribe_archivo(cc, loc2, n2);
				free(loc2);
				snprintf(t, sizeof t, "%s: cambiado aquí y en el servidor; gana el servidor%s (lo de aquí, guardado en %s)", en->archivo,
					 ma && ml ? " (más nuevo)" : " (no se sabe cuál es más nuevo)", cc);
				conflicto(t);
				cu->conflictos++;
			}
		}
		if (!en) {
			en = entrada_nueva(&x);
			if (!en)
				continue;
			snprintf(en->href, sizeof en->href, "%s", z->href);
			nombre_de_href(z->href, ext, en->archivo, sizeof en->archivo);
			/* (que no pise uno de aquí con el mismo nombre) */
			for (j = 0; j < x.n - 1; j++)
				if (!strcmp(x.v[j].archivo, en->archivo)) {
					char t[200];

					snprintf(t, sizeof t, "r%d-%s", x.n, en->archivo);
					snprintf(en->archivo, sizeof en->archivo, "%s", t);
				}
			en->visto = 1;
		}
		snprintf(ruta, sizeof ruta, "%s/%s", dir, en->archivo);
		if (escribe_archivo(ruta, z->datos, strlen(z->datos)) == 0) {
			snprintf(en->etag, sizeof en->etag, "%s", z->etag);
			en->mtime = mtime_de(dir, en->archivo);
			cu->traidos++;
		} else
			mal++;
	}
	/* lo que ya no está allí (con cuidado: si el servidor da una lista vacía
	 * y aquí había varios, no se borra nada: puede ser un fallo suyo) */
	{
		int vistos = 0, antes = 0;

		for (j = 0; j < x.n; j++)
			if (x.v[j].archivo[0] && x.v[j].href[0]) {
				antes++;
				vistos += x.v[j].visto;
			}
		if (antes > 3 && !vistos && !l.n) {
			snprintf(dav_error, sizeof dav_error, "El servidor dice que %s está vacía y aquí hay %d: no se borra nada.", col, antes);
			for (j = 0; j < x.n; j++)
				x.v[j].visto = 1;
			mal++;
		}
	}
	for (j = 0; j < x.n; j++) {
		Entrada *en = &x.v[j];
		long mt;

		if (en->visto || !en->archivo[0])
			continue;
		mt = mtime_de(dir, en->archivo);
		if (mt >= 0 && mt != en->mtime) {
			char t[400];

			snprintf(t, sizeof t, "%s: borrado en el servidor pero cambiado aquí; se vuelve a subir", en->archivo);
			conflicto(t);
			cu->conflictos++;
			en->etag[0] = 0;
			en->href[0] = 0;
			en->mtime = -3;	/* (nuevo otra vez: abajo) */
			continue;
		}
		if (mt >= 0) {
			char r[900];

			snprintf(r, sizeof r, "%s/%s", dir, en->archivo);
			unlink(r);
			cu->borrados_aqui++;
		}
		en->archivo[0] = 0;
	}
	/* lo nuevo de aquí */
	d = opendir(dir);
	while (d && (e = readdir(d))) {
		size_t ln = strlen(e->d_name);
		Entrada *en = NULL;

		if (e->d_name[0] == '.' || ln < 5 || strcasecmp(e->d_name + ln - 4, ext))
			continue;
		for (j = 0; j < x.n; j++)
			if (!strcmp(x.v[j].archivo, e->d_name)) {
				en = &x.v[j];
				break;
			}
		if (en && en->mtime != -3)
			continue;
		if (!en) {
			en = entrada_nueva(&x);
			if (!en)
				break;
			snprintf(en->archivo, sizeof en->archivo, "%s", e->d_name);
		}
		if (sube(dir, col, en, libreta, 1, cu) < 0)
			mal++;
	}
	if (d)
		closedir(d);
	indice_guarda(dir, &x);
	free(x.v);
	free(que);
	remotos_suelta(&l);
	return mal ? -1 : 0;
}

/* ---- todo ---- */
static void carpeta_de(const char *href, char *d, size_t cabe)
{
	char t[600], *p;
	size_t k = 0;

	ruta_de(href, t, sizeof t);
	while ((p = strrchr(t, '/')) && !p[1])
		*p = 0;
	p = strrchr(t, '/');
	p = p ? p + 1 : t;
	for (; *p && k + 1 < cabe && k < 40; p++)
		d[k++] = isalnum((unsigned char)*p) || *p == '-' || *p == '_' ? *p : '_';
	d[k] = 0;
	if (!k)
		snprintf(d, cabe, "remoto");
}

static int sincroniza_todo(char *resumen, int cabe)
{
	Colecciones l;
	Cuenta_sinc cu;
	int i, k, mal = 0, n_col = 0;
	char dir[700];

	memset(&cu, 0, sizeof cu);
	dav_error[0] = 0;
	dav_cert_desconocido = 0;
	if (cuenta_lee()) {
		snprintf(dav_error, sizeof dav_error, "No hay servidor para sincronizar (Agenda › Sincronizar › Servidor).");
		snprintf(resumen, (size_t)cabe, "%s", dav_error);
		return -1;
	}
	if (descubre()) {
		snprintf(resumen, (size_t)cabe, "%s", dav_error);
		return -1;
	}
	cuenta_guarda();
	if (cuenta.cal_home[0] && !colecciones(cuenta.cal_home, &l)) {
		for (i = 0; i < l.n; i++) {
			Coleccion *c = &l.v[i];
			char car[64];

			if (!c->es_cal)
				continue;
			n_col++;
			for (k = 0; k < n_cals; k++)
				if (!strcmp(cals[k].href, c->href))
					break;
			if (k == n_cals) {
				/* uno de aquí sin servidor (el «personal» del principio) va al primero */
				for (k = 0; k < n_cals; k++)
					if (!cals[k].href[0])
						break;
				if (k == n_cals) {
					carpeta_de(c->href, car, sizeof car);
					while (almacen_cal(car) >= 0 && strlen(car) < 60)
						strcat(car, "_");
					k = almacen_nuevo_cal(car, c->nombre[0] ? c->nombre : car);
					if (k < 0)
						continue;
				}
				snprintf(cals[k].href, sizeof cals[k].href, "%s", c->href);
				if (c->nombre[0])
					snprintf(cals[k].nombre, sizeof cals[k].nombre, "%s", c->nombre);
				if (c->color)
					cals[k].color = c->color;
				cals[k].ctag[0] = 0;
			}
			snprintf(dir, sizeof dir, "%s/%s", carpeta_agenda(), cals[k].carpeta);
			di("calendario «%s» (%s)", cals[k].nombre, c->href);
			if (sincroniza_coleccion(dir, c->href, 0, &cu))
				mal++;
			snprintf(cals[k].ctag, sizeof cals[k].ctag, "%s", c->ctag);
			almacen_guarda_cal(k);
		}
	} else if (cuenta.cal_home[0])
		mal++;
	if (cuenta.libreta[0] && !colecciones(cuenta.libreta, &l)) {
		for (i = 0; i < l.n; i++)
			if (l.v[i].es_libreta) {
				di("contactos (%s)", l.v[i].href);
				n_col++;
				if (sincroniza_coleccion(carpeta_contactos(), l.v[i].href, 1, &cu))
					mal++;
				break;
			}
	}
	snprintf(resumen, (size_t)cabe, "%s%d colecciones: %d traídos, %d subidos, %d borrados aquí, %d borrados allí, %d conflictos%s%s",
		 mal ? "Sincronizado a medias. " : "Sincronizado. ", n_col, cu.traidos, cu.subidos, cu.borrados_aqui, cu.borrados_alli,
		 cu.conflictos, mal && dav_error[0] ? ". " : "", mal ? dav_error : "");
	di("%s", resumen);
	return mal ? -1 : 0;
}

/* (una sola a la vez: la ventana, la consola) */
int dav_sincroniza(char *resumen, int cabe)
{
	char r[600];
	int fl, e;

	snprintf(r, sizeof r, "%s/.sincroniza", carpeta_agenda());
	fl = open(r, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
	if (fl >= 0 && flock(fl, LOCK_EX | LOCK_NB)) {
		close(fl);
		snprintf(resumen, (size_t)cabe, "Ya se está sincronizando (en otra ventana).");
		return -1;
	}
	e = sincroniza_todo(resumen, cabe);
	if (fl >= 0)
		close(fl);
	return e;
}
