/* nv_sonda.c - Hispa-64, etapa 14 (sección 36): la sonda de la NVIDIA,
 * los pasos por orden. Antes de cada paso se dice cuál va (y NVIDIAD guarda
 * el registro en la memoria USB): si el equipo se queda colgado en uno, el
 * archivo dice en cuál.
 *   1 quién es (PMC_BOOT_0, PMC_BOOT_42)
 *   2 su memoria (la VRAM, la «VGA workspace», la WPR2)
 *   3 la VBIOS (de la PROM) y FWSEC dentro de ella
 *   4 los falcon (el GSP y el SEC2: ¿parados?)
 *   5 el firmware GSP (de la carpeta «firmware»)
 *   6 el resumen: hasta dónde se puede llegar
 * (La VBIOS antes que los falcon: es lo que más vale tener, y sus registros
 * son los de más riesgo si estuvieran apagados.)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "nv.h"
#include <string.h>

static void empieza(nv_entorno *e, int paso, const char *que)
{
	nv_log("== paso %d de 6: %s ==", paso, que);
	if (e->paso_empieza)
		e->paso_empieza(paso, que);
}

static void hecho(nv_entorno *e, nv_sonda *s, int paso)
{
	s->paso = paso;
	if (e->paso_hecho)
		e->paso_hecho(paso, s);
}

int nv_sonda_entera(nv_entorno *e, nv_sonda *s)
{
	int r;

	memset(s, 0, sizeof *s);
	s->bios.fwsec.firma_idx = -1;
	empieza(e, 1, "quién es (PMC_BOOT_0)");
	r = nv_identifica(e->hw, s);
	if (r < 0) {
		s->fallos++;
		hecho(e, s, 1);
		nv_log("RESUMEN: la tarjeta no contesta o no se reconoce: se para en el paso 1.");
		return -1;
	}
	hecho(e, s, 1);
	if (r > 0) {
		nv_log("RESUMEN: %s (%s): no es de esta etapa; nada más que hacer.", s->nombre, nv_familia_nombre(s->familia));
		return 0;
	}
	empieza(e, 2, "su memoria (la VRAM, la WPR2)");
	nv_estado(e->hw, s);
	hecho(e, s, 2);
	empieza(e, 3, "la VBIOS (de la PROM) y FWSEC");
	nv_vbios_lee(e->hw, &s->bios, e->rom, NV_PROM_MAX);
	if ((s->bios.sombra_despues & 1) != (s->bios.sombra_antes & 1)) {
		s->fallos++;
		nv_log("MAL: la sombra de la ROM no ha vuelto a como estaba (%08X, y era %08X)", s->bios.sombra_despues, s->bios.sombra_antes);
	}
	if (nv_vbios_analiza(&s->bios, e->rom, s->bios.n) < 0)
		s->fallos++;
	else
		nv_vbios_fusibles(e->hw, s);
	hecho(e, s, 3);
	empieza(e, 4, "los falcon (el GSP y el SEC2)");
	nv_falcons(e->hw, s);
	hecho(e, s, 4);
	empieza(e, 5, "el firmware GSP (535.113.01)");
	if (nv_firmware_mira(s, e->carpetas, e->n_carpetas, e->lee, e->suelta) < 0)
		s->fallos++;
	hecho(e, s, 5);
	empieza(e, 6, "el resumen");
	{
		const nv_fwsec *f = &s->bios.fwsec;
		int vbios = s->bios.n_img > 0 && s->bios.bit != 0;
		int fwsec = f->hay && f->appif_bien && (f->version == 2 || f->firma_idx >= 0);
		nv_log("RESUMEN: %s (%s), %llu MB; VBIOS %s %s; FWSEC %s; firmware GSP %s; el GSP %s; WPR2 %s.",
		       s->nombre, nv_familia_nombre(s->familia), (unsigned long long)(s->vram >> 20),
		       s->bios.version[0] ? s->bios.version : "?", vbios ? "bien" : "MAL",
		       fwsec ? "listo para FRTS" : "MAL", s->fw.todo_bien ? "bien" : "falta o está mal",
		       s->gsp_en_marcha ? "YA EN MARCHA" : "parado", s->wpr2_hi ? "YA PUESTA" : "sin poner");
		if (vbios && fwsec && s->fw.todo_bien && !s->gsp_en_marcha && !s->wpr2_hi)
			nv_log("RESUMEN: todo lo que hace falta para arrancar el GSP está, y la tarjeta está como debe: el siguiente paso (la próxima prueba) es correr FWSEC-FRTS y el booter.");
		else
			nv_log("RESUMEN: con %d fallo(s): ver las líneas de arriba con «MAL» o «NO ESTÁ».", s->fallos);
	}
	hecho(e, s, 6);
	return s->fallos ? -1 : 0;
}
