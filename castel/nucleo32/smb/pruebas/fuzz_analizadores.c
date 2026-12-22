/* fuzz_analizadores.c - fuzzing en el anfitrión (con ASan y UBSan) de todo
 * lo que SMB.BIN lee de la red: las respuestas de SMB2 (una conversación
 * grabada del servidor de pruebas, mutada, entera: NEGOTIATE, SESSION_SETUP,
 * CREATE, READ, QUERY_DIRECTORY, IOCTL...), el CHALLENGE de NTLM y SPNEGO,
 * mDNS, NetBIOS, WS-Discovery y la respuesta de RPC de srvsvc. Además, unos
 * casos hechos a mano: bucles de compresión de DNS, XML con DTD o entidades.
 *   fuzz_analizadores VUELTAS SEMILLA [conversación.bin ...]
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../smb2.h"
#include "../ntlm.h"
#include "../descubre.h"
#include "../rpc.h"
#include "../nombres.h"
#include "comun.h"

static u64 rs = 88172645463325252ull;
static u32 azar32(void)
{
	rs ^= rs << 13, rs ^= rs >> 7, rs ^= rs << 17;
	return (u32)rs;
}
static void azar(u8 *d, u32 n) { while (n--) *d++ = (u8)azar32(); }
static u64 hora(void) { return 132000000000000000ull; }

/* muta d (n octetos, caben «cabe»): da el largo nuevo */
static u32 muta(u8 *d, u32 n, u32 cabe)
{
	int veces = 1 + (int)(azar32() % 8), i;
	static const u32 raros[] = { 0, 1, 2, 0x7f, 0x80, 0xff, 0x7fff, 0x8000, 0xffff, 0x10000, 0x7fffffff, 0x80000000u, 0xffffffffu, 64, 65, 4096, 65536 };

	for (i = 0; i < veces; i++) {
		u32 p = n ? azar32() % n : 0, k;
		switch (azar32() % 7) {
		case 0:
			if (n) d[p] ^= (u8)(1 << (azar32() % 8));
			break;
		case 1:
			if (n) d[p] = (u8)raros[azar32() % 6];
			break;
		case 2:
			if (p + 2 <= n) { k = raros[azar32() % 17]; d[p] = (u8)k, d[p + 1] = (u8)(k >> 8); }
			break;
		case 3:
			if (p + 4 <= n) { k = raros[azar32() % 17]; d[p] = (u8)k, d[p + 1] = (u8)(k >> 8), d[p + 2] = (u8)(k >> 16), d[p + 3] = (u8)(k >> 24); }
			break;
		case 4:			/* cortar */
			n = p;
			break;
		case 5:			/* meter octetos */
			k = 1 + azar32() % 16;
			if (n + k <= cabe) {
				memmove(d + p + k, d + p, n - p);
				azar(d + p, k);
				n += k;
			}
			break;
		case 6:			/* quitar */
			k = 1 + azar32() % 16;
			if (p + k <= n) {
				memmove(d + p, d + p + k, n - p - k);
				n -= k;
			}
			break;
		}
	}
	return n;
}

/* ---------------- el transporte de mentira para smb2.c ---------------- */
static u8 *flujo;
static u32 n_flujo, pos_flujo;
static int f_conectar(void *c, u32 ip, u32 p, u32 e) { (void)c, (void)ip, (void)p, (void)e; return 3; }
static int f_enviar(void *c, int h, const u8 *d, u32 n) { (void)c, (void)h, (void)d, (void)n; return 0; }
static int f_recibir(void *c, int h, u8 *d, u32 cabe, u32 e)
{
	u32 k;
	(void)c, (void)h, (void)e;
	if (pos_flujo >= n_flujo)
		return 0;
	k = 1 + azar32() % 3000;
	if (k > cabe) k = cabe;
	if (k > n_flujo - pos_flujo) k = n_flujo - pos_flujo;
	memcpy(d, flujo + pos_flujo, k);
	pos_flujo += k;
	return (int)k;
}
static void f_cerrar(void *c, int h) { (void)c, (void)h; }
static const struct smb_transporte FT = { 0, f_conectar, f_enviar, f_recibir, f_cerrar, azar, hora };
static struct smb_conex C;

static void una_conversacion(const u8 *semilla, u32 n, int mutar, int ipc)
{
	static u8 buf[1 << 20];
	static struct recurso rr[RPC_MAX];
	u8 fid[16], d[70000], nom[64];
	u32 l;
	int k;

	if (n > sizeof buf / 2)
		n = sizeof buf / 2;
	memcpy(buf, semilla, n);
	if (mutar)
		n = muta(buf, n, sizeof buf);
	flujo = buf, n_flujo = n, pos_flujo = 0;
	memset(&C, 0, sizeof C);
	strcpy(C.servidor, "127.0.0.1");
	strcpy(C.recurso, ipc ? "IPC$" : "intercambio");
	C.anonimo = 1;
	smb_prepara(&C, &FT);
	if (smb_entra(&C))
		return;
	if (ipc) {
		rpc_recursos(&C, rr, RPC_MAX);
		smb_sale(&C);
		return;
	}
	k = ruta_utf16("a\\b.txt", nom, sizeof nom);
	smb_crear(&C, nom, (u32)k, ACC_LEER, DISP_ABRIR, 0, 0, fid);
	smb_leer(&C, fid, 0, d, 65536);
	smb_escribir(&C, fid, 0, d, 100);
	smb_listar(&C, fid, 1, d, sizeof d, &l);
	smb_info_fs(&C, fid, 7, d, 64, &l);
	smb_cerrar(&C, fid, 0);
	smb_sale(&C);
}

/* ---------------- semillas hechas aquí ---------------- */
static int nombre_dns(u8 *d, int k, const char *t)
{
	while (*t) {
		int l = 0;
		while (t[l] && t[l] != '.') l++;
		d[k++] = (u8)l;
		memcpy(d + k, t, (size_t)l);
		k += l, t += l;
		if (*t) t++;
	}
	d[k++] = 0;
	return k;
}

static int semilla_mdns(u8 *d)
{
	int k = 12, ptr_smb, ptr_inst;
	memset(d, 0, 12);
	d[2] = 0x84, d[7] = 4;
	ptr_smb = k;
	k = nombre_dns(d, k, "_smb._tcp.local");
	d[k++] = 0, d[k++] = 12, d[k++] = 0, d[k++] = 1, k += 4;
	d[k++] = 0, d[k++] = 12;
	ptr_inst = k;
	d[k++] = 9, memcpy(d + k, "Raspberry", 9), k += 9;
	d[k++] = (u8)(0xC0 | ptr_smb >> 8), d[k++] = (u8)ptr_smb;
	/* SRV */
	d[k++] = (u8)(0xC0 | ptr_inst >> 8), d[k++] = (u8)ptr_inst;
	d[k++] = 0, d[k++] = 33, d[k++] = 0x80, d[k++] = 1, k += 4;
	d[k++] = 0, d[k++] = 6 + 17;
	d[k++] = 0, d[k++] = 0, d[k++] = 0, d[k++] = 0, d[k++] = 0x01, d[k++] = 0xBD;
	k = nombre_dns(d, k, "raspberry.local");
	/* TXT de _device-info */
	k = nombre_dns(d, k, "Raspberry._device-info._tcp.local");
	d[k++] = 0, d[k++] = 16, d[k++] = 0, d[k++] = 1, k += 4;
	d[k++] = 0, d[k++] = 13;
	d[k++] = 12, memcpy(d + k, "model=Xserve", 12), k += 12;
	/* A */
	k = nombre_dns(d, k, "raspberry.local");
	d[k++] = 0, d[k++] = 1, d[k++] = 0x80, d[k++] = 1, k += 4;
	d[k++] = 0, d[k++] = 4;
	d[k++] = 192, d[k++] = 168, d[k++] = 1, d[k++] = 50;
	return k;
}

static int semilla_nbns(u8 *d)
{
	int k, i;
	static const char *nombres[3] = { "RASPBERRY      ", "RASPBERRY      ", "WORKGROUP      " };
	static const u8 suf[3] = { 0x00, 0x20, 0x00 };
	k = nbns_pregunta(d, 200, 0x1234);
	d[2] = 0x84, d[3] = 0, d[5] = 0, d[7] = 1;
	k -= 4;
	d[k++] = 0, d[k++] = 0x21, d[k++] = 0, d[k++] = 1;
	k += 4;
	d[k++] = 0, d[k++] = (u8)(1 + 3 * 18 + 46);
	d[k++] = 3;
	for (i = 0; i < 3; i++) {
		memcpy(d + k, nombres[i], 15), d[k + 15] = suf[i];
		d[k + 16] = i == 2 ? 0x84 : 0x04, d[k + 17] = 0;
		k += 18;
	}
	memset(d + k, 0, 46);
	return k + 46;
}

static const char SEM_WSD[] =
	"<?xml version=\"1.0\" encoding=\"utf-8\"?><soap:Envelope xmlns:soap=\"http://www.w3.org/2003/05/soap-envelope\" "
	"xmlns:wsa=\"http://schemas.xmlsoap.org/ws/2004/08/addressing\" xmlns:wsd=\"http://schemas.xmlsoap.org/ws/2005/04/discovery\" "
	"xmlns:pub=\"http://schemas.microsoft.com/windows/pub/2005/07\"><soap:Header><wsa:To>http://schemas.xmlsoap.org/ws/2004/08/addressing/role/anonymous</wsa:To>"
	"<wsa:Action>http://schemas.xmlsoap.org/ws/2005/04/discovery/ProbeMatches</wsa:Action><wsa:MessageID>urn:uuid:1</wsa:MessageID>"
	"<!-- un comentario --><wsa:RelatesTo>urn:uuid:2</wsa:RelatesTo></soap:Header><soap:Body><wsd:ProbeMatches><wsd:ProbeMatch>"
	"<wsa:EndpointReference><wsa:Address>urn:uuid:3</wsa:Address></wsa:EndpointReference><wsd:Types>wsdp:Device pub:Computer</wsd:Types>"
	"<wsd:XAddrs>http://192.168.1.60:5357/3</wsd:XAddrs><wsd:MetadataVersion>1</wsd:MetadataVersion><pub:Computer>PORT&amp;TIL/Workgroup:CASA</pub:Computer>"
	"</wsd:ProbeMatch></wsd:ProbeMatches></soap:Body></soap:Envelope>";

static u8 *lee_archivo(const char *n, u32 *l)
{
	FILE *f = fopen(n, "rb");
	u8 *d;
	if (!f) return 0;
	fseek(f, 0, SEEK_END);
	*l = (u32)ftell(f);
	fseek(f, 0, SEEK_SET);
	d = malloc(*l + 1);
	if (fread(d, 1, *l, f) != *l) *l = 0;
	fclose(f);
	return d;
}

int main(int argc, char **argv)
{
	long vueltas = argc > 1 ? atol(argv[1]) : 10000, v;
	static u8 b[20000], sm[600], sn[300], st[4096];
	static struct entorno z;
	static struct recurso rr[RPC_MAX];
	char t[300];
	int nm, nn, i;
	u32 n;
	u32 ip = 192 | 168 << 8 | 1 << 16 | 50u << 24;
	long ntlm_bien = 0, ntlm_grande = 0;

	rs ^= (u64)(argc > 2 ? atol(argv[2]) : time(0)) * 0x9E3779B97F4A7C15ull;
	/* ---- casos hechos a mano ---- */
	nm = semilla_mdns(sm);
	memset(&z, 0, sizeof z);
	cierto("mDNS: la semilla se entiende", mdns_lee(&z, ip, sm, nm) == 0 && z.n == 1 && (z.e[0].que & EQ_SMB) && z.e[0].puerto_smb == 445 && !strcmp(z.e[0].nombre, "Raspberry") && !strcmp(z.e[0].modelo, "Xserve"));
	{
		u8 q[64] = { 0, 0, 0x84, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0xC0, 12, 0, 1, 0, 1 };
		cierto("DNS: un puntero a sí mismo no cuelga", dns_nombre(q, 18, 12, t, sizeof t) == -1);
		q[12] = 3, q[13] = 'a', q[14] = 'b', q[15] = 'c', q[16] = 0xC0, q[17] = 12;
		cierto("DNS: un bucle de dos no cuelga", dns_nombre(q, 18, 12, t, sizeof t) == -1);
		q[12] = 0xC0, q[13] = 20;
		cierto("DNS: un puntero hacia delante se rechaza", dns_nombre(q, 30, 12, t, sizeof t) == -1);
		q[12] = 0xC0, q[13] = 200;
		cierto("DNS: un puntero fuera del paquete se rechaza", dns_nombre(q, 30, 12, t, sizeof t) == -1);
		q[12] = 60;
		cierto("DNS: una etiqueta más larga que el paquete se rechaza", dns_nombre(q, 30, 12, t, sizeof t) == -1);
	}
	nn = semilla_nbns(sn);
	memset(&z, 0, sizeof z);
	cierto("NBNS: la semilla se entiende", nbns_lee(&z, ip, sn, nn) == 0 && z.n == 1 && !strcmp(z.e[0].nombre, "RASPBERRY") && !strcmp(z.e[0].grupo, "WORKGROUP") && (z.e[0].que & EQ_SMB));
	memset(&z, 0, sizeof z);
	cierto("WSD: la semilla se entiende", wsd_lee(&z, ip, (const u8 *)SEM_WSD, (int)strlen(SEM_WSD)) == 0 && z.n == 1 && (z.e[0].que & EQ_PUESTO) && !strcmp(z.e[0].nombre, "PORT&TIL"));
	{
		static const char dtd[] = "<?xml version=\"1.0\"?><!DOCTYPE a [<!ENTITY x \"yyyy\">]><a><Action>x/ProbeMatches</Action></a>";
		static const char ent[] = "<a><Action>&x;/ProbeMatches</Action></a>";
		static const char abierto[] = "<a><Action>x/ProbeMatches";
		static const char cdata[] = "<a><![CDATA[<Action>x/ProbeMatches</Action>]]></a>";
		memset(&z, 0, sizeof z);
		cierto("WSD: un DOCTYPE (con entidades) se rechaza", wsd_lee(&z, ip, (const u8 *)dtd, (int)strlen(dtd)) < 0 && z.n == 0);
		cierto("WSD: una entidad que no es de las cinco se rechaza", wsd_lee(&z, ip, (const u8 *)ent, (int)strlen(ent)) < 0);
		cierto("WSD: un elemento sin cerrar se rechaza", wsd_lee(&z, ip, (const u8 *)abierto, (int)strlen(abierto)) < 0);
		cierto("WSD: CDATA no se admite", wsd_lee(&z, ip, (const u8 *)cdata, (int)strlen(cdata)) < 0);
	}
	{
		/* la respuesta de RPC que da el servidor de pruebas (dos recursos) */
		static const u8 resp[] = {
			1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 2, 0, 2, 0, 0, 0, 4, 0, 2, 0, 2, 0, 0, 0,
			8, 0, 2, 0, 0, 0, 0, 0, 12, 0, 2, 0, 16, 0, 2, 0, 3, 0, 0, 0x80, 20, 0, 2, 0,
			2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 'A', 0, 0, 0,
			1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			5, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 'I', 0, 'P', 0, 'C', 0, '$', 0, 0, 0, 0, 0,
			1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
			2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
		memcpy(st, resp, sizeof resp);
		i = rpc_lee_lista(st, sizeof resp, rr, RPC_MAX);
		cierto("RPC: la lista se entiende", i == 2 && !strcmp(rr[0].nombre, "A") && !strcmp(rr[1].nombre, "IPC$") && rr[1].tipo == 0x80000003u);
		st[20] = 0xff, st[21] = 0xff;	/* un contador enorme */
		cierto("RPC: un contador que no cabe se rechaza", rpc_lee_lista(st, sizeof resp, rr, RPC_MAX) < 0);
		memcpy(st, resp, sizeof resp);
		st[56] = 0x40;			/* una cadena de 64 letras en 4 octetos */
		cierto("RPC: una cadena más larga que la respuesta se rechaza", rpc_lee_lista(st, sizeof resp, rr, RPC_MAX) < 0);
		memcpy(st, resp, sizeof resp);
		i = rpc_lee_lista(st, sizeof resp, rr, 1);
		cierto("RPC: con sitio para uno, uno (y nada se escribe de más)", i == 1);
	}
	/* ---- fuzzing ---- */
	for (v = 0; v < vueltas; v++) {
		u32 sel = azar32() % 6;
		memset(&z, 0, sizeof z);
		if (sel == 0) {
			memcpy(b, sm, (size_t)nm); n = muta(b, (u32)nm, sizeof b);
			mdns_lee(&z, ip, b, (int)n);
		} else if (sel == 1) {
			memcpy(b, sn, (size_t)nn); n = muta(b, (u32)nn, sizeof b);
			nbns_lee(&z, ip, b, (int)n);
		} else if (sel == 2) {
			n = (u32)strlen(SEM_WSD); memcpy(b, SEM_WSD, n); n = muta(b, n, sizeof b);
			wsd_lee(&z, ip, b, (int)n);
		} else if (sel == 3) {
			n = azar32() % 1500; azar(b, n);
			if (azar32() & 1) b[2] |= 0x80;
			mdns_lee(&z, ip, b, (int)n); nbns_lee(&z, ip, b, (int)n); wsd_lee(&z, ip, b, (int)n);
			rpc_lee_lista(b, n, rr, RPC_MAX); rpc_junta(b, n, 2, st, sizeof st); rpc_junta(b, n, 12, 0, 0);
		} else if (sel == 4) {
			static const u8 resp0[] = { 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 2, 0, 1, 0, 0, 0, 4, 0, 2, 0, 1, 0, 0, 0, 8, 0, 2, 0, 0, 0, 0, 0, 12, 0, 2, 0,
				2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 'A', 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
			memcpy(b, resp0, sizeof resp0); n = muta(b, sizeof resp0, sizeof b);
			rpc_lee_lista(b, n, rr, (int)(azar32() % 4));
		} else {
			/* un CHALLENGE de NTLM mutado dentro de SPNEGO */
			static struct ntlm nt;
			static u8 tok[3000], resp[2600];	/* (resp: 21 de SPNEGO y hasta 2.400 de reto) */
			u8 h[16] = { 0 };
			static const u8 reto[] = { 0x4e, 0x54, 0x4c, 0x4d, 0x53, 0x53, 0x50, 0, 2, 0, 0, 0, 0x0e, 0, 0x0e, 0, 0x38, 0, 0, 0,
				0x15, 0x82, 0x8a, 0xe2, 1, 2, 3, 4, 5, 6, 7, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0x24, 0, 0x24, 0, 0x46, 0, 0, 0,
				10, 0, 0, 0, 0, 0, 0, 15, 'P', 0, 'R', 0, 'U', 0, 'E', 0, 'B', 0, 'A', 0, 'S', 0,
				2, 0, 0x0e, 0, 'P', 0, 'R', 0, 'U', 0, 'E', 0, 'B', 0, 'A', 0, 'S', 0, 7, 0, 8, 0, 1, 2, 3, 4, 5, 6, 7, 8, 1, 0, 2, 0, 'S', 0, 6, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
			/* (SM-6) los SPN: el corto, el más largo que hace smb2.c (79) y el tope de ntlm.c (100) */
			static const char *const spns[3] = { "cifs/x",
				"cifs/abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuv",
				"cifs/abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopq" };
			u32 k = sizeof reto, que = azar32() % 4;
			if (que < 2) {
				memcpy(b, reto, k);
				k = muta(b, k, 2400);
			} else {
				/* la semilla grande: la información del destino, de 1.100 a
				 * 1.500 octetos (alrededor de lo que cabe en ntlm.c, 1.400
				 * con lo que añade el cliente), en uno o en muchos AV_PAIR;
				 * la mitad de las veces sin mutar, para dar con la raya */
				u32 quiere = 1100 + azar32() % 401, ni = 0, con_hora = azar32() & 1;
				u8 *av = b + 56;
				memcpy(b, reto, 56);
				b[12] = b[13] = b[14] = b[15] = 0;	/* TargetName vacío */
				if (con_hora) {
					av[0] = 7, av[1] = 0, av[2] = 8, av[3] = 0;
					azar(av + 4, 8);
					ni = 12;
				}
				while (ni + 4 < quiere) {
					static const u8 tipos[6] = { 1, 2, 3, 4, 5, 8 };
					u32 ln = (que == 2) ? quiere - ni - 4 : azar32() % 120;
					if (ln > quiere - ni - 4)
						ln = quiere - ni - 4;
					av[ni] = tipos[azar32() % 6], av[ni + 1] = 0, av[ni + 2] = (u8)ln, av[ni + 3] = (u8)(ln >> 8);
					memset(av + ni + 4, 'A', ln);
					ni += 4 + ln;
				}
				memset(av + ni, 0, 4);
				ni += 4;
				b[40] = b[42] = (u8)ni, b[41] = b[43] = (u8)(ni >> 8);
				b[44] = 56, b[45] = b[46] = b[47] = 0;
				k = 56 + ni;
				if (azar32() & 1)
					k = muta(b, k, 2400);
			}
			/* a1 82 LL LL 30 82 LL LL a0 03 0a 01 01 a2 82 LL LL 04 82 LL LL ... */
			n = 0;
			resp[n++] = 0xa1, resp[n++] = 0x82, resp[n++] = (u8)((k + 17) >> 8), resp[n++] = (u8)(k + 17);
			resp[n++] = 0x30, resp[n++] = 0x82, resp[n++] = (u8)((k + 13) >> 8), resp[n++] = (u8)(k + 13);
			resp[n++] = 0xa0, resp[n++] = 3, resp[n++] = 0x0a, resp[n++] = 1, resp[n++] = 1;
			resp[n++] = 0xa2, resp[n++] = 0x82, resp[n++] = (u8)((k + 4) >> 8), resp[n++] = (u8)(k + 4);
			resp[n++] = 0x04, resp[n++] = 0x82, resp[n++] = (u8)(k >> 8), resp[n++] = (u8)k;
			memcpy(resp + n, b, k);
			n += k;
			if (que < 2 && (azar32() & 1)) n = muta(resp, n, sizeof resp);
			memset(&nt, 0, sizeof nt);
			spnego_inicio(&nt, tok, sizeof tok);
			{
				int e = spnego_autentica(&nt, resp, n, (azar32() % 4) ? "usuario" : "", "DOM", h, "HISPA", spns[azar32() % 3], hora(), azar, tok,
							 (azar32() % 8) ? NTLM_TOPE_TOKEN : azar32() % 3000);
				if (e > 0) ntlm_bien++;
				else if (e == NTLM_RETO_GRANDE) ntlm_grande++;
			}
			spnego_final(&nt, resp, n);
		}
	}
	if (vueltas >= 10000)
		cierto("NTLM: la semilla grande llega a los dos lados de la raya (retos que entran y retos que no caben)", ntlm_bien > 0 && ntlm_grande > 0);
	printf("   (NTLM: %ld retos que entran, %ld que no caben)\n", ntlm_bien, ntlm_grande);
	/* ---- las conversaciones de SMB2 grabadas ---- */
	for (i = 3; i < argc; i++) {
		u8 *s = lee_archivo(argv[i], &n);
		long w;
		if (!s) continue;
		int ipc = strstr(argv[i], "ipc") != 0;
		una_conversacion(s, n, 0, ipc);
		cierto("SMB2: la conversación grabada, sin mutar, entra", C.dialecto != 0);
		for (w = 0; w < vueltas / 4; w++)
			una_conversacion(s, n, 1, ipc);
		free(s);
	}
	printf("== fuzzing: %ld vueltas (repartidas entre los analizadores; y VUELTAS/4 conversaciones mutadas por grabación); %d bien, %d mal ==\n", vueltas, bien, mal);
	return mal != 0;
}
