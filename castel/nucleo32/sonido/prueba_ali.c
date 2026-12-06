/* prueba_ali.c - (TRAVELMATE) la prueba de ali5451.c en el anfitrión: QEMU
 * no imita el ALi M5451, así que aquí se imita lo que de él se usa (sus
 * puertos, el códec AC'97 detrás del registro 40h, el reloj STIMER, las
 * voces y el PCI del M5451, del puente sur M1533 y del M7101) y se mira
 * que el controlador hace lo que tiene que hacer: el reinicio en su orden,
 * el códec, la voz 0 en bucle sobre el anillo y por dónde va, y que un
 * códec que no contesta no cuelga nada.
 *   gcc -DSONIDO_ANFITRION -Ianfitrion -I. prueba_ali.c ali5451.c -o p && ./p
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sonido.h"
#include <stdarg.h>
#include <stdlib.h>

/* ---- lo del servicio que usa ali5451.c ---- */
struct estado_sonido estado;
char ini_texto[2048];
u32 anillo_fis = 0x00340000;
u32 hz_salida;
u32 h_hz = 100;
static int dormidos, registro_n;
static char registro[64][200];
void h_apunta(const char *f, ...)
{
	va_list va;
	va_start(va, f);
	if (registro_n < 64)
		vsnprintf(registro[registro_n++], 200, f, va);
	va_end(va);
}
static void avanza(u32 n);
void h_dormir(u32 t) { dormidos += t; avanza(t * 480); }
void h_dormir_us(u32 us) { dormidos++; avanza(us / 21); }
void espera_us(u32 us) { avanza(us / 21 + 1); }
int h_ini(const char *t, const char *c, char *v, int cabe) { (void)t; (void)c; (void)v; (void)cabe; return 0; }

/* ---- el PCI imitado: 00:06.0 M5451, 00:07.0 M1533, 00:11.0 M7101 ---- */
static u8 cfg[3][256];
static int sin_m5451, rev_m5451 = 2;
static int quien(u32 a)
{
	if (a == (6 << 11) && !sin_m5451) return 0;
	if (a == (7 << 11)) return 1;
	if (a == (17 << 11)) return 2;
	return -1;
}
/* lo que se ha ido escribiendo en el PCI (para mirar el orden) */
static struct { int q, n; u32 r, v; } escritos[64];
static int n_escritos;
u32 pci_lee(u32 a, u32 r, int n)
{
	int q = quien(a), i;
	u32 v = 0;
	if (q < 0) return n == 4 ? 0xFFFFFFFF : n == 2 ? 0xFFFF : 0xFF;
	for (i = 0; i < n; i++) v |= (u32)cfg[q][r + i] << (8 * i);
	return v;
}
void pci_escribe(u32 a, u32 r, u32 v, int n)
{
	int q = quien(a), i;
	if (q < 0) return;
	for (i = 0; i < n; i++) cfg[q][r + i] = v >> (8 * i);
	if (n_escritos < 64) { escritos[n_escritos].q = q; escritos[n_escritos].r = r; escritos[n_escritos].v = v; escritos[n_escritos].n = n; n_escritos++; }
}
static void pon_cfg(int q, u32 r, u32 v) { int i; for (i = 0; i < 4; i++) cfg[q][r + i] = v >> (8 * i); }

/* ---- el M5451 imitado ---- */
#define IO 0xD800
static u32 reg[64];			/* los globales, de 4 en 4 */
static u16 codec[64];			/* el códec AC'97 (registros pares / 2) */
static int codec_escritos[64];
static u32 puerto40, puerto44, ocupado_lecturas;
static int codec_mudo;			/* el códec no contesta: el bit de ocupado no se va */
static u32 lecturas_mudo;		/* las veces que se le ha mirado estando mudo */
static u32 stimer;
static u32 cir;
static struct { u32 cso, lba, eso, ctrl, ebuf1, ebuf2; } voz[32];
static u32 en_marcha, paradas_todas;
static void avanza(u32 n)
{
	int v;
	for (v = 0; v < 32; v++)
		if (en_marcha & (1u << v)) {
			u32 eso = voz[v].eso >> 16, c = voz[v].cso >> 16;
			c = (c + n) % (eso + 1);
			voz[v].cso = c << 16 | (voz[v].cso & 0xFFFF);
		}
}
static void orden_codec(u16 p, u32 v)
{
	u32 r = v & 0x7F;
	int escribe = (p == 0x40 && (rev_m5451 != 2 || (v & 0x100)));
	if (!(v & 0x8000)) { if (p == 0x40) puerto40 = v; else puerto44 = v; return; }
	if (escribe) {
		codec[r / 2] = v >> 16;
		codec_escritos[r / 2]++;
		if (r == 0) { codec[0x26 / 2] = 0x000F; }
		puerto40 = v;
	} else {
		u32 x = (u32)codec[r / 2] << 16 | r | 0x8000;
		if (p == 0x40) puerto40 = x; else puerto44 = x;
	}
	ocupado_lecturas = 3;
}
static u32 lee_puerto(u16 p)
{
	u32 *x = p == 0x40 ? &puerto40 : &puerto44;
	if (*x & 0x8000) {
		if (codec_mudo) { lecturas_mudo++; return *x; }
		if (ocupado_lecturas && --ocupado_lecturas) return *x;
		*x &= ~0x8000u;
	}
	return *x;
}
u32 inl(u16 p)
{
	u32 o = p - IO;
	if (o == 0x40 || o == 0x44) return lee_puerto(o);
	if (o == 0xC8) return stimer++;
	if (o >= 0xE0) {
		switch (o) {
		case 0xE0: return voz[cir].cso;
		case 0xE4: return voz[cir].lba;
		case 0xE8: return voz[cir].eso;
		case 0xF0: return voz[cir].ctrl;
		}
		return 0;
	}
	return reg[o / 4];
}
u16 inw(u16 p)
{
	u32 o = p - IO;
	if (o == 0xE2) { avanza(7); return voz[cir].cso >> 16; }
	return inl(p) & 0xFFFF;
}
u8 inb(u16 p) { return inl(p) & 0xFF; }
void outl(u16 p, u32 v)
{
	u32 o = p - IO;
	if (o == 0x40 || o == 0x44) { orden_codec(o, v); return; }
	if (o == 0x80) { en_marcha |= v; return; }
	if (o == 0x84) { en_marcha &= ~v; if (v == 0xFFFFFFFF) paradas_todas++; return; }
	if (o == 0x98 || o == 0xB0) { reg[o / 4] &= ~v; return; }
	switch (o) {
	case 0xE0: voz[cir].cso = v; return;
	case 0xE4: voz[cir].lba = v; return;
	case 0xE8: voz[cir].eso = v; return;
	case 0xF0: voz[cir].ctrl = v; return;
	case 0xF4: voz[cir].ebuf1 = v; return;
	case 0xF8: voz[cir].ebuf2 = v; return;
	}
	reg[o / 4] = v;
}
void outw(u16 p, u16 v) { outl(p, v); }
void outb(u16 p, u8 v)
{
	u32 o = p - IO;
	if (o == 0xA0) { cir = v & 31; reg[0xA0 / 4] = (reg[0xA0 / 4] & ~0xFFu) | v; return; }
	reg[o / 4] = (reg[o / 4] & ~(0xFFu << (8 * (o & 3)))) | (u32)v << (8 * (o & 3));
}

static int bien, mal;
static void mira(int c, const char *que)
{
	if (c) { printf("  OK   %s\n", que); bien++; }
	else { printf("  FAIL %s\n", que); mal++; }
}
static int en_registro(const char *t)
{
	int i;
	for (i = 0; i < registro_n; i++) if (strstr(registro[i], t)) return 1;
	return 0;
}

static void prepara(int rev)
{
	memset(cfg, 0, sizeof cfg); memset(reg, 0, sizeof reg); memset(codec, 0, sizeof codec);
	memset(codec_escritos, 0, sizeof codec_escritos); memset(voz, 0, sizeof voz); memset(&estado, 0, sizeof estado);
	n_escritos = registro_n = 0; en_marcha = 0; codec_mudo = 0; puerto40 = puerto44 = 0; paradas_todas = 0;
	rev_m5451 = rev;
	pon_cfg(0, 0, 0x545110B9); cfg[0][8] = rev; pon_cfg(0, 0x10, IO | 1); cfg[0][0x3C] = 10;
	pon_cfg(0, 0x44, 0x12345678);
	pon_cfg(1, 0, 0x153310B9); pon_cfg(1, 0x7C, 0x00000011); pon_cfg(1, 0x58, 0x00000000);
	pon_cfg(2, 0, 0x710110B9);
	codec[0x7C / 2] = 0x414C; codec[0x7E / 2] = 0x4740;	/* un ALC202 */
	codec[0x26 / 2] = 0x800F;				/* listo, con EAPD puesto */
	reg[0x48 / 4] = 1u << 24;
	reg[0xA0 / 4] = 0x3000;					/* (la BIOS, con las interrupciones de bucle puestas) */
	pon_cfg(1, 0x58, 0x00AA0055); pon_cfg(2, 0xB8, 0x11223300);	/* (lo de al lado del 59h y del B8h) */
	lecturas_mudo = 0; anillo_fis = 0x00340000;
}

int main(void)
{
	struct tarjeta t;
	int i, a7c_1 = -1, a7c_0 = -1, a44_1 = -1, a44_0 = -1;
	u32 p1, p2;

	printf("== ali5451.c en el anfitrión (el M5451 imitado) ==\n");
	/* 1. revisión 02h, la del TravelMate */
	prepara(2);
	mira(ali5451_buscar(&t) == 1, "rev. 02h: lo encuentra (00:06.0, 10B9:5451) y lo da por bueno");
	for (i = 0; i < n_escritos; i++) {
		if (escritos[i].q == 1 && escritos[i].r == 0x7C && (escritos[i].v & 0x08000000) && a7c_1 < 0) a7c_1 = i;
		if (escritos[i].q == 1 && escritos[i].r == 0x7C && !(escritos[i].v & 0x08000000) && a7c_1 >= 0 && a7c_0 < 0) a7c_0 = i;
		if (escritos[i].q == 0 && escritos[i].r == 0x44 && (escritos[i].v & 0x000C0000) == 0x000C0000 && a44_1 < 0) a44_1 = i;
		if (escritos[i].q == 0 && escritos[i].r == 0x44 && !(escritos[i].v & 0x00040000) && a44_1 >= 0 && a44_0 < 0) a44_0 = i;
	}
	mira(a7c_1 >= 0 && a7c_0 > a7c_1 && a44_1 > a7c_0 && a44_0 > a44_1, "el reinicio en su orden: el códec por el M1533 (7Ch bit 27 arriba y abajo) y luego el M5451 (44h bits 18-19, y el 18 abajo)");
	mira((pci_lee(7 << 11, 0x7C, 4) & 0x08000000) == 0 && (pci_lee(7 << 11, 0x7C, 4) & 0x11) == 0x11, "el 7Ch del M1533 queda como estaba (sin el reinicio, lo demás intacto)");
	mira((pci_lee(7 << 11, 0x59, 1) & 0x80) && (pci_lee(17 << 11, 0xB8, 1) & 0x20), "rev. 02h: el 59h del M1533 (bit 7) y el B8h del M7101 (bit 5)");
	{
		int de_a_uno = 0, anchos = 0;
		for (i = 0; i < n_escritos; i++) {
			if ((escritos[i].q == 1 && escritos[i].r == 0x59) || (escritos[i].q == 2 && escritos[i].r == 0xB8)) de_a_uno += escritos[i].n == 1;
			if ((escritos[i].q == 1 && escritos[i].r == 0x58) || (escritos[i].q == 2 && escritos[i].r == 0xB8 && escritos[i].n != 1)) anchos++;
		}
		mira(de_a_uno == 2 && anchos == 0 && pci_lee(7 << 11, 0x58, 4) == 0x00AA8055 && pci_lee(17 << 11, 0xB8, 4) == 0x11223320,
		     "y los dos, de un solo octeto: lo de al lado (58h, 5Ah, 5Bh; B9h-BBh) ni se reescribe");
	}
	mira((reg[0xA0 / 4] & 0x3000) == 0, "sin interrupciones de fin ni de mitad de bucle (GC_CIR, bits 12 y 13, a 0)");
	mira(pci_lee(6 << 11, 0x44, 4) == ((0x12345678u & 0xFF00FF00u) | 0x000800AAu), "el 44h del M5451 queda en (lo de antes y FF00FF00h) | 000800AAh");
	mira((pci_lee(6 << 11, 4, 2) & 5) == 5, "puertos y DMA (bus master) encendidos");
	mira(reg[0xD4 / 4] == 0x80000001 && reg[0xA4 / 4] == 0 && reg[0xA8 / 4] == 0 && paradas_todas == 1, "GLOBAL_CONTROL 80000001h, sin avisos, volumen 0 y todas las voces paradas");
	mira(codec_escritos[0] == 1 && codec[0x02 / 2] == 0 && codec[0x04 / 2] == 0 && codec[0x18 / 2] == 0x0808, "el códec: reiniciado, el maestro y los auriculares a 0 dB y el PCM a 0808h");
	mira((codec[0x26 / 2] & 0x8000) == 0, "EAPD (26h bit 15) a 0: el amplificador, encendido");
	mira(!strcmp(estado.codec, "Realtek ALC202") && !strcmp(estado.nombre, "ALi M5451 (AC'97)") && estado.tarjeta == TARJETA_AC97 && hz_salida == 48000 && estado.irq == 10,
	     "el estado: «ALi M5451 (AC'97)», el códec por su nombre (ALC202), 48 kHz, IRQ 10");
	mira(en_registro("ALi M5451 545110b9 rev. 2: puertos d800, códec 414c4740") && en_registro("puente sur M1533, energía M7101"), "lo dice en el registro (ARRANQUE.TXT)");
	/* la voz */
	mira(t.empezar() == 1, "empezar: la voz 0 en marcha y avanza");
	mira(voz[0].lba == anillo_fis && voz[0].eso == ((u32)(ANILLO / 4 - 1) << 16 | 0x1000), "la voz 0: desde el anillo (LBA), 16384 muestras en bucle (ESO 3FFFh) y paso 1000h (48 kHz)");
	mira(voz[0].ctrl == (1u << 31 | 0xFu << 12) && voz[0].ebuf1 == 0x30000000 && voz[0].ebuf2 == 0x30000000, "GVSEL 1, sin atenuar, al centro; CTRL Fh (16 bits, estéreo, con signo, en bucle); los efectos, quietos");
	mira(en_marcha == 1, "START: solo la voz 0");
	p1 = t.posicion(); avanza(1000); p2 = t.posicion();
	mira(p1 % 4 == 0 && p2 < ANILLO && p2 != p1, "posicion: la muestra por la que va (CSO) por 4, dentro del anillo");
	voz[0].cso = (ANILLO / 4 - 10) << 16; p1 = t.posicion(); avanza(5); p2 = t.posicion();
	mira(p1 >= ANILLO - 16 && p2 < 64, "y da la vuelta al llegar al final del anillo");
	reg[0xB0 / 4] = 0x8000 | 0x400; t.cada_vez();
	mira(reg[0xB0 / 4] == 0 && en_registro("la mezcla se ha pasado o se ha quedado corta"), "cada_vez: los avisos de MISCINT, borrados (y la mezcla corta, dicha una vez)");
	t.callar();
	mira(en_marcha == 0 && (codec[0x02 / 2] & 0x8000) && (codec[0x18 / 2] & 0x8000), "callar: la voz parada y el códec en silencio");
	/* 2. una revisión de antes: se lee por 44h */
	prepara(1);
	mira(ali5451_buscar(&t) == 1 && !strcmp(estado.codec, "Realtek ALC202") && (pci_lee(7 << 11, 0x59, 1) & 0x80) == 0,
	     "rev. 01h: el códec se lee por 44h y no se tocan el 59h del M1533 ni el M7101");
	/* 3. un códec que no contesta */
	prepara(2);
	codec_mudo = 1;
	mira(ali5451_buscar(&t) == 1 && !strncmp(estado.codec, "códec ffffffff", 14), "un códec que no contesta: no se cuelga (todo con tope) y se dice «códec ffffffff»");
	t.vigilar();
	mira(en_registro("el códec no dice que esté listo") && en_registro("no ha contestado a tiempo"), "y queda dicho en el registro");
	/* (cada espera son 25000 miradas, 250 ms de verdad: a las 6 seguidas, mudo, y ni una más) */
	mira(lecturas_mudo <= 6 * 25001 + 64 && en_registro("se da por mudo"), "y a las 6 esperas seguidas (segundo y medio) se le da por mudo: el arranque no se queda un minuto esperándole");
	p1 = lecturas_mudo; t.callar();
	mira(lecturas_mudo == p1 && en_marcha == 0, "callar, con el códec mudo: ni le espera, y la voz se para igual");
	/* 3 bis. el anillo, fuera del alcance del M5451 (31 bits) */
	prepara(2);
	mira(ali5451_buscar(&t) == 1, "(otra vez, para el anillo)");
	anillo_fis = 0x80000000u - 0x8000;
	mira(t.empezar() == 0 && en_marcha == 0 && en_registro("por encima de los 2 GB"), "un anillo por encima de los 2 GB (el M5451 es de 31 bits): no se pone en marcha, y se dice");
	anillo_fis = 0x00340000;
	/* 4. sin M5451 */
	prepara(2);
	sin_m5451 = 1;
	mira(ali5451_buscar(&t) == 0, "sin M5451: no hace nada (lo buscan los demás)");
	sin_m5451 = 0;
	printf("== ali5451.c: %d bien, %d mal ==\n", bien, mal);
	return mal != 0;
}
