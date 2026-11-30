/* nes.c - (CONSOLAS) Hispa-Nes: la consola entera, en C, para Hispa-Pentium y
 * para las pruebas del anfitrión. Traducido de nuestro propio código de
 * Hispa-386 (programas/hispanes/cpu.inc, ppu.inc, apu.inc, mapas.inc,
 * datos.inc y la paleta de hispanes.asm), con el mismo comportamiento: el
 * procesador (6502 sin modo decimal, con sus ciclos y las no oficiales que
 * usan los programas), la imagen por líneas con el aviso del objeto 0 en su
 * punto, el sonido con su secuenciador en su ciclo, los mandos y los
 * cartuchos de los tipos 0, 1, 2, 3, 4, 7 y 66.
 *
 * El tiempo se cuenta en puntos de imagen (un ciclo del procesador son 3),
 * como en Hispa-386: «t» es lo que le queda al procesador del tramo que
 * corre; lo miran el registro 2002h (el objeto 0), 2000h (la NMI que salta
 * ya), 4014h (la copia de los objetos) y 4017h (el secuenciador).
 *
 * Escrito desde la documentación pública del hardware (sala limpia): nada
 * del fabricante de la consola ni de otros emuladores.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "nes.h"

typedef c_u8 u8;
typedef c_u16 u16;
typedef c_u32 u32;
typedef int32_t i32;

/* ======================================================================
 * las variables (datos.inc)
 * ====================================================================== */
/* ---- el procesador ---- */
static u8 reg_a, reg_x, reg_y, reg_s;
static u16 reg_pc;
static int t;				/* el tiempo que queda del tramo (EDI en Hispa-386) */
static int cpu_resto, cpu_aparte;
static u8 f_c, f_z, f_n, f_v, f_i, f_d;	/* Z vale cuando f_z es 0; N es el bit 7 de f_n; I 0 o 4; D 0 u 8 */
static u8 nmi_pend, cpu_ap_fase;
static u8 irq_linea;			/* bit 0 sonido, 1 muestras, 2 cartucho */
static u8 rmw_ant, bus;
static u32 sram_cambios;

/* ---- la ROM ---- */
static const u8 *rom_prg, *rom_chr;
static u32 rom_prg_n, rom_chr_n;	/* bancos de 8 KB y de 1 KB */
static u32 rom_mapa, rom_espejo, rom_bateria, rom_entren, rom_largo_prg, rom_largo_chr;
static const u8 *rom_entrenador;
static u8 chr_es_ram, cargado;
static const u8 *prg_pg[4];		/* 8000h, A000h, C000h, E000h */

/* ---- la imagen ---- */
static u32 ppu_v, ppu_t, ppu_x;
static u32 linea, cuadros;
static int s0_punto, punto_fin;
static u8 ppu_ctrl, ppu_mask, ppu_status, oam_addr, ppu_w, ppu_buf, pad_strobe;
static u8 pad_estado[2], pad_reg[2];
static u8 *chr_pg[8];
static u8 *nt_pg[4];
static u8 lin_buf[8 + 256 + 24];
static u8 spr_buf[256 + 8];

/* ---- los cartuchos ---- */
static void (*map_ini)(void);
static void (*map_escribir)(u32 dir, u8 v);
static void (*map_linea)(void);
static u32 m1_serie, m1_cuenta, m1_reg[4];
static u8 m4_reg[8], m4_sel, m4_tope, m4_cnt, m4_rec, m4_irq;

/* ---- el sonido ---- */
struct canal {
	i32 duty, halt, cons, vol, sw_en, sw_per, sw_neg, sw_sh, sw_rel, sw_div;
	i32 timer, len, env_ini, env_div, env_niv, fase, sec, act, uno;
};
static struct canal can_p1, can_p2, can_tr, can_ru;
static i32 dmc_periodo, dmc_nivel, dmc_dir0, dmc_largo0, dmc_dir, dmc_quedan, dmc_reg, dmc_bits, dmc_fase;
static i32 fc_acc, fc_paso, mu_acc, mu_cc;
static u8 dmc_ctrl, dmc_reserva, dmc_lleno, fc_modo;
#define APU_MAX 8192
static c_i16 apu_buf[APU_MAX];
static int apu_n;
static u32 snd_hz = 44100, cic_muestra = 1789773u * 256 / 44100;

/* ---- la memoria de la consola ---- */
static u8 ram[0x800];
static u8 sram[0x2000];			/* RAM del cartucho (la de la pila) */
static u8 nt_ram[0x1000];
static u8 pal[32], pal_vis[32];
static u8 oam[256];
static u8 chr_ram[0x2000];
static u8 imagen[256 * 240];		/* el cuadro: colores de la consola (0-63) */
static u32 imagen_rgb[256 * 240];

#ifdef NES_TRAZA
void (*nes_traza)(c_u16 pc, c_u8 a, c_u8 x, c_u8 y, c_u8 p, c_u8 s, c_u32 tiempo);
#endif

static void apu_escribir(u32 dir, u8 v);
static u8 apu_estado(void);
static void apu_paso(void);
static void apu_linea(void);
static void apu_cuarto(void);
static void apu_medio(void);
static void dmc_carga(void);

/* ======================================================================
 * la imagen y los registros (ppu.inc)
 * ====================================================================== */
#define PUNTOS_LINEA 341
#define PUNTO_SALTO 260			/* aquí la imagen pasa a la línea siguiente */
#define PTS_PASO 22371			/* puntos por paso del secuenciador (7.457 ciclos) */

static void ppu_reiniciar(void)
{
	ppu_ctrl = ppu_mask = ppu_status = oam_addr = ppu_w = ppu_buf = 0;
	ppu_x = ppu_v = ppu_t = 0;
	pad_strobe = 0;
	s0_punto = -1;
	punto_fin = PUNTOS_LINEA;
}

/* al acabar la parte visible de una línea: v baja una línea y toma de t el
 * desplazamiento horizontal */
static void ppu_baja(void)
{
	u32 v = ppu_v, f;

	if ((v & 0x7000) != 0x7000)
		v += 0x1000;
	else {
		v &= 0x0FFF;
		f = (v >> 5) & 31;
		if (f == 29) {
			f = 0;
			v ^= 0x0800;
		} else
			f = (f + 1) & 31;
		v = (v & ~0x03E0u) | (f << 5);
	}
	v = (v & ~0x041Fu) | (ppu_t & 0x041F);
	ppu_v = v;
}

/* los puntos de un octeto de un plano (bit 7 primero) */
#define BIT_PUNTO(o, i) (((o) >> (7 - (i))) & 1)

/* pinta la línea «linea» */
static void ppu_dibuja(void)
{
	u8 *im = imagen + linea * 256;
	int i;

	if (!(ppu_mask & 0x18)) {
		memset(im, pal_vis[0], 256);	/* imagen apagada: el color de fondo */
		return;
	}
	if (!(ppu_mask & 0x08))
		memset(lin_buf + 8, 0, 256);
	else {
		u32 v = ppu_v, base, nt, col, fila, afila, ash;
		u8 *d;
		int n;

		base = ((v >> 12) & 7) + ((ppu_ctrl & 0x10) ? 0x1000 : 0);
		nt = (v >> 10) & 3;
		col = v & 31;
		fila = (v >> 5) & 31;
		afila = (fila >> 2) * 8 + 0x3C0;
		ash = (fila & 2) << 1;
		fila <<= 5;
		d = lin_buf + 8 - ppu_x;
		for (n = 0; n < 33; n++) {
			u8 *tb = nt_pg[nt];
			u32 dib = tb[fila + col], atr = tb[(col >> 2) + afila], dir, k;
			u8 p0, p1, *c;

			atr = ((atr >> ((col & 2) + ash)) & 3) << 2;
			dir = (dib << 4) + base;
			c = chr_pg[dir >> 10];
			dir &= 0x3FF;
			p0 = c[dir];
			p1 = c[dir + 8];
			for (k = 0; k < 8; k++)
				d[k] = (u8)(BIT_PUNTO(p0, k) + 2 * BIT_PUNTO(p1, k) + atr);
			d += 8;
			if (++col == 32) {
				col = 0;
				nt ^= 1;
			}
		}
		if (!(ppu_mask & 0x02))
			memset(lin_buf + 8, 0, 8);	/* los 8 puntos de la izquierda, tapados */
	}
	/* los objetos que tocan esta línea (ocho como mucho; se cuentan aunque
	 * estén apagados y solo se vea el fondo) */
	{
		u32 alto = (ppu_ctrl & 0x20) ? 16 : 8, r_obj[8];
		int nobj = 0, o, k;

		for (o = 0; o < 64; o++) {
			u32 fila = linea - oam[o * 4] - 1;

			if ((i32)fila < 0 || fila >= alto)
				continue;
			if (nobj >= 8) {
				ppu_status |= 0x20;	/* más de ocho en una línea */
				break;
			}
			r_obj[nobj++] = (u32)o;
		}
		if (nobj && (ppu_mask & 0x10)) {
			/* del último al primero: el de número más bajo queda encima */
			for (k = nobj - 1; k >= 0; k--) {
				u32 s = r_obj[k], fila = linea - oam[s * 4] - 1, dib, base, dir;
				u8 atr = oam[s * 4 + 2], marca, px[8], p0, p1, *c, *d;
				int j;

				if (atr & 0x80)
					fila = alto - 1 - fila;
				dib = oam[s * 4 + 1];
				if (alto == 16) {
					base = (dib & 1) << 12;
					dib &= 0xFE;
					if (fila >= 8) {
						dib++;
						fila -= 8;
					}
				} else
					base = (ppu_ctrl & 0x08) ? 0x1000 : 0;
				dir = (dib << 4) + base + fila;
				c = chr_pg[dir >> 10];
				dir &= 0x3FF;
				p0 = c[dir];
				p1 = c[dir + 8];
				for (j = 0; j < 8; j++)
					px[j] = (u8)(BIT_PUNTO(p0, j) + 2 * BIT_PUNTO(p1, j));
				/* lo que se apunta con cada punto: paleta, «detrás del fondo» y «objeto 0» */
				marca = (u8)(((atr & 3) << 2) | (atr & 0x20) | (s == 0 ? 0x40 : 0));
				d = spr_buf + oam[s * 4 + 3];
				for (j = 0; j < 8; j++) {
					u8 a = px[(atr & 0x40) ? 7 - j : j];

					if (a)
						d[j] = a | marca;
				}
			}
			/* se juntan con el fondo */
			for (k = 0; k < nobj; k++) {
				u32 x = oam[r_obj[k] * 4 + 3];
				int j;

				for (j = 0; j < 8; j++, x++) {
					u8 a, f;

					if (x > 255)
						break;
					a = spr_buf[x];
					if (!a)
						continue;
					spr_buf[x] = 0;
					if (x < 8 && !(ppu_mask & 0x04))
						continue;	/* a la izquierda, tapados */
					f = lin_buf[8 + x];
					if (f & 3) {
						if ((a & 0x40) && x != 255 && !(ppu_status & 0x40) && s0_punto < 0)
							s0_punto = (int)x + 2;	/* el objeto 0 coincide con el fondo aquí */
						if (a & 0x20)
							continue;	/* detrás del fondo */
					}
					lin_buf[8 + x] = (u8)((a & 0x0F) | 0x10);
				}
			}
			memset(spr_buf + 256, 0, 8);
		}
	}
	/* de la línea (números de la paleta) a la imagen (colores) */
	for (i = 0; i < 256; i++)
		im[i] = pal_vis[lin_buf[8 + i]];
}

/* la memoria de imagen (menos de 3F00h) */
static u8 ppu_mem_leer(u32 d)
{
	if (d >= 0x2000)
		return nt_pg[(d >> 10) & 3][d & 0x3FF];
	return chr_pg[d >> 10][d & 0x3FF];
}

/* v ha cambiado (de «antes»): si el bit 12 sube con la imagen apagada o en
 * el retorno vertical, cuenta como una línea para el cartucho (así lo cuenta
 * el del contador de líneas: mira esa patilla) */
static void ppu_a12(u32 antes)
{
	if (!(antes & 0x1000) && (ppu_v & 0x1000) && (!(ppu_mask & 0x18) || linea >= 240))
		map_linea();
}

static void ppu_avanza_v(void)
{
	u32 antes = ppu_v;

	ppu_v = (ppu_v + ((ppu_ctrl & 0x04) ? 32 : 1)) & 0x7FFF;
	ppu_a12(antes);
}

static u8 leer_mando(int n)
{
	u8 b;

	if (pad_strobe)
		return (u8)((pad_estado[n] & 1) | 0x40);
	b = pad_reg[n];
	pad_reg[n] = (u8)((b >> 1) | 0x80);
	return (u8)((b & 1) | 0x40);
}

/* los registros: leer (de 2000h a 5FFFh) */
static u8 leer_es(u32 d)
{
	u8 r;

	if (d >= 0x4000) {
		if (d == 0x4016)
			return leer_mando(0);
		if (d == 0x4017)
			return leer_mando(1);
		if (d == 0x4015)
			return apu_estado();
		return 0x40;
	}
	switch (d & 7) {
	case 2:
		if (s0_punto >= 0 && punto_fin - t + 9 >= s0_punto) {
			/* ya ha llegado el punto del objeto 0 */
			ppu_status |= 0x40;
			s0_punto = -1;
		}
		r = (u8)((bus & 0x1F) | ppu_status);
		ppu_status &= 0x7F;
		ppu_w = 0;
		return r;
	case 4:
		return oam[oam_addr];
	case 7: {
		u32 v = ppu_v & 0x3FFF, i;

		if (v < 0x3F00) {
			r = ppu_buf;
			ppu_buf = ppu_mem_leer(v);
		} else {
			ppu_buf = ppu_mem_leer(v - 0x1000);	/* (por debajo sigue la tabla de nombres) */
			i = v & 0x1F;
			if (!(i & 3))
				i &= 0x0F;
			r = pal[i];
		}
		ppu_avanza_v();
		return r;
	}
	default:
		return bus;
	}
}

static void escribir_es(u32 d, u8 v)
{
	if (d >= 0x4000) {
		if (d == 0x4014) {
			/* copia 256 octetos de la página v a la memoria de los objetos */
			u32 o = (u32)v << 8, i;
			const u8 *s = 0;

			if (o < 0x2000)
				s = ram + (o & 0x7FF);
			else if (o >= 0x8000)
				s = prg_pg[(o >> 13) & 3] + (o & 0x1FFF);
			else if (o >= 0x6000)
				s = sram + (o - 0x6000);
			if (s)
				for (i = 0; i < 256; i++)
					oam[(oam_addr + i) & 0xFF] = s[i];
			t -= 513 * 3;
		} else if (d == 0x4016) {
			if (v & 1)
				pad_strobe = 1;
			else {
				if (pad_strobe) {
					/* al bajar la señal, los botones quedan apuntados para leerlos de uno en uno */
					pad_reg[0] = pad_estado[0];
					pad_reg[1] = pad_estado[1];
				}
				pad_strobe = 0;
			}
		} else if (d <= 0x4017)
			apu_escribir(d, v);
		return;
	}
	bus = v;
	switch (d & 7) {
	case 0: {
		u8 antes = ppu_ctrl;

		ppu_ctrl = v;
		if ((v & 0x80) && !(antes & 0x80) && (ppu_status & 0x80)) {
			/* se encienden las NMI en pleno retorno vertical: salta una ya
			 * (el procesador la atiende tras la instrucción siguiente) */
			nmi_pend = 1;
			if (!cpu_ap_fase) {
				cpu_ap_fase = 1;
				cpu_aparte = t;
				t = 0;
			}
		}
		ppu_t = (ppu_t & ~0x0C00u) | ((u32)(v & 3) << 10);
		break;
	}
	case 1:
		ppu_mask = v;
		break;
	case 3:
		oam_addr = v;
		break;
	case 4:
		oam[oam_addr++] = v;
		break;
	case 5:
		ppu_w ^= 1;
		if (ppu_w) {	/* primera: la columna y el punto */
			ppu_x = v & 7;
			ppu_t = (ppu_t & ~0x001Fu) | (v >> 3);
		} else		/* segunda: la fila y la línea del dibujo */
			ppu_t = (ppu_t & ~0x73E0u) | ((u32)(v & 7) << 12) | ((u32)(v & 0xF8) << 2);
		break;
	case 6:
		ppu_w ^= 1;
		if (ppu_w)
			ppu_t = (ppu_t & 0x00FF) | ((u32)(v & 0x3F) << 8);
		else {
			u32 antes = ppu_v;

			ppu_t = (ppu_t & 0x7F00) | v;
			ppu_v = ppu_t;
			ppu_a12(antes);
		}
		break;
	case 7: {
		u32 a = ppu_v & 0x3FFF;

		if (a < 0x3F00) {
			if (a >= 0x2000)
				nt_pg[(a >> 10) & 3][a & 0x3FF] = v;
			else if (chr_es_ram)	/* los dibujos de ROM no se escriben */
				chr_pg[a >> 10][a & 0x3FF] = v;
		} else {
			u32 i = a & 0x1F;

			v &= 0x3F;
			if (!(i & 3)) {
				/* los de 10h, 14h, 18h y 1Ch son los mismos que los de 00h, 04h, 08h y 0Ch */
				i &= 0x0F;
				pal[i] = v;
				if (!i) {
					int k;

					for (k = 0; k < 32; k += 4)
						pal_vis[k] = v;	/* el color 0 de todas las paletas es el del fondo */
				}
			} else
				pal[i] = pal_vis[i] = v;
		}
		ppu_avanza_v();
		break;
	}
	default:
		break;
	}
}

/* ======================================================================
 * el procesador (cpu.inc)
 * ====================================================================== */
static inline u8 leer(u32 d)
{
	if (d < 0x2000)
		return ram[d & 0x7FF];
	if (d < 0x6000)
		return leer_es(d);
	if (d < 0x8000)
		return sram[d - 0x6000];
	return prg_pg[(d >> 13) & 3][d & 0x1FFF];
}

static inline void escribir(u32 d, u8 v)
{
	if (d < 0x2000)
		ram[d & 0x7FF] = v;
	else if (d < 0x6000)
		escribir_es(d, v);
	else if (d < 0x8000) {
		sram[d - 0x6000] = v;
		sram_cambios++;
	} else
		map_escribir(d, v);
}

/* el código: los registros no se leen como código (en Hispa-386, 2000h-5FFFh dan ceros) */
static inline u8 codigo(u16 d)
{
	if (d >= 0x8000)
		return prg_pg[(d >> 13) & 3][d & 0x1FFF];
	if (d < 0x2000)
		return ram[d & 0x7FF];
	if (d >= 0x6000)
		return sram[d - 0x6000];
	return 0;
}

static u8 p_compone(void)
{
	return (u8)((f_n & 0x80) | (f_z ? 0 : 0x02) | f_c | (f_v << 6) | f_i | f_d | 0x20);
}

static void p_reparte(u8 p)
{
	f_c = p & 1;
	f_n = p;
	f_z = (u8)(~p & 0x02);
	f_v = (p & 0x40) ? 1 : 0;
	f_i = p & 4;
	f_d = p & 8;
}

static void cpu_reiniciar(void)
{
	reg_a = reg_x = reg_y = 0;
	reg_s = 0xFD;
	f_i = 4;
	f_c = f_v = f_d = f_n = 0;
	f_z = 1;
	nmi_pend = 0;
	irq_linea = 0;
	cpu_resto = cpu_aparte = 0;
	cpu_ap_fase = 0;
	reg_pc = (u16)(prg_pg[3][0x1FFC] | (prg_pg[3][0x1FFD] << 8));
}

#define APILA(v) (ram[0x100 + reg_s--] = (u8)(v))
#define DESAPILA() (ram[0x100 + ++reg_s])
#define NZ(v) (f_n = f_z = (u8)(v))

/* las operaciones (el operando en «o») */
#define M_ora A |= o, NZ(A)
#define M_and A &= o, NZ(A)
#define M_eor A ^= o, NZ(A)
#define M_adc do { u32 r_ = (u32)A + o + f_c; f_v = (u8)(((A ^ r_) & (o ^ r_) & 0x80) != 0); f_c = (u8)(r_ > 0xFF); A = (u8)r_; NZ(A); } while (0)
#define M_sbc do { o = (u8)~o; M_adc; } while (0)
#define M_cmpr(R) do { f_c = (u8)((R) >= o); NZ((u8)((R) - o)); } while (0)
#define M_cmp M_cmpr(A)
#define M_cpx M_cmpr(X)
#define M_cpy M_cmpr(Y)
#define M_lda A = o, NZ(o)
#define M_ldx X = o, NZ(o)
#define M_ldy Y = o, NZ(o)
#define M_lax A = X = o, NZ(o)
#define M_bit f_n = o, f_v = (u8)((o & 0x40) != 0), f_z = (u8)(o & A)
#define M_nop (void)o
#define M_asl f_c = (u8)(o >> 7), o = (u8)(o << 1), NZ(o)
#define M_lsr f_c = (u8)(o & 1), o = (u8)(o >> 1), NZ(o)
#define M_rol do { u8 c_ = (u8)(o >> 7); o = (u8)((o << 1) | f_c); f_c = c_; NZ(o); } while (0)
#define M_ror do { u8 c_ = (u8)(o & 1); o = (u8)((o >> 1) | (f_c << 7)); f_c = c_; NZ(o); } while (0)
#define M_inc o++, NZ(o)
#define M_dec o--, NZ(o)
#define M_slo do { M_asl; A |= o; NZ(A); } while (0)
#define M_rla do { M_rol; A &= o; NZ(A); } while (0)
#define M_sre do { M_lsr; A ^= o; NZ(A); } while (0)
#define M_rra do { M_ror; M_adc; } while (0)
#define M_dcp do { o--; M_cmp; } while (0)
#define M_isb do { o++; { u8 g_ = o; o = (u8)~o; M_adc; o = g_; } } while (0)

/* los modos de direccionamiento: dejan la dirección en «d». A_: para leer
 * (los indexados, un ciclo más al cambiar de página); AW_: para escribir o
 * leer y escribir */
#define OPB1() codigo(PC++)
#define A_zp d = OPB1()
#define A_zpx d = (u8)(OPB1() + X)
#define A_zpy d = (u8)(OPB1() + Y)
#define A_abs do { d = OPB1(); d |= (u32)OPB1() << 8; } while (0)
#define A_absi(R) do { A_abs; if (((d & 0xFF) + (R)) > 0xFF) t -= 3; d = (u16)(d + (R)); } while (0)
#define A_absx A_absi(X)
#define A_absy A_absi(Y)
#define A_indx do { u8 z_ = (u8)(OPB1() + X); d = ram[z_] | ((u32)ram[(u8)(z_ + 1)] << 8); } while (0)
#define A_indy do { u8 z_ = OPB1(); d = ram[z_] | ((u32)ram[(u8)(z_ + 1)] << 8); if (((d & 0xFF) + Y) > 0xFF) t -= 3; d = (u16)(d + Y); } while (0)
#define AW_zp A_zp
#define AW_zpx A_zpx
#define AW_zpy A_zpy
#define AW_abs A_abs
#define AW_indx A_indx
#define AW_absx do { A_abs; d = (u16)(d + X); } while (0)
#define AW_absy do { A_abs; d = (u16)(d + Y); } while (0)
#define AW_indy do { u8 z_ = OPB1(); d = ram[z_] | ((u32)ram[(u8)(z_ + 1)] << 8); d = (u16)(d + Y); } while (0)
/* leer y escribir el operando (en página cero, directo) */
#define R_zp o = ram[d]
#define R_zpx R_zp
#define R_zpy R_zp
#define R_abs o = leer(d)
#define R_absx R_abs
#define R_absy R_abs
#define R_indx R_abs
#define R_indy R_abs
#define W_zp ram[d] = o
#define W_zpx W_zp
#define W_zpy W_zp
#define W_abs escribir(d, o)
#define W_absx W_abs
#define W_absy W_abs
#define W_indx W_abs
#define W_indy W_abs
/* las que leen, cambian y escriben: el procesador escribe dos veces (primero
 * lo que había); los cartuchos con registro en serie cuentan solo la
 * primera: de 8000h en adelante se escribe lo que había */
#define RM_alto do { o = leer(d); rmw_ant = o; } while (0)
#define WM_alto escribir(d, d >= 0x8000 ? rmw_ant : o)
#define RM_zp R_zp
#define RM_zpx R_zp
#define RM_abs RM_alto
#define RM_absx RM_alto
#define RM_absy RM_alto
#define RM_indx RM_alto
#define RM_indy RM_alto
#define WM_zp W_zp
#define WM_zpx W_zp
#define WM_abs WM_alto
#define WM_absx WM_alto
#define WM_absy WM_alto
#define WM_indx WM_alto
#define WM_indy WM_alto

#define FIN(n) do { t -= (n) * 3; if (t <= 0) goto fuera; goto despacha; } while (0)
#define REINT(n) do { t -= (n) * 3; goto reint; } while (0)
#define OPL(c, op, modo, n) case c: A_##modo; R_##modo; M_##op; FIN(n);
#define OPI(c, op, n) case c: o = OPB1(); M_##op; FIN(n);
#define OPM(c, op, modo, n) case c: AW_##modo; RM_##modo; M_##op; WM_##modo; FIN(n);
#define OPS(c, R, modo, n) case c: AW_##modo; o = (R); W_##modo; FIN(n);
#define OPR(c, cond) case c: if (cond) goto rama_si; PC++; FIN(2);
#define GRUPO(b, op) OPI(b + 0x09, op, 2) OPL(b + 0x05, op, zp, 3) OPL(b + 0x15, op, zpx, 4) OPL(b + 0x0D, op, abs, 4) \
	OPL(b + 0x1D, op, absx, 4) OPL(b + 0x19, op, absy, 4) OPL(b + 0x01, op, indx, 6) OPL(b + 0x11, op, indy, 5)
#define GRUPOM(b, op) OPM(b + 0x07, op, zp, 5) OPM(b + 0x17, op, zpx, 6) OPM(b + 0x0F, op, abs, 6) OPM(b + 0x1F, op, absx, 7) \
	OPM(b + 0x1B, op, absy, 7) OPM(b + 0x03, op, indx, 8) OPM(b + 0x13, op, indy, 8)
#define GRUPOD(b, op) OPM(b, op, zp, 5) OPM(b + 0x10, op, zpx, 6) OPM(b + 0x08, op, abs, 6) OPM(b + 0x18, op, absx, 7) \
	case b + 0x04: o = A; M_##op; A = o; FIN(2);

/* corre el procesador «mas» puntos más (y lo que sobró de la vez anterior) */
static void cpu_correr(int mas)
{
	u8 A = reg_a, X = reg_x, Y = reg_y, o;
	u16 PC = reg_pc;
	u32 d;

	t = mas + cpu_resto;
reint:
	/* tras cambiar la bandera I, y al empezar: ¿hay una interrupción pendiente? */
	if (t <= 0)
		goto fuera;
	if (nmi_pend || (irq_linea && !f_i)) {
		u32 vec = nmi_pend ? 0xFFFA : 0xFFFE;

		nmi_pend = 0;
		APILA(PC >> 8);
		APILA(PC);
		APILA(p_compone());
		f_i = 4;
		PC = (u16)(prg_pg[3][vec & 0x1FFF] | (prg_pg[3][(vec + 1) & 0x1FFF] << 8));
		t -= 7 * 3;
	}
despacha:
#ifdef NES_TRAZA
	if (nes_traza) {
		reg_a = A;
		reg_x = X;
		reg_y = Y;
		nes_traza(PC, A, X, Y, p_compone(), reg_s, cuadros * 262 * 341 + linea * 341 + (u32)punto_fin - (u32)t);
	}
#endif
	switch (codigo(PC++)) {
	/* ---- las ramas ---- */
	OPR(0x10, !(f_n & 0x80))	/* BPL */
	OPR(0x30, f_n & 0x80)		/* BMI */
	OPR(0x50, !f_v)			/* BVC */
	OPR(0x70, f_v)			/* BVS */
	OPR(0x90, !f_c)			/* BCC */
	OPR(0xB0, f_c)			/* BCS */
	OPR(0xD0, f_z)			/* BNE */
	OPR(0xF0, !f_z)			/* BEQ */
	/* ---- las oficiales ---- */
	GRUPO(0x00, ora)
	GRUPO(0x20, and)
	GRUPO(0x40, eor)
	GRUPO(0x60, adc)
	GRUPO(0xA0, lda)
	GRUPO(0xC0, cmp)
	GRUPO(0xE0, sbc)
	OPI(0xEB, sbc, 2)		/* (no oficial: otro SBC) */
	OPS(0x85, A, zp, 3)		/* STA */
	OPS(0x95, A, zpx, 4)
	OPS(0x8D, A, abs, 4)
	OPS(0x9D, A, absx, 5)
	OPS(0x99, A, absy, 5)
	OPS(0x81, A, indx, 6)
	OPS(0x91, A, indy, 6)
	OPS(0x86, X, zp, 3)		/* STX */
	OPS(0x96, X, zpy, 4)
	OPS(0x8E, X, abs, 4)
	OPS(0x84, Y, zp, 3)		/* STY */
	OPS(0x94, Y, zpx, 4)
	OPS(0x8C, Y, abs, 4)
	OPI(0xA2, ldx, 2)
	OPL(0xA6, ldx, zp, 3)
	OPL(0xB6, ldx, zpy, 4)
	OPL(0xAE, ldx, abs, 4)
	OPL(0xBE, ldx, absy, 4)
	OPI(0xA0, ldy, 2)
	OPL(0xA4, ldy, zp, 3)
	OPL(0xB4, ldy, zpx, 4)
	OPL(0xAC, ldy, abs, 4)
	OPL(0xBC, ldy, absx, 4)
	OPI(0xE0, cpx, 2)
	OPL(0xE4, cpx, zp, 3)
	OPL(0xEC, cpx, abs, 4)
	OPI(0xC0, cpy, 2)
	OPL(0xC4, cpy, zp, 3)
	OPL(0xCC, cpy, abs, 4)
	OPL(0x24, bit, zp, 3)
	OPL(0x2C, bit, abs, 4)
	GRUPOD(0x06, asl)
	GRUPOD(0x46, lsr)
	GRUPOD(0x26, rol)
	GRUPOD(0x66, ror)
	OPM(0xE6, inc, zp, 5)
	OPM(0xF6, inc, zpx, 6)
	OPM(0xEE, inc, abs, 6)
	OPM(0xFE, inc, absx, 7)
	OPM(0xC6, dec, zp, 5)
	OPM(0xD6, dec, zpx, 6)
	OPM(0xCE, dec, abs, 6)
	OPM(0xDE, dec, absx, 7)
	case 0x4C:			/* JMP */
		A_abs;
		PC = (u16)d;
		FIN(3);
	case 0x6C:			/* JMP (indirecto): el octeto alto se lee de la misma página */
		A_abs;
		rmw_ant = leer(d);
		d = (d & 0xFF00) | ((d + 1) & 0xFF);
		PC = (u16)(rmw_ant | (leer(d) << 8));
		FIN(5);
	case 0x20:			/* JSR */
		A_abs;
		PC--;
		APILA(PC >> 8);
		APILA(PC);
		PC = (u16)d;
		FIN(6);
	case 0x60:			/* RTS */
		d = DESAPILA();
		d |= (u32)DESAPILA() << 8;
		PC = (u16)(d + 1);
		FIN(6);
	case 0x40:			/* RTI */
		p_reparte(DESAPILA());
		d = DESAPILA();
		d |= (u32)DESAPILA() << 8;
		PC = (u16)d;
		REINT(6);
	case 0x00:			/* BRK */
		PC++;
		APILA(PC >> 8);
		APILA(PC);
		APILA(p_compone() | 0x10);
		f_i = 4;
		PC = (u16)(prg_pg[3][0x1FFE] | (prg_pg[3][0x1FFF] << 8));
		FIN(7);
	case 0x48:			/* PHA */
		APILA(A);
		FIN(3);
	case 0x08:			/* PHP */
		APILA(p_compone() | 0x10);
		FIN(3);
	case 0x68:			/* PLA */
		A = DESAPILA();
		NZ(A);
		FIN(4);
	case 0x28:			/* PLP */
		p_reparte(DESAPILA());
		REINT(4);
	case 0xAA: X = A; NZ(A); FIN(2);		/* TAX */
	case 0xA8: Y = A; NZ(A); FIN(2);		/* TAY */
	case 0x8A: A = X; NZ(A); FIN(2);		/* TXA */
	case 0x98: A = Y; NZ(A); FIN(2);		/* TYA */
	case 0xBA: X = reg_s; NZ(X); FIN(2);		/* TSX */
	case 0x9A: reg_s = X; FIN(2);			/* TXS */
	case 0xE8: X++; NZ(X); FIN(2);			/* INX */
	case 0xC8: Y++; NZ(Y); FIN(2);			/* INY */
	case 0xCA: X--; NZ(X); FIN(2);			/* DEX */
	case 0x88: Y--; NZ(Y); FIN(2);			/* DEY */
	case 0x18: f_c = 0; FIN(2);			/* CLC */
	case 0x38: f_c = 1; FIN(2);			/* SEC */
	case 0x58: f_i = 0; REINT(2);			/* CLI */
	case 0x78: f_i = 4; FIN(2);			/* SEI */
	case 0xB8: f_v = 0; FIN(2);			/* CLV */
	case 0xD8: f_d = 0; FIN(2);			/* CLD */
	case 0xF8: f_d = 8; FIN(2);			/* SED */
	/* ---- las no oficiales ---- */
	GRUPOM(0x00, slo)
	GRUPOM(0x20, rla)
	GRUPOM(0x40, sre)
	GRUPOM(0x60, rra)
	GRUPOM(0xC0, dcp)
	GRUPOM(0xE0, isb)
	OPL(0xA7, lax, zp, 3)
	OPL(0xB7, lax, zpy, 4)
	OPL(0xAF, lax, abs, 4)
	OPL(0xBF, lax, absy, 4)
	OPL(0xA3, lax, indx, 6)
	OPL(0xB3, lax, indy, 5)
	OPS(0x87, A & X, zp, 3)		/* SAX */
	OPS(0x97, A & X, zpy, 4)
	OPS(0x8F, A & X, abs, 4)
	OPS(0x83, A & X, indx, 6)
	OPI(0x80, nop, 2) OPI(0x82, nop, 2) OPI(0x89, nop, 2) OPI(0xC2, nop, 2) OPI(0xE2, nop, 2)
	OPL(0x04, nop, zp, 3) OPL(0x44, nop, zp, 3) OPL(0x64, nop, zp, 3)
	OPL(0x14, nop, zpx, 4) OPL(0x34, nop, zpx, 4) OPL(0x54, nop, zpx, 4) OPL(0x74, nop, zpx, 4) OPL(0xD4, nop, zpx, 4) OPL(0xF4, nop, zpx, 4)
	OPL(0x0C, nop, abs, 4)
	OPL(0x1C, nop, absx, 4) OPL(0x3C, nop, absx, 4) OPL(0x5C, nop, absx, 4) OPL(0x7C, nop, absx, 4) OPL(0xDC, nop, absx, 4) OPL(0xFC, nop, absx, 4)
	case 0x0B:			/* ANC: AND y el acarreo como el bit 7 */
	case 0x2B:
		A &= OPB1();
		NZ(A);
		f_c = (u8)(A >> 7);
		FIN(2);
	case 0x4B:			/* ALR: AND y LSR */
		A &= OPB1();
		f_c = A & 1;
		A >>= 1;
		NZ(A);
		FIN(2);
	case 0xCB:			/* AXS: X = (A y X) - operando */
		o = OPB1();
		X &= A;
		f_c = (u8)(X >= o);
		X = (u8)(X - o);
		NZ(X);
		FIN(2);
	default:			/* lo demás (y los NOP de un octeto): no hace nada */
		FIN(2);
	}
rama_si: {
		/* a otra página: un ciclo más */
		u16 de = (u16)(PC + 1), a = (u16)(de + (int8_t)codigo(PC));

		PC = a;
		if ((de ^ a) & 0xFF00)
			t -= 3;
		FIN(3);
	}
fuera:
	/* un registro ha pedido que se miren las interrupciones (ha apartado el
	 * tiempo que quedaba): se ejecuta una instrucción más, como en la
	 * consola, y se miran */
	if (cpu_ap_fase == 1) {
		cpu_ap_fase = 2;
		cpu_aparte += t - 1;
		t = 1;
		goto despacha;
	}
	if (cpu_ap_fase == 2) {
		cpu_ap_fase = 0;
		t += cpu_aparte;
		cpu_aparte = 0;
		goto reint;
	}
	cpu_resto = t;
	reg_a = A;
	reg_x = X;
	reg_y = Y;
	reg_pc = PC;
}

/* ======================================================================
 * el cuadro (ppu.inc)
 * ====================================================================== */
/* el procesador corre «n» puntos, hasta el punto «punto_fin» de la línea. Si
 * en medio le toca un paso al secuenciador del sonido, se parte ahí */
static void corre_tramo(int n)
{
	for (;;) {
		int falta = PTS_PASO - fc_acc, pf, despues;

		if (falta > n) {
			fc_acc += n;
			cpu_correr(n);
			return;
		}
		pf = punto_fin;
		despues = n - falta;
		punto_fin = pf - despues;
		fc_acc = PTS_PASO;
		cpu_correr(falta);
		fc_acc = 0;
		apu_paso();
		punto_fin = pf;
		n = despues;
	}
}

/* el aviso del objeto 0 que quedaba pendiente en esta línea */
static void s0_vence(void)
{
	if (s0_punto >= 0) {
		ppu_status |= 0x40;
		s0_punto = -1;
	}
}

static void nes_cuadro(void)
{
	for (linea = 0; linea < 240; linea++) {
		ppu_dibuja();
		punto_fin = PUNTO_SALTO;
		corre_tramo(PUNTO_SALTO);
		s0_vence();
		if (ppu_mask & 0x18) {
			ppu_baja();
			map_linea();
		}
		punto_fin = PUNTOS_LINEA;
		corre_tramo(PUNTOS_LINEA - PUNTO_SALTO);
		apu_linea();
	}
	/* línea 240: nada. 241: empieza el retorno vertical (y la NMI) */
	corre_tramo(PUNTOS_LINEA);
	apu_linea();
	ppu_status |= 0x80;
	if (ppu_ctrl & 0x80)
		nmi_pend = 1;
	for (linea = 241; linea < 261; linea++) {
		corre_tramo(PUNTOS_LINEA);
		apu_linea();
	}
	/* línea 261: la de antes de la imagen */
	ppu_status &= 0x1F;
	s0_punto = -1;
	punto_fin = PUNTO_SALTO;
	corre_tramo(PUNTO_SALTO);
	if (ppu_mask & 0x18) {
		ppu_v = ppu_t;	/* el desplazamiento entero, de t a v */
		map_linea();
	}
	punto_fin = PUNTOS_LINEA;
	corre_tramo(PUNTOS_LINEA - PUNTO_SALTO);
	apu_linea();
	cuadros++;
}

/* ======================================================================
 * el sonido (apu.inc)
 * ====================================================================== */
static const u8 apu_dur[32] = { 10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14,
				12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30 };
static const u8 apu_ciclo[32] = { 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0,
				  0, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 1, 1, 1, 1, 1 };
static const u8 apu_tri[32] = { 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
				0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
static const u16 apu_ruido[16] = { 4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068 };
static const u16 apu_dmc[16] = { 428, 380, 340, 320, 286, 254, 226, 214, 190, 160, 142, 128, 106, 84, 72, 54 };

static void apu_reiniciar(void)
{
	memset(&can_p1, 0, sizeof can_p1);
	memset(&can_p2, 0, sizeof can_p2);
	memset(&can_tr, 0, sizeof can_tr);
	memset(&can_ru, 0, sizeof can_ru);
	dmc_periodo = dmc_nivel = dmc_dir0 = dmc_largo0 = dmc_dir = dmc_quedan = dmc_reg = dmc_bits = dmc_fase = 0;
	fc_acc = fc_paso = mu_acc = mu_cc = 0;
	dmc_ctrl = dmc_reserva = dmc_lleno = fc_modo = 0;
	can_p1.uno = 1;
	can_ru.sec = 1;
	can_ru.timer = 4;
	dmc_periodo = 428;
	irq_linea &= (u8)~3;
}

/* 4015h: qué canales siguen sonando y las interrupciones */
static u8 apu_estado(void)
{
	u8 r = 0;

	if (can_p1.len)
		r |= 1;
	if (can_p2.len)
		r |= 2;
	if (can_tr.len)
		r |= 4;
	if (can_ru.len)
		r |= 8;
	if (dmc_quedan)
		r |= 0x10;
	if (irq_linea & 1)
		r |= 0x40;
	if (irq_linea & 2)
		r |= 0x80;
	irq_linea &= (u8)~1;
	return r;
}

static void env0(struct canal *c, u32 v)
{
	c->halt = (v >> 5) & 1;
	c->cons = (v >> 4) & 1;
	c->vol = v & 15;
}

/* 4003h, 4007h y 400Bh: el periodo alto, la duración y la recarga */
static void dur(struct canal *c, u32 v)
{
	c->timer = (c->timer & ~0xFF00) | ((v & 7) << 8);	/* (el octeto 1 del periodo) */
	c->env_ini = 1;
	if (c->act)
		c->len = apu_dur[v >> 3];
}

static void apu_escribir(u32 dir, u8 val)
{
	u32 r = dir - 0x4000, v = val;
	struct canal *c;

	if (r > 0x17)
		return;
	if (r < 8) {
		c = r < 4 ? &can_p1 : &can_p2;
		switch (r & 3) {
		case 0:
			c->duty = v >> 6;
			env0(c, v);
			break;
		case 1:
			c->sw_en = v >> 7;
			c->sw_per = (v >> 4) & 7;
			c->sw_neg = (v >> 3) & 1;
			c->sw_sh = v & 7;
			c->sw_rel = 1;
			break;
		case 2:
			c->timer = (c->timer & ~0xFF) | v;
			break;
		case 3:
			c->sec = 0;
			dur(c, v);
			break;
		}
		return;
	}
	if (r < 12) {
		c = &can_tr;
		switch (r & 3) {
		case 0:
			c->halt = v >> 7;
			c->vol = v & 0x7F;
			break;
		case 2:
			c->timer = (c->timer & ~0xFF) | v;
			break;
		case 3:
			dur(c, v);
			break;
		}
		return;
	}
	if (r < 16) {
		c = &can_ru;
		switch (r & 3) {
		case 0:
			env0(c, v);
			break;
		case 2:
			c->duty = v >> 7;
			c->timer = apu_ruido[v & 15];
			break;
		case 3:
			c->env_ini = 1;
			if (c->act)
				c->len = apu_dur[v >> 3];
			break;
		}
		return;
	}
	switch (r) {
	case 0x10:
		dmc_ctrl = (u8)v;
		dmc_periodo = apu_dmc[v & 15];
		if (!(dmc_ctrl & 0x80))
			irq_linea &= (u8)~2;
		break;
	case 0x11:
		dmc_nivel = v & 0x7F;
		break;
	case 0x12:
		dmc_dir0 = (i32)((v << 6) + 0xC000);
		break;
	case 0x13:
		dmc_largo0 = (i32)((v << 4) + 1);
		break;
	case 0x15: {
		struct canal *cs[4] = { &can_p1, &can_p2, &can_tr, &can_ru };
		int k;

		irq_linea &= (u8)~2;
		for (k = 0; k < 4; k++) {
			cs[k]->act = v & 1;
			if (!(v & 1))
				cs[k]->len = 0;
			v >>= 1;
		}
		if (!(v & 1))
			dmc_quedan = 0;
		else if (!dmc_quedan) {
			dmc_dir = dmc_dir0;
			dmc_quedan = dmc_largo0;
			dmc_carga();
		}
		break;
	}
	case 0x17:
		fc_modo = (u8)v;
		if (v & 0x40)
			irq_linea &= (u8)~1;
		/* (corre_tramo ya había contado este tramo entero; si acaba en un
		 * paso, ese paso ya no toca) ...y ahora se cuenta desde aquí, menos
		 * lo que tarda en hacer efecto */
		fc_acc = (fc_acc == PTS_PASO ? PTS_PASO : 0) + t - 18;
		fc_paso = 0;
		if (v & 0x80) {
			apu_cuarto();
			apu_medio();
		}
		break;
	default:
		break;
	}
}

static void env(struct canal *c)
{
	if (c->env_ini) {
		c->env_ini = 0;
		c->env_niv = 15;
	} else if (c->env_div) {
		c->env_div--;
		return;
	} else if (c->env_niv)
		c->env_niv--;
	else if (c->halt)
		c->env_niv = 15;
	c->env_div = c->vol;
}

/* envolventes y contador lineal (cuatro veces por cuadro) */
static void apu_cuarto(void)
{
	env(&can_p1);
	env(&can_p2);
	env(&can_ru);
	if (can_tr.env_ini)
		can_tr.env_niv = can_tr.vol;
	else if (can_tr.env_niv)
		can_tr.env_niv--;
	if (!can_tr.halt)
		can_tr.env_ini = 0;
}

static void barrido(struct canal *c)
{
	if (!c->sw_div && c->sw_en && c->sw_sh && c->timer >= 8) {
		i32 v = c->timer, d = v >> c->sw_sh;

		if (c->sw_neg) {
			v = v - d - c->uno;
			if (v < 0)
				v = 0;
			c->timer = v;
		} else if (v + d <= 0x7FF)
			c->timer = v + d;
	}
	if (c->sw_div && !c->sw_rel) {
		c->sw_div--;
		return;
	}
	c->sw_div = c->sw_per;
	c->sw_rel = 0;
}

/* duraciones y barridos (dos veces por cuadro) */
static void apu_medio(void)
{
	struct canal *cs[4] = { &can_p1, &can_p2, &can_tr, &can_ru };
	int k;

	for (k = 0; k < 4; k++)
		if (!cs[k]->halt && cs[k]->len)
			cs[k]->len--;
	barrido(&can_p1);
	barrido(&can_p2);
}

/* un paso del secuenciador (lo llama corre_tramo cada 7.457 ciclos) */
static void apu_paso(void)
{
	i32 p = fc_paso;

	if (!(fc_modo & 0x80)) {
		apu_cuarto();
		if (p & 1)
			apu_medio();
		if (p == 3 && !(fc_modo & 0x40))
			irq_linea |= 1;	/* fin de la secuencia: interrupción */
		p = (p + 1) & 3;
	} else {
		if (p != 3) {
			apu_cuarto();
			if (p == 1 || p == 4)
				apu_medio();
		}
		if (++p >= 5)
			p = 0;
	}
	fc_paso = p;
}

/* un bit del canal de muestras (modulación delta de 1 bit). Los octetos
 * pasan por uno de reserva, que se vuelve a llenar en cuanto queda libre */
static void dmc_bit(void)
{
	if (!dmc_bits) {
		if (!dmc_lleno)
			return;
		dmc_reg = dmc_reserva;
		dmc_bits = 8;
		dmc_lleno = 0;
		dmc_carga();
	}
	if (dmc_reg & 1) {
		if (dmc_nivel <= 125)
			dmc_nivel += 2;
	} else if (dmc_nivel >= 2)
		dmc_nivel -= 2;
	dmc_reg = (i32)((u32)dmc_reg >> 1);
	dmc_bits--;
}

/* si el octeto de reserva está libre y quedan, lee otro de la memoria del
 * cartucho; con el último vuelve a empezar o avisa con una interrupción */
static void dmc_carga(void)
{
	u32 d;

	if (dmc_lleno || !dmc_quedan)
		return;
	d = (u32)dmc_dir & 0xFFFF;
	dmc_reserva = leer(d < 0x6000 ? (d | 0x8000) : d);	/* (de 8000h en adelante, siempre) */
	dmc_lleno = 1;
	dmc_dir = (i32)(((d + 1) | 0x8000) & 0xFFFF);
	if (--dmc_quedan)
		return;
	if (dmc_ctrl & 0x40) {
		dmc_dir = dmc_dir0;
		dmc_quedan = dmc_largo0;
	} else if (dmc_ctrl & 0x80)
		irq_linea |= 2;
}

/* avanza un canal de pulsos y da su salida */
static i32 pulso(struct canal *c)
{
	i32 per = c->timer, f, s;

	if (per < 8 || !c->len)
		return 0;
	if (!c->sw_neg && per + (per >> c->sw_sh) > 0x7FF)
		return 0;	/* el barrido hacia arriba que se sale lo calla */
	per = (per + 1) << 9;
	f = c->fase + (i32)cic_muestra;
	s = c->sec;
	while (f >= per) {
		f -= per;
		s++;
	}
	s &= 7;
	c->sec = s;
	c->fase = f;
	if (!apu_ciclo[c->duty * 8 + s])
		return 0;
	return c->cons ? c->vol : c->env_niv;
}

/* una muestra: avanza cada canal y mezcla */
static void apu_muestra(void)
{
	i32 m = (pulso(&can_p1) + pulso(&can_p2)) * 296, per, f, s, v;
	struct canal *c;

	/* el triángulo */
	c = &can_tr;
	per = c->timer;
	if (per >= 2 && c->len && c->env_niv) {	/* (más agudo de lo que se oye: quieto) */
		per = (per + 1) << 8;
		f = c->fase + (i32)cic_muestra;
		s = c->sec;
		while (f >= per) {
			f -= per;
			s++;
		}
		c->sec = s & 31;
		c->fase = f;
	}
	m += apu_tri[c->sec] * 335;
	/* el ruido */
	c = &can_ru;
	per = c->timer << 8;
	f = c->fase + (i32)cic_muestra;
	s = c->sec;
	while (f >= per) {
		i32 b;

		f -= per;
		b = (s ^ (s >> (c->duty ? 6 : 1))) & 1;	/* el registro de 15 bits se desplaza */
		s = (s >> 1) | (b << 14);
	}
	c->sec = s;
	c->fase = f;
	if (!(s & 1) && c->len)
		m += (c->cons ? c->vol : c->env_niv) * 194;
	/* las muestras */
	if (dmc_lleno || dmc_bits) {
		f = dmc_fase + (i32)cic_muestra;
		per = dmc_periodo << 8;
		while (f >= per) {
			f -= per;
			dmc_bit();
		}
		dmc_fase = f;
	}
	m += dmc_nivel * 132;
	/* fuera la componente continua y a 16 bits (en Hispa-386, a 8: >> 7) */
	v = ((m << 8) - mu_cc) >> 9;
	mu_cc += v;
	m -= mu_cc >> 8;
	m *= 2;
	if (m > 32767)
		m = 32767;
	if (m < -32768)
		m = -32768;
	if (apu_n < APU_MAX)
		apu_buf[apu_n++] = (c_i16)m;
}

/* el tiempo de una línea de imagen: las muestras que tocan (5.369.319 puntos
 * por segundo; «snd_hz» muestras por segundo) */
static void apu_linea(void)
{
	mu_acc += PUNTOS_LINEA * (i32)snd_hz;
	while (mu_acc >= 5369319) {
		mu_acc -= 5369319;
		apu_muestra();
	}
}

/* ======================================================================
 * los cartuchos (mapas.inc)
 * ====================================================================== */
#define ESP_H 0
#define ESP_V 1
#define ESP_UNA0 2
#define ESP_UNA1 3
#define ESP_CUATRO 4
static const u8 esp_tabla[20] = { 0, 0, 1, 1, 0, 1, 0, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0, 1, 2, 3 };

static void map_nada_e(u32 d, u8 v) { (void)d; (void)v; }
static void map_nada(void) {}

/* los bancos se cuentan desde 0 y dan la vuelta si se piden más de los que
 * hay (los negativos cuentan desde el final: -1 es el último) */
static void prg_8k(int trozo, i32 banco)
{
	if (banco < 0)
		banco += (i32)rom_prg_n;
	prg_pg[trozo & 3] = rom_prg + (((u32)banco % rom_prg_n) << 13);
}

static void prg_16k(int trozo, i32 banco)
{
	prg_8k(trozo * 2, banco * 2);
	prg_8k(trozo * 2 + 1, banco * 2 + 1);
}

static void chr_1k(int trozo, u32 banco)
{
	chr_pg[trozo & 7] = (u8 *)(uintptr_t)(rom_chr + ((banco % rom_chr_n) << 10));
}

static void chr_nk(int trozo, int n, u32 banco)
{
	while (n--)
		chr_1k(trozo++, banco++);
}

static void espejo(u32 e)
{
	int i;

	for (i = 0; i < 4; i++)
		nt_pg[i] = nt_ram + ((u32)esp_tabla[e * 4 + i] << 10);
}

/* el programa entero a la vista (16 KB repetidos, o los primeros 32) y los
 * ocho primeros KB de dibujos */
static void todo_fijo(void)
{
	int i;

	for (i = 0; i < 4; i++)
		prg_8k(i, i);
	chr_nk(0, 8, 0);
}

/* ---- 0: nada que cambiar ---- */
static void m0_ini(void) { todo_fijo(); }

/* ---- 2: el banco de 16 KB de 8000h ---- */
static void m2_w(u32 d, u8 v) { (void)d; prg_16k(0, v); }
static void m2_ini(void)
{
	todo_fijo();
	prg_16k(1, -1);
	map_escribir = m2_w;
}

/* ---- 3: el banco de dibujos de 8 KB ---- */
static void m3_w(u32 d, u8 v) { (void)d; chr_nk(0, 8, (u32)v << 3); }
static void m3_ini(void)
{
	todo_fijo();
	map_escribir = m3_w;
}

/* ---- 7: 32 KB de programa y una sola tabla de nombres ---- */
static void m7_w(u32 d, u8 v)
{
	(void)d;
	prg_16k(0, (v & 7) * 2);
	prg_16k(1, (v & 7) * 2 + 1);
	espejo(ESP_UNA0 + ((v >> 4) & 1));
}
static void m7_ini(void)
{
	todo_fijo();
	map_escribir = m7_w;
	m7_w(0, 0);
}

/* ---- 66: 32 KB de programa y 8 KB de dibujos ---- */
static void m66_w(u32 d, u8 v)
{
	(void)d;
	prg_16k(0, ((v >> 4) & 3) * 2);
	prg_16k(1, ((v >> 4) & 3) * 2 + 1);
	chr_nk(0, 8, (u32)(v & 3) << 3);
}
static void m66_ini(void)
{
	todo_fijo();
	map_escribir = m66_w;
}

/* ---- 1: registro en serie ---- */
static void m1_pone(void)
{
	static const u8 esp[4] = { ESP_UNA0, ESP_UNA1, ESP_V, ESP_H };
	u32 ctl = m1_reg[0], mitad = 0, b;

	if (rom_espejo != ESP_CUATRO)
		espejo(esp[ctl & 3]);
	/* los dibujos: 8 KB o dos de 4 KB */
	if (!(ctl & 0x10))
		chr_nk(0, 8, (m1_reg[1] & 0x1E) << 2);
	else {
		chr_nk(0, 4, m1_reg[1] << 2);
		chr_nk(4, 4, m1_reg[2] << 2);
	}
	/* el programa: en los cartuchos de 512 KB, el bit 4 del banco de
	 * dibujos elige la mitad */
	if (rom_prg_n > 32)
		mitad = m1_reg[1] & 0x10;
	b = m1_reg[3] & 0x0F;
	switch ((ctl >> 2) & 3) {
	case 0:
	case 1:			/* 32 KB */
		b = (b & 0x0E) | mitad;
		prg_16k(0, (i32)b);
		prg_16k(1, (i32)b + 1);
		break;
	case 3:			/* se cambia 8000h, el último en C000h */
		prg_16k(0, (i32)(b | mitad));
		prg_16k(1, rom_prg_n >= 32 ? (i32)(0x0F | mitad) : -1);
		break;
	case 2:			/* el primero en 8000h, se cambia C000h */
		prg_16k(1, (i32)(b | mitad));
		prg_16k(0, (i32)mitad);
		break;
	}
}
static void m1_w(u32 d, u8 v)
{
	if (v & 0x80) {
		/* bit 7: empezar de nuevo */
		m1_serie = m1_cuenta = 0;
		m1_reg[0] |= 0x0C;
		m1_pone();
		return;
	}
	m1_serie |= (u32)(v & 1) << m1_cuenta;
	if (++m1_cuenta < 5)
		return;
	m1_reg[(d >> 13) & 3] = m1_serie;	/* el quinto: al registro que diga la dirección */
	m1_serie = m1_cuenta = 0;
	m1_pone();
}
static void m1_ini(void)
{
	m1_serie = m1_cuenta = 0;
	m1_reg[0] = 0x0C;	/* control: último banco fijo en C000h */
	m1_reg[1] = m1_reg[2] = m1_reg[3] = 0;
	map_escribir = m1_w;
	m1_pone();
}

/* ---- 4: bancos de 8 KB y contador de líneas ---- */
static void m4_pone(void)
{
	int c = (m4_sel & 0x40) ? 2 : 0, s, i;

	/* el programa */
	prg_8k(c, m4_reg[6]);
	prg_8k(c ^ 2, -2);
	prg_8k(1, m4_reg[7]);
	prg_8k(3, -1);
	/* los dibujos: dos de 2 KB y cuatro de 1 KB (o al revés) */
	s = (m4_sel & 0x80) ? 4 : 0;
	chr_nk(s, 2, m4_reg[0] & 0xFE);
	chr_nk(s + 2, 2, m4_reg[1] & 0xFE);
	s ^= 4;
	for (i = 0; i < 4; i++)
		chr_1k(s + i, m4_reg[2 + i]);
}
static void m4_w(u32 d, u8 v)
{
	switch ((((d >> 13) & 3) << 1) | (d & 1)) {
	case 0:
		m4_sel = v;
		m4_pone();
		break;
	case 1:
		m4_reg[m4_sel & 7] = v;
		m4_pone();
		break;
	case 2:
		if (rom_espejo != ESP_CUATRO)
			espejo((v & 1) ^ 1);
		break;
	case 4:
		m4_tope = v;
		break;
	case 5:
		m4_rec = 1;
		break;
	case 6:
		m4_irq = 0;
		irq_linea &= (u8)~4;
		break;
	case 7:
		m4_irq = 1;
		break;
	default:
		break;
	}
}
/* una línea de imagen más */
static void m4_lin(void)
{
	if (!m4_rec && m4_cnt)
		m4_cnt--;
	else {
		m4_cnt = m4_tope;
		m4_rec = 0;
	}
	if (!m4_cnt && m4_irq)
		irq_linea |= 4;
}
static void m4_ini(void)
{
	memset(m4_reg, 0, sizeof m4_reg);
	m4_sel = m4_tope = m4_cnt = m4_rec = m4_irq = 0;
	m4_reg[7] = 1;
	map_escribir = m4_w;
	map_linea = m4_lin;
	m4_pone();
}

static const struct { u32 n; void (*ini)(void); const char *nombre; } map_lista[] = {
	{ 0, m0_ini, "NROM" }, { 1, m1_ini, "MMC1" }, { 2, m2_ini, "UxROM" }, { 3, m3_ini, "CNROM" },
	{ 4, m4_ini, "MMC3" }, { 7, m7_ini, "AxROM" }, { 66, m66_ini, "GxROM" },
};
#define MAP_N ((int)(sizeof map_lista / sizeof map_lista[0]))
static const char *map_nombre;

static void nes_reset(void)
{
	map_escribir = map_nada_e;
	map_linea = map_nada;
	irq_linea &= (u8)~4;
	espejo(rom_espejo);
	map_ini();
	ppu_reiniciar();
	apu_reiniciar();
	cpu_reiniciar();
}

/* enciende la consola (la ROM, ya puesta) */
static void nes_arrancar(void)
{
	memset(ram, 0, sizeof ram);
	memset(sram, 0, sizeof sram);
	memset(nt_ram, 0, sizeof nt_ram);
	memset(pal, 0, sizeof pal);
	memset(pal_vis, 0, sizeof pal_vis);
	memset(oam, 0, sizeof oam);
	memset(chr_ram, 0, sizeof chr_ram);
	memset(lin_buf, 0, sizeof lin_buf);
	memset(spr_buf, 0, sizeof spr_buf);
	memset(imagen, 0, sizeof imagen);
	chr_es_ram = rom_chr_n == 0;
	if (chr_es_ram) {
		rom_chr = chr_ram;
		rom_chr_n = 8;
	}
	cuadros = 0;
	linea = 0;
	bus = rmw_ant = 0;
	apu_n = 0;
	nes_reset();
}

/* ======================================================================
 * la interfaz (consola.h)
 * ====================================================================== */
/* los 64 colores de la consola en rojo, verde y azul (tools/hispanes_paleta.py) */
static const u32 nes_rgb[64] = {
	0x6F6F6F, 0x0031C3, 0x180AE9, 0x5500DF, 0x8300A7, 0x99004C, 0x930000, 0x732500,
	0x3E4A00, 0x006500, 0x007100, 0x006B07, 0x005474, 0x000000, 0x000000, 0x000000,
	0xB5B5B5, 0x0068FF, 0x4939FF, 0x9411FF, 0xCE00FD, 0xEB0789, 0xE32A00, 0xBA5900,
	0x778600, 0x29A900, 0x00B800, 0x00B036, 0x0093BB, 0x000000, 0x000000, 0x000000,
	0xFFFFFF, 0x52B5FF, 0x9788FF, 0xDF64FF, 0xFF54FF, 0xFF5DD4, 0xFF7B50, 0xFFA600,
	0xC3D200, 0x7AF300, 0x3BFF00, 0x19FA86, 0x22DEFF, 0x575757, 0x000000, 0x000000,
	0xFFFFFF, 0xBAE1FF, 0xD5CFFF, 0xF2C1FF, 0xFFBBFF, 0xFFBEED, 0xFFCAB9, 0xFFDB8E,
	0xE7EC77, 0xC9FA7D, 0xB1FF9D, 0xA5FDCE, 0xA8F2FF, 0xBCBCBC, 0x000000, 0x000000,
};

/* un texto pequeño, sin la biblioteca de C */
static int pon(char *d, int k, int cabe, const char *s)
{
	while (*s && k < cabe - 1)
		d[k++] = *s++;
	if (cabe > 0)
		d[k < cabe ? k : cabe - 1] = 0;
	return k;
}
static int pon_n(char *d, int k, int cabe, u32 n)
{
	char t[12];
	int i = 11;

	t[i] = 0;
	do
		t[--i] = (char)('0' + n % 10);
	while ((n /= 10) && i > 0);
	return pon(d, k, cabe, t + i);
}

#define ROM_MAX (3u * 1024 * 1024)

static int cargar(const c_u8 *rom, c_u32 largo, char *error, int cabe)
{
	u32 prg_n, chr_n, b6, mapa, tprg, tchr, base;
	int i, k;

	if (largo < 16 || rom[0] != 'N' || rom[1] != 'E' || rom[2] != 'S' || rom[3] != 0x1A || !rom[4]) {
		pon(error, 0, cabe, "Este archivo no es una ROM en formato iNES (.NES).");
		return 1;
	}
	prg_n = (u32)rom[4] * 2;	/* (de 8 KB) */
	chr_n = (u32)rom[5] * 8;	/* (de 1 KB; 0: son RAM) */
	b6 = rom[6];
	mapa = b6 >> 4;
	/* las cabeceras antiguas tienen basura detrás: entonces solo vale el octeto 6 */
	if (!(rom[12] | rom[13] | rom[14] | rom[15]))
		mapa |= rom[7] & 0xF0;
	for (i = 0; i < MAP_N; i++)
		if (map_lista[i].n == mapa)
			break;
	if (i == MAP_N) {
		k = pon(error, 0, cabe, "El cartucho es del tipo ");
		k = pon_n(error, k, cabe, mapa);
		pon(error, k, cabe, ", que Hispa-Nes aún no tiene.");
		return 1;
	}
	tprg = prg_n << 13;
	tchr = chr_n << 10;
	if (tprg + tchr > ROM_MAX) {
		pon(error, 0, cabe, "El cartucho es demasiado grande (Hispa-Nes admite hasta 3 MB).");
		return 1;
	}
	base = 16 + ((b6 & 4) ? 512 : 0);
	if (largo < base + tprg + tchr) {
		pon(error, 0, cabe, "El archivo está cortado: le falta parte del cartucho que dice su cabecera.");
		return 1;
	}
	rom_mapa = mapa;
	map_ini = map_lista[i].ini;
	map_nombre = map_lista[i].nombre;
	rom_espejo = (b6 & 8) ? ESP_CUATRO : (b6 & 1);
	rom_bateria = (b6 >> 1) & 1;
	rom_entren = (b6 >> 2) & 1;
	rom_entrenador = rom_entren ? rom + 16 : 0;
	rom_prg = rom + base;
	rom_prg_n = prg_n;
	rom_chr = rom + base + tprg;
	rom_chr_n = chr_n;
	rom_largo_prg = tprg;
	rom_largo_chr = tchr;
	nes_arrancar();
	/* el «trainer»: 512 octetos en 7000h */
	if (rom_entren)
		memcpy(sram + 0x1000, rom_entrenador, 512);
	cargado = 1;
	return 0;
}

static void reiniciar(void)
{
	if (cargado)
		nes_reset();
}

static void cuadro(c_u32 m1, c_u32 m2)
{
	int j;

	if (!cargado)
		return;
	/* los botones: bit 0 A, 1 B, 2 Select, 3 Start, 4 arriba, 5 abajo, 6 izquierda, 7 derecha */
	for (j = 0; j < 2; j++) {
		c_u32 m = j ? m2 : m1;

		pad_estado[j] = (u8)(((m & CB_A) ? 1 : 0) | ((m & CB_B) ? 2 : 0) | ((m & CB_SELECT) ? 4 : 0) | ((m & CB_START) ? 8 : 0) |
				     ((m & CB_ARRIBA) ? 16 : 0) | ((m & CB_ABAJO) ? 32 : 0) | ((m & CB_IZQ) ? 64 : 0) | ((m & CB_DER) ? 128 : 0));
	}
	nes_cuadro();
}

static const c_u32 *imagen_f(void)
{
	int i;

	for (i = 0; i < 256 * 240; i++)
		imagen_rgb[i] = nes_rgb[imagen[i] & 63];
	return imagen_rgb;
}

static const c_u8 *puntos(void) { return imagen; }
static c_u32 hz_mil(void) { return 60099; }

static void sonido_hz(c_u32 hz)
{
	if (hz < 8000)
		hz = 8000;
	if (hz > 48000)
		hz = 48000;
	snd_hz = hz;
	cic_muestra = 1789773u * 256 / hz;
}

static int sonido(c_i16 *d, int cabe)
{
	int n = apu_n < cabe ? apu_n : cabe;

	memcpy(d, apu_buf, (unsigned)n * sizeof *d);
	if (n < apu_n)
		memmove(apu_buf, apu_buf + n, (unsigned)(apu_n - n) * sizeof *d);
	apu_n -= n;
	return n;
}

static c_u8 *pila(c_u32 *largo)
{
	if (!cargado || !rom_bateria) {
		if (largo)
			*largo = 0;
		return 0;
	}
	if (largo)
		*largo = sizeof sram;
	return sram;
}

static c_u32 pila_cambios(void) { return sram_cambios; }
static int opcion(const char *clave, int valor) { (void)clave; (void)valor; return 0; }

static const char *descripcion(void)
{
	static char t[96];
	int k;

	if (!cargado)
		return "";
	k = pon(t, 0, sizeof t, "tipo ");
	k = pon_n(t, k, sizeof t, rom_mapa);
	k = pon(t, k, sizeof t, " (");
	k = pon(t, k, sizeof t, map_nombre);
	k = pon(t, k, sizeof t, "), ");
	k = pon_n(t, k, sizeof t, rom_largo_prg >> 10);
	k = pon(t, k, sizeof t, " KB");
	if (rom_largo_chr) {
		k = pon(t, k, sizeof t, " + ");
		k = pon_n(t, k, sizeof t, rom_largo_chr >> 10);
		k = pon(t, k, sizeof t, " KB");
	} else
		k = pon(t, k, sizeof t, " (dibujos en RAM)");
	if (rom_bateria)
		pon(t, k, sizeof t, ", con pila");
	return t;
}

c_u8 nes_ram(c_u16 dir) { return ram[dir & 0x7FF]; }
const c_u8 *nes_ram_entera(void) { return ram; }
const c_u8 *nes_sram(void) { return sram; }
void nes_pon_pc(c_u16 pc) { reg_pc = pc; }

const struct consola consola_nes = {
	.nombre = "Hispa-Nes",
	.extension = "NES",
	.an = 256,
	.al = 240,
	.cargar = cargar,
	.reiniciar = reiniciar,
	.cuadro = cuadro,
	.imagen = imagen_f,
	.puntos = puntos,
	.hz_mil = hz_mil,
	.sonido_hz = sonido_hz,
	.sonido = sonido,
	.pila = pila,
	.pila_cambios = pila_cambios,
	.opcion = opcion,
	.descripcion = descripcion,
};
