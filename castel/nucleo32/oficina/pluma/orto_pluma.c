/* orto_pluma.c - Pluma 2: el corrector (oficina/comun/orto.h) en Pluma: el
 * diccionario y las palabras del usuario (\DOCUMENT\PROPIAS.TXT), con
 * oficina/comun/orto_usuario.c (lo mismo que el teclado en pantalla), y las
 * faltas de cada párrafo, para el trazo ondulado.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "ventana.h"
#include "orto.h"
#include "orto_usuario.h"
#include "texto.h"
#ifdef OFI_HOY
#include "hoy.h"
#endif

void pl_orto_inicia(void)
{
#ifdef OFI_HOY
	/* [Oficina 64] el diccionario de la unidad y las palabras propias de la
	 * oficina (las mismas para Pluma y Cuentas: hoy.h) */
	if (ui_hoy()) {
		if (hoy_carga_diccionario())
			hoy_lee_propias();
		else
			dice("pluma: sin diccionario: no se revisa la ortografía");
		return;
	}
#endif
	orto_inicia_sistema("pluma");
}

int pl_orto_hay(void)
{
	return orto_hay();
}

void pl_orto_faltas(documento *d, parrafo *p)
{
	u32 no_hasta = 0xFFFFFFFFu;

	if (!orto_hay())
		return;
	if (p->faltas && p->faltas_version == p->version)
		return;
	so_suelta(p->faltas);
	p->faltas = so_pide(p->n + 1);
	if (!p->faltas)
		return;
	/* (la palabra que se está escribiendo, con el cursor detrás, aún no) */
	if (P.d == d && p == &d->par[P.e.cur.p])
		no_hasta = P.e.cur.o;
	orto_faltas(p->t, p->n, p->faltas, no_hasta);
	p->faltas_version = p->version;
}

int pl_orto_bien(const u32 *pal, u32 n)
{
	return orto_bien(pal, n);
}

int pl_orto_sugiere(const u32 *pal, u32 n, char sug[][64], int max)
{
	u32 s[ORTO_SUG][ORTO_LARGO + 1];
	int k, m;

	if (max > ORTO_SUG)
		max = ORTO_SUG;
	m = orto_sugiere(pal, n, s, max);
	for (k = 0; k < m; k++) {
		char *u = utf8_de_u32(s[k], u32_largo(s[k]));

		copia(sug[k], u ? u : "", 64);
		so_suelta(u);
	}
	return m;
}

void pl_orto_anade(const u32 *pal, u32 n)
{
	const char *e;

#ifdef OFI_HOY
	if (ui_hoy()) {
		if (hoy_anade_propia(pal, n))
			pl_aviso("No se ha podido guardar la palabra en %s", hoy_propias());
		return;
	}
#endif
	if (orto_aprende(pal, n, &e))
		pl_aviso("No se ha podido guardar %s: %s", orto_ruta_propias(), e ? e : "?");
}

void pl_orto_omite(const u32 *pal, u32 n)
{
	orto_omite(pal, n);
}
