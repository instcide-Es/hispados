/* actualiza.c - Escudo de Hispa-64: traer las firmas nuevas de ClamAV, las
 * de los paquetes «escbase» (main.cvd), «escmes» y «escdia» (daily.cvd) de
 * Hispa-Pentium, del mismo sitio y con las mismas comprobaciones que su
 * PAQUETES (castel/nucleo32/upaquete.cas y tools/hpq.py):
 *   1. CATALOGO.TXT y su firma CATALOGO.FIR («ed25519 » y 128 cifras): la
 *      firma Ed25519 con la clave pública de la familia (nucleo32/clave.cas,
 *      metida al compilar en clave_familia.h); sin firma buena, nada;
 *   2. su «serie=N» no puede ser menor que la última vista (contra la vuelta
 *      atrás a un catálogo viejo, firmado de verdad);
 *   3. cada .HPQ que haya cambiado: su tamaño y su SHA-256 los del catálogo;
 *      dentro, cada archivo con su tamaño y su SHA-256 de la cabecera;
 *   4. los archivos nuevos se escriben aparte (.nue) y solo cuando todo un
 *      paquete está bien se cambian por los de antes (rename).
 * Por HTTPS (TLS 1.2 con BearSSL y las autoridades de siempre: comun/
 * hispa_posix.c), por HTTP o desde una carpeta (una memoria USB con los
 * paquetes, o las pruebas).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "hispa.h"
#include "monocypher-ed25519.h"
#include "clave_familia.h"

#define ORIGEN_FIRMAS_64 "https://actualiza.hispados.es/pentium/"
#define ORIGEN_FIRMAS_HTTP "http://actualiza.hispados.es/pentium/"

/* (de logica64.c y sumas.c: sin escudo.h, que choca con hispa.h en sha256_ctx) */
#define RUTA 1024
extern char dir_estado[RUTA], dir_firmas[RUTA];
void dir_firmas_escribir(char *d);
void apunta(const char *f, ...);
typedef struct { u32 h[8]; u64 n; u8 b[64]; } sha256_e;
void sha256_inicia(sha256_e *c);
void sha256_suma(sha256_e *c, const void *d, u32 n);
void sha256_acaba(sha256_e *c, u8 r[32]);
volatile u32 act_hecho, act_total;

static const char *const PAQ[3] = { "escbase", "escmes", "escdia" };

/* ---- traer un archivo (a un descriptor) ---- */
struct url { int seguro, carpeta; char host[200]; u32 puerto; char camino[600]; };

static int lee_url(const char *t, struct url *u)
{
	const char *p, *b;
	memset(u, 0, sizeof *u);
	if (!strncmp(t, "https://", 8))
		u->seguro = 1, p = t + 8, u->puerto = 443;
	else if (!strncmp(t, "http://", 7))
		p = t + 7, u->puerto = 80;
	else {
		u->carpeta = 1;
		snprintf(u->camino, sizeof u->camino, "%s", t);
		return 0;
	}
	b = strchr(p, '/');
	if (!b)
		b = p + strlen(p);
	snprintf(u->host, sizeof u->host, "%.*s", (int)(b - p), p);
	{
		char *dp = strchr(u->host, ':');
		if (dp) {
			*dp = 0;
			u->puerto = (u32)atoi(dp + 1);
		}
	}
	snprintf(u->camino, sizeof u->camino, "%s", *b ? b : "/");
	return u->host[0] ? 0 : -1;
}

/* el nombre «n» del origen, a fd; como mucho «max» octetos. 0 bien */
static int trae(const struct url *u, const char *n, int fd, u64 max, char *err, int cabe)
{
	static u8 b[MAX_DATOS];
	char ped[1024], cab[8192];
	u32 s, ip, r, nc = 0;
	u64 largo = (u64)-1, hecho = 0;
	int trozos = 0, codigo = 0;
	char *fin, *q;
	if (u->carpeta) {
		char ruta[RUTA];
		int h;
		snprintf(ruta, sizeof ruta, "%s/%s", u->camino, n);
		h = open(ruta, O_RDONLY | O_CLOEXEC);
		if (h < 0) {
			snprintf(err, cabe, "no está %s", ruta);
			return -1;
		}
		for (;;) {
			ssize_t k = read(h, b, sizeof b);
			if (k <= 0)
				break;
			if (hecho + (u64)k > max || write(fd, b, (size_t)k) != k) {
				close(h);
				snprintf(err, cabe, "%s: demasiado grande, o no se puede escribir", n);
				return -1;
			}
			hecho += (u64)k;
			act_hecho += (u32)k;
		}
		close(h);
		return 0;
	}
	r = h_resolver(u->host, &ip);
	if (r) {
		snprintf(err, cabe, "%s: %s", u->host, h_texto_error_red(r));
		return -1;
	}
	s = u->seguro ? h_conectar_seguro(u->host, ip, u->puerto, 20 * h_hz) : h_conectar(ip, u->puerto, 20 * h_hz);
	if (ES_ERROR(s)) {
		snprintf(err, cabe, "%s: %s", u->host, h_texto_error_red(s));
		return -1;
	}
	snprintf(ped, sizeof ped,
		 "GET %s%s%s HTTP/1.1\r\nHost: %s\r\nUser-Agent: Hispa-64 Escudo/1.0\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n",
		 u->camino, u->camino[strlen(u->camino) - 1] == '/' ? "" : "/", n, u->host);
	if (ES_ERROR(h_enviar(s, ped, (u32)strlen(ped)))) {
		h_cerrar_red(s);
		snprintf(err, cabe, "%s: la conexión se ha cortado", u->host);
		return -1;
	}
	/* la cabecera de la respuesta */
	for (;;) {
		u32 k;
		if (nc >= sizeof cab - 1) {
			h_cerrar_red(s);
			snprintf(err, cabe, "%s: respuesta mal hecha", u->host);
			return -1;
		}
		k = h_recibir(s, cab + nc, sizeof cab - 1 - nc, 30 * h_hz);
		if (ES_ERROR(k) || k == 0) {
			h_cerrar_red(s);
			snprintf(err, cabe, "%s: %s", u->host, k == 0 ? "ha cerrado sin contestar" : h_texto_error_red(k));
			return -1;
		}
		nc += k;
		cab[nc] = 0;
		if ((fin = strstr(cab, "\r\n\r\n")))
			break;
	}
	sscanf(cab, "HTTP/%*s %d", &codigo);
	if (codigo != 200) {
		h_cerrar_red(s);
		snprintf(err, cabe, "%s/%s: el servidor dice %d", u->host, n, codigo);
		return -1;
	}
	*fin = 0;
	for (q = cab; *q; q++)
		if (*q >= 'A' && *q <= 'Z')
			*q += 32;
	if ((q = strstr(cab, "\r\ncontent-length:")))
		largo = strtoull(q + 17, 0, 10);
	if (strstr(cab, "\r\ntransfer-encoding: chunked"))
		trozos = 1;
	if (largo != (u64)-1 && largo > max) {
		h_cerrar_red(s);
		snprintf(err, cabe, "%s: demasiado grande (%llu octetos)", n, (unsigned long long)largo);
		return -1;
	}
	{
		/* el cuerpo: lo que ya ha llegado detrás de la cabecera y lo demás */
		static u8 cuerpo[1 << 16];
		u32 nb = nc - (u32)(fin + 4 - cab), i = 0;
		u64 resto = 0;
		int en_trozo = 0;
		memmove(cuerpo, fin + 4, nb);
		for (;;) {
			if (!trozos) {
				u32 k = nb;
				if (largo != (u64)-1 && hecho + k > largo)
					k = (u32)(largo - hecho);
				if (hecho + k > max || (k && write(fd, cuerpo, k) != (ssize_t)k))
					break;
				hecho += k;
				act_hecho += k;
				nb = 0;
				if (largo != (u64)-1 && hecho >= largo)
					break;
			} else {
				/* «chunked»: tamaño en hex, CRLF, datos, CRLF... 0 */
				while (i < nb) {
					if (!en_trozo) {
						char *e = memmem(cuerpo + i, nb - i, "\r\n", 2);
						if (!e)
							break;
						resto = strtoull((char *)cuerpo + i, 0, 16);
						i = (u32)((u8 *)e - cuerpo) + 2;
						if (!resto) {
							largo = hecho;
							goto acabado;
						}
						en_trozo = 1;
					} else {
						u32 k = nb - i;
						if (k > resto)
							k = (u32)resto;
						if (hecho + k > max || write(fd, cuerpo + i, k) != (ssize_t)k)
							goto acabado;
						hecho += k;
						act_hecho += k;
						resto -= k;
						i += k;
						if (!resto) {
							if (nb - i < 2)
								break;
							i += 2;
							en_trozo = 0;
						}
					}
				}
				memmove(cuerpo, cuerpo + i, nb - i);
				nb -= i;
				i = 0;
				if (en_trozo && !resto && nb >= 2) {
					memmove(cuerpo, cuerpo + 2, nb - 2);
					nb -= 2;
					en_trozo = 0;
					continue;
				}
			}
			{
				u32 k = h_recibir(s, cuerpo + nb, sizeof cuerpo - nb, 60 * h_hz);
				if (ES_ERROR(k) || k == 0)
					break;
				nb += k;
			}
		}
	acabado:;
	}
	h_cerrar_red(s);
	if ((largo != (u64)-1 && hecho != largo) || (trozos && largo == (u64)-1)) {
		snprintf(err, cabe, "%s: cortado a mitad (%llu octetos)", n, (unsigned long long)hecho);
		return -1;
	}
	return 0;
}

/* a la memoria (para el catálogo y su firma): los octetos, o -1 */
static int trae_texto(const struct url *u, const char *n, char *d, u32 cabe, char *err, int ce)
{
	char t[] = "/tmp/escudo-catXXXXXX";
	int fd = mkstemp(t), k = -1;
	if (fd < 0) {
		snprintf(err, ce, "no se puede hacer un temporal en /tmp");
		return -1;
	}
	unlink(t);
	if (!trae(u, n, fd, cabe - 1, err, ce)) {
		lseek(fd, 0, SEEK_SET);
		k = (int)read(fd, d, cabe - 1);
		if (k >= 0)
			d[k] = 0;
	}
	close(fd);
	return k;
}

static int suma_fd(int fd, u8 r[32])
{
	static u8 b[65536];
	sha256_e c;
	ssize_t k;
	lseek(fd, 0, SEEK_SET);
	sha256_inicia(&c);
	while ((k = read(fd, b, sizeof b)) > 0)
		sha256_suma(&c, b, (u32)k);
	sha256_acaba(&c, r);
	return k < 0 ? -1 : 0;
}

static int hex32(const char *t, u8 r[32])
{
	return strlen(t) >= 64 && h_de_hex(t, r, 32);
}

/* lo instalado: «escbase 63» por línea, en VERSIONES.TXT */
static void version_de(const char *dir, const char *paq, char *v, int cabe)
{
	char r[RUTA], t[512], *p;
	int n;
	snprintf(r, sizeof r, "%s/VERSIONES.TXT", dir);
	v[0] = 0;
	n = h_lee_archivo(r, t, sizeof t - 1);
	if (n <= 0)
		return;
	t[n] = 0;
	for (p = t; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : 0)
		if (!strncmp(p, paq, strlen(paq)) && p[strlen(paq)] == ' ') {
			sscanf(p + strlen(paq) + 1, "%31s", v);
			if (cabe < 32)
				v[cabe - 1] = 0;
			return;
		}
}

static int nombre_bueno(const char *n)
{
	if (!*n || *n == '.' || strlen(n) > 64)
		return 0;
	for (; *n; n++)
		if (!((*n >= 'A' && *n <= 'Z') || (*n >= 'a' && *n <= 'z') || (*n >= '0' && *n <= '9') || *n == '.' || *n == '_' || *n == '-'))
			return 0;
	return 1;
}

/* un .HPQ ya comprobado (fd): sus archivos de \HISPA\ESCUDO\FIRMAS\ a «dir» */
static int desempaqueta(int fd, const char *dir, char *err, int cabe)
{
	static char cab[16384];
	static u8 b[65536];
	char nombres[16][72];
	u64 largos[16];
	u8 sumas[16][32];
	int n = 0, i, k;
	ssize_t r;
	char *p, *fin;
	u64 pos;
	lseek(fd, 0, SEEK_SET);
	r = read(fd, cab, sizeof cab - 1);
	if (r < 8 || memcmp(cab, "HPQ 1\r\n", 7)) {
		snprintf(err, cabe, "el paquete no es un .HPQ");
		return -1;
	}
	cab[r] = 0;
	fin = strstr(cab, "\r\nfin\r\n");
	if (!fin) {
		snprintf(err, cabe, "la cabecera del paquete no acaba");
		return -1;
	}
	fin[2] = 0;
	pos = (u64)(fin + 7 - cab);
	for (p = cab; *p; ) {
		char *e = strstr(p, "\r\n");
		if (!e)
			break;
		*e = 0;
		if (!strncmp(p, "archivo=", 8)) {
			char dest[300], hx[80];
			unsigned long long l;
			const char *b2;
			if (n >= 16 || sscanf(p + 8, "%299s %llu %79s", dest, &l, hx) != 3) {
				snprintf(err, cabe, "un archivo del paquete, mal dicho");
				return -1;
			}
			if (strncmp(dest, "\\HISPA\\ESCUDO\\FIRMAS\\", 21) || !nombre_bueno(dest + 21) || !hex32(hx, sumas[n])) {
				snprintf(err, cabe, "el paquete lleva %s, que no es de las firmas", dest);
				return -1;
			}
			b2 = dest + 21;
			snprintf(nombres[n], sizeof nombres[0], "%s", b2);
			largos[n++] = l;
		}
		p = e + 2;
	}
	/* cada uno a NOMBRE.nue, comprobando su suma */
	for (i = 0; i < n; i++) {
		char ruta[RUTA];
		int g;
		sha256_e c;
		u8 s[32];
		u64 queda = largos[i];
		snprintf(ruta, sizeof ruta, "%s/%s.nue", dir, nombres[i]);
		g = open(ruta, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
		if (g < 0) {
			snprintf(err, cabe, "no se puede escribir en %s", dir);
			return -1;
		}
		lseek(fd, (off_t)pos, SEEK_SET);
		sha256_inicia(&c);
		while (queda) {
			r = read(fd, b, queda < sizeof b ? (size_t)queda : sizeof b);
			if (r <= 0 || write(g, b, (size_t)r) != r)
				break;
			sha256_suma(&c, b, (u32)r);
			queda -= (u64)r;
		}
		fsync(g);
		close(g);
		sha256_acaba(&c, s);
		if (queda || memcmp(s, sumas[i], 32)) {
			for (k = 0; k <= i; k++) {
				snprintf(ruta, sizeof ruta, "%s/%s.nue", dir, nombres[k]);
				unlink(ruta);
			}
			snprintf(err, cabe, "%s: la suma no es la del paquete", nombres[i]);
			return -1;
		}
		pos += largos[i];
	}
	for (i = 0; i < n; i++) {
		char de[RUTA], a[RUTA];
		snprintf(de, sizeof de, "%s/%s.nue", dir, nombres[i]);
		snprintf(a, sizeof a, "%s/%s", dir, nombres[i]);
		if (rename(de, a)) {
			snprintf(err, cabe, "no se puede poner %s", a);
			return -1;
		}
	}
	return n;
}

static void hace_dir(const char *r)
{
	char t[RUTA];
	size_t i;
	snprintf(t, sizeof t, "%s", r);
	for (i = 1; t[i]; i++)
		if (t[i] == '/') {
			t[i] = 0;
			mkdir(t, 0755);
			t[i] = '/';
		}
	mkdir(t, 0755);
}

int actualiza_firmas(const char *desde, char *dice, int cabe)
{
	static char cat[256 * 1024];
	char fir[400], err[300], dir[RUTA], r[RUTA], hechos[200] = "";
	u8 firma[64];
	struct url u;
	int n, i, cambiados = 0;
	unsigned long long serie = 0, vista = 0;
	char *p;
	act_hecho = act_total = 0;
	h_inicia("escudo");
	h_registro_serie = getenv("ESCUDO_TRAZA") != 0;	/* (lo de TLS va al registro de Escudo: apunta) */
	if (!desde || !*desde)
		desde = getenv("ESCUDO_ORIGEN") && *getenv("ESCUDO_ORIGEN") ? getenv("ESCUDO_ORIGEN") : ORIGEN_FIRMAS_64;
	if (lee_url(desde, &u)) {
		snprintf(dice, cabe, "el origen «%s» no se entiende", desde);
		return -1;
	}
	n = trae_texto(&u, "CATALOGO.TXT", cat, sizeof cat, err, sizeof err);
	if (n <= 0 && !strcmp(desde, ORIGEN_FIRMAS_64)) {
		/* (el sitio de siempre sin su certificado: por HTTP, como PAQUETES de
		 * Pentium. Lo que vale es la firma Ed25519 del catálogo y las sumas,
		 * no el canal: lo cambiado por el camino se rechaza igual) */
		apunta("actualizar: por HTTPS no (%s); por HTTP, con la firma del catálogo", err);
		desde = ORIGEN_FIRMAS_HTTP;
		lee_url(desde, &u);
		n = trae_texto(&u, "CATALOGO.TXT", cat, sizeof cat, err, sizeof err);
	}
	if (n <= 0) {
		snprintf(dice, cabe, "no se trae el catálogo: %s", err);
		return -2;
	}
	if (trae_texto(&u, "CATALOGO.FIR", fir, sizeof fir, err, sizeof err) < 136 || strncmp(fir, "ed25519 ", 8) ||
	    !h_de_hex(fir + 8, firma, 64)) {
		snprintf(dice, cabe, "el catálogo no trae su firma (CATALOGO.FIR): no se usa");
		return -3;
	}
	if (crypto_ed25519_check(firma, CLAVE_FAMILIA, (const u8 *)cat, (size_t)n)) {
		snprintf(dice, cabe, "la firma del catálogo no es buena: no se usa nada de él");
		apunta("actualizar: la firma de %sCATALOGO.TXT no es buena", desde);
		return -3;
	}
	/* la serie: no hacia atrás */
	if ((p = strstr(cat, "\nserie=")))
		serie = strtoull(p + 7, 0, 10);
	snprintf(r, sizeof r, "%s/serie_catalogo.txt", dir_estado);
	{
		char t[32];
		int k = h_lee_archivo(r, t, sizeof t - 1);
		if (k > 0) {
			t[k] = 0;
			vista = strtoull(t, 0, 10);
		}
	}
	if (serie < vista) {
		snprintf(dice, cabe, "el catálogo es más viejo que el último visto (serie %llu < %llu): no se usa", serie, vista);
		return -4;
	}
	dir_firmas_escribir(dir);
	hace_dir(dir);
	/* lo que hay que traer */
	for (i = 0; i < 3; i++) {
		char linea[64], ver[32], arch[32], hx[80], tengo[32];
		unsigned long long tam;
		u8 suma[32], s2[32];
		char tmp[RUTA];
		int fd, k;
		snprintf(linea, sizeof linea, "\npaquete=%s ", PAQ[i]);
		p = strstr(cat, linea);
		if (!p || sscanf(p + strlen(linea), "%31s %31s %llu %79s", ver, arch, &tam, hx) != 4 || !hex32(hx, suma) ||
		    !nombre_bueno(arch)) {
			snprintf(dice, cabe, "el catálogo no lleva «%s»", PAQ[i]);
			return -5;
		}
		version_de(dir, PAQ[i], tengo, sizeof tengo);
		if (!strcmp(tengo, ver))
			continue;
		act_total += (u32)tam;
		snprintf(tmp, sizeof tmp, "%s/.%s.hpq", dir, PAQ[i]);
		fd = open(tmp, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
		if (fd < 0) {
			snprintf(dice, cabe, "no se puede escribir en %s", dir);
			return -6;
		}
		unlink(tmp);
		if (trae(&u, arch, fd, tam, err, sizeof err) || suma_fd(fd, s2) || memcmp(s2, suma, 32) ||
		    (u64)lseek(fd, 0, SEEK_END) != tam) {
			close(fd);
			snprintf(dice, cabe, "%s: %s", arch, err[0] ? err : "la suma no es la del catálogo");
			apunta("actualizar: %s", dice);
			return -7;
		}
		err[0] = 0;
		k = desempaqueta(fd, dir, err, sizeof err);
		close(fd);
		if (k < 0) {
			snprintf(dice, cabe, "%s: %s", arch, err);
			apunta("actualizar: %s", dice);
			return -8;
		}
		/* la versión, apuntada en cuanto está */
		{
			char vr[RUTA], t[512], nt[600];
			int m = 0, j;
			const char *q;
			snprintf(vr, sizeof vr, "%s/VERSIONES.TXT", dir);
			j = h_lee_archivo(vr, t, sizeof t - 1);
			t[j > 0 ? j : 0] = 0;
			for (q = t; *q; ) {
				const char *e = strchr(q, '\n');
				int l = e ? (int)(e - q) + 1 : (int)strlen(q);
				if (strncmp(q, PAQ[i], strlen(PAQ[i])) || q[strlen(PAQ[i])] != ' ')
					m += snprintf(nt + m, sizeof nt - m, "%.*s", l, q);
				q += l;
			}
			m += snprintf(nt + m, sizeof nt - m, "%s %s\n", PAQ[i], ver);
			h_escribe_archivo(vr, nt, (u32)m);
		}
		snprintf(hechos + strlen(hechos), sizeof hechos - strlen(hechos), "%s%s %s", cambiados ? ", " : "", PAQ[i], ver);
		cambiados++;
	}
	{
		char t[32];
		int k = snprintf(t, sizeof t, "%llu\n", serie);
		h_escribe_archivo(r, t, (u32)k);
	}
	if (!cambiados) {
		snprintf(dice, cabe, "las firmas ya estaban al día%s", u.seguro || u.carpeta ? "" : " (por HTTP: catálogo con su firma buena)");
		apunta("actualizar: ya al día (de %s)", desde);
		return 1;
	}
	snprintf(dice, cabe, "firmas nuevas: %s%s", hechos, u.seguro || u.carpeta ? "" : " (por HTTP: comprobadas con la firma del catálogo)");
	apunta("actualizar: %s (de %s, a %s)", hechos, desde, dir);
	return 0;
}
