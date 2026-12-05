/* ali5451.c - (TRAVELMATE) el sonido ALi M5451 en SONIDO.BIN: el «Audio
 * Accelerator» de los puentes sur ALi M1533/M1535 (10B9:5451), de la
 * familia del Trident 4DWave. Es el del Acer TravelMate 632XV.
 *
 * No es una AC'97 de Intel: es un motor de 32 «voces» que leen cada una de
 * la memoria por su cuenta (DMA), las mezcla él y lo manda al códec AC'97 a
 * 48 kHz. Aquí se usa una sola voz, la 0, en bucle sobre el anillo de 64 K
 * del servicio (16 bits con signo, estéreo, 48 kHz: el paso es 1000h, sin
 * cambio de frecuencia), y el códec se habla por el registro 40h del
 * propio M5451.
 *
 * Escrito desde cero: lo que se sabe del aparato (los registros, sus bits y
 * el orden del reinicio) es lo documentado por ALi/Trident y lo que hace el
 * controlador libre de Linux (snd-ali5451, GPL-2.0), estudiado, no copiado.
 *   Registros (puertos, el registro base 0 de PCI):
 *     40h  el códec: escribir (y, en la revisión 02h, también leer)
 *     44h  el códec: leer (revisiones de antes)
 *     48h  SCTRL (bit 24: códec primario listo; 25: hay un secundario)
 *     80h  START: pone en marcha las voces (un bit cada una)
 *     84h  STOP: las para
 *     98h  AINT: avisos de cada voz (se borran escribiendo 1)
 *     A0h  GC_CIR: el octeto bajo elige la voz a la que van E0h-F8h
 *     A4h  AINTEN: avisos de cada voz (a 0: aquí no se usan)
 *     A8h  el volumen de la música (a 0)
 *     B0h  MISCINT: lo que ha pasado (8000h fin, 800h/400h la mezcla se
 *          ha pasado o se ha quedado corta)
 *     C8h  STIMER: un reloj que corre solo (para espaciar los accesos al códec)
 *     D4h  GLOBAL_CONTROL
 *     E0h  la voz: CSO (por qué muestra va, arriba) | ALPHA | FMS
 *     E4h  LBA: dónde empieza (dirección física)
 *     E8h  ESO (la última muestra, arriba) | DELTA (el paso)
 *     F0h  GVSEL | PAN | VOL | CTRL (16 bits, estéreo, con signo, bucle) | EC
 *     F4h, F8h  los efectos (30000000h: quietos)
 *   El reinicio: el del códec por el puente sur (su registro PCI 7Ch, bit
 *   27) y el del M5451 (su 44h, bits 18-19); en la revisión 02h, además, el
 *   59h del M1533 (bit 7) y el B8h del M7101 (bit 5); el 44h queda en
 *   ...0800AAh.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sonido.h"

#define ALI_CODEC_ESCRIBE 0x40
#define ALI_CODEC_LEE 0x44
#define ALI_SCTRL 0x48
#define ALI_MPUR2 0x22
#define ALI_START 0x80
#define ALI_STOP 0x84
#define ALI_AINT 0x98
#define ALI_CIR 0xA0
#define ALI_AINTEN 0xA4
#define ALI_VOLUMEN 0xA8
#define ALI_MISCINT 0xB0
#define ALI_STIMER 0xC8
#define ALI_GLOBAL 0xD4
#define ALI_CSO 0xE0
#define ALI_LBA 0xE4
#define ALI_ESO 0xE8
#define ALI_CTRL 0xF0
#define ALI_EBUF1 0xF4
#define ALI_EBUF2 0xF8

#define OCUPADO 0x8000			/* en 40h/44h: la orden al códec no ha acabado */
#define VOZ 0				/* la voz que se usa */
#define MUESTRAS (ANILLO / 4)		/* estéreo de 16 bits: 4 octetos cada una */

static u32 pci;
static u16 io;
static u32 rev;
static u32 fallos_codec;		/* las veces que el códec no ha contestado a tiempo */
static u32 fallos_seguidos;		/* las seguidas (sin ninguna buena en medio) */
static int codec_mudo;			/* ya se le da por mudo: no se le espera más */
#define MUDO_A_LAS 6			/* tras tantas seguidas (cada una, 250 ms de espera) */

/* ---- el códec, por el M5451 ---- */
/* espera (hasta unos 250 ms) a que el puerto deje de estar ocupado. Si no
 * acaba, se le quita la marca (como manda el aparato) y se apunta; a las
 * MUDO_A_LAS seguidas (sin una lectura entera buena en medio), el códec se
 * da por mudo y ya no se le espera (un códec que no contesta tendría el
 * servicio un minuto dando vueltas al arrancar) */
static int codec_libre(u16 puerto)
{
	u32 i;

	if (codec_mudo)
		return 0;
	for (i = 0; i < 25000 && (inl(io + puerto) & OCUPADO); i++)
		espera_us(10);
	if (inl(io + puerto) & OCUPADO) {
		outl(io + puerto, inl(io + puerto) & ~(u32)OCUPADO);
		fallos_codec++;
		if (++fallos_seguidos >= MUDO_A_LAS)
			codec_mudo = 1;
		return 0;
	}
	return 1;
}

/* espera a que el reloj del M5451 avance (entre una orden y otra al códec
 * tiene que pasar al menos un tic suyo); 0 si no anda */
static int tic_reloj(void)
{
	u32 i, t0 = inl(io + ALI_STIMER);

	for (i = 0; i < 25000 && inl(io + ALI_STIMER) == t0; i++)
		espera_us(10);
	return i < 25000;
}

static void escribe_codec(u32 r, u16 v)
{
	if (!codec_libre(ALI_CODEC_ESCRIBE))
		return;
	tic_reloj();
	outl(io + ALI_CODEC_ESCRIBE, (u32)v << 16 | (r & 0x7F) | OCUPADO | (rev == 2 ? 0x100 : 0));
}

/* (el orden de las esperas, el del aparato: libre y un tic antes de la
 * orden; un tic y libre después, y entonces el dato) */
static u16 lee_codec(u32 r)
{
	u16 p = rev == 2 ? ALI_CODEC_ESCRIBE : ALI_CODEC_LEE;

	if (!codec_libre(p))
		return 0xFFFF;
	tic_reloj();
	outl(io + p, (r & 0x7F) | OCUPADO);
	tic_reloj();
	if (!codec_libre(p))
		return 0xFFFF;
	fallos_seguidos = 0;		/* (ha contestado: una orden entera, bien) */
	return inl(io + p) >> 16;
}

/* ---- el PCI de los compañeros (el puente sur y el de la energía) ---- */
static u32 busca_aparato(u32 id)
{
	u32 a;

	for (a = 0; a < 32 << 11; a += 1 << 11)
		if (pci_lee(a, 0, 4) == id)
			return a;
	return 0xFFFFFFFF;
}

static void pon_bits(u32 a, u32 r, u32 o, u32 y)
{
	if (a != 0xFFFFFFFF)
		pci_escribe(a, r, (pci_lee(a, r, 4) & y) | o, 4);
}

/* (un solo octeto: sin reescribir los de al lado, que pueden tener bits que
 * se borran al escribirlos) */
static void pon_bits8(u32 a, u32 r, u32 o)
{
	if (a != 0xFFFFFFFF)
		pci_escribe(a, r, pci_lee(a, r, 1) | o, 1);
}

static const char *nombre_codec(u32 id)
{
	switch (id) {
	case 0x414C4710: return "Realtek ALC200/201";
	case 0x414C4720: return "Realtek ALC650";
	case 0x414C4730: return "Realtek ALC101";
	case 0x414C4740: return "Realtek ALC202";
	case 0x414C4750: return "Realtek ALC250";
	case 0x41445360: return "Analog Devices AD1885";
	case 0x41445361: return "Analog Devices AD1886";
	case 0x41445362: return "Analog Devices AD1887";
	case 0x41445370: return "Analog Devices AD1980";
	case 0x41445372: return "Analog Devices AD1981A";
	case 0x41445374: return "Analog Devices AD1981B";
	case 0x83847600: return "SigmaTel STAC9700/83/84";
	case 0x83847604: return "SigmaTel STAC9701/03/04/05";
	case 0x83847605: return "SigmaTel STAC9704";
	case 0x83847608: return "SigmaTel STAC9708/11";
	case 0x83847609: return "SigmaTel STAC9721/23";
	case 0x43525900: return "Cirrus Logic CS4297";
	case 0x43525913: return "Cirrus Logic CS4297A";
	case 0x43525923: return "Cirrus Logic CS4298";
	case 0x43525931: return "Cirrus Logic CS4299";
	case 0x574D4C00: return "Wolfson WM9701";
	case 0x574D4C03: return "Wolfson WM9703/07/08";
	case 0x574D4C04: return "Wolfson WM9704";
	case 0x54524103: return "TriTech TR28023";
	case 0x56494161: return "VIA VT1612A";
	case 0x434D4941: return "C-Media CMI9738";
	case 0x434D4961: return "C-Media CMI9739";
	case 0x414B4D00: return "Asahi Kasei AK4540";
	case 0x414B4D02: return "Asahi Kasei AK4543";
	case 0x50534304: return "Philips UCB1400";
	case 0x4E534331: return "National LM4549";
	case 0x45838308: return "ESS ES1921";
	}
	return 0;
}

/* ---- la voz ---- */
/* la voz 0, en bucle sobre el anillo: 16 bits con signo, estéreo, 48 kHz */
static void programa_voz(void)
{
	outb(io + ALI_CIR, VOZ);
	outl(io + ALI_CSO, 0);				/* CSO 0, ALPHA 0, FMS 0 */
	outl(io + ALI_LBA, anillo_fis);
	outl(io + ALI_ESO, (u32)(MUESTRAS - 1) << 16 | 0x1000);	/* 48 kHz: paso 1,0 */
	/* GVSEL 1, PAN 0 (al centro), VOL 0 (sin atenuar), CTRL Fh, EC 0 */
	outl(io + ALI_CTRL, 1u << 31 | 0xFu << 12);
	outl(io + ALI_EBUF1, 0x30000000);
	outl(io + ALI_EBUF2, 0x30000000);
}

static int empezar(void)
{
	u32 i, a, b;

	/* el M5451 solo llega a los 2 GB de abajo (direcciones de 31 bits) */
	if (anillo_fis >= 0x80000000u - ANILLO) {
		h_apunta("ALi M5451: el anillo está por encima de los 2 GB (%x): no llega", anillo_fis);
		return 0;
	}
	outl(io + ALI_STOP, 1u << VOZ);
	outl(io + ALI_AINT, 1u << VOZ);
	programa_voz();
	outl(io + ALI_START, 1u << VOZ);
	/* ¿anda? la muestra por la que va tiene que moverse */
	outb(io + ALI_CIR, VOZ);
	a = inw(io + ALI_CSO + 2);
	for (i = 0; i < 20; i++) {
		h_dormir(1);
		outb(io + ALI_CIR, VOZ);
		b = inw(io + ALI_CSO + 2);
		if (b != a)
			return 1;
	}
	h_apunta("ALi M5451: la voz no avanza (CSO %u; MISCINT %x)", a, inl(io + ALI_MISCINT));
	return 0;
}

static u32 posicion(void)
{
	u32 c;

	outb(io + ALI_CIR, VOZ);
	c = inw(io + ALI_CSO + 2);
	if (c >= MUESTRAS)
		c %= MUESTRAS;
	return c * 4;
}

static u32 avisos_mezcla;		/* las veces que la mezcla se ha quedado corta o se ha pasado */

static void cada_vez(void)
{
	u32 m = inl(io + ALI_MISCINT);

	if (m & (0x800 | 0x400)) {
		avisos_mezcla++;
		if (avisos_mezcla == 1)
			h_apunta("ALi M5451: la mezcla se ha pasado o se ha quedado corta (MISCINT %x)", m);
	}
	if (m & (0x8000 | 0x800 | 0x400))
		outl(io + ALI_MISCINT, m & (0x8000 | 0x800 | 0x400));
	if (inl(io + ALI_AINT) & (1u << VOZ))
		outl(io + ALI_AINT, 1u << VOZ);
}

static void vigilar(void)
{
	if (fallos_codec) {
		h_apunta("ALi M5451: el códec no ha contestado a tiempo %u veces%s", fallos_codec,
			 codec_mudo ? "; se da por mudo (no se le espera más)" : "");
		fallos_codec = 0;
	}
}

static void callar(void)
{
	escribe_codec(0x02, 0x8000);
	escribe_codec(0x04, 0x8000);
	escribe_codec(0x18, 0x8808);
	outl(io + ALI_STOP, 1u << VOZ);
}

int ali5451_buscar(struct tarjeta *t)
{
	u32 id, cid, i, sur, energia, v, sctrl;
	u16 c;
	char e[8];
	const char *nc;

	pci = busca_aparato(0x545110B9);
	if (pci == 0xFFFFFFFF)
		return 0;
	id = 0x545110B9;
	rev = pci_lee(pci, 0x08, 1);
	io = pci_lee(pci, 0x10, 4) & 0xFFFC;
	if (!io || !(pci_lee(pci, 0x10, 4) & 1)) {
		h_apunta("ALi M5451: sin puertos (BAR0 %x)", pci_lee(pci, 0x10, 4));
		return 0;
	}
	pci_escribe(pci, 0x04, pci_lee(pci, 0x04, 2) | 5, 2);	/* puertos y DMA */
	sur = busca_aparato(0x153310B9);
	energia = busca_aparato(0x710110B9);
	/* el reinicio del códec (por el puente sur) y el del M5451 */
	pon_bits(sur, 0x7C, 0x08000000, 0xFFFFFFFF);
	h_dormir_us(5000);
	pon_bits(sur, 0x7C, 0, 0xF7FFFFFF);
	h_dormir_us(5000);
	pon_bits(pci, 0x44, 0x000C0000, 0xFFFFFFFF);
	espera_us(500);
	pon_bits(pci, 0x44, 0, 0xFFFBFFFF);
	h_dormir_us(5000);
	/* a que el códec esté listo (registro 26h: los cuatro bits de abajo) */
	fallos_codec = fallos_seguidos = 0;
	codec_mudo = 0;
	c = 0xFFFF;
	for (i = 0; i < 200 && !codec_mudo; i++) {
		c = lee_codec(0x26);
		if (c != 0xFFFF && (c & 0xF) == 0xF)
			break;
		h_dormir_us(5000);
	}
	if (i == 200 || codec_mudo)
		h_apunta("ALi M5451: el códec no dice que esté listo (26h = %x%s); se sigue", c, codec_mudo ? ", no contesta" : "");
	if (rev == 2) {
		pon_bits8(sur, 0x59, 0x80);		/* (el 59h del M1533: bit 7) */
		pon_bits8(energia, 0xB8, 0x20);
	}
	pon_bits(pci, 0x44, 0x000800AA, 0xFF00FF00);
	outl(io + ALI_GLOBAL, 0x80000001);
	outl(io + ALI_AINTEN, 0);
	/* (sin interrupciones: tampoco las de fin y mitad de bucle, bits 12 y
	 * 13 de GC_CIR; su IRQ la comparte con los zócalos CardBus) */
	outl(io + ALI_CIR, inl(io + ALI_CIR) & ~0x3000u);
	outl(io + ALI_AINT, 0xFFFFFFFF);
	outl(io + ALI_VOLUMEN, 0);
	outb(io + ALI_MPUR2, 0x10);
	outl(io + ALI_STOP, 0xFFFFFFFF);		/* todas las voces, quietas */
	sctrl = inl(io + ALI_SCTRL);
	/* el códec: reiniciado y quién es; el maestro, los auriculares y el
	 * PCM a 0 dB (el volumen, en la mezcla); EAPD como en ac97.c */
	escribe_codec(0x00, 0);
	h_dormir(2);
	for (i = 0; i < 50 && !codec_mudo; i++) {	/* (tras el reinicio, otra vez listo) */
		c = lee_codec(0x26);
		if (c != 0xFFFF && (c & 0xF) == 0xF)
			break;
		h_dormir_us(5000);
	}
	cid = (u32)lee_codec(0x7C) << 16 | lee_codec(0x7E);
	escribe_codec(0x02, 0);
	escribe_codec(0x04, 0);
	escribe_codec(0x18, 0x0808);
	v = lee_codec(0x26);
	if (h_ini(ini_texto, "eapd", e, sizeof e) && e[0] == '1')
		v |= 0x8000;
	else
		v &= 0x7FFF;
	escribe_codec(0x26, v);
	hz_salida = 48000;
	estado.tarjeta = TARJETA_AC97;
	estado.pci = pci;
	estado.puertos = io;
	estado.irq = pci_lee(pci, 0x3C, 1);
	estado.salida = SALIDA_ALTAVOZ;
	formatear(estado.nombre, sizeof estado.nombre, "ALi M5451 (AC'97)");
	nc = nombre_codec(cid);
	if (nc)
		formatear(estado.codec, sizeof estado.codec, "%s", nc);
	else
		formatear(estado.codec, sizeof estado.codec, "códec %x", cid);
	h_apunta("ALi M5451 %x rev. %x: puertos %x, códec %x (SCTRL %x%s); puente sur %s, energía %s",
		 id, rev, io, cid, sctrl, sctrl & (1u << 25) ? ", con códec secundario" : "",
		 sur != 0xFFFFFFFF ? "M1533" : "no está", energia != 0xFFFFFFFF ? "M7101" : "no está");
	t->empezar = empezar;
	t->posicion = posicion;
	t->cada_vez = cada_vez;
	t->vigilar = vigilar;
	t->callar = callar;
	return 1;
}
