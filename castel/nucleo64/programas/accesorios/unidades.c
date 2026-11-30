/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/unidades.c - las unidades del conversor
 * (unidades.h). Los factores, los de las definiciones (la pulgada, 2,54 cm
 * exactos; la libra, 0,45359237 kg; la caloría, 4,184 J...). */
#include "unidades.h"

#define N(a) ((int)(sizeof a / sizeof a[0]))

static const unidad longitud[] = {
	{ "milímetro", "mm", 0.001L }, { "centímetro", "cm", 0.01L }, { "metro", "m", 1.0L },
	{ "kilómetro", "km", 1000.0L }, { "pulgada", "in", 0.0254L }, { "pie", "ft", 0.3048L },
	{ "yarda", "yd", 0.9144L }, { "milla", "mi", 1609.344L }, { "milla náutica", "M", 1852.0L },
	{ "micra", "µm", 1e-6L }, { "año luz", "al", 9460730472580800.0L },
};
static const unidad superficie[] = {
	{ "centímetro cuadrado", "cm²", 1e-4L }, { "metro cuadrado", "m²", 1.0L }, { "área", "a", 100.0L },
	{ "hectárea", "ha", 10000.0L }, { "kilómetro cuadrado", "km²", 1e6L }, { "pie cuadrado", "ft²", 0.09290304L },
	{ "acre", "ac", 4046.8564224L }, { "fanega (Castilla)", "fan", 6439.56L }, { "jornal (Cataluña)", "jornal", 4896.5L },
};
static const unidad volumen[] = {
	{ "mililitro", "ml", 1e-6L }, { "centilitro", "cl", 1e-5L }, { "litro", "l", 1e-3L },
	{ "metro cúbico", "m³", 1.0L }, { "cucharadita", "cdta", 5e-6L }, { "cucharada", "cda", 15e-6L },
	{ "taza", "taza", 240e-6L }, { "vaso", "vaso", 200e-6L }, { "galón (EE. UU.)", "gal", 3.785411784e-3L },
	{ "galón imperial", "gal imp", 4.54609e-3L }, { "onza líquida (EE. UU.)", "fl oz", 29.5735295625e-6L },
	{ "pinta (EE. UU.)", "pt", 473.176473e-6L }, { "barril de petróleo", "bbl", 0.158987294928L },
};
static const unidad masa[] = {
	{ "miligramo", "mg", 1e-6L }, { "gramo", "g", 1e-3L }, { "kilogramo", "kg", 1.0L },
	{ "tonelada", "t", 1000.0L }, { "onza", "oz", 0.028349523125L }, { "libra", "lb", 0.45359237L },
	{ "arroba (Castilla)", "@", 11.502L }, { "quilate", "ct", 0.0002L },
};
static const unidad temperatura[] = {
	{ "grado Celsius", "°C", 0 }, { "grado Fahrenheit", "°F", 0 }, { "kelvin", "K", 0 },
};
static const unidad velocidad[] = {
	{ "metro por segundo", "m/s", 1.0L }, { "kilómetro por hora", "km/h", 1000.0L / 3600.0L },
	{ "milla por hora", "mph", 1609.344L / 3600.0L }, { "nudo", "kn", 1852.0L / 3600.0L },
	{ "pie por segundo", "ft/s", 0.3048L },
};
static const unidad tiempo[] = {
	{ "milisegundo", "ms", 0.001L }, { "segundo", "s", 1.0L }, { "minuto", "min", 60.0L },
	{ "hora", "h", 3600.0L }, { "día", "d", 86400.0L }, { "semana", "sem", 604800.0L },
	{ "año (365 días)", "año", 31536000.0L },
};
static const unidad datos[] = {
	{ "bit", "bit", 0.125L }, { "octeto (byte)", "B", 1.0L }, { "kilobyte (1000)", "kB", 1e3L },
	{ "megabyte (1000²)", "MB", 1e6L }, { "gigabyte (1000³)", "GB", 1e9L }, { "terabyte (1000⁴)", "TB", 1e12L },
	{ "kibibyte (1024)", "KiB", 1024.0L }, { "mebibyte (1024²)", "MiB", 1048576.0L },
	{ "gibibyte (1024³)", "GiB", 1073741824.0L }, { "tebibyte (1024⁴)", "TiB", 1099511627776.0L },
};
static const unidad energia[] = {
	{ "julio", "J", 1.0L }, { "kilojulio", "kJ", 1000.0L }, { "caloría", "cal", 4.184L },
	{ "kilocaloría", "kcal", 4184.0L }, { "vatio hora", "Wh", 3600.0L }, { "kilovatio hora", "kWh", 3.6e6L },
	{ "electronvoltio", "eV", 1.602176634e-19L }, { "BTU", "BTU", 1055.05585262L },
};
static const unidad potencia[] = {
	{ "vatio", "W", 1.0L }, { "kilovatio", "kW", 1000.0L }, { "caballo de vapor", "CV", 735.49875L },
	{ "caballo (EE. UU.)", "hp", 745.69987158227022L }, { "kilocaloría por hora", "kcal/h", 4184.0L / 3600.0L },
};
static const unidad presion[] = {
	{ "pascal", "Pa", 1.0L }, { "hectopascal", "hPa", 100.0L }, { "kilopascal", "kPa", 1000.0L },
	{ "bar", "bar", 1e5L }, { "milibar", "mbar", 100.0L }, { "atmósfera", "atm", 101325.0L },
	{ "milímetro de mercurio", "mmHg", 133.322387415L }, { "libra por pulgada cuadrada", "psi", 6894.757293168L },
};
static const unidad angulo[] = {
	{ "grado", "°", 3.14159265358979323846264338327950288L / 180.0L }, { "radián", "rad", 1.0L },
	{ "gradián", "gon", 3.14159265358979323846264338327950288L / 200.0L },
	{ "minuto de arco", "′", 3.14159265358979323846264338327950288L / 10800.0L },
	{ "segundo de arco", "″", 3.14159265358979323846264338327950288L / 648000.0L },
	{ "vuelta", "vuelta", 2.0L * 3.14159265358979323846264338327950288L },
};
static const unidad consumo[] = {
	{ "litros cada 100 km", "l/100 km", 0 }, { "kilómetros por litro", "km/l", 0 },
	{ "millas por galón (EE. UU.)", "mpg", 0 }, { "millas por galón imperial", "mpg imp", 0 },
};

const magnitud magnitudes[] = {
	{ "Longitud", longitud, N(longitud), 3, 2 },
	{ "Superficie", superficie, N(superficie), 3, 1 },
	{ "Volumen y cocina", volumen, N(volumen), 6, 0 },
	{ "Masa", masa, N(masa), 2, 5 },
	{ "Temperatura", temperatura, N(temperatura), 0, 1 },
	{ "Velocidad", velocidad, N(velocidad), 1, 2 },
	{ "Tiempo", tiempo, N(tiempo), 3, 2 },
	{ "Datos", datos, N(datos), 4, 8 },
	{ "Energía", energia, N(energia), 3, 0 },
	{ "Potencia", potencia, N(potencia), 2, 1 },
	{ "Presión", presion, N(presion), 3, 7 },
	{ "Ángulo", angulo, N(angulo), 0, 1 },
	{ "Consumo", consumo, N(consumo), 0, 1 },
};
const int n_magnitudes = N(magnitudes);

/* la temperatura: a kelvin y de kelvin */
static long double a_k(int i, long double v)
{
	return i == 0 ? v + 273.15L : i == 1 ? (v - 32.0L) * 5.0L / 9.0L + 273.15L : v;
}

static long double de_k(int j, long double k)
{
	return j == 0 ? k - 273.15L : j == 1 ? (k - 273.15L) * 9.0L / 5.0L + 32.0L : k;
}

/* el consumo: a litros por km */
static int a_lkm(int i, long double v, long double *r)
{
	switch (i) {
	case 0: *r = v / 100.0L; return 1;
	case 1: if (v == 0) return 0; *r = 1.0L / v; return 1;
	case 2: if (v == 0) return 0; *r = 3.785411784L / (v * 1.609344L); return 1;
	case 3: if (v == 0) return 0; *r = 4.54609L / (v * 1.609344L); return 1;
	}
	return 0;
}

static int de_lkm(int j, long double l, long double *r)
{
	if (j == 0) {
		*r = l * 100.0L;
		return 1;
	}
	if (l == 0)
		return 0;
	switch (j) {
	case 1: *r = 1.0L / l; return 1;
	case 2: *r = 3.785411784L / (l * 1.609344L); return 1;
	case 3: *r = 4.54609L / (l * 1.609344L); return 1;
	}
	return 0;
}

int convierte(int m, int i, int j, long double v, long double *r)
{
	const magnitud *g;

	if (m < 0 || m >= n_magnitudes)
		return 0;
	g = &magnitudes[m];
	if (i < 0 || i >= g->n || j < 0 || j >= g->n)
		return 0;
	if (g->u == temperatura) {
		long double k = a_k(i, v);

		if (k < 0)
			return 0;
		*r = de_k(j, k);
		return 1;
	}
	if (g->u == consumo) {
		long double l;

		return a_lkm(i, v, &l) && de_lkm(j, l, r);
	}
	*r = v * g->u[i].factor / g->u[j].factor;
	return 1;
}
