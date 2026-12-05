/* lpe.c - (SONIDO-BT) SONIDO.BIN: el sonido de las tabletas Atom Bay Trail
 * (el Acer One 10 S1002, Z3735F), que no llevan HD Audio: llevan el «LPE»
 * de Intel (ACPI 80860F28: un DSP con tres puertos I2S, los SSP, y dos DMA
 * DesignWare) y un códec por I2C (rt5640.c).
 *
 * SIN FIRMWARE. Lo normal (Windows, Linux) es cargar en el DSP un programa
 * de Intel (fw_sst_0f28.bin, que no es libre) y pedirle las cosas por
 * mensajes. Aquí el DSP se queda parado y el SSP y el DMA del LPE se llevan
 * desde el procesador, por sus registros, que están a la vista en la zona 0
 * del LPE (2 MB): el SHIM en 140000h, los SSP en A0000h/A1000h/A2000h, los
 * DMA en 98000h y 9C000h, y la memoria del DSP (IRAM en C0000h, DRAM en
 * 100000h). Así suena el pitido de arranque de los Chromebook Bay Trail
 * (depthcharge, el cargador libre de ChromiumOS, por el SSP2 y a mano); y el
 * programa libre del DSP (SOF, BSD) dice cómo se programan ese SSP y ese
 * DMA. Lo de aquí está escrito desde cero con lo que dicen los registros
 * (docs/PENTIUM.md, «El sonido de las tabletas Bay Trail»):
 *
 *  - el LPE, a D0 (el PMCSR de su configuración PCI, en su zona 1 + 84h);
 *  - el reloj del códec: PLT_CLK3 del PMC (su base + 6Ch), forzado y a 19,2 MHz;
 *  - las patillas del SSP (GPSCORE, FED0C000h): se dicen; las deja puestas la BIOS;
 *  - el SSP como maestro I2S: 48 kHz, 16 bits, 64 BCLK por trama (la
 *    configuración que usa depthcharge, la única probada sin firmware), con
 *    su divisor M/N del SHIM; y se MIDE a qué ritmo vacía su cola: así se
 *    sabe si su reloj es de 25 o de 19,2 MHz (no hay registro que lo diga)
 *    y si cada entrada de la cola es una muestra o una trama entera;
 *  - el DMA: el canal 0 del DMAC0, de memoria a periférico con el
 *    «handshake» de la transmisión del SSP, dando vueltas solo a un anillo
 *    de 64 K (el del servicio: servicio.c mezcla por delante mirando por
 *    dónde va, sin interrupciones). Como nadie lo ha usado así en este
 *    chip, se PRUEBA al arrancar, con silencio: el anillo en la DRAM del
 *    DSP o en la memoria del equipo, con una lista enlazada circular o con
 *    la recarga automática, hasta dar con uno en el que la lectura avanza y
 *    da la vuelta; todo queda en \SONIDO.LOG;
 *  - si ningún modo de DMA va, se dice (y con «lpe_prueba=1» en SONIDO.INI,
 *    la memoria de prueba, antes de nada suenan unos pitidos a mano: 1 por
 *    el SSP0 y los altavoces, 2 por el SSP0 y los auriculares, 3 y 4 por el
 *    SSP2: lo que se oiga dice por dónde va el I2S de ese equipo).
 * SONIDO.INI: lpe_ssp=0|2 (el puerto; si no, el 0 en Bay Trail-CR y el 2 en
 * los demás), lpe_prueba=1, lpe_jack=1|2 (cambiar solo entre altavoces y
 * auriculares: 1, enchufado es el bit a 0; 2, a 1; sin poner, los dos a la vez).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifdef LPE_SIM
#include "lpe_sim.h"
#else
#include "sonido.h"
#include "lpe.h"
#endif

/* ---- las zonas de registros ---- */
enum { Z_SHIM, Z_SSP, Z_DMA, Z_CFG, Z_PMC, Z_SCORE, Z_SUS, N_ZONAS };
#ifdef LPE_SIM
#define LEE(z, o) sim_lee(z, o)
#define ESC(z, o, v) sim_escribe(z, o, v)
#define ahora_us() sim_us()
static u32 tapa(void) { return 0; }
static void destapa(u32 f) { (void)f; }
#else
static volatile u8 *zona[N_ZONAS];
#define LEE(z, o) (*(volatile u32 *)(zona[z] + (o)))
#define ESC(z, o, v) (*(volatile u32 *)(zona[z] + (o)) = (v))
#define ahora_us() h_reloj_us()
static u32 tapa(void) { return cli_(); }
static void destapa(u32 f) { sti_(f); }
#endif

/* el SHIM */
#define SH_CSR 0x00
#define SH_PISR 0x08
#define SH_PIMR 0x10
#define SH_ISRX 0x18
#define SH_IMRX 0x28
#define SH_CLKCTL 0x78
#define SH_DIVL(p) (0xE8 + (p) * 8)	/* el divisor M/N del SSP p: N */
#define SH_DIVH(p) (0xEC + (p) * 8)	/* M, y los bits 30 (en marcha) y 29 (tomar) */
/* el SSP (dentro de Z_SSP: el puerto p, en p * 1000h) */
#define SSCR0 0x00
#define SSCR1 0x04
#define SSSR 0x08
#define SSDR 0x10
#define SSTO 0x28
#define SSPSP 0x2C
#define SSTSA 0x30
#define SSRSA 0x34
#define SSCR2 0x40
#define SFIFOL 0x68
#define SFIFOTT 0x6C
#define SSCR3 0x70
#define SSCR4 0x74
#define SSCR5 0x78
#define SSE 0x80u			/* SSCR0: el puerto, en marcha */
#define TSRE 0x200000u			/* SSCR1: pide al DMA cuando hay sitio en la cola */
#define TNF 0x4u			/* SSSR: hay sitio en la cola de salida */
#define TUR 0x200000u			/* SSSR: la cola se quedó vacía (se borra escribiendo 1) */
#define TX_EN 0x200u			/* SSCR3: la transmisión I2S */
#define RX_EN 0x400u
/* el DMA DesignWare (el canal 0) */
#define D_SAR 0x00
#define D_DAR 0x08
#define D_LLP 0x10
#define D_CTL_LO 0x18
#define D_CTL_HI 0x1C
#define D_CFG_LO 0x40
#define D_CFG_HI 0x44
#define D_MASK(k) (0x310 + (k) * 8)
#define D_CFG 0x398
#define D_CH_EN 0x3A0
#define D_FIFO(k) (0x400 + (k) * 4)

#define DSP(off) (0xFF200000u + (off))	/* una dirección de la zona 0, vista por el DSP y su DMA */
#define BLOQUE 2048u			/* los trozos de la lista enlazada */
#define N_BLOQUES (ANILLO / BLOQUE)

static struct lpe_ficha ficha;
static int puerto;			/* el SSP: 0 o 2 */
static int por_trama;			/* cada entrada de la cola del SSP es una trama (L y R); si no, una muestra */
static u32 reloj_ssp;			/* 25000000 o 19200000 */
static int con_jack;			/* lpe_jack de SONIDO.INI */
static int jack_visto = -2, alt_puesto = 1;
/* el DMA elegido */
static int dma_mem, dma_modo, dma_va;	/* mem: 0 la DRAM del DSP, 1 la del equipo; modo: 0 lista enlazada, 1 recarga */
static u32 dma_hs;			/* el «handshake» de la transmisión del SSP */
static u32 ts_div = 1;			/* el largo de un trozo se cuenta en octetos (1) o en transferencias (2 o 4 octetos cada una) */
static u8 *an[2];			/* el anillo en cada memoria (a la vista) */
static u32 *lista[2];			/* y su lista enlazada */
static u32 an_dma[2], lista_dma[2];	/* como los ve el DMA */
static u32 rearranques, vacios;
static int visto_raro;			/* en alguna prueba la lectura se ha salido del anillo o ha ido hacia atrás */

/* ---- el registro: \SONIDO.LOG ---- */
static char reg_t[28000];
static u32 reg_n, reg_guardado;
static u64 reg_t0;

void lpe_apunta(const char *f, ...)
{
	char l[420];
	__builtin_va_list va;
	int n;

	__builtin_va_start(va, f);
	n = vformatear(l, sizeof l, f, va);
	__builtin_va_end(va);
	if (reg_n + n + 16 < sizeof reg_t) {
		/* con el segundo en que pasa (desde que el servicio mira el LPE) */
		u32 ms = divide64(ahora_us() - reg_t0, 1000);

		reg_n += formatear(reg_t + reg_n, 14, "[%u,%u s] ", ms / 1000, ms % 1000 / 100);
		memcpy(reg_t + reg_n, l, n);
		reg_n += n;
		reg_t[reg_n++] = '\r';
		reg_t[reg_n++] = '\n';
	}
#ifdef LPE_SIM
	sim_registro(l);
#else
	h_apunta("%s", l);
#endif
}

static void guarda_registro(void)
{
#ifndef LPE_SIM
	char r[64];

	if (reg_n == reg_guardado)
		return;
	h_ruta(r, sizeof r, "SONIDO.LOG");
	if (h_escribe_archivo(r, reg_t, reg_n) == 0)
		reg_guardado = reg_n;
#endif
}

void lpe_espera_ms(u32 ms)
{
#ifdef LPE_SIM
	sim_espera_us(ms * 1000);
#else
	h_dormir_us(ms * 1000);
#endif
}

int lpe_i2c(const u8 *w, int nw, u8 *r, int nr)
{
#ifdef LPE_SIM
	return sim_i2c(w, nw, r, nr);
#else
	static struct lpe_i2c p;
	u32 e;

	if (nw > 8 || nr > 8)
		return 99;
	p.n_esc = nw;
	p.n_lee = nr;
	if (nw)
		memcpy(p.esc, w, nw);
	e = sc(SC_LPE, 1, (u32)&p, 0);
	if (e == 0 && nr)
		memcpy(r, p.lee, nr);
	return (int)e;
#endif
}

/* ---- el SSP ---- */
#define S(o) (puerto * 0x1000 + (o))

static void ssp_para(void)
{
	ESC(Z_SSP, S(SSCR1), LEE(Z_SSP, S(SSCR1)) & ~TSRE);
	ESC(Z_SSP, S(SSCR3), LEE(Z_SSP, S(SSCR3)) & ~(TX_EN | RX_EN));
	ESC(Z_SSP, S(SSCR0), LEE(Z_SSP, S(SSCR0)) & ~SSE);
}

/* el SSP «puerto», maestro I2S a 48 kHz: 16 bits en tramas de 64 BCLK (32
 * por canal), con el BCLK de 3,072 MHz sacado de su reloj por el divisor
 * M/N del SHIM (384/3125 de 25 MHz; 4/25 de 19,2). Parado: lo arranca quien llama */
static void ssp_pon(void)
{
	ssp_para();
	ESC(Z_SSP, S(SSCR1), 0x21001DC0);	/* los umbrales de las colas (7 y 7) y la trama por SSCR3-5 */
	ESC(Z_SSP, S(SSCR2), 0);
	ESC(Z_SSP, S(SSCR3), 0x0003C01F);	/* I2S, maestro del reloj y de la trama (sin transmitir aún) */
	ESC(Z_SSP, S(SSCR4), 0x00002000);	/* 64 BCLK por trama */
	ESC(Z_SSP, S(SSCR5), 0x0000003E);	/* y 32 con la trama en alto */
	ESC(Z_SSP, S(SSPSP), 0x00010084);
	ESC(Z_SSP, S(SSTSA), 3);
	ESC(Z_SSP, S(SSRSA), 3);
	ESC(Z_SSP, S(SSSR), 0x00AC0080);	/* los avisos pendientes, borrados */
	ESC(Z_SSP, S(SSCR0), 0x00C0003F);	/* 16 bits, formato PSP, sin interrupciones */
	ESC(Z_SSP, S(SSTO), 0);
	if (reloj_ssp == 19200000) {
		ESC(Z_SHIM, SH_DIVL(puerto), 25);
		ESC(Z_SHIM, SH_DIVH(puerto), 0x60000004);
	} else {
		ESC(Z_SHIM, SH_DIVL(puerto), 3125);
		ESC(Z_SHIM, SH_DIVH(puerto), 0x60000180);
	}
}

static void ssp_dice(const char *cuando)
{
	lpe_apunta("SSP%d (%s): SSCR0 %08Xh SSCR1 %08Xh SSSR %08Xh SSPSP %08Xh SSCR2 %08Xh SSCR3 %08Xh SSCR4 %08Xh SSCR5 %08Xh SFIFOL %08Xh SFIFOTT %08Xh; M/N %08Xh/%08Xh",
		   puerto, cuando, LEE(Z_SSP, S(SSCR0)), LEE(Z_SSP, S(SSCR1)), LEE(Z_SSP, S(SSSR)), LEE(Z_SSP, S(SSPSP)), LEE(Z_SSP, S(SSCR2)),
		   LEE(Z_SSP, S(SSCR3)), LEE(Z_SSP, S(SSCR4)), LEE(Z_SSP, S(SSCR5)), LEE(Z_SSP, S(SFIFOL)), LEE(Z_SSP, S(SFIFOTT)),
		   LEE(Z_SHIM, SH_DIVH(puerto)), LEE(Z_SHIM, SH_DIVL(puerto)));
}

/* a mano: el puerto en marcha con la cola llena de silencio */
static void pio_arranca(void)
{
	int i;

	ESC(Z_SSP, S(SSCR0), LEE(Z_SSP, S(SSCR0)) | SSE);
	for (i = 0; i < 16; i++)
		ESC(Z_SSP, S(SSDR), 0);
	ESC(Z_SSP, S(SSCR3), LEE(Z_SSP, S(SSCR3)) | TX_EN);
}

/* cuántas entradas de la cola se lleva el SSP por segundo (0: no corre): la
 * mejor de cinco medidas de 4 ms (si otra tarea se cuela, la medida sale baja) */
static u32 ssp_mide(void)
{
	u32 mejor = 0, n, k, v;
	u64 t0, t;

	ssp_pon();
	pio_arranca();
	for (v = 0; v < 5; v++) {
		n = 0;
		t0 = ahora_us();
		do {
			for (k = 0; k < 64; k++)
				if (LEE(Z_SSP, S(SSSR)) & TNF) {
					ESC(Z_SSP, S(SSDR), 0);
					n++;
				}
			t = ahora_us();
		} while (t - t0 < 4000);
		k = divide64((u64)n * 1000000, (u32)(t - t0));
		if (k > mejor)
			mejor = k;
	}
	ssp_para();
	return mejor;
}

/* de lo medido: el reloj y la forma de la cola. 0 si no se entiende */
static int ssp_clasifica(u32 ritmo)
{
	if (ritmo >= 85000 && ritmo < 110000)
		reloj_ssp = 25000000, por_trama = 0;	/* 96000: muestras, a 25 MHz */
	else if (ritmo >= 62000 && ritmo < 85000)
		reloj_ssp = 19200000, por_trama = 0;	/* 73728: muestras, a 19,2 MHz con el M/N de 25 */
	else if (ritmo >= 42000 && ritmo < 62000)
		reloj_ssp = 25000000, por_trama = 1;	/* 48000: tramas, a 25 MHz */
	else if (ritmo >= 30000 && ritmo < 42000)
		reloj_ssp = 19200000, por_trama = 1;	/* 36864: tramas, a 19,2 MHz */
	else
		return 0;
	return 1;
}

/* un pitido a mano por el SSP (las interrupciones tapadas mientras: la cola
 * solo guarda 167 microsegundos). Solo para probar */
static void pio_tono(u32 hz, u32 ms)
{
	u32 tramas = 48 * ms, i, f, espera;
	int mal = 0;

	ssp_pon();
	pio_arranca();
	f = tapa();
	for (i = 0; i < tramas && !mal; i++) {
		u32 s = (((i * hz * 2) / 48000) & 1) ? 5000u : (u32)(u16)-5000;
		int veces = por_trama ? 1 : 2;

		while (veces--) {
			for (espera = 0; !(LEE(Z_SSP, S(SSSR)) & TNF); espera++)
				if (espera > 200000) {
					mal = 1;
					break;
				}
			ESC(Z_SSP, S(SSDR), por_trama ? (s | s << 16) : s);
		}
	}
	destapa(f);
	lpe_espera_ms(2);
	ssp_para();
	if (mal)
		lpe_apunta("SSP%d: el pitido a mano se ha quedado sin sitio en la cola (el SSP no corre)", puerto);
}

/* ---- el DMA ---- */
static void dma_dice(const char *cuando)
{
	lpe_apunta("DMA (%s): SAR %08Xh DAR %08Xh LLP %08Xh CTL %08Xh:%08Xh CFG %08Xh:%08Xh; DMA_CFG %Xh CH_EN %Xh; SSSR %08Xh", cuando, LEE(Z_DMA, D_SAR),
		   LEE(Z_DMA, D_DAR), LEE(Z_DMA, D_LLP), LEE(Z_DMA, D_CTL_HI), LEE(Z_DMA, D_CTL_LO), LEE(Z_DMA, D_CFG_HI), LEE(Z_DMA, D_CFG_LO),
		   LEE(Z_DMA, D_CFG), LEE(Z_DMA, D_CH_EN), LEE(Z_SSP, S(SSSR)));
}

static void dma_para(void)
{
	u32 k;

	ESC(Z_SSP, S(SSCR1), LEE(Z_SSP, S(SSCR1)) & ~TSRE);
	if (LEE(Z_DMA, D_CH_EN) & 1) {
		ESC(Z_DMA, D_CFG_LO, LEE(Z_DMA, D_CFG_LO) | 0x500);	/* suspender y vaciar */
		for (k = 0; k < 20 && !(LEE(Z_DMA, D_CFG_LO) & 0x200); k++)
			lpe_espera_ms(1);
	}
	ESC(Z_DMA, D_CH_EN, 0x0100);
	for (k = 0; k < 20 && (LEE(Z_DMA, D_CH_EN) & 1); k++)
		lpe_espera_ms(1);
	ssp_para();
}

/* el canal 0 y el SSP, en marcha sobre el anillo de «mem», en ese modo */
static void dma_arranca(int mem, int modo, u32 hs)
{
	u32 ctl = por_trama ? 0x00104924u : 0x00104912u;	/* de memoria (subiendo) a periférico (fijo), de 32 o de 16 bits */
	u32 dar = DSP(0xA0000 + puerto * 0x1000 + SSDR), i;

	ssp_pon();
	/* el DMAC: de cero, encendido, sin interrupciones, y sus colas repartidas */
	if (LEE(Z_DMA, D_CFG)) {
		ESC(Z_DMA, D_CH_EN, 0xFF00);
		ESC(Z_DMA, D_CFG, 0);
		for (i = 0; i < 10 && LEE(Z_DMA, D_CFG); i++)
			lpe_espera_ms(1);
	}
	ESC(Z_DMA, D_CFG, 1);
	for (i = 0; i < 5; i++)
		ESC(Z_DMA, D_MASK(i), 0xFF00);
	ESC(Z_DMA, D_FIFO(3), 0x00100080);
	ESC(Z_DMA, D_FIFO(2), 0x00100080);
	ESC(Z_DMA, D_FIFO(1), 0x00100080);
	ESC(Z_DMA, D_FIFO(0), 0x04100080);
	if (modo == 0) {
		/* la lista enlazada circular: N_BLOQUES trozos, el último apunta al primero */
		u32 *l = lista[mem];

		for (i = 0; i < N_BLOQUES; i++) {
			l[i * 8 + 0] = an_dma[mem] + i * BLOQUE;
			l[i * 8 + 1] = dar;
			l[i * 8 + 2] = lista_dma[mem] + ((i + 1) % N_BLOQUES) * 32;
			l[i * 8 + 3] = ctl | 0x18000000;
			l[i * 8 + 4] = 0xC0000000 | (BLOQUE / ts_div);
			l[i * 8 + 5] = l[i * 8 + 6] = l[i * 8 + 7] = 0;
		}
		/* el DesignWare toma el primer trozo de la lista; por si este
		 * empezara por lo que dicen sus registros, en ellos va el ÚLTIMO
		 * trozo del anillo: de las dos formas sigue por el primero y da vueltas */
		ESC(Z_DMA, D_LLP, lista_dma[mem]);
		ESC(Z_DMA, D_SAR, an_dma[mem] + (N_BLOQUES - 1) * BLOQUE);
		ESC(Z_DMA, D_DAR, dar);
		ESC(Z_DMA, D_CTL_LO, ctl | 0x18000000);
		ESC(Z_DMA, D_CTL_HI, 0xC0000000 | (BLOQUE / ts_div));
		ESC(Z_DMA, D_CFG_LO, 0x00000003);
	} else {
		/* la recarga automática: un solo trozo, el anillo entero, una y otra vez */
		ESC(Z_DMA, D_LLP, 0);
		ESC(Z_DMA, D_SAR, an_dma[mem]);
		ESC(Z_DMA, D_DAR, dar);
		ESC(Z_DMA, D_CTL_LO, ctl);
		ESC(Z_DMA, D_CTL_HI, 0xC0000000 | (ANILLO / ts_div));
		ESC(Z_DMA, D_CFG_LO, 0xC0000003);
	}
	ESC(Z_DMA, D_CFG_HI, hs << 4);
	ESC(Z_SSP, S(SFIFOTT), 0x00030003);	/* (el umbral de las colas del SSP para pedir al DMA) */
	ESC(Z_DMA, D_CH_EN, 0x0101);
	ESC(Z_SSP, S(SSCR0), LEE(Z_SSP, S(SSCR0)) | SSE);
	ESC(Z_SSP, S(SSCR1), LEE(Z_SSP, S(SSCR1)) | TSRE);
	ESC(Z_SSP, S(SSCR3), LEE(Z_SSP, S(SSCR3)) | TX_EN);
}

/* ¿va? Con el anillo en silencio: la lectura (SAR) tiene que avanzar dentro
 * del anillo al ritmo de 48 kHz y dar la vuelta, con el canal aún en marcha */
static int dma_prueba(int mem, int modo, u32 hs)
{
	static const char *const nm[] = { "la DRAM del DSP", "la memoria del equipo" }, *const nd[] = { "lista enlazada", "recarga automática" };
	u32 sar, antes, base = an_dma[mem], avance = 0, vueltas = 0, fuera = 0, quieto = 0, atras = 0, k, ritmo;
	u64 t0, t;
	int bien;

	if (!an[mem] || (modo == 0 && !lista[mem]))
		return 0;
	memset(an[mem], 0, ANILLO);
	dma_arranca(mem, modo, hs);
	t0 = ahora_us();
	antes = LEE(Z_DMA, D_SAR);
	for (k = 0; k < 60; k++) {
		lpe_espera_ms(10);
		sar = LEE(Z_DMA, D_SAR);
		if (k < 3)
			lpe_apunta("  a los %u ms: SAR %08Xh, CH_EN %Xh, SSSR %08Xh, cola %08Xh", (k + 1) * 10, sar, LEE(Z_DMA, D_CH_EN), LEE(Z_SSP, S(SSSR)),
				   LEE(Z_SSP, S(SFIFOL)));
		if (sar < base || sar >= base + ANILLO)
			fuera++;
		else if (sar < antes && antes >= base + ANILLO * 3 / 4 && sar < base + ANILLO / 4)
			vueltas++, avance += ANILLO + sar - antes;	/* del final al principio: una vuelta */
		else if (sar < antes)
			atras++;				/* hacia atrás por en medio: eso no es dar vueltas */
		else
			avance += sar - antes;
		if (sar == antes && ++quieto >= 8)
			break;			/* 80 ms sin moverse: no va */
		if (sar != antes)
			quieto = 0;
		antes = sar;
		if (vueltas >= 1 && k >= 40)
			break;
	}
	t = ahora_us();
	ritmo = (u32)(t - t0) ? divide64((u64)avance * 1000000, (u32)(t - t0)) : 0;
	bien = vueltas >= 1 && !fuera && !atras && (LEE(Z_DMA, D_CH_EN) & 1) && ritmo > 160000 && ritmo < 225000;
	lpe_apunta("DMA: el anillo en %s, con %s, handshake %u, los trozos contados en %s: %s (la lectura avanza %u octetos por segundo; hacen falta 192000; vueltas: %u; fuera del anillo: %u veces; hacia atrás: %u)",
		   nm[mem], nd[modo], hs, ts_div == 1 ? "octetos" : "transferencias", bien ? "VA" : "no va", ritmo, vueltas, fuera, atras);
	visto_raro |= fuera || atras;
	if (!bien)
		dma_dice("al no ir");
	if (LEE(Z_SSP, S(SSSR)) & TUR)
		lpe_apunta("  (la cola del SSP se ha quedado vacía alguna vez: TUR)");
	dma_para();
	return bien;
}

/* ---- la tarjeta, para servicio.c ---- */
static int lpe_empezar(void)
{
	if (!dma_va)
		return 0;
	dma_arranca(dma_mem, dma_modo, dma_hs);
	lpe_espera_ms(2);
	dma_dice("en marcha");
	guarda_registro();
	return (LEE(Z_DMA, D_CH_EN) & 1) != 0;
}

static u32 lpe_posicion(void)
{
	u32 sar = LEE(Z_DMA, D_SAR), base = an_dma[dma_mem];

	if (sar < base || sar >= base + ANILLO)
		return 0;
	return sar - base;
}

static void lpe_cada_vez(void)
{
}

static void salidas(void)
{
	int j = rt5640_jack(), enchufado;

	if (j != jack_visto) {
		lpe_apunta("jack: el bit 4 de BFh del códec vale %d (antes, %d)%s", j, jack_visto,
			   con_jack ? "" : ": apunte si en este momento hay auriculares enchufados o no");
		jack_visto = j;
	}
	if (!con_jack || j < 0)
		return;
	enchufado = con_jack == 1 ? j == 0 : j == 1;
	estado.detecta = 1;
	if ((u32)enchufado != estado.auriculares) {
		estado.auriculares = enchufado;
		estado.salida = enchufado ? SALIDA_AURICULARES : SALIDA_ALTAVOZ;
		estado_cambiado = 1;
	}
	if (enchufado == alt_puesto) {
		rt5640_altavoces(!enchufado);
		alt_puesto = !enchufado;
		lpe_apunta("jack: auriculares %s: los altavoces, %s", enchufado ? "enchufados" : "quitados", enchufado ? "callados" : "encendidos");
	}
}

/* cada medio segundo: que el DMA siga dando vueltas, la cola del SSP y el jack */
static void lpe_vigilar(void)
{
	static u32 dichos;

	if (dma_va && !(LEE(Z_DMA, D_CH_EN) & 1)) {
		rearranques++;
		if (rearranques <= 5) {
			dma_dice("se había parado");
			lpe_apunta("DMA: el canal se había parado: en marcha otra vez (%u veces)", rearranques);
		}
		dma_para();
		dma_arranca(dma_mem, dma_modo, dma_hs);
	}
	if (LEE(Z_SSP, S(SSSR)) & TUR) {
		ESC(Z_SSP, S(SSSR), TUR);
		vacios++;
		if (vacios == 1 || vacios == 10 || vacios == 100)
			lpe_apunta("SSP%d: la cola de salida se ha quedado vacía %u veces", puerto, vacios);
	}
	salidas();
	if (reg_n != dichos) {
		dichos = reg_n;
		guarda_registro();
	}
}

static void lpe_callar(void)
{
	rt5640_apaga();
	if (dma_va)
		dma_para();
	else
		ssp_para();
	lpe_apunta("callado (para apagar)");
	guarda_registro();
}

/* ---- buscarlo y ponerlo en marcha ---- */
static int ini_n(const char *clave, int si_no)
{
	char v[16];

	if (!h_ini(ini_texto, clave, v, sizeof v) || v[0] < '0' || v[0] > '9')
		return si_no;
	return v[0] - '0';
}

/* la función de una patilla de GPSCORE (los 3 bits bajos de su CONF0): se
 * dice. La BIOS la deja puesta para su sistema (que suena por ahí): no se
 * cambia, salvo con «lpe_patillas=1» en SONIDO.INI (entonces, si no es la 1,
 * que es la del SSP según el controlador de patillas de Linux, se pone) */
static int forzar_patillas;

static void patilla(const char *que, u32 conf0)
{
	u32 v = LEE(Z_SCORE, conf0);

	if ((v & 7) != 1 && forzar_patillas) {
		ESC(Z_SCORE, conf0, (v & ~7u) | 1);
		lpe_apunta("patilla %s (GPSCORE +%03Xh): CONF0 %08Xh, función %u: se pone la 1 (ahora %08Xh)", que, conf0, v, v & 7, LEE(Z_SCORE, conf0));
	} else
		lpe_apunta("patilla %s (GPSCORE +%03Xh): CONF0 %08Xh, función %u%s; su valor, %08Xh", que, conf0, v, v & 7,
			   (v & 7) == 1 ? " (la del SSP)" : " (NO es la 1: no se toca; «lpe_patillas=1» la pone)", LEE(Z_SCORE, conf0 + 8));
}

static void patillas_ssp(int p)
{
	if (p == 0) {
		patilla("SSP0 (1 de 4)", 0x220);
		patilla("SSP0 (2 de 4)", 0x250);
		patilla("SSP0 (3 de 4)", 0x240);
		patilla("SSP0 (4 de 4)", 0x260);
	} else {
		patilla("SSP2 reloj", 0x0D0);
		patilla("SSP2 trama", 0x0C0);
		patilla("SSP2 entrada", 0x0F0);
		patilla("SSP2 salida", 0x0E0);
	}
}

#ifndef LPE_SIM
static int pon_zonas(void)
{
	zona[Z_SHIM] = registros(ficha.base0 + 0x140000, 0x1000);
	zona[Z_SSP] = registros(ficha.base0 + 0x0A0000, 0x3000);
	zona[Z_DMA] = registros(ficha.base0 + 0x098000, 0x1000);
	zona[Z_CFG] = ficha.base1 ? registros(ficha.base1, 0x1000) : 0;
	zona[Z_PMC] = ficha.pmc ? registros(ficha.pmc, 0x1000) : 0;
	zona[Z_SCORE] = registros(0xFED0C000, 0x1000);
	zona[Z_SUS] = registros(0xFED0E000, 0x1000);
	an[0] = registros(ficha.base0 + 0x100000, ANILLO);
	lista[0] = registros(ficha.base0 + 0x110000, 0x1000);
	an_dma[0] = DSP(0x100000);
	lista_dma[0] = DSP(0x110000);
	an[1] = dma(ANILLO / 4096, &an_dma[1], 0);
	lista[1] = dma(1, &lista_dma[1], 0);
	/* (el DMA del LPE solo llega a los 2 GB de abajo) */
	if (an[1] && (an_dma[1] >= 0x7FF00000u || !lista[1] || lista_dma[1] >= 0x7FF00000u))
		an[1] = 0;
	return zona[Z_SHIM] && zona[Z_SSP] && zona[Z_DMA] && zona[Z_SCORE] && zona[Z_SUS];
}
#else
static int pon_zonas(void)
{
	an[0] = sim_memoria(0, &an_dma[0]);
	lista[0] = (u32 *)sim_memoria(1, &lista_dma[0]);
	an[1] = sim_memoria(2, &an_dma[1]);
	lista[1] = (u32 *)sim_memoria(3, &lista_dma[1]);
	return 1;
}
#endif

/* ¿se puede escribir y leer en la DRAM del DSP desde aquí? */
static int dram_va(void)
{
	volatile u32 *a = (volatile u32 *)an[0], *l = (volatile u32 *)lista[0];
	int bien;

	if (!a || !l)
		return 0;
	a[0] = 0xA55A1234;
	a[ANILLO / 4 - 1] = 0x5AA5EDCB;
	l[0] = 0x0BADCAFE;
	bien = a[0] == 0xA55A1234 && a[ANILLO / 4 - 1] == 0x5AA5EDCB && l[0] == 0x0BADCAFE;
	a[0] = a[ANILLO / 4 - 1] = l[0] = 0;
	return bien && a[0] == 0;
}

static void error_(const char *que)
{
	formatear(estado.detalle, sizeof estado.detalle, "%s", que);
	formatear(estado.nombre, sizeof estado.nombre, "Intel LPE (Bay Trail)");
	lpe_apunta("NO VA: %s", que);
	guarda_registro();
}

int lpe_buscar(struct tarjeta *t)
{
	static const u32 hs_de[3][2] = { { 1, 0 }, { 3, 2 }, { 5, 4 } };	/* la transmisión de cada SSP, y la otra por si van al revés */
	char codec[48];
	u32 v, ritmo, k;
	int r, prueba, mem, modo, h, dram, i, u;

#ifdef LPE_SIM
	r = sim_ficha(&ficha);
#else
	r = (int)sc(SC_LPE, 0, (u32)&ficha, sizeof ficha);
#endif
	if (r != 1 || ficha.version != 1) {
		if (r == 0 && (ficha.hay & 1))
			h_apunta("LPE: hay LPE, pero no su códec por I2C (mire ARRANQUE.TXT: «lpe:»)");
		return 0;
	}
	reg_n = 0;
	reg_t0 = ahora_us();
	rearranques = vacios = 0;
	jack_visto = -2;
	alt_puesto = 1;
	dma_va = 0;
	lpe_apunta("LPE: %s en %08Xh (configuración PCI en %08Xh), %u interrupciones%s; códec %s en la I2C%u, %02Xh; PMC en %08Xh", ficha.hid_lpe, ficha.base0,
		   ficha.base1, ficha.n_irq, ficha.cr ? " (Bay Trail-CR)" : "", ficha.hid_codec, ficha.i2c_uid, ficha.esclavo, ficha.pmc);
	if (!pon_zonas()) {
		error_("no se pueden poner a la vista los registros del LPE");
		return 0;
	}
	prueba = ini_n("lpe_prueba", 0);
	forzar_patillas = ini_n("lpe_patillas", 0);
	con_jack = ini_n("lpe_jack", 0);
	puerto = ficha.cr ? 0 : 2;
	if ((i = ini_n("lpe_ssp", 9)) == 0 || i == 2)
		puerto = i;
	/* 1. el LPE, a D0, con la memoria y el DMA permitidos */
#ifndef LPE_SIM
	if (zona[Z_CFG])
#endif
	{
		v = LEE(Z_CFG, 0x84);
		lpe_apunta("LPE: PMCSR %08Xh (D%u), orden PCI %04Xh, identificador %08Xh", v, v & 3, LEE(Z_CFG, 0x04) & 0xFFFF, LEE(Z_CFG, 0x00));
		if (v & 3) {
			ESC(Z_CFG, 0x84, v & ~3u);
			lpe_espera_ms(10);
			lpe_apunta("LPE: estaba dormido: a D0 (PMCSR ahora %08Xh)", LEE(Z_CFG, 0x84));
		}
		v = LEE(Z_CFG, 0x04);
		if ((v & 6) != 6) {
			ESC(Z_CFG, 0x04, v | 6);
			lpe_apunta("LPE: orden PCI: se permiten la memoria y el DMA (ahora %04Xh)", LEE(Z_CFG, 0x04) & 0xFFFF);
		}
	}
	lpe_apunta("SHIM: CSR %08Xh PISR %08Xh PIMR %08Xh ISRX %08Xh IMRX %08Xh CLKCTL %08Xh; M/N del SSP0 %08Xh/%08Xh, del SSP2 %08Xh/%08Xh", LEE(Z_SHIM, SH_CSR),
		   LEE(Z_SHIM, SH_PISR), LEE(Z_SHIM, SH_PIMR), LEE(Z_SHIM, SH_ISRX), LEE(Z_SHIM, SH_IMRX), LEE(Z_SHIM, SH_CLKCTL), LEE(Z_SHIM, SH_DIVH(0)),
		   LEE(Z_SHIM, SH_DIVL(0)), LEE(Z_SHIM, SH_DIVH(2)), LEE(Z_SHIM, SH_DIVL(2)));
	if (LEE(Z_SHIM, SH_CSR) == 0xFFFFFFFF && LEE(Z_SSP, SSCR0) == 0xFFFFFFFF) {
		error_("los registros del LPE no contestan (todo FFh): sin corriente o sin reloj");
		return 0;
	}
	/* (sus interrupciones del SSP no se usan: tapadas) */
	ESC(Z_SHIM, SH_IMRX, LEE(Z_SHIM, SH_IMRX) | 0x38);
	/* 2. el reloj del códec: PLT_CLK3 del PMC, forzado y a 19,2 MHz */
#ifndef LPE_SIM
	if (zona[Z_PMC])
#endif
	{
		v = LEE(Z_PMC, 0x6C);
		ESC(Z_PMC, 0x6C, (v & ~7u) | 5);
		lpe_apunta("PMC: los relojes PLT_CLK0 a 5: %Xh %Xh %Xh %Xh %Xh %Xh; el 3 (MCLK del códec) estaba en %Xh: forzado a 19,2 MHz (ahora %Xh)", LEE(Z_PMC, 0x60),
			   LEE(Z_PMC, 0x64), LEE(Z_PMC, 0x68), v, LEE(Z_PMC, 0x70), LEE(Z_PMC, 0x74), v, LEE(Z_PMC, 0x6C));
	}
	patilla("PLT_CLK3 (MCLK)", 0x680);
	lpe_espera_ms(20);
	/* 3. el códec */
	if (!rt5640_identifica(codec, sizeof codec)) {
		formatear(estado.codec, sizeof estado.codec, "%s", codec);
		error_(codec);
		return 0;
	}
	formatear(estado.codec, sizeof estado.codec, "%s (I2C%u, %02Xh)", codec, ficha.i2c_uid, ficha.esclavo);
	if (rt5640_enciende(19200000, 1)) {
		error_("el códec no se deja programar por I2C");
		return 0;
	}
	rt5640_jack_prepara();
	/* (las patillas de la interrupción del códec y de los auriculares: solo se dicen) */
	lpe_apunta("patillas (GPSUS): la del códec %08Xh = %08Xh; las del AMCR: %08Xh = %08Xh y %08Xh = %08Xh", ficha.pad_int,
		   ficha.pad_int ? LEE(Z_SUS, ficha.pad_int & 0xFFF) : 0, ficha.am_pad[0], ficha.am_pad[0] ? LEE(Z_SUS, ficha.am_pad[0] & 0xFFF) : 0,
		   ficha.am_pad[1], ficha.am_pad[1] ? LEE(Z_SUS, ficha.am_pad[1] & 0xFFF) : 0);
	/* 4. el SSP: sus patillas, y a qué ritmo corre */
	reloj_ssp = 25000000;
	por_trama = 0;
	if (prueba) {
		/* la memoria de prueba: los dos puertos, medidos, y pitidos a mano:
		 * 1 y 2 por el SSP0 (altavoces, auriculares); 3 y 4 por el SSP2 */
		int mio = puerto, n = 0;

		for (i = 0; i < 2; i++) {
			puerto = i ? 2 : 0;
			patillas_ssp(puerto);
			reloj_ssp = 25000000;
			ritmo = ssp_mide();
			lpe_apunta("SSP%d: a mano, su cola se vacía a %u entradas por segundo (96000 o 48000: reloj de 25 MHz; 73728 o 36864: de 19,2)", puerto, ritmo);
			ssp_dice("medido");
			if (!ssp_clasifica(ritmo)) {
				lpe_apunta("SSP%d: no corre (o no se entiende su ritmo): sin pitidos por él", puerto);
				n += 2;
				continue;
			}
			for (h = 0; h < 2; h++) {
				n++;
				rt5640_altavoces(h == 0);
				rt5640_auriculares(h == 1);
				lpe_espera_ms(300);
				lpe_apunta("PRUEBA: %d pitido(s) por el SSP%d y %s", n, puerto, h ? "los AURICULARES" : "los ALTAVOCES");
				for (k = 0; k < (u32)n; k++) {
					pio_tono(880, 180);
					lpe_espera_ms(180);
				}
				rt5640_altavoces(0);
				rt5640_auriculares(0);
				lpe_espera_ms(500);
			}
		}
		puerto = mio;
		guarda_registro();
	}
	patillas_ssp(puerto);
	reloj_ssp = 25000000;
	ritmo = ssp_mide();
	lpe_apunta("SSP%d: su cola se vacía a %u entradas por segundo", puerto, ritmo);
	if (!ssp_clasifica(ritmo)) {
		/* ese puerto no corre: el otro (el SSP0 y el SSP2 son los que se usan para el códec) */
		ssp_dice("no corre");
		puerto = puerto ? 0 : 2;
		patillas_ssp(puerto);
		reloj_ssp = 25000000;
		ritmo = ssp_mide();
		lpe_apunta("SSP%d (el otro): su cola se vacía a %u entradas por segundo", puerto, ritmo);
		if (!ssp_clasifica(ritmo)) {
			ssp_dice("no corre");
			error_("el SSP del LPE no corre (su cola no se vacía): sin reloj");
			return 0;
		}
	}
	if (reloj_ssp != 25000000) {
		/* con el divisor de 19,2 MHz tiene que dar 96000 o 48000 */
		ritmo = ssp_mide();
		lpe_apunta("SSP%d: su reloj es de 19,2 MHz: con el divisor 4/25, %u entradas por segundo", puerto, ritmo);
	}
	lpe_apunta("SSP%d: reloj de %u Hz; cada entrada de la cola es %s", puerto, reloj_ssp, por_trama ? "una trama (los dos canales)" : "una muestra");
	ssp_dice("listo");
	/* 5. el códec, sonando por las dos salidas (hasta saber cómo dice lo del jack) */
	r = rt5640_altavoces(1) | rt5640_auriculares(1);
	if (r || rt5640_fallos())
		lpe_apunta("códec: %d transferencias I2C han fallado al encender las salidas", rt5640_fallos());
	rt5640_vuelca("listo");
	/* 6. el DMA: se prueba hasta dar con un modo que dé vueltas */
	dram = dram_va();
	lpe_apunta("DRAM del DSP: %s desde aquí (CSR %08Xh)", dram ? "se puede escribir y leer" : "NO se puede escribir", LEE(Z_SHIM, SH_CSR));
	visto_raro = 0;
	for (u = 0; u < 2 && !dma_va; u++) {
	/* (la segunda vuelta, solo si la lectura se salía del anillo o iba hacia
	 * atrás: el largo de los trozos, contado en transferencias y no en octetos) */
	if (u == 1 && !visto_raro)
		break;
	ts_div = u ? (por_trama ? 4 : 2) : 1;
	for (i = 0; i < 2 && !dma_va; i++) {
		for (mem = 0; mem < 2 && !dma_va; mem++) {
			if (mem == 0 && !dram)
				continue;
			if (mem == 1 && i == 1)
				continue;	/* (la del equipo ya se ha probado) */
			for (h = 0; h < 2 && !dma_va; h++)
				for (modo = 0; modo < 2 && !dma_va; modo++)
					if (dma_prueba(mem, modo, hs_de[puerto][h])) {
						dma_va = 1;
						dma_mem = mem;
						dma_modo = modo;
						dma_hs = hs_de[puerto][h];
					}
		}
		if (!dma_va && i == 0 && !dram) {
			/* la DRAM, con el DSP fuera del reinicio y parado (como para cargarle su programa) */
			v = LEE(Z_SHIM, SH_CSR);
			ESC(Z_SHIM, SH_CSR, v | 7);
			lpe_espera_ms(1);
			ESC(Z_SHIM, SH_CSR, (LEE(Z_SHIM, SH_CSR) | 6) & ~1u);
			lpe_espera_ms(1);
			dram = dram_va();
			lpe_apunta("DRAM del DSP: con el DSP fuera del reinicio y parado (CSR %08Xh -> %08Xh): %s", v, LEE(Z_SHIM, SH_CSR),
				   dram ? "ya se puede escribir" : "sigue sin poderse escribir");
			if (!dram)
				break;
		} else
			break;
	}
	}
	guarda_registro();
	if (!dma_va) {
		error_("el DMA del LPE no da vueltas en ningún modo (mire SONIDO.LOG)");
		rt5640_apaga();
		return 0;
	}
	anillo = an[dma_mem];
	anillo_fis = an_dma[dma_mem];
	hz_salida = 48000;
	estado.tarjeta = TARJETA_LPE;
	estado.pci = 0xFFFFFFFF;
	estado.memoria = ficha.base0;
	estado.irq = ficha.irq0;
	estado.salida = SALIDA_ALTAVOZ;
	estado.detecta = 0;
	formatear(estado.nombre, sizeof estado.nombre, "Intel LPE (Bay Trail), SSP%d", puerto);
	formatear(estado.detalle, sizeof estado.detalle, "48000 Hz, 16 bits; sin firmware: DMA en %s, %s", dma_mem ? "RAM" : "la DRAM", dma_modo ? "recarga" : "lista");
	lpe_apunta("EN MARCHA: SSP%d, DMA con el anillo en %s y %s, handshake %u%s", puerto, dma_mem ? "la memoria del equipo" : "la DRAM del DSP",
		   dma_modo ? "recarga automática" : "lista enlazada", dma_hs, ts_div == 1 ? "" : " (los trozos, en transferencias)");
	t->empezar = lpe_empezar;
	t->posicion = lpe_posicion;
	t->cada_vez = lpe_cada_vez;
	t->vigilar = lpe_vigilar;
	t->callar = lpe_callar;
	guarda_registro();
	return 1;
}
