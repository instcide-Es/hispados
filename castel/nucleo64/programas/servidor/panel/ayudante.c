/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/ayudante.c - el Panel Hispa: el AYUDANTE
 * (PANEL --ayudante, el servicio «panel-ayudante», uid 0; docs/64/PANEL.md).
 *
 * Escucha en un socket de Unix dentro de la carpeta del panel; solo habla con
 * el uid del panel (150: SO_PEERCRED); un mensaje por conexión; una cosa cada
 * vez (así lo de las sesiones, el último paso del TOTP y los códigos de
 * recuperación no tiene carreras). Es la autoridad: las contraseñas
 * (Argon2id, la base de cuentas de Hispa), el 2FA, las sesiones y el CSRF
 * están aquí, y cada acción de la lista cerrada mira la sesión, el CSRF (las
 * que cambian algo) y el 2FA reciente (las delicadas). */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/un.h>
#include <sys/wait.h>
#include "ayudante.h"
#include "cuentas.h"
#include "monocypher.h"

#define MAX_SES 32
#define MAX_PEND 16
#define MAX_IP 256
#define MAX_2FA 32
#define PEND_S 180
#define FRESCO_S fresco_s()
#define SES_MAX_S (12 * 3600)

/* el 2FA reciente: 10 minutos (las pruebas en el anfitrión lo acortan) */
static int fresco_s(void)
{
	const char *e = p_env("HISPA_PANEL_FRESCO_S");
	return p_prueba() && e && atoi(e) > 0 ? atoi(e) : 600;
}

/* lo que dura el código de alta del 2FA: 15 minutos (las pruebas lo acortan) */
static int alta_s(void)
{
	const char *e = p_env("HISPA_PANEL_ALTA_S");
	return p_prueba() && e && atoi(e) > 0 ? atoi(e) : 900;
}

/* ---- los ajustes (panel.txt) ---- */
static int aj_puerto = 8443, aj_sesion_min = 30;
static char aj_desde[8] = "tunel", aj_alta[8] = "codigo";
/* (mTLS, 28/12/2026) el certificado de cliente: «apagado» (como antes),
 * «exigido» (sin uno bueno, el nginx del panel ni enseña la página) o «fuera»
 * (exigido salvo por el túnel; docs/64/PANEL.md §16) */
static char aj_cliente[10] = "apagado";
static struct stat aj_visto;

static void lee_ajustes(void)
{
	char r[400], *t, *l, *q;
	snprintf(r, sizeof r, "%s/panel.txt", p_dir_panel());
	if (stat(r, &aj_visto) < 0)
		memset(&aj_visto, 0, sizeof aj_visto);
	t = lee_archivo(r, 65536, 0);
	if (!t)
		return;
	/* (mTLS) el modo, lo que diga el archivo: sin la línea, apagado */
	copia(aj_cliente, "apagado", sizeof aj_cliente);
	for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
		char *v = strchr(l, '=');
		if (!v || l[0] == '#')
			continue;
		*v++ = 0;
		if (!strcmp(l, "puerto") && atoi(v) > 0 && atoi(v) < 65536)
			aj_puerto = atoi(v);
		else if (!strcmp(l, "sesion_min") && atoi(v) >= 5 && atoi(v) <= 720)
			aj_sesion_min = atoi(v);
		else if (!strcmp(l, "desde") && desde_valido(v))
			copia(aj_desde, v, sizeof aj_desde);
		else if (!strcmp(l, "alta_web") && (!strcmp(v, "si") || !strcmp(v, "no") || !strcmp(v, "codigo")))
			copia(aj_alta, v, sizeof aj_alta);
		else if (!strcmp(l, "cliente") && cliente_modo_valido(v))
			copia(aj_cliente, v, sizeof aj_cliente);
	}
	free(t);
}

static int guarda_ajustes(void)
{
	char r[400], t[400];
	int n = snprintf(t, sizeof t, "# el Panel Hispa (lo escribe el panel)\npuerto=%d\ndesde=%s\nalta_web=%s\nsesion_min=%d\ncliente=%s\n", aj_puerto, aj_desde, aj_alta, aj_sesion_min, aj_cliente);
	snprintf(r, sizeof r, "%s/panel.txt", p_dir_panel());
	if (escribe_archivo(r, t, n, 0600) < 0)
		return -1;
	if (stat(r, &aj_visto) < 0)
		memset(&aj_visto, 0, sizeof aj_visto);
	return 0;
}

/* (mTLS) el modo del certificado de cliente */
const char *panel_cliente(void) { return aj_cliente; }
int cliente_modo_valido(const char *m)
{
	return !strcmp(m, "apagado") || !strcmp(m, "exigido") || !strcmp(m, "fuera");
}
int panel_cliente_pon(const char *m)
{
	char antes[sizeof aj_cliente];
	if (!cliente_modo_valido(m))
		return -1;
	lee_ajustes();
	copia(antes, aj_cliente, sizeof antes);
	copia(aj_cliente, m, sizeof aj_cliente);
	if (guarda_ajustes() < 0) {
		copia(aj_cliente, antes, sizeof aj_cliente);
		return -1;
	}
	return 0;
}

/* panel.txt lo cambia también la consola (ADMIN PANEL cliente modo, desde...):
 * si ha cambiado desde la última vez, otra vez */
void ayudante_ajustes_al_dia(void)
{
	char r[400];
	struct stat st;
	snprintf(r, sizeof r, "%s/panel.txt", p_dir_panel());
	if (stat(r, &st) < 0)
		memset(&st, 0, sizeof st);
	if (st.st_mtim.tv_sec != aj_visto.st_mtim.tv_sec || st.st_mtim.tv_nsec != aj_visto.st_mtim.tv_nsec || st.st_size != aj_visto.st_size
	    || st.st_ino != aj_visto.st_ino)
		lee_ajustes();
}

int panel_puerto_publico(void) { return aj_puerto; }
const char *panel_desde(void) { return aj_desde; }

/* (07/12/2026) desde dónde se abre el panel: «tunel» (solo Tailscale o
 * WireGuard; lo de por omisión), «local» (la red de casa: lo que el
 * cortafuegos del núcleo llama local, 10/8, 172.16/12, 192.168/16, la misma
 * subred...; también el reenvío de puertos de VirtualBox o QEMU, que llega de
 * 10.0.2.2) o «todos» (Internet) */
int desde_valido(const char *d)
{
	return !strcmp(d, "tunel") || !strcmp(d, "local") || !strcmp(d, "todos");
}

const char *desde_texto(const char *d)
{
	if (!strcmp(d, "todos"))
		return "desde cualquier sitio (Internet)";
	if (!strcmp(d, "local"))
		return "solo desde la red de casa, no desde Internet";
	return "solo por Tailscale (o WireGuard)";
}

/* ---- la respuesta ---- */
void r_bien(resp *r, const char *fmt, ...)
{
	va_list a;
	r->estado = "bien";
	va_start(a, fmt);
	vsnprintf(r->texto, sizeof r->texto, fmt, a);
	va_end(a);
}
void r_mal(resp *r, const char *fmt, ...)
{
	va_list a;
	r->estado = "mal";
	va_start(a, fmt);
	vsnprintf(r->texto, sizeof r->texto, fmt, a);
	va_end(a);
}

const char *arg_n(const pet *p, const char *clave, uint32_t *n)
{
	const char *v = msg_arg(p->m, PANEL_CAMPOS_FIJOS, clave, n);
	return v ? v : "";
}
const char *arg(const pet *p, const char *clave)
{
	return arg_n(p, clave, 0);
}

/* ---- las sesiones ---- */
struct sesion {
	int vivo;
	char tok[65], csrf[33], id[9];
	char usuario[24], ip[64], nav[100];
	char serie[72], cn[50];	/* (mTLS) el certificado de cliente con el que entró («» sin él) */
	int64_t creada, usada, t2fa;
	int fallos2fa;		/* [auditoría M4] códigos malos en «reconfirma» */
};
static struct sesion SES[MAX_SES];

/* las terminales abiertas (como mucho 4) y la sesión de cada una: [auditoría
 * M6] al cerrarse la sesión (salir, caducar, cerrarla desde Seguridad, cambiar
 * la contraseña, dejar de ser administrador) se mata su terminal */
static pid_t TERM_PID[4];
static char TERM_SES[4][9];

static void term_mata_de(const struct sesion *s, const char *por)
{
	int i;
	for (i = 0; i < 4; i++)
		if (TERM_PID[i] > 1 && TERM_SES[i][0] && !strcmp(TERM_SES[i], s->id)) {
			kill(-TERM_PID[i], SIGKILL);
			kill(TERM_PID[i], SIGKILL);
			p_apunta("%s: la terminal de la sesión %s (proceso %d), cerrada: %s", s->usuario, s->id, (int)TERM_PID[i], por);
			TERM_SES[i][0] = 0;
		}
}

/* [auditoría B1] un hijo recogido (por quien sea): si era una terminal, su sitio queda libre */
static void term_acaba(pid_t pid)
{
	int i;
	for (i = 0; i < 4; i++)
		if (TERM_PID[i] == pid) {
			TERM_PID[i] = 0;
			TERM_SES[i][0] = 0;
		}
}

static void ses_borra(struct sesion *s, const char *por)
{
	if (!s->vivo)
		return;
	term_mata_de(s, por);
	memset(s, 0, sizeof *s);
}

/* las que han caducado, fuera (también sin peticiones: cada segundo, en el bucle) */
static void ses_barre(void)
{
	int i;
	int64_t t = ahora_s();
	for (i = 0; i < MAX_SES; i++) {
		struct sesion *s = &SES[i];
		if (s->vivo && (t - s->usada > aj_sesion_min * 60 || t - s->creada > SES_MAX_S)) {
			p_apunta("%s: la sesión %s caduca", s->usuario, s->id);
			ses_borra(s, "la sesión caduca");
		} else if (s->vivo && s->serie[0] && !cliente_vale_serie(s->serie)) {
			/* (mTLS) su certificado, revocado (o caducado): la sesión y su
			 * terminal, fuera ya, sin esperar a la próxima petición */
			p_apunta("%s: la sesión %s se cierra: su certificado de cliente (serie %s, «%s») ya no vale", s->usuario, s->id, s->serie, s->cn);
			ses_borra(s, "su certificado de cliente ya no vale");
		}
	}
}

struct pend {
	int vivo, alta, revelado, intentos;
	char tok[65], usuario[24], ip[64];
	char serie[72];		/* (mTLS) el certificado del primer paso: el segundo, con el mismo */
	int64_t hasta;
	uint8_t secreto[20];
};
static struct pend PEND[MAX_PEND];

int ayudante_fresco(const pet *p)
{
	return p->s && ahora_s() - p->s->t2fa <= FRESCO_S;
}

const char *ses_usuario(const pet *p)
{
	return p->s ? p->s->usuario : "-";
}

void auditoria(const pet *p, const char *fmt, ...)
{
	char t[800];
	va_list a;
	va_start(a, fmt);
	vsnprintf(t, sizeof t, fmt, a);
	va_end(a);
	p_apunta("%s (desde %s): %s", ses_usuario(p), p->ip, t);
}

static struct sesion *busca_ses(const char *tok)
{
	int i;
	struct sesion *r = 0;
	ses_barre();
	if (strlen(tok) != 64)
		return 0;
	for (i = 0; i < MAX_SES; i++) {
		struct sesion *s = &SES[i];
		if (!s->vivo)
			continue;
		/* (todas se miran: el tiempo no dice cuál era) */
		if (iguales_ct(s->tok, tok) && !r)
			r = s;
	}
	return r;
}

static struct sesion *nueva_ses(const char *usuario, const char *ip, const char *nav)
{
	int i, viejo = 0;
	for (i = 0; i < MAX_SES; i++) {
		if (!SES[i].vivo) {
			viejo = i;
			break;
		}
		if (SES[i].usada < SES[viejo].usada)
			viejo = i;
	}
	if (SES[viejo].vivo)
		p_apunta("%s: hay %d sesiones: la menos usada (%s) se cierra", usuario, MAX_SES, SES[viejo].id);
	ses_borra(&SES[viejo], "hay demasiadas sesiones");
	memset(&SES[viejo], 0, sizeof SES[viejo]);
	SES[viejo].vivo = 1;
	azar_hex(SES[viejo].tok, 32);
	azar_hex(SES[viejo].csrf, 16);
	azar_hex(SES[viejo].id, 4);
	copia(SES[viejo].usuario, usuario, sizeof SES[viejo].usuario);
	copia(SES[viejo].ip, ip, sizeof SES[viejo].ip);
	copia(SES[viejo].nav, nav, sizeof SES[viejo].nav);
	SES[viejo].creada = SES[viejo].usada = SES[viejo].t2fa = ahora_s();
	return &SES[viejo];
}

static void cierra_ses_de(const char *usuario, const struct sesion *menos, const char *por)
{
	int i;
	for (i = 0; i < MAX_SES; i++)
		if (SES[i].vivo && &SES[i] != menos && !strcmp(SES[i].usuario, usuario))
			ses_borra(&SES[i], por);
}

/* ---- los fallos y los vetos (como SSHD) ---- */
struct fallo {
	char clave[64];		/* una IP o «@usuario» */
	int n, nivel;
	int64_t desde, hasta, ultimo;
};
static struct fallo FAL[MAX_IP];

static struct fallo *fallo_de(const char *clave, int crea)
{
	int i, libre = -1, viejo = -1, viejo_todo = 0;
	int64_t t = ahora_s();
	for (i = 0; i < MAX_IP; i++) {
		if (FAL[i].clave[0] && !strcmp(FAL[i].clave, clave))
			return &FAL[i];
		if (!FAL[i].clave[0] && libre < 0)
			libre = i;
		if (FAL[i].ultimo < FAL[viejo_todo].ultimo)
			viejo_todo = i;
		/* [auditoría M3, B9] la que tiene una espera o un veto en marcha no se olvida (si hay otra) */
		if (FAL[i].hasta <= t && (viejo < 0 || FAL[i].ultimo < FAL[viejo].ultimo))
			viejo = i;
	}
	if (!crea)
		return 0;
	if (libre < 0)
		libre = viejo >= 0 ? viejo : viejo_todo;
	memset(&FAL[libre], 0, sizeof FAL[libre]);
	copia(FAL[libre].clave, clave, sizeof FAL[libre].clave);
	FAL[libre].desde = FAL[libre].ultimo = t;
	return &FAL[libre];
}

/* una línea al cortafuegos del núcleo (/dev/cortafuegos); 0 bien, -1 (errno) */
static int cf_orden(const char *l)
{
	const char *dev = p_env("HISPA_PANEL_CORTAFUEGOS");
	int f, n = (int)strlen(l), r = 0, e = 0;
	/* (las pruebas: un núcleo que aún no sabe vetar un /64) */
	if (strstr(l, "]/64:") && p_env("HISPA_PANEL_CORTAFUEGOS_SIN64")) {
		errno = EINVAL;
		return -1;
	}
	f = open(dev && dev[0] ? dev : "/dev/cortafuegos", O_WRONLY | O_CLOEXEC | (dev && dev[0] ? O_APPEND | O_CREAT : 0), 0600);
	if (f < 0 || write(f, l, n) != n) {
		r = -1;
		e = errno;
	}
	if (f >= 0)
		close(f);
	errno = e;
	return r;
}

/* toda la IP (todos los puertos): quien prueba contraseñas contra el panel no
 * sigue con SSH ni con lo demás. (VPS, 27/12/2026: se probó vetar solo el
 * puerto del panel, como SSHD solo el 22; queda lo más estricto, y PANEL.md
 * §15 lo explica: la otra puerta, la consola del proveedor) */
static void veta_nucleo(const char *ip, int s)
{
	char l[120];
	if (strchr(ip, ':'))
		snprintf(l, sizeof l, "veta=[%s]:%d\n", ip, s);
	else
		snprintf(l, sizeof l, "veta=%s:%d\n", ip, s);
	if (cf_orden(l) < 0)
		p_apunta("%s: no se puede vetar en el cortafuegos (%s)", ip, strerror(errno));
}

/* ¿se puede vetar en el cortafuegos? [auditoría M2] ni 0.0.0.0 ni ::, ni las
 * del propio equipo (127/8, ::1: esas, solo una espera en el ayudante, M3),
 * ni las de multidifusión o 255.255.255.255; ni «?» */
static int es_local(const char *ip)
{
	return !strncmp(ip, "127.", 4) || !strcmp(ip, "::1");
}
static int vetable(const char *ip)
{
	unsigned char b[16];
	static const unsigned char cero[16];
	if (inet_pton(AF_INET, ip, b) == 1)
		return b[0] != 0 && b[0] != 127 && b[0] < 224;
	if (inet_pton(AF_INET6, ip, b) == 1)
		return memcmp(b, cero, 16) && !(memcmp(b, cero, 15) == 0 && b[15] == 1) && b[0] != 0xff;
	return 0;
}

/* ---- [auditoría B6; la orden «veta=[PREFIJO::]/64:S» del núcleo] los /64 de
 * IPv6: cuando 3 direcciones distintas del mismo /64 han acabado vetadas, se
 * veta el /64 entero. Si el núcleo aún no sabe esa orden (da error), se queda
 * en vetar cada dirección. ---- */
#define MAX_RED6 64
#define RED6_N 3
static struct red6 {
	int vivo, avisado;
	unsigned char pref[8];
	unsigned char ips[RED6_N][16];
	int n;
	int64_t hasta, ultimo;
} R6[MAX_RED6];

static struct red6 *red6_de(const unsigned char b[16], int crea)
{
	int i, libre = -1, viejo = 0;
	int64_t t = ahora_s();
	for (i = 0; i < MAX_RED6; i++) {
		if (R6[i].vivo && t - R6[i].ultimo > 86400 && R6[i].hasta <= t)
			memset(&R6[i], 0, sizeof R6[i]);	/* (un día sin nada: se olvida) */
		if (R6[i].vivo && !memcmp(R6[i].pref, b, 8))
			return &R6[i];
		if (!R6[i].vivo && libre < 0)
			libre = i;
		if (R6[i].ultimo < R6[viejo].ultimo)
			viejo = i;
	}
	if (!crea)
		return 0;
	if (libre < 0)
		libre = viejo;
	memset(&R6[libre], 0, sizeof R6[libre]);
	R6[libre].vivo = 1;
	memcpy(R6[libre].pref, b, 8);
	return &R6[libre];
}

/* una dirección IPv6 acaba de quedar vetada s segundos */
static void red6_vetada(const char *ip, int s)
{
	unsigned char b[16], p[16];
	char pt[64], l[120];
	struct red6 *r;
	int i, ya = 0;
	int64_t t = ahora_s();
	if (inet_pton(AF_INET6, ip, b) != 1)
		return;
	r = red6_de(b, 1);
	r->ultimo = t;
	for (i = 0; i < r->n; i++)
		if (!memcmp(r->ips[i], b, 16))
			ya = 1;
	if (!ya && r->n < RED6_N)
		memcpy(r->ips[r->n++], b, 16);
	if (r->n < RED6_N || r->hasta > t)
		return;
	memset(p, 0, sizeof p);
	memcpy(p, b, 8);
	if (!inet_ntop(AF_INET6, p, pt, sizeof pt))
		return;
	snprintf(l, sizeof l, "veta=[%s]/64:%d\n", pt, s);
	if (cf_orden(l) == 0) {
		r->hasta = t + s;
		r->n = 0;
		p_apunta("%s/64: %d direcciones distintas de esta red, vetadas: vetada la red entera %d s en el cortafuegos", pt, RED6_N, s);
	} else if (!r->avisado) {
		r->avisado = 1;
		p_apunta("%s/64: %d direcciones vetadas, pero el cortafuegos no sabe vetar la red entera (%s): se sigue vetando cada dirección", pt, RED6_N, strerror(errno));
	}
}

/* ¿vetada ahora (lo que sabe el ayudante)? los segundos que quedan, o 0 */
static int vetada(const char *ip)
{
	struct fallo *f = fallo_de(ip, 0);
	int64_t t = ahora_s();
	unsigned char b[16];
	if (f && f->hasta > t)
		return (int)(f->hasta - t);
	if (strchr(ip, ':') && inet_pton(AF_INET6, ip, b) == 1) {
		struct red6 *r = red6_de(b, 0);
		if (r && r->hasta > t)
			return (int)(r->hasta - t);
	}
	return 0;
}

static void cuenta_fallo(const char *ip, const char *usuario)
{
	int64_t t = ahora_s();
	struct fallo *f = fallo_de(ip, 1);
	char cu[64];
	if (f->nivel && t - f->ultimo > 86400)
		f->nivel = 0;		/* (la reincidencia se olvida tras un día sin fallos) */
	if (t - f->desde > 600) {
		f->n = 0;
		f->desde = t;
	}
	f->ultimo = t;
	if (++f->n >= 5 && vetable(ip)) {
		int s = 600 << (f->nivel < 7 ? f->nivel : 7);
		if (s > 86400)
			s = 86400;
		f->hasta = t + s;
		f->nivel++;
		f->n = 0;
		f->desde = t;
		p_apunta("%s: 5 intentos fallidos en 10 minutos: vetada %d s en el cortafuegos (la %d.ª vez)", ip, s, f->nivel);
		veta_nucleo(ip, s);
		if (strchr(ip, ':'))
			red6_vetada(ip, s);
	} else if (f->n >= 5) {
		/* [auditoría M3] desde el propio equipo (127.0.0.1, ::1: cualquier
		 * proceso que hable con PANELD por TCP) o una IP que no se puede
		 * vetar: sin cortafuegos, pero con una espera en el ayudante, que se
		 * dobla (30 s, 1 min... hasta 15 min) */
		int s = 30 << (f->nivel < 5 ? f->nivel : 5);
		f->hasta = t + s;
		f->nivel++;
		f->n = 0;
		f->desde = t;
		p_apunta("%s: 5 intentos fallidos en 10 minutos: espera %d s (desde el propio equipo: sin cortafuegos)", ip, s);
	}
	/* por cuenta: no se bloquea (lo usaría cualquiera para dejar fuera al
	 * administrador); se frena: tras 5 fallos en 10 minutos, una espera que
	 * se dobla (hasta 5 minutos), salvo desde las IP de siempre de la cuenta */
	if (usuario && usuario[0] && nombre_valido(usuario, 23)) {
		snprintf(cu, sizeof cu, "@%s", usuario);
		f = fallo_de(cu, 1);
		if (t - f->desde > 600) {
			f->n = 0;
			f->nivel = 0;
			f->desde = t;
		}
		f->ultimo = t;
		if (++f->n >= 5) {
			int s = 15 << (f->nivel < 4 ? f->nivel : 4);
			f->hasta = t + s;
			f->nivel++;
			p_apunta("«%s»: %d intentos fallidos en 10 minutos: espera %d s (salvo desde sus IP de siempre)", usuario, f->n, s);
		}
	}
}

/* ---- las IP de siempre de cada cuenta (conocidas.txt: «usuario ip») ---- */
static int conocida(const char *usuario, const char *ip)
{
	char r[400], l[200];
	FILE *f;
	int si = 0;
	/* [auditoría M3] 127.0.0.1 y ::1 no son «de siempre» de nadie (son
	 * cualquier proceso del equipo, o un túnel) */
	if (es_local(ip) || !vetable(ip))
		return 0;
	snprintf(r, sizeof r, "%s/conocidas.txt", p_dir_panel());
	f = fopen(r, "re");
	if (!f)
		return 0;
	while (fgets(l, sizeof l, f)) {
		char *e = strchr(l, ' ');
		l[strcspn(l, "\n")] = 0;
		if (e) {
			*e = 0;
			if (!strcmp(l, usuario) && !strcmp(e + 1, ip))
				si = 1;
		}
	}
	fclose(f);
	return si;
}

static void apunta_conocida(const char *usuario, const char *ip)
{
	char r[400], *t;
	size_t n = 0;
	jb j;
	if (es_local(ip) || !vetable(ip) || conocida(usuario, ip))
		return;
	/* [E0-c] leer, añadir y escribir, con el cerrojo de las cuentas: sin él,
	 * esto podía pisar lo que «USUARIOS crea» (cu_olvida) acababa de quitar.
	 * Si no se puede tomar, la IP no se apunta esta vez (avisará otra vez) */
	if (cu_cierra()) {
		p_apunta("las IP de siempre: las cuentas están ocupadas por otra orden; la de «%s» no se apunta esta vez", usuario);
		return;
	}
	snprintf(r, sizeof r, "%s/conocidas.txt", p_dir_panel());
	t = lee_archivo(r, 1 << 20, &n);
	jb_ini(&j);
	if (t) {
		/* (las 200 últimas líneas) */
		size_t i, lin = 0, ini = 0;
		for (i = n; i > 0; i--)
			if (t[i - 1] == '\n' && ++lin > 200) {
				ini = i;
				break;
			}
		jb_pon(&j, t + ini, n - ini);
		free(t);
	}
	jb_fmt(&j, "%s %s\n", usuario, ip);
	if (!j.mal)
		escribe_archivo(r, j.d, j.n, 0600);
	jb_lib(&j);
	cu_abre();
}

/* ---- el 2FA (2fa.txt) ----
 *   cuenta:SECRETO_BASE32:ÚLTIMO_PASO:sal$hash,sal$hash,...
 *   alta:cuenta:HASTA:sal$hash        (un código de alta de la consola) */
struct dosf {
	char usuario[24], secreto[40];
	int64_t ultimo;
	char rec[10][90];
	int nrec;
	char alta[90];
	int64_t alta_hasta;
};
static struct dosf DF[MAX_2FA];
static int n_df;

/* [E0-2, 29/12/2026] «no hay 2fa.txt» no es «no se ha podido leer»: df_mal
 * es 0 si se ha leído entero o no existe, y el errno si existe y no se ha
 * podido leer (o no cabe en la tabla). Con df_mal, guarda_2fa_de NO escribe:
 * antes se escribía el archivo con solo la entrada de quien guardaba, y se
 * perdía el 2FA de todos los demás */
static int df_mal;
static void lee_2fa(void)
{
	char r[400], *t, *l, *q;
	n_df = 0;
	df_mal = 0;
	memset(DF, 0, sizeof DF);
	snprintf(r, sizeof r, "%s/2fa.txt", p_dir_panel());
	errno = 0;
	t = lee_archivo(r, 1 << 20, 0);
	if (!t) {
		if (errno != ENOENT)
			df_mal = errno ? errno : EIO;
		return;
	}
	for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
		char *c[4] = { 0 }, *x = l;
		int k;
		if (l[0] == '#')
			continue;
		for (k = 0; k < 4; k++) {
			c[k] = x;
			x = strchr(x, ':');
			if (!x)
				break;
			*x++ = 0;
		}
		/* (un código de alta lleva en el segundo campo el nombre de la cuenta;
		 * [E0] si lo que hay es un secreto —base32, en mayúsculas y de 32—, es
		 * la línea del 2FA de una cuenta que se llama «alta»: antes no se leía
		 * y esa cuenta no podía tener 2FA) */
		if (!strcmp(c[0], "alta") && k >= 1 && nombre_valido(c[1], 23)) {
			int i;
			struct dosf *d = 0;
			if (k < 3)
				continue;
			for (i = 0; i < n_df; i++)
				if (!strcmp(DF[i].usuario, c[1]))
					d = &DF[i];
			if (!d) {
				if (n_df >= MAX_2FA) {
					df_mal = E2BIG;	/* (no cabe: lo que sigue no se lee, y entonces no se escribe) */
					continue;
				}
				d = &DF[n_df++];
				copia(d->usuario, c[1], sizeof d->usuario);
			}
			d->alta_hasta = atoll(c[2]);
			copia(d->alta, c[3], sizeof d->alta);
			continue;
		}
		if (k < 2 || !nombre_valido(c[0], 23))
			continue;
		{
			int i;
			struct dosf *d = 0;
			for (i = 0; i < n_df; i++)
				if (!strcmp(DF[i].usuario, c[0]))
					d = &DF[i];
			if (!d) {
				if (n_df >= MAX_2FA) {
					df_mal = E2BIG;
					continue;
				}
				d = &DF[n_df++];
				copia(d->usuario, c[0], sizeof d->usuario);
			}
			copia(d->secreto, c[1], sizeof d->secreto);
			d->ultimo = atoll(c[2]);
			if (k >= 3 && c[3]) {
				char *e, *qq;
				for (e = strtok_r(c[3], ",", &qq); e && d->nrec < 10; e = strtok_r(0, ",", &qq))
					copia(d->rec[d->nrec++], e, sizeof d->rec[0]);
			}
		}
	}
	free(t);
}

static int guarda_2fa_todo(void)
{
	char r[400];
	int i, k, x;
	jb j;
	jb_ini(&j);
	jb_txt(&j, "# el 2FA del Panel Hispa (lo escribe el panel; ADMIN PANEL 2fa CUENTA)\n");
	for (i = 0; i < n_df; i++) {
		if (DF[i].secreto[0]) {
			jb_fmt(&j, "%s:%s:%lld:", DF[i].usuario, DF[i].secreto, (long long)DF[i].ultimo);
			for (k = 0; k < DF[i].nrec; k++)
				jb_fmt(&j, "%s%s", k ? "," : "", DF[i].rec[k]);
			jb_txt(&j, "\n");
		}
		if (DF[i].alta[0] && DF[i].alta_hasta > ahora_s())
			jb_fmt(&j, "alta:%s:%lld:%s\n", DF[i].usuario, (long long)DF[i].alta_hasta, DF[i].alta);
	}
	snprintf(r, sizeof r, "%s/2fa.txt", p_dir_panel());
	x = j.mal ? -1 : escribe_archivo(r, j.d, j.n, 0600);
	jb_lib(&j);
	return x;
}

static struct dosf *df_de(const char *usuario, int crea)
{
	int i;
	for (i = 0; i < n_df; i++)
		if (!strcmp(DF[i].usuario, usuario))
			return &DF[i];
	if (!crea || n_df >= MAX_2FA)
		return 0;
	memset(&DF[n_df], 0, sizeof DF[n_df]);
	copia(DF[n_df].usuario, usuario, sizeof DF[n_df].usuario);
	return &DF[n_df++];
}

/* [E0, 29/12/2026] guardar lo de UNA cuenta. 2fa.txt lo escriben el ayudante,
 * la consola (ADMIN PANEL 2fa, la primera entrada guiada, que espera a que se
 * teclee un código) y quien crea cuentas (cu_olvida): antes cada uno escribía
 * el archivo entero como lo leyó, sin cerrojo, y lo de las otras cuentas
 * cambiado mientras tanto (un código de recuperación ya usado, el último paso
 * del TOTP, un alta) volvía atrás. Ahora: con el cerrojo de las cuentas, el
 * archivo leído OTRA VEZ, y en él solo la entrada de *pd como está en memoria.
 * «crea»: 1 si puede no estar (un alta); 0 si tiene que seguir estando (si
 * la han quitado mientras tanto —la cuenta se ha borrado y creado otra vez—,
 * no vuelve). *pd queda apuntando a la entrada de después. 0 o -1 (errno) */
static int no_leido_2fa;	/* (para porque_2fa: el último guardar falló porque 2fa.txt no se pudo leer) */
static int guarda_2fa_de(struct dosf **pd, int crea)
{
	struct dosf mia = **pd, *d;
	int x, e;
	if (cu_cierra() < 0) {
		if (errno == EWOULDBLOCK)
			errno = EBUSY;
		return -1;
	}
	lee_2fa();
	if (df_mal) {
		/* [E0-2] no se ha leído entero: no se escribe (falla cerrado) */
		e = df_mal;
		cu_abre();
		*pd = df_de(mia.usuario, 0);
		crypto_wipe(&mia, sizeof mia);
		no_leido_2fa = 1;
		errno = e;
		return -1;
	}
	no_leido_2fa = 0;
	d = df_de(mia.usuario, crea);
	if (!d) {
		cu_abre();
		lee_2fa();
		*pd = df_de(mia.usuario, 0);
		crypto_wipe(&mia, sizeof mia);
		errno = crea ? ENOSPC : ESTALE;
		return -1;
	}
	*d = mia;
	*pd = d;
	x = guarda_2fa_todo();
	e = errno;
	cu_abre();
	crypto_wipe(&mia, sizeof mia);
	errno = e;
	return x;
}

/* por qué no se ha guardado (lo último de guarda_2fa_de) */
static const char *porque_2fa(void)
{
	static char t[200];
	if (no_leido_2fa) {
		snprintf(t, sizeof t, "el archivo del 2FA (2fa.txt) no se puede leer entero (%s), y así no se escribe: se perdería el de las demás cuentas",
			 errno == EFBIG ? "es demasiado grande o no es un archivo" : errno == E2BIG ? "tiene más cuentas de las que caben" : strerror(errno));
		return t;
	}
	return errno == ESTALE ? "el 2FA de esta cuenta ha cambiado mientras tanto (vuelve a empezar)"
	       : errno == EBUSY ? "las cuentas están ocupadas por otra orden (prueba otra vez en un momento)"
	       : errno == ENOSPC ? "no caben más cuentas con 2FA" : strerror(errno);
}

/* un código de recuperación o de alta: 10 letras sin las que se confunden */
static void codigo_nuevo(char *d)	/* 12: «xxxxx-xxxxx» */
{
	static const char A[] = "abcdefghjkmnpqrstuvwxyz23456789";
	uint8_t b[10];
	int i, k = 0;
	if (azar(b, sizeof b) < 0)
		abort();
	for (i = 0; i < 10; i++) {
		if (i == 5)
			d[k++] = '-';
		d[k++] = A[b[i] % 31];	/* (el sesgo de 256 % 31 es despreciable aquí: 49 bits) */
	}
	d[k] = 0;
}

static void normaliza_codigo(const char *s, char *d, size_t cabe)
{
	size_t k = 0;
	for (; *s && k + 1 < cabe; s++) {
		char c = *s;
		if (c == '-' || c == ' ')
			continue;
		if (c >= 'A' && c <= 'Z')
			c += 32;
		d[k++] = c;
	}
	d[k] = 0;
}

static void hash_codigo(const char *codigo, const uint8_t sal[8], char *d)	/* «salhex$hashhex» */
{
	char n[64];
	uint8_t m[72], h[32];
	size_t nn;
	int i;
	normaliza_codigo(codigo, n, sizeof n);
	nn = strlen(n);
	memcpy(m, sal, 8);
	memcpy(m + 8, n, nn);
	crypto_blake2b(h, 32, m, 8 + nn);
	for (i = 0; i < 8; i++)
		sprintf(d + 2 * i, "%02x", sal[i]);
	d[16] = '$';
	for (i = 0; i < 32; i++)
		sprintf(d + 17 + 2 * i, "%02x", h[i]);
	crypto_wipe(m, sizeof m);
}

static int codigo_vale(const char *codigo, const char *guardado)
{
	uint8_t sal[8];
	char h[90];
	int i;
	if (strlen(guardado) != 81 || guardado[16] != '$')
		return 0;
	for (i = 0; i < 8; i++) {
		unsigned v;
		if (sscanf(guardado + 2 * i, "%2x", &v) != 1)
			return 0;
		sal[i] = (uint8_t)v;
	}
	hash_codigo(codigo, sal, h);
	return iguales_ct(h, guardado);
}

static void codigos_nuevos(struct dosf *d, jb *j)
{
	int i;
	d->nrec = 0;
	jb_clave(j, "codigos");
	jb_abre(j, '[');
	for (i = 0; i < 10; i++) {
		char c[16];
		uint8_t sal[8];
		codigo_nuevo(c);
		if (azar(sal, 8) < 0)
			abort();
		hash_codigo(c, sal, d->rec[d->nrec++]);
		jb_cad(j, c);
	}
	jb_cierra(j, ']');
}

static void uri_otp(const char *usuario, const char *sec, char *d, size_t cabe)
{
	char eq[64];
	if (gethostname(eq, sizeof eq) < 0 || !eq[0])
		copia(eq, "hispa", sizeof eq);
	eq[sizeof eq - 1] = 0;
	{
		size_t i;
		for (i = 0; eq[i]; i++)
			if (!((eq[i] >= 'a' && eq[i] <= 'z') || (eq[i] >= 'A' && eq[i] <= 'Z') || (eq[i] >= '0' && eq[i] <= '9') || eq[i] == '-' || eq[i] == '.'))
				eq[i] = '-';
	}
	snprintf(d, cabe, "otpauth://totp/Panel%%20Hispa%%20%s:%s?secret=%s&issuer=Panel%%20Hispa&algorithm=SHA1&digits=6&period=30", eq, usuario, sec);
}

/* ---- las cuentas ---- */
static char phc_falso[160];

/* 1 buena y de administrador, 0 no (siempre se hace el Argon2id: el tiempo no
 * dice si la cuenta existe) */
static int comprueba_cuenta(const char *usuario, const char *clave, char *visible, size_t cabe)
{
	cu_usuario u[CU_MAX];
	int n = cu_lee(u, CU_MAX), k = -1, r;
	if (n > 0 && nombre_valido(usuario, 23))
		k = cu_busca(u, n, usuario);
	if (k >= 0 && u[k].clave[0]) {
		r = cu_comprueba(clave, u[k].clave) == 1;
		if (visible)
			copia(visible, u[k].visible, cabe);
		return r && u[k].admin;
	}
	cu_comprueba(clave, phc_falso);
	return 0;
}

/* [auditoría B5] ¿sigue siendo una cuenta de administrador, con su 2FA? (si
 * la base de cuentas no se puede leer, se deja como está) */
static int cuenta_sigue(const char *usuario)
{
	cu_usuario u[CU_MAX];
	int n = cu_lee(u, CU_MAX), k;
	struct dosf *d;
	if (n < 0)
		return 1;
	k = cu_busca(u, n, usuario);
	if (k < 0 || !u[k].admin)
		return 0;
	lee_2fa();
	d = df_de(usuario, 0);
	return d && d->secreto[0];
}

/* ---- [E0-c, 29/12/2026] lo que queda a nombre de cuentas que ya no están ----
 * El 2FA (2fa.txt: el secreto TOTP, los códigos de recuperación, un código de
 * alta) y las IP de siempre (conocidas.txt) van por NOMBRE de cuenta. Al
 * borrar una cuenta (o dejar de ser de administrador) se quedaban ahí: otra
 * cuenta hecha después con el mismo nombre heredaba el secreto de la persona
 * de antes (y sus IP libres de la espera), y las viejas llenaban las MAX_2FA.
 * Ahora se quitan (cu_olvida, en cuentas.c), con el mismo cuidado que la
 * revocación de los certificados (ayu_cliente.c, huerfanos): solo con la base
 * de cuentas leída entera y bien, visto en DOS repasos seguidos (cada 10 s:
 * quitar y devolver ADMIN en un momento no quita nada) y, ya con el cerrojo,
 * mirándolo otra vez. Si la cuenta vuelve a ser de administrador más tarde,
 * tiene que dar de alta el 2FA otra vez (como sus certificados: revocados).
 * Y quien crea una cuenta (USUARIOS, ENTRAR) lo quita además en el momento,
 * antes de que exista: sin esperar a ningún repaso y esté o no el panel. */
#define PURGA_MAX 64
static int purga_candidato(char v[][24], int nv, const cu_usuario *u, int n, const char *nombre)
{
	int i, k;
	if (nv >= PURGA_MAX || !nombre_valido(nombre, 23))
		return nv;
	for (i = 0; i < nv; i++)
		if (!strcmp(v[i], nombre))
			return nv;
	k = cu_busca(u, n, nombre);
	if (k >= 0 && u[k].admin)
		return nv;
	copia(v[nv], nombre, 24);
	return nv + 1;
}

static void purga_tic(void)
{
	static int64_t mirado;
	static char vistos[PURGA_MAX][24];	/* los candidatos del repaso de antes */
	static int nvistos;
	char ahora_v[PURGA_MAX][24], r[400], *t, *l, *q;
	int ahora_n = 0, i, j, n;
	cu_usuario u[CU_MAX];
	cu_leida le;
	int64_t ah = ahora_s();
	if (ah - mirado < 10 && ah >= mirado)
		return;
	mirado = ah;
	n = cu_lee_e(u, CU_MAX, &le);
	if (n < 0 || !cu_entera(&le)) {
		nvistos = 0;	/* (se empieza otra vez a contar) */
		return;
	}
	lee_2fa();
	for (i = 0; i < n_df; i++)
		ahora_n = purga_candidato(ahora_v, ahora_n, u, n, DF[i].usuario);
	snprintf(r, sizeof r, "%s/conocidas.txt", p_dir_panel());
	t = lee_archivo(r, 1 << 20, 0);
	if (t) {
		for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
			char *e = strchr(l, ' ');
			if (e) {
				*e = 0;
				ahora_n = purga_candidato(ahora_v, ahora_n, u, n, l);
			}
		}
		free(t);
	}
	for (i = 0; i < ahora_n; i++) {
		int k, x;
		for (j = 0; j < nvistos && strcmp(vistos[j], ahora_v[i]); j++)
			;
		if (j == nvistos)
			continue;
		/* con el cerrojo, la base otra vez: que siga sin estar (o sin ADMIN) */
		if (cu_cierra() < 0)
			break;
		n = cu_lee_e(u, CU_MAX, &le);
		k = n >= 0 && cu_entera(&le) ? cu_busca(u, n, ahora_v[i]) : -2;
		x = k == -2 || (k >= 0 && u[k].admin) ? 0 : cu_olvida(ahora_v[i]);
		cu_abre();
		if (k == -2)
			break;
		if (x > 0)
			p_apunta("«%s» %s: lo que quedaba a su nombre en el panel (el 2FA, sus códigos y sus IP de siempre: %d línea%s), quitado", ahora_v[i],
				 k < 0 ? "ya no existe" : "ya no es de administrador", x, x == 1 ? "" : "s");
		else if (x < 0)
			p_apunta("«%s» %s, pero lo que queda a su nombre en el panel no se ha podido quitar: %s (otra vez en el siguiente repaso)", ahora_v[i],
				 k < 0 ? "ya no existe" : "ya no es de administrador", strerror(errno));
	}
	for (i = 0; i < ahora_n; i++)
		copia(vistos[i], ahora_v[i], 24);
	nvistos = ahora_n;
}

/* ---- entrar ---- */
static struct pend *busca_pend(const char *tok, const char *ip)
{
	int i;
	int64_t t = ahora_s();
	struct pend *r = 0;
	for (i = 0; i < MAX_PEND; i++) {
		if (PEND[i].vivo && PEND[i].hasta < t)
			memset(&PEND[i], 0, sizeof PEND[i]);
		if (PEND[i].vivo && strlen(tok) == 64 && iguales_ct(PEND[i].tok, tok) && !r && !strcmp(PEND[i].ip, ip))
			r = &PEND[i];
	}
	return r;
}

static struct pend *nuevo_pend(const char *usuario, const char *ip)
{
	int i, libre = -1, de_ip = 0, viejo = 0;
	int64_t t = ahora_s();
	for (i = 0; i < MAX_PEND; i++) {
		if (PEND[i].vivo && PEND[i].hasta < t)
			memset(&PEND[i], 0, sizeof PEND[i]);
		if (!PEND[i].vivo) {
			if (libre < 0)
				libre = i;
			continue;
		}
		if (!strcmp(PEND[i].ip, ip))
			de_ip++;
		if (PEND[i].hasta < PEND[viejo].hasta)
			viejo = i;
	}
	if (de_ip >= 3) {
		/* (los de la misma IP: el más viejo de ellos fuera) */
		for (i = 0; i < MAX_PEND; i++)
			if (PEND[i].vivo && !strcmp(PEND[i].ip, ip)) {
				memset(&PEND[i], 0, sizeof PEND[i]);
				libre = i;
				break;
			}
	}
	if (libre < 0)
		libre = viejo;
	memset(&PEND[libre], 0, sizeof PEND[libre]);
	PEND[libre].vivo = 1;
	azar_hex(PEND[libre].tok, 32);
	copia(PEND[libre].usuario, usuario, sizeof PEND[libre].usuario);
	copia(PEND[libre].ip, ip, sizeof PEND[libre].ip);
	PEND[libre].hasta = t + PEND_S;
	return &PEND[libre];
}

/* (mTLS, 28/12/2026) el certificado de cliente al entrar. nginx ya lo ha
 * comprobado (la autoridad del equipo, la lista de revocados, las fechas);
 * aquí, por si acaso y con lo que nginx no sabe: que sea de esta cuenta
 * (anamaria.movil solo vale para anamaria), que esté en la lista de lo
 * emitido aquí y sin revocar (aunque la lista que tiene nginx sea de antes), y
 * que, si el modo lo pide, venga. 1 sigue; 0 no (r dice por qué) */
static int cliente_vale(pet *p, resp *r, const char *usuario)
{
	ayudante_ajustes_al_dia();
	if (p->cli_serie[0]) {
		if (!cliente_vale_serie(p->cli_serie)) {
			cuenta_fallo(p->ip, 0);
			p_apunta("entrada con un certificado de cliente que ya no vale (serie %s, «%s.%s») desde %s: no", p->cli_serie, p->cli_cuenta, p->cli_aparato, p->ip);
			r_mal(r, "Ese certificado de cliente ya no vale (revocado o caducado). Pide otro al administrador (ADMIN PANEL cliente nuevo).");
			return 0;
		}
		if (strcmp(p->cli_cuenta, usuario)) {
			cuenta_fallo(p->ip, 0);
			p_apunta("entrada como «%s» con el certificado de «%s» (serie %s) desde %s: no", nombre_valido(usuario, 23) ? usuario : "?", p->cli_cuenta, p->cli_serie, p->ip);
			r_mal(r, "Este certificado de cliente es de la cuenta «%s»: con él solo se entra como «%s».", p->cli_cuenta, p->cli_cuenta);
			return 0;
		}
		return 1;
	}
	if (cliente_hace_falta(p->ip)) {
		p_apunta("entrada sin certificado de cliente desde %s, con el modo «%s»: no (¿el nginx del panel no lo pide?)", p->ip, aj_cliente);
		r_mal(r, "Para entrar en este panel hace falta el certificado de cliente (instalado en el navegador).");
		return 0;
	}
	return 1;
}

static void da_sesion(pet *p, resp *r, const char *usuario)
{
	struct sesion *s = nueva_ses(usuario, p->ip, p->nav);
	copia(r->galleta, s->tok, sizeof r->galleta);
	jb_kc(&r->j, "usuario", usuario);
	jb_kc(&r->j, "csrf", s->csrf);
	apunta_conocida(usuario, p->ip);
	p->s = s;
	if (p->cli_serie[0]) {
		copia(s->serie, p->cli_serie, sizeof s->serie);
		snprintf(s->cn, sizeof s->cn, "%s.%s", p->cli_cuenta, p->cli_aparato);
		auditoria(p, "entra (sesión %s, con el certificado de cliente «%s», serie %s)", s->id, s->cn, s->serie);
	} else
		auditoria(p, "entra (sesión %s%s)", s->id, strcmp(aj_cliente, "apagado") ? ", sin certificado de cliente: por el túnel" : "");
}

/* (mTLS) cada petición con sesión: con el mismo certificado con el que entró
 * (o ninguno, si entró sin él y ahora no hace falta), y que siga valiendo */
static int ses_cliente_sigue(const pet *p, char *por, size_t cabe)
{
	const struct sesion *s = p->s;
	ayudante_ajustes_al_dia();
	if (strcmp(s->serie, p->cli_serie)) {
		snprintf(por, cabe, "la petición llega con otro certificado de cliente (o sin el de la sesión)");
		return 0;
	}
	if (s->serie[0] && !cliente_vale_serie(s->serie)) {
		snprintf(por, cabe, "su certificado de cliente ya no vale (revocado o caducado)");
		return 0;
	}
	if (!s->serie[0] && cliente_hace_falta(p->ip)) {
		snprintf(por, cabe, "ahora hace falta el certificado de cliente (modo «%s»)", aj_cliente);
		return 0;
	}
	return 1;
}

static void a_entra(pet *p, resp *r)
{
	const char *u = arg(p, "usuario"), *c = arg(p, "clave");
	char cu[64];
	struct fallo *f;
	struct dosf *d;
	struct pend *pe;
	int64_t t = ahora_s();
	int v = vetada(p->ip);
	if (v) {
		r_mal(r, "Esta dirección está bloqueada por intentos fallidos: prueba dentro de %d minutos.", (v + 59) / 60);
		return;
	}
	if (!cliente_vale(p, r, u))
		return;
	snprintf(cu, sizeof cu, "@%s", u);
	f = nombre_valido(u, 23) ? fallo_de(cu, 0) : 0;
	if (f && f->hasta > t && !conocida(u, p->ip)) {
		cuenta_fallo(p->ip, 0);		/* (para la IP sí cuenta) */
		r_mal(r, "Demasiados intentos fallidos con esta cuenta: espera %d segundos.", (int)(f->hasta - t));
		return;
	}
	if (!u[0] || !c[0] || strlen(c) > 256 || !comprueba_cuenta(u, c, 0, 0)) {
		cuenta_fallo(p->ip, u);
		p_apunta("entrada fallida (contraseña) de «%s» desde %s", nombre_valido(u, 23) ? u : "?", p->ip);
		r_mal(r, "El usuario o la contraseña no valen (tiene que ser una cuenta de administrador).");
		return;
	}
	lee_2fa();
	d = df_de(u, 0);
	pe = nuevo_pend(u, p->ip);
	copia(pe->serie, p->cli_serie, sizeof pe->serie);
	jb_kc(&r->j, "pend", pe->tok);
	if (d && d->secreto[0]) {
		jb_kc(&r->j, "paso", "2fa");
		r_bien(r, "Ahora, el código de 6 cifras de tu aplicación (o uno de recuperación).");
		return;
	}
	/* sin 2FA: darse de alta (según alta_web) */
	pe->alta = 1;
	if (azar(pe->secreto, sizeof pe->secreto) < 0)
		abort();
	if (!strcmp(aj_alta, "no")) {
		memset(pe, 0, sizeof *pe);
		jb_lib(&r->j);
		jb_ini(&r->j);
		r_mal(r, "Esta cuenta aún no tiene el segundo paso (2FA). Dalo de alta en la consola del servidor: ADMIN PANEL 2fa %s", u);
		return;
	}
	if (!strcmp(aj_alta, "codigo")) {
		jb_kc(&r->j, "paso", "alta-codigo");
		r_bien(r, "Esta cuenta aún no tiene el segundo paso. Escribe el código de alta que da la consola del servidor (ADMIN PANEL alta %s).", u);
		return;
	}
	pe->revelado = 1;
	{
		char sec[40], uri[300];
		base32_cod(pe->secreto, sizeof pe->secreto, sec, sizeof sec);
		uri_otp(u, sec, uri, sizeof uri);
		jb_kc(&r->j, "paso", "alta");
		jb_kc(&r->j, "secreto", sec);
		jb_kc(&r->j, "uri", uri);
	}
	r_bien(r, "Da de alta el segundo paso: lee el código QR con la aplicación y escribe el código que te dé.");
}

static void a_alta_2fa(pet *p, resp *r)
{
	struct pend *pe = busca_pend(arg(p, "pend"), p->ip);
	struct dosf *d;
	if (!pe || !pe->alta || strcmp(pe->serie, p->cli_serie)) {
		r_mal(r, "Ha pasado demasiado tiempo: vuelve a empezar.");
		return;
	}
	if (!cliente_vale(p, r, pe->usuario)) {
		memset(pe, 0, sizeof *pe);
		return;
	}
	lee_2fa();
	d = df_de(pe->usuario, 0);
	if (!d || !d->alta[0] || d->alta_hasta < ahora_s() || !codigo_vale(arg(p, "codigo"), d->alta)) {
		cuenta_fallo(p->ip, pe->usuario);
		if (++pe->intentos >= 5)
			memset(pe, 0, sizeof *pe);
		r_mal(r, "Ese código de alta no vale (ya se ha usado, o ha caducado: dura 15 minutos). Pide otro en la consola: ADMIN PANEL alta CUENTA.");
		return;
	}
	/* de un solo uso: se borra ya (si luego no se acaba, hace falta otro) */
	d->alta[0] = 0;
	d->alta_hasta = 0;
	if (guarda_2fa_de(&d, 0) < 0) {
		r_mal(r, "No se puede guardar el 2FA: %s", porque_2fa());
		return;
	}
	p_apunta("«%s»: el código de alta del 2FA, usado (desde %s)", pe->usuario, p->ip);
	pe->revelado = 1;
	pe->hasta = ahora_s() + PEND_S;
	{
		char sec[40], uri[300];
		base32_cod(pe->secreto, sizeof pe->secreto, sec, sizeof sec);
		uri_otp(pe->usuario, sec, uri, sizeof uri);
		jb_kc(&r->j, "paso", "alta");
		/* (07/12/2026) el mismo «pend», otra vez: la página lo toma de esta
		 * respuesta para el paso siguiente; sin él, el navegador mandaba
		 * «undefined» y el alta por la web acababa en «Ha pasado demasiado
		 * tiempo» (la prueba de Python reutilizaba el de antes y no lo veía) */
		jb_kc(&r->j, "pend", pe->tok);
		jb_kc(&r->j, "secreto", sec);
		jb_kc(&r->j, "uri", uri);
	}
	r_bien(r, "Lee el código QR con la aplicación (o escribe el secreto) y escribe el código que te dé.");
}

static void a_entra_2fa(pet *p, resp *r)
{
	struct pend *pe = busca_pend(arg(p, "pend"), p->ip);
	const char *c = arg(p, "codigo");
	struct dosf *d;
	char usuario[24];
	int64_t paso;
	int v = vetada(p->ip);
	if (v) {
		r_mal(r, "Esta dirección está bloqueada por intentos fallidos: prueba dentro de %d minutos.", (v + 59) / 60);
		return;
	}
	if (!pe || strcmp(pe->serie, p->cli_serie)) {
		/* (mTLS) el segundo paso, con el mismo certificado que el primero */
		r_mal(r, "Ha pasado demasiado tiempo: vuelve a empezar.");
		return;
	}
	if (!cliente_vale(p, r, pe->usuario)) {
		memset(pe, 0, sizeof *pe);
		return;
	}
	copia(usuario, pe->usuario, sizeof usuario);
	lee_2fa();
	if (pe->alta) {
		uint8_t viejo[20];
		if (!pe->revelado || (paso = totp_comprueba(pe->secreto, sizeof pe->secreto, c, ahora_s(), -1)) < 0) {
			cuenta_fallo(p->ip, usuario);
			if (++pe->intentos >= 5)
				memset(pe, 0, sizeof *pe);
			r_mal(r, "Ese código no vale. Mira que la hora del móvil esté bien y escribe el que salga ahora.");
			return;
		}
		d = df_de(usuario, 1);
		if (!d) {
			r_mal(r, "No caben más cuentas con 2FA.");
			return;
		}
		memcpy(viejo, pe->secreto, 20);
		base32_cod(pe->secreto, 20, d->secreto, sizeof d->secreto);
		crypto_wipe(viejo, sizeof viejo);
		d->ultimo = paso;
		d->alta[0] = 0;
		d->alta_hasta = 0;
		codigos_nuevos(d, &r->j);
		memset(pe, 0, sizeof *pe);
		if (guarda_2fa_de(&d, 1) < 0) {
			jb_lib(&r->j);
			jb_ini(&r->j);
			r_mal(r, "No se puede guardar el 2FA: %s", porque_2fa());
			lee_2fa();
			return;
		}
		p_apunta("«%s»: el 2FA, dado de alta (desde %s)", usuario, p->ip);
		da_sesion(p, r, usuario);
		r_bien(r, "Hecho. Guarda estos 10 códigos de recuperación en un sitio seguro: cada uno vale una vez, si pierdes el móvil.");
		return;
	}
	d = df_de(usuario, 0);
	if (!d || !d->secreto[0]) {
		r_mal(r, "Esta cuenta no tiene 2FA: vuelve a empezar.");
		return;
	}
	{
		uint8_t k[40];
		int nk = base32_dec(d->secreto, k, sizeof k), i, rec = -1;
		paso = nk > 0 ? totp_comprueba(k, nk, c, ahora_s(), d->ultimo) : -1;
		crypto_wipe(k, sizeof k);
		if (paso < 0 && strlen(c) >= 10 && strlen(c) <= 16)
			for (i = 0; i < d->nrec; i++)
				if (codigo_vale(c, d->rec[i]) && rec < 0)
					rec = i;
		if (paso < 0 && rec < 0) {
			cuenta_fallo(p->ip, usuario);
			if (++pe->intentos >= 5)
				memset(pe, 0, sizeof *pe);
			p_apunta("entrada fallida (2FA) de «%s» desde %s", usuario, p->ip);
			r_mal(r, "Ese código no vale (o ya se ha usado). Espera al siguiente y escríbelo.");
			return;
		}
		/* lo usado, guardado antes de dar la sesión (no vale otra vez) */
		if (paso >= 0)
			d->ultimo = paso;
		else {
			memmove(d->rec[rec], d->rec[rec + 1], (size_t)(d->nrec - rec - 1) * sizeof d->rec[0]);
			d->nrec--;
		}
		if (guarda_2fa_de(&d, 0) < 0) {
			r_mal(r, "No se puede guardar el 2FA: %s", porque_2fa());
			lee_2fa();
			return;
		}
		memset(pe, 0, sizeof *pe);
		da_sesion(p, r, usuario);
		if (rec >= 0) {
			jb_kn(&r->j, "quedan", d->nrec);
			p_apunta("«%s»: entra con un código de recuperación (quedan %d)", usuario, d->nrec);
			r_bien(r, "Has entrado con un código de recuperación: te quedan %d. Si has perdido el móvil, da de alta el 2FA otra vez: en la consola del servidor, ADMIN PANEL 2fa TU-CUENTA.", d->nrec);
		} else
			r_bien(r, "Bienvenido.");
	}
}

/* ---- la sesión ---- */
static void a_sesion(pet *p, resp *r)
{
	int64_t t = ahora_s(), f = p->s->t2fa + FRESCO_S - t;
	char vis[64] = "";
	cu_usuario u[CU_MAX];
	int n = cu_lee(u, CU_MAX), k = n > 0 ? cu_busca(u, n, p->s->usuario) : -1;
	if (k >= 0)
		copia(vis, u[k].visible, sizeof vis);
	jb_kc(&r->j, "usuario", p->s->usuario);
	jb_kc(&r->j, "visible", vis[0] ? vis : p->s->usuario);
	jb_kc(&r->j, "csrf", p->s->csrf);
	jb_kc(&r->j, "id", p->s->id);
	jb_kn(&r->j, "fresco", f > 0 ? f : 0);
	jb_kn(&r->j, "caduca_min", aj_sesion_min);
	{
		char eq[64] = "";
		gethostname(eq, sizeof eq);
		eq[sizeof eq - 1] = 0;
		jb_kc(&r->j, "equipo", eq);
	}
	r_bien(r, "");
}

/* (PV-5) el nginx del panel lo pregunta ANTES de leer el cuerpo de una
 * subida (auth_request): con sesión y CSRF (lo mira el despachador); si no,
 * nginx contesta sin leer los 33 MB. (El 2FA reciente de importar lo sigue
 * mirando «importa»: la página espera su «2fa» para pedir el código) */
static void a_puede_subir(pet *p, resp *r)
{
	const char *para = arg(p, "para");
	if (!para || (strcmp(para, "archivo-sube") && strcmp(para, "importa"))) {
		r_mal(r, "¿Subir qué?");
		return;
	}
	r_bien(r, "");
}

static void a_sal(pet *p, resp *r)
{
	auditoria(p, "sale (sesión %s)", p->s->id);
	ses_borra(p->s, "sale");
	p->s = 0;
	r_bien(r, "Has salido.");
}

static void a_sesiones(pet *p, resp *r)
{
	int i;
	int64_t t = ahora_s();
	jb_clave(&r->j, "sesiones");
	jb_abre(&r->j, '[');
	for (i = 0; i < MAX_SES; i++) {
		struct sesion *s = &SES[i];
		if (!s->vivo || t - s->usada > aj_sesion_min * 60)
			continue;
		jb_abre(&r->j, '{');
		jb_kc(&r->j, "id", s->id);
		jb_kc(&r->j, "usuario", s->usuario);
		jb_kc(&r->j, "ip", s->ip);
		jb_kc(&r->j, "navegador", s->nav);
		jb_kc(&r->j, "certificado", s->cn);
		jb_kn(&r->j, "desde", s->creada);
		jb_kn(&r->j, "usada", s->usada);
		jb_kn(&r->j, "esta", s == p->s);
		jb_cierra(&r->j, '}');
	}
	jb_cierra(&r->j, ']');
	r_bien(r, "");
}

static void a_cierra_sesion(pet *p, resp *r)
{
	const char *id = arg(p, "id");
	int i, n = 0;
	for (i = 0; i < MAX_SES; i++) {
		struct sesion *s = &SES[i];
		if (!s->vivo || s == p->s)
			continue;
		if ((!strcmp(id, "todas") && !strcmp(s->usuario, p->s->usuario)) || !strcmp(s->id, id)) {
			ses_borra(s, "la ha cerrado otra sesión");
			n++;
		}
	}
	auditoria(p, "cierra %d sesiones (%s)", n, id);
	r_bien(r, n ? "Cerradas: %d." : "No había ninguna así.", n);
}

static void a_reconfirma(pet *p, resp *r)
{
	struct dosf *d;
	uint8_t k[40];
	int nk, v = vetada(p->ip);
	int64_t paso;
	if (v) {
		r_mal(r, "Esta dirección está bloqueada por intentos fallidos: prueba dentro de %d minutos.", (v + 59) / 60);
		return;
	}
	lee_2fa();
	d = df_de(p->s->usuario, 0);
	if (!d || !d->secreto[0]) {
		r_mal(r, "Tu cuenta no tiene 2FA.");
		return;
	}
	nk = base32_dec(d->secreto, k, sizeof k);
	paso = nk > 0 ? totp_comprueba(k, nk, arg(p, "codigo"), ahora_s(), d->ultimo) : -1;
	crypto_wipe(k, sizeof k);
	if (paso < 0) {
		cuenta_fallo(p->ip, p->s->usuario);
		/* [auditoría M4] con 5 códigos malos, la sesión se cierra: para
		 * seguir hace falta entrar otra vez (contraseña y 2FA) */
		if (++p->s->fallos2fa >= 5) {
			auditoria(p, "5 códigos malos al confirmar: la sesión %s se cierra", p->s->id);
			ses_borra(p->s, "5 códigos malos al confirmar");
			p->s = 0;
			r->estado = "entra";
			copia(r->texto, "Demasiados códigos malos: la sesión se ha cerrado. Vuelve a entrar.", sizeof r->texto);
			return;
		}
		r_mal(r, "Ese código no vale (o ya se ha usado). Espera al siguiente.");
		return;
	}
	p->s->fallos2fa = 0;
	d->ultimo = paso;
	guarda_2fa_de(&d, 0);
	p->s->t2fa = ahora_s();
	r_bien(r, "Confirmado: durante 10 minutos puedes hacer lo delicado.");
}

/* [E0, 29/12/2026] la contraseña nueva de una cuenta, en la base leída otra
 * vez con el cerrojo (cu_cambia, cuentas.h): antes se escribía la base entera
 * tal como se leyó antes del Argon2id, sin cerrojo frente a USUARIOS */
struct pon_clave {
	const char *cuenta;
	char phc[160];
};

static int pon_clave(cu_usuario *u, int *n, void *dato)
{
	struct pon_clave *c = dato;
	int k = cu_busca(u, *n, c->cuenta);
	if (k < 0)
		return 1;
	copia(u[k].clave, c->phc, sizeof u[k].clave);
	return 0;
}

/* cambiar la contraseña: la de ahora, la nueva dos veces, y el 2FA reciente */
static void a_clave(pet *p, resp *r)
{
	const char *vieja = arg(p, "actual"), *n1 = arg(p, "nueva"), *n2 = arg(p, "otra");
	struct pon_clave c;
	int x;
	if (!comprueba_cuenta(p->s->usuario, vieja, 0, 0)) {
		cuenta_fallo(p->ip, p->s->usuario);
		r_mal(r, "La contraseña de ahora no es esa.");
		return;
	}
	if (strcmp(n1, n2)) {
		r_mal(r, "Las dos contraseñas nuevas no son iguales.");
		return;
	}
	if (strlen(n1) < 8 || strlen(n1) > 256) {
		r_mal(r, "La contraseña nueva tiene que tener 8 letras o más.");
		return;
	}
	/* (el Argon2id, uno o dos segundos, antes y sin el cerrojo) */
	c.cuenta = p->s->usuario;
	if (cu_hash(n1, c.phc, sizeof c.phc) < 0) {
		r_mal(r, "No se puede guardar: %s", strerror(errno));
		return;
	}
	x = cu_cambia(pon_clave, &c);
	if (x) {
		r_mal(r, "No se puede guardar: %s", x == 1 ? "la cuenta ya no está" : cu_porque(x));
		return;
	}
	cierra_ses_de(p->s->usuario, p->s, "la contraseña ha cambiado");
	/* (y las terminales de esta sesión también: la galleta podía ser robada) */
	term_mata_de(p->s, "la contraseña ha cambiado");
	auditoria(p, "cambia su contraseña (las otras sesiones de la cuenta, cerradas)");
	r_bien(r, "Contraseña cambiada. Las otras sesiones de tu cuenta se han cerrado.");
}

static void a_codigos(pet *p, resp *r)
{
	struct dosf *d;
	lee_2fa();
	d = df_de(p->s->usuario, 0);
	if (!d || !d->secreto[0]) {
		r_mal(r, "Tu cuenta no tiene 2FA.");
		return;
	}
	codigos_nuevos(d, &r->j);
	if (guarda_2fa_de(&d, 0) < 0) {
		r_mal(r, "No se puede guardar: %s", porque_2fa());
		return;
	}
	auditoria(p, "códigos de recuperación nuevos");
	r_bien(r, "Códigos nuevos (los de antes ya no valen). Guárdalos bien.");
}

static void a_dosf(pet *p, resp *r)
{
	struct dosf *d;
	lee_2fa();
	d = df_de(p->s->usuario, 0);
	jb_kn(&r->j, "codigos", d ? d->nrec : 0);
	jb_kc(&r->j, "alta_web", aj_alta);
	jb_kc(&r->j, "desde", aj_desde);
	jb_kn(&r->j, "puerto", aj_puerto);
	jb_kn(&r->j, "sesion_min", aj_sesion_min);
	{
		char h[100], *t;
		t = lee_archivo(panel_cert(), 1 << 20, 0);
		if (t && huella_pem(t, h, sizeof h) == 0)
			jb_kc(&r->j, "huella", h);
		free(t);
	}
	r_bien(r, "");
}

/* los ajustes: solo por Tailscale (y abrir el puerto así en el cortafuegos), la caducidad */
static void a_ajustes(pet *p, resp *r)
{
	const char *d = arg(p, "desde"), *m = arg(p, "sesion_min");
	char vieja[8];
	copia(vieja, aj_desde, sizeof vieja);
	if (d[0] && !desde_valido(d)) {
		r_mal(r, "«desde» tiene que ser tunel, local o todos.");
		return;
	}
	if (m[0] && (atoi(m) < 5 || atoi(m) > 720)) {
		r_mal(r, "La caducidad, de 5 a 720 minutos.");
		return;
	}
	if (d[0])
		copia(aj_desde, d, sizeof aj_desde);
	if (m[0])
		aj_sesion_min = atoi(m);
	if (guarda_ajustes() < 0) {
		r_mal(r, "No se puede guardar: %s", strerror(errno));
		return;
	}
	auditoria(p, "ajustes: desde=%s sesion_min=%d", aj_desde, aj_sesion_min);
	/* el puerto del panel en el cortafuegos, con lo nuevo */
	if (strcmp(vieja, aj_desde)) {
		asegura_puerto(0);
		r_bien(r, "Guardado. El panel (puerto %d) ahora se ve %s.", aj_puerto,
		       !strcmp(aj_desde, "todos") ? "DESDE INTERNET (cualquiera puede intentar entrar: con contraseña y 2FA)"
		       : !strcmp(aj_desde, "local") ? "solo desde la red de casa (y en el propio equipo; desde Internet, no)"
						     : "solo por Tailscale o WireGuard (y en el propio equipo)");
		return;
	}
	r_bien(r, "Guardado.");
}

/* ---- apagar y reiniciar el equipo ----
 * Como «SERVICIO apagar|reiniciar-equipo»: se le dice al núcleo
 * (/dev/energia: «apagar» o «reiniciar»), que para los servicios en orden y
 * luego el equipo. [fase 3] Antes se le pedía al control del gestor, que no
 * sabe de eso («falta el nombre del servicio»): ni el botón del Panel ni el
 * reinicio del final de la primera entrada hacían nada. */
int equipo_energia(const char *q, char *d, size_t cabe)
{
	const char *que = !strcmp(q, "apagar") ? "apagar" : "reiniciar";
	const char *ru = p_prueba() ? p_env("HISPA_PANEL_ENERGIA") : "/dev/energia";
	int f;
	if (!ru || !ru[0]) {
		snprintf(d, cabe, "en las pruebas, sin HISPA_PANEL_ENERGIA no se apaga nada");
		return -1;
	}
	f = open(ru, O_WRONLY | O_CLOEXEC | (p_prueba() ? O_CREAT | O_TRUNC : 0), 0600);
	if (f < 0 || write(f, que, strlen(que)) < 0) {
		snprintf(d, cabe, "%s: %s", ru, strerror(errno));
		if (f >= 0)
			close(f);
		return -1;
	}
	close(f);
	if (cabe)
		d[0] = 0;
	return 0;
}

static void a_equipo(pet *p, resp *r)
{
	const char *q = arg(p, "que");
	char d[300];
	if (strcmp(q, "apagar") && strcmp(q, "reiniciar-equipo")) {
		r_mal(r, "¿Apagar o reiniciar?");
		return;
	}
	auditoria(p, "%s el equipo", q);
	if (equipo_energia(q, d, sizeof d) != 0) {
		r_mal(r, "No se puede: %s", d);
		return;
	}
	r_bien(r, "%s", !strcmp(q, "apagar") ? "El equipo se apaga (los servicios, en orden)." : "El equipo se reinicia.");
}

/* ---- ejecutar ---- */
const char *prog(const char *nombre)
{
	static char r[4][400];
	static int k;
	k = (k + 1) % 4;
	snprintf(r[k], sizeof r[k], "%s%s%s", p_progs(), p_progs()[strlen(p_progs()) - 1] == '/' ? "" : "/", nombre);
	return r[k];
}

int hay_prog(const char *nombre)
{
	return access(prog(nombre), X_OK) == 0;
}

static void baja_usuario(uid_t uid)
{
	if (p_prueba() || uid == 0)
		return;
	if (setgroups(0, 0) < 0 || setresgid(uid, uid, uid) < 0 || setresuid(uid, uid, uid) < 0)
		_exit(126);
	if (setresuid(0, 0, 0) == 0 || geteuid() == 0)
		_exit(126);	/* (no puede volver a uid 0) */
	prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
}

static void cierra_resto(int menos)
{
	int fd;
	for (fd = 3; fd < 256; fd++)
		if (fd != menos)
			close(fd);
}

static void entorno_de(uid_t uid, char **env, char b[6][200])
{
	snprintf(b[0], 200, "PATH=%s", p_progs());
	snprintf(b[1], 200, "HOME=%s", uid == UID_WEB ? "/casa/.servicios/nginx" : uid == UID_DATOS ? "/casa/.servicios/mariadb" : "/casa/.hispa/panel");
	snprintf(b[2], 200, "TZ=%s", getenv("TZ") ? getenv("TZ") : "Europe/Madrid");
	snprintf(b[3], 200, "HISPA_EDICION=servidor");
	snprintf(b[4], 200, "LANG=es_ES.UTF-8");
	env[0] = b[0];
	env[1] = b[1];
	env[2] = b[2];
	env[3] = b[3];
	env[4] = b[4];
	env[5] = 0;
}

int ejecuta(const char *const *argv, uid_t uid, const char *carpeta, char *sal, size_t cabe, int plazo_s)
{
	int t[2], e = -1;
	size_t k = 0;
	pid_t h;
	int64_t fin = ahora_mono_ms() + (int64_t)plazo_s * 1000;
	if (cabe)
		sal[0] = 0;
	if (pipe2(t, O_CLOEXEC) < 0)
		return -1;
	h = fork();
	if (h < 0) {
		close(t[0]);
		close(t[1]);
		return -1;
	}
	if (h == 0) {
		char *env[6], b[6][200];
		int nul = open("/dev/null", O_RDONLY);
		setpgid(0, 0);
		signal(SIGPIPE, SIG_DFL);
		signal(SIGCHLD, SIG_DFL);
		if (nul >= 0)
			dup2(nul, 0);
		dup2(t[1], 1);
		dup2(t[1], 2);
		cierra_resto(-1);
		baja_usuario(uid);
		if (carpeta && chdir(carpeta) < 0 && (!p_prueba() || chdir("/") < 0))
			_exit(126);
		entorno_de(uid, env, b);
		execve(argv[0], (char *const *)argv, env);
		fprintf(stderr, "no se puede ejecutar %s: %s\n", argv[0], strerror(errno));
		_exit(127);
	}
	close(t[1]);
	for (;;) {
		struct pollfd q = { t[0], POLLIN, 0 };
		int64_t falta = fin - ahora_mono_ms();
		char b[4096];
		ssize_t n;
		if (falta <= 0) {
			if (h > 1)
				kill(-h, SIGKILL);
			if (cabe && k + 40 < cabe)
				k += snprintf(sal + k, cabe - k, "\n(no acaba en %d s: parado)", plazo_s);
			break;
		}
		if (poll(&q, 1, (int)falta) <= 0)
			continue;
		n = read(t[0], b, sizeof b);
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			break;
		if (cabe && k + 1 < cabe) {
			size_t m = (size_t)n < cabe - 1 - k ? (size_t)n : cabe - 1 - k;
			memcpy(sal + k, b, m);
			k += m;
			sal[k] = 0;
		}
	}
	close(t[0]);
	{
		int st;
		while (waitpid(h, &st, 0) < 0 && errno == EINTR)
			;
		e = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
	}
	return e;
}

/* la carpeta de un servicio (/casa/.servicios/NOMBRE), como la hace el gestor:
 * 0700 y, para el núcleo, de su uid (la llamada 640, op 4; en Linux, chown).
 * Para «web» (nginx y acme.sh): así las webs se pueden preparar antes de
 * instalar nginx */
int carpeta_servicio(const char *nombre, uid_t uid)
{
	char d[400];
	struct stat st;
	snprintf(d, sizeof d, "%s/.servicios", p_casa());
	mkdir(d, 0755);
	snprintf(d, sizeof d, "%s/.servicios/%s", p_casa(), nombre);
	if (p_prueba())
		return mkdir(d, 0700) < 0 && errno != EEXIST ? -1 : 0;
	if (lstat(d, &st) == 0 && S_ISDIR(st.st_mode) && st.st_uid == uid)
		return 0;
	if (mkdir(d, 0700) < 0 && errno != EEXIST)
		return -1;
	if (syscall(640, 4L, (long)d, (long)uid) < 0 && chown(d, uid, uid) < 0)
		return -1;
	snprintf(d, sizeof d, "%s/.servicios/%s/tmp", p_casa(), nombre);
	if (mkdir(d, 0700) == 0 && geteuid() == 0)
		(void)!chown(d, uid, uid);
	return 0;
}

int en_hijo(uid_t uid, int (*fn)(void *a, jb *sal, char *err, size_t cabe), void *a, jb *sal, char *err, size_t cabe)
{
	int t[2], r = -1;
	pid_t h;
	msg m;
	if (uid == UID_WEB)
		carpeta_servicio("nginx", UID_WEB);
	if (pipe2(t, O_CLOEXEC) < 0) {
		snprintf(err, cabe, "%s", strerror(errno));
		return -1;
	}
	h = fork();
	if (h < 0) {
		snprintf(err, cabe, "%s", strerror(errno));
		close(t[0]);
		close(t[1]);
		return -1;
	}
	if (h == 0) {
		jb s;
		char e[600] = "", cod[16];
		const char *v[3];
		uint32_t l[3];
		int c;
		close(t[0]);
		signal(SIGPIPE, SIG_DFL);
		/* [auditoría M5] el hijo no se lleva nada del ayudante: ni sus
		 * descriptores (el socket donde escucha, la conexión de PANELD), ni
		 * las sesiones, los códigos del 2FA o lo pendiente de entrar; no se
		 * deja mirar (dumpable 0) y tiene un tope de CPU */
		cierra_resto(t[1]);
		crypto_wipe(SES, sizeof SES);
		crypto_wipe(PEND, sizeof PEND);
		crypto_wipe(DF, sizeof DF);
		crypto_wipe(phc_falso, sizeof phc_falso);
		{
			struct rlimit rl = { 120, 120 };
			setrlimit(RLIMIT_CPU, &rl);
		}
		baja_usuario(uid);
		prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);
		umask(022);
		jb_ini(&s);
		c = fn(a, &s, e, sizeof e);
		snprintf(cod, sizeof cod, "%d", c);
		v[0] = cod;
		l[0] = strlen(cod);
		v[1] = e;
		l[1] = strlen(e);
		v[2] = s.d ? s.d : "";
		l[2] = (uint32_t)s.n;
		msg_manda(t[1], 3, v, l);
		_exit(0);
	}
	close(t[1]);
	if (msg_lee(t[0], &m, PANEL_MAX_MSG, 120000) == 0 && m.n == 3) {
		r = atoi(m.v[0]);
		snprintf(err, cabe, "%s", m.v[1]);
		jb_pon(sal, m.v[2], m.l[2]);
		msg_lib(&m);
	} else
		snprintf(err, cabe, "el proceso hijo no ha contestado");
	close(t[0]);
	{
		int st;
		while (waitpid(h, &st, 0) < 0 && errno == EINTR)
			;
	}
	return r;
}

/* ---- el gestor de servicios ---- */
int gestor(const char *linea, char *d, size_t cabe)
{
	char ruta[400], b[65536];
	const char *e = p_env("HISPA_SERV_CONTROL");
	struct sockaddr_un a;
	struct ucred u;
	socklen_t lu = sizeof u;
	int fd, k = 0, r = -1;
	int64_t fin = ahora_mono_ms() + 10000;
	if (e && e[0])
		copia(ruta, e, sizeof ruta);
	else
		snprintf(ruta, sizeof ruta, "%s/.hispa/servicios/control", p_casa());
	if (cabe)
		d[0] = 0;
	fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return -1;
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	copia(a.sun_path, ruta, sizeof a.sun_path);
	if (connect(fd, (struct sockaddr *)&a, sizeof a) < 0) {
		snprintf(d, cabe, "el gestor de servicios no contesta (%s)", strerror(errno));
		close(fd);
		return -1;
	}
	if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &u, &lu) < 0 || (u.uid != 0 && !p_prueba())) {
		snprintf(d, cabe, "el que contesta no es el gestor");
		close(fd);
		return -1;
	}
	{
		char l[300];
		int n = snprintf(l, sizeof l, "%s\n", linea);
		if (escribe_todo(fd, l, n) < 0) {
			close(fd);
			return -1;
		}
	}
	for (;;) {
		struct pollfd q = { fd, POLLIN, 0 };
		int64_t falta = fin - ahora_mono_ms();
		ssize_t n;
		if (falta <= 0 || k >= (int)sizeof b - 1)
			break;
		if (poll(&q, 1, (int)falta) <= 0)
			continue;
		n = read(fd, b + k, sizeof b - 1 - k);
		if (n <= 0)
			break;
		k += n;
	}
	close(fd);
	b[k] = 0;
	if (!strncmp(b, "BIEN", 4)) {
		const char *x = b + 4;
		r = 0;
		if (*x == ' ')
			x++;
		else if (*x == '\n')
			x++;
		copia(d, x, cabe);
	} else if (!strncmp(b, "MAL", 3)) {
		r = 1;
		copia(d, b[3] == ' ' ? b + 4 : b + 3, cabe);
	} else
		copia(d, b, cabe);
	/* (sin el salto del final) */
	{
		size_t n = strlen(d);
		while (n && d[n - 1] == '\n')
			d[--n] = 0;
	}
	return r;
}

/* ---- las tareas largas ---- */
#define MAX_TAREAS 16
static struct tarea {
	int vivo, num, codigo;
	pid_t pid;
	char titulo[160], dato[300];
	int64_t desde, hasta;
	void (*al_acabar)(int codigo, const char *dato);
} TA[MAX_TAREAS];
static int num_tarea;

static const char *ruta_tarea(int num)
{
	static char r[400];
	snprintf(r, sizeof r, "%s/tareas/%d.txt", p_dir_panel(), num);
	return r;
}

int tarea_lanza(const char *titulo, const char *const *argvs, uid_t uid, const char *carpeta, void (*al_acabar)(int codigo, const char *dato), const char *dato)
{
	int i, libre = -1, fd;
	pid_t h;
	char r[400];
	for (i = 0; i < MAX_TAREAS; i++)
		if (!TA[i].vivo || (TA[i].pid == 0 && ahora_s() - TA[i].hasta > 3600)) {
			libre = i;
			break;
		}
	if (libre < 0)
		return -1;
	snprintf(r, sizeof r, "%s/tareas", p_dir_panel());
	mkdir(r, 0700);
	num_tarea++;
	fd = open(ruta_tarea(num_tarea), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (fd < 0)
		return -1;
	if (uid && !p_prueba() && fchown(fd, uid, uid) < 0) {
		close(fd);
		return -1;
	}
	h = fork();
	if (h < 0) {
		close(fd);
		return -1;
	}
	if (h == 0) {
		char *env[6], b[6][200];
		int nul = open("/dev/null", O_RDONLY), k = 0, c = 0;
		setpgid(0, 0);
		signal(SIGPIPE, SIG_DFL);
		signal(SIGCHLD, SIG_DFL);
		if (nul >= 0)
			dup2(nul, 0);
		dup2(fd, 1);
		dup2(fd, 2);
		cierra_resto(-1);
		baja_usuario(uid);
		if (carpeta && chdir(carpeta) < 0 && (!p_prueba() || chdir("/") < 0))
			_exit(126);
		entorno_de(uid, env, b);
		/* las órdenes, una tras otra (si una falla, se para) */
		while (argvs[k]) {
			const char *const *a = argvs + k;
			pid_t n;
			int st;
			printf("== %s\n", a[0]);
			fflush(stdout);
			n = fork();
			if (n == 0) {
				execve(a[0], (char *const *)a, env);
				fprintf(stderr, "no se puede ejecutar %s: %s\n", a[0], strerror(errno));
				_exit(127);
			}
			if (n < 0)
				_exit(126);
			while (waitpid(n, &st, 0) < 0 && errno == EINTR)
				;
			c = WIFEXITED(st) ? WEXITSTATUS(st) : 125;
			if (c) {
				printf("== acaba con %d\n", c);
				_exit(c);
			}
			while (argvs[k])
				k++;
			k++;
		}
		printf("== bien\n");
		_exit(0);
	}
	close(fd);
	memset(&TA[libre], 0, sizeof TA[libre]);
	TA[libre].vivo = 1;
	TA[libre].num = num_tarea;
	TA[libre].pid = h;
	TA[libre].codigo = -1;
	TA[libre].desde = ahora_s();
	TA[libre].al_acabar = al_acabar;
	copia(TA[libre].titulo, titulo, sizeof TA[libre].titulo);
	copia(TA[libre].dato, dato ? dato : "", sizeof TA[libre].dato);
	p_apunta("tarea %d: %s (proceso %d)", num_tarea, titulo, (int)h);
	return num_tarea;
}

void tareas_mira(void)
{
	int i, st;
	for (i = 0; i < MAX_TAREAS; i++)
		if (TA[i].vivo && TA[i].pid > 1) {
			pid_t w = waitpid(TA[i].pid, &st, WNOHANG);
			if (w == TA[i].pid) {
				TA[i].codigo = WIFEXITED(st) ? WEXITSTATUS(st) : 125;
				TA[i].pid = 0;
				TA[i].hasta = ahora_s();
				p_apunta("tarea %d (%s): acaba con %d", TA[i].num, TA[i].titulo, TA[i].codigo);
				if (TA[i].al_acabar)
					TA[i].al_acabar(TA[i].codigo, TA[i].dato);
			}
		}
	/* (lo de CRON y las copias, que no son tareas: que no queden zombis; y
	 * [auditoría B1] si es una terminal, su sitio queda libre) */
	{
		pid_t w;
		while ((w = waitpid(-1, &st, WNOHANG)) > 0)
			term_acaba(w);
	}
}

void a_tarea_mira(pet *p, resp *r)
{
	int i, num = atoi(arg(p, "num"));
	jb_clave(&r->j, "tareas");
	jb_abre(&r->j, '[');
	for (i = 0; i < MAX_TAREAS; i++) {
		size_t n = 0;
		char *t;
		if (!TA[i].vivo || (num && TA[i].num != num))
			continue;
		jb_abre(&r->j, '{');
		jb_kn(&r->j, "num", TA[i].num);
		jb_kc(&r->j, "titulo", TA[i].titulo);
		jb_kn(&r->j, "en_marcha", TA[i].pid > 0);
		jb_kn(&r->j, "codigo", TA[i].codigo);
		jb_kn(&r->j, "desde", TA[i].desde);
		if (num) {
			t = lee_archivo(ruta_tarea(TA[i].num), 1 << 20, &n);
			jb_clave(&r->j, "texto");
			if (t) {
				size_t ini = n > 65536 ? n - 65536 : 0;
				jb_cadn(&r->j, t + ini, n - ini);
				free(t);
			} else
				jb_cad(&r->j, "");
		}
		jb_cierra(&r->j, '}');
	}
	jb_cierra(&r->j, ']');
	r_bien(r, "");
}

/* ---- la terminal: ORDENES en un pty, como la cuenta que ha entrado (no
 * root: para lo de administrador, ADMIN dentro); el lado maestro va a PANELD
 * por el socket (SCM_RIGHTS), que lo une al WebSocket. Como mucho 4; cada
 * una, con su sesión (TERM_PID, TERM_SES: arriba). ---- */
static int term_fd = -1;

static void a_terminal(pet *p, resp *r)
{
	cu_usuario u[CU_MAX];
	int n = cu_lee(u, CU_MAX), k = n > 0 ? cu_busca(u, n, p->s->usuario) : -1, i, libre = -1, mae;
	char *esc;
	pid_t h;
	for (i = 0; i < 4; i++) {
		if (TERM_PID[i] > 1 && waitpid(TERM_PID[i], 0, WNOHANG) == TERM_PID[i])
			term_acaba(TERM_PID[i]);
		if (!TERM_PID[i] && libre < 0)
			libre = i;
	}
	if (k < 0) {
		r_mal(r, "Tu cuenta no está.");
		return;
	}
	if (libre < 0) {
		r_mal(r, "Ya hay 4 terminales abiertas: cierra alguna.");
		return;
	}
	mae = posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC);
	if (mae < 0 || grantpt(mae) || unlockpt(mae) || !(esc = ptsname(mae))) {
		if (mae >= 0)
			close(mae);
		r_mal(r, "No hay terminales libres (pty): %s", strerror(errno));
		return;
	}
	{
		struct winsize w = { 30, 100, 0, 0 };
		ioctl(mae, TIOCSWINSZ, &w);
	}
	h = fork();
	if (h == 0) {
		char e[8][300], *env[9], casa[300];
		const char *sh = p_prueba() && p_env("HISPA_PANEL_SHELL") ? p_env("HISPA_PANEL_SHELL") : prog("ORDENES");
		char *argv[2];
		int s, j;
		setsid();
		signal(SIGPIPE, SIG_DFL);
		signal(SIGCHLD, SIG_DFL);
		signal(SIGTERM, SIG_DFL);
		s = open(esc, O_RDWR);
		if (s < 0)
			_exit(126);
		ioctl(s, TIOCSCTTY, 0);
		dup2(s, 0);
		dup2(s, 1);
		dup2(s, 2);
		cierra_resto(-1);
		if (!p_prueba()) {
			gid_t g[2] = { u[k].uid, CU_GRUPO_ADMIN };
			if (setgroups(u[k].admin ? 2 : 1, g) < 0 || setresgid(u[k].uid, u[k].uid, u[k].uid) < 0 || setresuid(u[k].uid, u[k].uid, u[k].uid) < 0 || geteuid() == 0)
				_exit(126);
		}
		snprintf(casa, sizeof casa, "%s/%s", p_casa(), u[k].nombre);
		if (chdir(casa) < 0 && chdir("/") < 0)
			_exit(126);
		snprintf(e[0], 300, "HOME=%s", casa);
		snprintf(e[1], 300, "USER=%s", u[k].nombre);
		snprintf(e[2], 300, "LOGNAME=%s", u[k].nombre);
		snprintf(e[3], 300, "PATH=%s", p_prueba() ? "/usr/bin:/bin" : "/");
		snprintf(e[4], 300, "TERM=dumb");
		snprintf(e[5], 300, "LANG=es_ES.UTF-8");
		snprintf(e[6], 300, "TZ=%s", getenv("TZ") ? getenv("TZ") : "Europe/Madrid");
		snprintf(e[7], 300, "HISPA_EDICION=servidor");
		for (j = 0; j < 8; j++)
			env[j] = e[j];
		env[8] = 0;
		argv[0] = (char *)sh;
		argv[1] = 0;
		execve(sh, argv, env);
		_exit(127);
	}
	if (h < 0) {
		close(mae);
		r_mal(r, "No se puede: %s", strerror(errno));
		return;
	}
	TERM_PID[libre] = h;
	copia(TERM_SES[libre], p->s->id, sizeof TERM_SES[libre]);
	term_fd = mae;
	auditoria(p, "abre una terminal (proceso %d)", (int)h);
	r_bien(r, "");
}

/* ---- la lista cerrada ---- */
enum { F_SES = 1, F_CSRF = 2, F_FRESCO = 4 };
static const struct accion {
	const char *n;
	int f;
	void (*fn)(pet *p, resp *r);
} ACC[] = {
	{ "entra", 0, a_entra },
	{ "alta-2fa", 0, a_alta_2fa },
	{ "entra-2fa", 0, a_entra_2fa },
	{ "sesion", F_SES, a_sesion },
	{ "sal", F_SES | F_CSRF, a_sal },
	{ "sesiones", F_SES, a_sesiones },
	{ "cierra-sesion", F_SES | F_CSRF, a_cierra_sesion },
	{ "reconfirma", F_SES | F_CSRF, a_reconfirma },
	{ "clave", F_SES | F_CSRF | F_FRESCO, a_clave },
	{ "codigos", F_SES | F_CSRF | F_FRESCO, a_codigos },
	{ "dosf", F_SES, a_dosf },
	{ "ajustes", F_SES | F_CSRF | F_FRESCO, a_ajustes },
	{ "equipo", F_SES | F_CSRF | F_FRESCO, a_equipo },
	{ "estado", F_SES, a_estado },
	{ "servicios", F_SES, a_servicios },
	{ "servicio", F_SES | F_CSRF, a_servicio },
	{ "registro-servicio", F_SES, a_registro_servicio },
	{ "cortafuegos", F_SES, a_cortafuegos },
	{ "abre", F_SES | F_CSRF, a_abre },
	{ "cierra", F_SES | F_CSRF, a_cierra },
	{ "veta", F_SES | F_CSRF, a_veta },
	{ "perdona", F_SES | F_CSRF, a_perdona },
	{ "registros", F_SES, a_registros },
	{ "registro", F_SES, a_registro },
	{ "actualizaciones", F_SES, a_actualizaciones },
	{ "actualiza", F_SES | F_CSRF | F_FRESCO, a_actualiza },
	{ "tarea-mira", F_SES, a_tarea_mira },
	{ "webs", F_SES, a_webs },
	{ "web-crea", F_SES | F_CSRF, a_web_crea },
	{ "web-cambia", F_SES | F_CSRF, a_web_cambia },
	{ "web-borra", F_SES | F_CSRF, a_web_borra },
	{ "web-ssl", F_SES | F_CSRF, a_web_ssl },
	{ "archivos", F_SES, a_archivos },
	{ "archivo-lee", F_SES, a_archivo_lee },
	{ "archivo-baja", F_SES, a_archivo_baja },
	{ "archivo-escribe", F_SES | F_CSRF, a_archivo_escribe },
	{ "puede-subir", F_SES | F_CSRF, a_puede_subir },
	{ "archivo-sube", F_SES | F_CSRF, a_archivo_sube },
	{ "archivo-borra", F_SES | F_CSRF, a_archivo_borra },
	{ "carpeta-crea", F_SES | F_CSRF, a_carpeta_crea },
	{ "archivo-renombra", F_SES | F_CSRF, a_archivo_renombra },
	{ "tareas", F_SES, a_tareas },
	{ "tarea-pon", F_SES | F_CSRF | F_FRESCO, a_tarea_pon },
	{ "tarea-quita", F_SES | F_CSRF, a_tarea_quita },
	{ "bases", F_SES, a_bases },
	{ "base-crea", F_SES | F_CSRF, a_base_crea },
	{ "base-borra", F_SES | F_CSRF | F_FRESCO, a_base_borra },
	{ "base-copia", F_SES | F_CSRF, a_base_copia },
	{ "base-restaura", F_SES | F_CSRF | F_FRESCO, a_base_restaura },
	{ "copias", F_SES, a_copias },
	{ "copia-pon", F_SES | F_CSRF, a_copia_pon },
	{ "copia-quita", F_SES | F_CSRF, a_copia_quita },
	{ "copia-ya", F_SES | F_CSRF, a_copia_ya },
	{ "copia-llave", F_SES, a_copia_llave },
	{ "importa", F_SES | F_CSRF | F_FRESCO, a_importa },
	{ "panel-nginx", F_SES | F_CSRF | F_FRESCO, a_panel_nginx },
	{ "panel-dominio", F_SES | F_CSRF | F_FRESCO, a_panel_dominio },
	{ "terminal", F_SES | F_CSRF | F_FRESCO, a_terminal },
};

/* la IP que dice PANELD: una de verdad (si no, «?») */
static void ip_limpia(const char *s, char *d, size_t cabe)
{
	unsigned char b[16];
	char t[64];
	if (inet_pton(AF_INET, s, b) == 1 && inet_ntop(AF_INET, b, t, sizeof t))
		copia(d, t, cabe);
	else if (inet_pton(AF_INET6, s, b) == 1 && inet_ntop(AF_INET6, b, t, sizeof t)) {
		/* (::ffff:1.2.3.4 es la 1.2.3.4) */
		if (!strncmp(t, "::ffff:", 7) && strchr(t + 7, '.'))
			copia(d, t + 7, cabe);
		else
			copia(d, t, cabe);
	} else
		copia(d, "?", cabe);
}

static void atiende(int fd)
{
	msg m;
	pet p;
	resp r;
	char ip[64], nav[100];
	size_t i;
	const struct accion *a = 0;
	memset(&r, 0, sizeof r);
	jb_ini(&r.j);
	if (msg_lee(fd, &m, PANEL_MAX_MSG, 15000) < 0 || m.n < PANEL_CAMPOS_FIJOS)
		goto fin_sin;
	memset(&p, 0, sizeof p);
	p.m = &m;
	p.accion = m.v[0];
	ip_limpia(m.v[3], ip, sizeof ip);
	copia(nav, m.v[4], sizeof nav);
	for (i = 0; nav[i]; i++)
		if ((unsigned char)nav[i] < 0x20)
			nav[i] = ' ';
	p.ip = ip;
	p.nav = nav;
	/* (mTLS) el certificado de cliente que dice el nginx del panel (PANELD
	 * ya lo ha mirado; aquí otra vez: con otra forma, la petición no vale) */
	if (m.v[5][0] && !cliente_valido(m.v[5], p.cli_serie, sizeof p.cli_serie, p.cli_cuenta, sizeof p.cli_cuenta, p.cli_aparato, sizeof p.cli_aparato)) {
		p_apunta("desde %s: %s con un certificado de cliente de forma rara: no", ip, p.accion);
		r_mal(&r, "La petición no vale.");
		goto fin;
	}
	for (i = 0; i < sizeof ACC / sizeof *ACC; i++)
		if (!strcmp(ACC[i].n, p.accion))
			a = &ACC[i];
	if (!a) {
		r_mal(&r, "No hay ninguna acción «%.40s».", p.accion);
		goto fin;
	}
	if (a->f & F_SES) {
		p.s = busca_ses(m.v[1]);
		if (p.s && !cuenta_sigue(p.s->usuario)) {
			/* [auditoría B5] la cuenta ya no es de administrador, se ha
			 * borrado o le han quitado el 2FA (ADMIN PANEL 2fa-quita): sus
			 * sesiones, fuera */
			p_apunta("«%s» ya no es una cuenta de administrador con 2FA: sus sesiones se cierran", p.s->usuario);
			cierra_ses_de(p.s->usuario, 0, "la cuenta ya no es de administrador (o no tiene 2FA)");
			p.s = 0;
		}
		if (p.s) {
			char por[160];
			if (!ses_cliente_sigue(&p, por, sizeof por)) {
				p_apunta("%s (desde %s): la sesión %s se cierra: %s", p.s->usuario, ip, p.s->id, por);
				ses_borra(p.s, por);
				p.s = 0;
			}
		}
		if (!p.s) {
			r.estado = "entra";
			copia(r.texto, "Tienes que entrar (o la sesión ha caducado).", sizeof r.texto);
			goto fin;
		}
		if ((a->f & F_CSRF) && (strlen(m.v[2]) != 32 || !iguales_ct(p.s->csrf, m.v[2]))) {
			p_apunta("«%s» desde %s: %s sin el CSRF bueno: no", p.s->usuario, ip, p.accion);
			r_mal(&r, "La petición no lleva la marca de esta sesión (CSRF): vuelve a cargar la página.");
			goto fin;
		}
		if ((a->f & F_FRESCO) && ahora_s() - p.s->t2fa > FRESCO_S) {
			r.estado = "2fa";
			copia(r.texto, "Para esto hace falta confirmar con el código de tu aplicación.", sizeof r.texto);
			goto fin;
		}
		p.s->usada = ahora_s();
	}
	a->fn(&p, &r);
	if (!r.estado)
		r_bien(&r, "");
fin:
	{
		/* estado, texto, datos (un objeto JSON), galleta, y si hay archivo, su nombre y él */
		const char *v[6];
		uint32_t l[6];
		int n = r.cuerpo ? 6 : 4;
		jb w;
		jb_ini(&w);
		jb_txt(&w, "{");
		if (r.j.n)
			jb_pon(&w, r.j.d, r.j.n);
		jb_txt(&w, "}");
		v[0] = r.estado;
		v[1] = r.texto;
		v[2] = w.mal ? "{}" : w.d;
		v[3] = r.galleta;
		v[4] = r.nombre;
		v[5] = r.cuerpo;
		for (i = 0; i < 5; i++)
			l[i] = strlen(v[i]);
		l[5] = (uint32_t)r.n_cuerpo;
		msg_manda(fd, n, v, l);
		/* (la terminal: su lado maestro, a PANELD) */
		if (term_fd >= 0) {
			manda_fd(fd, term_fd);
			close(term_fd);
			term_fd = -1;
		}
		jb_lib(&w);
	}
	msg_lib(&m);
fin_sin:
	jb_lib(&r.j);
	free(r.cuerpo);
	crypto_wipe(&r.galleta, sizeof r.galleta);
}

/* ---- [fase 3] la primera entrada: el 2FA, comprobado antes de seguir ---- */
static void secreto_en_grupos(const char *s)
{
	int i;
	for (i = 0; s[i]; i++) {
		if (i && i % 4 == 0)
			putchar(' ');
		putchar(s[i]);
	}
}

int ayudante_2fa_primera(const char *cuenta)
{
	uint8_t s[20];
	char sec[40], uri[300], c[64], cod[16], *q;
	struct dosf *d;
	int malas = 0, i, k;
	int64_t paso;
	jb j;
	mkdir(p_dir_panel(), 0700);
	lee_ajustes();
	lee_2fa();
	d = df_de(cuenta, 0);
	if (d && d->secreto[0]) {
		char t[16];
		printf("  «%s» ya tiene el 2FA dado de alta.\n", cuenta);
		if (cu_lee_linea("  ¿Hacerlo otra vez, con un secreto nuevo? [s/N]: ", t, sizeof t))
			return -1;
		if (t[0] != 's' && t[0] != 'S') {
			/* [DeepSeek 7] seguir con el de antes, solo con un código bueno de ahora */
			uint8_t k2[40];
			int nk = base32_dec(d->secreto, k2, sizeof k2);
			for (;;) {
				if (cu_lee_linea("  Escriba el código de 6 cifras de ahora (de la aplicación): ", c, sizeof c))
					return -1;
				for (i = 0, k = 0; c[i] && k < 7; i++)
					if (c[i] != ' ' && c[i] != '-')
						cod[k++] = c[i];
				cod[k] = 0;
				paso = nk > 0 && k == 6 ? totp_comprueba(k2, (size_t)nk, cod, ahora_s(), d->ultimo) : -1;
				if (paso >= 0)
					break;
				printf("  Ese código no vale. Si ya no tiene el de antes, pulse Ctrl+D y empiece otra vez diciendo «s».\n");
			}
			crypto_wipe(k2, sizeof k2);
			d->ultimo = paso;
			guarda_2fa_de(&d, 0);
			printf("  El código vale: se sigue con el 2FA de antes.\n");
			return 0;
		}
	}
	if (azar(s, sizeof s) < 0)
		return -1;
	base32_cod(s, sizeof s, sec, sizeof sec);
	uri_otp(cuenta, sec, uri, sizeof uri);
	printf("  Para entrar en el Panel hacen falta la contraseña y un código del móvil.\n");
	printf("  1. Abra en el móvil una aplicación de códigos (Aegis, FreeOTP, Google Authenticator...).\n");
	printf("  2. Lea con ella este código QR:\n\n");
	q = qr_texto(uri);
	printf("%s\n", q ? q : "");
	free(q);
	printf("  O escriba a mano este secreto: ");
	secreto_en_grupos(sec);
	printf("\n  (Tipo TOTP, 6 cifras, cada 30 segundos.)\n");
	for (;;) {
		if (cu_lee_linea("  3. Escriba el código de 6 cifras que sale en la aplicación: ", c, sizeof c)) {
			crypto_wipe(s, sizeof s);
			return -1;
		}
		for (i = 0, k = 0; c[i] && k < 7; i++)
			if (c[i] != ' ' && c[i] != '-')
				cod[k++] = c[i];
		cod[k] = 0;
		paso = k == 6 ? totp_comprueba(s, sizeof s, cod, ahora_s(), 0) : -1;
		if (paso >= 0)
			break;
		malas++;
		printf("  Ese código no vale. Mire que sea el de «Panel Hispa» y que la hora del móvil esté bien.\n");
		if (malas % 3 == 0) {
			printf("  El secreto, otra vez: ");
			secreto_en_grupos(sec);
			printf("\n");
		}
	}
	crypto_wipe(s, sizeof s);
	d = df_de(cuenta, 1);
	if (!d) {
		printf("  No caben más cuentas con 2FA.\n");
		return -1;
	}
	copia(d->secreto, sec, sizeof d->secreto);
	d->ultimo = paso;
	jb_ini(&j);
	codigos_nuevos(d, &j);
	if (guarda_2fa_de(&d, 1) < 0) {
		printf("  No se puede guardar el 2FA: %s\n", porque_2fa());
		jb_lib(&j);
		return -1;
	}
	crypto_wipe(sec, sizeof sec);
	p_apunta("consola (primera entrada): el 2FA de «%s», dado de alta y comprobado", cuenta);
	printf("  El código vale: 2FA dado de alta.\n\n");
	printf("  Estos son los 10 códigos de recuperación. Cada uno vale una vez,\n");
	printf("  si pierde el móvil. Apúntelos en un papel y guárdelo bien:\n");
	{
		char *x = j.d ? strchr(j.d, '[') : 0;
		while (x && (x = strchr(x, '"'))) {
			char *y = strchr(x + 1, '"');
			if (!y)
				break;
			printf("    %.*s\n", (int)(y - x - 1), x + 1);
			x = y + 1;
		}
	}
	jb_lib(&j);
	if (cu_lee_linea("  Pulse Intro cuando los tenga apuntados. ", c, sizeof c))
		return -1;
	return 1;
}

/* ---- [fase 3] desde dónde se abre el panel (panel.txt y el cortafuegos) ---- */
int ayudante_desde(const char *de, char *m, size_t cabe)
{
	char sal[2000];
	if (!desde_valido(de)) {
		snprintf(m, cabe, "tunel, local o todos");
		return -1;
	}
	mkdir(p_dir_panel(), 0700);
	lee_ajustes();
	copia(aj_desde, de, sizeof aj_desde);
	if (guarda_ajustes() < 0) {
		snprintf(m, cabe, "no se puede guardar panel.txt: %s", strerror(errno));
		return -1;
	}
	if (cortafuegos_abre(aj_puerto, "tcp", de, sal, sizeof sal) != 0) {
		snprintf(m, cabe, "SEGURIDAD dice: %s", sal);
		return -1;
	}
	p_apunta("consola: el panel (puerto %d), %s", aj_puerto, desde_texto(de));
	snprintf(m, cabe, "el puerto %d, abierto %s", aj_puerto, desde_texto(de));
	/* (mTLS) en «fuera», lo que no pide certificado depende de esto (el
	 * túnel solo con «tunel»): la configuración de nginx, ya */
	if (!strcmp(aj_cliente, "fuera")) {
		char r[400], t[4300];
		snprintf(r, sizeof r, "%s/nginx-panel/nginx.conf", p_conf());
		if (access(r, F_OK) == 0 && panel_nginx_al_dia(t, sizeof t) < 0) {
			snprintf(m, cabe, "el puerto %d está abierto %s, pero el nginx del panel no coge lo de «fuera»: %s", aj_puerto, desde_texto(de), t);
			return -1;
		}
	}
	return 0;
}

/* ---- la consola: ADMIN PANEL 2fa|alta|2fa-quita CUENTA ---- */
int ayudante_consola(int argc, char **argv)
{
	cu_usuario u[CU_MAX];
	int n, k;
	struct dosf *d;
	if (argc >= 1 && !strcmp(argv[0], "huella")) {
		char h[100], *t;
		const char *r = panel_cert();
		t = lee_archivo(r, 1 << 20, 0);
		if (!t || huella_pem(t, h, sizeof h) < 0) {
			/* (VPS) una cuenta no ve la carpeta del uid 150: la que dejó el
			 * ayudante a la vista (PV-3: solo si es de fiar y bien formada) */
			free(t);
			t = 0;
			if (panel_huella_lee(h, sizeof h) < 0) {
				printf("PANEL: aún no hay certificado del panel (%s), o la huella a la vista (%s/nginx-panel/huella.txt) no es de fiar: en el panel, Seguridad → «Poner nginx delante»; o «ADMIN PANEL nginx»\n", r, p_conf());
				return 1;
			}
		}
		free(t);
		printf("La huella SHA-256 del certificado del panel (compárala con la que enseña el navegador la primera vez):\n  %s\n", h);
		return 0;
	}
	if (argc >= 1 && geteuid() != 0 && !p_prueba()) {
		printf("PANEL: hace falta ser administrador: «ADMIN PANEL %s%s%s»\n", argv[0], argc > 1 ? " " : "", argc > 1 ? argv[1] : "");
		return 1;
	}
	/* (VPS, 27/12/2026) los ajustes guardados, antes de todo: sin ellos,
	 * «PANEL nginx» dejaba el puerto «solo por Tailscale» aunque estuviera
	 * desde=todos, y «PANEL desde» guardaba alta_web y sesion_min de por
	 * omisión */
	lee_ajustes();
	/* [fase 3] las de la edición servidor */
	if (argc >= 1 && !strcmp(argv[0], "primera"))
		return primera_main(argc - 1, argv + 1);
	if (argc >= 1 && !strcmp(argv[0], "nginx"))
		return primera_nginx();
	/* (mTLS, 28/12/2026) los certificados de cliente del panel */
	if (argc >= 1 && !strcmp(argv[0], "cliente"))
		return cliente_consola(argc - 1, argv + 1);
	if (argc >= 2 && !strcmp(argv[0], "desde")) {
		char m[300];
		int x = ayudante_desde(argv[1], m, sizeof m);
		printf("PANEL: %s%s\n", x ? "no se puede: " : "", m);
		return x ? 1 : 0;
	}
	if (argc < 2) {
		printf("uso: PANEL 2fa|alta|2fa-quita CUENTA | PANEL huella\n"
		       "  (2fa-quita vale también para una cuenta que ya no es de administrador o que ya no existe)\n");
		return 2;
	}
	mkdir(p_dir_panel(), 0700);
	n = cu_lee(u, CU_MAX);
	k = n > 0 && nombre_valido(argv[1], 23) ? cu_busca(u, n, argv[1]) : -1;
	/* [E0-d, 29/12/2026] «2fa-quita» vale también para un nombre que ya no es
	 * de administrador o que ya no existe (antes se negaba, y lo que quedaba
	 * a su nombre no se podía quitar con ninguna orden): fuera su 2FA, sus
	 * códigos de alta y sus IP de siempre (cu_olvida, con el cerrojo) */
	if (!strcmp(argv[0], "2fa-quita") && (k < 0 || !u[k].admin)) {
		int x;
		if (!nombre_valido(argv[1], 23)) {
			printf("PANEL: «%s» no es un nombre de cuenta\n", argv[1]);
			return 1;
		}
		x = cu_olvida(argv[1]);
		if (x < 0) {
			printf("PANEL: no se puede quitar lo que queda a nombre de «%s»: %s\n", argv[1], errno == EWOULDBLOCK ? "las cuentas están ocupadas por otra orden (prueba otra vez en un momento)" : strerror(errno));
			return 1;
		}
		if (!x) {
			printf("PANEL: «%s» %s, y no queda nada a nombre de «%s» (ni 2FA, ni códigos de alta, ni IP de siempre)\n", argv[1], k < 0 ? "no existe" : "no es de administrador", argv[1]);
			return 0;
		}
		printf("PANEL: «%s» %s: lo que quedaba a su nombre (el 2FA del panel, sus códigos y sus IP de siempre: %d línea%s), quitado\n", argv[1],
		       k < 0 ? "ya no existe" : "no es de administrador", x, x == 1 ? "" : "s");
		p_apunta("consola: lo que quedaba a nombre de «%s» (%s): el 2FA, sus códigos y sus IP de siempre (%d línea%s), quitado", argv[1],
			 k < 0 ? "ya no existe" : "no es de administrador", x, x == 1 ? "" : "s");
		return 0;
	}
	if (k < 0 || !u[k].admin) {
		printf("PANEL: «%s» no es una cuenta de administrador (USUARIOS: la lista)\n", argv[1]);
		return 1;
	}
	lee_ajustes();
	lee_2fa();
	if (!strcmp(argv[0], "2fa-quita")) {
		d = df_de(argv[1], 0);
		if (!d || !d->secreto[0]) {
			printf("PANEL: «%s» no tiene 2FA\n", argv[1]);
			return 0;
		}
		memset(d->secreto, 0, sizeof d->secreto);
		d->nrec = 0;
		if (guarda_2fa_de(&d, 0) < 0) {
			printf("PANEL: no se puede guardar: %s\n", porque_2fa());
			return 1;
		}
		printf("PANEL: el 2FA de «%s», quitado. Al entrar en el panel tendrá que darlo de alta otra vez (alta_web=%s).\n", argv[1], aj_alta);
		p_apunta("consola: el 2FA de «%s», quitado", argv[1]);
		return 0;
	}
	d = df_de(argv[1], 1);
	if (!d) {
		printf("PANEL: no caben más cuentas\n");
		return 1;
	}
	if (!strcmp(argv[0], "alta")) {
		char c[16];
		uint8_t sal[8];
		codigo_nuevo(c);
		if (azar(sal, 8) < 0)
			return 1;
		hash_codigo(c, sal, d->alta);
		d->alta_hasta = ahora_s() + alta_s();
		if (guarda_2fa_de(&d, 1) < 0) {
			printf("PANEL: no se puede guardar: %s\n", porque_2fa());
			return 1;
		}
		printf("Código de alta del 2FA para «%s» (vale 15 minutos, una vez): %s\n"
		       "En el panel: entra con tu usuario y contraseña, y escribe este código cuando te lo pida.\n", argv[1], c);
		fflush(stdout);
		p_apunta("consola: código de alta del 2FA para «%s»", argv[1]);
		return 0;
	}
	if (!strcmp(argv[0], "2fa")) {
		uint8_t s[20];
		char sec[40], uri[300], *q;
		jb j;
		if (azar(s, sizeof s) < 0)
			return 1;
		base32_cod(s, sizeof s, sec, sizeof sec);
		crypto_wipe(s, sizeof s);
		copia(d->secreto, sec, sizeof d->secreto);
		d->ultimo = 0;
		jb_ini(&j);
		codigos_nuevos(d, &j);
		if (guarda_2fa_de(&d, 1) < 0) {
			printf("PANEL: no se puede guardar: %s\n", porque_2fa());
			return 1;
		}
		uri_otp(argv[1], sec, uri, sizeof uri);
		q = qr_texto(uri);
		printf("El 2FA de «%s» (el de antes, si había, ya no vale).\nLee este código QR con la aplicación (Aegis, FreeOTP, Google Authenticator...):\n\n%s\n"
		       "O escribe el secreto a mano: %s\n(tipo TOTP, 6 cifras, cada 30 segundos)\n\nLos códigos de recuperación (cada uno vale una vez; guárdalos bien):\n", argv[1], q ? q : "", sec);
		free(q);
		{
			/* (los códigos, de lo que ha puesto codigos_nuevos en j) */
			char *x = j.d ? strchr(j.d, '[') : 0;
			while (x && (x = strchr(x, '"'))) {
				char *y = strchr(x + 1, '"');
				if (!y)
					break;
				printf("  %.*s\n", (int)(y - x - 1), x + 1);
				x = y + 1;
			}
		}
		jb_lib(&j);
		fflush(stdout);
		p_apunta("consola: el 2FA de «%s», dado de alta", argv[1]);
		return 0;
	}
	printf("uso: PANEL 2fa|alta|2fa-quita CUENTA\n");
	return 2;
}

/* ---- el puerto del panel en el cortafuegos: como dice panel.txt (desde=tunel,
 * lo de por omisión: solo Tailscale o WireGuard, y 127.0.0.1; desde=todos, la
 * casilla de Seguridad). Al arrancar (y al poner nginx delante) se mira lo
 * guardado en seguridad.txt y se arregla si dice otra cosa. ---- */
/* (07/12/2026, lo abierto del P1) el puerto del panel y el de su reto de acme,
 * RESERVADOS en el núcleo para el nginx del panel (uid 150): aunque esté
 * parado, ni PHP ni el nginx de las webs (uid 130) pueden escuchar en ellos
 * para hacerse pasar por el Panel (bind: EACCES). SEGURIDAD ya los reserva al
 * arrancar (cf_reserva; 8443 y 8089 por omisión en la edición servidor); aquí,
 * otra vez (por si el puerto del panel no es el de por omisión) y, si no es
 * el 8443, se guarda en cf_reserva para el próximo arranque */
static void reserva_puertos(void)
{
	char l[160], rs[400], g[200], quiere[80], t[120], sal[2000];
	const char *seg = p_env("HISPA_SEGURIDAD"), *argv[4];
	snprintf(l, sizeof l, "reserva=%d/tcp:%d\nreserva=%d/tcp:%d\n", aj_puerto, PANEL_UID, PANEL_PUERTO_RETO, PANEL_UID);
	if (cf_orden(l) < 0)
		p_apunta("al arrancar: el núcleo no reserva los puertos %d y %d para el nginx del panel (%s)", aj_puerto, PANEL_PUERTO_RETO, strerror(errno));
	else
		p_apunta("al arrancar: los puertos %d y %d, reservados para el nginx del panel (uid %d): nadie más puede escuchar en ellos", aj_puerto,
			 PANEL_PUERTO_RETO, PANEL_UID);
	snprintf(quiere, sizeof quiere, "%d/tcp:%d,%d/tcp:%d", aj_puerto, PANEL_UID, PANEL_PUERTO_RETO, PANEL_UID);
	if (seg && seg[0])
		copia(rs, seg, sizeof rs);
	else
		snprintf(rs, sizeof rs, "%s/.hispa/seguridad.txt", p_casa());
	g[0] = 0;
	{
		char *x = lee_archivo(rs, 1 << 16, 0), *e, *qq;
		if (x) {
			for (e = strtok_r(x, "\n", &qq); e; e = strtok_r(0, "\n", &qq))
				if (!strncmp(e, "cf_reserva=", 11))
					copia(g, e + 11, sizeof g);
			free(x);
		}
	}
	/* (sin la línea, SEGURIDAD pone la de por omisión: vale si es el 8443) */
	if (!strcmp(g, quiere) || (!g[0] && aj_puerto == 8443) || !hay_prog("SEGURIDAD"))
		return;
	snprintf(t, sizeof t, "cf_reserva=%s", quiere);
	argv[0] = prog("SEGURIDAD");
	argv[1] = "pon";
	argv[2] = t;
	argv[3] = 0;
	if (ejecuta(argv, 0, "/", sal, sizeof sal, 30) != 0)
		p_apunta("las reservas del panel: SEGURIDAD dice: %s", sal);
}

void asegura_puerto(int al_arrancar)
{
	char g[400], quiere[40], n[600], sal[2000], *e, *q, t[400];
	const char *argv[4];
	size_t k = 0;
	int esta = 0, otro = 0;
	const char *seg = p_env("HISPA_SEGURIDAD");
	char rs[400];
	if (seg && seg[0])
		copia(rs, seg, sizeof rs);
	else
		snprintf(rs, sizeof rs, "%s/.hispa/seguridad.txt", p_casa());
	g[0] = 0;
	{
		char *x = lee_archivo(rs, 1 << 16, 0), *l, *qq;
		if (x) {
			for (l = strtok_r(x, "\n", &qq); l; l = strtok_r(0, "\n", &qq))
				if (!strncmp(l, "cf_abrir=", 9))
					copia(g, l + 9, sizeof g);
			free(x);
		}
	}
	snprintf(quiere, sizeof quiere, "%d/tcp:%s", aj_puerto, aj_desde);
	n[0] = 0;
	copia(t, g, sizeof t);
	for (e = strtok_r(t, ",", &q); e; e = strtok_r(0, ",", &q)) {
		int pu = 0;
		char pr[8] = "";
		if (sscanf(e, "%d/%7[a-z]", &pu, pr) == 2 && pu == aj_puerto && !strcmp(pr, "tcp")) {
			if (!strcmp(e, quiere))
				esta = 1;
			else
				otro = 1;
			continue;
		}
		if (e[0])
			k += snprintf(n + k, sizeof n - k, "%s%s", k ? "," : "", e);
	}
	if (esta && !otro)
		return;
	snprintf(n + k, sizeof n - k, "%s%s", k ? "," : "", quiere);
	if (!hay_prog("SEGURIDAD")) {
		p_apunta("el puerto del panel: falta SEGURIDAD para ponerlo «%s»", quiere);
		return;
	}
	snprintf(t, sizeof t, "cf_abrir=%s", n);
	argv[0] = prog("SEGURIDAD");
	argv[1] = "pon";
	argv[2] = t;
	argv[3] = 0;
	if (ejecuta(argv, 0, "/", sal, sizeof sal, 30) == 0)
		p_apunta("%sel puerto del panel, %s (%s)%s", al_arrancar ? "al arrancar: " : "", quiere,
			 !strcmp(aj_desde, "todos") ? "abierto a Internet" : !strcmp(aj_desde, "local") ? "solo la red de casa, y 127.0.0.1" : "solo Tailscale o WireGuard, y 127.0.0.1",
			 otro ? ": estaba de otra manera en el cortafuegos y se ha arreglado" : "");
	else
		p_apunta("el puerto del panel: SEGURIDAD dice: %s", sal);
}

/* ---- el servicio ---- */
static volatile sig_atomic_t acaba;
static void al_acabar(int s)
{
	(void)s;
	acaba = 1;
}

int ayudante_main(void)
{
	struct sockaddr_un a;
	int lfd;
	uid_t quien = p_prueba() ? getuid() : PANEL_UID;
	if (geteuid() != 0 && !p_prueba()) {
		p_apunta("el ayudante tiene que ser uid 0");
		return 1;
	}
	signal(SIGPIPE, SIG_IGN);
	signal(SIGTERM, al_acabar);
	signal(SIGINT, al_acabar);
	umask(077);
	/* [E0] el ayudante es de un hilo y atiende a todos: por el cerrojo de las
	 * cuentas espera como mucho 2 s (quien lo tiene, lo tiene milésimas) */
	cu_paciencia(2000);
	if (mkdir(p_dir_panel(), 0700) < 0 && errno != EEXIST) {
		p_apunta("no se puede crear %s: %s", p_dir_panel(), strerror(errno));
		return 1;
	}
	chmod(p_dir_panel(), 0700);
	lee_ajustes();
	lee_2fa();
	/* [auditoría A1, M1] lo de antes: la marca de nginx (ya no hay) y
	 * webs/_panel (el nginx del panel ya no está en las webs: se rehace en
	 * su carpeta, con un certificado nuevo); y el open_basedir de cada web */
	{
		char r[400];
		snprintf(r, sizeof r, "%s/nginx.secreto", p_dir_panel());
		unlink(r);
	}
	reserva_puertos();
	panel_viejo_fuera();
	webs_sitios_al_arrancar();
	php_webs_ini();
	/* [fase 3] lo que dejó la primera entrada (nginx delante del panel) */
	ayudante_pendiente();
	/* (mTLS) la autoridad de los clientes del panel: lo publicado para nginx,
	 * igual que lo suyo, y la lista de revocados al día (antes de mirar la
	 * configuración: nginx -t la lee) */
	cliente_al_arrancar();
	/* (VPS) si ya había nginx delante: su configuración, la de ahora */
	panel_conf_al_arrancar();
	/* (la contraseña falsa: para que una cuenta que no existe tarde lo mismo) */
	{
		char c[33];
		azar_hex(c, 16);
		if (cu_hash(c, phc_falso, sizeof phc_falso) < 0)
			copia(phc_falso, "$argon2id$v=19$m=65536,t=3,p=1$AAAAAAAAAAAAAAAAAAAAAA$AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", sizeof phc_falso);
	}
	asegura_puerto(1);
	lfd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (lfd < 0)
		return 1;
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	copia(a.sun_path, p_sock(), sizeof a.sun_path);
	unlink(p_sock());
	if (bind(lfd, (struct sockaddr *)&a, sizeof a) < 0 || listen(lfd, 16) < 0) {
		p_apunta("no se puede escuchar en %s: %s", p_sock(), strerror(errno));
		return 1;
	}
	chmod(p_sock(), 0666);	/* (lo que vale es SO_PEERCRED; la carpeta es del panel, 0700) */
	p_apunta("el ayudante del panel, en %s (solo para el uid %u); alta del 2FA en la web: %s; el panel, en el puerto %d desde %s",
		 p_sock(), (unsigned)quien, aj_alta, aj_puerto, aj_desde);
	while (!acaba) {
		struct pollfd q = { lfd, POLLIN, 0 };
		int r = poll(&q, 1, 1000);
		tareas_mira();
		ayudante_ajustes_al_dia();
		ses_barre();
		ayudante_pendiente_tic();
		cliente_tic();
		purga_tic();
		if (r > 0 && (q.revents & POLLIN)) {
			int fd = accept4(lfd, 0, 0, SOCK_CLOEXEC);
			struct ucred u;
			socklen_t lu = sizeof u;
			if (fd < 0)
				continue;
			if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &u, &lu) < 0 || u.uid != quien) {
				p_apunta("una conexión del uid %u (no es el del panel): fuera", (unsigned)u.uid);
				close(fd);
				continue;
			}
			atiende(fd);
			close(fd);
		}
	}
	unlink(p_sock());
	p_apunta("el ayudante acaba");
	return 0;
}
