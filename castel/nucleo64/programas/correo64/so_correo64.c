/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/so_correo64.c - Correo 64: lo que el motor del
 * Correo (castel/nucleo32/correo/so.h) pide al sistema, en Hispa-64 y en
 * Linux (las pruebas): POSIX y, para las conexiones, comun64/tls64.c
 * (BearSSL), con el STARTTLS hecho aquí (lo plano de antes no lo ve el
 * motor, como con TLS.BIN en Hispa-Pentium). Se compila con renombra.h: sus
 * funciones se llaman cso_*.
 *
 * La carpeta del correo: $CORREO_DATOS (las pruebas) o $HOME/.config/correo
 * (0700: la contraseña, si se recuerda, va dentro, en un archivo 0600); sin
 * casa, /tmp/correo-UID. Los adjuntos que se abren con otro programa,
 * en su carpeta «paso» (que se vacía al salir); los que se guardan, en
 * $HOME/Documentos (o la casa).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <poll.h>
#include <spawn.h>
#include <netdb.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "so.h"
#include "tls64.h"
#include "correo64.h"

extern char **environ;

/* ---- la memoria ---- */
void *so_pide(size_t n) { return malloc(n ? n : 1); }
void *so_repide(void *p, size_t n) { return realloc(p, n ? n : 1); }
void so_suelta(void *p) { free(p); }
u32 so_memoria_usada(void) { return 0; }

/* ---- los archivos ---- */
char so_barra(void) { return '/'; }

u8 *so_lee_archivo(const char *ruta, u32 *largo, u32 max)
{
	int fd = open(ruta, O_RDONLY | O_CLOEXEC);
	struct stat s;
	u8 *d;
	size_t k = 0;

	*largo = 0;
	if (fd < 0)
		return NULL;
	if (fstat(fd, &s) || s.st_size < 0 || (u64)s.st_size > max || S_ISDIR(s.st_mode)) {
		close(fd);
		return NULL;
	}
	d = malloc((size_t)s.st_size + 1);
	if (!d) {
		close(fd);
		return NULL;
	}
	while (k < (size_t)s.st_size) {
		ssize_t r = read(fd, d + k, (size_t)s.st_size - k);

		if (r <= 0) {
			if (r < 0 && errno == EINTR)
				continue;
			break;
		}
		k += (size_t)r;
	}
	close(fd);
	if (k != (size_t)s.st_size) {
		free(d);
		return NULL;
	}
	d[k] = 0;
	*largo = (u32)k;
	return d;
}

void *so_abre(const char *ruta, int modo)
{
	int fl = modo == SO_CREAR ? O_RDWR | O_CREAT | O_TRUNC : modo == SO_ANADIR ? O_WRONLY | O_CREAT | O_APPEND :
		 modo == SO_CAMBIAR ? O_RDWR | O_CREAT : O_RDONLY;
	int fd = open(ruta, fl | O_CLOEXEC, 0600);

	if (fd < 0)
		return NULL;
	return (void *)(intptr_t)(fd + 1);
}

#define FD(f) ((int)(intptr_t)(f) - 1)
int so_lee(void *f, void *d, u32 n)
{
	ssize_t r;

	do
		r = read(FD(f), d, n);
	while (r < 0 && errno == EINTR);
	return r < 0 ? -1 : (int)r;
}

int so_escribe(void *f, const void *d, u32 n)
{
	const u8 *p = d;

	while (n) {
		ssize_t r = write(FD(f), p, n);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return -1;
		p += r;
		n -= (u32)r;
	}
	return 0;
}

int so_posicion(void *f, u32 pos) { return lseek(FD(f), pos, SEEK_SET) == (off_t)pos ? 0 : -1; }
u32 so_largo(void *f) { struct stat s; return fstat(FD(f), &s) ? 0 : (u32)s.st_size; }

int so_cierra(void *f)
{
	int fd;

	if (!f)
		return -1;
	fd = FD(f);
	/* lo del almacén, al disco de verdad antes de dar por hecho */
	fsync(fd);
	return close(fd);
}

int so_borra(const char *ruta) { return unlink(ruta); }
int so_renombra(const char *de, const char *a) { return rename(de, a); }
int so_haz_carpeta(const char *ruta) { return mkdir(ruta, 0700) == 0 || errno == EEXIST ? 0 : -1; }

int so_existe(const char *ruta, int *es_carpeta)
{
	struct stat s;

	if (stat(ruta, &s))
		return 0;
	if (es_carpeta)
		*es_carpeta = S_ISDIR(s.st_mode);
	return 1;
}

int so_carpeta(const char *ruta, int (*f)(void *u, const char *nombre, u32 tam, int es_carpeta), void *u)
{
	DIR *d = opendir(ruta);
	struct dirent *e;

	if (!d)
		return -1;
	while ((e = readdir(d))) {
		char r[1024];
		struct stat s;

		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		snprintf(r, sizeof r, "%s/%s", ruta, e->d_name);
		if (stat(r, &s))
			continue;
		if (f(u, e->d_name, (u32)s.st_size, S_ISDIR(s.st_mode)))
			break;
	}
	closedir(d);
	return 0;
}

/* $HOME/.config/NOMBRE (hecha), o /tmp/NOMBRE-UID sin casa de escribir */
int c64_carpeta_config(const char *nombre, char *d, int cabe)
{
	const char *h = getenv("HOME");
	char c[400];

	/* (sin casa, o con HOME=/ como en la consola sin usuarios: /tmp) */
	if (h && h[0] && strcmp(h, "/") && access(h, W_OK) == 0) {
		snprintf(c, sizeof c, "%s/.config", h);
		mkdir(c, 0700);
		snprintf(d, (size_t)cabe, "%s/%s", c, nombre);
		if (mkdir(d, 0700) && errno != EEXIST)
			snprintf(d, (size_t)cabe, "/tmp/%s-%u", nombre, (unsigned)getuid());
	} else
		snprintf(d, (size_t)cabe, "/tmp/%s-%u", nombre, (unsigned)getuid());
	if (mkdir(d, 0700) && errno != EEXIST)
		return -1;
	chmod(d, 0700);
	return 0;
}

int so_carpeta_datos(char *d, int cabe)
{
	const char *e = getenv("CORREO_DATOS");

	if (e && e[0]) {
		snprintf(d, (size_t)cabe, "%s", e);
		return so_haz_carpeta(d);
	}
	return c64_carpeta_config("correo", d, cabe);
}

int so_carpeta_paso(char *d, int cabe)
{
	char t[300];

	if (so_carpeta_datos(t, sizeof t))
		return -1;
	snprintf(d, (size_t)cabe, "%s/paso", t);
	return so_haz_carpeta(d);
}

int so_carpeta_documentos(char *d, int cabe)
{
	const char *h = getenv("HOME");
	char t[300];

	if (h && h[0] && strcmp(h, "/") && access(h, W_OK) == 0) {
		snprintf(t, sizeof t, "%s/Documentos", h);
		if (so_haz_carpeta(t) == 0) {
			snprintf(d, (size_t)cabe, "%s", t);
			return 0;
		}
		snprintf(d, (size_t)cabe, "%s", h);
		return 0;
	}
	return so_carpeta_paso(d, cabe);
}

/* ---- el tiempo ---- */
static u64 ms_ahora(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (u64)t.tv_sec * 1000 + (u64)t.tv_nsec / 1000000;
}

u32 so_tics(void) { return (u32)(ms_ahora() / 10); }
u32 so_hz(void) { return 100; }
void so_duerme(u32 ms) { usleep(ms * 1000); }

i64 so_ahora(void)
{
	const char *e = getenv("CORREO_AHORA");

	return e ? strtoll(e, NULL, 10) : (i64)time(NULL);
}

int so_zona(i64 cuando)
{
	time_t t = (time_t)cuando;
	struct tm m;

	if (getenv("CORREO_ZONA"))
		return atoi(getenv("CORREO_ZONA"));
	if (!localtime_r(&t, &m))
		return 60;
	return (int)(m.tm_gmtoff / 60);
}

void so_azar(void *d, u32 n)
{
	if (tls64_azar(d, n)) {
		u8 *p = d;
		u64 x = ms_ahora() ^ ((u64)getpid() << 32);

		while (n--) {
			x = x * 6364136223846793005ULL + 1442695040888963407ULL;
			*p++ = (u8)(x >> 56);
		}
	}
}

void so_apunta(const char *f, ...)
{
	va_list a;

	if (getenv("CORREO_CALLA"))
		return;
	va_start(a, f);
	fputs("correo: ", stderr);
	vfprintf(stderr, f, a);
	fputc('\n', stderr);
	va_end(a);
}

void so_dice(const char *t)
{
	fputs(t, stdout);
	fflush(stdout);
}

/* ---- la red ---- */
#define N_CON 8
static struct {
	int fd, usada, cerrada;
	tls64 *t;
} cons[N_CON];
/* el último certificado desconocido (para «Confiar en este certificado») */
int c64_cert_desconocido;

static int renglon_plano(int fd, char *b, int cabe)
{
	int k = 0;

	while (k + 1 < cabe) {
		struct pollfd q = { fd, POLLIN, 0 };
		char c;

		if (poll(&q, 1, 15000) != 1 || read(fd, &c, 1) != 1)
			return -1;
		b[k++] = c;
		if (c == '\n') {
			b[k] = 0;
			return k;
		}
	}
	return -1;		/* (un renglón de más de lo que cabe: no se sigue) */
}

static int hay_mas(int fd)
{
	struct pollfd q = { fd, POLLIN, 0 };

	return poll(&q, 1, 50) == 1;
}

static int escribe_todo(int fd, const char *t)
{
	size_t n = strlen(t);

	return write(fd, t, n) == (ssize_t)n ? 0 : -1;
}

/* lo plano de antes del STARTTLS (sin leer nada de más: lo que llegara
 * detrás del «sí» sería una inyección, y se corta) */
static int starttls(int fd, int modo, char *error, int cabe)
{
	char b[1024];
	int hay = 0;

	for (;;) {
		if (renglon_plano(fd, b, sizeof b) < 0)
			goto mudo;
		if (modo == SO_STARTTLS_IMAP ? strncmp(b, "* OK", 4) : modo == SO_STARTTLS_POP3 ? strncmp(b, "+OK", 3) : strncmp(b, "220", 3)) {
			snprintf(error, (size_t)cabe, "STARTTLS: el servidor de correo no saluda bien.");
			return SO_E_TLS;
		}
		if (!(modo == SO_STARTTLS_SMTP && b[3] == '-'))
			break;
	}
	if (modo == SO_STARTTLS_SMTP) {
		if (escribe_todo(fd, "EHLO hispa-64\r\n"))
			goto mudo;
		for (;;) {
			if (renglon_plano(fd, b, sizeof b) < 0)
				goto mudo;
			if (strncmp(b, "250", 3)) {
				snprintf(error, (size_t)cabe, "STARTTLS: el servidor no acepta EHLO.");
				return SO_E_TLS;
			}
			if (!strncasecmp(b + 4, "STARTTLS", 8))
				hay = 1;
			if (b[3] != '-')
				break;
		}
		if (!hay)
			goto sin;
	}
	if (escribe_todo(fd, modo == SO_STARTTLS_IMAP ? "h1 STARTTLS\r\n" : modo == SO_STARTTLS_POP3 ? "STLS\r\n" : "STARTTLS\r\n"))
		goto mudo;
	for (;;) {
		if (renglon_plano(fd, b, sizeof b) < 0)
			goto mudo;
		if (modo == SO_STARTTLS_IMAP && b[0] == '*')
			continue;
		break;
	}
	if (modo == SO_STARTTLS_IMAP ? strncmp(b, "h1 OK", 5) : modo == SO_STARTTLS_POP3 ? strncmp(b, "+OK", 3) : strncmp(b, "220", 3))
		goto sin;
	if (hay_mas(fd)) {
		snprintf(error, (size_t)cabe, "STARTTLS: el servidor manda de más detrás del «sí»: no se sigue.");
		return SO_E_TLS;
	}
	return 0;
sin:
	snprintf(error, (size_t)cabe, "El servidor de correo no ofrece STARTTLS: la conexión iría sin cifrar.");
	return SO_E_STARTTLS;
mudo:
	snprintf(error, (size_t)cabe, "STARTTLS: el servidor de correo no contesta.");
	return SO_E_CONEXION;
}

int so_conecta(const char *servidor, u32 puerto, int modo, u32 espera_ms, char *error, int cabe)
{
	int fd, k, e;
	tls64 *t = NULL;
	char tmp[300];

	if (!error) {
		error = tmp;
		cabe = sizeof tmp;
	}
	error[0] = 0;
	c64_cert_desconocido = 0;
	for (k = 0; k < N_CON && cons[k].usada; k++)
		;
	if (k == N_CON)
		return SO_E_OTRO;
	fd = red64_tcp(servidor, puerto, espera_ms ? (int)espera_ms : 20000, error, cabe);
	if (fd < 0)
		return fd;
	if (modo >= SO_STARTTLS_IMAP && modo <= SO_STARTTLS_POP3) {
		e = starttls(fd, modo, error, cabe);
		if (e) {
			close(fd);
			return e;
		}
	}
	if (modo != SO_PLANO) {
		int cod;

		t = tls64_abre(fd, servidor, espera_ms ? (int)espera_ms : 20000, &cod, error, cabe);
		if (!t) {
			close(fd);
			if (cod == TLS64_E_DESCONOCIDO) {
				c64_cert_desconocido = 1;
				return SO_E_CERTIFICADO;
			}
			return cod == TLS64_E_CERTIFICADO ? SO_E_CERTIFICADO : SO_E_TLS;
		}
	}
	cons[k].fd = fd;
	cons[k].t = t;
	cons[k].usada = 1;
	cons[k].cerrada = 0;
	return k + 1;
}

int so_envia(int c, const void *d, u32 n)
{
	const u8 *p = d;

	if (c < 1 || c > N_CON || !cons[c - 1].usada)
		return SO_E_OTRO;
	if (cons[c - 1].t)
		return tls64_envia(cons[c - 1].t, d, n) ? SO_E_CORTADA : 0;
	while (n) {
		ssize_t r = write(cons[c - 1].fd, p, n);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return SO_E_CORTADA;
		p += r;
		n -= (u32)r;
	}
	return 0;
}

int so_recibe(int c, void *d, u32 cabe, u32 espera_ms)
{
	int r;

	if (c < 1 || c > N_CON || !cons[c - 1].usada)
		return SO_E_OTRO;
	if (cons[c - 1].cerrada)
		return 0;
	if (cons[c - 1].t) {
		r = tls64_recibe(cons[c - 1].t, d, cabe, (int)espera_ms);
		if (r == TLS64_ESPERA)
			return SO_E_ESPERA;
		if (r == 0)
			cons[c - 1].cerrada = 1;
		return r < 0 ? SO_E_CORTADA : r;
	}
	{
		struct pollfd q = { cons[c - 1].fd, POLLIN, 0 };

		if (poll(&q, 1, (int)espera_ms) != 1)
			return SO_E_ESPERA;
	}
	do
		r = (int)read(cons[c - 1].fd, d, cabe);
	while (r < 0 && errno == EINTR);
	if (r < 0)
		return SO_E_CORTADA;
	if (r == 0)
		cons[c - 1].cerrada = 1;
	return r;
}

void so_cierra_con(int c)
{
	if (c < 1 || c > N_CON || !cons[c - 1].usada)
		return;
	if (cons[c - 1].t)
		tls64_cierra(cons[c - 1].t);	/* (cierra también el descriptor) */
	else
		close(cons[c - 1].fd);
	cons[c - 1].t = NULL;
	cons[c - 1].usada = 0;
}

int so_cifrado(int c, char *d, int cabe)
{
	if (c < 1 || c > N_CON || !cons[c - 1].usada || !cons[c - 1].t)
		return 0;
	snprintf(d, (size_t)cabe, "%s", tls64_cifrado(cons[c - 1].t));
	return 1;
}

/* el servidor DNS del equipo (el primer «nameserver» de /etc/resolv.conf) */
static int servidor_dns(struct sockaddr_storage *a, socklen_t *l)
{
	FILE *f = fopen("/etc/resolv.conf", "r");
	char r[256], ip[64];

	if (!f)
		return -1;
	while (fgets(r, sizeof r, f))
		if (sscanf(r, " nameserver %63s", ip) == 1) {
			struct sockaddr_in *v4 = (void *)a;
			struct sockaddr_in6 *v6 = (void *)a;

			fclose(f);
			memset(a, 0, sizeof *a);
			if (inet_pton(AF_INET, ip, &v4->sin_addr) == 1) {
				v4->sin_family = AF_INET;
				v4->sin_port = htons(53);
				*l = sizeof *v4;
				return 0;
			}
			if (inet_pton(AF_INET6, ip, &v6->sin6_addr) == 1) {
				v6->sin6_family = AF_INET6;
				v6->sin6_port = htons(53);
				*l = sizeof *v6;
				return 0;
			}
			return -1;
		}
	fclose(f);
	return -1;
}

int so_dns(const u8 *pregunta, u32 n, u8 *respuesta, u32 cabe, u32 espera_ms)
{
	struct sockaddr_storage a;
	socklen_t l;
	struct pollfd q;
	int fd, r;

	if (servidor_dns(&a, &l))
		return -1;
	fd = socket(a.ss_family, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return -1;
	if (sendto(fd, pregunta, n, 0, (struct sockaddr *)&a, l) != (ssize_t)n) {
		close(fd);
		return -1;
	}
	q.fd = fd;
	q.events = POLLIN;
	r = poll(&q, 1, (int)espera_ms) == 1 ? (int)recv(fd, respuesta, cabe, 0) : -1;
	close(fd);
	return r;
}

int so_hay_red(void)
{
	/* si hay una ruta por defecto (/proc/net/route en Linux; en Hispa-64, si
	 * se puede abrir un socket UDP «conectado» a fuera) */
	struct sockaddr_in a;
	int fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0), r;

	if (fd < 0)
		return 0;
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(53);
	a.sin_addr.s_addr = htonl(0x01010101);
	r = connect(fd, (struct sockaddr *)&a, sizeof a) == 0;
	close(fd);
	return r;
}

/* ---- los otros programas ---- */
static int trocea(char *t, char **v, int max)
{
	int n = 0;

	while (*t && n < max) {
		while (*t == ' ')
			t++;
		if (!*t)
			break;
		if (*t == '"') {
			v[n++] = ++t;
			while (*t && *t != '"')
				t++;
		} else {
			v[n++] = t;
			while (*t && *t != ' ')
				t++;
		}
		if (*t)
			*t++ = 0;
	}
	v[n] = NULL;
	return n;
}

static int lanza_(const char *programa, const char *argumentos, pid_t *h)
{
	char t[1200], *v[20];

	snprintf(t, sizeof t, "%s", argumentos ? argumentos : "");
	v[0] = (char *)programa;
	trocea(t, v + 1, 18);
	return posix_spawn(h, programa, NULL, NULL, v, environ);
}

int so_lanza_espera(const char *programa, const char *argumentos)
{
	pid_t h;
	int st;

	if (lanza_(programa, argumentos, &h))
		return -1;
	if (waitpid(h, &st, 0) != h)
		return -1;
	return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

int so_lanza(const char *programa, const char *argumentos)
{
	pid_t h;

	return lanza_(programa, argumentos, &h) ? -1 : 0;
}

int so_programa(const char *nombre, char *ruta, int cabe)
{
	const char *e = getenv("CORREO_PROGRAMAS");
	char n[64];
	int i;

	for (i = 0; nombre[i] && nombre[i] != '.' && i < 63; i++)
		n[i] = nombre[i];
	n[i] = 0;
	if (e) {
		snprintf(ruta, (size_t)cabe, "%s/%s", e, n);
		if (access(ruta, X_OK) == 0)
			return 1;
	}
	snprintf(ruta, (size_t)cabe, "/%s", n);
	if (access(ruta, X_OK) == 0)
		return 1;
	snprintf(ruta, (size_t)cabe, "/sistema/%s", n);
	return access(ruta, X_OK) == 0;
}

char *c64_args;
int so_argumentos(char *d, int cabe)
{
	return snprintf(d, (size_t)cabe, "%s", c64_args ? c64_args : "");
}

/* el portapapeles: lo da la ventana (ventana.c, con el de VENTANAS) */
int so_al_portapapeles(const char *t, u32 n) { return c64_al_portapapeles(t, n); }
char *so_del_portapapeles(u32 *n) { return c64_del_portapapeles(n); }
void so_puntero_zona(int x, int y, int an, int al, int forma) { (void)x, (void)y, (void)an, (void)al, (void)forma; }
