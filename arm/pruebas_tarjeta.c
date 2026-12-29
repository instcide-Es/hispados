/* pruebas_tarjeta.c - fat.c, ranuras.c y copias.c en el anfitrión (con ASan),
 * sobre imágenes de disco de verdad que prepara pruebas_tarjeta.py con
 * mkfs.vfat y mtools (y que luego mira con fsck.vfat y mcopy).
 *
 *   pruebas_tarjeta lista IMG               la raíz («nombre tam largo»)
 *   pruebas_tarjeta lee IMG NOMBRE SALIDA   un archivo, a SALIDA
 *   pruebas_tarjeta escribe IMG NOMBRE ENTRADA [sustituye]
 *   pruebas_tarjeta borra IMG NOMBRE
 *   pruebas_tarjeta hostil IMG              monta, lista, lee todo: no debe romperse
 *   pruebas_tarjeta prepara IMG             deja el arranque con dos copias (serie 8 en A)
 *   pruebas_tarjeta copias IMG              las dos copias: estropeadas, sin confirmar,
 *                                            colgadas y el CORTE DE LUZ en cada escritura
 *   pruebas_tarjeta puras                   estado, bloque del eslabón (sin imagen)
 *   pruebas_tarjeta paso IMG guarda SERIE   (W-1) un paso del ciclo, sobre la imagen:
 *   pruebas_tarjeta paso IMG arranca          guarda un paquete de esa serie, el eslabón
 *   pruebas_tarjeta paso IMG confirma A|B     elige (y apunta el intento), confirma,
 *   pruebas_tarjeta paso IMG adopta A|B       adopta; pruebas_tarjeta.py mira entre paso
 *                                            y paso con mtools y fsck.vfat
 *
 * Las pruebas dicen «bien:»/«MAL:» y al final «N bien, M mal».
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "copias.h"
#include "firma.h"

static int bien_n, mal_n;
static void mira(int ok, const char *q)
{
	if (ok) { bien_n++; printf("  bien: %s\n", q); }
	else { mal_n++; printf("  MAL:  %s\n", q); }
}

/* ---- el disco: una imagen en memoria; el corte de luz ---- */
typedef struct {
	u8 *d;
	u32 sectores;
	long escrituras;
	long corte;		/* la escritura número «corte» no llega entera y ya no llega ninguna (0: nunca) */
	int rasgada;		/* esa escritura deja medio sector nuevo y medio viejo */
	int cortado;
	long dana_en;		/* G-1: en la escritura número «dana_en», además, */
	u32 dana_lba;		/* se estropea un octeto del sector «dana_lba» */
} Img;

static int i_lee(void *c, u32 lba, u8 *b)
{
	Img *m = c;
	if (lba >= m->sectores)
		return 0;
	memcpy(b, m->d + (usize)lba * 512, 512);
	return 1;
}

static int i_escribe(void *c, u32 lba, const u8 *b)
{
	Img *m = c;
	if (lba >= m->sectores || m->cortado)
		return 0;
	m->escrituras++;
	if (m->dana_en && m->escrituras == m->dana_en)
		m->d[(usize)m->dana_lba * 512 + 7] ^= 0x40;
	if (m->corte && m->escrituras >= m->corte) {
		m->cortado = 1;
		if (m->rasgada)
			memcpy(m->d + (usize)lba * 512, b, 256);
		return 0;
	}
	memcpy(m->d + (usize)lba * 512, b, 512);
	return 1;
}

static u8 *carga(const char *ruta, u32 *sectores)
{
	FILE *f = fopen(ruta, "rb");
	if (!f) { perror(ruta); exit(2); }
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (n <= 0 || n % 512) { fprintf(stderr, "%s: tamaño raro\n", ruta); exit(2); }
	u8 *d = malloc((usize)n);
	if (fread(d, 1, (usize)n, f) != (usize)n) { perror(ruta); exit(2); }
	fclose(f);
	*sectores = (u32)(n / 512);
	return d;
}

static void guarda_img(const char *ruta, const u8 *d, u32 sectores)
{
	FILE *f = fopen(ruta, "wb");
	if (!f || fwrite(d, 512, sectores, f) != sectores) { perror(ruta); exit(2); }
	fclose(f);
}

static void disco_de(FatDisco *fd, Img *m)
{
	memset(fd, 0, sizeof *fd);
	fd->lee = i_lee;
	fd->escribe = i_escribe;
	fd->ctx = m;
	fd->sectores = m->sectores;
}

/* ---- un paquete de prueba (sin firma: el eslabón no la mira) ---- */
static void p16(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void p32(u8 *p, u32 v) { p16(p, v); p16(p + 2, v >> 16); }
static void p64(u8 *p, u64 v) { p32(p, (u32)v); p32(p + 4, (u32)(v >> 32)); }

static u8 *paquete(u64 serie, u32 tam_imagen, u32 *tam)
{
	u8 *p = calloc(1, PAQ_CABECERA + tam_imagen);
	u8 *im = p + PAQ_CABECERA;
	for (u32 i = 0; i < tam_imagen; i++)
		im[i] = (u8)(i * 7 + serie * 13 + (i >> 9));
	u8 *s = im + SELLO_DESPLAZAMIENTO;
	memset(s, 0, SELLO_LARGO);
	memcpy(s, "HISPASELLO", 10);
	p16(s + 10, HISPA_ARM_PROTOCOLO_TRASPASO); p32(s + 12, PAQ_PLACA_RPI3); p64(s + 16, serie);
	p16(s + 24, 0); p16(s + 26, 0); p16(s + 28, (u32)serie); p16(s + 30, PAQ_ARQ_AARCH64);
	p32(s + 32, tam_imagen + 65536); p32(s + 36, tam_imagen);
	memcpy(p, "HISPAARM", 8);
	p16(p + 8, PAQ_FORMATO); p16(p + 10, PAQ_TIPO_NUCLEO); p32(p + 12, PAQ_PLACA_RPI3);
	p16(p + 16, PAQ_ARQ_AARCH64); p16(p + 18, PAQ_ALG_ED25519);
	p16(p + 20, 0); p16(p + 22, 0); p16(p + 24, (u32)serie);
	p64(p + 32, serie); p32(p + 40, tam_imagen); p32(p + 44, MAPA_NUCLEO); p32(p + 48, tam_imagen + 65536);
	Sha512 c;
	sha512_inicia(&c);
	sha512_mas(&c, im, tam_imagen);
	sha512_fin(&c, p + 64);
	char nombre[32];
	snprintf(nombre, sizeof nombre, "0.0.%u de prueba", (unsigned)serie);
	memcpy(p + 128, nombre, strlen(nombre));
	*tam = PAQ_CABECERA + tam_imagen;
	return p;
}

/* ---- órdenes sueltas ---- */
static int una_linea(void *dato, const FatEntrada *e)
{
	(void)dato;
	printf("%s %u %s\n", e->nombre, e->tam, e->largo);
	return 0;
}

static int monta(Fat *f, FatDisco *fd, Img *m, const char *ruta)
{
	m->d = carga(ruta, &m->sectores);
	disco_de(fd, m);
	int r = fat_monta(f, fd);
	if (r) {
		printf("NO MONTA: %s: %s\n", fat_error(r), f->motivo);
		free(m->d);
		m->d = 0;
	}
	return r;
}

static int o_lista(const char *img)
{
	Img m = { 0 };
	FatDisco fd;
	Fat f;
	if (monta(&f, &fd, &m, img))
		return 1;
	printf("FAT%d %u grupos de %u\n", f.tipo, f.grupos, fat_grupo_octetos(&f));
	int r = fat_lista(&f, una_linea, 0);
	free(m.d);
	return r < 0;
}

static int o_lee(const char *img, const char *nombre, const char *sal)
{
	Img m = { 0 };
	FatDisco fd;
	Fat f;
	FatEntrada e;
	if (monta(&f, &fd, &m, img))
		return 1;
	if (fat_busca(&f, nombre, &e) != 1) { printf("NO ESTÁ\n"); return 1; }
	u8 *b = malloc(e.tam + 1);
	int r = fat_lee(&f, &e, 0, b, e.tam);
	if (r != (int)e.tam) { printf("NO SE LEE: %s\n", f.motivo); return 1; }
	FILE *o = fopen(sal, "wb");
	fwrite(b, 1, e.tam, o);
	fclose(o);
	free(b);
	free(m.d);
	return 0;
}

static int o_escribe(const char *img, const char *nombre, const char *ent, int sust)
{
	Img m = { 0 };
	FatDisco fd;
	Fat f;
	u32 sec;
	if (monta(&f, &fd, &m, img))
		return 1;
	FILE *i = fopen(ent, "rb");
	fseek(i, 0, SEEK_END);
	long n = ftell(i);
	fseek(i, 0, SEEK_SET);
	u8 *b = malloc((usize)n + 1);
	if (fread(b, 1, (usize)n, i) != (usize)n) return 2;
	fclose(i);
	int r = fat_escribe(&f, nombre, b, (u32)n, sust);
	if (r)
		printf("NO SE ESCRIBE: %s: %s\n", fat_error(r), f.motivo);
	sec = m.sectores;
	guarda_img(img, m.d, sec);
	free(b);
	free(m.d);
	return r != 0;
}

/* (0.0.11) sustituir «nombre» con el corte de luz en la escritura número
 * «corte» (0: sin corte); dice cuántas escrituras ha hecho y deja la imagen
 * como ha quedado (para mirar el bit de «sucio» y pasarle fsck.vfat) */
static int o_corta(const char *img, const char *nombre, const char *ent, long corte)
{
	Img m = { 0 };
	FatDisco fd;
	Fat f;
	if (monta(&f, &fd, &m, img))
		return 1;
	FILE *i = fopen(ent, "rb");
	if (!i)
		return 2;
	fseek(i, 0, SEEK_END);
	long n = ftell(i);
	fseek(i, 0, SEEK_SET);
	u8 *b = malloc((usize)n + 1);
	if (fread(b, 1, (usize)n, i) != (usize)n) return 2;
	fclose(i);
	m.corte = corte;
	int r = fat_escribe(&f, nombre, b, (u32)n, 1);
	/* (D-1) lo que diría «tarjeta»: montada de nuevo, solo leído */
	m.corte = 0;
	m.cortado = 0;
	int su = fat_monta(&f, &fd) ? -9 : fat_volumen_sucio(&f);
	printf("escrituras %ld %s volumen %s\n", m.escrituras, r ? fat_error(r) : "bien",
	       su == 0 ? "limpio" : su > 0 ? "sucio" : "?");
	guarda_img(img, m.d, m.sectores);
	free(b);
	free(m.d);
	return 0;
}

static int o_borra(const char *img, const char *nombre)
{
	Img m = { 0 };
	FatDisco fd;
	Fat f;
	if (monta(&f, &fd, &m, img))
		return 1;
	int r = fat_borra(&f, nombre);
	if (r)
		printf("NO SE BORRA: %s: %s\n", fat_error(r), f.motivo);
	guarda_img(img, m.d, m.sectores);
	free(m.d);
	return r != 0;
}

/* hostil: todo lo que se pueda leer, sin romperse (ASan) y sin dar más
 * vueltas de las debidas; el resultado da igual */
static int cuenta_e;
static int lee_todo_cb(void *dato, const FatEntrada *e)
{
	Fat *f = dato;
	static u8 b[1 << 20];
	cuenta_e++;
	u32 n = e->tam < sizeof b ? e->tam : (u32)sizeof b;
	fat_lee(f, e, 0, b, n);
	fat_lee(f, e, e->tam > 700 ? e->tam - 700 : 0, b, 600);
	return cuenta_e > 100000;
}
static void sin_nada(void *d, const u8 *x, u32 n) { (void)d; (void)x; (void)n; }
static int o_hostil(const char *img)
{
	Img m = { 0 };
	FatDisco fd;
	Fat f;
	FatEntrada e;
	m.d = carga(img, &m.sectores);
	disco_de(&fd, &m);
	int r = fat_monta(&f, &fd);
	if (r) {
		printf("no monta (%s)\n", fat_error(r));
		free(m.d);
		return 0;
	}
	r = fat_lista(&f, lee_todo_cb, &f);
	if (fat_busca(&f, "config.txt", &e) == 1)
		fat_recorre(&f, &e, sin_nada, 0);
	/* y que escribir sobre un disco roto no rompa nada (puede fallar) */
	u8 x[3000];
	memset(x, 'x', sizeof x);
	int w = fat_escribe(&f, "HOSTIL.TXT", x, sizeof x, 1);
	printf("monta; lista %d; escribe %d; %u lecturas\n", r, w, fd.lecturas);
	free(m.d);
	return 0;
}

/* ---- las dos copias ---- */
static u8 *bufer_esl;
static void calla(const char *t) { (void)t; }
static void dice(const char *t) { printf("      eslabón: %s\n", t); }

static int remonta(Fat *f, void *ctx)
{
	(void)ctx;
	return fat_monta(f, f->d) == 0;
}

/* el eslabón sobre la imagen: elige (y escribe el estado como él) */
static int eslabon(Img *m, Decision *d, int habla)
{
	FatDisco fd;
	Fat f;
	const char *por;
	disco_de(&fd, m);
	if (fat_monta(&f, &fd))
		return 0;
	return copias_elige(&f, bufer_esl, d, habla ? dice : calla, &por);
}

static int confirma(Img *m, int ranura)
{
	FatDisco fd;
	Fat f;
	char t[200];
	disco_de(&fd, m);
	if (fat_monta(&f, &fd))
		return 0;
	return copias_confirma(&f, ranura, t, sizeof t);
}

static int guarda(Img *m, const u8 *p, u32 tam, int *ranura, char *t, int n)
{
	FatDisco fd;
	Fat f;
	disco_de(&fd, m);
	int r = fat_monta(&f, &fd);
	if (r) {
		snprintf(t, (size_t)n, "no monta: %s", f.motivo);
		return 0;
	}
	return copias_guarda(&f, p, tam, t, n, ranura, remonta, 0);
}

static int lee_estado(Img *m, Estado *e)
{
	FatDisco fd;
	Fat f;
	int c;
	disco_de(&fd, m);
	return fat_monta(&f, &fd) == 0 && copias_lee_estado(&f, e, &c);
}

static int o_prepara(const char *img)
{
	Img m = { 0 };
	FatDisco fd;
	Fat f;
	u32 tam;
	u8 *p = paquete(8, 150000, &tam);
	if (monta(&f, &fd, &m, img))
		return 1;
	RanuraInfo inf;
	const char *q = ranura_paquete_vale(p, tam, &inf);
	if (q) { printf("el paquete de prueba no vale: %s\n", q); return 1; }
	Estado e;
	memset(&e, 0, sizeof e);
	e.secuencia = 1;
	e.estable = 0;
	e.nueva = RAN_NINGUNA;
	e.r[0] = inf;
	u8 est[EST_LARGO];
	memset(est, 0, sizeof est);
	estado_escribe(est, &e);
	int r = fat_escribe(&f, ranura_archivo[0], p, tam, 0);
	if (!r)
		r = fat_escribe(&f, EST_ARCHIVO, est, EST_LARGO, 0);
	if (r) { printf("no se prepara: %s\n", f.motivo); return 1; }
	guarda_img(img, m.d, m.sectores);
	free(p);
	free(m.d);
	return 0;
}

static int adopta(Img *m, int ranura, char *t, int n);

/* (W-1) un paso del ciclo de las dos copias sobre una imagen de verdad (la
 * tarjeta «tocada por Windows» de pruebas_tarjeta.py); dice lo que pasa en
 * una línea y deja la imagen escrita */
static int o_paso(const char *img, const char *que, const char *arg)
{
	Img m = { 0 };
	FatDisco fd;
	Fat f;
	char t[300] = "";
	int ok = 0, ranura = -1;
	if (monta(&f, &fd, &m, img))
		return 1;
	if (!strcmp(que, "guarda") && arg) {
		u32 tam;
		u8 *p = paquete((u64)strtoul(arg, 0, 10), 150000, &tam);
		ok = guarda(&m, p, tam, &ranura, t, sizeof t);
		printf("guarda: %s ranura %c %s\n", ok ? "BIEN" : "MAL", ranura >= 0 ? ranura_letra(ranura) : '-', t);
		free(p);
	} else if (!strcmp(que, "arranca")) {
		Decision d;
		bufer_esl = malloc(PAQ_CABECERA + PAQ_IMAGEN_MAX);
		ok = eslabon(&m, &d, 0) && d.ranura >= 0;
		printf("arranca: %s ranura %c modo %d serie %llu\n", ok ? "BIEN" : "MAL", d.ranura >= 0 ? ranura_letra(d.ranura) : '-',
		       d.modo, d.ranura >= 0 ? (unsigned long long)d.info[d.ranura].serie : 0ull);
		free(bufer_esl);
	} else if ((!strcmp(que, "confirma") || !strcmp(que, "adopta")) && arg && (arg[0] == 'A' || arg[0] == 'B')) {
		ranura = arg[0] - 'A';
		ok = que[0] == 'c' ? confirma(&m, ranura) : adopta(&m, ranura, t, sizeof t);
		printf("%s: %s ranura %c %s\n", que, ok ? "BIEN" : "MAL", arg[0], t);
	} else {
		printf("paso: no sé «%s»\n", que);
	}
	guarda_img(img, m.d, m.sectores);
	free(m.d);
	return !ok;
}

static void copia_img(Img *a, const Img *b)
{
	a->sectores = b->sectores;
	a->d = malloc((usize)b->sectores * 512);
	memcpy(a->d, b->d, (usize)b->sectores * 512);
	a->escrituras = 0;
	a->corte = 0;
	a->rasgada = 0;
	a->cortado = 0;
	a->dana_en = 0;
	a->dana_lba = 0;
}

/* ---- (c) lo que Hispa no escribe NUNCA: todo lo de la raíz que no sea
 * NUCLEO_A.PAQ, NUCLEO_B.PAQ ni ARRANQUE.EST (kernel8.img = el eslabón,
 * config.txt, cmdline.txt, start.elf, fixup.dat, bootcode.bin, los .dtb)
 * tiene que seguir igual octeto a octeto ---- */
#define INTOCABLES 32
static struct { char nombre[13]; u32 tam; u8 *d; } into[INTOCABLES];
static int n_into;

static int apunta_intocable(void *dato, const FatEntrada *e)
{
	Fat *f = dato;
	if (!strcmp(e->nombre, "NUCLEO_A.PAQ") || !strcmp(e->nombre, "NUCLEO_B.PAQ") || !strcmp(e->nombre, "ARRANQUE.EST") ||
	    (e->atributos & 0x18) || n_into >= INTOCABLES)
		return 0;
	snprintf(into[n_into].nombre, sizeof into[n_into].nombre, "%s", e->nombre);
	into[n_into].tam = e->tam;
	into[n_into].d = malloc(e->tam + 1);
	if (fat_lee(f, e, 0, into[n_into].d, e->tam) != (int)e->tam)
		return 1;
	n_into++;
	return 0;
}

static int intocables_de(Img *m)
{
	FatDisco fd;
	Fat f;
	disco_de(&fd, m);
	n_into = 0;
	return fat_monta(&f, &fd) == 0 && fat_lista(&f, apunta_intocable, &f) >= 0;
}

/* 1 si siguen todos igual; si no, *por dice cuál */
static int intocables_iguales(Img *m, char *por, int n)
{
	FatDisco fd;
	Fat f;
	FatEntrada e;
	static u8 b[1 << 20];
	disco_de(&fd, m);
	if (fat_monta(&f, &fd)) {
		snprintf(por, (size_t)n, "la tarjeta ya no se monta");
		return 0;
	}
	for (int i = 0; i < n_into; i++) {
		if (fat_busca(&f, into[i].nombre, &e) != 1 || e.tam != into[i].tam || e.tam > sizeof b ||
		    fat_lee(&f, &e, 0, b, e.tam) != (int)e.tam || memcmp(b, into[i].d, e.tam)) {
			snprintf(por, (size_t)n, "%s ha cambiado", into[i].nombre);
			return 0;
		}
	}
	return 1;
}

/* lo que tiene que pasar SIEMPRE tras un corte: el eslabón encuentra algo
 * sano que arrancar y es o la estable de antes (serie «vieja») o la nueva EN
 * PRUEBA (con el vigilante); y, si se vuelve a cortar la luz durante la
 * escritura del propio eslabón, igual. */
static long into_vistos, into_malos;
static int arranca_algo(Img *m, u64 vieja, u64 nueva, char *por, int n)
{
	Decision d;
	Img otra;
	char t[120];
	into_vistos++;
	if (!intocables_iguales(m, t, sizeof t)) {
		if (into_malos++ < 5)
			printf("      (c) %s\n", t);
	}
	if (!eslabon(m, &d, 0)) {
		snprintf(por, (size_t)n, "el eslabón no encuentra nada que arrancar");
		return 0;
	}
	u64 s = d.info[d.ranura].serie;
	if (!(s == vieja || (s == nueva && d.modo == MODO_PRUEBA) || (s == nueva && d.modo == MODO_NORMAL))) {
		snprintf(por, (size_t)n, "arranca la serie %llu en modo %d", (unsigned long long)s, d.modo);
		return 0;
	}
	return 1;
	(void)otra;
}

/* ---- R-1: la estable rota y la única sana nunca se confirmó desde la
 * tarjeta: UNA prueba con el vigilante (un plazo) y, si nadie la confirma,
 * se arranca SIN prueba y se queda (con aviso). Una placa sin nadie delante
 * acaba funcionando sola: como mucho UN reinicio, nunca un bucle de pruebas.
 * «m» viene del eslabón que ya arrancó la prueba ---- */
static int confirma(Img *m, int ranura);
static int eslabon(Img *m, Decision *d, int habla);
static int lee_estado(Img *m, Estado *e);
static int adopta(Img *m, int ranura, char *t, int n);
static void r1(Img *m0)
{
	Img m;
	Decision d;
	Estado e;
	copia_img(&m, m0);
	mira(lee_estado(&m, &e) && e.nueva == 1 && e.intentos == INTENTOS_OTRA - 1 && e.r[1].serie == 9 && e.estable == 0,
	     "R-1: el intento queda apuntado: la B pasa a «nueva» (serie 9), UNA prueba");
	Img sola;
	copia_img(&sola, &m);
	/* nadie confirma: el plazo vence y el vigilante reinicia (UN reinicio) */
	int bien = eslabon(&m, &d, 0) && d.ranura == 1 && d.modo == MODO_OTRA && d.nuevo.aviso == AV_OTRA_SIN_CONFIRMAR && d.escribe;
	u32 suceso = d.nuevo.suceso;
	mira(bien, "R-1: sin nadie delante, tras el plazo y UN reinicio: la B arranca SIN prueba, con aviso «no se confirmó», y se queda");
	int pruebas = 0, iguales = 1;
	for (int k = 0; k < 10; k++) {
		if (!eslabon(&m, &d, 0) || d.ranura != 1 || d.modo != MODO_OTRA || d.nuevo.suceso != suceso || d.escribe)
			iguales = 0;
		if (d.modo == MODO_PRUEBA)
			pruebas++;
	}
	mira(iguales && pruebas == 0,
	     "R-1: 10 arranques más (cortes de luz, reinicios): siempre la B sin prueba, el mismo suceso y sin escribir: nunca un bucle «prueba, plazo, reinicio»");
	mira(adopta(&m, 1, (char[200]){0}, 200) && lee_estado(&m, &e) && e.estable == 1 && e.nueva == RAN_NINGUNA && !e.aviso &&
	     eslabon(&m, &d, 0) && d.ranura == 1 && d.modo == MODO_NORMAL,
	     "R-1: y cuando llegue alguien, «actualiza confirma» (MODO_OTRA) la adopta: estable B, sin aviso");
	mira(confirma(&sola, 1) && lee_estado(&sola, &e) && e.estable == 1 && e.nueva == RAN_NINGUNA && !e.aviso,
	     "R-1: si se confirma dentro de la prueba, «actualiza confirma» la deja de estable");
	free(sola.d);
	free(m.d);
}

/* ---- G-1: la estable rota (o corrompida en silencio) y «guarda» ---- */

static void estropea(Img *m, int ranura, u32 k, u32 off)
{
	FatDisco fd;
	Fat f;
	FatEntrada e;
	u32 lba;
	disco_de(&fd, m);
	if (fat_monta(&f, &fd) == 0 && fat_busca(&f, ranura_archivo[ranura], &e) == 1 && fat_sector_de(&f, &e, k, &lba) == 0)
		m->d[(usize)lba * 512 + off] ^= 0x20;
}

static u32 sector_de(Img *m, int ranura, u32 k)
{
	FatDisco fd;
	Fat f;
	FatEntrada e;
	u32 lba = 0;
	disco_de(&fd, m);
	if (fat_monta(&f, &fd) == 0 && fat_busca(&f, ranura_archivo[ranura], &e) == 1)
		fat_sector_de(&f, &e, k, &lba);
	return lba;
}

static int adopta(Img *m, int ranura, char *t, int n)
{
	FatDisco fd;
	Fat f;
	disco_de(&fd, m);
	if (fat_monta(&f, &fd))
		return 0;
	return copias_adopta(&f, ranura, t, n);
}

/* la ranura r de «b» es la misma que la de «a»: el mismo archivo, con los
 * mismos sectores, y su contenido octeto a octeto */
static int ranura_igual(Img *a, Img *b, int r)
{
	FatDisco fa, fb;
	Fat f, g;
	FatEntrada ea, eb;
	static u8 x[PAQ_CABECERA + PAQ_IMAGEN_MAX], y[PAQ_CABECERA + PAQ_IMAGEN_MAX];
	disco_de(&fa, a);
	disco_de(&fb, b);
	if (fat_monta(&f, &fa) || fat_busca(&f, ranura_archivo[r], &ea) != 1 || ea.tam > sizeof x)
		return 0;
	if (fat_monta(&g, &fb) || fat_busca(&g, ranura_archivo[r], &eb) != 1 || eb.tam != ea.tam || eb.primero != ea.primero)
		return 0;
	return fat_lee(&f, &ea, 0, x, ea.tam) == (int)ea.tam && fat_lee(&g, &eb, 0, y, eb.tam) == (int)eb.tam &&
	       !memcmp(x, y, ea.tam);
}

/* el corte en cada escritura de «guarda» desde «ini»: siempre arranca la
 * sana de antes («vieja») o la nueva; y luego se puede volver a guardar */
static void g1_cortes(Img *ini, const char *que, u64 vieja, const u8 *p, u32 tam, u64 serie)
{
	char t[256], q[500];
	int ranura, cortes = 0, malos = 0;
	Decision d;
	long total;
	{
		Img x;
		copia_img(&x, ini);
		guarda(&x, p, tam, &ranura, t, sizeof t);
		total = x.escrituras;
		free(x.d);
	}
	for (int ras = 0; ras < 2; ras++)
		for (long c = 1; c <= total + 1; c++) {
			Img x;
			copia_img(&x, ini);
			x.corte = c;
			x.rasgada = ras;
			guarda(&x, p, tam, &ranura, t, sizeof t);
			x.corte = 0;
			x.cortado = 0;
			cortes++;
			int bien = 1;
			for (int k = 0; k < 3 && bien; k++)	/* y otro arranque, y otro */
				bien = arranca_algo(&x, vieja, serie, t, sizeof t);
			if (bien) {
				Img y;
				copia_img(&y, &x);
				if (!guarda(&y, p, tam, &ranura, t, sizeof t) || !eslabon(&y, &d, 0) ||
				    d.info[d.ranura].serie != serie || d.modo != MODO_PRUEBA ||
				    !arranca_algo(&y, vieja, serie, t, sizeof t))
					bien = 0, snprintf(q, sizeof q, "no se puede volver a guardar: %s", t), memcpy(t, q, sizeof t - 1), t[sizeof t - 1] = 0;
				free(y.d);
			}
			if (!bien && malos++ < 5)
				printf("      %s: corte en la escritura %ld%s: %s\n", que, c, ras ? " (a medias)" : "", t);
			free(x.d);
		}
	snprintf(q, sizeof q, "G-1 %s: corte de luz en cada una de las %ld escrituras de «guarda» (enteras y a medias, %d casos): siempre arranca la %llu o la %llu, y se puede volver a guardar",
		 que, total, cortes, (unsigned long long)vieja, (unsigned long long)serie);
	mira(malos == 0, q);
}

static void g1(Img *base, const u8 *p9, u32 t9, const u8 *p10, u32 t10)
{
	Img m, ini;
	Decision d;
	Estado e;
	char t[300], q[600];
	int ranura;
	printf("== G-1: «guarda» con la copia estable rota ==\n");

	/* 1) la estable (B, 9) rota; el eslabón arrancó la A (8) en MODO_OTRA y
	 *    el estado aún dice «estable B». «guarda» de la 10 (p. ej. tras una
	 *    carga en caliente): tiene que escribir en la B (la ROTA), no en la A */
	copia_img(&m, base);
	guarda(&m, p9, t9, &ranura, t, sizeof t);
	eslabon(&m, &d, 0);
	confirma(&m, 1);
	estropea(&m, 1, 0, 300);
	mira(eslabon(&m, &d, 0) && d.ranura == 0 && d.modo == MODO_OTRA, "G-1: la estable (B) rota: el eslabón arranca la A (8), «la otra»");
	copia_img(&ini, &m);
	int ok = guarda(&m, p10, t10, &ranura, t, sizeof t);
	snprintf(q, sizeof q, "G-1 (estable rota, otra sana): «guarda» de la 10 escribe en la B, la rota (%s, ranura %c)",
		 ok ? "bien" : t, ranura_letra(ranura));
	mira(ok && ranura == 1, q);
	mira(ranura_igual(&ini, &m, 0), "G-1: la única sana (A, 8) no ha cambiado ni un octeto");
	mira(lee_estado(&m, &e) && e.estable == 0 && e.nueva == 1 && e.intentos == 1 && e.r[0].serie == 8 && e.r[1].serie == 10,
	     "G-1: el estado: estable A (8), nueva B (10) por probar");
	mira(eslabon(&m, &d, 0) && d.ranura == 1 && d.modo == MODO_PRUEBA && arranca_algo(&m, 8, 10, t, sizeof t),
	     "G-1: se prueba la B (10) y, si no se confirma, vuelve la A (8)");
	free(m.d);
	g1_cortes(&ini, "estable rota + otra sana", 8, p10, t10, 10);
	free(ini.d);

	/* 2) la estable (B, 9) corrompida EN SILENCIO (sin reiniciar: el estado
	 *    no sabe nada) */
	copia_img(&m, base);
	guarda(&m, p9, t9, &ranura, t, sizeof t);
	eslabon(&m, &d, 0);
	confirma(&m, 1);
	estropea(&m, 1, 200, 11);
	copia_img(&ini, &m);
	ok = guarda(&m, p10, t10, &ranura, t, sizeof t);
	snprintf(q, sizeof q, "G-1 (estable corrompida en silencio): «guarda» de la 10 escribe en la B, la corrompida (%s, ranura %c)",
		 ok ? "bien" : t, ranura_letra(ranura));
	mira(ok && ranura == 1 && ranura_igual(&ini, &m, 0), q);
	free(m.d);
	g1_cortes(&ini, "estable corrompida en silencio", 8, p10, t10, 10);
	free(ini.d);

	/* 3) la otra sana pero el estado no la conoce (puesta a mano) */
	copia_img(&m, base);
	{
		FatDisco fd;
		Fat f;
		disco_de(&fd, &m);
		if (fat_monta(&f, &fd) || fat_escribe(&f, ranura_archivo[1], p9, t9, 0))
			printf("      no se pone la B a mano\n");
	}
	estropea(&m, 0, 5, 100);
	copia_img(&ini, &m);
	ok = guarda(&m, p10, t10, &ranura, t, sizeof t);
	snprintf(q, sizeof q, "G-1 (la otra sana sin estar en el estado): «guarda» escribe en la A, la rota (%s, ranura %c), y la B (9) pasa a estable",
		 ok ? "bien" : t, ranura_letra(ranura));
	mira(ok && ranura == 0 && ranura_igual(&ini, &m, 1) && lee_estado(&m, &e) && e.estable == 1 && e.r[1].serie == 9, q);
	free(m.d);
	g1_cortes(&ini, "la otra sana sin estar en el estado", 9, p10, t10, 10);
	free(ini.d);

	/* 4) ninguna sana: no se escribe NADA */
	copia_img(&m, base);
	guarda(&m, p9, t9, &ranura, t, sizeof t);
	eslabon(&m, &d, 0);
	confirma(&m, 1);
	estropea(&m, 1, 0, 300);
	estropea(&m, 0, 9, 40);
	m.escrituras = 0;
	ok = guarda(&m, p10, t10, &ranura, t, sizeof t);
	snprintf(q, sizeof q, "G-1: las dos rotas: «guarda» se niega sin escribir nada (%s; %ld escrituras)", ok ? "¡ha guardado!" : t,
		 m.escrituras);
	mira(!ok && m.escrituras == 0 && strstr(t, "NINGUNA COPIA"), q);
	free(m.d);

	/* 5) la estable se estropea MIENTRAS se escribe la otra: el estado no
	 *    cambia y se dice */
	copia_img(&m, base);
	copia_img(&ini, base);
	guarda(&ini, p9, t9, &ranura, t, sizeof t);	/* (solo para contar escrituras) */
	m.dana_en = ini.escrituras / 2;
	m.dana_lba = sector_de(&m, 0, 50);
	free(ini.d);
	ok = guarda(&m, p9, t9, &ranura, t, sizeof t);
	snprintf(q, sizeof q, "G-1: la estable (A) se estropea mientras se escribe la B: «guarda» falla y lo dice (%s)", ok ? "¡dice que bien!" : t);
	mira(!ok && strstr(t, "YA NO ESTÁ SANA") && lee_estado(&m, &e) && e.nueva == RAN_NINGUNA && e.estable == 0, q);
	mira(eslabon(&m, &d, 0) && d.ranura == 1 && d.modo == MODO_PRUEBA && d.nuevo.aviso == AV_ESTABLE_ROTA,
	     "G-1/R-1: y al arrancar, el eslabón coge la B (la única sana, nunca confirmada) EN PRUEBA, con aviso");
	r1(&m);
	free(m.d);

	/* 6) MODO_OTRA: «actualiza confirma» hace estable la arrancada */
	copia_img(&m, base);
	guarda(&m, p9, t9, &ranura, t, sizeof t);
	eslabon(&m, &d, 0);
	confirma(&m, 1);
	estropea(&m, 1, 0, 300);
	eslabon(&m, &d, 0);
	ok = adopta(&m, 0, t, sizeof t);
	mira(ok && lee_estado(&m, &e) && e.estable == 0 && e.r[1].serie == 0 && e.aviso == AV_NADA &&
	     eslabon(&m, &d, 0) && d.ranura == 0 && d.modo == MODO_NORMAL && !d.escribe,
	     "G-1: MODO_OTRA: «actualiza confirma» deja la A (la arrancada) de estable, sin aviso, y arranca normal");
	ok = adopta(&m, 1, t, sizeof t);
	snprintf(q, sizeof q, "G-1: no se puede hacer estable una ranura rota (%s)", ok ? "¡lo hace!" : t);
	mira(!ok, q);
	free(m.d);

	/* R-1: la nueva que NO se confirmó se olvida en el estado; si un día la
	 * estable se rompe y es lo único sano, se PRUEBA (no se arranca sin más) */
	copia_img(&m, base);
	guarda(&m, p9, t9, &ranura, t, sizeof t);
	eslabon(&m, &d, 0);			/* la B (9) en prueba */
	eslabon(&m, &d, 0);			/* no se confirmó: vuelve la A */
	mira(lee_estado(&m, &e) && e.aviso == AV_NUEVA_SIN_CONFIRMAR && e.r[1].serie == 0,
	     "R-1: la nueva que no se confirmó se borra del estado (ya no cuenta como conocida)");
	estropea(&m, 0, 7, 70);
	mira(eslabon(&m, &d, 0) && d.ranura == 1 && d.modo == MODO_PRUEBA,
	     "R-1: y si luego se estropea la estable, la B (que falló) se arranca EN PRUEBA, no como «la otra» sin vigilante");
	free(m.d);

	/* I-1: la tarjeta recién grabada, con DOS copias iguales */
	copia_img(&m, base);
	{
		FatDisco fd;
		Fat f;
		u32 t8;
		u8 *p8 = paquete(8, 150000, &t8);	/* el mismo que prepara puso en la A */
		RanuraInfo i8;
		Estado n;
		int c;
		disco_de(&fd, &m);
		int k = fat_monta(&f, &fd) == 0 && !ranura_paquete_vale(p8, t8, &i8) &&
			fat_escribe(&f, ranura_archivo[1], p8, t8, 0) == 0 && copias_lee_estado(&f, &n, &c);
		if (k) {
			n.r[1] = i8;
			n.secuencia++;
			k = copias_escribe_estado(&f, &n, 1 - c, t, sizeof t);
		}
		free(p8);
		mira(k && ranura_igual(&m, &m, 0) && eslabon(&m, &d, 0) && d.ranura == 0 && d.modo == MODO_NORMAL && !d.escribe,
		     "I-1: dos copias iguales (la A y la B, la misma serie 8): arranca la A, normal, sin escribir");
	}
	Img gem;
	copia_img(&gem, &m);
	{
		Img x;
		copia_img(&x, &gem);
		estropea(&x, 0, 3, 3);
		mira(eslabon(&x, &d, 0) && d.ranura == 1 && d.modo == MODO_OTRA && d.nuevo.aviso == AV_ESTABLE_ROTA,
		     "I-1: la A estropeada: arranca la B (la misma) como «la otra», sin prueba, y avisa");
		free(x.d);
		copia_img(&x, &gem);
		estropea(&x, 1, 3, 3);
		mira(eslabon(&x, &d, 0) && d.ranura == 0 && d.modo == MODO_NORMAL && !d.nuevo.aviso,
		     "I-1: la B estropeada: arranca la A sin drama (sin aviso)");
		free(x.d);
		copia_img(&x, &gem);
		ok = guarda(&x, p9, t9, &ranura, t, sizeof t);
		mira(ok && ranura == 1 && ranura_igual(&gem, &x, 0) && lee_estado(&x, &e) && e.estable == 0 && e.nueva == 1,
		     "I-1 + G-1: con las dos iguales, el primer «guarda» escribe en la B y la A no se toca");
		free(x.d);
		/* el estado perdido con las dos de la misma serie: la primera, sin prueba */
		copia_img(&x, &gem);
		{
			FatDisco fd;
			Fat f;
			FatEntrada es;
			u32 l0, l1;
			disco_de(&fd, &x);
			if (fat_monta(&f, &fd) == 0 && fat_busca(&f, EST_ARCHIVO, &es) == 1 &&
			    fat_sector_de(&f, &es, 0, &l0) == 0 && fat_sector_de(&f, &es, 1, &l1) == 0) {
				x.d[(usize)l0 * 512 + 40] ^= 1;
				x.d[(usize)l1 * 512 + 41] ^= 1;
			}
		}
		mira(eslabon(&x, &d, 0) && d.ranura == 0 && d.modo == MODO_NORMAL && d.nuevo.estable == 0 &&
		     d.nuevo.nueva == RAN_NINGUNA && d.nuevo.aviso == AV_ESTADO_PERDIDO,
		     "I-1: estado perdido con las dos de la misma serie: arranca la A sin «prueba» (y avisa)");
		free(x.d);
	}
	g1_cortes(&gem, "dos copias iguales (recién grabada)", 8, p9, t9, 9);
	free(gem.d);
	free(m.d);
}

static int o_copias(const char *ruta)
{
	Img base = { 0 }, m;
	Decision d;
	Estado e;
	char t[256], q[400];
	int ranura;
	u32 t9, t10;
	base.d = carga(ruta, &base.sectores);
	bufer_esl = malloc(PAQ_CABECERA + PAQ_IMAGEN_MAX);
	intocables_de(&base);
	u8 *p9 = paquete(9, 160000, &t9);
	u8 *p10 = paquete(10, 120000, &t10);

	printf("== El arranque con dos copias (copias.c, ranuras.c) ==\n");
	copia_img(&m, &base);
	mira(eslabon(&m, &d, 1) && d.ranura == 0 && d.modo == MODO_NORMAL && !d.escribe,
	     "recién preparada: arranca la A (serie 8), normal, sin escribir nada");

	/* guardar la 9: va a la B, la A no se toca */
	u8 *antes_a = malloc((usize)m.sectores * 512);
	memcpy(antes_a, m.d, (usize)m.sectores * 512);
	int ok = guarda(&m, p9, t9, &ranura, t, sizeof t);
	snprintf(q, sizeof q, "guarda la serie 9: en la ranura B (%s)", ok ? "bien" : t);
	mira(ok && ranura == 1, q);
	{
		/* los sectores de NUCLEO_A.PAQ siguen igual */
		FatDisco fd;
		Fat f;
		FatEntrada ea;
		disco_de(&fd, &m);
		int igual = fat_monta(&f, &fd) == 0 && fat_busca(&f, ranura_archivo[0], &ea) == 1;
		for (u32 k = 0; igual && k < (ea.tam + 511) / 512; k++) {
			u32 lba;
			igual = fat_sector_de(&f, &ea, k, &lba) == 0 &&
				!memcmp(m.d + (usize)lba * 512, antes_a + (usize)lba * 512, 512);
		}
		mira(igual, "la copia estable (NUCLEO_A.PAQ) no ha cambiado ni un octeto");
	}
	mira(lee_estado(&m, &e) && e.estable == 0 && e.nueva == 1 && e.intentos == 1 && e.r[1].serie == 9,
	     "el estado: estable A, nueva B «por probar» (1 intento)");
	{
		u32 t7;
		u8 *p7 = paquete(7, 9000, &t7);
		int g = guarda(&m, p7, t7, &ranura, t, sizeof t);
		snprintf(q, sizeof q, "guardar una serie MENOR que la estable (7 < 8): se niega (%s)", g ? "¡la ha guardado!" : t);
		mira(!g, q);
		free(p7);
		g = guarda(&m, p9, t9, &ranura, t, sizeof t);
		mira(g && ranura == 1 && lee_estado(&m, &e) && e.nueva == 1 && e.intentos == 1,
		     "guardar otra vez la 9 (aún por probar): vuelve a la B, la A sigue de estable");
	}
	Img sin_conf;
	copia_img(&sin_conf, &m);
	mira(eslabon(&m, &d, 1) && d.ranura == 1 && d.modo == MODO_PRUEBA && d.escribe_es_intento,
	     "1.er arranque: la B (9) EN PRUEBA, gastando su intento");
	mira(lee_estado(&m, &e) && e.intentos == 0 && e.nueva == 1, "el intento queda apuntado ANTES de saltar");
	Img colgada;
	copia_img(&colgada, &m);
	mira(confirma(&m, 1) && lee_estado(&m, &e) && e.estable == 1 && e.nueva == RAN_NINGUNA && !e.aviso,
	     "«actualiza confirma»: la B pasa a ser la estable");
	mira(eslabon(&m, &d, 0) && d.ranura == 1 && d.modo == MODO_NORMAL && !d.escribe,
	     "y luego arranca la B, normal");
	ok = guarda(&m, p10, t10, &ranura, t, sizeof t);
	mira(ok && ranura == 0, "la serie 10 va a la A (la que ya no es la estable)");
	mira(eslabon(&m, &d, 0) && d.ranura == 0 && d.modo == MODO_PRUEBA, "y se prueba la A (10)");
	free(m.d);

	/* sin confirmar (o colgada: el vigilante reinicia y es lo mismo) */
	mira(eslabon(&colgada, &d, 1) && d.ranura == 0 && d.modo == MODO_NORMAL && d.nuevo.aviso == AV_NUEVA_SIN_CONFIRMAR,
	     "la nueva se cuelga o no se confirma: al reiniciar, la A (8) y AVISO «sin confirmar»");
	u32 suc = d.nuevo.suceso;
	mira(lee_estado(&colgada, &e) && e.aviso == AV_NUEVA_SIN_CONFIRMAR && e.nueva == RAN_NINGUNA && e.estable == 0,
	     "el aviso queda en la tarjeta (el núcleo lo sabe por el eslabón)");
	mira(eslabon(&colgada, &d, 0) && d.ranura == 0 && d.nuevo.suceso == suc && !d.escribe,
	     "al siguiente arranque, la A otra vez, el mismo suceso (el vigía no lo repite) y sin escribir");
	free(colgada.d);

	/* la nueva estropeada en la tarjeta (un octeto de su imagen) */
	{
		FatDisco fd;
		Fat f;
		FatEntrada eb;
		u32 lba;
		disco_de(&fd, &sin_conf);
		if (fat_monta(&f, &fd) == 0 && fat_busca(&f, ranura_archivo[1], &eb) == 1 &&
		    fat_sector_de(&f, &eb, 100, &lba) == 0)
			sin_conf.d[(usize)lba * 512 + 77] ^= 0x10;
		mira(eslabon(&sin_conf, &d, 1) && d.ranura == 0 && d.nuevo.aviso == AV_NUEVA_ROTA,
		     "la nueva tiene un octeto mal: arranca la A (8) y AVISO «nueva estropeada»");
		/* y ahora la estable también: no queda ninguna */
		FatEntrada ea;
		if (fat_monta(&f, &fd) == 0 && fat_busca(&f, ranura_archivo[0], &ea) == 1 &&
		    fat_sector_de(&f, &ea, 3, &lba) == 0)
			sin_conf.d[(usize)lba * 512 + 5] ^= 0x01;
		mira(!eslabon(&sin_conf, &d, 1), "las dos estropeadas: el eslabón lo dice y no salta a nada");
	}
	free(sin_conf.d);

	/* la estable estropeada, la otra sana y conocida: arranca la otra */
	copia_img(&m, &base);
	guarda(&m, p9, t9, &ranura, t, sizeof t);
	eslabon(&m, &d, 0);
	confirma(&m, 1);			/* B (9) estable, A (8) la de antes */
	{
		FatDisco fd;
		Fat f;
		FatEntrada eb;
		u32 lba;
		disco_de(&fd, &m);
		if (fat_monta(&f, &fd) == 0 && fat_busca(&f, ranura_archivo[1], &eb) == 1 &&
		    fat_sector_de(&f, &eb, 0, &lba) == 0)
			m.d[(usize)lba * 512 + 300] ^= 0x80;
	}
	mira(eslabon(&m, &d, 1) && d.ranura == 0 && d.modo == MODO_OTRA && d.nuevo.aviso == AV_ESTABLE_ROTA,
	     "la estable (B) estropeada: arranca la A (la de antes) y AVISO «estable estropeada»");
	free(m.d);

	/* el estado perdido (las dos copias de ARRANQUE.EST mal) */
	copia_img(&m, &base);
	guarda(&m, p9, t9, &ranura, t, sizeof t);
	{
		FatDisco fd;
		Fat f;
		FatEntrada es;
		u32 l0, l1;
		disco_de(&fd, &m);
		if (fat_monta(&f, &fd) == 0 && fat_busca(&f, EST_ARCHIVO, &es) == 1 &&
		    fat_sector_de(&f, &es, 0, &l0) == 0 && fat_sector_de(&f, &es, 1, &l1) == 0) {
			m.d[(usize)l0 * 512 + 40] ^= 1;
			m.d[(usize)l1 * 512 + 41] ^= 1;
		}
	}
	mira(eslabon(&m, &d, 1) && d.ranura == 1 && d.modo == MODO_PRUEBA && d.nuevo.estable == 0 &&
	     d.nuevo.aviso == AV_ESTADO_PERDIDO,
	     "estado perdido con las dos sanas: la menor (A) queda estable y la mayor (B) se PRUEBA, con aviso");
	mira(eslabon(&m, &d, 0) && d.ranura == 0 && d.nuevo.aviso == AV_NUEVA_SIN_CONFIRMAR,
	     "y si la B no se confirma, vuelve la A");
	free(m.d);

	/* EL CORTE DE LUZ: en cada escritura de «guarda» (entera o a medias) */
	int cortes = 0, malos = 0;
	long total;
	{
		Img x;
		copia_img(&x, &base);
		guarda(&x, p9, t9, &ranura, t, sizeof t);
		total = x.escrituras;
		free(x.d);
	}
	for (int ras = 0; ras < 2; ras++)
		for (long c = 1; c <= total + 1; c++) {
			Img x;
			copia_img(&x, &base);
			x.corte = c;
			x.rasgada = ras;
			guarda(&x, p9, t9, &ranura, t, sizeof t);
			x.corte = 0;
			x.cortado = 0;
			cortes++;
			if (!arranca_algo(&x, 8, 9, t, sizeof t)) {
				if (malos++ < 5)
					printf("      corte en la escritura %ld%s: %s\n", c, ras ? " (a medias)" : "", t);
			} else {
				/* y se puede volver a guardar sobre lo que ha quedado */
				Img y;
				copia_img(&y, &x);
				if (!lee_estado(&y, &e) || e.nueva != 1) {
					if (!guarda(&y, p9, t9, &ranura, t, sizeof t) || !eslabon(&y, &d, 0) ||
					    d.ranura != 1 || d.modo != MODO_PRUEBA) {
						if (malos++ < 5)
							printf("      tras el corte %ld no se puede volver a guardar: %s\n", c, t);
					}
				}
				free(y.d);
			}
			free(x.d);
		}
	snprintf(q, sizeof q, "corte de luz en cada una de las %ld escrituras de «guarda» (enteras y a medias, %d casos): siempre arranca la 8 o la 9 EN PRUEBA, y se puede volver a guardar",
		 total, cortes);
	mira(malos == 0, q);

	/* el corte durante la escritura del eslabón (el intento) y de «confirma» */
	malos = 0;
	cortes = 0;
	for (int fase = 0; fase < 2; fase++)
		for (int ras = 0; ras < 2; ras++)
			for (long c = 1; c <= 4; c++) {
				Img x;
				copia_img(&x, &base);
				guarda(&x, p9, t9, &ranura, t, sizeof t);
				if (fase == 1)
					eslabon(&x, &d, 0);
				x.escrituras = 0;
				x.corte = c;
				x.rasgada = ras;
				if (fase == 0)
					eslabon(&x, &d, 0);
				else
					confirma(&x, 1);
				x.corte = 0;
				x.cortado = 0;
				cortes++;
				/* y otro arranque, y otro: nunca se queda sin nada ni en un bucle de pruebas */
				int bien = 1;
				for (int k = 0; k < 3 && bien; k++)
					bien = arranca_algo(&x, 8, 9, t, sizeof t);
				if (bien && eslabon(&x, &d, 0) && d.modo == MODO_PRUEBA)
					bien = 0, snprintf(t, sizeof t, "sigue probando la nueva tras 4 arranques");
				if (!bien && malos++ < 5)
					printf("      corte %s en la escritura %ld%s: %s\n", fase ? "en confirma" : "en el eslabón",
					       c, ras ? " (a medias)" : "", t);
				free(x.d);
			}
	snprintf(q, sizeof q, "corte de luz al apuntar el intento y al confirmar (%d casos): siempre arranca algo y nunca prueba la nueva sin fin",
		 cortes);
	mira(malos == 0, q);

	/* una tarjeta que no deja escribir: no se prueba la nueva */
	copia_img(&m, &base);
	guarda(&m, p9, t9, &ranura, t, sizeof t);
	m.corte = 1;
	mira(eslabon(&m, &d, 1) && d.ranura == 0 && d.modo == MODO_NORMAL && d.nuevo.aviso == AV_NO_SE_APUNTA,
	     "si no se puede apuntar el intento, no se prueba la nueva: la A (8) y AVISO");
	free(m.d);

	g1(&base, p9, t9, p10, t10);

	/* H4: ARRANQUE.EST tiene que medir JUSTO 1024 (si no, ni se mira) */
	copia_img(&m, &base);
	{
		FatDisco fd;
		Fat f;
		FatEntrada es;
		static u8 grande[1u << 20];
		disco_de(&fd, &m);
		int k = fat_monta(&f, &fd) == 0 && fat_busca(&f, EST_ARCHIVO, &es) == 1 &&
			fat_lee(&f, &es, 0, grande, EST_LARGO) == (int)EST_LARGO &&
			fat_escribe(&f, EST_ARCHIVO, grande, sizeof grande, 1) == 0;	/* los 1024 buenos + ceros */
		mira(k && !lee_estado(&m, &e) && !guarda(&m, p9, t9, &ranura, t, sizeof t),
		     "H4: un ARRANQUE.EST de 1 MiB (con los 1024 primeros buenos) no vale: ni se lee ni se guarda nada");
	}
	free(m.d);

	/* (c) */
	snprintf(q, sizeof q, "(c) tras TODAS las baterías de cortes, lo que no es de Hispa (%d archivos: kernel8.img, config.txt, cmdline.txt, start.elf, fixup.dat, bootcode.bin, .dtb) no ha cambiado ni un octeto en ningún caso (%ld comprobaciones)",
		 n_into, into_vistos);
	mira(n_into >= 7 && into_malos == 0, q);

	/* una tarjeta sin el arranque con dos copias: guarda se niega */
	free(base.d);
	free(p9);
	free(p10);
	free(antes_a);
	free(bufer_esl);
	return 0;
}

static int o_puras(void)
{
	printf("== Estado y bloque del eslabón (ranuras.c) ==\n");
	Estado e, x;
	u8 b[512], c[512];
	int copia;
	memset(&e, 0, sizeof e);
	e.secuencia = 7; e.estable = 1; e.nueva = 0; e.intentos = 1; e.aviso = AV_NUEVA_ROTA;
	e.aviso_serie = 12; e.suceso = 3; e.r[0].serie = 12; e.r[1].serie = 11; e.r[1].tam = 200000;
	memset(e.r[0].sha, 0x5A, 64);
	estado_escribe(b, &e);
	mira(estado_lee(b, &x) && x.secuencia == 7 && x.estable == 1 && x.nueva == 0 && x.intentos == 1 &&
	     x.aviso == AV_NUEVA_ROTA && x.suceso == 3 && x.r[1].tam == 200000 && x.r[0].sha[63] == 0x5A,
	     "el estado se escribe y se lee igual");
	int malos = 0;
	for (int i = 0; i < 512; i++)
		for (int k = 0; k < 8; k++) {
			memcpy(c, b, 512);
			c[i] ^= (u8)(1 << k);
			if (estado_lee(c, &x))
				malos++;
		}
	mira(malos == 0, "cualquier bit cambiado del estado (4096 casos): no vale");
	e.intentos = 9;
	estado_escribe(c, &e);
	mira(!estado_lee(c, &x), "intentos absurdos (9): no vale");
	e.intentos = 1; e.estable = 5;
	estado_escribe(c, &e);
	mira(!estado_lee(c, &x), "una ranura que no existe (5): no vale");
	e.estable = 1; e.secuencia = 8;
	estado_escribe(c, &e);
	mira(estado_elige(b, c, &x, &copia) && copia == 1 && x.secuencia == 8, "de dos copias buenas, la de secuencia mayor");
	c[100] ^= 1;
	mira(estado_elige(b, c, &x, &copia) && copia == 0 && x.secuencia == 7, "si la mayor está mal, la otra");
	b[3] ^= 1;
	mira(!estado_elige(b, c, &x, &copia), "las dos mal: ninguna");
	e.secuencia = 0xFFFFFFFFu;
	estado_escribe(b, &e);
	e.secuencia = 0;
	estado_escribe(c, &e);
	mira(estado_elige(b, c, &x, &copia) && copia == 1, "la secuencia da la vuelta (0xFFFFFFFF -> 0): gana la 0");

	EslBloque l, m;
	u8 eb[ESL_LARGO];
	memset(&l, 0, sizeof l);
	l.ranura = 1; l.modo = MODO_PRUEBA; l.aviso = AV_NADA; l.suceso = 4; l.serie[0] = 8; l.serie[1] = 9;
	l.vale[0] = 1; l.vale[1] = 1; l.dtb = 0x2EFF0000; l.eslabon_version = 1;
	esl_escribe(eb, &l);
	mira(esl_lee(eb, &m) && m.ranura == 1 && m.modo == MODO_PRUEBA && m.serie[1] == 9 && m.dtb == 0x2EFF0000,
	     "el bloque del eslabón se escribe y se lee igual");
	malos = 0;
	for (int i = 0; i < (int)ESL_LARGO; i++) {
		eb[i] ^= 0x04;
		if (esl_lee(eb, &m))
			malos++;
		eb[i] ^= 0x04;
	}
	mira(malos == 0, "cualquier octeto cambiado del bloque: no vale");

	u32 tam;
	u8 *p = paquete(9, 5000, &tam);
	RanuraInfo inf;
	mira(!ranura_paquete_vale(p, tam, &inf) && inf.serie == 9, "un paquete sano vale (sin firma: el eslabón no la mira)");
	mira(ranura_paquete_vale(p, tam - 1, &inf) != 0, "un octeto de menos: no vale");
	p[PAQ_CABECERA + 3000] ^= 1;
	mira(ranura_paquete_vale(p, tam, &inf) != 0, "un octeto de la imagen cambiado: no vale (SHA-512)");
	p[PAQ_CABECERA + 3000] ^= 1;
	p[PAQ_CABECERA + SELLO_DESPLAZAMIENTO + 10] = 2;
	mira(ranura_paquete_vale(p, tam, &inf) != 0, "otro protocolo de traspaso: no vale");
	free(p);
	return 0;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, 0, _IOLBF, 0);
	int r = 1;
	if (argc >= 2 && !strcmp(argv[1], "puras"))
		r = o_puras();
	else if (argc >= 3 && !strcmp(argv[1], "lista"))
		return o_lista(argv[2]);
	else if (argc >= 5 && !strcmp(argv[1], "lee"))
		return o_lee(argv[2], argv[3], argv[4]);
	else if (argc >= 5 && !strcmp(argv[1], "escribe"))
		return o_escribe(argv[2], argv[3], argv[4], argc >= 6);
	else if (argc >= 6 && !strcmp(argv[1], "corta"))
		return o_corta(argv[2], argv[3], argv[4], strtol(argv[5], 0, 10));
	else if (argc >= 4 && !strcmp(argv[1], "borra"))
		return o_borra(argv[2], argv[3]);
	else if (argc >= 3 && !strcmp(argv[1], "hostil"))
		return o_hostil(argv[2]);
	else if (argc >= 3 && !strcmp(argv[1], "prepara"))
		return o_prepara(argv[2]);
	else if (argc >= 3 && !strcmp(argv[1], "copias"))
		r = o_copias(argv[2]);
	else if (argc >= 4 && !strcmp(argv[1], "paso"))
		return o_paso(argv[2], argv[3], argc >= 5 ? argv[4] : 0);
	else {
		fprintf(stderr, "uso: pruebas_tarjeta puras|lista|lee|escribe|corta|borra|hostil|prepara|copias ...\n");
		return 2;
	}
	printf("%d bien, %d mal\n", bien_n, mal_n);
	return r || mal_n;
}
