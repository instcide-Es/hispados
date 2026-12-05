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
	u32 version, hay, base0, base1, base2, n_irq, irq0;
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
#endif

#endif
