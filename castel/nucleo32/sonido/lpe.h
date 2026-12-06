/* lpe.h - (SONIDO-BT) SONIDO.BIN: lo común de lpe.c (el LPE de Intel de las
 * tabletas Bay Trail: sus SSP y su DMA, sin cargar nada en el DSP) y
 * rt5640.c (su códec por I2C). Las dos estructuras que se pasan con el
 * núcleo son las de nucleo32/lpe.cas (Ficha_lpe y Paso_i2c): si cambia una,
 * la otra.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef LPE_H
#define LPE_H

#define SC_LPE 163
#define TARJETA_LPE 5

struct lpe_ficha {			/* 112 octetos */
	u32 version, hay, base0, base1, base2, n_irq, irq0;	/* hay: bit 0, el LPE; 1, su códec; 2, (SONIDO-3) el de mentira de las pruebas («lpesim») */
	u32 i2c_uid, esclavo, hz, pad_int, modo;
	u32 am_n, am_pad[4];
	u32 pmc, cr;
	char hid_lpe[16], hid_codec[16];
};
struct lpe_i2c {
	u32 n_esc, n_lee;
	u8 esc[8], lee[8];
};

/* ---- lpe.c ---- */
int lpe_buscar(struct tarjeta *t);	/* 1 si hay LPE con su códec y suena */
int lpe_i2c(const u8 *w, int nw, u8 *r, int nr);	/* con el códec: 0 si va */
void lpe_apunta(const char *f, ...);	/* a SONIDO.LOG (y al puerto serie) */
void lpe_espera_ms(u32 ms);
/* (SONIDO-3) la caja negra (\SONIDO.PAS): el paso que se va a hacer, escrito
 * en el disco antes de hacerlo; si el equipo se queda clavado, al arrancar
 * otra vez ese paso no se repite */
#define LPE_P_SONDAS 1			/* (servicio.c) buscar las tarjetas de siempre: HD Audio, AC'97 y Sound Blaster */
int lpe_hay(void);			/* 1 si el núcleo dice que este equipo tiene LPE (y abre la caja negra) */
void lpe_caja_abre(void);
int lpe_paso(int id, const char *f, ...);	/* 0: ese paso clavó el equipo otra vez: no se hace */
int lpe_vetado(int id);
void lpe_paso_fin(void);

/* ---- rt5640.c ---- */
int rt_lee(u8 reg, u16 *v);
int rt_escribe(u8 reg, u16 v);
int rt_cambia(u8 reg, u16 mascara, u16 v);
int rt5640_identifica(char *d, int cabe);
int rt5640_enciende(u32 mclk, int bclk64);
int rt5640_altavoces(int si);
int rt5640_auriculares(int si);
int rt5640_jack_prepara(void);
int rt5640_jack(void);
int rt5640_fallos(void);
int rt5640_reloj(int de);		/* (SONIDO-4) el PLL del códec: 0, de MCLK (19,2 MHz); 1 o 2, del BCLK de la AIF1 o de la AIF2 (3,072 MHz) */
int rt5640_perdido(void);		/* (SONIDO-3) ha dejado de contestar: ya no se le habla */
void rt5640_apaga(void);
void rt5640_vuelca(const char *cuando);

/* ---- las pruebas en el equipo de compilación (tests/sonido/lpe_sim.c): el
 * LPE, el PMC, las patillas, el reloj y el códec, de mentira ---- */
#ifdef LPE_SIM
u32 sim_lee(int zona, u32 off);
void sim_escribe(int zona, u32 off, u32 v);
u64 sim_us(void);
void sim_espera_us(u32 us);
int sim_i2c(const u8 *w, int nw, u8 *r, int nr);
int sim_ficha(struct lpe_ficha *f);
u8 *sim_memoria(int cual, u32 *dir_dma);	/* 0: el anillo en la DRAM; 1: su lista; 2 y 3: en la RAM del anfitrión */
void sim_registro(const char *t);
void sim_tapa(int si);			/* (SONIDO-3) las interrupciones tapadas (para medir cuánto) */
u64 sim_ciclos(void);
int sim_archivo(const char *nombre, char *d, u32 n, int escribir);	/* lee (los octetos, o -1) o escribe (0 si va) */
void sim_clavado(void);			/* el equipo, clavado a propósito (lpe_clava) */
#endif

#endif
