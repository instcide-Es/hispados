/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/actualizar.c - Hispa-64, etapa 12: ACTUALIZAR,
 * las actualizaciones y los paquetes del sistema instalado (docs/64/HISPA-64.md,
 * sección 29), como PAQUETES de Hispa-Pentium:
 *
 *  - **El catálogo firmado, dos veces**: CATALOGO.TXT y CATALOGO.FIR de
 *    http(s)://actualiza.hispados.es/64/ (o lo que diga
 *    /sistema/ACTUALIZA.URL, o --desde). [Hispa-Servidor] CATALOGO.FIR trae
 *    DOS firmas: Ed25519 (RFC 8032; con monocypher) y la poscuántica
 *    ML-DSA-65 (FIPS 204; castel/nucleo32/ssh/mldsa65.c), con las dos
 *    claves públicas de la familia (la de castel/nucleo32/clave.cas y la de
 *    nucleo64/firma/clave_mldsa65.h, aquí dentro; con CLAVE_PRUEBA y
 *    CLAVE_PRUEBA_PQ al compilar, otras: las de las pruebas). Si falta una o
 *    una no es buena, no se usa nada (firmacat.c). «serie=» no puede bajar (contra la vuelta atrás a versiones
 *    viejas): la última vista, en /sistema/ACTUALIZA.SER (y, como poco, la
 *    de la unidad, /ACTUALIZA.SER: la del catálogo de cuando se hizo la
 *    imagen). «caduca=» (UTC; la pone catalogo64.py al firmar): pasada
 *    (con 7 días de margen) o sin ella, el catálogo no vale (contra el que
 *    sirve siempre el mismo catálogo viejo para esconder las actualizaciones);
 *    cuando le quedan menos de 30 (90 por omisión: desde el día 60), avisa.
 *    Lo que se baja a la memoria (el catálogo y su firma), 4 MB como mucho.
 *        HISPA64-CATALOGO 1
 *        serie=N
 *        caduca=AAAA-MM-DDThh:mm:ssZ
 *        sistema=VERSIÓN ARCHIVO OCTETOS SHA256
 *        paquete=NOMBRE VERSIÓN ARCHIVO OCTETOS SHA256 DESCRIPCIÓN
 *  - **Las descargas siguen donde se cortaron**: lo bajado va a
 *    /sistema/descargas/ARCHIVO.PAR (con ARCHIVO.PAI: la dirección, la ETag
 *    y Last-Modified); la vez siguiente (o el reintento: hasta 5), Range con
 *    If-Range; 30 s sin datos, se corta. Al acabar, su tamaño y su SHA-256,
 *    los del catálogo (firmado): si no, se tira.
 *  - **El sistema, en la otra copia**: el sistema nuevo (un tar: HISPA64.BIN,
 *    HISPA64.SIM, VERSION, SUMAS.TXT y prog/...) se escribe en /boot/B si se
 *    ha arrancado de la A (o al revés), se lee otra vez y se compara con
 *    SUMAS.TXT; luego, el grubenv: «nueva=B probar=1». Al reiniciar, GRUB la
 *    prueba una vez; si llega a estar en marcha 15 s, el núcleo la deja como
 *    la de cada día (Instala64); si no, GRUB vuelve sola a la A. Mientras se
 *    escribe, /sistema/ACTUALIZANDO: si se corta (la luz), al arrancar se
 *    comprueba /sistema y la A sigue como estaba.
 *  - **Los paquetes**: un tar con INFO.TXT y prog/... en /sistema/paquetes/
 *    NOMBRE (GRUB los carga como los demás programas: /paquetes/modulos.cfg).
 *
 *   ACTUALIZAR [--desde URL] [--si] [--ventana]   (mira y actualiza todo)
 *   ACTUALIZAR lista                     (el catálogo: lo que hay y lo instalado)
 *   ACTUALIZAR instala NOMBRE | quita NOMBRE
 *   ACTUALIZAR estado                    (la copia en marcha, la otra, el grubenv)
 *   ACTUALIZAR lista-cd                  [Hispa-Servidor] los paquetes que trajo el CD
 *   ACTUALIZAR instala-cd NOMBRE         [Hispa-Servidor] instalar uno de ellos, sin red
 *   ACTUALIZAR local /RUTA/SISTEMA.H64   [Hispa-Servidor] el sistema de un archivo de aquí
 *
 *  - [Hispa-Servidor] **local**: un sistema (.H64, el de catalogo64.py
 *    «sistema») que ya está en este equipo (subido por SSH con la cuenta
 *    administradora), SIN catálogo: para un equipo sin la clave de la
 *    familia (las imágenes de ensayo) o sin Internet. Lo mismo que con el
 *    catálogo de ahí en adelante: la otra copia, SUMAS.TXT comprobado leyendo
 *    otra vez, y el grubenv para probarla una vez (si no arranca bien, GRUB
 *    vuelve solo a la de ahora). Solo uid 0 (ADMIN), que ya podía escribir
 *    /sistema: no da nada nuevo; lo de fiarse del archivo es de quien lo
 *    sube (avisa; sin --si, pregunta).
 *
 *  - [Hispa-Servidor, fase 3] **Los paquetes del CD**: el CD de Hispa-Servidor
 *    trae los de la pila (nginx, php, acme, mariadb); INSTALAR los deja en
 *    /sistema/paquetes-cd y su lista (con su tamaño y su SHA-256) va en la
 *    unidad, /PAQUETES.TXT (con las líneas «paquete=» del catálogo): es parte
 *    del sistema (la copia A o B, que solo escribe uid 0; con Secure Boot,
 *    firmada). instala-cd mira el tamaño y el SHA-256 contra esa lista y lo
 *    instala como uno del catálogo. Al instalar un paquete (de donde sea),
 *    sus .servicio (servicios/ y prog/) van a /sistema/servicios; al
 *    quitarlo, se quitan.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include <curl/curl.h>
#include "bearssl.h"
#include "monocypher-ed25519.h"
#include "firmacat.h"
#include "firma/clave_mldsa65.h"
#include "so.h"
#include "disco.h"
#include "ui.h"

#define URL_FAMILIA "https://actualiza.hispados.es/64/"
#define SIS "/sistema"
#define MAX_PAQ 64

/* la clave pública de la familia: la de castel/nucleo32/clave.cas (huella
 * 3ae4b4b9447dc1c4; pruebas.sh mira que sea la misma) */
static const uint8_t CLAVE_FAMILIA[32] __attribute__((unused)) = {
	0x3A, 0xE4, 0xB4, 0xB9, 0x44, 0x7D, 0xC1, 0xC4, 0xCC, 0x04, 0xA7, 0x57, 0x63, 0x37, 0x56, 0x9A,
	0x30, 0x59, 0xA5, 0xB9, 0xB5, 0x19, 0x59, 0x10, 0x09, 0xF9, 0xF6, 0x20, 0x6E, 0xAF, 0x5F, 0xA3 };
static uint8_t clave[32];
/* [Hispa-Servidor] la ML-DSA-65 (la de firma/clave_mldsa65.h; vacía: aún no
 * hay, y no vale ningún catálogo) */
static uint8_t clave_pq[MLDSA65_PK];
static int hay_clave_pq;
/* [Hispa-Servidor] ¿una imagen de ENSAYO? (sin la clave ML-DSA-65 de la
 * familia: firma/clave_mldsa65.h vacía, lo que imagen.sh solo deja con
 * CLAVE_PQ_PENDIENTE=1; ningún catálogo vale). Solo entonces «local» escribe
 * un .H64 sin firma; con la clave (la de la familia o la de las pruebas),
 * «local» quiere su catálogo firmado al lado */
#ifdef CLAVE_PRUEBA
#define ENSAYO_SIN_CLAVE 0
#else
#define ENSAYO_SIN_CLAVE (sizeof CLAVE_PQ_FAMILIA_HEX != 2 * MLDSA65_PK + 1)
#endif
static const char *nombre_clave = "las de la familia Hispa-DOS";

extern const unsigned char curl_ca_embed[];

typedef struct {
	char nombre[16], version[24], archivo[64], sha[65], desc[200];
	uint64_t tam;
} paquete;

static char base[400], ranura[4], otra[4], cacert[300];
static char sis_ver[24], sis_arch[64], sis_sha[65];
static uint64_t sis_tam, serie;
static paquete paq[MAX_PAQ];
static int n_paq, con_si;

/* ---- texto ---- */
static int isdigit_(int c) { return c >= '0' && c <= '9'; }

static int compara_versiones(const char *a, const char *b)
{
	while (*a || *b) {
		long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10);

		if (x != y)
			return x < y ? -1 : 1;
		if (*a == '.')
			a++;
		if (*b == '.')
			b++;
		if (!*a && !*b)
			break;
		if ((*a && !isdigit_(*a)) || (*b && !isdigit_(*b)))
			break;
	}
	return 0;
}

static void hex_de(const uint8_t *d, int n, char *t)
{
	int i;

	for (i = 0; i < n; i++)
		sprintf(t + i * 2, "%02x", d[i]);
	t[n * 2] = 0;
}

/* [A-1, Claude 1] sin seguir un enlace en su sitio (O_NOFOLLOW), como
 * todo lo que se abre de /sistema: no depende de que una cuenta no pueda
 * escribir allí */
static int sha256_archivo(const char *ruta, char *hex)
{
	static uint8_t b[1 << 20];
	br_sha256_context c;
	uint8_t h[32];
	int fd = open(ruta, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
	ssize_t r;

	if (fd < 0)
		return -1;
	br_sha256_init(&c);
	while ((r = read(fd, b, sizeof b)) > 0)
		br_sha256_update(&c, b, (size_t)r);
	close(fd);
	if (r < 0)
		return -1;
	br_sha256_out(&c, h);
	hex_de(h, 32, hex);
	return 0;
}

static uint64_t tam_de(const char *ruta)
{
	struct stat st;

	return stat(ruta, &st) ? 0 : (uint64_t)st.st_size;
}

/* ---- bajar ---- */
typedef struct {
	int fd;			/* -1: a la memoria */
	uint8_t *mem;
	size_t n, cabe;
	uint64_t desde, recibidos, total;
	long codigo;
	char etag[200], modif[200];
	int vista_cabecera, truncado, demasiado;
	time_t ultimo;
} bajada;
#define MAX_MEM (4u << 20)	/* lo que se baja a la memoria: 4 MB como mucho */

static size_t al_escribir(char *d, size_t t, size_t n, void *u)
{
	bajada *b = u;
	size_t k = t * n;

	if (b->fd < 0) {
		/* (a la memoria solo va el catálogo y su firma: con un tope, que un
		 * espejo malo no se coma la memoria) */
		if (b->n + k > MAX_MEM) {
			b->demasiado = 1;
			return 0;
		}
		if (b->n + k + 1 > b->cabe) {
			size_t c = (b->n + k + 1) * 2;
			uint8_t *m = realloc(b->mem, c);

			if (!m)
				return 0;
			b->mem = m;
			b->cabe = c;
		}
		memcpy(b->mem + b->n, d, k);
		b->n += k;
		b->mem[b->n] = 0;
	} else {
		/* (se pidió desde un sitio y el servidor lo manda entero: desde el principio) */
		if (b->desde && b->codigo == 200 && !b->truncado) {
			if (ftruncate(b->fd, 0) || lseek(b->fd, 0, SEEK_SET) < 0)
				return 0;
			b->truncado = 1;
			ui_dice("el servidor manda el archivo entero (ha cambiado): desde el principio");
		}
		if (write(b->fd, d, k) != (ssize_t)k)
			return 0;
	}
	b->recibidos += k;
	return k;
}

static size_t al_cabecera(char *d, size_t t, size_t n, void *u)
{
	bajada *b = u;
	size_t k = t * n;
	char l[400];

	snprintf(l, sizeof l, "%.*s", (int)k, d);
	l[strcspn(l, "\r\n")] = 0;
	if (!strncmp(l, "HTTP/", 5)) {
		char *e = strchr(l, ' ');

		b->codigo = e ? atol(e + 1) : 0;
		b->etag[0] = b->modif[0] = 0;
	} else if (!strncasecmp(l, "ETag:", 5)) {
		snprintf(b->etag, sizeof b->etag, "%s", l + 5 + strspn(l + 5, " "));
	} else if (!strncasecmp(l, "Last-Modified:", 14)) {
		snprintf(b->modif, sizeof b->modif, "%s", l + 14 + strspn(l + 14, " "));
	}
	return k;
}

static int al_progreso(void *u, curl_off_t total, curl_off_t ahora, curl_off_t a, curl_off_t b_)
{
	bajada *b = u;
	time_t t = time(NULL);

	(void)a;
	(void)b_;
	if (b->fd >= 0 && total > 0 && t != b->ultimo) {
		b->ultimo = t;
		ui_progreso((int)((b->desde + (uint64_t)ahora) * 100 / (b->total ? b->total : b->desde + (uint64_t)total)), "bajando: %llu de %llu KB",
			    (unsigned long long)((b->desde + (uint64_t)ahora) / 1024), (unsigned long long)((b->total ? b->total : b->desde + (uint64_t)total) / 1024));
	}
	return 0;
}

static int pide(const char *url, bajada *b, const char *si_rango)
{
	CURL *c = curl_easy_init();
	struct curl_slist *h = NULL;
	struct curl_blob ca;
	CURLcode r;
	char t[300];

	if (!c)
		return -1;
	curl_easy_setopt(c, CURLOPT_URL, url);
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, al_escribir);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, b);
	curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, al_cabecera);
	curl_easy_setopt(c, CURLOPT_HEADERDATA, b);
	curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, al_progreso);
	curl_easy_setopt(c, CURLOPT_XFERINFODATA, b);
	curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 30L);
	curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L);
	curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
	curl_easy_setopt(c, CURLOPT_USERAGENT, "ACTUALIZAR (Hispa-64)");
	if (cacert[0]) {
		curl_easy_setopt(c, CURLOPT_CAINFO, cacert);
	} else {
		ca.data = (void *)curl_ca_embed;
		ca.len = strlen((const char *)curl_ca_embed);
		ca.flags = CURL_BLOB_NOCOPY;
		curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &ca);
	}
	if (b->desde) {
		curl_easy_setopt(c, CURLOPT_RESUME_FROM_LARGE, (curl_off_t)b->desde);
		if (si_rango && si_rango[0]) {
			snprintf(t, sizeof t, "If-Range: %s", si_rango);
			h = curl_slist_append(h, t);
			curl_easy_setopt(c, CURLOPT_HTTPHEADER, h);
		}
	}
	r = curl_easy_perform(c);
	if (h)
		curl_slist_free_all(h);
	curl_easy_cleanup(c);
	if (r != CURLE_OK) {
		ui_dice("la descarga se ha cortado: %s (%llu octetos recibidos)", curl_easy_strerror(r), (unsigned long long)b->recibidos);
		return -1;
	}
	if (b->codigo != 200 && b->codigo != 206) {
		ui_dice("el servidor contesta %ld", b->codigo);
		return -2;
	}
	return 0;
}

/* a la memoria (el catálogo) */
static uint8_t *baja_mem(const char *archivo, size_t *n)
{
	char url[600];
	bajada b;
	int k;

	snprintf(url, sizeof url, "%s%s", base, archivo);
	for (k = 1; k <= 3; k++) {
		memset(&b, 0, sizeof b);
		b.fd = -1;
		if (!pide(url, &b, NULL)) {
			*n = b.n;
			return b.mem ? b.mem : calloc(1, 1);
		}
		free(b.mem);
		if (b.demasiado) {
			ui_aviso("%s es demasiado grande (más de %u MB): no se usa.", archivo, MAX_MEM >> 20);
			ui_dice("MAL: %s de más de %u octetos", archivo, MAX_MEM);
			break;
		}
	}
	return NULL;
}

/* a /sistema/descargas/ARCHIVO, siguiendo lo que hubiera; comprobado.
 * [A-1, Claude 1] el .PAR, sin seguir un enlace en su sitio (O_NOFOLLOW):
 * si lo hubiera, ELOOP y no se baja (no se escribe adonde apunte) */
static int baja_archivo(const char *archivo, uint64_t tam, const char *sha)
{
	char fin_[400], par[420], pai[420], url[600], h[65], t[900], etag[200] = "", modif[200] = "", u[600] = "";
	int intento;

	snprintf(fin_, sizeof fin_, SIS "/descargas/%s", archivo);
	snprintf(par, sizeof par, "%s.PAR", fin_);
	snprintf(pai, sizeof pai, "%s.PAI", fin_);
	snprintf(url, sizeof url, "%s%s", base, archivo);
	haz_carpetas(SIS "/descargas");
	if (tam_de(fin_) == tam && !sha256_archivo(fin_, h) && !strcmp(h, sha)) {
		ui_dice("%s ya está bajado (y su SHA-256 es la del catálogo)", archivo);
		return 0;
	}
	unlink(fin_);
	/* lo bajado de otra vez: ¿de la misma dirección? */
	{
		size_t n;
		uint8_t *d = lee_todo(pai, &n);

		if (d) {
			char *p, *q;

			for (p = (char *)d; p && *p; p = q) {
				q = strchr(p, '\n');
				if (q)
					*q++ = 0;
				if (!strncmp(p, "url=", 4))
					snprintf(u, sizeof u, "%s", p + 4);
				else if (!strncmp(p, "etag=", 5))
					snprintf(etag, sizeof etag, "%s", p + 5);
				else if (!strncmp(p, "modificado=", 11))
					snprintf(modif, sizeof modif, "%s", p + 11);
			}
			free(d);
		}
		if (strcmp(u, url) || tam_de(par) > tam) {
			unlink(par);
			etag[0] = modif[0] = 0;
		}
	}
	for (intento = 1; intento <= 5; intento++) {
		bajada b;
		int fd, r;

		memset(&b, 0, sizeof b);
		b.desde = tam_de(par);
		b.total = tam;
		if (b.desde == tam) {
			ui_dice("%s: ya estaba entero en %s", archivo, par);
			break;
		}
		fd = open(par, O_WRONLY | O_CREAT | O_APPEND | O_NOFOLLOW | O_CLOEXEC, 0644);
		if (fd < 0) {
			ui_aviso("No se puede escribir en %s (%s).", par, strerror(errno));
			return -1;
		}
		b.fd = fd;
		if (intento > 1)
			ui_progreso((int)(b.desde * 100 / tam), "Reintentando (%d de 5)", intento);
		if (b.desde)
			ui_dice("%s: sigue donde se cortó (desde %llu octetos, de %llu), con Range e If-Range «%s»", archivo, (unsigned long long)b.desde,
				(unsigned long long)tam, etag[0] ? etag : modif);
		else
			ui_dice("%s: se baja (%llu octetos)", archivo, (unsigned long long)tam);
		r = pide(url, &b, etag[0] ? etag : modif);
		fsync(fd);
		close(fd);
		if (b.etag[0])
			snprintf(etag, sizeof etag, "%s", b.etag);
		if (b.modif[0])
			snprintf(modif, sizeof modif, "%s", b.modif);
		snprintf(t, sizeof t, "url=%s\netag=%s\nmodificado=%s\n", url, etag, modif);
		escribe_todo(pai, t, strlen(t));
		if (r == -2 && b.codigo == 416) {
			unlink(par);	/* (lo de antes no vale: desde el principio) */
			continue;
		}
		if (!r && tam_de(par) >= tam)
			break;
		if (r == -2 && b.codigo == 404) {
			ui_aviso("El servidor no tiene %s.", archivo);
			return -1;
		}
		sleep(intento < 3 ? 1 : 3);
	}
	if (tam_de(par) != tam) {
		ui_aviso("No se ha podido bajar %s (lleva %llu de %llu octetos): la próxima vez seguirá desde ahí.", archivo,
			 (unsigned long long)tam_de(par), (unsigned long long)tam);
		return -1;
	}
	if (sha256_archivo(par, h) || strcmp(h, sha)) {
		ui_aviso("%s no es lo que dice el catálogo (su SHA-256 no casa): se tira.", archivo);
		ui_dice("MAL: la SHA-256 de %s es %s y el catálogo dice %s", archivo, h, sha);
		unlink(par);
		unlink(pai);
		return -1;
	}
	if (rename(par, fin_)) {
		ui_aviso("No se puede dejar %s en su sitio (%s).", fin_, strerror(errno));
		return -1;
	}
	unlink(pai);
	ui_dice("%s bajado: %llu octetos, SHA-256 %s (la del catálogo)", archivo, (unsigned long long)tam, h);
	return 0;
}

/* ---- el catálogo ---- */
/* el catálogo (cat, n) y su firma (fir, nf), de la red o de un disco: las
 * dos firmas, «caduca=», la cabecera, lo que trae y la serie (que no baja).
 * Se queda con cat y fir (los suelta). 0 si vale */
static int comprueba_catalogo(uint8_t *cat, size_t n, uint8_t *fir, size_t nf)
{
	char *p, *q;
	uint64_t vista = 0;

	/* [Hispa-Servidor] las dos firmas, Ed25519 y ML-DSA-65: si falta una o
	 * una es mala, nada */
	{
		char por[400], corto[200];

		if (firmacat_comprueba(cat, n, fir, nf, clave, hay_clave_pq ? clave_pq : NULL, por, sizeof por, corto, sizeof corto)) {
			ui_aviso("%s (Con %s.)", por, nombre_clave);
			ui_dice("MAL: %s", corto);
			free(cat);
			free(fir);
			return -1;
		}
	}
	free(fir);
	ui_dice("el catálogo, con sus dos firmas buenas (Ed25519 y ML-DSA-65, %s): %zu octetos", nombre_clave, n);
	/* [contra el catálogo congelado] su «caduca=» (firmada): uno viejo no vale */
	{
		char por[500], corto[200];
		int64_t cad;
		int r = firmacat_vigente(cat, n, (int64_t)time(NULL), &cad, por, sizeof por, corto, sizeof corto);

		if (r < 0) {
			ui_aviso("%s", por);
			ui_dice("MAL: %s", corto);
			free(cat);
			return -1;
		}
		if (r == 1)
			ui_dice("aviso: %s", por);
		else {
			time_t tc = (time_t)cad;
			struct tm g;
			char f[40] = "?";

			if (r == 2) {	/* (vale, pero le quedan menos de 30 días) */
				ui_aviso("%s", por);
				ui_dice("aviso: %s", corto);
			}
			if (gmtime_r(&tc, &g))
				strftime(f, sizeof f, "%Y-%m-%d %H:%M UTC", &g);
			ui_dice("el catálogo vale hasta el %s", f);
		}
	}
	if (strncmp((char *)cat, "HISPA64-CATALOGO 1", 18)) {
		ui_aviso("El catálogo no es de Hispa-64 («HISPA64-CATALOGO 1»).");
		free(cat);
		return -1;
	}
	n_paq = 0;
	sis_ver[0] = 0;
	serie = 0;
	for (p = (char *)cat; p && *p; p = q) {
		q = strchr(p, '\n');
		if (q)
			*q++ = 0;
		p[strcspn(p, "\r")] = 0;
		if (!strncmp(p, "serie=", 6)) {
			serie = strtoull(p + 6, NULL, 10);
		} else if (!strncmp(p, "sistema=", 8)) {
			unsigned long long t;

			if (sscanf(p + 8, "%23s %63s %llu %64s", sis_ver, sis_arch, &t, sis_sha) == 4)
				sis_tam = t;
		} else if (!strncmp(p, "paquete=", 8) && n_paq < MAX_PAQ) {
			paquete *x = &paq[n_paq];
			unsigned long long t;
			int k = 0;

			if (sscanf(p + 8, "%15s %23s %63s %llu %64s %n", x->nombre, x->version, x->archivo, &t, x->sha, &k) >= 5) {
				x->tam = t;
				snprintf(x->desc, sizeof x->desc, "%s", k ? p + 8 + k : "");
				n_paq++;
			}
		}
	}
	free(cat);
	/* la serie: nunca más baja que la última vista (/sistema/ACTUALIZA.SER) ni
	 * que la del catálogo de cuando se hizo este sistema (/ACTUALIZA.SER, de
	 * la unidad: lo pone imagen.sh; así, recién instalado, no vale uno de antes) */
	{
		size_t m;
		uint8_t *s = lee_todo(SIS "/ACTUALIZA.SER", &m);

		if (s) {
			vista = strtoull((char *)s, NULL, 10);
			free(s);
		}
		s = lee_todo("/ACTUALIZA.SER", &m);
		if (s) {
			uint64_t v = strtoull((char *)s, NULL, 10);

			if (v > vista)
				vista = v;
			free(s);
		}
		if (serie < vista) {
			ui_aviso("El catálogo es más viejo que el último que se usó (serie %llu, y la última fue %llu): no se usa (¿alguien quiere volver a versiones viejas?).",
				 (unsigned long long)serie, (unsigned long long)vista);
			ui_dice("MAL: la serie del catálogo baja (%llu < %llu)", (unsigned long long)serie, (unsigned long long)vista);
			return -1;
		}
		if (serie > vista) {
			char t[32];

			snprintf(t, sizeof t, "%llu\n", (unsigned long long)serie);
			escribe_todo(SIS "/ACTUALIZA.SER", t, strlen(t));
		}
	}
	ui_dice("el catálogo: serie %llu; el sistema %s; %d paquetes", (unsigned long long)serie, sis_ver[0] ? sis_ver : "(ninguno)", n_paq);
	return 0;
}

static int lee_catalogo(void)
{
	size_t n, nf;
	uint8_t *cat, *fir;

	ui_progreso(0, "el catálogo de %s", base);
	cat = baja_mem("CATALOGO.TXT", &n);
	if (!cat) {
		ui_aviso("No se puede bajar el catálogo de %s (¿la red?).", base);
		return -1;
	}
	fir = baja_mem("CATALOGO.FIR", &nf);
	if (!fir) {
		ui_aviso("El catálogo no trae su firma (CATALOGO.FIR): no se usa.");
		free(cat);
		return -1;
	}
	return comprueba_catalogo(cat, n, fir, nf);
}

/* [Hispa-Servidor] un archivo de la carpeta del .H64 (el catálogo o su
 * firma), a la memoria: como lo bajado, 4 MB como mucho; NULL si no está */
static uint8_t *lee_de_disco(const char *dir, const char *nombre, size_t *n)
{
	char r[600];
	struct stat st;
	uint8_t *b;
	size_t k = 0;
	int fd;

	/* [L-1, Claude 1] abierto UNA vez (sin seguir un enlace en su sitio) y
	 * leído de ese descriptor: lo que se comprueba (las firmas) es lo leído,
	 * y no se vuelve a abrir por la ruta */
	snprintf(r, sizeof r, "%s/%s", dir, nombre);
	fd = open(r, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0)
		return NULL;
	if (fstat(fd, &st) || !S_ISREG(st.st_mode)) {
		close(fd);
		return NULL;
	}
	if ((uint64_t)st.st_size > MAX_MEM) {
		ui_aviso("%s es demasiado grande (más de %u MB): no se usa.", r, MAX_MEM >> 20);
		close(fd);
		return NULL;
	}
	b = malloc(MAX_MEM + 1);
	if (!b) {
		close(fd);
		return NULL;
	}
	for (;;) {
		ssize_t x = read(fd, b + k, MAX_MEM + 1 - k);

		if (x < 0 && errno == EINTR)
			continue;
		if (x < 0) {
			free(b);
			close(fd);
			return NULL;
		}
		if (x == 0)
			break;
		k += (size_t)x;
		if (k > MAX_MEM) {
			ui_aviso("%s es demasiado grande (más de %u MB): no se usa.", r, MAX_MEM >> 20);
			free(b);
			close(fd);
			return NULL;
		}
	}
	close(fd);
	b[k] = 0;
	*n = k;
	return b;
}

/* [L-1, Claude 1] el .H64 de «local», COPIADO a /sistema/descargas (solo
 * uid 0 escribe allí) antes de comprobar nada: el origen está en la casa de
 * una cuenta, y otro proceso de esa cuenta (sin la contraseña de ADMIN)
 * podría cambiarlo entre la comprobación y el uso. Se abre UNA vez, sin
 * seguir un enlace en su sitio (O_NOFOLLOW) y solo si es un archivo de
 * verdad; el tamaño, la SHA-256 y el tar salen luego de la copia. En «copia»
 * su ruta; 0 si bien */
static int copia_local(const char *ruta, const char *nom, char *copia, size_t cabe, uint64_t *tam)
{
	static uint8_t b[1 << 20];
	struct stat st;
	int fd, fo;
	uint64_t k = 0;

	*tam = 0;
	fd = open(ruta, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0 || fstat(fd, &st) || !S_ISREG(st.st_mode)) {
		if (fd >= 0)
			close(fd);
		ui_aviso("%s no es un archivo de verdad (o es un enlace): no se usa.", ruta);
		return -1;
	}
	haz_carpetas(SIS "/descargas");
	snprintf(copia, cabe, SIS "/descargas/local-%s", nom);
	unlink(copia);
	fo = open(copia, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (fo < 0) {
		ui_aviso("No se puede escribir %s: %s.", copia, strerror(errno));
		close(fd);
		return -1;
	}
	for (;;) {
		ssize_t x = read(fd, b, sizeof b), e = 0;

		if (x < 0 && errno == EINTR)
			continue;
		if (x <= 0) {
			if (x < 0)
				k = (uint64_t)-1;
			break;
		}
		while (e < x) {
			ssize_t w = write(fo, b + e, (size_t)(x - e));

			if (w < 0 && errno == EINTR)
				continue;
			if (w <= 0) {
				k = (uint64_t)-1;
				break;
			}
			e += w;
		}
		if (k == (uint64_t)-1)
			break;
		k += (uint64_t)x;
	}
	close(fd);
	if (k == (uint64_t)-1 || fsync(fo) || close(fo)) {
		ui_aviso("No se ha podido copiar %s a %s (¿sin sitio en /sistema?).", ruta, copia);
		unlink(copia);
		return -1;
	}
	*tam = k;
	return 0;
}

/* ---- sacar un tar (en un archivo) a una carpeta, con sus sumas ---- */
/* [A-1, Claude 1] el tar y cada archivo que se escribe, sin seguir un enlace
 * en su sitio (O_NOFOLLOW): con uno, ELOOP y no se escribe nada por él */
static int saca_tar(const char *tar, const char *dest, int *n_arch)
{
	static uint8_t b[1 << 20];
	uint8_t h[512];
	int fd = open(tar, O_RDONLY | O_NOFOLLOW | O_CLOEXEC), k = 0;
	char ruta[700];

	if (fd < 0)
		return -1;
	for (;;) {
		uint64_t tam, quedan;
		char nombre[256];
		int g;
		size_t i;

		if (read(fd, h, 512) != 512 || !h[0])
			break;
		tam = 0;
		for (i = 124; i < 136 && h[i]; i++)
			if (h[i] >= '0' && h[i] <= '7')
				tam = tam * 8 + (uint64_t)(h[i] - '0');
		if (h[345])
			snprintf(nombre, sizeof nombre, "%.155s/%.100s", (char *)h + 345, (char *)h);
		else
			snprintf(nombre, sizeof nombre, "%.100s", (char *)h);
		if (strstr(nombre, "..") || nombre[0] == '/') {
			close(fd);
			errno = EINVAL;
			return -1;
		}
		snprintf(ruta, sizeof ruta, "%s/%s", dest, nombre);
		if (h[156] == '5') {
			haz_carpetas(ruta);
			continue;
		}
		{
			char c[700], *s;

			snprintf(c, sizeof c, "%s", ruta);
			s = strrchr(c, '/');
			if (s) {
				*s = 0;
				haz_carpetas(c);
			}
		}
		g = open(ruta, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0644);
		if (g < 0) {
			close(fd);
			return -1;
		}
		quedan = tam;
		while (quedan) {
			size_t x = quedan > sizeof b ? sizeof b : (size_t)quedan;

			if (read(fd, b, x) != (ssize_t)x || write(g, b, x) != (ssize_t)x) {
				close(g);
				close(fd);
				return -1;
			}
			quedan -= x;
		}
		if (fsync(g) || close(g)) {
			close(fd);
			return -1;
		}
		if (tam % 512)
			lseek(fd, (off_t)(512 - tam % 512), SEEK_CUR);
		k++;
		ui_progreso(40 + k % 50, "escribiendo %s", nombre);
	}
	close(fd);
	*n_arch = k;
	return 0;
}

/* SUMAS.TXT («SHA256  ruta»): todo, leído otra vez y comparado */
static int comprueba_sumas(const char *dir, int *n)
{
	char r[700], h[65];
	size_t m;
	uint8_t *s;
	char *p, *q;
	int k = 0;

	snprintf(r, sizeof r, "%s/SUMAS.TXT", dir);
	s = lee_todo(r, &m);
	if (!s)
		return -1;
	for (p = (char *)s; p && *p; p = q) {
		char sha[65], nombre[300];

		q = strchr(p, '\n');
		if (q)
			*q++ = 0;
		if (sscanf(p, "%64s %299s", sha, nombre) != 2)
			continue;
		snprintf(r, sizeof r, "%s/%s", dir, nombre);
		if (sha256_archivo(r, h) || strcmp(h, sha)) {
			ui_dice("MAL: %s, escrito, no es lo que debe (SHA-256)", r);
			free(s);
			return -1;
		}
		k++;
	}
	free(s);
	*n = k;
	return 0;
}

/* modulos.cfg de una carpeta prog: «module2 PREFIJO/F F» */
static int haz_modulos(const char *prog, const char *prefijo, char *b, size_t cabe)
{
	DIR *d = opendir(prog);
	struct dirent *e;
	size_t l = strlen(b);
	char *nombres[512];
	int n = 0, k;

	if (!d)
		return -1;
	while ((e = readdir(d)) && n < 512) {
		size_t ln = strlen(e->d_name);

		/* ([etapa 13] las .sig de un sistema firmado no son módulos: GRUB las
		 * lee al cargar cada uno; la lista del GRUB firmado es modulos-firmado.cfg) */
		if (e->d_name[0] != '.' && !(ln > 4 && !strcmp(e->d_name + ln - 4, ".sig")))
			nombres[n++] = strdup(e->d_name);
	}
	closedir(d);
	/* (Claude 1) cada nombre va tal cual a una línea de GRUB: solo letras,
	 * cifras, «.», «_», «-» y «+» (un espacio o un salto de línea metería otra
	 * orden de GRUB); si uno no cumple, nada.
	 * (El «+»: libstdc++.so.6, que va en prog/ de todo sistema hecho con el
	 * compilador cruzado y que imagen.sh ya pone en su grub.cfg; sin él,
	 * ninguno de esos sistemas se podía actualizar: «un nombre que no vale».
	 * Para GRUB es una letra más: solo parte palabras con espacios, comillas,
	 * «$», «{», «}», «;», «&», «|», «<», «>», «#» y «\») */
	for (k = 0; k < n; k++) {
		const char *c;

		for (c = nombres[k]; *c; c++)
			if (!((*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '.' || *c == '_' || *c == '-' || *c == '+'))
				break;
		if (*c || strlen(nombres[k]) > 200) {
			ui_aviso("Un programa de %s con un nombre que no vale para GRUB: «%.60s» (solo letras, cifras, «.», «_», «-» y «+»).", prog, nombres[k]);
			ui_dice("MAL: un nombre que no vale para modulos.cfg en %s", prog);
			for (k = 0; k < n; k++)
				free(nombres[k]);
			return -1;
		}
	}
	for (k = 0; k < n; k++) {
		int j;

		for (j = k + 1; j < n; j++)
			if (strcmp(nombres[j], nombres[k]) < 0) {
				char *x = nombres[j];

				nombres[j] = nombres[k];
				nombres[k] = x;
			}
		{
			/* (los .xz, con su nombre sin .xz: GRUB los abre al cargarlos) */
			char m[300];
			size_t ln = strlen(nombres[k]);

			snprintf(m, sizeof m, "%s", nombres[k]);
			if (ln > 3 && !strcmp(nombres[k] + ln - 3, ".xz"))
				m[ln - 3] = 0;
			l += (size_t)snprintf(b + l, cabe - l, "module2 %s/%s %s\n", prefijo, nombres[k], m);
		}
		free(nombres[k]);
	}
	return n;
}

/* ---- el sistema ---- */
/* (mTLS del Panel, docs/64/PANEL.md §16) si el panel pide certificado de
 * cliente, avisar antes de escribir la otra copia: si la nueva no arranca y el
 * equipo vuelve solo a la de antes, o si la de antes no tiene mTLS, el panel
 * se queda con contraseña y 2FA, sin certificado */
static void aviso_mtls(void)
{
	FILE *f = fopen("/casa/.hispa/panel/panel.txt", "r");
	char l[128], modo[16] = "";
	if (!f)
		return;
	while (fgets(l, sizeof l, f))
		if (!strncmp(l, "cliente=", 8)) {
			snprintf(modo, sizeof modo, "%s", l + 8);
			modo[strcspn(modo, "\r\n")] = 0;
		}
	fclose(f);
	if (modo[0] && strcmp(modo, "apagado"))
		ui_aviso("El panel pide certificado de cliente (modo «%s»). Si la copia nueva no arranca y el equipo vuelve a la de antes, o si la de antes no tiene mTLS, el panel queda con contraseña y 2FA, sin certificado de cliente.", modo);
}

/* el sistema nuevo (el tar tar_) en la otra copia, comprobado (SUMAS.TXT), y
 * el grubenv para probarla una vez al reiniciar: 1 si va; -1 si no (la de
 * ahora sigue como estaba) */
static int escribe_copia(const char *tar_, const char *ver_)
{
	char r[400], d[400];
	static char mods[64 * 1024];
	int n = 0, m = 0;

	ui_progreso(40, "escribiendo la copia %s", otra);
	/* la marca: si se corta, al arrancar se comprueba /sistema (Instala64) */
	escribe_todo(SIS "/ACTUALIZANDO", "se escribe la otra copia del sistema\n", 36);
	sync();
	snprintf(d, sizeof d, SIS "/boot/%s", otra);
	borra_arbol(d);
	if (haz_carpetas(d)) {
		ui_aviso("No se puede crear %s.", d);
		return -1;
	}
	ui_dice("se escribe la copia %s (%s) con %s", otra, d, tar_);
	if (saca_tar(tar_, d, &n)) {
		ui_aviso("No se ha podido escribir la copia %s (%s): la de ahora (%s) sigue como estaba.", otra, strerror(errno), ranura);
		return -1;
	}
	ui_progreso(90, "comprobando lo escrito");
	sync();
	if (comprueba_sumas(d, &m)) {
		ui_aviso("Lo escrito en la copia %s no está bien: no se usa (la de ahora sigue).", otra);
		return -1;
	}
	snprintf(r, sizeof r, "%s/HISPA64.BIN", d);
	if (!tam_de(r)) {
		ui_aviso("El sistema nuevo no trae el núcleo: no se usa.");
		return -1;
	}
	if (!ver_) {
		/* [local] la versión, la del VERSION que trae */
		static char vl[32];
		size_t nv;
		uint8_t *x;

		snprintf(r, sizeof r, "%s/VERSION", d);
		x = lee_todo(r, &nv);
		snprintf(vl, sizeof vl, "%s", x ? (char *)x : "?");
		vl[strcspn(vl, "\r\n\"")] = 0;
		free(x);
		ver_ = vl;
	}
	mods[0] = 0;
	snprintf(r, sizeof r, "%s/prog", d);
	{
		char pre[64];

		snprintf(pre, sizeof pre, "/boot/%s/prog", otra);
		if (haz_modulos(r, pre, mods, sizeof mods) <= 0) {
			ui_aviso("La copia %s no trae programas que se puedan cargar (prog/): no se usa (la de ahora sigue).", otra);
			return -1;
		}
	}
	snprintf(r, sizeof r, "%s/modulos.cfg", d);
	if (escribe_todo(r, mods, strlen(mods)))
		return -1;
	snprintf(r, sizeof r, "%s/version.cfg", d);
	{
		char t[64];

		snprintf(t, sizeof t, "set ver=\"%s\"\n", ver_);
		escribe_todo(r, t, strlen(t));
	}
	sync();
	ui_dice("la copia %s, escrita y comprobada: %d archivos (%d con su SHA-256 leídos otra vez)", otra, n, m);
	{
		const char *c[] = { "actual", "nueva", "probar" }, *x[] = { ranura, otra, "1" };

		if (grubenv_pon(SIS "/boot/grubenv", c, x, 3)) {
			ui_aviso("No se puede escribir el grubenv: la copia nueva no se usará.");
			return -1;
		}
	}
	unlink(SIS "/ACTUALIZANDO");
	sync();
	ui_dice("el grubenv: actual=%s nueva=%s probar=1 (al reiniciar, GRUB prueba la %s)", ranura, otra, otra);
	ui_texto("Listo: Hispa-64 %s está en la copia %s. Al reiniciar arrancará con ella; si no llega a arrancar bien, el equipo vuelve solo a la %s (la de ahora).",
		 ver_, otra, ranura);
	return 1;
}

static int actualiza_sistema(void)
{
	char ahora[32] = "?", r[400];
	size_t k;
	uint8_t *v;

	snprintf(r, sizeof r, SIS "/boot/%s/VERSION", ranura);
	v = lee_todo(r, &k);
	if (v) {
		snprintf(ahora, sizeof ahora, "%s", (char *)v);
		ahora[strcspn(ahora, "\r\n")] = 0;
		free(v);
	}
	if (!sis_ver[0] || compara_versiones(sis_ver, ahora) <= 0) {
		ui_texto("El sistema está al día: %s (la copia %s).", ahora, ranura);
		ui_dice("el sistema, al día: %s (el catálogo: %s)", ahora, sis_ver[0] ? sis_ver : "nada");
		return 0;
	}
	ui_texto("Hay un sistema nuevo: %s (ahora, %s).", sis_ver, ahora);
	aviso_mtls();
	if (!con_si) {
		const char *op[] = { "Actualizar el sistema (se escribe en la otra copia; la de ahora queda como está)", "Ahora no" };

		if (ui_elige("¿Se actualiza?", op, 2) != 0)
			return 0;
	}
	if (baja_archivo(sis_arch, sis_tam, sis_sha))
		return -1;
	snprintf(r, sizeof r, SIS "/descargas/%s", sis_arch);
	return escribe_copia(r, sis_ver);
}

/* ---- los paquetes ---- */
static int instalado(const char *nombre, char *ver, int cabe)
{
	char r[400];
	size_t n;
	uint8_t *d;
	char *p;

	snprintf(r, sizeof r, SIS "/paquetes/%s/INFO.TXT", nombre);
	d = lee_todo(r, &n);
	ver[0] = 0;
	if (!d)
		return 0;
	p = strstr((char *)d, "version=");
	if (p) {
		snprintf(ver, cabe, "%s", p + 8);
		ver[strcspn(ver, "\r\n")] = 0;
	}
	free(d);
	return 1;
}

static int haz_modulos_paquetes(void)
{
	static char b[64 * 1024];
	DIR *d = opendir(SIS "/paquetes");
	struct dirent *e;
	int n = 0;

	b[0] = 0;
	if (d) {
		while ((e = readdir(d))) {
			char r[400], pre[300];

			if (e->d_name[0] == '.' || strchr(e->d_name, '.'))
				continue;
			snprintf(r, sizeof r, SIS "/paquetes/%s/prog", e->d_name);
			snprintf(pre, sizeof pre, "/paquetes/%s/prog", e->d_name);
			if (haz_modulos(r, pre, b, sizeof b) >= 0)
				n++;
		}
		closedir(d);
	}
	if (escribe_todo(SIS "/paquetes/modulos.cfg", b, strlen(b)))
		return -1;
	return n;
}

/* [fase 3] los .servicio de un paquete (en su carpeta servicios/ y en prog/):
 * a /sistema/servicios (pon=1), o fuera (pon=0); cuántos */
static int servicios_de_paquete(const char *dir, int pon)
{
	static const char *sub[] = { "servicios", "prog" };
	int k, n = 0;

	haz_carpetas(SIS "/servicios");
	for (k = 0; k < 2; k++) {
		char r[400];
		DIR *d;
		struct dirent *e;

		snprintf(r, sizeof r, "%s/%s", dir, sub[k]);
		d = opendir(r);
		if (!d)
			continue;
		while ((e = readdir(d))) {
			size_t l = strlen(e->d_name);
			char de[700], a[400];

			if (e->d_name[0] == '.' || l <= 9 || l > 60 || strcmp(e->d_name + l - 9, ".servicio"))
				continue;
			snprintf(de, sizeof de, "%s/%s", r, e->d_name);
			snprintf(a, sizeof a, SIS "/servicios/%s", e->d_name);
			if (pon) {
				size_t m;
				uint8_t *t = lee_todo(de, &m);

				if (t && !escribe_todo(a, t, m))
					n++;
				free(t);
			} else if (!unlink(a)) {
				n++;
			}
		}
		closedir(d);
	}
	return n;
}

/* el tar del paquete (ya comprobado), a /sistema/paquetes/NOMBRE */
static int instala_desde(const paquete *x, const char *tar)
{
	char nuevo[400], viejo[400], dest[400];
	int n = 0, m = 0, ns;

	snprintf(nuevo, sizeof nuevo, SIS "/paquetes/%s.nuevo", x->nombre);
	snprintf(viejo, sizeof viejo, SIS "/paquetes/%s.viejo", x->nombre);
	snprintf(dest, sizeof dest, SIS "/paquetes/%s", x->nombre);
	borra_arbol(nuevo);
	borra_arbol(viejo);
	haz_carpetas(nuevo);
	if (saca_tar(tar, nuevo, &n) || comprueba_sumas(nuevo, &m)) {
		ui_aviso("No se ha podido instalar el paquete %s.", x->nombre);
		borra_arbol(nuevo);
		return -1;
	}
	rename(dest, viejo);
	if (rename(nuevo, dest)) {
		rename(viejo, dest);
		return -1;
	}
	borra_arbol(viejo);
	haz_modulos_paquetes();
	ns = servicios_de_paquete(dest, 1);
	sync();
	ui_dice("el paquete %s %s, instalado en %s (%d archivos; %d servicios en " SIS "/servicios)", x->nombre, x->version, dest, n, ns);
	return 0;
}

static int instala_paquete(const paquete *x)
{
	char r[400];

	if (baja_archivo(x->archivo, x->tam, x->sha))
		return -1;
	snprintf(r, sizeof r, SIS "/descargas/%s", x->archivo);
	return instala_desde(x, r);
}

/* [fase 3] los paquetes del CD: /PAQUETES.TXT (de la unidad: del sistema) */
static int lee_paquetes_cd(void)
{
	size_t n;
	uint8_t *d = lee_todo("/PAQUETES.TXT", &n);
	char *p, *q;

	n_paq = 0;
	if (!d)
		return -1;
	for (p = (char *)d; p && *p; p = q) {
		q = strchr(p, '\n');
		if (q)
			*q++ = 0;
		p[strcspn(p, "\r")] = 0;
		if (!strncmp(p, "paquete=", 8) && n_paq < MAX_PAQ) {
			paquete *x = &paq[n_paq];
			unsigned long long t;
			int k = 0;

			if (sscanf(p + 8, "%15s %23s %63s %llu %64s %n", x->nombre, x->version, x->archivo, &t, x->sha, &k) >= 5 && !strchr(x->archivo, '/')) {
				x->tam = t;
				snprintf(x->desc, sizeof x->desc, "%s", k ? p + 8 + k : "");
				n_paq++;
			}
		}
	}
	free(d);
	return 0;
}

static int instala_cd(const char *nombre)
{
	const paquete *x = NULL;
	char r[400], h[65];
	int k;

	for (k = 0; k < n_paq; k++)
		if (!strcmp(paq[k].nombre, nombre))
			x = &paq[k];
	if (!x) {
		ui_aviso("El CD no traía el paquete «%s» (ACTUALIZAR lista-cd: los que hay).", nombre);
		return -1;
	}
	snprintf(r, sizeof r, SIS "/paquetes-cd/%s", x->archivo);
	if (tam_de(r) != x->tam || sha256_archivo(r, h) || strcmp(h, x->sha)) {
		ui_aviso("El paquete %s del CD (%s) no es el que dice la lista del sistema (tamaño o SHA-256): no se instala.", x->nombre, r);
		ui_dice("MAL: %s no coincide con /PAQUETES.TXT", r);
		return -1;
	}
	ui_dice("el paquete %s %s del CD: tamaño y SHA-256, los de /PAQUETES.TXT", x->nombre, x->version);
	return instala_desde(x, r);
}

static const paquete *busca_paq(const char *n)
{
	int k;

	for (k = 0; k < n_paq; k++)
		if (!strcmp(paq[k].nombre, n))
			return &paq[k];
	return NULL;
}

/* ---- todo ---- */
static int argumento(const char *a, const char *nombre, char *d, int cabe)
{
	const char *p = strstr(a, nombre);
	int k = 0;

	d[0] = 0;
	if (!p)
		return 0;
	p += strlen(nombre);
	while (*p == ' ')
		p++;
	while (*p && *p != ' ' && k < cabe - 1)
		d[k++] = *p++;
	d[k] = 0;
	return 1;
}

int ofi_principal(const char *args)
{
	char t[600], sistema[64], probando[8], vuelta[8], orden[32] = "", nombre[32] = "";
	int ventana = args && strstr(args, "--ventana") != NULL, r = 0, k;

	if (!args)
		args = "";
	/* [etapa 13] con cuentas, solo uid 0 (la llamada 600 y /sistema): con ADMIN */
	if (geteuid() != 0) {
		printf("ACTUALIZAR: hace falta ser administrador: «ADMIN ACTUALIZAR%s%s» (o, en el escritorio, «Actualizar…» del menú Inicio)\n", args[0] ? " " : "", args);
		return 1;
	}
	con_si = strstr(args, "--si") != NULL;
	argumento(args, "--cacert", cacert, sizeof cacert);
	{
		/* la orden: la primera palabra que no empieza por «--» (ni es su valor) */
		char a[600], *p, *ant = NULL;

		snprintf(a, sizeof a, "%s", args);
		for (p = strtok(a, " "); p; ant = p, p = strtok(NULL, " ")) {
			if (p[0] == '-' || (ant && (!strcmp(ant, "--desde") || !strcmp(ant, "--cacert"))))
				continue;
			if (!orden[0])
				snprintf(orden, sizeof orden, "%s", p);
			else if (!nombre[0])
				snprintf(nombre, sizeof nombre, "%s", p);
		}
	}
#ifdef CLAVE_PRUEBA
	firmacat_hex(CLAVE_PRUEBA, clave, 32);
	hay_clave_pq = !firmacat_hex(CLAVE_PRUEBA_PQ, clave_pq, MLDSA65_PK);
	nombre_clave = "las de PRUEBA (no las de la familia)";
#else
	memcpy(clave, CLAVE_FAMILIA, 32);
	/* (vacía: hay_clave_pq = 0; con la de verdad, sus 3904 cifras) */
	hay_clave_pq = sizeof CLAVE_PQ_FAMILIA_HEX == 2 * MLDSA65_PK + 1 && !firmacat_hex(CLAVE_PQ_FAMILIA_HEX, clave_pq, MLDSA65_PK);
#endif
	ui_inicia("ACTUALIZAR", "Actualizar Hispa-64", ventana);
	ui_pantalla("Actualizar Hispa-64");
	if (estado_de("sistema", sistema, sizeof sistema) || !strcmp(sistema, "-")) {
		ui_aviso("Hispa-64 no está instalado en este equipo (o no se ha arrancado de él): ACTUALIZAR es para el sistema instalado (INSTALAR lo instala).");
		ui_dice("sin sistema instalado: nada que hacer");
		if (!con_si)
			ui_espera("Pulse Intro para salir.");
		ui_fin();
		return 1;
	}
	estado_de("ranura", ranura, sizeof ranura);
	estado_de("probando", probando, sizeof probando);
	estado_de("vuelta", vuelta, sizeof vuelta);
	snprintf(otra, sizeof otra, "%s", !strcmp(ranura, "A") ? "B" : "A");
	ui_dice("el sistema instalado: %s, la copia %s en marcha", sistema, ranura);
	/* lo que dejó GRUB: la copia nueva no arrancó */
	{
		char v[16];

		if (!grubenv_lee(SIS "/boot/grubenv", "vuelta", v, sizeof v) && v[0]) {
			const char *c[] = { "actual" }, *x[] = { ranura };

			ui_aviso("La última actualización (la copia %s) no llegó a arrancar bien: el equipo ha vuelto solo a la %s, la de antes.", v, ranura);
			ui_dice("la copia %s no arrancó (vuelta=%s en el grubenv): se sigue con la %s", v, v, ranura);
			grubenv_pon(SIS "/boot/grubenv", c, x, 1);
		}
	}
	if (!strcmp(probando, "1")) {
		ui_texto("La copia %s se acaba de estrenar: en unos segundos queda como la de cada día. Vuelva a intentarlo entonces.", ranura);
		ui_dice("la copia %s, aún a prueba: nada", ranura);
		if (!con_si)
			ui_espera("Pulse Intro para salir.");
		ui_fin();
		return 3;
	}
	if (!strcmp(orden, "estado")) {
		char a[16], nu[16], pr[16], ver[32] = "";
		size_t n;
		uint8_t *d;

		grubenv_lee(SIS "/boot/grubenv", "actual", a, sizeof a);
		grubenv_lee(SIS "/boot/grubenv", "nueva", nu, sizeof nu);
		grubenv_lee(SIS "/boot/grubenv", "probar", pr, sizeof pr);
		snprintf(t, sizeof t, SIS "/boot/%s/VERSION", ranura);
		d = lee_todo(t, &n);
		if (d) {
			snprintf(ver, sizeof ver, "%s", (char *)d);
			ver[strcspn(ver, "\r\n")] = 0;
			free(d);
		}
		ui_texto("En marcha: la copia %s (Hispa-64 %s). El grubenv: actual=%s nueva=%s probar=%s.", ranura, ver, a, nu, pr);
		ui_dice("estado: copia %s, versión %s; grubenv actual=%s nueva=%s probar=%s", ranura, ver, a, nu, pr);
		ui_fin();
		return 0;
	}
	/* [fase 3] los paquetes del CD: sin red ni catálogo */
	if (!strcmp(orden, "lista-cd") || !strcmp(orden, "instala-cd")) {
		if (lee_paquetes_cd()) {
			ui_aviso("Este sistema no trae paquetes del CD (/PAQUETES.TXT): es el CD de Hispa-Servidor el que los lleva.");
			r = 1;
		} else if (!strcmp(orden, "lista-cd")) {
			for (k = 0; k < n_paq; k++) {
				char v[24], rr[400];

				snprintf(rr, sizeof rr, SIS "/paquetes-cd/%s", paq[k].archivo);
				ui_texto("%s %s: %s%s%s", paq[k].nombre, paq[k].version, paq[k].desc, instalado(paq[k].nombre, v, sizeof v) ? " (instalado)" : "",
					 tam_de(rr) ? "" : " (no está en " SIS "/paquetes-cd)");
				ui_dice("paquete-cd: %s %s%s", paq[k].nombre, paq[k].version, instalado(paq[k].nombre, v, sizeof v) ? ", instalado" : "");
			}
		} else {
			r = instala_cd(nombre) ? 1 : 0;
			if (!r)
				ui_texto("El paquete %s, instalado (del CD): al reiniciar, sus programas están en la unidad y sus servicios arrancan.", nombre);
		}
		if (!con_si)
			ui_espera("Pulse Intro para salir.");
		ui_fin();
		return r;
	}
	if (!strcmp(orden, "local")) {
		/* [Hispa-Servidor] el sistema de un .H64 que ya está aquí (subido
		 * por SSH; para equipos sin Internet). Con la clave: su catálogo
		 * firmado AL LADO (CATALOGO.TXT y CATALOGO.FIR, el mismo formato
		 * que en la red, leídos del disco) y lo mismo que con el de la red
		 * (las dos firmas, «caduca=», la serie que no baja), que hable de
		 * ESTE archivo (nombre, tamaño, SHA-256) y una versión no menor que
		 * la de ahora. Sin firma, solo en una imagen de ensayo */
		char ruta[400] = "", dir[400], ahora[32] = "?", h[65], copia[600] = "";
		uint64_t tam_copia = 0;
		const char *p = strstr(args, "local");
		const char *nom;
		struct stat st;
		int sin_firma = ENSAYO_SIN_CLAVE;

		if (p)
			sscanf(p + 5, " %399s", ruta);
		if (ruta[0] != '/' || lstat(ruta, &st) || !S_ISREG(st.st_mode)) {
			if (sin_firma)
				ui_aviso("Uso: ADMIN ACTUALIZAR local /RUTA/SISTEMA.H64 (la ruta entera de un archivo de verdad, no un enlace). Esta imagen es de ENSAYO (sin la clave de la familia): lo escribe SIN firma; una de producción quiere al lado su CATALOGO.TXT y CATALOGO.FIR firmados.");
			else
				ui_aviso("Uso: ADMIN ACTUALIZAR local /RUTA/SISTEMA.H64 (la ruta entera de un archivo de verdad, no un enlace), con su catálogo firmado al lado: CATALOGO.TXT y CATALOGO.FIR en la misma carpeta.");
			r = 1;
			goto fin_local;
		}
		snprintf(dir, sizeof dir, "%s", ruta);
		*strrchr(dir, '/') = 0;
		if (!dir[0])
			snprintf(dir, sizeof dir, "/");
		nom = strrchr(ruta, '/') + 1;
		{
			size_t k;
			uint8_t *v;

			snprintf(t, sizeof t, SIS "/boot/%s/VERSION", ranura);
			v = lee_todo(t, &k);
			if (v) {
				snprintf(ahora, sizeof ahora, "%s", (char *)v);
				ahora[strcspn(ahora, "\r\n")] = 0;
				free(v);
			}
		}
		/* [L-1] desde aquí, la copia de /sistema/descargas: lo que se
		 * comprueba es lo que se escribe */
		if (copia_local(ruta, nom, copia, sizeof copia, &tam_copia)) {
			ui_dice("MAL: local: no se ha podido copiar %s a /sistema/descargas", nom);
			r = 1;
			goto fin_local;
		}
		if (sin_firma) {
			ui_aviso("Se escribe en la copia %s el sistema de %s, SIN catálogo firmado (imagen de ENSAYO, sin la clave de la familia): úselo solo con un archivo que sepa de dónde viene. La copia %s (la de ahora) no se toca; si la nueva no arranca bien, el equipo vuelve solo a ella.", otra, ruta, ranura);
			ui_dice("local: %s (%llu octetos), sin catálogo (ensayo), a la copia %s", ruta, (unsigned long long)tam_copia, otra);
		} else {
			size_t n, nf;
			uint8_t *cat = lee_de_disco(dir, "CATALOGO.TXT", &n), *fir;

			if (!cat) {
				ui_aviso("No está %s/CATALOGO.TXT: «local» quiere el catálogo firmado al lado del sistema. No se escribe nada.", dir);
				ui_dice("MAL: local sin catálogo (%s/CATALOGO.TXT)", dir);
				r = 1;
				goto fin_local;
			}
			fir = lee_de_disco(dir, "CATALOGO.FIR", &nf);
			if (!fir) {
				ui_aviso("El catálogo no trae su firma (%s/CATALOGO.FIR): no se usa. No se escribe nada.", dir);
				ui_dice("MAL: local sin la firma del catálogo");
				free(cat);
				r = 1;
				goto fin_local;
			}
			if (comprueba_catalogo(cat, n, fir, nf)) {
				ui_dice("MAL: local: el catálogo de %s no vale", dir);
				r = 1;
				goto fin_local;
			}
			if (!sis_ver[0] || strcmp(sis_arch, nom)) {
				ui_aviso("El catálogo no trae este sistema (dice «%s»; el archivo es «%s»): no se usa.", sis_ver[0] ? sis_arch : "ninguno", nom);
				ui_dice("MAL: local: el catálogo no es de %s", nom);
				r = 1;
				goto fin_local;
			}
			if (tam_copia != sis_tam || tam_de(copia) != sis_tam || sha256_archivo(copia, h) || strcmp(h, sis_sha)) {
				ui_aviso("%s no es el del catálogo firmado (su tamaño o su SHA-256): no se usa.", ruta);
				ui_dice("MAL: local: %s no es el del catálogo (tamaño o SHA-256)", nom);
				r = 1;
				goto fin_local;
			}
			if (compara_versiones(sis_ver, ahora) < 0) {
				ui_aviso("El sistema de %s (%s) es más viejo que el de ahora (%s): no se vuelve atrás.", ruta, sis_ver, ahora);
				ui_dice("MAL: local: la versión baja (%s < %s)", sis_ver, ahora);
				r = 1;
				goto fin_local;
			}
			ui_texto("El sistema de %s: Hispa-64 %s (ahora, %s), del catálogo firmado de esa carpeta. Se escribe en la copia %s; la %s (la de ahora) no se toca.", ruta, sis_ver, ahora, otra, ranura);
			ui_dice("local: %s (%llu octetos, SHA-256 del catálogo firmado, comprobada en la copia de /sistema/descargas), Hispa-64 %s, a la copia %s", ruta, (unsigned long long)tam_copia, sis_ver, otra);
		}
		aviso_mtls();
		if (!con_si) {
			const char *op[] = { "Escribirlo en la otra copia", "Ahora no" };

			if (ui_elige("¿Se escribe?", op, 2) != 0) {
				unlink(copia);
				ui_fin();
				return 0;
			}
		}
		r = escribe_copia(copia, sin_firma ? NULL : sis_ver) == 1 ? 0 : 1;
		if (!r)
			ui_texto("Reinicie para estrenarla: «ADMIN SERVICIO reiniciar-equipo».");
fin_local:
		if (copia[0])
			unlink(copia);
		if (!con_si)
			ui_espera("Pulse Intro para salir.");
		ui_fin();
		return r;
	}
	if (!argumento(args, "--desde", base, sizeof base)) {
		size_t n;
		uint8_t *u = lee_todo(SIS "/ACTUALIZA.URL", &n);

		if (u) {
			snprintf(base, sizeof base, "%s", (char *)u);
			base[strcspn(base, "\r\n ")] = 0;
			free(u);
		} else {
			snprintf(base, sizeof base, "%s", URL_FAMILIA);
		}
	}
	if (base[0] && base[strlen(base) - 1] != '/')
		strncat(base, "/", sizeof base - strlen(base) - 1);
	curl_global_init(CURL_GLOBAL_DEFAULT);
	if (lee_catalogo()) {
		if (!con_si)
			ui_espera("Pulse Intro para salir.");
		ui_fin();
		return 1;
	}
	if (!strcmp(orden, "lista")) {
		ui_texto("El sistema: %s.", sis_ver[0] ? sis_ver : "(el catálogo no trae)");
		for (k = 0; k < n_paq; k++) {
			char v[24];

			ui_texto("%s %s: %s%s", paq[k].nombre, paq[k].version, paq[k].desc, instalado(paq[k].nombre, v, sizeof v) ? " (instalado)" : "");
			ui_dice("paquete: %s %s%s%s", paq[k].nombre, paq[k].version, instalado(paq[k].nombre, v, sizeof v) ? ", instalado: " : "", v);
		}
		ui_fin();
		return 0;
	}
	if (!strcmp(orden, "instala") || !strcmp(orden, "quita")) {
		const paquete *x = busca_paq(nombre);
		char v[24];

		if (!strcmp(orden, "quita")) {
			snprintf(t, sizeof t, SIS "/paquetes/%s", nombre);
			if (instalado(nombre, v, sizeof v))
				servicios_de_paquete(t, 0);	/* [fase 3] (sus .servicio, fuera) */
			if (!instalado(nombre, v, sizeof v) || borra_arbol(t)) {
				ui_aviso("El paquete «%s» no está instalado.", nombre);
				r = 1;
			} else {
				haz_modulos_paquetes();
				sync();
				ui_texto("El paquete %s, quitado (al reiniciar ya no está).", nombre);
				ui_dice("el paquete %s, quitado", nombre);
			}
		} else if (!x) {
			ui_aviso("El catálogo no tiene el paquete «%s».", nombre);
			r = 1;
		} else {
			r = instala_paquete(x) ? 1 : 0;
			if (!r)
				ui_texto("El paquete %s %s, instalado: al reiniciar, sus programas están en la unidad.", x->nombre, x->version);
		}
		if (!con_si)
			ui_espera("Pulse Intro para salir.");
		ui_fin();
		return r;
	}
	/* todo: el sistema y los paquetes instalados */
	k = actualiza_sistema();
	if (k < 0)
		r = 1;
	{
		int i;

		for (i = 0; i < n_paq; i++) {
			char v[24];

			if (instalado(paq[i].nombre, v, sizeof v) && compara_versiones(paq[i].version, v) > 0) {
				ui_texto("El paquete %s: %s (ahora, %s).", paq[i].nombre, paq[i].version, v);
				if (instala_paquete(&paq[i]))
					r = 1;
			}
		}
	}
	ui_progreso(100, "hecho");
	ui_dice("hecho (código %d)", r);
	if (!con_si)
		ui_espera("Pulse Intro para acabar.");
	ui_fin();
	curl_global_cleanup();
	return r;
}
