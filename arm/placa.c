/* placa.c - lo que se sabe de la placa por el buzón de la GPU: el modelo, la
 * memoria y el firmware (una vez), lo que cambia (temperatura, frecuencia,
 * alimentación; cada segundo), el monitor (el EDID que leyó el firmware y la
 * señal HDMI que eligió), la frecuencia del ARM (subirla a la máxima,
 * vigilando el calor) y el vigilante (PM_RSTC/PM_WDOG) para reiniciar.
 *
 * Las etiquetas del buzón son las de la documentación pública de Raspberry
 * Pi («Mailbox property interface»).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "actualiza.h"

Placa placa;
Vivo vivo;
Monitor monitor;
int frec_modo = FREC_MAXIMA, frec_frenada;

#define RELOJ_ARM   3
#define RELOJ_CORE  4
#define RELOJ_UART  2

u32 placa_pide1(u32 etiqueta, u32 ent)
{
	u32 d[2] = { ent, 0 };
	if (buzon_etiqueta(etiqueta, d, 1, 2) < 2)
		return 0;
	return d[1];
}

void placa_lee(int nivel)
{
	u32 d[2];
	placa.nivel_entrada = nivel;
	placa.rsts = lee32(PERIF_BASE + 0x100020) & 0x00FFFFFFu;	/* PM_RSTS, antes de tocarlo */
	d[0] = 0;
	placa.firmware = buzon_etiqueta(0x00000001, d, 0, 1) >= 1 ? d[0] : 0;
	placa.modelo   = buzon_etiqueta(0x00010001, d, 0, 1) >= 1 ? d[0] : 0;
	placa.revision = buzon_etiqueta(0x00010002, d, 0, 1) >= 1 ? d[0] : 0;
	d[0] = d[1] = 0;
	if (buzon_etiqueta(0x00010004, d, 0, 2) >= 2) { placa.serie_lo = d[0]; placa.serie_hi = d[1]; }
	d[0] = d[1] = 0;
	if (buzon_etiqueta(0x00010005, d, 0, 2) >= 2) { placa.arm_base = d[0]; placa.arm_tam = d[1]; }
	d[0] = d[1] = 0;
	if (buzon_etiqueta(0x00010006, d, 0, 2) >= 2) { placa.gpu_base = d[0]; placa.gpu_tam = d[1]; }
	placa.reloj_core = placa_pide1(0x00030002, RELOJ_CORE);
	placa.reloj_uart = placa_pide1(0x00030002, RELOJ_UART);

	u32 r = placa.revision;
	placa.tipo = -1;
	if (!(r & (1u << 23))) {
		formato(placa.nombre, 64, "Raspberry Pi (código antiguo 0x%x)", r);
		formato(placa.cpu, 24, "BCM2835");
		placa.detalle[0] = 0;
		return;
	}
	static const char *const tipos[] = {
		"A", "B", "A+", "B+", "2 Model B", "Alpha", "Compute Module 1", "?",
		"3 Model B", "Zero", "Compute Module 3", "?", "Zero W", "3 Model B+",
		"3 Model A+", "?", "Compute Module 3+", "4 Model B", "Zero 2 W",
		"400", "Compute Module 4",
	};
	static const char *const fabricas[] = {
		"Sony UK", "Egoman", "Embest", "Sony Japan", "Embest", "Stadium",
	};
	static const char *const cpus[] = { "BCM2835", "BCM2836", "BCM2837", "BCM2711" };
	static const u32 megas[] = { 256, 512, 1024, 2048, 4096, 8192 };
	int t = (int)((r >> 4) & 0xFF), f = (int)((r >> 16) & 15);
	int p = (int)((r >> 12) & 15), m = (int)((r >> 20) & 7);
	placa.tipo = t;
	formato(placa.nombre, 64, "Raspberry Pi %s",
		t < (int)(sizeof tipos / sizeof *tipos) ? tipos[t] : "(tipo nuevo)");
	if (t == 0x0D || t == 0x0E)
		formato(placa.cpu, 24, "BCM2837B0");
	else
		formato(placa.cpu, 24, "%s", p < 4 ? cpus[p] : "?");
	formato(placa.detalle, 96, "rev. 1.%u, %s, %u MiB (código 0x%06x)",
		r & 15, f < 6 ? fabricas[f] : "?", m < 6 ? megas[m] : 0, r);
}

void placa_vivo(void)
{
	vivo.temp = placa_pide1(0x00030006, 0);
	if (!vivo.temp_max)
		vivo.temp_max = placa_pide1(0x0003000A, 0);
	vivo.arm = placa_pide1(0x00030002, RELOJ_ARM);
	vivo.arm_medida = placa_pide1(0x00030047, RELOJ_ARM);
	if (!vivo.arm_max)
		vivo.arm_max = placa_pide1(0x00030004, RELOJ_ARM);
	if (!vivo.arm_min)
		vivo.arm_min = placa_pide1(0x00030007, RELOJ_ARM);
	u32 d[1] = { 0xFFFF };
	vivo.hay_aviso = buzon_etiqueta(0x00030046, d, 1, 1) >= 1;
	vivo.aviso = d[0];
}

void grados(char *b, int n, u32 mili)
{
	if (!mili)
		formato(b, n, "no disponible");
	else
		formato(b, n, "%u,%u °C", mili / 1000, (mili % 1000) / 100);
}

void megahercios(char *b, int n, u32 hz)
{
	if (!hz)
		formato(b, n, "?");
	else
		formato(b, n, "%u MHz", (hz + 500000) / 1000000);
}

/* lo que dice «get throttled» (bits 0-3 ahora, 16-19 desde el encendido) */
const char *alimentacion(u32 *mala)
{
	*mala = 1;
	if (!vivo.hay_aviso) {
		*mala = 0;
		return "no disponible";
	}
	if (vivo.aviso & 1)
		return "¡POCA TENSIÓN AHORA! Fuente de 5 V y 2,5 A";
	if (vivo.aviso & 0x10000)
		return "bien ahora, pero ha habido poca tensión";
	if (vivo.aviso & 0x6)
		return "frenada por el firmware (calor o tensión)";
	if (vivo.aviso & 0x8)
		return "en el límite blando de temperatura";
	if (vivo.aviso & 0x60000)
		return "bien ahora; el firmware la frenó antes";
	*mala = 0;
	return "bien, sin avisos de tensión ni de calor";
}

/* ---- La frecuencia del ARM ----
 * El firmware arranca el ARM a la mínima (600 MHz en la 3B) y, sin el
 * controlador de Linux que la sube cuando hay trabajo, ahí se queda. Aquí se
 * pone la máxima que dice el firmware (1200 MHz en la 3B, 1400 en la 3B+),
 * con «SET_CLOCK_RATE» sin saltarse el «turbo» (el firmware sube también la
 * tensión). Cada segundo se mira la temperatura: a 80 °C se baja a la mínima
 * y por debajo de 70 °C se vuelve a subir. El firmware, además, frena él solo
 * a 85 °C (y con poca tensión). */
static u32 pon_reloj(u32 hz)
{
	u32 d[3] = { RELOJ_ARM, hz, 0 };
	if (!hz || buzon_etiqueta(0x00038002, d, 3, 2) < 2)
		return 0;
	return d[1];
}

/* si el reloj de la GPU cambia con el turbo, la mini-UART cambiaría de
 * velocidad: se rehace su divisor */
static void reajusta_serie(void)
{
	u32 core = placa_pide1(0x00030002, RELOJ_CORE);
	if (core && core != placa.reloj_core) {
		placa.reloj_core = core;
		serie_reajusta(core);
	}
}

void frecuencia_modo(int modo)
{
	if (!vivo.arm_max)
		vivo.arm_max = placa_pide1(0x00030004, RELOJ_ARM);
	if (!vivo.arm_min)
		vivo.arm_min = placa_pide1(0x00030007, RELOJ_ARM);
	frec_modo = modo;
	frec_frenada = 0;
	pon_reloj(modo == FREC_MAXIMA ? vivo.arm_max : vivo.arm_min);
	reajusta_serie();
	vivo.arm = placa_pide1(0x00030002, RELOJ_ARM);
}

void frecuencia_vigila(void)
{
	if (frec_modo != FREC_MAXIMA || !vivo.temp)
		return;
	char t[24], b[128];
	if (!frec_frenada && vivo.temp >= CALOR_FRENA) {
		frec_frenada = 1;
		pon_reloj(vivo.arm_min);
		reajusta_serie();
		grados(t, sizeof t, vivo.temp);
		formato(b, sizeof b, "Aviso: la CPU está a %s; bajo el ARM a la mínima hasta que se enfríe.", t);
		consola_aviso(b);
	} else if (frec_frenada && vivo.temp < CALOR_SUELTA) {
		frec_frenada = 0;
		pon_reloj(vivo.arm_max);
		reajusta_serie();
		grados(t, sizeof t, vivo.temp);
		formato(b, sizeof b, "La CPU ya está a %s: el ARM vuelve a la máxima.", t);
		consola_aviso(b);
	}
}

/* ---- El monitor ----
 * GET_PHYSICAL_SIZE, antes de pedir el framebuffer, da el tamaño de la señal
 * HDMI que eligió el firmware al arrancar (con el EDID del monitor, o con
 * hdmi_group/hdmi_mode de config.txt). GET_EDID_BLOCK da el EDID que leyó: de
 * él sale el nombre y la resolución propia del monitor (la primera
 * «descripción de tiempos», la preferida). La señal HDMI no se puede cambiar
 * desde aquí (solo el firmware al arrancar), así que el framebuffer se pide
 * del tamaño de la señal (si fuera de otro, la GPU lo escalaría y se vería
 * borroso); si no son iguales, la pantalla y la orden «pantalla» dicen qué
 * poner en config.txt. */
void monitor_lee(void)
{
	u32 d[34];
	memset(&monitor, 0, sizeof monitor);
	d[0] = d[1] = 0;
	if (buzon_etiqueta(0x00040003, d, 0, 2) >= 2) {
		monitor.senal_ancho = d[0];
		monitor.senal_alto = d[1];
	}
	memset(d, 0, sizeof d);
	d[0] = 0;				/* el bloque 0 del EDID */
	if (buzon_etiqueta(0x00030020, d, 1, 34) >= 34 && d[1] == 0) {
		const u8 *e = (const u8 *)&d[2];
		static const u8 cab[8] = { 0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0 };
		int bien = 1;
		u8 suma = 0;
		for (int i = 0; i < 8; i++)
			if (e[i] != cab[i])
				bien = 0;
		for (int i = 0; i < 128; i++)
			suma = (u8)(suma + e[i]);
		if (bien && suma == 0) {
			monitor.hay_edid = 1;
			u32 fab = ((u32)e[8] << 8) | e[9];
			monitor.fabricante[0] = (char)('A' - 1 + ((fab >> 10) & 31));
			monitor.fabricante[1] = (char)('A' - 1 + ((fab >> 5) & 31));
			monitor.fabricante[2] = (char)('A' - 1 + (fab & 31));
			for (int k = 0; k < 4; k++) {
				const u8 *b = e + 54 + 18 * k;
				if (b[0] || b[1]) {		/* tiempos */
					if (monitor.ancho)
						continue;	/* solo el primero */
					u32 reloj = ((u32)b[1] << 8 | b[0]) * 10000u;
					u32 ha = b[2] | ((u32)(b[4] & 0xF0) << 4);
					u32 hb = b[3] | ((u32)(b[4] & 0x0F) << 8);
					u32 va = b[5] | ((u32)(b[7] & 0xF0) << 4);
					u32 vb = b[6] | ((u32)(b[7] & 0x0F) << 8);
					monitor.ancho = ha;
					monitor.alto = va;
					if ((ha + hb) && (va + vb))
						monitor.hz = (u32)(((u64)reloj + (ha + hb) * (va + vb) / 2) /
								   ((u64)(ha + hb) * (va + vb)));
				} else if (b[3] == 0xFC) {	/* el nombre */
					int j = 0;
					for (int i = 5; i < 18 && b[i] != 0x0A && j < 15; i++)
						monitor.nombre[j++] = (b[i] >= 0x20 && b[i] < 0x7F) ? (char)b[i] : '?';
					while (j > 0 && monitor.nombre[j - 1] == ' ')
						j--;
					monitor.nombre[j] = 0;
				}
			}
		}
	}

	int senal = monitor.senal_ancho >= 320 && monitor.senal_alto >= 200 &&
		    monitor.senal_ancho <= 4096 && monitor.senal_alto <= 2160;
	int nativa = monitor.ancho >= 320 && monitor.alto >= 200 &&
		     monitor.ancho <= 4096 && monitor.alto <= 2160;
	if (senal) {
		monitor.fb_ancho = monitor.senal_ancho;
		monitor.fb_alto = monitor.senal_alto;
		monitor.origen = "la señal HDMI";
		if (nativa && (monitor.ancho != monitor.senal_ancho ||
			       monitor.alto != monitor.senal_alto))
			monitor.distinta = 1;
		else if (nativa)
			monitor.origen = "la del monitor";
	} else if (nativa) {
		monitor.fb_ancho = monitor.ancho;
		monitor.fb_alto = monitor.alto;
		monitor.origen = "la del monitor (EDID)";
	} else {
		monitor.fb_ancho = 640;		/* la que entiende cualquier monitor */
		monitor.fb_alto = 480;
		monitor.origen = "segura: no se sabe la del monitor";
	}
}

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

/* La Pi 3 no se puede apagar sola (no tiene con qué cortar la corriente):
 * se baja el ARM a la mínima, se apaga el LED, se paran las interrupciones y
 * el núcleo se queda dormido (wfi) hasta que se desenchufe. */
void placa_para(void)
{
	actualiza_antes_de_parar();	/* K-10: con el vigilante armado, la placa se volvería a encender */
	frecuencia_modo(FREC_MINIMA);
	led_modo(LED_APAGADO);
	serie_espera_vacia();
	irq_cierra();
	reloj_para();
	for (;;)
		espera_interrupcion();
}
