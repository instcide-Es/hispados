/* orto_usuario.c - la oficina de 32 bits: el diccionario y las palabras del
 * usuario para el corrector (orto_usuario.h). Era lo de Pluma 2
 * (pluma/orto_pluma.c), sacado aquí para que el teclado en pantalla use lo
 * mismo (los mismos sitios y el mismo PROPIAS.TXT).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "orto.h"
#include "orto_usuario.h"
#include "texto.h"

static char propias[80];
static u32 propias_largo = 0xFFFFFFFFu;
static u32 propias_suma;

const char *orto_ruta_propias(void)
{
	return propias;
}

/* una suma sencilla de lo leído (para saber si ha cambiado) */
static u32 suma(const u8 *t, u32 n)
{
	u32 s = 0, i;

	for (i = 0; i < n; i++)
		s = s * 31 + t[i];
	return s;
}

int orto_relee_propias(void)
{
	u32 n = 0, s;
	u8 *t;

	if (!propias[0] || !orto_hay())
		return 0;
	t = so_lee_archivo(propias, &n, 1u << 20, NULL);
	if (!t) {
		propias_largo = 0;
		return 0;
	}
	s = suma(t, n);
	if (n == propias_largo && s == propias_suma) {
		so_suelta(t);
		return 0;
	}
	orto_propias_poner((char *)t, n);
	propias_largo = n;
	propias_suma = s;
	so_suelta(t);
	return 1;
}

int orto_inicia_sistema(const char *quien)
{
	char r[80];
	char u = so_unidad_sistema();
	static const char *const sitios[] = { "%c:\\HISPA\\PLUMA\\DICCIO.DAT", "%c:\\OFICINA\\DICCIO.DAT", "%c:\\DICCIO.DAT",
		"%c:\\HISPADOS\\PROGS\\DICCIO.DAT", NULL };
	int i;

	for (i = 0; sitios[i] && !orto_hay(); i++) {
		fmt(r, sizeof r, sitios[i], u);
		if (orto_carga_archivo(r))
			dice("%s: diccionario %s", quien, r);
	}
#if !defined(OFI_PENTIUM)
	/* (en el anfitrión, el del repositorio: PLUMA_DICCIO, o donde está siempre) */
	if (!orto_hay()) {
		extern char *getenv(const char *);
		const char *e = getenv("PLUMA_DICCIO");

		if (e && orto_carga_archivo(e))
			dice("%s: diccionario %s", quien, e);
	}
#endif
	if (!orto_hay()) {
		dice("%s: sin diccionario: no se revisa la ortografía", quien);
		return 0;
	}
	fmt(propias, sizeof propias, "%c:\\DOCUMENT\\PROPIAS.TXT", u);
	orto_relee_propias();
	return 1;
}

int orto_aprende(const u32 *pal, u32 n, const char **error)
{
	u32 m;
	char *t;
	int r = 0;

	if (error)
		*error = NULL;
	if (orto_propia(pal, n))
		return 0;
	t = orto_propias(&m);
	if (t) {
		const char *e = NULL;
		void *f = so_crea(propias, &e);

		if (f) {
			so_escribe(f, t, m);
			so_cierra(f);
			propias_largo = m;
			propias_suma = suma((u8 *)t, m);
		} else {
			if (error)
				*error = e ? e : "?";
			r = -1;
		}
		so_suelta(t);
	}
	return r;
}
