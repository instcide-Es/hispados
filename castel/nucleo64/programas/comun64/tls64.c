/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/comun64/tls64.c - Hispa-64: TCP con plazo y TLS 1.2
 * con BearSSL para los programas de hoy (tls64.h). El perfil, el de
 * DESCARGA e IMPRIMIR (ECDHE con ChaCha20-Poly1305 o AES-GCM); la
 * comprobación, x509_minimal con las anclas de w32/tls/anclas.h y las de
 * más, envuelta para quedarse con el primer certificado (su huella, para
 * «Confiar en este certificado»). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/random.h>
#include "bearssl.h"
#include "anclas.h"
#include "tls64.h"

/* (de BearSSL, sin declarar en sus cabeceras: lo usa IMPRIMIR igual) */
void br_ssl_engine_fail(br_ssl_engine_context *cc, int err);

/* ---- el azar ---- */
int tls64_azar(void *d, size_t n)
{
	int fd;
	ssize_t r;

	if (getrandom(d, n, 0) == (ssize_t)n)
		return 0;
	fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return -1;
	r = read(fd, d, n);
	close(fd);
	return r == (ssize_t)n ? 0 : -1;
}

/* BearSSL lo pide si no se le da azar a mano (se le da siempre) */
br_prng_seeder br_prng_seeder_system(const char **nombre)
{
	if (nombre)
		*nombre = "ninguno";
	return 0;
}

/* ---- TCP ---- */
static int espera_fd(int fd, short ev, int ms)
{
	struct pollfd p = { fd, ev, 0 };
	int r;

	do
		r = poll(&p, 1, ms);
	while (r < 0 && errno == EINTR);
	return r;
}

int red64_tcp(const char *servidor, unsigned puerto, int plazo_ms, char *error, int cabe)
{
	struct addrinfo h, *r, *p;
	char pu[16];
	int fd = -1, e;

	memset(&h, 0, sizeof h);
	h.ai_family = AF_UNSPEC;
	h.ai_socktype = SOCK_STREAM;
	snprintf(pu, sizeof pu, "%u", puerto);
	e = getaddrinfo(servidor, pu, &h, &r);
	if (e) {
		snprintf(error, (size_t)cabe, "No se encuentra el servidor «%s».", servidor);
		return TLS64_E_NOMBRE;
	}
	for (p = r; p; p = p->ai_next) {
		fd = socket(p->ai_family, p->ai_socktype | SOCK_NONBLOCK | SOCK_CLOEXEC, p->ai_protocol);
		if (fd < 0)
			continue;
		if (connect(fd, p->ai_addr, p->ai_addrlen) == 0)
			break;
		if (errno == EINPROGRESS) {
			int er = 0;
			socklen_t l = sizeof er;

			if (espera_fd(fd, POLLOUT, plazo_ms) == 1 && !getsockopt(fd, SOL_SOCKET, SO_ERROR, &er, &l) && !er)
				break;
		}
		close(fd);
		fd = -1;
	}
	freeaddrinfo(r);
	if (fd < 0) {
		snprintf(error, (size_t)cabe, "El servidor «%s» no contesta (puerto %u).", servidor, puerto);
		return TLS64_E_CONEXION;
	}
	fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) & ~O_NONBLOCK);
	{
		int uno = 1;

		setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &uno, sizeof uno);
	}
	return fd;
}

/* ---- las autoridades ---- */
static br_x509_trust_anchor *anclas;
static size_t n_anclas;
static int anclas_hechas;

struct trozos {
	unsigned char *p;
	size_t n;
};

static void junta(void *c, const void *b, size_t n)
{
	struct trozos *t = c;
	unsigned char *q = realloc(t->p, t->n + n);

	if (!q)
		return;
	t->p = q;
	memcpy(t->p + t->n, b, n);
	t->n += n;
}

static void *dup_mem(const void *p, size_t n)
{
	void *q = malloc(n ? n : 1);

	if (q)
		memcpy(q, p, n);
	return q;
}

static int ancla_der(const unsigned char *der, size_t n)
{
	br_x509_decoder_context dc;
	struct trozos dn = { 0, 0 };
	br_x509_pkey *pk;
	br_x509_trust_anchor *ta, *nv;

	br_x509_decoder_init(&dc, junta, &dn);
	br_x509_decoder_push(&dc, der, n);
	pk = br_x509_decoder_get_pkey(&dc);
	if (!pk) {
		free(dn.p);
		return -1;
	}
	nv = realloc(anclas, (n_anclas + 1) * sizeof *anclas);
	if (!nv) {
		free(dn.p);
		return -1;
	}
	anclas = nv;
	ta = &anclas[n_anclas++];
	memset(ta, 0, sizeof *ta);
	ta->dn.data = dn.p;
	ta->dn.len = dn.n;
	ta->flags = br_x509_decoder_isCA(&dc) ? BR_X509_TA_CA : 0;
	ta->pkey.key_type = pk->key_type;
	if (pk->key_type == BR_KEYTYPE_RSA) {
		ta->pkey.key.rsa.n = dup_mem(pk->key.rsa.n, pk->key.rsa.nlen);
		ta->pkey.key.rsa.nlen = pk->key.rsa.nlen;
		ta->pkey.key.rsa.e = dup_mem(pk->key.rsa.e, pk->key.rsa.elen);
		ta->pkey.key.rsa.elen = pk->key.rsa.elen;
	} else {
		ta->pkey.key.ec.curve = pk->key.ec.curve;
		ta->pkey.key.ec.q = dup_mem(pk->key.ec.q, pk->key.ec.qlen);
		ta->pkey.key.ec.qlen = pk->key.ec.qlen;
	}
	return 0;
}

/* los certificados de un PEM (o un DER suelto): cuántos */
static int lee_pem(const unsigned char *b, size_t n)
{
	int k = 0;

	if (n >= 10 && memmem(b, n, "-----BEGIN", 10)) {
		const char *p = (const char *)b, *fin = (const char *)b + n;

		for (;;) {
			const char *ini = memmem(p, (size_t)(fin - p), "-----BEGIN ", 11), *cab, *pie;

			if (!ini)
				break;
			cab = memmem(ini + 11, (size_t)(fin - ini - 11), "-----", 5);
			if (!cab)
				break;
			pie = memmem(cab + 5, (size_t)(fin - cab - 5), "-----END", 8);
			if (!pie)
				break;
			if ((cab - ini == 22 && !memcmp(ini + 11, "CERTIFICATE", 11)) ||
			    (cab - ini == 27 && !memcmp(ini + 11, "X509 CERTIFICATE", 16))) {
				unsigned char *der = malloc((size_t)(pie - cab));
				size_t m = 0;
				unsigned v = 0;
				int bits = 0;
				const char *q;

				if (!der)
					return k;
				for (q = cab + 5; q < pie; q++) {
					int d;
					char c = *q;

					if (c >= 'A' && c <= 'Z')
						d = c - 'A';
					else if (c >= 'a' && c <= 'z')
						d = c - 'a' + 26;
					else if (c >= '0' && c <= '9')
						d = c - '0' + 52;
					else if (c == '+')
						d = 62;
					else if (c == '/')
						d = 63;
					else
						continue;
					v = (v << 6) | (unsigned)d;
					bits += 6;
					if (bits >= 8) {
						bits -= 8;
						der[m++] = (unsigned char)((v >> bits) & 0xff);
					}
				}
				if (!ancla_der(der, m))
					k++;
				free(der);
			}
			p = pie + 8;
		}
	} else if (n && !ancla_der(b, n))
		k++;
	return k;
}

static unsigned char *lee_todo(const char *ruta, size_t *n)
{
	FILE *f = fopen(ruta, "rb");
	unsigned char *b = NULL, *q;
	size_t k;

	*n = 0;
	if (!f)
		return NULL;
	for (;;) {
		q = realloc(b, *n + 65536);
		if (!q)
			break;
		b = q;
		k = fread(b + *n, 1, 65536, f);
		if (!k)
			break;
		*n += k;
	}
	fclose(f);
	return b;
}

/* el archivo de las autoridades del usuario, para añadir: sin seguir enlaces
 * y solo si es suyo (en /tmp, sin casa, otro podría haberlo puesto antes) */
static FILE *abre_propias(const char *ruta)
{
	int fd = open(ruta, O_WRONLY | O_CREAT | O_APPEND | O_NOFOLLOW | O_CLOEXEC, 0600);
	struct stat st;

	if (fd < 0)
		return NULL;
	if (fstat(fd, &st) || st.st_uid != getuid() || !S_ISREG(st.st_mode) || (st.st_mode & 022)) {
		close(fd);
		return NULL;
	}
	return fdopen(fd, "a");
}

/* ¿se puede leer como del usuario? (suyo, no un enlace, sin escritura de otros) */
static int es_propio(const char *ruta)
{
	struct stat st;

	return !lstat(ruta, &st) && S_ISREG(st.st_mode) && st.st_uid == getuid() && !(st.st_mode & 022);
}

int tls64_autoridades(const char *ruta)
{
	size_t n;
	unsigned char *b = lee_todo(ruta, &n);
	int k;

	if (!b)
		return 0;
	k = lee_pem(b, n);
	free(b);
	return k;
}

/* las del usuario: $HOME/.config/autoridades.pem (sin una casa de
 * escribir, /tmp/autoridades-UID.pem, como la carpeta de la oficina) */
static const char *propias(char *d, size_t cabe)
{
	const char *h = getenv("HOME");

	if (h && h[0] && strcmp(h, "/") && access(h, W_OK) == 0) {
		char c[600];

		snprintf(c, sizeof c, "%s/.config", h);
		mkdir(c, 0700);
		snprintf(d, cabe, "%s/.config/autoridades.pem", h);
	} else
		snprintf(d, cabe, "/tmp/autoridades-%u.pem", (unsigned)getuid());
	return d;
}

static void anclas_inicia(void)
{
	char r[600];
	const char *e;

	if (anclas_hechas)
		return;
	anclas_hechas = 1;
	anclas = malloc(sizeof TAs);
	if (anclas) {
		memcpy(anclas, TAs, sizeof TAs);
		n_anclas = TAs_NUM;
	}
	if (propias(r, sizeof r) && es_propio(r))
		tls64_autoridades(r);
	e = getenv("HISPA_CA");
	if (e && e[0])
		tls64_autoridades(e);
}

/* ---- la comprobación: x509_minimal, quedándose con el primero ---- */
#define MAX_HOJA 16384
typedef struct {
	const br_x509_class *vtable;
	br_x509_minimal_context xm;
	int n;
	unsigned char hoja[MAX_HOJA];
	size_t nh;
	int hoja_cortada;
} mira_x509;

static void mx_start_chain(const br_x509_class **c, const char *nombre)
{
	mira_x509 *m = (void *)c;

	m->n = 0;
	m->nh = 0;
	m->hoja_cortada = 0;
	m->xm.vtable->start_chain(&m->xm.vtable, nombre);
}

static void mx_start_cert(const br_x509_class **c, uint32_t n)
{
	mira_x509 *m = (void *)c;

	m->xm.vtable->start_cert(&m->xm.vtable, n);
}

static void mx_append(const br_x509_class **c, const unsigned char *b, size_t n)
{
	mira_x509 *m = (void *)c;

	if (m->n == 0) {
		if (m->nh + n <= MAX_HOJA) {
			memcpy(m->hoja + m->nh, b, n);
			m->nh += n;
		} else
			m->hoja_cortada = 1;
	}
	m->xm.vtable->append(&m->xm.vtable, b, n);
}

static void mx_end_cert(const br_x509_class **c)
{
	mira_x509 *m = (void *)c;

	m->n++;
	m->xm.vtable->end_cert(&m->xm.vtable);
}

/* el último rechazado por desconocido (para confiar en él) */
static unsigned char *rech;
static size_t n_rech;

static unsigned mx_end_chain(const br_x509_class **c)
{
	mira_x509 *m = (void *)c;
	unsigned r = m->xm.vtable->end_chain(&m->xm.vtable);

	if (r == BR_ERR_X509_NOT_TRUSTED && m->nh && !m->hoja_cortada) {
		free(rech);
		rech = dup_mem(m->hoja, m->nh);
		n_rech = rech ? m->nh : 0;
	}
	return r;
}

static const br_x509_pkey *mx_get_pkey(const br_x509_class *const *c, unsigned *usos)
{
	const mira_x509 *m = (const void *)c;

	return m->xm.vtable->get_pkey(&m->xm.vtable, usos);
}

static const br_x509_class mx_vtable = {
	sizeof(mira_x509), mx_start_chain, mx_start_cert, mx_append, mx_end_cert, mx_end_chain, mx_get_pkey
};

/* ---- la conexión ---- */
struct tls64 {
	int fd, cerrado;
	br_ssl_client_context cc;
	mira_x509 mx;
	unsigned char iobuf[BR_SSL_BUFSIZE_BIDI];
	char cifrado[96];
};

/* hace andar el motor hasta poder lo que se quiere (BR_SSL_SENDAPP o
 * BR_SSL_RECVAPP): 0 si se puede, TLS64_ESPERA si no ha llegado nada en
 * «espera» (solo al recibir), <0 si se ha cerrado o cortado */
static int bomba(tls64 *t, unsigned quiero, int espera, int plazo)
{
	br_ssl_engine_context *e = &t->cc.eng;
	int primera = 1;

	for (;;) {
		unsigned st = br_ssl_engine_current_state(e);
		unsigned char *b;
		size_t n;
		ssize_t k;

		if (st & BR_SSL_CLOSED)
			return br_ssl_engine_last_error(e) == BR_ERR_OK ? TLS64_E_CORTADA : TLS64_E_TLS;
		if (st & BR_SSL_SENDREC) {
			b = br_ssl_engine_sendrec_buf(e, &n);
			if (espera_fd(t->fd, POLLOUT, plazo) != 1)
				return TLS64_E_CORTADA;
			k = write(t->fd, b, n);
			if (k <= 0) {
				if (k < 0 && (errno == EINTR || errno == EAGAIN))
					continue;
				br_ssl_engine_fail(e, BR_ERR_IO);
				return TLS64_E_CORTADA;
			}
			br_ssl_engine_sendrec_ack(e, (size_t)k);
			continue;
		}
		if (st & quiero)
			return 0;
		if (st & BR_SSL_RECVREC) {
			int r = espera_fd(t->fd, POLLIN, primera ? espera : plazo);

			if (r == 0)
				return primera && espera < plazo ? TLS64_ESPERA : TLS64_E_CORTADA;
			if (r < 0)
				return TLS64_E_CORTADA;
			primera = 0;
			b = br_ssl_engine_recvrec_buf(e, &n);
			k = read(t->fd, b, n);
			if (k == 0) {
				t->cerrado = 1;
				br_ssl_engine_fail(e, BR_ERR_IO);
				return TLS64_E_CORTADA;
			}
			if (k < 0) {
				if (errno == EINTR || errno == EAGAIN)
					continue;
				br_ssl_engine_fail(e, BR_ERR_IO);
				return TLS64_E_CORTADA;
			}
			br_ssl_engine_recvrec_ack(e, (size_t)k);
			continue;
		}
		/* ni mandar ni recibir: que salga lo que haya */
		br_ssl_engine_flush(e, 0);
		if (!(br_ssl_engine_current_state(e) & (BR_SSL_SENDREC | BR_SSL_RECVREC | quiero)))
			return TLS64_E_TLS;
	}
}

static const char *texto_x509(int e)
{
	switch (e) {
	case BR_ERR_X509_NOT_TRUSTED: return "es de una autoridad que no se conoce";
	case BR_ERR_X509_BAD_SERVER_NAME: return "es de otro nombre (no del servidor al que se llama)";
	case BR_ERR_X509_EXPIRED: return "está caducado o aún no vale (¿va bien la hora del equipo?)";
	case BR_ERR_X509_TIME_UNKNOWN: return "no se sabe la hora";
	case BR_ERR_X509_BAD_SIGNATURE: return "tiene la firma mal";
	case BR_ERR_X509_NOT_CA: return "lo firma uno que no es autoridad";
	case BR_ERR_X509_FORBIDDEN_KEY_USAGE: return "no vale para un servidor";
	case BR_ERR_X509_WEAK_PUBLIC_KEY: return "tiene una clave demasiado corta";
	case BR_ERR_X509_EMPTY_CHAIN: return "no ha llegado";
	default: return "no se entiende";
	}
}

tls64 *tls64_abre(int fd, const char *nombre, int plazo_ms, int *codigo, char *error, int cabe)
{
	static const uint16_t suites[] = {
		BR_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256, BR_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256,
		BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256, BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
		BR_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384, BR_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384
	};
	tls64 *t = calloc(1, sizeof *t);
	br_ssl_engine_context *e;
	unsigned char az[32];
	time_t ahora = time(NULL);
	int r;

	*codigo = TLS64_E_TLS;
	if (!t) {
		snprintf(error, (size_t)cabe, "No hay memoria para la conexión segura.");
		return NULL;
	}
	anclas_inicia();
	free(rech);		/* (el rechazado es solo el de esta conexión) */
	rech = NULL;
	n_rech = 0;
	t->fd = fd;
	e = &t->cc.eng;
	br_ssl_client_zero(&t->cc);
	br_ssl_engine_set_versions(e, BR_TLS12, BR_TLS12);
	br_ssl_engine_set_suites(e, suites, sizeof suites / sizeof suites[0]);
	br_ssl_engine_set_default_rsavrfy(e);
	br_ssl_engine_set_default_ecdsa(e);
	br_ssl_engine_set_ec(e, &br_ec_all_m31);
	br_ssl_engine_set_hash(e, br_sha256_ID, &br_sha256_vtable);
	br_ssl_engine_set_hash(e, br_sha384_ID, &br_sha384_vtable);
	br_ssl_engine_set_prf_sha256(e, &br_tls12_sha256_prf);
	br_ssl_engine_set_prf_sha384(e, &br_tls12_sha384_prf);
	br_ssl_engine_set_chacha20(e, &br_chacha20_ct_run);
	br_ssl_engine_set_poly1305(e, &br_poly1305_ctmul32_run);
	br_ssl_engine_set_chapol(e, &br_sslrec_in_chapol_vtable, &br_sslrec_out_chapol_vtable);
	br_ssl_engine_set_aes_ctr(e, &br_aes_big_ctr_vtable);
	br_ssl_engine_set_ghash(e, &br_ghash_ctmul32);
	br_ssl_engine_set_gcm(e, &br_sslrec_in_gcm_vtable, &br_sslrec_out_gcm_vtable);
	br_x509_minimal_init(&t->mx.xm, &br_sha256_vtable, anclas, n_anclas);
	br_x509_minimal_set_rsa(&t->mx.xm, &br_rsa_i31_pkcs1_vrfy);
	br_x509_minimal_set_ecdsa(&t->mx.xm, &br_ec_all_m31, &br_ecdsa_i31_vrfy_asn1);
	br_x509_minimal_set_hash(&t->mx.xm, br_sha256_ID, &br_sha256_vtable);
	br_x509_minimal_set_hash(&t->mx.xm, br_sha384_ID, &br_sha384_vtable);
	br_x509_minimal_set_hash(&t->mx.xm, br_sha512_ID, &br_sha512_vtable);
	br_x509_minimal_set_time(&t->mx.xm, (uint32_t)(ahora / 86400 + 719528), (uint32_t)(ahora % 86400));
	t->mx.vtable = &mx_vtable;
	br_ssl_engine_set_x509(e, &t->mx.vtable);
	br_ssl_engine_set_buffer(e, t->iobuf, sizeof t->iobuf, 1);
	if (tls64_azar(az, sizeof az)) {
		snprintf(error, (size_t)cabe, "No hay azar para la conexión segura.");
		free(t);
		return NULL;
	}
	br_ssl_engine_inject_entropy(e, az, sizeof az);
	if (!br_ssl_client_reset(&t->cc, nombre, 0)) {
		snprintf(error, (size_t)cabe, "La conexión segura no arranca (BearSSL %d).", br_ssl_engine_last_error(e));
		free(t);
		return NULL;
	}
	r = bomba(t, BR_SSL_SENDAPP, plazo_ms, plazo_ms);
	if (r < 0) {
		int le = br_ssl_engine_last_error(e);

		if (le >= BR_ERR_X509_OK && le < 64) {
			*codigo = le == BR_ERR_X509_NOT_TRUSTED ? TLS64_E_DESCONOCIDO : TLS64_E_CERTIFICADO;
			snprintf(error, (size_t)cabe, "El certificado de «%s» %s.", nombre, texto_x509(le));
		} else if (le & BR_ERR_RECV_FATAL_ALERT)
			snprintf(error, (size_t)cabe, "«%s» ha cortado la conexión segura (alerta %d).", nombre, le & 255);
		else if (le == BR_ERR_UNSUPPORTED_VERSION || le == BR_ERR_BAD_VERSION || le == BR_ERR_UNKNOWN_TYPE)
			snprintf(error, (size_t)cabe, "«%s» no habla TLS 1.2 en ese puerto (¿es sin cifrar?).", nombre);
		else
			snprintf(error, (size_t)cabe, "La conexión segura con «%s» no se ha podido hacer (BearSSL %d).", nombre, le);
		free(t);
		return NULL;
	}
	{
		unsigned s = t->cc.eng.session.cipher_suite;
		const char *c = (s == BR_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256 || s == BR_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256) ?
				"ChaCha20-Poly1305" : (s == BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256 || s == BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256) ?
				"AES-128-GCM" : "AES-256-GCM";
		snprintf(t->cifrado, sizeof t->cifrado, "TLS 1.2, ECDHE, %s", c);
	}
	*codigo = 0;
	return t;
}

int tls64_envia(tls64 *t, const void *d, size_t n)
{
	br_ssl_engine_context *e = &t->cc.eng;
	const unsigned char *p = d;

	while (n) {
		unsigned char *b;
		size_t k;
		int r = bomba(t, BR_SSL_SENDAPP, 30000, 30000);

		if (r < 0)
			return r;
		b = br_ssl_engine_sendapp_buf(e, &k);
		if (k > n)
			k = n;
		memcpy(b, p, k);
		br_ssl_engine_sendapp_ack(e, k);
		p += k;
		n -= k;
	}
	br_ssl_engine_flush(e, 0);
	return bomba(t, BR_SSL_SENDAPP | BR_SSL_RECVAPP, 30000, 30000) < 0 ? TLS64_E_CORTADA : 0;
}

int tls64_pendiente(tls64 *t)
{
	return (br_ssl_engine_current_state(&t->cc.eng) & BR_SSL_RECVAPP) != 0;
}

int tls64_recibe(tls64 *t, void *d, size_t cabe, int espera_ms)
{
	br_ssl_engine_context *e = &t->cc.eng;
	unsigned char *b;
	size_t k;
	/* (el plazo de lo que falta de un registro ya empezado, siempre más que la espera) */
	int r = bomba(t, BR_SSL_RECVAPP, espera_ms, espera_ms + 60000);

	if (r == TLS64_ESPERA)
		return r;
	if (r < 0) {
		/* cerrado bien (close_notify) o el otro ha cerrado: 0; un plazo
		 * cumplido a medias o un error, error */
		if (t->cerrado || ((br_ssl_engine_current_state(e) & BR_SSL_CLOSED) && br_ssl_engine_last_error(e) == BR_ERR_OK))
			return 0;
		return r < 0 ? r : TLS64_E_CORTADA;
	}
	b = br_ssl_engine_recvapp_buf(e, &k);
	if (k > cabe)
		k = cabe;
	memcpy(d, b, k);
	br_ssl_engine_recvapp_ack(e, k);
	return (int)k;
}

void tls64_cierra(tls64 *t)
{
	if (!t)
		return;
	if (!(br_ssl_engine_current_state(&t->cc.eng) & BR_SSL_CLOSED)) {
		br_ssl_engine_close(&t->cc.eng);
		bomba(t, BR_SSL_CLOSED, 500, 500);
	}
	close(t->fd);
	memset(t, 0, sizeof *t);
	free(t);
}

const char *tls64_cifrado(const tls64 *t)
{
	return t->cifrado;
}

/* ---- confiar en un certificado ---- */
int tls64_rechazado(char *huella, int cabe_h, char *sujeto, int cabe_s)
{
	br_sha256_context h;
	unsigned char s[32];
	int i, k = 0;

	if (!rech)
		return 0;
	br_sha256_init(&h);
	br_sha256_update(&h, rech, n_rech);
	br_sha256_out(&h, s);
	for (i = 0; i < 32 && k + 3 < cabe_h; i++)
		k += snprintf(huella + k, (size_t)(cabe_h - k), i ? ":%02X" : "%02X", s[i]);
	if (sujeto && cabe_s > 0) {
		/* el CN del sujeto: lo de detrás del OID 2.5.4.3 (55 04 03), el último */
		size_t j;
		const unsigned char *cn = NULL;
		size_t ln = 0;

		sujeto[0] = 0;
		for (j = 0; j + 6 < n_rech; j++)
			if (rech[j] == 0x55 && rech[j + 1] == 0x04 && rech[j + 2] == 0x03 && rech[j + 4] < 128) {
				cn = rech + j + 5;
				ln = rech[j + 4];
				if (cn + ln > rech + n_rech)
					cn = NULL;
			}
		if (cn)
			snprintf(sujeto, (size_t)cabe_s, "%.*s", (int)ln, (const char *)cn);
	}
	return 1;
}

int tls64_importa(const char *ruta)
{
	size_t n;
	unsigned char *b = lee_todo(ruta, &n);
	char r[600];
	FILE *f;
	int k;

	if (!b)
		return -1;
	k = lee_pem(b, n);
	if (k <= 0 || !memmem(b, n, "-----BEGIN", 10)) {
		free(b);
		return -1;
	}
	f = abre_propias(propias(r, sizeof r));
	if (!f || fwrite(b, 1, n, f) != n) {
		if (f)
			fclose(f);
		free(b);
		return -1;
	}
	if (n && b[n - 1] != '\n')
		fputc('\n', f);
	free(b);
	return fclose(f) ? -1 : k;
}

int tls64_confia(const char *ruta)
{
	static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	char r[600];
	FILE *f;
	size_t i;
	int col = 0;

	if (!rech)
		return -1;
	if (!ruta)
		ruta = propias(r, sizeof r);
	f = abre_propias(ruta);
	if (!f)
		return -1;
	fputs("-----BEGIN CERTIFICATE-----\n", f);
	for (i = 0; i < n_rech; i += 3) {
		unsigned v = (unsigned)rech[i] << 16 | (i + 1 < n_rech ? (unsigned)rech[i + 1] << 8 : 0) | (i + 2 < n_rech ? rech[i + 2] : 0);

		fputc(b64[v >> 18 & 63], f);
		fputc(b64[v >> 12 & 63], f);
		fputc(i + 1 < n_rech ? b64[v >> 6 & 63] : '=', f);
		fputc(i + 2 < n_rech ? b64[v & 63] : '=', f);
		if ((col += 4) == 64) {
			fputc('\n', f);
			col = 0;
		}
	}
	if (col)
		fputc('\n', f);
	fputs("-----END CERTIFICATE-----\n", f);
	if (fclose(f))
		return -1;
	/* y desde ya, en esta vez */
	ancla_der(rech, n_rech);
	return 0;
}
