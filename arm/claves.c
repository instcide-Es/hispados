/* claves.c - las dos claves públicas fijas de la carga por red firmada de
 * Hispa-ARM (0.0.7), y nada más.
 *
 * Las de VERDAD se pegan en claves_placa.h (tools/arm_clave.py incrusta); las
 * de PRUEBAS (pruebas/claves_pruebas.h, con su privada en el árbol) solo las
 * llevan los núcleos de QEMU (make CLAVES=pruebas): con ellas no hay imagen
 * para la placa ni se prepara nada para firmar.
 *
 * A-1 de la auditoría del código: las dos claves van JUNTAS en la imagen,
 * detrás de una marca de 16 octetos («HISPA-CLAVES-1» y dos ceros): primero
 * la principal, luego la de reserva. Así las herramientas
 * (tools/arm_paquete.py: claves_de_dentro) dicen sin duda de qué claves SE
 * FÍA un kernel8.img antes de hacer la imagen o de pedir su firma. El núcleo
 * no tiene otra copia de las claves: actualiza.c las lee de aquí. Van en su
 * propio .c para que el compilador no las mezcle con el código (un núcleo
 * con otras claves solo cambia en estos 64 octetos).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "actualiza.h"

#ifdef CLAVES_PRUEBAS
#include "pruebas/claves_pruebas.h"
MARCA_NO_PLACA(marca_claves_pruebas, "claves de pruebas");
const int claves_son_de_pruebas = 1;
#else
#include "claves_placa.h"
const int claves_son_de_pruebas = 0;
#endif

const BloqueClaves bloque_claves = {
	"HISPA-CLAVES-1",
	{ CLAVE_PRINCIPAL, CLAVE_RESERVA },
};
