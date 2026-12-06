/* z80.c - (CONSOLAS) el procesador Z80 de Hispa-System (z80.h), traducido a
 * C de programas/comun/z80.inc. Escrito, como aquel, desde la documentación
 * pública del Z80 (el manual del fabricante del procesador: instrucciones,
 * banderas y ciclos) y los documentos públicos de lo que hace sin estar
 * documentado. Los ciclos, el registro R, el «MEMPTR» y los momentos en los
 * que se miran las interrupciones son los del de Hispa-386, para que las
 * dos consolas den, cuadro a cuadro, lo mismo.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "z80.h"

struct z80 Z;
int z80_t;
c_u8 *z80_lee[64], *z80_esc[64];
void (*z80_fuera)(c_u16 dir, c_u8 v);
c_u8 (*z80_in)(c_u16 puerto);
void (*z80_out)(c_u16 puerto, c_u8 v);
c_u16 z80_trampa;		/* (Hispa-Spectrum) parar al llegar el PC aquí (0: nunca) */
int z80_atrapado;
c_u8 z80_lento[64];		/* (Hispa-Spectrum) los trozos de 1 KB con contención */
void (*z80_contiende)(int k);
int z80_acceso;			/* los accesos a la memoria de la instrucción de ahora */

#define F_S 0x80
#define F_Z 0x40
#define F_Y 0x20
#define F_H 0x10
#define F_X 0x08
#define F_P 0x04
#define F_N 0x02
#define F_C 0x01

#define A Z.af.b.h
#define F Z.af.b.l
#define B Z.bc.b.h
#define C Z.bc.b.l
#define D Z.de.b.h
#define E Z.de.b.l
#define H Z.hl.b.h
#define L Z.hl.b.l

static c_u8 sz53[256], sz53p[256];

void z80_tablas(void)
{
	int i, k, p;

	for (i = 0; i < 256; i++) {
		sz53[i] = (c_u8)((i & (F_S | F_Y | F_X)) | (i ? 0 : F_Z));
		for (p = 0, k = i; k; k >>= 1)
			p ^= k & 1;
		sz53p[i] = (c_u8)(sz53[i] | (p ? 0 : F_P));
	}
}

void z80_reiniciar(void)
{
	c_u8 irq = Z.irq, nmi = Z.nmi;

	memset(&Z, 0, sizeof Z);
	Z.irq = irq;
	Z.nmi = nmi;
	Z.af.w = 0xFFFF;
	Z.sp = 0xDFF0;
}

/* ---- la memoria ---- */
static inline c_u8 rd(c_u16 a)
{
	if (z80_lento[a >> 10])
		z80_contiende(z80_acceso);
	z80_acceso++;
	return z80_lee[a >> 10][a & 0x3FF];
}
static inline void wr(c_u16 a, c_u8 v)
{
	c_u8 *p = z80_esc[a >> 10];

	if (z80_lento[a >> 10])
		z80_contiende(z80_acceso);
	z80_acceso++;

	if (p)
		p[a & 0x3FF] = v;
	else
		z80_fuera(a, v);
}
static inline c_u8 f8(void) { return rd(Z.pc++); }
static inline c_u16 f16(void)
{
	c_u16 v = f8();

	return (c_u16)(v | f8() << 8);
}
static inline c_u16 rd16(c_u16 a) { return (c_u16)(rd(a) | rd((c_u16)(a + 1)) << 8); }
static inline void wr16(c_u16 a, c_u16 v)
{
	wr(a, (c_u8)v);
	wr((c_u16)(a + 1), (c_u8)(v >> 8));
}
static inline void push(c_u16 v)
{
	Z.sp--;
	wr(Z.sp, (c_u8)(v >> 8));
	Z.sp--;
	wr(Z.sp, (c_u8)v);
}
static inline c_u16 pop(void)
{
	c_u16 v = rd16(Z.sp);

	Z.sp += 2;
	return v;
}

/* ---- operaciones de 8 bits ---- */
static void alu(int op, c_u8 v)
{
	int a = A, r;

	switch (op) {
	case 0:		/* ADD */
	case 1:		/* ADC */
		r = a + v + (op == 1 ? (F & F_C) : 0);
		A = (c_u8)r;
		F = (c_u8)(sz53[r & 0xFF] | ((a ^ v ^ r) & F_H) | ((~(a ^ v) & (a ^ r) & 0x80) >> 5) | ((r >> 8) & 1));
		break;
	case 2:		/* SUB */
	case 3:		/* SBC */
	case 7:		/* CP */
		r = a - v - (op == 3 ? (F & F_C) : 0);
		F = (c_u8)(sz53[r & 0xFF] | ((a ^ v ^ r) & F_H) | (((a ^ v) & (a ^ r) & 0x80) >> 5) | ((r >> 8) & 1) | F_N);
		if (op == 7)
			F = (c_u8)((F & ~(F_Y | F_X)) | (v & (F_Y | F_X)));	/* 3 y 5: del operando */
		else
			A = (c_u8)r;
		break;
	case 4:		/* AND */
		A &= v;
		F = (c_u8)(sz53p[A] | F_H);
		break;
	case 5:		/* XOR */
		A ^= v;
		F = sz53p[A];
		break;
	default:	/* OR */
		A |= v;
		F = sz53p[A];
		break;
	}
}

static c_u8 inc8(c_u8 v)
{
	c_u8 r = (c_u8)(v + 1);

	F = (c_u8)((F & F_C) | sz53[r] | ((r & 0x0F) == 0 ? F_H : 0) | (r == 0x80 ? F_P : 0));
	return r;
}

static c_u8 dec8(c_u8 v)
{
	c_u8 r = (c_u8)(v - 1);

	F = (c_u8)((F & F_C) | sz53[r] | F_N | ((r & 0x0F) == 0x0F ? F_H : 0) | (r == 0x7F ? F_P : 0));
	return r;
}

static c_u16 add16(c_u16 a, c_u16 b)
{
	unsigned r = (unsigned)a + b;

	Z.wz = (c_u16)(a + 1);
	F = (c_u8)((F & (F_S | F_Z | F_P)) | (((a ^ b ^ r) >> 8) & F_H) | ((r >> 16) & 1) | ((r >> 8) & (F_Y | F_X)));
	return (c_u16)r;
}

static void adc16(c_u16 b, int resta)
{
	unsigned a = Z.hl.w, c = F & F_C, r;
	unsigned v;

	Z.wz = (c_u16)(a + 1);
	if (resta) {
		r = a - b - c;
		v = ((a ^ b) & (a ^ r) & 0x8000) >> 13;
	} else {
		r = a + b + c;
		v = (~(a ^ b) & (a ^ r) & 0x8000) >> 13;
	}
	F = (c_u8)(((r >> 8) & (F_S | F_Y | F_X)) | (((a ^ b ^ r) >> 8) & F_H) | v | ((r >> 16) & 1) | (resta ? F_N : 0) |
		   ((r & 0xFFFF) ? 0 : F_Z));
	Z.hl.w = (c_u16)r;
}

/* los giros y desplazamientos de CB */
static c_u8 rot(int k, c_u8 v)
{
	int c;
	c_u8 r;

	switch (k) {
	case 0: c = v >> 7; r = (c_u8)(v << 1 | c); break;			/* RLC */
	case 1: c = v & 1; r = (c_u8)(v >> 1 | c << 7); break;			/* RRC */
	case 2: c = v >> 7; r = (c_u8)(v << 1 | (F & F_C)); break;		/* RL */
	case 3: c = v & 1; r = (c_u8)(v >> 1 | (F & F_C) << 7); break;		/* RR */
	case 4: c = v >> 7; r = (c_u8)(v << 1); break;				/* SLA */
	case 5: c = v & 1; r = (c_u8)((v >> 1) | (v & 0x80)); break;		/* SRA */
	case 6: c = v >> 7; r = (c_u8)(v << 1 | 1); break;			/* SLL */
	default: c = v & 1; r = (c_u8)(v >> 1); break;				/* SRL */
	}
	F = (c_u8)(sz53p[r] | c);
	return r;
}

/* BIT: «m» la máscara; «x» lo que va a las banderas 3 y 5 */
static void bit(c_u8 v, c_u8 m, c_u8 x)
{
	c_u8 r = v & m, f = (c_u8)((F & F_C) | F_H | (x & (F_Y | F_X)));

	if (!r)
		f |= F_Z | F_P;
	else
		f |= r & F_S;
	F = f;
}

/* las banderas de las de bloque de entrada y salida */
static void es_banderas(c_u8 v, c_u8 k, int acarreo)
{
	c_u8 f = sz53[B];

	f |= (v >> 6) & F_N;
	if (acarreo)
		f |= F_H | F_C;
	f |= sz53p[(k & 7) ^ B] & F_P;
	F = f;
}

static int cond(int c)
{
	switch (c) {
	case 0: return !(F & F_Z);
	case 1: return F & F_Z;
	case 2: return !(F & F_C);
	case 3: return F & F_C;
	case 4: return !(F & F_P);
	case 5: return F & F_P;
	case 6: return !(F & F_S);
	default: return F & F_S;
	}
}

/* los registros por su número (0 B, 1 C, 2 D, 3 E, 4 H, 5 L, 7 A); con el
 * prefijo p (1 DD, 2 FD), H y L son las mitades de IX o IY */
static inline c_u8 *r8(int i, int p)
{
	switch (i) {
	case 0: return &B;
	case 1: return &C;
	case 2: return &D;
	case 3: return &E;
	case 4: return p == 0 ? &H : p == 1 ? &Z.ix.b.h : &Z.iy.b.h;
	case 5: return p == 0 ? &L : p == 1 ? &Z.ix.b.l : &Z.iy.b.l;
	default: return &A;
	}
}
static inline c_u16 *xy(int p) { return p == 0 ? &Z.hl.w : p == 1 ? &Z.ix.w : &Z.iy.w; }

/* (HL), o (IX+d) / (IY+d) con el prefijo */
static inline c_u16 dir_m(int p)
{
	c_u16 a;

	if (!p)
		return Z.hl.w;
	a = (c_u16)(*xy(p) + (signed char)f8());
	Z.wz = a;
	return a;
}

/* ¿la instrucción «op» cambia con DD y FD? (si no, el prefijo son cuatro
 * ciclos y la instrucción tal cual) */
static int con_prefijo(int op)
{
	int d = (op >> 3) & 7, s = op & 7;

	if (op >= 0x40 && op < 0x80)
		return op != 0x76 && (d == 6 || s == 6 || d == 4 || d == 5 || s == 4 || s == 5);
	if (op >= 0x80 && op < 0xC0)
		return s == 6 || s == 4 || s == 5;
	if (op < 0x40 && (s == 4 || s == 5 || s == 6))
		return d == 6 || d == 4 || d == 5;
	switch (op) {
	case 0x21: case 0x22: case 0x2A: case 0x23: case 0x2B: case 0x09: case 0x19: case 0x29: case 0x39:
	case 0xE1: case 0xE5: case 0xE3: case 0xE9: case 0xF9: case 0xCB:
		return 1;
	}
	return 0;
}

/* lo que hace una instrucción al acabar: seguir, mirar las interrupciones
 * (si un puerto lo pide) o salir del tramo (HALT) */
#define SIGUE 0
#define MIRA 1
#define SALE 2

/* tras una salida a un puerto */
static inline int tras_out(void)
{
	if (Z.mira) {
		Z.mira = 0;
		return MIRA;
	}
	return SIGUE;
}

static int cb(void)
{
	int op = f8(), k = op >> 6, o = (op >> 3) & 7, r = op & 7;
	c_u8 v;

	Z.r++;
	v = r == 6 ? rd(Z.hl.w) : *r8(r, 0);
	if (k == 1) {
		bit(v, (c_u8)(1 << o), r == 6 ? (c_u8)(Z.wz >> 8) : v);
		z80_t -= r == 6 ? 12 : 8;
		return SIGUE;
	}
	if (k == 0)
		v = rot(o, v);
	else if (k == 2)
		v &= (c_u8)~(1 << o);
	else
		v |= (c_u8)(1 << o);
	if (r == 6) {
		wr(Z.hl.w, v);
		z80_t -= 15;
	} else {
		*r8(r, 0) = v;
		z80_t -= 8;
	}
	return SIGUE;
}

/* DDCB d op y FDCB d op */
static int xcb(int p)
{
	c_u16 a = dir_m(p);
	int op = f8(), k = op >> 6, o = (op >> 3) & 7, r = op & 7;
	c_u8 v = rd(a);

	if (k == 1) {
		bit(v, (c_u8)(1 << o), (c_u8)(a >> 8));
		z80_t -= 20;
		return SIGUE;
	}
	if (k == 0)
		v = rot(o, v);
	else if (k == 2)
		v &= (c_u8)~(1 << o);
	else
		v |= (c_u8)(1 << o);
	wr(a, v);
	if (r != 6)
		*r8(r, 0) = v;	/* y en un registro (H y L, los de verdad) */
	z80_t -= 23;
	return SIGUE;
}

static void ld_bloque(int d)
{
	c_u8 v = rd(Z.hl.w), n, f;

	Z.hl.w = (c_u16)(Z.hl.w + d);
	wr(Z.de.w, v);
	Z.de.w = (c_u16)(Z.de.w + d);
	n = (c_u8)(v + A);
	f = (c_u8)((n & F_X) | ((n << 4) & F_Y) | (F & (F_S | F_Z | F_C)));
	if (--Z.bc.w)
		f |= F_P;
	F = f;
}

static void cp_bloque(int d)
{
	c_u8 v = rd(Z.hl.w), r, f, n;

	Z.hl.w = (c_u16)(Z.hl.w + d);
	Z.wz = (c_u16)(Z.wz + d);
	r = (c_u8)(A - v);
	f = (c_u8)((r & F_S) | (r ? 0 : F_Z) | ((A ^ v ^ r) & F_H) | F_N);
	n = (c_u8)(r - ((f >> 4) & 1));
	f |= (c_u8)((n & F_X) | ((n << 4) & F_Y) | (F & F_C));
	if (--Z.bc.w)
		f |= F_P;
	F = f;
}

/* las de bloque que repiten: si siguen, atrás */
static int repite(int sigue)
{
	if (sigue) {
		Z.pc -= 2;
		Z.wz = (c_u16)(Z.pc + 1);
		z80_t -= 21;
	} else
		z80_t -= 16;
	return SIGUE;
}

static void in_bloque(int d)
{
	c_u8 v, k;

	Z.wz = (c_u16)(Z.bc.w + d);
	v = z80_in(Z.bc.w);
	wr(Z.hl.w, v);
	Z.hl.w = (c_u16)(Z.hl.w + d);
	B--;
	k = (c_u8)(C + d);
	es_banderas(v, (c_u8)(k + v), k + v > 255);
}

static void out_bloque(int d)
{
	c_u8 v = rd(Z.hl.w);

	Z.hl.w = (c_u16)(Z.hl.w + d);
	B--;
	Z.wz = (c_u16)(Z.bc.w + d);
	z80_out(Z.bc.w, v);
	es_banderas(v, (c_u8)(L + v), L + v > 255);
}

static int ed(void)
{
	int op = f8(), lo = op & 7, hi = (op >> 3) & 7;
	c_u8 v;

	Z.r++;
	if (op >= 0x40 && op < 0x80) {
		switch (lo) {
		case 0:		/* IN r,(C) (el 6: solo las banderas) */
			Z.wz = (c_u16)(Z.bc.w + 1);
			v = z80_in(Z.bc.w);
			if (hi != 6)
				*r8(hi, 0) = v;
			F = (c_u8)(sz53p[v] | (F & F_C));
			z80_t -= 12;
			return SIGUE;
		case 1:		/* OUT (C),r (el 6: 0) */
			Z.wz = (c_u16)(Z.bc.w + 1);
			z80_out(Z.bc.w, hi == 6 ? 0 : *r8(hi, 0));
			z80_t -= 12;
			return tras_out();
		case 2: {	/* SBC HL,rr y ADC HL,rr */
			c_u16 rr = (hi >> 1) == 0 ? Z.bc.w : (hi >> 1) == 1 ? Z.de.w : (hi >> 1) == 2 ? Z.hl.w : Z.sp;
			adc16(rr, !(hi & 1));
			z80_t -= 15;
			return SIGUE;
		}
		case 3: {	/* LD (nn),rr y LD rr,(nn) */
			c_u16 n = f16(), *rr = (hi >> 1) == 0 ? &Z.bc.w : (hi >> 1) == 1 ? &Z.de.w : (hi >> 1) == 2 ? &Z.hl.w : &Z.sp;
			if (hi & 1)
				*rr = rd16(n);
			else
				wr16(n, *rr);
			Z.wz = (c_u16)(n + 1);
			z80_t -= 20;
			return SIGUE;
		}
		case 4: {	/* NEG */
			c_u8 a = A;
			A = 0;
			alu(2, a);
			z80_t -= 8;
			return SIGUE;
		}
		case 5:		/* RETN y RETI */
			Z.iff1 = Z.iff2;
			Z.pc = pop();
			Z.wz = Z.pc;
			z80_t -= 14;
			return SIGUE;
		case 6:
			Z.im = (hi == 2 || hi == 6) ? 1 : (hi == 3 || hi == 7) ? 2 : 0;
			z80_t -= 8;
			return SIGUE;
		default:
			switch (op) {
			case 0x47:
				Z.i = A;
				z80_t -= 9;
				return SIGUE;
			case 0x4F:
				Z.r = A;
				Z.r7 = A & 0x80;
				z80_t -= 9;
				return SIGUE;
			case 0x57:
			case 0x5F:
				A = op == 0x57 ? Z.i : (c_u8)((Z.r & 0x7F) | Z.r7);
				F = (c_u8)(sz53[A] | (F & F_C) | (Z.iff2 ? F_P : 0));
				z80_t -= 9;
				return SIGUE;
			case 0x67:	/* RRD */
			case 0x6F: {	/* RLD */
				c_u8 m = rd(Z.hl.w), a = A;
				if (op == 0x67) {
					wr(Z.hl.w, (c_u8)((m >> 4) | (a << 4)));
					A = (c_u8)((a & 0xF0) | (m & 0x0F));
				} else {
					wr(Z.hl.w, (c_u8)((m << 4) | (a & 0x0F)));
					A = (c_u8)((a & 0xF0) | (m >> 4));
				}
				Z.wz = (c_u16)(Z.hl.w + 1);
				F = (c_u8)(sz53p[A] | (F & F_C));
				z80_t -= 18;
				return SIGUE;
			}
			}
			z80_t -= 8;
			return SIGUE;
		}
	}
	switch (op) {
	case 0xA0: ld_bloque(1); z80_t -= 16; return SIGUE;
	case 0xA8: ld_bloque(-1); z80_t -= 16; return SIGUE;
	case 0xB0: ld_bloque(1); return repite(F & F_P);
	case 0xB8: ld_bloque(-1); return repite(F & F_P);
	case 0xA1: cp_bloque(1); z80_t -= 16; return SIGUE;
	case 0xA9: cp_bloque(-1); z80_t -= 16; return SIGUE;
	case 0xB1: cp_bloque(1); return repite((F & F_P) && !(F & F_Z));
	case 0xB9: cp_bloque(-1); return repite((F & F_P) && !(F & F_Z));
	case 0xA2: in_bloque(1); z80_t -= 16; return SIGUE;
	case 0xAA: in_bloque(-1); z80_t -= 16; return SIGUE;
	case 0xA3: out_bloque(1); z80_t -= 16; return tras_out();
	case 0xAB: out_bloque(-1); z80_t -= 16; return tras_out();
	case 0xB2: case 0xBA: case 0xB3: case 0xBB:
		if (op & 1)
			out_bloque(op == 0xB3 ? 1 : -1);
		else
			in_bloque(op == 0xB2 ? 1 : -1);
		if (B) {
			Z.pc -= 2;
			z80_t -= 21;
		} else
			z80_t -= 16;
		return tras_out();
	}
	z80_t -= 8;
	return SIGUE;
}

/* una instrucción, con el prefijo p (0 ninguno, 1 DD, 2 FD); «op» ya leído */
static int instr(int op, int p)
{
	int c;
	c_u16 a;
	c_u8 v;

	if (p && !con_prefijo(op)) {
		z80_t -= 4;	/* el prefijo, solo */
		p = 0;
	}
	c = p ? 4 : 0;	/* (lo que cuesta de más el prefijo en las de HL) */
	if (op >= 0x40 && op < 0x80 && op != 0x76) {	/* LD r,r' */
		int d = (op >> 3) & 7, s = op & 7;
		if (d == 6) {
			a = dir_m(p);
			wr(a, *r8(s, 0));
			z80_t -= p ? 19 : 7;
		} else if (s == 6) {
			a = dir_m(p);
			*r8(d, 0) = rd(a);
			z80_t -= p ? 19 : 7;
		} else {
			*r8(d, p) = *r8(s, p);
			z80_t -= p ? 8 : 4;
		}
		return SIGUE;
	}
	if (op >= 0x80 && op < 0xC0) {			/* ALU A,r */
		int s = op & 7;
		if (s == 6) {
			a = dir_m(p);
			alu((op >> 3) & 7, rd(a));
			z80_t -= p ? 19 : 7;
		} else {
			alu((op >> 3) & 7, *r8(s, p));
			z80_t -= p ? 8 : 4;
		}
		return SIGUE;
	}
	if (op < 0x40 && (op & 7) >= 4 && (op & 7) <= 6) {	/* INC r, DEC r, LD r,n */
		int d = (op >> 3) & 7, o = op & 7;
		if (d == 6) {
			if (o == 6) {
				a = dir_m(p);
				wr(a, f8());
				z80_t -= p ? 19 : 10;
			} else {
				a = dir_m(p);
				v = rd(a);
				wr(a, o == 4 ? inc8(v) : dec8(v));
				z80_t -= p ? 23 : 11;
			}
		} else if (o == 6) {
			*r8(d, p) = f8();
			z80_t -= p ? 11 : 7;
		} else {
			c_u8 *r = r8(d, p);
			*r = o == 4 ? inc8(*r) : dec8(*r);
			z80_t -= p ? 8 : 4;
		}
		return SIGUE;
	}
	switch (op) {
	/* ---- las de HL entero (IX, IY con el prefijo) ---- */
	case 0x21: *xy(p) = f16(); z80_t -= 10 + c; return SIGUE;
	case 0x22: a = f16(); wr16(a, *xy(p)); Z.wz = (c_u16)(a + 1); z80_t -= 16 + c; return SIGUE;
	case 0x2A: a = f16(); *xy(p) = rd16(a); Z.wz = (c_u16)(a + 1); z80_t -= 16 + c; return SIGUE;
	case 0x23: (*xy(p))++; z80_t -= 6 + c; return SIGUE;
	case 0x2B: (*xy(p))--; z80_t -= 6 + c; return SIGUE;
	case 0x09: *xy(p) = add16(*xy(p), Z.bc.w); z80_t -= 11 + c; return SIGUE;
	case 0x19: *xy(p) = add16(*xy(p), Z.de.w); z80_t -= 11 + c; return SIGUE;
	case 0x29: *xy(p) = add16(*xy(p), *xy(p)); z80_t -= 11 + c; return SIGUE;
	case 0x39: *xy(p) = add16(*xy(p), Z.sp); z80_t -= 11 + c; return SIGUE;
	case 0xE1: *xy(p) = pop(); z80_t -= 10 + c; return SIGUE;
	case 0xE5: push(*xy(p)); z80_t -= 11 + c; return SIGUE;
	case 0xE3: {
		c_u16 m = rd16(Z.sp), o = *xy(p);
		*xy(p) = m;
		Z.wz = m;
		wr((c_u16)(Z.sp + 1), (c_u8)(o >> 8));
		wr(Z.sp, (c_u8)o);
		z80_t -= 19 + c;
		return SIGUE;
	}
	case 0xE9: Z.pc = *xy(p); z80_t -= 4 + c; return SIGUE;
	case 0xF9: Z.sp = *xy(p); z80_t -= 6 + c; return SIGUE;
	case 0xCB:
		if (p)
			return xcb(p);
		return cb();
	/* ---- el resto ---- */
	case 0x00: z80_t -= 4; return SIGUE;
	case 0x01: Z.bc.w = f16(); z80_t -= 10; return SIGUE;
	case 0x11: Z.de.w = f16(); z80_t -= 10; return SIGUE;
	case 0x31: Z.sp = f16(); z80_t -= 10; return SIGUE;
	case 0x02: case 0x12: case 0x32:
		a = op == 0x02 ? Z.bc.w : op == 0x12 ? Z.de.w : f16();
		wr(a, A);
		Z.wz = (c_u16)(((a + 1) & 0xFF) | A << 8);
		z80_t -= op == 0x32 ? 13 : 7;
		return SIGUE;
	case 0x0A: case 0x1A: case 0x3A:
		a = op == 0x0A ? Z.bc.w : op == 0x1A ? Z.de.w : f16();
		A = rd(a);
		Z.wz = (c_u16)(a + 1);
		z80_t -= op == 0x3A ? 13 : 7;
		return SIGUE;
	case 0x03: Z.bc.w++; z80_t -= 6; return SIGUE;
	case 0x13: Z.de.w++; z80_t -= 6; return SIGUE;
	case 0x33: Z.sp++; z80_t -= 6; return SIGUE;
	case 0x0B: Z.bc.w--; z80_t -= 6; return SIGUE;
	case 0x1B: Z.de.w--; z80_t -= 6; return SIGUE;
	case 0x3B: Z.sp--; z80_t -= 6; return SIGUE;
	case 0x07: case 0x0F: case 0x17: case 0x1F: {	/* RLCA, RRCA, RLA, RRA */
		int k;
		c_u8 r, x = A;
		if (op == 0x07) { k = x >> 7; r = (c_u8)(x << 1 | k); }
		else if (op == 0x0F) { k = x & 1; r = (c_u8)(x >> 1 | k << 7); }
		else if (op == 0x17) { k = x >> 7; r = (c_u8)(x << 1 | (F & F_C)); }
		else { k = x & 1; r = (c_u8)(x >> 1 | (F & F_C) << 7); }
		A = r;
		F = (c_u8)(k | (r & (F_Y | F_X)) | (F & (F_S | F_Z | F_P)));
		z80_t -= 4;
		return SIGUE;
	}
	case 0x08: { c_u16 t = Z.af.w; Z.af.w = Z.af2; Z.af2 = t; z80_t -= 4; return SIGUE; }
	case 0xD9: {
		c_u16 t;
		t = Z.bc.w; Z.bc.w = Z.bc2; Z.bc2 = t;
		t = Z.de.w; Z.de.w = Z.de2; Z.de2 = t;
		t = Z.hl.w; Z.hl.w = Z.hl2; Z.hl2 = t;
		z80_t -= 4;
		return SIGUE;
	}
	case 0xEB: { c_u16 t = Z.de.w; Z.de.w = Z.hl.w; Z.hl.w = t; z80_t -= 4; return SIGUE; }
	case 0x10:
		v = f8();
		if (--B) {
			Z.pc = (c_u16)(Z.pc + (signed char)v);
			Z.wz = Z.pc;
			z80_t -= 13;
		} else
			z80_t -= 8;
		return SIGUE;
	case 0x18: case 0x20: case 0x28: case 0x30: case 0x38:
		v = f8();
		if (op == 0x18 || cond((op >> 3) & 3)) {
			Z.pc = (c_u16)(Z.pc + (signed char)v);
			Z.wz = Z.pc;
			z80_t -= 12;
		} else
			z80_t -= 7;
		return SIGUE;
	case 0x27: {	/* DAA */
		c_u8 x = A, f = F, s = 0, nc = 0, lo = x & 0x0F, h;
		if ((f & F_H) || lo > 9)
			s |= 0x06;
		if ((f & F_C) || x > 0x99) {
			s |= 0x60;
			nc = F_C;
		}
		if (!(f & F_N)) {
			h = lo > 9;
			x = (c_u8)(x + s);
		} else {
			h = (f & F_H) && lo < 6;
			x = (c_u8)(x - s);
		}
		A = x;
		F = (c_u8)(sz53p[x] | nc | (f & F_N) | (h << 4));
		z80_t -= 4;
		return SIGUE;
	}
	case 0x2F:
		A = (c_u8)~A;
		F = (c_u8)((F & (F_S | F_Z | F_P | F_C)) | (A & (F_Y | F_X)) | F_H | F_N);
		z80_t -= 4;
		return SIGUE;
	case 0x37:
		F = (c_u8)((F & (F_S | F_Z | F_P)) | (A & (F_Y | F_X)) | F_C);
		z80_t -= 4;
		return SIGUE;
	case 0x3F:
		F = (c_u8)(((F & (F_S | F_Z | F_P | F_C)) ^ F_C) | (A & (F_Y | F_X)) | ((F & F_C) << 4));
		z80_t -= 4;
		return SIGUE;
	case 0x76: {	/* HALT: se queda en ella hasta una interrupción */
		int n = (z80_t + 3) >> 2;
		Z.halt = 1;
		Z.pc--;
		Z.r = (c_u8)(Z.r + n);
		z80_t -= n * 4;
		return SALE;
	}
	case 0xC3: Z.pc = Z.wz = f16(); z80_t -= 10; return SIGUE;
	case 0xCD:
		a = f16();
		push(Z.pc);
		Z.pc = Z.wz = a;
		z80_t -= 17;
		return SIGUE;
	case 0xC9: Z.pc = Z.wz = pop(); z80_t -= 10; return SIGUE;
	case 0xC1: Z.bc.w = pop(); z80_t -= 10; return SIGUE;
	case 0xD1: Z.de.w = pop(); z80_t -= 10; return SIGUE;
	case 0xF1: Z.af.w = pop(); z80_t -= 10; return SIGUE;
	case 0xC5: push(Z.bc.w); z80_t -= 11; return SIGUE;
	case 0xD5: push(Z.de.w); z80_t -= 11; return SIGUE;
	case 0xF5: push(Z.af.w); z80_t -= 11; return SIGUE;
	case 0xD3: {	/* OUT (n),A */
		c_u8 n = f8();
		Z.wz = (c_u16)(((n + 1) & 0xFF) | A << 8);
		z80_out((c_u16)(A << 8 | n), A);
		z80_t -= 11;
		return tras_out();
	}
	case 0xDB: {	/* IN A,(n) */
		c_u16 pt = (c_u16)(A << 8 | f8());
		Z.wz = (c_u16)(pt + 1);
		A = z80_in(pt);
		z80_t -= 11;
		return SIGUE;
	}
	case 0xF3: Z.iff1 = Z.iff2 = 0; z80_t -= 4; return SIGUE;
	case 0xFB:	/* EI: las interrupciones, tras la siguiente */
		Z.iff1 = Z.iff2 = 1;
		z80_t -= 4;
		if (Z.irq && !Z.apfase) {
			Z.aparte = z80_t;
			z80_t = 1;
			Z.apfase = 1;
		}
		return SIGUE;
	case 0xDD:
	case 0xFD:
		{
			/* (auditoría 02/12/2026, BAJO) DD/FD seguidos: vale el último y
			 * los demás son 4 ciclos cada uno (como el Z80). Antes, una
			 * llamada dentro de otra por cada uno: con una memoria llena de
			 * DD, la pila se desbordaba */
			int modo = op == 0xDD ? 1 : 2;

			v = f8();
			Z.r++;
			while (v == 0xDD || v == 0xFD) {
				modo = v == 0xDD ? 1 : 2;
				z80_t -= 4;
				v = f8();
				Z.r++;
			}
			return instr(v, modo);
		}
	case 0xED:
		return ed();
	}
	/* las de la columna 2, 4, 0, 7 y 6 de C0h-FFh: con condición, RST y ALU A,n */
	switch (op & 7) {
	case 2:		/* JP cc,nn */
		a = f16();
		if (cond((op >> 3) & 7))
			Z.pc = a;
		Z.wz = a;
		z80_t -= 10;
		return SIGUE;
	case 4:		/* CALL cc,nn */
		a = f16();
		if (cond((op >> 3) & 7)) {
			push(Z.pc);
			Z.pc = Z.wz = a;
			z80_t -= 17;
		} else {
			Z.wz = a;
			z80_t -= 10;
		}
		return SIGUE;
	case 0:		/* RET cc */
		if (cond((op >> 3) & 7)) {
			Z.pc = Z.wz = pop();
			z80_t -= 11;
		} else
			z80_t -= 5;
		return SIGUE;
	case 7:		/* RST */
		push(Z.pc);
		Z.pc = Z.wz = (c_u16)(op & 0x38);
		z80_t -= 11;
		return SIGUE;
	default:	/* ALU A,n */
		alu((op >> 3) & 7, f8());
		z80_t -= 7;
		return SIGUE;
	}
}

#ifdef Z80_TRAZA
void z80_traza(void);
#endif

static void sale_halt(void)
{
	if (Z.halt) {
		Z.halt = 0;
		Z.pc++;
	}
}

void z80_correr(int ciclos)
{
	int r;

	z80_t = Z.resto + ciclos;
	for (;;) {
		/* ¿hay una interrupción? */
		if (z80_t <= 0) {
			if (Z.apfase) {	/* tras EI: ya ha ido la instrucción de después */
				Z.apfase = 0;
				z80_t += Z.aparte - 1;
				continue;
			}
			break;
		}
		if (Z.nmi) {
			Z.nmi = 0;
			Z.iff1 = 0;
			sale_halt();
			Z.r++;
			push(Z.pc);
			Z.pc = Z.wz = 0x66;
			z80_t -= 11;
			continue;
		}
		if (Z.irq && Z.iff1) {
			z80_acceso = 1;
			Z.iff1 = Z.iff2 = 0;
			sale_halt();
			Z.r++;
			push(Z.pc);
			if (Z.im == 2) {
				Z.pc = Z.wz = rd16((c_u16)(Z.i << 8 | 0xFF));
				z80_t -= 19;
			} else {
				Z.pc = Z.wz = 0x38;	/* IM 0 (el bus da FFh: RST 38h) e IM 1 */
				z80_t -= 13;
			}
			continue;
		}
		do {
			int op;
#ifdef Z80_TRAZA
			z80_traza();	/* (las pruebas: cada instrucción) */
#endif
			if (z80_trampa && Z.pc == z80_trampa) {
				/* (Hispa-Spectrum: la carga rápida de la cinta) se para
				 * antes de la instrucción; lo que queda del tramo, en resto */
				z80_atrapado = 1;
				Z.resto = z80_t;
				return;
			}
			z80_acceso = 0;
			op = f8();
			Z.r++;
			r = instr(op, 0);
		} while (r == SIGUE && z80_t > 0);
		if (r == SALE)	/* (HALT: el tramo, gastado) */
			z80_t = z80_t > 0 ? 0 : z80_t;
	}
	Z.resto = z80_t;
}
