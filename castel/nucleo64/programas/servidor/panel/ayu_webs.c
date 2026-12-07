/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/ayu_webs.c - el Panel Hispa, el AYUDANTE:
 * Webs (nginx: una carpeta y un «server» por web, PHP sí o no, redirección,
 * SSL con acme.sh), Archivos (dentro de las webs) y nginx delante del panel.
 *
 * Todo lo que toca las carpetas de las webs se hace en un proceso hijo que
 * baja antes a «web» (uid 130, el de nginx y PHP-FPM): así, un enlace o lo
 * que haya dejado allí una web comprometida no da más de lo que «web» ya
 * puede (el núcleo lo impide), y nada de lo de uid 0 pasa por esas rutas. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "ayudante.h"

#define MAX_TEXTO (2u << 20)

/* ---- lo de cada web: webs/DOMINIO/panel.txt ---- */
struct web {
	char dom[254];
	int php, www, https;
	char redir[300];
	int cert;
};

static int redir_valida(const char *u)
{
	const char *h;
	size_t i;
	if (!u[0])
		return 1;
	if (strlen(u) > 290)
		return 0;
	if (!strncmp(u, "https://", 8))
		h = u + 8;
	else if (!strncmp(u, "http://", 7))
		h = u + 7;
	else
		return 0;
	if (!*h || *h == '/' || *h == '-' || *h == '.')
		return 0;
	for (i = 0; h[i] && h[i] != '/'; i++)
		if (!((h[i] >= 'a' && h[i] <= 'z') || (h[i] >= 'A' && h[i] <= 'Z') || (h[i] >= '0' && h[i] <= '9') || h[i] == '.' || h[i] == '-' || h[i] == ':'))
			return 0;
	for (; h[i]; i++)
		if (!((h[i] >= 'a' && h[i] <= 'z') || (h[i] >= 'A' && h[i] <= 'Z') || (h[i] >= '0' && h[i] <= '9') || h[i] == '.' || h[i] == '-' || h[i] == '_' || h[i] == '~' || h[i] == '/' || h[i] == '%'))
			return 0;
	return 1;
}

static void lee_web(const char *dom, struct web *w)
{
	char r[600], *t, *l, *q;
	struct stat st;
	memset(w, 0, sizeof *w);
	copia(w->dom, dom, sizeof w->dom);
	snprintf(r, sizeof r, "%s/%s/panel.txt", p_webs(), dom);
	t = lee_archivo(r, 8192, 0);
	if (t) {
		for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
			char *v = strchr(l, '=');
			if (!v)
				continue;
			*v++ = 0;
			if (!strcmp(l, "php"))
				w->php = !strcmp(v, "si");
			else if (!strcmp(l, "www"))
				w->www = !strcmp(v, "si");
			else if (!strcmp(l, "https"))
				w->https = !strcmp(v, "si");
			else if (!strcmp(l, "redir") && redir_valida(v))
				copia(w->redir, v, sizeof w->redir);
		}
		free(t);
	}
	snprintf(r, sizeof r, "%s/%s/certificado/fullchain.pem", p_webs(), dom);
	w->cert = stat(r, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0;
	snprintf(r, sizeof r, "%s/%s/certificado/clave.pem", p_webs(), dom);
	if (w->cert)
		w->cert = stat(r, &st) == 0 && S_ISREG(st.st_mode);
}

/* el «server» de la web: solo con lo ya mirado (dominio_valido, redir_valida) */
static int escribe_sitio(const struct web *w, char *err, size_t cabe)
{
	char r[600], b[600];
	const char *W = p_webs(), *D = w->dom;
	jb j;
	int x;
	jb_ini(&j);
	jb_fmt(&j, "# %s: lo escribe el Panel Hispa (se rehace al cambiar la web en el panel;\n# lo propio, mejor en otro archivo). docs/64/PANEL.md\n", D);
	jb_txt(&j, "server {\n    listen 80;\n    listen [::]:80;\n");
	if (w->cert)
		jb_txt(&j, "    listen 443 ssl;\n    listen [::]:443 ssl;\n    http2 on;\n");
	jb_fmt(&j, "    server_name %s", D);
	if (w->www)
		jb_fmt(&j, " www.%s", D);
	jb_txt(&j, ";\n");
	if (w->cert)
		jb_fmt(&j, "    ssl_certificate     %s/%s/certificado/fullchain.pem;\n    ssl_certificate_key %s/%s/certificado/clave.pem;\n", W, D, W, D);
	jb_fmt(&j, "    root %s/%s/publico;\n    index index.html index.htm%s;\n", W, D, w->php ? " index.php" : "");
	jb_txt(&j, "    location ^~ /.well-known/acme-challenge/ {\n        default_type text/plain;\n        try_files $uri =404;\n    }\n");
	jb_txt(&j, "    location ~ /\\.(?!well-known/) {\n        return 404;\n    }\n");
	if (w->redir[0])
		jb_fmt(&j, "    location / {\n        return 301 %s;\n    }\n", w->redir);
	else if (w->https && w->cert)
		jb_txt(&j, "    if ($scheme = http) {\n        return 301 https://$host$request_uri;\n    }\n");
	if (w->php)
		jb_txt(&j, "    location ~ [^/]\\.php(/|$) {\n        fastcgi_split_path_info ^(.+?\\.php)(/.*)$;\n        try_files $fastcgi_script_name =404;\n"
			   "        fastcgi_pass 127.0.0.1:9000;\n        fastcgi_index index.php;\n        fastcgi_param SCRIPT_FILENAME $document_root$fastcgi_script_name;\n"
			   "        fastcgi_param PATH_INFO $fastcgi_path_info;\n        include /fastcgi_params;\n    }\n");
	else
		jb_txt(&j, "    # sin PHP: el código de un .php no se enseña\n    location ~ \\.php(/|$) {\n        return 403;\n    }\n");
	jb_txt(&j, "}\n");
	snprintf(r, sizeof r, "%s/%s/sitio.conf", W, D);
	/* (la de antes, por si nginx -t no la quiere) */
	snprintf(b, sizeof b, "%s/%s/sitio.conf.antes", W, D);
	unlink(b);
	if (link(r, b) < 0 && errno != ENOENT) {
		char *t = lee_archivo(r, 1 << 16, 0);
		if (t) {
			escribe_archivo(b, t, strlen(t), 0644);
			free(t);
		}
	}
	x = j.mal ? -1 : escribe_archivo(r, j.d, j.n, 0644);
	if (x < 0)
		snprintf(err, cabe, "no se puede escribir %s: %s", r, strerror(errno));
	jb_lib(&j);
	return x;
}

static int escribe_panel_txt(const struct web *w, char *err, size_t cabe)
{
	char r[600], t[600];
	int n = snprintf(t, sizeof t, "# lo de la web en el Panel Hispa\nphp=%s\nwww=%s\nhttps=%s\nredir=%s\n", w->php ? "si" : "no", w->www ? "si" : "no", w->https ? "si" : "no", w->redir);
	snprintf(r, sizeof r, "%s/%s/panel.txt", p_webs(), w->dom);
	if (escribe_archivo(r, t, n, 0644) < 0) {
		snprintf(err, cabe, "no se puede escribir %s: %s", r, strerror(errno));
		return -1;
	}
	return 0;
}

/* nginx -t (como web) y, si vale, reiniciar nginx; si no, lo de antes */
static int nginx_comprueba(char *msg, size_t cabe)
{
	const char *argv[8];
	char s[4000];
	int c;
	if (!hay_prog("NGINX")) {
		snprintf(msg, cabe, "nginx no está instalado en este equipo: la web queda preparada para cuando lo esté.");
		return 1;
	}
	argv[0] = prog("NGINX");
	argv[1] = "-t";
	argv[2] = "-p";
	argv[3] = "/casa/.servicios/nginx/";
	argv[4] = "-c";
	argv[5] = "/nginx.conf";
	argv[6] = 0;
	c = ejecuta(argv, UID_WEB, "/casa/.servicios/nginx", s, sizeof s, 30);
	if (c != 0) {
		snprintf(msg, cabe, "nginx no acepta la configuración: %s", s);
		return -1;
	}
	/* recargar sin cortar (nginx -s reload, como web: el maestro es de web);
	 * así no se pierde la respuesta del panel, que va por el mismo nginx. Si
	 * no se puede (no estaba en marcha), reiniciar el servicio */
	argv[1] = "-s";
	argv[2] = "reload";
	argv[3] = "-p";
	argv[4] = "/casa/.servicios/nginx/";
	argv[5] = "-c";
	argv[6] = "/nginx.conf";
	argv[7] = 0;
	if (ejecuta(argv, UID_WEB, "/casa/.servicios/nginx", s, sizeof s, 30) == 0) {
		snprintf(msg, cabe, "nginx, recargado con lo nuevo (sin cortar las conexiones).");
		return 0;
	}
	if (gestor("reinicia nginx", s, sizeof s) != 0) {
		snprintf(msg, cabe, "La configuración está bien, pero el servicio nginx no se reinicia: %s", s);
		return 1;
	}
	snprintf(msg, cabe, "nginx, reiniciado con lo nuevo.");
	return 0;
}

static int vuelve_sitio(void *a, jb *s, char *err, size_t cabe)
{
	const char *dom = a;
	char r[600], b[600];
	(void)s;
	snprintf(r, sizeof r, "%s/%s/sitio.conf", p_webs(), dom);
	snprintf(b, sizeof b, "%s/%s/sitio.conf.antes", p_webs(), dom);
	if (rename(b, r) < 0)
		unlink(r);	/* (no había antes: sin la suya) */
	(void)err;
	(void)cabe;
	return 0;
}

static int dominio_web(const char *d)
{
	return dominio_valido(d) && strncmp(d, "www.", 4) != 0;
}

/* ---- la lista ---- */
static int h_lista(void *a, jb *s, char *err, size_t cabe)
{
	DIR *d = opendir(p_webs());
	struct dirent *e;
	(void)a;
	(void)err;
	(void)cabe;
	jb_abre(s, '[');
	while (d && (e = readdir(d))) {
		struct web w;
		if (e->d_name[0] == '.' || e->d_name[0] == '_' || !dominio_valido(e->d_name))
			continue;
		lee_web(e->d_name, &w);
		jb_abre(s, '{');
		jb_kc(s, "dominio", w.dom);
		jb_kn(s, "php", w.php);
		jb_kn(s, "www", w.www);
		jb_kn(s, "https", w.https);
		jb_kc(s, "redir", w.redir);
		jb_kn(s, "cert", w.cert);
		jb_cierra(s, '}');
	}
	if (d)
		closedir(d);
	jb_cierra(s, ']');
	return 0;
}

void a_webs(pet *p, resp *r)
{
	jb s;
	char err[300];
	(void)p;
	jb_ini(&s);
	en_hijo(UID_WEB, h_lista, 0, &s, err, sizeof err);
	jb_clave(&r->j, "webs");
	if (s.n)
		jb_pon(&r->j, s.d, s.n);
	else
		jb_txt(&r->j, "[]");
	jb_lib(&s);
	jb_kn(&r->j, "nginx", hay_prog("NGINX"));
	jb_kn(&r->j, "php", hay_prog("PHP-FPM"));
	jb_kn(&r->j, "acme", hay_prog("BUSYBOX") && access("/acme.sh", R_OK) == 0);
	r_bien(r, "");
}

/* ---- crear, cambiar, borrar ---- */
static int h_crea(void *a, jb *s, char *err, size_t cabe)
{
	struct web *w = a;
	char r[600];
	const char *W = p_webs();
	(void)s;
	mkdir(W, 0755);
	snprintf(r, sizeof r, "%s/%s", W, w->dom);
	if (mkdir(r, 0755) < 0) {
		snprintf(err, cabe, errno == EEXIST ? "ya hay una web «%s»" : "no se puede crear la carpeta: %s", errno == EEXIST ? w->dom : strerror(errno));
		return -1;
	}
	snprintf(r, sizeof r, "%s/%s/publico", W, w->dom);
	mkdir(r, 0755);
	snprintf(r, sizeof r, "%s/%s/certificado", W, w->dom);
	mkdir(r, 0700);
	snprintf(r, sizeof r, "%s/%s/publico/index.html", W, w->dom);
	{
		char t[1200];
		int n = snprintf(t, sizeof t, "<!doctype html>\n<html lang=\"es\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\">"
					   "<title>%s</title></head>\n<body style=\"font-family:sans-serif;font-size:20px;max-width:40em;margin:3em auto;padding:0 1em\">"
					   "<h1>%s</h1><p>✔ La web funciona. Sube aquí tus archivos (Panel Hispa → Archivos → %s → publico).</p></body></html>\n",
				 w->dom, w->dom, w->dom);
		escribe_archivo(r, t, n, 0644);
	}
	if (escribe_panel_txt(w, err, cabe) < 0 || escribe_sitio(w, err, cabe) < 0)
		return -1;
	return 0;
}

void a_web_crea(pet *p, resp *r)
{
	struct web w;
	char err[600], m[4300];
	jb s;
	int c;
	memset(&w, 0, sizeof w);
	copia(w.dom, arg(p, "dominio"), sizeof w.dom);
	{
		size_t i;
		for (i = 0; w.dom[i]; i++)
			if (w.dom[i] >= 'A' && w.dom[i] <= 'Z')
				w.dom[i] += 32;
	}
	if (!dominio_web(w.dom)) {
		r_mal(r, "Ese dominio no vale: letras sin acentos, cifras, «-» y puntos (por ejemplo ejemplo.es), sin «www.» delante.");
		return;
	}
	w.php = !strcmp(arg(p, "php"), "si");
	w.www = strcmp(arg(p, "www"), "no") != 0;
	jb_ini(&s);
	c = en_hijo(UID_WEB, h_crea, &w, &s, err, sizeof err);
	jb_lib(&s);
	if (c < 0) {
		r_mal(r, "No se puede crear: %s", err);
		return;
	}
	c = nginx_comprueba(m, sizeof m);
	if (c < 0) {
		r_mal(r, "%s (la carpeta está creada; el «server», no)", m);
		jb_ini(&s);
		en_hijo(UID_WEB, vuelve_sitio, w.dom, &s, err, sizeof err);
		jb_lib(&s);
		return;
	}
	auditoria(p, "web: crea %s (php=%d www=%d)", w.dom, w.php, w.www);
	r_bien(r, "Web «%s» creada. %s", w.dom, m);
}

static int h_cambia(void *a, jb *s, char *err, size_t cabe)
{
	struct web *w = a;
	char r[600];
	struct stat st;
	(void)s;
	snprintf(r, sizeof r, "%s/%s", p_webs(), w->dom);
	if (lstat(r, &st) < 0 || !S_ISDIR(st.st_mode)) {
		snprintf(err, cabe, "no hay ninguna web «%s»", w->dom);
		return -1;
	}
	if (escribe_panel_txt(w, err, cabe) < 0 || escribe_sitio(w, err, cabe) < 0)
		return -1;
	return 0;
}

static int h_lee_web(void *a, jb *s, char *err, size_t cabe)
{
	struct web w;
	char r[600];
	struct stat st;
	snprintf(r, sizeof r, "%s/%s", p_webs(), (const char *)a);
	if (lstat(r, &st) < 0 || !S_ISDIR(st.st_mode)) {
		snprintf(err, cabe, "no hay ninguna web «%s»", (const char *)a);
		return -1;
	}
	lee_web(a, &w);
	jb_pon(s, (const char *)&w, sizeof w);
	return 0;
}

static int carga_web(const char *dom, struct web *w, char *err, size_t cabe)
{
	jb s;
	int c;
	jb_ini(&s);
	c = en_hijo(UID_WEB, h_lee_web, (void *)dom, &s, err, cabe);
	if (c == 0 && s.n == sizeof *w) {
		memcpy(w, s.d, sizeof *w);
		w->dom[sizeof w->dom - 1] = 0;
		w->redir[sizeof w->redir - 1] = 0;
		if (!redir_valida(w->redir))
			w->redir[0] = 0;
		copia(w->dom, dom, sizeof w->dom);
	} else if (c == 0)
		c = -1;
	jb_lib(&s);
	return c;
}

void a_web_cambia(pet *p, resp *r)
{
	struct web w;
	char err[600], m[4300];
	const char *dom = arg(p, "dominio"), *x;
	jb s;
	int c;
	if (!dominio_web(dom)) {
		r_mal(r, "Ese dominio no vale.");
		return;
	}
	if (carga_web(dom, &w, err, sizeof err) < 0) {
		r_mal(r, "%s", err);
		return;
	}
	if ((x = arg(p, "php"))[0])
		w.php = !strcmp(x, "si");
	if ((x = arg(p, "www"))[0])
		w.www = !strcmp(x, "si");
	if ((x = arg(p, "https"))[0])
		w.https = !strcmp(x, "si");
	if (msg_arg(p->m, 5, "redir", 0)) {
		x = arg(p, "redir");
		if (!redir_valida(x)) {
			r_mal(r, "La dirección de la redirección no vale: tiene que empezar por https:// o http://, sin espacios ni comillas.");
			return;
		}
		copia(w.redir, x, sizeof w.redir);
	}
	if (w.https && !w.cert) {
		r_mal(r, "Para llevar todo a https hace falta antes su certificado (botón «Pedir certificado»).");
		return;
	}
	jb_ini(&s);
	c = en_hijo(UID_WEB, h_cambia, &w, &s, err, sizeof err);
	jb_lib(&s);
	if (c < 0) {
		r_mal(r, "No se puede cambiar: %s", err);
		return;
	}
	c = nginx_comprueba(m, sizeof m);
	if (c < 0) {
		jb_ini(&s);
		en_hijo(UID_WEB, vuelve_sitio, w.dom, &s, err, sizeof err);
		jb_lib(&s);
		r_mal(r, "%s (se deja como estaba)", m);
		return;
	}
	auditoria(p, "web: cambia %s (php=%d www=%d https=%d redir=%s)", w.dom, w.php, w.www, w.https, w.redir[0] ? w.redir : "-");
	r_bien(r, "Guardado. %s", m);
}

static void fecha_hora(char *d, size_t cabe)
{
	time_t t = time(0);
	struct tm tm;
	localtime_r(&t, &tm);
	strftime(d, cabe, "%Y%m%d-%H%M%S", &tm);
}

static int h_borra(void *a, jb *s, char *err, size_t cabe)
{
	const char *dom = a;
	char r[600], d[700], f[32];
	(void)s;
	snprintf(r, sizeof r, "%s/.papelera", p_webs());
	mkdir(r, 0700);
	fecha_hora(f, sizeof f);
	snprintf(r, sizeof r, "%s/%s", p_webs(), dom);
	snprintf(d, sizeof d, "%s/.papelera/%s-%s", p_webs(), dom, f);
	if (rename(r, d) < 0) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	/* (nginx ya no lee su «server»: en la papelera no está en webs/DOMINIO/sitio.conf) */
	return 0;
}

void a_web_borra(pet *p, resp *r)
{
	const char *dom = arg(p, "dominio");
	char err[600], m[4300];
	jb s;
	int c;
	if (!dominio_web(dom) || strcmp(arg(p, "confirma"), dom)) {
		r_mal(r, "Para borrar una web hay que escribir su dominio otra vez.");
		return;
	}
	jb_ini(&s);
	c = en_hijo(UID_WEB, h_borra, (void *)dom, &s, err, sizeof err);
	jb_lib(&s);
	if (c < 0) {
		r_mal(r, "No se puede: %s", err);
		return;
	}
	nginx_comprueba(m, sizeof m);
	auditoria(p, "web: borra %s (a la papelera)", dom);
	r_bien(r, "Web «%s» quitada (está en la papelera de las webs, por si acaso). %s", dom, m);
}

/* ---- SSL con acme.sh (HTTP-01; una tarea larga, como «web») ---- */
static void ssl_acaba(int codigo, const char *dom)
{
	struct web w;
	char err[600], m[4300];
	jb s;
	if (codigo != 0 || carga_web(dom, &w, err, sizeof err) < 0) {
		p_apunta("web %s: el certificado no se ha podido pedir (código %d)", dom, codigo);
		return;
	}
	w.https = 1;
	jb_ini(&s);
	en_hijo(UID_WEB, h_cambia, &w, &s, err, sizeof err);
	jb_lib(&s);
	if (nginx_comprueba(m, sizeof m) < 0) {
		jb_ini(&s);
		en_hijo(UID_WEB, vuelve_sitio, (void *)dom, &s, err, sizeof err);
		jb_lib(&s);
	}
	p_apunta("web %s: certificado puesto; %s", dom, m);
}

void a_web_ssl(pet *p, resp *r)
{
	const char *dom = arg(p, "dominio");
	struct web w;
	char err[600], ww[300], pub[600], key[600], full[600];
	static char a1[24][300];
	const char *argv[40];
	int k = 0, n;
	if (!dominio_web(dom)) {
		r_mal(r, "Ese dominio no vale.");
		return;
	}
	if (!hay_prog("BUSYBOX") || access("/acme.sh", R_OK) != 0) {
		r_mal(r, "No está el paquete «acme» (acme.sh con BUSYBOX): instálalo en Actualizaciones.");
		return;
	}
	if (carga_web(dom, &w, err, sizeof err) < 0) {
		r_mal(r, "%s", err);
		return;
	}
	snprintf(ww, sizeof ww, "www.%s", dom);
	snprintf(pub, sizeof pub, "%s/%s/publico", p_webs(), dom);
	snprintf(key, sizeof key, "%s/%s/certificado/clave.pem", p_webs(), dom);
	snprintf(full, sizeof full, "%s/%s/certificado/fullchain.pem", p_webs(), dom);
	(void)a1;
	argv[k++] = prog("BUSYBOX");
	argv[k++] = "sh";
	argv[k++] = "/acme.sh";
	argv[k++] = "--home";
	argv[k++] = "/casa/.servicios/acme";
	argv[k++] = "--issue";
	argv[k++] = "-d";
	argv[k++] = dom;
	if (w.www) {
		argv[k++] = "-d";
		argv[k++] = ww;
	}
	argv[k++] = "-w";
	argv[k++] = pub;
	argv[k++] = "--keylength";
	argv[k++] = "ec-256";
	argv[k++] = "--server";
	argv[k++] = "letsencrypt";
	argv[k++] = 0;
	argv[k++] = prog("BUSYBOX");
	argv[k++] = "sh";
	argv[k++] = "/acme.sh";
	argv[k++] = "--home";
	argv[k++] = "/casa/.servicios/acme";
	argv[k++] = "--install-cert";
	argv[k++] = "-d";
	argv[k++] = dom;
	argv[k++] = "--ecc";
	argv[k++] = "--key-file";
	argv[k++] = key;
	argv[k++] = "--fullchain-file";
	argv[k++] = full;
	argv[k++] = 0;
	argv[k++] = 0;
	carpeta_servicio("acme", UID_WEB);
	n = tarea_lanza("Pedir el certificado de una web (acme.sh, Let's Encrypt)", argv, UID_WEB, "/casa/.servicios/acme", ssl_acaba, dom);
	if (n < 0) {
		r_mal(r, "No se puede lanzar: hay demasiadas tareas.");
		return;
	}
	auditoria(p, "web: pide el certificado de %s (tarea %d)", dom, n);
	jb_kn(&r->j, "tarea", n);
	r_bien(r, "Pidiendo el certificado de %s (tarea %d). Hace falta que el dominio apunte a este servidor y que el puerto 80 esté abierto.", dom, n);
}

/* ---- Archivos ---- */
struct op {
	char ruta[1100], ruta2[1100], nombre[256];
	const char *datos;
	uint32_t n;
	int todo, sobre;
};

static int nombre_archivo(const char *s)
{
	size_t i;
	if (!s[0] || strlen(s) > 255 || !strcmp(s, ".") || !strcmp(s, ".."))
		return 0;
	for (i = 0; s[i]; i++)
		if ((unsigned char)s[i] < 0x20 || s[i] == '/' || s[i] == '\\' || s[i] == 0x7f)
			return 0;
	return 1;
}

/* la ruta de Archivos (dentro de las webs, sin _panel) */
static int ruta_arch(const char *rel, char *d, size_t cabe)
{
	while (*rel == '/')
		rel++;
	if (!strncmp(rel, "_panel", 6) && (rel[6] == 0 || rel[6] == '/'))
		return -1;
	return ruta_dentro(p_webs(), rel, d, cabe);
}

static int h_lista_arch(void *a, jb *s, char *err, size_t cabe)
{
	struct op *o = a;
	DIR *d = opendir(o->ruta);
	struct dirent *e;
	int n = 0;
	if (!d) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	jb_abre(s, '[');
	while ((e = readdir(d)) && n < 5000) {
		char r[1400];
		struct stat st;
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		if (!strcmp(o->ruta, p_webs()) && !strcmp(e->d_name, "_panel"))
			continue;
		snprintf(r, sizeof r, "%s/%s", o->ruta, e->d_name);
		if (lstat(r, &st) < 0)
			continue;
		jb_abre(s, '{');
		jb_kc(s, "nombre", e->d_name);
		jb_kc(s, "tipo", S_ISDIR(st.st_mode) ? "carpeta" : S_ISLNK(st.st_mode) ? "enlace" : S_ISREG(st.st_mode) ? "archivo" : "otro");
		jb_kn(s, "octetos", st.st_size);
		jb_kn(s, "cambiado", st.st_mtime);
		jb_cierra(s, '}');
		n++;
	}
	closedir(d);
	jb_cierra(s, ']');
	return 0;
}

static int prepara(pet *p, resp *r, struct op *o)
{
	memset(o, 0, sizeof *o);
	if (ruta_arch(arg(p, "ruta"), o->ruta, sizeof o->ruta) < 0) {
		r_mal(r, "Esa ruta no vale.");
		return -1;
	}
	return 0;
}

static void corre(pet *p, resp *r, int (*fn)(void *, jb *, char *, size_t), struct op *o, const char *clave, const char *hecho)
{
	jb s;
	char err[600];
	int c;
	jb_ini(&s);
	c = en_hijo(UID_WEB, fn, o, &s, err, sizeof err);
	if (c < 0) {
		r_mal(r, "No se puede: %s", err);
		jb_lib(&s);
		return;
	}
	if (clave) {
		jb_clave(&r->j, clave);
		if (s.n)
			jb_pon(&r->j, s.d, s.n);
		else
			jb_txt(&r->j, "null");
	}
	jb_lib(&s);
	if (hecho) {
		auditoria(p, "archivos: %s %s", hecho, arg(p, "ruta"));
		r_bien(r, "Hecho.");
	} else
		r_bien(r, "");
}

void a_archivos(pet *p, resp *r)
{
	struct op o;
	if (prepara(p, r, &o) < 0)
		return;
	corre(p, r, h_lista_arch, &o, "archivos", 0);
}

static int h_lee(void *a, jb *s, char *err, size_t cabe)
{
	struct op *o = a;
	size_t n;
	char *t = lee_archivo(o->ruta, o->todo ? PANEL_MAX_SUBIDA : MAX_TEXTO, &n);
	if (!t) {
		snprintf(err, cabe, errno == EFBIG ? "es demasiado grande (o no es un archivo)" : "%s", strerror(errno));
		return -1;
	}
	if (!o->todo && memchr(t, 0, n)) {
		free(t);
		snprintf(err, cabe, "no es texto (bájalo)");
		return -1;
	}
	jb_pon(s, t, n);
	free(t);
	return 0;
}

void a_archivo_lee(pet *p, resp *r)
{
	struct op o;
	jb s;
	char err[600];
	if (prepara(p, r, &o) < 0)
		return;
	jb_ini(&s);
	if (en_hijo(UID_WEB, h_lee, &o, &s, err, sizeof err) < 0) {
		r_mal(r, "No se puede abrir: %s", err);
		jb_lib(&s);
		return;
	}
	jb_clave(&r->j, "texto");
	jb_cadn(&r->j, s.d ? s.d : "", s.n);
	jb_lib(&s);
	r_bien(r, "");
}

void a_archivo_baja(pet *p, resp *r)
{
	struct op o;
	jb s;
	char err[600];
	const char *b;
	if (prepara(p, r, &o) < 0)
		return;
	o.todo = 1;
	jb_ini(&s);
	if (en_hijo(UID_WEB, h_lee, &o, &s, err, sizeof err) < 0) {
		r_mal(r, "No se puede bajar: %s", err);
		jb_lib(&s);
		return;
	}
	b = strrchr(o.ruta, '/');
	copia(r->nombre, b ? b + 1 : o.ruta, sizeof r->nombre);
	r->cuerpo = s.d ? s.d : strdup("");
	r->n_cuerpo = s.n;
	s.d = 0;
	r_bien(r, "");
}

static int h_escribe(void *a, jb *s, char *err, size_t cabe)
{
	struct op *o = a;
	struct stat st;
	(void)s;
	if (!o->sobre && lstat(o->ruta, &st) == 0) {
		snprintf(err, cabe, "ya hay uno que se llama así");
		return -1;
	}
	if (lstat(o->ruta, &st) == 0 && !S_ISREG(st.st_mode)) {
		snprintf(err, cabe, "no es un archivo");
		return -1;
	}
	if (escribe_archivo(o->ruta, o->datos, o->n, 0644) < 0) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	return 0;
}

void a_archivo_escribe(pet *p, resp *r)
{
	struct op o;
	if (prepara(p, r, &o) < 0)
		return;
	o.datos = arg_n(p, "texto", &o.n);
	o.sobre = 1;
	if (o.n > MAX_TEXTO) {
		r_mal(r, "Demasiado grande para el editor (2 MB).");
		return;
	}
	if (!strcmp(o.ruta, p_webs()) || !strchr(o.ruta + strlen(p_webs()) + 1, '/')) {
		r_mal(r, "Los archivos van dentro de la carpeta de una web.");
		return;
	}
	corre(p, r, h_escribe, &o, 0, "guarda");
}

void a_archivo_sube(pet *p, resp *r)
{
	struct op o;
	const char *nom = arg(p, "nombre");
	char dir[1100];
	if (prepara(p, r, &o) < 0)
		return;
	if (!nombre_archivo(nom)) {
		r_mal(r, "Ese nombre de archivo no vale.");
		return;
	}
	copia(dir, o.ruta, sizeof dir);
	if (!strcmp(dir, p_webs())) {
		r_mal(r, "Los archivos van dentro de la carpeta de una web.");
		return;
	}
	snprintf(o.ruta, sizeof o.ruta, "%s/%s", dir, nom);
	o.datos = arg_n(p, "datos", &o.n);
	o.sobre = !strcmp(arg(p, "sobre"), "si");
	if (o.n > PANEL_MAX_SUBIDA) {
		r_mal(r, "Demasiado grande (32 MB como mucho).");
		return;
	}
	corre(p, r, h_escribe, &o, 0, "sube");
}

static int h_borra_arch(void *a, jb *s, char *err, size_t cabe)
{
	struct op *o = a;
	struct stat st;
	char d[1300], f[32], pa[700];
	const char *b = strrchr(o->ruta, '/');
	(void)s;
	if (lstat(o->ruta, &st) < 0) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	if (S_ISDIR(st.st_mode) && rmdir(o->ruta) == 0)
		return 0;
	if (!S_ISDIR(st.st_mode) && !o->todo) {
		if (unlink(o->ruta) < 0) {
			snprintf(err, cabe, "%s", strerror(errno));
			return -1;
		}
		return 0;
	}
	/* una carpeta con cosas: a la papelera */
	snprintf(pa, sizeof pa, "%s/.papelera", p_webs());
	mkdir(pa, 0700);
	fecha_hora(f, sizeof f);
	snprintf(d, sizeof d, "%s/%s-%s", pa, f, b ? b + 1 : "x");
	if (rename(o->ruta, d) < 0) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	return 0;
}

void a_archivo_borra(pet *p, resp *r)
{
	struct op o;
	if (prepara(p, r, &o) < 0)
		return;
	if (!strcmp(o.ruta, p_webs()) || !strchr(o.ruta + strlen(p_webs()) + 1, '/')) {
		r_mal(r, "La carpeta de una web se quita en Webs.");
		return;
	}
	o.todo = 1;
	corre(p, r, h_borra_arch, &o, 0, "borra");
}

static int h_carpeta(void *a, jb *s, char *err, size_t cabe)
{
	struct op *o = a;
	(void)s;
	if (mkdir(o->ruta, 0755) < 0) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	return 0;
}

void a_carpeta_crea(pet *p, resp *r)
{
	struct op o;
	const char *nom = arg(p, "nombre");
	char dir[1100];
	if (prepara(p, r, &o) < 0)
		return;
	if (!nombre_archivo(nom) || !strcmp(o.ruta, p_webs())) {
		r_mal(r, "Ese nombre no vale (o las carpetas de las webs se crean en Webs).");
		return;
	}
	copia(dir, o.ruta, sizeof dir);
	snprintf(o.ruta, sizeof o.ruta, "%s/%s", dir, nom);
	corre(p, r, h_carpeta, &o, 0, "crea la carpeta");
}

static int h_renombra(void *a, jb *s, char *err, size_t cabe)
{
	struct op *o = a;
	struct stat st;
	(void)s;
	if (lstat(o->ruta2, &st) == 0) {
		snprintf(err, cabe, "ya hay uno que se llama así");
		return -1;
	}
	if (rename(o->ruta, o->ruta2) < 0) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	return 0;
}

void a_archivo_renombra(pet *p, resp *r)
{
	struct op o;
	const char *nom = arg(p, "nombre");
	char *b;
	if (prepara(p, r, &o) < 0)
		return;
	if (!nombre_archivo(nom) || !strcmp(o.ruta, p_webs()) || !strchr(o.ruta + strlen(p_webs()) + 1, '/')) {
		r_mal(r, "Ese nombre no vale (y las webs se cambian en Webs).");
		return;
	}
	copia(o.ruta2, o.ruta, sizeof o.ruta2);
	b = strrchr(o.ruta2, '/');
	snprintf(b + 1, sizeof o.ruta2 - (size_t)(b + 1 - o.ruta2), "%s", nom);
	corre(p, r, h_renombra, &o, 0, "renombra");
}

/* ---- nginx delante del panel (webs/_panel/sitio.conf y su certificado) ---- */
static const char *secreto_nginx(void)
{
	static char s[65];
	char r[400], *t;
	if (s[0])
		return s;
	snprintf(r, sizeof r, "%s/nginx.secreto", p_dir_panel());
	t = lee_archivo(r, 200, 0);
	if (t && strlen(t) >= 64) {
		memcpy(s, t, 64);
		s[64] = 0;
	} else {
		azar_hex(s, 32);
		escribe_archivo(r, s, 64, 0600);
	}
	free(t);
	return s;
}

const char *panel_secreto_nginx(void)
{
	return secreto_nginx();
}

struct front {
	int puerto;
	char secreto[65];
};

static int h_front(void *a, jb *s, char *err, size_t cabe)
{
	struct front *f = a;
	char r[600];
	const char *W = p_webs();
	jb j;
	int x;
	(void)s;
	mkdir(W, 0755);
	snprintf(r, sizeof r, "%s/_panel", W);
	mkdir(r, 0700);
	snprintf(r, sizeof r, "%s/_panel/certificado", W);
	mkdir(r, 0700);
	jb_ini(&j);
	jb_fmt(&j, "# El Panel Hispa, detrás de nginx (lo escribe el panel). docs/64/PANEL.md\n"
		   "map $http_upgrade $hispa_panel_upgrade {\n    default upgrade;\n    ''      close;\n}\n"
		   "server {\n    listen %d ssl;\n    listen [::]:%d ssl;\n    http2 on;\n    server_name _;\n"
		   "    ssl_certificate     %s/_panel/certificado/fullchain.pem;\n    ssl_certificate_key %s/_panel/certificado/clave.pem;\n"
		   "    client_max_body_size 33m;\n    add_header Strict-Transport-Security \"max-age=31536000\" always;\n"
		   "    location / {\n        proxy_pass http://127.0.0.1:%d;\n        proxy_http_version 1.1;\n        proxy_set_header Host $http_host;\n"
		   "        proxy_set_header X-Real-IP $remote_addr;\n        proxy_set_header X-Hispa-Nginx %s;\n"
		   "        proxy_set_header Upgrade $http_upgrade;\n        proxy_set_header Connection $hispa_panel_upgrade;\n"
		   "        proxy_read_timeout 300s;\n        proxy_request_buffering on;\n    }\n}\n",
		   f->puerto, f->puerto, W, W, PANEL_PUERTO, f->secreto);
	/* (lo que pide «openssl req» para el certificado propio) */
	snprintf(r, sizeof r, "%s/_panel/certificado/openssl.cnf", W);
	{
		static const char C[] = "[req]\ndistinguished_name=dn\nprompt=no\n[dn]\nCN=Panel Hispa\n";
		escribe_archivo(r, C, sizeof C - 1, 0600);
	}
	snprintf(r, sizeof r, "%s/_panel/sitio.conf", W);
	x = j.mal ? -1 : escribe_archivo(r, j.d, j.n, 0600);
	if (x < 0)
		snprintf(err, cabe, "no se puede escribir %s: %s", r, strerror(errno));
	jb_lib(&j);
	return x;
}

void a_panel_nginx(pet *p, resp *r)
{
	struct front f;
	char err[600], m[4300], s[4000], fc[600], kc[600], cnf[600];
	jb sal;
	struct stat st;
	memset(&f, 0, sizeof f);
	f.puerto = panel_puerto_publico();
	copia(f.secreto, secreto_nginx(), sizeof f.secreto);
	jb_ini(&sal);
	if (en_hijo(UID_WEB, h_front, &f, &sal, err, sizeof err) < 0) {
		jb_lib(&sal);
		r_mal(r, "No se puede: %s", err);
		return;
	}
	jb_lib(&sal);
	snprintf(fc, sizeof fc, "%s/_panel/certificado/fullchain.pem", p_webs());
	snprintf(kc, sizeof kc, "%s/_panel/certificado/clave.pem", p_webs());
	if (stat(fc, &st) < 0) {
		/* un certificado propio (el navegador avisa la primera vez) con la orden openssl del paquete acme */
		const char *argv[20];
		int k = 0;
		if (!hay_prog("OPENSSL")) {
			r_mal(r, "La configuración de nginx está preparada, pero falta el certificado: hace falta la orden OPENSSL (paquete «acme»), o pon uno en %s.", fc);
			return;
		}
		snprintf(cnf, sizeof cnf, "%s/_panel/certificado/openssl.cnf", p_webs());
		argv[k++] = prog("OPENSSL");
		argv[k++] = "req";
		argv[k++] = "-config";
		argv[k++] = cnf;
		argv[k++] = "-x509";
		argv[k++] = "-newkey";
		argv[k++] = "ec";
		argv[k++] = "-pkeyopt";
		argv[k++] = "ec_paramgen_curve:prime256v1";
		argv[k++] = "-nodes";
		argv[k++] = "-days";
		argv[k++] = "3650";
		argv[k++] = "-keyout";
		argv[k++] = kc;
		argv[k++] = "-out";
		argv[k++] = fc;
		argv[k++] = 0;
		if (ejecuta(argv, UID_WEB, "/casa/.servicios/nginx", s, sizeof s, 60) != 0) {
			r_mal(r, "No se puede hacer el certificado: %s", s);
			return;
		}
	}
	if (nginx_comprueba(m, sizeof m) < 0) {
		r_mal(r, "%s", m);
		return;
	}
	asegura_puerto(0);
	{
		char *t = lee_archivo(fc, 1 << 20, 0), h[100] = "?";
		if (t)
			huella_pem(t, h, sizeof h);
		free(t);
		jb_kc(&r->j, "huella", h);
		/* (y en la consola: el registro del ayudante; ADMIN PANEL huella la repite) */
		p_apunta("el certificado del panel: huella SHA-256 %s", h);
		auditoria(p, "nginx delante del panel, en el puerto %d", f.puerto);
		r_bien(r, "El panel, detrás de nginx con TLS en el puerto %d (%s). La huella del certificado: %s. Compárala con la que enseña el navegador y con «ADMIN PANEL huella» en la consola. %s",
		       f.puerto, strcmp(panel_desde(), "todos") ? "solo por Tailscale" : "abierto a Internet", h, m);
	}
}

/* un dominio para el panel: panel.DOMINIO con Let's Encrypt (acme.sh, HTTP-01
 * por la carpeta webs/panel.DOMINIO/publico, que sirve nginx en el 80); el
 * certificado, en webs/_panel/certificado (sustituye al propio) */
static int h_carpeta_panel_dom(void *a, jb *s, char *err, size_t cabe)
{
	char r[600];
	(void)s;
	snprintf(r, sizeof r, "%s/%s", p_webs(), (const char *)a);
	mkdir(r, 0755);
	snprintf(r, sizeof r, "%s/%s/publico", p_webs(), (const char *)a);
	if (mkdir(r, 0755) < 0 && errno != EEXIST) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	return 0;
}

static void panel_dom_acaba(int codigo, const char *dom)
{
	char m[4300];
	if (codigo) {
		p_apunta("%s: el certificado no se ha podido pedir (código %d); sigue el propio", dom, codigo);
		return;
	}
	pendiente_pon("panel_dominio", 0);	/* [fase 3] (si lo dejó pendiente la primera entrada) */
	nginx_comprueba(m, sizeof m);
	p_apunta("el panel, con el certificado de Let's Encrypt de %s; %s", dom, m);
}

void a_panel_dominio(pet *p, resp *r)
{
	const char *d = arg(p, "dominio");
	static char dom[260], pub[600], key[600], full[600];
	char err[300];
	const char *argv[40];
	jb s;
	int k = 0, n;
	if (!dominio_web(d)) {
		r_mal(r, "Ese dominio no vale (ejemplo.es: el panel será panel.ejemplo.es).");
		return;
	}
	if (!hay_prog("BUSYBOX") || access("/acme.sh", R_OK) != 0) {
		r_mal(r, "No está el paquete «acme» (acme.sh con BUSYBOX).");
		return;
	}
	snprintf(dom, sizeof dom, "panel.%s", d);
	if (!dominio_valido(dom)) {
		r_mal(r, "Ese dominio es demasiado largo.");
		return;
	}
	jb_ini(&s);
	if (en_hijo(UID_WEB, h_carpeta_panel_dom, dom, &s, err, sizeof err) < 0) {
		jb_lib(&s);
		r_mal(r, "No se puede preparar la carpeta: %s", err);
		return;
	}
	jb_lib(&s);
	snprintf(pub, sizeof pub, "%s/%s/publico", p_webs(), dom);
	snprintf(key, sizeof key, "%s/_panel/certificado/clave.pem", p_webs());
	snprintf(full, sizeof full, "%s/_panel/certificado/fullchain.pem", p_webs());
	carpeta_servicio("acme", UID_WEB);
	argv[k++] = prog("BUSYBOX"); argv[k++] = "sh"; argv[k++] = "/acme.sh"; argv[k++] = "--home"; argv[k++] = "/casa/.servicios/acme";
	argv[k++] = "--issue"; argv[k++] = "-d"; argv[k++] = dom; argv[k++] = "-w"; argv[k++] = pub; argv[k++] = "--keylength"; argv[k++] = "ec-256";
	argv[k++] = "--server"; argv[k++] = "letsencrypt"; argv[k++] = 0;
	argv[k++] = prog("BUSYBOX"); argv[k++] = "sh"; argv[k++] = "/acme.sh"; argv[k++] = "--home"; argv[k++] = "/casa/.servicios/acme";
	argv[k++] = "--install-cert"; argv[k++] = "-d"; argv[k++] = dom; argv[k++] = "--ecc"; argv[k++] = "--key-file"; argv[k++] = key;
	argv[k++] = "--fullchain-file"; argv[k++] = full; argv[k++] = 0; argv[k++] = 0;
	n = tarea_lanza("El certificado del panel (Let's Encrypt)", argv, UID_WEB, "/casa/.servicios/acme", panel_dom_acaba, dom);
	if (n < 0) {
		r_mal(r, "No se puede lanzar: hay demasiadas tareas.");
		return;
	}
	auditoria(p, "pide el certificado de %s para el panel (tarea %d)", dom, n);
	jb_kn(&r->j, "tarea", n);
	r_bien(r, "Pidiendo el certificado de %s (tarea %d). Hace falta que %s apunte a este servidor y que el puerto 80 esté abierto. Luego: https://%s:%d/", dom, n, dom, dom, panel_puerto_publico());
}
