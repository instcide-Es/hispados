/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/redacta64.c - Correo 64: escribir (nuevo,
 * responder, a todos, reenviar o seguir un borrador), en la ventana entera.
 *
 *  - De (la cuenta: se cambia con un clic), Para, Copia, Copia oculta y
 *    Asunto; las direcciones se completan solas con la libreta del Correo y
 *    los contactos de la Agenda (lo que empieza por lo escrito, sin tildes).
 *  - El texto, con formato de verdad (lo que se ve es lo que va): negrita
 *    (Ctrl+N), cursiva (Ctrl+K), subrayado (Ctrl+S), listas («• ») y citas
 *    («> »); se manda en HTML sencillo y, a la vez, en texto. Con «Con
 *    formato» apagado, solo texto.
 *  - La firma de la cuenta, debajo; lo citado, al responder.
 *  - Los adjuntos (Adjuntar… o Ctrl+J), como fichas con su «×».
 *  - El borrador se guarda solo: 5 s después de escribir (o cada minuto
 *    escribiendo sin parar), en la carpeta de la oficina (hoy.c, recupera/):
 *    si se va la luz o se cierra de golpe, al abrir el Correo se ofrece
 *    recuperarlo. «Guardar borrador» (Ctrl+G) lo deja además en Borradores
 *    del servidor (o en este equipo, sin red).
 *  - Enviar (Ctrl+Intro): sin red, a la bandeja de salida (se manda al
 *    conectar); queda en Enviados. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "c64ui.h"

#define MAX_ADJ 16
#define CAMPO 1200
enum { F_PARA, F_CC, F_CCO, F_ASUNTO, F_TEXTO };
#define ES_N 1
#define ES_K 2
#define ES_S 4

/* (las rayas y los polígonos del lienzo van en dieciseisavos de punto) */
static void ln(lienzo *l, int x0, int y0, int x1, int y1, int g, u32 c)
{
	lz_linea(l, x0 * 16 + 8, y0 * 16 + 8, x1 * 16 + 8, y1 * 16 + 8, g * 16, c);
}

static struct {
	int como, cuenta;
	char campo[4][CAMPO];
	int ccur[4];
	int foco;
	u32 *t;
	u8 *e;
	int n, cabe, cur, sel, dy;
	u8 estilo;		/* el de lo que se escribe ahora */
	int html;
	char adj_nombre[MAX_ADJ][200], adj_ruta[MAX_ADJ][400];
	u8 *adj_datos[MAX_ADJ];	/* (los de un reenvío: memoria del motor) */
	u32 adj_n[MAX_ADJ];
	int nadj;
	char en_resp[300], refs[1200];
	u32 uid_borrador, uid_original;
	int car_original;
	u32 version, copiada;
	u32 guardada;		/* la versión que está en Borradores (hoy.c: lo de antes no hace falta copiarlo) */
	/* las sugerencias */
	char sug[8][200];
	int nsug, sug_sel;
	/* la geometría */
	int y_campo[4], x_campo, an_campo, h_campo, y_adj, ex, ey, ean, eal, y_de;
	int *lin, nlin, cabe_lin;
	int adj_x[MAX_ADJ], adj_an[MAX_ADJ], adj_h;
	int arrastra;
} R;

/* ---- la cinta de escribir ---- */
enum { R_ENVIAR = 300, R_ADJUNTAR, R_BORRADOR, R_NEGRITA, R_CURSIVA, R_SUBRAYA, R_LISTA, R_CITA, R_HTML, R_CERRAR, R_CC, R_TEMA };
#define BB(id, tipo, ic, ay, rot) { id, tipo, ic, ay, 0, 0, 0, "", 0, 0, 0, 0, 0, rot }
#define SEP { 0, UB_SEPARA, 0, NULL, 0, 0, 0, "", 0, 0, 0, 0, 0, NULL }
static ui_boton r_mensaje[] = {
	BB(R_ENVIAR, UB_BOTON, IC_NADA, "Enviar (Ctrl+Intro)", "Enviar"),
	BB(R_ADJUNTAR, UB_BOTON, IC_IMAGEN, "Adjuntar un archivo (Ctrl+J)", "Adjuntar"),
	BB(R_BORRADOR, UB_BOTON, IC_GUARDAR, "Guardar el borrador en el servidor (Ctrl+G); en este equipo se guarda solo", "Borrador"),
	SEP,
	BB(R_NEGRITA, UB_CONMUTA, IC_NEGRITA, "Negrita (Ctrl+N)", NULL),
	BB(R_CURSIVA, UB_CONMUTA, IC_CURSIVA, "Cursiva (Ctrl+K)", NULL),
	BB(R_SUBRAYA, UB_CONMUTA, IC_SUBRAYADO, "Subrayado (Ctrl+S)", NULL),
	BB(R_LISTA, UB_BOTON, IC_VINETAS, "Lista con viñetas", "Lista"),
	BB(R_CITA, UB_BOTON, IC_NADA, "Cita («> »)", "Cita"),
	SEP,
	BB(R_HTML, UB_CONMUTA, IC_NADA, "Con formato (HTML sencillo y texto) o solo texto", "Con formato"),
	BB(R_CC, UB_BOTON, IC_NADA, "Las copias (Copia y Copia oculta)", "Copias"),
	SEP,
	BB(R_CERRAR, UB_BOTON, IC_NADA, "Cerrar (Esc): pregunta si se guarda el borrador", "Cerrar"),
};
static ui_boton r_rapidos[] = {
	BB(R_ENVIAR, UB_BOTON, IC_NADA, "Enviar (Ctrl+Intro)", "Enviar"),
	BB(R_TEMA, UB_CONMUTA, IC_TEMA, "Oscuro o claro", NULL),
};
static ui_pestana r_pestanas[] = { { "Mensaje", r_mensaje, (int)(sizeof r_mensaje / sizeof r_mensaje[0]) } };
static ui_cinta rcinta = { r_pestanas, 1, 0, r_rapidos, 2 };
static int rc_encima = -1, rc_pulsado = -1, rc_encima_r = -1, rc_pulsado_r = -1;
static int ver_copias;

/* ---- el texto ---- */
static int hay_sitio(int mas)
{
	if (R.n + mas + 1 <= R.cabe)
		return 1;
	{
		int c = (R.n + mas + 1) * 2 + 256;
		u32 *t = realloc(R.t, (size_t)c * sizeof *t);
		u8 *e;

		if (!t)
			return 0;
		R.t = t;
		e = realloc(R.e, (size_t)c);
		if (!e)
			return 0;
		R.e = e;
		R.cabe = c;
	}
	return 1;
}

static void cambiado(void)
{
	R.version++;
	G.sucio = 1;
}

static void inserta(const u32 *l, const u8 *es, int n)
{
	int i;

	if (n <= 0 || !hay_sitio(n))
		return;
	memmove(R.t + R.cur + n, R.t + R.cur, (size_t)(R.n - R.cur) * sizeof *R.t);
	memmove(R.e + R.cur + n, R.e + R.cur, (size_t)(R.n - R.cur));
	for (i = 0; i < n; i++) {
		R.t[R.cur + i] = l[i];
		R.e[R.cur + i] = es ? es[i] : R.estilo;
	}
	R.n += n;
	R.cur += n;
	cambiado();
}

static void inserta_utf8(const char *s)
{
	u32 n = largo(s), i = 0, c, k = 0;
	u32 *v = malloc((n + 1) * sizeof *v);

	if (!v)
		return;
	while (i < n) {
		i += (u32)utf8_lee((const u8 *)s + i, n - i, &c);
		if (c != '\r')
			v[k++] = c;
	}
	inserta(v, NULL, (int)k);
	free(v);
}

static void borra_trozo(int a, int b)
{
	if (a > b) {
		int t = a;

		a = b;
		b = t;
	}
	if (a < 0)
		a = 0;
	if (b > R.n)
		b = R.n;
	if (a >= b)
		return;
	memmove(R.t + a, R.t + b, (size_t)(R.n - b) * sizeof *R.t);
	memmove(R.e + a, R.e + b, (size_t)(R.n - b));
	R.n -= b - a;
	R.cur = a;
	cambiado();
}

static int borra_sel(void)
{
	if (R.sel < 0 || R.sel == R.cur) {
		R.sel = -1;
		return 0;
	}
	borra_trozo(R.sel, R.cur);
	R.sel = -1;
	return 1;
}

/* el texto en UTF-8 (plano: sin estilos; «• » se queda) */
static char *texto_plano(int desde, int hasta)
{
	bufer b = { 0 };
	int i;

	for (i = desde; i < hasta; i++)
		buf_u32(&b, R.t[i]);
	buf_c(&b, 0);
	return (char *)b.d;
}

/* ---- a HTML sencillo ---- */
static void html_esc(bufer *b, u32 c)
{
	if (c == '<')
		buf_txt(b, "&lt;");
	else if (c == '>')
		buf_txt(b, "&gt;");
	else if (c == '&')
		buf_txt(b, "&amp;");
	else if (c == '"')
		buf_txt(b, "&quot;");
	else
		buf_u32(b, c);
}

static int empieza_url(int i, int fin)
{
	static const char *const p[] = { "https://", "http://" };
	int k, j;

	for (k = 0; k < 2; k++) {
		for (j = 0; p[k][j] && i + j < fin && R.t[i + j] == (u32)p[k][j]; j++)
			;
		if (!p[k][j])
			return 1;
	}
	return 0;
}

static void renglon_html(bufer *b, int a, int fin)
{
	int i = a;
	u8 es = 0;

	while (i < fin) {
		u8 e = R.e[i];

		if (e != es) {
			/* se cierran todos y se abren los de ahora (bien anidados) */
			if (es & ES_S)
				buf_txt(b, "</u>");
			if (es & ES_K)
				buf_txt(b, "</i>");
			if (es & ES_N)
				buf_txt(b, "</b>");
			if (e & ES_N)
				buf_txt(b, "<b>");
			if (e & ES_K)
				buf_txt(b, "<i>");
			if (e & ES_S)
				buf_txt(b, "<u>");
			es = e;
		}
		if (empieza_url(i, fin)) {
			int j = i, k;

			while (j < fin && R.t[j] != ' ' && R.t[j] != '\t')
				j++;
			buf_txt(b, "<a href=\"");
			for (k = i; k < j; k++)
				html_esc(b, R.t[k]);
			buf_txt(b, "\">");
			for (k = i; k < j; k++)
				html_esc(b, R.t[k]);
			buf_txt(b, "</a>");
			i = j;
			continue;
		}
		html_esc(b, R.t[i]);
		i++;
	}
	if (es & ES_S)
		buf_txt(b, "</u>");
	if (es & ES_K)
		buf_txt(b, "</i>");
	if (es & ES_N)
		buf_txt(b, "</b>");
}

static char *a_html(void)
{
	bufer b = { 0 };
	int i = 0, lista = 0, cita = 0;

	buf_txt(&b, "<!DOCTYPE html>\r\n<html><head><meta charset=\"utf-8\"></head><body style=\"font-family: sans-serif\">\r\n");
	while (i <= R.n) {
		int f = i, es_lista, es_cita, sal;

		while (f < R.n && R.t[f] != '\n')
			f++;
		es_lista = f - i >= 2 && R.t[i] == 0x2022 && R.t[i + 1] == ' ';
		es_cita = f - i >= 1 && R.t[i] == '>';
		if (es_lista && !lista)
			buf_txt(&b, "<ul>\r\n");
		if (!es_lista && lista)
			buf_txt(&b, "</ul>\r\n");
		if (es_cita && !cita)
			buf_txt(&b, "<blockquote style=\"border-left: 3px solid #888; margin-left: 4px; padding-left: 8px\">\r\n");
		if (!es_cita && cita)
			buf_txt(&b, "</blockquote>\r\n");
		lista = es_lista;
		cita = es_cita;
		sal = es_lista ? 2 : es_cita ? (f - i > 1 && R.t[i + 1] == ' ' ? 2 : 1) : 0;
		if (es_lista)
			buf_txt(&b, "<li>");
		renglon_html(&b, i + sal, f);
		buf_txt(&b, es_lista ? "</li>\r\n" : "<br>\r\n");
		i = f + 1;
	}
	if (lista)
		buf_txt(&b, "</ul>\r\n");
	if (cita)
		buf_txt(&b, "</blockquote>\r\n");
	buf_txt(&b, "</body></html>\r\n");
	buf_c(&b, 0);
	return (char *)b.d;
}

/* ---- el guardado automático (hoy.c): el formato propio ---- */
static void escribe_copia(const char *ruta)
{
	FILE *f = fopen(ruta, "w");
	int i;
	u8 es = 0;

	if (!f)
		return;
	fprintf(f, "correo64-borrador 1\ncuenta=%d\ncomo=%d\nhtml=%d\nen_resp=%s\nrefs=%s\nuid_borrador=%u\nuid_original=%u\ncar_original=%d\n", R.cuenta,
		R.como, R.html, R.en_resp, R.refs, (unsigned)R.uid_borrador, (unsigned)R.uid_original, R.car_original);
	for (i = 0; i < 4; i++)
		fprintf(f, "campo%d=%s\n", i, R.campo[i]);
	for (i = 0; i < R.nadj; i++)
		if (R.adj_ruta[i][0])
			fprintf(f, "adjunto=%s|%s\n", R.adj_ruta[i], R.adj_nombre[i]);
	fputs("--\n", f);
	/* el texto: UTF-8, con \x01 y la cifra del estilo donde cambia */
	for (i = 0; i < R.n; i++) {
		char u[8];
		int k;

		if (R.e[i] != es) {
			es = R.e[i];
			fputc(1, f);
			fputc('0' + es, f);
		}
		k = utf8_pon(R.t[i], u);
		fwrite(u, 1, (size_t)k, f);
	}
	fclose(f);
}

static int lee_copia(const char *ruta)
{
	u32 n, i;
	const char *e;
	u8 *d = so_lee_archivo(ruta, &n, 16u << 20, &e);
	char *p, *cuerpo;

	if (!d)
		return -1;
	cuerpo = strstr((char *)d, "\n--\n");
	if (strncmp((char *)d, "correo64-borrador 1\n", 20) || !cuerpo) {
		so_suelta(d);
		return -1;
	}
	*cuerpo = 0;
	cuerpo += 4;
	for (p = (char *)d; p && *p;) {
		char *f = strchr(p, '\n');

		if (f)
			*f = 0;
		if (!strncmp(p, "cuenta=", 7))
			R.cuenta = atoi(p + 7);
		else if (!strncmp(p, "como=", 5))
			R.como = atoi(p + 5);
		else if (!strncmp(p, "html=", 5))
			R.html = atoi(p + 5);
		else if (!strncmp(p, "en_resp=", 8))
			copia(R.en_resp, p + 8, sizeof R.en_resp);
		else if (!strncmp(p, "refs=", 5))
			copia(R.refs, p + 5, sizeof R.refs);
		else if (!strncmp(p, "uid_borrador=", 13))
			R.uid_borrador = (u32)atol(p + 13);
		else if (!strncmp(p, "uid_original=", 13))
			R.uid_original = (u32)atol(p + 13);
		else if (!strncmp(p, "car_original=", 13))
			R.car_original = atoi(p + 13);
		else if (!strncmp(p, "campo", 5) && p[5] >= '0' && p[5] <= '3' && p[6] == '=')
			copia(R.campo[p[5] - '0'], p + 7, CAMPO);
		else if (!strncmp(p, "adjunto=", 8) && R.nadj < MAX_ADJ) {
			char *b = strchr(p + 8, '|');

			if (b) {
				*b = 0;
				copia(R.adj_ruta[R.nadj], p + 8, sizeof R.adj_ruta[0]);
				copia(R.adj_nombre[R.nadj], b + 1, sizeof R.adj_nombre[0]);
				R.nadj++;
			}
		}
		p = f ? f + 1 : NULL;
	}
	n = largo(cuerpo);
	R.estilo = 0;
	for (i = 0; i < n;) {
		u32 c;

		if (cuerpo[i] == 1 && i + 1 < n) {
			R.estilo = (u8)(cuerpo[i + 1] - '0') & 7;
			i += 2;
			continue;
		}
		i += (u32)utf8_lee((const u8 *)cuerpo + i, n - i, &c);
		inserta(&c, &R.estilo, 1);
	}
	R.estilo = 0;
	so_suelta(d);
	if (R.cuenta < 0 || R.cuenta >= n_cuentas)
		R.cuenta = 0;
	return 0;
}

int redacta_plazo(void)
{
	return (int)rec_plazo(R.version, R.guardada);
}

void redacta_copia(void)
{
	const char *r = rec_copia("BOR");
	char t[300];

	escribe_copia(r);
	fmt(t, sizeof t, "Correo: %s", R.campo[F_ASUNTO][0] ? R.campo[F_ASUNTO] : "(sin asunto)");
	rec_apunta("", 0, t, R.version);
	R.copiada = R.version;
	dice("correo: borrador guardado solo (%d letras)", R.n);
}

/* ---- preparar ---- */
static void limpia(void)
{
	int i;

	for (i = 0; i < R.nadj; i++)
		if (R.adj_datos[i])
			cso_suelta(R.adj_datos[i]);
	free(R.t);
	free(R.e);
	free(R.lin);
	memset(&R, 0, sizeof R);
	R.sel = -1;
	R.sug_sel = -1;
}

static int hay_re(const char *s, const char *pre)
{
	u32 n = largo(pre), i;

	for (i = 0; i < n; i++)
		if (!s[i] || (s[i] | 32) != (pre[i] | 32))
			return 0;
	return 1;
}

static void anade_dirs(char *d, u32 cabe, const char *valor, const char *quitar)
{
	Direccion v[32];
	int n, i;
	u32 k = largo(d);

	if (!valor)
		return;
	n = mime_direcciones(valor, largo(valor), v, 32);
	for (i = 0; i < n; i++) {
		char t[400];

		if (!v[i].dir[0] || (quitar && !strcasecmp(v[i].dir, quitar)) || strstr(d, v[i].dir))
			continue;
		if (v[i].nombre[0])
			fmt(t, sizeof t, "%s <%s>", v[i].nombre, v[i].dir);
		else
			fmt(t, sizeof t, "%s", v[i].dir);
		if (k + largo(t) + 3 < cabe)
			k += (u32)fmt(d + k, cabe - k, "%s%s", k ? ", " : "", t);
	}
}

static void cuenta_cursores(void)
{
	int i;

	for (i = 0; i < 4; i++)
		R.ccur[i] = (int)utf8_cuenta(R.campo[i], largo(R.campo[i]));
}

void redacta_abre(int como, const char *para)
{
	Mensaje *m = como == RD_NUEVO ? NULL : vista_mensaje();
	Sesion *s = c64_ses();
	char t[2000];

	if (!s && n_cuentas == 0)
		return;
	limpia();
	R.como = como;
	R.cuenta = G.cuenta;
	R.html = 1;
	R.foco = F_PARA;
	R.uid_original = vista_uid();
	R.car_original = vista_car();
	if (para) {
		copia(R.campo[F_PARA], para, CAMPO);
		{
			char *q = strchr(R.campo[F_PARA], '?');

			if (q)
				*q = 0;
		}
		R.foco = F_ASUNTO;
	}
	if (m && como != RD_BORRADOR) {
		char *asunto = mime_cabecera_texto(m, 0, "Subject"), *mid = mime_cabecera(m, 0, "Message-ID", 0);
		char *refs = mime_cabecera(m, 0, "References", 0);
		const char *pre = como == RD_REENVIAR ? "Rv: " : "Re: ";

		fmt(R.campo[F_ASUNTO], CAMPO, "%s%s",
		    asunto && (hay_re(asunto, "re:") || (como == RD_REENVIAR && (hay_re(asunto, "fwd:") || hay_re(asunto, "rv:")))) ? "" : pre,
		    asunto ? asunto : "");
		if (como != RD_REENVIAR) {
			char *rt = mime_cabecera(m, 0, "Reply-To", 0), *de = mime_cabecera(m, 0, "From", 0);

			t[0] = 0;
			anade_dirs(t, sizeof t, rt ? rt : de, NULL);
			copia(R.campo[F_PARA], t, CAMPO);
			if (como == RD_TODOS) {
				char *to = mime_cabecera(m, 0, "To", 0), *cc = mime_cabecera(m, 0, "Cc", 0);
				char c[2000] = "";

				anade_dirs(c, sizeof c, to, s ? s->c->correo : NULL);
				anade_dirs(c, sizeof c, cc, s ? s->c->correo : NULL);
				copia(R.campo[F_CC], c, CAMPO);
				if (c[0])
					ver_copias = 1;
				cso_suelta(to);
				cso_suelta(cc);
			}
			cso_suelta(rt);
			cso_suelta(de);
			if (mid) {
				copia(R.en_resp, mid, sizeof R.en_resp);
				fmt(R.refs, sizeof R.refs, "%s%s%s", refs ? refs : "", refs ? " " : "", mid);
			}
			R.foco = F_TEXTO;
		}
		cso_suelta(asunto);
		cso_suelta(mid);
		cso_suelta(refs);
	}
	/* el texto: el hueco, la firma y lo citado */
	if (como != RD_BORRADOR) {
		inserta_utf8("\n\n");
		if (s && s->c->firma[0]) {
			inserta_utf8("-- \n");
			inserta_utf8(s->c->firma);
			inserta_utf8("\n");
		}
	}
	if (m) {
		u32 n;
		char *pl = vista_texto_plano(&n), *de = mime_cabecera_texto(m, 0, "From"), *fe = mime_cabecera(m, 0, "Date", 0);
		char fl[80] = "";

		if (fe) {
			i64 x = mime_fecha(fe, largo(fe));

			if (x)
				mime_fecha_larga(x, cso_zona(x), fl, sizeof fl);
		}
		if (como == RD_BORRADOR) {
			const char *h[] = { "To", "Cc", "Bcc", "Subject" };
			int i;

			for (i = 0; i < 4; i++) {
				char *x = mime_cabecera_texto(m, 0, h[i]);

				copia(R.campo[i], x ? x : "", CAMPO);
				cso_suelta(x);
			}
			if (pl)
				inserta_utf8(pl);
			R.uid_borrador = R.uid_original;
		} else if (como == RD_REENVIAR) {
			char *as = mime_cabecera_texto(m, 0, "Subject"), *pa = mime_cabecera_texto(m, 0, "To");

			fmt(t, sizeof t, "\n---------- Mensaje reenviado ----------\nDe: %s\nFecha: %s\nAsunto: %s\nPara: %s\n\n", de ? de : "", fl,
			    as ? as : "", pa ? pa : "");
			inserta_utf8(t);
			if (pl)
				inserta_utf8(pl);
			cso_suelta(as);
			cso_suelta(pa);
		} else if (pl) {
			char *p = pl;

			fmt(t, sizeof t, "El %s, %s escribió:\n", fl[0] ? fl : "día", de ? de : "alguien");
			inserta_utf8(t);
			while (*p) {
				char *e = strchr(p, '\n');
				u32 l = e ? (u32)(e - p) : largo(p);
				char r[1100];

				fmt(r, sizeof r, ">%s%.*s\n", p[0] == '>' ? "" : " ", (int)(l > 1000 ? 1000 : l), p);
				inserta_utf8(r);
				p += l;
				if (*p)
					p++;
			}
		}
		cso_suelta(pl);
		cso_suelta(de);
		cso_suelta(fe);
		if (como == RD_REENVIAR || como == RD_BORRADOR) {
			int k;

			for (k = 0; k < mime_n_adjuntos(m) && R.nadj < MAX_ADJ; k++) {
				int a = mime_adjunto(m, k);
				u32 n2;
				u8 *d = mime_cuerpo(m, a, &n2);

				if (!d)
					continue;
				copia(R.adj_nombre[R.nadj], m->partes[a].nombre[0] ? m->partes[a].nombre : "adjunto", 200);
				R.adj_datos[R.nadj] = d;
				R.adj_n[R.nadj] = n2;
				R.nadj++;
			}
		}
	}
	R.cur = 0;
	cuenta_cursores();
	R.version = 1;
	R.copiada = 1;
	R.guardada = 1;		/* (lo de partida no se copia hasta que se cambie) */
	G.redactando = 1;
	G.sucio = 1;
	c64_estado("Escribiendo: se guarda solo en el equipo mientras tanto");
	dice("correo: escribiendo (%s)", como == RD_NUEVO ? "nuevo" : como == RD_RESPONDER ? "responder" : como == RD_TODOS ? "a todos" :
	     como == RD_REENVIAR ? "reenviar" : "borrador");
}

void redacta_recupera(void)
{
	static rec_pendiente rp;
	char t[700];

	if (!rec_busca(&rp))
		return;
	fmt(t, sizeof t, "El Correo guardó %s un mensaje a medio escribir, pero se cerró antes de enviarlo.\n«%s»\n¿Quiere seguir con él?",
	    rp.cuando, rp.titulo);
	switch (pregunta("Recuperar un mensaje", t, "Seguir con él", "Ahora no", "Tirarlo")) {
	case 0:
		limpia();
		if (lee_copia(rp.copia) == 0) {
			rec_toma(&rp, "BOR");
			cuenta_cursores();
			R.foco = F_TEXTO;
			R.version = 2;
			R.copiada = 2;
			R.guardada = 0;	/* (lo recuperado no está en ningún sitio más) */
			G.redactando = 1;
			G.sucio = 1;
			dice("correo: borrador recuperado");
		}
		break;
	case 2:
		rec_descarta(&rp);
		break;
	}
}

/* ---- enviar y guardar ---- */
static int direcciones(int campo, char *dests, u32 cabe, u32 *k, char *malo, u32 mc)
{
	Direccion v[64];
	int n, i;

	n = mime_direcciones(R.campo[campo], largo(R.campo[campo]), v, 64);
	for (i = 0; i < n; i++) {
		if (!mime_dir_valida(v[i].dir)) {
			copia(malo, v[i].dir[0] ? v[i].dir : v[i].nombre, mc);
			return -1;
		}
		if (*k + largo(v[i].dir) + 2 < cabe)
			*k += (u32)fmt(dests + *k, cabe - *k, "%s%s", *k ? "," : "", v[i].dir);
	}
	if (!n) {
		for (i = 0; R.campo[campo][i] == ' ' || R.campo[campo][i] == ','; i++)
			;
		if (R.campo[campo][i]) {
			copia(malo, R.campo[campo], mc);
			return -1;
		}
	}
	return n;
}

static Adjunto adj_r[MAX_ADJ];

static void haz_redactado(Redactado *r, Sesion *s, char **texto, char **html)
{
	int i;

	memset(r, 0, sizeof *r);
	copia(r->de.nombre, s->c->visible, sizeof r->de.nombre);
	copia(r->de.dir, s->c->correo, sizeof r->de.dir);
	r->para = R.campo[F_PARA];
	r->cc = R.campo[F_CC][0] ? R.campo[F_CC] : NULL;
	r->cco = R.campo[F_CCO][0] ? R.campo[F_CCO] : NULL;
	r->asunto = R.campo[F_ASUNTO];
	*texto = texto_plano(0, R.n);
	r->texto = *texto ? *texto : "";
	*html = R.html ? a_html() : NULL;
	r->html = *html;
	for (i = 0; i < R.nadj; i++) {
		memset(&adj_r[i], 0, sizeof adj_r[i]);
		if (R.adj_datos[i]) {
			adj_r[i].datos = R.adj_datos[i];
			adj_r[i].n = R.adj_n[i];
		} else
			adj_r[i].ruta = R.adj_ruta[i];
		adj_r[i].nombre = R.adj_nombre[i];
	}
	r->adjuntos = adj_r;
	r->n_adjuntos = R.nadj;
	r->en_respuesta_a = R.en_resp[0] ? R.en_resp : NULL;
	r->referencias = R.refs[0] ? R.refs : NULL;
	r->programa = CORREO64_PROGRAMA;
	r->fecha = cso_ahora();
	r->zona = cso_zona(r->fecha);
}

static void cierra(void)
{
	rec_quita();
	limpia();
	G.redactando = 0;
	G.sucio = 1;
}

static void envia(void)
{
	char dests[4000], malo[300], t[700];
	u32 k = 0;
	int n = 0, x, c;
	Redactado r;
	char *texto, *html;
	Sesion *s;
	int cu = G.cuenta;

	for (c = F_PARA; c <= F_CCO; c++) {
		x = direcciones(c, dests, sizeof dests, &k, malo, sizeof malo);
		if (x < 0) {
			fmt(t, sizeof t, "«%s» no es una dirección de correo válida (como ana@ejemplo.es).", malo);
			aviso("Enviar", t);
			R.foco = c;
			return;
		}
		n += x;
	}
	if (!n) {
		aviso("Enviar", "Falta a quién se manda (Para).");
		R.foco = F_PARA;
		return;
	}
	if (!R.campo[F_ASUNTO][0] && pregunta("Enviar", "El mensaje no lleva asunto. ¿Enviarlo así?", "Enviarlo", "Ponerle asunto", NULL) != 0) {
		R.foco = F_ASUNTO;
		return;
	}
	G.cuenta = R.cuenta;
	s = c64_ses();
	G.cuenta = cu;
	if (!s)
		return;
	if (!s->clave[0]) {
		fmt(t, sizeof t, "La contraseña de %s:", s->c->correo);
		if (!pide_clave("Contraseña", t, s->clave, sizeof s->clave))
			return;
	}
	haz_redactado(&r, s, &texto, &html);
	G.cancelado = 0;
	red_espera = c64_espera_red;
	c64_estado("Enviando… (Esc para dejarlo)");
	c64_pinta();
	x = motor_envia(s, &r, dests);
	so_suelta(texto);
	so_suelta(html);
	if (x < 0) {
		fmt(t, sizeof t, "No se ha enviado: %s", s->error);
		aviso("Enviar", t);
		return;
	}
	for (c = F_PARA; c <= F_CCO; c++) {
		Direccion v[64];
		int m = mime_direcciones(R.campo[c], largo(R.campo[c]), v, 64), i;

		for (i = 0; i < m; i++)
			if (mime_dir_valida(v[i].dir))
				libreta_usa(v[i].nombre, v[i].dir);
	}
	libreta_guarda();
	if ((R.como == RD_RESPONDER || R.como == RD_TODOS || R.como == RD_REENVIAR) && R.uid_original && s->buz_abierto && s->sel == R.car_original) {
		Ficha *f = buzon_busca(&s->buz, R.uid_original);

		if (f)
			motor_marca(s, &f, 1, R.como == RD_REENVIAR ? B_REENVIADO : B_RESPONDIDO, 1);
	}
	if (R.uid_borrador && s->buz_abierto && s->sel >= 0 && (s->car[s->sel].marcas & CM_BORRADORES)) {
		Ficha *f = buzon_busca(&s->buz, R.uid_borrador);

		if (f)
			motor_borra(s, &f, 1);
	}
	dice("correo: enviado «%s» a %s (%d adjuntos%s)", R.campo[F_ASUNTO], dests, R.nadj, R.html ? ", con formato" : "");
	c64_estado(x ? "%s" : "Enviado.", s->error);
	cierra();
	c64_rehaz_lista();
}

static int guarda_borrador(void)
{
	Redactado r;
	char *texto, *html;
	Sesion *s;
	int x, cu = G.cuenta;

	G.cuenta = R.cuenta;
	s = c64_ses();
	G.cuenta = cu;
	if (!s)
		return -1;
	haz_redactado(&r, s, &texto, &html);
	G.cancelado = 0;
	red_espera = c64_espera_red;
	x = motor_borrador(s, &r, &R.uid_borrador);
	so_suelta(texto);
	so_suelta(html);
	if (x < 0) {
		c64_estado("No se ha guardado el borrador: %s", s->error);
		return -1;
	}
	R.guardada = R.version;
	c64_estado(x ? "%s" : "Borrador guardado en Borradores.", s->error);
	return 0;
}

int redacta_cierra_pregunta(void)
{
	if (R.version == 1 && !R.uid_borrador) {
		cierra();
		return 1;
	}
	switch (pregunta("Cerrar", "¿Guardar el mensaje en Borradores para seguir luego?", "Guardarlo", "No, tirarlo", "Seguir escribiendo")) {
	case 0:
		if (guarda_borrador())
			return 0;
		cierra();
		return 1;
	case 1:
		cierra();
		return 1;
	}
	return 0;
}

static void adjunta(void)
{
	char r[600] = "";

	if (R.nadj >= MAX_ADJ) {
		aviso("Adjuntar", "Ya lleva 16 adjuntos: no caben más.");
		return;
	}
	if (!elige_archivo("Adjuntar un archivo", r, sizeof r, 0) || !r[0])
		return;
	if (!cso_existe(r, NULL)) {
		aviso("Adjuntar", "No se encuentra ese archivo.");
		return;
	}
	copia(R.adj_ruta[R.nadj], r, sizeof R.adj_ruta[0]);
	copia(R.adj_nombre[R.nadj], sin_carpeta(r), sizeof R.adj_nombre[0]);
	R.nadj++;
	cambiado();
}

/* ---- colocar y pintar ---- */
static int cara_es(u8 e, int *f)
{
	*f = 0;
	return letra_cara(FAM_SANS, (e & ES_N) != 0, (e & ES_K) != 0, f);
}

/* el avance de una letra, en cuartos de punto */
static int avance(u32 c, u8 e)
{
	int f, cara = cara_es(e, &f), t = hoy_letra_actual() < 9 ? 13 : hoy_letra_actual();

	if (c == '\t')
		c = ' ';
	return lz_letra(NULL, cara, t * 4, f, 0, 0, c, 0);
}

static void parte_renglones(int an4)
{
	int i = 0, x = 0, ult_esp = -1, ini = 0;

	R.nlin = 0;
	if (R.cabe_lin < 64) {
		R.lin = realloc(R.lin, 64 * sizeof *R.lin);
		R.cabe_lin = 64;
	}
	R.lin[R.nlin++] = 0;
	for (i = 0; i < R.n; i++) {
		if (R.nlin + 2 >= R.cabe_lin) {
			int *l = realloc(R.lin, (size_t)R.cabe_lin * 2 * sizeof *l);

			if (!l)
				return;
			R.lin = l;
			R.cabe_lin *= 2;
		}
		if (R.t[i] == '\n') {
			R.lin[R.nlin++] = i + 1;
			ini = i + 1;
			x = 0;
			ult_esp = -1;
			continue;
		}
		x += avance(R.t[i], R.e[i]);
		if (R.t[i] == ' ')
			ult_esp = i;
		if (x > an4 && i > ini) {
			int corte = ult_esp > ini ? ult_esp + 1 : i;

			R.lin[R.nlin++] = corte;
			ini = corte;
			x = 0;
			ult_esp = -1;
			for (int j = corte; j <= i; j++)
				x += avance(R.t[j], R.e[j]);
		}
	}
}

static int linea_de(int pos)
{
	int l;

	for (l = R.nlin - 1; l > 0; l--)
		if (R.lin[l] <= pos)
			return l;
	return 0;
}

static int fin_linea(int l)
{
	int f = l + 1 < R.nlin ? R.lin[l + 1] : R.n;

	if (f > R.lin[l] && f <= R.n && f > 0 && R.t[f - 1] == '\n')
		f--;
	return f;
}

/* la posición del texto en (px, py) */
static int pos_en(int px, int py)
{
	int lh = lz_ui_alto() + ui_esc(4), l = (py - R.ey - ui_esc(8) + R.dy) / lh, i, x4, ini, fin;

	if (l < 0)
		l = 0;
	if (l >= R.nlin)
		return R.n;
	ini = R.lin[l];
	fin = fin_linea(l);
	x4 = (R.ex + ui_esc(12)) * 4;
	if (fin - ini >= 2 && R.t[ini] == '>')
		x4 += ui_esc(8) * 4;
	for (i = ini; i < fin; i++) {
		int a = avance(R.t[i], R.e[i]);

		if (x4 + a / 2 > px * 4)
			return i;
		x4 += a;
	}
	return fin;
}

static void pinta_campo(lienzo *l, int k, const char *rot)
{
	int y = R.y_campo[k], h = R.h_campo, base = y + (h - lz_ui_alto()) / 2 + lz_ui_base();

	c64_texto(l, ui_esc(16), base, rot, UI_TINTA_GRIS, 0, 0);
	lz_redondeado(l, R.x_campo, y, R.an_campo, h, 6, UI_BLANCO);
	if (R.foco == k)
		lz_marco_grueso(l, R.x_campo, y, R.an_campo, h, 2, UI_ACENTO);
	else
		lz_marco_redondeado(l, R.x_campo, y, R.an_campo, h, 6, UI_RAYA_FUERTE);
	c64_texto_corta(l, R.x_campo + ui_esc(10), base, R.campo[k], R.an_campo - ui_esc(20), UI_TINTA, k == F_ASUNTO ? TX_NEGRITA : 0, 0);
	if (R.foco == k) {
		char b[CAMPO];
		u32 i = 0, n = largo(R.campo[k]), c;
		int j = 0;

		while (i < n && j < R.ccur[k]) {
			i += (u32)utf8_lee((const u8 *)R.campo[k] + i, n - i, &c);
			j++;
		}
		copia(b, R.campo[k], i + 1 < sizeof b ? i + 1 : sizeof b);
		lz_rect(l, R.x_campo + ui_esc(10) + c64_ancho(b, k == F_ASUNTO ? TX_NEGRITA : 0, 0), y + 5, 2, h - 10, UI_TINTA);
	}
}

void redacta_pinta(lienzo *l)
{
	int y, u = lz_ui_alto(), i, lh = u + ui_esc(4), k, t2 = ui_esc(14);
	Sesion *s;
	char t[600];
	int cu = G.cuenta;

	G.cuenta = R.cuenta;
	s = c64_ses();
	G.cuenta = cu;
	for (k = 0; k < rcinta.p[0].n; k++) {
		ui_boton *b = &rcinta.p[0].b[k];

		if (b->id == R_NEGRITA)
			b->activo = (R.estilo & ES_N) != 0, b->apagado = !R.html;
		else if (b->id == R_CURSIVA)
			b->activo = (R.estilo & ES_K) != 0, b->apagado = !R.html;
		else if (b->id == R_SUBRAYA)
			b->activo = (R.estilo & ES_S) != 0, b->apagado = !R.html;
		else if (b->id == R_HTML)
			b->activo = R.html;
		else if (b->id == R_CC)
			b->activo = ver_copias;
	}
	r_rapidos[1].activo = ui_t->oscuro;
	y = ui_cinta_pinta(l, 0, 0, l->an, &rcinta, rc_encima, rc_pulsado, -1, rc_encima_r, rc_pulsado_r);
	ui_cinta_dice(&rcinta, "correo-redacta");
	R.h_campo = u + ui_esc(14);
	R.x_campo = ui_esc(16) + c64_ancho("Copia oculta", 0, 0) + ui_esc(14);
	R.an_campo = l->an - R.x_campo - ui_esc(16);
	y += ui_esc(10);
	/* de (la cuenta) */
	R.y_de = y;
	if (s && s->c->visible[0])
		fmt(t, sizeof t, "%s <%s>%s", s->c->visible, s->c->correo, n_cuentas > 1 ? "   ▾" : "");
	else
		fmt(t, sizeof t, "%s%s", s ? s->c->correo : "", n_cuentas > 1 ? "   ▾" : "");
	c64_texto(l, ui_esc(16), y + lz_ui_base(), "De", UI_TINTA_GRIS, 0, 0);
	c64_texto_corta(l, R.x_campo + ui_esc(10), y + lz_ui_base(), t, R.an_campo, UI_TINTA, 0, 0);
	y += u + ui_esc(10);
	for (k = 0; k < 4; k++) {
		if ((k == F_CC || k == F_CCO) && !ver_copias && !R.campo[k][0]) {
			R.y_campo[k] = -1000;
			continue;
		}
		R.y_campo[k] = y;
		pinta_campo(l, k, k == F_PARA ? "Para" : k == F_CC ? "Copia" : k == F_CCO ? "Copia oculta" : "Asunto");
		y += R.h_campo + ui_esc(8);
	}
	/* los adjuntos */
	R.y_adj = y;
	R.adj_h = u + ui_esc(12);
	if (R.nadj) {
		int x = R.x_campo;

		c64_texto(l, ui_esc(16), y + (R.adj_h - u) / 2 + lz_ui_base(), "Adjuntos", UI_TINTA_GRIS, 0, 0);
		for (i = 0; i < R.nadj; i++) {
			int w = c64_ancho(R.adj_nombre[i], 0, 0) + t2 + ui_esc(44);

			if (w > ui_esc(320))
				w = ui_esc(320);
			R.adj_x[i] = x;
			R.adj_an[i] = w;
			lz_redondeado(l, x, y, w, R.adj_h, R.adj_h / 2, ui_t->boton);
			lz_marco_redondeado(l, x, y, w, R.adj_h, R.adj_h / 2, UI_RAYA_FUERTE);
			c64_icono(l, CI_CLIP, x + ui_esc(8), y + (R.adj_h - t2) / 2, t2, UI_TINTA);
			c64_texto_corta(l, x + ui_esc(8) + t2 + ui_esc(6), y + (R.adj_h - u) / 2 + lz_ui_base(), R.adj_nombre[i], w - t2 - ui_esc(44), UI_TINTA, 0, 0);
			ln(l, x + w - ui_esc(20), y + R.adj_h / 2 - 4, x + w - ui_esc(12), y + R.adj_h / 2 + 4, 2, UI_TINTA);
			ln(l, x + w - ui_esc(12), y + R.adj_h / 2 - 4, x + w - ui_esc(20), y + R.adj_h / 2 + 4, 2, UI_TINTA);
			x += w + ui_esc(8);
		}
		y += R.adj_h + ui_esc(8);
	}
	/* el texto */
	R.ex = ui_esc(16);
	R.ey = y;
	R.ean = l->an - 2 * ui_esc(16);
	R.eal = G.y_estado - y - ui_esc(8);
	lz_redondeado(l, R.ex, R.ey, R.ean, R.eal, 6, UI_BLANCO);
	if (R.foco == F_TEXTO)
		lz_marco_grueso(l, R.ex, R.ey, R.ean, R.eal, 2, UI_ACENTO);
	else
		lz_marco_redondeado(l, R.ex, R.ey, R.ean, R.eal, 6, UI_RAYA_FUERTE);
	parte_renglones((R.ean - ui_esc(24) - UI_DESP) * 4);
	{
		int lc = linea_de(R.cur), vis = (R.eal - ui_esc(16)) / lh;

		if (lc * lh < R.dy)
			R.dy = lc * lh;
		if ((lc + 1) * lh > R.dy + vis * lh)
			R.dy = (lc + 1 - vis) * lh;
		if (R.dy < 0)
			R.dy = 0;
	}
	lz_recorte(l, R.ex + 2, R.ey + 2, R.ean - 4, R.eal - 4);
	{
		int s0 = R.sel >= 0 ? (R.sel < R.cur ? R.sel : R.cur) : -1, s1 = R.sel >= 0 ? (R.sel < R.cur ? R.cur : R.sel) : -1;

		for (i = 0; i < R.nlin; i++) {
			int ly = R.ey + ui_esc(8) + i * lh - R.dy, ini = R.lin[i], fin = fin_linea(i), j, x4 = (R.ex + ui_esc(12)) * 4;
			int cita = fin - ini >= 1 && R.t[ini] == '>';

			if (ly + lh < R.ey || ly > R.ey + R.eal)
				continue;
			if (cita) {
				lz_rect(l, R.ex + ui_esc(12), ly, 3, lh, UI_RAYA_FUERTE);
				x4 += ui_esc(8) * 4;
			}
			for (j = ini; j <= fin; j++) {
				int a = j < fin ? avance(R.t[j], R.e[j]) : 0, f, cara;

				if (j < fin && j >= s0 && j < s1)
					lz_rect(l, x4 / 4, ly, (a + 3) / 4, lh, UI_PULSADO);
				if (j == R.cur && R.foco == F_TEXTO && !G.cuadro)
					lz_rect(l, x4 / 4, ly + 2, 2, lh - 4, UI_TINTA);
				if (j == fin)
					break;
				if (R.t[j] != '\t' && R.t[j] != ' ') {
					cara = cara_es(R.e[j], &f);
					lz_letra(l, cara, (hoy_letra_actual() < 9 ? 13 : hoy_letra_actual()) * 4, f, x4, ly + lz_ui_base() + 2, R.t[j],
						 cita ? UI_TINTA_GRIS : UI_TINTA);
				}
				if (R.e[j] & ES_S)
					lz_raya_h(l, x4 / 4, ly + lz_ui_base() + 4, (a + 3) / 4, UI_TINTA);
				x4 += a;
			}
		}
	}
	lz_sin_recorte(l);
	/* las sugerencias de las direcciones, debajo del campo */
	if (R.nsug && R.foco <= F_CCO && R.y_campo[R.foco] > 0) {
		int sy = R.y_campo[R.foco] + R.h_campo + 2, sh = (u + ui_esc(10)) * R.nsug + 8, sw = R.an_campo * 2 / 3;

		for (k = 4; k >= 1; k--)
			lz_rect_a(l, R.x_campo - k + 2, sy - k + 3, sw + 2 * k - 2, sh + 2 * k - 2, 0, 12);
		lz_redondeado(l, R.x_campo, sy, sw, sh, 6, ui_t->fondo2);
		lz_marco_redondeado(l, R.x_campo, sy, sw, sh, 6, UI_RAYA_FUERTE);
		for (i = 0; i < R.nsug; i++) {
			int iy = sy + 4 + i * (u + ui_esc(10));

			if (i == R.sug_sel) {
				lz_rect(l, R.x_campo + 2, iy, sw - 4, u + ui_esc(10), UI_PULSADO);
				lz_rect(l, R.x_campo + 2, iy + 2, 3, u + ui_esc(6), UI_ACENTO);
			}
			c64_texto_corta(l, R.x_campo + ui_esc(12), iy + ui_esc(5) + lz_ui_base(), R.sug[i], sw - ui_esc(24), UI_TINTA,
					i == R.sug_sel ? TX_NEGRITA : 0, 0);
		}
	}
	{
		char e[600];

		fmt(e, sizeof e, "%s|%s%s", G.estado[0] ? G.estado : "Escribiendo", R.html ? "Con formato" : "Solo texto",
		    R.copiada == R.version && R.version > 1 ? " · guardado en el equipo" : "");
		ui_estado(l, 0, G.y_estado, l->an, e);
	}
}

/* ---- las sugerencias ---- */
static void ultimo_trozo(const char *c, char *d, int cabe, int *ini)
{
	const char *p = strrchr(c, ',');

	p = p ? p + 1 : c;
	while (*p == ' ')
		p++;
	*ini = (int)(p - c);
	copia(d, p, (u32)cabe);
}

static void busca_sug(void)
{
	char t[400];
	int ini;

	R.nsug = 0;
	R.sug_sel = -1;
	if (R.foco > F_CCO)
		return;
	ultimo_trozo(R.campo[R.foco], t, sizeof t, &ini);
	if (largo(t) < 2 || strchr(t, '>'))
		return;
	R.nsug = c64_completa(t, R.sug, 6);
	R.sug_sel = R.nsug ? 0 : -1;
}

static void elige_sug(int i)
{
	char *c = R.campo[R.foco];
	char t[400];
	int ini;

	if (i < 0 || i >= R.nsug)
		return;
	ultimo_trozo(c, t, sizeof t, &ini);
	c[ini] = 0;
	anade(c, R.sug[i], CAMPO);
	anade(c, ", ", CAMPO);
	R.ccur[R.foco] = (int)utf8_cuenta(c, largo(c));
	R.nsug = 0;
	cambiado();
}

/* ---- el teclado ---- */
static void tecla_campo(const so_suceso *s)
{
	char *c = R.campo[R.foco];
	u32 t = s->tecla, n = largo(c), i = 0, x;
	int j = 0;

	while (i < n && j < R.ccur[R.foco]) {
		i += (u32)utf8_lee((const u8 *)c + i, n - i, &x);
		j++;
	}
	if (R.nsug && (t == SO_T_ABAJO || t == SO_T_ARRIBA)) {
		R.sug_sel = (R.sug_sel + (t == SO_T_ABAJO ? 1 : R.nsug - 1)) % R.nsug;
		return;
	}
	if (R.nsug && R.sug_sel >= 0 && (t == SO_INTRO || t == SO_TAB)) {
		elige_sug(R.sug_sel);
		return;
	}
	if (t == SO_INTRO || t == SO_T_ABAJO) {
		do
			R.foco++;
		while (R.foco < F_TEXTO && R.y_campo[R.foco] < 0);
		R.nsug = 0;
		return;
	}
	if (t == SO_T_ARRIBA) {
		while (R.foco > 0) {
			R.foco--;
			if (R.y_campo[R.foco] >= 0)
				break;
		}
		R.nsug = 0;
		return;
	}
	if (t == SO_RETROCESO) {
		if (i > 0) {
			u32 k = i - 1;

			while (k > 0 && ((u8)c[k] & 0xC0) == 0x80)
				k--;
			memmove(c + k, c + i, n - i + 1);
			R.ccur[R.foco]--;
			cambiado();
			busca_sug();
		}
		return;
	}
	if (t == SO_T_SUPR) {
		if (i < n) {
			u32 k = i + (u32)utf8_lee((const u8 *)c + i, n - i, &x);

			memmove(c + i, c + k, n - k + 1);
			cambiado();
		}
		return;
	}
	if (t == SO_T_IZQUIERDA) {
		if (R.ccur[R.foco] > 0)
			R.ccur[R.foco]--;
		return;
	}
	if (t == SO_T_DERECHA) {
		if (i < n)
			R.ccur[R.foco]++;
		return;
	}
	if (t == SO_T_INICIO) {
		R.ccur[R.foco] = 0;
		return;
	}
	if (t == SO_T_FIN) {
		R.ccur[R.foco] = (int)utf8_cuenta(c, n);
		return;
	}
	if ((s->mods & SO_CON_CONTROL) && t == 22) {	/* Ctrl+V */
		u32 pn;
		char *p = so_del_portapapeles(&pn), *q;

		if (p) {
			for (q = p; *q; q++)
				if (*q == '\n' || *q == '\r' || *q == '\t')
					*q = ' ';
			if (n + pn + 1 < CAMPO) {
				memmove(c + i + pn, c + i, n - i + 1);
				memcpy(c + i, p, pn);
				R.ccur[R.foco] += (int)utf8_cuenta(p, pn);
				cambiado();
			}
			so_suelta(p);
		}
		return;
	}
	if (t >= 32 && t < SO_T_BASE && !(s->mods & SO_CON_CONTROL)) {
		char u[8];
		int k = utf8_pon(t, u);

		if (n + (u32)k + 1 < CAMPO) {
			memmove(c + i + k, c + i, n - i + 1);
			memcpy(c + i, u, (size_t)k);
			R.ccur[R.foco]++;
			cambiado();
			busca_sug();
		}
	}
}

static void conmuta_estilo(u8 b)
{
	if (!R.html)
		return;
	if (R.sel >= 0 && R.sel != R.cur) {
		int a = R.sel < R.cur ? R.sel : R.cur, z = R.sel < R.cur ? R.cur : R.sel, i, todos = 1;

		for (i = a; i < z; i++)
			if (!(R.e[i] & b))
				todos = 0;
		for (i = a; i < z; i++)
			R.e[i] = todos ? (u8)(R.e[i] & ~b) : (u8)(R.e[i] | b);
		cambiado();
	} else
		R.estilo ^= b;
	G.sucio = 1;
}

/* pone (o quita) «pre» delante de los renglones de lo elegido o del renglón del cursor */
static void prefijo(const char *pre)
{
	u32 p[4];
	int np = 0, i, a, z, l;
	u32 n = largo(pre), k = 0, c;

	while (k < n && np < 4) {
		k += (u32)utf8_lee((const u8 *)pre + k, n - k, &c);
		p[np++] = c;
	}
	a = R.sel >= 0 ? (R.sel < R.cur ? R.sel : R.cur) : R.cur;
	z = R.sel >= 0 ? (R.sel < R.cur ? R.cur : R.sel) : R.cur;
	while (a > 0 && R.t[a - 1] != '\n')
		a--;
	for (l = a; l <= z && l <= R.n;) {
		int tiene = l + np <= R.n;

		for (i = 0; tiene && i < np; i++)
			if (R.t[l + i] != p[i])
				tiene = 0;
		R.cur = l;
		if (tiene) {
			borra_trozo(l, l + np);
			z -= np;
		} else {
			inserta(p, NULL, np);
			z += np;
		}
		while (l < R.n && R.t[l] != '\n')
			l++;
		l++;
	}
	R.sel = -1;
	R.cur = z < R.n ? z : R.n;
}

static void mueve_cur(int nuevo, int con_mayus)
{
	if (con_mayus) {
		if (R.sel < 0)
			R.sel = R.cur;
	} else
		R.sel = -1;
	R.cur = nuevo < 0 ? 0 : nuevo > R.n ? R.n : nuevo;
	if (R.cur > 0)
		R.estilo = R.e[R.cur - 1];
}

static void tecla_texto(const so_suceso *s)
{
	u32 t = s->tecla;
	int ctrl = (s->mods & SO_CON_CONTROL) != 0, may = (s->mods & SO_CON_MAYUS) != 0, l;

	switch (t) {
	case SO_T_IZQUIERDA: mueve_cur(R.cur - 1, may); return;
	case SO_T_DERECHA: mueve_cur(R.cur + 1, may); return;
	case SO_T_ARRIBA:
	case SO_T_ABAJO:
		l = linea_de(R.cur) + (t == SO_T_ARRIBA ? -1 : 1);
		if (l < 0) {
			if (t == SO_T_ARRIBA)
				R.foco = F_ASUNTO;
			return;
		}
		if (l >= R.nlin)
			return;
		{
			int col = R.cur - R.lin[linea_de(R.cur)], f = fin_linea(l);

			mueve_cur(R.lin[l] + col < f ? R.lin[l] + col : f, may);
		}
		return;
	case SO_T_INICIO: mueve_cur(ctrl ? 0 : R.lin[linea_de(R.cur)], may); return;
	case SO_T_FIN: mueve_cur(ctrl ? R.n : fin_linea(linea_de(R.cur)), may); return;
	case SO_T_RE_PAG: case SO_T_AV_PAG: {
		int vis = R.eal / (lz_ui_alto() + ui_esc(4)) - 1;

		l = linea_de(R.cur) + (t == SO_T_RE_PAG ? -vis : vis);
		l = l < 0 ? 0 : l >= R.nlin ? R.nlin - 1 : l;
		mueve_cur(R.lin[l], may);
		return;
	}
	case SO_RETROCESO:
		if (!borra_sel() && R.cur > 0)
			borra_trozo(R.cur - 1, R.cur);
		return;
	case SO_T_SUPR:
		if (!borra_sel() && R.cur < R.n)
			borra_trozo(R.cur, R.cur + 1);
		return;
	case SO_INTRO:
		if (ctrl) {
			envia();
			return;
		}
		borra_sel();
		{
			/* en una lista, el renglón siguiente con su viñeta (dos Intro: se acaba) */
			int a = R.lin[linea_de(R.cur)];
			u32 nl = '\n';

			while (a > 0 && R.t[a - 1] != '\n')
				a--;
			if (R.cur - a >= 2 && R.t[a] == 0x2022 && R.t[a + 1] == ' ') {
				if (R.cur - a == 2) {
					borra_trozo(a, a + 2);
					return;
				}
				inserta(&nl, NULL, 1);
				prefijo("• ");
				return;
			}
			inserta(&nl, NULL, 1);
		}
		return;
	case SO_TAB: {
		u32 c = '\t';

		borra_sel();
		inserta(&c, NULL, 1);
		return;
	}
	}
	if (ctrl) {
		switch (t) {
		case 1: R.sel = 0; R.cur = R.n; return;		/* Ctrl+A */
		case 3: case 24: {				/* Ctrl+C, Ctrl+X */
			if (R.sel >= 0 && R.sel != R.cur) {
				int a = R.sel < R.cur ? R.sel : R.cur, z = R.sel < R.cur ? R.cur : R.sel;
				char *p = texto_plano(a, z);

				if (p) {
					so_al_portapapeles(p, largo(p));
					so_suelta(p);
				}
				if (t == 24)
					borra_sel();
			}
			return;
		}
		case 22: {	/* Ctrl+V */
			u32 n;
			char *p = so_del_portapapeles(&n);

			if (p) {
				borra_sel();
				inserta_utf8(p);
				so_suelta(p);
			}
			return;
		}
		case 14: conmuta_estilo(ES_N); return;	/* Ctrl+N */
		case 11: conmuta_estilo(ES_K); return;	/* Ctrl+K */
		case 19: conmuta_estilo(ES_S); return;	/* Ctrl+S */
		case 5: envia(); return;		/* Ctrl+E */
		case 7: guarda_borrador(); return;	/* Ctrl+G */
		case 10: adjunta(); return;		/* Ctrl+J */
		}
		return;
	}
	if (t >= 32 && t < SO_T_BASE) {
		borra_sel();
		inserta(&t, NULL, 1);
	}
}

static void orden_r(int id)
{
	switch (id) {
	case R_ENVIAR: envia(); break;
	case R_ADJUNTAR: adjunta(); break;
	case R_BORRADOR: guarda_borrador(); break;
	case R_NEGRITA: conmuta_estilo(ES_N); break;
	case R_CURSIVA: conmuta_estilo(ES_K); break;
	case R_SUBRAYA: conmuta_estilo(ES_S); break;
	case R_LISTA: R.foco = F_TEXTO; prefijo("• "); break;
	case R_CITA: R.foco = F_TEXTO; prefijo("> "); break;
	case R_HTML: R.html = !R.html; cambiado(); break;
	case R_CC: ver_copias = !ver_copias; break;
	case R_CERRAR: redacta_cierra_pregunta(); break;
	case R_TEMA: hoy_pon_tema(ui_t->oscuro ? TEMA_HOY_CLARO : TEMA_HOY_OSCURO); break;
	}
	G.sucio = 1;
}

void redacta_suceso(const so_suceso *s)
{
	G.sucio = 1;
	if (s->clase == SO_TECLA) {
		if (s->tecla == SO_ESC) {
			if (R.nsug) {
				R.nsug = 0;
				return;
			}
			redacta_cierra_pregunta();
			return;
		}
		if ((s->mods & SO_CON_CONTROL) && (s->tecla == 5 || (s->tecla == SO_INTRO))) {
			envia();
			return;
		}
		if ((s->mods & SO_CON_CONTROL) && s->tecla == 10) {
			adjunta();
			return;
		}
		if ((s->mods & SO_CON_CONTROL) && s->tecla == 7) {
			guarda_borrador();
			return;
		}
		if (s->tecla == SO_TAB && R.foco < F_TEXTO && !R.nsug) {
			do
				R.foco++;
			while (R.foco < F_TEXTO && R.y_campo[R.foco] < 0);
			return;
		}
		if (s->tecla == SO_T_MAYUS_TAB || (s->tecla == SO_TAB && (s->mods & SO_CON_MAYUS))) {
			while (R.foco > 0) {
				R.foco--;
				if (R.y_campo[R.foco] >= 0)
					break;
			}
			return;
		}
		if (R.foco < F_TEXTO)
			tecla_campo(s);
		else
			tecla_texto(s);
		return;
	}
	if (s->clase == SO_MENU) {
		if (s->opcion >= 0 && s->etiqueta == 0x6310 && s->opcion < n_cuentas) {
			R.cuenta = s->opcion;
			cambiado();
		}
		return;
	}
	if (s->clase == SO_RUEDA) {
		R.dy -= s->pasos * (lz_ui_alto() + ui_esc(4)) * 3;
		if (R.dy < 0)
			R.dy = 0;
		return;
	}
	if (s->y < ui_cinta_alto(&rcinta) || rc_pulsado >= 0 || rc_pulsado_r >= 0) {
		int cual, flecha, que = ui_cinta_en(&rcinta, s->x, s->y, &cual, &flecha);

		if (s->clase == SO_MUEVE) {
			rc_encima = que == CINTA_BOTON ? cual : -1;
			rc_encima_r = que == CINTA_RAPIDO ? cual : -1;
		} else if (s->clase == SO_BAJA) {
			if (que == CINTA_BOTON && !rcinta.p[0].b[cual].apagado)
				rc_pulsado = cual;
			else if (que == CINTA_RAPIDO)
				rc_pulsado_r = cual;
		} else if (s->clase == SO_SUBE) {
			int p = rc_pulsado, pr = rc_pulsado_r;

			rc_pulsado = rc_pulsado_r = -1;
			if (p >= 0 && que == CINTA_BOTON && p == cual)
				orden_r(rcinta.p[0].b[p].id);
			else if (pr >= 0 && que == CINTA_RAPIDO && pr == cual)
				orden_r(rcinta.rapidos[pr].id);
		}
		return;
	}
	rc_encima = rc_encima_r = -1;
	if (s->clase == SO_MUEVE) {
		if (R.arrastra && (s->botones & SO_BOTON_IZQ)) {
			int p = pos_en(s->x, s->y);

			if (R.sel < 0)
				R.sel = R.cur;
			R.cur = p;
		}
		return;
	}
	if (s->clase == SO_SUBE) {
		R.arrastra = 0;
		if (R.sel == R.cur)
			R.sel = -1;
		return;
	}
	if (s->clase != SO_BAJA)
		return;
	/* las sugerencias */
	if (R.nsug && R.foco <= F_CCO && R.y_campo[R.foco] > 0) {
		int u = lz_ui_alto(), sy = R.y_campo[R.foco] + R.h_campo + 2 + 4;

		if (s->x >= R.x_campo && s->x < R.x_campo + R.an_campo * 2 / 3 && s->y >= sy && s->y < sy + R.nsug * (u + ui_esc(10))) {
			elige_sug((s->y - sy) / (u + ui_esc(10)));
			return;
		}
		R.nsug = 0;
	}
	if (s->y >= R.y_de && s->y < R.y_de + lz_ui_alto() + ui_esc(6) && n_cuentas > 1) {
		char t[1100] = "";
		int i;

		for (i = 0; i < n_cuentas; i++) {
			if (i)
				anade(t, "|", sizeof t);
			anade(t, cuentas[i].correo, sizeof t);
		}
		so_menu(G.v, R.x_campo, R.y_de + lz_ui_alto() + 6, t, 0, 0x6310);
		return;
	}
	for (int k = 0; k < 4; k++)
		if (R.y_campo[k] >= 0 && s->y >= R.y_campo[k] && s->y < R.y_campo[k] + R.h_campo && s->x >= R.x_campo) {
			/* el cursor donde se pulsa */
			char *c = R.campo[k];
			u32 n = largo(c), i = 0, x;
			int j = 0, px = R.x_campo + ui_esc(10);

			R.foco = k;
			while (i < n) {
				u32 i2 = i + (u32)utf8_lee((const u8 *)c + i, n - i, &x);
				char b[CAMPO];

				copia(b, c, i2 + 1 < sizeof b ? i2 + 1 : sizeof b);
				if (px + c64_ancho(b, k == F_ASUNTO ? TX_NEGRITA : 0, 0) > s->x + 3)
					break;
				i = i2;
				j++;
			}
			R.ccur[k] = j;
			R.nsug = 0;
			return;
		}
	for (int k = 0; k < R.nadj; k++)
		if (s->y >= R.y_adj && s->y < R.y_adj + R.adj_h && s->x >= R.adj_x[k] && s->x < R.adj_x[k] + R.adj_an[k]) {
			if (s->x >= R.adj_x[k] + R.adj_an[k] - ui_esc(26)) {
				if (R.adj_datos[k])
					cso_suelta(R.adj_datos[k]);
				memmove(&R.adj_nombre[k], &R.adj_nombre[k + 1], (size_t)(R.nadj - k - 1) * sizeof R.adj_nombre[0]);
				memmove(&R.adj_ruta[k], &R.adj_ruta[k + 1], (size_t)(R.nadj - k - 1) * sizeof R.adj_ruta[0]);
				memmove(&R.adj_datos[k], &R.adj_datos[k + 1], (size_t)(R.nadj - k - 1) * sizeof R.adj_datos[0]);
				memmove(&R.adj_n[k], &R.adj_n[k + 1], (size_t)(R.nadj - k - 1) * sizeof R.adj_n[0]);
				R.nadj--;
				cambiado();
			}
			return;
		}
	if (s->y >= R.ey && s->y < R.ey + R.eal) {
		R.foco = F_TEXTO;
		R.nsug = 0;
		if (s->mods & SO_CON_MAYUS) {
			if (R.sel < 0)
				R.sel = R.cur;
		} else
			R.sel = -1;
		R.cur = pos_en(s->x, s->y);
		if (s->veces == 2) {
			/* la palabra */
			int a = R.cur, z = R.cur;

			while (a > 0 && es_letra(R.t[a - 1]))
				a--;
			while (z < R.n && es_letra(R.t[z]))
				z++;
			R.sel = a;
			R.cur = z;
		}
		if (R.cur > 0)
			R.estilo = R.e[R.cur - 1];
		R.arrastra = 1;
	}
}
