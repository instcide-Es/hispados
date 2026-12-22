/* sof_puente.c - (SONIDO-SOF) castel/nucleo32/sonido/sof.c contra EL FIRMWARE
 * SOF DE VERDAD (sof-byt.ri) corriendo en el emulador del DSP de Bay Trail
 * del proyecto SOF (su QEMU, rama sof-v4.2: qemu-system-xtensa -M adsp_byt),
 * en el equipo de compilación. Ese QEMU deja el SHIM, el buzón, la IRAM y la
 * DRAM en memoria compartida (/dev/shm/qemu-bridge-*) y avisa por dos colas
 * POSIX; aquí se hace de anfitrión: lpe_bar_lee y lpe_bar_escribe van a esa
 * memoria y, donde el equipo de verdad daría una interrupción al DSP, se
 * manda el aviso por la cola (el protocolo, de include/qemu/io-bridge.h de
 * ese QEMU: reescrito).
 * Lo que prueba: el cargador (con «carga»: el QEMU arrancado sin -kernel),
 * el «listo» y sus buzones, y TODOS los mensajes de la topología y del I2S
 * con sus tamaños de verdad. Lo que no: el flujo (el DMA del DSP hacia la
 * memoria del anfitrión no está en este puente).
 *   sof_puente FICHERO.ri [carga]      (SOF_PUENTE_SSP=2: por el SSP2 en vez del SSP0)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include "lpe_sim.h"

struct estado_sonido estado;
int estado_cambiado;
char ini_texto[2048];
static volatile u32 *shim;
static volatile u8 *buzon, *iram, *dram;
static mqd_t rx = (mqd_t)-1, tx = (mqd_t)-1;
static u32 id, csr = 0x01E40001;
static int con_carga;
static const char *fichero;

struct cab { uint16_t tipo, msj; u32 tam, id; };

static void *shm(const char *n, size_t t)
{
	int fd = shm_open(n, O_RDWR, 0);
	void *p;

	if (fd < 0) {
		fprintf(stderr, "no está /dev/shm/%s: ¿corre el QEMU del DSP?\n", n);
		exit(2);
	}
	p = mmap(NULL, t, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	return p;
}

static void vacia(void)
{
	char b[128];
	struct timespec ya;

	clock_gettime(CLOCK_REALTIME, &ya);
	while (mq_timedreceive(rx, b, sizeof b, NULL, &ya) >= 0)
		;
}

static void aviso(void)
{
	struct { struct cab c; u32 irq; } m = { { 2, 64, 16, id++ }, 0 };

	mq_send(tx, (const char *)&m, sizeof m, 0);
}

static void reg_csr(u32 v)
{
	struct { struct cab c; u32 reg, val; } m = { { 1, 32, 20, id++ }, 0, v };

	mq_send(tx, (const char *)&m, sizeof m, 0);
}

u32 lpe_bar_lee(u32 off)
{
	u32 v;

	vacia();
	if (off >= 0x144000)
		memcpy(&v, (void *)(buzon + (off - 0x144000)), 4);
	else if (off >= 0x140000)
		v = off == 0x140000 ? csr : shim[(off - 0x140000) >> 2];
	else if (off >= 0x100000)
		memcpy(&v, (void *)(dram + (off - 0x100000)), 4);
	else
		memcpy(&v, (void *)(iram + (off - 0x0C0000)), 4);
	return v;
}

void lpe_bar_escribe(u32 off, u32 v)
{
	vacia();
	if (off >= 0x144000)
		memcpy((void *)(buzon + (off - 0x144000)), &v, 4);
	else if (off == 0x140000) {
		csr = v;
		if (con_carga)
			reg_csr(v);
	} else if (off == 0x14003C) {
		shim[0x3C >> 2] = v;
		if (v & 0x80000000) {			/* un mensaje: la interrupción al DSP */
			shim[0x20 >> 2] = (shim[0x20 >> 2] & ~3u) | 2;
			aviso();
		} else {				/* respuesta recogida */
			shim[0x18 >> 2] &= ~1u;
			shim[0x20 >> 2] &= ~2u;
		}
	} else if (!con_carga && (off == 0x140040 || off == 0x140044) && v == 0) {
		;					/* (sin «carga», el «listo» ya está dicho: no se borra) */
	} else if (off == 0x140044) {
		shim[0x44 >> 2] = v;
		if (v & 0x40000000) {			/* recibido su aviso */
			int k;

			shim[0x18 >> 2] &= ~2u;
			shim[0x20 >> 2] = (shim[0x20 >> 2] & ~2u) | 1;
			aviso();
			for (k = 0; k < 400 && (shim[0x44 >> 2] & 0x40000000); k++)
				usleep(5000);
			shim[0x20 >> 2] &= ~1u;
		}
	} else if (off >= 0x140000)
		shim[(off - 0x140000) >> 2] = v;
	else if (!con_carga)
		;					/* (el firmware lo ha cargado el QEMU: no se pisa) */
	else if (off >= 0x100000)
		memcpy((void *)(dram + (off - 0x100000)), &v, 4);
	else
		memcpy((void *)(iram + (off - 0x0C0000)), &v, 4);
}

u64 lpe_us(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (u64)t.tv_sec * 1000000 + (u64)t.tv_nsec / 1000;
}
void lpe_espera_us(u32 us) { usleep(us); }
void lpe_espera_ms(u32 ms) { usleep(ms * 1000); }
void lpe_apunta(const char *f, ...)
{
	va_list va;

	va_start(va, f);
	vprintf(f, va);
	va_end(va);
	printf("\n");
	fflush(stdout);
}
int lpe_paso(int n, const char *f, ...) { printf("PASO %d\n", n); return 1; }
void lpe_paso_fin(void) { }
int formatear(char *d, int cabe, const char *p, ...)
{
	va_list va;
	int n;

	va_start(va, p);
	n = vsnprintf(d, (size_t)cabe, p, va);
	va_end(va);
	return n;
}
/* (auditoría 10/12/2026, C1) sin cuentas (se lee de «X:»); la suma, la de sha256sum: aquí el fichero es el de verdad
 * y tiene que valer con la suma que lleva sof.c */
int lpe_hay_cuentas(char unidad) { (void)unidad; return 0; }
char lpe_unidad_sistema(void) { return 'C'; }
void lpe_sha256(const void *d, u32 n, u8 r[32])
{
	char orden[600], hex[80] = "";
	FILE *f;
	unsigned v;
	int k;

	(void)d, (void)n;
	memset(r, 0, 32);
	snprintf(orden, sizeof orden, "sha256sum -- '%s'", fichero);
	if (!(f = popen(orden, "r")))
		return;
	if (fgets(hex, sizeof hex, f))
		for (k = 0; k < 32 && sscanf(hex + 2 * k, "%2x", &v) == 1; k++)
			r[k] = (u8)v;
	pclose(f);
}
int lpe_archivo(const char *ruta, void *d, u32 cabe)
{
	FILE *f;
	int n;

	if (strncmp(ruta, "X:", 2) || !(f = fopen(fichero, "rb")))
		return -1;
	n = (int)fread(d, 1, cabe, f);
	fclose(f);
	return n;
}

int main(int argc, char **argv)
{
	static u8 tabla[4096];
	int r;

	if (argc < 2)
		return 1;
	fichero = argv[1];
	con_carga = argc > 2;
	shim = shm("qemu-bridge-shim-io", 0x1000);
	buzon = shm("qemu-bridge-mbox-io", 0x1000);
	iram = shm("qemu-bridge-iram-mem", 0x14000);
	dram = shm("qemu-bridge-dram-mem", 0x28000);
	rx = mq_open("/qemu-io-parent-byt", O_RDONLY);
	tx = mq_open("/qemu-io-child-byt", O_WRONLY);
	if (rx == (mqd_t)-1 || tx == (mqd_t)-1) {
		perror("mq_open");
		return 2;
	}
	if (!con_carga) {
		/* (en el equipo de verdad la memoria de prueba de la DRAM se lee de vuelta; aquí no se escribe) */
		u32 k = 0x5AA51234;

		memcpy((void *)(dram + 0x28000 - 8), &k, 4);
	}
	/* ((CHROMEBOOK-SONIDO) SOF_PUENTE_SSP=2: la tubería por el SSP2, el del Dell Chromebook 11) */
	r = sof_arranca(getenv("SOF_PUENTE_SSP") ? atoi(getenv("SOF_PUENTE_SSP")) : 0, 0x01230000, tabla, 0x01250000);
	printf("resultado: sof_arranca = %d (%s)\n", r, sof_version());
	if (r) {
		r = sof_empezar();
		printf("resultado: sof_empezar = %d (en este puente no hay DMA hacia el anfitrión: puede no ir)\n", r);
		sof_callar();
	}
	return 0;
}
