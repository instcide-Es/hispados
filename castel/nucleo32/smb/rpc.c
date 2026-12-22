/* rpc.c - SMB.BIN: la lista de recursos compartidos de un equipo, con
 * NetrShareEnum (opnum 15, nivel 1) de srvsvc ([MS-SRVS] 3.1.4.8, 2.2.4.38
 * y 2.2.4.23) por DCE/RPC orientado a conexión (C706 12.6: bind, bind_ack,
 * request, response; NDR de C706 14) sobre la tubería \PIPE\srvsvc del
 * recurso IPC$ ([MS-SMB2] 3.2.4.20.1 FSCTL_PIPE_TRANSCEIVE). Sin
 * autenticación de RPC: va dentro de la sesión SMB (firmada si hay clave).
 * Lo que llega se lee con los límites de lo recibido: cada puntero, cada
 * contador y cada cadena.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "rpc.h"
#include "nombres.h"

void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
size_t strlen(const char *);

static u32 le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u16 le16(const u8 *p) { return (u16)(p[0] | p[1] << 8); }
static void p16(u8 *p, u32 v) { p[0] = (u8)v, p[1] = (u8)(v >> 8); }
static void p32(u8 *p, u32 v) { p16(p, v), p16(p + 2, v >> 16); }

/* srvsvc 4b324fc8-1670-01d3-1278-5a47bf6ee188 v3.0 y NDR 8a885d04-1ceb-11c9-9fe8-08002b104860 v2 */
static const u8 SRVSVC[20] = { 0xc8, 0x4f, 0x32, 0x4b, 0x70, 0x16, 0xd3, 0x01, 0x12, 0x78, 0x5a, 0x47, 0xbf, 0x6e, 0xe1, 0x88, 3, 0, 0, 0 };
static const u8 NDR[20] = { 0x04, 0x5d, 0x88, 0x8a, 0xeb, 0x1c, 0xc9, 0x11, 0x9f, 0xe8, 0x08, 0x00, 0x2b, 0x10, 0x48, 0x60, 2, 0, 0, 0 };

static void cabecera(u8 *d, u8 tipo, u32 largo, u32 llamada)
{
	d[0] = 5, d[1] = 0, d[2] = tipo, d[3] = 3;	/* primero y último trozo */
	d[4] = 0x10, d[5] = d[6] = d[7] = 0;		/* little endian, ASCII, IEEE */
	p16(d + 8, largo);
	p16(d + 10, 0);
	p32(d + 12, llamada);
}

int rpc_bind(u8 *d)
{
	cabecera(d, 11, 72, 1);
	p16(d + 16, 4280), p16(d + 18, 4280), p32(d + 20, 0);
	d[24] = 1, d[25] = d[26] = d[27] = 0;
	p16(d + 28, 0), d[30] = 1, d[31] = 0;
	memcpy(d + 32, SRVSVC, 20);
	memcpy(d + 52, NDR, 20);
	return 72;
}

/* una cadena de NDR (conformant varying, UTF-16) */
static int pon_cadena(u8 *d, int k, const char *t)
{
	u16 u[80];
	int n = a_utf16(t, u, 79), i;

	if (n < 0)
		n = 0;
	u[n++] = 0;
	p32(d + k, (u32)n), p32(d + k + 4, 0), p32(d + k + 8, (u32)n);
	k += 12;
	for (i = 0; i < n; i++, k += 2)
		p16(d + k, u[i]);
	while (k & 3)
		d[k++] = 0;
	return k;
}

int rpc_pide_lista(u8 *d, const char *servidor)
{
	char t[80];
	int k = 24, i;

	t[0] = t[1] = '\\';
	for (i = 0; servidor[i] && i < 70; i++)
		t[2 + i] = servidor[i];
	t[2 + i] = 0;
	p32(d + k, 0x00020000), k += 4;		/* ServerName: puntero único */
	k = pon_cadena(d, k, t);
	p32(d + k, 1), k += 4;			/* Level */
	p32(d + k, 1), k += 4;			/* la unión: nivel 1 */
	p32(d + k, 0x00020004), k += 4;		/* el SHARE_INFO_1_CONTAINER */
	p32(d + k, 0), k += 4;			/* EntriesRead */
	p32(d + k, 0), k += 4;			/* Buffer: nulo */
	p32(d + k, 0xFFFFFFFFu), k += 4;	/* PreferedMaximumLength */
	p32(d + k, 0x00020008), k += 4;		/* ResumeHandle */
	p32(d + k, 0), k += 4;
	cabecera(d, 0, (u32)k, 2);
	p32(d + 16, (u32)(k - 24));
	p16(d + 20, 0);
	p16(d + 22, 15);
	return k;
}

/* lee una cadena de NDR en [*p, n): a la 437 */
static int lee_cadena(const u8 *d, u32 n, u32 *p, char *t, int cabe)
{
	u32 max, desp, real;

	if (*p + 12 > n)
		return -1;
	max = le32(d + *p), desp = le32(d + *p + 4), real = le32(d + *p + 8);
	if (desp != 0 || real > max || real > 1024 || real > (n - *p - 12) / 2)
		return -1;
	utf16_a_437(d + *p + 12, (int)(real ? (real - (le16(d + *p + 12 + 2 * (real - 1)) == 0)) * 2 : 0), t, cabe);
	*p += 12 + 2 * real;
	*p = (*p + 3) & ~3u;
	return 0;
}

int rpc_lee_lista(const u8 *d, u32 n, struct recurso *r, int max)
{
	u32 p = 0, cuantos, i, ptr_arr, cuenta;
	u32 pn[RPC_MAX], pc[RPC_MAX];
	int k;

	if (n < 20)
		return RPC_E_MAL;
	if (le32(d) != 1 || le32(d + 4) != 1)
		return RPC_E_MAL;
	if (le32(d + 8) == 0)
		return RPC_E_MAL;
	cuantos = le32(d + 12);
	ptr_arr = le32(d + 16);
	p = 20;
	if (!ptr_arr) {
		if (n >= 24 && le32(d + n - 4) != 0)
			return RPC_E_NEGADO;
		return 0;
	}
	if (p + 4 > n)
		return RPC_E_MAL;
	cuenta = le32(d + p);
	p += 4;
	if (cuenta != cuantos || cuenta > RPC_MAX || cuenta > (n - p) / 12)
		return RPC_E_MAL;
	for (i = 0; i < cuenta; i++, p += 12) {
		pn[i] = le32(d + p);
		if ((int)i < max) {
			r[i].tipo = le32(d + p + 4);
			r[i].nombre[0] = r[i].comentario[0] = 0;
		}
		pc[i] = le32(d + p + 8);
	}
	for (i = 0; i < cuenta; i++) {
		char basura[2];
		int dentro = (int)i < max;
		if (pn[i] && lee_cadena(d, n, &p, dentro ? r[i].nombre : basura, dentro ? (int)sizeof r[i].nombre : 2))
			return RPC_E_MAL;
		if (pc[i] && lee_cadena(d, n, &p, dentro ? r[i].comentario : basura, dentro ? (int)sizeof r[i].comentario : 2))
			return RPC_E_MAL;
	}
	k = (int)cuenta < max ? (int)cuenta : max;
	/* TotalEntries, ResumeHandle (puntero y, si va, el valor) y el WERROR */
	if (p + 8 > n)
		return RPC_E_MAL;
	p += 4;
	if (le32(d + p)) {
		p += 8;
	} else {
		p += 4;
	}
	if (p + 4 > n)
		return RPC_E_MAL;
	if (le32(d + p) != 0)
		return RPC_E_NEGADO;
	return k;
}

/* junta los trozos de una respuesta de RPC (C706 12.6.4.10) en «stub»: da
 * cuántos octetos, o < 0 */
int rpc_junta(const u8 *d, u32 n, u8 tipo, u8 *stub, u32 cabe)
{
	u32 p = 0, k = 0, vueltas = 0;

	while (p < n && vueltas++ < 64) {
		u32 lt, la;
		if (p + 24 > n)
			return RPC_E_MAL;
		if (d[p] != 5 || d[p + 1] != 0 || d[p + 4] != 0x10)
			return RPC_E_MAL;
		if (d[p + 2] == 3)
			return RPC_E_NEGADO;		/* fault */
		if (d[p + 2] != tipo)
			return RPC_E_MAL;
		lt = le16(d + p + 8);
		la = le16(d + p + 10);
		if (lt < 24 || lt > n - p || la > lt - 24)
			return RPC_E_MAL;
		if (tipo == 12) {			/* bind_ack: entero */
			u32 lsec, q;
			if (lt < 26)
				return RPC_E_MAL;
			lsec = le16(d + p + 24);
			q = 26 + lsec;
			q = (q + 3) & ~3u;
			if (q + 4 > lt)
				return RPC_E_MAL;
			if (d[p + q] < 1 || q + 4 + 24 > lt || le16(d + p + q + 4) != 0)
				return RPC_E_NEGADO;	/* el contexto 0, rechazado */
			return 0;
		}
		if (lt - 24 - la > cabe - k)
			return RPC_E_MAL;
		memcpy(stub + k, d + p + 24, lt - 24 - la);
		k += lt - 24 - la;
		p += lt;
		if (d[p - lt + 3] & 2)
			return (int)k;		/* el último trozo */
	}
	return RPC_E_MAL;
}

int rpc_recursos(struct smb_conex *c, struct recurso *r, int max)
{
	static u8 pdu[4096], resp[SMB_TOPE_DATOS], stub[SMB_TOPE_DATOS];
	u8 fid[16], nombre[12];
	u32 ns = 0, total;
	int n, x;

	n = ruta_utf16("srvsvc", nombre, sizeof nombre);
	x = smb_crear(c, nombre, (u32)n, ACC_TUBERIA, DISP_ABRIR, 0, 0, fid);
	if (x)
		return x;
	n = rpc_bind(pdu);
	x = smb_escribir(c, fid, 0, pdu, (u32)n);
	if (x == n) {
		x = smb_leer(c, fid, 0, resp, 4280);
		if (x > 0)
			x = rpc_junta(resp, (u32)x, 12, 0, 0);
		else
			x = RPC_E_MAL;
	} else if (x >= 0)
		x = RPC_E_MAL;
	if (!x) {
		n = rpc_pide_lista(pdu, c->servidor);
		x = smb_ioctl(c, fid, 0x0011C017u, pdu, (u32)n, resp, 4280, &ns);
		total = ns;
		/* con STATUS_BUFFER_OVERFLOW queda más: se lee de la tubería */
		while (!x && c->estado == ST_DESBORDA && total + 4280 <= sizeof resp) {
			int l = smb_leer(c, fid, 0, resp + total, 4280);
			if (l <= 0)
				break;
			total += (u32)l;
			if (c->estado != ST_DESBORDA)
				break;
		}
		if (!x) {
			x = rpc_junta(resp, total, 2, stub, sizeof stub);
			if (x >= 0)
				x = rpc_lee_lista(stub, (u32)x, r, max);
		}
	}
	smb_cerrar(c, fid, 0);
	return x;
}
