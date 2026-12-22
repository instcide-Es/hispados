/* rt5640.c - (SONIDO-BT) SONIDO.BIN: el códec de sonido Realtek RT5640
 * (ALC5640; y sus gemelos RT5639 y RT5642), el de las tabletas Atom Bay
 * Trail (el Acer One 10: ACPI 10EC5640, en 1Ch de la I2C2). Se le habla por
 * I2C (el núcleo: la llamada 163, 1; lpe.c): cada registro es de 16 bits,
 * con el octeto alto primero; los «privados» (PR-xx), por su índice en 6Ah
 * y su dato en 6Ch.
 *
 * Lo que se hace es lo que dicen su hoja de datos y lo que se ve hacer al
 * controlador libre de Linux (sound/soc/codecs/rt5640.c y rl6231.c, GPL-2.0:
 * estudiados; esto está escrito desde cero, con los valores de los
 * registros, que son del chip):
 *
 *  - quién es: FEh = 10ECh (Realtek), FFh = 6231h; el modelo, en los bits
 *    2-1 del registro 00h (0: RT5639; 2: RT5640; 3: RT5642);
 *  - reinicio (00h := 0), los privados de arranque y la tensión de
 *    referencia (63h), con su espera;
 *  - su reloj: el PLL1 desde MCLK (19,2 MHz del PMC: PLT_CLK3) a 24,576 MHz
 *    = 512 x 48 kHz (N = 30, K = 3, M = 3: Fout = Fin (N + 2) / ((M + 2)
 *    (K + 2))); y, como el I2S lo manda el SSP del LPE con otro reloj, el
 *    ASRC del códec en las dos interfaces;
 *  - esclavo de reloj en I2S, 16 bits, por las DOS interfaces a la vez: la
 *    AIF1 (IF1 -> el mezclador del DAC) y la AIF2 (IF2 -> DAC L2/R2 -> el
 *    mezclador estéreo). En las Bay Trail-CR el SSP0 va a la AIF2 (el
 *    paquete CHAN de la DSDT del Acer dice 2), pero así suena esté cableado
 *    a una o a otra: la que no tiene señal aporta silencio;
 *  - los altavoces (DAC1 -> SPKMIX -> SPKVOL -> SPOMIX, clase D) y los
 *    auriculares (DAC1 -> OUTMIX -> HPOVOL -> HPOMIX, con su bomba de carga
 *    y la secuencia para que no den un chasquido);
 *  - el jack de los auriculares, por JD2 (la patilla IN4N): el bit 4 de BFh.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifdef LPE_SIM
#include "lpe_sim.h"
#else
#include "sonido.h"
#include "lpe.h"
#endif

static int fallos_i2c;
/* (SONIDO-3) el códec que deja de contestar: cada transferencia que no acaba
 * es un rato con las interrupciones tapadas en el núcleo (i2c.cas). A las
 * tres seguidas que fallan se da por perdido y ya no se le habla (hasta
 * arrancar otra vez): ni al encenderlo ni al mirar el jack cada medio segundo */
#define SEGUIDOS_PERDIDO 3
static int seguidos, perdido;

static int cuenta(int e)
{
	if (!e) {
		seguidos = 0;
		return 0;
	}
	fallos_i2c++;
	if (++seguidos >= SEGUIDOS_PERDIDO && !perdido) {
		perdido = 1;
		lpe_apunta("códec: %d transferencias I2C seguidas han fallado (la última, fallo %d): se da por perdido y ya no se le habla", seguidos, e);
	}
	return e;
}

int rt5640_perdido(void) { return perdido; }

int rt_lee(u8 reg, u16 *v)
{
	u8 w[1] = { reg }, r[2] = { 0, 0 };
	int e;

	*v = 0xFFFF;
	if (perdido)
		return 98;
	e = cuenta(lpe_i2c(w, 1, r, 2));
	if (e)
		return e;
	*v = (u16)(r[0] << 8 | r[1]);
	return 0;
}

int rt_escribe(u8 reg, u16 v)
{
	u8 w[3] = { reg, (u8)(v >> 8), (u8)v };

	if (perdido)
		return 98;
	return cuenta(lpe_i2c(w, 3, 0, 0));
}

/* los bits de «mascara», a «v» (lo demás, como estaba) */
int rt_cambia(u8 reg, u16 mascara, u16 v)
{
	u16 x;
	int e = rt_lee(reg, &x);

	if (e)
		return e;
	return rt_escribe(reg, (u16)((x & ~mascara) | (v & mascara)));
}

static int pr_escribe(u8 indice, u16 v)
{
	int e = rt_escribe(0x6A, indice);

	return e ? e : rt_escribe(0x6C, v);
}

static int pr_cambia(u8 indice, u16 mascara, u16 v)
{
	u16 x;
	int e = rt_escribe(0x6A, indice);

	if (e || (e = rt_lee(0x6C, &x)))
		return e;
	return rt_escribe(0x6C, (u16)((x & ~mascara) | (v & mascara)));
}

int rt5640_fallos(void) { return fallos_i2c; }

/* ¿quién es? Su nombre a «d». 1 si es un RT5640 (o un gemelo: RT5639, RT5642);
 * 2 si parece un MAX98090 de Maxim (max98090.c) */
int rt5640_identifica(char *d, int cabe)
{
	u16 fab = 0, id = 0, r0 = 0;
	int e;

	seguidos = perdido = 0;
	if ((e = rt_lee(0xFE, &fab)) || (e = rt_lee(0xFF, &id))) {
		formatear(d, cabe, "no contesta por I2C (fallo %d)", e);
		lpe_apunta("códec: no contesta por I2C (fallo %d: 1 nadie en esa dirección, 5 no acaba, 6 la I2C no está en marcha)", e);
		return 0;
	}
	rt_lee(0x00, &r0);
	lpe_apunta("códec: FEh (fabricante) = %04Xh, FFh (modelo) = %04Xh, 00h = %04Xh", fab, id, r0);
	/* (CHROMEBOOK) el MAX98090 de Maxim (ACPI «193C9890»: el del Dell
	 * Chromebook 11 «Candy»): sus registros son de 8 bits y el FFh, el de la
	 * revisión, vale 43h (aquí, leído de dos en dos: 43xxh); no es de Realtek */
	if (fab != 0x10EC && (id >> 8) == 0x43) {
		/* ((CHROMEBOOK-SONIDO) 2: parece un MAX98090; lo lleva max98090.c, que lo confirma) */
		formatear(d, cabe, "Maxim MAX98090 (su registro FFh, la revisión, da %02Xh)", id >> 8);
		return 2;
	}
	if (fab != 0x10EC || id != 0x6231) {
		/* (los otros de Realtek que llevan estas tabletas: se dice cuál es) */
		formatear(d, cabe, "Realtek %s (%04X:%04X): sin controlador",
			  id == 0x6281 ? "RT5651" : id == 0x6308 ? "RT5645" : id == 0x6419 ? "RT5650" : id == 0x6271 ? "RT5670" : "desconocido", fab, id);
		return 0;
	}
	switch ((r0 >> 1) & 3) {
	case 0: formatear(d, cabe, "Realtek RT5639"); break;
	case 3: formatear(d, cabe, "Realtek RT5642"); break;
	default: formatear(d, cabe, "Realtek RT5640"); break;
	}
	return 1;
}

/* de cero a listo para sonar: reinicio, referencia, reloj (PLL1 desde MCLK
 * de «mclk» Hz: 19200000 o 25000000), las dos interfaces como esclavo I2S
 * de 16 bits («bclk64»: 64 BCLK por trama; si no, 32) y los DAC. 0 si va */
int rt5640_enciende(u32 mclk, int bclk64)
{
	int e = 0;
	u16 v;

	fallos_i2c = 0;
	e |= rt_escribe(0x00, 0x0000);		/* reinicio */
	lpe_espera_ms(5);
	/* los privados de arranque (los mismos que pone el fabricante) */
	e |= pr_escribe(0x3D, 0x3600);
	e |= pr_escribe(0x12, 0x0AA8);
	e |= pr_escribe(0x14, 0x0AAA);
	e |= pr_escribe(0x21, 0xE0E0);
	e |= pr_escribe(0x23, 0x1804);
	e |= rt_cambia(0xFA, 0x0800, 0x0800);	/* que mire si hay MCLK */
	e |= rt_cambia(0xFA, 0x0301, 0x0301);
	e |= rt_cambia(0x93, 0x0030, 0x0030);
	e |= rt_cambia(0x2E, 0xFC00, 0x0C00);	/* DAC L2 y R2, desde la IF2 */
	/* el ASRC en todos los filtros: el I2S (del SSP) y el MCLK (del PMC) no
	 * salen del mismo reloj */
	e |= rt_escribe(0x84, 0xF820);
	e |= rt_cambia(0xBB, 0x0003, 0x0003);
	/* la referencia: VREF1, MB, BG y VREF2; 15 ms; y las rápidas */
	e |= rt_cambia(0x63, 0xA810, 0xA810);
	lpe_espera_ms(15);
	e |= rt_cambia(0x63, 0x4008, 0x4008);
	e |= rt_cambia(0xFA, 0x0001, 0x0001);
	e |= rt_cambia(0x93, 0x0030, 0x0030);
	/* el reloj: el PLL1 desde MCLK, a 24,576 MHz; y el reloj del sistema, del PLL1 */
	e |= rt_cambia(0x80, 0x3000, 0x0000);
	if (mclk == 25000000) {
		e |= rt_escribe(0x81, 0x1C82);	/* N = 57, K = 2, M = 13: 24,583 MHz */
		e |= rt_escribe(0x82, 0xD000);
	} else {
		e |= rt_escribe(0x81, 0x0F03);	/* N = 30, K = 3, M = 3: 19,2 -> 24,576 MHz */
		e |= rt_escribe(0x82, 0x3000);
	}
	e |= rt_cambia(0x64, 0x0200, 0x0200);	/* el PLL, encendido */
	e |= rt_cambia(0x80, 0xC000, 0x4000);
	/* las dos interfaces: esclavo, I2S, 16 bits; 256 fs con el reloj a la
	 * mitad (el de fábrica); 64 o 32 BCLK por trama */
	e |= rt_cambia(0x70, 0xF08F, 0x8000);	/* (y cada DAI con su IF: 1:1, 2:2) */
	e |= rt_cambia(0x71, 0x808F, 0x8000);
	e |= rt_cambia(0x73, 0xFF00, bclk64 ? 0x9900 : 0x1100);
	e |= rt_cambia(0x83, 0x9800, 0x9800);	/* el ASRC de la I2S1 y de la I2S2 */
	/* la IF1 al mezclador del DAC; DAC1 y DAC2 al mezclador estéreo; sin
	 * silencio y a 0 dB */
	e |= rt_cambia(0x29, 0x4040, 0x0000);
	e |= rt_cambia(0x2E, 0xF000, 0x0000);
	e |= rt_cambia(0x2A, 0x5050, 0x0000);
	e |= rt_cambia(0x1B, 0x3000, 0x0000);
	e |= rt_escribe(0x19, 0xAFAF);
	e |= rt_escribe(0x1A, 0xAFAF);
	/* I2S1, I2S2, DAC L1/R1 y DAC L2/R2, con corriente */
	e |= rt_cambia(0x61, 0xD8C0, 0xD8C0);
	if (e || fallos_i2c) {
		lpe_apunta("códec: %d transferencias I2C han fallado al encenderlo", fallos_i2c);
		return 1;
	}
	rt_lee(0x80, &v);
	lpe_apunta("códec: encendido: PLL1 desde MCLK (%u Hz) a 24,576 MHz, esclavo I2S de 16 bits por la AIF1 y la AIF2 (%d BCLK por trama), ASRC puesto; 80h = %04Xh",
		   mclk, bclk64 ? 64 : 32, v);
	return 0;
}

/* (SONIDO-4) de dónde saca el códec su reloj: el PLL1 desde MCLK (19,2 MHz:
 * N = 30, K = 3, M = 3) o, sin fiarse de MCLK, desde el BCLK del propio I2S
 * (3,072 MHz, 64 por trama a 48 kHz: N = 62, K = 2, M = 0: x 8 = 24,576 MHz),
 * el de la AIF1 o el de la AIF2. Es lo que hace el controlador de Linux
 * cuando no tiene MCLK */
int rt5640_reloj(int de)
{
	int e = 0;

	if (de == 0) {
		e |= rt_cambia(0x80, 0x3000, 0x0000);
		e |= rt_escribe(0x81, 0x0F03);
		e |= rt_escribe(0x82, 0x3000);
	} else {
		e |= rt_cambia(0x80, 0x3000, de == 1 ? 0x1000 : 0x2000);
		e |= rt_escribe(0x81, 0x1F02);
		e |= rt_escribe(0x82, 0x0000);
	}
	lpe_apunta("códec: su reloj, del PLL1 desde %s%s", de == 0 ? "MCLK (19,2 MHz)" : de == 1 ? "el BCLK de la AIF1" : "el BCLK de la AIF2", e ? " (con fallos de I2C)" : "");
	return e;
}

/* los altavoces (la clase D): encendidos o apagados */
int rt5640_altavoces(int si)
{
	int e = 0;

	if (!si) {
		e |= rt_escribe(0x01, 0xC8C8);		/* en silencio */
		e |= rt_cambia(0x66, 0xC000, 0);
		e |= rt_cambia(0x65, 0x3000, 0);
		e |= rt_cambia(0x61, 0x0001, 0);
		return e;
	}
	e |= rt_cambia(0x61, 0x0001, 0x0001);		/* la clase D */
	e |= rt_cambia(0x46, 0x0008, 0);		/* DAC L1 al mezclador del altavoz izquierdo */
	e |= rt_cambia(0x47, 0x0008, 0);
	e |= rt_cambia(0x65, 0x3000, 0x3000);		/* SPKMIX L y R */
	e |= rt_cambia(0x66, 0xC000, 0xC000);		/* SPKVOL L y R */
	e |= rt_cambia(0x48, 0x1000, 0);		/* SPKVOL L a la salida izquierda */
	e |= rt_cambia(0x49, 0x1000, 0);
	e |= rt_escribe(0x01, 0x0808);			/* sin silencio, a 0 dB */
	return e;
}

/* los auriculares, con su secuencia (la bomba de carga y el «depop») */
int rt5640_auriculares(int si)
{
	int e = 0;

	if (!si) {
		e |= rt_escribe(0x02, 0xC8C8);
		lpe_espera_ms(70);
		e |= rt_cambia(0x66, 0x0C00, 0);
		e |= rt_cambia(0x65, 0xC000, 0);
		e |= rt_cambia(0x63, 0x00E0, 0);
		return e;
	}
	e |= rt_cambia(0x63, 0x00C0, 0x00C0);		/* HP L y R */
	/* el amplificador: la bomba de carga, y las referencias rápidas fuera
	 * mientras se enciende */
	e |= pr_cambia(0x24, 0x0700, 0x0200);
	e |= rt_cambia(0x8F, 0x2000, 0x2000);
	e |= rt_cambia(0x8E, 0x000D, 0x0009);
	e |= pr_escribe(0x77, 0x9F00);
	e |= rt_cambia(0x63, 0x4008, 0);
	e |= rt_cambia(0x63, 0x0020, 0x0020);
	lpe_espera_ms(15);
	e |= rt_cambia(0x63, 0x4008, 0x4008);
	/* DAC1 -> OUTMIX -> HPOVOL -> HPOMIX */
	e |= rt_cambia(0x4F, 0x0001, 0);
	e |= rt_cambia(0x52, 0x0001, 0);
	e |= rt_cambia(0x65, 0xC000, 0xC000);
	e |= rt_cambia(0x66, 0x0C00, 0x0C00);
	e |= rt_cambia(0x45, 0x2000, 0);
	/* sin chasquido */
	e |= rt_cambia(0x8F, 0x2040, 0x0040);
	e |= rt_cambia(0x91, 0x0300, 0x0200);
	e |= rt_cambia(0x90, 0x0777, 0x0737);
	e |= pr_escribe(0x37, 0x1C00);
	e |= rt_cambia(0x8E, 0x000C, 0x0004);
	e |= pr_cambia(0x24, 0x0700, 0x0400);
	e |= rt_escribe(0x02, 0x0A0A);			/* sin silencio, a -3 dB */
	lpe_espera_ms(80);
	return e;
}

/* el jack por JD2 (IN4N): que el códec lo mire */
int rt5640_jack_prepara(void)
{
	int e = 0;

	e |= rt_cambia(0xBB, 0xE000, 0x6000);		/* el origen: JD2 */
	e |= rt_cambia(0xFB, 0x1100, 0x1100);		/* JD2, y su aviso */
	return e;
}

/* el bit del jack (el 4 de BFh): 0 o 1; -1 si no se puede leer. En el Acer,
 * según lo que hace Linux con él, 0 es «enchufado» (se confirma con el registro) */
int rt5640_jack(void)
{
	u16 v;

	if (rt_lee(0xBF, &v))
		return -1;
	return (v >> 4) & 1;
}

/* todo callado y sin corriente (para apagar) */
void rt5640_apaga(void)
{
	rt_escribe(0x01, 0xC8C8);
	rt_escribe(0x02, 0xC8C8);
	lpe_espera_ms(70);
	rt_cambia(0x80, 0xC000, 0x8000);		/* el reloj, al RC de dentro */
	rt_escribe(0x8E, 0x0004);
	rt_escribe(0x8F, 0x1100);
	rt_cambia(0xFA, 0x0001, 0);
	rt_escribe(0x61, 0);
	rt_escribe(0x62, 0);
	rt_escribe(0x66, 0);
	rt_escribe(0x65, 0);
	rt_escribe(0x63, 0);
	rt_escribe(0x64, 0);
}

/* los registros que dicen cómo está, al registro (para diagnosticar en el equipo de verdad) */
void rt5640_vuelca(const char *cuando)
{
	static const u8 regs[] = { 0x00, 0x01, 0x02, 0x19, 0x1A, 0x1B, 0x29, 0x2A, 0x2E, 0x2F, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4F, 0x52,
				   0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x70, 0x71, 0x73, 0x80, 0x81, 0x82, 0x83, 0x84, 0x8E, 0x8F, 0x90, 0x91,
				   0x93, 0xBB, 0xBD, 0xBE, 0xBF, 0xC0, 0xFA, 0xFB };
	char t[400];
	u32 i;
	int k = 0;
	u16 v;

	for (i = 0; i < sizeof regs; i++) {
		rt_lee(regs[i], &v);
		k += formatear(t + k, sizeof t - k, "%s%02X=%04X", k ? " " : "", regs[i], v);
		if (k > 100 || i + 1 == sizeof regs) {
			lpe_apunta("códec (%s): %s", cuando, t);
			k = 0;
		}
	}
}
