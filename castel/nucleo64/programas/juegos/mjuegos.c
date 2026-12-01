/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/mjuegos.c - Hispa-64, los juegos: MJUEGOS, las
 * pruebas de los juegos en el escritorio («escritorio mandosim
 * juego=MJUEGOS»), uno tras otro, con 2 s de silencio entre ellos (así la
 * grabación del sonido de QEMU se puede partir): MSDL; las tres consolas con
 * su guion (HISPANES.GUI, HISPASMS.GUI e HISPAZX.GUI, de guion.py: lo que
 * dibujan se compara con lo de las mismas consolas en el anfitrión; Hispa-
 * Spectrum con la ROM FALSA de prueba, 48.ROM); SERPIENTE y LADRILLOS
 * jugando solos (LADRILLOS a pantalla completa); y MANDOS («Configurar
 * mando») con MINYECTA a la vez. Dice «MJUEGOS: ahora ...»
 * antes de cada uno y «MJUEGOS: fin» al acabar. */
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

extern char **environ;

static const char *const prog[][6] = {
	{ "/MSDL", NULL },
	{ "/HISPANES", "--guion=/HISPANES.GUI", "--segundos=16", NULL },
	{ "/HISPASMS", "--guion=/HISPASMS.GUI", "--segundos=11", NULL },
	{ "/HISPAZX", "--roms=/", "--guion=/HISPAZX.GUI", "--segundos=9", NULL },
	{ "/SERPIENTE", "--solo", "--segundos=6", NULL },
	{ "/LADRILLOS", "--solo", "--completa", "--segundos=6", NULL },
};

int main(void)
{
	unsigned i;

	setvbuf(stderr, NULL, _IOLBF, 0);
	for (i = 0; i < sizeof prog / sizeof prog[0]; i++) {
		pid_t h;
		int st = 0;

		sleep(2);
		fprintf(stderr, "MJUEGOS: ahora %s\n", prog[i][0] + 1);
		if (posix_spawn(&h, prog[i][0], NULL, NULL, (char *const *)prog[i], environ)) {
			fprintf(stderr, "MJUEGOS: no arranca %s\n", prog[i][0]);
			continue;
		}
		waitpid(h, &st, 0);
		fprintf(stderr, "MJUEGOS: %s acaba con %d\n", prog[i][0] + 1, WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st));
	}
	/* «Configurar mando» con un mando simulado (MINYECTA hace lo que pide el
	 * asistente; la prueba pulsa Intro y, al acabar, Esc) */
	{
		pid_t h, hm;
		int st = 0;
		char *const am[] = { "/MANDOS", NULL }, *const ai[] = { "/MINYECTA", NULL };

		sleep(2);
		fprintf(stderr, "MJUEGOS: ahora MANDOS\n");
		if (!posix_spawn(&hm, "/MINYECTA", NULL, NULL, ai, environ) && !posix_spawn(&h, "/MANDOS", NULL, NULL, am, environ)) {
			waitpid(h, &st, 0);
			waitpid(hm, NULL, 0);
			fprintf(stderr, "MJUEGOS: MANDOS acaba con %d\n", WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st));
		} else
			fprintf(stderr, "MJUEGOS: no arranca MANDOS o MINYECTA\n");
	}
	fprintf(stderr, "MJUEGOS: fin\n");
	return 0;
}
