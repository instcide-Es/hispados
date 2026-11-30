/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/discos/discos.c - Hispa-64, h64-discos (docs/64/
 * HISPA-64.md, «Discos: particionar y formatear»): DISCOS, la ventana de los
 * discos y la orden de la consola.
 *
 * La ventana (sin argumentos, o con --ventana; --oscuro y --claro para el
 * tema): a la izquierda los discos (la memoria USB, el SATA, el NVMe; el del
 * sistema con su candado), a la derecha el mapa del elegido (cada partición
 * con su tamaño, lo que tiene y lo usado; lo sin usar, rayado), la lista de
 * sus particiones y, abajo, lo que hay en la elegida (lo usado y lo que hay
 * dentro). Arriba, la barra sencilla de hoy: Crear, Formatear, Borrar, Hacer
 * activa, Tabla nueva, Actualizar; el tema y «☰». Para cambiar algo hace
 * falta el modo administrador (ADMIN, si no lo es) y escribir el nombre de
 * lo que se borra. Nada se distingue solo por el color (Carlos es daltónico):
 * lo elegido, con borde grueso y una marca; lo sin usar, rayado; lo del
 * sistema, con un candado y dicho en letras.
 *
 * La orden (para la consola y las pruebas):
 *   DISCOS [LISTA]
 *   DISCOS CREAR disco [MB|TODO] [/FAT32|/EXFAT|/NADA] [/ETIQUETA:X] [/SI]
 *   DISCOS FORMATEAR parte|disco [/FAT32|/EXFAT] [/ETIQUETA:X] [/SI:nombre]
 *   DISCOS BORRAR parte [/SI:nombre]
 *   DISCOS ACTIVA parte
 *   DISCOS TABLA disco GPT|MBR [/FAT32|/EXFAT] [/ETIQUETA:X] [/SI:nombre]
 * (lo que borra pide escribir el nombre, o /SI:nombre). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <unistd.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "ui.h"
#include "tema.h"
#include "hoy.h"
#include "operar.h"

const char ofi_programa[] = "DISCOS";

/* ================= la orden ================= */
static op_lista L;

static int busca_ficha(const char *n)
{
	int i;

	for (i = 0; i < L.n; i++)
		if (!strcasecmp(L.f[i].nombre, n))
			return i;
	return -1;
}

static void lista_texto(void)
{
	int i, k;

	if (L.n == 0) {
		printf("No hay discos.\n");
		return;
	}
	for (i = 0; i < L.n; i++) {
		const dk_ficha *d = &L.f[i];
		op_trozo t[OP_TROZOS];
		char tam[32];
		int m;

		if (!op_es_disco(&L, i))
			continue;
		op_tam(d->sectores, d->sector, tam, sizeof tam);
		printf("%s: %s «%s», %s, %s%s\n", d->nombre, op_clase(d), d->modelo, tam, op_tabla((int)d->tabla),
			(d->marcas & (DM_ARRANQUE | DM_CASA | DM_SISTEMA)) ? " (el del sistema: no se cambia)" : "");
		m = op_mapa(&L, i, t, OP_TROZOS);
		for (k = 0; k < m; k++) {
			op_tam(t[k].n, 512, tam, sizeof tam);
			if (t[k].parte < 0) {
				printf("  sin usar: %s, desde el sector %llu%s\n", tam, (unsigned long long)t[k].ini, t[k].extendida ? " (dentro de la extendida)" : "");
			} else {
				const dk_ficha *p = &L.f[t[k].parte];

				printf("  %s: %s, desde el sector %llu, %s", p->nombre, tam, (unsigned long long)t[k].ini,
					p->fs[0] ? p->fs : (p->clase == DK_CLASE_PARTE ? p->modelo : "sin formato"));
				if (p->etiqueta[0])
					printf(" «%s»", p->etiqueta);
				if (p->ruta[0])
					printf(", en %s%s", p->ruta, p->solo_leer ? " (de solo leer)" : "");
				if (p->fs[0] && p->libres != 0xFFFFFFFF && p->cumulos) {
					op_tam(p->libres * p->oct_cum / 512, 512, tam, sizeof tam);
					printf(", %s libres", tam);
				}
				printf("\n");
			}
		}
	}
}

/* ¿quiere seguir? (el nombre, escrito; o /SI:nombre) */
static int confirma(const char *nombre, const char *si, const char *que)
{
	char t[64];

	if (si && !strcasecmp(si, nombre))
		return 1;
	if (si) {
		printf("DISCOS: /SI:%s no es %s: no se hace nada.\n", si, nombre);
		return 0;
	}
	printf("%s\nPara seguir, escriba %s y pulse Intro: ", que, nombre);
	fflush(stdout);
	if (!fgets(t, sizeof t, stdin))
		return 0;
	t[strcspn(t, "\r\n")] = 0;
	if (strcasecmp(t, nombre)) {
		printf("No es %s: no se hace nada.\n", nombre);
		return 0;
	}
	return 1;
}

/* DISCOS PRUEBA disco [SINSOLTAR] (para las pruebas): las reglas del núcleo,
 * sin cambiar nada (lo que se escribe es lo que ya había) */
static int prueba(int k, int sin_soltar)
{
	const dk_ficha *d = &L.f[k];
	int i, p = -1, mal = 0;
	uint8_t s[512];

	if (!op_es_disco(&L, k)) {
		printf("PRUEBA: %s no es un disco\n", d->nombre);
		return 1;
	}
	if (dk_toma(d->nombre)) {
		printf("PRUEBA: tomar %s: no (%s)\n", d->nombre, errno == EPERM ? "EPERM" : errno == EBUSY ? "EBUSY" : strerror(errno));
		return 0;
	}
	printf("PRUEBA: %s, tomado\n", d->nombre);
	if (dk_toma(d->nombre) == 0 || errno != EBUSY) {
		printf("PRUEBA: MAL: se ha podido tomar otra vez\n");
		mal++;
	} else
		printf("PRUEBA: tomarlo otra vez: EBUSY (bien)\n");
	for (i = 0; i < L.n; i++)
		if (L.f[i].clase == DK_CLASE_PARTE && (int)L.f[i].padre == k) {
			p = i;
			break;
		}
	if (p >= 0 && dk_es.lee(d->nombre, L.f[p].base, 1, s) == 0) {
		if (dk_es.escribe(L.f[p].base, 1, s) == 0) {
			printf("PRUEBA: MAL: se deja escribir en %s sin decirlo\n", L.f[p].nombre);
			mal++;
		} else
			printf("PRUEBA: escribir en %s sin permiso: no se deja (%s, bien)\n", L.f[p].nombre, errno == EPERM ? "EPERM" : strerror(errno));
		if (dk_permite(L.f[p].base + 1, L.f[p].sectores - 1) == 0) {
			printf("PRUEBA: MAL: se permite lo que no es una partición entera\n");
			mal++;
		}
		if (dk_permite(L.f[p].base, L.f[p].sectores) || dk_es.escribe(L.f[p].base, 1, s)) {
			printf("PRUEBA: MAL: con permiso no se deja escribir en %s (%s)\n", L.f[p].nombre, strerror(errno));
			mal++;
		} else
			printf("PRUEBA: con permiso, se escribe en %s (lo mismo que había)\n", L.f[p].nombre);
	}
	if (dk_es.escribe(d->sectores, 1, s) == 0) {
		printf("PRUEBA: MAL: se escribe más allá del final\n");
		mal++;
	} else
		printf("PRUEBA: más allá del final, no\n");
	if (sin_soltar) {
		printf("PRUEBA: se acaba sin soltarlo\n");
		fflush(stdout);
		_exit(0);
	}
	if (dk_suelta()) {
		printf("PRUEBA: MAL: no se suelta (%s)\n", strerror(errno));
		mal++;
	} else
		printf("PRUEBA: suelto\n");
	printf("PRUEBA: %s\n", mal ? "MAL" : "todo bien");
	return mal != 0;
}

static int orden(int argc, char **argv)
{
	const char *o = argc > 1 ? argv[1] : "LISTA", *si = NULL, *et = "", *a1 = NULL, *a2 = NULL;
	int fs = -1, i, k, r = 0, todo = 0;
	char msj[300];

	disco_es = &dk_es;
	op_lee(&L);
	for (i = 2; i < argc; i++) {
		if (!strcasecmp(argv[i], "/FAT32"))
			fs = FMT_FAT32;
		else if (!strcasecmp(argv[i], "/EXFAT"))
			fs = FMT_EXFAT;
		else if (!strcasecmp(argv[i], "/NADA"))
			fs = FMT_NADA;
		else if (!strncasecmp(argv[i], "/ETIQUETA:", 10))
			et = argv[i] + 10;
		else if (!strncasecmp(argv[i], "/SI:", 4))
			si = argv[i] + 4;
		else if (!strcasecmp(argv[i], "/SI"))
			si = "";
		else if (!a1)
			a1 = argv[i];
		else if (!a2)
			a2 = argv[i];
	}
	if (!strcasecmp(o, "LISTA")) {
		lista_texto();
		return 0;
	}
	if (!strcasecmp(o, "/?") || !strcasecmp(o, "AYUDA")) {
		printf("DISCOS: los discos y sus particiones\n"
		       "  DISCOS [LISTA]\n"
		       "  DISCOS CREAR disco [MB|TODO] [/FAT32|/EXFAT|/NADA] [/ETIQUETA:X]\n"
		       "  DISCOS FORMATEAR parte [/FAT32|/EXFAT] [/ETIQUETA:X] [/SI:parte]\n"
		       "  DISCOS BORRAR parte [/SI:parte]\n"
		       "  DISCOS ACTIVA parte\n"
		       "  DISCOS TABLA disco GPT|MBR [/FAT32|/EXFAT] [/ETIQUETA:X] [/SI:disco]\n"
		       "Lo que borra pide escribir su nombre. Hace falta el modo administrador (ADMIN DISCOS ...).\n");
		return 0;
	}
	k = a1 ? busca_ficha(a1) : -1;
	if (!strcasecmp(o, "PRUEBA") && k >= 0)
		return prueba(k, a2 && !strcasecmp(a2, "SINSOLTAR"));
	if (k < 0) {
		printf("DISCOS: no hay «%s» (DISCOS LISTA los dice)\n", a1 ? a1 : "");
		return 1;
	}
	msj[0] = 0;
	if (!strcasecmp(o, "CREAR")) {
		op_trozo t[OP_TROZOS];
		int m = op_mapa(&L, k, t, OP_TROZOS), j, mejor = -1;
		uint64_t n;

		for (j = 0; j < m; j++)
			if (t[j].parte == -1 && !t[j].extendida && (mejor < 0 || t[j].n > t[mejor].n))
				mejor = j;
		if (mejor < 0) {
			printf("DISCOS: %s no tiene espacio sin usar%s\n", L.f[k].nombre, L.f[k].tabla == 1 || L.f[k].tabla == 2 ? "" : " (ni tabla: DISCOS TABLA)");
			return 1;
		}
		todo = !a2 || !strcasecmp(a2, "TODO");
		n = todo ? t[mejor].n : (uint64_t)strtoull(a2, NULL, 10) * 2048;
		if (n > t[mejor].n)
			n = t[mejor].n;
		if (fs < 0)
			fs = op_fs_para(n);
		r = op_crear(&L, k, t[mejor].ini, n, fs, et, msj, sizeof msj);
	} else if (!strcasecmp(o, "FORMATEAR")) {
		char q[200], tam[32];

		if (fs < 0 || fs == FMT_NADA)
			fs = op_fs_para(L.f[k].sectores);
		op_tam(L.f[k].sectores, L.f[k].sector, tam, sizeof tam);
		snprintf(q, sizeof q, "Se borrará todo lo que hay en %s (%s%s%s, %s).", L.f[k].nombre, L.f[k].fs[0] ? L.f[k].fs : "sin formato",
			L.f[k].etiqueta[0] ? " " : "", L.f[k].etiqueta, tam);
		if (!confirma(L.f[k].nombre, si, q))
			return 1;
		r = op_formatear(&L, k, fs, et, msj, sizeof msj);
	} else if (!strcasecmp(o, "BORRAR")) {
		char q[200];

		snprintf(q, sizeof q, "Se borrará la partición %s y todo lo que tiene.", L.f[k].nombre);
		if (!confirma(L.f[k].nombre, si, q))
			return 1;
		r = op_borrar(&L, k, msj, sizeof msj);
	} else if (!strcasecmp(o, "ACTIVA")) {
		r = op_activa(&L, k, msj, sizeof msj);
	} else if (!strcasecmp(o, "TABLA")) {
		int gpt = !a2 || strcasecmp(a2, "MBR");
		char q[200];

		snprintf(q, sizeof q, "Se borrará todo lo que hay en el disco %s (una tabla %s nueva).", L.f[k].nombre, gpt ? "GPT" : "MBR");
		if (!confirma(L.f[k].nombre, si, q))
			return 1;
		if (fs < 0)
			fs = FMT_NADA;
		r = op_tabla_nueva(&L, k, gpt, fs, et, msj, sizeof msj);
	} else {
		printf("DISCOS: no sé «%s» (DISCOS /? para la ayuda)\n", o);
		return 2;
	}
	if (r) {
		printf("DISCOS: no se ha podido: %s\n", msj);
		return 1;
	}
	if (msj[0])
		printf("DISCOS: %s\n", msj);
	printf("DISCOS: hecho\n");
	op_lee(&L);
	lista_texto();
	return 0;
}

/* ================= la ventana ================= */
enum { B_CREAR = 1, B_FORMATEAR, B_BORRAR, B_ACTIVA, B_TABLA, B_ACTUALIZAR, B_ADMIN, B_TEMA, B_MENU };
static ui_boton barra[] = {
	{ B_CREAR, UB_BOTON, IC_NUEVO, "Crear una partición en el espacio sin usar (Intro)", 0, 0, 0, "", 0, 0, 0, 0, 0, "Crear…" },
	{ B_FORMATEAR, UB_BOTON, IC_BROCHA, "Dar formato a la partición elegida: se borra lo que tiene", 0, 0, 0, "", 0, 0, 0, 0, 0, "Formatear…" },
	{ B_BORRAR, UB_BOTON, IC_CORTAR, "Borrar la partición elegida (Supr)", 0, 0, 0, "", 0, 0, 0, 0, 0, "Borrar…" },
	{ B_ACTIVA, UB_BOTON, IC_NADA, "La partición de arrancar con la BIOS (solo en MBR)", 0, 0, 0, "", 0, 0, 0, 0, 0, "Hacer activa" },
	{ B_TABLA, UB_BOTON, IC_TABLA, "Una tabla de particiones nueva (se borra todo el disco)", 0, 0, 0, "", 0, 0, 0, 0, 0, "Tabla nueva…" },
	{ 0, UB_SEPARA, 0, NULL, 0, 0, 0, "", 0, 0, 0, 0, 0, NULL },
	{ B_ACTUALIZAR, UB_BOTON, IC_REHACER, "Mirar otra vez los discos (F5)", 0, 0, 0, "", 0, 0, 0, 0, 0, "Actualizar" },
	{ B_ADMIN, UB_BOTON, IC_NADA, "Abrir DISCOS en modo administrador (pide la contraseña)", 0, 0, 0, "", 0, 0, 0, 0, 0, "Como administrador…" },
	{ 0, UB_SEPARA, 0, NULL, 0, 0, 0, "", 0, 0, 0, 0, 0, NULL },
	{ B_TEMA, UB_BOTON, IC_TEMA, "Claro u oscuro", 0, 0, 0, "", 0, 0, 0, 0, 0, NULL },
	{ B_MENU, UB_MENU, IC_NADA, "Más: la letra, la ayuda", 0, 0, 0, "", 0, 0, 0, 0, 0, "Más" },
};
#define NB ((int)(sizeof barra / sizeof barra[0]))
#define ETQ_MENU 0x5101

static struct {
	int v;
	lienzo l;
	int disco;		/* la ficha del disco elegido */
	int trozo;		/* el trozo elegido de su mapa */
	op_trozo t[OP_TROZOS];
	int nt;
	int encima, pulsado;
	int sucio;
	char aviso[300];	/* lo último que ha pasado (la barra de estado) */
	int aviso_mal;
	ui_cuadro *cuadro;
	int que_cuadro;
	/* dónde está cada cosa (para el ratón) */
	int alto_barra;
	int dx[DK_MAX], dy[DK_MAX], dal[DK_MAX], dan;
	int mx[OP_TROZOS], man[OP_TROZOS], my, mal;
	int fy[OP_TROZOS], fal, fx, fan;
	int salir;
} W;

static int E(int p)
{
	return ui_esc(p);
}

static int es_sistema(const dk_ficha *d)
{
	return (d->marcas & (DM_ARRANQUE | DM_CASA | DM_SISTEMA)) != 0;
}

/* ---- los iconos de aquí (de una tinta, como los de iconos.c) ---- */
static void icono_disco(lienzo *l, const dk_ficha *d, int x, int y, int t, u32 c)
{
	int g = t / 12 > 1 ? t / 12 : 1;

	if (d->clase == DK_CLASE_USB) {
		/* la memoria: el cuerpo y el conector */
		lz_marco_grueso(l, x + t / 8, y + t * 3 / 8, t * 5 / 8, t * 3 / 8, g, c);
		lz_marco_grueso(l, x + t * 3 / 4, y + t * 7 / 16, t / 5, t / 4, g, c);
		lz_rect(l, x + t / 4, y + t / 2, t / 6, t / 10 + 1, c);
	} else if (d->clase == DK_CLASE_NVME) {
		/* la tarjeta M.2: alargada, con sus chips */
		int k;

		lz_marco_grueso(l, x + 1, y + t * 3 / 8, t - 2, t / 4, g, c);
		for (k = 0; k < 3; k++)
			lz_rect(l, x + t / 8 + k * t / 4, y + t * 7 / 16, t / 6, t / 8 + 1, c);
	} else {
		/* el disco: la caja y su plato */
		lz_marco_grueso(l, x + t / 8, y + t / 8, t * 3 / 4, t * 3 / 4, g, c);
		lz_circulo(l, (x + t / 2) * 16, (y + t / 2) * 16, (t / 4) * 16, c);
		lz_circulo(l, (x + t / 2) * 16, (y + t / 2) * 16, (t / 12 + 1) * 16, UI_BLANCO);
	}
}

static void icono_candado(lienzo *l, int x, int y, int t, u32 c)
{
	int g = t / 10 > 1 ? t / 10 : 1;

	lz_rect(l, x + t / 6, y + t / 2, t * 2 / 3, t / 2 - 1, c);
	lz_marco_grueso(l, x + t / 3, y + t / 8, t / 3, t / 2, g, c);
}

static void icono_archivo(lienzo *l, int x, int y, int t, int carpeta, u32 c)
{
	if (carpeta) {
		lz_rect(l, x, y + t / 4, t * 2 / 5, t / 8 + 1, c);
		lz_marco_grueso(l, x, y + t / 3, t, t * 7 / 12, 1, c);
	} else {
		lz_marco_grueso(l, x + t / 6, y + 1, t * 2 / 3, t - 2, 1, c);
		lz_raya_h(l, x + t / 3, y + t / 2, t / 3, c);
		lz_raya_h(l, x + t / 3, y + t * 2 / 3, t / 3, c);
	}
}

/* ---- lo que se ve ---- */
static const dk_ficha *disco_elegido(void)
{
	return op_es_disco(&L, W.disco) ? &L.f[W.disco] : NULL;
}

static const op_trozo *trozo_elegido(void)
{
	return W.trozo >= 0 && W.trozo < W.nt ? &W.t[W.trozo] : NULL;
}

/* la ficha del volumen elegido (una partición, o el disco sin tabla) o -1 */
static int volumen_elegido(void)
{
	const op_trozo *t = trozo_elegido();

	return t ? t->parte : -1;
}

static void pon_botones(void)
{
	const dk_ficha *d = disco_elegido();
	const op_trozo *t = trozo_elegido();
	int puede = d && !op_por_que_no(&L, W.disco), k;
	int vol = volumen_elegido();
	int parte = vol >= 0 && L.f[vol].clase == DK_CLASE_PARTE;

	for (k = 0; k < NB; k++)
		barra[k].apagado = 0;
	ui_boton_id(barra, NB, B_CREAR)->apagado = !(puede && t && t->parte == -1 && !t->extendida && (d->tabla == 1 || d->tabla == 2));
	ui_boton_id(barra, NB, B_FORMATEAR)->apagado = !(puede && vol >= 0);
	ui_boton_id(barra, NB, B_BORRAR)->apagado = !(puede && parte);
	ui_boton_id(barra, NB, B_ACTIVA)->apagado = !(puede && parte && d->tabla == 1);
	ui_boton_id(barra, NB, B_TABLA)->apagado = !puede;
	ui_boton_id(barra, NB, B_ADMIN)->apagado = dk_admin();
}

static void elige_disco(int i)
{
	if (!op_es_disco(&L, i))
		return;
	W.disco = i;
	W.nt = op_mapa(&L, i, W.t, OP_TROZOS);
	W.trozo = W.nt > 0 ? 0 : -1;
	/* (la primera partición, si hay; si no, lo primero) */
	{
		int k;

		for (k = 0; k < W.nt; k++)
			if (W.t[k].parte >= 0) {
				W.trozo = k;
				break;
			}
	}
	pon_botones();
	W.sucio = 1;
}

static void relee(const char *quedarse_con)
{
	char d[16] = "";
	uint64_t ini = 0;
	int i, k;

	if (disco_elegido())
		copia(d, L.f[W.disco].nombre, sizeof d);
	if (trozo_elegido())
		ini = W.t[W.trozo].ini;
	if (quedarse_con)
		copia(d, quedarse_con, sizeof d);
	op_lee(&L);
	W.disco = -1;
	for (i = 0; i < L.n; i++)
		if (op_es_disco(&L, i) && (W.disco < 0 || !strcmp(L.f[i].nombre, d)))
			W.disco = i;
	/* (sin uno elegido: el primero que se puede cambiar, si hay) */
	if (!d[0])
		for (i = 0; i < L.n; i++)
			if (op_es_disco(&L, i) && !es_sistema(&L.f[i])) {
				W.disco = i;
				break;
			}
	if (W.disco >= 0) {
		int antes = W.disco;

		elige_disco(antes);
		for (k = 0; k < W.nt; k++)
			if (W.t[k].ini <= ini && ini < W.t[k].ini + W.t[k].n)
				W.trozo = k;
	}
	pon_botones();
	W.sucio = 1;
}

static void texto_corto(lienzo *l, int x, int y, int an, const char *t, u32 c, int negrita)
{
	char b[200];
	int n;

	copia(b, t, sizeof b);
	n = (int)strlen(b);
	while (n > 0 && (negrita ? lz_ui_ancho_negrita(b) : lz_ui_ancho(b)) > an) {
		/* (de letra en letra de UTF-8, con «…») */
		n--;
		while (n > 0 && ((unsigned char)b[n] & 0xC0) == 0x80)
			n--;
		b[n] = 0;
		if (n > 0) {
			char c3[220];

			fmt(c3, sizeof c3, "%s…", b);
			if ((negrita ? lz_ui_ancho_negrita(c3) : lz_ui_ancho(c3)) <= an) {
				copia(b, c3, sizeof b);
				break;
			}
		}
	}
	if (negrita)
		lz_ui_negrita(l, x, y, b, c);
	else
		lz_ui(l, x, y, b, c);
}

static void describe_trozo(const op_trozo *t, char *d, int cabe, int largo_)
{
	char tam[32];

	op_tam(t->n, 512, tam, sizeof tam);
	if (t->parte < 0) {
		fmt(d, cabe, largo_ ? "Sin usar: %s" : "Sin usar", tam);
		return;
	}
	{
		const dk_ficha *p = &L.f[t->parte];
		const char *fs = p->fs[0] ? p->fs : "sin formato";

		if (largo_)
			fmt(d, cabe, "%s%s%s%s · %s", fs, p->etiqueta[0] ? " «" : "", p->etiqueta, p->etiqueta[0] ? "»" : "", tam);
		else
			fmt(d, cabe, "%s", fs);
	}
}

/* el mapa: cada trozo con un ancho a su tamaño (con un mínimo para leerlo) */
static void pinta_mapa(lienzo *l, int x, int y, int an, int al)
{
	uint64_t total = 0;
	int k, min = E(70), resto, libre_an, x0 = x, sel = W.trozo;
	int n_min = 0;

	W.my = y;
	W.mal = al;
	for (k = 0; k < W.nt; k++)
		total += W.t[k].n;
	if (!W.nt || !total) {
		lz_marco(l, x, y, an, al, UI_RAYA_FUERTE);
		lz_ui(l, x + E(10), y + al / 2 + lz_ui_base() / 2, "Este disco no tiene nada que enseñar.", UI_TINTA_GRIS);
		return;
	}
	/* (los pequeños, con el mínimo; el resto, a su tamaño) */
	for (k = 0; k < W.nt; k++)
		if ((uint64_t)an * W.t[k].n / total < (uint64_t)min)
			n_min++;
	libre_an = an - n_min * min - (W.nt - 1) * E(4);
	if (libre_an < W.nt)
		libre_an = W.nt;
	resto = 0;
	{
		uint64_t grandes = 0;

		for (k = 0; k < W.nt; k++)
			if ((uint64_t)an * W.t[k].n / total >= (uint64_t)min)
				grandes += W.t[k].n;
		for (k = 0; k < W.nt; k++) {
			int w = (uint64_t)an * W.t[k].n / total < (uint64_t)min ? min : (int)(grandes ? (uint64_t)libre_an * W.t[k].n / grandes : (uint64_t)min);

			if (w < E(30))
				w = E(30);
			W.mx[k] = x0;
			W.man[k] = w;
			x0 += w + E(4);
		}
		/* (lo que sobra o falta, al último) */
		resto = x + an - (W.mx[W.nt - 1] + W.man[W.nt - 1]);
		W.man[W.nt - 1] += resto;
		if (W.man[W.nt - 1] < E(30))
			W.man[W.nt - 1] = E(30);
	}
	for (k = 0; k < W.nt; k++) {
		const op_trozo *t = &W.t[k];
		int sx = W.mx[k], sw = W.man[k], ty = y + E(8) + lz_ui_base(), r;
		char a[96], b[96];

		if (t->parte < 0) {
			/* sin usar: rayado (la forma; no solo el color) */
			lz_rect(l, sx, y, sw, al, UI_BLANCO);
			lz_recorte(l, sx, y, sw, al);
			for (r = -al; r < sw; r += E(9))
				lz_linea(l, (sx + r) * 16, (y + al) * 16, (sx + r + al) * 16, y * 16, 16, ui_mezcla(UI_BLANCO, UI_RAYA_FUERTE, 110));
			lz_sin_recorte(l);
			lz_marco(l, sx, y, sw, al, UI_RAYA_FUERTE);
			op_tam(t->n, 512, b, sizeof b);
			if (sw > E(40)) {
				lz_rect(l, sx + E(4), y + E(5), sw - E(8), lz_ui_alto() * 2 + E(4), UI_BLANCO);
				texto_corto(l, sx + E(8), ty, sw - E(14), t->extendida ? "Extendida" : "Sin usar", UI_TINTA, 1);
				texto_corto(l, sx + E(8), ty + lz_ui_alto(), sw - E(14), b, UI_TINTA, 0);
			}
		} else {
			const dk_ficha *p = &L.f[t->parte];
			u32 fondo = ui_mezcla(UI_BLANCO, UI_ACENTO, ui_t->oscuro ? 70 : 38);

			lz_rect(l, sx, y, sw, al, fondo);
			lz_marco(l, sx, y, sw, al, UI_RAYA_FUERTE);
			/* lo usado: una barra abajo (llena hasta lo usado) */
			if (p->fs[0] && p->cumulos && p->libres != 0xFFFFFFFF && p->libres <= p->cumulos) {
				int ua = (int)((uint64_t)(sw - E(10)) * (p->cumulos - p->libres) / p->cumulos);

				lz_rect(l, sx + E(5), y + al - E(12), sw - E(10), E(7), UI_BLANCO);
				lz_marco(l, sx + E(5), y + al - E(12), sw - E(10), E(7), UI_RAYA_FUERTE);
				lz_rect(l, sx + E(5), y + al - E(12), ua, E(7), UI_TINTA);
			}
			fmt(a, sizeof a, "%s", t->parte == W.disco ? "(entero)" : p->nombre + strlen(L.f[W.disco].nombre));
			{
				char tam[32];

				describe_trozo(t, b, sizeof b, 0);
				op_tam(t->n, 512, tam, sizeof tam);
				anade(b, " · ", sizeof b);
				anade(b, tam, sizeof b);
			}
			if (es_sistema(&L.f[W.disco]))
				icono_candado(l, sx + sw - E(20), y + E(6), E(14), UI_TINTA);
			texto_corto(l, sx + E(7), ty, sw - E(14) - (es_sistema(&L.f[W.disco]) ? E(18) : 0), a, UI_TINTA, 1);
			texto_corto(l, sx + E(7), ty + lz_ui_alto(), sw - E(14), b, UI_TINTA, 0);
		}
	}
	/* lo elegido: borde grueso y una marca debajo (la forma) */
	if (sel >= 0 && sel < W.nt) {
		int sx = W.mx[sel], sw = W.man[sel], xy[6];

		lz_marco_grueso(l, sx - E(2), y - E(2), sw + E(4), al + E(4), E(3), UI_ACENTO);
		xy[0] = (sx + sw / 2 - E(8)) * 16;
		xy[1] = (y + al + E(4)) * 16;
		xy[2] = (sx + sw / 2 + E(8)) * 16;
		xy[3] = (y + al + E(4)) * 16;
		xy[4] = (sx + sw / 2) * 16;
		xy[5] = (y + al - E(4)) * 16;
		lz_poligono(l, xy, 3, UI_ACENTO);
	}
}

static void pinta_discos(lienzo *l, int x, int y, int an, int al)
{
	int i, n = 0, fila = lz_ui_alto() * 2 + E(18);

	lz_rect(l, x, y, an, al, UI_FONDO);
	lz_raya_v(l, x + an - 1, y, al, UI_RAYA);
	lz_ui_negrita(l, x + E(14), y + E(12) + lz_ui_base(), "Discos", UI_TINTA);
	y += lz_ui_alto() + E(20);
	W.dan = an;
	for (i = 0; i < L.n; i++) {
		const dk_ficha *d = &L.f[i];
		char t[96], tam[32];
		int sel = i == W.disco, ty;

		W.dal[i] = 0;
		if (!op_es_disco(&L, i))
			continue;
		W.dx[i] = x;
		W.dy[i] = y;
		W.dal[i] = fila;
		if (sel) {
			lz_rect(l, x + E(6), y, an - E(12), fila, UI_PULSADO);
			lz_rect(l, x + E(6), y, E(4), fila, UI_ACENTO);	/* (la raya: lo elegido, por la forma) */
		}
		icono_disco(l, d, x + E(16), y + (fila - E(28)) / 2, E(28), UI_TINTA);
		ty = y + E(8) + lz_ui_base();
		fmt(t, sizeof t, "%s (%s)", op_clase(d), d->nombre);
		texto_corto(l, x + E(52), ty, an - E(60), t, UI_TINTA, sel);
		op_tam(d->sectores, d->sector, tam, sizeof tam);
		if (es_sistema(d)) {
			fmt(t, sizeof t, "%s · el del sistema", tam);
			icono_candado(l, x + an - E(30), y + E(6), E(18), UI_TINTA);
		} else {
			fmt(t, sizeof t, "%s · %s", tam, d->modelo);
		}
		texto_corto(l, x + E(52), ty + lz_ui_alto(), an - E(60), t, UI_TINTA_GRIS, 0);
		y += fila + E(4);
		n++;
	}
	if (!n)
		lz_ui(l, x + E(14), y + lz_ui_base(), "No hay discos.", UI_TINTA_GRIS);
}

static const char *COLS[] = { "Partición", "Formato", "Etiqueta", "Tamaño", "Libre", "Dónde se ve" };

static void pinta_tabla(lienzo *l, int x, int y, int an, int al)
{
	int fila = lz_ui_alto() + E(10), k, c, cx[7];
	int prop[6] = { 15, 20, 18, 14, 14, 19 };

	W.fx = x;
	W.fan = an;
	W.fal = fila;
	cx[0] = x;
	for (c = 0; c < 6; c++)
		cx[c + 1] = cx[c] + an * prop[c] / 100;
	for (c = 0; c < 6; c++)
		lz_ui_negrita(l, cx[c] + E(8), y + E(4) + lz_ui_base(), COLS[c], UI_TINTA);
	y += fila;
	lz_raya_h(l, x, y - E(3), an, UI_RAYA_FUERTE);
	for (k = 0; k < W.nt && y + fila <= W.my + 100000; k++) {
		const op_trozo *t = &W.t[k];
		char v[6][96];
		int sel = k == W.trozo;

		W.fy[k] = y;
		if (y + fila > l->al)
			break;
		memset(v, 0, sizeof v);
		op_tam(t->n, 512, v[3], sizeof v[3]);
		if (t->parte < 0) {
			copia(v[0], t->extendida ? "(extendida)" : "(sin usar)", sizeof v[0]);
			copia(v[1], "—", sizeof v[1]);
		} else {
			const dk_ficha *p = &L.f[t->parte];

			copia(v[0], p->nombre, sizeof v[0]);
			copia(v[1], p->fs[0] ? p->fs : (p->clase == DK_CLASE_PARTE ? p->modelo : "sin formato"), sizeof v[1]);
			copia(v[2], p->etiqueta, sizeof v[2]);
			if (p->fs[0] && p->libres != 0xFFFFFFFF && p->cumulos)
				op_tam(p->libres * p->oct_cum / 512, 512, v[4], sizeof v[4]);
			else
				copia(v[4], p->fs[0] ? "no se sabe" : "—", sizeof v[4]);
			if (p->ruta[0])
				fmt(v[5], sizeof v[5], "%s%s", p->ruta, p->solo_leer ? " (solo leer)" : "");
			else
				copia(v[5], "no se ve", sizeof v[5]);
			if (L.f[W.disco].tabla == 1 && p->clase == DK_CLASE_PARTE) {
				/* (la activa, en MBR: no la da la ficha; se dice en el detalle) */
			}
		}
		if (sel) {
			lz_rect(l, x, y, an, fila, UI_PULSADO);
			lz_rect(l, x, y, E(4), fila, UI_ACENTO);
		}
		for (c = 0; c < 6; c++)
			texto_corto(l, cx[c] + E(8), y + E(5) + lz_ui_base(), cx[c + 1] - cx[c] - E(12), v[c], t->parte < 0 ? UI_TINTA_GRIS : UI_TINTA, sel && c == 0);
		y += fila;
		lz_raya_h(l, x, y - 1, an, UI_RAYA);
	}
	for (; k < W.nt; k++)
		W.fy[k] = -1000;
}

/* lo de abajo: lo que hay en lo elegido */
static void pinta_detalle(lienzo *l, int x, int y, int an, int al)
{
	const op_trozo *t = trozo_elegido();
	char a[200], b[64], c2[64];
	int ty = y + E(10) + lz_ui_base(), alto = lz_ui_alto() + E(4);

	lz_redondeado(l, x, y, an, al, E(6), UI_FONDO);
	lz_marco_redondeado(l, x, y, an, al, E(6), UI_RAYA);
	if (!t) {
		lz_ui(l, x + E(14), ty, "Elija un disco a la izquierda.", UI_TINTA_GRIS);
		return;
	}
	if (t->parte < 0) {
		op_tam(t->n, 512, b, sizeof b);
		fmt(a, sizeof a, "Espacio sin usar: %s", b);
		lz_ui_negrita(l, x + E(14), ty, a, UI_TINTA);
		ty += alto;
		if (t->extendida)
			lz_ui(l, x + E(14), ty, "Está dentro de la partición extendida (MBR): aquí no se crean primarias.", UI_TINTA);
		else if (L.f[W.disco].tabla != 1 && L.f[W.disco].tabla != 2)
			lz_ui(l, x + E(14), ty, "El disco no tiene tabla de particiones: «Tabla nueva…» pone una (y puede hacer una partición con todo).", UI_TINTA);
		else
			lz_ui(l, x + E(14), ty, "«Crear…» hace una partición aquí (y le da formato).", UI_TINTA);
		return;
	}
	{
		const dk_ficha *p = &L.f[t->parte];
		const char *car = dk_carpeta(p);
		uint64_t tot = p->cumulos * p->oct_cum, lib = p->libres * p->oct_cum;

		op_tam(t->n, 512, b, sizeof b);
		fmt(a, sizeof a, "%s · %s%s%s%s · %s", p->nombre, p->fs[0] ? p->fs : "sin formato", p->etiqueta[0] ? " «" : "", p->etiqueta,
			p->etiqueta[0] ? "»" : "", b);
		texto_corto(l, x + E(14), ty, an - E(28), a, UI_TINTA, 1);
		ty += alto;
		if (!p->fs[0]) {
			lz_ui(l, x + E(14), ty, p->clase == DK_CLASE_PARTE ? "No tiene un sistema de archivos que Hispa-64 sepa leer." : "", UI_TINTA);
			ty += alto;
			if (p->clase == DK_CLASE_PARTE) {
				fmt(a, sizeof a, "Lo que dice su tabla: %s", p->modelo);
				lz_ui(l, x + E(14), ty, a, UI_TINTA_GRIS);
			}
			return;
		}
		/* lo usado: la barra (llena = usado) y en letras */
		if (p->libres != 0xFFFFFFFF && p->cumulos && p->libres <= p->cumulos) {
			int ba = an - E(28), ua = (int)((uint64_t)ba * (p->cumulos - p->libres) / p->cumulos);

			lz_rect(l, x + E(14), ty - lz_ui_base() + E(2), ba, E(12), UI_BLANCO);
			lz_rect(l, x + E(14), ty - lz_ui_base() + E(2), ua, E(12), UI_TINTA);
			lz_marco(l, x + E(14), ty - lz_ui_base() + E(2), ba, E(12), UI_RAYA_FUERTE);
			ty += E(18);
			op_tam((tot - lib) / 512, 512, b, sizeof b);
			op_tam(tot / 512, 512, c2, sizeof c2);
			fmt(a, sizeof a, "%s usados de %s (%d %%)", b, c2, (int)((tot - lib) * 100 / (tot ? tot : 1)));
			lz_ui(l, x + E(14), ty, a, UI_TINTA);
			ty += alto;
		}
		if (p->solo_leer) {
			fmt(a, sizeof a, "De solo leer%s%s.", p->motivo[0] ? ": " : "", p->motivo);
			icono_candado(l, x + E(14), ty - lz_ui_base(), E(14), UI_TINTA);
			lz_ui(l, x + E(34), ty, a, UI_TINTA);
			ty += alto;
		}
		/* lo que hay dentro (lo primero) */
		if (car) {
			void *cd = so_abre_carpeta(car);
			so_entrada e;
			int n = 0, cabe = (y + al - ty - E(8)) / alto, col = 0, colan = (an - E(28)) / 2, cy = ty;

			if (cabe < 1)
				return;
			fmt(a, sizeof a, "Lo que hay en %s:", car);
			lz_ui_negrita(l, x + E(14), ty, a, UI_TINTA);
			cy = ty + alto;
			cabe--;
			if (!cd) {
				lz_ui(l, x + E(14), cy, "(no se puede mirar)", UI_TINTA_GRIS);
				return;
			}
			while (so_lee_carpeta(cd, &e)) {
				if (!strcmp(e.nombre, ".") || !strcmp(e.nombre, ".."))
					continue;
				if (n < cabe * 2 - 1) {
					int xx = x + E(14) + col * colan, yy = cy + (n % cabe) * alto;

					if (n > 0 && n % cabe == 0)
						col++, xx = x + E(14) + col * colan;
					icono_archivo(l, xx, yy - lz_ui_base(), E(14), e.carpeta, UI_TINTA);
					if (e.carpeta)
						fmt(a, sizeof a, "%s", e.nombre);
					else {
						if (e.tamano < 1024)
							fmt(b, sizeof b, "%u octetos", (unsigned)e.tamano);
						else
							op_tam(e.tamano / 512, 512, b, sizeof b);
						fmt(a, sizeof a, "%s  (%s)", e.nombre, b);
					}
					texto_corto(l, xx + E(20), yy, colan - E(26), a, UI_TINTA, 0);
				}
				n++;
			}
			so_cierra_carpeta(cd);
			if (n == 0)
				lz_ui(l, x + E(14), cy, "(vacía)", UI_TINTA_GRIS);
			else if (n > cabe * 2 - 1) {
				fmt(a, sizeof a, "y %d más", n - (cabe * 2 - 1));
				lz_ui(l, x + E(14) + colan, cy + (cabe - 1) * alto, a, UI_TINTA_GRIS);
			}
		}
	}
}

static void pinta(void)
{
	lienzo *l = &W.l;
	const dk_ficha *d = disco_elegido();
	int y, x, an, izq = E(270), pie = ui_alto_estado();
	char t[300], tam[32];

	lz_sin_recorte(l);
	lz_rect(l, 0, 0, l->an, l->al, UI_BLANCO);
	W.alto_barra = ui_barra(l, 0, 0, l->an, barra, NB, W.encima, W.pulsado);
	y = W.alto_barra;
	pinta_discos(l, 0, y, izq, l->al - y - pie);
	x = izq + E(18);
	an = l->an - x - E(18);
	y += E(16);
	if (d) {
		const char *no = op_por_que_no(&L, W.disco);

		op_tam(d->sectores, d->sector, tam, sizeof tam);
		fmt(t, sizeof t, "%s «%s» (%s)", op_clase(d), d->modelo, d->nombre);
		texto_corto(l, x, y + lz_ui_base(), an, t, UI_TINTA, 1);
		y += lz_ui_alto() + E(2);
		fmt(t, sizeof t, "%s · %s", tam, op_tabla((int)d->tabla));
		lz_ui(l, x, y + lz_ui_base(), t, UI_TINTA_GRIS);
		y += lz_ui_alto() + E(10);
		if (no) {
			int h = lz_ui_alto() + E(14);

			lz_redondeado(l, x, y, an, h, E(5), ui_mezcla(UI_BLANCO, UI_AVISO, 40));
			lz_marco_redondeado(l, x, y, an, h, E(5), UI_RAYA_FUERTE);
			icono_candado(l, x + E(10), y + (h - E(16)) / 2, E(16), UI_TINTA);
			texto_corto(l, x + E(34), y + (h - lz_ui_alto()) / 2 + lz_ui_base(), an - E(44), no, UI_TINTA, 0);
			y += h + E(10);
		}
		pinta_mapa(l, x, y, an, E(80));
		y += E(80) + E(18);
		{
			int filas = W.nt < 6 ? W.nt : 6, alto_t = (lz_ui_alto() + E(10)) * (filas + 1) + E(4);

			pinta_tabla(l, x, y, an, alto_t);
			y += alto_t + E(10);
		}
		if (l->al - pie - E(12) - y > lz_ui_alto() * 3)
			pinta_detalle(l, x, y, an, l->al - pie - E(12) - y);
	} else {
		lz_ui(l, x, y + lz_ui_base(), "No hay discos que enseñar.", UI_TINTA_GRIS);
	}
	/* la barra de estado: lo último que ha pasado | el modo */
	fmt(t, sizeof t, "%s%s|%s", W.aviso_mal ? "⚠ " : "", W.aviso[0] ? W.aviso : "Elija un disco y una partición.", dk_admin() ? "Modo administrador" : "Solo mirar");
	ui_estado(l, 0, l->al - pie, l->an, t);
	if (W.cuadro)
		ui_cuadro_pinta(l, W.cuadro);
	so_mapa(W.v, 0, 0, l->an, l->al, l->p, l->paso);
	W.sucio = 0;
}

/* ---- los cuadros ---- */
enum { C_NADA, C_CREAR, C_FORMATEAR, C_BORRAR, C_TABLA, C_ACTIVA, C_AVISO, C_AYUDA };
enum { K_OK = 1, K_CANCELA, K_TAM, K_FS, K_ETQ, K_NOMBRE, K_GPT, K_MBR, K_CON_PARTE, K_ROT };
static ui_control CC[16];
static ui_cuadro Q;
static char nombre_pedido[16];
static char rot[4][200];

static ui_control *control(int tipo, int id, int x, int y, int an, const char *r)
{
	ui_control *c = &CC[Q.n++];

	memset(c, 0, sizeof *c);
	c->tipo = tipo;
	c->id = id;
	c->x = x;
	c->y = y;
	c->an = an;
	c->rotulo = r;
	return c;
}

static void abre_cuadro(int que, const char *titulo, int an)
{
	memset(&Q, 0, sizeof Q);
	Q.titulo = titulo;
	Q.an = an;
	Q.c = CC;
	Q.foco = -1;
	Q.menu_de = -1;
	Q.cerrado = 0;
	W.que_cuadro = que;
	W.cuadro = &Q;
	W.sucio = 1;
}

static void botones_cuadro(int y, const char *ok)
{
	int a = E(120);

	if (lz_ui_ancho_negrita(ok) + E(32) > a)
		a = lz_ui_ancho_negrita(ok) + E(32);
	control(UC_BOTON, K_OK, Q.an - 2 * a - E(28), y, a, ok)->principal = 1;
	control(UC_BOTON, K_CANCELA, Q.an - a - E(16), y, a, "Cancelar")->cancela = 1;
	Q.al = y + ui_alto_control() + E(14);
}

/* lo de escribir el nombre: el botón, apagado hasta que esté */
static void mira_nombre(void)
{
	ui_control *n = ui_control_id(&Q, K_NOMBRE), *ok = ui_control_id(&Q, K_OK);

	if (n && ok)
		ok->apagado = strcasecmp(n->valor, nombre_pedido) != 0;
}

static void aviso(const char *titulo, const char *t, int mal)
{
	copia(W.aviso, t, sizeof W.aviso);
	W.aviso_mal = mal;
	abre_cuadro(C_AVISO, titulo, E(520));
	copia(rot[0], t, sizeof rot[0]);
	control(UC_ROTULO, K_ROT, E(16), E(16), Q.an - E(32), rot[0]);
	control(UC_BOTON, K_OK, Q.an - E(136), E(16) + 2 * lz_ui_alto(), E(120), "Aceptar")->principal = 1;
	Q.al = E(16) + 2 * lz_ui_alto() + ui_alto_control() + E(14);
	Q.foco = 1;
}

static const char *FS_OPCIONES = "FAT32 (lo lee todo: Windows, Mac, teles)|exFAT (archivos de más de 4 GB)|Sin formato";

static int fs_de(int elegida)
{
	return elegida == 0 ? FMT_FAT32 : elegida == 1 ? FMT_EXFAT : FMT_NADA;
}

static void cuadro_crear(void)
{
	const op_trozo *t = trozo_elegido();
	char tam[32];
	int y = E(14), ca = E(150), x2 = E(170), h = ui_alto_control() + E(8);
	ui_control *c;

	if (!t || t->parte >= 0)
		return;
	abre_cuadro(C_CREAR, "Crear una partición", E(560));
	op_tam(t->n, 512, tam, sizeof tam);
	fmt(rot[0], sizeof rot[0], "En el espacio sin usar de %s (%s).", L.f[W.disco].nombre, tam);
	control(UC_ROTULO, K_ROT, E(16), y, Q.an - E(32), rot[0]);
	y += h;
	control(UC_ROTULO, 0, E(16), y, ca, "&Tamaño:");
	c = control(UC_NUMERO, K_TAM, x2, y, E(160), NULL);
	c->min = 10;
	c->max = (int)(t->n / 2048 > 200000000 ? 200000000 : t->n / 2048) * 10;
	c->paso = 1000;
	c->decimales = 0;
	c->unidad = "MB";
	ui_pon_numero(c, c->max);
	y += h;
	control(UC_ROTULO, 0, E(16), y, ca, "&Formato:");
	c = control(UC_DESPLEGABLE, K_FS, x2, y, Q.an - x2 - E(16), NULL);
	c->opciones = FS_OPCIONES;
	c->elegida = op_fs_para(t->n) == FMT_FAT32 ? 0 : 1;
	y += h;
	control(UC_ROTULO, 0, E(16), y, ca, "&Etiqueta:");
	c = control(UC_CAMPO, K_ETQ, x2, y, E(220), NULL);
	copia(c->valor, "DATOS", sizeof c->valor);
	c->cursor = c->ancla = 5;
	y += h + E(6);
	botones_cuadro(y, "Crear");
	Q.foco = 2;
}

static void cuadro_formatear(void)
{
	int v = volumen_elegido(), y = E(14), ca = E(150), x2 = E(170), h = ui_alto_control() + E(8);
	const dk_ficha *p;
	char tam[32];
	ui_control *c;

	if (v < 0)
		return;
	p = &L.f[v];
	abre_cuadro(C_FORMATEAR, "Formatear", E(560));
	op_tam(p->sectores, p->sector, tam, sizeof tam);
	fmt(rot[0], sizeof rot[0], "Se borrará todo lo que hay en %s (%s%s%s%s, %s).", p->nombre, p->fs[0] ? p->fs : "sin formato",
		p->etiqueta[0] ? " «" : "", p->etiqueta, p->etiqueta[0] ? "»" : "", tam);
	control(UC_ROTULO, K_ROT, E(16), y, Q.an - E(32), rot[0]);
	y += h;
	control(UC_ROTULO, 0, E(16), y, ca, "&Formato:");
	c = control(UC_DESPLEGABLE, K_FS, x2, y, Q.an - x2 - E(16), NULL);
	c->opciones = "FAT32 (lo lee todo: Windows, Mac, teles)|exFAT (archivos de más de 4 GB)";
	c->elegida = op_fs_para(p->sectores) == FMT_FAT32 ? 0 : 1;
	y += h;
	control(UC_ROTULO, 0, E(16), y, ca, "&Etiqueta:");
	c = control(UC_CAMPO, K_ETQ, x2, y, E(220), NULL);
	copia(c->valor, p->etiqueta[0] ? p->etiqueta : "DATOS", sizeof c->valor);
	c->cursor = c->ancla = (int)utf8_cuenta(c->valor, largo(c->valor));
	y += h;
	copia(nombre_pedido, p->nombre, sizeof nombre_pedido);
	fmt(rot[1], sizeof rot[1], "Para seguir, escriba %s:", p->nombre);
	control(UC_ROTULO, 0, E(16), y, x2 + E(60), rot[1]);
	control(UC_CAMPO, K_NOMBRE, x2 + E(80), y, E(140), NULL);
	y += h + E(6);
	botones_cuadro(y, "Formatear");
	Q.foco = (int)(ui_control_id(&Q, K_NOMBRE) - CC);
	mira_nombre();
}

static void cuadro_borrar(void)
{
	int v = volumen_elegido(), y = E(14), h = ui_alto_control() + E(8), x2 = E(250);
	const dk_ficha *p;

	if (v < 0 || L.f[v].clase != DK_CLASE_PARTE)
		return;
	p = &L.f[v];
	abre_cuadro(C_BORRAR, "Borrar una partición", E(560));
	fmt(rot[0], sizeof rot[0], "Se borrará la partición %s (%s%s%s) y todo lo que tiene.", p->nombre, p->fs[0] ? p->fs : "sin formato",
		p->etiqueta[0] ? ", " : "", p->etiqueta);
	control(UC_ROTULO, K_ROT, E(16), y, Q.an - E(32), rot[0]);
	y += h;
	copia(nombre_pedido, p->nombre, sizeof nombre_pedido);
	fmt(rot[1], sizeof rot[1], "Para seguir, escriba %s:", p->nombre);
	control(UC_ROTULO, 0, E(16), y, x2, rot[1]);
	control(UC_CAMPO, K_NOMBRE, x2 + E(10), y, E(140), NULL);
	y += h + E(6);
	botones_cuadro(y, "Borrar");
	Q.foco = 2;
	mira_nombre();
}

static void cuadro_tabla(void)
{
	const dk_ficha *d = disco_elegido();
	int y = E(14), h = ui_alto_control() + E(8), x2 = E(170), ca = E(150);
	ui_control *c;
	int partes = 0, i;

	if (!d)
		return;
	for (i = 0; i < L.n; i++)
		if (L.f[i].clase == DK_CLASE_PARTE && (int)L.f[i].padre == W.disco)
			partes++;
	abre_cuadro(C_TABLA, "Tabla de particiones nueva", E(600));
	if (partes || d->tabla == 3)
		fmt(rot[0], sizeof rot[0], "Se borrará todo el disco %s (%s).", d->nombre, d->tabla == 3 ? "su volumen" : partes == 1 ? "su partición" : "sus particiones");
	else
		fmt(rot[0], sizeof rot[0], "El disco %s queda con una tabla nueva.", d->nombre);
	control(UC_ROTULO, K_ROT, E(16), y, Q.an - E(32), rot[0]);
	y += h;
	c = control(UC_OPCION, K_GPT, E(16), y, Q.an - E(32), "&GPT: la de los equipos de hoy (y discos de más de 2 TB)");
	c->grupo = 1;
	c->marcado = 1;
	y += h - E(4);
	c = control(UC_OPCION, K_MBR, E(16), y, Q.an - E(32), "&MBR: para equipos viejos y algunas teles y radios");
	c->grupo = 1;
	y += h;
	c = control(UC_CASILLA, K_CON_PARTE, E(16), y, Q.an - E(32), "Hacer una &partición con todo el disco");
	c->marcado = 1;
	y += h;
	control(UC_ROTULO, 0, E(16), y, ca, "&Formato:");
	c = control(UC_DESPLEGABLE, K_FS, x2, y, Q.an - x2 - E(16), NULL);
	c->opciones = "FAT32 (lo lee todo: Windows, Mac, teles)|exFAT (archivos de más de 4 GB)";
	c->elegida = op_fs_para(d->sectores) == FMT_FAT32 ? 0 : 1;
	y += h;
	control(UC_ROTULO, 0, E(16), y, ca, "&Etiqueta:");
	c = control(UC_CAMPO, K_ETQ, x2, y, E(220), NULL);
	copia(c->valor, "DATOS", sizeof c->valor);
	c->cursor = c->ancla = 5;
	y += h;
	copia(nombre_pedido, d->nombre, sizeof nombre_pedido);
	fmt(rot[1], sizeof rot[1], "Para seguir, escriba %s:", d->nombre);
	control(UC_ROTULO, 0, E(16), y, x2 + E(60), rot[1]);
	control(UC_CAMPO, K_NOMBRE, x2 + E(80), y, E(140), NULL);
	y += h + E(6);
	botones_cuadro(y, "Poner la tabla");
	Q.foco = (int)(ui_control_id(&Q, K_NOMBRE) - CC);
	mira_nombre();
}

static void cuadro_activa(void)
{
	int v = volumen_elegido();

	if (v < 0)
		return;
	abre_cuadro(C_ACTIVA, "Hacer activa", E(520));
	fmt(rot[0], sizeof rot[0], "%s será la partición activa de %s (la que arranca la BIOS).", L.f[v].nombre, L.f[W.disco].nombre);
	control(UC_ROTULO, K_ROT, E(16), E(14), Q.an - E(32), rot[0]);
	botones_cuadro(E(14) + 2 * lz_ui_alto(), "Hacerla activa");
	Q.foco = 1;
}

static void cuadro_ayuda(void)
{
	int y = E(14), k;
	static const char *t[] = {
		"A la izquierda, los discos; a la derecha, el mapa del elegido:",
		"cada partición con lo que tiene; lo sin usar, rayado.",
		"Crear: una partición en lo sin usar, con su formato.",
		"Formatear: FAT32 (lo lee todo) o exFAT (archivos de más de 4 GB).",
		"Borrar y Tabla nueva piden escribir el nombre: no hay marcha atrás.",
		"El disco del sistema (con el candado) no se cambia nunca.",
		"Teclas: ↑ ↓ la partición, Re Pág y Av Pág el disco, F5 mirar otra vez,",
		"Intro crear o formatear, Supr borrar, Esc cerrar los cuadros.",
	};

	abre_cuadro(C_AYUDA, "Ayuda de Discos", E(600));
	for (k = 0; k < (int)(sizeof t / sizeof t[0]); k++) {
		control(UC_ROTULO, 0, E(16), y, Q.an - E(32), t[k]);
		y += lz_ui_alto() + E(4);
	}
	control(UC_BOTON, K_OK, Q.an - E(136), y + E(8), E(120), "Aceptar")->principal = 1;
	Q.al = y + E(8) + ui_alto_control() + E(14);
	Q.foco = Q.n - 1;
}

static void trabajando(const char *t)
{
	copia(W.aviso, t, sizeof W.aviso);
	W.aviso_mal = 0;
	W.cuadro = NULL;
	pinta();
}

/* el cuadro se ha cerrado: hacerlo */
static void cuadro_cerrado(void)
{
	int que = W.que_cuadro, ok = Q.cerrado == K_OK, r = 0;
	char msj[300], et[64];
	ui_control *c;
	int fs = FMT_FAT32;
	const char *dsc = disco_elegido() ? L.f[W.disco].nombre : "";
	char nombre[16];

	W.cuadro = NULL;
	W.que_cuadro = C_NADA;
	W.sucio = 1;
	if (!ok || que == C_AVISO || que == C_AYUDA)
		return;
	copia(nombre, dsc, sizeof nombre);
	msj[0] = 0;
	c = ui_control_id(&Q, K_ETQ);
	copia(et, c ? c->valor : "", sizeof et);
	c = ui_control_id(&Q, K_FS);
	if (c)
		fs = fs_de(c->elegida);
	switch (que) {
	case C_CREAR: {
		const op_trozo *t = trozo_elegido();
		uint64_t n = (uint64_t)(ui_numero(ui_control_id(&Q, K_TAM)) / 10) * 2048;

		if (!t)
			return;
		if (n > t->n)
			n = t->n;
		trabajando("Creando la partición…");
		dice("discos: crear en %s, %llu MB, %s", nombre, (unsigned long long)(n / 2048), fmt_nombre(fs));
		r = op_crear(&L, W.disco, t->ini, n, fs, et, msj, sizeof msj);
		break;
	}
	case C_FORMATEAR:
		trabajando("Formateando…");
		dice("discos: formatear %s, %s", L.f[volumen_elegido()].nombre, fmt_nombre(fs));
		r = op_formatear(&L, volumen_elegido(), fs, et, msj, sizeof msj);
		break;
	case C_BORRAR:
		trabajando("Borrando la partición…");
		dice("discos: borrar %s", L.f[volumen_elegido()].nombre);
		r = op_borrar(&L, volumen_elegido(), msj, sizeof msj);
		break;
	case C_ACTIVA:
		r = op_activa(&L, volumen_elegido(), msj, sizeof msj);
		break;
	case C_TABLA: {
		ui_control *g = ui_control_id(&Q, K_GPT), *p = ui_control_id(&Q, K_CON_PARTE);

		trabajando("Poniendo la tabla nueva…");
		dice("discos: tabla %s en %s%s", g && g->marcado ? "GPT" : "MBR", nombre, p && p->marcado ? ", con una partición" : "");
		r = op_tabla_nueva(&L, W.disco, g && g->marcado, p && p->marcado ? fs : FMT_NADA, et, msj, sizeof msj);
		break;
	}
	default:
		return;
	}
	relee(nombre);
	if (r) {
		dice("discos: no se ha podido: %s", msj);
		aviso("No se ha podido", msj, 1);
	} else {
		dice("discos: hecho%s%s", msj[0] ? ": " : "", msj);
		copia(W.aviso, msj[0] ? msj : "Hecho.", sizeof W.aviso);
		W.aviso_mal = 0;
	}
}

static void orden_boton(int id, int x, int y)
{
	switch (id) {
	case B_CREAR:
		cuadro_crear();
		break;
	case B_FORMATEAR:
		cuadro_formatear();
		break;
	case B_BORRAR:
		cuadro_borrar();
		break;
	case B_ACTIVA:
		cuadro_activa();
		break;
	case B_TABLA:
		cuadro_tabla();
		break;
	case B_ACTUALIZAR:
		relee(NULL);
		copia(W.aviso, "Mirados otra vez.", sizeof W.aviso);
		W.aviso_mal = 0;
		break;
	case B_ADMIN:
		dice("discos: como administrador (ADMIN --ventana DISCOS)");
		if (so_lanza("/ADMIN", "--ventana DISCOS") == 0)
			W.salir = 1;
		else
			aviso("No se ha podido", "No se ha podido abrir ADMIN.", 1);
		break;
	case B_TEMA:
		hoy_pon_tema(ui_t->oscuro ? TEMA_HOY_CLARO : TEMA_HOY_OSCURO);
		break;
	case B_MENU:
		so_menu(W.v, x, y, "Letra más grande (Ctrl++)|Letra más pequeña (Ctrl+-)|-|Ayuda (F1)|-|Cerrar", 0, ETQ_MENU);
		break;
	}
	pon_botones();
	W.sucio = 1;
}

static void letra(int mas)
{
	int t = hoy_letra_actual() + (mas ? 2 : -2);

	if (t < 12)
		t = 12;
	if (t > 28)
		t = 28;
	hoy_pon_letra(t);
	W.sucio = 1;
}

static void mueve_trozo(int d)
{
	if (W.nt <= 0)
		return;
	W.trozo += d;
	if (W.trozo < 0)
		W.trozo = 0;
	if (W.trozo >= W.nt)
		W.trozo = W.nt - 1;
	pon_botones();
	W.sucio = 1;
}

static void mueve_disco(int d)
{
	int i = W.disco;

	do
		i += d;
	while (i >= 0 && i < L.n && !op_es_disco(&L, i));
	if (op_es_disco(&L, i))
		elige_disco(i);
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;

	switch (t) {
	case SO_T_ARRIBA:
		mueve_trozo(-1);
		break;
	case SO_T_ABAJO:
		mueve_trozo(1);
		break;
	case SO_T_IZQUIERDA:
		mueve_trozo(-1);
		break;
	case SO_T_DERECHA:
		mueve_trozo(1);
		break;
	case SO_T_RE_PAG:
		mueve_disco(-1);
		break;
	case SO_T_AV_PAG:
		mueve_disco(1);
		break;
	case SO_T_F5:
		orden_boton(B_ACTUALIZAR, 0, 0);
		break;
	case SO_T_F1:
		cuadro_ayuda();
		break;
	case SO_T_SUPR:
		if (!ui_boton_id(barra, NB, B_BORRAR)->apagado)
			cuadro_borrar();
		break;
	case SO_INTRO:
		if (!ui_boton_id(barra, NB, B_CREAR)->apagado)
			cuadro_crear();
		else if (!ui_boton_id(barra, NB, B_FORMATEAR)->apagado)
			cuadro_formatear();
		break;
	case '+':
		if (s->mods & SO_CON_CONTROL)
			letra(1);
		break;
	case '-':
		if (s->mods & SO_CON_CONTROL)
			letra(0);
		break;
	case 17:	/* Ctrl+Q */
	case 23:	/* Ctrl+W */
		W.salir = 1;
		break;
	}
}

static void raton(const so_suceso *s)
{
	int k, flecha;

	if (s->clase == SO_MUEVE) {
		int e = s->y < W.alto_barra ? ui_boton_en(barra, NB, s->x, s->y, &flecha) : -1;

		if (e != W.encima) {
			W.encima = e;
			W.sucio = 1;
			if (e >= 0 && barra[e].ayuda) {
				copia(W.aviso, barra[e].ayuda, sizeof W.aviso);
				W.aviso_mal = 0;
			}
		}
		return;
	}
	if (s->clase == SO_RUEDA) {
		mueve_trozo(s->pasos > 0 ? -1 : 1);
		return;
	}
	if (s->clase == SO_SUBE) {
		if (W.pulsado >= 0) {
			int e = ui_boton_en(barra, NB, s->x, s->y, &flecha);

			if (e == W.pulsado && !barra[e].apagado)
				orden_boton(barra[e].id, barra[e].x, barra[e].y + barra[e].al);
			W.pulsado = -1;
			W.sucio = 1;
		}
		return;
	}
	if (s->clase != SO_BAJA)
		return;
	if (s->y < W.alto_barra) {
		W.pulsado = ui_boton_en(barra, NB, s->x, s->y, &flecha);
		if (W.pulsado >= 0 && barra[W.pulsado].apagado)
			W.pulsado = -1;
		W.sucio = 1;
		return;
	}
	/* un disco */
	for (k = 0; k < L.n; k++)
		if (W.dal[k] && s->x < W.dan && s->y >= W.dy[k] && s->y < W.dy[k] + W.dal[k]) {
			elige_disco(k);
			return;
		}
	/* un trozo del mapa */
	for (k = 0; k < W.nt; k++)
		if (s->y >= W.my && s->y < W.my + W.mal && s->x >= W.mx[k] && s->x < W.mx[k] + W.man[k]) {
			W.trozo = k;
			pon_botones();
			W.sucio = 1;
			if (s->veces == 2)
				tecla(&(so_suceso){ .clase = SO_TECLA, .tecla = SO_INTRO });
			return;
		}
	/* una fila de la lista */
	for (k = 0; k < W.nt; k++)
		if (W.fy[k] > -1000 && s->y >= W.fy[k] && s->y < W.fy[k] + W.fal && s->x >= W.fx && s->x < W.fx + W.fan) {
			W.trozo = k;
			pon_botones();
			W.sucio = 1;
			if (s->veces == 2)
				tecla(&(so_suceso){ .clase = SO_TECLA, .tecla = SO_INTRO });
			return;
		}
}

/* para las pruebas: dónde está cada cosa */
static void dice_sitios(void)
{
	char t[600] = "";
	int k;

	for (k = 0; k < NB; k++)
		if (barra[k].tipo != UB_SEPARA) {
			char u[48];

			fmt(u, sizeof u, " %d=%d,%d%s", barra[k].id, barra[k].x + barra[k].an / 2, barra[k].y + barra[k].al / 2, barra[k].apagado ? "(apagado)" : "");
			anade(t, u, sizeof t);
		}
	dice("discos: botones:%s", t);
	t[0] = 0;
	for (k = 0; k < W.nt; k++) {
		char u[64];

		fmt(u, sizeof u, " %s=%d,%d", W.t[k].parte >= 0 ? L.f[W.t[k].parte].nombre : "libre", W.mx[k] + W.man[k] / 2, W.my + W.mal / 2);
		anade(t, u, sizeof t);
	}
	dice("discos: mapa de %s:%s", disco_elegido() ? L.f[W.disco].nombre : "-", t);
	t[0] = 0;
	for (k = 0; k < L.n; k++)
		if (W.dal[k]) {
			char u[48];

			fmt(u, sizeof u, " %s=%d,%d", L.f[k].nombre, W.dan / 2, W.dy[k] + W.dal[k] / 2);
			anade(t, u, sizeof t);
		}
	dice("discos: discos:%s", t);
}

static int ventana(const char *args)
{
	int an, al, pan, pal;
	so_suceso s;
	char sitios[2000] = "", ahora[2000];

	hoy_inicia("discos");
	if (strstr(args, "--oscuro"))
		ui_tema_pon(TEMA_HOY_OSCURO);
	else if (strstr(args, "--claro"))
		ui_tema_pon(TEMA_HOY_CLARO);
	if (!ui_hoy())
		ui_tema_pon(TEMA_HOY_CLARO);
	disco_es = &dk_es;
	W.encima = W.pulsado = -1;
	W.disco = -1;
	relee(NULL);
	so_pantalla(&pan, &pal);
	an = E(1080);
	al = E(720);
	if (an > pan - 20)
		an = pan - 20;
	if (al > pal - 40)
		al = pal - 40;
	W.v = so_ventana("Discos", an, al);
	if (!W.v)
		return 1;
	if (!lz_nuevo(&W.l, an, al))
		return 1;
	so_centra(W.v);
	pon_botones();
	pinta();
	dice("discos: lista (%dx%d), tema %s, %d discos y particiones, %s", an, al, ui_t->oscuro ? "oscuro" : "claro", L.n, dk_admin() ? "administrador" : "solo mirar");
	while (!W.salir) {
		if (W.sucio)
			pinta();
		/* (para las pruebas: dónde están las cosas, si han cambiado) */
		fmt(ahora, sizeof ahora, "%d %d %d %d", W.disco, W.trozo, W.nt, W.alto_barra);
		if (strcmp(ahora, sitios)) {
			copia(sitios, ahora, sizeof sitios);
			dice_sitios();
		}
		if (!so_lee_suceso(W.v, &s, 1))
			continue;
		if (s.clase == SO_CERRAR) {
			if (W.cuadro) {
				W.cuadro = NULL;
				W.sucio = 1;
				continue;
			}
			break;
		}
		if (s.clase == SO_TAMANO) {
			lz_suelta(&W.l);
			if (!lz_nuevo(&W.l, s.x, s.y))
				return 1;
			W.sucio = 1;
			continue;
		}
		if (s.clase == SO_MENU && s.etiqueta == ETQ_MENU) {
			if (s.opcion == 0)
				letra(1);
			else if (s.opcion == 1)
				letra(0);
			else if (s.opcion == 3)
				cuadro_ayuda();
			else if (s.opcion == 5)
				W.salir = 1;
			W.sucio = 1;
			continue;
		}
		if (W.cuadro) {
			if (ui_cuadro_suceso(W.cuadro, W.v, &s))
				W.sucio = 1;
			if (W.que_cuadro == C_FORMATEAR || W.que_cuadro == C_BORRAR || W.que_cuadro == C_TABLA)
				mira_nombre();
			if (Q.cerrado)
				cuadro_cerrado();
			continue;
		}
		if (s.clase == SO_TECLA)
			tecla(&s);
		else
			raton(&s);
	}
	so_cierra_ventana(W.v);
	return 0;
}

int ofi_principal(const char *args)
{
	char *v[16], b[512], *p;
	int n = 0;

	copia(b, args ? args : "", sizeof b);
	v[n++] = "DISCOS";
	/* (los argumentos, como los junta la capa «so»: con comillas si llevan espacios) */
	for (p = b; *p && n < 15;) {
		while (*p == ' ')
			p++;
		if (!*p)
			break;
		if (*p == '"') {
			v[n++] = ++p;
			while (*p && *p != '"')
				p++;
		} else {
			v[n++] = p;
			while (*p && *p != ' ')
				p++;
		}
		if (*p)
			*p++ = 0;
	}
	v[n] = NULL;
	if (n == 1 || !strcmp(v[1], "--ventana") || !strcmp(v[1], "--oscuro") || !strcmp(v[1], "--claro"))
		return ventana(args ? args : "");
	return orden(n, v);
}
