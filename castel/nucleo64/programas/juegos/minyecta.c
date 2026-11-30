/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/minyecta.c - Hispa-64, los juegos: MINYECTA, la
 * prueba de «Configurar mando» (MANDOS) en el escritorio («escritorio
 * mandosim juego=MINYECTA,MANDOS»): simula un mando sin configurar (16
 * botones, la cruceta y cuatro ejes: X, Y, Z y Rz) y, cuando la prueba ya ha
 * pulsado Intro en MANDOS, hace lo que pide el asistente, paso a paso: los
 * botones 0 a 13, la cruceta arriba, abajo, izquierda y derecha, la palanca
 * izquierda (X e Y) y la derecha (Z y Rz) a cada lado. Después mira que el
 * núcleo lo tiene con su configuración (MANDOS.INI) y que el eje Z del mando
 * sale como la palanca derecha (el eje 3: sin configurar, sería el 2). Dice «MINYECTA: bien» o
 * «MINYECTA: MAL ...». */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "mandos.h"

static const uint8_t DESC[] = {
	0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
	0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35, 0x81, 0x02,
	0x25, 0x07, 0x75, 0x04, 0x95, 0x01, 0x09, 0x39, 0x81, 0x42, 0x75, 0x04, 0x95, 0x01, 0x81, 0x03,
	0x05, 0x09, 0x19, 0x01, 0x29, 0x10, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x10, 0x81, 0x02,
	0xC0
};

static int ctl;

static void informe(int x, int y, int z, int rz, int cruceta, unsigned botones)
{
	struct hm_informe i;

	memset(&i, 0, sizeof i);
	i.k = 0;
	i.largo = 7;
	i.datos[0] = (uint8_t)x;
	i.datos[1] = (uint8_t)y;
	i.datos[2] = (uint8_t)z;
	i.datos[3] = (uint8_t)rz;
	i.datos[4] = (uint8_t)(cruceta & 15);
	i.datos[5] = (uint8_t)botones;
	i.datos[6] = (uint8_t)(botones >> 8);
	ioctl(ctl, HM_INFORME, &i);
}

static void reposo(void)
{
	informe(128, 128, 128, 128, 8, 0);
}

int main(void)
{
	struct hm_simula s;
	struct hm_estado e;
	struct js_event ev[64];
	int k, n, i, js, x_vista = 0;
	static const int cruceta[4] = { 0, 4, 6, 2 };

	setvbuf(stderr, NULL, _IOLBF, 0);
	ctl = open("/dev/input/mandos", O_RDWR | O_CLOEXEC);
	memset(&s, 0, sizeof s);
	s.fabricante = 0x1234;
	s.producto = 0x5678;
	s.largo = sizeof DESC;
	memcpy(s.desc, DESC, sizeof DESC);
	k = ioctl(ctl, HM_SIMULA, &s);
	if (k != 0) {
		fprintf(stderr, "MINYECTA: MAL: no se puede simular el mando (%d)\n", k);
		return 1;
	}
	reposo();
	sleep(5);
	fprintf(stderr, "MINYECTA: pulse Intro en MANDOS\n");
	sleep(4);
	fprintf(stderr, "MINYECTA: el asistente, paso a paso\n");
	for (i = 0; i < 26; i++) {
		if (i < 14)
			informe(128, 128, 128, 128, 8, 1u << i);
		else if (i < 18)
			informe(128, 128, 128, 128, cruceta[i - 14], 0);
		else {
			int v[4] = { 128, 128, 128, 128 }, eje = (i - 18) / 2, lado = (i - 18) % 2;

			v[eje] = lado ? 0 : 255;
			informe(v[0], v[1], v[2], v[3], 8, 0);
		}
		usleep(300000);
		reposo();
		usleep(300000);
	}
	sleep(2);
	memset(&e, 0, sizeof e);
	e.k = 0;
	ioctl(ctl, HM_ESTADO, &e);
	fprintf(stderr, "MINYECTA: el mando, %s; la configuración: %X %X %X ... %X %X %X %X\n", e.con_mapa == 1 ? "con MANDOS.INI" : "¿sin MANDOS.INI?",
		e.mapa[0], e.mapa[1], e.mapa[2], e.mapa[14], e.mapa[18], e.mapa[24], e.mapa[25]);
	js = open("/dev/input/js0", O_RDONLY | O_NONBLOCK);
	while (read(js, ev, sizeof ev) > 0)
		;
	/* (sin configurar, el eje Z sería el 2; configurado, es la palanca derecha: el 3) */
	informe(128, 128, 255, 128, 8, 0);
	usleep(100000);
	n = (int)read(js, ev, sizeof ev);
	for (i = 0; i < n / 8; i++)
		if (ev[i].type == JS_EVENT_AXIS && ev[i].number == ME_RX && ev[i].value == 32767)
			x_vista = 1;
	if (e.con_mapa == 1 && e.mapa[0] == 0x100 && e.mapa[13] == 0x10D && e.mapa[14] == 0x300 && e.mapa[17] == 0x302
	    && e.mapa[18] == 0x200 && e.mapa[19] == 0x201 && e.mapa[21] == 0x203 && e.mapa[22] == 0x204 && e.mapa[25] == 0x20B && x_vista)
		fprintf(stderr, "MINYECTA: bien (los 26 controles, en MANDOS.INI y en el núcleo; el eje Z del mando, la palanca derecha)\n");
	else
		fprintf(stderr, "MINYECTA: MAL (configuración %u, la palanca derecha %d)\n", e.con_mapa, x_vista);
	ioctl(ctl, HM_QUITA, 0);
	return 0;
}
