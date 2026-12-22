/* =============================================================================
 *  firmware.c - (FW-DESCARGA) el firmware de la Wi-Fi de Intel, para WIFI.BIN:
 *  la lista de lo que se puede guardar (el nombre de cada .ucode que pide
 *  radio_iwl.c, su tamaño y su huella SHA-256, del commit fijo de
 *  linux-firmware en kernel.org, y la huella de la licencia) y el guardarlo.
 *  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 *  El firmware de las Intel es de Intel (no es libre) y no va con Hispa-DOS:
 *  ni en el repositorio, ni en las imágenes, ni en los paquetes, ni en
 *  actualiza.hispados.es. Lo baja el usuario, si lo pide y acepta la licencia
 *  de Intel, con la ventana «Descargar el firmware de la Wi-Fi» (FWINTEL.BIN,
 *  ufwintel.cas), directamente de kernel.org; o lo copia de una memoria USB.
 *  La ventana se lo pasa a WIFI.BIN a trozos (las órdenes WO_FW_..., la
 *  llamada 100: wifi.h) y WIFI.BIN es quien lo guarda en su carpeta
 *  (\HISPA\FIRMWARE: la zona protegida, donde solo escriben él y el modo
 *  administrador; permisos.cas):
 *   - solo un archivo de esta lista, con su nombre (el que pide la tarjeta);
 *   - nada más grande que su tope (2 MB un .ucode, 64 KB la licencia), ni de
 *     otro tamaño que el de la lista si se sabe antes;
 *   - lo que llega va a un temporal (FWINTEL.TMP) y la huella SHA-256 se
 *     calcula según llega; al acabar, si es la de la lista, el temporal pasa
 *     a llamarse como debe; si no, se borra (y la ventana lo dice);
 *   - el .ucode tiene que empezar como uno de iwlwifi (0 e «IWL\n»): una
 *     página HTML (un filtro contra robots) se corta en el primer trozo.
 *  La huella es la garantía: un programa cualquiera que le hablase a WIFI.BIN
 *  solo podría hacerle guardar el firmware de Intel tal cual.
 *
 *  LA LISTA (comprobada el 22/12/2026 desde fuera, con curl, contra
 *  git.kernel.org: los cinco .ucode y la licencia, el commit de abajo; los
 *  .ucode se bajaron a un temporal, se resumieron y se borraron enseguida: no
 *  se guardan en ningún sitio nuestro). Si radio_iwl.c pide otro .ucode, hay
 *  que añadirlo aquí (y a la página del firmware de hispados.es).
 *
 *  (FW_PRUEBA, solo el WIFI.BIN de las pruebas: hacer.sh «fwprueba») la base
 *  de las direcciones y las huellas salen de \FWPRUEBA.TXT, con un archivo de
 *  mentira (castel/pruebas_wififw.sh): nunca firmware de verdad en las pruebas.
 * ============================================================================= */
#include "hispa_linux.h"
#include "base.h"
#include "nucleo.h"
#include "wifi.h"

int snprintf(char *b, size_t n, const char *f, ...);
int hl_lee_texto(const char *r, char *d, int cabe);

#define FW_COMMIT "69bc1ab24120d05e10f9a223f7ef49a517d0cbf1"
#define FW_BASE "https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/plain/"
#define FW_CAMINO_UCODE "intel/iwlwifi/"
#define FW_CAMINO_LICENCIA "LICENSES/LICENCE.iwlwifi-firmware"
#define FW_NOMBRE_LICENCIA "LICENCE.iwlwifi_firmware"	/* (el de siempre: así lo busca quien lo conozca) */

struct fw_modelo {
	const char *nombre;
	u32 tam;
	const char *huella;
	const char *tarjetas;
};
static
#ifndef FW_PRUEBA
const
#endif
struct fw_modelo lista[] = {
	{ "iwlwifi-7260-17.ucode", 1049340, "5d81a6003df0228a497ad27f916ba2c979614b4c439b0f45a5f2873dc0607fe8", "Intel Wireless-AC 7260" },
	{ "iwlwifi-3160-17.ucode", 918268, "0e893c1ed74c3186047508e93442b2d71a07dd5fac00d9dbdb68f34407d7be14", "Intel Wireless-AC 3160" },
	{ "iwlwifi-7265-17.ucode", 1180412, "91f699308f102a9ed90217d813bfdb355464ece958a4f8ac96bba5e9d77fe870", "Intel Wireless-AC 7265 (sin «D»)" },
	{ "iwlwifi-7265D-29.ucode", 1036312, "c52bcaa0595f64d5fb32b7db3dd4b832ea7bf78f1037bcafc19d9c0f5c5c617e", "Intel Wireless-AC 7265 «D» y 3165" },
	{ "iwlwifi-3168-29.ucode", 1036288, "3afae7bf4bb5fbb83a895ec7ad097b9fd20b7d8794f405c2823cbea5284e65c3", "Intel Wireless-AC 3168" },
};
static
#ifndef FW_PRUEBA
const
#endif
struct fw_modelo licencia = { FW_NOMBRE_LICENCIA, 2046, "16d5040c7cf851fc693b7542e20870935b99802533ea1bfd231c377a2305e5c5", "" };
static const char *base = FW_BASE;
static const char *commit = FW_COMMIT;

/* ------------------------------------------------- SHA-256 (FIPS 180-4) */
struct sha256 {
	u32 h[8], n;
	u8 b[64];
	u32 en_b;
};
static const u32 K[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};
#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha_bloque(struct sha256 *s, const u8 *p)
{
	u32 w[64], a, b, c, d, e, f, g, h, t1, t2;
	int i;

	for (i = 0; i < 16; i++)
		w[i] = (u32)p[4 * i] << 24 | (u32)p[4 * i + 1] << 16 | (u32)p[4 * i + 2] << 8 | p[4 * i + 3];
	for (; i < 64; i++)
		w[i] = (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10)) + w[i - 7] +
		       (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 16];
	a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4], f = s->h[5], g = s->h[6], h = s->h[7];
	for (i = 0; i < 64; i++) {
		t1 = h + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
		t2 = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
		h = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
	}
	s->h[0] += a, s->h[1] += b, s->h[2] += c, s->h[3] += d, s->h[4] += e, s->h[5] += f, s->h[6] += g, s->h[7] += h;
}

static void sha_empieza(struct sha256 *s)
{
	static const u32 h0[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };

	memcpy(s->h, h0, sizeof h0);
	s->n = 0;
	s->en_b = 0;
}

static void sha_anade(struct sha256 *s, const u8 *p, u32 n)
{
	s->n += n;
	while (n) {
		u32 k = 64 - s->en_b;

		if (k > n)
			k = n;
		memcpy(s->b + s->en_b, p, k);
		s->en_b += k, p += k, n -= k;
		if (s->en_b == 64) {
			sha_bloque(s, s->b);
			s->en_b = 0;
		}
	}
}

/* las 64 cifras hexadecimales (minúsculas) y un 0, en «hex» (65 octetos) */
static void sha_acaba(struct sha256 *s, char *hex)
{
	u32 bits_alto = s->n >> 29, bits = s->n << 3;
	u8 fin[8];
	int i;

	sha_anade(s, (const u8 *)"\x80", 1);
	while (s->en_b != 56)
		sha_anade(s, (const u8 *)"", 1);
	for (i = 0; i < 4; i++) {
		fin[i] = bits_alto >> (24 - 8 * i);
		fin[4 + i] = bits >> (24 - 8 * i);
	}
	sha_anade(s, fin, 8);
	for (i = 0; i < 32; i++) {
		u8 v = s->h[i / 4] >> (24 - 8 * (i % 4));
		hex[2 * i] = "0123456789abcdef"[v >> 4];
		hex[2 * i + 1] = "0123456789abcdef"[v & 15];
	}
	hex[64] = 0;
}

/* ---------------------------------------------------------- la carpeta */
static char dir[32];			/* «C:\HISPA\FIRMWARE» (o «X:\FIRMWARE» en la memoria de arranque) */
static char temporal[48];

/* carpeta_sistema: la de WIFI.BIN, «C:\HISPA\» (o «X:\» sin \HISPA) */
void fw_prepara(const char *carpeta_sistema)
{
	snprintf(dir, sizeof dir, "%sFIRMWARE", carpeta_sistema);
	snprintf(temporal, sizeof temporal, "%s\\FWINTEL.TMP", dir);
#ifdef FW_PRUEBA
	{
		/* \FWPRUEBA.TXT: «Base=https://10.0.2.2:PUERTO/...», «Nombre=»,
		 * «Tam=», «Huella=», «LicTam=», «LicHuella=» (una por línea) */
		static char t[1024], b[256], nom[40], hu[68], lhu[68];
		char *p, *q;
		int n = hl_lee_texto("\\FWPRUEBA.TXT", t, sizeof t);
		u32 tam = 0, ltam = 0;

		if (n <= 0)
			return;
		for (p = t; *p; p = q) {
			for (q = p; *q && *q != '\n'; q++)
				;
			if (*q)
				*q++ = 0;
			n = strlen(p);
			if (n && p[n - 1] == '\r')
				p[--n] = 0;
#define VALOR(clave, d) if (!memcmp(p, clave "=", sizeof clave) && n - (int)sizeof clave < (int)sizeof d) memcpy(d, p + sizeof clave, n - sizeof clave + 1)
			VALOR("Base", b);
			VALOR("Nombre", nom);
			VALOR("Huella", hu);
			VALOR("LicHuella", lhu);
			if (!memcmp(p, "Tam=", 4))
				for (tam = 0, p += 4; *p >= '0' && *p <= '9'; p++)
					tam = tam * 10 + *p - '0';
			else if (!memcmp(p, "LicTam=", 7))
				for (ltam = 0, p += 7; *p >= '0' && *p <= '9'; p++)
					ltam = ltam * 10 + *p - '0';
		}
		if (b[0]) {
			base = b;
			commit = "prueba";
		}
		if (nom[0] && hu[0]) {
			lista[0].nombre = nom, lista[0].huella = hu, lista[0].tam = tam;
			lista[0].tarjetas = "(la de mentira de las pruebas)";
		}
		if (lhu[0])
			licencia.huella = lhu, licencia.tam = ltam;
		hl_log(2, "FW-PRUEBA: base %s; %s, %u octetos; licencia %u octetos\n", base, lista[0].nombre, lista[0].tam, licencia.tam);
	}
#endif
}

static const struct fw_modelo *busca(const char *nombre)
{
	unsigned i;

	if (!nombre)
		return NULL;
	for (i = 0; i < sizeof lista / sizeof lista[0]; i++)
		if (!strcmp(lista[i].nombre, nombre))
			return &lista[i];
	return NULL;
}

int fw_conocido(const char *nombre) { return busca(nombre) != NULL; }

/* (F-2 de Claude 1) solo para el diagnóstico, al CARGAR el .ucode (venga de
 * donde venga: descargado, copiado a mano o de otra versión de
 * linux-firmware): si es de un modelo de la lista, WIFI.LOG dice si su huella
 * es la de la lista u OTRA. No cambia nada: se carga igual */
void fw_apunta_huella(const char *nombre, const unsigned char *d, unsigned n)
{
	const struct fw_modelo *m = busca(nombre);
	struct sha256 s;
	char hex[65];

	if (!m || !d)
		return;
	sha_empieza(&s);
	sha_anade(&s, d, n);
	sha_acaba(&s, hex);
	if (n == m->tam && !strcmp(hex, m->huella))
		hl_log(2, "Firmware: %s, huella: la de la lista (linux-firmware, commit %s)\n", nombre, commit);
	else {
		hl_log(1, "Firmware: %s, huella: OTRA (no es la de kernel.org commit %s): %u octetos, SHA-256 %s\n", nombre, commit, n, hex);
		hl_log(1, "Firmware:   (la de la lista: %u octetos, %s; se carga igual)\n", m->tam, m->huella);
	}
}

/* lo que pide la ventana: si falta, cuál, de dónde y con qué huella */
void fw_llena_estado(struct w_fw_ui *s, unsigned estado, const char *nombre, const char *tarjeta)
{
	const struct fw_modelo *m = busca(nombre);

	memset(s, 0, sizeof *s);
	s->estado = estado;
	/* (un .ucode que no está en la lista no se puede bajar: lo dice WIFI.LOG) */
	if (estado == FWS_FALTA && !m)
		s->estado = FWS_NADA;
	snprintf(s->tarjeta, sizeof s->tarjeta, "%s", tarjeta ? tarjeta : "");
	snprintf(s->carpeta, sizeof s->carpeta, "%s", dir);
	snprintf(s->commit, sizeof s->commit, "%s", commit);
	snprintf(s->lic_nombre, sizeof s->lic_nombre, "%s", licencia.nombre);
	snprintf(s->lic_huella, sizeof s->lic_huella, "%s", licencia.huella);
	s->lic_tam = licencia.tam;
	snprintf(s->url_lic, sizeof s->url_lic, "%s" FW_CAMINO_LICENCIA "?id=%s", base, commit);
	if (!m)
		return;
	s->tam = m->tam;
	s->tope = FW_TOPE_UCODE;
	snprintf(s->nombre, sizeof s->nombre, "%s", m->nombre);
	snprintf(s->huella, sizeof s->huella, "%s", m->huella);
	snprintf(s->url, sizeof s->url, "%s" FW_CAMINO_UCODE "%s?id=%s", base, m->nombre, commit);
}

/* ------------------------------------------------- el archivo que llega */
static struct {
	u32 tarea, clase, total, llevados, ultimo;
	u32 m;				/* el manejador del temporal (el 0 vale: «abierto» dice si lo hay) */
	int abierto;
	const struct fw_modelo *mod;
	struct sha256 sha;
} t;

static void cierra_y_borra(void)
{
	if (t.abierto)
		sc(SC_CERRAR, t.m, 0, 0);
	t.abierto = 0;
	sc(SC_BORRAR, (u32)temporal, 0, 0);
	t.tarea = 0;
	t.mod = NULL;
}

unsigned fw_empieza(unsigned tarea, unsigned clase, unsigned total, const char *nombre)
{
	const struct fw_modelo *m = clase == FWC_UCODE ? busca(nombre) : clase == FWC_LICENCIA ? &licencia : NULL;
	u32 tope = clase == FWC_UCODE ? FW_TOPE_UCODE : FW_TOPE_LICENCIA;
	u32 h;

	if (!m)
		return clase == FWC_UCODE ? FWE_NO_HACE_FALTA : FWE_CLASE;
	if (t.tarea && t.tarea != tarea) {
		hl_log(1, "Firmware: la tarea %u quiere pasar un archivo y la %u no ha acabado: no\n", tarea, t.tarea);
		return FWE_OCUPADO;
	}
	if (t.tarea)
		cierra_y_borra();	/* (la misma ventana, otra vez: lo de antes, fuera) */
	if (total > tope || (total && total != m->tam)) {
		hl_log(0, "Firmware: %s de %u octetos: la lista dice %u (tope %u): no se guarda\n", m->nombre, total, m->tam, tope);
		return FWE_TAMANO;
	}
	/* la carpeta (si ya está, da error: da igual) */
	sc(23, (u32)dir, 0, 0);
	sc(SC_BORRAR, (u32)temporal, 0, 0);
	h = sc(SC_ABRIR, (u32)temporal, 2, 0);
	if (ES_ERROR(h)) {
		hl_log(0, "Firmware: no se puede escribir en %s (%08X)\n", dir, h);
		return FWE_DISCO;
	}
	memset(&t, 0, sizeof t);
	t.tarea = tarea;
	t.clase = clase;
	t.total = total;
	t.mod = m;
	t.m = h;
	t.abierto = 1;
	sha_empieza(&t.sha);
	hl_log(2, "Firmware: llega %s (%u octetos) a %s\n", m->nombre, total ? total : m->tam, temporal);
	return 0;
}

unsigned fw_trozo(unsigned tarea, unsigned desde, const unsigned char *d, unsigned n)
{
	u32 tope, e;

	if (!t.tarea || t.tarea != tarea || desde != t.llevados)
		return FWE_ORDEN;
	tope = t.clase == FWC_UCODE ? FW_TOPE_UCODE : FW_TOPE_LICENCIA;
	if (n > tope - t.llevados || (t.total && t.llevados + n > t.total) || t.llevados + n > t.mod->tam) {
		hl_log(0, "Firmware: %s pasa de %u octetos: se corta y se borra\n", t.mod->nombre, t.total ? t.total : t.mod->tam);
		cierra_y_borra();
		return FWE_TAMANO;
	}
	/* el principio: un .ucode de iwlwifi empieza por 0 e «IWL\n»; una
	 * licencia es texto (no «<» de una página HTML) */
	if (t.llevados == 0 && n > 0) {
		int malo = t.clase == FWC_UCODE ? (n < 8 || memcmp(d, "\0\0\0\0IWL\n", 8)) : d[0] == '<';
		if (malo) {
			hl_log(0, "Firmware: lo que llega como %s no lo es (¿una página web?): se corta y se borra\n", t.mod->nombre);
			cierra_y_borra();
			return FWE_NO_ES;
		}
	}
	e = sc(SC_ESCRIBIR_ARCHIVO, t.m, (u32)d, n);
	if (ES_ERROR(e) || e != n) {
		hl_log(0, "Firmware: no se puede escribir %s (¿el disco lleno?): se borra\n", temporal);
		cierra_y_borra();
		return FWE_DISCO;
	}
	sha_anade(&t.sha, d, n);
	t.llevados += n;
	t.ultimo = 0;
	return 0;
}

unsigned fw_acaba(unsigned tarea)
{
	char hex[65], final[80], corto[48];
	const struct fw_modelo *m = t.mod;
	u32 r;

	if (!t.tarea || t.tarea != tarea || !m)
		return FWE_ORDEN;
	sc(SC_CERRAR, t.m, 0, 0);
	t.abierto = 0;
	sha_acaba(&t.sha, hex);
	if (t.llevados != m->tam || strcmp(hex, m->huella)) {
		hl_log(0, "Firmware: %s, %u octetos, huella SHA-256 %s: NO es la de la lista: se borra\n", m->nombre, t.llevados, hex);
		hl_log(0, "Firmware:   (la de la lista: %u octetos, %s)\n", m->tam, m->huella);
		cierra_y_borra();
		return FWE_HUELLA;
	}
	/* bien: el temporal pasa a llamarse como debe (el de antes, si lo
	 * había, fuera); sin nombres largos, con uno corto que también se busca */
	snprintf(final, sizeof final, "%s\\%s", dir, m->nombre);
	sc(SC_BORRAR, (u32)final, 0, 0);
	r = sc(SC_RENOMBRAR, (u32)temporal, (u32)final, 0);
	if (ES_ERROR(r)) {
		snprintf(corto, sizeof corto, "%s\\%s", dir, t.clase == FWC_UCODE ? "IWLWIFI.UCO" : "LICENCIA.TXT");
		hl_log(1, "Firmware: no se puede llamar %s (%08X): se llama %s\n", final, r, corto);
		sc(SC_BORRAR, (u32)corto, 0, 0);
		r = sc(SC_RENOMBRAR, (u32)temporal, (u32)corto, 0);
		snprintf(final, sizeof final, "%s", corto);
	}
	if (ES_ERROR(r)) {
		hl_log(0, "Firmware: no se puede guardar %s (%08X): se borra\n", final, r);
		cierra_y_borra();
		return FWE_DISCO;
	}
	hl_log(2, "Firmware: %s guardado (%u octetos, huella SHA-256 %s, la de la lista: linux-firmware %s)\n", final, t.llevados, hex, commit);
	t.tarea = 0;
	t.mod = NULL;
	return 0;
}

void fw_cancela(unsigned tarea)
{
	if (t.tarea && t.tarea == tarea) {
		hl_log(2, "Firmware: %s, cancelado a los %u octetos: se borra\n", t.mod ? t.mod->nombre : "?", t.llevados);
		cierra_y_borra();
	}
}

/* (cada vuelta) si la ventana se ha ido a medias (un minuto sin trozos), lo
 * llegado se borra */
void fw_vigila(unsigned tics, unsigned hz)
{
	static unsigned antes;

	if (!t.tarea) {
		antes = tics;
		return;
	}
	if (tics - antes < hz)
		return;
	antes = tics;
	if (++t.ultimo >= 60) {
		hl_log(1, "Firmware: un minuto sin que llegue nada de %s: se borra\n", t.mod ? t.mod->nombre : "?");
		cierra_y_borra();
	}
}
