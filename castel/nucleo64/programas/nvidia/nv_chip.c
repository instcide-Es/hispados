/* nv_chip.c - Hispa-64, etapa 14 (sección 36): pasos 1, 2 y 4 de la sonda
 * de la NVIDIA: quién es (PMC_BOOT_0, PMC_BOOT_42, la correa del cristal),
 * su memoria (la VRAM, la WPR2) y sus falcon (el GSP y el SEC2). Solo leer.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * Los registros y la tabla de los chips, como nouveau (nvkm/engine/device/
 * base.c, nvkm/subdev/fb/ga102.c y gp102.c, nvkm/falcon/ga102.c y
 * nvkm/subdev/gsp/: MIT, Copyright 2012-2023 Red Hat Inc.). */
#include "nv.h"
#include <stdarg.h>
#include <stdio.h>

void (*nv_dice)(const char *linea);

void nv_log(const char *fmt, ...)
{
	char b[512];
	va_list a;

	va_start(a, fmt);
	vsnprintf(b, sizeof b, fmt, a);
	va_end(a);
	if (nv_dice)
		nv_dice(b);
}

static const struct {
	uint16_t chip;
	const char *nombre, *dir_chip, *dir_fw, *firma;
	int familia;
} chips[] = {
	/* Turing */
	{ 0x162, "TU102", "tu102", "tu102", ".fwsignature_tu10x", NV_FAM_TURING },
	{ 0x164, "TU104", "tu104", "tu102", ".fwsignature_tu10x", NV_FAM_TURING },
	{ 0x166, "TU106", "tu106", "tu102", ".fwsignature_tu10x", NV_FAM_TURING },
	{ 0x167, "TU117", "tu117", "tu116", ".fwsignature_tu11x", NV_FAM_TURING },
	{ 0x168, "TU116", "tu116", "tu116", ".fwsignature_tu11x", NV_FAM_TURING },
	/* Ampere (el GA100, de cálculo, sin pantalla: aparte) */
	{ 0x172, "GA102", "ga102", "ga102", ".fwsignature_ga10x", NV_FAM_AMPERE },
	{ 0x173, "GA103", "ga103", "ga102", ".fwsignature_ga10x", NV_FAM_AMPERE },
	{ 0x174, "GA104", "ga104", "ga102", ".fwsignature_ga10x", NV_FAM_AMPERE },
	{ 0x176, "GA106", "ga106", "ga102", ".fwsignature_ga10x", NV_FAM_AMPERE },
	{ 0x177, "GA107", "ga107", "ga102", ".fwsignature_ga10x", NV_FAM_AMPERE },
	/* Ada */
	{ 0x192, "AD102", "ad102", "ad102", ".fwsignature_ad10x", NV_FAM_ADA },
	{ 0x193, "AD103", "ad103", "ad102", ".fwsignature_ad10x", NV_FAM_ADA },
	{ 0x194, "AD104", "ad104", "ad102", ".fwsignature_ad10x", NV_FAM_ADA },
	{ 0x196, "AD106", "ad106", "ad102", ".fwsignature_ad10x", NV_FAM_ADA },
	{ 0x197, "AD107", "ad107", "ad102", ".fwsignature_ad10x", NV_FAM_ADA },
	/* los de antes, que hay en el taller (para decirlo bien) */
	{ 0x124, "GM204", "gm204", NULL, NULL, NV_FAM_ANTIGUA },	/* GTX 970M (el GT80) */
	{ 0x137, "GP107", "gp107", NULL, NULL, NV_FAM_ANTIGUA },	/* GTX 1050 (el ASUS) */
};

const char *nv_familia_nombre(int f)
{
	switch (f) {
	case NV_FAM_ANTIGUA: return "anterior a Turing";
	case NV_FAM_TURING: return "Turing";
	case NV_FAM_AMPERE: return "Ampere";
	case NV_FAM_ADA: return "Ada Lovelace";
	case NV_FAM_NUEVA: return "posterior a Ada";
	}
	return "desconocida";
}

/* paso 1 */
int nv_identifica(nv_hw *hw, nv_sonda *s)
{
	uint32_t b0 = hw->rd32(hw->c, 0x000000);
	unsigned i;

	s->boot0 = b0;
	s->familia = NV_FAM_NADA;
	s->nombre = "?";
	if (b0 == 0xffffffff || b0 == 0) {
		nv_log("PMC_BOOT_0 = %08X: la tarjeta no contesta (apagada, dormida en D3, o sin la memoria de la BAR0 decodificada)", b0);
		return -1;
	}
	if ((b0 & 0x1f000000) == 0) {
		nv_log("PMC_BOOT_0 = %08X: de antes de la NV10 (no es de esta etapa)", b0);
		s->familia = NV_FAM_ANTIGUA;
		return -1;
	}
	s->chipset = (b0 & 0x1ff00000) >> 20;
	s->chiprev = b0 & 0xff;
	s->boot1 = hw->rd32(hw->c, 0x000004);
	s->correa = hw->rd32(hw->c, 0x101000);
	switch (s->correa & 0x00400040) {
	case 0x00000000: s->cristal_khz = 13500; break;
	case 0x00000040: s->cristal_khz = 14318; break;
	case 0x00400000: s->cristal_khz = 27000; break;
	case 0x00400040: s->cristal_khz = 25000; break;
	}
	for (i = 0; i < sizeof chips / sizeof chips[0]; i++)
		if (chips[i].chip == s->chipset) {
			s->nombre = chips[i].nombre;
			s->dir_chip = chips[i].dir_chip;
			s->dir_fw = chips[i].dir_fw;
			s->firma_gsp = chips[i].firma;
			s->familia = chips[i].familia;
		}
	if (s->familia == NV_FAM_NADA) {
		switch (s->chipset & 0x1f0) {
		case 0x160: s->familia = NV_FAM_TURING; break;
		case 0x170: s->familia = s->chipset == 0x170 ? NV_FAM_ANTIGUA : NV_FAM_AMPERE; break;	/* GA100: de cálculo */
		case 0x190: s->familia = NV_FAM_ADA; break;
		default: s->familia = s->chipset > 0x197 ? NV_FAM_NUEVA : NV_FAM_ANTIGUA; break;
		}
	}
	/* PMC_BOOT_42 (0x000A00): desde Turing, el mismo chip en 28:20 (lo que mira open-gpu-kernel-modules) */
	if (s->familia >= NV_FAM_TURING)
		s->boot42 = hw->rd32(hw->c, 0x000a00);
	nv_log("PMC_BOOT_0 = %08X: chip %03X (%s), revisión %02X; familia %s", b0, s->chipset, s->nombre, s->chiprev, nv_familia_nombre(s->familia));
	if (s->familia >= NV_FAM_TURING) {
		uint32_t c42 = (s->boot42 >> 20) & 0x1ff;
		nv_log("PMC_BOOT_42 = %08X: chip %03X (%s); PMC_BOOT_1 = %08X", s->boot42, c42,
		       c42 == s->chipset ? "el mismo" : "¡OTRO!", s->boot1);
	}
	if (s->familia >= NV_FAM_TURING && (s->boot1 & 0x00030000)) {
		s->vgpu = 1;
		nv_log("Es una GPU virtual (vGPU, PMC_BOOT_1 %08X): no se maneja", s->boot1);
		return -1;
	}
	nv_log("Cristal: %u kHz (correa %08X)", s->cristal_khz, s->correa);
	if (s->familia == NV_FAM_ANTIGUA) {
		nv_log("Es de antes de Turing: no es de esta etapa (la 14 es de Turing en adelante, con el GSP). No se sigue.");
		return 1;
	}
	if (s->familia == NV_FAM_NUEVA || !s->dir_fw) {
		nv_log("Chip %03X sin firmware GSP conocido (535.113.01): se sigue sin el paso del firmware.", s->chipset);
	}
	return 0;
}

/* paso 2: la memoria de la tarjeta, la «VGA workspace» y la WPR2; solo leer */
void nv_estado(nv_hw *hw, nv_sonda *s)
{
	uint32_t d;

	if (s->familia == NV_FAM_TURING) {
		d = hw->rd32(hw->c, 0x100ce0);	/* gp102_fb_vidmem_size */
		s->vram = (uint64_t)((d & 0x3f0) >> 4) << ((d & 0xf) + 20);
		if (d & 0x40000000)
			s->vram = s->vram / 16 * 15;
	} else
		s->vram = (uint64_t)hw->rd32(hw->c, 0x1183a4) << 20;	/* ga102_fb_vidmem_size (también Ada) */
	nv_log("Memoria de la tarjeta (VRAM): %llu MB", (unsigned long long)(s->vram >> 20));
	/* la «VGA workspace»: lo de la pantalla del firmware (la del GOP), al final de la VRAM */
	s->vga_ws = hw->rd32(hw->c, 0x625f04);
	if (s->vram >= 0x200000) {
		uint64_t base = s->vram - 0x100000, a;
		if (!(s->vga_ws & 8))
			a = base;
		else {
			a = (uint64_t)(s->vga_ws & 0xffffff00) << 8;
			if (a < base)
				a = s->vram - 0x20000;
		}
		s->vga_ws_dir = a;
		s->frts_dir = (a & ~(uint64_t)0x1ffff) - 0x100000;
		nv_log("La «VGA workspace» (lo del firmware, 0x625F04 = %08X) en %llX; FRTS iría en %llX (1 MB)",
		       s->vga_ws, (unsigned long long)s->vga_ws_dir, (unsigned long long)s->frts_dir);
	}
	/* la WPR2: la memoria protegida que prepara FWSEC-FRTS para el GSP */
	s->wpr2_lo = hw->rd32(hw->c, 0x1fa824);
	s->wpr2_hi = hw->rd32(hw->c, 0x1fa828);
	if (s->wpr2_hi == 0)
		nv_log("WPR2: sin poner (%08X %08X), como debe estar antes de arrancar el GSP", s->wpr2_lo, s->wpr2_hi);
	else
		nv_log("WPR2: YA PUESTA (%08X %08X): otro sistema ha arrancado el GSP y no lo ha parado; hará falta reiniciar la tarjeta", s->wpr2_lo, s->wpr2_hi);
}

/* paso 4: los falcon (el GSP en 0x110000, el SEC2 en 0x840000); después de
 * la VBIOS: si alguno no contestara bien (apagado o en reset: la PRI da un
 * 0xBADF....), lo más importante ya está guardado */
void nv_falcons(nv_hw *hw, nv_sonda *s)
{
	/* el GSP (un falcon con RISC-V) */
	s->gsp_hwcfg = hw->rd32(hw->c, 0x110000 + 0x108);
	s->gsp_cpuctl = hw->rd32(hw->c, 0x110000 + 0x100);
	s->gsp_mbox0 = hw->rd32(hw->c, 0x110000 + 0x040);
	s->gsp_mbox1 = hw->rd32(hw->c, 0x110000 + 0x044);
	/* ¿corre ya el RISC-V? (tu102_flcn_riscv_active y ga102_flcn_riscv_active) */
	if (s->familia == NV_FAM_TURING) {
		s->gsp_riscv = hw->rd32(hw->c, 0x110000 + 0x1000 + 0x240);
		s->gsp_en_marcha = (s->gsp_riscv & 1) != 0;
	} else {
		s->gsp_riscv = hw->rd32(hw->c, 0x110000 + 0x1000 + 0x388);
		s->gsp_en_marcha = (s->gsp_riscv & 0x80) != 0;
	}
	nv_log("GSP (0x110000): HWCFG %08X (IMEM %u KB, DMEM %u KB), CPUCTL %08X, buzones %08X %08X; RISC-V %s",
	       s->gsp_hwcfg, ((s->gsp_hwcfg & 0x1ff) << 8) >> 10, ((s->gsp_hwcfg & 0x3fe00) >> 1) >> 10,
	       s->gsp_cpuctl, s->gsp_mbox0, s->gsp_mbox1, s->gsp_en_marcha ? "EN MARCHA" : "parado");
	{
		/* el SEC2: en 0x840000 desde Ampere (nouveau, sec2/ga102.c); en Turing, en 0x087000 */
		uint32_t b = s->familia == NV_FAM_TURING ? 0x087000 : 0x840000;
		s->sec2_hwcfg = hw->rd32(hw->c, b + 0x108);
		s->sec2_mbox0 = hw->rd32(hw->c, b + 0x040);
		s->sec2_mbox1 = hw->rd32(hw->c, b + 0x044);
		nv_log("SEC2 (%06X): HWCFG %08X (IMEM %u KB, DMEM %u KB), buzones %08X %08X", b,
		       s->sec2_hwcfg, ((s->sec2_hwcfg & 0x1ff) << 8) >> 10, ((s->sec2_hwcfg & 0x3fe00) >> 1) >> 10, s->sec2_mbox0, s->sec2_mbox1);
	}
}
