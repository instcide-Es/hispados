/* frontal.c - (CONSOLAS) la ventana de Hispa-Nes y de Hispa-System en
 * Hispa-Pentium: lo mismo para las dos consolas (nes.c y sms.c, con la
 * interfaz de consola.h); se compila dos veces, con -DNES (HISPANES.BIN) y
 * con -DSMS (HISPASMS.BIN). Lo de la ventana, el lienzo, los menús, los
 * avisos y los ajustes es el marco de los juegos (nucleo32/juegos/juego.c).
 *
 * Lo mismo que en Hispa-386 (docs/HISPANES.md, docs/HISPASMS.md):
 * - empieza en pausa (corre un segundo para que se vea su pantalla y se
 *   queda quieta con «En pausa»; sigue con cualquier tecla, un clic en la
 *   imagen o un botón del mando; P para y sigue); y se para sola, callada y
 *   sin letrero, mientras hay un menú o un diálogo, o la ventana no es la
 *   activa (el teclado no es suyo: la 182, 7);
 * - «Abrir cartucho» empieza en la última carpeta (se apunta en los
 *   ajustes: Carpeta=), con las unidades a la vista: no hay ninguna ruta
 *   fija; los .SAV van al lado del cartucho (si allí no se puede escribir,
 *   la zona protegida, a la carpeta de ajustes del usuario);
 * - la imagen, a escala entera (x1 a x4) en la ventana o a pantalla
 *   completa (F11) con la mayor que quepa, centrada y sin parpadeos: cada
 *   cuadro se sube entero y el núcleo lo compone justo tras el retrazo (la
 *   250, 2). Con un retrazo de verdad casi a la frecuencia de la consola, un
 *   cuadro por refresco (y el sonido, a la medida); si no, por el reloj de
 *   microsegundos (la 250, 0);
 * - (CONSOLAS-RITMO) manda el reloj (ritmo.c): lo que dura un cuadro sale de
 *   las muestras de sonido que da la consola (siempre las da, aunque esté
 *   callada); si se va tarde, se emula sin dibujar (como mucho 3 seguidos),
 *   y con más de 100 ms de retraso se pone en hora;
 * - el sonido, un canal del servicio de sonido (SONIDO.BIN, la 190) a
 *   44.100 Hz, con unos 80 ms en la cola (además de los 80 que mezcla el
 *   servicio por delante de la tarjeta), sin esperar nunca: lo de cada
 *   cuadro se remuestrea unas décimas por mil (ajuste fino, ritmo.c) para
 *   que se quede ahí aunque el reloj de la tarjeta no sea el del procesador;
 *   con menos de 10 ms, silencio hasta 80; con más de 240, se tira;
 * - el teclado (las teclas pulsadas de verdad: la 181), con los nombres del
 *   teclado español y elegibles; y los mandos del núcleo, USB y Bluetooth (la
 *   250, 5): la cruceta (o la palanca izquierda) y los botones según el
 *   mando (el Pro Controller con el informe 3Fh, el DualShock 4, y
 *   cualquiera con la correspondencia de Hispa-386), también elegibles.
 *
 * Para las pruebas: /GUION=ruta (los botones del jugador 1 por cuadros, sin
 * pausa: «cuadro botones» en hexadecimal y «cuadro suma», que dice por el
 * puerto serie el CRC32 de la imagen de ese cuadro), F12 (el estado por el
 * puerto serie), /MIRA=dir,dir (lo que hay en esas direcciones de la RAM de
 * la consola, en el estado), /MUDO, /X1 ... /X4 y /COMPLETA.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "juego.h"
#include "consola.h"
#include "ritmo.h"		/* (CONSOLAS-RITMO) */
#include "../hispac/letra_sistema.h"    /* (0.8.29) la letra del sistema, la 43: hl_letra_sistema() */

#ifdef NES
#include "nes.h"
#define C (&consola_nes)
#define NOMBRE "Hispa-Nes"
#define PRE "hispanes"
#define INI "HISPANES.INI"
#define CARPETA "NES"
#define MUESTRA "HISPA1.NES"
#define MUESTRA_NOMBRE "Cometas"
static const char *const EXT[] = { "NES", 0 };
static c_u8 lee_ram(c_u16 d) { return nes_ram(d); }
#elif defined(SMS)
#include "sms.h"
#define C (&consola_sms)
#define NOMBRE "Hispa-System"
#define PRE "hispasms"
#define INI "HISPASMS.INI"
#define CARPETA "SMS"
#define MUESTRA "BUZO.SMS"
#define MUESTRA_NOMBRE "Buzo"
static const char *const EXT[] = { "SMS", "SG", 0 };
static c_u8 lee_ram(c_u16 d) { return sms_ram(d); }
#elif defined(ZX)
#include "zx.h"
#define C (&consola_zx)
#define NOMBRE "Hispa-Spectrum"
#define PRE "hispazx"
#define INI "HISPAZX.INI"
#define CARPETA "ZX"
#define MUESTRA "PRUEBA48.Z80"
#define MUESTRA_NOMBRE "La prueba de Hispa-Spectrum"
static const char *const EXT[] = { "Z80", "SNA", "TAP", "TZX", 0 };
static c_u8 lee_ram(c_u16 d) { return zx_ram(d); }
#else
#error "frontal.c: -DNES, -DSMS o -DZX"
#endif
#ifdef ZX
#define QUE "programa"
#else
#define QUE "cartucho"
#endif
/* (ZX) los archivos que se buscan en el diálogo de abrir (las ROM, aparte) */
static const char *const *ext_dialogo = EXT;

#define ALTO_ESTADO 20
#define HZ_SONIDO 44100
#define MAX_RUTA 200

/* ------------------------------------------------------------ las llamadas nuevas */
#define SC_MM 250
static int hay_reloj_us = 1;
static u64 reloj_us(void)
{
	u32 v[2] = { 0, 0 };

	if (hay_reloj_us && !ES_ERROR(sc(SC_MM, 0, (u32)v, 0)))
		return ((u64)v[1] << 32) | v[0];
	hay_reloj_us = 0;
	return (u64)jg_tics() * (1000000u / jg_hz);
}

/* ------------------------------------------------------------ varios */
static void copia(char *d, int cabe, const char *o)
{
	int i;

	for (i = 0; i < cabe - 1 && o[i]; i++)
		d[i] = o[i];
	d[i] = 0;
}

static int mayus(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

static int igual_sin(const char *a, const char *b)
{
	while (*a && *b && mayus((unsigned char)*a) == mayus((unsigned char)*b))
		a++, b++;
	return !*a && !*b;
}

static u32 crc_tabla[256];
static u32 crc32(const u8 *d, u32 n)
{
	u32 c = 0xFFFFFFFFu, i;

	if (!crc_tabla[1])
		for (i = 0; i < 256; i++) {
			u32 k = i, j;

			for (j = 0; j < 8; j++)
				k = k & 1 ? 0xEDB88320u ^ (k >> 1) : k >> 1;
			crc_tabla[i] = k;
		}
	for (i = 0; i < n; i++)
		c = crc_tabla[(c ^ d[i]) & 0xFF] ^ (c >> 8);
	return c ^ 0xFFFFFFFFu;
}

typedef struct {
	u8 letra, clase, medio, solo;
	u32 total_k, libre_k, del_sistema;
	char nombre[41], etiqueta[12];
	u8 quitable, relleno[2];
} info_unidad;

static char letra_sistema(void)
{
	/* (0.8.29, COMPROBACIÓN 0.8.28 de Claude 1) la de la función de todos
	 * (hispac/letra_sistema.h); sin unidad del sistema, «?» (antes «C»: el
	 * disco de dentro, aunque no fuera el del sistema) */
	return hl_letra_sistema();
}

static int existe(const char *ruta)
{
	u32 m = sc(SC_ABRIR, (u32)ruta, PARA_LEER, 0);

	if (ES_ERROR(m))
		return 0;
	sc(SC_CERRAR, m, 0, 0);
	return 1;
}

/* el archivo entero (con malloc; 0 si no se puede o pasa de «max») */
static u8 *lee_todo(const char *ruta, u32 *largo, u32 max)
{
	u32 m = sc(SC_ABRIR, (u32)ruta, PARA_LEER, 0), n, k = 0;
	u8 *d;

	if (ES_ERROR(m))
		return 0;
	n = sc(SC_LARGO, m, 0, 0);
	if (ES_ERROR(n) || n > max) {
		sc(SC_CERRAR, m, 0, 0);
		return 0;
	}
	/* (auditoría 02/12/2026, BAJOS) 1 KB y 32 de más, a cero: una ROM de
	 * SMS de menos de 1 KB (el primer KB se mapea siempre) y las cabeceras
	 * de los bloques TZX (se leen hasta p + 19) leen ceros, no el montón */
	d = (u8 *)malloc(n + 1024 + 32);
	if (!d) {
		sc(SC_CERRAR, m, 0, 0);
		return 0;
	}
	memset(d + n, 0, 1024 + 32);
	while (k < n) {
		u32 r = sc(SC_LEER, m, (u32)(d + k), MIN(n - k, 65536u));

		if (ES_ERROR(r) || !r)
			break;
		k += r;
	}
	sc(SC_CERRAR, m, 0, 0);
	*largo = k;
	return d;
}

static int escribe_todo(const char *ruta, const u8 *d, u32 n)
{
	u32 m = sc(SC_ABRIR, (u32)ruta, PARA_CREAR, 0), r;

	if (ES_ERROR(m))
		return 0;
	r = sc(SC_ESCRIBIR_ARCHIVO, m, (u32)d, n);
	sc(SC_CERRAR, m, 0, 0);
	return !ES_ERROR(r) && r == n;
}

/* ------------------------------------------------------------ el estado */
static u8 *rom;				/* el cartucho puesto */
static u32 rom_n;
static int hay_cartucho;
static char rom_ruta[MAX_RUTA];		/* la del sistema (nombres cortos) */
static char rom_visto[96];		/* su nombre largo, en UTF-8 */
static char sav_ruta[MAX_RUTA];
static u32 sav_cambios, sav_desde, sav_ultimo;	/* (en tics) */
static int sav_sucio;

static int pausa_usuario;		/* con el letrero */
static int cuadros_inicio;		/* los que corre al abrir antes de la pausa */
static int parada;			/* sin letrero: menú, diálogo, otra ventana */
static int escala = 2;			/* en la ventana */
static int sonido_si = 1;
static int pal;				/* (SMS) 50 Hz */
static int diseno_sucio = 1, imagen_nueva;
static int img_x, img_y, img_e;	/* dónde va la imagen en LZ y a qué escala */
static int img_an, img_al;		/* (CONSOLAS-RÁPIDAS) lo que ocupa (con «estirar», no es la escala por la consola) */
static int estirar;			/* (CONSOLAS-RÁPIDAS) a pantalla completa: estirada (con su proporción) en vez de a escala entera */
static int contador;			/* (CONSOLAS-RÁPIDAS) el contador de cuadros (F9) */
static int tabla_x[2048];		/* (CONSOLAS-RÁPIDAS) estirada: de qué columna de la consola sale cada una */
static int tabla_y[2048];		/* y cada fila */
static u32 cuadro_n;			/* los emulados desde que se abrió el cartucho */
static u32 por_segundo, cuenta_seg, seg_desde;
static int cuadro_nuevo;		/* (CONSOLAS-RÁPIDAS) hay una imagen nueva de la consola (para contar las que se ven) */
static char muestra_ruta[MAX_RUTA];
static char carpeta_cartuchos[MAX_RUTA];

/* ------------------------------------------------------------ las teclas */
/* los botones de la consola que se eligen, en su orden */
#ifdef NES
#define N_BOTONES 8
static const char *const nombre_boton[N_BOTONES] = { "Arriba", "Abajo", "Izquierda", "Derecha", "A", "B", "Select", "Start" };
static const u32 cb_boton[N_BOTONES] = { CB_ARRIBA, CB_ABAJO, CB_IZQ, CB_DER, CB_A, CB_B, CB_SELECT, CB_START };
static const u8 tecla_siempre[N_BOTONES] = { 0xC8, 0xD0, 0xCB, 0xCD, 0x2D, 0x2C, 0x2A, 0x1C };	/* flechas, X, Z, Mayús, Intro */
#elif defined(ZX)
/* (ZX) el teclado es el del Spectrum (zx_tecla_matriz); aquí, el joystick */
#define N_BOTONES 5
static const char *const nombre_boton[N_BOTONES] = { "Arriba", "Abajo", "Izquierda", "Derecha", "Disparo" };
static const u32 cb_boton[N_BOTONES] = { CB_ARRIBA, CB_ABAJO, CB_IZQ, CB_DER, CB_A };
static const u8 tecla_siempre[N_BOTONES] = { 0, 0, 0, 0, 0 };
#else
#define N_BOTONES 7
static const char *const nombre_boton[N_BOTONES] = { "Arriba", "Abajo", "Izquierda", "Derecha", "Botón 1", "Botón 2", "Pausa (de la consola)" };
static const u32 cb_boton[N_BOTONES] = { CB_ARRIBA, CB_ABAJO, CB_IZQ, CB_DER, CB_B, CB_A, CB_START };
static const u8 tecla_siempre[N_BOTONES] = { 0xC8, 0xD0, 0xCB, 0xCD, 0x2C, 0x2D, 0x1C };	/* flechas, Z, X, Intro */
#endif
/* (y el de Hispa-Pentium: parar y seguir, que en el teclado es la P) */
#define B_PAUSA N_BOTONES
static u8 tecla_de[N_BOTONES];

static const char *const nombres_tecla[0x59] = {
	0, "Esc", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "'", "¡", "Retroceso", "Tab",
	"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "`", "+", "Intro", "Control", "A", "S",
	"D", "F", "G", "H", "J", "K", "L", "Ñ", "´", "º", "Mayús", "Ç", "Z", "X", "C", "V",
	"B", "N", "M", ",", ".", "-", "Mayús derecha", "* del teclado numérico", "Alt", "Espacio", "Bloq Mayús", "F1", "F2", "F3", "F4", "F5",
	"F6", "F7", "F8", "F9", "F10", "Bloq Num", "Bloq Despl", "7 del teclado numérico", "8 del teclado numérico", "9 del teclado numérico",
	"- del teclado numérico", "4 del teclado numérico", "5 del teclado numérico", "6 del teclado numérico", "+ del teclado numérico", "1 del teclado numérico",
	"2 del teclado numérico", "3 del teclado numérico", "0 del teclado numérico", ", del teclado numérico", 0, 0, "<", "F11", "F12",
};

static const char *nombre_tecla(int k, char *t, int cabe)
{
	const char *n = 0;

	if (k > 0 && k < 0x59)
		n = nombres_tecla[k];
	else
		switch (k) {
		case 0x9C: n = "Intro del teclado numérico"; break;
		case 0x9D: n = "Control derecho"; break;
		case 0xB5: n = "/ del teclado numérico"; break;
		case 0xB8: n = "Alt Gr"; break;
		case 0xC7: n = "Inicio"; break;
		case 0xC8: n = "Flecha arriba"; break;
		case 0xC9: n = "Re Pág"; break;
		case 0xCB: n = "Flecha izquierda"; break;
		case 0xCD: n = "Flecha derecha"; break;
		case 0xCF: n = "Fin"; break;
		case 0xD0: n = "Flecha abajo"; break;
		case 0xD1: n = "Av Pág"; break;
		case 0xD2: n = "Insert"; break;
		case 0xD3: n = "Supr"; break;
		}
	if (!k)
		n = "(ninguna)";
	if (n)
		copia(t, cabe, n);
	else
		snprintf(t, (size_t)cabe, "la tecla %02X", (unsigned)k);
	return t;
}

/* las que no se pueden elegir: Esc, la P, las F y las de bloquear */
static int tecla_reservada(int k)
{
	return k == 0x01 || k == 0x19 || (k >= 0x3B && k <= 0x44) || k == 0x57 || k == 0x58 || k == 0x3A || k == 0x45 || k == 0x46;
}

/* ------------------------------------------------------------ los mandos */
#define N_MANDOS 4
static u32 md[N_MANDOS][16];
static u32 md_antes_bot[N_MANDOS];
static int md_jugador[2] = { -1, -1 };	/* qué mando es el de cada jugador */
static u32 mando_cb[2];			/* lo que dice cada uno, en CB_* */
static u32 boton_de[N_BOTONES + 1];	/* los del mando del jugador 1 (su máscara) para cada botón */
static u32 md_vid_pid;			/* de qué mando son */
static int md_cruceta_palanca = 1;	/* la palanca izquierda también mueve */

static int es_switch(const u32 *d) { return d[4] == 0x057E && (d[5] == 0x2009 || d[5] == 0x2006 || d[5] == 0x2007); }
static int es_ds4(const u32 *d) { return d[4] == 0x054C && (d[5] == 0x05C4 || d[5] == 0x09CC || d[5] == 0x0BA0); }
/* (0.8.16, MANDOS-1) configurado (MANDOS.INI, o el de fábrica del DualShock 4 y del
 * de Switch): sus botones llegan en el orden de dentro, tipo Xbox, por su sitio: A 0
 * (abajo), B 1 (derecha), X 2 (izquierda), Y 3 (arriba), LB 4, RB 5, LT 6, RT 7, View
 * 8, Menu 9, L3 10, R3 11, Home 12 y Captura 13 */
static int configurado(const u32 *d) { return ((d[0] >> 17) & 3) != 0; }

static const char *nombre_mando(const u32 *d, char *t, int cabe)
{
	const char *bt = (d[0] & 0x10000) ? " (Bluetooth)" : " (USB)";

	if (es_switch(d))
		snprintf(t, (size_t)cabe, "Pro Controller%s", bt);
	else if (es_ds4(d))
		snprintf(t, (size_t)cabe, "DualShock 4%s", bt);
	else
		snprintf(t, (size_t)cabe, "Mando %04X:%04X%s", (unsigned)d[4], (unsigned)d[5], bt);
	return t;
}

/* los nombres de los botones de los mandos conocidos (los de «Probar mandos») */
static const char *nombre_boton_mando(const u32 *d, int i, char *t, int cabe)
{
	static const char *const sw[16] = { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "-", "+", "palanca izquierda", "palanca derecha", "Home", "Captura", 0, 0 };
	static const char *const ds4[16] = { "Cuadrado", "Cruz", "Círculo", "Triángulo", "L1", "R1", "L2", "R2", "Share", "Options", "L3", "R3", "PS", "Panel", 0, 0 };
	static const char *const ds4c[16] = { "Cruz", "Círculo", "Cuadrado", "Triángulo", "L1", "R1", "L2", "R2", "Share", "Options", "L3", "R3", "PS", "Panel", 0, 0 };

	if (i < 16 && es_switch(d) && sw[i])
		snprintf(t, (size_t)cabe, "%s (botón %d)", sw[i], i + 1);
	else if (i < 16 && es_ds4(d) && ds4[i])
		snprintf(t, (size_t)cabe, "%s (botón %d)", configurado(d) ? ds4c[i] : ds4[i], i + 1);
	else
		snprintf(t, (size_t)cabe, "botón %d", i + 1);
	return t;
}

static const char *texto_botones(const u32 *d, u32 mascara, char *t, int cabe)
{
	int i, n = 0;
	char b[48];

	t[0] = 0;
	for (i = 0; i < 32; i++)
		if ((mascara >> i) & 1) {
			n += snprintf(t + n, (size_t)(cabe - n), "%s%s", n ? " o " : "", nombre_boton_mando(d, i, b, sizeof b));
			if (n >= cabe - 1)
				break;
		}
	if (!t[0])
		copia(t, cabe, "(ninguno)");
	return t;
}

/* lo de siempre para un mando (por posición: el de abajo y el de la
 * izquierda hacen de B / botón 1; el de la derecha y el de arriba, de A /
 * botón 2); y uno que no se conoce, como HSPJOY en Hispa-386 */
static void botones_siempre(const u32 *d)
{
	u32 nb = d[2];

	memset(boton_de, 0, sizeof boton_de);
	if (es_switch(d) || es_ds4(d) || configurado(d)) {
		/* Switch: B 0, A 1, Y 2, X 3, - 8, + 9, Home 12; DS4 sin configurar:
		 * Cuadrado 0, Cruz 1, Círculo 2, Triángulo 3, Share 8, Options 9, PS 12;
		 * (0.8.16) configurado, como el de Switch: por su sitio (configurado()) */
		u32 abajo_izq = (es_switch(d) || configurado(d)) ? (1u << 0) | (1u << 2) : (1u << 1) | (1u << 0);
		u32 der_arriba = (es_switch(d) || configurado(d)) ? (1u << 1) | (1u << 3) : (1u << 2) | (1u << 3);
#ifdef NES
		boton_de[4] = der_arriba;
		boton_de[5] = abajo_izq;
		boton_de[6] = 1u << 8;
		boton_de[7] = 1u << 9;
#elif defined(ZX)
		boton_de[4] = der_arriba | abajo_izq;
#else
		boton_de[4] = abajo_izq;
		boton_de[5] = der_arriba;
		boton_de[6] = (1u << 9) | (1u << 8);
#endif
		boton_de[B_PAUSA] = 1u << 12;
		return;
	}
#if defined(ZX)
	boton_de[4] = nb >= 4 ? 0xF : (1u << nb) - 1;
#elif defined(NES)
	if (nb <= 4) {
		boton_de[4] = 1u << 0;
		boton_de[5] = 1u << 1;
		boton_de[6] = 1u << 2;
		boton_de[7] = 1u << 3;
	} else {
		boton_de[4] = (1u << 0) | (1u << 3);
		boton_de[5] = (1u << 1) | (1u << 2);
		boton_de[6] = (1u << 6) | (1u << 8);
		boton_de[7] = (1u << 7) | (1u << 9);
	}
#else
	if (nb <= 4) {
		boton_de[4] = 1u << 0;
		boton_de[5] = 1u << 1;
		boton_de[6] = (1u << 2) | (1u << 3);
	} else {
		boton_de[4] = (1u << 0) | (1u << 3);
		boton_de[5] = (1u << 1) | (1u << 2);
		boton_de[6] = (1u << 6) | (1u << 7) | (1u << 8) | (1u << 9);
	}
#endif
	if (nb > 12)
		boton_de[B_PAUSA] = 1u << 12;
}

/* los del mando de ese fabricante y producto, de los ajustes (o los de siempre) */
static void botones_de_mando(const u32 *d)
{
	char clave[24];
	const char *v;
	int i;

	md_vid_pid = (d[4] << 16) | (d[5] & 0xFFFF);
	botones_siempre(d);
	snprintf(clave, sizeof clave, "Mando%04X%04X", (unsigned)d[4], (unsigned)d[5]);
	v = rec_texto(clave);
	for (i = 0; v && *v && i <= B_PAUSA; i++) {
		u32 m = 0;

		while (*v && *v != ',') {
			int c = mayus((unsigned char)*v++);

			m = m * 16 + (u32)(c >= 'A' ? c - 'A' + 10 : c - '0');
		}
		boton_de[i] = m;
		if (*v == ',')
			v++;
	}
}

static void guarda_botones_mando(void)
{
	char clave[24], v[100];
	int i, n = 0;

	if (!md_vid_pid)
		return;
	snprintf(clave, sizeof clave, "Mando%04X%04X", (unsigned)(md_vid_pid >> 16), (unsigned)(md_vid_pid & 0xFFFF));
	for (i = 0; i <= B_PAUSA; i++)
		n += snprintf(v + n, sizeof v - (size_t)n, "%s%X", i ? "," : "", (unsigned)boton_de[i]);
	rec_poner(clave, v);
	rec_guardar();
}

/* lee los cuatro mandos del núcleo; da los botones nuevos del mando de cada jugador */
static u32 nuevos_mando[2];
static void lee_mandos(void)
{
	int k, j, n = 0, quien[2] = { -1, -1 };

	for (k = 0; k < N_MANDOS; k++) {
		if (ES_ERROR(sc(SC_MM, 5, (u32)k, (u32)md[k])) || !md[k][0])
			memset(md[k], 0, sizeof md[k]);
		else if (n < 2)
			quien[n++] = k;
	}
	for (j = 0; j < 2; j++) {
		const u32 *d;
		u32 cb = 0, b, ejes;

		nuevos_mando[j] = 0;
		if (quien[j] != md_jugador[j]) {
			md_jugador[j] = quien[j];
			if (quien[j] >= 0) {
				char t[64];

				serie("%s: jugador %d: %s, %u botones%s\n", PRE, j + 1, nombre_mando(md[quien[j]], t, sizeof t), (unsigned)md[quien[j]][2],
				      md[quien[j]][3] ? ", cruceta" : "");
				if (j == 0)
					botones_de_mando(md[quien[j]]);
				md_antes_bot[quien[j]] = md[quien[j]][6];	/* (lo que ya estaba pulsado no cuenta) */
			}
			diseno_sucio = 1;
		}
		mando_cb[j] = 0;
		if (quien[j] < 0)
			continue;
		d = md[quien[j]];
		b = d[6];
		nuevos_mando[j] = b & ~md_antes_bot[quien[j]];
		md_antes_bot[quien[j]] = b;
		if (d[3] && d[7] < 8) {
			static const u8 dir[8] = { CB_ARRIBA, CB_ARRIBA | CB_DER, CB_DER, CB_ABAJO | CB_DER, CB_ABAJO, CB_ABAJO | CB_IZQ, CB_IZQ, CB_ARRIBA | CB_IZQ };
			cb |= dir[d[7]];
		}
		ejes = (d[0] >> 8) & 0xFF;
		if (md_cruceta_palanca && (ejes & 3) == 3) {
			int x = (int)d[8], y = (int)d[9];

			if (x < -16000)
				cb |= CB_IZQ;
			if (x > 16000)
				cb |= CB_DER;
			if (y < -16000)
				cb |= CB_ARRIBA;
			if (y > 16000)
				cb |= CB_ABAJO;
		}
		if (j == 0) {
			int i;

			for (i = 0; i < N_BOTONES; i++)
				if (b & boton_de[i])
					cb |= cb_boton[i];
		} else {
			/* el segundo, con lo de siempre de su mando */
			u32 guarda[N_BOTONES + 1];
			int i;

			memcpy(guarda, boton_de, sizeof guarda);
			botones_siempre(d);
			for (i = 0; i < N_BOTONES; i++)
				if (b & boton_de[i])
					cb |= cb_boton[i];
			memcpy(boton_de, guarda, sizeof guarda);
		}
		mando_cb[j] = cb;
	}
}

/* ------------------------------------------------------------ los ajustes */
static void lee_ajustes(void)
{
	int i;

	rec_abrir(INI);
	escala = LIMITA(rec_entero("Tamano", 2), 1, 4);
	sonido_si = rec_entero("Sonido", 1) != 0;
	pal = rec_entero("PAL", 0) != 0;
	estirar = rec_entero("Estirar", 0) != 0;	/* (CONSOLAS-RÁPIDAS) */
	contador = rec_entero("Contador", 0) != 0;
	md_cruceta_palanca = rec_entero("Palanca", 1) != 0;
	for (i = 0; i < N_BOTONES; i++) {
		char c[16];

		snprintf(c, sizeof c, "Tecla%d", i + 1);
		tecla_de[i] = (u8)rec_entero(c, tecla_siempre[i]);
	}
}

static void guarda_ajustes(void)
{
	int i;

	rec_poner_entero("Tamano", escala);
	rec_poner_entero("Sonido", sonido_si);
	rec_poner_entero("PAL", pal);
	rec_poner_entero("Estirar", estirar);	/* (CONSOLAS-RÁPIDAS) */
	rec_poner_entero("Contador", contador);
	rec_poner_entero("Palanca", md_cruceta_palanca);
	for (i = 0; i < N_BOTONES; i++) {
		char c[16];

		snprintf(c, sizeof c, "Tecla%d", i + 1);
		rec_poner_entero(c, tecla_de[i]);
	}
	rec_guardar();
}

/* ------------------------------------------------------------ el sonido */
static u32 canal;
static int sonido_abierto;
static c_i16 muestras[8192];
static c_i16 remuestreadas[RT_CABE(8192)];	/* (CONSOLAS-RITMO) con el ajuste fino */
static u32 hz_hechas = HZ_SONIDO;	/* las que se le piden a la consola */
static struct ritmo rt;			/* (CONSOLAS-RITMO) el reloj y el sonido (ritmo.c) */
#define SERVICIO_DELANTE_MS 80		/* lo que SONIDO.BIN mezcla por delante de la tarjeta (servicio.c, rellena) */

static void sonido_abrir(void)
{
	u32 r;

	if (sonido_abierto)
		return;
	sonido_abierto = 1;
	if (arg_hay("/MUDO"))
		return;
	r = sc(190, HZ_SONIDO, 1 | (16 << 8), 0);
	if (ES_ERROR(r) || !r || r > 64) {
		serie("%s: sin sonido (no hay servicio de sonido o tarjeta)\n", PRE);
		return;
	}
	canal = r;
	serie("%s: sonido por el canal %u (%u Hz)\n", PRE, (unsigned)canal, (unsigned)HZ_SONIDO);
}

static void sonido_callar(void)
{
	if (canal)
		sc(192, canal, 3, 0);	/* vaciar la cola: callado ya, sin repetir el último trozo */
	ritmo_corta_sonido(&rt);
}

/* (CONSOLAS-RITMO) silencio a la cola: us microsegundos */
static void sonido_silencio(u32 us)
{
	static c_i16 silencio[HZ_SONIDO / 10];	/* (100 ms) */
	u32 n = (u32)((u64)us * HZ_SONIDO / 1000000u);

	while (n) {
		u32 k = MIN(n, (u32)(sizeof silencio / sizeof silencio[0]));

		sc(191, canal | 0x80000000u, (u32)silencio, k * 2);
		n -= k;
	}
}

/* lo que ha hecho la consola, a la cola. La consola siempre da su sonido (lo
 * que dura un cuadro sale de él); con el sonido quitado, no se escribe. Lo
 * que hay en la cola dice el ajuste fino (ritmo.c); si casi no hay, un
 * silencio delante; si hay de más, se tira el de este cuadro */
static void sonido_dar(void)
{
	int n = C->sonido(muestras, (int)(sizeof muestras / sizeof muestras[0]));
	u32 q, silencio, m;

	ritmo_apunta(&rt, n);
	if (!canal || !sonido_si || n <= 0)
		return;
	q = sc(192, canal, 4, 0);
	if (ES_ERROR(q))
		return;
	if (ritmo_sonido(&rt, (u32)((u64)(q / 2) * 1000000u / HZ_SONIDO), &silencio) == RT_TIRAR)
		return;
	if (silencio)
		sonido_silencio(silencio);
	m = ritmo_remuestrea(&rt, muestras, (u32)n, remuestreadas, (u32)(sizeof remuestreadas / sizeof remuestreadas[0]));
	sc(191, canal | 0x80000000u, (u32)remuestreadas, m * 2);
}

/* ------------------------------------------------------------ el cartucho */
static void ruta_sav(const char *rom_r, char *d, int cabe)
{
	char *p;

	copia(d, cabe, rom_r);
	p = strrchr(d, '.');
	if (p && !strchr(p, '\\'))
		*p = 0;
	if ((int)strlen(d) + 5 < cabe)
		strcat(d, ".SAV");
}

/* la de la carpeta de ajustes (si al lado del cartucho no se puede) */
static void ruta_sav_ajustes(char *d, int cabe)
{
	const char *r = rec_ruta(), *b = strrchr(sav_ruta, '\\');
	int n;

	copia(d, cabe, r);
	n = (int)(strrchr(d, '\\') ? strrchr(d, '\\') - d : 0);
	d[n] = 0;
	snprintf(d + n, (size_t)(cabe - n), "\\%s", b ? b + 1 : sav_ruta);
}

static c_u8 *pila_dentro(c_u32 *n)
{
#ifdef SMS
	return sms_pila_dentro(n);
#else
	return C->pila(n);
#endif
}

static void sav_leer(void)
{
	c_u32 n = 0;
	c_u8 *p = pila_dentro(&n);
	u8 *d;
	u32 k = 0;
	char otra[MAX_RUTA];

	sav_sucio = 0;
	sav_cambios = C->pila_cambios();
	if (!p || !n)
		return;
	d = lee_todo(sav_ruta, &k, 1u << 20);
	if (!d) {
		ruta_sav_ajustes(otra, sizeof otra);
		d = lee_todo(otra, &k, 1u << 20);
	}
	if (!d)
		return;
	memcpy(p, d, MIN(k, n));
	free(d);
#ifdef SMS
	sms_pila_usada();
#endif
	sav_cambios = C->pila_cambios();
	serie("%s: partida guardada leída (%u octetos)\n", PRE, (unsigned)k);
}

static void sav_guardar(void)
{
	c_u32 n = 0;
	c_u8 *p;
	char otra[MAX_RUTA];

	if (!hay_cartucho || !sav_sucio)
		return;
	p = C->pila(&n);
	sav_sucio = 0;
	if (!p || !n)
		return;
	if (escribe_todo(sav_ruta, p, n)) {
		serie("%s: partida guardada en %s\n", PRE, sav_ruta);
		return;
	}
	ruta_sav_ajustes(otra, sizeof otra);
	if (escribe_todo(otra, p, n))
		serie("%s: partida guardada en %s (al lado del cartucho no se puede)\n", PRE, otra);
	else
		serie("%s: no se puede guardar la partida (%s)\n", PRE, otra);
}

/* dos segundos tras el último cambio, o a los treinta si no para */
static void sav_mirar(void)
{
	u32 c, t = jg_tics();

	if (!hay_cartucho)
		return;
	c = C->pila_cambios();
	if (c != sav_cambios) {
		if (!sav_sucio)
			sav_desde = t;
		sav_sucio = 1;
		sav_ultimo = t;
		sav_cambios = c;
	}
	if (sav_sucio && (t - sav_ultimo >= 2 * jg_hz || t - sav_desde >= 30 * jg_hz))
		sav_guardar();
}

static void titulo_ventana(void)
{
	char t[160];

	if (hay_cartucho)
		snprintf(t, sizeof t, "%s - %s", NOMBRE, rom_visto);
	else
		snprintf(t, sizeof t, "%s", NOMBRE);
	jg_titulo(t);
}

static void sonido_a_medida(void);
static void pon_menus(void);
#ifdef ZX
static int elegir_roms(void);
static void clave_joy(char *c, int cabe);
static int joystick;
#endif

/* abre el cartucho de «ruta» (nombres cortos); «visto», su nombre largo */
static int abre_cartucho(const char *ruta, const char *visto)
{
	u32 n = 0;
	u8 *d = lee_todo(ruta, &n, 6u << 20);
	char error[160], antes[MAX_RUTA];

	if (!d) {
		char t[300];

		snprintf(t, sizeof t, "No se puede leer «%s» (o pasa de 6 MB).", visto);
		jg_aviso("Abrir cartucho", t);
		return 0;
	}
	sav_guardar();
	copia(antes, sizeof antes, rom_ruta);
	error[0] = 0;
	C->opcion("pal", pal);
#ifdef ZX
	{
		const char *e = strrchr(ruta, '.');
		char c[32];

		zx_formato(e ? e + 1 : "Z80");
		copia(rom_ruta, sizeof rom_ruta, ruta);	/* (para la clave del joystick) */
		clave_joy(c, sizeof c);
		joystick = rec_entero(c, joystick);
		C->opcion("joystick", joystick);
	}
#endif
	if (C->cargar(d, n, error, sizeof error)) {
		char t[300];

		serie("%s: no vale %s: %s\n", PRE, ruta, error);
		copia(rom_ruta, sizeof rom_ruta, antes);
#ifdef ZX
		{
			/* (si lo que falta es una ROM: se pide, y otra vez) */
			const char *q;
			int falta_rom = 0;

			for (q = error; *q; q++)
				if (!strncmp(q, "ROM", 3))
					falta_rom = 1;
			if (falta_rom && elegir_roms()) {
				free(d);
				return abre_cartucho(ruta, visto);
			}
		}
#endif
		snprintf(t, sizeof t, "«%s» no se puede abrir: %s", visto, error[0] ? error : "no es un cartucho que se conozca.");
		free(d);
		/* (el de antes, otra vez) */
		if (hay_cartucho && C->cargar(rom, rom_n, error, sizeof error))
			hay_cartucho = 0;
		if (hay_cartucho)
			sav_leer();
		jg_aviso("Abrir cartucho", t);
		diseno_sucio = 1;
		return 0;
	}
	free(rom);
	rom = d;
	rom_n = n;
	hay_cartucho = 1;
	copia(rom_ruta, sizeof rom_ruta, ruta);
	copia(rom_visto, sizeof rom_visto, visto);
	ruta_sav(ruta, sav_ruta, sizeof sav_ruta);
	sav_leer();
	sonido_a_medida();
	cuadro_n = 0;
	cuadros_inicio = arg_hay("/GUION") ? 0 : 60;
	pausa_usuario = 0;
	diseno_sucio = 1;
	titulo_ventana();
#ifdef ZX
	pon_menus();
#endif
	serie("%s: cartucho %s (%s): %s\n", PRE, ruta, visto, C->descripcion());
	return 1;
}

/* ------------------------------------------------------------ el guion (las pruebas) */
#define MAX_GUION 512
static struct { u32 cuadro, botones; int suma; } guion[MAX_GUION];	/* suma: 1 decir la suma; 2 pararse ahí */
static int n_guion, i_guion, guion_parado;
static u32 guion_botones;
static int con_guion;
static u16 mira_dir[8];
static int n_mira;

static u32 hex(const char **p)
{
	u32 v = 0;

	while (**p == ' ')
		(*p)++;
	for (;;) {
		int c = mayus((unsigned char)**p);

		if (c >= '0' && c <= '9')
			v = v * 16 + (u32)(c - '0');
		else if (c >= 'A' && c <= 'F')
			v = v * 16 + (u32)(c - 'A' + 10);
		else
			break;
		(*p)++;
	}
	return v;
}

static void lee_guion(const char *ruta)
{
	u32 n = 0;
	u8 *d = lee_todo(ruta, &n, 65536);
	const char *p;

	if (!d) {
		serie("%s: no está el guion %s\n", PRE, ruta);
		return;
	}
	d[n] = 0;
	p = (const char *)d;
	while (*p && n_guion < MAX_GUION) {
		u32 c = 0;

		while (*p == ' ' || *p == '\r' || *p == '\n')
			p++;
		if (*p == ';' || *p == '#') {
			while (*p && *p != '\n')
				p++;
			continue;
		}
		if (*p < '0' || *p > '9')
			break;
		while (*p >= '0' && *p <= '9')
			c = c * 10 + (u32)(*p++ - '0');
		while (*p == ' ')
			p++;
		guion[n_guion].cuadro = c;
		if (!strncmp(p, "suma", 4)) {
			guion[n_guion].suma = 1;
			p += 4;
		} else if (!strncmp(p, "para", 4)) {
			guion[n_guion].suma = 2;
			p += 4;
		} else
			guion[n_guion].botones = hex(&p);
		n_guion++;
		while (*p && *p != '\n')
			p++;
	}
	free(d);
	con_guion = 1;
	serie("%s: guion %s: %d líneas\n", PRE, ruta, n_guion);
}

/* ------------------------------------------------------------ correr */
static int sincronizado;		/* un cuadro por refresco */
static u32 hz_pantalla_x100;
static u32 refresco_us;			/* (CONSOLAS-RITMO) lo que dura un refresco (0: no se sabe) */
static int refresco_vale = 1;
static int callado;			/* (la cola, ya vaciada al pararse) */
static int menu_abierto, ancho_barra;	/* un menú de la barra abierto */

/* la frecuencia de la pantalla (la 250, 3) y si se va a un cuadro por refresco */
static void sonido_a_medida(void)
{
	u32 d6[6] = { 0 }, hz_c = C->hz_mil();

	sincronizado = 0;
	hz_hechas = HZ_SONIDO;
	refresco_us = 0;
	if (sc(SC_MM, 3, (u32)d6, 0) == 1 && (d6[0] & 1) && d6[2] > 2000) {
		u32 hz_p = d6[2];	/* x 100 */
		int dif = (int)(hz_c / 10) - (int)hz_p;

		hz_pantalla_x100 = hz_p;
		refresco_us = d6[1];
		if (dif < 0)
			dif = -dif;
		if ((u32)dif * 1000 < hz_p * 15 && !arg_hay("/RELOJ")) {
			/* (a menos de un 1,5 %: un cuadro por refresco, y el sonido a la par) */
			sincronizado = 1;
			hz_hechas = (u32)((u64)HZ_SONIDO * hz_c / ((u64)hz_p * 10));
		}
	} else {
		hz_pantalla_x100 = d6[2];
		if (d6[1] >= 5000 && d6[1] <= 50000)
			refresco_us = d6[1];	/* (a ritmo fijo: el del núcleo) */
	}
	C->sonido_hz(hz_hechas);
	/* (CONSOLAS-RITMO) con otras muestras por cuadro, la duración se mide de nuevo */
	ritmo_olvida_cuadros(&rt);
	ritmo_reloj_de_nuevo(&rt);
	serie("%s: la consola a %u,%03u Hz; la pantalla a %u,%02u Hz (%s); el sonido de la consola a %u Hz\n", PRE, (unsigned)(hz_c / 1000),
	      (unsigned)(hz_c % 1000), (unsigned)(hz_pantalla_x100 / 100), (unsigned)(hz_pantalla_x100 % 100),
	      sincronizado ? "un cuadro por refresco" : "por el reloj", (unsigned)hz_hechas);
}

/* (CONSOLAS-RITMO) lo que dura un cuadro: el de su sonido (a 44.100 Hz) */
static u32 periodo_us(void)
{
	return ritmo_periodo_us(&rt, HZ_SONIDO, (u32)(1000000000u / C->hz_mil()));
}

static u32 botones_teclado(void)
{
	u32 cb = 0;
	int i;

	if (!jg_activa)
		return 0;
	for (i = 0; i < N_BOTONES; i++)
		if (tecla_de[i] && tecla(tecla_de[i]))
			cb |= cb_boton[i];
	return cb;
}

#ifdef ZX
/* ------------------------------------------------------------ (ZX) el teclado del Spectrum */
/* cada tecla del PC: su semifila (0 = FEFE ... 7 = 7FFE), su bit y si va con
 * Caps Shift (1) o Symbol Shift (2). Mayús = Caps Shift; Control (y Alt Gr) =
 * Symbol Shift; lo demás, como pone en la tecla del teclado español */
static const struct { u8 sc, fila, bit, con; } zx_mapa[] = {
	{ 0x2A, 0, 0, 0 }, { 0x36, 0, 0, 0 }, { 0x2C, 0, 1, 0 }, { 0x2D, 0, 2, 0 }, { 0x2E, 0, 3, 0 }, { 0x2F, 0, 4, 0 },
	{ 0x1E, 1, 0, 0 }, { 0x1F, 1, 1, 0 }, { 0x20, 1, 2, 0 }, { 0x21, 1, 3, 0 }, { 0x22, 1, 4, 0 },
	{ 0x10, 2, 0, 0 }, { 0x11, 2, 1, 0 }, { 0x12, 2, 2, 0 }, { 0x13, 2, 3, 0 }, { 0x14, 2, 4, 0 },
	{ 0x02, 3, 0, 0 }, { 0x03, 3, 1, 0 }, { 0x04, 3, 2, 0 }, { 0x05, 3, 3, 0 }, { 0x06, 3, 4, 0 },
	{ 0x0B, 4, 0, 0 }, { 0x0A, 4, 1, 0 }, { 0x09, 4, 2, 0 }, { 0x08, 4, 3, 0 }, { 0x07, 4, 4, 0 },
	{ 0x19, 5, 0, 0 }, { 0x18, 5, 1, 0 }, { 0x17, 5, 2, 0 }, { 0x16, 5, 3, 0 }, { 0x15, 5, 4, 0 },
	{ 0x1C, 6, 0, 0 }, { 0x9C, 6, 0, 0 }, { 0x26, 6, 1, 0 }, { 0x25, 6, 2, 0 }, { 0x24, 6, 3, 0 }, { 0x23, 6, 4, 0 },
	{ 0x39, 7, 0, 0 }, { 0x1D, 7, 1, 0 }, { 0x9D, 7, 1, 0 }, { 0xB8, 7, 1, 0 }, { 0x32, 7, 2, 0 }, { 0x31, 7, 3, 0 }, { 0x30, 7, 4, 0 },
	/* las de más: Retroceso (Caps+0), las flechas (Caps+5 6 7 8), «,» «.» «-» «+» (con Symbol) */
	{ 0x0E, 4, 0, 1 }, { 0xCB, 3, 4, 1 }, { 0xD0, 4, 4, 1 }, { 0xC8, 4, 3, 1 }, { 0xCD, 4, 2, 1 },
	{ 0x33, 7, 3, 2 }, { 0x34, 7, 2, 2 }, { 0x35, 6, 3, 2 }, { 0x1B, 6, 2, 2 },
};

static void zx_matriz(c_u8 m[8])
{
	unsigned i;

	memset(m, 0, 8);
	if (!jg_activa || con_guion)
		return;
	for (i = 0; i < sizeof zx_mapa / sizeof zx_mapa[0]; i++)
		if (tecla(zx_mapa[i].sc)) {
			m[zx_mapa[i].fila] |= (c_u8)(1u << zx_mapa[i].bit);
			if (zx_mapa[i].con == 1)
				m[0] |= 1;
			else if (zx_mapa[i].con == 2)
				m[7] |= 2;
		}
}

/* ------------------------------------------------------------ (ZX) las ROM del usuario */
static u8 *rom48, *rom128[2];
static int roms_puestas;

static u8 *lee_rom(const char *carpeta, const char *nombre, u32 quiero)
{
	char r[MAX_RUTA];
	u32 n = 0;
	u8 *d;

	snprintf(r, sizeof r, "%s%s%s", carpeta, carpeta[0] && carpeta[strlen(carpeta) - 1] == '\\' ? "" : "\\", nombre);
	d = lee_todo(r, &n, quiero);
	if (d && n != quiero) {
		free(d);
		d = 0;
	}
	return d;
}

/* las de esa carpeta: 48.ROM; 128-0.ROM y 128-1.ROM, o 128.ROM de 32 KB. Da cuántas */
static int pon_roms(const char *carpeta)
{
	u8 *a = lee_rom(carpeta, "48.ROM", 16384), *b0 = lee_rom(carpeta, "128-0.ROM", 16384), *b1 = lee_rom(carpeta, "128-1.ROM", 16384);

	if (!b0 || !b1) {
		u8 *t = lee_rom(carpeta, "128.ROM", 32768);

		if (t) {
			free(b0);
			free(b1);
			b0 = t;
			b1 = t + 16384;	/* (dentro de la misma: no se libera aparte) */
		}
	}
	if (!a && !b0) {
		free(b1);
		return 0;
	}
	zx_pon_roms(a, b0, b1);
	if (rom128[1] && rom128[1] != rom128[0] + 16384)
		free(rom128[1]);
	free(rom48);
	free(rom128[0]);
	rom48 = a;
	rom128[0] = b0;
	rom128[1] = b1;
	roms_puestas = (a ? 1 : 0) + (b0 && b1 ? 2 : 0);
	serie("%s: las ROM de %s: %s%s\n", PRE, carpeta, a ? "48K " : "", b0 && b1 ? "128K" : "");
	return roms_puestas;
}
#endif

/* la de la imagen en RGB (3 octetos por punto, fila a fila: la de nes_nativo y sms_nativo) */
static u32 crc_rgb(void)
{
	const u32 *o = C->imagen();
	u32 c = 0xFFFFFFFFu, i, n = (u32)(C->an * C->al);

	crc32((const u8 *)"", 0);	/* (la tabla) */
	for (i = 0; i < n; i++) {
		u32 p = o[i];

		c = crc_tabla[(c ^ (p >> 16)) & 0xFF] ^ (c >> 8);
		c = crc_tabla[(c ^ (p >> 8)) & 0xFF] ^ (c >> 8);
		c = crc_tabla[(c ^ p) & 0xFF] ^ (c >> 8);
	}
	return c ^ 0xFFFFFFFFu;
}

static void un_cuadro(void)
{
	u32 m1, m2;
	static u32 teclado_antes;

	if (con_guion) {
		while (i_guion < n_guion && guion[i_guion].cuadro <= cuadro_n) {
			if (!guion[i_guion].suma)
				guion_botones = guion[i_guion].botones;
			i_guion++;
		}
		m1 = guion_botones;
		m2 = 0;
	} else {
		u32 bt = botones_teclado();

		if (bt != teclado_antes)
			serie("%s: teclado: botones=%02X\n", PRE, (unsigned)bt);	/* (las pruebas) */
		teclado_antes = bt;
		m1 = bt | mando_cb[0];
		m2 = mando_cb[1];
	}
#ifdef ZX
	{
		c_u8 m[8];

		zx_matriz(m);
		zx_teclas(m);
	}
#endif
	C->cuadro(m1, m2);
	cuadro_n++;
	cuenta_seg++;
	imagen_nueva = 1;
	cuadro_nuevo = 1;
	sonido_dar();
	if (con_guion) {
		int k;

		for (k = 0; k < n_guion; k++)
			if (guion[k].suma && guion[k].cuadro == cuadro_n) {
				serie("%s: cuadro %u suma %08X rgb %08X\n", PRE, (unsigned)cuadro_n, (unsigned)crc32(C->puntos(), (u32)(C->an * C->al)),
				      (unsigned)crc_rgb());
				if (guion[k].suma == 2) {
					int d[6];

					guion_parado = 1;
					memset(d, 0, sizeof d);
					sc(SC_VENTANAS_W32, 4, jg_ventana(), (u32)d);
					serie("%s: parada en el cuadro %u; la imagen en %d,%d de la pantalla, x%d (%dx%d)\n", PRE, (unsigned)cuadro_n, d[0] + img_x, d[1] + img_y, img_e,
					      img_an, img_al);	/* (CONSOLAS-RÁPIDAS) lo que ocupa: estirada, no es la escala */
				}
			}
	}
}

/* (CONSOLAS-RITMO) los cuadros que tocan por el reloj: si se va tarde, sin
 * dibujar (como mucho 3 seguidos; ritmo.c). Da en *falta lo que queda para
 * el siguiente (µs) si no toca ninguno */
static void emula(u32 *falta)
{
	*falta = 0;
	while (!guion_parado) {
		int t = ritmo_toca(&rt, reloj_us(), periodo_us(), falta);

		if (t == RT_AUN)
			break;
		un_cuadro();
		if (t == RT_DIBUJAR || (cuadros_inicio && cuadro_n >= (u32)cuadros_inicio))
			break;
	}
}

/* (CONSOLAS-RITMO) la hora (µs) del último refresco (la 250, 3); si no se
 * sabe, ahora */
static u64 hora_refresco(void)
{
	u32 d6[6] = { 0 };
	u64 ahora = reloj_us(), t;

	if (sc(SC_MM, 3, (u32)d6, 0) != 1)
		return ahora;
	t = (ahora & ~(u64)0xFFFFFFFFu) | d6[3];
	if (t > ahora)
		t -= (u64)1 << 32;
	if (ahora - t > 100000)
		return ahora;
	return t;
}

/* ------------------------------------------------------------ (CONSOLAS-RÁPIDAS) el contador
 * Lo que tarda cada imagen que se ve, por partes: emular (la consola), pintar
 * (a escala, en el lienzo del programa), subir (a la ventana: la llamada 34,
 * con la copia del núcleo) y componer (del núcleo a la pantalla, tras el
 * refresco: la 250/9). Con F9 (o /FPS) se ve: en la barra de abajo o, a
 * pantalla completa, en la esquina. Y va al puerto serie y al registro del
 * arranque (ARRANQUE.TXT, la 250/10), para poder medir en un PC de verdad. */
static u32 m_img;			/* en el segundo que va: las imágenes, y lo que han tardado (ciclos del TSC) */
static u64 m_emu, m_pinta, m_subir, m_comp, m_peor, m_mejor = ~0ull;
static u64 tsc_seg, us_seg;		/* el TSC y el reloj en µs al empezar el segundo (para pasar ciclos a µs) */
static u32 v_img, v_cps, v_emu, v_pinta, v_subir, v_comp, v_peor, v_mejor;	/* los del último segundo (µs por imagen) */
static u32 pant[8];			/* la 250/9: cómo va la pantalla */
static int pant_vale = 1;
static u32 reg_desde, reg_seg;		/* (en tics) desde cuándo está así; el último al registro */
static int reg_modo = -1, reg_dichas;
/* (CONSOLAS-RITMO) los tirones: imágenes que llegan con más hueco que el
 * que obliga la pantalla, más medio refresco (ritmo_tiron_us); los del
 * último minuto, por segundos */
static u64 visto_antes;			/* la hora de la última imagen vista */
static u32 m_tir, tir_seg[60], tir_i, tir_llenos, v_tir;

static void mira_tiron(u64 cuando)
{
	u64 d = visto_antes && cuando > visto_antes ? cuando - visto_antes : 0;

	/* (más de 250 ms: una pausa, un diálogo; no es un tirón de la partida) */
	if (d && d < 250000 && d > ritmo_tiron_us(periodo_us(), refresco_vale ? refresco_us : 0))
		m_tir++;
	visto_antes = cuando;
}

static void decimas(char *d, int cabe, u32 us)
{
	snprintf(d, (size_t)cabe, "%u,%u", (unsigned)(us / 1000), (unsigned)(us % 1000 / 100));
}

static const char *nombre_pantalla(void)
{
	if (!pant_vale)
		return "?";
	switch (pant[3]) {
	case 1: return "WC por la PAT";
	case 2: return "WC por un MTRR";
	case 3: return "WC del firmware";
	case 4: return "UC a la fuerza";
	case 5: return "la del firmware";
	case 6: return "sin WC";
	}
	return "?";
}

static void mira_pantalla(void)
{
	if (pant_vale && (ES_ERROR(sc(SC_MM, 9, (u32)pant, 0))))
		pant_vale = 0;
}

/* lo del contador, corto (para la pantalla) */
static void texto_contador(char *t, int cabe)
{
	char ms[16];

	decimas(ms, sizeof ms, v_emu + v_pinta + v_subir + v_comp);
	snprintf(t, (size_t)cabe, "%u img/s · %u c/s · %s ms · %s · %u tirones/min", (unsigned)v_img, (unsigned)v_cps, ms,
		 pant_vale ? (pant[2] ? "WC" : "UC") : "?", (unsigned)v_tir);
}

/* la medida entera: al puerto serie y, con «al_registro», a ARRANQUE.TXT */
static void di_medida(int al_registro)
{
	char t[260], a[16], b[16], c[16], d[16], e[16], f[16], g[40], h[16];

	decimas(a, sizeof a, v_emu + v_pinta + v_subir + v_comp);
	decimas(b, sizeof b, v_emu);
	decimas(c, sizeof c, v_pinta);
	decimas(d, sizeof d, v_subir);
	decimas(e, sizeof e, v_comp);
	decimas(f, sizeof f, v_peor);
	decimas(h, sizeof h, v_mejor);
	if (jg_completa && estirar)
		snprintf(g, sizeof g, "pantalla completa estirada");
	else
		snprintf(g, sizeof g, "%s x%d", jg_completa ? "pantalla completa" : "ventana", img_e);
	snprintf(t, sizeof t, "%s: medida: %s (%dx%d en %dx%d): %u img/s, %u c/s; por imagen %s ms (emular %s, pintar %s, subir %s, componer %s; la mejor %s, la peor %s); pantalla %s",
		 PRE, g, img_an, img_al, LZ.an, LZ.al, (unsigned)v_img, (unsigned)v_cps, a, b, c, d, e, h, f, nombre_pantalla());
	serie("%s\n", t);
	if (al_registro)
		sc(SC_MM, 10, (u32)t, (u32)MIN(strlen(t), 240));
	/* (CONSOLAS-RITMO) el ritmo: los tirones y el sonido */
	/* (la biblioteca de C de aquí no sabe «%+d»: el signo, a mano) */
	snprintf(t, sizeof t, "%s: ritmo: %u tirones/min; un cuadro, %u us (%s); sin dibujar %u, puesto en hora %u; sonido: %d ms en la cola, ajuste %c%d ppm (de %c%d a %c%d), huecos %u, tirados %u",
		 PRE, (unsigned)v_tir, (unsigned)periodo_us(), sincronizado ? "uno por refresco" : "por el reloj", (unsigned)rt.n_sin_dibujo,
		 (unsigned)rt.n_en_hora, rt.delante256 < 0 ? -1 : (int)(rt.delante256 / 256), rt.ppm < 0 ? '-' : '+', (int)(rt.ppm < 0 ? -rt.ppm : rt.ppm),
		 rt.ppm_menor < 0 ? '-' : '+', (int)(rt.ppm_menor < 0 ? -rt.ppm_menor : rt.ppm_menor), rt.ppm_mayor < 0 ? '-' : '+',
		 (int)(rt.ppm_mayor < 0 ? -rt.ppm_mayor : rt.ppm_mayor), (unsigned)rt.n_huecos, (unsigned)rt.n_tirados);
	serie("%s\n", t);
	if (al_registro)
		sc(SC_MM, 10, (u32)t, (u32)MIN(strlen(t), 240));
}

/* cada segundo: lo de ese segundo, y si toca, al registro */
static void segundo_contador(int corre)
{
	int modo = (jg_completa ? 1 : 0) + (jg_completa && estirar ? 2 : 0) + img_e * 4;
	u32 ahora = jg_tics();

	u64 tsc = rdtsc(), us = reloj_us();
	u64 por_ms = us > us_seg && tsc > tsc_seg ? (tsc - tsc_seg) * 1000 / (us - us_seg) : 0;	/* ciclos por ms */

	tsc_seg = tsc;
	us_seg = us;
	mira_pantalla();
	v_img = m_img;
	v_cps = por_segundo;
	if (m_img && por_ms) {
		/* (en el TSC: el reloj en µs puede ir de tic en tic en una máquina virtual) */
		v_emu = (u32)(m_emu * 1000 / por_ms / m_img);
		v_pinta = (u32)(m_pinta * 1000 / por_ms / m_img);
		v_subir = (u32)(m_subir * 1000 / por_ms / m_img);
		v_comp = (u32)(m_comp * 1000 / por_ms / m_img);
		v_peor = (u32)(m_peor * 1000 / por_ms);
		v_mejor = (u32)(m_mejor * 1000 / por_ms);
	} else
		v_emu = v_pinta = v_subir = v_comp = v_peor = v_mejor = 0;
	m_img = m_emu = m_pinta = m_subir = m_comp = m_peor = 0;
	m_mejor = ~0ull;
	if (corre) {
		/* (CONSOLAS-RITMO) los tirones del último minuto */
		u32 i, s = 0;

		tir_seg[tir_i] = m_tir;
		tir_i = (tir_i + 1) % 60;
		if (tir_llenos < 60)
			tir_llenos++;
		for (i = 0; i < 60; i++)
			s += tir_seg[i];
		v_tir = s * 60 / tir_llenos;
	}
	m_tir = 0;
	if (!corre || (con_guion && !arg_hay("/FPS"))) {
		reg_modo = -1;
		return;
	}
	if (modo != reg_modo) {
		reg_modo = modo;
		reg_desde = ahora;
		reg_seg = 0;
		return;
	}
	/* a los 5 s de estar así y luego cada 30 s (al registro); con el
	 * contador o /FPS, cada 5 s al puerto serie */
	if (ahora - reg_desde >= 5u * jg_hz && (!reg_seg || ahora - reg_seg >= 30u * jg_hz)) {
		reg_seg = ahora;
		di_medida(reg_dichas++ < 40);
	} else if ((contador || arg_hay("/FPS")) && (ahora - reg_desde) / jg_hz % 5 == 0)
		di_medida(0);
}

static void pinta_contador(void)
{
	char t[96];
	int an, x = 6, y = 6;

	if (!contador || !jg_completa)
		return;
	texto_contador(t, sizeof t);
	an = ancho_texto(t, 1) + 12;
	lz_rect(&LZ, x, y, an, 22, 0x101418);
	lz_marco(&LZ, x, y, an, 22, 0x60A0FF);
	lz_texto(&LZ, x + 6, y + 3, t, 0xFFFF80, 1);
	jg_sucio(x, y, an, 22);
}

/* ------------------------------------------------------------ pintar */
#define C_FONDO 0x101418
#define C_ESTADO 0xE2E8F0

static void diseno(void)
{
	int arriba = jg_completa ? 0 : ALTO_BARRA, abajo = jg_completa ? 0 : ALTO_ESTADO;
	int an = LZ.an, al = LZ.al - arriba - abajo, e;

	e = MIN(an / C->an, al / C->al);
	if (!jg_completa && e > escala)
		e = escala;
	if (e < 1)
		e = 1;
	img_e = e;
	img_an = C->an * e;
	img_al = C->al * e;
	if (jg_completa && estirar) {
		/* (CONSOLAS-RÁPIDAS) lo más grande que quepa con su proporción; las
		 * columnas y las filas, en tablas (nada de dividir por cada punto) */
		int i;

		if ((long)an * C->al <= (long)al * C->an) {
			img_an = an;
			img_al = (int)((long)C->al * an / C->an);
		} else {
			img_al = al;
			img_an = (int)((long)C->an * al / C->al);
		}
		img_an = MIN(img_an, 2048);
		img_al = MIN(img_al, 2048);
		for (i = 0; i < img_an; i++)
			tabla_x[i] = (int)((long)i * C->an / img_an);
		for (i = 0; i < img_al; i++)
			tabla_y[i] = (int)((long)i * C->al / img_al);
	}
	img_x = (an - img_an) / 2;
	img_y = arriba + (al - img_al) / 2;
	if (img_x < 0)
		img_x = 0;
	if (img_y < arriba)
		img_y = arriba;
	lz_rect(&LZ, 0, 0, LZ.an, LZ.al, jg_completa ? 0 : C_FONDO);
	if (!jg_completa)
		jg_pinta_barra();
	jg_todo_sucio();
}

/* lo deja en «max» puntos de ancho (con «...» si no cabe) */
static void recorta(char *t, int max)
{
	int n = (int)strlen(t);

	if (ancho_texto(t, 1) <= max)
		return;
	while (n > 0 && ancho_texto(t, 1) > max - 24) {
		n--;
		while (n > 0 && ((unsigned char)t[n] & 0xC0) == 0x80)
			n--;
		t[n] = 0;
	}
	strcat(t, "...");
}

static void pinta_estado(void)
{
	char t[200], m[64];
	int y = LZ.al - ALTO_ESTADO;

	if (jg_completa)
		return;
	lz_rect(&LZ, 0, y, LZ.an, ALTO_ESTADO, C_ESTADO);
	lz_rect(&LZ, 0, y, LZ.an, 1, 0xB8C2D0);
	if (contador)
		texto_contador(m, sizeof m);	/* (CONSOLAS-RÁPIDAS) F9 */
	else if (md_jugador[0] >= 0)
		snprintf(m, sizeof m, "%s%s · %u c/s", nombre_mando(md[md_jugador[0]], t, sizeof t), md_jugador[1] >= 0 ? " y otro" : "", (unsigned)por_segundo);
	else
		snprintf(m, sizeof m, "Teclado · %u c/s", (unsigned)por_segundo);
	lz_texto(&LZ, LZ.an - 6 - ancho_texto(m, 1), y + 2, m, 0x374151, 1);
	if (hay_cartucho)
		snprintf(t, sizeof t, "%s · %s", rom_visto, C->descripcion());
	else
		snprintf(t, sizeof t, "Sin cartucho");
	recorta(t, LZ.an - 24 - ancho_texto(m, 1));
	lz_texto(&LZ, 6, y + 2, t, 0x111827, 1);
	jg_sucio(0, y, LZ.an, ALTO_ESTADO);
}

static void pinta_imagen(void)
{
	const u32 *o = C->imagen();
	int y, x, k, e = img_e, an = C->an;

	if (img_an != C->an * e || img_al != C->al * e) {
		/* (CONSOLAS-RÁPIDAS) estirada: cada fila de la consola se pinta una
		 * vez con la tabla de las columnas, y las filas que se repiten se
		 * copian de la de arriba */
		int ya = -1;

		for (y = 0; y < img_al; y++) {
			u32 *d = LZ.p + (size_t)(img_y + y) * LZ.paso + img_x;

			if (tabla_y[y] == ya)
				memcpy(d, d - LZ.paso, (size_t)img_an * 4);
			else {
				const u32 *f = o + (size_t)tabla_y[y] * an;

				for (x = 0; x < img_an; x++)
					d[x] = f[tabla_x[x]];
				ya = tabla_y[y];
			}
		}
		jg_sucio(img_x, img_y, img_an, img_al);
		return;
	}

	for (y = 0; y < C->al; y++) {
		u32 *d = LZ.p + (size_t)(img_y + y * e) * LZ.paso + img_x;
		const u32 *s = o + (size_t)y * an;

		if (e == 1)
			memcpy(d, s, (size_t)an * 4);
		else if (e == 2)
			for (x = 0; x < an; x++) {
				d[0] = d[1] = s[x];
				d += 2;
			}
		else
			for (x = 0; x < an; x++)
				for (k = 0; k < e; k++)
					*d++ = s[x];
		d = LZ.p + (size_t)(img_y + y * e) * LZ.paso + img_x;
		for (k = 1; k < e; k++)
			memcpy(d + (size_t)k * LZ.paso, d, (size_t)an * e * 4);
	}
	jg_sucio(img_x, img_y, an * e, C->al * e);
}

static void pinta_sin_cartucho(void)
{
	int an = img_an, al = img_al;

	lz_rect(&LZ, img_x, img_y, an, al, 0);
#ifdef ZX
	lz_texto_centro(&LZ, img_x + an / 2, img_y + al / 2 - 20, roms_puestas ? "Sin programa" : "Faltan las ROM", 0xFFFFFF, 2, 1);
	lz_texto_centro(&LZ, img_x + an / 2, img_y + al / 2 + 18, roms_puestas ? "Archivo > Abrir... (F3), o Encender un 48K o un 128K" :
			"Archivo > Dónde están las ROM... (48.rom, 128.rom)", 0xCBD5E1, 1, 0);
#else
	lz_texto_centro(&LZ, img_x + an / 2, img_y + al / 2 - 20, "Sin cartucho", 0xFFFFFF, 2, 1);
	lz_texto_centro(&LZ, img_x + an / 2, img_y + al / 2 + 18, "Archivo > Abrir cartucho... (Ctrl+O)", 0xCBD5E1, 1, 0);
#endif
	jg_sucio(img_x, img_y, an, al);
}

static void pinta_pausa(void)
{
	int an = img_an, al = img_al, w = MIN(an - 16, 420);

	lz_mezcla(&LZ, img_x, img_y, an, al, 0, 110);
	jg_cartel(&LZ, img_x + (an - w) / 2, img_y, w, al, "En pausa", "Pulse una tecla o haga clic (o un botón del mando) para seguir.");
	jg_sucio(img_x, img_y, an, al);
}

static void pinta(void)
{
	if (diseno_sucio) {
		diseno();
		diseno_sucio = 0;
		imagen_nueva = 1;
	}
	if (imagen_nueva) {
		if (hay_cartucho) {
			pinta_imagen();
			if (pausa_usuario)
				pinta_pausa();
			if (cuadro_nuevo)
				m_img++;	/* (CONSOLAS-RÁPIDAS) una imagen nueva que se ve */
			cuadro_nuevo = 0;
		} else
			pinta_sin_cartucho();
		imagen_nueva = 0;
		pinta_estado();
		pinta_contador();
	}
}

/* ------------------------------------------------------------ esperar a algo en un diálogo */
static int suceso_modal(struct suceso *s)
{
	if (sc(SC_SUCESO, jg_ventana(), (u32)s, 0) == 1) {
		if (s->clase == EV_TAMANO && ((int)s->a != LZ.an || (int)s->b != LZ.al)) {
			jg_lienzo((int)s->a, (int)s->b);
			diseno_sucio = 1;
		}
		if (s->clase == EV_FOCO)
			jg_activa = (int)s->a;
		return 1;
	}
	sc(SC_DORMIR, 1, 0, 0);
	return 0;
}

/* ------------------------------------------------------------ abrir un cartucho */
#define MAX_ENTRADAS 1500
struct fila { char corto[13]; char visto[80]; u8 carpeta; u32 tam; };
static struct fila filas[MAX_ENTRADAS];
static int n_filas;
static char d_ruta[MAX_RUTA], d_vista[MAX_RUTA * 2];
static const char *titulo_dialogo = "Abrir un " QUE " de " NOMBRE;
static const char *clave_dialogo = "Carpeta", *clave_dialogo_vista = "CarpetaVista";

static int menor(const struct fila *a, const struct fila *b)
{
	const char *p = a->visto, *q = b->visto;

	if (a->carpeta != b->carpeta)
		return a->carpeta > b->carpeta;
	while (*p && *q && mayus((unsigned char)*p) == mayus((unsigned char)*q))
		p++, q++;
	return mayus((unsigned char)*p) < mayus((unsigned char)*q);
}

static int vale_extension(const char *corto)
{
	const char *p = strrchr(corto, '.');
	int i;

	if (!p)
		return 0;
	for (i = 0; ext_dialogo[i]; i++)
		if (igual_sin(p + 1, ext_dialogo[i]))
			return 1;
	return 0;
}

static void lee_carpeta(void)
{
	struct entrada e;
	char largo[260];
	u32 m = sc(SC_ABRIR, (u32)d_ruta, PARA_LEER, 0);
	int i, j;

	n_filas = 0;
	if (ES_ERROR(m))
		return;
	for (;;) {
		struct fila *f;

		largo[0] = 0;
		if (sc(SC_ENTRADA_LARGA, m, (u32)&e, (u32)largo) != 1)
			break;
		e.nombre[12] = 0;
		largo[259] = 0;
		if (!e.nombre[0] || (e.atributos & 0x08) || (e.atributos & 0x02))
			continue;
		if (e.nombre[0] == '.')
			continue;
		if (!(e.atributos & 0x10) && !vale_extension(e.nombre))
			continue;
		if (n_filas >= MAX_ENTRADAS)
			break;
		f = &filas[n_filas++];
		copia(f->corto, sizeof f->corto, e.nombre);
		de437(largo[0] ? largo : e.nombre, f->visto, sizeof f->visto);
		f->carpeta = (e.atributos & 0x10) != 0;
		f->tam = e.tamano;
	}
	sc(SC_CERRAR, m, 0, 0);
	/* (por inserción: son pocas) */
	for (i = 1; i < n_filas; i++) {
		struct fila t = filas[i];

		for (j = i; j > 0 && menor(&t, &filas[j - 1]); j--)
			filas[j] = filas[j - 1];
		filas[j] = t;
	}
}

static void ruta_vista_de(const char *ruta, char *d, int cabe)
{
	/* (sin los nombres largos de cada carpeta de arriba: la vista se lleva al bajar) */
	copia(d, cabe, ruta);
}

static void sube_carpeta(void)
{
	char *b = strrchr(d_ruta, '\\'), *v;

	if (!b || b <= d_ruta + 2) {
		d_ruta[3] = 0;		/* «X:\» */
		d_ruta[2] = '\\';
		ruta_vista_de(d_ruta, d_vista, sizeof d_vista);
		return;
	}
	*b = 0;
	if (strlen(d_ruta) == 2)
		strcat(d_ruta, "\\");
	v = strrchr(d_vista, '\\');
	if (v && v > d_vista + 2)
		*v = 0;
	else
		ruta_vista_de(d_ruta, d_vista, sizeof d_vista);
	if (strlen(d_vista) == 2)
		strcat(d_vista, "\\");
}

static void baja_carpeta(const struct fila *f)
{
	int n = (int)strlen(d_ruta);

	if (n + 14 >= MAX_RUTA)
		return;
	if (d_ruta[n - 1] != '\\')
		strcat(d_ruta, "\\");
	strcat(d_ruta, f->corto);
	n = (int)strlen(d_vista);
	if (n + (int)strlen(f->visto) + 2 < (int)sizeof d_vista) {
		if (d_vista[n - 1] != '\\')
			strcat(d_vista, "\\");
		strcat(d_vista, f->visto);
	}
}

#define D_FILA 22
#define N_UNIDADES 26
static char u_letra[N_UNIDADES];
static u8 u_medio[N_UNIDADES];
static int n_unidades;

static void lee_unidades(void)
{
	info_unidad u;
	int i;

	n_unidades = 0;
	for (i = 0; i < 40 && n_unidades < N_UNIDADES; i++) {
		memset(&u, 0, sizeof u);
		if (sc(43, (u32)i, (u32)&u, 0) != 1)
			break;
		if (!u.letra || !u.clase)
			continue;
		u_letra[n_unidades] = (char)u.letra;
		u_medio[n_unidades] = u.medio;
		n_unidades++;
	}
}

static const char *nombre_medio(int m)
{
	switch (m) {
	case 0: return "memoria";
	case 3: return "USB";
	case 4: return "CD";
	case 5: return "imagen";
	case 6: return "SD";
	case 7: return "eMMC";
	}
	return "disco";
}

struct zona { int x, y, an, al, que; };
#define MAX_ZONAS 64
static struct zona zonas[MAX_ZONAS];
static int n_zonas;

static void zona(int x, int y, int an, int al, int que)
{
	if (n_zonas < MAX_ZONAS) {
		zonas[n_zonas].x = x;
		zonas[n_zonas].y = y;
		zonas[n_zonas].an = an;
		zonas[n_zonas].al = al;
		zonas[n_zonas].que = que;
		n_zonas++;
	}
}

static int zona_en(int x, int y)
{
	int i;

	for (i = n_zonas - 1; i >= 0; i--)
		if (x >= zonas[i].x && x < zonas[i].x + zonas[i].an && y >= zonas[i].y && y < zonas[i].y + zonas[i].al)
			return zonas[i].que;
	return -1;
}

static int boton(int x, int y, int an, const char *t, int principal, int que)
{
	u32 f = principal ? 0x1D4ED8 : 0xE5E7EB, c = principal ? 0xFFFFFF : 0x111827;

	char r[160];

	if (an <= 0)
		an = ancho_texto(t, 1) + 24;
	copia(r, sizeof r, t);
	recorta(r, an - 10);
	t = r;
	lz_redondo(&LZ, x, y, an, 26, 4, 0x6B7280);
	lz_redondo(&LZ, x + 1, y + 1, an - 2, 24, 4, f);
	lz_texto_centro(&LZ, x + an / 2, y + 5, t, c, 1, principal);
	zona(x, y, an, 26, que);
	return an;
}

#define Z_UNIDAD 1000
#define Z_FILA 2000
#define Z_SUBIR 1
#define Z_ABRIR 2
#define Z_CANCELAR 3
#define Z_ARRIBA 4
#define Z_ABAJO 5

/* da 1 y la ruta (corta) y el nombre largo del elegido; 0 si se cancela */
static int dialogo_abrir(char *ruta, int cabe, char *visto, int cabe_v)
{
	int sel = 0, prim = 0, r = -1, i, filas_caben = 1, ult_clic = -1;
	u32 t_clic = 0;
	struct suceso s;
	int repinta = 1;

	parada = 1;
	sonido_callar();
	lee_unidades();
	{
		const char *c = rec_texto(clave_dialogo), *cv = rec_texto(clave_dialogo_vista);

		if (c && *c && existe(c)) {
			copia(d_ruta, sizeof d_ruta, c);
			copia(d_vista, sizeof d_vista, cv && *cv ? cv : c);
		} else if (carpeta_cartuchos[0]) {
			copia(d_ruta, sizeof d_ruta, carpeta_cartuchos);
			copia(d_vista, sizeof d_vista, carpeta_cartuchos);
		} else {
			snprintf(d_ruta, sizeof d_ruta, "%c:\\", letra_sistema());
			copia(d_vista, sizeof d_vista, d_ruta);
		}
	}
	lee_carpeta();
	while (r < 0) {
		if (repinta) {
			int x0 = 0, y0 = jg_completa ? 0 : ALTO_BARRA, an = LZ.an, al = LZ.al - y0 - (jg_completa ? 0 : ALTO_ESTADO);
			int x, y, lista_y, lista_al;
			char t[300];

			if (diseno_sucio) {
				diseno();
				diseno_sucio = 0;
			}
			n_zonas = 0;
			lz_rect(&LZ, x0, y0, an, al, 0xF1F5F9);
			lz_degradado(&LZ, x0, y0, an, 30, 0x2563EB, 0x1D4ED8);
			lz_negrita(&LZ, x0 + 12, y0 + 7, titulo_dialogo, 0xFFFFFF, 1);
			/* las unidades */
			x = x0 + 10;
			y = y0 + 40;
			lz_texto(&LZ, x, y + 5, "Unidad:", 0x111827, 1);
			x += 70;
			for (i = 0; i < n_unidades; i++) {
				snprintf(t, sizeof t, "%c: %s", u_letra[i], nombre_medio(u_medio[i]));
				if (x + ancho_texto(t, 1) + 24 > x0 + an - 10) {
					x = x0 + 80;
					y += 30;
				}
				x += boton(x, y, 0, t, mayus(d_ruta[0]) == u_letra[i], Z_UNIDAD + i) + 6;
			}
			y += 34;
			snprintf(t, sizeof t, "Carpeta: %s", d_vista);
			recorta(t, an - 140);
			lz_texto(&LZ, x0 + 10, y + 4, t, 0x111827, 1);
			boton(x0 + an - 10 - 110, y, 110, "Subir", 0, Z_SUBIR);
			y += 32;
			lista_y = y;
			lista_al = al - (y - y0) - 66;
			filas_caben = MAX(1, lista_al / D_FILA);
			if (sel >= n_filas)
				sel = n_filas - 1;
			if (sel < 0)
				sel = 0;
			if (sel < prim)
				prim = sel;
			if (sel >= prim + filas_caben)
				prim = sel - filas_caben + 1;
			lz_rect(&LZ, x0 + 10, lista_y, an - 20, filas_caben * D_FILA + 2, 0x94A3B8);
			lz_rect(&LZ, x0 + 11, lista_y + 1, an - 22, filas_caben * D_FILA, 0xFFFFFF);
			if (!n_filas) {
				snprintf(t, sizeof t, "(Aquí no hay carpetas ni archivos .%s)", ext_dialogo[0]);
				lz_texto(&LZ, x0 + 20, lista_y + 6, t, 0x6B7280, 1);
			}
			for (i = prim; i < n_filas && i < prim + filas_caben; i++) {
				int fy = lista_y + 1 + (i - prim) * D_FILA;
				u32 tinta = i == sel ? 0xFFFFFF : 0x111827;

				if (i == sel)
					lz_rect(&LZ, x0 + 11, fy, an - 22, D_FILA, 0x1D4ED8);
				if (filas[i].carpeta) {
					/* la carpeta: su dibujo (con la pestaña) y lo dice */
					lz_rect(&LZ, x0 + 18, fy + 5, 7, 3, 0xD97706);
					lz_rect(&LZ, x0 + 18, fy + 7, 16, 11, 0xF59E0B);
					lz_marco(&LZ, x0 + 18, fy + 7, 16, 11, 0x92400E);
					snprintf(t, sizeof t, "%s", filas[i].visto);
					lz_texto(&LZ, x0 + 42, fy + 3, t, tinta, 1);
					lz_texto(&LZ, x0 + an - 20 - 80, fy + 3, "carpeta", i == sel ? 0xDBEAFE : 0x6B7280, 1);
				} else {
					/* el cartucho: un rectángulo con su muesca */
					lz_rect(&LZ, x0 + 19, fy + 4, 14, 14, 0x475569);
					lz_rect(&LZ, x0 + 22, fy + 4, 8, 4, 0xCBD5E1);
					lz_texto(&LZ, x0 + 42, fy + 3, filas[i].visto, tinta, 1);
					snprintf(t, sizeof t, "%u KB", (unsigned)((filas[i].tam + 1023) / 1024));
					lz_texto(&LZ, x0 + an - 20 - 80, fy + 3, t, i == sel ? 0xDBEAFE : 0x6B7280, 1);
				}
				zona(x0 + 11, fy, an - 22, D_FILA, Z_FILA + i);
			}
			if (prim > 0)
				zona(x0 + 11, lista_y - 4, an - 22, 4, Z_ARRIBA);
			y = lista_y + filas_caben * D_FILA + 10;
			{
				int bx = x0 + an - 10 - 110;

				char ay[80];

				copia(ay, sizeof ay, "Intro: abrir · Retroceso: subir · Esc: cancelar");
				recorta(ay, an - 20);
				lz_texto(&LZ, x0 + 10, y, ay, 0x6B7280, 1);
				y += 22;
				boton(bx, y, 110, "Cancelar", 0, Z_CANCELAR);
				boton(bx - 120, y, 110, "Abrir", 1, Z_ABRIR);
			}
			jg_sucio(x0, y0, an, al);
			jg_subir();
			repinta = 0;
		}
		if (!suceso_modal(&s)) {
			if (diseno_sucio)
				repinta = 1;
			continue;
		}
		if (s.clase == EV_CERRAR) {
			jg_salir = 1;
			r = 0;
			break;
		}
		if (s.clase == EV_TAMANO)
			repinta = 1;
		if (s.clase == EV_UNIDADES) {
			lee_unidades();
			repinta = 1;
		}
		if (s.clase == EV_RUEDA) {
			int pasos = (int)(int32_t)s.a;

			sel += pasos > 0 ? -3 : 3;
			repinta = 1;
		}
		if (s.clase == EV_TECLA) {
			u32 k = s.a & 0x1FF;

			if (k == T_ESC)
				r = 0;
			else if (k == T_ARRIBA)
				sel--;
			else if (k == T_ABAJO)
				sel++;
			else if (k == T_RE_PAG)
				sel -= filas_caben;
			else if (k == T_AV_PAG)
				sel += filas_caben;
			else if (k == T_INICIO)
				sel = 0;
			else if (k == T_FIN)
				sel = n_filas - 1;
			else if (k == T_BORRAR) {
				sube_carpeta();
				lee_carpeta();
				sel = prim = 0;
			} else if (ES_INTRO(k) && n_filas) {
				goto elegir;
			} else if (k >= 32 && k < 127) {
				/* a la primera que empieza por esa letra (después de la elegida) */
				int c = mayus((int)k), j;

				for (j = 1; j <= n_filas; j++) {
					int q = (sel + j) % n_filas;

					if (mayus((unsigned char)filas[q].visto[0]) == c) {
						sel = q;
						break;
					}
				}
			}
			repinta = 1;
			continue;
		}
		if (s.clase == EV_RATON_BAJA) {
			int z = zona_en((int)(int32_t)s.a, (int)(int32_t)s.b);

			if (z == Z_CANCELAR)
				r = 0;
			else if (z == Z_SUBIR) {
				sube_carpeta();
				lee_carpeta();
				sel = prim = 0;
			} else if (z == Z_ABRIR && n_filas)
				goto elegir;
			else if (z == Z_ARRIBA)
				sel = prim - 1;
			else if (z >= Z_UNIDAD && z < Z_UNIDAD + n_unidades) {
				snprintf(d_ruta, sizeof d_ruta, "%c:\\", u_letra[z - Z_UNIDAD]);
				copia(d_vista, sizeof d_vista, d_ruta);
				lee_carpeta();
				sel = prim = 0;
			} else if (z >= Z_FILA && z < Z_FILA + n_filas) {
				int q = z - Z_FILA;
				u32 t = jg_tics();

				if (q == ult_clic && t - t_clic < jg_hz / 2) {
					sel = q;
					ult_clic = -1;
					goto elegir;
				}
				ult_clic = q;
				t_clic = t;
				sel = q;
			}
			repinta = 1;
			continue;
		}
		continue;
elegir:
		if (sel < 0 || sel >= n_filas)
			continue;
		if (filas[sel].carpeta) {
			baja_carpeta(&filas[sel]);
			lee_carpeta();
			sel = prim = 0;
			repinta = 1;
			continue;
		}
		{
			int n = (int)strlen(d_ruta);

			copia(ruta, cabe, d_ruta);
			if (n && d_ruta[n - 1] != '\\' && n + 1 < cabe)
				strcat(ruta, "\\");
			if ((int)(strlen(ruta) + strlen(filas[sel].corto)) < cabe)
				strcat(ruta, filas[sel].corto);
			copia(visto, cabe_v, filas[sel].visto);
			rec_poner(clave_dialogo, d_ruta);
			rec_poner(clave_dialogo_vista, d_vista);
			rec_guardar();
			r = 1;
		}
	}
	parada = 0;
	diseno_sucio = 1;
	teclas_olvidar();
	ritmo_reloj_de_nuevo(&rt);
	return r;
}

static void abrir(void)
{
	char ruta[MAX_RUTA], visto[96];

	if (dialogo_abrir(ruta, sizeof ruta, visto, sizeof visto))
		abre_cartucho(ruta, visto);
}

#ifdef ZX
/* (ZX) dónde están las ROM del usuario: se elige una (48.ROM, 128-0.ROM...) y
 * vale su carpeta (Roms= en los ajustes) */
static int elegir_roms(void)
{
	static const char *const ext_rom[] = { "ROM", 0 };
	char ruta[MAX_RUTA], visto[96], *b;
	int r;

	parada = 1;
	jg_aviso("Las ROM del Spectrum",
		 "Hispa-Spectrum necesita las ROM del Spectrum, que no son libres y no van con él: ponga las suyas en una carpeta "
		 "(48.rom para el 48K; 128-0.rom y 128-1.rom, o 128.rom de 32 KB, para el 128K) y elija una de ellas en la ventana siguiente. "
		 "Se recordará esa carpeta.");
	ext_dialogo = ext_rom;
	titulo_dialogo = "¿Dónde están las ROM del Spectrum? (elija una)";
	clave_dialogo = "Roms";
	clave_dialogo_vista = "RomsVista";
	r = dialogo_abrir(ruta, sizeof ruta, visto, sizeof visto);
	ext_dialogo = EXT;
	titulo_dialogo = "Abrir un " QUE " de " NOMBRE;
	clave_dialogo = "Carpeta";
	clave_dialogo_vista = "CarpetaVista";
	parada = 1;
	if (r) {
		b = strrchr(ruta, '\\');
		if (b)
			*b = 0;
		if (strlen(ruta) == 2)
			strcat(ruta, "\\");
		if (pon_roms(ruta)) {
			rec_poner("Roms", ruta);
			rec_guardar();
		} else {
			jg_aviso("Las ROM del Spectrum", "En esa carpeta no están 48.rom, ni 128-0.rom y 128-1.rom, ni 128.rom (con su medida: 16 KB, o 32 KB la de 128.rom).");
			r = 0;
		}
	}
	parada = 0;
	diseno_sucio = 1;
	return r;
}

/* el joystick de cada archivo (Joy<NOMBRE>= en los ajustes) */
static void clave_joy(char *c, int cabe)
{
	const char *b = strrchr(rom_ruta, '\\');

	snprintf(c, (size_t)cabe, "Joy%s", b ? b + 1 : rom_ruta);
}

static void pon_joystick(int j)
{
	char c[32];

	joystick = j;
	C->opcion("joystick", j);
	if (hay_cartucho) {
		clave_joy(c, sizeof c);
		rec_poner_entero(c, j);
		rec_guardar();
	}
}

/* encender un Spectrum sin nada (el BASIC de su ROM) */
static void encender(int modelo)
{
	if (!(roms_puestas & (modelo == 128 ? 2 : 1)) && !elegir_roms())
		return;
	if (!(roms_puestas & (modelo == 128 ? 2 : 1))) {
		jg_aviso("Encender", modelo == 128 ? "Falta la ROM del 128K (128-0.rom y 128-1.rom, o 128.rom)." : "Falta la ROM del 48K (48.rom).");
		return;
	}
	sav_guardar();
	C->opcion("modelo", modelo);
	C->reiniciar();
	hay_cartucho = 1;
	rom_ruta[0] = 0;
	snprintf(rom_visto, sizeof rom_visto, "Spectrum %dK", modelo);
	sav_ruta[0] = 0;
	cuadro_n = 0;
	cuadros_inicio = 0;
	pausa_usuario = 0;
	sonido_a_medida();
	diseno_sucio = 1;
	titulo_ventana();
	serie("%s: encendido, %dK\n", PRE, modelo);
}
#endif

/* ------------------------------------------------------------ elegir las teclas y los botones */
#define Z_TECLA 100
#define Z_BOTON 200
#define Z_SIEMPRE 4
#define Z_LISTO 5
#define Z_PALANCA 6

static void dialogo_teclas(void)
{
	struct suceso s;
	int fin = 0, espera_tecla = -1, espera_boton = -1, repinta = 1, i;
	const u32 *d;

	parada = 1;
	sonido_callar();
	while (!fin) {
		teclas_mirar();
		lee_mandos();
		d = md_jugador[0] >= 0 ? md[md_jugador[0]] : 0;
		if (espera_tecla >= 0) {
			int k;

			for (k = 1; k < 256; k++)
				if (tecla_vino(k) && !tecla_reservada(k)) {
					int j;

					for (j = 0; j < N_BOTONES; j++)
						if (tecla_de[j] == k)
							tecla_de[j] = 0;	/* (una tecla, un botón) */
					tecla_de[espera_tecla] = (u8)k;
					espera_tecla = -1;
					guarda_ajustes();
					repinta = 1;
					break;
				}
		}
		if (espera_boton >= 0 && d && nuevos_mando[0]) {
			u32 b = nuevos_mando[0] & (0u - nuevos_mando[0]);	/* (el más bajo) */
			int j;

			for (j = 0; j <= B_PAUSA; j++)
				boton_de[j] &= ~b;
			boton_de[espera_boton] = b;
			espera_boton = -1;
			guarda_botones_mando();
			repinta = 1;
		}
		if (repinta) {
			int x0 = 0, y0 = jg_completa ? 0 : ALTO_BARRA, an = LZ.an, al = LZ.al - y0 - (jg_completa ? 0 : ALTO_ESTADO);
			int y, col1 = x0 + 12, col2 = x0 + 12 + MIN(170, an / 4), col3 = col2 + (an - (col2 - x0) - 12) / 2;
			char t[200], b[80];

			if (diseno_sucio) {
				diseno();
				diseno_sucio = 0;
			}
			n_zonas = 0;
			lz_rect(&LZ, x0, y0, an, al, 0xF1F5F9);
			lz_degradado(&LZ, x0, y0, an, 30, 0x2563EB, 0x1D4ED8);
			lz_negrita(&LZ, x0 + 12, y0 + 7, "Teclas y botones del mando", 0xFFFFFF, 1);
			y = y0 + 40;
			y += 18 * lz_parrafo(&LZ, col1, y, an - 24, "Haga clic en una tecla o en un botón y luego pulse la que quiera (en el teclado o en el mando). Esc deja la de antes.", 0x374151, 1, 18) + 8;
			lz_negrita(&LZ, col1, y, "Consola", 0x111827, 1);
			lz_negrita(&LZ, col2, y, "Teclado", 0x111827, 1);
			copia(b, sizeof b, d ? nombre_mando(d, t, sizeof t) : "Mando (no hay)");
			recorta(b, an - (col3 - x0) - 12);
			lz_negrita(&LZ, col3, y, b, 0x111827, 1);
			y += 22;
			for (i = 0; i <= B_PAUSA; i++) {
				const char *nb = i < N_BOTONES ? nombre_boton[i] : "Pausa de " NOMBRE;

				copia(t, sizeof t, nb);
				recorta(t, col2 - col1 - 6);
				lz_texto(&LZ, col1, y + 5, t, 0x111827, 1);
				if (i < N_BOTONES)
					boton(col2, y, col3 - col2 - 12, espera_tecla == i ? "Pulse una tecla..." : nombre_tecla(tecla_de[i], b, sizeof b), espera_tecla == i, Z_TECLA + i);
				else
#ifdef ZX
					boton(col2, y, col3 - col2 - 12, "F5 (siempre)", 0, -1);
#else
					boton(col2, y, col3 - col2 - 12, "P (siempre)", 0, -1);
#endif
				if (i >= 4 || !d)
					boton(col3, y, an - (col3 - x0) - 12, espera_boton == i ? "Pulse un botón del mando..." : (d ? texto_botones(d, boton_de[i], t, sizeof t) : "-"),
					      espera_boton == i, d ? Z_BOTON + i : -1);
				else
					boton(col3, y, an - (col3 - x0) - 12, md_cruceta_palanca ? "la cruceta y la palanca izquierda" : "la cruceta", 0, -1);
				y += 29;
			}
			y += 6;
			boton(col1, y, MIN(an - 24, 330), md_cruceta_palanca ? "[x] La palanca izquierda también mueve" : "[ ] La palanca izquierda también mueve", 0, Z_PALANCA);
			y += 34;
			boton(col1, y, MIN(an - 150, 200), "Volver a lo de siempre", 0, Z_SIEMPRE);
			boton(x0 + an - 16 - 110, y, 110, "Listo", 1, Z_LISTO);
			jg_sucio(x0, y0, an, al);
			jg_subir();
			repinta = 0;
		}
		if (!suceso_modal(&s)) {
			if (diseno_sucio)
				repinta = 1;
			continue;
		}
		if (s.clase == EV_CERRAR) {
			jg_salir = 1;
			break;
		}
		if (s.clase == EV_TAMANO)
			repinta = 1;
		if (s.clase == EV_TECLA && (s.a & 0x1FF) == T_ESC) {
			if (espera_tecla >= 0 || espera_boton >= 0)
				espera_tecla = espera_boton = -1;
			else
				fin = 1;
			repinta = 1;
		}
		if (s.clase == EV_RATON_BAJA) {
			int z = zona_en((int)(int32_t)s.a, (int)(int32_t)s.b);

			espera_tecla = espera_boton = -1;
			if (z >= Z_TECLA && z < Z_TECLA + N_BOTONES) {
				espera_tecla = z - Z_TECLA;
				teclas_mirar();
				teclas_olvidar();
			} else if (z >= Z_BOTON && z <= Z_BOTON + B_PAUSA)
				espera_boton = z - Z_BOTON;
			else if (z == Z_LISTO)
				fin = 1;
			else if (z == Z_PALANCA) {
				md_cruceta_palanca = !md_cruceta_palanca;
				guarda_ajustes();
			} else if (z == Z_SIEMPRE) {
				for (i = 0; i < N_BOTONES; i++)
					tecla_de[i] = tecla_siempre[i];
				md_cruceta_palanca = 1;
				guarda_ajustes();
				if (d) {
					botones_siempre(d);
					guarda_botones_mando();
				}
			}
			repinta = 1;
		}
	}
	parada = 0;
	diseno_sucio = 1;
	teclas_olvidar();
	ritmo_reloj_de_nuevo(&rt);
}

/* ------------------------------------------------------------ los menús */
#ifdef SMS
#define OP_ESTIRAR 11		/* (CONSOLAS-RÁPIDAS) en Ver, tras NTSC y PAL */
#else
#define OP_ESTIRAR 8
#endif

/* (CONSOLAS-RÁPIDAS) F9: el contador, sí o no (se recuerda) */
static void cambia_contador(void)
{
	contador = !contador;
	guarda_ajustes();
	pon_menus();
	diseno_sucio = 1;
}

static char op_archivo[300], op_ver[400];
static const char *menus_op[4];

static void pon_menus(void)
{
#ifdef ZX
	snprintf(op_archivo, sizeof op_archivo, "Abrir...   F3|%s|-|Encender un 48K|Encender un 128K|-|Reiniciar   F2|Pausa o continuar   F5|-|Dónde están las ROM...|-|Salir", MUESTRA_NOMBRE);
#else
	snprintf(op_archivo, sizeof op_archivo, "Abrir cartucho...   Ctrl+O|%s|-|Reiniciar   F2|Pausa o continuar   P|-|Salir", MUESTRA_NOMBRE);
#endif
#ifdef SMS
	snprintf(op_ver, sizeof op_ver, "%sTamaño x1|%sTamaño x2|%sTamaño x3|%sTamaño x4|Pantalla completa   F11|-|%sSonido|-|%sNTSC (60 cuadros por segundo)|%sPAL (50 cuadros por segundo)"
		 "|-|%sPantalla completa estirada|%sContador de cuadros   F9",
		 escala == 1 ? "» " : "", escala == 2 ? "» " : "", escala == 3 ? "» " : "", escala == 4 ? "» " : "", sonido_si ? "» " : "", pal ? "" : "» ", pal ? "» " : "",
		 estirar ? "» " : "", contador ? "» " : "");
#else
	snprintf(op_ver, sizeof op_ver, "%sTamaño x1|%sTamaño x2|%sTamaño x3|%sTamaño x4|Pantalla completa   F11|-|%sSonido|-|%sPantalla completa estirada|%sContador de cuadros   F9",
		 escala == 1 ? "» " : "", escala == 2 ? "» " : "", escala == 3 ? "» " : "", escala == 4 ? "» " : "", sonido_si ? "» " : "",
		 estirar ? "» " : "", contador ? "» " : "");
#endif
	menus_op[0] = op_archivo;
	menus_op[1] = op_ver;
#ifdef ZX
	{
		static char op_mandos[200];

		snprintf(op_mandos, sizeof op_mandos, "Botones del mando...|Probar mandos...|-|%sJoystick Kempston|%sJoystick Sinclair 1 (6 a 0)|%sJoystick de cursores (5 a 8 y 0)",
			 joystick == 0 ? "» " : "", joystick == 1 ? "» " : "", joystick == 2 ? "» " : "");
		menus_op[2] = op_mandos;
	}
#else
	menus_op[2] = "Teclas y botones del mando...|Probar mandos...";
#endif
	menus_op[3] = "Teclas y mandos...   F1|Acerca de " NOMBRE "...";
	jg_menus("Archivo|Ver|Mandos|Ayuda", menus_op);
	ancho_barra = 6 + ancho_texto("ArchivoVerMandosAyuda", 1) + 4 * 16;	/* (como la pinta jg_pinta_barra) */
	diseno_sucio = 1;
}

static void pon_tamano(int e)
{
	struct pide_ventana pv;
	int d[6];

	escala = e;
	guarda_ajustes();
	pon_menus();
	if (jg_completa)
		return;
	memset(d, 0, sizeof d);
	if (ES_ERROR(sc(SC_VENTANAS_W32, 4, jg_ventana(), (u32)d)))
		return;
	memset(&pv, 0, sizeof pv);
	pv.x = d[0];
	pv.y = d[1];
	pv.ancho = MAX(C->an * e, 520);
	pv.alto = MAX(C->al * e + ALTO_BARRA + ALTO_ESTADO, 500);
	{
		int man, mal;

		jg_tamano_maximo(&man, &mal);
		if (pv.x + pv.ancho > man)
			pv.x = MAX(0, man - pv.ancho);
		if (pv.y + pv.alto > mal + 30)
			pv.y = MAX(0, mal + 30 - pv.alto);
	}
	sc(SC_VENTANAS_W32, 1, jg_ventana(), (u32)&pv);
	serie("%s: tamaño x%d (%d x %d)\n", PRE, e, pv.ancho, pv.alto);
}

#ifdef ZX
/* (ZX) la ventanita del teclado del Spectrum: sus 40 teclas, con lo que se
 * pulsa en el teclado español para cada una */
static void ayuda_teclas(void)
{
	static const char *const fila[4][10] = {
		{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" },
		{ "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P" },
		{ "A", "S", "D", "F", "G", "H", "J", "K", "L", "ENTER" },
		{ "CAPS", "Z", "X", "C", "V", "B", "N", "M", "SYMB", "SPACE" } };
	static const char *const pc[4][10] = {
		{ 0 }, { 0 }, { 0, 0, 0, 0, 0, 0, 0, 0, 0, "Intro" },
		{ "Mayús", 0, 0, 0, 0, 0, 0, 0, "Ctrl", "Esp." } };
	struct suceso e;
	int f, k, x0, y0, an, al, kw, fin = 0;

	parada = 1;
	sonido_callar();
	if (diseno_sucio) {
		diseno();
		diseno_sucio = 0;
	}
	x0 = 0;
	y0 = jg_completa ? 0 : ALTO_BARRA;
	an = LZ.an;
	al = LZ.al - y0 - (jg_completa ? 0 : ALTO_ESTADO);
	kw = MIN(48, (an - 24) / 10);
	lz_rect(&LZ, x0, y0, an, al, 0x1F2937);
	lz_degradado(&LZ, x0, y0, an, 30, 0x2563EB, 0x1D4ED8);
	lz_negrita(&LZ, x0 + 12, y0 + 7, "El teclado del Spectrum", 0xFFFFFF, 1);
	for (f = 0; f < 4; f++)
		for (k = 0; k < 10; k++) {
			int x = x0 + 12 + k * kw, y = y0 + 44 + f * 46;
			char t[16];

			lz_redondo(&LZ, x, y, kw - 4, 40, 3, 0x111827);
			lz_redondo(&LZ, x + 1, y + 1, kw - 6, 38, 3, 0x4B5563);
			copia(t, sizeof t, fila[f][k]);
			recorta(t, kw - 6);
			lz_texto_centro(&LZ, x + (kw - 4) / 2, y + 4, t, 0xFFFFFF, 1, 1);
			if (pc[f][k]) {
				copia(t, sizeof t, pc[f][k]);
				recorta(t, kw - 6);
				lz_texto_centro(&LZ, x + (kw - 4) / 2, y + 22, t, 0xFDE68A, 1, 0);
			}
		}
	lz_parrafo(&LZ, x0 + 12, y0 + 44 + 4 * 46 + 6, an - 24,
		   "Cada tecla, la misma letra o número del teclado español; CAPS SHIFT es Mayús y SYMBOL SHIFT, Control (o Alt Gr). "
		   "Retroceso borra (Caps+0); las flechas son Caps+5, 6, 7 y 8; «,» «.» «-» y «+», con Symbol Shift.\n"
		   "El mando hace de joystick (Mandos: Kempston, Sinclair 1 o cursores; se recuerda para cada programa). "
		   "F5 pausa, F2 reinicia, F11 pantalla completa, F9 contador, F3 abre. Esc o un clic: seguir.",
		   0xE5E7EB, 1, 18);
	jg_sucio(x0, y0, an, al);
	jg_subir();
	while (!fin && !jg_salir) {
		if (!suceso_modal(&e))
			continue;
		if (e.clase == EV_CERRAR)
			jg_salir = 1;
		if (e.clase == EV_TECLA || e.clase == EV_RATON_BAJA)
			fin = 1;
	}
	teclas_olvidar();
	parada = 0;
	diseno_sucio = 1;
	ritmo_reloj_de_nuevo(&rt);
}
#else
static void ayuda_teclas(void)
{
	char t[1400], b[N_BOTONES][40];
	int i;

	for (i = 0; i < N_BOTONES; i++)
		nombre_tecla(tecla_de[i], b[i], sizeof b[i]);
#ifdef NES
	snprintf(t, sizeof t,
		 "Teclado: cruceta, %s / %s / %s / %s; A: %s; B: %s; Select: %s; Start: %s.\n\n"
		 "Mando (USB o Bluetooth): la cruceta o la palanca izquierda; en el Pro Controller, A o X hacen de A, B o Y de B, «-» Select, «+» Start y Home para y sigue. "
		 "En el DualShock 4, Círculo o Triángulo de A, Cruz o Cuadrado de B, Share y Options. Con otros, los botones 1 a 4 (como en Hispa-386). "
		 "Mandos > Teclas y botones del mando, para cambiarlos.\n\n"
		 "P: pausa. F2: reiniciar. F11: pantalla completa. F9: contador de cuadros. Ctrl+O: abrir un cartucho.",
		 b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]);
#else
	snprintf(t, sizeof t,
		 "Teclado: cruceta, %s / %s / %s / %s; botón 1: %s; botón 2: %s; Pausa (el botón de la consola): %s.\n\n"
		 "Mando (USB o Bluetooth): la cruceta o la palanca izquierda; en el Pro Controller, B o Y hacen de botón 1, A o X de botón 2, «+» o «-» de Pausa y Home para y sigue. "
		 "En el DualShock 4, Cruz o Cuadrado el 1, Círculo o Triángulo el 2, Options la Pausa. Con otros, los botones 1 a 4 (como en Hispa-386). "
		 "Mandos > Teclas y botones del mando, para cambiarlos.\n\n"
		 "P: pausa de Hispa-System. F2: reiniciar. F11: pantalla completa. F9: contador de cuadros. Ctrl+O: abrir un cartucho.",
		 b[0], b[1], b[2], b[3], b[4], b[5], b[6]);
#endif
	parada = 1;
	sonido_callar();
	jg_aviso("Teclas y mandos", t);
	parada = 0;
	diseno_sucio = 1;
	ritmo_reloj_de_nuevo(&rt);
}
#endif

static void probar_mandos(void)
{
	char r[40];
	u32 t;

	snprintf(r, sizeof r, "%c:\\HISPA\\BT.BIN", letra_sistema());
	if (!existe(r))
		snprintf(r, sizeof r, "%c:\\BT.BIN", letra_sistema());
	t = sc(SC_LANZAR_SUELTO, (u32)r, (u32)"/MANDO", 0);
	if (ES_ERROR(t)) {
		parada = 1;
		jg_aviso("Probar mandos", "No está «Probar mandos» (BT.BIN): venía con el paquete del Bluetooth.");
		parada = 0;
	}
}

static void abre_muestra(void)
{
	if (muestra_ruta[0])
		abre_cartucho(muestra_ruta, MUESTRA_NOMBRE);
	else {
		parada = 1;
		jg_aviso(MUESTRA_NOMBRE, "No está " MUESTRA " (va en la carpeta " CARPETA " de los juegos, con el paquete «consolas»).");
		parada = 0;
	}
}

static void pausa_o_sigue(void)
{
	if (!hay_cartucho)
		return;
	pausa_usuario = !pausa_usuario;
	cuadros_inicio = 0;
	if (pausa_usuario)
		sonido_callar();
	imagen_nueva = 1;
	ritmo_reloj_de_nuevo(&rt);
	serie("%s: %s\n", PRE, pausa_usuario ? "en pausa" : "sigue");
}

static void reiniciar(void)
{
	if (!hay_cartucho)
		return;
	C->opcion("pal", pal);
	C->reiniciar();
	cuadro_n = 0;
	ritmo_reloj_de_nuevo(&rt);
	serie("%s: reiniciada\n", PRE);
}

static void elegido(int m, int o)
{
#ifdef ZX
	if (m == 0) {
		switch (o) {
		case 0: abrir(); break;
		case 1: abre_muestra(); break;
		case 3: encender(48); break;
		case 4: encender(128); break;
		case 6: reiniciar(); break;
		case 7: pausa_o_sigue(); break;
		case 9: elegir_roms(); break;
		case 11: jg_salir = 1; break;
		}
		diseno_sucio = 1;
		ritmo_reloj_de_nuevo(&rt);
		return;
	}
	if (m == 2 && o >= 3 && o <= 5) {
		pon_joystick(o - 3);
		pon_menus();
		return;
	}
#endif
	if (m == 0)
		switch (o) {
		case 0: abrir(); break;
		case 1: abre_muestra(); break;
		case 3: reiniciar(); break;
		case 4: pausa_o_sigue(); break;
		case 6: jg_salir = 1; break;
		}
	else if (m == 1) {
		if (o >= 0 && o <= 3)
			pon_tamano(o + 1);
		else if (o == 4)
			jg_pantalla_completa(!jg_completa), diseno_sucio = 1;
		else if (o == 6) {
			sonido_si = !sonido_si;
			if (!sonido_si)
				sonido_callar();
			guarda_ajustes();
			pon_menus();
		}
		else if (o == OP_ESTIRAR) {
			estirar = !estirar;	/* (CONSOLAS-RÁPIDAS) */
			guarda_ajustes();
			pon_menus();
		} else if (o == OP_ESTIRAR + 1)
			cambia_contador();
#ifdef SMS
		else if ((o == 8 && pal) || (o == 9 && !pal)) {
			pal = o == 9;
			guarda_ajustes();
			pon_menus();
			reiniciar();
			sonido_a_medida();
		}
#endif
	} else if (m == 2) {
		if (o == 0)
			dialogo_teclas();
		else if (o == 1)
			probar_mandos();
	} else if (m == 3) {
		if (o == 0)
			ayuda_teclas();
		else if (o == 1) {
			parada = 1;
			jg_aviso("Acerca de " NOMBRE,
				 NOMBRE " para Hispa-Pentium: un emulador propio, escrito desde cero a partir de la documentación pública del hardware "
				 "(el mismo de Hispa-386, pasado a C). Las ROM comerciales no van con él: use sus propios volcados.\n\n"
				 "Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.");
			parada = 0;
		}
	}
	diseno_sucio = 1;
	ritmo_reloj_de_nuevo(&rt);
}

/* ------------------------------------------------------------ el estado (F12, las pruebas) */
static void estado_serie(void)
{
	char t[300];
	int n = 0, i;

	n += snprintf(t + n, sizeof t - (size_t)n, "%s: estado=%s cartucho=%s cuadro=%u suma=%08X botones=%02X mando=%s", PRE,
		      !hay_cartucho ? "sin" : pausa_usuario ? "pausa" : parada ? "parada" : guion_parado ? "quieta" : "juega", hay_cartucho ? rom_ruta : "-", (unsigned)cuadro_n,
		      hay_cartucho ? (unsigned)crc32(C->puntos(), (u32)(C->an * C->al)) : 0u, (unsigned)(botones_teclado() | mando_cb[0]),
		      md_jugador[0] >= 0 ? "si" : "no");
	for (i = 0; i < n_mira; i++)
		n += snprintf(t + n, sizeof t - (size_t)n, " ram%04X=%02X", mira_dir[i], (unsigned)lee_ram(mira_dir[i]));
	n += snprintf(t + n, sizeof t - (size_t)n, " escala=%d completa=%d sonido=%d cps=%u\n", img_e, jg_completa, canal ? 1 : 0, (unsigned)por_segundo);
	serie("%s", t);
}

/* ------------------------------------------------------------ los sucesos */
static void suceso(const struct suceso *s)
{
	int m, o;

	switch (s->clase) {
	case EV_CERRAR:
		jg_salir = 1;
		return;
	case EV_TAMANO:
		if ((int)s->a != LZ.an || (int)s->b != LZ.al)
			jg_lienzo((int)s->a, (int)s->b);
		diseno_sucio = 1;
		return;
	case EV_FOCO:
		jg_activa = (int)s->a;
		if (!jg_activa)
			teclas_olvidar();
		return;
	case EV_MENU:
		menu_abierto = 0;
		o = jg_menu_elegido(s, &m);
		if (o >= 0)
			elegido(m, o);
		diseno_sucio = 1;
		return;
	case EV_RATON_BAJA: {
		int x = (int)(int32_t)s->a, y = (int)(int32_t)s->b;

		if (!jg_completa && y >= 0 && y < ALTO_BARRA && x < ancho_barra)
			menu_abierto = 1;	/* (hasta que llegue su EV_MENU: se para, callada) */
		if (jg_clic_barra(x, y))
			return;
		if (jg_completa && (s->c & BOTON_DERECHO)) {
			menu_abierto = 1;
			jg_menu_en(x, y, 0);
			return;
		}
		if (pausa_usuario && x >= img_x && y >= img_y && x < img_x + img_an && y < img_y + img_al)
			pausa_o_sigue();
		return;
	}
	case EV_TECLA: {
		u32 k = s->a & 0x1FF;

#ifdef ZX
		if (k == 0x13F) {	/* F5 (la P es una tecla del Spectrum) */
#else
		if (k == 'p' || k == 'P') {
#endif
			pausa_o_sigue();
			return;
		}
		if (k == T_F2) {
			reiniciar();
			return;
		}
		if (k == 0x13B) {	/* F1 */
			ayuda_teclas();
			return;
		}
		if (k == 0x143) {	/* F9: el contador de cuadros (CONSOLAS-RÁPIDAS) */
			cambia_contador();
			return;
		}
#ifdef ZX
		if (k == 0x13D) {	/* F3 (Control es Symbol Shift: Ctrl+O es «;» del Spectrum) */
#else
		if (k == 15 || k == 0x13D || ((s->a & CON_CONTROL) && (k == 'o' || k == 'O'))) {	/* Ctrl+O, F3 */
#endif
			abrir();
			return;
		}
		if (k == T_ESC && jg_completa) {
			jg_pantalla_completa(0);
			diseno_sucio = 1;
			return;
		}
		if (pausa_usuario && k != T_ESC)
			pausa_o_sigue();	/* (y la tecla también le llega a la consola) */
		return;
	}
	}
}

/* ------------------------------------------------------------ dónde están los cartuchos */
static void busca_cartuchos(void)
{
	static const char *const sitios[] = { "%c:\\HISPA\\JUEGOS\\" CARPETA, "%c:\\JUEGOS\\" CARPETA, 0 };
	char r[MAX_RUTA];
	int i;
	char l = letra_sistema();

	for (i = 0; sitios[i]; i++) {
		snprintf(r, sizeof r, sitios[i], l);
		if (existe(r)) {
			copia(carpeta_cartuchos, sizeof carpeta_cartuchos, r);
			snprintf(muestra_ruta, sizeof muestra_ruta, "%s\\%s", r, MUESTRA);
			if (!existe(muestra_ruta))
				muestra_ruta[0] = 0;
			return;
		}
	}
}

/* el primer argumento que no es una opción: un cartucho */
static int argumento_rom(char *d, int cabe)
{
	char a[256], *p;

	copia(a, sizeof a, jg_args);
	p = a;
	while (*p) {
		char *q;

		while (*p == ' ')
			p++;
		q = p;
		while (*q && *q != ' ')
			q++;
		if (*q)
			*q++ = 0;
		if (*p && *p != '/') {
			copia(d, cabe, p);
			return 1;
		}
		p = q;
	}
	return 0;
}

static void arg_texto(const char *op, char *d, int cabe)
{
	const char *p = jg_args;
	int n = 0;
	size_t l = strlen(op);

	d[0] = 0;
	while (*p && strncmp(p, op, l))
		p++;
	if (!*p)
		return;
	p += l;
	while (*p && *p != ' ' && n < cabe - 1)
		d[n++] = *p++;
	d[n] = 0;
}

int principal(void)
{
	struct suceso s;
	char r[MAX_RUTA];
	u32 an, al;

	{
		u32 n = sc(SC_ARGUMENTOS, (u32)jg_args, sizeof jg_args - 1, 0), i;

		if (ES_ERROR(n))
			n = 0;
		jg_args[MIN(n, sizeof jg_args - 1)] = 0;
		for (i = 0; jg_args[i]; i++)
			jg_args[i] = (char)mayus((unsigned char)jg_args[i]);
	}
	lee_ajustes();
	if (arg_hay("/X1"))
		escala = 1;
	if (arg_hay("/X2"))
		escala = 2;
	if (arg_hay("/X3"))
		escala = 3;
	if (arg_hay("/X4"))
		escala = 4;
	if (arg_hay("/FPS"))
		contador = 1;	/* (CONSOLAS-RÁPIDAS) el contador, sin guardarlo */
	if (arg_hay("/ESTIRAR"))
		estirar = 1;
	arg_texto("/MIRA=", r, sizeof r);
	{
		const char *p = r;

		while (*p && n_mira < 8) {
			mira_dir[n_mira++] = (u16)hex(&p);
			if (*p == ',')
				p++;
			else
				break;
		}
	}
	{
		/* (la mayor escala hasta la elegida que quepa en la pantalla) */
		int man, mal;

		jg_tamano_maximo(&man, &mal);
		while (escala > 1 && (C->an * escala > man || C->al * escala + ALTO_BARRA + ALTO_ESTADO > mal))
			escala--;
	}
	an = (u32)MAX(C->an * escala, 520);
	al = (u32)MAX(C->al * escala + ALTO_BARRA + ALTO_ESTADO, 500);
	if (jg_abrir(NOMBRE, (int)an, (int)al, arg_hay("/COMPLETA") ? JV_COMPLETA : 0) < 0)
		return 1;
	{
		int d[6];

		memset(d, 0, sizeof d);
		sc(SC_VENTANAS_W32, 4, jg_ventana(), (u32)d);
		serie("%s: ventana %d x %d (x%d) en %d,%d\n", PRE, LZ.an, LZ.al, escala, d[0], d[1]);
	}
	pon_menus();
	ritmo_empieza(&rt);	/* (CONSOLAS-RITMO) */
	rt.arranque_ms = RT_OBJETIVO_MS + SERVICIO_DELANTE_MS;	/* (al empezar, el servicio se lleva sus 80 ms de la cola de una vez) */
	sonido_abrir();
	busca_cartuchos();
	arg_texto("/GUION=", r, sizeof r);
	if (r[0])
		lee_guion(r);
#ifdef ZX
	/* las ROM: las de /ROMS=carpeta, o las de la última vez; si no, se piden */
	arg_texto("/ROMS=", r, sizeof r);
	if (r[0] && pon_roms(r)) {
		rec_poner("Roms", r);
		rec_guardar();
	} else if (!rec_texto("Roms") || !pon_roms(rec_texto("Roms")))
		elegir_roms();
#endif
	if (argumento_rom(r, sizeof r)) {
		const char *b = strrchr(r, '\\');

		abre_cartucho(r, b ? b + 1 : r);
#ifdef ZX
	} else if (muestra_ruta[0] && roms_puestas)	/* (sin ROM, no se pide otra vez) */
#else
	} else if (muestra_ruta[0])
#endif
		abre_cartucho(muestra_ruta, MUESTRA_NOMBRE);
	seg_desde = jg_tics();
	while (!jg_salir) {
		int corre;
		u64 t0, t1;			/* (CONSOLAS-RÁPIDAS) el contador (ciclos del TSC) */
		u64 t_emu = 0, t_pinta = 0, t_subir = 0, t_comp = 0;
		int vista = 0;
		u32 falta = 0;			/* (CONSOLAS-RITMO) para el cuadro siguiente (µs) */

		while (sc(SC_SUCESO, jg_ventana(), (u32)&s, 0) == 1) {
			suceso(&s);
			if (jg_salir)
				break;
		}
		if (jg_salir)
			break;
		teclas_mirar();
		lee_mandos();
		{
			/* (tras cambiar, la F11 aún pulsada no vale: la 181 la vuelve a
			 * dar como nueva al olvidar las teclas, y se volvía atrás) */
			static u32 f11_cuando;

			if (tecla_vino(K_F11) && jg_tics() - f11_cuando > jg_hz / 2) {
				jg_pantalla_completa(!jg_completa);
				f11_cuando = jg_tics();
				diseno_sucio = 1;
			}
		}
		if (tecla_vino(K_F12))
			estado_serie();
		/* el teclado es suyo (no hay un menú ni otra ventana delante) */
		jg_activa = sc(SC_VENTANAS_W32, 7, 0, 0) == 1;
		if (hay_cartucho && !con_guion && (nuevos_mando[0] | nuevos_mando[1])) {
			if (nuevos_mando[0] & boton_de[B_PAUSA])
				pausa_o_sigue();
			else if (pausa_usuario)
				pausa_o_sigue();
		}
		corre = hay_cartucho && !pausa_usuario && !parada && !menu_abierto && !guion_parado && (jg_activa || con_guion);
		{
			/* (para las pruebas: cuándo se para sola y cuándo sigue) */
			static int quieta_antes;
			int quieta = hay_cartucho && !pausa_usuario && !guion_parado && !corre;

			if (quieta != quieta_antes)
				serie("%s: %s\n", PRE, quieta ? "parada (un menú, un diálogo u otra ventana)" : "sigue sola");
			quieta_antes = quieta;
		}
		if (corre) {
			t0 = rdtsc();
			emula(&falta);
			t_emu = rdtsc() - t0;
			if (cuadros_inicio && cuadro_n >= (u32)cuadros_inicio) {
				cuadros_inicio = 0;
				pausa_usuario = 1;
				sonido_callar();
				imagen_nueva = 1;
				serie("%s: en pausa (al abrir)\n", PRE);
			}
			callado = 0;
		} else {
			if (!callado)
				sonido_callar();
			callado = 1;
			ritmo_reloj_de_nuevo(&rt);
		}
		sav_mirar();
		if (jg_tics() - seg_desde >= jg_hz) {
			por_segundo = cuenta_seg;
			cuenta_seg = 0;
			seg_desde = jg_tics();
			imagen_nueva = 1;
			segundo_contador(corre);	/* (CONSOLAS-RÁPIDAS) */
		}
		t0 = rdtsc();
		if (diseno_sucio || imagen_nueva) {
			u32 antes = m_img;

			pinta();
			vista = m_img != antes;
		}
		t1 = rdtsc();
		t_pinta = t1 - t0;
		jg_subir();
		t_subir = rdtsc() - t1;
		/* (CONSOLAS-RITMO) esperar: a un cuadro por refresco, siempre al
		 * refresco (y la hora del cuadro se pega a él); por el reloj, al
		 * refresco si hay imagen nueva que componer y, si no, lo que falte
		 * para el cuadro siguiente (como mucho 20 ms, por los sucesos) */
		if (corre && refresco_vale && (sincronizado || vista)) {
			u32 q = sc(SC_MM, 2, 1, 0);

			if (ES_ERROR(q) || !q) {
				refresco_vale = 0;
				sincronizado = 0;
			} else {
				u64 cuando = hora_refresco();

				if (sincronizado)
					ritmo_engancha(&rt, cuando, periodo_us());
				if (vista)
					mira_tiron(cuando);
			}
			/* (CONSOLAS-RÁPIDAS) lo que ha tardado el núcleo en componer */
			if (vista && pant_vale) {
				mira_pantalla();
				t_comp = pant_vale ? pant[0] : 0;
			}
		} else if (corre) {
			if (vista)
				mira_tiron(reloj_us());
			if (falta)
				sc(SC_MM, 1, MIN(falta, 20000u), 0);
		} else
			sc(SC_DORMIR, 1, 0, 0);
		if (vista) {
			u64 todo = t_emu + t_pinta + t_subir + t_comp;

			m_emu += t_emu;
			m_pinta += t_pinta;
			m_subir += t_subir;
			m_comp += t_comp;
			if (todo > m_peor)
				m_peor = todo;
			if (todo < m_mejor)
				m_mejor = todo;
		}
	}
	sav_guardar();
	rec_guardar();
	if (canal)
		sc(192, canal, 0, 0);
	serie("%s: adiós\n", PRE);
	return 0;
}
