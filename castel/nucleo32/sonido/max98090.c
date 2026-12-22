/* max98090.c - (CHROMEBOOK-SONIDO) SONIDO.BIN: el códec de sonido MAX98090
 * de Maxim (hoy Analog Devices), el de los Chromebook Atom Bay Trail (el
 * Dell Chromebook 11 3120 «Candy»: ACPI 193C9890, en 10h de la I2C2). Se le
 * habla por I2C (el núcleo: la llamada 163, 1; lpe.c): cada registro es de
 * UN octeto (no de dos, como los de Realtek).
 *
 * SALA LIMPIA. Todo lo de aquí sale de la hoja de datos pública del
 * fabricante («MAX98090 Ultra-Low Power Stereo Audio Codec», Maxim / Analog
 * Devices: su mapa de registros, la tabla 1, y las tablas que se citan en
 * cada sitio). No se ha mirado ni copiado el controlador de Linux, ni
 * coreboot, ni Chromium OS, ni las topologías de SOF para escribirlo.
 * Lo de la placa (qué reloj es su MCLK, a qué SSP va, las patillas) no
 * está aquí: lo averigua lpe.c en el equipo (sus tablas ACPI, lo que el
 * firmware deja puesto y lo que contesta el propio códec). Con franqueza:
 * quien lo escribe sabe, de oídas (por Linux), que estos Chromebook dan el
 * MCLK por el PLT_CLK0 y llevan el I2S por el SSP2; eso solo ha servido
 * para saber dónde mirar: lo que decide es lo que se ve en el equipo (el
 * SSP con sus patillas en función y el reloj que el firmware deja forzado),
 * y queda dicho en SONIDO.LOG.
 *
 *  - quién es: el registro FFh (la revisión, tabla 87) vale 43h;
 *  - reinicio (00h := 80h, tabla 2) y apagado (45h := 0, tabla 6): los
 *    relojes, la interfaz y los DAC solo se cambian apagado (tabla 90);
 *  - el orden de arranque, el de la tabla 89: relojes, interfaz, DSP,
 *    polarización, mezcladores, volúmenes (en silencio), lo demás, encender
 *    (45h := 80h) y, al final, quitar el silencio;
 *  - su reloj: MCLK (el que diga lpe.c: 25 MHz o 19,2 MHz) dividido para que
 *    el reloj de dentro, PCLK, quede entre 10 y 20 MHz (1Bh, tabla 34). El
 *    códec es ESCLAVO (21h := 0, tabla 35): el reloj de bits y la trama los
 *    manda el SSP del LPE, y su PLL se engancha solo a la trama («Slave Mode
 *    Clock Configuration»: los registros 1Ch a 20h no hacen nada de
 *    esclavo). PCLK tiene que ser al menos 256 veces la trama: con 12,5 MHz
 *    y 48 kHz, 260;
 *  - la interfaz: I2S (22h: DLY, el dato un reloj después del cambio de
 *    trama; palabras de 16 bits: tabla 46) y la entrada de datos puesta
 *    (25h: SDIEN, tabla 45). El SSP manda 25 relojes por canal con el dato
 *    arriba: el códec toma los 16 primeros;
 *  - el filtro de música (26h: MODE, tabla 27) y el nivel a 0 dB (27h);
 *  - los altavoces (la clase D de dentro): el DAC izquierdo al mezclador
 *    izquierdo y el derecho al derecho (2Eh y 2Fh, tablas 64 y 65), su
 *    volumen (31h y 32h, tablas 67 y 68) y su corriente (3Fh: SPLEN y
 *    SPREN, tabla 8);
 *  - los auriculares: el DAC directo, sin mezclador (2Bh, tabla 71), su
 *    volumen (2Ch y 2Dh, tablas 72 y 73) y su corriente (3Fh: HPLEN y HPREN);
 *  - el jack, por el propio códec (su patilla JACKSNS: 3Dh, tabla 77; lo
 *    que ve, en 02h, tablas 76 y 78: LSNS a 0 es «hay algo enchufado»). Si
 *    la placa del Candy tiene esa patilla cableada al jack no se sabe (no
 *    hay esquema público): lo decide lpe.c con lo que ve (y se puede elegir
 *    la salida a mano en Configuración > Sonido);
 *  - el estado (01h, tabla 85): ULK dice que su PLL NO está enganchado a la
 *    trama: sirve para saber si el reloj y la trama del SSP le llegan.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifdef LPE_SIM
#include "lpe_sim.h"
#else
#include "sonido.h"
#include "lpe.h"
#endif

/* los registros (tabla 1 de la hoja de datos) */
#define M_REINICIO 0x00		/* bit 7: SWRESET */
#define M_ESTADO 0x01		/* se borra al leerlo: CLD 80h, SLD 40h, ULK 20h, JDET 04h */
#define M_JACK 0x02		/* LSNS 04h, JKSNS 02h */
#define M_AVISOS 0x03
#define M_PSCLK 0x1B		/* bits 5-4: MCLK / 1, 2 o 4 */
#define M_MAESTRO 0x21		/* bit 7: MAS */
#define M_FORMATO 0x22		/* DLY 04h; WS (bits 1-0): 0, 16 bits */
#define M_TDM 0x23
#define M_ES 0x25		/* SDIEN 01h */
#define M_FILTROS 0x26		/* MODE 80h */
#define M_NIVEL 0x27		/* DVM 80h (silencio); DVG y DV a 0: 0 dB */
#define M_MEZ_AUR_I 0x29
#define M_MEZ_AUR_D 0x2A
#define M_AUR_CONTROL 0x2B
#define M_AUR_VOL_I 0x2C	/* bit 7: silencio; bits 4-0: de -67 dB (00h) a +3 dB (1Fh); 1Ah, 0 dB */
#define M_AUR_VOL_D 0x2D
#define M_MEZ_ALT_I 0x2E	/* bit 0: el DAC izquierdo; bit 1: el derecho */
#define M_MEZ_ALT_D 0x2F	/* (y el bit 6, SPK_SLAVE: el canal derecho con el reloj del izquierdo) */
#define M_ALT_CONTROL 0x30
#define M_ALT_VOL_I 0x31	/* bit 7: silencio; bits 5-0: de -48 dB (18h) a +14 dB (3Fh); 2Ch, 0 dB */
#define M_ALT_VOL_D 0x32
#define M_JACK_CONF 0x3D	/* JDETEN 80h; JDEB (bits 1-0): 3, 200 ms */
#define M_SALIDAS 0x3F		/* HPREN 80h, HPLEN 40h, SPREN 20h, SPLEN 10h, DAREN 02h, DALEN 01h */
#define M_SUAVE 0x40
#define M_POLARIZA 0x42		/* bit 0: de la referencia de banda prohibida (no del divisor) */
#define M_DAC 0x43		/* DACHP 01h */
#define M_APAGADO 0x45		/* SHDN 80h: 1, encendido */
#define M_REVISION 0xFF

#define SILENCIO 0x80

static int fallos_i2c;
/* (como en rt5640.c) a las tres transferencias seguidas que fallan se da por
 * perdido y ya no se le habla hasta arrancar otra vez */
#define SEGUIDOS_PERDIDO 3
static int seguidos, perdido;
static u8 vol_alt = 0x2C, vol_aur = 0x17;	/* 0 dB (más los 6 dB fijos de la clase D) y -3 dB */
static int alt_si, aur_si, callado;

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

int max98090_perdido(void) { return perdido; }
int max98090_fallos(void) { return fallos_i2c; }

int max_lee(u8 reg, u8 *v)
{
	u8 w[1] = { reg }, r[1] = { 0 };
	int e;

	*v = 0xFF;
	if (perdido)
		return 98;
	e = cuenta(lpe_i2c(w, 1, r, 1));
	if (e)
		return e;
	*v = r[0];
	return 0;
}

int max_escribe(u8 reg, u8 v)
{
	u8 w[2] = { reg, v };

	if (perdido)
		return 98;
	return cuenta(lpe_i2c(w, 2, 0, 0));
}

static int max_cambia(u8 reg, u8 mascara, u8 v)
{
	u8 x;
	int e = max_lee(reg, &x);

	if (e)
		return e;
	return max_escribe(reg, (u8)((x & ~mascara) | (v & mascara)));
}

/* ¿es un MAX98090? «por_acpi»: ACPI dice que lo es (193C9890). Su nombre a
 * «d». Lo es si contesta por I2C y su registro FFh da la revisión conocida
 * (43h); si ACPI lo dice y da otra revisión, también (y se apunta) */
int max98090_identifica(int por_acpi, char *d, int cabe)
{
	u8 rev = 0;
	int e;

	seguidos = perdido = 0;
	if ((e = max_lee(M_REVISION, &rev))) {
		formatear(d, cabe, "no contesta por I2C (fallo %d)", e);
		lpe_apunta("códec: no contesta por I2C (fallo %d: 1 nadie en esa dirección, 5 no acaba, 6 la I2C no está en marcha)", e);
		return 0;
	}
	lpe_apunta("códec: su registro FFh (la revisión del MAX98090) = %02Xh%s", rev, rev == 0x43 ? " (la de la hoja de datos: 43h)" : "");
	if (rev != 0x43 && !por_acpi)
		return 0;
	if (rev != 0x43)
		lpe_apunta("códec: ACPI dice MAX98090 (193C9890) y su revisión no es la 43h de la hoja de datos: se lleva igual");
	formatear(d, cabe, "Maxim MAX98090 (rev. %02Xh)", rev);
	return 1;
}

/* de cero a listo para sonar, con las salidas apagadas y en silencio:
 * reinicio, reloj (MCLK de «mclk» Hz), esclavo I2S de 16 bits, los DAC y
 * los mezcladores. 0 si va */
int max98090_enciende(u32 mclk)
{
	u8 ps = mclk <= 20000000 ? 0x10 : mclk <= 40000000 ? 0x20 : 0x30, a = 0, b = 0, c = 0, f = 0, g = 0;
	u32 pclk = mclk / (ps == 0x10 ? 1 : ps == 0x20 ? 2 : 4);
	int e = 0;

	fallos_i2c = 0;
	alt_si = aur_si = callado = 0;
	e |= max_escribe(M_REINICIO, 0x80);	/* (tabla 2) todos, a su valor de fábrica */
	lpe_espera_ms(20);
	/* (tabla 89) 1: apagado (ya lo está tras el reinicio; por si acaso) */
	e |= max_escribe(M_APAGADO, 0x00);
	/* 2: los relojes. PCLK = MCLK / 1, 2 o 4 (entre 10 y 20 MHz); esclavo */
	e |= max_escribe(M_PSCLK, ps);
	e |= max_escribe(M_MAESTRO, 0x00);
	/* 3: la interfaz: I2S (DLY), 16 bits, sin TDM; la entrada de datos, puesta */
	e |= max_escribe(M_FORMATO, 0x04);
	e |= max_escribe(M_TDM, 0x00);
	e |= max_escribe(M_ES, 0x01);
	/* 4: el DSP: los filtros de música (los de fábrica) y el nivel a 0 dB, sin silencio */
	e |= max_escribe(M_FILTROS, 0x80);
	e |= max_escribe(M_NIVEL, 0x00);
	/* 6: la polarización, de la referencia (no cambia con la alimentación); el DAC, en su mejor modo */
	e |= max_escribe(M_POLARIZA, 0x01);
	e |= max_escribe(M_DAC, 0x01);
	/* 7: los mezcladores: cada DAC a su lado. Los auriculares, del DAC directo */
	e |= max_escribe(M_MEZ_AUR_I, 0x01);
	e |= max_escribe(M_MEZ_AUR_D, 0x02);
	e |= max_escribe(M_AUR_CONTROL, 0x00);
	e |= max_escribe(M_MEZ_ALT_I, 0x01);
	e |= max_escribe(M_MEZ_ALT_D, 0x42);
	e |= max_escribe(M_ALT_CONTROL, 0x00);
	/* 8: los volúmenes, en silencio; los DAC, puestos (las salidas, aún no) */
	e |= max_escribe(M_AUR_VOL_I, SILENCIO | vol_aur);
	e |= max_escribe(M_AUR_VOL_D, SILENCIO | vol_aur);
	e |= max_escribe(M_ALT_VOL_I, SILENCIO | vol_alt);
	e |= max_escribe(M_ALT_VOL_D, SILENCIO | vol_alt);
	e |= max_escribe(M_SALIDAS, 0x03);
	/* 9: lo demás: sin avisos por su interrupción (aquí se mira, no se espera);
	 * los cambios de volumen, suaves y en los pasos por cero (lo de fábrica) */
	e |= max_escribe(M_AVISOS, 0x00);
	e |= max_escribe(M_SUAVE, 0x00);
	/* 10: encendido */
	e |= max_escribe(M_APAGADO, 0x80);
	lpe_espera_ms(10);
	/* ¿se ha quedado con ello? */
	e |= max_lee(M_PSCLK, &a) | max_lee(M_FORMATO, &b) | max_lee(M_ES, &c) | max_lee(M_SALIDAS, &f) | max_lee(M_APAGADO, &g);
	if (e || fallos_i2c) {
		lpe_apunta("códec: %d transferencias I2C han fallado al encenderlo", fallos_i2c);
		return 1;
	}
	lpe_apunta("códec: encendido: MCLK %u Hz, PCLK %u Hz (%u veces 48 kHz; hacen falta 256), esclavo I2S de 16 bits, los dos DAC; releído: 1Bh=%02X 22h=%02X 25h=%02X 3Fh=%02X 45h=%02X%s",
		   mclk, pclk, pclk / 48000, a, b, c, f, g, a == ps && b == 0x04 && c == 0x01 && f == 0x03 && g == 0x80 ? "" : " (NO es lo escrito)");
	if (a != ps || b != 0x04 || c != 0x01 || f != 0x03 || g != 0x80)
		return 1;
	if (pclk < 10000000 || pclk > 20000000 || pclk / 48000 < 256)
		lpe_apunta("códec: ese PCLK se sale de lo que pide la hoja de datos (10 a 20 MHz, y 256 veces la trama): puede sonar mal");
	return 0;
}

/* los altavoces (la clase D): encendidos o apagados */
int max98090_altavoces(int si)
{
	int e = 0;

	alt_si = si ? 1 : 0;
	if (!si) {
		e |= max_escribe(M_ALT_VOL_I, SILENCIO | vol_alt);
		e |= max_escribe(M_ALT_VOL_D, SILENCIO | vol_alt);
		e |= max_cambia(M_SALIDAS, 0x30, 0x00);
		return e;
	}
	e |= max_cambia(M_SALIDAS, 0x30, 0x30);
	e |= max_escribe(M_ALT_VOL_I, (callado ? SILENCIO : 0) | vol_alt);
	e |= max_escribe(M_ALT_VOL_D, (callado ? SILENCIO : 0) | vol_alt);
	return e;
}

/* los auriculares */
int max98090_auriculares(int si)
{
	int e = 0;

	aur_si = si ? 1 : 0;
	if (!si) {
		e |= max_escribe(M_AUR_VOL_I, SILENCIO | vol_aur);
		e |= max_escribe(M_AUR_VOL_D, SILENCIO | vol_aur);
		e |= max_cambia(M_SALIDAS, 0xC0, 0x00);
		return e;
	}
	e |= max_cambia(M_SALIDAS, 0xC0, 0xC0);
	e |= max_escribe(M_AUR_VOL_I, (callado ? SILENCIO : 0) | vol_aur);
	e |= max_escribe(M_AUR_VOL_D, (callado ? SILENCIO : 0) | vol_aur);
	return e;
}

/* el volumen de cada salida, en los pasos del códec (tablas 67 y 72): los
 * altavoces, de 18h (-48 dB) a 3Fh (+14 dB); los auriculares, de 00h
 * (-67 dB) a 1Fh (+3 dB). El volumen del escritorio no pasa por aquí (lo
 * hace la mezcla de SONIDO.BIN): esto es el tope de cada salida
 * («max_altavoz=» y «max_auricular=» en SONIDO.INI) */
int max98090_volumen(int altavoz, int auricular)
{
	int e = 0;

	if (altavoz >= 0x18 && altavoz <= 0x3F)
		vol_alt = (u8)altavoz;
	if (auricular >= 0 && auricular <= 0x1F)
		vol_aur = (u8)auricular;
	if (alt_si)
		e |= max98090_altavoces(1);
	if (aur_si)
		e |= max98090_auriculares(1);
	return e;
}

/* en silencio (o no) las salidas que estén puestas, sin apagarlas */
int max98090_silencio(int si)
{
	int e = 0;

	callado = si ? 1 : 0;
	if (alt_si)
		e |= max98090_altavoces(1);
	if (aur_si)
		e |= max98090_auriculares(1);
	return e;
}

/* el jack, por la patilla JACKSNS del códec (tabla 77): que la mire, con su
 * resistencia de dentro y 200 ms de espera contra los rebotes */
int max98090_jack_prepara(void)
{
	return max_escribe(M_JACK_CONF, 0x83);
}

/* lo que ve (tabla 76), o -1 si no se puede leer: bit 1, LSNS; bit 0, JKSNS.
 * 3: nada enchufado; 1: auriculares con micrófono; 0: auriculares */
int max98090_jack(void)
{
	u8 v;

	if (max_lee(M_JACK, &v))
		return -1;
	return (v >> 1) & 3;
}

/* el registro de estado (se borra al leerlo), o -1: 20h (ULK), su PLL no
 * está enganchado a la trama que le llega (o no le llega) */
int max98090_estado(void)
{
	u8 v;

	if (max_lee(M_ESTADO, &v))
		return -1;
	return v;
}

/* todo callado y sin corriente (para apagar). (SO-5 de Claude 1) Da 0 si se
 * ha podido; si el códec está perdido o alguna escritura falla, no 0: quien
 * llama lo apunta en SONIDO.LOG (los amplificadores se quedan como estaban) */
int max98090_apaga(void)
{
	int e = perdido;

	e |= max_escribe(M_ALT_VOL_I, SILENCIO | vol_alt);
	e |= max_escribe(M_ALT_VOL_D, SILENCIO | vol_alt);
	e |= max_escribe(M_AUR_VOL_I, SILENCIO | vol_aur);
	e |= max_escribe(M_AUR_VOL_D, SILENCIO | vol_aur);
	lpe_espera_ms(15);
	/* (los amplificadores de las salidas se pueden quitar encendido; los DAC, solo apagado: tabla 90) */
	e |= max_cambia(M_SALIDAS, 0xF0, 0x00);
	e |= max_escribe(M_JACK_CONF, 0x00);
	e |= max_escribe(M_APAGADO, 0x00);
	e |= max_escribe(M_SALIDAS, 0x00);
	alt_si = aur_si = 0;
	return e;
}

/* los registros que dicen cómo está, al registro (para diagnosticar en el equipo de verdad) */
void max98090_vuelca(const char *cuando)
{
	static const u8 regs[] = { 0x01, 0x02, 0x03, 0x1B, 0x1C, 0x21, 0x22, 0x23, 0x25, 0x26, 0x27, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30,
				   0x31, 0x32, 0x3D, 0x3E, 0x3F, 0x40, 0x42, 0x43, 0x45, 0xFF };
	char t[400];
	u32 i;
	int k = 0;
	u8 v;

	for (i = 0; i < sizeof regs; i++) {
		max_lee(regs[i], &v);
		k += formatear(t + k, sizeof t - k, "%s%02X=%02X", k ? " " : "", regs[i], v);
		if (k > 100 || i + 1 == sizeof regs) {
			lpe_apunta("códec (%s): %s", cuando, t);
			k = 0;
		}
	}
}
