/* usbpura.c - lo del USB que no toca el hierro (se prueba en el anfitrión):
 * recorrer los descriptores de una configuración, sacar un extremo y decir
 * si un tamaño de paquete vale (0.0.7: U-2, CE-1 y TE-1 de la auditoría).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "usb.h"

/* U-2: el paquete del extremo 0 (bMaxPacketSize0) solo puede ser 8, 16, 32 o
 * 64 (USB 2.0, 9.6.1); en alta velocidad, 64. Si el aparato dice otra cosa
 * (255, 9, 0…), se usa lo seguro: 64 en alta y 8 en las demás. */
int usb_mps0(int dicho, int vel, int *raro)
{
	int vale = dicho == 8 || dicho == 16 || dicho == 32 || dicho == 64;
	if (vel == USB_ALTA && dicho != 64)
		vale = 0;
	if (vel == USB_BAJA && dicho != 8)
		vale = 0;
	if (raro)
		*raro = !vale;
	if (vale)
		return dicho;
	return vel == USB_ALTA ? 64 : 8;
}

/* CE-1/TE-1: el paquete de un extremo, de 8 a 1024 en alta velocidad y de 8
 * a 64 en completa y baja (no se usan extremos isócronos).
 * OJO (A-5 de la auditoría): hay extremos de interrupción legítimos de menos
 * de 8 (los ratones de baja velocidad dan de 3 a 7). Hoy solo se usan
 * teclados y tarjetas de red; el día que haya ratón, este mínimo tiene que
 * bajar a 1 para los extremos de interrupción (0 sigue sin valer). */
int usb_mps_vale(int mps, int vel)
{
	if (mps < 8)
		return 0;
	return mps <= (vel == USB_ALTA ? 1024 : 64);
}

const u8 *usb_descriptor(UsbAparato *ap, int *pos, int tipo)
{
	int p = *pos;
	while (p + 2 <= ap->conf_largo) {
		const u8 *d = ap->conf + p;
		if (d[0] < 2 || p + d[0] > ap->conf_largo)
			return 0;
		p += d[0];
		if (tipo < 0 || d[1] == tipo) {
			*pos = p;
			return d;
		}
	}
	*pos = p;
	return 0;
}

/* el extremo de la interfaz y variante pedidas, del tipo y sentido pedidos */
int usb_extremo(UsbAparato *ap, int interfaz, int variante, int tipo, int entrada, UsbExtremo *ex)
{
	int pos = 0, dentro = 0;
	const u8 *d;
	while ((d = usb_descriptor(ap, &pos, -1))) {
		if (d[1] == 4 && d[0] >= 9)
			dentro = d[2] == interfaz && d[3] == variante;
		else if (d[1] == 5 && d[0] >= 7 && dentro) {
			int ent = (d[2] & 0x80) != 0;
			if ((d[3] & 3) == tipo && ent == entrada) {
				memset(ex, 0, sizeof *ex);
				ex->ap = ap;
				ex->num = d[2] & 15;
				ex->entrada = (u8)ent;
				ex->tipo = (u8)tipo;
				ex->mps = (u16)((d[4] | (d[5] << 8)) & 0x7FF);
				ex->intervalo = d[6];
				ex->pid = 0;
				/* CE-1 y TE-1 (0.0.7): el paquete sale del descriptor
				 * del aparato; con 0 se dividiría por cero (en AArch64
				 * da 0 sin avisar: la tarjeta no recibiría nada) y con
				 * uno imposible se harían paquetes raros. Si no vale,
				 * «no hay extremo», y quien lo pide lo dice. */
				if (!usb_mps_vale(ex->mps, ap->vel)) {
					memset(ex, 0, sizeof *ex);
					return 0;
				}
				return 1;
			}
		}
	}
	return 0;
}

