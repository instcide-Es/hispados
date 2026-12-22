/* todos.c - (INFORME-TODO) ACPI.BIN: TODO lo que dice ACPI del equipo, en
 * texto, para el informe de los dispositivos (DISPOSIT.BIN, «Enviar
 * informe»): las tablas (solo su nombre, su largo, su revisión y de quién
 * son: NUNCA su contenido, y de la MSDM y la SLIC ni eso más que el nombre),
 * un resumen de la FADT y de la MADT, y TODOS los dispositivos del espacio
 * de nombres, también los que Hispa-Pentium no conoce y los que dicen que
 * no están: su ruta, su _HID, sus _CID, su _UID, su _ADR, su _STA y, de
 * los que están, lo que dice su _CRS (la memoria, los puertos, las
 * interrupciones, los DMA, las patillas GPIO y los buses I2C, SPI y UART
 * con su dirección y su velocidad) y quién lo lleva en Hispa-Pentium o
 * «SIN CONTROLADOR». Así un informe dice qué códec de sonido, qué pantalla
 * táctil o qué sensor lleva un equipo aunque aún no se sepa usar.
 *
 * Solo se lee: _HID, _CID, _UID, _ADR, _STA, _DDN y _CRS; nada de _INI,
 * _PS0 ni _DSM. El texto va en la página 437, con «\r\n», sin «<» ni «>».
 *
 *  - con el servicio en marcha, se le da al núcleo (la llamada 162, 0), que
 *    lo guarda para DISPOSIT.BIN (la 162, 1);
 *  - aprendiendo («acpiaprende», las tabletas Bay Trail, que luego van sin
 *    ACPI), se guarda en \ACPIDISP.TXT de la unidad del sistema, con el
 *    equipo, como \I2C.TXT.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "acpi.h"
#include "accommon.h"
#include "actables.h"
#include "pentium.h"

static char *tx;
static int tn, tcabe, lleno;
static u32 n_todos, n_presentes, n_sin, n_sin_preguntar;
static UINT64 t_inicio;			/* cuándo empezó el recorrido (AcpiOsGetTimer: unidades de 100 ns) */
#define TOPE_RECORRIDO 80000000u	/* 8 s: si lleva más, se corta (lo aprendido de siempre no espera por esto) */

/* (SONIDO-2, el Acer One 10 parado al aprender ACPI el 05/12/2026) Lo «de
 * siempre» de la placa (los puertos serie y el teclado y el ratón PS/2) no se
 * le pregunta a ACPI: lo mira el núcleo por sus puertos. En la DSDT del Acer
 * el _STA del puerto serie (\_SB.PCI0.LPCB.IUR3, PNP0501) no solo dice si
 * está: ENCIENDE el COM1 del chipset (escribe C1EN en la configuración del
 * puente LPC y las IRQ 3 y 4), y los del teclado y el ratón leen los puertos
 * 60h y 64h. Con el COM1 recién encendido y sin programar, el núcleo, que
 * escribe su registro por él, se quedaba esperando para siempre a que
 * aceptara una letra. (El núcleo ya no espera sin tope; y aquí no se toca.) */
static int de_siempre(const char *hid, const char *cids)
{
	static const char *const pref[] = { "PNP05", "PNP03", "PNP0F", 0 };
	int i;

	for (i = 0; pref[i]; i++)
		if (!strncmp(hid, pref[i], 5) || strstr((char *)cids, (char *)pref[i]))
			return 1;
	return 0;
}

static void pon(const char *f, ...)
{
	va_list a;
	int k;

	if (lleno)
		return;
	if (tn + 240 >= tcabe) {
		tn += snprintf(tx + tn, tcabe - tn, "  (no cabe más: aquí se corta)\r\n");
		lleno = 1;
		return;
	}
	va_start(a, f);
	k = vsnprintf(tx + tn, tcabe - tn, f, a);
	va_end(a);
	if (k > 0)
		tn += k < tcabe - tn ? k : tcabe - tn - 1;
}

/* solo letras de imprenta (y sin «<» ni «>»: el receptor no los admite) */
static void limpia(char *d, const char *o, u32 cabe)
{
	u32 i;

	for (i = 0; o && i + 1 < cabe && o[i]; i++)
		d[i] = (o[i] < 32 || o[i] > 126 || o[i] == '<' || o[i] == '>') ? '?' : o[i];
	while (i > 0 && d[i - 1] == ' ')
		i--;
	d[i] = 0;
}

/* ---- quién lleva cada _HID en Hispa-Pentium ---- */
struct lleva {
	const char *hid, *quien;	/* quien: "" no le hace falta */
};
static const struct lleva sabidos[] = {
	{ "PNP0C0A", "ACPI.BIN (la batería)" }, { "ACPI0003", "ACPI.BIN (el cargador)" }, { "PNP0C09", "ACPI.BIN (el controlador embebido)" },
	/* (0.8.21) lo que se diga aquí tiene que casar con la lista de dispositivos del mismo informe
	 * (servicio.c, un_dispositivo, y dispositivos.cas, empareja_acpi) */
	{ "PNP0C0C", "ACPI.BIN (el botón de encendido)" },
	{ "PNP0C0D", "ACPI.BIN (la tapa, por sondeo de _LID)" },	/* (TAPA) */
	{ "GOOG000A", "consola.cas (el teclado del Chromebook: su controlador embebido hace de 8042)" },	/* (CHROMEBOOK) */
	{ "PNP0A03", "pci.cas" }, { "PNP0A08", "pci.cas" },
	{ "PNP0303", "teclado.cas" }, { "PNP030B", "teclado.cas" }, { "PNP0F13", "raton.cas" }, { "PNP0F03", "raton.cas" },
	{ "PNP0F0E", "raton.cas" }, { "PNP0F12", "raton.cas" },
	{ "PNP0B00", "fecha.cas" }, { "PNP0100", "cpu.cas" }, { "PNP0000", "cpu.cas" }, { "PNP0103", "relojhpet.cas" },
	{ "PNP0501", "el registro del núcleo (COM)" }, { "PNP0500", "el registro del núcleo (COM)" },
	{ "PNP0C50", "i2chid.cas" }, { "ACPI0C50", "i2chid.cas" },
	{ "ELAN0000", "elantp.cas (el touchpad de Elan, con su protocolo)" },	/* (CHROMEBOOK) */
	{ "80860F41", "i2c.cas" }, { "808622C1", "i2c.cas" }, { "INT33C2", "i2c.cas" }, { "INT33C3", "i2c.cas" },
	{ "INT3432", "i2c.cas" }, { "INT3433", "i2c.cas" },
	{ "80860F14", "sdhci.cas" }, { "80860F16", "sdhci.cas" }, { "INT33BB", "sdhci.cas" }, { "INT33C6", "sdhci.cas" },
	{ "PNP0D40", "sdhci.cas" }, { "80862294", "sdhci.cas" }, { "80862296", "sdhci.cas" },
	{ "80860F0A", "uartbt.cas" }, { "8086228A", "uartbt.cas" }, { "OBDA8723", "BT.BIN" },
	{ "SMO8500", "acel.cas" }, { "KIOX000A", "acel.cas" }, { "KXCJ9000", "acel.cas" },
	{ "80860F28", "SONIDO.BIN (lpe.c)" }, { "10EC5640", "SONIDO.BIN (rt5640.c)" }, { "193C9890", "SONIDO.BIN (max98090.c)" }, { "AMCR0F28", "SONIDO.BIN (lpe.c)" },
	{ "INT33FC", "i2cacpi.cas (las patillas)" },
	/* no les hace falta controlador: recursos de la placa, contenedores, procesadores */
	{ "PNP0C02", "" }, { "PNP0C01", "" }, { "PNP0A05", "" }, { "PNP0A06", "" }, { "ACPI0010", "" }, { "ACPI0004", "" },
	{ "ACPI0006", "" }, { "QEMU0002", "" }, { "PNP0C04", "" }, { "PNP0200", "" }, { "PNP0800", "" }, { "ACPI0007", "" },
	{ "PNP0C80", "" }, { "INT0800", "" }, { "PNP0C0F", "" }, { "PNP0C0B", "" }, { "PNP0C14", "" }, { "PNP0C32", "" },
	{ "ACPI000C", "" }, { "ACPI000E", "" }, { "PNP0A0A", "" }, { "PNP0C0B", "" },
	/* (CHROMEBOOK) lo que Hispa-Pentium no usa: el TPM, el protocolo propio del controlador
	 * embebido de Chrome, las tablas de coreboot, el DMA de los LPSS, el botón de reposo */
	{ "PNP0C31", "" }, { "GOOG0004", "" }, { "BOOT0000", "" }, { "INTL9C60", "" }, { "PNP0C0E", "" },
	{ 0, 0 } };

static const char *quien_lleva(const char *hid)
{
	int i;

	for (i = 0; hid && sabidos[i].hid; i++)
		if (!strcmp(hid, sabidos[i].hid))
			return sabidos[i].quien;
	return 0;
}

/* ---- el _CRS ---- */
static const char *disparo(int t, int p)
{
	if (t == ACPI_EDGE_SENSITIVE)
		return p == ACPI_ACTIVE_LOW ? "por flanco, activa baja" : p == ACPI_ACTIVE_BOTH ? "por los dos flancos" : "por flanco, activa alta";
	return p == ACPI_ACTIVE_LOW ? "por nivel, activa baja" : "por nivel, activa alta";
}

static void rango(const char *que, UINT64 base, UINT64 largo)
{
	if (!largo)
		return;
	if (base >> 32 || (base + largo - 1) >> 32)
		pon("      %s: %08X%08Xh, %u KB (por encima de los 4 GB)\r\n", que, (u32)(base >> 32), (u32)base, (u32)(largo >> 10));
	else
		pon("      %s: %08Xh-%08Xh\r\n", que, (u32)base, (u32)(base + largo - 1));
}

static ACPI_STATUS un_recurso(ACPI_RESOURCE *r, void *ctx)
{
	char fuente[64];
	u32 i;

	(void)ctx;
	switch (r->Type) {
	case ACPI_RESOURCE_TYPE_IRQ:
		for (i = 0; i < r->Data.Irq.InterruptCount; i++)
			pon("      IRQ: %u (%s)\r\n", r->Data.Irq.Interrupts[i], disparo(r->Data.Irq.Triggering, r->Data.Irq.Polarity));
		break;
	case ACPI_RESOURCE_TYPE_EXTENDED_IRQ:
		for (i = 0; i < r->Data.ExtendedIrq.InterruptCount && i < 8; i++)
			pon("      IRQ: %u (%s)\r\n", (u32)r->Data.ExtendedIrq.Interrupts[i],
			    disparo(r->Data.ExtendedIrq.Triggering, r->Data.ExtendedIrq.Polarity));
		break;
	case ACPI_RESOURCE_TYPE_DMA:
		for (i = 0; i < r->Data.Dma.ChannelCount; i++)
			pon("      DMA: canal %u\r\n", r->Data.Dma.Channels[i]);
		break;
	case ACPI_RESOURCE_TYPE_FIXED_DMA:
		pon("      DMA fijo: línea %u, canal %u\r\n", r->Data.FixedDma.RequestLines, r->Data.FixedDma.Channels);
		break;
	case ACPI_RESOURCE_TYPE_IO:
		if (r->Data.Io.AddressLength)
			pon("      puertos: %04Xh-%04Xh\r\n", r->Data.Io.Minimum, r->Data.Io.Minimum + r->Data.Io.AddressLength - 1);
		break;
	case ACPI_RESOURCE_TYPE_FIXED_IO:
		if (r->Data.FixedIo.AddressLength)
			pon("      puertos: %04Xh-%04Xh\r\n", r->Data.FixedIo.Address, r->Data.FixedIo.Address + r->Data.FixedIo.AddressLength - 1);
		break;
	case ACPI_RESOURCE_TYPE_MEMORY24:
		rango("memoria", r->Data.Memory24.Minimum << 8, r->Data.Memory24.AddressLength << 8);
		break;
	case ACPI_RESOURCE_TYPE_MEMORY32:
		rango("memoria", r->Data.Memory32.Minimum, r->Data.Memory32.AddressLength);
		break;
	case ACPI_RESOURCE_TYPE_FIXED_MEMORY32:
		rango("memoria", r->Data.FixedMemory32.Address, r->Data.FixedMemory32.AddressLength);
		break;
	case ACPI_RESOURCE_TYPE_ADDRESS16:
		if (r->Data.Address16.ResourceType == ACPI_BUS_NUMBER_RANGE)
			pon("      buses PCI: %u a %u\r\n", r->Data.Address16.Address.Minimum, r->Data.Address16.Address.Maximum);
		else
			rango(r->Data.Address16.ResourceType == ACPI_IO_RANGE ? "puertos (ventana)" : "memoria (ventana)",
			      r->Data.Address16.Address.Minimum, r->Data.Address16.Address.AddressLength);
		break;
	case ACPI_RESOURCE_TYPE_ADDRESS32:
		rango(r->Data.Address32.ResourceType == ACPI_IO_RANGE ? "puertos (ventana)" : "memoria (ventana)",
		      r->Data.Address32.Address.Minimum, r->Data.Address32.Address.AddressLength);
		break;
	case ACPI_RESOURCE_TYPE_ADDRESS64:
		rango(r->Data.Address64.ResourceType == ACPI_IO_RANGE ? "puertos (ventana)" : "memoria (ventana)",
		      r->Data.Address64.Address.Minimum, r->Data.Address64.Address.AddressLength);
		break;
	case ACPI_RESOURCE_TYPE_GPIO:
		limpia(fuente, r->Data.Gpio.ResourceSource.StringPtr ? r->Data.Gpio.ResourceSource.StringPtr : "?", sizeof fuente);
		for (i = 0; i < r->Data.Gpio.PinTableLength && i < 8; i++) {
			if (r->Data.Gpio.ConnectionType == ACPI_RESOURCE_GPIO_TYPE_INT)
				pon("      patilla GPIO (interrupción): %s, la %u (%s)\r\n", fuente, r->Data.Gpio.PinTable[i],
				    disparo(r->Data.Gpio.Triggering, r->Data.Gpio.Polarity));
			else
				pon("      patilla GPIO (%s): %s, la %u\r\n",
				    r->Data.Gpio.IoRestriction == ACPI_IO_RESTRICT_INPUT ? "entrada" :
				    r->Data.Gpio.IoRestriction == ACPI_IO_RESTRICT_OUTPUT ? "salida" : "entrada y salida",
				    fuente, r->Data.Gpio.PinTable[i]);
		}
		break;
	case ACPI_RESOURCE_TYPE_SERIAL_BUS:
		limpia(fuente, r->Data.CommonSerialBus.ResourceSource.StringPtr ? r->Data.CommonSerialBus.ResourceSource.StringPtr : "?",
		       sizeof fuente);
		if (r->Data.CommonSerialBus.Type == ACPI_RESOURCE_SERIAL_TYPE_I2C)
			pon("      bus I2C: dirección %02Xh a %u Hz, en %s\r\n", r->Data.I2cSerialBus.SlaveAddress,
			    (u32)r->Data.I2cSerialBus.ConnectionSpeed, fuente);
		else if (r->Data.CommonSerialBus.Type == ACPI_RESOURCE_SERIAL_TYPE_SPI)
			pon("      bus SPI: selección %u a %u Hz, en %s\r\n", r->Data.SpiSerialBus.DeviceSelection,
			    (u32)r->Data.SpiSerialBus.ConnectionSpeed, fuente);
		else if (r->Data.CommonSerialBus.Type == ACPI_RESOURCE_SERIAL_TYPE_UART)
			pon("      puerto UART: %u baudios, en %s\r\n", (u32)r->Data.UartSerialBus.DefaultBaudRate, fuente);
		else
			pon("      bus serie de la clase %u, en %s\r\n", r->Data.CommonSerialBus.Type, fuente);
		break;
	}
	return AE_OK;
}

static int entero(ACPI_HANDLE h, const char *n, UINT64 *v)
{
	ACPI_OBJECT o;
	ACPI_BUFFER b = { sizeof o, &o };

	if (ACPI_FAILURE(AcpiEvaluateObjectTyped(h, (char *)n, NULL, &b, ACPI_TYPE_INTEGER)))
		return 0;
	*v = o.Integer.Value;
	return 1;
}

static ACPI_STATUS un_dispositivo(ACPI_HANDLE h, UINT32 nivel, void *ctx, void **ret)
{
	ACPI_DEVICE_INFO *info;
	ACPI_BUFFER b;
	static char ruta[96], hid[24], cids[80], uid[24], ddn[72], linea[320];
	static union {
		ACPI_OBJECT o;
		char sitio[160];
	} dd;
	UINT64 sta = 0x0F, adr = 0;
	const char *q;
	int k, tiene_sta, tiene_adr = 0;
	u32 i;

	(void)nivel; (void)ctx; (void)ret;
	if (lleno)
		return AE_CTRL_TERMINATE;
	if (AcpiOsGetTimer() - t_inicio > TOPE_RECORRIDO) {
		pon("  (el recorrido lleva más de 8 segundos: aquí se corta)\r\n");
		lleno = 1;
		return AE_CTRL_TERMINATE;
	}
	if (ACPI_FAILURE(AcpiGetObjectInfo(h, &info)))
		return AE_OK;
	hid[0] = cids[0] = uid[0] = ddn[0] = 0;
	if (info->Valid & ACPI_VALID_HID)
		limpia(hid, info->HardwareId.String, sizeof hid);
	if (info->Valid & ACPI_VALID_UID)
		limpia(uid, info->UniqueId.String, sizeof uid);
	if (info->Valid & ACPI_VALID_CID)
		for (i = 0; i < info->CompatibleIdList.Count; i++) {
			char c[24];

			limpia(c, info->CompatibleIdList.Ids[i].String, sizeof c);
			k = (int)strlen(cids);
			if (strcmp(c, hid) && k + strlen(c) + 2 < sizeof cids)
				snprintf(cids + k, sizeof cids - k, "%s%s", k ? "," : "", c);
		}
	if (info->Valid & ACPI_VALID_ADR) {
		adr = info->Address;
		tiene_adr = 1;
	}
	ACPI_FREE(info);
	b.Length = sizeof ruta;
	b.Pointer = ruta;
	if (ACPI_FAILURE(AcpiGetName(h, ACPI_FULL_PATHNAME, &b)))
		ruta[0] = 0;
	n_todos++;
	if (hid[0] && de_siempre(hid, cids)) {
		/* (ni su _STA ni su _CRS: en algunos equipos, preguntarlo cambia el equipo) */
		n_sin_preguntar++;
		q = quien_lleva(hid);
		pon("  %s  %s%s%s%s  (de lo de siempre: no se le pregunta a ACPI si está; lo mira el núcleo%s%s)\r\n", ruta, hid, cids[0] ? " (_CID " : "", cids,
		    cids[0] ? ")" : "", q && q[0] ? ": " : "", q && q[0] ? q : "");
		return AE_OK;
	}
	tiene_sta = entero(h, "_STA", &sta);
	if (sta & 1)
		n_presentes++;
	k = snprintf(linea, sizeof linea, "  %s  %s", ruta, hid[0] ? hid : "(sin _HID)");
	if (cids[0])
		k += snprintf(linea + k, sizeof linea - k, " (_CID %s)", cids);
	if (uid[0])
		k += snprintf(linea + k, sizeof linea - k, " _UID %s", uid);
	if (tiene_adr && (!hid[0] || adr))
		k += snprintf(linea + k, sizeof linea - k, " _ADR %08Xh", (u32)adr);
	if (!(sta & 1)) {
		pon("%s  _STA %Xh: no está (el equipo no lo lleva o lo tiene apagado)\r\n", linea, (u32)sta);
		return AE_OK;
	}
	if (tiene_sta)
		k += snprintf(linea + k, sizeof linea - k, "  _STA %Xh: está", (u32)sta);
	else
		k += snprintf(linea + k, sizeof linea - k, "  está (sin _STA)");
	q = quien_lleva(hid);
	if (!q && cids[0]) {
		/* (por su primer _CID que se conozca) */
		char *c = cids, *f;
		char uno[24];

		while (*c && !q) {
			f = strchr(c, ',');
			limpia(uno, c, f ? (u32)(f - c) + 1 < sizeof uno ? (u32)(f - c) + 1 : sizeof uno : sizeof uno);
			q = quien_lleva(uno);
			c = f ? f + 1 : c + strlen(c);
		}
	}
	if (!hid[0])
		pon("%s\r\n", linea);			/* (un aparato del PCI o un contenedor: lo dice el PCI) */
	else if (!q) {
		pon("%s; SIN CONTROLADOR\r\n", linea);
		n_sin++;
	} else if (!q[0])
		pon("%s; no le hace falta controlador\r\n", linea);
	else
		pon("%s; lo lleva %s\r\n", linea, q);
	/* cómo se llama, si lo dice (_DDN) */
	b.Length = sizeof dd;
	b.Pointer = &dd;
	if (hid[0] && ACPI_SUCCESS(AcpiEvaluateObjectTyped(h, "_DDN", NULL, &b, ACPI_TYPE_STRING)) && dd.o.String.Pointer) {
		limpia(ddn, dd.o.String.Pointer, sizeof ddn);
		if (ddn[0])
			pon("      se llama: %s\r\n", ddn);
	}
	/* (los enlaces de interrupción son muchos y no dicen nada) */
	if (hid[0] && strcmp(hid, "PNP0C0F"))
		AcpiWalkResources(h, METHOD_NAME__CRS, un_recurso, NULL);
	return AE_OK;
}

/* ---- las tablas ---- */
static void tablas(void)
{
	ACPI_TABLE_HEADER *t;
	char firma[8], oem[8], oemt[12];
	u32 i, n = 0;

	pon("Tablas ACPI (solo sus nombres: su contenido no sale del equipo):\r\n");
	for (i = 0; i < 64 && ACPI_SUCCESS(AcpiGetTableByIndex(i, &t)); i++) {
		memcpy(firma, t->Signature, 4);
		firma[4] = 0;
		limpia(firma, firma, sizeof firma);
		if (!strcmp(firma, "MSDM") || !strcmp(firma, "SLIC")) {
			pon("  %s  (la licencia de Windows: no se mira)\r\n", firma);
			n++;
			continue;
		}
		memcpy(oem, t->OemId, 6);
		oem[6] = 0;
		limpia(oem, oem, sizeof oem);
		memcpy(oemt, t->OemTableId, 8);
		oemt[8] = 0;
		limpia(oemt, oemt, sizeof oemt);
		pon("  %s  %u octetos, revisión %u, de %s / %s\r\n", firma, (u32)t->Length, t->Revision, oem, oemt);
		n++;
	}
	if (!n)
		pon("  (ninguna)\r\n");
	/* la FADT */
	pon("FADT: perfil %u (%s), interrupción SCI %u, PM1a_CNT %Xh, banderas %08Xh%s%s; teclado 8042: %s\r\n",
	    AcpiGbl_FADT.PreferredProfile,
	    AcpiGbl_FADT.PreferredProfile == 2 ? "portátil" : AcpiGbl_FADT.PreferredProfile == 8 ? "tableta" :
	    AcpiGbl_FADT.PreferredProfile == 1 ? "sobremesa" : AcpiGbl_FADT.PreferredProfile == 4 ? "servidor" : "otro",
	    AcpiGbl_FADT.SciInterrupt, (u32)AcpiGbl_FADT.XPm1aControlBlock.Address, (u32)AcpiGbl_FADT.Flags,
	    AcpiGbl_FADT.Flags & ACPI_FADT_HW_REDUCED ? "; ACPI de hardware reducido" : "",
	    AcpiGbl_FADT.Flags & ACPI_FADT_LOW_POWER_S0 ? "; reposo S0 de bajo consumo" : "",
	    AcpiGbl_FADT.BootFlags & ACPI_FADT_8042 ? "sí" : "no lo dice");
	/* la MADT: los procesadores y los IOAPIC */
	if (ACPI_SUCCESS(AcpiGetTable(ACPI_SIG_MADT, 1, &t))) {
		ACPI_TABLE_MADT *m = (ACPI_TABLE_MADT *)t;
		u8 *p = (u8 *)m + sizeof *m, *fin = (u8 *)m + m->Header.Length;
		u32 cpus = 0, ioapic = 0, cambios = 0, dir_io = 0, gsi = 0;

		while (p + 2 <= fin && p[1] >= 2 && p + p[1] <= fin) {
			if (p[0] == ACPI_MADT_TYPE_LOCAL_APIC && (((ACPI_MADT_LOCAL_APIC *)p)->LapicFlags & 1))
				cpus++;
			else if (p[0] == ACPI_MADT_TYPE_LOCAL_X2APIC && (((ACPI_MADT_LOCAL_X2APIC *)p)->LapicFlags & 1))
				cpus++;
			else if (p[0] == ACPI_MADT_TYPE_IO_APIC) {
				if (!ioapic) {
					dir_io = ((ACPI_MADT_IO_APIC *)p)->Address;
					gsi = ((ACPI_MADT_IO_APIC *)p)->GlobalIrqBase;
				}
				ioapic++;
			} else if (p[0] == ACPI_MADT_TYPE_INTERRUPT_OVERRIDE)
				cambios++;
			p += p[1];
		}
		pon("MADT: %u procesadores, %u IOAPIC (el primero en %08Xh, desde la interrupción %u), %u cambios de interrupción, "
		    "APIC local en %08Xh%s\r\n", cpus, ioapic, dir_io, gsi, cambios, (u32)m->Address,
		    m->Flags & ACPI_MADT_PCAT_COMPAT ? ", con los 8259" : ", sin los 8259");
	}
}

/* todo, en «t» (da su largo). «equipo»: con la línea «equipo=» delante (el archivo) */
int todos_texto(char *t, int cabe, int equipo)
{
	int ini;

	tx = t;
	tn = 0;
	tcabe = cabe;
	lleno = 0;
	n_todos = n_presentes = n_sin = n_sin_preguntar = 0;
	t_inicio = AcpiOsGetTimer();
	if (equipo) {
		ACPI_PCI_ID pci = { 0, 0, 0, 0 };
		UINT64 a = 0, b = 0;

		AcpiOsReadPciConfiguration(&pci, 0, &a, 32);
		AcpiOsReadPciConfiguration(&pci, 0x2C, &b, 32);
		pon("; Hispa-Pentium: todo lo que dice ACPI de este equipo, para el informe de los dispositivos (acpi/pentium/todos.c)\r\n"
		    "equipo=%08X %08X\r\n", (u32)a, (u32)b);
	}
	tablas();
	ini = tn;
	pon("Dispositivos ACPI (todos los del espacio de nombres, también los que no están):\r\n");
	AcpiWalkNamespace(ACPI_TYPE_DEVICE, ACPI_ROOT_OBJECT, ACPI_UINT32_MAX, un_dispositivo, NULL, NULL, NULL);
	lleno = 0;		/* (la cuenta, siempre) */
	pon("En total: %u dispositivos ACPI; %u están; %u de los que están, SIN CONTROLADOR.\r\n", n_todos, n_presentes, n_sin);
	(void)ini;
	return tn;
}

#ifndef ANFITRION
static char texto[90000];

/* al núcleo (la 162, 0), para DISPOSIT.BIN */
void todos_al_nucleo(void)
{
	int k = todos_texto(texto, sizeof texto, 0);
	u32 r = sc(SC_ACPITEXTO, 0, (u32)texto, k);

	reg("ACPI: todo lo de ACPI en texto (%d octetos: %u dispositivos, %u están, %u sin controlador), dado al núcleo para el informe (%s)\n", k,
	    n_todos, n_presentes, n_sin, ES_ERROR(r) ? "no lo quiere: un núcleo de antes" : "guardado");
}

/* aprendiendo: a \ACPIDISP.TXT (1: escrito entero) */
int todos_aprende(void)
{
	int k;
	u32 m, w;

	/* antes de recorrer nada, el archivo con el equipo: si el recorrido no
	 * acabara en algún equipo (un método que se queda esperando), el núcleo
	 * no lo intenta en cada arranque (Sdacpi.decide mira que esté) */
	{
		ACPI_PCI_ID pci = { 0, 0, 0, 0 };
		UINT64 a = 0, b = 0;

		AcpiOsReadPciConfiguration(&pci, 0, &a, 32);
		AcpiOsReadPciConfiguration(&pci, 0x2C, &b, 32);
		k = snprintf(texto, sizeof texto, "; Hispa-Pentium: todo lo que dice ACPI de este equipo (acpi/pentium/todos.c)\r\nequipo=%08X %08X\r\n"
			     "(el recorrido de ACPI no acabó: no hay más datos)\r\n", (u32)a, (u32)b);
		m = sc(SC_ABRIR, (u32)"\\ACPIDISP.TXT", 2, 0);
		if (!ES_ERROR(m)) {
			sc(SC_ESCRIBIR_ARCHIVO, m, (u32)texto, k);
			sc(SC_CERRAR, m, 0, 0);
		}
	}
	k = todos_texto(texto, sizeof texto, 1);
	m = sc(SC_ABRIR, (u32)"\\ACPIDISP.TXT", 2, 0);
	if (ES_ERROR(m)) {
		reg("ACPI: no se puede escribir \\ACPIDISP.TXT\n");
		return 0;
	}
	w = sc(SC_ESCRIBIR_ARCHIVO, m, (u32)texto, k);
	sc(SC_CERRAR, m, 0, 0);
	reg("ACPI: todo lo de ACPI, en \\ACPIDISP.TXT (%u octetos: %u dispositivos, %u están, %u sin controlador)\n", w, n_todos, n_presentes,
	    n_sin);
	return w == (u32)k;
}
#endif
