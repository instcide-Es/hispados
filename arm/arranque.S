/* arranque.S - la entrada de Hispa-ARM (etapa 0) en la Raspberry Pi 3.
 *
 * El firmware de la GPU (start.elf) carga kernel8.img en 0x80000 y salta aquí
 * en EL2 (o en EL3 si config.txt no trae el «armstub»; QEMU entra en EL2). Los
 * núcleos 1, 2 y 3 se quedan dormidos (wfe); el 0 baja a EL1, pone la pila,
 * vacía el BSS, pone los vectores y llama a principal() en C.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */

	.section ".text.arranque", "ax"
	.globl _start
_start:
	mov	x20, x0			// el firmware deja aquí el árbol de dispositivos (DTB)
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
4:	mov	x0, x19				// principal(nivel_de_entrada, dtb)
	mov	x1, x20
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
