/* cliente64.h - El Bluetooth de Hispa-64 (docs/64/HISPA-64.md, sección 38):
 * lo que comparten la orden BT (bt.c) y la ventana BLUETOOTH (ventana64.c)
 * para hablar con el servicio BTD (la llamada 626) y contar lo que dice. Los
 * textos son los de Hispa-Pentium (castel/nucleo32/bt/ventana.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA64_CLIENTE64_H
#define HISPA64_CLIENTE64_H
#include <stdio.h>
#include <string.h>
#define BT_SOLO_TIPOS
#include "bt.h"
#include "bt64.h"

static struct bt_estado e;
static int hay_servicio, ocupado;

#ifdef BT_ANFITRION
/* (las pruebas de la ventana en Linux, con so_anfitrion.c) un servicio de
 * mentira: BT_FALSO=lista|teclear|comparar|vacio */
#include <stdlib.h>
static long bt_falso(long n, long a, long b, long c)
{
	const char *m = getenv("BT_FALSO") ? getenv("BT_FALSO") : "lista";
	struct bt_pedido *p = (struct bt_pedido *)a;
	static const struct { const char *n; unsigned clase; unsigned short asp; unsigned char hid, ban; signed char rssi; } f[] = {
		{ "Teclado de prueba", 0x002540, 0, 1, BL_EMPAREJADO | BL_CONECTADO | BL_VISTO, -48 },
		{ "Ratón de prueba", 0x002580, 0, 2, BL_EMPAREJADO | BL_CONECTADO, 0 },
		{ "Ratón BLE", 0, 0x03C2, 2, BL_LE | BL_HID_LE | BL_VISTO, -61 },
		{ "Mando de juegos", 0x002508, 0, 0, BL_VISTO, -70 },
		{ "Auriculares", 0x240404, 0, 0, BL_VISTO, -66 },
		{ "Teléfono", 0x5A020C, 0, 0, BL_VISTO, -75 },
	};
	unsigned i;

	if (n == SYS_BT_NUCLEO)
		return 0;
	if (n != SYS_BT_PIDE)
		return -38;
	if (p->op != BO_ESTADO) {
		*(unsigned *)b = 0;
		return 4;
	}
	memset(&e, 0, sizeof e);
	e.estado = strcmp(m, "apagado") ? BTE_ENCENDIDO : BTE_APAGADO;
	snprintf(e.adaptador, sizeof e.adaptador, "Intel 8087:0A2A (Wireless 7265/3165)");
	e.dir[0] = 0x21, e.dir[1] = 0x3F;
	if (strcmp(m, "vacio") && strcmp(m, "apagado"))
		for (i = 0; i < sizeof f / sizeof f[0]; i++) {
			struct bt_fila *g = &e.fila[e.n++];
			snprintf(g->nombre, sizeof g->nombre, "%s", f[i].n);
			g->clase = f[i].clase, g->aspecto = f[i].asp, g->hid = f[i].hid, g->banderas = f[i].ban, g->rssi = f[i].rssi;
			g->dir[0] = i + 1, g->dir[1] = 0x10 + i, g->dir[2] = 0xBE, g->dir[3] = 0xBA, g->dir[4] = 0xAD, g->dir[5] = 0xDE;
		}
	if (!strcmp(m, "teclear")) {
		e.em = EM_TECLEAR, e.codigo = 482913, e.tecleados = 2;
		snprintf(e.em_nombre, sizeof e.em_nombre, "Teclado de prueba");
	} else if (!strcmp(m, "comparar")) {
		e.em = EM_COMPARAR, e.codigo = 205517;
		snprintf(e.em_nombre, sizeof e.em_nombre, "Teléfono");
	} else
		snprintf(e.aviso, sizeof e.aviso, "Emparejado con Ratón de prueba");
	memcpy((void *)b, &e, sizeof e);
	return sizeof e;
}
#define bt_sc bt_falso
#endif

static unsigned pide(unsigned op, unsigned a, const unsigned char *dir)
{
	struct bt_pedido p;
	unsigned r = 0;
	long n;

	memset(&p, 0, sizeof p);
	p.largo = sizeof p;
	p.op = op, p.a = a;
	if (dir)
		memcpy(p.dir, dir, 6);
	n = bt_sc(SYS_BT_PIDE, (long)&p, (long)&r, 4);
	if (n < 0)
		return 0xFFFFFFFF;
	return r;
}

static int lee(void)
{
	struct bt_pedido p;
	long n;

	memset(&p, 0, sizeof p);
	p.largo = sizeof p;
	p.op = BO_ESTADO;
	n = bt_sc(SYS_BT_PIDE, (long)&p, (long)&e, sizeof e);
	hay_servicio = n == (long)sizeof e;
	ocupado = n == -16;	/* EBUSY: el servicio no ha cogido el pedido (poniendo en marcha el adaptador) */
	if (!hay_servicio) {
		memset(&e, 0, sizeof e);
		e.estado = BTE_NADA;
		if (ocupado)
			snprintf(e.aviso, sizeof e.aviso, "Poniendo en marcha el adaptador...");
	}
	return hay_servicio;
}

static const char *estado_texto(void)
{
	switch (e.estado) {
	case BTE_ENCENDIDO: return "Encendido";
	case BTE_APAGADO: return "Apagado";
	case BTE_SIN_ADAPTADOR: return "Sin adaptador Bluetooth";
	case BTE_FALLO: return "No se ha podido poner en marcha";
	}
	return ocupado ? "Ocupado: poniendo en marcha el adaptador" : "El servicio Bluetooth no está en marcha";
}

/* qué es: HID_TECLADO, HID_RATON, 3 los dos, 4 sonido, 5 teléfono, 6 ordenador, 7 mando, 0 otro */
static int clase_de(const struct bt_fila *f)
{
	unsigned mayor = (f->clase >> 8) & 0x1F, menor = (f->clase >> 2) & 0x3F;

	if (f->hid == 3 || (mayor == 5 && (menor >> 4) == 3))
		return 3;
	if (f->hid == HID_TECLADO || (mayor == 5 && (menor >> 4) == 1) || f->aspecto == 0x03C1)
		return HID_TECLADO;
	if (f->hid == HID_RATON || (mayor == 5 && (menor >> 4) == 2) || f->aspecto == 0x03C2)
		return HID_RATON;
	if ((mayor == 5 && ((menor & 0xF) == 1 || (menor & 0xF) == 2)) || f->aspecto == 0x03C3 || f->aspecto == 0x03C4)
		return 7;
	switch (mayor) {
	case 1: return 6;
	case 2: return 5;
	case 4: return 4;
	}
	return 0;
}

static const char *que_es(const struct bt_fila *f)
{
	switch (clase_de(f)) {
	case 3: return "teclado y ratón";
	case HID_TECLADO: return "teclado";
	case HID_RATON: return "ratón";
	case 7: return "mando";
	case 4: return "sonido";
	case 5: return "teléfono";
	case 6: return "ordenador";
	}
	if (((f->clase >> 8) & 0x1F) == 5)
		return "aparato de entrada";
	return f->banderas & BL_LE ? "aparato BLE" : "aparato";
}

static void como_esta(const struct bt_fila *f, char *t, int cabe)
{
	int k = 0;

	if (f->banderas & BL_LE && !f->clase)
		k = snprintf(t, cabe, "BLE%s, ", f->banderas & BL_HID_LE ? " (HID)" : "");
	t += k, cabe -= k, k = 0;
	if (f->banderas & BL_CONECTADO)
		k = snprintf(t, cabe, "emparejado, conectado");
	else if (f->banderas & BL_CONECTANDO)
		k = snprintf(t, cabe, "%s, conectando...", f->banderas & BL_EMPAREJADO ? "emparejado" : "sin emparejar");
	else if (f->banderas & BL_EMPAREJADO)
		k = snprintf(t, cabe, "emparejado, sin conectar");
	else
		k = snprintf(t, cabe, "sin emparejar");
	if (f->banderas & BL_VISTO && k < cabe - 24)
		snprintf(t + k, cabe - k, "; visto ahora (%d dBm)", f->rssi);
}

static const char *dir_texto(const unsigned char *d)
{
	static char t[2][20];
	static int k;

	k ^= 1;
	snprintf(t[k], sizeof t[k], "%02X:%02X:%02X:%02X:%02X:%02X", d[5], d[4], d[3], d[2], d[1], d[0]);
	return t[k];
}

static const char *nombre_fila(const struct bt_fila *f)
{
	static char t[64];

	if (f->nombre[0])
		return f->nombre;
	snprintf(t, sizeof t, "(sin nombre: %s)", dir_texto(f->dir));
	return t;
}
#endif
