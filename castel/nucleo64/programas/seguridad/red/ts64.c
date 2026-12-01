/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/seguridad/red/ts64.c - Hispa-64, tanda 7: TAILSCALE,
 * este equipo en su red de Tailscale (docs/64/HISPA-64.md, sección 45).
 *
 * El cliente de Hispa-Pentium entero (castel/nucleo32/tailscale: ts.c,
 * control.c con ts2021, Noise y HTTP/2, derp.c, json.c; y WireGuard, wg.c),
 * sin tocarlo: ts.c se incluye aquí y se le pone la orden de 64. Debajo, la
 * capa de 64 (seguridad/comun: sockets, TLS con BearSSL y el túnel con
 * /dev/net/tun). No es el de Go: Go no tiene Hispa-64 entre sus sistemas, y
 * con lo de Linux necesitaría también lo que su runtime pide al núcleo
 * (netlink, TUN con más ioctl, /proc...); este es C, pequeño y ya probado
 * contra Headscale (docs/64/HISPA-64.md, sección 45, «Por qué no el de Go»).
 *
 *   TAILSCALE                     cómo está: el nombre, la IP 100.x y los equipos de la red
 *   TAILSCALE conectar [URL]      se conecta (con URL: otro servidor de control, como Headscale);
 *                                 la primera vez, la dirección para darlo de alta
 *   TAILSCALE desconectar         se desconecta (y queda así al arrancar)
 *   TAILSCALE olvidar             olvida las claves: la próxima vez, un equipo nuevo
 *   TAILSCALE ip                  la IP 100.x de este equipo
 *   TAILSCALE equipos             solo la lista de los equipos (para SEGURIDAD: «nombre|ip|estado|sistema»)
 *   TAILSCALE --servicio          el servicio, aquí mismo (las pruebas; SEGURIDAD)
 *   TAILSCALE --arranque          (SEGURIDAD, al arrancar) el servicio, si se dejó conectado
 *
 * Lo suyo va en /casa/.hispa/TS (o HISPA_DATOS=carpeta): TS.INI, CLAVES.TS
 * (secretas: 0600) y ESTADO.TXT.
 */
#define principal ts_principal_pentium
/* (lo que dice de sí mismo al servidor de control: Hispa-64 en x86-64) */
#include "hispa.h"
int ts_pide(const char *camino, const char *json, u32 n, int abierto);
static int ts_pide64(const char *camino, const char *json, u32 n, int abierto);
#define ts_pide ts_pide64
#include "../../../../nucleo32/tailscale/ts.c"
#undef ts_pide
#undef principal
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

static void cambia(char *t, u32 *n, u32 cabe, const char *de, const char *a)
{
	char *p = strstr(t, de);
	int ld = strlen(de), la = strlen(a);
	if (!p || *n + la - ld >= cabe)
		return;
	memmove(p + la, p + ld, *n - (p - t) - ld + 1);
	memcpy(p, a, la);
	*n += la - ld;
}

static int ts_pide64(const char *camino, const char *json, u32 n, int abierto)
{
	static char j[4096];
	if (n < sizeof j - 64) {
		memcpy(j, json, n);
		j[n] = 0;
		cambia(j, &n, sizeof j, "\"OSVersion\":\"Hispa-Pentium 0.8\"", "\"OSVersion\":\"Hispa-64 0.13\"");
		cambia(j, &n, sizeof j, "\"Distro\":\"hispa-pentium\"", "\"Distro\":\"hispa-64\"");
		cambia(j, &n, sizeof j, "\"GoArch\":\"386\"", "\"GoArch\":\"amd64\"");
		json = j;
	}
	return ts_pide(camino, json, n, abierto);
}

static int lanza_servicio(const char *yo)
{
	pid_t p = fork();
	if (p < 0)
		return -1;
	if (!p) {
		int z;
		setsid();
		if (fork())
			_exit(0);
		z = open("/dev/null", O_RDWR);
		if (z >= 0) {
			dup2(z, 0);
			dup2(z, 1);
		}
		execl(yo, yo, "--servicio", (char *)0);
		execl("/TAILSCALE", "/TAILSCALE", "--servicio", (char *)0);
		_exit(127);
	}
	return 0;
}

/* cómo está, en UTF-8 (lo de Pentium lo pasaba a la página 437) */
static void enseña64(int solo_equipos)
{
	static char t[12288];
	char v[320];
	int i = 0;

	if (!encendido()) {
		if (!solo_equipos)
			printf("Tailscale: desconectado (TAILSCALE conectar para conectarse).\n");
		return;
	}
	lee_estado(t, sizeof t);
	h_ini(t, "estado", v, sizeof v);
	if (!solo_equipos) {
		if (!strcmp(v, "alta")) {
			h_ini(t, "alta", v, sizeof v);
			printf("Falta dar de alta este equipo en la red: abra esta dirección en otro equipo\n"
			       "(el móvil, otro ordenador) con su cuenta de Tailscale, y apruébelo:\n\n  %s\n\n", v);
			return;
		}
		if (!strcmp(v, "error")) {
			h_ini(t, "error", v, sizeof v);
			printf("Tailscale: sin conexión con el servidor de control (%s); se intenta otra vez solo.\n", v);
			return;
		}
		if (strcmp(v, "conectado")) {
			printf("Tailscale: conectando...\n");
			return;
		}
		{
			char nom[160], ip[20], us[100], dp[80];
			h_ini(t, "nombre", nom, sizeof nom);
			h_ini(t, "ip", ip, sizeof ip);
			if (!h_ini(t, "usuario", us, sizeof us))
				us[0] = 0;
			if (!h_ini(t, "derp", dp, sizeof dp))
				dp[0] = 0;
			printf("Este equipo: %s  %s%s%s\n", ip, nom, us[0] ? "  (de " : "", us[0] ? us : "");
			if (us[0])
				printf(")\n");
			if (dp[0])
				printf("Relevo DERP de casa: %s\n", dp);
		}
		printf("\nLos equipos de la red:\n");
	}
	while (t[i]) {
		if (!memcmp(t + i, "equipo=", 7)) {
			char l[300], *c[6];
			int k = 0, j = 0;
			i += 7;
			while (t[i] && t[i] != '\r' && t[i] != '\n' && k < 299)
				l[k++] = t[i++];
			l[k] = 0;
			if (solo_equipos) {
				printf("%s\n", l);
				continue;
			}
			c[0] = l;
			for (k = 0; l[k] && j < 5; k++)
				if (l[k] == '|')
					l[k] = 0, c[++j] = l + k + 1;
			if (j >= 4)
				printf("  %-16s %-24s %-14s %s\n", c[1], c[0], c[2], c[3]);
			continue;
		}
		while (t[i] && t[i] != '\n')
			i++;
		if (t[i])
			i++;
	}
}

static void ayuda64(void)
{
	printf("TAILSCALE: este equipo en su red de Tailscale.\n"
	       "  TAILSCALE                  cómo está y los equipos de la red\n"
	       "  TAILSCALE conectar [URL]   se conecta (URL: otro servidor de control, como Headscale)\n"
	       "  TAILSCALE desconectar      se desconecta\n"
	       "  TAILSCALE olvidar          olvida las claves (la próxima vez, un equipo nuevo)\n"
	       "  TAILSCALE ip               la IP 100.x de este equipo\n"
	       "  TAILSCALE equipos          los equipos de la red, uno por línea\n");
}

int main(int argc, char **argv)
{
	const char *o = argc > 1 ? argv[1] : "";
	char r[100];

	setvbuf(stdout, 0, _IOLBF, 0);
	h_inicia("tailscale");
	h_ruta(carpeta, sizeof carpeta, "TS");
	h_carpeta(carpeta);
	/* (el bucle del servicio mira el túnel y los relevos: hasta 10 ms en el túnel) */
	h_tunel_espera_ms = 10;
	if (!strcmp(o, "--servicio"))
		return servicio();
	if (!strcmp(o, "--arranque"))
		return encendido() ? lanza_servicio(argv[0]) < 0 : 0;
	lee_ajustes();
	if (!strcmp(o, "conectar") || h_empieza(o, "/CONECTAR")) {
		static char t2[12288];
		char v[320];
		int i, k;
		if (geteuid() != 0) {
			printf("TAILSCALE: hace falta ser administrador (ADMIN TAILSCALE conectar).\n");
			return 1;
		}
		/* (--ca ARCHIVO: una autoridad de más para el servidor de control y los
		 * relevos: las pruebas con Headscale; la hereda el servicio) */
		for (i = 2; i + 1 < argc; i++)
			if (!strcmp(argv[i], "--ca")) {
				setenv("HISPA_CA", argv[i + 1], 1);
				argc = i;
				break;
			}
		if (argc > 2)
			h_copia(ts_servidor, argv[2], sizeof ts_servidor);
		for (i = 0; ts_servidor[i]; i++)
			if (ts_servidor[i] >= 'A' && ts_servidor[i] <= 'Z')
				ts_servidor[i] += 32;
		pon_ini(1, ts_servidor, argc > 2 ? 0 : derp_ini());
		if (lanza_servicio(argv[0]) < 0) {
			printf("TAILSCALE: no se puede poner en marcha el servicio.\n");
			return 1;
		}
		printf("Conectando con %s...\n", ts_servidor);
		/* hasta 40 s: la dirección de alta, o que ya está */
		for (k = 0; k < 80 && !h_cortado; k++) {
			h_dormir(h_hz / 2);
			lee_estado(t2, sizeof t2);
			h_ini(t2, "estado", v, sizeof v);
			if (!strcmp(v, "alta") || !strcmp(v, "conectado"))
				break;
		}
		enseña64(0);
		return 0;
	}
	if (!strcmp(o, "desconectar") || h_empieza(o, "/DESCONECTAR")) {
		pon_ini(0, ts_servidor, derp_ini());
		printf("Tailscale: desconectado (en unos segundos).\n");
		return 0;
	}
	if (!strcmp(o, "olvidar") || h_empieza(o, "/OLVIDAR")) {
		if (encendido()) {
			printf("Primero: TAILSCALE desconectar.\n");
			return 1;
		}
		ruta_de(r, "CLAVES.TS");
		unlink(r);
		printf("Claves olvidadas: la próxima vez será un equipo nuevo en la red.\n");
		return 0;
	}
	if (!strcmp(o, "ip") || h_empieza(o, "/IP")) {
		static char t[12288];
		char v[40];
		lee_estado(t, sizeof t);
		if (encendido() && h_ini(t, "ip", v, sizeof v) && v[0]) {
			printf("%s\n", v);
			return 0;
		}
		printf("(sin IP de Tailscale)\n");
		return 1;
	}
	if (!strcmp(o, "equipos")) {
		enseña64(1);
		return 0;
	}
	if (o[0]) {
		ayuda64();
		return o[0] == '-' ? 0 : 1;
	}
	enseña64(0);
	return 0;
}
