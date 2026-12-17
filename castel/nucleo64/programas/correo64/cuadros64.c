/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/cuadros64.c - Correo 64: los cuadros, con
 * los de la oficina (ui.h: la tarjeta de hoy con su título y la raya del
 * acento): las preguntas, la contraseña (los puntos los pone este archivo:
 * el campo de ui.c aún no sabe ocultar lo escrito), el asistente de una
 * cuenta (los servidores se buscan solos: autocfg.c), los ajustes, confiar
 * en un certificado, elegir una carpeta y elegir un archivo. Todos con su
 * bucle (modales); lo de debajo se pinta igual. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "c64ui.h"
#include "tls64.h"
#include "../comun64/acerca64.h"	/* [h64-acerca-de] */

static ui_control C[40];
static int nC;
static ui_cuadro Q;
static int U, H;

void cuadro_abre(ui_cuadro *q, void (*f)(int id))
{
	int i;

	q->cerrado = -9999;
	q->pulsado = -1;
	q->menu_de = -1;
	q->arrastra = -1;
	q->foco = 0;
	for (i = 0; i < q->n; i++)
		if (!q->c[i].apagado && q->c[i].tipo != UC_ROTULO && q->c[i].tipo != UC_TEXTO && q->c[i].tipo != UC_MUESTRA) {
			q->foco = i;
			break;
		}
	for (i = 0; i < q->n; i++)
		if (q->c[i].tipo == UC_CAMPO)
			q->c[i].cursor = q->c[i].ancla = (int)utf8_cuenta(q->c[i].valor, largo(q->c[i].valor));
	G.cuadro = q;
	G.al_cerrar = f;
	G.sucio = 1;
	dice("correo: cuadro «%s»", q->titulo);
}

static void nuevo(const char *titulo, int an, int al)
{
	U = lz_ui_alto();
	H = ui_alto_control();
	memset(&Q, 0, sizeof Q);
	memset(C, 0, sizeof C);
	nC = 0;
	Q.titulo = titulo;
	Q.an = an;
	Q.al = al;
	Q.c = C;
}

static ui_control *ctl(int tipo, int id, int x, int y, int an, const char *rot)
{
	ui_control *c;

	if (nC >= 40)
		nC = 39;
	c = &C[nC++];
	memset(c, 0, sizeof *c);
	c->tipo = tipo;
	c->id = id;
	c->x = x;
	c->y = y;
	c->an = an;
	c->rotulo = rot;
	Q.n = nC;
	return c;
}

static ui_control *boton(int id, int x, int y, int an, const char *rot, int principal, int cancela)
{
	ui_control *c = ctl(UC_BOTON, id, x, y, an, rot);

	c->principal = principal;
	c->cancela = cancela;
	return c;
}

/* ---- el campo oculto (las contraseñas): lo de verdad aquí, «•» en el control ---- */
static ui_control *oculto_c;
static char *oculto_t;
static int oculto_cabe;

static void oculto_pon(void)
{
	u32 n = utf8_cuenta(oculto_t, largo(oculto_t)), i;

	oculto_c->valor[0] = 0;
	for (i = 0; i < n && i * 3 + 4 < sizeof oculto_c->valor; i++)
		anade(oculto_c->valor, "•", sizeof oculto_c->valor);
	oculto_c->cursor = oculto_c->ancla = (int)n;
}

/* 1 si el suceso era para el campo oculto (ya hecho) */
static int oculto_suceso(ui_cuadro *q, const so_suceso *s)
{
	u32 n;

	if (!oculto_c || s->clase != SO_TECLA || q->foco < 0 || &q->c[q->foco] != oculto_c)
		return 0;
	n = largo(oculto_t);
	if (s->tecla == SO_RETROCESO) {
		if (n) {
			n--;
			while (n > 0 && ((u8)oculto_t[n] & 0xC0) == 0x80)
				n--;
			oculto_t[n] = 0;
		}
	} else if ((s->mods & SO_CON_CONTROL) && s->tecla == 22) {
		u32 pn;
		char *p = so_del_portapapeles(&pn);

		if (p) {
			p[strcspn(p, "\r\n")] = 0;
			anade(oculto_t, p, (u32)oculto_cabe);
			so_suelta(p);
		}
	} else if (s->tecla >= 32 && s->tecla < SO_T_BASE && !(s->mods & SO_CON_CONTROL)) {
		char u[8];
		int k = utf8_pon(s->tecla, u);

		if (n + (u32)k + 1 < (u32)oculto_cabe) {
			memcpy(oculto_t + n, u, (size_t)k);
			oculto_t[n + (u32)k] = 0;
		}
	} else if (s->tecla == SO_T_SUPR || s->tecla == SO_T_IZQUIERDA || s->tecla == SO_T_DERECHA || s->tecla == SO_T_INICIO ||
		   s->tecla == SO_T_FIN)
		return 1;
	else
		return 0;
	oculto_pon();
	G.sucio = 1;
	return 1;
}

int cuadro_bucle(ui_cuadro *q)
{
	so_suceso s;
	ui_cuadro *antes = G.cuadro;
	void (*f)(int) = G.al_cerrar;
	int id;

	cuadro_abre(q, NULL);
	while (q->cerrado == -9999) {
		c64_pinta();
		if (!so_lee_suceso(G.v, &s, 1))
			continue;
		if (s.clase == SO_CERRAR) {
			q->cerrado = -1;
			break;
		}
		if (s.clase == SO_TAMANO) {
			lz_suelta(&G.l);
			if (!lz_nuevo(&G.l, s.x, s.y))
				lz_nuevo(&G.l, 320, 200);
			continue;
		}
		if (oculto_suceso(q, &s))
			continue;
		ui_cuadro_suceso(q, G.v, &s);
	}
	id = q->cerrado;
	G.cuadro = antes;
	G.al_cerrar = f;
	G.sucio = 1;
	dice("correo: cuadro «%s» cerrado con %d", q->titulo, id);
	return id;
}

/* ---- las preguntas ---- */
/* las líneas de «t», partidas para que quepan en «an» (en un búfer propio) */
static int parte(const char *t, int an, char *d, int cabe)
{
	int n = 0, k = 0;
	const char *p = t;

	d[0] = 0;
	while (*p && k + 4 < cabe) {
		const char *fin = strchr(p, '\n'), *corte;
		char l[600];
		int ln = fin ? (int)(fin - p) : (int)largo(p);

		if (ln > 590)
			ln = 590;
		memcpy(l, p, (size_t)ln);
		l[ln] = 0;
		while (c64_ancho(l, 0, 0) > an) {
			char *e = strrchr(l, ' ');

			if (!e || e == l)
				break;
			*e = 0;
		}
		corte = p + largo(l);
		k += fmt(d + k, (u32)(cabe - k), "%s%s", n ? "\n" : "", l);
		n++;
		p = corte;
		while (*p == ' ')
			p++;
		if (*p == '\n')
			p++;
	}
	return n;
}

static char texto_partido[4000];

int pregunta(const char *titulo, const char *texto, const char *b1, const char *b2, const char *b3)
{
	int an = ui_esc(480), n, bw = ui_esc(150), x, nb = b3 ? 3 : b2 ? 2 : 1, i;
	const char *bs[3] = { b1, b2, b3 };

	U = lz_ui_alto();
	H = ui_alto_control();

	for (i = 0; i < nb; i++) {
		int w = c64_ancho(bs[i], TX_NEGRITA, 0) + ui_esc(32);

		if (w > bw)
			bw = w;
	}
	if (nb * (bw + ui_esc(10)) + ui_esc(40) > an)
		an = nb * (bw + ui_esc(10)) + ui_esc(40);
	/* [h64-acerca-de] con la línea de los derechos, tan ancho que quepa entera */
	if (strstr(texto, H64_COPYRIGHT) && c64_ancho(H64_COPYRIGHT, 0, 0) + ui_esc(48) > an)
		an = c64_ancho(H64_COPYRIGHT, 0, 0) + ui_esc(48);
	n = parte(texto, an - ui_esc(40), texto_partido, sizeof texto_partido);
	nuevo(titulo, an, ui_esc(20) + n * lz_ui_alto() + ui_esc(20) + H + ui_esc(16));
	ctl(UC_TEXTO, 0, ui_esc(20), ui_esc(16), an - ui_esc(40), texto_partido);
	x = an - ui_esc(20) - nb * (bw + ui_esc(10)) + ui_esc(10);
	for (i = 0; i < nb; i++)
		boton(i, x + i * (bw + ui_esc(10)), Q.al - H - ui_esc(14), bw, bs[i], i == 0, i == nb - 1);
	oculto_c = NULL;
	return cuadro_bucle(&Q);
}

void aviso(const char *titulo, const char *texto)
{
	pregunta(titulo, texto, "Bien", NULL, NULL);
}

static int pide(const char *titulo, const char *texto, char *t, int cabe, int oculto)
{
	int an = ui_esc(460), n, r;

	U = lz_ui_alto();
	H = ui_alto_control();

	n = parte(texto, an - ui_esc(40), texto_partido, sizeof texto_partido);
	nuevo(titulo, an, ui_esc(16) + n * U + ui_esc(10) + H + ui_esc(20) + H + ui_esc(16));
	ctl(UC_TEXTO, 0, ui_esc(20), ui_esc(16), an - ui_esc(40), texto_partido);
	{
		ui_control *c = ctl(UC_CAMPO, 1, ui_esc(20), ui_esc(16) + n * U + ui_esc(10), an - ui_esc(40), NULL);

		if (oculto) {
			oculto_c = c;
			oculto_t = t;
			oculto_cabe = cabe;
			oculto_pon();
		} else {
			oculto_c = NULL;
			copia(c->valor, t, sizeof c->valor);
		}
	}
	boton(2, an - 2 * ui_esc(130) - ui_esc(30), Q.al - H - ui_esc(14), ui_esc(130), "Aceptar", 1, 0);
	boton(3, an - ui_esc(130) - ui_esc(20), Q.al - H - ui_esc(14), ui_esc(130), "Cancelar", 0, 1);
	r = cuadro_bucle(&Q);
	if (r == 2 && !oculto)
		copia(t, C[1].valor, (u32)cabe);
	oculto_c = NULL;
	return r == 2;
}

int pide_clave(const char *titulo, const char *texto, char *clave, int cabe)
{
	char t[200] = "";
	int r = pide(titulo, texto, t, sizeof t, 1);

	if (r)
		copia(clave, t, (u32)cabe);
	memset(t, 0, sizeof t);
	return r && clave[0];
}

int pide_texto(const char *titulo, const char *texto, char *t, int cabe)
{
	return pide(titulo, texto, t, cabe, 0);
}

/* ---- confiar en un certificado ---- */
int cuadro_confia(const char *servidor)
{
	char h[120], s[200], t[1200];

	if (!tls64_rechazado(h, sizeof h, s, sizeof s))
		return 0;
	fmt(t, sizeof t,
	    "El certificado de «%s» no lo firma ninguna autoridad conocida%s%s%s.\n\n"
	    "Puede ser un servidor propio (con su certificado hecho en casa) o alguien que se hace pasar por él. "
	    "Compruebe con quien lleva el servidor que la huella es esta:\n\n%s\n\n"
	    "Si se confía, no se volverá a preguntar por este certificado (ni en el Correo ni en la Agenda).",
	    servidor, s[0] ? " (dice ser de «" : "", s, s[0] ? "»)" : "", h);
	if (pregunta("Un certificado desconocido", t, "No confiar", "Confiar en él", NULL) != 1)
		return 0;
	if (tls64_confia(NULL)) {
		aviso("Un certificado desconocido", "No se ha podido guardar la confianza.");
		return 0;
	}
	cso_apunta("se confía en el certificado de %s (%s)", servidor, h);
	return 1;
}

/* ---- la cuenta ---- */
static void paso_autocfg(void *u, const char *que)
{
	(void)u;
	c64_estado("Buscando los servidores: %s… (Esc para dejarlo)", que);
	c64_espera_red(NULL);
}

static const char *modos = "Cifrado desde el principio (TLS)|STARTTLS|Sin cifrar (solo en la red de casa)";

static int modo_a_op(int m)
{
	return m == SO_TLS ? 0 : m == SO_PLANO ? 2 : 1;
}

static int op_a_modo(int o, int entrada, int pop3)
{
	if (o == 0)
		return SO_TLS;
	if (o == 2)
		return SO_PLANO;
	return entrada ? (pop3 ? SO_STARTTLS_POP3 : SO_STARTTLS_IMAP) : SO_STARTTLS_SMTP;
}

/* la firma, en un renglón: «|» es un salto */
static void firma_a_campo(const char *f, char *d, int cabe)
{
	int k = 0;

	for (; *f && k + 2 < cabe; f++)
		d[k++] = *f == '\n' ? '|' : *f;
	d[k] = 0;
}

static void campo_a_firma(const char *c, char *d, int cabe)
{
	int k = 0;

	for (; *c && k + 2 < cabe; c++)
		d[k++] = *c == '|' ? '\n' : *c;
	d[k] = 0;
}

void cuadro_cuenta(int i)
{
	static Cuenta c;
	static char clave[128];
	int an = ui_esc(620), x2 = ui_esc(200), w2 = an - x2 - ui_esc(24), y, r, paso = 1;
	int nueva = i < 0 || i >= n_cuentas;
	char firma[600];

	memset(&c, 0, sizeof c);
	memset(clave, 0, sizeof clave);
	if (!nueva) {
		c = cuentas[i];
		copia(clave, c.clave, sizeof clave);
		paso = 2;
	} else {
		c.guardar_clave = 1;
		c.avisar = 1;
	}
	for (;;) {
		if (paso == 1) {
			/* lo que sabe cualquiera: el nombre, la dirección y la contraseña */
			nuevo("Añadir una cuenta de correo", an, 0);
			y = ui_esc(14);
			ctl(UC_TEXTO, 0, ui_esc(20), y, an - ui_esc(40),
			    "Los servidores se buscan solos por la dirección. Gmail, Outlook, Yahoo e iCloud\npiden una «contraseña de aplicación» (en la web de la cuenta, en Seguridad).");
			y += 2 * U + ui_esc(14);
			ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "Su &nombre");
			copia(ctl(UC_CAMPO, 1, x2, y, w2, NULL)->valor, c.visible, 260);
			y += H + ui_esc(10);
			ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "&Dirección");
			copia(ctl(UC_CAMPO, 2, x2, y, w2, NULL)->valor, c.correo, 260);
			y += H + ui_esc(10);
			ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "&Contraseña");
			oculto_c = ctl(UC_CAMPO, 3, x2, y, w2, NULL);
			oculto_t = clave;
			oculto_cabe = sizeof clave;
			oculto_pon();
			y += H + ui_esc(10);
			ctl(UC_CASILLA, 4, x2, y, w2, "&Recordar la contraseña en este equipo")->marcado = c.guardar_clave;
			y += H + ui_esc(4);
			ctl(UC_CASILLA, 5, x2, y, w2, "&Avisar del correo nuevo (también con el Correo cerrado)")->marcado = c.avisar;
			y += H + ui_esc(20);
			boton(10, an - 3 * ui_esc(160) - ui_esc(40), y, ui_esc(160), "Buscar servidores", 1, 0);
			boton(11, an - 2 * ui_esc(160) - ui_esc(30), y, ui_esc(160), "Escribirlos yo", 0, 0);
			boton(12, an - ui_esc(160) - ui_esc(20), y, ui_esc(160), "Cancelar", 0, 1);
			Q.al = y + H + ui_esc(16);
			r = cuadro_bucle(&Q);
			copia(c.visible, ui_control_id(&Q, 1)->valor, sizeof c.visible);
			copia(c.correo, ui_control_id(&Q, 2)->valor, sizeof c.correo);
			c.guardar_clave = ui_control_id(&Q, 4)->marcado;
			c.avisar = ui_control_id(&Q, 5)->marcado;
			oculto_c = NULL;
			if (r != 10 && r != 11)
				break;
			if (!mime_dir_valida(c.correo)) {
				aviso("La dirección", "Eso no parece una dirección de correo (como ana@ejemplo.es).");
				continue;
			}
			copia(c.usuario, c.correo, sizeof c.usuario);
			copia(c.nombre, c.correo, sizeof c.nombre);
			if (r == 10) {
				static Autocfg a;

				memset(&a, 0, sizeof a);
				G.cancelado = 0;
				red_espera = c64_espera_red;
				if (autocfg_busca(c.correo, &a, paso_autocfg, NULL) > 0 && a.encontrada) {
					char vis[96], cor[128];
					int ga = c.guardar_clave, av = c.avisar;

					copia(vis, c.visible, sizeof vis);
					copia(cor, c.correo, sizeof cor);
					c = a.c;
					copia(c.visible, vis, sizeof c.visible);
					copia(c.correo, cor, sizeof c.correo);
					if (!c.usuario[0])
						copia(c.usuario, cor, sizeof c.usuario);
					copia(c.nombre, cor, sizeof c.nombre);
					c.guardar_clave = ga;
					c.avisar = av;
					c64_estado("Encontrados en %s.", a.de_donde);
					if (a.aviso[0])
						aviso("Ese proveedor", a.aviso);
				} else
					c64_estado("No se han encontrado los servidores: escríbalos.");
			} else {
				const char *d = strchr(c.correo, '@');

				fmt(c.entrada, sizeof c.entrada, "imap.%s", d ? d + 1 : "");
				fmt(c.salida, sizeof c.salida, "smtp.%s", d ? d + 1 : "");
				c.puerto_entrada = 993;
				c.modo_entrada = SO_TLS;
				c.puerto_salida = 465;
				c.modo_salida = SO_TLS;
			}
			paso = 2;
			continue;
		}
		/* paso 2: los servidores, la firma */
		nuevo(nueva ? "La cuenta: los servidores" : "Cambiar la cuenta", an, 0);
		y = ui_esc(14);
		ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "Nombre");
		copia(ctl(UC_CAMPO, 1, x2, y, w2, NULL)->valor, c.visible, 260);
		y += H + ui_esc(8);
		ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "Dirección");
		copia(ctl(UC_CAMPO, 2, x2, y, w2, NULL)->valor, c.correo, 260);
		y += H + ui_esc(8);
		ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "Usuario");
		copia(ctl(UC_CAMPO, 3, x2, y, w2, NULL)->valor, c.usuario, 260);
		y += H + ui_esc(14);
		{
			ui_control *d;

			ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "Entrada");
			d = ctl(UC_DESPLEGABLE, 4, x2, y, ui_esc(90), NULL);
			d->opciones = "IMAP|POP3";
			d->elegida = c.tipo == CT_POP3;
			copia(ctl(UC_CAMPO, 5, x2 + ui_esc(100), y, w2 - ui_esc(100) - ui_esc(90), NULL)->valor, c.entrada, 260);
			fmt(ctl(UC_CAMPO, 6, x2 + w2 - ui_esc(80), y, ui_esc(80), NULL)->valor, 260, "%u", (unsigned)c.puerto_entrada);
			y += H + ui_esc(6);
			d = ctl(UC_DESPLEGABLE, 7, x2, y, w2, NULL);
			d->opciones = modos;
			d->elegida = modo_a_op(c.modo_entrada);
			y += H + ui_esc(14);
			ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "Salida (SMTP)");
			copia(ctl(UC_CAMPO, 8, x2, y, w2 - ui_esc(90), NULL)->valor, c.salida, 260);
			fmt(ctl(UC_CAMPO, 9, x2 + w2 - ui_esc(80), y, ui_esc(80), NULL)->valor, 260, "%u", (unsigned)c.puerto_salida);
			y += H + ui_esc(6);
			d = ctl(UC_DESPLEGABLE, 10, x2, y, w2, NULL);
			d->opciones = modos;
			d->elegida = modo_a_op(c.modo_salida);
			y += H + ui_esc(14);
		}
		ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "Contraseña");
		oculto_c = ctl(UC_CAMPO, 11, x2, y, w2, NULL);
		oculto_t = clave;
		oculto_cabe = sizeof clave;
		oculto_pon();
		y += H + ui_esc(8);
		ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "Firma (| salta)");
		firma_a_campo(c.firma, firma, sizeof firma);
		copia(ctl(UC_CAMPO, 12, x2, y, w2, NULL)->valor, firma, 260);
		y += H + ui_esc(8);
		ctl(UC_CASILLA, 13, x2, y, w2, "Recordar la contraseña en este equipo")->marcado = c.guardar_clave;
		y += H + ui_esc(2);
		ctl(UC_CASILLA, 14, x2, y, w2, "Avisar del correo nuevo")->marcado = c.avisar;
		y += H + ui_esc(18);
		if (nueva)
			boton(21, ui_esc(20), y, ui_esc(120), "Atrás", 0, 0);
		boton(20, an - 2 * ui_esc(170) - ui_esc(30), y, ui_esc(170), nueva ? "Probar y guardar" : "Guardar", 1, 0);
		boton(22, an - ui_esc(170) - ui_esc(20), y, ui_esc(170), "Cancelar", 0, 1);
		Q.al = y + H + ui_esc(16);
		r = cuadro_bucle(&Q);
		oculto_c = NULL;
		{
			int k;

			for (k = 0; k < nC; k++) {
				ui_control *x = &C[k];

				switch (x->id) {
				case 1: copia(c.visible, x->valor, sizeof c.visible); break;
				case 2: copia(c.correo, x->valor, sizeof c.correo); break;
				case 3: copia(c.usuario, x->valor, sizeof c.usuario); break;
				case 4: c.tipo = x->elegida ? CT_POP3 : CT_IMAP; break;
				case 5: copia(c.entrada, x->valor, sizeof c.entrada); break;
				case 6: c.puerto_entrada = (u32)atoi(x->valor); break;
				case 7: c.modo_entrada = x->elegida; break;
				case 8: copia(c.salida, x->valor, sizeof c.salida); break;
				case 9: c.puerto_salida = (u32)atoi(x->valor); break;
				case 10: c.modo_salida = x->elegida; break;
				case 12: campo_a_firma(x->valor, c.firma, sizeof c.firma); break;
				case 13: c.guardar_clave = x->marcado; break;
				case 14: c.avisar = x->marcado; break;
				}
			}
			c.modo_entrada = op_a_modo(c.modo_entrada, 1, c.tipo == CT_POP3);
			c.modo_salida = op_a_modo(c.modo_salida, 0, 0);
		}
		if (r == 21) {
			paso = 1;
			continue;
		}
		if (r != 20)
			break;
		if ((c.modo_entrada == SO_PLANO || c.modo_salida == SO_PLANO) && (!servidor_local(c.entrada) || !servidor_local(c.salida))) {
			aviso("Sin cifrar", "Sin cifrar solo se deja con un servidor de la red de casa (192.168…, 10…, .local): la contraseña "
				  "viajaría a la vista de cualquiera.");
			continue;
		}
		c.sin_cifrar = c.modo_entrada == SO_PLANO || c.modo_salida == SO_PLANO;
		copia(c.clave, clave, sizeof c.clave);
		if (nueva) {
			int k = cuenta_nueva(&c);

			if (k < 0) {
				aviso("La cuenta", "No se ha podido añadir (¿ya hay 8 cuentas?).");
				break;
			}
			G.cuenta = k;
		} else {
			cuentas[i] = c;
			if (G.ses[i])
				copia(G.ses[i]->clave, clave, sizeof G.ses[i]->clave);
		}
		cuentas_guarda();
		dice("correo: cuenta %s guardada (%s:%u, %s:%u)", c.correo, c.entrada, (unsigned)c.puerto_entrada, c.salida, (unsigned)c.puerto_salida);
		c64_rehaz_arbol();
		if (nueva) {
			Sesion *s = c64_ses();

			if (s) {
				copia(s->clave, clave, sizeof s->clave);
				if (c64_conecta(s) == 0) {
					int k;

					motor_carpetas(s);
					c64_rehaz_arbol();
					for (k = 0; k < s->n_car; k++)
						if (s->car[k].marcas & CM_ENTRADA)
							break;
					motor_elige(s, k < s->n_car ? k : 0, 1);
					c64_rehaz_lista();
					c64_estado("La cuenta va: %s", s->estado);
				}
			}
		}
		break;
	}
	memset(clave, 0, sizeof clave);
	G.sucio = 1;
}

/* ---- los ajustes ---- */
void cuadro_ajustes(void)
{
	int an = ui_esc(560), y = ui_esc(16), r;
	char t[32];

	nuevo("Los ajustes del Correo", an, 0);
	ctl(UC_CASILLA, 1, ui_esc(20), y, an - ui_esc(40), "Enseñar los mensajes &con formato (HTML, sin JavaScript)")->marcado = ajustes.html;
	y += H + ui_esc(4);
	ctl(UC_CASILLA, 2, ui_esc(20), y, an - ui_esc(40), "La lista por &conversaciones")->marcado = ajustes.hilos;
	y += H + ui_esc(4);
	ctl(UC_CASILLA, 3, ui_esc(20), y, an - ui_esc(40), "&Avisar del correo nuevo con el Correo cerrado")->marcado = ajustes.avisar;
	y += H + ui_esc(12);
	ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "Mirar si hay correo cada (minutos)");
	fmt(t, sizeof t, "%u", (unsigned)ajustes.cada_min);
	copia(ctl(UC_CAMPO, 4, an - ui_esc(120), y, ui_esc(100), NULL)->valor, t, 260);
	y += H + ui_esc(8);
	ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "No bajar solos los de más de (MB)");
	fmt(t, sizeof t, "%u", (unsigned)(ajustes.max_mensaje_kb / 1024));
	copia(ctl(UC_CAMPO, 5, an - ui_esc(120), y, ui_esc(100), NULL)->valor, t, 260);
	y += H + ui_esc(18);
	boton(10, an - 2 * ui_esc(130) - ui_esc(30), y, ui_esc(130), "Guardar", 1, 0);
	boton(11, an - ui_esc(130) - ui_esc(20), y, ui_esc(130), "Cancelar", 0, 1);
	Q.al = y + H + ui_esc(16);
	oculto_c = NULL;
	r = cuadro_bucle(&Q);
	if (r != 10)
		return;
	ajustes.html = C[0].marcado;
	ajustes.hilos = C[1].marcado;
	ajustes.avisar = C[2].marcado;
	ajustes.cada_min = (u32)atoi(C[4].valor) ? (u32)atoi(C[4].valor) : 10;
	ajustes.max_mensaje_kb = (u32)atoi(C[6].valor) ? (u32)atoi(C[6].valor) * 1024 : ajustes.max_mensaje_kb;
	ajustes_guarda();
	G.hilos = ajustes.hilos;
	c64_rehaz_lista();
}

/* ---- elegir un archivo ---- */
static char ea_carpeta[600], ea_lista[16000];
static char ea_nombres[400][200];
static int ea_es_carpeta[400], ea_n;

static int ea_ordena(const void *a, const void *b)
{
	int x = *(const int *)a, y = *(const int *)b;

	if (ea_es_carpeta[x] != ea_es_carpeta[y])
		return ea_es_carpeta[y] - ea_es_carpeta[x];
	return strcasecmp(ea_nombres[x], ea_nombres[y]);
}

static void ea_lee(void)
{
	DIR *d = opendir(ea_carpeta);
	struct dirent *e;
	int orden[400], i;
	static char nom[400][200];
	static int esc[400];

	ea_n = 0;
	if (strcmp(ea_carpeta, "/")) {
		copia(ea_nombres[ea_n], "..", 200);
		ea_es_carpeta[ea_n++] = 1;
	}
	while (d && (e = readdir(d)) && ea_n < 400) {
		char r[900];
		struct stat st;

		if (e->d_name[0] == '.')
			continue;
		fmt(r, sizeof r, "%s/%s", ea_carpeta, e->d_name);
		if (stat(r, &st))
			continue;
		copia(ea_nombres[ea_n], e->d_name, 200);
		ea_es_carpeta[ea_n++] = S_ISDIR(st.st_mode);
	}
	if (d)
		closedir(d);
	for (i = 0; i < ea_n; i++)
		orden[i] = i;
	qsort(orden + (strcmp(ea_carpeta, "/") ? 1 : 0), (size_t)(ea_n - (strcmp(ea_carpeta, "/") ? 1 : 0)), sizeof orden[0], ea_ordena);
	for (i = 0; i < ea_n; i++) {
		copia(nom[i], ea_nombres[orden[i]], 200);
		esc[i] = ea_es_carpeta[orden[i]];
	}
	ea_lista[0] = 0;
	for (i = 0; i < ea_n; i++) {
		copia(ea_nombres[i], nom[i], 200);
		ea_es_carpeta[i] = esc[i];
		if (i)
			anade(ea_lista, "|", sizeof ea_lista);
		anade(ea_lista, ea_nombres[i], sizeof ea_lista);
		if (ea_es_carpeta[i] && strcmp(ea_nombres[i], ".."))
			anade(ea_lista, "/", sizeof ea_lista);
	}
}

int elige_archivo(const char *titulo, char *ruta, int cabe, int guardar)
{
	int an = ui_esc(620), y, r, lista_al = ui_esc(300);
	const char *h = getenv("HOME");

	(void)guardar;
	if (!ea_carpeta[0]) {
		if (h && h[0]) {
			fmt(ea_carpeta, sizeof ea_carpeta, "%s/Documentos", h);
			if (!cso_existe(ea_carpeta, NULL))
				copia(ea_carpeta, h, sizeof ea_carpeta);
		} else
			copia(ea_carpeta, "/", sizeof ea_carpeta);
	}
	for (;;) {
		ui_control *c;

		ea_lee();
		nuevo(titulo, an, 0);
		y = ui_esc(14);
		ctl(UC_ROTULO, 0, ui_esc(20), y, 0, "Carpeta");
		copia(ctl(UC_CAMPO, 1, ui_esc(110), y, an - ui_esc(130), NULL)->valor, ea_carpeta, 260);
		y += H + ui_esc(10);
		c = ctl(UC_LISTA, 2, ui_esc(20), y, an - ui_esc(40), NULL);
		c->al = lista_al;
		c->opciones = ea_lista;
		c->elegida = ea_n > 1 ? 1 : 0;
		y += lista_al + ui_esc(14);
		boton(10, an - 2 * ui_esc(130) - ui_esc(30), y, ui_esc(130), "Elegir", 1, 0);
		boton(11, an - ui_esc(130) - ui_esc(20), y, ui_esc(130), "Cancelar", 0, 1);
		Q.al = y + H + ui_esc(16);
		oculto_c = NULL;
		Q.foco = 2;
		r = cuadro_bucle(&Q);
		if (r != 10)
			return 0;
		if (strcmp(C[1].valor, ea_carpeta) && cso_existe(C[1].valor, NULL)) {
			int es;

			cso_existe(C[1].valor, &es);
			if (es) {
				copia(ea_carpeta, C[1].valor, sizeof ea_carpeta);
				continue;
			}
			copia(ruta, C[1].valor, (u32)cabe);
			return 1;
		}
		{
			int k = C[2].elegida;

			if (k < 0 || k >= ea_n)
				continue;
			if (!strcmp(ea_nombres[k], "..")) {
				char *b = strrchr(ea_carpeta, '/');

				if (b && b != ea_carpeta)
					*b = 0;
				else
					copia(ea_carpeta, "/", sizeof ea_carpeta);
				continue;
			}
			if (ea_es_carpeta[k]) {
				char t[600];

				fmt(t, sizeof t, "%s%s%s", ea_carpeta, strcmp(ea_carpeta, "/") ? "/" : "", ea_nombres[k]);
				copia(ea_carpeta, t, sizeof ea_carpeta);
				continue;
			}
			fmt(ruta, (u32)cabe, "%s%s%s", ea_carpeta, strcmp(ea_carpeta, "/") ? "/" : "", ea_nombres[k]);
			return 1;
		}
	}
}

int elige_carpeta(const char *titulo)
{
	(void)titulo;
	return -1;
}
