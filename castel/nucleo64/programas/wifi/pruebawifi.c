/* pruebawifi.c - PRUEBAWIFI, la prueba de estabilidad del Wi-Fi de Hispa-64
 * (docs/64/HISPA-64.md, sección 76): para saber, antes de instalar, si el
 * Wi-Fi de un equipo aguanta lo que hará el sistema (las actualizaciones).
 *
 *   PRUEBAWIFI [--minutos N] [--ifz NOMBRE] [--espera MIN] [--salida CARPETA]
 *              [--base URL] [--grande URL] [--sin-grande]
 *
 * Espera a que la interfaz (wlan0) esté conectada y con IP (el usuario elige
 * su red en Ajustes › Wi-Fi); entonces, durante N minutos (12):
 *  - mira cada segundo el estado del Wi-Fi (WIFID: conectado o no, la
 *    señal, las reconexiones) y la IP de la interfaz: el tiempo conectado,
 *    los cortes y cuánto duran;
 *  - un ping (ICMP) cada segundo a la puerta de enlace y a 1.1.1.1: los
 *    perdidos, la racha más larga sin respuesta y los tiempos;
 *  - renueva la concesión de DHCP cada 3 minutos (la ioctl 0x89F0 del
 *    núcleo: lo que se hace solo a la mitad de la concesión) y mira que
 *    llegue la respuesta;
 *  - baja por HTTPS el catálogo de actualiza.hispados.es/64/ cada minuto,
 *    el sistema del catálogo dos veces (unos 35 MB, comprobando su SHA-256
 *    con el del catálogo) y un archivo de 100 MB de un servidor de pruebas
 *    de velocidad (Hetzner): la velocidad;
 *  - ACTUALIZAR mirar (solo mirar: el catálogo de verdad con su firma), al
 *    empezar y al acabar;
 *  - lo que apunta el servicio en WIFI.LOG mientras: los errores del
 *    firmware y del controlador (las líneas «ERROR: iwl:», «FALLO DEL
 *    FIRMWARE», los avisos «(!)»).
 * Y deja en la casa (la partición CASA de la memoria, la que se ve desde
 * Windows) PRUEBA-WIFI.TXT, con un RESUMEN «ESTABLE» o «INESTABLE» y el
 * porqué, y WIFI.LOG (una copia del registro del servicio). Sin datos
 * personales: del nombre de la red, las dos primeras letras; de las MAC, los
 * dos últimos octetos; nunca la contraseña.
 * Ctrl+C (o cerrar la ventana): acaba antes, con el informe de lo hecho.
 * Código: 0 ESTABLE; 1 INESTABLE; 2 mal escrito; 3 no se ha podido hacer.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <termios.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <arpa/inet.h>
#include <curl/curl.h>
#include "bearssl.h"
#include "wifi64.h"

#define VERSION "1"
#define BASE_FAMILIA "https://actualiza.hispados.es/64/"
#define GRANDE_DE "https://fsn1-speed.hetzner.com/100MB.bin"
#define GRANDE_OTRO "https://nbg1-speed.hetzner.com/100MB.bin"
#define MAX_CORTES 64
#define MAX_DESC 64
#define MAX_NOTAS 40
#define VENTANA 4096		/* los pings que se recuerdan (más que de sobra para 2 s) */

extern char **environ;
extern const unsigned char curl_ca_embed[];

/* ------------------------------------------------------------ las opciones */
static int minutos = 12, espera_min = 60, sin_grande, simcorte;
static char ifz[IFNAMSIZ] = "wlan0", salida[200] = "", base[300] = BASE_FAMILIA, grande[300] = GRANDE_DE;

/* ------------------------------------------------------------- el tiempo */
static double t0_mono;
static double ahora(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}
static double prueba_t(void) { return ahora() - t0_mono; }

static volatile sig_atomic_t parar;
static void al_parar(int s) { (void)s; parar = 1; }
static void duerme(double s)
{
	struct timespec t = { (time_t)s, (long)((s - (time_t)s) * 1e9) };

	while (nanosleep(&t, &t) && errno == EINTR && !parar)
		;
}

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;	/* lo de abajo, entre los hilos */

/* la coma decimal: en los números con un solo punto entre cifras («3.5» ->
 * «3,5»); las IP, las versiones (0.16.4) y los nombres, como están */
static void comas(char *t)
{
	char *p = t;

	while (*p) {
		char *a = p, *pu = NULL;
		int puntos = 0;
		if (!((*p >= '0' && *p <= '9') || *p == '.')) {
			p++;
			continue;
		}
		while ((*p >= '0' && *p <= '9') || *p == '.') {
			if (*p == '.') {
				puntos++;
				pu = p;
			}
			p++;
		}
		if (puntos == 1 && pu > a && pu + 1 < p && (a == t || !((a[-1] >= 'A' && a[-1] <= 'Z') || (a[-1] >= 'a' && a[-1] <= 'z') || a[-1] == '-')) &&
		    strncmp(a, "802.11", 6))
			*pu = ',';
	}
}

/* -------------------------------------------------------------- en pantalla */
static void di(const char *f, ...)
{
	va_list a;
	char t[600];
	int s = (int)prueba_t();

	va_start(a, f);
	vsnprintf(t, sizeof t, f, a);
	va_end(a);
	comas(t);
	if (t0_mono > 0)
		printf("[%2d:%02d] %s\n", s / 60, s % 60, t);
	else
		printf("%s\n", t);
	fflush(stdout);
}

/* ------------------------------------------------- la privacidad: tapar */
/* el nombre de la red: las dos primeras letras (UTF-8) y cuántas tiene */
static void tapa_nombre(const unsigned char *s, unsigned n, char *d, int cabe)
{
	unsigned i = 0, letras = 0, dos = 0;

	for (i = 0; i < n; i++)
		if ((s[i] & 0xC0) != 0x80) {
			letras++;
			if (letras == 3)
				dos = i;
		}
	if (letras <= 2)
		dos = n;
	snprintf(d, cabe, "«%.*s…» (%u letras)", (int)dos, (const char *)s, letras);
}

static int es_hex(int c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

/* una línea del registro, tapada: lo de entre «» (las dos primeras letras)
 * y las MAC enteras (aa:bb:cc:dd:ee:ff -> **:**:**:**:ee:ff) */
static void tapa_linea(const char *s, char *d, int cabe)
{
	int n = 0;

	while (*s && n < cabe - 24) {
		if (!strncmp(s, "«", 2)) {
			const char *f = strstr(s + 2, "»");
			if (f) {
				const char *p = s + 2;
				int k, l = 0;
				char t[80];

				/* las dos primeras letras: hasta el principio de la tercera */
				for (k = 0; p + k < f; k++)
					if ((p[k] & 0xC0) != 0x80 && ++l == 3)
						break;
				if (k > 40)
					k = 40;
				snprintf(t, sizeof t, "«%.*s…»", k, p);
				if (n + (int)strlen(t) < cabe - 1) {
					strcpy(d + n, t);
					n += strlen(t);
				}
				s = f + 2;
				continue;
			}
		}
		if (es_hex(s[0]) && es_hex(s[1]) && s[2] == ':' && es_hex(s[3]) && es_hex(s[4]) && s[5] == ':' && es_hex(s[6]) &&
		    es_hex(s[7]) && s[8] == ':' && es_hex(s[9]) && es_hex(s[10]) && s[11] == ':' && es_hex(s[12]) && es_hex(s[13]) &&
		    s[14] == ':' && es_hex(s[15]) && es_hex(s[16]) && !es_hex(s[17])) {
			n += snprintf(d + n, cabe - n, "**:**:**:**:%c%c:%c%c", s[12], s[13], s[15], s[16]);
			s += 17;
			continue;
		}
		d[n++] = *s++;
	}
	d[n] = 0;
}

/* ------------------------------------------------- el servicio Wi-Fi (610) */
static pthread_mutex_t m610 = PTHREAD_MUTEX_INITIALIZER;
static long pide(unsigned op, const unsigned *cab, int ncab, void *resp, unsigned cabe, unsigned *rn)
{
	long r;

	pthread_mutex_lock(&m610);
	r = hw_pide(op, cab, ncab, NULL, 0, resp, cabe, rn);
	pthread_mutex_unlock(&m610);
	return r;
}
static int wifi_estado(struct w_estado_ui *e)
{
	unsigned n = 0;
	long r;

	memset(e, 0, sizeof *e);
	r = pide(WO_ESTADO, NULL, 0, e, sizeof *e, &n);
	return r >= 0 && n >= sizeof *e - sizeof e->aviso ? 0 : -1;
}
/* las cuentas del núcleo: [0] el servicio, [1] wlan0, [2] el enlace, [3] la
 * señal, [4] mandadas, [5] recibidas, [6] tiradas, [7] veces que se ha
 * apuntado un servicio */
static int wifi_nucleo(unsigned long long t[8])
{
	memset(t, 0, 8 * sizeof t[0]);
	return hw_610(HW_NUCLEO, (long)t, 0, 0, 0) < 0 ? -1 : 0;
}

/* --------------------------------------------------------- la interfaz */
struct ifinfo {
	uint32_t ip, puerta;
	int arriba, enlace;
	unsigned dhcp_estado, concesion, desde, veces, servidor;
};
static int sock_io = -1;
static int lee_ifz(const char *nombre, struct ifinfo *x)
{
	struct ifreq q;
	unsigned char k[40];

	memset(x, 0, sizeof *x);
	if (sock_io < 0)
		sock_io = socket(AF_INET, SOCK_DGRAM, 0);
	memset(&q, 0, sizeof q);
	snprintf(q.ifr_name, sizeof q.ifr_name, "%s", nombre);
	if (ioctl(sock_io, SIOCGIFFLAGS, &q))
		return -1;
	x->arriba = !!(q.ifr_flags & IFF_UP);
	x->enlace = !!(q.ifr_flags & IFF_RUNNING);
	memset(&q, 0, sizeof q);
	snprintf(q.ifr_name, sizeof q.ifr_name, "%s", nombre);
	if (!ioctl(sock_io, SIOCGIFADDR, &q))
		x->ip = ntohl(((struct sockaddr_in *)&q.ifr_addr)->sin_addr.s_addr);
	/* [h64-prueba-wifi] 0x89F1: cómo va su DHCP (red64.cas) */
	memset(k, 0, sizeof k);
	snprintf((char *)k, 16, "%s", nombre);
	if (!ioctl(sock_io, 0x89F1, k)) {
		memcpy(&x->dhcp_estado, k + 16, 4);
		memcpy(&x->concesion, k + 20, 4);
		memcpy(&x->desde, k + 24, 4);
		memcpy(&x->veces, k + 28, 4);
		memcpy(&x->puerta, k + 32, 4);
		memcpy(&x->servidor, k + 36, 4);
	}
	return 0;
}
static int renueva_dhcp(const char *nombre)
{
	unsigned char k[40];

	memset(k, 0, sizeof k);
	snprintf((char *)k, 16, "%s", nombre);
	return ioctl(sock_io, 0x89F0, k) ? -errno : 0;
}
static const char *ip_texto(uint32_t ip, char *t)
{
	sprintf(t, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
	return t;
}
/* ¿otra interfaz (el cable) con enlace e IP? su nombre, o NULL */
static const char *otra_con_red(void)
{
	static char nombres[8][IFNAMSIZ];
	struct ifconf c;
	struct ifreq r[8];
	int i, n;

	memset(r, 0, sizeof r);
	c.ifc_len = sizeof r;
	c.ifc_req = r;
	if (ioctl(sock_io, SIOCGIFCONF, &c))
		return NULL;
	n = c.ifc_len / (int)sizeof(struct ifreq);
	for (i = 0; i < n && i < 8; i++) {
		struct ifinfo x;

		snprintf(nombres[i], IFNAMSIZ, "%s", r[i].ifr_name);
		if (!strcmp(nombres[i], "lo") || !strcmp(nombres[i], ifz))
			continue;
		if (!lee_ifz(nombres[i], &x) && x.ip && x.enlace && x.puerta)
			return nombres[i];
	}
	return NULL;
}

/* --------------------------------------------------------- los resultados */
struct corte { double desde, dura; int vuelto; };
static struct {
	/* la conexión */
	double conectado_s, mirado_s;
	int conectado, cortes, n_cortes;
	struct corte corte[MAX_CORTES];
	unsigned reconex0, reconex1, tx0, tx1, rx0, rx1;
	unsigned long long tiradas0, tiradas1, servicio0, servicio1;
	int senal_min, senal_max, senal_n, senal_ult;
	long senal_suma;
	unsigned canal;
	char red[120], tarjeta[64], mac[40], seguridad[40];
	uint32_t ip, puerta;
	/* DHCP */
	int dhcp_pedidas, dhcp_bien, dhcp_sin_ip;
	double dhcp_lenta;
	unsigned concesion;
	char dhcp_fallos[400];
	/* el registro del servicio, durante la prueba */
	int fw_fallos, iwl_errores, iwl_avisos, otros_errores, echado, avisos_ctl, n_notas;
	char notas[MAX_NOTAS][200];
	int registro_perdido;
} R;

static const char *seguridades[] = { "abierta", "WEP", "WPA", "WPA2", "otra", "WPA2 (TKIP para el grupo)" };

/* ---------------------------------------------------------------- el ping */
struct blanco {
	const char *nombre;
	uint32_t ip;
	int fd, crudo;
	uint16_t id;
	unsigned sig, pend;		/* el siguiente número y el más viejo sin resolver */
	double t_env[VENTANA];
	unsigned char visto[VENTANA], mandado[VENTANA];
	unsigned env, rec, perd, racha, racha_max;
	double rtt_min, rtt_max, rtt_suma;
};
static struct blanco B[2];

static uint16_t suma_icmp(const void *d, size_t n)
{
	const uint8_t *p = d;
	uint32_t s = 0;

	while (n > 1) {
		s += (p[0] << 8) | p[1];
		p += 2;
		n -= 2;
	}
	if (n)
		s += p[0] << 8;
	while (s >> 16)
		s = (s & 0xffff) + (s >> 16);
	return htons(~s & 0xffff);
}

static void abre_ping(struct blanco *b)
{
	b->fd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, IPPROTO_ICMP);
	b->crudo = 0;
	if (b->fd < 0) {
		b->fd = socket(AF_INET, SOCK_RAW | SOCK_NONBLOCK, IPPROTO_ICMP);
		b->crudo = 1;
	}
	b->id = (uint16_t)(getpid() + (b - B) * 77);
	b->rtt_min = 1e9;
}

static void manda_ping(struct blanco *b, double t)
{
	unsigned char pq[64];
	struct icmphdr *h = (struct icmphdr *)pq;
	struct sockaddr_in sa;
	unsigned k = b->sig % VENTANA;

	memset(pq, 0, sizeof pq);
	h->type = ICMP_ECHO;
	h->un.echo.id = htons(b->id);
	h->un.echo.sequence = htons((uint16_t)b->sig);
	memcpy(pq + 8, "Hispa-64 PRUEBAWIFI", 19);
	h->checksum = suma_icmp(pq, sizeof pq);
	memset(&sa, 0, sizeof sa);
	sa.sin_family = AF_INET;
	sa.sin_addr.s_addr = htonl(b->ip);
	b->t_env[k] = t;
	b->visto[k] = 0;
	b->mandado[k] = 1;
	b->env++;
	b->sig++;
	if (b->fd >= 0 && b->ip)
		sendto(b->fd, pq, sizeof pq, 0, (struct sockaddr *)&sa, sizeof sa);
}

static void recoge_ping(struct blanco *b, double t)
{
	unsigned char r[1600];
	struct sockaddr_in de;
	socklen_t l;
	ssize_t n;

	for (;;) {
		struct icmphdr *h;
		unsigned s16, s, k;

		l = sizeof de;
		n = recvfrom(b->fd, r, sizeof r, 0, (struct sockaddr *)&de, &l);
		if (n <= 0)
			return;
		h = (struct icmphdr *)r;
		if (b->crudo) {
			unsigned ihl = (r[0] & 15) * 4;
			if ((size_t)n < ihl + 8 || ntohl(de.sin_addr.s_addr) != b->ip)
				continue;
			h = (struct icmphdr *)(r + ihl);
			if (ntohs(h->un.echo.id) != b->id)
				continue;
		} else if (n < 8)
			continue;
		if (h->type != ICMP_ECHOREPLY)
			continue;
		s16 = ntohs(h->un.echo.sequence);
		/* el número de 32 bits de ese de 16, entre los que esperan */
		s = (b->sig & ~0xFFFFu) | s16;
		if (s >= b->sig)
			s -= 0x10000;
		if (s < b->pend || s >= b->sig)
			continue;
		k = s % VENTANA;
		if (!b->mandado[k] || b->visto[k] || t - b->t_env[k] > 2.0)
			continue;
		b->visto[k] = 1;
		{
			double ms = (t - b->t_env[k]) * 1000;
			pthread_mutex_lock(&m);
			b->rec++;
			b->rtt_suma += ms;
			if (ms < b->rtt_min)
				b->rtt_min = ms;
			if (ms > b->rtt_max)
				b->rtt_max = ms;
			pthread_mutex_unlock(&m);
		}
	}
}

/* los que llevan 2 s sin respuesta, perdidos (todo = 1: todos los que quedan) */
static void resuelve_ping(struct blanco *b, double t, int todo)
{
	pthread_mutex_lock(&m);
	while (b->pend < b->sig) {
		unsigned k = b->pend % VENTANA;
		if (b->visto[k])
			b->racha = 0;
		else if (todo || t - b->t_env[k] > 2.0) {
			b->perd++;
			b->racha++;
			if (b->racha > b->racha_max)
				b->racha_max = b->racha;
		} else
			break;
		b->mandado[k] = 0;
		b->pend++;
	}
	pthread_mutex_unlock(&m);
}

static volatile int fin_hilos;
static void *hilo_ping(void *a)
{
	double prox = ahora();

	(void)a;
	while (!fin_hilos) {
		double t = ahora();
		struct pollfd p[2];
		int i, n = 0, ms;

		if (t >= prox) {
			struct ifinfo x;
			if (!lee_ifz(ifz, &x) && x.puerta)
				B[0].ip = x.puerta;	/* (la puerta puede cambiar al volver a conectar) */
			for (i = 0; i < 2; i++)
				manda_ping(&B[i], t);
			prox += 1.0;
			if (prox < t)
				prox = t + 1.0;
		}
		for (i = 0; i < 2; i++)
			if (B[i].fd >= 0) {
				p[n].fd = B[i].fd;
				p[n].events = POLLIN;
				n++;
			}
		ms = (int)((prox - ahora()) * 1000);
		if (ms < 1)
			ms = 1;
		if (ms > 1000)
			ms = 1000;
		if (n)
			poll(p, n, ms);
		else
			duerme(ms / 1000.0);
		t = ahora();
		for (i = 0; i < 2; i++) {
			if (B[i].fd >= 0)
				recoge_ping(&B[i], t);
			resuelve_ping(&B[i], t, 0);
		}
	}
	return NULL;
}

/* -------------------------------------------- el registro del servicio */
static char *reg_todo;			/* lo juntado de WO_REGISTRO (sin el resumen) */
static size_t reg_n, reg_cabe;
static char reg_ultima[420];		/* la última línea entera vista */
static size_t reg_prueba;		/* desde dónde es de la prueba */
static int hay_servicio;

static void reg_junta(const char *d, size_t n)
{
	if (reg_n + n + 1 > reg_cabe) {
		size_t c = (reg_n + n + 1) * 2;
		char *x = realloc(reg_todo, c);
		if (!x)
			return;
		reg_todo = x;
		reg_cabe = c;
	}
	memcpy(reg_todo + reg_n, d, n);
	reg_n += n;
	reg_todo[reg_n] = 0;
}

/* lo nuevo de WO_REGISTRO (lo último de WIFI.LOG, hasta 8 KB, con una línea
 * de resumen delante): lo que va detrás de la última línea que se vio */
static void reg_mira(void)
{
	static char t[8200];
	unsigned n = 0;
	char *p, *q, *nuevo = NULL;
	long r = pide(WO_REGISTRO, NULL, 0, t, sizeof t - 1, &n);

	if (r < 0)
		return;
	t[n] = 0;
	p = strchr(t, '\n');	/* fuera el resumen */
	if (!p)
		return;
	p++;
	if (reg_ultima[0]) {
		/* la última vez que sale la última línea vista */
		char *x = p, *ult = NULL;
		size_t l = strlen(reg_ultima);
		while ((x = strstr(x, reg_ultima))) {
			if ((x == p || x[-1] == '\n') && x[l] == '\n')
				ult = x;
			x++;
		}
		if (ult)
			nuevo = ult + l + 1;
		else {
			/* (más de 8 KB en un momento, o el archivo empezado otra vez) */
			R.registro_perdido++;
			reg_junta("(... aquí falta un trozo del registro ...)\n", 43);
			nuevo = p;
		}
	} else {
		/* la primera vez: desde la primera línea entera (el principio
		 * puede ser media línea, si el archivo es grande) */
		nuevo = p;
		if (n >= sizeof t - 2) {
			q = strchr(p, '\n');
			if (q)
				nuevo = q + 1;
		}
	}
	/* solo las líneas enteras */
	q = strrchr(nuevo, '\n');
	if (!q)
		return;
	reg_junta(nuevo, (size_t)(q + 1 - nuevo));
	{
		char *a = q;
		*q = 0;
		a = strrchr(nuevo, '\n');
		snprintf(reg_ultima, sizeof reg_ultima, "%s", a ? a + 1 : nuevo);
	}
}

/* lo de la prueba, contado: los errores del firmware y del controlador */
static void reg_cuenta(void)
{
	char *p = reg_todo ? reg_todo + reg_prueba : NULL, *q;

	while (p && *p) {
		int nota = 0;
		q = strchr(p, '\n');
		if (q)
			*q = 0;
		if (strstr(p, "FALLO DEL FIRMWARE")) {
			R.fw_fallos++;
			nota = 1;
		} else if (strstr(p, "ERROR: iwl:")) {
			R.iwl_errores++;
			nota = 1;
		} else if (strstr(p, "iwl: (!)")) {
			R.iwl_avisos++;
			nota = 1;
		} else if (strstr(p, "ERROR: ")) {
			R.otros_errores++;
			nota = 1;
		} else if (strstr(p, "nos echa")) {
			R.echado++;
			nota = 1;
		} else if (strstr(p, "AVISO del controlador")) {
			R.avisos_ctl++;
			nota = 1;
		}
		if (nota && R.n_notas < MAX_NOTAS)
			tapa_linea(p, R.notas[R.n_notas++], sizeof R.notas[0]);
		if (!q)
			break;
		*q = '\n';
		p = q + 1;
	}
}

/* ------------------------------------------------- el hilo que mira el estado */
static int en_prueba;		/* 0 esperando; 1 en la prueba */
static double corte_desde;
static void *hilo_estado(void *a)
{
	double ult_reg = 0, prox = ahora();

	(void)a;
	while (!fin_hilos) {
		struct w_estado_ui e;
		struct ifinfo x;
		unsigned long long nk[8];
		int con, hay_e;
		double t;

		hay_e = hay_servicio && !wifi_estado(&e);
		lee_ifz(ifz, &x);
		if (!strcmp(ifz, "wlan0"))
			con = hay_e && e.estado == WE_CONECTADO && x.ip != 0;
		else
			con = x.enlace && x.ip != 0;
		t = prueba_t();
		pthread_mutex_lock(&m);
		if (en_prueba) {
			R.mirado_s += 1;
			if (con)
				R.conectado_s += 1;
			if (R.conectado && !con) {
				R.cortes++;
				corte_desde = t;
				if (R.n_cortes < MAX_CORTES) {
					R.corte[R.n_cortes].desde = t;
					R.corte[R.n_cortes].dura = -1;
					R.n_cortes++;
				}
			} else if (!R.conectado && con && R.cortes && R.n_cortes && R.corte[R.n_cortes - 1].dura < 0) {
				R.corte[R.n_cortes - 1].dura = t - corte_desde;
				R.corte[R.n_cortes - 1].vuelto = 1;
			}
			if (hay_e && e.estado == WE_CONECTADO) {
				if (R.senal_n == 0 || e.senal < R.senal_min)
					R.senal_min = e.senal;
				if (R.senal_n == 0 || e.senal > R.senal_max)
					R.senal_max = e.senal;
				R.senal_suma += e.senal;
				R.senal_ult = e.senal;
				R.senal_n++;
				R.canal = e.canal;
			}
			if (hay_e) {
				R.reconex1 = e.reconexiones;
				R.tx1 = e.tx;
				R.rx1 = e.rx;
			}
			if (!wifi_nucleo(nk)) {
				R.tiradas1 = nk[6];
				R.servicio1 = nk[7];
			}
			if (x.ip)
				R.ip = x.ip;
			if (x.puerta)
				R.puerta = x.puerta;
		}
		R.conectado = con;
		pthread_mutex_unlock(&m);
		if (hay_servicio && ahora() - ult_reg >= 5) {
			reg_mira();
			ult_reg = ahora();
		}
		prox += 1.0;
		t = ahora();
		if (prox > t)
			duerme(prox - t);
		else
			prox = t;
	}
	return NULL;
}

/* --------------------------------------------------------- las descargas */
struct descarga {
	char que[80], url[300];
	int bien, http, sha_bien;	/* sha_bien: 1 igual, 0 sin comprobar, -1 distinto */
	int del_servidor;		/* el servidor ha contestado con un error (no es del Wi-Fi): se prueba otro */
	double seg, octetos;
	char error[200];
};
static struct descarga D[MAX_DESC];
static int nD, cat_bien, cat_mal;
static char cat_error[200];
static double cat_seg;
static char sis_arch[80], sis_sha[65];
static unsigned long long sis_tam;
static char bajando[160];

struct baja_ctx {
	br_sha256_context sha;
	double octetos;
	char *texto;
	size_t texto_n, texto_cabe;
};
static size_t al_escribir(char *d, size_t a, size_t n, void *u)
{
	struct baja_ctx *c = u;
	size_t t = a * n;

	br_sha256_update(&c->sha, d, t);
	c->octetos += t;
	if (c->texto && c->texto_n + t < c->texto_cabe) {
		memcpy(c->texto + c->texto_n, d, t);
		c->texto_n += t;
		c->texto[c->texto_n] = 0;
	}
	return t;
}
static int al_progreso(void *u, curl_off_t tot, curl_off_t ya, curl_off_t ut, curl_off_t un)
{
	(void)u;
	(void)ut;
	(void)un;
	pthread_mutex_lock(&m);
	if (bajando[0]) {
		char *p = strstr(bajando, " (");
		if (p)
			*p = 0;
		if (tot > 0)
			snprintf(bajando + strlen(bajando), sizeof bajando - strlen(bajando), " (%d %%)", (int)(ya * 100 / tot));
	}
	pthread_mutex_unlock(&m);
	return parar ? 1 : 0;
}

/* lo que dice curl, en español */
static const char *error_curl(CURLcode r)
{
	static char t[160];

	switch (r) {
	case CURLE_COULDNT_RESOLVE_HOST: return "no se encuentra el servidor (DNS)";
	case CURLE_COULDNT_CONNECT: return "no se puede conectar con el servidor";
	case CURLE_OPERATION_TIMEDOUT: return "se ha acabado el tiempo (30 s sin datos, o demasiado lenta)";
	case CURLE_SSL_CONNECT_ERROR: return "falla la conexión segura (TLS)";
	case CURLE_PEER_FAILED_VERIFICATION: return "el certificado del servidor no es bueno";
	case CURLE_RECV_ERROR: return "se ha cortado al recibir";
	case CURLE_SEND_ERROR: return "se ha cortado al mandar";
	case CURLE_PARTIAL_FILE: return "ha llegado a medias";
	case CURLE_GOT_NOTHING: return "el servidor no ha contestado nada";
	case CURLE_ABORTED_BY_CALLBACK: return "parada (Ctrl+C)";
	case CURLE_WRITE_ERROR: return "no se ha podido guardar";
	default:
		snprintf(t, sizeof t, "error %d de curl (%s)", (int)r, curl_easy_strerror(r));
		return t;
	}
}

/* baja url; con sha (64 cifras), lo compara; con texto, guarda lo bajado */
static int baja(const char *que, const char *url, long max_s, const char *sha, char *texto, size_t cabe, struct descarga *d)
{
	CURL *c = curl_easy_init();
	struct baja_ctx x;
	struct curl_blob ca;
	unsigned char h[32];
	char hx[65];
	CURLcode r;
	long http = 0;
	double t;
	int i;

	memset(&x, 0, sizeof x);
	memset(d, 0, sizeof *d);
	snprintf(d->que, sizeof d->que, "%s", que);
	snprintf(d->url, sizeof d->url, "%s", url);
	if (!c) {
		snprintf(d->error, sizeof d->error, "sin libcurl");
		return -1;
	}
	br_sha256_init(&x.sha);
	x.texto = texto;
	x.texto_cabe = cabe;
	if (texto && cabe)
		texto[0] = 0;
	ca.data = (void *)curl_ca_embed;
	ca.len = strlen((const char *)curl_ca_embed);
	ca.flags = CURL_BLOB_NOCOPY;
	curl_easy_setopt(c, CURLOPT_URL, url);
	curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &ca);
	curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(c, CURLOPT_USERAGENT, "Hispa-64 PRUEBAWIFI/" VERSION);
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, al_escribir);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, &x);
	curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, al_progreso);
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 30L);
	curl_easy_setopt(c, CURLOPT_TIMEOUT, max_s);
	curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L);	/* 30 s sin datos: cortada */
	curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
	curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
	pthread_mutex_lock(&m);
	snprintf(bajando, sizeof bajando, "%s", que);
	pthread_mutex_unlock(&m);
	t = ahora();
	r = curl_easy_perform(c);
	d->seg = ahora() - t;
	pthread_mutex_lock(&m);
	bajando[0] = 0;
	pthread_mutex_unlock(&m);
	curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &http);
	curl_easy_cleanup(c);
	d->http = (int)http;
	d->octetos = x.octetos;
	br_sha256_out(&x.sha, h);
	for (i = 0; i < 32; i++)
		sprintf(hx + 2 * i, "%02x", h[i]);
	if (r != CURLE_OK)
		snprintf(d->error, sizeof d->error, "%s", error_curl(r));
	else if (http != 200)
		snprintf(d->error, sizeof d->error, "el servidor contesta %ld", http);
	else
		d->bien = 1;
	if (d->bien && sha && sha[0]) {
		d->sha_bien = strcasecmp(hx, sha) ? -1 : 1;
		if (d->sha_bien < 0) {
			d->bien = 0;
			snprintf(d->error, sizeof d->error, "llegó distinto: el SHA-256 no es el del catálogo");
		}
	}
	return d->bien ? 0 : -1;
}

static void catalogo(void)
{
	static char t[8192];
	struct descarga d1, d2;
	char u[400];

	snprintf(u, sizeof u, "%sCATALOGO.TXT", base);
	baja("el catálogo", u, 60, NULL, t, sizeof t, &d1);
	snprintf(u, sizeof u, "%sCATALOGO.FIR", base);
	if (d1.bien)
		baja("su firma", u, 60, NULL, NULL, 0, &d2);
	if (d1.bien && d2.bien) {
		char *p = strstr(t, "\nsistema=");
		cat_bien++;
		cat_seg += d1.seg + d2.seg;
		if (p) {
			char v[32];
			sscanf(p + 9, "%31s %79s %llu %64s", v, sis_arch, &sis_tam, sis_sha);
		}
	} else {
		cat_mal++;
		snprintf(cat_error, sizeof cat_error, "%s", d1.bien ? d2.error : d1.error);
		di("  el catálogo: MAL (%s)", cat_error);
	}
}

static void grande_bajada(int cual)
{
	struct descarga *d;
	char u[400];

	if (nD >= MAX_DESC)
		return;
	if (cual == 0 && !sis_arch[0])
		catalogo();
	d = &D[nD];
	if (cual == 0) {
		if (!sis_arch[0]) {
			memset(d, 0, sizeof *d);
			snprintf(d->que, sizeof d->que, "el sistema del catálogo");
			snprintf(d->error, sizeof d->error, "sin catálogo, no se sabe qué bajar");
			nD++;
			return;
		}
		snprintf(u, sizeof u, "%s%s", base, sis_arch);
		di("bajando %s (%.1f MB) de actualiza.hispados.es...", sis_arch, sis_tam / 1e6);
		baja(sis_arch, u, 600, sis_sha, NULL, 0, d);
	} else {
		const char *n = strrchr(grande, '/');
		di("bajando %s de %s...", n ? n + 1 : grande, strstr(grande, "hetzner") ? "Hetzner (pruebas de velocidad)" : "otro servidor");
		baja(n ? n + 1 : grande, grande, 900, NULL, NULL, 0, d);
		if (!d->bien && !strcmp(grande, GRANDE_DE) && !parar) {
			/* el otro servidor de Hetzner (por si el primero no contesta) */
			struct descarga d2;
			di("  MAL (%s): el otro servidor", d->error);
			d->del_servidor = d->http >= 400;
			nD++;
			if (nD >= MAX_DESC)
				return;
			baja("100MB.bin (Núremberg)", GRANDE_OTRO, 900, NULL, NULL, 0, &d2);
			D[nD] = d2;
			d = &D[nD];
		}
	}
	nD++;
	if (d->bien)
		di("  bien: %.1f MB en %.1f s: %.2f MB/s (%.1f Mbit/s)%s", d->octetos / 1e6, d->seg, d->octetos / 1e6 / d->seg,
		   d->octetos * 8 / 1e6 / d->seg, d->sha_bien > 0 ? "; SHA-256 igual al del catálogo" : "");
	else
		di("  MAL: %s (%.1f MB en %.1f s)", d->error, d->octetos / 1e6, d->seg);
}

/* ------------------------------------------------- DHCP: renovar ya */
static void renovar(void)
{
	struct ifinfo a, b;
	double t;
	int r;

	lee_ifz(ifz, &a);
	R.dhcp_pedidas++;
	r = renueva_dhcp(ifz);
	if (r) {
		char x[120];
		R.dhcp_sin_ip++;
		snprintf(x, sizeof x, "%s%d:%02d sin IP de DHCP para renovar (%d)", R.dhcp_fallos[0] ? "; " : "",
			 (int)prueba_t() / 60, (int)prueba_t() % 60, r);
		strncat(R.dhcp_fallos, x, sizeof R.dhcp_fallos - strlen(R.dhcp_fallos) - 1);
		di("DHCP: no se puede renovar ahora (%s)", r == -EAGAIN ? "la interfaz no tiene una IP de DHCP" : strerror(-r));
		return;
	}
	t = ahora();
	while (ahora() - t < 30 && !parar) {
		duerme(0.1);
		lee_ifz(ifz, &b);
		if (b.veces != a.veces && b.dhcp_estado == 3) {
			double ms = (ahora() - t) * 1000;
			R.dhcp_bien++;
			if (ms > R.dhcp_lenta)
				R.dhcp_lenta = ms;
			R.concesion = b.concesion;
			di("DHCP: renovada en %.0f ms (concesión de %u s)", ms, b.concesion);
			return;
		}
	}
	{
		char x[120];
		snprintf(x, sizeof x, "%s%d:%02d sin respuesta en 30 s", R.dhcp_fallos[0] ? "; " : "", (int)prueba_t() / 60,
			 (int)prueba_t() % 60);
		strncat(R.dhcp_fallos, x, sizeof R.dhcp_fallos - strlen(R.dhcp_fallos) - 1);
	}
	di("DHCP: la renovación no ha contestado en 30 s");
}

/* ------------------------------------------- ACTUALIZAR mirar (solo mirar) */
struct mirada { int hecha, bien, codigo; char linea[300], fallo[300]; };
static struct mirada M1, M2;
static void actualizar_mirar(struct mirada *x)
{
	char *argv[] = { "/ACTUALIZAR", "mirar", "--desde", base, NULL };
	posix_spawn_file_actions_t fa;
	int tubo[2], st = 0;
	pid_t h;
	char b[16384];
	size_t n = 0;
	double t;

	memset(x, 0, sizeof *x);
	x->hecha = 1;
	if (access("/ACTUALIZAR", X_OK) || pipe(tubo)) {
		snprintf(x->fallo, sizeof x->fallo, "no está ACTUALIZAR");
		return;
	}
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, tubo[1], 1);
	posix_spawn_file_actions_adddup2(&fa, tubo[1], 2);
	posix_spawn_file_actions_addclose(&fa, tubo[0]);
	if (posix_spawn(&h, "/ACTUALIZAR", &fa, NULL, argv, environ)) {
		snprintf(x->fallo, sizeof x->fallo, "no se puede arrancar ACTUALIZAR");
		close(tubo[0]);
		close(tubo[1]);
		posix_spawn_file_actions_destroy(&fa);
		return;
	}
	posix_spawn_file_actions_destroy(&fa);
	close(tubo[1]);
	t = ahora();
	for (;;) {
		struct pollfd p = { tubo[0], POLLIN, 0 };
		ssize_t k;
		if (ahora() - t > 120) {
			kill(h, SIGKILL);	/* (el hijo de este programa) */
			snprintf(x->fallo, sizeof x->fallo, "ACTUALIZAR no acaba en 2 minutos");
			break;
		}
		if (poll(&p, 1, 1000) <= 0)
			continue;
		k = read(tubo[0], b + n, sizeof b - 1 - n);
		if (k <= 0)
			break;
		n += k;
		if (n >= sizeof b - 1)
			n = sizeof b - 1 - 2048;	/* (lo último) */
	}
	b[n] = 0;
	close(tubo[0]);
	waitpid(h, &st, 0);
	x->codigo = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
	{
		char *p = strstr(b, "mirar: el catálogo ofrece");
		if (p) {
			char *q = strchr(p, '\n');
			snprintf(x->linea, sizeof x->linea, "%.*s", q ? (int)(q - p - 7) : 200, p + 7);
		}
	}
	x->bien = x->codigo == 0 && strstr(b, "mirar: bien") != NULL;
	if (!x->bien && !x->fallo[0]) {
		/* la última línea con «MAL» o «No se puede», o la última */
		char *p = strstr(b, "No se puede");
		if (!p)
			p = strstr(b, "La firma");
		if (!p)
			p = strstr(b, "El catálogo");
		if (!p && (p = strstr(b, "MAL: ")))
			p += 5;
		if (!p) {
			p = b + n;
			while (p > b && (p[-1] == '\n' || p[-1] == '\r'))
				p--;
			while (p > b && p[-1] != '\n')
				p--;
		}
		snprintf(x->fallo, sizeof x->fallo, "%.*s (código %d)", (int)strcspn(p, "\n"), p, x->codigo);
	}
	di("ACTUALIZAR mirar: %s%s%s", x->bien ? "bien" : "MAL: ", x->bien ? "; " : x->fallo, x->bien ? x->linea : "");
}

/* --------------------------------------------------------- el informe */
static FILE *inf;
static void ip(const char *f, ...)
{
	va_list a;
	char t[1200];
	char *p, *q;

	va_start(a, f);
	vsnprintf(t, sizeof t, f, a);
	va_end(a);
	comas(t);
	/* las líneas, con CR LF (el Bloc de notas de Windows) */
	for (p = t; p; p = q) {
		q = strchr(p, '\n');
		if (q)
			*q++ = 0;
		fprintf(inf, "%s\r\n", p);
		if (q && !*q)
			break;
	}
}

static const char *mb_s(double oct, double s, char *t)
{
	if (s <= 0)
		s = 0.001;
	sprintf(t, "%.2f MB/s (%.1f Mbit/s)", oct / 1e6 / s, oct * 8 / 1e6 / s);
	return t;
}

static int esperado_conectar;
static double conectado_antes;
static char motivo_corto[200];

/* escribe PRUEBA-WIFI.TXT (final: con el resumen; si no, «a medias»);
 * devuelve 0 ESTABLE, 1 INESTABLE, 3 no hecha */
static int informe(int final)
{
	char ruta[260], t[64], u[64], porque[16][200], avisos[12][200];
	int np = 0, na = 0, i, r;
	struct utsname un;
	time_t ya = time(NULL);
	struct tm tm;
	double dur = R.mirado_s;
	double grande_oct = 0, grande_seg = 0;
	int desc_bien = 0, desc_mal = 0;

	snprintf(ruta, sizeof ruta, "%s/PRUEBA-WIFI.TXT", salida);
	inf = fopen(ruta, "w");
	if (!inf)
		return 3;
	gmtime_r(&ya, &tm);
	if (uname(&un))
		snprintf(un.release, sizeof un.release, "?");
	pthread_mutex_lock(&m);
	ip("PRUEBA DEL WI-FI DE HISPA-64 (PRUEBAWIFI %s)%s", VERSION, final ? "" : "  -- A MEDIAS: la prueba sigue o se ha cortado --");
	ip("Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.");
	ip("");
	ip("Fecha: %04d-%02d-%02d %02d:%02d (UTC). Sistema: Hispa-64 %s.", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour,
	   tm.tm_min, un.release);
	ip("Tarjeta: %s", R.tarjeta[0] ? R.tarjeta : "(sin el servicio Wi-Fi)");
	if (R.mac[0])
		ip("MAC: %s", R.mac);
	ip("Interfaz: %s%s", ifz, strcmp(ifz, "wlan0") ? " (NO es la del Wi-Fi: prueba de banco)" : "");
	if (!esperado_conectar) {
		ip("");
		ip("RESUMEN: NO SE HA PODIDO HACER LA PRUEBA");
		ip("  %s", motivo_corto[0] ? motivo_corto : "no se ha llegado a conectar.");
		ip("  Mire WIFI.LOG (al lado de este archivo): dice qué ha pasado con la tarjeta y la red.");
		pthread_mutex_unlock(&m);
		fclose(inf);
		sync();
		return 3;
	}
	if (R.red[0])
		ip("Red: %s, %s, canal %u", R.red, R.seguridad, R.canal);
	if (R.senal_n)
		ip("Señal: media %ld dBm (de %d a %d)", R.senal_suma / R.senal_n, R.senal_min, R.senal_max);
	ip("Conectado %.0f s antes de empezar la prueba. La prueba ha durado %d min %02d s%s.", conectado_antes, (int)dur / 60,
	   (int)dur % 60, parar ? " (se ha parado antes de tiempo)" : "");
	if (R.ip)
		ip("IP: %s; puerta de enlace: %s", ip_texto(R.ip, t), ip_texto(R.puerta, u));

	ip("");
	ip("1. LA CONEXIÓN");
	ip("  Tiempo conectado: %.0f de %.0f s (%.1f %%)", R.conectado_s, R.mirado_s, R.mirado_s ? 100 * R.conectado_s / R.mirado_s : 0.0);
	ip("  Cortes: %d. Reconexiones que cuenta el servicio: %u.", R.cortes, R.reconex1 - R.reconex0);
	for (i = 0; i < R.n_cortes; i++) {
		struct corte *c = &R.corte[i];
		if (c->dura >= 0)
			ip("    a los %d:%02d, %.0f s sin red; volvió sola", (int)c->desde / 60, (int)c->desde % 60, c->dura);
		else
			ip("    a los %d:%02d: se fue y no ha vuelto", (int)c->desde / 60, (int)c->desde % 60);
	}
	if (R.servicio1 > R.servicio0)
		ip("  El servicio Wi-Fi (WIFID) se ha vuelto a poner en marcha %llu veces (se había parado).", R.servicio1 - R.servicio0);
	ip("  Tramas del servicio: %u mandadas, %u recibidas; tiradas en la cola del núcleo: %llu", R.tx1 - R.tx0, R.rx1 - R.rx0,
	   R.tiradas1 - R.tiradas0);

	ip("");
	ip("2. PING (uno cada segundo)");
	for (i = 0; i < 2; i++) {
		struct blanco *b = &B[i];
		ip("  A %s%s%s): %u mandados, %u contestados, %u perdidos (%.1f %%); la racha más larga sin respuesta: %u",
		   b->nombre, i ? "" : ", ", i ? "" : b->ip ? ip_texto(b->ip, t) : "?", b->env, b->rec, b->perd, b->env ? 100.0 * b->perd / b->env : 0.0,
		   b->racha_max);
		if (b->rec)
			ip("    ida y vuelta: mínimo %.1f ms, medio %.1f ms, máximo %.1f ms", b->rtt_min, b->rtt_suma / b->rec, b->rtt_max);
	}

	ip("");
	ip("3. DHCP (renovar la concesión cada 3 minutos)");
	ip("  %d pedidas, %d bien", R.dhcp_pedidas, R.dhcp_bien);
	if (R.dhcp_lenta > 0)
		ip("  la más lenta, %.0f ms; la concesión, de %u s", R.dhcp_lenta, R.concesion);
	if (R.dhcp_fallos[0])
		ip("  fallos: %s", R.dhcp_fallos);

	ip("");
	ip("4. DESCARGAS POR HTTPS");
	ip("  El catálogo (%sCATALOGO.TXT y .FIR): %d bien, %d mal%s%s", base, cat_bien, cat_mal, cat_mal ? "; lo último: " : "",
	   cat_mal ? cat_error : "");
	for (i = 0; i < nD; i++) {
		struct descarga *d = &D[i];
		if (d->bien) {
			desc_bien++;
			if (d->octetos > 1e6) {
				grande_oct += d->octetos;
				grande_seg += d->seg;
			}
			ip("  %s: bien, %.1f MB en %.1f s: %s%s", d->que, d->octetos / 1e6, d->seg, mb_s(d->octetos, d->seg, t),
			   d->sha_bien > 0 ? "; SHA-256 igual al del catálogo" : "");
		} else if (d->del_servidor) {
			ip("  %s: el servidor no la da (%s): no cuenta, se ha probado el otro", d->que, d->error);
		} else {
			desc_mal++;
			ip("  %s: MAL: %s (%.1f MB en %.1f s)", d->que, d->error, d->octetos / 1e6, d->seg);
		}
	}
	if (grande_seg > 0)
		ip("  Velocidad media de descarga (las grandes): %s", mb_s(grande_oct, grande_seg, t));

	ip("");
	ip("5. ACTUALIZAR (solo mirar, el catálogo de verdad con su firma)");
	ip("  al empezar: %s%s", !M1.hecha ? "sin hacer" : M1.bien ? "bien; " : "MAL: ", !M1.hecha ? "" : M1.bien ? M1.linea : M1.fallo);
	ip("  al acabar: %s%s", !M2.hecha ? "sin hacer" : M2.bien ? "bien; " : "MAL: ", !M2.hecha ? "" : M2.bien ? M2.linea : M2.fallo);

	ip("");
	ip("6. EL FIRMWARE Y EL CONTROLADOR (lo que ha apuntado el servicio en WIFI.LOG durante la prueba)");
	if (!hay_servicio)
		ip("  (sin el servicio Wi-Fi: nada)");
	else {
		ip("  fallos del firmware: %d; errores del controlador (iwl): %d; avisos (!): %d; otros errores: %d", R.fw_fallos,
		   R.iwl_errores, R.iwl_avisos, R.otros_errores);
		ip("  el punto de acceso nos ha echado: %d %s; avisos del controlador: %d", R.echado, R.echado == 1 ? "vez" : "veces",
		   R.avisos_ctl);
		for (i = 0; i < R.n_notas; i++)
			ip("    %s", R.notas[i]);
		if (R.registro_perdido)
			ip("  (faltan %d trozos del registro: se apuntó mucho de golpe)", R.registro_perdido);
	}

	/* el porqué */
	if (R.cortes)
		snprintf(porque[np++], 200, "%d corte(s) de la conexión (%.0f s sin red en total)", R.cortes, R.mirado_s - R.conectado_s);
	/* (una reconexión rápida, entre dos miradas, no se ve como corte: la
	 * cuenta el servicio; y mientras, no pasa nada: los ping lo dicen) */
	if (R.reconex1 > R.reconex0)
		snprintf(porque[np++], 200, "el Wi-Fi ha tenido que volver a conectarse %u %s", R.reconex1 - R.reconex0,
			 R.reconex1 - R.reconex0 == 1 ? "vez" : "veces");
	if (R.servicio1 > R.servicio0)
		snprintf(porque[np++], 200, "el servicio Wi-Fi se ha parado y vuelto a arrancar %llu veces", R.servicio1 - R.servicio0);
	if (B[0].env && 100.0 * B[0].perd / B[0].env > 2.0)
		snprintf(porque[np++], 200, "%.1f %% de los ping a la puerta de enlace sin respuesta (más del 2 %%)", 100.0 * B[0].perd / B[0].env);
	else if (B[0].env && B[0].perd)
		snprintf(avisos[na++], 200, "%u ping a la puerta de enlace sin respuesta (%.1f %%: poco)", B[0].perd, 100.0 * B[0].perd / B[0].env);
	if (B[0].racha_max >= 5)
		snprintf(porque[np++], 200, "%u s seguidos sin respuesta de la puerta de enlace", B[0].racha_max);
	if (B[1].env && 100.0 * B[1].perd / B[1].env > 3.0)
		snprintf(porque[np++], 200, "%.1f %% de los ping a 1.1.1.1 sin respuesta (más del 3 %%)", 100.0 * B[1].perd / B[1].env);
	else if (B[1].env && B[1].perd)
		snprintf(avisos[na++], 200, "%u ping a 1.1.1.1 sin respuesta (%.1f %%: poco)", B[1].perd, 100.0 * B[1].perd / B[1].env);
	if (R.dhcp_pedidas == 0)
		snprintf(avisos[na++], 200, "no ha dado tiempo a renovar la concesión de DHCP");
	else if (R.dhcp_bien < R.dhcp_pedidas)
		snprintf(porque[np++], 200, "%d de %d renovaciones de DHCP sin respuesta", R.dhcp_pedidas - R.dhcp_bien, R.dhcp_pedidas);
	if (cat_mal)
		snprintf(porque[np++], 200, "%d de %d veces no se ha podido bajar el catálogo", cat_mal, cat_bien + cat_mal);
	if (desc_mal)
		snprintf(porque[np++], 200, "%d descarga(s) grande(s) cortada(s) o mal", desc_mal);
	if (!desc_bien && !desc_mal)
		snprintf(avisos[na++], 200, "no ha dado tiempo a las descargas grandes");
	if ((M1.hecha && !M1.bien) || (M2.hecha && !M2.bien))
		snprintf(porque[np++], 200, "ACTUALIZAR (solo mirar) no ha podido con el catálogo");
	if (R.fw_fallos)
		snprintf(porque[np++], 200, "%d fallo(s) del firmware de la tarjeta", R.fw_fallos);
	if (R.iwl_errores)
		snprintf(porque[np++], 200, "%d error(es) del controlador de la tarjeta (iwl)", R.iwl_errores);
	if (R.echado)
		snprintf(avisos[na++], 200, "el punto de acceso nos ha echado %d %s", R.echado, R.echado == 1 ? "vez" : "veces");
	if (R.iwl_avisos)
		snprintf(avisos[na++], 200, "%d aviso(s) del controlador (las líneas «(!)» de arriba)", R.iwl_avisos);
	if (R.senal_n && R.senal_suma / R.senal_n < -75)
		snprintf(avisos[na++], 200, "la señal es floja (media %ld dBm): acérquese al router para la próxima", R.senal_suma / R.senal_n);
	if (R.otros_errores)
		snprintf(avisos[na++], 200, "%d línea(s) «ERROR» más en WIFI.LOG (arriba)", R.otros_errores);
	if (parar && dur < minutos * 60 - 5)
		snprintf(avisos[na++], 200, "la prueba se ha parado antes de tiempo (%d min de %d)", (int)dur / 60, minutos);
	if (np > 16)
		np = 16;
	pthread_mutex_unlock(&m);

	ip("");
	r = np ? 1 : 0;
	if (!final)
		ip("RESUMEN: (todavía no: la prueba no ha acabado)");
	else if (!np) {
		ip("RESUMEN: ESTABLE");
		ip("  Porque: %.0f s seguidos conectado sin cortes, los ping llegan, DHCP renueva, las descargas por HTTPS han llegado enteras",
		   R.conectado_s);
		ip("  y ACTUALIZAR ha leído el catálogo de verdad; el firmware no ha dado ningún fallo.");
	} else {
		ip("RESUMEN: INESTABLE");
		ip("  Porque:");
		for (i = 0; i < np; i++)
			ip("  - %s", porque[i]);
	}
	if (final && na) {
		ip("  Avisos (no cambian el resumen):");
		for (i = 0; i < na && i < 12; i++)
			ip("  - %s", avisos[i]);
	}
	ip("");
	ip("Lo que se ha medido: el estado del Wi-Fi cada segundo; un ping cada segundo a la puerta de enlace y a 1.1.1.1;");
	ip("renovar DHCP cada 3 min; el catálogo de actualizaciones cada minuto; el sistema del catálogo (con su SHA-256)");
	ip("dos veces y 100 MB de Hetzner; ACTUALIZAR en modo «solo mirar» al empezar y al acabar.");
	ip("Criterio: INESTABLE si hay algún corte o reconexión, si se pierde más del 2 %% de los ping a la puerta (o del 3 %% a 1.1.1.1),");
	ip("5 s seguidos sin respuesta de la puerta, una renovación de DHCP o una descarga que falla, ACTUALIZAR que no");
	ip("puede, o un fallo del firmware o del controlador.");
	ip("Privacidad: del nombre de la red, solo las dos primeras letras; de la MAC, los dos últimos octetos; la contraseña, nunca.");
	fflush(inf);
	fsync(fileno(inf));
	fclose(inf);
	sync();
	return r;
}

/* WIFI.LOG, tapado, al lado del informe: el archivo entero si se puede leer;
 * si no, lo juntado de «WIFI registro» */
static void copia_registro(void)
{
	char ruta[260], l[1024], d[1200];
	FILE *e, *s;
	size_t n;

	if (!hay_servicio)
		return;
	snprintf(ruta, sizeof ruta, "%s/WIFI.LOG", salida);
	s = fopen(ruta, "w");
	if (!s)
		return;
	fprintf(s, "WIFI.LOG de la prueba del Wi-Fi (PRUEBAWIFI %s): los nombres de las redes y las MAC, tapados.\r\n", VERSION);
	e = fopen("/casa/.hispa/wifi/WIFI.LOG", "r");
	if (!e)
		e = fopen("/tmp/wifi/WIFI.LOG", "r");
	if (e) {
		fprintf(s, "(el archivo entero del servicio)\r\n");
		while (fgets(l, sizeof l, e)) {
			n = strcspn(l, "\r\n");
			l[n] = 0;
			tapa_linea(l, d, sizeof d);
			fprintf(s, "%s\r\n", d);
		}
		fclose(e);
	} else if (reg_todo) {
		char *p = reg_todo, *q;
		fprintf(s, "(lo que ha ido dando «WIFI registro»: el archivo no se deja leer)\r\n");
		while (*p) {
			q = strchr(p, '\n');
			if (q)
				*q = 0;
			tapa_linea(p, d, sizeof d);
			fprintf(s, "%s\r\n", d);
			if (!q)
				break;
			*q = '\n';
			p = q + 1;
		}
	}
	/* y el resumen del servicio de ahora */
	{
		static char t[8200];
		unsigned k = 0;
		if (pide(WO_REGISTRO, NULL, 0, t, sizeof t - 1, &k) >= 0) {
			t[k] = 0;
			t[strcspn(t, "\n")] = 0;
			tapa_linea(t, d, sizeof d);
			fprintf(s, "-- al acabar la prueba: %s\r\n", d);
		}
	}
	fflush(s);
	fsync(fileno(s));
	fclose(s);
}

/* la carpeta para el informe: la casa (lo que se ve desde Windows) */
static void elige_salida(void)
{
	const char *c[] = { "/casa", getenv("HOME"), "/tmp", NULL };
	int i;

	if (salida[0])
		return;
	for (i = 0; c[i] || i < 2; i++) {
		char p[260];
		int f;
		if (!c[i])
			continue;
		snprintf(p, sizeof p, "%s/.pruebawifi", c[i]);
		f = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (f >= 0) {
			close(f);
			unlink(p);
			snprintf(salida, sizeof salida, "%s", c[i]);
			return;
		}
	}
	snprintf(salida, sizeof salida, "/tmp");
}

/* en el Terminal (TERMINAL -e), la ventana se cierra al acabar el
 * programa: que se quede, para leer el resumen (lo tecleado durante la
 * prueba, fuera) */
static void espera_intro(void)
{
	char l[256];

	if (!isatty(0))
		return;
	tcflush(0, TCIFLUSH);
	di("Pulse Intro para cerrar esta ventana.");
	if (!fgets(l, sizeof l, stdin))
		pause();
}

static void uso(void)
{
	fprintf(stderr, "uso: PRUEBAWIFI [--minutos N] [--ifz NOMBRE] [--espera MIN] [--salida CARPETA] [--base URL] [--grande URL] [--sin-grande]\n");
	exit(2);
}

int main(int argc, char **argv)
{
	pthread_t hp, he;
	struct w_estado_ui e;
	unsigned long long nk[8];
	double t_espera, ult = 0, T;
	int i, r;
	double prox_cat, prox_dhcp, t_grandes[3];
	int g = 0;

	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--minutos") && i + 1 < argc)
			minutos = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--ifz") && i + 1 < argc)
			snprintf(ifz, sizeof ifz, "%s", argv[++i]);
		else if (!strcmp(argv[i], "--espera") && i + 1 < argc)
			espera_min = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--salida") && i + 1 < argc)
			snprintf(salida, sizeof salida, "%s", argv[++i]);
		else if (!strcmp(argv[i], "--base") && i + 1 < argc)
			snprintf(base, sizeof base, "%s", argv[++i]);
		else if (!strcmp(argv[i], "--grande") && i + 1 < argc)
			snprintf(grande, sizeof grande, "%s", argv[++i]);
		else if (!strcmp(argv[i], "--sin-grande"))
			sin_grande = 1;
		else if (!strcmp(argv[i], "--simcorte") && i + 1 < argc)	/* (las pruebas, con la radio simulada) */
			simcorte = atoi(argv[++i]);
		else
			uso();
	}
	if (minutos < 1 || minutos > 240 || espera_min < 0)
		uso();
	if (base[0] && base[strlen(base) - 1] != '/')
		strncat(base, "/", sizeof base - strlen(base) - 1);
	signal(SIGINT, al_parar);
	signal(SIGTERM, al_parar);
	signal(SIGHUP, al_parar);
	signal(SIGPIPE, SIG_IGN);
	setvbuf(stdout, NULL, _IOLBF, 0);
	elige_salida();
	sock_io = socket(AF_INET, SOCK_DGRAM, 0);

	di("== PRUEBA DEL WI-FI DE HISPA-64 (PRUEBAWIFI %s) ==", VERSION);
	di("");
	{
		long x = pide(WO_ESTADO, NULL, 0, &e, sizeof e, NULL);
		hay_servicio = x >= 0;
	}
	if (hay_servicio && wifi_estado(&e) == 0) {
		snprintf(R.tarjeta, sizeof R.tarjeta, "%s", e.tarjeta);
		if (e.radio)
			snprintf(R.mac, sizeof R.mac, "**:**:**:**:%02X:%02X", e.mac[4], e.mac[5]);
		di("La tarjeta: %s%s", e.tarjeta, e.radio ? "" : " (la radio NO está en marcha)");
		if (e.aviso[0])
			di("  el servicio dice: %s", e.aviso);
	} else if (!strcmp(ifz, "wlan0"))
		di("No hay servicio Wi-Fi (WIFID): este equipo no tiene una tarjeta Wi-Fi de las que lleva Hispa-64, o se ha parado.");
	di("El informe irá a %s/PRUEBA-WIFI.TXT (y WIFI.LOG al lado).", salida);
	di("");
	di("Para empezar:");
	di("  1. Si tiene puesto el cable de red, desenchúfelo.");
	di("  2. Abra Inicio > Ajustes > Red y Wi-Fi > «Elegir una red Wi-Fi» (o pulse el icono del Wi-Fi de la barra de abajo).");
	di("  3. Elija su red y escriba la contraseña.");
	di("Cuando esté conectado, la prueba empieza sola y dura unos %d minutos. No apague hasta que diga PRUEBA ACABADA.", minutos);
	di("");
	for (i = 0; i < 2; i++) {
		B[i].nombre = i ? "1.1.1.1 (Cloudflare, fuera de casa" : "la puerta de enlace (el router";
		abre_ping(&B[i]);
	}
	B[1].ip = 0x01010101;
	curl_global_init(CURL_GLOBAL_DEFAULT);

	/* esperar a la conexión */
	t_espera = ahora();
	for (;;) {
		struct ifinfo x;
		const char *otra;
		int con, hay_e;

		if (parar) {
			snprintf(motivo_corto, sizeof motivo_corto, "se ha parado (Ctrl+C o la ventana cerrada) antes de conectarse.");
			break;
		}
		hay_e = hay_servicio && !wifi_estado(&e);
		lee_ifz(ifz, &x);
		otra = otra_con_red();
		if (!strcmp(ifz, "wlan0"))
			con = hay_e && e.estado == WE_CONECTADO && x.ip != 0;
		else
			con = x.enlace && x.ip != 0;
		if (con && !otra) {
			esperado_conectar = 1;
			break;
		}
		if (ahora() - ult >= 10) {
			if (otra)
				di("Desenchufe el cable de red (%s tiene red): con él puesto, la prueba iría por el cable y no por el Wi-Fi.", otra);
			else if (hay_e && e.estado == WE_CONECTADO && !x.ip)
				di("Conectado a la red; esperando la IP (DHCP)...");
			else if (hay_e && e.calculando)
				di("Preparando la clave de la red...");
			else if (hay_e && e.estado > WE_PARADO && e.estado < WE_CONECTADO)
				di("Conectando...");
			else if (hay_e && e.aviso[0])
				di("Esperando a que se conecte (el servicio dice: %s)", e.aviso);
			else
				di("Esperando a que se conecte a una red Wi-Fi (Inicio > Ajustes > Red y Wi-Fi)...");
			ult = ahora();
		}
		if (espera_min && ahora() - t_espera > espera_min * 60.0) {
			snprintf(motivo_corto, sizeof motivo_corto, "en %d minutos no se ha conectado a ninguna red.", espera_min);
			break;
		}
		duerme(1);
	}
	if (!esperado_conectar) {
		di("%s", motivo_corto);
		t0_mono = 0;
		if (hay_servicio) {
			reg_mira();
			copia_registro();
		}
		informe(1);
		di("El informe: %s/PRUEBA-WIFI.TXT", salida);
		espera_intro();
		return 3;
	}

	/* los datos de la red, al empezar */
	{
		struct ifinfo x;
		char t[40];
		lee_ifz(ifz, &x);
		conectado_antes = x.desde;
		R.ip = x.ip;
		R.puerta = x.puerta;
		B[0].ip = x.puerta;
		if (hay_servicio && !wifi_estado(&e)) {
			tapa_nombre(e.ssid, e.ssid_n, R.red, sizeof R.red);
			snprintf(R.seguridad, sizeof R.seguridad, "%s", e.seguridad < 6 ? seguridades[e.seguridad] : "?");
			R.canal = e.canal;
			R.reconex0 = R.reconex1 = e.reconexiones;
			R.tx0 = R.tx1 = e.tx;
			R.rx0 = R.rx1 = e.rx;
		}
		if (!wifi_nucleo(nk)) {
			R.tiradas0 = R.tiradas1 = nk[6];
			R.servicio0 = R.servicio1 = nk[7];
		}
		di("CONECTADO%s%s; IP %s. Empieza la prueba: %d minutos.", R.red[0] ? " a " : "", R.red, ip_texto(x.ip, t), minutos);
	}
	if (hay_servicio) {
		reg_mira();
		reg_prueba = reg_n;
	}
	t0_mono = ahora();
	R.conectado = 1;
	en_prueba = 1;
	pthread_create(&he, NULL, hilo_estado, NULL);
	pthread_create(&hp, NULL, hilo_ping, NULL);

	/* el plan */
	T = minutos * 60.0;
	actualizar_mirar(&M1);
	prox_cat = 30;
	prox_dhcp = T < 180 ? T / 3 : 60;
	t_grandes[0] = T * 0.12;
	t_grandes[1] = T * 0.40;
	t_grandes[2] = T * 0.70;
	ult = 0;
	while (!parar && prueba_t() < T) {
		double t = prueba_t();
		if (g < 3 && t >= t_grandes[g]) {
			if (g == 1 && sin_grande)
				;
			else
				grande_bajada(g == 1);
			g++;
		} else if (t >= prox_dhcp) {
			renovar();
			prox_dhcp = prueba_t() + 180;
		} else if (t >= prox_cat) {
			catalogo();
			prox_cat = prueba_t() + 60;
		} else if (simcorte && t >= T / 2) {
			unsigned c[2] = { (unsigned)simcorte, 1 };
			di("(prueba: el punto de acceso simulado se va %d s)", simcorte);
			pide(WO_SIMCORTE, c, 2, NULL, 0, NULL);
			simcorte = 0;
		} else
			duerme(1);
		if (prueba_t() - ult >= 30) {
			char baj[160];
			pthread_mutex_lock(&m);
			snprintf(baj, sizeof baj, "%s", bajando);
			char sen[24] = "";
			if (R.senal_n)
				snprintf(sen, sizeof sen, " (%d dBm)", R.senal_ult);
			di("%s%s; ping: puerta %u/%u, 1.1.1.1 %u/%u; cortes %d, reconexiones %u; DHCP %d/%d; catálogo %d/%d%s%s",
			   R.conectado ? "conectado" : "SIN RED", sen, B[0].rec, B[0].env, B[1].rec, B[1].env,
			   R.cortes, R.reconex1 - R.reconex0, R.dhcp_bien, R.dhcp_pedidas, cat_bien, cat_bien + cat_mal, baj[0] ? "; bajando " : "", baj);
			pthread_mutex_unlock(&m);
			ult = prueba_t();
			informe(0);
		}
	}
	/* lo último: ACTUALIZAR otra vez y los ping que faltan */
	if (!parar)
		actualizar_mirar(&M2);
	en_prueba = 0;
	duerme(2.5);
	fin_hilos = 1;
	pthread_join(hp, NULL);
	pthread_join(he, NULL);
	for (i = 0; i < 2; i++)
		resuelve_ping(&B[i], ahora(), 1);
	if (hay_servicio) {
		reg_mira();
		reg_cuenta();
	}
	copia_registro();
	r = informe(1);
	di("");
	di("== PRUEBA ACABADA: %s ==", r == 0 ? "ESTABLE" : r == 1 ? "INESTABLE" : "NO SE HA PODIDO HACER");
	di("El informe: %s/PRUEBA-WIFI.TXT; el registro del Wi-Fi: %s/WIFI.LOG.", salida, salida);
	di("Ya puede apagar (el botón de encendido, una pulsación corta) y mandar esos dos archivos.");
	{
		char *av[] = { "/AVISA", "-i", r == 0 ? "hecho" : "aviso", "-p", "Prueba del Wi-Fi",
			       r == 0 ? "Prueba del Wi-Fi acabada: ESTABLE" : "Prueba del Wi-Fi acabada: INESTABLE",
			       "El informe está en PRUEBA-WIFI.TXT, en Mi carpeta.", NULL };
		pid_t h;
		if (!access("/AVISA", X_OK) && !posix_spawn(&h, "/AVISA", NULL, NULL, av, environ))
			waitpid(h, NULL, 0);
	}
	espera_intro();
	return r;
}
