/* usb.c - el USB por encima del controlador: enumerar cada aparato (los
 * descriptores, SET_ADDRESS, elegir la configuración y SET_CONFIGURATION),
 * los CONCENTRADORES (el LAN9514 de la Pi es uno de 5 puertos: el 1, por
 * dentro, es la red; los otros 4, los USB de la placa) y dárselo a quien lo
 * atienda: la red del LAN9514, la red CDC-ECM (la de QEMU) o el teclado. La
 * enumeración es genérica: lo que no se conoce se queda en la lista
 * (orden «usb») sin controlador.
 *
 * De dónde sale: especificación USB 2.0, capítulo 9 (los descriptores, las
 * peticiones estándar, los estados de un aparato y sus tiempos) y capítulo
 * 11 (el concentrador: su descriptor, GET_PORT_STATUS, SET/CLEAR_FEATURE
 * con PORT_POWER, PORT_RESET y los C_PORT_*, y quién traduce las
 * divididas: el concentrador de alta más cercano, «TT»).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "usb.h"

UsbAparato usb_aparatos[USB_MAX_APARATOS];
static int siguiente_dir = 1;	/* las direcciones no se reaprovechan (ver enumera) */
static int vel_raiz = -1;
static u8 __attribute__((aligned(4))) tmp[USB_CONF_MAX];

/* ---- el diario (0.0.4): sin poder depurar en la placa, que lo diga ella ---- */
#define DIARIO_MAX 6000
static char diario[DIARIO_MAX];
static int diario_n, diario_lleno;
static char ultimo[128] = "sin empezar";
static u32 cambios;
void (*usb_al_anotar)(void);

const char *usb_diario(void) { return diario; }
const char *usb_ultimo(void) { return ultimo; }
u32 usb_diario_cambios(void) { return cambios; }

void usb_anota(const char *f, ...)
{
	char b[224];
	va_list a;
	__builtin_va_start(a, f);
	formato_v(b, sizeof b, f, a);
	__builtin_va_end(a);
	serie_dice("USB: %s", b);
	int l = (int)largo(b);
	if (diario_n + l + 2 < DIARIO_MAX - 64) {
		memcpy(diario + diario_n, b, (usize)l);
		diario_n += l;
		diario[diario_n++] = '\n';
		diario[diario_n] = 0;
	} else if (!diario_lleno) {
		diario_lleno = 1;
		diario_n += formato(diario + diario_n, DIARIO_MAX - diario_n, "(el diario está lleno: lo demás, por la serie)\n");
	}
	formato(ultimo, sizeof ultimo, "%s", b);
	cambios++;
	if (usb_al_anotar)
		usb_al_anotar();
}

const char *usb_velocidad(int v)
{
	return v == USB_ALTA ? "alta (480 Mbit/s)" : v == USB_COMPLETA ? "completa (12 Mbit/s)" :
	       v == USB_BAJA ? "baja (1,5 Mbit/s)" : "?";
}

int usb_control(UsbAparato *ap, u8 tipo, u8 peticion, u16 valor, u16 indice,
		u16 largo, void *datos)
{
	int r = USB_FALLO;
	for (int i = 0; i < 3; i++) {
		r = dwc2_control(ap, tipo, peticion, valor, indice, largo, datos);
		if (r >= 0 || r == USB_ATASCO)
			break;
		espera_us(5000);
	}
	return r;
}

static int lee_desc(UsbAparato *ap, int tipo, int indice, int idioma, void *b, int largo)
{
	return usb_control(ap, 0x80, 6, (u16)((tipo << 8) | indice), (u16)idioma, (u16)largo, b);
}

int usb_pon_interfaz(UsbAparato *ap, int interfaz, int variante)
{
	return usb_control(ap, 0x01, 11, (u16)variante, (u16)interfaz, 0, 0);
}

/* un descriptor de texto (UTF-16LE) pasado a UTF-8 */
int usb_texto(UsbAparato *ap, int indice, char *b, int n)
{
	u8 d[128];
	b[0] = 0;
	if (!indice || n < 2)
		return 0;
	int idioma = 0x0409;
	if (lee_desc(ap, 3, 0, 0, d, 4) >= 4)
		idioma = d[2] | (d[3] << 8);
	int r = lee_desc(ap, 3, indice, idioma, d, sizeof d);
	if (r < 2)
		return 0;
	int l = d[0] < r ? d[0] : r, k = 0;
	for (int i = 2; i + 1 < l; i += 2) {
		u32 u = d[i] | (d[i + 1] << 8);
		if (u < 0x80) {
			if (k + 1 >= n) break;
			b[k++] = u >= 0x20 ? (char)u : '?';
		} else if (u < 0x800) {
			if (k + 2 >= n) break;
			b[k++] = (char)(0xC0 | (u >> 6));
			b[k++] = (char)(0x80 | (u & 63));
		} else {
			if (k + 3 >= n) break;
			b[k++] = (char)(0xE0 | (u >> 12));
			b[k++] = (char)(0x80 | ((u >> 6) & 63));
			b[k++] = (char)(0x80 | (u & 63));
		}
	}
	b[k] = 0;
	while (k > 0 && b[k - 1] == ' ')
		b[--k] = 0;
	return k;
}

/* ¿hay en esta configuración algo que se sepa atender? (para elegirla) */
static int sirve(UsbAparato *ap)
{
	if (ap->clase == 9 || (ap->vid == 0x0424 && (ap->pid == 0xEC00 || ap->pid == 0x9500 ||
						      ap->pid == 0x9E00)))
		return 1;
	int pos = 0;
	const u8 *d;
	while ((d = usb_descriptor(ap, &pos, 4)))
		if (d[0] >= 9 && ((d[5] == 9) || (d[5] == 2 && d[6] == 6) ||
				  (d[5] == 3 && d[6] == 1 && d[7] == 1)))
			return 1;
	return 0;
}

static int lee_conf(UsbAparato *ap, int i)
{
	if (lee_desc(ap, 2, i, 0, tmp, 9) < 9)
		return 0;
	int total = tmp[2] | (tmp[3] << 8);
	if (total > USB_CONF_MAX)
		total = USB_CONF_MAX;
	int r = lee_desc(ap, 2, i, 0, tmp, total);
	if (r < 9)
		return 0;
	memcpy(ap->conf, tmp, (usize)r);
	ap->conf_largo = (u16)r;
	return 1;
}

static void hub_inicia(UsbAparato *ap);

static UsbAparato *nuevo(void)
{
	for (int i = 0; i < USB_MAX_APARATOS; i++)
		if (!usb_aparatos[i].usado) {
			memset(&usb_aparatos[i], 0, sizeof usb_aparatos[i]);
			usb_aparatos[i].usado = 1;
			return &usb_aparatos[i];
		}
	return 0;
}

/* Solo en los núcleos de QEMU (CLAVES_PRUEBAS; hispa.h lo exige): aparatos
 * que fallan como no falla ninguno de QEMU, para las pruebas de U-1 y U-2
 * (sección 17 de pruebas_qemu.py). Detrás de un concentrador: el del puerto 1
 * dice un paquete de 0 en el extremo 0 (U-2), el del 2 no acepta
 * SET_CONFIGURATION (U-1), y las direcciones empiezan en la 125 para que el
 * 4.º aparato se quede sin ninguna (U-1: tampoco ocupa sitio). */
#ifdef PRUEBA_USB_FALLOS
MARCA_NO_PLACA(marca_prueba_usb_fallos, "PRUEBA_USB_FALLOS");
#define PRIMERA_DIR 125
#define FALLO_MPS0(padre, puerto)    ((padre) && (puerto) == 1)
#define FALLO_SET_CONF(padre, puerto) ((padre) && (puerto) == 2)
#else
#define PRIMERA_DIR 1
#define FALLO_MPS0(padre, puerto)    0
#define FALLO_SET_CONF(padre, puerto) 0
#endif

static int enumera(int padre, int puerto, int vel, int tt_hub, int tt_puerto, int prof)
{
	/* U-1 (0.0.8): sin dirección o sin hueco, no se coge nada. (Antes se
	 * cogía el hueco y, si ya no quedaban direcciones, se volvía con él
	 * puesto: un aparato «0000:0000» fantasma por cada uno que se
	 * enchufaba, hasta llenar los 16.) */
	if (siguiente_dir > 127) {
		usb_anota("el aparato del %s %d no se atiende: ya se han dado las 127 direcciones USB (desenchufar y enchufar no las devuelve; hay que reiniciar)",
			  padre ? "puerto de concentrador" : "puerto raíz", puerto);
		return 0;
	}
	UsbAparato *ap = nuevo();
	if (!ap) {
		usb_anota("el aparato del %s %d no se atiende: no caben más de %d aparatos",
			  padre ? "puerto de concentrador" : "puerto raíz", puerto, USB_MAX_APARATOS);
		return 0;
	}
	ap->padre = padre;
	ap->puerto = puerto;
	ap->vel = vel;
	ap->tt_hub = tt_hub;
	ap->tt_puerto = tt_puerto;
	ap->profundidad = prof;
	/* el paquete del extremo 0 antes de saberlo: en alta velocidad es
	 * siempre 64 (USB 2.0, 5.5.3); en las otras, 8 como poco */
	ap->mps0 = vel == USB_ALTA ? 64 : 8;
	ap->controlador = "ninguno (aún)";
	u8 d[18];
	int r = USB_FALLO;
	memset(d, 0, sizeof d);
	/* hasta 3 veces: si no contesta o si lo llegado no es un descriptor de
	 * aparato (la 0.0.3 solo repetía si llegaban menos de 8 octetos) */
	for (int i = 0; i < 3 && (r < 8 || d[1] != 1); i++) {
		r = lee_desc(ap, 1, 0, 0, d, 8);
		if (r < 8 || d[1] != 1)
			espera_us(20000);
	}
	if (r < 8 || d[1] != 1) {
		usb_anota("el aparato del %s %d NO CONTESTA al primer descriptor (%d; %02x %02x %02x %02x %02x %02x %02x %02x)",
			  padre ? "puerto de concentrador" : "puerto raíz", puerto, r,
			  d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]);
		ap->usado = 0;
		return 0;
	}
	if (FALLO_MPS0(padre, puerto))
		d[7] = 0;
	/* U-2 (0.0.7): solo 8, 16, 32 o 64; si dice otra cosa, lo seguro */
	int raro;
	ap->mps0 = (u16)usb_mps0(d[7], vel, &raro);
	if (raro)
		usb_anota("el aparato del %s %d dice un paquete de %d en el extremo 0 (no vale): se usa %d",
			  padre ? "puerto de concentrador" : "puerto raíz", puerto, d[7], ap->mps0);
	int dir = siguiente_dir++;
	if (usb_control(ap, 0x00, 5, (u16)dir, 0, 0, 0) < 0) {
		usb_anota("SET_ADDRESS %d NO VA (%s %d)", dir, padre ? "puerto de concentrador" : "puerto raíz", puerto);
		ap->usado = 0;
		return 0;
	}
	espera_us(10000);		/* USB 2.0, 9.2.6.3: 2 ms como poco */
	ap->dir = dir;
	if (lee_desc(ap, 1, 0, 0, d, 18) < 18) {
		usb_anota("el aparato %d NO DA su descriptor entero", dir);
		ap->usado = 0;
		return 0;
	}
	ap->version = (u16)(d[2] | (d[3] << 8));
	ap->clase = d[4];
	ap->subclase = d[5];
	ap->protocolo = d[6];
	ap->vid = (u16)(d[8] | (d[9] << 8));
	ap->pid = (u16)(d[10] | (d[11] << 8));
	ap->nconf = d[17];
	usb_texto(ap, d[15], ap->producto, sizeof ap->producto);

	/* la configuración: la primera que tenga algo que se sepa atender
	 * (usb-net de QEMU trae RNDIS en la 1 y ECM en la 2) */
	int elegida = -1;
	for (int i = 0; i < ap->nconf && i < 4; i++)
		if (lee_conf(ap, i) && sirve(ap)) {
			elegida = i;
			break;
		}
	/* U-1 (0.0.7): si no da su configuración o no se deja configurar, NO se
	 * queda apuntado (ocupaba uno de los 16 huecos y salía en la lista como
	 * bueno): se libera el hueco y se dice */
	if (elegida < 0 && !lee_conf(ap, 0)) {
		usb_anota("el aparato %d (%04x:%04x) NO DA su configuración: no se ha podido configurar", dir, ap->vid, ap->pid);
		ap->usado = 0;
		return 0;
	}
	ap->conf_valor = ap->conf[5];
	if (usb_control(ap, 0x00, 9, ap->conf_valor, 0, 0, 0) < 0 || FALLO_SET_CONF(padre, puerto)) {
		usb_anota("SET_CONFIGURATION %d NO VA en el aparato %d (%04x:%04x): no se ha podido configurar", ap->conf_valor, dir, ap->vid, ap->pid);
		ap->usado = 0;
		return 0;
	}
	usb_anota("aparato %d (%s %d): %04x:%04x, %s, clase %02x, conf. %d de %d%s%s%s",
		  dir, padre ? "puerto del concentrador" : "puerto raíz", puerto, ap->vid, ap->pid,
		  usb_velocidad(vel), ap->clase, ap->conf_valor, ap->nconf, ap->producto[0] ? " «" : "",
		  ap->producto, ap->producto[0] ? "»" : "");

	int es_hub = ap->clase == 9;
	if (!es_hub) {
		int pos = 0;
		const u8 *it = usb_descriptor(ap, &pos, 4);
		es_hub = it && it[5] == 9;
	}
	if (es_hub) {
		if (prof < 5)
			hub_inicia(ap);
	} else if (lan9514_prueba(ap) || cdcecm_prueba(ap) || teclado_prueba(ap)) {
		/* ya tiene quien lo atienda */
	}
	return 1;
}

/* ---- los concentradores (USB 2.0, capítulo 11) ---- */

#define C_CONEXION 16
#define C_RESET    20
#define F_RESET    4
#define F_POWER    8

static int hub_estado(UsbAparato *ap, int p, u16 *st, u16 *cambio)
{
	u8 b[4];
	if (usb_control(ap, 0xA3, 0, 0, (u16)p, 4, b) < 4)
		return 0;
	*st = (u16)(b[0] | (b[1] << 8));
	*cambio = (u16)(b[2] | (b[3] << 8));
	return 1;
}

static UsbAparato *en_puerto(UsbAparato *hub, int p)
{
	for (int i = 0; i < USB_MAX_APARATOS; i++)
		if (usb_aparatos[i].usado && usb_aparatos[i].padre == hub->dir && usb_aparatos[i].puerto == p)
			return &usb_aparatos[i];
	return 0;
}

static void hub_puerto(UsbAparato *ap, int p)
{
	u16 st, ch;
	if (!hub_estado(ap, p, &st, &ch) || !(st & 1))
		return;
	usb_control(ap, 0x23, 1, C_CONEXION, (u16)p, 0, 0);
	if (en_puerto(ap, p))
		return;
	espera_us(100000);		/* que se asiente (USB 2.0, 7.1.7.3) */
	usb_control(ap, 0x23, 3, F_RESET, (u16)p, 0, 0);
	int ok = 0;
	for (int i = 0; i < 50; i++) {
		espera_us(10000);
		if (!hub_estado(ap, p, &st, &ch))
			break;
		if ((ch & (1 << 4)) || (!(st & (1 << 4)) && (st & 2))) {
			ok = 1;
			break;
		}
	}
	usb_control(ap, 0x23, 1, C_RESET, (u16)p, 0, 0);
	if (!ok || !hub_estado(ap, p, &st, &ch) || !(st & 2)) {
		usb_anota("el puerto %d del concentrador %d NO SE HABILITA (estado %04x, cambios %04x)", p, ap->dir, st, ch);
		return;
	}
	int vel = (st & (1 << 9)) ? USB_BAJA : (st & (1 << 10)) ? USB_ALTA : USB_COMPLETA;
	espera_us(20000);		/* tras el reinicio (USB 2.0, 7.1.7.5) */
	int tt_hub = ap->tt_hub, tt_p = ap->tt_puerto;
	if (ap->vel == USB_ALTA && vel != USB_ALTA) {
		tt_hub = ap->dir;	/* este concentrador traduce */
		tt_p = p;
	}
	enumera(ap->dir, p, vel, tt_hub, tt_p, ap->profundidad + 1);
}

static void hub_inicia(UsbAparato *ap)
{
	u8 h[16];
	int r = usb_control(ap, 0xA0, 6, 0x2900, 0, 9, h);
	if (r < 7) {
		usb_anota("el concentrador %d NO DA su descriptor (%d)", ap->dir, r);
		return;
	}
	int n = h[2] > 15 ? 15 : h[2];
	ap->es_hub = 1;
	ap->hub_puertos = n;
	ap->controlador = "concentrador";
	for (int p = 1; p <= n; p++)
		usb_control(ap, 0x23, 3, F_POWER, (u16)p, 0, 0);
	espera_us((u32)h[5] * 2000 + 100000);
	/* qué puertos tienen algo, al diario (el 1 del LAN9514 es la red) */
	char con[40];
	int k = 0;
	con[0] = 0;
	for (int p = 1; p <= n; p++) {
		u16 st, ch;
		if (hub_estado(ap, p, &st, &ch) && (st & 1))
			k += formato(con + k, (int)sizeof con - k, " %d", p);
	}
	usb_anota("el aparato %d es un concentrador de %d puertos; con algo:%s", ap->dir, n, k ? con : " ninguno");
	for (int p = 1; p <= n; p++)
		hub_puerto(ap, p);
}

static void olvida(int dir)
{
	for (int i = 0; i < USB_MAX_APARATOS; i++) {
		UsbAparato *a = &usb_aparatos[i];
		if (a->usado && a->dir == dir) {
			int era_hub = a->es_hub;
			usb_anota("se ha quitado el aparato %d (%04x:%04x)", a->dir, a->vid, a->pid);
			a->usado = 0;
			if (era_hub)
				for (int j = 0; j < USB_MAX_APARATOS; j++)
					if (usb_aparatos[j].usado && usb_aparatos[j].padre == dir)
						olvida(usb_aparatos[j].dir);
		}
	}
}

/* cada segundo: lo que se enchufa o se quita en los concentradores */
void usb_vigila(void)
{
	for (int i = 0; i < USB_MAX_APARATOS; i++) {
		UsbAparato *ap = &usb_aparatos[i];
		if (!ap->usado || !ap->es_hub)
			continue;
		for (int p = 1; p <= ap->hub_puertos; p++) {
			u16 st, ch;
			if (!hub_estado(ap, p, &st, &ch) || !(ch & 1))
				continue;
			usb_control(ap, 0x23, 1, C_CONEXION, (u16)p, 0, 0);
			UsbAparato *h = en_puerto(ap, p);
			if (!(st & 1) && h)
				olvida(h->dir);
			else if ((st & 1) && !h)
				hub_puerto(ap, p);
		}
	}
}

int usb_cuantos(void)
{
	int k = 0;
	for (int i = 0; i < USB_MAX_APARATOS; i++)
		k += usb_aparatos[i].usado;
	return k;
}

/* Todo: el controlador, el puerto raíz y el árbol. Se prueban las variantes
 * de la puesta en marcha del DWC2 (dwc2.c) hasta que el aparato del puerto
 * raíz conteste (en la Pi 3B, el concentrador del LAN9514). */
int usb_inicia(void)
{
	int n = dwc2_variantes();
	for (int v = 0; v < n; v++) {
		memset(usb_aparatos, 0, sizeof usb_aparatos);
		siguiente_dir = PRIMERA_DIR;
		if (!dwc2_inicia(v)) {
			usb_anota("NO ARRANCA: %s", dwc2_estado());
			if (!dwc2_version() || !dwc2_canales())
				break;		/* ni encendido ni núcleo: no hay más que probar */
			continue;
		}
		vel_raiz = dwc2_puerto();
		if (vel_raiz < 0) {
			/* sin conexión o sin habilitarse: eso es cosa del PHY, no
			 * del DMA; solo se repite con el PHY puesto de otra forma */
			while (v + 1 < n && dwc2_variante_phy(v + 1) == dwc2_variante_phy(v))
				v++;
			if (v + 1 < n && dwc2_variante_phy(v + 1) == 1 && v > 0)
				break;		/* las dos formas ya están probadas */
			continue;
		}
		if (enumera(0, 1, vel_raiz, 0, 0, 0)) {
			usb_anota("en marcha con el intento %s: %d aparatos, %u fallos de control", dwc2_variante(),
				  usb_cuantos(), dwc2_fallos_control());
			return usb_cuantos();
		}
	}
	if (dwc2_fallos_control() > 8)
		usb_anota("(%u fallos de control en total; solo se apuntan los 8 primeros)", dwc2_fallos_control());
	usb_anota("EL USB NO VA: %s", vel_raiz < 0 ? dwc2_estado() : "el aparato del puerto raíz no contesta");
	return 0;
}

/* una línea para la pantalla: lo que hay, o dónde se quedó */
void usb_resumen(char *b, int n)
{
	int k = usb_cuantos();
	if (!k) {
		formato(b, n, "NO VA: %s", usb_ultimo());
		return;
	}
	int l = formato(b, n, "DWC2 %x.%03x (%s), %d:", (dwc2_version() >> 12) & 15, dwc2_version() & 0xFFF,
			dwc2_variante(), k);
	for (int i = 0; i < USB_MAX_APARATOS && l < n - 12; i++)
		if (usb_aparatos[i].usado)
			l += formato(b + l, n - l, " %04x:%04x", usb_aparatos[i].vid, usb_aparatos[i].pid);
}

void usb_lista(void)
{
	u32 r[8];
	dwc2_registros(r);
	con_dice("Controlador USB: DWC2 (Synopsys), %s (intento %s); %d canales; %u errores de línea, %u fallos de control.",
		 dwc2_estado(), dwc2_variante(), dwc2_canales(), dwc2_errores(), dwc2_fallos_control());
	con_dice("Registros ahora: GSNPSID %08x GUSBCFG %08x GAHBCFG %08x GINTSTS %08x", r[0], r[1], r[2], r[3]);
	con_dice("                 HCFG %08x HFNUM %08x HPRT %08x GOTGCTL %08x", r[4], r[5], r[6], r[7]);
	con_dice("El diario de la puesta en marcha:");
	const char *p = diario;
	while (*p) {
		char l[232];
		int k = 0;
		while (*p && *p != '\n' && k < (int)sizeof l - 1)
			l[k++] = *p++;
		l[k] = 0;
		while (*p && *p != '\n')
			p++;
		if (*p == '\n')
			p++;
		con_dice("  %s", l);
	}
	if (!usb_cuantos()) {
		con_dice("No hay aparatos USB.");
		return;
	}
	con_dice("Aparatos:");
	for (int i = 0; i < USB_MAX_APARATOS; i++) {
		UsbAparato *a = &usb_aparatos[i];
		if (!a->usado)
			continue;
		char donde[48];
		if (a->padre)
			formato(donde, sizeof donde, "puerto %d del %d", a->puerto, a->padre);
		else
			formato(donde, sizeof donde, "puerto raíz");
		con_dice("  %2d  %04x:%04x  %-20s %-17s %s", a->dir, a->vid, a->pid,
			 usb_velocidad(a->vel), donde, a->controlador);
		if (a->producto[0] || a->tt_hub)
			con_dice("              %s%s%s%s", a->producto[0] ? "«" : "", a->producto,
				 a->producto[0] ? "»" : "", a->tt_hub ? " (por divididas)" : "");
	}
}
