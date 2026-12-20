/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/termo/lectura.c - el Termómetro 64: la prueba de
 * lectura de los discos (lectura.h). Solo lee. */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include "lectura.h"
#include "sensores.h"

le_estado LE;

#define LLAMADA_DISCOS 602	/* Partes64: 1 INFO, 6 LEE (nombre, lba, n, v) */
#define MB 1048576u
#define ATASCO_US 500000u	/* una lectura de más de medio segundo: un atasco */
#define ATASCOS_US 10000000ull	/* (GT80) con el MAL ya dado, lo que se aguanta entre todos los atascos */
#define PAUSA_MAX_S (40 * 60)	/* lo que se espera, como mucho, a la prueba de esfuerzo */
#define N_LAT 8192

static pthread_mutex_t cerrojo = PTHREAD_MUTEX_INITIALIZER;
static struct {
	int hay, clase, k;
	struct di_lectura l;
} medido[TM_DISCOS];
static struct {
	int clase, k;
	uint64_t sectores;
	unsigned sector;
	char nombre[64];
} cola[TM_DISCOS];
static int n_cola;
static pthread_t hilo;
static int hilo_vivo;
static atomic_int parar, pausa;
static le_lector lector;
static void *lector_ctx;
static unsigned char *bufer;		/* LE_OCTETOS */
static unsigned lat[N_LAT];		/* lo que tarda cada lectura (us) */
/* el reloj de la prueba: el de verdad, más lo que los lectores de mentira
 * dicen que han tardado de más */
static uint64_t adelanto;
static uint64_t us_atascos;		/* (GT80) lo que suman los atascos del disco que se prueba */

static uint64_t de_verdad(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000000ull + (uint64_t)t.tv_nsec / 1000u;
}

static uint64_t ahora(void)
{
	return de_verdad() + adelanto;
}

static void di(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void di(const char *f, ...)
{
	char t[sizeof LE.estado];
	va_list a;

	memset(t, 0, sizeof t);
	va_start(a, f);
	vsnprintf(t, sizeof t, f, a);
	va_end(a);
	pthread_mutex_lock(&cerrojo);
	memcpy(LE.estado, t, sizeof t);
	pthread_mutex_unlock(&cerrojo);
}

/* ---- los lectores ---- */
static int lector_602(void *ctx, int clase, int k, uint64_t lba, unsigned n, unsigned char *d, uint64_t *us_falso)
{
	char nombre[16];

	memset(nombre, 0, sizeof nombre);
	snprintf(nombre, sizeof nombre, "%s%d", clase == 1 ? "sata" : "nvme", k);
	return syscall(LLAMADA_DISCOS, 6L, (long)nombre, (long)lba, (long)n, (long)d) == (long)n ? 0 : -1;
}

int le_lector_simula(void *ctx, int clase, int k, uint64_t lba, unsigned n, unsigned char *d, uint64_t *us_falso)
{
	static unsigned veces;

	/* (que se vea avanzar: un segundo largo entre todas; no en cada una, que
	 * el sueño más corto de Hispa-64 es un tic) */
	if (++veces % 64 == 0)
		usleep(8000);
	*us_falso = 150 + (uint64_t)(lba % 61);	/* (unos 350 MB/s) */
	return 0;
}

void le_pon_lector(le_lector f, void *ctx)
{
	lector = f;
	lector_ctx = ctx;
}

int le_puede(const char **porque)
{
	if (porque)
		*porque = NULL;
	if (lector)
		return 1;
	if (syscall(LLAMADA_DISCOS, 1L, 0L, 0L, 0L, 0L) < 0 && errno == ENOSYS) {
		if (porque)
			*porque = "Este sistema no deja leer los discos enteros (no es Hispa-64).";
		return 0;
	}
	if (geteuid() != 0) {
		if (porque)
			*porque = "Leer los discos enteros solo se le deja al administrador.";
		return 0;
	}
	return 1;
}

/* ---- una lectura ---- */
/* n sectores desde lba: lo que tarda (us); si va mal, otra vez (un
 * reintento); *err: 1 si ni así */
static unsigned lee_una(int clase, int k, uint64_t lba, unsigned n, unsigned sector, struct di_lectura *l, int *err)
{
	le_lector f = lector ? lector : lector_602;
	uint64_t us = 0;
	int vez, r = -1;

	*err = 0;
	l->lecturas++;
	for (vez = 0; vez < 2; vez++) {
		uint64_t t0 = de_verdad(), falso = 0, t;

		r = f(lector_ctx, clase, k, lba, n, bufer, &falso);
		t = de_verdad() - t0;
		if (falso) {
			if (falso > t)
				adelanto += falso - t;
			t = falso;
		}
		us += t;
		if (r == 0)
			break;
	}
	if (r == 0 && vez == 1)
		l->reintentos++;
	if (r != 0) {
		if (l->errores < 4)
			l->err_mb[l->errores] = (unsigned)(lba * sector / MB);
		l->errores++;
		*err = 1;
	}
	if (us > ATASCO_US) {
		l->lentas++;
		us_atascos += us;
	}
	return us > 0xFFFFFFFFull ? 0xFFFFFFFFu : (unsigned)us;
}

/* (GT80) el tope, tras cada lectura: 2, el disco se atasca y ya es MAL; 1,
 * se acabó el tiempo; y si se ha pedido parar, fuera sin más. (Una lectura
 * ya pedida no se corta desde aquí: su tope es el del controlador del núcleo.) */
static int corta_ya(struct di_lectura *l, uint64_t t_tope)
{
	if (atomic_load(&parar))
		return 1;
	if ((l->lentas >= 3 || l->errores) && us_atascos >= ATASCOS_US) {
		l->cortada = 2;
		return 1;
	}
	if (ahora() > t_tope) {
		l->cortada = 1;
		return 1;
	}
	return 0;
}

/* con la prueba de esfuerzo en marcha, la lectura espera a que acabe: así
 * ni la carga ni lo medido salen falseados. Da lo esperado (us) */
static uint64_t espera_carga(struct di_lectura *l)
{
	uint64_t t0 = ahora();
	int dicho = 0;

	while (atomic_load(&pausa) && !atomic_load(&parar)) {
		if (!dicho) {
			di("En pausa mientras dura la prueba de esfuerzo (para no falsear ni la una ni la otra)…");
			dicho = 1;
		}
		l->con_carga = 1;
		if (ahora() - t0 > (uint64_t)PAUSA_MAX_S * 1000000ull)
			break;
		usleep(100000);
	}
	return ahora() - t0;
}

/* un megaocteto (16 lecturas de 64 K) desde el MB «mb»: 1 si hay que dejar el disco */
static int lee_mb(int clase, int k, uint64_t mb, unsigned sector, struct di_lectura *l, uint64_t t_tope, unsigned *nl)
{
	unsigned por = LE_OCTETOS / sector, j;
	uint64_t lba = mb * (MB / sector);
	int err;

	for (j = 0; j < MB / LE_OCTETOS; j++) {
		lat[*nl < N_LAT ? *nl : N_LAT - 1] = lee_una(clase, k, lba + (uint64_t)j * por, por, sector, l, &err);
		(*nl)++;
		if (corta_ya(l, t_tope))
			return 1;
		if (err)
			break;	/* (el resto del MB, no: que no se quede atascado en lo malo) */
	}
	return 0;
}

static void mide(int clase, int k, uint64_t sectores, unsigned sector, int tope_s, struct di_lectura *l, int num)
{
	uint64_t total_mb, t0, c0, t_tope, pausado = 0, plazo = (uint64_t)tope_s * 1000000ull;
	unsigned trozos, seg, i, nl = 0;
	int fuera = 0;

	memset(l, 0, sizeof *l);
	us_atascos = 0;
	if (sector < 512 || sector > LE_OCTETOS || (sector & (sector - 1)) || !bufer)
		return;
	total_mb = sectores / (MB / sector);
	if (total_mb < 2)
		return;		/* (demasiado pequeño para decir nada) */
	l->hecha = 1;
	/* 1. a saltos: 256 trozos de 1 MB repartidos de punta a punta */
	trozos = total_mb < 256 ? (unsigned)total_mb : 256;
	t0 = ahora();
	t_tope = t0 + plazo;
	c0 = t0;
	for (i = 0; i < trozos; i++) {
		if (lee_mb(clase, k, (total_mb - 1) * i / (trozos - 1), sector, l, t_tope, &nl)) {
			fuera = 1;
			break;
		}
		l->mb_saltos++;
		if (i % 8 == 7) {
			uint64_t e = espera_carga(l);

			t_tope += e;
			pausado += e;
			c0 += e;	/* (lo esperado no cuenta en los MB/s) */
		}
		/* (a saltos, como mucho dos tercios del tiempo: lo demás, para leer seguido) */
		if (ahora() - t0 - pausado > plazo * 2 / 3) {
			l->cortada = 1;
			break;
		}
		if (i % 32 == 31)
			di("Disco %d de %d: leyendo a saltos, %u de %u MB…", num, LE.discos, i + 1, trozos);
	}
	l->us_saltos = (unsigned)(ahora() - c0 > 0xFFFFFFFFull ? 0xFFFFFFFFull : ahora() - c0);
	/* 2. seguido: 256 MB (o lo que haya) desde el principio */
	seg = total_mb < 256 ? (unsigned)total_mb : 256;
	c0 = ahora();
	for (i = 0; i < seg && !fuera && ahora() <= t_tope; i++) {
		if (lee_mb(clase, k, i, sector, l, t_tope, &nl))
			break;
		l->mb_seguido++;
		if (i % 8 == 7) {
			uint64_t e = espera_carga(l);

			t_tope += e;
			c0 += e;
		}
		if (ahora() > t_tope && !l->cortada)
			l->cortada = 1;
		if (i % 64 == 63)
			di("Disco %d de %d: leyendo seguido, %u de %u MB…", num, LE.discos, i + 1, seg);
	}
	l->us_seguido = (unsigned)(ahora() - c0 > 0xFFFFFFFFull ? 0xFFFFFFFFull : ahora() - c0);
	di_lectura_cuenta(l, lat, (int)(nl < N_LAT ? nl : N_LAT));
}

static int prepara(void)
{
	if (!bufer && posix_memalign((void **)&bufer, 4096, LE_OCTETOS))
		bufer = NULL;
	return bufer != NULL;
}

void le_mide(int clase, int k, uint64_t sectores, unsigned sector, int tope_s, struct di_lectura *l)
{
	memset(l, 0, sizeof *l);
	if (!prepara())
		return;
	adelanto = 0;
	if (!LE.discos)
		LE.discos = 1;
	mide(clase, k, sectores, sector, tope_s, l, 1);
}

static void guarda(int clase, int k, const struct di_lectura *l)
{
	int i, libre = -1;

	pthread_mutex_lock(&cerrojo);
	for (i = 0; i < TM_DISCOS; i++) {
		if (medido[i].hay && medido[i].clase == clase && medido[i].k == k)
			break;
		if (!medido[i].hay && libre < 0)
			libre = i;
	}
	if (i == TM_DISCOS)
		i = libre;
	if (i >= 0) {
		medido[i].hay = 1;
		medido[i].clase = clase;
		medido[i].k = k;
		medido[i].l = *l;
	}
	pthread_mutex_unlock(&cerrojo);
}

int le_resultado(int clase, int k, struct di_lectura *l)
{
	int i, hay = 0;

	pthread_mutex_lock(&cerrojo);
	for (i = 0; i < TM_DISCOS; i++)
		if (medido[i].hay && medido[i].clase == clase && medido[i].k == k) {
			*l = medido[i].l;
			hay = 1;
		}
	pthread_mutex_unlock(&cerrojo);
	return hay;
}

void le_olvida(void)
{
	pthread_mutex_lock(&cerrojo);
	memset(medido, 0, sizeof medido);
	pthread_mutex_unlock(&cerrojo);
}

static void *hilo_lee(void *a)
{
	int i, hechos = 0, malos = 0;

	for (i = 0; i < n_cola && !atomic_load(&parar); i++) {
		struct di_lectura l;

		LE.disco = i + 1;
		di("Disco %d de %d (%s): empieza…", i + 1, n_cola, cola[i].nombre);
		adelanto = 0;
		mide(cola[i].clase, cola[i].k, cola[i].sectores, cola[i].sector, LE_TOPE_S, &l, i + 1);
		if (atomic_load(&parar))
			break;	/* (lo de un disco a medias, parado a mano, no cuenta) */
		guarda(cola[i].clase, cola[i].k, &l);
		hechos++;
		if (l.errores || l.lentas)
			malos++;
	}
	if (atomic_load(&parar)) {
		LE.parada = 1;
		di("Parada a mano: %d de %d discos leídos.", hechos, n_cola);
	} else if (malos)
		di("Hecho: %d %s; %d con atascos o trozos que no se leen (abajo, en cada uno).", hechos, hechos == 1 ? "disco leído" : "discos leídos", malos);
	else
		di("Hecho: %d %s, sin errores ni atascos.", hechos, hechos == 1 ? "disco leído" : "discos leídos");
	pthread_mutex_lock(&cerrojo);
	LE.vez++;
	LE.activa = 0;
	pthread_mutex_unlock(&cerrojo);
	return NULL;
}

int le_empieza(void)
{
	int i;

	if (LE.activa || !le_puede(NULL) || !prepara())
		return 0;
	if (hilo_vivo) {
		pthread_join(hilo, NULL);
		hilo_vivo = 0;
	}
	n_cola = 0;
	for (i = 0; i < TM.n_disco && n_cola < TM_DISCOS; i++) {
		cola[n_cola].clase = TM.d[i].clase;
		cola[n_cola].k = TM.d[i].k;
		cola[n_cola].sectores = TM.d[i].sectores;
		cola[n_cola].sector = TM.d[i].sector;
		snprintf(cola[n_cola].nombre, sizeof cola[n_cola].nombre, "%s", TM.d[i].nombre);
		n_cola++;
	}
	if (!n_cola)
		return 0;
	atomic_store(&parar, 0);
	LE.parada = 0;
	LE.disco = 1;
	LE.discos = n_cola;
	LE.activa = 1;
	di("Empezando…");
	if (pthread_create(&hilo, NULL, hilo_lee, NULL)) {
		LE.activa = 0;
		di("No se ha podido empezar (no hay hilos).");
		return 0;
	}
	hilo_vivo = 1;
	return 1;
}

void le_para(int espera)
{
	if (!hilo_vivo)
		return;
	atomic_store(&parar, 1);
	if (espera) {
		pthread_join(hilo, NULL);
		hilo_vivo = 0;
		atomic_store(&parar, 0);	/* (ya no hay a quién parar: que le_mide, luego, lea) */
	}
}

char *le_dice(char *d, size_t cabe)
{
	pthread_mutex_lock(&cerrojo);
	snprintf(d, cabe, "%s", LE.estado);
	pthread_mutex_unlock(&cerrojo);
	return d;
}

void le_pausa(int si)
{
	atomic_store(&pausa, si);
}
