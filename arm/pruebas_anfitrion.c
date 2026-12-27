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
#include <stdlib.h>
#include "red.h"
#include "usb.h"
#include "actualiza.h"
#include "firma.h"
#include "sd.h"

/* ---- 0.0.7: una cabecera de paquete buena, para estropearla campo a campo ---- */
static void p16(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void p32(u8 *p, u32 v) { p16(p, v); p16(p + 2, v >> 16); }
static void p64(u8 *p, u64 v) { p32(p, (u32)v); p32(p + 4, (u32)(v >> 32)); }
static void cabecera_buena(u8 *c)
{
	memset(c, 0, 256);
	memcpy(c, "HISPAARM", 8);
	p16(c + 8, 1); p16(c + 10, 1); p32(c + 12, 0x00283700); p16(c + 16, 1); p16(c + 18, 1);
	p16(c + 20, 0); p16(c + 22, 0); p16(c + 24, 8);
	p64(c + 32, 8); p32(c + 40, 150000); p32(c + 44, 0x80000); p32(c + 48, 400000);
	memset(c + 56, 0xAB, 8); memset(c + 64, 0xCD, 64);
	memcpy(c + 128, "0.0.8 de «prueba»", strlen("0.0.8 de «prueba»"));
	memset(c + 192, 0xEE, 64);
}
/* la cabecera, en un bloque de malloc de 256 justos: si paquete_cabecera
 * leyera un octeto de más, ASan lo diría */
static int mira_cab(const u8 *c, u64 mia, Paquete *p)
{
	u8 *m = malloc(256);
	memcpy(m, c, 256);
	int r = paquete_cabecera(m, mia, p);
	free(m);
	return r;
}
static u32 azar_e = 20261222;
static u32 azar(void) { azar_e ^= azar_e << 13; azar_e ^= azar_e >> 17; azar_e ^= azar_e << 5; return azar_e; }

/* una configuración USB de mentira: interfaz 0 con un extremo de interrupción
 * de entrada y dos a granel, con los tamaños de paquete que se digan */
static void conf_de_prueba(UsbAparato *a, int vel, int mps_int, int mps_in, int mps_out)
{
	static const u8 base[] = {
		9, 2, 39, 0, 1, 1, 0, 0x80, 50,
		9, 4, 0, 0, 3, 255, 0, 0, 0,
		7, 5, 0x81, 3, 0, 0, 10,
		7, 5, 0x82, 2, 0, 0, 0,
		7, 5, 0x03, 2, 0, 0, 0,
	};
	memset(a, 0, sizeof *a);
	a->usado = 1; a->vel = vel;
	memcpy(a->conf, base, sizeof base);
	a->conf_largo = sizeof base;
	p16(a->conf + 22, (u32)mps_int); p16(a->conf + 29, (u32)mps_in); p16(a->conf + 36, (u32)mps_out);
}

static int bien_n, mal_n;
static int veces_entre;
static void cuenta_entre(void) { veces_entre++; }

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
	mira(!ip_permitida(0x64400001, mia, masc, 0), "100.64.0.1 (CGNAT, no es de la LAN): se rechaza");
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

	/* ================= 0.0.7 ================= */
	/* ---- D-1: la clave, también cuando la línea se parte ---- */
	{
		char t[64];
		strcpy(t, "entra Prueba-2026 y sale");
		clave_tapa(t, sizeof t, "Prueba-2026");
		mira(!strcmp(t, "entra «clave» y sale"), "D-1: la clave entera se tapa");
		strcpy(t, "Prueba-2026Prueba-2026");
		clave_tapa(t, sizeof t, "Prueba-2026");
		mira(!strcmp(t, "«clave»«clave»"), "D-1: dos veces seguidas, las dos tapadas");
		mira(clave_cola("hola Prueb", 10, "Prueba-2026", 1) == 5, "D-1: el final «Prueb» es comienzo de la clave: 5");
		mira(clave_cola("hola Prueb", 10, "Prueba-2026", 6) == 0, "D-1: con mínimo 6, una cola de 5 no cuenta");
		mira(clave_cola("hola P", 6, "Prueba-2026", 1) == 1, "D-1: una sola letra también (mínimo 1)");
		mira(clave_cola("hola", 4, "Prueba-2026", 1) == 0, "D-1: sin cola, 0");
		mira(clave_cola("Prueba-2026", 11, "Prueba-2026", 1) == 0, "D-1: la clave entera no es «cola» (eso lo tapa clave_tapa)");
		mira(clave_cola("xPrueba-202", 11, "Prueba-2026", 1) == 10, "D-1: le falta la última letra: cola de 10");
		mira(clave_cola("abab", 4, "ababX-123", 1) == 4 && clave_cola("xabab", 5, "ababX-123", 1) == 4,
		     "D-1: con repeticiones, la cola más larga");
		mira(clave_cola("x", 1, "", 1) == 0 && clave_cola("", 0, "Prueba-2026", 1) == 0, "D-1: sin clave o sin texto, 0");
		/* partir en CUALQUIER punto una línea con la clave: nunca queda la clave
		 * (ni un comienzo de 4 o más) al final del primer trozo sin llevárselo */
		const char *clave = "Prueba-2026", *linea = "la orden era: clave Prueba-2026 y nada más";
		int fugas = 0;
		for (int corte = 1; corte < (int)strlen(linea); corte++) {
			char uno[80], dos[160];
			memcpy(uno, linea, (size_t)corte); uno[corte] = 0;
			clave_tapa(uno, sizeof uno, clave);
			int n = (int)strlen(uno), r = clave_cola(uno, n, clave, 1);
			strcpy(dos, uno + n - r); strcat(dos, linea + corte);
			uno[n - r] = 0;
			clave_tapa(dos, sizeof dos, clave);
			if (strstr(uno, "Prueb") || strstr(dos, "Prueb") || strstr(dos, "2026"))
				fugas++;
		}
		mira(fugas == 0, "D-1: partida la línea en cualquiera de sus puntos, la clave no queda ni entera ni en dos trozos");
	}

	/* ---- U-2, CE-1 y TE-1: los tamaños de paquete del USB ---- */
	{
		int raro;
		mira(usb_mps0(8, USB_COMPLETA, &raro) == 8 && !raro && usb_mps0(16, USB_COMPLETA, &raro) == 16 && !raro &&
		     usb_mps0(32, USB_COMPLETA, &raro) == 32 && !raro && usb_mps0(64, USB_COMPLETA, &raro) == 64 && !raro,
		     "U-2: en velocidad completa valen 8, 16, 32 y 64");
		mira(usb_mps0(64, USB_ALTA, &raro) == 64 && !raro && usb_mps0(8, USB_BAJA, &raro) == 8 && !raro,
		     "U-2: en alta, 64; en baja, 8");
		int mal = 0;
		for (int v = 0; v < 256; v++) {
			int m = usb_mps0(v, USB_COMPLETA, &raro);
			if (v != 8 && v != 16 && v != 32 && v != 64 && (m != 8 || !raro)) mal++;
			m = usb_mps0(v, USB_ALTA, &raro);
			if (v != 64 && (m != 64 || !raro)) mal++;
			m = usb_mps0(v, USB_BAJA, &raro);
			if (v != 8 && (m != 8 || !raro)) mal++;
		}
		mira(mal == 0, "U-2: cualquier otro valor (0, 9, 255…) da lo seguro (64 en alta, 8 en las demás) y avisa");
		mira(!usb_mps_vale(0, USB_ALTA) && !usb_mps_vale(7, USB_ALTA) && usb_mps_vale(8, USB_ALTA) &&
		     usb_mps_vale(512, USB_ALTA) && usb_mps_vale(1024, USB_ALTA) && !usb_mps_vale(1025, USB_ALTA),
		     "CE-1: en alta velocidad, de 8 a 1024");
		mira(!usb_mps_vale(0, USB_COMPLETA) && usb_mps_vale(8, USB_BAJA) && usb_mps_vale(64, USB_COMPLETA) &&
		     !usb_mps_vale(65, USB_COMPLETA) && !usb_mps_vale(512, USB_BAJA),
		     "CE-1: en completa y baja, de 8 a 64");
		UsbAparato a;
		UsbExtremo ex;
		conf_de_prueba(&a, USB_ALTA, 8, 512, 512);
		mira(usb_extremo(&a, 0, 0, EP_GRANEL, 1, &ex) == 1 && ex.mps == 512 && ex.num == 2 && ex.entrada == 1 &&
		     usb_extremo(&a, 0, 0, EP_GRANEL, 0, &ex) == 1 && ex.num == 3 &&
		     usb_extremo(&a, 0, 0, EP_INTERRUPCION, 1, &ex) == 1 && ex.mps == 8 && ex.intervalo == 10,
		     "usb_extremo: los tres extremos de una configuración buena");
		conf_de_prueba(&a, USB_ALTA, 8, 0, 512);
		ex.mps = 77;
		mira(usb_extremo(&a, 0, 0, EP_GRANEL, 1, &ex) == 0 && ex.mps == 0 && usb_extremo(&a, 0, 0, EP_GRANEL, 0, &ex) == 1,
		     "CE-1: un extremo a granel con paquete de 0 NO se da (se dividiría por cero)");
		conf_de_prueba(&a, USB_BAJA, 0, 8, 8);
		mira(usb_extremo(&a, 0, 0, EP_INTERRUPCION, 1, &ex) == 0, "TE-1: el extremo del teclado con paquete de 0 no se da");
		conf_de_prueba(&a, USB_COMPLETA, 8, 512, 64);
		mira(usb_extremo(&a, 0, 0, EP_GRANEL, 1, &ex) == 0 && usb_extremo(&a, 0, 0, EP_GRANEL, 0, &ex) == 1,
		     "CE-1: 512 en velocidad completa no vale; 64 sí");
		conf_de_prueba(&a, USB_ALTA, 8, 0x7FF, 512);
		mira(usb_extremo(&a, 0, 0, EP_GRANEL, 1, &ex) == 0, "CE-1: 2047 no vale ni en alta");
		/* descriptores de mentira al azar: usb_extremo no se sale ni da un paquete que no vale */
		int raros = 0;
		for (int i = 0; i < 20000; i++) {
			conf_de_prueba(&a, (int)(azar() % 3), 8, 64, 64);
			int n = 9 + (int)(azar() % 31);
			for (int k = 9; k < n; k++)
				a.conf[k] = (u8)azar();
			a.conf_largo = (u16)n;
			for (int tipo = 0; tipo < 4; tipo++)
				for (int ent = 0; ent < 2; ent++)
					if (usb_extremo(&a, a.conf[11], a.conf[12], tipo, ent, &ex) && !usb_mps_vale(ex.mps, a.vel))
						raros++;
		}
		mira(raros == 0, "usb_extremo: con 20 000 configuraciones al azar, nunca da un extremo con un paquete que no vale");
	}

	/* ---- la cabecera del paquete, campo a campo ---- */
	{
		u8 c[256];
		Paquete p;
		cabecera_buena(c);
		memset(&p, 0, sizeof p);
		mira(mira_cab(c, 7, &p) == PAQ_BIEN && p.serie == 8 && p.mayor == 0 && p.menor == 0 && p.parche == 8 &&
		     p.tam == 150000 && p.memoria == 400000 && p.huella[0] == 0xAB && !strcmp(p.nombre, "0.0.8 de «prueba»"),
		     "paquete: una cabecera buena se acepta y se leen sus campos");
#define ROTA(como, motivo, texto) do { cabecera_buena(c); como; mira(mira_cab(c, 7, &p) == (motivo), texto); } while (0)
		ROTA(c[0] = 'h', PAQ_MAL_MAGIA, "paquete: otra magia, no");
		ROTA(c[7] ^= 1, PAQ_MAL_MAGIA, "paquete: un bit de la magia, no");
		ROTA(p16(c + 8, 2), PAQ_MAL_FORMATO, "paquete: formato 2, no");
		ROTA(p16(c + 8, 0), PAQ_MAL_FORMATO, "paquete: formato 0, no");
		ROTA(p16(c + 10, 2), PAQ_MAL_TIPO, "paquete: otro tipo, no");
		ROTA(p32(c + 12, 0x00271100), PAQ_MAL_PLACA, "paquete: para otra placa (Pi 4), no");
		ROTA(p16(c + 16, 2), PAQ_MAL_ARQ, "paquete: otra arquitectura, no");
		ROTA(p16(c + 18, 2), PAQ_MAL_ALG, "paquete: otro algoritmo de firma, no");
		ROTA(c[26] = 1, PAQ_MAL_RESERVADO, "paquete: algo en el reservado 1, no");
		ROTA(c[31] = 0x80, PAQ_MAL_RESERVADO, "paquete: algo al final del reservado 1, no");
		ROTA(c[52] = 1, PAQ_MAL_RESERVADO, "paquete: algo en el reservado 2, no");
		ROTA(c[160] = 1, PAQ_MAL_RESERVADO, "paquete: algo en el reservado 3, no");
		ROTA(c[191] = 1, PAQ_MAL_RESERVADO, "paquete: algo en el último octeto del reservado 3, no");
		ROTA(p32(c + 40, 0), PAQ_MAL_PEQUENA, "paquete: imagen de 0 octetos, no");
		ROTA(p32(c + 40, 1023), PAQ_MAL_PEQUENA, "paquete: imagen de 1023, no");
		ROTA((p32(c + 40, 1024), p32(c + 48, 1024)), PAQ_BIEN, "paquete: imagen de 1024 justos, sí");
		ROTA((p32(c + 40, 1u << 20), p32(c + 48, 1u << 20)), PAQ_BIEN, "paquete: imagen de 1 MiB justo, sí");
		ROTA((p32(c + 40, (1u << 20) + 1), p32(c + 48, 2u << 20)), PAQ_MAL_GRANDE, "paquete: 1 MiB y un octeto, no");
		ROTA(p32(c + 40, 0xFFFFFFFFu), PAQ_MAL_GRANDE, "paquete: tamaño 0xFFFFFFFF, no");
		ROTA(p32(c + 40, 0x80000000u), PAQ_MAL_GRANDE, "paquete: tamaño 0x80000000 (negativo si se mirara con signo), no");
		ROTA(p32(c + 44, 0x80004), PAQ_MAL_CARGA, "paquete: cargado en otra dirección, no");
		ROTA(p32(c + 44, 0), PAQ_MAL_CARGA, "paquete: cargado en 0, no");
		ROTA(p32(c + 48, 149999), PAQ_MAL_MEMORIA, "paquete: en memoria menos que la imagen, no");
		ROTA(p32(c + 48, 8u << 20), PAQ_BIEN, "paquete: 8 MiB justos en memoria, sí");
		ROTA(p32(c + 48, (8u << 20) + 1), PAQ_MAL_MEMORIA, "paquete: 8 MiB y un octeto en memoria (pisaría fuera del mapa), no");
		ROTA(p32(c + 48, 0xFFFFFFFFu), PAQ_MAL_MEMORIA, "paquete: memoria 0xFFFFFFFF, no");
		ROTA(p64(c + 32, 7), PAQ_MAL_SERIE, "paquete: la MISMA serie, no (ni repetir)");
		ROTA(p64(c + 32, 6), PAQ_MAL_SERIE, "paquete: una serie menor, no (no se baja de versión)");
		ROTA(p64(c + 32, 0), PAQ_MAL_SERIE, "paquete: serie 0, no");
		ROTA(p64(c + 32, 0xFFFFFFFFFFFFFFFFull), PAQ_BIEN, "paquete: la serie más alta que cabe, sí (es mayor)");
		ROTA(p64(c + 32, 0x100000000ull), PAQ_BIEN, "paquete: una serie de más de 32 bits se compara entera");
		cabecera_buena(c); p64(c + 32, 5);
		mira(mira_cab(c, 0x100000004ull, &p) == PAQ_MAL_SERIE, "paquete: serie 5 contra la mía 0x100000004: menor (no se comparan solo 32 bits)");
		ROTA(c[128] = 7, PAQ_MAL_NOMBRE, "paquete: un control (BEL) en el nombre, no");
		ROTA(c[130] = 27, PAQ_MAL_NOMBRE, "paquete: un ESC en el nombre (órdenes al terminal), no");
		ROTA(c[129] = 0x7F, PAQ_MAL_NOMBRE, "paquete: DEL en el nombre, no");
		ROTA((c[128] = 0xC2, c[129] = 0x9B), PAQ_MAL_NOMBRE, "paquete: un control C1 (CSI) en el nombre, no");
		ROTA(c[128] = 0xFF, PAQ_MAL_NOMBRE, "paquete: UTF-8 mal hecho en el nombre, no");
		ROTA((memset(c + 128, 'a', 31), c[159] = 0xC3), PAQ_MAL_NOMBRE, "paquete: una letra cortada al final del nombre, no");
		ROTA(memset(c + 128, 'a', 32), PAQ_BIEN, "paquete: un nombre de 32 justos (sin cero detrás), sí");
		mira(strlen(p.nombre) == 32, "paquete: y se copia con su cero (32 letras)");
		ROTA((memset(c + 128, 0, 32), c[140] = 'x'), PAQ_MAL_NOMBRE, "paquete: algo detrás del cero del nombre, no");
		ROTA(memset(c + 128, 0, 32), PAQ_BIEN, "paquete: sin nombre, sí");
		ROTA((c[128] = 0xED, c[129] = 0xA0, c[130] = 0x80), PAQ_MAL_NOMBRE, "paquete: media letra de UTF-16 en el nombre, no");
		ROTA((c[128] = 0xC0, c[129] = 0xAF), PAQ_MAL_NOMBRE, "paquete: UTF-8 «largo de más» en el nombre, no");
		/* la huella, el SHA-512 y la firma no los mira paquete_cabecera */
		ROTA((memset(c + 56, 0, 8), memset(c + 64, 0, 64), memset(c + 192, 0, 64)), PAQ_BIEN,
		     "paquete: la huella, el SHA-512 y la firma no son cosa de la cabecera (los mira quien tiene las claves)");
		/* el orden: con todo mal, lo primero es la magia */
		memset(c, 0xFF, 256);
		mira(mira_cab(c, 7, &p) == PAQ_MAL_MAGIA, "paquete: 256 octetos 0xFF, no (magia)");
		/* cada bit de los 192 firmados que se cambie: o se rechaza, o cambia
		 * algo que la firma cubre (aquí: que no se acepta lo que no toca) */
		int aceptadas = 0, rechazadas = 0;
		for (int bit = 0; bit < 192 * 8; bit++) {
			cabecera_buena(c);
			c[bit / 8] ^= (u8)(1u << (bit % 8));
			if (mira_cab(c, 7, &p) == PAQ_BIEN) aceptadas++; else rechazadas++;
		}
		printf("  (un bit cambiado en la cabecera: %d se rechazan ya en la cabecera; %d cambian un dato que cubre la firma)\n",
		       rechazadas, aceptadas);
		mira(rechazadas >= 8 * (8 + 2 + 2 + 4 + 2 + 2 + 6 + 4 + 4 + 32), "paquete: un bit cambiado en la magia, el formato, el tipo, la placa, la arquitectura, el algoritmo, la dirección de carga o un reservado se rechaza siempre");
		/* los motivos se dicen en español y caben */
		int vacios = 0;
		for (int m = PAQ_MAL_MAGIA; m <= PAQ_MAL_SERIE; m++) {
			char t[200];
			memset(t, 'x', sizeof t);
			cabecera_buena(c);
			paquete_motivo(t, 160, m, c, 7, "0.0.7");
			if (strlen(t) < 20 || strlen(t) >= 160) vacios++;
		}
		mira(vacios == 0, "paquete: cada motivo de rechazo tiene su frase (y cabe en 160)");

		/* FUZZ: 100 000 cabeceras al azar y 200 000 buenas con octetos cambiados */
		int raras = 0, buenas = 0;
		for (int i = 0; i < 100000; i++) {
			for (int k = 0; k < 256; k++)
				c[k] = (u8)azar();
			if (i & 1) memcpy(c, "HISPAARM", 8);
			memset(&p, 0, sizeof p);
			if (mira_cab(c, azar(), &p) == PAQ_BIEN) raras++;
		}
		for (int i = 0; i < 200000; i++) {
			cabecera_buena(c);
			int cuantos = 1 + (int)(azar() % 4);
			for (int k = 0; k < cuantos; k++)
				c[azar() % 256] = (u8)azar();
			u64 mia = azar() % 12;
			memset(&p, 0x55, sizeof p);
			int r = mira_cab(c, mia, &p);
			if (r != PAQ_BIEN)
				continue;
			buenas++;
			/* lo aceptado cumple SIEMPRE las reglas */
			if (p.tam < 1024 || p.tam > (1u << 20) || p.memoria < p.tam || p.memoria > (8u << 20) ||
			    p.serie <= mia || strlen(p.nombre) > 32 || memcmp(c, "HISPAARM", 8) ||
			    le32(c + 44) != 0x80000 || le32(c + 12) != 0x00283700)
				raras++;
			for (const char *q = p.nombre; *q; q++)
				if ((u8)*q < 0x20 || *q == 0x7F) raras++;
		}
		printf("  (fuzz: 100 000 cabeceras al azar y 200 000 buenas estropeadas; de estas, %d seguían en regla)\n", buenas);
		mira(raras == 0, "paquete (fuzz): ninguna cabecera al azar se acepta, y toda la aceptada cumple las reglas; sin leer fuera (ASan)");
	}

	/* ---- el sello ---- */
	{
		static u8 im[2048];
		Sello s;
		Paquete p;
		u8 c[256];
		memset(im, 0x11, sizeof im);
		u8 *q = im + 0x40;
		memset(q, 0, 64);
		memcpy(q, "HISPASELLO", 10);
		p16(q + 10, 1); p32(q + 12, 0x00283700); p64(q + 16, 8);
		p16(q + 24, 0); p16(q + 26, 0); p16(q + 28, 8); p16(q + 30, 1);
		p32(q + 32, 400000); p32(q + 36, 150000);
		cabecera_buena(c);
		mira_cab(c, 7, &p);
		mira(sello_lee(im, sizeof im, &s) == 1 && s.protocolo == 1 && s.serie == 8 && s.parche == 8 &&
		     s.memoria == 400000 && s.imagen == 150000 && sello_cuadra(&s, &p) == 0,
		     "sello: se lee y cuadra con la cabecera");
		mira(sello_lee(im, 0x40 + 63, &s) == 0, "sello: en una imagen que acaba antes del sello, no hay");
		q[0] = 'h';
		mira(sello_lee(im, sizeof im, &s) == 0, "sello: sin su magia, no hay");
		q[0] = 'H'; q[50] = 1;
		mira(sello_lee(im, sizeof im, &s) == 0, "sello: con algo en su parte reservada, no vale");
		q[50] = 0;
		p64(q + 16, 9); sello_lee(im, sizeof im, &s);
		mira(sello_cuadra(&s, &p) != 0, "sello: la serie del sello no es la de la cabecera: no cuadra");
		p64(q + 16, 8); p16(q + 28, 9); sello_lee(im, sizeof im, &s);
		mira(sello_cuadra(&s, &p) != 0, "sello: otra versión: no cuadra");
		p16(q + 28, 8); p32(q + 32, 400001); sello_lee(im, sizeof im, &s);
		mira(sello_cuadra(&s, &p) != 0, "sello: otro tamaño en memoria: no cuadra");
		p32(q + 32, 400000); p32(q + 36, 150001); sello_lee(im, sizeof im, &s);
		mira(sello_cuadra(&s, &p) != 0, "sello: otro tamaño de imagen: no cuadra");
		p32(q + 36, 150000); p32(q + 12, 0x00271100); sello_lee(im, sizeof im, &s);
		mira(sello_cuadra(&s, &p) != 0, "sello: otra placa: no cuadra");
		p32(q + 12, 0x00283700); p16(q + 30, 2); sello_lee(im, sizeof im, &s);
		mira(sello_cuadra(&s, &p) != 0, "sello: otra arquitectura: no cuadra");
	}

	/* ---- el bloque de traspaso (K-7) ---- */
	{
		u8 b[96];
		Traspaso t = { 0 }, l;
		t.serie_de = 7; t.de_parche = 7; t.serie_a = 8; t.a_parche = 8; t.ip = 0x0A000202;
		t.plazo = 300; t.dtb = 0x2EFF0000; t.dtb_tam = 30000; t.en_prueba = 1;
		traspaso_escribe(b, &t);
		mira(crc32_calcula((const u8 *)"123456789", 9) == 0xCBF43926u, "CRC-32: el de «123456789» es 0xCBF43926");
		mira(traspaso_lee(b, &l, 0x3B400000) == 1 && l.serie_de == 7 && l.serie_a == 8 && l.de_parche == 7 &&
		     l.a_parche == 8 && l.ip == 0x0A000202 && l.plazo == 300 && l.dtb == 0x2EFF0000 && l.dtb_tam == 30000 &&
		     l.en_prueba == 1, "traspaso: lo escrito se lee igual");
		mira(traspaso_lee(0, &l, 0x3B400000) == 0 && l.en_prueba == 1 && l.plazo == 300 && l.dtb == 0,
		     "K-7: sin bloque, «en prueba» con el plazo por omisión");
		int colados = 0;
		for (int bit = 0; bit < 96 * 8; bit++) {
			traspaso_escribe(b, &t);
			b[bit / 8] ^= (u8)(1u << (bit % 8));
			if (traspaso_lee(b, &l, 0x3B400000) != 0 || !l.en_prueba || l.plazo != 300 || l.dtb != 0)
				colados++;
		}
		mira(colados == 0, "K-7: con CUALQUIER bit del bloque cambiado (768), el bloque no vale: en prueba, plazo por omisión, sin árbol");
		t.plazo = 5; traspaso_escribe(b, &t); traspaso_lee(b, &l, 0x3B400000);
		int p1 = l.plazo;
		t.plazo = 100000; traspaso_escribe(b, &t); traspaso_lee(b, &l, 0x3B400000);
		int p2 = l.plazo;
		t.plazo = 0; traspaso_escribe(b, &t); traspaso_lee(b, &l, 0x3B400000);
		mira(p1 == 60 && p2 == 900 && l.plazo == 300, "K-7: el plazo se recorta a 60-900 (5 -> 60, 100000 -> 900, 0 -> 300)");
		mira(plazo_recorta(60) == 60 && plazo_recorta(900) == 900 && plazo_recorta(59) == 60 && plazo_recorta(901) == 900 &&
		     plazo_recorta(0xFFFFFFFFu) == 900, "plazo_recorta: los bordes");
		t.plazo = 300; t.dtb = 0x3B3FFFF8; t.dtb_tam = 4096; traspaso_escribe(b, &t);
		mira(traspaso_lee(b, &l, 0x3B400000) == 1 && l.dtb == 0, "K-7: un árbol que se sale de la RAM se deja en 0");
		t.dtb = 0x40000000; traspaso_escribe(b, &t);
		mira(traspaso_lee(b, &l, 0x3B400000) == 1 && l.dtb == 0, "K-7: un árbol por encima de la RAM, 0");
		t.dtb = 0xFFFFFFFFFFFFFFF8ull; t.dtb_tam = 4096; traspaso_escribe(b, &t);
		mira(traspaso_lee(b, &l, 0x3B400000) == 1 && l.dtb == 0, "K-7: una dirección de árbol que da la vuelta, 0");
		t.dtb = 0x2EFF0001; traspaso_escribe(b, &t);
		mira(traspaso_lee(b, &l, 0x3B400000) == 1 && l.dtb == 0, "K-7: un árbol sin alinear, 0");
		t.dtb = 0x2EFF0000; t.dtb_tam = 8u << 20; traspaso_escribe(b, &t);
		mira(traspaso_lee(b, &l, 0x3B400000) == 1 && l.dtb == 0, "K-7: un árbol de 8 MiB, 0");
		t.dtb_tam = 30000; t.en_prueba = 0; traspaso_escribe(b, &t);
		mira(traspaso_lee(b, &l, 0x3B400000) == 1 && l.en_prueba == 0 && l.dtb == 0x2EFF0000, "traspaso: sin la bandera, no está en prueba");
		for (int i = 0; i < 100000; i++) {
			for (int k = 0; k < 96; k++) b[k] = (u8)azar();
			if (i & 1) { p64(b, 0x58454B4150534948ull); p32(b + 8, 1); p32(b + 12, 96); }
			if (traspaso_lee(b, &l, 0x3B400000) != 0) colados++;
		}
		mira(colados == 0, "K-7 (fuzz): de 100 000 bloques al azar (la mitad con su magia), ninguno vale");
	}

	/* ---- el mapa de memoria (S-6) y el árbol ---- */
	{
		mira(mapa_pisa(0x2EFF0000, 0x10000) == 0 && mapa_pisa(0x100, 0x4000) == 0 && mapa_pisa(0x00880000, 0x680000) == 0,
		     "S-6: un árbol en su sitio de siempre (o debajo de 0x80000) no pisa nada");
		mira(mapa_pisa(0x00080000, 1) != 0 && mapa_pisa(0x0087FFFF, 1) != 0 && mapa_pisa(0x0007FFFF, 2) != 0 &&
		     mapa_pisa(0x00880000, 1) == 0, "S-6: la zona del núcleo, con sus bordes");
		mira(mapa_pisa(0x00F00000, 1) != 0 && mapa_pisa(0x00F01FFF, 1) != 0 && mapa_pisa(0x00F02000, 1) == 0 &&
		     mapa_pisa(0x00EFFFFF, 1) == 0, "S-6: el traspaso y el trampolín, con sus bordes");
		mira(mapa_pisa(0x01000000, 1) != 0 && mapa_pisa(0x01100FFF, 1) != 0 && mapa_pisa(0x01101000, 1) == 0 &&
		     mapa_pisa(0x00FFF000, 0x1001) != 0, "S-6: el búfer de recepción, con sus bordes");
		mira(mapa_pisa(0, 0x40000000) != 0 && mapa_pisa(0xFFFFFFFFFFFFF000ull, 0x2000) == 0 && mapa_pisa(0x80000, 0) == 0,
		     "S-6: uno que lo abarca todo pisa; uno que da la vuelta arriba, no; de tamaño 0, no");
		static const u8 arbol[8] = { 0xD0, 0x0D, 0xFE, 0xED, 0x00, 0x00, 0x75, 0x30 }, no[8] = { 0 };
		mira(dtb_tamano(arbol) == 30000 && dtb_tamano(no) == 0, "árbol de dispositivos: su tamaño (o 0 si no lo es)");
		char h[20];
		hex_texto(h, sizeof h, (const u8 *)"\x07\xe3\x02\x0f", 4);
		mira(!strcmp(h, "07e3020f"), "hex_texto");
		hex_texto(h, 5, (const u8 *)"\x07\xe3\x02\x0f", 4);
		mira(strlen(h) <= 4, "hex_texto: no se sale del sitio");
	}

	/* ---- K-9: la autocomprobación de la firma ---- */
	mira(firma_autoprueba(0) == 1, "K-9: la autocomprobación (SHA-512, RFC 8032 TEST 1 buena y con un bit cambiado mala) sale");
	veces_entre = 0;
	mira(firma_autoprueba(cuenta_entre) == 1 && veces_entre == 1,
	     "A-3: la autocomprobación llama UNA vez a lo que se le da (el refresco del vigilante) entre sus dos comprobaciones");

	/* ---- A-1 de la etapa 1: utf8_de_letras (la línea de la consola en UTF-8) ---- */
	{
		/* el búfer, de malloc y de los octetos justos: un octeto de más lo
		 * dice ASan. Primero, el de los llamantes (CONSOLA_MAXL*4+1) con
		 * todas las longitudes y anchos: siempre cabe la línea entera. */
		static const u32 una[4] = { 'a', 0xF1, 0x20AC, 0x1F600 };	/* a ñ € 😀 */
		const int TAM = CONSOLA_MAXL * 4 + 1;
		u32 lin[CONSOLA_MAXL];
		int mal = 0;
		for (int w = 0; w < 5; w++)		/* 4 = mezcladas */
			for (int n = 0; n <= CONSOLA_MAXL; n++) {
				int espera = 0;
				for (int i = 0; i < n; i++) {
					lin[i] = una[w < 4 ? w : (i * 7 + n) % 4];
					espera += lin[i] < 0x80 ? 1 : lin[i] < 0x800 ? 2 : lin[i] < 0x10000 ? 3 : 4;
				}
				char *b = malloc((size_t)TAM);
				int k = utf8_de_letras(b, TAM, lin, n);
				if (k != espera || (int)strlen(b) != k)
					mal++;
				free(b);
			}
		mira(mal == 0, "A-1: con el búfer de la consola (MAXL*4+1), de 0 a 66 letras de 1, 2, 3 y 4 octetos (y mezcladas): entera, sin salirse");
		/* la peor: 66 de 4 octetos = 264 y el cero = 265, justo */
		for (int i = 0; i < CONSOLA_MAXL; i++)
			lin[i] = 0x1F600;
		char *b = malloc((size_t)TAM);
		int k = utf8_de_letras(b, TAM, lin, CONSOLA_MAXL);
		mira(k == CONSOLA_MAXL * 4 && b[k] == 0 && (u8)b[0] == 0xF0 && (u8)b[k - 1] == 0x80,
		     "A-1: 66 letras de 4 octetos llenan los 265 justos (264 y el cero), sin cortar");
		free(b);
		/* búferes más pequeños (de 0 a 20): nunca fuera, solo letras
		 * enteras, y con tam <= 0 no se escribe nada */
		mal = 0;
		for (int tam = 0; tam <= 20; tam++)
			for (int w = 0; w < 4; w++) {
				for (int i = 0; i < CONSOLA_MAXL; i++)
					lin[i] = una[w];
				char *c = malloc(tam ? (size_t)tam : 1);
				c[0] = 'X';
				int r = utf8_de_letras(c, tam, lin, CONSOLA_MAXL);
				if (tam == 0) {
					if (r != 0 || c[0] != 'X')
						mal++;
				} else if (r > tam - 1 || c[r] != 0 || r % (w + 1) != 0)
					mal++;
				free(c);
			}
		mira(mal == 0, "A-1: con búferes de 0 a 20 octetos no se sale, corta en letra entera y con 0 no escribe");
	}


	/* ---- (etapa 2) sdpura.c: el CSD, el CID, el divisor del reloj, R1 ---- */
	printf("== La tarjeta SD (sdpura.c) ==\n");
	{
		u32 r[4];
		int est = -1;
		u32 real = 0;
		/* el CSD como lo deja el lector: el bit i del registro está en el i - 8 */
#define PON(hi, lo, v) do { for (int _i = (lo); _i <= (hi); _i++) { int _k = _i - 8; \
			if (((u64)(v) >> (_i - (lo))) & 1) r[_k / 32] |= 1u << (_k % 32); \
			else r[_k / 32] &= ~(1u << (_k % 32)); } } while (0)
		memset(r, 0, sizeof r);
		PON(127, 126, 1); PON(69, 48, 7579);
		mira(sd_csd_sectores(r, &est) == 7580ull * 1024 && est == 1, "CSD 2.0 (SDHC de 4 GB): (C_SIZE + 1) x 1024 sectores");
		memset(r, 0, sizeof r);
		PON(127, 126, 1); PON(69, 48, 0x3FFFFF);
		mira(sd_csd_sectores(r, &est) == 0x400000ull * 1024, "CSD 2.0 con C_SIZE máximo (SDXC de 2 TB): sin desbordar");
		memset(r, 0, sizeof r);
		PON(127, 126, 0); PON(83, 80, 10); PON(73, 62, 4095); PON(49, 47, 7);
		mira(sd_csd_sectores(r, &est) == 4194304 && est == 0, "CSD 1.0 (SDSC de 2 GB, bloques de 1024)");
		PON(83, 80, 12);
		mira(sd_csd_sectores(r, &est) == 0, "CSD 1.0 con READ_BL_LEN 12: no tiene sentido (0)");
		memset(r, 0, sizeof r);
		PON(127, 126, 2);
		mira(sd_csd_sectores(r, &est) == 0, "CSD 3.0 (SDUC): no se sabe (0)");
		memset(r, 0, sizeof r);
		PON(127, 126, 1);
		mira(sd_csd_sectores(r, &est) == 0, "CSD 2.0 con C_SIZE 0: no vale");
		memset(r, 0, sizeof r);
		PON(127, 120, 0x03); PON(119, 112, 'S'); PON(111, 104, 'D'); PON(103, 96, 'S'); PON(95, 88, 'U');
		PON(87, 80, 0x1B); PON(79, 72, '1'); PON(71, 64, '6'); PON(63, 56, 0x80); PON(19, 12, 26); PON(11, 8, 12);
		char cid[64];
		sd_cid_texto(r, cid, sizeof cid);
		mira(!strcmp(cid, "0x03 SD SU?16 rev 8.0 (2026/12)"), "el CID en letras, con lo que no se ve cambiado por «?»");
		u32 c = sd_divisor(250000000, 400000, 1, &real);
		mira(real <= 400000 && real > 390000 && c == (((313 & 0xFF) << 8) | ((313 >> 8) << 6)),
		     "divisor SDHCI 3.00: 250 MHz -> 400 kHz como mucho (N = 313, 10 bits)");
		sd_divisor(250000000, 25000000, 1, &real);
		mira(real == 25000000, "divisor SDHCI 3.00: 250 MHz -> 25 MHz justos");
		sd_divisor(41666666, 400000, 0, &real);
		mira(real <= 400000 && real > 300000, "divisor SDHCI 2.00 (potencias de 2): nunca por encima de lo pedido");
		sd_divisor(1000000, 25000000, 1, &real);
		mira(real == 1000000, "si la base es más lenta que lo pedido, la base");
		sd_divisor(250000000, 1, 1, &real);
		mira(real <= 250000000 / 2046 + 1, "lo más lento que se puede (N = 1023)");
		mira(sd_r1_error(0x900) == 0 && !strcmp(sd_r1_estado(0x900), "tran"), "R1 sin errores en «tran»");
		mira(sd_r1_error(1u << 26) && strstr(sd_r1_error(1u << 26), "protegida"), "R1: protegida contra escritura, en español");
		mira(!strcmp(sd_r1_estado(15u << 9), "?"), "R1 con un estado que no existe: «?»");
#undef PON
	}
	printf("== %d bien, %d mal ==\n", bien_n, mal_n);
	return mal_n ? 1 : 0;
}
