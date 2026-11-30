/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/mmandos.c - Hispa-64, los juegos: MMANDOS, las
 * pruebas de los mandos de juegos (mandos64.cas: /dev/input/js* y
 * /dev/input/mandos), con mandos simulados (hace falta «mandosim» en la
 * línea del núcleo: QEMU no tiene mandos USB). Los descriptores son los de
 * mandos de verdad: el del DualShock 4 (054C:09CC, su informe 1 de entrada) y
 * el de un mando USB genérico barato (DragonRise 0079:0006, sin
 * identificador de informe, con la X repetida). Lo mismo que hace el USB:
 * Usbhid64 le pasa a Mandos64 el descriptor y cada informe.
 * Dice «MMANDOS: todo bien (N pruebas)» o los MAL, y acaba con 0 o 1. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include "mandos.h"

static int bien, mal;
#define MIRA(c, ...) do { if (c) bien++; else { mal++; printf("  MAL: " __VA_ARGS__); printf("\n"); } } while (0)

static const uint8_t DS4[] = {
	0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35,
	0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02, 0x09, 0x39, 0x15, 0x00, 0x25,
	0x07, 0x35, 0x00, 0x46, 0x3B, 0x01, 0x65, 0x14, 0x75, 0x04, 0x95, 0x01, 0x81, 0x42, 0x65, 0x00,
	0x05, 0x09, 0x19, 0x01, 0x29, 0x0E, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x0E, 0x81, 0x02,
	0x06, 0x00, 0xFF, 0x09, 0x20, 0x75, 0x06, 0x95, 0x01, 0x15, 0x00, 0x25, 0x7F, 0x81, 0x02, 0x05,
	0x01, 0x09, 0x33, 0x09, 0x34, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x02, 0x81, 0x02,
	0x06, 0x00, 0xFF, 0x09, 0x21, 0x95, 0x36, 0x81, 0x02, 0xC0
};

static const uint8_t GENERICO[] = {
	0x05, 0x01, 0x09, 0x04, 0xA1, 0x01, 0xA1, 0x02, 0x75, 0x08, 0x95, 0x05, 0x15, 0x00, 0x26, 0xFF,
	0x00, 0x35, 0x00, 0x46, 0xFF, 0x00, 0x09, 0x30, 0x09, 0x30, 0x09, 0x30, 0x09, 0x30, 0x09, 0x31,
	0x81, 0x02, 0x75, 0x04, 0x95, 0x01, 0x25, 0x07, 0x46, 0x3B, 0x01, 0x65, 0x14, 0x09, 0x39, 0x81,
	0x42, 0x65, 0x00, 0x75, 0x01, 0x95, 0x0C, 0x25, 0x01, 0x45, 0x01, 0x05, 0x09, 0x19, 0x01, 0x29,
	0x0C, 0x81, 0x02, 0x06, 0x00, 0xFF, 0x75, 0x01, 0x95, 0x08, 0x25, 0x01, 0x45, 0x01, 0x09, 0x01,
	0x81, 0x02, 0xC0, 0xA1, 0x02, 0x75, 0x08, 0x95, 0x07, 0x46, 0xFF, 0x00, 0x26, 0xFF, 0x00, 0x09,
	0x02, 0x91, 0x02, 0xC0, 0xC0
};

static int ctl;

static int simula(uint16_t fab, uint16_t prod, const uint8_t *d, int n)
{
	struct hm_simula s;

	memset(&s, 0, sizeof s);
	s.fabricante = fab;
	s.producto = prod;
	s.largo = (uint32_t)n;
	memcpy(s.desc, d, (size_t)n);
	return ioctl(ctl, HM_SIMULA, &s);
}

static void informe(int k, const uint8_t *d, int n)
{
	struct hm_informe i;

	memset(&i, 0, sizeof i);
	i.k = (uint32_t)k;
	i.largo = (uint32_t)n;
	memcpy(i.datos, d, (size_t)n);
	if (ioctl(ctl, HM_INFORME, &i))
		printf("  (HM_INFORME: %s)\n", strerror(errno));
}

/* el informe del DualShock 4: las palancas, la cruceta, los botones, los gatillos */
static void ds4(int k, int lx, int ly, int rx, int ry, int cruceta, unsigned botones, int l2, int r2)
{
	uint8_t r[64];

	memset(r, 0, sizeof r);
	r[0] = 1;
	r[1] = (uint8_t)lx; r[2] = (uint8_t)ly; r[3] = (uint8_t)rx; r[4] = (uint8_t)ry;
	r[5] = (uint8_t)((cruceta & 15) | ((botones & 15) << 4));
	r[6] = (uint8_t)(botones >> 4);
	r[7] = (uint8_t)((botones >> 12) & 3);
	r[8] = (uint8_t)l2; r[9] = (uint8_t)r2;
	informe(k, r, 64);
}

static void generico(int k, int x, int y, int cruceta, unsigned botones)
{
	uint8_t r[8];

	r[0] = (uint8_t)x; r[1] = 0x80; r[2] = 0x80; r[3] = 0x80; r[4] = (uint8_t)y;
	r[5] = (uint8_t)((cruceta & 15) | ((botones & 15) << 4));
	r[6] = (uint8_t)(botones >> 4);
	r[7] = 0;
	informe(k, r, 8);
}

/* lee todo lo que haya (sin esperar): botones y ejes, lo último de cada uno */
static int bot[32], eje[8], n_ev, n_ini;
static int lee_todo(int fd)
{
	struct js_event e[64];
	int n, i, total = 0;

	while ((n = (int)read(fd, e, sizeof e)) > 0) {
		for (i = 0; i < n / 8; i++) {
			if (e[i].type & JS_EVENT_INIT)
				n_ini++;
			if ((e[i].type & 0x7F) == JS_EVENT_BUTTON && e[i].number < 32)
				bot[e[i].number] = e[i].value;
			else if ((e[i].type & 0x7F) == JS_EVENT_AXIS && e[i].number < 8)
				eje[e[i].number] = e[i].value;
			n_ev++;
		}
		total += n / 8;
	}
	return total;
}

static long long ahora_us(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long long)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

int main(void)
{
	struct hm_estado st;
	char nombre[64];
	uint8_t ejes = 0, botones = 0;
	int fd, k, k2, n, i;
	struct pollfd pf;
	long long t0, peor = 0;

	setvbuf(stdout, NULL, _IONBF, 0);
	printf("MMANDOS: los mandos de juegos (/dev/input/mandos, /dev/input/js*), con mandos simulados\n");
	ctl = open("/dev/input/mandos", O_RDWR | O_CLOEXEC);
	MIRA(ctl >= 0, "no se abre /dev/input/mandos: %s", strerror(errno));
	if (ctl < 0)
		return 1;
	fd = open("/dev/input/js0", O_RDONLY | O_NONBLOCK);
	MIRA(fd < 0 && errno == ENODEV, "js0 sin mando: %d (%s)", fd, strerror(errno));

	/* (1) el DualShock 4: la configuración de fábrica */
	k = simula(0x054C, 0x09CC, DS4, sizeof DS4);
	MIRA(k == 0, "el DualShock 4 simulado: %d (%s)", k, strerror(errno));
	memset(&st, 0, sizeof st);
	st.k = 0;
	MIRA(!ioctl(ctl, HM_ESTADO, &st) && st.presente && st.simulado, "HM_ESTADO");
	MIRA(st.n_ejes == 6 && st.n_botones == 14 && st.hay_cruceta && st.con_mapa == 2,
	     "DualShock 4: %u ejes, %u botones, cruceta %u, configuración %u", st.n_ejes, st.n_botones, st.hay_cruceta, st.con_mapa);
	MIRA(!strcmp(st.ident, "USB 054C:09CC"), "su nombre: «%s»", st.ident);
	printf("  DualShock 4: %u ejes, %u botones, cruceta; %s; «%s»\n", st.n_ejes, st.n_botones,
	       st.con_mapa == 2 ? "con la configuración de fábrica" : "¿sin la de fábrica?", st.ident);
	fd = open("/dev/input/js0", O_RDONLY | O_NONBLOCK);
	MIRA(fd >= 0, "no se abre js0: %s", strerror(errno));
	ioctl(fd, JSIOCGAXES, &ejes);
	ioctl(fd, JSIOCGBUTTONS, &botones);
	memset(nombre, 0, sizeof nombre);
	ioctl(fd, JSIOCGNAME(sizeof nombre), nombre);
	MIRA(ejes == 8 && botones == 14 && !strcmp(nombre, "USB 054C:09CC"), "JSIOCGAXES %u, JSIOCGBUTTONS %u, JSIOCGNAME «%s»", ejes, botones, nombre);
	n = lee_todo(fd);
	MIRA(n == 22 && n_ini == 22, "el estado al abrir: %d sucesos (%d con JS_EVENT_INIT); 22", n, n_ini);
	MIRA(eje[ME_LT] == -32768 && eje[ME_RT] == -32768, "los gatillos sueltos: %d y %d", eje[ME_LT], eje[ME_RT]);
	/* cruz (el de abajo: A), la cruceta a la derecha, la palanca izquierda a
	 * la derecha del todo, R2 a fondo */
	ds4(0, 255, 128, 128, 128, 2, 1u << 1, 0, 255);
	lee_todo(fd);
	MIRA(bot[MB_A] == 1 && bot[MB_B] == 0 && bot[MB_X] == 0, "cruz = A: A %d, B %d, X %d", bot[MB_A], bot[MB_B], bot[MB_X]);
	MIRA(eje[ME_X] == 32767 && eje[ME_CRUCETA_X] == 32767 && eje[ME_CRUCETA_Y] == 0 && eje[ME_RT] == 32767 && eje[ME_LT] == -32768,
	     "la palanca %d, la cruceta %d,%d, RT %d, LT %d", eje[ME_X], eje[ME_CRUCETA_X], eje[ME_CRUCETA_Y], eje[ME_RT], eje[ME_LT]);
	/* cuadrado = X, triángulo = Y, círculo = B; Options = Menu; PS = Home; la cruceta arriba a la izquierda */
	ds4(0, 128, 0, 0, 255, 7, (1u << 0) | (1u << 2) | (1u << 3) | (1u << 9) | (1u << 12), 255, 0);
	lee_todo(fd);
	MIRA(bot[MB_A] == 0 && bot[MB_X] == 1 && bot[MB_Y] == 1 && bot[MB_B] == 1 && bot[MB_MENU] == 1 && bot[MB_HOME] == 1,
	     "los botones: A %d X %d Y %d B %d Menu %d Home %d", bot[MB_A], bot[MB_X], bot[MB_Y], bot[MB_B], bot[MB_MENU], bot[MB_HOME]);
	MIRA(eje[ME_Y] == -32768 && eje[ME_RX] == -32768 && eje[ME_RY] == 32767 && eje[ME_CRUCETA_X] == -32767 && eje[ME_CRUCETA_Y] == -32767 && eje[ME_LT] == 32767,
	     "arriba: Y %d, RX %d, RY %d, la cruceta %d,%d, LT %d", eje[ME_Y], eje[ME_RX], eje[ME_RY], eje[ME_CRUCETA_X], eje[ME_CRUCETA_Y], eje[ME_LT]);
	/* lo que tarda: del informe al read (con poll) */
	for (i = 0; i < 200; i++) {
		long long t;

		lee_todo(fd);
		t0 = ahora_us();
		ds4(0, 128, 128, 128, 128, 8, (i & 1) ? 2 : 0, 0, 0);
		pf.fd = fd;
		pf.events = POLLIN;
		poll(&pf, 1, 100);
		t = ahora_us() - t0;
		if (t > peor)
			peor = t;
	}
	lee_todo(fd);
	MIRA(peor < 50000, "del informe a poll: %lld µs como mucho", peor);
	printf("  del informe al programa (poll): %lld µs como mucho en 200\n", peor);
	/* muchos seguidos: ninguno perdido (la cola es de 256) */
	n_ev = 0;
	for (i = 0; i < 100; i++)
		ds4(0, 128, 128, 128, 128, 8, (i & 1) ? 2 : 0, 0, 0);
	lee_todo(fd);
	MIRA(n_ev == 100, "100 informes seguidos: %d sucesos (100)", n_ev);

	/* (2) un mando genérico: tal cual, y luego con su configuración (MANDOS.INI) */
	k2 = simula(0x0079, 0x0006, GENERICO, sizeof GENERICO);
	MIRA(k2 == 1, "el genérico simulado: %d (%s)", k2, strerror(errno));
	st.k = 1;
	ioctl(ctl, HM_ESTADO, &st);
	MIRA(st.n_ejes == 2 && st.n_botones == 12 && st.hay_cruceta && st.con_mapa == 0,
	     "genérico: %u ejes, %u botones, cruceta %u, configuración %u", st.n_ejes, st.n_botones, st.hay_cruceta, st.con_mapa);
	printf("  genérico (DragonRise): %u ejes, %u botones, cruceta; sin configurar\n", st.n_ejes, st.n_botones);
	{
		int f2 = open("/dev/input/js1", O_RDONLY | O_NONBLOCK);

		MIRA(f2 >= 0, "js1");
		botones = 0;
		ioctl(f2, JSIOCGBUTTONS, &botones);
		MIRA(botones == 12, "tal cual, %u botones (12)", botones);
		memset(bot, 0, sizeof bot);
		lee_todo(f2);
		generico(1, 0, 128, 4, 1u << 2);
		lee_todo(f2);
		MIRA(bot[2] == 1 && eje[0] == -32768 && eje[ME_CRUCETA_Y] == 32767, "tal cual: el botón 3 %d, X %d, la cruceta abajo %d", bot[2], eje[0], eje[ME_CRUCETA_Y]);
		/* su configuración, por MANDOS.INI (el de Hispa-Pentium, tal cual) */
		{
			struct mando_ini m[MANDOS_MAX_INI];
			char ruta[300];
			FILE *f;
			int nm;

			setenv("HOME", "/tmp", 1);
			mkdir("/tmp/.config", 0755);
			f = fopen("/tmp/.config/MANDOS.INI", "wb");
			fputs("; los mandos de juegos: de dónde sale cada control (Probar mandos > Configurar mando; lo escribe el núcleo)\r\n"
			      "Mando=USB 0079:0006|102,101,103,100,104,105,106,107,108,109,10A,10B,0,0,300,304,306,302,200,201,202,203,0,0,0,0,0,0,0,0,0,0\r\n", f);
			fclose(f);
			nm = mandos_lee_ini(m, MANDOS_MAX_INI, ruta, sizeof ruta);
			MIRA(nm == 1 && !strcmp(m[0].ident, "USB 0079:0006") && m[0].f[0] == 0x102 && m[0].f[14] == 0x300, "MANDOS.INI: %d (%s)", nm, ruta);
			MIRA(mandos_al_nucleo(m, nm) == 1, "al núcleo");
			MIRA(!mandos_escribe_ini(m, nm), "escribirlo");
			nm = mandos_lee_ini(m, MANDOS_MAX_INI, ruta, sizeof ruta);
			MIRA(nm == 1 && m[0].f[21] == 0x203, "MANDOS.INI, escrito y leído: %d", nm);
		}
		st.k = 1;
		ioctl(ctl, HM_ESTADO, &st);
		MIRA(st.con_mapa == 1, "con MANDOS.INI: configuración %u", st.con_mapa);
		botones = 0;
		ioctl(f2, JSIOCGBUTTONS, &botones);
		MIRA(botones == 14, "configurado, %u botones (14)", botones);
		memset(bot, 0, sizeof bot);
		lee_todo(f2);
		generico(1, 255, 0, 8, (1u << 2) | (1u << 0));
		lee_todo(f2);
		MIRA(bot[MB_A] == 1 && bot[MB_Y] == 1 && bot[MB_B] == 0 && eje[ME_X] == 32767 && eje[ME_Y] == -32768 && eje[ME_CRUCETA_Y] == 0,
		     "configurado: A %d, Y %d, B %d, X %d, Y %d, la cruceta %d", bot[MB_A], bot[MB_Y], bot[MB_B], eje[ME_X], eje[ME_Y], eje[ME_CRUCETA_Y]);
		/* (3) se va: read da ENODEV y poll, POLLERR */
		MIRA(!ioctl(ctl, HM_QUITA, 1), "quitarlo");
		lee_todo(f2);
		n = (int)read(f2, bot, 8);
		MIRA(n < 0 && errno == ENODEV, "se ha ido: read %d (%s)", n, strerror(errno));
		pf.fd = f2;
		pf.events = POLLIN;
		MIRA(poll(&pf, 1, 0) == 1 && (pf.revents & POLLERR), "poll de uno que se ha ido: %x", pf.revents);
		close(f2);
	}
	ioctl(ctl, HM_QUITA, 0);
	lee_todo(fd);		/* (lo que quedaba se lee antes: luego, ENODEV) */
	n = (int)read(fd, bot, 8);
	MIRA(n < 0 && errno == ENODEV, "el DualShock 4, ido");
	close(fd);
	/* (4) uno nuevo en el sitio del de antes: otro mando, otra vida */
	k = simula(0x054C, 0x09CC, DS4, sizeof DS4);
	MIRA(k == 0, "otra vez en el 0: %d", k);
	ioctl(ctl, HM_QUITA, 0);
	close(ctl);
	if (mal) {
		printf("MMANDOS: %d MAL de %d\n", mal, bien + mal);
		return 1;
	}
	printf("MMANDOS: todo bien (%d pruebas)\n", bien);
	return 0;
}
