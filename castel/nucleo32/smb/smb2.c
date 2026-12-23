/* smb2.c - SMB.BIN: el cliente SMB 2 y 3 ([MS-SMB2] 2.2 los mensajes; 3.2
 * lo que hace el cliente; 3.1.4.1 la firma; 3.1.4.2 las claves; 3.1.4.3 y
 * 3.2.4.1.8 el cifrado; 3.2.5.1 lo que se mira de cada respuesta). Escrito
 * de la especificación pública de Microsoft, sin mirar otro cliente.
 *
 * Lo que llega del servidor no se cree: cada largo, desplazamiento y
 * contador se mira contra lo recibido antes de usarlo (las funciones
 * «dentro» y «trozo»); la firma (o el cifrado autenticado) de cada
 * respuesta se comprueba en cuanto hay clave; nunca se baja a SMB1, ni a
 * NTLMv1, ni se deja la firma si el servidor la pide.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "smb2.h"
#include "nombres.h"

void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
void *memmove(void *, const void *, size_t);
int memcmp(const void *, const void *, size_t);
size_t strlen(const char *);
int formatear(char *d, int cabe, const char *p, ...);

/* las órdenes ([MS-SMB2] 2.2.1) */
#define O_NEGOTIATE 0
#define O_SESSION_SETUP 1
#define O_LOGOFF 2
#define O_TREE_CONNECT 3
#define O_TREE_DISCONNECT 4
#define O_CREATE 5
#define O_CLOSE 6
#define O_READ 8
#define O_WRITE 9
#define O_IOCTL 11
#define O_ECHO 13
#define O_QUERY_DIRECTORY 14
#define O_QUERY_INFO 16
#define O_SET_INFO 17

#define B_RESPUESTA 0x00000001u
#define B_ASINCRONA 0x00000002u
#define B_FIRMADA 0x00000008u

#define CAB 64				/* la cabecera de SMB2 */
#define TRANS 52			/* la de TRANSFORM_HEADER */
#define M(c) ((c)->tx + 4 + TRANS)	/* dónde se hace el mensaje */

static u16 le16(const u8 *p) { return (u16)(p[0] | p[1] << 8); }
static u32 le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u64 le64(const u8 *p) { return le32(p) | (u64)le32(p + 4) << 32; }
static void p16(u8 *p, u32 v) { p[0] = (u8)v, p[1] = (u8)(v >> 8); }
static void p32(u8 *p, u32 v) { p16(p, v), p16(p + 2, v >> 16); }
static void p64(u8 *p, u64 v) { p32(p, (u32)v), p32(p + 4, (u32)(v >> 32)); }

/* ¿cabe [desp, desp + n) en lo recibido? (desp, desde el principio del mensaje) */
static int dentro(const struct smb_conex *c, u32 desp, u32 n)
{
	return desp <= c->n_rx && n <= c->n_rx - desp;
}

static int falla(struct smb_conex *c, int r, const char *t)
{
	formatear(c->texto, sizeof c->texto, "%s", t);
	return r;
}

void smb_prepara(struct smb_conex *c, const struct smb_transporte *t)
{
	c->t = t;
	c->tcp = -1;
	c->listo = 0;
	if (!c->dialecto_max)
		c->dialecto_max = 0x311;
	if (!c->espera_ms)
		c->espera_ms = 20000;
	t->azar(c->guid_cliente, 16);
	if (!c->puerto)
		c->puerto = 445;
}

void smb_corta(struct smb_conex *c)
{
	if (c->tcp >= 0)
		c->t->cerrar(c->t->ctx, c->tcp);
	c->tcp = -1;
	c->listo = 0;
	c->firmar = c->cifrar = 0;
	c->claves_cifrado = 0;
	c->sesion = 0;
	c->arbol = 0;
	borra(c->clave_sesion, 16), borra(c->clave_firma, 16), borra(c->clave_c2s, 16), borra(c->clave_s2c, 16);
}

int smb_caida(const struct smb_conex *c, int r)
{
	if (r == SMB_E_RED || r == SMB_E_TIEMPO || r == SMB_E_DESCONECTADO)
		return 1;
	if (r == SMB_E_ESTADO && (c->estado == ST_SESION_CADUCADA || c->estado == ST_SESION_BORRADA || c->estado == ST_RED_BORRADA))
		return 1;
	return 0;
}

/* ------------------------------------------------------------------ */
/*  Enviar y recibir                                                   */
/* ------------------------------------------------------------------ */
static void firma(const struct smb_conex *c, u8 *m, u32 n, u8 r[16])
{
	u8 h[32];

	memset(m + 48, 0, 16);
	if (c->dialecto >= 0x300) {
		aes_cmac(c->clave_firma, m, n, r);
	} else {
		hmac_sha256(c->clave_firma, 16, m, n, 0, 0, h);
		memcpy(r, h, 16);
	}
}

static int lee_todo(struct smb_conex *c, u8 *d, u32 n)
{
	while (n) {
		int r = c->t->recibir(c->t->ctx, c->tcp, d, n, c->espera_ms);
		if (r == 0)
			return SMB_E_RED;
		if (r < 0)
			return r;
		if ((u32)r > n)
			return SMB_E_PROTOCOLO;
		d += r, n -= (u32)r;
	}
	return 0;
}

/* manda lo que hay en M(c): cabecera (que se rellena aquí) y cuerpo de n
 * octetos. Da el número del mensaje, o un error */
static int envia(struct smb_conex *c, u16 orden, u32 n, u32 coste, u64 *id)
{
	u8 *m = M(c), f[16];
	u32 total = CAB + n;
	int r;

	if (c->tcp < 0)
		return SMB_E_DESCONECTADO;
	if (total > SMB_TAM_BUF)
		return SMB_E_PROTOCOLO;
	memset(m, 0, CAB);
	m[0] = 0xFE, m[1] = 'S', m[2] = 'M', m[3] = 'B';
	p16(m + 4, CAB);
	p16(m + 6, c->dialecto == 0x202 ? 0 : coste);
	p16(m + 12, orden);
	p16(m + 14, 64);			/* créditos que se piden */
	p64(m + 24, c->siguiente_id);
	p32(m + 32, 0xFEFF);			/* (ProcessId, reservado) */
	p32(m + 36, orden == O_NEGOTIATE || orden == O_SESSION_SETUP ? 0 : c->arbol);
	p64(m + 40, orden == O_NEGOTIATE ? 0 : c->sesion);
	*id = c->siguiente_id;
	c->siguiente_id += coste ? coste : 1;
	if (c->cifrar && !c->claves_cifrado)	/* (no pasa: c->cifrar solo se pone con las claves hechas) */
		return falla(c, SMB_E_CIFRADO, "se pide cifrar sin claves de cifrado");
	if (c->cifrar && orden != O_NEGOTIATE && orden != O_SESSION_SETUP) {
		/* TRANSFORM_HEADER ([MS-SMB2] 2.2.41) */
		u8 *t = c->tx + 4;
		memset(t, 0, TRANS);
		t[0] = 0xFD, t[1] = 'S', t[2] = 'M', t[3] = 'B';
		/* (SM-19) el nonce, un contador puro: [MS-SMB2] 2.2.41 solo pide que
		 * no se repita en la sesión («MUST NOT be reused for all encrypted
		 * messages within a session»; 3.1.4.3: «implementation-specific»).
		 * 64 bits que solo suben mientras viva la conexión (no vuelven a
		 * cero ni al volver a entrar) y el resto a cero (11 octetos para
		 * CCM, 12 para GCM): no depende del azar. Si se acabaran, no se cifra más */
		if (c->nonce == 0xFFFFFFFFFFFFFFFFull)
			return falla(c, SMB_E_CIFRADO, "se han acabado los números de un solo uso del cifrado: hay que volver a conectar");
		c->nonce++;
		p64(t + 20, c->nonce);
		p32(t + 36, total);
		p16(t + 42, 1);
		p64(t + 44, c->sesion);
		if (c->cifra == 2)
			gcm_cifra(c->clave_c2s, t + 20, t + 20, 32, m, total, t + 4);
		else
			ccm_cifra(c->clave_c2s, t + 20, 11, t + 20, 32, m, total, t + 4, 16);
		total += TRANS;
		c->tx[0] = 0, c->tx[1] = (u8)(total >> 16), c->tx[2] = (u8)(total >> 8), c->tx[3] = (u8)total;
		r = c->t->enviar(c->t->ctx, c->tcp, c->tx, total + 4);
	} else {
		if (c->firmar && orden != O_NEGOTIATE) {
			p32(m + 16, le32(m + 16) | B_FIRMADA);
			firma(c, m, total, f);
			memcpy(m + 48, f, 16);
		}
		m[-4] = 0, m[-3] = (u8)(total >> 16), m[-2] = (u8)(total >> 8), m[-1] = (u8)total;
		r = c->t->enviar(c->t->ctx, c->tcp, m - 4, total + 4);
	}
	if (r < 0)
		return r;
	return 0;
}

/* recibe la respuesta al mensaje id (sin firma que mirar si «sin_firma»):
 * la deja en c->rx (c->n_rx), ya descifrada; da el NTSTATUS en c->estado */
static int recibe(struct smb_conex *c, u64 id, u16 orden, int sin_firma)
{
	u8 l4[4], *m = c->rx;
	u32 n, fl;
	int r, cifrada, vueltas;

	for (vueltas = 0; vueltas < 64; vueltas++) {
		r = lee_todo(c, l4, 4);
		if (r)
			return r;
		n = (u32)l4[1] << 16 | (u32)l4[2] << 8 | l4[3];
		if (l4[0] != 0 || n < 4 || n > SMB_TAM_BUF + TRANS)
			return falla(c, SMB_E_PROTOCOLO, "el largo de la respuesta no vale");
		r = lee_todo(c, m, n);
		if (r)
			return r;
		if (m[0] == 0xFF && m[1] == 'S' && m[2] == 'M' && m[3] == 'B')
			return falla(c, SMB_E_DIALECTO, "el servidor solo sabe SMB1 (no se usa: es inseguro)");
		if (n < CAB)
			return falla(c, SMB_E_PROTOCOLO, "la respuesta es más corta que la cabecera de SMB2");
		cifrada = 0;
		if (m[0] == 0xFD && m[1] == 'S' && m[2] == 'M' && m[3] == 'B') {
			/* una respuesta cifrada: solo si hay claves de cifrado de esta
			 * sesión (SM-4: no basta con haber acordado el cifrado; antes de
			 * derivarlas, o de invitado, la clave serían ceros), y entera */
			u32 orig;
			if (!c->cifra || !c->claves_cifrado || !c->sesion || n < TRANS + CAB)
				return falla(c, SMB_E_PROTOCOLO, "una respuesta cifrada que no se esperaba");
			orig = le32(m + 36);
			if (orig != n - TRANS || le64(m + 44) != c->sesion || le16(m + 42) != 1)
				return falla(c, SMB_E_PROTOCOLO, "la cabecera del cifrado no cuadra");
			if (c->cifra == 2)
				r = gcm_abre(c->clave_s2c, m + 20, m + 20, 32, m + TRANS, orig, m + 4);
			else
				r = ccm_abre(c->clave_s2c, m + 20, 11, m + 20, 32, m + TRANS, orig, m + 4, 16);
			if (r)
				return falla(c, SMB_E_FIRMA, "la respuesta cifrada no se puede abrir (no es del servidor, o la han cambiado)");
			memmove(m, m + TRANS, orig);
			n = orig;
			cifrada = 1;
		} else if (c->cifrar && orden != O_NEGOTIATE && orden != O_SESSION_SETUP) {
			return falla(c, SMB_E_FIRMA, "el servidor manda sin cifrar en una sesión cifrada");
		}
		c->n_rx = n;
		if (m[0] != 0xFE || m[1] != 'S' || m[2] != 'M' || m[3] != 'B') {
			if (m[0] == 0xFF && m[1] == 'S')
				return falla(c, SMB_E_DIALECTO, "el servidor contesta en SMB1 (no se usa: es inseguro)");
			return falla(c, SMB_E_PROTOCOLO, "la respuesta no es de SMB2");
		}
		if (le16(m + 4) != CAB)
			return falla(c, SMB_E_PROTOCOLO, "la cabecera de SMB2 no mide 64");
		fl = le32(m + 16);
		if (!(fl & B_RESPUESTA))
			return falla(c, SMB_E_PROTOCOLO, "llega un pedido en vez de una respuesta");
		c->creditos += le16(m + 14);
		c->estado = le32(m + 8);
		if (le64(m + 24) == 0xFFFFFFFFFFFFFFFFull)
			continue;		/* (un aviso de oplock: no se piden) */
		if (le64(m + 24) != id)
			return falla(c, SMB_E_PROTOCOLO, "la respuesta es de otro mensaje");
		if ((fl & B_ASINCRONA) && c->estado == ST_PENDIENTE)
			continue;		/* la provisional: la de verdad, luego */
		if (le16(m + 12) != orden)
			return falla(c, SMB_E_PROTOCOLO, "la respuesta es de otra orden");
		if (c->firmar && !cifrada && !sin_firma) {
			u8 f[16], g[16];
			if (!(fl & B_FIRMADA))
				return falla(c, SMB_E_FIRMA, "la respuesta llega sin firmar en una sesión firmada");
			memcpy(g, m + 48, 16);
			firma(c, m, n, f);
			memcpy(m + 48, g, 16);
			if (iguales_ct(f, g, 16))
				return falla(c, SMB_E_FIRMA, "la firma de la respuesta no vale (no es del servidor, o la han cambiado)");
		}
		return 0;
	}
	return falla(c, SMB_E_PROTOCOLO, "demasiadas respuestas provisionales");
}

/* envía y recibe; da 0 si el estado es bueno (o uno de los «buenos» de «tambien») */
static int pide(struct smb_conex *c, u16 orden, u32 n, u32 coste, u32 tambien)
{
	u64 id;
	int r = envia(c, orden, n, coste, &id);

	if (r)
		return r;
	r = recibe(c, id, orden, 0);
	if (r)
		return r;
	if (c->estado != ST_OK && c->estado != tambien)
		return SMB_E_ESTADO;
	return 0;
}

/* La parte fija del cuerpo de cada respuesta ([MS-SMB2] 2.2: su
 * StructureSize, y lo que mide sin el octeto del «Buffer» variable que
 * algunas cuentan):
 *   NEGOTIATE 2.2.4: 65 y 64      SESSION_SETUP 2.2.6: 9 y 8
 *   TREE_CONNECT 2.2.10: 16 y 16  CREATE 2.2.14: 89 y 88
 *   CLOSE 2.2.16: 60 y 60         READ 2.2.20: 17 y 16
 *   WRITE 2.2.22: 17 y 16         IOCTL 2.2.32: 49 y 48
 *   QUERY_DIRECTORY 2.2.34: 9 y 8 QUERY_INFO 2.2.38: 9 y 8
 *   (la de error, 2.2.2: 9 y 8; las de LOGOFF, TREE_DISCONNECT y ECHO, 4;
 *   la de SET_INFO, 2: de esas no se lee nada del cuerpo) */
#define F_NEGOTIATE 64
#define F_SESSION_SETUP 8
#define F_TREE_CONNECT 16
#define F_CREATE 88
#define F_CLOSE 60
#define F_READ 16
#define F_WRITE 16
#define F_IOCTL 48
#define F_QUERY_DIRECTORY 8
#define F_QUERY_INFO 8

/* el cuerpo de la respuesta: su StructureSize tiene que ser «tam» y tiene
 * que haber llegado entera su parte fija, «fijo» octetos (SM-3: si no, se
 * leerían octetos viejos del búfer, de otro mensaje) */
static int cuerpo(struct smb_conex *c, u16 tam, u32 fijo, const u8 **b)
{
	if (c->n_rx < CAB + fijo || fijo < 2 || le16(c->rx + CAB) != tam)
		return falla(c, SMB_E_PROTOCOLO, "el cuerpo de la respuesta no mide lo que toca");
	*b = c->rx + CAB;
	return 0;
}

/* un trozo que el servidor dice dónde está (desp, desde el principio de
 * la cabecera, y l): tiene que caer entero en lo recibido y DETRÁS de la
 * cabecera y de la parte fija del cuerpo (SM-5: si no, se daría cabecera
 * o campos del cuerpo como si fueran datos). Da dónde empieza, o 0. Un
 * trozo vacío vale esté donde esté (se da un sitio de dentro) */
static const u8 *trozo(const struct smb_conex *c, u32 fijo, u32 desp, u32 l)
{
	if (l == 0)
		return c->rx + CAB;
	if (desp < CAB + fijo || !dentro(c, desp, l))
		return 0;
	return c->rx + desp;
}

/* ------------------------------------------------------------------ */
/*  NEGOTIATE                                                          */
/* ------------------------------------------------------------------ */
_Static_assert(sizeof ((struct smb_conex *)0)->servidor + 5 <= 80 && 80 <= NTLM_MAX_SPN, "el SPN cabe");
_Static_assert(sizeof ((struct smb_conex *)0)->usuario - 1 <= NTLM_MAX_USUARIO && sizeof ((struct smb_conex *)0)->dominio - 1 <= NTLM_MAX_DOMINIO &&
	       sizeof ((struct smb_conex *)0)->estacion - 1 <= NTLM_MAX_ESTACION, "lo de la conexión cabe en NTLM");
/* el SESSION_SETUP más grande: 64 + 24 + el token; el búfer de envío da para mucho más */
_Static_assert(CAB + 24 + NTLM_TOPE_TOKEN <= SMB_TAM_BUF, "el token cabe en el pedido");

static const u16 DIALECTOS[5] = { 0x202, 0x210, 0x300, 0x302, 0x311 };

static int negocia(struct smb_conex *c)
{
	u8 *b = M(c) + CAB, *m = M(c);
	const u8 *x;
	u32 n, k, i, nd = 0, desp, cuenta, hay_preauth = 0;
	u64 id;
	int r;

	memset(b, 0, 36);
	p16(b, 36);
	for (i = 0; i < 5; i++)
		if (DIALECTOS[i] <= c->dialecto_max)
			p16(b + 36 + 2 * nd++, DIALECTOS[i]);
	p16(b + 2, nd);
	p16(b + 4, c->exigir_firma ? 3 : 1);	/* SIGNING_ENABLED (y REQUIRED) */
	p32(b + 8, 0x00000044u);		/* LARGE_MTU, ENCRYPTION */
	memcpy(b + 12, c->guid_cliente, 16);
	n = 36 + 2 * nd;
	if (c->dialecto_max >= 0x311) {
		/* los contextos ([MS-SMB2] 2.2.3.1), cada uno en múltiplo de 8 */
		while ((CAB + n) & 7)
			b[n++] = 0;
		p32(b + 28, CAB + n);
		p16(b + 32, 2);
		/* PREAUTH_INTEGRITY: SHA-512 con 32 de sal */
		memset(b + n, 0, 8 + 38);
		p16(b + n, 1), p16(b + n + 2, 38);
		p16(b + n + 8, 1), p16(b + n + 10, 32), p16(b + n + 12, 1);
		c->t->azar(c->sal, 32);
		memcpy(b + n + 14, c->sal, 32);
		n += 8 + 38;
		while ((CAB + n) & 7)
			b[n++] = 0;
		/* ENCRYPTION: GCM y CCM */
		memset(b + n, 0, 8 + 6);
		p16(b + n, 2), p16(b + n + 2, 6);
		p16(b + n + 8, 2), p16(b + n + 10, 2), p16(b + n + 12, 1);
		n += 8 + 6;
	}
	c->siguiente_id = 0;
	c->creditos = 1;
	c->dialecto = 0;
	r = envia(c, O_NEGOTIATE, n, 1, &id);
	if (r)
		return r;
	memset(c->preauth, 0, 64);
	sha512_dos(c->preauth, 64, m, CAB + n, c->preauth);
	r = recibe(c, id, O_NEGOTIATE, 1);
	if (r)
		return r;
	if (c->estado != ST_OK)
		return falla(c, SMB_E_DIALECTO, "el servidor no acepta ningún dialecto de SMB 2 o 3");
	if ((r = cuerpo(c, 65, F_NEGOTIATE, &x)) != 0)
		return r;
	/* (SM-19) lo que dice el servidor (su GUID, su sal de 3.1.1), al azar */
	if (c->t->remueve)
		c->t->remueve(c->rx, c->n_rx);
	c->modo_servidor = le16(x + 2);
	c->dialecto = le16(x + 4);
	for (i = 0, k = 0; i < nd; i++)
		if (le16(M(c) + CAB + 36 + 2 * i) == c->dialecto)
			k = 1;
	if (!k)
		return falla(c, SMB_E_DIALECTO, "el servidor elige un dialecto que no se le ha ofrecido");
	memcpy(c->guid_servidor, x + 8, 16);
	c->capacidades = le32(x + 24);
	c->max_trans = le32(x + 28);
	c->max_leer = le32(x + 32);
	c->max_escribir = le32(x + 36);
	if (c->max_leer > SMB_TOPE_DATOS)
		c->max_leer = SMB_TOPE_DATOS;
	if (c->max_escribir > SMB_TOPE_DATOS)
		c->max_escribir = SMB_TOPE_DATOS;
	if (c->max_trans > SMB_TOPE_DATOS)
		c->max_trans = SMB_TOPE_DATOS;
	if (c->max_leer < 4096 || c->max_escribir < 4096 || c->max_trans < 4096)
		return falla(c, SMB_E_PROTOCOLO, "el servidor dice tamaños demasiado pequeños");
	if (!trozo(c, F_NEGOTIATE, le16(x + 56), le16(x + 58)))
		return falla(c, SMB_E_PROTOCOLO, "el token de seguridad se sale de la respuesta");
	c->cifra = 0;
	if (c->dialecto == 0x300 || c->dialecto == 0x302)
		c->cifra = (c->capacidades & 0x40) ? 1 : 0;
	if (c->dialecto == 0x311) {
		cuenta = le16(x + 6);
		desp = le32(x + 60);
		if (cuenta == 0 || cuenta > 16)
			return falla(c, SMB_E_PROTOCOLO, "3.1.1 sin contextos (o con demasiados)");
		for (i = 0; i < cuenta; i++) {
			u32 tipo, l;
			desp = (desp + 7) & ~7u;
			if (desp < CAB + F_NEGOTIATE || !dentro(c, desp, 8))
				return falla(c, SMB_E_PROTOCOLO, "un contexto se sale de la respuesta");
			tipo = le16(c->rx + desp);
			l = le16(c->rx + desp + 2);
			if (!dentro(c, desp + 8, l))
				return falla(c, SMB_E_PROTOCOLO, "un contexto se sale de la respuesta");
			x = c->rx + desp + 8;
			if (tipo == 1) {
				if (l < 6 || le16(x) != 1 || le16(x + 4) != 1 || le16(x + 2) > l - 6)
					return falla(c, SMB_E_PROTOCOLO, "la preautenticación no es SHA-512");
				hay_preauth = 1;
			} else if (tipo == 2) {
				if (l < 4 || le16(x) != 1)
					return falla(c, SMB_E_PROTOCOLO, "el contexto del cifrado no vale");
				k = le16(x + 2);
				if (k > 2)
					return falla(c, SMB_E_PROTOCOLO, "el servidor elige un cifrado que no se le ha ofrecido");
				c->cifra = (u16)k;
			}
			desp += 8 + l;
		}
		if (!hay_preauth)
			return falla(c, SMB_E_PROTOCOLO, "3.1.1 sin preautenticación");
		sha512_dos(c->preauth, 64, c->rx, c->n_rx, c->preauth);
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/*  SESSION_SETUP                                                      */
/* ------------------------------------------------------------------ */
static int sesion(struct smb_conex *c)
{
	static struct ntlm nt;
	static u8 tok[NTLM_TOPE_TOKEN];	/* (lo más que sale de ntlm.c; el NEGOTIATE del principio son 74) */
	u8 *b = M(c) + CAB, pa[64], spn[80];
	const u8 *x, *ptok;
	u32 n, desp, l;
	u64 id;
	int r, t, final_firmada;

	memset(&nt, 0, sizeof nt);
	memcpy(pa, c->preauth, 64);
	c->sesion = 0;
	c->firmar = c->cifrar = c->invitado = 0;
	c->claves_cifrado = 0;
	t = spnego_inicio(&nt, tok, sizeof tok);
	if (t < 0)
		return SMB_E_NTLM;
	for (r = 0; r < 3; r++) {
		memset(b, 0, 24);
		p16(b, 25);
		b[3] = c->exigir_firma ? 2 : 1;
		p16(b + 12, CAB + 24);
		p16(b + 14, (u32)t);
		memcpy(b + 24, tok, (u32)t);
		n = 24 + (u32)t;
		{
			int e = envia(c, O_SESSION_SETUP, n, 1, &id);
			if (e)
				return e;
		}
		if (c->dialecto == 0x311)
			sha512_dos(pa, 64, M(c), CAB + n, pa);
		{
			int e = recibe(c, id, O_SESSION_SETUP, 1);
			if (e)
				return e;
		}
		if (c->estado == ST_LOGON && c->anonimo)
			return falla(c, SMB_E_INVITADO, "el servidor no deja entrar sin usuario");
		if (c->estado == ST_LOGON)
			return falla(c, SMB_E_CLAVE, "usuario o contraseña incorrectos");
		if (c->estado == 0xC0000072u || c->estado == 0xC0000234u || c->estado == 0xC0000071u || c->estado == 0xC000006Fu ||
		    c->estado == 0xC0000070u || c->estado == 0xC0000193u || c->estado == 0xC0000224u || c->estado == 0xC000006Eu)
			return falla(c, SMB_E_CUENTA, "la cuenta no puede entrar (desactivada, bloqueada, caducada o con la contraseña por cambiar)");
		if (c->estado != ST_OK && c->estado != ST_MAS) {
			if (c->anonimo)
				return falla(c, SMB_E_INVITADO, "el servidor no deja entrar sin usuario");
			/* (visto con Samba 4.23, «server smb encrypt = required»: con la
			 * contraseña buena, contesta STATUS_ACCESS_DENIED al final del
			 * SESSION_SETUP si la sesión no va a poder cifrarse: en 2.0.2 y 2.1,
			 * o en 3.1.1 sin un algoritmo en común. Una contraseña mala es otro
			 * estado, LOGON_FAILURE) */
			if (c->estado == ST_DENEGADO && (c->dialecto < 0x300 || !c->cifra))
				return falla(c, SMB_E_CIFRADO, c->dialecto < 0x300 ? "el servidor no deja entrar: seguramente exige cifrado, y solo se ha podido acordar SMB 2, que no cifra"
										    : "el servidor no deja entrar: seguramente exige cifrado, y no hay un algoritmo de cifrado en común");
			return SMB_E_ESTADO;
		}
		if ((t = cuerpo(c, 9, F_SESSION_SETUP, &x)) != 0)
			return t;
		desp = le16(x + 4);
		l = le16(x + 6);
		ptok = trozo(c, F_SESSION_SETUP, desp, l);
		if (!ptok)
			return falla(c, SMB_E_PROTOCOLO, "el token de seguridad se sale de la respuesta");
		c->sesion = le64(c->rx + 40);
		if (c->estado == ST_MAS) {
			if (r > 0)
				return falla(c, SMB_E_NTLM, "la autenticación pide más pasos de los de NTLM");
			if (c->dialecto == 0x311)
				sha512_dos(pa, 64, c->rx, c->n_rx, pa);
			/* («cifs/» y el servidor, de 63 letras como mucho: 68, que caben en spn[80]
			 * y no llegan a NTLM_MAX_SPN) */
			formatear((char *)spn, sizeof spn, "cifs/%s", c->servidor);
			/* (SM-19) el reto del servidor, al azar, antes de sacar de él la
			 * clave de sesión y el reto del cliente */
			if (c->t->remueve)
				c->t->remueve(c->rx, c->n_rx);
			t = spnego_autentica(&nt, ptok, l, c->anonimo ? "" : c->usuario, c->dominio, c->hash_nt,
					     c->estacion, (const char *)spn, c->t->hora(), c->t->azar, tok, sizeof tok);
			if (t == NTLM_SIN_V2)
				return falla(c, SMB_E_NTLM, "el servidor no admite NTLMv2 (y NTLMv1 no se usa: es inseguro)");
			if (t == NTLM_RETO_GRANDE)
				return falla(c, SMB_E_NTLM, "el servidor manda demasiada información en el reto de autenticación (no cabe): no se sigue");
			if (t == NTLM_NO_CABE)
				return falla(c, SMB_E_NTLM, "el usuario, el dominio o el nombre del servidor son demasiado largos");
			if (t < 0)
				return falla(c, SMB_E_NTLM, "la respuesta de autenticación del servidor no se entiende");
			continue;
		}
		/* hecho: ¿invitado?, las claves y la firma de esta última respuesta */
		c->banderas_sesion = le16(x + 2);
		/* (SM-1) con usuario dado, una sesión de invitado (o nula) no es una
		 * conexión: es que el servidor (o alguien en medio: SESSION_SETUP llega
		 * sin firma) no ha aceptado ese usuario, y lo que viniera después iría
		 * sin firma ni cifrado. Invitado, solo si se ha pedido entrar sin usuario
		 * ([MS-SMB2] 3.2.5.3.1: SMB2_SESSION_FLAG_IS_GUEST 1 e IS_NULL 2) */
		if (!c->anonimo && (c->banderas_sesion & 3)) {
			ntlm_olvida(&nt);
			borra(tok, sizeof tok);
			return falla(c, SMB_E_NO_USUARIO, "el servidor no ha aceptado su usuario: ha ofrecido entrar como invitado");
		}
		c->invitado = (c->banderas_sesion & 3) != 0 || !nt.con_clave;
		if (spnego_final(&nt, ptok, l))
			return falla(c, SMB_E_NTLM, "la respuesta final de autenticación no vale (mechListMIC)");
		final_firmada = (le32(c->rx + 16) & B_FIRMADA) != 0;
		if (!c->invitado) {
			memcpy(c->clave_sesion, nt.clave, 16);
			if (c->dialecto >= 0x311) {
				kdf_smb3(c->clave_sesion, "SMBSigningKey\0", 14, pa, 64, c->clave_firma);
				kdf_smb3(c->clave_sesion, "SMBC2SCipherKey\0", 16, pa, 64, c->clave_c2s);
				kdf_smb3(c->clave_sesion, "SMBS2CCipherKey\0", 16, pa, 64, c->clave_s2c);
			} else if (c->dialecto >= 0x300) {
				kdf_smb3(c->clave_sesion, "SMB2AESCMAC\0", 12, "SmbSign\0", 8, c->clave_firma);
				kdf_smb3(c->clave_sesion, "SMB2AESCCM\0", 11, "ServerIn \0", 10, c->clave_c2s);
				kdf_smb3(c->clave_sesion, "SMB2AESCCM\0", 11, "ServerOut\0", 10, c->clave_s2c);
			} else {
				memcpy(c->clave_firma, c->clave_sesion, 16);
			}
			/* hay claves de cifrado: 3.x, con cifrado acordado y sesión con clave */
			c->claves_cifrado = c->dialecto >= 0x300 && c->cifra != 0;
			c->firmar = 1;
			/* la respuesta final se mira: en 3.1.1 siempre va firmada */
			if (final_firmada || c->dialecto == 0x311 || (c->modo_servidor & 2)) {
				u8 f[16], g[16];
				if (!final_firmada)
					return falla(c, SMB_E_FIRMA, "la respuesta final de la sesión llega sin firmar");
				memcpy(g, c->rx + 48, 16);
				firma(c, c->rx, c->n_rx, f);
				memcpy(c->rx + 48, g, 16);
				if (iguales_ct(f, g, 16))
					return falla(c, SMB_E_FIRMA, "la firma de la sesión no vale (¿alguien en medio?, ¿otra contraseña?)");
			}
		} else {
			if ((c->modo_servidor & 2) || c->exigir_firma)
				return falla(c, SMB_E_SIN_FIRMA, "el servidor exige firmar y como invitado no se puede");
		}
		if (!c->anonimo && !c->firmar)		/* (SM-16: no pasa; por si lo de arriba cambiara) */
			return falla(c, SMB_E_SIN_FIRMA, "con usuario, la sesión tiene que ir firmada");
		/* ([MS-SMB2] 3.2.5.3.1) SESSION_FLAG_ENCRYPT_DATA solo cuenta en los
		 * dialectos 3.x: en 2.0.2 y 2.1 no se mira. Un servidor que cifra «si
		 * se puede» (Samba con «server smb encrypt = desired») la pone también
		 * en 2.1 y atiende sin cifrar; el que lo EXIGE no llega aquí: niega la
		 * sesión (arriba). En 3.x sin claves (sin usuario, o sin algoritmo en
		 * común) no se sigue: ese Samba contesta cifrado también a la sesión
		 * sin usuario, y aquí no habría con qué leerlo */
		if ((c->banderas_sesion & 4) && c->dialecto >= 0x300) {
			if (!c->claves_cifrado)
				return falla(c, SMB_E_CIFRADO, c->anonimo ? "el servidor cifra la sesión, y sin usuario no se puede: entre con un usuario"
									  : "el servidor exige cifrado y no se ha podido acordar");
			c->cifrar = 1;
		}
		ntlm_olvida(&nt);
		borra(tok, sizeof tok);
		return 0;
	}
	return falla(c, SMB_E_NTLM, "la autenticación no acaba");
}

/* ------------------------------------------------------------------ */
/*  TREE_CONNECT y la comprobación del dialecto                        */
/* ------------------------------------------------------------------ */
static int arbol(struct smb_conex *c, const char *recurso, u32 *num, u8 *clase, u32 *bandas)
{
	u8 *b = M(c) + CAB;
	char t[200];
	const u8 *x;
	int n, r;

	formatear(t, sizeof t, "\\\\%s\\%s", c->servidor, recurso);
	memset(b, 0, 8);
	p16(b, 9);
	n = 0;
	{
		const char *s = t;
		while (*s && n + 2 <= 400) {
			u16 u = de_437((u8)*s++);
			b[8 + n] = (u8)u, b[9 + n] = (u8)(u >> 8);
			n += 2;
		}
	}
	p16(b + 4, CAB + 8);
	p16(b + 6, (u32)n);
	r = pide(c, O_TREE_CONNECT, 8 + (u32)n, 1, 0xFFFFFFFFu);
	if (r == SMB_E_ESTADO && c->estado == ST_MAL_RECURSO)
		return falla(c, SMB_E_RECURSO, "ese recurso compartido no existe en el servidor");
	if (r == SMB_E_ESTADO && c->estado == ST_DENEGADO)	/* (Samba, con «smb encrypt = required» en el recurso y sin poder cifrar: esto mismo) */
		return falla(c, SMB_E_ESTADO, c->claves_cifrado || c->anonimo ? "el servidor no deja entrar en ese recurso"
										: "el servidor no deja entrar en ese recurso (si exige cifrado: esta sesión no puede cifrar)");
	if (r)
		return r;
	if ((r = cuerpo(c, 16, F_TREE_CONNECT, &x)) != 0)
		return r;
	*num = le32(c->rx + 36);
	*clase = x[2];
	*bandas = le32(x + 4);
	return 0;
}

int smb_arbol(struct smb_conex *c, const char *recurso, u32 *num)
{
	u8 clase;
	u32 b, viejo = c->arbol;
	int r = arbol(c, recurso, num, &clase, &b);

	c->arbol = viejo;
	return r;
}

void smb_suelta_arbol(struct smb_conex *c, u32 num)
{
	u32 viejo = c->arbol;
	u8 *b = M(c) + CAB;

	c->arbol = num;
	memset(b, 0, 4);
	p16(b, 4);
	pide(c, O_TREE_DISCONNECT, 4, 1, 0xFFFFFFFFu);
	c->arbol = viejo;
}

/* FSCTL_VALIDATE_NEGOTIATE_INFO ([MS-SMB2] 3.2.5.5 y 3.2.5.14.12): se
 * pregunta al servidor, ya con firma, qué negoció de verdad. (SM-2) En
 * todos los dialectos menores que 3.1.1 (que lleva la preautenticación),
 * también en 2.0.2 y 2.1: alguien en medio puede quitar del NEGOTIATE (sin
 * firma) los dialectos 3.x de un servidor que los sabe, y la sesión se
 * quedaría en 2.x, sin cifrado posible, sin que nadie lo notara. El
 * pedido va firmado con la lista que el cliente ofreció de verdad: un
 * servidor que sabe la comprobación y ve otra lista corta la conexión; el
 * que contesta, dice lo que eligió y aquí se compara. Un servidor 2.x que
 * no la sabe contesta un error FIRMADO (lo ha mirado recibe(): en una
 * sesión firmada no se acepta nada sin firma), y con eso vale: ese no
 * tiene 3.x que quitar. */
static int valida(struct smb_conex *c)
{
	u8 ent[64], sal[64], f[16];
	u32 ns = 0, i, nd = 0;
	int r;

	p32(ent, 0x00000044u);
	memcpy(ent + 4, c->guid_cliente, 16);
	p16(ent + 20, c->exigir_firma ? 3 : 1);
	for (i = 0; i < 5; i++)
		if (DIALECTOS[i] <= c->dialecto_max)
			p16(ent + 24 + 2 * nd++, DIALECTOS[i]);
	p16(ent + 22, nd);
	memset(f, 0xFF, 16);
	r = smb_ioctl(c, f, 0x00140204u, ent, 24 + 2 * nd, sal, sizeof sal, &ns);
	if (r == SMB_E_RED || r == SMB_E_DESCONECTADO)
		return falla(c, SMB_E_VALIDAR, "el servidor corta la conexión al comprobar el dialecto: puede haber alguien en medio");
	if (r == SMB_E_ESTADO && c->estado == ST_DENEGADO)	/* (3.2.5.14.12: STATUS_ACCESS_DENIED, se corta) */
		return falla(c, SMB_E_VALIDAR, "el servidor se niega a comprobar el dialecto: puede haber alguien en medio");
	if (r == SMB_E_ESTADO && !smb_caida(c, r))
		return 0;	/* (no la sabe: FILE_CLOSED, NOT_SUPPORTED, INVALID_DEVICE_REQUEST...; el error iba firmado: vale) */
	if (r)
		return r;
	if (ns < 24 || le32(sal) != c->capacidades || memcmp(sal + 4, c->guid_servidor, 16) ||
	    le16(sal + 20) != c->modo_servidor || le16(sal + 22) != c->dialecto)
		return falla(c, SMB_E_VALIDAR, "la comprobación del dialecto no cuadra: puede haber alguien en medio");
	c->validado = 1;
	return 0;
}

int smb_entra(struct smb_conex *c)
{
	int r;

	smb_corta(c);
	c->texto[0] = 0;
	c->estado = 0;
	c->validado = 0;
	/* (SM-16) con usuario, la firma es obligatoria: se dice en el NEGOTIATE y
	 * en el SESSION_SETUP (SIGNING_REQUIRED) y no se acepta una sesión sin
	 * ella (ni de invitado: SM-1). El nombre del equipo lo contesta el
	 * primero de la red local que quiera: sin firma serviría lo que quisiera */
	if (!c->anonimo)
		c->exigir_firma = 1;
	r = c->t->conectar(c->t->ctx, c->ip, c->puerto, 8000);
	if (r < 0) {
		if (r == SMB_E_RECHAZADA)
			return falla(c, r, "el equipo no comparte nada por SMB (nadie escucha en el puerto 445)");
		if (r == SMB_E_INALCANZABLE || r == SMB_E_TIEMPO)
			return falla(c, SMB_E_INALCANZABLE, "no se encuentra el equipo en la red");
		return falla(c, r, "no se puede conectar con el equipo");
	}
	c->tcp = r;
	r = negocia(c);
	if (!r)
		r = sesion(c);
	if (!r)
		r = arbol(c, c->recurso, &c->arbol, &c->clase_recurso, &c->banderas_recurso);
	/* ([MS-SMB2] 3.2.5.5) SHAREFLAG_ENCRYPT_DATA: igual, solo en 3.x */
	if (!r && (c->banderas_recurso & 0x8000u) && !c->cifrar && c->dialecto >= 0x300) {
		if (!c->claves_cifrado)
			r = falla(c, SMB_E_CIFRADO, c->anonimo ? "el recurso va cifrado, y sin usuario no se puede: entre con un usuario"
							       : "el recurso exige cifrado y no se ha podido acordar");
		else
			c->cifrar = 1;
	}
	if (!r && c->firmar && c->dialecto < 0x311)	/* (sin firma, de invitado, no se puede comprobar nada) */
		r = valida(c);
	if (r) {
		u32 e = c->estado;
		char t[160];
		memcpy(t, c->texto, sizeof t);
		smb_corta(c);
		c->estado = e;
		memcpy(c->texto, t, sizeof t);
		return r;
	}
	c->listo = 1;
	return 0;
}

void smb_sale(struct smb_conex *c)
{
	u8 *b = M(c) + CAB;

	if (c->listo) {
		memset(b, 0, 4);
		p16(b, 4);
		pide(c, O_TREE_DISCONNECT, 4, 1, 0xFFFFFFFFu);
		memset(b, 0, 4);
		p16(b, 4);
		pide(c, O_LOGOFF, 4, 1, 0xFFFFFFFFu);
	}
	smb_corta(c);
}

/* ------------------------------------------------------------------ */
/*  Las órdenes de los archivos                                        */
/* ------------------------------------------------------------------ */
static void info_de(const u8 *x, struct smb_info *i)
{
	i->creado = le64(x), i->acceso = le64(x + 8), i->escrito = le64(x + 16), i->cambiado = le64(x + 24);
	i->ocupa = le64(x + 32), i->tam = le64(x + 40);
	i->atributos = le32(x + 48);
}

int smb_crear(struct smb_conex *c, const u8 *nombre, u32 n, u32 acceso, u32 disposicion, u32 opciones,
	      struct smb_info *info, u8 fid[16])
{
	u8 *b = M(c) + CAB;
	const u8 *x;
	int r;

	if (!c->listo)
		return SMB_E_DESCONECTADO;
	if (n > 2 * 1024 || (n & 1))
		return SMB_E_PROTOCOLO;
	memset(b, 0, 56);
	p16(b, 57);
	p32(b + 4, 2);				/* Impersonation */
	p32(b + 24, acceso);
	p32(b + 28, 0x80);			/* FILE_ATTRIBUTE_NORMAL (al crear) */
	p32(b + 32, 7);				/* leer, escribir y borrar a la vez que otros */
	p32(b + 36, disposicion);
	p32(b + 40, opciones);
	p16(b + 44, CAB + 56);
	p16(b + 46, n);
	memcpy(b + 56, nombre, n);
	if (!n)
		b[56] = 0;
	r = pide(c, O_CREATE, 56 + (n ? n : 1), 1, 0xFFFFFFFFu);
	if (r)
		return r;
	if ((r = cuerpo(c, 89, F_CREATE, &x)) != 0)
		return r;
	if (info)
		info_de(x + 8, info);
	memcpy(fid, x + 64, 16);
	return 0;
}

int smb_cerrar(struct smb_conex *c, const u8 fid[16], struct smb_info *info)
{
	u8 *b = M(c) + CAB;
	const u8 *x;
	int r;

	if (!c->listo)
		return SMB_E_DESCONECTADO;
	memset(b, 0, 24);
	p16(b, 24);
	p16(b + 2, info ? 1 : 0);		/* POSTQUERY_ATTRIB */
	memcpy(b + 8, fid, 16);
	r = pide(c, O_CLOSE, 24, 1, 0xFFFFFFFFu);
	if (r)
		return r;
	if (info) {
		if ((r = cuerpo(c, 60, F_CLOSE, &x)) != 0)
			return r;
		info_de(x + 8, info);
	}
	return 0;
}

int smb_leer(struct smb_conex *c, const u8 fid[16], u64 pos, u8 *d, u32 n)
{
	u8 *b = M(c) + CAB;
	const u8 *x, *p;
	u32 desp, l;
	int r;

	if (!c->listo)
		return SMB_E_DESCONECTADO;
	if (n > c->max_leer)
		n = c->max_leer;
	memset(b, 0, 49);
	p16(b, 49);
	b[2] = 0x50;
	p32(b + 4, n);
	p64(b + 8, pos);
	memcpy(b + 16, fid, 16);
	r = pide(c, O_READ, 49, (n + 65535) / 65536, 0xFFFFFFFFu);
	if (r == SMB_E_ESTADO && c->estado == ST_FIN)
		return 0;
	if (r)
		return r;
	if ((r = cuerpo(c, 17, F_READ, &x)) != 0)
		return r;
	desp = x[2];
	l = le32(x + 4);
	/* (SM-5) los datos, detrás de la cabecera y de los 16 del cuerpo: desde el 80 */
	if (l > n || !(p = trozo(c, F_READ, desp, l)))
		return falla(c, SMB_E_PROTOCOLO, "lo leído se sale de la respuesta (o es más de lo pedido)");
	memcpy(d, p, l);
	return (int)l;
}

int smb_escribir(struct smb_conex *c, const u8 fid[16], u64 pos, const u8 *d, u32 n)
{
	u8 *b = M(c) + CAB;
	const u8 *x;
	u32 hecho;
	int r;

	if (!c->listo)
		return SMB_E_DESCONECTADO;
	if (n > c->max_escribir)
		n = c->max_escribir;
	memset(b, 0, 48);
	p16(b, 49);
	p16(b + 2, CAB + 48);
	p32(b + 4, n);
	p64(b + 8, pos);
	memcpy(b + 16, fid, 16);
	memcpy(b + 48, d, n);
	r = pide(c, O_WRITE, 48 + (n ? n : 1), (n + 65535) / 65536, 0xFFFFFFFFu);
	if (r)
		return r;
	if ((r = cuerpo(c, 17, F_WRITE, &x)) != 0)
		return r;
	hecho = le32(x + 4);
	if (hecho > n)
		return falla(c, SMB_E_PROTOCOLO, "dice que ha escrito más de lo mandado");
	return (int)hecho;
}

int smb_listar(struct smb_conex *c, const u8 fid[16], int reiniciar, u8 *d, u32 cabe, u32 *n)
{
	static const u8 todo[2] = { '*', 0 };

	return smb_listar_patron(c, fid, reiniciar, todo, 2, d, cabe, n);
}

/* (SM-21) la lista de lo que casa con un patrón (UTF-16LE, np octetos, hasta
 * SMB_MAX_PATRON): el servidor filtra ([MS-SMB2] 2.2.33; los comodines, los
 * de [MS-FSA] 2.1.4.4: «*» cero o más letras, «?» una). El patrón vale desde
 * la primera lista de ese abierto ([MS-FSA] 2.1.5.6.3: Open.QueryPattern); se
 * manda igual en las siguientes. Si nada casa, la primera vez el servidor
 * dice STATUS_NO_SUCH_FILE y luego STATUS_NO_MORE_FILES: las dos son «no hay
 * más» (1). OJO: un servidor puede casar también el nombre corto, o no
 * filtrar: quien llama mira cada entrada. */
int smb_listar_patron(struct smb_conex *c, const u8 fid[16], int reiniciar, const u8 *patron, u32 np, u8 *d, u32 cabe, u32 *n)
{
	u8 *b = M(c) + CAB;
	const u8 *x, *p;
	u32 desp, l;
	int r;

	*n = 0;
	if (!c->listo)
		return SMB_E_DESCONECTADO;
	if (np < 2 || np > SMB_MAX_PATRON || (np & 1))
		return SMB_E_PROTOCOLO;
	if (cabe > c->max_trans)
		cabe = c->max_trans;
	memset(b, 0, 32);
	p16(b, 33);
	b[2] = 0x01;				/* FileDirectoryInformation */
	b[3] = reiniciar ? 1 : 0;		/* RESTART_SCANS */
	memcpy(b + 8, fid, 16);
	p16(b + 24, CAB + 32);
	p16(b + 26, (u16)np);
	p32(b + 28, cabe);
	memcpy(b + 32, patron, np);
	r = pide(c, O_QUERY_DIRECTORY, 32 + np, (cabe + 65535) / 65536, ST_NO_MAS);
	if (r == SMB_E_ESTADO && c->estado == ST_NO_ARCHIVO)
		return 1;
	if (r)
		return r;
	if (c->estado == ST_NO_MAS)
		return 1;
	if ((r = cuerpo(c, 9, F_QUERY_DIRECTORY, &x)) != 0)
		return r;
	desp = le16(x + 2);
	l = le32(x + 4);
	if (l > cabe || !(p = trozo(c, F_QUERY_DIRECTORY, desp, l)))
		return falla(c, SMB_E_PROTOCOLO, "la lista de la carpeta se sale de la respuesta");
	memcpy(d, p, l);
	*n = l;
	return 0;
}

int smb_poner(struct smb_conex *c, const u8 fid[16], u8 clase, const u8 *d, u32 n)
{
	u8 *b = M(c) + CAB;

	if (!c->listo)
		return SMB_E_DESCONECTADO;
	if (n > 2048)
		return SMB_E_PROTOCOLO;
	memset(b, 0, 32);
	p16(b, 33);
	b[2] = 1;				/* SMB2_0_INFO_FILE */
	b[3] = clase;
	p32(b + 4, n);
	p16(b + 8, CAB + 32);
	memcpy(b + 16, fid, 16);
	memcpy(b + 32, d, n);
	return pide(c, O_SET_INFO, 32 + n, 1, 0xFFFFFFFFu);
}

int smb_info_fs(struct smb_conex *c, const u8 fid[16], u8 clase, u8 *d, u32 cabe, u32 *n)
{
	u8 *b = M(c) + CAB;
	const u8 *x, *p;
	u32 desp, l;
	int r;

	*n = 0;
	if (!c->listo)
		return SMB_E_DESCONECTADO;
	memset(b, 0, 40);
	p16(b, 41);
	b[2] = 2;				/* SMB2_0_INFO_FILESYSTEM */
	b[3] = clase;
	p32(b + 4, cabe);
	memcpy(b + 24, fid, 16);
	r = pide(c, O_QUERY_INFO, 40, 1, 0xFFFFFFFFu);
	if (r)
		return r;
	if ((r = cuerpo(c, 9, F_QUERY_INFO, &x)) != 0)
		return r;
	desp = le16(x + 2);
	l = le32(x + 4);
	if (l > cabe || !(p = trozo(c, F_QUERY_INFO, desp, l)))
		return falla(c, SMB_E_PROTOCOLO, "la información del volumen se sale de la respuesta");
	memcpy(d, p, l);
	*n = l;
	return 0;
}

int smb_ioctl(struct smb_conex *c, const u8 fid[16], u32 ctl, const u8 *ent, u32 ne, u8 *sal, u32 cabe, u32 *ns)
{
	u8 *b = M(c) + CAB;
	const u8 *x, *p;
	u32 desp, l;
	int r;

	*ns = 0;
	if (c->tcp < 0)
		return SMB_E_DESCONECTADO;
	if (ne > 4096 || cabe > c->max_trans)
		return SMB_E_PROTOCOLO;
	memset(b, 0, 56);
	p16(b, 57);
	p32(b + 4, ctl);
	memcpy(b + 8, fid, 16);
	p32(b + 24, CAB + 56);
	p32(b + 28, ne);
	p32(b + 44, cabe);
	p32(b + 48, 1);				/* SMB2_0_IOCTL_IS_FSCTL */
	memcpy(b + 56, ent, ne);
	r = pide(c, O_IOCTL, 56 + ne, 1, ST_DESBORDA);
	if (r)
		return r;
	if ((r = cuerpo(c, 49, F_IOCTL, &x)) != 0)
		return r;
	desp = le32(x + 32);
	l = le32(x + 36);
	if (l > cabe || !(p = trozo(c, F_IOCTL, desp, l)))
		return falla(c, SMB_E_PROTOCOLO, "lo devuelto por IOCTL se sale de la respuesta");
	memcpy(sal, p, l);
	*ns = l;
	return 0;
}

int smb_eco(struct smb_conex *c)
{
	u8 *b = M(c) + CAB;

	memset(b, 0, 4);
	p16(b, 4);
	return pide(c, O_ECHO, 4, 1, 0xFFFFFFFFu);
}

/* para las pruebas: se mira una respuesta (d, n: el mensaje SMB2 sin la
 * cabecera de 4) como si llegara por la red, contra el pedido 0 */
int smb_mira_respuesta(struct smb_conex *c, const u8 *d, u32 n, u16 orden)
{
	const u8 *x;
	u32 desp, l;

	if (n > sizeof c->rx)
		return SMB_E_PROTOCOLO;
	memcpy(c->rx, d, n);
	c->n_rx = n;
	if (n < CAB || c->rx[0] != 0xFE)
		return SMB_E_PROTOCOLO;
	switch (orden) {
	case O_READ:
		if (cuerpo(c, 17, F_READ, &x))
			return SMB_E_PROTOCOLO;
		desp = x[2], l = le32(x + 4);
		return trozo(c, F_READ, desp, l) ? 0 : SMB_E_PROTOCOLO;
	case O_QUERY_DIRECTORY:
	case O_QUERY_INFO:
		if (cuerpo(c, 9, F_QUERY_INFO, &x))
			return SMB_E_PROTOCOLO;
		desp = le16(x + 2), l = le32(x + 4);
		return trozo(c, F_QUERY_INFO, desp, l) ? 0 : SMB_E_PROTOCOLO;
	case O_IOCTL:
		if (cuerpo(c, 49, F_IOCTL, &x))
			return SMB_E_PROTOCOLO;
		desp = le32(x + 32), l = le32(x + 36);
		return trozo(c, F_IOCTL, desp, l) ? 0 : SMB_E_PROTOCOLO;
	}
	return 0;
}
