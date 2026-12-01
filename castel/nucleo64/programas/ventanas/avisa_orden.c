/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/avisa_orden.c - Hispa-64: AVISA, una
 * notificación desde el intérprete o un guion (oficina/comun/avisa.c):
 *   AVISA [-i ICONO] [-p PROGRAMA] [-b BOTÓN1 [-b BOTÓN2]] TÍTULO [TEXTO...]
 * ICONO: info, hecho, aviso, error, correo, calendario, descarga, captura,
 * bateria, reloj, escudo. Con botones, espera la respuesta (hasta 60 s) y
 * la dice («botón 1: Abrir»; o «cerrado sin elegir»); el código de salida
 * es el botón (0 sin elegir). Sin VENTANAS, lo dice y acaba con 3. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "avisa.h"

int main(int argc, char **argv)
{
	int i = 1, icono = AV_INFO, r;
	const char *prog = "Órdenes", *b[2] = { NULL, NULL }, *titulo = NULL;
	char texto[1024] = "";

	for (; i < argc && argv[i][0] == '-' && argv[i][1]; i++) {
		if (!strcmp(argv[i], "-i") && i + 1 < argc) {
			icono = avisa_icono_de(argv[++i]);
			if (icono < 0) {
				fprintf(stderr, "AVISA: no hay el icono «%s»\n", argv[i]);
				return 2;
			}
		} else if (!strcmp(argv[i], "-p") && i + 1 < argc)
			prog = argv[++i];
		else if (!strcmp(argv[i], "-b") && i + 1 < argc)
			b[b[0] ? 1 : 0] = argv[++i];
		else
			break;
	}
	if (i >= argc) {
		fprintf(stderr, "uso: AVISA [-i ICONO] [-p PROGRAMA] [-b BOTÓN1 [-b BOTÓN2]] TÍTULO [TEXTO...]\n");
		return 2;
	}
	titulo = argv[i++];
	for (; i < argc; i++) {
		if (texto[0])
			strncat(texto, " ", sizeof texto - strlen(texto) - 1);
		strncat(texto, argv[i], sizeof texto - strlen(texto) - 1);
	}
	if (!b[0]) {
		if (avisa(prog, icono, titulo, texto)) {
			printf("AVISA: no hay a quién avisar (¿está el escritorio?)\n");
			return 3;
		}
		printf("AVISA: avisado: «%s»\n", titulo);
		return 0;
	}
	r = avisa_con_botones(prog, icono, titulo, texto, b[0], b[1]);
	if (r < 0) {
		printf("AVISA: no hay a quién avisar (¿está el escritorio?)\n");
		return 3;
	}
	r = avisa_respuesta(r, 60000);
	if (r > 0)
		printf("AVISA: botón %d: %s\n", r, b[r - 1]);
	else
		printf("AVISA: cerrado sin elegir\n");
	return r > 0 ? r : 0;
}
