/* cdcecm.c - la red por USB de clase CDC Ethernet (ECM): la de QEMU
 * («-device usb-net», en su segunda configuración; la primera es RNDIS) y
 * los adaptadores USB de cable que hablan ECM (en los USB de la Pi).
 *  - la interfaz de comunicaciones (clase 2, subclase 6) trae el
 *    descriptor funcional de Ethernet (CS_INTERFACE 0x24, subtipo 0x0F) con
 *    iMACAddress: el texto de 12 cifras hexadecimales con la MAC;
 *  - la de datos (clase 0x0A): su variante 0 no tiene extremos; se pone la
 *    1 (SET_INTERFACE), que trae los dos a granel;
 *  - el filtro de paquetes (SET_ETHERNET_PACKET_FILTER, 0x43): los nuestros,
 *    los de difusión y los de multidifusión;
 *  - las tramas van tal cual por los extremos a granel; si una trama mide
 *    un múltiplo del paquete se le añade un octeto (así no hace falta el
 *    paquete de largo cero para que el otro lado sepa que se acabó).
 * El enlace se da por bueno (los avisos de la interfaz de control, para más
 * adelante).
 *
 * De dónde sale: «Universal Serial Bus Class Definitions for Communications
 * Devices» 1.2 y su subclase «Ethernet Control Model» (ECM120) de usb.org;
 * el diseño, el de Hispa-64 (castel/nucleo64/usbred64.cas, sin su código).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "usb.h"
#include "red.h"

static UsbAparato *ap;
static UsbExtremo ex_in, ex_out;
static UsbPedido pedido;
static u8 __attribute__((aligned(64))) rx[2048];
static u8 __attribute__((aligned(64))) tx[1600];
static RedNic nic;

static int envia(const u8 *t, int n)
{
	if (!ap || n > 1514)
		return 0;
	memcpy(tx, t, (usize)n);
	if (n % ex_out.mps == 0)
		tx[n++] = 0;
	return dwc2_granel(&ex_out, tx, (u32)n, 100) == n;
}

static void sondea(void)
{
	if (ap && !ap->usado) {		/* lo han desenchufado */
		ap = 0;
		nic.enlace = 0;
		serie_dice("Red: se ha quitado el adaptador CDC-ECM.");
	}
	if (!ap)
		return;
	for (int vueltas = 0; vueltas < 4; vueltas++) {
		int r = dwc2_mira(&pedido);
		if (r == -1)
			return;
		if (r >= 14)
			red_recibe(rx, r);
		else if (r == USB_ATASCO)
			usb_control(ap, 0x02, 1, 0, (u16)(ex_in.num | 0x80), 0, 0);
		dwc2_arma(&pedido);
	}
}

static int hex(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

int cdcecm_prueba(UsbAparato *a)
{
	int pos = 0, ifz_com = -1, ifz_datos = -1, imac = 0, ifz_actual = -1;
	const u8 *d;
	while ((d = usb_descriptor(a, &pos, -1))) {
		if (d[1] == 4 && d[0] >= 9) {
			ifz_actual = d[2];
			if (d[5] == 2 && d[6] == 6)
				ifz_com = d[2];
			else if (d[5] == 0x0A && ifz_datos < 0)
				ifz_datos = d[2];
		} else if (d[1] == 0x24 && d[0] >= 13 && d[2] == 0x0F && ifz_actual == ifz_com)
			imac = d[3];
	}
	if (ifz_com < 0 || ifz_datos < 0)
		return 0;
	if (ap && ap->usado)
		return 0;		/* ya hay uno: un solo adaptador CDC-ECM */
	ap = a;
	if (usb_pon_interfaz(a, ifz_datos, 1) < 0 ||
	    !usb_extremo(a, ifz_datos, 1, EP_GRANEL, 1, &ex_in) ||
	    !usb_extremo(a, ifz_datos, 1, EP_GRANEL, 0, &ex_out)) {
		serie_dice("Red: el aparato CDC-ECM no da sus extremos a granel (o su tamaño de paquete no vale).");
		ap = 0;
		return 0;
	}
	char t[40];
	int ok = usb_texto(a, imac, t, sizeof t) >= 12;
	for (int i = 0; ok && i < 6; i++) {
		int h = hex(t[2 * i]), l = hex(t[2 * i + 1]);
		if (h < 0 || l < 0)
			ok = 0;
		else
			nic.mac[i] = (u8)(h * 16 + l);
	}
	if (!ok) {
		u8 m[6] = { 0x02, 0x48, 0x49, 0x53, 0x50, 0x41 };
		memcpy(nic.mac, m, 6);
	}
	usb_control(a, 0x21, 0x43, 0x1C, (u16)ifz_com, 0, 0);
	nic.nombre = "CDC-ECM (Ethernet por USB)";
	nic.envia = envia;
	nic.sondea = sondea;
	nic.vigila = 0;
	nic.enlace = 1;
	nic.mbps = a->vel == USB_ALTA ? 100 : 10;
	nic.duplex = 1;
	pedido.canal = CANAL_CDCECM;
	pedido.ex = &ex_in;
	pedido.buf = rx;
	pedido.tam = sizeof rx - sizeof rx % ex_in.mps;
	pedido.armado = 0;
	dwc2_arma(&pedido);
	a->controlador = "red CDC-ECM";
	usb_anota("red CDC-ECM en el aparato %d (%04x:%04x): interfaces %d y %d, granel %d/%d de %u",
		  a->dir, a->vid, a->pid, ifz_com, ifz_datos, ex_in.num, ex_out.num, ex_in.mps);
	red_nic(&nic);
	return 1;
}
