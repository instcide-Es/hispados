/* rtl.c - (BT-UART) lo de la Realtek RTL8723BS antes del reset (BT.BIN): el
 * Bluetooth de las tabletas Bay Trail (el Acer One 10), por la UART con el
 * H5 (h5.c). Arranca de su ROM, sin firmware, a 115200 baudios con paridad
 * par y sin control de flujo, así que (como Linux: hci_h5.c, h5_btrtl_open
 * y h5_btrtl_setup; btrtl.c, btrtl_initialize, btrtl_get_uart_settings y
 * btrtl_setup_rtl8723b):
 *   1. el chip, reiniciado por sus patillas (uartbt.cas) y el enlace H5;
 *   2. su versión (Read_Local_Version): si es la 8723B de ROM (LMP 8723h,
 *      revisión HCI 000Bh), le falta el firmware; si no, ya lo tiene;
 *   3. su ROM (la orden FC6Dh) y los dos archivos de linux-firmware, en
 *      \FIRMWARE: rtl8723bs_fw.bin (el «epatch» de Realtek) y su
 *      configuración, rtl8723bs_config-OBDA8723.bin (o rtl8723bs_config.bin);
 *   4. de la configuración, la velocidad buena (su entrada 000Ch: en la de
 *      linux-firmware, 1.500.000 baudios con RTS/CTS): se le dice con la
 *      FC17h y la UART se pone igual;
 *   5. del epatch, el parche de su ROM (el de chip_id = ROM + 1, con la
 *      versión en sus 4 últimos octetos), y detrás la configuración, a
 *      trozos de 252 con la FC20h (índice 0, 1... y el último con 80h);
 *   6. otra vez su versión: la del firmware.
 * Los hechos (los números, el formato y el orden) son los de Linux 6.6
 * (GPL-2.0 o posterior); el código es nuestro. El firmware es de Realtek
 * (se puede repartir, con su licencia, pero no es libre): no va con
 * Hispa-Pentium; lo pone el usuario en \FIRMWARE.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "bt.h"

#define RTL_ROM_LMP_8723B 0x8723
#define RTL_CONFIG_MAGIC 0x8723ab55u
#define TROZO 252

static u8 fw[131072], cfg[4096], parche[131072 + 4096];

static u16 le16(const u8 *p) { return p[0] | (p[1] << 8); }
static u32 le32(const u8 *p) { return p[0] | (p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }

/* la velocidad que dice la configuración (btrtl_convert_baudrate) */
static u32 velocidad_de(u32 v)
{
	switch (v) {
	case 0x0252a00a: return 230400;
	case 0x05f75004: return 921600;
	case 0x00005004: return 1000000;
	case 0x04928002:
	case 0x01128002: return 1500000;
	case 0x00005002: return 2000000;
	case 0x0000b001: return 2500000;
	case 0x04928001: return 3000000;
	case 0x052a6001: return 3500000;
	case 0x00005001: return 4000000;
	}
	return 115200;
}

/* (BT-REINICIO) ¿es un «epatch» de Realtek? (empieza por «Realtech» y acaba
 * con 51 04 FD 77) */
static int es_epatch(const u8 *d, int n)
{
	return n >= 14 + 4 + 3 && !memcmp(d, "Realtech", 8) && d[n - 4] == 0x51 && d[n - 3] == 0x04 && d[n - 2] == 0xFD && d[n - 1] == 0x77;
}

/* ¿es una configuración de la 8723B? (55 AB 23 87 y su largo) */
static int es_config(const u8 *d, int n)
{
	return n >= 6 && le32(d) == RTL_CONFIG_MAGIC && n - 6 >= le16(d + 4);
}

/* la configuración: su entrada 000Ch (la UART). 0 si la tiene */
static int lee_cfg(int n, u32 *dev, u32 *baudios, int *flujo)
{
	int i, total = n - 6;

	if (total <= 0 || le32(cfg) != RTL_CONFIG_MAGIC || total < le16(cfg + 4))
		return -1;
	for (i = 0; i + 3 <= total;) {
		const u8 *e = cfg + 6 + i;
		u16 sitio = le16(e);
		u8 l = e[2];
		if (i + 3 + l > total)
			break;
		if (sitio == 0x000C && l >= 4) {
			*dev = le32(e + 3);
			*baudios = velocidad_de(*dev);
			*flujo = l >= 13 ? (e[3 + 12] & 4) != 0 : 0;
			return 0;
		}
		i += 3 + l;
	}
	return -1;
}

/* el parche de la ROM «rom» del epatch (rtlbt_parse_firmware): su largo, o -1 */
static int saca_parche(int n, u8 rom, u8 *d, int cabe)
{
	static const u8 firma[4] = { 0x51, 0x04, 0xfd, 0x77 };
	const u8 *p;
	int proyecto = -1, num, i, largo = 0;
	u32 sitio = 0;

	if (n < 14 + 4 + 3 || memcmp(fw, "Realtech", 8)) {
		bt_log("Realtek: rtl8723bs_fw.bin no es un «epatch» de Realtek (no empieza por «Realtech»)\n");
		return -1;
	}
	p = fw + n - 4;
	if (memcmp(p, firma, 4)) {
		bt_log("Realtek: rtl8723bs_fw.bin no acaba con su firma (51 04 FD 77)\n");
		return -1;
	}
	/* el proyecto: hacia atrás desde el final (código, largo, dato) */
	while (p >= fw + 14 + 3) {
		u8 op = *--p, l = *--p, dato = *--p;
		if (op == 0xFF)
			break;
		if (!l)
			return -1;
		if (op == 0 && l == 1) {
			proyecto = dato;
			break;
		}
		p -= l;
	}
	if (proyecto != 1 && proyecto != 9) {
		bt_log("Realtek: el firmware es del proyecto %d, no de la 8723B (1): ¿es el de otro chip?\n", proyecto);
		return -1;
	}
	num = le16(fw + 12);
	if (n < 14 + 4 + 3 + 8 * num)
		return -1;
	for (i = 0; i < num; i++)
		if (le16(fw + 14 + 2 * i) == (u16)(rom + 1)) {
			largo = le16(fw + 14 + 2 * num + 2 * i);
			sitio = le32(fw + 14 + 4 * num + 4 * i);
			break;
		}
	if (!sitio || largo < 4 || sitio + largo > (u32)n || largo > cabe) {
		bt_log("Realtek: el firmware no tiene el parche de esta ROM (%u)\n", rom);
		return -1;
	}
	memcpy(d, fw + sitio, largo - 4);
	memcpy(d + largo - 4, fw + 8, 4);	/* la versión del epatch, detrás */
	bt_log("Realtek: el parche de la ROM %u: %u octetos (versión %08X, %u parches en el archivo)\n", rom, largo, le32(fw + 8), num);
	return largo;
}

static int orden(u16 op, const void *p, int n, u8 *r, int cabe)
{
	int k = hci_espera(op, p, n, r, cabe, 300);

	if (k < 1 || r[0]) {
		bt_log("Realtek: la orden %04X no ha salido (%s%02X)\n", op, k < 1 ? "sin respuesta; " : "", k < 1 ? 0 : r[0]);
		return -1;
	}
	return k;
}

int rtl_prepara(u16 pid)
{
	u8 r[260], t[TROZO + 1];
	char nombre[48];
	int k, nfw, ncfg, n, i, flujo = 0, trozos;
	u16 lmp_sub, rev;
	u8 rom;
	u32 dev = 0, baudios = 115200;
	u32 e, rc, re, m;

	bt.ordenes_libres = 1;
	ua_reinicia();
	h5_inicia();
	bt_log("Realtek: H5 (SYNC y CONFIG) a 115200 baudios, paridad par, sin control de flujo\n");
	if (h5_enlaza(300) < 0) {
		/* (BT-REINICIO) tras reiniciar en caliente el chip puede seguir con
		 * su firmware y a la velocidad de la sesión anterior (la de su
		 * configuración: 1.500.000 con RTS/CTS en el Acer One 10), si
		 * «enable» a 0 no lo ha apagado del todo: como hci_h5 de Linux, que
		 * vuelve a sincronizar, se prueba ahí; luego hci.c manda HCI_Reset */
		bt_log("Realtek: nada a 115200 en 3 s; ¿se quedó a 1500000 con RTS/CTS de la sesión anterior? Se prueba\n");
		if (ua_velocidad(1500000, 1) == 0) {
			h5_inicia();
			if (h5_enlaza(200) == 0) {
				bt_log("Realtek: contesta a 1500000 con RTS/CTS (no se apagó al reiniciar): se sigue a esa velocidad\n");
				goto enlazado;
			}
		}
		ua_velocidad(115200, 0);
		bt_log("Realtek: el chip no contesta por la UART (H5: sin respuesta al SYNC a 115200 ni a 1500000). ¿Está encendido el Bluetooth (\\UART.TXT, sus patillas)?\n");
		formatear(bt.aviso, sizeof bt.aviso, "El Bluetooth de la UART no contesta: lo dice BT.LOG");
		return -1;
	}
enlazado:
	if ((k = orden(0x1001, 0, 0, r, sizeof r)) < 9)
		return -1;
	rev = le16(r + 2), lmp_sub = le16(r + 7);
	bt_log("Realtek: HCI %u, revisión %04X, LMP %04X (fabricante %u)\n", r[1], rev, lmp_sub, le16(r + 5));
	if (lmp_sub != RTL_ROM_LMP_8723B || rev != 0x000B) {
		bt_log("Realtek: ya tiene su firmware (o no es la 8723BS de ROM): no se le carga\n");
		return 0;
	}
	if (orden(0xFC6D, 0, 0, r, sizeof r) < 2)
		return -1;
	rom = r[1];
	bt_log("Realtek: la 8723BS, de ROM (versión de la ROM %u): le hace falta su firmware\n", rom);
	/* (BT-REINICIO) por su nombre y, si no (INSTALAR lo copia a lo instalado
	 * con el nombre corto: RTL872~2.BIN), por lo que lleva dentro */
	nfw = bt_firmware_vale("rtl8723bs_fw.bin", fw, sizeof fw, es_epatch);
	formatear(nombre, sizeof nombre, "rtl8723bs_config-OBDA%04X.bin", pid);
	ncfg = bt_firmware(nombre, cfg, sizeof cfg);
	if (ncfg >= 0 && !es_config(cfg, ncfg))
		ncfg = -1;
	if (ncfg < 0)
		ncfg = bt_firmware_vale("rtl8723bs_config.bin", cfg, sizeof cfg, es_config);
	if (nfw < 0 || ncfg < 0) {
		const char *falta = nfw < 0 && ncfg < 0 ? "rtl8723bs_fw.bin y rtl8723bs_config" : nfw < 0 ? "rtl8723bs_fw.bin" : "rtl8723bs_config";
		bt_log("DIAGNOSTICO: falta %s (%s): son de linux-firmware (la carpeta rtl_bt); cópielos a C:\\HISPA\\FIRMWARE (o X:\\FIRMWARE de la memoria de arranque)\n", falta, nombre);
		formatear(bt.aviso, sizeof bt.aviso, "Falta el firmware (%s): cópielo a C:\\HISPA\\FIRMWARE", nfw < 0 ? "rtl8723bs_fw.bin" : "rtl8723bs_config.bin");
		return -1;
	}
	if (lee_cfg(ncfg, &dev, &baudios, &flujo) < 0) {
		bt_log("Realtek: la configuración (%u octetos) no tiene la entrada de la UART: se queda a 115200\n", ncfg);
	} else {
		bt_log("Realtek: la configuración dice %u baudios (%08X)%s\n", baudios, dev, flujo ? ", con RTS/CTS" : "");
		r[0] = dev, r[1] = dev >> 8, r[2] = dev >> 16, r[3] = dev >> 24;
		if (orden(0xFC17, r, 4, r, sizeof r) < 1)
			return -1;
		/* (que le dé tiempo a cambiar) */
		{
			u32 t0 = bt_tics();
			while (bt_tics() - t0 < 2)
				hci_recoge(0x80000000u | 1);
		}
		if (ua_velocidad(baudios, flujo) < 0) {
			bt_log("Realtek: la UART no se puede poner a %u baudios\n", baudios);
			return -1;
		}
	}
	n = saca_parche(nfw, rom, parche, sizeof parche - ncfg);
	if (n < 0)
		return -1;
	memcpy(parche + n, cfg, ncfg);
	n += ncfg;
	/* a trozos de 252 (rtl_download_firmware): n / 252 + 1 */
	trozos = n / TROZO + 1;
	bt_log("Realtek: cargando el firmware (%u octetos, %u trozos)\n", n, trozos);
	for (i = 0, k = 0; i < trozos; i++) {
		int l = i == trozos - 1 ? n % TROZO : TROZO;
		t[0] = k++;
		if (t[0] == 0x7F)
			k = 1;
		if (i == trozos - 1)
			t[0] |= 0x80;
		memcpy(t + 1, parche + i * TROZO, l);
		if (hci_espera(0xFC20, t, l + 1, r, sizeof r, 300) < 1 || r[0]) {
			bt_log("Realtek: el trozo %u del firmware no ha ido\n", i);
			formatear(bt.aviso, sizeof bt.aviso, "No se ha podido cargar el firmware de Realtek: BT.LOG");
			return -1;
		}
	}
	{
		u32 t0 = bt_tics();
		while (bt_tics() - t0 < 2)
			hci_recoge(0x80000000u | 1);
	}
	if ((k = orden(0x1001, 0, 0, r, sizeof r)) < 9)
		return -1;
	h5_cuenta(&e, &rc, &re, &m);
	bt_log("Realtek: el firmware se ha cargado: LMP %04X, revisión %04X (H5: %u mandados, %u recibidos, %u otra vez, %u malos)\n",
	       le16(r + 7), le16(r + 2), e, rc, re, m);
	return 0;
}
