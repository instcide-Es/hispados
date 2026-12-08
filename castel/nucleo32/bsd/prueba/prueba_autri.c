/* prueba_autri.c - (CAPA-BSD) la capa BSD con el controlador «autri» de
 * OpenBSD (y su ac97.c), los dos sin tocar, en el anfitrión contra un ALi
 * M5451 de mentira: QEMU no lo imita, así que aquí se imita lo que de él usa
 * el controlador (su PCI, sus registros por memoria, el códec AC'97 detrás
 * del 40h, las voces y sus avisos de fin de bucle) y un reloj que corre solo
 * cuando alguien espera. Se mira:
 *   - que la capa empareja el módulo con el 10B9:5451, y match y attach van;
 *   - que el AC'97 de BSD lee el códec y lo dice;
 *   - lo de audio(4): 48 kHz, el anillo de 64 K, el mezclador abierto;
 *   - la voz 0 en bucle sobre el anillo y la de los avisos, cada bloque;
 *   - por dónde va la tarjeta, según la capa (el reloj ajustado por los
 *     avisos), frente a por dónde va de verdad: sondeando a menudo, con
 *     sondeos que se pierden avisos y con el reloj un 1 % rápido o lento;
 *   - callar; sin aparato; y un códec que no contesta (no se cuelga).
 * Se compila con bsd/prueba/hacer.sh (los nombres del núcleo de BSD que usa
 * el controlador —malloc, printf...— van a los de la capa, bsd_*).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "capa.h"

extern const struct hbd_ficha hispa_modulo_ficha;	/* la de bsd/modulos/autri_ficha.c */
static int modo;			/* 0: la posición leída del aparato; 1: por la cuenta de avisos; 2: por el reloj */

/* ---- el reloj: corre cuando alguien espera ---- */
static uint64_t reloj;			/* microsegundos */
static double deriva = 1.0;		/* lo que corre la tarjeta respecto al reloj */
static double resto_muestras;
static void avanza(uint32_t muestras);
static void pasa(uint32_t us)
{
	double m = us * 48.0 / 1000.0 * deriva + resto_muestras;
	uint32_t n = (uint32_t)m;

	reloj += us;
	resto_muestras = m - n;
	avanza(n);
}

/* ---- lo que la capa pide al servicio ---- */
static uint8_t cfg[256];
static int sin_m5451;
#define APARATO (6u << 11)
static int es_el(uint32_t a) { return a == APARATO && !sin_m5451; }
uint32_t bsd_anf_pci_lee(uint32_t a, uint32_t r, int n)
{
	uint32_t v = 0;
	int i;

	if (!es_el(a))
		return n == 4 ? 0xFFFFFFFF : n == 2 ? 0xFFFF : 0xFF;
	for (i = 0; i < n; i++)
		v |= (uint32_t)cfg[(r + i) & 255] << (8 * i);
	return v;
}
static int orden_10, intx_apagada;
void bsd_anf_pci_escribe(uint32_t a, uint32_t r, uint32_t v, int n)
{
	int i;

	if (!es_el(a))
		return;
	if (r == 0x14 && n == 4 && v == 0xFFFFFFFF)
		v = 0xFFFFF000;		/* (midiendo el registro base: 4 K de memoria) */
	if (r == 0x10 && n == 4 && v == 0xFFFFFFFF)
		v = 0xFFFFFF01;
	if (r == 0x04 && (v & 0x400))
		intx_apagada = 1;
	if (r == 0x04)
		orden_10 = v;
	for (i = 0; i < n; i++)
		cfg[(r + i) & 255] = v >> (8 * i);
}
#define VISTA 0x70000000UL
void *bsd_anf_registros(uint32_t fisica, uint32_t octetos) { return fisica == 0xE0001000 && octetos == 4096 ? (void *)VISTA : 0; }
static uint32_t fis_siguiente = 0x00340000, dma_pedidas, dma_bajas;
void *bsd_anf_dma(uint32_t paginas, uint32_t *fisica, int baja)
{
	void *p = calloc(paginas, 4096);

	dma_pedidas++;
	dma_bajas += baja;
	*fisica = fis_siguiente;
	fis_siguiente += 0x10000;
	return p;
}
void bsd_anf_espera_us(uint32_t us) { pasa(us); }
void bsd_anf_duerme_us(uint32_t us) { pasa(us); }
uint64_t bsd_anf_reloj_us(void) { return reloj; }
void *bsd_anf_memoria(uint32_t octetos) { return calloc(1, octetos); }
static char registro[16384];
void bsd_anf_apunta(const char *l)
{
	if (strlen(registro) + strlen(l) + 2 < sizeof registro) {
		strcat(registro, l);
		strcat(registro, "\n");
	}
}
static struct bsd_candidato *cand;
static int cargas;
int bsd_modulo_carga(struct bsd_candidato *c)
{
	cargas++;
	c->ficha.cd = hispa_modulo_ficha.cd;
	c->ficha.ca = hispa_modulo_ficha.ca;
	c->ficha.posicion = modo == 0 ? hispa_modulo_ficha.posicion : 0;
	c->ficha.banderas = modo == 1 ? HBD_AVISOS_EXACTOS : 0;
	return 1;
}

/* ---- el M5451 imitado (sus registros, por memoria) ---- */
static uint32_t reg[64];
static uint16_t codec[64];
static int codec_escritos[64];
static uint32_t puerto40, puerto44, ocupado_lecturas, lecturas_mudo;
static int codec_mudo, rev = 2;
static uint32_t cir;
static struct { uint32_t cso, lba, eso, ec, ctrl, ebuf1, ebuf2; } voz[32];
static uint32_t en_marcha, aint, vueltas[32];

static void avanza(uint32_t n)
{
	int v;

	for (v = 0; v < 32; v++)
		if (en_marcha & (1u << v)) {
			uint32_t eso = voz[v].eso >> 16, c = voz[v].cso >> 16;

			c += n;
			while (c > eso) {
				c -= eso + 1;
				vueltas[v]++;
				if (reg[0xA0 / 4] & 0x1000)	/* ENDLP_IE: avisa al acabar el bucle */
					aint |= 1u << v;
			}
			voz[v].cso = c << 16 | (voz[v].cso & 0xFFFF);
		}
}

static void orden_codec(uint32_t p, uint32_t v)
{
	uint32_t r = v & 0x7F;
	int escribe = (p == 0x40 && (rev < 2 || (v & 0x100)));

	if (!(v & 0x8000)) {
		if (p == 0x40) puerto40 = v; else puerto44 = v;
		return;
	}
	if (escribe) {
		codec[r / 2] = v >> 16;
		codec_escritos[r / 2]++;
		if (r == 0)
			codec[0x26 / 2] = 0x000F;
		puerto40 = v;
	} else {
		uint32_t x = (uint32_t)codec[r / 2] << 16 | r | 0x8000;

		if (p == 0x40) puerto40 = x; else puerto44 = x;
	}
	ocupado_lecturas = 3;
}

static uint32_t lee_puerto(uint32_t p)
{
	uint32_t *x = p == 0x40 ? &puerto40 : &puerto44;

	if (codec_mudo) {
		lecturas_mudo++;
		return *x | 0x8000;
	}
	if (*x & 0x8000) {
		if (ocupado_lecturas && --ocupado_lecturas)
			return *x;
		*x &= ~0x8000u;
	}
	return *x;
}

static uint32_t lee32(uint32_t o)
{
	switch (o) {
	case 0x40: case 0x44: return lee_puerto(o);
	case 0x48: return reg[o / 4] | (codec_mudo ? 0 : 1u << 24);
	case 0x80: return en_marcha;
	case 0x98: return aint;
	case 0xB0: return reg[o / 4] | ((aint & reg[0xA4 / 4]) ? 0x20 : 0);
	case 0xE0: return voz[cir].cso;
	case 0xE4: return voz[cir].lba;
	case 0xE8: return voz[cir].eso;
	case 0xEC: return voz[cir].ec;
	case 0xF0: return voz[cir].ctrl;
	}
	return o < 256 ? reg[o / 4] : 0xFFFFFFFF;
}

static void escribe32(uint32_t o, uint32_t v)
{
	switch (o) {
	case 0x40: case 0x44: orden_codec(o, v); return;
	case 0x80: en_marcha |= v; return;
	case 0x84: en_marcha &= ~v; return;
	case 0x98: aint &= ~v; return;
	case 0xB0: reg[o / 4] &= ~v; return;
	case 0xA0: reg[o / 4] = v; cir = v & 31; return;
	case 0xE0: voz[cir].cso = v; return;
	case 0xE4: voz[cir].lba = v; return;
	case 0xE8: voz[cir].eso = v; return;
	case 0xEC: voz[cir].ec = v; return;
	case 0xF0: voz[cir].ctrl = v; return;
	case 0xF4: voz[cir].ebuf1 = v; return;
	case 0xF8: voz[cir].ebuf2 = v; return;
	}
	if (o < 256)
		reg[o / 4] = v;
}

static uint32_t accesos, fuera;
uint32_t bsd_anf_es_lee(int memoria, unsigned long dir, int ancho)
{
	uint32_t o = (uint32_t)(dir - VISTA), v;

	accesos++;
	if (!memoria || dir < VISTA || o >= 4096) {
		fuera++;
		return 0xFFFFFFFF;
	}
	v = lee32(o & ~3u) >> (8 * (o & 3));
	return ancho == 1 ? v & 0xFF : ancho == 2 ? v & 0xFFFF : v;
}
void bsd_anf_es_escribe(int memoria, unsigned long dir, int ancho, uint32_t v)
{
	uint32_t o = (uint32_t)(dir - VISTA);

	accesos++;
	if (!memoria || dir < VISTA || o >= 4096) {
		fuera++;
		return;
	}
	if (ancho == 4)
		escribe32(o, v);
	else {
		uint32_t m = (ancho == 1 ? 0xFFu : 0xFFFFu) << (8 * (o & 3));

		escribe32(o & ~3u, (lee32(o & ~3u) & ~m) | ((v << (8 * (o & 3))) & m));
	}
}

/* ---- las comprobaciones ---- */
static int bien, mal;
static void mira(int c, const char *que)
{
	if (c) { printf("  OK   %s\n", que); bien++; }
	else { printf("  FAIL %s\n", que); mal++; }
}
static int dice(const char *t) { return strstr(registro, t) != 0; }

static void prepara(void)
{
	memset(cfg, 0, sizeof cfg); memset(reg, 0, sizeof reg); memset(codec, 0, sizeof codec);
	memset(codec_escritos, 0, sizeof codec_escritos); memset(voz, 0, sizeof voz); memset(vueltas, 0, sizeof vueltas);
	en_marcha = aint = 0; puerto40 = puerto44 = 0; codec_mudo = 0; lecturas_mudo = 0;
	cfg[0] = 0xB9; cfg[1] = 0x10; cfg[2] = 0x51; cfg[3] = 0x54; cfg[8] = rev;
	cfg[0x0A] = 0x01; cfg[0x0B] = 0x04;			/* clase 0401: sonido */
	cfg[0x10] = 0x01; cfg[0x11] = 0xD8;			/* puertos D800h */
	cfg[0x15] = 0x10; cfg[0x17] = 0xE0;			/* memoria E0001000h */
	cfg[0x3C] = 10; cfg[0x3D] = 1;				/* IRQ 10, patilla A */
	codec[0x7C / 2] = 0x4352; codec[0x7E / 2] = 0x5934;	/* un Cirrus Logic CS4299, el del TravelMate */
	codec[0x26 / 2] = 0x000F;
	codec[0x02 / 2] = 0x8000; codec[0x04 / 2] = 0x8000; codec[0x18 / 2] = 0x8808;
}

/* lo que anda la tarjeta de verdad desde que empezó (octetos) */
static uint64_t de_verdad(void)
{
	return ((uint64_t)vueltas[0] * ((voz[0].eso >> 16) + 1) + (voz[0].cso >> 16)) * 4;
}

/* la diferencia mayor entre lo que dice la capa y lo de verdad, sondeando
 * cada «cada» microsegundos durante «total» */
static uint32_t peor(uint32_t total, uint32_t cada)
{
	uint32_t t, p, v, d, mayor = 0;

	for (t = 0; t < total; t += cada) {
		pasa(cada);
		p = bsd_audio_posicion();
		v = (uint32_t)(de_verdad() % 65536);
		d = (p + 65536 - v) % 65536;
		if (d > 32768)
			d = 65536 - d;
		if (d > mayor)
			mayor = d;
	}
	return mayor;
}

int main(int argc, char **argv)
{
	uint32_t hz = 48000, fis = 0, p, antes;
	void *anillo = 0;
	uint64_t t0;
	uint32_t bloque, tol;

	modo = argc > 1 && !strcmp(argv[1], "cuenta") ? 1 : argc > 1 && !strcmp(argv[1], "reloj") ? 2 : 0;
	bloque = modo == 2 ? 65536 : 16384;
	/* lo que se puede apartar: leída del aparato, nada (lo que anda entre leer
	 * y comparar); si no, lo de un sondeo (10 ms) y, por el reloj, además lo
	 * que se va un reloj un 1 % malo en una vuelta del anillo */
	tol = modo == 0 ? 8 : modo == 1 ? 2000 : 2800;
	printf("== la capa BSD con autri.c y ac97.c de OpenBSD, sin tocar, contra un ALi M5451 imitado (la posición, %s) ==\n",
	       modo == 0 ? "leída del aparato" : modo == 1 ? "por la cuenta de avisos" : "por el reloj");
	mira(hispa_modulo_ficha.magia == HBD_MAGIA && hispa_modulo_ficha.abi == HBD_ABI && hispa_modulo_ficha.clase == HBD_SONIDO &&
	     hispa_modulo_ficha.n_ids == 4 && hispa_modulo_ficha.ids[0].fabricante == 0x10B9 && hispa_modulo_ficha.ids[0].producto == 0x5451 &&
	     !strcmp(hispa_modulo_ficha.licencia, "BSD-2-Clause") && hispa_modulo_ficha.posicion,
	     "la ficha del módulo (autri_ficha.c): «HBSD», la capa 1, sonido, sus 4 identificadores (el primero, 10B9:5451), su licencia y su función de posición");
	if (modo == 2)
		bsd_audio_sin_aparato(1);
	/* 1. sin aparato */
	prepara();
	sin_m5451 = 1;
	bsd_inicia();
	cand = bsd_candidato_nuevo();
	cand->ficha.magia = HBD_MAGIA; cand->ficha.abi = HBD_ABI; cand->ficha.clase = HBD_SONIDO; cand->ficha.n_ids = 2;
	strcpy(cand->ficha.nombre, "autri"); strcpy(cand->ficha.origen, "OpenBSD (prueba)"); strcpy(cand->ficha.licencia, "BSD-2-Clause");
	cand->ficha.ids[0].fabricante = 0x1023; cand->ficha.ids[0].producto = 0x2000;
	cand->ficha.ids[1].fabricante = 0x10B9; cand->ficha.ids[1].producto = 0x5451;
	strcpy(cand->ruta, "M:\\AUTRI.HBD");
	mira(bsd_busca(HBD_SONIDO) == 0 && cargas == 0 && !bsd_audio_hay() && accesos == 0, "sin M5451: no se carga el módulo, no se toca nada y no se cuelga");
	mira(bsd_busca(HBD_RED) == 0, "y un módulo de sonido no se prueba cuando se buscan los de red (la clase)");
	sin_m5451 = 0;
	/* 2. con él: match y attach */
	t0 = reloj;
	mira(bsd_busca(HBD_SONIDO) == 1 && cargas == 1, "con el M5451 (10B9:5451, 00:06.0): la capa lo empareja por su identificador, carga el módulo, y match y attach van");
	mira(!strcmp(bsd_ultimo.nombre, "autri0") && bsd_ultimo.pci == APARATO && bsd_ultimo.id == 0x545110B9 && bsd_ultimo.irq == 10,
	     "el dispositivo es «autri0», con su sitio en el PCI y su IRQ");
	mira(dice("autri0 at pci0 dev 6 function 0 (10b9:5451): irq 10 (por sondeo)"), "lo dice como el «dmesg» de BSD: «autri0 at pci0 dev 6 function 0 ...: irq 10 (por sondeo)»");
	mira((orden_10 & 7) == 7 && intx_apagada, "el aparato, despierto (puertos, memoria y «bus master») y con su línea INTx apagada: se sondea");
	mira(fuera == 0 && accesos > 100, "todos los accesos a los registros, por bus_space y dentro de sus 4 K");
	mira(bsd_audio_hay(), "el controlador ha dado su audio_hw_if (audio_attach_mi)");
	mira(dice("ac97: codec id 0x43525934 (Cirrus Logic CS4299 rev 4)"), "el AC'97 de BSD lee el códec por el M5451 y lo dice: «ac97: codec id 0x43525934 (Cirrus Logic CS4299 rev 4)»");
	mira((reg[0xA0 / 4] & 0x1000) && reg[0xA4 / 4] == 0 && (reg[0xD4 / 4] & 0x80000000u), "autri_init: avisos de fin de bucle (ENDLP_IE), sin avisos de voz todavía, PCM_IN");
	mira(reloj - t0 < 2000000, "attach, en menos de 2 segundos de esperas");
	mira(bsd_candados_tomados() == 0, "sin candados tomados al acabar attach");
	/* 3. lo de audio(4) */
	mira(bsd_audio_prepara(65536, &hz, &anillo, &fis) == 1 && hz == 48000 && anillo && fis == 0x00340000, "prepara: 48 kHz, 16 bits, estéreo; el anillo de 64 K lo pide el controlador (allocm -> bus_dmamem_alloc)");
	mira(dma_pedidas == 1 && dma_bajas == 1 && bsd_dma_fisica((char *)anillo + 100) == 0x00340064, "el anillo: de la zona baja (el controlador lo pide alineado a 64 K) y la capa sabe su dirección física");
	mira(codec[0x02 / 2] == 0x0000 && codec[0x18 / 2] == 0x0808,
	     "el mezclador: el maestro a 0 dB y sin silencio; el PCM, a sus 0 dB (0808h) y sin silencio: como nuestro controlador");
	printf("       (códec: 02h=%04x 04h=%04x 18h=%04x)\n", codec[1], codec[2], codec[0x18 / 2]);
	mira(bsd_audio_bloque() == bloque && !strcmp(bsd_audio_como(), modo == 0 ? "leída del aparato" : modo == 1 ? "por la cuenta de avisos" : "por el reloj"),
	     modo == 2 ? "por el reloj: el bloque es el anillo entero (un aviso por vuelta, 341 ms)" : "el bloque: un cuarto del anillo, 16384 octetos (85 ms)");
	/* 4. en marcha */
	mira(bsd_audio_empieza() == 1 && en_marcha == 3, "empieza (trigger_output): la voz 0 (el anillo) y la 1 (la de los avisos), en marcha");
	mira(voz[0].lba == 0x00340000 && voz[0].eso == ((65536u / 4 - 1) << 16 | 0x1000) && (voz[0].ctrl & 0xF000) == 0xF000,
	     "la voz 0: desde el anillo, 16384 muestras en bucle, paso 1000h (48 kHz), 16 bits estéreo con signo");
	mira(voz[1].lba == 0x00340000 && (voz[1].eso >> 16) == bloque / 4 - 1 && (voz[1].ctrl & 0x3FFF0000) == 0x3FFF0000,
	     "la voz 1: muda, da la vuelta cada bloque: su fin de bucle es el aviso");
	mira(reg[0xA4 / 4] == 2, "y solo ella avisa (AINTEN: la voz 1)");
	/* 5. por dónde va */
	p = peor(2000000, 5000);
	mira(p <= tol, "por dónde va, sondeando cada 5 ms durante 2 s: la capa no se aparta de la tarjeta");
	printf("       (la mayor diferencia: %u octetos; avisos vistos: %u)\n", p, bsd_audio_avisos());
	mira(bsd_audio_avisos() >= 2000 * 192 / bloque - 1 && bsd_audio_avisos() <= 2000 * 192 / bloque + 1, "los avisos: uno por bloque");
	deriva = 1.01;
	peor(8000000, 10000);		/* (unos segundos para que se haga a ella) */
	p = peor(10000000, 10000);
	mira(p <= tol, "con la tarjeta un 1 % más rápida que el reloj, 10 s, sondeando cada 10 ms: no se va");
	printf("       (la mayor diferencia: %u octetos)\n", p);
	deriva = 0.99;
	peor(8000000, 10000);
	p = peor(10000000, 10000);
	mira(p <= tol, "y un 1 % más lenta: igual");
	printf("       (la mayor diferencia: %u octetos)\n", p);
	if (modo != 1) {
		/* (por la cuenta hace falta que no se pierda ningún aviso: es lo que
		 * promete HBD_AVISOS_EXACTOS, y autri no lo cumple si se le sondea tarde) */
		deriva = 1.0;
		peor(8000000, 10000);
		p = peor(3000000, 200000);
		mira(p <= tol, "sondeando solo cada 200 ms (el servicio con el equipo cargado; autri pierde los avisos de en medio): en su sitio");
		printf("       (la mayor diferencia: %u octetos)\n", p);
		/* el servicio clavado 3 s y, a la vez, el reloj perdiendo tiempo (un
		 * 10 %: 300 ms, casi una vuelta entera del anillo) */
		deriva = 1.10;
		pasa(3000000);
		deriva = 1.0;
		peor(400000, 10000);	/* (hasta el aviso siguiente: una vuelta como mucho) */
		p = peor(1000000, 10000);
		mira(p <= tol, "tras 3 s con el servicio clavado y el reloj perdiendo 300 ms: a la vuelta siguiente del anillo, otra vez en su sitio");
		printf("       (la mayor diferencia: %u octetos)\n", p);
	}
	if (modo == 2) {
		/* una tarjeta un 10 % más lenta que el reloj (QEMU con el equipo
		 * cargado): tras medirla (unas vueltas), tampoco se va */
		deriva = 0.90;
		peor(12000000, 10000);
		p = peor(10000000, 10000);
		mira(p <= tol, "por el reloj, con la tarjeta un 10 % más lenta que el reloj: se mide a cuánto va (con las vueltas del anillo) y no se va");
		printf("       (la mayor diferencia: %u octetos)\n", p);
		pasa(1500000);		/* (y con el servicio clavado segundo y medio) */
		p = peor(300000, 10000);
		mira(p <= tol + 1200, "y tras segundo y medio con el servicio clavado, sigue en su sitio sin esperar a la vuelta siguiente");
		printf("       (la mayor diferencia: %u octetos)\n", p);
	}
	deriva = 1.0;
	mira(bsd_audio_posicion() % 4 == 0 && bsd_audio_posicion() < 65536, "la posición, siempre múltiplo de 4 y dentro del anillo");
	mira(bsd_candados_tomados() == 0, "sin candados tomados entre sondeo y sondeo");
	/* 6. callar */
	antes = bsd_audio_avisos();
	bsd_audio_calla();
	pasa(200000);
	bsd_audio_sondea();
	printf("       (al callar: 02h=%04x 18h=%04x; AINTEN %x; en marcha %x; avisos %u y %u)\n", codec[1], codec[0x18 / 2], reg[0xA4 / 4], en_marcha, antes, bsd_audio_avisos());
	mira(en_marcha == 0 && (codec[0x02 / 2] & 0x8000) && (codec[0x18 / 2] & 0x8000) && !(reg[0xA4 / 4] & 2) && bsd_audio_avisos() == antes,
	     "callar (halt_output): las dos voces paradas, la de los avisos sin avisar, y el maestro y el PCM en silencio");
	/* 7. un códec que no contesta */
	prepara();
	codec_mudo = 1;
	registro[0] = 0;
	cand->cargado = 1;
	t0 = reloj;
	bsd_busca(HBD_SONIDO);
	mira(reloj - t0 < 20000000 && (dice("Codec timeout") || dice("not ready") || dice("can't attach codec")),
	     "un códec que no contesta: attach acaba (todas sus esperas tienen tope) y lo dice");
	printf("       (%u ms de esperas; %u miradas al códec)\n", (unsigned)((reloj - t0) / 1000), lecturas_mudo);
	printf("== la capa BSD con autri (%s): %d bien, %d mal ==\n", modo == 0 ? "aparato" : modo == 1 ? "cuenta" : "reloj", bien, mal);
	if (mal)
		printf("---- el registro ----\n%s", registro);
	return mal != 0;
}
