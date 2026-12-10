/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/libc/libc_pentium.c - la biblioteca de C pequeña de la
 * oficina 2 de Hispa-Pentium: lo que los programas traídos de Hispa-64
 * (Presentaciones, Publicaciones, Facturas, Datos, el Lector) piden a la
 * biblioteca de C de siempre y no da comun/so_pentium.c (que ya tiene
 * memcpy, strlen, malloc, sqrt, pow...): printf y familia (con %f, %g y
 * %e), sscanf sencillo, strtod, strtol, qsort, los archivos de stdio
 * (enteros en la memoria al leer; a trozos al escribir: lo de so.h), la
 * hora, y unas pocas de POSIX (mkdir, stat, unlink...) sobre so.h. Las
 * rutas, las de so.h («C:\DOCUMENT\x»); una «/» vale por «\».
 * No hay variables de entorno (getenv da NULL); getpid da el número de la tarea.
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <ctype.h>
#include <sys/stat.h>
#include "so.h"

int errno;

double so_sen(double x);
double so_ln(double x);
double so_atan2(double y, double x);
double so_pot(double x, double y);

/* ---- las cadenas ---- */
size_t strnlen(const char *s, size_t n)
{
	size_t i = 0;

	while (i < n && s[i])
		i++;
	return i;
}

char *strncpy(char *d, const char *o, size_t n)
{
	size_t i = 0;

	for (; i < n && o[i]; i++)
		d[i] = o[i];
	for (; i < n; i++)
		d[i] = 0;
	return d;
}

char *strcat(char *d, const char *o)
{
	strcpy(d + strlen(d), o);
	return d;
}

char *strncat(char *d, const char *o, size_t n)
{
	size_t k = strlen(d), i = 0;

	for (; i < n && o[i]; i++)
		d[k + i] = o[i];
	d[k + i] = 0;
	return d;
}

char *strdup(const char *s)
{
	size_t n = strlen(s) + 1;
	char *d = malloc(n);

	if (d)
		memcpy(d, s, n);
	return d;
}

char *strndup(const char *s, size_t n)
{
	size_t k = strnlen(s, n);
	char *d = malloc(k + 1);

	if (d) {
		memcpy(d, s, k);
		d[k] = 0;
	}
	return d;
}

int strcasecmp(const char *a, const char *b)
{
	for (;; a++, b++) {
		int x = tolower((unsigned char)*a), y = tolower((unsigned char)*b);

		if (x != y || !x)
			return x - y;
	}
}

int strncasecmp(const char *a, const char *b, size_t n)
{
	for (; n; a++, b++, n--) {
		int x = tolower((unsigned char)*a), y = tolower((unsigned char)*b);

		if (x != y || !x)
			return x - y;
	}
	return 0;
}

size_t strspn(const char *s, const char *c)
{
	size_t n = 0;

	while (s[n] && strchr(c, s[n]))
		n++;
	return n;
}

size_t strcspn(const char *s, const char *c)
{
	size_t n = 0;

	while (s[n] && !strchr(c, s[n]))
		n++;
	return n;
}

char *strpbrk(const char *s, const char *c)
{
	s += strcspn(s, c);
	return *s ? (char *)s : NULL;
}

char *strerror(int e)
{
	(void)e;
	return "no se puede";
}

/* ---- los números ---- */
long labs(long x) { return x < 0 ? -x : x; }
long long llabs(long long x) { return x < 0 ? -x : x; }

static int cifra(int c, int base)
{
	int v = isdigit(c) ? c - '0' : isalpha(c) ? tolower(c) - 'a' + 10 : 99;

	return v < base ? v : -1;
}

unsigned long long strtoull(const char *s, char **fin, int base)
{
	const char *p = s, *ini;
	unsigned long long v = 0;
	int neg = 0;

	while (isspace((unsigned char)*p))
		p++;
	if (*p == '+' || *p == '-')
		neg = *p++ == '-';
	if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X') && cifra((unsigned char)p[2], 16) >= 0) {
		p += 2;
		base = 16;
	} else if (base == 0)
		base = p[0] == '0' ? 8 : 10;
	ini = p;
	while (cifra((unsigned char)*p, base) >= 0)
		v = v * (unsigned)base + (unsigned)cifra((unsigned char)*p++, base);
	if (fin)
		*fin = (char *)(p == ini ? s : p);
	return neg ? (unsigned long long)(-(long long)v) : v;
}

long long strtoll(const char *s, char **fin, int base) { return (long long)strtoull(s, fin, base); }
long strtol(const char *s, char **fin, int base) { return (long)strtoll(s, fin, base); }
unsigned long strtoul(const char *s, char **fin, int base) { return (unsigned long)strtoull(s, fin, base); }
int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }
long long atoll(const char *s) { return strtoll(s, NULL, 10); }

static double diez_a(int e)
{
	double r = 1, b = 10;
	int n = e < 0 ? -e : e;

	while (n) {
		if (n & 1)
			r *= b;
		b *= b;
		n >>= 1;
	}
	return e < 0 ? 1 / r : r;
}

double strtod(const char *s, char **fin)
{
	const char *p = s, *ini;
	long double v = 0;
	int neg = 0, e = 0, hay = 0;

	while (isspace((unsigned char)*p))
		p++;
	if (*p == '+' || *p == '-')
		neg = *p++ == '-';
	ini = p;
	while (isdigit((unsigned char)*p)) {
		v = v * 10 + (*p++ - '0');
		hay = 1;
	}
	if (*p == '.') {
		p++;
		while (isdigit((unsigned char)*p)) {
			v = v * 10 + (*p++ - '0');
			e--;
			hay = 1;
		}
	}
	if (!hay) {
		if (fin)
			*fin = (char *)s;
		return 0;
	}
	(void)ini;
	if (*p == 'e' || *p == 'E') {
		const char *q = p + 1;
		int ne = 0, x = 0;

		if (*q == '+' || *q == '-')
			ne = *q++ == '-';
		if (isdigit((unsigned char)*q)) {
			while (isdigit((unsigned char)*q) && x < 10000)
				x = x * 10 + (*q++ - '0');
			e += ne ? -x : x;
			p = q;
		}
	}
	if (fin)
		*fin = (char *)p;
	if (e > 330)
		e = 330;
	if (e < -400)
		e = -400;
	/* (en dos veces: 10^-400 sería 0) */
	if (e < -300) {
		v *= (long double)diez_a(-300);
		e += 300;
	}
	v = e < 0 ? v / (long double)diez_a(-e) : v * (long double)diez_a(e);
	return (double)(neg ? -v : v);
}

double atof(const char *s) { return strtod(s, NULL); }

/* ---- qsort: montones (sin memoria aparte, sin recursión) ---- */
static void cambia(char *a, char *b, size_t t)
{
	while (t--) {
		char c = *a;

		*a++ = *b;
		*b++ = c;
	}
}

static void hunde(char *v, size_t i, size_t n, size_t t, int (*cmp)(const void *, const void *))
{
	for (;;) {
		size_t h = 2 * i + 1;

		if (h >= n)
			return;
		if (h + 1 < n && cmp(v + h * t, v + (h + 1) * t) < 0)
			h++;
		if (cmp(v + i * t, v + h * t) >= 0)
			return;
		cambia(v + i * t, v + h * t, t);
		i = h;
	}
}

void qsort(void *base, size_t n, size_t t, int (*cmp)(const void *, const void *))
{
	char *v = base;
	size_t i;

	if (n < 2 || !t)
		return;
	for (i = n / 2; i-- > 0;)
		hunde(v, i, n, t, cmp);
	for (i = n - 1; i > 0; i--) {
		cambia(v, v + i * t, t);
		hunde(v, 0, i, t, cmp);
	}
}

/* ---- lo del sistema que aquí no hay ---- */
char *getenv(const char *n)
{
	(void)n;
	return NULL;
}

int setenv(const char *n, const char *v, int s)
{
	(void)n;
	(void)v;
	(void)s;
	return 0;
}

/* (revisión 10/12/2026) el número de la tarea (la llamada 5): antes, 1
 * siempre, y dos programas que guardaban el mismo archivo a la vez
 * escribían los dos en «X.1.tmp» (o64_escribe) */
int getpid(void)
{
	unsigned r;

	__asm__ volatile("int $0x80" : "=a"(r) : "a"(5), "b"(0), "c"(0), "d"(0) : "memory");
	return r >= 0xFFFFFFF0u || r == 0 ? 1 : (int)(r & 0x7FFFFFFF);
}
int getuid(void) { return 0; }

void exit(int c)
{
	fflush(stdout);
	__asm__ volatile("int $0x80" : : "a"(2), "b"(c));
	for (;;)
		;
}

void abort(void)
{
	so_dice("abort()\n");
	exit(3);
}

static unsigned semilla = 12345;
void srand(unsigned s) { semilla = s; }
int rand(void)
{
	semilla = semilla * 1103515245u + 12345u;
	return (int)(semilla >> 1);
}

/* ---- las matemáticas (el x87, con lo de so_pentium.c) ---- */
double sin(double x) { return so_sen(x); }
double tan(double x) { return so_sen(x) / cos(x); }
double atan2(double y, double x) { return so_atan2(y, x); }
double atan(double x) { return so_atan2(x, 1); }
double asin(double x) { return so_atan2(x, sqrt(1 - x * x)); }
double log(double x) { return so_ln(x); }
double log10(double x) { return so_ln(x) / 2.302585092994046; }
double log2(double x) { return so_ln(x) / 0.6931471805599453; }
double exp(double x) { return so_pot(2.718281828459045, x); }
double trunc(double x) { return x < 0 ? ceil(x) : floor(x); }
double round(double x) { return x < 0 ? -floor(-x + 0.5) : floor(x + 0.5); }
long lround(double x) { return (long)round(x); }

double ldexp(double x, int e)
{
	while (e > 0) {
		int k = e > 30 ? 30 : e;

		x *= (double)(1u << k);
		e -= k;
	}
	while (e < 0) {
		int k = -e > 30 ? 30 : -e;

		x /= (double)(1u << k);
		e += k;
	}
	return x;
}

float sqrtf(float x) { return (float)sqrt(x); }
float floorf(float x) { return (float)floor(x); }
float ceilf(float x) { return (float)ceil(x); }
float fabsf(float x) { return x < 0 ? -x : x; }
float cosf(float x) { return (float)cos(x); }
float sinf(float x) { return (float)sin(x); }
float powf(float x, float y) { return (float)pow(x, y); }
float fmodf(float x, float y) { return (float)fmod(x, y); }
float acosf(float x) { return (float)acos(x); }
float atan2f(float y, float x) { return (float)atan2(y, x); }
float roundf(float x) { return (float)round(x); }

/* ---- printf ---- */
typedef struct {
	char *d;
	size_t cabe, n;		/* n: lo que haría falta */
} salida;

static void pon(salida *s, int c)
{
	if (s->n + 1 < s->cabe)
		s->d[s->n] = (char)c;
	s->n++;
}

static void rellena(salida *s, int c, int n)
{
	while (n-- > 0)
		pon(s, c);
}

/* un número ya en letras (t, de n), con el signo, el ancho y los ceros */
static void pon_numero(salida *s, const char *pre, const char *t, int n, int ancho, int izq, int ceros)
{
	int np = (int)strlen(pre), hueco = ancho - np - n;

	if (!izq && !ceros)
		rellena(s, ' ', hueco);
	while (*pre)
		pon(s, *pre++);
	if (!izq && ceros)
		rellena(s, '0', hueco);
	while (n--)
		pon(s, *t++);
	if (izq)
		rellena(s, ' ', hueco);
}

/* un real en letras: «f» (prec decimales), «e» o «g». En t (cabe 400): da el largo */
static int real_txt(double v, int prec, int conv, int alt, char *t)
{
	int n = 0, e10 = 0, i, mayus = conv == 'E' || conv == 'G' || conv == 'F';
	long double x = v;
	char cif[40];
	int nc = 0;

	conv = tolower(conv);
	if (isnan(v)) {
		strcpy(t, mayus ? "NAN" : "nan");
		return 3;
	}
	if (isinf(v)) {
		strcpy(t, mayus ? "INF" : "inf");
		return 3;
	}
	if (prec < 0)
		prec = 6;
	if (prec > 60)
		prec = 60;
	if (conv == 'f' && x < 1e18L) {
		/* la parte entera, exacta en 64 bits; los decimales, de uno en uno */
		long double ent_d;
		uint64_t ent;
		long double fr;
		char dec[64];

		ent = (uint64_t)x;
		fr = x - (long double)ent;
		for (i = 0; i < prec; i++) {
			int c;

			fr *= 10;
			c = (int)fr;
			if (c > 9)
				c = 9;
			dec[i] = (char)('0' + c);
			fr -= c;
		}
		/* redondear (al más cercano) */
		if (fr >= 0.5L) {
			for (i = prec - 1; i >= 0; i--) {
				if (dec[i] < '9') {
					dec[i]++;
					break;
				}
				dec[i] = '0';
			}
			if (i < 0)
				ent++;
		}
		(void)ent_d;
		{
			char e[24];
			int ne = 0;

			do {
				e[ne++] = (char)('0' + ent % 10);
				ent /= 10;
			} while (ent);
			while (ne)
				t[n++] = e[--ne];
		}
		if (prec || alt)
			t[n++] = '.';
		memcpy(t + n, dec, (size_t)prec);
		n += prec;
		t[n] = 0;
		return n;
	}
	/* con exponente: 18 cifras de sobra */
	if (x != 0) {
		while (x >= 10) {
			x /= 10;
			e10++;
		}
		while (x < 1) {
			x *= 10;
			e10--;
		}
	}
	{
		int cuantas = conv == 'f' ? prec + e10 + 1 : conv == 'e' ? prec + 1 : (prec ? prec : 1);
		long double y = x;

		if (cuantas > 18)
			cuantas = 18;
		if (cuantas < 1)
			cuantas = 1;
		for (i = 0; i < cuantas; i++) {
			int c = (int)y;

			if (c > 9)
				c = 9;
			cif[nc++] = (char)('0' + c);
			y = (y - c) * 10;
		}
		if (y >= 5) {
			for (i = nc - 1; i >= 0; i--) {
				if (cif[i] < '9') {
					cif[i]++;
					break;
				}
				cif[i] = '0';
			}
			if (i < 0) {
				memmove(cif + 1, cif, (size_t)nc - 1);
				cif[0] = '1';
				e10++;
			}
		}
	}
	if (conv == 'g') {
		int p = prec ? prec : 1;

		if (e10 < -4 || e10 >= p) {
			conv = 'e';
			prec = p - 1;
		} else {
			conv = 'F';	/* (fijo con las cifras de cif) */
			prec = p - 1 - e10;
		}
		if (!alt) {
			/* sin los ceros del final */
			while (nc > 1 && cif[nc - 1] == '0')
				nc--;
			if (conv == 'e')
				prec = nc - 1;
			else if (prec > nc - 1 - e10)
				prec = nc - 1 - e10 > 0 ? nc - 1 - e10 : 0;
		}
	}
	if (conv == 'e') {
		t[n++] = cif[0];
		if (prec || alt)
			t[n++] = '.';
		for (i = 1; i <= prec; i++)
			t[n++] = i < nc ? cif[i] : '0';
		t[n++] = mayus ? 'E' : 'e';
		t[n++] = e10 < 0 ? '-' : '+';
		if (e10 < 0)
			e10 = -e10;
		if (e10 >= 100)
			t[n++] = (char)('0' + e10 / 100);
		t[n++] = (char)('0' + e10 / 10 % 10);
		t[n++] = (char)('0' + e10 % 10);
	} else {
		/* fijo, con las cifras de cif y ceros donde no llegan */
		if (e10 < 0)
			t[n++] = '0';
		else
			for (i = 0; i <= e10 && n < 330; i++)
				t[n++] = i < nc ? cif[i] : '0';
		if (prec || alt)
			t[n++] = '.';
		for (i = 0; i < prec && n < 390; i++) {
			int k = e10 + 1 + i;

			t[n++] = k < 0 ? '0' : k < nc ? cif[k] : '0';
		}
	}
	t[n] = 0;
	return n;
}

int vsnprintf(char *d, size_t cabe, const char *f, va_list a)
{
	salida s = { d, cabe, 0 };

	for (; *f; f++) {
		int izq = 0, ceros = 0, mas = 0, esp = 0, alt = 0, ancho = 0, prec = -1, largo = 0;
		char t[400], pre[4] = "";

		if (*f != '%') {
			pon(&s, *f);
			continue;
		}
		f++;
		for (;; f++) {
			if (*f == '-')
				izq = 1;
			else if (*f == '0')
				ceros = 1;
			else if (*f == '+')
				mas = 1;
			else if (*f == ' ')
				esp = 1;
			else if (*f == '#')
				alt = 1;
			else
				break;
		}
		if (*f == '*') {
			ancho = va_arg(a, int);
			if (ancho < 0) {
				izq = 1;
				ancho = -ancho;
			}
			f++;
		} else
			while (isdigit((unsigned char)*f))
				ancho = ancho * 10 + (*f++ - '0');
		if (*f == '.') {
			f++;
			prec = 0;
			if (*f == '*') {
				prec = va_arg(a, int);
				f++;
			} else
				while (isdigit((unsigned char)*f))
					prec = prec * 10 + (*f++ - '0');
		}
		for (;; f++) {
			if (*f == 'l')
				largo++;
			else if (*f == 'h')
				largo--;
			else if (*f == 'z' || *f == 't')
				largo = 1;
			else if (*f == 'j' || *f == 'L' || *f == 'q')
				largo = 2;
			else
				break;
		}
		switch (*f) {
		case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': case 'p': {
			unsigned long long v;
			int base = *f == 'x' || *f == 'X' || *f == 'p' ? 16 : *f == 'o' ? 8 : 10, n = 0, k;
			const char *cifras = *f == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
			char r[24];

			if (*f == 'p') {
				v = (uintptr_t)va_arg(a, void *);
				strcpy(pre, "0x");
			} else if (*f == 'd' || *f == 'i') {
				long long x = largo >= 2 ? va_arg(a, long long) : largo == 1 ? va_arg(a, long) : va_arg(a, int);

				if (largo == -1)
					x = (short)x;
				else if (largo <= -2)
					x = (signed char)x;
				if (x < 0) {
					strcpy(pre, "-");
					v = (unsigned long long)(-(x + 1)) + 1;
				} else {
					v = (unsigned long long)x;
					if (mas)
						strcpy(pre, "+");
					else if (esp)
						strcpy(pre, " ");
				}
			} else {
				v = largo >= 2 ? va_arg(a, unsigned long long) : largo == 1 ? va_arg(a, unsigned long) : va_arg(a, unsigned);
				if (largo == -1)
					v = (unsigned short)v;
				else if (largo <= -2)
					v = (unsigned char)v;
				if (alt && base == 16 && v)
					strcpy(pre, *f == 'X' ? "0X" : "0x");
			}
			do {
				r[n++] = cifras[v % (unsigned)base];
				v /= (unsigned)base;
			} while (v);
			if (prec == 0 && n == 1 && r[0] == '0')
				n = 0;
			k = 0;
			while (prec > n + k && k < 300)
				t[k++] = '0';
			while (n)
				t[k++] = r[--n];
			pon_numero(&s, pre, t, k, ancho, izq, ceros && prec < 0);
			break;
		}
		case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': {
			double v = va_arg(a, double);
			int n;

			if (v < 0 || (v == 0 && 1 / v < 0)) {
				strcpy(pre, "-");
				v = -v;
			} else if (mas)
				strcpy(pre, "+");
			else if (esp)
				strcpy(pre, " ");
			n = real_txt(v, prec, *f, alt, t);
			pon_numero(&s, pre, t, n, ancho, izq, ceros && !isnan(v) && !isinf(v));
			break;
		}
		case 'c':
			t[0] = (char)va_arg(a, int);
			pon_numero(&s, "", t, 1, ancho, izq, 0);
			break;
		case 's': {
			const char *p = va_arg(a, const char *);
			int n;

			if (!p)
				p = "(null)";
			n = (int)(prec >= 0 ? strnlen(p, (size_t)prec) : strlen(p));
			pon_numero(&s, "", p, n, ancho, izq, 0);
			break;
		}
		case 'n':
			*va_arg(a, int *) = (int)s.n;
			break;
		case '%':
			pon(&s, '%');
			break;
		case 0:
			f--;
			break;
		default:
			pon(&s, '%');
			pon(&s, *f);
		}
	}
	if (cabe)
		d[s.n < cabe ? s.n : cabe - 1] = 0;
	return (int)s.n;
}

int vsprintf(char *d, const char *f, va_list a)
{
	return vsnprintf(d, 0x7FFFFFFF, f, a);
}

int snprintf(char *d, size_t n, const char *f, ...)
{
	va_list a;
	int r;

	va_start(a, f);
	r = vsnprintf(d, n, f, a);
	va_end(a);
	return r;
}

int sprintf(char *d, const char *f, ...)
{
	va_list a;
	int r;

	va_start(a, f);
	r = vsnprintf(d, 0x7FFFFFFF, f, a);
	va_end(a);
	return r;
}

/* ---- sscanf: %d %i %u %x %ld %lld %f %lf %s %c %n %[...] no; lo justo ---- */
int sscanf(const char *s, const char *f, ...)
{
	va_list a;
	int n = 0;
	const char *s0 = s;

	va_start(a, f);
	for (; *f; f++) {
		if (isspace((unsigned char)*f)) {
			while (isspace((unsigned char)*s))
				s++;
			continue;
		}
		if (*f != '%') {
			if (*s != *f)
				break;
			s++;
			continue;
		}
		f++;
		{
			int largo = 0, quita = 0, ancho = 0;
			char *fin;

			if (*f == '*') {
				quita = 1;
				f++;
			}
			while (isdigit((unsigned char)*f))
				ancho = ancho * 10 + (*f++ - '0');
			while (*f == 'l' || *f == 'h' || *f == 'z') {
				largo += *f == 'l' ? 1 : *f == 'h' ? -1 : 0;
				f++;
			}
			if (*f == 'n') {
				*va_arg(a, int *) = (int)(s - s0);
				continue;
			}
			if (*f == '%') {
				if (*s != '%')
					break;
				s++;
				continue;
			}
			if (*f != 'c')
				while (isspace((unsigned char)*s))
					s++;
			if (!*s)
				break;
			switch (*f) {
			case 'd': case 'i': case 'u': case 'x': case 'X': {
				long long v = strtoll(s, &fin, *f == 'x' || *f == 'X' ? 16 : *f == 'i' ? 0 : 10);

				if (fin == s)
					goto fuera;
				s = fin;
				if (quita)
					break;
				if (largo >= 2)
					*va_arg(a, long long *) = v;
				else if (largo == 1)
					*va_arg(a, long *) = (long)v;
				else if (largo == -1)
					*va_arg(a, short *) = (short)v;
				else
					*va_arg(a, int *) = (int)v;
				n++;
				break;
			}
			case 'f': case 'g': case 'e': {
				double v = strtod(s, &fin);

				if (fin == s)
					goto fuera;
				s = fin;
				if (quita)
					break;
				if (largo >= 1)
					*va_arg(a, double *) = v;
				else
					*va_arg(a, float *) = (float)v;
				n++;
				break;
			}
			case 's': {
				char *d = quita ? NULL : va_arg(a, char *);
				int k = 0;

				while (*s && !isspace((unsigned char)*s) && (!ancho || k < ancho)) {
					if (d)
						d[k] = *s;
					k++;
					s++;
				}
				if (d) {
					d[k] = 0;
					n++;
				}
				break;
			}
			case 'c': {
				char *d = quita ? NULL : va_arg(a, char *);

				if (d) {
					*d = *s;
					n++;
				}
				s++;
				break;
			}
			default:
				goto fuera;
			}
		}
	}
fuera:
	va_end(a);
	return n;
}

/* ---- los archivos ---- */
struct ofi_FILE {
	int clase;		/* 1 de leer (entero en la memoria); 2 de escribir; 3 lo que se dice (stdout y stderr) */
	u8 *d;
	u32 n, pos;
	void *f;
	int mal, fin;
	char linea[600];	/* (lo que se dice: hasta el salto de línea) */
	u32 nl;
};
static struct ofi_FILE f_salida = { 3 }, f_errores = { 3 }, f_entrada = { 1 };
FILE *stdout = &f_salida, *stderr = &f_errores, *stdin = &f_entrada;

static void ruta_so(const char *r, char *d, u32 cabe)
{
	u32 i;

	for (i = 0; r[i] && i + 1 < cabe; i++)
		d[i] = r[i] == '/' ? '\\' : r[i];
	d[i] = 0;
}

FILE *fopen(const char *ruta, const char *modo)
{
	char r[600];
	FILE *f = calloc(1, sizeof *f);

	if (!f)
		return NULL;
	ruta_so(ruta, r, sizeof r);
	if (modo[0] == 'r') {
		f->clase = 1;
		f->d = so_lee_archivo(r, &f->n, 64u << 20, NULL);
		if (!f->d) {
			free(f);
			errno = ENOENT;
			return NULL;
		}
		return f;
	}
	f->clase = 2;
	if (modo[0] == 'a') {
		/* añadir: lo que había, otra vez, y seguir */
		u32 n = 0;
		u8 *antes = so_lee_archivo(r, &n, 64u << 20, NULL);

		f->f = so_crea(r, NULL);
		if (f->f && antes && n && so_escribe(f->f, antes, n))
			f->mal = 1;
		so_suelta(antes);
	} else
		f->f = so_crea(r, NULL);
	if (!f->f) {
		free(f);
		errno = EINVAL;
		return NULL;
	}
	return f;
}

static void suelta_linea(FILE *f)
{
	if (f->nl) {
		f->linea[f->nl] = 0;
		so_dice(f->linea);
		f->nl = 0;
	}
}

int fflush(FILE *f)
{
	if (!f) {
		suelta_linea(stdout);
		suelta_linea(stderr);
	} else if (f->clase == 3)
		suelta_linea(f);
	return 0;
}

int fclose(FILE *f)
{
	int r = 0;

	if (!f || f->clase == 3)
		return fflush(f);
	if (f->clase == 2) {
		if (so_cierra(f->f) || f->mal)
			r = EOF;
	} else
		so_suelta(f->d);
	free(f);
	return r;
}

size_t fwrite(const void *d, size_t t, size_t n, FILE *f)
{
	size_t total = t * n, i;

	if (!total)
		return 0;
	if (f->clase == 3) {
		const char *p = d;

		for (i = 0; i < total; i++) {
			f->linea[f->nl++] = p[i];
			if (p[i] == '\n' || f->nl >= sizeof f->linea - 1)
				suelta_linea(f);
		}
		return n;
	}
	if (f->clase != 2 || f->mal)
		return 0;
	if (so_escribe(f->f, d, (u32)total)) {
		f->mal = 1;
		return 0;
	}
	f->pos += (u32)total;
	return n;
}

size_t fread(void *d, size_t t, size_t n, FILE *f)
{
	size_t total = t * n;

	if (f->clase != 1 || !t || !f->d)
		return 0;
	if (total > f->n - f->pos) {
		total = (f->n - f->pos) / t * t;
		f->fin = 1;
	}
	memcpy(d, f->d + f->pos, total);
	f->pos += (u32)total;
	return total / t;
}

int fgetc(FILE *f)
{
	if (f->clase != 1 || !f->d || f->pos >= f->n) {
		f->fin = 1;
		return EOF;
	}
	return f->d[f->pos++];
}

char *fgets(char *d, int n, FILE *f)
{
	int k = 0;

	if (f->clase != 1 || !f->d || n < 2 || f->pos >= f->n) {
		f->fin = 1;
		return NULL;
	}
	while (k < n - 1 && f->pos < f->n) {
		char c = (char)f->d[f->pos++];

		d[k++] = c;
		if (c == '\n')
			break;
	}
	d[k] = 0;
	return d;
}

int fputc(int c, FILE *f)
{
	char x = (char)c;

	return fwrite(&x, 1, 1, f) == 1 ? c : EOF;
}

int fputs(const char *s, FILE *f)
{
	size_t n = strlen(s);

	return !n || fwrite(s, 1, n, f) == n ? 0 : EOF;
}

int putchar(int c) { return fputc(c, stdout); }

int puts(const char *s)
{
	fputs(s, stdout);
	return fputc('\n', stdout);
}

int feof(FILE *f) { return f->fin; }
int ferror(FILE *f) { return f->mal; }

int fseek(FILE *f, long d, int desde)
{
	long p;

	if (f->clase != 1)
		return -1;
	p = desde == SEEK_SET ? d : desde == SEEK_CUR ? (long)f->pos + d : (long)f->n + d;
	if (p < 0 || (u32)p > f->n)
		return -1;
	f->pos = (u32)p;
	f->fin = 0;
	return 0;
}

long ftell(FILE *f) { return (long)f->pos; }

int vfprintf(FILE *f, const char *fm, va_list a)
{
	char t[1024], *g = t;
	va_list b;
	int n;

	va_copy(b, a);
	n = vsnprintf(t, sizeof t, fm, a);
	if (n >= (int)sizeof t) {
		g = malloc((size_t)n + 1);
		if (!g) {
			va_end(b);
			return -1;
		}
		vsnprintf(g, (size_t)n + 1, fm, b);
	}
	va_end(b);
	fwrite(g, 1, (size_t)n, f);
	if (g != t)
		free(g);
	return n;
}

int fprintf(FILE *f, const char *fm, ...)
{
	va_list a;
	int n;

	va_start(a, fm);
	n = vfprintf(f, fm, a);
	va_end(a);
	return n;
}

int printf(const char *fm, ...)
{
	va_list a;
	int n;

	va_start(a, fm);
	n = vfprintf(stdout, fm, a);
	va_end(a);
	return n;
}

int remove(const char *ruta)
{
	char r[600];

	ruta_so(ruta, r, sizeof r);
	return so_borra(r) ? -1 : 0;
}

int unlink(const char *ruta) { return remove(ruta); }

/* (como en POSIX: si «a» ya está, se pisa) */
int rename(const char *de, const char *a)
{
	char r[600], s[600];

	ruta_so(de, r, sizeof r);
	ruta_so(a, s, sizeof s);
	if (so_existe(s) == 1)
		so_borra(s);
	return so_renombra(r, s) ? -1 : 0;
}

int stat(const char *ruta, struct stat *st)
{
	char r[600];
	int e;

	ruta_so(ruta, r, sizeof r);
	e = so_existe(r);
	if (!e) {
		errno = ENOENT;
		return -1;
	}
	st->st_mode = e;
	st->st_size = 0;
	return 0;
}

int access(const char *ruta, int m)
{
	struct stat st;

	(void)m;
	return stat(ruta, &st);
}

int mkdir(const char *ruta, int m)
{
	char r[600];

	(void)m;
	ruta_so(ruta, r, sizeof r);
	return so_haz_carpeta(r) ? -1 : 0;
}

/* ---- la hora (la del sistema es la local: como si fuera UTC) ---- */
static long long dias_de(int a, int m, int d)
{
	long long y = a - (m <= 2), era = (y >= 0 ? y : y - 399) / 400;
	long long yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;

	return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

time_t time(time_t *t)
{
	int a, m, d, h, mi, s;
	time_t r;

	so_ahora(&a, &m, &d, &h, &mi, &s);
	r = dias_de(a, m, d) * 86400 + h * 3600 + mi * 60 + s;
	if (t)
		*t = r;
	return r;
}

struct tm *gmtime_r(const time_t *t, struct tm *m)
{
	long long dias = *t / 86400, r = *t % 86400, z, era, doe, yoe, doy, mp;
	int a, me;

	if (r < 0) {
		r += 86400;
		dias--;
	}
	memset(m, 0, sizeof *m);
	m->tm_hour = (int)(r / 3600);
	m->tm_min = (int)(r % 3600 / 60);
	m->tm_sec = (int)(r % 60);
	m->tm_wday = (int)(((dias % 7) + 11) % 7);
	z = dias + 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe = z - era * 146097;
	yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	mp = (5 * doy + 2) / 153;
	m->tm_mday = (int)(doy - (153 * mp + 2) / 5 + 1);
	me = (int)(mp < 10 ? mp + 3 : mp - 9);
	a = (int)(yoe + era * 400 + (me <= 2));
	m->tm_mon = me - 1;
	m->tm_year = a - 1900;
	m->tm_yday = (int)(dias - dias_de(a, 1, 1));
	return m;
}

struct tm *localtime_r(const time_t *t, struct tm *m) { return gmtime_r(t, m); }

struct tm *localtime(const time_t *t)
{
	static struct tm m;

	return gmtime_r(t, &m);
}

time_t mktime(struct tm *m)
{
	time_t t = dias_de(m->tm_year + 1900, m->tm_mon + 1, m->tm_mday) * 86400 + m->tm_hour * 3600 + m->tm_min * 60 + m->tm_sec;

	gmtime_r(&t, m);
	return t;
}

/* ---- (Datos: SQLite) las hiperbólicas, con exp y log ---- */
double cosh(double x)
{
	double e = exp(fabs(x));

	return (e + 1 / e) / 2;
}

double sinh(double x)
{
	double a = fabs(x), e, r;

	/* (cerca de 0, e - 1/e pierde las cifras: la serie) */
	if (a < 1e-4)
		return x + x * x * x / 6;
	e = exp(a);
	r = (e - 1 / e) / 2;
	return x < 0 ? -r : r;
}

double tanh(double x)
{
	double a = fabs(x), e, r;

	if (a > 20)
		return x < 0 ? -1 : 1;
	if (a < 1e-4)
		return x - x * x * x / 3;
	e = exp(2 * a);
	r = (e - 1) / (e + 1);
	return x < 0 ? -r : r;
}

double acosh(double x)
{
	return log(x + sqrt(x * x - 1));
}

double asinh(double x)
{
	double a = fabs(x), r;

	if (a < 1e-4)
		return x - x * x * x / 6;
	r = log(a + sqrt(a * a + 1));
	return x < 0 ? -r : r;
}

double atanh(double x)
{
	if (fabs(x) < 1e-4)
		return x + x * x * x / 3;
	return log((1 + x) / (1 - x)) / 2;
}
