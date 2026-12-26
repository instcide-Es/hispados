/* cadena.c - lo mínimo de cadenas para el núcleo: memset, memcpy (gcc los
 * llama solo) y formato(), un printf pequeño en español.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

#define va_start(a, f) __builtin_va_start(a, f)
#define va_arg(a, t)   __builtin_va_arg(a, t)
#define va_end(a)      __builtin_va_end(a)

void *memset(void *d, int c, usize n)
{
	u8 *p = d;
	while (n--)
		*p++ = (u8)c;
	return d;
}

void *memcpy(void *d, const void *s, usize n)
{
	u8 *p = d;
	const u8 *q = s;
	while (n--)
		*p++ = *q++;
	return d;
}

usize largo(const char *s)
{
	usize n = 0;
	while (s[n])
		n++;
	return n;
}

int formato_v(char *b, int n, const char *f, va_list a)
{
	int i = 0;
	/* el argumento se evalúa SIEMPRE (lleva --k o *s++): si no, al
	 * recortar un texto que no cabe el bucle no acababa (fallo de la
	 * 0.0.1/0.0.2, visto en la 0.0.3) */
#define PON(ch) do { char c_ = (char)(ch); if (i < n - 1) b[i] = c_; i++; } while (0)
	for (; *f; f++) {
		if (*f != '%') { PON(*f); continue; }
		f++;
		char relleno = ' ';
		int ancho = 0, largo64 = 0, izquierda = 0;
		if (*f == '-') { izquierda = 1; f++; }
		if (*f == '0') { relleno = '0'; f++; }
		while (*f >= '0' && *f <= '9')
			ancho = ancho * 10 + (*f++ - '0');
		while (*f == 'l') { largo64 = 1; f++; }
		char t[24];
		int k = 0, neg = 0;
		u64 v;
		switch (*f) {
		case 's': {
			const char *s = va_arg(a, const char *);
			if (!s) s = "(nada)";
			int l = 0;	/* en letras: lo de UTF-8 que no empieza, no cuenta */
			for (const char *q = s; *q; q++)
				if ((*q & 0xC0) != 0x80) l++;
			if (!izquierda)
				for (; l < ancho; l++) PON(' ');
			while (*s) PON(*s++);
			if (izquierda)
				for (; l < ancho; l++) PON(' ');
			continue;
		}
		case 'c': PON((char)va_arg(a, int)); continue;
		case '%': PON('%'); continue;
		case 'd': {
			i64 x = largo64 ? va_arg(a, i64) : va_arg(a, int);
			if (x < 0) { neg = 1; v = (u64)-x; } else v = (u64)x;
			do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v);
			break;
		}
		case 'u':
			v = largo64 ? va_arg(a, u64) : va_arg(a, u32);
			do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v);
			break;
		case 'x': case 'X': {
			const char *dig = *f == 'x' ? "0123456789abcdef" : "0123456789ABCDEF";
			v = largo64 ? va_arg(a, u64) : va_arg(a, u32);
			do { t[k++] = dig[v & 15]; v >>= 4; } while (v);
			break;
		}
		default: PON('%'); PON(*f); continue;
		}
		if (neg && relleno == '0') { PON('-'); neg = 0; ancho--; }
		for (int l = k + neg; l < ancho; l++) PON(relleno);
		if (neg) PON('-');
		while (k) PON(t[--k]);
	}
	if (n > 0)
		b[i < n ? i : n - 1] = 0;
	return i < n ? i : n - 1;
#undef PON
}

/* A-1 (etapa 1; antes, a_utf8 de consola.c): aquí para probarla en el
 * anfitrión con ASan (pruebas_anfitrion.c). El margen: antes de cada letra
 * quedan como poco 5 octetos (k + 4 <= tam - 1: la más larga, 4, y el cero),
 * así que b[k] siempre está dentro; al acabar, k <= tam - 1. */
int utf8_de_letras(char *b, int tam, const u32 *lin, int n)
{
	int k = 0;
	if (tam <= 0)
		return 0;
	for (int i = 0; i < n; i++) {
		u32 u = lin[i];
		if (k + 4 > tam - 1)	/* sitio para la letra más larga (4) y el cero final */
			break;
		if (u < 0x80) b[k++] = (char)u;
		else if (u < 0x800) {
			b[k++] = (char)(0xC0 | (u >> 6));
			b[k++] = (char)(0x80 | (u & 63));
		} else if (u < 0x10000) {
			b[k++] = (char)(0xE0 | (u >> 12));
			b[k++] = (char)(0x80 | ((u >> 6) & 63));
			b[k++] = (char)(0x80 | (u & 63));
		} else {
			b[k++] = (char)(0xF0 | ((u >> 18) & 7));
			b[k++] = (char)(0x80 | ((u >> 12) & 63));
			b[k++] = (char)(0x80 | ((u >> 6) & 63));
			b[k++] = (char)(0x80 | (u & 63));
		}
	}
	b[k] = 0;
	return k;
}

int formato(char *b, int n, const char *f, ...)
{
	va_list a;
	va_start(a, f);
	int r = formato_v(b, n, f, a);
	va_end(a);
	return r;
}
