/* excepcion.c - lo que pasa cuando el procesador salta a un vector que no es
 * la interrupción del temporizador: se dice en español qué ha pasado
 * (síncrona, IRQ, FIQ o SError; desde dónde; la clase de ESR), la dirección
 * de la instrucción (ELR) y la de memoria que falló (FAR), por la serie y en
 * pantalla, y el núcleo se para con el LED parpadeando deprisa.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

int pantalla_lista;

static const char *const tipos[4] = { "síncrona", "IRQ", "FIQ", "SError" };
static const char *const desde[4] = {
	"del mismo nivel (EL1) con la pila de EL0",
	"del mismo nivel (EL1) con su pila",
	"de un nivel inferior en 64 bits",
	"de un nivel inferior en 32 bits",
};

static const char *clase(u32 ec)
{
	switch (ec) {
	case 0x00: return "instrucción desconocida";
	case 0x01: return "WFI o WFE atrapada";
	case 0x07: return "coma flotante o SIMD sin permiso";
	case 0x0E: return "estado de ejecución no válido";
	case 0x15: return "llamada al sistema (SVC)";
	case 0x18: return "instrucción de sistema (MSR/MRS) atrapada";
	case 0x20: return "aborto al leer instrucción de un nivel inferior";
	case 0x21: return "aborto al leer instrucción (mismo nivel)";
	case 0x22: return "contador de programa desalineado";
	case 0x24: return "aborto de datos de un nivel inferior";
	case 0x25: return "aborto de datos (mismo nivel)";
	case 0x26: return "pila desalineada";
	case 0x2C: return "excepción de coma flotante";
	case 0x2F: return "SError";
	case 0x30: case 0x31: return "punto de parada de hardware";
	case 0x32: case 0x33: return "paso a paso";
	case 0x34: case 0x35: return "punto de vigilancia";
	case 0x3C: return "instrucción BRK";
	default:   return "otra clase (mira el manual de ARM)";
	}
}

void excepcion(u64 tipo, u64 esr, u64 elr, u64 far, u64 spsr, u64 lr, u64 sp)
{
	u32 ec = (u32)(esr >> 26) & 0x3F;
	char l[6][160];
	serie_desconecta_eco();		/* la pantalla la pinta esto, en rojo */
	formato(l[0], 160, "EXCEPCIÓN %s %s", tipos[tipo & 3], desde[(tipo >> 2) & 3]);
	formato(l[1], 160, "Clase 0x%02x: %s (ESR=0x%08x)", ec, clase(ec), (u32)esr);
	formato(l[2], 160, "Dirección de la instrucción (ELR): 0x%016lx", elr);
	formato(l[3], 160, "Dirección de memoria (FAR):        0x%016lx", far);
	formato(l[4], 160, "Vuelta (LR): 0x%016lx   pila (SP): 0x%016lx", lr, sp);
	formato(l[5], 160, "Estado (SPSR): 0x%08x.  El núcleo se ha parado.", (u32)spsr);
	serie_texto("\n*** ");
	for (int i = 0; i < 6; i++) {
		serie_texto(l[i]);
		serie_texto(i == 5 ? "\n" : "\n    ");
	}
	if (pantalla_lista) {
		int e = pant.ancho >= 1280 ? 2 : 1;
		int alto = (6 * 20 + 24) * e;
		int y = (int)pant.alto - alto - 8 * e;
		u32 rojo = color(170, 20, 20), blanco = color(255, 255, 255);
		rect(0, y, (int)pant.ancho, alto, rojo);
		for (int i = 0; i < 6; i++)
			texto(12 * e, y + (12 + i * 20) * e, l[i], e, blanco, rojo);
	}
	/* parada: el LED, deprisa (5 veces por segundo), para verlo sin pantalla */
	for (int i = 0;; i++) {
		led_pon(i & 1);
		espera_us(100000);
	}
}
