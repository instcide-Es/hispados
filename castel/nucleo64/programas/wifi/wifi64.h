/* wifi64.h - El Wi-Fi de Hispa-64 (docs/64/HISPA-64.md, sección 30): la
 * llamada 610 del núcleo (castel/nucleo64/wlan64.cas) y lo que se dicen el
 * servicio (WIFID, servicio64.c) y los programas que le piden cosas (la
 * orden WIFI, la ventana del Wi-Fi de VENTANAS). Los números de las órdenes
 * y lo que contestan son los de Hispa-Pentium (castel/nucleo32/wifi/wifi.h).
 * No depende de ninguna biblioteca (lo usan el servicio, que va sin ella, y
 * los programas de musl).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA64_WIFI64_H
#define HISPA64_WIFI64_H

#define SYS_HISPA_WIFI 610
/* las operaciones de la llamada 610 (wlan64.cas: hispa_wifi) */
#define HW_APUNTA 1		/* soy el servicio */
#define HW_PCI_LEE 2		/* bus, dispositivo << 3 | función, registro -> el valor */
#define HW_PCI_PON 3		/* registro, valor (del aparato tomado) */
#define HW_TOMA 4		/* bus, dispositivo << 3 | función, 1 = el «edu» de QEMU (pruebas) */
#define HW_MAPEA 5		/* física, octetos -> dirección (solo sus BAR) */
#define HW_DMA 6		/* puntero a la física -> dirección (4 MB) */
#define HW_ALTA 7		/* puntero a la MAC, puntero al nombre -> wlan0 */
#define HW_ENLACE 8		/* 0/1, Mbit/s, dBm */
#define HW_ENTREGA 9		/* trama (Ethernet II), octetos */
#define HW_RECOGE 10		/* búfer, cabe -> octetos (0: nada) */
#define HW_ESPERA 11		/* ns -> bit 0 hay tramas, bit 1 hay un pedido */
#define HW_PED_LEE 12		/* búfer, cabe -> octetos */
#define HW_PED_CONTESTA 13	/* búfer, octetos, lo que se devuelve */
#define HW_PIDE 14		/* (los programas) pedido, octetos, respuesta, cabe -> octetos */
#define HW_NUCLEO 15		/* (los programas) puntero a 8 de 64 bits: servicio, wlan0, enlace, señal, tx, rx, tiradas, veces */
#define HW_DMA_TAM (4u * 1024 * 1024)

/* ---- los pedidos: struct w_pedido y detrás los octetos ---- */
struct w_pedido {
	unsigned op, largo;		/* WO_...; los octetos de detrás */
	unsigned cab[6];
};

#define WO_ESTADO 1		/* -> struct w_estado_ui */
#define WO_BUSCAR 2		/* buscar redes (unos 2 s) */
#define WO_REDES 3		/* -> struct w_red_ui[]; devuelve cuántas */
#define WO_CONECTAR 4		/* los octetos: el nombre (cab[0] octetos) y detrás la contraseña (cab[1]);
				   cab[2]: bit 0, conectar sola; bit 1, no recordarla; bits 8-15, la seguridad + 1
				   (0: la que haya) -> W_R_... */
#define WO_DESCONECTAR 5
#define WO_OLVIDAR 6		/* los octetos: el nombre */
#define WO_REGISTRO 7		/* -> lo último que ha apuntado (texto UTF-8) */
#define WO_AUTO 8		/* los octetos: el nombre; cab[0] = 1/0: conectar sola */
#define WO_SIMCORTE 9		/* (pruebas, con la radio simulada) cab[0] s sin punto de acceso; cab[1] 1: DHCP da otra IP */
#define WO_RECORDADAS 10	/* -> struct w_red_ui[] de las redes recordadas (sin señal) */

/* lo que contesta WO_CONECTAR */
#define W_R_BIEN 0
#define W_R_FALTA_CLAVE 1	/* es WPA2 y no se sabe su contraseña */
#define W_R_NO_ADMITIDA 2	/* WEP, WPA (TKIP), WPA2-Empresa, WPA3... */
#define W_R_NO_SE_VE 3		/* no está en la lista */
#define W_R_SIN_RADIO 4
#define W_R_CLAVE_CORTA 5	/* WPA2: de 8 a 63 letras */
#define W_R_GEMELA 6		/* abierta con el nombre de una WPA2 recordada: puede ser falsa; no se usa */

/* los estados (los de wifi/nucleo/nucleo.h) */
#define WE_PARADO 0
#define WE_BUSCANDO 1
#define WE_AUTENTICANDO 2
#define WE_ASOCIANDO 3
#define WE_CLAVES 4
#define WE_CONECTADO 5
/* la seguridad */
#define WS_ABIERTA 0
#define WS_WEP 1
#define WS_WPA 2
#define WS_WPA2 3
#define WS_OTRA 4
#define WS_WPA2_TKIP 5

/* WO_ESTADO (todo de 4 en 4, como en Hispa-Pentium; los textos en UTF-8) */
struct w_estado_ui {
	unsigned estado, fallo, canal;
	int senal;			/* dBm */
	unsigned seguridad, barriendo, nredes, calculando, autom, radio;
	unsigned tx, rx, reconexiones;
	unsigned ssid_n;
	unsigned char ssid[36];
	unsigned char mac[8];
	char tarjeta[64];
	char aviso[160];		/* lo último que hay que decirle a quien mira */
};
/* WO_REDES */
#define WR_RECORDADA 1
#define WR_AUTO 2
#define WR_CONECTADA 4
struct w_red_ui {
	unsigned canal;
	int senal;
	unsigned seguridad, marcas, ssid_n;
	unsigned char ssid[36];
	unsigned char bssid[8];
};

/* ---- para los programas (con o sin biblioteca) ---- */
static inline long hw_610(long op, long a, long b, long c, long d)
{
	long r;
	register long r10 __asm__("r10") = c;
	register long r8 __asm__("r8") = d;

	__asm__ __volatile__("syscall" : "=a"(r) : "a"((long)SYS_HISPA_WIFI), "D"(op), "S"(a), "d"(b), "r"(r10), "r"(r8)
			     : "rcx", "r11", "memory");
	return r;
}

/* un pedido al servicio: lo que devuelve el servicio (>= 0) o el error (< 0:
 * -19 ENODEV, no hay servicio; -110, no contesta). Lo que contesta, en
 * resp (como mucho cabe octetos); *n, cuántos */
static inline long hw_pide(unsigned op, const unsigned *cab, int ncab, const void *datos, unsigned largo,
			   void *resp, unsigned cabe, unsigned *n)
{
	static unsigned char b[sizeof(struct w_pedido) + 4096];
	static unsigned char r[8192 + 16];
	struct w_pedido *p = (struct w_pedido *)b;
	unsigned i;
	long x;

	if (largo > 4096)
		return -22;
	for (i = 0; i < sizeof b && i < sizeof(struct w_pedido); i++)
		b[i] = 0;
	p->op = op;
	p->largo = largo;
	for (i = 0; i < (unsigned)ncab && i < 6; i++)
		p->cab[i] = cab[i];
	for (i = 0; i < largo; i++)
		b[sizeof(struct w_pedido) + i] = ((const unsigned char *)datos)[i];
	x = hw_610(HW_PIDE, (long)b, sizeof(struct w_pedido) + largo, (long)r, sizeof r);
	if (n)
		*n = 0;
	if (x < 0)
		return x;
	/* la respuesta: 8 octetos (lo que devuelve, en 64 bits) y los datos */
	if (x < 8)
		return -5;
	{
		long v = 0;
		unsigned k = (unsigned)x - 8;
		for (i = 0; i < 8; i++)
			v |= (long)r[i] << (8 * i);
		if (k > cabe)
			k = cabe;
		for (i = 0; i < k; i++)
			((unsigned char *)resp)[i] = r[8 + i];
		if (n)
			*n = k;
		return v;
	}
}

#endif
