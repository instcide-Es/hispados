/* lpe.c - (SONIDO-BT) ACPI.BIN: el sonido de las tabletas Atom Bay Trail y
 * Cherry Trail, que no va por HD Audio sino por el «LPE» de Intel (ACPI
 * 80860F28 en Bay Trail, 808622A8 en Cherry Trail: un DSP con sus puertos
 * I2S, los SSP, y su DMA) y un códec por I2C (en el Acer One 10, un Realtek
 * RT5640: 10EC5640, en 1Ch de la I2C2). Nada de eso está en el PCI: solo lo
 * dice ACPI. Aquí se APRENDE (como \I2C.TXT y \UART.TXT), a \LPE.TXT de la
 * unidad del sistema, con el equipo, para SONIDO.BIN sin ACPI
 * (castel/nucleo32/lpe.cas se lo da):
 *
 *  - del LPE, su _STA y su _CRS: sus tres zonas (la primera, 2 MB: la
 *    memoria del DSP, sus SSP, su DMA y sus registros «SHIM»; la segunda, la
 *    copia de su configuración PCI, donde se pone en D0) y sus
 *    interrupciones (en Bay Trail-CR son 5; si no, 6: así lo distingue
 *    también Linux);
 *  - de cada códec de sonido que esté (los _HID de Realtek 10EC..., y los
 *    de otros que se conocen), su bus I2C (su _UID y sus zonas, con su
 *    reloj: lpss.c), su dirección, su velocidad y la patilla de su
 *    interrupción (con el registro de la patilla: sdio.c);
 *  - del «AMCR0F28» (lo que Windows llama el controlador de la máquina), sus
 *    patillas: la de los auriculares y la del botón.
 *
 * Solo se lee (los _CRS); el _PS0 del códec (el reloj PLT_CLK3 del PMC) lo
 * hace SONIDO.BIN a mano.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "acpi.h"
#include "accommon.h"
#include "pentium.h"

struct pe_lpe {
	u32 sta, base[3], largo[3], nbase, irq[8], nirq;
	char hid[16], ruta[48];
};
struct pe_codec {
	u32 sta, uid, base, base1, khz, esclavo, hz, pad, pin, modo;
	u32 io_pad[2], io_pin[2], io_n;		/* (CHROMEBOOK-SONIDO) sus patillas de entrada y salida (GpioIo): las del jack */
	char hid[16], ruta[48], bus[48];
};
#define CODEC_MAX 4
static struct pe_lpe lpe;
static struct pe_codec co[CODEC_MAX];
static int nco, hay_lpe;
static u32 am_sta, am_pad[4], am_pin[4], am_n;
static char am_ctl[4][16];

static void copia(char *d, const char *o, u32 cabe)
{
	u32 i;

	for (i = 0; o && i + 1 < cabe && o[i]; i++)
		d[i] = o[i];
	d[i] = 0;
}

static u32 entero(ACPI_HANDLE h, const char *n, u32 no)
{
	ACPI_OBJECT o;
	ACPI_BUFFER b = { sizeof o, &o };

	if (ACPI_FAILURE(AcpiEvaluateObjectTyped(h, (char *)n, NULL, &b, ACPI_TYPE_INTEGER)))
		return no;
	return (u32)o.Integer.Value;
}

/* los códecs de sonido por I2C que se conocen por su _HID (los de Realtek,
 * todos; los demás, los que llevan las tabletas Bay Trail y Cherry Trail) */
static int es_codec(const char *hid)
{
	static const char *const otros[] = { "ESSX8316", "ESSX8326", "193C9890", "DLGS7212", "DLGS7213", "INT343A", "INT33CA",
					     "INTCCFFD", "10508824", "NVTN2020", "CSC8804", "WM510204", "WM510205", "TXNW2781", 0 };
	int i;

	if (!hid || !hid[0])
		return 0;
	if (!strncmp(hid, "10EC", 4) || !strncmp(hid, "RTL", 3))
		return 1;
	for (i = 0; otros[i]; i++)
		if (!strcmp(hid, otros[i]))
			return 1;
	return 0;
}

static ACPI_STATUS de_lpe(ACPI_RESOURCE *r, void *x)
{
	u32 i;

	(void)x;
	if (r->Type == ACPI_RESOURCE_TYPE_FIXED_MEMORY32 && lpe.nbase < 3) {
		lpe.base[lpe.nbase] = r->Data.FixedMemory32.Address;
		lpe.largo[lpe.nbase++] = r->Data.FixedMemory32.AddressLength;
	} else if (r->Type == ACPI_RESOURCE_TYPE_MEMORY32 && lpe.nbase < 3) {
		lpe.base[lpe.nbase] = r->Data.Memory32.Minimum;
		lpe.largo[lpe.nbase++] = r->Data.Memory32.AddressLength;
	} else if (r->Type == ACPI_RESOURCE_TYPE_EXTENDED_IRQ)
		for (i = 0; i < r->Data.ExtendedIrq.InterruptCount && lpe.nirq < 8; i++)
			lpe.irq[lpe.nirq++] = r->Data.ExtendedIrq.Interrupts[i];
	else if (r->Type == ACPI_RESOURCE_TYPE_IRQ)
		for (i = 0; i < r->Data.Irq.InterruptCount && lpe.nirq < 8; i++)
			lpe.irq[lpe.nirq++] = r->Data.Irq.Interrupts[i];
	return AE_OK;
}

static ACPI_STATUS de_codec(ACPI_RESOURCE *r, void *x)
{
	struct pe_codec *c = x;

	if (r->Type == ACPI_RESOURCE_TYPE_SERIAL_BUS && r->Data.CommonSerialBus.Type == ACPI_RESOURCE_SERIAL_TYPE_I2C && !c->hz) {
		c->esclavo = r->Data.I2cSerialBus.SlaveAddress;
		c->hz = r->Data.I2cSerialBus.ConnectionSpeed;
		copia(c->bus, r->Data.I2cSerialBus.ResourceSource.StringPtr, sizeof c->bus);
	} else if (r->Type == ACPI_RESOURCE_TYPE_GPIO && r->Data.Gpio.ConnectionType == ACPI_RESOURCE_GPIO_TYPE_INT &&
		   r->Data.Gpio.PinTableLength && c->pin == 0xFFFFFFFFu) {
		c->pin = r->Data.Gpio.PinTable[0];
		c->pad = gpio_registro(r->Data.Gpio.ResourceSource.StringPtr, c->pin);
		c->modo = (r->Data.Gpio.Triggering == ACPI_EDGE_SENSITIVE ? 1 : 0) | (r->Data.Gpio.Polarity == ACPI_ACTIVE_LOW ? 0x100 : 0);
	} else if (r->Type == ACPI_RESOURCE_TYPE_GPIO && r->Data.Gpio.ConnectionType == ACPI_RESOURCE_GPIO_TYPE_IO &&
		   r->Data.Gpio.PinTableLength && c->io_n < 2) {
		/* (CHROMEBOOK-SONIDO) el MAX98090 del Dell Chromebook 11: dos GpioIo de \_SB.GPSC (la 14 y la 15) */
		c->io_pin[c->io_n] = r->Data.Gpio.PinTable[0];
		c->io_pad[c->io_n] = gpio_registro(r->Data.Gpio.ResourceSource.StringPtr, c->io_pin[c->io_n]);
		c->io_n++;
	}
	return AE_OK;
}

static ACPI_STATUS de_amcr(ACPI_RESOURCE *r, void *x)
{
	(void)x;
	if (r->Type == ACPI_RESOURCE_TYPE_GPIO && r->Data.Gpio.PinTableLength && am_n < 4) {
		am_pin[am_n] = r->Data.Gpio.PinTable[0];
		am_pad[am_n] = gpio_registro(r->Data.Gpio.ResourceSource.StringPtr, am_pin[am_n]);
		copia(am_ctl[am_n], r->Data.Gpio.ResourceSource.StringPtr, sizeof am_ctl[am_n]);
		am_n++;
	}
	return AE_OK;
}

static ACPI_STATUS uno(ACPI_HANDLE h, UINT32 nivel, void *ctx, void **ret)
{
	ACPI_DEVICE_INFO *info;
	ACPI_BUFFER b;
	ACPI_HANDLE hb;
	struct pe_lpss *l;
	struct pe_codec *c;
	char hid[16] = "", ruta[48];
	u32 sta;

	(void)nivel; (void)ctx; (void)ret;
	if (ACPI_FAILURE(AcpiGetObjectInfo(h, &info)))
		return AE_OK;
	if (info->Valid & ACPI_VALID_HID)
		copia(hid, info->HardwareId.String, sizeof hid);
	ACPI_FREE(info);
	if (!hid[0])
		return AE_OK;
	b.Length = sizeof ruta;
	b.Pointer = ruta;
	if (ACPI_FAILURE(AcpiGetName(h, ACPI_FULL_PATHNAME, &b)))
		ruta[0] = 0;
	if (!strcmp(hid, "80860F28") || !strcmp(hid, "808622A8")) {
		sta = entero(h, "_STA", 0x0F);
		if (hay_lpe && (lpe.sta & 1))
			return AE_OK;
		memset(&lpe, 0, sizeof lpe);
		hay_lpe = 1;
		lpe.sta = sta;
		copia(lpe.hid, hid, sizeof lpe.hid);
		copia(lpe.ruta, ruta, sizeof lpe.ruta);
		if (sta & 1)
			AcpiWalkResources(h, METHOD_NAME__CRS, de_lpe, NULL);
		reg("ACPI: LPE: %s (%s, el sonido de Intel de %s), _STA %Xh: %u zonas (%08Xh, %08Xh, %08Xh), %u interrupciones%s\n", ruta, hid,
		    hid[4] == '0' ? "Bay Trail" : "Cherry Trail", sta, lpe.nbase, lpe.base[0], lpe.base[1], lpe.base[2], lpe.nirq,
		    !(sta & 1) ? ": no está (el sonido de este equipo irá por HD Audio, o la BIOS lo tiene apagado)" :
		    lpe.nirq == 5 ? " (5: Bay Trail-CR, el I2S por el SSP0)" : "");
	} else if (!strcmp(hid, "AMCR0F28") || !strcmp(hid, "AMCR22A8")) {
		am_sta = entero(h, "_STA", 0x0F);
		am_n = 0;
		if (am_sta & 1) {
			gpio_manejador();
			AcpiWalkResources(h, METHOD_NAME__CRS, de_amcr, NULL);
		}
		reg("ACPI: LPE: %s (%s), _STA %Xh: %u patillas (los auriculares y el botón)\n", ruta, hid, am_sta, am_n);
	} else if (es_codec(hid)) {
		sta = entero(h, "_STA", 0x0F);
		if (!(sta & 1)) {
			reg("ACPI: LPE: códec %s (%s): _STA %Xh: no está (este equipo lleva otro)\n", ruta, hid, sta);
			return AE_OK;
		}
		if (nco >= CODEC_MAX)
			return AE_OK;
		c = &co[nco];
		memset(c, 0, sizeof *c);
		c->pin = 0xFFFFFFFFu;
		c->sta = sta;
		copia(c->hid, hid, sizeof c->hid);
		copia(c->ruta, ruta, sizeof c->ruta);
		gpio_manejador();
		AcpiWalkResources(h, METHOD_NAME__CRS, de_codec, c);
		if (!c->hz) {
			reg("ACPI: LPE: códec %s (%s): su _CRS no dice un bus I2C: no se apunta\n", ruta, hid);
			return AE_OK;
		}
		/* su I2C: la de su I2cSerialBus (o su padre), si es de LPSS en modo ACPI */
		l = NULL;
		if (c->bus[0] && ACPI_SUCCESS(AcpiGetHandle(NULL, c->bus, &hb)))
			l = lpss_de(hb);
		if (!l && ACPI_SUCCESS(AcpiGetParent(h, &hb)))
			l = lpss_de(hb);
		if (l) {
			c->uid = l->uid;
			c->base = l->base;
			c->base1 = l->base1;
			c->khz = l->khz;
		}
		nco++;
		reg("ACPI: LPE: códec %s (%s), _STA %Xh: en %s (la I2C%u, %08Xh), dirección %02Xh a %u Hz; su interrupción, la patilla %d (%08Xh)\n",
		    ruta, hid, sta, c->bus, c->uid, c->base, c->esclavo, c->hz, (int)c->pin, c->pad);
		if (c->io_n)
			reg("ACPI: LPE: códec %s: %u patillas de entrada y salida (las del jack): la %u (%08Xh) y la %u (%08Xh)\n", ruta, c->io_n, c->io_pin[0], c->io_pad[0],
			    c->io_n > 1 ? c->io_pin[1] : 0, c->io_n > 1 ? c->io_pad[1] : 0);
	}
	return AE_OK;
}

static void lpe_todo(void)
{
	static int hecho;

	if (hecho)
		return;
	hecho = 1;
	AcpiWalkNamespace(ACPI_TYPE_DEVICE, ACPI_ROOT_OBJECT, ACPI_UINT32_MAX, uno, NULL, NULL, NULL);
}

/* \LPE.TXT, en «t» (da su largo; 0: este equipo no lleva LPE ni códec por I2C) */
int lpe_texto(char *t, int cabe)
{
	ACPI_PCI_ID pci = { 0, 0, 0, 0 };
	UINT64 a = 0, b = 0;
	int i, k;

	lpe_todo();
	AcpiOsReadPciConfiguration(&pci, 0, &a, 32);
	AcpiOsReadPciConfiguration(&pci, 0x2C, &b, 32);
	k = snprintf(t, cabe, "; Hispa-Pentium: el sonido LPE (Intel SST) y su códec por I2C, de ACPI (acpi/pentium/lpe.c)\r\n"
		     "; lpe=_HID _STA ZONA0 ZONA1 ZONA2 N_IRQ IRQ0 RUTA; codec=_HID _STA I2C(UID) I2C_BASE I2C_BAR1 I2C_KHZ DIR HZ PAD_INT MODO RUTA;\r\n"
		     "; amcr=_STA N PAD0 PAD1 PAD2 PAD3 (los PAD_VAL de sus patillas: los auriculares y el botón; sin AMCR, las GpioIo del códec)\r\n"
		     "equipo=%08X %08X\r\n", (u32)a, (u32)b);
	if (hay_lpe)
		k += snprintf(t + k, cabe - k, "lpe=%s %X %08X %08X %08X %u %u %s\r\n", lpe.hid, lpe.sta, lpe.base[0], lpe.base[1], lpe.base[2],
			      lpe.nirq, lpe.nirq ? lpe.irq[0] : 0, lpe.ruta);
	for (i = 0; i < nco && k < cabe - 160; i++)
		k += snprintf(t + k, cabe - k, "codec=%s %X %u %08X %08X %u %02X %u %08X %X %s\r\n", co[i].hid, co[i].sta, co[i].uid, co[i].base,
			      co[i].base1, co[i].khz, co[i].esclavo, co[i].hz, co[i].pad, co[i].modo, co[i].ruta);
	if (am_n && k < cabe - 80)
		k += snprintf(t + k, cabe - k, "amcr=%X %u %08X %08X %08X %08X\r\n", am_sta, am_n, am_pad[0], am_pad[1], am_pad[2], am_pad[3]);
	/* (CHROMEBOOK-SONIDO) sin AMCR (los Chromebook no lo llevan): las GpioIo del primer códec, en su sitio */
	else if (!am_n && nco && co[0].io_n && k < cabe - 80)
		k += snprintf(t + k, cabe - k, "amcr=F %u %08X %08X %08X %08X\r\n", co[0].io_n, co[0].io_pad[0], co[0].io_pad[1], 0u, 0u);
	return k;
}

#ifndef ANFITRION
/* 1: \LPE.TXT escrito entero (también si no hay LPE: así el núcleo sabe que ya se ha mirado) */
int lpe_aprende(void)
{
	static char t[1536];
	int k;
	u32 m, w;

	k = lpe_texto(t, sizeof t);
	m = sc(SC_ABRIR, (u32)"\\LPE.TXT", 2, 0);
	if (ES_ERROR(m)) {
		reg("ACPI: LPE: no se puede escribir \\LPE.TXT\n");
		return 0;
	}
	w = sc(SC_ESCRIBIR_ARCHIVO, m, (u32)t, k);
	sc(SC_CERRAR, m, 0, 0);
	reg("ACPI: LPE: lo aprendido, en \\LPE.TXT (%u octetos: %s, %d códecs por I2C)\n", w, hay_lpe && (lpe.sta & 1) ? "con LPE" : "sin LPE",
	    nco);
	return w == (u32)k;
}
#endif
