/* prueba64.c - el Reproductor de Hispa-64 sin ventana, para las pruebas
 * del anfitrión (con ASan): lo de puente.h a mano. El sonido va a
 * REPRO_DSP=archivo.wav (rp_so64.c). El reloj es de mentira (avanza 10 ms
 * en cada vuelta: lo que sale no depende de lo cargado que vaya el equipo),
 * salvo con PRUEBA_RELOJ=real (la red, que va a su paso).
 *
 *   prueba64 toca ARCHIVO...                  a sonar, de principio a fin
 *   prueba64 busca ARCHIVO MS                 desde ahí, hasta el final
 *   prueba64 radio URL SEGUNDOS               la radio (o un podcast en directo)
 *   prueba64 video ARCHIVO SEGUNDOS [PPM MS]  el vídeo; el cuadro de MS a PPM
 *   prueba64 podcast URL_RSS                  suscribirse, los episodios, escuchar el primero 3 s
 *   prueba64 bib CARPETA                      los discos y sus carátulas
 *   prueba64 lista ARCHIVO... GUARDAR         añadir y guardar la lista
 * Dice lo que pasa por la salida, una cosa por línea.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "puente.h"

static int real;
static uint32_t ms_falsos;

uint32_t so_tics(void)
{
	struct timespec t;

	if (!real)
		return ms_falsos;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

uint32_t so_hz(void) { return 1000; }

static void vuelta(void)
{
	if (real) {
		struct timespec t = { 0, 10 * 1000000 };

		nanosleep(&t, NULL);
	} else
		ms_falsos += 10;
	rpx_ciclo(10);
}

static void espera_fin(uint32_t tope_ms)
{
	uint32_t t0 = so_tics();

	/* (hasta que suene algo y luego pare) */
	while (rpx_estado() == RPX_PARADO && so_tics() - t0 < 2000)
		vuelta();
	while (rpx_estado() != RPX_PARADO && so_tics() - t0 < tope_ms)
		vuelta();
}

int main(int argc, char **argv)
{
	const char *o = argc > 1 ? argv[1] : "";
	int i;

	real = getenv("PRUEBA_RELOJ") != NULL;
	if (rpx_inicia(0)) {
		puts("prueba64: rpx_inicia falla");
		return 1;
	}
	if (!strcmp(o, "toca") || !strcmp(o, "busca")) {
		int n = !strcmp(o, "busca") ? 3 : argc;
		rpx_info in;

		for (i = 2; i < n; i++)
			printf("añadidas %d de %s\n", rpx_anade(argv[i]), argv[i]);
		rpx_toca(0);
		for (i = 0; i < 30; i++)
			vuelta();
		if (rpx_info_de(&in))
			printf("suena: «%s» de «%s», %s, %u Hz, %u kbps; total %u ms\n", in.titulo, in.artista, in.formato, in.hz, in.kbps, rpx_total_ms());
		if (!strcmp(o, "busca")) {
			rpx_busca_ms((uint32_t)atoi(argv[3]));
			vuelta();
			printf("buscado: va por %u ms\n", rpx_pos_ms());
		}
		{
			uint32_t n_car;
			int ver;

			if (rpx_caratula(&n_car, &ver))
				printf("carátula: %u octetos\n", n_car);
		}
		espera_fin(15 * 60 * 1000);
		printf("fin: %llu tramas dadas a la tarjeta\n", (unsigned long long)rpx_tramas_dadas());
	} else if (!strcmp(o, "radio") && argc > 3) {
		uint32_t t0, seg = (uint32_t)atoi(argv[3]) * 1000;
		int ult = -1;
		char m[200], t[256];

		if (rpx_radio_toca_url(argv[2], "prueba", RPX_F_RADIO)) {
			puts("radio: no empieza");
			return 1;
		}
		t0 = so_tics();
		while (so_tics() - t0 < seg) {
			int e;

			vuelta();
			e = rpx_radio_estado(m, sizeof m);
			if (e != ult) {
				printf("radio: estado %d: %s\n", e, m);
				ult = e;
			}
			if (e == RPX_R_ERROR || e == RPX_R_NADA)
				break;
		}
		rpx_radio_titulo(t, sizeof t);
		printf("radio: título «%s», %d kbps, %llu tramas dadas\n", t, rpx_radio_kbps(), (unsigned long long)rpx_tramas_dadas());
		rpx_para();
	} else if (!strcmp(o, "video") && argc > 3) {
		uint32_t seg = (uint32_t)atoi(argv[3]) * 1000, en = argc > 5 ? (uint32_t)atoi(argv[5]) : 0, t0;
		int c, ta, p, sacado = 0;

		if (rpx_video_abre(argv[2])) {
			printf("vídeo: no se abre: %s\n", rpx_error());
			return 1;
		}
		printf("vídeo: total %u ms\n", rpx_video_total_ms());
		t0 = so_tics();
		while (so_tics() - t0 < seg && rpx_estado() == RPX_SONANDO) {
			vuelta();
			if (argc > 5 && !sacado && rpx_video_pos_ms() >= en) {
				int an, al, ve, x;
				const uint32_t *px = rpx_video_cuadro(&an, &al, &ve);
				FILE *f = fopen(argv[4], "wb");

				if (f && px) {
					fprintf(f, "P6\n%d %d\n255\n", an, al);
					for (x = 0; x < an * al; x++) {
						unsigned char b[3] = { (unsigned char)(px[x] >> 16), (unsigned char)(px[x] >> 8), (unsigned char)px[x] };

						fwrite(b, 1, 3, f);
					}
					printf("vídeo: el cuadro de %u ms (%dx%d)\n", rpx_video_pos_ms(), an, al);
				}
				if (f)
					fclose(f);
				sacado = 1;
			}
		}
		rpx_video_mide(&c, &ta, &p);
		printf("vídeo: va por %u ms; %d cuadros, %d tarde, %d saltados; %llu tramas dadas\n", rpx_video_pos_ms(), c, ta, p, (unsigned long long)rpx_tramas_dadas());
		rpx_para();
	} else if (!strcmp(o, "podcast") && argc > 2) {
		int p = rpx_pod_suscribe(argv[2]), n, e;
		uint32_t t0 = so_tics();
		char m[200];

		while (rpx_pod_estado(p, m, sizeof m) == 1 && so_tics() - t0 < 30000)
			vuelta();
		rpx_pod_nombre(p, m, sizeof m);
		n = rpx_pod_episodios(p);
		printf("podcast: «%s», %d episodios\n", m, n);
		for (e = 0; e < n && e < 5; e++) {
			char t[200], f[32];
			uint32_t s;
			int oi, ba;

			rpx_pod_episodio(p, e, t, sizeof t, f, sizeof f, &s, &oi, &ba);
			printf("episodio %d: «%s», %s, %u s, %s, %s\n", e, t, f, s, oi ? "escuchado" : "nuevo", ba ? "bajado" : "sin bajar");
		}
		if (n) {
			int ult = -1;

			rpx_pod_escucha(p, 0);
			t0 = so_tics();
			while (so_tics() - t0 < 4000) {
				int st = rpx_radio_estado(m, sizeof m);

				vuelta();
				if (st != ult)
					printf("podcast: estado %d: %s\n", st, m);
				ult = st;
			}
			printf("podcast: %llu tramas dadas\n", (unsigned long long)rpx_tramas_dadas());
			rpx_para();
			rpx_pod_descarga(p, 0);
			t0 = so_tics();
			while (rpx_pod_bajando(p, 0, NULL) && so_tics() - t0 < 30000)
				vuelta();
			{
				char t[200], f[32];
				uint32_t s;
				int oi, ba;

				rpx_pod_episodio(p, 0, t, sizeof t, f, sizeof f, &s, &oi, &ba);
				printf("episodio 0 después: %s, %s\n", oi ? "escuchado" : "nuevo", ba ? "bajado" : "sin bajar");
			}
		}
	} else if (!strcmp(o, "bib") && argc > 2) {
		int n, k;

		rpx_bib_mira(argv[2]);
		while (rpx_bib_trabajando())
			vuelta();
		n = rpx_bib_n();
		printf("biblioteca: %d discos\n", n);
		for (k = 0; k < n; k++) {
			char t[160], a[160];
			int c;
			uint32_t s, nc = 0;

			rpx_bib_disco(k, t, sizeof t, a, sizeof a, &c, &s);
			printf("disco %d: «%s» de «%s», %d canciones, %u s, carátula %s\n", k, t, a, c, s, rpx_bib_caratula(k, &nc) ? "sí" : "no");
		}
	} else if (!strcmp(o, "lista") && argc > 3) {
		for (i = 2; i < argc - 1; i++)
			rpx_anade(argv[i]);
		printf("lista: %d canciones; guardada: %d\n", rpx_n(), rpx_guarda_lista(argv[argc - 1]));
		for (i = 0; i < rpx_n(); i++) {
			char t[200];

			rpx_nombre(i, t, sizeof t);
			printf("  %d: %s\n", i, t);
		}
	} else {
		puts("uso: prueba64 toca|busca|radio|video|podcast|bib|lista ...");
		return 2;
	}
	rpx_cierra();
	return 0;
}
