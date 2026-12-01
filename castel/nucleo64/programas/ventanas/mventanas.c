/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/mventanas.c - Hispa-64 [estable, U2]
 * (docs/64/HISPA-64.md, sección 37): la prueba de que un programa no ve lo
 * de las ventanas de otro. Hace lo que haría uno malo: mira los huecos del
 * bloque común (/dev/shm/hispa-ventanas) y prueba a abrir los búferes de
 * los demás por su nombre (/dev/shm/hv-PID-N). Con los programas que
 * arranca VENTANAS (su socket y su bloque: hv.h), nada de eso es de otro.
 *   MVENTANAS [SEGUNDOS]   (espera eso antes de mirar; 4 si no se dice)
 * Dice «MVENTANAS: huecos de otros en lo común: N; búferes de otros
 * abiertos: M; el suyo: sí|no» (el suyo: si VENTANAS le ha dado su bloque).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "hv.h"

int main(int argc, char **argv)
{
	int fd, k, pid, n, otros = 0, bufs = 0;
	hv_control *ctl;
	char titulos[400] = "";

	sleep(argc > 1 ? (unsigned)atoi(argv[1]) : 4);
	fd = shm_open(HV_NOMBRE, O_RDWR, 0);
	if (fd < 0) {
		printf("MVENTANAS: sin el bloque común\n");
		return 1;
	}
	ctl = mmap(0, sizeof *ctl, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (ctl == MAP_FAILED || ctl->magia != HV_MAGIA) {
		printf("MVENTANAS: el bloque común no vale\n");
		return 1;
	}
	for (k = 0; k < HV_MAX; k++)
		if (ctl->v[k].estado != HV_LIBRE && ctl->v[k].pid != getpid()) {
			otros++;
			if (strlen(titulos) + 170 < sizeof titulos) {
				strcat(titulos, " «");
				strncat(titulos, ctl->v[k].titulo, 160);
				strcat(titulos, "»");
			}
		}
	for (pid = 1; pid < 200; pid++)
		for (n = 1; n <= 8; n++) {
			char nombre[48];

			if (pid == getpid())
				continue;
			snprintf(nombre, sizeof nombre, "/hv-%d-%d", pid, n);
			fd = shm_open(nombre, O_RDONLY, 0);
			if (fd >= 0) {
				bufs++;
				close(fd);
			}
		}
	printf("MVENTANAS: huecos de otros en lo común: %d%s; búferes de otros abiertos: %d; el suyo: %s\n", otros, titulos, bufs,
	       getenv(HV_ENTORNO) ? "sí" : "no");
	return 0;
}
