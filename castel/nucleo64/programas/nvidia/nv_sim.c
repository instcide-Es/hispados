/* nv_sim.c - Hispa-64, etapa 14 (sección 36): una NVIDIA de mentira para
 * las pruebas (QEMU no tiene ninguna): los registros que mira la sonda, con
 * los valores de una GA106 (la RTX 3060 del PC de Albinyana), y una VBIOS
 * hecha aquí con la misma forma que las de verdad (la imagen x86 con el BIT,
 * la EFI y la «D» con la tabla de los falcon y FWSEC v3 con su DMEMMAPPER).
 * Lleva la cuenta de lo que se escribe (solo se deja la sombra de la ROM,
 * 0x088050) y de si la PROM se lee con la sombra quitada (si no, da basura,
 * como una tarjeta de verdad daría la copia de la memoria).
 * Casos: GA106, apagada (0xFFFFFFFF), GP107 (la GTX 1050 del ASUS: no es de
 * esta etapa), la VBIOS mala, TU116, AD106 y el GSP ya en marcha.
 * Y el firmware de mentira (nv_sim_fw): con la forma del de linux-firmware,
 * pequeño y sin nada de NVIDIA dentro.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "nv.h"
#include <string.h>
#include <stdlib.h>

static void p16(uint8_t *d, uint16_t v) { d[0] = (uint8_t)v; d[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *d, uint32_t v) { p16(d, (uint16_t)v); p16(d + 2, (uint16_t)(v >> 16)); }
static void p64(uint8_t *d, uint64_t v) { p32(d, (uint32_t)v); p32(d + 4, (uint32_t)(v >> 32)); }

/* una imagen: la firma, el PCIR y el NPDE */
static void imagen(uint8_t *r, uint32_t base, uint16_t sig, const char *pcir, uint8_t tipo, uint32_t tam, int ultima_pcir, int ultima_npde)
{
	uint8_t *i = r + base;
	p16(i, sig);
	i[2] = (uint8_t)(tam / 512);
	p16(i + 0x18, 0x1a0);
	memcpy(i + 0x1a0, pcir, 4);
	p16(i + 0x1a4, 0x10de);
	p16(i + 0x1a6, 0x2503);			/* la RTX 3060 */
	p16(i + 0x1aa, 0x18);
	i[0x1ac] = 3;
	i[0x1af] = 3;				/* la clase: pantalla */
	p16(i + 0x1b0, (uint16_t)(tam / 512));
	i[0x1b4] = tipo;
	i[0x1b5] = ultima_pcir ? 0x80 : 0;
	memcpy(i + 0x1c0, "NPDE", 4);
	p16(i + 0x1c4, 0x0100);
	p16(i + 0x1c6, 0x10);
	p16(i + 0x1c8, (uint16_t)(tam / 512));
	i[0x1ca] = ultima_npde ? 0x80 : 0;
}

static void haz_rom(nv_sim *m)
{
	uint8_t *r = m->rom;
	const uint32_t I0 = 0x10000, I1 = 0x10000, ID = 0x20000;	/* los tamaños */
	const uint32_t d = I0 + I1;					/* dónde empieza la «D» */
	uint32_t desc, img, dmem, k;
	uint8_t s = 0;

	memset(r, 0xff, NV_PROM_MAX);
	memset(r, 0, d + ID);
	imagen(r, 0, 0xaa55, "PCIR", 0x00, I0, 0, 0);
	imagen(r, I0, 0xaa55, "PCIR", 0x03, I1, 1, 0);	/* la EFI: «la última» en el PCIR, no en el NPDE */
	imagen(r, d, 0x4e56, "NPDS", 0xe0, ID, 1, 1);
	/* el BIT, en la primera: 'i' (la versión) y 'p' (la tabla de los falcon) */
	memcpy(r + 0x600, "\xff\xb8" "BIT\0", 6);
	p16(r + 0x606, 0x0100);
	r[0x608] = 12;
	r[0x609] = 6;
	r[0x60a] = 2;
	r[0x60c] = 'i'; r[0x60d] = 2; p16(r + 0x60e, 0x3c); p16(r + 0x610, 0x700);
	r[0x612] = 'p'; r[0x613] = 2; p16(r + 0x614, 4); p16(r + 0x616, 0x710);
	memcpy(r + 0x700, "\x00\x2f\x06\x94\x4a", 5);		/* 94.06.2f.00.4a */
	p32(r + 0x710, I0 + 0x100);				/* (más allá de la primera: cae en la «D») */
	/* la tabla de los falcon, en la «D» + 0x100: 3 entradas de 6 octetos */
	r[d + 0x100] = 1; r[d + 0x101] = 6; r[d + 0x102] = 6; r[d + 0x103] = 3;
	r[d + 0x106] = 0x45; p32(r + d + 0x108, 0);
	r[d + 0x10c] = 0x85; p32(r + d + 0x10e, I0 + 0x200);	/* FWSEC */
	r[d + 0x112] = 0x86; p32(r + d + 0x114, 0);
	/* FWSEC v3: la descripción (44 octetos), 2 firmas de 384, IMEM y DMEM */
	desc = d + 0x200;
	p32(r + desc, (uint32_t)(0x2c + 2 * 384) << 16 | 3 << 8 | 1);
	p32(r + desc + 4, 0x1600);
	p32(r + desc + 8, 0x40);		/* PKCDataOffset */
	p32(r + desc + 12, 0x10);		/* InterfaceOffset */
	p32(r + desc + 16, 0);
	p32(r + desc + 20, 0x1000);		/* IMEMLoadSize */
	p32(r + desc + 24, 0);
	p32(r + desc + 28, 0);
	p32(r + desc + 32, 0x600);		/* DMEMLoadSize */
	p16(r + desc + 36, 0x400);		/* EngineIdMask: el GSP */
	r[desc + 38] = 9;			/* UcodeId */
	r[desc + 39] = 2;			/* SignatureCount */
	p16(r + desc + 40, 0x3);		/* SignatureVersions */
	for (k = 0; k < 2 * 384; k++)
		r[desc + 0x2c + k] = (uint8_t)(k * 7 + 3);
	img = desc + 0x2c + 2 * 384;
	for (k = 0; k < 0x1000; k++)
		r[img + k] = (uint8_t)(k ^ 0x5a);
	dmem = img + 0x1000;
	r[dmem + 0x10] = 1; r[dmem + 0x11] = 4; r[dmem + 0x12] = 8; r[dmem + 0x13] = 2;
	p32(r + dmem + 0x14, 3); p32(r + dmem + 0x18, 0x80);
	p32(r + dmem + 0x1c, 4); p32(r + dmem + 0x20, 0x100);	/* el DMEMMAPPER */
	memcpy(r + dmem + 0x100, "DMAP", 4);
	p16(r + dmem + 0x104, 3);
	p16(r + dmem + 0x106, 0x40);
	p32(r + dmem + 0x108, 0x200);
	p32(r + dmem + 0x10c, 0x100);
	p32(r + dmem + 0x100 + 52, 1u << 0x15 | 1u << 0x19);
	/* la suma de la primera imagen: 0 */
	for (k = 0; k < I0 - 1; k++)
		s += r[k];
	r[I0 - 1] = (uint8_t)(0x100 - s);
	m->rom_n = d + ID;
	if (m->caso == NV_SIM_ROM_MALA) {
		r[0] = 0;
		r[1] = 0;
	}
}

void nv_sim_prepara(nv_sim *m, int caso)
{
	memset(m, 0, sizeof *m);
	m->caso = caso;
	m->sombra = 0x00000001;
	switch (caso) {
	case NV_SIM_APAGADA: m->boot0 = 0xffffffff; break;
	case NV_SIM_GP107: m->boot0 = 0x137000a1; break;
	case NV_SIM_TU116: m->boot0 = 0x168000a1; break;
	case NV_SIM_AD106: m->boot0 = 0x196000a1; break;
	default: m->boot0 = 0x176000a1; break;
	}
	haz_rom(m);
}

uint32_t nv_sim_rd32(void *c, uint32_t off)
{
	nv_sim *m = c;
	uint64_t vram = m->caso == NV_SIM_AD106 ? 8192ull << 20 : 12288ull << 20;

	if (m->caso == NV_SIM_APAGADA)
		return 0xffffffff;
	if (off >= 0x300000 && off < 0x400000) {
		uint32_t a = off - 0x300000;
		m->lecturas_prom++;
		if (m->sombra & 1) {
			m->lecturas_prom_con_sombra++;
			return 0xbad0ac00 | (a & 0xff);
		}
		return (uint32_t)m->rom[a] | (uint32_t)m->rom[a + 1] << 8 | (uint32_t)m->rom[a + 2] << 16 | (uint32_t)m->rom[a + 3] << 24;
	}
	switch (off) {
	case 0x000000: return m->boot0;
	case 0x000004: return 0;
	case 0x000a00: return m->boot0 & 0x1ff00000;
	case 0x101000: return 0x00400000;
	case 0x1183a4: return (uint32_t)(vram >> 20);
	case 0x100ce0: return 0x6a;			/* (Turing) 6 GB */
	case 0x625f04: return (uint32_t)(((vram - 0x100000) >> 8) & 0xffffff00) | 0x9;
	case 0x1fa824: return m->caso == NV_SIM_GSP_EN_MARCHA ? 0x002ff800 : 0;
	case 0x1fa828: return m->caso == NV_SIM_GSP_EN_MARCHA ? 0x002ffe00 : 0;
	case 0x110108: case 0x840108: case 0x087108: return 0x20100;
	case 0x111388: return m->caso == NV_SIM_GSP_EN_MARCHA ? 0x80 : 0;
	case 0x111240: return 0;
	case 0x088050: return m->sombra;
	case 0x8241c0 + 8 * 4: return 0x1;		/* el fusible de FWSEC (ucode 9) */
	}
	return 0xbadf1100;				/* como un registro que no contesta */
}

void nv_sim_wr32(void *c, uint32_t off, uint32_t v)
{
	nv_sim *m = c;

	m->escrituras++;
	if (off == 0x088050) {
		m->sombra = v;
		return;
	}
	m->escrituras_malas++;
	m->ultima_mala = off;
}

/* ---- el firmware de mentira ---- */
static long gsp_elf(uint8_t **sal)
{
	static const char nombres[] = "\0.fwimage\0.fwversion\0.fwsignature_ga10x\0.shstrtab\0";
	const uint32_t img = 0x100, nimg = 0x4000, ver = img + nimg, firma = ver + 16, str = firma + 4096, sh = (str + sizeof nombres + 7) & ~7u;
	long n = sh + 5 * 64;
	uint8_t *d = calloc(1, (size_t)n), *s;
	uint32_t k;
	static const struct { uint32_t nom, off, tam; } secs[5] = {
		{ 0, 0, 0 }, { 1, 0x100, 0x4000 }, { 10, 0x4100, 11 }, { 21, 0x4110, 4096 }, { 40, 0, 0 }
	};

	if (!d)
		return -1;
	memcpy(d, "\177ELF\2\1\1", 7);
	p16(d + 16, 1);			/* ET_REL, como el de verdad */
	p16(d + 18, 243);		/* EM_RISCV */
	p32(d + 20, 1);
	p64(d + 0x28, sh);
	p16(d + 0x34, 64);
	p16(d + 0x3a, 64);
	p16(d + 0x3c, 5);
	p16(d + 0x3e, 4);
	for (k = 0; k < nimg; k++)
		d[img + k] = (uint8_t)(k * 13);
	memcpy(d + ver, "535.113.01", 11);
	for (k = 0; k < 4096; k++)
		d[firma + k] = (uint8_t)k;
	memcpy(d + str, nombres, sizeof nombres);
	for (k = 0; k < 5; k++) {
		s = d + sh + 64 * k;
		p32(s, secs[k].nom);
		p32(s + 4, k ? 1 : 0);
		p64(s + 0x18, k == 4 ? str : secs[k].off);
		p64(s + 0x20, k == 4 ? sizeof nombres : secs[k].tam);
	}
	*sal = d;
	return n;
}

static long booter(uint8_t **sal)
{
	const long n = 0x2000;
	uint8_t *d = calloc(1, n);

	if (!d)
		return -1;
	p32(d, 0x10de); p32(d + 4, 1); p32(d + 8, (uint32_t)n); p32(d + 12, 0x18); p32(d + 16, 0x400); p32(d + 20, 0x1c00);
	/* nvfw_hs_header_v2 en 0x18 */
	p32(d + 0x18, 0x100);	/* sig_prod_offset */
	p32(d + 0x1c, 0x200);	/* sig_prod_size: 2 de 256 */
	p32(d + 0x20, 0x300);	/* patch_loc -> */
	p32(d + 0x24, 0x304);	/* patch_sig -> */
	p32(d + 0x28, 0x308);	/* meta_data_offset */
	p32(d + 0x2c, 12);
	p32(d + 0x30, 0x314);	/* num_sig -> */
	p32(d + 0x34, 0x318);	/* header_offset: el de carga */
	p32(d + 0x38, 0x1c);
	p32(d + 0x300, 0x810); p32(d + 0x304, 0); p32(d + 0x308, 1); p32(d + 0x30c, 1); p32(d + 0x310, 3); p32(d + 0x314, 2);
	/* nvfw_hs_load_header_v2 en 0x318 */
	p32(d + 0x318, 0); p32(d + 0x31c, 0x100); p32(d + 0x320, 0x800); p32(d + 0x324, 0x400); p32(d + 0x328, 1);
	p32(d + 0x32c, 0x100); p32(d + 0x330, 0x700);
	*sal = d;
	return n;
}

static long cargador(uint8_t **sal)
{
	const long n = 0x1000;
	uint8_t *d = calloc(1, n);

	if (!d)
		return -1;
	p32(d, 0x10de); p32(d + 4, 1); p32(d + 8, (uint32_t)n); p32(d + 12, 0x18); p32(d + 16, 0x80); p32(d + 20, 0xf00);
	p32(d + 0x18, 5);		/* versión */
	p32(d + 0x18 + 32, 0);	p32(d + 0x18 + 36, 0x100);	/* manifiesto */
	p32(d + 0x18 + 40, 0x100); p32(d + 0x18 + 44, 0x200);	/* los datos del monitor */
	p32(d + 0x18 + 48, 0x300); p32(d + 0x18 + 52, 0x600);	/* su código */
	*sal = d;
	return n;
}

long nv_sim_fw(const char *nombre, uint8_t **d)
{
	if (!strcmp(nombre, "gsp-535.113.01.bin"))
		return gsp_elf(d);
	if (!strcmp(nombre, "booter_load-535.113.01.bin") || !strcmp(nombre, "booter_unload-535.113.01.bin"))
		return booter(d);
	if (!strcmp(nombre, "bootloader-535.113.01.bin"))
		return cargador(d);
	return -1;
}
