/* tiempo.c - el temporizador genérico de ARM (el contador del sistema y el
 * temporizador físico de EL1), su interrupción por el controlador local del
 * BCM2836/7 (0x40000000) y el LED de actividad, que parpadea desde la
 * interrupción: si algo se cuelga en la pantalla o en el buzón, el LED sigue
 * diciendo que el núcleo vive.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

#define CORE0_TIMER_IRQCNTL (LOCAL_BASE + 0x40)
#define CORE0_IRQ_SOURCE    (LOCAL_BASE + 0x60)

volatile u64 tics;
static u64 frecuencia;
static u64 periodo;
static int led_directo = -1;	/* 1: GPIO 29; 0: por el buzón; -1: aún no */
static volatile int led_estado;

u64 reloj_frecuencia(void)
{
	if (!frecuencia) {
		u64 f;
		__asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
		frecuencia = f ? f : 19200000;	/* la Pi 3: 19,2 MHz */
	}
	return frecuencia;
}

u64 reloj_cuenta(void)
{
	u64 c;
	__asm__ volatile("isb; mrs %0, cntpct_el0" : "=r"(c) :: "memory");
	return c;
}

void espera_us(u32 us)
{
	u64 fin = reloj_cuenta() + reloj_frecuencia() * us / 1000000;
	while (reloj_cuenta() < fin)
		;
}

void reloj_interrupciones(int por_segundo)
{
	periodo = reloj_frecuencia() / (u64)por_segundo;
	__asm__ volatile("msr cntp_tval_el0, %0" :: "r"(periodo));
	__asm__ volatile("msr cntp_ctl_el0, %0" :: "r"((u64)1));	/* encendido, sin tapar */
	escribe32(CORE0_TIMER_IRQCNTL, 1 << 1);		/* CNTPNSIRQ -> IRQ del núcleo 0 */
	irq_abre();
}

void led_inicia(int directo)
{
	led_directo = directo;
	if (directo) {			/* GPIO 29, salida (GPFSEL2 bits 27-29) */
		u32 s = lee32(GPFSEL2);
		s &= ~(7u << 27);
		s |= 1u << 27;
		escribe32(GPFSEL2, s);
	}
	led_pon(1);
}

void led_pon(int encendido)
{
	led_estado = encendido;
	if (led_directo == 1)
		escribe32(encendido ? GPSET0 : GPCLR0, 1u << 29);
	else if (led_directo == 0)
		buzon_gpio_expansor(130, (u32)encendido);
}

void irq_atiende(void)
{
	u32 fuente = lee32(CORE0_IRQ_SOURCE);
	if (fuente & (1 << 1)) {
		__asm__ volatile("msr cntp_tval_el0, %0" :: "r"(periodo));
		tics++;
		/* el LED de la 3B+ va directo y se puede tocar desde aquí; el de
		 * la 3B va por el buzón y lo mueve el bucle de principal() */
		if (led_directo == 1)
			led_pon((tics & 7) < 4);	/* 8 tics por segundo: 1 Hz */
	}
}
