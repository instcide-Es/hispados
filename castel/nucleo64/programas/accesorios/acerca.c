/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/acerca.c - ACERCA, el «Acerca de Hispa-64»
 * del sistema (docs/64/HISPA-64.md, sección 75): el de Hispa-Pentium
 * («Acerca de Hispa-Pentium», escritorio.cas) y el «winver» de siempre,
 * con más:
 *
 *   - arriba, la franja azul del escritorio con el emblema (el disquete de
 *     la casa con «64»), «Hispa-64» en grande, la versión (la del núcleo:
 *     uname) y la fecha de esta compilación, y de qué familia es;
 *   - el equipo: su nombre, el procesador (y cuántos hay en marcha) y la
 *     memoria (y cuánta queda libre);
 *   - los derechos, en su recuadro y en negrita: «Copyright (C) 2026 Carlos
 *     Sanz y contribuidores. GPL-2.0 o posterior.» (comun64/acerca64.h, la
 *     misma línea que llevan los «Acerca de» de todos los programas);
 *   - «Copiar los datos» (al portapapeles: para mandarlos en un correo) y
 *     «Aceptar» (Intro, Esc o Espacio lo cierran).
 *
 * Se abre desde el menú Inicio (Ayuda › Acerca de Hispa-64, o buscando
 * «acerca»), desde Ajustes › Acerca de este equipo («Acerca de
 * Hispa-64…») y con la orden «acerca» (o «winver») en la consola o el
 * Terminal. Sin el escritorio (la consola sola), o con --texto, lo mismo
 * escrito.
 *
 *   ACERCA [--texto] [--oscuro | --claro]
 *
 * Nada se distingue solo por el color: cada dato lleva su nombre delante
 * (en negrita), el botón con el foco lleva el borde grueso, el principal
 * su relleno y su letra en negrita. Con la letra que haya elegido el
 * usuario (Ajustes › Pantalla y aspecto), todo a su escala. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include "ap.h"
#include "hv.h"
#include "../comun64/acerca64.h"

const char ofi_programa[] = "ACERCA";

/* ---- los datos ---- */
static char version[72], fecha[48], equipo[72], procesador[120], memoria[96];

static void cpu_nombre(char *d, u32 cabe)
{
#if defined(__x86_64__)
	unsigned r[12], i;
	char t[49], *p = t;

	for (i = 0; i < 3; i++) {
		unsigned a = 0x80000002 + i, b, c, dd;

		__asm__ __volatile__("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(dd));
		r[i * 4] = a;
		r[i * 4 + 1] = b;
		r[i * 4 + 2] = c;
		r[i * 4 + 3] = dd;
	}
	memcpy(t, r, 48);
	t[48] = 0;
	while (*p == ' ')
		p++;
	copia(d, p[0] ? p : "(no lo dice)", cabe);
#else
	copia(d, "(no se sabe)", cabe);
#endif
}

/* «2,0 GB», «512 MB» (con coma, como aquí) */
static void tamano(unsigned long long n, char *d, u32 cabe)
{
	static const char *u[] = { "KB", "MB", "GB", "TB" };
	double v = (double)n;
	int k = -1;

	while (v >= 1024 && k < 3) {
		v /= 1024;
		k++;
	}
	if (k < 0) {
		fmt(d, cabe, "%u octetos", (u32)n);
		return;
	}
	if (v < 9.95) {
		u32 d10 = (u32)(v * 10 + 0.5);

		fmt(d, cabe, "%u,%u %s", d10 / 10, d10 % 10, u[k]);
	} else
		fmt(d, cabe, "%u %s", (u32)(v + 0.5), u[k]);
}

/* la fecha de esta compilación, en español («9 de diciembre de 2026») */
static void fecha_compilada(char *d, u32 cabe)
{
	static const char *en[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
	static const char *es[] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre",
				    "noviembre", "diciembre" };
	const char *f = __DATE__;	/* «Dec  9 2026» */
	int m;

	for (m = 0; m < 12; m++)
		if (!strncmp(f, en[m], 3))
			break;
	if (m >= 12) {
		copia(d, f, cabe);
		return;
	}
	fmt(d, cabe, "%d de %s de %s", atoi(f + 4), es[m], f + 7);
}

static void lee_datos(void)
{
	struct utsname u;
	struct sysinfo si;
	char c[100], a[40], b[40];
	long n = sysconf(_SC_NPROCESSORS_ONLN);

	h64_version(version, sizeof version);
	fecha_compilada(fecha, sizeof fecha);
	if (uname(&u) == 0 && u.nodename[0] && strcmp(u.nodename, "(none)"))
		copia(equipo, u.nodename, sizeof equipo);
	else
		copia(equipo, "(sin nombre)", sizeof equipo);
	cpu_nombre(c, sizeof c);
	if (n > 1)
		fmt(procesador, sizeof procesador, "%s (%ld procesadores en marcha)", c, n);
	else
		fmt(procesador, sizeof procesador, "%s (1 procesador en marcha)", c);
	if (!sysinfo(&si)) {
		tamano((unsigned long long)si.totalram * si.mem_unit, a, sizeof a);
		tamano((unsigned long long)si.freeram * si.mem_unit, b, sizeof b);
		fmt(memoria, sizeof memoria, "%s (libres: %s)", a, b);
	} else
		copia(memoria, "(no se sabe)", sizeof memoria);
}

/* todo, escrito (la consola, --texto y «Copiar los datos») */
static void texto_entero(char *d, u32 cabe)
{
	fmt(d, cabe,
	    "Hispa-64 %s, del %s\n"
	    "El sistema de 64 bits de la familia Hispa-DOS.\n"
	    "Equipo: %s\n"
	    "Procesador: %s\n"
	    "Memoria: %s\n"
	    "\n" H64_COPYRIGHT "\n",
	    version, fecha, equipo, procesador, memoria);
}

/* ---- la ventana ---- */
#define COPYRIGHT_EN_DOS "Copyright (C) 2026 Carlos Sanz y contribuidores.\nGPL-2.0 o posterior."
#define LIBRE "Hispa-64 es software libre: puede usarlo, estudiarlo, compartirlo y mejorarlo."
enum { B_COPIAR, B_ACEPTAR, NB };
static const char *const B_TXT[NB] = { "Copiar los datos", "Aceptar" };
static int bx[NB], by, bw[NB], bh;
static int foco = B_ACEPTAR, encima = -1, pulsado = -1;
static int copiado;

/* un párrafo partido por palabras en lo ancho «an»; da la y de la línea
 * siguiente (con l NULL, solo lo mide) */
static void renglon(lienzo *l, int x, int y, const char *t, u32 c, int negrita)
{
	if (l && negrita)
		lz_ui_negrita(l, x, y, t, c);
	else if (l)
		lz_ui(l, x, y, t, c);
}

static int parrafo(lienzo *l, int x, int y, int an, const char *t, u32 c, int negrita, int salto)
{
	char lin[400], prueba[400];
	const char *p = t;

	lin[0] = 0;
	while (*p) {
		const char *q = p;
		char pal[200];
		u32 n;
		int salta;

		while (*q == ' ')
			q++;
		p = q;
		while (*q && *q != ' ' && *q != '\n')
			q++;
		n = (u32)(q - p);
		if (n >= sizeof pal)
			n = sizeof pal - 1;
		memcpy(pal, p, n);
		pal[n] = 0;
		salta = *q == '\n';
		p = salta ? q + 1 : q;
		if (!n && !salta)
			break;
		fmt(prueba, sizeof prueba, "%s%s%s", lin, lin[0] && n ? " " : "", pal);
		if (lin[0] && n && (negrita ? lz_ui_ancho_negrita(prueba) : lz_ui_ancho(prueba)) > an) {
			renglon(l, x, y, lin, c, negrita);
			y += salto;
			copia(lin, pal, sizeof lin);
		} else
			copia(lin, prueba, sizeof lin);
		if (salta) {	/* (un «\n»: aquí acaba el renglón) */
			renglon(l, x, y, lin, c, negrita);
			y += salto;
			lin[0] = 0;
		}
	}
	if (lin[0]) {
		renglon(l, x, y, lin, c, negrita);
		y += salto;
	}
	return y;
}

/* el emblema: el disquete de la casa (el del botón Inicio), con «64» en
 * la etiqueta; «t», lo ancho y lo alto */
static void emblema(lienzo *l, int x, int y, int t)
{
	int r = t / 10, cara = ap_cara_sans(1), tam, w;

	lz_redondeado(l, x + t / 24, y + t / 24, t, t, r, 0x08182A);			/* la sombra */
	lz_redondeado(l, x, y, t, t, r, 0x1E6B3A);					/* el cuerpo (el verde del Inicio) */
	lz_marco_redondeado(l, x, y, t, t, r, 0xE8F2EA);
	/* la chapa de arriba, con su ventanita */
	lz_rect(l, x + t * 26 / 100, y + 1, t * 48 / 100, t * 30 / 100, 0xC9D2DC);
	lz_rect(l, x + t * 56 / 100, y + t * 5 / 100, t * 10 / 100, t * 20 / 100, 0x33414F);
	/* la etiqueta, con «64» */
	lz_redondeado(l, x + t * 14 / 100, y + t * 44 / 100, t * 72 / 100, t * 48 / 100, t / 24 + 1, 0xFFFFFF);
	lz_raya_h(l, x + t * 20 / 100, y + t * 52 / 100, t * 60 / 100, 0x9FB8D2);
	tam = t * 30 / 100;
	w = lz_ancho(cara, tam * 4, 0, "64");
	lz_texto(l, cara, tam * 4, 0, x + (t - w) / 2, y + t * 86 / 100, "64", 0x1B3656);
}

static void pinta(void)
{
	lienzo *l = &A.l;
	int an = l->an, al = l->al, g = ui_esc(22), hb = ui_esc(132), t = ui_esc(84), x, y, k, lab, salto = lz_ui_alto() + ui_esc(4);
	u32 tinta = UI_TINTA, gris = UI_TINTA_GRIS;
	static const char *const ETQ[3] = { "Equipo:", "Procesador:", "Memoria:" };
	const char *val[3] = { equipo, procesador, memoria };
	char v[160];

	lz_sin_recorte(l);
	lz_rect(l, 0, 0, an, al, ui_t->fondo2);
	/* la franja de arriba: la del escritorio (el mismo azul, unas olas) */
	lz_degradado(l, 0, 0, an, hb, 0x2B5E91, 0x0D2238);
	for (x = 0; x < an; x += 2) {
		int yy = hb * 70 / 100 + (int)(ui_esc(10) * sin(x / (double)ui_esc(60)));

		if (yy < hb)
			lz_rect_a(l, x, yy, 2, hb - yy, 0x5C8FC4, 40);
	}
	emblema(l, g, (hb - t) / 2, t);
	x = g + t + g;
	ap_texto_grande(l, x, ui_esc(56), "Hispa-64", ui_esc(30), 0xFFFFFF, 1);
	fmt(v, sizeof v, "Versión %s, del %s", version, fecha);
	lz_recorte(l, x, 0, an - x - ui_esc(8), hb);
	lz_ui_negrita(l, x, ui_esc(56) + ui_esc(26), v, 0xFFFFFF);
	lz_ui(l, x, ui_esc(56) + ui_esc(26) + salto, "El sistema de 64 bits de la familia Hispa-DOS", 0xDCE8F7);
	lz_sin_recorte(l);
	/* el equipo: cada dato con su nombre delante */
	y = hb + g + lz_ui_base();
	lab = 0;
	for (k = 0; k < 3; k++)
		if (lz_ui_ancho_negrita(ETQ[k]) > lab)
			lab = lz_ui_ancho_negrita(ETQ[k]);
	lab += ui_esc(12);
	for (k = 0; k < 3; k++) {
		lz_ui_negrita(l, g, y, ETQ[k], tinta);
		lz_recorte(l, g + lab, y - lz_ui_base() - 2, an - g - lab - g, salto * 2 + 4);
		y = parrafo(l, g + lab, y, an - g - lab - g, val[k], tinta, 0, salto);
		lz_sin_recorte(l);
	}
	/* los derechos: en su recuadro, en negrita (lo que más se ve después del nombre) */
	{
		int ry = y - lz_ui_base() + ui_esc(10), rh, yy;

		/* (en un renglón si cabe; si no, partido por la frase, nunca a media) */
		const char *cr = lz_ui_ancho_negrita(H64_COPYRIGHT) <= an - 4 * g ? H64_COPYRIGHT : COPYRIGHT_EN_DOS;

		/* (lo que ocupa) */
		yy = parrafo(NULL, 0, 0, an - 4 * g, cr, tinta, 1, salto);
		yy = parrafo(NULL, 0, yy + ui_esc(4), an - 4 * g, LIBRE, gris, 0, salto);
		rh = yy + ui_esc(4) + 2 * ui_esc(12);
		lz_redondeado(l, g, ry, an - 2 * g, rh, ui_esc(8), ui_t->campo);
		lz_marco_redondeado(l, g, ry, an - 2 * g, rh, ui_esc(8), UI_ACENTO);
		lz_marco_redondeado(l, g + 1, ry + 1, an - 2 * g - 2, rh - 2, ui_esc(8) - 1, UI_ACENTO);
		yy = ry + ui_esc(12) + lz_ui_base();
		yy = parrafo(l, g + g, yy, an - 4 * g, cr, tinta, 1, salto);
		parrafo(l, g + g, yy + ui_esc(4), an - 4 * g, LIBRE, gris, 0, salto);
		y = ry + rh;
	}
	/* los botones, abajo a la derecha */
	bh = ui_esc(38);
	by = al - g - bh;
	if (by < y + ui_esc(12))
		by = y + ui_esc(12);
	x = an - g;
	for (k = NB - 1; k >= 0; k--) {
		bw[k] = lz_ui_ancho_negrita(B_TXT[k]) + ui_esc(40);
		if (bw[k] < ui_esc(110))
			bw[k] = ui_esc(110);
		x -= bw[k];
		bx[k] = x;
		x -= ui_esc(10);
	}
	for (k = 0; k < NB; k++)
		ap_boton(l, bx[k], by, bw[k], bh, B_TXT[k], k == B_ACEPTAR ? AB_PRINCIPAL : AB_NORMAL, encima == k, pulsado == k, foco == k, 0);
	if (copiado)
		lz_ui(l, g, by + (bh - lz_ui_alto()) / 2 + lz_ui_base(), "Copiado al portapapeles.", gris);
	ap_muestra();
	A.sucio = 0;
}

static int boton_en(int x, int y)
{
	int k;

	for (k = 0; k < NB; k++)
		if (ap_en(x, y, bx[k], by, bw[k], bh))
			return k;
	return -1;
}

static void haz(int k)
{
	if (k == B_ACEPTAR) {
		dice("acerca: Aceptar");
		A.sale = 1;
	} else if (k == B_COPIAR) {
		char t[900];

		texto_entero(t, sizeof t);
		so_al_portapapeles(t, (u32)largo(t));
		copiado = 1;
		dice("acerca: copiados los datos al portapapeles (%u letras)", (u32)largo(t));
	}
	A.sucio = 1;
}

static void tecla(const so_suceso *s)
{
	switch (s->tecla) {
	case SO_INTRO:
	case 13:
	case ' ':
		haz(foco);
		break;
	case SO_ESC:
		dice("acerca: Esc");
		A.sale = 1;
		break;
	case SO_TAB:
	case SO_T_MAYUS_TAB:
	case SO_T_IZQUIERDA:
	case SO_T_DERECHA:
		foco = foco == B_ACEPTAR ? B_COPIAR : B_ACEPTAR;
		A.sucio = 1;
		break;
	case 3:		/* Ctrl+C */
		haz(B_COPIAR);
		break;
	}
}

static void raton(const so_suceso *s)
{
	int k = boton_en(s->x, s->y);

	if (s->clase == SO_MUEVE) {
		if (k != encima) {
			encima = k;
			A.sucio = 1;
		}
	} else if (s->clase == SO_BAJA && (s->botones & SO_BOTON_IZQ)) {
		pulsado = k;
		if (k >= 0)
			foco = k;
		A.sucio = 1;
	} else if (s->clase == SO_SUBE) {
		if (pulsado >= 0 && pulsado == k)
			haz(k);
		pulsado = -1;
		A.sucio = 1;
	}
}

/* ¿está el escritorio? (sin él, escrito: sin el aviso de so_ventana) */
static int hay_escritorio(void)
{
#ifdef OFI_HISPA64
	int fd = shm_open(HV_NOMBRE, O_RDONLY, 0);

	if (fd < 0)
		return 0;
	close(fd);
#endif
	return 1;
}

int ofi_principal(const char *args)
{
	so_suceso s;
	char t[900];
	int k;

	ap_mira_args(args);
	lee_datos();
	if ((args && strstr(args, "--texto")) || !hay_escritorio()) {
		texto_entero(t, sizeof t);
		fputs(t, stdout);
		fflush(stdout);
		return 0;
	}
	if (!ap_inicia("acerca", "Acerca de Hispa-64", 660, 430)) {
		texto_entero(t, sizeof t);
		fputs(t, stdout);
		return 0;
	}
	A.con_cinta = 0;
	dice("acerca: lista (%dx%d), tema %s", A.l.an, A.l.al, ui_t->nombre);
	dice("acerca: «Hispa-64», «Versión %s, del %s»", version, fecha);
	dice("acerca: «Equipo: %s», «Procesador: %s», «Memoria: %s»", equipo, procesador, memoria);
	dice("acerca: «%s»", H64_COPYRIGHT);
	pinta();
	for (k = 0; k < NB; k++)
		dice("acerca: botón «%s» en x=%d y=%d", B_TXT[k], bx[k] + bw[k] / 2, by + bh / 2);
	while (!A.sale) {
		if (!ap_espera(&s, 0)) {
			if (A.sucio)
				pinta();
			continue;
		}
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA:
		case SO_SUBE:
		case SO_MUEVE: raton(&s); break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_SALE:
			encima = -1;
			A.sucio = 1;
			break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR: A.sale = 1; break;
		}
	}
	dice("acerca: adiós");
	ap_fin();
	return 0;
}
