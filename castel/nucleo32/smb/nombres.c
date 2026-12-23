/* nombres.c - SMB.BIN: la 437 de Hispa <-> UTF-16 y el nombre corto (lo
 * mismo que castel/nucleo32/nombres.cas; la tabla es la de
 * tools/hispa437.py). UTF-8 (RFC 3629) para los nombres de mDNS.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "nombres.h"

void *memcpy(void *, const void *, size_t);

size_t strlen(const char *);

static const u16 tabla437[128] = {
	0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
	0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
	0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA, 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
	0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x2563, 0x2551, 0x2557, 0x255D, 0x00C8, 0x00CA, 0x2510,
	0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x00CB, 0x00CC, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x00CD,
	0x00CE, 0x00CF, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D9, 0x00DA, 0x00DB, 0x2518, 0x250C, 0x2588, 0x2584, 0x00E3, 0x00F5, 0x2580,
	0x03B1, 0x00DF, 0x0152, 0x03C0, 0x03A3, 0x0153, 0x00B5, 0x00A9, 0x00AE, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
	0x2261, 0x00B1, 0x2265, 0x2264, 0x20AC, 0x2026, 0x00F7, 0x2248, 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0 };

u16 de_437(u8 c)
{
	return c < 0x80 ? c : tabla437[c - 0x80];
}

static int busca_437(u32 u)
{
	int i;

	if (u < 0x80)
		return (int)u;
	for (i = 0; i < 128; i++)
		if (tabla437[i] == u)
			return i + 0x80;
	return -1;
}

u8 a_437(u32 u)
{
	int k;

	if (u < 0x20 || u == 0x7F)
		return '_';
	k = busca_437(u);
	if (k >= 0)
		return (u8)k;
	if (u >= 0xC0 && u <= 0xDE && u != 0xD7) {
		k = busca_437(u + 0x20);
		if (k >= 0)
			return (u8)k;
	}
	return '_';
}

u8 mayus_437(u8 c)
{
	if (c >= 'a' && c <= 'z')
		return c - 32;
	switch (c) {
	case 0xA4: return 0xA5;	/* ñ */
	case 0x87: return 0x80;	/* ç */
	case 0x81: return 0x9A;	/* ü */
	case 0x82: return 0x90;	/* é */
	case 0x84: return 0x8E;	/* ä */
	case 0x94: return 0x99;	/* ö */
	case 0x86: return 0x8F;	/* å */
	case 0x91: return 0x92;	/* æ */
	}
	return c;
}

int iguales_437(const char *a, const char *b)
{
	while (*a && mayus_437((u8)*a) == mayus_437((u8)*b))
		a++, b++;
	return !*a && !*b;
}

u16 mayus_utf16(u16 c)
{
	if (c >= 'a' && c <= 'z')
		return c - 32;
	if (c >= 0xE0 && c <= 0xFE && c != 0xF7)
		return c - 32;
	return c;
}

int a_utf16(const char *t, u16 *d, int cabe)
{
	int n = 0;

	while (*t) {
		if (n >= cabe)
			return -1;
		d[n++] = de_437((u8)*t++);
	}
	return n;
}

int ruta_utf16(const char *t, u8 *d, int cabe)
{
	int n = 0;

	while (*t == '\\' || *t == '/')
		t++;
	while (*t) {
		u16 c = de_437((u8)*t++);
		if (c == '/')
			c = '\\';
		if (n + 2 > cabe)
			return -1;
		d[n++] = (u8)c, d[n++] = (u8)(c >> 8);
	}
	/* sin la barra del final («\CARPETA\» es «CARPETA») */
	while (n >= 2 && d[n - 2] == '\\' && d[n - 1] == 0)
		n -= 2;
	return n;
}

void utf16_a_437(const u8 *u, int n, char *d, int cabe)
{
	int i = 0, k = 0;

	if (cabe <= 0)
		return;
	while (i + 1 < n && k + 1 < cabe) {
		u16 c = (u16)(u[i] | u[i + 1] << 8);
		if (c >= 0xD800 && c < 0xDC00 && i + 3 < n) {
			d[k++] = '_';		/* una pareja: fuera del plano básico */
			i += 4;
		} else {
			d[k++] = (char)a_437(c);
			i += 2;
		}
	}
	d[k] = 0;
}

void utf8_a_437(const u8 *u, int n, char *d, int cabe)
{
	int i = 0, k = 0;

	if (cabe <= 0)
		return;
	while (i < n && k + 1 < cabe) {
		u32 c = u[i];
		int m = 0;
		if (c < 0x80)
			m = 0;
		else if ((c & 0xE0) == 0xC0)
			c &= 0x1F, m = 1;
		else if ((c & 0xF0) == 0xE0)
			c &= 0x0F, m = 2;
		else if ((c & 0xF8) == 0xF0)
			c &= 0x07, m = 3;
		else {
			i++;
			d[k++] = '_';
			continue;
		}
		i++;
		while (m-- > 0) {
			if (i >= n || (u[i] & 0xC0) != 0x80) {
				c = '_';
				break;
			}
			c = c << 6 | (u[i++] & 0x3F);
		}
		d[k++] = (char)a_437(c);
	}
	d[k] = 0;
}

static int vale_corto(u8 c)
{
	return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c >= 0x80 || c == '!' || c == '#' || c == '$' || c == '%' ||
	       c == '&' || c == 0x27 || c == '(' || c == ')' || c == '-' || c == '@' || c == '^' || c == '_' || c == '`' ||
	       c == '{' || c == '}' || c == '~';
}

void hazcorto(const char *t, char *corto)
{
	int n = (int)strlen(t), punto = -1, i, k = 0, perdido = 0;

	for (i = n - 1; i >= 1 && punto < 0; i--)
		if (t[i] == '.')
			punto = i;
	for (i = 0; i < n && (punto < 0 || i < punto); i++) {
		u8 c = mayus_437((u8)t[i]);
		if (c == ' ' || c == '.') {
			perdido = 1;
			continue;
		}
		if (!vale_corto(c))
			c = '_', perdido = 1;
		if (k < 8)
			corto[k++] = (char)c;
		else
			perdido = 1;
	}
	if (!k)
		corto[k++] = '_';
	if (punto >= 0 && n - punto - 1 > 3)
		perdido = 1;
	if (perdido) {
		if (k > 6)
			k = 6;
		corto[k++] = '~';
		corto[k++] = '1';
	}
	if (punto >= 0 && punto + 1 < n) {
		corto[k++] = '.';
		for (i = punto + 1; i < n && i < punto + 4; i++) {
			u8 c = mayus_437((u8)t[i]);
			if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c >= 0x80 || c == '-' || c == '_' || c == '~' || c == '!' || c == '$'))
				c = '_';
			corto[k++] = (char)c;
		}
	}
	corto[k] = 0;
}

/* ¿Se puede dar a los programas este nombre que viene del servidor (UTF-16LE,
 * n octetos)? Un disco FAT no puede traer «..\X» ni «A/B»; la red sí: quien
 * copia una carpeta pega el nombre detrás de la carpeta de destino, y con
 * esos signos escribiría FUERA de ella. No vale (y la entrada no se da; no se
 * le cambian letras, que un nombre cambiado no se podría abrir luego):
 *  - vacío, de largo impar o de más de 255 letras (no cabría entero);
 *  - con \ / : * ? " < > | o una letra de control (U+0000 a U+001F, U+007F);
 *  - «.» y «..»; el que acaba en espacio o en punto;
 *  - el que, pasado a la 437, da alguno de esos signos (por si la tabla
 *    cambia: hoy ninguna otra letra de Unicode va a parar a ellos). */
int nombre_vale(const u8 *u, u32 n)
{
	u32 i;
	u16 c = 0;

	if (!n || (n & 1) || n > 2 * 255)
		return 0;
	for (i = 0; i < n; i += 2) {
		u8 b;
		c = (u16)(u[i] | u[i + 1] << 8);
		if (c < 0x20 || c == 0x7F)
			return 0;
		b = c >= 0xD800 && c < 0xE000 ? '_' : a_437(c);
		if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' ||
		    b == '\\' || b == '/' || b == ':' || b == '*' || b == '?' || b == '"' || b == '<' || b == '>' || b == '|' || b < 0x20 || b == 0x7F)
			return 0;
	}
	if (c == ' ' || c == '.')	/* (también «.» y «..») */
		return 0;
	return 1;
}

/* (SM-17) ¿Lleva el nombre (UTF-16LE, n octetos) alguna letra sin sitio en la
 * 437? Esa letra se enseña como «_» sin serlo: el nombre que ven los
 * programas no es el del servidor. */
int nombre_perdido(const u8 *u, u32 n)
{
	u32 i;

	for (i = 0; i + 1 < n; i += 2) {
		u16 c = (u16)(u[i] | u[i + 1] << 8);
		if (c >= 0xD800 && c < 0xE000)
			return 1;
		if (c != '_' && a_437(c) == '_')
			return 1;
	}
	return 0;
}

/* (SM-17) Una lista de carpeta (FILE_DIRECTORY_INFORMATION, [MS-FSCC] 2.4.10;
 * n octetos de b, mirados) contra «comp», un nombre como lo ven los programas
 * (437, sin distinguir mayúsculas): apunta en k si hay una entrada que se
 * llama así de verdad (literal) y cuántas se ENSEÑAN así sin llamarse así
 * (perdidos: llevan letras sin sitio en la 437); de la primera de esas guarda
 * el nombre de verdad. Suma sobre lo que k ya lleve (una carpeta son varias
 * listas). -1 si la lista no cuadra. */
int casa_lista(const u8 *b, u32 n, const char *comp, struct casa *k)
{
	u32 p = 0;
	char t[256];

	while (p + 64 <= n) {
		u32 sig = b[p] | b[p + 1] << 8 | b[p + 2] << 16 | (u32)b[p + 3] << 24;
		u32 ln = b[p + 60] | b[p + 61] << 8 | b[p + 62] << 16 | (u32)b[p + 63] << 24;
		if (ln > n - p - 64 || (sig && (sig < 64 + ln || sig > n - p || (sig & 7))))
			return -1;
		/* (nombre_vale no deja pasar más de 255 letras: caben en t y en
		 * k->real; y se dice aquí también, por si nombre_vale cambiara) */
		if (ln <= sizeof k->real && ln / 2 < sizeof t && nombre_vale(b + p + 64, ln)) {
			utf16_a_437(b + p + 64, (int)ln, t, sizeof t);
			if (iguales_437(t, comp)) {
				if (!nombre_perdido(b + p + 64, ln))
					k->literal = 1;
				else if (k->perdidos++ == 0) {
					memcpy(k->real, b + p + 64, ln);
					k->n_real = ln;
				}
			}
		}
		if (!sig)
			break;
		p += sig;
	}
	return 0;
}
