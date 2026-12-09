/* wddm_acpi.h - ACPICA64.BIN (Hispa-64, WDDM etapa W2): el ACPI de UN
 * aparato PCI para el driver de gráficos del fabricante (WDDMD,
 * docs/64/HISPA-64.md, sección 75). El driver, enjaulado en el anillo 3,
 * no toca ACPI: le pide al núcleo (la llamada 640, operación 20) y el
 * núcleo, con ACPICA, evalúa SOLO métodos de una lista corta y SOLO del
 * aparato de ACPI que corresponde a la tarjeta tomada (o de sus hijos).
 * castel/nucleo64/wddm64.cas y programas/wddm/ tienen lo mismo: si cambia
 * uno, los otros.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef WDDM_ACPI_H
#define WDDM_ACPI_H

#define WA_INFO 1	/* la ruta entera del aparato (texto) */
#define WA_METODO 2	/* evaluar un método: los argumentos y lo devuelto, como listas de «argumentos» */
#define WA_HIJOS 3	/* los hijos (el aparato y TODOS los objetos con nombre de dentro: aparatos, métodos...): por cada uno, marcas (1: tiene cosas dentro), largo del nombre y la ruta entera */

/* estado */
#define WA_BIEN 0
#define WA_SIN_APARATO 1	/* la tarjeta no tiene aparato en ACPI */
#define WA_NO_ESTA 2		/* ese método (o ese hijo) no está */
#define WA_NO_SE_DEJA 3		/* no es de los métodos que se dejan */
#define WA_FALLO 4		/* el método ha fallado (en «cuenta», el código de ACPICA) */
#define WA_NO_CABE 5		/* en «n_sal», lo que haría falta */
#define WA_MAL 6		/* el pedido está mal hecho */

/* hijos: marcas */
#define WA_H_INMEDIATOS 1
#define WA_H_TODOS 2
#define WA_H_FILTRO 4		/* solo los objetos que se llaman «metodo» (de cualquier clase) */

/* un «argumento» (como los de Windows): tipo (0 entero, 1 texto, 2 búfer,
 * 3 paquete: dentro, más argumentos), largo y los datos; ocupa
 * 4 + largo, y 8 como poco */
struct wa_pedido {
	unsigned que;
	unsigned n_cadena;	/* (lo pone el núcleo) los _ADR desde el puente raíz hasta la tarjeta */
	unsigned cadena[6];
	char ruta[20];		/* un hijo, relativo al aparato («DD01», «DD01.SUB0»): vacío, el aparato */
	char metodo[4];
	unsigned n_args;
	unsigned n_ent;		/* octetos de los argumentos, detrás de esto */
	unsigned marcas;
	unsigned estado;	/* <- */
	unsigned n_sal;		/* <- octetos detrás de esto */
	unsigned cuenta;	/* <- cuántos (argumentos devueltos, hijos) */
};

long wddm_acpi(struct wa_pedido *p, unsigned cabe);	/* 0, o -1 si ni la cabecera vale */
#endif
