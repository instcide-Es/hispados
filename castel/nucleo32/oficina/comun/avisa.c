/* avisa.c - Hispa-64: las notificaciones, el lado de los programas
 * (avisa.h; [0.14] el único sistema de avisos de Hispa-64).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "avisa.h"

const char *const avisa_iconos[AV_N] = { "info", "hecho", "aviso", "error", "correo", "calendario", "descarga", "captura", "bateria", "reloj", "escudo" };

int avisa_icono_de(const char *n)
{
	int i;

	for (i = 0; i < AV_N; i++)
		if (n && !strcmp(n, avisa_iconos[i]))
			return i;
	return -1;
}

/* el tema del usuario: OFI_TEMA, o el de $HOME/.config/aspecto.txt (el del
 * sistema, cuando lo haya), o el de la oficina ($HOME/.config/oficina/ajustes.txt) */
static const char *tema_de_usuario(void)
{
	static const char *const sitios[] = { "%s/.config/aspecto.txt", "%s/.config/oficina/ajustes.txt" };
	const char *e = getenv("OFI_TEMA"), *h = getenv("HOME");
	char r[400], l[100];
	unsigned i;

	if (e && (!strcmp(e, "oscuro") || !strcmp(e, "claro")))
		return e;
	if (!h || !h[0])
		h = "/casa";
	for (i = 0; i < sizeof sitios / sizeof sitios[0]; i++) {
		FILE *f;

		snprintf(r, sizeof r, sitios[i], h);
		f = fopen(r, "r");
		if (!f)
			continue;
		while (fgets(l, sizeof l, f))
			if (!strncmp(l, "tema=oscuro", 11)) {
				fclose(f);
				return "oscuro";
			} else if (!strncmp(l, "tema=claro", 10)) {
				fclose(f);
				return "claro";
			}
		fclose(f);
	}
	return "claro";
}

/* añade «clave=valor\n» (sin saltos de línea en el valor) */
static int pon(char *d, int k, int cabe, const char *clave, const char *v)
{
	int n;

	if (!v || !v[0])
		return k;
	n = snprintf(d + k, (size_t)(cabe - k), "%s=", clave);
	if (n < 0 || k + n >= cabe)
		return k;
	k += n;
	for (; *v && k < cabe - 2; v++)
		d[k++] = (*v == '\n' || *v == '\r') ? (*v == '\n' ? '\x1f' : ' ') : *v;	/* (\x1f: un salto de línea del texto) */
	d[k++] = '\n';
	d[k] = 0;
	return k;
}

int avisa_mensaje_dato(char *d, int cabe, const avisa_dato *a, unsigned id, const char *tema)
{
	int k, icono = a->icono;
	char n[16];

	if (cabe < 64)
		return 0;
	k = snprintf(d, (size_t)cabe, "HAV1\n");
	k = pon(d, k, cabe, "programa", a->programa);
	k = pon(d, k, cabe, "icono", avisa_iconos[icono >= 0 && icono < AV_N ? icono : AV_INFO]);
	k = pon(d, k, cabe, "titulo", a->titulo);
	k = pon(d, k, cabe, "texto", a->texto);
	k = pon(d, k, cabe, "boton1", a->boton[0]);
	k = pon(d, k, cabe, "boton2", a->boton[0] ? a->boton[1] : NULL);
	k = pon(d, k, cabe, "orden1", a->boton[0] ? a->orden[0] : NULL);
	k = pon(d, k, cabe, "orden2", a->boton[0] && a->boton[1] ? a->orden[1] : NULL);
	k = pon(d, k, cabe, "orden", a->orden[2]);
	k = pon(d, k, cabe, "clave", a->clave);
	k = pon(d, k, cabe, "fijo", a->fijo ? "1" : NULL);
	k = pon(d, k, cabe, "insiste", a->insiste ? "1" : NULL);
	k = pon(d, k, cabe, "sesion", a->sesion ? "1" : NULL);	/* [h64-aviso-actualizar] */
	k = pon(d, k, cabe, "tema", tema ? tema : tema_de_usuario());
	if (id) {
		snprintf(n, sizeof n, "%u", id);
		k = pon(d, k, cabe, "id", n);
	}
	return k;
}

int avisa_mensaje(char *d, int cabe, const char *programa, int icono, const char *titulo, const char *texto,
		  const char *boton1, const char *boton2, unsigned id, const char *tema)
{
	avisa_dato a;

	memset(&a, 0, sizeof a);
	a.programa = programa;
	a.icono = icono;
	a.titulo = titulo;
	a.texto = texto;
	a.boton[0] = boton1;
	a.boton[1] = boton2;
	return avisa_mensaje_dato(d, cabe, &a, id, tema);
}

/* el nombre del socket (AVISA_NOMBRE en las pruebas) */
static const char *nombre(void)
{
	const char *e = getenv("AVISA_NOMBRE");

	return e && e[0] && strlen(e) < 90 ? e : AVISOS_NOMBRE;
}

static int conecta(struct sockaddr_un *a, socklen_t *l)
{
	int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	const char *n = nombre();

	if (fd < 0)
		return -1;
	memset(a, 0, sizeof *a);
	a->sun_family = AF_UNIX;
	memcpy(a->sun_path + 1, n, strlen(n));
	*l = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(n));
	return fd;
}

/* (las pruebas en Linux) AVISA_ARCHIVO: un aviso por línea */
static void apunta(const avisa_dato *d)
{
	const char *r = getenv("AVISA_ARCHIVO");
	FILE *f;
	int i = d->icono >= 0 && d->icono < AV_N ? d->icono : AV_INFO;

	if (!r || !r[0] || !(f = fopen(r, "a")))
		return;
#define V(x) ((x) ? (x) : "")
	fprintf(f, "%s|%s|%d|%s|%s|%s|%s|%s|%s|%s|%s\n", V(d->programa), avisa_iconos[i], d->fijo != 0, V(d->clave), V(d->titulo),
		V(d->texto), V(d->boton[0]), V(d->boton[1]), V(d->orden[0]), V(d->orden[1]), V(d->orden[2]));
#undef V
	fclose(f);
}

int avisa_envia(const avisa_dato *d, int respuesta)
{
	char m[AVISOS_MAX];
	struct sockaddr_un a, yo;
	socklen_t l;
	int fd, n;
	static unsigned id;

	apunta(d);
	fd = conecta(&a, &l);
	if (fd < 0)
		return -1;
	respuesta = respuesta && d->boton[0];
	if (respuesta) {
		/* (un nombre automático: para que VENTANAS pueda contestar) */
		memset(&yo, 0, sizeof yo);
		yo.sun_family = AF_UNIX;
		if (bind(fd, (struct sockaddr *)&yo, sizeof(sa_family_t))) {
			close(fd);
			return -1;
		}
		id = id * 7 + (unsigned)getpid() + 1;
		if (!id)
			id = 1;
	}
	n = avisa_mensaje_dato(m, sizeof m, d, respuesta ? id : 0, NULL);
	if (sendto(fd, m, (size_t)n, 0, (struct sockaddr *)&a, l) != n) {
		close(fd);
		return -1;
	}
	if (respuesta)
		return fd;
	close(fd);
	return 0;
}

int avisa_quita_clave(const char *clave)
{
	char m[256];
	struct sockaddr_un a;
	socklen_t l;
	int fd, n, r;

	if (!clave || !clave[0])
		return -1;
	fd = conecta(&a, &l);
	if (fd < 0)
		return -1;
	n = snprintf(m, sizeof m, "HAV1Q\n");
	n = pon(m, n, sizeof m, "clave", clave);
	r = (int)sendto(fd, m, (size_t)n, 0, (struct sockaddr *)&a, l);
	close(fd);
	return r == n ? 0 : -1;
}

int avisa(const char *programa, int icono, const char *titulo, const char *texto)
{
	avisa_dato a;

	memset(&a, 0, sizeof a);
	a.programa = programa;
	a.icono = icono;
	a.titulo = titulo;
	a.texto = texto;
	return avisa_envia(&a, 0);
}

int avisa_con_botones(const char *programa, int icono, const char *titulo, const char *texto, const char *boton1,
		      const char *boton2)
{
	avisa_dato a;

	memset(&a, 0, sizeof a);
	a.programa = programa;
	a.icono = icono;
	a.titulo = titulo;
	a.texto = texto;
	a.boton[0] = boton1;
	a.boton[1] = boton2;
	return avisa_envia(&a, 1);
}

int avisa_respuesta(int fd, int ms)
{
	struct pollfd p = { fd, POLLIN, 0 };
	char m[256];
	const char *b;
	int n;

	if (fd < 0)
		return -2;
	if (poll(&p, 1, ms) <= 0)
		return -1;
	n = (int)recv(fd, m, sizeof m - 1, 0);
	close(fd);
	if (n <= 0)
		return -2;
	m[n] = 0;
	b = strstr(m, "\nboton=");
	if (strncmp(m, "HAV1R\n", 6) || !b)
		return -2;
	return atoi(b + 7);
}
