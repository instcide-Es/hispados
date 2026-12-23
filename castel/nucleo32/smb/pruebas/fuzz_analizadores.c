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
#include "secuencia.h"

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

static long nombres_dados, nombres_malos, listas_casadas, listas_malas;

static void una_conversacion(const u8 *semilla, u32 n, int mutar, int ipc)
{
	static u8 buf[1 << 20];
	static struct recurso rr[RPC_MAX];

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
	secuencia_archivos(&C);		/* (lo mismo que se grabó: secuencia.h) */
}

/* ---------------- respuestas hechas a mano (SM-3, SM-4 y SM-5) ---------------- */
/* una conexión ya hecha, sin firma (como de invitado), lista para un pedido (el número 0) */
static void conex_hecha(void)
{
	memset(&C, 0, sizeof C);
	smb_prepara(&C, &FT);
	C.tcp = 3, C.listo = 1, C.dialecto = 0x311;
	C.max_leer = C.max_escribir = C.max_trans = 65536;
}

/* la respuesta que va a leer el próximo pedido: cabecera de SMB2 (orden,
 * estado, mensaje 0) y «n» octetos de cuerpo, con los 4 del transporte */
static u8 una_resp[4 + 52 + 64 + 512];
static void respuesta(u16 orden, const u8 *cuerpo, u32 n)
{
	u8 *m = una_resp + 4;
	memset(una_resp, 0, sizeof una_resp);
	una_resp[2] = (u8)((64 + n) >> 8), una_resp[3] = (u8)(64 + n);
	m[0] = 0xFE, m[1] = 'S', m[2] = 'M', m[3] = 'B', m[4] = 64;
	m[12] = (u8)orden, m[16] = 1;
	memcpy(m + 64, cuerpo, n);
	flujo = una_resp, n_flujo = 4 + 64 + n, pos_flujo = 0;
}

/* READ: StructureSize 17, DataOffset, DataLength, y «DATO» detrás de los 16 del cuerpo */
static int lee_con(u32 desp, u32 largo, u32 cuerpo_n, u8 *d)
{
	u8 b[64], fid[16] = { 0 };
	memset(b, 0, sizeof b);
	b[0] = 17, b[2] = (u8)desp, b[4] = (u8)largo;
	memcpy(b + 16, "DATO", 4);
	conex_hecha();
	respuesta(8, b, cuerpo_n);
	memset(d, 0, 16);
	return smb_leer(&C, fid, 0, d, 16);
}

static int ioctl_con(u32 desp, u32 largo, u32 cuerpo_n, u8 *d, u32 *ns)
{
	u8 b[64], fid[16] = { 0 };
	memset(b, 0, sizeof b);
	b[0] = 49, b[32] = (u8)desp, b[36] = (u8)largo;
	memcpy(b + 48, "DATO", 4);
	conex_hecha();
	/* (restos de otro mensaje en el búfer: un desplazamiento y un largo «buenos») */
	C.rx[64 + 32] = 112, C.rx[64 + 36] = 4, memcpy(C.rx + 112, "VIEJ", 4);
	respuesta(11, b, cuerpo_n);
	memset(d, 0, 16);
	return smb_ioctl(&C, fid, 0x0011C017u, (const u8 *)"x", 1, d, 16, ns);
}

static int lista_con(int info, u32 desp, u32 largo, u32 cuerpo_n, u8 *d, u32 *ns)
{
	u8 b[64], fid[16] = { 0 };
	memset(b, 0, sizeof b);
	b[0] = 9, b[2] = (u8)desp, b[4] = (u8)largo;
	memcpy(b + 8, "DATO", 4);
	conex_hecha();
	respuesta(info ? 16 : 14, b, cuerpo_n);
	memset(d, 0, 16);
	return info ? smb_info_fs(&C, fid, 7, d, 16, ns) : smb_listar(&C, fid, 1, d, 16, ns);
}

static void casos_smb2(void)
{
	u8 d[32], b[64], fid[16] = { 0 };
	u32 ns, num;
	int r;

	/* SM-5: los datos, detrás de la cabecera y de la parte fija del cuerpo */
	r = lee_con(80, 4, 20, d);
	cierto("SMB2 READ: los datos en el 80 (detrás de la cabecera y los 16 del cuerpo): se leen", r == 4 && !memcmp(d, "DATO", 4));
	cierto("SMB2 READ: DataOffset 0 (daría la cabecera, «FE S M B», como datos): se rechaza", lee_con(0, 4, 20, d) == SMB_E_PROTOCOLO && d[0] == 0);
	cierto("SMB2 READ: DataOffset 64 y 79 (dentro del cuerpo): se rechazan", lee_con(64, 4, 20, d) == SMB_E_PROTOCOLO && lee_con(79, 4, 20, d) == SMB_E_PROTOCOLO);
	cierto("SMB2 READ: los datos se salen de lo recibido: se rechaza", lee_con(81, 4, 20, d) == SMB_E_PROTOCOLO && lee_con(80, 5, 20, d) == SMB_E_PROTOCOLO);
	cierto("SMB2 READ: sin datos (largo 0), el desplazamiento da igual: 0 leídos", lee_con(0, 0, 16, d) == 0 && lee_con(255, 0, 16, d) == 0);
	/* SM-3: la parte fija del cuerpo, entera */
	cierto("SMB2 READ: un cuerpo de 8 o de 15 octetos (la parte fija son 16): se rechaza", lee_con(80, 4, 8, d) == SMB_E_PROTOCOLO && lee_con(80, 4, 15, d) == SMB_E_PROTOCOLO);
	r = ioctl_con(112, 4, 52, d, &ns);
	cierto("SMB2 IOCTL: la salida en el 112 (64 + 48): se da", r == 0 && ns == 4 && !memcmp(d, "DATO", 4));
	cierto("SMB2 IOCTL: un cuerpo de 8, de 32 o de 47 octetos (son 48): se rechaza, no se decide con restos de otro mensaje",
	       ioctl_con(112, 4, 8, d, &ns) == SMB_E_PROTOCOLO && ns == 0 && ioctl_con(112, 4, 32, d, &ns) == SMB_E_PROTOCOLO &&
	       ioctl_con(112, 4, 47, d, &ns) == SMB_E_PROTOCOLO && d[0] == 0);
	cierto("SMB2 IOCTL: la salida dentro de la cabecera o del cuerpo (0, 64, 111): se rechaza",
	       ioctl_con(0, 4, 52, d, &ns) == SMB_E_PROTOCOLO && ioctl_con(64, 4, 52, d, &ns) == SMB_E_PROTOCOLO && ioctl_con(111, 4, 52, d, &ns) == SMB_E_PROTOCOLO);
	r = lista_con(0, 72, 4, 12, d, &ns);
	cierto("SMB2 QUERY_DIRECTORY: la lista en el 72 (64 + 8): se da; en el 0 o en el 71, se rechaza",
	       r == 0 && ns == 4 && !memcmp(d, "DATO", 4) && lista_con(0, 0, 4, 12, d, &ns) == SMB_E_PROTOCOLO && lista_con(0, 71, 4, 12, d, &ns) == SMB_E_PROTOCOLO);
	r = lista_con(1, 72, 4, 12, d, &ns);
	cierto("SMB2 QUERY_INFO: lo mismo", r == 0 && ns == 4 && lista_con(1, 64, 4, 12, d, &ns) == SMB_E_PROTOCOLO && lista_con(1, 72, 4, 7, d, &ns) == SMB_E_PROTOCOLO);
	memset(b, 0, sizeof b);
	b[0] = 16, b[2] = 1;
	conex_hecha(), respuesta(3, b, 16);
	r = smb_arbol(&C, "otro", &num);
	conex_hecha(), respuesta(3, b, 8);
	cierto("SMB2 TREE_CONNECT: con sus 16 octetos, vale; con 8, se rechaza", r == 0 && smb_arbol(&C, "otro", &num) == SMB_E_PROTOCOLO);
	b[0] = 17, b[4] = 5;
	conex_hecha(), respuesta(9, b, 16);
	r = smb_escribir(&C, fid, 0, (const u8 *)"12345", 5);
	conex_hecha(), respuesta(9, b, 8);
	cierto("SMB2 WRITE: con sus 16 octetos, vale; con 8, se rechaza", r == 5 && smb_escribir(&C, fid, 0, (const u8 *)"12345", 5) == SMB_E_PROTOCOLO);
	/* SM-4: una respuesta «cifrada» sin claves de cifrado. Con el cifrado
	 * acordado y número de sesión pero sin claves (de invitado, o antes de
	 * derivarlas) la clave son ceros: cualquiera la sabe hacer */
	{
		static u8 t[4 + 52 + 64 + 20];
		u8 cero[16] = { 0 }, *th = t + 4, *m = t + 4 + 52;
		int cifra;
		for (cifra = 1; cifra <= 2; cifra++) {
			int con;
			for (con = 0; con <= 1; con++) {
				memset(t, 0, sizeof t);
				t[3] = 52 + 64 + 20;
				m[0] = 0xFE, m[1] = 'S', m[2] = 'M', m[3] = 'B', m[4] = 64, m[12] = 8, m[16] = 1;
				m[64] = 17, m[66] = 80, m[68] = 4, memcpy(m + 80, "DATO", 4);
				th[0] = 0xFD, th[1] = 'S', th[2] = 'M', th[3] = 'B';
				th[20] = 9, th[36] = 64 + 20, th[42] = 1, th[44] = 5;
				if (cifra == 2) gcm_cifra(cero, th + 20, th + 20, 32, m, 64 + 20, th + 4);
				else ccm_cifra(cero, th + 20, 11, th + 20, 32, m, 64 + 20, th + 4, 16);
				conex_hecha();
				C.cifra = (u16)cifra, C.sesion = 5, C.claves_cifrado = con;
				flujo = t, n_flujo = sizeof t, pos_flujo = 0;
				memset(d, 0, 16);
				r = smb_leer(&C, fid, 0, d, 16);
				if (con)
					cierto(cifra == 2 ? "SMB2: con claves de cifrado (GCM), la respuesta cifrada se abre" : "SMB2: con claves de cifrado (CCM), la respuesta cifrada se abre", r == 4 && !memcmp(d, "DATO", 4));
				else
					cierto(cifra == 2 ? "SMB2: sin claves de cifrado, una respuesta «cifrada» (GCM, con la clave a ceros) no se acepta" : "SMB2: sin claves de cifrado, una respuesta «cifrada» (CCM, con la clave a ceros) no se acepta",
					       r == SMB_E_PROTOCOLO && d[0] == 0);
			}
		}
	}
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
	{
		/* la respuesta a la pregunta por un nombre (RFC 1002 4.2.13), en un
		 * búfer justo (malloc: ASan ve si se lee un octeto de más) */
		static const u8 r0[] = { 0x12, 0x34, 0x85, 0x00, 0, 0, 0, 1, 0, 0, 0, 0, 0xC0, 12, 0, 0x20, 0, 1, 0, 0, 0, 60, 0, 6, 0, 0, 192, 168, 1, 77 };
		u8 *j = malloc(sizeof r0), *corta = malloc(12);
		u32 ipn = 0;
		memcpy(j, r0, sizeof r0);
		memcpy(corta, r0, 12);
		cierto("NBNS: la respuesta a la pregunta por un nombre da su IP", nbns_busca_lee(j, (int)sizeof r0, 0x1234, &ipn) == 0 && ipn == (192 | 168 << 8 | 1 << 16 | 77u << 24));
		cierto("NBNS: una respuesta de solo la cabecera (12 octetos) se rechaza sin leer más allá", nbns_busca_lee(corta, 12, 0x1234, &ipn) == -1);
		for (i = 13; i < (int)sizeof r0; i++) {
			u8 *t2 = malloc((size_t)i);
			memcpy(t2, r0, (size_t)i);
			if (nbns_busca_lee(t2, i, 0x1234, &ipn) == 0)
				break;
			free(t2);
		}
		cierto("NBNS: cortada por cualquier sitio, se rechaza (y nada se lee de más)", i == (int)sizeof r0);
		free(j), free(corta);
	}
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
	casos_smb2();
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
			{
				/* (y como respuesta a la pregunta por un nombre, en un búfer justo) */
				u8 *j = malloc(n ? n : 1);
				u32 ipn;
				memcpy(j, b, n);
				nbns_busca_lee(j, (int)n, (u16)(b[0] << 8 | b[1]), &ipn);
				free(j);
			}
			{
				/* (SM-9) y un nombre de entrada de carpeta al azar, en un búfer
				 * justo: lo que se da por bueno no lleva nunca barras ni «..» */
				u32 ln = azar32() % 40, q;
				u8 *j = malloc(ln ? ln : 1);
				char t[64];
				for (q = 0; q < ln; q++)
					j[q] = (q & 1) ? (u8)(azar32() % 8 ? 0 : azar32()) : (u8)("ab.. \\/:*?\"<>|~x\001"[azar32() % 18]);
				if (nombre_vale(j, ln)) {
					utf16_a_437(j, (int)ln, t, sizeof t);
					nombres_dados++;
					if (!t[0] || strpbrk(t, "\\/:*?\"<>|") || !strcmp(t, ".") || !strcmp(t, "..") || t[strlen(t) - 1] == ' ' || t[strlen(t) - 1] == '.')
						nombres_malos++;
				}
				free(j);
			}
			{
				/* (SM-17) casa_lista con listas de carpeta a medio hacer (en un
				 * sitio justo): entradas con nombres de letras sin sitio en la
				 * 437, el «siguiente» y el largo del nombre a veces rotos */
				u32 ln = azar32() % 400, q = 0;
				u8 *j = malloc(ln ? ln : 1);
				struct casa k;
				azar(j, ln);
				while (q + 64 <= ln && azar32() % 6) {
					u32 nn = 2 * (azar32() % 12), e = (64 + nn + 7) & ~7u, w;
					if (q + 64 + nn > ln)
						break;
					memset(j + q, 0, 64);
					for (w = 0; w < nn; w += 2) {
						static const u16 L[] = { 'a', '_', 0x2192, 0x4E2D, '.', 'B', 0xF1, '\\', 0xD83D };
						u16 l = L[azar32() % 9];
						j[q + 64 + w] = (u8)l, j[q + 65 + w] = (u8)(l >> 8);
					}
					j[q + 60] = (u8)nn;
					if (azar32() % 20 == 0)
						j[q + 60 + azar32() % 4] = (u8)azar32();
					if (q + e + 64 <= ln && azar32() % 5) {
						j[q] = (u8)e;
						if (azar32() % 20 == 0)
							j[q + azar32() % 4] = (u8)azar32();
						q += e;
					} else
						break;
				}
				memset(&k, 0, sizeof k);
				if (casa_lista(j, ln, azar32() & 1 ? "a_.b" : "__", &k) == 0) {
					listas_casadas++;
					if (k.perdidos < 0 || k.n_real > sizeof k.real || (k.perdidos && (!nombre_vale(k.real, k.n_real) || !nombre_perdido(k.real, k.n_real))))
						listas_malas++;
				}
				free(j);
			}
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
		cierto("SMB2: la conversación grabada, sin mutar, entra y se lee hasta el final", C.dialecto != 0 && pos_flujo == n_flujo && n > 0);
		for (w = 0; w < vueltas / 4; w++)
			una_conversacion(s, n, 1, ipc);
		free(s);
	}
	printf("   (nombres al azar: %ld se dan por buenos)\n", nombres_dados);
	printf("   (listas de carpeta al azar: %ld cuadran)\n", listas_casadas);
	cierto("letras sin sitio en la 437 (SM-17): con listas de carpeta rotas, nada se sale; y el nombre de verdad que se guarda vale y lleva una letra de esas", listas_malas == 0 && (vueltas < 10000 || listas_casadas > 0));
	cierto("nombres del servidor (SM-9): de los nombres al azar, ninguno de los que se dan lleva \\ / : * ? \" < > |, ni es «.» o «..», ni acaba en espacio o punto", nombres_malos == 0 && (vueltas < 10000 || nombres_dados > 0));
	printf("== fuzzing: %ld vueltas (repartidas entre los analizadores; y VUELTAS/4 conversaciones mutadas por grabación); %d bien, %d mal ==\n", vueltas, bien, mal);
	return mal != 0;
}
