/* puente.c - el Reproductor de Hispa-64: lo de puente.h con el motor de
 * Hispa-Pentium (castel/nucleo32/reproductor: lista.c, motor.c, decod.c,
 * dsp.c, etiquetas.c), tal cual; más lo común de la radio, los podcasts y el
 * vídeo (la salida que no es del motor) y los ajustes guardados
 * ($HOME/.config/reproductor/ajustes.txt y la lista de la última vez,
 * lista.m3u8).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "rp_interno.h"
#include "red.h"

motor M;
lista L;
int fuente;
char error_rp[160];
static char carpeta[MAX_RUTA];
static int eq_elegido = -1;
static int iniciado;

const char *carpeta_rp(void)
{
	if (!carpeta[0])
		so_carpeta_propia(carpeta, sizeof carpeta);
	return carpeta;
}

const char *rpx_carpeta(void) { return carpeta_rp(); }

void error_pon(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	vsnprintf(error_rp, sizeof error_rp, f, a);
	va_end(a);
	reg("%s", error_rp);
}

const char *rpx_error(void)
{
	if (error_rp[0])
		return error_rp;
	return M.error;
}

static int ext_es(const char *ruta, const char *const *lista_)
{
	const char *e = dec_ext_de(ruta);
	int i;

	for (i = 0; lista_[i]; i++)
		if (igual_sin_caja(e, lista_[i]))
			return 1;
	return 0;
}

int rpx_es_video(const char *ruta)
{
	static const char *const v[] = { "MPG", "MPEG", "M1V", "VCD", "MPE", "DAT", NULL };

	return ext_es(ruta, v);
}

int rpx_es_sonido(const char *ruta)
{
	static const char *const l[] = { "M3U", "M3U8", "PLS", "CUE", NULL };

	return dec_ext_vale(ruta) || ext_es(ruta, l);
}

/* ---- los ajustes ---- */
static void ruta_en(char *d, int cabe, const char *nombre)
{
	fmt(d, cabe, "%s%s", carpeta_rp(), nombre);
}

static void lee_ajustes(void)
{
	char r[MAX_RUTA], *t, *p;
	u32 n;

	ruta_en(r, sizeof r, "ajustes.txt");
	t = (char *)so_lee_todo(r, &n, 65536);
	if (!t)
		return;
	for (p = t; p && *p; ) {
		char *fin = strchr(p, '\n');

		if (fin)
			*fin = 0;
		if (!strncmp(p, "volumen=", 8))
			M.volumen = a_entero(p + 8);
		else if (!strncmp(p, "aleatorio=", 10))
			L.aleatorio = a_entero(p + 10) != 0;
		else if (!strncmp(p, "repetir=", 8))
			L.repetir = a_entero(p + 8);
		else if (!strncmp(p, "eq=", 3))
			eq_elegido = a_entero(p + 3) - 1;
		p = fin ? fin + 1 : NULL;
	}
	so_suelta(t);
	if (M.volumen < 0 || M.volumen > 100)
		M.volumen = 80;
	if (L.repetir < 0 || L.repetir > 2)
		L.repetir = 0;
}

static void guarda_ajustes(void)
{
	char r[MAX_RUTA], r2[MAX_RUTA + 8], t[200];
	so_archivo *a;

	ruta_en(r, sizeof r, "ajustes.txt");
	fmt(r2, sizeof r2, "%s.nuevo", r);
	a = so_crea(r2);
	if (!a)
		return;
	fmt(t, sizeof t, "volumen=%d\naleatorio=%d\nrepetir=%d\neq=%d\n", M.volumen, L.aleatorio, L.repetir, eq_elegido + 1);
	so_escribe(a, t, (u32)strlen(t));
	so_cierra(a);
	rename(r2, r);
}

int rpx_inicia(int con_lista)
{
	char r[MAX_RUTA];

	if (iniciado)
		return 0;
	lista_nueva(&L);
	if (motor_prepara(&M, &L))
		return -1;
	lee_ajustes();
	motor_volumen(&M, M.volumen);
	if (eq_elegido >= 0)
		rpx_eq_pon(eq_elegido);
	if (con_lista) {
		ruta_en(r, sizeof r, "lista.m3u8");
		if (so_existe(r, NULL))
			lista_lee(&L, r);
	}
	radio_lee_emisoras();
	pod_lee();
	iniciado = 1;
	return 0;
}

void rpx_cierra(void)
{
	char r[MAX_RUTA];

	if (!iniciado)
		return;
	radio_para();
	rpx_video_para();
	ruta_en(r, sizeof r, "lista.m3u8");
	if (L.n)
		lista_guarda(&L, r);
	else
		so_borra(r);
	guarda_ajustes();
	motor_cierra(&M);
	iniciado = 0;
}

/* ---- la salida de lo que no es el motor ---- */
static i16 *pend;
static int n_pend, cabe_pend;

void motor_suelta_tarjeta(void)
{
	if (M.estado != M_PARADO)
		motor_para(&M);
	salida_vacia();
}

static void empuja(void)
{
	u32 k;

	if (!n_pend)
		return;
	k = so_sonido_da(pend, (u32)n_pend);
	if (k > (u32)n_pend)
		k = (u32)n_pend;
	memmove(pend, pend + 2 * k, (size_t)(n_pend - (int)k) * 4);
	n_pend -= (int)k;
	M.salida += k;
}

void salida_da(const float *s, int n)
{
	int i;

	if (n_pend + n > cabe_pend) {
		int c = (n_pend + n) * 2 + 4096;
		i16 *p = so_repide(pend, (size_t)c * 4);

		if (!p)
			return;
		pend = p;
		cabe_pend = c;
	}
	for (i = 0; i < 2 * n; i++) {
		float v = s[i] * 32767.0f;

		pend[2 * n_pend + i] = (i16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
	}
	n_pend += n;
	so_sonido_pausa(0);
	empuja();
}

int salida_ms(void)
{
	empuja();
	return (int)((u64)(so_sonido_en_cola() + (u32)n_pend) * 1000 / M.hz);
}

int salida_pendiente(void) { return n_pend; }

void salida_vacia(void)
{
	n_pend = 0;
	if (!M.sin_tarjeta)
		so_sonido_vacia();
}

/* ---- el ciclo ---- */
static int ver_bib, ver_pod;

int rpx_ciclo(int presupuesto)
{
	u32 t0 = so_ms();
	int c = 0, cambios = L.cambios, oida = M.cambio;

	if (fuente == RPX_F_LISTA || fuente == RPX_F_NADA)
		motor_ciclo(&M, (u32)presupuesto);
	if (M.estado != M_PARADO && fuente != RPX_F_LISTA) {
		radio_para();
		rpx_video_para();
		fuente = RPX_F_LISTA;
	}
	c |= radio_ciclo((u32)presupuesto);
	c |= video_ciclo((u32)presupuesto);
	c |= desc_paso();
	c |= pod_ciclo();
	if (lista_paso(&L))
		c = 1;
	if (so_ms() - t0 < (u32)presupuesto)
		c |= bib_ciclo((u32)presupuesto - (so_ms() - t0));
	if (ver_bib != rpx_bib_cambios() || ver_pod != rpx_pod_cambios())
		c = 1;
	ver_bib = rpx_bib_cambios();
	ver_pod = rpx_pod_cambios();
	return c || cambios != L.cambios || oida != M.cambio;
}

/* ---- la lista ---- */
int rpx_anade(const char *ruta)
{
	int c = 0, n = L.n;

	if (!so_existe(ruta, &c))
		return -1;
	if (c) {
		lista_anade_carpeta(&L, ruta);
		while (lista_paso(&L))
			;
	} else if (lista_anade_archivo(&L, ruta) < 0 && L.n == n)
		return -1;
	return L.n - n;
}

int rpx_n(void) { return L.n; }

void rpx_nombre(int i, char *d, int cabe)
{
	if (i < 0 || i >= L.n) {
		d[0] = 0;
		return;
	}
	lista_nombre(&L.c[i], d, cabe);
}

void rpx_cancion(int i, char *t, int ct, char *a, int ca, uint32_t *s, int *f)
{
	cancion *c;

	if (i < 0 || i >= L.n)
		return;
	c = &L.c[i];
	if (!c->leida) {
		/* (sus etiquetas, al ir a enseñarla) */
		etiquetas e;

		memset(&e, 0, sizeof e);
		if (!c->o.lector && etiquetas_lee(c->o.ruta, &e, 0) == 0) {
			if (e.titulo[0])
				copia(c->titulo, sizeof c->titulo, e.titulo);
			copia(c->artista, sizeof c->artista, e.artista);
			copia(c->album, sizeof c->album, e.album);
		}
		etiquetas_suelta(&e);
		if (!c->duracion && !c->o.lector)
			c->duracion = duracion_rapida(&c->o);
		c->leida = 1;
	}
	if (t)
		copia(t, ct, c->titulo[0] ? c->titulo : base_de(c->o.ruta));
	if (a)
		copia(a, ca, c->artista);
	if (s)
		*s = c->duracion;
	if (f)
		*f = c->fallo;
}

int rpx_actual(void) { return fuente == RPX_F_LISTA || fuente == RPX_F_NADA ? (M.estado != M_PARADO ? M.oida : L.actual) : -1; }

void rpx_quita(int i)
{
	if (i < 0 || i >= L.n)
		return;
	if (i == M.oida && M.estado != M_PARADO)
		motor_para(&M);
	lista_quita(&L, i);
	motor_reordena(&M);
}

void rpx_vacia(void)
{
	motor_para(&M);
	lista_vacia(&L);
	M.oida = -1;
}

void rpx_mueve(int de, int a)
{
	lista_mueve(&L, de, a);
	motor_reordena(&M);
}

int rpx_guarda_lista(const char *ruta) { return lista_guarda(&L, ruta); }
int rpx_cambios(void) { return L.cambios; }
uint32_t rpx_duracion_lista(int *s) { return lista_duracion(&L, s); }

/* ---- tocar ---- */
static void deja_lo_demas(void)
{
	radio_para();
	rpx_video_para();
	fuente = RPX_F_LISTA;
	error_rp[0] = 0;
}

void rpx_toca(int i)
{
	if (i < 0 || i >= L.n)
		return;
	deja_lo_demas();
	motor_toca(&M, i);
}

void rpx_pausa(void)
{
	if (fuente == RPX_F_RADIO || fuente == RPX_F_PODCAST) {
		if (radio_sonando())
			radio_pausa(-1);
		return;
	}
	if (fuente == RPX_F_VIDEO) {
		video_pausa(!video_en_pausa());
		return;
	}
	deja_lo_demas();
	motor_pausa(&M);
}

void rpx_para(void)
{
	radio_para();
	rpx_video_para();
	motor_para(&M);
	fuente = RPX_F_NADA;
}

void rpx_siguiente(void) { if (fuente == RPX_F_LISTA || fuente == RPX_F_NADA) { deja_lo_demas(); motor_siguiente(&M); } }
void rpx_anterior(void) { if (fuente == RPX_F_LISTA || fuente == RPX_F_NADA) { deja_lo_demas(); motor_anterior(&M); } }

void rpx_busca_ms(uint32_t ms)
{
	if (fuente == RPX_F_VIDEO)
		rpx_video_busca_ms(ms);
	else if (fuente == RPX_F_LISTA)
		motor_busca_ms(&M, ms);
}

void rpx_volumen(int v)
{
	motor_volumen(&M, v < 0 ? 0 : v > 100 ? 100 : v);
}

int rpx_volumen_de(void) { return M.volumen; }

int rpx_estado(void)
{
	if (fuente == RPX_F_RADIO || fuente == RPX_F_PODCAST) {
		int e = rpx_radio_estado(NULL, 0);

		if (e == RPX_R_NADA || e == RPX_R_ERROR)
			return RPX_PARADO;
		return radio_sonando() == 2 ? RPX_PAUSA : RPX_SONANDO;
	}
	if (fuente == RPX_F_VIDEO)
		return rpx_video_hay() ? (video_en_pausa() ? RPX_PAUSA : RPX_SONANDO) : RPX_PARADO;
	return M.estado == M_SONANDO ? RPX_SONANDO : M.estado == M_PAUSA ? RPX_PAUSA : RPX_PARADO;
}

uint32_t rpx_pos_ms(void)
{
	if (fuente == RPX_F_VIDEO)
		return rpx_video_pos_ms();
	if (fuente != RPX_F_LISTA)
		return 0;
	return motor_pos_ms(&M);
}

uint32_t rpx_total_ms(void)
{
	if (fuente == RPX_F_VIDEO)
		return rpx_video_total_ms();
	if (fuente != RPX_F_LISTA)
		return 0;
	return motor_total_ms(&M);
}

void rpx_aleatorio(int si)
{
	L.aleatorio = si != 0;
	if (si)
		lista_baraja(&L);
	L.cambios++;
}

int rpx_aleatorio_de(void) { return L.aleatorio; }
void rpx_repetir(int c) { L.repetir = c < 0 || c > 2 ? 0 : c; L.cambios++; }
int rpx_repetir_de(void) { return L.repetir; }
int rpx_cola_ms(void) { return fuente == RPX_F_LISTA ? motor_cola_ms(&M) : salida_ms(); }
int rpx_sin_tarjeta(void) { return M.sin_tarjeta; }
uint64_t rpx_tramas_dadas(void) { return M.salida; }

int rpx_info_de(rpx_info *i)
{
	voz *v;
	cancion *c;

	memset(i, 0, sizeof *i);
	i->cancion = -1;
	i->fuente = fuente;
	if (fuente == RPX_F_RADIO || fuente == RPX_F_PODCAST) {
		radio_info(i);
		return rpx_radio_estado(NULL, 0) != RPX_R_NADA;
	}
	if (fuente == RPX_F_VIDEO) {
		video_info(i);
		return rpx_video_hay();
	}
	if (M.estado == M_PARADO || M.oida < 0 || M.oida >= L.n)
		return 0;
	c = &L.c[M.oida];
	v = motor_voz_oida(&M);
	i->cancion = M.oida;
	i->fuente = RPX_F_LISTA;
	copia(i->titulo, sizeof i->titulo, c->titulo[0] ? c->titulo : base_de(c->o.ruta));
	copia(i->artista, sizeof i->artista, c->artista);
	copia(i->album, sizeof i->album, c->album);
	if (v) {
		if (v->et.titulo[0])
			copia(i->titulo, sizeof i->titulo, v->et.titulo);
		if (v->et.artista[0])
			copia(i->artista, sizeof i->artista, v->et.artista);
		if (v->et.album[0])
			copia(i->album, sizeof i->album, v->et.album);
		copia(i->formato, sizeof i->formato, v->d.nombre_formato);
		i->hz = v->d.hz;
		i->kbps = v->d.kbps;
		i->canales = v->d.canales;
		i->bits = v->d.bits;
	}
	return 1;
}

/* ---- la carátula de lo que suena ---- */
static u8 *car;
static u32 car_n;
static int car_version, car_de = -2, car_cambio = -1;
static char car_ruta[MAX_RUTA];
u8 *caratula_externa(const char *carpeta_, u32 *n);	/* (bib.c) FOLDER.JPG, COVER.JPG... */

const uint8_t *rpx_caratula(uint32_t *n, int *version)
{
	if (fuente == RPX_F_LISTA && M.estado != M_PARADO && M.oida >= 0 && M.oida < L.n) {
		cancion *c = &L.c[M.oida];

		if (car_de != M.oida || car_cambio != M.cambio || strcmp(car_ruta, c->o.ruta)) {
			etiquetas e;

			if (strcmp(car_ruta, c->o.ruta)) {
				so_suelta(car);
				car = NULL;
				car_n = 0;
				memset(&e, 0, sizeof e);
				if (!c->o.lector && etiquetas_lee(c->o.ruta, &e, 1) == 0 && e.caratula) {
					car = e.caratula;
					car_n = e.caratula_largo;
					e.caratula = NULL;
				}
				etiquetas_suelta(&e);
				if (!car && !c->o.lector) {
					char d[MAX_RUTA];

					carpeta_de(c->o.ruta, d, sizeof d);
					car = caratula_externa(d, &car_n);
				}
				copia(car_ruta, sizeof car_ruta, c->o.ruta);
				car_version++;
			}
			car_de = M.oida;
			car_cambio = M.cambio;
		}
	} else if (car_de != -1) {
		so_suelta(car);
		car = NULL;
		car_n = 0;
		car_ruta[0] = 0;
		car_de = -1;
		car_version++;
	}
	if (version)
		*version = car_version;
	*n = car_n;
	return car;
}

void rpx_espectro(float *b)
{
	static float mono[FFT_N], mag[FFT_N / 2];
	int i, k;

	memset(b, 0, 32 * sizeof(float));
	if (rpx_estado() != RPX_SONANDO || fuente != RPX_F_LISTA)
		return;
	motor_lo_oido(&M, mono, FFT_N);
	espectro(mono, mag);
	/* 32 bandas de las 256 magnitudes, más anchas arriba (casi por octavas) */
	for (i = 0, k = 1; i < 32; i++) {
		int hasta = 1 + (int)(255.0f * (float)(i + 1) * (float)(i + 1) / 1024.0f), j;
		float m = 0;

		if (hasta <= k)
			hasta = k + 1;
		for (j = k; j < hasta && j < 256; j++)
			if (mag[j] > m)
				m = mag[j];
		b[i] = m > 1 ? 1 : m;
		k = hasta;
	}
}

/* ---- el ecualizador ---- */
int rpx_eq_n(void) { return n_preajustes; }
const char *rpx_eq_nombre(int i) { return i >= 0 && i < n_preajustes ? preajustes[i].nombre : "Apagado"; }

void rpx_eq_pon(int i)
{
	int b;

	if (i < 0 || i >= n_preajustes) {
		M.eq.activo = 0;
		eq_elegido = -1;
		eq_cambia(&M.eq);
		return;
	}
	M.eq.activo = 1;
	M.eq.preamp = preajustes[i].v[0] * 10;
	for (b = 0; b < BANDAS; b++)
		M.eq.banda[b] = preajustes[i].v[b + 1] * 10;
	eq_cambia(&M.eq);
	eq_elegido = i;
}

int rpx_eq_de(void) { return eq_elegido; }

/* ---- el CD ---- */
int rpx_cd_lectores(char *letras, int cabe) { return so_lectores_cd(letras, cabe); }

int rpx_cd_anade(char letra)
{
	so_toc t;

	if (so_cd_toc(letra, &t) || !t.pistas) {
		error_pon("No hay un CD de música en %c:", letra);
		return -1;
	}
	return lista_anade_cd(&L, letra, &t);
}
