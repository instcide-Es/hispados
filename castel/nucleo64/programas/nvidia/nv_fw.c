/* nv_fw.c - Hispa-64, etapa 14 (sección 48): paso 4 de la sonda de la
 * NVIDIA: el firmware GSP, el de linux-firmware (nvidia/<chip>/gsp/,
 * 535.113.01: el de nouveau). No es libre (redistribuible, LICENCE.nvidia):
 * NUNCA va en el repositorio ni en las imágenes publicadas; lo pone el
 * usuario en la carpeta «firmware» de la memoria USB (o en /casa/firmware).
 * Se busca, se lee entero, se le saca el SHA-256 (y se compara con el de
 * linux-firmware) y se mira su forma, como lo hará el paso del GSP:
 *   gsp-535.113.01.bin           un ELF de RISC-V: .fwimage (lo que corre el
 *                                GSP), .fwversion y la firma de la familia
 *                                (.fwsignature_ga10x en Ampere)
 *   booter_load-535.113.01.bin   el «booter» (corre en el SEC2: carga el GSP
 *   booter_unload-535.113.01.bin   en la WPR2 y lo arranca; y lo para)
 *   bootloader-535.113.01.bin    el cargador de RISC-V (el «monitor»)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * Las cabeceras, como nouveau (include/nvfw/fw.h y hs.h; nvkm/subdev/gsp/
 * r535.c, ga102.c y tu102.c: MIT, Copyright 2019-2023 Red Hat Inc.) y
 * open-gpu-kernel-modules 535.113.01 (rmRiscvUcode.h: MIT, NVIDIA). */
#include "nv.h"
#include <string.h>
#include <stdio.h>

static uint32_t l32(const uint8_t *d)
{
	return (uint32_t)d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16 | (uint32_t)d[3] << 24;
}

static uint16_t l16(const uint8_t *d)
{
	return (uint16_t)(d[0] | d[1] << 8);
}

static uint64_t l64(const uint8_t *d)
{
	return (uint64_t)l32(d) | (uint64_t)l32(d + 4) << 32;
}

/* ---- SHA-256 (FIPS 180-4) ---- */
static const uint32_t K[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void bloque(uint32_t h[8], const uint8_t *p)
{
	uint32_t w[64], a, b, c, d, e, f, g, k, t1, t2;
	int i;

	for (i = 0; i < 16; i++)
		w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
	for (; i < 64; i++)
		w[i] = (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10)) + w[i - 7] +
		       (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 16];
	a = h[0]; b = h[1]; c = h[2]; d = h[3]; e = h[4]; f = h[5]; g = h[6]; k = h[7];
	for (i = 0; i < 64; i++) {
		t1 = k + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
		t2 = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
		k = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
	}
	h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += k;
}

void nv_sha256(const uint8_t *d, size_t n, char hex[65])
{
	uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	uint8_t u[128];
	size_t i, r = n % 64, q;
	uint64_t bits = (uint64_t)n * 8;
	static const char x[] = "0123456789abcdef";

	for (i = 0; i + 64 <= n; i += 64)
		bloque(h, d + i);
	memset(u, 0, sizeof u);
	memcpy(u, d + i, r);
	u[r] = 0x80;
	q = r < 56 ? 64 : 128;
	for (i = 0; i < 8; i++)
		u[q - 1 - i] = (uint8_t)(bits >> (8 * i));
	bloque(h, u);
	if (q == 128)
		bloque(h, u + 64);
	for (i = 0; i < 32; i++) {
		uint8_t v = (uint8_t)(h[i / 4] >> (24 - 8 * (i % 4)));
		hex[2 * i] = x[v >> 4];
		hex[2 * i + 1] = x[v & 15];
	}
	hex[64] = 0;
}

/* los de linux-firmware, nvidia/ga102/gsp/ (535.113.01): los de Ampere */
static const struct { const char *nombre, *sha; } conocidos[] = {
	{ "gsp-535.113.01.bin", "e30231ec0d317021770e16c81ae2c0553f728d0344248827582f78132c9447d4" },
	{ "booter_load-535.113.01.bin", "3ab46bf4c70d72e8fc89d98e6bdc9b83a61954a586629d26b8b5653a620237e0" },
	{ "booter_unload-535.113.01.bin", "09240c83595856a0fe70d2ab3ec7325455cd8adfc48ec7b47f6fced1e5431beb" },
	{ "bootloader-535.113.01.bin", "076d2a0675131ad8a8de215c611ce4271289adcc03e2cf39995f9b29079e2136" },
};

/* ---- gsp-535.113.01.bin: el ELF ---- */
int nv_fw_gsp_elf(nv_firmware *f, const uint8_t *d, long n, const char *seccion_firma)
{
	uint64_t shoff;
	uint16_t shentsize, shnum, shstrndx, i;
	const uint8_t *strt;
	uint64_t stro, strn;
	int hay_img = 0, hay_ver = 0, hay_firma = 0;

	if (n < 64 || memcmp(d, "\177ELF", 4) || d[4] != 2 || d[5] != 1)
		return -1;
	if (l16(d + 18) != 243)		/* EM_RISCV */
		return -2;
	shoff = l64(d + 0x28);
	shentsize = l16(d + 0x3a);
	shnum = l16(d + 0x3c);
	shstrndx = l16(d + 0x3e);
	if (shentsize < 64 || shstrndx >= shnum || shoff + (uint64_t)shnum * shentsize > (uint64_t)n)
		return -3;
	strt = d + shoff + (uint64_t)shstrndx * shentsize;
	stro = l64(strt + 0x18);
	strn = l64(strt + 0x20);
	if (stro + strn > (uint64_t)n)
		return -3;
	for (i = 0; i < shnum; i++) {
		const uint8_t *s = d + shoff + (uint64_t)i * shentsize;
		uint32_t nom = l32(s);
		uint64_t o = l64(s + 0x18), t = l64(s + 0x20);
		const char *nm;
		if (nom >= strn || o + t > (uint64_t)n)
			continue;
		nm = (const char *)d + stro + nom;
		if (!strcmp(nm, ".fwimage")) {
			f->fwimage_tam = t;
			hay_img = 1;
		} else if (!strcmp(nm, ".fwversion")) {
			size_t k = t < sizeof f->version - 1 ? (size_t)t : sizeof f->version - 1;
			memcpy(f->version, d + o, k);
			f->version[k] = 0;
			hay_ver = 1;
		} else if (seccion_firma && !strcmp(nm, seccion_firma)) {
			f->firma_tam = (uint32_t)t;
			hay_firma = 1;
		}
	}
	if (seccion_firma)
		snprintf(f->seccion_firma, sizeof f->seccion_firma, "%s", seccion_firma);
	if (!hay_img || !hay_ver)
		return -4;
	if (seccion_firma && !hay_firma)
		return -5;
	return 0;
}

/* ---- booter_load / booter_unload: nvfw_bin_hdr + nvfw_hs_header_v2 + nvfw_hs_load_header_v2 ---- */
int nv_fw_booter(nv_firmware *f, const uint8_t *d, long n, int carga)
{
	uint32_t ho, dof, dtam, sig_off, sig_tam, ploc, psig, meta, nsig, lh, napps;

	if (n < 24 || l32(d) != 0x10de)
		return -1;
	ho = l32(d + 12);
	dof = l32(d + 16);
	dtam = l32(d + 20);
	if ((uint64_t)ho + 36 > (uint64_t)n || (uint64_t)dof + dtam > (uint64_t)n)
		return -2;
	sig_off = l32(d + ho);
	sig_tam = l32(d + ho + 4);
	ploc = l32(d + ho + 8);
	psig = l32(d + ho + 12);
	meta = l32(d + ho + 16);
	nsig = l32(d + ho + 24);
	lh = l32(d + ho + 28);
	if ((uint64_t)ploc + 4 > (uint64_t)n || (uint64_t)psig + 4 > (uint64_t)n || (uint64_t)nsig + 4 > (uint64_t)n ||
	    (uint64_t)meta + 12 > (uint64_t)n || (uint64_t)lh + 20 > (uint64_t)n || (uint64_t)sig_off + sig_tam > (uint64_t)n)
		return -3;
	napps = l32(d + lh + 16);
	if (napps < 1 || (uint64_t)lh + 20 + 8ull * napps > (uint64_t)n)
		return -4;
	if (l32(d + nsig) == 0 || sig_tam % l32(d + nsig))
		return -5;
	if (carga) {
		f->bl_os_code = l32(d + lh);
		f->bl_os_data = l32(d + lh + 8);
		f->bl_os_data_tam = l32(d + lh + 12);
		f->bl_apps = napps;
		f->bl_app0 = l32(d + lh + 20);
		f->bl_app0_tam = l32(d + lh + 24);
		f->bl_n_firmas = l32(d + nsig);
		f->bl_fuse_ver = l32(d + meta);
		f->bl_engine = l32(d + meta + 4);
		f->bl_ucode = l32(d + meta + 8);
	}
	(void)psig;
	return 0;
}

/* ---- bootloader: nvfw_bin_hdr + RM_RISCV_UCODE_DESC ---- */
int nv_fw_bootloader(nv_firmware *f, const uint8_t *d, long n)
{
	uint32_t ho, dof, dtam;

	if (n < 24 || l32(d) != 0x10de)
		return -1;
	ho = l32(d + 12);
	dof = l32(d + 16);
	dtam = l32(d + 20);
	if ((uint64_t)ho + 84 > (uint64_t)n || (uint64_t)dof + dtam > (uint64_t)n)
		return -2;
	f->rv_version = l32(d + ho);
	f->rv_manifest = l32(d + ho + 32);
	f->rv_manifest_tam = l32(d + ho + 36);
	f->rv_mon_data = l32(d + ho + 40);
	f->rv_mon_data_tam = l32(d + ho + 44);
	f->rv_mon_code = l32(d + ho + 48);
	f->rv_mon_code_tam = l32(d + ho + 52);
	f->rv_datos_tam = dtam;
	if ((uint64_t)f->rv_mon_code + f->rv_mon_code_tam > dtam || (uint64_t)f->rv_mon_data + f->rv_mon_data_tam > dtam ||
	    (uint64_t)f->rv_manifest + f->rv_manifest_tam > dtam)
		return -3;
	return 0;
}

/* ---- buscarlos ---- */
static long busca_y_lee(nv_sonda *s, nv_archivo_fw *a, const char *const *carp, int nc, nv_lee_archivo lee, uint8_t **d)
{
	int i, k;
	long n;
	char r[160];

	for (i = 0; i < nc; i++)
		for (k = 0; k < 3; k++) {
			const char *c = carp[i];	/* ("": la raíz, donde está la unidad) */
			if (k == 0)
				snprintf(r, sizeof r, "%s/nvidia/%s/gsp/%s", c, s->dir_chip, a->nombre);
			else if (k == 1)
				snprintf(r, sizeof r, "%s/nvidia/%s/gsp/%s", c, s->dir_fw, a->nombre);
			else
				snprintf(r, sizeof r, "%s/%s", c, a->nombre);
			n = lee(r, d);
			if (n >= 0) {
				snprintf(a->ruta, sizeof a->ruta, "%s", r);
				return n;
			}
		}
	return -1;
}

int nv_firmware_mira(nv_sonda *s, const char *const *carpetas, int nc, nv_lee_archivo lee, void (*suelta)(uint8_t *))
{
	nv_firmware *f = &s->fw;
	static const char *const nombres[4] = { "gsp-535.113.01.bin", "booter_load-535.113.01.bin", "booter_unload-535.113.01.bin", "bootloader-535.113.01.bin" };
	int i, k, bien = 0, faltan = 0;

	memset(f, 0, sizeof *f);
	if (!s->dir_fw) {
		nv_log("Firmware: no se conoce el firmware GSP de este chip");
		return -1;
	}
	for (i = 0; i < 4; i++) {
		nv_archivo_fw *a = &f->arch[i];
		uint8_t *d = NULL;
		long n;
		int r;

		a->nombre = nombres[i];
		n = busca_y_lee(s, a, carpetas, nc, lee, &d);
		if (n < 0) {
			a->esta = 0;
			faltan++;
			nv_log("Firmware: NO ESTÁ %s", a->nombre);
			continue;
		}
		a->tam = n;
		nv_sha256(d, (size_t)n, a->sha);
		for (k = 0; k < 4; k++)
			if (!strcmp(conocidos[k].nombre, a->nombre) && !strcmp(conocidos[k].sha, a->sha) && !strcmp(s->dir_fw, "ga102"))
				a->sha_conocido = 1;
		if (i == 0)
			r = nv_fw_gsp_elf(f, d, n, s->firma_gsp);
		else if (i == 3)
			r = nv_fw_bootloader(f, d, n);
		else
			r = nv_fw_booter(f, d, n, i == 1);
		if (suelta)
			suelta(d);
		if (r) {
			a->esta = -1;
			snprintf(a->motivo, sizeof a->motivo, "no tiene la forma que debe (%d)", r);
			nv_log("Firmware: MAL %s (%s, %ld octetos): %s", a->nombre, a->ruta, n, a->motivo);
			continue;
		}
		a->esta = 1;
		bien++;
		nv_log("Firmware: %s (%s), %ld octetos, SHA-256 %.16s...: %s", a->nombre, a->ruta, n, a->sha,
		       a->sha_conocido ? "el de linux-firmware" : "no es el conocido de linux-firmware (535.113.01 de ga102)");
		if (i == 0)
			nv_log("Firmware: el GSP-RM %s: .fwimage de %llu KB (a la memoria del sistema, con su tabla radix3), %s de %u octetos",
			       f->version, (unsigned long long)(f->fwimage_tam >> 10), f->seccion_firma, f->firma_tam);
		else if (i == 1)
			nv_log("Firmware: booter_load (para el SEC2): el código del sistema en %X, los datos en %X (%u octetos), %u aplicación(es), la 1.ª en %X (%u octetos); %u firmas; fusible %u, motor %X, ucode %u",
			       f->bl_os_code, f->bl_os_data, f->bl_os_data_tam, f->bl_apps, f->bl_app0, f->bl_app0_tam, f->bl_n_firmas, f->bl_fuse_ver, f->bl_engine, f->bl_ucode);
		else if (i == 3)
			nv_log("Firmware: el cargador de RISC-V (v%u): el monitor, código en %X (%u), datos en %X (%u), el manifiesto en %X (%u); %u octetos",
			       f->rv_version, f->rv_mon_code, f->rv_mon_code_tam, f->rv_mon_data, f->rv_mon_data_tam, f->rv_manifest, f->rv_manifest_tam, f->rv_datos_tam);
	}
	if (bien == 4 && strcmp(f->version, "535.113.01")) {
		nv_log("Firmware: es de la versión %s; hace falta la 535.113.01 (la de nouveau: la que habla el GSP que se porta)", f->version);
		bien = 3;
	}
	f->todo_bien = bien == 4;
	if (faltan) {
		nv_log("Firmware: faltan %d de los 4 archivos. Son de linux-firmware (no son libres; NVIDIA deja copiarlos tal cual):", faltan);
		nv_log("  https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/tree/nvidia/%s/gsp", s->dir_fw);
		nv_log("  Cópielos (con sus nombres) a la carpeta «firmware» de la memoria USB, o a firmware\\nvidia\\%s\\gsp.", s->dir_chip);
	}
	return f->todo_bien ? 0 : -1;
}
