/* consola.h - (CONSOLAS) lo que une una consola emulada (nes.c: Hispa-Nes;
 * sms.c: Hispa-System) con su ventana de Hispa-Pentium (frontal.c) y con las
 * pruebas en el anfitrión (prueba/). Las consolas no llaman al sistema: solo
 * usan memoria propia (tablas estáticas), memcpy y memset; así se compilan
 * igual para Hispa-Pentium (-ffreestanding, -march=i586) y como programa de
 * Linux para las pruebas. Sin coma flotante en lo que corre en cada cuadro.
 * Traducido a C de nuestro propio código de Hispa-386 (programas/hispanes/ y
 * programas/hispasms/, programas/comun/z80.inc y psg.inc).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef CONSOLA_H
#define CONSOLA_H
#include <stdint.h>

typedef uint8_t c_u8;
typedef uint16_t c_u16;
typedef uint32_t c_u32;
typedef int16_t c_i16;

/* los botones de un mando, los mismos para las dos consolas */
#define CB_ARRIBA 0x01
#define CB_ABAJO 0x02
#define CB_IZQ 0x04
#define CB_DER 0x08
#define CB_A 0x10		/* NES: A; SMS: el botón 2 (el de la derecha) */
#define CB_B 0x20		/* NES: B; SMS: el botón 1 (el de la izquierda) */
#define CB_SELECT 0x40		/* NES: Select; SMS: (nada) */
#define CB_START 0x80		/* NES: Start; SMS: el botón de pausa de la consola (la NMI, al pulsarlo) */

struct consola {
	const char *nombre;		/* «Hispa-Nes», «Hispa-System» */
	const char *extension;		/* «NES», «SMS» (sin punto) */
	int an, al;			/* la imagen: 256 x 240; 256 x 192 */
	/* el cartucho (la memoria es del que llama y sigue suya mientras esté
	 * puesto: la consola no la copia ni la libera). 0 bien; si no, el
	 * motivo, en español, en «error» («El cartucho pide el tipo 5, que
	 * Hispa-Nes aún no tiene») */
	int (*cargar)(const c_u8 *rom, c_u32 largo, char *error, int cabe);
	void (*reiniciar)(void);	/* el botón de «reset» */
	void (*cuadro)(c_u32 mando1, c_u32 mando2);	/* un cuadro entero (CB_*) */
	const c_u32 *(*imagen)(void);	/* el último cuadro: an x al, 0x00RRGGBB */
	const c_u8 *(*puntos)(void);	/* el mismo, con el número de color de cada punto (NES 0-63; SMS 0-63, BBGGRR), para comparar con las imágenes guardadas de tests/hispanes/esperado y tests/hispasms/esperado */
	c_u32 (*hz_mil)(void);		/* cuadros por segundo x 1000 (60099; SMS 59922 o, en PAL, 49701) */
	void (*sonido_hz)(c_u32 hz);	/* la frecuencia de las muestras (de 8.000 a 48.000) */
	int (*sonido)(c_i16 *d, int cabe);	/* lo que se ha hecho desde la vez anterior: mono, 16 bits con signo; da cuántas */
	c_u8 *(*pila)(c_u32 *largo);	/* la RAM con pila del cartucho (0 si no la lleva: SMS, si el juego no la ha encendido nunca) */
	c_u32 (*pila_cambios)(void);	/* un número que cambia con cada escritura en ella */
	/* «pal» (SMS: 1, 313 líneas y 50 Hz; 0, NTSC), «mapeador» (SMS: 0 solo,
	 * 1 Sega, 2 Codemasters): antes de cargar o de reiniciar. Da 0 si no la sabe */
	int (*opcion)(const char *clave, int valor);
	const char *(*descripcion)(void);	/* para la barra: «iNES, tipo 4 (MMC3), 256 KB» */
};

extern const struct consola consola_nes, consola_sms, consola_zx;
#endif
