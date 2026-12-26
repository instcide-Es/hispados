/* lan9514.c - la red de cable de la Raspberry Pi 3 Model B: la parte
 * Ethernet 10/100 del Microchip (antes SMSC) LAN9514, que cuelga del puerto
 * 1 de su propio concentrador USB (0424:EC00; el LAN9512 es igual, y los
 * LAN9500/LAN9500A, 0424:9500 y 0424:9E00, hablan lo mismo).
 *
 * Cómo se habla con él: sus registros de 32 bits se leen y escriben con dos
 * peticiones de control del fabricante (0xA1 leer, 0xA0 escribir; el
 * registro en wIndex, 4 octetos), el PHY de dentro (dirección 1) por los
 * registros MII_ADDR/MII_DATA, y las tramas van por los extremos a granel:
 *  - al mandar, cada trama lleva delante dos palabras de orden («TX Command
 *    A» y «B»: redpura.c, lan95xx_cabecera_tx);
 *  - al recibir, un pedido a granel de 16 KiB se queda siempre armado (en
 *    su canal del DWC2); trae una o varias tramas, cada una con su palabra
 *    de estado delante y alineadas a 4 octetos (redpura.c, lan95xx_trocea).
 *
 * La MAC: la Pi 3 no lleva EEPROM para el LAN9514; la suya la da el
 * firmware (etiqueta GET_BOARD_MAC_ADDRESS, 0x00010003, del buzón) y se le
 * pone al chip (ADDRL/ADDRH). Si el buzón no la diera, la del chip; y si
 * tampoco, una «administrada localmente» hecha con el número de serie.
 *
 * DE DÓNDE SALE: las hojas de datos públicas de Microchip «LAN9514/
 * LAN9514i USB 2.0 Hub and 10/100 Ethernet Controller» y «LAN9500/LAN9500i
 * … Ethernet Controller» (la del LAN9514 remite a la del LAN9500 para la
 * parte de red): las peticiones del fabricante, el mapa de registros
 * (ID_REV 0x00, INT_STS 0x08, TX_CFG 0x10, HW_CFG 0x14, PM_CTRL 0x20,
 * LED_GPIO_CFG 0x24, AFC_CFG 0x2C, BURST_CAP 0x38, MAC_CR 0x100, ADDRH 0x104,
 * ADDRL 0x108, MII_ADDR 0x114, MII_DATA 0x118, COE_CR 0x130) y sus bits
 * (HW_CFG: SRST 0, BCE 1, LRST 3, MEF 5, BIR 12; PM_CTRL: PHY_RST 4;
 * MAC_CR: RXEN 2, TXEN 3, FDPX 20; TX_CFG: TX_ON 2; MII_ADDR: BZY 0,
 * escribir 1, registro 10:6, PHY 15:11; LED_GPIO_CFG: velocidad, enlace y
 * dúplex en los LED). Los registros del PHY son los de IEEE 802.3, cláusula
 * 22 (BMCR 0, BMSR 1, ANAR 4, ANLPAR 5) y la negociación, la cláusula 28.
 * La MAC del buzón: documentación pública de Raspberry Pi. NO se ha mirado
 * ni copiado el código de Linux (smsc95xx, GPL), ni el de USPi o Circle.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "usb.h"
#include "red.h"

#define ID_REV        0x00
#define INT_STS       0x08
#define TX_CFG        0x10
#define HW_CFG        0x14
#define PM_CTRL       0x20
#define LED_GPIO_CFG  0x24
#define AFC_CFG       0x2C
#define BURST_CAP     0x38
#define BULK_IN_DLY   0x6C
#define MAC_CR        0x100
#define ADDRH         0x104
#define ADDRL         0x108
#define MII_ADDR      0x114
#define MII_DATA      0x118
#define COE_CR        0x130

#define HW_SRST   (1u << 0)
#define HW_BCE    (1u << 1)
#define HW_LRST   (1u << 3)
#define HW_MEF    (1u << 5)
#define HW_BIR    (1u << 12)
#define PM_PHY_RST (1u << 4)
#define MAC_RXEN  (1u << 2)
#define MAC_TXEN  (1u << 3)
#define MAC_FDPX  (1u << 20)
#define TX_ON     (1u << 2)

#define PHY 1
#define RX_TAM 16384

static UsbAparato *ap;
static UsbExtremo ex_in, ex_out;
static UsbPedido pedido;
static u8 __attribute__((aligned(64))) rx[RX_TAM];
static u8 __attribute__((aligned(64))) tx[1600];
static RedNic nic;
static u32 id_rev;

static int lee(u32 reg, u32 *v)
{
	u8 b[4];
	int r = usb_control(ap, 0xC0, 0xA1, 0, (u16)reg, 4, b);
	if (r < 4)
		return 0;
	*v = (u32)b[0] | ((u32)b[1] << 8) | ((u32)b[2] << 16) | ((u32)b[3] << 24);
	return 1;
}

static int escribe(u32 reg, u32 v)
{
	u8 b[4] = { (u8)v, (u8)(v >> 8), (u8)(v >> 16), (u8)(v >> 24) };
	return usb_control(ap, 0x40, 0xA0, 0, (u16)reg, 4, b) >= 0;
}

static int espera_bit(u32 reg, u32 bit, u32 tope_ms)
{
	u32 v;
	for (u32 i = 0; i < tope_ms; i++) {
		if (!lee(reg, &v))
			return 0;
		if (!(v & bit))
			return 1;
		espera_us(1000);
	}
	return 0;
}

static int mii_lee(int reg, u16 *v)
{
	u32 x;
	if (!espera_bit(MII_ADDR, 1, 100))
		return 0;
	escribe(MII_ADDR, ((u32)PHY << 11) | ((u32)reg << 6) | 1);
	if (!espera_bit(MII_ADDR, 1, 100) || !lee(MII_DATA, &x))
		return 0;
	*v = (u16)x;
	return 1;
}

static int mii_escribe(int reg, u16 v)
{
	if (!espera_bit(MII_ADDR, 1, 100))
		return 0;
	escribe(MII_DATA, v);
	escribe(MII_ADDR, ((u32)PHY << 11) | ((u32)reg << 6) | 2 | 1);
	return espera_bit(MII_ADDR, 1, 100);
}

static int envia(const u8 *t, int n)
{
	if (n > 1514 || !ap)
		return 0;
	memcpy(tx + 8, t, (usize)n);
	int total = lan95xx_cabecera_tx(tx, n);
	return dwc2_granel(&ex_out, tx, (u32)total, 100) == total;
}

static void una_trama(const u8 *t, int n, void *dato)
{
	(void)dato;
	red_recibe(t, n);
}

static void sondea(void)
{
	if (!ap)
		return;
	for (int vueltas = 0; vueltas < 4; vueltas++) {
		int r = dwc2_mira(&pedido);
		if (r == -1)
			return;			/* sigue esperando */
		if (r > 0) {
			int malas = 0;
			lan95xx_trocea(rx, r, una_trama, 0, &malas);
			nic.rx_mal += (u32)malas;
		} else if (r == USB_ATASCO)
			usb_control(ap, 0x02, 1, 0, (u16)(ex_in.num | 0x80), 0, 0);	/* CLEAR_FEATURE ENDPOINT_HALT */
		dwc2_arma(&pedido);
	}
}

/* cada segundo: el enlace por el PHY (BMSR guarda la caída: se lee dos
 * veces) y, si ha cambiado, el dúplex en MAC_CR */
static void vigila(void)
{
	u16 bmsr = 0, anar = 0, anlpar = 0;
	if (!mii_lee(1, &bmsr) || !mii_lee(1, &bmsr))
		return;
	int enlace = (bmsr & (1 << 2)) != 0;
	int mbps = 10, duplex = 0;
	if (enlace && mii_lee(4, &anar) && mii_lee(5, &anlpar)) {
		u16 comun = anar & anlpar;
		if (comun & 0x0100) { mbps = 100; duplex = 1; }
		else if (comun & 0x0080) { mbps = 100; duplex = 0; }
		else if (comun & 0x0040) { mbps = 10; duplex = 1; }
		else { mbps = 10; duplex = 0; }
	}
	if (enlace != nic.enlace || (enlace && (mbps != nic.mbps || duplex != nic.duplex))) {
		u32 cr;
		if (enlace && lee(MAC_CR, &cr)) {
			cr = duplex ? (cr | MAC_FDPX) : (cr & ~MAC_FDPX);
			escribe(MAC_CR, cr);
		}
		nic.enlace = enlace;
		nic.mbps = mbps;
		nic.duplex = duplex;
		if (enlace)
			serie_dice("Red: cable conectado, %d Mbit/s, dúplex %s.", mbps, duplex ? "completo" : "medio");
		else
			serie_dice("Red: sin cable (o el router apagado).");
	}
}

int lan9514_prueba(UsbAparato *a)
{
	if (a->vid != 0x0424 || (a->pid != 0xEC00 && a->pid != 0x9500 && a->pid != 0x9E00))
		return 0;
	ap = a;
	if (!usb_extremo(a, 0, 0, EP_GRANEL, 1, &ex_in) || !usb_extremo(a, 0, 0, EP_GRANEL, 0, &ex_out)) {
		usb_anota("LAN9514: NO TIENE sus extremos a granel (o su tamaño de paquete no vale)");
		ap = 0;
		return 0;
	}
	u32 v;
	if (!lee(ID_REV, &id_rev)) {
		usb_anota("LAN9514: NO CONTESTA a sus peticiones (ID_REV)");
		ap = 0;
		return 0;
	}
	/* 1. reinicio «ligero» y el del PHY */
	lee(HW_CFG, &v);
	escribe(HW_CFG, v | HW_LRST);
	if (!espera_bit(HW_CFG, HW_LRST, 100))
		usb_anota("LAN9514: no acaba su reinicio (HW_CFG)");
	escribe(PM_CTRL, PM_PHY_RST);
	if (!espera_bit(PM_CTRL, PM_PHY_RST, 100))
		usb_anota("LAN9514: el PHY no acaba su reinicio (PM_CTRL)");

	/* 2. la MAC: la del firmware */
	u32 d[2] = { 0, 0 };
	u8 *m = nic.mac;
	if (buzon_etiqueta(0x00010003, d, 0, 2) >= 2 && (d[0] || d[1])) {
		for (int i = 0; i < 4; i++)
			m[i] = (u8)(d[0] >> (8 * i));
		m[4] = (u8)d[1];
		m[5] = (u8)(d[1] >> 8);
	} else {
		u32 lo = 0, hi = 0;
		lee(ADDRL, &lo);
		lee(ADDRH, &hi);
		for (int i = 0; i < 4; i++)
			m[i] = (u8)(lo >> (8 * i));
		m[4] = (u8)hi;
		m[5] = (u8)(hi >> 8);
		if ((!lo && !(hi & 0xFFFF)) || (lo == 0xFFFFFFFFu)) {
			m[0] = 0x02; m[1] = 0x48; m[2] = 0x49;
			m[3] = (u8)(placa.serie_lo >> 16);
			m[4] = (u8)(placa.serie_lo >> 8);
			m[5] = (u8)placa.serie_lo;
		}
	}
	escribe(ADDRL, (u32)m[0] | ((u32)m[1] << 8) | ((u32)m[2] << 16) | ((u32)m[3] << 24));
	escribe(ADDRH, (u32)m[4] | ((u32)m[5] << 8));

	/* 3. recibir: varias tramas por pedido, hasta 16 KiB (32 paquetes de
	 * 512); si no hay nada, NAK (BIR a 1, «Bulk-In Empty Response»: con 0
	 * contesta un paquete de largo cero cada vez; la 0.0.3 lo tenía al
	 * revés. Así el DWC2 espera solo, sin pedidos vacíos; y si llegara
	 * uno vacío, se vuelve a armar: vale con los dos); sin suma de
	 * comprobación por el chip */
	escribe(BURST_CAP, RX_TAM / 512);
	escribe(BULK_IN_DLY, 0x800);
	lee(HW_CFG, &v);
	escribe(HW_CFG, v | HW_MEF | HW_BCE | HW_BIR);
	escribe(INT_STS, 0xFFFFFFFF);
	escribe(COE_CR, 0);
	/* los LED del conector: velocidad, enlace/actividad y dúplex */
	escribe(LED_GPIO_CFG, (1u << 24) | (1u << 20) | (1u << 16));

	/* 4. el PHY: reinicio (BMCR bit 15), anunciar 10/100 medio/completo y
	 * negociar */
	mii_escribe(0, 0x8000);
	for (int i = 0; i < 100; i++) {
		u16 b;
		if (mii_lee(0, &b) && !(b & 0x8000))
			break;
		espera_us(1000);
	}
	mii_escribe(4, 0x01E1);
	mii_escribe(0, (1 << 12) | (1 << 9));

	/* 5. emitir y recibir */
	lee(MAC_CR, &v);
	escribe(MAC_CR, v | MAC_TXEN | MAC_RXEN);
	escribe(TX_CFG, TX_ON);
	u16 phy1 = 0, phy2 = 0;		/* el identificador del PHY (802.3, registros 2 y 3) */
	mii_lee(2, &phy1);
	mii_lee(3, &phy2);
	lee(MAC_CR, &v);

	nic.nombre = "LAN9514 (Microchip/SMSC, 10/100, por USB)";
	nic.envia = envia;
	nic.sondea = sondea;
	nic.vigila = vigila;
	nic.enlace = 0;
	pedido.canal = CANAL_LAN9514;
	pedido.ex = &ex_in;
	pedido.buf = rx;
	pedido.tam = RX_TAM;
	pedido.armado = 0;
	dwc2_arma(&pedido);
	a->controlador = "red LAN9514";
	usb_anota("LAN9514 en marcha: ID_REV %08x, MAC_CR %08x, PHY id %04x:%04x", id_rev, v, phy1, phy2);
	red_nic(&nic);
	return 1;
}
