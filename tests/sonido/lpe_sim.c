/* lpe_sim.c - (SONIDO-BT) las pruebas, en el equipo de compilación, del
 * sonido de las tabletas Bay Trail de SONIDO.BIN (castel/nucleo32/sonido/
 * lpe.c y rt5640.c, compilados con -DLPE_SIM): un LPE de mentira (su SHIM,
 * sus SSP con su cola de 16 entradas que se vacía al ritmo de su reloj y su
 * divisor M/N, y su DMA DesignWare con lista enlazada, recarga automática o
 * ninguna de las dos), el PMC, las patillas, un reloj y un RT5640 de mentira
 * por I2C. No es el equipo de verdad (eso no hay emulador que lo tenga): es
 * lo que dicen los registros, para probar la lógica del controlador: lo que
 * mide, lo que decide y lo que le deja puesto al códec.
 *
 *   lpe_sim ESCENARIO   (castel/pruebas_sonidobt.sh): acer, lento, ram,
 *                       alreves, sindma, sincodec, otrocodec, sinreloj, prueba, jack, patillas, transferencias, registros
 * (SONIDO-3) y los del equipo que no contesta, para que el sonido no pueda
 * parar el equipo: ff (todos los registros leen FFh), ceros (leen 0 y no
 * guardan lo escrito: lo que da QEMU), despacio (el divisor de 19,2 MHz deja
 * el SSP mil veces más lento), sefrena (el SSP corre al medirlo y se frena al
 * pitar), i2cmuere (el códec deja de contestar a medias y cada transferencia
 * tarda 300 ms), clava N (el equipo se queda clavado en el paso N de la caja
 * negra: sale con 77) y, después, otravez (el arranque siguiente: ese paso
 * no se hace). Los archivos (SONIDO.PAS, SONIDO.LOG, SONIDO.CLV), en la
 * carpeta de LPE_SIM_DIR. Se mide lo más que están tapadas las
 * interrupciones (menos de 10 ms: un tic) y lo que tarda todo.
 * (CHROMEBOOK-SONIDO) y un MAX98090 de mentira (el códec del Dell Chromebook
 * 11 «Candy», max98090.c), por el SSP2 y con el firmware SOF: los escenarios
 * «candy...» (más abajo).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>

#include "lpe_sim.h"

/* ---- el escenario ---- */
static u32 reloj_base = 25000000;	/* el del SSP: 25 o 19,2 MHz */
static int por_trama;			/* cada entrada de la cola, una trama */
static int con_lista = 1, con_recarga = 1;	/* lo que sabe hacer su DMA */
static int con_dram = 1, con_ram = 1;
static int recarga_espera;		/* (SONIDO-5) como el Acer: tras cada vuelta, la recarga espera a que se borre el aviso de fin de trozo */
static int esperando_borrado;
static int revive = 1;			/* (SONIDO-6) qué lo vuelve a mover: 1 borrar el aviso; 2 escribir «en marcha» otra vez; 4 solo parar y arrancar */
static int hs_alreves;			/* la transmisión, con el número de la recepción */
static int en_transferencias;		/* el largo de los trozos del DMA, en transferencias (no en octetos) */
static int empieza_por_registros;	/* con lista, el primer trozo es el de los registros (no el primero de la lista) */
static int codec_esta = 1;
static u16 codec_id = 0x6231;
static int ssp_del_codec = 0;		/* a qué SSP está cableado el códec */
static int jack_bit = 1;

/* (SONIDO-3) el equipo que no contesta */
static int todo_ff, todo_ceros;	/* los registros leen FFh, o 0 (y no guardan lo escrito) */
static int divisor_lento;		/* con el divisor 4/25, el SSP va mil veces más despacio */
static int se_frena;			/* el SSP corre hasta que han salido tantas entradas a mano; luego, mil veces más despacio */
static int i2c_muere = -1;		/* a las tantas transferencias, el códec ya no contesta (y cada una tarda 300 ms) */
static int ficha_sim;
static int cr_sim;			/* (SONIDO-4) ACPI da 5 interrupciones (Bay Trail-CR) */			/* la ficha dice «de mentira» (hay, bit 2): vale lpe_clava */

/* ---- el reloj ---- */
static double ahora;			/* microsegundos */
static void avanza(double us);
u64 sim_us(void) { avanza(0.2); return (u64)ahora; }
void sim_espera_us(u32 us) { avanza(us); }
/* (SONIDO-3) las interrupciones tapadas: lo más que lo están de una vez */
static double tapado_desde = -1, tapado_max;
static int tapadas;
void sim_tapa(int si)
{
	if (si)
		tapado_desde = ahora;
	else if (tapado_desde >= 0) {
		if (ahora - tapado_desde > tapado_max)
			tapado_max = ahora - tapado_desde;
		tapado_desde = -1;
		tapadas++;
	}
}
u64 sim_ciclos(void) { avanza(0.02); return (u64)(ahora * 1333.0); }	/* un procesador de 1,33 GHz */

/* los archivos de la unidad del sistema, en la carpeta de LPE_SIM_DIR */
int sim_archivo(const char *nombre, char *d, u32 n, int escribir)
{
	const char *c = getenv("LPE_SIM_DIR");
	char r[512];
	FILE *f;
	int k;

	avanza(escribir ? 30000 : 5000);	/* (lo que tarda una memoria USB) */
	if (!c)
		return escribir ? 0 : -1;
	snprintf(r, sizeof r, "%s/%s", c, nombre);
	f = fopen(r, escribir ? "wb" : "rb");
	if (!f)
		return -1;
	if (escribir)
		k = fwrite(d, 1, n, f) == n ? 0 : -1;
	else
		k = (int)fread(d, 1, n, f);
	fclose(f);
	return k;
}

void sim_clavado(void)
{
	printf("CLAVADO (a propósito, por lpe_clava)\n");
	fflush(stdout);
	exit(77);
}

/* (SONIDO-SOF) el firmware SOF: el servicio lo busca en \HISPA\FIRMWARE y, sin cuentas de usuario, también en X:\FIRMWARE y \FIRMWARE;
 * aquí está en una sola carpeta (SOF-BYT.RI en LPE_SIM_DIR): \HISPA\FIRMWARE, o la memoria USB (X:\FIRMWARE) en «sofusb» y «sofcuentas» */
static const char *fw_carpeta = "C:\\HISPA\\FIRMWARE\\";	/* (vuelta del 10/12/2026: con la letra de la unidad del sistema) */
static int hay_cuentas;
int sim_archivo_ruta(const char *ruta, void *d, u32 cabe)
{
	size_t n = strlen(fw_carpeta);

	if (strncmp(ruta, fw_carpeta, n))
		return -1;
	return sim_archivo(ruta + n, d, cabe, 0);
}
int sim_hay_cuentas(void) { return hay_cuentas; }
/* (vuelta del 10/12/2026, 2.ª) la unidad del sistema (SC_INFO_UNIDAD): «C», o ninguna en «sofsinunidad» */
static char unidad_sistema = 'C';
char sim_unidad_sistema(void) { return unidad_sistema; }
/* (auditoría 10/12/2026, C1) la suma del fichero: la SHA-256 de verdad de SONIDO.BIN (hispac/cripto.c) */
void sha256(const void *d, u32 n, u8 r[32]);
void lpe_sha256(const void *d, u32 n, u8 r[32]) { sha256(d, n, r); }

/* ---- la memoria ---- */
static u8 dram[ANILLO], dram_l[4096], ram[ANILLO], ram_l[4096];
#define DIR_DRAM 0xFF300000u
#define DIR_DRAM_L 0xFF310000u
#define DIR_RAM 0x01230000u
#define DIR_RAM_L 0x01250000u

/* (SONIDO-SOF) la memoria del equipo, por su dirección física (lo que ve el DMA del DSP) */
u8 *sim_ram_en(u32 dir, u32 n)
{
	if (dir >= DIR_RAM && dir - DIR_RAM <= ANILLO - n && n <= ANILLO)
		return ram + (dir - DIR_RAM);
	if (dir >= DIR_RAM_L && dir - DIR_RAM_L <= 4096 - n && n <= 4096)
		return ram_l + (dir - DIR_RAM_L);
	return 0;
}

u8 *sim_memoria(int cual, u32 *dir)
{
	switch (cual) {
	case 0: *dir = DIR_DRAM; return con_dram ? dram : 0;
	case 1: *dir = DIR_DRAM_L; return con_dram ? dram_l : 0;
	case 2: *dir = DIR_RAM; return con_ram ? ram : 0;
	default: *dir = DIR_RAM_L; return con_ram ? ram_l : 0;
	}
}

static u32 lee_dma32(u32 dir)
{
	u32 v = 0;

	if (dir >= DIR_DRAM_L && dir + 4 <= DIR_DRAM_L + 4096)
		memcpy(&v, dram_l + (dir - DIR_DRAM_L), 4);
	else if (dir >= DIR_RAM_L && dir + 4 <= DIR_RAM_L + 4096)
		memcpy(&v, ram_l + (dir - DIR_RAM_L), 4);
	return v;
}

/* ---- los registros ---- */
enum { Z_SHIM, Z_SSP, Z_DMA, Z_CFG, Z_PMC, Z_SCORE, Z_SUS, N_ZONAS };
static u32 shim[64], ssp[3][0x80 / 4], dmac[0x420 / 4], cfg[64], score[0x1000 / 4], sus[0x1000 / 4];
static u32 pmc[64];
static double cola[3];			/* las entradas que tiene la cola de cada SSP */
static u32 escritas[3];		/* las que se han escrito a mano */
static double sonado[3];		/* tramas que han salido por cada SSP */
static u32 sar_ini, bloque_ini, bloque_n;	/* el trozo que lleva el DMA */
static double sar_f;
static u32 largo_trozo(void)
{
	u32 n = dmac[0x1C / 4] & 0x1FFFF;

	return en_transferencias ? n * (((dmac[0x18 / 4] >> 4) & 7) == 2 ? 4 : 2) : n;
}
static int mal;				/* cosas mal hechas vistas por el modelo */

static double ritmo_ssp(int p)		/* entradas por segundo que se lleva */
{
	u32 h = shim[(0xEC + p * 8) / 4], l = shim[(0xE8 + p * 8) / 4];
	double bclk;

	if (!(ssp[p][0] & 0x80) || !(ssp[p][0x70 / 4] & 0x200) || !reloj_base)
		return 0;
	if (!(h & 0x40000000) || (h & 0x80000000) || !(l & 0xFFFFF))
		bclk = reloj_base;
	else
		bclk = (double)reloj_base * (h & 0xFFFFF) / (l & 0xFFFFF);
	if (divisor_lento && (h & 0xFFFFF) == 4 && (l & 0xFFFFF) == 25)
		bclk /= 1000;
	if (se_frena && escritas[p] > (u32)se_frena)
		bclk /= 1000;
	return bclk / 64 * (por_trama ? 1 : 2);
}

static int dma_sirve(int p)		/* ¿alimenta el DMA la cola del SSP p? */
{
	u32 hs = (dmac[0x44 / 4] >> 4) & 0xF, bueno = p * 2 + 1;

	if (hs_alreves)
		bueno = p * 2;
	if (esperando_borrado)
		return 0;
	return (dmac[0x398 / 4] & 1) && (dmac[0x3A0 / 4] & 1) && (ssp[p][1] & 0x200000) && hs == bueno &&
	       dmac[0x08 / 4] == 0xFF2A0010u + p * 0x1000 && !(dmac[0x40 / 4] & 0x100);
}

static void avanza(double us)
{
	int p;

	ahora += us;
	for (p = 0; p < 3; p++) {
		double r = ritmo_ssp(p), n = r * us / 1e6;

		if (r == 0)
			continue;
		if (dma_sirve(p)) {
			/* el DMA repone lo que sale: la lectura avanza */
			u32 ancho = ((dmac[0x18 / 4] >> 4) & 7) == 2 ? 4 : 2;
			double octetos = n * ancho;

			if ((ancho == 4) != (por_trama != 0))
				mal++;		/* el ancho no es el de la cola */
			sonado[p] += n / (por_trama ? 1 : 2);
			while (octetos > 0 && (dmac[0x3A0 / 4] & 1)) {
				double queda = bloque_ini + bloque_n - sar_f;

				if (octetos < queda) {
					sar_f += octetos;
					break;
				}
				octetos -= queda;
				/* fin del trozo: el siguiente de la lista, la recarga, o se para */
				if ((dmac[0x18 / 4] & 0x18000000) && dmac[0x10 / 4] && con_lista) {
					u32 l = dmac[0x10 / 4];

					dmac[0x00 / 4] = lee_dma32(l);
					dmac[0x08 / 4] = lee_dma32(l + 4);
					dmac[0x10 / 4] = lee_dma32(l + 8);
					dmac[0x18 / 4] = lee_dma32(l + 12);
					dmac[0x1C / 4] = lee_dma32(l + 16);
					bloque_ini = dmac[0];
					bloque_n = largo_trozo();
					sar_f = bloque_ini;
					if (!bloque_n)
						dmac[0x3A0 / 4] &= ~1u;
				} else if ((dmac[0x40 / 4] & 0x40000000) && con_recarga && !(dmac[0x18 / 4] & 0x18000000)) {
					sar_f = bloque_ini = sar_ini;
					if (recarga_espera) {
						esperando_borrado = 1;
						dmac[0] = (u32)sar_f;
						break;
					}
				}
				else
					dmac[0x3A0 / 4] &= ~1u;
			}
			dmac[0] = (u32)sar_f;
			cola[p] = 8;
		} else {
			if (cola[p] > 0)
				sonado[p] += (n < cola[p] ? n : cola[p]) / (por_trama ? 1 : 2);
			cola[p] -= n;
			if (cola[p] <= 0) {
				cola[p] = 0;
				ssp[p][2] |= 0x200000;	/* TUR */
			}
		}
	}
}

u32 sim_lee(int z, u32 off)
{
	avanza(0.3);
	if (todo_ff)
		return 0xFFFFFFFF;
	if (todo_ceros)
		return 0;
	switch (z) {
	case Z_SHIM: return shim[(off & 0xFF) / 4];
	case Z_SSP: {
		int p = off >> 12;
		u32 r = off & 0xFFF;

		if (r == 0x08)
			return (ssp[p][2] & ~0x4u) | (cola[p] < 16 ? 4 : 0);
		if (r == 0x68)
			return (u32)cola[p];
		return r < 0x80 ? ssp[p][r / 4] : 0;
	}
	case Z_DMA: return off < 0x420 ? dmac[off / 4] : 0;
	case Z_CFG: return cfg[(off & 0xFF) / 4];
	case Z_PMC: return pmc[(off & 0xFF) / 4];
	case Z_SCORE: return score[(off & 0xFFF) / 4];
	default: return sus[(off & 0xFFF) / 4];
	}
}

void sim_escribe(int z, u32 off, u32 v)
{
	avanza(0.3);
	if (todo_ff || todo_ceros)
		return;
	switch (z) {
	case Z_SHIM: shim[(off & 0xFF) / 4] = v; break;
	case Z_SSP: {
		int p = off >> 12;
		u32 r = off & 0xFFF;

		if (r == 0x10) {
			if (cola[p] >= 16)
				mal++;		/* escribir con la cola llena */
			else
				cola[p] += 1, escritas[p]++;
		} else if (r == 0x08)
			ssp[p][2] &= ~(v & 0x00AC0080);
		else if (r < 0x80) {
			if (r == 0 && !(v & 0x80))
				cola[p] = 0;
			ssp[p][r / 4] = v;
		}
		break;
	}
	case Z_DMA:
		if (off == 0x340) {
			if (revive == 1)
				esperando_borrado = 0;	/* el aviso de fin de trozo, borrado */
			break;
		}
		if (off == 0x3A0) {
			if (!(v & 1))
				esperando_borrado = 0;
			else if (revive == 2 && (dmac[0x3A0 / 4] & 1))
				esperando_borrado = 0;
			u32 que = (v >> 8) & 0xFF;

			if ((que & 1) && (v & 1) && !(dmac[0x3A0 / 4] & 1)) {
				/* (con lista enlazada, el DesignWare toma el primer trozo de la lista) */
				if ((dmac[0x18 / 4] & 0x18000000) && dmac[0x10 / 4] && con_lista && !empieza_por_registros) {
					u32 l = dmac[0x10 / 4];

					dmac[0x00 / 4] = lee_dma32(l);
					dmac[0x08 / 4] = lee_dma32(l + 4);
					dmac[0x10 / 4] = lee_dma32(l + 8);
					dmac[0x18 / 4] = lee_dma32(l + 12);
					dmac[0x1C / 4] = lee_dma32(l + 16);
				}
				sar_ini = bloque_ini = dmac[0];
				sar_f = sar_ini;
				bloque_n = largo_trozo();
				if (!(dmac[0x398 / 4] & 1) || !bloque_n)
					mal++;
			}
			dmac[0x3A0 / 4] = (dmac[0x3A0 / 4] & ~que) | (v & que);
		} else if (off == 0x40) {
			dmac[0x40 / 4] = v | 0x200;	/* (su cola, vacía) */
		} else if (off < 0x420)
			dmac[off / 4] = v;
		break;
	case Z_CFG: cfg[(off & 0xFF) / 4] = v; break;
	case Z_PMC: pmc[(off & 0xFF) / 4] = v; break;
	case Z_SCORE: score[(off & 0xFFF) / 4] = v; break;
	default: sus[(off & 0xFFF) / 4] = v; break;
	}
}

/* ---- el códec ---- */
static u16 rt[256], pr[256];
static int rt_escrituras;

static int i2c_n, i2c_fallidas;

/* ---- (CHROMEBOOK-SONIDO) un MAX98090 de mentira (el del Dell Chromebook 11
 * «Candy»), según su hoja de datos: registros de un octeto con la dirección
 * que avanza sola; el reinicio (00h, bit 7) con los valores de fábrica; lo
 * que solo se puede cambiar apagado (tabla 90: si se cambia encendido,
 * «mal»); el estado que se borra al leerlo, con ULK (su PLL sin enganchar)
 * si no le llega la trama por su SSP o su reloj no es el que dice 1Bh; y el
 * jack por su patilla JACKSNS (02h) ---- */
static int codec_max;			/* el códec es un MAX98090 */
static const char *max_hid = "193C9890";	/* lo que dice ACPI de él */
static u8 mx[256];
static int mx_escrituras, mx_reinicios, mx_mal;
static int max_jack_v = 3;		/* lo que ve por JACKSNS: 3 nada, 0 auriculares, 1 con micrófono */
static int max_reloj_pmc;		/* de qué PLT_CLK le llega el MCLK */
extern u32 dsp_i2s[8];
int dsp_sonando(void);

static void mx_fabrica(void)
{
	memset(mx, 0, sizeof mx);
	mx[0x03] = 0x04, mx[0x26] = 0x80, mx[0x2C] = mx[0x2D] = 0x1A, mx[0x31] = mx[0x32] = 0x2C, mx[0x44] = 0x06, mx[0xFF] = 0x43;
}

/* su PCLK (lo que dice 1Bh con el MCLK que de verdad le llega), en Hz; 0 si no le llega reloj */
static u32 mx_pclk(void)
{
	u32 c = pmc[0x60 / 4 + max_reloj_pmc], hz = (c & 4) ? 19200000 : 25000000;
	int d = (mx[0x1B] >> 4) & 3;

	if ((c & 3) != 1 || !d)
		return 0;
	return hz / (d == 1 ? 1 : d == 2 ? 2 : 4);
}

/* ¿está su PLL enganchado? Hace falta: encendido, PCLK entre 10 y 20 MHz y al menos 256 veces 48 kHz, y la trama por el SSP al que está cableado */
static int mx_enganchado(void)
{
	u32 p = mx_pclk();

	return (mx[0x45] & 0x80) && p >= 10000000 && p <= 20000000 && p / 48000 >= 256 && dsp_sonando() && (int)dsp_i2s[7] == ssp_del_codec;
}

/* ¿suena por los altavoces (1) o por los auriculares (0)? Todo lo que hace falta según la hoja de datos */
static int mx_suena(int altavoces)
{
	int comun = mx_enganchado() && !(mx[0x21] & 0x80) && (mx[0x22] & 0x3F) == 0x04 && !(mx[0x23] & 1) && (mx[0x25] & 1) && !(mx[0x27] & 0x80) && (mx[0x3F] & 3) == 3;

	if (altavoces)
		return comun && (mx[0x3F] & 0x30) == 0x30 && (mx[0x2E] & 1) && (mx[0x2F] & 2) && !(mx[0x31] & 0x80) && !(mx[0x32] & 0x80);
	return comun && (mx[0x3F] & 0xC0) == 0xC0 && !(mx[0x2B] & 0x30) && !(mx[0x2C] & 0x80) && !(mx[0x2D] & 0x80);
}

static void mx_escribe(u8 reg, u8 v)
{
	int encendido = mx[0x45] & 0x80;

	mx_escrituras++;
	if (reg == 0x00) {
		if (v & 0x80) {
			mx_fabrica();
			mx_reinicios++;
		}
		return;
	}
	if (reg <= 0x02 || reg == 0xFF)
		return;			/* (solo de lectura) */
	/* (tabla 90) con el códec encendido no se cambian: los relojes y la interfaz, la polarización, el DSP ni los DAC */
	if (encendido && v != mx[reg] && ((reg >= 0x04 && reg <= 0x0B) || (reg >= 0x1B && reg <= 0x26) || (reg >= 0x42 && reg <= 0x44) || (reg >= 0x33 && reg <= 0x35) || reg == 0x41)) {
		printf("MAX98090 de mentira: MAL: el registro %02Xh se cambia con el códec encendido\n", reg);
		mx_mal++;
	}
	if (encendido && reg == 0x3F && ((v ^ mx[reg]) & 3)) {
		printf("MAX98090 de mentira: MAL: los DAC (3Fh) se cambian con el códec encendido\n");
		mx_mal++;
	}
	mx[reg] = v;
}

static u8 mx_lee(u8 reg)
{
	u8 v = mx[reg];

	if (reg == 0x01) {
		/* (se borra al leerlo; ULK sigue puesto mientras no esté enganchado) */
		v |= (mx[0x45] & 0x80) && (mx[0x3F] & 3) && !mx_enganchado() ? 0x20 : 0;
		mx[0x01] = 0;
	} else if (reg == 0x02)
		v = (mx[0x3D] & 0x80) ? (u8)(max_jack_v << 1) : 0;
	else if (reg == 0xFF)
		v = 0x43;
	else if (reg > 0xE7)
		v = 0;
	return v;
}

int sim_i2c(const u8 *w, int nw, u8 *r, int nr)
{
	avanza(120);
	if (!codec_esta)
		return 1;		/* nadie en esa dirección */
	if (i2c_muere >= 0 && ++i2c_n > i2c_muere) {
		/* (el códec ha dejado de contestar: la transferencia no acaba, y el núcleo tarda en dejarla) */
		avanza(300000);
		i2c_fallidas++;
		return 5;
	}
	if (codec_max) {
		int k;

		if (nw < 1) {
			mal++;
			return 4;
		}
		for (k = 1; k < nw; k++)
			mx_escribe((u8)(w[0] + k - 1), w[k]);
		for (k = 0; k < nr; k++)
			r[k] = mx_lee((u8)(w[0] + k > 0xFF ? 0xFF : w[0] + k));
		return 0;
	}
	if (nw == 1 && nr == 2) {
		u16 v = rt[w[0]];

		if (w[0] == 0x6C)
			v = pr[rt[0x6A] & 0xFF];
		if (w[0] == 0xBF)
			v = (u16)((v & ~0x10) | (jack_bit ? 0x10 : 0));
		r[0] = (u8)(v >> 8);
		r[1] = (u8)v;
		return 0;
	}
	if (nw == 3 && nr == 0) {
		u16 v = (u16)(w[1] << 8 | w[2]);

		rt_escrituras++;
		if (w[0] == 0x00) {		/* reinicio: los de fábrica */
			memset(rt, 0, sizeof rt);
			rt[0x00] = 0x0004;	/* (los bits 2-1: 2, un RT5640) */
			rt[0xFE] = 0x10EC, rt[0xFF] = codec_id;
			rt[0x01] = rt[0x02] = rt[0x03] = 0xC8C8, rt[0x19] = rt[0x1A] = 0xAFAF, rt[0x29] = 0x8080, rt[0x2A] = rt[0x2B] = 0x5454;
			rt[0x2C] = 0xAA00, rt[0x2E] = 0xA000, rt[0x45] = 0xE000, rt[0x46] = rt[0x47] = 0x003E, rt[0x48] = 0xF800, rt[0x49] = 0x3800;
			rt[0x4A] = 0x0004, rt[0x4F] = rt[0x52] = 0x01FF, rt[0x53] = 0xF000, rt[0x63] = 0x00C0, rt[0x70] = rt[0x71] = 0x8000;
			rt[0x73] = 0x1114, rt[0x74] = 0x0C00, rt[0x85] = 0x0008, rt[0x8D] = 0xA000, rt[0x8E] = 0x0004, rt[0x8F] = 0x1100;
			rt[0x90] = 0x0646, rt[0x91] = 0x0C00, rt[0x93] = 0x3000, rt[0xC0] = 0x0400;
		} else if (w[0] == 0x6C)
			pr[rt[0x6A] & 0xFF] = v;
		else if (w[0] != 0xFE && w[0] != 0xFF)
			rt[w[0]] = v;
		return 0;
	}
	mal++;
	return 4;
}

/* ---- lo demás que pide lpe.c ---- */
struct estado_sonido estado;
int estado_cambiado;
char ini_texto[2048];
u8 *anillo;
u32 anillo_fis;
u32 hz_salida;
static int callado_;

int vformatear(char *d, int cabe, const char *p, __builtin_va_list va) { int n = vsnprintf(d, cabe, p, va); return n < cabe ? n : cabe - 1; }
int formatear(char *d, int cabe, const char *p, ...)
{
	va_list va;
	int n;

	va_start(va, p);
	n = vformatear(d, cabe, p, va);
	va_end(va);
	return n;
}
void h_apunta(const char *f, ...) { (void)f; }
u32 divide64(u64 n, u32 d) { return (u32)(n / d); }
int h_ini(const char *t, const char *clave, char *valor, int cabe)
{
	const char *p = strstr(t, clave);
	int i = 0;

	if (!p || p[strlen(clave)] != '=')
		return 0;
	for (p += strlen(clave) + 1; *p >= ' ' && i + 1 < cabe; p++)
		valor[i++] = *p;
	valor[i] = 0;
	return 1;
}
void sim_registro(const char *t) { printf("%s\n", t); }

int sim_ficha(struct lpe_ficha *f)
{
	memset(f, 0, sizeof *f);
	f->version = 1;
	f->hay = ficha_sim ? 7 : 3;
	f->base0 = 0x90A00000, f->base1 = 0x9094B000;
	/* (SONIDO-4) como el Acer de verdad (06/12): 6 interrupciones, no las 5 de «Bay Trail-CR» */
	f->n_irq = cr_sim ? 5 : 6, f->irq0 = 29, f->cr = cr_sim;
	f->i2c_uid = 2, f->esclavo = 0x1C, f->hz = 400000;
	f->pad_int = 0xFED0E258, f->am_n = 2, f->am_pad[0] = 0xFED0E208, f->am_pad[1] = 0xFED0E158;
	f->pmc = 0xFED03000;
	strcpy(f->hid_lpe, "80860F28");
	strcpy(f->hid_codec, "10EC5640");
	if (codec_max) {
		/* (CHROMEBOOK-SONIDO) el Dell Chromebook 11 «Candy»: el MAX98090 en 10h de la I2C2; ACPI no da la patilla de su
		 * interrupción (es la IRQ 67) y sí dos patillas de GPSCORE (las del jack) */
		f->esclavo = 0x10, f->irq0 = 24;
		f->pad_int = 0, f->am_n = 2, f->am_pad[0] = 0xFED0C288, f->am_pad[1] = 0xFED0C548;
		strcpy(f->hid_codec, max_hid);
	}
	return 1;
}

static int fallos;
static void mira(int bien, const char *que)
{
	printf("prueba: %s: %s\n", bien ? "BIEN" : "MAL", que);
	if (!bien)
		fallos++;
}

/* el servicio, pasando cada 10 ms (cada_vez) mientras suena */
static void pasa(struct tarjeta *t, u32 us)
{
	for (; us >= 10000; us -= 10000) {
		sim_espera_us(10000);
		t->cada_vez();
	}
}

/* ---- (SONIDO-SOF) los escenarios con el firmware SOF en el DSP de mentira (dsp_sim.c) ----
 *   sof       el Acer con su firmware: carga, «listo», la tubería, el I2S, el flujo y la posición
 *   sofreal   lo mismo con el fichero de verdad (SOF_RI=ruta de sof-byt.ri): su manifiesto y sus bloques
 *   sofcae    el firmware se cae a los 0,7 s de sonar: se carga otra vez y sigue
 *   sofmuere  se cae siempre: a la tercera se deja, y se dice
 *   sofquieto deja de leer el anillo: se ve y se carga otra vez
 *   sofno     no dice «listo» nunca: no va (y por qué), con el DSP parado otra vez
 *   sofi2s    dice que no a la configuración del I2S: no va
 *   sofroto   el fichero no vale (sin la marca): como si no estuviera (el camino sin firmware)
 *   sofsin    «lpe_sof=0» en SONIDO.INI: el camino sin firmware aunque esté el fichero
 * (auditoría 10/12/2026, C1: el firmware corre en un DSP con DMA a toda la memoria)
 *   sofsuma    un fichero bien hecho pero que NO es el conocido (otra suma SHA-256): no se carga, y se dice
 *   sofcuentas con cuentas de usuario y el fichero (bueno) solo en la memoria USB (X:\FIRMWARE): ni se mira
 *   sofusb     sin cuentas (la memoria de prueba) y el fichero en X:\FIRMWARE: se carga, como siempre
 *   sofsis     con cuentas y el fichero en \HISPA\FIRMWARE: se carga
 *   sofcaja    (C3) el buzón de flujos del fichero, de 16 octetos (no cabe una posición): no va, y se dice
 *   sofvuelta  (C2) el manifiesto dice que su primer elemento está «en» FFFFFFF9h: no se lee fuera del fichero; los buzones, los de siempre
 * La suma buena es la del sof-byt.ri 2.2 de verdad (la prueba «sofreal» con SOF_RI); el fichero de mentira
 * de las demás solo vale porque aquí (LPE_SIM) se da su suma por conocida (sof_suma_prueba) */
extern int dsp_modo, dsp_mal, dsp_cargas, dsp_mensajes, dsp_arranques, dsp_pico;
extern double dsp_leido;
extern u32 dsp_i2s[8];
u32 dsp_fichero(u8 *d, int roto);
int dsp_cargado_bien(void);
int dsp_parado(void);
int dsp_sonando(void);
extern u8 sof_suma_prueba[32];
extern int sof_suma_prueba_hay;
static int sof_espera = 1, sof_real;

static void sof_prepara(const char *e)
{
	static u8 f[600000];
	u32 n = dsp_fichero(f, !strcmp(e, "sofroto") ? 1 : !strcmp(e, "sofvuelta") ? 3 : !strcmp(e, "sofcaja") ? 4 : 0);
	const char *real = getenv("SOF_RI");
	FILE *a;

	if (!strcmp(e, "sofreal") && real && (a = fopen(real, "rb"))) {
		n = (u32)fread(f, 1, sizeof f, a);
		fclose(a);
		sof_real = 1;	/* (el de verdad: tiene que valer con la suma que lleva SONIDO.BIN, sin ayuda) */
	}
	if (!sof_real && strcmp(e, "sofsuma")) {
		sha256(f, n, sof_suma_prueba);
		sof_suma_prueba_hay = 1;
	}
	if (!strcmp(e, "sofcuentas") || !strcmp(e, "sofsis"))
		hay_cuentas = 1;
	if (!strcmp(e, "sofsinunidad"))
		unidad_sistema = 0;
	if (!strcmp(e, "sofcuentas") || !strcmp(e, "sofusb"))
		fw_carpeta = "X:\\FIRMWARE\\";
	sim_archivo("SOF-BYT.RI", (char *)f, n, 1);
	strcpy(ini_texto, "sof_tono=1\r\n");
	if (!strcmp(e, "sofcae"))
		dsp_modo = 2;
	else if (!strcmp(e, "sofmuere"))
		dsp_modo = 5;
	else if (!strcmp(e, "sofquieto"))
		dsp_modo = 4;
	else if (!strcmp(e, "sofno"))
		dsp_modo = 1, sof_espera = 0;
	else if (!strcmp(e, "sofi2s"))
		dsp_modo = 3, sof_espera = 0;
	else if (!strcmp(e, "sofcaja"))
		sof_espera = 0;
	else if (!strcmp(e, "sofsin"))
		strcpy(ini_texto, "lpe_sof=0\r\nlpe_dram=1\r\n");
}

static int sof_mira(const char *e, struct tarjeta *t, int r)
{
	u32 p0, p1;
	int i;
	double l0;

	printf("resultado: %d; tarjeta %u; nombre «%s»; códec «%s»; detalle «%s»\n", r, estado.tarjeta, estado.nombre, estado.codec, estado.detalle);
	mira(r == sof_espera, sof_espera ? "lpe_buscar lo pone en marcha con el firmware SOF" : "lpe_buscar dice que no va (y por qué)");
	if (!sof_espera) {
		mira(estado.detalle[0] != 0, "el motivo queda en el detalle (para el Administrador de dispositivos)");
		mira(dsp_parado(), "el DSP queda parado y en reinicio, como lo dejó la BIOS");
		mira(rt[0x61] == 0, "y el códec, sin corriente");
		mira(dsp_mal == 0 && mal == 0, "el DSP de mentira no ha visto nada mal hecho");
		printf("prueba: %d fallos\n", fallos);
		return fallos != 0;
	}
	mira((cfg[0x84 / 4] & 3) == 0 && (cfg[1] & 6) == 6, "el LPE, a D0, con la memoria y el DMA permitidos");
	mira((pmc[0x6C / 4] & 7) == 5, "PLT_CLK3 (el MCLK del códec), forzado y a 19,2 MHz");
	mira(dsp_cargas == 1 && (strcmp(e, "sofreal") ? dsp_cargado_bien() : 1), "el firmware, escrito en la IRAM y la DRAM del DSP con el DSP fuera del reinicio y parado, una vez");
	mira(strstr(estado.detalle, "firmware SOF 2.2.0") != 0, "el firmware dice «listo» y su versión queda en el detalle");
	mira(dsp_i2s[0] == 19200000 && dsp_i2s[1] == 2400000 && dsp_i2s[2] == 48000 && dsp_i2s[3] == 2 && dsp_i2s[4] == 25 && dsp_i2s[5] == 24 && dsp_i2s[7] == 0,
	     "el I2S: por el SSP0 (el de las patillas), 48000 Hz, 2 ranuras de 25 bits con 24 de dato, BCLK de 2,4 MHz, MCLK de 19,2 MHz (lo de las topologías sof-byt-rt5640)");
	mira(dsp_mensajes >= 10 && dsp_arranques >= 1, "la tubería: tubería, anfitrión, búfer, SSP, dos uniones, completa, el I2S, los parámetros y arrancar");
	mira(dsp_pico > 3000, "el tono de prueba (sof_tono=1) lo ha leído el DSP del anillo, por su tabla de páginas");
	mira(rt[0x80] == 0x4000 && rt[0x81] == 0x0F03 && (rt[0x64] & 0x0200), "códec: el reloj, del PLL1 desde MCLK (19,2 MHz)");
	mira(rt[0x01] == 0x0808 && rt[0x02] == 0x0A0A && (rt[0x61] & 0xD8C1) == 0xD8C1, "códec: altavoces y auriculares, sin silencio");
	mira(shim[0] == 0x7 && dmac[0x3A0 / 4] == 0 && !(ssp[0][0] & 0x80), "el SSP y el DMA no se tocan a mano: los lleva el DSP");
	mira(anillo != 0 && anillo_fis == DIR_RAM, "el anillo, en la memoria del equipo, para servicio.c");
	mira(t->empezar() == 1, "empezar(): el flujo en marcha");
	p0 = t->posicion();
	l0 = dsp_leido;
	pasa(t, 100000);
	p1 = t->posicion();
	if (strcmp(e, "sofquieto") && strcmp(e, "sofmuere"))
		mira(((p1 - p0) % ANILLO) > 18500 && ((p1 - p0) % ANILLO) < 19900, "posicion(): 19200 octetos en 100 ms (48 kHz, 16 bits, estéreo)");
	for (i = 0; i < 24; i++) {
		pasa(t, 100000);
		t->vigilar();
	}
	if (!strcmp(e, "sofmuere")) {
		for (i = 0; i < 60; i++) {
			pasa(t, 100000);
			t->vigilar();
		}
		mira(strstr(estado.detalle, "se ha parado") != 0 && dsp_parado(), "el firmware que se cae siempre: a la tercera se deja, se dice, y el DSP queda parado");
		mira(dsp_cargas == 3, "(se ha cargado tres veces: la primera y dos más)");
	} else if (!strcmp(e, "sofcae") || !strcmp(e, "sofquieto")) {
		mira(dsp_cargas == 2 && dsp_sonando(), !strcmp(e, "sofcae") ? "el firmware que se cae sonando: se ve (pánico), se carga otra vez y sigue sonando" :
		     "el firmware que deja de leer el anillo: se ve a los 2 s, se carga otra vez y sigue sonando");
		p0 = t->posicion();
		pasa(t, 100000);
		mira(t->posicion() != p0, "y la posición vuelve a avanzar");
	} else {
		mira(dsp_leido - l0 > 470000 && dsp_leido - l0 < 500000 && dsp_cargas == 1, "sigue leyendo el anillo a 192000 octetos por segundo tras 2,5 s (7 vueltas), sin recargas");
		/* el jack, como en el camino sin firmware */
	}
	t->callar();
	mira(rt[0x01] == 0xC8C8 && rt[0x02] == 0xC8C8 && rt[0x61] == 0 && dsp_parado(), "callar(): el códec sin corriente y el DSP parado y en reinicio");
	mira(dsp_mal == 0 && mal == 0, "el DSP de mentira no ha visto nada mal hecho");
	printf("prueba: %d fallos\n", fallos);
	return fallos != 0;
}

/* ---- (CHROMEBOOK-SONIDO) los escenarios del Dell Chromebook 11 «Candy»: el LPE con un MAX98090 por el SSP2 ----
 *   candy         como el de verdad (SONIDO.LOG del 21/12/2026): ACPI dice 193C9890 en 10h de la I2C2; las patillas del SSP2 en su
 *                 función y las del SSP0 no; el firmware deja el PLT_CLK0 forzado a 25 MHz y los demás apagados. Suena por el SSP2;
 *                 el jack por el códec (cuando se le ve cambiar) y la salida elegida a mano
 *   candyhid      ACPI dice otro códec, pero contesta un MAX98090: se le reconoce por su registro FFh; el PLT_CLK3, como estaba
 *   candy19       el firmware deja forzado el PLT_CLK2 y a 19,2 MHz: ese es su MCLK, sin dividir
 *   candysinreloj el firmware no deja ningún reloj forzado: se fuerza el PLT_CLK0
 *   candyjck      otras veces se vio cambiar el jack (SONIDO.JCK) y se arranca con auriculares: los altavoces, callados desde el principio
 *   candyssp0     el códec está cableado al otro SSP: su PLL no se engancha, y se dice
 *   candysin      sin el firmware SOF: no va, se dice, y el códec queda apagado
 *   candymudo     el códec no contesta por I2C */
static int candy_espera = 1;

static void candy_prepara(const char *e)
{
	int k;

	codec_max = 1;
	mx_fabrica();
	ssp_del_codec = 2;
	score[0x220 / 4] = score[0x250 / 4] = score[0x240 / 4] = score[0x260 / 4] = 0x2003CC80;
	score[0x0D0 / 4] = score[0x0C0 / 4] = score[0x0F0 / 4] = score[0x0E0 / 4] = 0x2003CD01;
	score[0x680 / 4] = 0x2003C800;
	score[0x288 / 4] = score[0x548 / 4] = 1;
	score[0x6A0 / 4] = 0x2003CD01;
	pmc[0x60 / 4] = 1;
	for (k = 1; k < 6; k++)
		pmc[0x60 / 4 + k] = 3;
	max_reloj_pmc = 0;
	if (strcmp(e, "candysin"))
		sof_prepara("sof");
	else
		candy_espera = 0;
	if (!strcmp(e, "candyhid"))
		max_hid = "10EC5640";
	else if (!strcmp(e, "candy19"))
		pmc[0x60 / 4] = 3, pmc[0x68 / 4] = 5, max_reloj_pmc = 2;
	else if (!strcmp(e, "candysinreloj"))
		pmc[0x60 / 4] = 3;
	else if (!strcmp(e, "candyjck")) {
		sim_archivo("SONIDO.JCK", "1\r\n", 3, 1);
		max_jack_v = 0;
	} else if (!strcmp(e, "candyssp0"))
		ssp_del_codec = 0;
	else if (!strcmp(e, "candymudo"))
		codec_esta = 0, candy_espera = 0;
}

static int candy_mira(const char *e, struct tarjeta *t, int r)
{
	u32 p0, p1;
	char jck[8] = "";
	int i;

	printf("resultado: %d; tarjeta %u; nombre «%s»; códec «%s»; detalle «%s»\n", r, estado.tarjeta, estado.nombre, estado.codec, estado.detalle);
	mira(r == candy_espera, candy_espera ? "lpe_buscar lo pone en marcha con el MAX98090 y el firmware SOF" : "lpe_buscar dice que no va (y por qué)");
	if (!candy_espera) {
		mira(estado.detalle[0] != 0, "el motivo queda en el detalle (para el Administrador de dispositivos)");
		mira(shim[0] == 0x7 && dsp_cargas == 0, "el DSP queda parado y en reinicio, sin tocar");
		mira(!(mx[0x45] & 0x80) && !(mx[0x3F] & 0xF0), "y el códec, apagado y con las salidas quitadas");
		mira(dsp_mal == 0 && mal == 0 && mx_mal == 0, "ni el DSP ni el códec de mentira han visto nada mal hecho");
		printf("prueba: %d fallos\n", fallos);
		return fallos != 0;
	}
	mira(strstr(estado.codec, "Maxim MAX98090 (rev. 43h)") != 0 && strstr(estado.codec, "I2C2, 10h") != 0, "el códec, reconocido: Maxim MAX98090, revisión 43h, en 10h de la I2C2 (no «Realtek desconocido»)");
	mira(mx_reinicios == 1, "códec: un reinicio (00h := 80h) antes de programarlo");
	mira(dsp_i2s[7] == 2 && strstr(estado.nombre, "SSP2") != 0 && dsp_i2s[2] == 48000, "la tubería de SOF, por el SSP2 (el de las patillas puestas en el Candy), a 48000 Hz");
	if (!strcmp(e, "candy19"))
		mira(mx[0x1B] == 0x10 && pmc[0x68 / 4] == 5 && pmc[0x60 / 4] == 3 && pmc[0x6C / 4] == 3,
		     "el MCLK, el reloj que el firmware deja forzado (aquí el PLT_CLK2, a 19,2 MHz): PCLK = MCLK; los demás relojes, sin tocar");
	else
		mira(mx[0x1B] == 0x20 && pmc[0x60 / 4] == 1 && pmc[0x6C / 4] == 3 && pmc[0x64 / 4] == 3,
		     "el MCLK, el PLT_CLK0 forzado a 25 MHz (como lo deja el firmware del Candy): PCLK = MCLK / 2 = 12,5 MHz; el PLT_CLK3 (el de los Realtek), como estaba");
	mira(!(mx[0x21] & 0x80) && mx[0x22] == 0x04 && !(mx[0x23] & 1) && mx[0x25] == 0x01, "códec: esclavo, I2S (el dato un reloj después), 16 bits, sin TDM, con la entrada de datos puesta");
	mira((mx[0x3F] & 3) == 3 && (mx[0x45] & 0x80) && mx[0x26] == 0x80 && mx[0x27] == 0x00, "códec: los dos DAC, los filtros de música, 0 dB, y encendido");
	mira(mx[0x2E] == 0x01 && (mx[0x2F] & 0x3F) == 0x02 && !(mx[0x2B] & 0x30), "códec: cada DAC al altavoz de su lado; los auriculares, del DAC directo");
	mira(mx[0x3D] == 0x83 && mx[0x03] == 0x00, "códec: el jack por su patilla JACKSNS (200 ms contra rebotes), sin avisos por su interrupción");
	mira(shim[0] == 0x7 && dmac[0x3A0 / 4] == 0 && !(ssp[2][0] & 0x80), "el SSP y el DMA no se tocan a mano: los lleva el DSP");
	mira(t->empezar() == 1, "empezar(): el flujo en marcha");
	p0 = t->posicion();
	pasa(t, 100000);
	p1 = t->posicion();
	mira(((p1 - p0) % ANILLO) > 18500 && ((p1 - p0) % ANILLO) < 19900, "posicion(): 19200 octetos en 100 ms (48 kHz, 16 bits, estéreo)");
	t->vigilar();
	if (!strcmp(e, "candytope"))
		mira((mx[0x31] & 0x3F) == 0x2C && (mx[0x32] & 0x3F) == 0x2C, "(SO-3) «max_altavoz=60» sin «max_altavoz_fuerte=1»: los altavoces se quedan en 2Ch (0 dB)");
	if (!strcmp(e, "candyfuerte"))
		mira((mx[0x31] & 0x3F) == 60 && (mx[0x32] & 0x3F) == 60, "(SO-3) con «max_altavoz_fuerte=1» sí sube (60), y se avisa en SONIDO.LOG");
	if (!strcmp(e, "candyssp0")) {
		mira(!mx_suena(1) && !mx_suena(0), "(el códec cableado al otro SSP no suena: lo que importa es que SONIDO.LOG lo dice)");
	} else if (!strcmp(e, "candyjck")) {
		mira(!mx_suena(1) && mx_suena(0) && estado.auriculares == 1 && estado.salida == SALIDA_AURICULARES && estado.detecta == 3,
		     "con SONIDO.JCK (otras veces se vio cambiar el jack) y auriculares puestos al arrancar: los altavoces callan desde el principio");
	} else {
		mira(mx_suena(1) && mx_suena(0), "SUENA: por los altavoces (la clase D, sin silencio) y por los auriculares, con el PLL del códec enganchado a la trama del SSP2");
		mira(estado.detecta == 2 && estado.salida == SALIDA_ALTAVOZ, "sin haber visto cambiar el jack no se da por sabido: las dos salidas, y la salida se puede elegir a mano (detecta = 2)");
		/* (SO-4 de Claude 1) con UN cambio de LSNS no se fía (una patilla que flota): hacen falta el de ida y el de vuelta */
		max_jack_v = 0;
		t->vigilar();
		mira(mx_suena(1) && mx_suena(0) && estado.detecta == 2 && sim_archivo("SONIDO.JCK", jck, sizeof jck, 0) <= 0,
		     "(SO-4) con un solo cambio del jack no se da por bueno: siguen las dos salidas y no se escribe SONIDO.JCK");
		max_jack_v = 3;
		t->vigilar();
		mira(sim_archivo("SONIDO.JCK", jck, sizeof jck, 0) == 3 && jck[0] == '1', "(SO-4) al verlo volver (ida y vuelta), queda apuntado en SONIDO.JCK (el códec sí ve el jack) para los próximos arranques");
		max_jack_v = 0;
		t->vigilar();
		mira(!mx_suena(1) && mx_suena(0) && estado.auriculares == 1 && estado.salida == SALIDA_AURICULARES && estado.detecta == 3,
		     "al enchufar auriculares (el códec ve LSNS a 0): los altavoces callan y siguen los auriculares");
		max_jack_v = 3;
		t->vigilar();
		mira(mx_suena(1) && estado.auriculares == 0 && estado.salida == SALIDA_ALTAVOZ, "al quitarlos, vuelven los altavoces");
		max_jack_v = 0;
		t->vigilar();
		lpe_salida_pedida = 1;
		t->vigilar();
		mira(mx_suena(1) && !mx_suena(0) && estado.salida == SALIDA_ALTAVOZ, "a mano «altavoces» con auriculares puestos: suenan los altavoces y callan los auriculares");
		max_jack_v = 3;
		lpe_salida_pedida = 2;
		t->vigilar();
		mira(!mx_suena(1) && mx_suena(0) && estado.salida == SALIDA_AURICULARES, "a mano «auriculares» sin nada enchufado: callan los altavoces");
		lpe_salida_pedida = 0;
		t->vigilar();
		mira(mx_suena(1) && mx_suena(0), "y de vuelta a «automática»: los altavoces otra vez");
		max98090_silencio(1);
		mira(!mx_suena(1) && !mx_suena(0) && (mx[0x3F] & 0xF0) == 0xF0, "max98090_silencio(1): las dos salidas en silencio, sin apagarlas");
		max98090_silencio(0);
		max98090_volumen(0x30, 0x10);
		mira(mx_suena(1) && mx[0x31] == 0x30 && mx[0x32] == 0x30 && mx[0x2C] == 0x10 && mx[0x2D] == 0x10, "max98090_volumen: los pasos del códec en las dos salidas (altavoces +4 dB, auriculares -15 dB)");
	}
	for (i = 0; i < 24; i++) {
		pasa(t, 100000);
		t->vigilar();
	}
	mira(dsp_cargas == 1 && dsp_sonando(), "sigue sonando tras 2,5 s, sin recargar el firmware");
	/* (SO-5 de Claude 1) el códec deja de contestar justo antes de apagar: no se puede apagar, y se dice */
	if (!strcmp(e, "candyapaga")) {
		codec_esta = 0;
		t->callar();
		mira(dsp_parado(), "(SO-5) callar() con el códec sin contestar: el DSP queda parado y en reinicio (y SONIDO.LOG dice que el códec no se ha podido apagar)");
		mira(dsp_mal == 0 && mal == 0, "el DSP de mentira no ha visto nada mal hecho");
		printf("prueba: %d fallos\n", fallos);
		return fallos != 0;
	}
	t->callar();
	mira(!(mx[0x45] & 0x80) && mx[0x3F] == 0 && (mx[0x31] & 0x80) && (mx[0x2C] & 0x80) && dsp_parado(), "callar(): el códec en silencio y apagado, y el DSP parado y en reinicio");
	mira(dsp_mal == 0 && mal == 0 && mx_mal == 0, "ni el DSP ni el códec de mentira han visto nada mal hecho (nada de lo que pide estar apagado se cambia encendido)");
	printf("prueba: %d fallos\n", fallos);
	return fallos != 0;
}

int main(int argc, char **argv)
{
	const char *e = argc > 1 ? argv[1] : "acer";
	struct tarjeta t;
	int r, espera = 1, i;
	u32 p0, p1;
	double s0;

	memset(&t, 0, sizeof t);
	/* como lo deja la BIOS: dormido (D3), el reloj del códec apagado, las patillas del SSP0 en otra función */
	cfg[0x84 / 4] = 3;
	cfg[0] = 0x0F288086;
	pmc[0x6C / 4] = 2;
	/* (SONIDO-4) las patillas, como en el Acer de verdad: las del SSP0, en su función; del SSP2, solo la salida */
	score[0x220 / 4] = score[0x250 / 4] = score[0x240 / 4] = score[0x260 / 4] = 0x2003ED01;
	score[0x0D0 / 4] = score[0x0C0 / 4] = score[0x0F0 / 4] = 0x2003CD00;
	score[0x0E0 / 4] = 0x2083CC01;
	score[0x680 / 4] = 0x2003CC81;
	shim[0] = 0x7;
	rt[0xFE] = 0x10EC;
	rt[0x00] = 0x0004;
	if (!strcmp(e, "lento"))
		reloj_base = 19200000, por_trama = 1, con_lista = 0;
	else if (!strcmp(e, "ram"))
		con_dram = 0;
	else if (!strcmp(e, "separa"))
		con_dram = 0, recarga_espera = 1;
	else if (!strcmp(e, "separa2"))
		con_dram = 0, recarga_espera = 1, revive = 2;
	else if (!strcmp(e, "separa4"))
		con_dram = 0, recarga_espera = 1, revive = 4, con_lista = 0;
	else if (!strcmp(e, "alreves"))
		hs_alreves = 1, con_dram = 0, con_lista = 0;
	else if (!strcmp(e, "sindma"))
		con_lista = con_recarga = 0, espera = 0;
	else if (!strcmp(e, "sincodec"))
		codec_esta = 0, espera = 0;
	else if (!strcmp(e, "otrocodec"))
		codec_id = 0x6281, espera = 0;
	else if (!strcmp(e, "sinreloj"))
		reloj_base = 0, espera = 0;
	else if (!strcmp(e, "prueba"))
		strcpy(ini_texto, "lpe_prueba=2\r\n");
	else if (!strcmp(e, "jack"))
		strcpy(ini_texto, "lpe_jack=1\r\n");
	else if (!strcmp(e, "transferencias"))
		en_transferencias = 1;
	else if (!strcmp(e, "registros"))
		empieza_por_registros = 1;
	else if (!strcmp(e, "patillas")) {
		/* (un equipo con las del SSP0 sin poner y ACPI diciendo Bay Trail-CR) */
		strcpy(ini_texto, "lpe_patillas=1\r\n");
		cr_sim = 1;
		score[0x220 / 4] = score[0x250 / 4] = score[0x240 / 4] = score[0x260 / 4] = 0x2003CC80;
	}
	/* (SONIDO-3) el equipo que no contesta */
	else if (!strcmp(e, "ff"))
		todo_ff = 1, espera = 0;
	else if (!strcmp(e, "ceros"))
		todo_ceros = 1, espera = 0, strcpy(ini_texto, "lpe_prueba=1\r\n");
	else if (!strcmp(e, "despacio"))
		reloj_base = 19200000, divisor_lento = 1, espera = 0, strcpy(ini_texto, "lpe_prueba=1\r\n");
	else if (!strcmp(e, "sefrena"))
		se_frena = 40000, strcpy(ini_texto, "lpe_prueba=1\r\n");
	else if (!strcmp(e, "i2cmuere"))
		i2c_muere = 30, espera = 0;
	else if (!strncmp(e, "sof", 3))
		sof_prepara(e);
	else if (!strncmp(e, "candy", 5))
		candy_prepara(e);
	else if (!strcmp(e, "clava")) {
		ficha_sim = 1;
		snprintf(ini_texto, sizeof ini_texto, "lpe_prueba=1\r\nlpe_clava=%d\r\n", argc > 2 ? atoi(argv[2]) : 21);
	} else if (!strcmp(e, "otravez")) {
		ficha_sim = 1;
		strcpy(ini_texto, "lpe_prueba=1\r\n");
		if (argc > 2)
			espera = atoi(argv[2]);
	}
	/* (SONIDO-4) la DRAM del DSP ya no se toca si no se pide: aquí se pide, menos en «ram» (lo del Acer de verdad) */
	if (strcmp(e, "ram") && strncmp(e, "separa", 6))
		strcat(ini_texto, "lpe_dram=1\r\n");
	/* (SO-3 de Claude 1) el tope de «max_altavoz=»: 44 (0 dB) sin la segunda clave */
	if (!strcmp(e, "candytope"))
		strcat(ini_texto, "max_altavoz=60\r\n");
	if (!strcmp(e, "candyfuerte"))
		strcat(ini_texto, "max_altavoz=60\r\nmax_altavoz_fuerte=1\r\n");
	rt[0xFF] = codec_id;
	r = lpe_buscar(&t);
	/* (SONIDO-3) lo que ha tardado y lo más que han estado tapadas las interrupciones */
	printf("tiempos: lpe_buscar ha tardado %.1f s; las interrupciones, tapadas %d veces, %.2f ms la que más\n", ahora / 1e6, tapadas, tapado_max / 1000);
	mira(tapado_max < 10000, "las interrupciones no están tapadas nunca más de 10 ms seguidos (un tic del reloj)");
	mira(ahora < 50e6, "lpe_buscar acaba dentro de su plazo (45 s, y lo que dure el último paso)");
	if (!strncmp(e, "candy", 5))
		return candy_mira(e, &t, r);
	if (!strncmp(e, "sof", 3) && strcmp(e, "sofroto") && strcmp(e, "sofsin") && strcmp(e, "sofsuma") && strcmp(e, "sofcuentas") && strcmp(e, "sofsinunidad"))
		return sof_mira(e, &t, r);
	if (!strcmp(e, "sofroto") || !strcmp(e, "sofsuma") || !strcmp(e, "sofcuentas") || !strcmp(e, "sofsinunidad"))
		mira(dsp_cargas == 0 && shim[0] == 0x7, !strcmp(e, "sofsinunidad") ? "(vuelta) sin saber la unidad del sistema, el firmware ni se mira: al DSP no se le escribe NADA" : !strcmp(e, "sofroto") ? "el fichero que no vale: al DSP no se le escribe nada (sigue parado y en reinicio)" :
		     !strcmp(e, "sofsuma") ? "(C1) el fichero que no es el conocido (otra suma SHA-256): al DSP no se le escribe NADA (sigue parado y en reinicio)" :
		     "(C1) con cuentas, el fichero de la memoria USB (X:\\FIRMWARE) ni se mira: al DSP no se le escribe NADA");
	if (!strcmp(e, "i2cmuere"))
		mira(i2c_fallidas == 3, "el códec que deja de contestar: a las 3 transferencias fallidas ya no se le habla");
	if (!strcmp(e, "sefrena")) {
		/* (el SSP0 se ha frenado a medio pitido: lo que importa es que no ha parado el equipo; luego sigue con lo que quede) */
		mira(escritas[0] > 40000 && escritas[0] < 60000, "el SSP que se frena a medio pitido: se deja de escribir en su cola (no se insiste)");
		mira(mal == 0, "el LPE de mentira no ha visto nada mal hecho");
		printf("resultado: %d; detalle «%s»\n", r, estado.detalle);
		printf("prueba: %d fallos\n", fallos);
		return fallos != 0;
	}
	printf("resultado: %d; tarjeta %u; nombre «%s»; códec «%s»; detalle «%s»\n", r, estado.tarjeta, estado.nombre, estado.codec, estado.detalle);
	mira(r == espera, espera ? "lpe_buscar lo pone en marcha" : "lpe_buscar dice que no va (y por qué)");
	if (!espera) {
		mira(estado.detalle[0] != 0, "el motivo queda en el detalle (para el Administrador de dispositivos)");
		mira(mal == 0, "el LPE de mentira no ha visto nada mal hecho");
		printf("prueba: %d fallos\n", fallos);
		return fallos != 0;
	}
	mira((cfg[0x84 / 4] & 3) == 0 && (cfg[1] & 6) == 6, "el LPE, a D0, con la memoria y el DMA permitidos");
	mira((pmc[0x6C / 4] & 7) == 5, "PLT_CLK3 (el MCLK del códec), forzado y a 19,2 MHz");
	if (!strcmp(e, "patillas"))
		mira((score[0x220 / 4] & 7) == 1 && (score[0x260 / 4] & 7) == 1 && (score[0x680 / 4] & 7) == 1, "con lpe_patillas=1: las patillas del SSP0, a su función (la 1)");
	else
		mira(score[0x220 / 4] == 0x2003ED01 && score[0x0D0 / 4] == 0x2003CD00, "las patillas, como las dejó la BIOS (se dicen, no se tocan); y el puerto, el que las tiene puestas (el SSP0), aunque ACPI no diga Bay Trail-CR");
	mira(shim[0] == 0x7, "el CSR del DSP no se toca si no hace falta (el DSP sigue parado)");
	/* el códec, como tiene que quedar */
	mira(rt[0x80] == 0x4000 && rt[0x81] == 0x0F03 && rt[0x82] == 0x3000 && (rt[0x64] & 0x0200),
	     "códec: el reloj del sistema, del PLL1 desde MCLK (19,2 MHz -> 24,576 MHz: N 30, K 3, M 3)");
	mira((rt[0x70] & 0xF08F) == 0x8000 && (rt[0x71] & 0x808F) == 0x8000 && (rt[0x73] & 0xFF00) == 0x9900,
	     "códec: las dos interfaces, esclavo I2S de 16 bits con 64 BCLK por trama");
	mira((rt[0x83] & 0x9800) == 0x9800 && rt[0x84] == 0xF820, "códec: el ASRC en las dos interfaces");
	mira(!(rt[0x29] & 0x4040) && !(rt[0x2A] & 0x5050) && !(rt[0x2E] & 0xF000) && !(rt[0x1B] & 0x3000) && rt[0x1A] == 0xAFAF,
	     "códec: la IF1 y la IF2 (DAC L2/R2) llegan al mezclador estéreo, sin silencio y a 0 dB");
	mira((rt[0x61] & 0xD8C1) == 0xD8C1, "códec: I2S1, I2S2, los DAC y la clase D, con corriente");
	mira(rt[0x01] == 0x0808 && !(rt[0x46] & 8) && !(rt[0x48] & 0x1000) && (rt[0x65] & 0x3000) == 0x3000 && (rt[0x66] & 0xC000) == 0xC000,
	     "códec: los altavoces, sin silencio (DAC1 -> SPKMIX -> SPKVOL -> SPOMIX)");
	mira(rt[0x02] == 0x0A0A && !(rt[0x45] & 0x2000) && (rt[0x63] & 0x00E0) == 0x00E0 && (rt[0x66] & 0x0C00) == 0x0C00 && (rt[0x8E] & 0x000D) == 0x0005 &&
	     pr[0x24] == 0x0400 && pr[0x37] == 0x1C00 && pr[0x77] == 0x9F00,
	     "códec: los auriculares, con su bomba de carga y su secuencia");
	mira((rt[0x63] & 0xE818) == 0xE818 && pr[0x3D] == 0x3600 && pr[0x23] == 0x1804, "códec: la referencia y los privados de arranque");
	mira((rt[0xBB] & 0xE000) == 0x6000 && (rt[0xFB] & 0x1100) == 0x1100, "códec: el jack, por JD2");
	/* el DMA elegido */
	if (!strcmp(e, "transferencias"))
		mira(strstr(estado.detalle, "la DRAM, lista") != 0 && (dmac[0x1C / 4] & 0x1FFFF) == 1024,
		     "si el DMA cuenta el largo en transferencias (la lectura se salía del anillo), lo ve y lo pone así");
	if (!strcmp(e, "acer") || !strcmp(e, "prueba") || !strcmp(e, "jack") || !strcmp(e, "patillas") || !strcmp(e, "registros"))
		mira(strstr(estado.detalle, "la DRAM, lista") != 0, "el anillo en la DRAM del DSP, con la lista enlazada");
	if (!strcmp(e, "lento"))
		mira(strstr(estado.detalle, "la DRAM, recarga") != 0 && shim[0xEC / 4] == 0x60000004 && shim[0xE8 / 4] == 25,
		     "reloj de 19,2 MHz (divisor 4/25), una trama por entrada (DMA de 32 bits) y recarga automática, porque la lista no va");
	if (!strcmp(e, "ram"))
		mira(strstr(estado.detalle, "RAM, recarga") != 0, "sin la DRAM del DSP: el anillo en la memoria del equipo, con la recarga automática (sin lista enlazada: el DMA solo lee)");
	if (!strcmp(e, "separa"))
		mira(strstr(estado.detalle, "RAM, recarga con borrado") != 0, "el DMA que tras cada vuelta espera a que le borren el aviso (el Acer): la recarga sola no vale (da una vuelta y se para); con borrado, sí");
	if (!strcmp(e, "separa2") || !strcmp(e, "separa4"))
		mira(strstr(estado.detalle, "RAM, recarga reanimada") != 0, "el DMA que se para tras cada vuelta y no vuelve con borrarle el aviso: la escalera encuentra qué lo mueve, y suena con la recarga reanimada");
	if (!strcmp(e, "alreves"))
		mira(strstr(estado.detalle, "RAM, recarga") != 0, "con el «handshake» al revés y sin lista: lo encuentra");
	mira(anillo != 0, "el anillo, para servicio.c");
	/* en marcha: la posición avanza a 192000 octetos por segundo y da la vuelta */
	mira(t.empezar() == 1, "empezar(): el DMA en marcha");
	s0 = sonado[0];
	p0 = t.posicion();
	pasa(&t, 100000);
	p1 = t.posicion();
	mira(((p1 - p0) % ANILLO) > 18500 && ((p1 - p0) % ANILLO) < 19900, "posicion(): 19200 octetos en 100 ms (48 kHz, 16 bits, estéreo)");
	for (i = 0; i < 12; i++) {
		pasa(&t, 100000);
		t.vigilar();
	}
	mira(t.posicion() < ANILLO && (dmac[0x3A0 / 4] & 1), "sigue dando vueltas al anillo tras 1,3 s (4 vueltas)");
	/* ((SONIDO-3) hasta 68000: a los tres segundos la caja negra escribe en el disco, y mientras sigue sonando) */
	mira(sonado[0] - s0 > 61000 && sonado[0] - s0 < 68000 && sonado[2] == 0 ? 1 : (!strcmp(e, "prueba") || !strcmp(e, "otravez")) && sonado[0] - s0 > 61000,
	     "por el SSP0 salen 48000 tramas por segundo");
	if (!strcmp(e, "prueba")) {
		mira(escritas[0] > 20000 && escritas[2] > 20000, "con lpe_prueba=1: pitidos a mano por el SSP0 y por el SSP2");
		mira(rt[0x81] == 0x0F03 && rt[0x82] == 0x3000 && !(rt[0x80] & 0x3000), "y tras los pitidos 5 y 6 (el reloj del códec, del BCLK), el reloj vuelve a MCLK");
	}
	if (!strcmp(e, "jack")) {
		/* enchufado es el bit a 0 */
		jack_bit = 0;
		t.vigilar();
		mira(rt[0x01] == 0xC8C8 && estado.auriculares == 1 && estado.salida == 1, "lpe_jack=1: al enchufar los auriculares (el bit a 0), los altavoces callan");
		jack_bit = 1;
		t.vigilar();
		mira(rt[0x01] == 0x0808 && estado.auriculares == 0, "y al quitarlos, vuelven");
	}
	/* el canal que se para solo: vigilar lo vuelve a arrancar */
	dmac[0x3A0 / 4] &= ~1u;
	t.vigilar();
	mira((dmac[0x3A0 / 4] & 1) != 0, "si el canal del DMA se para, vigilar() lo arranca otra vez");
	t.callar();
	mira(rt[0x01] == 0xC8C8 && rt[0x02] == 0xC8C8 && rt[0x61] == 0 && !(dmac[0x3A0 / 4] & 1) && !(ssp[0][0] & 0x80), "callar(): el códec sin corriente, el DMA y el SSP parados");
	mira(mal == 0, "el LPE de mentira no ha visto nada mal hecho");
	(void)callado_;
	printf("prueba: %d fallos\n", fallos);
	return fallos != 0;
}
