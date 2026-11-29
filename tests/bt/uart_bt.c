/* uart_bt.c - (BT-UART) la Realtek RTL8723BS de mentira para QEMU: hace de
 * chip al otro lado del puerto serie COM2 de la máquina («-chardev socket»
 * cliente de QEMU a este programa, «-device isa-serial,chardev=...,iobase=0x2f8»;
 * el núcleo lo usa con «btserie=2F8»): el H5, su firmware (comprobado contra
 * los archivos de mentira de --fw) y el modelo de siempre detrás (modelo.c:
 * el teclado y el ratón de mentira, con «la persona» que teclea sola).
 *   build/uart_bt PUERTO [--fw CARPETA] [--estado ARCHIVO] [--teclea TEXTO] [--raton-acer]
 * Al acabar (QEMU se va), dice por stderr lo que ha visto («h5_sim: FALLO»).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "h5_sim.h"
#include "modelo.h"

static uint32_t centesimas(void)
{
	struct timeval t;

	gettimeofday(&t, 0);
	return (uint32_t)(t.tv_sec * 100 + t.tv_usec / 10000);
}

int main(int argc, char **argv)
{
	int raton_acer = 0;
	int puerto, l, s, i, una = 1, claves = 0;
	const char *fw = ".", *texto = 0, *estado = 0;
	struct sockaddr_in a;
	uint32_t t0;
	static uint8_t b[65536];

	if (argc < 2) {
		fprintf(stderr, "uso: uart_bt PUERTO [--fw CARPETA] [--estado ARCHIVO] [--teclea TEXTO]\n");
		return 2;
	}
	puerto = atoi(argv[1]);
	for (i = 2; i < argc; i++)
		if (!strcmp(argv[i], "--raton-acer"))
			raton_acer = 1;
	for (i = 2; i + 1 < argc; i += 2) {
		if (!strcmp(argv[i], "--raton-acer")) {
			i--;
			continue;
		}
		if (!strcmp(argv[i], "--fw"))
			fw = argv[i + 1];
		else if (!strcmp(argv[i], "--estado"))
			estado = argv[i + 1];
		else if (!strcmp(argv[i], "--teclea"))
			texto = argv[i + 1];
	}
	h5s_inicia(fw);
	if (raton_acer) {
		/* (MANDOS-1) el ratón BLE, como el del Acer: su mapa de informes, X e Y de 12 bits */
		mod_le_informes = 1;
		mod_le_acer = 1;
	}
	if (estado)
		mod_lee(estado);
	if (texto) {
		static char t[64];
		int k = 0;
		for (i = 0; texto[i] && k < 63; i++)
			if (texto[i] == '\\' && texto[i + 1] == 'n')
				t[k++] = '\n', i++;
			else
				t[k++] = texto[i];
		t[k] = 0;
		mod_auto(t);
	}
	l = socket(AF_INET, SOCK_STREAM, 0);
	setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &una, sizeof una);
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons(puerto);
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (bind(l, (struct sockaddr *)&a, sizeof a) < 0 || listen(l, 1) < 0) {
		perror("uart_bt: bind");
		return 1;
	}
	fprintf(stderr, "uart_bt: escuchando en 127.0.0.1:%d\n", puerto);
	s = accept(l, 0, 0);
	if (s < 0) {
		perror("uart_bt: accept");
		return 1;
	}
	t0 = centesimas();
	for (;;) {
		fd_set f;
		struct timeval tv = { 0, 2000 };
		int n;

		FD_ZERO(&f);
		FD_SET(s, &f);
		n = select(s + 1, &f, 0, 0, &tv);
		if (n > 0) {
			int r = read(s, b, sizeof b);
			if (r <= 0) {
				fprintf(stderr, "uart_bt: QEMU se ha ido\n");
				break;
			}
			/* (por el socket no se sabe la velocidad: la que lleve el chip) */
			h5s_recibe(b, r, h5s_baudios);
		}
		h5s_tic(centesimas() - t0);
		while ((n = h5s_saca(b, sizeof b, h5s_baudios)) > 0) {
			int k = 0;
			while (k < n) {
				int w = write(s, b + k, n - k);
				if (w <= 0)
					break;
				k += w;
			}
		}
		if (estado && mod_cambio_claves != claves) {
			claves = mod_cambio_claves;
			mod_guarda(estado);
		}
	}
	if (estado)
		mod_guarda(estado);
	fprintf(stderr, "uart_bt: el chip ha visto %d cosas mal hechas y el modelo %d; firmware %s (%d trozos), %u baudios; perdidos %d, repetidos %d; "
		"tecleado %d, movido %d; %u órdenes HCI\n", h5s_fallos, mod_fallos, h5s_firmware_bien ? "bien" : "no", h5s_trozos, h5s_baudios,
		h5s_perdidos, h5s_repetidos, mod_tecleado, mod_movido, mod_ordenes);
	return 0;
}
