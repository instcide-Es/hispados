/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/consolas/frontal_sdl.c - Hispa-64, los juegos:
 * Hispa-Nes, Hispa-System e Hispa-Spectrum en Hispa-64, con SDL 2
 * (docs/64/HISPA-64.md, «Los juegos»). Las consolas son las de
 * Hispa-Pentium tal cual (castel/nucleo32/consolas: nes.c, sms.c, zx.c,
 * z80.c, psg.c, ay.c, por la interfaz de consola.h); esto es su ventana, como
 * frontal.c lo es en Hispa-Pentium. Se compila tres veces: -DNES (HISPANES),
 * -DSMS (HISPASMS) y -DZX (HISPAZX).
 *
 *  - La imagen, a escala entera (x1 a x4, o la mayor que quepa a pantalla
 *    completa: F11; Esc vuelve), copiando filas enteras (jg_escala) en la
 *    memoria de la ventana misma (sin copias de más: el vídeo «hispa64» de
 *    SDL). Abajo, la barra con el cartucho y los cuadros por segundo.
 *  - Al ritmo de la consola (60,1 Hz la NES; 59,9 o 49,7 la Master System;
 *    50 el Spectrum), por el reloj del núcleo; el sonido, por SDL (/dev/dsp,
 *    la mezcla del núcleo), unos 50 ms por delante: si se va de más, se tira
 *    un trozo; si se queda sin nada, se cuenta un corte.
 *  - Los mandos (SDL_GameController: los del núcleo, configurados con
 *    MANDOS.INI o de fábrica) como en Hispa-Pentium: por su sitio, el de
 *    abajo y el de la izquierda son B en la NES (botón 1 en la Master
 *    System); el de la derecha y el de arriba, A (botón 2); Back = Select,
 *    Start = Start (o Pausa); Home para y sigue. El segundo mando, jugador 2.
 *    Hispa-Spectrum: el mando hace de joystick (F4: Kempston, Sinclair 1 o
 *    cursores).
 *  - Teclas: flechas; NES: X = A, Z = B, Mayús = Select, Intro = Start;
 *    Master System: Z = botón 1, X = botón 2, Intro = Pausa; Spectrum: el
 *    teclado del Spectrum sobre el español (Mayús = CAPS SHIFT, Control =
 *    SYMBOL SHIFT). P (F5 en el Spectrum) pausa; F2 reinicia; F3 abre;
 *    F11 pantalla completa; F1 la ayuda; F10 o Ctrl+Q sale.
 *  - Abrir (F3, o el botón Start del mando con el cartucho en pausa): una
 *    lista de las carpetas y los archivos de la consola, con el teclado o el
 *    mando. Se recuerda la última carpeta ($HOME/.config/hispanes.ini...).
 *  - La partida de los cartuchos con pila, en un .SAV al lado (o en
 *    $HOME/.config).
 *  - Hispa-Spectrum: las ROM del Spectrum no son libres y no vienen: la
 *    primera vez se piden (48.rom; 128-0.rom y 128-1.rom, o 128.rom) y se
 *    recuerda su carpeta.
 * Para las pruebas: --guion=RUTA (los botones del jugador 1 por cuadros, «N
 * HEX» con los CB_*, y «N suma»: dice el CRC-32 de la imagen de ese cuadro;
 * sin pausa), --segundos=N (sale a los N), --completa, --x1..--x4, --mudo,
 * --roms=CARPETA. Lo que pasa, por stderr (que el escritorio manda al puerto
 * serie): «HISPANES: ...». */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "SDL.h"
#include "juego.h"
#include "consola.h"

#ifdef NES
#include "nes.h"
#define C (&consola_nes)
#define NOMBRE "Hispa-Nes"
#define PRE "HISPANES"
#define INI "hispanes.ini"
#define MUESTRA "/HISPA1.NES"
static const char *const EXT[] = { "NES", 0 };
#elif defined(SMS)
#include "sms.h"
#define C (&consola_sms)
#define NOMBRE "Hispa-System"
#define PRE "HISPASMS"
#define INI "hispasms.ini"
#define MUESTRA "/BUZO.SMS"
static const char *const EXT[] = { "SMS", "SG", 0 };
#elif defined(ZX)
#include "zx.h"
#define C (&consola_zx)
#define NOMBRE "Hispa-Spectrum"
#define PRE "HISPAZX"
#define INI "hispazx.ini"
#define MUESTRA "/PRUEBA48.Z80"
static const char *const EXT[] = { "Z80", "SNA", "TAP", "TZX", 0 };
#else
#error "frontal_sdl.c: -DNES, -DSMS o -DZX"
#endif

#define ALTO_BARRA 22
#define HZ_SONIDO 44100		/* (las consolas dan hasta 48.000: así se puede corregir hacia arriba) */
#define MAX_RUTA 512
#define C_FONDO 0x101418
#define C_BARRA 0x1F2933
#define C_LETRA 0xE2E8F0
#define C_TENUE 0x9AA5B1

static SDL_Window *ven;
static SDL_Surface *sup;
static SDL_AudioDeviceID audio;
static int escala = 2, completa, mudo, pausa, parada, salir, ayuda;
static int cuadros_antes_de_pausa;
static char rom_ruta[MAX_RUTA], rom_nombre[128], sav_ruta[MAX_RUTA], carpeta[MAX_RUTA];
static unsigned char *rom;
static unsigned rom_n;
static int hay_cartucho;
static unsigned cuadro_n;
static unsigned long cortes, tirados;
static c_u32 sav_cambios;
static uint64_t sav_desde;
static int sav_sucio;
#ifdef ZX
static int joystick;			/* 0 Kempston, 1 Sinclair 1, 2 cursores */
static char carpeta_roms[MAX_RUTA];
static int roms_puestas;
#endif

static void di(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void di(const char *f, ...)
{
	va_list a;

	fprintf(stderr, "%s: ", PRE);
	va_start(a, f);
	vfprintf(stderr, f, a);
	va_end(a);
	fputc('\n', stderr);
}

/* ---- los ajustes ($HOME/.config/INI: clave=valor) ---- */
static char ajustes[4096];

static void ruta_ajustes(char *d, size_t cabe)
{
	const char *h = getenv("HOME");

	snprintf(d, cabe, "%s/.config/%s", h && h[0] == '/' && h[1] ? h : "/casa", INI);
}

static void lee_ajustes(void)
{
	char r[MAX_RUTA];
	FILE *f;
	size_t n;

	ruta_ajustes(r, sizeof r);
	f = fopen(r, "rb");
	ajustes[0] = 0;
	if (!f)
		return;
	n = fread(ajustes, 1, sizeof ajustes - 1, f);
	ajustes[n] = 0;
	fclose(f);
}

static const char *ajuste(const char *clave, char *d, size_t cabe)
{
	size_t l = strlen(clave);
	const char *p = ajustes;

	d[0] = 0;
	while (*p) {
		if (!strncmp(p, clave, l) && p[l] == '=') {
			size_t i = 0;

			p += l + 1;
			while (*p && *p != '\n' && *p != '\r' && i + 1 < cabe)
				d[i++] = *p++;
			d[i] = 0;
			return d;
		}
		while (*p && *p != '\n')
			p++;
		if (*p)
			p++;
	}
	return NULL;
}

static void pon_ajuste(const char *clave, const char *valor)
{
	char nuevo[4096], r[MAX_RUTA], *b;
	const char *p = ajustes;
	size_t l = strlen(clave), n = 0;
	FILE *f;

	while (*p) {
		const char *e = strchr(p, '\n');
		size_t k = e ? (size_t)(e - p + 1) : strlen(p);

		if (!(!strncmp(p, clave, l) && p[l] == '=') && n + k < sizeof nuevo) {
			memcpy(nuevo + n, p, k);
			n += k;
		}
		p += k;
	}
	n += (size_t)snprintf(nuevo + n, sizeof nuevo - n, "%s=%s\n", clave, valor);
	nuevo[sizeof nuevo - 1] = 0;
	memcpy(ajustes, nuevo, sizeof ajustes);
	ajustes[sizeof ajustes - 1] = 0;
	ruta_ajustes(r, sizeof r);
	b = strrchr(r, '/');
	*b = 0;
	mkdir(r, 0755);
	*b = '/';
	f = fopen(r, "wb");
	if (f) {
		fputs(ajustes, f);
		fclose(f);
	}
}

/* ---- archivos ---- */
static unsigned char *lee_archivo(const char *r, unsigned *n, unsigned max)
{
	FILE *f = fopen(r, "rb");
	long l;
	unsigned char *d;

	*n = 0;
	if (!f)
		return NULL;
	fseek(f, 0, SEEK_END);
	l = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (l <= 0 || (unsigned long)l > max) {
		fclose(f);
		return NULL;
	}
	d = malloc((size_t)l + 1);
	if (d && fread(d, 1, (size_t)l, f) != (size_t)l) {
		free(d);
		d = NULL;
	}
	fclose(f);
	if (d)
		*n = (unsigned)l;
	return d;
}

static int escribe_archivo(const char *r, const void *d, unsigned n)
{
	FILE *f = fopen(r, "wb");
	int bien;

	if (!f)
		return 0;
	bien = fwrite(d, 1, n, f) == n;
	return fclose(f) == 0 && bien;
}

static const char *extension(const char *r)
{
	const char *p = strrchr(r, '.');

	return p && !strchr(p, '/') ? p + 1 : "";
}

static int es_de_la_consola(const char *nombre)
{
	int i;

	for (i = 0; EXT[i]; i++)
		if (!strcasecmp(extension(nombre), EXT[i]))
			return 1;
	return 0;
}

/* ---- la partida con pila (.SAV) ---- */
static c_u8 *pila_dentro(c_u32 *n)
{
#ifdef SMS
	return sms_pila_dentro(n);
#else
	return C->pila(n);
#endif
}

static void ruta_sav_otra(char *d, size_t cabe)
{
	const char *h = getenv("HOME"), *b = strrchr(sav_ruta, '/');

	snprintf(d, cabe, "%s/.config/%s", h && h[0] == '/' && h[1] ? h : "/casa", b ? b + 1 : sav_ruta);
}

static void sav_leer(void)
{
	c_u32 n = 0;
	c_u8 *p = pila_dentro(&n);
	unsigned k = 0;
	unsigned char *d;
	char otra[MAX_RUTA];

	sav_sucio = 0;
	sav_cambios = C->pila_cambios();
	if (!p || !n)
		return;
	d = lee_archivo(sav_ruta, &k, 1u << 20);
	if (!d) {
		ruta_sav_otra(otra, sizeof otra);
		d = lee_archivo(otra, &k, 1u << 20);
	}
	if (!d)
		return;
	memcpy(p, d, k < n ? k : n);
	free(d);
#ifdef SMS
	sms_pila_usada();
#endif
	sav_cambios = C->pila_cambios();
	di("partida guardada leída (%u octetos)", k);
}

static void sav_guardar(void)
{
	c_u32 n = 0;
	c_u8 *p;
	char otra[MAX_RUTA];

	if (!hay_cartucho || !sav_sucio)
		return;
	sav_sucio = 0;
	p = C->pila(&n);
	if (!p || !n)
		return;
	if (escribe_archivo(sav_ruta, p, n)) {
		di("partida guardada en %s", sav_ruta);
		return;
	}
	ruta_sav_otra(otra, sizeof otra);
	if (escribe_archivo(otra, p, n))
		di("partida guardada en %s (al lado del cartucho no se puede)", otra);
}

static void sav_mirar(void)
{
	c_u32 c;
	uint64_t t = jg_us();

	if (!hay_cartucho)
		return;
	c = C->pila_cambios();
	if (c != sav_cambios) {
		if (!sav_sucio)
			sav_desde = t;
		sav_sucio = 1;
		sav_cambios = c;
	}
	if (sav_sucio && t - sav_desde >= 2000000)
		sav_guardar();
}

/* ---- Hispa-Spectrum: las ROM del usuario ---- */
#ifdef ZX
static unsigned char *lee_rom(const char *dir, const char *nombre, unsigned quiero)
{
	char r[MAX_RUTA], nom[32];
	unsigned n = 0;
	unsigned char *d;
	int i;

	/* (como esté: 48.rom o 48.ROM) */
	for (i = 0; i < 2; i++) {
		size_t k;

		snprintf(nom, sizeof nom, "%s", nombre);
		for (k = 0; nom[k]; k++)
			nom[k] = (char)(i ? (nom[k] >= 'a' && nom[k] <= 'z' ? nom[k] - 32 : nom[k]) : (nom[k] >= 'A' && nom[k] <= 'Z' ? nom[k] + 32 : nom[k]));
		snprintf(r, sizeof r, "%s/%s", dir, nom);
		d = lee_archivo(r, &n, quiero);
		if (d && n == quiero)
			return d;
		free(d);
	}
	return NULL;
}

static int pon_roms(const char *dir)
{
	unsigned char *a = lee_rom(dir, "48.rom", 16384), *b0 = lee_rom(dir, "128-0.rom", 16384), *b1 = lee_rom(dir, "128-1.rom", 16384);
	unsigned char *t = NULL;

	if (!b0 || !b1) {
		t = lee_rom(dir, "128.rom", 32768);
		if (t) {
			free(b0);
			free(b1);
			b0 = t;
			b1 = t + 16384;
		}
	}
	if (!a && !b0) {
		free(b1);
		return 0;
	}
	zx_pon_roms(a, b0, b1);	/* (las copia) */
	roms_puestas = (a ? 1 : 0) + (b0 && b1 ? 2 : 0);
	free(a);
	if (t)
		free(t);
	else {
		free(b0);
		free(b1);
	}
	snprintf(carpeta_roms, sizeof carpeta_roms, "%s", dir);
	di("las ROM de %s: %s%s", dir, roms_puestas & 1 ? "48K " : "", roms_puestas & 2 ? "128K" : "");
	return roms_puestas;
}
#endif

/* ---- el sonido ---- */
static void sonido_abre(void)
{
	SDL_AudioSpec q, d;

	if (mudo)
		return;
	SDL_zero(q);
	q.freq = HZ_SONIDO;
	q.format = AUDIO_S16SYS;
	q.channels = 1;
	q.samples = 512;
	audio = SDL_OpenAudioDevice(NULL, 0, &q, &d, 0);
	if (!audio) {
		di("sin sonido (%s)", SDL_GetError());
		return;
	}
	C->sonido_hz(HZ_SONIDO);
	SDL_PauseAudioDevice(audio, 0);
	di("el sonido, a %d Hz (SDL: %s)", d.freq, SDL_GetCurrentAudioDriver());
}

/* lo de este cuadro, a la cola de SDL. La consola y la tarjeta tienen cada
 * una su reloj: para que la cola no crezca ni se vacíe, la frecuencia que se
 * le pide a la consola se corrige un poco (como mucho un 0,5 %) según lo que
 * haya en la cola, hacia unos 60 ms; si aun así pasa de 120 ms, se tira el
 * trozo; si se vacía, se cuenta un corte y se ceban 20 ms de silencio */
static int hz_pedida = HZ_SONIDO;

static void sonido_da(void)
{
	static c_i16 m[4096];
	static int cebado;
	int n = C->sonido(m, (int)(sizeof m / sizeof m[0])), hz;
	Uint32 cola;

	if (!audio || n <= 0)
		return;
	cola = SDL_GetQueuedAudioSize(audio) / 2;
	if (cebado && cola == 0 && cuadro_n > 10)
		cortes++;
	hz = HZ_SONIDO + ((int)(HZ_SONIDO * 6 / 100) - (int)cola) * 4;	/* (hacia 60 ms de cola) */
	if (hz > HZ_SONIDO + HZ_SONIDO / 200) hz = HZ_SONIDO + HZ_SONIDO / 200;
	if (hz < HZ_SONIDO - HZ_SONIDO / 200) hz = HZ_SONIDO - HZ_SONIDO / 200;
	if (hz != hz_pedida) {
		C->sonido_hz((c_u32)hz);
		hz_pedida = hz;
	}
	if (cola > HZ_SONIDO * 12 / 100) {	/* (más de 120 ms: va de más; este trozo sobra) */
		tirados++;
		return;
	}
	if (!cebado || cola == 0) {
		static c_i16 silencio[HZ_SONIDO * 2 / 100];

		SDL_QueueAudio(audio, silencio, sizeof silencio);
		cebado = 1;
	}
	SDL_QueueAudio(audio, m, (Uint32)n * 2);
}

static void sonido_calla(void)
{
	if (audio)
		SDL_ClearQueuedAudio(audio);
}

/* ---- la ventana ---- */
static int img_x, img_y, img_e;

static void diseno(void)
{
	int an, al, abajo = completa ? 0 : ALTO_BARRA;

	sup = SDL_GetWindowSurface(ven);
	if (!sup)
		return;
	an = sup->w;
	al = sup->h - abajo;
	img_e = an / C->an < al / C->al ? an / C->an : al / C->al;
	if (img_e < 1)
		img_e = 1;
	if (!completa && img_e > escala)
		img_e = escala;
	img_x = (an - C->an * img_e) / 2;
	img_y = (al - C->al * img_e) / 2;
	SDL_FillRect(sup, NULL, C_FONDO);
}

static void pon_tamano(void)
{
	if (completa)
		return;
	SDL_SetWindowSize(ven, C->an * escala, C->al * escala + ALTO_BARRA);
}

static void cambia_completa(void)
{
	completa = !completa;
	SDL_SetWindowFullscreen(ven, completa ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
	SDL_ShowCursor(completa ? SDL_DISABLE : SDL_ENABLE);
	if (!completa)
		pon_tamano();
	di("%s", completa ? "a pantalla completa" : "en la ventana");
}

static void titulo(void)
{
	char t[200];

	if (hay_cartucho)
		snprintf(t, sizeof t, "%s - %s", NOMBRE, rom_nombre);
	else
		snprintf(t, sizeof t, "%s", NOMBRE);
	SDL_SetWindowTitle(ven, t);
}

/* ---- la lista de abrir ---- */
#define MAX_LISTA 400
static struct {
	char nombre[256];
	int carpeta;
} lista[MAX_LISTA];
static int n_lista, sel_lista, abriendo;
static char aviso[200];

static int compara(const void *a, const void *b)
{
	const char *x = a, *y = b;
	int ca = *(const int *)(x + 256), cb = *(const int *)(y + 256);

	if (ca != cb)
		return cb - ca;
	return strcasecmp(x, y);
}

static void lee_carpeta(void)
{
	DIR *d;
	struct dirent *e;

	n_lista = 0;
	sel_lista = 0;
	if (strcmp(carpeta, "/")) {
		snprintf(lista[0].nombre, sizeof lista[0].nombre, "..");
		lista[0].carpeta = 1;
		n_lista = 1;
	}
	d = opendir(carpeta[0] ? carpeta : "/");
	if (!d)
		return;
	while ((e = readdir(d)) && n_lista < MAX_LISTA) {
		char r[MAX_RUTA * 2];
		struct stat st;
		int es_dir;

		if (e->d_name[0] == '.')
			continue;
		snprintf(r, sizeof r, "%s/%s", strcmp(carpeta, "/") ? carpeta : "", e->d_name);
		if (stat(r, &st))
			continue;
		es_dir = S_ISDIR(st.st_mode);
#ifdef ZX
		if (!es_dir && !es_de_la_consola(e->d_name) && strcasecmp(extension(e->d_name), "ROM"))
			continue;
#else
		if (!es_dir && !es_de_la_consola(e->d_name))
			continue;
#endif
		snprintf(lista[n_lista].nombre, sizeof lista[n_lista].nombre, "%s", e->d_name);
		lista[n_lista].carpeta = es_dir;
		n_lista++;
	}
	closedir(d);
	qsort(lista + (strcmp(carpeta, "/") ? 1 : 0), (size_t)(n_lista - (strcmp(carpeta, "/") ? 1 : 0)), sizeof lista[0], compara);
}

static void abre_lista(void)
{
	char t[MAX_RUTA];

	if (!carpeta[0])
		snprintf(carpeta, sizeof carpeta, "%s", ajuste("carpeta", t, sizeof t) && t[0] ? t : "/");
	abriendo = 1;
	parada = 1;
	sonido_calla();
	lee_carpeta();
	if (!n_lista && strcmp(carpeta, "/")) {
		snprintf(carpeta, sizeof carpeta, "/");
		lee_carpeta();
	}
}

static int abre_cartucho(const char *ruta);

static void elige_lista(void)
{
	char r[MAX_RUTA * 2];

	if (!n_lista)
		return;
	if (!strcmp(lista[sel_lista].nombre, "..")) {
		char *b = strrchr(carpeta, '/');

		if (b && b != carpeta)
			*b = 0;
		else
			snprintf(carpeta, sizeof carpeta, "/");
		lee_carpeta();
		return;
	}
	snprintf(r, sizeof r, "%s/%s", strcmp(carpeta, "/") ? carpeta : "", lista[sel_lista].nombre);
	if (lista[sel_lista].carpeta) {
		snprintf(carpeta, sizeof carpeta, "%s", r);
		lee_carpeta();
		return;
	}
#ifdef ZX
	if (!strcasecmp(extension(r), "ROM")) {
		if (pon_roms(carpeta)) {
			pon_ajuste("roms", carpeta);
			snprintf(aviso, sizeof aviso, "Las ROM del Spectrum, de %s", carpeta);
			if (rom_ruta[0])
				abre_cartucho(rom_ruta);
			else
				C->reiniciar();
		} else {
			snprintf(aviso, sizeof aviso, "En %s no están 48.rom ni 128.rom (o 128-0.rom y 128-1.rom)", carpeta);
		}
		abriendo = 0;
		parada = 0;
		return;
	}
#endif
	pon_ajuste("carpeta", carpeta);
	abriendo = 0;
	parada = 0;
	abre_cartucho(r);
}

static void pinta_lista(void)
{
	int f, alto = 20, cab = 52, cabe = (sup->h - cab - 10) / alto, desde;
	char t[MAX_RUTA + 64];

	SDL_FillRect(sup, NULL, C_FONDO);
#ifdef ZX
	snprintf(t, sizeof t, roms_puestas ? "Abrir un programa del Spectrum (.Z80, .SNA, .TAP, .TZX)" : "Elija una ROM del Spectrum (48.rom o 128.rom): no vienen con Hispa-Spectrum");
#else
	snprintf(t, sizeof t, "Abrir un cartucho de %s", NOMBRE);
#endif
	jg_texto(sup, 12, 22, 16, C_LETRA, t);
	snprintf(t, sizeof t, "%s   (Intro o A: abrir; Retroceso o B: subir; Esc: volver)", carpeta);
	jg_texto(sup, 12, 42, 13, C_TENUE, t);
	if (cabe < 1)
		cabe = 1;
	desde = sel_lista - cabe / 2;
	if (desde > n_lista - cabe)
		desde = n_lista - cabe;
	if (desde < 0)
		desde = 0;
	for (f = 0; f < cabe && desde + f < n_lista; f++) {
		int i = desde + f, y = cab + f * alto;

		if (i == sel_lista)
			jg_rect(sup, 6, y, sup->w - 12, alto, 0x2E4A70);
		snprintf(t, sizeof t, "%s%s", lista[i].nombre, lista[i].carpeta ? "/" : "");
		jg_texto(sup, 14, y + 15, 14, i == sel_lista ? 0xFFFFFF : C_LETRA, t);
	}
	if (!n_lista)
		jg_texto(sup, 14, cab + 15, 14, C_TENUE, "(nada que abrir aquí)");
}

/* ---- el cartucho ---- */
static int abre_cartucho(const char *ruta)
{
	unsigned n = 0;
	unsigned char *d = lee_archivo(ruta, &n, 6u << 20);
	char error[200];
	const char *b;

	if (!d) {
		snprintf(aviso, sizeof aviso, "No se puede leer %s", ruta);
		di("no se puede leer %s", ruta);
		return 0;
	}
	sav_guardar();
	error[0] = 0;
#ifdef ZX
	zx_formato(extension(ruta));
	C->opcion("joystick", joystick);
#endif
	if (C->cargar(d, n, error, sizeof error)) {
		di("no vale %s: %s", ruta, error);
		snprintf(aviso, sizeof aviso, "%s: %s", ruta, error[0] ? error : "no es un cartucho que se conozca");
		free(d);
#ifdef ZX
		if (strstr(error, "ROM")) {
			snprintf(rom_ruta, sizeof rom_ruta, "%s", ruta);	/* (se abre al tener las ROM) */
			abre_lista();
		}
#endif
		if (hay_cartucho && C->cargar(rom, rom_n, error, sizeof error))
			hay_cartucho = 0;
		return 0;
	}
	free(rom);
	rom = d;
	rom_n = n;
	hay_cartucho = 1;
	snprintf(rom_ruta, sizeof rom_ruta, "%s", ruta);
	b = strrchr(ruta, '/');
	snprintf(rom_nombre, sizeof rom_nombre, "%s", b ? b + 1 : ruta);
	snprintf(sav_ruta, sizeof sav_ruta, "%s", ruta);
	{
		char *p = strrchr(sav_ruta, '.');

		if (p && !strchr(p, '/'))
			*p = 0;
		strncat(sav_ruta, ".SAV", sizeof sav_ruta - strlen(sav_ruta) - 1);
	}
	sav_leer();
	cuadro_n = 0;
	pausa = 0;
	aviso[0] = 0;
	titulo();
	di("cartucho %s: %s", ruta, C->descripcion());
	return 1;
}

/* ---- el guion (las pruebas) ---- */
#define MAX_GUION 512
static struct {
	unsigned cuadro, botones;
	int suma;
} guion[MAX_GUION];
static int n_guion, i_guion, con_guion;
static unsigned guion_botones;

static unsigned crc32(const uint8_t *d, size_t n)
{
	unsigned c = 0xFFFFFFFFu, k;
	size_t i;

	for (i = 0; i < n; i++) {
		c ^= d[i];
		for (k = 0; k < 8; k++)
			c = (c >> 1) ^ (0xEDB88320u & -(c & 1));
	}
	return ~c;
}

static void lee_guion(const char *ruta)
{
	unsigned n = 0;
	unsigned char *d = lee_archivo(ruta, &n, 65536);
	char *p;

	if (!d) {
		di("no está el guion %s", ruta);
		return;
	}
	d[n] = 0;
	p = (char *)d;
	while (*p && n_guion < MAX_GUION) {
		while (*p == ' ' || *p == '\r' || *p == '\n')
			p++;
		if (*p == ';' || *p == '#') {
			while (*p && *p != '\n')
				p++;
			continue;
		}
		if (*p < '0' || *p > '9')
			break;
		guion[n_guion].cuadro = (unsigned)strtoul(p, &p, 10);
		while (*p == ' ')
			p++;
		if (!strncmp(p, "suma", 4))
			guion[n_guion].suma = 1;
		else
			guion[n_guion].botones = (unsigned)strtoul(p, &p, 16);
		n_guion++;
		while (*p && *p != '\n')
			p++;
	}
	free(d);
	con_guion = 1;
	di("guion %s: %d líneas", ruta, n_guion);
}

/* ---- la entrada ---- */
static unsigned botones_teclado(const Uint8 *k)
{
	unsigned b = 0;

	if (abriendo)
		return 0;
	if (k[SDL_SCANCODE_UP]) b |= CB_ARRIBA;
	if (k[SDL_SCANCODE_DOWN]) b |= CB_ABAJO;
	if (k[SDL_SCANCODE_LEFT]) b |= CB_IZQ;
	if (k[SDL_SCANCODE_RIGHT]) b |= CB_DER;
#ifdef NES
	if (k[SDL_SCANCODE_X]) b |= CB_A;
	if (k[SDL_SCANCODE_Z]) b |= CB_B;
	if (k[SDL_SCANCODE_LSHIFT] || k[SDL_SCANCODE_RSHIFT]) b |= CB_SELECT;
	if (k[SDL_SCANCODE_RETURN]) b |= CB_START;
#elif defined(SMS)
	if (k[SDL_SCANCODE_Z]) b |= CB_B;
	if (k[SDL_SCANCODE_X]) b |= CB_A;
	if (k[SDL_SCANCODE_RETURN]) b |= CB_START;
#endif
	return b;
}

/* lo del mando j, en CB_* (por su sitio, como en Hispa-Pentium) */
static unsigned botones_mando(int j)
{
	uint32_t m = jg_mando(j);
	unsigned b = 0;
	const uint32_t abajo_izq = (1u << SDL_CONTROLLER_BUTTON_A) | (1u << SDL_CONTROLLER_BUTTON_X);
	const uint32_t der_arriba = (1u << SDL_CONTROLLER_BUTTON_B) | (1u << SDL_CONTROLLER_BUTTON_Y);

	if (m & (1u << SDL_CONTROLLER_BUTTON_DPAD_UP)) b |= CB_ARRIBA;
	if (m & (1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN)) b |= CB_ABAJO;
	if (m & (1u << SDL_CONTROLLER_BUTTON_DPAD_LEFT)) b |= CB_IZQ;
	if (m & (1u << SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) b |= CB_DER;
#ifdef NES
	if (m & der_arriba) b |= CB_A;
	if (m & abajo_izq) b |= CB_B;
	if (m & (1u << SDL_CONTROLLER_BUTTON_BACK)) b |= CB_SELECT;
	if (m & (1u << SDL_CONTROLLER_BUTTON_START)) b |= CB_START;
#elif defined(SMS)
	if (m & abajo_izq) b |= CB_B;
	if (m & der_arriba) b |= CB_A;
	if (m & ((1u << SDL_CONTROLLER_BUTTON_START) | (1u << SDL_CONTROLLER_BUTTON_BACK))) b |= CB_START;
#else
	if (m & (abajo_izq | der_arriba)) b |= CB_A;
#endif
	return b;
}

#ifdef ZX
/* el teclado del Spectrum sobre el español: semifila, bit y si va con Caps (1) o Symbol (2) */
static const struct { SDL_Scancode sc; unsigned char fila, bit, con; } zx_mapa[] = {
	{ SDL_SCANCODE_LSHIFT, 0, 0, 0 }, { SDL_SCANCODE_RSHIFT, 0, 0, 0 }, { SDL_SCANCODE_Z, 0, 1, 0 }, { SDL_SCANCODE_X, 0, 2, 0 },
	{ SDL_SCANCODE_C, 0, 3, 0 }, { SDL_SCANCODE_V, 0, 4, 0 },
	{ SDL_SCANCODE_A, 1, 0, 0 }, { SDL_SCANCODE_S, 1, 1, 0 }, { SDL_SCANCODE_D, 1, 2, 0 }, { SDL_SCANCODE_F, 1, 3, 0 }, { SDL_SCANCODE_G, 1, 4, 0 },
	{ SDL_SCANCODE_Q, 2, 0, 0 }, { SDL_SCANCODE_W, 2, 1, 0 }, { SDL_SCANCODE_E, 2, 2, 0 }, { SDL_SCANCODE_R, 2, 3, 0 }, { SDL_SCANCODE_T, 2, 4, 0 },
	{ SDL_SCANCODE_1, 3, 0, 0 }, { SDL_SCANCODE_2, 3, 1, 0 }, { SDL_SCANCODE_3, 3, 2, 0 }, { SDL_SCANCODE_4, 3, 3, 0 }, { SDL_SCANCODE_5, 3, 4, 0 },
	{ SDL_SCANCODE_0, 4, 0, 0 }, { SDL_SCANCODE_9, 4, 1, 0 }, { SDL_SCANCODE_8, 4, 2, 0 }, { SDL_SCANCODE_7, 4, 3, 0 }, { SDL_SCANCODE_6, 4, 4, 0 },
	{ SDL_SCANCODE_P, 5, 0, 0 }, { SDL_SCANCODE_O, 5, 1, 0 }, { SDL_SCANCODE_I, 5, 2, 0 }, { SDL_SCANCODE_U, 5, 3, 0 }, { SDL_SCANCODE_Y, 5, 4, 0 },
	{ SDL_SCANCODE_RETURN, 6, 0, 0 }, { SDL_SCANCODE_KP_ENTER, 6, 0, 0 }, { SDL_SCANCODE_L, 6, 1, 0 }, { SDL_SCANCODE_K, 6, 2, 0 },
	{ SDL_SCANCODE_J, 6, 3, 0 }, { SDL_SCANCODE_H, 6, 4, 0 },
	{ SDL_SCANCODE_SPACE, 7, 0, 0 }, { SDL_SCANCODE_LCTRL, 7, 1, 0 }, { SDL_SCANCODE_RCTRL, 7, 1, 0 }, { SDL_SCANCODE_RALT, 7, 1, 0 },
	{ SDL_SCANCODE_M, 7, 2, 0 }, { SDL_SCANCODE_N, 7, 3, 0 }, { SDL_SCANCODE_B, 7, 4, 0 },
	/* las de más: Retroceso (Caps+0), las flechas (Caps+5 6 7 8), «,» «.» «-» «+» (con Symbol) */
	{ SDL_SCANCODE_BACKSPACE, 4, 0, 1 }, { SDL_SCANCODE_LEFT, 3, 4, 1 }, { SDL_SCANCODE_DOWN, 4, 4, 1 }, { SDL_SCANCODE_UP, 4, 3, 1 },
	{ SDL_SCANCODE_RIGHT, 4, 2, 1 },
	{ SDL_SCANCODE_COMMA, 7, 3, 2 }, { SDL_SCANCODE_PERIOD, 7, 2, 2 }, { SDL_SCANCODE_SLASH, 6, 3, 2 }, { SDL_SCANCODE_RIGHTBRACKET, 6, 2, 2 },
};

static void zx_matriz(const Uint8 *k, c_u8 m[8])
{
	unsigned i;

	memset(m, 0, 8);
	if (abriendo || con_guion)
		return;
	for (i = 0; i < sizeof zx_mapa / sizeof zx_mapa[0]; i++)
		if (k[zx_mapa[i].sc]) {
			m[zx_mapa[i].fila] |= (c_u8)(1u << zx_mapa[i].bit);
			if (zx_mapa[i].con == 1)
				m[0] |= 1;
			else if (zx_mapa[i].con == 2)
				m[7] |= 2;
		}
}
#endif

/* ---- un cuadro de la consola ---- */
static void un_cuadro(void)
{
	const Uint8 *k = SDL_GetKeyboardState(NULL);
	unsigned m1, m2;

	if (con_guion) {
		while (i_guion < n_guion && guion[i_guion].cuadro <= cuadro_n) {
			if (!guion[i_guion].suma)
				guion_botones = guion[i_guion].botones;
			i_guion++;
		}
		m1 = guion_botones;
		m2 = 0;
	} else {
		m1 = botones_teclado(k) | botones_mando(0);
		m2 = botones_mando(1);
	}
#ifdef ZX
	{
		c_u8 m[8];

		zx_matriz(k, m);
		zx_teclas(m);
	}
#endif
	C->cuadro(m1, m2);
	cuadro_n++;
	sonido_da();
	if (con_guion) {
		int j;

		for (j = 0; j < n_guion; j++)
			if (guion[j].suma && guion[j].cuadro == cuadro_n)
				di("cuadro %u suma %08X", cuadro_n, crc32(C->puntos(), (size_t)(C->an * C->al)));
	}
}

/* ---- pintar ---- */
static void pinta(void)
{
	char t[256];
	SDL_Rect r;

	if (!sup)
		return;
	if (abriendo) {
		pinta_lista();
		SDL_UpdateWindowSurface(ven);
		return;
	}
	jg_escala(sup, img_x, img_y, C->imagen(), C->an, C->al, img_e);
	if (pausa || ayuda || aviso[0]) {
		int y = img_y + 30;

		if (pausa && !ayuda) {
			jg_rect(sup, img_x + 8, y - 18, 150, 26, 0x000000);
			jg_texto(sup, img_x + 16, y, 16, 0xFFFFFF, "En pausa");
			y += 30;
		}
		if (ayuda) {
#ifdef NES
			static const char *const l[] = { "Flechas: mover   X: A   Z: B", "Mayús: Select   Intro: Start", "P: pausa   F2: reiniciar   F3: abrir",
				"F11: pantalla completa   F10: salir", "Mando: el de la derecha y el de arriba, A;", "el de abajo y el de la izquierda, B", 0 };
#elif defined(SMS)
			static const char *const l[] = { "Flechas: mover   Z: botón 1   X: botón 2", "Intro: Pausa de la consola", "P: pausa   F2: reiniciar   F3: abrir",
				"F11: pantalla completa   F10: salir", "Mando: abajo e izquierda, botón 1;", "derecha y arriba, botón 2", 0 };
#else
			static const char *const l[] = { "El teclado del Spectrum: Mayús = CAPS SHIFT,", "Control = SYMBOL SHIFT; Retroceso borra", "F5: pausa   F2: reiniciar   F3: abrir",
				"F4: el joystick (Kempston, Sinclair, cursores)", "F11: pantalla completa   F10: salir", 0 };
#endif
			int i;

			jg_rect(sup, img_x + 8, y - 18, C->an * img_e - 16 > 300 ? C->an * img_e - 16 : 300, 22 * 6 + 10, 0x000000);
			for (i = 0; l[i]; i++)
				jg_texto(sup, img_x + 16, y + i * 22, 14, 0xFFFFFF, l[i]);
		} else if (aviso[0]) {
			jg_rect(sup, img_x + 8, y - 18, C->an * img_e - 16, 26, 0x5A1A1A);
			jg_texto(sup, img_x + 16, y, 13, 0xFFFFFF, aviso);
		}
	}
	if (!completa) {
		r.x = 0;
		r.y = sup->h - ALTO_BARRA;
		r.w = sup->w;
		r.h = ALTO_BARRA;
		SDL_FillRect(sup, &r, C_BARRA);
#ifdef ZX
		snprintf(t, sizeof t, "%s   %d c/s   joystick %s%s", hay_cartucho ? rom_nombre : "(F3: abrir)", jg_fps(),
			 joystick == 0 ? "Kempston" : joystick == 1 ? "Sinclair" : "cursores", jg_hay_mando(0) ? "   mando" : "");
#else
		snprintf(t, sizeof t, "%s   %d c/s%s%s", hay_cartucho ? rom_nombre : "(F3: abrir un cartucho)", jg_fps(),
			 jg_hay_mando(0) ? "   mando 1" : "", jg_hay_mando(1) ? " y 2" : "");
#endif
		jg_texto(sup, 8, sup->h - 6, 13, C_LETRA, t);
		SDL_UpdateWindowSurface(ven);
	} else {
		/* (a pantalla completa, solo la imagen) */
		r.x = img_x;
		r.y = img_y;
		r.w = C->an * img_e;
		r.h = C->al * img_e;
		if (pausa || ayuda || aviso[0])
			SDL_UpdateWindowSurface(ven);
		else
			SDL_UpdateWindowSurfaceRects(ven, &r, 1);
	}
}

/* ---- los sucesos ---- */
static void tecla(SDL_Keycode k, SDL_Keymod mods, int repetida)
{
	if (abriendo) {
		if (k == SDLK_ESCAPE) {
			abriendo = 0;
			parada = 0;
			diseno();
		} else if (k == SDLK_UP && sel_lista > 0) sel_lista--;
		else if (k == SDLK_DOWN && sel_lista + 1 < n_lista) sel_lista++;
		else if (k == SDLK_PAGEUP) sel_lista = sel_lista > 10 ? sel_lista - 10 : 0;
		else if (k == SDLK_PAGEDOWN) sel_lista = sel_lista + 10 < n_lista ? sel_lista + 10 : n_lista - 1;
		else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
			elige_lista();
			if (!abriendo)
				diseno();
		} else if (k == SDLK_BACKSPACE) {
			sel_lista = 0;
			if (n_lista && !strcmp(lista[0].nombre, ".."))
				elige_lista();
		}
		return;
	}
	if (repetida)
		return;
	if (aviso[0] && k != SDLK_F1)
		aviso[0] = 0;
	if (ayuda) {
		ayuda = 0;
		diseno();
		return;
	}
	switch (k) {
	case SDLK_F1: ayuda = 1; break;
	case SDLK_F2: if (hay_cartucho) { C->reiniciar(); di("reiniciada"); } break;
	case SDLK_F3: abre_lista(); break;
	case SDLK_F10: salir = 1; break;
	case SDLK_F11: cambia_completa(); break;
	case SDLK_ESCAPE: if (completa) cambia_completa(); break;
#ifdef ZX
	case SDLK_F5: pausa = !pausa; if (pausa) sonido_calla(); break;
	case SDLK_F4:
		joystick = (joystick + 1) % 3;
		C->opcion("joystick", joystick);
		{
			char v[8];

			snprintf(v, sizeof v, "%d", joystick);
			pon_ajuste("joystick", v);
		}
		break;
#else
	case SDLK_p: pausa = !pausa; if (pausa) sonido_calla(); break;
#endif
	case SDLK_q: if (mods & KMOD_CTRL) salir = 1; break;
	case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4:
#ifndef ZX
		if (!completa) {
			escala = k - SDLK_0;
			pon_tamano();
		}
#endif
		break;
	default:
		/* (en pausa, otra tecla sigue) */
#ifndef ZX
		if (pausa && k != SDLK_LSHIFT && k != SDLK_RSHIFT && k != SDLK_LCTRL && k != SDLK_RCTRL)
			pausa = 0;
#endif
		break;
	}
}

static void boton_mando(int b)
{
	if (abriendo) {
		if (b == SDL_CONTROLLER_BUTTON_DPAD_UP && sel_lista > 0) sel_lista--;
		else if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN && sel_lista + 1 < n_lista) sel_lista++;
		else if (b == SDL_CONTROLLER_BUTTON_A) { elige_lista(); if (!abriendo) diseno(); }
		else if (b == SDL_CONTROLLER_BUTTON_B) {
			sel_lista = 0;
			if (n_lista && !strcmp(lista[0].nombre, "..")) elige_lista();
			else { abriendo = 0; parada = 0; diseno(); }
		}
		return;
	}
	if (b == SDL_CONTROLLER_BUTTON_GUIDE) {
		pausa = !pausa;
		if (pausa)
			sonido_calla();
	} else if (pausa && b == SDL_CONTROLLER_BUTTON_BACK) {
		abre_lista();
	} else if (pausa) {
		pausa = 0;
	}
}

static void sucesos(void)
{
	SDL_Event e;

	while (SDL_PollEvent(&e)) {
		jg_mandos_suceso(&e);
		switch (e.type) {
		case SDL_QUIT:
			salir = 1;
			break;
		case SDL_KEYDOWN:
			tecla(e.key.keysym.sym, (SDL_Keymod)e.key.keysym.mod, e.key.repeat);
			break;
		case SDL_CONTROLLERBUTTONDOWN:
			boton_mando(e.cbutton.button);
			break;
		case SDL_MOUSEBUTTONDOWN:
			if (pausa)
				pausa = 0;
			break;
		case SDL_WINDOWEVENT:
			if (e.window.event == SDL_WINDOWEVENT_RESIZED || e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
				diseno();
			else if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
				parada = 1;	/* (callada, sin letrero) */
				sonido_calla();
			} else if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED && !abriendo)
				parada = 0;
			break;
		}
	}
}

int main(int argc, char **argv)
{
	const char *ruta = NULL, *guion_r = NULL;
	int segundos = 0, i;
	uint64_t t0, siguiente, periodo;
#ifdef ZX
	char t[MAX_RUTA];
#endif

	setvbuf(stderr, NULL, _IOLBF, 0);
	setenv("HISPA_SONIDO_CUENTA", "1", 0);	/* (al salir, el driver de SDL dice los cortes de verdad: /dev/dsp sin nada) */
	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--completa")) completa = 1;
		else if (!strcmp(argv[i], "--mudo")) mudo = 1;
		else if (!strncmp(argv[i], "--x", 3) && argv[i][3] >= '1' && argv[i][3] <= '4') escala = argv[i][3] - '0';
		/* (con «=» o con «:»: desde el escritorio, VENTANAS separa los argumentos con «=») */
		else if (!strncmp(argv[i], "--segundos", 10) && argv[i][10]) segundos = atoi(argv[i] + 11);
		else if (!strncmp(argv[i], "--guion", 7) && argv[i][7]) guion_r = argv[i] + 8;
#ifdef ZX
		else if (!strncmp(argv[i], "--roms", 6) && argv[i][6]) pon_roms(argv[i] + 7);
#endif
		else if (argv[i][0] != '-') ruta = argv[i];
	}
	lee_ajustes();
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) < 0) {
		di("no se puede empezar SDL: %s", SDL_GetError());
		return 1;
	}
	jg_letra();
	ven = SDL_CreateWindow(NOMBRE, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, C->an * escala, C->al * escala + ALTO_BARRA,
			       SDL_WINDOW_RESIZABLE | (completa ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
	if (!ven) {
		di("no se puede abrir la ventana: %s", SDL_GetError());
		return 1;
	}
	if (completa)
		SDL_ShowCursor(SDL_DISABLE);
	jg_mandos_abre();
	sonido_abre();
#ifdef ZX
	if (!roms_puestas && ajuste("roms", t, sizeof t) && t[0])
		pon_roms(t);
	if (!roms_puestas)
		pon_roms("/casa/ROMS/ZX");
	if (ajuste("joystick", t, sizeof t))
		joystick = atoi(t) % 3;
#endif
	if (guion_r)
		lee_guion(guion_r);
	if (!ruta && access(MUESTRA, F_OK) == 0)
		ruta = MUESTRA;
	if (ruta)
		abre_cartucho(ruta);
	else
		abre_lista();
	diseno();
	/* (sin guion: corre un segundo y se queda en pausa, como en Hispa-Pentium) */
	cuadros_antes_de_pausa = con_guion || segundos ? -1 : 60;
	jg_cuenta_empieza(PRE, C->hz_mil() / 1000.0);
	periodo = 1000000000ull / C->hz_mil();
	t0 = siguiente = jg_us();
	while (!salir) {
		int corre;

		sucesos();
		corre = hay_cartucho && !pausa && !parada && !abriendo && (!ayuda || con_guion);
#ifdef ZX
		corre = corre && zx_con_rom();
#endif
		if (corre) {
			un_cuadro();
			if (cuadros_antes_de_pausa > 0 && --cuadros_antes_de_pausa == 0) {
				pausa = 1;
				sonido_calla();
			}
			sav_mirar();
		}
		pinta();
		jg_cuadro();
		/* el siguiente, a su hora (si va muy atrás: un diálogo, el disco, desde aquí);
		 * parada o en pausa, 10 veces por segundo: sin gastar el procesador */
		siguiente += corre || abriendo ? periodo : 100000;
		if (jg_us() > siguiente + 100000)
			siguiente = jg_us();
		jg_espera_hasta(siguiente);
		if (segundos && jg_us() - t0 >= (uint64_t)segundos * 1000000u)
			salir = 1;
	}
	sav_guardar();
	jg_cuenta_resumen();
	di("el sonido: la cola de SDL, vacía %lu veces; %lu trozos tirados (iba de más)", cortes, tirados);
	if (audio)
		SDL_CloseAudioDevice(audio);
	SDL_DestroyWindow(ven);
	SDL_Quit();
	return 0;
}
