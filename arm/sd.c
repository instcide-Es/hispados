/* sd.c - el lector de la micro-SD de la Raspberry Pi 3 (etapa 2).
 *
 * QUÉ LECTOR. El BCM2837 tiene dos: el SDHOST (0x3F202000, propio de
 * Broadcom), que es el que usa el firmware para la tarjeta en la Pi 3, y el
 * EMMC (0x3F300000), un Arasan que sigue el estándar SDHCI 3.00 y que en la
 * 3B va, por las patas GPIO 34-39, al Wi-Fi (SDIO). Se usa el EMMC:
 *  - es el único de los dos con documentación pública: el capítulo 5 de
 *    «BCM2835 ARM Peripherals» y la «SD Host Controller Simplified
 *    Specification» (el SDHOST no tiene hoja pública: habría que sacar sus
 *    registros de Linux o de QEMU, y aquí no se copia de nadie);
 *  - QEMU -M raspi3b emula los dos (el SDHCI con la tarjeta puesta por omisión);
 *  - el Wi-Fi: Hispa-ARM aún no lo usa. Se pasan las patas de la tarjeta
 *    (GPIO 48-53) al EMMC (ALT3) y, si el firmware hubiera dejado las del
 *    Wi-Fi (34-39) también en ALT3, se ponen como entradas: un mismo lector en
 *    dos juegos de patas a la vez no puede ser. El día que haya Wi-Fi, la
 *    tarjeta tendrá que ir por el SDHOST (y el Wi-Fi por el EMMC): eso está
 *    apuntado en docs/ARM.md. Tras un reinicio el firmware lo vuelve a poner
 *    todo a su manera (el vigilante reinicia el chip entero).
 *
 * Todo por PIO y por sondeo: sin DMA y sin interrupciones (IRPT_EN = 0), así
 * que no hay nada que parar antes del salto en caliente. CADA espera tiene su
 * tope de tiempo (por el reloj, no por vueltas: lo de la 0.0.5 con el buzón)
 * y cada fallo deja su motivo (sd_motivo) con los registros.
 *
 * La fe de erratas conocida del Arasan del BCM2835: entre dos escrituras a
 * sus registros tiene que haber al menos dos ciclos del reloj de la tarjeta;
 * por eso cada escritura espera un poco (6 µs a 400 kHz, 1 µs después).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sd.h"

#define EMMC          (PERIF_BASE + 0x300000)
#define R_ARG2        0x00
#define R_BLKSIZECNT  0x04
#define R_ARG1        0x08
#define R_CMDTM       0x0C
#define R_RESP0       0x10
#define R_DATA        0x20
#define R_STATUS      0x24
#define R_CONTROL0    0x28
#define R_CONTROL1    0x2C
#define R_INTERRUPT   0x30
#define R_IRPT_MASK   0x34
#define R_IRPT_EN     0x38
#define R_CONTROL2    0x3C
#define R_CAPS        0x40
#define R_SLOTISR_VER 0xFC

/* CMDTM */
#define C_INDICE(n)   ((u32)(n) << 24)
#define C_DATOS       (1u << 21)
#define C_IXCHK       (1u << 20)
#define C_CRCCHK      (1u << 19)
#define C_R136        (1u << 16)
#define C_R48         (2u << 16)
#define C_R48B        (3u << 16)
#define C_LEE         (1u << 4)		/* de la tarjeta al lector */
#define C_BLKCNT      (1u << 1)
#define RESP_NADA 0
#define RESP_R1   (C_R48 | C_CRCCHK | C_IXCHK)
#define RESP_R1B  (C_R48B | C_CRCCHK | C_IXCHK)
#define RESP_R2   (C_R136 | C_CRCCHK)
#define RESP_R3   (C_R48)
/* STATUS */
#define S_CMD_INHIBIT (1u << 0)
#define S_DAT_INHIBIT (1u << 1)
/* INTERRUPT */
#define I_CMD_HECHA   (1u << 0)
#define I_DATOS_HECHO (1u << 1)
#define I_PUEDE_ESC   (1u << 4)
#define I_PUEDE_LEER  (1u << 5)
#define I_ERROR       (1u << 15)
#define I_ERRORES     0xFFFF0000u
#define I_CTO         (1u << 16)
#define I_DTO         (1u << 20)
/* CONTROL1 */
#define K_RELOJ_INT   (1u << 0)
#define K_ESTABLE     (1u << 1)
#define K_RELOJ_SD    (1u << 2)
#define K_TIEMPO(x)   ((u32)(x) << 16)
#define K_RST_TODO    (1u << 24)
#define K_RST_CMD     (1u << 25)
#define K_RST_DAT     (1u << 26)
/* CONTROL0 */
#define H_4BITS       (1u << 1)
#define H_ENERGIA     (0xFu << 8)	/* SDHCI «Power Control»: 3,3 V y la corriente */

/* los topes (SD Physical Layer: inicio < 1 s; leer < 100 ms; grabar < 250 ms
 * SDHC / 500 ms SDXC). Holgados. */
#define TOPE_ORDEN_US     100000u
#define TOPE_RESET_US     100000u
#define TOPE_INICIO_US    1500000u
#define TOPE_LEER_US      500000u
#define TOPE_GRABAR_US    1500000u

#define GPFSEL3   (GPIO_BASE + 0x0C)
#define GPFSEL4   (GPIO_BASE + 0x10)
#define GPFSEL5   (GPIO_BASE + 0x14)
#define GPPUDCLK1 (GPIO_BASE + 0x9C)

SdInfo sd_info;
static char motivo[200];
static u32 espera_esc = 6;

static u64 ahora_us(void)
{
	return reloj_cuenta() * 1000000ull / reloj_frecuencia();
}

static void reg_w(u32 r, u32 v)
{
	escribe32(EMMC + r, v);
	espera_us(espera_esc);
}
static u32 reg_r(u32 r) { return lee32(EMMC + r); }

static int falla(const char *f, ...)
{
	va_list a;
	__builtin_va_start(a, f);
	int k = formato_v(motivo, sizeof motivo, f, a);
	__builtin_va_end(a);
	formato(motivo + k, (int)sizeof motivo - k, " [INTERRUPT 0x%x, STATUS 0x%x]",
		reg_r(R_INTERRUPT), reg_r(R_STATUS));
	sd_info.fallos++;
	return 0;
}

const char *sd_motivo(void) { return motivo[0] ? motivo : "sin fallos"; }

const char *sd_tipo_texto(int t)
{
	switch (t) {
	case SD_SDSC: return "SDSC (hasta 2 GB)";
	case SD_SDHC: return "SDHC (hasta 32 GB)";
	case SD_SDXC: return "SDXC (más de 32 GB)";
	default: return "ninguna";
	}
}

/* espera a que (reg & mascara) == quiero, o el tope; 1 si se cumple */
static int espera_reg(u32 r, u32 mascara, u32 quiero, u32 tope_us)
{
	u64 t0 = ahora_us();
	for (;;) {
		if ((reg_r(r) & mascara) == quiero)
			return 1;
		if (ahora_us() - t0 > tope_us)
			return (reg_r(r) & mascara) == quiero;
	}
}

static void reinicia_lineas(u32 cuales)
{
	reg_w(R_CONTROL1, reg_r(R_CONTROL1) | cuales);
	espera_reg(R_CONTROL1, cuales, 0, TOPE_RESET_US);
}

static u32 resp[4];

/* una orden; banderas: RESP_* y C_DATOS/C_LEE/C_BLKCNT. 1 si bien. Si la
 * tarjeta no contesta (CTO), motivo «no contesta» y *cto = 1. */
static int orden_cto(u32 n, u32 arg, u32 banderas, int *cto)
{
	if (cto)
		*cto = 0;
	if (!espera_reg(R_STATUS, S_CMD_INHIBIT, 0, TOPE_ORDEN_US))
		return falla("CMD%u: el lector sigue ocupado con la orden anterior", n);
	if ((banderas & C_DATOS) || (banderas & C_R48B) == C_R48B)
		if (!espera_reg(R_STATUS, S_DAT_INHIBIT, 0, TOPE_GRABAR_US))
			return falla("CMD%u: la línea de datos sigue ocupada", n);
	reg_w(R_INTERRUPT, 0xFFFFFFFFu);
	reg_w(R_ARG1, arg);
	reg_w(R_CMDTM, C_INDICE(n) | banderas);
	u64 t0 = ahora_us();
	u32 i;
	for (;;) {
		i = reg_r(R_INTERRUPT);
		if (i & (I_CMD_HECHA | I_ERROR))
			break;
		if (ahora_us() - t0 > TOPE_ORDEN_US)
			break;
	}
	if (!(i & I_CMD_HECHA) || (i & I_ERRORES)) {
		int sin = (i & I_CTO) || !(i & (I_CMD_HECHA | I_ERROR));
		if (cto)
			*cto = sin;
		falla("CMD%u (argumento 0x%x): %s", n, arg,
		      sin ? "la tarjeta no contesta" : "la respuesta llega mal (suma o índice)");
		reinicia_lineas(K_RST_CMD | ((banderas & C_DATOS) ? K_RST_DAT : 0));
		reg_w(R_INTERRUPT, 0xFFFFFFFFu);
		return 0;
	}
	reg_w(R_INTERRUPT, I_CMD_HECHA);
	for (int k = 0; k < 4; k++)
		resp[k] = reg_r(R_RESP0 + 4 * (u32)k);
	if ((banderas & C_R48B) == C_R48B) {	/* R1b: esperar a que la tarjeta suelte DAT0 */
		u64 t1 = ahora_us();
		while (!(reg_r(R_INTERRUPT) & I_DATOS_HECHO) && (reg_r(R_STATUS) & S_DAT_INHIBIT)) {
			if (ahora_us() - t1 > TOPE_GRABAR_US)
				return falla("CMD%u: la tarjeta sigue ocupada", n);
		}
		reg_w(R_INTERRUPT, I_DATOS_HECHO);
	}
	return 1;
}
static int orden(u32 n, u32 arg, u32 banderas) { return orden_cto(n, arg, banderas, 0); }

static int orden_app(u32 n, u32 arg, u32 banderas, int *cto)
{
	if (!orden_cto(55, sd_info.rca << 16, RESP_R1, cto))
		return 0;
	return orden_cto(n, arg, banderas, cto);
}

static int pon_reloj(u32 hz)
{
	u32 v3 = ((sd_info.version_hc >> 16) & 0xFF) >= 2;
	u32 real;
	u32 campo = sd_divisor(sd_info.base_hz, hz, (int)v3, &real);
	u32 c1 = reg_r(R_CONTROL1);
	reg_w(R_CONTROL1, c1 & ~K_RELOJ_SD);			/* la tarjeta, sin reloj */
	c1 = (c1 & ~(0xFFC0u | K_RELOJ_SD)) | campo | K_RELOJ_INT | K_TIEMPO(0xE);
	reg_w(R_CONTROL1, c1);
	if (!espera_reg(R_CONTROL1, K_ESTABLE, K_ESTABLE, TOPE_RESET_US))
		return falla("el reloj del lector no se estabiliza (base %u Hz, pedido %u Hz)", sd_info.base_hz, hz);
	reg_w(R_CONTROL1, c1 | K_RELOJ_SD);
	sd_info.reloj_hz = real;
	espera_esc = real < 1000000 ? 6 : 1;
	espera_us(2000);	/* más de 74 ciclos antes de la primera orden */
	return 1;
}

static void patas(void)
{
	/* GPIO 48-53 (CLK, CMD, DAT0-3): ALT3 = EMMC */
	u32 f4 = lee32(GPFSEL4), f5 = lee32(GPFSEL5);
	f4 &= ~((7u << 24) | (7u << 27));
	f4 |= (7u << 24) | (7u << 27);
	f5 &= ~0xFFFu;
	f5 |= 07777u;			/* 50-53: 7 cada una */
	escribe32(GPFSEL4, f4);
	escribe32(GPFSEL5, f5);
	/* las del Wi-Fi (34-39), si están en ALT3: entradas */
	u32 f3 = lee32(GPFSEL3), nuevo = f3;
	for (int p = 4; p <= 9; p++)
		if (((f3 >> (3 * p)) & 7) == 7)
			nuevo &= ~(7u << (3 * p));
	if (nuevo != f3)
		escribe32(GPFSEL3, nuevo);
	/* resistencia hacia arriba en CMD y DAT0-3 (49-53) */
	escribe32(GPPUD, 2);
	espera_us(150);	/* S-1: la hoja pide 150 ciclos; 150 µs sobran */
	escribe32(GPPUDCLK1, 0x3Eu << 16);
	espera_us(150);
	escribe32(GPPUD, 0);
	escribe32(GPPUDCLK1, 0);
}

static u32 reloj_base(void)
{
	u32 d[2] = { 1, 0 };	/* GET_CLOCK_RATE del EMMC (reloj 1) */
	if (buzon_etiqueta(0x00030002, d, 1, 2) >= 2 && d[1] >= 1000000 && d[1] <= 500000000)
		return d[1];
	u32 caps = (reg_r(R_CAPS) >> 8) & 0xFF;	/* en MHz, si el lector lo dice */
	if (caps)
		return caps * 1000000;
	return 250000000;	/* sin saber: suponer alto da un reloj más lento (lo seguro) */
}

int sd_inicia(void)
{
	int cto;
	u32 lecturas = sd_info.lecturas, escrituras = sd_info.escrituras, fallos = sd_info.fallos;
	memset(&sd_info, 0, sizeof sd_info);
	sd_info.lecturas = lecturas;
	sd_info.escrituras = escrituras;
	sd_info.fallos = fallos;
	motivo[0] = 0;
	espera_esc = 6;
	patas();
	sd_info.version_hc = reg_r(R_SLOTISR_VER);
	sd_info.base_hz = reloj_base();

	reg_w(R_CONTROL0, 0);
	reg_w(R_CONTROL1, K_RST_TODO);
	if (!espera_reg(R_CONTROL1, K_RST_TODO, 0, TOPE_RESET_US))
		return falla("el lector no acaba de reiniciarse");
	reg_w(R_CONTROL2, 0);
	reg_w(R_CONTROL0, H_ENERGIA);
	espera_us(1000);
	if (!pon_reloj(400000))
		return 0;
	reg_w(R_IRPT_EN, 0);			/* nada de interrupciones al ARM */
	reg_w(R_IRPT_MASK, 0xFFFFFFFFu);	/* pero que se apunten todas */
	reg_w(R_INTERRUPT, 0xFFFFFFFFu);

	/* CMD0: todas a reposo */
	orden(0, 0, RESP_NADA);
	espera_us(1000);
	/* CMD8: ¿especificación 2.00? 2,7-3,6 V y el patrón 0xAA */
	if (orden_cto(8, 0x1AA, RESP_R1, &cto)) {
		if ((resp[0] & 0xFFF) != 0x1AA)
			return falla("la tarjeta contesta a CMD8 con 0x%x (no es 0x1AA): no se sabe usar", resp[0]);
		sd_info.v2 = 1;
	} else if (!cto)
		return 0;
	/* ACMD41 hasta que acabe de arrancar (como mucho 1 s según la norma) */
	u64 t0 = ahora_us();
	u32 ocr = 0;
	int vueltas = 0;
	for (;;) {
		if (!orden_app(41, 0x00FF8000u | (sd_info.v2 ? 0x40000000u : 0), RESP_R3, &cto)) {
			if (!vueltas)
				return falla("no hay tarjeta o no es una tarjeta SD (no contesta a CMD55/ACMD41)");
			return 0;
		}
		vueltas++;
		ocr = resp[0];
		if (ocr & 0x80000000u)
			break;
		if (ahora_us() - t0 > TOPE_INICIO_US)
			return falla("la tarjeta no acaba de arrancar en %u ms (ACMD41, OCR 0x%x)", TOPE_INICIO_US / 1000, ocr);
		espera_us(10000);
	}
	if (!(ocr & 0x00FF8000u))
		return falla("la tarjeta no admite 3,3 V (OCR 0x%x)", ocr);
	int ccs = sd_info.v2 && (ocr & 0x40000000u);
	if (!orden(2, 0, RESP_R2))
		return 0;
	for (int k = 0; k < 4; k++)
		sd_info.cid[k] = resp[k];
	sd_cid_texto(sd_info.cid, sd_info.fabricante, sizeof sd_info.fabricante);
	for (int k = 0; k < 3 && !sd_info.rca; k++) {
		if (!orden(3, 0, RESP_R1))
			return 0;
		sd_info.rca = resp[0] >> 16;
	}
	if (!sd_info.rca)
		return falla("la tarjeta da siempre la dirección relativa 0 (CMD3)");
	if (!orden(9, sd_info.rca << 16, RESP_R2))
		return 0;
	for (int k = 0; k < 4; k++)
		sd_info.csd[k] = resp[k];
	int estructura;
	sd_info.sectores = sd_csd_sectores(sd_info.csd, &estructura);
	if (!sd_info.sectores)
		return falla("el CSD de la tarjeta no tiene sentido (estructura %u)", (u32)estructura);
	if (estructura != ccs)
		return falla("el CSD (estructura %u) y el OCR (CCS %u) no dicen lo mismo", (u32)estructura, (u32)ccs);
	sd_info.tipo = !ccs ? SD_SDSC : sd_info.sectores <= (32ull << 21) ? SD_SDHC : SD_SDXC;
	if (!pon_reloj(25000000))
		return 0;
	if (!orden(7, sd_info.rca << 16, RESP_R1B))
		return 0;
	sd_info.ancho = 1;
	if (orden_app(6, 2, RESP_R1, 0)) {	/* 4 hilos (toda tarjeta SD los tiene) */
		reg_w(R_CONTROL0, reg_r(R_CONTROL0) | H_4BITS);
		sd_info.ancho = 4;
	}
	if (sd_info.tipo == SD_SDSC && !orden(16, SD_SECTOR, RESP_R1))
		return 0;
	motivo[0] = 0;
	sd_info.lista = 1;
	return 1;
}

static u32 direccion(u32 lba)
{
	return sd_info.tipo == SD_SDSC ? lba * SD_SECTOR : lba;
}

static int fuera(u32 lba)
{
	if (!sd_info.lista)
		return !falla("la tarjeta no está lista");
	if ((u64)lba >= sd_info.sectores)
		return !falla("el sector %u está fuera de la tarjeta (%u sectores)", lba, (u32)sd_info.sectores);
	return 0;
}

/* tras grabar: CMD13 hasta que vuelva a «tran» con READY_FOR_DATA */
static int espera_lista(u32 lba)
{
	u64 t0 = ahora_us();
	for (;;) {
		if (!orden(13, sd_info.rca << 16, RESP_R1))
			return 0;
		const char *e = sd_r1_error(resp[0]);
		if (e)
			return falla("al grabar el sector %u: %s", lba, e);
		if ((resp[0] & (1u << 8)) && ((resp[0] >> 9) & 15) == 4)
			return 1;
		if (ahora_us() - t0 > TOPE_GRABAR_US)
			return falla("la tarjeta no acaba de grabar el sector %u (estado %s)", lba, sd_r1_estado(resp[0]));
	}
}

int sd_lee(u32 lba, u8 *b)
{
	if (fuera(lba))
		return 0;
	reg_w(R_BLKSIZECNT, (1u << 16) | SD_SECTOR);
	if (!orden(17, direccion(lba), RESP_R1 | C_DATOS | C_LEE | C_BLKCNT))
		return 0;
	const char *e = sd_r1_error(resp[0]);
	if (e)
		return falla("al leer el sector %u: %s", lba, e);
	if (!espera_reg(R_INTERRUPT, I_PUEDE_LEER | I_ERROR, I_PUEDE_LEER, TOPE_LEER_US) &&
	    !(reg_r(R_INTERRUPT) & I_PUEDE_LEER)) {
		falla("el sector %u no llega", lba);
		reinicia_lineas(K_RST_CMD | K_RST_DAT);
		return 0;
	}
	if (reg_r(R_INTERRUPT) & I_ERRORES) {
		falla("el sector %u llega mal", lba);
		reinicia_lineas(K_RST_CMD | K_RST_DAT);
		return 0;
	}
	reg_w(R_INTERRUPT, I_PUEDE_LEER);
	for (u32 i = 0; i < SD_SECTOR; i += 4) {
		u32 v = reg_r(R_DATA);
		b[i] = (u8)v;
		b[i + 1] = (u8)(v >> 8);
		b[i + 2] = (u8)(v >> 16);
		b[i + 3] = (u8)(v >> 24);
	}
	if (!espera_reg(R_INTERRUPT, I_DATOS_HECHO, I_DATOS_HECHO, TOPE_LEER_US) || (reg_r(R_INTERRUPT) & I_ERRORES)) {
		falla("el sector %u no acaba de llegar bien", lba);
		reinicia_lineas(K_RST_CMD | K_RST_DAT);
		return 0;
	}
	reg_w(R_INTERRUPT, I_DATOS_HECHO);
	sd_info.lecturas++;
	return 1;
}

int sd_escribe(u32 lba, const u8 *b)
{
	if (fuera(lba))
		return 0;
#ifdef PRUEBA_CORTE
	if (sd_corte_antes_de_escribir())
		return 0;
#endif
	reg_w(R_BLKSIZECNT, (1u << 16) | SD_SECTOR);
	if (!orden(24, direccion(lba), RESP_R1 | C_DATOS | C_BLKCNT))
		return 0;
	const char *e = sd_r1_error(resp[0]);
	if (e)
		return falla("al grabar el sector %u: %s", lba, e);
	if (!espera_reg(R_INTERRUPT, I_PUEDE_ESC | I_ERROR, I_PUEDE_ESC, TOPE_ORDEN_US) &&
	    !(reg_r(R_INTERRUPT) & I_PUEDE_ESC)) {
		falla("el lector no acepta los datos del sector %u", lba);
		reinicia_lineas(K_RST_CMD | K_RST_DAT);
		return 0;
	}
	reg_w(R_INTERRUPT, I_PUEDE_ESC);
	for (u32 i = 0; i < SD_SECTOR; i += 4)
		escribe32(EMMC + R_DATA, b[i] | ((u32)b[i + 1] << 8) | ((u32)b[i + 2] << 16) | ((u32)b[i + 3] << 24));
	if (!espera_reg(R_INTERRUPT, I_DATOS_HECHO, I_DATOS_HECHO, TOPE_GRABAR_US) || (reg_r(R_INTERRUPT) & I_ERRORES)) {
		falla("el sector %u no acaba de grabarse", lba);
		reinicia_lineas(K_RST_CMD | K_RST_DAT);
		return 0;
	}
	reg_w(R_INTERRUPT, I_DATOS_HECHO);
	if (!espera_lista(lba))
		return 0;
	sd_info.escrituras++;
	return 1;
}
