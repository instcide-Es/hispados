/*
 * hermes_prueba.c - El controlador de la Lucent WaveLAN/ORiNOCO (Hermes I,
 * wifi/nucleo/radio_hermes.c) contra el modelo de la tarjeta
 * (tests/wifi/hermes_modelo.c), en el anfitrión: puesta en marcha, firmware
 * y MAC, búsqueda (la de Lucent y la extendida de los 9.x), red abierta, WEP
 * de 64 y 128 bits (con clave buena y mala), WEP solo con clave compartida,
 * WPA2 (lo dice y no lo intenta), ARP, DHCP y eco, desconectar y la tarjeta
 * sacada. Lo usa tests/run_hermes_tests.sh.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "nucleo.h"
#include "llamadas.h"
#include "hermes_modelo.h"

int hermes_busca(void);
int hermes_monta(struct radio **r);
int hermes_enciende(void);
void hermes_cuentas(d32 *bien, d32 *mal, int *vel);
void hermes_resumen(void);
extern const struct completa hermes_completa;
d32 hl_pcm_io;

static int fallos, hechas, charla;
static unsigned long reloj;
static char registro[1 << 20];
static int reg_n;

void hl_log(int nivel, const char *f, ...)
{
	va_list ap;
	char l[512];

	va_start(ap, f);
	vsnprintf(l, sizeof(l), f, ap);
	va_end(ap);
	if (reg_n + (int)strlen(l) < (int)sizeof(registro) - 1) {
		strcpy(registro + reg_n, l);
		reg_n += strlen(l);
	}
	if (charla || nivel == 0)
		fputs(l, stdout);
}
unsigned long hl_jiffies(void) { return reloj; }
void hl_udelay(unsigned long us) { static unsigned long r; r += us; reloj += r / 1000; r %= 1000; }
d32 hl_azar(void) { return rand(); }

/* lo que llega para arriba */
static o8 llegadas[64][1514];
static int llegadas_n[64], nl;
void w_entrega_eth(const o8 *t, int n)
{
	if (nl < 64) {
		memcpy(llegadas[nl], t, n);
		llegadas_n[nl++] = n;
	}
}

static void comprueba(int c, const char *que)
{
	hechas++;
	if (c) {
		printf("  bien: %s\n", que);
	} else {
		printf("  MAL:  %s\n", que);
		fallos++;
	}
}

static const struct completa *fm = &hermes_completa;
static struct w_info inf;

static void corre(int ms)
{
	unsigned long fin = reloj + ms;
	while (reloj < fin) {
		fm->sondear();
		reloj += 10;
	}
}

/* esperar a conectar (o a un fallo) */
static int espera_conexion(int ms)
{
	unsigned long fin = reloj + ms;
	while (reloj < fin) {
		fm->sondear();
		fm->estado(&inf);
		if (inf.estado == W_CONECTADO || inf.fallo)
			return inf.estado == W_CONECTADO;
		reloj += 10;
	}
	return 0;
}

static struct w_red *red_llamada(const char *n)
{
	struct w_red *l;
	int k = fm->redes(&l), i;
	for (i = 0; i < k; i++)
		if (l[i].ssid_n == strlen(n) && !memcmp(l[i].ssid, n, l[i].ssid_n))
			return &l[i];
	return NULL;
}

static const o8 mi_mac[6] = { 0x00, 0x02, 0x2D, 0x09, 0x52, 0xD7 };
static const o8 ip_ap[4] = { 192, 168, 88, 1 };

/* ARP «¿quién tiene 192.168.88.1?» y esperar la respuesta */
static int arp_ap(void)
{
	o8 t[42];
	int i;

	memset(t, 0xFF, 6);
	memcpy(t + 6, mi_mac, 6);
	t[12] = 0x08; t[13] = 0x06;
	o8 a[28] = { 0, 1, 8, 0, 6, 4, 0, 1 };
	memcpy(a + 8, mi_mac, 6);
	a[14] = 192; a[15] = 168; a[16] = 88; a[17] = 50;
	memcpy(a + 24, ip_ap, 4);
	memcpy(t + 14, a, 28);
	nl = 0;
	if (fm->enviar_eth(t, 42))
		return 0;
	corre(200);
	for (i = 0; i < nl; i++)
		if (llegadas_n[i] >= 42 && llegadas[i][12] == 0x08 && llegadas[i][13] == 0x06 && llegadas[i][21] == 2 &&
		    !memcmp(llegadas[i] + 28, ip_ap, 4) && !memcmp(llegadas[i], mi_mac, 6))
			return 1;
	return 0;
}

static p16 suma(const o8 *d, int n)
{
	unsigned x = 0;
	int i;
	for (i = 0; i + 1 < n; i += 2)
		x += (d[i] << 8) | d[i + 1];
	if (n & 1)
		x += d[n - 1] << 8;
	while (x >> 16)
		x = (x & 0xffff) + (x >> 16);
	return ~x;
}

/* DHCP DISCOVER por difusión -> la IP que ofrece (0 si nada) */
static int dhcp(o8 *ip)
{
	static o8 t[14 + 20 + 8 + 300];
	o8 *p = t + 14, *u = p + 20, *b = u + 8;
	p16 c;
	int i;

	memset(t, 0, sizeof(t));
	memset(t, 0xFF, 6);
	memcpy(t + 6, mi_mac, 6);
	t[12] = 0x08;
	p[0] = 0x45; p[2] = (20 + 8 + 300) >> 8; p[3] = (20 + 8 + 300) & 0xFF; p[8] = 64; p[9] = 17;
	memset(p + 16, 0xFF, 4);
	c = suma(p, 20); p[10] = c >> 8; p[11] = c;
	u[1] = 68; u[3] = 67; u[4] = (8 + 300) >> 8; u[5] = (8 + 300) & 0xFF;
	b[0] = 1; b[1] = 1; b[2] = 6; b[4] = 0x12; b[5] = 0x34;
	memcpy(b + 28, mi_mac, 6);
	b[236] = 99; b[237] = 130; b[238] = 83; b[239] = 99;
	b[240] = 53; b[241] = 1; b[242] = 1; b[243] = 255;
	nl = 0;
	if (fm->enviar_eth(t, sizeof(t)))
		return 0;
	corre(300);
	for (i = 0; i < nl; i++) {
		o8 *x = llegadas[i];
		if (llegadas_n[i] > 14 + 28 + 240 && x[12] == 0x08 && x[13] == 0 && x[14 + 9] == 17 && x[14 + 20 + 3] == 68) {
			memcpy(ip, x + 14 + 28 + 16, 4);
			return 1;
		}
	}
	return 0;
}

/* eco ICMP de 1000 octetos a 192.168.88.1 */
static int eco(void)
{
	static o8 t[14 + 20 + 1008];
	o8 *p = t + 14, *ic = p + 20;
	p16 c;
	int i, n = 1008;

	memset(t, 0, sizeof(t));
	memcpy(t, llegadas[0] + 6, 6);		/* (da igual: la tarjeta lo manda al punto de acceso) */
	memcpy(t + 6, mi_mac, 6);
	t[12] = 0x08;
	p[0] = 0x45; p[2] = (20 + n) >> 8; p[3] = (20 + n) & 0xFF; p[8] = 64; p[9] = 1;
	p[12] = 192; p[13] = 168; p[14] = 88; p[15] = 50;
	memcpy(p + 16, ip_ap, 4);
	c = suma(p, 20); p[10] = c >> 8; p[11] = c;
	ic[0] = 8; ic[4] = 0xAB; ic[6] = 0; ic[7] = 1;
	for (i = 8; i < n; i++)
		ic[i] = i;
	c = suma(ic, n); ic[2] = c >> 8; ic[3] = c;
	nl = 0;
	if (fm->enviar_eth(t, sizeof(t)))
		return 0;
	corre(200);
	for (i = 0; i < nl; i++) {
		o8 *x = llegadas[i];
		if (llegadas_n[i] == (int)sizeof(t) && x[14 + 9] == 1 && x[34] == 0 && x[38] == 0xAB &&
		    !memcmp(x + 42, ic + 8, n - 8))
			return 1;
	}
	return 0;
}

static struct hm_red redes[] = {
	{ "Biblioteca", { 0x02, 0xAA, 0, 0, 0, 1 }, 1, 0x95 - 48, HM_ABIERTA },
	{ "CasaWEP64", { 0x02, 0xAA, 0, 0, 0, 2 }, 6, 0x95 - 55, HM_WEP, "hispa", 5 },
	{ "CasaWEP128", { 0x02, 0xAA, 0, 0, 0, 3 }, 11, 0x95 - 60, HM_WEP,
	  { 0x12, 0x34, 0x56, 0x78, 0x90, 0x12, 0x34, 0x56, 0x78, 0x90, 0x12, 0x34, 0x56 }, 13 },
	{ "Vecino WPA2", { 0x02, 0xAA, 0, 0, 0, 4 }, 3, 0x95 - 70, HM_WPA2 },
	{ "Compartida", { 0x02, 0xAA, 0, 0, 0, 5 }, 9, 0x95 - 65, HM_WEP, "12345", 5, 1 },
};

static void ronda(int mayor, int menor)
{
	struct radio *r;
	struct w_red *w;
	o8 ip[4];
	char t[80];
	int q0;

	printf("== Firmware %d.%02d%s ==\n", mayor, menor, mayor >= 9 ? " (búsqueda extendida)" : "");
	hm_inicia(mayor, menor);
	hm_redes(redes, sizeof(redes) / sizeof(redes[0]));
	hm_quejas = 0;
	hm_difusiones = 0;
	hl_pcm_io = 0;
	comprueba(hermes_busca() == 1, "sin PC Card (puerto 0): no hay tarjeta");
	hl_pcm_io = HM_IO;
	comprueba(hermes_busca() == 0, "busca: la tarjeta contesta (SWSUPPORT0)");
	comprueba(hermes_monta(&r) == 0, "monta: puesta a cero, firmware y MAC");
	comprueba(!memcmp(r->mac, mi_mac, 6), "la MAC es la de la etiqueta (00:02:2D:09:52:D7)");
	snprintf(t, sizeof(t), "FIRMWARE Lucent/Agere %d.%02d", mayor, menor);
	comprueba(strstr(registro, t) != NULL, "el registro dice la versión del firmware");
	comprueba(strstr(registro, "WPA y WPA2: NO") != NULL, "el registro dice que no puede con WPA");
	comprueba(hermes_enciende() == 0, "enciende: búfer de envío y puerto en marcha");
	comprueba(fm->capac == LL_CAP_WEP, "capacidades: WEP (sin WPA2)");

	/* buscar */
	fm->barrer();
	comprueba(fm->barriendo(), "buscando");
	corre(1000);
	comprueba(!fm->barriendo(), "la búsqueda acaba");
	comprueba(fm->redes(&w) == 5, "se ven las 5 redes");
	comprueba(w[0].senal == -48 && !memcmp(w[0].ssid, "Biblioteca", 10), "la de más señal, la primera (-48 dBm)");
	comprueba(red_llamada("CasaWEP128") && red_llamada("CasaWEP128")->canal == 11, "canal de CasaWEP128: 11");
	comprueba(red_llamada("Biblioteca")->seguridad == W_SEG_ABIERTA, "Biblioteca: abierta");
	if (mayor >= 9) {
		comprueba(red_llamada("CasaWEP64")->seguridad == W_SEG_WEP, "CasaWEP64: WEP");
		comprueba(red_llamada("Vecino WPA2")->seguridad == W_SEG_WPA2, "Vecino WPA2: WPA2 (por su elemento RSN)");
	} else {
		comprueba(red_llamada("CasaWEP64")->seguridad == W_SEG_CIFRADA, "CasaWEP64: cifrada (sin saber si WEP o WPA)");
		comprueba(red_llamada("Vecino WPA2")->seguridad == W_SEG_CIFRADA, "Vecino WPA2: cifrada");
	}
	comprueba(strstr(registro, "red «CasaWEP64», canal 6, señal -55 dBm") != NULL, "el registro apunta las redes vistas");

	/* abierta */
	fm->conectar((const o8 *)"Biblioteca", 10, NULL, 0);
	comprueba(espera_conexion(3000), "conecta con la abierta");
	comprueba(inf.canal == 1 && inf.senal == -48 && inf.bssid[5] == 1, "canal, señal y punto de acceso");
	comprueba(hm_wep_puesto == 0, "sin WEP");
	comprueba(arp_ap(), "ARP: contesta el punto de acceso");
	comprueba(dhcp(ip) && ip[3] == 50, "DHCP: da 192.168.88.50");
	comprueba(eco(), "eco ICMP de 1000 octetos, idéntico");

	/* WEP de 64 bits, clave buena (5 letras) */
	fm->conectar((const o8 *)"CasaWEP64", 9, (const o8 *)"hispa", 5);
	comprueba(espera_conexion(3000), "WEP de 64: conecta");
	comprueba(hm_wep_puesto == 1 && hm_auth_puesta == 1, "WEP puesto, autenticación abierta");
	comprueba(dhcp(ip) && eco(), "WEP de 64: DHCP y eco");
	fm->estado(&inf);
	comprueba(inf.seguridad == W_SEG_WEP, "estado: WEP");

	/* WEP de 64 bits, clave mala: se conecta, pero no se descifra nada */
	hm_difusiones = 300;
	fm->conectar((const o8 *)"CasaWEP64", 9, (const o8 *)"malas", 5);
	comprueba(espera_conexion(3000), "WEP de 64 con clave mala: se asocia (autenticación abierta)");
	corre(2000);
	fm->estado(&inf);
	comprueba(inf.fallo == W_F_CLAVE, "pero las tramas no se descifran: dice que la clave no es");
	comprueba(!dhcp(ip), "y DHCP no contesta");
	hm_difusiones = 0;

	/* WEP de 128 bits (13 octetos, como de 26 cifras) */
	fm->conectar((const o8 *)"CasaWEP128", 10, redes[2].clave, 13);
	comprueba(espera_conexion(3000), "WEP de 128: conecta");
	comprueba(dhcp(ip) && eco(), "WEP de 128: DHCP y eco");

	/* solo clave compartida */
	fm->conectar((const o8 *)"Compartida", 10, (const o8 *)"12345", 5);
	comprueba(espera_conexion(8000), "WEP con clave compartida: tras el rechazo de la abierta, conecta");
	comprueba(hm_auth_puesta == 2, "con la autenticación de clave compartida");
	comprueba(strstr(registro, "se prueba con la autenticación de clave compartida") != NULL, "y lo apunta");
	fm->conectar((const o8 *)"Compartida", 10, (const o8 *)"54321", 5);
	espera_conexion(8000);
	comprueba(inf.estado != W_CONECTADO && inf.fallo == W_F_CLAVE, "clave compartida mala: «la contraseña no es»");

	/* WPA2 */
	{
		o8 pmk[32] = { 1 };
		fm->conectar((const o8 *)"Vecino WPA2", 11, pmk, 32);
		fm->estado(&inf);
		comprueba(inf.estado == W_PARADO && inf.fallo == W_F_SEGURIDAD, "WPA2 (con la PMK): no se intenta, fallo de seguridad");
		fm->conectar((const o8 *)"Vecino WPA2", 11, (const o8 *)"hispa", 5);
		if (mayor >= 9) {
			fm->estado(&inf);
			comprueba(inf.fallo == W_F_SEGURIDAD, "WPA2 con clave WEP: se sabe que es WPA2, no se intenta");
		} else {
			espera_conexion(8000);
			comprueba(inf.estado != W_CONECTADO && inf.fallo, "WPA2 con clave WEP: no conecta y lo dice");
		}
	}
	comprueba(strstr(registro, "NO puede con WPA ni WPA2") != NULL, "el registro lo explica");

	/* desconectar */
	fm->conectar((const o8 *)"Biblioteca", 10, NULL, 0);
	espera_conexion(3000);
	fm->desconectar();
	fm->estado(&inf);
	comprueba(inf.estado == W_PARADO && inf.ssid_n == 0, "desconectar");
	comprueba(fm->enviar_eth(llegadas[0], 60) < 0, "sin conexión no se envía");
	/* la red que no existe */
	fm->conectar((const o8 *)"NoEstá", 7, NULL, 0);
	espera_conexion(25000);
	comprueba(inf.estado != W_CONECTADO && inf.fallo == W_F_NO_ESTA, "una red que no está: «no aparece» a los 20 s");

	q0 = hm_quejas;
	comprueba(q0 == 0, "el modelo no se ha quejado de nada");
	hermes_resumen();
	comprueba(strstr(registro, "HERMES: E/S 0100h") != NULL, "resumen para el registro");

	/* la tarjeta se saca */
	fm->conectar((const o8 *)"Biblioteca", 10, NULL, 0);
	espera_conexion(3000);
	hm_sacada = 1;
	corre(100);
	fm->estado(&inf);
	comprueba(inf.estado == W_PARADO && strstr(registro, "¿se ha sacado de la ranura?"), "tarjeta sacada: lo dice y para");
	hm_sacada = 0;
}

int main(int argc, char **argv)
{
	charla = argc > 1 && !strcmp(argv[1], "-v");
	ronda(7, 52);		/* una Silver con su firmware de fábrica */
	reg_n = 0;
	registro[0] = 0;
	ronda(9, 48);		/* la última de Agere: búsqueda extendida */
	if (charla)
		fputs(registro, stdout);
	printf("hermes_prueba: %d comprobaciones, %d fallos\n", hechas, fallos);
	return fallos != 0;
}
