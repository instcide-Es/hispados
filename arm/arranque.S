/* arranque.S - la entrada de Hispa-ARM (etapa 0) en la Raspberry Pi 3.
 *
 * El firmware de la GPU (start.elf) carga kernel8.img en 0x80000 y salta aquí
 * en EL2 (o en EL3 si config.txt no trae el «armstub»; QEMU entra en EL2). Los
 * núcleos 1, 2 y 3 se quedan dormidos (wfe); el 0 baja a EL1, pone la pila,
 * vacía el BSS, pone los vectores y llama a principal() en C.
 *
 * 0.0.7 (carga por red firmada):
 *  - en 0x80040 va el SELLO (la serie, la placa, la versión, lo que ocupa):
 *    lo lee quien arma y quien comprueba un paquete, y es como el núcleo en
 *    marcha sabe su propia serie;
 *  - un núcleo cargado «en caliente» por otro entra aquí mismo, ya en EL1,
 *    con x0 = árbol de dispositivos, x1 = «HISPAKEX» y x2 = el bloque de
 *    traspaso (el firmware y QEMU entran con x1 = x2 = 0): se guardan y se
 *    pasan a principal(), que no se los cree a ciegas (K-7);
 *  - el TRAMPOLÍN, que el núcleo viejo copia a 0x00F01000 para que copie el
 *    nuevo a 0x80000 y salte a él.
 * La PILA está ENCIMA del BSS (enlace.ld: __pila_cima), nunca por debajo de
 * 0x80000: Hispa-ARM no escribe en lo del armstub.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "version.h"

	.section ".text.arranque", "ax"
	.globl _start
_start:
	b	inicio
	.balign	0x40, 0			// el sello, en un sitio fijo: 0x40
	.globl	sello
sello:
	.ascii	"HISPASELLO"
	.2byte	HISPA_ARM_PROTOCOLO_TRASPASO
	.4byte	0x00283700		// la placa: BCM2837 (Pi 3B y 3B+)
	.8byte	HISPA_ARM_SERIE
	.2byte	HISPA_ARM_MAYOR, HISPA_ARM_MENOR, HISPA_ARM_PARCHE
	.2byte	1			// arquitectura: aarch64
	.4byte	__pila_cima - _start	// lo que ocupa en memoria (imagen + BSS + pila)
	.4byte	__imagen_fin - _start	// lo que mide kernel8.img
	.fill	24, 1, 0		// reservado
inicio:
	msr	daifset, #0xf		// S-5: nada de fiarse de cómo llegue
	mov	x20, x0			// el árbol de dispositivos (DTB)
	mov	x21, x1			// 0, o «HISPAKEX» si se entra en caliente
	mov	x22, x2			// y entonces, el bloque de traspaso
	mrs	x1, mpidr_el1
	and	x1, x1, #0xFF		// Aff0: el número de núcleo
	cbz	x1, 2f
1:	wfe				// los otros tres, a esperar (etapa 3:
	b	1b			// el planificador los despertará)

2:	mrs	x19, CurrentEL		// x19 = en qué nivel entramos (se guarda)
	lsr	x19, x19, #2
	and	x19, x19, #3
	cmp	x19, #3
	b.eq	desde_el3
	cmp	x19, #2
	b.eq	desde_el2
	b	en_el1			// ya en EL1 (no pasa en la Pi, pero vale)

desde_el3:
	// Sin armstub: EL3 -> EL1 directo, en 64 bits y no seguro.
	mov	x0, #(1 << 10) | (1 << 0)	// SCR_EL3: RW=1 (EL2/EL1 en 64), NS=1
	msr	scr_el3, x0
	bl	prepara_el2
	mov	x0, #0x3C5			// EL1h, DAIF tapadas
	msr	spsr_el3, x0
	adr	x0, en_el1
	msr	elr_el3, x0
	eret

desde_el2:
	bl	prepara_el2
	mov	x0, #0x3C5			// EL1h, DAIF tapadas
	msr	spsr_el2, x0
	adr	x0, en_el1
	msr	elr_el2, x0
	eret

	// Lo que EL2 deja preparado para EL1 (vale desde EL3 y desde EL2).
prepara_el2:
	mrs	x0, cnthctl_el2
	orr	x0, x0, #3			// EL1 lee el contador y usa el temporizador físico
	msr	cnthctl_el2, x0
	msr	cntvoff_el2, xzr
	mov	x0, #(1 << 31)			// HCR_EL2: RW=1, EL1 en 64 bits; sin trampas
	msr	hcr_el2, x0
	mov	x0, #0x33FF			// CPTR_EL2: no atrapar la coma flotante
	msr	cptr_el2, x0
	msr	hstr_el2, xzr
	mrs	x0, midr_el1			// lo que verá EL1 como su procesador
	msr	vpidr_el2, x0
	mrs	x0, mpidr_el1
	msr	vmpidr_el2, x0
	ldr	x0, =0x30D00800			// SCTLR_EL1: sin MMU ni cachés (etapa 3)
	msr	sctlr_el1, x0
	ret

en_el1:
	msr	daifset, #0xf
	mov	x0, #(3 << 20)			// CPACR_EL1: coma flotante sin trampas
	msr	cpacr_el1, x0
	ic	iallu				// la caché de instrucciones, limpia y
	dsb	ish				// encendida (con la MMU apagada se puede:
	isb					// el código no cambia; los datos siguen sin
	mrs	x0, sctlr_el1			// caché hasta la etapa 3, y así el buzón y
	orr	x0, x0, #(1 << 12)		// la GPU ven lo mismo que el procesador)
	msr	sctlr_el1, x0
	isb
	ldr	x0, =__pila_cima
	mov	sp, x0
	ldr	x0, =vectores
	msr	vbar_el1, x0
	isb
	ldr	x0, =__bss_inicio		// vaciar el BSS (alineado a 16)
	ldr	x1, =__bss_fin
3:	cmp	x0, x1
	b.hs	4f
	stp	xzr, xzr, [x0], #16
	b	3b
4:	mov	x0, x19				// principal(nivel_de_entrada, dtb, magia, bloque)
	mov	x1, x20
	mov	x2, x21
	mov	x3, x22
	bl	principal
5:	wfe
	b	5b

/* ---- Los vectores de excepción de EL1: 4 grupos x 4 tipos, 0x80 cada uno.
 * Todos guardan los registros y llaman a excepcion() en C, que dice el tipo y
 * la dirección por la serie y en pantalla, salvo la IRQ del nivel actual (la
 * del temporizador), que va a irq_atiende() y vuelve. */
	.macro	guarda
	sub	sp, sp, #(18 * 16)
	stp	x0, x1, [sp, #16 * 0]
	stp	x2, x3, [sp, #16 * 1]
	stp	x4, x5, [sp, #16 * 2]
	stp	x6, x7, [sp, #16 * 3]
	stp	x8, x9, [sp, #16 * 4]
	stp	x10, x11, [sp, #16 * 5]
	stp	x12, x13, [sp, #16 * 6]
	stp	x14, x15, [sp, #16 * 7]
	stp	x16, x17, [sp, #16 * 8]
	stp	x18, x29, [sp, #16 * 9]
	mrs	x0, elr_el1
	mrs	x1, spsr_el1
	stp	x30, x0, [sp, #16 * 10]
	str	x1, [sp, #16 * 11]
	.endm

	.macro	vector tipo
	.balign	0x80
	guarda
	mov	x0, #\tipo
	b	vector_comun
	.endm

	.section ".text.vectores", "ax"
	.balign	0x800
	.globl	vectores
vectores:
	vector	0	// EL actual con SP_EL0: síncrona
	vector	1	//                       IRQ
	vector	2	//                       FIQ
	vector	3	//                       SError
	vector	4	// EL actual con SP_ELx: síncrona
	.balign	0x80	//                       IRQ (la del temporizador)
	guarda
	b	vector_irq
	vector	6	//                       FIQ
	vector	7	//                       SError
	vector	8	// EL inferior, 64 bits: síncrona
	vector	9
	vector	10
	vector	11
	vector	12	// EL inferior, 32 bits
	vector	13
	vector	14
	vector	15

vector_comun:
	mrs	x1, esr_el1
	mrs	x2, elr_el1
	mrs	x3, far_el1
	mrs	x4, spsr_el1
	ldr	x5, [sp, #16 * 10]	// x30: a dónde iba a volver
	add	x6, sp, #(18 * 16)	// la pila de antes
	bl	excepcion		// no vuelve
6:	wfe
	b	6b

vector_irq:
	bl	irq_atiende
	ldp	x30, x0, [sp, #16 * 10]
	ldr	x1, [sp, #16 * 11]
	msr	elr_el1, x0
	msr	spsr_el1, x1
	ldp	x0, x1, [sp, #16 * 0]
	ldp	x2, x3, [sp, #16 * 1]
	ldp	x4, x5, [sp, #16 * 2]
	ldp	x6, x7, [sp, #16 * 3]
	ldp	x8, x9, [sp, #16 * 4]
	ldp	x10, x11, [sp, #16 * 5]
	ldp	x12, x13, [sp, #16 * 6]
	ldp	x14, x15, [sp, #16 * 7]
	ldp	x16, x17, [sp, #16 * 8]
	ldp	x18, x29, [sp, #16 * 9]
	add	sp, sp, #(18 * 16)
	eret

/* ---- El trampolín (0.0.7) ----
 * El núcleo viejo, con todo parado (interrupciones, reloj, el DMA del USB),
 * el paquete comprobado otra vez y el vigilante ya armado, copia esto a
 * 0x00F01000 y salta ahí con:
 *   x0 = de dónde (la imagen, en el búfer de recepción)
 *   x1 = a dónde (0x80000)          x2 = octetos de la imagen
 *   x3 = lo que ocupa en memoria    x4 = el árbol de dispositivos
 *   x5 = «HISPAKEX»                 x6 = el bloque de traspaso
 * Es independiente de la posición, no usa pila ni datos de fuera. Aunque todo
 * venga de un paquete firmado, VUELVE A MIRAR (K-6) que el destino es 0x80000,
 * que destino + tamaño en memoria no pasa de 0x00880000 y que la imagen cabe
 * en ese tamaño; si no cuadra, no copia nada y se queda aquí: el vigilante
 * reinicia la placa y arranca la versión de la tarjeta. Copia la imagen, pone
 * a cero el resto, limpia la caché de instrucciones y entra en el núcleo nuevo
 * en EL1 con todo tapado, como dice el protocolo de traspaso 1.
 *
 * OJO (A-6 de la auditoría): aquí NO hay mantenimiento de la caché de datos
 * porque hoy el núcleo corre sin MMU y sin caché de datos (SCTLR_EL1.M = 0 y
 * .C = 0): lo copiado ya está en la memoria. El día que se enciendan, ANTES
 * del «ic iallu» hay que vaciar la caché de datos de lo copiado (dc cvau/civac
 * por líneas, o apagarla y vaciarla entera) y entregar el núcleo nuevo con
 * la MMU y la caché apagadas. Mientras eso no esté hecho, «actualiza arranca»
 * (actualiza.c, o_arranca) SE NIEGA a saltar si ve M o C encendidas. */
	.section ".text.trampolin", "ax"
	.balign	8
	.globl	trampolin, trampolin_fin
trampolin:
	msr	daifset, #0xf
	mov	x9, #0x80000			// MAPA_NUCLEO
	cmp	x1, x9
	b.ne	9f
	mov	x10, #0x880000			// MAPA_NUCLEO_FIN
	adds	x11, x1, x3			// x11 = hasta dónde ocupa
	b.cs	9f
	cmp	x11, x10
	b.hi	9f
	cmp	x2, x3
	b.hi	9f
	cbz	x2, 9f
	mov	x12, x1
	mov	x13, x0
	mov	x14, x2
1:	ldrb	w15, [x13], #1			// la imagen
	strb	w15, [x12], #1
	subs	x14, x14, #1
	b.ne	1b
2:	cmp	x12, x11			// y ceros hasta el final de lo suyo
	b.hs	3f
	strb	wzr, [x12], #1
	b	2b
3:	dsb	sy
	ic	iallu
	dsb	ish
	isb
	mov	x0, x4
	mov	x1, x5
	mov	x2, x6
	mov	x3, xzr
	br	x9
9:	wfe					// no cuadra: el vigilante reinicia
	b	9b
trampolin_fin:
