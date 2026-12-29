/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/ayu_sis.c - el Panel Hispa, el AYUDANTE:
 * Inicio (lo que da el núcleo), Servicios (el gestor), Cortafuegos (el del
 * núcleo y SEGURIDAD), Registros y Actualizaciones (ACTUALIZAR). */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include "ayudante.h"

/* ---- Inicio ---- */
static void disco(jb *j, const char *nombre, const char *ruta)
{
	struct statfs s;
	/* (29/12/2026, visto en el cx23) sin tamaño (la unidad en memoria de
	 * Hispa-64, «/»: RAMFS, 0 bloques a propósito), no se enseña: no es un
	 * disco y salía «0 de 0» */
	if (statfs(ruta, &s) < 0 || s.f_blocks == 0)
		return;
	jb_abre(j, '{');
	jb_kc(j, "nombre", nombre);
	jb_kc(j, "ruta", ruta);
	jb_kn(j, "total", (long long)s.f_blocks * (long long)s.f_bsize);
	jb_kn(j, "libre", (long long)s.f_bavail * (long long)s.f_bsize);
	jb_cierra(j, '}');
}

static void lista_servicios(jb *j, int *n_mal)
{
	char *d = malloc(65536), *l, *q;
	jb_clave(j, "servicios");
	jb_abre(j, '[');
	if (d && gestor("lista", d, 65536) == 0) {
		for (l = strtok_r(d, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
			char *c[7];
			int k;
			c[0] = l;
			for (k = 1; k < 7; k++) {
				char *t = strchr(c[k - 1], '\t');
				if (!t)
					break;
				*t = 0;
				c[k] = t + 1;
			}
			if (k < 7)
				continue;
			if (n_mal && !strcmp(c[1], "FALLIDO"))
				(*n_mal)++;
			jb_abre(j, '{');
			jb_kc(j, "nombre", c[0]);
			jb_kc(j, "estado", c[1]);
			jb_kn(j, "segundos", atoll(c[2]));
			jb_kn(j, "al_encender", !strcmp(c[3], "si"));
			jb_kc(j, "usuario", c[4]);
			jb_kc(j, "descripcion", c[5]);
			jb_kc(j, "motivo", c[6]);
			jb_cierra(j, '}');
		}
		jb_cierra(j, ']');
		jb_kn(j, "gestor", 1);
	} else {
		jb_cierra(j, ']');
		jb_kn(j, "gestor", 0);
	}
	free(d);
}

void a_estado(pet *p, resp *r)
{
	struct sysinfo si;
	struct utsname un;
	char *t;
	(void)p;
	jb_kn(&r->j, "hora", ahora_s());
	jb_kn(&r->j, "cpus", sysconf(_SC_NPROCESSORS_ONLN));
	if (sysinfo(&si) == 0) {
		unsigned long u = si.mem_unit ? si.mem_unit : 1;
		jb_kn(&r->j, "encendido", (long long)si.uptime);
		jb_kn(&r->j, "mem_total", (long long)si.totalram * u);
		jb_kn(&r->j, "mem_libre", (long long)si.freeram * u);
		jb_kn(&r->j, "procesos", si.procs);
	}
	/* (Linux: lo disponible de verdad, con la caché) */
	t = lee_archivo("/proc/meminfo", 1 << 16, 0);
	if (t) {
		char *x = strstr(t, "MemAvailable:");
		if (x)
			jb_kn(&r->j, "mem_libre", atoll(x + 13) * 1024);
		free(t);
	}
	/* la CPU: lo que lleva hecho (el navegador saca el uso de dos lecturas) */
	t = lee_archivo("/proc/stat", 1 << 20, 0);
	if (t && !strncmp(t, "cpu ", 4)) {
		long long v[10] = { 0 }, tot = 0;
		int k = sscanf(t + 4, "%lld %lld %lld %lld %lld %lld %lld %lld", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]), i;
		for (i = 0; i < k; i++)
			tot += v[i];
		if (k >= 4) {
			jb_kn(&r->j, "cpu_total", tot);
			jb_kn(&r->j, "cpu_ocioso", v[3] + (k >= 5 ? v[4] : 0));
		}
	}
	free(t);
	t = lee_archivo("/proc/loadavg", 4096, 0);
	if (t) {
		double a = 0, b = 0, c = 0;
		if (sscanf(t, "%lf %lf %lf", &a, &b, &c) == 3)
			jb_fmt(&r->j, ",\"carga\":[%.2f,%.2f,%.2f]", a, b, c);
		free(t);
	}
	if (uname(&un) == 0) {
		jb_kc(&r->j, "sistema", un.sysname);
		jb_kc(&r->j, "version", un.release);
		jb_kc(&r->j, "equipo", un.nodename);
	}
	jb_clave(&r->j, "discos");
	jb_abre(&r->j, '[');
	disco(&r->j, "La casa (los datos)", p_casa());
	/* «El sistema»: en Hispa-64, la partición de las copias A/B
	 * (/sistema; «/» es la unidad en memoria, sin tamaño); si no la hay
	 * (el anfitrión de las pruebas), la raíz */
	{
		struct stat st_;
		const char *rs = (stat("/sistema/boot", &st_) == 0 && S_ISDIR(st_.st_mode)) ? "/sistema" : "/";
		if (strcmp(p_casa(), rs))
			disco(&r->j, "El sistema", rs);
	}
	jb_cierra(&r->j, ']');
	/* la red: lo recibido y lo enviado de cada interfaz (sin «lo») */
	t = lee_archivo("/proc/net/dev", 1 << 16, 0);
	jb_clave(&r->j, "red");
	jb_abre(&r->j, '[');
	if (t) {
		char *l, *q;
		int n = 0;
		for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
			char *dp = strchr(l, ':'), nom[32];
			long long rx = 0, tx = 0, x;
			int k;
			if (n++ < 2 || !dp)
				continue;
			*dp = 0;
			while (*l == ' ')
				l++;
			copia(nom, l, sizeof nom);
			if (!strcmp(nom, "lo"))
				continue;
			k = sscanf(dp + 1, "%lld %lld %lld %lld %lld %lld %lld %lld %lld", &rx, &x, &x, &x, &x, &x, &x, &x, &tx);
			if (k < 9)
				continue;
			jb_abre(&r->j, '{');
			jb_kc(&r->j, "nombre", nom);
			jb_kn(&r->j, "rx", rx);
			jb_kn(&r->j, "tx", tx);
			jb_cierra(&r->j, '}');
		}
		free(t);
	}
	jb_cierra(&r->j, ']');
	{
		int mal = 0;
		lista_servicios(&r->j, &mal);
		jb_kn(&r->j, "fallidos", mal);
	}
	r_bien(r, "");
}

/* ---- Servicios ---- */
void a_servicios(pet *p, resp *r)
{
	(void)p;
	lista_servicios(&r->j, 0);
	r_bien(r, "");
}

void a_servicio(pet *p, resp *r)
{
	const char *n = arg(p, "nombre"), *q = arg(p, "que");
	char l[120], d[2000];
	int c;
	if (!nombre_valido(n, 31)) {
		r_mal(r, "Ese nombre de servicio no vale.");
		return;
	}
	if (strcmp(q, "arranca") && strcmp(q, "para") && strcmp(q, "reinicia") && strcmp(q, "activa") && strcmp(q, "desactiva")) {
		r_mal(r, "¿Arrancar, parar, reiniciar, activar o desactivar?");
		return;
	}
	if ((!strcmp(n, "panel") || !strcmp(n, "panel-ayudante")) && strcmp(q, "arranca") && strcmp(q, "activa")) {
		r_mal(r, "El panel no se para ni se reinicia desde el propio panel (te quedarías fuera). En la consola: ADMIN SERVICIO %s %s", q, n);
		return;
	}
	snprintf(l, sizeof l, "%s %s", q, n);
	c = gestor(l, d, sizeof d);
	auditoria(p, "servicio %s %s: %s", q, n, c == 0 ? "bien" : "mal");
	if (c == 0)
		r_bien(r, "%s", d);
	else
		r_mal(r, "%s", d[0] ? d : "El gestor de servicios no contesta.");
}

void a_registro_servicio(pet *p, resp *r)
{
	const char *n = arg(p, "nombre");
	int lin = atoi(arg(p, "lineas"));
	char l[120], *d = malloc(1 << 20);
	if (!d) {
		r_mal(r, "Sin memoria.");
		return;
	}
	if (!nombre_valido(n, 31)) {
		free(d);
		r_mal(r, "Ese nombre de servicio no vale.");
		return;
	}
	if (lin < 1 || lin > 2000)
		lin = 200;
	snprintf(l, sizeof l, "registro %s %d", n, lin);
	if (gestor(l, d, 1 << 20) == 0) {
		jb_kc(&r->j, "texto", d);
		r_bien(r, "");
	} else
		r_mal(r, "%s", d);
	free(d);
}

/* ---- el cortafuegos ---- */
static const char *ruta_seguridad(void)
{
	static char r[400];
	const char *e = p_env("HISPA_SEGURIDAD");
	if (e && e[0])
		copia(r, e, sizeof r);
	else
		snprintf(r, sizeof r, "%s/.hispa/seguridad.txt", p_casa());
	return r;
}

/* lo guardado en seguridad.txt (clave=valor) */
static void val_seguridad(const char *clave, char *d, size_t cabe)
{
	char *t = lee_archivo(ruta_seguridad(), 1 << 16, 0), *l, *q;
	size_t n = strlen(clave);
	d[0] = 0;
	if (!t)
		return;
	for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q))
		if (!strncmp(l, clave, n) && l[n] == '=')
			copia(d, l + n + 1, cabe);
	free(t);
}

static char *lee_cf(void)
{
	const char *e = p_env("HISPA_PANEL_CORTAFUEGOS_LEE");
	char *b = malloc(16384);
	int f, n = 0, k;
	if (!b)
		return 0;
	f = open(e && e[0] ? e : "/dev/cortafuegos", O_RDONLY | O_CLOEXEC);
	if (f < 0) {
		free(b);
		return 0;
	}
	while (n < 16383 && (k = read(f, b + n, 16383 - n)) > 0)
		n += k;
	close(f);
	b[n] = 0;
	return b;
}

/* (28/12/2026, lo visto en el cx23) desde dónde está abierto DE VERDAD un
 * puerto TCP: lo que dice el cortafuegos del núcleo (sus líneas
 * «abrir=PUERTO/tcp:DESDE»), no lo guardado en los ajustes. 1 abierto (DESDE
 * en «de»: tunel, local o todos), 0 cerrado, -1 no se puede leer */
int cf_abierto_desde(int puerto, char *de, size_t cabe)
{
	char *t = lee_cf(), *l, *q;
	int hay = 0;
	if (!t)
		return -1;
	for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
		char pr[8] = "", d[8] = "todos";
		int pu = 0;
		if (strncmp(l, "abrir=", 6) || sscanf(l + 6, "%d/%7[a-z0-9]:%7[a-z]", &pu, pr, d) < 2 || pu != puerto || strcmp(pr, "tcp"))
			continue;
		/* (si hubiera dos, la más abierta: todos > local > tunel) */
		if (!hay || !strcmp(d, "todos") || (!strcmp(d, "local") && strcmp(de, "todos")))
			copia(de, d, cabe);
		hay = 1;
	}
	free(t);
	return hay;
}

void a_cortafuegos(pet *p, resp *r)
{
	char *t = lee_cf(), *l, *q, guardado[400], sshp[16];
	(void)p;
	if (!t) {
		r_mal(r, "No se puede leer el cortafuegos del núcleo (/dev/cortafuegos).");
		return;
	}
	val_seguridad("cf_abrir", guardado, sizeof guardado);
	val_seguridad("sshd_puerto", sshp, sizeof sshp);
	if (!sshp[0])
		copia(sshp, "22", sizeof sshp);
	jb_kn(&r->j, "panel", panel_puerto_publico());
	jb_kc(&r->j, "ssh", sshp);
	jb_clave(&r->j, "abiertos");
	jb_abre(&r->j, '[');
	for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q))
		if (!strncmp(l, "abrir=", 6)) {
			char pu[16] = "", pr[8] = "", de[8] = "todos";
			char e[64];
			if (sscanf(l + 6, "%15[0-9]/%7[a-z0-9]:%7[a-z]", pu, pr, de) < 2)
				continue;
			snprintf(e, sizeof e, "%s/%s:%s", pu, pr, de);
			jb_abre(&r->j, '{');
			jb_kn(&r->j, "puerto", atoi(pu));
			jb_kc(&r->j, "proto", pr);
			jb_kc(&r->j, "desde", de);
			jb_kn(&r->j, "guardado", strstr(guardado, e) != 0);
			jb_cierra(&r->j, '}');
		}
	jb_cierra(&r->j, ']');
	free(t);
	t = lee_cf();
	jb_clave(&r->j, "vetadas");
	jb_abre(&r->j, '[');
	for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q))
		if (!strncmp(l, "vetada=", 7)) {
			char ip[64];
			long s = 0;
			if (sscanf(l + 7, "%63s %ld", ip, &s) != 2)
				continue;
			jb_abre(&r->j, '{');
			jb_kc(&r->j, "ip", ip);
			jb_kn(&r->j, "quedan", s);
			jb_cierra(&r->j, '}');
		}
	jb_cierra(&r->j, ']');
	free(t);
	t = lee_cf();
	for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
		char *v = strchr(l, '=');
		if (!v || !strncmp(l, "abrir=", 6) || !strncmp(l, "vetada=", 7))
			continue;
		*v++ = 0;
		if (!strcmp(l, "activo") || !strcmp(l, "ping") || !strcmp(l, "tunel") || !strcmp(l, "galletas") || !strcmp(l, "vetos") || !strcmp(l, "vetados") || !strcmp(l, "bloqueados"))
			jb_kc(&r->j, l, v);
	}
	free(t);
	r_bien(r, "");
}

/* pone cf_abrir con SEGURIDAD (que lo guarda y lo aplica) */
static int pon_abrir(const char *lista, char *sal, size_t cabe)
{
	char a[500];
	const char *argv[5];
	if (!hay_prog("SEGURIDAD")) {
		snprintf(sal, cabe, "no está SEGURIDAD");
		return -1;
	}
	snprintf(a, sizeof a, "cf_abrir=%s", lista);
	argv[0] = prog("SEGURIDAD");
	argv[1] = "pon";
	argv[2] = a;
	argv[3] = 0;
	return ejecuta(argv, 0, "/", sal, cabe, 30);
}

/* la lista de cf_abrir sin el puerto/proto (y con lo nuevo, si lo hay) */
static void lista_sin(const char *g, int puerto, const char *proto, const char *nuevo, char *d, size_t cabe)
{
	char t[500], *e, *q;
	size_t k = 0;
	copia(t, g, sizeof t);
	d[0] = 0;
	for (e = strtok_r(t, ",", &q); e; e = strtok_r(0, ",", &q)) {
		char pr[8] = "";
		int pu = 0;
		if (sscanf(e, "%d/%7[a-z]", &pu, pr) == 2 && pu == puerto && !strcmp(pr, proto))
			continue;
		if (!e[0])
			continue;
		k += snprintf(d + k, cabe > k ? cabe - k : 0, "%s%s", k ? "," : "", e);
	}
	if (nuevo)
		snprintf(d + k, cabe > k ? cabe - k : 0, "%s%s", k ? "," : "", nuevo);
}

static int puerto_de(const char *s)
{
	int i, v = 0;
	if (!s[0] || strlen(s) > 5)
		return 0;
	for (i = 0; s[i]; i++) {
		if (s[i] < '0' || s[i] > '9')
			return 0;
		v = v * 10 + s[i] - '0';
	}
	return v >= 1 && v <= 65535 ? v : 0;
}

/* [fase 3] abrir PUERTO/PROTO desde DESDE (lo de antes de ese puerto, fuera): para
 * a_abre y para la primera entrada (que ya ha preguntado en la consola) */
int cortafuegos_abre(int pu, const char *pr, const char *de, char *sal, size_t cabe)
{
	char g[400], n[500], e[40];
	val_seguridad("cf_abrir", g, sizeof g);
	snprintf(e, sizeof e, "%d/%s:%s", pu, pr, de);
	lista_sin(g, pu, pr, e, n, sizeof n);
	return pon_abrir(n, sal, cabe);
}

void a_abre(pet *p, resp *r)
{
	int pu = puerto_de(arg(p, "puerto"));
	const char *pr = arg(p, "proto"), *de = arg(p, "desde");
	char g[400], n[500], e[40], sal[2000];
	if (!pu) {
		r_mal(r, "El puerto, de 1 a 65535.");
		return;
	}
	if (strcmp(pr, "tcp") && strcmp(pr, "udp")) {
		r_mal(r, "tcp o udp.");
		return;
	}
	if (strcmp(de, "todos") && strcmp(de, "local") && strcmp(de, "tunel")) {
		r_mal(r, "Desde dónde: todos, local (la red de casa) o tunel (Tailscale o WireGuard).");
		return;
	}
	if (pu == panel_puerto_publico() && !arg(p, "panel")[0]) {
		r_mal(r, "Ese es el puerto del panel: se cambia en Seguridad (solo por Tailscale o desde cualquier sitio).");
		return;
	}
	if (!strcmp(de, "todos") && !ayudante_fresco(p)) {
		/* (abrir a todo Internet es delicado: con el 2FA reciente) */
		r->estado = "2fa";
		copia(r->texto, "Para abrir un puerto a todo Internet hace falta confirmar con el código de tu aplicación.", sizeof r->texto);
		return;
	}
	(void)g;
	(void)n;
	snprintf(e, sizeof e, "%d/%s:%s", pu, pr, de);
	if (cortafuegos_abre(pu, pr, de, sal, sizeof sal) != 0) {
		r_mal(r, "SEGURIDAD dice: %s", sal);
		return;
	}
	auditoria(p, "cortafuegos: abre %s", e);
	r_bien(r, "Abierto: %d/%s desde %s.", pu, pr, !strcmp(de, "todos") ? "cualquier sitio" : !strcmp(de, "local") ? "la red de casa" : "Tailscale o WireGuard");
}

void a_cierra(pet *p, resp *r)
{
	int pu = puerto_de(arg(p, "puerto"));
	const char *pr = arg(p, "proto");
	char g[400], n[500], sal[2000], sshp[16];
	if (!pu || (strcmp(pr, "tcp") && strcmp(pr, "udp"))) {
		r_mal(r, "¿Qué puerto?");
		return;
	}
	val_seguridad("sshd_puerto", sshp, sizeof sshp);
	if (pu == (sshp[0] ? atoi(sshp) : 22) && !strcmp(pr, "tcp")) {
		r_mal(r, "El de SSH no se cierra desde aquí (te podrías quedar sin entrar). En la consola: ADMIN SEGURIDAD pon sshd=no");
		return;
	}
	if (pu == panel_puerto_publico()) {
		r_mal(r, "Ese es el puerto del panel: se cambia en Seguridad.");
		return;
	}
	val_seguridad("cf_abrir", g, sizeof g);
	lista_sin(g, pu, pr, 0, n, sizeof n);
	if (!strcmp(g, n)) {
		r_mal(r, "%d/%s no está abierto en lo guardado.", pu, pr);
		return;
	}
	if (pon_abrir(n, sal, sizeof sal) != 0) {
		r_mal(r, "SEGURIDAD dice: %s", sal);
		return;
	}
	auditoria(p, "cortafuegos: cierra %d/%s", pu, pr);
	r_bien(r, "Cerrado: %d/%s.", pu, pr);
}

static int ip_valida(const char *s, char *d, size_t cabe)
{
	unsigned char b[16];
	char t[64];
	if (inet_pton(AF_INET, s, b) == 1 && inet_ntop(AF_INET, b, t, sizeof t)) {
		copia(d, t, cabe);
		return 4;
	}
	if (inet_pton(AF_INET6, s, b) == 1 && inet_ntop(AF_INET6, b, t, sizeof t)) {
		copia(d, t, cabe);
		return 6;
	}
	return 0;
}

static int escribe_cf(const char *l)
{
	const char *dev = p_env("HISPA_PANEL_CORTAFUEGOS");
	int f = open(dev && dev[0] ? dev : "/dev/cortafuegos", O_WRONLY | O_CLOEXEC | (dev && dev[0] ? O_APPEND | O_CREAT : 0), 0600), n = strlen(l), k;
	if (f < 0)
		return -1;
	k = write(f, l, n);
	close(f);
	return k == n ? 0 : -1;
}

void a_veta(pet *p, resp *r)
{
	char ip[64], l[120];
	int v = ip_valida(arg(p, "ip"), ip, sizeof ip), s = atoi(arg(p, "segundos"));
	if (!v) {
		r_mal(r, "Esa IP no vale (por ejemplo 203.0.113.7 o 2001:db8::1).");
		return;
	}
	if (s < 60 || s > 604800) {
		r_mal(r, "El tiempo, de 1 minuto a 7 días.");
		return;
	}
	if (!strcmp(ip, "127.0.0.1") || !strcmp(ip, "::1") || !strcmp(ip, p->ip)) {
		r_mal(r, "Esa no: es la de este equipo o la tuya.");
		return;
	}
	snprintf(l, sizeof l, v == 6 ? "veta=[%s]:%d\n" : "veta=%s:%d\n", ip, s);
	if (escribe_cf(l) < 0) {
		r_mal(r, "El núcleo no la acepta: %s", strerror(errno));
		return;
	}
	auditoria(p, "cortafuegos: veta %s %d s", ip, s);
	r_bien(r, "Vetada %s durante %d minutos.", ip, s / 60);
}

void a_perdona(pet *p, resp *r)
{
	char ip[64], l[120];
	const char *a = arg(p, "ip");
	if (!strcmp(a, "todos"))
		copia(ip, "todos", sizeof ip);
	else if (!ip_valida(a, ip, sizeof ip)) {
		r_mal(r, "Esa IP no vale.");
		return;
	}
	snprintf(l, sizeof l, "perdona=%s\n", ip);
	if (escribe_cf(l) < 0) {
		r_mal(r, "El núcleo no lo acepta: %s", strerror(errno));
		return;
	}
	auditoria(p, "cortafuegos: perdona %s", ip);
	r_bien(r, "Perdonada: %s.", ip);
}

/* ---- Registros ---- */
static int nombre_registro(const char *s)
{
	size_t n = strlen(s), i;
	const char *x = strstr(s, ".log");
	if (!x || n > 80 || x == s)
		return 0;
	for (i = 0; s + i < x; i++)
		if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '-' || s[i] == '_'))
			return 0;
	x += 4;
	return !*x || (x[0] == '.' && x[1] >= '1' && x[1] <= '9' && !x[2]);
}

void a_registros(pet *p, resp *r)
{
	DIR *d = opendir(p_registros());
	struct dirent *e;
	(void)p;
	jb_clave(&r->j, "registros");
	jb_abre(&r->j, '[');
	while (d && (e = readdir(d))) {
		char ru[600], nom[256];
		struct stat st;
		size_t i;
		copia(nom, e->d_name, sizeof nom);
		for (i = 0; nom[i]; i++)
			if (nom[i] >= 'A' && nom[i] <= 'Z')
				nom[i] += 32;	/* (la casa es FAT: puede salir en mayúsculas) */
		if (!nombre_registro(nom))
			continue;
		snprintf(ru, sizeof ru, "%s/%s", p_registros(), e->d_name);
		if (lstat(ru, &st) < 0 || !S_ISREG(st.st_mode))
			continue;
		jb_abre(&r->j, '{');
		jb_kc(&r->j, "nombre", nom);
		jb_kn(&r->j, "octetos", st.st_size);
		jb_kn(&r->j, "cambiado", st.st_mtime);
		jb_cierra(&r->j, '}');
	}
	if (d)
		closedir(d);
	jb_cierra(&r->j, ']');
	r_bien(r, "");
}

void a_registro(pet *p, resp *r)
{
	const char *n = arg(p, "nombre");
	int lin = atoi(arg(p, "lineas")), f;
	char ru[600], *b;
	off_t tam, ini;
	ssize_t k;
	if (!nombre_registro(n)) {
		r_mal(r, "Ese registro no vale.");
		return;
	}
	if (lin < 1 || lin > 5000)
		lin = 300;
	snprintf(ru, sizeof ru, "%s/%s", p_registros(), n);
	f = open(ru, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
	if (f < 0) {
		r_mal(r, "No está: %s", strerror(errno));
		return;
	}
	tam = lseek(f, 0, SEEK_END);
	ini = tam > 524288 ? tam - 524288 : 0;
	b = malloc(524289);
	if (!b) {
		close(f);
		r_mal(r, "Sin memoria.");
		return;
	}
	k = pread(f, b, (size_t)(tam - ini), ini);
	close(f);
	if (k < 0)
		k = 0;
	b[k] = 0;
	{
		ssize_t i = k;
		int c = 0;
		while (i > 0) {
			i--;
			if (b[i] == '\n' && i != k - 1 && ++c >= lin) {
				i++;
				break;
			}
		}
		jb_kc(&r->j, "texto", b + i);
	}
	free(b);
	r_bien(r, "");
}

/* ---- Actualizaciones ---- */
void a_actualizaciones(pet *p, resp *r)
{
	char *s;
	const char *argv[3];
	int c;
	(void)p;
	if (!hay_prog("ACTUALIZAR")) {
		r_mal(r, "No está ACTUALIZAR en este sistema.");
		return;
	}
	s = malloc(65536);
	if (!s) {
		r_mal(r, "Sin memoria.");
		return;
	}
	argv[0] = prog("ACTUALIZAR");
	argv[1] = "estado";
	argv[2] = 0;
	ejecuta(argv, 0, "/", s, 65536, 30);
	jb_kc(&r->j, "estado", s);
	argv[1] = "lista";
	c = ejecuta(argv, 0, "/", s, 65536, 90);
	jb_kc(&r->j, "lista", s);
	jb_kn(&r->j, "codigo", c);
	free(s);
	r_bien(r, "");
}

void a_actualiza(pet *p, resp *r)
{
	const char *argv[8];
	int n;
	if (!hay_prog("ACTUALIZAR")) {
		r_mal(r, "No está ACTUALIZAR en este sistema.");
		return;
	}
	argv[0] = prog("ACTUALIZAR");
	argv[1] = "--si";
	argv[2] = 0;
	argv[3] = 0;
	n = tarea_lanza("Actualizar el sistema y los paquetes (ACTUALIZAR --si)", argv, 0, "/", 0, 0);
	if (n < 0) {
		r_mal(r, "No se puede lanzar: hay demasiadas tareas.");
		return;
	}
	auditoria(p, "actualiza el sistema (tarea %d)", n);
	jb_kn(&r->j, "tarea", n);
	r_bien(r, "Actualizando (tarea %d): lo que va haciendo sale abajo. La versión nueva del sistema vale al reiniciar.", n);
}
