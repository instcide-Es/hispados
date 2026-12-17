/* retro.c - la oficina de la familia Hispa: lo de las gamas de antes
 * (retro.h): las firmas de los formatos viejos, la página 858, la paleta
 * de Hispa Ventanas y los tipos de letra de la oficina de Hispa-386.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "retro.h"
#include "texto.h"

int retro_clase(const u8 *d, u32 n)
{
	if (!d || n < 4)
		return RETRO_NADA;
	if (n >= 8 && !memcmp(d, "PLUMA86\x1a", 8))
		return RETRO_PLU86;
	if (n >= 7 && !memcmp(d, "PLUMA1\x1a", 7))
		return RETRO_PLU386;
	if (n >= 5 && !memcmp(d, "HCTA", 4) && d[4] >= 1 && d[4] <= 9)
		return RETRO_CTA86;
	if (n >= 8 && !memcmp(d, "PRESENT\x1a", 8))
		return RETRO_PRE386;
	if (n >= 8 && !memcmp(d, "PUBLICA\x1a", 8))
		return RETRO_PUB386;
	if (n >= 8 && !memcmp(d, "HBDD", 4) && retro_32(d + 4) >= 1 && retro_32(d + 4) <= 9)
		return RETRO_BDD386;
	if (n >= 8 && !memcmp(d, "HFAC", 4))
		return RETRO_FAC386;
	if (n >= 5 && !memcmp(d, "HOJA ", 5))
		return RETRO_HOJ386;
	/* el DIF: «TABLE», fin de línea, «0,1» */
	if (n >= 12 && !memcmp(d, "TABLE", 5) && (d[5] == '\r' || d[5] == '\n')) {
		u32 i = 5;

		while (i < n && (d[i] == '\r' || d[i] == '\n'))
			i++;
		if (i + 2 < n && d[i] == '0' && d[i + 1] == ',')
			return RETRO_DIF;
	}
	return RETRO_NADA;
}

const char *retro_nombre(int clase)
{
	switch (clase) {
	case RETRO_PLU86: return "un documento de Pluma de Hispa-8086 (.PLU)";
	case RETRO_PLU386: return "un documento de Pluma de Hispa-386 (.PLU)";
	case RETRO_CTA86: return "una hoja de Cuentas de Hispa-8086 (.CTA)";
	case RETRO_DIF: return "una hoja en el formato DIF de VisiCalc (.DIF)";
	case RETRO_HOJ386: return "una hoja de Cuentas de Hispa-386 (.HOJ)";
	case RETRO_PRE386: return "una presentación de Presentaciones de Hispa-386 (.PRE)";
	case RETRO_PUB386: return "una publicación de Publicaciones de Hispa-386 (.PUB)";
	case RETRO_BDD386: return "una base de Datos de Hispa-386 (.BDD)";
	case RETRO_FAC386: return "las facturas de Facturas de Hispa-386 (FACTURAS.DAT)";
	}
	return "un archivo";
}

const char *retro_gama(int clase)
{
	switch (clase) {
	case RETRO_PLU86:
	case RETRO_CTA86:
	case RETRO_DIF:
		return "Hispa-8086";
	case RETRO_NADA:
		return "";
	}
	return "Hispa-386";
}

/* la mitad de arriba de la 858 (80h-FFh) */
static const u16 T858[128] = {
	0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
	0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6, 0x00DC, 0x00F8, 0x00A3, 0x00D8, 0x00D7, 0x0192,
	0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA, 0x00BF, 0x00AE, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
	0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x00C1, 0x00C2, 0x00C0, 0x00A9, 0x2563, 0x2551, 0x2557, 0x255D, 0x00A2, 0x00A5, 0x2510,
	0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x00E3, 0x00C3, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x00A4,
	0x00F0, 0x00D0, 0x00CA, 0x00CB, 0x00C8, 0x20AC, 0x00CD, 0x00CE, 0x00CF, 0x2518, 0x250C, 0x2588, 0x2584, 0x00A6, 0x00CC, 0x2580,
	0x00D3, 0x00DF, 0x00D4, 0x00D2, 0x00F5, 0x00D5, 0x00B5, 0x00FE, 0x00DE, 0x00DA, 0x00DB, 0x00D9, 0x00FD, 0x00DD, 0x00AF, 0x00B4,
	0x00AD, 0x00B1, 0x2017, 0x00BE, 0x00B6, 0x00A7, 0x00F7, 0x00B8, 0x00B0, 0x00A8, 0x00B7, 0x00B9, 0x00B3, 0x00B2, 0x25A0, 0x00A0
};

u32 retro_de858(u8 c)
{
	return c < 0x80 ? c : T858[c - 0x80];
}

int retro_es_858(const u8 *d, u32 n)
{
	/* las de la 858 que en la 437 son recuadros dobles o letras griegas:
	 * Á Â À ã Ã Ê Ë È € Í Î Ï Ì Ó Ô Ò õ Õ Ú Û Ù */
	static const u8 SOLO858[] = { 0xB5, 0xB6, 0xB7, 0xC6, 0xC7, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xDE, 0xE0, 0xE2, 0xE3, 0xE4, 0xE5, 0xE9, 0xEA, 0xEB, 0 };
	u32 i, letras = 0, rayas = 0;

	for (i = 0; i < n; i++) {
		u8 c = d[i];

		if (c < 0xB0)
			continue;
		if (strchr((const char *)SOLO858, c))
			letras++;
		else if ((c >= 0xB0 && c <= 0xB4) || (c >= 0xB9 && c <= 0xBC) || c == 0xBF || (c >= 0xC0 && c <= 0xC5) ||
			 (c >= 0xC8 && c <= 0xCE) || (c >= 0xD9 && c <= 0xDC) || c == 0xDF)
			rayas++;
	}
	return letras > 0 && rayas == 0;
}

u32 retro_a_utf8(const u8 *s, u32 n, int pag, char *d, u32 cabe)
{
	u32 i, k = 0;

	if (!cabe)
		return 0;
	for (i = 0; i < n; i++) {
		u32 c = s[i];
		char t[8];
		u32 m;

		if (c < 32 && c != 9 && c != 10)
			continue;
		c = pag == 858 ? retro_de858((u8)c) : de437((u8)c);
		m = (u32)utf8_pon(c, t);
		if (k + m + 1 > cabe)
			break;
		memcpy(d + k, t, m);
		k += m;
	}
	d[k] = 0;
	return k;
}

/* los 16 colores de Hispa Ventanas (ventanas/datos.inc: paleta16) */
static const u32 PAL16[16] = {
	0x1A1410, 0x3B2A20, 0x1F4E5A, 0x2C6675, 0xC2542D, 0xE07B4F, 0xC9B79C, 0x8F7F68,
	0xFBF3E0, 0xFFFFFF, 0xE8B33A, 0x6B8E3D, 0x2F4B8F, 0x9E2B2B, 0x7FC6BF, 0xD8D2C4
};

u32 retro_color(u8 i)
{
	if (i < 16)
		return PAL16[i];
	if (i < 232) {
		/* el cubo: 16 + 36r + 6g + b, de 51 en 51 */
		u32 k = i - 16u;

		return (k / 36 * 51) << 16 | (k / 6 % 6 * 51) << 8 | (k % 6 * 51);
	}
	{
		u32 g = (i - 232u) * 11;

		return g << 16 | g << 8 | g;
	}
}

static const char *const TIPOS386[20] = {
	"Hispa", "Roble", "Roble negra", "Imprenta", "Carta", "Clásica", "Elegante", "Pergamino", "Losa", "Llano",
	"Llano negra", "Claro", "Pantalla", "Técnica", "Redonda", "Rótulo", "Estrecha", "Máquina", "Fiesta", "Manuscrita"
};

const char *retro_tipo(int n)
{
	return TIPOS386[n >= 0 && n < 20 ? n : 0];
}

int retro_tipo_negrita(int n)
{
	return n == 2 || n == 10;
}

int retro_cuerpo(int n)
{
	static const u8 C[6] = { 12, 9, 18, 24, 36, 48 };

	return C[n >= 0 && n < 6 ? n : 0];
}

u8 *retro_bmp(const u8 *p, int an, int al, u32 *n)
{
	u32 fila, total;
	u8 *b;
	int x, y;

	if (an <= 0 || al <= 0 || an > 8192 || al > 8192)
		return NULL;
	fila = ((u32)an * 3 + 3) & ~3u;
	total = 54 + fila * (u32)al;
	b = so_pide(total);
	if (!b)
		return NULL;
	memset(b, 0, total);
	b[0] = 'B';
	b[1] = 'M';
	b[2] = (u8)total; b[3] = (u8)(total >> 8); b[4] = (u8)(total >> 16); b[5] = (u8)(total >> 24);
	b[10] = 54;
	b[14] = 40;
	b[18] = (u8)an; b[19] = (u8)(an >> 8);
	b[22] = (u8)al; b[23] = (u8)(al >> 8);
	b[26] = 1;
	b[28] = 24;
	for (y = 0; y < al; y++) {
		u8 *f = b + 54 + fila * (u32)(al - 1 - y);

		for (x = 0; x < an; x++) {
			u32 c = retro_color(p[(u32)y * an + x]);

			f[x * 3] = (u8)c;
			f[x * 3 + 1] = (u8)(c >> 8);
			f[x * 3 + 2] = (u8)(c >> 16);
		}
	}
	*n = total;
	return b;
}
