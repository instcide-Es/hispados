/* nv_vbios.c - Hispa-64, etapa 14 (sección 36): paso 3 de la sonda de la
 * NVIDIA: la VBIOS. Se lee de la PROM (la ventana de 1 MB en BAR0 +
 * 0x300000, con la «sombra» de la ROM quitada mientras se lee y puesta como
 * estaba después), se recorren sus imágenes (x86, EFI y la «D» de tipo 0xE0,
 * con lo de los falcon), el BIT (la versión, como la dice nvidia-smi) y la
 * tabla de los falcon (BIT 'p'), donde está FWSEC (la entrada 0x85): el
 * programa firmado de NVIDIA que prepara la WPR2 para el GSP (FWSEC-FRTS).
 * De FWSEC se mira todo lo que hará falta para correrlo (su descripción v2 o
 * v3, su interfaz DMEMMAPPER, la firma que valga con los fusibles de esta
 * tarjeta), sin correrlo.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * Sigue a nouveau (Linux 6.12: nvkm/subdev/bios/{shadow,shadowrom,image,
 * pcir,npde,bit,pmu,base}.c y nvkm/subdev/gsp/{fwsec,ga102}.c), escrito otra
 * vez; su licencia (MIT):
 *   Copyright 2012-2023 Red Hat Inc.
 *   Permission is hereby granted, free of charge, to any person obtaining a
 *   copy of this software and associated documentation files (the
 *   "Software"), to deal in the Software without restriction, including
 *   without limitation the rights to use, copy, modify, merge, publish,
 *   distribute, sublicense, and/or sell copies of the Software, and to
 *   permit persons to whom the Software is furnished to do so, subject to
 *   the following conditions: The above copyright notice and this
 *   permission notice shall be included in all copies or substantial
 *   portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT
 *   WARRANTY OF ANY KIND, EXPRESS OR IMPLIED. */
#include "nv.h"
#include <string.h>

/* ---- leer: las direcciones de más allá de la primera imagen caen en la «D» ---- */
static int dir(const nv_vbios *b, uint32_t *a, uint32_t tam)
{
	if (*a >= b->img0_tam && b->imgd_base)
		*a = *a - b->img0_tam + b->imgd_base;
	return (uint64_t)*a + tam <= b->usado;
}

uint8_t nv_rd08(const nv_vbios *b, uint32_t a)
{
	return dir(b, &a, 1) ? b->rom[a] : 0;
}

uint16_t nv_rd16(const nv_vbios *b, uint32_t a)
{
	return dir(b, &a, 2) ? (uint16_t)(b->rom[a] | b->rom[a + 1] << 8) : 0;
}

uint32_t nv_rd32(const nv_vbios *b, uint32_t a)
{
	return dir(b, &a, 4) ? (uint32_t)b->rom[a] | (uint32_t)b->rom[a + 1] << 8 | (uint32_t)b->rom[a + 2] << 16 | (uint32_t)b->rom[a + 3] << 24 : 0;
}

/* (sin la «D»: para recorrer las imágenes) */
static uint16_t c16(const nv_vbios *b, uint32_t a)
{
	return (uint64_t)a + 2 <= b->n ? (uint16_t)(b->rom[a] | b->rom[a + 1] << 8) : 0;
}

static uint8_t c08(const nv_vbios *b, uint32_t a)
{
	return a < b->n ? b->rom[a] : 0;
}

static uint32_t c32(const nv_vbios *b, uint32_t a)
{
	return (uint64_t)a + 4 <= b->n ? (uint32_t)c16(b, a) | (uint32_t)c16(b, a + 2) << 16 : 0;
}

/* ---- la PROM ---- */
static nv_hw *prom_hw;

/* lee de la PROM hasta «hasta» (alineado a 4; 1 MB como mucho) */
static void trae(nv_vbios *b, uint32_t hasta)
{
	uint32_t i;

	hasta = (hasta + 3) & ~3u;
	if (hasta > b->cabe)
		hasta = b->cabe;
	for (i = b->n; i < hasta; i += 4) {
		uint32_t v = prom_hw->rd32(prom_hw->c, 0x300000 + i);
		b->rom[i] = (uint8_t)v;
		b->rom[i + 1] = (uint8_t)(v >> 8);
		b->rom[i + 2] = (uint8_t)(v >> 16);
		b->rom[i + 3] = (uint8_t)(v >> 24);
	}
	if (hasta > b->n)
		b->n = hasta;
}

static int imagen(nv_vbios *b, uint32_t base, nv_imagen *im);

/* como nouveau (shadow_image con nvbios_prom): de imagen en imagen, solo lo
 * que ocupan (la cabecera de cada una, 4 KB; luego la imagen entera) */
int nv_vbios_lee(nv_hw *hw, nv_vbios *b, uint8_t *buf, uint32_t cabe)
{
	uint32_t base = 0;
	int k;

	memset(b, 0, sizeof *b);
	b->rom = buf;
	b->cabe = cabe < NV_PROM_MAX ? cabe : NV_PROM_MAX;
	prom_hw = hw;
	/* la sombra de la ROM, quitada (nvkm_pci_rom_shadow(pci, false): el
	 * registro 0x50 de la configuración PCI, que en la BAR0 se ve en 0x088050) */
	b->sombra_antes = hw->rd32(hw->c, 0x088050);
	hw->wr32(hw->c, 0x088050, b->sombra_antes & ~1u);
	for (k = 0; k < NV_MAX_IMAGENES; k++) {
		nv_imagen im;
		trae(b, base + 0x1000);
		if (!imagen(b, base, &im)) {
			if (k == 0)
				trae(b, 0x10000);	/* para ver qué hay */
			break;
		}
		trae(b, base + im.tam);
		if (im.ultima || base + im.tam >= b->cabe)
			break;
		base += im.tam;
	}
	/* como estaba */
	hw->wr32(hw->c, 0x088050, b->sombra_antes);
	b->sombra_despues = hw->rd32(hw->c, 0x088050);
	nv_log("PROM: %u KB leídos (BAR0 + 0x300000), la sombra de la ROM (0x088050) %08X, quitada mientras y otra vez %08X",
	       b->n >> 10, b->sombra_antes, b->sombra_despues);
	return 0;
}

/* ---- las imágenes (nvbios_imagen) ---- */
static int imagen(nv_vbios *b, uint32_t base, nv_imagen *im)
{
	uint16_t sig = c16(b, base), hdr;
	uint32_t p, q;

	if (sig != 0xaa55 && sig != 0xbb77 && sig != 0x4e56)
		return 0;
	p = c16(b, base + 0x18);
	if (!p)
		return 0;
	p += base;
	q = c32(b, p);
	if (q != 0x52494350 && q != 0x53494752 && q != 0x5344504e)	/* PCIR, RGIS, NPDS */
		return 0;
	hdr = c16(b, p + 0x0a);
	im->base = base;
	im->fab = c16(b, p + 4);
	im->apa = c16(b, p + 6);
	im->tam = (uint32_t)c16(b, p + 0x10) * 512;
	im->tipo = b->rom[p + 0x14];
	im->ultima = (b->rom[p + 0x15] & 0x80) != 0;
	if (im->tipo != 0x70) {
		/* NPDE, detrás del PCIR (alineado a 16): manda sobre el tamaño y «la última» */
		uint32_t e = (p + hdr + 0x0f) & ~0x0fu;
		if (c32(b, e) == 0x4544504e) {
			im->tam = (uint32_t)c16(b, e + 8) * 512;
			im->ultima = (b->rom[e + 0x0a] & 0x80) != 0;
		}
	} else
		im->ultima = 1;
	return im->tam != 0;
}

static const char *tipo_nombre(uint8_t t)
{
	switch (t) {
	case 0x00: return "x86 (la BIOS de siempre)";
	case 0x03: return "EFI (el GOP)";
	case 0x70: return "NBSI";
	case 0xe0: return "«D»: los falcon (FWSEC)";
	}
	return "otra";
}

static int bit_entrada(const nv_vbios *b, uint8_t id, uint8_t *ver, uint16_t *largo, uint16_t *off)
{
	uint32_t e;
	uint8_t n, tam;

	if (!b->bit)
		return -1;
	n = nv_rd08(b, b->bit + 10);
	tam = nv_rd08(b, b->bit + 9);
	e = b->bit + 12;
	while (n--) {
		if (nv_rd08(b, e) == id) {
			*ver = nv_rd08(b, e + 1);
			*largo = nv_rd16(b, e + 2);
			*off = nv_rd16(b, e + 4);
			return 0;
		}
		e += tam;
	}
	return -1;
}

static void mira_fwsec(nv_vbios *b);

int nv_vbios_analiza(nv_vbios *b, const uint8_t *rom, uint32_t n)
{
	uint32_t base = 0, i, fin = 0;
	uint8_t ver;
	uint16_t largo, off;
	int k;

	b->rom = (uint8_t *)rom;
	b->n = n;
	b->n_img = 0;
	b->img0_tam = b->imgd_base = 0;
	b->bit = 0;
	b->version[0] = 0;
	memset(&b->fwsec, 0, sizeof b->fwsec);
	b->fwsec.firma_idx = -1;
	for (k = 0; k < NV_MAX_IMAGENES; k++) {
		nv_imagen im;
		if (!imagen(b, base, &im))
			break;
		b->img[b->n_img++] = im;
		if (base + im.tam > fin)
			fin = base + im.tam;
		if (im.ultima)
			break;
		base += im.tam;
		if (base >= n)
			break;
	}
	if (!b->n_img) {
		nv_log("VBIOS: MAL: la primera imagen no tiene la firma (55 AA) o su PCIR: lo leído no es una VBIOS (los primeros octetos: %02X %02X %02X %02X)",
		       rom[0], rom[1], rom[2], rom[3]);
		b->usado = 0;
		return -1;
	}
	b->usado = fin <= n ? fin : n;
	b->img0_tam = b->img[0].tam;
	for (k = 1; k < b->n_img; k++)
		if (b->img[k].tipo == 0xe0) {
			b->imgd_base = b->img[k].base;
			break;
		}
	for (k = 0; k < b->n_img; k++)
		nv_log("VBIOS: imagen %d en %05X, %u KB, de tipo %02X: %s (%04X:%04X)%s", k, b->img[k].base, b->img[k].tam >> 10,
		       b->img[k].tipo, tipo_nombre(b->img[k].tipo), b->img[k].fab, b->img[k].apa, b->img[k].ultima ? ", la última" : "");
	/* la suma de la primera */
	{
		uint8_t s = 0;
		for (i = 0; i < b->img0_tam && i < n; i++)
			s += rom[i];
		b->suma_bien = s == 0;
	}
	nv_log("VBIOS: %u KB en %d imágenes; la suma de la primera, %s", b->usado >> 10, b->n_img, b->suma_bien ? "bien" : "MAL");
	/* el BIT */
	for (i = 0; i + 5 <= b->usado; i++)
		if (rom[i] == 0xff && rom[i + 1] == 0xb8 && rom[i + 2] == 'B' && rom[i + 3] == 'I' && rom[i + 4] == 'T') {
			b->bit = i;
			break;
		}
	if (!b->bit) {
		nv_log("VBIOS: MAL: sin el BIT (la tabla de NVIDIA con lo demás)");
		return -1;
	}
	if (!bit_entrada(b, 'i', &ver, &largo, &off) && largo >= 4) {
		{
			static const char h[] = "0123456789abcdef";
			uint8_t v[5] = { nv_rd08(b, off + 3), nv_rd08(b, off + 2), nv_rd08(b, off + 1), nv_rd08(b, off + 0), nv_rd08(b, off + 4) };
			char *p = b->version;
			for (k = 0; k < 5; k++) {
				*p++ = h[v[k] >> 4];
				*p++ = h[v[k] & 15];
				*p++ = k < 4 ? '.' : 0;
			}
		}
	}
	nv_log("VBIOS: el BIT en %05X; la versión %s", b->bit, b->version[0] ? b->version : "(sin la entrada 'i')");
	/* la tabla de los falcon (BIT 'p', versión 2) */
	if (bit_entrada(b, 'p', &ver, &largo, &off) || ver != 2 || largo < 4) {
		nv_log("VBIOS: sin la tabla de los falcon (BIT 'p' v2): sin FWSEC");
		return 0;
	}
	b->pmu_tabla = nv_rd32(b, off);
	if (!b->pmu_tabla) {
		nv_log("VBIOS: el BIT 'p' no apunta a ninguna tabla: sin FWSEC");
		return 0;
	}
	{
		uint8_t th = nv_rd08(b, b->pmu_tabla + 1), tl = nv_rd08(b, b->pmu_tabla + 2), tn = nv_rd08(b, b->pmu_tabla + 3);
		char tipos[160];
		int l = 0;
		b->pmu_n = tn;
		tipos[0] = 0;
		for (k = 0; k < tn; k++) {
			uint32_t e = b->pmu_tabla + th + (uint32_t)k * tl;
			uint8_t t = nv_rd08(b, e);
			if (l < (int)sizeof tipos - 4) {
				static const char h[] = "0123456789ABCDEF";
				if (l)
					tipos[l++] = ' ';
				tipos[l++] = h[t >> 4];
				tipos[l++] = h[t & 15];
				tipos[l] = 0;
			}
			if (t == 0x85 && !b->fwsec.hay) {
				b->fwsec.hay = 1;
				b->fwsec.desc = nv_rd32(b, e + 2);
			}
		}
		nv_log("VBIOS: la tabla de los falcon en %05X: %d entradas (de los tipos %s)", b->pmu_tabla, tn, tipos);
	}
	if (!b->fwsec.hay) {
		nv_log("VBIOS: MAL: no hay FWSEC (la entrada 0x85) en la tabla de los falcon");
		return 0;
	}
	mira_fwsec(b);
	return 0;
}

/* ---- FWSEC (nvkm_gsp_fwsec, sin correrlo) ---- */
static void mira_fwsec(nv_vbios *b)
{
	nv_fwsec *f = &b->fwsec;
	uint32_t d = f->desc, img, dmem, ap, a;
	uint8_t av, ah, al, ac;
	int k;

	/* como nvbios_pointer: la dirección, una vez con la «D»; lo demás, seguido */
	if (!dir(b, &d, 0x2c)) {
		nv_log("FWSEC: MAL: la descripción (%05X) cae fuera de lo leído", f->desc);
		return;
	}
	f->hdr = c32(b, d);
	if (!(f->hdr & 1)) {
		nv_log("FWSEC: MAL: la descripción en %05X no está marcada como válida (%08X)", d, f->hdr);
		return;
	}
	f->tam_desc = f->hdr >> 16;
	f->version = (f->hdr >> 8) & 0xff;
	if (f->version == 3) {
		f->pkc = c32(b, d + 8);
		f->interfaz = c32(b, d + 12);
		f->imem_fis = c32(b, d + 16);
		f->imem_tam = c32(b, d + 20);
		f->imem_virt = c32(b, d + 24);
		f->dmem_fis = c32(b, d + 28);
		f->dmem_tam = c32(b, d + 32);
		f->motores = c16(b, d + 36);
		f->ucode_id = c08(b, d + 38);
		f->n_firmas = c08(b, d + 39);
		f->versiones_firma = c16(b, d + 40);
		img = d + f->tam_desc;
		dmem = img + f->imem_tam;
		nv_log("FWSEC: la descripción v3 en %05X (%u octetos, con %u firmas de 384): IMEM %u octetos, DMEM %u, la firma (PKC) en DMEM+%X; motores %04X, ucode %u, versiones de la firma %04X",
		       d, f->tam_desc, f->n_firmas, f->imem_tam, f->dmem_tam, f->pkc, f->motores, f->ucode_id, f->versiones_firma);
		if (f->tam_desc != 0x2c + (uint32_t)f->n_firmas * 384)
			nv_log("FWSEC: (aviso) la descripción mide %u y no 44 + %u x 384", f->tam_desc, f->n_firmas);
	} else if (f->version == 2) {
		f->imem_fis = c32(b, d + 20);
		f->imem_tam = c32(b, d + 24);
		f->imem_virt = c32(b, d + 28);
		f->imem_sec_base = c32(b, d + 32);
		f->imem_sec_tam = c32(b, d + 36);
		f->dmem_off = c32(b, d + 40);
		f->dmem_fis = c32(b, d + 44);
		f->dmem_tam = c32(b, d + 48);
		f->interfaz = c32(b, d + 16);
		img = d + f->tam_desc;
		dmem = img + f->dmem_off;
		nv_log("FWSEC: la descripción v2 en %05X: IMEM %u octetos (%u seguros), DMEM %u en +%X (Turing: con el cargador acr/bl)",
		       d, f->imem_tam, f->imem_sec_tam, f->dmem_tam, f->dmem_off);
	} else {
		nv_log("FWSEC: MAL: descripción de la versión %d (se conocen la 2 y la 3)", f->version);
		return;
	}
	/* la interfaz con el controlador: la cabecera «appif» y su DMEMMAPPER */
	ap = dmem + f->interfaz;
	av = c08(b, ap);
	ah = c08(b, ap + 1);
	al = c08(b, ap + 2);
	ac = c08(b, ap + 3);
	if (av != 1) {
		nv_log("FWSEC: MAL: la interfaz (appif) es de la versión %u (se conoce la 1)", av);
		return;
	}
	for (k = 0; k < ac; k++) {
		a = ap + ah + (uint32_t)k * al;
		if (c32(b, a) == 4) {	/* NVFW_FALCON_APPIF_ID_DMEMMAPPER */
			f->dmap_off = c32(b, a + 4);
			break;
		}
	}
	if (k == ac) {
		nv_log("FWSEC: MAL: la interfaz no tiene el DMEMMAPPER (%u aplicaciones)", ac);
		return;
	}
	a = dmem + f->dmap_off;
	f->dmap_firma = c32(b, a);
	f->dmap_version = c16(b, a + 4);
	f->dmap_cmd_in = c32(b, a + 8);
	f->dmap_cmd_in_tam = c32(b, a + 12);
	f->dmap_mask0 = c32(b, a + 52);
	f->dmap_mask1 = c32(b, a + 56);
	f->appif_bien = f->dmap_firma == 0x50414d44 && f->dmap_cmd_in_tam >= 44;	/* «DMAP»; la orden de FRTS: 44 octetos */
	nv_log("FWSEC: el DMEMMAPPER en DMEM+%X: «%c%c%c%c» v%u, la orden de entrada en DMEM+%X (%u octetos), las órdenes %08X %08X: %s",
	       f->dmap_off, f->dmap_firma & 0xff, (f->dmap_firma >> 8) & 0xff, (f->dmap_firma >> 16) & 0xff, f->dmap_firma >> 24,
	       f->dmap_version, f->dmap_cmd_in, f->dmap_cmd_in_tam, f->dmap_mask0, f->dmap_mask1,
	       f->appif_bien ? "se le puede pedir FRTS (0x15)" : "MAL");
}

/* ---- la firma de FWSEC que vale con los fusibles de esta tarjeta
 * (ga102_gsp_fwsec_signature); solo Ampere y Ada (v3) ---- */
static int fls32(uint32_t x)
{
	int r = 0;
	while (x) {
		r++;
		x >>= 1;
	}
	return r;
}

void nv_vbios_fusibles(nv_hw *hw, nv_sonda *s)
{
	nv_fwsec *f = &s->bios.fwsec;
	uint32_t reg, sig, r;
	int idx = 0;

	if (!f->hay || f->version != 3)
		return;
	if (!(f->motores & 0x400) || f->ucode_id == 0) {
		nv_log("FWSEC: motores %04X, ucode %u: no se sabe qué fusible mirar", f->motores, f->ucode_id);
		return;
	}
	reg = hw->rd32(hw->c, 0x8241c0 + (uint32_t)(f->ucode_id - 1) * 4);
	f->fusible_leido = 1;
	f->fusible = reg;
	r = 1u << fls32(reg);
	sig = f->versiones_firma;
	if (!(r & sig)) {
		f->firma_idx = -1;
		nv_log("FWSEC: el fusible (%06X) = %08X: la versión %08X, y FWSEC trae las %04X: NINGUNA FIRMA VALE",
		       0x8241c0 + (f->ucode_id - 1) * 4, reg, r, f->versiones_firma);
		return;
	}
	while (!(r & sig & 1)) {
		idx += sig & 1;
		r >>= 1;
		sig >>= 1;
	}
	f->firma_idx = idx;
	nv_log("FWSEC: el fusible (%06X) = %08X: vale la firma %d de las %u", 0x8241c0 + (f->ucode_id - 1) * 4, reg, idx + 1, f->n_firmas);
}
