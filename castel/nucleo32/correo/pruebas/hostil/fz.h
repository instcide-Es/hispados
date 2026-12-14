/* (AUDITORÍA 0.8.28: de las mutaciones de Claude 1, traído al árbol para CO1 y CO2.)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * fz.h - arnes comun: mutador sencillo + un proceso hijo por caso.
 * El arnes define:  int objetivo(const unsigned char *d, size_t n);
 * Uso:  ./arnes SEMILLAS SALIDA semilla segundos [tope_seg_por_caso]
 *       ./arnes -r ARCHIVO           (repite un caso, sin hijo)
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <signal.h>
#include <dirent.h>
#include <time.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/resource.h>

int objetivo(const unsigned char *d, size_t n);

/* ---- tope de memoria: malloc envuelto (-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc) ---- */
#ifndef FZ_TOPE_MB
#define FZ_TOPE_MB 192
#endif
extern size_t __sanitizer_get_current_allocated_bytes(void);
void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);
size_t fz_pico;
static int fz_cabe(size_t n)
{
	size_t ya = __sanitizer_get_current_allocated_bytes();

	if (n > (size_t)FZ_TOPE_MB << 20 || ya + n > (size_t)FZ_TOPE_MB << 20)
		return 0;
	if (ya + n > fz_pico)
		fz_pico = ya + n;
	return 1;
}
void *__wrap_malloc(size_t n) { return fz_cabe(n) ? __real_malloc(n) : NULL; }
void *__wrap_calloc(size_t a, size_t b)
{
	if (b && a > (size_t)-1 / b)
		return NULL;
	return fz_cabe(a * b) ? __real_calloc(a, b) : NULL;
}
void *__wrap_realloc(void *p, size_t n) { return fz_cabe(n) ? __real_realloc(p, n) : NULL; }

/* ---- azar ---- */
static uint64_t fz_s;
static uint32_t fz_r(void)
{
	fz_s ^= fz_s << 13;
	fz_s ^= fz_s >> 7;
	fz_s ^= fz_s << 17;
	return (uint32_t)(fz_s >> 16);
}
static uint32_t fz_n(uint32_t n) { return n ? fz_r() % n : 0; }

#define FZ_MAX (4u << 20)
typedef struct { unsigned char *d; size_t n; char nombre[200]; } fz_sem;
static fz_sem fz_sems[4096];
static int fz_nsem;

static void fz_carga(const char *dir)
{
	DIR *D = opendir(dir);
	struct dirent *e;

	if (!D) { perror(dir); exit(2); }
	while ((e = readdir(D)) && fz_nsem < 4096) {
		char r[1024];
		FILE *f;
		struct stat st;

		snprintf(r, sizeof r, "%s/%s", dir, e->d_name);
		if (stat(r, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > (off_t)FZ_MAX)
			continue;
		f = fopen(r, "rb");
		if (!f) continue;
		fz_sems[fz_nsem].d = __real_malloc(st.st_size);
		fz_sems[fz_nsem].n = fread(fz_sems[fz_nsem].d, 1, st.st_size, f);
		snprintf(fz_sems[fz_nsem].nombre, 200, "%s", e->d_name);
		fclose(f);
		fz_nsem++;
	}
	closedir(D);
}

static const uint32_t fz_int[] = { 0, 1, 2, 3, 4, 8, 16, 32, 64, 100, 127, 128, 129, 255, 256, 257, 511, 512, 1000, 1024, 4096, 32767, 32768, 32769,
	65535, 65536, 65537, 0x7FFFFFFF, 0x80000000u, 0x80000001u, 0xFFFFFFFFu, 0xFFFFFFFEu, 0x7FFFFFFEu, 0x40000000, 0x3FFFFFFF, 0x20000000, 0x10000000,
	0x00FFFFFF, 0x01000000, 0x7F7F7F7F, 0x80808080u, 0xFFFF0000u, 0x0000FFFF, 0x55555555, 0xAAAAAAAAu };

/* muta buf (n) en sitio; devuelve el largo nuevo */
static size_t fz_muta(unsigned char *b, size_t n, size_t cabe)
{
	int veces = 1 + (int)fz_n(fz_n(4) ? 4 : 24), k;

	for (k = 0; k < veces && n > 0; k++) {
		uint32_t op = fz_n(16), p = fz_n(n);

		/* la mitad de las veces, cerca del principio (las cabeceras) */
		if (fz_n(3) == 0)
			p = fz_n(n < 512 ? n : 512);
		switch (op) {
		case 0: b[p] = (unsigned char)fz_r(); break;
		case 1: b[p] ^= (unsigned char)(1u << fz_n(8)); break;
		case 2: b[p] = (unsigned char)"\x00\xFF\x7F\x80\x01\xFE\x40\x20"[fz_n(8)]; break;
		case 3: b[p] = (unsigned char)(b[p] + (fz_n(2) ? 1 : -1) * (int)(1 + fz_n(16))); break;
		case 4: case 5: { /* un campo de 2 octetos */
			uint32_t v = fz_int[fz_n(sizeof fz_int / sizeof fz_int[0])];
			if (fz_n(4) == 0) v = fz_r();
			if (p + 2 > n) break;
			if (fz_n(2)) { b[p] = (unsigned char)(v >> 8); b[p + 1] = (unsigned char)v; }
			else { b[p + 1] = (unsigned char)(v >> 8); b[p] = (unsigned char)v; }
			break; }
		case 6: case 7: { /* un campo de 4 octetos */
			uint32_t v = fz_int[fz_n(sizeof fz_int / sizeof fz_int[0])];
			if (fz_n(4) == 0) v = fz_r();
			if (fz_n(4) == 0) v = (uint32_t)n + (fz_n(64) - 32);
			if (p + 4 > n) break;
			if (fz_n(2)) { b[p] = (unsigned char)(v >> 24); b[p + 1] = (unsigned char)(v >> 16); b[p + 2] = (unsigned char)(v >> 8); b[p + 3] = (unsigned char)v; }
			else { b[p + 3] = (unsigned char)(v >> 24); b[p + 2] = (unsigned char)(v >> 16); b[p + 1] = (unsigned char)(v >> 8); b[p] = (unsigned char)v; }
			break; }
		case 8: /* truncar */
			if (fz_n(4) == 0) n = p + 1;
			break;
		case 9: { /* duplicar un trozo */
			uint32_t l = 1 + fz_n(fz_n(4) ? 64 : 4096), q = fz_n(n);
			if (p + l > n) l = (uint32_t)(n - p);
			if (n + l > cabe) break;
			memmove(b + q + l, b + q, n - q);
			memmove(b + q, b + (p >= q ? p + l : p), l);
			n += l;
			break; }
		case 10: { /* quitar un trozo */
			uint32_t l = 1 + fz_n(fz_n(4) ? 16 : 1024);
			if (p + l >= n) break;
			memmove(b + p, b + p + l, n - p - l);
			n -= l;
			break; }
		case 11: { /* un trozo a un valor */
			uint32_t l = 1 + fz_n(32);
			if (p + l > n) l = (uint32_t)(n - p);
			memset(b + p, "\x00\xFF\x7F\x80"[fz_n(4)], l);
			break; }
		case 12: { /* copiar un trozo encima de otro */
			uint32_t l = 1 + fz_n(64), q = fz_n(n);
			if (p + l > n) l = (uint32_t)(n - p);
			if (q + l > n) l = (uint32_t)(n - q);
			memmove(b + q, b + p, l);
			break; }
		case 13: { /* un trozo de otra semilla */
			fz_sem *o = &fz_sems[fz_n(fz_nsem)];
			uint32_t l = 1 + fz_n(256), q = fz_n(o->n);
			if (q + l > o->n) l = (uint32_t)(o->n - q);
			if (p + l > n) l = (uint32_t)(n - p);
			memcpy(b + p, o->d + q, l);
			break; }
		case 14: { /* un numero en texto (PDF, RTF, XML...) */
			static const char *const t[] = { "0", "-1", "65535", "65536", "2147483647", "2147483648", "4294967295", "4294967296", "-2147483648", "99999999999", "1e99", "0.0000001", "16777216", "1073741824" };
			const char *s = t[fz_n(14)];
			uint32_t l = (uint32_t)strlen(s);
			if (fz_n(2)) { /* insertar */
				if (n + l > cabe) break;
				memmove(b + p + l, b + p, n - p);
				n += l;
			} else if (p + l > n) break;
			memcpy(b + p, s, l);
			break; }
		default: { /* intercambiar dos octetos */
			uint32_t q = fz_n(n); unsigned char c = b[p]; b[p] = b[q]; b[q] = c;
			break; }
		}
	}
	return n;
}

static void fz_guarda(const char *ruta, const unsigned char *d, size_t n)
{
	FILE *f = fopen(ruta, "wb");
	if (f) { fwrite(d, 1, n, f); fclose(f); }
}

/* la firma de un fallo: la linea SUMMARY o «runtime error» del hijo */
typedef struct { char txt[400]; int veces; } fz_firma;
static fz_firma fz_firmas[512];
static int fz_nfirmas;

static int fz_apunta(const char *errf, const char *clase, char *firma_sal)
{
	static char buf[65536];
	char linea[400] = "";
	FILE *f = fopen(errf, "rb");
	size_t n = 0;
	char *p;
	int i;

	if (f) { n = fread(buf, 1, sizeof buf - 1, f); fclose(f); }
	buf[n] = 0;
	p = strstr(buf, "runtime error:");
	if (p) {
		char *q = p, *e = strchr(p, '\n');
		while (q > buf && q[-1] != '\n') q--;
		snprintf(linea, sizeof linea, "UBSAN %.*s", (int)((e ? e : buf + n) - q), q);
		{ char *z = strstr(linea, "runtime error:"); if (z) { z += 15; while (*z && !(*z >= '0' && *z <= '9') && *z != '\'') z++; *z = 0; } }
	} else if ((p = strstr(buf, "ERROR: AddressSanitizer")) != NULL) {
		/* la clase + el primer marco que no sea de libasan */
		char *e = strchr(p, '\n'), *m = p;
		char tipo[120];
		snprintf(tipo, sizeof tipo, "%.*s", (int)((e ? e : buf + n) - p > 100 ? 100 : (e ? e : buf + n) - p), p);
		{ char *a = strstr(tipo, " on address"); if (a) *a = 0; a = strstr(tipo, " (pc"); if (a) *a = 0; a = strstr(tipo, "on unknown"); if (a) *a = 0; }
		linea[0] = 0;
		for (i = 0; i < 6 && m; i++) {
			m = strstr(m + 1, "\n    #");
			if (!m) break;
			{ char *fe = strchr(m + 1, '\n'); char *in = strstr(m, " in ");
			  if (in && (!fe || in < fe) && !strstr(in, "libasan") && strncmp(in + 4, "__interceptor", 13) && strncmp(in + 4, "__asan", 6) && strncmp(in + 4, "__wrap", 6) && strncmp(in + 4, "mem", 3)) {
				snprintf(linea, sizeof linea, "ASAN %s |%.*s", tipo, (int)((fe ? fe : buf + n) - in > 200 ? 200 : (fe ? fe : buf + n) - in), in);
				break; } }
		}
		if (!linea[0]) snprintf(linea, sizeof linea, "ASAN %s", tipo);
	} else
		snprintf(linea, sizeof linea, "%s", clase);
	for (i = 0; i < fz_nfirmas; i++)
		if (!strcmp(fz_firmas[i].txt, linea)) break;
	if (i == fz_nfirmas) {
		if (fz_nfirmas == 512) return 99;
		strcpy(fz_firmas[fz_nfirmas++].txt, linea);
	}
	strcpy(firma_sal, linea);
	return ++fz_firmas[i].veces;
}

static void fz_alarma(int s) { (void)s; _exit(77); }

int main(int argc, char **argv)
{
	static unsigned char buf[FZ_MAX + 65536];
	unsigned long casos = 0, fallos = 0, cuelgues = 0, lentos = 0;
	time_t fin;
	int tope_caso = 5;
	char errf[1200], r[1400];
	uint64_t semilla;

	if (argc >= 3 && !strcmp(argv[1], "-r")) {
		FILE *f = fopen(argv[2], "rb");
		size_t n;
		struct timeval a, b;
		if (!f) { perror(argv[2]); return 2; }
		n = fread(buf, 1, FZ_MAX, f);
		fclose(f);
		gettimeofday(&a, 0);
		{ unsigned char *c = __real_malloc(n ? n : 1); int v; memcpy(c, buf, n); v = objetivo(c, n); free(c);
		gettimeofday(&b, 0);
		fprintf(stderr, "objetivo=%d  %.3f s  pico=%lu KB\n", v, (b.tv_sec - a.tv_sec) + (b.tv_usec - a.tv_usec) / 1e6, (unsigned long)(fz_pico >> 10)); }
		return 0;
	}
	if (argc < 5) { fprintf(stderr, "uso: %s SEMILLAS SALIDA semilla segundos [tope]\n", argv[0]); return 2; }
	fz_carga(argv[1]);
	if (!fz_nsem) { fprintf(stderr, "sin semillas\n"); return 2; }
	mkdir(argv[2], 0755);
	semilla = strtoull(argv[3], 0, 0);
	fz_s = semilla * 0x9E3779B97F4A7C15ull + 0x1234567;
	fin = time(0) + atoi(argv[4]);
	if (argc > 5) tope_caso = atoi(argv[5]);
	snprintf(errf, sizeof errf, "%s/err.%llu.txt", argv[2], (unsigned long long)semilla);
	/* primero, las semillas tal cual (tienen que pasar) */
	{
		int i;
		for (i = -fz_nsem; time(0) < fin; i++) {
			fz_sem *s = &fz_sems[i < 0 ? i + fz_nsem : (int)fz_n(fz_nsem)];
			size_t n = s->n;
			pid_t h;
			int st;
			struct rusage ru;
			struct timeval a, b;
			double seg;

			memcpy(buf, s->d, n);
			if (i >= 0)
				n = fz_muta(buf, n, FZ_MAX + 65536 - 8);
			gettimeofday(&a, 0);
			h = fork();
			if (h < 0) { perror("fork"); sleep(1); continue; }
			if (h == 0) {
				int fd = open(errf, O_WRONLY | O_CREAT | O_TRUNC, 0644);
				unsigned char *c;
				dup2(fd, 2);
				fd = open("/dev/null", O_WRONLY);
				dup2(fd, 1);
				signal(SIGALRM, fz_alarma);
				alarm(tope_caso);
				/* una copia justa: asi ASan ve la lectura fuera del archivo */
				c = __real_malloc(n ? n : 1);
				memcpy(c, buf, n);
				objetivo(c, n);
				_exit(0);
			}
			wait4(h, &st, 0, &ru);
			gettimeofday(&b, 0);
			seg = (b.tv_sec - a.tv_sec) + (b.tv_usec - a.tv_usec) / 1e6;
			casos++;
			if (WIFEXITED(st) && WEXITSTATUS(st) == 0) {
				if (seg > 1.0) {
					lentos++;
					if (lentos <= 5) { snprintf(r, sizeof r, "%s/lento-%llu-%lu.bin", argv[2], (unsigned long long)semilla, casos); fz_guarda(r, buf, n);
						printf("LENTO %.2f s %s (de %s)\n", seg, r, s->nombre); fflush(stdout); }
				}
				continue;
			}
			{
				char firma[400];
				const char *clase = "SALIDA-RARA";
				int v;

				if (WIFEXITED(st) && WEXITSTATUS(st) == 77) { clase = "CUELGUE (tope de tiempo)"; cuelgues++; }
				else if (WIFSIGNALED(st)) { static char cs[64]; snprintf(cs, sizeof cs, "SENAL %d", WTERMSIG(st)); clase = cs; }
				fallos++;
				v = fz_apunta(errf, clase, firma);
				if (v <= 4) {
					snprintf(r, sizeof r, "%s/fallo-%llu-%lu.bin", argv[2], (unsigned long long)semilla, casos);
					fz_guarda(r, buf, n);
					printf("FALLO %s (de %s, %lu octetos)\n   %s\n", r, s->nombre, (unsigned long)n, firma);
					snprintf(r, sizeof r, "%s/fallo-%llu-%lu.txt", argv[2], (unsigned long long)semilla, casos);
					rename(errf, r);
					fflush(stdout);
				}
				if (i < 0) printf("   (ojo: es la semilla SIN mutar)\n");
			}
		}
	}
	unlink(errf);
	printf("FIN semilla=%llu casos=%lu fallos=%lu cuelgues=%lu lentos=%lu firmas=%d\n", (unsigned long long)semilla, casos, fallos, cuelgues, lentos, fz_nfirmas);
	{ int i; for (i = 0; i < fz_nfirmas; i++) printf("  %6d x %s\n", fz_firmas[i].veces, fz_firmas[i].txt); }
	return 0;
}
