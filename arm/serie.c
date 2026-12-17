/* serie.c - la consola por la serie de la Raspberry Pi 3, a 115200 8N1.
 *
 * La Pi tiene dos UART: la PL011 (la buena) y la «mini-UART» (la del bloque
 * AUX, que va con el reloj del núcleo de la GPU). En la 3/3B+ la PL011 va al
 * Bluetooth y a las patas GPIO 14/15 (8 y 10 del conector) va la mini-UART,
 * salvo que config.txt diga otra cosa (dtoverlay=disable-bt o miniuart-bt).
 * Con enable_uart=1 el firmware deja puestas las patas a la que toque y fija
 * el reloj de la GPU a 250 MHz para que la mini-UART no cambie de velocidad.
 *
 * Aquí se ponen en marcha LAS DOS y se escribe en las dos: llega por la que
 * esté en las patas (y en QEMU, -serial stdio es la PL011 y un segundo
 * -serial, la mini-UART). Si nadie ha puesto las patas (enable_uart=0), se
 * ponen a la mini-UART (ALT5), que es lo de siempre en la 3B+.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

#define AUX_ENABLES  (PERIF_BASE + 0x215004)
#define AUX_MU_IO    (PERIF_BASE + 0x215040)
#define AUX_MU_IER   (PERIF_BASE + 0x215044)
#define AUX_MU_IIR   (PERIF_BASE + 0x215048)
#define AUX_MU_LCR   (PERIF_BASE + 0x21504C)
#define AUX_MU_MCR   (PERIF_BASE + 0x215050)
#define AUX_MU_LSR   (PERIF_BASE + 0x215054)
#define AUX_MU_CNTL  (PERIF_BASE + 0x215060)
#define AUX_MU_BAUD  (PERIF_BASE + 0x215068)

#define PL_DR        (PERIF_BASE + 0x201000)
#define PL_FR        (PERIF_BASE + 0x201018)
#define PL_IBRD      (PERIF_BASE + 0x201024)
#define PL_FBRD      (PERIF_BASE + 0x201028)
#define PL_LCRH      (PERIF_BASE + 0x20102C)
#define PL_CR        (PERIF_BASE + 0x201030)
#define PL_ICR       (PERIF_BASE + 0x201044)

#define BAUDIOS 115200

static int lista;
static const char *patas = "ninguna";

/* qué función tienen las patas GPIO 14 y 15 (GPFSEL1, bits 12-17) */
static u32 funcion_patas(void)
{
	u32 f = lee32(GPFSEL1);
	return ((f >> 12) & 7) | (((f >> 15) & 7) << 4);
}

void serie_inicia(u32 reloj_core, u32 reloj_uart)
{
	u32 f = funcion_patas();
	if (f == 0x22)			/* 010 = ALT5 en las dos */
		patas = "mini-UART (GPIO 14/15)";
	else if (f == 0x44)		/* 100 = ALT0 en las dos */
		patas = "PL011 (GPIO 14/15)";
	else {
		/* enable_uart=0 o nada: a la mini-UART, como la 3B+ de fábrica */
		u32 s = lee32(GPFSEL1);
		s &= ~((7u << 12) | (7u << 15));
		s |= (2u << 12) | (2u << 15);
		escribe32(GPFSEL1, s);
		patas = "mini-UART (GPIO 14/15, por Hispa-ARM)";
	}

	/* mini-UART: divisor = reloj_core / (8 * baudios) - 1 */
	if (!reloj_core)
		reloj_core = 250000000;
	escribe32(AUX_ENABLES, lee32(AUX_ENABLES) | 1);
	escribe32(AUX_MU_CNTL, 0);
	escribe32(AUX_MU_IER, 0);
	escribe32(AUX_MU_LCR, 3);	/* 8 bits */
	escribe32(AUX_MU_MCR, 0);
	escribe32(AUX_MU_IIR, 0xC6);	/* vaciar las colas */
	escribe32(AUX_MU_BAUD, (reloj_core + 4 * BAUDIOS) / (8 * BAUDIOS) - 1);
	escribe32(AUX_MU_CNTL, 3);	/* emitir y recibir */

	/* PL011: divisor = reloj_uart / (16 * baudios), con 6 bits de fracción */
	if (!reloj_uart)
		reloj_uart = 48000000;
	for (int i = 0; i < 100000 && (lee32(PL_FR) & (1 << 3)); i++)
		;			/* que acabe lo que estaba mandando */
	escribe32(PL_CR, 0);
	escribe32(PL_ICR, 0x7FF);
	u32 div64 = (u32)(((u64)reloj_uart * 4 + BAUDIOS / 2) / BAUDIOS);  /* x64/16 */
	escribe32(PL_IBRD, div64 >> 6);
	escribe32(PL_FBRD, div64 & 63);
	escribe32(PL_LCRH, (3 << 5) | (1 << 4));	/* 8 bits, con colas */
	escribe32(PL_CR, (1 << 9) | (1 << 8) | 1);	/* recibir, emitir, encender */
	lista = 1;
}

const char *serie_patas(void) { return patas; }

void serie_letra(char c)
{
	if (!lista)
		return;
	/* con un tope: si una UART no anda, que no se quede aquí colgado */
	for (int i = 0; i < 200000 && !(lee32(AUX_MU_LSR) & 0x20); i++)
		;
	escribe32(AUX_MU_IO, (u8)c);
	for (int i = 0; i < 200000 && (lee32(PL_FR) & 0x20); i++)
		;
	escribe32(PL_DR, (u8)c);
}

void serie_texto(const char *s)
{
	while (*s) {
		if (*s == '\n')
			serie_letra('\r');
		serie_letra(*s++);
	}
}

void serie_dice(const char *f, ...)
{
	char b[256];
	va_list a;
	__builtin_va_start(a, f);
	formato_v(b, sizeof b, f, a);
	__builtin_va_end(a);
	serie_texto(b);
	serie_texto("\n");
}
