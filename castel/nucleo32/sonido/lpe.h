/* lpe.h - (SONIDO-BT) SONIDO.BIN: lo común de lpe.c (el LPE de Intel de las
 * tabletas Bay Trail: sus SSP y su DMA, sin cargar nada en el DSP) y
 * rt5640.c (su códec por I2C); y (SONIDO-SOF) sof.c (el mismo LPE con el
 * firmware libre SOF en el DSP). Las dos estructuras que se pasan con el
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

/* ---- (SONIDO-SOF) sof.c: el LPE con el firmware libre SOF en su DSP ---- */
#define LPE_P_SOF_PARAR 60		/* los pasos de la caja negra */
#define LPE_P_SOF_CARGAR 61
#define LPE_P_SOF_CORRER 62
#define LPE_P_SOF_TOPOLOGIA 63
#define LPE_P_SOF_FLUJO 64
int sof_firmware(void);			/* los octetos de SOF-BYT.RI, o 0 si no está, no vale o su suma no es la conocida */
int sof_rechazado(void);		/* había fichero, pero su suma SHA-256 no es la conocida: no se ha cargado */
int sof_arranca(int ssp, u32 anillo_fis, u8 *tabla, u32 tabla_fis);	/* 1: cargado, en marcha y con su tubería */
int sof_empezar(void);			/* el flujo en marcha: el DSP lee el anillo */
u32 sof_posicion(void);
void sof_cada_vez(void);
int sof_vigila(void);			/* 0: el firmware se ha caído, o no lee */
void sof_callar(void);
const char *sof_version(void);
/* lo que sof.c toma de lpe.c: la zona del LPE (desplazamientos de C0000h a 145000h), el reloj y los archivos */
u32 lpe_bar_lee(u32 off);
void lpe_bar_escribe(u32 off, u32 v);
u64 lpe_us(void);
void lpe_espera_us(u32 us);
int lpe_archivo(const char *ruta, void *d, u32 cabe);	/* los octetos leídos, o -1 */
char lpe_unidad_sistema(void);	/* (vuelta del 10/12/2026) la letra de la unidad DEL SISTEMA (SC_INFO_UNIDAD, del_sistema = 1); 0 si no se sabe */
int lpe_hay_cuentas(char unidad);		/* ¿hay (o hubo) cuentas de usuario? (USUARIOS.* en la lista de \HISPA) */
void lpe_sha256(const void *d, u32 n, u8 r[32]);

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

/* ---- (CHROMEBOOK-SONIDO) max98090.c: el códec MAX98090 de los Chromebook Bay Trail ---- */
int max_lee(u8 reg, u8 *v);
int max_escribe(u8 reg, u8 v);
int max98090_identifica(int por_acpi, char *d, int cabe);	/* 1 si lo es */
int max98090_enciende(u32 mclk);	/* 0 si va: reinicio, reloj, esclavo I2S de 16 bits y los DAC; las salidas, apagadas */
int max98090_altavoces(int si);
int max98090_auriculares(int si);
int max98090_volumen(int altavoz, int auricular);	/* los pasos del códec (18h a 3Fh; 00h a 1Fh); fuera de eso, no se cambia */
int max98090_silencio(int si);
int max98090_jack_prepara(void);
int max98090_jack(void);		/* -1, o: bit 1 LSNS, bit 0 JKSNS (3: nada enchufado; 0: auriculares; 1: con micrófono) */
int max98090_estado(void);		/* -1, o su registro 01h (20h: el PLL no está enganchado a la trama) */
int max98090_fallos(void);
int max98090_perdido(void);
int max98090_apaga(void);	/* 0, o no se ha podido (perdido, o falla el I2C) */
void max98090_vuelca(const char *cuando);
extern u32 lpe_salida_pedida;		/* (lpe.c) lo pedido a mano en Configuración > Sonido: 0 automática, 1 altavoces, 2 auriculares, 3 las dos */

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
int sim_archivo(const char *nombre, char *d, u32 n, int escribir);
u32 sim_bar_lee(u32 off);		/* (SONIDO-SOF) la zona del LPE con su DSP de mentira (tests/sonido/dsp_sim.c) */
void sim_bar_escribe(u32 off, u32 v);
int sim_archivo_ruta(const char *ruta, void *d, u32 cabe);	/* lee (los octetos, o -1) o escribe (0 si va) */
int sim_hay_cuentas(void);
char sim_unidad_sistema(void);
void sim_clavado(void);			/* el equipo, clavado a propósito (lpe_clava) */
#endif

#endif
