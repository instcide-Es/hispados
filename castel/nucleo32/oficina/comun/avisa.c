/* avisa.c - Hispa-64: las notificaciones, el lado de los programas
 * (avisa.h). Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o
 * posterior. */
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

int avisa_mensaje(char *d, int cabe, const char *programa, int icono, const char *titulo, const char *texto,
		  const char *boton1, const char *boton2, unsigned id, const char *tema)
{
	int k;
	char n[16];

	if (cabe < 64)
		return 0;
	k = snprintf(d, (size_t)cabe, "HAV1\n");
	k = pon(d, k, cabe, "programa", programa);
	k = pon(d, k, cabe, "icono", avisa_iconos[icono >= 0 && icono < AV_N ? icono : AV_INFO]);
	k = pon(d, k, cabe, "titulo", titulo);
	k = pon(d, k, cabe, "texto", texto);
	k = pon(d, k, cabe, "boton1", boton1);
	k = pon(d, k, cabe, "boton2", boton1 ? boton2 : NULL);
	k = pon(d, k, cabe, "tema", tema ? tema : tema_de_usuario());
	if (id) {
		snprintf(n, sizeof n, "%u", id);
		k = pon(d, k, cabe, "id", n);
	}
	return k;
}

static int conecta(struct sockaddr_un *a, socklen_t *l)
{
	int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);

	if (fd < 0)
		return -1;
	memset(a, 0, sizeof *a);
	a->sun_family = AF_UNIX;
	memcpy(a->sun_path + 1, AVISOS_NOMBRE, strlen(AVISOS_NOMBRE));
	*l = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(AVISOS_NOMBRE));
	return fd;
}

int avisa(const char *programa, int icono, const char *titulo, const char *texto)
{
	char m[AVISOS_MAX];
	struct sockaddr_un a;
	socklen_t l;
	int fd = conecta(&a, &l), n, r;

	if (fd < 0)
		return -1;
	n = avisa_mensaje(m, sizeof m, programa, icono, titulo, texto, NULL, NULL, 0, NULL);
	r = (int)sendto(fd, m, (size_t)n, 0, (struct sockaddr *)&a, l);
	close(fd);
	return r == n ? 0 : -1;
}

int avisa_con_botones(const char *programa, int icono, const char *titulo, const char *texto, const char *boton1,
		      const char *boton2)
{
	char m[AVISOS_MAX];
	struct sockaddr_un a, yo;
	socklen_t l;
	int fd = conecta(&a, &l), n;
	static unsigned id;

	if (fd < 0)
		return -1;
	/* (un nombre automático: para que VENTANAS pueda contestar) */
	memset(&yo, 0, sizeof yo);
	yo.sun_family = AF_UNIX;
	if (bind(fd, (struct sockaddr *)&yo, sizeof(sa_family_t))) {
		close(fd);
		return -1;
	}
	id = id * 7 + (unsigned)getpid() + 1;
	n = avisa_mensaje(m, sizeof m, programa, icono, titulo, texto, boton1, boton2, id, NULL);
	if (sendto(fd, m, (size_t)n, 0, (struct sockaddr *)&a, l) != n) {
		close(fd);
		return -1;
	}
	return fd;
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
