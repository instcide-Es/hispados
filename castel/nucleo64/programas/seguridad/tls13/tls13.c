/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo64/programas/seguridad/tls13/tls13.c - TLS 1.3 de Hispa-64
 * (RFC 8446), escrito desde la RFC, con el híbrido poscuántico
 * X25519MLKEM768 (draft-ietf-tls-ecdhe-mlkem: la clave del cliente es la de
 * encapsular de ML-KEM-768 (1184) y luego la de X25519 (32); la del
 * servidor, el texto cifrado (1088) y su X25519 (32); el secreto, el de
 * ML-KEM (32) y luego el de X25519 (32)). El servidor atiende también a los
 * clientes de TLS 1.2 (RFC 5246 con ECDHE_ECDSA y AEAD: RFC 5289 y 7905,
 * el secreto maestro extendido de la RFC 7627, la RFC 5746 y la 7507), con
 * el aviso de rebaja de TLS 1.3 (4.1.3, «DOWNGRD\1») en su azar. TLS 1.0 y
 * 1.1, no.
 *
 * Lo que no hace (a propósito): 0-RTT, PSK y reanudar (no da ni usa
 * billetes), certificados de cliente (a un CertificateRequest contesta con
 * un Certificate vacío), y el cliente solo habla TLS 1.3.
 *
 * Mira tls13.h para usarlo y docs/64/SERVIDOR.md («TLS 1.3 poscuántico»).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include "tls13_dentro.h"
#include "mlkem768.h"

#define MAXREG 16384
#define HSMAX (256 * 1024)
#define HYB_C (MLKEM_EK + 32)	/* 1216: la del cliente */
#define HYB_S (MLKEM_CT + 32)	/* 1120: la del servidor */

/* las alertas (RFC 8446, 6) */
enum {
	A_CLOSE = 0, A_UNEXPECTED = 10, A_BAD_MAC = 20, A_OVERFLOW = 22, A_HANDSHAKE = 40,
	A_BAD_CERT = 42, A_CERT_UNKNOWN = 46, A_ILLEGAL = 47, A_UNKNOWN_CA = 48, A_DECODE = 50,
	A_DECRYPT = 51, A_VERSION = 70, A_INSUFFICIENT = 71, A_INTERNAL = 80, A_FALLBACK = 86,
	A_USER_CANCELED = 90, A_NO_RENEG = 100, A_MISSING_EXT = 109, A_UNSUPPORTED_EXT = 110,
	A_NO_ALPN = 120
};
/* los tipos de registro y de mensaje */
enum { R_CCS = 20, R_ALERT = 21, R_HS = 22, R_APP = 23 };
enum {
	M_CH = 1, M_SH = 2, M_NST = 4, M_EE = 8, M_CERT = 11, M_SKE = 12, M_CR = 13, M_SHD = 14,
	M_CV = 15, M_CKE = 16, M_FIN = 20, M_KU = 24, M_HASH = 254
};
/* las extensiones */
enum {
	E_SNI = 0, E_GROUPS = 10, E_POINTS = 11, E_SIGALGS = 13, E_ALPN = 16, E_EMS = 23,
	E_PSK = 41, E_EARLY = 42, E_VERSIONS = 43, E_COOKIE = 44, E_PSKMODES = 45,
	E_SIGCERT = 50, E_KEYSHARE = 51, E_RENEG = 0xFF01
};

static const uint8_t HRR_AZAR[32] = {
	0xCF, 0x21, 0xAD, 0x74, 0xE5, 0x9A, 0x61, 0x11, 0xBE, 0x1D, 0x8C, 0x02, 0x1E, 0x65, 0xB8, 0x91,
	0xC2, 0xA2, 0x11, 0x16, 0x7A, 0xBB, 0x8C, 0x5E, 0x07, 0x9E, 0x09, 0xE2, 0xC8, 0xA8, 0x33, 0x9C
};
static const uint8_t REBAJA[7] = { 'D', 'O', 'W', 'N', 'G', 'R', 'D' };
static const uint16_t GRUPOS_DEF[] = { TLS13_X25519MLKEM768, TLS13_X25519, TLS13_SECP256R1 };
static const uint16_t SUITES_DEF[] = { TLS13_AES_128_GCM_SHA256, TLS13_AES_256_GCM_SHA384, TLS13_CHACHA20_POLY1305_SHA256 };
/* las firmas que acepta el cliente (CertificateVerify y la cadena) */
static const uint16_t FIRMAS[] = { 0x0403, 0x0503, 0x0603, 0x0804, 0x0805, 0x0806, 0x0401, 0x0501, 0x0601 };
#define N_FIRMAS_CV 6		/* las 6 primeras valen para CertificateVerify */

/* ---- una dirección del registro ---- */
struct dir {
	int on;
	int chacha;
	uint8_t key[32];
	size_t kn;
	uint8_t iv[12];
	uint64_t seq;
	union {
		const br_block_ctr_class *vtable;
		br_aes_x86ni_ctr_keys ni;
		br_aes_ct64_ctr_keys ct;
	} aes;
	br_gcm_context gcm;
};

/* ---- una clave de intercambio (la del cliente o la del servidor) ---- */
struct ks {
	uint16_t g;
	uint8_t x[32];			/* X25519 */
	uint8_t p[BR_EC_KBUF_PRIV_MAX_SIZE];	/* P-256 */
	size_t pn;
	uint8_t dk[MLKEM_DK];		/* ML-KEM-768 */
	uint8_t pub[HYB_C];
	size_t pubn;
};

struct tls13 {
	tls13_conf c;
	int fd;
	int version;
	uint16_t suite, grupo;
	int hrr;
	const br_hash_class *h;
	size_t hl;
	br_sha256_context tr256;
	br_sha384_context tr384;
	struct dir rd, wr, rd_pend, wr_pend;
	uint8_t sec_rd[48], sec_wr[48];	/* los de tráfico de ahora (KeyUpdate) */
	/* la entrada */
	uint8_t in[5 + MAXREG + 2048];
	uint8_t pt[MAXREG];
	size_t pos, len;
	uint8_t *hs;
	size_t hn, hcap, hcons;
	int hs_hecho, ccs_ok, vacios;
	int fin_leido, roto;
	int alerta;
	char err[240];
	unsigned long kupd;
	char alpn[32], sni[256];
	/* el saludo */
	struct ks ks[3];
	int nks;
	uint8_t azar_c[32], azar_s[32];
	uint8_t sid[32];
	size_t sidn;
};

/* ======================================================================
 * los errores */
static int mal(tls13 *t, int alerta, const char *f, ...)
{
	va_list a;
	if (!t->err[0]) {
		va_start(a, f);
		vsnprintf(t->err, sizeof t->err, f, a);
		va_end(a);
		t->alerta = alerta;
	}
	t->roto = 1;
	return -1;
}

static const char *nombre_alerta(int d)
{
	switch (d) {
	case 0: return "close_notify";
	case 10: return "unexpected_message";
	case 20: return "bad_record_mac";
	case 22: return "record_overflow";
	case 40: return "handshake_failure";
	case 42: return "bad_certificate";
	case 43: return "unsupported_certificate";
	case 44: return "certificate_revoked";
	case 45: return "certificate_expired";
	case 46: return "certificate_unknown";
	case 47: return "illegal_parameter";
	case 48: return "unknown_ca";
	case 49: return "access_denied";
	case 50: return "decode_error";
	case 51: return "decrypt_error";
	case 70: return "protocol_version";
	case 71: return "insufficient_security";
	case 80: return "internal_error";
	case 86: return "inappropriate_fallback";
	case 90: return "user_canceled";
	case 100: return "no_renegotiation";
	case 109: return "missing_extension";
	case 110: return "unsupported_extension";
	case 112: return "unrecognized_name";
	case 116: return "certificate_required";
	case 120: return "no_application_protocol";
	}
	return "?";
}

const char *tls13_nombre_grupo(uint16_t g)
{
	switch (g) {
	case TLS13_X25519MLKEM768: return "X25519MLKEM768";
	case TLS13_X25519: return "X25519";
	case TLS13_SECP256R1: return "secp256r1";
	}
	return "?";
}

const char *tls13_nombre_suite(uint16_t s)
{
	switch (s) {
	case TLS13_AES_128_GCM_SHA256: return "TLS_AES_128_GCM_SHA256";
	case TLS13_AES_256_GCM_SHA384: return "TLS_AES_256_GCM_SHA384";
	case TLS13_CHACHA20_POLY1305_SHA256: return "TLS_CHACHA20_POLY1305_SHA256";
	case TLS12_ECDHE_ECDSA_AES_128_GCM_SHA256: return "ECDHE-ECDSA-AES128-GCM-SHA256";
	case TLS12_ECDHE_ECDSA_AES_256_GCM_SHA384: return "ECDHE-ECDSA-AES256-GCM-SHA384";
	case TLS12_ECDHE_ECDSA_CHACHA20_POLY1305: return "ECDHE-ECDSA-CHACHA20-POLY1305";
	}
	return "?";
}

/* ======================================================================
 * escribir y leer mensajes: un búfer que crece y un lector con límites */
typedef struct {
	uint8_t *p;
	size_t n, cap;
	int mal;
} buf;

static void b_mem(buf *b, const void *d, size_t n)
{
	if (b->mal)
		return;
	if (b->n + n > b->cap) {
		size_t c = b->cap ? b->cap * 2 : 4096;
		while (c < b->n + n)
			c *= 2;
		uint8_t *q = realloc(b->p, c);
		if (!q) {
			b->mal = 1;
			return;
		}
		b->p = q;
		b->cap = c;
	}
	if (n)
		memcpy(b->p + b->n, d, n);
	b->n += n;
}
static void b_u8(buf *b, unsigned v) { uint8_t x = (uint8_t)v; b_mem(b, &x, 1); }
static void b_u16(buf *b, unsigned v) { uint8_t x[2] = { (uint8_t)(v >> 8), (uint8_t)v }; b_mem(b, x, 2); }
static void b_u24(buf *b, unsigned v) { uint8_t x[3] = { (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v }; b_mem(b, x, 3); }
/* abrir y cerrar una longitud de k octetos */
static size_t b_abre(buf *b, int k) { size_t p = b->n; uint8_t z[3] = { 0, 0, 0 }; b_mem(b, z, (size_t)k); return p; }
static void b_cierra(buf *b, size_t p, int k)
{
	size_t n;
	int i;
	if (b->mal)
		return;
	n = b->n - p - (size_t)k;
	if (k < 3 && n >> (8 * k)) {
		b->mal = 1;
		return;
	}
	for (i = k - 1; i >= 0; i--, n >>= 8)
		b->p[p + (size_t)i] = (uint8_t)n;
}

typedef struct {
	const uint8_t *p;
	size_t n;
	int mal;
} rd;

static unsigned r_u8(rd *r)
{
	if (r->n < 1) { r->mal = 1; return 0; }
	r->n--;
	return *r->p++;
}
static unsigned r_u16(rd *r)
{
	unsigned v;
	if (r->n < 2) { r->mal = 1; r->n = 0; return 0; }
	v = (unsigned)r->p[0] << 8 | r->p[1];
	r->p += 2;
	r->n -= 2;
	return v;
}
static unsigned r_u24(rd *r)
{
	unsigned v;
	if (r->n < 3) { r->mal = 1; r->n = 0; return 0; }
	v = (unsigned)r->p[0] << 16 | (unsigned)r->p[1] << 8 | r->p[2];
	r->p += 3;
	r->n -= 3;
	return v;
}
static const uint8_t *r_mem(rd *r, size_t n)
{
	const uint8_t *p = r->p;
	if (r->n < n) { r->mal = 1; r->n = 0; return 0; }
	r->p += n;
	r->n -= n;
	return p;
}
/* un vector con su longitud de k octetos: el lector de dentro */
static rd r_vec(rd *r, int k)
{
	rd s = { 0, 0, 0 };
	size_t n = k == 1 ? r_u8(r) : k == 2 ? r_u16(r) : r_u24(r);
	s.p = r_mem(r, n);
	if (!s.p) {
		s.mal = 1;
		r->mal = 1;
	} else
		s.n = n;
	return s;
}

/* ======================================================================
 * el resumen de la conversación (los dos a la vez hasta saber la suite) */
static void tr_pon(tls13 *t, const uint8_t *m, size_t n)
{
	br_sha256_update(&t->tr256, m, n);
	br_sha384_update(&t->tr384, m, n);
}
static void tr_resumen(tls13 *t, uint8_t *o)
{
	if (t->h == &br_sha384_vtable)
		br_sha384_out(&t->tr384, o);
	else
		br_sha256_out(&t->tr256, o);
}
/* tras HelloRetryRequest: el ClientHello1 se cambia por message_hash (4.4.1) */
static void tr_hrr(tls13 *t)
{
	uint8_t h[64], m[4];
	tr_resumen(t, h);
	br_sha256_init(&t->tr256);
	br_sha384_init(&t->tr384);
	m[0] = M_HASH;
	m[1] = 0;
	m[2] = 0;
	m[3] = (uint8_t)t->hl;
	tr_pon(t, m, 4);
	tr_pon(t, h, t->hl);
}

static void pon_suite(tls13 *t, uint16_t s)
{
	t->suite = s;
	t->h = (s == TLS13_AES_256_GCM_SHA384 || s == TLS12_ECDHE_ECDSA_AES_256_GCM_SHA384) ? &br_sha384_vtable : &br_sha256_vtable;
	t->hl = t13_hlen(t->h);
}

/* ======================================================================
 * la E/S */
static long io_lee(tls13 *t, void *b, size_t n)
{
	if (t->c.leer)
		return t->c.leer(t->c.io, b, n);
	for (;;) {
		ssize_t k = read(t->fd, b, n);
		if (k < 0 && errno == EINTR)
			continue;
		return k;
	}
}

static int io_escribe(tls13 *t, const uint8_t *b, size_t n)
{
	while (n) {
		long k;
		if (t->c.escribir)
			k = t->c.escribir(t->c.io, b, n);
		else {
			k = write(t->fd, b, n);
			if (k < 0 && errno == EINTR)
				continue;
		}
		if (k <= 0)
			return mal(t, -1, "no se puede escribir en la conexión: %s", k < 0 ? strerror(errno) : "cerrada");
		b += k;
		n -= (size_t)k;
	}
	return 0;
}

static int lee_n(tls13 *t, uint8_t *b, size_t n)
{
	while (n) {
		long k = io_lee(t, b, n);
		if (k <= 0)
			return mal(t, -1, k < 0 ? "no se puede leer de la conexión: %s" : "el otro ha cerrado la conexión (sin close_notify)%s",
				   k < 0 ? strerror(errno) : "");
		b += k;
		n -= (size_t)k;
	}
	return 0;
}

/* ======================================================================
 * el registro: AEAD */
static void pon_clave(struct dir *d, int chacha, const uint8_t *key, size_t kn, const uint8_t *iv, size_t ivn)
{
	memset(d, 0, sizeof *d);
	d->chacha = chacha;
	memcpy(d->key, key, kn);
	d->kn = kn;
	memcpy(d->iv, iv, ivn);
	if (!chacha) {
		const br_block_ctr_class *v = br_aes_x86ni_ctr_get_vtable();
		br_ghash gh = br_ghash_pclmul_get();
		if (!v)
			v = &br_aes_ct64_ctr_vtable;
		if (!gh)
			gh = br_ghash_ctmul64;
		v->init(&d->aes.vtable, key, kn);
		br_gcm_init(&d->gcm, &d->aes.vtable, gh);
	}
	d->on = 1;
}

/* copiar una dirección (el GCM apunta a su AES: se vuelve a enganchar) */
static void dir_copia(struct dir *a, const struct dir *b)
{
	*a = *b;
	if (a->on && !a->chacha) {
		br_ghash gh = br_ghash_pclmul_get();
		br_gcm_init(&a->gcm, &a->aes.vtable, gh ? gh : br_ghash_ctmul64);
	}
}

static br_chacha20_run cha(void)
{
	br_chacha20_run r = br_chacha20_sse2_get();
	return r ? r : br_chacha20_ct_run;
}
static br_poly1305_run poly(void)
{
	br_poly1305_run r = br_poly1305_ctmulq_get();
	return r ? r : br_poly1305_ctmul_run;
}

static void sella(struct dir *d, const uint8_t *nonce, const uint8_t *aad, size_t an, uint8_t *p, size_t n, uint8_t *tag)
{
	if (d->chacha)
		poly()(d->key, nonce, p, n, aad, an, tag, cha(), 1);
	else {
		br_gcm_reset(&d->gcm, nonce, 12);
		br_gcm_aad_inject(&d->gcm, aad, an);
		br_gcm_flip(&d->gcm);
		br_gcm_run(&d->gcm, 1, p, n);
		br_gcm_get_tag(&d->gcm, tag);
	}
}

static int abre_sello(struct dir *d, const uint8_t *nonce, const uint8_t *aad, size_t an, uint8_t *p, size_t n, const uint8_t *tag)
{
	if (d->chacha) {
		uint8_t t2[16];
		poly()(d->key, nonce, p, n, aad, an, t2, cha(), 0);
		return !t13_distintos(t2, tag, 16);
	}
	br_gcm_reset(&d->gcm, nonce, 12);
	br_gcm_aad_inject(&d->gcm, aad, an);
	br_gcm_flip(&d->gcm);
	br_gcm_run(&d->gcm, 0, p, n);
	return br_gcm_check_tag(&d->gcm, tag) == 1;
}

/* el nonce de TLS 1.3 (5.3) y el de ChaCha20 en TLS 1.2 (RFC 7905): iv ^ seq */
static void nonce_xor(const struct dir *d, uint8_t *n)
{
	int i;
	memcpy(n, d->iv, 12);
	for (i = 0; i < 8; i++)
		n[11 - i] ^= (uint8_t)(d->seq >> (8 * i));
}

static void be64(uint8_t *o, uint64_t v)
{
	int i;
	for (i = 7; i >= 0; i--, v >>= 8)
		o[i] = (uint8_t)v;
}

/* manda un registro (hasta MAXREG de datos) */
static int manda_uno(tls13 *t, int tipo, const uint8_t *d, size_t n)
{
	uint8_t o[5 + 8 + MAXREG + 1 + 16];
	uint8_t nonce[12], aad[13];
	struct dir *w = &t->wr;
	size_t m;
	if (!w->on) {
		o[0] = (uint8_t)tipo;
		o[1] = 3;
		o[2] = (tipo == R_HS && !t->hs_hecho && !t->c.servidor && t->version == 0) ? 1 : 3;
		o[3] = (uint8_t)(n >> 8);
		o[4] = (uint8_t)n;
		memcpy(o + 5, d, n);
		return io_escribe(t, o, 5 + n);
	}
	if (w->seq == UINT64_MAX)
		return mal(t, A_INTERNAL, "el número de registro se acaba");
	if (t->version == 0x0304) {
		/* TLSInnerPlaintext: los datos, el tipo y (sin relleno) */
		m = n + 1 + 16;
		o[0] = R_APP;
		o[1] = 3;
		o[2] = 3;
		o[3] = (uint8_t)(m >> 8);
		o[4] = (uint8_t)m;
		memcpy(o + 5, d, n);
		o[5 + n] = (uint8_t)tipo;
		nonce_xor(w, nonce);
		sella(w, nonce, o, 5, o + 5, n + 1, o + 5 + n + 1);
	} else {
		size_t ex = w->chacha ? 0 : 8;
		m = ex + n + 16;
		o[0] = (uint8_t)tipo;
		o[1] = 3;
		o[2] = 3;
		o[3] = (uint8_t)(m >> 8);
		o[4] = (uint8_t)m;
		be64(aad, w->seq);
		aad[8] = (uint8_t)tipo;
		aad[9] = 3;
		aad[10] = 3;
		aad[11] = (uint8_t)(n >> 8);
		aad[12] = (uint8_t)n;
		if (w->chacha)
			nonce_xor(w, nonce);
		else {
			memcpy(nonce, w->iv, 4);
			be64(nonce + 4, w->seq);
			memcpy(o + 5, nonce + 4, 8);	/* el nonce explícito */
		}
		memcpy(o + 5 + ex, d, n);
		sella(w, nonce, aad, 13, o + 5 + ex, n, o + 5 + ex + n);
	}
	w->seq++;
	return io_escribe(t, o, 5 + m);
}

static int manda(tls13 *t, int tipo, const uint8_t *d, size_t n)
{
	do {
		size_t k = n > MAXREG ? MAXREG : n;
		if (manda_uno(t, tipo, d, k) < 0)
			return -1;
		d += k;
		n -= k;
	} while (n);
	return 0;
}

static void manda_alerta(tls13 *t, int desc)
{
	uint8_t a[2] = { (uint8_t)(desc == A_CLOSE || desc == A_NO_RENEG ? 1 : 2), (uint8_t)desc };
	int roto = t->roto;
	char e[sizeof t->err];
	memcpy(e, t->err, sizeof e);
	manda_uno(t, R_ALERT, a, 2);
	memcpy(t->err, e, sizeof e);
	t->roto = roto;
}

/* manda un mensaje del saludo (y lo pone en el resumen) */
static int manda_hs(tls13 *t, buf *b)
{
	if (b->mal) {
		free(b->p);
		return mal(t, A_INTERNAL, "sin memoria (o un mensaje demasiado largo)");
	}
	tr_pon(t, b->p, b->n);
	int r = manda(t, R_HS, b->p, b->n);
	free(b->p);
	memset(b, 0, sizeof *b);
	return r;
}

static int manda_ccs(tls13 *t)
{
	uint8_t o[6] = { R_CCS, 3, 3, 0, 1, 1 };
	return io_escribe(t, o, 6);
}

/* ======================================================================
 * leer un registro y repartirlo: los datos a pt, el saludo a hs, las alertas */
static int alerta_recibida(tls13 *t, const uint8_t *d, size_t n)
{
	if (n != 2)
		return mal(t, A_DECODE, "una alerta mal hecha");
	if (d[1] == A_CLOSE) {
		t->fin_leido = 1;
		if (!t->hs_hecho)
			return mal(t, 0, "el otro ha cerrado (close_notify) en mitad del saludo");
		return 0;
	}
	if (d[1] == A_USER_CANCELED)
		return 0;		/* (lo que sigue es el close_notify) */
	if (t->version == 0x0303 && d[0] == 1 && d[1] != A_CLOSE)
		return 0;		/* TLS 1.2: un aviso, sigue */
	t->roto = 1;
	snprintf(t->err, sizeof t->err, "el otro dice: %s (alerta %u)", nombre_alerta(d[1]), d[1]);
	t->alerta = -1;			/* (no se contesta a una alerta) */
	return -1;
}

static int entra_registro(tls13 *t)
{
	uint8_t *h = t->in, *d = t->in + 5;
	size_t n;
	int tipo;
	if (t->roto)
		return -1;
	if (lee_n(t, h, 5) < 0)
		return -1;
	tipo = h[0];
	n = (size_t)h[3] << 8 | h[4];
	if (h[1] != 3)
		return mal(t, A_DECODE, "lo que llega no es TLS (versión del registro %02x%02x)", h[1], h[2]);
	if (tipo < R_CCS || tipo > R_APP)
		return mal(t, A_UNEXPECTED, "un registro de tipo %d", tipo);
	/* (5.1 y 5.2: en claro, hasta 2^14; cifrado, 2^14 + 256 en TLS 1.3 y
	 * 2^14 + 2048 en TLS 1.2) */
	if (n > MAXREG + 2048 || (t->version == 0x0304 && t->rd.on && n > MAXREG + 256) || (!t->rd.on && n > MAXREG))
		return mal(t, A_OVERFLOW, "un registro de %zu octetos (demasiado)", n);
	if (lee_n(t, d, n) < 0)
		return -1;
	if (tipo == R_CCS && (t->version != 0x0303 || !t->rd.on)) {
		/* (TLS 1.3, D.4: uno de 1 octeto, 0x01, durante el saludo, y se tira;
		 * TLS 1.2: el de verdad, que enciende la lectura) */
		if (n != 1 || d[0] != 1 || t->hs_hecho || t->hn > t->hcons)
			return mal(t, A_UNEXPECTED, "un ChangeCipherSpec donde no toca");
		/* (5: solo después del primer ClientHello; el servidor, sin haber
		 * recibido aún nada del saludo, no) */
		if (t->c.servidor && !t->hn)
			return mal(t, A_UNEXPECTED, "un ChangeCipherSpec antes del ClientHello");
		if (t->version == 0x0303) {
			if (!t->ccs_ok)
				return mal(t, A_UNEXPECTED, "un ChangeCipherSpec donde no toca");
			dir_copia(&t->rd, &t->rd_pend);
			t->ccs_ok = 0;
			return 0;
		}
		if (++t->vacios > 64)
			return mal(t, A_UNEXPECTED, "demasiados ChangeCipherSpec");
		return 0;
	}
	if (t->rd.on) {
		uint8_t nonce[12], aad[13];
		struct dir *r = &t->rd;
		if (t->version == 0x0304) {
			if (tipo != R_APP)
				return mal(t, A_UNEXPECTED, "un registro sin cifrar (tipo %d) con el cifrado ya puesto", tipo);
			if (n < 17)
				return mal(t, A_BAD_MAC, "un registro cifrado demasiado corto");
			nonce_xor(r, nonce);
			if (!abre_sello(r, nonce, h, 5, d, n - 16, d + n - 16))
				return mal(t, A_BAD_MAC, "un registro no pasa la comprobación (bad_record_mac)");
			r->seq++;
			n -= 16;
			/* quitar el relleno de ceros y sacar el tipo de verdad */
			while (n && !d[n - 1])
				n--;
			if (!n)
				return mal(t, A_UNEXPECTED, "un registro cifrado sin tipo (todo relleno)");
			tipo = d[--n];
			if (n > MAXREG)
				return mal(t, A_OVERFLOW, "un registro con %zu octetos de datos", n);
			if (tipo == R_CCS)
				return mal(t, A_UNEXPECTED, "un ChangeCipherSpec cifrado");
			/* (5.2: dentro solo alerta, saludo o datos) */
			if (tipo != R_ALERT && tipo != R_HS && tipo != R_APP)
				return mal(t, A_UNEXPECTED, "un registro cifrado con el tipo de dentro %d", tipo);
		} else {
			size_t ex = r->chacha ? 0 : 8;
			if (n < ex + 16)
				return mal(t, A_BAD_MAC, "un registro cifrado demasiado corto");
			n -= ex + 16;
			if (n > MAXREG)
				return mal(t, A_OVERFLOW, "un registro con %zu octetos de datos", n);
			be64(aad, r->seq);
			aad[8] = (uint8_t)tipo;
			aad[9] = 3;
			aad[10] = 3;
			aad[11] = (uint8_t)(n >> 8);
			aad[12] = (uint8_t)n;
			if (r->chacha)
				nonce_xor(r, nonce);
			else {
				memcpy(nonce, r->iv, 4);
				memcpy(nonce + 4, d, 8);
			}
			if (!abre_sello(r, nonce, aad, 13, d + ex, n, d + ex + n))
				return mal(t, A_BAD_MAC, "un registro no pasa la comprobación (bad_record_mac)");
			r->seq++;
			d += ex;
			if (tipo == R_CCS)
				return mal(t, A_UNEXPECTED, "un ChangeCipherSpec donde no toca");
		}
	} else if (tipo == R_APP)
		return mal(t, A_UNEXPECTED, "datos sin cifrar");
	if (tipo == R_ALERT)
		return alerta_recibida(t, d, n);
	if (!n) {
		if (tipo != R_APP)
			return mal(t, A_UNEXPECTED, "un registro vacío de tipo %d", tipo);
		if (++t->vacios > 64)
			return mal(t, A_UNEXPECTED, "demasiados registros vacíos seguidos");
		return 0;
	}
	t->vacios = 0;
	if (tipo == R_APP) {
		if (!t->hs_hecho)
			return mal(t, A_UNEXPECTED, "datos antes de acabar el saludo");
		if (t->hn > t->hcons)
			return mal(t, A_UNEXPECTED, "datos en mitad de un mensaje del saludo");
		memcpy(t->pt, d, n);
		t->pos = 0;
		t->len = n;
		return 0;
	}
	/* el saludo: al búfer (quitando lo ya usado) */
	if (t->hcons) {
		memmove(t->hs, t->hs + t->hcons, t->hn - t->hcons);
		t->hn -= t->hcons;
		t->hcons = 0;
	}
	if (t->hn + n > t->hcap) {
		size_t c = t->hcap ? t->hcap : 32768;
		while (c < t->hn + n)
			c *= 2;
		if (c > HSMAX + MAXREG + 4)
			return mal(t, A_OVERFLOW, "un mensaje del saludo demasiado largo");
		uint8_t *q = realloc(t->hs, c);
		if (!q)
			return mal(t, A_INTERNAL, "sin memoria");
		t->hs = q;
		t->hcap = c;
	}
	memcpy(t->hs + t->hn, d, n);
	t->hn += n;
	return 0;
}

/* un mensaje entero del saludo ya en el búfer: 1 sí (en m y n, con su cabecera) */
static int hs_hay(tls13 *t, const uint8_t **m, size_t *n)
{
	size_t q = t->hn - t->hcons, l;
	const uint8_t *p = t->hs + t->hcons;
	if (q < 4)
		return 0;
	l = (size_t)p[1] << 16 | (size_t)p[2] << 8 | p[3];
	if (l > HSMAX)
		return mal(t, A_OVERFLOW, "un mensaje del saludo de %zu octetos", l);
	if (q < 4 + l)
		return 0;
	*m = p;
	*n = 4 + l;
	t->hcons += 4 + l;
	return 1;
}

/* el siguiente mensaje del saludo (que tiene que ser de tipo «quiero») */
static int hs_lee(tls13 *t, int quiero, const uint8_t **m, size_t *n)
{
	int r;
	while (!(r = hs_hay(t, m, n)))
		if (entra_registro(t) < 0)
			return -1;
	if (r < 0)
		return -1;
	if (quiero && (*m)[0] != quiero)
		return mal(t, A_UNEXPECTED, "se esperaba el mensaje %d y llega el %d", quiero, (*m)[0]);
	return 0;
}

/* ¿queda algo de un mensaje del saludo a medias? (no puede cruzar un cambio de clave, 5.1) */
static int hs_limpio(tls13 *t)
{
	if (t->hn > t->hcons)
		return mal(t, A_UNEXPECTED, "un mensaje del saludo cruza un cambio de claves");
	return 0;
}

/* ======================================================================
 * el programa de claves de TLS 1.3 (7.1) */
static void derive(tls13 *t, const uint8_t *sec, const char *et, const uint8_t *hash, uint8_t *out)
{
	t13_expand_label(t->h, sec, et, hash, hash ? t->hl : 0, out, t->hl);
}

static void hash_vacio(tls13 *t, uint8_t *o)
{
	br_hash_compat_context c;
	t->h->init(&c.vtable);
	t->h->out(&c.vtable, o);
}

static void clave_trafico(tls13 *t, struct dir *d, const uint8_t *sec)
{
	uint8_t k[32], iv[12];
	int ch = t->suite == TLS13_CHACHA20_POLY1305_SHA256;
	size_t kn = t->suite == TLS13_AES_128_GCM_SHA256 ? 16 : 32;
	t13_expand_label(t->h, sec, "key", 0, 0, k, kn);
	t13_expand_label(t->h, sec, "iv", 0, 0, iv, 12);
	pon_clave(d, ch, k, kn, iv, 12);
	t13_borra(k, sizeof k);
	t13_borra(iv, sizeof iv);
}

/* verify_data = HMAC(finished_key, resumen) */
static void finished(tls13 *t, const uint8_t *base, const uint8_t *resumen, uint8_t *o)
{
	uint8_t fk[48];
	t13_expand_label(t->h, base, "finished", 0, 0, fk, t->hl);
	t13_hmac(t->h, fk, t->hl, resumen, t->hl, 0, 0, o);
	t13_borra(fk, sizeof fk);
}

/* ======================================================================
 * las claves de intercambio */
static void x25519_pub(const uint8_t *x, uint8_t *pub)
{
	br_ec_c25519_m31.mulgen(pub, x, 32, BR_EC_curve25519);
}

/* el X25519: 0 bien; con todo ceros (un punto de orden bajo), -1 (7.4.2) */
static int x25519(const uint8_t *x, const uint8_t *otro, uint8_t *ss)
{
	unsigned z = 0;
	int i;
	memcpy(ss, otro, 32);
	if (!br_ec_c25519_m31.mul(ss, 32, x, 32, BR_EC_curve25519))
		return -1;
	for (i = 0; i < 32; i++)
		z |= ss[i];
	return z ? 0 : -1;
}

static int p256_nueva(struct ks *k)
{
	br_hmac_drbg_context rng;
	br_ec_private_key sk;
	uint8_t sem[48];
	if (t13_azar(sem, sizeof sem) < 0)
		return -1;
	br_hmac_drbg_init(&rng, &br_sha256_vtable, sem, sizeof sem);
	k->pn = br_ec_keygen(&rng.vtable, &br_ec_p256_m31, &sk, k->p, BR_EC_secp256r1);
	t13_borra(sem, sizeof sem);
	t13_borra(&rng, sizeof rng);
	if (!k->pn)
		return -1;
	k->pubn = br_ec_p256_m31.mulgen(k->pub, k->p, k->pn, BR_EC_secp256r1);
	return k->pubn == 65 ? 0 : -1;
}

/* una clave nueva para el grupo g (la del cliente; o la X25519/P-256 del servidor) */
static int ks_nueva(struct ks *k, uint16_t g)
{
	uint8_t dz[64];
	memset(k, 0, sizeof *k);
	k->g = g;
	if (g == TLS13_SECP256R1)
		return p256_nueva(k);
	if (t13_azar(k->x, 32) < 0)
		return -1;
	if (g == TLS13_X25519) {
		x25519_pub(k->x, k->pub);
		k->pubn = 32;
		return 0;
	}
	if (t13_azar(dz, 64) < 0)
		return -1;
	mlkem_claves_de(dz, dz + 32, k->pub, k->dk);
	t13_borra(dz, sizeof dz);
	x25519_pub(k->x, k->pub + MLKEM_EK);
	k->pubn = HYB_C;
	return 0;
}

/* cliente: con la clave del servidor (s, sn), el secreto compartido */
static int ks_cliente(tls13 *t, struct ks *k, const uint8_t *s, size_t sn, uint8_t *ss, size_t *ssn)
{
	if (k->g == TLS13_X25519) {
		if (sn != 32)
			return mal(t, A_ILLEGAL, "la clave X25519 del servidor mide %zu (tiene que ser 32)", sn);
		if (x25519(k->x, s, ss) < 0)
			return mal(t, A_ILLEGAL, "la clave X25519 del servidor da un secreto de ceros");
		*ssn = 32;
		return 0;
	}
	if (k->g == TLS13_SECP256R1) {
		uint8_t p[65];
		uint32_t bien;
		if (sn != 65 || s[0] != 4)
			return mal(t, A_ILLEGAL, "la clave P-256 del servidor no vale (mide %zu)", sn);
		memcpy(p, s, 65);
		bien = br_ec_p256_m31.mul(p, 65, k->p, k->pn, BR_EC_secp256r1);
		memcpy(ss, p + 1, 32);
		t13_borra(p, sizeof p);
		if (!bien)
			return mal(t, A_ILLEGAL, "la clave P-256 del servidor no es un punto de la curva");
		*ssn = 32;
		return 0;
	}
	/* el híbrido: texto cifrado (1088) || X25519 (32), y el secreto ML-KEM || X25519 */
	if (sn != HYB_S)
		return mal(t, A_ILLEGAL, "la clave X25519MLKEM768 del servidor mide %zu (tiene que ser %d)", sn, HYB_S);
	mlkem_desencapsula(k->dk, s, ss);
	if (x25519(k->x, s + MLKEM_CT, ss + 32) < 0)
		return mal(t, A_ILLEGAL, "la parte X25519 del servidor da un secreto de ceros");
	*ssn = 64;
	return 0;
}

/* servidor: con la del cliente (c, cn), la suya (en k->pub) y el secreto */
static int ks_servidor(tls13 *t, uint16_t g, const uint8_t *c, size_t cn, struct ks *k, uint8_t *ss, size_t *ssn)
{
	uint8_t m[32];
	int i;
	if (g == TLS13_X25519) {
		if (cn != 32)
			return mal(t, A_ILLEGAL, "la clave X25519 del cliente mide %zu (tiene que ser 32)", cn);
		if (ks_nueva(k, g) < 0)
			return mal(t, A_INTERNAL, "sin azar");
		if (x25519(k->x, c, ss) < 0)
			return mal(t, A_ILLEGAL, "la clave X25519 del cliente da un secreto de ceros");
		*ssn = 32;
		return 0;
	}
	if (g == TLS13_SECP256R1) {
		uint8_t p[65];
		uint32_t bien;
		if (cn != 65 || c[0] != 4)
			return mal(t, A_ILLEGAL, "la clave P-256 del cliente no vale (mide %zu)", cn);
		if (ks_nueva(k, g) < 0)
			return mal(t, A_INTERNAL, "sin azar");
		memcpy(p, c, 65);
		bien = br_ec_p256_m31.mul(p, 65, k->p, k->pn, BR_EC_secp256r1);
		memcpy(ss, p + 1, 32);
		t13_borra(p, sizeof p);
		if (!bien)
			return mal(t, A_ILLEGAL, "la clave P-256 del cliente no es un punto de la curva");
		*ssn = 32;
		return 0;
	}
	if (cn != HYB_C)
		return mal(t, A_ILLEGAL, "la clave X25519MLKEM768 del cliente mide %zu (tiene que ser %d)", cn, HYB_C);
	/* la de encapsular, comprobada (FIPS 203, 7.2: todos los coeficientes < q) */
	if (!mlkem_ek_vale(c))
		return mal(t, A_ILLEGAL, "la clave ML-KEM-768 del cliente no vale (un coeficiente >= q)");
	memset(k, 0, sizeof *k);
	k->g = g;
	if (t13_azar(m, 32) < 0 || t13_azar(k->x, 32) < 0) {
		t13_borra(m, sizeof m);
		return mal(t, A_INTERNAL, "sin azar");
	}
	i = mlkem_encapsula_de(c, m, k->pub, ss);
	t13_borra(m, sizeof m);
	if (i < 0)
		return mal(t, A_ILLEGAL, "la clave ML-KEM-768 del cliente no vale");
	if (x25519(k->x, c + MLKEM_EK, ss + 32) < 0)
		return mal(t, A_ILLEGAL, "la parte X25519 del cliente da un secreto de ceros");
	x25519_pub(k->x, k->pub + MLKEM_CT);
	k->pubn = HYB_S;
	*ssn = 64;
	return 0;
}

static int grupo_conocido(uint16_t g)
{
	return g == TLS13_X25519MLKEM768 || g == TLS13_X25519 || g == TLS13_SECP256R1;
}

/* ======================================================================
 * las extensiones: que no se repita ninguna (4.2) */
typedef struct {
	uint16_t v[64];
	int n;
} vistas;

static int vista(tls13 *t, vistas *v, unsigned tipo)
{
	int i;
	for (i = 0; i < v->n; i++)
		if (v->v[i] == tipo)
			return mal(t, A_ILLEGAL, "la extensión %u, dos veces", tipo);
	if (v->n == 64)
		return mal(t, A_DECODE, "demasiadas extensiones");
	v->v[v->n++] = (uint16_t)tipo;
	return 0;
}

/* ALPN: «h2,http/1.1» -> el vector de la extensión */
static void alpn_lista(buf *b, const char *l)
{
	size_t p = b_abre(b, 2);
	while (*l) {
		const char *c = strchr(l, ',');
		size_t n = c ? (size_t)(c - l) : strlen(l);
		if (n && n < 256) {
			b_u8(b, (unsigned)n);
			b_mem(b, l, n);
		}
		l += n;
		if (*l == ',')
			l++;
	}
	b_cierra(b, p, 2);
}

static int alpn_en_lista(const char *l, const uint8_t *p, size_t n)
{
	while (*l) {
		const char *c = strchr(l, ',');
		size_t k = c ? (size_t)(c - l) : strlen(l);
		if (k == n && !memcmp(l, p, n))
			return 1;
		l += k;
		if (*l == ',')
			l++;
	}
	return 0;
}

static int es_ip(const char *s)
{
	uint8_t a[16];
	return inet_pton(AF_INET, s, a) == 1 || inet_pton(AF_INET6, s, a) == 1;
}

/* ======================================================================
 * el CLIENTE */
static int manda_ch(tls13 *t, const uint8_t *cookie, size_t cn)
{
	buf b = { 0 };
	size_t l, e, x, y;
	size_t i;
	b_u8(&b, M_CH);
	l = b_abre(&b, 3);
	b_u16(&b, 0x0303);
	b_mem(&b, t->azar_c, 32);
	b_u8(&b, (unsigned)t->sidn);
	b_mem(&b, t->sid, t->sidn);
	x = b_abre(&b, 2);
	for (i = 0; i < t->c.n_suites; i++)
		b_u16(&b, t->c.suites[i]);
	b_cierra(&b, x, 2);
	b_u8(&b, 1);
	b_u8(&b, 0);
	e = b_abre(&b, 2);
	if (t->c.nombre && *t->c.nombre && !es_ip(t->c.nombre)) {
		size_t nn = strlen(t->c.nombre);
		b_u16(&b, E_SNI);
		x = b_abre(&b, 2);
		y = b_abre(&b, 2);
		b_u8(&b, 0);
		b_u16(&b, (unsigned)nn);
		b_mem(&b, t->c.nombre, nn);
		b_cierra(&b, y, 2);
		b_cierra(&b, x, 2);
	}
	b_u16(&b, E_GROUPS);
	x = b_abre(&b, 2);
	y = b_abre(&b, 2);
	for (i = 0; i < t->c.n_grupos; i++)
		b_u16(&b, t->c.grupos[i]);
	b_cierra(&b, y, 2);
	b_cierra(&b, x, 2);
	b_u16(&b, E_SIGALGS);
	x = b_abre(&b, 2);
	y = b_abre(&b, 2);
	for (i = 0; i < sizeof FIRMAS / sizeof *FIRMAS; i++)
		b_u16(&b, FIRMAS[i]);
	b_cierra(&b, y, 2);
	b_cierra(&b, x, 2);
	b_u16(&b, E_VERSIONS);
	b_u16(&b, 3);
	b_u8(&b, 2);
	b_u16(&b, 0x0304);
	if (t->c.alpn && *t->c.alpn) {
		b_u16(&b, E_ALPN);
		x = b_abre(&b, 2);
		alpn_lista(&b, t->c.alpn);
		b_cierra(&b, x, 2);
	}
	if (cookie) {
		b_u16(&b, E_COOKIE);
		x = b_abre(&b, 2);
		y = b_abre(&b, 2);
		b_mem(&b, cookie, cn);
		b_cierra(&b, y, 2);
		b_cierra(&b, x, 2);
	}
	b_u16(&b, E_KEYSHARE);
	x = b_abre(&b, 2);
	y = b_abre(&b, 2);
	for (i = 0; i < (size_t)t->nks; i++) {
		b_u16(&b, t->ks[i].g);
		b_u16(&b, (unsigned)t->ks[i].pubn);
		b_mem(&b, t->ks[i].pub, t->ks[i].pubn);
	}
	b_cierra(&b, y, 2);
	b_cierra(&b, x, 2);
	b_cierra(&b, e, 2);
	b_cierra(&b, l, 3);
	return manda_hs(t, &b);
}

static int ofrecida(const uint16_t *l, size_t n, unsigned v)
{
	size_t i;
	for (i = 0; i < n; i++)
		if (l[i] == v)
			return 1;
	return 0;
}

/* el ServerHello (o el HelloRetryRequest) del servidor */
struct sh {
	int hrr;
	uint16_t suite, grupo;
	const uint8_t *ks;
	size_t ksn;
	const uint8_t *cookie;
	size_t cookien;
};

static int lee_sh(tls13 *t, const uint8_t *m, size_t mn, struct sh *s)
{
	rd r = { m + 4, mn - 4, 0 }, ex, x;
	const uint8_t *az, *sid;
	unsigned ver, sidn, comp, sv = 0;
	vistas v = { { 0 }, 0 };
	memset(s, 0, sizeof *s);
	ver = r_u16(&r);
	az = r_mem(&r, 32);
	sidn = r_u8(&r);
	sid = r_mem(&r, sidn);
	s->suite = (uint16_t)r_u16(&r);
	comp = r_u8(&r);
	if (r.mal)
		return mal(t, A_DECODE, "un ServerHello mal hecho");
	s->hrr = !memcmp(az, HRR_AZAR, 32);
	if (r.n)
		ex = r_vec(&r, 2);
	else
		ex.n = 0, ex.p = 0, ex.mal = 0;
	if (r.mal || r.n)
		return mal(t, A_DECODE, "un ServerHello mal hecho");
	while (ex.n && !ex.mal) {
		unsigned tipo = r_u16(&ex);
		x = r_vec(&ex, 2);
		if (ex.mal)
			break;
		if (vista(t, &v, tipo) < 0)
			return -1;
		if (tipo == E_VERSIONS) {
			sv = r_u16(&x);
			if (x.mal || x.n)
				return mal(t, A_DECODE, "supported_versions mal hecha");
		} else if (tipo == E_KEYSHARE) {
			s->grupo = (uint16_t)r_u16(&x);
			if (s->hrr) {
				if (x.mal || x.n)
					return mal(t, A_DECODE, "key_share del HelloRetryRequest mal hecha");
			} else {
				rd k = r_vec(&x, 2);
				if (x.mal || x.n || k.mal || !k.n)
					return mal(t, A_DECODE, "key_share del ServerHello mal hecha");
				s->ks = k.p;
				s->ksn = k.n;
			}
		} else if (tipo == E_COOKIE && s->hrr) {
			rd k = r_vec(&x, 2);
			if (x.mal || x.n || k.mal || !k.n)
				return mal(t, A_DECODE, "cookie mal hecha");
			s->cookie = k.p;
			s->cookien = k.n;
		} else
			return mal(t, A_UNSUPPORTED_EXT, "el servidor manda la extensión %u, que no se le ha pedido", tipo);
	}
	if (ex.mal)
		return mal(t, A_DECODE, "las extensiones del ServerHello, mal hechas");
	/* la versión: solo TLS 1.3; y el aviso de rebaja (4.1.3) */
	if (sv != 0x0304) {
		if (!memcmp(az + 24, REBAJA, 7) && (az[31] == 0 || az[31] == 1))
			return mal(t, A_ILLEGAL, "el servidor avisa de una rebaja de versión (DOWNGRD en su azar): alguien en medio quita TLS 1.3");
		if (sv)
			return mal(t, A_ILLEGAL, "el servidor elige la versión %04x en supported_versions", sv);
		return mal(t, A_VERSION, "el servidor no sabe TLS 1.3 (responde con la versión %04x)", ver);
	}
	if (ver != 0x0303)
		return mal(t, A_ILLEGAL, "legacy_version %04x en el ServerHello", ver);
	if (sidn != t->sidn || memcmp(sid, t->sid, sidn))
		return mal(t, A_ILLEGAL, "el servidor no devuelve el legacy_session_id");
	if (comp)
		return mal(t, A_ILLEGAL, "el servidor elige compresión (%u)", comp);
	if (!ofrecida(t->c.suites, t->c.n_suites, s->suite))
		return mal(t, A_ILLEGAL, "el servidor elige una suite que no se le ha ofrecido (%04x)", s->suite);
	if (!s->hrr)
		memcpy(t->azar_s, az, 32);
	return 0;
}

/* comprobar el certificado y la firma del servidor */
struct cert_srv {
	br_x509_minimal_context xc;
	br_x509_decoder_context dc;
	const br_x509_pkey *pk;
};

static void x509_tira(void *c, const void *b, size_t n) { (void)c; (void)b; (void)n; }

/* un elemento DER (etiqueta de un octeto, longitud definida de hasta 4
 * octetos): en *v y *vn lo de dentro; *p y *n, después del elemento. -1 mal */
static int der_uno(const uint8_t **p, size_t *n, unsigned *tag, const uint8_t **v, size_t *vn)
{
	const uint8_t *q = *p;
	size_t r = *n, l;
	if (r < 2 || (q[0] & 0x1F) == 0x1F)
		return -1;
	*tag = q[0];
	l = q[1];
	q += 2;
	r -= 2;
	if (l & 0x80) {
		unsigned k = l & 0x7F;
		if (!k || k > 4 || k > r)
			return -1;
		for (l = 0; k; k--, r--)
			l = l << 8 | *q++;
	}
	if (l > r)
		return -1;
	*v = q;
	*vn = l;
	*p = q + l;
	*n = r - l;
	return 0;
}

/* la hoja, ¿vale para servidor? (RFC 5280, 4.2.1.12): sin extendedKeyUsage,
 * sí; con ella, solo si trae id-kp-serverAuth o anyExtendedKeyUsage.
 * 1 sí, 0 no, -1 la DER no se entiende */
static int eku_servidor(const uint8_t *der, size_t n)
{
	static const uint8_t EKU[] = { 0x55, 0x1D, 0x25 };				/* 2.5.29.37 */
	static const uint8_t SERVER_AUTH[] = { 0x2B, 6, 1, 5, 5, 7, 3, 1 };	/* 1.3.6.1.5.5.7.3.1 */
	static const uint8_t CUALQUIERA[] = { 0x55, 0x1D, 0x25, 0x00 };		/* 2.5.29.37.0 */
	const uint8_t *v, *tbs;
	size_t vn, tn;
	unsigned tag;
	if (der_uno(&der, &n, &tag, &v, &vn) < 0 || tag != 0x30)
		return -1;
	if (der_uno(&v, &vn, &tag, &tbs, &tn) < 0 || tag != 0x30)
		return -1;
	/* los campos de tbsCertificate, hasta [3] (las extensiones) */
	while (tn) {
		const uint8_t *e, *ex;
		size_t en, exn;
		if (der_uno(&tbs, &tn, &tag, &ex, &exn) < 0)
			return -1;
		if (tag != 0xA3)
			continue;
		if (der_uno(&ex, &exn, &tag, &e, &en) < 0 || tag != 0x30 || exn)
			return -1;
		while (en) {
			const uint8_t *x, *oid, *val;
			size_t xn, on, valn;
			if (der_uno(&e, &en, &tag, &x, &xn) < 0 || tag != 0x30)
				return -1;
			if (der_uno(&x, &xn, &tag, &oid, &on) < 0 || tag != 0x06)
				return -1;
			if (on != sizeof EKU || memcmp(oid, EKU, sizeof EKU))
				continue;
			if (der_uno(&x, &xn, &tag, &val, &valn) < 0)
				return -1;
			if (tag == 0x01 && der_uno(&x, &xn, &tag, &val, &valn) < 0)	/* (critical) */
				return -1;
			if (tag != 0x04 || xn)
				return -1;
			/* el OCTET STRING: SEQUENCE OF KeyPurposeId */
			if (der_uno(&val, &valn, &tag, &x, &xn) < 0 || tag != 0x30 || valn || !xn)
				return -1;
			while (xn) {
				if (der_uno(&x, &xn, &tag, &oid, &on) < 0 || tag != 0x06)
					return -1;
				if ((on == sizeof SERVER_AUTH && !memcmp(oid, SERVER_AUTH, on)) ||
				    (on == sizeof CUALQUIERA && !memcmp(oid, CUALQUIERA, on)))
					return 1;
			}
			return 0;
		}
		return 1;
	}
	return 1;
}

static int lee_cert(tls13 *t, const uint8_t *m, size_t mn, struct cert_srv *cs)
{
	rd r = { m + 4, mn - 4, 0 }, ctx, lista;
	int primero = 1;
	unsigned err;
	const uint8_t *hoja = 0;
	size_t hojan = 0;
	ctx = r_vec(&r, 1);
	lista = r_vec(&r, 3);
	if (r.mal || r.n || ctx.n)
		return mal(t, A_DECODE, "un Certificate mal hecho");
	if (!lista.n)
		return mal(t, A_DECODE, "el servidor no manda certificado");
	if (!t->c.no_verifica) {
		br_x509_minimal_init(&cs->xc, &br_sha256_vtable, t->c.anclas, t->c.n_anclas);
		/* SHA-1, no: una firma con SHA-1 en la cadena (de la hoja o de una
		 * intermedia) hace que no valga (error 49, «no se sabe»). La de la
		 * raíz no se mira (es un ancla: vale su clave, no su firma). */
		br_x509_minimal_set_hash(&cs->xc, br_sha224_ID, &br_sha224_vtable);
		br_x509_minimal_set_hash(&cs->xc, br_sha256_ID, &br_sha256_vtable);
		br_x509_minimal_set_hash(&cs->xc, br_sha384_ID, &br_sha384_vtable);
		br_x509_minimal_set_hash(&cs->xc, br_sha512_ID, &br_sha512_vtable);
		br_x509_minimal_set_rsa(&cs->xc, br_rsa_i31_pkcs1_vrfy);
		br_x509_minimal_set_ecdsa(&cs->xc, &br_ec_all_m31, br_ecdsa_i31_vrfy_asn1);
		cs->xc.vtable->start_chain(&cs->xc.vtable, t->c.nombre);
	}
	while (lista.n && !lista.mal) {
		rd c = r_vec(&lista, 3), e = r_vec(&lista, 2);
		if (lista.mal || c.mal || !c.n)
			return mal(t, A_DECODE, "un Certificate mal hecho");
		if (e.n)
			return mal(t, A_UNSUPPORTED_EXT, "extensiones en el certificado que no se han pedido");
		if (primero) {
			hoja = c.p;
			hojan = c.n;
		}
		if (!t->c.no_verifica) {
			cs->xc.vtable->start_cert(&cs->xc.vtable, (uint32_t)c.n);
			cs->xc.vtable->append(&cs->xc.vtable, c.p, c.n);
			cs->xc.vtable->end_cert(&cs->xc.vtable);
		} else if (primero) {
			br_x509_decoder_init(&cs->dc, x509_tira, 0);
			br_x509_decoder_push(&cs->dc, c.p, c.n);
			cs->pk = br_x509_decoder_get_pkey(&cs->dc);
			if (!cs->pk)
				return mal(t, A_BAD_CERT, "el certificado del servidor no se entiende");
		}
		primero = 0;
	}
	if (lista.mal)
		return mal(t, A_DECODE, "un Certificate mal hecho");
	if (!t->c.no_verifica) {
		unsigned uso = 0;
		err = cs->xc.vtable->end_chain(&cs->xc.vtable);
		if (err)
			return mal(t, err == BR_ERR_X509_NOT_TRUSTED ? A_UNKNOWN_CA : A_BAD_CERT,
				   "el certificado del servidor no vale (error de X.509 de BearSSL %u%s)", err,
				   err == BR_ERR_X509_NOT_TRUSTED ? ": de una autoridad que no se conoce" :
				   err == BR_ERR_X509_BAD_SERVER_NAME ? ": no es de ese nombre" :
				   err == BR_ERR_X509_EXPIRED ? ": caducado o aún no vale" :
				   err == BR_ERR_X509_UNSUPPORTED ? ": un algoritmo que aquí no vale (¿firmado con SHA-1?)" : "");
		cs->pk = cs->xc.vtable->get_pkey(&cs->xc.vtable, &uso);
		if (!cs->pk || !(uso & BR_KEYTYPE_SIGN))
			return mal(t, A_BAD_CERT, "la clave del certificado no vale para firmar");
		/* el uso extendido (BearSSL no lo mira): que sea de servidor */
		switch (eku_servidor(hoja, hojan)) {
		case 1:
			break;
		case 0:
			return mal(t, A_BAD_CERT, "el certificado no es de servidor (extendedKeyUsage sin serverAuth)");
		default:
			return mal(t, A_BAD_CERT, "el certificado del servidor no se entiende (las extensiones)");
		}
	}
	return 0;
}

/* la firma de CertificateVerify (4.4.3): 0 bien */
static int cv_vale(tls13 *t, const struct cert_srv *cs, unsigned alg, const uint8_t *f, size_t fn, const uint8_t *resumen, int de_servidor)
{
	uint8_t cont[64 + 34 + 1 + 64], mh[64];
	br_hash_compat_context hc;
	const br_hash_class *h;
	const char *et = de_servidor ? "TLS 1.3, server CertificateVerify" : "TLS 1.3, client CertificateVerify";
	size_t n = 0, el = strlen(et);
	const br_x509_pkey *pk = cs->pk;
	if (!ofrecida(FIRMAS, N_FIRMAS_CV, alg))
		return mal(t, A_ILLEGAL, "el servidor firma con un algoritmo que no se le ha ofrecido (%04x)", alg);
	h = (alg & 0xFF) == 0x03 ? (alg == 0x0403 ? &br_sha256_vtable : alg == 0x0503 ? &br_sha384_vtable : &br_sha512_vtable)
	    : (alg == 0x0804 ? &br_sha256_vtable : alg == 0x0805 ? &br_sha384_vtable : &br_sha512_vtable);
	memset(cont, 0x20, 64);
	n = 64;
	memcpy(cont + n, et, el);
	n += el;
	cont[n++] = 0;
	memcpy(cont + n, resumen, t->hl);
	n += t->hl;
	h->init(&hc.vtable);
	h->update(&hc.vtable, cont, n);
	h->out(&hc.vtable, mh);
	if ((alg & 0xFF) == 0x03) {
		int curva = alg == 0x0403 ? BR_EC_secp256r1 : alg == 0x0503 ? BR_EC_secp384r1 : BR_EC_secp521r1;
		if (pk->key_type != BR_KEYTYPE_EC || pk->key.ec.curve != curva)
			return mal(t, A_ILLEGAL, "la firma %04x no va con la clave del certificado", alg);
		if (!br_ecdsa_i31_vrfy_asn1(&br_ec_all_m31, mh, t13_hlen(h), &pk->key.ec, f, fn))
			return mal(t, A_DECRYPT, "la firma ECDSA del servidor (CertificateVerify) no vale");
		return 0;
	}
	if (pk->key_type != BR_KEYTYPE_RSA)
		return mal(t, A_ILLEGAL, "la firma %04x no va con la clave del certificado", alg);
	if (!t13_pss_vale(h, mh, &pk->key.rsa, f, fn))
		return mal(t, A_DECRYPT, "la firma RSA-PSS del servidor (CertificateVerify) no vale");
	return 0;
}

/* los secretos del saludo, fuera de cliente_() y servidor_(): así se borran
 * también cuando el saludo falla a la mitad (en cliente() y servidor()) */
struct secretos {
	uint8_t ss[64], sec[48], hs_sec[48], c_hs[48], s_hs[48];
};

static int cliente_(tls13 *t, struct secretos *S)
{
	const uint8_t *m;
	size_t mn, ssn = 0, i;
	struct sh s;
	uint8_t *ss = S->ss, *sec = S->sec, *hs_sec = S->hs_sec, *c_hs = S->c_hs, *s_hs = S->s_hs;
	uint8_t res[64], fin[64], z[48];
	uint8_t *cookie = 0;
	int n_ks = t->c.n_ks > 0 ? t->c.n_ks : 1, k, ccs_hecho = 0, cert_pedido = 0;
	uint8_t cr_ctx[256];
	size_t cr_ctxn = 0;
	struct cert_srv *cs;

	if (!t->c.no_verifica && !t->c.n_anclas)
		return mal(t, A_INTERNAL, "no hay autoridades con las que mirar el certificado");
	/* sin nombre, BearSSL no lo comprueba y valdría cualquier certificado de esas autoridades */
	if (!t->c.no_verifica && (!t->c.nombre || !*t->c.nombre))
		return mal(t, A_INTERNAL, "falta el nombre del servidor con el que mirar el certificado");
	if (t13_azar(t->azar_c, 32) < 0 || t13_azar(t->sid, 32) < 0)
		return mal(t, A_INTERNAL, "sin azar");
	t->sidn = 32;			/* el modo de compatibilidad (D.4) */
	if ((size_t)n_ks > t->c.n_grupos)
		n_ks = (int)t->c.n_grupos;
	if (n_ks > 3)
		n_ks = 3;
	for (k = 0; k < n_ks; k++)
		if (ks_nueva(&t->ks[k], t->c.grupos[k]) < 0)
			return mal(t, A_INTERNAL, "no se puede hacer la clave de %s", tls13_nombre_grupo(t->c.grupos[k]));
	t->nks = n_ks;
	if (manda_ch(t, 0, 0) < 0)
		return -1;
	if (hs_lee(t, M_SH, &m, &mn) < 0 || lee_sh(t, m, mn, &s) < 0)
		return -1;
	if (s.hrr) {
		/* HelloRetryRequest (4.1.4): un grupo nuevo (y quizá una cookie) */
		int ya = 0;
		pon_suite(t, s.suite);
		t->hrr = 1;
		for (k = 0; k < t->nks; k++)
			if (t->ks[k].g == s.grupo)
				ya = 1;
		if (!s.grupo && !s.cookie)
			return mal(t, A_ILLEGAL, "un HelloRetryRequest que no cambia nada");
		if (s.grupo && (ya || !ofrecida(t->c.grupos, t->c.n_grupos, s.grupo)))
			return mal(t, A_ILLEGAL, "el HelloRetryRequest pide el grupo %04x, que no vale", s.grupo);
		tr_hrr(t);
		tr_pon(t, m, mn);
		if (s.grupo) {
			if (ks_nueva(&t->ks[0], s.grupo) < 0)
				return mal(t, A_INTERNAL, "no se puede hacer la clave de %s", tls13_nombre_grupo(s.grupo));
			t->nks = 1;
		}
		if (s.cookie) {
			cookie = malloc(s.cookien);
			if (!cookie)
				return mal(t, A_INTERNAL, "sin memoria");
			memcpy(cookie, s.cookie, s.cookien);
		}
		if (manda_ccs(t) < 0) {
			free(cookie);
			return -1;
		}
		ccs_hecho = 1;
		k = manda_ch(t, cookie, s.cookien);
		free(cookie);
		if (k < 0)
			return -1;
		uint16_t su = s.suite;
		if (hs_lee(t, M_SH, &m, &mn) < 0 || lee_sh(t, m, mn, &s) < 0)
			return -1;
		if (s.hrr)
			return mal(t, A_UNEXPECTED, "un segundo HelloRetryRequest");
		if (s.suite != su)
			return mal(t, A_ILLEGAL, "la suite del ServerHello no es la del HelloRetryRequest");
	}
	pon_suite(t, s.suite);
	t->version = 0x0304;
	if (!s.ks)
		return mal(t, A_MISSING_EXT, "el ServerHello no trae key_share");
	for (k = 0; k < t->nks; k++)
		if (t->ks[k].g == s.grupo)
			break;
	if (k == t->nks)
		return mal(t, A_ILLEGAL, "el servidor contesta con el grupo %04x, del que no se le ha mandado clave", s.grupo);
	if (ks_cliente(t, &t->ks[k], s.ks, s.ksn, ss, &ssn) < 0)
		return -1;
	t->grupo = s.grupo;
	tr_pon(t, m, mn);
	if (hs_limpio(t) < 0)
		return -1;
	/* las claves del saludo */
	memset(z, 0, sizeof z);
	t13_extract(t->h, 0, 0, z, t->hl, sec);		/* Early Secret */
	hash_vacio(t, res);
	derive(t, sec, "derived", res, sec);
	t13_extract(t->h, sec, t->hl, ss, ssn, hs_sec);		/* Handshake Secret */
	t13_borra(ss, sizeof S->ss);
	tr_resumen(t, res);
	derive(t, hs_sec, "c hs traffic", res, c_hs);
	derive(t, hs_sec, "s hs traffic", res, s_hs);
	clave_trafico(t, &t->rd, s_hs);
	/* EncryptedExtensions */
	if (hs_lee(t, M_EE, &m, &mn) < 0)
		return -1;
	{
		rd r = { m + 4, mn - 4, 0 }, ex = r_vec(&r, 2);
		vistas v = { { 0 }, 0 };
		if (r.mal || r.n)
			return mal(t, A_DECODE, "EncryptedExtensions mal hecho");
		while (ex.n && !ex.mal) {
			unsigned tipo = r_u16(&ex);
			rd x = r_vec(&ex, 2);
			if (ex.mal)
				break;
			if (vista(t, &v, tipo) < 0)
				return -1;
			if (tipo == E_ALPN && t->c.alpn) {
				rd l = r_vec(&x, 2), p;
				p = r_vec(&l, 1);
				if (x.n || l.n || l.mal || p.mal || !p.n || p.n >= sizeof t->alpn)
					return mal(t, A_DECODE, "ALPN mal hecho");
				if (!alpn_en_lista(t->c.alpn, p.p, p.n))
					return mal(t, A_ILLEGAL, "el servidor elige un ALPN que no se le ha ofrecido");
				memcpy(t->alpn, p.p, p.n);
				t->alpn[p.n] = 0;
			} else if (tipo == E_SNI && t->c.nombre && !es_ip(t->c.nombre)) {
				if (x.n)
					return mal(t, A_DECODE, "server_name no vacío en EncryptedExtensions");
			} else if (tipo == E_GROUPS) {
				/* (los que prefiere el servidor: solo se miran) */
			} else
				return mal(t, A_UNSUPPORTED_EXT, "el servidor manda la extensión %u, que no se le ha pedido", tipo);
		}
		if (ex.mal)
			return mal(t, A_DECODE, "EncryptedExtensions mal hecho");
	}
	tr_pon(t, m, mn);
	/* CertificateRequest (opcional), Certificate, CertificateVerify */
	if (hs_lee(t, 0, &m, &mn) < 0)
		return -1;
	if (m[0] == M_CR) {
		rd r = { m + 4, mn - 4, 0 }, c = r_vec(&r, 1), ex = r_vec(&r, 2);
		if (r.mal || r.n || c.mal || ex.mal)
			return mal(t, A_DECODE, "CertificateRequest mal hecho");
		/* (4.3.2: en el saludo, certificate_request_context vacío) */
		if (c.n)
			return mal(t, A_ILLEGAL, "CertificateRequest con un contexto que no está vacío (en el saludo tiene que estarlo)");
		memcpy(cr_ctx, c.p, c.n);
		cr_ctxn = c.n;
		cert_pedido = 1;
		tr_pon(t, m, mn);
		if (hs_lee(t, 0, &m, &mn) < 0)
			return -1;
	}
	if (m[0] != M_CERT)
		return mal(t, A_UNEXPECTED, "se esperaba Certificate y llega el mensaje %d", m[0]);
	cs = calloc(1, sizeof *cs);
	if (!cs)
		return mal(t, A_INTERNAL, "sin memoria");
	if (lee_cert(t, m, mn, cs) < 0) {
		free(cs);
		return -1;
	}
	tr_pon(t, m, mn);
	if (hs_lee(t, M_CV, &m, &mn) < 0) {
		free(cs);
		return -1;
	}
	{
		rd r = { m + 4, mn - 4, 0 }, f;
		unsigned alg = r_u16(&r);
		f = r_vec(&r, 2);
		tr_resumen(t, res);
		if (r.mal || r.n || f.mal || !f.n) {
			free(cs);
			return mal(t, A_DECODE, "CertificateVerify mal hecho");
		}
		k = cv_vale(t, cs, alg, f.p, f.n, res, 1);
		free(cs);
		if (k < 0)
			return -1;
	}
	tr_pon(t, m, mn);
	/* el Finished del servidor */
	if (hs_lee(t, M_FIN, &m, &mn) < 0)
		return -1;
	tr_resumen(t, res);
	finished(t, s_hs, res, fin);
	if (mn != 4 + t->hl || t13_distintos(m + 4, fin, t->hl))
		return mal(t, A_DECRYPT, "el Finished del servidor no vale");
	tr_pon(t, m, mn);
	if (hs_limpio(t) < 0)
		return -1;
	/* el secreto maestro y las claves de los datos (con el resumen hasta aquí) */
	hash_vacio(t, res);
	derive(t, hs_sec, "derived", res, sec);
	t13_extract(t->h, sec, t->hl, z, t->hl, sec);		/* Master Secret */
	tr_resumen(t, res);
	derive(t, sec, "c ap traffic", res, t->sec_wr);
	derive(t, sec, "s ap traffic", res, t->sec_rd);
	/* lo nuestro: [CCS], [Certificate vacío], Finished, con las claves del saludo */
	if (!ccs_hecho && manda_ccs(t) < 0)
		return -1;
	clave_trafico(t, &t->wr, c_hs);
	if (cert_pedido) {
		buf b = { 0 };
		size_t l;
		b_u8(&b, M_CERT);
		l = b_abre(&b, 3);
		b_u8(&b, (unsigned)cr_ctxn);
		b_mem(&b, cr_ctx, cr_ctxn);
		b_u24(&b, 0);
		b_cierra(&b, l, 3);
		if (manda_hs(t, &b) < 0)
			return -1;
	}
	{
		buf b = { 0 };
		tr_resumen(t, res);
		finished(t, c_hs, res, fin);
		b_u8(&b, M_FIN);
		b_u24(&b, (unsigned)t->hl);
		b_mem(&b, fin, t->hl);
		if (manda_hs(t, &b) < 0)
			return -1;
	}
	clave_trafico(t, &t->wr, t->sec_wr);
	clave_trafico(t, &t->rd, t->sec_rd);
	for (i = 0; i < 3; i++)
		t13_borra(&t->ks[i], sizeof t->ks[i]);
	return 0;
}

static int cliente(tls13 *t)
{
	struct secretos S;
	int r = cliente_(t, &S);
	t13_borra(&S, sizeof S);
	return r;
}

/* ======================================================================
 * el SERVIDOR: el ClientHello */
struct ch {
	unsigned ver;
	const uint8_t *azar, *sid;
	size_t sidn;
	rd suites, comp;
	int hay_ext, sv, v13, v12;
	rd grupos, sigalgs, alpn, ks, puntos;
	int hay_grupos, hay_sigalgs, hay_alpn, hay_ks, hay_puntos, ems, reneg, scsv_reneg, scsv_fallback, early, psk;
	char sni[256];
};

static int lee_ch(tls13 *t, const uint8_t *m, size_t mn, struct ch *c)
{
	rd r = { m + 4, mn - 4, 0 }, ex, s;
	vistas v = { { 0 }, 0 };
	memset(c, 0, sizeof *c);
	c->ver = r_u16(&r);
	c->azar = r_mem(&r, 32);
	s = r_vec(&r, 1);
	c->sid = s.p;
	c->sidn = s.n;
	c->suites = r_vec(&r, 2);
	c->comp = r_vec(&r, 1);
	if (r.mal || s.n > 32 || c->suites.n < 2 || (c->suites.n & 1) || !c->comp.n)
		return mal(t, A_DECODE, "un ClientHello mal hecho");
	if (r.n) {
		c->hay_ext = 1;
		ex = r_vec(&r, 2);
		if (r.mal || r.n)
			return mal(t, A_DECODE, "un ClientHello mal hecho (las extensiones)");
	} else
		memset(&ex, 0, sizeof ex);
	while (ex.n && !ex.mal) {
		unsigned tipo = r_u16(&ex);
		rd x = r_vec(&ex, 2), l;
		if (ex.mal)
			break;
		if (vista(t, &v, tipo) < 0)
			return -1;
		if (c->psk)
			return mal(t, A_ILLEGAL, "pre_shared_key no es la última extensión");
		switch (tipo) {
		case E_SNI:
			l = r_vec(&x, 2);
			if (x.mal || x.n || l.mal || !l.n)
				return mal(t, A_DECODE, "server_name mal hecho");
			while (l.n && !l.mal) {
				unsigned ty = r_u8(&l);
				rd nm = r_vec(&l, 2);
				size_t i;
				if (l.mal || nm.mal || !nm.n)
					return mal(t, A_DECODE, "server_name mal hecho");
				if (ty == 0 && !c->sni[0]) {
					if (nm.n >= sizeof c->sni)
						return mal(t, A_DECODE, "server_name demasiado largo");
					for (i = 0; i < nm.n; i++)
						if (nm.p[i] <= 0x20 || nm.p[i] >= 0x7F)
							return mal(t, A_ILLEGAL, "server_name con caracteres que no valen");
					memcpy(c->sni, nm.p, nm.n);
					c->sni[nm.n] = 0;
				}
			}
			if (l.mal)
				return mal(t, A_DECODE, "server_name mal hecho");
			break;
		case E_GROUPS:
			c->grupos = r_vec(&x, 2);
			if (x.mal || x.n || c->grupos.mal || !c->grupos.n || (c->grupos.n & 1))
				return mal(t, A_DECODE, "supported_groups mal hecha");
			c->hay_grupos = 1;
			break;
		case E_POINTS:
			c->puntos = r_vec(&x, 1);
			if (x.mal || x.n || c->puntos.mal || !c->puntos.n)
				return mal(t, A_DECODE, "ec_point_formats mal hecha");
			c->hay_puntos = 1;
			break;
		case E_SIGALGS:
			c->sigalgs = r_vec(&x, 2);
			if (x.mal || x.n || c->sigalgs.mal || !c->sigalgs.n || (c->sigalgs.n & 1))
				return mal(t, A_DECODE, "signature_algorithms mal hecha");
			c->hay_sigalgs = 1;
			break;
		case E_ALPN:
			c->alpn = r_vec(&x, 2);
			if (x.mal || x.n || c->alpn.mal || !c->alpn.n)
				return mal(t, A_DECODE, "ALPN mal hecho");
			{
				rd a = c->alpn;
				while (a.n && !a.mal) {
					rd p = r_vec(&a, 1);
					if (p.mal || !p.n)
						return mal(t, A_DECODE, "ALPN mal hecho");
				}
				if (a.mal)
					return mal(t, A_DECODE, "ALPN mal hecho");
			}
			c->hay_alpn = 1;
			break;
		case E_EMS:
			if (x.n)
				return mal(t, A_DECODE, "extended_master_secret no vacía");
			c->ems = 1;
			break;
		case E_VERSIONS:
			l = r_vec(&x, 1);
			if (x.mal || x.n || l.mal || l.n < 2 || (l.n & 1))
				return mal(t, A_DECODE, "supported_versions mal hecha");
			c->sv = 1;
			while (l.n) {
				unsigned vv = r_u16(&l);
				if (vv == 0x0304)
					c->v13 = 1;
				if (vv == 0x0303)
					c->v12 = 1;
			}
			break;
		case E_KEYSHARE:
			c->ks = r_vec(&x, 2);
			if (x.mal || x.n || c->ks.mal)
				return mal(t, A_DECODE, "key_share mal hecha");
			{
				/* (que esté bien hecha y sin grupos repetidos) */
				rd a = c->ks;
				uint16_t g[64];
				int ng = 0, i;
				while (a.n && !a.mal) {
					unsigned gg = r_u16(&a);
					rd p = r_vec(&a, 2);
					if (a.mal || p.mal || !p.n)
						return mal(t, A_DECODE, "key_share mal hecha");
					for (i = 0; i < ng; i++)
						if (g[i] == gg)
							return mal(t, A_ILLEGAL, "key_share con el grupo %04x dos veces", gg);
					if (ng < 64)
						g[ng++] = (uint16_t)gg;
				}
				if (a.mal)
					return mal(t, A_DECODE, "key_share mal hecha");
			}
			c->hay_ks = 1;
			break;
		case E_RENEG:
			l = r_vec(&x, 1);
			if (x.mal || x.n || l.mal)
				return mal(t, A_DECODE, "renegotiation_info mal hecha");
			if (l.n)
				return mal(t, A_HANDSHAKE, "renegotiation_info no vacía en el primer saludo");
			c->reneg = 1;
			break;
		case E_PSK:
			c->psk = 1;
			break;
		case E_EARLY:
			c->early = 1;
			break;
		default:
			break;
		}
	}
	if (ex.mal)
		return mal(t, A_DECODE, "un ClientHello mal hecho (las extensiones)");
	{
		rd a = c->suites;
		while (a.n) {
			unsigned su = r_u16(&a);
			if (su == 0x00FF)
				c->scsv_reneg = 1;
			if (su == 0x5600)
				c->scsv_fallback = 1;
		}
	}
	return 0;
}

static int lista_tiene16(rd l, unsigned v)
{
	while (l.n >= 2) {
		if (r_u16(&l) == v)
			return 1;
	}
	return 0;
}

/* la clave del cliente para el grupo g (en la key_share) */
static int ks_de(rd l, unsigned g, const uint8_t **p, size_t *n)
{
	while (l.n && !l.mal) {
		unsigned gg = r_u16(&l);
		rd k = r_vec(&l, 2);
		if (gg == g) {
			*p = k.p;
			*n = k.n;
			return 1;
		}
	}
	return 0;
}

static int ks_cuantas(rd l)
{
	int n = 0;
	while (l.n && !l.mal) {
		r_u16(&l);
		r_vec(&l, 2);
		n++;
	}
	return n;
}

/* el ALPN que elige el servidor: el primero suyo que traiga el cliente */
static int elige_alpn(tls13 *t, const struct ch *c)
{
	const char *l = t->c.alpn;
	if (!c->hay_alpn || !l || !*l)
		return 0;
	while (*l) {
		const char *e = strchr(l, ',');
		size_t k = e ? (size_t)(e - l) : strlen(l);
		rd a = c->alpn;
		while (a.n) {
			rd p = r_vec(&a, 1);
			if (p.n == k && !memcmp(p.p, l, k) && k < sizeof t->alpn) {
				memcpy(t->alpn, l, k);
				t->alpn[k] = 0;
				return 0;
			}
		}
		l += k;
		if (*l == ',')
			l++;
	}
	return mal(t, A_NO_ALPN, "el cliente pide un ALPN que aquí no hay");
}

/* la firma del servidor: ECDSA P-256 con SHA-256 de «cont» (en DER) */
static int firma_srv(tls13 *t, const uint8_t *cont, size_t n, uint8_t *der, size_t *dn)
{
	uint8_t mh[32], raw[132];
	br_sha256_context h;
	size_t rn;
	br_sha256_init(&h);
	br_sha256_update(&h, cont, n);
	br_sha256_out(&h, mh);
	rn = br_ecdsa_i31_sign_raw(&br_ec_all_m31, &br_sha256_vtable, mh, t->c.clave, raw);
	if (rn != 64)
		return mal(t, A_INTERNAL, "no se puede firmar (la clave del servidor)");
	*dn = t13_ecdsa_der(raw, rn, der);
	return 0;
}

static void manda_cadena13(buf *b, const tls13_conf *c)
{
	size_t l, x, i;
	b_u8(b, M_CERT);
	l = b_abre(b, 3);
	b_u8(b, 0);			/* certificate_request_context */
	x = b_abre(b, 3);
	for (i = 0; i < c->n_cadena; i++) {
		b_u24(b, (unsigned)c->cadena[i].data_len);
		b_mem(b, c->cadena[i].data, c->cadena[i].data_len);
		b_u16(b, 0);
	}
	b_cierra(b, x, 3);
	b_cierra(b, l, 3);
}

static int servidor12(tls13 *t, const struct ch *c, const uint8_t *m, size_t mn, struct secretos *S);

static int servidor_(tls13 *t, struct secretos *S)
{
	const uint8_t *m;
	size_t mn, ssn = 0, ksn = 0, i;
	struct ch c;
	uint8_t *ss = S->ss, *sec = S->sec, *hs_sec = S->hs_sec, *c_hs = S->c_hs, *s_hs = S->s_hs;
	uint8_t res[64], fin[64], z[48];
	uint8_t azar1[32], sid1[32];
	const uint8_t *ksp = 0;
	uint16_t grupo = 0, suite = 0;
	struct ks *k = &t->ks[0];
	buf b = { 0 };
	size_t l, e, x;

	if (hs_lee(t, M_CH, &m, &mn) < 0 || lee_ch(t, m, mn, &c) < 0)
		return -1;
	/* la versión: con supported_versions manda ella; si no, legacy_version */
	if (c.sv ? !c.v13 : 1) {
		if (t->c.tls12 && (c.sv ? c.v12 : c.ver >= 0x0303))
			return servidor12(t, &c, m, mn, S);
		return mal(t, A_VERSION, "el cliente no sabe TLS 1.3%s (versión %04x)", t->c.tls12 ? " ni TLS 1.2" : "", c.ver);
	}
	t->version = 0x0304;
	if (c.comp.n != 1 || c.comp.p[0] != 0)
		return mal(t, A_ILLEGAL, "el cliente pide compresión (TLS 1.3 no la tiene)");
	if (!c.hay_ks || !c.hay_grupos)
		return mal(t, A_MISSING_EXT, "el ClientHello no trae %s", c.hay_ks ? "supported_groups" : "key_share");
	if (!c.hay_sigalgs)
		return mal(t, A_MISSING_EXT, "el ClientHello no trae signature_algorithms");
	if (!lista_tiene16(c.sigalgs, 0x0403))
		return mal(t, A_HANDSHAKE, "el cliente no acepta ecdsa_secp256r1_sha256 (la firma de este servidor)");
	for (i = 0; i < t->c.n_suites && !suite; i++)
		if (lista_tiene16(c.suites, t->c.suites[i]))
			suite = t->c.suites[i];
	if (!suite)
		return mal(t, A_HANDSHAKE, "ninguna suite de TLS 1.3 en común con el cliente");
	for (i = 0; i < t->c.n_grupos && !grupo; i++)
		if (lista_tiene16(c.grupos, t->c.grupos[i]))
			grupo = t->c.grupos[i];
	if (!grupo)
		return mal(t, A_HANDSHAKE, "ningún grupo en común con el cliente");
	if (elige_alpn(t, &c) < 0)
		return -1;
	memcpy(t->sni, c.sni, sizeof t->sni);
	pon_suite(t, suite);
	memcpy(t->azar_c, c.azar, 32);
	memcpy(t->sid, c.sid, c.sidn);
	t->sidn = c.sidn;
	tr_pon(t, m, mn);
	if (!ks_de(c.ks, grupo, &ksp, &ksn)) {
		/* HelloRetryRequest (4.1.4): que mande la clave del grupo elegido */
		memcpy(azar1, c.azar, 32);
		memcpy(sid1, c.sid, c.sidn);
		t->hrr = 1;
		tr_hrr(t);
		b_u8(&b, M_SH);
		l = b_abre(&b, 3);
		b_u16(&b, 0x0303);
		b_mem(&b, HRR_AZAR, 32);
		b_u8(&b, (unsigned)t->sidn);
		b_mem(&b, t->sid, t->sidn);
		b_u16(&b, suite);
		b_u8(&b, 0);
		e = b_abre(&b, 2);
		b_u16(&b, E_VERSIONS);
		b_u16(&b, 2);
		b_u16(&b, 0x0304);
		b_u16(&b, E_KEYSHARE);
		b_u16(&b, 2);
		b_u16(&b, grupo);
		b_cierra(&b, e, 2);
		b_cierra(&b, l, 3);
		if (manda_hs(t, &b) < 0)
			return -1;
		if (t->sidn && manda_ccs(t) < 0)
			return -1;
		if (hs_lee(t, M_CH, &m, &mn) < 0 || lee_ch(t, m, mn, &c) < 0)
			return -1;
		if (!c.sv || !c.v13 || memcmp(c.azar, azar1, 32) || c.sidn != t->sidn || memcmp(c.sid, sid1, c.sidn))
			return mal(t, A_ILLEGAL, "el segundo ClientHello no es como el primero");
		if (!c.hay_ks || ks_cuantas(c.ks) != 1 || !ks_de(c.ks, grupo, &ksp, &ksn))
			return mal(t, A_ILLEGAL, "el segundo ClientHello no trae (solo) la clave de %s", tls13_nombre_grupo(grupo));
		if (!lista_tiene16(c.suites, suite) || c.comp.n != 1 || c.comp.p[0] || !c.hay_grupos || !lista_tiene16(c.grupos, grupo) ||
		    !c.hay_sigalgs || !lista_tiene16(c.sigalgs, 0x0403))
			return mal(t, A_ILLEGAL, "el segundo ClientHello cambia lo que no puede");
		if (c.early)
			return mal(t, A_ILLEGAL, "early_data en el segundo ClientHello (4.1.2)");
		if (c.hay_alpn && t->alpn[0] && elige_alpn(t, &c) < 0)
			return -1;
		tr_pon(t, m, mn);
	}
	if (hs_limpio(t) < 0)
		return -1;
	if (ks_servidor(t, grupo, ksp, ksn, k, ss, &ssn) < 0)
		return -1;
	t->grupo = grupo;
	if (t13_azar(t->azar_s, 32) < 0)
		return mal(t, A_INTERNAL, "sin azar");
	/* ServerHello */
	b_u8(&b, M_SH);
	l = b_abre(&b, 3);
	b_u16(&b, 0x0303);
	b_mem(&b, t->azar_s, 32);
	b_u8(&b, (unsigned)t->sidn);
	b_mem(&b, t->sid, t->sidn);
	b_u16(&b, suite);
	b_u8(&b, 0);
	e = b_abre(&b, 2);
	b_u16(&b, E_VERSIONS);
	b_u16(&b, 2);
	b_u16(&b, 0x0304);
	b_u16(&b, E_KEYSHARE);
	x = b_abre(&b, 2);
	b_u16(&b, grupo);
	b_u16(&b, (unsigned)k->pubn);
	b_mem(&b, k->pub, k->pubn);
	b_cierra(&b, x, 2);
	b_cierra(&b, e, 2);
	b_cierra(&b, l, 3);
	if (manda_hs(t, &b) < 0)
		return -1;
	if (t->sidn && !t->hrr && manda_ccs(t) < 0)
		return -1;
	memset(z, 0, sizeof z);
	t13_extract(t->h, 0, 0, z, t->hl, sec);
	hash_vacio(t, res);
	derive(t, sec, "derived", res, sec);
	t13_extract(t->h, sec, t->hl, ss, ssn, hs_sec);
	t13_borra(ss, sizeof S->ss);
	tr_resumen(t, res);
	derive(t, hs_sec, "c hs traffic", res, c_hs);
	derive(t, hs_sec, "s hs traffic", res, s_hs);
	clave_trafico(t, &t->wr, s_hs);
	clave_trafico(t, &t->rd, c_hs);
	/* EncryptedExtensions */
	b_u8(&b, M_EE);
	l = b_abre(&b, 3);
	e = b_abre(&b, 2);
	if (t->alpn[0]) {
		b_u16(&b, E_ALPN);
		x = b_abre(&b, 2);
		alpn_lista(&b, t->alpn);
		b_cierra(&b, x, 2);
	}
	if (t->sni[0]) {
		b_u16(&b, E_SNI);
		b_u16(&b, 0);
	}
	b_cierra(&b, e, 2);
	b_cierra(&b, l, 3);
	if (manda_hs(t, &b) < 0)
		return -1;
	/* Certificate y CertificateVerify */
	manda_cadena13(&b, &t->c);
	if (manda_hs(t, &b) < 0)
		return -1;
	{
		uint8_t cont[64 + 34 + 1 + 64], der[80];
		const char *et = "TLS 1.3, server CertificateVerify";
		size_t n = 64, dn;
		memset(cont, 0x20, 64);
		memcpy(cont + n, et, strlen(et) + 1);
		n += strlen(et) + 1;
		tr_resumen(t, cont + n);
		n += t->hl;
		if (firma_srv(t, cont, n, der, &dn) < 0)
			return -1;
		b_u8(&b, M_CV);
		b_u24(&b, (unsigned)(4 + dn));
		b_u16(&b, 0x0403);
		b_u16(&b, (unsigned)dn);
		b_mem(&b, der, dn);
		if (manda_hs(t, &b) < 0)
			return -1;
	}
	/* Finished */
	tr_resumen(t, res);
	finished(t, s_hs, res, fin);
	b_u8(&b, M_FIN);
	b_u24(&b, (unsigned)t->hl);
	b_mem(&b, fin, t->hl);
	if (manda_hs(t, &b) < 0)
		return -1;
	hash_vacio(t, res);
	derive(t, hs_sec, "derived", res, sec);
	t13_extract(t->h, sec, t->hl, z, t->hl, sec);
	tr_resumen(t, res);
	derive(t, sec, "c ap traffic", res, t->sec_rd);
	derive(t, sec, "s ap traffic", res, t->sec_wr);
	clave_trafico(t, &t->wr, t->sec_wr);
	/* el Finished del cliente (con su clave del saludo) */
	if (hs_lee(t, 0, &m, &mn) < 0)
		return -1;
	if (m[0] == M_CERT)
		return mal(t, A_UNEXPECTED, "el cliente manda un certificado que no se le ha pedido");
	if (m[0] != M_FIN)
		return mal(t, A_UNEXPECTED, "se esperaba el Finished del cliente y llega el mensaje %d", m[0]);
	tr_resumen(t, res);
	finished(t, c_hs, res, fin);
	if (mn != 4 + t->hl || t13_distintos(m + 4, fin, t->hl))
		return mal(t, A_DECRYPT, "el Finished del cliente no vale");
	tr_pon(t, m, mn);
	if (hs_limpio(t) < 0)
		return -1;
	clave_trafico(t, &t->rd, t->sec_rd);
	t13_borra(k, sizeof *k);
	return 0;
}

static int servidor(tls13 *t)
{
	struct secretos S;
	int r = servidor_(t, &S);
	t13_borra(&S, sizeof S);
	return r;
}

/* ======================================================================
 * el SERVIDOR con un cliente de TLS 1.2 (RFC 5246; ECDHE_ECDSA con AEAD) */
static int servidor12(tls13 *t, const struct ch *c, const uint8_t *m, size_t mn, struct secretos *S)
{
	static const uint16_t S12[3] = { TLS12_ECDHE_ECDSA_AES_128_GCM_SHA256, TLS12_ECDHE_ECDSA_AES_256_GCM_SHA384,
					 TLS12_ECDHE_ECDSA_CHACHA20_POLY1305 };
	uint16_t suite = 0, grupo = 0;
	size_t i, l, e, x;
	buf b = { 0 };
	struct ks *k = &t->ks[0];
	/* (el pre-master y el maestro, en S: servidor() los borra pase lo que pase) */
	uint8_t *pms = S->ss, *ms = S->sec;
	uint8_t kb[2 * 32 + 2 * 12], res[64], fin[12], skp[4 + 65], sig[80];
	size_t sn, kn, ivn;
	int ch;

	t->version = 0x0303;
	/* RFC 7507: un cliente que vuelve con menos versión de la que sabe */
	if (c->scsv_fallback)
		return mal(t, A_FALLBACK, "TLS_FALLBACK_SCSV: el cliente vuelve con TLS 1.2 pero este servidor sabe TLS 1.3");
	if (!memchr(c->comp.p, 0, c->comp.n))
		return mal(t, A_ILLEGAL, "el cliente no admite «sin compresión»");
	if (!c->hay_sigalgs || !lista_tiene16(c->sigalgs, 0x0403))
		return mal(t, A_HANDSHAKE, "el cliente de TLS 1.2 no acepta ecdsa_secp256r1_sha256");
	if (c->hay_puntos && !memchr(c->puntos.p, 0, c->puntos.n))
		return mal(t, A_HANDSHAKE, "el cliente no admite puntos sin comprimir");
	for (i = 0; i < t->c.n_suites && !suite; i++) {
		uint16_t s12 = t->c.suites[i] == TLS13_AES_128_GCM_SHA256 ? S12[0] : t->c.suites[i] == TLS13_AES_256_GCM_SHA384 ? S12[1] : S12[2];
		if (lista_tiene16(c->suites, s12))
			suite = s12;
	}
	if (!suite)
		return mal(t, A_HANDSHAKE, "ninguna suite de TLS 1.2 en común (aquí solo ECDHE-ECDSA con AES-GCM o ChaCha20-Poly1305)");
	for (i = 0; i < t->c.n_grupos && !grupo; i++)
		if (t->c.grupos[i] != TLS13_X25519MLKEM768 && (!c->hay_grupos || lista_tiene16(c->grupos, t->c.grupos[i])))
			grupo = t->c.grupos[i];
	if (!grupo)
		return mal(t, A_HANDSHAKE, "ninguna curva en común con el cliente de TLS 1.2");
	if (elige_alpn(t, c) < 0)
		return -1;
	memcpy(t->sni, c->sni, sizeof t->sni);
	pon_suite(t, suite);
	t->grupo = grupo;
	memcpy(t->azar_c, c->azar, 32);
	tr_pon(t, m, mn);
	/* el azar del servidor, con el aviso de rebaja (RFC 8446, 4.1.3) */
	if (t13_azar(t->azar_s, 24) < 0 || ks_nueva(k, grupo) < 0)
		return mal(t, A_INTERNAL, "sin azar");
	memcpy(t->azar_s + 24, REBAJA, 7);
	t->azar_s[31] = 1;
	/* ServerHello (sin sesión: no se reanuda) */
	b_u8(&b, M_SH);
	l = b_abre(&b, 3);
	b_u16(&b, 0x0303);
	b_mem(&b, t->azar_s, 32);
	b_u8(&b, 0);
	b_u16(&b, suite);
	b_u8(&b, 0);
	e = b_abre(&b, 2);
	if (c->reneg || c->scsv_reneg) {
		b_u16(&b, E_RENEG);
		b_u16(&b, 1);
		b_u8(&b, 0);
	}
	if (c->ems) {
		b_u16(&b, E_EMS);
		b_u16(&b, 0);
	}
	if (c->hay_puntos) {
		b_u16(&b, E_POINTS);
		b_u16(&b, 2);
		b_u8(&b, 1);
		b_u8(&b, 0);
	}
	if (t->alpn[0]) {
		b_u16(&b, E_ALPN);
		x = b_abre(&b, 2);
		alpn_lista(&b, t->alpn);
		b_cierra(&b, x, 2);
	}
	b_cierra(&b, e, 2);
	if (b.n == e + 2)
		b.n -= 2;		/* sin extensiones */
	b_cierra(&b, l, 3);
	if (manda_hs(t, &b) < 0)
		return -1;
	/* Certificate */
	b_u8(&b, M_CERT);
	l = b_abre(&b, 3);
	x = b_abre(&b, 3);
	for (i = 0; i < t->c.n_cadena; i++) {
		b_u24(&b, (unsigned)t->c.cadena[i].data_len);
		b_mem(&b, t->c.cadena[i].data, t->c.cadena[i].data_len);
	}
	b_cierra(&b, x, 3);
	b_cierra(&b, l, 3);
	if (manda_hs(t, &b) < 0)
		return -1;
	/* ServerKeyExchange: ECParameters (named_curve) y la clave, firmados con los azares */
	skp[0] = 3;
	skp[1] = (uint8_t)(grupo >> 8);
	skp[2] = (uint8_t)grupo;
	skp[3] = (uint8_t)k->pubn;
	memcpy(skp + 4, k->pub, k->pubn);
	{
		uint8_t cont[64 + 4 + 65];
		memcpy(cont, t->azar_c, 32);
		memcpy(cont + 32, t->azar_s, 32);
		memcpy(cont + 64, skp, 4 + k->pubn);
		if (firma_srv(t, cont, 64 + 4 + k->pubn, sig, &sn) < 0)
			return -1;
	}
	b_u8(&b, M_SKE);
	l = b_abre(&b, 3);
	b_mem(&b, skp, 4 + k->pubn);
	b_u16(&b, 0x0403);
	b_u16(&b, (unsigned)sn);
	b_mem(&b, sig, sn);
	b_cierra(&b, l, 3);
	if (manda_hs(t, &b) < 0)
		return -1;
	b_u8(&b, M_SHD);
	b_u24(&b, 0);
	if (manda_hs(t, &b) < 0)
		return -1;
	/* ClientKeyExchange */
	if (hs_lee(t, M_CKE, &m, &mn) < 0)
		return -1;
	{
		rd r = { m + 4, mn - 4, 0 }, p = r_vec(&r, 1);
		size_t ssn;
		if (r.mal || r.n || p.mal)
			return mal(t, A_DECODE, "ClientKeyExchange mal hecho");
		if (grupo == TLS13_X25519) {
			if (p.n != 32 || x25519(k->x, p.p, pms) < 0)
				return mal(t, A_ILLEGAL, "la clave X25519 del cliente no vale");
		} else {
			uint8_t q[65];
			uint32_t bien;
			if (p.n != 65 || p.p[0] != 4)
				return mal(t, A_ILLEGAL, "la clave P-256 del cliente no vale");
			memcpy(q, p.p, 65);
			bien = br_ec_p256_m31.mul(q, 65, k->p, k->pn, BR_EC_secp256r1);
			memcpy(pms, q + 1, 32);
			t13_borra(q, sizeof q);
			if (!bien)
				return mal(t, A_ILLEGAL, "la clave P-256 del cliente no es un punto de la curva");
		}
		ssn = 32;
		tr_pon(t, m, mn);
		/* el secreto maestro (con la RFC 7627 si el cliente la sabe) */
		if (c->ems) {
			tr_resumen(t, res);
			t12_prf(t->h, pms, ssn, "extended master secret", res, t->hl, 0, 0, ms, 48);
		} else
			t12_prf(t->h, pms, ssn, "master secret", t->azar_c, 32, t->azar_s, 32, ms, 48);
		t13_borra(pms, 32);
	}
	ch = suite == TLS12_ECDHE_ECDSA_CHACHA20_POLY1305;
	kn = suite == TLS12_ECDHE_ECDSA_AES_128_GCM_SHA256 ? 16 : 32;
	ivn = ch ? 12 : 4;
	t12_prf(t->h, ms, 48, "key expansion", t->azar_s, 32, t->azar_c, 32, kb, 2 * kn + 2 * ivn);
	pon_clave(&t->rd_pend, ch, kb, kn, kb + 2 * kn, ivn);
	pon_clave(&t->wr_pend, ch, kb + kn, kn, kb + 2 * kn + ivn, ivn);
	t13_borra(kb, sizeof kb);
	t->rd_pend.on = 1;
	if (hs_limpio(t) < 0)
		return -1;
	t->ccs_ok = 1;
	/* [ChangeCipherSpec] y Finished del cliente */
	if (hs_lee(t, M_FIN, &m, &mn) < 0)
		return -1;
	if (!t->rd.on)
		return mal(t, A_UNEXPECTED, "Finished sin ChangeCipherSpec antes");
	tr_resumen(t, res);
	t12_prf(t->h, ms, 48, "client finished", res, t->hl, 0, 0, fin, 12);
	if (mn != 16 || t13_distintos(m + 4, fin, 12))
		return mal(t, A_DECRYPT, "el Finished del cliente no vale");
	tr_pon(t, m, mn);
	if (hs_limpio(t) < 0)
		return -1;
	/* los nuestros */
	if (manda_ccs(t) < 0)
		return -1;
	dir_copia(&t->wr, &t->wr_pend);
	tr_resumen(t, res);
	t12_prf(t->h, ms, 48, "server finished", res, t->hl, 0, 0, fin, 12);
	t13_borra(ms, 48);
	b_u8(&b, M_FIN);
	b_u24(&b, 12);
	b_mem(&b, fin, 12);
	if (manda_hs(t, &b) < 0)
		return -1;
	t13_borra(k, sizeof *k);
	t13_borra(&t->rd_pend, sizeof t->rd_pend);
	t13_borra(&t->wr_pend, sizeof t->wr_pend);
	return 0;
}

/* ======================================================================
 * lo de después del saludo */
static int nueva_clave(tls13 *t, int escribir)
{
	uint8_t *s = escribir ? t->sec_wr : t->sec_rd;
	t13_expand_label(t->h, s, "traffic upd", 0, 0, s, t->hl);
	clave_trafico(t, escribir ? &t->wr : &t->rd, s);
	return 0;
}

int tls13_actualiza(tls13 *t, int pide)
{
	uint8_t m[5] = { M_KU, 0, 0, 1, (uint8_t)(pide ? 1 : 0) };
	if (!t || t->roto || t->version != 0x0304)
		return -1;
	if (manda(t, R_HS, m, 5) < 0)
		return -1;
	return nueva_clave(t, 1);
}

/* un mensaje del saludo después del saludo (KeyUpdate; NewSessionTicket) */
static int post_saludo(tls13 *t)
{
	const uint8_t *m;
	size_t mn;
	int r;
	while ((r = hs_hay(t, &m, &mn)) > 0) {
		if (t->version == 0x0303) {
			/* (TLS 1.2: otra negociación; no) */
			if (m[0] == M_CH) {
				uint8_t a[2] = { 1, A_NO_RENEG };
				if (manda_uno(t, R_ALERT, a, 2) < 0)
					return -1;
				continue;
			}
			return mal(t, A_UNEXPECTED, "el mensaje del saludo %d después del saludo", m[0]);
		}
		if (m[0] == M_KU) {
			if (mn != 5 || m[4] > 1)
				return mal(t, A_ILLEGAL, "KeyUpdate mal hecho");
			if (hs_limpio(t) < 0)
				return -1;
			nueva_clave(t, 0);
			t->kupd++;
			if (m[4] == 1 && tls13_actualiza(t, 0) < 0)
				return -1;
		} else if (m[0] == M_NST && !t->c.servidor) {
			/* (no se reanuda: se tira) */
		} else
			return mal(t, A_UNEXPECTED, "el mensaje del saludo %d después del saludo", m[0]);
	}
	return r;
}

long tls13_lee(tls13 *t, void *b, size_t n)
{
	size_t k;
	if (!t)
		return -1;
	while (t->pos == t->len) {
		if (t->fin_leido)
			return 0;
		if (t->roto)
			return -1;
		if (entra_registro(t) < 0 || post_saludo(t) < 0) {
			if (t->alerta > 0)
				manda_alerta(t, t->alerta);
			t->alerta = -1;
			return -1;
		}
	}
	k = t->len - t->pos;
	if (k > n)
		k = n;
	memcpy(b, t->pt + t->pos, k);
	t->pos += k;
	return (long)k;
}

long tls13_escribe(tls13 *t, const void *b, size_t n)
{
	const uint8_t *p = b;
	size_t q = n;
	if (!t || t->roto)
		return -1;
	while (q) {
		size_t k = q > MAXREG ? MAXREG : q;
		/* AES-GCM: otra clave antes de 2^24,5 registros (5.5) */
		if (t->version == 0x0304 && t->wr.seq >= (1ULL << 24) && tls13_actualiza(t, 0) < 0)
			return -1;
		if (manda_uno(t, R_APP, p, k) < 0)
			return -1;
		p += k;
		q -= k;
	}
	return (long)n;
}

/* liberar una conexión: antes, borrar las claves (las de tráfico, las de AES
 * o ChaCha, las de intercambio, ML-KEM incluida) y lo que se ha leído */
static void libera(tls13 *t)
{
	if (t->hs) {
		t13_borra(t->hs, t->hcap);
		free(t->hs);
	}
	t13_borra(t, sizeof *t);
	free(t);
}

void tls13_cierra(tls13 *t)
{
	if (!t)
		return;
	if (!t->roto) {
		uint8_t a[2] = { 1, A_CLOSE };
		manda_uno(t, R_ALERT, a, 2);
	}
	libera(t);
}

const char *tls13_error(const tls13 *t)
{
	return t ? t->err : "";
}

void tls13_info_de(const tls13 *t, tls13_info *i)
{
	memset(i, 0, sizeof *i);
	i->version = t->version;
	i->suite = t->suite;
	i->grupo = t->grupo;
	i->hrr = t->hrr;
	i->actualizaciones = t->kupd;
	memcpy(i->alpn, t->alpn, sizeof i->alpn);
	memcpy(i->sni, t->sni, sizeof i->sni);
}

tls13 *tls13_abre(int fd, const tls13_conf *c, char *err, size_t nerr)
{
	tls13 *t = calloc(1, sizeof *t);
	size_t i;
	int r;
	if (err && nerr)
		err[0] = 0;
	if (!t) {
		if (err)
			snprintf(err, nerr, "sin memoria");
		return 0;
	}
	t->c = *c;
	t->fd = fd;
	if (!t->c.grupos || !t->c.n_grupos) {
		t->c.grupos = GRUPOS_DEF;
		t->c.n_grupos = 3;
	}
	if (!t->c.suites || !t->c.n_suites) {
		t->c.suites = SUITES_DEF;
		t->c.n_suites = 3;
	}
	for (i = 0; i < t->c.n_grupos; i++)
		if (!grupo_conocido(t->c.grupos[i]))
			mal(t, A_INTERNAL, "el grupo %04x no se sabe", t->c.grupos[i]);
	for (i = 0; i < t->c.n_suites; i++)
		if (t->c.suites[i] < 0x1301 || t->c.suites[i] > 0x1303)
			mal(t, A_INTERNAL, "la suite %04x no se sabe", t->c.suites[i]);
	if (c->servidor && (!c->cadena || !c->n_cadena || !c->clave || c->clave->curve != BR_EC_secp256r1))
		mal(t, A_INTERNAL, "el servidor necesita su certificado y una clave P-256");
	br_sha256_init(&t->tr256);
	br_sha384_init(&t->tr384);
	t->h = &br_sha256_vtable;
	t->hl = 32;
	if (t->roto) {
		t->alerta = -1;
		r = -1;
	} else
		r = c->servidor ? servidor(t) : cliente(t);
	if (r < 0) {
		if (t->alerta > 0)
			manda_alerta(t, t->alerta);
		if (err)
			snprintf(err, nerr, "%s", t->err[0] ? t->err : "no se sabe qué ha fallado");
		libera(t);
		return 0;
	}
	if (!t->version)
		t->version = 0x0304;
	t->hs_hecho = 1;
	return t;
}

/* ======================================================================
 * la prueba de lo de dentro: 0 bien; si no, el número de lo que falla */
static int hex_igual(const uint8_t *p, const char *h)
{
	size_t i;
	for (i = 0; h[2 * i]; i++) {
		unsigned v;
		sscanf(h + 2 * i, "%2x", &v);
		if (p[i] != v)
			return 0;
	}
	return 1;
}

int tls13_prueba(void)
{
	uint8_t ikm[22], salt[13], info[10], prk[32], okm[42], ss1[64], ss2[64];
	size_t i, n1 = 0, n2 = 0;
	tls13 *t = calloc(1, sizeof *t);
	struct ks *c, *s;
	uint16_t g[3] = { TLS13_X25519MLKEM768, TLS13_X25519, TLS13_SECP256R1 };
	int r = 0, k;
	if (!t)
		return 99;
	c = &t->ks[0];
	s = &t->ks[1];
	/* HKDF, el caso 1 de la RFC 5869 (A.1) */
	memset(ikm, 0x0b, sizeof ikm);
	for (i = 0; i < 13; i++)
		salt[i] = (uint8_t)i;
	for (i = 0; i < 10; i++)
		info[i] = (uint8_t)(0xf0 + i);
	t13_extract(&br_sha256_vtable, salt, 13, ikm, 22, prk);
	t13_expand(&br_sha256_vtable, prk, 32, info, 10, okm, 42);
	if (!hex_igual(prk, "077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5") ||
	    !hex_igual(okm, "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865"))
		r = 1;
	/* los tres grupos: el cliente y el servidor llegan al mismo secreto */
	for (k = 0; k < 3 && !r; k++) {
		if (ks_nueva(c, g[k]) < 0 || ks_servidor(t, g[k], c->pub, c->pubn, s, ss1, &n1) < 0 ||
		    ks_cliente(t, c, s->pub, s->pubn, ss2, &n2) < 0 || n1 != n2 || memcmp(ss1, ss2, n1) ||
		    n1 != (g[k] == TLS13_X25519MLKEM768 ? 64u : 32u) || s->pubn != (g[k] == TLS13_X25519MLKEM768 ? (size_t)HYB_S : g[k] == TLS13_X25519 ? 32u : 65u))
			r = 2 + k;
	}
	/* el híbrido: una clave ML-KEM con un coeficiente >= q, fuera; y longitudes que no son */
	if (!r) {
		ks_nueva(c, TLS13_X25519MLKEM768);
		c->pub[0] = 0xFF;
		c->pub[1] |= 0x0F;		/* el primer coeficiente, 4095 */
		t->err[0] = 0;
		if (ks_servidor(t, TLS13_X25519MLKEM768, c->pub, c->pubn, s, ss1, &n1) == 0 || t->alerta != A_ILLEGAL)
			r = 5;
		t->err[0] = 0;
		ks_nueva(c, TLS13_X25519MLKEM768);
		if (ks_servidor(t, TLS13_X25519MLKEM768, c->pub, c->pubn - 1, s, ss1, &n1) == 0)
			r = 6;
		t->err[0] = 0;
		if (ks_cliente(t, c, c->pub, HYB_S + 1, ss1, &n1) == 0)
			r = 7;
		/* X25519 con un punto de orden bajo (el 0): secreto de ceros, fuera */
		t->err[0] = 0;
		memset(ss2, 0, 32);
		if (ks_servidor(t, TLS13_X25519, ss2, 32, s, ss1, &n1) == 0)
			r = 8;
	}
	free(t);
	return r;
}
