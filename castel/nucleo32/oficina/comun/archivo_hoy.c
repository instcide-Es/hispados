/* archivo_hoy.c - el cuadro de abrir y guardar de hoy
 * (oficina/comun/archivo_hoy.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "archivo_hoy.h"
#include "texto.h"
#ifdef OFI_PENTIUM
#include "../../descargas/abre_url.h"	/* (ABRIR-URL) */
#endif

enum { ID_SITIOS = 1, ID_LISTA, ID_ROT, ID_SUBIR, ID_ROT_NOMBRE, ID_NOMBRE, ID_ROT_TIPO, ID_TIPO, ID_OK, ID_CANCELAR };

static char sep(const char *carpeta)
{
	return strchr(carpeta, ':') ? '\\' : '/';
}

void ah_documentos(char *d, u32 cabe)
{
	char u = so_unidad_sistema();

	/* (USUARIOS, revisión 10/12/2026) con usuarios, los suyos:
	 * «C:\USUARIOS\ANA\DOCUMENT», como Pluma y Cuentas de Hispa-386
	 * (docs/PENTIUM.md, «Dónde se trabaja»). \DOCUMENT es de todos
	 * (permisos.cas): ahí el libro de facturas (con los datos de los
	 * clientes) o la base de Datos los leería cualquiera */
	if (cabe > 10 && so_carpeta_usuario(d, cabe - 10)) {
		u32 n = largo(d);

		anade(d, "\\DOCUMENT", cabe);
		so_haz_carpeta(d);
		if (so_existe(d) == 2)
			return;
		/* (auditoría 10/12/2026) se falla CERRADO: nunca a \DOCUMENT, la
		 * de todos. Si no se puede hacer su DOCUMENT, su carpeta; y si
		 * tampoco está, se queda la ruta suya (guardar dará error) */
		dice("No se puede crear la carpeta de documentos de su usuario («%s»): no se guarda en la carpeta de todos", d);
		d[n] = 0;
		if (so_existe(d) != 2)
			anade(d, "\\DOCUMENT", cabe);
		return;
	}
	fmt(d, cabe, "%c:\\DOCUMENT", u);
	if (so_existe(d) != 2)
		fmt(d, cabe, "%c:", u);
}

static int vale(ah_dialogo *d, const char *nombre)
{
	const char *ex = d->exts ? d->exts[d->tipo] : NULL;
	char e[8], t[80];
	const char *p;

	if (!ex || !ex[0])
		return 1;
	extension(nombre, e);
	if (!e[0])
		return 0;
	/* ¿está en la lista («TXT MD C»)? */
	for (p = ex; *p;) {
		u32 k = 0;

		while (*p == ' ')
			p++;
		while (p[k] && p[k] != ' ')
			k++;
		if (!k)
			break;
		copia(t, p, k + 1 < sizeof t ? k + 1 : sizeof t);
		if (iguales_sin_caja(t, e))
			return 1;
		p += k;
	}
	return 0;
}

static void lee(ah_dialogo *d)
{
	void *c = so_abre_carpeta(d->carpeta[0] ? d->carpeta : "C:");
	so_entrada e;
	int i, j;

	d->n_ent = 0;
	if (c) {
		while (so_lee_carpeta(c, &e) && d->n_ent < AH_MAX) {
			if (e.nombre[0] == '.' && (!e.nombre[1] || (e.nombre[1] == '.' && !e.nombre[2])))
				continue;
			if (e.nombre[0] == '.' && !e.carpeta)
				continue;	/* (los escondidos de Unix) */
			if (!e.carpeta && !vale(d, e.nombre))
				continue;
			copia(d->ent[d->n_ent], e.nombre, sizeof d->ent[0]);
			d->es_carpeta[d->n_ent] = (u8)e.carpeta;
			d->n_ent++;
		}
		so_cierra_carpeta(c);
	}
	/* las carpetas primero; y por orden, sin mirar mayúsculas ni tildes */
	for (i = 1; i < d->n_ent; i++) {
		char t[120];
		u8 k = d->es_carpeta[i];

		copia(t, d->ent[i], sizeof t);
		for (j = i; j > 0; j--) {
			int antes;

			if (d->es_carpeta[j - 1] != k)
				antes = d->es_carpeta[j - 1] > k;
			else {
				const char *a = d->ent[j - 1], *b = t;
				int r = 0;

				while (*a && *b && !r) {
					u32 ca, cb;

					a += utf8_lee((const u8 *)a, largo(a), &ca);
					b += utf8_lee((const u8 *)b, largo(b), &cb);
					ca = minuscula(sin_tilde(ca));
					cb = minuscula(sin_tilde(cb));
					r = ca < cb ? -1 : ca > cb;
				}
				if (!r)
					r = *a ? 1 : *b ? -1 : 0;
				antes = r <= 0;
			}
			if (antes)
				break;
			copia(d->ent[j], d->ent[j - 1], sizeof d->ent[0]);
			d->es_carpeta[j] = d->es_carpeta[j - 1];
		}
		copia(d->ent[j], t, sizeof d->ent[0]);
		d->es_carpeta[j] = k;
	}
	d->ops[0] = 0;
	for (i = 0; i < d->n_ent; i++) {
		if (i)
			anade(d->ops, "|", sizeof d->ops);
		/* «▸» delante de las carpetas (la forma) */
		if (d->es_carpeta[i])
			anade(d->ops, "\xe2\x96\xb8 ", sizeof d->ops);
		anade(d->ops, d->ent[i], sizeof d->ops);
	}
	if (!d->n_ent)
		copia(d->ops, "(no hay nada de este tipo)", sizeof d->ops);
	fmt(d->rot_carpeta, sizeof d->rot_carpeta, "En: %s", d->carpeta);
}

static void sitios(ah_dialogo *d)
{
	char r[300];
	void *c;
	so_entrada e;

	d->n_sitios = 0;
	d->sitios_ops[0] = 0;
#define SITIO(nom, ruta)                                                         \
	do {                                                                     \
		if (d->n_sitios < 16) {                                          \
			copia(d->sitio_ruta[d->n_sitios], ruta, sizeof d->sitio_ruta[0]); \
			if (d->n_sitios)                                         \
				anade(d->sitios_ops, "|", sizeof d->sitios_ops); \
			anade(d->sitios_ops, nom, sizeof d->sitios_ops);         \
			d->n_sitios++;                                           \
		}                                                                \
	} while (0)
	ah_documentos(r, sizeof r);
	SITIO("Documentos", r);
#ifdef OFI_PENTIUM
	/* (la oficina 2 de Hispa-Pentium) las unidades que hay, con su letra
	 * (sin A: ni B:, que harían sonar la disquetera: se escriben en el nombre) */
	{
		char u, nom[40];

		fmt(r, sizeof r, "%c:", so_unidad_sistema());
		fmt(nom, sizeof nom, "Disco %c:", so_unidad_sistema());
		SITIO(nom, r);
		for (u = 'C'; u <= 'Z'; u++) {
			void *cu;

			if (u == so_unidad_sistema())
				continue;
			fmt(r, sizeof r, "%c:\\", u);
			cu = so_abre_carpeta(r);
			if (!cu)
				continue;
			so_cierra_carpeta(cu);
			fmt(r, sizeof r, "%c:", u);
			fmt(nom, sizeof nom, "Unidad %c:", u);
			SITIO(nom, r);
		}
	}
#else
	fmt(r, sizeof r, "%c:", so_unidad_sistema());
	SITIO("Casa", r);
#endif
	fmt(r, sizeof r, "%c:\\Descargas", so_unidad_sistema());
	if (so_existe(r) == 2)
		SITIO("Descargas", r);
	fmt(r, sizeof r, "%c:\\Escritorio", so_unidad_sistema());
	if (so_existe(r) == 2)
		SITIO("Escritorio", r);
	/* los discos de Hispa-64 (/sata1, /usb1, /nvme1...) */
#ifdef OFI_PENTIUM
	c = NULL;
#else
	c = so_abre_carpeta("/");
#endif
	if (c) {
		while (so_lee_carpeta(c, &e)) {
			char nom[80];
			static const char *const pre[] = { "sata", "usb", "nvme", "cd", "mmc", "disco", NULL };
			int i, es = 0;

			if (!e.carpeta)
				continue;
			for (i = 0; pre[i]; i++)
				if (empieza(e.nombre, pre[i]) && e.nombre[largo(pre[i])] >= '0' && e.nombre[largo(pre[i])] <= '9')
					es = 1;
			if (!es)
				continue;
			fmt(r, sizeof r, "/%s", e.nombre);
			fmt(nom, sizeof nom, "%s %s", empieza(e.nombre, "usb") ? "Memoria" : empieza(e.nombre, "cd") ? "CD" : "Disco", e.nombre);
			SITIO(nom, r);
		}
		so_cierra_carpeta(c);
	}
#undef SITIO
}

static ui_control *nuevo(ah_dialogo *d, int tipo, int id, int x, int y, int an, int al, const char *rot)
{
	ui_control *c = &d->c[d->q.n++];

	memset(c, 0, sizeof *c);
	c->tipo = tipo;
	c->id = id;
	c->x = x;
	c->y = y;
	c->an = an;
	c->al = al;
	c->rotulo = rot;
	return c;
}

ui_cuadro *ah_cuadro(ah_dialogo *d)
{
	int U = lz_ui_alto(), H = ui_alto_control(), an = ui_esc(660), ls = ui_esc(170), m = ui_esc(14);
	int lh = (U + 2) * 11 + 4, x2 = m + ls + ui_esc(12), w2 = an - x2 - m, y = ui_esc(12), i;
	ui_control *c;

	if (!d->carpeta[0])
		ah_documentos(d->carpeta, sizeof d->carpeta);
	sitios(d);
	lee(d);
	memset(&d->q, 0, sizeof d->q);
	d->q.titulo = d->titulo ? d->titulo : d->guardar ? "Guardar como" : "Abrir";
	d->q.an = an;
	d->q.c = d->c;
	nuevo(d, UC_ROTULO, ID_ROT, x2, y + (H - U) / 2, w2 - ui_esc(110), 0, d->rot_carpeta);
	nuevo(d, UC_BOTON, ID_SUBIR, an - m - ui_esc(100), y, ui_esc(100), 0, "&Subir");
	y += H + ui_esc(8);
	c = nuevo(d, UC_LISTA, ID_SITIOS, m, y, ls, lh, NULL);
	c->opciones = d->sitios_ops;
	c->elegida = -1;
	for (i = 0; i < d->n_sitios; i++)
		if (iguales_sin_caja(d->sitio_ruta[i], d->carpeta))
			c->elegida = i;
	d->sitio_antes = c->elegida;
	c = nuevo(d, UC_LISTA, ID_LISTA, x2, y, w2, lh, NULL);
	c->opciones = d->ops;
	c->elegida = d->guardar ? -1 : 0;
	y += lh + ui_esc(12);
	nuevo(d, UC_ROTULO, ID_ROT_NOMBRE, m, y + (H - U) / 2, ls, 0, "&Nombre:");
	c = nuevo(d, UC_CAMPO, ID_NOMBRE, x2, y, w2, 0, NULL);
	copia(c->valor, d->nombre, sizeof c->valor);
	y += H + ui_esc(10);
	if (d->tipos && d->tipos[0]) {
		nuevo(d, UC_ROTULO, ID_ROT_TIPO, m, y + (H - U) / 2, ls, 0, "&Tipo:");
		c = nuevo(d, UC_DESPLEGABLE, ID_TIPO, x2, y, w2, 0, NULL);
		c->opciones = d->tipos;
		c->elegida = d->tipo;
		y += H + ui_esc(10);
	}
	d->tipo_antes = d->tipo;
	y += ui_esc(6);
	c = nuevo(d, UC_BOTON, ID_OK, an - m - 2 * ui_esc(120) - ui_esc(10), y, ui_esc(120), 0, d->guardar ? "&Guardar" : "&Abrir");
	c->principal = 1;
	c = nuevo(d, UC_BOTON, ID_CANCELAR, an - m - ui_esc(120), y, ui_esc(120), 0, "Cancelar");
	c->cancela = 1;
	d->q.al = y + H + ui_esc(14);
	return &d->q;
}

static ui_control *ctl(ah_dialogo *d, int id)
{
	return ui_control_id(&d->q, id);
}

int ah_cambia(ah_dialogo *d)
{
	ui_control *s = ctl(d, ID_SITIOS), *t = ctl(d, ID_TIPO), *l = ctl(d, ID_LISTA), *n = ctl(d, ID_NOMBRE);
	static int lista_antes = -2;

	if (s && s->elegida != d->sitio_antes && s->elegida >= 0 && s->elegida < d->n_sitios) {
		d->sitio_antes = s->elegida;
		copia(d->carpeta, d->sitio_ruta[s->elegida], sizeof d->carpeta);
		lee(d);
		if (l) {
			l->elegida = d->guardar ? -1 : 0;
			l->primera = 0;
		}
		dice("archivo: %s", d->carpeta);
		return 1;
	}
	if (t && t->elegida != d->tipo_antes) {
		d->tipo = d->tipo_antes = t->elegida;
		lee(d);
		if (l) {
			l->elegida = 0;
			l->primera = 0;
		}
		return 1;
	}
	/* el archivo elegido de la lista, al nombre */
	if (l && n && l->elegida != lista_antes) {
		lista_antes = l->elegida;
		if (l->elegida >= 0 && l->elegida < d->n_ent && !d->es_carpeta[l->elegida] && d->q.foco == 3) {
			copia(n->valor, d->ent[l->elegida], sizeof n->valor);
			n->cursor = n->ancla = (int)utf8_cuenta(n->valor, largo(n->valor));
			return 1;
		}
	}
	return 0;
}

static void sube(ah_dialogo *d)
{
	u32 i, k = 0;

	for (i = 0; d->carpeta[i]; i++)
		if (d->carpeta[i] == '\\' || d->carpeta[i] == '/')
			k = i;
	if (k > 0 && !(k == 2 && d->carpeta[1] == ':'))
		d->carpeta[k] = 0;
	else if (d->carpeta[1] == ':')
		d->carpeta[2] = 0;
	else if (k == 0 && d->carpeta[0] == '/')
		d->carpeta[1] = 0;
}

int ah_cerrado(ah_dialogo *d, int id)
{
	ui_control *l = ctl(d, ID_LISTA), *n = ctl(d, ID_NOMBRE), *t = ctl(d, ID_TIPO);
	char nom[300];

	if (t)
		d->tipo = t->elegida;
	copia(d->nombre, n ? n->valor : "", sizeof d->nombre);
	if (id == ID_SUBIR) {
		sube(d);
		return 2;
	}
	if (id != ID_OK)
		return 0;
	copia(nom, d->nombre, sizeof nom);
#ifdef OFI_PENTIUM
	/* (ABRIR-URL) una dirección web en el nombre: se baja (con su ventana de
	 * avance) a la carpeta de paso del usuario y se abre como un archivo; si
	 * no se ha podido (ya se ha dicho por qué), otra vez el cuadro */
	if (!d->guardar && au_es_url(nom)) {
		char r[600];

		if (!au_baja(nom, r, sizeof r, 0))
			return 2;
		copia(d->ruta, r, sizeof d->ruta);
		return 1;
	}
#endif
	if (!nom[0] && l && l->elegida >= 0 && l->elegida < d->n_ent) {
		if (d->es_carpeta[l->elegida]) {
			u32 k = largo(d->carpeta);

			if (k && d->carpeta[k - 1] != '\\' && d->carpeta[k - 1] != '/')
				fmt(d->carpeta + k, sizeof d->carpeta - k, "%c", sep(d->carpeta));
			anade(d->carpeta, d->ent[l->elegida], sizeof d->carpeta);
			return 2;
		}
		copia(nom, d->ent[l->elegida], sizeof nom);
	}
	if (!nom[0])
		return 2;
	if (iguales(nom, "..")) {
		sube(d);
		d->nombre[0] = 0;
		return 2;
	}
	if (strchr(nom, ':') || nom[0] == '\\' || nom[0] == '/')
		copia(d->ruta, nom, sizeof d->ruta);
	else {
		u32 k = largo(d->carpeta);

		copia(d->ruta, d->carpeta, sizeof d->ruta);
		if (k && d->carpeta[k - 1] != '\\' && d->carpeta[k - 1] != '/')
			fmt(d->ruta + k, sizeof d->ruta - k, "%c", sep(d->carpeta));
		anade(d->ruta, nom, sizeof d->ruta);
	}
	if (so_existe(d->ruta) == 2) {
		copia(d->carpeta, d->ruta, sizeof d->carpeta);
		d->nombre[0] = 0;
		return 2;
	}
	/* al guardar, la extensión del tipo si no lleva ninguna */
	if (d->guardar) {
		char e[8];
		const char *ex = d->exts ? d->exts[d->tipo] : NULL;

		extension(d->ruta, e);
		if (!e[0] && ex && ex[0]) {
			char x[16];
			u32 k = 0;

			while (ex[k] && ex[k] != ' ' && k < 8) {
				x[k] = (char)minuscula((u8)ex[k]);
				k++;
			}
			x[k] = 0;
			anade(d->ruta, ".", sizeof d->ruta);
			anade(d->ruta, x, sizeof d->ruta);
		}
	}
	dice("archivo: elegido %s", d->ruta);
	return 1;
}
