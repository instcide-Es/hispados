/* autri_ficha.c - (CAPA-BSD) la ficha del módulo AUTRI.HBD: el controlador
 * «autri» de OpenBSD (Trident 4DWave DX/NX, SiS 7018 y ALi M5451), con el
 * AC'97 de OpenBSD (dev/ic/ac97.c). El controlador va sin tocar
 * (terceros/bsd/openbsd/); esto es lo único nuestro del módulo: la ficha y
 * una función que lee del aparato por dónde va la tarjeta (BSD no la tiene:
 * allí basta con el aviso de cada bloque; SONIDO.BIN mezcla mirando la
 * posición).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/device.h>
#include <dev/pci/pcidevs.h>
#include <dev/pci/pcireg.h>
#include <dev/pci/pcivar.h>
#include <sys/audioio.h>
#include <dev/audio_if.h>
#include <dev/ic/ac97.h>
#include <machine/bus.h>
#include <dev/pci/autrireg.h>
#include "midi.h"
#include <dev/pci/autrivar.h>
#include <hispa/modulo.h>

extern struct cfdriver autri_cd;
extern const struct cfattach autri_ca;

/* por dónde va la voz que toca (su CSO: la muestra por la que va), leído del
 * aparato: como hace nuestro ali5451.c. Se elige la voz en GC_CIR (como
 * autri_setup_channel) y se lee el primer registro de la voz: en el M5451,
 * el 4DWave DX y la SiS 7018, la muestra va en los 16 bits de arriba; en el
 * 4DWave NX, en los 24 de abajo. El controlador no lo usa ni se entera. */
static u_int32_t
autri_hispa_posicion(void *asa)
{
	struct autri_softc *sc = asa;
	u_int32_t reg, cso;

	reg = bus_space_read_4(sc->memt, sc->memh, AUTRI_LFO_GC_CIR) & ~0x0000003f;
	bus_space_write_4(sc->memt, sc->memh, AUTRI_LFO_GC_CIR, reg | sc->sc_play.ch);
	cso = bus_space_read_4(sc->memt, sc->memh, AUTRI_ARAM_CR);
	if (sc->sc_devid == AUTRI_DEVICE_ID_4DWAVE_NX)
		cso &= 0x00ffffff;
	else
		cso = (cso >> 16) & 0x0000ffff;
	return cso * 4;			/* (16 bits, estéreo: 4 octetos por muestra) */
}

HISPA_MODULO_BSD("autri", HBD_SONIDO, "OpenBSD b7eb02e1 sys/dev/pci/autri.c + sys/dev/ic/ac97.c", "BSD-2-Clause", "",
		 0, &autri_cd, &autri_ca, autri_hispa_posicion,
		 {0x10B9, 0x5451},	/* ALi M5451 */
		 {0x1023, 0x2000},	/* Trident 4DWave DX */
		 {0x1023, 0x2001},	/* Trident 4DWave NX */
		 {0x1039, 0x7018});	/* SiS 7018 */
