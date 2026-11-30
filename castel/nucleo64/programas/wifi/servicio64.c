/* =============================================================================
 *  servicio64.c - WIFID, el servicio Wi-Fi de Hispa-64 (docs/64/HISPA-64.md,
 *  sección 30). Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o
 *  posterior.
 *
 *  Es el Wi-Fi de Hispa-Pentium (castel/nucleo32/wifi/servicio.c), los mismos
 *  fuentes de wifi/ (la gestión 802.11 y WPA2, propias; brcmsmac, bcma y
 *  ath9k de Linux; el controlador propio de las Intel 7265/3165), compilados
 *  para 64 bits (hazwifi.sh), como un programa sin biblioteca. Lo de aquí:
 *   - se apunta como el servicio Wi-Fi (la llamada 610 del núcleo:
 *     wlan64.cas), pide los 4 MB de memoria física seguida para el montón
 *     del controlador (los anillos de DMA, los paquetes y el firmware salen
 *     de ahí: la física de cualquier cosa del montón es una suma), busca la
 *     tarjeta (la configuración PCI, por el núcleo), la toma (el núcleo le
 *     da sus registros y le quita el DMA si el servicio se acaba), la monta
 *     y enciende la radio, en tres pasos que se apuntan en WIFI.LOG;
 *   - da de alta wlan0 en la pila de red del núcleo: le entrega las tramas
 *     Ethernet que llegan y recoge las que hay que enviar; el enlace es
 *     «asociado y con las claves puestas»; la IP, DHCP, DNS e IPv6 los hace
 *     la pila, como con el cable;
 *   - atiende a la orden WIFI y a la ventana del Wi-Fi de VENTANAS (los
 *     pedidos de la llamada 610): buscar, la lista, conectar (la contraseña
 *     se convierte en la clave de WPA2 a trozos, sin parar el servicio),
 *     desconectar, olvidar, el registro;
 *   - recuerda las redes en WIFI.INI (el nombre y la clave ya preparada, la
 *     PMK, nunca la contraseña), cifrada y firmada con una llave del equipo
 *     (WIFI.LLV, al azar la primera vez), en /casa/.hispa/wifi (si no hay
 *     casa, en /tmp/wifi: no se guarda), y se conecta sola a la mejor
 *     recordada que se vea.
 *  El firmware de las Intel (iwlwifi-7265D-29.ucode...) y el microcódigo de
 *  las Broadcom no son libres: no van con el sistema. Se buscan en
 *  /casa/firmware, /sistema/firmware, en «firmware» y «EFI/HISPA64/firmware»
 *  de cada partición montada (la EFI, la memoria USB) y en la unidad.
 *  Con «--simula», la radio de mentira de wifi/nucleo/sim.c (una red
 *  «HispaPrueba», WPA2, clave «clave de prueba», con DHCP, ARP y eco en
 *  192.168.77.1); con «--chip» (WIFISIM), el controlador de verdad de las
 *  Broadcom contra el modelo de tests/wifi/tarjeta_sim.c; con «--edu», solo
 *  la prueba del aparato «edu» de QEMU (tomarlo, sus registros y un DMA de
 *  ida y vuelta): las pruebas de pruebas.sh.
 * ============================================================================= */
#include "hispa_linux.h"
#include "base.h"
#include "nucleo.h"
#include "iwl.h"
#include "h64sis.h"
#include "wifi64.h"

#define VERSION "0.13.0"

int brcm_busca(void);
int brcm_monta(struct radio **r);
int brcm_enciende(void);
void brcm_cuentas(d32 *bien, d32 *mal, int *vel);
int brcm_radio_apagada(void);
void brcm_mira_patilla(const char *cuando);
int ath_busca(void);
int ath_monta(struct radio **r);
int ath_enciende(void);
void ath_cuentas(d32 *bien, d32 *mal, int *vel);
void ath_resumen(void);
int vsnprintf(char *buf, size_t tam, const char *f, va_list ap);
int snprintf(char *b, size_t n, const char *f, ...);

struct conductor {
	const char *familia;
	int (*busca)(void);
	int (*monta)(struct radio **r);
	int (*enciende)(void);
	void (*cuentas)(d32 *bien, d32 *mal, int *vel);
	void (*resumen)(void);
	int (*apagada)(void);
	void (*patilla)(const char *cuando);
};
static const struct conductor conductores[] = {
	{ "Intel Wireless-AC 7265/3165 (como iwlwifi/MVM; con su firmware en /casa/firmware o en la EFI)", iwl_busca, iwl_monta, iwl_enciende, iwl_cuentas, iwl_resumen },
	{ "Atheros AR9285/AR9280/AR9287 (ath9k)", ath_busca, ath_monta, ath_enciende, ath_cuentas, ath_resumen },
	{ "Broadcom BCM43224/43225/4313 (brcmsmac; con su microcódigo en /casa/firmware)", brcm_busca, brcm_monta, brcm_enciende, brcm_cuentas, NULL,
	  brcm_radio_apagada, brcm_mira_patilla },
};
static const struct conductor *cond;
static const u16 ids_brcm[] = { 0x4353, 0x4357, 0x4727, 0x0576, 0xa8d8, 0 };
static const u16 ids_ath[] = { 0x002B, 0x002A, 0x002E, 0x0029, 0x002D, 0x0024, 0x0023, 0x0027, 0x002C, 0 };

#ifdef CHIP_SIMULADO
#include "tarjeta_sim.h"
static struct radio *ap_sim;
static int (*canal_real)(int);
static void (*sondear_real)(void);
static int canal_sim(int c) { if (!tsim_4313) tsim_canal = c; return canal_real(c); }
static void sondear_sim(void) { ap_sim->canal(tsim_canal); ap_sim->sondear(); sondear_real(); }
#endif

static struct radio *la_radio;
static int listo, simulada, solo_edu, por_serie;
extern int sim_ausente, sim_ip_otra, sim_gemela;
static u32 sim_vuelve;
static u32 aparato = 0xFFFFFFFF;	/* bus << 16 | dispositivo << 11 | función << 8 */
static char nombre_tarjeta[64] = "Wi-Fi";
static char carpeta[48] = "/tmp/wifi";	/* WIFI.INI, WIFI.LLV y WIFI.LOG */
static u32 diag_t0;
static int diag_hecho;
#define DIAG_ARRANQUE 1
#define DIAG_SIN_REDES 2
#define DIAG_NO_CONECTA 4
static void diagnostico(int causa, const char *que);
static int rf_espera;
static u32 rf_desde, rf_mirada, rf_dicho;
static unsigned long long ns0;

/* ============================================================== el tiempo */
/* (los «tics» de Hispa-Pentium, aquí en milisegundos) */
#define HZ_ 1000u
u32 hl_pentium_tics(void) { return (u32)((s_ns() - ns0) / 1000000ull); }
u32 hl_pentium_hz(void) { return HZ_; }
unsigned long long hl_h64_ns(void) { return s_ns(); }
int hl_pentium_azar(u32 *v) { return s_getrandom(v, 4) == 4; }

/* ============================================================ la llamada 610 */
u32 hl_h64_pci_lee(int bus, int devfn, int w) { return (u32)hw_610(HW_PCI_LEE, bus, devfn, w, 0); }
void hl_h64_pci_pon(int bus, int devfn, int w, u32 v)
{
	if ((u32)((bus << 16) | (devfn << 8)) == aparato)
		hw_610(HW_PCI_PON, w, v, 0, 0);
}

/* ========================================================== los archivos */
static void ruta(char *d, int cabe, const char *nombre) { snprintf(d, cabe, "%s/%s", carpeta, nombre); }

static long lee_archivo(const char *r, void *d, long cabe)
{
	long f = s_open(r, O_RDONLY, 0), n, t = 0;
	if (f < 0)
		return f;
	while (t < cabe && (n = s_read(f, (char *)d + t, cabe - t)) > 0)
		t += n;
	s_close(f);
	return t;
}

static long escribe_archivo(const char *nombre, const void *d, long n, int al_final)
{
	char r[96];
	long f, e = 0;
	ruta(r, sizeof r, nombre);
	f = s_open(r, O_WRONLY | O_CREAT | (al_final ? O_APPEND : O_TRUNC), 0600);
	if (f < 0)
		return f;
	if (n > 0)
		e = s_write(f, d, n);
	if (!al_final)
		s_fsync(f);
	s_close(f);
	return e;
}

static long largo_de(const char *r)
{
	long f = s_open(r, O_RDONLY, 0), l;
	if (f < 0)
		return f;
	l = s_lseek(f, 0, 2);
	s_close(f);
	return l;
}

/* ========================================== el registro: serie y WIFI.LOG */
/* Cada línea (en UTF-8) va a WIFI.LOG y, con «--serie» (las pruebas y el
 * arranque con «wifi=...»), a la consola, con «wifi: » delante. Mientras
 * arranca, el archivo se escribe en cada línea (si algo se cuelga, lo
 * último del archivo es lo último que se hizo); luego, una vez por segundo. */
static char linea[400];
static int linea_n, linea_salta = 8;
static int cada_linea = 1;
static char pend[16384];
static int pend_n;
static int log_bien;

static void vuelca_registro(void)
{
	if (pend_n > 0) {
		if (log_bien)
			escribe_archivo("WIFI.LOG", pend, pend_n, 1);
		pend_n = 0;
	}
}

void hl_letra_pentium(char c)
{
	if (c == '\r')
		return;
	if (pend_n < (int)sizeof pend)
		pend[pend_n++] = c;
	if (c == '\n') {
		if (por_serie) {
			char s[440];
			int n = snprintf(s, sizeof s, "wifi: %s\n", linea);
			s_write(1, s, n);
		}
		linea_n = 0;
		linea[0] = 0;
		linea_salta = 8;
		if (cada_linea || pend_n > (int)sizeof pend - 800)
			vuelca_registro();
		return;
	}
	if (linea_salta > 0) {
		linea_salta--;
		return;
	}
	if (linea_n < (int)sizeof(linea) - 1) {
		linea[linea_n++] = c;
		linea[linea_n] = 0;
	}
}

/* ==================================== la memoria de DMA y los registros */
static u8 *dma_v;
static u32 dma_f, dma_tam;
#define MAX_MAPAS 8
static struct { u32 f, tam; u8 *v; } mapas[MAX_MAPAS];
static int n_mapas;
static u8 basura[4096] __attribute__((aligned(4096)));

void *hl_mapea(u32 fis, u32 tam)
{
	u32 base = fis & ~0xFFFu, des = fis - base;
	long r;
	int i;

	for (i = 0; i < n_mapas; i++)
		if (fis >= mapas[i].f && fis + tam <= mapas[i].f + mapas[i].tam)
			return mapas[i].v + (fis - mapas[i].f);
	if (n_mapas >= MAX_MAPAS) {
		hl_log(0, "no caben más registros a la vista (%08X)\n", fis);
		return basura;
	}
	tam = (des + tam + 0xFFF) & ~0xFFFu;
#ifdef CHIP_SIMULADO
	/* (WIFISIM) los registros son los del modelo (hl_sim_leer, por la
	 * física): aquí, solo un sitio con esas direcciones */
	{
		static u8 falsos[0x20000] __attribute__((aligned(4096)));
		static u32 usados;
		if (usados + tam > sizeof falsos)
			return basura;
		r = (long)(falsos + usados);
		usados += tam;
	}
#else
	r = hw_610(HW_MAPEA, base, tam, 0, 0);
#endif
	if (r < 0) {
		hl_log(0, "el núcleo no deja ver los registros de %08X (%u octetos): %ld\n", base, tam, r);
		return basura;
	}
	mapas[n_mapas].f = base;
	mapas[n_mapas].tam = tam;
	mapas[n_mapas].v = (u8 *)r;
	n_mapas++;
	hl_log(3, "Registros %08X (%u K), a la vista en %lX\n", base, tam >> 10, (unsigned long)r);
	return mapas[n_mapas - 1].v + des;
}

void *hl_virt_f(u32 fis)
{
	int i;

	if (fis >= dma_f && fis < dma_f + dma_tam)
		return dma_v + (fis - dma_f);
	for (i = 0; i < n_mapas; i++)
		if (fis >= mapas[i].f && fis < mapas[i].f + mapas[i].tam)
			return mapas[i].v + (fis - mapas[i].f);
	return hl_mapea(fis, 4096);
}

u32 hl_fis_f(const void *v)
{
	const u8 *p = v;
	int i;

	if (p >= dma_v && p < dma_v + dma_tam)
		return dma_f + (u32)(p - dma_v);
	for (i = 0; i < n_mapas; i++)
		if (p >= mapas[i].v && p < mapas[i].v + mapas[i].tam)
			return mapas[i].f + (u32)(p - mapas[i].v);
	{
		static int dicho;
		if (!dicho++)
			hl_log(0, "DMA de una memoria que no es del montón (%p): la tarjeta no la verá\n", v);
	}
	return 0;
}

/* ==================================================== las redes recordadas */
#define MAX_RECORDADAS 32
static struct recordada {
	u8 ssid[33], ssid_n;
	u8 pmk[32];
	u8 abierta, autom;
} rec[MAX_RECORDADAS];
static int n_rec;
/* (como en Hispa-Pentium) dos llaves sacadas de la de WIFI.LLV: una para
 * cifrar (AES-128 en modo contador) y otra para firmar (HMAC-SHA1). La llave
 * está en el mismo equipo (en la carpeta del sistema, que solo lee el
 * administrador): protege de quien vea solo WIFI.INI, no de quien tenga el
 * disco entero */
static struct aes llave;
static u8 llave_firma[20];
static int hay_llave;

static void pon_llave(void)
{
	u8 k[16];
	char r[96];

	if (hay_llave)
		return;
	ruta(r, sizeof r, "WIFI.LLV");
	if (lee_archivo(r, k, 16) != 16) {
		if (s_getrandom(k, 16) != 16) {
			int i;
			for (i = 0; i < 16; i++)
				k[i] = (u8)(hl_azar() ^ (hl_azar() >> 8));
		}
		escribe_archivo("WIFI.LLV", k, 16, 0);
		hl_log(2, "WIFI.LLV: llave nueva para cifrar las claves de WIFI.INI\n");
	}
	{
		u8 d[20];
		hmac_sha1(k, 16, (const o8 *)"WIFI.INI cifrar", 15, d);
		aes_clave(&llave, d);
		hmac_sha1(k, 16, (const o8 *)"WIFI.INI firmar", 15, llave_firma);
		memset(d, 0, sizeof d);
	}
	memset(k, 0, sizeof k);
	hay_llave = 1;
}

static int hex(int c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	c |= 32;
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	return -1;
}

static int de_hex(const char *s, u8 *d, int max)
{
	int n = 0;
	while (n < max && hex(s[0]) >= 0 && hex(s[1]) >= 0) {
		d[n++] = hex(s[0]) * 16 + hex(s[1]);
		s += 2;
	}
	return n;
}

static char *a_hex(char *d, const u8 *s, int n)
{
	static const char c[] = "0123456789ABCDEF";
	while (n--) {
		*d++ = c[*s >> 4];
		*d++ = c[*s++ & 15];
	}
	*d = 0;
	return d;
}

static void ctr(const u8 *n, const u8 *e, u8 *s, int largo)
{
	u8 b[16], k[16];
	int i, j;

	for (i = 0; i < largo; i += 16) {
		memcpy(b, n, 8);
		memset(b + 8, 0, 8);
		b[15] = i / 16;
		aes_cifra(&llave, b, k);
		for (j = 0; j < 16 && i + j < largo; j++)
			s[i + j] = e[i + j] ^ k[j];
	}
}

static void firma(const u8 *ssid, int ns, const u8 *n, const u8 *c, u8 *f)
{
	const o8 *v[3] = { ssid, n, c };
	const size_t l[3] = { ns, 8, 32 };
	u8 m[20];

	hmac_sha1_v(llave_firma, 20, 3, v, l, m);
	memcpy(f, m, 16);
}

/* WIFI.INI: «Red=AUTO,nombre en hexadecimal,clave» por red (la clave,
 * vacía: abierta; si no, «2:» y en hexadecimal el número de un solo uso
 * (8), la clave preparada cifrada (32) y la firma (16)) */
static void guarda_recordadas(void);
static void lee_recordadas(void)
{
	static char b[12000];
	char r[96];
	long n;
	int i;
	char *l, *s;

	n_rec = 0;
	ruta(r, sizeof r, "WIFI.INI");
	n = lee_archivo(r, b, sizeof b - 1);
	if (n <= 0)
		return;
	b[n] = 0;
	pon_llave();
	for (l = b; *l && n_rec < MAX_RECORDADAS; ) {
		char *fin = l;
		while (*fin && *fin != '\n')
			fin++;
		if (*fin)
			*fin++ = 0;
		if ((l[0] | 32) == 'r' && (l[1] | 32) == 'e' && (l[2] | 32) == 'd' && l[3] == '=') {
			struct recordada *q = &rec[n_rec];
			memset(q, 0, sizeof *q);
			s = l + 4;
			q->autom = *s == '1';
			while (*s && *s != ',')
				s++;
			if (*s == ',')
				s++;
			q->ssid_n = de_hex(s, q->ssid, 32);
			q->ssid[q->ssid_n] = 0;
			while (*s && *s != ',')
				s++;
			if (*s == ',')
				s++;
			if (s[0] == '2' && s[1] == ':') {
				u8 t[56], f[16];
				if (de_hex(s + 2, t, 56) != 56) {
					hl_log(0, "WIFI.INI: la clave de «%s» está incompleta: no se usa\n", q->ssid);
					l = fin;
					continue;
				}
				firma(q->ssid, q->ssid_n, t, t + 8, f);
				if (memcmp(f, t + 40, 16) != 0) {
					hl_log(0, "WIFI.INI: la clave de «%s» no lleva la firma de este equipo: no se usa\n", q->ssid);
					l = fin;
					continue;
				}
				ctr(t, t + 8, q->pmk, 32);
				memset(t, 0, sizeof t);
			} else {
				q->abierta = 1;
			}
			if (q->ssid_n)
				n_rec++;
		}
		l = fin;
	}
	hl_log(2, "WIFI.INI: %d redes recordadas\n", n_rec);
	for (i = 0; i < n_rec; i++)
		hl_log(2, "  «%s»%s%s\n", rec[i].ssid, rec[i].abierta ? " (abierta)" : " (WPA2)", rec[i].autom ? ", se conecta sola" : "");
	memset(b, 0, sizeof b);
}

static void guarda_recordadas(void)
{
	static char b[12000];
	char *p = b;
	int i, k;

	pon_llave();
	p += snprintf(p, 400, "; WIFI.INI: las redes Wi-Fi que recuerda Hispa-64 (WIFID).\n"
		      "; No se guarda la contraseña: se guarda la clave ya preparada de la red,\n"
		      "; cifrada y firmada con la llave de este equipo (WIFI.LLV), que está al lado.\n"
		      "; No tocar a mano.\n");
	for (i = 0; i < n_rec; i++) {
		struct recordada *q = &rec[i];
		p += snprintf(p, 60, "; ");
		for (k = 0; k < q->ssid_n; k++)
			*p++ = (q->ssid[k] >= 32 && q->ssid[k] < 127) ? q->ssid[k] : '?';
		p += snprintf(p, 60, "\nRed=%d,", q->autom ? 1 : 0);
		p = a_hex(p, q->ssid, q->ssid_n);
		*p++ = ',';
		if (!q->abierta) {
			u8 t[56];
			if (s_getrandom(t, 8) != 8) {
				u32 a = hl_azar(), c = hl_azar();
				memcpy(t, &a, 4);
				memcpy(t + 4, &c, 4);
			}
			ctr(t, q->pmk, t + 8, 32);
			firma(q->ssid, q->ssid_n, t, t + 8, t + 40);
			*p++ = '2';
			*p++ = ':';
			p = a_hex(p, t, 56);
			memset(t, 0, sizeof t);
		}
		p += snprintf(p, 4, "\n");
	}
	if (escribe_archivo("WIFI.INI", b, p - b, 0) < 0)
		hl_log(0, "no se puede escribir %s/WIFI.INI\n", carpeta);
	memset(b, 0, sizeof b);
}

static struct recordada *busca_rec(const u8 *ssid, int n)
{
	int i;
	for (i = 0; i < n_rec; i++)
		if (rec[i].ssid_n == n && memcmp(rec[i].ssid, ssid, n) == 0)
			return &rec[i];
	return NULL;
}

static void recuerda(const u8 *ssid, int n, const u8 *pmk, int autom)
{
	struct recordada *q = busca_rec(ssid, n);

	if (q && !q->abierta && !pmk) {
		hl_log(1, "«%s» está recordada con contraseña: no se cambia a abierta\n", q->ssid);
		return;
	}
	if (!q) {
		if (n_rec == MAX_RECORDADAS) {
			memmove(&rec[0], &rec[1], sizeof(rec[0]) * (MAX_RECORDADAS - 1));
			n_rec--;
		}
		q = &rec[n_rec++];
	}
	memset(q, 0, sizeof *q);
	memcpy(q->ssid, ssid, n);
	q->ssid_n = n;
	if (pmk)
		memcpy(q->pmk, pmk, 32);
	q->abierta = pmk == NULL;
	q->autom = autom;
	guarda_recordadas();
}

static void olvida(const u8 *ssid, int n)
{
	struct recordada *q = busca_rec(ssid, n);
	if (!q)
		return;
	memmove(q, q + 1, (char *)&rec[n_rec] - (char *)(q + 1));
	n_rec--;
	guarda_recordadas();
}

/* ============================================ la cola para la pila (wlan0) */
#define NCOLA 64
static u8 cola[NCOLA][1536];
static u16 cola_n[NCOLA];
static int cola_cab, cola_fin;
static u32 perdidas;

void w_entrega_eth(const o8 *t, int n)
{
	int sig = (cola_fin + 1) % NCOLA;

	if (sig == cola_cab || n > 1514 || n < 14) {
		perdidas++;
		return;
	}
	memcpy(cola[cola_fin], t, n);
	cola_n[cola_fin] = n;
	cola_fin = sig;
}

/* ============================================= lo que se le dice a quien mira */
static char aviso[160];
static void avisa(const char *f, ...)
{
	va_list ap;
	va_start(ap, f);
	vsnprintf(aviso, sizeof aviso, f, ap);
	va_end(ap);
}

/* ===================================================== conectar, a trozos */
static struct pbkdf2 pb;
static int calculando;
static u8 c_ssid[33], c_ssid_n, c_autom, c_pmk[32];
static int c_nueva, c_abierta, c_recordar = 1, a_mano;
static u32 t_auto;

static struct w_red *red_vista_seg(const u8 *ssid, int n, int seg)
{
	struct w_red *l, *m = NULL;
	int k = w80211_redes(&l), i;

	for (i = 0; i < k; i++)
		if (l[i].ssid_n == n && memcmp(l[i].ssid, ssid, n) == 0 && (seg < 0 || l[i].seguridad == seg) &&
		    (!m || l[i].senal > m->senal))
			m = &l[i];
	return m;
}
#define red_vista(s, n) red_vista_seg(s, n, -1)

static void empieza(const u8 *ssid, int n, const u8 *pmk, int nueva, int autom)
{
	memcpy(c_ssid, ssid, n);
	c_ssid[n] = 0;
	c_ssid_n = n;
	c_nueva = nueva;
	c_autom = autom;
	c_abierta = pmk == NULL;
	if (pmk)
		memcpy(c_pmk, pmk, 32);
	a_mano = 0;
	w80211_conectar(ssid, n, pmk);
	avisa("Conectando con «%s»...", c_ssid);
}

static void conecta_sola(void)
{
	struct w_info i;
	struct recordada *m = NULL;
	int k, mejor = -1000;

	if (a_mano || calculando || !listo || w80211_barriendo())
		return;
	w80211_estado(&i);
	if (i.estado != W_PARADO)
		return;
	if (i.ssid_n && i.fallo != W_F_NO_ESTA && red_vista_seg(i.ssid, i.ssid_n, c_abierta ? W_SEG_ABIERTA : W_SEG_WPA2))
		return;
	for (k = 0; k < n_rec; k++) {
		struct w_red *v;
		if (!rec[k].autom)
			continue;
		v = red_vista_seg(rec[k].ssid, rec[k].ssid_n, rec[k].abierta ? W_SEG_ABIERTA : W_SEG_WPA2);
		if (v && v->senal > mejor) {
			mejor = v->senal;
			m = &rec[k];
		}
	}
	if (!m) {
		if (!i.ssid_n && (int)(hl_pentium_tics() - t_auto) >= 0 && n_rec) {
			t_auto = hl_pentium_tics() + 30 * HZ_;
			w80211_barrer();
		}
		return;
	}
	if (i.ssid_n == m->ssid_n && memcmp(i.ssid, m->ssid, m->ssid_n) == 0 && c_abierta == m->abierta)
		return;
	c_recordar = 1;
	hl_log(2, "Se conecta sola a la red recordada «%s» (%d dBm)\n", m->ssid, mejor);
	empieza(m->ssid, m->ssid_n, m->abierta ? NULL : m->pmk, 0, 1);
}

static const char *const por_que[] = {
	"", "la red no se ve", "el punto de acceso no contesta", "el punto de acceso no deja entrar",
	"el punto de acceso no contesta a la asociación", "el punto de acceso no acepta la asociación",
	"la contraseña no es la de esta red", "la red usa una seguridad que no se admite (hace falta WPA2-Personal con AES)",
	"el punto de acceso nos ha echado", "se ha perdido la red",
	"el acuerdo de claves no sale bien y han llegado mensajes con la firma mal (¿otro equipo haciéndose pasar por el punto de acceso?)"
};

static void sigue_conexion(void)
{
	static int visto = -1, fallo_visto = -1;
	static u32 renov_visto;
	struct w_info i;

	if (calculando) {
		if (pbkdf2_sigue(&pb, 256, c_pmk)) {
			calculando = 0;
			memset(&pb, 0, sizeof pb);
			hl_log(2, "Clave de «%s» preparada\n", c_ssid);
			empieza(c_ssid, c_ssid_n, c_pmk, 1, c_autom);
		}
		return;
	}
	if (!listo)
		return;
	w80211_estado(&i);
	if (i.renov_ptk + i.renov_gtk != renov_visto) {
		renov_visto = i.renov_ptk + i.renov_gtk;
		vuelca_registro();
	}
	if (i.estado == visto && i.fallo == fallo_visto)
		return;
	visto = i.estado;
	fallo_visto = i.fallo;
	if (i.estado == W_CONECTADO) {
		avisa("Conectado a «%s».", i.ssid);
		hl_log(2, "Conectado a «%s» (canal %u, %d dBm)\n", i.ssid, i.canal, i.senal);
		if (c_ssid_n && i.ssid_n == c_ssid_n && memcmp(i.ssid, c_ssid, c_ssid_n) == 0 && c_nueva) {
			if (c_recordar) {
				recuerda(c_ssid, c_ssid_n, (c_abierta || i.seguridad == W_SEG_ABIERTA) ? NULL : c_pmk, c_autom);
				hl_log(2, "La red «%s» queda recordada en WIFI.INI%s\n", c_ssid, c_autom ? " (se conectará sola)" : "");
			} else {
				hl_log(2, "La red «%s» no se recuerda (así se ha pedido)\n", c_ssid);
			}
			c_nueva = 0;
		}
		vuelca_registro();
		return;
	}
	if (i.estado == W_PARADO && i.fallo != W_F_NADA) {
		avisa("No se conecta a «%s»: %s.", i.ssid, i.fallo < 11 ? por_que[i.fallo] : "?");
		hl_log(1, "No se conecta a «%s»: %s\n", i.ssid, i.fallo < 11 ? por_que[i.fallo] : "?");
		if (i.fallo != W_F_CLAVE && i.fallo != W_F_SEGURIDAD)
			diagnostico(DIAG_NO_CONECTA, i.fallo < 11 ? por_que[i.fallo] : "no conecta");
		if (c_nueva && (i.fallo == W_F_CLAVE || i.fallo == W_F_SEGURIDAD)) {
			w80211_desconectar();
			c_nueva = 0;
			a_mano = 1;
			hl_log(1, "No se recuerda «%s»: %s\n", c_ssid, por_que[i.fallo]);
		}
		vuelca_registro();
	}
}

/* =========================================================== el diagnóstico */
static void diagnostico(int causa, const char *que)
{
	struct w_info i;
	d32 bien = 0, mal = 0;
	int vel = 0;

	if (diag_hecho & causa)
		return;
	diag_hecho |= causa;
	hl_log(2, "==== DIAGNÓSTICO: %s ====\n", que);
	{
		char pci[32] = "";
		if (aparato != 0xFFFFFFFF)
			snprintf(pci, sizeof pci, " en el PCI %02x:%02x.%u", aparato >> 16, (aparato >> 11) & 31, (aparato >> 8) & 7);
		hl_log(2, "Tarjeta: %s%s; controlador: %s\n", nombre_tarjeta, pci, cond ? cond->familia : "(ninguno: no se ha llegado a montar)");
	}
	hl_log(2, "WIFID %s; radio %s; %u s desde que empezó\n", VERSION, listo ? "en marcha" : "PARADA",
	       (hl_pentium_tics() - diag_t0) / HZ_);
	if (listo) {
		w80211_estado(&i);
		hl_log(2, "Estado %u, fallo %u, canal %u, señal %d dBm; redes vistas %u; enviadas %u, recibidas %u, reconexiones %u\n",
		       i.estado, i.fallo, i.canal, i.senal, i.nredes, i.tx, i.rx, i.reconexiones);
		if (cond && cond->cuentas) {
			cond->cuentas(&bien, &mal, &vel);
			hl_log(2, "La radio: tramas buenas %u, malas %u, velocidad %d\n", (unsigned)bien, (unsigned)mal, vel);
		}
		if (cond && cond->resumen)
			cond->resumen();
	}
	hl_log(2, "Este registro está en %s/WIFI.LOG (y lo da la orden «WIFI registro»): páseselo a quien le ayude.\n", carpeta);
	hl_log(2, "==== FIN DEL DIAGNÓSTICO ====\n");
	vuelca_registro();
}

static void mira_busqueda(void)
{
	static int barria, vacias;
	struct w_info i;

	w80211_estado(&i);
	if (barria && !i.barriendo && i.nredes == 0 && i.estado != W_CONECTADO) {
		vacias++;
		if (vacias >= 2)
			diagnostico(DIAG_SIN_REDES, "la tarjeta busca, pero no ve ninguna red");
	}
	if (i.nredes > 0)
		vacias = 0;
	barria = i.barriendo;
}

/* ====================================================== wlan0 en el núcleo */
static int en_red;			/* wlan0 dada de alta */
static int enlace_dicho = -1, senal_dicha;

static void ponerse_en_red(void)
{
	u8 mac[8];
	long r;

	memset(mac, 0, sizeof mac);
	if (la_radio)
		memcpy(mac, la_radio->mac, 6);
	r = hw_610(HW_ALTA, (long)mac, (long)nombre_tarjeta, 0, 0);
	if (r < 0) {
		hl_log(0, "el núcleo no da de alta wlan0 (%ld)\n", r);
		return;
	}
	en_red = 1;
	enlace_dicho = -1;
	hl_log(2, "wlan0: la interfaz %ld de la pila de red, MAC %02X:%02X:%02X:%02X:%02X:%02X\n", r, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

/* lo de cada vuelta con la pila: el enlace, lo que ha llegado y lo que hay
 * que mandar. Da 1 si ha habido tramas */
static int con_la_pila(void)
{
	struct w_info i;
	int e = 0, s = 0, hubo = 0, vel = 54;
	static u8 t[1600];
	long n;

	if (!en_red)
		return 0;
	if (listo) {
		w80211_estado(&i);
		e = i.estado == W_CONECTADO;
		s = i.senal;
	}
	if (e != enlace_dicho || (e && (s - senal_dicha > 3 || senal_dicha - s > 3))) {
		hw_610(HW_ENLACE, e, vel, s, 0);
		if (e != enlace_dicho)
			hl_log(2, "wlan0: %s\n", e ? "con enlace (asociado y con las claves puestas)" : "sin enlace");
		enlace_dicho = e;
		senal_dicha = s;
	}
	while (cola_cab != cola_fin) {
		hw_610(HW_ENTREGA, (long)cola[cola_cab], cola_n[cola_cab], 0, 0);
		cola_cab = (cola_cab + 1) % NCOLA;
		hubo = 1;
	}
	while ((n = hw_610(HW_RECOGE, (long)t, sizeof t, 0, 0)) > 0) {
		if (listo && e)
			w80211_enviar_eth(t, (int)n);
		hubo = 1;
	}
	return hubo;
}

/* ======================================================== los pedidos */
static u8 pedido[sizeof(struct w_pedido) + 4096 + 64];
static u8 resp_b[8192];

static void contesta(long v, const void *d, u32 n)
{
	if (n > sizeof resp_b - 8)
		n = sizeof resp_b - 8;
	memcpy(resp_b, &v, 8);
	if (n && d != resp_b + 8)
		memmove(resp_b + 8, d, n);
	hw_610(HW_PED_CONTESTA, (long)resp_b, 8 + n, 0, 0);
}

static void estado_ui(struct w_estado_ui *s)
{
	struct w_info i;

	memset(s, 0, sizeof *s);
	s->radio = listo;
	s->calculando = calculando;
	snprintf(s->tarjeta, sizeof s->tarjeta, "%s", nombre_tarjeta);
	snprintf(s->aviso, sizeof s->aviso, "%s", aviso);
	if (!listo)
		return;
	w80211_estado(&i);
	s->estado = i.estado;
	s->fallo = i.fallo;
	s->canal = i.canal;
	s->senal = i.senal;
	s->seguridad = i.seguridad;
	s->barriendo = i.barriendo;
	s->nredes = i.nredes;
	s->tx = i.tx;
	s->rx = i.rx;
	s->reconexiones = i.reconexiones;
	s->ssid_n = i.ssid_n;
	memcpy(s->ssid, i.ssid, 33);
	memcpy(s->mac, i.mac, 6);
	if (calculando) {
		s->ssid_n = c_ssid_n;
		memcpy(s->ssid, c_ssid, 33);
	}
	{
		struct recordada *q = s->ssid_n ? busca_rec(s->ssid, s->ssid_n) : NULL;
		s->autom = q ? q->autom : c_autom;
	}
}

static int conectar(const struct w_pedido *p, const u8 *d)
{
	u32 n = p->cab[0], nc = p->cab[1];
	struct w_red *v;
	struct recordada *q;
	char clave[72];
	int seg;

	if (!listo)
		return W_R_SIN_RADIO;
	if (n == 0 || n > 32 || n + nc > p->largo || nc > 64)
		return W_R_NO_SE_VE;
	seg = (int)((p->cab[2] >> 8) & 0xff) - 1;
	c_recordar = !(p->cab[2] & 2);
	q = busca_rec(d, n);
	if (seg >= 0)
		v = red_vista_seg(d, n, seg);
	else if (nc > 0 || (q && !q->abierta))
		v = red_vista_seg(d, n, W_SEG_WPA2);
	else
		v = red_vista(d, n);
	if (!v && seg < 0 && nc == 0)
		v = red_vista(d, n);
	if (v && v->seguridad != W_SEG_ABIERTA && v->seguridad != W_SEG_WPA2)
		return W_R_NO_ADMITIDA;
	if (v && v->seguridad == W_SEG_ABIERTA) {
		if (q && !q->abierta) {
			hl_log(1, "«%s» está recordada con contraseña (WPA2) y esta es abierta: no se conecta (¿una red falsa?)\n", q->ssid);
			avisa("Hay una red abierta que se llama como «%s», que se recordó con contraseña: puede ser falsa y no se usa.", q->ssid);
			return W_R_GEMELA;
		}
		empieza(d, n, NULL, 1, p->cab[2] & 1);
		return W_R_BIEN;
	}
	if (nc == 0) {
		if (q && !q->abierta) {
			if (q->autom != (p->cab[2] & 1)) {
				q->autom = p->cab[2] & 1;
				guarda_recordadas();
			}
			empieza(d, n, q->pmk, 0, q->autom);
			return W_R_BIEN;
		}
		return W_R_FALTA_CLAVE;
	}
	if (nc == 64) {
		u8 k[32];
		memcpy(clave, d + n, 64);
		if (de_hex(clave, k, 32) == 32) {
			empieza(d, n, k, 1, p->cab[2] & 1);
			memset(k, 0, sizeof k);
			memset(clave, 0, sizeof clave);
			return W_R_BIEN;
		}
	}
	if (nc < 8 || nc > 63)
		return W_R_CLAVE_CORTA;
	memcpy(clave, d + n, nc);
	clave[nc] = 0;
	memcpy(c_ssid, d, n);
	c_ssid[n] = 0;
	c_ssid_n = n;
	c_autom = p->cab[2] & 1;
	pbkdf2_empieza(&pb, clave, d, n);
	memset(clave, 0, sizeof clave);
	calculando = 1;
	w80211_desconectar();
	avisa("Preparando la clave de «%s»...", c_ssid);
	hl_log(2, "Se pide conectar con «%s» (con una contraseña de %u octetos: se prepara la clave)\n", c_ssid, nc);
	return W_R_BIEN;
}

static void atiende(struct w_pedido *p, u8 *d)
{
	switch (p->op) {
	case WO_ESTADO: {
		struct w_estado_ui s;
		estado_ui(&s);
		contesta(0, &s, sizeof s);
		return;
	}
	case WO_BUSCAR:
		if (listo && !w80211_barriendo())
			w80211_barrer();
		contesta(listo ? 0 : W_R_SIN_RADIO, NULL, 0);
		return;
	case WO_REDES: {
		struct w_red *l;
		struct w_red_ui *u = (struct w_red_ui *)(resp_b + 8);
		struct w_info i;
		int n = listo ? w80211_redes(&l) : 0, k, m = 0;
		memset(&i, 0, sizeof i);
		if (listo)
			w80211_estado(&i);
		for (k = 0; k < n && (m + 1) * (int)sizeof(*u) <= (int)sizeof resp_b - 8; k++) {
			struct recordada *q = busca_rec(l[k].ssid, l[k].ssid_n);
			int j, ya = 0;
			if (q && (q->abierta != (l[k].seguridad == W_SEG_ABIERTA)))
				q = NULL;
			for (j = 0; j < m; j++)
				if (u[j].ssid_n == l[k].ssid_n && memcmp(u[j].ssid, l[k].ssid, l[k].ssid_n) == 0 && u[j].seguridad == l[k].seguridad) {
					ya = 1;
					if (l[k].senal > u[j].senal) {
						u[j].senal = l[k].senal;
						u[j].canal = l[k].canal;
						memcpy(u[j].bssid, l[k].bssid, 6);
					}
				}
			if (ya)
				continue;
			memset(&u[m], 0, sizeof u[m]);
			u[m].canal = l[k].canal;
			u[m].senal = l[k].senal;
			u[m].seguridad = l[k].seguridad;
			u[m].ssid_n = l[k].ssid_n;
			memcpy(u[m].ssid, l[k].ssid, 32);
			memcpy(u[m].bssid, l[k].bssid, 6);
			if (q)
				u[m].marcas |= WR_RECORDADA | (q->autom ? WR_AUTO : 0);
			if (i.estado == W_CONECTADO && i.ssid_n == l[k].ssid_n && memcmp(i.ssid, l[k].ssid, i.ssid_n) == 0 && i.seguridad == l[k].seguridad)
				u[m].marcas |= WR_CONECTADA;
			m++;
		}
		for (k = 1; k < m; k++) {
			struct w_red_ui t = u[k];
			int j = k - 1;
			while (j >= 0 && u[j].senal < t.senal) {
				u[j + 1] = u[j];
				j--;
			}
			u[j + 1] = t;
		}
		contesta(m, u, m * sizeof(*u));
		return;
	}
	case WO_RECORDADAS: {
		struct w_red_ui *u = (struct w_red_ui *)(resp_b + 8);
		int k;
		for (k = 0; k < n_rec; k++) {
			memset(&u[k], 0, sizeof u[k]);
			u[k].seguridad = rec[k].abierta ? WS_ABIERTA : WS_WPA2;
			u[k].ssid_n = rec[k].ssid_n;
			memcpy(u[k].ssid, rec[k].ssid, 32);
			u[k].marcas = WR_RECORDADA | (rec[k].autom ? WR_AUTO : 0);
		}
		contesta(n_rec, u, n_rec * sizeof(*u));
		return;
	}
	case WO_CONECTAR:
		contesta(conectar(p, d), NULL, 0);
		memset(d, 0, p->largo);
		return;
	case WO_DESCONECTAR:
		calculando = 0;
		if (listo)
			w80211_desconectar();
		a_mano = 1;
		c_nueva = 0;
		avisa("Desconectado.");
		hl_log(2, "Desconectado (a mano)\n");
		contesta(0, NULL, 0);
		return;
	case WO_OLVIDAR: {
		struct w_info i;
		u32 n = p->largo > 32 ? 32 : p->largo;
		int habia = busca_rec(d, n) != NULL;
		if (listo) {
			w80211_estado(&i);
			if (i.ssid_n == n && memcmp(i.ssid, d, n) == 0) {
				w80211_desconectar();
				a_mano = 1;
			}
		}
		olvida(d, n);
		avisa("Red olvidada.");
		hl_log(2, "Red olvidada (%u letras)\n", n);
		contesta(habia ? 0 : 1, NULL, 0);
		return;
	}
	case WO_AUTO: {
		u32 n = p->largo > 32 ? 32 : p->largo;
		struct recordada *q = busca_rec(d, n);
		if (q) {
			q->autom = p->cab[0] & 1;
			guarda_recordadas();
		}
		if (c_ssid_n == n && memcmp(c_ssid, d, n) == 0)
			c_autom = p->cab[0] & 1;
		contesta(q ? 0 : 1, NULL, 0);
		return;
	}
	case WO_SIMCORTE:
		if (!simulada || p->cab[0] > 600 || p->cab[1] > 2 || (p->cab[0] == 0 && p->cab[1] == 0)) {
			contesta(-22, NULL, 0);
			return;
		}
		if (p->cab[1])
			sim_ip_otra = p->cab[1] == 1;
		if (p->cab[0]) {
			sim_ausente = 1;
			sim_vuelve = hl_pentium_tics() + p->cab[0] * HZ_;
		}
		hl_log(2, "SIM: el punto de acceso desaparece %u s; DHCP da la 192.168.77.%u\n", p->cab[0], sim_ip_otra ? 11 : 10);
		contesta(0, NULL, 0);
		return;
	case WO_REGISTRO: {
		/* lo último de WIFI.LOG (hasta 8 KB), con el resumen delante */
		struct w_estado_ui s;
		char r[96];
		static char t[8192];
		int n;
		long l, f;
		estado_ui(&s);
		vuelca_registro();
		n = snprintf(t, sizeof t,
			     "WIFID %s: %s; radio %s; estado %u, fallo %u, red «%s», canal %u, señal %d dBm; "
			     "enviadas %u, recibidas %u, reconexiones %u, perdidas (cola) %u; registro en %s/WIFI.LOG\n",
			     VERSION, nombre_tarjeta, listo ? "en marcha" : "PARADA", s.estado, s.fallo, s.ssid, s.canal, s.senal,
			     s.tx, s.rx, s.reconexiones, perdidas, carpeta);
		ruta(r, sizeof r, "WIFI.LOG");
		l = largo_de(r);
		f = s_open(r, O_RDONLY, 0);
		if (f >= 0) {
			long des = l - (long)(sizeof t - 1 - n), k;
			if (des < 0)
				des = 0;
			s_lseek(f, des, 0);
			while (n < (int)sizeof t - 1 && (k = s_read(f, t + n, sizeof t - 1 - n)) > 0)
				n += k;
			s_close(f);
		}
		contesta(n, t, n);
		return;
	}
	}
	contesta(-22, NULL, 0);
}

/* ============================================== buscar y encender la tarjeta */
static void busca_aparato(void)
{
	int bus, df, i;

	for (bus = 0; bus < 256; bus++)
		for (df = 0; df < 256; df++) {
			u32 id = hl_pci_lee(bus, df, 0);
			if (id == 0xffffffff || (id & 0xffff) == 0xffff || id == 0) {
				if (!(df & 7))
					df += 7;
				continue;
			}
			if ((id & 0xffff) == 0x14e4)
				for (i = 0; ids_brcm[i]; i++)
					if ((id >> 16) == ids_brcm[i])
						goto hallado;
			if ((id & 0xffff) == 0x168c)
				for (i = 0; ids_ath[i]; i++)
					if ((id >> 16) == ids_ath[i])
						goto hallado;
			if (iwl_reconoce(id, NULL) >= 0)
				goto hallado;
			if ((hl_pci_lee(bus, df, 8) >> 24) == 0x02)
				hl_log(2, "PCI %02x:%02x.%d: %04X:%04X (red; clase %06X)\n", bus, df >> 3, df & 7,
				       id & 0xffff, id >> 16, hl_pci_lee(bus, df, 8) >> 8);
			if (!(df & 7) && !(hl_pci_lee(bus, df, 0x0c) & 0x800000))
				df += 7;
			continue;
hallado:
			aparato = (bus << 16) | (df << 8);
			{
				const char *m = NULL;
				if (iwl_reconoce(id, &m) >= 0 && m)
					snprintf(nombre_tarjeta, sizeof nombre_tarjeta, "%s", m);
				else
					snprintf(nombre_tarjeta, sizeof nombre_tarjeta, "%s %04X:%04X",
						 (id & 0xffff) == 0x14e4 ? "Broadcom" : (id & 0xffff) == 0x168c ? "Atheros" : "Intel",
						 id & 0xffff, id >> 16);
			}
			hl_log(2, "PCI %02x:%02x.%d: %04X:%04X, %s\n", bus, df >> 3, df & 7, id & 0xffff, id >> 16, nombre_tarjeta);
			return;
		}
}

/* el firmware: las carpetas donde se busca, por orden */
#define MAX_CARPETAS 24
static char carpetas_fw[MAX_CARPETAS][64];
static int n_carpetas;

static void pon_carpeta(const char *c)
{
	if (n_carpetas < MAX_CARPETAS)
		snprintf(carpetas_fw[n_carpetas++], sizeof carpetas_fw[0], "%s", c);
}

/* [0.13.2, SB-4 y F23 de la revisión] ¿hay cuentas de usuario? (la base de
 * USUARIOS: entonces lo de las demás particiones y /tmp lo puede poner cualquiera) */
static int hay_cuentas(void)
{
	long f = s_open("/casa/.hispa/usuarios", O_RDONLY, 0);

	if (f < 0)
		return 0;
	s_close(f);
	return 1;
}

static void haz_carpetas(void)
{
	static char b[4096];
	long f, n, k;
	char c[64];

	n_carpetas = 0;
	pon_carpeta("/casa/firmware");
	pon_carpeta("/sistema/firmware");
	/* con cuentas, solo esas dos (y la unidad): el firmware lo analiza este
	 * servicio, de uid 0 y con DMA; el de una memoria USB o de otra partición
	 * lo pondría cualquiera */
	if (hay_cuentas()) {
		pon_carpeta("");
		return;
	}
	/* cada partición montada (/nvme0p1, /usb0p1...): la EFI y la memoria USB */
	f = s_open("/", O_RDONLY | O_DIRECTORY, 0);
	if (f >= 0) {
		while ((n = s_getdents(f, b, sizeof b)) > 0)
			for (k = 0; k < n; ) {
				struct s_dirent *e = (struct s_dirent *)(b + k);
				k += e->reclen;
				if (e->tipo != 4 || e->nombre[0] == '.' || !strcmp(e->nombre, "casa") || !strcmp(e->nombre, "sistema") ||
				    !strcmp(e->nombre, "proc") || !strcmp(e->nombre, "dev") || !strcmp(e->nombre, "tmp") || !strcmp(e->nombre, "etc") ||
				    !strcmp(e->nombre, "lib") || !strcmp(e->nombre, "sys"))
					continue;
				snprintf(c, sizeof c, "/%s/firmware", e->nombre);
				pon_carpeta(c);
				snprintf(c, sizeof c, "/%s/EFI/HISPA64/firmware", e->nombre);
				pon_carpeta(c);
			}
		s_close(f);
	}
	pon_carpeta("/firmware");
	pon_carpeta("");		/* la unidad (las pruebas: los módulos de GRUB) */
}

/* lee el archivo r entero en el montón: su largo, o < 0 */
static long lee_al_monton(const char *r, u8 **sal, long min, long max)
{
	long l = largo_de(r), n;
	u8 *b;

	if (l < 0)
		return l;
	if (l < min || l > max)
		return -27;
	b = hl_malloc(l + 16);
	if (!b) {
		hl_log(0, "No cabe %s (%ld octetos) en la memoria de la tarjeta\n", r, l);
		return -12;
	}
	n = lee_archivo(r, b, l);
	if (n != l) {
		hl_free(b);
		hl_log(0, "No se puede leer %s\n", r);
		return -5;
	}
	*sal = b;
	return l;
}

/* (INTEL) el primero que haya con el nombre de linux-firmware; si no,
 * cualquier .ucode con la cabecera TLV de iwlwifi */
static int carga_fw_intel(void)
{
	const char *const *nombres = iwl_nombres_fw();
	char r[160];
	int i, k;
	u8 *b;
	long l;

	for (i = 0; nombres && nombres[i]; i++)
		for (k = 0; k < n_carpetas; k++) {
			snprintf(r, sizeof r, "%s/%s", carpetas_fw[k], nombres[i]);
			l = lee_al_monton(r, &b, 1024, 4l * 1024 * 1024);
			if (l == -12)
				return -1;
			if (l > 0) {
				hl_log(2, "Firmware de Intel: %s, %ld octetos\n", r, l);
				return iwl_pon_fw(b, l, nombres[i]) == 0 ? 0 : -1;
			}
		}
	for (k = 0; nombres && nombres[0] && k < n_carpetas; k++) {
		static char d[4096];
		long f = s_open(carpetas_fw[k][0] ? carpetas_fw[k] : "/", O_RDONLY | O_DIRECTORY, 0), n, j;
		if (f < 0)
			continue;
		while ((n = s_getdents(f, d, sizeof d)) > 0)
			for (j = 0; j < n; ) {
				struct s_dirent *e = (struct s_dirent *)(d + j);
				int m = strlen(e->nombre);
				j += e->reclen;
				if (m < 6 || e->tipo == 4 || (e->nombre[m - 5] != '.') || (e->nombre[m - 4] | 32) != 'u' || (e->nombre[m - 3] | 32) != 'c' ||
				    (e->nombre[m - 2] | 32) != 'o' || (e->nombre[m - 1] | 32) != 'd')
					continue;
				snprintf(r, sizeof r, "%s/%s", carpetas_fw[k], e->nombre);
				l = lee_al_monton(r, &b, 1024, 4l * 1024 * 1024);
				if (l <= 0)
					continue;
				if (!(b[0] == 0 && b[1] == 0 && b[2] == 0 && b[3] == 0 && b[4] == 'I' && b[5] == 'W' && b[6] == 'L' && b[7] == '\n')) {
					hl_free(b);
					continue;
				}
				s_close(f);
				hl_log(2, "Firmware de Intel: %s, %ld octetos (con otro nombre)\n", r, l);
				return iwl_pon_fw(b, l, nombres[0]) == 0 ? 0 : -1;
			}
		s_close(f);
	}
	hl_log(0, "FALTA EL FIRMWARE de la tarjeta Intel. Es de Intel (no es libre: no va con Hispa-64).\n");
	for (i = 0; nombres && nombres[i]; i++)
		hl_log(0, "  Se ha buscado %s\n", nombres[i]);
	hl_log(0, "  en /casa/firmware, /sistema/firmware y las carpetas «firmware» y «EFI/HISPA64/firmware» de cada partición.\n");
	hl_log(0, "  Bájelo de linux-firmware (https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/tree/intel/iwlwifi)\n");
	hl_log(0, "  y cópielo, con ese nombre, a la carpeta «firmware» de la memoria USB (la partición que se ve desde Windows) o a /casa/firmware.\n");
	avisa("Falta el firmware de la tarjeta Intel (%s): mire «WIFI registro».", nombres && nombres[0] ? nombres[0] : "?");
	return -1;
}

/* (BROADCOM) el microcódigo de linux-firmware (brcm/bcm43xx-0.fw y
 * bcm43xx_hdr-0.fw), con su nombre o con el de Hispa-Pentium */
static void carga_fw_brcm(void)
{
	static const char *const n0[] = { "bcm43xx-0.fw", "BCM43XX.FW", NULL }, *const n1[] = { "bcm43xx_hdr-0.fw", "BCM43XXH.FW", NULL };
	const char *const *nn[2] = { n0, n1 };
	static const char *const linux_n[2] = { "brcm/bcm43xx-0.fw", "brcm/bcm43xx_hdr-0.fw" };
	char r[160];
	int q, i, k;
	u8 *b;
	long l;

	for (q = 0; q < 2; q++) {
		for (i = 0; nn[q][i]; i++)
			for (k = 0; k < n_carpetas; k++) {
				snprintf(r, sizeof r, "%s/%s", carpetas_fw[k], nn[q][i]);
				l = lee_al_monton(r, &b, 16, 1024 * 1024);
				if (l > 0) {
					hl_fw_pon(q, linux_n[q], b, l);
					hl_log(2, "Microcódigo de Broadcom: %s, %ld octetos\n", r, l);
					goto otro;
				}
			}
		hl_log(1, "No está %s (el microcódigo de las Broadcom: de linux-firmware, brcm/; póngalo en /casa/firmware)\n", nn[q][0]);
		avisa("Falta el microcódigo de la tarjeta Broadcom (%s): mire «WIFI registro».", nn[q][0]);
otro:		;
	}
}

static int arranca_fin(void);
static int arranca(void)
{
	u32 t, u, pk;
	int k, e = 1;
	long r;

	r = hl_tiempo_inicia();
	if ((int)r < 0) {
		hl_log(0, "este procesador no tiene contador de tiempo (TSC) (%d)\n", (int)r);
		return -1;
	}
	hl_log(2, "Procesador: %u MHz (TSC)\n", hl_tsc_khz() / 1000);
	if (simulada) {
		hl_log(2, "RADIO SIMULADA: red «%s», canal 6 (para probar sin la tarjeta)\n", "HispaPrueba");
		sim_configura("HispaPrueba", "clave de prueba", 6);
		sim_renovar_pares_cada = 6000;
		sim_renovar_grupo_cada = 9000;
		hl_log(2, "RADIO SIMULADA: renueva la clave por pares cada 6 s y la de grupo cada 9 s\n");
		la_radio = sim_radio();
		snprintf(nombre_tarjeta, sizeof nombre_tarjeta, "Wi-Fi simulada (pruebas)");
		w80211_inicia(la_radio);
		listo = 1;
		return 0;
	}
	haz_carpetas();
#ifdef CHIP_SIMULADO
	hl_log(2, "NÚCLEO DE PRUEBAS: tarjeta %s simulada, red «HispaPrueba» en el canal 6\n", tsim_4313 ? "BCM4313" : "BCM43224");
	sim_configura("HispaPrueba", "clave de prueba", 6);
	sim_renovar_pares_cada = 6000;
	sim_renovar_grupo_cada = 9000;
	ap_sim = sim_radio();
	tarjeta_sim_monta(ap_sim);
#endif
	busca_aparato();
#ifndef CHIP_SIMULADO
	/* tomarla antes de nada: el núcleo solo deja escribir su configuración
	 * y ver sus registros (y se los quita si el servicio se acaba) */
	if (aparato != 0xFFFFFFFF) {
		r = hw_610(HW_TOMA, aparato >> 16, (aparato >> 8) & 0xff, 0, 0);
		if (r < 0) {
			hl_log(0, "el núcleo no deja tomar la tarjeta (%ld)\n", r);
			return -1;
		}
	}
#endif
	for (k = 0; k < (int)ARRAY_SIZE(conductores) && e == 1; k++) {
		e = conductores[k].busca();
		if (e == 0)
			cond = &conductores[k];
	}
	vuelca_registro();
	if (e == 1) {
		hl_log(0, "no hay ninguna tarjeta Wi-Fi de las admitidas:\n");
		for (k = 0; k < (int)ARRAY_SIZE(conductores); k++)
			hl_log(0, "  %s\n", conductores[k].familia);
		if (aparato != 0xFFFFFFFF)
			avisa("La tarjeta %s todavía no funciona en Hispa-64: mire «WIFI registro».", nombre_tarjeta);
		else
			avisa("No hay ninguna tarjeta Wi-Fi de las que sabe llevar Hispa-64.");
		return -1;
	}
	if (e < 0)
		return -1;
	hl_log(2, "Se usa la radio de las %s\n", cond->familia);
	hl_log(2, "PASO 1 de 3 hecho: tarjeta encontrada. Sigue el 2: despertarla, leer sus datos de fábrica y montar el controlador\n");
	vuelca_registro();
	if (cond->busca == brcm_busca)
		carga_fw_brcm();
	if (cond->busca == iwl_busca && carga_fw_intel() < 0)
		return -1;
	e = cond->monta(&la_radio);
	hl_monton_info(&t, &u, &pk);
	if (e) {
		hl_log(0, "PASO 2 de 3: el controlador no se ha podido montar (%d)\n", e);
		return -1;
	}
	hl_log(2, "PASO 2 de 3 hecho: controlador montado (montón: %u KB). Sigue el 3: encender la radio\n", u >> 10);
	vuelca_registro();
	e = cond->enciende();
	if (e == -10 && cond->apagada) {
		hl_log(0, "PASO 3 de 3: la radio está apagada por la patilla W_DISABLE# de la tarjeta (%d)\n", e);
		hl_log(2, "Se mira la patilla cada segundo: al pulsar la tecla del Wi-Fi (o mover el interruptor), la radio se enciende sola\n");
		rf_espera = 1;
		rf_desde = rf_mirada = hl_pentium_tics();
		rf_dicho = 0;
		return -2;
	}
	if (e < 0) {
		hl_log(0, "PASO 3 de 3: la radio no se enciende (%d)\n", e);
		return -1;
	}
	return arranca_fin();
}

static int arranca_fin(void)
{
	u32 t, u, pk;

	if (la_radio->nombre)
		snprintf(nombre_tarjeta, sizeof nombre_tarjeta, "%s", la_radio->nombre);
#ifdef CHIP_SIMULADO
	canal_real = la_radio->canal; la_radio->canal = canal_sim;
	sondear_real = la_radio->sondear; la_radio->sondear = sondear_sim;
#endif
	w80211_inicia(la_radio);
	listo = 1;
	hl_monton_info(&t, &u, &pk);
	if (hl_monton_repasa() < 0)
		return -1;
	hl_log(2, "PASO 3 de 3 hecho: radio en marcha (montón: %u KB, pico %u KB de %u)\n", u >> 10, pk >> 10, t >> 10);
	return 0;
}

static void mira_patilla(void)
{
	u32 ahora = hl_pentium_tics(), s;
	int a, e;

	if (!rf_espera || listo || ahora - rf_mirada < HZ_)
		return;
	rf_mirada = ahora;
	s = (ahora - rf_desde) / HZ_;
	a = cond->apagada();
	if (a > 0) {
		if (s >= rf_dicho + 60) {
			rf_dicho = s - s % 60;
			hl_log(2, "La patilla W_DISABLE# sigue diciendo APAGADA (%u s esperando): pulse la tecla del Wi-Fi\n", s);
			vuelca_registro();
		}
		return;
	}
	if (a < 0) {
		rf_espera = 0;
		return;
	}
	hl_log(2, "La patilla W_DISABLE# dice ahora ENCENDIDA (a los %u s): se enciende la radio\n", s);
	cond->patilla("al soltarse");
	cada_linea = 1;
	e = cond->enciende();
	if (e == -10) {
		cada_linea = 0;
		return;
	}
	rf_espera = 0;
	if (e < 0 || arranca_fin() < 0) {
		hl_log(0, "PASO 3 de 3: la radio no se enciende (%d) (después de soltarse la patilla)\n", e);
		diag_hecho &= ~DIAG_ARRANQUE;
		diagnostico(DIAG_ARRANQUE, "la patilla se ha soltado, pero la radio no se ha podido encender");
	} else {
		avisa("Radio encendida.");
		w80211_barrer();
		ponerse_en_red();
	}
	cada_linea = 0;
	vuelca_registro();
}

/* =================================== (PRUEBAS) el aparato «edu» de QEMU */
/* Toma el «edu» (1234:11E8), mira su registro de identidad y el de vida
 * (devuelve lo que se le escribe, al revés), y le pide un DMA de ida y
 * vuelta con el bloque de memoria del núcleo: de la memoria a su búfer
 * (0x40000) y de vuelta a otro sitio; lo copiado tiene que ser igual. Es lo
 * mismo que hace una tarjeta Wi-Fi de verdad con sus anillos: las
 * direcciones físicas del bloque, que solo da el núcleo */
static int prueba_edu(void)
{
	int bus, df;
	u32 id, bar;
	volatile u32 *reg;
	volatile u64 *reg64;
	u8 *a, *b;
	u32 fa, fb, i;
	int bien = 1;

	for (bus = 0; bus < 256; bus++)
		for (df = 0; df < 256; df++)
			if (hl_pci_lee(bus, df, 0) == 0x11E81234)
				goto hallado;
	hl_log(0, "EDU: no está el aparato «edu» de QEMU\n");
	return 1;
hallado:
	if (hw_610(HW_TOMA, bus, df, 0, 0) >= 0) {
		hl_log(0, "EDU: el núcleo deja tomar el «edu» sin pedirlo a propósito\n");
		bien = 0;
	}
	if (hw_610(HW_TOMA, bus, df, 1, 0) < 0) {
		hl_log(0, "EDU: el núcleo no deja tomar el «edu»\n");
		return 1;
	}
	aparato = (bus << 16) | (df << 8);
	bar = hl_pci_lee(bus, df, 0x10) & ~0xFu;
	if (hw_610(HW_MAPEA, 0x1000, 4096, 0, 0) >= 0) {
		hl_log(0, "EDU: el núcleo deja ver registros que no son de una BAR del aparato tomado\n");
		bien = 0;
	}
	reg = hl_mapea(bar, 4096);
	if ((u8 *)reg == basura)
		return 1;
	reg64 = (volatile u64 *)reg;
	id = reg[0];
	reg[1] = 0x12345678;
	hl_log(2, "EDU: %02x:%02x.%d, BAR0 %08X: identidad %08X, vida %08X\n", bus, df >> 3, df & 7, bar, id, reg[1]);
	if (id != 0x010000ED || reg[1] != ~0x12345678u)
		bien = 0;
	a = dma_alloc_coherent(NULL, 4096, &fa, 0);
	b = dma_alloc_coherent(NULL, 4096, &fb, 0);
	if (!a || !b)
		return 1;
	for (i = 0; i < 4096; i++)
		a[i] = (u8)(i * 7 + 3);
	memset(b, 0, 4096);
	/* de la memoria (fa) al búfer del aparato (0x40000) */
	reg64[0x80 / 8] = fa;
	reg64[0x88 / 8] = 0x40000;
	reg64[0x90 / 8] = 4096;
	reg[0x98 / 4] = 1;
	for (i = 0; i < 1000 && (reg[0x98 / 4] & 1); i++)
		s_duerme_ms(1);
	/* y de vuelta a otro sitio (fb) */
	reg64[0x80 / 8] = 0x40000;
	reg64[0x88 / 8] = fb;
	reg64[0x90 / 8] = 4096;
	reg[0x98 / 4] = 1 | 2;
	for (i = 0; i < 1000 && (reg[0x98 / 4] & 1); i++)
		s_duerme_ms(1);
	if (memcmp(a, b, 4096) != 0) {
		hl_log(0, "EDU: el DMA de ida y vuelta no deja lo mismo (físicas %08X y %08X)\n", fa, fb);
		bien = 0;
	} else {
		hl_log(2, "EDU: DMA de ida y vuelta, 4096 octetos iguales (físicas %08X y %08X, del bloque del núcleo)\n", fa, fb);
	}
	hl_log(2, "EDU: %s\n", bien ? "todo bien" : "MAL");
	vuelca_registro();
	return bien ? 0 : 1;
}

/* ================================================================ la entrada */
static int mira_carpeta(const char *c)
{
	char r[96];
	long f;
	snprintf(r, sizeof r, "%s/.prueba", c);
	f = s_open(r, O_WRONLY | O_CREAT | O_TRUNC, 0600);
	if (f < 0)
		return 0;
	s_close(f);
	s_unlink(r);
	return 1;
}

int inicio(long *sp)
{
	int argc = (int)sp[0], k;
	char **argv = (char **)(sp + 1);
	long r, plazo;
	u32 ultimo_volcado;
	int quietas = 0;
	u64 f;

	ns0 = s_ns();
	for (k = 1; k < argc; k++) {
		if (!strcmp(argv[k], "--simula"))
			simulada = por_serie = 1;
		else if (!strcmp(argv[k], "--gemela"))
			sim_gemela = 1;
		else if (!strcmp(argv[k], "--edu"))
			solo_edu = por_serie = 1;
		else if (!strcmp(argv[k], "--serie") || !strcmp(argv[k], "--chip") || !strcmp(argv[k], "--chip4313"))
			por_serie = 1;
		else if (!strcmp(argv[k], "--ayuda")) {
			static const char a[] = "WIFID: el servicio Wi-Fi de Hispa-64 (lo arranca el núcleo si hay una tarjeta).\n"
				"  WIFID [--serie] [--simula [--gemela]] [--edu]\n"
				"Lo que hace se ve con la orden WIFI y en la ventana del Wi-Fi del escritorio.\n";
			s_write(1, a, sizeof a - 1);
			return 0;
		}
	}
	if (hw_610(HW_APUNTA, 0, 0, 0, 0) < 0) {
		static const char a[] = "WIFID: el núcleo no deja apuntarse como el servicio Wi-Fi (¿ya hay otro? ¿no es el administrador?)\n";
		s_write(2, a, sizeof a - 1);
		return 1;
	}
	/* la carpeta de lo suyo: la casa (si se puede escribir) o /tmp */
	s_mkdir("/casa/.hispa", 0700);
	s_mkdir("/casa/.hispa/wifi", 0700);
	if (mira_carpeta("/casa/.hispa/wifi") || hay_cuentas())
		/* (con cuentas, nunca /tmp: las claves de las redes y WIFI.LOG
		 * quedarían donde todos leen, o un enlace de otro las llevaría a otra parte) */
		snprintf(carpeta, sizeof carpeta, "/casa/.hispa/wifi");
	else {
		s_mkdir("/tmp/wifi", 0700);
		snprintf(carpeta, sizeof carpeta, "/tmp/wifi");
	}
	log_bien = escribe_archivo("WIFI.LOG", "", 0, 0) >= 0;
	diag_t0 = hl_pentium_tics();
	/* el montón del controlador: 4 MB de memoria física seguida */
	r = hw_610(HW_DMA, (long)&f, 0, 0, 0);
	if (r < 0) {
		hl_log(0, "no hay 4 MB de memoria física seguida para la tarjeta (%ld)\n", r);
		vuelca_registro();
		return 2;
	}
	dma_v = (u8 *)r;
	dma_f = (u32)f;
	dma_tam = HW_DMA_TAM;
	hl_monton(dma_v, dma_tam);
	hl_log(2, "Hispa-64: el servicio Wi-Fi (WIFID %s), pid %ld; lo suyo en %s\n", VERSION, s_getpid(), carpeta);
	hl_log(2, "Memoria para la tarjeta: %u KB en la física %08X (se ve en %p)\n", dma_tam >> 10, dma_f, dma_v);
	if (solo_edu) {
		hl_tiempo_inicia();
		return prueba_edu();
	}
	lee_recordadas();
	vuelca_registro();
	r = arranca();
	if (r == -2) {
		avisa("La radio del Wi-Fi está apagada: pulse la tecla del Wi-Fi del equipo (la de la antena).");
		diagnostico(DIAG_ARRANQUE, "la tarjeta está, pero su radio está APAGADA por la patilla W_DISABLE#; se espera a que se encienda");
		listo = 0;
	} else if (r < 0) {
		hl_log(0, "El Wi-Fi no se ha podido poner en marcha. Mande el registro («WIFI registro») para arreglarlo.\n");
		if (aparato != 0xFFFFFFFF)
			diagnostico(DIAG_ARRANQUE, "la tarjeta está, pero no se ha podido poner en marcha");
		listo = 0;
		/* se queda para contestar a la orden y a la ventana («sin tarjeta») */
	} else {
		avisa("Buscando redes...");
		w80211_barrer();
	}
	if (listo)
		ponerse_en_red();
	cada_linea = 0;
	vuelca_registro();
	ultimo_volcado = hl_pentium_tics();
	for (;;) {
		int hubo = 0;
		long h;

		mira_patilla();
		if (sim_ausente && (int)(hl_pentium_tics() - sim_vuelve) >= 0) {
			sim_ausente = 0;
			hl_log(2, "SIM: el punto de acceso vuelve\n");
		}
		if (listo) {
			la_radio->sondear();
			w80211_tic();
			mira_busqueda();
		}
		sigue_conexion();
		conecta_sola();
		hubo |= con_la_pila();
		if (calculando || hubo || cola_cab != cola_fin)
			quietas = 0;
		else
			quietas++;
		/* esperar: sin nada que hacer, 10 ms (la radio se mira por sondeo);
		 * con tramas hace poco, ni eso */
		plazo = quietas > 2 ? (enlace_dicho == 1 ? 3000000 : 10000000) : 0;
		h = hw_610(HW_ESPERA, plazo, 0, 0, 0);
		if (h > 0 && (h & 2)) {
			struct w_pedido *p = (struct w_pedido *)pedido;
			long n = hw_610(HW_PED_LEE, (long)pedido, sizeof pedido, 0, 0);
			if (n >= (long)sizeof(struct w_pedido)) {
				if (p->largo > (u32)(n - sizeof(struct w_pedido)))
					p->largo = n - sizeof(struct w_pedido);
				atiende(p, pedido + sizeof(struct w_pedido));
			} else if (n >= 0) {
				contesta(-22, NULL, 0);
			}
			quietas = 0;
		}
		if (hl_pentium_tics() - ultimo_volcado >= HZ_) {
			ultimo_volcado = hl_pentium_tics();
			vuelca_registro();
		}
	}
	return 0;
}

__asm__(".text\n.global _start\n_start:\n\txor %rbp, %rbp\n\tmov %rsp, %rdi\n\tand $-16, %rsp\n\tcall inicio\n\tmov %eax, %edi\n\tmov $60, %eax\n\tsyscall\n\thlt\n");
