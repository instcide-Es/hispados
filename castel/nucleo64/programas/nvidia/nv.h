/* nv.h - Hispa-64, etapa 14 (docs/64/HISPA-64.md, sección 48): la tarjeta
 * gráfica NVIDIA (de Turing en adelante). Lo común de la sonda: lo que se
 * pregunta a la tarjeta (sus registros, por la BAR0), lo que se saca de su
 * VBIOS y del firmware GSP, y cómo se dice.
 *
 * La sonda NO escribe en la tarjeta más que el bit de la «sombra» de la ROM
 * (el 0 de 0x088050, el espejo del registro 0x50 de su configuración PCI: lo
 * mismo que hace nouveau para leer la PROM), y lo deja como estaba. Todo lo
 * demás es leer.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * Lo de la VBIOS y del firmware sigue a nouveau (Linux, drivers/gpu/drm/
 * nouveau: licencia MIT, Copyright 2012-2023 Red Hat Inc.) y a
 * open-gpu-kernel-modules de NVIDIA (MIT): ver nv_vbios.c y nv_fw.c. */
#ifndef HISPA64_NV_H
#define HISPA64_NV_H

#include <stdint.h>
#include <stddef.h>

/* ---- el acceso a la tarjeta: la BAR0 (16 MB de registros) ---- */
typedef struct nv_hw {
	uint32_t (*rd32)(void *c, uint32_t off);
	void (*wr32)(void *c, uint32_t off, uint32_t v);
	void *c;
} nv_hw;

/* ---- las familias ---- */
enum {
	NV_FAM_NADA = 0,	/* no contesta (0xFFFFFFFF) o no es de NVIDIA */
	NV_FAM_ANTIGUA,		/* anterior a Turing (Maxwell, Pascal, Volta...): no es de esta etapa */
	NV_FAM_TURING,		/* TU10x, TU11x (GSP con su firmware tu10x) */
	NV_FAM_AMPERE,		/* GA10x (el GA100, de cálculo, aparte: no tiene pantalla) */
	NV_FAM_ADA,		/* AD10x */
	NV_FAM_NUEVA		/* Hopper, Blackwell... (más adelante) */
};

/* ---- lo que dice la VBIOS ---- */
#define NV_MAX_IMAGENES 8
typedef struct nv_imagen {
	uint32_t base, tam;
	uint8_t tipo, ultima;
	uint16_t fab, apa;
} nv_imagen;

typedef struct nv_fwsec {
	int hay;		/* la entrada 0x85 de la tabla de los falcon (la «PMU table» del BIT 'p') */
	uint32_t desc;		/* dónde está su descripción (ya con la «imagen D»: ver nv_vbios.c) */
	int version;		/* 2 (Turing) o 3 (Ampere y Ada: con firma PKC) */
	uint32_t hdr, tam_desc;
	/* v3 */
	uint32_t pkc, interfaz, imem_fis, imem_tam, imem_virt, dmem_fis, dmem_tam;
	uint16_t motores, versiones_firma;
	uint8_t ucode_id, n_firmas;
	/* v2 */
	uint32_t imem_sec_base, imem_sec_tam, dmem_off;
	/* la interfaz con el controlador (la «appif»): el DMEMMAPPER */
	int appif_bien;
	uint32_t dmap_off, dmap_firma, dmap_cmd_in, dmap_cmd_in_tam, dmap_mask0, dmap_mask1;
	uint16_t dmap_version;
	/* la firma que vale con los fusibles de esta tarjeta (solo Ampere y Ada) */
	int fusible_leido;
	uint32_t fusible;
	int firma_idx;		/* < 0: ninguna vale */
} nv_fwsec;

typedef struct nv_vbios {
	uint8_t *rom;
	uint32_t n;		/* lo leído de la PROM (hasta el final de la última imagen) */
	uint32_t cabe;
	uint32_t usado;		/* hasta el final de la última imagen */
	int n_img;
	nv_imagen img[NV_MAX_IMAGENES];
	uint32_t img0_tam, imgd_base;	/* la «imagen D» (tipo 0xE0): donde caen las direcciones de más allá de la primera */
	int suma_bien;		/* la suma de la primera imagen (la x86), 0 */
	uint32_t bit;		/* dónde está el BIT («\xff\xb8BIT»), o 0 */
	char version[24];	/* 94.06.2f.00.4a, como nvidia-smi */
	uint32_t pmu_tabla;
	int pmu_n;
	nv_fwsec fwsec;
	uint32_t sombra_antes, sombra_despues;	/* 0x088050, antes y después de leer */
} nv_vbios;

/* ---- lo que dice el firmware GSP (de linux-firmware, puesto por el usuario) ---- */
typedef struct nv_archivo_fw {
	const char *nombre;	/* booter_load-535.113.01.bin... */
	int esta;		/* 0 no está, 1 está y está bien, -1 está pero mal */
	char ruta[160];
	long tam;
	char sha[65];
	int sha_conocido;	/* el SHA-256 es el de linux-firmware (535.113.01) */
	char motivo[96];
} nv_archivo_fw;

typedef struct nv_firmware {
	char version[16];	/* .fwversion del ELF: «535.113.01» */
	uint64_t fwimage_tam;	/* .fwimage: lo que va a la memoria del sistema para el GSP */
	uint32_t firma_tam;	/* .fwsignature_ga10x (o tu10x, ad10x) */
	char seccion_firma[32];
	/* booter_load (en el SEC2) */
	uint32_t bl_os_code, bl_os_data, bl_os_data_tam, bl_apps, bl_app0, bl_app0_tam, bl_n_firmas;
	uint32_t bl_fuse_ver, bl_engine, bl_ucode;
	/* bootloader (RISC-V, el «monitor») */
	uint32_t rv_version, rv_mon_code, rv_mon_code_tam, rv_mon_data, rv_mon_data_tam, rv_manifest, rv_manifest_tam, rv_datos_tam;
	nv_archivo_fw arch[4];	/* gsp, booter_load, booter_unload, bootloader */
	int todo_bien;
} nv_firmware;

/* ---- la sonda entera ---- */
typedef struct nv_sonda {
	/* paso 1: la identidad */
	uint32_t boot0, boot1, boot42, chipset, chiprev, correa;
	int familia;
	const char *nombre;	/* «GA106» */
	const char *dir_fw;	/* «ga102»: la carpeta de su firmware GSP en linux-firmware */
	const char *dir_chip;	/* «ga106» */
	const char *firma_gsp;	/* «.fwsignature_ga10x» */
	uint32_t cristal_khz;
	int vgpu;
	/* paso 2: la memoria de la tarjeta y lo que está en marcha */
	uint64_t vram;
	uint32_t vga_ws;	/* 0x625f04: dónde está la «VGA workspace» (lo de la pantalla del firmware) */
	uint64_t vga_ws_dir;
	uint64_t frts_dir;	/* dónde iría FRTS (1 MB, debajo de la VGA workspace): para el paso del GSP */
	uint32_t wpr2_lo, wpr2_hi;
	uint32_t gsp_hwcfg, gsp_riscv, gsp_mbox0, gsp_mbox1, gsp_cpuctl;
	uint32_t sec2_hwcfg, sec2_riscv, sec2_mbox0, sec2_mbox1;
	int gsp_en_marcha;	/* el RISC-V del GSP ya corre (otro sistema lo dejó: hará falta reiniciarlo) */
	/* paso 3: la VBIOS */
	nv_vbios bios;
	/* paso 4: el firmware */
	nv_firmware fw;
	/* hasta dónde ha llegado (1 a 6) */
	int paso;
	int fallos;
} nv_sonda;

/* ---- cómo se dice (lo pone quien llama: NVIDIAD a la pantalla y a NVIDIA.TXT) ---- */
extern void (*nv_dice)(const char *linea);
void nv_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* ---- nv_chip.c ---- */
int nv_identifica(nv_hw *hw, nv_sonda *s);	/* paso 1: 0 si es de Turing en adelante */
void nv_estado(nv_hw *hw, nv_sonda *s);		/* paso 2 */
void nv_falcons(nv_hw *hw, nv_sonda *s);	/* paso 4 */
const char *nv_familia_nombre(int f);

/* ---- nv_vbios.c ---- */
#define NV_PROM_MAX 0x100000
int nv_vbios_lee(nv_hw *hw, nv_vbios *b, uint8_t *buf, uint32_t cabe);	/* de la PROM (BAR0 + 0x300000) */
int nv_vbios_analiza(nv_vbios *b, const uint8_t *rom, uint32_t n);
void nv_vbios_fusibles(nv_hw *hw, nv_sonda *s);	/* la firma de FWSEC que vale en esta tarjeta */
uint8_t nv_rd08(const nv_vbios *b, uint32_t a);
uint16_t nv_rd16(const nv_vbios *b, uint32_t a);
uint32_t nv_rd32(const nv_vbios *b, uint32_t a);

/* ---- nv_fw.c ---- */
/* lee un archivo entero (lo pone quien llama: NVIDIAD con open/read; la prueba, con stdio) */
typedef long (*nv_lee_archivo)(const char *ruta, uint8_t **datos);
int nv_firmware_mira(nv_sonda *s, const char *const *carpetas, int n_carpetas, nv_lee_archivo lee, void (*suelta)(uint8_t *));
int nv_fw_gsp_elf(nv_firmware *f, const uint8_t *d, long n, const char *seccion_firma);
int nv_fw_booter(nv_firmware *f, const uint8_t *d, long n, int carga);
int nv_fw_bootloader(nv_firmware *f, const uint8_t *d, long n);
void nv_sha256(const uint8_t *d, size_t n, char hex[65]);

/* ---- nv_sonda.c: los pasos, por orden ---- */
typedef struct nv_entorno {
	nv_hw *hw;
	const char *const *carpetas;	/* dónde buscar el firmware */
	int n_carpetas;
	nv_lee_archivo lee;
	void (*suelta)(uint8_t *);
	uint8_t *rom;			/* NV_PROM_MAX octetos para la VBIOS */
	/* al acabar cada paso (NVIDIAD: guarda NVIDIA.TXT y ARRANQUE.TXT en la memoria) */
	void (*paso_hecho)(int paso, nv_sonda *s);
	/* antes de empezarlo (lo mismo: si se cuelga ahí, el archivo lo dice) */
	void (*paso_empieza)(int paso, const char *que);
} nv_entorno;

int nv_sonda_entera(nv_entorno *e, nv_sonda *s);

/* ---- nv_sim.c: una GA106 de mentira (las pruebas, en el anfitrión y en QEMU) ---- */
enum { NV_SIM_GA106 = 0, NV_SIM_APAGADA, NV_SIM_GP107, NV_SIM_ROM_MALA, NV_SIM_TU116, NV_SIM_AD106, NV_SIM_GSP_EN_MARCHA };
typedef struct nv_sim {
	int caso;
	uint32_t boot0;
	uint32_t sombra;	/* 0x088050 */
	uint8_t rom[NV_PROM_MAX];
	uint32_t rom_n;
	uint32_t escrituras, escrituras_malas, ultima_mala;
	uint32_t lecturas_prom, lecturas_prom_con_sombra;
} nv_sim;

void nv_sim_prepara(nv_sim *m, int caso);
uint32_t nv_sim_rd32(void *c, uint32_t off);
void nv_sim_wr32(void *c, uint32_t off, uint32_t v);
/* el firmware de mentira (con la misma forma que el de verdad): para la prueba de QEMU */
long nv_sim_fw(const char *nombre, uint8_t **d);

#endif
