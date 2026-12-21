/* dwc2.c - el controlador USB de la Raspberry Pi 3 (el único que tiene el
 * BCM2837): el «DesignWare USB 2.0 Hi-Speed On-The-Go» de Synopsys (DWC2,
 * «DWC OTG»), en 0x3F980000, puesto en MODO ANFITRIÓN. De él cuelga el
 * LAN9514 (el concentrador de los 4 USB y la red de la placa).
 *
 * Cómo trabaja aquí (lo más sencillo que es sólido):
 *  - DMA de búfer (no el de descriptores): cada canal lleva la dirección de
 *    su búfer y lo llena o lo vacía él solo; sin MMU ni caché de datos
 *    (etapas 0 a 2) lo que ve el DMA es lo que ve el procesador. La
 *    dirección que se le da es la del bus: la física | 0xC0000000 (la misma
 *    vista sin la caché L2 de la GPU que usa el buzón);
 *  - SONDEO, sin interrupciones del USB: el canal 0 hace las transferencias
 *    que esperan (control y a granel de salida) y otros canales se dejan
 *    armados con un pedido (recibir de la red, el teclado) que el bucle
 *    principal mira (dwc2_mira) unas mil veces por segundo;
 *  - transferencias divididas (split) para los aparatos de velocidad
 *    completa o baja que cuelgan de un concentrador de alta (un teclado en
 *    los USB de la Pi), paquete a paquete: la de empezar (SSPLIT) y la de
 *    acabar (CSPLIT), repitiendo la de acabar mientras el concentrador diga
 *    NYET (especificación USB 2.0, sección 11.17 y siguientes).
 *
 * DE DÓNDE SALE (sala limpia): el manual de Synopsys («databook») del DWC2
 * NO es público. Los registros (nombres, desplazamientos y bits) están
 * documentados en manuales públicos de chips que llevan el mismo bloque:
 * el «Cyclone V Hard Processor System Technical Reference Manual» de
 * Intel/Altera (capítulo «USB 2.0 OTG Controller», el mapa «usbgrp») y el
 * «RK3288 Technical Reference Manual» de Rockchip (capítulo «USB OTG 2.0»);
 * de ahí salen GAHBCFG, GUSBCFG, GRSTCTL, GINTSTS, las colas (GRXFSIZ,
 * GNPTXFSIZ, HPTXFSIZ), HCFG, HFNUM, HPRT y los registros de cada canal
 * (HCCHAR, HCSPLT, HCINT, HCTSIZ, HCDMA), y la forma general de usarlos
 * (reinicio del núcleo, forzar el modo anfitrión, programar un canal y
 * esperar a que se pare). Encender el USB es la etiqueta SET_POWER_STATE
 * del buzón (aparato 3, «USB HCD»), de la documentación pública de
 * Raspberry Pi. Lo que NO viene en esos manuales y es conocimiento general
 * de quien ha programado este bloque (y que también hacen Linux, USPi o
 * Circle, cuyo código NO se ha mirado ni copiado para esto): que en DMA de
 * búfer los NAK de granel/control los repite el propio controlador sin
 * pararse (y aun así aquí se aguanta que se pare con NAK, como hace QEMU),
 * y el tamaño de las colas. La configuración del PHY (GUSBCFG) se deja
 * como la deja el firmware de la GPU, que ya ha usado el USB al arrancar.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "usb.h"

#define USB_BASE   (PERIF_BASE + 0x980000)
#define GOTGCTL    (USB_BASE + 0x000)
#define GAHBCFG    (USB_BASE + 0x008)
#define GUSBCFG    (USB_BASE + 0x00C)
#define GRSTCTL    (USB_BASE + 0x010)
#define GINTSTS    (USB_BASE + 0x014)
#define GINTMSK    (USB_BASE + 0x018)
#define GRXFSIZ    (USB_BASE + 0x024)
#define GNPTXFSIZ  (USB_BASE + 0x028)
#define GSNPSID    (USB_BASE + 0x040)
#define GHWCFG2    (USB_BASE + 0x048)
#define GHWCFG3    (USB_BASE + 0x04C)
#define HPTXFSIZ   (USB_BASE + 0x100)
#define HCFG       (USB_BASE + 0x400)
#define HFNUM      (USB_BASE + 0x408)
#define HAINT      (USB_BASE + 0x414)
#define HAINTMSK   (USB_BASE + 0x418)
#define HPRT       (USB_BASE + 0x440)
#define PCGCCTL    (USB_BASE + 0xE00)
#define HCCHAR(c)  (USB_BASE + 0x500 + 0x20 * (c))
#define HCSPLT(c)  (USB_BASE + 0x504 + 0x20 * (c))
#define HCINT(c)   (USB_BASE + 0x508 + 0x20 * (c))
#define HCINTMSK(c) (USB_BASE + 0x50C + 0x20 * (c))
#define HCTSIZ(c)  (USB_BASE + 0x510 + 0x20 * (c))
#define HCDMA(c)   (USB_BASE + 0x514 + 0x20 * (c))

/* GRSTCTL */
#define CSFTRST    (1u << 0)
#define RXFFLSH    (1u << 4)
#define TXFFLSH    (1u << 5)
#define AHBIDLE    (1u << 31)
/* GUSBCFG */
#define FORCEHOST  (1u << 29)
#define FORCEDEV   (1u << 30)
/* HPRT: los bits 1, 2, 3 y 5 se borran escribiendo 1 (el 2, PRTENA, ¡apaga
 * el puerto!): al escribir HPRT se quitan siempre */
#define PRTCONNSTS (1u << 0)
#define PRTCONNDET (1u << 1)
#define PRTENA     (1u << 2)
#define PRTENCHNG  (1u << 3)
#define PRTOVRCHNG (1u << 5)
#define PRTRST     (1u << 8)
#define PRTPWR     (1u << 12)
#define HPRT_W1C   (PRTCONNDET | PRTENA | PRTENCHNG | PRTOVRCHNG)
/* HCCHAR */
#define LSPDDEV    (1u << 17)
#define ODDFRM     (1u << 29)
#define CHDIS      (1u << 30)
#define CHENA      (1u << 31)
/* HCSPLT */
#define SPLTENA    (1u << 31)
#define COMPSPLT   (1u << 16)
#define XACT_TODO  (3u << 14)
/* HCINT */
#define XFERCOMPL  (1u << 0)
#define CHHLTD     (1u << 1)
#define AHBERR     (1u << 2)
#define STALL      (1u << 3)
#define NAK        (1u << 4)
#define ACK        (1u << 5)
#define NYET       (1u << 6)
#define XACTERR    (1u << 7)
#define BBLERR     (1u << 8)
#define FRMOVRUN   (1u << 9)
#define DATATGLERR (1u << 10)
#define ERRORES    (AHBERR | XACTERR | BBLERR | FRMOVRUN | DATATGLERR)
/* el PID de HCTSIZ */
#define PID_DATA0  0
#define PID_DATA1  2
#define PID_SETUP  3

#define BUS(p)     ((u32)(usize)(p) | 0xC0000000u)

static int listo, n_canales;
static u32 version;
static const char *estado = "sin empezar";
static u32 errores;
/* para lo que espera: el búfer intermedio (alineado y con sitio para el
 * paquete entero aunque se pidan menos octetos) y el de SETUP */
static u8 __attribute__((aligned(64))) rebote[4096];
static u8 __attribute__((aligned(64))) setup[8];

const char *dwc2_estado(void) { return estado; }
u32 dwc2_version(void) { return version; }
int dwc2_canales(void) { return n_canales; }
u32 dwc2_errores(void) { return errores; }

static u64 ahora_us(void)
{
	return reloj_cuenta() * 1000000 / reloj_frecuencia();
}

static int espera_bits(usize reg, u32 bits, int puestos, u32 tope_us)
{
	u64 fin = ahora_us() + tope_us;
	for (;;) {
		u32 v = lee32(reg) & bits;
		if (puestos ? v == bits : v == 0)
			return 1;
		if (ahora_us() > fin)
			return 0;
	}
}

static u32 hprt_lee(void) { return lee32(HPRT) & ~HPRT_W1C; }

/* un canal que pudiera estar en marcha, parado */
static void canal_para(int c)
{
	u32 ch = lee32(HCCHAR(c));
	if (ch & CHENA) {
		escribe32(HCCHAR(c), ch | CHDIS | CHENA);
		espera_bits(HCINT(c), CHHLTD, 1, 20000);
	}
	escribe32(HCINT(c), 0xFFFFFFFF);
}

int dwc2_inicia(void)
{
	/* 1. encender el USB: SET_POWER_STATE (0x00028001) del aparato 3,
	 * «encendido» y «esperar» (bits 0 y 1) */
	u32 d[2] = { 3, 3 };
	if (buzon_etiqueta(0x00028001, d, 2, 2) < 2 || !(d[1] & 1)) {
		estado = "el firmware no lo enciende";
		return 0;
	}
	version = lee32(GSNPSID);
	if ((version & 0xFFFF0000u) != 0x4F540000u) {	/* «OT»: el DWC2 */
		estado = "no está (GSNPSID)";
		return 0;
	}
	u32 hw2 = lee32(GHWCFG2);
	if (((hw2 >> 3) & 3) != 2) {	/* OTG_ARCH: 2 = DMA interno */
		estado = "sin DMA interno";
		return 0;
	}
	n_canales = (int)((hw2 >> 14) & 15) + 1;

	/* 2. sin interrupciones (se sondea) y el núcleo reiniciado */
	escribe32(GAHBCFG, lee32(GAHBCFG) & ~1u);
	escribe32(GINTMSK, 0);
	if (!espera_bits(GRSTCTL, AHBIDLE, 1, 100000)) {
		estado = "el bus AHB no se para";
		return 0;
	}
	escribe32(GRSTCTL, CSFTRST);
	if (!espera_bits(GRSTCTL, CSFTRST, 0, 100000)) {
		estado = "no acaba de reiniciarse";
		return 0;
	}
	espera_bits(GRSTCTL, AHBIDLE, 1, 100000);
	espera_us(20000);
	escribe32(PCGCCTL, 0);		/* relojes sin parar */

	/* 3. modo anfitrión (forzado: la Pi 3 no tiene la pata ID) */
	u32 cfg = lee32(GUSBCFG);
	cfg &= ~FORCEDEV;
	cfg |= FORCEHOST;
	escribe32(GUSBCFG, cfg);
	espera_us(50000);
	if (!(lee32(GINTSTS) & 1)) {	/* CURMOD: 1 = anfitrión */
		estado = "no pasa a modo anfitrión";
		return 0;
	}

	/* 4. las colas (en palabras de 4 octetos), dentro de lo que tiene */
	u32 total = lee32(GHWCFG3) >> 16;
	u32 rx = 1024, np = 512, per = 512;
	if (total && rx + np + per > total) {
		rx = total / 2; np = total / 4; per = total - rx - np;
	}
	escribe32(GRXFSIZ, rx);
	escribe32(GNPTXFSIZ, rx | (np << 16));
	escribe32(HPTXFSIZ, (rx + np) | (per << 16));
	escribe32(GRSTCTL, TXFFLSH | (0x10u << 6));	/* todas las de salida */
	espera_bits(GRSTCTL, TXFFLSH, 0, 10000);
	escribe32(GRSTCTL, RXFFLSH);
	espera_bits(GRSTCTL, RXFFLSH, 0, 10000);

	/* 5. el reloj del PHY de alta (30/60 MHz) y sin limitarse a completa */
	escribe32(HCFG, lee32(HCFG) & ~7u);
	/* 6. DMA, ráfagas INCR4; los canales, parados */
	escribe32(GAHBCFG, (1u << 5) | (3u << 1));
	for (int c = 0; c < n_canales; c++) {
		escribe32(HCINTMSK(c), 0);
		canal_para(c);
	}
	escribe32(HAINTMSK, 0);
	escribe32(GINTSTS, 0xFFFFFFFF);

	/* 7. corriente al puerto raíz */
	escribe32(HPRT, hprt_lee() | PRTPWR);
	listo = 1;
	estado = "en marcha";
	return 1;
}

int dwc2_hay_conexion(void)
{
	return listo && (lee32(HPRT) & PRTCONNSTS);
}

/* el puerto raíz: esperar a que haya algo, reiniciarlo (USB 2.0, 7.1.7.5:
 * 50 ms en el raíz) y decir su velocidad */
int dwc2_puerto(void)
{
	if (!listo)
		return -1;
	if (!espera_bits(HPRT, PRTCONNSTS, 1, 2000000)) {
		estado = "nada en el puerto raíz";
		return -1;
	}
	espera_us(100000);		/* que se asiente (USB 2.0, 7.1.7.3) */
	escribe32(HPRT, hprt_lee() | PRTRST);
	espera_us(60000);
	escribe32(HPRT, hprt_lee() & ~PRTRST);
	espera_us(20000);
	u32 p = lee32(HPRT);
	escribe32(HPRT, (p & ~HPRT_W1C) | (p & (PRTCONNDET | PRTENCHNG | PRTOVRCHNG)));
	if (!espera_bits(HPRT, PRTENA, 1, 500000)) {
		estado = "el puerto raíz no se habilita";
		return -1;
	}
	return (int)((lee32(HPRT) >> 17) & 3);	/* 0 alta, 1 completa, 2 baja */
}

/* programar el canal c y ponerlo en marcha */
static void canal_programa(int c, UsbAparato *ap, int ep, int entrada, int tipo,
			   int mps, u32 bus, u32 tam, u32 paquetes, int pid, u32 split)
{
	escribe32(HCINT(c), 0xFFFFFFFF);
	escribe32(HCINTMSK(c), 0x7FF);
	escribe32(HCTSIZ(c), (tam & 0x7FFFF) | ((paquetes & 0x3FF) << 19) | ((u32)pid << 29));
	escribe32(HCDMA(c), bus);
	escribe32(HCSPLT(c), split);
	u32 ch = (u32)mps | ((u32)ep << 11) | ((u32)(entrada ? 1 : 0) << 15) |
		 ((u32)tipo << 18) | (1u << 20) | ((u32)ap->dir << 22);
	if (ap->vel == USB_BAJA)
		ch |= LSPDDEV;
	/* lo periódico, en la (micro)trama siguiente: si la de ahora es par,
	 * la impar */
	if ((tipo == EP_INTERRUPCION || tipo == EP_ISOCRONO) && !(lee32(HFNUM) & 1))
		ch |= ODDFRM;
	barrera();
	escribe32(HCCHAR(c), ch | CHENA);
}

/* esperar a que el canal se pare; 0 si no se para a tiempo */
static u32 canal_espera(int c, u64 fin_us)
{
	while (!(lee32(HCINT(c)) & CHHLTD)) {
		if (ahora_us() > fin_us) {
			canal_para(c);
			return 0;
		}
	}
	barrera();
	return lee32(HCINT(c));
}

/* paquete a paquete por un concentrador de alta que traduce: SSPLIT y
 * CSPLIT (USB 2.0, 11.17-11.21). Con un_intento, un NAK vuelve enseguida
 * (lo periódico: «no hay nada»). */
static int dividida(int c, UsbAparato *ap, int ep, int entrada, int tipo, int mps,
		    u8 *buf, u32 largo, int *pid, u64 fin_us, int un_intento)
{
	u32 hecho = 0;
	int periodica = tipo == EP_INTERRUPCION || tipo == EP_ISOCRONO;
	u32 sp = SPLTENA | XACT_TODO | ((u32)ap->tt_hub << 7) | (u32)ap->tt_puerto;
	do {
		u32 n = largo - hecho;
		if (n > (u32)mps)
			n = (u32)mps;
		u32 pedir = entrada ? (u32)mps : n;
		int fallos = 0, got = -1;
		while (got < 0) {
			if (ahora_us() > fin_us)
				return USB_TIEMPO;
			/* la de empezar */
			canal_programa(c, ap, ep, entrada, tipo, mps, BUS(buf + hecho), pedir, 1, *pid, sp);
			u32 st = canal_espera(c, ahora_us() + 20000);
			if (!st)
				return USB_TIEMPO;
			if (st & STALL)
				return USB_ATASCO;
			if (st & NAK) {
				if (un_intento)
					return USB_NAK;
				espera_us(125);
				continue;
			}
			if (!(st & ACK)) {
				errores++;
				if (++fallos > 5)
					return USB_FALLO;
				continue;
			}
			/* la de acabar, mientras diga NYET */
			int nyet = 0;
			for (;;) {
				canal_programa(c, ap, ep, entrada, tipo, mps, BUS(buf + hecho), pedir, 1,
					       *pid, sp | COMPSPLT);
				st = canal_espera(c, ahora_us() + 20000);
				if (!st)
					return USB_TIEMPO;
				if (st & (XFERCOMPL | ACK) && !(st & (NYET | NAK | ERRORES))) {
					u32 ts = lee32(HCTSIZ(c));
					*pid = (int)((ts >> 29) & 3);
					if (!(st & XFERCOMPL))	/* salida con ACK: el PID siguiente */
						*pid = *pid == PID_DATA0 ? PID_DATA1 : PID_DATA0;
					got = entrada ? (int)(pedir - (ts & 0x7FFFF)) : (int)n;
					break;
				}
				if (st & STALL)
					return USB_ATASCO;
				if (st & NYET) {
					if (++nyet > (periodica ? 8 : 200))
						break;		/* otra vez desde SSPLIT */
					continue;
				}
				if (st & NAK) {
					if (un_intento)
						return USB_NAK;
					break;
				}
				errores++;
				if (++fallos > 5)
					return USB_FALLO;
				break;
			}
		}
		hecho += (u32)got;
		if (entrada && (u32)got < (u32)mps)
			break;			/* paquete corto: se acabó */
	} while (hecho < largo);
	return (int)hecho;
}

/* una transferencia entera por el canal c, esperando; en buf (alineado),
 * que para entrada tiene sitio para los paquetes enteros */
static int transfiere(int c, UsbAparato *ap, int ep, int entrada, int tipo, int mps,
		      u8 *buf, u32 largo, int *pid, u32 tope_ms, int un_intento)
{
	if (!listo)
		return USB_NOHAY;
	u64 fin = ahora_us() + (u64)tope_ms * 1000;
	if (ap->tt_hub)
		return dividida(c, ap, ep, entrada, tipo, mps, buf, largo, pid, fin, un_intento);
	u32 paquetes = largo ? (largo + (u32)mps - 1) / (u32)mps : 1;
	u32 total = entrada ? paquetes * (u32)mps : largo;
	u32 resta = total, rpk = paquetes;
	int fallos = 0;
	for (;;) {
		u32 hecho = total - resta;
		if (!entrada)
			hecho = (paquetes - rpk) * (u32)mps;
		canal_programa(c, ap, ep, entrada, tipo, mps, BUS(buf + hecho), resta, rpk, *pid, 0);
		u32 st = canal_espera(c, fin);
		if (!st)
			return USB_TIEMPO;
		u32 ts = lee32(HCTSIZ(c));
		if (st & XFERCOMPL) {
			*pid = (int)((ts >> 29) & 3);
			return entrada ? (int)(total - (ts & 0x7FFFF)) : (int)largo;
		}
		if (st & STALL)
			return USB_ATASCO;
		if (st & (NAK | NYET)) {
			/* parado con NAK (QEMU lo hace; el de verdad lo repite
			 * solo): se sigue con lo que quede */
			*pid = (int)((ts >> 29) & 3);
			if (entrada && (total - (ts & 0x7FFFF)) > total - resta && un_intento)
				return (int)(total - (ts & 0x7FFFF));
			resta = ts & 0x7FFFF;
			rpk = (ts >> 19) & 0x3FF;
			if (!entrada && rpk == 0)
				return (int)largo;
			if (un_intento && (st & NAK))
				return USB_NAK;
			if (ahora_us() > fin)
				return USB_TIEMPO;
			espera_us(50);
			continue;
		}
		errores++;
		if (++fallos > 3)
			return USB_FALLO;
		espera_us(100);
	}
}

int dwc2_control(UsbAparato *ap, u8 tipo, u8 peticion, u16 valor, u16 indice,
		 u16 largo, void *datos)
{
	if (largo > sizeof rebote - 512)
		return USB_FALLO;
	setup[0] = tipo;
	setup[1] = peticion;
	setup[2] = (u8)valor;
	setup[3] = (u8)(valor >> 8);
	setup[4] = (u8)indice;
	setup[5] = (u8)(indice >> 8);
	setup[6] = (u8)largo;
	setup[7] = (u8)(largo >> 8);
	int mps = ap->mps0 ? ap->mps0 : 8;
	int pid = PID_SETUP;
	int r = transfiere(0, ap, 0, 0, EP_CONTROL, mps, setup, 8, &pid, 500, 0);
	if (r < 0)
		return r;
	int entrada = (tipo & 0x80) != 0;
	int hecho = 0;
	if (largo) {
		pid = PID_DATA1;
		if (!entrada)
			memcpy(rebote, datos, largo);
		r = transfiere(0, ap, 0, entrada, EP_CONTROL, mps, rebote, largo, &pid, 2000, 0);
		if (r < 0)
			return r;
		hecho = r > largo ? largo : r;
		if (entrada)
			memcpy(datos, rebote, (usize)hecho);
	}
	/* el estado: al revés que los datos (o de entrada si no hubo), DATA1,
	 * de largo cero */
	pid = PID_DATA1;
	r = transfiere(0, ap, 0, !(largo && entrada), EP_CONTROL, mps, rebote, 0, &pid, 1000, 0);
	if (r < 0)
		return r;
	return hecho;
}

int dwc2_granel(UsbExtremo *ex, void *datos, u32 largo, u32 tope_ms)
{
	if (largo > sizeof rebote - 512)
		return USB_FALLO;
	if (!ex->entrada)
		memcpy(rebote, datos, largo);
	int pid = ex->pid;
	int r = transfiere(0, ex->ap, ex->num, ex->entrada, ex->tipo, ex->mps, rebote, largo,
			   &pid, tope_ms, 0);
	if (r >= 0) {
		ex->pid = (u8)pid;
		if (ex->entrada)
			memcpy(datos, rebote, (usize)(r > (int)largo ? (int)largo : r));
	}
	return r;
}

/* un intento en un extremo de interrupción (el teclado detrás del
 * concentrador, con divididas): octetos, o USB_NAK si no hay nada */
int dwc2_interrupcion(UsbExtremo *ex, void *datos, u32 largo)
{
	if (largo > ex->mps)
		largo = ex->mps;
	int pid = ex->pid;
	int r = transfiere(0, ex->ap, ex->num, 1, EP_INTERRUPCION, ex->mps, rebote, largo,
			   &pid, 20, 1);
	if (r >= 0) {
		ex->pid = (u8)pid;
		memcpy(datos, rebote, (usize)(r > (int)largo ? (int)largo : r));
	}
	return r;
}

/* ---- los pedidos que se quedan armados en su canal ---- */

void dwc2_arma(UsbPedido *p)
{
	UsbExtremo *ex = p->ex;
	if (!listo || p->canal >= n_canales)
		return;
	u32 pk = p->tam / ex->mps;
	if (!pk)
		pk = 1;
	p->pedido = pk * ex->mps;
	canal_programa(p->canal, ex->ap, ex->num, ex->entrada, ex->tipo, ex->mps,
		       BUS(p->buf), p->pedido, pk, ex->pid, 0);
	p->armado = 1;
}

int dwc2_mira(UsbPedido *p)
{
	if (!listo || p->canal >= n_canales)
		return USB_NOHAY;
	if (p->ex->ap->tt_hub) {
		/* detrás de un concentrador que traduce: un intento cada vez */
		int r = dwc2_interrupcion(p->ex, p->buf, p->tam);
		return r == USB_NAK ? -1 : r;
	}
	if (!p->armado) {
		dwc2_arma(p);
		return -1;
	}
	u32 st = lee32(HCINT(p->canal));
	if (!(st & CHHLTD))
		return -1;
	barrera();
	p->armado = 0;
	u32 ts = lee32(HCTSIZ(p->canal));
	u32 llegado = p->pedido - (ts & 0x7FFFF);
	if (st & XFERCOMPL) {
		p->ex->pid = (u8)((ts >> 29) & 3);
		return (int)llegado;
	}
	if (st & STALL)
		return USB_ATASCO;
	if (st & (NAK | NYET)) {
		p->ex->pid = (u8)((ts >> 29) & 3);
		p->vueltas_nak++;
		if (llegado)		/* llegó algo y luego NAK: es lo que hay */
			return (int)llegado;
		return USB_NAK;
	}
	errores++;
	p->fallos++;
	return USB_FALLO;
}
