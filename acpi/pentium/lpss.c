/* lpss.c - (TÁCTIL) ACPI.BIN: las I2C de LPSS en «modo ACPI» de los Atom
 * Bay Trail (80860F41) y Cherry Trail (808622C1): las del Acer One 10, que
 * no salen en el PCI. Lo que hace Linux (acpi_lpss.c, byt_i2c_setup; e
 * i2c-designware-platdrv), sin copiar su código:
 *
 *  - su _CRS: los registros (el primer Memory32Fixed, 4 K), la copia de su
 *    configuración PCI (el segundo, el «BAR1») y su interrupción; su _UID
 *    (I2C1 a I2C7), su _SEM (1: comparte el bus con la PUNIT, la del PMIC:
 *    no se toca) y SSCN y FMCN (los contadores del reloj SCL);
 *  - su _PS0 (la pone en D0 por el BAR1) y, después, los registros
 *    «privados» de LPSS, en 800h: 804h, el reinicio (se suelta con 3: la
 *    función y el APB) y 800h, el del reloj: si no es 0, el bloque va a
 *    133 MHz; si no, a 100.
 *
 * Y se APRENDE (como \SDIO.TXT): \I2C.TXT, en la unidad del sistema, con el
 * equipo, las I2C, las escrituras en las patillas de los _PS0 (sdio.c), los
 * HID sobre I2C de esas I2C (la pantalla táctil, con la patilla de su
 * GpioInt) y los demás aparatos de ellas (el acelerómetro, el medidor de la
 * batería), para el núcleo sin ACPI (castel/nucleo32/i2cacpi.cas).
 *
 * (La batería del Acer One 10) Las OperationRegion GenericSerialBus (los
 * métodos de su batería, \_SB.I2C1.BATC, leen el medidor por I2C): quien
 * las atiende, como i2c_acpi_space_handler de Linux, con una DesignWare
 * aquí mismo (escribir y, con «repeated start», leer).
 *
 * (TÁCTIL 2, lo que dijo el Acer de verdad el 28/11) \I2C.TXT lleva TODAS
 * las I2C de modo ACPI con _STA (menos la de _SEM), no solo la de la
 * pantalla: la I2C3 es la del acelerómetro (SMO8500, el Kionix KXCJ9) y la
 * I2C1 la de la batería; lo que escriben en la memoria sus _PS0 («mem=»: el
 * PSAT de su configuración PCI, que no está en su _CRS, y en la I2C1 los
 * MPC3/MPC4 de FED030B8h); el registro del descriptor HID tal cual lo da el
 * _DSM (el de la FTSC9999 es 0000h: FFFFFFFF si no lo dice) y la
 * interrupción de la pantalla (Interrupt 68, directa al IOAPIC); y
 * «bateria=»: qué órdenes del medidor (por GenericSerialBus) dan lo que
 * queda, la carga llena, el voltaje y la corriente, comparando lo que leen
 * sus _BIX y _BST con lo que contestan.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "acpi.h"
#include "accommon.h"
#include "amlcode.h"
#include "pentium.h"

static struct pe_lpss lp[LPSS_MAX];
static int nlp;
/* lo que escribieron en las patillas los _PS0 (de las I2C y de sus aparatos) */
#define MAX_ESC 48
static u32 e_dir[MAX_ESC], e_val[MAX_ESC], e_ms[MAX_ESC], e_bits[MAX_ESC];	/* e_bits: 0 una patilla; 8/16/32 la memoria */
static int nesc;
static int mem_grabando;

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

static void contadores(ACPI_HANDLE h, const char *n, u32 *v)
{
	ACPI_BUFFER b = { ACPI_ALLOCATE_BUFFER, NULL };
	ACPI_OBJECT *o;
	u32 i;

	if (ACPI_FAILURE(AcpiEvaluateObject(h, (char *)n, NULL, &b)))
		return;
	o = b.Pointer;
	if (o && o->Type == ACPI_TYPE_PACKAGE && o->Package.Count >= 2)
		for (i = 0; i < 3 && i < o->Package.Count; i++)
			if (o->Package.Elements[i].Type == ACPI_TYPE_INTEGER)
				v[i] = (u32)o->Package.Elements[i].Integer.Value;
	ACPI_FREE(b.Pointer);
}

static ACPI_STATUS zonas(ACPI_RESOURCE *r, void *x)
{
	struct pe_lpss *l = x;

	if (r->Type == ACPI_RESOURCE_TYPE_FIXED_MEMORY32) {
		if (!l->base)
			l->base = r->Data.FixedMemory32.Address;
		else if (!l->base1)
			l->base1 = r->Data.FixedMemory32.Address;
	} else if (r->Type == ACPI_RESOURCE_TYPE_MEMORY32) {
		if (!l->base)
			l->base = r->Data.Memory32.Minimum;
		else if (!l->base1)
			l->base1 = r->Data.Memory32.Minimum;
	} else if (r->Type == ACPI_RESOURCE_TYPE_EXTENDED_IRQ && r->Data.ExtendedIrq.InterruptCount && l->irq == 0xFFFFFFFFu)
		l->irq = r->Data.ExtendedIrq.Interrupts[0];
	else if (r->Type == ACPI_RESOURCE_TYPE_IRQ && r->Data.Irq.InterruptCount && l->irq == 0xFFFFFFFFu)
		l->irq = r->Data.Irq.Interrupts[0];
	return AE_OK;
}

static int es_lpss(const char *hid)
{
	return hid && (!strcmp(hid, "80860F41") || !strcmp(hid, "808622C1"));
}

/* los registros 800h y 804h (tras el _PS0): el reinicio, suelto; el reloj */
static void privados(struct pe_lpss *l)
{
	volatile u32 *m;

	if (!l->base)
		return;
	m = AcpiOsMapMemory(l->base, 0x1000);
	if (!m)
		return;
	l->privado = m[0x800 / 4];
	l->reinicio = m[0x804 / 4];
	if ((l->reinicio & 3) != 3 && !l->sem)
		m[0x804 / 4] = l->reinicio | 3;
	m[0x6C / 4] = l->sem ? m[0x6C / 4] : 0;	/* IC_ENABLE a 0, como Linux (no en la de la PUNIT) */
	AcpiOsUnmapMemory((void *)m, 0x1000);
	l->khz = l->privado ? 133000 : 100000;
}

static void apunta_escrituras(void)
{
	const u32 *d, *v, *ms;
	int n = gpio_grabado(&d, &v, &ms), i;

	for (i = 0; i < n && nesc < MAX_ESC; i++, nesc++) {
		e_dir[nesc] = d[i];
		e_val[nesc] = v[i];
		e_ms[nesc] = ms[i];
		e_bits[nesc] = 0;
	}
}

/* (TÁCTIL 2) la memoria de los aparatos de las I2C de modo ACPI (sus
 * OperationRegion SystemMemory: el PSAT de su configuración PCI, los MPC3 y
 * MPC4 de la I2C1 del Acer): lo mismo que hace ACPICA, y lo que escriben sus
 * _PS0, apuntado para el núcleo sin ACPI («mem=») */
static ACPI_STATUS manejador_mem(UINT32 f, ACPI_PHYSICAL_ADDRESS a, UINT32 bits, UINT64 *v, void *hc, void *rc)
{
	u32 d = (u32)a, pag = d & ~0xFFFu, off = d & 0xFFF, tam = off + bits / 8 > 0x1000 ? 0x2000 : 0x1000;
	volatile u8 *m;

	if ((UINT64)a + bits / 8 > 0x100000000ULL)	/* (auditoría 05/12/2026) por encima de 4 GB: no (antes, recortada) */
		return AE_BAD_ADDRESS;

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
		if (mem_grabando && nesc < MAX_ESC && bits <= 32) {
			e_dir[nesc] = d;
			e_val[nesc] = (u32)*v;
			e_ms[nesc] = 0;
			e_bits[nesc] = bits;
			nesc++;
		}
	}
	AcpiOsUnmapMemory((void *)m, tam);
	return AE_OK;
}

/* el _PS0 de un aparato de una I2C de modo ACPI (la pantalla táctil: su
 * reinicio por una patilla), con lo que escriba en las patillas apuntado */
void lpss_ps0(void *h)
{
	ACPI_HANDLE m;
	ACPI_STATUS e;

	if (ACPI_FAILURE(AcpiGetHandle(h, "_PS0", &m)))
		return;
	gpio_manejador();
	gpio_graba();
	e = AcpiEvaluateObject(h, "_PS0", NULL, NULL);
	apunta_escrituras();
	if (ACPI_FAILURE(e))
		reg("ACPI: LPSS: _PS0 de un aparato: %s\n", AcpiFormatException(e));
}

struct pe_lpss *lpss_de(void *hv)
{
	ACPI_HANDLE h = hv;
	ACPI_DEVICE_INFO *info;
	ACPI_BUFFER b;
	struct pe_lpss *l;
	ACPI_HANDLE m;
	ACPI_STATUS e;
	int i, si = 0;

	if (!h)
		return NULL;
	for (i = 0; i < nlp; i++)
		if (lp[i].h == h)
			return &lp[i];
	if (ACPI_FAILURE(AcpiGetObjectInfo(h, &info)))
		return NULL;
	if ((info->Valid & ACPI_VALID_HID) && es_lpss(info->HardwareId.String))
		si = 1;
	if (!si || nlp >= LPSS_MAX) {
		ACPI_FREE(info);
		return NULL;
	}
	l = &lp[nlp++];
	memset(l, 0, sizeof *l);
	l->h = h;
	l->irq = 0xFFFFFFFFu;
	l->uid = 0;
	if ((info->Valid & ACPI_VALID_UID))
		for (i = 0; info->UniqueId.String[i] >= '0' && info->UniqueId.String[i] <= '9'; i++)
			l->uid = l->uid * 10 + info->UniqueId.String[i] - '0';
	ACPI_FREE(info);
	b.Length = sizeof l->ruta;
	b.Pointer = l->ruta;
	if (ACPI_FAILURE(AcpiGetName(h, ACPI_FULL_PATHNAME, &b)))
		l->ruta[0] = 0;
	l->sta = entero(h, "_STA", 0x0F);
	l->sem = entero(h, "_SEM", 0);
	AcpiWalkResources(h, METHOD_NAME__CRS, zonas, l);
	contadores(h, "SSCN", l->ss);
	contadores(h, "FMCN", l->fm);
	/* (TÁCTIL 2) su memoria, por aquí (para apuntar lo que escriba su _PS0) */
	if ((l->sta & 1) && !l->sem && ACPI_FAILURE(e = AcpiInstallAddressSpaceHandler(h, ACPI_ADR_SPACE_SYSTEM_MEMORY, manejador_mem, NULL, NULL)))
		reg("ACPI: LPSS: %s: no se puede atender su memoria (%s)\n", l->ruta, AcpiFormatException(e));
	/* encenderla (y grabar lo que haga en las patillas y en la memoria) */
	if ((l->sta & 1) && ACPI_SUCCESS(AcpiGetHandle(h, "_PS0", &m))) {
		gpio_manejador();
		gpio_graba();
		mem_grabando = !l->sem;
		e = AcpiEvaluateObject(h, "_PS0", NULL, NULL);
		mem_grabando = 0;
		l->ps0 = ACPI_SUCCESS(e) ? 1 : -1;
		apunta_escrituras();
		if (ACPI_FAILURE(e))
			reg("ACPI: LPSS: _PS0 de %s: %s\n", l->ruta, AcpiFormatException(e));
	}
	if (l->sta & 1)
		privados(l);
	if (l->irq == 0xFFFFFFFFu)
		l->irq = 0;
	reg("ACPI: LPSS: %s (I2C%u, Intel LPSS en modo ACPI), _STA %Xh: registros en %08Xh, BAR1 %08Xh, IRQ %u; _PS0 %s; "
	    "800h = %08Xh (%u MHz), 804h = %Xh%s; SSCN %u/%u/%u, FMCN %u/%u/%u\n", l->ruta, l->uid, l->sta, l->base, l->base1, l->irq,
	    l->ps0 == 1 ? "hecho" : l->ps0 ? "FALLA" : "no tiene", l->privado, l->khz / 1000, l->reinicio,
	    l->sem ? "; _SEM 1: comparte el bus con la PUNIT (no se toca)" : "", l->ss[0], l->ss[1], l->ss[2], l->fm[0], l->fm[1], l->fm[2]);
	return l;
}

/* (TÁCTIL 2) todas las I2C de modo ACPI (no solo las de los HID): la del
 * acelerómetro, la de la batería... */
static ACPI_STATUS una_lpss(ACPI_HANDLE h, UINT32 nivel, void *ctx, void **ret)
{
	(void)nivel; (void)ctx; (void)ret;
	lpss_de(h);
	return AE_OK;
}

static void lpss_todas(void)
{
	static int hechas;

	if (hechas)
		return;
	hechas = 1;
	AcpiGetDevices("80860F41", una_lpss, NULL, NULL);
	AcpiGetDevices("808622C1", una_lpss, NULL, NULL);
}

/* ---- \I2C.TXT ---- */
struct texto {
	char *t;
	int k, cabe;
	const struct pe_i2chid *f;
	int n;
};

static void pon(struct texto *x, const char *fmt, ...)
{
	va_list a;
	int r;

	if (x->k >= x->cabe - 1)
		return;
	va_start(a, fmt);
	r = vsnprintf(x->t + x->k, x->cabe - x->k, fmt, a);
	va_end(a);
	if (r > 0)
		x->k += r;
	if (x->k > x->cabe - 1)
		x->k = x->cabe - 1;
}

struct serie {
	u32 esclavo, velocidad;
	char fuente[48];
};

static ACPI_STATUS de_serie(ACPI_RESOURCE *r, void *x)
{
	struct serie *s = x;

	if (r->Type == ACPI_RESOURCE_TYPE_SERIAL_BUS && r->Data.CommonSerialBus.Type == ACPI_RESOURCE_SERIAL_TYPE_I2C && !s->velocidad) {
		s->esclavo = r->Data.I2cSerialBus.SlaveAddress;
		s->velocidad = r->Data.I2cSerialBus.ConnectionSpeed;
		copia(s->fuente, r->Data.I2cSerialBus.ResourceSource.StringPtr, sizeof s->fuente);
	}
	return AE_OK;
}

/* los demás aparatos de las I2C de modo ACPI (no los HID: esos van en «hid=») */
static ACPI_STATUS un_aparato(ACPI_HANDLE h, UINT32 nivel, void *ctx, void **ret)
{
	struct texto *x = ctx;
	struct serie s;
	ACPI_DEVICE_INFO *info;
	ACPI_HANDLE hc;
	struct pe_lpss *l;
	ACPI_BUFFER b;
	char ruta[48], hid[16] = "-";
	u32 i, sta;
	int es_hid = 0;

	(void)nivel; (void)ret;
	memset(&s, 0, sizeof s);
	AcpiWalkResources(h, METHOD_NAME__CRS, de_serie, &s);
	if (!s.velocidad || !s.fuente[0] || ACPI_FAILURE(AcpiGetHandle(NULL, s.fuente, &hc)) || !(l = lpss_de(hc)))
		return AE_OK;
	if (ACPI_FAILURE(AcpiGetObjectInfo(h, &info)))
		return AE_OK;
	if (info->Valid & ACPI_VALID_HID) {
		copia(hid, info->HardwareId.String, sizeof hid);
		es_hid = !strcmp(hid, "PNP0C50") || !strcmp(hid, "ACPI0C50");
	}
	if (info->Valid & ACPI_VALID_CID)
		for (i = 0; i < info->CompatibleIdList.Count; i++)
			if (!strcmp(info->CompatibleIdList.Ids[i].String, "PNP0C50") || !strcmp(info->CompatibleIdList.Ids[i].String, "ACPI0C50"))
				es_hid = 1;
	ACPI_FREE(info);
	if (es_hid)
		return AE_OK;
	sta = entero(h, "_STA", 0x0F);
	b.Length = sizeof ruta;
	b.Pointer = ruta;
	if (ACPI_FAILURE(AcpiGetName(h, ACPI_FULL_PATHNAME, &b)))
		ruta[0] = 0;
	/* (TÁCTIL 2) en \I2C.TXT, solo los que están (el Acer declara 40 aparatos
	 * en sus I2C, casi todos con _STA 0: no cabían) */
	if (sta & 1)
		pon(x, "aparato=%u %X %u %X %s %s\r\n", l->uid, s.esclavo, s.velocidad, sta, hid, ruta);
	reg("ACPI: LPSS: en la I2C%u: %s %s, %Xh a %u Hz, _STA %Xh\n", l->uid, ruta, hid, s.esclavo, s.velocidad, sta);
	return AE_OK;
}

/* (TÁCTIL 2) la interrupción de un aparato (Interrupt: directa al IOAPIC,
 * como la de la FTSC9999 del Acer, la 68) */
static ACPI_STATUS su_irq(ACPI_RESOURCE *r, void *x)
{
	u32 *q = x;

	if (r->Type == ACPI_RESOURCE_TYPE_EXTENDED_IRQ && r->Data.ExtendedIrq.InterruptCount && *q == 0xFFFFFFFFu)
		*q = r->Data.ExtendedIrq.Interrupts[0];
	else if (r->Type == ACPI_RESOURCE_TYPE_IRQ && r->Data.Irq.InterruptCount && *q == 0xFFFFFFFFu)
		*q = r->Data.Irq.Interrupts[0];
	return AE_OK;
}

static u32 irq_de(const char *ruta)
{
	ACPI_HANDLE h;
	u32 q = 0xFFFFFFFFu;

	if (ruta[0] && ACPI_SUCCESS(AcpiGetHandle(NULL, (char *)ruta, &h)))
		AcpiWalkResources(h, METHOD_NAME__CRS, su_irq, &q);
	return q;
}

/* ---- (TÁCTIL 2) la batería por GenericSerialBus: qué orden da qué ---- */
#define MAX_GL 48
static struct {
	u32 uid, esclavo, hz, orden, valor;
} gl[MAX_GL];
static int ngl, gl_apunta;

/* una lectura de dos octetos del medidor, mientras se aprende */
static void gl_lee(u32 uid, u32 esclavo, u32 hz, u32 orden, const u8 *d)
{
	int i;

	if (!gl_apunta)
		return;
	for (i = 0; i < ngl; i++)
		if (gl[i].uid == uid && gl[i].esclavo == esclavo && gl[i].orden == orden) {
			gl[i].valor = d[0] | d[1] << 8;
			return;
		}
	if (ngl >= MAX_GL)
		return;
	gl[ngl].uid = uid;
	gl[ngl].esclavo = esclavo;
	gl[ngl].hz = hz;
	gl[ngl].orden = orden;
	gl[ngl].valor = d[0] | d[1] << 8;
	ngl++;
}

static int paquete(ACPI_HANDLE h, const char *n, u32 *v, int cabe)
{
	ACPI_BUFFER b = { ACPI_ALLOCATE_BUFFER, NULL };
	ACPI_OBJECT *o;
	int i, k = 0;

	if (ACPI_FAILURE(AcpiEvaluateObjectTyped(h, (char *)n, NULL, &b, ACPI_TYPE_PACKAGE)))
		return 0;
	o = b.Pointer;
	for (i = 0; i < (int)o->Package.Count && i < cabe; i++, k++)
		v[i] = o->Package.Elements[i].Type == ACPI_TYPE_INTEGER ? (u32)o->Package.Elements[i].Integer.Value : 0xFFFFFFFFu;
	ACPI_FREE(b.Pointer);
	return k;
}

/* la orden (de las leídas) que dio «v» (la de número más alto si «alta»;
 * no «menos»); FF si ninguna */
static u32 orden_de(u32 v, int alta, u32 menos)
{
	u32 r = 0xFF;
	int i;

	if (v == 0xFFFFFFFFu)
		return 0xFF;
	for (i = 0; i < ngl; i++)
		if (gl[i].uid == gl[0].uid && gl[i].esclavo == gl[0].esclavo && gl[i].valor == (v & 0xFFFF) && gl[i].orden != menos)
			if (r == 0xFF || (alta ? gl[i].orden > r : gl[i].orden < r))
				r = gl[i].orden;
	return r;
}

static ACPI_STATUS una_bateria(ACPI_HANDLE h, UINT32 nivel, void *ctx, void **ret)
{
	struct texto *x = ctx;
	u32 bix[21], bst[4], llena, unidad, queda, voltios, corriente = 0xFF, i;
	char ruta[48];
	ACPI_BUFFER b = { sizeof ruta, ruta };
	int n;

	(void)nivel; (void)ret;
	if (!(entero(h, "_STA", 0x1F) & 0x10))
		return AE_OK;
	ngl = 0;
	gl_apunta = 1;
	if ((n = paquete(h, "_BIX", bix, 21)) >= 4) {
		llena = bix[3];
		unidad = bix[1];
	} else if ((n = paquete(h, "_BIF", bix, 21)) >= 3) {
		unidad = bix[0];
		llena = bix[2];
	} else {
		gl_apunta = 0;
		return AE_OK;
	}
	n = paquete(h, "_BST", bst, 4);
	gl_apunta = 0;
	if (n < 4 || !ngl)
		return AE_OK;
	llena = orden_de(llena, 1, 0x100);
	queda = orden_de(bst[2], 0, llena);
	if (queda == 0xFF)
		queda = orden_de(bst[2], 0, 0x100);
	voltios = orden_de(bst[3], 0, 0x100);
	for (i = 0; i < (u32)ngl && corriente == 0xFF; i++)
		if (gl[i].uid == gl[0].uid && gl[i].esclavo == gl[0].esclavo && gl[i].orden != llena && gl[i].orden != queda &&
		    gl[i].orden != voltios && bst[1] != 0xFFFFFFFFu && bst[1] != 0 &&
		    (gl[i].valor == (bst[1] & 0xFFFF) || gl[i].valor == ((0xFFFF - bst[1]) & 0xFFFF)))
			corriente = gl[i].orden;
	if (ACPI_FAILURE(AcpiGetName(h, ACPI_FULL_PATHNAME, &b)))
		ruta[0] = 0;
	reg("ACPI: LPSS: la batería %s, por GenericSerialBus (I2C%u, %Xh, %u lecturas): lo que queda en la orden %02Xh, la carga llena en la %02Xh, "
	    "el voltaje en la %02Xh, la corriente en la %02Xh (_BST %u/%u/%u/%u)\n", ruta, gl[0].uid, gl[0].esclavo, ngl, queda, llena, voltios,
	    corriente, bst[0], bst[1], bst[2], bst[3]);
	if (queda != 0xFF && llena != 0xFF)
		pon(x, "bateria=%u %X %u %X %X %X %X %u %s\r\n", gl[0].uid, gl[0].esclavo, gl[0].hz, queda, llena, voltios, corriente,
		    unidad == 0 ? 0 : 1, ruta);
	return AE_OK;
}

int lpss_texto(char *t, int cabe, const struct pe_i2chid *f, int n)
{
	struct texto x = { t, 0, cabe, f, n };
	ACPI_PCI_ID pci = { 0, 0, 0, 0 };
	UINT64 a = 0, b = 0;
	int i;

	lpss_todas();
	AcpiOsReadPciConfiguration(&pci, 0, &a, 32);
	AcpiOsReadPciConfiguration(&pci, 0x2C, &b, 32);
	pon(&x, "; Hispa-Pentium: las I2C de LPSS en modo ACPI y lo que cuelga de ellas, de ACPI (acpi/pentium/lpss.c)\r\n"
		"; i2c=UID REGISTROS BAR1 IRQ kHz _SEM SSCN(3) FMCN(3) RUTA; hid=UID DIRECCION Hz DESCRIPTOR(FFFFFFFF: no lo dice) PATILLA MODO _HID RUTA IRQ;\r\n"
		"; aparato=UID DIRECCION Hz _STA _HID RUTA; gpio=REGISTRO VALOR 32, mem=DIRECCION VALOR BITS y espera=ms: lo que hicieron los _PS0;\r\n"
		"; bateria=UID DIRECCION Hz QUEDA LLENA VOLTIOS CORRIENTE(las ordenes; FF no se sabe) UNIDAD(0 mWh, 1 mAh) RUTA\r\n"
		"equipo=%08X %08X\r\n", (u32)a, (u32)b);
	for (i = 0; i < nlp; i++)
		if ((lp[i].sta & 1) && !lp[i].sem)
			pon(&x, "i2c=%u %08X %08X %u %u %u %u %u %u %u %u %u %s\r\n", lp[i].uid, lp[i].base, lp[i].base1, lp[i].irq, lp[i].khz,
			    lp[i].sem, lp[i].ss[0], lp[i].ss[1], lp[i].ss[2], lp[i].fm[0], lp[i].fm[1], lp[i].fm[2], lp[i].ruta);
	for (i = 0; i < nesc; i++) {
		if (e_bits[i])
			pon(&x, "mem=%08X %08X %u\r\n", e_dir[i], e_val[i], e_bits[i]);
		else
			pon(&x, "gpio=%08X %08X 32\r\n", e_dir[i], e_val[i]);
		if (e_ms[i])
			pon(&x, "espera=%u\r\n", e_ms[i]);
	}
	for (i = 0; i < n; i++)
		if (f[i].base && (f[i].sta & 1))
			pon(&x, "hid=%u %X %u %X %08X %X %s %s %d\r\n", f[i].uid, f[i].esclavo, f[i].velocidad, f[i].registro,
			    f[i].gpio_reg, f[i].gpio_modo, f[i].hid[0] ? f[i].hid : "-", f[i].ruta, (int)irq_de(f[i].ruta));
	AcpiWalkNamespace(ACPI_TYPE_DEVICE, ACPI_ROOT_OBJECT, ACPI_UINT32_MAX, un_aparato, NULL, &x, NULL);
	AcpiGetDevices("PNP0C0A", una_bateria, &x, NULL);
	return x.k;
}

#ifndef ANFITRION
int lpss_aprende(const struct pe_i2chid *f, int n)
{
	static char t[6144];
	int k, i, hay = 0;
	u32 m, w;

	lpss_todas();
	for (i = 0; i < nlp; i++)
		hay |= lp[i].sta & 1;
	if (!hay)
		return 0;
	k = lpss_texto(t, sizeof t, f, n);
	m = sc(SC_ABRIR, (u32)"\\I2C.TXT", 2, 0);
	if (ES_ERROR(m)) {
		reg("ACPI: LPSS: no se puede escribir \\I2C.TXT\n");
		return 0;
	}
	w = sc(SC_ESCRIBIR_ARCHIVO, m, (u32)t, k);
	sc(SC_CERRAR, m, 0, 0);
	reg("ACPI: LPSS: lo aprendido, en \\I2C.TXT (%u octetos: %d I2C de modo ACPI, %d escrituras en las patillas y la memoria)\n", w, nlp, nesc);
	return w == (u32)k;
}
#endif

/* ---- GenericSerialBus: una DesignWare, aquí mismo ---- */
#define IC_CON 0x00
#define IC_TAR 0x04
#define IC_DATA_CMD 0x10
#define IC_SS_HCNT 0x14
#define IC_SS_LCNT 0x18
#define IC_FS_HCNT 0x1C
#define IC_FS_LCNT 0x20
#define IC_INTR_MASK 0x30
#define IC_RAW_INTR 0x34
#define IC_CLR_INTR 0x40
#define IC_CLR_TX_ABRT 0x54
#define IC_CLR_STOP 0x60
#define IC_ENABLE 0x6C
#define IC_STATUS 0x70
#define IC_RXFLR 0x78
#define IC_ABRT_SOURCE 0x80
#define IC_ENABLE_STATUS 0x9C
#define IC_TYPE 0xFC

static u32 gsb_ok, gsb_mal;
static ACPI_CONNECTION_INFO gsb_ci;	/* (ACPICA deja aquí la conexión de cada acceso) */

#ifdef ANFITRION
/* (acpi_sim) el medidor de la batería de mentira (tests/acpi/anfitrion.c) */
int sim_i2c(u32 uid, u32 esclavo, const u8 *w, int nw, u8 *r, int nr);
static int dw_transfiere(struct pe_lpss *l, u32 esclavo, u32 hz, const u8 *w, int nw, u8 *r, int nr)
{
	(void)hz;
	return sim_i2c(l->uid, esclavo, w, nw, r, nr);
}
#else
static u32 cuenta(u32 khz, u32 ns, u32 quita)
{
	u32 v = (khz * ns + 500000) / 1000000;

	return v <= quita + 6 ? 6 : v - quita;
}

static void apaga(volatile u32 *m)
{
	int k;

	m[IC_ENABLE / 4] = 0;
	for (k = 0; k < 20000 && (m[IC_ENABLE_STATUS / 4] & 1); k++)
		;
}

/* escribe nw y, con «repeated start», lee nr: 0 bien, <0 mal */
static int dw_transfiere(struct pe_lpss *l, u32 esclavo, u32 hz, const u8 *w, int nw, u8 *r, int nr)
{
	volatile u32 *m;
	u32 tx = 0, pedidas = 0, rx = 0, total = nw + nr, raw, cmd, v, khz = l->khz ? l->khz : 100000;
	u64 t0;
	int res = -5;

	if (!l->base || l->sem || !total)
		return -6;
	m = AcpiOsMapMemory(l->base, 0x1000);
	if (!m)
		return -6;
	if (m[IC_TYPE / 4] != 0x44570140u) {
		AcpiOsUnmapMemory((void *)m, 0x1000);
		return -7;
	}
	apaga(m);
	m[IC_SS_HCNT / 4] = l->ss[0] ? l->ss[0] : cuenta(khz, 4300, 8);
	m[IC_SS_LCNT / 4] = l->ss[1] ? l->ss[1] : cuenta(khz, 5000, 1);
	m[IC_FS_HCNT / 4] = l->fm[0] ? l->fm[0] : cuenta(khz, 900, 8);
	m[IC_FS_LCNT / 4] = l->fm[1] ? l->fm[1] : cuenta(khz, 1600, 1);
	m[IC_CON / 4] = 0x01 | 0x20 | 0x40 | (hz >= 400000 ? 0x04 : 0x02);
	m[IC_TAR / 4] = esclavo & 0x3FF;
	m[IC_INTR_MASK / 4] = 0;
	(void)m[IC_CLR_INTR / 4];
	m[IC_ENABLE / 4] = 1;
	t0 = AcpiOsGetTimer();
	while (AcpiOsGetTimer() - t0 < 200000) {	/* 20 ms */
		raw = m[IC_RAW_INTR / 4];
		if (raw & 0x40) {
			v = m[IC_ABRT_SOURCE / 4];
			(void)m[IC_CLR_TX_ABRT / 4];
			res = (v & 7) ? -1 : -4;
			break;
		}
		while (tx + pedidas < total && (m[IC_STATUS / 4] & 2)) {
			if (tx < (u32)nw) {
				cmd = w[tx];
				if (tx == (u32)nw - 1 && !nr)
					cmd |= 0x200;
				tx++;
			} else {
				if (pedidas - rx >= 8)
					break;
				cmd = 0x100;
				if (!pedidas && nw)
					cmd |= 0x400;
				if (pedidas == (u32)nr - 1)
					cmd |= 0x200;
				pedidas++;
			}
			m[IC_DATA_CMD / 4] = cmd;
		}
		while (rx < (u32)nr && m[IC_RXFLR / 4])
			r[rx++] = (u8)m[IC_DATA_CMD / 4];
		if (tx + pedidas == total && rx == (u32)nr && (raw & 0x200)) {
			res = 0;
			break;
		}
	}
	(void)m[IC_CLR_STOP / 4];
	apaga(m);
	AcpiOsUnmapMemory((void *)m, 0x1000);
	return res;
}
#endif

/* el búfer de GenericSerialBus: estado, largo y los datos */
struct gsb {
	u8 estado, largo;
	u8 datos[255];
} __attribute__((packed));

static ACPI_STATUS manejador_gsb(UINT32 fn, ACPI_PHYSICAL_ADDRESS orden, UINT32 bits, UINT64 *v, void *hc, void *rc)
{
	ACPI_CONNECTION_INFO *ci = hc;
	ACPI_RESOURCE *r = NULL;
	ACPI_HANDLE h;
	struct pe_lpss *l = NULL;
	struct gsb *g = (struct gsb *)v;
	u32 tipo = fn >> 16, esclavo, hz;
	int lee = (fn & ACPI_IO_MASK) == ACPI_READ, e = -9, n;
	u8 w[260];

	(void)bits; (void)rc;
	if (!ci || !ci->Connection || ACPI_FAILURE(AcpiBufferToResource(ci->Connection, ci->Length, &r)) || !r)
		return AE_BAD_PARAMETER;
	if (r->Type != ACPI_RESOURCE_TYPE_SERIAL_BUS || r->Data.CommonSerialBus.Type != ACPI_RESOURCE_SERIAL_TYPE_I2C ||
	    !r->Data.I2cSerialBus.ResourceSource.StringPtr ||
	    ACPI_FAILURE(AcpiGetHandle(NULL, r->Data.I2cSerialBus.ResourceSource.StringPtr, &h)) || !(l = lpss_de(h))) {
		ACPI_FREE(r);
		gsb_mal++;
		return AE_BAD_PARAMETER;
	}
	esclavo = r->Data.I2cSerialBus.SlaveAddress;
	hz = r->Data.I2cSerialBus.ConnectionSpeed;
	ACPI_FREE(r);
	w[0] = (u8)orden;
	switch (tipo) {
	case AML_FIELD_ATTRIB_SEND_RECEIVE:
		e = lee ? dw_transfiere(l, esclavo, hz, NULL, 0, g->datos, 1) : dw_transfiere(l, esclavo, hz, g->datos, 1, NULL, 0);
		break;
	case AML_FIELD_ATTRIB_BYTE:
		if (lee)
			e = dw_transfiere(l, esclavo, hz, w, 1, g->datos, 1);
		else {
			w[1] = g->datos[0];
			e = dw_transfiere(l, esclavo, hz, w, 2, NULL, 0);
		}
		break;
	case AML_FIELD_ATTRIB_WORD:
		if (lee) {
			e = dw_transfiere(l, esclavo, hz, w, 1, g->datos, 2);
			if (!e)
				gl_lee(l->uid, esclavo, hz, (u32)orden, g->datos);
		} else {
			w[1] = g->datos[0];
			w[2] = g->datos[1];
			e = dw_transfiere(l, esclavo, hz, w, 3, NULL, 0);
		}
		break;
	case AML_FIELD_ATTRIB_BLOCK:
		if (lee) {
			u8 b[33];

			e = dw_transfiere(l, esclavo, hz, w, 1, b, 33);
			if (!e) {
				n = b[0] > 32 ? 32 : b[0];
				g->largo = (u8)n;
				memcpy(g->datos, b + 1, n);
			}
		} else {
			n = g->largo > 32 ? 32 : g->largo;
			w[1] = (u8)n;
			memcpy(w + 2, g->datos, n);
			e = dw_transfiere(l, esclavo, hz, w, n + 2, NULL, 0);
		}
		break;
	case AML_FIELD_ATTRIB_BYTES:
		n = ci->AccessLength ? ci->AccessLength : 1;
		if (lee) {
			e = dw_transfiere(l, esclavo, hz, w, 1, g->datos, n);
			if (!e && n == 2)
				gl_lee(l->uid, esclavo, hz, (u32)orden, g->datos);
		} else {
			memcpy(w + 1, g->datos, n);
			e = dw_transfiere(l, esclavo, hz, w, n + 1, NULL, 0);
		}
		break;
	default:
		reg("ACPI: GenericSerialBus: el protocolo %Xh no se sabe (I2C%u, %Xh)\n", tipo, l->uid, esclavo);
		gsb_mal++;
		return AE_BAD_PARAMETER;
	}
	g->estado = e ? 1 : 0;
	if (e)
		gsb_mal++;
	else
		gsb_ok++;
	if (gsb_ok + gsb_mal <= 12 || (e && gsb_mal <= 12))
		reg("ACPI: GenericSerialBus: I2C%u, %Xh, orden %02Xh, protocolo %Xh, %s: %s\n", l->uid, esclavo, (u32)orden, tipo,
		    lee ? "leer" : "escribir", e ? "FALLA" : "bien");
	return AE_OK;
}

void lpss_gsb(void)
{
	static int puesto;
	ACPI_STATUS e;

	if (puesto)
		return;
	puesto = 1;
	e = AcpiInstallAddressSpaceHandler(ACPI_ROOT_OBJECT, ACPI_ADR_SPACE_GSBUS, manejador_gsb, NULL, &gsb_ci);
	reg("ACPI: GenericSerialBus (las I2C de modo ACPI): %s\n", ACPI_SUCCESS(e) ? "se atiende" : AcpiFormatException(e));
}
