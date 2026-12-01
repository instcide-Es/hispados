/* llaves.c - Hispa-64: las llaves Ed25519 de SSH y SSHD en los formatos de
 * OpenSSH (llaves.h). El formato de la secreta es el de PROTOCOL.key de
 * OpenSSH («openssh-key-v1»), sin cifrar.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "ssh.h"
#include "llaves.h"
#include "monocypher.h"
#include "monocypher-ed25519.h"

#define AUTH_MAGIC "openssh-key-v1"

void carpetas_de(const char *ruta)
{
	char t[512];
	int i;
	h_copia(t, ruta, sizeof t);
	for (i = 1; t[i]; i++)
		if (t[i] == '/') {
			t[i] = 0;
			mkdir(t, 0700);
			t[i] = '/';
		}
}

static int escribe_con_modo(const char *ruta, const void *d, u32 n, int modo)
{
	char t[512];
	int f;
	snprintf(t, sizeof t, "%s.nue", ruta);
	f = open(t, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, modo);
	if (f < 0)
		return -1;
	if (write(f, d, n) != (ssize_t)n) {
		close(f);
		unlink(t);
		return -1;
	}
	fchmod(f, modo);
	fsync(f);
	close(f);
	if (rename(t, ruta)) {
		unlink(t);
		return -1;
	}
	return 0;
}

void llave_linea(const u8 pub[32], const char *comentario, char *t, int cabe)
{
	u8 blob[51];
	char b[100];
	ssh_blob_ed25519(pub, blob);
	h_base64(blob, 51, b, sizeof b);
	snprintf(t, cabe, "ssh-ed25519 %s%s%s", b, comentario && *comentario ? " " : "", comentario ? comentario : "");
}

int llave_escribe(const char *ruta, const u8 sem[32], const u8 pub[32], const char *comentario)
{
	static u8 d[1024], priv[512];
	static char t[2048];
	struct sbuf b, p;
	u8 blob[51], ck[4];
	char rp[520], linea[300];
	int k, i, r;

	ssh_blob_ed25519(pub, blob);
	h_azar(ck, 4);
	sb_inicia(&p, priv, sizeof priv);
	sb_datos(&p, ck, 4);
	sb_datos(&p, ck, 4);
	sb_texto(&p, "ssh-ed25519");
	sb_cad(&p, pub, 32);
	sb_u32(&p, 64);
	sb_datos(&p, sem, 32);
	sb_datos(&p, pub, 32);
	sb_texto(&p, comentario ? comentario : "");
	for (i = 1; p.n % 8; i++)
		sb_u8(&p, i);
	sb_inicia(&b, d, sizeof d);
	sb_datos(&b, AUTH_MAGIC, sizeof AUTH_MAGIC);	/* (con su 0) */
	sb_texto(&b, "none");
	sb_texto(&b, "none");
	sb_texto(&b, "");
	sb_u32(&b, 1);
	sb_cad(&b, blob, 51);
	sb_cad(&b, priv, p.n);
	crypto_wipe(priv, sizeof priv);
	if (b.mal || p.mal)
		return -1;
	{
		static char b64[1500];
		int n = h_base64(d, b.n, b64, sizeof b64), j;
		k = snprintf(t, sizeof t, "-----BEGIN OPENSSH PRIVATE KEY-----\n");
		for (j = 0; j < n; j += 70)
			k += snprintf(t + k, sizeof t - k, "%.*s\n", n - j < 70 ? n - j : 70, b64 + j);
		k += snprintf(t + k, sizeof t - k, "-----END OPENSSH PRIVATE KEY-----\n");
		crypto_wipe(b64, sizeof b64);
	}
	crypto_wipe(d, sizeof d);
	carpetas_de(ruta);
	r = escribe_con_modo(ruta, t, k, 0600);
	crypto_wipe(t, sizeof t);
	if (r)
		return -1;
	llave_linea(pub, comentario, linea, sizeof linea - 1);
	strcat(linea, "\n");
	snprintf(rp, sizeof rp, "%s.pub", ruta);
	escribe_con_modo(rp, linea, strlen(linea), 0644);
	return 0;
}

int llave_lee(const char *ruta, u8 sem[32], u8 pub[32])
{
	static char t[4096];
	static u8 d[3000];
	const char *ini, *fin;
	struct slee l, q;
	const u8 *c, *pb, *pr, *pp, *ps;
	u32 n, npb, npr, npp, nps, c1, c2;
	int k = h_lee_archivo(ruta, t, sizeof t - 1), nd;
	u8 s[64], p2[32];

	if (k < 0)
		return -1;
	t[k] = 0;
	ini = strstr(t, "-----BEGIN OPENSSH PRIVATE KEY-----");
	fin = ini ? strstr(ini, "-----END OPENSSH PRIVATE KEY-----") : 0;
	if (!ini || !fin)
		return -2;
	ini += 35;
	nd = h_de_base64(ini, fin - ini, d, sizeof d);
	crypto_wipe(t, sizeof t);
	if (nd < (int)sizeof AUTH_MAGIC || memcmp(d, AUTH_MAGIC, sizeof AUTH_MAGIC))
		goto mal;
	sl_inicia(&l, d + sizeof AUTH_MAGIC, nd - sizeof AUTH_MAGIC);
	c = sl_cad(&l, &n);
	if (!sl_cad_es(c, n, "none")) {
		crypto_wipe(d, sizeof d);
		return -3;
	}
	sl_cad(&l, &n);	/* kdf */
	sl_cad(&l, &n);	/* sus opciones */
	if (sl_u32(&l) != 1)
		goto mal;
	pb = sl_cad(&l, &npb);
	pr = sl_cad(&l, &npr);
	if (l.mal || npb != 51)
		goto mal;
	sl_inicia(&q, pr, npr);
	c1 = sl_u32(&q);
	c2 = sl_u32(&q);
	c = sl_cad(&q, &n);
	pp = sl_cad(&q, &npp);
	ps = sl_cad(&q, &nps);
	if (q.mal || c1 != c2 || !sl_cad_es(c, n, "ssh-ed25519") || npp != 32 || nps != 64 || memcmp(pb + 19, pp, 32))
		goto mal;
	memcpy(sem, ps, 32);
	memcpy(pub, pp, 32);
	crypto_wipe(d, sizeof d);
	/* (que la pública sea la de la semilla) */
	{
		u8 sc2[32];
		memcpy(sc2, sem, 32);
		crypto_ed25519_key_pair(s, p2, sc2);
		crypto_wipe(s, 64);
		if (memcmp(p2, pub, 32))
			return -2;
	}
	return 0;
mal:
	crypto_wipe(d, sizeof d);
	return -2;
}

/* el blob de la línea (segunda palabra, en base64); su largo o -1 */
static int blob_de_linea(const char *ini, const char *fin, u8 *b, int cabe, const char **tipo, int *ntipo)
{
	const char *a;
	while (ini < fin && (*ini == ' ' || *ini == '\t'))
		ini++;
	*tipo = ini;
	while (ini < fin && *ini != ' ' && *ini != '\t')
		ini++;
	*ntipo = ini - *tipo;
	while (ini < fin && (*ini == ' ' || *ini == '\t'))
		ini++;
	a = ini;
	while (a < fin && *a != ' ' && *a != '\t' && *a != '\r')
		a++;
	return h_de_base64(ini, a - ini, b, cabe);
}

int llave_autorizada(const char *ruta, const u8 *blob, u32 nb)
{
	static char t[65536];
	u8 b[600];
	int n = h_lee_archivo(ruta, t, sizeof t - 1), i = 0;
	if (n <= 0)
		return 0;
	t[n] = 0;
	while (i < n) {
		int ini = i, fin, k, nt;
		const char *tipo;
		while (i < n && t[i] != '\n')
			i++;
		fin = i++;
		while (ini < fin && (t[ini] == ' ' || t[ini] == '\t'))
			ini++;
		if (ini >= fin || t[ini] == '#')
			continue;
		/* (las opciones delante, como «from=...»: no se entienden, la línea no vale) */
		k = blob_de_linea(t + ini, t + fin, b, sizeof b, &tipo, &nt);
		if (nt == 11 && !memcmp(tipo, "ssh-ed25519", 11) && k == (int)nb && !memcmp(b, blob, nb))
			return 1;
	}
	return 0;
}

int conocido_mira(const char *ruta, const char *quien, const u8 *blob, u32 nb, int *linea)
{
	static char t[65536];
	u8 b[600];
	int n = h_lee_archivo(ruta, t, sizeof t - 1), i = 0, nq = strlen(quien), num = 0;
	if (n <= 0)
		return 0;
	t[n] = 0;
	while (i < n) {
		int ini = i, fin, k, nt, a;
		const char *tipo;
		while (i < n && t[i] != '\n')
			i++;
		fin = i++;
		num++;
		if (ini >= fin || t[ini] == '#' || t[ini] == '|')
			continue;
		/* «nombres» puede ser una lista con comas */
		a = ini;
		while (a < fin && t[a] != ' ' && t[a] != '\t')
			a++;
		{
			int p = ini, esta = 0;
			while (p < a) {
				int e = p;
				while (e < a && t[e] != ',')
					e++;
				if (e - p == nq && !memcmp(t + p, quien, nq))
					esta = 1;
				p = e + 1;
			}
			if (!esta)
				continue;
		}
		k = blob_de_linea(t + a, t + fin, b, sizeof b, &tipo, &nt);
		if (nt != 11 || memcmp(tipo, "ssh-ed25519", 11))
			continue;
		if (linea)
			*linea = num;
		return k == (int)nb && !memcmp(b, blob, nb) ? 1 : -1;
	}
	return 0;
}

int conocido_pon(const char *ruta, const char *quien, const u8 *blob, u32 nb)
{
	char l[700], b[600];
	int f, k;
	h_base64(blob, nb, b, sizeof b);
	k = snprintf(l, sizeof l, "%s ssh-ed25519 %s\n", quien, b);
	carpetas_de(ruta);
	f = open(ruta, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
	if (f < 0)
		return -1;
	if (write(f, l, k) != k) {
		close(f);
		return -1;
	}
	close(f);
	return 0;
}
