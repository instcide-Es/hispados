/* paquete.c - la parte de la carga por red firmada (0.0.7) que NO toca el
 * hierro: validar la cabecera del paquete, leer el sello de una imagen, el
 * bloque de traspaso (escribirlo y, sobre todo, leerlo sin fiarse), el mapa
 * de memoria fijo y el CRC-32. Se compila igual en el anfitrión
 * (pruebas_anfitrion.c: cada campo fuera de rango, los límites, y cabeceras al
 * azar con -fsanitize=address,undefined).
 *
 * Nada de aquí decide que un paquete es BUENO: eso lo dice solo la firma
 * (firma.c, sobre etiqueta + cabecera + imagen). Aquí solo se RECHAZA pronto
 * lo que no puede valer, antes de aceptar un solo octeto de la imagen.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "actualiza.h"

static const char magia_paquete[8] = { 'H', 'I', 'S', 'P', 'A', 'A', 'R', 'M' };
static const char magia_sello[10] = { 'H', 'I', 'S', 'P', 'A', 'S', 'E', 'L', 'L', 'O' };

static int ceros(const u8 *p, int n)
{
	u8 d = 0;
	for (int i = 0; i < n; i++)
		d |= p[i];
	return d == 0;
}

/* el nombre de la versión: UTF-8 bien formado, solo letras que se ven (sin
 * controles C0 ni C1 ni DEL), con ceros detrás hasta los 32; como mucho 32
 * octetos. 1 si vale (y lo copia, con su cero, en d[33]). */
static int nombre_lee(const u8 *p, char *d)
{
	int n = 0;
	while (n < 32 && p[n])
		n++;
	if (!ceros(p + n, 32 - n))
		return 0;
	for (int i = 0; i < n; ) {
		u8 c = p[i];
		int f;
		if (c < 0x80) {
			if (c < 0x20 || c == 0x7F)
				return 0;
			i++;
			continue;
		}
		if (c >= 0xC2 && c <= 0xDF) f = 1;
		else if (c >= 0xE0 && c <= 0xEF) f = 2;
		else if (c >= 0xF0 && c <= 0xF4) f = 3;
		else return 0;
		if (i + f >= n)			/* cortada por la mitad */
			return 0;
		for (int k = 1; k <= f; k++)
			if ((p[i + k] & 0xC0) != 0x80)
				return 0;
		if (c == 0xC2 && p[i + 1] < 0xA0)	/* U+0080..U+009F */
			return 0;
		if (c == 0xE0 && p[i + 1] < 0xA0)	/* largo de más */
			return 0;
		if (c == 0xED && p[i + 1] >= 0xA0)	/* mitades UTF-16 */
			return 0;
		if (c == 0xF0 && p[i + 1] < 0x90)
			return 0;
		if (c == 0xF4 && p[i + 1] >= 0x90)
			return 0;
		i += f + 1;
	}
	for (int i = 0; i < n; i++)
		d[i] = (char)p[i];
	d[n] = 0;
	return 1;
}

int paquete_cabecera(const u8 *c, u64 serie_mia, Paquete *p)
{
	for (int i = 0; i < 8; i++)
		if (c[i] != (u8)magia_paquete[i])
			return PAQ_MAL_MAGIA;
	if (le16(c + PAQ_O_FORMATO) != PAQ_FORMATO)
		return PAQ_MAL_FORMATO;
	if (le16(c + PAQ_O_TIPO) != PAQ_TIPO_NUCLEO)
		return PAQ_MAL_TIPO;
	if (le32(c + PAQ_O_PLACA) != PAQ_PLACA_RPI3)
		return PAQ_MAL_PLACA;
	if (le16(c + PAQ_O_ARQ) != PAQ_ARQ_AARCH64)
		return PAQ_MAL_ARQ;
	if (le16(c + PAQ_O_ALG) != PAQ_ALG_ED25519)
		return PAQ_MAL_ALG;
	if (!ceros(c + PAQ_O_RES1, 6) || !ceros(c + PAQ_O_RES2, 4) || !ceros(c + PAQ_O_RES3, 32))
		return PAQ_MAL_RESERVADO;
	u32 tam = le32(c + PAQ_O_TAM), memoria = le32(c + PAQ_O_MEMORIA);
	if (tam < PAQ_IMAGEN_MIN)
		return PAQ_MAL_PEQUENA;
	if (tam > PAQ_IMAGEN_MAX)
		return PAQ_MAL_GRANDE;
	if (le32(c + PAQ_O_CARGA) != MAPA_NUCLEO)
		return PAQ_MAL_CARGA;
	if (memoria < tam || memoria > PAQ_MEMORIA_MAX)
		return PAQ_MAL_MEMORIA;
	char nombre[33];
	if (!nombre_lee(c + PAQ_O_NOMBRE, nombre))
		return PAQ_MAL_NOMBRE;
	u64 serie = le64(c + PAQ_O_SERIE);
	if (serie <= serie_mia)			/* ni la misma: solo sube */
		return PAQ_MAL_SERIE;
	p->mayor = le16(c + PAQ_O_VERSION);
	p->menor = le16(c + PAQ_O_VERSION + 2);
	p->parche = le16(c + PAQ_O_VERSION + 4);
	p->serie = serie;
	p->tam = tam;
	p->memoria = memoria;
	for (int i = 0; i < 8; i++)
		p->huella[i] = c[PAQ_O_HUELLA + i];
	for (int i = 0; i < 33; i++)
		p->nombre[i] = nombre[i];
	return PAQ_BIEN;
}

void paquete_motivo(char *b, int n, int motivo, const u8 *c, u64 serie_mia, const char *version_mia)
{
	u32 tam = le32(c + PAQ_O_TAM), memoria = le32(c + PAQ_O_MEMORIA);
	switch (motivo) {
	case PAQ_MAL_MAGIA:
		formato(b, n, "la cabecera no empieza por HISPAARM (no es un paquete de Hispa-ARM).");
		break;
	case PAQ_MAL_FORMATO:
		formato(b, n, "es un paquete del formato %u, que esta versión no entiende (solo el %u).",
			le16(c + PAQ_O_FORMATO), PAQ_FORMATO);
		break;
	case PAQ_MAL_TIPO:
		formato(b, n, "el paquete es del tipo %u; esta versión solo carga núcleos (tipo %u).",
			le16(c + PAQ_O_TIPO), PAQ_TIPO_NUCLEO);
		break;
	case PAQ_MAL_PLACA:
		formato(b, n, "el paquete es para otra placa (0x%08x; no es una Raspberry Pi 3).",
			le32(c + PAQ_O_PLACA));
		break;
	case PAQ_MAL_ARQ:
		formato(b, n, "el paquete es para otra arquitectura (%u; no es aarch64).", le16(c + PAQ_O_ARQ));
		break;
	case PAQ_MAL_ALG:
		formato(b, n, "el paquete pide el algoritmo de firma %u; esta versión solo comprueba Ed25519 (%u).",
			le16(c + PAQ_O_ALG), PAQ_ALG_ED25519);
		break;
	case PAQ_MAL_RESERVADO:
		formato(b, n, "la cabecera trae algo en un campo reservado (¿es de una versión más nueva?).");
		break;
	case PAQ_MAL_PEQUENA:
		formato(b, n, "la imagen ocupa %u octetos; lo menos que se acepta son %u.", tam, PAQ_IMAGEN_MIN);
		break;
	case PAQ_MAL_GRANDE:
		formato(b, n, "la imagen ocupa %u octetos; lo más que se acepta es 1 MiB (%u).", tam, PAQ_IMAGEN_MAX);
		break;
	case PAQ_MAL_CARGA:
		formato(b, n, "la dirección de carga es 0x%08x y tiene que ser 0x%08x.",
			le32(c + PAQ_O_CARGA), MAPA_NUCLEO);
		break;
	case PAQ_MAL_MEMORIA:
		formato(b, n, "el tamaño en memoria (%u octetos) no vale: de %u (la imagen) a 8 MiB (%u).",
			memoria, tam, PAQ_MEMORIA_MAX);
		break;
	case PAQ_MAL_NOMBRE:
		formato(b, n, "el nombre de la versión trae letras que no se ven o no es UTF-8.");
		break;
	case PAQ_MAL_SERIE:
		formato(b, n, "es la serie %lu y esta placa ya lleva la %lu (%s). No se vuelve atrás.",
			le64(c + PAQ_O_SERIE), serie_mia, version_mia);
		break;
	default:
		formato(b, n, "la cabecera no vale.");
		break;
	}
}

/* ---- el sello ----
 *   0  10  "HISPASELLO"
 *  10   2  protocolo de traspaso
 *  12   4  placa
 *  16   8  serie
 *  24   6  versión (3 x u16)
 *  30   2  arquitectura
 *  32   4  tamaño en memoria (imagen + BSS + pila)
 *  36   4  tamaño de la imagen
 *  40  24  reservado (ceros) */
int sello_lee(const u8 *im, u32 tam, Sello *s)
{
	if (tam < SELLO_DESPLAZAMIENTO + SELLO_LARGO)
		return 0;
	const u8 *p = im + SELLO_DESPLAZAMIENTO;
	for (int i = 0; i < 10; i++)
		if (p[i] != (u8)magia_sello[i])
			return 0;
	if (!ceros(p + 40, 24))
		return 0;
	s->protocolo = le16(p + 10);
	s->placa = le32(p + 12);
	s->serie = le64(p + 16);
	s->mayor = le16(p + 24);
	s->menor = le16(p + 26);
	s->parche = le16(p + 28);
	s->arq = le16(p + 30);
	s->memoria = le32(p + 32);
	s->imagen = le32(p + 36);
	return 1;
}

const char *sello_cuadra(const Sello *s, const Paquete *p)
{
	if (s->serie != p->serie)
		return "la serie";
	if (s->placa != PAQ_PLACA_RPI3)
		return "la placa";
	if (s->arq != PAQ_ARQ_AARCH64)
		return "la arquitectura";
	if (s->mayor != p->mayor || s->menor != p->menor || s->parche != p->parche)
		return "la versión";
	if (s->memoria != p->memoria)
		return "el tamaño en memoria";
	if (s->imagen != p->tam)
		return "el tamaño de la imagen";
	return 0;
}

/* ---- CRC-32 (el de zlib y Ethernet: polinomio reflejado 0xEDB88320) ---- */
u32 crc32_calcula(const u8 *d, usize n)
{
	u32 c = 0xFFFFFFFFu;
	for (usize i = 0; i < n; i++) {
		c ^= d[i];
		for (int k = 0; k < 8; k++)
			c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
	}
	return ~c;
}

u32 plazo_recorta(u32 s)
{
	if (!s)
		return PLAZO_OMISION;
	return s < PLAZO_MIN ? PLAZO_MIN : s > PLAZO_MAX ? PLAZO_MAX : s;
}

/* ---- el bloque de traspaso ----
 *   0   8  "HISPAKEX"
 *   8   4  protocolo de traspaso
 *  12   4  largo (96)
 *  16   8  serie del núcleo que salta
 *  24   6  su versión
 *  30   2  banderas (bit 0: en prueba)
 *  32   4  IP de quien lo pidió
 *  36   4  plazo para confirmar (s)
 *  40   8  árbol de dispositivos
 *  48   4  su tamaño
 *  52   4  reservado
 *  56   8  serie del núcleo que entra
 *  64   6  su versión
 *  70  22  reservado
 *  92   4  CRC-32 de los 92 anteriores */
static void pon16le(u8 *p, u16 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void pon32le(u8 *p, u32 v) { pon16le(p, (u16)v); pon16le(p + 2, (u16)(v >> 16)); }
static void pon64le(u8 *p, u64 v) { pon32le(p, (u32)v); pon32le(p + 4, (u32)(v >> 32)); }

void traspaso_escribe(u8 *b, const Traspaso *t)
{
	for (u32 i = 0; i < TRASPASO_LARGO; i++)
		b[i] = 0;
	pon64le(b, TRASPASO_MAGIA);
	pon32le(b + 8, HISPA_ARM_PROTOCOLO_TRASPASO);
	pon32le(b + 12, TRASPASO_LARGO);
	pon64le(b + 16, t->serie_de);
	pon16le(b + 24, t->de_mayor);
	pon16le(b + 26, t->de_menor);
	pon16le(b + 28, t->de_parche);
	pon16le(b + 30, t->en_prueba ? 1 : 0);
	pon32le(b + 32, t->ip);
	pon32le(b + 36, t->plazo);
	pon64le(b + 40, t->dtb);
	pon32le(b + 48, t->dtb_tam);
	pon64le(b + 56, t->serie_a);
	pon16le(b + 64, t->a_mayor);
	pon16le(b + 66, t->a_menor);
	pon16le(b + 68, t->a_parche);
	pon32le(b + 92, crc32_calcula(b, 92));
}

int traspaso_lee(const u8 *b, Traspaso *t, u64 ram_fin)
{
	/* lo que vale si el bloque no es de fiar: en prueba y con el plazo
	 * por omisión */
	t->serie_de = 0;
	t->de_mayor = t->de_menor = t->de_parche = 0;
	t->serie_a = 0;
	t->a_mayor = t->a_menor = t->a_parche = 0;
	t->ip = 0;
	t->plazo = PLAZO_OMISION;
	t->dtb = 0;
	t->dtb_tam = 0;
	t->en_prueba = 1;
	if (!b)
		return 0;
	if (le64(b) != TRASPASO_MAGIA || le32(b + 8) != HISPA_ARM_PROTOCOLO_TRASPASO ||
	    le32(b + 12) != TRASPASO_LARGO)
		return 0;
	if (le32(b + 92) != crc32_calcula(b, 92))
		return 0;
	t->serie_de = le64(b + 16);
	t->serie_a = le64(b + 56);
	t->de_mayor = le16(b + 24);
	t->de_menor = le16(b + 26);
	t->de_parche = le16(b + 28);
	t->en_prueba = (le16(b + 30) & 1) != 0;
	t->ip = le32(b + 32);
	t->plazo = plazo_recorta(le32(b + 36));
	t->a_mayor = le16(b + 64);
	t->a_menor = le16(b + 66);
	t->a_parche = le16(b + 68);
	u64 dtb = le64(b + 40), tam = le32(b + 48);
	if (dtb && !(dtb & 7) && tam >= 40 && tam <= (4u << 20) && dtb < ram_fin && tam <= ram_fin - dtb) {
		t->dtb = dtb;
		t->dtb_tam = (u32)tam;
	}
	return 1;
}

/* ---- el mapa ---- */
static int solapa(u64 a, u64 na, u64 b, u64 fin_b)
{
	u64 fin_a = a + na;
	if (fin_a < a)
		fin_a = ~(u64)0;
	return a < fin_b && b < fin_a;
}

const char *mapa_pisa(u64 dir, u64 tam)
{
	if (!tam)
		return 0;
	if (solapa(dir, tam, MAPA_NUCLEO, MAPA_NUCLEO_FIN))
		return "la zona del núcleo (0x00080000-0x0087FFFF)";
	if (solapa(dir, tam, MAPA_TRASPASO, MAPA_TRAMPOLIN_FIN))
		return "el bloque de traspaso y el trampolín (0x00F00000-0x00F01FFF)";
	if (solapa(dir, tam, MAPA_BUFER, MAPA_BUFER_FIN))
		return "el búfer de recepción (0x01000000-0x01100FFF)";
	return 0;
}

u32 dtb_tamano(const u8 *d)
{
	if (d[0] != 0xD0 || d[1] != 0x0D || d[2] != 0xFE || d[3] != 0xED)
		return 0;
	return ((u32)d[4] << 24) | ((u32)d[5] << 16) | ((u32)d[6] << 8) | d[7];
}

void hex_texto(char *b, int n, const u8 *d, int cuantos)
{
	static const char dig[] = "0123456789abcdef";
	int k = 0;
	for (int i = 0; i < cuantos && k + 2 < n; i++) {
		b[k++] = dig[d[i] >> 4];
		b[k++] = dig[d[i] & 15];
	}
	if (n > 0)
		b[k < n ? k : n - 1] = 0;
}
