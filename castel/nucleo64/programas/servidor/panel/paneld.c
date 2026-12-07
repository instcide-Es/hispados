/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/paneld.c - el Panel Hispa: PANELD
 * (PANEL --servicio, el servicio «panel», uid 150; docs/64/PANEL.md).
 *
 * HTTP/1.1 en 127.0.0.1:8090 (nginx delante, con TLS); un proceso hijo por
 * conexión (16 a la vez como mucho), con sus plazos. Sirve la interfaz (que va
 * dentro del programa) y pasa cada POST /api/ACCION al ayudante como un
 * mensaje: la acción, la galleta, el CSRF, la IP y el navegador, y los
 * argumentos. No decide nada de seguridad que no sea del HTTP: eso es del
 * ayudante. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include "comun.h"

#define MAX_HIJOS 16
#define MAX_CAB 16384
#define MAX_CUERPO (64u << 10)

/* la interfaz (estatico.c, hecho con haz_estatico.py) */
struct estatico {
	const char *ruta, *tipo;
	const unsigned char *d;
	unsigned n;
};
extern const struct estatico ESTATICO[];

static char secreto[80];
static int directo;		/* --directo: sin nginx (las pruebas), Origin «http://» */

/* ---- hablar con el ayudante ---- */
static int al_ayudante(int n, const char **v, const uint32_t *l, msg *m)
{
	struct sockaddr_un a;
	struct ucred u;
	socklen_t lu = sizeof u;
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0), r;
	if (fd < 0)
		return -1;
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	copia(a.sun_path, p_sock(), sizeof a.sun_path);
	if (connect(fd, (struct sockaddr *)&a, sizeof a) < 0) {
		close(fd);
		return -1;
	}
	/* (que el del otro lado sea de verdad el ayudante: uid 0) */
	if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &u, &lu) < 0 || (u.uid != 0 && !p_prueba())) {
		p_apunta("el que contesta en %s no es uid 0: no se le habla", p_sock());
		close(fd);
		return -1;
	}
	if (msg_manda(fd, n, v, l) < 0) {
		close(fd);
		return -1;
	}
	r = msg_lee(fd, m, PANEL_MAX_MSG, 180000);
	close(fd);
	return r < 0 || m->n < 4 ? -1 : 0;
}

static void pide_secreto(void)
{
	const char *v[5] = { "nginx-secreto", "", "", "127.0.0.1", "" };
	msg m;
	if (secreto[0] || al_ayudante(5, v, 0, &m) < 0)
		return;
	{
		const char *x = strstr(m.v[2], "\"secreto\":\"");
		if (x) {
			x += 11;
			size_t n = strcspn(x, "\"");
			if (n == 64) {
				memcpy(secreto, x, 64);
				secreto[64] = 0;
			}
		}
	}
	msg_lib(&m);
}

/* ---- responder ---- */
static const char *texto_de(int c)
{
	switch (c) {
	case 200: return "OK";
	case 400: return "Bad Request";
	case 401: return "Unauthorized";
	case 403: return "Forbidden";
	case 404: return "Not Found";
	case 405: return "Method Not Allowed";
	case 408: return "Request Timeout";
	case 411: return "Length Required";
	case 413: return "Payload Too Large";
	case 414: return "URI Too Long";
	case 422: return "Unprocessable Content";
	case 431: return "Request Header Fields Too Large";
	case 501: return "Not Implemented";
	case 502: return "Bad Gateway";
	case 503: return "Service Unavailable";
	case 505: return "HTTP Version Not Supported";
	default: return "Error";
	}
}

static int responde(int fd, int codigo, const char *tipo, const char *extra, const void *d, size_t n, int cerrar, int cabeza)
{
	char c[2600];
	int k = snprintf(c, sizeof c,
			 "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
			 "Content-Security-Policy: default-src 'self'; img-src 'self' data:; style-src 'self'; script-src 'self'; connect-src 'self'; frame-ancestors 'none'; form-action 'self'; base-uri 'none'; object-src 'none'\r\n"
			 "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\nCross-Origin-Opener-Policy: same-origin\r\n"
			 "Cross-Origin-Resource-Policy: same-origin\r\nPermissions-Policy: camera=(), microphone=(), geolocation=()\r\n"
			 "Cache-Control: no-store\r\n%s%s\r\n",
			 codigo, texto_de(codigo), tipo, n, extra ? extra : "", cerrar ? "Connection: close\r\n" : "");
	if (k >= (int)sizeof c)
		return -1;
	if (escribe_todo(fd, c, k) < 0)
		return -1;
	if (!cabeza && n && escribe_todo(fd, d, n) < 0)
		return -1;
	return 0;
}

static int error_json(int fd, int codigo, const char *texto, int cerrar)
{
	jb j;
	int r;
	jb_ini(&j);
	jb_txt(&j, "{\"estado\":\"mal\",\"texto\":");
	jb_cad(&j, texto);
	jb_txt(&j, ",\"datos\":{}}");
	r = responde(fd, codigo, "application/json; charset=utf-8", 0, j.d, j.n, cerrar, 0);
	jb_lib(&j);
	return r;
}

/* ---- la API ---- */
static int nombre_accion(const char *s)
{
	size_t i;
	if (!s[0] || strlen(s) > 40)
		return 0;
	for (i = 0; s[i]; i++)
		if (!((s[i] >= 'a' && s[i] <= 'z') || s[i] == '-' || (s[i] >= '0' && s[i] <= '9')))
			return 0;
	return 1;
}

/* ¿del mismo sitio? (Origin exacto; o, sin Origin, Sec-Fetch-Site: same-origin) */
static int mismo_sitio(const http_pet *p, int tls)
{
	char o[260];
	if (p->origen[0]) {
		snprintf(o, sizeof o, "%s://%s", tls ? "https" : "http", p->host);
		return p->host[0] && !strcmp(p->origen, o);
	}
	return !strcmp(p->sitio, "same-origin");
}

static int api(int fd, const http_pet *p, const char *ip, char *cuerpo, size_t n, int cabeza, int tls)
{
	const char *acc = p->ruta + 5, *v[PANEL_MAX_CAMPOS];
	uint32_t l[PANEL_MAX_CAMPOS];
	char *dec = 0, extra[400] = "";
	int k = 5, codigo = 200, r;
	msg m;
	jb j;
	if (!nombre_accion(acc))
		return error_json(fd, 404, "No hay esa acción.", 0);
	if (!mismo_sitio(p, tls)) {
		p_apunta("%s: POST /api/%s de otro sitio (Origin «%s», Sec-Fetch-Site «%s»): no", ip, acc, p->origen, p->sitio);
		return error_json(fd, 403, "La petición no viene de esta página.", 0);
	}
	v[0] = acc;
	v[1] = p->galleta;
	v[2] = p->csrf;
	v[3] = ip;
	v[4] = p->navegador;
	if (!strncmp(p->tipo, "application/octet-stream", 24)) {
		/* el cuerpo tal cual (subir un archivo, importar): los argumentos, en la consulta */
		const char *c = p->consulta;
		static char a[PANEL_MAX_CAMPOS][1100];
		int i = 0;
		while (*c && k < PANEL_MAX_CAMPOS - 1 && i < PANEL_MAX_CAMPOS) {
			size_t e = strcspn(c, "&"), ig = strcspn(c, "=");
			char kk[64], vv[1024];
			if (ig < e && ig < sizeof kk && url_dec(c, ig, kk, sizeof kk) > 0 && url_dec(c + ig + 1, e - ig - 1, vv, sizeof vv) >= 0
			    && strcmp(kk, "datos")) {
				snprintf(a[i], sizeof a[i], "%s=%s", kk, vv);
				v[k++] = a[i++];
			}
			c += e;
			if (*c == '&')
				c++;
		}
		dec = malloc(n + 7);
		if (!dec)
			return error_json(fd, 503, "Sin memoria.", 1);
		memcpy(dec, "datos=", 6);
		memcpy(dec + 6, cuerpo, n);
		dec[n + 6] = 0;
		v[k] = dec;
		for (i = 0; i < k; i++)
			l[i] = strlen(v[i]);
		l[k] = (uint32_t)n + 6;
		k++;
	} else {
		/* application/x-www-form-urlencoded: cada «clave=valor», decodificado */
		size_t i = 0, w = 0;
		dec = malloc(n + 1);
		if (!dec)
			return error_json(fd, 503, "Sin memoria.", 1);
		while (i < n && k < PANEL_MAX_CAMPOS) {
			size_t e = i, ig;
			int dl, kl;
			while (e < n && cuerpo[e] != '&')
				e++;
			ig = i;
			while (ig < e && cuerpo[ig] != '=')
				ig++;
			if (ig < e && ig > i) {
				kl = url_dec(cuerpo + i, ig - i, dec + w, n + 1 - w);
				if (kl <= 0 || strchr(dec + w, '='))
					goto malo;
				dec[w + kl] = '=';
				dl = url_dec(cuerpo + ig + 1, e - ig - 1, dec + w + kl + 1, n + 1 - w - kl - 1);
				if (dl < 0)
					goto malo;
				v[k] = dec + w;
				l[k] = (uint32_t)(kl + 1 + dl);
				k++;
				w += kl + 1 + dl + 1;
			}
			i = e + 1;
		}
		{
			int x;
			for (x = 0; x < 5; x++)
				l[x] = strlen(v[x]);
		}
	}
	r = al_ayudante(k, v, l, &m);
	free(dec);
	if (r < 0)
		return error_json(fd, 502, "El ayudante del panel no contesta (¿está en marcha el servicio «panel-ayudante»?).", 0);
	/* un archivo para bajar */
	if (m.n >= 6 && !strcmp(m.v[0], "bien")) {
		char nombre[700];
		size_t i, q = 0;
		for (i = 0; m.v[4][i] && q + 4 < sizeof nombre; i++) {
			unsigned char c = (unsigned char)m.v[4][i];
			if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_')
				nombre[q++] = (char)c;
			else
				q += snprintf(nombre + q, sizeof nombre - q, "%%%02X", c);
		}
		nombre[q] = 0;
		snprintf(extra, sizeof extra, "Content-Disposition: attachment; filename*=UTF-8''%s\r\n", nombre);
		r = responde(fd, 200, "application/octet-stream", extra, m.v[5], m.l[5], 0, cabeza);
		msg_lib(&m);
		return r;
	}
	if (!strcmp(m.v[0], "mal"))
		codigo = 422;
	else if (!strcmp(m.v[0], "entra"))
		codigo = 401;
	else if (!strcmp(m.v[0], "2fa"))
		codigo = 403;
	if (m.v[3][0] && strlen(m.v[3]) == 64)
		snprintf(extra, sizeof extra, "Set-Cookie: __Host-hispa=%s; Path=/; Secure; HttpOnly; SameSite=Strict\r\n", m.v[3]);
	else if (!strcmp(acc, "sal") || codigo == 401)
		snprintf(extra, sizeof extra, "Set-Cookie: __Host-hispa=; Path=/; Secure; HttpOnly; SameSite=Strict; Max-Age=0\r\n");
	jb_ini(&j);
	jb_txt(&j, "{\"estado\":");
	jb_cad(&j, m.v[0]);
	jb_txt(&j, ",\"texto\":");
	jb_cad(&j, m.v[1]);
	jb_txt(&j, ",\"datos\":");
	jb_pon(&j, m.v[2], m.l[2]);
	/* el QR del alta del 2FA, aquí (no en el ayudante: es solo dibujo) */
	{
		const char *u = strstr(m.v[2], "\"uri\":\"otpauth://");
		if (u) {
			char uri[400];
			size_t un = strcspn(u + 7, "\""), i, k = 0;
			if (un < sizeof uri) {
				char *svg;
				/* (sin los \u00XX de jb_cad: «&» va escapado) */
				for (i = 0; i < un; i++) {
					unsigned v;
					if (u[7 + i] == '\\' && i + 5 < un + 1 && u[8 + i] == 'u' && sscanf(u + 9 + i, "%4x", &v) == 1 && v < 0x80) {
						uri[k++] = (char)v;
						i += 5;
					} else
						uri[k++] = u[7 + i];
				}
				uri[k] = 0;
				svg = qr_svg(uri);
				if (svg) {
					jb_txt(&j, ",\"qr\":");
					jb_cad(&j, svg);
					free(svg);
				}
			}
		}
	}
	jb_txt(&j, "}");
	r = responde(fd, codigo, "application/json; charset=utf-8", extra, j.d, j.n, 0, cabeza);
	jb_lib(&j);
	msg_lib(&m);
	return r;
malo:
	free(dec);
	return error_json(fd, 400, "El formulario no vale.", 1);
}

/* ---- la terminal: WebSocket (RFC 6455) unido al pty que da el ayudante ---- */
static int ws_manda(int fd, uint8_t op, const uint8_t *d, size_t n)
{
	uint8_t c[10];
	size_t k = 2;
	c[0] = 0x80 | op;
	if (n < 126)
		c[1] = (uint8_t)n;
	else {
		c[1] = 126;
		c[2] = (uint8_t)(n >> 8);
		c[3] = (uint8_t)n;
		k = 4;
	}
	return escribe_todo(fd, c, k) < 0 || (n && escribe_todo(fd, d, n) < 0) ? -1 : 0;
}

static void terminal(int fd, const http_pet *p, const char *ip, int tls)
{
	static const char GUID[] = "258EAFA5-E914-47DA-95CA-C5AB0DC11B65";
	const char *v[5];
	char csrf[80] = "", t[200], acc[64], cab[400];
	uint8_t h[20];
	struct sockaddr_un a;
	struct ucred u;
	socklen_t lu = sizeof u;
	msg m;
	int s, pty, codigo;
	int64_t ultimo;
	if (!mismo_sitio(p, tls) || !p->origen[0]) {
		error_json(fd, 403, "La petición no viene de esta página.", 1);
		return;
	}
	if (strcmp(p->ws_version, "13") || strlen(p->ws_clave) < 16 || strlen(p->ws_clave) > 40) {
		error_json(fd, 400, "WebSocket mal pedido.", 1);
		return;
	}
	form_val(p->consulta, strlen(p->consulta), "csrf", csrf, sizeof csrf);
	v[0] = "terminal";
	v[1] = p->galleta;
	v[2] = csrf;
	v[3] = ip;
	v[4] = p->navegador;
	/* (como al_ayudante, pero sin cerrar: detrás del mensaje llega el pty) */
	s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	copia(a.sun_path, p_sock(), sizeof a.sun_path);
	if (s < 0 || connect(s, (struct sockaddr *)&a, sizeof a) < 0 || getsockopt(s, SOL_SOCKET, SO_PEERCRED, &u, &lu) < 0 || (u.uid != 0 && !p_prueba())
	    || msg_manda(s, 5, v, 0) < 0 || msg_lee(s, &m, PANEL_MAX_MSG, 30000) < 0 || m.n < 4) {
		if (s >= 0)
			close(s);
		error_json(fd, 502, "El ayudante del panel no contesta.", 1);
		return;
	}
	if (strcmp(m.v[0], "bien")) {
		codigo = !strcmp(m.v[0], "entra") ? 401 : !strcmp(m.v[0], "2fa") ? 403 : 422;
		error_json(fd, codigo, m.v[1], 1);
		msg_lib(&m);
		close(s);
		return;
	}
	msg_lib(&m);
	pty = recibe_fd(s, 10000);
	close(s);
	if (pty < 0) {
		error_json(fd, 502, "No llega la terminal.", 1);
		return;
	}
	snprintf(t, sizeof t, "%s%s", p->ws_clave, GUID);
	sha1(t, strlen(t), h);
	base64_cod(h, 20, acc, sizeof acc);
	snprintf(cab, sizeof cab, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", acc);
	if (escribe_todo(fd, cab, strlen(cab)) < 0) {
		close(pty);
		return;
	}
	alarm(0);
	p_apunta("%s: terminal abierta", ip);
	ultimo = ahora_mono_ms();
	for (;;) {
		struct pollfd q[2] = { { fd, POLLIN, 0 }, { pty, POLLIN, 0 } };
		static uint8_t b[65536 + 16];
		int r = poll(q, 2, 60000);
		if (ahora_mono_ms() - ultimo > 30 * 60000)
			break;	/* (media hora sin nada: se cierra) */
		if (r <= 0)
			continue;
		if (q[1].revents & (POLLIN | POLLHUP | POLLERR)) {
			ssize_t k = read(pty, b, 4096);
			if (k <= 0)
				break;	/* (la orden ha acabado) */
			if (ws_manda(fd, 2, b, (size_t)k) < 0)
				break;
		}
		if (q[0].revents & (POLLIN | POLLHUP | POLLERR)) {
			uint8_t c[2], x[8], mk[4];
			uint64_t n;
			int op, i;
			if (lee_todo(fd, c, 2) < 0)
				break;
			op = c[0] & 15;
			n = c[1] & 127;
			if (!(c[1] & 0x80))
				break;	/* (lo del navegador va siempre enmascarado) */
			if (n == 126) {
				if (lee_todo(fd, x, 2) < 0)
					break;
				n = (uint64_t)x[0] << 8 | x[1];
			} else if (n == 127) {
				if (lee_todo(fd, x, 8) < 0)
					break;
				for (n = 0, i = 0; i < 8; i++)
					n = n << 8 | x[i];
			}
			if (n > 65536 || lee_todo(fd, mk, 4) < 0 || (n && lee_todo(fd, b, (size_t)n) < 0))
				break;
			for (i = 0; i < (int)n; i++)
				b[i] ^= mk[i & 3];
			ultimo = ahora_mono_ms();
			if (op == 8) {
				ws_manda(fd, 8, 0, 0);
				break;
			} else if (op == 9)
				ws_manda(fd, 10, b, (size_t)n);
			else if (op <= 2 && n && escribe_todo(pty, b, (size_t)n) < 0)
				break;
		}
	}
	close(pty);
	p_apunta("%s: terminal cerrada", ip);
}

/* ---- una conexión ---- */
static int lee_hasta(int fd, char *b, size_t cabe, size_t *n, int64_t fin, const char *busca, size_t *pos)
{
	for (;;) {
		struct pollfd q = { fd, POLLIN, 0 };
		int64_t falta = fin - ahora_mono_ms();
		ssize_t k;
		if (busca) {
			char *x = memmem(b, *n, busca, strlen(busca));
			if (x) {
				*pos = (size_t)(x - b) + strlen(busca);
				return 0;
			}
		} else if (*n >= cabe)
			return 0;
		if (*n >= cabe)
			return -2;
		if (falta <= 0)
			return -1;
		if (poll(&q, 1, (int)falta) <= 0)
			continue;
		k = read(fd, b + *n, cabe - *n);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return -3;
		*n += k;
	}
}

static void conexion(int fd, const char *ip_par)
{
	static char cab[MAX_CAB + 1];
	size_t n = 0;
	int veces = 0;
	for (;;) {
		http_pet p;
		size_t fin_cab = 0, max;
		char *cuerpo = 0, ip[64];
		int e, r, cabeza, por_nginx;
		e = lee_hasta(fd, cab, MAX_CAB, &n, ahora_mono_ms() + (veces ? 15000 : 10000), "\r\n\r\n", &fin_cab);
		if (e == -2) {
			error_json(fd, 431, "Cabeceras demasiado grandes.", 1);
			return;
		}
		if (e < 0)
			return;
		/* (lo que no es /api/archivo-sube ni /api/importa: 64 KB) */
		max = (!memcmp(cab, "POST /api/archivo-sube", 22) || !memcmp(cab, "POST /api/importa", 17)) ? PANEL_MAX_SUBIDA + 1024 : MAX_CUERPO;
		e = http_analiza(cab, fin_cab, &p, max);
		if (e) {
			error_json(fd, e, "La petición no vale.", 1);
			return;
		}
		cabeza = !strcmp(p.metodo, "HEAD");
		/* la IP: la de la conexión; detrás de nginx (127.0.0.1 con su marca), la que dice nginx */
		/* (y si viene de nginx, ha venido con TLS: el Origin es https://) */
		copia(ip, ip_par, sizeof ip);
		por_nginx = (!strcmp(ip_par, "127.0.0.1") || !strcmp(ip_par, "::1")) && secreto[0] && iguales_ct(p.nginx, secreto);
		if (por_nginx && p.real_ip[0])
			copia(ip, p.real_ip, sizeof ip);
		if (p.largo) {
			size_t ya = n - fin_cab, k;
			cuerpo = malloc(p.largo + 1);
			if (!cuerpo) {
				error_json(fd, 503, "Sin memoria.", 1);
				return;
			}
			k = ya < p.largo ? ya : p.largo;
			memcpy(cuerpo, cab + fin_cab, k);
			if (k < p.largo) {
				size_t m = k;
				e = lee_hasta(fd, cuerpo, p.largo, &m, ahora_mono_ms() + 120000, 0, 0);
				if (e < 0 || m < p.largo) {
					free(cuerpo);
					error_json(fd, 408, "La petición no ha llegado entera.", 1);
					return;
				}
				n = fin_cab;	/* (no queda nada detrás) */
			}
			cuerpo[p.largo] = 0;
		} else
			cuerpo = 0;
		if (!strcmp(p.metodo, "GET") && !strcmp(p.ruta, "/api/terminal") && !strcasecmp(p.upgrade, "websocket")) {
			terminal(fd, &p, ip, por_nginx || !directo);
			free(cuerpo);
			return;
		}
		if (!strcmp(p.metodo, "POST") && !strncmp(p.ruta, "/api/", 5))
			r = api(fd, &p, ip, cuerpo ? cuerpo : (char *)"", p.largo, 0, por_nginx || !directo);
		else if (!strcmp(p.metodo, "POST"))
			r = error_json(fd, 404, "No hay nada aquí.", 0);
		else {
			const struct estatico *s = 0;
			int i;
			for (i = 0; ESTATICO[i].ruta; i++)
				if (!strcmp(ESTATICO[i].ruta, p.ruta))
					s = &ESTATICO[i];
			if (s)
				r = responde(fd, 200, s->tipo, 0, s->d, s->n, 0, cabeza);
			else
				r = responde(fd, 404, "text/plain; charset=utf-8", 0, "No hay nada aquí.\n", 18, 0, cabeza);
		}
		free(cuerpo);
		/* lo que sobra (la petición siguiente, si ya ha llegado) */
		if (n > fin_cab + p.largo && !p.largo) {
			memmove(cab, cab + fin_cab, n - fin_cab);
			n -= fin_cab;
		} else if (n > fin_cab + p.largo) {
			memmove(cab, cab + fin_cab + p.largo, n - fin_cab - p.largo);
			n -= fin_cab + p.largo;
		} else
			n = 0;
		if (r < 0 || p.cerrar || ++veces >= 100)
			return;
	}
}

/* ---- el servicio ---- */
static volatile sig_atomic_t acaba, hijos;
static void al_acabar(int s)
{
	(void)s;
	acaba = 1;
}
static void al_hijo(int s)
{
	int e = errno, st;
	(void)s;
	while (waitpid(-1, &st, WNOHANG) > 0)
		if (hijos > 0)
			hijos--;
	errno = e;
}

static int escucha(const char *ip, int puerto)
{
	int fd, uno = 1;
	unsigned char b[16];
	if (inet_pton(AF_INET, ip, b) == 1) {
		struct sockaddr_in a;
		fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
		if (fd < 0)
			return -1;
		setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
		memset(&a, 0, sizeof a);
		a.sin_family = AF_INET;
		a.sin_port = htons(puerto);
		memcpy(&a.sin_addr, b, 4);
		if (bind(fd, (struct sockaddr *)&a, sizeof a) < 0 || listen(fd, 32) < 0) {
			close(fd);
			return -1;
		}
		return fd;
	}
	if (inet_pton(AF_INET6, ip, b) == 1) {
		struct sockaddr_in6 a;
		fd = socket(AF_INET6, SOCK_STREAM | SOCK_CLOEXEC, 0);
		if (fd < 0)
			return -1;
		setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
		setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &uno, sizeof uno);
		memset(&a, 0, sizeof a);
		a.sin6_family = AF_INET6;
		a.sin6_port = htons(puerto);
		memcpy(&a.sin6_addr, b, 16);
		if (bind(fd, (struct sockaddr *)&a, sizeof a) < 0 || listen(fd, 32) < 0) {
			close(fd);
			return -1;
		}
		return fd;
	}
	errno = EINVAL;
	return -1;
}

int paneld_main(int argc, char **argv)
{
	int puerto = PANEL_PUERTO, i, fds[2], nf = 0;
	const char *dir = 0;
	struct sigaction sa;
	for (i = 0; i < argc; i++) {
		if (!strcmp(argv[i], "--puerto") && i + 1 < argc)
			puerto = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--directo") && i + 1 < argc)
			dir = argv[++i];
	}
	if (puerto < 1 || puerto > 65535) {
		p_apunta("el puerto no vale");
		return 2;
	}
	if (geteuid() == 0 && !p_prueba()) {
		p_apunta("PANELD no corre como uid 0 (usuario=panel en su .servicio)");
		return 1;
	}
	signal(SIGPIPE, SIG_IGN);
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = al_acabar;
	sigaction(SIGTERM, &sa, 0);
	sigaction(SIGINT, &sa, 0);
	sa.sa_handler = al_hijo;
	sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
	sigaction(SIGCHLD, &sa, 0);
	fds[nf] = escucha("127.0.0.1", puerto);
	if (fds[nf] < 0) {
		p_apunta("no se puede escuchar en 127.0.0.1:%d: %s", puerto, strerror(errno));
		return 1;
	}
	nf++;
	if (dir) {
		char ip[64];
		const char *dp = strrchr(dir, ':');
		int pd = dp ? atoi(dp + 1) : 0;
		if (!dp || (size_t)(dp - dir) >= sizeof ip || pd < 1 || pd > 65535) {
			p_apunta("--directo IP:PUERTO");
			return 2;
		}
		memcpy(ip, dir, dp - dir);
		ip[dp - dir] = 0;
		fds[nf] = escucha(ip, pd);
		if (fds[nf] < 0) {
			p_apunta("no se puede escuchar en %s: %s", dir, strerror(errno));
			return 1;
		}
		nf++;
		directo = 1;
		p_apunta("[!] --directo: también en %s, SIN TLS (solo para pruebas)", dir);
	}
	pide_secreto();
	p_apunta("el panel, en 127.0.0.1:%d (uid %u; el ayudante en %s; %s)", puerto, (unsigned)geteuid(), p_sock(),
		 secreto[0] ? "con la marca de nginx" : "aún sin la marca de nginx");
	while (!acaba) {
		struct pollfd q[2];
		int k;
		for (k = 0; k < nf; k++) {
			q[k].fd = fds[k];
			q[k].events = POLLIN;
			q[k].revents = 0;
		}
		if (poll(q, nf, 1000) <= 0)
			continue;
		for (k = 0; k < nf; k++) {
			struct sockaddr_storage a;
			socklen_t la = sizeof a;
			char ip[64] = "?";
			int fd;
			pid_t h;
			if (!(q[k].revents & POLLIN))
				continue;
			fd = accept4(fds[k], (struct sockaddr *)&a, &la, SOCK_CLOEXEC);
			if (fd < 0)
				continue;
			if (a.ss_family == AF_INET)
				inet_ntop(AF_INET, &((struct sockaddr_in *)&a)->sin_addr, ip, sizeof ip);
			else if (a.ss_family == AF_INET6)
				inet_ntop(AF_INET6, &((struct sockaddr_in6 *)&a)->sin6_addr, ip, sizeof ip);
			if (hijos >= MAX_HIJOS) {
				error_json(fd, 503, "Hay demasiadas conexiones: prueba dentro de un momento.", 1);
				close(fd);
				continue;
			}
			if (!secreto[0])
				pide_secreto();
			h = fork();
			if (h == 0) {
				int j;
				for (j = 0; j < nf; j++)
					close(fds[j]);
				signal(SIGCHLD, SIG_DFL);
				signal(SIGTERM, SIG_DFL);
				alarm(600);	/* (una conexión, 10 minutos como mucho en todo) */
				conexion(fd, ip);
				shutdown(fd, SHUT_WR);
				close(fd);
				_exit(0);
			}
			if (h > 0)
				hijos++;
			close(fd);
		}
	}
	p_apunta("el panel acaba");
	return 0;
}
