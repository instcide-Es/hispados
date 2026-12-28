/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/util.c - el Panel Hispa: lo de siempre
 * (rutas, archivos, azar, JSON, los mensajes con el ayudante, HTTP, las rutas
 * de Archivos y el crontab). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include "comun.h"

/* ---- las rutas ----
 * [auditoría B10] Las variables HISPA_* (rutas de mentira, la consola de
 * prueba, los plazos cortos...) solo valen en el modo de prueba, y el modo de
 * prueba nunca con uid 0: el ayudante de verdad y «ADMIN PANEL ...» no hacen
 * caso del entorno. */
int p_prueba(void) { return getenv("HISPA_PANEL_PRUEBA") != 0 && getuid() != 0 && geteuid() != 0; }
const char *p_env(const char *e) { return p_prueba() ? getenv(e) : 0; }
static const char *env_o(const char *e, const char *o)
{
	const char *v = p_env(e);
	return v && v[0] ? v : o;
}
const char *p_casa(void) { return env_o("HISPA_CASA", "/casa"); }
const char *p_dir_panel(void)
{
	static char r[300];
	if (!r[0])
		snprintf(r, sizeof r, "%s", env_o("HISPA_PANEL_DIR", ""));
	if (!r[0])
		snprintf(r, sizeof r, "%s/.hispa/panel", p_casa());
	return r;
}
const char *p_sock(void)
{
	static char r[300];
	if (!r[0])
		snprintf(r, sizeof r, "%s", env_o("HISPA_PANEL_SOCK", ""));
	if (!r[0])
		snprintf(r, sizeof r, "%s/.servicios/panel/ayudante.sock", p_casa());
	return r;
}
const char *p_webs(void)
{
	static char r[300];
	if (!r[0])
		snprintf(r, sizeof r, "%s", env_o("HISPA_PANEL_WEBS", ""));
	if (!r[0])
		snprintf(r, sizeof r, "%s/.servicios/nginx/webs", p_casa());
	return r;
}
/* [auditoría A1] lo del nginx del panel, fuera de las webs (docs/64/PANEL.md §2.7) */
const char *p_sock_nginx(void)
{
	static char r[300];
	if (!r[0])
		snprintf(r, sizeof r, "%s/.servicios/panel/nginx.sock", p_casa());
	return r;
}
const char *p_nginx_panel(void)
{
	static char r[300];
	if (!r[0])
		snprintf(r, sizeof r, "%s/.servicios/nginx-panel", p_casa());
	return r;
}
const char *p_conf(void)
{
	static char r[300];
	if (!r[0])
		snprintf(r, sizeof r, "%s/.conf", p_casa());
	return r;
}
const char *p_registros(void)
{
	static char r[300];
	if (!r[0])
		snprintf(r, sizeof r, "%s", env_o("HISPA_SERV_REGISTRO", ""));
	if (!r[0])
		snprintf(r, sizeof r, "%s/.hispa/registro", p_casa());
	return r;
}
const char *p_progs(void) { return env_o("HISPA_PROGS", "/"); }

void p_apunta(const char *fmt, ...)
{
	char t[1200];
	va_list a;
	va_start(a, fmt);
	vsnprintf(t, sizeof t, fmt, a);
	va_end(a);
	/* (SERVICIO pone la fecha y la hora delante) */
	fprintf(stderr, "%s\n", t);
}

/* ---- lo de siempre ---- */
void copia(char *d, const char *s, size_t cabe)
{
	size_t n = strlen(s);
	if (!cabe)
		return;
	if (n >= cabe)
		n = cabe - 1;
	memcpy(d, s, n);
	d[n] = 0;
}

int lee_todo(int fd, void *d, size_t n)
{
	char *p = d;
	while (n) {
		ssize_t k = read(fd, p, n);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return -1;
		p += k;
		n -= k;
	}
	return 0;
}

int escribe_todo(int fd, const void *d, size_t n)
{
	const char *p = d;
	while (n) {
		ssize_t k = write(fd, p, n);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return -1;
		p += k;
		n -= k;
	}
	return 0;
}

int64_t ahora_s(void)
{
	return (int64_t)time(0);
}

int64_t ahora_mono_ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

int iguales_ct(const char *a, const char *b)
{
	size_t na = strlen(a), nb = strlen(b), i;
	unsigned char x = 0;
	if (na != nb || !na)
		return 0;
	for (i = 0; i < na; i++)
		x |= (unsigned char)(a[i] ^ b[i]);
	return x == 0;
}

int azar(void *d, size_t n)
{
	char *p = d;
	while (n) {
		ssize_t k = getrandom(p, n, 0);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return -1;
		p += k;
		n -= k;
	}
	return 0;
}

void azar_hex(char *d, size_t oct)
{
	unsigned char b[64];
	size_t i;
	if (oct > sizeof b)
		oct = sizeof b;
	if (azar(b, oct) < 0) {
		/* sin azar no hay sesiones: mejor parar que dar algo adivinable */
		p_apunta("sin getrandom: se para");
		abort();
	}
	for (i = 0; i < oct; i++)
		sprintf(d + 2 * i, "%02x", b[i]);
	d[2 * oct] = 0;
}

char *lee_archivo(const char *ruta, size_t max, size_t *n)
{
	int fd = open(ruta, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
	struct stat st;
	char *d;
	size_t k = 0, cabe;
	if (fd < 0)
		return 0;
	if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode) || (size_t)st.st_size > max) {
		close(fd);
		errno = EFBIG;
		return 0;
	}
	/* (los de /proc dicen 0 de tamaño: se lee hasta el final, con el tope) */
	cabe = st.st_size ? (size_t)st.st_size : 65536;
	d = malloc(cabe + 1);
	if (!d) {
		close(fd);
		return 0;
	}
	for (;;) {
		ssize_t r;
		if (k == cabe) {
			char *x;
			if (st.st_size || cabe >= max)
				break;
			cabe = cabe * 2 > max ? max : cabe * 2;
			x = realloc(d, cabe + 1);
			if (!x)
				break;
			d = x;
		}
		r = read(fd, d + k, cabe - k);
		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			break;
		k += r;
	}
	close(fd);
	d[k] = 0;
	if (n)
		*n = k;
	return d;
}

int escribe_archivo(const char *ruta, const void *d, size_t n, int modo)
{
	char t[600];
	int fd;
	snprintf(t, sizeof t, "%s.nue", ruta);
	unlink(t);
	fd = open(t, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, modo);
	if (fd < 0)
		return -1;
	if (escribe_todo(fd, d, n) < 0 || fsync(fd) < 0) {
		int e = errno;
		close(fd);
		unlink(t);
		errno = e;
		return -1;
	}
	close(fd);
	if (rename(t, ruta) < 0) {
		int e = errno;
		unlink(t);
		errno = e;
		return -1;
	}
	return 0;
}

int nombre_valido(const char *s, size_t max)
{
	size_t i;
	if (!s[0] || strlen(s) > max)
		return 0;
	for (i = 0; s[i]; i++)
		if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '-' || s[i] == '_'))
			return 0;
	return 1;
}

/* (mTLS, 28/12/2026) el aparato de un certificado de cliente del panel
 * («movil», «portatil-2»): a-z, 0-9 y «-» (no al principio), de 1 a 16 */
int aparato_valido(const char *s)
{
	size_t i;
	if (!s[0] || strlen(s) > 16 || s[0] == '-')
		return 0;
	for (i = 0; s[i]; i++)
		if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '-'))
			return 0;
	return 1;
}

/* (mTLS) lo que pone el nginx del panel en X-Hispa-Cliente con un certificado
 * de cliente bueno: «$ssl_client_serial;$ssl_client_s_dn», es decir
 * «SERIE;CN=cuenta.aparato» (el sujeto, solo el CN que puso «PANEL cliente
 * nuevo»). Nada más vale: ni otros campos del sujeto, ni comas, ni espacios */
int cliente_valido(const char *s, char *serie, size_t cs, char *cuenta, size_t cc, char *aparato, size_t ca)
{
	const char *pc = strchr(s, ';'), *pu;
	char cu[32], ap[32], se[72];
	size_t ns, i, k;
	if (!pc)
		return 0;
	ns = (size_t)(pc - s);
	if (ns < 2 || ns > 64)
		return 0;
	for (i = 0; i < ns; i++)
		if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'A' && s[i] <= 'F')))
			return 0;
	if (strncmp(pc + 1, "CN=", 3))
		return 0;
	pu = strchr(pc + 4, '.');
	if (!pu || (size_t)(pu - (pc + 4)) >= sizeof cu || strlen(pu + 1) >= sizeof ap)
		return 0;
	memcpy(cu, pc + 4, (size_t)(pu - (pc + 4)));
	cu[pu - (pc + 4)] = 0;
	copia(ap, pu + 1, sizeof ap);
	if (!nombre_valido(cu, 23) || !aparato_valido(ap))
		return 0;
	/* (la serie, sin ceros delante: nginx y index.txt no siempre la escriben igual) */
	for (i = 0; i + 1 < ns && s[i] == '0'; i++)
		;
	for (k = 0; i < ns && k + 1 < sizeof se; i++)
		se[k++] = s[i];
	se[k] = 0;
	if (serie)
		copia(serie, se, cs);
	if (cuenta)
		copia(cuenta, cu, cc);
	if (aparato)
		copia(aparato, ap, ca);
	return 1;
}

/* un nombre de archivo (sin «/», ni «..», ni letras de control) */
int nombre_valido_archivo(const char *s)
{
	size_t i;
	if (!s[0] || strlen(s) > 255 || !strcmp(s, ".") || !strcmp(s, ".."))
		return 0;
	for (i = 0; s[i]; i++)
		if ((unsigned char)s[i] < 0x20 || s[i] == '/' || s[i] == '\\' || s[i] == 0x7f)
			return 0;
	return 1;
}

/* letras, cifras y «-» (no al principio ni al final de cada parte), partes
 * separadas por «.», al menos dos, 253 como mucho; en minúsculas */
int dominio_valido(const char *s)
{
	size_t n = strlen(s), i, parte = 0;
	int partes = 1;
	if (n < 3 || n > 253 || s[0] == '.' || s[n - 1] == '.')
		return 0;
	for (i = 0; i < n; i++) {
		char c = s[i];
		if (c == '.') {
			if (!parte || s[i - 1] == '-')
				return 0;
			partes++;
			parte = 0;
			continue;
		}
		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
			return 0;
		if (c == '-' && !parte)
			return 0;
		if (++parte > 63)
			return 0;
	}
	return partes >= 2 && s[n - 1] != '-';
}

/* ---- JSON ---- */
void jb_ini(jb *j)
{
	memset(j, 0, sizeof *j);
}
void jb_lib(jb *j)
{
	free(j->d);
	memset(j, 0, sizeof *j);
}
void jb_pon(jb *j, const char *s, size_t n)
{
	if (j->mal)
		return;
	if (j->n + n + 1 > j->cabe) {
		size_t c = j->cabe ? j->cabe : 1024;
		char *x;
		while (c < j->n + n + 1)
			c *= 2;
		x = realloc(j->d, c);
		if (!x) {
			j->mal = 1;
			return;
		}
		j->d = x;
		j->cabe = c;
	}
	memcpy(j->d + j->n, s, n);
	j->n += n;
	j->d[j->n] = 0;
}
void jb_txt(jb *j, const char *s)
{
	jb_pon(j, s, strlen(s));
}
void jb_fmt(jb *j, const char *fmt, ...)
{
	/* (07/12/2026) sin cortar: antes, a los 2047 octetos, en silencio (la
	 * configuración del nginx del panel salía cortada y nginx no arrancaba) */
	char t[2048], *g;
	va_list a;
	int n;
	va_start(a, fmt);
	n = vsnprintf(t, sizeof t, fmt, a);
	va_end(a);
	if (n < 0)
		return;
	if (n < (int)sizeof t) {
		jb_pon(j, t, n);
		return;
	}
	g = malloc((size_t)n + 1);
	if (!g) {
		j->mal = 1;
		return;
	}
	va_start(a, fmt);
	vsnprintf(g, (size_t)n + 1, fmt, a);
	va_end(a);
	jb_pon(j, g, n);
	free(g);
}
static void coma(jb *j)
{
	if (j->n && !strchr("{[:,", j->d[j->n - 1]))
		jb_pon(j, ",", 1);
}
void jb_cadn(jb *j, const char *s, size_t n)
{
	size_t i, ini = 0;
	coma(j);
	jb_pon(j, "\"", 1);
	for (i = 0; i < n; i++) {
		unsigned char c = (unsigned char)s[i];
		const char *e = 0;
		char u[8];
		if (c == '"')
			e = "\\\"";
		else if (c == '\\')
			e = "\\\\";
		else if (c == '\n')
			e = "\\n";
		else if (c == '\r')
			e = "\\r";
		else if (c == '\t')
			e = "\\t";
		else if (c < 0x20 || c == 0x7f || c == '<' || c == '>' || c == '&') {
			/* (< > & también: el JSON no se puede volver HTML por error) */
			snprintf(u, sizeof u, "\\u%04x", c);
			e = u;
		}
		if (e) {
			jb_pon(j, s + ini, i - ini);
			jb_txt(j, e);
			ini = i + 1;
		}
	}
	jb_pon(j, s + ini, n - ini);
	jb_pon(j, "\"", 1);
}
void jb_cad(jb *j, const char *s)
{
	jb_cadn(j, s, strlen(s));
}
void jb_clave(jb *j, const char *k)
{
	coma(j);
	jb_cad(j, k);
	jb_pon(j, ":", 1);
}
void jb_kc(jb *j, const char *k, const char *v)
{
	jb_clave(j, k);
	jb_cad(j, v);
}
void jb_kn(jb *j, const char *k, long long v)
{
	jb_clave(j, k);
	jb_fmt(j, "%lld", v);
}
void jb_abre(jb *j, char c)
{
	coma(j);
	jb_pon(j, &c, 1);
}
void jb_cierra(jb *j, char c)
{
	jb_pon(j, &c, 1);
}

/* ---- los mensajes ---- */
static void pon32(unsigned char *p, uint32_t v)
{
	p[0] = v;
	p[1] = v >> 8;
	p[2] = v >> 16;
	p[3] = v >> 24;
}
static uint32_t lee32(const unsigned char *p)
{
	return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int msg_manda(int fd, int n, const char **v, const uint32_t *l)
{
	size_t tot = 0, k = 4;
	unsigned char *b;
	int i, r;
	for (i = 0; i < n; i++)
		tot += 4 + (l ? l[i] : strlen(v[i]));
	if (tot > PANEL_MAX_MSG) {
		errno = EMSGSIZE;
		return -1;
	}
	b = malloc(tot + 4);
	if (!b)
		return -1;
	pon32(b, (uint32_t)tot);
	for (i = 0; i < n; i++) {
		uint32_t li = l ? l[i] : (uint32_t)strlen(v[i]);
		pon32(b + k, li);
		memcpy(b + k + 4, v[i], li);
		k += 4 + li;
	}
	r = escribe_todo(fd, b, k);
	free(b);
	return r;
}

/* lee con plazo (el otro no puede dejarnos esperando) */
static int lee_plazo(int fd, void *d, size_t n, int64_t fin)
{
	char *p = d;
	while (n) {
		struct pollfd q = { fd, POLLIN, 0 };
		int64_t falta = fin - ahora_mono_ms();
		ssize_t k;
		if (falta <= 0)
			return -1;
		if (poll(&q, 1, (int)falta) <= 0)
			continue;
		k = read(fd, p, n);
		if (k < 0 && (errno == EINTR || errno == EAGAIN))
			continue;
		if (k <= 0)
			return -1;
		p += k;
		n -= k;
	}
	return 0;
}

int msg_lee(int fd, msg *m, uint32_t max, int plazo_ms)
{
	unsigned char c[4];
	uint32_t tot, k = 0;
	int64_t fin = ahora_mono_ms() + plazo_ms;
	memset(m, 0, sizeof *m);
	if (lee_plazo(fd, c, 4, fin) < 0)
		return -1;
	tot = lee32(c);
	if (tot > max || tot > PANEL_MAX_MSG)
		return -1;
	/* (un 0 de más tras cada campo: así se pueden usar como texto) */
	m->buf = malloc((size_t)tot + PANEL_MAX_CAMPOS + 1);
	if (!m->buf)
		return -1;
	if (lee_plazo(fd, m->buf, tot, fin) < 0) {
		msg_lib(m);
		return -1;
	}
	/* los campos, de atrás adelante no: se copian con su 0 en otro sitio */
	{
		char *orig = m->buf, *nuevo = malloc((size_t)tot + PANEL_MAX_CAMPOS + 1);
		size_t w = 0;
		if (!nuevo) {
			msg_lib(m);
			return -1;
		}
		while (k < tot) {
			uint32_t l;
			if (tot - k < 4 || m->n >= PANEL_MAX_CAMPOS) {
				free(nuevo);
				msg_lib(m);
				return -1;
			}
			l = lee32((unsigned char *)orig + k);
			k += 4;
			if (l > tot - k) {
				free(nuevo);
				msg_lib(m);
				return -1;
			}
			memcpy(nuevo + w, orig + k, l);
			nuevo[w + l] = 0;
			m->v[m->n] = nuevo + w;
			m->l[m->n] = l;
			m->n++;
			w += l + 1;
			k += l;
		}
		free(orig);
		m->buf = nuevo;
	}
	return 0;
}

void msg_lib(msg *m)
{
	free(m->buf);
	memset(m, 0, sizeof *m);
}

const char *msg_arg(const msg *m, int desde, const char *clave, uint32_t *l)
{
	size_t nc = strlen(clave);
	int i;
	for (i = desde; i < m->n; i++)
		if (m->l[i] > nc && !memcmp(m->v[i], clave, nc) && m->v[i][nc] == '=') {
			if (l)
				*l = m->l[i] - nc - 1;
			return m->v[i] + nc + 1;
		}
	if (l)
		*l = 0;
	return 0;
}

/* ---- HTTP ---- */
static int hexv(int c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

int url_dec(const char *s, size_t n, char *d, size_t cabe)
{
	size_t i, k = 0;
	for (i = 0; i < n; i++) {
		int c = (unsigned char)s[i];
		if (c == '+')
			c = ' ';
		else if (c == '%') {
			int a, b;
			if (i + 2 >= n)
				return -1;
			a = hexv((unsigned char)s[i + 1]);
			b = hexv((unsigned char)s[i + 2]);
			if (a < 0 || b < 0)
				return -1;
			c = a * 16 + b;
			i += 2;
		}
		if (c == 0)
			return -1;		/* nada de NUL dentro */
		if (k + 1 >= cabe)
			return -1;
		d[k++] = (char)c;
	}
	d[k] = 0;
	return (int)k;
}

int form_val(const char *f, size_t n, const char *clave, char *d, size_t cabe)
{
	size_t nc = strlen(clave), i = 0;
	while (i < n) {
		size_t fin = i, ig;
		while (fin < n && f[fin] != '&')
			fin++;
		ig = i;
		while (ig < fin && f[ig] != '=')
			ig++;
		if (ig - i == nc && !memcmp(f + i, clave, nc)) {
			if (ig >= fin) {
				if (cabe)
					d[0] = 0;
				return 1;
			}
			return url_dec(f + ig + 1, fin - ig - 1, d, cabe) >= 0;
		}
		i = fin + 1;
	}
	if (cabe)
		d[0] = 0;
	return 0;
}

static int cab_es(const char *l, size_t n, const char *nombre, const char **v, size_t *nv)
{
	size_t k = strlen(nombre);
	if (n <= k || l[k] != ':' || strncasecmp(l, nombre, k))
		return 0;
	l += k + 1;
	n -= k + 1;
	while (n && (*l == ' ' || *l == '\t'))
		l++, n--;
	while (n && (l[n - 1] == ' ' || l[n - 1] == '\t'))
		n--;
	*v = l;
	*nv = n;
	return 1;
}

static int pon_cab(char *d, size_t cabe, const char *v, size_t n)
{
	size_t i;
	if (n >= cabe)
		return -1;
	for (i = 0; i < n; i++)
		if ((unsigned char)v[i] < 0x20 || v[i] == 0x7f)
			return -1;
	memcpy(d, v, n);
	d[n] = 0;
	return 0;
}

int http_analiza(const char *cab, size_t n, http_pet *p, size_t max_cuerpo)
{
	const char *l = cab, *fin = cab + n, *e, *sp1, *sp2;
	size_t ln;
	int lineas = 0, hay_host = 0;
	memset(p, 0, sizeof *p);
	/* la primera línea: MÉTODO RUTA HTTP/1.x */
	e = memchr(l, '\n', fin - l);
	if (!e)
		return 400;
	ln = e - l;
	if (ln && l[ln - 1] == '\r')
		ln--;
	sp1 = memchr(l, ' ', ln);
	if (!sp1 || sp1 == l || sp1 - l >= (long)sizeof p->metodo)
		return 400;
	sp2 = memchr(sp1 + 1, ' ', ln - (sp1 + 1 - l));
	if (!sp2)
		return 400;
	memcpy(p->metodo, l, sp1 - l);
	p->metodo[sp1 - l] = 0;
	{
		size_t i;
		for (i = 0; p->metodo[i]; i++)
			if (p->metodo[i] < 'A' || p->metodo[i] > 'Z')
				return 400;
	}
	if (strcmp(p->metodo, "GET") && strcmp(p->metodo, "POST") && strcmp(p->metodo, "HEAD"))
		return 405;
	{
		const char *ver = sp2 + 1;
		size_t nv = ln - (ver - l);
		if (nv == 8 && !memcmp(ver, "HTTP/1.1", 8))
			;
		else if (nv == 8 && !memcmp(ver, "HTTP/1.0", 8))
			p->cerrar = 1;
		else if (nv >= 5 && !memcmp(ver, "HTTP/", 5))
			return 505;
		else
			return 400;
	}
	{
		const char *u = sp1 + 1, *q;
		size_t nu = sp2 - u, nr;
		size_t i;
		if (!nu || u[0] != '/')
			return 400;
		for (i = 0; i < nu; i++)
			if ((unsigned char)u[i] <= 0x20 || u[i] == 0x7f || u[i] == '#')
				return 400;
		q = memchr(u, '?', nu);
		nr = q ? (size_t)(q - u) : nu;
		if (nr >= sizeof p->ruta)
			return 414;
		/* la ruta, decodificada, sin «..» ni NUL */
		if (url_dec(u, nr, p->ruta, sizeof p->ruta) < 0)
			return 400;
		if (strstr(p->ruta, "..") || strchr(p->ruta, '\\') || strstr(p->ruta, "//"))
			return 400;
		if (q) {
			if (nu - nr - 1 >= sizeof p->consulta)
				return 414;
			memcpy(p->consulta, q + 1, nu - nr - 1);
			p->consulta[nu - nr - 1] = 0;
		}
	}
	l = e + 1;
	/* las cabeceras */
	for (;;) {
		const char *v;
		size_t nv;
		e = memchr(l, '\n', fin - l);
		if (!e)
			return 400;
		ln = e - l;
		if (ln && l[ln - 1] == '\r')
			ln--;
		if (!ln)
			break;
		if (++lineas > 64)
			return 431;
		if (l[0] == ' ' || l[0] == '\t')
			return 400;		/* (las cabeceras partidas, obs-fold: no) */
		{
			const char *dp = memchr(l, ':', ln);
			size_t i;
			if (!dp || dp == l)
				return 400;
			for (i = 0; l + i < dp; i++)
				if (!((l[i] >= 'a' && l[i] <= 'z') || (l[i] >= 'A' && l[i] <= 'Z') || (l[i] >= '0' && l[i] <= '9') || l[i] == '-' || l[i] == '_'))
					return 400;
		}
		if (cab_es(l, ln, "Content-Length", &v, &nv)) {
			size_t i, x = 0;
			if (p->hay_largo || !nv || nv > 12)
				return 400;	/* (dos Content-Length: el contrabando de peticiones) */
			for (i = 0; i < nv; i++) {
				if (v[i] < '0' || v[i] > '9')
					return 400;
				x = x * 10 + (v[i] - '0');
			}
			if (x > max_cuerpo)
				return 413;
			p->largo = x;
			p->hay_largo = 1;
		} else if (cab_es(l, ln, "Transfer-Encoding", &v, &nv))
			return 501;		/* (nada de chunked: con Content-Length) */
		else if (cab_es(l, ln, "Connection", &v, &nv)) {
			if (nv == 5 && !strncasecmp(v, "close", 5))
				p->cerrar = 1;
		} else if (cab_es(l, ln, "Cookie", &v, &nv)) {
			/* la nuestra: __Host-hispa=... */
			const char *c = v, *cf = v + nv;
			while (c < cf) {
				const char *pc = memchr(c, ';', cf - c), *ig;
				size_t nc;
				if (!pc)
					pc = cf;
				while (c < pc && *c == ' ')
					c++;
				nc = pc - c;
				ig = memchr(c, '=', nc);
				if (ig && ig - c == 12 && !memcmp(c, "__Host-hispa", 12)) {
					size_t nval = pc - ig - 1;
					if (pon_cab(p->galleta, sizeof p->galleta, ig + 1, nval) < 0)
						return 400;
				}
				c = pc + 1;
			}
		} else if (cab_es(l, ln, "X-Hispa-CSRF", &v, &nv)) {
			if (pon_cab(p->csrf, sizeof p->csrf, v, nv) < 0)
				return 400;
		} else if (cab_es(l, ln, "Origin", &v, &nv)) {
			if (pon_cab(p->origen, sizeof p->origen, v, nv) < 0)
				return 400;
		} else if (cab_es(l, ln, "Sec-Fetch-Site", &v, &nv)) {
			if (pon_cab(p->sitio, sizeof p->sitio, v, nv) < 0)
				return 400;
		} else if (cab_es(l, ln, "X-Hispa-Cliente", &v, &nv)) {
			/* (mTLS) la pone el nginx del panel (y quita la del cliente);
			 * dos veces, o con algo raro, no */
			if (p->n_cliente++ || pon_cab(p->cliente, sizeof p->cliente, v, nv) < 0)
				return 400;
		} else if (cab_es(l, ln, "X-Real-IP", &v, &nv)) {
			if (pon_cab(p->real_ip, sizeof p->real_ip, v, nv) < 0)
				return 400;
		} else if (cab_es(l, ln, "Sec-WebSocket-Key", &v, &nv)) {
			if (pon_cab(p->ws_clave, sizeof p->ws_clave, v, nv) < 0)
				return 400;
		} else if (cab_es(l, ln, "Sec-WebSocket-Version", &v, &nv)) {
			if (pon_cab(p->ws_version, sizeof p->ws_version, v, nv) < 0)
				return 400;
		} else if (cab_es(l, ln, "Sec-WebSocket-Protocol", &v, &nv)) {
			if (pon_cab(p->ws_proto, sizeof p->ws_proto, v, nv) < 0)
				return 400;
		} else if (cab_es(l, ln, "User-Agent", &v, &nv)) {
			if (nv >= sizeof p->navegador)
				nv = sizeof p->navegador - 1;
			if (pon_cab(p->navegador, sizeof p->navegador, v, nv) < 0)
				p->navegador[0] = 0;
		} else if (cab_es(l, ln, "Host", &v, &nv)) {
			if (hay_host++ || pon_cab(p->host, sizeof p->host, v, nv) < 0)
				return 400;
		} else if (cab_es(l, ln, "Content-Type", &v, &nv)) {
			if (nv >= sizeof p->tipo)
				nv = sizeof p->tipo - 1;
			if (pon_cab(p->tipo, sizeof p->tipo, v, nv) < 0)
				return 400;
		} else if (cab_es(l, ln, "Upgrade", &v, &nv)) {
			if (nv >= sizeof p->upgrade)
				nv = sizeof p->upgrade - 1;
			if (pon_cab(p->upgrade, sizeof p->upgrade, v, nv) < 0)
				return 400;
		}
		l = e + 1;
	}
	if (!p->cerrar && !hay_host)
		return 400;		/* HTTP/1.1 sin Host */
	if (!strcmp(p->metodo, "POST") && !p->hay_largo)
		return 411;
	if (strcmp(p->metodo, "POST") && p->largo)
		return 400;
	return 0;
}

/* ---- las rutas de Archivos ---- */
int ruta_dentro(const char *base, const char *rel, char *d, size_t cabe)
{
	size_t k, i = 0;
	int n = 0;
	k = strlen(base);
	if (k + 1 >= cabe)
		return -1;
	memcpy(d, base, k);
	while (rel[i] == '/')
		i++;
	while (rel[i]) {
		size_t j = i;
		while (rel[j] && rel[j] != '/')
			j++;
		if (j - i == 0) {
			return -1;	/* «//» */
		}
		if ((j - i == 1 && rel[i] == '.') || (j - i == 2 && rel[i] == '.' && rel[i + 1] == '.'))
			return -1;
		{
			size_t x;
			for (x = i; x < j; x++)
				if ((unsigned char)rel[x] < 0x20 || rel[x] == 0x7f || rel[x] == '\\')
					return -1;
		}
		if (j - i > 255 || k + 1 + (j - i) + 1 >= cabe)
			return -1;
		d[k++] = '/';
		memcpy(d + k, rel + i, j - i);
		k += j - i;
		n++;
		i = j;
		if (rel[i] == '/') {
			i++;
			if (!rel[i])
				break;	/* (una «/» al final, vale) */
		}
	}
	d[k] = 0;
	return 0;
}

/* ---- el crontab ---- */
static int campo_cron(const char **s, int lo, int hi, uint64_t *bits, int *todos)
{
	const char *p = *s;
	uint64_t b = 0;
	*todos = 0;
	while (*p == ' ' || *p == '\t')
		p++;
	if (!*p)
		return -1;
	for (;;) {
		int a, z, paso = 1;
		if (*p == '*') {
			a = lo;
			z = hi;
			p++;
			if (*p != '/')
				*todos = 1;
		} else if (*p >= '0' && *p <= '9') {
			a = 0;
			while (*p >= '0' && *p <= '9' && a < 1000)
				a = a * 10 + (*p++ - '0');
			z = a;
			if (*p == '-') {
				p++;
				if (*p < '0' || *p > '9')
					return -1;
				z = 0;
				while (*p >= '0' && *p <= '9' && z < 1000)
					z = z * 10 + (*p++ - '0');
			}
		} else
			return -1;
		if (*p == '/') {
			p++;
			if (*p < '1' || *p > '9')
				return -1;
			paso = 0;
			while (*p >= '0' && *p <= '9' && paso < 1000)
				paso = paso * 10 + (*p++ - '0');
			if (!paso)
				return -1;
			*todos = 0;
		}
		if (a < lo || z > hi || a > z)
			return -1;
		for (; a <= z; a += paso)
			b |= (uint64_t)1 << a;
		if (*p == ',') {
			p++;
			*todos = 0;
			continue;
		}
		break;
	}
	if (*p && *p != ' ' && *p != '\t')
		return -1;
	*bits = b;
	*s = p;
	return 0;
}

int cron_analiza(const char *s, cron_cuando *c, const char **resto)
{
	uint64_t b;
	int t;
	memset(c, 0, sizeof *c);
	if (campo_cron(&s, 0, 59, &b, &t) < 0)
		return -1;
	c->min = b;
	if (campo_cron(&s, 0, 23, &b, &t) < 0)
		return -1;
	c->hora = (uint32_t)b;
	if (campo_cron(&s, 1, 31, &b, &t) < 0)
		return -1;
	c->dia = (uint32_t)b;
	c->dia_todos = t;
	if (campo_cron(&s, 1, 12, &b, &t) < 0)
		return -1;
	c->mes = (uint16_t)b;
	if (campo_cron(&s, 0, 7, &b, &t) < 0)
		return -1;
	if (b & (1u << 7))
		b |= 1;
	c->sem = (uint8_t)(b & 0x7f);
	c->sem_todos = t;
	while (*s == ' ' || *s == '\t')
		s++;
	if (resto)
		*resto = s;
	return 0;
}

int cron_toca(const cron_cuando *c, int min, int hora, int dia, int mes, int sem)
{
	int d_ok, s_ok;
	if (!(c->min >> min & 1) || !(c->hora >> hora & 1) || !(c->mes >> mes & 1))
		return 0;
	d_ok = c->dia >> dia & 1;
	s_ok = c->sem >> sem & 1;
	/* la regla de crontab: con los dos restringidos, cualquiera de los dos */
	if (!c->dia_todos && !c->sem_todos)
		return d_ok || s_ok;
	return d_ok && s_ok;
}

/* ---- pasar un descriptor por un socket de Unix (la terminal) ---- */
int manda_fd(int sock, int fd)
{
	char b = 'T', c[CMSG_SPACE(sizeof(int))];
	struct iovec io = { &b, 1 };
	struct msghdr m;
	struct cmsghdr *cm;
	memset(&m, 0, sizeof m);
	memset(c, 0, sizeof c);
	m.msg_iov = &io;
	m.msg_iovlen = 1;
	m.msg_control = c;
	m.msg_controllen = sizeof c;
	cm = CMSG_FIRSTHDR(&m);
	cm->cmsg_level = SOL_SOCKET;
	cm->cmsg_type = SCM_RIGHTS;
	cm->cmsg_len = CMSG_LEN(sizeof(int));
	memcpy(CMSG_DATA(cm), &fd, sizeof(int));
	return sendmsg(sock, &m, MSG_NOSIGNAL) == 1 ? 0 : -1;
}

int recibe_fd(int sock, int plazo_ms)
{
	char b, c[CMSG_SPACE(sizeof(int))];
	struct iovec io = { &b, 1 };
	struct msghdr m;
	struct cmsghdr *cm;
	struct pollfd q = { sock, POLLIN, 0 };
	int fd = -1;
	if (poll(&q, 1, plazo_ms) <= 0)
		return -1;
	memset(&m, 0, sizeof m);
	m.msg_iov = &io;
	m.msg_iovlen = 1;
	m.msg_control = c;
	m.msg_controllen = sizeof c;
	if (recvmsg(sock, &m, MSG_CMSG_CLOEXEC) != 1)
		return -1;
	for (cm = CMSG_FIRSTHDR(&m); cm; cm = CMSG_NXTHDR(&m, cm))
		if (cm->cmsg_level == SOL_SOCKET && cm->cmsg_type == SCM_RIGHTS && cm->cmsg_len == CMSG_LEN(sizeof(int)))
			memcpy(&fd, CMSG_DATA(cm), sizeof(int));
	return fd;
}

/* ---- la huella del certificado (la que enseñan los navegadores) ---- */
int huella_pem(const char *pem, char *d, size_t cabe)
{
	const char *a = strstr(pem, "-----BEGIN CERTIFICATE-----"), *b;
	char *t;
	uint8_t *der, h[32];
	int n, i;
	if (!a || cabe < 96)
		return -1;
	a += 27;
	b = strstr(a, "-----END CERTIFICATE-----");
	if (!b || b - a > 65536)
		return -1;
	t = malloc((size_t)(b - a) + 1);
	der = malloc((size_t)(b - a));
	if (!t || !der) {
		free(t);
		free(der);
		return -1;
	}
	memcpy(t, a, (size_t)(b - a));
	t[b - a] = 0;
	n = base64_dec(t, der, (size_t)(b - a));
	if (n > 0)
		sha256(der, (size_t)n, h);
	free(t);
	free(der);
	if (n <= 0)
		return -1;
	for (i = 0; i < 32; i++)
		snprintf(d + 3 * i, cabe - 3 * i, i < 31 ? "%02X:" : "%02X", h[i]);
	return 0;
}
