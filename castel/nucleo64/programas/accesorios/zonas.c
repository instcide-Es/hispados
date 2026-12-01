/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/zonas.c - las ciudades y sus reglas
 * (zonas.h). */
#include <string.h>
#include "zonas.h"
#include "festivos.h"
#include "texto.h"

const zona zonas[] = {
	{ "Madrid", "España", 60, V_UE },
	{ "Barcelona", "España", 60, V_UE },
	{ "Las Palmas", "España (Canarias)", 0, V_UE },
	{ "Lisboa", "Portugal", 0, V_UE },
	{ "Londres", "Reino Unido", 0, V_UE },
	{ "Dublín", "Irlanda", 0, V_UE },
	{ "París", "Francia", 60, V_UE },
	{ "Andorra la Vella", "Andorra", 60, V_UE },
	{ "Berlín", "Alemania", 60, V_UE },
	{ "Roma", "Italia", 60, V_UE },
	{ "Bruselas", "Bélgica", 60, V_UE },
	{ "Ámsterdam", "Países Bajos", 60, V_UE },
	{ "Zúrich", "Suiza", 60, V_UE },
	{ "Viena", "Austria", 60, V_UE },
	{ "Varsovia", "Polonia", 60, V_UE },
	{ "Estocolmo", "Suecia", 60, V_UE },
	{ "Bucarest", "Rumanía", 120, V_UE },
	{ "Atenas", "Grecia", 120, V_UE },
	{ "Kiev", "Ucrania", 120, V_UE },
	{ "Helsinki", "Finlandia", 120, V_UE },
	{ "Estambul", "Turquía", 180, V_NADA },
	{ "Moscú", "Rusia", 180, V_NADA },
	{ "Reikiavik", "Islandia", 0, V_NADA },
	{ "Rabat", "Marruecos", 60, V_NADA },
	{ "Argel", "Argelia", 60, V_NADA },
	{ "Malabo", "Guinea Ecuatorial", 60, V_NADA },
	{ "Lagos", "Nigeria", 60, V_NADA },
	{ "El Cairo", "Egipto", 120, V_EGIPTO },
	{ "Jerusalén", "Israel", 120, V_ISRAEL },
	{ "Johannesburgo", "Sudáfrica", 120, V_NADA },
	{ "Nairobi", "Kenia", 180, V_NADA },
	{ "Dubái", "Emiratos Árabes Unidos", 240, V_NADA },
	{ "Teherán", "Irán", 210, V_NADA },
	{ "Karachi", "Pakistán", 300, V_NADA },
	{ "Nueva Delhi", "India", 330, V_NADA },
	{ "Katmandú", "Nepal", 345, V_NADA },
	{ "Daca", "Bangladés", 360, V_NADA },
	{ "Bangkok", "Tailandia", 420, V_NADA },
	{ "Yakarta", "Indonesia", 420, V_NADA },
	{ "Pekín", "China", 480, V_NADA },
	{ "Hong Kong", "China", 480, V_NADA },
	{ "Singapur", "Singapur", 480, V_NADA },
	{ "Manila", "Filipinas", 480, V_NADA },
	{ "Seúl", "Corea del Sur", 540, V_NADA },
	{ "Tokio", "Japón", 540, V_NADA },
	{ "Sídney", "Australia", 600, V_AUSTRALIA },
	{ "Brisbane", "Australia", 600, V_NADA },
	{ "Perth", "Australia", 480, V_NADA },
	{ "Auckland", "Nueva Zelanda", 720, V_NZ },
	{ "Honolulú", "Estados Unidos (Hawái)", -600, V_NADA },
	{ "Anchorage", "Estados Unidos (Alaska)", -540, V_EEUU },
	{ "Los Ángeles", "Estados Unidos", -480, V_EEUU },
	{ "Denver", "Estados Unidos", -420, V_EEUU },
	{ "Chicago", "Estados Unidos", -360, V_EEUU },
	{ "Nueva York", "Estados Unidos", -300, V_EEUU },
	{ "Miami", "Estados Unidos", -300, V_EEUU },
	{ "Toronto", "Canadá", -300, V_EEUU },
	{ "Vancouver", "Canadá", -480, V_EEUU },
	{ "Ciudad de México", "México", -360, V_NADA },
	{ "Guatemala", "Guatemala", -360, V_NADA },
	{ "San José", "Costa Rica", -360, V_NADA },
	{ "Panamá", "Panamá", -300, V_NADA },
	{ "La Habana", "Cuba", -300, V_EEUU },
	{ "Santo Domingo", "República Dominicana", -240, V_NADA },
	{ "San Juan", "Puerto Rico", -240, V_NADA },
	{ "Bogotá", "Colombia", -300, V_NADA },
	{ "Quito", "Ecuador", -300, V_NADA },
	{ "Lima", "Perú", -300, V_NADA },
	{ "Caracas", "Venezuela", -240, V_NADA },
	{ "La Paz", "Bolivia", -240, V_NADA },
	{ "Santiago de Chile", "Chile", -240, V_CHILE },
	{ "Asunción", "Paraguay", -180, V_NADA },
	{ "Buenos Aires", "Argentina", -180, V_NADA },
	{ "Montevideo", "Uruguay", -180, V_NADA },
	{ "São Paulo", "Brasil", -180, V_NADA },
};
const int n_zonas = (int)(sizeof zonas / sizeof zonas[0]);

int zona_de(const char *c)
{
	int i;

	for (i = 0; i < n_zonas; i++)
		if (iguales(zonas[i].ciudad, c))
			return i;
	return -1;
}

/* el día (número desde 1970) del n-ésimo «dsem» (0 lunes ... 6 domingo) del mes; n = -1, el último */
static long enesimo(int a, int m, int dsem, int n)
{
	long d;

	if (n > 0) {
		d = numero_de_dia(1, m, a);
		while ((d + 3) % 7 != dsem)
			d++;
		return d + 7 * (n - 1);
	}
	d = numero_de_dia(dias_del_mes(m, a), m, a);
	while ((d + 3) % 7 != dsem)
		d--;
	return d;
}

int zona_en_verano(int z, int64_t t)
{
	int dd, mm, a, st;
	long ini, fin;
	int64_t i0, f0;

	if (z < 0 || z >= n_zonas || zonas[z].verano == V_NADA)
		return 0;
	st = zonas[z].minutos * 60;
	de_numero((long)((t + st) / 86400 - ((t + st) % 86400 < 0)), &dd, &mm, &a);
	switch (zonas[z].verano) {
	case V_UE:	/* del último domingo de marzo al último de octubre, a la 1:00 UTC */
		ini = enesimo(a, 3, 6, -1);
		fin = enesimo(a, 10, 6, -1);
		i0 = (int64_t)ini * 86400 + 3600;
		f0 = (int64_t)fin * 86400 + 3600;
		return t >= i0 && t < f0;
	case V_EEUU:	/* del segundo domingo de marzo al primero de noviembre, a las 2:00 de allí */
		ini = enesimo(a, 3, 6, 2);
		fin = enesimo(a, 11, 6, 1);
		i0 = (int64_t)ini * 86400 + 7200 - st;
		f0 = (int64_t)fin * 86400 + 7200 - st - 3600;
		return t >= i0 && t < f0;
	case V_ISRAEL:	/* del viernes antes del último domingo de marzo al último domingo de octubre */
		ini = enesimo(a, 3, 6, -1) - 2;
		fin = enesimo(a, 10, 6, -1);
		i0 = (int64_t)ini * 86400 + 7200 - st;
		f0 = (int64_t)fin * 86400 + 7200 - st - 3600;
		return t >= i0 && t < f0;
	case V_EGIPTO:	/* del último viernes de abril al último jueves de octubre */
		ini = enesimo(a, 4, 4, -1);
		fin = enesimo(a, 10, 3, -1) + 1;
		i0 = (int64_t)ini * 86400 - st;
		f0 = (int64_t)fin * 86400 - st - 3600;
		return t >= i0 && t < f0;
	case V_CHILE:	/* (el sur) del primer domingo de septiembre al primero de abril */
		ini = enesimo(a, 9, 6, 1);
		fin = enesimo(a, 4, 6, 1);
		i0 = (int64_t)ini * 86400 + 4 * 3600;
		f0 = (int64_t)fin * 86400 + 3 * 3600;
		return t >= i0 || t < f0;
	case V_AUSTRALIA:	/* del primer domingo de octubre al primero de abril, a las 2:00 de allí */
		ini = enesimo(a, 10, 6, 1);
		fin = enesimo(a, 4, 6, 1);
		i0 = (int64_t)ini * 86400 + 7200 - st;
		f0 = (int64_t)fin * 86400 + 3 * 3600 - st - 3600;
		return t >= i0 || t < f0;
	case V_NZ:	/* del último domingo de septiembre al primero de abril */
		ini = enesimo(a, 9, 6, -1);
		fin = enesimo(a, 4, 6, 1);
		i0 = (int64_t)ini * 86400 + 7200 - st;
		f0 = (int64_t)fin * 86400 + 3 * 3600 - st - 3600;
		return t >= i0 || t < f0;
	}
	return 0;
}

int zona_desfase(int z, int64_t t)
{
	if (z < 0 || z >= n_zonas)
		return 0;
	return zonas[z].minutos * 60 + (zona_en_verano(z, t) ? 3600 : 0);
}
