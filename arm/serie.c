/* serie.c - la consola por la serie de la Raspberry Pi 3, a 115200 8N1.
 *
 * La Pi tiene dos UART: la PL011 (la buena) y la «mini-UART» (la del bloque
 * AUX, que va con el reloj del núcleo de la GPU). En la 3B y la 3B+, con el
 * Bluetooth encendido (lo normal), la PL011 va al Bluetooth y a las patas
 * GPIO 14/15 (8 y 10 del conector) va la MINI-UART: esa es la consola de
 * Hispa-ARM. Con dtoverlay=disable-bt en config.txt la PL011 pasa a las
 * patas y entonces se lee de ella. Con enable_uart=1 el firmware fija el
 * reloj de la GPU a 250 MHz para que la mini-UART no cambie de velocidad
 * (y si cambia, serie_reajusta() rehace el divisor).
 *
 * Se escribe en LAS DOS (llega por la que esté en las patas; en QEMU, el
 * primer -serial es la PL011 y el segundo, la mini-UART) y se RECIBE solo
 * de la que está en las patas, por interrupción (la del bloque AUX es la 29
 * del controlador de la GPU; la PL011, la 57), a una cola de 1 KiB que vacía
 * el bucle principal. Si nadie ha puesto las patas, se ponen a la mini-UART
 * (ALT5), con la resistencia hacia arriba en RX: sin cable, la pata no
 * flota y no entra basura.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

#define AUX_IRQ      (PERIF_BASE + 0x215000)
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
#define PL_IFLS      (PERIF_BASE + 0x201034)
#define PL_IMSC      (PERIF_BASE + 0x201038)
#define PL_ICR       (PERIF_BASE + 0x201044)

#define BAUDIOS 115200

static int lista;
static const char *patas = "ninguna";
static int lee_pl011;			/* 1: la PL011 está en las patas */

/* lo recibido: la interrupción mete, el bucle saca */
#define COLA 1024
static volatile u8 cola[COLA];
static volatile u32 cola_mete, cola_saca, perdidos;
static u32 vacias;		/* interrupciones de la mini-UART sin nada */

/* lo escrito antes de tener pantalla, para repetirlo en ella */
static char registro[4096];
static u32 registro_n;
static void (*eco)(char c);

/* qué función tienen las patas GPIO 14 y 15 (GPFSEL1, bits 12-17) */
static u32 funcion_patas(void)
{
	u32 f = lee32(GPFSEL1);
	return ((f >> 12) & 7) | (((f >> 15) & 7) << 4);
}

void serie_inicia(u32 reloj_core, u32 reloj_uart)
{
	/* S-5 (0.0.7): desde cero, sin suponer cómo quedó (un núcleo cargado
	 * en caliente hereda las UART del anterior): sus interrupciones,
	 * apagadas hasta que se configuren abajo */
	if (lee32(AUX_ENABLES) & 1)
		escribe32(AUX_MU_IER, 0);
	escribe32(PL_IMSC, 0);
	lee_pl011 = 0;
	u32 f = funcion_patas();
	if (f == 0x22)			/* 010 = ALT5 en las dos */
		patas = "mini-UART (GPIO 14/15)";
	else if (f == 0x44) {		/* 100 = ALT0 en las dos */
		patas = "PL011 (GPIO 14/15)";
		lee_pl011 = 1;
	} else {
		/* enable_uart=0 o nada: a la mini-UART, como la 3B+ de fábrica */
		u32 s = lee32(GPFSEL1);
		s &= ~((7u << 12) | (7u << 15));
		s |= (2u << 12) | (2u << 15);
		escribe32(GPFSEL1, s);
		patas = "mini-UART (GPIO 14/15, puesta por Hispa-ARM)";
	}
	/* resistencia hacia arriba en 14 y 15 (la línea serie en reposo está
	 * en alto): GPPUD, esperar 150 ciclos, el reloj de las dos patas */
	escribe32(GPPUD, 2);
	espera_us(5);
	escribe32(GPPUDCLK0, (1u << 14) | (1u << 15));
	espera_us(5);
	escribe32(GPPUD, 0);
	escribe32(GPPUDCLK0, 0);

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
	while (lee32(AUX_MU_LSR) & 1)	/* lo que hubiera de antes, fuera */
		(void)lee32(AUX_MU_IO);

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

	/* recibir por interrupción, solo de la que está en las patas */
	if (lee_pl011) {
		escribe32(PL_IFLS, 0);			/* avisar con 1/8 de la cola */
		escribe32(PL_IMSC, (1 << 4) | (1 << 6));	/* recibido y «tiempo» */
		escribe32(IRQ_ACTIVA2, 1u << (57 - 32));
	} else {
		/* AUX_MU_IER: bit 0 = avisar al recibir; los bits 3:2 tienen
		 * que ir a 1 para que llegue la interrupción (fe de erratas
		 * del BCM2835) */
		escribe32(AUX_MU_IER, 0x0D);
		escribe32(IRQ_ACTIVA1, 1u << 29);
	}
	lista = 1;
}

void serie_reajusta(u32 reloj_core)
{
	if (!lista || !reloj_core)
		return;
	serie_espera_vacia();
	escribe32(AUX_MU_BAUD, (reloj_core + 4 * BAUDIOS) / (8 * BAUDIOS) - 1);
}

void serie_espera_vacia(void)
{
	/* mini-UART: bit 6 de LSR, el emisor parado; PL011: BUSY */
	for (int i = 0; i < 500000 && !(lee32(AUX_MU_LSR) & 0x40); i++)
		;
	for (int i = 0; i < 500000 && (lee32(PL_FR) & (1 << 3)); i++)
		;
}

/* solo por la PL011 (en QEMU, el primer -serial, que va a un archivo) */
void serie_solo_pl011(const char *s)
{
	if (!lista)
		return;
	for (; *s; s++) {
		for (int i = 0; i < 200000 && (lee32(PL_FR) & 0x20); i++)
			;
		escribe32(PL_DR, (u8)*s);
	}
}

const char *serie_patas(void) { return patas; }
const char *serie_consola(void) { return lee_pl011 ? "PL011" : "mini-UART"; }

static void mete(u32 c)
{
	u32 sig = (cola_mete + 1) % COLA;
	if (sig == cola_saca) {
		perdidos++;
		return;
	}
	cola[cola_mete] = (u8)c;
	barrera();
	cola_mete = sig;
}

static int vacia_mini(void)
{
	int k = 0;
	for (; k < 64 && (lee32(AUX_MU_LSR) & 1); k++)
		mete(lee32(AUX_MU_IO) & 0xFF);
	return k;
}

void serie_irq(void)
{
	if (!lee_pl011 && (lee32(IRQ_PEND1) & (1u << 29)) && (lee32(AUX_IRQ) & 1)) {
		/* si avisa sin traer nada (sería la de «emisor vacío»), tras
		 * muchas seguidas se apaga y se lee solo por sondeo: mejor eso
		 * que quedarse atrapado en la interrupción */
		if (vacia_mini())
			vacias = 0;
		else if (++vacias > 10000)
			escribe32(AUX_MU_IER, 0);
	}
	if (lee_pl011 && (lee32(IRQ_PEND2) & (1u << (57 - 32)))) {
		for (int i = 0; i < 64 && !(lee32(PL_FR) & 0x10); i++) {
			u32 d = lee32(PL_DR);
			if (!(d & 0xF00))	/* sin error de trama, paridad, rotura... */
				mete(d & 0xFF);
		}
		escribe32(PL_ICR, (1 << 4) | (1 << 6) | (0xF << 7));
	}
}

/* desde el bucle: lo que haya en la cola de la UART y no haya llegado por
 * interrupción (por si en alguna placa no llegara) */
void serie_sondea(void)
{
	if (!lista)
		return;
	irq_cierra();
	if (lee_pl011) {
		for (int i = 0; i < 64 && !(lee32(PL_FR) & 0x10); i++) {
			u32 d = lee32(PL_DR);
			if (!(d & 0xF00))
				mete(d & 0xFF);
		}
	} else
		vacia_mini();
	irq_abre();
}

int serie_hay(void) { return cola_saca != cola_mete; }
u32 serie_perdidos(void) { return perdidos; }

int serie_lee(void)
{
	if (cola_saca == cola_mete)
		return -1;
	u8 c = cola[cola_saca];
	barrera();
	cola_saca = (cola_saca + 1) % COLA;
	return c;
}

void serie_conecta_eco(void (*f)(char c))
{
	for (u32 i = 0; i < registro_n; i++)
		f(registro[i]);
	registro_n = sizeof registro;	/* ya no se guarda más */
	eco = f;
}

void serie_desconecta_eco(void) { eco = 0; }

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
	if (eco)
		eco(c);
	else if (registro_n < sizeof registro)
		registro[registro_n++] = c;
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
