/* ntlm.h - SMB.BIN: NTLMv2 ([MS-NLMP]) dentro de SPNEGO ([MS-SPNG], RFC
 * 4178, con la DER de X.690). Solo NTLMv2 con «extended session security»:
 * nunca LM ni NTLMv1 (no se calculan). Con MIC, KEY_EXCH y mechListMIC.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_SMB_NTLM_H
#define HISPA_SMB_NTLM_H
#include "cripto.h"

/* las banderas de NEGOTIATE ([MS-NLMP] 2.2.2.5) */
#define NTLM_UNICODE 0x00000001u
#define NTLM_REQUEST_TARGET 0x00000004u
#define NTLM_SIGN 0x00000010u
#define NTLM_NTLM 0x00000200u
#define NTLM_ANONYMOUS 0x00000800u
#define NTLM_ALWAYS_SIGN 0x00008000u
#define NTLM_ESS 0x00080000u
#define NTLM_TARGET_INFO 0x00800000u
#define NTLM_VERSION 0x02000000u
#define NTLM_128 0x20000000u
#define NTLM_KEY_EXCH 0x40000000u
#define NTLM_56 0x80000000u

/* los errores */
#define NTLM_MAL_RETO (-1)		/* el CHALLENGE no se entiende */
#define NTLM_SIN_V2 (-2)		/* el servidor no da lo de NTLMv2 (sin información del destino) */
#define NTLM_NO_CABE (-3)
#define NTLM_MAL_SPNEGO (-4)		/* la respuesta SPNEGO no se entiende */
#define NTLM_RECHAZO (-5)		/* SPNEGO: «reject» */
#define NTLM_MAL_MIC (-6)		/* el mechListMIC del servidor no vale */
#define NTLM_RETO_GRANDE (-7)		/* el reto trae más información del destino (AV_PAIR) de la que cabe */

/* los topes de lo que da quien llama, en letras de la 437 (más: NTLM_NO_CABE;
 * nada se recorta). De ellos salen las cuentas de los búferes de ntlm.c */
#define NTLM_MAX_CLAVE 256
#define NTLM_MAX_USUARIO 128
#define NTLM_MAX_DOMINIO 64
#define NTLM_MAX_ESTACION 32
#define NTLM_MAX_SPN 100
/* lo más que mide el token de spnego_autentica (las cuentas, en ntlm.c) */
#define NTLM_TOPE_TOKEN 2060

struct ntlm {
	u32 banderas;
	u8 neg[48];
	u32 n_neg;
	u8 reto[2048];
	u32 n_reto;
	u8 clave[16];			/* la ExportedSessionKey (la «SessionKey» de SMB2) */
	int con_clave;			/* 0: anónimo (sin clave de sesión) */
	int anonimo;
	char servidor[64];		/* lo que dice el reto (el nombre NetBIOS del servidor), en la 437 */
	char dominio[64];
};

/* lo que se pide para el azar */
typedef void (*ntlm_azar)(u8 *d, u32 n);

/* MD4 de la contraseña en UTF-16LE. 0, o NTLM_NO_CABE (más de NTLM_MAX_CLAVE letras) */
int ntlm_hash_nt(const char *clave437, u32 n, u8 hash[16]);
/* 0, o NTLM_NO_CABE */
int ntlm_ntowfv2(const u8 hash[16], const char *usuario437, const char *dominio437, u8 r[16]);
void ntlm_respuesta_v2(const u8 ntowf[16], const u8 reto[8], const u8 *temp, u32 n, u8 prueba[16], u8 base[16]);
void ntlm_lmv2(const u8 ntowf[16], const u8 reto[8], const u8 cc[8], u8 r[24]);

/* el primer token (SPNEGO NegTokenInit con el NEGOTIATE): da su largo */
int spnego_inicio(struct ntlm *n, u8 *d, u32 cabe);
/* con lo que ha contestado el servidor (SPNEGO NegTokenResp con el
 * CHALLENGE), el segundo token. hora: la de ahora en FILETIME (por si el
 * servidor no da la suya). Usuario vacío: anónimo. cabe: con
 * NTLM_TOPE_TOKEN cabe siempre. Si el reto trae más AV_PAIR de los que
 * caben con lo que añade el cliente, NTLM_RETO_GRANDE */
int spnego_autentica(struct ntlm *n, const u8 *resp, u32 nr, const char *usuario437, const char *dominio437,
		     const u8 hash[16], const char *estacion437, const char *spn437, u64 hora, ntlm_azar azar,
		     u8 *d, u32 cabe);
/* la última respuesta SPNEGO del servidor (accept-completed): 0 si vale
 * (y, si trae mechListMIC, que es bueno) */
int spnego_final(struct ntlm *n, const u8 *resp, u32 nr);
void ntlm_olvida(struct ntlm *n);
#endif
