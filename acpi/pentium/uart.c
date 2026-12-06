/* uart.c - (BT-UART) ACPI.BIN: las UART de LPSS en «modo ACPI» de los Atom
 * Bay Trail (80860F0A, la «HSUART») y Cherry Trail (8086228A), y el
 * Bluetooth que cuelga de ellas: en las tabletas con la Realtek RTL8723BS
 * (el Acer One 10), su Bluetooth NO va por USB sino por la UART 1, con el
 * protocolo HCI de 3 hilos (H5). Lo que hace Linux (acpi_lpss.c:
 * byt_uart_dev_desc y lpss_uart_setup; hci_h5.c: h5_serdev_probe y
 * acpi_btrtl_gpios), sin copiar su código:
 *
 *  - de la UART, su _CRS (los registros, 4 K; la copia de su configuración
 *    PCI, el «BAR1», si la da; su interrupción y sus dos FixedDMA), su _UID
 *    y su _PS0 (la pone en D0: el PSAT de la región KEYS, en la página de su
 *    configuración PCI, que no sale en su _CRS), y luego sus registros
 *    «privados» de LPSS (800h, el reloj M/N; 804h, el reinicio);
 *  - de su hijo Bluetooth (OBDA8723 y OBDA0623: la Realtek; BCM2E*: los
 *    Broadcom, solo se apuntan), su _STA, su UartSerialBus (la velocidad, la
 *    paridad, el control de flujo) y sus GPIO por orden (como
 *    acpi_btrtl_gpios: la 0, «device-wake», GpioIo; la 1, «enable», GpioIo;
 *    la 2, «host-wake», GpioInt), cada una con su registro PAD_VAL (sdio.c).
 *
 * Y se APRENDE (como \I2C.TXT y \SDIO.TXT): \UART.TXT, en la unidad del
 * sistema, con el equipo (el puente 00:00.0 y su subsistema), para el
 * núcleo sin ACPI (castel/nucleo32/uartbt.cas): él repite lo de los _PS0 en
 * la memoria (solo en la zona de la UART y su página de detrás, como manda
 * la auditoría: las direcciones, validadas allí), suelta el reinicio, pone
 * el reloj y, con las patillas del Bluetooth, lo enciende (como
 * h5_btrtl_open) y se lo da a BT.BIN.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "acpi.h"
#include "accommon.h"
#include "pentium.h"

#define UART_MAX 4
struct pe_uart {
	u32 uid, sta, base, base1, irq, dma[2], ndma;
	u32 privado, reinicio;
	int ps0;
	char ruta[48];
	ACPI_HANDLE h;
};
static struct pe_uart ua[UART_MAX];
static int nua;

#define BT_MAX 4
struct pe_btuart {
	u32 uid, sta, baudios, paridad, flujo;
	u32 pad[3];		/* PAD_VAL de la 0 (despierta), la 1 (enciende) y la 2 (avisa) */
	u32 pin[3], tipo[3];	/* su patilla y si es GpioInt (0) o GpioIo (1); FFFFFFFF si no está */
	char ctl[3][16];	/* la controladora GPIO (\_SB.GPO1...) */
	u32 modo;		/* la de aviso: disparo | polaridad << 8 */
	int ngpio;
	char hid[16], ruta[48];
};
static struct pe_btuart bu[BT_MAX];
static int nbu;

/* lo que escriben en la memoria los _PS0 de las UART */
#define MAX_ESC 24
static u32 e_dir[MAX_ESC], e_val[MAX_ESC], e_bits[MAX_ESC], e_ms[MAX_ESC];
static int nesc, grabando;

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

static int es_uart(const char *hid)
{
	return hid && (!strcmp(hid, "80860F0A") || !strcmp(hid, "8086228A"));
}

static ACPI_STATUS zonas(ACPI_RESOURCE *r, void *x)
{
	struct pe_uart *u = x;

	if (r->Type == ACPI_RESOURCE_TYPE_FIXED_MEMORY32) {
		if (!u->base)
			u->base = r->Data.FixedMemory32.Address;
		else if (!u->base1)
			u->base1 = r->Data.FixedMemory32.Address;
	} else if (r->Type == ACPI_RESOURCE_TYPE_MEMORY32) {
		if (!u->base)
			u->base = r->Data.Memory32.Minimum;
		else if (!u->base1)
			u->base1 = r->Data.Memory32.Minimum;
	} else if (r->Type == ACPI_RESOURCE_TYPE_EXTENDED_IRQ && r->Data.ExtendedIrq.InterruptCount && u->irq == 0xFFFFFFFFu)
		u->irq = r->Data.ExtendedIrq.Interrupts[0];
	else if (r->Type == ACPI_RESOURCE_TYPE_IRQ && r->Data.Irq.InterruptCount && u->irq == 0xFFFFFFFFu)
		u->irq = r->Data.Irq.Interrupts[0];
	else if (r->Type == ACPI_RESOURCE_TYPE_FIXED_DMA && u->ndma < 2)
		u->dma[u->ndma++] = r->Data.FixedDma.RequestLines;
	return AE_OK;
}

/* la memoria de la UART (sus OperationRegion SystemMemory: el PSAT de la
 * región KEYS): lo mismo que hace ACPICA, y lo que escriba su _PS0, apuntado */
static ACPI_STATUS manejador_mem(UINT32 f, ACPI_PHYSICAL_ADDRESS a, UINT32 bits, UINT64 *v, void *hc, void *rc)
{
	u32 d = (u32)a, pag = d & ~0xFFFu, off = d & 0xFFF, tam = off + bits / 8 > 0x1000 ? 0x2000 : 0x1000;
	volatile u8 *m;

	if ((UINT64)a + bits / 8 > 0x100000000ULL)	/* (auditoría 05/12/2026) por encima de 4 GB: no (antes, recortada) */
		return AE_BAD_ADDRESS;
	static u64 t_ultima;

	(void)hc; (void)rc;
	m = AcpiOsMapMemory(pag, tam);
	if (!m)
		return AE_NO_MEMORY;
	if ((f & ACPI_IO_MASK) == ACPI_READ) {
		switch (bits) {
		case 8: *v = m[off]; break;
		case 16: *v = *(volatile u16 *)(m + off); break;
		case 64: *v = *(volatile u32 *)(m + off) | (UINT64)*(volatile u32 *)(m + off + 4) << 32; break;
		default: *v = *(volatile u32 *)(m + off); break;
		}
	} else {
		switch (bits) {
		case 8: m[off] = (u8)*v; break;
		case 16: *(volatile u16 *)(m + off) = (u16)*v; break;
		case 64:
			*(volatile u32 *)(m + off) = (u32)*v;
			*(volatile u32 *)(m + off + 4) = (u32)(*v >> 32);
			break;
		default: *(volatile u32 *)(m + off) = (u32)*v; break;
		}
		if (grabando && nesc < MAX_ESC && bits <= 32) {
			u64 t = AcpiOsGetTimer();
			if (nesc > 0)
				e_ms[nesc - 1] = (u32)((t - t_ultima) / 10000);
			t_ultima = t;
			e_dir[nesc] = d;
			e_val[nesc] = (u32)*v;
			e_bits[nesc] = bits;
			e_ms[nesc] = 0;
			nesc++;
		}
	}
	AcpiOsUnmapMemory((void *)m, tam);
	return AE_OK;
}

/* los registros 800h y 804h tras el _PS0: solo se leen (los pone el núcleo) */
static void privados(struct pe_uart *u)
{
	volatile u32 *m;

	if (!u->base)
		return;
	m = AcpiOsMapMemory(u->base, 0x1000);
	if (!m)
		return;
	u->privado = m[0x800 / 4];
	u->reinicio = m[0x804 / 4];
	AcpiOsUnmapMemory((void *)m, 0x1000);
}

static struct pe_uart *uart_de(ACPI_HANDLE h)
{
	ACPI_DEVICE_INFO *info;
	ACPI_BUFFER b;
	ACPI_HANDLE m;
	ACPI_STATUS e;
	struct pe_uart *u;
	int i, si = 0;

	for (i = 0; i < nua; i++)
		if (ua[i].h == h)
			return &ua[i];
	if (ACPI_FAILURE(AcpiGetObjectInfo(h, &info)))
		return NULL;
	if ((info->Valid & ACPI_VALID_HID) && es_uart(info->HardwareId.String))
		si = 1;
	if (!si || nua >= UART_MAX) {
		ACPI_FREE(info);
		return NULL;
	}
	u = &ua[nua++];
	memset(u, 0, sizeof *u);
	u->h = h;
	u->irq = 0xFFFFFFFFu;
	if (info->Valid & ACPI_VALID_UID)
		for (i = 0; info->UniqueId.String[i] >= '0' && info->UniqueId.String[i] <= '9'; i++)
			u->uid = u->uid * 10 + info->UniqueId.String[i] - '0';
	ACPI_FREE(info);
	b.Length = sizeof u->ruta;
	b.Pointer = u->ruta;
	if (ACPI_FAILURE(AcpiGetName(h, ACPI_FULL_PATHNAME, &b)))
		u->ruta[0] = 0;
	u->sta = entero(h, "_STA", 0x0F);
	if (u->sta & 1)
		AcpiWalkResources(h, METHOD_NAME__CRS, zonas, u);
	if ((u->sta & 1) && ACPI_FAILURE(e = AcpiInstallAddressSpaceHandler(h, ACPI_ADR_SPACE_SYSTEM_MEMORY, manejador_mem, NULL, NULL)))
		reg("ACPI: UART: %s: no se puede atender su memoria (%s)\n", u->ruta, AcpiFormatException(e));
	if ((u->sta & 1) && ACPI_SUCCESS(AcpiGetHandle(h, "_PS0", &m))) {
		gpio_manejador();
		grabando = 1;
		e = AcpiEvaluateObject(h, "_PS0", NULL, NULL);
		grabando = 0;
		u->ps0 = ACPI_SUCCESS(e) ? 1 : -1;
		if (ACPI_FAILURE(e))
			reg("ACPI: UART: _PS0 de %s: %s\n", u->ruta, AcpiFormatException(e));
	}
	if (u->sta & 1)
		privados(u);
	if (u->irq == 0xFFFFFFFFu)
		u->irq = 0;
	reg("ACPI: UART: %s (HSUART %u, Intel LPSS en modo ACPI), _STA %Xh: registros en %08Xh, BAR1 %08Xh, IRQ %u, DMA %u/%u; _PS0 %s; "
	    "800h = %08Xh, 804h = %Xh\n", u->ruta, u->uid, u->sta, u->base, u->base1, u->irq, u->ndma > 0 ? u->dma[0] : 0,
	    u->ndma > 1 ? u->dma[1] : 0, u->ps0 == 1 ? "hecho" : u->ps0 ? "FALLA" : "no tiene", u->privado, u->reinicio);
	return u;
}

static ACPI_STATUS una_uart(ACPI_HANDLE h, UINT32 nivel, void *ctx, void **ret)
{
	(void)nivel; (void)ctx; (void)ret;
	uart_de(h);
	return AE_OK;
}

/* ---- el Bluetooth de una UART ---- */
struct mira_bt {
	struct pe_btuart *b;
	char fuente[48];
	int uart;
};

static ACPI_STATUS de_bt(ACPI_RESOURCE *r, void *x)
{
	struct mira_bt *m = x;
	struct pe_btuart *b = m->b;
	int k;

	if (r->Type == ACPI_RESOURCE_TYPE_SERIAL_BUS && r->Data.CommonSerialBus.Type == ACPI_RESOURCE_SERIAL_TYPE_UART && !m->uart) {
		m->uart = 1;
		b->baudios = r->Data.UartSerialBus.DefaultBaudRate;
		b->paridad = r->Data.UartSerialBus.Parity == ACPI_UART_PARITY_EVEN ? 2 : r->Data.UartSerialBus.Parity == ACPI_UART_PARITY_ODD ? 1 : 0;
		b->flujo = r->Data.UartSerialBus.FlowControl == ACPI_UART_FLOW_CONTROL_HW;
		copia(m->fuente, r->Data.UartSerialBus.ResourceSource.StringPtr, sizeof m->fuente);
	} else if (r->Type == ACPI_RESOURCE_TYPE_GPIO && b->ngpio < 3 && r->Data.Gpio.PinTableLength) {
		k = b->ngpio++;
		b->pin[k] = r->Data.Gpio.PinTable[0];
		b->tipo[k] = r->Data.Gpio.ConnectionType == ACPI_RESOURCE_GPIO_TYPE_IO;
		copia(b->ctl[k], r->Data.Gpio.ResourceSource.StringPtr, sizeof b->ctl[k]);
		b->pad[k] = gpio_registro(r->Data.Gpio.ResourceSource.StringPtr, b->pin[k]);
		if (!b->tipo[k])
			b->modo = (r->Data.Gpio.Triggering == ACPI_EDGE_SENSITIVE ? 1 : 0) | (r->Data.Gpio.Polarity == ACPI_ACTIVE_LOW ? 0x100 : 0);
	}
	return AE_OK;
}

static ACPI_STATUS un_bt(ACPI_HANDLE h, UINT32 nivel, void *ctx, void **ret)
{
	ACPI_DEVICE_INFO *info;
	ACPI_HANDLE padre, hu;
	struct pe_uart *u;
	struct mira_bt m;
	struct pe_btuart *b;
	ACPI_BUFFER bf;
	char hid[16] = "";
	int k;

	(void)nivel; (void)ctx; (void)ret;
	if (ACPI_FAILURE(AcpiGetObjectInfo(h, &info)))
		return AE_OK;
	if (info->Valid & ACPI_VALID_HID)
		copia(hid, info->HardwareId.String, sizeof hid);
	ACPI_FREE(info);
	/* (los de las UART: la Realtek y los Broadcom) */
	if (strncmp(hid, "OBDA", 4) && strncmp(hid, "BCM2E", 5))
		return AE_OK;
	if (nbu >= BT_MAX)
		return AE_OK;
	b = &bu[nbu];
	memset(b, 0, sizeof *b);
	memset(&m, 0, sizeof m);
	for (k = 0; k < 3; k++)
		b->pin[k] = b->tipo[k] = 0xFFFFFFFFu;
	m.b = b;
	copia(b->hid, hid, sizeof b->hid);
	bf.Length = sizeof b->ruta;
	bf.Pointer = b->ruta;
	if (ACPI_FAILURE(AcpiGetName(h, ACPI_FULL_PATHNAME, &bf)))
		b->ruta[0] = 0;
	b->sta = entero(h, "_STA", 0x0F);
	if (!(b->sta & 1)) {
		reg("ACPI: UART: %s (%s): _STA %Xh: no está (en este equipo el Bluetooth es otro)\n", b->ruta, hid, b->sta);
		return AE_OK;
	}
	gpio_manejador();
	AcpiWalkResources(h, METHOD_NAME__CRS, de_bt, &m);
	/* su UART: la de su UartSerialBus (o la de arriba) */
	u = NULL;
	if (m.fuente[0] && ACPI_SUCCESS(AcpiGetHandle(NULL, m.fuente, &hu)))
		u = uart_de(hu);
	if (!u && ACPI_SUCCESS(AcpiGetParent(h, &padre)))
		u = uart_de(padre);
	if (!u || !m.uart) {
		reg("ACPI: UART: %s (%s): sin UartSerialBus de una UART de LPSS: no se usa\n", b->ruta, hid);
		return AE_OK;
	}
	b->uid = u->uid;
	nbu++;
	reg("ACPI: UART: %s (%s), _STA %Xh: en la HSUART %u a %u baudios, paridad %s, control de flujo %s; %d GPIO\n", b->ruta, hid, b->sta,
	    b->uid, b->baudios, b->paridad == 2 ? "par" : b->paridad ? "impar" : "ninguna", b->flujo ? "RTS/CTS" : "ninguno", b->ngpio);
	for (k = 0; k < b->ngpio; k++)
		reg("ACPI: UART:   la GPIO %d (%s): %s patilla %u (%08Xh)%s\n", k,
		    !strncmp(hid, "OBDA", 4) ? (k == 0 ? "device-wake" : k == 1 ? "enable" : "host-wake") : "-",
		    b->ctl[k], b->pin[k], b->pad[k], b->tipo[k] ? ", GpioIo" : ", GpioInt");
	return AE_OK;
}

static void uart_todas(void)
{
	static int hechas;

	if (hechas)
		return;
	hechas = 1;
	AcpiGetDevices("80860F0A", una_uart, NULL, NULL);
	AcpiGetDevices("8086228A", una_uart, NULL, NULL);
	AcpiWalkNamespace(ACPI_TYPE_DEVICE, ACPI_ROOT_OBJECT, ACPI_UINT32_MAX, un_bt, NULL, NULL, NULL);
}

/* ---- \UART.TXT ---- */
int uart_texto(char *t, int cabe)
{
	ACPI_PCI_ID pci = { 0, 0, 0, 0 };
	UINT64 a = 0, b = 0;
	int i, k;

	uart_todas();
	AcpiOsReadPciConfiguration(&pci, 0, &a, 32);
	AcpiOsReadPciConfiguration(&pci, 0x2C, &b, 32);
	k = snprintf(t, cabe, "; Hispa-Pentium: las UART de LPSS en modo ACPI y su Bluetooth, de ACPI (acpi/pentium/uart.c)\r\n"
		     "; uart=UID REGISTROS BAR1 IRQ DMA_TX DMA_RX 800h 804h RUTA; mem=DIRECCION VALOR BITS y espera=ms: lo de su _PS0;\r\n"
		     "; bt=UID _HID BAUDIOS PARIDAD(0 ninguna, 1 impar, 2 par) FLUJO DESPIERTA ENCIENDE AVISA(los PAD_VAL; 0: no) MODO RUTA\r\n"
		     "equipo=%08X %08X\r\n", (u32)a, (u32)b);
	for (i = 0; i < nua && k < cabe - 120; i++)
		if ((ua[i].sta & 1) && ua[i].base)
			k += snprintf(t + k, cabe - k, "uart=%u %08X %08X %u %u %u %08X %X %s\r\n", ua[i].uid, ua[i].base, ua[i].base1, ua[i].irq,
				      ua[i].ndma > 0 ? ua[i].dma[0] : 0, ua[i].ndma > 1 ? ua[i].dma[1] : 0, ua[i].privado, ua[i].reinicio, ua[i].ruta);
	for (i = 0; i < nesc && k < cabe - 60; i++) {
		k += snprintf(t + k, cabe - k, "mem=%08X %08X %u\r\n", e_dir[i], e_val[i], e_bits[i]);
		if (e_ms[i])
			k += snprintf(t + k, cabe - k, "espera=%u\r\n", e_ms[i]);
	}
	for (i = 0; i < nbu && k < cabe - 140; i++)
		k += snprintf(t + k, cabe - k, "bt=%u %s %u %u %u %08X %08X %08X %X %s\r\n", bu[i].uid, bu[i].hid, bu[i].baudios, bu[i].paridad,
			      bu[i].flujo, bu[i].ngpio > 0 ? bu[i].pad[0] : 0, bu[i].ngpio > 1 ? bu[i].pad[1] : 0,
			      bu[i].ngpio > 2 ? bu[i].pad[2] : 0, bu[i].modo, bu[i].ruta);
	/* (auditoría 05/12/2026) snprintf da lo que habría escrito: una línea
	 * más larga que el margen dejaba k por encima de cabe, y uart_aprende
	 * escribía en \UART.TXT lo que hubiera detrás del búfer */
	return k < cabe ? k : cabe - 1;
}

#ifndef ANFITRION
int uart_aprende(void)
{
	static char t[2048];
	int k, i, hay = 0;
	u32 m, w;

	uart_todas();
	for (i = 0; i < nua; i++)
		hay |= ua[i].sta & 1;
	if (!hay)
		return 0;
	k = uart_texto(t, sizeof t);
	m = sc(SC_ABRIR, (u32)"\\UART.TXT", 2, 0);
	if (ES_ERROR(m)) {
		reg("ACPI: UART: no se puede escribir \\UART.TXT\n");
		return 0;
	}
	w = sc(SC_ESCRIBIR_ARCHIVO, m, (u32)t, k);
	sc(SC_CERRAR, m, 0, 0);
	reg("ACPI: UART: lo aprendido, en \\UART.TXT (%u octetos: %d UART de modo ACPI, %d Bluetooth, %d escrituras en la memoria)\n", w, nua, nbu,
	    nesc);
	return w == (u32)k;
}
#endif
