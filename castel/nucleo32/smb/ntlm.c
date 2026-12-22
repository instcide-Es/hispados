/* ntlm.c - SMB.BIN: NTLMv2 de cliente ([MS-NLMP] 2.2.1, 2.2.2, 3.1.5,
 * 3.3.2, 3.4.4.2, 3.4.5) dentro de SPNEGO ([MS-SPNG] 3.1.5, RFC 4178; la
 * DER de X.690 8.1). Todo lo que llega del servidor se mira con sus límites
 * antes de usarlo. Nunca LM ni NTLMv1: aquí no están.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ntlm.h"
#include "nombres.h"

void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
void *memmove(void *, const void *, size_t);
int memcmp(const void *, const void *, size_t);
size_t strlen(const char *);

static const u8 OID_NTLM[12] = { 0x06, 0x0a, 0x2b, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x02, 0x0a };
static const u8 OID_SPNEGO[8] = { 0x06, 0x06, 0x2b, 0x06, 0x01, 0x05, 0x05, 0x02 };
/* la lista de mecanismos tal cual va (la firma el mechListMIC) */
static const u8 MECHS[14] = { 0x30, 0x0c, 0x06, 0x0a, 0x2b, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x02, 0x02, 0x0a };

static u16 le16(const u8 *p) { return (u16)(p[0] | p[1] << 8); }
static u32 le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static void pon16(u8 *p, u32 v) { p[0] = (u8)v, p[1] = (u8)(v >> 8); }
static void pon32(u8 *p, u32 v) { p[0] = (u8)v, p[1] = (u8)(v >> 8), p[2] = (u8)(v >> 16), p[3] = (u8)(v >> 24); }

/* ------------------------------------------------------------------ */
/*  Los búferes de este archivo y sus cuentas (SM-6)                   */
/* ------------------------------------------------------------------ */
/* Regla: ningún búfer se llena «hasta el tope menos algo» para añadir
 * luego. Antes de escribir se sabe cuánto se va a escribir y se compara
 * con lo que mide el búfer; si no cabe, se rechaza (NTLM_RETO_GRANDE lo
 * del servidor, NTLM_NO_CABE lo de quien llama). Nada se recorta. Cada
 * letra de la 437 son 2 octetos en UTF-16 (de_437 da un u16).
 *
 * av[TOPE_AV = 1.400], los AV_PAIR que van en la respuesta:
 *     los del servidor (sin su final ni los que pone el cliente)   nav
 *   + MsvAvFlags, si el servidor dio la hora                       4 + 4
 *   + MsvAvTargetName, si hay SPN                 4 + 2 * letras del SPN
 *   + MsvAvEOL                                                     4
 *   Se comprueba dos veces: cada AV del servidor contra TOPE_AV al
 *   copiarlo, y la suma entera (cabe_av) antes de añadir lo del cliente.
 *   Lo más que añade el cliente: 8 + 4 + 2 * 100 + 4 = 216.
 * temp[TOPE_TEMP = 28 + 1.400 + 4 = 1.432]: 28 de cabecera, av, 4 ceros.
 * msg[TOPE_MSG = 2.024], el AUTHENTICATE:
 *     88 la parte fija (con la versión y el MIC)
 *   + 128 el dominio (64 letras) + 256 el usuario (128) + 64 el equipo (32)
 *   + 24 la respuesta LMv2
 *   + 16 + 1.432 la respuesta NTLMv2 (NTProofStr y temp)
 *   + 16 la clave de sesión cifrada
 *   = 88 + 448 + 24 + 1.448 + 16 = 2.024
 * El token SPNEGO que sale (NTLM_TOPE_TOKEN = 2.060): 2.024 + 4 (OCTET
 *   STRING) + 4 ([2]) + 20 (mechListMIC) + 4 (SEQUENCE) + 4 ([1]).
 * Los demás:
 *   ntlm_hash_nt u[512]: 2 * 256 letras de contraseña (más: NTLM_NO_CABE).
 *   ntlm_ntowfv2 u[384]: 2 * (128 de usuario + 64 de dominio).
 *   clave_de b[16 + 60]: la clave y la frase más larga, de 58 letras y
 *     su cero (59; se comprueba).
 *   spnego_inicio: 40 de NEGOTIATE + 34 de SPNEGO = 74 (pide 120).
 *   n->neg[48]: 40. n->reto[2.048]: el CHALLENGE, que se rechaza si mide
 *     más. n->servidor[64] y n->dominio[64]: utf16_a_437 con su tope. */
#define TOPE_AV 1400
#define TOPE_TEMP (28 + TOPE_AV + 4)
#define TOPE_MSG (88 + 2 * NTLM_MAX_DOMINIO + 2 * NTLM_MAX_USUARIO + 2 * NTLM_MAX_ESTACION + 24 + 16 + TOPE_TEMP + 16)
_Static_assert(TOPE_MSG == 2024, "las cuentas de msg[]");
_Static_assert(TOPE_MSG + 36 == NTLM_TOPE_TOKEN, "las cuentas del token");
_Static_assert(8 + 4 + 2 * NTLM_MAX_SPN + 4 < TOPE_AV, "lo del cliente cabe en av[]");
_Static_assert(TOPE_TEMP <= 0xFFFF - 16, "la respuesta NT cabe en su campo de 16 bits");

static u32 letras(const char *t)
{
	return t ? (u32)strlen(t) : 0;
}

/* ------------------------------------------------------------------ */
/*  Las cuentas de NTLMv2 ([MS-NLMP] 3.3.2)                            */
/* ------------------------------------------------------------------ */
int ntlm_hash_nt(const char *clave, u32 n, u8 hash[16])
{
	u8 u[2 * NTLM_MAX_CLAVE];
	u32 i, k = 0;

	if (n > NTLM_MAX_CLAVE) {	/* (no se recorta: saldría el resumen de otra contraseña) */
		memset(hash, 0, 16);
		return NTLM_NO_CABE;
	}
	for (i = 0; i < n; i++) {
		u16 c = de_437((u8)clave[i]);
		u[k++] = (u8)c, u[k++] = (u8)(c >> 8);
	}
	md4(u, k, hash);
	borra(u, sizeof u);
	return 0;
}

/* NTOWFv2 = HMAC_MD5(MD4(contraseña), MAYÚSCULAS(usuario) . dominio), en UTF-16LE */
int ntlm_ntowfv2(const u8 hash[16], const char *usuario, const char *dominio, u8 r[16])
{
	u8 u[2 * (NTLM_MAX_USUARIO + NTLM_MAX_DOMINIO)];
	u32 k = 0;

	if (letras(usuario) > NTLM_MAX_USUARIO || letras(dominio) > NTLM_MAX_DOMINIO) {
		memset(r, 0, 16);
		return NTLM_NO_CABE;
	}
	while (*usuario) {
		u16 c = mayus_utf16(de_437((u8)*usuario++));
		u[k++] = (u8)c, u[k++] = (u8)(c >> 8);
	}
	while (*dominio) {
		u16 c = de_437((u8)*dominio++);
		u[k++] = (u8)c, u[k++] = (u8)(c >> 8);
	}
	hmac_md5(hash, 16, u, k, 0, 0, 0, 0, r);
	borra(u, sizeof u);
	return 0;
}

void ntlm_respuesta_v2(const u8 ntowf[16], const u8 reto[8], const u8 *temp, u32 n, u8 prueba[16], u8 base[16])
{
	hmac_md5(ntowf, 16, reto, 8, temp, n, 0, 0, prueba);
	hmac_md5(ntowf, 16, prueba, 16, 0, 0, 0, 0, base);
}

void ntlm_lmv2(const u8 ntowf[16], const u8 reto[8], const u8 cc[8], u8 r[24])
{
	hmac_md5(ntowf, 16, reto, 8, cc, 8, 0, 0, r);
	memcpy(r + 16, cc, 8);
}

/* ------------------------------------------------------------------ */
/*  La DER mínima de SPNEGO                                            */
/* ------------------------------------------------------------------ */
/* lee una TLV de [p, fin): su etiqueta, dónde empieza lo de dentro y su
 * largo; da por dónde sigue, o 0 si no se entiende o se sale */
static const u8 *der(const u8 *p, const u8 *fin, u8 *etq, const u8 **dentro, u32 *n)
{
	u32 l, k;

	if (!p || p >= fin || fin - p < 2)
		return 0;
	*etq = *p++;
	l = *p++;
	if (l & 0x80) {
		k = l & 0x7f;
		if (k == 0 || k > 3 || (u32)(fin - p) < k)
			return 0;
		l = 0;
		while (k--)
			l = l << 8 | *p++;
	}
	if (l > (u32)(fin - p))
		return 0;
	*dentro = p;
	*n = l;
	return p + l;
}

/* escribe etiqueta y largo de algo de n octetos: da cuántos ocupan */
static u32 cabeza(u8 *d, u8 etq, u32 n)
{
	d[0] = etq;
	if (n < 0x80) {
		d[1] = (u8)n;
		return 2;
	}
	if (n < 0x100) {
		d[1] = 0x81, d[2] = (u8)n;
		return 3;
	}
	d[1] = 0x82, d[2] = (u8)(n >> 8), d[3] = (u8)n;
	return 4;
}

/* envuelve lo que hay en d[0..n) con etq: lo mueve detrás de la cabeza */
static u32 envuelve(u8 *d, u32 cabe, u8 etq, u32 n)
{
	u8 c[4];
	u32 k = cabeza(c, etq, n);

	if (n + k > cabe)
		return 0;
	memmove(d + k, d, n);
	memcpy(d, c, k);
	return n + k;
}

/* ------------------------------------------------------------------ */
/*  NEGOTIATE                                                          */
/* ------------------------------------------------------------------ */
static void version(u8 *d)
{
	/* 10.0, «compilación» 0, NTLMSSP_REVISION_W2K3 (15) */
	d[0] = 10, d[1] = 0, d[2] = 0, d[3] = 0, d[4] = d[5] = d[6] = 0, d[7] = 15;
}

int spnego_inicio(struct ntlm *n, u8 *d, u32 cabe)
{
	u8 *m = n->neg;
	u32 k, l;

	memset(m, 0, 40);
	memcpy(m, "NTLMSSP", 8);
	pon32(m + 8, 1);
	n->banderas = NTLM_UNICODE | NTLM_REQUEST_TARGET | NTLM_SIGN | NTLM_NTLM | NTLM_ALWAYS_SIGN | NTLM_ESS |
		      NTLM_VERSION | NTLM_128 | NTLM_KEY_EXCH | NTLM_56;
	pon32(m + 12, n->banderas);
	/* DomainNameFields y WorkstationFields, vacíos (con el sitio al final) */
	pon32(m + 20, 40);
	pon32(m + 28, 40);
	version(m + 32);
	n->n_neg = 40;
	if (cabe < 120)
		return NTLM_NO_CABE;
	/* [2] mechToken OCTET STRING */
	memcpy(d, m, 40);
	l = envuelve(d, cabe, 0x04, 40);
	l = envuelve(d, cabe, 0xa2, l);
	/* [0] mechTypes, delante */
	memmove(d + 16, d, l);
	d[0] = 0xa0, d[1] = 14;
	memcpy(d + 2, MECHS, 14);
	l += 16;
	l = envuelve(d, cabe, 0x30, l);
	l = envuelve(d, cabe, 0xa0, l);
	memmove(d + 8, d, l);
	memcpy(d, OID_SPNEGO, 8);
	l += 8;
	k = envuelve(d, cabe, 0x60, l);
	return k ? (int)k : NTLM_NO_CABE;
}

/* ------------------------------------------------------------------ */
/*  La respuesta SPNEGO del servidor                                   */
/* ------------------------------------------------------------------ */
struct resp_spnego {
	int estado;			/* -1: no viene */
	const u8 *token, *mic;
	u32 n_token, n_mic;
	int mech_ntlm;			/* supportedMech es NTLMSSP (o no viene) */
};

static int lee_resp(const u8 *p, u32 n, struct resp_spnego *r)
{
	const u8 *fin = p + n, *d, *e, *x;
	u8 t, t2;
	u32 l, l2;

	memset(r, 0, sizeof *r);
	r->estado = -1;
	r->mech_ntlm = 1;
	if (!der(p, fin, &t, &d, &l) || t != 0xa1)
		return NTLM_MAL_SPNEGO;
	if (!der(d, d + l, &t, &d, &l) || t != 0x30)
		return NTLM_MAL_SPNEGO;
	e = d + l;
	while (d < e) {
		d = der(d, e, &t, &x, &l);
		if (!d)
			return NTLM_MAL_SPNEGO;
		if (!der(x, x + l, &t2, &x, &l2))
			return NTLM_MAL_SPNEGO;
		switch (t) {
		case 0xa0:
			if (t2 != 0x0a || l2 != 1)
				return NTLM_MAL_SPNEGO;
			r->estado = x[0];
			break;
		case 0xa1:
			if (t2 != 0x06 || l2 != 10 || memcmp(x, OID_NTLM + 2, 10))
				r->mech_ntlm = 0;
			break;
		case 0xa2:
			if (t2 != 0x04)
				return NTLM_MAL_SPNEGO;
			r->token = x, r->n_token = l2;
			break;
		case 0xa3:
			if (t2 != 0x04)
				return NTLM_MAL_SPNEGO;
			r->mic = x, r->n_mic = l2;
			break;
		}
	}
	if (r->estado == 2)
		return NTLM_RECHAZO;
	return r->mech_ntlm ? 0 : NTLM_MAL_SPNEGO;
}

/* un campo (largo, largo máximo, desplazamiento) de un mensaje de n octetos */
static int campo(const u8 *m, u32 n, u32 donde, const u8 **p, u32 *l)
{
	u32 largo, desp;

	if (donde + 8 > n)
		return -1;
	largo = le16(m + donde);
	desp = le32(m + donde + 4);
	if (desp > n || largo > n - desp)
		return -1;
	*p = m + desp;
	*l = largo;
	return 0;
}

/* las claves de la firma de NTLM ([MS-NLMP] 3.4.5.2 y 3.4.5.3) */
static void clave_de(const u8 sesion[16], const char *magia, u8 r[16])
{
	u8 b[16 + 60];
	u32 n = (u32)strlen(magia) + 1;

	if (n > sizeof b - 16) {	/* (las cuatro frases de abajo miden 59 con su cero) */
		memset(r, 0, 16);
		return;
	}
	memcpy(b, sesion, 16);
	memcpy(b + 16, magia, n);
	md5(b, 16 + n, r);
	borra(b, sizeof b);
}

/* la firma NTLM con «extended session security» ([MS-NLMP] 3.4.4.2) de un
 * mensaje, con el número de serie 0 (la de mechListMIC) */
static void firma_ntlm(const struct ntlm *n, int del_cliente, const u8 *m, u32 l, u8 r[16])
{
	u8 kf[16], ks[16], h[16], serie[4] = { 0, 0, 0, 0 };
	rc4_ctx c;

	clave_de(n->clave, del_cliente ? "session key to client-to-server signing key magic constant"
				       : "session key to server-to-client signing key magic constant", kf);
	hmac_md5(kf, 16, serie, 4, m, l, 0, 0, h);
	if (n->banderas & NTLM_KEY_EXCH) {
		clave_de(n->clave, del_cliente ? "session key to client-to-server sealing key magic constant"
					       : "session key to server-to-client sealing key magic constant", ks);
		rc4_inicia(&c, ks, 16);
		rc4(&c, h, 8);
		borra(&c, sizeof c);
	}
	pon32(r, 1);
	memcpy(r + 4, h, 8);
	pon32(r + 12, 0);
	borra(kf, 16), borra(ks, 16), borra(h, 16);
}

/* ------------------------------------------------------------------ */
/*  AUTHENTICATE                                                       */
/* ------------------------------------------------------------------ */
/* t en UTF-16LE: 2 * letras(t) octetos. Quien llama ha mirado antes que
 * caben (aquí no se recorta) */
static u32 pon_utf16(u8 *d, const char *t)
{
	u32 k = 0;

	while (*t) {
		u16 c = de_437((u8)*t++);
		d[k++] = (u8)c, d[k++] = (u8)(c >> 8);
	}
	return k;
}

int spnego_autentica(struct ntlm *n, const u8 *resp, u32 nr, const char *usuario, const char *dominio,
		     const u8 hash[16], const char *estacion, const char *spn, u64 hora, ntlm_azar azar,
		     u8 *d, u32 cabe)
{
	struct resp_spnego r;
	const u8 *m, *info, *nom;
	u32 nm, ninfo, nnom, bs, i, k, nt_n, lm_n, pos, l, nav, nspn, cabe_av;
	u8 reto[8], cc[8], ntowf[16], prueba[16], base[16], aleat[16], cifrada[16], mic[16];
	static u8 temp[TOPE_TEMP], av[TOPE_AV], msg[TOPE_MSG];	/* (las cuentas, arriba) */
	int con_hora = 0, x;

	/* lo de quien llama, con sus topes (de ellos salen las cuentas de msg[]) */
	nspn = letras(spn);
	if (!usuario || !dominio || !estacion || letras(usuario) > NTLM_MAX_USUARIO || letras(dominio) > NTLM_MAX_DOMINIO ||
	    letras(estacion) > NTLM_MAX_ESTACION || nspn > NTLM_MAX_SPN)
		return NTLM_NO_CABE;
	x = lee_resp(resp, nr, &r);
	if (x)
		return x;
	if (!r.token || r.estado == 0)
		return NTLM_MAL_SPNEGO;
	m = r.token, nm = r.n_token;
	/* el CHALLENGE ([MS-NLMP] 2.2.1.2) */
	if (nm < 48 || nm > sizeof n->reto || memcmp(m, "NTLMSSP", 8) || le32(m + 8) != 2)
		return NTLM_MAL_RETO;
	memcpy(n->reto, m, nm);
	n->n_reto = nm;
	m = n->reto;
	bs = le32(m + 20);
	memcpy(reto, m + 24, 8);
	if (!(bs & NTLM_UNICODE))
		return NTLM_MAL_RETO;
	/* lo que se queda: lo pedido que el servidor acepta */
	n->banderas &= bs | NTLM_UNICODE;
	n->banderas |= NTLM_NTLM;
	n->servidor[0] = n->dominio[0] = 0;
	if (campo(m, nm, 12, &nom, &nnom) == 0)
		utf16_a_437(nom, (int)nnom, n->dominio, sizeof n->dominio);
	/* la información del destino (AV_PAIR, 2.2.2.1): sin ella no hay NTLMv2 */
	if (!(bs & NTLM_TARGET_INFO) || campo(m, nm, 40, &info, &ninfo) || ninfo < 4)
		return NTLM_SIN_V2;
	/* se copian los AV_PAIR, mirando cada uno; se quitan el final y los
	 * que pone el cliente (MsvAvFlags se pone otra vez con el bit del MIC) */
	nav = 0;
	for (i = 0;;) {
		u16 id, ln;
		if (i + 4 > ninfo)
			return NTLM_MAL_RETO;
		id = le16(info + i), ln = le16(info + i + 2);
		if (ln > ninfo - i - 4)
			return NTLM_MAL_RETO;
		if (id == 0)			/* MsvAvEOL */
			break;
		if (id == 7 && ln == 8) {		/* MsvAvTimestamp */
			hora = 0;
			for (k = 0; k < 8; k++)
				hora |= (u64)info[i + 4 + k] << (8 * k);
			con_hora = 1;
		}
		if (id == 1)			/* MsvAvNbComputerName */
			utf16_a_437(info + i + 4, ln, n->servidor, sizeof n->servidor);
		if (id != 6 && id != 9 && id != 10) {	/* (Flags, TargetName y ChannelBindings los pone el cliente) */
			/* (nav <= sizeof av siempre; ln es de 16 bits: sin desbordes) */
			if (4 + (u32)ln > sizeof av - nav)
				return NTLM_RETO_GRANDE;
			memcpy(av + nav, info + i, 4 + ln);
			nav += 4 + ln;
		}
		i += 4 + ln;
	}
	n->anonimo = !usuario[0];
	n->con_clave = 0;
	pos = 88;
	memset(msg, 0, sizeof msg);
	memcpy(msg, "NTLMSSP", 8);
	pon32(msg + 8, 3);
	if (n->anonimo) {
		/* [MS-NLMP] 3.1.5.1.2: anónimo, sin respuesta NT y con un cero de LM */
		n->banderas |= NTLM_ANONYMOUS;
		n->banderas &= ~(NTLM_KEY_EXCH | NTLM_SIGN);
		msg[pos] = 0;
		pon16(msg + 12, 1), pon16(msg + 14, 1), pon32(msg + 16, pos);
		pos += 1;
		pon32(msg + 24, pos), pon32(msg + 32, pos), pon32(msg + 40, pos), pon32(msg + 48, pos), pon32(msg + 56, pos);
		pon32(msg + 60, n->banderas);
		version(msg + 64);
		l = pos;
		goto envolver;
	}
	/* lo que el cliente añade a los AV del servidor, contado ANTES de
	 * escribirlo: si con lo del servidor no cabe en av[], el reto se
	 * rechaza (ni se escribe fuera ni se quita nada de lo que hay que mandar) */
	cabe_av = (con_hora ? 8 : 0) + (nspn ? 4 + 2 * nspn : 0) + 4;
	if (cabe_av > sizeof av - nav)
		return NTLM_RETO_GRANDE;
	/* MsvAvFlags: 2, el MIC va dentro (si el servidor dio la hora: 3.1.5.1.2) */
	if (con_hora) {
		pon16(av + nav, 6), pon16(av + nav + 2, 4), pon32(av + nav + 4, 2);
		nav += 8;
	}
	/* MsvAvTargetName: el SPN («cifs/servidor») */
	if (nspn) {
		k = pon_utf16(av + nav + 4, spn);
		pon16(av + nav, 9), pon16(av + nav + 2, k);
		nav += 4 + k;
	}
	pon32(av + nav, 0);		/* MsvAvEOL */
	nav += 4;
	/* (nav <= sizeof av = TOPE_AV: temp y msg miden lo que hace falta para eso) */
	/* temp y la respuesta NTLMv2 */
	azar(cc, 8);
	memset(temp, 0, 28);
	temp[0] = 1, temp[1] = 1;
	for (k = 0; k < 8; k++)
		temp[8 + k] = (u8)(hora >> (8 * k));
	memcpy(temp + 16, cc, 8);
	memcpy(temp + 28, av, nav);
	memset(temp + 28 + nav, 0, 4);
	l = 28 + nav + 4;
	if (ntlm_ntowfv2(hash, usuario, dominio, ntowf))	/* (no pasa: los largos se han mirado al entrar) */
		return NTLM_NO_CABE;
	ntlm_respuesta_v2(ntowf, reto, temp, l, prueba, base);
	/* el mensaje: dominio, usuario, equipo, LM, NT, la clave cifrada */
	k = pon_utf16(msg + pos, dominio);	/* (<= 128, 256 y 64: mirado al entrar) */
	pon16(msg + 28, k), pon16(msg + 30, k), pon32(msg + 32, pos), pos += k;
	k = pon_utf16(msg + pos, usuario);
	pon16(msg + 36, k), pon16(msg + 38, k), pon32(msg + 40, pos), pos += k;
	k = pon_utf16(msg + pos, estacion);
	pon16(msg + 44, k), pon16(msg + 46, k), pon32(msg + 48, pos), pos += k;
	if (con_hora) {
		memset(msg + pos, 0, 24);	/* con la hora del servidor, LMv2 a cero (3.3.2) */
	} else {
		ntlm_lmv2(ntowf, reto, cc, msg + pos);
	}
	lm_n = 24;
	pon16(msg + 12, lm_n), pon16(msg + 14, lm_n), pon32(msg + 16, pos), pos += lm_n;
	nt_n = 16 + l;
	if (pos + nt_n + 16 > sizeof msg) {	/* (no pasa: TOPE_MSG es la suma de los topes; por si alguien cambia uno) */
		borra(ntowf, 16), borra(base, 16), borra(prueba, 16), borra(temp, sizeof temp), borra(msg, sizeof msg);
		return NTLM_NO_CABE;
	}
	memcpy(msg + pos, prueba, 16);
	memcpy(msg + pos + 16, temp, l);
	pon16(msg + 20, nt_n), pon16(msg + 22, nt_n), pon32(msg + 24, pos), pos += nt_n;
	if (n->banderas & NTLM_KEY_EXCH) {
		rc4_ctx c;
		azar(aleat, 16);
		memcpy(cifrada, aleat, 16);
		rc4_inicia(&c, base, 16);
		rc4(&c, cifrada, 16);
		borra(&c, sizeof c);
		memcpy(n->clave, aleat, 16);
		memcpy(msg + pos, cifrada, 16);
		pon16(msg + 52, 16), pon16(msg + 54, 16), pon32(msg + 56, pos), pos += 16;
	} else {
		memcpy(n->clave, base, 16);
		pon32(msg + 56, pos);
	}
	n->con_clave = 1;
	pon32(msg + 60, n->banderas);
	version(msg + 64);
	l = pos;
	if (con_hora) {
		/* MIC = HMAC_MD5(clave, NEGOTIATE . CHALLENGE . AUTHENTICATE con el MIC a cero) */
		hmac_md5(n->clave, 16, n->neg, n->n_neg, n->reto, n->n_reto, msg, l, mic);
		memcpy(msg + 72, mic, 16);
	}
	borra(ntowf, 16), borra(base, 16), borra(aleat, 16), borra(temp, sizeof temp);
envolver:
	/* NegTokenResp: [2] responseToken y, con clave, [3] mechListMIC: a los
	 * l del mensaje se suman 4 + 4 de las dos primeras envolturas, 20 del
	 * mechListMIC y 4 + 4 de las dos últimas: 36 como mucho */
	if (l + 36 > cabe) {
		borra(msg, sizeof msg);
		return NTLM_NO_CABE;
	}
	memcpy(d, msg, l);
	l = envuelve(d, cabe, 0x04, l);
	l = envuelve(d, cabe, 0xa2, l);
	if (n->con_clave) {
		u8 f[16];
		firma_ntlm(n, 1, MECHS, sizeof MECHS, f);
		d[l] = 0xa3, d[l + 1] = 18, d[l + 2] = 0x04, d[l + 3] = 16;
		memcpy(d + l + 4, f, 16);
		l += 20;
	}
	l = envuelve(d, cabe, 0x30, l);
	l = envuelve(d, cabe, 0xa1, l);
	borra(msg, sizeof msg);
	return l ? (int)l : NTLM_NO_CABE;
}

int spnego_final(struct ntlm *n, const u8 *resp, u32 nr)
{
	struct resp_spnego r;
	u8 f[16];
	int x;

	if (nr == 0)
		return 0;		/* (hay servidores que no mandan nada al acabar) */
	x = lee_resp(resp, nr, &r);
	if (x)
		return x;
	if (r.estado != 0 && r.estado != -1)
		return NTLM_MAL_SPNEGO;
	if (r.mic && n->con_clave) {
		if (r.n_mic != 16)
			return NTLM_MAL_MIC;
		firma_ntlm(n, 0, MECHS, sizeof MECHS, f);
		if (iguales_ct(f, r.mic, 16))
			return NTLM_MAL_MIC;
	}
	return 0;
}

void ntlm_olvida(struct ntlm *n)
{
	borra(n, sizeof *n);
}
