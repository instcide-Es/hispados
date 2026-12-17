/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo64/programas/seguridad/tls13/tls13.h - el TLS 1.3 de Hispa-64
 * (RFC 8446), con el grupo híbrido poscuántico X25519MLKEM768 (0x11EC,
 * draft-ietf-tls-ecdhe-mlkem) por omisión. Cliente y servidor; el servidor
 * atiende también TLS 1.2 (RFC 5246, solo ECDHE con AEAD) si se le deja.
 *
 * Escrito desde las RFC. Lo de debajo (AES-GCM, ChaCha20-Poly1305, SHA-2,
 * HMAC, X25519, P-256, ECDSA, RSA y X.509) es BearSSL 0.6 (terceros/bearssl,
 * MIT); ML-KEM-768 es el de Hispa (castel/nucleo32/ssh/mlkem768.c, FIPS 203).
 *
 * Uso (todo bloqueante, sobre un descriptor ya conectado):
 *	tls13_conf c = { 0 };  c.nombre = "ejemplo.es"; c.anclas = ...;
 *	char e[200];  tls13 *t = tls13_abre(fd, &c, e, sizeof e);
 *	tls13_escribe(t, "GET / ...", n);  tls13_lee(t, buf, sizeof buf);
 *	tls13_cierra(t);   (manda close_notify; el descriptor no lo cierra)
 */
#ifndef TLS13_H
#define TLS13_H
#include <stddef.h>
#include <stdint.h>
#include "bearssl.h"

/* los grupos (NamedGroup) */
#define TLS13_X25519MLKEM768 0x11EC
#define TLS13_X25519 0x001D
#define TLS13_SECP256R1 0x0017
/* las suites de TLS 1.3 */
#define TLS13_AES_128_GCM_SHA256 0x1301
#define TLS13_AES_256_GCM_SHA384 0x1302
#define TLS13_CHACHA20_POLY1305_SHA256 0x1303
/* y las de TLS 1.2 que atiende el servidor (ECDHE_ECDSA con AEAD) */
#define TLS12_ECDHE_ECDSA_AES_128_GCM_SHA256 0xC02B
#define TLS12_ECDHE_ECDSA_AES_256_GCM_SHA384 0xC02C
#define TLS12_ECDHE_ECDSA_CHACHA20_POLY1305 0xCCA9

typedef struct tls13_conf {
	int servidor;			/* 0 cliente, 1 servidor */
	/* --- cliente --- */
	const char *nombre;		/* el nombre del servidor: SNI y el del certificado */
	const br_x509_trust_anchor *anclas;
	size_t n_anclas;
	int no_verifica;		/* 1: no mira el certificado (solo para pruebas) */
	int n_ks;			/* cuántos de los primeros grupos llevan key_share (0 = 1) */
	/* --- los dos --- */
	const uint16_t *grupos;		/* por orden de preferencia; NULL: híbrido, X25519, P-256 */
	size_t n_grupos;
	const uint16_t *suites;		/* NULL: AES-128-GCM, AES-256-GCM, ChaCha20 */
	size_t n_suites;
	const char *alpn;		/* "h2,http/1.1" o NULL */
	/* --- servidor --- */
	const br_x509_certificate *cadena;	/* el certificado y los intermedios */
	size_t n_cadena;
	const br_ec_private_key *clave;		/* P-256 (ECDSA) */
	int tls12;			/* 1: atiende también a los clientes de TLS 1.2 */
	/* la E/S (si no se da: read y write del descriptor) */
	long (*leer)(void *ctx, void *b, size_t n);
	long (*escribir)(void *ctx, const void *b, size_t n);
	void *io;
} tls13_conf;

typedef struct tls13 tls13;

typedef struct tls13_info {
	int version;			/* 0x0304 o 0x0303 */
	uint16_t suite, grupo;
	int hrr;			/* 1 si hubo HelloRetryRequest */
	char alpn[32];
	char sni[256];			/* (servidor) el nombre que pidió el cliente */
	unsigned long actualizaciones;	/* KeyUpdate recibidos */
} tls13_info;

/* el saludo entero; NULL si no (y el porqué en err) */
tls13 *tls13_abre(int fd, const tls13_conf *c, char *err, size_t nerr);
/* lee lo que haya (hasta n); 0 al acabar el otro bien (close_notify); -1 error */
long tls13_lee(tls13 *t, void *b, size_t n);
/* escribe todo; n o -1 */
long tls13_escribe(tls13 *t, const void *b, size_t n);
/* KeyUpdate: cambia la clave de escribir (y, con pide, que el otro cambie la suya) */
int tls13_actualiza(tls13 *t, int pide);
/* close_notify y libera (no cierra el descriptor) */
void tls13_cierra(tls13 *t);
const char *tls13_error(const tls13 *t);
void tls13_info_de(const tls13 *t, tls13_info *i);
const char *tls13_nombre_grupo(uint16_t g);
const char *tls13_nombre_suite(uint16_t s);

/* ayudas: leer PEM (las autoridades, la cadena del servidor y su clave EC) */
int tls13_anclas_pem(const char *ruta, br_x509_trust_anchor **a, size_t *n);
int tls13_cadena_pem(const char *ruta, br_x509_certificate **c, size_t *n);
int tls13_clave_pem(const char *ruta, br_ec_private_key *k);	/* P-256 */
/* la prueba de lo de dentro (HKDF de la RFC 5869, el híbrido, RSA-PSS...): 0 bien */
int tls13_prueba(void);
#endif
