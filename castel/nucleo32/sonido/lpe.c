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
 *
 * (SONIDO-3, 06/12/2026) QUE EL SONIDO NO PUEDA PARAR EL EQUIPO. La Sonido-2
 * dejó el Acer One 10 clavado al salir el escritorio (un chasquido, ningún
 * pitido, la flecha quieta) y no quedó escrito dónde. Desde ahora:
 *  - LA CAJA NEGRA (\SONIDO.PAS): antes de cada paso que toca el equipo se
 *    escribe en el disco cuál es («curso=...») y el registro hasta ahí
 *    (\SONIDO.LOG). Si el equipo se queda clavado, al arrancar otra vez se ve
 *    el paso que estaba a medias: se apunta («clavado=...»), el registro de
 *    esa vez se guarda aparte (\SONIDO.CLV) y ESE PASO YA NO SE HACE (si es
 *    de los que no se pueden saltar, el LPE se deja y se dice): el equipo
 *    llega al escritorio y el informe se puede mandar. A los cuatro pasos
 *    clavados, el LPE no se intenta más. Borrar \SONIDO.PAS lo olvida todo;
 *  - ninguna espera sin tope: lo que se mide, con tope de tiempo Y de
 *    vueltas; todo lpe_buscar, con un plazo (45 s); el códec que deja de
 *    contestar tres veces seguidas se da por perdido (rt5640.c);
 *  - los pitidos a mano ya no tapan las interrupciones 180 ms cada uno: van
 *    en tramos de 8 ms como mucho (menos que un tic del reloj; medidos con
 *    el contador de ciclos, que no depende de las interrupciones), con las
 *    interrupciones abiertas entre tramo y tramo, y con plazo. Antes, si el SSP se llevaba la cola más
 *    despacio de lo medido (el divisor de 19,2 MHz se estrenaba ahí, sin
 *    medir), el equipo se quedaba sordo y ciego minutos u horas;
 *  - si los registros dejan de contestar (todo FFh), se deja.
 *  - el DMA con el anillo en la memoria del equipo, solo con la recarga
 *    automática (ahí solo LEE del anillo): la lista enlazada, que el DMA lee
 *    y escribe, solo en la DRAM del DSP; y no se reprograma un canal que no
 *    se ha parado.
 * SONIDO.INI: lpe_ram=0 (no probar el DMA con el anillo en la memoria del
 * equipo; 1: sin la lista enlazada), lpe_dma=0 (no probar el DMA:
 * solo los pitidos a mano).
 *
 * (SONIDO-SOF, 09/12/2026) EL CAMINO BUENO ES CON FIRMWARE. Lo de arriba (el
 * SSP y el DMA a mano, con el DSP parado) no llegó a sonar en el Acer One 10
 * en las memorias Sonido-2 a 6: ese DMA es del DSP y se para tras su primera
 * vuelta. Si está \HISPA\FIRMWARE\SOF-BYT.RI (el firmware libre Sound Open
 * Firmware), tras encender el códec se carga en el DSP y es él quien lleva
 * el SSP y el DMA (sof.c; con_sof() aquí). Lo de arriba queda para cuando no
 * está el fichero. SONIDO.INI: lpe_sof=0 (no usar SOF), sof_tono=1.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifdef LPE_SIM
#include "lpe_sim.h"
#else
#include "sonido.h"
#include "lpe.h"
#include "cripto.h"
#endif

/* ---- las zonas de registros ---- */
enum { Z_SHIM, Z_SSP, Z_DMA, Z_CFG, Z_PMC, Z_SCORE, Z_SUS, N_ZONAS };
#ifdef LPE_SIM
#define LEE(z, o) sim_lee(z, o)
#define ESC(z, o, v) sim_escribe(z, o, v)
#define ahora_us() sim_us()
static u32 tapa(void) { sim_tapa(1); return 0; }
static void destapa(u32 f) { (void)f; sim_tapa(0); }
static u64 ciclos(void) { return sim_ciclos(); }
#else
static volatile u8 *zona[N_ZONAS];
#define LEE(z, o) (*(volatile u32 *)(zona[z] + (o)))
#define ESC(z, o, v) (*(volatile u32 *)(zona[z] + (o)) = (v))
#define ahora_us() h_reloj_us()
static u32 tapa(void) { return cli_(); }
static void destapa(u32 f) { sti_(f); }
/* el contador de ciclos del procesador: corre también con las interrupciones tapadas (el reloj del núcleo, no) */
static u64 ciclos(void)
{
	u32 a, d;

	__asm__ __volatile__("rdtsc" : "=a"(a), "=d"(d));
	return (u64)d << 32 | a;
}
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
/* ((SONIDO-6) los registros de cada canal, de 58h en 58h: en el Acer el canal
 * 0, una vez parado tras su primera vuelta, no se dejaba apagar ni apagando
 * el DMAC entero; si pasa, se sigue con el canal siguiente) */
static u32 canal;
#define D_SAR (0x00 + canal * 0x58)
#define D_DAR (0x08 + canal * 0x58)
#define D_LLP (0x10 + canal * 0x58)
#define D_CTL_LO (0x18 + canal * 0x58)
#define D_CTL_HI (0x1C + canal * 0x58)
#define D_CFG_LO (0x40 + canal * 0x58)
#define D_CFG_HI (0x44 + canal * 0x58)
#define CH_BIT (1u << canal)
#define CH_ON (0x0101u << canal)
#define CH_OFF (0x0100u << canal)
#define D_MASK(k) (0x310 + (k) * 8)
#define D_RAW(k) (0x2C0 + (k) * 8)	/* lo pendiente sin tapar: 0 fin de la transferencia, 1 fin de un trozo, 2 y 3 origen y destino, 4 error */
#define D_CLEAR(k) (0x338 + (k) * 8)	/* y para borrarlo */
#define D_CFG 0x398
#define D_CH_EN 0x3A0
#define D_FIFO(k) (0x400 + (k) * 4)

#define DSP(off) (0xFF200000u + (off))	/* una dirección de la zona 0, vista por el DSP y su DMA */
#define BLOQUE 2048u			/* los trozos de la lista enlazada */
#define N_BLOQUES (ANILLO / BLOQUE)

/* (SONIDO-3) los pasos de la caja negra (su número queda en \SONIDO.PAS) */
enum {
	P_ZONAS = 2, P_D0 = 3, P_SHIM = 4, P_RELOJ = 5, P_CODEC = 6, P_CODEC_ENCIENDE = 7, P_JACK = 8,
	P_SSP = 10,		/* + el puerto: medir a qué ritmo corre */
	P_PITIDO = 20,		/* + el número de pitidos (1 a 4) */
	P_SALIDAS = 30, P_DRAM = 31, P_DSP = 32,
	P_TONO = 33,		/* (SONIDO-5) un tono largo por el DMA, con el modo elegido */
	P_DMA = 40,		/* + trozos * 16 + memoria * 8 + handshake * 4 + modo (0 lista, 1 recarga, 2 recarga con borrado) */
	P_MARCHA = 80,		/* el DMA y el SSP, ya para sonar */
	P_SONANDO = 81		/* los tres primeros segundos sonando */
};
#define PLAZO_US 75000000u		/* lo más que tarda lpe_buscar */

static u64 limite;			/* la hora en que se acaba el plazo */
static int vigiladas;			/* las veces que se ha vigilado desde que suena */
static int lpe_dejado;			/* el LPE ha dejado de contestar: no se toca más */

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

static int arch_escribe(const char *nombre, const char *d, u32 n);

static void guarda_registro(void)
{
	if (reg_n == reg_guardado)
		return;
	if (arch_escribe("SONIDO.LOG", reg_t, reg_n) == 0)
		reg_guardado = reg_n;
}

/* ---- (SONIDO-3) la caja negra: \SONIDO.PAS ----
 * Un texto corto, de líneas «clavado=N lo que era» (los pasos en los que el
 * equipo se quedó clavado otras veces: no se repiten) y, mientras se hace
 * un paso, «curso=N lo que es». Se escribe ANTES de cada paso. */
#define MAX_CLAVADOS 4			/* con tantos, el LPE no se intenta más */
#define N_PASOS 128
static u8 vetado[N_PASOS];
static char pas_t[1400];		/* las líneas «clavado=» (lo que se conserva) */
static u32 pas_n, clavados;
static int caja_abierta, paso_en_curso, clava_en = -1, ultimo_clavado = -1;
static char ultimo_que[100];

static int arch_lee(const char *nombre, char *d, u32 cabe)
{
#ifdef LPE_SIM
	return sim_archivo(nombre, d, cabe, 0);
#else
	char r[64];

	h_ruta(r, sizeof r, nombre);
	return h_lee_archivo(r, d, cabe);
#endif
}

static int arch_escribe(const char *nombre, const char *d, u32 n)
{
#ifdef LPE_SIM
	return sim_archivo(nombre, (char *)d, n, 1);
#else
	char r[64];

	h_ruta(r, sizeof r, nombre);
	return h_escribe_archivo(r, d, n);
#endif
}

static void caja_guarda(const char *curso)
{
	static char t[1700];
	u32 n;

	n = formatear(t, sizeof t, "Hispa-Pentium: la caja negra del sonido (SONIDO.BIN). Dice en qué paso estaba; si el equipo se queda clavado, al arrancar otra vez ese paso se salta. Borrarla lo olvida.\r\n");
	if (pas_n) {
		memcpy(t + n, pas_t, pas_n);
		n += pas_n;
	}
	if (curso)
		n += formatear(t + n, sizeof t - n, "curso=%s\r\n", curso);
	else
		n += formatear(t + n, sizeof t - n, "sin nada a medias\r\n");
	arch_escribe("SONIDO.PAS", t, n);
}

/* al empezar: lo que dice la caja de las otras veces. Se puede llamar más de una vez */
void lpe_caja_abre(void)
{
	static char t[1700], viejo[28000];
	char *p, *f;
	int n, id, i, k;

	if (caja_abierta)
		return;
	caja_abierta = 1;
	pas_n = clavados = 0;
	memset(vetado, 0, sizeof vetado);
	n = arch_lee("SONIDO.PAS", t, sizeof t - 1);
	if (n <= 0)
		return;
	t[n] = 0;
	for (p = t; *p; p = f) {
		int curso;

		for (f = p; *f && *f != '\n'; f++)
			;
		if (*f)
			*f++ = 0;
		curso = !memcmp(p, "curso=", 6);
		if (!curso && memcmp(p, "clavado=", 8))
			continue;
		p += curso ? 6 : 8;
		for (id = 0, i = 0; p[i] >= '0' && p[i] <= '9' && i < 4; i++)
			id = id * 10 + p[i] - '0';
		if (!i || id <= 0 || id >= N_PASOS)
			continue;
		for (k = 0; p[k] >= ' ' || (u8)p[k] >= 0x80; k++)
			;
		p[k] = 0;
		if (vetado[id])
			continue;
		vetado[id] = 1;
		clavados++;
		if (pas_n + k + 12 < sizeof pas_t)
			pas_n += formatear(pas_t + pas_n, sizeof pas_t - pas_n, "clavado=%s\r\n", p);
		if (curso) {
			ultimo_clavado = id;
			formatear(ultimo_que, sizeof ultimo_que, "%s", p);
		}
	}
	if (ultimo_clavado >= 0) {
		/* el registro de la vez que se clavó, aparte (el de ahora lo pisa) */
		n = arch_lee("SONIDO.LOG", viejo, sizeof viejo);
		if (n > 0)
			arch_escribe("SONIDO.CLV", viejo, n);
		caja_guarda(0);
	}
}

/* ¿se quedó clavado el equipo otra vez en el paso «id»? */
int lpe_vetado(int id)
{
	return id > 0 && id < N_PASOS && vetado[id];
}

/* antes de un paso que toca el equipo: se dice y se escribe en el disco. 0
 * si ese paso clavó el equipo otra vez (no se hace) */
int lpe_paso(int id, const char *f, ...)
{
	char que[100], l[120];
	__builtin_va_list va;

	__builtin_va_start(va, f);
	vformatear(que, sizeof que, f, va);
	__builtin_va_end(va);
	if (lpe_vetado(id)) {
		lpe_apunta("PASO %d (%s): NO SE HACE: el equipo se quedó clavado ahí otra vez (lo dice SONIDO.PAS)", id, que);
		return 0;
	}
	lpe_apunta("PASO %d: %s", id, que);
	if (!caja_abierta)
		return 1;
	formatear(l, sizeof l, "%d %s", id, que);
	guarda_registro();
	caja_guarda(l);
	paso_en_curso = id;
	if (id == clava_en) {
		/* (solo en las pruebas, con el LPE de mentira del núcleo: «lpe_clava=N»
		 * en SONIDO.INI) el equipo clavado en este paso, como el Acer */
		lpe_apunta("PRUEBA: lpe_clava=%d: el equipo se queda clavado aquí, a propósito", id);
		guarda_registro();
#ifdef LPE_SIM
		sim_clavado();
#else
		tapa();
		for (;;)
			;
#endif
	}
	return 1;
}

/* ya no hay nada a medias (acabado, bien o mal) */
void lpe_paso_fin(void)
{
	if (!caja_abierta || !paso_en_curso)
		return;
	paso_en_curso = 0;
	guarda_registro();
	caja_guarda(0);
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

/* ---- (SONIDO-SOF) lo que usa sof.c ---- */
#ifndef LPE_SIM
/* la zona del LPE que usa sof.c, a trozos: el núcleo da 16 páginas como mucho
 * de una vez (la llamada 197) y 16 trozos en total. La IRAM (80 K) son dos;
 * la DRAM (160 K), tres (el primero es an[0], que ya está a la vista); el
 * SHIM es zona[Z_SHIM]; y el buzón */
static struct { u32 desde, oct; volatile u8 *v; } tr_bar[7] = {
	{ 0x0C0000, 0x10000, 0 }, { 0x0D0000, 0x04000, 0 }, { 0x100000, 0x10000, 0 }, { 0x110000, 0x10000, 0 },
	{ 0x120000, 0x08000, 0 }, { 0x140000, 0x01000, 0 }, { 0x144000, 0x01000, 0 }
};
static int bar_puesto;

static int pon_bar(void)
{
	int k;

	if (bar_puesto)
		return 1;
	tr_bar[2].v = (volatile u8 *)an[0];
	tr_bar[5].v = zona[Z_SHIM];
	for (k = 0; k < 7; k++) {
		if (!tr_bar[k].v)
			tr_bar[k].v = registros(ficha.base0 + tr_bar[k].desde, tr_bar[k].oct);
		if (!tr_bar[k].v) {
			lpe_apunta("SOF: no se puede poner a la vista el trozo %06Xh (%u octetos) del LPE", tr_bar[k].desde, tr_bar[k].oct);
			return 0;
		}
	}
	bar_puesto = 1;
	return 1;
}

static volatile u32 *en_bar(u32 off)
{
	int k;

	for (k = 0; bar_puesto && k < 7; k++)
		if (off >= tr_bar[k].desde && off - tr_bar[k].desde <= tr_bar[k].oct - 4)
			return (volatile u32 *)(tr_bar[k].v + (off - tr_bar[k].desde));
	return 0;
}
#endif
u32 lpe_bar_lee(u32 off)
{
#ifdef LPE_SIM
	return sim_bar_lee(off);
#else
	volatile u32 *p = en_bar(off);

	return p ? *p : 0xFFFFFFFF;
#endif
}

void lpe_bar_escribe(u32 off, u32 v)
{
#ifdef LPE_SIM
	sim_bar_escribe(off, v);
#else
	volatile u32 *p = en_bar(off);

	if (p)
		*p = v;
#endif
}

u64 lpe_us(void) { return ahora_us(); }

void lpe_espera_us(u32 us)
{
#ifdef LPE_SIM
	sim_espera_us(us);
#else
	if (us >= 2000)
		h_dormir_us(us);
	else
		espera_us(us);
#endif
}

int lpe_archivo(const char *ruta, void *d, u32 cabe)
{
#ifdef LPE_SIM
	return sim_archivo_ruta(ruta, d, cabe);
#else
	return h_lee_archivo(ruta, d, cabe);
#endif
}

/* (vuelta del 10/12/2026, 2.ª) la letra de la unidad DEL SISTEMA, como la
 * buscan BT.BIN y TLS.BIN (26fc3da0): la unidad con del_sistema = 1 de
 * SC_INFO_UNIDAD (la 43). La llamada 42 da la de TRABAJO (usuario.cas), que
 * no es lo mismo. 0 si no se sabe: entonces el firmware no se carga */
char lpe_unidad_sistema(void)
{
#ifdef LPE_SIM
	return sim_unidad_sistema();
#else
	struct { u8 letra, clase, medio, solo; u32 total, libre, del_sistema; u8 resto[60]; } u;
	u32 i;

	for (i = 0; i < 26 && sc(SC_INFO_UNIDAD, i, (u32)&u, 0) == 1; i++)
		if (u.del_sistema == 1 && u.letra >= 'A' && u.letra <= 'Z')
			return (char)u.letra;
	return 0;
#endif
}

/* (auditoría 10/12/2026, C1; SB-4) ¿hay (o hubo) cuentas de usuario? Como
 * WIFI.BIN y BT.BIN: se mira en la LISTA de \HISPA (abrir USUARIOS.TXT no
 * vale: con cuentas es un secreto y la zona protegida se lo niega a todos,
 * como si no estuviera). USUARIOS.TXT, .NUE, .LOG o .ROT: las mismas señales
 * de «hubo cuentas» que Cuentas. Con cuentas, sof.c solo mira \HISPA\FIRMWARE */
int lpe_hay_cuentas(char unidad)
{
#ifdef LPE_SIM
	(void)unidad;
	return sim_hay_cuentas();
#else
	char carpeta[12];
	struct {
		char nombre[13];
		u8 atributos;
		u16 reservado;
		u32 tam;
		u16 fecha, hora;
		u32 cluster, libre;
	} e;
	u32 m;
	int hay = 0, j;

	/* (vuelta del 10/12/2026, 2.ª) el \\HISPA de la unidad del sistema, con
	 * su letra; y se falla CERRADO: si no se puede mirar (y no es que no
	 * esté: la memoria de prueba no lo tiene), como si hubiera cuentas */
	formatear(carpeta, sizeof carpeta, "%c:\\HISPA", unidad);
	m = sc(SC_ABRIR, (u32)carpeta, 0, 0);
	if (m == NO_HAY)
		return 0;
	if (ES_ERROR(m))
		return 1;
	while (!hay && sc(SC_ENTRADA, m, (u32)&e, 0) == 1) {
		e.nombre[12] = 0;
		for (j = 0; e.nombre[j]; j++)
			if (e.nombre[j] >= 'a' && e.nombre[j] <= 'z')
				e.nombre[j] -= 32;
		if (!strcmp(e.nombre, "USUARIOS.TXT") || !strcmp(e.nombre, "USUARIOS.NUE") || !strcmp(e.nombre, "USUARIOS.LOG") || !strcmp(e.nombre, "USUARIOS.ROT"))
			hay = 1;
	}
	sc(SC_CERRAR, m, 0, 0);
	return hay;
#endif
}

#ifndef LPE_SIM
void lpe_sha256(const void *d, u32 n, u8 r[32]) { sha256(d, n, r); }
#endif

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
	u32 mejor = 0, n, k, v, vueltas;
	u64 t0, t;

	ssp_pon();
	pio_arranca();
	for (v = 0; v < 5; v++) {
		n = 0;
		vueltas = 0;
		t0 = ahora_us();
		do {
			for (k = 0; k < 64; k++)
				if (LEE(Z_SSP, S(SSSR)) & TNF) {
					ESC(Z_SSP, S(SSDR), 0);
					n++;
				}
			t = ahora_us();
			/* ((SONIDO-3) y con tope de vueltas: por si el reloj no anduviera) */
		} while (t - t0 < 4000 && ++vueltas < 20000);
		if (t == t0)
			break;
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

/* (SONIDO-3) los ciclos del procesador que caben en un milisegundo (0: no se
 * sabe): para medir los tramos con las interrupciones tapadas, en los que
 * el reloj del núcleo no anda */
static u32 ciclos_ms;

static void mide_ciclos(void)
{
	u64 c0, c1, t0, t1;
	u32 k;

	ciclos_ms = 0;
	t0 = ahora_us();
	c0 = ciclos();
	lpe_espera_ms(20);
	c1 = ciclos();
	t1 = ahora_us();
	if (t1 <= t0 || c1 <= c0 || t1 - t0 > 2000000 || c1 - c0 > 0xFFFFFFFFu)
		return;
	k = divide64((c1 - c0) * 1000, (u32)(t1 - t0));
	if (k >= 20000 && k <= 20000000)	/* de 20 MHz a 20 GHz */
		ciclos_ms = k;
}

/* un pitido a mano por el SSP. Solo para probar. La cola del SSP solo guarda
 * 167 microsegundos: hay que llenarla sin que nadie se cuele. (SONIDO-3)
 * Pero NUNCA más de 8 ms seguidos con las interrupciones tapadas (menos que
 * un tic del reloj, que no se pierde ninguno; por el contador de ciclos, y
 * sin él, por la cuenta de vueltas), y con ellas abiertas entre tramo y
 * tramo (si otra tarea se cuela ahí, el pitido sale a trozos: vale para
 * contarlos); cada espera a la cola, con tope; y el pitido entero, con
 * plazo (diez veces lo que dura, y medio segundo más). 0 si ha sonado
 * entero; 1 si el SSP ha dejado de llevarse la cola; 2 si se acaba el plazo */
static int pio_tono(u32 hz, u32 ms)
{
	u32 tramas = 48 * ms, i = 0, f, espera, tope_espera;
	u64 c0, c_ini, tramo, plazo;
	int mal = 0;

	ssp_pon();
	pio_arranca();
	/* lo que se espera un sitio en la cola: un milisegundo; sin ciclos, 4000 lecturas */
	tope_espera = ciclos_ms ? 4000 : 400;
	plazo = ahora_us() + (u64)ms * 10000 + 500000;
	c_ini = ciclos();
	while (i < tramas && !mal) {
		u32 en_tramo = 0;

		c0 = ciclos();
		tramo = ciclos_ms ? (u64)ciclos_ms * 8 : 0;
		f = tapa();
		for (; i < tramas && !mal && en_tramo < 384; i++, en_tramo++) {
			u32 s = (((i * hz * 2) / 48000) & 1) ? 5000u : (u32)(u16)-5000;
			int veces = por_trama ? 1 : 2;

			while (veces-- && !mal) {
				for (espera = 0; !(LEE(Z_SSP, S(SSSR)) & TNF); espera++)
					if (espera > tope_espera || (tramo && (espera & 3) == 3 && ciclos() - c0 > tramo + (u64)ciclos_ms)) {
						mal = 1;
						break;
					}
				if (!mal)
					ESC(Z_SSP, S(SSDR), por_trama ? (s | s << 16) : s);
			}
			if (tramo && ciclos() - c0 > tramo) {
				i++;
				break;
			}
		}
		destapa(f);
		/* (el plazo, por el reloj del núcleo y por los ciclos: por si el reloj no anduviera) */
		if (!mal && (ahora_us() > plazo || (ciclos_ms && ciclos() - c_ini > (u64)ciclos_ms * (ms * 10 + 500))))
			mal = 2;
	}
	lpe_espera_ms(2);
	ssp_para();
	if (mal == 1)
		lpe_apunta("SSP%d: el pitido a mano se ha quedado sin sitio en la cola a las %u tramas de %u (el SSP no corre, o corre más despacio de lo medido): se deja", puerto, i, tramas);
	else if (mal)
		lpe_apunta("SSP%d: el pitido a mano tarda más de diez veces lo que dura (iba por la trama %u de %u; otras tareas ocupan el procesador): se deja este", puerto, i, tramas);
	return mal;
}

/* ---- el DMA ---- */
static void dma_dice(const char *cuando)
{
	lpe_apunta("DMA (%s): SAR %08Xh DAR %08Xh LLP %08Xh CTL %08Xh:%08Xh CFG %08Xh:%08Xh; DMA_CFG %Xh CH_EN %Xh; SSSR %08Xh", cuando, LEE(Z_DMA, D_SAR),
		   LEE(Z_DMA, D_DAR), LEE(Z_DMA, D_LLP), LEE(Z_DMA, D_CTL_HI), LEE(Z_DMA, D_CTL_LO), LEE(Z_DMA, D_CFG_HI), LEE(Z_DMA, D_CFG_LO),
		   LEE(Z_DMA, D_CFG), LEE(Z_DMA, D_CH_EN), LEE(Z_SSP, S(SSSR)));
}

static void dma_borrado(void);

static void dma_para(void)
{
	u32 k;

	/* (SONIDO-4) En el Acer (06/12) el canal no se dejaba parar: se le quitaba
	 * antes al SSP el pedir datos (TSRE), y el DMA se quedaba para siempre a
	 * medias de su última transferencia. Ahora se para con el SSP aún
	 * pidiendo; y si ni así, se apaga el DMAC entero (DMA_CFG a 0), que
	 * suelta todos sus canales */
	/* ((SONIDO-6) y antes, los avisos borrados: en el Acer el canal estaba
	 * esperando a que se le borrase el de «fin de trozo» (sin tapar: 1h), y
	 * así no se dejaba ni parar) */
	dma_borrado();
	if (LEE(Z_DMA, D_CH_EN) & CH_BIT) {
		ESC(Z_DMA, D_CFG_LO, LEE(Z_DMA, D_CFG_LO) | 0x100);	/* suspender */
		for (k = 0; k < 20 && !(LEE(Z_DMA, D_CFG_LO) & 0x200); k++)
			lpe_espera_ms(1);
	}
	ESC(Z_DMA, D_CH_EN, CH_OFF);
	for (k = 0; k < 20 && (LEE(Z_DMA, D_CH_EN) & CH_BIT); k++)
		lpe_espera_ms(1);
	if (LEE(Z_DMA, D_CH_EN) & CH_BIT) {
		ESC(Z_DMA, D_CFG, 0);
		for (k = 0; k < 20 && ((LEE(Z_DMA, D_CH_EN) & CH_BIT) || (LEE(Z_DMA, D_CFG) & 1)); k++)
			lpe_espera_ms(1);
		lpe_apunta("DMA: el canal no se paraba: apagado el DMAC entero (ahora DMA_CFG %Xh, CH_EN %Xh)", LEE(Z_DMA, D_CFG), LEE(Z_DMA, D_CH_EN));
	}
	ESC(Z_SSP, S(SSCR1), LEE(Z_SSP, S(SSCR1)) & ~TSRE);
	ssp_para();
}

/* (SONIDO-5) En el Acer One 10 (06/12) el DMA con recarga automática dio UNA
 * vuelta al anillo y se quedó parado 128 octetos después, con el canal aún
 * «en marcha» (CH_EN 1): la Sonido-4 lo dio por bueno (una vuelta) y el
 * sonido de inicio no sonó. El DesignWare, tras cada trozo, espera a que se
 * le borre el aviso de «fin de trozo» antes de recargar (aunque el aviso
 * esté tapado). El modo 2, «recarga con borrado», se lo borra cada vez que
 * el servicio pasa (cada 10 ms): sigue dando vueltas, con un hueco de hasta
 * 10 ms por vuelta (cada 0,34 s). Lo fino es la lista enlazada */
static void dma_foto(const char *cuando);

static void dma_borrado(void)
{
	int k;

	for (k = 0; k < 5; k++)
		ESC(Z_DMA, D_CLEAR(k), 0xFF);	/* (los de todos los canales) */
}

/* el canal 0 y el SSP, en marcha sobre el anillo de «mem», en ese modo. 0 si
 * no se puede: (SONIDO-3) el canal sigue en marcha y no se deja parar (no
 * se le cambian las direcciones a un DMA que está moviendo datos) */
static int dma_arranca(int mem, int modo, u32 hs)
{
	u32 ctl = por_trama ? 0x00104924u : 0x00104912u;	/* de memoria (subiendo) a periférico (fijo), de 32 o de 16 bits */
	u32 dar = DSP(0xA0000 + puerto * 0x1000 + SSDR), i;

	ssp_pon();
	if (LEE(Z_DMA, D_CH_EN) & CH_BIT) {
		dma_borrado();
		ESC(Z_DMA, D_CH_EN, CH_OFF);
		for (i = 0; i < 30 && (LEE(Z_DMA, D_CH_EN) & CH_BIT); i++)
			lpe_espera_ms(1);
		if (LEE(Z_DMA, D_CH_EN) & CH_BIT) {
			/* ni así: el DMAC entero, apagado y encendido */
			ESC(Z_DMA, D_CFG, 0);
			lpe_espera_ms(5);
			ESC(Z_DMA, D_CFG, 1);
			lpe_espera_ms(2);
			dma_borrado();
			ESC(Z_DMA, D_CH_EN, CH_OFF);
			lpe_espera_ms(5);
		}
		if (LEE(Z_DMA, D_CH_EN) & CH_BIT) {
			lpe_apunta("DMA: el canal %u sigue en marcha y no se deja parar (CH_EN %Xh)", canal, LEE(Z_DMA, D_CH_EN));
			dma_foto("el canal no se deja parar");
			if (canal >= 3) {
				lpe_apunta("DMA: ni con el canal 3: no se toca más");
				return 0;
			}
			canal++;
			lpe_apunta("DMA: se sigue con el canal %u", canal);
		}
	}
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
	ESC(Z_DMA, D_CH_EN, CH_ON);
	ESC(Z_SSP, S(SSCR0), LEE(Z_SSP, S(SSCR0)) | SSE);
	ESC(Z_SSP, S(SSCR1), LEE(Z_SSP, S(SSCR1)) | TSRE);
	ESC(Z_SSP, S(SSCR3), LEE(Z_SSP, S(SSCR3)) | TX_EN);
	return 1;
}

/* (SONIDO-6) un tono suave en el anillo (triangular, 750 Hz: 64 tramas por
 * ciclo, 256 ciclos justos en el anillo): lo que toque el DMA SE OYE */
static void anillo_tono(int mem)
{
	i16 *m = (i16 *)an[mem];
	u32 k;

	for (k = 0; k < ANILLO / 4; k++) {
		int f = (int)(k & 63), val = f < 32 ? f * 250 - 4000 : (63 - f) * 250 - 4000;

		m[k * 2] = m[k * 2 + 1] = (i16)val;
	}
}

/* (SONIDO-6) la foto entera del DMA y del SSP, para el registro */
static void dma_foto(const char *cuando)
{
	lpe_apunta("FOTO del DMA (%s): SAR %08Xh DAR %08Xh LLP %08Xh CTL %08Xh:%08Xh CFG %08Xh:%08Xh SSTAT %08Xh DSTAT %08Xh", cuando, LEE(Z_DMA, D_SAR), LEE(Z_DMA, D_DAR),
		   LEE(Z_DMA, D_LLP), LEE(Z_DMA, D_CTL_HI), LEE(Z_DMA, D_CTL_LO), LEE(Z_DMA, D_CFG_HI), LEE(Z_DMA, D_CFG_LO), LEE(Z_DMA, 0x20), LEE(Z_DMA, 0x28));
	lpe_apunta("  avisos sin tapar: fin %Xh trozo %Xh origen %Xh destino %Xh error %Xh; tapados: %Xh %Xh %Xh %Xh %Xh; máscaras %Xh %Xh %Xh %Xh %Xh; StatusInt %Xh", LEE(Z_DMA, D_RAW(0)),
		   LEE(Z_DMA, D_RAW(1)), LEE(Z_DMA, D_RAW(2)), LEE(Z_DMA, D_RAW(3)), LEE(Z_DMA, D_RAW(4)), LEE(Z_DMA, 0x2E8), LEE(Z_DMA, 0x2F0), LEE(Z_DMA, 0x2F8), LEE(Z_DMA, 0x300),
		   LEE(Z_DMA, 0x308), LEE(Z_DMA, D_MASK(0)), LEE(Z_DMA, D_MASK(1)), LEE(Z_DMA, D_MASK(2)), LEE(Z_DMA, D_MASK(3)), LEE(Z_DMA, D_MASK(4)), LEE(Z_DMA, 0x360));
	lpe_apunta("  DMA_CFG %Xh CH_EN %Xh; peticiones (ReqSrc %Xh ReqDst %Xh SglReqSrc %Xh SglReqDst %Xh LstSrc %Xh LstDst %Xh); SSP%d: SSCR0 %08Xh SSCR1 %08Xh SSSR %08Xh cola %08Xh SFIFOTT %08Xh",
		   LEE(Z_DMA, D_CFG), LEE(Z_DMA, D_CH_EN), LEE(Z_DMA, 0x368), LEE(Z_DMA, 0x370), LEE(Z_DMA, 0x378), LEE(Z_DMA, 0x380), LEE(Z_DMA, 0x388), LEE(Z_DMA, 0x390), puerto,
		   LEE(Z_SSP, S(SSCR0)), LEE(Z_SSP, S(SSCR1)), LEE(Z_SSP, S(SSSR)), LEE(Z_SSP, S(SFIFOL)), LEE(Z_SSP, S(SFIFOTT)));
}

/* (SONIDO-6) LA ESCALERA: con la lectura del DMA parada, qué la vuelve a
 * mover. Cada peldaño se prueba y se apunta. Da el primero que la mueve (1 a
 * 4), o 0:
 *   1  borrar los avisos del DMA (fin de trozo y los demás)
 *   2  escribir otra vez «en marcha» en el canal (CH_EN)
 *   3  quitarle y volver a darle al SSP el pedir datos (TSRE)
 *   4  parar el canal y arrancarlo otra vez desde el principio del anillo */
static int reanima_con;			/* el peldaño que vale (0: ninguno, o sin probar) */
static int rea_mem;
static u32 rea_hs;

static void peldano(int n)
{
	switch (n) {
	case 1:
		dma_borrado();
		break;
	case 2:
		ESC(Z_DMA, D_CH_EN, CH_ON);
		break;
	case 3:
		ESC(Z_SSP, S(SSCR1), LEE(Z_SSP, S(SSCR1)) & ~TSRE);
		ESC(Z_SSP, S(SSCR1), LEE(Z_SSP, S(SSCR1)) | TSRE);
		break;
	case 4:
		/* (CTL con «hecho» puesto, C0020080h en el Acer: se escribe otra vez el largo, sin «hecho») */
		ESC(Z_DMA, D_CTL_HI, 0xC0000000 | (ANILLO / ts_div));
		break;
	default:
		dma_para();
		dma_arranca(rea_mem, 1, rea_hs);
		break;
	}
}

static int escalera(u32 base)
{
	static const char *const que[] = { "", "borrar los avisos del DMA", "escribir otra vez «en marcha» en el canal", "quitar y dar al SSP el pedir datos (TSRE)",
					   "escribir otra vez el largo del trozo en CTL (quitar «hecho»)", "parar el canal y arrancarlo otra vez desde el principio" };
	u32 a, d;
	int n, vale = 0;

	for (n = 1; n <= 5; n++) {
		a = LEE(Z_DMA, D_SAR);
		peldano(n);
		lpe_espera_ms(30);
		d = LEE(Z_DMA, D_SAR);
		lpe_apunta("ESCALERA %d (%s): la lectura, de %u a %u del anillo: %s; CH_EN %Xh, avisos fin %Xh trozo %Xh, SSSR %08Xh", n, que[n], a - base, d - base,
			   d != a ? "SE MUEVE" : "sigue parada", LEE(Z_DMA, D_CH_EN), LEE(Z_DMA, D_RAW(0)), LEE(Z_DMA, D_RAW(1)), LEE(Z_SSP, S(SSSR)));
		if (d != a) {
			vale = n;
			break;
		}
	}
	return vale;
}

/* ¿va? (SONIDO-6) Con un TONO en el anillo (se oye lo que el DMA toque): la
 * lectura (SAR) tiene que avanzar dentro del anillo al ritmo de 48 kHz y dar
 * DOS vueltas, con el canal aún en marcha. Modos: 0 lista enlazada, 1
 * recarga automática, 2 recarga con borrado (los avisos, borrados cada 10
 * ms), 3 recarga reanimada (cuando la lectura se para, el peldaño de la
 * escalera que valió). Todo lo que pasa, al registro */
static int dma_prueba(int mem, int modo, u32 hs)
{
	static const char *const nm[] = { "la DRAM del DSP", "la memoria del equipo" },
			  *const nd[] = { "lista enlazada", "recarga automática", "recarga con borrado", "recarga reanimada" };
	u32 crudo_t = 0, crudo_b = 0, reanimadas = 0;
	u32 sar, antes, base = an_dma[mem], avance = 0, vueltas = 0, fuera = 0, quieto = 0, atras = 0, k, ritmo, mas_quieto = 0, quieto_en = 0, paso_max = 0;
	u64 t0, t;
	int bien, fotos = 0, escalado = 0;

	if (!an[mem] || (modo == 0 && !lista[mem]))
		return 0;
	if (modo == 3 && !reanima_con)
		return 0;
	anillo_tono(mem);
	rea_mem = mem;
	rea_hs = hs;
	if (!dma_arranca(mem, modo, hs)) {
		memset(an[mem], 0, ANILLO);
		return 0;
	}
	dma_foto("recién arrancado");
	t0 = ahora_us();
	antes = LEE(Z_DMA, D_SAR);
	for (k = 0; k < 110; k++) {
		lpe_espera_ms(10);
		crudo_t |= LEE(Z_DMA, D_RAW(0));
		crudo_b |= LEE(Z_DMA, D_RAW(1));
		if (modo == 2)
			dma_borrado();
		sar = LEE(Z_DMA, D_SAR);
		if (k < 3)
			lpe_apunta("  a los %u ms: SAR %08Xh, CH_EN %Xh, SSSR %08Xh, cola %08Xh", (k + 1) * 10, sar, LEE(Z_DMA, D_CH_EN), LEE(Z_SSP, S(SSSR)),
				   LEE(Z_SSP, S(SFIFOL)));
		if (sar < base || sar >= base + ANILLO)
			fuera++;
		else if (sar < antes && antes >= base + ANILLO * 3 / 4 && sar < base + ANILLO / 4) {
			vueltas++, avance += ANILLO + sar - antes;	/* del final al principio: una vuelta */
			if (vueltas <= 2)
				lpe_apunta("  vuelta %u a los %u ms: la lectura, de %u a %u; avisos fin %Xh trozo %Xh; CTL %08Xh:%08Xh LLP %08Xh", vueltas, (k + 1) * 10, antes - base, sar - base,
					   LEE(Z_DMA, D_RAW(0)), LEE(Z_DMA, D_RAW(1)), LEE(Z_DMA, D_CTL_HI), LEE(Z_DMA, D_CTL_LO), LEE(Z_DMA, D_LLP));
		} else if (sar < antes)
			atras++;				/* hacia atrás por en medio: eso no es dar vueltas */
		else
			avance += sar - antes;
		if (sar >= antes && sar - antes > paso_max)
			paso_max = sar - antes;
		if (sar == antes && ++quieto > mas_quieto)
			mas_quieto = quieto, quieto_en = sar - base;
		if (sar == antes && quieto == 2 && fotos < 2) {
			/* parada (20 ms): la foto, y qué la mueve */
			fotos++;
			lpe_apunta("  a los %u ms la lectura lleva 20 ms parada en %u del anillo (vueltas: %u)", (k + 1) * 10, sar - base, vueltas);
			dma_foto("parada");
			if (modo == 1 && !escalado && !reanima_con) {
				escalado = 1;
				reanima_con = escalera(base);
				lpe_apunta("ESCALERA: %s (peldaño %d)", reanima_con ? "hay con qué volver a moverla" : "nada la vuelve a mover", reanima_con);
				break;		/* (esta prueba ya no cuenta: sigue el modo siguiente) */
			}
		}
		if (sar == antes && modo == 3 && quieto >= 1) {
			peldano(reanima_con);
			reanimadas++;
		}
		if (sar == antes && quieto >= 8)
			break;			/* 80 ms sin moverse: no va */
		if (sar != antes)
			quieto = 0;
		antes = LEE(Z_DMA, D_SAR);
		/* ((SONIDO-5) DOS vueltas: en el Acer, con la recarga, daba una y se paraba) */
		if (vueltas >= 2 && k >= 40)
			break;
	}
	t = ahora_us();
	ritmo = (u32)(t - t0) ? divide64((u64)avance * 1000000, (u32)(t - t0)) : 0;
	bien = !escalado && vueltas >= 2 && !fuera && !atras && (LEE(Z_DMA, D_CH_EN) & CH_BIT) && ritmo > 130000 && ritmo < 230000 && mas_quieto <= (modo == 3 ? 6u : 3u);
	lpe_apunta("DMA: el anillo en %s, con %s, handshake %u, los trozos contados en %s: %s (la lectura avanza %u octetos por segundo; hacen falta 192000; vueltas: %u; fuera del anillo: %u veces; hacia atrás: %u)",
		   nm[mem], nd[modo], hs, ts_div == 1 ? "octetos" : "transferencias", bien ? "VA" : "no va", ritmo, vueltas, fuera, atras);
	lpe_apunta("  (lo más que ha estado quieta la lectura: %u ms, en la posición %u del anillo; lo más que avanza en 10 ms: %u octetos; avisos sin tapar vistos: fin %Xh, trozo %Xh; ahora la lectura en %u; reanimada %u veces)",
		   mas_quieto * 10, quieto_en, paso_max, crudo_t, crudo_b, LEE(Z_DMA, D_SAR) - base, reanimadas);
	visto_raro |= fuera || atras;
	if (!bien)
		dma_foto("al no ir");
	if (modo == 0 && lista[mem]) {
		/* lo que el DMA ha escrito de vuelta en la lista (si escribe en ella, ve esta memoria) */
		u32 *l = lista[mem];

		lpe_apunta("  la lista, después: trozo 0 CTL %08Xh:%08Xh, trozo 1 %08Xh:%08Xh, trozo 31 %08Xh:%08Xh (se escribió %08Xh:%08Xh)", l[4], l[3], l[12], l[11], l[31 * 8 + 4],
			   l[31 * 8 + 3], 0xC0000000 | (BLOQUE / ts_div), (por_trama ? 0x00104924u : 0x00104912u) | 0x18000000);
	}
	if (LEE(Z_SSP, S(SSSR)) & TUR)
		lpe_apunta("  (la cola del SSP se ha quedado vacía alguna vez: TUR)");
	dma_para();
	memset(an[mem], 0, ANILLO);
	lpe_espera_ms(250);
	guarda_registro();
	return bien;
}

/* (SONIDO-3) ¿han dejado de contestar los registros del LPE? (todo FFh: sin
 * corriente, sin reloj o fuera del bus) */
static int no_contesta(void)
{
	return LEE(Z_SHIM, SH_CSR) == 0xFFFFFFFF && LEE(Z_SSP, SSCR0) == 0xFFFFFFFF && LEE(Z_DMA, D_CFG) == 0xFFFFFFFF;
}

static int fuera_de_plazo(void)
{
	return ahora_us() > limite;
}

/* ---- la tarjeta, para servicio.c ---- */
static int lpe_empezar(void)
{
	if (!dma_va || lpe_dejado)
		return 0;
	if (!lpe_paso(P_MARCHA, "el DMA y el SSP%d en marcha, para sonar", puerto)) {
		dma_va = 0;
		return 0;
	}
	if (!dma_arranca(dma_mem, dma_modo, dma_hs)) {
		lpe_paso_fin();
		return 0;
	}
	lpe_espera_ms(2);
	dma_dice("en marcha");
	vigiladas = 0;
	lpe_paso(P_SONANDO, "sonando (los tres primeros segundos)");
	return (LEE(Z_DMA, D_CH_EN) & CH_BIT) != 0;
}

static u32 lpe_posicion(void)
{
	u32 sar, base = an_dma[dma_mem];

	if (lpe_dejado)
		return 0;
	sar = LEE(Z_DMA, D_SAR);
	if (sar < base || sar >= base + ANILLO)
		return 0;
	return sar - base;
}

static void lpe_cada_vez(void)
{
	/* (SONIDO-5) la recarga con borrado: el aviso de fin de trozo, borrado en cada pasada */
	if (dma_va && dma_modo == 2 && !lpe_dejado)
		dma_borrado();
	/* (SONIDO-6) la recarga reanimada: si la lectura no se ha movido desde la pasada anterior, el peldaño que valió */
	if (dma_va && dma_modo == 3 && !lpe_dejado) {
		static u32 ultima;
		u32 sar = LEE(Z_DMA, D_SAR);

		if (sar == ultima) {
			rea_mem = dma_mem;
			rea_hs = dma_hs;
			peldano(reanima_con);
		}
		ultima = LEE(Z_DMA, D_SAR);
	}
}

/* ---- (CHROMEBOOK-SONIDO) el códec: el RT5640 de las tabletas o el MAX98090
 * de los Chromebook (max98090.c). Con el MAX98090 solo se suena con el
 * firmware SOF (el camino a mano no llegó a sonar ni en el Acer) ---- */
static int es_max;			/* el códec es un MAX98090 */
static u32 pmc_antes[6];		/* los relojes PLT_CLK0 a 5 como los deja el firmware */
static int pmc_visto;
/* el jack con el MAX98090 («max_jack=» en SONIDO.INI): sin nada, por el
 * códec (su patilla JACKSNS) pero solo desde que se le ha visto cambiar
 * alguna vez (queda apuntado en SONIDO.JCK): si la placa no la tiene
 * cableada al jack, no cambia nunca y suenan siempre las dos salidas. 0: no
 * mirar el jack; 1: el códec, sin esperar a verlo cambiar; 2 y 3: la
 * primera patilla que dice ACPI (enchufado es 0, o es 1); 4 y 5: la segunda */
static int max_jack_modo = -1, jack_fiado;
/* (SO-4 de Claude 1, 22/12/2026) para fiarse hacen falta DOS cambios de LSNS,
 * el de ida y el de vuelta (enchufar y quitar, o al revés): con uno solo, una
 * patilla sin cablear que flota dejaba el jack «fiado» para siempre y, si se
 * quedaba en «enchufado», los altavoces callados */
static int jack_cambios;
static int max_j = -2, max_p[2] = { -2, -2 }, max_alt = -1, max_aur = -1, max_ulk = -2, max_ulk_dichos;
/* lo que se pide a mano en Configuración > Sonido (servicio.c: la llamada
 * 193, G_SALIDA): 0 automática, 1 altavoces, 2 auriculares, 3 las dos */
u32 lpe_salida_pedida;

static int cod_perdido(void) { return es_max ? max98090_perdido() : rt5640_perdido(); }
static int cod_fallos(void) { return es_max ? max98090_fallos() : rt5640_fallos(); }
static void cod_vuelca(const char *cuando) { if (es_max) max98090_vuelca(cuando); else rt5640_vuelca(cuando); }
static void cod_apaga(void)
{
	if (es_max) {
		/* (SO-5 de Claude 1, 22/12/2026) si no se ha podido, se dice: por I2C no
		 * hay más que hacer, y los amplificadores se quedan como estaban */
		if (max98090_apaga())
			lpe_apunta("códec: NO se ha podido apagar el códec (no contesta por I2C): sus amplificadores se quedan como estaban hasta que el equipo se apague");
		max_alt = max_aur = -1;
	} else
		rt5640_apaga();
}

/* el nivel de una patilla de Bay Trail por la dirección de su registro de valor (0 o 1; -1: no hay) */
static int nivel_patilla(u32 pad)
{
	if ((pad & 0xFFFFF000u) == 0xFED0C000u)
		return (int)(LEE(Z_SCORE, pad & 0xFFF) & 1);
	if ((pad & 0xFFFFF000u) == 0xFED0E000u)
		return (int)(LEE(Z_SUS, pad & 0xFFF) & 1);
	return -1;
}

static void max_pon(int alt, int aur, const char *por)
{
	if (alt == max_alt && aur == max_aur)
		return;
	if (alt != max_alt)
		max98090_altavoces(alt);
	if (aur != max_aur)
		max98090_auriculares(aur);
	max_alt = alt;
	max_aur = aur;
	lpe_apunta("salidas: altavoces %s, auriculares %s (%s)", alt ? "encendidos" : "callados", aur ? "encendidos" : "callados", por);
}

/* cada medio segundo, con el MAX98090: el jack (lo que ve el códec y las
 * patillas que dice ACPI: se apunta cada cambio), la salida que toca (o la
 * pedida a mano) y si su PLL sigue enganchado a la trama del SSP */
static void max_salidas(void)
{
	static const char *const que[4] = { "auriculares", "auriculares con micrófono", "(no puede ser)", "nada enchufado" };
	int j = max98090_jack(), p0 = ficha.am_n > 0 ? nivel_patilla(ficha.am_pad[0]) : -1, p1 = ficha.am_n > 1 ? nivel_patilla(ficha.am_pad[1]) : -1;
	int ench = -1, alt, aur, e;
	u32 det, sal;
	const char *por;

	if (j != max_j || p0 != max_p[0] || p1 != max_p[1]) {
		lpe_apunta("jack: el códec ve «%s» (LSNS %d, JKSNS %d); las patillas de ACPI valen %d y %d (antes: el códec %d, las patillas %d y %d)%s",
			   j < 0 ? "no contesta" : que[j], j < 0 ? -1 : (j >> 1) & 1, j < 0 ? -1 : j & 1, p0, p1, max_j, max_p[0], max_p[1],
			   max_j == -2 ? ": apunte si en este momento hay auriculares enchufados o no" : "");
		if (max_j >= 0 && j >= 0 && ((j ^ max_j) & 2) && !jack_fiado && max_jack_modo < 0) {
			if (++jack_cambios < 2)
				lpe_apunta("jack: el códec ha visto un cambio (enchufar o quitar algo): con uno solo no se da por bueno; al verlo volver (quitar y poner otra vez), los altavoces callarán con los auriculares puestos. Mientras, la salida se elige a mano en Configuración > Sonido");
			else {
				jack_fiado = 1;
				arch_escribe("SONIDO.JCK", "1\r\n", 3);
				lpe_apunta("jack: el códec ha visto enchufar o quitar algo: desde ahora (y en los próximos arranques: SONIDO.JCK) los altavoces callan con los auriculares puestos (si no es verdad, porque la patilla no está cableada: «max_jack=0» en SONIDO.INI, o la salida a mano)");
			}
		}
		max_j = j;
		max_p[0] = p0;
		max_p[1] = p1;
	}
	switch (max_jack_modo) {
	case 0:
		break;
	case 2: case 3:
		if (p0 >= 0)
			ench = p0 == (max_jack_modo == 3);
		break;
	case 4: case 5:
		if (p1 >= 0)
			ench = p1 == (max_jack_modo == 5);
		break;
	default:
		if (j >= 0 && (jack_fiado || max_jack_modo == 1))
			ench = !(j & 2);
	}
	switch (lpe_salida_pedida) {
	case 1: alt = 1, aur = 0, por = "elegido a mano: altavoces"; break;
	case 2: alt = 0, aur = 1, por = "elegido a mano: auriculares"; break;
	case 3: alt = 1, aur = 1, por = "elegido a mano: las dos"; break;
	default:
		alt = ench != 1;
		aur = 1;
		por = ench == 1 ? "hay auriculares enchufados" : ench == 0 ? "sin auriculares" : "no se sabe si hay auriculares: las dos";
	}
	max_pon(alt, aur, por);
	/* (bit 0: se sabe si hay auriculares; bit 1: la salida se puede elegir a mano) */
	det = (ench >= 0 ? 1 : 0) | 2;
	sal = alt ? SALIDA_ALTAVOZ : SALIDA_AURICULARES;
	if (estado.detecta != det || estado.auriculares != (u32)(ench == 1) || estado.salida != sal) {
		estado.detecta = det;
		estado.auriculares = ench == 1;
		estado.salida = sal;
		estado_cambiado = 1;
	}
	e = max98090_estado();
	if (e >= 0 && ((e >> 5) & 1) != max_ulk && max_ulk_dichos < 6) {
		max_ulk = (e >> 5) & 1;
		max_ulk_dichos++;
		lpe_apunta(max_ulk ? "códec: su PLL NO está enganchado a la trama (estado %02Xh): al códec no le llega la trama del SSP%d, o su reloj MCLK no es el que se cree" :
			   "códec: su PLL está enganchado a la trama del SSP%d (estado %02Xh): le llegan el reloj MCLK y la trama", max_ulk ? (u32)e : (u32)puerto, max_ulk ? (u32)puerto : (u32)e);
	}
}

static void salidas(void)
{
	int j, enchufado;

	if (es_max) {
		max_salidas();
		return;
	}
	j = rt5640_jack();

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

	if (lpe_dejado)
		return;
	/* (SONIDO-3) a los tres segundos de sonar sin novedad, la caja negra ya no tiene nada a medias */
	if (vigiladas < 7 && ++vigiladas == 7)
		lpe_paso_fin();
	if (no_contesta()) {
		lpe_dejado = 1;
		lpe_apunta("LPE: sus registros han dejado de contestar (todo FFh): no se toca más (sin sonido hasta arrancar otra vez)");
		formatear(estado.detalle, sizeof estado.detalle, "el LPE ha dejado de contestar: sin sonido");
		estado_cambiado = 1;
		guarda_registro();
		return;
	}
	if (dma_va && !(LEE(Z_DMA, D_CH_EN) & CH_BIT)) {
		rearranques++;
		if (rearranques <= 5) {
			dma_dice("se había parado");
			lpe_apunta("DMA: el canal se había parado: en marcha otra vez (%u veces)", rearranques);
		}
		if (rearranques > 200) {
			/* (ni arrancándolo cada medio segundo: se deja) */
			lpe_dejado = 1;
			lpe_apunta("DMA: el canal se para una y otra vez: se deja (sin sonido hasta arrancar otra vez)");
			dma_para();
			guarda_registro();
			return;
		}
		dma_para();
		if (!dma_arranca(dma_mem, dma_modo, dma_hs))
			rearranques += 50;	/* (no se deja parar: a la cuarta, se deja) */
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
	/* ((SONIDO-3) se apaga por las buenas: la caja negra, sin nada a medias) */
	lpe_paso_fin();
	rt5640_apaga();
	if (lpe_dejado)
		return;
	if (dma_va)
		dma_para();
	else
		ssp_para();
	lpe_apunta("callado (para apagar)");
	guarda_registro();
}

/* ---- (SONIDO-SOF) la tarjeta con el firmware SOF en el DSP (sof.c) ---- */
static void patillas_ssp(int p);
static int ini_n(const char *clave, int si_no);
static int sof_caidas;			/* las veces que se ha vuelto a cargar */

static int lsof_empezar(void)
{
	int r;

	if (lpe_dejado)
		return 0;
	if (!lpe_paso(LPE_P_SOF_FLUJO, "SOF: el flujo en marcha (el DSP lee el anillo y lo saca por el SSP%d)", puerto))
		return 0;
	r = sof_empezar();
	/* (el firmware se cayó entre la prueba y ahora: se carga otra vez) */
	if (!r && ++sof_caidas <= 2) {
		sof_callar();
		r = sof_arranca(puerto, an_dma[1], (u8 *)lista[1], lista_dma[1]) && sof_empezar();
		lpe_apunta("SOF: al empezar no iba: cargado otra vez (%d): %s", sof_caidas, r ? "en marcha" : "no va");
	}
	vigiladas = 0;
	if (r)
		lpe_paso(P_SONANDO, "sonando (los tres primeros segundos)");
	else
		lpe_paso_fin();
	return r;
}

static u32 lsof_posicion(void) { return lpe_dejado ? 0 : sof_posicion(); }

static void lsof_cada_vez(void)
{
	if (!lpe_dejado)
		sof_cada_vez();
}

static void lsof_vigilar(void)
{
	static u32 dichos;

	if (lpe_dejado)
		return;
	if (vigiladas < 7 && ++vigiladas == 7)
		lpe_paso_fin();
	if (!sof_vigila()) {
		/* el firmware se ha caído o ha dejado de leer: se carga otra vez (dos veces como mucho) */
		sof_callar();
		if (++sof_caidas > 2 || !sof_arranca(puerto, an_dma[1], (u8 *)lista[1], lista_dma[1]) || !sof_empezar()) {
			lpe_dejado = 1;
			sof_callar();
			lpe_apunta("SOF: se deja (sin sonido hasta arrancar otra vez)");
			formatear(estado.detalle, sizeof estado.detalle, "el firmware SOF del LPE se ha parado: sin sonido");
			estado_cambiado = 1;
		} else
			lpe_apunta("SOF: cargado y en marcha otra vez (%d)", sof_caidas);
		lpe_paso_fin();
		guarda_registro();
		return;
	}
	salidas();
	if (reg_n != dichos) {
		dichos = reg_n;
		guarda_registro();
	}
}

static void lsof_callar(void)
{
	lpe_paso_fin();
	cod_apaga();
	if (!lpe_dejado)
		sof_callar();
	lpe_apunta("callado (para apagar)");
	guarda_registro();
}

/* el camino con SOF, con el códec ya encendido: 1 si suena. Si no, el porqué queda en «por_que» */
static int con_sof(struct tarjeta *t, char *por_que, int cabe)
{
	u32 p0, p1, k, ritmo;
	u64 t0, t1;
	int r;

	if (!an[1] || !lista[1]) {
		formatear(por_que, cabe, "SOF: no hay memoria seguida por debajo de 2 GB para el anillo");
		return 0;
	}
#ifndef LPE_SIM
	if (!pon_bar()) {
		formatear(por_que, cabe, "SOF: no se puede poner a la vista la memoria del DSP");
		return 0;
	}
#endif
	patillas_ssp(puerto);
	memset(an[1], 0, ANILLO);
	if (!sof_arranca(puerto, an_dma[1], (u8 *)lista[1], lista_dma[1])) {
		formatear(por_que, cabe, "el firmware SOF no arranca en el DSP del LPE (mire SONIDO.LOG)");
		return 0;
	}
	if (lpe_paso(P_SALIDAS, "encender las dos salidas del códec (altavoces y auriculares)")) {
		if (es_max) {
			max_pon(1, 1, "al arrancar: las dos");
			r = 0;
		} else
			r = rt5640_altavoces(1) | rt5640_auriculares(1);
		if (r || cod_fallos())
			lpe_apunta("códec: %d transferencias I2C han fallado al encender las salidas", cod_fallos());
		cod_vuelca("listo");
	}
	if (cod_perdido()) {
		sof_callar();
		formatear(por_que, cabe, "el códec ha dejado de contestar por I2C");
		return 0;
	}
	/* la prueba: con silencio en el anillo, el DSP tiene que leerlo a 192000 octetos por segundo */
	if (!lpe_paso(LPE_P_SOF_FLUJO, "SOF: el flujo en marcha, con silencio, para medir a qué ritmo lee el DSP el anillo") || !sof_empezar()) {
		sof_callar();
		formatear(por_que, cabe, "el firmware SOF está en marcha, pero el flujo no arranca (mire SONIDO.LOG)");
		return 0;
	}
	lpe_espera_ms(60);
	t0 = ahora_us();
	p0 = sof_posicion();
	for (k = 0, ritmo = 0; k < 20; k++) {
		lpe_espera_ms(10);
		sof_cada_vez();
	}
	t1 = ahora_us();
	p1 = sof_posicion();
	if (t1 > t0)
		ritmo = divide64((u64)((p1 - p0) % ANILLO) * 1000000, (u32)(t1 - t0));
	lpe_apunta("SOF: el DSP lee el anillo a %u octetos por segundo (hacen falta 192000): de %u a %u en %u ms", ritmo, p0, p1, (u32)(t1 - t0) / 1000);
	if (ritmo < 150000 || ritmo > 235000) {
		sof_vigila();
		sof_callar();
		formatear(por_que, cabe, "con el firmware SOF, el DSP no lee el anillo a su ritmo (%u octetos por segundo)", ritmo);
		return 0;
	}
	/* (CHROMEBOOK-SONIDO) con el flujo en marcha, el SSP ya manda su reloj y su
	 * trama: ¿se ha enganchado a ella el PLL del códec? (el estado se borra al
	 * leerlo: la primera lectura tira lo de antes) */
	if (es_max) {
		int e0 = max98090_estado(), e1;

		lpe_espera_ms(40);
		e1 = max98090_estado();
		max_ulk = e1 < 0 ? -2 : (e1 >> 5) & 1;
		lpe_apunta(e1 < 0 ? "códec: no deja leer su estado" : (e1 & 0x20) ?
			   "códec: con el flujo en marcha su PLL NO se engancha a la trama (estado %02Xh y %02Xh): no le llega la trama del SSP%d (otro puerto: «lpe_ssp=0» en SONIDO.INI) o su reloj MCLK no es el que se cree («max_reloj=»)" :
			   "códec: con el flujo en marcha su PLL está enganchado a la trama (estado %02Xh y %02Xh): le llegan el reloj MCLK y la trama del SSP%d", (u32)e0 & 0xFF, (u32)e1 & 0xFF, puerto);
		cod_vuelca("sonando");
	}
	/* (SONIDO.INI: sof_tono=1, la memoria de prueba: un tono suave de 0,8 s por las dos salidas) */
	if (ini_n("sof_tono", 0)) {
		anillo_tono(1);
		lpe_apunta("PRUEBA: un tono largo por SOF (SSP%d, las dos salidas): debe oírse un pitido suave y seguido de casi un segundo", puerto);
		for (k = 0; k < 80; k++) {
			lpe_espera_ms(10);
			sof_cada_vez();
		}
		memset(an[1], 0, ANILLO);
		lpe_espera_ms(300);
	}
	anillo = an[1];
	anillo_fis = an_dma[1];
	hz_salida = 48000;
	estado.tarjeta = TARJETA_LPE;
	estado.pci = 0xFFFFFFFF;
	estado.memoria = ficha.base0;
	estado.irq = ficha.irq0;
	estado.salida = SALIDA_ALTAVOZ;
	estado.detecta = es_max ? 2 : 0;
	formatear(estado.nombre, sizeof estado.nombre, "Intel LPE (Bay Trail), SSP%d", puerto);
	formatear(estado.detalle, sizeof estado.detalle, "48000 Hz, 16 bits; firmware %s", sof_version());
	lpe_apunta("EN MARCHA: SSP%d, con el firmware %s en el DSP", puerto, sof_version());
	sof_caidas = 0;
	t->empezar = lsof_empezar;
	t->posicion = lsof_posicion;
	t->cada_vez = lsof_cada_vez;
	t->vigilar = lsof_vigilar;
	t->callar = lsof_callar;
	guarda_registro();
	lpe_paso_fin();
	return 1;
}

/* ---- buscarlo y ponerlo en marcha ---- */
static int ini_n(const char *clave, int si_no)
{
	char v[16];

	if (!h_ini(ini_texto, clave, v, sizeof v) || v[0] < '0' || v[0] > '9')
		return si_no;
	return v[0] - '0';
}

/* un número entero de SONIDO.INI (-1: no está) */
static int ini_num_(const char *clave)
{
	char v[16];
	int n = 0, i;

	if (!h_ini(ini_texto, clave, v, sizeof v) || v[0] < '0' || v[0] > '9')
		return -1;
	for (i = 0; v[i] >= '0' && v[i] <= '9' && i < 6; i++)
		n = n * 10 + v[i] - '0';
	return n;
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

/* (SONIDO-4) ¿están las cuatro patillas de ese SSP en su función (la 1)? */
static int patillas_puestas(int p)
{
	static const u16 de[2][4] = { { 0x220, 0x250, 0x240, 0x260 }, { 0x0D0, 0x0C0, 0x0F0, 0x0E0 } };
	int k;

	for (k = 0; k < 4; k++)
		if ((LEE(Z_SCORE, de[p ? 1 : 0][k]) & 7) != 1)
			return 0;
	return 1;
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

/* (22/12/2026, Claude 1) lo que se dice si falta el firmware del DSP: qué
 * falta y dónde ponerlo, y que es LIBRE (no es un controlador de pago ni
 * cerrado: es Sound Open Firmware). Cabe en estado.detalle (80) */
#define FALTA_SOF "falta SOF-BYT.RI (firmware SOF, software libre): cópielo a \\HISPA\\FIRMWARE"
static void error_(const char *que)
{
	formatear(estado.detalle, sizeof estado.detalle, "%s", que);
	formatear(estado.nombre, sizeof estado.nombre, "Intel LPE (Bay Trail)");
	lpe_apunta("NO VA: %s", que);
	if (!strcmp(que, FALTA_SOF))
		lpe_apunta("SOF: cómo ponerlo: SOF-BYT.RI es el archivo «sof-byt.ri» de Sound Open Firmware 2.2 (software libre, BSD y MIT; github.com/thesofproject/sof-bin, v2.2.x/sof-v2.2), con ese nombre, en la carpeta \\HISPA\\FIRMWARE del disco del sistema (o en \\FIRMWARE de la memoria de arranque); luego, reiniciar. No hay que instalar ningún controlador: el de Hispa-Pentium ya va dentro");
	guarda_registro();
	lpe_paso_fin();
}

/* (CHROMEBOOK-SONIDO) el reloj MCLK del MAX98090. Cuál de los seis relojes
 * del PMC (PLT_CLK0 a 5) va a su patilla MCLK no lo dice ACPI; se toma EL
 * QUE EL FIRMWARE DEJA FORZADO (bits 1-0 a 1): en el Dell Chromebook 11
 * «Candy» (SONIDO.LOG del 21/12/2026) el firmware deja el PLT_CLK0 forzado y
 * a 25 MHz (1h) y los otros cinco apagados (3h). Su frecuencia, el bit 2
 * (0: los 25 MHz del cristal; 1: 19,2 MHz). Si no hay ninguno forzado, el 0
 * (lo del Candy), que se fuerza. «max_reloj=N» (0 a 5) y «max_mhz=19» o
 * «25» en SONIDO.INI lo cambian. Si antes se forzó el PLT_CLK3 creyéndolo de
 * Realtek, se deja como estaba. Da los Hz */
static u32 reloj_max(void)
{
	int k, n = 0, cual = -1, pedido = ini_num_("max_reloj"), mhz = ini_num_("max_mhz");
	const char *por = "es el único que el firmware deja forzado";
	u32 v, v0;

#ifndef LPE_SIM
	if (!zona[Z_PMC])
		pmc_visto = 0;
#endif
	if (!pmc_visto || pmc_antes[0] == 0xFFFFFFFF) {
		lpe_apunta("PMC: no se ve: el reloj MCLK del códec no se toca; se le suponen %s", mhz == 19 ? "19,2 MHz («max_mhz=19»)" : "25 MHz");
		return mhz == 19 ? 19200000 : 25000000;
	}
	for (k = 0; k < 6; k++)
		if ((pmc_antes[k] & 3) == 1) {
			n++;
			if (cual < 0)
				cual = k;
		}
	if (pedido >= 0 && pedido <= 5)
		cual = pedido, por = "lo dice «max_reloj=» en SONIDO.INI";
	else if (n == 0)
		cual = 0, por = "el firmware no deja ninguno forzado: el 0, como en el Dell Chromebook 11";
	else if (n > 1)
		por = "el firmware deja varios forzados: el primero";
	/* (el PLT_CLK3, como lo dejó el firmware, si se llegó a tocar y no es el elegido) */
	if (cual != 3 && LEE(Z_PMC, 0x6C) != pmc_antes[3])
		ESC(Z_PMC, 0x6C, pmc_antes[3]);
	v0 = v = LEE(Z_PMC, 0x60 + cual * 4);
	if (cual == 3)
		v0 = v = pmc_antes[3];
	if (mhz == 19)
		v |= 4;
	else if (mhz == 25)
		v &= ~4u;
	v = (v & ~3u) | 1;
	if (v != LEE(Z_PMC, 0x60 + cual * 4))
		ESC(Z_PMC, 0x60 + cual * 4, v);
	lpe_apunta("PMC: los relojes PLT_CLK0 a 5, como los deja el firmware: %Xh %Xh %Xh %Xh %Xh %Xh (1h: forzado y a 25 MHz; 5h: forzado y a 19,2; 2h y 3h: apagado; 0h y 4h: según el aparato)",
		   pmc_antes[0], pmc_antes[1], pmc_antes[2], pmc_antes[3], pmc_antes[4], pmc_antes[5]);
	lpe_apunta("PMC: el MCLK del códec, el PLT_CLK%d (%s): estaba en %Xh; ahora %Xh: forzado y a %s MHz", cual, por, v0, LEE(Z_PMC, 0x60 + cual * 4), (v & 4) ? "19,2" : "25");
	{
		/* (su patilla: las PLT_CLK0 a 5 son las GPIO 96 a 101 de GPSCORE; se dice y, con «lpe_patillas=1», se pone en su función) */
		static const u16 pad_clk[6] = { 0x6A0, 0x570, 0x5B0, 0x680, 0x610, 0x640 };
		char n[24];

		formatear(n, sizeof n, "PLT_CLK%d (MCLK)", cual);
		patilla(n, pad_clk[cual]);
	}
	return (v & 4) ? 19200000 : 25000000;
}

/* (SONIDO-3) el LPE de este equipo, para servicio.c: 1 si el núcleo dice que
 * lo hay (con o sin su códec). Abre la caja negra */
int lpe_hay(void)
{
	static int visto = -1;
	int r;

	if (visto >= 0)
		return visto;
#ifdef LPE_SIM
	r = sim_ficha(&ficha);
#else
	r = (int)sc(SC_LPE, 0, (u32)&ficha, sizeof ficha);
#endif
	visto = (r == 1 || (r == 0 && (ficha.hay & 1))) && ficha.version == 1;
	if (visto) {
		reg_n = 0;
		reg_t0 = ahora_us();
		lpe_caja_abre();
	}
	return visto;
}

int lpe_buscar(struct tarjeta *t)
{
	static const u32 hs_de[3][2] = { { 1, 0 }, { 3, 2 }, { 5, 4 } };	/* la transmisión de cada SSP, y la otra por si van al revés */
	char codec[48];
	u32 v, ritmo, k, mclk;
	int r, prueba, mem, modo, h, dram, i, u, con_ram, con_dma, con_dram, pitidos_mal = 0, max_acpi;

	if (!lpe_hay())
		return 0;
#ifdef LPE_SIM
	r = sim_ficha(&ficha);
#else
	r = (int)sc(SC_LPE, 0, (u32)&ficha, sizeof ficha);
#endif
	if (r != 1 || ficha.version != 1) {
		if (r == 0 && (ficha.hay & 1))
			h_apunta("LPE: hay LPE, pero no su códec por I2C (mire ARRANQUE.TXT: «lpe:»)");
		lpe_paso_fin();
		return 0;
	}
	limite = ahora_us() + PLAZO_US;
	rearranques = vacios = 0;
	reanima_con = 0;
	canal = 0;
	jack_visto = -2;
	alt_puesto = 1;
	dma_va = 0;
	lpe_dejado = 0;
	/* (CHROMEBOOK-SONIDO) ¿dice ACPI que el códec es un MAX98090 de Maxim (193C9890)? */
	max_acpi = !strcmp(ficha.hid_codec, "193C9890");
	es_max = 0;
	pmc_visto = 0;
	max_j = max_p[0] = max_p[1] = max_ulk = -2;
	max_alt = max_aur = -1;
	max_ulk_dichos = 0;
	lpe_apunta("LPE: %s en %08Xh (configuración PCI en %08Xh), %u interrupciones%s; códec %s en la I2C%u, %02Xh; PMC en %08Xh", ficha.hid_lpe, ficha.base0,
		   ficha.base1, ficha.n_irq, ficha.cr ? " (Bay Trail-CR)" : "", ficha.hid_codec, ficha.i2c_uid, ficha.esclavo, ficha.pmc);
	if (ultimo_clavado >= 0)
		lpe_apunta("CAJA NEGRA: la vez anterior el equipo se quedó CLAVADO en el paso %s. Ese paso ya no se hace; el registro de esa vez está en SONIDO.CLV. Clavados hasta ahora: %u",
			   ultimo_que, clavados);
	else if (clavados)
		lpe_apunta("CAJA NEGRA: pasos que clavaron el equipo otras veces y no se hacen: %u (SONIDO.PAS)", clavados);
	if (clavados >= MAX_CLAVADOS) {
		error_("el equipo se ha quedado clavado ya cuatro veces con el sonido: no se intenta más (borre SONIDO.PAS para probar otra vez)");
		return 0;
	}
	prueba = ini_n("lpe_prueba", 0);
	forzar_patillas = ini_n("lpe_patillas", 0);
	con_jack = ini_n("lpe_jack", 0);
	con_ram = ini_n("lpe_ram", 2);
	con_dma = ini_n("lpe_dma", 1);
	/* (solo con el LPE de mentira del núcleo, «lpesim»: las pruebas de la caja negra) */
	clava_en = (ficha.hay & 4) ? ini_num_("lpe_clava") : -1;
	if (!lpe_paso(P_ZONAS, "poner a la vista los registros del LPE, del PMC y de las patillas")) {
		error_("el equipo se quedó clavado al poner a la vista los registros del LPE: no se intenta");
		return 0;
	}
	if (!pon_zonas()) {
		error_("no se pueden poner a la vista los registros del LPE");
		return 0;
	}
	mide_ciclos();
	lpe_apunta("procesador: %u ciclos por milisegundo%s", ciclos_ms, ciclos_ms ? "" : " (no se sabe: los tramos de los pitidos, por la cuenta)");
	puerto = ficha.cr ? 0 : 2;
	/* (SONIDO-4) El puerto, por sus patillas: en el Acer One 10 (06/12) ACPI da
	 * 6 interrupciones (no las 5 de «Bay Trail-CR») y se elegía el SSP2, que
	 * corre por dentro pero tiene el reloj y la trama sin sacar (función 0);
	 * el que la BIOS deja cableado al códec es el SSP0 (sus cuatro, en la 1).
	 * Si solo uno de los dos tiene sus cuatro patillas puestas, ese */
	if (patillas_puestas(0) != patillas_puestas(2)) {
		puerto = patillas_puestas(0) ? 0 : 2;
		lpe_apunta("SSP: el puerto del códec es el SSP%d: es el que tiene sus cuatro patillas en su función (el otro, no)", puerto);
	} else
		lpe_apunta("SSP: por las patillas no se sabe el puerto (los dos, o ninguno): el SSP%d, por las interrupciones de ACPI", puerto);
	if ((i = ini_n("lpe_ssp", 9)) == 0 || i == 2)
		puerto = i;
	/* 1. el LPE, a D0, con la memoria y el DMA permitidos */
	if (!lpe_paso(P_D0, "el LPE, a D0 (el PMCSR de su configuración PCI)")) {
		error_("el equipo se quedó clavado al encender el LPE (D0): no se intenta");
		return 0;
	}
#ifndef LPE_SIM
	if (zona[Z_CFG])
#endif
	{
		v = LEE(Z_CFG, 0x84);
		lpe_apunta("LPE: PMCSR %08Xh (D%u), orden PCI %04Xh, identificador %08Xh", v, v & 3, LEE(Z_CFG, 0x04) & 0xFFFF, LEE(Z_CFG, 0x00));
		if (v == 0xFFFFFFFF)
			lpe_apunta("LPE: su configuración PCI no contesta (todo FFh): no se toca");
		else {
			if (v & 3) {
				ESC(Z_CFG, 0x84, v & ~3u);
				lpe_espera_ms(10);
				lpe_apunta("LPE: estaba dormido: a D0 (PMCSR ahora %08Xh)", LEE(Z_CFG, 0x84));
				/* (lo que tarda en despertar del todo, antes de tocar sus registros) */
				lpe_espera_ms(40);
			}
			v = LEE(Z_CFG, 0x04);
			if ((v & 6) != 6) {
				ESC(Z_CFG, 0x04, v | 6);
				lpe_apunta("LPE: orden PCI: se permiten la memoria y el DMA (ahora %04Xh)", LEE(Z_CFG, 0x04) & 0xFFFF);
			}
		}
	}
	if (!lpe_paso(P_SHIM, "leer el SHIM del LPE (sus primeros registros)")) {
		error_("el equipo se quedó clavado al leer los registros del LPE: no se intenta");
		return 0;
	}
	lpe_apunta("SHIM: CSR %08Xh PISR %08Xh PIMR %08Xh ISRX %08Xh IMRX %08Xh CLKCTL %08Xh; M/N del SSP0 %08Xh/%08Xh, del SSP2 %08Xh/%08Xh", LEE(Z_SHIM, SH_CSR),
		   LEE(Z_SHIM, SH_PISR), LEE(Z_SHIM, SH_PIMR), LEE(Z_SHIM, SH_ISRX), LEE(Z_SHIM, SH_IMRX), LEE(Z_SHIM, SH_CLKCTL), LEE(Z_SHIM, SH_DIVH(0)),
		   LEE(Z_SHIM, SH_DIVL(0)), LEE(Z_SHIM, SH_DIVH(2)), LEE(Z_SHIM, SH_DIVL(2)));
	lpe_apunta("SHIM (más): ISRD %08Xh IMRD %08Xh FR_LAT_REQ %08Xh MISC %08Xh; M/N del SSP1 %08Xh/%08Xh", LEE(Z_SHIM, 0x20), LEE(Z_SHIM, 0x30), LEE(Z_SHIM, 0x80),
		   LEE(Z_SHIM, 0x88), LEE(Z_SHIM, SH_DIVH(1)), LEE(Z_SHIM, SH_DIVL(1)));
	if (LEE(Z_SHIM, SH_CSR) == 0xFFFFFFFF && LEE(Z_SSP, SSCR0) == 0xFFFFFFFF) {
		error_("los registros del LPE no contestan (todo FFh): sin corriente o sin reloj");
		return 0;
	}
	/* (sus interrupciones no se usan: tapadas todas, las del SSP y las de los mensajes del DSP) */
	ESC(Z_SHIM, SH_IMRX, LEE(Z_SHIM, SH_IMRX) | 0x3B);
	/* 2. el reloj del códec: PLT_CLK3 del PMC, forzado y a 19,2 MHz */
#ifndef LPE_SIM
	if (zona[Z_PMC])
#endif
	if (lpe_paso(P_RELOJ, max_acpi ? "mirar los relojes del PMC (PLT_CLK0 a 5): el MCLK del códec" : "el reloj del códec (PLT_CLK3 del PMC), forzado y a 19,2 MHz")) {
		v = LEE(Z_PMC, 0x6C);
		for (i = 0; i < 6; i++)
			pmc_antes[i] = LEE(Z_PMC, 0x60 + i * 4);
		pmc_visto = 1;
		if (v == 0xFFFFFFFF)
			lpe_apunta("PMC: no contesta (todo FFh): el reloj del códec no se toca");
		else if (max_acpi)
			/* (el MAX98090 no toma su reloj del PLT_CLK3: se decide en reloj_max, con el códec ya visto) */
			lpe_apunta("PMC: los relojes PLT_CLK0 a 5: %Xh %Xh %Xh %Xh %Xh %Xh (no se toca ninguno todavía)", pmc_antes[0], pmc_antes[1], pmc_antes[2], pmc_antes[3],
				   pmc_antes[4], pmc_antes[5]);
		else {
			ESC(Z_PMC, 0x6C, (v & ~7u) | 5);
			lpe_apunta("PMC: los relojes PLT_CLK0 a 5: %Xh %Xh %Xh %Xh %Xh %Xh; el 3 (MCLK del códec) estaba en %Xh: forzado a 19,2 MHz (ahora %Xh)", LEE(Z_PMC, 0x60),
				   LEE(Z_PMC, 0x64), LEE(Z_PMC, 0x68), v, LEE(Z_PMC, 0x70), LEE(Z_PMC, 0x74), v, LEE(Z_PMC, 0x6C));
		}
	}
	if (!max_acpi)
		patilla("PLT_CLK3 (MCLK)", 0x680);
	lpe_espera_ms(20);
	/* 3. el códec */
	if (!lpe_paso(P_CODEC, "preguntar al códec quién es (I2C%u, %02Xh)", ficha.i2c_uid, ficha.esclavo)) {
		error_("el equipo se quedó clavado al hablar con el códec por I2C: no se intenta");
		return 0;
	}
	/* (CHROMEBOOK-SONIDO) el MAX98090: por ACPI (193C9890) o, si ACPI dice otra
	 * cosa, por lo que contesta (registros de un octeto y la revisión 43h en
	 * FFh: rt5640_identifica da 2) */
	if (max_acpi)
		es_max = max98090_identifica(1, codec, sizeof codec);
	else if ((r = rt5640_identifica(codec, sizeof codec)) == 2)
		es_max = max98090_identifica(0, codec, sizeof codec);
	if (max_acpi || r == 2)
		r = es_max;
	if (!r) {
		formatear(estado.codec, sizeof estado.codec, "%s", codec);
		error_(codec);
		return 0;
	}
	formatear(estado.codec, sizeof estado.codec, "%s (I2C%u, %02Xh)", codec, ficha.i2c_uid, ficha.esclavo);
	if (!lpe_paso(P_CODEC_ENCIENDE, "reiniciar y encender el códec (su reloj, sus interfaces y sus DAC)")) {
		error_("el equipo se quedó clavado al encender el códec: no se intenta");
		return 0;
	}
	if (es_max) {
		char jck[8];

		mclk = reloj_max();
		lpe_espera_ms(20);
		{
			/* (SO-3 de Claude 1, 22/12/2026) «max_altavoz=» pasa de 2Ch (44: 0 dB,
			 * más los 6 fijos de la clase D) solo con «max_altavoz_fuerte=1» al
			 * lado: los altavoces de un Chromebook son pequeños. Y se dice */
			int va = ini_num_("max_altavoz");

			if (va > 0x2C && va <= 0x3F) {
				if (ini_num_("max_altavoz_fuerte") == 1)
					lpe_apunta("códec: AVISO: «max_altavoz=%d» pasa de 0 dB (44) y se acepta por «max_altavoz_fuerte=1» (63 son +14 dB), más los 6 fijos de la clase D: unos altavoces pequeños se pueden estropear", va);
				else {
					lpe_apunta("códec: «max_altavoz=%d» pasa de 0 dB (44): se deja en 44. Para subir de ahí (hasta 63, +14 dB) hace falta además «max_altavoz_fuerte=1» en SONIDO.INI, y unos altavoces pequeños se pueden estropear", va);
					va = 0x2C;
				}
			}
			max98090_volumen(va, ini_num_("max_auricular"));
		}
		if (max98090_enciende(mclk)) {
			error_("el códec MAX98090 no se deja programar por I2C");
			return 0;
		}
		max_jack_modo = ini_num_("max_jack");
		jack_fiado = arch_lee("SONIDO.JCK", jck, sizeof jck) > 0 && jck[0] == '1';
		if (lpe_paso(P_JACK, "el jack de los auriculares (la patilla JACKSNS del códec) y las patillas, que solo se dicen"))
			max98090_jack_prepara();
		lpe_apunta("jack: %s", max_jack_modo == 0 ? "«max_jack=0»: no se mira; suenan las dos salidas" :
			   max_jack_modo == 1 ? "«max_jack=1»: por el códec, sin esperar a verlo cambiar" :
			   max_jack_modo >= 2 && max_jack_modo <= 5 ? "por una patilla de las que dice ACPI («max_jack=» en SONIDO.INI)" :
			   jack_fiado ? "por el códec (otras veces se le vio cambiar: SONIDO.JCK)" :
			   "por el códec, cuando se le vea cambiar (hasta entonces, las dos salidas)");
	} else {
		if (rt5640_enciende(19200000, 1)) {
			error_("el códec no se deja programar por I2C");
			return 0;
		}
		if (lpe_paso(P_JACK, "el jack de los auriculares (JD2 del códec) y las patillas, que solo se dicen"))
			rt5640_jack_prepara();
	}
	/* (las patillas de la interrupción del códec y de los auriculares: solo se dicen) */
	if (es_max)
		lpe_apunta("patillas que dice ACPI con el códec (las del jack, sin saber cuál es cuál): %08Xh vale %d y %08Xh vale %d (-1: no hay)", ficha.am_n > 0 ? ficha.am_pad[0] : 0,
			   ficha.am_n > 0 ? nivel_patilla(ficha.am_pad[0]) : -1, ficha.am_n > 1 ? ficha.am_pad[1] : 0, ficha.am_n > 1 ? nivel_patilla(ficha.am_pad[1]) : -1);
	else
	lpe_apunta("patillas (GPSUS): la del códec %08Xh = %08Xh; las del AMCR: %08Xh = %08Xh y %08Xh = %08Xh", ficha.pad_int,
		   ficha.pad_int ? LEE(Z_SUS, ficha.pad_int & 0xFFF) : 0, ficha.am_pad[0], ficha.am_pad[0] ? LEE(Z_SUS, ficha.am_pad[0] & 0xFFF) : 0,
		   ficha.am_pad[1], ficha.am_pad[1] ? LEE(Z_SUS, ficha.am_pad[1] & 0xFFF) : 0);
	/* (SONIDO-SOF) con el firmware libre SOF (\HISPA\FIRMWARE\SOF-BYT.RI), el SSP y
	 * el DMA los lleva el DSP, como en Linux: es el camino bueno. Sin el
	 * fichero (o con «lpe_sof=0» en SONIDO.INI), lo de antes: a mano */
	if (es_max && (!ini_n("lpe_sof", 1) || !sof_firmware())) {
		/* (el MAX98090 solo suena con el firmware en el DSP: el camino a mano no llegó a sonar ni en el Acer) */
		cod_apaga();
		error_(!ini_n("lpe_sof", 1) ? "«lpe_sof=0» en SONIDO.INI: con el códec MAX98090 hace falta el firmware SOF" :
		       sof_rechazado() ? "el SOF-BYT.RI que hay no es el firmware conocido (su suma no coincide)" :
		       FALTA_SOF);
		return 0;
	}
	if (!ini_n("lpe_sof", 1))
		lpe_apunta("SOF: «lpe_sof=0» en SONIDO.INI: sin firmware, el SSP y el DMA a mano");
	else if (!sof_firmware())
		lpe_apunta(sof_rechazado() ? "SOF: el SOF-BYT.RI que hay no es el conocido (su suma SHA-256 no coincide) y no se carga: sin firmware, el SSP y el DMA a mano (en el Acer One 10 no llega a sonar)" :
			   "SOF: no está el firmware (SOF-BYT.RI en \\HISPA\\FIRMWARE; sin cuentas de usuario, también en X:\\FIRMWARE y \\FIRMWARE): sin él, el SSP y el DMA a mano (en el Acer One 10 no llega a sonar)");
	else {
		char q[80];

		if (con_sof(t, q, sizeof q))
			return 1;
		cod_apaga();
		error_(q);
		return 0;
	}
	/* 4. el SSP: sus patillas, y a qué ritmo corre */
	reloj_ssp = 25000000;
	por_trama = 0;
	if (prueba) {
		/* la memoria de prueba: los dos puertos, medidos, y pitidos a mano:
		 * 1 y 2 por el SSP0 (altavoces, auriculares); 3 y 4 por el SSP2 */
		int mio = puerto, n = 0;

		for (i = 0; i < 2; i++) {
			puerto = i ? 2 : 0;
			if (!lpe_paso(P_SSP + puerto, "medir a qué ritmo corre el SSP%d (a mano, con silencio)", puerto)) {
				n += 2;
				continue;
			}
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
			/* (SONIDO-3) el ritmo con el divisor que se va a usar, medido ANTES
			 * de pitar: tiene que ser el de 48 kHz (96000 muestras o 48000 tramas) */
			ritmo = ssp_mide();
			k = por_trama ? 48000 : 96000;
			lpe_apunta("SSP%d: con el divisor de %u Hz, %u entradas por segundo (hacen falta %u)", puerto, reloj_ssp, ritmo, k);
			if (ritmo < k - k / 6 || ritmo > k + k / 6) {
				lpe_apunta("SSP%d: con ese divisor no va al ritmo de 48 kHz: sin pitidos por él", puerto);
				ssp_dice("mal ritmo");
				n += 2;
				continue;
			}
			for (h = 0; h < 2; h++) {
				n++;
				if (pitidos_mal || fuera_de_plazo() || !lpe_paso(P_PITIDO + n, "%d pitido(s) a mano por el SSP%d y %s", n, puerto, h ? "los auriculares" : "los altavoces"))
					continue;
				rt5640_altavoces(h == 0);
				rt5640_auriculares(h == 1);
				lpe_espera_ms(300);
				if (n == 1 || n == 3)
					rt5640_vuelca(n == 1 ? "antes de pitar por el SSP0" : "antes de pitar por el SSP2");
				lpe_apunta("PRUEBA: %d pitido(s) por el SSP%d y %s", n, puerto, h ? "los AURICULARES" : "los ALTAVOCES");
				for (k = 0; k < (u32)n; k++) {
					if (pio_tono(880, 180) == 1) {
						/* (el SSP ha dejado de correr: ni este pitido ni los de después) */
						pitidos_mal = 1;
						break;
					}
					lpe_espera_ms(180);
				}
				rt5640_altavoces(0);
				rt5640_auriculares(0);
				lpe_espera_ms(500);
			}
		}
		puerto = mio;
		/* (SONIDO-4) En el Acer los cuatro pitidos salieron del SSP a su ritmo y no
		 * se oyó ninguno. Por si al códec no le llega su reloj (MCLK, del PMC):
		 * 5 y 6 pitidos por el puerto del códec y las DOS salidas a la vez, con
		 * el reloj del códec sacado del propio I2S (su BCLK): 5, del de la
		 * AIF1; 6, del de la AIF2. Lo que se oiga dice qué falla */
		reloj_ssp = 25000000;
		ritmo = lpe_vetado(P_SSP + puerto) ? 0 : ssp_mide();
		/* (solo con «lpe_prueba=2»: en el Acer los pitidos sí se oyen, sin auriculares) */
		if (prueba >= 2 && ssp_clasifica(ritmo) && reloj_ssp == 25000000) {
			for (h = 1; h <= 2; h++) {
				n = 4 + h;
				if (pitidos_mal || fuera_de_plazo() || rt5640_perdido() ||
				    !lpe_paso(P_PITIDO + n, "%d pitidos por el SSP%d y las dos salidas, con el reloj del códec sacado del BCLK de la AIF%d", n, puerto, h))
					continue;
				rt5640_reloj(h);
				rt5640_altavoces(1);
				rt5640_auriculares(1);
				lpe_espera_ms(300);
				lpe_apunta("PRUEBA: %d pitido(s) por el SSP%d, altavoces y auriculares, con el reloj del códec del BCLK de la AIF%d", n, puerto, h);
				for (k = 0; k < (u32)n; k++) {
					if (pio_tono(880, 180) == 1) {
						pitidos_mal = 1;
						break;
					}
					lpe_espera_ms(180);
				}
				if (h == 1)
					rt5640_vuelca("con el reloj del BCLK");
				rt5640_altavoces(0);
				rt5640_auriculares(0);
				lpe_espera_ms(400);
			}
			rt5640_reloj(0);
			lpe_espera_ms(20);
		}
		guarda_registro();
	}
	if (rt5640_perdido()) {
		error_("el códec ha dejado de contestar por I2C");
		return 0;
	}
	r = lpe_paso(P_SSP + puerto, "medir a qué ritmo corre el SSP%d", puerto);
	ritmo = 0;
	if (r) {
		patillas_ssp(puerto);
		reloj_ssp = 25000000;
		ritmo = ssp_mide();
		lpe_apunta("SSP%d: su cola se vacía a %u entradas por segundo", puerto, ritmo);
	}
	if (!r || !ssp_clasifica(ritmo)) {
		/* ese puerto no corre: el otro (el SSP0 y el SSP2 son los que se usan para el códec) */
		if (r)
			ssp_dice("no corre");
		puerto = puerto ? 0 : 2;
		ritmo = 0;
		if ((r = lpe_paso(P_SSP + puerto, "medir a qué ritmo corre el SSP%d (el otro)", puerto))) {
			patillas_ssp(puerto);
			reloj_ssp = 25000000;
			ritmo = ssp_mide();
			lpe_apunta("SSP%d (el otro): su cola se vacía a %u entradas por segundo", puerto, ritmo);
		}
		if (!r || !ssp_clasifica(ritmo)) {
			if (r)
				ssp_dice("no corre");
			error_("el SSP del LPE no corre (su cola no se vacía): sin reloj");
			rt5640_apaga();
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
	if (lpe_paso(P_SALIDAS, "encender las dos salidas del códec (altavoces y auriculares)")) {
		r = rt5640_altavoces(1) | rt5640_auriculares(1);
		if (r || rt5640_fallos())
			lpe_apunta("códec: %d transferencias I2C han fallado al encender las salidas", rt5640_fallos());
		rt5640_vuelca("listo");
	}
	if (rt5640_perdido()) {
		error_("el códec ha dejado de contestar por I2C");
		return 0;
	}
	if (!con_dma) {
		error_("«lpe_dma=0» en SONIDO.INI: el DMA no se prueba (sin él no hay sonido: solo los pitidos a mano)");
		rt5640_apaga();
		return 0;
	}
	/* 6. el DMA: se prueba hasta dar con un modo que dé vueltas */
	/* (SONIDO-4) LA DRAM DEL DSP NO SE TOCA: escribir en ella con el DSP en
	 * reinicio (CSR 01E40001h) es lo que dejó clavado el Acer One 10 con la
	 * Sonido-2 y con la Sonido-3 (el paso 31 de la caja negra, 06/12; al
	 * saltárselo, el equipo siguió). El anillo va en la memoria del equipo.
	 * Solo con «lpe_dram=1» en SONIDO.INI se prueba (otros equipos) */
	con_dram = ini_n("lpe_dram", 0);
	dram = con_dram && lpe_paso(P_DRAM, "probar si se puede escribir en la DRAM del DSP") ? dram_va() : 0;
	if (con_dram)
		lpe_apunta("DRAM del DSP: %s desde aquí (CSR %08Xh)", dram ? "se puede escribir y leer" : "NO se puede escribir", LEE(Z_SHIM, SH_CSR));
	else
		lpe_apunta("DRAM del DSP: no se toca (en el Acer One 10, escribir en ella con el DSP en reinicio deja el equipo clavado); CSR %08Xh", LEE(Z_SHIM, SH_CSR));
	if (!con_ram)
		lpe_apunta("«lpe_ram=0» en SONIDO.INI: el DMA no se prueba con el anillo en la memoria del equipo");
	else if (con_ram < 2)
		lpe_apunta("«lpe_ram=1» en SONIDO.INI: con el anillo en la memoria del equipo solo se prueba la recarga (el DMA solo lee de ella), sin la lista enlazada");
	else
		lpe_apunta("DMA: con el anillo en la memoria del equipo: la recarga automática, la recarga con borrado y, lo último, la lista enlazada (el DMA la lee de la memoria y escribe en ella lo hecho)");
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
			if (mem == 1 && (i == 1 || !con_ram))
				continue;	/* (la del equipo ya se ha probado, o no se quiere) */
			/* ((SONIDO-5) en la memoria del equipo, por este orden: la recarga, la
			 * recarga con borrado y, lo último, la lista enlazada) */
			for (k = 0; k < 8 && !dma_va; k++) {
					/* (el otro «handshake» solo se prueba con la recarga: si con él tampoco anda, no es el del SSP) */
					static const u8 orden_ram[8][2] = { { 0, 1 }, { 0, 2 }, { 0, 3 }, { 0, 0 }, { 1, 1 }, { 1, 2 }, { 1, 3 }, { 1, 0 } };
					static const u8 orden_dram[8][2] = { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 }, { 1, 0 }, { 1, 1 }, { 1, 2 }, { 1, 3 } };

					h = mem ? orden_ram[k][0] : orden_dram[k][0];
					modo = mem ? orden_ram[k][1] : orden_dram[k][1];
					if (fuera_de_plazo() || no_contesta())
						continue;
					if (modo == 3 && !reanima_con)
						continue;
					/* (SONIDO-3) con el anillo en la memoria del equipo, SOLO la recarga
					 * automática: ahí el DMA no hace más que LEER del anillo. Con la
					 * lista enlazada lee la lista de la memoria y escribe en ella lo
					 * hecho: si no viera la memoria donde se cree, haría lo que dijera
					 * lo que encontrase (también escribir donde fuera). Con «lpe_ram=2»
					 * en SONIDO.INI se prueba también */
					if (mem == 1 && modo == 0 && con_ram < 2)
						continue;
					if (!lpe_paso(P_DMA + u * 16 + mem * 8 + h * 4 + modo, "probar el DMA con el anillo en %s, %s, handshake %u%s", mem ? "la memoria del equipo" : "la DRAM del DSP",
						      modo == 3 ? "recarga reanimada" : modo == 2 ? "recarga con borrado" : modo ? "recarga automática" : "lista enlazada", hs_de[puerto][h], u ? ", los trozos en transferencias" : ""))
						continue;
					if (dma_prueba(mem, modo, hs_de[puerto][h])) {
						dma_va = 1;
						dma_mem = mem;
						dma_modo = modo;
						dma_hs = hs_de[puerto][h];
					}
				}
		}
		if (!dma_va && i == 0 && con_dram && !dram && !lpe_vetado(P_DRAM) && lpe_paso(P_DSP, "sacar el DSP del reinicio, parado (para poder escribir en su DRAM)")) {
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
		if (no_contesta())
			error_("los registros del LPE han dejado de contestar (todo FFh) al probar el DMA");
		else if (fuera_de_plazo())
			error_("el sonido tarda demasiado en arrancar (más de 45 s): se deja (mire SONIDO.LOG)");
		else
			error_(sof_firmware() ? "el DMA del LPE no da vueltas en ningún modo (mire SONIDO.LOG)" :
			       sof_rechazado() ? "el SOF-BYT.RI que hay no es el firmware conocido (su suma no coincide)" :
			       FALTA_SOF);
		rt5640_apaga();
		return 0;
	}
	/* (SONIDO-5) LA PRUEBA DE QUE EL DMA LEE ESTA MEMORIA: hasta ahora solo se
	 * sabe que su lectura avanza por las direcciones del anillo; nunca ha
	 * sonado nada salido de él. Un tono largo (750 Hz, suave, 0,8 s, por las
	 * dos salidas) puesto en el anillo y tocado por el DMA con el modo
	 * elegido: si se oye limpio, el DMA lee de aquí y no hay huecos; si se oye
	 * con chasquidos, hay huecos al dar la vuelta; si no se oye, lee de otro sitio */
	if (lpe_paso(P_TONO, "un tono largo (0,8 s) por el DMA: lo que hay en el anillo, tocado con el modo elegido")) {
		u32 antes, vueltas = 0, quieto = 0, mas = 0;

		anillo_tono(dma_mem);
		lpe_apunta("PRUEBA: un tono largo por el DMA (SSP%d, las dos salidas): debe oírse un pitido suave y seguido de casi un segundo", puerto);
		if (dma_arranca(dma_mem, dma_modo, dma_hs)) {
			antes = LEE(Z_DMA, D_SAR);
			for (k = 0; k < 80; k++) {
				lpe_espera_ms(10);
				if (dma_modo == 2)
					dma_borrado();
				v = LEE(Z_DMA, D_SAR);
				if (v == antes && dma_modo == 3)
					peldano(reanima_con);
				if (v < antes)
					vueltas++;
				if (v == antes) {
					if (++quieto > mas)
						mas = quieto;
				} else
					quieto = 0;
				antes = v;
			}
			lpe_apunta("  (el tono: %u vueltas al anillo; lo más quieta la lectura, %u ms; la cola del SSP %s)", vueltas, mas * 10,
				   (LEE(Z_SSP, S(SSSR)) & TUR) ? "se ha quedado vacía alguna vez" : "no se ha quedado vacía");
			dma_para();
		}
		memset(an[dma_mem], 0, ANILLO);
		lpe_espera_ms(400);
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
	formatear(estado.detalle, sizeof estado.detalle, "48000 Hz, 16 bits; sin firmware: DMA en %s, %s", dma_mem ? "RAM" : "la DRAM", dma_modo == 3 ? "recarga reanimada" : dma_modo == 2 ? "recarga con borrado" : dma_modo ? "recarga" : "lista");
	lpe_apunta("EN MARCHA: SSP%d, DMA con el anillo en %s y %s, handshake %u%s", puerto, dma_mem ? "la memoria del equipo" : "la DRAM del DSP",
		   dma_modo == 3 ? "recarga reanimada" : dma_modo == 2 ? "recarga con borrado" : dma_modo ? "recarga automática" : "lista enlazada", dma_hs, ts_div == 1 ? "" : " (los trozos, en transferencias)");
	t->empezar = lpe_empezar;
	t->posicion = lpe_posicion;
	t->cada_vez = lpe_cada_vez;
	t->vigilar = lpe_vigilar;
	t->callar = lpe_callar;
	guarda_registro();
	lpe_paso_fin();
	return 1;
}
