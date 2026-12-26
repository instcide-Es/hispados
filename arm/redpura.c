/* redpura.c - lo de la red que no toca el hierro y se puede probar en el PC
 * (pruebas_anfitrion.c): la suma de comprobación de IP, qué direcciones son
 * de la red local, leer «a.b.c.d/nn», comparar la clave sin que el tiempo
 * diga nada, buscar un parámetro en la línea de cmdline.txt (y del árbol de
 * dispositivos, Devicetree v0.4), trocear lo que llega del LAN9514 y quitar las negociaciones de telnet.
 *
 * De dónde sale: RFC 1071 (la suma), RFC 1918 (10/8, 172.16/12,
 * 192.168/16), RFC 854/855 (telnet: IAC = 255, SE 240, SB 250, WILL 251,
 * WONT 252, DO 253, DONT 254) y la hoja de datos pública de Microchip
 * LAN9500/LAN9500A (la misma familia y el mismo formato que el LAN9514/
 * LAN9512, cuya hoja remite a él): el «RX Status» de 32 bits delante de
 * cada trama (la longitud en los bits 29:16, con los 4 octetos del CRC; el
 * resumen de error en el 15), las tramas alineadas a 4 octetos, y las dos
 * palabras de orden de cada trama que se manda («TX Command A»: el tamaño
 * del trozo en los bits 10:0, primer trozo bit 13, último trozo bit 12;
 * «TX Command B»: la longitud de la trama en los bits 10:0).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "red.h"

u32 suma_parcial(const u8 *d, int n, u32 s)
{
	int i;
	for (i = 0; i + 1 < n; i += 2)
		s += (u32)((d[i] << 8) | d[i + 1]);
	if (i < n)
		s += (u32)(d[i] << 8);
	return s;
}

u16 suma_final(u32 s)
{
	while (s >> 16)
		s = (s & 0xFFFF) + (s >> 16);
	return (u16)~s;
}

int iguales(const void *a, const void *b, usize n)
{
	const u8 *x = a, *y = b;
	for (usize i = 0; i < n; i++)
		if (x[i] != y[i])
			return 0;
	return 1;
}

int ip_privada(u32 ip)
{
	return (ip >> 24) == 10 || (ip >> 20) == 0xAC1 || (ip >> 16) == 0xC0A8;
}

/* la consola remota solo para la red de casa: una dirección privada (RFC
 * 1918) o, si la dirección se puso a mano (hispa.ip=, «fija»), también la
 * misma subred aunque sea pública; nunca 0.0.0.0, difusión ni multidifusión.
 * 0.0.6 (H-2 de la auditoría): con DHCP la subred ya no basta por sí sola
 * (una máscara rara del router, /1, haría «de casa» media Internet). */
int ip_permitida(u32 origen, u32 mia, u32 mascara, int fija)
{
	if (origen == 0 || origen == 0xFFFFFFFFu || (origen >> 28) == 0xE || (origen >> 24) == 127)
		return 0;
	if (mia && mascara && (origen & mascara) == (mia & mascara)) {
		if ((origen | mascara) == 0xFFFFFFFFu)
			return 0;		/* la de difusión de la subred, no */
		if (fija)
			return 1;
	}
	return ip_privada(origen);
}

/* la máscara que da el DHCP: seguida (unos y luego ceros) y de /16 a /30;
 * si no, /24 */
u32 mascara_valida(u32 m)
{
	u32 inv = ~m;
	if ((inv & (inv + 1)) != 0)
		return 0xFFFFFF00u;		/* no es seguida */
	int pre = 0;
	for (u32 x = m; x & 0x80000000u; x <<= 1)
		pre++;
	if (pre < 16 || pre > 30)
		return 0xFFFFFF00u;
	return m;
}

u32 mascara_de(int prefijo)
{
	if (prefijo <= 0)
		return 0;
	if (prefijo >= 32)
		return 0xFFFFFFFFu;
	return 0xFFFFFFFFu << (32 - prefijo);
}

/* «192.168.1.50» o «192.168.1.50/24»; 1 si está bien */
int ip_lee(const char *s, u32 *ip, int *prefijo)
{
	u32 v = 0;
	for (int k = 0; k < 4; k++) {
		if (*s < '0' || *s > '9')
			return 0;
		u32 x = 0;
		int cifras = 0;
		while (*s >= '0' && *s <= '9') {
			x = x * 10 + (u32)(*s++ - '0');
			if (++cifras > 3 || x > 255)
				return 0;
		}
		v = (v << 8) | x;
		if (k < 3 && *s++ != '.')
			return 0;
	}
	int p = -1;
	if (*s == '/') {
		s++;
		p = 0;
		int cifras = 0;
		while (*s >= '0' && *s <= '9') {
			p = p * 10 + (*s++ - '0');
			if (++cifras > 2)
				return 0;
		}
		if (!cifras || p > 32)
			return 0;
	}
	if (*s)
		return 0;
	*ip = v;
	if (prefijo)
		*prefijo = p;
	return 1;
}

/* comparar la clave en un tiempo que no depende de dónde difieren */
int clave_igual(const char *a, const char *b)
{
	usize la = largo(a), lb = largo(b);
	volatile u32 dif = (u32)(la != lb) | (u32)(la > 64) | (u32)(lb > 64);
	for (usize i = 0; i < 64; i++) {
		u8 x = i < la ? (u8)a[i] : 0;
		u8 y = i < lb ? (u8)b[i] : 0;
		dif |= (u32)(x ^ y);
	}
	return dif == 0;
}

/* de 8 a 64 letras de ASCII visibles (sin espacios: en cmdline.txt el
 * espacio separa los parámetros) */
int clave_valida(const char *c)
{
	usize l = largo(c);
	if (l < 8 || l > 64)
		return 0;
	for (usize i = 0; i < l; i++)
		if ((u8)c[i] < 0x21 || (u8)c[i] > 0x7E)
			return 0;
	return 1;
}

/* si en s (de n octetos de sitio) sale la clave, se cambia por «clave»: ni
 * el diario ni el buzón de mensajes la guardan nunca */
void clave_tapa(char *s, int n, const char *clave)
{
	usize lc = largo(clave);
	if (!lc)
		return;
	static const char tapa[] = "\xc2\xab" "clave" "\xc2\xbb";	/* «clave» */
	usize lt = sizeof tapa - 1;
	for (int i = 0; s[i]; ) {
		usize j = 0;
		while (j < lc && s[i + j] == clave[j])
			j++;
		if (j < lc) {
			i++;
			continue;
		}
		usize resto = largo(s + i + lc);
		if ((usize)i + lt + resto + 1 > (usize)n)
			resto = (usize)n > (usize)i + lt + 1 ? (usize)n - i - lt - 1 : 0;
		if ((usize)i + lt + 1 > (usize)n) {
			s[i] = 0;
			return;
		}
		/* mover el resto (puede solaparse: de atrás adelante o al revés) */
		char *de = s + i + lc, *a = s + i + lt;
		if (a < de)
			for (usize k = 0; k < resto; k++)
				a[k] = de[k];
		else
			for (usize k = resto; k-- > 0; )
				a[k] = de[k];
		a[resto] = 0;
		for (usize k = 0; k < lt; k++)
			s[i + k] = tapa[k];
		i += (int)lt;
	}
}

/* D-1 (0.0.7): el trozo más largo del FINAL de s[0..n) que es el COMIENZO de
 * la clave, sin ser la clave entera, si mide «minimo» o más (si no, 0). Con
 * minimo = 1: lo que hay que llevarse a la línea siguiente al partir una
 * línea, para que la clave no quede cortada en dos trozos (y sin tapar). */
int clave_cola(const char *s, int n, const char *clave, int minimo)
{
	int lc = (int)largo(clave);
	if (!lc || n <= 0)
		return 0;
	if (minimo < 1)
		minimo = 1;
	for (int k = lc - 1 < n ? lc - 1 : n; k >= minimo; k--) {
		int j = 0;
		while (j < k && s[n - k + j] == clave[j])
			j++;
		if (j == k)
			return k;
	}
	return 0;
}

/* «nombre=valor» en la línea (separada por espacios); si está varias
 * veces, vale la última (el firmware pone lo suyo delante de lo de
 * cmdline.txt) */
int arranque_busca(const char *linea, const char *nombre, char *b, int n)
{
	usize ln = largo(nombre);
	int hay = 0;
	const char *p = linea;
	while (*p) {
		while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
			p++;
		if (!*p)
			break;
		const char *t = p;
		while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r')
			p++;
		usize lt = (usize)(p - t);
		if (lt > ln && t[ln] == '=') {
			usize i = 0;
			while (i < ln && t[i] == nombre[i])
				i++;
			if (i == ln) {
				int k = 0;
				for (const char *v = t + ln + 1; v < p && k < n - 1; v++)
					b[k++] = *v;
				if (n > 0)
					b[k] = 0;
				hay = 1;
			}
		}
	}
	return hay;
}

static u32 be32(const u8 *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }

static int nombre_es(const u8 *s, const u8 *fin, const char *q)
{
	while (s < fin && *q && *s == (u8)*q)
		s++, q++;
	return s < fin && *q == 0 && *s == 0;
}

/* la propiedad «bootargs» del nodo /chosen de un árbol de dispositivos
 * aplanado (Devicetree v0.4, capítulo 5); 1 si está */
int dtb_bootargs(const u8 *b, u32 tope, char *linea, usize n)
{
	if (be32(b) != 0xD00DFEEDu)
		return 0;
	u32 total = be32(b + 4), o_est = be32(b + 8), o_nom = be32(b + 12);
	u32 t_nom = be32(b + 32), t_est = be32(b + 36);
	if (total < 40 || total > tope || o_est >= total || o_nom >= total ||
	    o_est + t_est > total || o_nom + t_nom > total)
		return 0;
	const u8 *p = b + o_est, *fin = p + t_est;
	const u8 *nom = b + o_nom, *nom_fin = nom + t_nom;
	int prof = 0, en_chosen = 0;
	while (p + 4 <= fin) {
		u32 tok = be32(p);
		p += 4;
		if (tok == 1) {			/* FDT_BEGIN_NODE + nombre */
			const u8 *n0 = p;
			while (p < fin && *p)
				p++;
			if (p >= fin)
				return 0;
			prof++;
			en_chosen = prof == 2 && nombre_es(n0, fin, "chosen");
			p = n0 + (((u32)(p - n0) + 1 + 3) & ~3u);
		} else if (tok == 2) {		/* FDT_END_NODE */
			prof--;
			en_chosen = 0;
		} else if (tok == 3) {		/* FDT_PROP: largo, nombre, valor */
			if (p + 8 > fin)
				return 0;
			u32 l = be32(p), no = be32(p + 4);
			p += 8;
			if (p + l > fin || no >= t_nom)
				return 0;
			if (en_chosen && nombre_es(nom + no, nom_fin, "bootargs")) {
				u32 k = 0;
				for (u32 i = 0; i < l && p[i] && k < n - 1; i++)
					linea[k++] = (char)p[i];
				linea[k] = 0;
				return 1;
			}
			p += (l + 3) & ~3u;
		} else if (tok == 4) {		/* FDT_NOP */
			continue;
		} else
			break;			/* FDT_END o algo raro */
	}
	return 0;
}

int lan95xx_trocea(const u8 *b, int n, TramaFn f, void *dato, int *malas)
{
	int p = 0, k = 0;
	while (p + 4 <= n) {
		u32 st = (u32)b[p] | ((u32)b[p + 1] << 8) | ((u32)b[p + 2] << 16) | ((u32)b[p + 3] << 24);
		int largo_t = (int)((st >> 16) & 0x3FFF);
		p += 4;
		if (largo_t < 4 || p + largo_t > n) {
			if (malas)
				(*malas)++;
			break;			/* lo que quede no tiene sentido */
		}
		if (st & (1u << 15)) {		/* resumen de error */
			if (malas)
				(*malas)++;
		} else if (largo_t - 4 >= 14) {
			f(b + p, largo_t - 4, dato);	/* sin el CRC */
			k++;
		}
		p += (largo_t + 3) & ~3;
	}
	return k;
}

/* las dos órdenes delante de la trama (b tiene 8 octetos libres delante) */
int lan95xx_cabecera_tx(u8 *b, int n)
{
	u32 a = (u32)n | (1u << 13) | (1u << 12);	/* primer y último trozo */
	u32 c = (u32)n;
	for (int i = 0; i < 4; i++) {
		b[i] = (u8)(a >> (8 * i));
		b[4 + i] = (u8)(c >> (8 * i));
	}
	return n + 8;
}

int telnet_filtra(Telnet *t, u8 c, u8 *resp, int *nresp)
{
	*nresp = 0;
	switch (t->fase) {
	case 0:
		if (c == 255) {
			t->fase = 1;
			return -1;
		}
		return c;
	case 1:
		if (c == 255) {		/* IAC IAC: el octeto 255 */
			t->fase = 0;
			return 255;
		}
		if (c >= 251 && c <= 254) {
			t->orden = c;
			t->fase = 2;
		} else if (c == 250)
			t->fase = 3;	/* SB: hasta IAC SE */
		else
			t->fase = 0;	/* NOP, AYT, GA…: se quitan */
		return -1;
	case 2:
		if (c < 32 && (t->nuestras & (1u << c)) && (t->orden == 253 || t->orden == 254)) {
			/* lo que ofrecimos (WILL): a DO, aceptado (nada que
			 * contestar); a DONT, se deja (tampoco se contesta) */
			if (t->orden == 254)
				t->nuestras &= ~(1u << c);
			t->fase = 0;
			return -1;
		}
		if (t->orden == 253 || t->orden == 251) {	/* DO -> WONT; WILL -> DONT */
			resp[0] = 255;
			resp[1] = t->orden == 253 ? 252 : 254;
			resp[2] = c;
			*nresp = 3;
		}
		t->fase = 0;
		return -1;
	case 3:
		if (c == 255)
			t->fase = 4;
		return -1;
	default:
		t->fase = c == 240 ? 0 : 3;
		return -1;
	}
}
