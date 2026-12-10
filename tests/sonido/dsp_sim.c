/* dsp_sim.c - (SONIDO-SOF) las pruebas, en el equipo de compilación, de
 * castel/nucleo32/sonido/sof.c: la zona del LPE de Bay Trail (IRAM, DRAM,
 * SHIM y buzón) con un DSP DE MENTIRA que hace de firmware SOF (IPC 3, como
 * el sof-byt.ri 2.2): arranca cuando lo sueltan con su memoria escrita, dice
 * «listo» con sus buzones, contesta a cada mensaje (mirando sus tamaños y
 * su orden como los mira el firmware de verdad, con las cabeceras del
 * propio SOF) y, con el flujo en marcha, «lee» el anillo por su tabla de
 * páginas y deja la posición en el buzón de flujos.
 * Lo usa lpe_sim.c (los escenarios «sof...»). dsp_modo dice qué falla:
 *   0 nada; 1 no arranca nunca; 2 se cae (pánico) a los 700 ms de sonar, una
 *   vez; 3 dice que no a la configuración del I2S; 4 deja de leer a los
 *   700 ms (hasta que lo cargan otra vez); 5 se cae siempre.
 * Como el Acer de verdad: escribir en la IRAM o la DRAM con el DSP en
 * reinicio CLAVA el equipo (aquí: se apunta en dsp_mal y se acaba).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include "lpe_sim.h"
#define BIT(n) (1u << (n))
#define CONFIG_IPC_MAJOR_3 1
#include <ipc/header.h>
#include <ipc/info.h>
#include <ipc/topology.h>
#include <ipc/dai.h>
#include <ipc/stream.h>
#include <kernel/abi.h>

int dsp_modo, dsp_mal;
int dsp_cargas, dsp_mensajes, dsp_arranques;	/* las veces que le han escrito la memoria entera, los mensajes y los flujos arrancados */
double dsp_leido;				/* octetos del anillo leídos */
int dsp_pico;					/* la muestra más alta leída */
u32 dsp_i2s[8];					/* la configuración del I2S recibida: mclk, bclk, fsync, ranuras, ancho, bits, formato, índice */
u8 *sim_ram_en(u32 dir, u32 n);			/* (lpe_sim.c) la memoria del equipo, por su dirección física */

#define DESDE 0x0C0000u
#define OCT 0x085000u
#define SHIM 0x140000u
#define BUZON 0x144000u
static u8 mem[OCT];
static u32 csr = 0x01E40001, imrx, ipcx_a, ipcd_a, ipcd_b;
static int corriendo, listo_dicho, caidas;
static double suelto_en = -1, mensaje_en = -1, flujo_en = -1;
static u32 escritos;				/* octetos escritos en la IRAM y la DRAM desde el último reinicio */
/* la topología que lleva montada */
static int hay_tuberia, hay_anf, hay_bufer, hay_dai, uniones, completa, i2s_puesto, parametros, sonando;
static u32 tabla_fis, anillo_n, paginas;
#define POS_EN 0x40u
#define FLUJOS 0xA00u

static void no(const char *que)
{
	printf("DSP de mentira: MAL: %s\n", que);
	dsp_mal++;
}

static void olvida(void)
{
	corriendo = listo_dicho = 0;
	hay_tuberia = hay_anf = hay_bufer = hay_dai = uniones = completa = i2s_puesto = parametros = sonando = 0;
	suelto_en = mensaje_en = flujo_en = -1;
	ipcx_a = ipcd_a = ipcd_b = 0;
}

/* como el sof-byt.ri 2.2 de verdad (visto en el QEMU de SOF): el «listo» no
 * dice los buzones (van a 0); las ventanas van en el manifiesto del fichero */
static void di_listo(void)
{
	struct sof_ipc_fw_ready fr;

	memset(&fr, 0, sizeof fr);
	fr.hdr.size = sizeof fr;
	fr.hdr.cmd = SOF_IPC_FW_READY;
	fr.version.hdr.size = sizeof fr.version;
	fr.version.major = 2, fr.version.minor = 2;
	fr.version.abi_version = SOF_ABI_VERSION;
	memset(mem + BUZON - DESDE, 0, 0x400);
	memcpy(mem + BUZON - DESDE, &fr, sizeof fr);
	ipcd_a = 0x80000000;
	listo_dicho = 1;
}

static void panico(void)
{
	ipcd_b = 0x0DEAD000 | 6;
	ipcd_a = 0x80000000;
	corriendo = sonando = 0;
	caidas++;
	printf("DSP de mentira: pánico (a propósito)\n");
}

/* un mensaje del anfitrión: como el firmware, mira el tamaño y el orden */
static int mensaje(void)
{
	u8 *m = mem + BUZON - DESDE + 0x400;
	struct sof_ipc_cmd_hdr h;
	u32 clase, orden;

	memcpy(&h, m, sizeof h);
	clase = h.cmd & 0xF0000000u;
	orden = h.cmd & 0x0FFF0000u;
	dsp_mensajes++;
	if (h.size < sizeof h || h.size > SOF_IPC_MSG_MAX_SIZE)
		return -22;
	if (clase == SOF_IPC_GLB_TPLG_MSG) {
		if (orden == SOF_IPC_TPLG_PIPE_NEW) {
			struct sof_ipc_pipe_new p;

			memcpy(&p, m, sizeof p);
			if (h.size != sizeof p || hay_tuberia || !p.period || p.core)
				return -22;
			hay_tuberia = (int)p.comp_id;
			return p.sched_id == 4 && p.pipeline_id == 1 && p.time_domain == SOF_TIME_DOMAIN_DMA ? 0 : -22;
		}
		if (orden == SOF_IPC_TPLG_COMP_NEW) {
			struct sof_ipc_comp c;

			memcpy(&c, m, sizeof c);
			if (!hay_tuberia || c.pipeline_id != 1 || c.ext_data_length)
				return -22;
			if (c.type == SOF_COMP_HOST) {
				struct sof_ipc_comp_host a;

				memcpy(&a, m, sizeof a);
				if (h.size != sizeof a || a.config.hdr.size != sizeof a.config || a.direction != SOF_IPC_STREAM_PLAYBACK || hay_anf)
					return -22;
				hay_anf = (int)c.id;
				return 0;
			}
			if (c.type == SOF_COMP_DAI) {
				struct sof_ipc_comp_dai d;

				memcpy(&d, m, sizeof d);
				if (h.size != sizeof d || d.config.hdr.size != sizeof d.config || d.type != SOF_DAI_INTEL_SSP || d.dai_index > 2 || hay_dai ||
				    d.config.frame_fmt != SOF_IPC_FRAME_S24_4LE)
					return -22;
				hay_dai = (int)c.id;
				dsp_i2s[7] = d.dai_index;
				return 0;
			}
			return -22;
		}
		if (orden == SOF_IPC_TPLG_BUFFER_NEW) {
			struct sof_ipc_buffer b;

			memcpy(&b, m, sizeof b);
			if (h.size != sizeof b || !hay_tuberia || hay_bufer || b.size < 384 || b.size > 65536 || !(b.caps & SOF_MEM_CAPS_RAM))
				return -12;
			hay_bufer = (int)b.comp.id;
			return 0;
		}
		if (orden == SOF_IPC_TPLG_COMP_CONNECT) {
			struct sof_ipc_pipe_comp_connect c;

			memcpy(&c, m, sizeof c);
			if (h.size != sizeof c || !hay_anf || !hay_bufer || !hay_dai)
				return -22;
			if (((int)c.source_id == hay_anf && (int)c.sink_id == hay_bufer) || ((int)c.source_id == hay_bufer && (int)c.sink_id == hay_dai)) {
				uniones++;
				return 0;
			}
			return -22;
		}
		if (orden == SOF_IPC_TPLG_PIPE_COMPLETE) {
			struct sof_ipc_pipe_ready r;

			memcpy(&r, m, sizeof r);
			if (h.size != sizeof r || (int)r.comp_id != hay_tuberia || uniones != 2)
				return -22;
			completa = 1;
			return 0;
		}
		return -22;
	}
	if (clase == SOF_IPC_GLB_DAI_MSG && orden == SOF_IPC_DAI_CONFIG) {
		struct sof_ipc_dai_config d;

		memcpy(&d, m, sizeof d);
		if (dsp_modo == 3)
			return -22;
		if (h.size != sizeof d || d.type != SOF_DAI_INTEL_SSP || !hay_dai)
			return -22;
		/* lo que mira el SSP de Bay Trail de SOF */
		if (!d.ssp.bclk_rate || !d.ssp.fsync_rate || d.ssp.mclk_rate % d.ssp.bclk_rate || d.ssp.bclk_rate % d.ssp.fsync_rate ||
		    d.ssp.bclk_rate / d.ssp.fsync_rate < (u32)d.ssp.tdm_slot_width * d.ssp.tdm_slots || d.ssp.tdm_slot_width > 38 ||
		    (d.format & 0xF) != SOF_DAI_FMT_I2S || (d.format & 0xF000) != SOF_DAI_FMT_CBC_CFC)
			return -22;
		dsp_i2s[0] = d.ssp.mclk_rate, dsp_i2s[1] = d.ssp.bclk_rate, dsp_i2s[2] = d.ssp.fsync_rate, dsp_i2s[3] = d.ssp.tdm_slots;
		dsp_i2s[4] = d.ssp.tdm_slot_width, dsp_i2s[5] = d.ssp.sample_valid_bits, dsp_i2s[6] = d.format;
		if (d.dai_index != dsp_i2s[7])
			return 0;		/* (no es para este SSP: el firmware lo deja pasar) */
		i2s_puesto = 1;
		return 0;
	}
	if (clase == SOF_IPC_GLB_STREAM_MSG) {
		struct sof_ipc_stream s;

		memcpy(&s, m, sizeof s);
		if ((int)s.comp_id != hay_anf)
			return -19;
		if (orden == SOF_IPC_STREAM_PCM_PARAMS) {
			struct sof_ipc_pcm_params p;
			struct sof_ipc_pcm_params_reply r;
			u8 *t;
			u32 i, pfn, a0 = 0;

			memcpy(&p, m, sizeof p);
			if (h.size != sizeof p || p.params.hdr.size != sizeof p.params || !completa || !i2s_puesto || sonando)
				return -22;
			if (p.params.rate != 48000 || p.params.channels != 2 || p.params.frame_fmt != SOF_IPC_FRAME_S16_LE || p.params.sample_container_bytes != 2 ||
			    p.params.buffer.pages * 4096 != p.params.buffer.size || !p.params.buffer.pages || p.params.buffer.pages > 256)
				return -22;
			/* la tabla de páginas: 20 bits por página; aquí, seguidas */
			t = sim_ram_en(p.params.buffer.phy_addr, 4096);
			if (!t)
				return -14;
			for (i = 0; i < p.params.buffer.pages; i++) {
				u32 idx = (i * 20) >> 3, v = t[idx] | t[idx + 1] << 8 | t[idx + 2] << 16 | (u32)t[idx + 3] << 24;

				pfn = (i & 1) ? (v >> 4) & 0xFFFFF : v & 0xFFFFF;
				if (i == 0)
					a0 = pfn;
				else if (pfn != a0 + i)
					return -14;
			}
			if (!sim_ram_en(a0 << 12, p.params.buffer.size))
				return -14;
			tabla_fis = a0 << 12;
			anillo_n = p.params.buffer.size;
			paginas = p.params.buffer.pages;
			if (!p.params.cont_update_posn)
				no("el flujo, sin la posición al día en el buzón (cont_update_posn)");
			parametros = 1;
			memset(&r, 0, sizeof r);
			r.rhdr.hdr.size = sizeof r;
			r.rhdr.hdr.cmd = h.cmd;
			r.comp_id = p.comp_id;
			r.posn_offset = POS_EN;
			memset(mem + BUZON - DESDE + FLUJOS + POS_EN, 0, sizeof(struct sof_ipc_stream_posn));
			memcpy(m, &r, sizeof r);
			return 1;		/* (la respuesta ya está puesta) */
		}
		if (h.size != sizeof s)
			return -22;
		if (orden == SOF_IPC_STREAM_TRIG_START) {
			if (!parametros || sonando)
				return -22;
			sonando = 1;
			flujo_en = (double)sim_us();
			dsp_arranques++;
			return 0;
		}
		if (orden == SOF_IPC_STREAM_TRIG_STOP) {
			sonando = 0;
			return 0;
		}
		if (orden == SOF_IPC_STREAM_PCM_FREE) {
			sonando = parametros = 0;
			return 0;
		}
	}
	return -22;
}

/* el DSP, al día */
static void avanza(void)
{
	static int dentro;
	double ahora;

	if (dentro)
		return;
	dentro = 1;
	ahora = (double)sim_us();
	if (corriendo && !listo_dicho && dsp_modo != 1 && ahora - suelto_en > 30000)
		di_listo();
	if (corriendo && mensaje_en >= 0 && ahora - mensaje_en > 100) {
		struct sof_ipc_reply r;
		struct sof_ipc_cmd_hdr h;
		int e = mensaje();

		mensaje_en = -1;
		if (e != 1) {
			memcpy(&h, mem + BUZON - DESDE + 0x400, sizeof h);
			memset(&r, 0, sizeof r);
			r.hdr.size = sizeof r;
			r.hdr.cmd = h.cmd;
			r.error = e;
			memcpy(mem + BUZON - DESDE + 0x400, &r, sizeof r);
		}
		ipcx_a = (ipcx_a & ~0x80000000u) | 0x40000000;
	}
	if (corriendo && sonando) {
		double t = ahora - flujo_en;
		u64 oct;
		u8 *an = sim_ram_en(tabla_fis, anillo_n);
		u32 k, hasta;
		static u64 antes;

		if ((dsp_modo == 2 && !caidas && t > 700000) || (dsp_modo == 5 && t > 700000))
			panico();
		else {
			if (dsp_modo == 4 && dsp_cargas < 2 && t > 700000)
				t = 700000;
			/* periodos de 1 ms: 192 octetos */
			oct = (u64)(t / 1000.0) * 192;
			if (oct < antes)
				antes = 0;
			hasta = (u32)(oct - antes > anillo_n ? anillo_n : oct - antes);
			for (k = 0; an && k < hasta; k += 2) {
				u32 o = (u32)((antes + k) % anillo_n);
				int v = (short)(an[o] | an[o + 1] << 8);

				if (v < 0)
					v = -v;
				if (v > dsp_pico)
					dsp_pico = v;
			}
			dsp_leido += (double)(oct - antes);
			antes = oct;
			oct %= anillo_n;
			memcpy(mem + BUZON - DESDE + FLUJOS + POS_EN + __builtin_offsetof(struct sof_ipc_stream_posn, host_posn), &oct, 8);
		}
	}
	dentro = 0;
}

u32 sim_bar_lee(u32 off)
{
	avanza();
	if (off < DESDE || off > DESDE + OCT - 4) {
		no("lee fuera de la zona del LPE");
		return 0xFFFFFFFF;
	}
	switch (off) {
	case SHIM + 0x00: return csr;
	case SHIM + 0x28: return imrx;
	case SHIM + 0x38: return 0;
	case SHIM + 0x3C: return ipcx_a;
	case SHIM + 0x40: return ipcd_b;
	case SHIM + 0x44: return ipcd_a;
	}
	return mem[off - DESDE] | mem[off - DESDE + 1] << 8 | mem[off - DESDE + 2] << 16 | (u32)mem[off - DESDE + 3] << 24;
}

void sim_bar_escribe(u32 off, u32 v)
{
	avanza();
	if (off < DESDE || off > DESDE + OCT - 4) {
		no("escribe fuera de la zona del LPE");
		return;
	}
	switch (off) {
	case SHIM + 0x00:
		if ((v & 1) && !(csr & 1)) {		/* al reinicio: lo olvida todo */
			olvida();
			escritos = 0;
		}
		if (!(v & 1) && !(v & 4) && (csr & 4)) {	/* suelto: a correr */
			if (escritos < 100)
				no("lo sueltan sin haberle escrito el firmware");
			else
				dsp_cargas++;
			corriendo = 1;
			suelto_en = (double)sim_us();
		}
		csr = (v & ~8u);
		return;
	case SHIM + 0x28:
		imrx = v;
		return;
	case SHIM + 0x3C:
		if (v & 0x80000000) {
			if (!corriendo || !listo_dicho)
				no("un mensaje antes de que el firmware diga «listo»");
			if (mensaje_en >= 0)
				no("un mensaje sin esperar la respuesta del anterior");
			mensaje_en = (double)sim_us();
		}
		ipcx_a = v;
		return;
	case SHIM + 0x40:
		ipcd_b = v;
		return;
	case SHIM + 0x44:
		/* (recibido: el aviso, fuera) */
		if (!(v & 0x80000000))
			ipcd_a = 0;
		return;
	}
	if (off < SHIM) {
		/* la IRAM y la DRAM: con el DSP en reinicio no tienen reloj (el Acer se queda clavado) */
		if (csr & 1) {
			printf("DSP de mentira: escriben en la memoria del DSP (%06Xh) con el DSP EN REINICIO: el equipo de verdad se queda CLAVADO\n", off);
			dsp_mal++;
			fflush(stdout);
			exit(78);
		}
		if (!(csr & 4))
			no("escriben en la memoria del DSP con el DSP corriendo");
		escritos += 4;
	}
	mem[off - DESDE] = (u8)v, mem[off - DESDE + 1] = (u8)(v >> 8), mem[off - DESDE + 2] = (u8)(v >> 16), mem[off - DESDE + 3] = (u8)(v >> 24);
}

/* un fichero de firmware de mentira con el formato de SOF: manifiesto «XMan»,
 * cabecera «Reef», un módulo y tres bloques (dos a la IRAM, uno a la DRAM).
 * «roto»: 1, sin la marca; 2, un bloque que se sale de la DRAM */
u32 dsp_fichero(u8 *d, int roto)
{
	u32 o = 0, k, n[3] = { 364, 5000, 3060 }, sitio[3] = { 0xC0000, 0xC06C0, 0x100010 }, tipo[3] = { 1, 1, 2 }, total = 12;
	u32 *p;

	if (roto == 2)
		sitio[2] = 0x127800;
	/* el manifiesto: un elemento cualquiera (tipo 0, 48 octetos) y el de las ventanas (tipo 1) */
	{
		struct sof_ipc_window w;
		static const u32 v[6][3] = { { SOF_IPC_REGION_UPBOX, 0x400, 0 }, { SOF_IPC_REGION_DOWNBOX, 0x400, 0x400 }, { SOF_IPC_REGION_EXCEPTION, 0x100, 0x800 },
					     { SOF_IPC_REGION_DEBUG, 0x100, 0x900 }, { SOF_IPC_REGION_STREAM, 0x200, FLUJOS }, { SOF_IPC_REGION_TRACE, 0x380, 0xC00 } };

		memset(&w, 0, sizeof w);
		w.ext_hdr.hdr.size = sizeof w;
		w.ext_hdr.hdr.cmd = SOF_IPC_FW_READY;
		w.ext_hdr.type = SOF_IPC_EXT_WINDOW;
		w.num_windows = 6;
		for (k = 0; k < 6; k++) {
			w.window[k].hdr.size = sizeof w.window[k];
			w.window[k].type = v[k][0];
			w.window[k].size = v[k][1];
			if (roto == 4 && v[k][0] == SOF_IPC_REGION_STREAM)
				w.window[k].size = 16;	/* (C3) un buzón de flujos en el que no cabe una posición */
			w.window[k].offset = v[k][2];
		}
		memcpy(d, "XMan", 4);
		p = (u32 *)d;
		o = 16 + 48 + 8 + (u32)sizeof w;
		p[1] = o, p[2] = roto == 3 ? 0xFFFFFFF9u : 16, p[3] = 0x01000000;	/* (C2) con 3: el primer elemento, «en» FFFFFFF9h */
		memset(d + 16, 0, 48);
		p[4] = 0, p[5] = 48;
		p[16] = 1, p[17] = 8 + (u32)sizeof w;
		memcpy(d + 72, &w, sizeof w);
	}
	for (k = 0; k < 3; k++)
		total += 12 + n[k];
	memcpy(d + o, roto == 1 ? "Roto" : "Reef", 4);
	p = (u32 *)(d + o);
	p[1] = total, p[2] = 1, p[3] = 1;
	p[4] = 0, p[5] = total - 12, p[6] = 3;
	o += 28;
	for (k = 0; k < 3; k++) {
		u32 j;

		p = (u32 *)(d + o);
		p[0] = tipo[k], p[1] = n[k], p[2] = sitio[k];
		o += 12;
		for (j = 0; j < n[k]; j++)
			d[o + j] = (u8)(j * 7 + k + 1);
		o += n[k];
	}
	return o;
}

/* ¿está en la memoria del DSP lo que decía el fichero? */
int dsp_cargado_bien(void)
{
	u32 j;

	for (j = 0; j < 364; j++)
		if (mem[0xC0000 - DESDE + j] != (u8)(j * 7 + 1))
			return 0;
	for (j = 0; j < 3060; j++)
		if (mem[0x100010 - DESDE + j] != (u8)(j * 7 + 3))
			return 0;
	return 1;
}

int dsp_parado(void) { return (csr & 5) == 5 && !corriendo; }
int dsp_sonando(void) { return corriendo && sonando; }
