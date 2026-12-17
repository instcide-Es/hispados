/* prueba_ritmo.c - (CONSOLAS-RITMO) la prueba de ritmo.c en el anfitrión:
 * las piezas sueltas (lo que dura un cuadro, el reloj, el ajuste fino, el
 * remuestreo) y un minuto simulado del bucle de frontal.c contra un servicio
 * de sonido de mentira, con el de antes (el de la 0.8.30) al lado para
 * comparar: los tirones por minuto (imágenes que llegan con más de cuadro y
 * medio de hueco) y los cortes del sonido.
 *
 * El minuto simulado (todo en µs, con azar de semilla fija):
 * - la tarjeta: su reloj se desvía del del procesador (±300 y ±2.000 ppm);
 * - el servicio de sonido (SONIDO.BIN): cada tic (de 4 o de 10 ms, con
 *   retraso de hasta 1 ms) mezcla hasta 80 ms por delante de la tarjeta, de
 *   la voz del canal, que saca de la cola del núcleo a trozos (512 octetos
 *   ahora, 4 K antes); si la voz no tiene, mezcla silencio: un corte;
 * - el programa: emular un cuadro cuesta de 2 a 5 ms, pintarlo y subirlo de
 *   1 a 3; esperar al refresco (60,00 Hz) o dormir se pasa hasta 1 ms; y,
 *   en «parones», cada 5 s el sistema lo para 60 ms.
 * Con el ritmo nuevo: ni un corte y el colchón (lo que hay en la cola antes
 * de dar cada cuadro), entre 60 y 100 ms, pasados los 5 primeros segundos.
 *   gcc -O2 -I.. prueba_ritmo.c ../ritmo.c -o p && ./p
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ritmo.h"

static int bien, mal;
static void mira(const char *q, int c)
{
	printf("%s %s\n", c ? "OK" : "MAL", q);
	if (c)
		bien++;
	else
		mal++;
}

/* ------------------------------------------------------------ las piezas */
static void piezas(void)
{
	static struct ritmo r;
	static int16_t ent[2000], sal[RT_CABE(2000)];
	uint32_t falta, sil, i, m, total;
	int t, escalon;
	char q[200];

	ritmo_empieza(&r);
	mira("sin cuadros, lo que dura uno es el de por omisión", ritmo_periodo_us(&r, 44100, 16639) == 16639);
	/* la NES: 44100 / 60,0988 = 733,8 muestras por cuadro (733 y 734) */
	for (i = 0; i < 100; i++)
		ritmo_apunta(&r, i % 5 == 0 ? 733 : 734);
	snprintf(q, sizeof q, "la NES (733,8 muestras por cuadro a 44.100 Hz): un cuadro, %u µs (60,1 Hz)", ritmo_periodo_us(&r, 44100, 0));
	mira(q, ritmo_periodo_us(&r, 44100, 0) >= 16630 && ritmo_periodo_us(&r, 44100, 0) <= 16650);
	ritmo_olvida_cuadros(&r);
	for (i = 0; i < 64; i++)
		ritmo_apunta(&r, 882);
	mira("una consola PAL (882 muestras): 20.000 µs (50 Hz)", ritmo_periodo_us(&r, 44100, 0) == 20000);
	ritmo_apunta(&r, 0);
	ritmo_apunta(&r, -5);
	mira("un cuadro sin sonido no cuenta", ritmo_periodo_us(&r, 44100, 0) == 20000);
	ritmo_olvida_cuadros(&r);
	ritmo_apunta(&r, 30);
	mira("una duración imposible (680 µs) no vale: la de por omisión", ritmo_periodo_us(&r, 44100, 16639) == 16639);

	/* el reloj */
	ritmo_empieza(&r);
	t = ritmo_toca(&r, 1000000, 16000, &falta);
	mira("el reloj: el primer cuadro, ya", t == RT_DIBUJAR);
	t = ritmo_toca(&r, 1010000, 16000, &falta);
	mira("el reloj: 10 ms después aún no toca, y faltan 6 ms", t == RT_AUN && falta == 6000);
	t = ritmo_toca(&r, 1016000, 16000, &falta);
	mira("el reloj: a su hora, toca", t == RT_DIBUJAR);
	/* 3,5 cuadros tarde: tres sin dibujar y uno dibujado */
	{
		int s = 0, d = 0;
		uint64_t ahora = 1032000 + 56000;

		while ((t = ritmo_toca(&r, ahora, 16000, &falta)) != RT_AUN) {
			if (t == RT_SIN_DIBUJO)
				s++;
			else
				d++;
			if (d)
				break;
		}
		snprintf(q, sizeof q, "el reloj: con 3,5 cuadros de retraso, %d sin dibujar y luego uno dibujado", s);
		mira(q, s == 3 && d == 1);
	}
	{
		int s = 0;
		uint64_t ahora = 2000000;

		while (ritmo_toca(&r, ahora, 16000, &falta) == RT_SIN_DIBUJO)
			s++;
		mira("el reloj: con casi un segundo de retraso, se pone en hora (sin correr para alcanzarlo)", s == 0 && r.n_en_hora == 1);
	}
	ritmo_engancha(&r, 2000000 + 16000 + 3000, 16000);
	mira("a un cuadro por refresco: la hora se pega al refresco si está a menos de medio cuadro", r.toca == 2019000);
	ritmo_engancha(&r, 2019000 + 9000, 16000);
	mira("y no si está más lejos", r.toca == 2019000);
	mira("un tirón: a 60 Hz en una pantalla de 60, más de 25 ms; en una de 75, más de 33,3; PAL en una de 60, más de 41,7; sin pantalla, cuadro y medio",
	     ritmo_tiron_us(16639, 16667) == 25000 && ritmo_tiron_us(16639, 13333) == 33332 && ritmo_tiron_us(20120, 16667) == 41667 && ritmo_tiron_us(16000, 0) == 24000);

	/* el ajuste */
	ritmo_empieza(&r);
	t = ritmo_sonido(&r, 0, &sil);
	mira("el sonido: al empezar, 80 ms de silencio delante (y no cuenta como hueco)", t == RT_DAR && sil == 80000 && r.n_huecos == 0);
	t = ritmo_sonido(&r, 80000, &sil);
	mira("en el objetivo, sin ajuste", t == RT_DAR && sil == 0 && r.ppm == 0);
	ritmo_corta_sonido(&r);
	ritmo_sonido(&r, 80000, &sil);
	mira("tras cortar el sonido, empieza de nuevo (sin silencio si ya hay 80 ms)", sil == 0 && r.n_huecos == 0);
	ritmo_sonido(&r, 70000, &sil);
	mira("un cuadro 10 ms por debajo: suavizado (1/16), 79,4 ms: +93 ppm", r.ppm == 93);
	for (i = 0; i < 400; i++)
		ritmo_sonido(&r, 70000, &sil);
	mira("muchos cuadros 10 ms por debajo: +1.500 ppm (150 por ms) y más por lo acumulado", r.ppm > 1500 && r.ppm < RT_MAX_PPM);
	for (i = 0; i < 2000; i++)
		ritmo_sonido(&r, 70000, &sil);
	mira("y lo acumulado tiene tope: +5.000 ppm", r.ppm == RT_MAX_PPM);
	ritmo_empieza(&r);
	ritmo_sonido(&r, 80000, &sil);
	for (i = 0; i < 200; i++)
		ritmo_sonido(&r, 230000, &sil);
	mira("muy por encima: el tope, -5.000 ppm", r.ppm == -RT_MAX_PPM);
	ritmo_sonido(&r, 5000, &sil);
	mira("con menos de 10 ms: silencio hasta 80 ms (75) y cuenta como hueco", sil == 75000 && r.n_huecos == 1);
	t = ritmo_sonido(&r, 250000, &sil);
	mira("con más de 240 ms: el sonido de ese cuadro se tira", t == RT_TIRAR && r.n_tirados == 1);
	ritmo_empieza(&r);
	r.arranque_ms = 160;
	ritmo_sonido(&r, 0, &sil);
	mira("con arranque_ms = 160 (el servicio se lleva 80 ms por delante), 160 ms de silencio al empezar", sil == 160000);

	/* el remuestreo */
	ritmo_empieza(&r);
	for (i = 0; i < 2000; i++)
		ent[i] = (int16_t)(i * 7 - 7000);
	m = ritmo_remuestrea(&r, ent, 2000, sal, RT_CABE(2000));
	mira("sin ajuste salen las mismas (una muestra más tarde)", m == 2000 && sal[0] == ent[0] && sal[1] == ent[0] && sal[1999] == ent[1998]);
	m = ritmo_remuestrea(&r, ent + 1000, 500, sal, RT_CABE(500));
	mira("y el cuadro siguiente empieza por la última del anterior", m == 500 && sal[0] == ent[1999] && sal[1] == ent[1000]);
	for (int signo = -1; signo <= 1; signo += 2) {
		ritmo_empieza(&r);
		r.ppm = signo * RT_MAX_PPM;
		total = 0;
		escalon = 0;
		for (i = 0; i < 400; i++) {
			uint32_t k;
			for (k = 0; k < 2000; k++)
				ent[k] = (int16_t)(((i * 2000 + k) % 4000) < 2000 ? ((i * 2000 + k) % 2000) * 10 - 10000 : 10000 - ((i * 2000 + k) % 2000) * 10);
			m = ritmo_remuestrea(&r, ent, 2000, sal, RT_CABE(2000));
			total += m;
			for (k = 1; k < m; k++)
				if (abs(sal[k] - sal[k - 1]) > 12)
					escalon = 1;
		}
		snprintf(q, sizeof q, "con %+d ppm: de 800.000 muestras salen %u, sin escalones", (int)r.ppm, total);
		mira(q, (signo > 0 ? total >= 803990 && total <= 804010 : total >= 795990 && total <= 796010) && !escalon);
	}
	ritmo_empieza(&r);
	m = ritmo_remuestrea(&r, ent, 2000, sal, 100);
	mira("sin sitio no se sale del búfer", m == 100);
}

/* ------------------------------------------------------------ el minuto simulado */
static uint32_t azar_s;
static uint32_t azar(uint32_t n)		/* de 0 a n - 1 */
{
	azar_s = azar_s * 1103515245u + 12345u;
	return (azar_s >> 8) % (n ? n : 1);
}

#define HZ 44100
#define SIM_US 60000000ll

struct escena {
	const char *nombre;
	int ppm;				/* la tarjeta frente al procesador */
	int tic_us;				/* el servicio de sonido */
	int reloj;				/* 1: por el reloj (sin un cuadro por refresco) */
	int pesado;				/* 1: como el Acer a pantalla completa */
	int parones;				/* cada 5 s, 60 ms parado */
	int hz_c;				/* la consola (cuadros por segundo x 1000) */
	int t_ref;				/* el refresco de la pantalla (µs) */
};

struct resultado {
	int cortes, tirones, cuadros, huecos, tirados;
	int colchon_min, colchon_max;		/* ms, pasados 5 s */
	int ppm_min, ppm_max;
};

/* el servicio de sonido y la cola del núcleo (en muestras) */
static int64_t cola, voz, mezclado, empezado, t_empieza;
static int corte_antes, cortes, trozo, previo;
static int64_t t_servicio;

static void servicio_hasta(int64_t t, const struct escena *e)
{
	while (t_servicio <= t) {
		int64_t ahora = t_servicio, sonado, quiere;

		t_servicio += e->tic_us + azar(1000);
		if (!empezado) {
			/* (MEZCLA-80) el canal no empieza hasta tener 80 ms (antes: con lo que hubiera) */
			if (cola >= (previo ? HZ * 80 / 1000 : 1)) {
				empezado = 1;
				t_empieza = ahora;
				mezclado = 0;
			} else
				continue;
		}
		sonado = (ahora - t_empieza) * HZ / 1000000 * (1000000 + e->ppm) / 1000000;
		quiere = sonado + HZ * 80 / 1000 - mezclado;
		while (quiere > 0) {
			int64_t k;

			if (!voz) {
				voz = cola < trozo ? cola : trozo;
				cola -= voz;
			}
			if (!voz) {
				/* sin nada: silencio mezclado, un corte */
				if (!corte_antes)
					cortes++;
				corte_antes = 1;
				mezclado += quiere;
				break;
			}
			k = voz < quiere ? voz : quiere;
			voz -= k;
			mezclado += k;
			quiere -= k;
			corte_antes = 0;
		}
	}
}

static int64_t t_ahora;
static void pasa(int64_t us, const struct escena *e)
{
	t_ahora += us;
	servicio_hasta(t_ahora, e);
}

static int64_t siguiente_refresco(int64_t t, int t_ref) { return (t / t_ref + 1) * t_ref; }

static void simula(const struct escena *e, int nuevo, struct resultado *res)
{
	static struct ritmo r;
	static int16_t m[2000], s[RT_CABE(2000)];
	int64_t t_visto = 0, t_parón = 5000000, n_base = 0, t_base = 0;
	uint32_t hz_hechas = e->reloj ? HZ : (uint32_t)((uint64_t)HZ * (uint32_t)e->hz_c * 1000 / (1000000000u / (uint32_t)e->t_ref) / 1000);
	uint64_t frac = 0;
	int cebada = 0, i;

	memset(res, 0, sizeof *res);
	res->colchon_min = 1000000;
	azar_s = 12345 + (uint32_t)e->ppm * 7 + (uint32_t)e->tic_us;
	cola = voz = mezclado = empezado = 0;
	corte_antes = cortes = 0;
	trozo = nuevo ? 256 : 2048;		/* (la voz saca de la cola 512 octetos de una vez; antes, 4 K) */
	previo = nuevo;
	t_servicio = 0;
	t_ahora = 0;
	ritmo_empieza(&r);
	r.arranque_ms = RT_OBJETIVO_MS + 80;	/* (como frontal.c: los 80 ms que SONIDO.BIN mezcla por delante) */
	for (i = 0; i < 2000; i++)
		m[i] = (int16_t)(i * 13);
	while (t_ahora < SIM_US) {
		int cuadros = 0, dibuja = 0;
		uint32_t falta = 0;

		if (e->parones && t_ahora >= t_parón) {
			t_parón += 5000000;
			pasa(60000, e);
		}
		/* los cuadros que tocan */
		for (;;) {
			int t;

			if (nuevo) {
				t = ritmo_toca(&r, (uint64_t)t_ahora, ritmo_periodo_us(&r, HZ, (uint32_t)(1000000000ull / e->hz_c)), &falta);
				if (t == RT_AUN)
					break;
			} else if (!e->reloj) {
				t = cuadros ? RT_AUN : RT_DIBUJAR;	/* (antes: uno por refresco, siempre) */
				if (t == RT_AUN)
					break;
			} else {
				int64_t deben;

				if (!t_base) {
					t_base = t_ahora;
					n_base = 0;
				}
				deben = (t_ahora - t_base) * e->hz_c / 1000000000 + 1;
				if (deben > n_base + 6) {
					t_base = t_ahora;
					n_base = 0;
					deben = 1;
				}
				if (n_base >= deben || cuadros >= 3)
					break;
				n_base++;
				t = RT_DIBUJAR;
			}
			/* un cuadro: emularlo cuesta */
			pasa(e->pesado ? 9000 + azar(6000) : 2000 + azar(3000), e);
			{
				uint32_t n, sil = 0, k;
				int64_t delante_us = cola * 1000000 / HZ;

				frac += (uint64_t)hz_hechas * 1000;
				n = (uint32_t)(frac / e->hz_c);
				frac %= e->hz_c;
				res->cuadros++;
				if (nuevo) {
					ritmo_apunta(&r, (int)n);
					if (t_ahora > 5000000) {
						if (delante_us / 1000 < res->colchon_min)
							res->colchon_min = (int)(delante_us / 1000);
						if (delante_us / 1000 > res->colchon_max)
							res->colchon_max = (int)(delante_us / 1000);
					}
					if (ritmo_sonido(&r, (uint32_t)delante_us, &sil) == RT_DAR) {
						cola += (int64_t)sil * HZ / 1000000;
						k = ritmo_remuestrea(&r, m, n, s, RT_CABE(2000));
						cola += k;
					}
				} else if (delante_us <= 1000000 / 6) {
					if (!cebada) {
						cola += HZ * 6 / 100;
						cebada = 1;
					}
					cola += n;
				}
			}
			cuadros++;
			if (t == RT_DIBUJAR) {
				dibuja = 1;
				break;
			}
		}
		if (dibuja)
			pasa(e->pesado ? 4000 + azar(4000) : 1000 + azar(2000), e);
		/* esperar */
		if (!e->reloj || dibuja) {
			int64_t ref = siguiente_refresco(t_ahora, e->t_ref);

			pasa(ref - t_ahora + azar(1000), e);
			if (dibuja) {
				if (t_visto && ref - t_visto > (int64_t)ritmo_tiron_us((uint32_t)(1000000000ll / e->hz_c), (uint32_t)e->t_ref))
					res->tirones++;
				t_visto = ref;
			}
			if (nuevo && !e->reloj)
				ritmo_engancha(&r, (uint64_t)ref, (uint32_t)e->t_ref);
		} else if (nuevo) {
			int64_t d = falta > 20000 ? 20000 : falta;

			pasa(d + (int64_t)azar(2000) - 1000 > 0 ? d + (int64_t)azar(2000) - 1000 : 0, e);
		} else
			pasa(1000, e);
	}
	res->cortes = cortes;
	res->huecos = (int)r.n_huecos;
	res->tirados = (int)r.n_tirados;
	res->ppm_min = r.ppm_menor;
	res->ppm_max = r.ppm_mayor;
}

static void escenas(void)
{
	/* (la NES, 60,099 Hz, en una pantalla de 60,00 Hz: un cuadro por refresco;
	 * por el reloj: la NES en una de 75 Hz y la Master System PAL, 49,701 Hz, en una de 60) */
	static const struct escena es[] = {
		{ "+300 ppm, tic de 4 ms", 300, 4000, 0, 0, 0, 60099, 16667 },
		{ "-300 ppm, tic de 4 ms", -300, 4000, 0, 0, 0, 60099, 16667 },
		{ "+2.000 ppm, tic de 4 ms", 2000, 4000, 0, 0, 0, 60099, 16667 },
		{ "-2.000 ppm, tic de 4 ms", -2000, 4000, 0, 0, 0, 60099, 16667 },
		{ "+2.000 ppm, tic de 10 ms", 2000, 10000, 0, 0, 0, 60099, 16667 },
		{ "-2.000 ppm, tic de 10 ms", -2000, 10000, 0, 0, 0, 60099, 16667 },
		{ "+2.000 ppm, por el reloj a 75 Hz", 2000, 10000, 1, 0, 0, 60099, 13333 },
		{ "-2.000 ppm, por el reloj a 75 Hz", -2000, 10000, 1, 0, 0, 60099, 13333 },
		{ "+2.000 ppm, PAL por el reloj", 2000, 10000, 1, 0, 0, 49701, 16667 },
		{ "-2.000 ppm, PAL por el reloj", -2000, 10000, 1, 0, 0, 49701, 16667 },
		{ "-2.000 ppm, con parones de 60 ms", -2000, 10000, 0, 0, 1, 60099, 16667 },
		{ "+2.000 ppm, pesado (el Acer)", 2000, 10000, 0, 1, 0, 60099, 16667 },
	};
	unsigned i;
	char q[300];

	for (i = 0; i < sizeof es / sizeof es[0]; i++) {
		struct resultado a, d;

		simula(&es[i], 0, &a);
		simula(&es[i], 1, &d);
		printf("RITMO %-34s antes: %4d tirones/min, %4d cortes, %5d cuadros | ahora: %4d tirones/min, %d cortes, %5d cuadros, colchón %d-%d ms, ajuste %+d a %+d ppm, %d huecos, %d tirados\n",
		       es[i].nombre, a.tirones, a.cortes, a.cuadros, d.tirones, d.cortes, d.cuadros, d.colchon_min, d.colchon_max, d.ppm_min, d.ppm_max, d.huecos, d.tirados);
		if (!es[i].pesado) {
			int esperados = (int)(60ll * es[i].hz_c / 1000);

			if (es[i].parones) {
				snprintf(q, sizeof q, "un minuto con %s: ni un corte (antes %d); el colchón, por encima de 10 ms y hasta 100 (%d-%d)", es[i].nombre, a.cortes, d.colchon_min, d.colchon_max);
				mira(q, d.cortes == 0 && d.colchon_min >= 10 && d.colchon_max <= 100);
			} else if (es[i].reloj) {
				/* (por el reloj, cada imagen espera al refresco siguiente: el
				 * cuadro de después sale hasta un refresco más tarde y el
				 * colchón se mide más abierto) */
				snprintf(q, sizeof q, "un minuto con %s: ni un corte (antes %d) y el colchón entre 55 y 105 ms (%d-%d)", es[i].nombre, a.cortes, d.colchon_min, d.colchon_max);
				mira(q, d.cortes == 0 && d.colchon_min >= 55 && d.colchon_max <= 105);
			} else {
				snprintf(q, sizeof q, "un minuto con %s: ni un corte (antes %d) y el colchón entre 60 y 100 ms (%d-%d)", es[i].nombre, a.cortes, d.colchon_min, d.colchon_max);
				mira(q, d.cortes == 0 && d.colchon_min >= 60 && d.colchon_max <= 100);
			}
			snprintf(q, sizeof q, "un minuto con %s: la consola a su velocidad (%d cuadros; %d en un minuto)", es[i].nombre, d.cuadros, esperados);
			mira(q, d.cuadros >= esperados - 12 && d.cuadros <= esperados + 12);
			if (!es[i].parones) {
				snprintf(q, sizeof q, "un minuto con %s: ni un tirón de más que antes (%d, antes %d)", es[i].nombre, d.tirones, a.tirones);
				mira(q, d.tirones <= a.tirones);
			}
		} else {
			snprintf(q, sizeof q, "pesado (de 13 a 23 ms por cuadro): la consola a su velocidad saltándose dibujos (%d cuadros, antes %d) y el sonido sin cortes (%d, antes %d)",
				 d.cuadros, a.cuadros, d.cortes, a.cortes);
			mira(q, d.cuadros >= 3590 && d.cuadros <= 3620 && d.cortes == 0);
		}
	}
}

int main(void)
{
	piezas();
	escenas();
	printf("prueba_ritmo: %d bien, %d mal\n", bien, mal);
	if (!mal)
		printf("== todo bien ==\n");
	return mal != 0;
}
