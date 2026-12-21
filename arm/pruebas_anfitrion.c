/* pruebas_anfitrion.c - prueba en el PC (x86-64, con el cc de siempre) lo
 * de la red de Hispa-ARM que no toca el hierro (redpura.c): la suma de IP,
 * qué direcciones son de la red local, leer «a.b.c.d/nn», la clave, buscar
 * en la línea de cmdline.txt, trocear lo que manda el LAN9514 (lo que QEMU
 * no puede probar: no emula el LAN9514), sus órdenes de envío y quitar las
 * negociaciones de telnet.
 *
 *   make pruebas-anfitrion
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <string.h>
#include "red.h"

usize largo(const char *s) { return strlen(s); }

static int bien_n, mal_n;
static void mira(int ok, const char *q)
{
	if (ok) { bien_n++; printf("  bien: %s\n", q); }
	else { mal_n++; printf("  MAL:  %s\n", q); }
}

static int tramas_n, tramas_largo[8];
static u8 tramas_0[8];
static void una(const u8 *t, int n, void *d)
{
	(void)d;
	if (tramas_n < 8) {
		tramas_largo[tramas_n] = n;
		tramas_0[tramas_n] = t[0];
	}
	tramas_n++;
}

static void pon_estado(u8 *b, int largo_trama, int error)
{
	u32 st = ((u32)largo_trama << 16) | (error ? (1u << 15) : 0);
	b[0] = (u8)st; b[1] = (u8)(st >> 8); b[2] = (u8)(st >> 16); b[3] = (u8)(st >> 24);
}

int main(void)
{
	printf("== Pruebas en el anfitrión (redpura.c) ==\n");

	/* la suma: el ejemplo de RFC 1071 (00 01 f2 03 f4 f5 f6 f7 -> ddf2) */
	u8 r1071[] = { 0x00, 0x01, 0xf2, 0x03, 0xf4, 0xf5, 0xf6, 0xf7 };
	mira(suma_final(suma_parcial(r1071, 8, 0)) == (u16)~0xddf2, "suma de IP: el ejemplo de RFC 1071");
	/* una cabecera IP de verdad con su suma: al sumarla entera da 0 */
	u8 cab[20] = { 0x45, 0, 0, 0x54, 0x12, 0x34, 0x40, 0, 64, 1, 0, 0, 192, 168, 1, 30, 192, 168, 1, 1 };
	u16 s = suma_final(suma_parcial(cab, 20, 0));
	cab[10] = (u8)(s >> 8); cab[11] = (u8)s;
	mira(suma_final(suma_parcial(cab, 20, 0)) == 0, "suma de IP: la cabecera con su suma da 0");
	u8 impar[3] = { 1, 2, 3 };
	mira(suma_final(suma_parcial(impar, 3, 0)) == (u16)~(0x0102 + 0x0300), "suma de IP: largo impar");

	/* la red local */
	u32 mia = 0xC0A8011E, masc = 0xFFFFFF00;	/* 192.168.1.30/24 */
	mira(ip_permitida(0xC0A80128, mia, masc, 0), "192.168.1.40 (la misma subred): se acepta");
	mira(ip_permitida(0x0A000202, mia, masc, 0), "10.0.2.2 (privada, RFC 1918): se acepta");
	mira(ip_permitida(0xAC100001, mia, masc, 0), "172.16.0.1 (privada): se acepta");
	mira(ip_permitida(0xAC1F0001, mia, masc, 0), "172.31.0.1 (privada): se acepta");
	mira(!ip_permitida(0xAC200001, mia, masc, 0), "172.32.0.1 (pública): se rechaza");
	mira(!ip_permitida(0x08080808, mia, masc, 0), "8.8.8.8 (de fuera): se rechaza");
	mira(!ip_permitida(0x64606F76, mia, masc, 0), "100.96.111.118 (Tailscale, no es de la LAN): se rechaza");
	mira(!ip_permitida(0xC0A801FF, mia, masc, 0), "192.168.1.255 (difusión): se rechaza");
	mira(!ip_permitida(0, mia, masc, 0), "0.0.0.0: se rechaza");
	mira(!ip_permitida(0xE0000001, mia, masc, 0), "224.0.0.1 (multidifusión): se rechaza");
	mira(!ip_permitida(0x7F000001, mia, masc, 0), "127.0.0.1: se rechaza");
	mira(ip_permitida(0x5B0A0A05, 0x5B0A0A01, 0xFFFFFF00, 1), "una subred pública propia puesta a mano (91.10.10.0/24): se acepta");
	mira(!ip_permitida(0x5B0A0A05, 0x5B0A0A01, 0xFFFFFF00, 0), "la misma subred pública por DHCP: se rechaza (H-2)");
	mira(!ip_permitida(0x08080808, 0x0A00020F, 0x80000000, 0), "DHCP con /1: 8.8.8.8 no es «de casa» (H-2)");
	mira(mascara_valida(0x80000000) == 0xFFFFFF00, "máscara /1 del DHCP: /24 (H-2)");
	mira(mascara_valida(0xFFFF0000) == 0xFFFF0000, "máscara /16 del DHCP: vale");
	mira(mascara_valida(0xFFFFFFF0) == 0xFFFFFFF0, "máscara /28 del DHCP: vale");
	mira(mascara_valida(0xFFFFFFFF) == 0xFFFFFF00, "máscara /32 del DHCP: /24");
	mira(mascara_valida(0xFF00FF00) == 0xFFFFFF00, "máscara no seguida: /24");
	mira(mascara_valida(0) == 0xFFFFFF00, "sin máscara: /24");

	/* direcciones */
	u32 ip; int pre;
	mira(ip_lee("192.168.1.30/24", &ip, &pre) && ip == 0xC0A8011E && pre == 24, "lee 192.168.1.30/24");
	mira(ip_lee("10.0.2.15", &ip, &pre) && ip == 0x0A00020F && pre == -1, "lee 10.0.2.15 (sin prefijo)");
	mira(!ip_lee("192.168.1.256", &ip, &pre), "192.168.1.256 no es una dirección");
	mira(!ip_lee("192.168.1", &ip, &pre), "192.168.1 no es una dirección");
	mira(!ip_lee("192.168.1.30/33", &ip, &pre), "/33 no es un prefijo");
	mira(!ip_lee("192.168.1.30x", &ip, &pre), "con basura detrás, no");
	mira(mascara_de(24) == 0xFFFFFF00 && mascara_de(32) == 0xFFFFFFFF && mascara_de(0) == 0, "máscaras /24, /32, /0");

	/* la clave */
	mira(clave_igual("Hispa-2026!", "Hispa-2026!"), "clave igual");
	mira(!clave_igual("Hispa-2026!", "Hispa-2026?"), "clave que difiere en la última letra");
	mira(!clave_igual("Hispa-2026!", "Hispa-2026"), "clave más corta");
	mira(!clave_igual("", "x"), "clave vacía");
	mira(clave_valida("abcdefgh") && !clave_valida("abcdefg"), "la clave, de 8 letras como poco");
	mira(!clave_valida("con espacio"), "la clave, sin espacios");
	mira(!clave_valida("contraseña1"), "la clave, sin letras fuera de ASCII (ñ)");

	/* cmdline.txt (lo que el firmware pone delante, y lo nuestro) */
	const char *linea = "coherent_pool=1M 8250.nr_uarts=1 smsc95xx.macaddr=B8:27:EB:00:00:01 "
			    "console=ttyS0,115200 hispa.ip=192.168.1.30/24 hispa.puerta=192.168.1.1 "
			    "hispa.clave=Secreta-123\n";
	char b[80];
	mira(arranque_busca(linea, "hispa.clave", b, sizeof b) && !strcmp(b, "Secreta-123"), "cmdline: hispa.clave");
	mira(arranque_busca(linea, "hispa.ip", b, sizeof b) && !strcmp(b, "192.168.1.30/24"), "cmdline: hispa.ip");
	mira(arranque_busca(linea, "hispa.puerta", b, sizeof b) && !strcmp(b, "192.168.1.1"), "cmdline: hispa.puerta");
	mira(!arranque_busca(linea, "hispa", b, sizeof b), "cmdline: «hispa» a secas no está");
	mira(!arranque_busca("xhispa.clave=a", "hispa.clave", b, sizeof b), "cmdline: solo al principio de una palabra");
	mira(arranque_busca("hispa.clave= hispa.ip=1.2.3.4", "hispa.clave", b, sizeof b) && b[0] == 0,
	     "cmdline: «hispa.clave=» vacía (la imagen tal cual: consola cerrada)");
	mira(arranque_busca("hispa.clave=uno hispa.clave=dos", "hispa.clave", b, sizeof b) && !strcmp(b, "dos"),
	     "cmdline: si está dos veces, la última");

	/* el árbol de dispositivos: / { chosen { bootargs = "..." } } */
	{
		static u8 d[512];
		u8 est[256], nom[32];
		int e = 0, nn = 0;
#define P32(v) do { u32 v_ = (v); est[e++] = (u8)(v_ >> 24); est[e++] = (u8)(v_ >> 16); est[e++] = (u8)(v_ >> 8); est[e++] = (u8)v_; } while (0)
		memcpy(nom, "model\0bootargs\0", 15); nn = 15;
		P32(1); P32(0);					/* nodo raíz, nombre vacío */
		P32(3); P32(4); P32(0); memcpy(est + e, "Pi3", 4); e += 4;	/* model */
		P32(1); memcpy(est + e, "chosen\0\0", 8); e += 8;
		P32(4);						/* NOP */
		const char *ba = "coherent_pool=1M hispa.clave=Del-Arbol-1";
		int l = (int)strlen(ba) + 1;
		P32(3); P32((u32)l); P32(6); memcpy(est + e, ba, (size_t)l); e += (l + 3) & ~3;
		P32(2); P32(2); P32(9);
		memset(d, 0, sizeof d);
		u32 o_est = 56, o_nom = o_est + (u32)e, total = o_nom + (u32)nn;
		u32 cab[10] = { 0xD00DFEED, total, o_est, o_nom, 40, 17, 16, 0, (u32)nn, (u32)e };
		for (int i = 0; i < 10; i++) { d[4*i] = (u8)(cab[i] >> 24); d[4*i+1] = (u8)(cab[i] >> 16); d[4*i+2] = (u8)(cab[i] >> 8); d[4*i+3] = (u8)cab[i]; }
		memcpy(d + o_est, est, (size_t)e);
		memcpy(d + o_nom, nom, (size_t)nn);
		char lin[128];
		mira(dtb_bootargs(d, sizeof d, lin, sizeof lin) && !strcmp(lin, ba), "DTB: /chosen/bootargs");
		mira(arranque_busca(lin, "hispa.clave", b, sizeof b) && !strcmp(b, "Del-Arbol-1"), "DTB: la clave sale de bootargs");
		d[0] = 0;
		mira(!dtb_bootargs(d, sizeof d, lin, sizeof lin), "DTB: sin la firma 0xd00dfeed, nada");
		d[0] = 0xD0; d[5] = 0xFF;
		mira(!dtb_bootargs(d, sizeof d, lin, sizeof lin), "DTB: un tamaño que se sale, nada");
#undef P32
	}

	/* el LAN9514: tres tramas en un pedido (una con error) */
	u8 rx[512];
	memset(rx, 0xEE, sizeof rx);
	int p = 0;
	pon_estado(rx + p, 60 + 4, 0); rx[p + 4] = 0xA1; p += 4 + ((64 + 3) & ~3);
	pon_estado(rx + p, 75 + 4, 0); rx[p + 4] = 0xA2; p += 4 + ((79 + 3) & ~3);
	pon_estado(rx + p, 64 + 4, 1); rx[p + 4] = 0xA3; p += 4 + ((68 + 3) & ~3);
	pon_estado(rx + p, 98 + 4, 0); rx[p + 4] = 0xA4; p += 4 + ((102 + 3) & ~3);
	int malas = 0;
	tramas_n = 0;
	int k = lan95xx_trocea(rx, p, una, 0, &malas);
	mira(k == 3 && tramas_n == 3, "LAN9514: tres tramas buenas en un pedido");
	mira(malas == 1, "LAN9514: la del bit de error (15) se cuenta y se tira");
	mira(tramas_largo[0] == 60 && tramas_largo[1] == 75 && tramas_largo[2] == 98,
	     "LAN9514: sin los 4 octetos del CRC");
	mira(tramas_0[0] == 0xA1 && tramas_0[1] == 0xA2 && tramas_0[2] == 0xA4,
	     "LAN9514: cada una empieza donde toca (alineadas a 4)");
	malas = 0;
	tramas_n = 0;
	pon_estado(rx, 1500, 0);
	k = lan95xx_trocea(rx, 100, una, 0, &malas);
	mira(k == 0 && malas == 1, "LAN9514: una longitud que no cabe en lo recibido no se lee");
	u8 tx[16];
	int t = lan95xx_cabecera_tx(tx, 342);
	u32 a = tx[0] | (tx[1] << 8) | (tx[2] << 16) | ((u32)tx[3] << 24);
	u32 c = tx[4] | (tx[5] << 8) | (tx[6] << 16) | ((u32)tx[7] << 24);
	mira(t == 350 && a == (342u | 0x3000u) && c == 342u, "LAN9514: las órdenes A y B delante de la trama");

	/* telnet */
	Telnet tn = { 0, 0, 0 };
	u8 resp[3];
	int nr, x;
	u8 neg[] = { 255, 253, 1, 255, 251, 3, 255, 250, 24, 1, 255, 240, 'h', 255, 255, 255, 254, 5, 'i' };
	char sale[8];
	int ns = 0, respuestas = 0;
	u8 todas[12];
	for (unsigned i = 0; i < sizeof neg; i++) {
		x = telnet_filtra(&tn, neg[i], resp, &nr);
		for (int j = 0; j < nr; j++)
			if (respuestas < 12) todas[respuestas++] = resp[j];
		if (x >= 0 && ns < 7) sale[ns++] = (char)x;
	}
	mira(ns == 3 && sale[0] == 'h' && (u8)sale[1] == 255 && sale[2] == 'i', "telnet: queda el texto (y IAC IAC = 255)");
	mira(respuestas == 6 && todas[0] == 255 && todas[1] == 252 && todas[2] == 1 &&
	     todas[3] == 255 && todas[4] == 254 && todas[5] == 3,
	     "telnet: a DO ECO, WONT; a WILL SGA, DONT; a DONT, nada; SB…SE fuera");

	/* H-5: el servidor ofreció WILL ECO y WILL SGA: a DO ECO / DO SGA no se
	 * contesta (aceptado); a DO de otra (24), WONT; DONT ECO la quita */
	Telnet t2 = { 0, 0, (1u << TELNET_ECO) | (1u << TELNET_SGA) };
	u8 neg2[] = { 255, 253, 1, 255, 253, 3, 255, 253, 24, 255, 254, 1, 255, 253, 1 };
	respuestas = 0;
	for (unsigned i = 0; i < sizeof neg2; i++) {
		telnet_filtra(&t2, neg2[i], resp, &nr);
		for (int j = 0; j < nr; j++)
			if (respuestas < 12) todas[respuestas++] = resp[j];
	}
	mira(respuestas == 6 && todas[0] == 255 && todas[1] == 252 && todas[2] == 24 &&
	     todas[3] == 255 && todas[4] == 252 && todas[5] == 1 && t2.nuestras == (1u << TELNET_SGA),
	     "telnet (H-5): ofrecidos ECO y SGA, su DO se acepta; DO 24, WONT; tras DONT ECO, DO ECO = WONT");

	printf("== %d bien, %d mal ==\n", bien_n, mal_n);
	return mal_n ? 1 : 0;
}
