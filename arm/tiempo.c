/* tiempo.c - el temporizador genérico de ARM (el contador del sistema y el
 * temporizador físico de EL1), su interrupción por el controlador local del
 * BCM2836/7 (0x40000000) y el LED de actividad, que parpadea desde la
 * interrupción: si algo se cuelga en la pantalla o en el buzón, el LED sigue
 * diciendo que el núcleo vive. La interrupción de la GPU (la de la serie)
 * llega por el mismo controlador local y se pasa a serie_irq().
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

#define CORE0_TIMER_IRQCNTL (LOCAL_BASE + 0x40)
#define CORE0_IRQ_SOURCE    (LOCAL_BASE + 0x60)

volatile u64 tics;
static u64 frecuencia;
static u64 periodo;
static int led_directo = -1;	/* 1: GPIO 29; 0: por el buzón; -1: aún no */
static volatile int led_estado;
static volatile int modo_led = LED_PARPADEA;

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

u64 segundos_encendido(void)
{
	return reloj_cuenta() / reloj_frecuencia();	/* empieza al encender */
}

void reloj_para(void)
{
	__asm__ volatile("msr cntp_ctl_el0, %0" :: "r"((u64)0));
	escribe32(CORE0_TIMER_IRQCNTL, 0);
}

/* S-5 (0.0.7): no se supone el estado «de fábrica». Un núcleo cargado en
 * caliente hereda lo que dejó el anterior; y el que va a saltar lo deja todo
 * apagado. Todas las fuentes de interrupción, fuera: el temporizador, su
 * camino en el controlador local y las de los periféricos en el controlador
 * de la GPU (los registros «desactiva» 1, 2 y el básico). */
#define IRQ_DESACTIVA1 (PERIF_BASE + 0xB21C)
#define IRQ_DESACTIVA2 (PERIF_BASE + 0xB220)
#define IRQ_DESACTIVA_B (PERIF_BASE + 0xB224)
#define IRQ_FIQ        (PERIF_BASE + 0xB20C)
void irq_desde_cero(void)
{
	__asm__ volatile("msr daifset, #0xf" ::: "memory");
	reloj_para();
	escribe32(IRQ_FIQ, 0);
	escribe32(IRQ_DESACTIVA1, 0xFFFFFFFFu);
	escribe32(IRQ_DESACTIVA2, 0xFFFFFFFFu);
	escribe32(IRQ_DESACTIVA_B, 0xFFFFFFFFu);
	barrera();
}

void reloj_interrupciones(int por_segundo)
{
	periodo = reloj_frecuencia() / (u64)por_segundo;
	__asm__ volatile("msr cntp_tval_el0, %0" :: "r"(periodo));
	__asm__ volatile("msr cntp_ctl_el0, %0" :: "r"((u64)1));	/* encendido, sin tapar */
	escribe32(CORE0_TIMER_IRQCNTL, 1 << 1);		/* CNTPNSIRQ -> IRQ del núcleo 0 */
	irq_abre();
}

/* el «flujo de eventos» del temporizador genérico (CNTKCTL_EL1: EVNTEN,
 * bit 2; EVNTI, bits 7:4, el bit del contador que lo dispara): con el bit
 * 13 (cada 16384 cuentas, ~0,85 ms a 19,2 MHz) un wfe despierta solo, y el
 * bucle sondea el USB sin dar vueltas a lo loco (manual de arquitectura
 * ARMv8-A de Arm, «Event streams») */
void reloj_eventos(void)
{
	u64 k;
	__asm__ volatile("mrs %0, cntkctl_el1" : "=r"(k));
	k &= ~(u64)0xFC;
	k |= (1u << 2) | (13u << 4);
	__asm__ volatile("msr cntkctl_el1, %0; isb" :: "r"(k));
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

void led_modo(int modo)
{
	modo_led = modo;
	if (modo == LED_ENCENDIDO)
		led_pon(1);
	else if (modo == LED_APAGADO)
		led_pon(0);
}

int led_modo_actual(void) { return modo_led; }

/* La 3B: el LED va por el buzón, así que lo mueve el bucle (y solo se llama
 * al buzón cuando cambia). La 3B+ lo hace en la interrupción. */
void led_actualiza(u64 cuenta)
{
	if (led_directo != 0 || modo_led != LED_PARPADEA)
		return;
	int quiere = ((cuenta * 2) / reloj_frecuencia()) & 1 ? 0 : 1;
	if (quiere != led_estado)
		led_pon(quiere);
}

void irq_atiende(void)
{
	u32 fuente = lee32(CORE0_IRQ_SOURCE);
	if (fuente & (1 << 1)) {
		__asm__ volatile("msr cntp_tval_el0, %0" :: "r"(periodo));
		tics++;
		/* el LED de la 3B+ va directo y se puede tocar desde aquí; el de
		 * la 3B va por el buzón y lo mueve el bucle de principal() */
		if (led_directo == 1 && modo_led == LED_PARPADEA)
			led_pon((tics & 7) < 4);	/* 8 tics por segundo: 1 Hz */
	}
	if (fuente & (1 << 8))		/* la de la GPU: los periféricos */
		serie_irq();
}
