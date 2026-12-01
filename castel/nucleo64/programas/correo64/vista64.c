/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/vista64.c - Correo 64: el mensaje (o la
 * conversación entera, por hilos), a la derecha de la lista.
 *
 *  - Arriba, el asunto en grande; el remitente, a quién va y la fecha.
 *  - Los avisos, cada uno con su icono y su texto (no con un color): el
 *    remitente que no cuadra (mime_suplantacion), los enlaces engañosos (el
 *    texto dice un sitio y lleva a otro: van con «⚠» delante y, al
 *    pulsarlos, se pregunta enseñando adónde llevan), las imágenes de fuera
 *    que no se han cargado (así nadie sabe que se ha leído; «Cargar las
 *    imágenes», solo para ese mensaje) y el código que llevaba (quitado).
 *  - Los adjuntos, como fichas con su nombre y su tamaño: un clic lo abre
 *    con el programa que toca (Pluma, Cuentas, Notas, el Navegador, la
 *    Agenda, el Correo); los programas (.exe, .bat, .sh...) no se abren
 *    nunca: solo se guardan, avisando. Con el botón derecho, guardarlo en
 *    Documentos.
 *  - El texto: el documento de html.c (sin JavaScript, sin lo de fuera)
 *    con la letra de la interfaz, sus negritas, cursivas, títulos, listas,
 *    citas con su raya, tablas y las imágenes de dentro (cid:). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "c64ui.h"
#include "imagen.h"

#define MAX_CONV 24
#define MAX_PIEZAS 60000
#define MAX_ZONAS 400

typedef struct {
	u8 *datos;		/* (del motor: cso_suelta) */
	u32 n;
	Mensaje *m;
	Doc *doc;
	char asunto[300], de[300], para[600], cc[600], fecha[80];
	char supl[300];
	int grave;
	u32 uid;
	/* las imágenes del documento: descomprimidas (o 0) */
	u32 **img;
	int *img_an, *img_al;
	int img_fuera;		/* las de fuera, cargadas (se ha pedido) */
} Msg;

/* un trozo de texto ya colocado (y desde el principio del documento) */
typedef struct {
	int x, y;		/* y: la línea de base */
	u32 ini, n;		/* en doc->texto */
	u16 estilo, enlace;
	u8 msg, tam;
} Pieza;

enum { Z_ENLACE, Z_ADJUNTO, Z_IMAGENES, Z_CABECERA };
typedef struct {
	int x, y, an, al;	/* (y desde arriba del documento) */
	int que, msg, k;
} Zona;

static struct {
	int hay;
	Msg m[MAX_CONV];
	int n;
	u32 uid;
	int car;
	/* lo colocado (para un ancho) */
	Pieza *p;
	int np;
	Zona z[MAX_ZONAS];
	int nz;
	int ancho;		/* para el que está colocado (0: hay que colocar) */
	int alto;
	int dy;
	/* los adornos: rayas de las citas, rayas <hr>, cajas de las imágenes */
	struct { int x, y0, y1, que, msg, k, an, al; } ad[4000];
	int nad;
	int cab_y[MAX_CONV];	/* dónde empieza cada mensaje (en el documento) */
} V;

static void suelta_msg(Msg *m)
{
	int i;

	if (m->img) {
		for (i = 0; m->doc && i < (int)m->doc->n_imagenes; i++)
			if (m->img[i])
				so_suelta(m->img[i]);
		free(m->img);
		free(m->img_an);
		free(m->img_al);
	}
	if (m->doc)
		doc_libera(m->doc);
	if (m->m)
		mime_libera(m->m);
	if (m->datos)
		cso_suelta(m->datos);
	memset(m, 0, sizeof *m);
}

void vista_cierra(void)
{
	int i;

	for (i = 0; i < V.n; i++)
		suelta_msg(&V.m[i]);
	free(V.p);
	memset(&V, 0, sizeof V);
}

int vista_hay(void)
{
	return V.hay && V.n > 0;
}

u32 vista_uid(void)
{
	return V.uid;
}

int vista_car(void)
{
	return V.car;
}

Mensaje *vista_mensaje(void)
{
	return V.n ? V.m[V.n - 1].m : NULL;
}

char *vista_texto_plano(u32 *n)
{
	*n = 0;
	if (!V.n || !V.m[V.n - 1].doc)
		return NULL;
	return doc_a_texto(V.m[V.n - 1].doc, n);
}

/* las imágenes de dentro (cid:) se ven siempre; las de fuera, si se piden */
static void carga_imagenes(Msg *m, int fuera)
{
	u32 i;

	if (!m->doc || !m->doc->n_imagenes)
		return;
	if (!m->img) {
		m->img = calloc(m->doc->n_imagenes, sizeof *m->img);
		m->img_an = calloc(m->doc->n_imagenes, sizeof *m->img_an);
		m->img_al = calloc(m->doc->n_imagenes, sizeof *m->img_al);
		if (!m->img || !m->img_an || !m->img_al)
			return;
	}
	for (i = 0; i < m->doc->n_imagenes && i < 200; i++) {
		Imagen *g = &m->doc->imagenes[i];
		u8 *d = NULL;
		u32 n = 0;
		int del_motor = 0;

		if (m->img[i] || g->rastreo)
			continue;
		if (g->src && !strncmp(g->src, "cid:", 4) && m->m) {
			int p = mime_por_id(m->m, g->src + 4);

			if (p >= 0) {
				d = mime_cuerpo(m->m, p, &n);
				del_motor = 1;
			}
		} else if (fuera && g->remota && g->src) {
			char e[200];

			c64_estado("Cargando la imagen %u de %u… (Esc para dejarlo)", (unsigned)i + 1, (unsigned)m->doc->n_imagenes);
			c64_espera_red(NULL);
			if (G.cancelado)
				break;
			if (http_get(g->src, &d, &n, 8u << 20, 0, e, sizeof e) != 200 && d) {
				cso_suelta(d);
				d = NULL;
			}
			del_motor = 1;
		}
		if (d) {
			m->img[i] = imagen_lee(d, n, &m->img_an[i], &m->img_al[i]);
			if (del_motor)
				cso_suelta(d);
		}
	}
	if (fuera)
		m->img_fuera = 1;
	V.ancho = 0;
}

static void llena_msg(Msg *m)
{
	int p;
	char *t;
	u32 n;

	m->m = mime_analiza(m->datos, m->n);
	if (!m->m)
		return;
	t = mime_cabecera_texto(m->m, 0, "Subject");
	copia(m->asunto, t && t[0] ? t : "(sin asunto)", sizeof m->asunto);
	cso_suelta(t);
	t = mime_cabecera_texto(m->m, 0, "From");
	copia(m->de, t ? t : "", sizeof m->de);
	cso_suelta(t);
	t = mime_cabecera_texto(m->m, 0, "To");
	copia(m->para, t ? t : "", sizeof m->para);
	cso_suelta(t);
	t = mime_cabecera_texto(m->m, 0, "Cc");
	copia(m->cc, t ? t : "", sizeof m->cc);
	cso_suelta(t);
	t = mime_cabecera(m->m, 0, "Date", 0);
	if (t) {
		i64 s = mime_fecha(t, largo(t));

		if (s)
			mime_fecha_larga(s, cso_zona(s), m->fecha, sizeof m->fecha);
		cso_suelta(t);
	}
	m->grave = mime_suplantacion(m->m, m->supl, sizeof m->supl);
	p = mime_principal(m->m, ajustes.html);
	if (p >= 0) {
		t = mime_texto(m->m, p, &n);
		if (t) {
			m->doc = !strcmp(m->m->partes[p].tipo, "text/html") ? html_a_doc(t, n) : texto_a_doc(t, n);
			cso_suelta(t);
		}
	}
	if (!m->doc)
		m->doc = texto_a_doc("", 0);
	carga_imagenes(m, 0);
}

static int pon_msg(Sesion *s, Ficha *f)
{
	Msg *m;
	u8 *d;
	u32 n;

	if (V.n >= MAX_CONV)
		return -1;
	d = motor_mensaje(s, f, &n);
	if (!d) {
		c64_estado("No se ha podido traer el mensaje: %s", s->error[0] ? s->error : "sin conexión y sin bajar");
		return -1;
	}
	m = &V.m[V.n++];
	memset(m, 0, sizeof *m);
	m->datos = d;
	m->n = n;
	m->uid = f->uid;
	llena_msg(m);
	return 0;
}

void vista_abre_fila(const Fila *r)
{
	Sesion *s = c64_ses();
	int i;

	vista_cierra();
	if (!s)
		return;
	V.uid = r->f.uid;
	V.car = r->car;
	V.hay = 1;
	if (G.hilos && !G.buscando && r->hilo_n > 1) {
		/* la conversación entera, de la más vieja a la más nueva */
		int ini = (int)(r - G.filas), k;

		for (k = ini + r->hilo_n - 1; k >= ini && V.n < MAX_CONV; k--) {
			Ficha *f = buzon_busca(&s->buz, G.filas[k].f.uid);

			if (f)
				pon_msg(s, f);
		}
	} else {
		Ficha *f = buzon_busca(&s->buz, r->f.uid);

		if (f)
			pon_msg(s, f);
	}
	if (!V.n)
		V.hay = 0;
	for (i = 0; i < V.n; i++)
		if (V.m[i].doc && V.m[i].doc->enganosos)
			cso_apunta("vista: %u enlaces engañosos en «%s»", (unsigned)V.m[i].doc->enganosos, V.m[i].asunto);
	V.dy = 0;
}

void vista_abre_eml(const char *ruta)
{
	u32 n;
	u8 *d = cso_lee_archivo(ruta, &n, 64u << 20);

	vista_cierra();
	if (!d) {
		c64_estado("No se puede leer %s", ruta);
		return;
	}
	V.m[0].datos = d;
	V.m[0].n = n;
	llena_msg(&V.m[0]);
	V.n = 1;
	V.hay = 1;
	V.car = -1;
}

/* ---- colocar ---- */
static int tam_base(void)
{
	return hoy_letra_actual() < 9 ? 13 : hoy_letra_actual();
}

static int estilo_tx(u16 e)
{
	return (e & (E_NEGRITA | E_TITULO) ? TX_NEGRITA : 0) | (e & E_CURSIVA ? TX_CURSIVA : 0) | (e & (E_MONO) ? TX_MONO : 0) |
	       (e & (E_SUBRAYADO | E_ENLACE) ? TX_SUBRAYA : 0);
}

static int pon_pieza(int x, int y, u32 ini, u32 n, u16 estilo, u16 enlace, int msg, int tam)
{
	Pieza *p;

	if (V.np >= MAX_PIEZAS)
		return -1;
	if (!V.p && !(V.p = malloc(MAX_PIEZAS * sizeof(Pieza))))
		return -1;
	p = &V.p[V.np++];
	p->x = x;
	p->y = y;
	p->ini = ini;
	p->n = n;
	p->estilo = estilo;
	p->enlace = enlace;
	p->msg = (u8)msg;
	p->tam = (u8)tam;
	return 0;
}

static void pon_zona(int x, int y, int an, int al, int que, int msg, int k)
{
	if (V.nz >= MAX_ZONAS)
		return;
	V.z[V.nz].x = x;
	V.z[V.nz].y = y;
	V.z[V.nz].an = an;
	V.z[V.nz].al = al;
	V.z[V.nz].que = que;
	V.z[V.nz].msg = msg;
	V.z[V.nz].k = k;
	V.nz++;
}

static void pon_adorno(int x, int y0, int y1, int que, int msg, int k, int an, int al)
{
	if (V.nad >= (int)(sizeof V.ad / sizeof V.ad[0]))
		return;
	V.ad[V.nad].x = x;
	V.ad[V.nad].y0 = y0;
	V.ad[V.nad].y1 = y1;
	V.ad[V.nad].que = que;
	V.ad[V.nad].msg = msg;
	V.ad[V.nad].k = k;
	V.ad[V.nad].an = an;
	V.ad[V.nad].al = al;
	V.nad++;
}

static int ancho_trozo(const char *t, u32 n, u16 estilo, int tam)
{
	char b[1024];

	if (n >= sizeof b)
		n = sizeof b - 1;
	memcpy(b, t, n);
	b[n] = 0;
	return c64_ancho(b, estilo_tx(estilo), tam);
}

/* el documento del mensaje k a partir de y (en el ancho an): da la y del final */
static int coloca_doc(int k, int x0, int y, int an)
{
	Doc *d = V.m[k].doc;
	u32 pi;
	int tb = tam_base(), u = lz_ui_alto();

	if (!d)
		return y;
	for (pi = 0; pi < d->n_parrafos && V.np < MAX_PIEZAS - 10; pi++) {
		Parrafo *pa = &d->parrafos[pi];
		int tam = pa->clase == P_TITULO ? tb * 13 / 10 : tb, lh = tam * 3 / 2, sangria = pa->nivel * ui_esc(18);
		int x = x0 + sangria, y_ini, ancho = an - sangria;
		u32 t;

		if (pa->clase == P_CITA)
			sangria = pa->nivel * ui_esc(14), x = x0 + sangria + ui_esc(6), ancho = an - sangria - ui_esc(6);
		y += pa->hueco * lh / 2;
		if (pa->clase == P_RAYA) {
			pon_adorno(x0, y + lh / 2, 0, 1, k, 0, an, 0);
			y += lh;
			continue;
		}
		y_ini = y;
		y += lh * 3 / 4;	/* (la primera línea de base) */
		if (pa->clase == P_TABLA) {
			/* las celdas, separadas por \t: a columnas iguales */
			int nc = 1, c = 0, cx;
			u32 j;

			for (t = pa->ini; t < pa->fin; t++)
				for (j = 0; j < d->tramos[t].n; j++)
					if (d->texto[d->tramos[t].ini + j] == '\t')
						nc++;
			cx = x;
			for (t = pa->ini; t < pa->fin; t++) {
				Tramo *tr = &d->tramos[t];
				u32 a = tr->ini, fin = tr->ini + tr->n;

				while (a < fin) {
					u32 b = a;

					while (b < fin && d->texto[b] != '\t')
						b++;
					if (b > a)
						pon_pieza(cx, y, a, b - a, tr->estilo, tr->enlace, k, tam);
					if (b < fin) {
						c++;
						cx = x + ancho * c / nc;
						b++;
					}
					a = b;
				}
			}
			y += lh - lh * 3 / 4;
			pon_adorno(x0, y_ini, y, 2, k, 0, an, 0);
			continue;
		}
		for (t = pa->ini; t < pa->fin; t++) {
			Tramo *tr = &d->tramos[t];
			u32 a = tr->ini, fin = tr->ini + tr->n;
			int ts = tr->estilo & E_PEQUENO ? tam * 85 / 100 : tam;

			if (tr->estilo & E_IMAGEN) {
				Msg *m = &V.m[k];
				int ia = 0, il = 0, e = tr->enlace;

				if (m->img && e < (int)d->n_imagenes && m->img[e]) {
					ia = m->img_an[e];
					il = m->img_al[e];
					if (ia > ancho) {
						il = (int)((long)il * ancho / ia);
						ia = ancho;
					}
					if (il > ui_esc(480)) {
						ia = (int)((long)ia * ui_esc(480) / il);
						il = ui_esc(480);
					}
				} else {
					ia = ancho < ui_esc(260) ? ancho : ui_esc(260);
					il = u + ui_esc(14);
				}
				if (ia < 1)
					ia = 1;
				if (x + ia > x0 + an && x > x0 + sangria) {
					x = x0 + sangria;
					y += lh;
				}
				pon_adorno(x, y - lh * 3 / 4, 0, 3, k, e, ia, il);
				x += ia + ui_esc(6);
				if (il > lh)
					y += il - lh / 2;
				continue;
			}
			while (a < fin) {
				/* la palabra siguiente (con sus espacios detrás) */
				u32 b = a, sp;
				int w;

				if (d->texto[a] == '\n') {
					x = x0 + sangria;
					y += lh;
					a++;
					continue;
				}
				while (b < fin && d->texto[b] != ' ' && d->texto[b] != '\n')
					b++;
				sp = b;
				while (sp < fin && d->texto[sp] == ' ')
					sp++;
				w = ancho_trozo(d->texto + a, b - a, tr->estilo, ts);
				if (x + w > x0 + sangria + ancho && x > x0 + sangria && pa->clase != P_PRE) {
					x = x0 + sangria + (pa->clase == P_CITA ? ui_esc(6) : 0);
					y += lh;
				}
				if (w > ancho && pa->clase != P_PRE) {
					/* una palabra que no cabe (una dirección larga): a trozos */
					u32 c = a;

					while (c < b) {
						u32 e2 = c + 1;

						while (e2 < b && ancho_trozo(d->texto + c, e2 + 1 - c, tr->estilo, ts) < ancho - (x - x0 - sangria))
							e2++;
						while (e2 < b && ((u8)d->texto[e2] & 0xC0) == 0x80)
							e2++;
						pon_pieza(x, y, c, e2 - c, tr->estilo, tr->enlace, k, ts);
						if (tr->estilo & E_ENLACE)
							pon_zona(x, y - lh * 3 / 4, ancho_trozo(d->texto + c, e2 - c, tr->estilo, ts), lh, Z_ENLACE, k, tr->enlace);
						c = e2;
						if (c < b) {
							x = x0 + sangria;
							y += lh;
						} else
							x += ancho_trozo(d->texto + a, 0, tr->estilo, ts);
					}
					x = x0 + sangria + ancho_trozo(d->texto + a, 0, tr->estilo, ts);
				} else {
					pon_pieza(x, y, a, sp - a, tr->estilo, tr->enlace, k, ts);
					if (tr->estilo & E_ENLACE)
						pon_zona(x, y - lh * 3 / 4, w, lh, Z_ENLACE, k, tr->enlace);
					x += ancho_trozo(d->texto + a, sp - a, tr->estilo, ts);
				}
				a = sp;
			}
		}
		y += lh - lh * 3 / 4;
		if (pa->clase == P_CITA)
			pon_adorno(x0 + sangria - ui_esc(2), y_ini, y, 0, k, pa->nivel, 0, 0);
		x = x0;
	}
	return y;
}

/* lo de arriba de cada mensaje: asunto, de, para, fecha, avisos, adjuntos.
 * Lo pinta pinta_cab con la misma cuenta: aquí solo se mide y se apuntan
 * las zonas */
static int alto_cab(int k, int an, int pintar, lienzo *l, int x0, int y0, int dy);

static void coloca(int an)
{
	int k, y = 0, m = ui_esc(18);

	V.np = 0;
	V.nz = 0;
	V.nad = 0;
	for (k = 0; k < V.n; k++) {
		V.cab_y[k] = y;
		y = alto_cab(k, an, 0, NULL, 0, y, 0);
		y = coloca_doc(k, m, y + ui_esc(8), an - 2 * m - UI_DESP);
		y += ui_esc(24);
		if (k + 1 < V.n)
			pon_adorno(m, y - ui_esc(12), 0, 4, k, 0, an - 2 * m, 0);
	}
	V.alto = y;
	V.ancho = an;
}

/* ---- pintar ---- */
static void caja_aviso(lienzo *l, int x, int y, int an, int al, const char *t, int dy)
{
	int t2 = ui_esc(16);

	lz_redondeado(l, x, y - dy, an, al, 6, ui_t->fondo2);
	lz_marco_redondeado(l, x, y - dy, an, al, 6, UI_RAYA_FUERTE);
	lz_rect(l, x + 1, y - dy + 6, 3, al - 12, UI_TINTA);
	c64_icono(l, CI_AVISO, x + ui_esc(10), y - dy + (al - t2) / 2, t2, UI_TINTA);
	c64_texto_corta(l, x + ui_esc(10) + t2 + ui_esc(8), y - dy + (al - lz_ui_alto()) / 2 + lz_ui_base(), t, an - t2 - ui_esc(30), UI_TINTA, 0, 0);
}

static void tam_texto(u32 n, char *d, int cabe)
{
	if (n < 1024)
		fmt(d, (u32)cabe, "%u B", (unsigned)n);
	else if (n < 1024 * 1024)
		fmt(d, (u32)cabe, "%u KB", (unsigned)((n + 512) / 1024));
	else
		fmt(d, (u32)cabe, "%u,%u MB", (unsigned)(n / (1024 * 1024)), (unsigned)(n % (1024 * 1024) * 10 / (1024 * 1024)));
}

static int alto_cab(int k, int an, int pintar, lienzo *l, int x0, int y0, int dy)
{
	Msg *m = &V.m[k];
	int u = lz_ui_alto(), mg = ui_esc(18), y = y0 + ui_esc(14), tb = tam_base(), w = an - 2 * mg - UI_DESP, i;
	char t[800];

	/* el asunto (solo en el primero de la conversación) */
	if (k == 0) {
		int ta = tb * 3 / 2;

		if (pintar)
			c64_texto_corta(l, x0 + mg, y - dy + ta, m->asunto, w, UI_TINTA, TX_NEGRITA, ta);
		y += ta * 3 / 2 + ui_esc(4);
	}
	/* de y la fecha */
	if (pintar) {
		int wf = c64_ancho(m->fecha, 0, 0), t2 = ui_esc(16);

		c64_icono(l, CI_PERSONA, x0 + mg, y - dy + (u - t2) / 2, t2, UI_TINTA_GRIS);
		c64_texto_corta(l, x0 + mg + t2 + ui_esc(8), y - dy + lz_ui_base(), m->de, w - wf - t2 - ui_esc(20), UI_TINTA, TX_NEGRITA, 0);
		c64_texto(l, x0 + an - mg - UI_DESP - wf, y - dy + lz_ui_base(), m->fecha, UI_TINTA_GRIS, 0, 0);
	}
	y += u + ui_esc(2);
	if (m->para[0]) {
		fmt(t, sizeof t, "Para: %s", m->para);
		if (pintar)
			c64_texto_corta(l, x0 + mg, y - dy + lz_ui_base(), t, w, UI_TINTA_GRIS, 0, 0);
		y += u;
	}
	if (m->cc[0]) {
		fmt(t, sizeof t, "Copia: %s", m->cc);
		if (pintar)
			c64_texto_corta(l, x0 + mg, y - dy + lz_ui_base(), t, w, UI_TINTA_GRIS, 0, 0);
		y += u;
	}
	y += ui_esc(6);
	/* los avisos */
	if (m->grave || m->supl[0]) {
		fmt(t, sizeof t, "%s%s", m->grave >= 2 ? "¡Cuidado! " : "Ojo: ", m->supl);
		if (pintar)
			caja_aviso(l, x0 + mg, y, w, u + ui_esc(14), t, dy);
		y += u + ui_esc(20);
	}
	if (m->doc && m->doc->enganosos) {
		fmt(t, sizeof t, "%u enlace%s dice%s un sitio y lleva%s a otro: van con «⚠»; al pulsarlos se ve adónde.", (unsigned)m->doc->enganosos,
		    m->doc->enganosos > 1 ? "s" : "", m->doc->enganosos > 1 ? "n" : "", m->doc->enganosos > 1 ? "n" : "");
		if (pintar)
			caja_aviso(l, x0 + mg, y, w, u + ui_esc(14), t, dy);
		y += u + ui_esc(20);
	}
	if (m->doc && m->doc->remotas && !m->img_fuera) {
		int bw = c64_ancho("Cargar las imágenes", TX_NEGRITA, 0) + ui_esc(24);

		fmt(t, sizeof t, "%u imagen%s de fuera sin cargar (así no se sabe que lo ha leído).", (unsigned)m->doc->remotas,
		    m->doc->remotas > 1 ? "es" : "");
		if (pintar) {
			caja_aviso(l, x0 + mg, y, w - bw - ui_esc(8), u + ui_esc(14), t, dy);
			lz_redondeado(l, x0 + mg + w - bw, y - dy, bw, u + ui_esc(14), 6, ui_t->boton);
			lz_marco_redondeado(l, x0 + mg + w - bw, y - dy, bw, u + ui_esc(14), 6, UI_RAYA_FUERTE);
			c64_texto(l, x0 + mg + w - bw + ui_esc(12), y - dy + ui_esc(7) + lz_ui_base(), "Cargar las imágenes", UI_TINTA, TX_NEGRITA, 0);
		} else
			pon_zona(x0 + mg + w - bw, y, bw, u + ui_esc(14), Z_IMAGENES, k, 0);
		y += u + ui_esc(20);
	}
	if (m->doc && m->doc->habia_scripts) {
		if (pintar)
			caja_aviso(l, x0 + mg, y, w, u + ui_esc(14), "Llevaba código (JavaScript): quitado, no se ejecuta.", dy);
		y += u + ui_esc(20);
	}
	/* los adjuntos: fichas en fila (y las que no caben, debajo) */
	if (m->m && mime_n_adjuntos(m->m)) {
		int x = mg, h = u + ui_esc(16), t2 = ui_esc(14);

		for (i = 0; i < mime_n_adjuntos(m->m) && i < 60; i++) {
			int p = mime_adjunto(m->m, i), cw;
			char tm[24];

			if (p < 0)
				break;
			tam_texto(m->m->partes[p].tam, tm, sizeof tm);
			fmt(t, sizeof t, "%s · %s", m->m->partes[p].nombre[0] ? m->m->partes[p].nombre : "adjunto", tm);
			cw = c64_ancho(t, 0, 0) + t2 + ui_esc(26);
			if (cw > w)
				cw = w;
			if (x + cw > mg + w && x > mg) {
				x = mg;
				y += h + ui_esc(6);
			}
			if (pintar) {
				lz_redondeado(l, x0 + x, y - dy, cw, h, h / 2, ui_t->boton);
				lz_marco_redondeado(l, x0 + x, y - dy, cw, h, h / 2, UI_RAYA_FUERTE);
				c64_icono(l, CI_CLIP, x0 + x + ui_esc(10), y - dy + (h - t2) / 2, t2, UI_TINTA);
				c64_texto_corta(l, x0 + x + ui_esc(10) + t2 + ui_esc(6), y - dy + (h - u) / 2 + lz_ui_base(), t, cw - t2 - ui_esc(26), UI_TINTA, 0, 0);
			} else
				pon_zona(x, y, cw, h, Z_ADJUNTO, k, p);
			x += cw + ui_esc(8);
		}
		y += h + ui_esc(10);
	}
	if (pintar)
		lz_raya_h(l, x0 + mg, y - dy, w, UI_RAYA);
	return y;
}

void vista_pinta(lienzo *l, int x0, int y0, int an, int al)
{
	int i, mg = ui_esc(18);

	lz_rect(l, x0, y0, an, al, UI_BLANCO);
	if (!vista_hay()) {
		const char *t = G.n_filas ? "Elija un mensaje de la lista." : "";
		int t2 = ui_esc(48);

		c64_icono(l, CI_SOBRE_ABIERTO, x0 + (an - t2) / 2, y0 + al / 2 - t2 - ui_esc(10), t2, UI_RAYA_FUERTE);
		c64_texto(l, x0 + (an - c64_ancho(t, 0, 0)) / 2, y0 + al / 2 + ui_esc(10), t, UI_TINTA_GRIS, 0, 0);
		return;
	}
	if (V.ancho != an)
		coloca(an);
	if (V.dy > V.alto - al)
		V.dy = V.alto - al;
	if (V.dy < 0)
		V.dy = 0;
	lz_recorte(l, x0, y0, an, al);
	/* las cabeceras (con la misma cuenta que al colocar) */
	for (i = 0; i < V.n; i++)
		alto_cab(i, an, 1, l, x0, y0 + V.cab_y[i], V.dy);
	/* los adornos */
	for (i = 0; i < V.nad; i++) {
		int ay = y0 + V.ad[i].y0 - V.dy;

		switch (V.ad[i].que) {
		case 0:	/* la raya de una cita (más gruesa cuanto más dentro: la forma) */
			lz_rect(l, x0 + V.ad[i].x, ay, 3, V.ad[i].y1 - V.ad[i].y0, UI_RAYA_FUERTE);
			break;
		case 1:	/* <hr> */
		case 4:	/* entre los mensajes de una conversación */
			lz_raya_h(l, x0 + V.ad[i].x, ay, V.ad[i].an, V.ad[i].que == 4 ? UI_RAYA_FUERTE : UI_RAYA);
			break;
		case 2:	/* una fila de tabla */
			lz_raya_h(l, x0 + V.ad[i].x, y0 + V.ad[i].y1 - V.dy, V.ad[i].an, UI_RAYA);
			break;
		case 3: {	/* una imagen */
			Msg *m = &V.m[V.ad[i].msg];
			int e = V.ad[i].k;

			if (m->img && m->img[e])
				lz_imagen(l, m->img[e], m->img_an[e], m->img_al[e], x0 + V.ad[i].x, ay, V.ad[i].an, V.ad[i].al, 1);
			else {
				Imagen *g = m->doc && e < (int)m->doc->n_imagenes ? &m->doc->imagenes[e] : NULL;
				int t2 = ui_esc(14);

				lz_marco_redondeado(l, x0 + V.ad[i].x, ay, V.ad[i].an, V.ad[i].al, 4, UI_RAYA);
				c64_icono(l, CI_IMAGEN, x0 + V.ad[i].x + ui_esc(6), ay + (V.ad[i].al - t2) / 2, t2, UI_TINTA_GRIS);
				c64_texto_corta(l, x0 + V.ad[i].x + t2 + ui_esc(12), ay + (V.ad[i].al - lz_ui_alto()) / 2 + lz_ui_base(),
						g && g->rastreo ? "(un píxel espía: no se carga)" : g && g->alt && g->alt[0] ? g->alt :
						g && g->remota ? "imagen de fuera" : "imagen", V.ad[i].an - t2 - ui_esc(18), UI_TINTA_GRIS, TX_CURSIVA, 0);
			}
			break;
		}
		}
	}
	/* el texto */
	for (i = 0; i < V.np; i++) {
		Pieza *p = &V.p[i];
		int y = y0 + p->y - V.dy;
		Doc *d = V.m[p->msg].doc;
		char b[1100];
		u32 n = p->n < sizeof b - 8 ? p->n : sizeof b - 8;
		u32 c = UI_TINTA;
		int x = x0 + p->x;

		if (y < y0 - 40 || y > y0 + al + 40)
			continue;
		memcpy(b, d->texto + p->ini, n);
		b[n] = 0;
		if (p->estilo & E_ENLACE) {
			c = UI_ACENTO;
			if (p->enlace < d->n_enlaces && d->enlaces[p->enlace].enganoso) {
				/* el «⚠» delante, la forma; y el texto en la tinta (no solo el color) */
				int t2 = ui_esc(12);

				c64_icono(l, CI_AVISO, x - t2 - 2, y - t2 + 1, t2, UI_TINTA);
				c = UI_TINTA;
			}
		}
		if (p->estilo & E_MONO)
			lz_rect(l, x - 1, y - lz_ui_base(), c64_ancho(b, TX_MONO, p->tam), lz_ui_alto(), ui_t->fondo);
		c64_texto(l, x, y, b, c, estilo_tx(p->estilo) | (p->estilo & E_TACHADO ? 0 : 0), p->tam);
		if (p->estilo & E_TACHADO)
			lz_raya_h(l, x, y - lz_ui_alto() / 3, c64_ancho(b, estilo_tx(p->estilo), p->tam), c);
	}
	lz_sin_recorte(l);
	(void)mg;
	{
		ui_desp d = { x0 + an - UI_DESP, y0, UI_DESP, al, V.alto, al, V.dy };

		if (V.alto > al)
			ui_desp_pinta(l, &d, 0);
	}
}

void vista_rueda(int pasos)
{
	V.dy -= pasos * lz_ui_alto() * 3;
	if (V.dy < 0)
		V.dy = 0;
	G.sucio = 1;
}

/* ---- los adjuntos ---- */
static const char *programa_para(const char *nombre, int *peligro)
{
	static const struct { const char *ext, *prog; } t[] = {
		{ ".odt", "/PLUMA" }, { ".docx", "/PLUMA" }, { ".doc", "/PLUMA" }, { ".rtf", "/PLUMA" }, { ".plu", "/PLUMA" },
		{ ".ods", "/CUENTAS" }, { ".xlsx", "/CUENTAS" }, { ".xls", "/CUENTAS" }, { ".csv", "/CUENTAS" }, { ".hoj", "/CUENTAS" },
		{ ".txt", "/NOTAS" }, { ".log", "/NOTAS" }, { ".md", "/NOTAS" },
		{ ".pdf", "/NAVEGADOR" }, { ".html", "/NAVEGADOR" }, { ".htm", "/NAVEGADOR" }, { ".png", "/NAVEGADOR" },
		{ ".jpg", "/NAVEGADOR" }, { ".jpeg", "/NAVEGADOR" }, { ".gif", "/NAVEGADOR" }, { ".webp", "/NAVEGADOR" },
		{ ".svg", "/NAVEGADOR" }, { ".ics", "/AGENDA" }, { ".vcf", "/AGENDA" }, { ".eml", "/CORREO" },
	};
	static const char *const malos[] = { ".exe", ".com", ".bat", ".cmd", ".scr", ".pif", ".msi", ".js", ".jse", ".vbs", ".vbe",
					     ".wsf", ".ps1", ".sh", ".bin", ".elf", ".jar", ".lnk", ".hta", ".cpl", ".reg", ".iso", ".img",
					     ".h64p", ".app", ".dll", ".docm", ".xlsm", ".pptm" };
	char n[300];
	const char *e;
	unsigned i;

	c64_normaliza(nombre, n, sizeof n);
	e = strrchr(n, '.');
	*peligro = 0;
	if (!e)
		return NULL;
	for (i = 0; i < sizeof malos / sizeof malos[0]; i++)
		if (!strcmp(e, malos[i])) {
			*peligro = 1;
			return NULL;
		}
	for (i = 0; i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(e, t[i].ext))
			return t[i].prog;
	return NULL;
}

/* el nombre sin carpetas ni cosas raras */
static void nombre_seguro(const char *n, char *d, int cabe)
{
	int k = 0;
	const char *b = strrchr(n, '/');

	if (b)
		n = b + 1;
	if ((b = strrchr(n, '\\')))
		n = b + 1;
	for (; *n && k + 1 < cabe; n++) {
		u8 c = (u8)*n;

		d[k++] = c < 32 || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' ? '_' : (char)c;
	}
	d[k] = 0;
	if (!d[0] || !strcmp(d, ".") || !strcmp(d, ".."))
		copia(d, "adjunto", (u32)cabe);
}

static int guarda_adjunto(Msg *m, int p, const char *carpeta, char *ruta, int cabe)
{
	u32 n;
	u8 *d = mime_cuerpo(m->m, p, &n);
	char nom[260];
	void *f;
	int i;

	if (!d)
		return -1;
	nombre_seguro(m->m->partes[p].nombre, nom, sizeof nom);
	fmt(ruta, (u32)cabe, "%s/%s", carpeta, nom);
	/* (si ya hay uno con ese nombre: «nombre (2).ext») */
	for (i = 2; cso_existe(ruta, NULL) && i < 100; i++) {
		char base[260], *e;

		copia(base, nom, sizeof base);
		e = strrchr(base, '.');
		if (e) {
			*e = 0;
			fmt(ruta, (u32)cabe, "%s/%s (%d).%s", carpeta, base, i, e + 1);
		} else
			fmt(ruta, (u32)cabe, "%s/%s (%d)", carpeta, base, i);
	}
	f = cso_abre(ruta, SO_CREAR);
	if (!f || cso_escribe(f, d, n)) {
		if (f)
			cso_cierra(f);
		cso_suelta(d);
		return -1;
	}
	cso_cierra(f);
	cso_suelta(d);
	return 0;
}

static void abre_adjunto(int k, int p, int guardar)
{
	Msg *m = &V.m[k];
	char car[300], ruta[600], t[900];
	int peligro;
	const char *prog = programa_para(m->m->partes[p].nombre, &peligro);

	if (guardar || peligro || !prog) {
		if (peligro && !guardar)
			aviso("Un programa", "Este adjunto es un programa o algo que se ejecuta: no se abre nunca desde el correo "
				     "(es la forma más corriente de colar un virus). Se guarda en Documentos por si de verdad lo necesita.");
		if (cso_carpeta_documentos(car, sizeof car) || guarda_adjunto(m, p, car, ruta, sizeof ruta)) {
			c64_estado("No se ha podido guardar el adjunto.");
			return;
		}
		if (!prog && !peligro && !guardar) {
			fmt(t, sizeof t, "No hay ningún programa para este tipo de archivo: se ha guardado en\n%s", ruta);
			aviso("Adjunto guardado", t);
		}
		c64_estado("Guardado en %s", ruta);
		return;
	}
	if (cso_carpeta_paso(car, sizeof car) || guarda_adjunto(m, p, car, ruta, sizeof ruta)) {
		c64_estado("No se ha podido preparar el adjunto.");
		return;
	}
	if (!strcmp(prog, "/NAVEGADOR")) {
		fmt(t, sizeof t, "file://%s", ruta);
		if (cso_lanza(prog, t) < 0)
			c64_estado("No se puede abrir el Navegador.");
	} else if (cso_lanza(prog, ruta) < 0)
		c64_estado("No se puede abrir %s.", prog + 1);
	else
		c64_estado("Abriendo %s con %s…", m->m->partes[p].nombre, prog + 1);
}

/* ---- los enlaces ---- */
static void abre_enlace(int k, int e)
{
	Doc *d = V.m[k].doc;
	Enlace *x;
	char t[1400];

	if (!d || e >= (int)d->n_enlaces)
		return;
	x = &d->enlaces[e];
	if (!x->href)
		return;
	if (x->enganoso) {
		fmt(t, sizeof t, "El enlace dice:\n  %.300s\npero lleva a:\n  %.600s\n\n%s\n¿Abrirlo de todas formas?", x->visible ? x->visible : "",
		    x->href, x->motivo);
		if (pregunta("Enlace engañoso", t, "No abrirlo", "Abrirlo", NULL) != 1)
			return;
	}
	if (!strncasecmp(x->href, "mailto:", 7)) {
		redacta_abre(RD_NUEVO, x->href + 7);
		return;
	}
	if (strncasecmp(x->href, "https://", 8) && strncasecmp(x->href, "http://", 7)) {
		fmt(t, sizeof t, "Este enlace no es de una página web: no se abre.\n%.600s", x->href);
		aviso("Enlace", t);
		return;
	}
	if (cso_lanza("/NAVEGADOR", x->href) < 0)
		c64_estado("No se puede abrir el Navegador.");
	else
		c64_estado("Abriendo %s en el Navegador…", x->href);
}

int vista_raton(const so_suceso *s, int x0, int y0)
{
	int i, x = s->x - x0, y = s->y - y0 + V.dy;

	if (!vista_hay() || s->clase != SO_BAJA)
		return 0;
	if (s->x >= x0 + V.ancho - UI_DESP && V.alto > 0) {
		/* la barra de desplazamiento: llevar ahí */
		V.dy = (int)((long)(s->y - y0) * V.alto / (G.al_cuerpo ? G.al_cuerpo : 1)) - G.al_cuerpo / 2;
		G.sucio = 1;
		return 1;
	}
	for (i = 0; i < V.nz; i++) {
		Zona *z = &V.z[i];

		if (x < z->x || x >= z->x + z->an || y < z->y || y >= z->y + z->al)
			continue;
		switch (z->que) {
		case Z_ENLACE: abre_enlace(z->msg, z->k); break;
		case Z_ADJUNTO: abre_adjunto(z->msg, z->k, (s->botones & SO_BOTON_DER) != 0); break;
		case Z_IMAGENES:
			G.cancelado = 0;
			red_espera = c64_espera_red;
			carga_imagenes(&V.m[z->msg], 1);
			c64_estado("Imágenes cargadas.");
			break;
		}
		G.sucio = 1;
		return 1;
	}
	return 0;
}

int vista_tecla(const so_suceso *s)
{
	int pag = G.al_cuerpo - lz_ui_alto() * 2;

	if (!vista_hay())
		return 0;
	switch (s->tecla) {
	case SO_T_ARRIBA: V.dy -= lz_ui_alto() * 2; break;
	case SO_T_ABAJO: V.dy += lz_ui_alto() * 2; break;
	case SO_T_RE_PAG: V.dy -= pag; break;
	case SO_T_AV_PAG: case ' ': V.dy += pag; break;
	case SO_T_INICIO: V.dy = 0; break;
	case SO_T_FIN: V.dy = V.alto; break;
	case 'I': {
		int k;

		G.cancelado = 0;
		red_espera = c64_espera_red;
		for (k = 0; k < V.n; k++)
			carga_imagenes(&V.m[k], 1);
		break;
	}
	default: return 0;
	}
	if (V.dy < 0)
		V.dy = 0;
	G.sucio = 1;
	return 1;
}
