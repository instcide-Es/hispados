/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/seguridad/red/wg64.c - Hispa-64, tanda 7: WG, un túnel
 * WireGuard como el de wg-quick (docs/64/HISPA-64.md, sección 37).
 *
 * El de Hispa-Pentium entero (castel/nucleo32/wg/wgmain.c y wg.c, sin
 * tocarlos: se incluye aquí), con la capa de 64 (seguridad/comun: la red con
 * sockets y el túnel con /dev/net/tun) y su orden de 64:
 *
 *   WG                       cómo está (como «wg show»)
 *   WG arriba [ARCHIVO]      lo pone en marcha como servicio (si no se dice,
 *                            /casa/.hispa/WG/WG0.CNF: [Interface] PrivateKey,
 *                            Address, ListenPort; [Peer] PublicKey,
 *                            PresharedKey, Endpoint, AllowedIPs,
 *                            PersistentKeepalive); y queda así al arrancar
 *   WG abajo                 lo quita (en 2 s)
 *   WG llave                 una clave privada nueva y su pública
 *   WG publica CLAVE         la pública de una privada
 *   WG --servicio ARCHIVO    el servicio, aquí mismo (las pruebas; SEGURIDAD)
 *
 * Lo de WG va en /casa/.hispa/WG (o HISPA_DATOS=carpeta): WG.INI
 * (encendido=, archivo=) y ESTADO.TXT. Solo uid 0 (el túnel).
 */
#define principal wg_principal_pentium
#include "../../../../nucleo32/wg/wgmain.c"
#undef principal
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

static void junta_args(int argc, char **argv, int desde)
{
	int i, k = 0;
	h_args[0] = 0;
	for (i = desde; i < argc && k < (int)sizeof h_args - 2; i++)
		k += snprintf(h_args + k, sizeof h_args - k, "%s%s", k ? " " : "", argv[i]);
}

/* el servicio, suelto (sin terminal, en su propia sesión) */
static int lanza_servicio(const char *yo, const char *archivo)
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
		execl(yo, yo, "--servicio", archivo, (char *)0);
		execl("/WG", "/WG", "--servicio", archivo, (char *)0);
		_exit(127);
	}
	return 0;
}

static void ayuda64(void)
{
	printf("WG: un túnel WireGuard (como wg-quick).\n"
	       "  WG                      cómo está\n"
	       "  WG arriba [ARCHIVO]     lo pone en marcha (%s/WG0.CNF si no se dice)\n"
	       "  WG abajo                lo quita\n"
	       "  WG llave                una clave privada nueva y su pública\n"
	       "  WG publica CLAVE        la pública de una privada\n", carpeta);
}

int main(int argc, char **argv)
{
	const char *o = argc > 1 ? argv[1] : "";
	char archivo[160], r[100];

	setvbuf(stdout, 0, _IOLBF, 0);
	h_inicia("wg");
	h_ruta(carpeta, sizeof carpeta, "WG");
	h_carpeta(carpeta);
	if (!strcmp(o, "--servicio") && argc > 2) {
		h_copia(archivo, argv[2], sizeof archivo);
		/* (sin esperar en el túnel: ya espera el UDP, 10 ms) */
		h_tunel_espera_ms = 0;
		{
			/* (WG.INI encendido, por si se arranca a mano) */
			char t[300];
			formatear(t, sizeof t, "encendido=1\narchivo=%s\n", archivo);
			ruta_de(r, "WG.INI");
			h_escribe_archivo(r, t, strlen(t));
		}
		return servicio(archivo);
	}
	if (!strcmp(o, "--arranque")) {
		/* (SEGURIDAD, al arrancar: solo si se dejó en marcha) */
		char t[300];
		int n;
		ruta_de(r, "WG.INI");
		n = h_lee_archivo(r, t, sizeof t - 1);
		if (n <= 0)
			return 0;
		t[n] = 0;
		if (!encendido() || !h_ini(t, "archivo", archivo, sizeof archivo))
			return 0;
		return lanza_servicio(argv[0], archivo) < 0;
	}
	if (!strcmp(o, "arriba") || h_empieza(o, "/ENCENDER")) {
		char t[300];
		if (geteuid() != 0) {
			printf("WG: hace falta ser administrador (ADMIN WG arriba).\n");
			return 1;
		}
		if (argc > 2)
			h_copia(archivo, argv[2], sizeof archivo);
		else
			ruta_de(archivo, "WG0.CNF");
		if (!h_existe(archivo)) {
			printf("WG: no está %s (el archivo de wg-quick: [Interface] y [Peer]).\n", archivo);
			return 1;
		}
		formatear(t, sizeof t, "encendido=1\narchivo=%s\n", archivo);
		ruta_de(r, "WG.INI");
		h_escribe_archivo(r, t, strlen(t));
		if (lanza_servicio(argv[0], archivo) < 0) {
			printf("WG: no se puede poner en marcha el servicio.\n");
			return 1;
		}
		printf("WireGuard en marcha con %s (WG: cómo está).\n", archivo);
		return 0;
	}
	if (!strcmp(o, "abajo") || h_empieza(o, "/APAGAR")) {
		ruta_de(r, "WG.INI");
		h_escribe_archivo(r, "encendido=0\n", 12);
		printf("WireGuard apagado (en unos segundos).\n");
		return 0;
	}
	if (!strcmp(o, "llave"))
		strcpy(h_args, "/LLAVE");
	else if (!strcmp(o, "publica") && argc > 2)
		snprintf(h_args, sizeof h_args, "/PUBLICA %s", argv[2]);
	else if (o[0] && o[0] != '/') {
		ayuda64();
		return o[0] == '-' ? 0 : 1;
	} else
		junta_args(argc, argv, 1);
	return wg_principal_pentium();
}
