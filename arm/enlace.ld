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
	.data : ALIGN(16) {
		__datos_inicio = .;		/* (etapa 2) hasta aquí, el código y las constantes */
		*(.data .data.*)
		. = ALIGN(16);
		QUAD(0x4E49462D41505348)	/* «HSPA-FIN»: el final de kernel8.img */
		QUAD(0)
		__imagen_fin = .;
	}
	.bss (NOLOAD) : ALIGN(16) {
		__bss_inicio = .;
		*(.bss .bss.*) *(COMMON)
		. = ALIGN(16);
		__bss_fin = .;
	}
	. = ALIGN(16);
	. += 0x10000;			/* 64 KiB de pila para el núcleo 0 */
	__pila_cima = .;
	/* K-6 (0.0.7): el mapa de memoria, con aserciones y no de palabra. El
	 * núcleo entero (imagen + BSS + pila) cabe antes de 0x00880000, que es
	 * hasta donde copia y borra el trampolín de la carga por red; el sello
	 * está en 0x80040; la pila, encima del BSS (por encima de 0x80000). */
	ASSERT(__pila_cima <= 0x00880000, "el nucleo (con BSS y pila) pasa de 0x00880000")
	ASSERT(sello == 0x80040, "el sello no esta en 0x80040")
	ASSERT(__bss_fin + 0x10000 == __pila_cima, "la pila no esta encima del BSS")
	ASSERT(__imagen_fin - 0x80000 <= 0x100000, "kernel8.img pasa de 1 MiB (el tope de un paquete)")
	ASSERT(trampolin_fin - trampolin <= 0x1000, "el trampolin no cabe en su pagina")
	/DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
