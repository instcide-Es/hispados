/* descubre.c - SMB.BIN: las preguntas y las respuestas del Entorno de red.
 *   mDNS / DNS-SD: RFC 6762 (5.4 el bit QU; 18 el formato), RFC 6763 (4 y
 *     7, los servicios por PTR, SRV y TXT), RFC 1035 4.1 (el mensaje) y
 *     4.1.4 (la compresión de nombres).
 *   NetBIOS: RFC 1002 4.2.1.3 (el nombre de primer nivel), 4.2.17 y 4.2.18
 *     (NODE STATUS REQUEST / RESPONSE).
 *   WS-Discovery: [MS-WSD] 3.1 y WS-Discovery 1.1 (OASIS, 2009) 5.2 y 5.3
 *     (Probe y ProbeMatches); el XML, con un lector mínimo propio que no
 *     sabe de DTD ni de entidades (las cinco de siempre y nada más).
 * Todo lo que llega se lee con los límites del paquete: ni un octeto de
 * fuera, ni un salto de compresión hacia delante, ni más de 32 saltos.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "descubre.h"
#include "nombres.h"

void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
size_t strlen(const char *);
int formatear(char *d, int cabe, const char *p, ...);

static u16 be16(const u8 *p) { return (u16)(p[0] << 8 | p[1]); }

struct equipo *entorno_pon(struct entorno *z, u32 ip)
{
	int i;

	if (!ip || ip == 0xFFFFFFFFu)
		return 0;
	for (i = 0; i < z->n; i++)
		if (z->e[i].ip == ip)
			return &z->e[i];
	if (z->n >= EQ_MAX)
		return 0;
	memset(&z->e[z->n], 0, sizeof z->e[0]);
	z->e[z->n].ip = ip;
	return &z->e[z->n++];
}

static void copia(char *d, int cabe, const char *o)
{
	int i;

	for (i = 0; o[i] && i < cabe - 1; i++)
		d[i] = o[i];
	d[i] = 0;
}

/* ------------------------------------------------------------------ */
/*  DNS (para mDNS)                                                    */
/* ------------------------------------------------------------------ */
int dns_nombre(const u8 *d, int n, int off, char *t, int cabe)
{
	int k = 0, fin = -1, saltos = 0, p = off, minimo = off;

	if (cabe < 1)
		return -1;
	t[0] = 0;
	for (;;) {
		int l;
		if (p < 0 || p >= n)
			return -1;
		l = d[p];
		if ((l & 0xC0) == 0xC0) {
			int dst;
			if (p + 1 >= n)
				return -1;
			dst = (l & 0x3F) << 8 | d[p + 1];
			if (fin < 0)
				fin = p + 2;
			/* solo hacia atrás de donde se está: así no hay bucles */
			if (dst >= minimo || ++saltos > 32)
				return -1;
			minimo = dst;
			p = dst;
			continue;
		}
		if (l & 0xC0)
			return -1;		/* (las etiquetas extendidas no se usan) */
		if (l == 0) {
			p++;
			break;
		}
		if (p + 1 + l > n)
			return -1;
		if (k && k < cabe - 1)
			t[k++] = '.';
		{
			int i;
			for (i = 0; i < l; i++)
				if (k < cabe - 1)
					t[k++] = (char)d[p + 1 + i];
		}
		p += 1 + l;
		if (k > 255)
			return -1;
	}
	t[k < cabe ? k : cabe - 1] = 0;
	return fin >= 0 ? fin : p;
}

static int pon_nombre(u8 *d, int k, int cabe, const char *nombre)
{
	while (*nombre) {
		int l = 0;
		while (nombre[l] && nombre[l] != '.')
			l++;
		if (l > 63 || k + 1 + l + 1 > cabe)
			return -1;
		d[k++] = (u8)l;
		memcpy(d + k, nombre, (size_t)l);
		k += l;
		nombre += l;
		if (*nombre == '.')
			nombre++;
	}
	if (k + 1 > cabe)
		return -1;
	d[k++] = 0;
	return k;
}

static const char *const SERVICIOS[6] = {
	"_smb._tcp.local", "_device-info._tcp.local", "_workstation._tcp.local",
	"_http._tcp.local", "_ipp._tcp.local", "_printer._tcp.local",
};

int mdns_pregunta(u8 *d, int cabe)
{
	int k = 12, i;

	if (cabe < 12)
		return -1;
	memset(d, 0, 12);
	d[5] = 6;			/* QDCOUNT */
	for (i = 0; i < 6; i++) {
		k = pon_nombre(d, k, cabe, SERVICIOS[i]);
		if (k < 0 || k + 4 > cabe)
			return -1;
		d[k++] = 0, d[k++] = 12;		/* PTR */
		d[k++] = 0x80, d[k++] = 1;	/* QU (que contesten a quien pregunta) y IN */
	}
	return k;
}

/* ¿acaba t en «suf» (sin distinguir mayúsculas del ASCII)? */
static int acaba(const char *t, const char *suf)
{
	int a = (int)strlen(t), b = (int)strlen(suf), i;

	if (b > a)
		return 0;
	for (i = 0; i < b; i++) {
		char x = t[a - b + i], y = suf[i];
		if (x >= 'A' && x <= 'Z')
			x += 32;
		if (x != y)
			return 0;
	}
	return 1;
}

/* el primer trozo de un nombre (hasta el primer punto), a la 437 */
static void primera(const char *t, char *d, int cabe)
{
	int l = 0;

	while (t[l] && t[l] != '.')
		l++;
	utf8_a_437((const u8 *)t, l, d, cabe);
}

int mdns_lee(struct entorno *z, u32 ip, const u8 *d, int n)
{
	int qd, rr, p = 12, i;
	char nom[300], dato[300];
	struct equipo *e;
	u16 servicios = 0, puerto = 0;
	char instancia[64] = "", anfitrion[64] = "", modelo[48] = "";

	if (n < 12 || n > 9000)
		return -1;
	if (!(d[2] & 0x80))
		return -1;		/* es una pregunta (de otro): no se mira */
	qd = be16(d + 4);
	rr = be16(d + 6) + be16(d + 8) + be16(d + 10);
	if (qd > 64 || rr > 256)
		return -1;
	for (i = 0; i < qd; i++) {
		p = dns_nombre(d, n, p, nom, sizeof nom);
		if (p < 0 || p + 4 > n)
			return -1;
		p += 4;
	}
	for (i = 0; i < rr; i++) {
		u16 tipo, l;
		int q;
		p = dns_nombre(d, n, p, nom, sizeof nom);
		if (p < 0 || p + 10 > n)
			return -1;
		tipo = be16(d + p);
		l = be16(d + p + 8);
		p += 10;
		if (l > n - p)
			return -1;
		q = p;
		switch (tipo) {
		case 12:		/* PTR: servicio -> instancia */
			if (dns_nombre(d, n, q, dato, sizeof dato) < 0)
				return -1;
			if (acaba(nom, "_smb._tcp.local"))
				servicios |= EQ_SMB, primera(dato, instancia, sizeof instancia);
			else if (acaba(nom, "_ipp._tcp.local") || acaba(nom, "_printer._tcp.local"))
				servicios |= EQ_IMPRESORA;
			else if (acaba(nom, "_http._tcp.local"))
				servicios |= EQ_WEB;
			else if (acaba(nom, "_workstation._tcp.local"))
				servicios |= EQ_PUESTO;
			if (!instancia[0] && acaba(nom, "._tcp.local"))
				primera(dato, instancia, sizeof instancia);
			break;
		case 33:		/* SRV: prioridad, peso, puerto, anfitrión */
			if (l < 7)
				return -1;
			if (acaba(nom, "._smb._tcp.local"))
				puerto = be16(d + q + 4), servicios |= EQ_SMB;
			if (dns_nombre(d, n, q + 6, dato, sizeof dato) < 0)
				return -1;
			if (!anfitrion[0])
				primera(dato, anfitrion, sizeof anfitrion);
			break;
		case 1:			/* A: si es la de quien contesta, su nombre */
			if (l != 4)
				return -1;
			if (((u32)d[q] | (u32)d[q + 1] << 8 | (u32)d[q + 2] << 16 | (u32)d[q + 3] << 24) == ip && acaba(nom, ".local"))
				primera(nom, anfitrion, sizeof anfitrion);
			break;
		case 16:		/* TXT: de _device-info, «model=» */
			if (acaba(nom, "._device-info._tcp.local")) {
				int k = q;
				while (k < q + l) {
					int sl = d[k];
					if (k + 1 + sl > q + l)
						return -1;
					if (sl > 6 && !memcmp(d + k + 1, "model=", 6))
						utf8_a_437(d + k + 7, sl - 6, modelo, sizeof modelo);
					k += 1 + sl;
				}
			}
			break;
		}
		p += l;
	}
	if (!servicios && !anfitrion[0])
		return 0;
	e = entorno_pon(z, ip);
	if (!e)
		return 0;
	e->que |= servicios | EQ_MDNS;
	if (puerto)
		e->puerto_smb = puerto;
	if (!e->nombre[0])
		copia(e->nombre, sizeof e->nombre, instancia[0] ? instancia : anfitrion);
	if (modelo[0])
		copia(e->modelo, sizeof e->modelo, modelo);
	return 0;
}

/* ------------------------------------------------------------------ */
/*  NetBIOS                                                            */
/* ------------------------------------------------------------------ */
int nbns_pregunta(u8 *d, int cabe, u16 id)
{
	int i;

	if (cabe < 50)
		return -1;
	memset(d, 0, 12);
	d[0] = (u8)(id >> 8), d[1] = (u8)id;
	d[5] = 1;
	d[12] = 32;
	/* «*» y quince ceros, cada medio octeto + 'A' (RFC 1001 14.1) */
	for (i = 0; i < 16; i++) {
		u8 c = i == 0 ? '*' : 0;
		d[13 + 2 * i] = (u8)('A' + (c >> 4));
		d[14 + 2 * i] = (u8)('A' + (c & 15));
	}
	d[45] = 0;
	d[46] = 0, d[47] = 0x21;	/* NBSTAT */
	d[48] = 0, d[49] = 1;		/* IN */
	return 50;
}

/* el nombre de primer nivel (RFC 1001 14.1): 16 octetos (el nombre en
 * mayúsculas, con espacios, y el sufijo), cada medio octeto + 'A' */
static void nb_nombre(u8 *d, const char *nombre, u8 suf)
{
	int i;

	d[0] = 32;
	for (i = 0; i < 16; i++) {
		u8 c = ' ';
		if (i == 15)
			c = suf;
		else if (i < (int)strlen(nombre)) {
			c = (u8)nombre[i];
			if (c >= 'a' && c <= 'z')
				c -= 32;
		}
		d[1 + 2 * i] = (u8)('A' + (c >> 4));
		d[2 + 2 * i] = (u8)('A' + (c & 15));
	}
	d[33] = 0;
}

int nbns_busca(u8 *d, int cabe, u16 id, const char *nombre)
{
	if (cabe < 50 || strlen(nombre) > 15)
		return -1;
	memset(d, 0, 12);
	d[0] = (u8)(id >> 8), d[1] = (u8)id;
	d[2] = 0x01, d[3] = 0x10;	/* RD y B (de difusión) */
	d[5] = 1;
	nb_nombre(d + 12, nombre, 0x20);	/* el servidor de archivos */
	d[46] = 0, d[47] = 0x20;	/* NB */
	d[48] = 0, d[49] = 1;
	return 50;
}

int nbns_busca_lee(const u8 *d, int n, u16 id, u32 *ip)
{
	int p = 12;
	u16 l;

	/* (n <= 12: solo la cabecera; d[12] ya no sería de lo recibido) */
	if (n <= 12 || n > 2000 || be16(d) != id || !(d[2] & 0x80) || (d[3] & 0x0F) != 0 || be16(d + 6) < 1)
		return -1;
	if ((d[p] & 0xC0) == 0xC0)
		p += 2;
	else {
		if (d[p] != 32 || p + 34 > n)
			return -1;
		p += 34;
	}
	if (p + 10 > n || be16(d + p) != 0x20)
		return -1;
	l = be16(d + p + 8);
	p += 10;
	if (l < 6 || l > n - p)
		return -1;
	*ip = (u32)d[p + 2] | (u32)d[p + 3] << 8 | (u32)d[p + 4] << 16 | (u32)d[p + 5] << 24;
	return *ip ? 0 : -1;
}

int nbns_lee(struct entorno *z, u32 ip, const u8 *d, int n)
{
	int p, i, nn;
	struct equipo *e;
	char puesto[16] = "", grupo[16] = "";
	int servidor = 0;

	if (n < 12 || n > 2000)
		return -1;
	if (!(d[2] & 0x80) || be16(d + 6) < 1)
		return -1;
	if (be16(d + 4) != 0)
		return -1;
	p = 12;
	/* el nombre (34 octetos sin comprimir, o un puntero) */
	if (p >= n)
		return -1;
	if ((d[p] & 0xC0) == 0xC0)
		p += 2;
	else {
		if (d[p] != 32 || p + 34 > n)
			return -1;
		p += 34;
	}
	if (p + 11 > n)
		return -1;
	if (be16(d + p) != 0x21)
		return -1;
	{
		u16 l = be16(d + p + 8);
		p += 10;
		if (l > n - p || l < 1)
			return -1;
		nn = d[p++];
		if (1 + nn * 18 > l)
			return -1;
	}
	for (i = 0; i < nn; i++, p += 18) {
		char t[16];
		int k;
		u16 fl = be16(d + p + 16);
		u8 suf = d[p + 15];
		for (k = 0; k < 15; k++)
			t[k] = (char)(d[p + k] >= 0x20 ? d[p + k] : ' ');
		k = 15;
		while (k > 0 && t[k - 1] == ' ')
			k--;
		t[k] = 0;
		if (suf == 0x00 && !(fl & 0x8000) && !puesto[0])
			copia(puesto, sizeof puesto, t);
		if (suf == 0x00 && (fl & 0x8000) && !grupo[0])
			copia(grupo, sizeof grupo, t);
		if (suf == 0x20)
			servidor = 1;
	}
	if (!puesto[0])
		return 0;
	e = entorno_pon(z, ip);
	if (!e)
		return 0;
	e->que |= EQ_NBNS | (servidor ? EQ_SMB : 0);
	/* el nombre de NetBIOS manda: es el que se escribe en \\NOMBRE */
	copia(e->nombre, sizeof e->nombre, puesto);
	copia(e->grupo, sizeof e->grupo, grupo);
	return 0;
}

/* ------------------------------------------------------------------ */
/*  WS-Discovery: el XML mínimo                                        */
/* ------------------------------------------------------------------ */
static const char WSD_PROBE[] =
	"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
	"<soap:Envelope xmlns:soap=\"http://www.w3.org/2003/05/soap-envelope\" "
	"xmlns:wsa=\"http://schemas.xmlsoap.org/ws/2004/08/addressing\" "
	"xmlns:wsd=\"http://schemas.xmlsoap.org/ws/2005/04/discovery\" "
	"xmlns:wsdp=\"http://schemas.xmlsoap.org/ws/2006/02/devprof\">"
	"<soap:Header>"
	"<wsa:To>urn:schemas-xmlsoap-org:ws:2005:04:discovery</wsa:To>"
	"<wsa:Action>http://schemas.xmlsoap.org/ws/2005/04/discovery/Probe</wsa:Action>"
	"<wsa:MessageID>urn:uuid:%s</wsa:MessageID>"
	"</soap:Header>"
	"<soap:Body><wsd:Probe><wsd:Types>wsdp:Device</wsd:Types></wsd:Probe></soap:Body>"
	"</soap:Envelope>";

int wsd_pregunta(u8 *d, int cabe, const char *uuid)
{
	int n = formatear((char *)d, cabe, WSD_PROBE, uuid);
	return n >= cabe - 1 ? -1 : n;
}

/* busca el primer elemento de nombre local «nombre» (con o sin prefijo) y
 * da su texto (con las cinco entidades de XML y nada más). < 0: el XML no
 * vale (DTD, entidades raras, etiquetas sin cerrar...) o no está. */
static int xml_texto(const u8 *d, int n, const char *nombre, char *t, int cabe)
{
	int p = 0, ln = (int)strlen(nombre), prof = 0;

	while (p < n) {
		int a, b, cierra, sola, k;
		if (d[p] != '<') {
			p++;
			continue;
		}
		if (p + 1 >= n)
			return -1;
		if (d[p + 1] == '?') {			/* <?xml ...?> */
			for (p += 2; p + 1 < n && !(d[p] == '?' && d[p + 1] == '>'); p++) ;
			if (p + 1 >= n)
				return -1;
			p += 2;
			continue;
		}
		if (d[p + 1] == '!') {
			/* solo comentarios; <!DOCTYPE> o <![CDATA[ no se admiten */
			if (p + 3 < n && d[p + 2] == '-' && d[p + 3] == '-') {
				for (p += 4; p + 2 < n && !(d[p] == '-' && d[p + 1] == '-' && d[p + 2] == '>'); p++) ;
				if (p + 2 >= n)
					return -1;
				p += 3;
				continue;
			}
			return -1;
		}
		cierra = d[p + 1] == '/';
		a = p + 1 + cierra;
		for (b = a; b < n && d[b] != '>' && d[b] != ' ' && d[b] != '/' && d[b] != '\t' && d[b] != '\r' && d[b] != '\n'; b++) ;
		for (k = b; k < n && d[k] != '>'; k++)
			if (d[k] == '<')
				return -1;
		if (k >= n)
			return -1;
		sola = d[k - 1] == '/';
		if (!cierra && !sola) {
			int i = a, l;
			if (++prof > 64)
				return -1;
			/* el nombre local: lo de después de los dos puntos */
			for (l = a; l < b; l++)
				if (d[l] == ':')
					i = l + 1;
			if (b - i == ln && !memcmp(d + i, nombre, (size_t)ln)) {
				int q = k + 1, o = 0;
				while (q < n && d[q] != '<') {
					char c = (char)d[q];
					if (c == '&') {
						static const char *const E[5] = { "lt;", "gt;", "amp;", "quot;", "apos;" };
						static const char V[5] = { '<', '>', '&', '"', '\'' };
						int e2, hecho = 0;
						for (e2 = 0; e2 < 5; e2++) {
							int el = (int)strlen(E[e2]);
							if (q + 1 + el <= n && !memcmp(d + q + 1, E[e2], (size_t)el)) {
								c = V[e2], q += el, hecho = 1;
								break;
							}
						}
						if (!hecho)
							return -1;
					}
					if (o < cabe - 1)
						t[o++] = c;
					q++;
				}
				if (q >= n)
					return -1;
				t[o] = 0;
				return o;
			}
		} else if (cierra) {
			if (--prof < 0)
				return -1;
		}
		p = k + 1;
	}
	return -2;
}

static int empieza(const char *s, const char *pre)
{
	while (*pre)
		if (*s++ != *pre++)
			return 0;
	return 1;
}

int wsd_lee(struct entorno *z, u32 ip, const u8 *d, int n)
{
	char t[512], *s;
	struct equipo *e;
	u16 que = EQ_WSD;

	if (n < 20 || n > 16384)
		return -1;
	if (xml_texto(d, n, "Action", t, sizeof t) < 0 || !acaba(t, "/probematches"))
		return -1;
	if (xml_texto(d, n, "Types", t, sizeof t) >= 0) {
		for (s = t; *s; s++)
			if (*s >= 'A' && *s <= 'Z')
				*s += 32;
		for (s = t; *s; s++) {
			if (empieza(s, "computer"))
				que |= EQ_PUESTO | EQ_SMB;
			if (empieza(s, "print"))
				que |= EQ_IMPRESORA;
		}
	}
	e = entorno_pon(z, ip);
	if (!e)
		return 0;
	e->que |= que;
	if (!e->nombre[0] && xml_texto(d, n, "Computer", t, sizeof t) > 0) {
		/* (algunos dicen «NOMBRE/Workgroup:GRUPO») */
		char *b = t;
		while (*b && *b != '/')
			b++;
		*b = 0;
		utf8_a_437((const u8 *)t, (int)strlen(t), e->nombre, sizeof e->nombre);
	}
	return 0;
}
