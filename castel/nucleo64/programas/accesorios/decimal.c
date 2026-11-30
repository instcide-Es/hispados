/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/decimal.c - las cuentas decimales de la
 * Calculadora (decimal.h). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "decimal.h"

typedef __int128 i128;

#define E_MAX 9000		/* más allá: demasiado grande (o cero, por abajo) */

static const int64_t P10[19] = {
	1LL, 10LL, 100LL, 1000LL, 10000LL, 100000LL, 1000000LL, 10000000LL, 100000000LL, 1000000000LL,
	10000000000LL, 100000000000LL, 1000000000000LL, 10000000000000LL, 100000000000000LL,
	1000000000000000LL, 10000000000000000LL, 100000000000000000LL, 1000000000000000000LL
};

static i128 p10(int k)
{
	i128 r = 1;

	while (k-- > 0)
		r *= 10;
	return r;
}

static int cifras128(i128 m)
{
	int n = 0;

	if (m < 0)
		m = -m;
	while (m > 0) {
		m /= 10;
		n++;
	}
	return n;
}

/* m / 10^k redondeado (la mitad, hacia fuera) */
static i128 baja(i128 m, int k)
{
	i128 d, q, r;
	int neg = m < 0;

	if (k <= 0)
		return m;
	if (k > 38)
		return 0;
	d = p10(k);
	if (neg)
		m = -m;
	q = m / d;
	r = m % d;
	if (2 * r >= d)
		q++;
	return neg ? -q : q;
}

static dec hecho(i128 m, int e)
{
	dec r;
	int n = cifras128(m);

	r.error = DEC_BIEN;
	if (m == 0) {
		r.m = 0;
		r.e = 0;
		return r;
	}
	if (n > DEC_CIFRAS) {
		m = baja(m, n - DEC_CIFRAS);
		e += n - DEC_CIFRAS;
		if (cifras128(m) > DEC_CIFRAS) {	/* (999… redondeado a 1000…) */
			m = baja(m, 1);
			e++;
		}
	}
	/* sin ceros a la derecha (el exponente, lo más alto) */
	while (m != 0 && m % 10 == 0) {
		m /= 10;
		e++;
	}
	if (e > E_MAX) {
		r.m = 0;
		r.e = 0;
		r.error = DEC_GRANDE;
		return r;
	}
	if (e < -E_MAX) {
		r.m = 0;
		r.e = 0;
		return r;
	}
	r.m = (int64_t)m;
	r.e = e;
	return r;
}

static dec malo(int error)
{
	dec r;

	r.m = 0;
	r.e = 0;
	r.error = error;
	return r;
}

dec dec_ent(int64_t v)
{
	return hecho(v, 0);
}

dec dec_cero(void)
{
	return dec_ent(0);
}

int dec_es_cero(dec a)
{
	return a.m == 0;
}

int dec_neg(dec a)
{
	return a.m < 0;
}

dec dec_opuesto(dec a)
{
	a.m = -a.m;
	return a;
}

dec dec_abs(dec a)
{
	if (a.m < 0)
		a.m = -a.m;
	return a;
}

dec dec_limpia(dec a)
{
	if (a.error)
		return a;
	return hecho(a.m, a.e);
}

dec dec_suma(dec a, dec b)
{
	i128 am, bm;
	int diff;

	if (a.error)
		return a;
	if (b.error)
		return b;
	if (a.m == 0)
		return b;
	if (b.m == 0)
		return a;
	if (a.e < b.e) {
		dec t = a;

		a = b;
		b = t;
	}
	am = a.m;
	bm = b.m;
	/* a, con sus 18 cifras, más cerca de b */
	while (a.e > b.e && cifras128(am) < DEC_CIFRAS) {
		am *= 10;
		a.e--;
	}
	diff = a.e - b.e;
	if (diff > 19)
		return hecho(am, a.e);	/* b no llega a la última cifra de a */
	am *= p10(diff);
	return hecho(am + bm, b.e);
}

dec dec_resta(dec a, dec b)
{
	return dec_suma(a, dec_opuesto(b));
}

dec dec_mul(dec a, dec b)
{
	if (a.error)
		return a;
	if (b.error)
		return b;
	return hecho((i128)a.m * (i128)b.m, a.e + b.e);
}

dec dec_div(dec a, dec b)
{
	i128 n, q, r, d;
	int e, neg;

	if (a.error)
		return a;
	if (b.error)
		return b;
	if (b.m == 0)
		return malo(DEC_DIV0);
	if (a.m == 0)
		return dec_cero();
	n = a.m;
	e = a.e;
	while (cifras128(n) < DEC_CIFRAS) {
		n *= 10;
		e--;
	}
	n *= p10(19);
	e -= 19;
	d = b.m;
	neg = (n < 0) != (d < 0);
	if (n < 0)
		n = -n;
	if (d < 0)
		d = -d;
	q = n / d;
	r = n % d;
	if (2 * r >= d)
		q++;
	return hecho(neg ? -q : q, e - b.e);
}

int dec_compara(dec a, dec b)
{
	dec d = dec_resta(a, b);

	return d.m < 0 ? -1 : d.m > 0;
}

dec dec_redondea(dec a, int decimales)
{
	if (a.error || a.m == 0)
		return a;
	if (-a.e <= decimales)
		return a;
	return hecho(baja(a.m, -a.e - decimales), -decimales);
}

dec dec_significativas(dec a, int cifras)
{
	int n;

	if (a.error || a.m == 0)
		return a;
	n = cifras128(a.m);
	if (n <= cifras)
		return a;
	return hecho(baja(a.m, n - cifras), a.e + n - cifras);
}

dec dec_de_real(long double x, int cifras)
{
	char t[80];
	dec r;

	if (isnan(x))
		return malo(DEC_MAL);
	if (isinf(x))
		return malo(DEC_GRANDE);
	if (x == 0)
		return dec_cero();
	if (cifras > 18)
		cifras = 18;
	snprintf(t, sizeof t, "%.*Le", cifras - 1, x);
	if (!dec_lee(t, &r))
		return malo(DEC_MAL);
	return r;
}

long double dec_real(dec a)
{
	return (long double)a.m * powl(10.0L, (long double)a.e);
}

int dec_entero(dec a, int64_t *v)
{
	dec b = dec_limpia(a);

	if (b.error)
		return 0;
	if (b.e < 0)
		return 0;
	if (b.e > 18 - cifras128(b.m))
		return 0;
	if (v)
		*v = b.m * P10[b.e];
	return 1;
}

int dec_lee(const char *s, dec *a)
{
	i128 m = 0;
	int e = 0, neg = 0, hay = 0, coma = strchr(s, ',') != NULL, puntos = 0, dentro = 0, n = 0;
	const char *p;

	for (p = s; *p; p++)
		if (*p == '.')
			puntos++;
	while (*s == ' ')
		s++;
	if (*s == '-' || *s == '+' || (unsigned char)s[0] == 0xE2) {
		if ((unsigned char)s[0] == 0xE2) {	/* «−» (U+2212) */
			if ((unsigned char)s[1] == 0x88 && (unsigned char)s[2] == 0x92) {
				neg = 1;
				s += 3;
			} else
				return 0;
		} else
			neg = *s++ == '-';
	}
	for (; *s; s++) {
		int dec_sep = coma ? *s == ',' : (*s == '.' && puntos == 1);

		if (*s >= '0' && *s <= '9') {
			hay = 1;
			if (cifras128(m) < DEC_CIFRAS + 1) {
				m = m * 10 + (*s - '0');
				if (dentro)
					e--;
			} else if (!dentro)
				e++;
			n++;
		} else if (dec_sep) {
			if (dentro)
				return 0;
			dentro = 1;
		} else if (*s == '.' || *s == ' ' || (unsigned char)*s == 0xC2 /* (el espacio duro: 0xC2 0xA0) */ || (unsigned char)*s == 0xA0) {
			continue;	/* los miles */
		} else
			break;
	}
	if (!hay)
		return 0;
	if (*s == 'E' || *s == 'e') {
		int en = 0, k = 0;

		s++;
		if (*s == '+')
			s++;
		else if (*s == '-') {
			en = 1;
			s++;
		}
		if (*s < '0' || *s > '9')
			return 0;
		while (*s >= '0' && *s <= '9') {
			if (k < 100000)
				k = k * 10 + (*s - '0');
			s++;
		}
		e += en ? -k : k;
	}
	while (*s == ' ')
		s++;
	if (*s)
		return 0;
	*a = hecho(neg ? -m : m, e);
	(void)n;
	return a->error == DEC_BIEN;
}

/* las cifras de |m| */
static int cifras_de(int64_t m, char *d)
{
	char t[24];
	int n = 0, i;
	uint64_t u = m < 0 ? (uint64_t)(-(m + 1)) + 1 : (uint64_t)m;

	do {
		t[n++] = (char)('0' + u % 10);
		u /= 10;
	} while (u);
	for (i = 0; i < n; i++)
		d[i] = t[n - 1 - i];
	d[n] = 0;
	return n;
}

void dec_texto(dec a, char *d, int cabe, int max, int miles, int fijos)
{
	char c[24], o[160];
	int n, ent, k = 0, i;

	if (cabe < 2)
		return;
	if (a.error) {
		snprintf(d, (size_t)cabe, "%s", a.error == DEC_DIV0 ? "No se puede dividir entre cero" : a.error == DEC_GRANDE ? "Demasiado grande" : "No existe");
		return;
	}
	if (max > DEC_CIFRAS)
		max = DEC_CIFRAS;
	if (fijos >= 0)
		a = dec_redondea(a, fijos);
	a = dec_significativas(a, max);
	if (a.m == 0) {
		if (fijos > 0) {
			o[k++] = '0';
			o[k++] = ',';
			for (i = 0; i < fijos; i++)
				o[k++] = '0';
			o[k] = 0;
			snprintf(d, (size_t)cabe, "%s", o);
		} else
			snprintf(d, (size_t)cabe, "0");
		return;
	}
	n = cifras_de(a.m, c);
	ent = n + a.e;		/* las cifras de la parte entera (o lo que falta hasta la primera) */
	if (a.m < 0)
		o[k++] = '-';
	if (ent > max || ent < -(max - n) - 3 || ent < -9) {
		/* científica: d,ddddE±x */
		int ex = ent - 1;

		o[k++] = c[0];
		if (n > 1) {
			o[k++] = ',';
			for (i = 1; i < n; i++)
				o[k++] = c[i];
		}
		k += snprintf(o + k, sizeof o - (size_t)k, "E%c%d", ex < 0 ? '-' : '+', ex < 0 ? -ex : ex);
		o[k] = 0;
		snprintf(d, (size_t)cabe, "%s", o);
		return;
	}
	if (ent <= 0) {
		o[k++] = '0';
		o[k++] = ',';
		for (i = 0; i < -ent; i++)
			o[k++] = '0';
		for (i = 0; i < n; i++)
			o[k++] = c[i];
		if (fijos > 0)
			for (i = n - ent; i < fijos; i++)
				o[k++] = '0';
	} else {
		for (i = 0; i < ent; i++) {
			o[k++] = i < n ? c[i] : '0';
			if (miles && (ent - 1 - i) % 3 == 0 && i < ent - 1)
				o[k++] = '.';
		}
		if (n > ent || fijos > 0) {
			int dd = 0;

			o[k++] = ',';
			for (i = ent; i < n; i++, dd++)
				o[k++] = c[i];
			for (; fijos > 0 && dd < fijos; dd++)
				o[k++] = '0';
		}
	}
	o[k] = 0;
	snprintf(d, (size_t)cabe, "%s", o);
}

/* ---- lo que no es exacto ---- */
static dec de_real16(long double x)
{
	return dec_de_real(x, 16);
}

dec dec_pot(dec a, dec b)
{
	int64_t k;

	if (a.error)
		return a;
	if (b.error)
		return b;
	if (dec_entero(b, &k) && k >= -64 && k <= 64) {
		dec r = dec_ent(1), x = a;
		int neg = k < 0;

		if (neg)
			k = -k;
		while (k) {
			if (k & 1)
				r = dec_mul(r, x);
			x = dec_mul(x, x);
			k >>= 1;
		}
		return neg ? dec_div(dec_ent(1), r) : r;
	}
	if (a.m < 0)
		return malo(DEC_MAL);
	if (a.m == 0)
		return b.m > 0 ? dec_cero() : malo(DEC_DIV0);
	return de_real16(powl(dec_real(a), dec_real(b)));
}

dec dec_raiz(dec a)
{
	if (a.error)
		return a;
	if (a.m < 0)
		return malo(DEC_MAL);
	return de_real16(sqrtl(dec_real(a)));
}

dec dec_raiz_n(dec a, dec n)
{
	int64_t k;

	if (a.error)
		return a;
	if (n.error)
		return n;
	if (n.m == 0)
		return malo(DEC_MAL);
	if (a.m < 0) {
		/* la raíz impar de un negativo sí existe */
		if (dec_entero(n, &k) && (k & 1))
			return dec_opuesto(de_real16(powl(-dec_real(a), 1.0L / (long double)k)));
		return malo(DEC_MAL);
	}
	return de_real16(powl(dec_real(a), 1.0L / dec_real(n)));
}

dec dec_fact(dec a)
{
	int64_t n, i;
	dec r = dec_ent(1);

	if (a.error)
		return a;
	if (!dec_entero(a, &n) || n < 0)
		return malo(DEC_MAL);
	if (n > 3000)
		return malo(DEC_GRANDE);
	for (i = 2; i <= n && !r.error; i++)
		r = dec_mul(r, dec_ent(i));
	return r;
}

dec dec_pi(void)
{
	dec r;

	dec_lee("3,14159265358979324", &r);
	return r;
}

dec dec_e(void)
{
	dec r;

	dec_lee("2,71828182845904524", &r);
	return r;
}

dec dec_fun(int cual, dec a, int grados)
{
	long double x, y = 0;
	int trig = cual <= F_TAN;

	if (a.error)
		return a;
	if (trig && grados) {
		/* el ángulo entre 0 y 360 en decimal (exacto), y los de siempre, exactos */
		dec v = a, t360 = dec_ent(360);
		int64_t g;

		if (dec_compara(dec_abs(v), dec_ent(1000000000)) < 0) {
			while (dec_neg(v))
				v = dec_suma(v, t360);
			while (dec_compara(v, t360) >= 0)
				v = dec_resta(v, t360);
		}
		if (dec_entero(v, &g)) {
			if (cual == F_SEN && (g == 0 || g == 180))
				return dec_cero();
			if (cual == F_SEN && g == 90)
				return dec_ent(1);
			if (cual == F_SEN && g == 270)
				return dec_ent(-1);
			if (cual == F_COS && (g == 90 || g == 270))
				return dec_cero();
			if (cual == F_COS && g == 0)
				return dec_ent(1);
			if (cual == F_COS && g == 180)
				return dec_ent(-1);
			if (cual == F_TAN && (g == 0 || g == 180))
				return dec_cero();
			if (cual == F_TAN && (g == 90 || g == 270))
				return malo(DEC_MAL);
			if (cual == F_TAN && (g == 45 || g == 225))
				return dec_ent(1);
			if (cual == F_TAN && (g == 135 || g == 315))
				return dec_ent(-1);
		}
		x = dec_real(v) * 3.14159265358979323846264338327950288L / 180.0L;
	} else
		x = dec_real(a);
	switch (cual) {
	case F_SEN: y = sinl(x); break;
	case F_COS: y = cosl(x); break;
	case F_TAN:
		if (fabsl(cosl(x)) < 1e-18L)
			return malo(DEC_MAL);
		y = tanl(x);
		break;
	case F_ASEN:
		if (x < -1 || x > 1)
			return malo(DEC_MAL);
		y = asinl(x);
		break;
	case F_ACOS:
		if (x < -1 || x > 1)
			return malo(DEC_MAL);
		y = acosl(x);
		break;
	case F_ATAN: y = atanl(x); break;
	case F_LOG:
	case F_LN:
		if (x <= 0)
			return malo(DEC_MAL);
		y = cual == F_LOG ? log10l(x) : logl(x);
		break;
	case F_EXP10: {
		int64_t k;

		if (dec_entero(a, &k) && k > -9000 && k < 9000) {
			dec r;

			r.m = 1;
			r.e = (int)k;
			r.error = 0;
			return r;
		}
		y = powl(10.0L, x);
		break;
	}
	case F_EXP: y = expl(x); break;
	case F_SENH: y = sinhl(x); break;
	case F_COSH: y = coshl(x); break;
	case F_TANH: y = tanhl(x); break;
	}
	if (cual >= F_ASEN && cual <= F_ATAN && grados)
		y = y * 180.0L / 3.14159265358979323846264338327950288L;
	if (trig && fabsl(y) < 1e-16L)
		y = 0;
	return de_real16(y);
}
