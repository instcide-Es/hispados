/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/ayu_webs.c - el Panel Hispa, el AYUDANTE:
 * Webs (nginx: una carpeta y un «server» por web, PHP sí o no, redirección,
 * SSL con acme.sh), Archivos (dentro de las webs) y nginx delante del panel.
 *
 * Todo lo que toca las carpetas de las webs se hace en un proceso hijo que
 * baja antes a «web» (uid 130, el de nginx y PHP-FPM): así, un enlace o lo
 * que haya dejado allí una web comprometida no da más de lo que «web» ya
 * puede (el núcleo lo impide), y nada de lo de uid 0 pasa por esas rutas.
 *
 * (07/12/2026, lo abierto del P1) Lo que lee nginx de cada web, FUERA del
 * alcance de PHP: antes, webs/DOMINIO/sitio.conf (del uid de las webs: una web
 * comprometida podía cambiar el nginx de todas). Ahora:
 *   /casa/.hispa/panel/webs/DOMINIO.txt   sus ajustes (php, www, https,
 *                                         redir): solo uid 0; lo que vale
 *   /casa/.conf/nginx-webs/DOMINIO.conf   su «server»: lo escribe el ayudante
 *                                         (uid 0); nginx (uid 130) solo lo lee
 *   /casa/.hispa/panel/nginx-webs.hash    el BLAKE2b de cada .conf
 * Antes de cada recarga del nginx de las webs se comparan (sitios_mira): si
 * uno no es el que escribió el ayudante, sobra o falta, se rehacen todos
 * desde los ajustes. webs/DOMINIO/panel.txt sigue (una copia, para las copias
 * de la web), pero ya no manda. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "ayudante.h"
#include "monocypher.h"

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

/* ---- los ajustes de cada web (uid 0) y su «server» (/casa/.conf/nginx-webs) ---- */
static void lee_ajustes_txt(char *t, struct web *w)
{
	char *l, *q;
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
}

static void ruta_ajustes(const char *dom, char *d, size_t cabe)
{
	snprintf(d, cabe, "%s/webs/%s.txt", p_dir_panel(), dom);
}

static const char *dir_sitios(void)
{
	static char r[400];
	snprintf(r, sizeof r, "%s/nginx-webs", p_conf());
	return r;
}

/* (uid 0) los ajustes guardados: 0 si los hay (php/www/https/redir a w) */
static int ajustes_lee(const char *dom, struct web *w)
{
	char r[600], *t;
	ruta_ajustes(dom, r, sizeof r);
	t = lee_archivo(r, 8192, 0);
	if (!t)
		return -1;
	w->php = w->www = w->https = 0;
	w->redir[0] = 0;
	lee_ajustes_txt(t, w);
	free(t);
	return 0;
}

static int ajustes_pon(const struct web *w)
{
	char r[600], t[600];
	int n;
	snprintf(r, sizeof r, "%s/webs", p_dir_panel());
	mkdir(r, 0700);
	ruta_ajustes(w->dom, r, sizeof r);
	n = snprintf(t, sizeof t, "# la web %s en el Panel Hispa (lo escribe el ayudante; lo que vale)\nphp=%s\nwww=%s\nhttps=%s\nredir=%s\n", w->dom,
		     w->php ? "si" : "no", w->www ? "si" : "no", w->https ? "si" : "no", w->redir);
	return escribe_archivo(r, t, n, 0600);
}

static void sitio_ruta(const char *dom, char *d, size_t cabe)
{
	snprintf(d, cabe, "%s/%s.conf", dir_sitios(), dom);
}

/* el «server» de la web: solo con lo ya mirado (dominio_valido, redir_valida) */
static void sitio_texto(const struct web *w, jb *j)
{
	const char *W = p_webs(), *D = w->dom;
	jb_fmt(j, "# %s: lo escribe el ayudante del Panel Hispa (uid 0). No se cambia a mano:\n# si su BLAKE2b no es el apuntado, se rehace. docs/64/PANEL.md §2.8\n", D);
	jb_txt(j, "server {\n    listen 80;\n    listen [::]:80;\n");
	if (w->cert)
		jb_txt(j, "    listen 443 ssl;\n    listen [::]:443 ssl;\n    http2 on;\n");
	jb_fmt(j, "    server_name %s", D);
	if (w->www)
		jb_fmt(j, " www.%s", D);
	jb_txt(j, ";\n");
	if (w->cert)
		jb_fmt(j, "    ssl_certificate     %s/%s/certificado/fullchain.pem;\n    ssl_certificate_key %s/%s/certificado/clave.pem;\n", W, D, W, D);
	jb_fmt(j, "    root %s/%s/publico;\n    index index.html index.htm%s;\n", W, D, w->php ? " index.php" : "");
	/* (el reto que no está aquí, al nginx del panel: el de panel.DOMINIO) */
	jb_fmt(j, "    location ^~ /.well-known/acme-challenge/ {\n        default_type text/plain;\n        try_files $uri @hispa_reto_panel;\n    }\n"
		   "    location @hispa_reto_panel {\n        proxy_pass http://127.0.0.1:%d;\n    }\n", PANEL_PUERTO_RETO);
	jb_txt(j, "    location ~ /\\.(?!well-known/) {\n        return 404;\n    }\n");
	if (w->redir[0])
		jb_fmt(j, "    location / {\n        return 301 %s;\n    }\n", w->redir);
	else if (w->https && w->cert)
		jb_txt(j, "    if ($scheme = http) {\n        return 301 https://$host$request_uri;\n    }\n");
	if (w->php)
		jb_txt(j, "    location ~ [^/]\\.php(/|$) {\n        fastcgi_split_path_info ^(.+?\\.php)(/.*)$;\n        try_files $fastcgi_script_name =404;\n"
			   "        fastcgi_pass 127.0.0.1:9000;\n        fastcgi_index index.php;\n        fastcgi_param SCRIPT_FILENAME $document_root$fastcgi_script_name;\n"
			   "        fastcgi_param PATH_INFO $fastcgi_path_info;\n        include /fastcgi_params;\n    }\n");
	else
		jb_txt(j, "    # sin PHP: el código de un .php no se enseña\n    location ~ \\.php(/|$) {\n        return 403;\n    }\n");
	jb_txt(j, "}\n");
}

static void hex32(const uint8_t h[32], char *d);
static int nombre_de(const char *n, const char *ext, char *dom, size_t cabe);

/* (uid 0) apunta el BLAKE2b de cada .conf de la carpeta de los sitios que
 * es de una web con ajustes (lo demás no se apunta: sitios_mira lo quita) */
static void sitios_hash_pon(void)
{
	DIR *d = opendir(dir_sitios());
	struct dirent *e;
	char r[700], h[65];
	jb j;
	jb_ini(&j);
	while (d && (e = readdir(d))) {
		size_t n = 0;
		char *x;
		uint8_t b[32];
		char dom[254];
		if (!nombre_de(e->d_name, ".conf", dom, sizeof dom))
			continue;
		ruta_ajustes(dom, r, sizeof r);
		if (access(r, F_OK) != 0)
			continue;
		snprintf(r, sizeof r, "%s/%s", dir_sitios(), e->d_name);
		x = lee_archivo(r, 1 << 16, &n);
		if (!x)
			continue;
		crypto_blake2b(b, 32, (const uint8_t *)x, n);
		free(x);
		hex32(b, h);
		jb_fmt(&j, "%s %s\n", e->d_name, h);
	}
	if (d)
		closedir(d);
	snprintf(r, sizeof r, "%s/nginx-webs.hash", p_dir_panel());
	if (j.mal || escribe_archivo(r, j.d ? j.d : "", j.n, 0600) < 0)
		p_apunta("no se puede escribir %s: %s", r, strerror(errno));
	jb_lib(&j);
}

/* (uid 0) escribe el «server» de la web en /casa/.conf/nginx-webs (sin apuntar el hash) */
static int sitio_escribe(const struct web *w, char *err, size_t cabe)
{
	char r[600];
	jb j;
	int x;
	mkdir(p_conf(), 0755);
	chmod(p_conf(), 0755);
	mkdir(dir_sitios(), 0755);
	chmod(dir_sitios(), 0755);
	jb_ini(&j);
	sitio_texto(w, &j);
	sitio_ruta(w->dom, r, sizeof r);
	x = j.mal ? -1 : escribe_archivo(r, j.d, j.n, 0644);
	if (x == 0)
		chmod(r, 0644);	/* (el ayudante tiene umask 077: que lo lea nginx) */
	else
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

static int carga_web(const char *dom, struct web *w, char *err, size_t cabe);

/* (uid 0) la web, con sus ajustes: su «server», sus ajustes y el hash; 0 o -1 */
static int sitios_mira(void);

static int sitio_pon(const struct web *w, char *err, size_t cabe)
{
	/* (DeepSeek, 07/12) antes, que los demás sean los apuntados: si no, el
	 * hash de abajo los daría por buenos */
	sitios_mira();
	if (ajustes_pon(w) < 0) {
		snprintf(err, cabe, "no se pueden guardar los ajustes de %s: %s", w->dom, strerror(errno));
		return -1;
	}
	if (sitio_escribe(w, err, cabe) < 0)
		return -1;
	sitios_hash_pon();
	return 0;
}

/* (uid 0) sin la web: fuera su «server» y sus ajustes */
static void sitio_quita(const char *dom)
{
	char r[600];
	sitios_mira();
	sitio_ruta(dom, r, sizeof r);
	unlink(r);
	ruta_ajustes(dom, r, sizeof r);
	unlink(r);
	sitios_hash_pon();
}

/* ¿es «n» un nombre de los de la carpeta de ajustes o de sitios? (DOMINIO.ext) */
static int nombre_de(const char *n, const char *ext, char *dom, size_t cabe)
{
	size_t l = strlen(n), le = strlen(ext);
	if (l <= le || strcmp(n + l - le, ext) || l - le >= cabe)
		return 0;
	memcpy(dom, n, l - le);
	dom[l - le] = 0;
	return dominio_valido(dom) && strncmp(dom, "www.", 4) != 0;
}

/* (uid 0) antes de cada recarga del nginx de las webs: ¿son los .conf de
 * /casa/.conf/nginx-webs los que escribió el ayudante (su BLAKE2b, el
 * apuntado), uno por cada web con ajustes, y nada más? Si no, se rehacen
 * todos desde los ajustes (lo que sobra, fuera) y se apunta en el registro.
 * (Allí solo escribe uid 0; esto es por si algo se cuela igual, como con la
 * configuración del nginx del panel.) */
static int sitios_mira(void)
{
	char r[700], h[65], dom[254], *apuntado, *x, err[300];
	DIR *d;
	struct dirent *e;
	int mal = 0, n_conf = 0, n_aj = 0;
	snprintf(r, sizeof r, "%s/nginx-webs.hash", p_dir_panel());
	apuntado = lee_archivo(r, 1 << 20, 0);
	d = opendir(dir_sitios());
	while (d && (e = readdir(d))) {
		size_t n = 0;
		uint8_t b[32];
		char l[400];
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		snprintf(r, sizeof r, "%s/%s", dir_sitios(), e->d_name);
		x = nombre_de(e->d_name, ".conf", dom, sizeof dom) ? lee_archivo(r, 1 << 16, &n) : 0;
		if (!x) {
			p_apunta("%s: no es de una web (o no se lee): fuera", r);
			unlink(r);
			mal = 1;
			continue;
		}
		crypto_blake2b(b, 32, (const uint8_t *)x, n);
		free(x);
		hex32(b, h);
		snprintf(l, sizeof l, "%s %s\n", e->d_name, h);
		/* (al principio del archivo o de una línea) */
		if (!apuntado || !(strncmp(apuntado, l, strlen(l)) == 0 || (strstr(apuntado, l) && strstr(apuntado, l)[-1] == '\n'))) {
			p_apunta("%s: no es el que escribió el ayudante (su BLAKE2b no es el apuntado): se rehacen", r);
			mal = 1;
		}
		ruta_ajustes(dom, r, sizeof r);
		if (access(r, F_OK) != 0) {
			p_apunta("%s/%s: sin ajustes de esa web: fuera", dir_sitios(), e->d_name);
			snprintf(r, sizeof r, "%s/%s", dir_sitios(), e->d_name);
			unlink(r);
			mal = 1;
			continue;
		}
		n_conf++;
	}
	if (d)
		closedir(d);
	free(apuntado);
	snprintf(r, sizeof r, "%s/webs", p_dir_panel());
	d = opendir(r);
	while (d && (e = readdir(d)))
		if (nombre_de(e->d_name, ".txt", dom, sizeof dom))
			n_aj++;
	if (n_aj != n_conf)
		mal = 1;
	if (!mal) {
		if (d)
			closedir(d);
		return 0;
	}
	/* rehacer: cada web con ajustes, su «server» (con lo de ahora de su certificado) */
	if (d)
		rewinddir(d);
	while (d && (e = readdir(d))) {
		struct web w;
		if (!nombre_de(e->d_name, ".txt", dom, sizeof dom))
			continue;
		if (carga_web(dom, &w, err, sizeof err) < 0) {
			/* (la carpeta de la web ya no está: sin «server») */
			sitio_ruta(dom, r, sizeof r);
			unlink(r);
			continue;
		}
		if (sitio_escribe(&w, err, sizeof err) < 0)
			p_apunta("%s", err);
	}
	if (d)
		closedir(d);
	sitios_hash_pon();
	return 1;
}

/* nginx -t (como web) y, si vale, recargar nginx; si no, lo de antes. Antes,
 * que los «server» de las webs sean los que escribió el ayudante */
static int nginx_comprueba(char *msg, size_t cabe)
{
	const char *argv[8];
	char s[4000];
	int c;
	sitios_mira();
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

static int dominio_web(const char *d)
{
	return dominio_valido(d) && strncmp(d, "www.", 4) != 0;
}

/* ---- la lista ---- */
/* (como «web») las webs que hay, cada una como su struct web (lo de su
 * panel.txt y si tiene certificado); los ajustes buenos los pone el padre */
static int h_lista(void *a, jb *s, char *err, size_t cabe)
{
	DIR *d = opendir(p_webs());
	struct dirent *e;
	int n = 0;
	(void)a;
	(void)err;
	(void)cabe;
	while (d && (e = readdir(d)) && n < 2000) {
		struct web w;
		if (e->d_name[0] == '.' || e->d_name[0] == '_' || !dominio_valido(e->d_name))
			continue;
		lee_web(e->d_name, &w);
		jb_pon(s, (const char *)&w, sizeof w);
		n++;
	}
	if (d)
		closedir(d);
	return 0;
}

void a_webs(pet *p, resp *r)
{
	jb s;
	char err[300];
	size_t i;
	(void)p;
	jb_ini(&s);
	en_hijo(UID_WEB, h_lista, 0, &s, err, sizeof err);
	jb_clave(&r->j, "webs");
	jb_abre(&r->j, '[');
	for (i = 0; s.d && i + sizeof(struct web) <= s.n; i += sizeof(struct web)) {
		struct web w;
		memcpy(&w, s.d + i, sizeof w);
		w.dom[sizeof w.dom - 1] = 0;
		w.redir[sizeof w.redir - 1] = 0;
		if (!dominio_valido(w.dom))
			continue;
		if (!redir_valida(w.redir))
			w.redir[0] = 0;
		/* (lo que vale: los ajustes del ayudante; una carpeta sin ellos no es
		 * una web del Panel: la puede haber hecho PHP) */
		if (ajustes_lee(w.dom, &w) < 0)
			continue;
		jb_abre(&r->j, '{');
		jb_kc(&r->j, "dominio", w.dom);
		jb_kn(&r->j, "php", w.php);
		jb_kn(&r->j, "www", w.www);
		jb_kn(&r->j, "https", w.https);
		jb_kc(&r->j, "redir", w.redir);
		jb_kn(&r->j, "cert", w.cert);
		jb_cierra(&r->j, '}');
	}
	jb_cierra(&r->j, ']');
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
	/* (panel.txt: una copia para las copias de la web; lo que vale, en los ajustes del ayudante) */
	escribe_panel_txt(w, err, cabe);
	return 0;
}

void a_web_crea(pet *p, resp *r)
{
	struct web w;
	char err[600], m[4300];
	jb s;
	int c, sin_php = 0;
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
	/* (07/12/2026) su open_basedir ANTES de que nginx la sirva; si no se
	 * puede (o php-fpm no se reinicia), falla cerrado: la web, sin PHP */
	if (php_webs_ini() < 0 && w.php) {
		w.php = 0;
		sin_php = 1;
	}
	if (sitio_pon(&w, err, sizeof err) < 0) {
		r_mal(r, "%s (la carpeta está creada; el «server», no)", err);
		return;
	}
	c = nginx_comprueba(m, sizeof m);
	if (c < 0) {
		r_mal(r, "%s (la carpeta está creada; el «server», no)", m);
		sitio_quita(w.dom);
		return;
	}
	auditoria(p, "web: crea %s (php=%d www=%d)", w.dom, w.php, w.www);
	if (sin_php) {
		r_mal(r, "Web «%s» creada, pero SIN PHP: PHP-FPM no ha cogido su open_basedir (mira el registro del panel); cuando esté arreglado, actívale PHP. %s", w.dom, m);
		return;
	}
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
	/* (panel.txt: una copia para las copias de la web; lo que vale, en los ajustes del ayudante) */
	escribe_panel_txt(w, err, cabe);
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
		/* lo que vale: los ajustes del ayudante (uid 0). Sin ellos (una web
		 * de antes), los de su panel.txt, ya mirados, y se guardan */
		if (ajustes_lee(dom, w) < 0) {
			/* (DeepSeek, 07/12) una carpeta que crea PHP no se da de alta
			 * sola: las webs de antes se pasaron una vez, al arrancar */
			snprintf(err, cabe, "«%s» no es una web del Panel (sin sus ajustes)", dom);
			c = -1;
		}
	} else if (c == 0)
		c = -1;
	jb_lib(&s);
	return c;
}

void a_web_cambia(pet *p, resp *r)
{
	struct web w, ant;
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
	ant = w;
	if ((x = arg(p, "php"))[0])
		w.php = !strcmp(x, "si");
	if ((x = arg(p, "www"))[0])
		w.www = !strcmp(x, "si");
	if ((x = arg(p, "https"))[0])
		w.https = !strcmp(x, "si");
	if (msg_arg(p->m, PANEL_CAMPOS_FIJOS, "redir", 0)) {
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
	if (c < 0 || sitio_pon(&w, err, sizeof err) < 0) {
		r_mal(r, "No se puede cambiar: %s", err);
		return;
	}
	c = nginx_comprueba(m, sizeof m);
	if (c < 0) {
		sitio_pon(&ant, err, sizeof err);
		jb_ini(&s);
		en_hijo(UID_WEB, h_cambia, &ant, &s, err, sizeof err);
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
	/* (su «server», fuera: lo quita el ayudante, sitio_quita) */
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
	sitio_quita(dom);
	nginx_comprueba(m, sizeof m);
	php_webs_ini();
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
	{
		struct web ant = w;
		w.https = 1;
		jb_ini(&s);
		en_hijo(UID_WEB, h_cambia, &w, &s, err, sizeof err);
		jb_lib(&s);
		sitio_pon(&w, err, sizeof err);
		if (nginx_comprueba(m, sizeof m) < 0) {
			sitio_pon(&ant, err, sizeof err);
			jb_ini(&s);
			en_hijo(UID_WEB, h_cambia, &ant, &s, err, sizeof err);
			jb_lib(&s);
		}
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
	/* ([auditoría B3] sin mirar las mayúsculas: la casa es FAT) */
	if (!strncasecmp(rel, "_panel", 6) && (rel[6] == 0 || rel[6] == '/'))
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
		if (!strcmp(o->ruta, p_webs()) && !strcasecmp(e->d_name, "_panel"))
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

/* (28/12/2026, visto en el cx23) el nginx del panel corta las dos subidas en
 * PANEL_MAX_SUBIDA + 1024 octetos (lo que PANELD lee), escrito tal cual en su
 * configuración: si no casan, entre los dos topes PANELD corta y nginx da 502 */
_Static_assert(PANEL_MAX_SUBIDA + 1024 == 33555456, "client_max_body_size del nginx del panel");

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

/* ---- [auditoría A1] el nginx del panel: otro nginx, como «panel» (uid 150) ----
 * Antes, el «server» del panel, su certificado y su clave iban en
 * webs/_panel/, del uid «web» (130), el mismo que PHP-FPM y dentro de su
 * open_basedir: cualquier web PHP comprometida leía la clave TLS y la marca de
 * nginx, y podía reescribir el «server» del panel (y, con la galleta de quien
 * entrara, llegar a root). Con los permisos no se arregla: el núcleo decide el
 * dueño por la ruta (docs/64/SERVIDOR.md §10.1): una carpeta es de un solo uid
 * y los demás ni la ven; nginx y PHP tienen que compartir las webs (los dos
 * leen, PHP escribe), así que tienen que ser el mismo uid. Lo que se separa es
 * el panel:
 *   /casa/.conf/nginx-panel/nginx.conf   su configuración (y openssl.cnf): la
 *                                       escribe root, la leen todos (no lleva
 *                                       secretos), no la cambia nadie más; el
 *                                       ayudante la compara con la suya antes
 *                                       de cada recarga
 *   /casa/.servicios/nginx-panel/        su carpeta (del uid 150: ni el nginx
 *                                       de las webs ni PHP la ven): clave.pem,
 *                                       fullchain.pem, acme/ (acme.sh del
 *                                       panel), reto/ (HTTP-01), tmp/, nginx.pid
 *   /casa/.hispa/servicios/nginx-panel.servicio   «usuario=panel»
 * El nginx del panel pasa a PANELD por /casa/.servicios/panel/nginx.sock (el
 * uid del otro lado, con SO_PEERCRED). Para el certificado de panel.DOMINIO
 * (HTTP-01), el nginx de las webs, en el 80, pasa lo de
 * /.well-known/acme-challenge/ que no tiene al 127.0.0.1:8089 del nginx del
 * panel, que solo sirve eso, de su carpeta reto/. */

const char *panel_cert(void)
{
	static char r[400];
	if (!r[0])
		snprintf(r, sizeof r, "%s/fullchain.pem", p_nginx_panel());
	return r;
}

const char *panel_clave(void)
{
	static char r[400];
	if (!r[0])
		snprintf(r, sizeof r, "%s/clave.pem", p_nginx_panel());
	return r;
}

static const char *panel_conf(void)
{
	static char r[400];
	if (!r[0])
		snprintf(r, sizeof r, "%s/nginx-panel/nginx.conf", p_conf());
	return r;
}

/* una carpeta de dentro de la del nginx del panel (de su uid) */
static void sub_panel(const char *nombre, char *d, size_t cabe)
{
	snprintf(d, cabe, "%s/%s", p_nginx_panel(), nombre);
	if (mkdir(d, 0700) == 0 && !p_prueba() && geteuid() == 0)
		(void)!chown(d, PANEL_UID, PANEL_UID);	/* (en Linux; en Hispa-64 lo dice la ruta) */
}

/* la configuración del nginx del panel, entera (solo con números y rutas fijas) */
static void panel_conf_texto(jb *j, int puerto)
{
	const char *P = p_nginx_panel();
	jb_fmt(j, "# El nginx del Panel Hispa (uid «panel»). Lo escribe el ayudante del panel\n"
		  "# (uid 0) y lo rehace si no es el suyo antes de cada recarga: no cambiar a mano.\n"
		  "# docs/64/PANEL.md §2.7\n"
		  "daemon off;\nmaster_process on;\nworker_processes 1;\npid nginx.pid;\nerror_log stderr notice;\n\n"
		  "events {\n    use poll;\n    worker_connections 256;\n}\n\n"
		  "http {\n"
		  "    types {\n        text/html html;\n        text/css css;\n        text/javascript js;\n        image/svg+xml svg;\n"
		  "        application/json json;\n        text/plain txt;\n    }\n"
		  "    default_type application/octet-stream;\n    charset utf-8;\n    server_tokens off;\n"
		  "    access_log registros/acceso.log;\n"
		  "    client_body_temp_path tmp/cuerpos;\n    proxy_temp_path tmp/proxy;\n    fastcgi_temp_path tmp/fastcgi;\n"
		  "    ssl_protocols TLSv1.2 TLSv1.3;\n    ssl_ecdh_curve X25519MLKEM768:X25519:prime256v1;\n"
		  "    ssl_ciphers ECDHE-ECDSA-AES128-GCM-SHA256:ECDHE-RSA-AES128-GCM-SHA256:ECDHE-ECDSA-AES256-GCM-SHA384:ECDHE-RSA-AES256-GCM-SHA384:ECDHE-ECDSA-CHACHA20-POLY1305:ECDHE-RSA-CHACHA20-POLY1305;\n"
		  "    ssl_prefer_server_ciphers off;\n    ssl_session_cache shared:PANEL:1m;\n    ssl_session_timeout 1h;\n    ssl_session_tickets off;\n\n"
		  "    # (VPS, 27/12/2026) a la vista de Internet: plazos cortos (nadie retiene\n"
		  "    # conexiones a medias; el saludo de TLS va con client_header_timeout: este\n"
		  "    # nginx no sabe ssl_handshake_timeout), conexiones y peticiones por IP con\n"
		  "    # tope, y el cuerpo, 64 KB (lo mismo que PANELD) salvo las dos subidas.\n"
		  "    # (Las zonas de memoria compartida, la caché de sesiones de TLS y las de\n"
		  "    # limit_conn y limit_req, otra vez: K-1 arreglado en el núcleo, SERVIDOR.md §20.11)\n"
		  "    client_header_timeout 10s;\n    client_body_timeout 20s;\n"
		  "    send_timeout 30s;\n    keepalive_timeout 30s;\n    keepalive_requests 200;\n    reset_timedout_connection on;\n"
		  "    client_header_buffer_size 1k;\n    large_client_header_buffers 4 8k;\n"
		  "    limit_conn_zone $binary_remote_addr zone=hispa_panel_con:1m;\n"
		  "    limit_req_zone $binary_remote_addr zone=hispa_panel_api:1m rate=10r/s;\n"
		  "    limit_req_zone $binary_remote_addr zone=hispa_panel_entra:1m rate=12r/m;\n"
		  "    limit_conn_status 429;\n    limit_req_status 429;\n    limit_conn_log_level warn;\n    limit_req_log_level warn;\n\n"
		  "    map $http_upgrade $hispa_panel_upgrade {\n        default upgrade;\n        ''      close;\n    }\n\n");
	/* (mTLS, 28/12/2026) quién entra con certificado de cliente (y, en
	 * «fuera», desde dónde no hace falta): ayu_cliente.c */
	cliente_conf_http(j);
	jb_fmt(j, "    # el panel: TLS aquí, y a PANELD por su socket de Unix (la IP, en X-Real-IP)\n"
		  "    server {\n        listen %d ssl;\n        listen [::]:%d ssl;\n        http2 on;\n        server_name _;\n"
		  "        ssl_certificate     %s/fullchain.pem;\n        ssl_certificate_key %s/clave.pem;\n",
		  puerto, puerto, P, P);
	cliente_conf_server(j);
	jb_fmt(j, "        client_max_body_size 64k;\n        add_header Strict-Transport-Security \"max-age=31536000\" always;\n"
		  "        limit_conn hispa_panel_con 20;\n        limit_req zone=hispa_panel_api burst=40 nodelay;\n"
		  "        proxy_http_version 1.1;\n        proxy_set_header Host $http_host;\n        proxy_set_header X-Real-IP $remote_addr;\n"
		  "        proxy_set_header Upgrade $http_upgrade;\n        proxy_set_header Connection $hispa_panel_upgrade;\n"
		  "        # (mTLS) el certificado de cliente, lo dice nginx: el que mande el cliente no pasa nunca\n"
		  "        # (con un proxy_set_header, nginx no pasa la cabecera del mismo nombre que trae la petición;\n"
		  "        # vacía, no la manda). Cada location con proxy_set_header propios la lleva también\n"
		  "        proxy_set_header X-Hispa-Cliente $hispa_cliente;\n"
		  "        proxy_read_timeout 300s;\n        proxy_request_buffering on;\n"
		  "        location / {\n            proxy_pass http://unix:%s:;\n        }\n"
		  "        # entrar (contraseña, 2FA, alta): pocas por minuto y por IP (los vetos, en el ayudante)\n"
		  "        location ~ ^/api/(entra|entra-2fa|alta-2fa)$ {\n            limit_req zone=hispa_panel_entra burst=6 nodelay;\n"
		  "            proxy_pass http://unix:%s:;\n        }\n"
		  "        # las dos subidas (con sesión, CSRF y, la de importar, el 2FA reciente: lo mira el ayudante).\n"
		  "        # (PV-5) Antes de leer el cuerpo, auth_request se lo pregunta a PANELD (puede-subir, sin\n"
		  "        # cuerpo): sin sesión o sin CSRF, 401/403 y no se leen los 32 MB. (Las internas, con el mismo\n"
		  "        # client_max_body_size: nginx lo mira también en la subpetición.) El tope, el de PANELD\n"
		  "        # (32 MB y 1 KB, PANEL_MAX_SUBIDA + 1024): más, 413 de aquí, sin pasárselo (antes, 33m: entre\n"
		  "        # los dos, PANELD cortaba y nginx daba 502)\n"
		  "        location = /api/archivo-sube {\n            auth_request /_hispa/puede-archivo-sube;\n"
		  "            client_max_body_size 33555456;\n            client_body_timeout 60s;\n"
		  "            error_page 401 = @hispa_sube_401;\n            error_page 403 = @hispa_sube_403;\n            error_page 413 = @hispa_sube_413;\n"
		  "            proxy_pass http://unix:%s:;\n        }\n"
		  "        location = /api/importa {\n            auth_request /_hispa/puede-importa;\n"
		  "            client_max_body_size 33555456;\n            client_body_timeout 60s;\n"
		  "            error_page 401 = @hispa_sube_401;\n            error_page 403 = @hispa_sube_403;\n            error_page 413 = @hispa_sube_413;\n"
		  "            proxy_pass http://unix:%s:;\n        }\n"
		  "        location = /_hispa/puede-archivo-sube {\n            internal;\n"
		  "            client_max_body_size 33555456;\n            proxy_method POST;\n            proxy_pass_request_body off;\n"
		  "            proxy_set_header Content-Length 0;\n            proxy_set_header Host $http_host;\n"
		  "            proxy_set_header X-Real-IP $remote_addr;\n            proxy_set_header Connection \"\";\n"
		  "            proxy_set_header X-Hispa-Cliente $hispa_cliente;\n"
		  "            proxy_pass http://unix:%s:/api/puede-subir?para=archivo-sube;\n        }\n"
		  "        location = /_hispa/puede-importa {\n            internal;\n"
		  "            client_max_body_size 33555456;\n            proxy_method POST;\n            proxy_pass_request_body off;\n"
		  "            proxy_set_header Content-Length 0;\n            proxy_set_header Host $http_host;\n"
		  "            proxy_set_header X-Real-IP $remote_addr;\n            proxy_set_header Connection \"\";\n"
		  "            proxy_set_header X-Hispa-Cliente $hispa_cliente;\n"
		  "            proxy_pass http://unix:%s:/api/puede-subir?para=importa;\n        }\n"
		  "        location @hispa_sube_401 {\n            default_type \"application/json; charset=utf-8\";\n"
		  "            add_header Strict-Transport-Security \"max-age=31536000\" always;\n"
		  "            add_header X-Content-Type-Options nosniff always;\n"
		  "            return 401 '{\"estado\":\"entra\",\"texto\":\"Tienes que entrar (o la sesión ha caducado).\",\"datos\":{}}';\n        }\n"
		  "        location @hispa_sube_413 {\n            default_type \"application/json; charset=utf-8\";\n"
		  "            add_header Strict-Transport-Security \"max-age=31536000\" always;\n"
		  "            add_header X-Content-Type-Options nosniff always;\n"
		  "            return 413 '{\"estado\":\"mal\",\"texto\":\"Demasiado grande (32 MB como mucho).\",\"datos\":{}}';\n        }\n"
		  "        location @hispa_sube_403 {\n            default_type \"application/json; charset=utf-8\";\n"
		  "            add_header Strict-Transport-Security \"max-age=31536000\" always;\n"
		  "            add_header X-Content-Type-Options nosniff always;\n"
		  "            return 403 '{\"estado\":\"mal\",\"texto\":\"No se puede subir: falta la marca de esta sesión (CSRF) o la petición no viene de esta página. Vuelve a cargar la página.\",\"datos\":{}}';\n        }\n    }\n\n"
		  "    # el reto HTTP-01 de panel.DOMINIO (acme.sh del panel): solo eso, y solo\n"
		  "    # en 127.0.0.1 (lo pasa aquí el nginx de las webs, en el 80)\n"
		  "    server {\n        listen 127.0.0.1:%d;\n        server_name _;\n"
		  "        location ^~ /.well-known/acme-challenge/ {\n            root %s/reto;\n            default_type text/plain;\n"
		  "            try_files $uri =404;\n        }\n        location / {\n            return 404;\n        }\n    }\n}\n",
		  p_sock_nginx(), p_sock_nginx(), p_sock_nginx(), p_sock_nginx(), p_sock_nginx(), p_sock_nginx(), panel_puerto_reto(), P);
}

/* el puerto del reto de acme del panel (127.0.0.1): 8089; en las pruebas del
 * anfitrión, el que digan (para no chocar con otras pruebas en el mismo equipo) */
int panel_puerto_reto(void)
{
	const char *e = p_env("HISPA_PANEL_PUERTO_RETO");
	return e && atoi(e) > 1024 && atoi(e) < 65536 ? atoi(e) : PANEL_PUERTO_RETO;
}

static void hex32(const uint8_t h[32], char *d)
{
	int i;
	for (i = 0; i < 32; i++)
		sprintf(d + 2 * i, "%02x", h[i]);
}

/* escribe la configuración del nginx del panel (como root: /casa/.conf es de
 * root y la leen todos) y apunta su BLAKE2b; 0 o -1 */
static int panel_conf_pon(char *err, size_t cabe)
{
	char d[400], h[65];
	uint8_t x[32];
	jb j;
	int r;
	static const char C[] = "[req]\ndistinguished_name=dn\nprompt=no\n[dn]\nCN=Panel Hispa\n";
	mkdir(p_conf(), 0755);
	chmod(p_conf(), 0755);
	snprintf(d, sizeof d, "%s/nginx-panel", p_conf());
	mkdir(d, 0755);
	chmod(d, 0755);
	snprintf(d, sizeof d, "%s/nginx-panel/openssl.cnf", p_conf());
	escribe_archivo(d, C, sizeof C - 1, 0644);
	chmod(d, 0644);
	jb_ini(&j);
	panel_conf_texto(&j, panel_puerto_publico());
	r = j.mal ? -1 : escribe_archivo(panel_conf(), j.d, j.n, 0644);
	if (r == 0)
		chmod(panel_conf(), 0644);	/* (el ayudante tiene umask 077: que la lea el nginx del panel) */
	if (r < 0)
		snprintf(err, cabe, "no se puede escribir %s: %s", panel_conf(), strerror(errno));
	else {
		crypto_blake2b(x, 32, (const uint8_t *)j.d, j.n);
		hex32(x, h);
		snprintf(d, sizeof d, "%s/nginx-panel.hash", p_dir_panel());
		escribe_archivo(d, h, 64, 0600);
	}
	jb_lib(&j);
	return r;
}

/* antes de cada recarga: ¿es la configuración la que escribió el ayudante?
 * (su BLAKE2b, el apuntado en /casa/.hispa/panel, y el de la que haría
 * ahora). Si no, se rehace y se apunta en el registro. 0 bien, -1 no se puede */
static int panel_conf_mira(char *err, size_t cabe)
{
	char d[400], h[65], *apuntado;
	size_t n = 0;
	char *t = lee_archivo(panel_conf(), 1 << 16, &n);
	uint8_t x[32], y[32];
	jb j;
	int igual;
	jb_ini(&j);
	panel_conf_texto(&j, panel_puerto_publico());
	crypto_blake2b(y, 32, (const uint8_t *)j.d, j.n);
	jb_lib(&j);
	snprintf(d, sizeof d, "%s/nginx-panel.hash", p_dir_panel());
	apuntado = lee_archivo(d, 200, 0);
	if (t)
		crypto_blake2b(x, 32, (const uint8_t *)t, n);
	hex32(y, h);
	igual = t && !memcmp(x, y, 32) && apuntado && !strncmp(apuntado, h, 64);
	free(apuntado);
	if (igual) {
		free(t);
		return 0;
	}
	if (t)
		p_apunta("%s: no es la que escribió el ayudante (su BLAKE2b no es el apuntado): se rehace", panel_conf());
	free(t);
	return panel_conf_pon(err, cabe);
}

/* el .servicio del nginx del panel (en /casa/.hispa/servicios: el gestor lo lee) */
static int panel_servicio_pon(char *err, size_t cabe)
{
	char r[400], t[900];
	const char *dir = p_env("HISPA_PANEL_SERVICIOS");
	int n;
	if (dir && dir[0])
		snprintf(r, sizeof r, "%s/nginx-panel.servicio", dir);
	else
		snprintf(r, sizeof r, "%s/.hispa/servicios/nginx-panel.servicio", p_casa());
	n = snprintf(t, sizeof t,
		     "# nginx-panel.servicio - el nginx del Panel Hispa (lo escribe el ayudante del\n"
		     "# panel; docs/64/PANEL.md §2.7): TLS en el puerto del panel y a PANELD por su\n"
		     "# socket de Unix. Otro nginx que el de las webs, con el uid del panel: ni las\n"
		     "# webs ni PHP ven su carpeta (la clave) ni le cambian la configuración.\n"
		     "descripcion=El nginx del Panel Hispa (TLS en el %d; la clave, fuera de las webs)\n"
		     "orden=NGINX -p %s/ -c %s\n"
		     "usuario=panel\nreinicio=siempre\nespera=2\nespera_max=60\nparada=15\nlimite_archivos=512\n",
		     panel_puerto_publico(), p_nginx_panel(), panel_conf());
	if (escribe_archivo(r, t, n, 0644) < 0) {
		snprintf(err, cabe, "no se puede escribir %s: %s", r, strerror(errno));
		return -1;
	}
	return 0;
}

/* recargar el nginx del panel con lo suyo: mira la configuración, nginx -t y
 * -s reload (como «panel»); si no estaba en marcha, el gestor lo activa (y
 * arranca). 0 bien, 1 sin nginx, -1 mal (msg dice) */
static int solo_recarga;	/* (mTLS) panel_nginx_si_va: recargar si está en marcha; si no, nada */
static int panel_nginx_recarga(char *msg, size_t cabe)
{
	const char *argv[8];
	char s[4000], pre[420];
	int c;
	if (!hay_prog("NGINX")) {
		snprintf(msg, cabe, "nginx no está instalado en este equipo.");
		return 1;
	}
	if (panel_conf_mira(s, sizeof s) < 0) {
		snprintf(msg, cabe, "%s", s);
		return -1;
	}
	snprintf(pre, sizeof pre, "%s/", p_nginx_panel());
	argv[0] = prog("NGINX");
	argv[1] = "-t";
	argv[2] = "-p";
	argv[3] = pre;
	argv[4] = "-c";
	argv[5] = panel_conf();
	argv[6] = 0;
	c = ejecuta(argv, PANEL_UID, p_nginx_panel(), s, sizeof s, 30);
	if (c != 0) {
		snprintf(msg, cabe, "nginx no acepta la configuración del panel: %s", s);
		return -1;
	}
	argv[1] = "-s";
	argv[2] = "reload";
	argv[3] = "-p";
	argv[4] = pre;
	argv[5] = "-c";
	argv[6] = panel_conf();
	argv[7] = 0;
	if (ejecuta(argv, PANEL_UID, p_nginx_panel(), s, sizeof s, 30) == 0) {
		/* (que el gestor lo conozca: si el .servicio es nuevo, lo arranca y
		 * lo arrancará al encender; si ya lo conocía, nada) */
		gestor("lee", s, sizeof s);
		snprintf(msg, cabe, "el nginx del panel, recargado con lo nuevo (sin cortar las conexiones).");
		return 0;
	}
	if (solo_recarga) {
		snprintf(msg, cabe, "el nginx del panel no está en marcha: lo leerá al arrancar.");
		return 0;
	}
	/* (no estaba en marcha: que el gestor lo active, y así arranca también al encender) */
	if (gestor("lee", s, sizeof s) != 0 || gestor("activa nginx-panel", s, sizeof s) != 0) {
		snprintf(msg, cabe, "la configuración del panel está bien, pero el servicio nginx-panel no arranca: %s", s);
		return -1;
	}
	snprintf(msg, cabe, "el nginx del panel (el servicio nginx-panel), activado y en marcha.");
	return 0;
}

/* (mTLS) para ayu_cliente.c: la configuración al día y nginx recargado (o
 * activado, si no estaba); _si_va: solo si ya está en marcha (al arrancar el
 * ayudante, antes que el nginx del panel) */
int panel_nginx_al_dia(char *msg, size_t cabe)
{
	return panel_nginx_recarga(msg, cabe);
}

int panel_nginx_si_va(char *msg, size_t cabe)
{
	int x;
	solo_recarga = 1;
	x = panel_nginx_recarga(msg, cabe);
	solo_recarga = 0;
	return x;
}

/* (VPS, 27/12/2026) la huella del certificado del panel, también donde la lee
 * cualquiera (/casa/.conf/nginx-panel/huella.txt, de root, 644): no es secreta
 * y así «PANEL huella» la da a una cuenta por SSH sin ADMIN (ssh CUENTA@IP
 * PANEL huella), para compararla con la del navegador la primera vez. La
 * clave sigue solo en la carpeta del uid 150. */

void panel_huella_publica(void)
{
	char *t = lee_archivo(panel_cert(), 1 << 20, 0), h[100], d[400], l[200];
	int n;
	snprintf(d, sizeof d, "%s/nginx-panel/huella.txt", p_conf());
	if (!t || huella_pem(t, h, sizeof h) < 0) {
		free(t);
		return;
	}
	free(t);
	n = snprintf(l, sizeof l, "%s\n", h);
	if (escribe_archivo(d, l, n, 0644) == 0)
		chmod(d, 0644);
}

/* (PV-3) la huella de huella.txt, para «PANEL huella» sin ADMIN: solo si la
 * carpeta (/casa/.conf y su nginx-panel) y el archivo son del administrador
 * (de root; en las pruebas, del que la corre) y nadie más puede escribirlos, el
 * archivo es normal (ni enlace) y la línea es una huella entera: 32 pares
 * hexadecimales (en mayúsculas) separados por «:». 0 si vale; -1 si no */
static int de_fiar(const struct stat *st, uid_t dueno)
{
	return st->st_uid == dueno && !(st->st_mode & 022);
}

int panel_huella_lee(char *h, size_t cabe)
{
	char d[400], b[128];
	struct stat st;
	uid_t dueno = p_prueba() ? getuid() : 0;
	ssize_t n;
	int fd, i;
	if (cabe < 96)
		return -1;
	if (stat(p_conf(), &st) < 0 || !S_ISDIR(st.st_mode) || !de_fiar(&st, dueno))
		return -1;
	snprintf(d, sizeof d, "%s/nginx-panel", p_conf());
	if (lstat(d, &st) < 0 || !S_ISDIR(st.st_mode) || !de_fiar(&st, dueno))
		return -1;
	snprintf(d, sizeof d, "%s/nginx-panel/huella.txt", p_conf());
	fd = open(d, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
	if (fd < 0)
		return -1;
	if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode) || !de_fiar(&st, dueno) || st.st_size != 96) {
		close(fd);
		return -1;
	}
	n = read(fd, b, sizeof b);
	close(fd);
	if (n != 96 || b[95] != '\n')
		return -1;
	for (i = 0; i < 95; i++) {
		char c = b[i];
		if (i % 3 == 2 ? c != ':' : !((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F')))
			return -1;
	}
	memcpy(h, b, 95);
	h[95] = 0;
	return 0;
}

/* (VPS, 27/12/2026) al arrancar el ayudante: si ya hay nginx delante del panel
 * y su configuración no es la que escribiría ahora (p. ej. tras actualizar el
 * sistema, con los topes nuevos), se rehace y se recarga; si nginx no la
 * acepta, se dice en el registro. Y la huella, a la vista. */
void panel_conf_al_arrancar(void)
{
	struct stat st;
	char m[4300];
	size_t n = 0;
	char *t;
	uint8_t x[32], y[32];
	jb j;
	if (stat(panel_conf(), &st) < 0 || !hay_prog("NGINX"))
		return;
	panel_huella_publica();
	t = lee_archivo(panel_conf(), 1 << 16, &n);
	jb_ini(&j);
	panel_conf_texto(&j, panel_puerto_publico());
	crypto_blake2b(y, 32, (const uint8_t *)j.d, j.n);
	jb_lib(&j);
	if (t)
		crypto_blake2b(x, 32, (const uint8_t *)t, n);
	if (t && !memcmp(x, y, 32)) {
		free(t);
		return;
	}
	if (panel_nginx_recarga(m, sizeof m) < 0) {
		/* si nginx no acepta la nueva, la de antes (y su BLAKE2b): el panel
		 * sigue abriéndose como antes, y se dice */
		if (t) {
			char d[400], h[65];
			escribe_archivo(panel_conf(), t, n, 0644);
			chmod(panel_conf(), 0644);
			hex32(x, h);
			snprintf(d, sizeof d, "%s/nginx-panel.hash", p_dir_panel());
			escribe_archivo(d, h, 64, 0600);
		}
		p_apunta("al arrancar: la configuración nueva del nginx del panel no vale (%s): se queda la de antes", m);
	} else
		p_apunta("al arrancar: la configuración del nginx del panel, al día (los topes de conexiones, peticiones y plazos); %s", m);
	free(t);
}

/* ---- lo de antes: webs/_panel (del uid de PHP) ---- */
static int h_panel_viejo(void *a, jb *s, char *err, size_t cabe)
{
	char r[600], d[700], f[32];
	(void)a;
	(void)s;
	/* la clave de antes la ha podido leer PHP: se borra (hay otra, nueva) */
	snprintf(r, sizeof r, "%s/_panel/certificado/clave.pem", p_webs());
	if (unlink(r) < 0 && errno != ENOENT) {
		/* (07/12/2026) si no se puede quitar, no se mueve con ella a la papelera */
		snprintf(err, cabe, "no se puede quitar la clave de antes (%s): %s", r, strerror(errno));
		return -1;
	}
	snprintf(r, sizeof r, "%s/.papelera", p_webs());
	mkdir(r, 0700);
	fecha_hora(f, sizeof f);
	snprintf(r, sizeof r, "%s/_panel", p_webs());
	snprintf(d, sizeof d, "%s/.papelera/_panel-%s", p_webs(), f);
	if (rename(r, d) < 0) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	return 0;
}

/* ---- al arrancar: las webs de antes (con webs/DOMINIO/sitio.conf) ---- */
static int h_sitio_viejo(void *a, jb *s, char *err, size_t cabe)
{
	DIR *d = opendir(p_webs());
	struct dirent *e;
	int n = 0;
	(void)a;
	(void)err;
	(void)cabe;
	while (d && (e = readdir(d))) {
		char r[600];
		if (e->d_name[0] == '.' || !dominio_valido(e->d_name))
			continue;
		snprintf(r, sizeof r, "%s/%s/sitio.conf", p_webs(), e->d_name);
		if (unlink(r) == 0)
			n++;
		snprintf(r, sizeof r, "%s/%s/sitio.conf.antes", p_webs(), e->d_name);
		unlink(r);
	}
	if (d)
		closedir(d);
	jb_fmt(s, "%d", n);
	return 0;
}

/* los ajustes de cada web, fuera de ella (desde su panel.txt, si aún no los
 * hay); el sitio.conf de dentro de la web, fuera (nginx ya no lo lee); y
 * los «server» de /casa/.conf/nginx-webs, mirados (y nginx, recargado si se
 * ha cambiado algo) */
void webs_sitios_al_arrancar(void)
{
	jb s;
	char err[300], m[4300];
	size_t i;
	int cambios = 0;
	char marca[600];
	snprintf(marca, sizeof marca, "%s/webs/.pasadas", p_dir_panel());
	jb_ini(&s);
	/* (DeepSeek, 07/12) las webs de antes se pasan UNA vez (la primera vez
	 * que arranca este ayudante): después, una carpeta nueva en webs/ (la
	 * puede hacer PHP) no se da de alta sola */
	if (access(marca, F_OK) == 0)
		;
	else if (en_hijo(UID_WEB, h_lista, 0, &s, err, sizeof err) < 0) {
		jb_lib(&s);
		p_apunta("al arrancar: no se pueden mirar las webs: %s", err);
		return;
	}
	for (i = 0; s.d && i + sizeof(struct web) <= s.n; i += sizeof(struct web)) {
		struct web w;
		memcpy(&w, s.d + i, sizeof w);
		w.dom[sizeof w.dom - 1] = 0;
		w.redir[sizeof w.redir - 1] = 0;
		if (!dominio_valido(w.dom) || ajustes_lee(w.dom, &w) == 0)
			continue;
		if (!redir_valida(w.redir))
			w.redir[0] = 0;
		if (ajustes_pon(&w) == 0) {
			p_apunta("web %s: sus ajustes, guardados fuera de la web (desde su panel.txt); su «server», en %s", w.dom, dir_sitios());
			cambios++;
		}
	}
	jb_lib(&s);
	if (access(marca, F_OK) != 0) {
		char d[600];
		snprintf(d, sizeof d, "%s/webs", p_dir_panel());
		mkdir(d, 0700);
		escribe_archivo(marca, "", 0, 0600);
	}
	jb_ini(&s);
	if (en_hijo(UID_WEB, h_sitio_viejo, 0, &s, err, sizeof err) == 0 && s.d && s.n && s.n < 12) {
		char c[12];
		memcpy(c, s.d, s.n);
		c[s.n] = 0;
		if (atoi(c) > 0) {
			p_apunta("al arrancar: %d sitio.conf de dentro de las webs, quitados (nginx ya no los lee: ahora, %s)", atoi(c), dir_sitios());
			cambios++;
		}
	}
	jb_lib(&s);
	if (sitios_mira() || cambios) {
		nginx_comprueba(m, sizeof m);
		p_apunta("al arrancar: los «server» de las webs, rehechos; %s", m);
	}
}

/* al arrancar el ayudante: si hay webs/_panel (lo de antes), fuera (a la
 * papelera de las webs, sin la clave), el nginx de las webs sin él, y el
 * nginx del panel, pendiente de hacerse en su sitio (con un certificado nuevo:
 * la huella cambia) */
void panel_viejo_fuera(void)
{
	char r[600], err[300], m[4300];
	struct stat st;
	jb s;
	snprintf(r, sizeof r, "%s/_panel", p_webs());
	if (lstat(r, &st) < 0)
		return;
	jb_ini(&s);
	if (en_hijo(UID_WEB, h_panel_viejo, 0, &s, err, sizeof err) < 0) {
		jb_lib(&s);
		p_apunta("webs/_panel (lo de antes del nginx del panel): no se puede quitar: %s", err);
		return;
	}
	jb_lib(&s);
	nginx_comprueba(m, sizeof m);
	pendiente_pon("panel_nginx", "si");
	p_apunta("webs/_panel (el nginx del panel de antes, que podía leer y cambiar PHP): a la papelera de las webs, sin la clave; "
		 "el nginx del panel se rehace en %s con un certificado nuevo (la huella cambia: ADMIN PANEL huella). %s", p_nginx_panel(), m);
}

void a_panel_nginx(pet *p, resp *r)
{
	char err[600], m[4300], s[4000], cnf[600];
	struct stat st;
	int puerto = panel_puerto_publico();
	if (!hay_prog("NGINX")) {
		r_mal(r, "nginx no está instalado en este equipo (paquete «nginx»).");
		return;
	}
	/* (07/12/2026) primero su configuración: si no, el gestor lo arranca al
	 * leer el .servicio y la primera vez no la encuentra */
	if (panel_conf_mira(err, sizeof err) < 0) {
		r_mal(r, "No se puede: %s", err);
		return;
	}
	/* su .servicio y su carpeta (la crea el gestor al leerlo; si no, aquí) */
	if (panel_servicio_pon(err, sizeof err) < 0) {
		r_mal(r, "No se puede: %s", err);
		return;
	}
	/* (el gestor lo lee al final, en panel_nginx_recarga, con la configuración,
	 * las carpetas y el certificado ya hechos: así arranca a la primera) */
	if (carpeta_servicio("nginx-panel", PANEL_UID) < 0) {
		r_mal(r, "No se puede preparar %s: %s", p_nginx_panel(), strerror(errno));
		return;
	}
	sub_panel("reto", cnf, sizeof cnf);
	sub_panel("acme", cnf, sizeof cnf);
	sub_panel("registros", cnf, sizeof cnf);
	sub_panel("tmp", cnf, sizeof cnf);
	if (stat(panel_cert(), &st) < 0) {
		/* un certificado propio (el navegador avisa la primera vez) con la
		 * orden openssl del paquete acme, como «panel»: la clave nace en su
		 * carpeta y no pasa por ningún otro sitio */
		const char *argv[20];
		int k = 0;
		if (!hay_prog("OPENSSL")) {
			r_mal(r, "La configuración del nginx del panel está preparada, pero falta el certificado: hace falta la orden OPENSSL (paquete «acme»).");
			return;
		}
		static const char C[] = "[req]\ndistinguished_name=dn\nprompt=no\n[dn]\nCN=Panel Hispa\n";
		snprintf(cnf, sizeof cnf, "%s/nginx-panel/openssl.cnf", p_conf());
		escribe_archivo(cnf, C, sizeof C - 1, 0644);
		chmod(cnf, 0644);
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
		argv[k++] = panel_clave();
		argv[k++] = "-out";
		argv[k++] = panel_cert();
		argv[k++] = 0;
		if (ejecuta(argv, PANEL_UID, p_nginx_panel(), s, sizeof s, 60) != 0) {
			r_mal(r, "No se puede hacer el certificado: %s", s);
			return;
		}
	}
	if (panel_nginx_recarga(m, sizeof m) < 0) {
		r_mal(r, "%s", m);
		return;
	}
	asegura_puerto(0);
	panel_huella_publica();
	{
		char *t = lee_archivo(panel_cert(), 1 << 20, 0), h[100] = "?";
		if (t)
			huella_pem(t, h, sizeof h);
		free(t);
		jb_kc(&r->j, "huella", h);
		/* (y en la consola: el registro del ayudante; ADMIN PANEL huella la repite) */
		p_apunta("el certificado del panel: huella SHA-256 %s", h);
		auditoria(p, "nginx delante del panel, en el puerto %d", puerto);
		/* (28/12/2026) lo abierto, de lo que dice el cortafuegos del núcleo
		 * ahora mismo (no de los ajustes): en el cx23 salía «solo por
		 * Tailscale» y el paso siguiente lo abría a todos */
		{
			char de[8] = "", ab[160];
			int c = cf_abierto_desde(puerto, de, sizeof de);
			if (c > 0)
				snprintf(ab, sizeof ab, "ahora, según el cortafuegos: %s; se cambia con «PANEL desde»", desde_texto(de));
			else if (c == 0)
				snprintf(ab, sizeof ab, "ahora, según el cortafuegos: cerrado; se abre con «PANEL desde»");
			else
				snprintf(ab, sizeof ab, "no se puede leer el cortafuegos; lo guardado: %s", desde_texto(panel_desde()));
			r_bien(r, "El panel, detrás de su nginx con TLS en el puerto %d (%s). La huella del certificado: %s. Compárala con la que enseña el navegador y con «ADMIN PANEL huella» en la consola. %s",
			       puerto, ab, h, m);
		}
	}
}

/* un dominio para el panel: panel.DOMINIO con Let's Encrypt. acme.sh corre
 * como «panel», con su casa en la carpeta del nginx del panel (la clave no
 * sale de ahí); el reto HTTP-01, en reto/, lo sirve el nginx del panel en
 * 127.0.0.1:8089 y el de las webs se lo pasa desde el 80 (nginx.conf). El
 * certificado sustituye al propio. */
static void panel_dom_acaba(int codigo, const char *dom)
{
	char m[4300];
	if (codigo) {
		p_apunta("%s: el certificado no se ha podido pedir (código %d); sigue el propio", dom, codigo);
		return;
	}
	pendiente_pon("panel_dominio", 0);	/* [fase 3] (si lo dejó pendiente la primera entrada) */
	panel_nginx_recarga(m, sizeof m);
	panel_huella_publica();
	p_apunta("el panel, con el certificado de Let's Encrypt de %s; %s", dom, m);
}

void a_panel_dominio(pet *p, resp *r)
{
	const char *d = arg(p, "dominio");
	static char dom[260], reto[600], casa[600], key[600], full[600];
	const char *argv[40];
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
	if (carpeta_servicio("nginx-panel", PANEL_UID) < 0) {
		r_mal(r, "No se puede preparar %s: %s", p_nginx_panel(), strerror(errno));
		return;
	}
	sub_panel("reto", reto, sizeof reto);
	sub_panel("acme", casa, sizeof casa);
	copia(key, panel_clave(), sizeof key);
	copia(full, panel_cert(), sizeof full);
	argv[k++] = prog("BUSYBOX"); argv[k++] = "sh"; argv[k++] = "/acme.sh"; argv[k++] = "--home"; argv[k++] = casa;
	argv[k++] = "--issue"; argv[k++] = "-d"; argv[k++] = dom; argv[k++] = "-w"; argv[k++] = reto; argv[k++] = "--keylength"; argv[k++] = "ec-256";
	argv[k++] = "--server"; argv[k++] = "letsencrypt"; argv[k++] = 0;
	argv[k++] = prog("BUSYBOX"); argv[k++] = "sh"; argv[k++] = "/acme.sh"; argv[k++] = "--home"; argv[k++] = casa;
	argv[k++] = "--install-cert"; argv[k++] = "-d"; argv[k++] = dom; argv[k++] = "--ecc"; argv[k++] = "--key-file"; argv[k++] = key;
	argv[k++] = "--fullchain-file"; argv[k++] = full; argv[k++] = 0; argv[k++] = 0;
	n = tarea_lanza("El certificado del panel (Let's Encrypt)", argv, PANEL_UID, casa, panel_dom_acaba, dom);
	if (n < 0) {
		r_mal(r, "No se puede lanzar: hay demasiadas tareas.");
		return;
	}
	auditoria(p, "pide el certificado de %s para el panel (tarea %d)", dom, n);
	jb_kn(&r->j, "tarea", n);
	r_bien(r, "Pidiendo el certificado de %s (tarea %d). Hace falta que %s apunte a este servidor y que el puerto 80 esté abierto. Luego: https://%s:%d/", dom, n, dom, dom, panel_puerto_publico());
}

/* ---- [auditoría A1] el open_basedir de cada web: PHP-FPM lee
 * /casa/.conf/php/webs.ini (PHP_INI_SCAN_DIR en php-fpm.servicio; de root, lo
 * leen todos) con una sección [PATH=] por web: su open_basedir es su carpeta
 * (webs/DOMINIO/), y sus sesiones y temporales, dentro (webs/DOMINIO/.sesiones,
 * .tmp: nginx solo sirve publico/). Lo de php-fpm.conf (webs/ entero) queda
 * como el límite de fuera. Una web comprometida no ve las otras (ni sus
 * sesiones) desde PHP, ni puede cambiar este archivo. ---- */
static int h_webs_php(void *a, jb *s, char *err, size_t cabe)
{
	DIR *d = opendir(p_webs());
	struct dirent *e;
	int n = 0;
	(void)a;
	while (d && (e = readdir(d))) {
		char r[600];
		struct stat st;
		if (n >= 2000) {
			/* (07/12/2026) falla cerrado: con más, no se escribe un
			 * webs.ini al que le falten webs (las de más, sin su [PATH=]) */
			closedir(d);
			snprintf(err, cabe, "hay más de 2000 webs: el open_basedir de cada una no se rehace");
			return -1;
		}
		if (!dominio_valido(e->d_name))
			continue;
		snprintf(r, sizeof r, "%s/%s", p_webs(), e->d_name);
		if (lstat(r, &st) < 0 || !S_ISDIR(st.st_mode))
			continue;
		snprintf(r, sizeof r, "%s/%s/.sesiones", p_webs(), e->d_name);
		mkdir(r, 0700);
		snprintf(r, sizeof r, "%s/%s/.tmp", p_webs(), e->d_name);
		mkdir(r, 0700);
		jb_fmt(s, "%s\n", e->d_name);
		n++;
	}
	if (d)
		closedir(d);
	return 0;
}

int php_webs_ini(void)
{
	int bien = 0;
	char r[400], *l, *q;
	const char *W = p_webs();
	jb s, j;
	char err[300];
	jb_ini(&s);
	if (en_hijo(UID_WEB, h_webs_php, 0, &s, err, sizeof err) < 0) {
		jb_lib(&s);
		p_apunta("el open_basedir de las webs: no se pueden mirar las webs: %s", err);
		return -1;
	}
	jb_ini(&j);
	jb_txt(&j, "; El open_basedir de cada web (lo escribe el ayudante del Panel Hispa, uid 0,\n"
		   "; al cambiar las webs y al arrancar: no cambiar a mano). docs/64/PANEL.md\n");
	if (s.d)
		for (l = strtok_r(s.d, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
			if (!dominio_valido(l))
				continue;
			jb_fmt(&j, "\n[PATH=%s/%s]\nopen_basedir = \"%s/%s/:/autoridades.pem\"\n"
				   "session.save_path = \"%s/%s/.sesiones\"\nupload_tmp_dir = \"%s/%s/.tmp\"\nsys_temp_dir = \"%s/%s/.tmp\"\n",
			       W, l, W, l, W, l, W, l, W, l);
		}
	jb_lib(&s);
	mkdir(p_conf(), 0755);
	chmod(p_conf(), 0755);
	snprintf(r, sizeof r, "%s/php", p_conf());
	mkdir(r, 0755);
	chmod(r, 0755);
	snprintf(r, sizeof r, "%s/php/webs.ini", p_conf());
	{
		/* (si no ha cambiado, no se toca: PHP-FPM solo lo lee al arrancar) */
		char *antes = lee_archivo(r, 1 << 20, 0);
		int igual = antes && !j.mal && strlen(antes) == j.n && !memcmp(antes, j.d, j.n);
		free(antes);
		if (!igual && !j.mal) {
			int e = escribe_archivo(r, j.d, j.n, 0644);
			if (e < 0) {
				p_apunta("no se puede escribir %s: %s", r, strerror(errno));
				bien = -1;
			} else
				chmod(r, 0644);
			if (e == 0 && hay_prog("PHP-FPM")) {
				char m[2000];
				/* (PHP-FPM lo lee al arrancar: se reinicia, si está en marcha) */
				if (gestor("estado php-fpm", m, sizeof m) == 0 && strstr(m, "en marcha") && gestor("reinicia php-fpm", m, sizeof m) != 0) {
					p_apunta("%s, nuevo; php-fpm no se reinicia: %s", r, m);
					bien = -1;
				}
			}
		} else if (j.mal)
			bien = -1;
	}
	jb_lib(&j);
	return bien;
}
