/* vigilante.c - el vigilante del bloque PM (PM_WDOG/PM_RSTC/PM_RSTS) y
 * reiniciar la placa. Estaba en placa.c; ahora va aparte porque lo usan el
 * núcleo y el primer eslabón (eslabon.c), que no lleva placa.c.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

/* ---- Reiniciar y parar ----
 * El vigilante del bloque PM: PM_WDOG con la cuenta (en tics de unos 16 µs)
 * y PM_RSTC con «reinicio completo»; los dos llevan la contraseña 0x5A en el
 * octeto alto. Al acabar la cuenta, la placa se reinicia entera (el firmware
 * vuelve a leer la tarjeta). */
#define PM_RSTC    (PERIF_BASE + 0x10001C)
#define PM_RSTS    (PERIF_BASE + 0x100020)
#define PM_WDOG    (PERIF_BASE + 0x100024)
#define PM_CLAVE   0x5A000000u
#define RSTC_CONF  0x30u		/* WRCFG: qué hace el vigilante al acabar */
#define RSTC_ENTERO 0x20u		/* reinicio completo */
#define RSTC_NADA  0x102u		/* lo que deja Linux al pararlo: sin reinicio */
/* PM_RSTS: los bits 0, 2, 4, 6, 8 y 10 son el número de partición de la que
 * arrancará el firmware tras el reinicio (0: la normal; 63, 0x555: quedarse
 * PARADA). K-10: siempre a 0. */
#define RSTS_PARTICION 0x555u
#define WDOG_MAXIMO 0x000FFFFFu		/* 20 bits de tics de 1/65536 s: ~16 s */

u32 vigilante_rsts(void) { return lee32(PM_RSTS) & 0x00FFFFFFu; }

int vigilante_particion_cero(void)
{
	u32 v = lee32(PM_RSTS) & 0x00FFFFFFu;
	if (v & RSTS_PARTICION) {
		escribe32(PM_RSTS, PM_CLAVE | (v & ~RSTS_PARTICION));
		barrera();
	}
	return (lee32(PM_RSTS) & RSTS_PARTICION) == 0;
}

#ifdef VIGILANTE_SIMULADO
/* Solo en los núcleos de QEMU (con las claves de pruebas): QEMU -M raspi3b no
 * cuenta PM_WDOG (reinicia en cuanto se escribe «reinicio completo» en
 * PM_RSTC), así que armar el vigilante de verdad sería reiniciar. Aquí el
 * vigilante no toca el hierro: deja marcas por la PL011 («#VIG arma»…) y
 * pruebas_qemu.py hace de vigilante: si pasan 16 s sin una marca con él
 * armado, reinicia la máquina. La lógica (quién refresca y cuándo) es la
 * misma. placa_reinicia() sí es la de verdad. */
MARCA_NO_PLACA(marca_vigilante_simulado, "vigilante simulado");
static int simulado_armado;
void vigilante_arma(void)
{
	serie_solo_pl011(simulado_armado ? "\n#VIG refresca\n" : "\n#VIG arma\n");
	simulado_armado = 1;
}
int vigilante_para(void)
{
	simulado_armado = 0;
	serie_solo_pl011("\n#VIG para\n");
	return 1;
}
int vigilante_armado_de_verdad(void) { return simulado_armado; }
#else
void vigilante_arma(void)
{
	escribe32(PM_WDOG, PM_CLAVE | WDOG_MAXIMO);
	escribe32(PM_RSTC, PM_CLAVE | (lee32(PM_RSTC) & 0x00FFFFFFu & ~RSTC_CONF) | RSTC_ENTERO);
}

int vigilante_para(void)
{
	escribe32(PM_RSTC, PM_CLAVE | RSTC_NADA);
	barrera();
	return !vigilante_armado_de_verdad();
}

int vigilante_armado_de_verdad(void)
{
	return (lee32(PM_RSTC) & RSTC_CONF) == RSTC_ENTERO;
}
#endif

void placa_reinicia(void)
{
	serie_espera_vacia();
	irq_cierra();
	vigilante_particion_cero();	/* K-10: que arranque de la partición de siempre */
	escribe32(PM_WDOG, PM_CLAVE | 16);
	escribe32(PM_RSTC, PM_CLAVE | (lee32(PM_RSTC) & 0x00FFFFFFu & ~RSTC_CONF) | RSTC_ENTERO);
	for (;;)
		espera_interrupcion();
}

