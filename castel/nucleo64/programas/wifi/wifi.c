/* wifi.c - WIFI, la orden del Wi-Fi de Hispa-64 (docs/64/HISPA-64.md,
 * sección 30): le pide las cosas al servicio WIFID por la llamada 610 del
 * núcleo (wifi64.h).
 *   WIFI                          el estado
 *   WIFI redes                    busca y dice las redes que se ven
 *   WIFI conectar NOMBRE [CONTRASEÑA] [--no-sola] [--no-recordar]
 *                                 (la contraseña puede llevar espacios: lo que sigue al nombre)
 *                                 (sin la contraseña, si hace falta, la pregunta sin verla)
 *   WIFI desconectar
 *   WIFI olvidar NOMBRE           y WIFI recordadas: las que recuerda
 *   WIFI sola NOMBRE si|no        si se conecta sola a esa red
 *   WIFI espera [SEGUNDOS [IP]]   hasta estar conectado y con IP (esa, si se dice; para los guiones)
 *   WIFI registro                 lo que ha apuntado el servicio (WIFI.LOG)
 *   WIFI simcorte SEGUNDOS [otra] (las pruebas, con la radio simulada)
 * Código: 0 bien; 1 lo pedido no ha salido; 2 mal escrito; 3 no hay servicio.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "wifi64.h"

static const char *estados[] = { "parado", "buscando la red", "autenticando", "asociando", "acordando las claves", "conectado" };
static const char *seguridades[] = { "abierta", "WEP (no se admite)", "WPA (no se admite)", "WPA2", "otra (no se admite)", "WPA2 (con TKIP para el grupo)" };
static const char *respuestas[] = {
	"bien", "esa red pide contraseña", "esa red usa una seguridad que no se admite (WEP, WPA, WPA2-Empresa, WPA3...)",
	"esa red no se ve", "no hay radio", "la contraseña de WPA2 tiene de 8 a 63 letras",
	"hay una red abierta con el nombre de una WPA2 recordada: puede ser falsa y no se usa"
};

static int sin_servicio(long r)
{
	if (r == -19)
		fprintf(stderr, "WIFI: no hay servicio Wi-Fi (WIFID): este equipo no tiene una tarjeta de las que sabe llevar Hispa-64, o se ha parado\n");
	else if (r == -110)
		fprintf(stderr, "WIFI: el servicio Wi-Fi no contesta\n");
	else
		fprintf(stderr, "WIFI: el servicio Wi-Fi contesta mal (%ld)\n", r);
	return 3;
}

static long pide(unsigned op, const unsigned *cab, int ncab, const void *d, unsigned n, void *resp, unsigned cabe, unsigned *rn)
{
	return hw_pide(op, cab, ncab, d, n, resp, cabe, rn);
}

/* la IP de wlan0 (0 si no tiene) */
static unsigned ip_wlan0(char *t, int cabe)
{
	struct ifreq q;
	int s = socket(AF_INET, SOCK_DGRAM, 0);
	unsigned ip = 0;

	t[0] = 0;
	if (s < 0)
		return 0;
	memset(&q, 0, sizeof q);
	strcpy(q.ifr_name, "wlan0");
	if (ioctl(s, SIOCGIFADDR, &q) == 0) {
		struct sockaddr_in *a = (struct sockaddr_in *)&q.ifr_addr;
		ip = ntohl(a->sin_addr.s_addr);
		if (ip)
			snprintf(t, cabe, "%s", inet_ntoa(a->sin_addr));
	}
	close(s);
	return ip;
}

static int estado(void)
{
	struct w_estado_ui s;
	unsigned n;
	long r = pide(WO_ESTADO, NULL, 0, NULL, 0, &s, sizeof s, &n);
	char ip[32];

	if (r < 0)
		return sin_servicio(r);
	printf("Wi-Fi: %s\n", s.tarjeta);
	if (!s.radio) {
		printf("  la radio no está en marcha%s%s\n", s.aviso[0] ? ": " : "", s.aviso);
		return 1;
	}
	printf("  MAC %02X:%02X:%02X:%02X:%02X:%02X\n", s.mac[0], s.mac[1], s.mac[2], s.mac[3], s.mac[4], s.mac[5]);
	if (s.calculando)
		printf("  preparando la clave de «%.*s»\n", (int)s.ssid_n, s.ssid);
	else if (s.estado == WE_CONECTADO)
		printf("  conectado a «%.*s» (%s), canal %u, %d dBm%s\n", (int)s.ssid_n, s.ssid,
		       s.seguridad < 6 ? seguridades[s.seguridad] : "?", s.canal, s.senal, s.autom ? "; se conecta sola" : "");
	else if (s.ssid_n)
		printf("  %s «%.*s»\n", s.estado < 6 ? estados[s.estado] : "?", (int)s.ssid_n, s.ssid);
	else
		printf("  sin conectar (%u redes a la vista%s)\n", s.nredes, s.barriendo ? ", buscando" : "");
	if (ip_wlan0(ip, sizeof ip))
		printf("  wlan0: IP %s\n", ip);
	printf("  tramas: %u enviadas, %u recibidas; %u reconexiones\n", s.tx, s.rx, s.reconexiones);
	if (s.aviso[0])
		printf("  %s\n", s.aviso);
	return 0;
}

static int redes(int buscar)
{
	static struct w_red_ui u[200];
	unsigned n, k;
	long r;

	if (buscar) {
		struct w_estado_ui s;
		int i;
		r = pide(WO_BUSCAR, NULL, 0, NULL, 0, NULL, 0, NULL);
		if (r < 0)
			return sin_servicio(r);
		if (r == W_R_SIN_RADIO) {
			printf("WIFI: no hay radio\n");
			return 1;
		}
		/* la búsqueda lleva unos 2 s (las Intel, algo más) */
		for (i = 0; i < 60; i++) {
			struct timespec t = { 0, 100000000 };
			nanosleep(&t, NULL);
			if (pide(WO_ESTADO, NULL, 0, NULL, 0, &s, sizeof s, &n) < 0 || (!s.barriendo && i >= 15))
				break;
		}
	}
	r = pide(WO_REDES, NULL, 0, NULL, 0, u, sizeof u, &n);
	if (r < 0)
		return sin_servicio(r);
	printf("WIFI: %ld redes a la vista\n", r);
	for (k = 0; k < (unsigned)r && k < n / sizeof u[0]; k++) {
		int barras = u[k].senal >= -55 ? 4 : u[k].senal >= -67 ? 3 : u[k].senal >= -75 ? 2 : 1;
		printf("  %-32.*s %s%s, canal %2u, %4d dBm %.*s%s%s\n", (int)u[k].ssid_n, u[k].ssid,
		       u[k].seguridad < 6 ? seguridades[u[k].seguridad] : "?", u[k].seguridad == WS_ABIERTA ? "" : " (con contraseña)",
		       u[k].canal, u[k].senal, barras, "||||", (u[k].marcas & WR_CONECTADA) ? "  [conectado]" : "",
		       (u[k].marcas & WR_RECORDADA) ? ((u[k].marcas & WR_AUTO) ? "  [recordada, se conecta sola]" : "  [recordada]") : "");
	}
	return 0;
}

static int lee_oculta(char *d, int cabe)
{
	struct termios t, o;
	int n, hay = tcgetattr(0, &t) == 0;

	printf("Contraseña: ");
	fflush(stdout);
	if (hay) {
		o = t;
		t.c_lflag &= ~ECHO;
		tcsetattr(0, TCSANOW, &t);
	}
	if (!fgets(d, cabe, stdin))
		d[0] = 0;
	if (hay)
		tcsetattr(0, TCSANOW, &o);
	printf("\n");
	n = strlen(d);
	while (n && (d[n - 1] == '\n' || d[n - 1] == '\r'))
		d[--n] = 0;
	return n;
}

static int conectar(int argc, char **argv)
{
	const char *nombre = NULL, *clave = NULL;
	char c[80], d[120], junta[80];
	unsigned cab[3] = { 0, 0, 1 }, n;
	int i, nn, nc, preguntar = 1;
	long r;

	for (i = 2; i < argc; i++) {
		if (!strcmp(argv[i], "--no-sola"))
			cab[2] &= ~1u;
		else if (!strcmp(argv[i], "--no-recordar"))
			cab[2] |= 2;
		else if (!strcmp(argv[i], "--no-preguntar"))
			preguntar = 0;
		else if (!nombre)
			nombre = argv[i];
		else if (!clave)
			clave = argv[i];
		else {
			/* (la contraseña con espacios, sin comillas: lo que queda, junto) */
			if (clave != junta) {
				snprintf(junta, sizeof junta, "%s", clave);
				clave = junta;
			}
			if (strlen(junta) + 1 + strlen(argv[i]) < sizeof junta) {
				strcat(junta, " ");
				strcat(junta, argv[i]);
			}
		}
	}
	if (!nombre) {
		fprintf(stderr, "uso: WIFI conectar NOMBRE [CONTRASEÑA] [--no-sola] [--no-recordar]\n");
		return 2;
	}
	nn = strlen(nombre);
	nc = clave ? (int)strlen(clave) : 0;
	if (nn > 32 || nc > 64) {
		fprintf(stderr, "WIFI: el nombre es de 32 octetos como mucho, y la contraseña de 63 letras\n");
		return 2;
	}
	for (;;) {
		memcpy(d, nombre, nn);
		if (nc)
			memcpy(d + nn, clave, nc);
		cab[0] = nn;
		cab[1] = nc;
		r = pide(WO_CONECTAR, cab, 3, d, nn + nc, NULL, 0, &n);
		memset(d, 0, sizeof d);
		if (r < 0)
			return sin_servicio(r);
		if (r == W_R_FALTA_CLAVE && !clave && preguntar && isatty(0)) {
			nc = lee_oculta(c, sizeof c);
			if (!nc)
				return 1;
			clave = c;
			continue;
		}
		break;
	}
	memset(c, 0, sizeof c);
	memset(junta, 0, sizeof junta);
	if (r != W_R_BIEN) {
		printf("WIFI: no se conecta a «%s»: %s\n", nombre, r < 7 ? respuestas[r] : "?");
		return 1;
	}
	printf("WIFI: conectando con «%s»%s\n", nombre, (cab[2] & 2) ? " (sin recordarla)" : "");
	return 0;
}

static int espera(int segundos, const char *quiero)
{
	struct w_estado_ui s;
	unsigned n;
	char ip[32];
	long r;
	int i;

	for (i = 0; i < segundos * 10; i++) {
		struct timespec t = { 0, 100000000 };
		r = pide(WO_ESTADO, NULL, 0, NULL, 0, &s, sizeof s, &n);
		if (r < 0)
			return sin_servicio(r);
		if (s.estado == WE_CONECTADO && ip_wlan0(ip, sizeof ip) && (!quiero || !strcmp(ip, quiero))) {
			printf("WIFI: conectado a «%.*s» y con IP %s (en %d,%d s)\n", (int)s.ssid_n, s.ssid, ip, i / 10, i % 10);
			return 0;
		}
		/* (lo que no se arregla esperando: la contraseña mal, una seguridad
		 * que no se admite; lo demás, la red perdida o que no contesta, el
		 * servicio lo vuelve a intentar solo) */
		if (s.estado == WE_PARADO && (s.fallo == 6 || s.fallo == 7) && !s.calculando && i > 20 && s.aviso[0]) {
			printf("WIFI: %s\n", s.aviso);
			return 1;
		}
		nanosleep(&t, NULL);
	}
	printf("WIFI: a los %d s, %s%s%s\n", segundos, s.estado < 6 ? estados[s.estado] : "?", s.aviso[0] ? ": " : "", s.aviso);
	return 1;
}

int main(int argc, char **argv)
{
	const char *o = argc > 1 ? argv[1] : "estado";
	unsigned n, cab[2] = { 0, 0 };
	long r;

	if (!strcmp(o, "estado"))
		return estado();
	if (!strcmp(o, "redes") || !strcmp(o, "buscar"))
		return redes(1);
	if (!strcmp(o, "lista"))
		return redes(0);
	if (!strcmp(o, "conectar"))
		return conectar(argc, argv);
	if (!strcmp(o, "desconectar")) {
		r = pide(WO_DESCONECTAR, NULL, 0, NULL, 0, NULL, 0, NULL);
		if (r < 0)
			return sin_servicio(r);
		printf("WIFI: desconectado (no se conecta sola hasta que se pida)\n");
		return 0;
	}
	if ((!strcmp(o, "olvidar") || !strcmp(o, "sola")) && argc > 2) {
		unsigned l = strlen(argv[2]);
		if (l > 32)
			return 2;
		if (!strcmp(o, "sola")) {
			cab[0] = argc > 3 && (!strcmp(argv[3], "no") || !strcmp(argv[3], "0")) ? 0 : 1;
			r = pide(WO_AUTO, cab, 1, argv[2], l, NULL, 0, NULL);
		} else {
			r = pide(WO_OLVIDAR, NULL, 0, argv[2], l, NULL, 0, NULL);
		}
		if (r < 0)
			return sin_servicio(r);
		if (r == 1) {
			printf("WIFI: «%s» no está entre las recordadas\n", argv[2]);
			return 1;
		}
		if (!strcmp(o, "sola"))
			printf("WIFI: «%s» %s\n", argv[2], cab[0] ? "se conecta sola" : "ya no se conecta sola");
		else
			printf("WIFI: «%s» olvidada\n", argv[2]);
		return 0;
	}
	if (!strcmp(o, "recordadas")) {
		static struct w_red_ui u[64];
		unsigned k;
		r = pide(WO_RECORDADAS, NULL, 0, NULL, 0, u, sizeof u, &n);
		if (r < 0)
			return sin_servicio(r);
		printf("WIFI: %ld redes recordadas\n", r);
		for (k = 0; k < (unsigned)r && k < n / sizeof u[0]; k++)
			printf("  %.*s (%s)%s\n", (int)u[k].ssid_n, u[k].ssid, u[k].seguridad == WS_ABIERTA ? "abierta" : "WPA2",
			       (u[k].marcas & WR_AUTO) ? ", se conecta sola" : "");
		return 0;
	}
	if (!strcmp(o, "espera"))
		return espera(argc > 2 ? atoi(argv[2]) : 30, argc > 3 ? argv[3] : NULL);
	if (!strcmp(o, "registro")) {
		static char t[8200];
		r = pide(WO_REGISTRO, NULL, 0, NULL, 0, t, sizeof t - 1, &n);
		if (r < 0)
			return sin_servicio(r);
		t[n] = 0;
		fputs(t, stdout);
		return 0;
	}
	if (!strcmp(o, "simcorte") && argc > 2) {
		cab[0] = atoi(argv[2]);
		cab[1] = argc > 3 && !strcmp(argv[3], "otra") ? 1 : argc > 3 && !strcmp(argv[3], "vuelve") ? 2 : 0;
		r = pide(WO_SIMCORTE, cab, 2, NULL, 0, NULL, 0, NULL);
		if (r < 0) {
			printf("WIFI: simcorte solo con la radio simulada (%ld)\n", r);
			return 1;
		}
		printf("WIFI: el punto de acceso simulado desaparece %u s\n", cab[0]);
		return 0;
	}
	if (!strcmp(o, "permisos")) {
		/* (las pruebas) lo del servicio, desde otro programa: el núcleo no lo deja */
		long a = hw_610(HW_PCI_LEE, 0, 0, 0, 0), b = hw_610(HW_DMA, 0, 0, 0, 0), c = hw_610(HW_APUNTA, 0, 0, 0, 0);
		long d = hw_610(HW_ENTREGA, 0, 0, 0, 0), e = hw_610(HW_TOMA, 0, 0, 1, 0);
		printf("WIFI: desde otro programa: leer el PCI %ld, el DMA %ld, apuntarse %ld, entregar una trama %ld, tomar un aparato %ld\n", a, b, c, d, e);
		/* (apuntarse: el servicio ya está, -16; sin ser administrador, -1) */
		return a == -1 && b == -1 && (c == -16 || (geteuid() != 0 && c == -1)) && d == -1 && e == -1 ? 0 : 1;
	}
	if (!strcmp(o, "nucleo")) {
		long long v[8];
		if (hw_610(HW_NUCLEO, (long)v, 0, 0, 0) < 0)
			return 3;
		printf("WIFI: el núcleo: servicio %lld, wlan0 %lld, enlace %lld, %lld dBm, %lld tramas mandadas, %lld recibidas, %lld tiradas; %lld veces apuntado\n",
		       v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
		return v[0] ? 0 : 1;
	}
	fprintf(stderr, "uso: WIFI [estado | redes | conectar NOMBRE [CONTRASEÑA] [--no-sola] [--no-recordar] | desconectar |\n"
		"            olvidar NOMBRE | recordadas | sola NOMBRE si|no | espera [S] | registro | nucleo]\n");
	return 2;
}
