/* sof.c - (SONIDO-SOF) SONIDO.BIN: el sonido LPE de las tabletas Atom Bay
 * Trail (el Acer One 10) CON el firmware libre Sound Open Firmware (SOF,
 * de Intel y la comunidad, licencia BSD de 3 cláusulas) dentro de su DSP.
 *
 * POR QUÉ. Las pruebas Sonido-2 a Sonido-6 llevaban el SSP (el puerto I2S)
 * y el DMA del LPE a mano, con el DSP parado. Ese DMA y ese SSP están
 * hechos para que los lleve el DSP: sus interrupciones van al DSP, no al
 * procesador, y el DMA se paraba tras su primera vuelta. Con SOF es el DSP
 * el que lleva su SSP y su DMA (como en Linux, donde estas tabletas suenan
 * así); aquí solo se hace lo que hace el anfitrión:
 *
 *  1. el fichero del firmware (\HISPA\FIRMWARE\SOF-BYT.RI, o \FIRMWARE de la
 *     memoria de prueba si no hay cuentas; el usuario lo pone: no va dentro
 *     de Hispa-Pentium; solo se carga si su suma SHA-256 es la del
 *     sof-byt.ri 2.2 conocido): su manifiesto extendido («XMan»), la
 *     cabecera «Reef», los módulos y sus bloques, cada uno con el sitio de
 *     la IRAM o de la DRAM del DSP al que va;
 *  2. el DSP: reinicio y parado (RST + STALL del CSR del SHIM), FUERA DEL
 *     REINICIO pero parado (solo STALL) para escribirle la memoria (con el
 *     reinicio puesto, la IRAM y la DRAM no tienen reloj: escribir en ellas
 *     es lo que clavó el Acer con la Sonido-2 y la 3), los bloques a su
 *     sitio, y a correr (sin STALL);
 *  3. los mensajes (la IPC 3 de SOF): el firmware avisa de que está listo
 *     (FW_READY) por el registro IPCD y su buzón; el anfitrión manda por el
 *     IPCX y el suyo, y espera la respuesta. Sin interrupciones: mirando;
 *  4. la «topología», aquí fija y mínima (la de «passthrough» de SOF): el
 *     anfitrión -> un búfer -> el SSP (I2S, 48 kHz, 24 bits en ranuras de
 *     25, BCLK de 2,4 MHz y MCLK de 19,2 MHz: lo que dicen las topologías
 *     sof-byt-rt5640 de SOF), que el DSP planifica con su DMA;
 *  5. el anillo de SONIDO.BIN (64 K en la memoria del equipo, estéreo de 16
 *     bits) es el «búfer del anfitrión»: se le da al DSP su tabla de páginas
 *     (20 bits por página) y él lo va leyendo con su DMA y dice por dónde va
 *     en su buzón de flujos, sin mensajes.
 *
 * Las estructuras de los mensajes son las cabeceras del propio SOF
 * (terceros/sof/v2.2/include/ipc, BSD-3-Clause). Cómo lo hace el anfitrión
 * se ha estudiado en el controlador SOF de Linux (sound/soc/sof: licencia
 * doble GPL-2.0 o BSD-3-Clause) y en el firmware; esto está escrito aparte.
 * Los registros se ven con lpe_bar_lee y lpe_bar_escribe (lpe.c; en las
 * pruebas, tests/sonido/sof_sim.c: un DSP de mentira, o el firmware de
 * verdad en el QEMU de SOF).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifdef LPE_SIM
#include "lpe_sim.h"
#else
#include "sonido.h"
#include "lpe.h"
#endif
#ifndef BIT
#define BIT(n) (1u << (n))
#endif
#define CONFIG_IPC_MAJOR_3 1
#include <ipc/header.h>
#include <ipc/info.h>
#include <ipc/topology.h>
#include <ipc/dai.h>
#include <ipc/stream.h>
#include <kernel/abi.h>

/* ---- el LPE visto desde el anfitrión (desplazamientos en su zona de 2 MB) ---- */
#define IRAM 0x0C0000u
#define IRAM_OCT (80u * 1024)
#define DRAM 0x100000u
#define DRAM_OCT (160u * 1024)
#define SHIM 0x140000u
#define BUZON 0x144000u
#define BUZON_OCT 0x1000u
#define CSR (SHIM + 0x00)
#define IMRX (SHIM + 0x28)
#define IPCX_ALTO (SHIM + 0x3C)		/* los registros son de 64 bits; lo que importa, arriba */
#define IPCD_BAJO (SHIM + 0x40)
#define IPCD_ALTO (SHIM + 0x44)
#define CSR_RST 1u
#define CSR_VECTOR 2u
#define CSR_STALL 4u
#define CSR_PWAIT 8u
#define OCUPADO 0x80000000u		/* IPCX e IPCD: hay un mensaje */
#define HECHO 0x40000000u		/* y: contestado */
#define PANICO 0x0DEAD000u		/* IPCD (abajo): el firmware se ha caído */

/* ---- el fichero ---- */
#define FW_MAX (512u * 1024)
static u8 fw[FW_MAX];
static u32 fw_n;
static char fw_ruta[64];

/* ---- los buzones (los dice el firmware al arrancar) ---- */
static u32 caja_dsp, caja_dsp_n;	/* lo que manda el DSP (UPBOX) */
static u32 caja_anf, caja_anf_n;	/* lo que manda el anfitrión, y sus respuestas (DOWNBOX) */
static u32 caja_flujo, caja_flujo_n;	/* por dónde va cada flujo */
static u32 pos_en;			/* la posición de nuestro flujo, dentro de caja_flujo */

static int vivo, sonando, puerto_ssp;
static char version[40];
static u32 avisos, panico, sin_moverse, ultima_pos;
static u32 enviados, errores;

/* los componentes de la topología fija */
enum { ID_TUBERIA = 1, ID_ANFITRION, ID_BUFER, ID_DAI };
#define TUBERIA 1

static u32 lee32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }

/* a la memoria del LPE y de ella, de 32 en 32 bits (como pide su bus) */
static void a_lpe(u32 off, const void *de, u32 n)
{
	const u8 *p = de;
	u32 k, v;

	for (k = 0; k + 4 <= n; k += 4)
		lpe_bar_escribe(off + k, lee32(p + k));
	if (k < n) {
		v = 0;
		memcpy(&v, p + k, n - k);
		lpe_bar_escribe(off + k, v);
	}
}

static void de_lpe(u32 off, void *a, u32 n)
{
	u8 *p = a;
	u32 k, v;

	for (k = 0; k < n; k += 4) {
		v = lpe_bar_lee(off + k);
		memcpy(p + k, &v, n - k < 4 ? n - k : 4);
	}
}

/* ---- 1. el fichero del firmware ---- */
struct bloque { u32 tipo, octetos, sitio; };	/* y detrás, sus octetos */

/* recorre los bloques: con «poner», los escribe en el DSP. Lo que ocupan, o 0 si el fichero no vale */
static u32 bloques(int poner, char *por_que, int cabe)
{
	u32 o = 0, n_mod, m, b, n_blo, total = 0, fin;

	if (fw_n > 16 && !memcmp(fw, "XMan", 4)) {	/* el manifiesto extendido: se salta */
		o = lee32(fw + 4);
		if (o < 16 || o >= fw_n) {
			formatear(por_que, cabe, "el manifiesto extendido dice %u octetos y el fichero tiene %u", o, fw_n);
			return 0;
		}
	}
	if (o + 16 > fw_n || memcmp(fw + o, "Reef", 4)) {
		formatear(por_que, cabe, "no es un firmware de SOF (le falta la marca «Reef»)");
		return 0;
	}
	fin = o + 16 + lee32(fw + o + 4);
	n_mod = lee32(fw + o + 8);
	if (fin > fw_n || lee32(fw + o + 12) != 1 || n_mod == 0 || n_mod > 16) {
		formatear(por_que, cabe, "la cabecera no cuadra (largo %u de %u, %u módulos, formato %u)", fin, fw_n, n_mod, lee32(fw + o + 12));
		return 0;
	}
	o += 16;
	for (m = 0; m < n_mod; m++) {
		if (o + 12 > fin) {
			formatear(por_que, cabe, "el módulo %u se sale del fichero", m);
			return 0;
		}
		n_blo = lee32(fw + o + 8);
		o += 12;
		for (b = 0; b < n_blo; b++) {
			struct bloque bl;

			if (o + 12 > fin) {
				formatear(por_que, cabe, "el bloque %u del módulo %u se sale del fichero", b, m);
				return 0;
			}
			memcpy(&bl, fw + o, 12);
			o += 12;
			if (bl.octetos > fin - o) {
				formatear(por_que, cabe, "el bloque %u dice %u octetos y quedan %u", b, bl.octetos, fin - o);
				return 0;
			}
			/* solo a la IRAM o a la DRAM del DSP, y sin salirse */
			if (!((bl.tipo == 1 && bl.sitio >= IRAM && bl.sitio <= IRAM + IRAM_OCT && bl.octetos <= IRAM + IRAM_OCT - bl.sitio) ||
			      (bl.tipo == 2 && bl.sitio >= DRAM && bl.sitio <= DRAM + DRAM_OCT && bl.octetos <= DRAM + DRAM_OCT - bl.sitio))) {
				formatear(por_que, cabe, "el bloque %u (tipo %u, %u octetos en %06Xh) no cae en la IRAM ni en la DRAM del DSP de Bay Trail", b, bl.tipo,
					  bl.octetos, bl.sitio);
				return 0;
			}
			if (poner)
				a_lpe(bl.sitio, fw + o, bl.octetos);
			total += bl.octetos;
			o += bl.octetos;
		}
	}
	if (!total)
		formatear(por_que, cabe, "no trae ningún bloque");
	return total;
}

/* (auditoría 10/12/2026, C1; la norma SB-4 del 03/12, como WIFI.BIN, BT.BIN
 * y semilla.cas) El firmware corre DENTRO del DSP, y ese DSP tiene un DMA
 * que llega a toda la memoria física del equipo (Bay Trail no tiene IOMMU):
 * quien pone el fichero, escribe en el núcleo. Por eso:
 *  - con cuentas de usuario, solo se mira \HISPA\FIRMWARE de la unidad del
 *    sistema (la zona protegida: solo la escribe un administrador). X: es la
 *    memoria USB que esté puesta, y \FIRMWARE y C:\FIRMWARE, de la raíz, los
 *    puede hacer cualquier usuario. Sin cuentas (la memoria de prueba, o el
 *    equipo de uno solo), también X:\FIRMWARE y \FIRMWARE, como hasta ahora;
 *  - y SIEMPRE, esté donde esté, el fichero tiene que ser EL sof-byt.ri 2.2
 *    que publica el proyecto SOF (el que baja tools/firmware_sof.sh), octeto
 *    a octeto: se le hace la suma SHA-256 ANTES de mirar nada de lo que
 *    lleva dentro; si no es la conocida, ni se analiza ni se carga, y se dice. */
static const u8 suma_sof_22[32] = { 0x48, 0xb6, 0x32, 0xb2, 0x45, 0xdd, 0xb5, 0x2f, 0x12, 0x1b, 0x78, 0xb3, 0xfe, 0xa4, 0xfc, 0xd2,
				    0x32, 0xbb, 0x61, 0x85, 0xf8, 0x69, 0xe7, 0xd1, 0x7d, 0xeb, 0x91, 0xae, 0xe7, 0x1b, 0xcb, 0x12 };
#ifdef LPE_SIM
/* solo en las pruebas del anfitrión (tests/sonido): la suma de su firmware
 * de mentira. En SONIDO.BIN esto no existe: la única suma buena es la de arriba */
u8 sof_suma_prueba[32];
int sof_suma_prueba_hay;
#endif
static int rechazado;			/* había fichero, pero su suma no es la conocida */

/* (vuelta del 10/12/2026) \HISPA\FIRMWARE, con la letra de la unidad del
 * sistema (lpe_unidad_sistema: SC_INFO_UNIDAD, del_sistema = 1), como pide la norma: sin
 * letra era el de la unidad de trabajo. Su letra se pone al buscar («?:»
 * -> «C:» o la que sea) */
static char sitio_sistema[] = "?:\\HISPA\\FIRMWARE\\SOF-BYT.RI";
static const char *const sitios_todos[] = { "X:\\FIRMWARE\\SOF-BYT.RI", "\\FIRMWARE\\SOF-BYT.RI", sitio_sistema, "C:\\FIRMWARE\\SOF-BYT.RI", 0 };
static const char *const sitios_sistema[] = { sitio_sistema, 0 };

static int suma_conocida(const u8 *s)
{
	u32 k, d = 0;

#ifdef LPE_SIM
	if (sof_suma_prueba_hay) {
		for (k = 0; k < 32; k++)
			d |= (u32)(s[k] ^ sof_suma_prueba[k]);
		if (!d)
			return 1;
		d = 0;
	}
#endif
	for (k = 0; k < 32; k++)
		d |= (u32)(s[k] ^ suma_sof_22[k]);
	return !d;
}

/* ¿había un SOF-BYT.RI que no se ha querido cargar (su suma no es la conocida)? */
int sof_rechazado(void) { return rechazado; }

/* ¿está el firmware? Lo busca y lo lee: sus octetos, o 0 */
int sof_firmware(void)
{
	const char *const *sitios;
	char q[120], hex[65];
	u8 suma[32];
	int k, n, j;

	if (fw_n)
		return (int)fw_n;
	rechazado = 0;
	sitio_sistema[0] = lpe_unidad_sistema();
	if (!sitio_sistema[0]) {
		/* (vuelta del 10/12/2026, 2.ª) sin saber cuál es la del sistema no
		 * se sabe si hay cuentas ni dónde está \\HISPA\\FIRMWARE: no se carga */
		lpe_apunta("SOF: no se sabe cuál es la unidad del sistema: el firmware no se carga (lo de antes)");
		sitio_sistema[0] = '?';
		return 0;
	}
	if (lpe_hay_cuentas(sitio_sistema[0])) {
		sitios = sitios_sistema;
		lpe_apunta("SOF: hay cuentas de usuario: el firmware solo se mira en \\HISPA\\FIRMWARE de la unidad del sistema (no en la memoria USB ni en \\FIRMWARE)");
	} else
		sitios = sitios_todos;
	for (k = 0; sitios[k]; k++) {
		n = lpe_archivo(sitios[k], fw, FW_MAX);
		if (n <= 0)
			continue;
		if ((u32)n >= FW_MAX) {
			lpe_apunta("SOF: %s es demasiado grande (más de %u octetos): no se usa", sitios[k], FW_MAX);
			continue;
		}
		/* la suma, antes de mirar nada de dentro */
		lpe_sha256(fw, (u32)n, suma);
		if (!suma_conocida(suma)) {
			for (j = 0; j < 32; j++) {
				hex[2 * j] = "0123456789abcdef"[suma[j] >> 4];
				hex[2 * j + 1] = "0123456789abcdef"[suma[j] & 15];
			}
			hex[64] = 0;
			lpe_apunta("SOF: %s (%d octetos) NO SE CARGA: su suma SHA-256 (%s) no es la del sof-byt.ri 2.2 del proyecto SOF "
				   "(48b632b245ddb52f121b78b3fea4fcd232bb6185f869e7d17deb91aee71bcb12). Bájelo otra vez con tools/firmware_sof.sh",
				   sitios[k], n, hex);
			rechazado = 1;
			continue;
		}
		fw_n = (u32)n;
		formatear(fw_ruta, sizeof fw_ruta, "%s", sitios[k]);
		q[0] = 0;
		if (!bloques(0, q, sizeof q)) {
			lpe_apunta("SOF: %s (%d octetos) no vale: %s", sitios[k], n, q);
			fw_n = 0;
			continue;
		}
		rechazado = 0;
		lpe_apunta("SOF: el firmware, en %s (%d octetos; la suma SHA-256 es la conocida)", sitios[k], n);
		return n;
	}
	return 0;
}

/* ---- 3. los mensajes ---- */
static void dsp_caido(const char *cuando)
{
	u32 bajo = lpe_bar_lee(IPCD_BAJO), d[8];

	if (panico)
		return;
	panico = bajo;
	vivo = 0;
	de_lpe(BUZON + 0x800, d, sizeof d);	/* (el buzón de las caídas) */
	lpe_apunta("SOF: el firmware SE HA PARADO (se ha caído) (%s): código %08Xh; CSR %08Xh; su buzón de caídas: %08X %08X %08X %08X %08X %08X %08X %08X", cuando, bajo,
		   lpe_bar_lee(CSR), d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]);
}

/* lo que el DSP manda por su cuenta: se mira, se apunta y se le da por recibido */
static void del_dsp(void)
{
	struct sof_ipc_cmd_hdr h;
	u32 alto = lpe_bar_lee(IPCD_ALTO);

	if (alto == 0xFFFFFFFF || !(alto & OCUPADO))
		return;
	if ((lpe_bar_lee(IPCD_BAJO) & 0x0FFFF000) == PANICO) {
		dsp_caido("lo dice él");
		return;
	}
	de_lpe(caja_dsp, &h, sizeof h);
	if (++avisos <= 12)
		lpe_apunta("SOF: aviso del DSP: orden %08Xh, %u octetos", h.cmd, h.size);
	lpe_bar_escribe(IPCD_ALTO, (alto & ~OCUPADO) | HECHO);
}

/* un mensaje al DSP y su respuesta (hasta «cabe» octetos en «r»): 0 si va;
 * si no, el error del firmware (negativo) o -1000 (no contesta) */
static int manda(const char *que, void *m, u32 n, void *r, u32 cabe)
{
	struct sof_ipc_reply rr;
	u64 hasta;
	u32 alto;

	if (!vivo)
		return -1001;
	if (n > caja_anf_n || n > SOF_IPC_MSG_MAX_SIZE) {
		lpe_apunta("SOF: «%s» no cabe en el buzón (%u octetos)", que, n);
		return -1002;
	}
	/* (que no quede nada suyo a medias) */
	del_dsp();
	a_lpe(caja_anf, m, n);
	lpe_bar_escribe(IPCX_ALTO, OCUPADO);
	enviados++;
	hasta = lpe_us() + 500000;
	for (;;) {
		alto = lpe_bar_lee(IPCX_ALTO);
		if (alto != 0xFFFFFFFF && (alto & HECHO))
			break;
		del_dsp();
		if (panico)
			return -1003;
		if (lpe_us() > hasta) {
			errores++;
			lpe_apunta("SOF: «%s»: el DSP no contesta en medio segundo (IPCX %08Xh, IPCD %08Xh, CSR %08Xh)", que, alto, lpe_bar_lee(IPCD_ALTO), lpe_bar_lee(CSR));
			return -1000;
		}
		lpe_espera_us(200);
	}
	de_lpe(caja_anf, &rr, sizeof rr);
	if (r && cabe)
		de_lpe(caja_anf, r, cabe);
	lpe_bar_escribe(IPCX_ALTO, alto & ~(HECHO | OCUPADO));
	if (rr.error) {
		errores++;
		lpe_apunta("SOF: «%s»: el firmware dice que no: error %d", que, rr.error);
		return rr.error < 0 ? rr.error : -rr.error;
	}
	return 0;
}

/* ---- 2. el DSP: cargarlo y arrancarlo ---- */
/* las «ventanas» (dónde está cada buzón): el número y, detrás, cada una */
static void ventanas(const u8 *p, u32 n, const char *de)
{
	struct sof_ipc_window_elem el;
	u32 cuantas, k, vistas = 0;

	if (n < 4)
		return;
	cuantas = lee32(p);
	for (k = 0; k < cuantas && k < SOF_IPC_MAX_ELEMS && 4 + (k + 1) * sizeof el <= n; k++) {
		memcpy(&el, p + 4 + k * sizeof el, sizeof el);
		if (!el.size || el.offset >= BUZON_OCT || el.size > BUZON_OCT - el.offset)
			continue;
		vistas++;
		if (el.type == SOF_IPC_REGION_UPBOX) {
			caja_dsp = BUZON + el.offset;
			caja_dsp_n = el.size;
		} else if (el.type == SOF_IPC_REGION_DOWNBOX) {
			caja_anf = BUZON + el.offset;
			caja_anf_n = el.size;
		} else if (el.type == SOF_IPC_REGION_STREAM) {
			caja_flujo = BUZON + el.offset;
			caja_flujo_n = el.size;
		}
	}
	lpe_apunta("SOF: los buzones, de %s (%u ventanas)", de, vistas);
}

static int listo(void)
{
	struct sof_ipc_fw_ready fr;
	struct sof_ipc_ext_data_hdr eh;
	u32 alto, o, k, abi;
	u64 hasta = lpe_us() + 3000000;

	for (;;) {
		alto = lpe_bar_lee(IPCD_ALTO);
		if (alto != 0xFFFFFFFF && (alto & OCUPADO))
			break;
		if (lpe_us() > hasta) {
			lpe_apunta("SOF: el firmware no dice «listo» en 3 segundos (CSR %08Xh, IPCD %08Xh:%08Xh, IPCX %08Xh; el principio de su buzón: %08Xh %08Xh)",
				   lpe_bar_lee(CSR), alto, lpe_bar_lee(IPCD_BAJO), lpe_bar_lee(IPCX_ALTO), lpe_bar_lee(BUZON), lpe_bar_lee(BUZON + 4));
			return 0;
		}
		lpe_espera_us(1000);
	}
	if ((lpe_bar_lee(IPCD_BAJO) & 0x0FFFF000) == PANICO) {
		dsp_caido("al arrancar");
		return 0;
	}
	de_lpe(BUZON, &fr, sizeof fr);
	if (fr.hdr.cmd != SOF_IPC_FW_READY || fr.hdr.size < sizeof fr || fr.hdr.size > 512) {
		lpe_apunta("SOF: lo primero que dice el DSP no es «listo» (orden %08Xh, %u octetos)", fr.hdr.cmd, fr.hdr.size);
		return 0;
	}
	abi = fr.version.abi_version;
	formatear(version, sizeof version, "SOF %u.%u.%u (ABI %u.%u.%u)", fr.version.major, fr.version.minor, fr.version.micro, SOF_ABI_VERSION_MAJOR(abi),
		  SOF_ABI_VERSION_MINOR(abi), SOF_ABI_VERSION_PATCH(abi));
	lpe_apunta("SOF: el firmware está en marcha: %s; sus buzones: el suyo en %Xh (%u), el nuestro en %Xh (%u)", version, fr.dspbox_offset, fr.dspbox_size,
		   fr.hostbox_offset, fr.hostbox_size);
	if (SOF_ABI_VERSION_MAJOR(abi) != SOF_ABI_MAJOR) {
		lpe_apunta("SOF: ese firmware habla otra versión de los mensajes (la %u; aquí, la %u): no vale", SOF_ABI_VERSION_MAJOR(abi), SOF_ABI_MAJOR);
		return 0;
	}
	/* los buzones. El firmware 2.x de Bay Trail no los dice en su «listo»
	 * (ahí van a 0): van en el manifiesto extendido del FICHERO (el elemento
	 * de las «ventanas»). Por orden: los de Bay Trail de siempre, los de la
	 * cabecera si los trae, los del fichero y los que diga detrás del «listo» */
	caja_dsp = BUZON, caja_dsp_n = 0x400;
	caja_anf = BUZON + 0x400, caja_anf_n = 0x400;
	caja_flujo = BUZON + 0xA00, caja_flujo_n = 0x200;
	if (fr.dspbox_size && fr.hostbox_size) {
		caja_dsp = BUZON + fr.dspbox_offset;
		caja_dsp_n = fr.dspbox_size;
		caja_anf = BUZON + fr.hostbox_offset;
		caja_anf_n = fr.hostbox_size;
	}
	if (fw_n > 16 && !memcmp(fw, "XMan", 4)) {
		u32 fin = lee32(fw + 4), t;

		/* (auditoría 10/12/2026, C2) «o» lo dice el fichero: con FFFFFFF9h, «o + 8» daba la vuelta, pasaba
		 * por bueno y se leían unos octetos de antes de fw[]. Ahora, sin sumas que puedan dar la vuelta:
		 * fin dentro de lo leído, y o entre 16 y fin - 8 (luego t <= fin - o: o + t tampoco se pasa) */
		for (o = lee32(fw + 8); fin >= 16 && fin <= fw_n && o >= 16 && o <= fin - 8; o += t) {
			t = lee32(fw + o + 4);
			if (t < 8 || t > fin - o)
				break;
			if (lee32(fw + o) == 1 && t >= 8 + sizeof eh + 4)	/* las ventanas */
				ventanas(fw + o + 8 + sizeof eh, t - 8 - sizeof eh, "el fichero");
		}
	}
	o = fr.hdr.size;
	for (k = 0; k < 8 && o + sizeof eh <= BUZON_OCT; k++) {
		static u8 w[sizeof(struct sof_ipc_window)];

		de_lpe(BUZON + o, &eh, sizeof eh);
		if (eh.hdr.cmd != SOF_IPC_FW_READY || eh.hdr.size < sizeof eh || eh.hdr.size > BUZON_OCT - o)
			break;
		if (eh.type == SOF_IPC_EXT_WINDOW && eh.hdr.size <= sizeof w) {
			de_lpe(BUZON + o + sizeof eh, w, eh.hdr.size - sizeof eh);
			ventanas(w, eh.hdr.size - sizeof eh, "el «listo»");
		}
		o += eh.hdr.size;
	}
	lpe_apunta("SOF: buzones: DSP %06Xh (%u), anfitrión %06Xh (%u), flujos %06Xh (%u)", caja_dsp, caja_dsp_n, caja_anf, caja_anf_n, caja_flujo, caja_flujo_n);
	if (caja_dsp_n < 64 || caja_anf_n < sizeof(struct sof_ipc_dai_config) || caja_dsp_n > BUZON_OCT || caja_anf_n > BUZON_OCT ||
	    caja_dsp - BUZON >= BUZON_OCT || caja_anf - BUZON >= BUZON_OCT) {
		lpe_apunta("SOF: esos buzones no valen");
		return 0;
	}
	/* recibido */
	lpe_bar_escribe(IPCD_ALTO, (alto & ~OCUPADO) | HECHO);
	return 1;
}

static void dsp_para(void)
{
	lpe_bar_escribe(IMRX, lpe_bar_lee(IMRX) | 3);
	lpe_bar_escribe(CSR, lpe_bar_lee(CSR) | CSR_RST | CSR_VECTOR | CSR_STALL);
	vivo = sonando = 0;
}

/* ---- 4. la topología fija ---- */
/* el I2S: el SSP manda el reloj de bits y la trama (el códec, esclavo) */
static int i2s(int cuando)
{
	struct sof_ipc_dai_config dc;

	memset(&dc, 0, sizeof dc);
	dc.hdr.size = sizeof dc;
	dc.hdr.cmd = SOF_IPC_GLB_DAI_MSG | SOF_IPC_DAI_CONFIG;
	dc.type = SOF_DAI_INTEL_SSP;
	dc.dai_index = (u32)puerto_ssp;
	dc.format = SOF_DAI_FMT_I2S | SOF_DAI_FMT_NB_NF | SOF_DAI_FMT_CBC_CFC;
	dc.flags = (u8)cuando;		/* SOF_DAI_CONFIG_FLAGS_NONE al montar; _HW_PARAMS antes del flujo (como Linux) */
	dc.ssp.mclk_rate = 19200000;
	dc.ssp.fsync_rate = 48000;
	dc.ssp.bclk_rate = 2400000;
	dc.ssp.tdm_slots = 2;
	dc.ssp.rx_slots = 3;
	dc.ssp.tx_slots = 3;
	dc.ssp.sample_valid_bits = 24;
	dc.ssp.tdm_slot_width = 25;
	dc.ssp.mclk_direction = 1;		/* el MCLK entra al códec */
	return manda("la configuración del I2S", &dc, sizeof dc, 0, 0);
}

static int topologia(void)
{
	struct sof_ipc_pipe_new tu;
	struct sof_ipc_comp_host an;
	struct sof_ipc_buffer bu;
	struct sof_ipc_comp_dai da;
	struct sof_ipc_pipe_comp_connect co;
	struct sof_ipc_pipe_ready li;
	int e;


	memset(&tu, 0, sizeof tu);
	tu.hdr.size = sizeof tu;
	tu.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_PIPE_NEW;
	tu.comp_id = ID_TUBERIA;
	tu.pipeline_id = TUBERIA;
	tu.sched_id = ID_DAI;			/* la planifica el SSP, con las interrupciones de su DMA */
	tu.period = 1000;			/* cada milisegundo: 48 tramas */
	tu.period_mips = 5000;
	tu.time_domain = SOF_TIME_DOMAIN_DMA;
	if ((e = manda("la tubería", &tu, sizeof tu, 0, 0)))
		return e;

	memset(&an, 0, sizeof an);
	an.comp.hdr.size = sizeof an;
	an.comp.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_COMP_NEW;
	an.comp.id = ID_ANFITRION;
	an.comp.type = SOF_COMP_HOST;
	an.comp.pipeline_id = TUBERIA;
	an.config.hdr.size = sizeof an.config;
	an.config.periods_sink = 2;
	an.config.frame_fmt = SOF_IPC_FRAME_S16_LE;
	an.direction = SOF_IPC_STREAM_PLAYBACK;
	if ((e = manda("el anfitrión", &an, sizeof an, 0, 0)))
		return e;

	memset(&bu, 0, sizeof bu);
	bu.comp.hdr.size = sizeof bu;
	bu.comp.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_BUFFER_NEW;
	bu.comp.id = ID_BUFER;
	bu.comp.type = SOF_COMP_BUFFER;
	bu.comp.pipeline_id = TUBERIA;
	bu.size = 2 * 4 * 2 * 48;		/* dos periodos de 48 tramas estéreo de hasta 32 bits */
	bu.caps = SOF_MEM_CAPS_RAM | SOF_MEM_CAPS_DMA | SOF_MEM_CAPS_CACHE;
	if ((e = manda("el búfer", &bu, sizeof bu, 0, 0)))
		return e;

	memset(&da, 0, sizeof da);
	da.comp.hdr.size = sizeof da;
	da.comp.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_COMP_NEW;
	da.comp.id = ID_DAI;
	da.comp.type = SOF_COMP_DAI;
	da.comp.pipeline_id = TUBERIA;
	da.config.hdr.size = sizeof da.config;
	da.config.periods_source = 2;
	da.config.frame_fmt = SOF_IPC_FRAME_S24_4LE;	/* por el cable, 24 bits */
	da.direction = SOF_IPC_STREAM_PLAYBACK;
	da.dai_index = (u32)puerto_ssp;
	da.type = SOF_DAI_INTEL_SSP;
	if ((e = manda("el SSP", &da, sizeof da, 0, 0)))
		return e;

	memset(&co, 0, sizeof co);
	co.hdr.size = sizeof co;
	co.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_COMP_CONNECT;
	co.source_id = ID_ANFITRION;
	co.sink_id = ID_BUFER;
	if ((e = manda("unir el anfitrión al búfer", &co, sizeof co, 0, 0)))
		return e;
	co.source_id = ID_BUFER;
	co.sink_id = ID_DAI;
	if ((e = manda("unir el búfer al SSP", &co, sizeof co, 0, 0)))
		return e;

	memset(&li, 0, sizeof li);
	li.hdr.size = sizeof li;
	li.hdr.cmd = SOF_IPC_GLB_TPLG_MSG | SOF_IPC_TPLG_PIPE_COMPLETE;
	li.comp_id = ID_TUBERIA;
	if ((e = manda("la tubería completa", &li, sizeof li, 0, 0)))
		return e;

	return i2s(SOF_DAI_CONFIG_FLAGS_NONE);
}

/* la tabla de páginas del anillo, como la quiere SOF: 20 bits por página, seguidos */
static void tabla_paginas(u8 *t, u32 fis, u32 paginas)
{
	u32 i, pfn, v;
	u8 *p;

	memset(t, 0, 4096);
	for (i = 0; i < paginas; i++) {
		pfn = (fis >> 12) + i;
		p = t + (i * 20 >> 3);
		v = (i & 1) ? (p[0] & 0x0Fu) | pfn << 4 : pfn;
		p[0] = (u8)v;
		p[1] = (u8)(v >> 8);
		p[2] = (u8)(v >> 16);
		p[3] = (u8)(v >> 24);
	}
}

static u32 tabla_fis_, anillo_fis_;
static u8 *tabla_;

static int flujo_pon(void)
{
	struct sof_ipc_pcm_params pp;
	struct sof_ipc_pcm_params_reply rp;
	int e;

	if ((e = i2s(SOF_DAI_CONFIG_FLAGS_HW_PARAMS)))
		return e;
	tabla_paginas(tabla_, anillo_fis_, ANILLO / 4096);
	memset(&pp, 0, sizeof pp);
	pp.hdr.size = sizeof pp;
	pp.hdr.cmd = SOF_IPC_GLB_STREAM_MSG | SOF_IPC_STREAM_PCM_PARAMS;
	pp.comp_id = ID_ANFITRION;
	pp.params.hdr.size = sizeof pp.params;
	pp.params.buffer.phy_addr = tabla_fis_;
	pp.params.buffer.pages = ANILLO / 4096;
	pp.params.buffer.size = ANILLO;
	pp.params.direction = SOF_IPC_STREAM_PLAYBACK;
	pp.params.frame_fmt = SOF_IPC_FRAME_S16_LE;
	pp.params.buffer_fmt = SOF_IPC_BUFFER_INTERLEAVED;
	pp.params.rate = 48000;
	pp.params.channels = 2;
	pp.params.sample_valid_bytes = 2;
	pp.params.sample_container_bytes = 2;
	pp.params.host_period_bytes = 1920;	/* (10 ms; no se piden avisos) */
	pp.params.no_stream_position = 1;	/* sin un mensaje por periodo: */
	pp.params.cont_update_posn = 1;		/* la posición, siempre al día en el buzón de flujos */
	memset(&rp, 0, sizeof rp);
	if ((e = manda("los parámetros del flujo (48000 Hz, estéreo, 16 bits; el anillo y su tabla de páginas)", &pp, sizeof pp, &rp, sizeof rp)))
		return e;
	pos_en = rp.posn_offset;
	/* (auditoría 10/12/2026, C3) con un buzón de flujos de menos octetos que una posición (lo dicen el
	 * fichero o el DSP), la resta daba la vuelta y valía cualquier pos_en: se leía la «posición» de
	 * donde dijera el DSP, fuera del buzón. Primero, que quepa */
	if (caja_flujo_n < sizeof(struct sof_ipc_stream_posn) || pos_en > caja_flujo_n - sizeof(struct sof_ipc_stream_posn)) {
		lpe_apunta("SOF: la posición del flujo (%Xh) no cae en el buzón de flujos (%u octetos)", pos_en, caja_flujo_n);
		return -1004;
	}
	return 0;
}

static int flujo_orden(const char *que, u32 orden)
{
	struct sof_ipc_stream s;

	memset(&s, 0, sizeof s);
	s.hdr.size = sizeof s;
	s.hdr.cmd = SOF_IPC_GLB_STREAM_MSG | orden;
	s.comp_id = ID_ANFITRION;
	return manda(que, &s, sizeof s, 0, 0);
}

/* ---- lo que usa lpe.c ---- */
const char *sof_version(void) { return version; }

/* carga el firmware, lo arranca y monta la topología: 1 si queda listo para
 * sonar. «anillo_fis»: el anillo de 64 K (seguido); «tabla»: una página para
 * su tabla. Si algo falla, el DSP queda parado y en reinicio, como estaba */
int sof_arranca(int ssp, u32 anillo_fis, u8 *tabla, u32 tabla_fis)
{
	char q[120];
	u32 v, n, k;
	int e;

	vivo = sonando = 0;
	panico = avisos = enviados = errores = 0;
	puerto_ssp = ssp;
	anillo_fis_ = anillo_fis;
	tabla_ = tabla;
	tabla_fis_ = tabla_fis;
	version[0] = 0;
	if (!sof_firmware())
		return 0;
	v = lpe_bar_lee(CSR);
	if (v == 0xFFFFFFFF) {
		lpe_apunta("SOF: el SHIM del LPE no contesta (todo FFh)");
		return 0;
	}
	if (!lpe_paso(LPE_P_SOF_PARAR, "SOF: el DSP, en reinicio y parado; luego fuera del reinicio, aún parado (CSR %08Xh)", v))
		return 0;
	/* sus interrupciones al procesador, tapadas (aquí se mira, no se espera) */
	lpe_bar_escribe(IMRX, lpe_bar_lee(IMRX) | 3);
	lpe_bar_escribe(CSR, v | CSR_RST | CSR_VECTOR | CSR_STALL);
	lpe_espera_us(50);
	lpe_bar_escribe(CSR, lpe_bar_lee(CSR) & ~CSR_RST);
	lpe_espera_us(1000);
	v = lpe_bar_lee(CSR);
	lpe_apunta("SOF: el DSP, fuera del reinicio y parado: CSR %08Xh", v);
	if ((v & CSR_RST) || !(v & CSR_STALL)) {
		lpe_apunta("SOF: el CSR no se deja poner (sigue en reinicio, o no se para): no se le escribe la memoria");
		return 0;
	}
	if (!lpe_paso(LPE_P_SOF_CARGAR, "SOF: escribir el firmware en la IRAM y la DRAM del DSP (fuera del reinicio)")) {
		dsp_para();
		return 0;
	}
	/* una palabra de prueba antes que todo lo demás: si la memoria no guarda, se deja */
	lpe_bar_escribe(DRAM + DRAM_OCT - 8, 0x5AA51234);
	if (lpe_bar_lee(DRAM + DRAM_OCT - 8) != 0x5AA51234) {
		lpe_apunta("SOF: la DRAM del DSP no guarda lo que se le escribe (lee %08Xh): no se carga", lpe_bar_lee(DRAM + DRAM_OCT - 8));
		dsp_para();
		return 0;
	}
	lpe_bar_escribe(DRAM + DRAM_OCT - 8, 0);
	/* (los registros de los mensajes, limpios: que no se lea un aviso viejo, de antes de una caída) */
	lpe_bar_escribe(IPCD_BAJO, 0);
	lpe_bar_escribe(IPCD_ALTO, 0);
	lpe_bar_escribe(IPCX_ALTO, 0);
	n = bloques(1, q, sizeof q);
	lpe_apunta("SOF: %u octetos del firmware puestos en el DSP; el principio de su IRAM: %08Xh (en el fichero, lo mismo si ha ido bien)", n, lpe_bar_lee(IRAM));
	if (!lpe_paso(LPE_P_SOF_CORRER, "SOF: soltar el DSP (a correr) y esperar a que diga «listo»")) {
		dsp_para();
		return 0;
	}
	lpe_bar_escribe(CSR, lpe_bar_lee(CSR) & ~CSR_STALL);
	for (k = 0; k < 10 && (lpe_bar_lee(CSR) & CSR_PWAIT); k++)
		lpe_espera_us(100000);
	if (!listo()) {
		dsp_para();
		return 0;
	}
	vivo = 1;
	if (!lpe_paso(LPE_P_SOF_TOPOLOGIA, "SOF: montar la tubería (anfitrión -> búfer -> SSP%d) y el I2S", ssp)) {
		dsp_para();
		return 0;
	}
	if ((e = topologia())) {
		lpe_apunta("SOF: la tubería no se deja montar (%d)", e);
		dsp_para();
		return 0;
	}
	lpe_apunta("SOF: la tubería está montada: anfitrión -> búfer -> SSP%d (I2S, 48000 Hz, 24 bits en ranuras de 25; BCLK 2,4 MHz; MCLK 19,2 MHz); %u mensajes", ssp,
		   enviados);
	return 1;
}

int sof_empezar(void)
{
	int e;

	if (!vivo)
		return 0;
	if (sonando)
		return 1;
	if ((e = flujo_pon()))
		return 0;
	if ((e = flujo_orden("arrancar el flujo", SOF_IPC_STREAM_TRIG_START))) {
		flujo_orden("soltar el flujo", SOF_IPC_STREAM_PCM_FREE);
		return 0;
	}
	sonando = 1;
	sin_moverse = 0;
	ultima_pos = 0xFFFFFFFF;
	lpe_apunta("SOF: el flujo está en marcha (su posición, en %06Xh del LPE)", caja_flujo + pos_en);
	return 1;
}

/* por dónde va leyendo el DSP el anillo (octetos) */
u32 sof_posicion(void)
{
	struct sof_ipc_stream_posn p;

	if (!vivo || !sonando)
		return 0;
	/* (host_posn: 64 bits; el anillo es de 64 K) */
	de_lpe(caja_flujo + pos_en + (u32)__builtin_offsetof(struct sof_ipc_stream_posn, host_posn), &p.host_posn, 4);
	return (u32)p.host_posn % ANILLO;
}

void sof_cada_vez(void)
{
	if (vivo)
		del_dsp();
}

/* cada medio segundo: 1 si sigue bien; 0 si el firmware se ha caído o la lectura lleva 2 s quieta */
int sof_vigila(void)
{
	u32 p;

	if (!vivo)
		return 0;
	if (lpe_bar_lee(CSR) == 0xFFFFFFFF) {
		vivo = 0;
		lpe_apunta("SOF: el LPE ha dejado de contestar (todo FFh)");
		return 0;
	}
	del_dsp();
	if (panico)
		return 0;
	if (sonando) {
		p = sof_posicion();
		if (p == ultima_pos) {
			if (++sin_moverse == 4)
				lpe_apunta("SOF: la lectura del anillo lleva 2 segundos quieta en %u (IPCD %08Xh:%08Xh, CSR %08Xh)", p, lpe_bar_lee(IPCD_ALTO),
					   lpe_bar_lee(IPCD_BAJO), lpe_bar_lee(CSR));
			if (sin_moverse >= 4)
				return 0;
		} else
			sin_moverse = 0;
		ultima_pos = p;
	}
	return 1;
}

void sof_callar(void)
{
	if (vivo && sonando) {
		flujo_orden("parar el flujo", SOF_IPC_STREAM_TRIG_STOP);
		flujo_orden("soltar el flujo", SOF_IPC_STREAM_PCM_FREE);
	}
	sonando = 0;
	if (lpe_bar_lee(CSR) != 0xFFFFFFFF)
		dsp_para();
	lpe_apunta("SOF: el DSP, parado y en reinicio (%u mensajes, %u con error)", enviados, errores);
}
