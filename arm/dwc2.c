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
 * y el tamaño de las colas.
 *
 * 0.0.4 (la 0.0.3 no enumeró NADA en la Pi 3B de verdad; en QEMU sí): la
 * puesta en marcha ya no supone nada de cómo deja el chip el firmware (que
 * al arrancar de la tarjeta NO toca el USB):
 *  - el PHY se elige a mano según lo que el propio núcleo dice que tiene
 *    (GHWCFG2.HSPhyType, GHWCFG4.UTMI width): UTMI+ de 8 bits, GUSBCFG.
 *    PHYIf, ULPI_UTMI_Sel, PHYSel y USBTrdTim (todo ello en los manuales
 *    de Intel y de Rockchip), ANTES del reinicio del núcleo;
 *  - GAHBCFG: en el BCM2835/6/7 el campo HBstLen (bits 4:1) NO es el de
 *    Synopsys: Broadcom lo cambió (bit 4: «esperar a que acaben las
 *    escrituras AXI» antes de dar por parado el canal; bits 3:1, la ráfaga
 *    AXI máxima). ESTO NO VIENE en los manuales de Intel ni de Rockchip:
 *    se sabe SOLO por lo que hacen públicamente Linux (su parámetro de
 *    plataforma para el bcm2835 es el valor 0x10) y Circle/USPi; se usa el
 *    DATO (un valor de registro), no su código, que no se ha copiado. La
 *    0.0.3 escribía ahí 3 (INCR4 de Synopsys = ráfaga 3 y SIN esperar a
 *    las escrituras), que es el principal sospechoso;
 *  - como no se puede depurar en la placa, se prueban VARIANTES de esa
 *    puesta en marcha (dwc2_variantes) hasta que el aparato del puerto
 *    raíz conteste, y todo se apunta en el diario del USB (usb_anota),
 *    que sale en la pantalla, por la serie y con la orden «usb»;
 *  - PING (HCTSIZ.DoPng) al repetir una salida de alta velocidad que el
 *    aparato ha frenado con NAK o NYET (USB 2.0, 8.5.1).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "usb.h"
#include "actualiza.h"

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
#define GHWCFG1    (USB_BASE + 0x044)
#define GHWCFG2    (USB_BASE + 0x048)
#define GHWCFG3    (USB_BASE + 0x04C)
#define GHWCFG4    (USB_BASE + 0x050)
#define HPTXFSIZ   (USB_BASE + 0x100)
#define HCFG       (USB_BASE + 0x400)
#define HFIR       (USB_BASE + 0x404)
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
#define PHYIF16    (1u << 3)	/* 1: UTMI+ de 16 bits; 0: de 8 */
#define ULPI_SEL   (1u << 4)	/* 1: ULPI; 0: UTMI+ */
#define PHYSEL_FS  (1u << 6)	/* 1: el transceptor de velocidad completa */
#define SRPCAP     (1u << 8)
#define HNPCAP     (1u << 9)
#define TRDTIM(n)  ((u32)(n) << 10)
#define ULPI_FSLS  (1u << 17)
#define ULPI_CLKSUSM (1u << 19)
#define ULPI_EXTVBUSDRV (1u << 20)
#define TERMSELDLPULSE (1u << 22)
#define FORCEHOST  (1u << 29)
#define FORCEDEV   (1u << 30)
/* GAHBCFG */
#define AHB_DMA    (1u << 5)
/* HCTSIZ */
#define DOPNG      (1u << 31)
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
/* cómo quedó el canal en el último fallo (para el diario) */
static u32 f_hcint, f_hcchar, f_hctsiz;
static u32 fallos_control, atascos_control;

/* Las variantes de la puesta en marcha (ver la cabecera): se prueban en
 * orden hasta que el aparato del puerto raíz conteste. La A es la que se
 * cree buena para el BCM2837; la C es lo que hacía la 0.0.3 con el PHY
 * elegido a mano; la D, DMA sin ráfagas. */
static const struct {
	const char *letra;
	int phy;		/* 1: elegir el PHY a mano; 0: como esté */
	u32 ahb;		/* GAHBCFG (sin el bit de interrupciones) */
} variantes[] = {
	{ "A", 1, AHB_DMA | (1u << 4) },
	{ "B", 0, AHB_DMA | (1u << 4) },
	{ "C", 1, AHB_DMA | (3u << 1) },
	{ "D", 1, AHB_DMA },
};
static int variante = -1;

int dwc2_variantes(void) { return (int)(sizeof variantes / sizeof variantes[0]); }
int dwc2_variante_phy(int v) { return variantes[v].phy; }
const char *dwc2_variante(void) { return variante < 0 ? "-" : variantes[variante].letra; }
const char *dwc2_estado(void) { return estado; }
u32 dwc2_version(void) { return version; }
int dwc2_canales(void) { return n_canales; }
u32 dwc2_errores(void) { return errores; }
u32 dwc2_fallos_control(void) { return fallos_control; }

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

/* K-5 (0.0.7): parar el DWC2 DE VERDAD antes del salto en caliente. Lo que ya
 * se ha copiado a 0x80000 no se vuelve a comprobar: ahí lo único que protege
 * es que el DMA del USB esté muerto. Así que: se paran los canales, se quita
 * el DMA (y se lee de vuelta que está quitado), se espera con plazo a que el
 * bus AHB esté parado, se reinicia el núcleo (CSftRst) esperando con plazo a
 * que el bit baje y a que AHBIdle suba, y se vuelve a leer que el DMA sigue
 * quitado. Devuelve 0 si todo eso se ha cumplido; si no, el motivo, y
 * entonces NO SE SALTA (quien llama reinicia la placa: tarjeta). */
const char *dwc2_para_del_todo(void)
{
	listo = 0;
	if (!version)
		return 0;		/* el núcleo no contestó nunca: no hay DMA que parar */
	escribe32(GINTMSK, 0);
	escribe32(HAINTMSK, 0);
	for (int c = 0; c < n_canales; c++) {
		escribe32(HCINTMSK(c), 0);
		canal_para(c);		/* con su plazo (20 ms); lo que quede lo corta el reinicio */
	}
#ifdef DWC2_DE_QEMU
	/* SOLO en los núcleos de QEMU (make CLAVES=pruebas). El DWC2 de QEMU
	 * (hw/usb/hcd-dwc2.c, 10.2) no tiene el reinicio del núcleo («Core soft
	 * reset not implemented») y parar un canal (CHDIS) no le quita el
	 * reintento que guarda tras un NAK a granel (needs_service): lo sigue
	 * reintentando con la dirección de antes y, cuando el núcleo nuevo
	 * reinicia el puerto y el aparato vuelve a la dirección 0, QEMU se cae
	 * (usb_ep_get: dev != NULL). En la placa, CSftRst lo borra todo. Aquí se
	 * le da a ese reintento algo que ACABE: el canal, como una salida de 60
	 * octetos a cero (una trama que nadie quiere; de 0 octetos no, que la
	 * red de QEMU se queda sorda); QEMU lo da por hecho y lo olvida (hace
	 * 4000 reintentos por segundo). */
	{
		MARCA_NO_PLACA(marca_dwc2_de_qemu, "apaño para el DWC2 de QEMU");	/* A-2 */
		static u8 nada[64] __attribute__((aligned(64)));
		for (int c = 0; c < n_canales; c++) {
			escribe32(HCDMA(c), (u32)(usize)nada);
			escribe32(HCTSIZ(c), (1u << 19) | 60);
			escribe32(HCCHAR(c), lee32(HCCHAR(c)) & ~(CHENA | CHDIS | (1u << 15)));
		}
		espera_us(20000);
	}
#endif
	escribe32(GAHBCFG, lee32(GAHBCFG) & ~(AHB_DMA | 1u));
	barrera();
	if (lee32(GAHBCFG) & AHB_DMA)
		return "el DMA no se quita (GAHBCFG)";
	if (!espera_bits(GRSTCTL, AHBIDLE, 1, 100000))
		return "el bus AHB no se para (AHBIdle)";
	escribe32(GRSTCTL, CSFTRST);
	if (!espera_bits(GRSTCTL, CSFTRST, 0, 200000))
		return "el reinicio del núcleo no acaba (CSftRst)";
	if (!espera_bits(GRSTCTL, AHBIDLE, 1, 100000))
		return "el bus AHB no se para tras el reinicio (AHBIdle)";
	if (lee32(GAHBCFG) & AHB_DMA)
		return "el DMA vuelve a estar puesto tras el reinicio (GAHBCFG)";
	for (int c = 0; c < n_canales; c++)
		if (lee32(HCCHAR(c)) & CHENA)
			return "queda un canal en marcha tras el reinicio";
	return 0;
}

/* los registros de ahora mismo, para la orden «usb» */
void dwc2_registros(u32 *r)
{
	r[0] = lee32(GSNPSID);
	r[1] = lee32(GUSBCFG);
	r[2] = lee32(GAHBCFG);
	r[3] = lee32(GINTSTS);
	r[4] = lee32(HCFG);
	r[5] = lee32(HFNUM);
	r[6] = lee32(HPRT);
	r[7] = lee32(GOTGCTL);
}

/* La puesta en marcha, con la variante v. Cada paso se apunta en el diario
 * (con los valores de los registros: es lo que se ve en la pantalla). */
int dwc2_inicia(int v)
{
	static int encendido;
	u64 t0;
	listo = 0;
	if (v < 0 || v >= dwc2_variantes())
		v = 0;
	variante = v;

	/* 1. encender el USB: SET_POWER_STATE (0x00028001) del aparato 3,
	 * «encendido» y «esperar» (bits 0 y 1). Una sola vez. En la Pi 3B de
	 * verdad la 0.0.4 se quedó AQUÍ («-1 palabras: no contesta»): la
	 * espera del buzón era corta para esta petición (buzon.c). Ahora la
	 * espera es de 3 s y, pase lo que pase con el buzón, NO SE ABANDONA:
	 * manda lo que diga el propio núcleo (GSNPSID). */
	if (!encendido) {
		u32 d[2] = { 3, 3 }, cod, ms;
		int r = buzon_etiqueta(0x00028001, d, 2, 2);
		const char *que = buzon_ultimo(&cod, &ms);
		int bien = r >= 2 && (d[1] & 1) && !(d[1] & 2);
		usb_anota("1 buzón (encender y esperar): %d palabras, estado 0x%x, %u ms: %s%s", r, d[1], ms,
			  r < 0 ? que : (d[1] & 2) ? "dice que NO EXISTE" : (d[1] & 1) ? "encendido" : "NO SE ENCIENDE",
			  r < 0 && cod ? " (código abajo)" : "");
		if (r < 0 && cod)
			usb_anota("1 el código de esa respuesta: %08x", cod);
		if (!bien) {
			/* otra vez sin «esperar» (la espera la ponemos aquí) */
			d[0] = 3; d[1] = 1;
			r = buzon_etiqueta(0x00028001, d, 2, 2);
			que = buzon_ultimo(&cod, &ms);
			usb_anota("1b buzón (encender, sin esperar): %d palabras, estado 0x%x, %u ms: %s (%08x)",
				  r, d[1], ms, que, cod);
			espera_us(500000);
		}
		/* lo que el firmware dice ahora: GET_POWER_STATE (0x00020001) y
		 * lo que pide esperar tras encender, GET_TIMING (0x00020002) */
		u32 e[2] = { 3, 0 }, t[2] = { 3, 0 };
		int re = buzon_etiqueta(0x00020001, e, 1, 2);
		int rt = buzon_etiqueta(0x00020002, t, 1, 2);
		usb_anota("1c según el firmware: estado 0x%x (%d palabras)%s; espera pedida %u us (%d)", e[1], re,
			  re < 2 ? " no lo dice" : (e[1] & 2) ? " NO EXISTE" : (e[1] & 1) ? " encendido" : " APAGADO",
			  t[1], rt);
		if (rt >= 2 && t[1] && t[1] <= 2000000)
			espera_us(t[1]);
		espera_us(20000);
		encendido = 1;
		if (!bien)
			usb_anota("1d el buzón no lo confirma: se sigue y se mira si el núcleo contesta (GSNPSID)");
	}
	version = lee32(GSNPSID);
	u32 hw2 = lee32(GHWCFG2), hw3 = lee32(GHWCFG3), hw4 = lee32(GHWCFG4);
	if (v == 0) {
		usb_anota("2 núcleo: GSNPSID %08x HW1 %08x HW2 %08x HW3 %08x HW4 %08x",
			  version, lee32(GHWCFG1), hw2, hw3, hw4);
		usb_anota("3 antes: GUSBCFG %08x GAHBCFG %08x GOTGCTL %08x HPRT %08x",
			  lee32(GUSBCFG), lee32(GAHBCFG), lee32(GOTGCTL), lee32(HPRT));
	}
	if ((version & 0xFFFF0000u) != 0x4F540000u) {	/* «OT»: el DWC2 */
		if (v == 0)
			usb_anota("el núcleo NO CONTESTA (GSNPSID no empieza por 4f54): apagado o no está");
		version = 0;
		estado = "el núcleo no contesta (GSNPSID)";
		return 0;
	}
	if (((hw2 >> 3) & 3) != 2) {	/* OTG_ARCH: 2 = DMA interno */
		estado = "sin DMA interno";
		return 0;
	}
	n_canales = (int)((hw2 >> 14) & 15) + 1;

	/* 2. sin interrupciones (se sondea); el PHY, elegido; y el núcleo
	 * reiniciado (el cambio de PHY solo vale tras un reinicio) */
	escribe32(GAHBCFG, lee32(GAHBCFG) & ~1u);
	escribe32(GINTMSK, 0);
	u32 cfg = lee32(GUSBCFG);
	int hs = (int)((hw2 >> 6) & 3);		/* 1 UTMI+, 2 ULPI, 3 los dos */
	int ancho = (int)((hw4 >> 14) & 3);	/* 0: 8 bits; 1: 16; 2: a elegir */
	const char *phy = "como estaba";
	if (variantes[v].phy && (hs == 1 || hs == 3)) {
		cfg &= ~(ULPI_SEL | PHYSEL_FS | ULPI_FSLS | ULPI_CLKSUSM | ULPI_EXTVBUSDRV |
			 TERMSELDLPULSE | TRDTIM(15));
		if (ancho == 1) {
			cfg |= PHYIF16 | TRDTIM(5);
			phy = "UTMI+ 16 bits";
		} else {
			cfg &= ~PHYIF16;
			cfg |= TRDTIM(9);
			phy = "UTMI+ 8 bits";
		}
	}
	cfg &= ~(SRPCAP | HNPCAP | FORCEDEV);
	escribe32(GUSBCFG, cfg);
	if (!espera_bits(GRSTCTL, AHBIDLE, 1, 100000)) {
		usb_anota("4 intento %s: el bus AHB no se para (GRSTCTL %08x)", variantes[v].letra, lee32(GRSTCTL));
		estado = "el bus AHB no se para";
		return 0;
	}
	t0 = ahora_us();
	escribe32(GRSTCTL, CSFTRST);
	if (!espera_bits(GRSTCTL, CSFTRST, 0, 200000)) {
		usb_anota("4 intento %s: el reinicio NO ACABA (GRSTCTL %08x)", variantes[v].letra, lee32(GRSTCTL));
		estado = "no acaba de reiniciarse";
		return 0;
	}
	u32 t_rst = (u32)(ahora_us() - t0);
	int parado = espera_bits(GRSTCTL, AHBIDLE, 1, 100000);
	espera_us(100000);		/* que el PHY y sus relojes se asienten */
	escribe32(PCGCCTL, 0);		/* relojes sin parar */
	if (v == 0)
		usb_anota("4 intento %s (PHY %s, GAHBCFG %02x): reinicio en %u us%s", variantes[v].letra, phy,
			  variantes[v].ahb, t_rst, parado ? "" : "; AHB SIN PARAR");

	/* 3. modo anfitrión (forzado: la Pi 3 no tiene la pata ID). El
	 * reinicio no debe tocar lo del PHY, pero se vuelve a poner. */
	cfg = (lee32(GUSBCFG) & (FORCEHOST | FORCEDEV)) | (cfg & ~(FORCEHOST | FORCEDEV));
	cfg &= ~FORCEDEV;
	cfg |= FORCEHOST;
	escribe32(GUSBCFG, cfg);
	t0 = ahora_us();
	int anfitrion = espera_bits(GINTSTS, 1, 1, 500000);	/* CURMOD: 1 = anfitrión */
	u32 t_modo = (u32)((ahora_us() - t0) / 1000);
	if (t_modo < 100)
		espera_us((100 - t_modo) * 1000);	/* el cambio forzado tarda (25 ms o más) */
	if (v == 0 || !anfitrion)
		usb_anota("5 modo anfitrión: %s en %u ms (GINTSTS %08x GUSBCFG %08x)", anfitrion ? "sí" : "NO",
			  t_modo, lee32(GINTSTS), lee32(GUSBCFG));
	if (!anfitrion) {
		estado = "no pasa a modo anfitrión";
		return 0;
	}

	/* 4. las colas (en palabras de 4 octetos), dentro de lo que tiene */
	u32 total = hw3 >> 16;
	u32 rx = 1024, np = 512, per = 512;
	if (total && rx + np + per > total) {
		rx = total / 2; np = total / 4; per = total - rx - np;
	}
	escribe32(GRXFSIZ, rx);
	escribe32(GNPTXFSIZ, rx | (np << 16));
	escribe32(HPTXFSIZ, (rx + np) | (per << 16));
	escribe32(GRSTCTL, TXFFLSH | (0x10u << 6));	/* todas las de salida */
	int v1 = espera_bits(GRSTCTL, TXFFLSH, 0, 10000);
	escribe32(GRSTCTL, RXFFLSH);
	int v2 = espera_bits(GRSTCTL, RXFFLSH, 0, 10000);

	/* 5. el reloj del PHY de alta (30/60 MHz) y sin limitarse a completa */
	escribe32(HCFG, lee32(HCFG) & ~7u);
	/* 6. DMA (ver la cabecera: el campo de ráfagas en el BCM283x); los
	 * canales, parados */
	escribe32(GAHBCFG, variantes[v].ahb);
	for (int c = 0; c < n_canales; c++) {
		escribe32(HCINTMSK(c), 0);
		canal_para(c);
	}
	escribe32(HAINTMSK, 0);
	escribe32(GINTSTS, 0xFFFFFFFF);
	if (v == 0 || !v1 || !v2)
		usb_anota("6 colas %u+%u+%u de %u%s; HCFG %08x HFIR %08x GAHBCFG %08x", rx, np, per, total,
			  v1 && v2 ? "" : " (NO SE VACÍAN)", lee32(HCFG), lee32(HFIR), lee32(GAHBCFG));

	/* 7. corriente al puerto raíz */
	u32 antes = lee32(HPRT);
	escribe32(HPRT, hprt_lee() | PRTPWR);
	espera_us(1000);
	if (v == 0)
		usb_anota("7 puerto raíz: HPRT %08x; con corriente, %08x", antes, lee32(HPRT));
	else
		usb_anota("4 intento %s (PHY %s, GAHBCFG %02x): reinicio %u us, anfitrión %u ms, GUSBCFG %08x HPRT %08x",
			  variantes[v].letra, phy, variantes[v].ahb, t_rst, t_modo, lee32(GUSBCFG), lee32(HPRT));
	listo = 1;
	estado = "en marcha";
	return 1;
}

int dwc2_hay_conexion(void)
{
	return listo && (lee32(HPRT) & PRTCONNSTS);
}

/* el puerto raíz: esperar a que haya algo, reiniciarlo (USB 2.0, 7.1.7.5:
 * 50 ms como poco en el raíz) y decir su velocidad */
int dwc2_puerto(void)
{
	if (!listo)
		return -1;
	u64 t0 = ahora_us();
	int hay = espera_bits(HPRT, PRTCONNSTS, 1, 2000000);
	u32 t = (u32)((ahora_us() - t0) / 1000);
	if (!hay) {
		usb_anota("8 conexión: NADA en 2 s (HPRT %08x GINTSTS %08x)", lee32(HPRT), lee32(GINTSTS));
		estado = "nada en el puerto raíz";
		return -1;
	}
	u32 p0 = lee32(HPRT);
	espera_us(100000);		/* que se asiente (USB 2.0, 7.1.7.3) */
	escribe32(HPRT, hprt_lee() | PRTRST);
	espera_us(60000);
	u32 p1 = lee32(HPRT);
	escribe32(HPRT, hprt_lee() & ~PRTRST);
	t0 = ahora_us();
	int ena = espera_bits(HPRT, PRTENA, 1, 500000);
	u32 te = (u32)((ahora_us() - t0) / 1000);
	u32 p = lee32(HPRT);
	/* los avisos de cambio, borrados (no PRTENA: escribirle 1 apaga el puerto) */
	escribe32(HPRT, (p & ~HPRT_W1C) | (p & (PRTCONNDET | PRTENCHNG | PRTOVRCHNG)));
	int vel = (int)((p >> 17) & 3);		/* 0 alta, 1 completa, 2 baja */
	usb_anota("8 conexión en %u ms (HPRT %08x); en reinicio %08x; a los %u ms %08x: %s%s%s", t, p0, p1, te, p,
		  !ena ? "NO SE HABILITA" : "habilitado, velocidad ",
		  !ena ? ((p & PRTCONNSTS) ? "" : " (y ya no hay conexión)") : vel == 0 ? "alta" : vel == 1 ? "completa" : "baja",
		  (p & (1u << 4)) ? "; ¡SOBRECORRIENTE!" : "");
	if (!ena) {
		estado = "el puerto raíz no se habilita";
		return -1;
	}
	espera_us(30000);		/* recuperarse del reinicio (USB 2.0, 7.1.7.5: 10 ms) */
	estado = "en marcha";
	return vel;
}

/* programar el canal c y ponerlo en marcha (con_ping: esta vez, con PING
 * delante; solo salidas de alta velocidad) */
static int con_ping;
static void canal_programa(int c, UsbAparato *ap, int ep, int entrada, int tipo,
			   int mps, u32 bus, u32 tam, u32 paquetes, int pid, u32 split)
{
	escribe32(HCINT(c), 0xFFFFFFFF);
	escribe32(HCINTMSK(c), 0x7FF);
	escribe32(HCTSIZ(c), (tam & 0x7FFFF) | ((paquetes & 0x3FF) << 19) | ((u32)pid << 29) |
		  (con_ping ? DOPNG : 0));
	con_ping = 0;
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
			f_hcint = lee32(HCINT(c));
			f_hcchar = lee32(HCCHAR(c));
			f_hctsiz = lee32(HCTSIZ(c));
			canal_para(c);
			return 0;
		}
	}
	barrera();
	f_hcint = lee32(HCINT(c));
	f_hcchar = lee32(HCCHAR(c));
	f_hctsiz = lee32(HCTSIZ(c));
	return f_hcint;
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
			if (!entrada) {
				/* de salida cuentan los paquetes aceptados (el
				 * tamaño puede ir por delante: el DMA ya había
				 * leído el paquete que el aparato no quiso) */
				if (rpk == 0 || rpk > paquetes)
					return (int)largo;
				resta = largo - (paquetes - rpk) * (u32)mps;
				if (ap->vel == USB_ALTA && *pid != PID_SETUP)
					con_ping = 1;	/* USB 2.0, 8.5.1 */
			}
			if (un_intento && (st & NAK)) {
				con_ping = 0;
				return USB_NAK;
			}
			if (ahora_us() > fin) {
				con_ping = 0;
				return USB_TIEMPO;
			}
			espera_us(50);
			continue;
		}
		errores++;
		if (++fallos > 3)
			return USB_FALLO;
		espera_us(100);
	}
}

/* un fallo de una transferencia de control, al diario: qué se pedía, en
 * qué fase y cómo quedó el canal. Los 8 primeros (luego solo se cuentan);
 * un STALL no es un fallo de la línea (el aparato dice que no). */
static int falla(UsbAparato *ap, const char *fase, int r)
{
	if (r == USB_ATASCO) {
		atascos_control++;
		return r;
	}
	if (++fallos_control <= 8)
		usb_anota("! ap %d [%02x %02x %02x%02x %02x%02x %u] %s: %s HCINT %03x HCCHAR %08x HCTSIZ %08x HPRT %08x",
			  ap->dir, setup[0], setup[1], setup[3], setup[2], setup[5], setup[4],
			  (u32)setup[6] | ((u32)setup[7] << 8), fase,
			  r == USB_TIEMPO ? "TIEMPO" : r == USB_FALLO ? "FALLO" : r == USB_NOHAY ? "NO HAY" : "?",
			  f_hcint, f_hcchar, f_hctsiz, lee32(HPRT));
	return r;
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
	f_hcint = f_hcchar = f_hctsiz = 0;
	int r = transfiere(0, ap, 0, 0, EP_CONTROL, mps, setup, 8, &pid, 500, 0);
	if (r < 0)
		return falla(ap, "SETUP", r);
	int entrada = (tipo & 0x80) != 0;
	int hecho = 0;
	if (largo) {
		pid = PID_DATA1;
		if (!entrada)
			memcpy(rebote, datos, largo);
		r = transfiere(0, ap, 0, entrada, EP_CONTROL, mps, rebote, largo, &pid, 2000, 0);
		if (r < 0)
			return falla(ap, entrada ? "DATOS-ENT" : "DATOS-SAL", r);
		hecho = r > largo ? largo : r;
		if (entrada)
			memcpy(datos, rebote, (usize)hecho);
	}
	/* el estado: al revés que los datos (o de entrada si no hubo), DATA1,
	 * de largo cero */
	pid = PID_DATA1;
	r = transfiere(0, ap, 0, !(largo && entrada), EP_CONTROL, mps, rebote, 0, &pid, 1000, 0);
	if (r < 0)
		return falla(ap, "ESTADO", r);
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
