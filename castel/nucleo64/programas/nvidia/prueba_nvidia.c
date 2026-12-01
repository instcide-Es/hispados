/* prueba_nvidia.c - Hispa-64, etapa 14 (sección 48): las pruebas de la
 * sonda de la NVIDIA en el anfitrión (Linux), contra la tarjeta de mentira
 * (nv_sim.c): la GA106, apagada, la GP107, la VBIOS mala, sin el firmware,
 * con el GSP ya en marcha, la TU116 y la AD106; que la sonda solo escribe la
 * sombra de la ROM y la deja como estaba; el SHA-256.
 *   prueba_nvidia [-v]                 las pruebas (-v: con lo que dice la sonda)
 *   NV_FW=CARPETA prueba_nvidia        y el firmware de verdad (linux-firmware,
 *                                      nvidia/ga102/gsp, los de 535.113.01)
 *   NV_ROM=ARCHIVO prueba_nvidia       y una VBIOS de verdad (NVBIOS.ROM de la memoria)
 *   prueba_nvidia --escribe-fw CARPETA el firmware de mentira (para la prueba de QEMU)
 *   prueba_nvidia --escribe-rom ARCHIVO  la VBIOS de mentira (lo que debe salir en NVBIOS.ROM)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "nv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bien, mal, verbo;
static char dicho[65536];
static size_t dicho_n;

static void dice(const char *l)
{
	size_t n = strlen(l);
	if (verbo)
		printf("    | %s\n", l);
	if (dicho_n + n + 2 < sizeof dicho) {
		memcpy(dicho + dicho_n, l, n);
		dicho_n += n;
		dicho[dicho_n++] = '\n';
		dicho[dicho_n] = 0;
	}
}

static void comprueba(int c, const char *que)
{
	if (c)
		bien++;
	else {
		mal++;
		printf("  MAL: %s\n", que);
	}
}

static int dijo(const char *t)
{
	return strstr(dicho, t) != NULL;
}

/* el firmware de mentira, solo en CARPETA/nvidia/ga102/gsp/ (para ver que se busca ahí) */
static long lee_sim(const char *ruta, uint8_t **d)
{
	const char *b = strrchr(ruta, '/');
	if (strncmp(ruta, "/fw/nvidia/ga102/gsp/", 21))
		return -1;
	return nv_sim_fw(b + 1, d);
}

static long lee_nada(const char *ruta, uint8_t **d)
{
	(void)ruta;
	(void)d;
	return -1;
}

static long lee_disco(const char *ruta, uint8_t **d)
{
	FILE *f = fopen(ruta, "rb");
	long n;

	if (!f)
		return -1;
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	*d = malloc((size_t)n + 1);
	if (!*d || fread(*d, 1, (size_t)n, f) != (size_t)n) {
		fclose(f);
		free(*d);
		return -1;
	}
	fclose(f);
	return n;
}

static void suelta(uint8_t *d)
{
	free(d);
}

static uint8_t rom[NV_PROM_MAX];
static nv_sim sim;
static nv_sonda s;

static int corre(int caso, nv_lee_archivo lee)
{
	static const char *const carp[] = { "/casa/firmware", "/fw" };
	nv_hw hw = { nv_sim_rd32, nv_sim_wr32, &sim };
	nv_entorno e = { &hw, carp, 2, lee, suelta, rom, NULL, NULL };

	nv_sim_prepara(&sim, caso);
	dicho_n = 0;
	dicho[0] = 0;
	if (verbo)
		printf("  -- caso %d\n", caso);
	return nv_sonda_entera(&e, &s);
}

static void escribe_fw(const char *carp)
{
	static const char *const n[4] = { "gsp-535.113.01.bin", "booter_load-535.113.01.bin", "booter_unload-535.113.01.bin", "bootloader-535.113.01.bin" };
	int i;

	for (i = 0; i < 4; i++) {
		uint8_t *d;
		long l = nv_sim_fw(n[i], &d);
		char r[512];
		FILE *f;
		snprintf(r, sizeof r, "%s/%s", carp, n[i]);
		f = fopen(r, "wb");
		if (!f || fwrite(d, 1, (size_t)l, f) != (size_t)l) {
			perror(r);
			exit(1);
		}
		fclose(f);
		free(d);
	}
}

int main(int argc, char **argv)
{
	char h[65];
	int r;

	if (argc > 2 && !strcmp(argv[1], "--escribe-fw")) {
		escribe_fw(argv[2]);
		return 0;
	}
	if (argc > 2 && !strcmp(argv[1], "--escribe-rom")) {
		FILE *f = fopen(argv[2], "wb");
		nv_sim_prepara(&sim, NV_SIM_GA106);
		if (!f || fwrite(sim.rom, 1, sim.rom_n, f) != sim.rom_n)
			return 1;
		fclose(f);
		return 0;
	}
	verbo = argc > 1 && !strcmp(argv[1], "-v");
	nv_dice = dice;

	/* el SHA-256 (FIPS 180-2, los ejemplos) */
	nv_sha256((const uint8_t *)"abc", 3, h);
	comprueba(!strcmp(h, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"), "SHA-256 de «abc»");
	nv_sha256((const uint8_t *)"", 0, h);
	comprueba(!strcmp(h, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"), "SHA-256 de nada");
	nv_sha256((const uint8_t *)"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, h);
	comprueba(!strcmp(h, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"), "SHA-256 de 56 octetos");

	/* 1. la GA106 con su firmware (de mentira) */
	r = corre(NV_SIM_GA106, lee_sim);
	comprueba(r == 0 && s.paso == 6 && s.fallos == 0, "GA106: la sonda entera, sin fallos");
	comprueba(s.chipset == 0x176 && !strcmp(s.nombre, "GA106") && s.familia == NV_FAM_AMPERE, "GA106: el chip (176, Ampere)");
	comprueba(s.vram == 12288ull << 20, "GA106: 12288 MB");
	comprueba(s.vga_ws_dir == (12288ull << 20) - 0x100000 && s.frts_dir == s.vga_ws_dir - 0x100000, "GA106: la VGA workspace y dónde iría FRTS");
	comprueba(s.wpr2_hi == 0 && !s.gsp_en_marcha, "GA106: la WPR2 sin poner y el GSP parado");
	comprueba(s.bios.n_img == 3 && s.bios.imgd_base == 0x20000 && s.bios.img0_tam == 0x10000 && s.bios.suma_bien, "GA106: las 3 imágenes (x86, EFI, «D»), la suma");
	comprueba(!strcmp(s.bios.version, "94.06.2f.00.4a"), "GA106: la versión de la VBIOS (94.06.2f.00.4a)");
	comprueba(s.bios.fwsec.hay && s.bios.fwsec.version == 3 && s.bios.fwsec.appif_bien && s.bios.fwsec.dmap_cmd_in == 0x200, "GA106: FWSEC v3 en la «D» (por la tabla de los falcon) y su DMEMMAPPER");
	comprueba(s.bios.fwsec.fusible_leido && s.bios.fwsec.firma_idx == 1, "GA106: la firma de FWSEC que vale con el fusible (la 2)");
	comprueba(s.fw.todo_bien && !strcmp(s.fw.version, "535.113.01") && s.fw.fwimage_tam == 0x4000 && s.fw.firma_tam == 4096, "GA106: el firmware, buscado en nvidia/ga102/gsp/ y con su forma");
	comprueba(s.fw.bl_apps == 1 && s.fw.bl_n_firmas == 2 && s.fw.rv_mon_code == 0x300, "GA106: el booter y el cargador de RISC-V, leídos");
	comprueba(!s.fw.arch[0].sha_conocido && dijo("no es el conocido de linux-firmware"), "GA106: el de mentira no pasa por el de linux-firmware");
	comprueba(sim.escrituras == 2 && sim.escrituras_malas == 0, "GA106: solo dos escrituras, las dos de la sombra de la ROM");
	comprueba(sim.sombra == 1 && s.bios.sombra_antes == 1 && s.bios.sombra_despues == 1, "GA106: la sombra de la ROM, como estaba");
	comprueba(sim.lecturas_prom == sim.rom_n / 4 && s.bios.n == sim.rom_n && sim.lecturas_prom_con_sombra == 0, "GA106: de la PROM, solo las imágenes (256 KB), con la sombra quitada");
	comprueba(memcmp(rom, sim.rom, sim.rom_n) == 0, "GA106: lo leído es la VBIOS");
	comprueba(dijo("== paso 6 de 6") && dijo("RESUMEN: todo lo que hace falta para arrancar el GSP"), "GA106: el resumen dice que todo está para el GSP");

	/* 2. apagada */
	r = corre(NV_SIM_APAGADA, lee_sim);
	comprueba(r < 0 && s.paso == 1 && sim.escrituras == 0 && sim.lecturas_prom == 0 && dijo("no contesta"), "apagada: se para en el paso 1, sin escribir ni leer la PROM");

	/* 3. la GTX 1050 del ASUS */
	r = corre(NV_SIM_GP107, lee_sim);
	comprueba(r == 0 && s.paso == 1 && s.familia == NV_FAM_ANTIGUA && !strcmp(s.nombre, "GP107") && sim.escrituras == 0 && sim.lecturas_prom == 0,
		  "GP107 (la GTX 1050): se reconoce y no se sigue (no es de esta etapa)");

	/* 4. la VBIOS mala */
	r = corre(NV_SIM_ROM_MALA, lee_sim);
	comprueba(r < 0 && s.paso == 6 && s.bios.n_img == 0 && sim.sombra == 1 && sim.escrituras_malas == 0 && dijo("no es una VBIOS"),
		  "la VBIOS mala: lo dice, sigue con el firmware y deja la sombra como estaba");

	/* 5. sin el firmware */
	r = corre(NV_SIM_GA106, lee_nada);
	comprueba(r < 0 && s.paso == 6 && !s.fw.todo_bien && dijo("NO ESTÁ gsp-535.113.01.bin") && dijo("linux-firmware.git/tree/nvidia/ga102/gsp"),
		  "sin el firmware: dice cuáles faltan y de dónde se bajan");

	/* 6. el GSP ya en marcha (otro sistema lo dejó) */
	r = corre(NV_SIM_GSP_EN_MARCHA, lee_sim);
	comprueba(s.gsp_en_marcha && s.wpr2_hi && dijo("YA PUESTA") && dijo("el GSP YA EN MARCHA") && !dijo("RESUMEN: todo lo que hace falta"),
		  "el GSP ya en marcha: lo dice y no da por buena la tarjeta");

	/* 7. TU116 y AD106 */
	r = corre(NV_SIM_TU116, lee_sim);
	comprueba(s.familia == NV_FAM_TURING && !strcmp(s.nombre, "TU116") && s.vram == 6144ull << 20 && dijo("SEC2 (087000)") && !s.fw.todo_bien,
		  "TU116: Turing, 6 GB (0x100CE0), el SEC2 en 087000, y sin su firmware (tu116)");
	r = corre(NV_SIM_AD106, lee_sim);
	comprueba(s.familia == NV_FAM_ADA && !strcmp(s.nombre, "AD106") && s.vram == 8192ull << 20 && !strcmp(s.dir_fw, "ad102"),
		  "AD106: Ada, 8 GB, el firmware de ad102");

	/* el firmware de verdad (NV_FW=carpeta con los cuatro de nvidia/ga102/gsp) */
	if (getenv("NV_FW")) {
		static const char *carp[1];
		nv_sonda t;
		carp[0] = getenv("NV_FW");
		memset(&t, 0, sizeof t);
		t.dir_chip = "ga106";
		t.dir_fw = "ga102";
		t.firma_gsp = ".fwsignature_ga10x";
		dicho_n = 0;
		r = nv_firmware_mira(&t, carp, 1, lee_disco, suelta);
		comprueba(r == 0 && t.fw.todo_bien && t.fw.arch[0].sha_conocido && t.fw.arch[1].sha_conocido && t.fw.arch[2].sha_conocido && t.fw.arch[3].sha_conocido,
			  "el firmware de verdad: los 4, con el SHA-256 de linux-firmware");
		comprueba(t.fw.fwimage_tam == 38043648 && t.fw.firma_tam == 4096 && t.fw.bl_apps == 1 && t.fw.bl_n_firmas == 2 && t.fw.rv_mon_code == 0x1800 && t.fw.rv_mon_code_tam == 0x2500,
			  "el firmware de verdad: .fwimage de 37.152 KB, la firma de ga10x, el booter (1 aplicación, 2 firmas), el monitor");
	}
	/* una VBIOS de verdad (NV_ROM=NVBIOS.ROM) */
	if (getenv("NV_ROM")) {
		uint8_t *d;
		long n = lee_disco(getenv("NV_ROM"), &d);
		nv_vbios b;
		memset(&b, 0, sizeof b);
		verbo = 1;
		r = n > 0 ? nv_vbios_analiza(&b, d, (uint32_t)n) : -1;
		comprueba(r == 0 && b.n_img > 0 && b.bit, "la VBIOS de verdad (NV_ROM): sus imágenes y el BIT");
		printf("  VBIOS %s: %d imágenes, FWSEC %s (v%d)\n", getenv("NV_ROM"), b.n_img, b.fwsec.hay ? "sí" : "no", b.fwsec.version);
	}
	printf("prueba_nvidia: %d bien, %d mal\n", bien, mal);
	return mal != 0;
}
