/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/grabar/grabadisco.c - GRABADISCO, «Grabar disco», la
 * ventana para grabar una imagen en un CD, DVD o Blu-ray (docs/64/HISPA-64.md,
 * sección 78), con el estilo de los accesorios (accesorios/ap.c: el tema
 * claro u oscuro, la letra a la escala). Pensada para personas mayores:
 * tres pasos a la vista, letra grande, botones grandes con su tecla, y
 * nada se distingue solo por el color (lo hecho lleva su marca y su
 * palabra).
 *   1. La imagen: «Elegir la imagen...» (E), el cuadro de abrir de siempre.
 *   2. El disco: lo que hay en la grabadora, dicho en llano; «Sacar la
 *      bandeja» / «Meter la bandeja» (S) y, si es un regrabable con algo,
 *      «Borrar el disco» (B).
 *   3. «Grabar el disco» (G): el sistema pregunta (VENTANAS: «¿Grabar el
 *      disco?», con lo que va a pasar) y, si se dice que sí, la barra de
 *      progreso, que no se quita hasta que acaba; luego «Grabado y
 *      comprobado: correcto» o por qué no.
 * Si el disco no está vacío, lo dice y no se puede pulsar «Grabar».
 * Todo lo hace el servicio GRABAD; aquí solo se le pide y se pinta.
 * «--imagen RUTA»: con esa imagen ya elegida (desde Archivos, y las pruebas). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "ap.h"
#include "archivo_hoy.h"
#include "graba64.h"
#include "mmc.h"

enum { B_ELEGIR, B_BANDEJA, B_BORRAR, B_GRABAR, B_N };

static int fd_e = -1;                       /* la conexión de preguntar cómo va */
static struct gs_estado E;
static int hay_servicio;
static char ruta[900], nombre[260];
static u64 tam;
static int es_imagen;                       /* lleva un ISO 9660 o UDF dentro */
static int bx[B_N], by[B_N], bw[B_N], bh[B_N], bvis[B_N], bact[B_N];
static int foco = B_ELEGIR, encima = -1, pulsado = -1;
static u32 mi_trabajo;                      /* el número del trabajo pedido desde aquí (0: ninguno) */
static int ver_resultado;
/* la petición (en su hilo: la pregunta del sistema puede tardar) */
static volatile int pidiendo, pet_hecha, pet_estado;
static char pet_texto[400];
static ah_dialogo dlg;

/* ------------------------------------------------------------------ el servicio */
static void refresca(int mirar)
{
	uint32_t n = 0;
	int r;
	if (fd_e < 0)
		fd_e = gr_conecta();
	if (fd_e < 0) {
		hay_servicio = 0;
		return;
	}
	r = gr_pide(fd_e, GO_ESTADO, (uint32_t)mirar, 0, NULL, 0, -1, &E, sizeof E, &n);
	if (r != GE_BIEN || n < sizeof E) {
		close(fd_e);
		fd_e = -1;
		hay_servicio = 0;
		return;
	}
	hay_servicio = 1;
}

typedef struct { uint32_t orden, flags; int img; } peticion;

static void *hilo_peticion(void *x)
{
	peticion *p = x;
	uint32_t n = 0;
	int fd = gr_conecta(), r;
	if (fd < 0)
		r = -100;
	else {
		memset(pet_texto, 0, sizeof pet_texto);
		r = gr_pide(fd, p->orden, p->flags, 0, nombre, (uint32_t)strlen(nombre) + 1, p->img, pet_texto, sizeof pet_texto - 1, &n);
		close(fd);
	}
	if (p->img >= 0)
		close(p->img);
	if (r != GE_BIEN && !n)
		fmt(pet_texto, sizeof pet_texto, "%s", gr_error_texto(r));
	pet_estado = r;
	pet_hecha = 1;
	free(p);
	return NULL;
}

static void pide(uint32_t orden, int img)
{
	pthread_t h;
	pthread_attr_t at;
	peticion *p = malloc(sizeof *p);
	if (!p)
		return;
	p->orden = orden;
	p->flags = 0;
	p->img = img;
	pidiendo = 1;
	pet_hecha = 0;
	pet_texto[0] = 0;
	ver_resultado = 0;
	A.aviso[0] = 0;
	pthread_attr_init(&at);
	pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
	if (pthread_create(&h, &at, hilo_peticion, p) != 0) {
		pidiendo = 0;
		if (img >= 0)
			close(img);
		free(p);
	}
	pthread_attr_destroy(&at);
	dice("grabadisco: pide %s", orden == GO_GRABAR ? "GRABAR" : "BORRAR");
	A.sucio = 1;
}

/* ------------------------------------------------------------------ lo de ahora */
static int trabajando(void) { return hay_servicio && E.numero && !E.acabado; }

static int disco_vale(void)
{
	return hay_servicio && E.bandeja == MB_CON_DISCO && E.la_graba && (E.sobrescribible ? !E.con_datos : E.estado == MD_VACIO);
}

static int cabe(void)
{
	return !E.libres || (tam + 2047) / 2048 <= E.libres;
}

static void texto_mb(u64 n, char *t, u32 c)
{
	if (n >= (1000ull << 20))
		fmt(t, c, "%d,%d GB", (int)(n >> 30), (int)((n % (1ull << 30)) * 10 >> 30));
	else
		fmt(t, c, "%d MB", (int)((n + (1 << 19)) >> 20));
}

/* lo que se dice del disco (y si se puede grabar en él) */
static void texto_disco(char *t, u32 c, char *t2, u32 c2)
{
	char mb[32];
	t2[0] = 0;
	if (!hay_servicio) {
		fmt(t, c, "El servicio de la grabadora no contesta.");
		return;
	}
	if (!E.hay_unidad) {
		fmt(t, c, "Este equipo no tiene grabadora de CD o DVD.");
		return;
	}
	switch (E.bandeja) {
	case MB_ABIERTA:
		fmt(t, c, "La bandeja está abierta.");
		fmt(t2, c2, "Ponga un disco vacío en la bandeja y ciérrela (o pulse «Meter la bandeja»).");
		return;
	case MB_SIN_DISCO:
		fmt(t, c, "No hay ningún disco en la grabadora.");
		fmt(t2, c2, "Saque la bandeja, ponga un disco vacío (CD-R o DVD-R, por ejemplo) y ciérrela.");
		return;
	case MB_PREPARANDOSE:
		fmt(t, c, "El disco se está poniendo en marcha...");
		return;
	case MB_CON_DISCO:
		break;
	default:
		fmt(t, c, "La grabadora no contesta.");
		return;
	}
	if (!E.la_graba) {
		fmt(t, c, "Hay un %s: esta grabadora no puede grabarlo.", E.tipo);
		fmt(t2, c2, "Cámbielo por un disco vacío que se pueda grabar.");
		return;
	}
	if (disco_vale()) {
		texto_mb((u64)E.libres * 2048, mb, sizeof mb);
		fmt(t, c, "Hay un %s vacío: caben %s.", E.tipo, mb);
		if (E.borrable)
			fmt(t2, c2, "Es regrabable: después se podrá borrar y volver a usar.");
		return;
	}
	fmt(t, c, "El %s no está vacío%s%s%s.", E.tipo, E.volumen[0] ? " (tiene «" : "", E.volumen, E.volumen[0] ? "»)" : "");
	if (E.borrable)
		fmt(t2, c2, "No se tocará. Si quiere aprovecharlo, pulse «Borrar el disco».");
	else
		fmt(t2, c2, "No se tocará. Para grabar, cámbielo por un disco vacío.");
}

/* ------------------------------------------------------------------ pintar */
static int boton(lienzo *l, int k, int x, int y, const char *t, int estilo, int activo)
{
	int an = ap_ancho_grande(t, ui_esc(14), estilo == AB_PRINCIPAL) + ui_esc(40), al = ui_esc(46);
	int principal = estilo == AB_PRINCIPAL && activo;
	bx[k] = x; by[k] = y; bw[k] = an; bh[k] = al; bvis[k] = 1; bact[k] = activo;
	/* (apagado: plano, con la letra aclarada y el borde de puntos; nunca solo el color) */
	ap_boton(l, x, y, an, al, "", principal ? AB_PRINCIPAL : activo ? AB_NORMAL : AB_SUAVE, encima == k && activo, pulsado == k && activo, 0, 0);
	if (!activo) {
		lz_punteada_h(l, x + ui_esc(6), y, an - ui_esc(12), UI_TINTA_GRIS);
		lz_punteada_h(l, x + ui_esc(6), y + al - 1, an - ui_esc(12), UI_TINTA_GRIS);
	}
	ap_texto_grande(l, x + ui_esc(20), y + al / 2 + ui_esc(7), t, ui_esc(14), principal ? ui_t->sobre_acento : (activo ? UI_TINTA : UI_TINTA_GRIS), estilo == AB_PRINCIPAL);
	if (foco == k && activo)
		lz_marco_grueso(l, x - ui_esc(4), y - ui_esc(4), an + ui_esc(8), al + ui_esc(8), ui_esc(3) > 1 ? ui_esc(3) : 2, UI_ACENTO);
	return an;
}

/* el círculo con la marca: ✓ (bien) o ✗ (mal): la forma, no solo el color */
static void marca(lienzo *l, int x, int y, int t, int bien)
{
	u32 c = bien ? 0x2E7D32 : 0xC62828;
	int g = t / 9 > 2 ? t / 9 : 2;
	lz_circulo(l, (x + t / 2) * 16, (y + t / 2) * 16, t * 8, c);
	if (bien) {
		lz_linea(l, (x + t * 26 / 100) * 16, (y + t * 52 / 100) * 16, (x + t * 43 / 100) * 16, (y + t * 70 / 100) * 16, g * 16, 0xFFFFFF);
		lz_linea(l, (x + t * 43 / 100) * 16, (y + t * 70 / 100) * 16, (x + t * 75 / 100) * 16, (y + t * 33 / 100) * 16, g * 16, 0xFFFFFF);
	} else {
		lz_linea(l, (x + t * 32 / 100) * 16, (y + t * 32 / 100) * 16, (x + t * 68 / 100) * 16, (y + t * 68 / 100) * 16, g * 16, 0xFFFFFF);
		lz_linea(l, (x + t * 68 / 100) * 16, (y + t * 32 / 100) * 16, (x + t * 32 / 100) * 16, (y + t * 68 / 100) * 16, g * 16, 0xFFFFFF);
	}
}

static int titulo(lienzo *l, int x, int y, const char *n, const char *t)
{
	int r = ui_esc(30);
	lz_circulo(l, (x + r / 2) * 16, (y + r / 2) * 16, r * 8, UI_ACENTO);
	ap_centrado(l, x + r / 2, y + r / 2 + ui_esc(6), n, ui_t->sobre_acento, 1);
	ap_texto_grande(l, x + r + ui_esc(12), y + r / 2 + ui_esc(7), t, ui_esc(16), UI_TINTA, 1);
	return y + r + ui_esc(10);
}

static void pinta(void)
{
	lienzo *l = &A.l;
	int g = ui_esc(22), x = g, y = ui_esc(16), an = l->an - 2 * g, xx;
	int p14 = ui_esc(14), linea = ui_esc(26);
	char t[400], t2[400], mb[32], mb2[32], est[300];
	int en_marcha = trabajando() || pidiendo;

	lz_sin_recorte(l);
	lz_rect(l, 0, 0, l->an, l->al, ui_t->fondo2);
	for (int k = 0; k < B_N; k++)
		bvis[k] = 0;
	/* 1. la imagen */
	y = titulo(l, x, y, "1", "La imagen del disco");
	if (ruta[0]) {
		texto_mb(tam, mb, sizeof mb);
		fmt(t, sizeof t, "«%s» (%s)", nombre, mb);
		ap_texto_grande(l, x + ui_esc(42), y + p14, t, p14, UI_TINTA, 0);
		y += linea;
		if (!es_imagen) {
			ap_texto_grande(l, x + ui_esc(42), y + p14, "Ojo: no parece una imagen de disco (.iso). Se grabará tal cual.", ui_esc(13), UI_TINTA, 0);
			y += linea;
		}
	} else {
		ap_texto_grande(l, x + ui_esc(42), y + p14, "Aún no ha elegido ninguna imagen (un archivo .iso).", p14, UI_TINTA_GRIS, 0);
		y += linea;
	}
	boton(l, B_ELEGIR, x + ui_esc(42), y + ui_esc(4), ruta[0] ? "Elegir otra imagen... (E)" : "Elegir la imagen... (E)", AB_NORMAL, !en_marcha);
	y += ui_esc(46) + ui_esc(22);
	lz_raya_h(l, x, y - ui_esc(10), an, ui_t->raya);
	/* 2. el disco */
	y = titulo(l, x, y, "2", "El disco de la grabadora");
	texto_disco(t, sizeof t, t2, sizeof t2);
	ap_texto_grande(l, x + ui_esc(42), y + p14, t, p14, UI_TINTA, 1);
	y += linea;
	if (t2[0]) {
		ap_texto_grande(l, x + ui_esc(42), y + p14, t2, ui_esc(13), UI_TINTA, 0);
		y += linea;
	}
	xx = x + ui_esc(42);
	if (hay_servicio && E.hay_unidad) {
		int abierta = E.bandeja == MB_ABIERTA;
		xx += boton(l, B_BANDEJA, xx, y + ui_esc(4), abierta ? "Meter la bandeja (S)" : "Sacar la bandeja (S)", AB_NORMAL, !en_marcha) + ui_esc(14);
		if (E.bandeja == MB_CON_DISCO && E.borrable && E.la_graba && !disco_vale())
			boton(l, B_BORRAR, xx, y + ui_esc(4), "Borrar el disco (B)", AB_NORMAL, !en_marcha);
		y += ui_esc(46);
	}
	y += ui_esc(22);
	lz_raya_h(l, x, y - ui_esc(10), an, ui_t->raya);
	/* 3. grabar */
	y = titulo(l, x, y, "3", "Grabar");
	{
		int listo = ruta[0] && disco_vale() && cabe() && !en_marcha;
		const char *por = !ruta[0] ? "Falta elegir la imagen (paso 1)." : !disco_vale() ? "Falta un disco vacío en la grabadora (paso 2)." :
				  !cabe() ? "La imagen no cabe en este disco." : en_marcha ? "" : "Al pulsarlo, el sistema le preguntará si quiere grabar.";
		boton(l, B_GRABAR, x + ui_esc(42), y + ui_esc(4), "Grabar el disco (G)", AB_PRINCIPAL, listo);
		if (por[0])
			ap_texto_grande(l, x + ui_esc(42) + bw[B_GRABAR] + ui_esc(16), y + ui_esc(4) + ui_esc(46) / 2 + ui_esc(6), por, ui_esc(13), UI_TINTA, 0);
		y += ui_esc(46) + ui_esc(18);
	}
	/* el progreso y el resultado: el recuadro no se quita hasta empezar otra cosa */
	if (pidiendo || (mi_trabajo && E.numero == mi_trabajo) || ver_resultado) {
		int alc = l->al - ap_estado_alto() - y - g, bar = ui_esc(34);
		int acabado = !pidiendo && E.numero == mi_trabajo && E.acabado;
		u64 h = E.hecho, tot = E.total ? E.total : 1;
		int pc = 0;
		const char *fase = "";
		if (alc < ui_esc(150))
			alc = ui_esc(150);
		lz_redondeado(l, x, y, an, alc, ui_esc(10), ui_t->campo);
		lz_marco_redondeado(l, x, y, an, alc, ui_esc(10), ui_t->raya_fuerte);
		if (pidiendo && !pet_hecha) {
			ap_texto_grande(l, x + g, y + ui_esc(40), "Conteste a la pregunta del sistema...", ui_esc(16), UI_TINTA, 1);
			ap_texto_grande(l, x + g, y + ui_esc(74), "Hasta que diga que sí, no se graba nada.", p14, UI_TINTA, 0);
		} else if (ver_resultado == 2) {
			marca(l, x + g, y + ui_esc(20), ui_esc(44), 0);
			ap_texto_grande(l, x + g + ui_esc(58), y + ui_esc(50), "No se ha grabado", ui_esc(18), UI_TINTA, 1);
			ap_texto_grande(l, x + g, y + ui_esc(100), pet_texto, p14, UI_TINTA, 0);
		} else {
			if (E.fase == MF_GRABA) fase = "Grabando el disco...";
			else if (E.fase == MF_CIERRA) fase = "Acabando y cerrando el disco...";
			else if (E.fase == MF_COMPRUEBA) fase = "Comprobando: leyendo el disco y comparándolo con la imagen...";
			else if (E.fase == MF_BORRA) fase = "Borrando el disco...";
			else if (E.fase == MF_FORMATEA) fase = "Preparando (formateando) el disco...";
			else fase = "Preparando la grabadora...";
			if (E.total > 65536)
				pc = (int)(h * 100 / tot);
			else if (E.total == 65536)
				pc = (int)(h * 100 / 65536);
			if (acabado)
				pc = 100;
			if (pc > 100)
				pc = 100;
			if (acabado) {
				int ok = E.resultado == MG_BIEN;
				marca(l, x + g, y + ui_esc(16), ui_esc(44), ok);
				if (E.trabajo == GT_GRABAR)
					fmt(t, sizeof t, ok ? (E.sha_disco[0] ? "Grabado y comprobado: correcto" : "Grabado (sin comprobar)") : "No se ha grabado bien");
				else
					fmt(t, sizeof t, ok ? "Disco borrado" : "No se ha podido borrar");
				ap_texto_grande(l, x + g + ui_esc(58), y + ui_esc(46), t, ui_esc(18), UI_TINTA, 1);
				if (ok && E.trabajo == GT_GRABAR)
					fmt(t, sizeof t, "Ya puede sacar el disco. (Tardó %u min %u s; SHA-256 %.16s...)", E.segundos / 60, E.segundos % 60, E.sha_disco);
				else if (ok)
					fmt(t, sizeof t, "El disco está vacío: ya puede grabar en él.");
				else
					fmt(t, sizeof t, "%s", mmc_error_texto(E.resultado));
				ap_texto_grande(l, x + g, y + ui_esc(92), t, p14, UI_TINTA, 0);
				if (!ok && E.motivo[0]) {
					fmt(t, sizeof t, "(%s)", E.motivo);
					ap_texto_grande(l, x + g, y + ui_esc(118), t, ui_esc(12), UI_TINTA, 0);
				}
			} else {
				ap_texto_grande(l, x + g, y + ui_esc(38), fase, ui_esc(16), UI_TINTA, 1);
				ap_texto_grande(l, x + g, y + ui_esc(64), "No saque el disco ni apague el equipo hasta que acabe.", ui_esc(13), UI_TINTA, 0);
			}
			/* la barra: con su número; no se va hasta empezar otra cosa */
			{
				int by_ = y + alc - bar - ui_esc(46), ban = an - 2 * g;
				if (by_ < y + ui_esc(130))
					by_ = y + ui_esc(130);
				lz_redondeado(l, x + g, by_, ban, bar, ui_esc(6), ui_t->fondo);
				if (pc > 0)
					lz_redondeado(l, x + g, by_, ban * pc / 100 < ui_esc(12) ? ui_esc(12) : ban * pc / 100, bar, ui_esc(6), UI_ACENTO);
				lz_marco_redondeado(l, x + g, by_, ban, bar, ui_esc(6), ui_t->raya_fuerte);
				fmt(t, sizeof t, "%d %%", pc);
				lz_redondeado(l, x + g + ban / 2 - ui_esc(34), by_ + ui_esc(4), ui_esc(68), bar - ui_esc(8), ui_esc(4), ui_t->campo);
				ap_centrado(l, x + g + ban / 2, by_ + bar / 2 + ui_esc(6), t, UI_TINTA, 1);
				if (E.total > 65536 && (E.fase == MF_GRABA || E.fase == MF_COMPRUEBA) && !acabado) {
					texto_mb(h, mb, sizeof mb);
					texto_mb(E.total, mb2, sizeof mb2);
					fmt(t, sizeof t, "%s de %s", mb, mb2);
					ap_texto_grande(l, x + g, by_ + bar + ui_esc(26), t, ui_esc(13), UI_TINTA, 0);
				}
			}
		}
	}
	/* la barra de abajo: qué grabadora es */
	if (hay_servicio && E.hay_unidad) {
		char gr[200];
		fmt(gr, sizeof gr, "%s%s%s", (E.graba & (MS_CDR | MS_CDRW)) ? "CD" : "", (E.graba & MS_GRABABLES & ~(MS_CDR | MS_CDRW | MS_BDR | MS_BDRE)) ? ", DVD" : "",
		    (E.graba & (MS_BDR | MS_BDRE)) ? " y Blu-ray" : "");
		fmt(est, sizeof est, "Grabadora: %s %s|Graba %s", E.fabricante, E.modelo, gr);
	} else
		fmt(est, sizeof est, "Sin grabadora|");
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
}

/* ------------------------------------------------------------------ hacer */
static void pon_imagen(const char *r)
{
	struct stat st;
	int f;
	const char *b;
	fmt(ruta, sizeof ruta, "%s", r);
	b = strrchr(ruta, '/');
	fmt(nombre, sizeof nombre, "%s", b ? b + 1 : ruta);
	tam = 0;
	es_imagen = 0;
	f = open(ruta, O_RDONLY | O_CLOEXEC);
	if (f >= 0) {
		u8 s[2048 * 3];
		if (fstat(f, &st) == 0)
			tam = (u64)st.st_size;
		if (pread(f, s, sizeof s, 16 * 2048) == (ssize_t)sizeof s)
			es_imagen = !memcmp(s + 1, "CD001", 5) || !memcmp(s + 1, "BEA01", 5) || !memcmp(s + 2048 + 1, "NSR0", 4);
		close(f);
	}
	ver_resultado = 0;
	mi_trabajo = 0;
	dice("grabadisco: la imagen «%s» (%u octetos, %s)", ruta, (unsigned)tam, es_imagen ? "ISO 9660 o UDF" : "no parece una imagen");
	A.sucio = 1;
}

static const char *const EXT_IMG[] = { "ISO", "" };
static void dlg_abre(void);
static void al_dlg(int id)
{
	int r = ah_cerrado(&dlg, id);
	if (r == 2)
		dlg_abre();
	else if (r == 1)
		pon_imagen(dlg.ruta);
}
static void al_cambiar_dlg(void)
{
	if (ah_cambia(&dlg))
		A.sucio = 1;
}
static void dlg_abre(void)
{
	ap_cuadro_abre(ah_cuadro(&dlg), al_dlg);
	A.al_cambiar = al_cambiar_dlg;
}
static void elegir(void)
{
	memset(&dlg, 0, sizeof dlg);
	dlg.titulo = "Elegir la imagen del disco";
	dlg.tipos = "Imágenes de disco (ISO)|Todos los archivos";
	dlg.exts = EXT_IMG;
	ah_documentos(dlg.carpeta, sizeof dlg.carpeta);
	dlg_abre();
}

static void accion(int k)
{
	if (k < 0 || k >= B_N || !bvis[k] || !bact[k])
		return;
	switch (k) {
	case B_ELEGIR: elegir(); break;
	case B_BANDEJA: {
		uint32_t n;
		char m[300];
		int fd = gr_conecta(), r;
		if (fd < 0)
			break;
		r = gr_pide(fd, GO_BANDEJA, E.bandeja == MB_ABIERTA ? 0 : 1, 0, NULL, 0, -1, m, sizeof m - 1, &n);
		close(fd);
		m[n < sizeof m ? n : sizeof m - 1] = 0;
		if (r != GE_BIEN)
			ap_avisa("%s", n ? m : gr_error_texto(r));
		ver_resultado = 0;
		mi_trabajo = 0;
		refresca(1);
		break;
	}
	case B_BORRAR:
		pide(GO_BORRAR, -1);
		break;
	case B_GRABAR: {
		int img = open(ruta, O_RDONLY | O_CLOEXEC);
		if (img < 0) {
			ap_avisa("No se puede abrir la imagen: %s", strerror(errno));
			break;
		}
		pide(GO_GRABAR, img);
		break;
	}
	}
	A.sucio = 1;
}

static int boton_en(int x, int y)
{
	for (int k = 0; k < B_N; k++)
		if (bvis[k] && ap_en(x, y, bx[k], by[k], bw[k], bh[k]))
			return k;
	return -1;
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;
	if (t == SO_ESC) { A.sale = 1; return; }
	if (t == 'e' || t == 'E') accion(B_ELEGIR);
	else if (t == 's' || t == 'S') accion(B_BANDEJA);
	else if (t == 'b' || t == 'B') accion(B_BORRAR);
	else if (t == 'g' || t == 'G') accion(B_GRABAR);
	else if (t == SO_INTRO) accion(foco);
	else if (t == SO_TAB || t == SO_T_MAYUS_TAB) {
		for (int i = 0; i < B_N; i++) {
			foco = (foco + (t == SO_TAB ? 1 : B_N - 1)) % B_N;
			if (bvis[foco] && bact[foco])
				break;
		}
		A.sucio = 1;
	}
}

int ofi_principal(const char *args)
{
	so_suceso s;
	u32 visto = 0;
	ap_mira_args(args);
	if (args) {
		const char *p = strstr(args, "--imagen ");
		if (p) {
			char r[900];
			fmt(r, sizeof r, "%s", p + 9);
			if (r[0] == '"') {
				memmove(r, r + 1, strlen(r));
				if (strchr(r, '"'))
					*strchr(r, '"') = 0;
			}
			pon_imagen(r);
		}
	}
	if (!ap_inicia("grabadisco", "Grabar disco", 820, 660))
		return 1;
	A.con_cinta = 0;
	A.menu = "Acerca de Grabar disco";
	refresca(1);
	dice("grabadisco: lista (%dx%d); servicio %s; grabadora «%s %s»; disco: %s", A.l.an, A.l.al, hay_servicio ? "sí" : "no", E.fabricante, E.modelo, hay_servicio ? E.tipo : "?");
	foco = ruta[0] ? B_GRABAR : B_ELEGIR;
	A.sucio = 1;
	while (!A.sale) {
		if (A.sucio)
			pinta();
		if (!ap_espera(&s, trabajando() || pidiendo ? 300 : 900)) {
#ifndef OFI_HISPA64
			usleep(100000);	/* (en las pruebas del anfitrión el plazo no espera: que el servicio avance) */
#endif
			refresca(0);
			if (pidiendo && pet_hecha) {
				pidiendo = 0;
				if (pet_estado == GE_BIEN) {
					mi_trabajo = E.numero;
					dice("grabadisco: el trabajo %u empieza", mi_trabajo);
				} else {
					ver_resultado = 2;
					dice("grabadisco: no: %s", pet_texto);
				}
			}
			if (mi_trabajo && E.numero == mi_trabajo && E.acabado && visto != mi_trabajo) {
				visto = mi_trabajo;
				ver_resultado = 1;
				dice("grabadisco: el trabajo %u acaba: %s (%s) %s", mi_trabajo, E.resultado == MG_BIEN ? "BIEN" : "MAL", E.motivo, E.sha_disco);
			}
			A.sucio = 1;
			continue;
		}
		if (ap_cuadro_suceso(&s))
			continue;
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_MUEVE: {
			int k = boton_en(s.x, s.y);
			if (k != encima) { encima = k; A.sucio = 1; }
			break;
		}
		case SO_BAJA:
			pulsado = boton_en(s.x, s.y);
			A.sucio = 1;
			break;
		case SO_SUBE: {
			int k = boton_en(s.x, s.y);
			if (k >= 0 && k == pulsado) { foco = k; accion(k); }
			pulsado = -1;
			A.sucio = 1;
			break;
		}
		case SO_MENU:
			if (s.etiqueta == AP_ETIQ_MENU && s.opcion == 0)
				ap_acerca("Graba una imagen de disco (.iso) en un CD, DVD o Blu-ray vacío y lo comprueba después; borra los regrabables.");
			break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR:
			if (trabajando())
				ap_avisa("Está grabando: la ventana se cierra, pero el disco se sigue grabando hasta el final.");
			A.sale = 1;
			break;
		}
	}
	dice("grabadisco: adiós");
	ap_fin();
	return 0;
}
