/* auich_ficha.c - (CAPA-BSD) la ficha del módulo AUICH.HBD: el controlador
 * «auich» de OpenBSD (el AC'97 de Intel ICH a ICH7, 440MX, SiS 7012, nForce
 * y AMD 768/8111), con el AC'97 de OpenBSD (dev/ic/ac97.c). El controlador
 * va sin tocar (terceros/bsd/openbsd/); esto es lo único nuestro del módulo.
 * Es el que QEMU sabe imitar (-device AC97: 8086:2415): con él se prueba la
 * capa frente a nuestro ac97.c. Sin función de posición, a propósito: así se
 * prueba la cuenta de la capa (bsd/audio.c). auich avisa una vez por cada
 * bloque acabado aunque se le sondee tarde (auich_intr_pipe recorre los que
 * han pasado): HBD_AVISOS_EXACTOS.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <hispa/modulo.h>
extern struct cfdriver auich_cd;
extern const struct cfattach auich_ca;
HISPA_MODULO_BSD("auich", HBD_SONIDO, "OpenBSD b7eb02e1 sys/dev/pci/auich.c + sys/dev/ic/ac97.c", "BSD-2-Clause", "",
		 HBD_AVISOS_EXACTOS, &auich_cd, &auich_ca, 0,
		 {0x8086, 0x25A6}, {0x8086, 0x2698}, {0x8086, 0x2415}, {0x8086, 0x2425}, {0x8086, 0x2445}, {0x8086, 0x2485},
		 {0x8086, 0x24C5}, {0x8086, 0x24D5}, {0x8086, 0x266E}, {0x8086, 0x27DE}, {0x8086, 0x7195},
		 {0x1039, 0x7012},
		 {0x10DE, 0x01B1}, {0x10DE, 0x006A}, {0x10DE, 0x008A}, {0x10DE, 0x00DA}, {0x10DE, 0x00EA}, {0x10DE, 0x0059},
		 {0x10DE, 0x003A}, {0x10DE, 0x026B},
		 {0x1022, 0x7445}, {0x1022, 0x746D});
