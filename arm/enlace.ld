/* enlace.ld - el mapa de kernel8.img: se carga en 0x80000 (lo que hace el
 * firmware de la Raspberry con arm_64bit=1 y QEMU -M raspi3b).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
ENTRY(_start)
SECTIONS
{
	. = 0x80000;
	.text : {
		KEEP(*(.text.arranque))
		*(.text.vectores)
		*(.text .text.*)
	}
	.rodata : ALIGN(16) { *(.rodata .rodata.*) }
	.data : ALIGN(16) { *(.data .data.*) }
	.bss (NOLOAD) : ALIGN(16) {
		__bss_inicio = .;
		*(.bss .bss.*) *(COMMON)
		. = ALIGN(16);
		__bss_fin = .;
	}
	. = ALIGN(16);
	. += 0x10000;			/* 64 KiB de pila para el núcleo 0 */
	__pila_cima = .;
	/DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
