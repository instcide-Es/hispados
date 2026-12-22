/* cripto.h - SMB.BIN, el cliente de las unidades de red de Hispa-Pentium: la
 * criptografía que piden NTLMv2 y SMB2/3 y que no trae el sistema.
 *
 * Escrito aquí, a partir de las normas públicas (nada copiado ni traducido
 * de otro programa):
 *   MD4            RFC 1320 (para NTOWFv2: [MS-NLMP] 3.3.2)
 *   MD5, HMAC-MD5  RFC 1321, RFC 2104 ([MS-NLMP] 3.3.2, 3.4.4)
 *   RC4            el de [MS-NLMP] 3.4 (el «KEY_EXCH» y la firma de NTLM)
 *   AES-CMAC       RFC 4493 (la firma de SMB 3.x: [MS-SMB2] 3.1.4.1)
 *   AES-CCM        RFC 3610 / NIST SP 800-38C (el cifrado de SMB 3.x)
 *   AES-GCM        NIST SP 800-38D (el cifrado de SMB 3.1.1)
 *   KDF            NIST SP 800-108, modo contador con HMAC-SHA256
 *                  ([MS-SMB2] 3.1.4.2)
 * Lo de debajo, del sistema: AES (la tabla de BearSSL 0.6, aes_big_*),
 * GHASH (ghash_ctmul32), SHA-256, SHA-512 y HMAC de BearSSL
 * (terceros/bearssl, licencia MIT; los mismos fuentes que usa TLS.BIN).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_SMB_CRIPTO_H
#define HISPA_SMB_CRIPTO_H
#include <stddef.h>
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

void md4(const void *d, size_t n, u8 r[16]);
void md5(const void *d, size_t n, u8 r[16]);
/* HMAC-MD5 de varios trozos seguidos (hasta 4; los que sobran, nulos) */
void hmac_md5(const u8 *clave, size_t nc, const void *d1, size_t n1, const void *d2, size_t n2,
	      const void *d3, size_t n3, u8 r[16]);

typedef struct { u8 s[256]; u8 i, j; } rc4_ctx;
void rc4_inicia(rc4_ctx *c, const u8 *clave, size_t n);
void rc4(rc4_ctx *c, u8 *d, size_t n);

void sha256(const void *d, size_t n, u8 r[32]);
void hmac_sha256(const u8 *clave, size_t nc, const void *d1, size_t n1, const void *d2, size_t n2, u8 r[32]);
/* SHA-512 de a y b seguidos (la cadena de la «preautenticación» de 3.1.1) */
void sha512_dos(const void *a, size_t na, const void *b, size_t nb, u8 r[64]);

/* AES-128: la clave, ya preparada */
typedef struct { u32 sk[60]; unsigned vueltas; } aes_clave;
void aes_prepara(aes_clave *k, const u8 clave[16]);
void aes_bloque(const aes_clave *k, u8 b[16]);

void aes_cmac(const u8 clave[16], const void *d, size_t n, u8 r[16]);

/* AES-128-CCM: nonce de 7 a 13 octetos, marca de m octetos (4..16, par).
 * cifra: en su sitio; abre: 0 si la marca vale (y entonces descifra) */
void ccm_cifra(const u8 clave[16], const u8 *nonce, size_t nn, const void *aad, size_t na,
	       u8 *d, size_t n, u8 *marca, size_t m);
int ccm_abre(const u8 clave[16], const u8 *nonce, size_t nn, const void *aad, size_t na,
	     u8 *d, size_t n, const u8 *marca, size_t m);
/* AES-128-GCM con nonce de 12 octetos y marca de 16 */
void gcm_cifra(const u8 clave[16], const u8 nonce[12], const void *aad, size_t na, u8 *d, size_t n, u8 marca[16]);
int gcm_abre(const u8 clave[16], const u8 nonce[12], const void *aad, size_t na, u8 *d, size_t n, const u8 marca[16]);

/* SP800-108 con HMAC-SHA256, r = 32, L = 128: la «SMB3KDF». Etiqueta y
 * contexto con su largo (en SMB llevan el 0 del final dentro) */
void kdf_smb3(const u8 clave[16], const void *etiqueta, size_t ne, const void *contexto, size_t nx, u8 r[16]);

/* (SM-19) El pozo propio de SMB.BIN: lo que saca depende de lo que dé el
 * núcleo (su pozo, la llamada 210), del contador de ciclos y de los tics,
 * pero TAMBIÉN de todo lo que se le haya echado antes (lo que manda cada
 * servidor: su respuesta al NEGOTIATE, su reto de NTLM) y de un contador
 * que no vuelve atrás: aunque el azar del núcleo fuera flojo (el primer
 * arranque, sin semilla, sin TSC) o se repitiera, dos conexiones no sacan
 * lo mismo.
 *   remover: estado = SHA-256(0x03 | estado | d)
 *   sacar, por cada 32 octetos: cuenta++;
 *     h = SHA-256("Hispa-SMB azar" | estado | nucleo[32] | ciclos | tics | cuenta)
 *     salen SHA-256(0x01 | h); estado = SHA-256(0x02 | h)
 *   (los números, en 4 octetos, el bajo primero; lo que ya ha salido no se
 *   puede volver a sacar del estado de después) */
struct pozo_smb { u8 estado[32]; u32 cuenta; };
void pozo_remueve(struct pozo_smb *p, const void *d, size_t n);
void pozo_saca(struct pozo_smb *p, const u8 nucleo[32], u32 ciclos, u32 tics, u8 *d, size_t n);

/* compara n octetos sin que el tiempo dependa de dónde difieren: 0 si son iguales */
int iguales_ct(const void *a, const void *b, size_t n);
/* borra de verdad (que el compilador no se lo salte) */
void borra(void *d, size_t n);
#endif
