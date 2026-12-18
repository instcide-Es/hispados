/* ritmo.c - (CONSOLAS-RITMO) «manda el reloj y el sonido se ajusta solo»:
 * lo explicado en ritmo.h. Sin llamadas al sistema ni coma flotante.
 * Idea estudiada: SOMA_795 (MIT). Escrito aquí desde cero, sin su código.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ritmo.h"

void ritmo_empieza(struct ritmo *r)
{
	unsigned char *p = (unsigned char *)r;
	unsigned i;

	for (i = 0; i < sizeof *r; i++)
		p[i] = 0;
	r->delante256 = -1;
	r->arranque_ms = RT_OBJETIVO_MS;
}

void ritmo_olvida_cuadros(struct ritmo *r)
{
	int i;

	for (i = 0; i < RT_HIST; i++)
		r->muestras[i] = 0;
	r->suma = 0;
	r->sig = r->llenos = 0;
}

void ritmo_corta_sonido(struct ritmo *r)
{
	r->sonando = 0;
	r->delante256 = -1;
	r->ppm = 0;		/* (lo acumulado se queda: los relojes se siguen separando igual) */
	r->fase = 0;
	r->con_anterior = 0;
}

void ritmo_reloj_de_nuevo(struct ritmo *r)
{
	r->toca = 0;
	r->seguidos = 0;
}

void ritmo_para(struct ritmo *r)
{
	ritmo_reloj_de_nuevo(r);
	ritmo_corta_sonido(r);
}

/* ---- lo que dura un cuadro ---- */
void ritmo_apunta(struct ritmo *r, int n)
{
	if (n <= 0 || n > 0xFFFF)
		return;
	if (r->llenos < RT_HIST)
		r->llenos++;
	else
		r->suma -= r->muestras[r->sig];
	r->muestras[r->sig] = (uint16_t)n;
	r->suma += (uint32_t)n;
	r->sig = (r->sig + 1) % RT_HIST;
}

uint32_t ritmo_periodo_us(const struct ritmo *r, uint32_t hz, uint32_t si_no)
{
	uint64_t num, den, us;

	if (!r->llenos || !hz)
		return si_no;
	/* (la media de muestras por cuadro, en µs a hz: suma·10⁶ / (llenos·hz), redondeado) */
	num = (uint64_t)r->suma * 1000000u;
	den = (uint64_t)r->llenos * hz;
	us = (num + den / 2) / den;
	if (us < RT_CUADRO_MIN_US || us > RT_CUADRO_MAX_US)
		return si_no;
	return (uint32_t)us;
}

/* ---- el reloj ---- */
int ritmo_toca(struct ritmo *r, uint64_t ahora, uint32_t periodo, uint32_t *falta)
{
	int64_t tarde;

	if (falta)
		*falta = 0;
	if (!r->toca)
		r->toca = ahora;
	tarde = (int64_t)(ahora - r->toca);
	if (tarde < 0) {
		if (falta)
			*falta = (uint32_t)(-tarde > 0x7FFFFFFF ? 0x7FFFFFFF : -tarde);
		return RT_AUN;
	}
	if (tarde > RT_EN_HORA_US) {
		/* (muy atrás: se pierde ese rato, sin correr luego para alcanzarlo) */
		r->toca = ahora;
		r->n_en_hora++;
	}
	r->toca += periodo;
	if ((int64_t)(ahora - r->toca) >= 0 && r->seguidos < RT_MAX_SALTOS) {
		/* (el siguiente ya tocaba: este, sin dibujar) */
		r->seguidos++;
		r->n_sin_dibujo++;
		return RT_SIN_DIBUJO;
	}
	r->seguidos = 0;
	return RT_DIBUJAR;
}

void ritmo_engancha(struct ritmo *r, uint64_t cuando, uint32_t periodo)
{
	int64_t d;

	if (!r->toca)
		return;
	d = (int64_t)(cuando - r->toca);
	if (d < 0)
		d = -d;
	if (d < (int64_t)(periodo / 2))
		r->toca = cuando;
}

uint32_t ritmo_tiron_us(uint32_t periodo, uint32_t refresco)
{
	uint32_t n;

	if (!refresco)
		return periodo + periodo / 2;
	n = (periodo + refresco - 1) / refresco;	/* (los refrescos que tapa un cuadro, por arriba) */
	if (!n)
		n = 1;
	return n * refresco + refresco / 2;
}

/* ---- el sonido ---- */
static void apunta_ppm(struct ritmo *r)
{
	if (r->ppm < r->ppm_menor)
		r->ppm_menor = r->ppm;
	if (r->ppm > r->ppm_mayor)
		r->ppm_mayor = r->ppm;
}

int ritmo_sonido(struct ritmo *r, uint32_t delante_us, uint32_t *silencio)
{
	int32_t d256, e256, p;

	*silencio = 0;
	if (!r->sonando || delante_us < RT_HUECO_MS * 1000u) {
		/* (al empezar, arranque_ms de silencio delante; con la cola casi
		 * vacía, silencio hasta el objetivo; y se cuenta desde ahí) */
		uint32_t hasta = r->sonando ? RT_OBJETIVO_MS : r->arranque_ms;

		if (r->sonando)
			r->n_huecos++;
		r->sonando = 1;
		*silencio = delante_us < hasta * 1000u ? hasta * 1000u - delante_us : 0;
		r->delante256 = RT_OBJETIVO_MS * 256;
		r->ppm = r->integral256 / 256;
		return RT_DAR;
	}
	if (delante_us > RT_SOBRA_MS * 1000u) {
		r->n_tirados++;
		r->ppm = -RT_MAX_PPM;
		apunta_ppm(r);
		return RT_TIRAR;
	}
	d256 = (int32_t)((uint64_t)delante_us * 256u / 1000u);
	if (r->delante256 < 0)
		r->delante256 = d256;
	else
		r->delante256 += (d256 - r->delante256) / 16;
	e256 = RT_OBJETIVO_MS * 256 - r->delante256;	/* (la diferencia, ms x 256) */
	r->integral256 += e256 * RT_INTEGRAL_4 / 4;
	if (r->integral256 > RT_MAX_PPM * 256)
		r->integral256 = RT_MAX_PPM * 256;
	if (r->integral256 < -RT_MAX_PPM * 256)
		r->integral256 = -RT_MAX_PPM * 256;
	p = (e256 * RT_GANANCIA + r->integral256) / 256;
	if (p > RT_MAX_PPM)
		p = RT_MAX_PPM;
	if (p < -RT_MAX_PPM)
		p = -RT_MAX_PPM;
	r->ppm = p;
	apunta_ppm(r);
	return RT_DAR;
}

uint32_t ritmo_remuestrea(struct ritmo *r, const int16_t *ent, uint32_t n, int16_t *sal, uint32_t cabe)
{
	uint32_t paso, f, k = 0;
	int64_t div;

	if (!n)
		return 0;
	if (!r->con_anterior) {
		r->anterior = ent[0];
		r->con_anterior = 1;
		r->fase = 0;
	}
	/* (cuánto se avanza por cada muestra que sale: 1 / (1 + ppm·10⁻⁶), en 16.16) */
	div = 1000000 + (int64_t)r->ppm;
	paso = (uint32_t)((65536ull * 1000000u + (uint64_t)div / 2) / (uint64_t)div);
	/* la posición 0 es la última del cuadro anterior; la i, ent[i - 1] */
	for (f = r->fase; (f >> 16) < n && k < cabe; f += paso) {
		uint32_t i = f >> 16;
		int32_t a = i ? ent[i - 1] : r->anterior, b = ent[i];

		sal[k++] = (int16_t)(a + (int32_t)(((int64_t)(b - a) * (int32_t)(f & 0xFFFF)) >> 16));
	}
	/* (sin sitio, lo que quedaba se pierde: no se arrastra) */
	r->fase = (f >> 16) >= n ? f - (n << 16) : 0;
	r->anterior = ent[n - 1];
	return k;
}
