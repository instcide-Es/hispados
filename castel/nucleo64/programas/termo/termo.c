/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/termo/termo.c - TERMO, el Termómetro de Hispa-64
 * (docs/64/HISPA-64.md, sección 54): el de Hispa-Pentium (castel/nucleo32/
 * termo), llevado a 64 bits y mejorado, con la cara de la Oficina 64 (el
 * tema claro y oscuro, la cinta sencilla, la letra a la escala; ap.c de los
 * accesorios). Pestañas:
 *   Resumen      lo más caliente de cada cosa, en grande, con su palabra
 *                («Fresco», «Templado», «Caliente», «Muy caliente») y su
 *                forma (círculo, triángulo, triángulo con «!»), y la gráfica
 *                en vivo de los últimos 5 minutos;
 *   Procesador   cada núcleo (P o E en los híbridos): su temperatura, su
 *                frecuencia de verdad y lo ocupado; el paquete, la TjMax,
 *                por qué se frena, la potencia (RAPL, PL1, PL2: potencia.c);
 *   Gráfica      la NVIDIA (Maxwell, Pascal, de Turing en adelante: solo leer);
 *   Discos       SMART y la salud de los NVMe (disco.c): BIEN, ATENCIÓN o MAL y por qué;
 *                y «Probar la lectura» (lectura.c: lo que tarda cada lectura,
 *                los atascos y los trozos que no se leen; lo del MSI GT80);
 *   Batería      su salud (lo que carga hoy frente a la de fábrica), los
 *                ciclos, la tensión, lo que gasta;
 *   Memoria      la prueba de la memoria (ram_alg.c: los patrones de memtest);
 *   Esfuerzo     «Calentar» 1, 5 o 10 minutos con todos los procesadores, que
 *                se para sola si se acerca a la TjMax, y el veredicto (veredicto.c);
 *   Historial    las últimas 24 horas (cada minuto, lo más caliente), guardadas.
 * Y además: el aviso del sistema si se calienta (el globo de VENTANAS),
 * «Enviar el informe a Carlos» (por HTTPS con CURL, al receptor de
 * Pentium) y «Guardar el informe en Documentos».
 * Uso: TERMO [--simula] [--claro|--oscuro] [--procesador|--discos|...]
 *      TERMO --informe=RUTA [--lectura]  (sin ventana: el informe, a RUTA;
 *                             con --lectura, antes prueba la lectura de los discos)
 * Solo lee: ni un registro, ni un disco, ni la gráfica se cambian. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "ap.h"
#include "avisa.h"
#include "sensores.h"
#include "grafica.h"
#include "carga.h"
#include "lectura.h"
#include "potencia.h"
#include "veredicto.h"
#include "disco.h"
#include "ram_alg.h"

extern char **environ;

enum { P_RESUMEN, P_PROCESADOR, P_GRAFICA, P_DISCOS, P_BATERIA, P_MEMORIA, P_PRUEBA, P_HISTORIAL, P_N };
static ui_pestana pestanas[] = {
	{ "&Resumen", NULL, 0 }, { "&Procesador", NULL, 0 }, { "&Gráfica", NULL, 0 }, { "&Discos", NULL, 0 },
	{ "&Batería", NULL, 0 }, { "&Memoria", NULL, 0 }, { "&Esfuerzo", NULL, 0 }, { "&Historial", NULL, 0 },
};
static ui_boton rapidos[8];
static int pest;
static int encima = -1, pulsado = -1;
#define MAX_ZONAS 64
static struct { int id, x, y, an, al; } zn[MAX_ZONAS];
static int n_zn;

enum { Z_CAL1 = 1, Z_CAL5, Z_CAL10, Z_PARAR, Z_MEM_RAPIDA, Z_MEM_COMPLETA, Z_MEM_PARAR, Z_DISCOS, Z_HIST_BORRA, Z_ADMIN, Z_ENVIAR, Z_GUARDAR, Z_LECTURA, Z_LECTURA_PARA };

static grafica g_vivo, g_cpu, g_mhz, g_prueba, g_hist;
static int s_cpu, s_gpu, s_disco, s_paq, s_mhz, s_pr, s_hcpu, s_hgpu, s_hdisco;
static u32 color1, color2, color3;
static int avisa_calor = 1;		/* el aviso del sistema si se calienta */
static long ult_aviso;			/* (s desde que arrancó) */
static int calor_seg;			/* segundos seguidos por encima del umbral */
static char aviso_texto[300];		/* lo de la franja del Resumen (o "") */
static long segundos;			/* desde que se abrió */
static char hist_ruta[700];
static float min_cpu = GR_NO, min_gpu = GR_NO, min_disco = GR_NO, min_mhz = GR_NO;
static int min_n;

/* ---- la prueba de esfuerzo ---- */
enum { F_NADA, F_REPOSO, F_CARGA, F_ENFRIA, F_HECHA };
static int fase, fase_seg, carga_seg_pedidos, carga_seg_hechos, seguridad;
static struct ve_prueba VP;
static char pr_resultado[1600], pr_motivo[200];
#define PR_REPOSO 15
#define PR_ENFRIA_MAX 180

/* ---- el envío ---- */
static pthread_t hilo_envio;
static volatile int enviando;
static char envio_estado[300];

static void marca_zona(int id, int x, int y, int an, int al_)
{
	if (n_zn < MAX_ZONAS) {
		zn[n_zn].id = id;
		zn[n_zn].x = x;
		zn[n_zn].y = y;
		zn[n_zn].an = an;
		zn[n_zn].al = al_;
		n_zn++;
	}
}

static int zona_en(int x, int y)
{
	int i;

	for (i = n_zn - 1; i >= 0; i--)
		if (ap_en(x, y, zn[i].x, zn[i].y, zn[i].an, zn[i].al))
			return zn[i].id;
	return -1;
}

static int boton(int id, int x, int y, const char *t, int estilo, int activo)
{
	int an = lz_ui_ancho_negrita(t) + ui_esc(36), al = lz_ui_alto() + ui_esc(16);

	ap_boton(&A.l, x, y, an, al, t, estilo, encima == id, pulsado == id, 0, activo);
	if (activo)
		marca_zona(id, x, y, an, al);
	return an;
}

/* ---- los umbrales y las palabras ---- */
static int limite_cpu(void)
{
	return TM.tjmax ? TM.tjmax * 10 : 1000;
}

/* 0 fresco, 1 templado, 2 caliente, 3 muy caliente. «lim»: de qué es (los
 * L_*) o la TjMax del procesador (en décimas); los umbrales de cada cosa */
#define L_GPU (-1)
#define L_SATA (-2)
#define L_NVME (-3)
static int estado_de(int t, int lim)
{
	int a, b, c;

	if (t == TM_NO)
		return -1;
	if (lim == L_GPU)
		a = 600, b = 780, c = 880;	/* la gráfica: hasta 90 °C trabajando */
	else if (lim == L_SATA)
		a = 450, b = 550, c = 600;	/* los SATA: de 0 a 60 °C (lo que dicen los fabricantes) */
	else if (lim == L_NVME)
		a = 550, b = 700, c = 800;	/* los NVMe: se frenan hacia los 80 °C */
	else
		a = 600, b = lim - 200, c = lim - 100;	/* el procesador: a 20 y a 10 °C de su TjMax */
	if (t >= c)
		return 3;
	if (t >= b)
		return 2;
	if (t >= a)
		return 1;
	return 0;
}

static const char *palabra(int e)
{
	switch (e) {
	case 0: return "Fresco";
	case 1: return "Templado";
	case 2: return "Caliente";
	case 3: return "Muy caliente";
	}
	return "No se sabe";
}

/* la forma de cada estado (no solo el color): círculo, círculo con raya,
 * triángulo, triángulo con «!» */
static void forma(lienzo *l, int e, int x, int y, int r)
{
	int xy[6];
	u32 c = e >= 3 ? UI_AVISO : e == 2 ? ui_mezcla(UI_AVISO, UI_TINTA, 128) : UI_ACENTO;

	if (e < 0) {
		lz_marco_redondeado(l, x - r, y - r, 2 * r, 2 * r, r, UI_TINTA_GRIS);
		return;
	}
	if (e <= 1) {
		lz_circulo(l, x * 16 + 8, y * 16 + 8, r * 16, c);
		if (e == 1)
			lz_rect(l, x - r / 2, y - 1, r, 3, UI_BLANCO);
		return;
	}
	xy[0] = x; xy[1] = y - r - 2;
	xy[2] = x + r + 2; xy[3] = y + r;
	xy[4] = x - r - 2; xy[5] = y + r;
	{
		int i;

		for (i = 0; i < 6; i++)
			xy[i] = xy[i] * 16 + 8;
	}
	lz_poligono(l, xy, 3, c);
	if (e == 3) {
		lz_rect(l, x - 1, y - r / 2, 3, r * 2 / 3, UI_BLANCO);
		lz_rect(l, x - 1, y + r / 2 + 1, 3, 3, UI_BLANCO);
	}
}

/* un párrafo partido a lo ancho; da la y de debajo */
static int parrafo(lienzo *l, int x, int y, int an, const char *t, u32 c, int negrita)
{
	char linea[400], pal[200];
	const char *p = t;
	int alto = lz_ui_alto();

	linea[0] = 0;
	while (*p) {
		int n = 0;
		char prueba[600];

		while (*p == ' ')
			p++;
		while (*p && *p != ' ' && *p != '\n' && n < (int)sizeof pal - 1)
			pal[n++] = *p++;
		pal[n] = 0;
		snprintf(prueba, sizeof prueba, "%s%s%s", linea, linea[0] ? " " : "", pal);
		if (linea[0] && (negrita ? lz_ui_ancho_negrita(prueba) : lz_ui_ancho(prueba)) > an) {
			(negrita ? lz_ui_negrita : lz_ui)(l, x, y + lz_ui_base(), linea, c);
			y += alto;
			snprintf(linea, sizeof linea, "%s", pal);
		} else
			snprintf(linea, sizeof linea, "%s", prueba);
		if (*p == '\n') {
			(negrita ? lz_ui_negrita : lz_ui)(l, x, y + lz_ui_base(), linea, c);
			y += alto;
			linea[0] = 0;
			p++;
		}
	}
	if (linea[0]) {
		(negrita ? lz_ui_negrita : lz_ui)(l, x, y + lz_ui_base(), linea, c);
		y += alto;
	}
	return y;
}

static void miles(char *d, size_t cabe, long long v)
{
	char t[32];
	int n, i, j = 0;

	snprintf(t, sizeof t, "%lld", v < 0 ? -v : v);
	n = (int)strlen(t);
	if (v < 0 && j < (int)cabe - 1)
		d[j++] = '-';
	for (i = 0; i < n && j < (int)cabe - 2; i++) {
		d[j++] = t[i];
		if ((n - i - 1) % 3 == 0 && i < n - 1)
			d[j++] = '.';
	}
	d[j] = 0;
}

/* una tarjeta: el título, el valor en grande con su palabra y su forma, y una línea más */
static void tarjeta(lienzo *l, int x, int y, int an, int al, const char *titulo, int t, int lim, const char *abajo, const char *sin)
{
	char g[24];
	int e = estado_de(t, lim), b = lz_ui_base(), alto = lz_ui_alto();

	lz_redondeado(l, x, y, an, al, ui_esc(8), UI_BLANCO);
	lz_marco_redondeado(l, x, y, an, al, ui_esc(8), e >= 2 ? UI_AVISO : UI_RAYA);
	if (e >= 3)
		lz_marco_grueso(l, x + 1, y + 1, an - 2, al - 2, 2, UI_AVISO);
	lz_ui_negrita(l, x + ui_esc(14), y + ui_esc(12) + b, titulo, UI_TINTA_GRIS);
	if (t == TM_NO) {
		ap_texto_grande(l, x + ui_esc(14), y + ui_esc(16) + alto + ui_esc(30), "—", 30, UI_TINTA_GRIS, 1);
		parrafo(l, x + ui_esc(14), y + ui_esc(24) + alto + ui_esc(34), an - ui_esc(28), sin ? sin : "No se sabe.", UI_TINTA_GRIS, 0);
		return;
	}
	tm_grados(g, t);
	ap_texto_grande(l, x + ui_esc(14), y + ui_esc(16) + alto + ui_esc(30), g, 30, UI_TINTA, 1);
	forma(l, e, x + ui_esc(24), y + ui_esc(30) + alto + ui_esc(44), ui_esc(8));
	lz_ui_negrita(l, x + ui_esc(40), y + ui_esc(30) + alto + ui_esc(44) + b / 2 - 1, palabra(e), UI_TINTA);
	if (abajo)
		parrafo(l, x + ui_esc(14), y + ui_esc(40) + alto * 2 + ui_esc(44), an - ui_esc(28), abajo, UI_TINTA_GRIS, 0);
}

/* el disco más caliente (o el primero) */
static int disco_k_caliente(void)
{
	int i, k = 0;

	for (i = 1; i < TM.n_disco; i++)
		if (TM.d[i].temp != TM_NO && (TM.d[k].temp == TM_NO || TM.d[i].temp > TM.d[k].temp))
			k = i;
	return k;
}

static int disco_mas_caliente(void)
{
	int i, t = TM_NO;

	for (i = 0; i < TM.n_disco; i++)
		if (TM.d[i].temp != TM_NO && (t == TM_NO || TM.d[i].temp > t))
			t = TM.d[i].temp;
	return t;
}

/* ---- las pestañas ---- */
static void pinta_resumen(lienzo *l, int x, int y, int an, int al)
{
	int m = ui_esc(16), ta = (an - 5 * m) / 4, th = ui_esc(184), yy = y + m;
	char t[300], d[24];

	if (aviso_texto[0]) {
		int h = lz_ui_alto() + ui_esc(18);

		lz_redondeado(l, x + m, yy, an - 2 * m, h, ui_esc(6), ui_mezcla(UI_AVISO, UI_BLANCO, 60));
		lz_marco_grueso(l, x + m, yy, an - 2 * m, h, 2, UI_AVISO);
		forma(l, 3, x + m + ui_esc(18), yy + h / 2, ui_esc(7));
		lz_ui_negrita(l, x + m + ui_esc(36), yy + (h - lz_ui_alto()) / 2 + lz_ui_base(), aviso_texto, UI_TINTA);
		yy += h + m / 2;
	}
	/* el procesador */
	if (TM.t_max != TM_NO)
		snprintf(t, sizeof t, "%s%s · TjMax %d °C%s", TM.mhz_media ? "" : "", TM.c[0].tipo != '-' ? "Núcleos P y E" : "Todos los núcleos", TM.tjmax, TM.tj_de_msr ? "" : " (supuesta)");
	else
		t[0] = 0;
	tarjeta(l, x + m, yy, ta, th, "Procesador", TM.t_max, limite_cpu(), t, TM.no_hay);
	/* la gráfica */
	if (TM.n_gpu) {
		snprintf(t, sizeof t, "%s", TM.g[0].nombre);
		tarjeta(l, x + 2 * m + ta, yy, ta, th, "Gráfica", TM.g[0].temp, L_GPU, t, TM.g[0].porque);
	} else
		tarjeta(l, x + 2 * m + ta, yy, ta, th, "Gráfica", TM_NO, L_GPU, NULL, TM.gpu_no_hay[0] ? TM.gpu_no_hay : "No hay gráfica NVIDIA (la integrada no tiene sensor propio).");
	/* el disco */
	if (TM.n_disco) {
		int k = disco_k_caliente();

		snprintf(t, sizeof t, "Salud: %s · %.28s", TM.d[k].leido ? di_salud_texto(TM.d[k].d.salud) : "sin leer", TM.d[k].nombre);
		tarjeta(l, x + 3 * m + 2 * ta, yy, ta, th, "Disco", disco_mas_caliente(), TM.d[k].clase == 2 ? L_NVME : L_SATA, t,
			TM.d[0].leido ? "El disco no dice su temperatura." : "Su salud (SMART) solo la da el sistema al administrador.");
	} else
		tarjeta(l, x + 3 * m + 2 * ta, yy, ta, th, "Disco", TM_NO, L_SATA, NULL, "No hay discos SATA ni NVMe.");
	/* la batería: su salud en grande (no es una temperatura) */
	{
		int bx = x + 4 * m + 3 * ta, s = tm_bat_salud(), b = lz_ui_base(), alto = lz_ui_alto();

		lz_redondeado(l, bx, yy, ta, th, ui_esc(8), UI_BLANCO);
		lz_marco_redondeado(l, bx, yy, ta, th, ui_esc(8), s >= 0 && s < 60 ? UI_AVISO : UI_RAYA);
		lz_ui_negrita(l, bx + ui_esc(14), yy + ui_esc(12) + b, "Batería", UI_TINTA_GRIS);
		if (TM.bat <= 0) {
			ap_texto_grande(l, bx + ui_esc(14), yy + ui_esc(16) + alto + ui_esc(30), "—", 30, UI_TINTA_GRIS, 1);
			parrafo(l, bx + ui_esc(14), yy + ui_esc(24) + alto + ui_esc(34), ta - ui_esc(28), "Sin batería (o el equipo no la declara).", UI_TINTA_GRIS, 0);
		} else {
			snprintf(t, sizeof t, s >= 0 ? "%d %%" : "%d %% de carga", s >= 0 ? s : TM.bat_pct);
			ap_texto_grande(l, bx + ui_esc(14), yy + ui_esc(16) + alto + ui_esc(30), t, 30, UI_TINTA, 1);
			snprintf(t, sizeof t, "de salud (lo que carga hoy frente a la de fábrica); %d ciclos. Ahora al %d %%%s.", TM.bat_ciclos, TM.bat_pct,
				 TM.bat_cable == 1 ? ", con el cable" : "");
			if (s < 0)
				snprintf(t, sizeof t, "Ahora al %d %%%s. La batería no dice su capacidad de fábrica.", TM.bat_pct, TM.bat_cable == 1 ? ", con el cable" : "");
			parrafo(l, bx + ui_esc(14), yy + ui_esc(24) + alto + ui_esc(34), ta - ui_esc(28), t, UI_TINTA_GRIS, 0);
		}
	}
	yy += th + m;
	gr_pinta(l, &g_vivo, x + m, yy, an - 2 * m, y + al - yy - m);
	(void)d;
}

static void pinta_procesador(lienzo *l, int x, int y, int an, int al)
{
	int m = ui_esc(16), i, cw = ui_esc(150), ch = ui_esc(74), cols, yy = y + m, b = lz_ui_base();
	char t[300], g[24];

	snprintf(t, sizeof t, "%s%s", TM.marca, TM.hibrido ? " · híbrido: núcleos P (de rendimiento) y E (eficientes)" : "");
	lz_ui_negrita(l, x + m, yy + b, t, UI_TINTA);
	yy += lz_ui_alto() + ui_esc(4);
	if (TM.t_max == TM_NO && TM.no_hay[0]) {
		yy = parrafo(l, x + m, yy, an - 2 * m, TM.no_hay, UI_TINTA, 0);
		if (TM.msr == 0)
			boton(Z_ADMIN, x + m, yy + ui_esc(6), "Abrir como administrador", AB_PRINCIPAL, 1), yy += lz_ui_alto() + ui_esc(24);
	} else {
		snprintf(t, sizeof t, "Paquete %s · TjMax %d °C%s · %s%s", tm_grados(g, TM.t_paquete), TM.tjmax, TM.tj_de_msr ? " (la dice el procesador)" : " (supuesta, de la tabla)",
			 TM.frenado ? "SE FRENA AHORA por temperatura" : "sin frenarse", TM.mhz_media ? "" : "");
		yy = parrafo(l, x + m, yy, an - 2 * m, t, TM.frenado ? UI_TINTA : UI_TINTA_GRIS, TM.frenado);
	}
	if (TM.potencia[0])
		yy = parrafo(l, x + m, yy, an - 2 * m, TM.potencia, UI_TINTA_GRIS, 0);
	yy += ui_esc(6);
	cols = (an - m) / (cw + m / 2);
	if (cols < 1)
		cols = 1;
	if (cols > TM.n_cpus)
		cols = TM.n_cpus;
	for (i = 0; i < TM.n_cpus; i++) {
		tm_cpu *c = &TM.c[i];
		int cx = x + m + (i % cols) * (cw + m / 2), cy = yy + (i / cols) * (ch + m / 2), e = estado_de(c->temp, limite_cpu());

		if (cy + ch > y + al / 2 + ui_esc(40))
			break;
		lz_redondeado(l, cx, cy, cw, ch, ui_esc(6), UI_BLANCO);
		lz_marco_redondeado(l, cx, cy, cw, ch, ui_esc(6), e >= 2 ? UI_AVISO : UI_RAYA);
		snprintf(t, sizeof t, c->tipo == 'P' || c->tipo == 'E' ? "Núcleo %d · %c" : "Núcleo %d", i, c->tipo);
		lz_ui_negrita(l, cx + ui_esc(8), cy + ui_esc(6) + b, t, UI_TINTA_GRIS);
		forma(l, e, cx + cw - ui_esc(14), cy + ui_esc(6) + lz_ui_alto() / 2, ui_esc(5));
		ap_texto_grande(l, cx + ui_esc(8), cy + ui_esc(8) + lz_ui_alto() + ui_esc(18), c->marcha ? tm_grados(g, c->temp) : "apagado", 18, c->temp == TM_NO ? UI_TINTA_GRIS : UI_TINTA, 1);
		if (c->mhz && c->ocupado >= 0) {
			char mh[24];

			miles(mh, sizeof mh, c->mhz);
			snprintf(t, sizeof t, "%s MHz · %d %%", mh, c->ocupado);
		}
		else if (c->ocupado >= 0)
			snprintf(t, sizeof t, "ocupado %d %%", c->ocupado);
		else
			snprintf(t, sizeof t, " ");
		lz_ui(l, cx + ui_esc(8), cy + ch - ui_esc(8), t, UI_TINTA_GRIS);
	}
	yy += ((TM.n_cpus + cols - 1) / cols) * (ch + m / 2);
	if (yy > y + al / 2 + ui_esc(40))
		yy = y + al / 2 + ui_esc(40);
	{
		int h = y + al - yy - m, w = (an - 3 * m) / 2;

		gr_pinta(l, &g_cpu, x + m, yy, w, h);
		gr_pinta(l, &g_mhz, x + 2 * m + w, yy, w, h);
	}
}

static void pinta_grafica(lienzo *l, int x, int y, int an, int al)
{
	int m = ui_esc(16), yy = y + m;

	if (!TM.n_gpu) {
		parrafo(l, x + m, yy, an - 2 * m, TM.gpu_no_hay[0] ? TM.gpu_no_hay : "No hay ninguna gráfica NVIDIA en este equipo. La integrada (Intel o AMD) va con el procesador: su calor es el del procesador.", UI_TINTA, 0);
		return;
	}
	tarjeta(l, x + m, yy, (an - 3 * m) / 2, ui_esc(180), "Gráfica", TM.g[0].temp, L_GPU, TM.g[0].nombre, TM.g[0].porque);
	parrafo(l, x + 2 * m + (an - 3 * m) / 2, yy, (an - 3 * m) / 2,
		"Se lee el sensor de la tarjeta (el registro de temperatura de su BAR0), sin escribir nada: ni se enciende el sensor si está apagado, ni se despierta la tarjeta si duerme (Optimus). Más de 90 °C con la gráfica trabajando es mucho: mire los ventiladores y el polvo.",
		UI_TINTA_GRIS, 0);
	yy += ui_esc(180) + m;
	gr_pinta(l, &g_vivo, x + m, yy, an - 2 * m, y + al - yy - m);
}

/* «312,5» MB/s de mb megas en us microsegundos */
static char *mb_por_s(char *d, int mb, unsigned us)
{
	long long x = us ? (long long)mb * 10000000ll / us : 0;

	snprintf(d, 24, "%lld,%lld", x / 10, x % 10);
	return d;
}

static void pinta_discos(lienzo *l, int x, int y, int an, int al)
{
	int m = ui_esc(16), yy = y + m, i, b = lz_ui_base(), bx = x + m;
	char t[1200], g[24], h[32], e[32], v1[24], v2[24];
	const char *no = NULL;
	int puede = le_puede(&no);

	yy = parrafo(l, x + m, yy, an - 2 * m,
		     "La salud de cada disco, como la dice él mismo (SMART de los SATA, el registro de salud de los NVMe), y la prueba de lectura: 256 MB repartidos por todo el disco y 256 MB seguidos, un minuto por disco como mucho, mirando lo que tarda cada lectura (un disco que se atasca o que no deja leer un trozo está fallando, diga lo que diga él). Solo se lee: en los discos no se escribe nada.",
		     UI_TINTA_GRIS, 0);
	yy += ui_esc(10);
	if (LE.activa)
		bx += boton(Z_LECTURA_PARA, bx, yy, "Parar la lectura", AB_PRINCIPAL, 1) + ui_esc(10);
	else
		bx += boton(Z_LECTURA, bx, yy, "Probar la lectura", AB_PRINCIPAL, puede && TM.n_disco > 0) + ui_esc(10);
	bx += boton(Z_DISCOS, bx, yy, "Leer otra vez", AB_NORMAL, 1) + ui_esc(14);
	le_dice(t, sizeof t);
	if (!t[0] && !puede && no)
		snprintf(t, sizeof t, "%s", no);
	if (t[0])
		parrafo(l, bx, yy + ui_esc(8), x + an - m - bx, t, LE.activa ? UI_TINTA : UI_TINTA_GRIS, LE.activa);
	yy += lz_ui_alto() + ui_esc(32);
	if (!TM.n_disco) {
		parrafo(l, x + m, yy, an - 2 * m, "No hay discos SATA ni NVMe (las memorias USB no dicen su salud).", UI_TINTA, 0);
		return;
	}
	for (i = 0; i < TM.n_disco && yy < y + al - ui_esc(80); i++) {
		tm_disco *d = &TM.d[i];
		int s = d->leido || d->d.lee.hecha ? d->d.salud : DI_NOSE, ch = ui_esc(126), es = s == DI_BIEN ? 0 : s == DI_ATENCION ? 2 : s == DI_MAL ? 3 : -1;
		int k;

		lz_redondeado(l, x + m, yy, an - 2 * m, ch, ui_esc(8), UI_BLANCO);
		lz_marco_redondeado(l, x + m, yy, an - 2 * m, ch, ui_esc(8), s == DI_MAL || s == DI_ATENCION ? UI_AVISO : UI_RAYA);
		lz_ui_negrita(l, x + m + ui_esc(14), yy + ui_esc(10) + b, d->nombre, UI_TINTA);
		forma(l, es, x + m + ui_esc(22), yy + ui_esc(16) + lz_ui_alto() + ui_esc(10), ui_esc(8));
		snprintf(t, sizeof t, "%s", s != DI_NOSE ? di_salud_texto(s) : "No se sabe");
		ap_texto_grande(l, x + m + ui_esc(40), yy + ui_esc(16) + lz_ui_alto() + ui_esc(18), t, 18, UI_TINTA, 1);
		miles(h, sizeof h, (long long)d->d.horas);
		if (d->d.escritos_gb >= 1000)
			snprintf(e, sizeof e, "%llu,%llu TB", (unsigned long long)(d->d.escritos_gb / 1000), (unsigned long long)(d->d.escritos_gb % 1000 / 100));
		else
			snprintf(e, sizeof e, "%llu GB", (unsigned long long)d->d.escritos_gb);
		if (d->leido)
			k = snprintf(t, sizeof t, "Temperatura %s · encendido %s horas · %s escritos", tm_grados(g, d->temp), h, e);
		else
			k = snprintf(t, sizeof t, "Su salud (SMART) solo la da el sistema al administrador.");
		if (d->d.lee.hecha && k < (int)sizeof t)
			k += snprintf(t + k, sizeof t - (size_t)k, " · lectura: %s MB/s a saltos y %s MB/s seguido (la peor, %s%u ms)", mb_por_s(v1, d->d.lee.mb_saltos, d->d.lee.us_saltos),
				      mb_por_s(v2, d->d.lee.mb_seguido, d->d.lee.us_seguido), d->d.lee.max_us < 1000 ? "menos de " : "", d->d.lee.max_us < 1000 ? 1 : (d->d.lee.max_us + 500) / 1000);
		if ((d->leido || d->d.lee.hecha) && d->d.porque[0] && k < (int)sizeof t)
			snprintf(t + k, sizeof t - (size_t)k, " · %s", d->d.porque);
		parrafo(l, x + m + ui_esc(220), yy + ui_esc(16) + lz_ui_alto(), an - 2 * m - ui_esc(234), t, UI_TINTA_GRIS, 0);
		yy += ch + m / 2;
	}
}

static void barra(lienzo *l, int x, int y, int an, int al, int pct, const char *texto)
{
	lz_redondeado(l, x, y, an, al, al / 2, ui_mezcla(UI_RAYA, UI_BLANCO, 100));
	if (pct > 0)
		lz_redondeado(l, x, y, (int)((long)an * (pct > 100 ? 100 : pct) / 100), al, al / 2, UI_ACENTO);
	lz_marco_redondeado(l, x, y, an, al, al / 2, UI_RAYA_FUERTE);
	if (texto)
		lz_ui_negrita(l, x + an + ui_esc(10), y + (al - lz_ui_alto()) / 2 + lz_ui_base(), texto, UI_TINTA);
}

static void energia(char *d, size_t cabe, int v)
{
	/* la unidad de ACPI: 0 mWh, 1 mAh */
	if (TM.bat_unidad == 1)
		snprintf(d, cabe, "%d,%02d Ah", v / 1000, v % 1000 / 10);
	else
		snprintf(d, cabe, "%d,%02d Wh", v / 1000, v % 1000 / 10);
}

static void pinta_bateria(lienzo *l, int x, int y, int an, int al)
{
	int m = ui_esc(16), yy = y + m, s = tm_bat_salud(), b = lz_ui_base(), alto = lz_ui_alto();
	char t[400], a[32], c[32];

	if (TM.bat <= 0) {
		parrafo(l, x + m, yy, an - 2 * m, "Este equipo no tiene batería (o no la declara a ACPI).", UI_TINTA, 0);
		return;
	}
	lz_ui_negrita(l, x + m, yy + b, "La salud de la batería", UI_TINTA);
	yy += alto + ui_esc(8);
	if (s >= 0) {
		energia(a, sizeof a, TM.bat_llena);
		energia(c, sizeof c, TM.bat_diseno);
		snprintf(t, sizeof t, "%d %%: carga %s de los %s de fábrica", s, a, c);
		barra(l, x + m, yy, an / 2, ui_esc(22), s, t);
		yy += ui_esc(34);
		snprintf(t, sizeof t, "%s", s >= 80 ? "Bien: es normal perder algo cada año." : s >= 60 ? "Gastada: dura bastante menos que nueva." : "Muy gastada: conviene cambiarla.");
		forma(l, s >= 80 ? 0 : s >= 60 ? 2 : 3, x + m + ui_esc(8), yy + alto / 2, ui_esc(7));
		lz_ui_negrita(l, x + m + ui_esc(24), yy + b, t, UI_TINTA);
		yy += alto + ui_esc(10);
	} else {
		yy = parrafo(l, x + m, yy, an - 2 * m, "La batería no dice su capacidad de fábrica (o la última carga): no se puede saber su salud.", UI_TINTA, 0);
	}
	snprintf(t, sizeof t, "Ahora: %d %% · %s%s", TM.bat_pct, TM.bat_cable == 1 ? "con el cable" : TM.bat_cable == 0 ? "sin el cable" : "el cable, no se sabe",
		 TM.bat_estado == 2 ? ", cargando" : TM.bat_estado == 1 ? ", gastando" : "");
	barra(l, x + m, yy, an / 2, ui_esc(22), TM.bat_pct, t);
	yy += ui_esc(36);
	{
		char v[300];
		int k = 0;

		k += snprintf(v + k, sizeof v - (size_t)k, "Ciclos de carga: %d", TM.bat_ciclos);
		if (TM.bat_voltaje > 0)
			k += snprintf(v + k, sizeof v - (size_t)k, " · tensión %d,%02d V", TM.bat_voltaje / 1000, TM.bat_voltaje % 1000 / 10);
		if (TM.bat_ritmo > 0 && TM.bat_unidad == 0)
			k += snprintf(v + k, sizeof v - (size_t)k, " · %s %d,%d W", TM.bat_estado == 2 ? "entran" : "gasta", TM.bat_ritmo / 1000, TM.bat_ritmo % 1000 / 100);
		if (TM.bat_min > 0)
			k += snprintf(v + k, sizeof v - (size_t)k, " · quedan %d h %02d min", TM.bat_min / 60, TM.bat_min % 60);
		if (TM.bat_modelo[0])
			k += snprintf(v + k, sizeof v - (size_t)k, " · modelo %s", TM.bat_modelo);
		yy = parrafo(l, x + m, yy, an - 2 * m, v, UI_TINTA_GRIS, 0);
	}
	yy += ui_esc(10);
	parrafo(l, x + m, yy, an - 2 * m,
		"Lo que hace que dure más: no dejarla siempre al 100 % enchufada al calor, no vaciarla del todo a menudo y no tenerla al sol. Con más de 500 ciclos es normal que haya perdido un 20 %.",
		UI_TINTA_GRIS, 0);
}

static void pinta_memoria(lienzo *l, int x, int y, int an, int al)
{
	int m = ui_esc(16), yy = y + m, bx = x + m;
	char t[400];

	yy = parrafo(l, x + m, yy, an - 2 * m,
		     "La prueba de la memoria escribe y lee patrones (los de memtest: las líneas de dirección, cada palabra con su dirección, unos y ceros andantes, 55 y AA, las inversiones con azar) en un trozo grande de la memoria libre. La rápida, una cuarta parte de la libre (hasta 1 GB); la completa, la mitad (hasta 4 GB), con más patrones y dos pasadas. El equipo se puede seguir usando, más despacio.",
		     UI_TINTA_GRIS, 0);
	yy += ui_esc(10);
	if (CM.activa) {
		bx += boton(Z_MEM_PARAR, bx, yy, "Parar la prueba", AB_PRINCIPAL, 1) + ui_esc(10);
	} else {
		bx += boton(Z_MEM_RAPIDA, bx, yy, "Prueba rápida", AB_PRINCIPAL, 1) + ui_esc(10);
		bx += boton(Z_MEM_COMPLETA, bx, yy, "Prueba completa", AB_NORMAL, 1) + ui_esc(10);
	}
	yy += lz_ui_alto() + ui_esc(32);
	if (CM.activa || CM.acabada) {
		snprintf(t, sizeof t, CM.activa ? "%d %% · %llu MB · pasada %d de %d · %s · %llu fallos" : "%d %% · %llu MB",
			 CM.pct, (unsigned long long)(CM.octetos >> 20), CM.pasada, CM.pasadas, ra_nombre_prueba(CM.prueba), (unsigned long long)CM.fallos);
		barra(l, x + m, yy, an / 2, ui_esc(22), CM.pct, t);
		yy += ui_esc(40);
	}
	if (CM.acabada && CM.resultado[0]) {
		int e = !strncmp(CM.resultado, "BIEN", 4) ? 0 : !strncmp(CM.resultado, "MAL", 3) ? 3 : -1;

		forma(l, e, x + m + ui_esc(8), yy + lz_ui_alto() / 2, ui_esc(7));
		parrafo(l, x + m + ui_esc(24), yy, an - 2 * m - ui_esc(24), CM.resultado, UI_TINTA, e == 3);
	}
}

static void pinta_prueba(lienzo *l, int x, int y, int an, int al)
{
	int m = ui_esc(16), yy = y + m, bx = x + m;
	char t[300];

	if (fase == F_NADA || fase == F_HECHA) {
		bx += boton(Z_CAL1, bx, yy, "Calentar 1 minuto", AB_NORMAL, 1) + ui_esc(10);
		bx += boton(Z_CAL5, bx, yy, "Calentar 5 minutos", AB_PRINCIPAL, 1) + ui_esc(10);
		bx += boton(Z_CAL10, bx, yy, "10 minutos", AB_NORMAL, 1) + ui_esc(10);
	} else
		bx += boton(Z_PARAR, bx, yy, "Parar", AB_PRINCIPAL, 1) + ui_esc(10);
	if (fase == F_REPOSO)
		snprintf(t, sizeof t, "En reposo, midiendo de dónde se parte (%d de %d s)", fase_seg, PR_REPOSO);
	else if (fase == F_CARGA)
		snprintf(t, sizeof t, "Calentando con %d hilos: %d:%02d de %d:%02d (se para sola cerca de los %d °C)", ca_hilos(), carga_seg_hechos / 60, carga_seg_hechos % 60,
			 carga_seg_pedidos / 60, carga_seg_pedidos % 60, TM.tjmax ? TM.tjmax - 3 : 95);
	else if (fase == F_ENFRIA)
		snprintf(t, sizeof t, "Enfriando: %d s (hasta que vuelva cerca de donde empezó, 3 minutos como mucho)", fase_seg);
	else
		snprintf(t, sizeof t, "Todos los procesadores a la vez, con coma flotante: se para sola si se acerca a la TjMax.");
	(void)bx;
	yy += lz_ui_alto() + ui_esc(24);
	yy = parrafo(l, x + m, yy, an - 2 * m, t, fase == F_NADA || fase == F_HECHA ? UI_TINTA_GRIS : UI_TINTA, fase == F_CARGA) + ui_esc(8);
	if (fase == F_HECHA && pr_resultado[0]) {
		int h = al / 3;

		lz_redondeado(l, x + m, yy, an - 2 * m, h, ui_esc(8), UI_BLANCO);
		lz_marco_redondeado(l, x + m, yy, an - 2 * m, h, ui_esc(8), seguridad ? UI_AVISO : UI_RAYA);
		lz_recorte(l, x + m, yy, an - 2 * m, h);
		parrafo(l, x + m + ui_esc(14), yy + ui_esc(10), an - 2 * m - ui_esc(28), pr_resultado, UI_TINTA, 0);
		lz_sin_recorte(l);
		yy += h + m;
	}
	gr_pinta(l, &g_prueba, x + m, yy, an - 2 * m, y + al - yy - m);
}

static void pinta_historial(lienzo *l, int x, int y, int an, int al)
{
	int m = ui_esc(16), yy = y + m;
	char t[300];
	float mx = GR_NO;
	int i, n = 0;

	for (i = 0; i < g_hist.s[s_hcpu].n; i++)
		if (g_hist.s[s_hcpu].v[i] > GR_NO / 2) {
			n++;
			if (g_hist.s[s_hcpu].v[i] > mx)
				mx = g_hist.s[s_hcpu].v[i];
		}
	boton(Z_HIST_BORRA, x + an - m - lz_ui_ancho_negrita("Borrar el historial") - ui_esc(36), yy, "Borrar el historial", AB_NORMAL, 1);
	if (n)
		snprintf(t, sizeof t, "Las últimas 24 horas, minuto a minuto (lo más caliente de cada minuto): %d minutos medidos; el procesador, como mucho %.1f °C.", n, (double)mx);
	else
		snprintf(t, sizeof t, "Las últimas 24 horas, minuto a minuto: aún no hay nada (se apunta mientras el Termómetro está abierto).");
	for (i = 0; t[i]; i++)
		if (t[i] == '.' && t[i + 1] >= '0' && t[i + 1] <= '9')
			t[i] = ',';
	parrafo(l, x + m, yy + ui_esc(8), an - 3 * m - lz_ui_ancho_negrita("Borrar el historial") - ui_esc(36), t, UI_TINTA_GRIS, 0);
	yy += lz_ui_alto() * 2 + ui_esc(20);
	gr_pinta(l, &g_hist, x + m, yy, an - 2 * m, y + al - yy - m);
}

static void pinta(void)
{
	lienzo *l = &A.l;
	int y0, al;
	char est[300], nom[40], a[24], b[24], c[24];

	lz_sin_recorte(l);
	lz_rect(l, 0, 0, l->an, l->al, ui_t->fondo2);
	n_zn = 0;
	y0 = ap_cinta_pinta();
	al = l->al - ap_estado_alto() - y0;
	switch (pest) {
	case P_RESUMEN: pinta_resumen(l, 0, y0, l->an, al); break;
	case P_PROCESADOR: pinta_procesador(l, 0, y0, l->an, al); break;
	case P_GRAFICA: pinta_grafica(l, 0, y0, l->an, al); break;
	case P_DISCOS: pinta_discos(l, 0, y0, l->an, al); break;
	case P_BATERIA: pinta_bateria(l, 0, y0, l->an, al); break;
	case P_MEMORIA: pinta_memoria(l, 0, y0, l->an, al); break;
	case P_PRUEBA: pinta_prueba(l, 0, y0, l->an, al); break;
	case P_HISTORIAL: pinta_historial(l, 0, y0, l->an, al); break;
	}
	ui_sin_amp(pestanas[pest].nombre, nom, sizeof nom, NULL);
	{
		struct tm m;

		ap_local(ap_ahora(), &m);
		if (enviando || envio_estado[0])
			snprintf(est, sizeof est, "%s|%s|%02d:%02d", nom, envio_estado, m.tm_hour, m.tm_min);
		else
			snprintf(est, sizeof est, "%s%s|Procesador %s · Gráfica %s · Disco %s|%02d:%02d", nom, TM.simula ? " (simulado)" : "", tm_grados(a, TM.t_max),
				 TM.n_gpu ? tm_grados(b, TM.g[0].temp) : "—", tm_grados(c, disco_mas_caliente()), m.tm_hour, m.tm_min);
	}
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
}

/* ---- el historial ($HOME/.config/termo/historial.csv) ---- */
static float de_decimas(const char *s)
{
	if (!s || !*s || *s == '-')
		return GR_NO;
	return (float)atoi(s) / 10.0f;
}

static void hist_carga(void)
{
	FILE *f = fopen(hist_ruta, "r");
	char l[200];
	long ahora = (long)ap_ahora(), ini = ahora - 86400;
	static float cpu[GR_MAX], gpu[GR_MAX], dis[GR_MAX];
	int i;

	for (i = 0; i < GR_MAX; i++)
		cpu[i] = gpu[i] = dis[i] = GR_NO;
	if (f) {
		while (fgets(l, sizeof l, f)) {
			char *c[8];
			int n = 0;
			long t;
			char *p = l;

			c[n++] = p;
			while (*p && n < 8) {
				if (*p == ';') {
					*p = 0;
					c[n++] = p + 1;
				}
				p++;
			}
			if (n < 4)
				continue;
			t = atol(c[0]);
			if (t < ini || t > ahora)
				continue;
			i = (int)((t - ini) / 60);
			if (i < 0 || i >= GR_MAX)
				continue;
			cpu[i] = de_decimas(c[1]);
			gpu[i] = de_decimas(c[2]);
			dis[i] = de_decimas(c[3]);
		}
		fclose(f);
	}
	gr_vacia(&g_hist);
	for (i = 0; i < GR_MAX; i++) {
		gr_pon(&g_hist, s_hcpu, cpu[i]);
		gr_pon(&g_hist, s_hgpu, gpu[i]);
		gr_pon(&g_hist, s_hdisco, dis[i]);
	}
}

static void hist_apunta(void)
{
	FILE *f;
	char a[16], b[16], c[16];
	struct stat st;

	if (min_cpu > GR_NO / 2) snprintf(a, sizeof a, "%d", (int)lroundf(min_cpu * 10)); else snprintf(a, sizeof a, "-");
	if (min_gpu > GR_NO / 2) snprintf(b, sizeof b, "%d", (int)lroundf(min_gpu * 10)); else snprintf(b, sizeof b, "-");
	if (min_disco > GR_NO / 2) snprintf(c, sizeof c, "%d", (int)lroundf(min_disco * 10)); else snprintf(c, sizeof c, "-");
	/* (más de 1 MB: se empieza otro, con lo de las últimas 24 horas) */
	if (stat(hist_ruta, &st) == 0 && st.st_size > (1 << 20)) {
		char r[760];

		snprintf(r, sizeof r, "%s.viejo", hist_ruta);
		rename(hist_ruta, r);
	}
	f = fopen(hist_ruta, "a");
	if (f) {
		fprintf(f, "%ld;%s;%s;%s;%d;%d;%d\n", (long)ap_ahora(), a, b, c, (int)min_mhz, TM.ocupado_medio, TM.bat > 0 ? TM.bat_pct : -1);
		fclose(f);
	}
	gr_pon(&g_hist, s_hcpu, min_cpu);
	gr_pon(&g_hist, s_hgpu, min_gpu);
	gr_pon(&g_hist, s_hdisco, min_disco);
	min_cpu = min_gpu = min_disco = min_mhz = GR_NO;
	min_n = 0;
}

/* (la simulación) un día creíble, si no hay nada */
static void hist_simula(void)
{
	FILE *f;
	long t0 = (long)ap_ahora() - 86400, t;
	int i;

	if (so_existe(hist_ruta))
		return;
	f = fopen(hist_ruta, "w");
	if (!f)
		return;
	for (i = 0; i < GR_MAX; i += 1) {
		double h = (double)i / 60.0, base = 44 + 6 * sin(h / 3.8) + (h > 9 && h < 13 ? 14 : 0) + (h > 17 && h < 18 ? 32 : 0);

		t = t0 + i * 60;
		if (h > 1 && h < 7.5)
			continue;	/* (apagado de noche) */
		fprintf(f, "%ld;%d;%d;%d;%d;%d;%d\n", t, (int)(base * 10), (int)((base - 7) * 10), (int)((35 + (base - 44) * 0.15) * 10), 1800, 12, 80);
	}
	fclose(f);
}

/* ---- el informe ---- */
static int informe(char *d, int cabe)
{
	int k = 0, i;
	char g[24], h[24];
	time_t ahora = time(NULL);
	struct tm m;

#define PON(...) do { if (k < cabe) k += snprintf(d + k, (size_t)(cabe - k), __VA_ARGS__); } while (0)
	localtime_r(&ahora, &m);
	PON("INFORME DEL TERMÓMETRO DE HISPA-64%s\r\n", TM.simula ? " (SIMULADO)" : "");
	PON("Fecha: %02d/%02d/%04d %02d:%02d\r\n\r\n", m.tm_mday, m.tm_mon + 1, m.tm_year + 1900, m.tm_hour, m.tm_min);
	PON("PROCESADOR\r\n  %s (%s, familia %Xh, modelo %Xh, paso %d)\r\n", TM.marca, TM.fab, TM.fam, TM.modelo, TM.pasos);
	if (TM.t_max == TM_NO)
		PON("  Temperatura: no se sabe. %s\r\n", TM.no_hay);
	else {
		PON("  Lo más caliente: %s (paquete %s); TjMax %d °C (%s)\r\n", tm_grados(g, TM.t_max), tm_grados(h, TM.t_paquete), TM.tjmax, TM.tj_de_msr ? "del MSR 1A2h" : "de la tabla");
		PON("  Ahora %s\r\n", TM.frenado ? "SE FRENA por temperatura o PROCHOT" : "sin frenarse");
	}
	for (i = 0; i < TM.n_cpus; i++)
		PON("  Núcleo %2d%s%c: %s, %d MHz, %d %% ocupado\r\n", i, TM.c[i].tipo != '-' ? " " : "", TM.c[i].tipo != '-' ? TM.c[i].tipo : ' ', tm_grados(g, TM.c[i].temp),
		    TM.c[i].mhz, TM.c[i].ocupado);
	if (TM.potencia[0])
		PON("  Potencia: %s\r\n", TM.potencia);
	if (!TM.simula && TM.msr == 1 && k < cabe)
		k += po_informe(d + k, cabe - k);
	PON("\r\nGRÁFICA\r\n");
	if (TM.n_gpu)
		PON("  %s: %s%s%s\r\n", TM.g[0].nombre, tm_grados(g, TM.g[0].temp), TM.g[0].porque[0] ? "; " : "", TM.g[0].porque);
	else
		PON("  %s\r\n", TM.gpu_no_hay[0] ? TM.gpu_no_hay : "No hay NVIDIA.");
	PON("\r\nDISCOS\r\n");
	for (i = 0; i < TM.n_disco; i++)
		PON("  %s: %s, %s%s%s\r\n", TM.d[i].nombre, TM.d[i].leido ? di_salud_texto(TM.d[i].d.salud) : "sin leer", tm_grados(g, TM.d[i].temp), TM.d[i].d.porque[0] ? "; " : "",
		    TM.d[i].d.porque);
	if (TM.n_disco && k < cabe) {
		struct di_disco dd[TM_DISCOS];
		int n = 0;

		for (i = 0; i < TM.n_disco; i++)
			if (TM.d[i].leido)
				dd[n++] = TM.d[i].d;
		if (n)
			k += di_informe(dd, n, 0, d + k, cabe - k);
		/* lo peor de los discos, en una línea (con la prueba de lectura, si se ha hecho) */
		if (n && k < cabe - 900) {
			char v[900];

			if (di_veredicto(dd, n, 0, v, (int)sizeof v) > 0)
				PON("  RESULTADO DE LOS DISCOS: %s\r\n", v);
			else if (dd[0].lee.hecha)
				PON("  RESULTADO DE LOS DISCOS: nada raro, ni en lo que dicen de sí ni al leerlos.\r\n");
		}
		if (!n || !dd[0].lee.hecha)
			PON("  (La prueba de lectura no se ha hecho en esta sesión: pestaña Discos, «Probar la lectura».)\r\n");
	}
	PON("\r\nBATERÍA\r\n");
	if (TM.bat > 0)
		PON("  Salud %d %% (%d de %d %s), %d ciclos, ahora %d %%%s\r\n", tm_bat_salud(), TM.bat_llena, TM.bat_diseno, TM.bat_unidad == 1 ? "mAh" : "mWh", TM.bat_ciclos, TM.bat_pct,
		    TM.bat_cable == 1 ? ", con el cable" : "");
	else
		PON("  Sin batería\r\n");
	PON("\r\nMEMORIA\r\n  %s\r\n", CM.acabada ? CM.resultado : "Sin probar en esta sesión.");
	PON("\r\nPRUEBA DE ESFUERZO\r\n  %s\r\n", fase == F_HECHA ? pr_resultado : "Sin hacer en esta sesión.");
#undef PON
	if (k > cabe - 1)
		k = cabe - 1;
	return k;
}

static int guarda_informe(char *ruta, size_t cabe)
{
	char *t = malloc(65536);
	const char *h = getenv("HOME");
	time_t ahora = time(NULL);
	struct tm m;
	int n, fd;

	if (!t)
		return 0;
	n = informe(t, 65536);
	localtime_r(&ahora, &m);
	snprintf(ruta, cabe, "%s/Documentos", h && *h ? h : "/tmp");
	mkdir(ruta, 0700);
	snprintf(ruta + strlen(ruta), cabe - strlen(ruta), "/Termometro-%04d%02d%02d-%02d%02d.txt", m.tm_year + 1900, m.tm_mon + 1, m.tm_mday, m.tm_hour, m.tm_min);
	fd = open(ruta, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (fd < 0) {
		free(t);
		return 0;
	}
	n = (int)write(fd, t, (size_t)n) == n;
	close(fd);
	free(t);
	return n;
}

/* ---- enviar a Carlos (ENVIO.INI de Pentium: servidor, equipo, testigo) ---- */
static int envio_ini(char *servidor, char *equipo, char *testigo)
{
	const char *rutas[3];
	char r0[700];
	int i;

	snprintf(r0, sizeof r0, "%s/envio.ini", ap_carpeta());
	rutas[0] = r0;
	rutas[1] = "/TERMO/ENVIO.INI";
	rutas[2] = "/sistema/termo/ENVIO.INI";
	for (i = 0; i < 3; i++) {
		u32 n;
		u8 *t = so_lee_archivo(rutas[i], &n, 8192, NULL);

		if (!t)
			continue;
		servidor[0] = equipo[0] = testigo[0] = 0;
		ap_valor((char *)t, "servidor", servidor, 200);
		ap_valor((char *)t, "equipo", equipo, 40);
		ap_valor((char *)t, "testigo", testigo, 80);
		so_suelta(t);
		if (servidor[0] && testigo[0] && strlen(testigo) == 64)
			return 1;
	}
	return 0;
}

static int curl_sube(const char *servidor, const char *testigo, const char *equipo, const char *lote, const char *archivo, char *resp, size_t cabe)
{
	char a1[120], a2[80], a3[60], a4[700], salida[200];
	const char *curl = getenv("TERMO_CURL") ? getenv("TERMO_CURL") : "/CURL";
	char *argv[16];
	pid_t h;
	int st = 0, n = 0, fd;
	ssize_t k;

	snprintf(a1, sizeof a1, "testigo=%s", testigo);
	snprintf(a2, sizeof a2, "equipo=%s", equipo);
	snprintf(a3, sizeof a3, "lote=%s", lote);
	snprintf(a4, sizeof a4, "archivo=@%s", archivo);
	snprintf(salida, sizeof salida, "/tmp/termo-resp-%d.txt", (int)getpid());
	argv[n++] = (char *)curl;
	argv[n++] = "-sS";
	argv[n++] = "-m";
	argv[n++] = "60";
	argv[n++] = "-o";
	argv[n++] = salida;
	argv[n++] = "-F"; argv[n++] = a1;
	argv[n++] = "-F"; argv[n++] = a2;
	argv[n++] = "-F"; argv[n++] = a3;
	argv[n++] = "-F"; argv[n++] = a4;
	argv[n++] = (char *)servidor;
	argv[n] = NULL;
	if (posix_spawn(&h, curl, NULL, NULL, argv, environ)) {
		snprintf(resp, cabe, "no está la orden CURL");
		return 0;
	}
	waitpid(h, &st, 0);
	resp[0] = 0;
	fd = open(salida, O_RDONLY | O_CLOEXEC);
	if (fd >= 0) {
		k = read(fd, resp, cabe - 1);
		resp[k > 0 ? k : 0] = 0;
		close(fd);
		unlink(salida);
	}
	if (!resp[0])
		snprintf(resp, cabe, WIFEXITED(st) && WEXITSTATUS(st) == 6 ? "no se encuentra el servidor (¿hay red?)" : WIFEXITED(st) && WEXITSTATUS(st) == 7 ? "no se puede conectar" : "sin respuesta (código %d)",
			 WIFEXITED(st) ? WEXITSTATUS(st) : -1);
	{
		char *p = strchr(resp, '\n');

		if (p)
			*p = 0;
	}
	return !strncmp(resp, "OK", 2);
}

static void *envio_hilo(void *a)
{
	char servidor[200], equipo[48], testigo[80], lote[40], carpeta[80], r1[200], r2[200], resp[300];
	char *t = malloc(65536);
	time_t ahora = time(NULL);
	struct tm m;
	int n, fd, bien = 1;

	if (!t || !envio_ini(servidor, equipo, testigo)) {
		snprintf(envio_estado, sizeof envio_estado, "NO ENVIADO: este equipo no está preparado (falta ENVIO.INI)");
		free(t);
		enviando = 0;
		return NULL;
	}
	localtime_r(&ahora, &m);
	snprintf(lote, sizeof lote, "%04d%02d%02d-%02d%02d%02d-%04X", m.tm_year + 1900, m.tm_mon + 1, m.tm_mday, m.tm_hour, m.tm_min, m.tm_sec, (unsigned)(rand() & 0xFFFF));
	snprintf(carpeta, sizeof carpeta, "/tmp/termo-envio-%d", (int)getpid());
	mkdir(carpeta, 0700);
	snprintf(r1, sizeof r1, "%s/INFORME.TXT", carpeta);
	n = informe(t, 65536);
	fd = open(r1, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (fd >= 0) {
		if (write(fd, t, (size_t)n) != n)
			bien = 0;
		close(fd);
	}
	free(t);
	snprintf(envio_estado, sizeof envio_estado, "Enviando… (1 de 2: INFORME.TXT)");
	A.sucio = 1;
	if (!curl_sube(servidor, testigo, equipo, lote, r1, resp, sizeof resp))
		bien = 0;
	if (bien && so_existe(hist_ruta)) {
		snprintf(r2, sizeof r2, "%s/HISTORIA.CSV", carpeta);
		{
			u32 k;
			u8 *h = so_lee_archivo(hist_ruta, &k, 3u << 20, NULL);

			if (h) {
				fd = open(r2, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
				if (fd >= 0) {
					/* (lo último: el receptor admite 4 MB) */
					u32 ini = k > (3u << 20) ? k - (3u << 20) : 0;

					if (write(fd, h + ini, k - ini) < 0)
						bien = 0;
					close(fd);
				}
				so_suelta(h);
				snprintf(envio_estado, sizeof envio_estado, "Enviando… (2 de 2: HISTORIA.CSV)");
				A.sucio = 1;
				if (!curl_sube(servidor, testigo, equipo, lote, r2, resp, sizeof resp))
					bien = 0;
				unlink(r2);
			}
		}
	}
	unlink(r1);
	rmdir(carpeta);
	if (bien)
		snprintf(envio_estado, sizeof envio_estado, "ENVIADO a Carlos (lote %s)", lote);
	else
		snprintf(envio_estado, sizeof envio_estado, "NO ENVIADO: %s", resp);
	dice("termo: envío: %s", envio_estado);
	enviando = 0;
	A.sucio = 1;
	return NULL;
}

static void envia(void)
{
	if (enviando)
		return;
	enviando = 1;
	snprintf(envio_estado, sizeof envio_estado, "Preparando el informe…");
	if (pthread_create(&hilo_envio, NULL, envio_hilo, NULL)) {
		enviando = 0;
		snprintf(envio_estado, sizeof envio_estado, "NO ENVIADO: no se puede empezar");
	} else
		pthread_detach(hilo_envio);
}

/* ---- la prueba de esfuerzo ---- */
static void temps_ve(int *t)
{
	t[0] = TM.t_max == TM_NO ? VE_NO : TM.t_max;
}

static void empieza_prueba(int seg)
{
	struct ve_sensor s;
	int t[1];

	memset(&s, 0, sizeof s);
	snprintf(s.nombre, sizeof s.nombre, "Procesador (el más caliente)");
	s.cpu = 1;
	s.limite = TM.tjmax ? TM.tjmax * 10 : VE_NO;
	temps_ve(t);
	ve_empieza(&VP, 1, &s, t);
	VP.mhz_nominal = ve_mhz_nominal(TM.marca, 0);
	VP.procesadores = TM.n_cpus;
	fase = F_REPOSO;
	fase_seg = 0;
	carga_seg_pedidos = seg;
	carga_seg_hechos = 0;
	seguridad = 0;
	pr_motivo[0] = pr_resultado[0] = 0;
	gr_vacia(&g_prueba);
	g_prueba.nf = 1;
	g_prueba.f_ini[0] = 0;
	g_prueba.f_nombre[0] = "reposo";
	g_prueba.ventana = PR_REPOSO + seg + PR_ENFRIA_MAX;
	g_prueba.izquierda = 1;
	tm_fase(PO_REPOSO);
	dice("termo: calentar: empieza (%d s de carga)", seg);
}

static void para_carga(int por_seguridad, const char *motivo)
{
	int t[1];

	ca_apaga();
	tm_simula_carga(0);
	temps_ve(t);
	ve_para(&VP, t);
	seguridad = por_seguridad;
	snprintf(pr_motivo, sizeof pr_motivo, "%s", motivo ? motivo : "");
	fase = F_ENFRIA;
	fase_seg = 0;
	if (g_prueba.nf < 3) {
		g_prueba.f_ini[g_prueba.nf] = g_prueba.s[s_pr].n;
		g_prueba.f_nombre[g_prueba.nf] = "enfriando";
		g_prueba.nf++;
	}
	tm_fase(PO_ENFRIA);
	po_nueva_prueba();
	dice("termo: calentar: la carga para%s%s", motivo ? ": " : "", motivo ? motivo : "");
}

static void acaba_prueba(void)
{
	ve_resumen(&VP, pr_resultado, sizeof pr_resultado, carga_seg_hechos, seguridad, pr_motivo[0] ? pr_motivo : NULL, 0, TM.simula);
	fase = F_HECHA;
	tm_fase(PO_REPOSO);
	dice("termo: calentar: acabada: %.200s", pr_resultado);
}

static void prueba_segundo(void)
{
	int t[1];

	if (fase == F_NADA || fase == F_HECHA)
		return;
	temps_ve(t);
	fase_seg++;
	gr_pon(&g_prueba, s_pr, TM.t_max == TM_NO ? GR_NO : (float)TM.t_max / 10.0f);
	if (fase == F_REPOSO) {
		if (fase_seg >= PR_REPOSO) {
			if (!ca_enciende(TM.simula ? 1 : 0)) {
				snprintf(pr_resultado, sizeof pr_resultado, "No se puede poner la carga (no hay hilos).");
				fase = F_HECHA;
				return;
			}
			tm_simula_carga(100);
			fase = F_CARGA;
			fase_seg = 0;
			g_prueba.f_ini[1] = g_prueba.s[s_pr].n;
			g_prueba.f_nombre[1] = "carga";
			g_prueba.nf = 2;
			tm_fase(PO_CARGA);
		}
		return;
	}
	if (fase == F_CARGA) {
		int lim = TM.tjmax ? (TM.tjmax - 3) * 10 : 950;

		carga_seg_hechos = fase_seg;
		ve_carga(&VP, t);
		if (TM.mhz_media)
			ve_frecuencia(&VP, TM.mhz_media);
		if (TM.frenado)
			VP.frenado = 1;
		if (TM.t_max != TM_NO && TM.t_max >= lim) {
			char m[120];

			snprintf(m, sizeof m, "llegó a %d,%d °C, cerca de su límite (%d °C)", TM.t_max / 10, TM.t_max % 10, lim / 10);
			para_carga(1, m);
		} else if (fase_seg >= carga_seg_pedidos)
			para_carga(0, NULL);
		return;
	}
	if (fase == F_ENFRIA) {
		if (TM.ocupado_medio >= 0)
			ve_ocupacion(&VP, TM.ocupado_medio);
		if (ve_enfria(&VP, fase_seg, t) || fase_seg >= PR_ENFRIA_MAX)
			acaba_prueba();
	}
}

/* ---- el aviso si se calienta ---- */
static void mira_calor(void)
{
	int lim = TM.tjmax ? (TM.tjmax - 8) * 10 : 900, gpu = TM.n_gpu && TM.g[0].temp != TM_NO && TM.g[0].temp >= 900;
	int dis = TM.n_disco && estado_de(disco_mas_caliente(), TM.d[disco_k_caliente()].clase == 2 ? L_NVME : L_SATA) >= 3, cpu = TM.t_max != TM_NO && TM.t_max >= lim;
	char t[300], g[24];

	if (cpu || gpu || dis)
		calor_seg++;
	else
		calor_seg = 0;
	aviso_texto[0] = 0;
	if (!calor_seg)
		return;
	if (cpu)
		snprintf(t, sizeof t, "El procesador está a %s, cerca de su límite (%d °C).", tm_grados(g, TM.t_max), TM.tjmax ? TM.tjmax : 100);
	else if (gpu)
		snprintf(t, sizeof t, "La gráfica está a %s: mucho calor.", tm_grados(g, TM.g[0].temp));
	else
		snprintf(t, sizeof t, "Un disco está a %s: demasiado caliente.", tm_grados(g, disco_mas_caliente()));
	snprintf(aviso_texto, sizeof aviso_texto, "%s", t);
	/* el globo del sistema: tras 15 s seguidos, y uno cada 10 minutos como mucho
	 * (no durante la prueba de esfuerzo: ahí se busca el calor) */
	if (avisa_calor && calor_seg >= 15 && (fase == F_NADA || fase == F_HECHA) && (!ult_aviso || segundos - ult_aviso >= 600)) {
		avisa_dato a;

		memset(&a, 0, sizeof a);
		a.programa = "Termómetro";
		a.icono = AV_AVISO;
		a.titulo = "El equipo se calienta";
		a.texto = t;
		a.clave = "termo-calor";
		a.orden[2] = "/TERMO";
		avisa_envia(&a, 0);
		ult_aviso = segundos;
		dice("termo: aviso: %s", t);
	}
}

/* ---- cada segundo ---- */
static void segundo(void)
{
	segundos++;
	tm_lee();
	if (segundos % 60 == 0 && !TM.simula && TM.msr == 1)
		tm_discos();
	gr_pon(&g_vivo, s_cpu, TM.t_max == TM_NO ? GR_NO : (float)TM.t_max / 10.0f);
	gr_pon(&g_vivo, s_gpu, TM.n_gpu && TM.g[0].temp != TM_NO ? (float)TM.g[0].temp / 10.0f : GR_NO);
	gr_pon(&g_vivo, s_disco, disco_mas_caliente() == TM_NO ? GR_NO : (float)disco_mas_caliente() / 10.0f);
	gr_pon(&g_cpu, s_paq, TM.t_paquete == TM_NO ? GR_NO : (float)TM.t_paquete / 10.0f);
	gr_pon(&g_cpu, 0, TM.t_max == TM_NO ? GR_NO : (float)TM.t_max / 10.0f);
	gr_pon(&g_mhz, s_mhz, TM.mhz_media ? (float)TM.mhz_media : GR_NO);
	if (TM.t_max != TM_NO && (float)TM.t_max / 10.0f > min_cpu)
		min_cpu = (float)TM.t_max / 10.0f;
	if (TM.n_gpu && TM.g[0].temp != TM_NO && (float)TM.g[0].temp / 10.0f > min_gpu)
		min_gpu = (float)TM.g[0].temp / 10.0f;
	if (disco_mas_caliente() != TM_NO && (float)disco_mas_caliente() / 10.0f > min_disco)
		min_disco = (float)disco_mas_caliente() / 10.0f;
	if (TM.mhz_media && (float)TM.mhz_media > min_mhz)
		min_mhz = (float)TM.mhz_media;
	if (++min_n >= 60)
		hist_apunta();
	prueba_segundo();
	/* la prueba de lectura espera mientras dura la de esfuerzo; al acabar, los
	 * discos se juzgan otra vez, con lo leído */
	le_pausa(fase == F_REPOSO || fase == F_CARGA || fase == F_ENFRIA);
	{
		static long vez;

		if (LE.vez != vez) {
			char t[sizeof LE.estado];

			vez = LE.vez;
			tm_discos();
			dice("termo: lectura: %s", le_dice(t, sizeof t));
			for (int i = 0; i < TM.n_disco; i++)
				if (TM.d[i].d.lee.hecha)
					dice("termo: lectura: %s: %s; %d lecturas, %d errores, %d reintentos, %d atascos, cortada %d", TM.d[i].nombre, di_salud_texto(TM.d[i].d.salud),
					     TM.d[i].d.lee.lecturas, TM.d[i].d.lee.errores, TM.d[i].d.lee.reintentos, TM.d[i].d.lee.lentas, TM.d[i].d.lee.cortada);
			if (!LE.parada)
				ap_avisa("Lectura de los discos, acabada");
		}
	}
	mira_calor();
	if (CM.activa || CM.acabada)
		A.sucio = 1;
	A.sucio = 1;
}

/* ---- los ajustes ---- */
static void lee_ajustes(void)
{
	char *t = ap_lee("ajustes.txt"), v[16];

	if (!t)
		return;
	if (ap_valor(t, "avisa", v, sizeof v))
		avisa_calor = v[0] != '0';
	so_suelta(t);
}

static void guarda_ajustes(void)
{
	char t[64];

	snprintf(t, sizeof t, "avisa=%d\n", avisa_calor);
	ap_guarda("ajustes.txt", t, (u32)strlen(t));
}

static void cambia_pestana(int p)
{
	char nom[40];

	pest = p;
	A.cinta.activa = p;
	encima = -1;
	ui_sin_amp(pestanas[p].nombre, nom, sizeof nom, NULL);
	dice("termo: pestaña %s", nom);
	A.sucio = 1;
}

static void ayuda(void)
{
	ap_aviso_cuadro("El Termómetro",
			"Ctrl+Tab: la pestaña siguiente (y Alt con la letra subrayada).\nResumen: lo más caliente de cada cosa y la gráfica de los últimos 5 minutos.\nEsfuerzo: «Calentar» pone a trabajar todos los procesadores; se para sola si se acerca a su límite.\nMemoria: la prueba de la memoria (se puede parar).\nEn el menú ☰: enviar el informe a Carlos, guardarlo en Documentos y abrir como administrador.\nNada se distingue solo por el color: cada estado lleva su palabra y su forma, y cada línea de las gráficas su trazo y su nombre.");
}

static void accion(int z)
{
	char r[700];

	switch (z) {
	case Z_CAL1: empieza_prueba(60); break;
	case Z_CAL5: empieza_prueba(300); break;
	case Z_CAL10: empieza_prueba(600); break;
	case Z_PARAR:
		if (fase == F_REPOSO) {
			fase = F_NADA;
			dice("termo: calentar: cancelada");
		} else if (fase == F_CARGA)
			para_carga(0, "parada a mano");
		else if (fase == F_ENFRIA)
			acaba_prueba();
		break;
	case Z_MEM_RAPIDA:
	case Z_MEM_COMPLETA:
		if (ca_memoria_empieza(z == Z_MEM_COMPLETA))
			dice("termo: memoria: empieza (%llu MB, %s)", (unsigned long long)(CM.octetos >> 20), z == Z_MEM_COMPLETA ? "completa" : "rápida");
		break;
	case Z_MEM_PARAR: ca_memoria_para(); break;
	case Z_LECTURA:
		if (le_empieza())
			dice("termo: lectura: empieza (%d discos)", LE.discos);
		else
			ap_aviso_cuadro("Probar la lectura", "No se puede probar la lectura de los discos ahora.");
		break;
	case Z_LECTURA_PARA:
		le_para(0);
		dice("termo: lectura: se pide parar");
		break;
	case Z_DISCOS:
		tm_discos();
		ap_avisa("Discos leídos otra vez: %d", TM.n_disco);
		break;
	case Z_HIST_BORRA:
		unlink(hist_ruta);
		hist_carga();
		ap_avisa("Historial borrado");
		break;
	case Z_ADMIN:
		so_lanza("/ADMIN", "--ventana TERMO");
		A.sale = 1;
		break;
	case Z_ENVIAR: envia(); break;
	case Z_GUARDAR:
		if (guarda_informe(r, sizeof r)) {
			ap_avisa("Guardado en %s", r);
			dice("termo: informe guardado en %s", r);
		} else
			ap_aviso_cuadro("Guardar el informe", "No se ha podido guardar el informe en Documentos.");
		break;
	}
	A.sucio = 1;
}

static void raton(const so_suceso *s)
{
	int id, z;

	if (ap_raton_cinta(s, &id)) {
		if (id == AP_PESTANA)
			cambia_pestana(A.cinta.activa);
		else if (id == AP_AYUDA)
			ayuda();
		else if (id >= 0)
			ap_orden_comun(id);
		return;
	}
	z = zona_en(s->x, s->y);
	if (s->clase == SO_MUEVE) {
		if (z != encima) {
			encima = z;
			A.sucio = 1;
		}
	} else if (s->clase == SO_BAJA && (s->botones & SO_BOTON_IZQ)) {
		pulsado = z;
		A.sucio = 1;
	} else if (s->clase == SO_SUBE) {
		if (pulsado >= 0 && pulsado == z)
			accion(z);
		pulsado = -1;
		A.sucio = 1;
	}
}

static void tecla(const so_suceso *s)
{
	if (ap_tecla_cinta(s)) {
		cambia_pestana(A.cinta.activa);
		return;
	}
	if (s->tecla == SO_T_F1)
		ayuda();
	else if (pest == P_PRUEBA && s->tecla == SO_ESC && fase != F_NADA && fase != F_HECHA)
		accion(Z_PARAR);
}

static void pon_menu(void)
{
	static char m[300];

	snprintf(m, sizeof m, "Enviar el informe a Carlos|Guardar el informe en Documentos|Abrir como administrador|%s|Acerca del Termómetro",
		 avisa_calor ? "No avisar si se calienta" : "Avisar si se calienta");
	A.menu = m;
}

static void menu_elegido(const so_suceso *s)
{
	if (s->opcion < 0 || s->etiqueta != AP_ETIQ_MENU)
		return;
	switch (s->opcion) {
	case 0: accion(Z_ENVIAR); break;
	case 1: accion(Z_GUARDAR); break;
	case 2: accion(Z_ADMIN); break;
	case 3:
		avisa_calor = !avisa_calor;
		guarda_ajustes();
		pon_menu();
		ap_avisa(avisa_calor ? "Avisará si se calienta" : "No avisará si se calienta");
		break;
	case 4:
		ap_acerca("Las temperaturas del procesador (cada núcleo), de la gráfica NVIDIA y de los discos; la salud de los discos y de la batería; la prueba de esfuerzo y la de la memoria; el historial; y el informe para Carlos. Solo lee: no cambia nada del equipo.");
		break;
	}
	A.sucio = 1;
}

static void prepara_graficas(void)
{
	color1 = UI_ACENTO;
	color2 = UI_TINTA;
	color3 = ui_mezcla(UI_TINTA_GRIS, UI_ACENTO, 140);
	gr_empieza(&g_vivo, "Últimos 5 minutos", 1);
	g_vivo.ventana = 300;
	s_cpu = gr_serie_nueva(&g_vivo, "Procesador", "°C", GR_CONTINUO, GR_CIRCULO, color1);
	s_gpu = gr_serie_nueva(&g_vivo, "Gráfica", "°C", GR_RAYAS, GR_CUADRADO, color2);
	s_disco = gr_serie_nueva(&g_vivo, "Disco", "°C", GR_PUNTOS, GR_TRIANGULO, color3);
	g_vivo.limite = TM.tjmax ? (float)TM.tjmax : GR_NO;
	snprintf(g_vivo.limite_nombre, sizeof g_vivo.limite_nombre, "TjMax del procesador");
	gr_empieza(&g_cpu, "Temperatura", 1);
	g_cpu.ventana = 300;
	gr_serie_nueva(&g_cpu, "Núcleos (el más caliente)", "°C", GR_CONTINUO, GR_CIRCULO, color1);
	s_paq = gr_serie_nueva(&g_cpu, "Paquete", "°C", GR_RAYAS, GR_CUADRADO, color2);
	g_cpu.limite = TM.tjmax ? (float)TM.tjmax : GR_NO;
	snprintf(g_cpu.limite_nombre, sizeof g_cpu.limite_nombre, "TjMax");
	gr_empieza(&g_mhz, "Frecuencia de verdad", 1);
	g_mhz.ventana = 300;
	s_mhz = gr_serie_nueva(&g_mhz, "Media", "MHz", GR_CONTINUO, GR_ROMBO, color1);
	gr_empieza(&g_prueba, "La prueba", 1);
	s_pr = gr_serie_nueva(&g_prueba, "Procesador", "°C", GR_CONTINUO, GR_CIRCULO, color1);
	g_prueba.limite = TM.tjmax ? (float)(TM.tjmax - 3) : 95.0f;
	snprintf(g_prueba.limite_nombre, sizeof g_prueba.limite_nombre, "aquí se para sola");
	gr_empieza(&g_hist, "Últimas 24 horas", 60);
	s_hcpu = gr_serie_nueva(&g_hist, "Procesador", "°C", GR_CONTINUO, GR_CIRCULO, color1);
	s_hgpu = gr_serie_nueva(&g_hist, "Gráfica", "°C", GR_RAYAS, GR_CUADRADO, color2);
	s_hdisco = gr_serie_nueva(&g_hist, "Disco", "°C", GR_PUNTOS, GR_TRIANGULO, color3);
}

/* (tras cambiar de tema) los colores de las series */
static void colores(void)
{
	grafica *gs[] = { &g_vivo, &g_cpu, &g_mhz, &g_prueba, &g_hist };
	u32 c[3];
	int i, k;

	c[0] = UI_ACENTO;
	c[1] = UI_TINTA;
	c[2] = ui_mezcla(UI_TINTA_GRIS, UI_ACENTO, 140);
	for (i = 0; i < 5; i++)
		for (k = 0; k < gs[i]->ns; k++)
			gs[i]->s[k].color = c[k % 3];
}

int ofi_principal(const char *args)
{
	so_suceso s;
	char a[400];
	int n, simula;
	u64 prox;

	ap_mira_args(args);
	snprintf(a, sizeof a, "%s", args ? args : "");
	simula = busca(a, "--simula") != NULL || getenv("TERMO_SIMULA") != NULL;
	srand((unsigned)time(NULL));
	if (simula)
		le_pon_lector(le_lector_simula, NULL);
	tm_empieza(simula);
	{
		const char *r = busca(a, "--informe=");

		if (r) {
			char ruta[300], *t = malloc(65536);
			int k = 0, fd;

			r += 10;
			while (r[k] && r[k] != ' ' && k < (int)sizeof ruta - 1) {
				ruta[k] = r[k];
				k++;
			}
			ruta[k] = 0;
			sleep(1);
			tm_lee();
			if (busca(a, "--lectura") && le_empieza()) {
				/* (sin ventana) la lectura de los discos, entera, antes del informe */
				while (LE.activa)
					usleep(200000);
				le_para(1);
				tm_discos();
			}
			if (!t)
				return 1;
			k = informe(t, 65536);
			fd = open(ruta, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
			if (fd < 0 || write(fd, t, (size_t)k) != k)
				return 1;
			close(fd);
			free(t);
			return 0;
		}
	}
	if (busca(a, "--procesador"))
		pest = P_PROCESADOR;
	else if (busca(a, "--grafica"))
		pest = P_GRAFICA;
	else if (busca(a, "--discos"))
		pest = P_DISCOS;
	else if (busca(a, "--bateria"))
		pest = P_BATERIA;
	else if (busca(a, "--memoria"))
		pest = P_MEMORIA;
	else if (busca(a, "--esfuerzo"))
		pest = P_PRUEBA;
	else if (busca(a, "--historial"))
		pest = P_HISTORIAL;
	memset(rapidos, 0, sizeof rapidos);
	n = ap_rapidos(rapidos, 0);
	if (!ap_inicia("termo", simula ? "Termómetro (simulado)" : "Termómetro", 1040, 700))
		return 1;
	A.con_cinta = 1;
	A.cinta.p = pestanas;
	A.cinta.n = P_N;
	A.cinta.activa = pest;
	A.cinta.rapidos = rapidos;
	A.cinta.n_rapidos = n;
	A.cinta.plegada = 1;
	lee_ajustes();
	pon_menu();
	snprintf(hist_ruta, sizeof hist_ruta, "%s/%s", ap_carpeta(), simula ? "historial-simulado.csv" : "historial.csv");
	if (simula)
		hist_simula();
	prepara_graficas();
	hist_carga();
	if (busca(a, "--calentar"))
		empieza_prueba(60);
	if (busca(a, "--memoria-ya"))
		accion(Z_MEM_RAPIDA);
	if (busca(a, "--lectura-ya")) {
		accion(Z_LECTURA);
		/* (las capturas y las pruebas: el tiempo del guion no es el de verdad)
		 * la de mentira, un par de segundos, acabada antes de pintar */
		while (simula && LE.activa)
			usleep(20000);
	}
	if (simula) {
		/* (las capturas) cinco minutos creíbles detrás */
		int i;

		for (i = 0; i < 300; i++) {
			float b = 44.0f + 6.0f * sinf((float)i / 40.0f) + (i > 200 && i < 260 ? 20.0f : 0.0f);

			gr_pon(&g_vivo, s_cpu, b);
			gr_pon(&g_vivo, s_gpu, b - 6);
			gr_pon(&g_vivo, s_disco, 36.0f + (b - 44.0f) * 0.1f);
			gr_pon(&g_cpu, 0, b);
			gr_pon(&g_cpu, s_paq, b + 4);
			gr_pon(&g_mhz, s_mhz, 1100.0f + (i > 200 && i < 260 ? 2400.0f : 300.0f * sinf((float)i / 9.0f)));
		}
	}
	dice("termo: lista (%dx%d), tema %s; %d procesadores, %s; TjMax %d; %d discos; %s; %s", A.l.an, A.l.al, ui_t->nombre, TM.n_cpus, TM.marca, TM.tjmax, TM.n_disco,
	     TM.msr == 1 ? "MSR: se leen" : TM.msr == 0 ? "MSR: sin permiso" : "MSR: no hay", simula ? "simulado" : "de verdad");
	segundo();
	prox = ap_ms() + 1000;
	while (!A.sale) {
		u64 ahora = ap_ms();
		int hay;

		if (ahora >= prox) {
			segundo();
			prox += 1000;
			if (prox < ahora)
				prox = ahora + 1000;
			pinta();
			continue;
		}
		hay = ap_espera(&s, (u32)(prox - ahora));
		if (!hay) {
			if (A.sucio)
				pinta();
			continue;
		}
		if (ap_cuadro_suceso(&s))
			continue;
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA:
		case SO_SUBE:
		case SO_MUEVE: raton(&s); break;
		case SO_MENU: menu_elegido(&s); break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_SALE:
			encima = -1;
			A.ayuda_encima = NULL;
			A.c_encima = A.c_encima_p = A.c_encima_r = -1;
			A.sucio = 1;
			break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR: A.sale = 1; break;
		}
		colores();
	}
	ca_apaga();
	ca_memoria_para();
	le_para(0);	/* (sin esperarla: un disco atascado no deja la ventana colgada al cerrar) */
	if (min_n >= 10)
		hist_apunta();
	dice("termo: adiós");
	ap_fin();
	return 0;
}
