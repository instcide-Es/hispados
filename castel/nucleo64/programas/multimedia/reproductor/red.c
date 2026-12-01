/* red.c - el Reproductor de Hispa-64: lo de la red (la radio, los podcasts)
 * sin meter una biblioteca de HTTP: se lanza el programa CURL de Hispa-64
 * (curl 8 con BearSSL: HTTP, HTTPS, las redirecciones) y se lee lo que
 * baja por un tubo, sin esperar. En el anfitrión, el «curl» del sistema
 * (REPRO_CURL=ruta para elegir otro). Cada flujo es un hijo nuestro: al
 * acabar se le manda SIGTERM a él (su número exacto, nunca otro).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <unistd.h>
#include <sys/wait.h>
#include "red.h"

extern char **environ;

static const char *curl_de(void)
{
	static const char *const sitios[] = { "/CURL", "/sistema/CURL", "/boot/prog/CURL", "/usr/bin/curl", "/bin/curl", NULL };
	const char *e = getenv("REPRO_CURL");
	int i;

	if (e && e[0])
		return e;
	for (i = 0; sitios[i]; i++)
		if (!access(sitios[i], X_OK))
			return sitios[i];
	return "curl";
}

int red_abre(red_flujo *r, const char *url, int icy)
{
	int t[2];
	posix_spawn_file_actions_t fa;
	char *argv[24];
	int n = 0, e;
	pid_t pid;

	memset(r, 0, sizeof *r);
	r->fd = -1;
	if (strncmp(url, "http://", 7) && strncmp(url, "https://", 8))
		return -1;
	if (pipe2(t, O_CLOEXEC))
		return -1;
	argv[n++] = (char *)"curl";
	argv[n++] = (char *)"-sS";
	argv[n++] = (char *)"-L";
	argv[n++] = (char *)"-f";
	argv[n++] = (char *)"--max-redirs";
	argv[n++] = (char *)"8";
	argv[n++] = (char *)"--connect-timeout";
	argv[n++] = (char *)"20";
	argv[n++] = (char *)"-A";
	argv[n++] = (char *)"HispaReproductor/1.0";
	if (icy) {
		/* las cabeceras también (por icy-metaint) y las emisoras de antes («ICY 200 OK») */
		argv[n++] = (char *)"-i";
		argv[n++] = (char *)"--http0.9";
		argv[n++] = (char *)"-H";
		argv[n++] = (char *)"Icy-MetaData: 1";
	}
	argv[n++] = (char *)url;
	argv[n] = NULL;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, t[1], 1);
	posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
	if (!getenv("REPRO_REGISTRO"))
		posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
	e = posix_spawnp(&pid, curl_de(), &fa, NULL, argv, environ);
	posix_spawn_file_actions_destroy(&fa);
	close(t[1]);
	if (e) {
		close(t[0]);
		return -1;
	}
	fcntl(t[0], F_SETFL, fcntl(t[0], F_GETFL) | O_NONBLOCK);
	r->fd = t[0];
	r->pid = pid;
	return 0;
}

/* lo que haya (sin esperar): >0 leídos, 0 nada aún, -1 se acabó (EOF) */
int red_lee(red_flujo *r, void *d, int n)
{
	ssize_t k;

	if (r->fd < 0)
		return -1;
	k = read(r->fd, d, (size_t)n);
	if (k > 0) {
		r->leidos += (unsigned long long)k;
		return (int)k;
	}
	if (k == 0)
		return -1;
	if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
		return 0;
	return -1;
}

void red_cierra(red_flujo *r)
{
	if (r->fd >= 0)
		close(r->fd);
	r->fd = -1;
	if (r->pid > 1) {
		int i;

		kill(r->pid, SIGTERM);		/* (nuestro hijo, ese número y nada más) */
		for (i = 0; i < 50; i++) {
			pid_t w = waitpid(r->pid, NULL, WNOHANG);

			if (w == r->pid || (w < 0 && errno == ECHILD))
				break;
			usleep(2000);
		}
	}
	r->pid = 0;
}

/* ---- las descargas (a un archivo o a la memoria), de a poco ---- */
#define MAX_DESC 6
static struct {
	int usada, estado;		/* 0 bajando, 1 hecha, -1 mal */
	red_flujo f;
	FILE *a;			/* (a un archivo: «.parte» y luego se renombra) */
	char ruta[1024], parte[1040];
	unsigned char *mem;		/* (a la memoria) */
	unsigned int n, cabe;
	unsigned long long octetos;
} D[MAX_DESC];

int desc_empieza(const char *url, const char *ruta)
{
	int i;

	for (i = 0; i < MAX_DESC; i++)
		if (!D[i].usada)
			break;
	if (i == MAX_DESC)
		return -1;
	memset(&D[i], 0, sizeof D[i]);
	if (red_abre(&D[i].f, url, 0))
		return -1;
	if (ruta) {
		snprintf(D[i].ruta, sizeof D[i].ruta, "%s", ruta);
		snprintf(D[i].parte, sizeof D[i].parte, "%s.parte", ruta);
		D[i].a = fopen(D[i].parte, "wb");
		if (!D[i].a) {
			red_cierra(&D[i].f);
			return -1;
		}
	}
	D[i].usada = 1;
	return i;
}

/* lo que haya bajado de todas; 1 si alguna ha acabado */
int desc_paso(void)
{
	static unsigned char b[32768];
	int i, cambio = 0;

	for (i = 0; i < MAX_DESC; i++) {
		int vueltas = 0, k;

		if (!D[i].usada || D[i].estado)
			continue;
		while (vueltas++ < 16 && (k = red_lee(&D[i].f, b, sizeof b)) > 0) {
			D[i].octetos += (unsigned)k;
			if (D[i].a)
				fwrite(b, 1, (size_t)k, D[i].a);
			else {
				if (D[i].n + (unsigned)k + 1 > D[i].cabe) {
					unsigned int c = (D[i].cabe ? D[i].cabe * 2 : 65536) + (unsigned)k;
					unsigned char *m;

					if (c > 16u * 1024 * 1024 || !(m = realloc(D[i].mem, c))) {
						D[i].estado = -1;
						break;
					}
					D[i].mem = m;
					D[i].cabe = c;
				}
				memcpy(D[i].mem + D[i].n, b, (size_t)k);
				D[i].n += (unsigned)k;
				D[i].mem[D[i].n] = 0;
			}
		}
		if (D[i].estado == 0 && k < 0) {
			/* (curl -f: un error del servidor no da nada) */
			D[i].estado = D[i].octetos > 0 ? 1 : -1;
			red_cierra(&D[i].f);
			if (D[i].a) {
				fclose(D[i].a);
				D[i].a = NULL;
				if (D[i].estado == 1)
					rename(D[i].parte, D[i].ruta);
				else
					unlink(D[i].parte);
			}
			cambio = 1;
		}
	}
	return cambio;
}

int desc_estado(int i, unsigned long long *octetos)
{
	if (i < 0 || i >= MAX_DESC || !D[i].usada)
		return -1;
	if (octetos)
		*octetos = D[i].octetos;
	return D[i].estado;
}

/* lo bajado a la memoria (con un 0 detrás); es de quien lo pide (free) */
unsigned char *desc_toma(int i, unsigned int *n)
{
	unsigned char *m;

	if (i < 0 || i >= MAX_DESC || !D[i].usada)
		return NULL;
	m = D[i].mem;
	*n = D[i].n;
	D[i].mem = NULL;
	return m;
}

void desc_suelta(int i)
{
	if (i < 0 || i >= MAX_DESC || !D[i].usada)
		return;
	red_cierra(&D[i].f);
	if (D[i].a) {
		fclose(D[i].a);
		unlink(D[i].parte);
	}
	free(D[i].mem);
	memset(&D[i], 0, sizeof D[i]);
}
