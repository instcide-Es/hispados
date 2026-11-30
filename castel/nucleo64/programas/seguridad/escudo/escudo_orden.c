/* escudo_orden.c - ESCUDO, el antivirus de Hispa-64: la orden (y, con
 * --ventana, la ventana: ventana64.c).
 *
 *   ESCUDO RUTA...               revisa archivos y carpetas (se dice lo encontrado)
 *   ESCUDO --lista RUTA...       lo mismo, una línea por archivo
 *   ESCUDO --cuarentena RUTA...  revisa y pone en cuarentena lo encontrado
 *   ESCUDO --estado              las firmas, lo que hay en cuarentena, el servicio
 *   ESCUDO --actualiza [ORIGEN]  trae las firmas nuevas (de actualiza.hispados.es;
 *                                ORIGEN: otra URL o una carpeta con los paquetes)
 *   ESCUDO --en-cuarentena       lo que hay en la cuarentena (con su número)
 *   ESCUDO --restaura N          devuelve lo n.º N a su sitio (y queda permitido)
 *   ESCUDO --borra N             lo borra para siempre
 *   ESCUDO --ventana [RUTA]      la ventana (revisando RUTA, si se da)
 *   ESCUDO --ayuda
 * Códigos: 0 nada encontrado (o hecho), 1 encontrado algo, 2 algo ha fallado.
 * Lo que se dice va con su signo y su palabra ([OK], [!], [i]): nada solo
 * con el color.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "logica64.h"

int so_main(int argc, char **argv);	/* (el main de la capa so, con -Dmain=so_main) */

static void ayuda(void)
{
	printf("ESCUDO %s, el antivirus de Hispa-64 (con las firmas de ClamAV)\n"
	       "  ESCUDO RUTA...               revisa archivos y carpetas\n"
	       "  ESCUDO --lista RUTA...       lo mismo, una línea por archivo\n"
	       "  ESCUDO --cuarentena RUTA...  revisa y pone en cuarentena lo encontrado\n"
	       "  ESCUDO --estado              las firmas y la cuarentena\n"
	       "  ESCUDO --actualiza [ORIGEN]  trae las firmas nuevas\n"
	       "  ESCUDO --en-cuarentena       lo que hay en la cuarentena\n"
	       "  ESCUDO --restaura N          devuelve lo n.º N a su sitio\n"
	       "  ESCUDO --borra N             lo borra para siempre\n"
	       "  ESCUDO --ventana [RUTA]      la ventana\n"
	       "Da 0 si no encuentra nada, 1 si encuentra algo y 2 si algo falla.\n", ESCUDO64_VERSION);
}

static void lista_cuarentena(void)
{
	u32 i;
	lee_cuarentena();
	if (!n_cua) {
		printf("[i] La cuarentena está vacía.\n");
		return;
	}
	printf("[i] En la cuarentena (%u):\n", n_cua);
	for (i = 0; i < n_cua; i++)
		printf("  %u. %s: %s (%s, %llu octetos)\n", i + 1, cua[i].ruta, cua[i].nombre, cua[i].cuando,
		       (unsigned long long)cua[i].tam);
}

static int estado(void)
{
	char t[400], v[200];
	int nivel;
	carga_firmas();
	texto_estado(t, sizeof t, &nivel);
	printf("%s %s\n", nivel == 0 ? "[OK]" : nivel == 1 ? "[i]" : "[!]", t);
	if (versiones_firmas(v, sizeof v))
		printf("  paquetes de firmas: %s\n", v);
	printf("  firmas: %u por suma, %u del cuerpo, %u lógicas (%u limpias, %u que el motor no lleva); %u K en memoria\n",
	       inf.sumas, inf.cuerpo, inf.logicas, inf.limpias, inf.no_soportadas, inf.memoria_k);
	printf("  en: %s\n", dir_firmas);
	printf("  al momento: %s; antes de ejecutar: %s; dentro de los ZIP: %s; actualizar solas: %s\n",
	       op.al_momento ? "sí" : "no", op.antes_ejecutar ? "sí" : "no", op.zip ? "sí" : "no", op.actualizar_solo ? "sí" : "no");
	printf("  el servicio al momento: %s\n", access("/dev/escudo", F_OK) == 0 ? "con los avisos del núcleo (/dev/escudo)" :
	       "mirando las Descargas y las memorias USB cada poco");
	lista_cuarentena();
	return 0;
}

static int numero_de(const char *s)
{
	char *f;
	long n = strtol(s, &f, 10);
	return *f || n < 1 ? -1 : (int)n;
}

int main(int argc, char **argv)
{
	int i, k, hay = 0;
	escudo_prepara();
	lee_opciones();
	if (argc < 2) {
		ayuda();
		return 2;
	}
	if (!strcmp(argv[1], "--ventana") || !strcmp(argv[1], "-v"))
		return so_main(argc - 1, argv + 1);
	if (!strcmp(argv[1], "--ayuda") || !strcmp(argv[1], "-h") || !strcmp(argv[1], "--help")) {
		ayuda();
		return 0;
	}
	if (!strcmp(argv[1], "--estado"))
		return estado();
	if (!strcmp(argv[1], "--en-cuarentena")) {
		lista_cuarentena();
		return 0;
	}
	if (!strcmp(argv[1], "--actualiza")) {
		char d[400];
		int r = actualiza_firmas(argc > 2 ? argv[2] : 0, d, sizeof d);
		op.ultima_act = fecha_hoy();
		guarda_opciones();
		printf("%s ESCUDO: %s\n", r < 0 ? "[!]" : "[OK]", d);
		if (r >= 0) {
			char t[400];
			int nivel;
			escudo_prepara();	/* (puede que ahora estén en otra carpeta) */
			carga_firmas();
			texto_estado(t, sizeof t, &nivel);
			printf("%s %s\n", nivel == 0 ? "[OK]" : "[i]", t);
		}
		return r < 0 ? 2 : 0;
	}
	if (!strcmp(argv[1], "--restaura") || !strcmp(argv[1], "--borra")) {
		char donde[RUTA];
		int n = argc > 2 ? numero_de(argv[2]) : -1;
		lee_cuarentena();
		if (n < 1 || (u32)n > n_cua) {
			printf("[!] ESCUDO: no hay un n.º %s en la cuarentena (ESCUDO --en-cuarentena dice los que hay)\n", argc > 2 ? argv[2] : "");
			return 2;
		}
		if (argv[1][2] == 'r') {
			char nombre[MAX_NOMBRE_VIRUS];
			snprintf(nombre, sizeof nombre, "%s", cua[n - 1].nombre);
			if (restaura((u32)n - 1, donde)) {
				printf("[!] ESCUDO: no se ha podido devolver (¿sitio, permisos?)\n");
				return 2;
			}
			printf("[OK] Devuelto a %s. Lleva «%s»: queda permitido (Escudo no lo vuelve a quitar).\n", donde, nombre);
			return 0;
		}
		if (borra_de_cuarentena((u32)n - 1)) {
			printf("[!] ESCUDO: no se ha podido borrar\n");
			return 2;
		}
		printf("[OK] Borrado para siempre.\n");
		return 0;
	}
	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--lista"))
			lista_todo = 1;
		else if (!strcmp(argv[i], "--cuarentena"))
			poner_en_cuarentena = 1;
		else if (argv[i][0] == '-' && argv[i][1] == '-') {
			printf("[!] ESCUDO: no sé qué es «%s» (ESCUDO --ayuda)\n", argv[i]);
			return 2;
		}
	}
	revisa_empieza(argc > 2 ? "(varias)" : argv[1]);
	for (i = 1; i < argc; i++)
		if (argv[i][0] != '-' || argv[i][1] != '-') {
			hay = 1;
			snprintf(rev.raiz, RUTA, "%s", argv[i]);
			revisa(argv[i]);
		}
	if (!hay) {
		ayuda();
		return 2;
	}
	revisa_acaba();
	for (k = 0; k < (int)rev.n_hallados; k++)
		if (rev.h[k].aviso)
			printf("[i] %s: en una memoria, un AUTORUN.INF puede lanzar un programa en un Windows viejo (no es un virus)\n",
			       rev.h[k].ruta);
	{
		u32 virus = 0;
		for (k = 0; k < (int)rev.n_hallados; k++)
			virus += !rev.h[k].aviso;
		printf("%s ESCUDO: %u archivos revisados (%llu K) en %u,%u s; %u encontrados%s%s\n", virus ? "[!]" : "[OK]",
		       rev.revisados, (unsigned long long)(rev.octetos / 1024), rev.ms / 1000, rev.ms % 1000 / 100, virus,
		       rev.errores ? "; algunos no se han podido abrir" : "", total_firmas() ? "" : " (sin firmas: solo EICAR)");
		return virus ? 1 : rev.revisados == 0 && rev.errores ? 2 : 0;
	}
}
