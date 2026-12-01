/* bt.c - BT, la orden del Bluetooth de Hispa-64 (docs/64/HISPA-64.md,
 * sección 51), como la de Hispa-Pentium: le pide todo al servicio BTD por la
 * llamada 626.
 *   BT                  cómo está, y los aparatos (los emparejados y los vistos)
 *   BT buscar           buscar aparatos (unos 10 segundos)
 *   BT emparejar N      emparejar el número N de la lista (o su dirección)
 *   BT conectar N       conectar uno emparejado
 *   BT olvidar N        olvidar uno emparejado
 *   BT encender | apagar
 *   BT ventana          la ventana Bluetooth (BLUETOOTH)
 * (con «/BUSCAR», «/EMPAREJAR»... también, como en Hispa-Pentium)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include "cliente64.h"

static volatile sig_atomic_t cortado;
static void al_cortar(int s) { cortado = 1; }

static void duerme_ms(long ms)
{
	struct timespec t = { ms / 1000, (ms % 1000) * 1000000L };
	nanosleep(&t, 0);
}

static long ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

/* «buscar» o «/BUSCAR» */
static int es(const char *a, const char *orden)
{
	if (*a == '/' || *a == '-')
		a++;
	return !strcasecmp(a, orden);
}

static int numero(const char *a, unsigned char *dir)
{
	int n = 0, i, k = 0;

	if (strlen(a) >= 17 && a[2] == ':') {
		for (i = 0; i < 6; i++) {
			unsigned v;
			if (sscanf(a + 3 * i, "%2x", &v) != 1)
				return -1;
			dir[5 - i] = (unsigned char)v;
		}
		return 0;
	}
	while (*a >= '0' && *a <= '9')
		n = n * 10 + *a++ - '0', k++;
	if (!k || n < 1 || n > (int)e.n)
		return -1;
	memcpy(dir, e.fila[n - 1].dir, 6);
	return 0;
}

static void lista(void)
{
	unsigned i;
	char t[100];

	printf("Bluetooth: %s", estado_texto());
	if (e.adaptador[0])
		printf(" (%s, %s)", e.adaptador, dir_texto(e.dir));
	printf(e.buscando ? "; buscando...\n" : ".\n");
	if (e.aviso[0])
		printf("  %s\n", e.aviso);
	for (i = 0; i < e.n; i++) {
		como_esta(&e.fila[i], t, sizeof t);
		printf("%2u. %s (%s), %s: %s\n", i + 1, nombre_fila(&e.fila[i]), que_es(&e.fila[i]), dir_texto(e.fila[i].dir), t);
	}
	if (!e.n)
		printf("  (ningún aparato: BT buscar)\n");
	{
		/* lo que lleva el núcleo (la 629) */
		struct bt_nucleo k;
		memset(&k, 0, sizeof k);
		if (bt_sc(SYS_BT_NUCLEO, (long)&k, 0, 0) == 0)
			printf("Núcleo: %llu teclados, %llu ratones y %llu mandos Bluetooth; %llu informes\n", k.teclados, k.ratones, k.mandos, k.informes);
	}
	fflush(stdout);
}

static void mensaje_codigo(void)
{
	switch (e.em) {
	case EM_TECLEAR:
		printf("Escriba %06u en el teclado «%s» y pulse Intro (llevan %u de 6).\n", e.codigo, e.em_nombre, e.tecleados);
		break;
	case EM_PIN:
		printf("Escriba %u en el teclado «%s» y pulse Intro.\n", e.codigo, e.em_nombre);
		break;
	case EM_COMPARAR:
		printf("¿Sale %06u en «%s»? (s/n) ", e.codigo, e.em_nombre);
		break;
	}
	fflush(stdout);
}

static int empareja(const unsigned char *dir)
{
	unsigned r = pide(BO_EMPAREJAR, 0, dir), em = 0xFFFF, tec = 0xFFFF;
	long t0 = ms();

	if (r == 1) {
		printf("Para emparejar hace falta ser administrador (ADMIN BT emparejar ...).\n");
		return 1;
	}
	if (r) {
		lee();
		printf("No se puede emparejar%s%s\n", e.aviso[0] ? ": " : ".", e.aviso);
		return 1;
	}
	printf("Emparejando (ponga el aparato en modo de emparejar)...\n");
	fflush(stdout);
	while (ms() - t0 < 90000 && !cortado) {
		lee();
		if (e.em != em || e.tecleados != tec) {
			em = e.em, tec = e.tecleados;
			if (em == EM_COMPARAR) {
				char l[16] = "";
				mensaje_codigo();
				if (!fgets(l, sizeof l, stdin))
					l[0] = 'n';
				pide(BO_RESPONDER, l[0] == 's' || l[0] == 'S', 0);
				continue;
			}
			mensaje_codigo();
			if (em == EM_BIEN || em == EM_MAL || em == EM_NADA) {
				printf("%s\n", e.aviso);
				return em == EM_BIEN ? 0 : 1;
			}
		}
		duerme_ms(100);
	}
	pide(BO_CANCELAR, 0, 0);
	printf(cortado ? "Cancelado.\n" : "Se ha pasado el tiempo.\n");
	return 1;
}

int main(int argc, char **argv)
{
	unsigned char dir[6];
	unsigned r;
	const char *a = argc > 1 ? argv[1] : "", *b = argc > 2 ? argv[2] : "";

	signal(SIGINT, al_cortar);
	if (es(a, "?") || es(a, "ayuda") || es(a, "-ayuda")) {
		printf("BT: el Bluetooth (teclados, ratones y mandos).\n"
		       "  BT              cómo está, y los aparatos (los emparejados y los vistos)\n"
		       "  BT buscar       buscar aparatos (10 segundos)\n"
		       "  BT emparejar N  emparejar el número N de la lista (o su dirección)\n"
		       "  BT conectar N   conectar uno emparejado\n"
		       "  BT olvidar N    olvidar uno emparejado\n"
		       "  BT encender     BT apagar     BT ventana\n");
		return 0;
	}
	if (es(a, "ventana")) {
		execl("/BLUETOOTH", "BLUETOOTH", (char *)0);
		printf("BT: no está la ventana BLUETOOTH\n");
		return 1;
	}
	if (!lee()) {
		struct bt_nucleo k;
		memset(&k, 0, sizeof k);
		bt_sc(SYS_BT_NUCLEO, (long)&k, 0, 0);
		printf(ocupado ? "Bluetooth: ocupado, poniendo en marcha el adaptador.\n"
		       : k.adaptadores ? "Bluetooth: hay un adaptador, pero el servicio BTD no está en marcha.\n"
		       : "Bluetooth: no hay ningún adaptador Bluetooth (ni el servicio en marcha).\n");
		return 1;
	}
	if (es(a, "buscar")) {
		long t0 = ms();
		pide(BO_BUSCAR, 0, 0);
		printf("Buscando aparatos...\n");
		fflush(stdout);
		duerme_ms(1000);
		while (lee() && e.buscando && ms() - t0 < 20000 && !cortado)
			duerme_ms(500);
		duerme_ms(2000);	/* (los nombres que falten) */
		lee();
		lista();
		return 0;
	}
	if (es(a, "emparejar")) {
		if (numero(b, dir) < 0) {
			printf("¿Cuál? BT emparejar N (el número de la lista de BT o BT buscar)\n");
			return 1;
		}
		return empareja(dir);
	}
	if (es(a, "olvidar") || es(a, "conectar")) {
		int olvida = es(a, "olvidar");
		if (numero(b, dir) < 0) {
			printf("¿Cuál? (el número de la lista de BT)\n");
			return 1;
		}
		r = pide(olvida ? BO_OLVIDAR : BO_CONECTAR, 0, dir);
		printf(r == 1 ? "Para olvidar un aparato hace falta ser administrador.\n" : r ? "No se puede.\n" : olvida ? "Olvidado.\n" : "Conectando...\n");
		return r != 0;
	}
	if (es(a, "encender") || es(a, "apagar")) {
		r = pide(es(a, "encender") ? BO_ENCENDER : BO_APAGAR, 0, 0);
		lee();
		printf("Bluetooth: %s.\n", estado_texto());
		return r != 0;
	}
	if (a[0]) {
		printf("BT: no sé qué es «%s» (BT ayuda)\n", a);
		return 1;
	}
	lista();
	return 0;
}
