/* hola.c - Hispa-64, etapa 4 (docs/64/HISPA-64.md, sección 10): el primer
 * programa en C en el anillo 3. Un ELF64 estático sin biblioteca, con las
 * llamadas al sistema directas (las de Linux): escribe, mira sus argumentos y
 * el vector auxiliar, getpid, uname, el reloj, nanosleep, arch_prctl (FS),
 * set_tid_address, lee un archivo de la unidad en memoria (open, read,
 * lseek, close), writev, sched_yield, una llamada que no existe, y unas
 * cuentas con coma flotante (SSE). Y (auditoría del 02/12/2026, los BAJOS)
 * FUTEX_WAIT_BITSET con plazo absoluto, timerfd con un plazo enorme,
 * epoll_pwait con un sigsetsize que no es 8 y TERMO_MSR_LISTA (lo no
 * pedido, a cero). Acaba con 0 si todo ha ido bien.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sis.h"
/* (auditoría del 02/12/2026; aquí y no en sis.h, que hijos.c tiene su EACCES) */
enum { EACCES = 13, ETIMEDOUT = 110 };

extern char _start[];
static u64 bloque_tls[4] = { 0, 0x1234, 0, 0 };

/* (auditoría del 02/12/2026, los BAJOS) */
static i64 ms_desde(const u64 *a)
{
	u64 b[2];
	sis(S_CLOCK_GETTIME, 1, b, 0);
	return (i64)((b[0] - a[0]) * 1000000000 + b[1] - a[1]) / 1000000;
}

static void bajos(void)
{
	static int fx;
	u64 a[2], t[2], b2[2], its[4], cur[4], m = 0;
	unsigned char q[208];
	i64 r, r2, fd, ms, ms2;
	int k, ceros;

	/* FUTEX_WAIT_BITSET (privado) con plazo absoluto, 200 ms: CLOCK_MONOTONIC y
	 * CLOCK_REALTIME. Antes, con CLOCK_REALTIME, el tope de 10^6 s lo dejaba
	 * en el pasado y volvía en el acto */
	sis(S_CLOCK_GETTIME, 1, a, 0);
	t[0] = a[0]; t[1] = a[1] + 200000000;
	if (t[1] >= 1000000000) { t[0]++; t[1] -= 1000000000; }
	r = sis6(S_FUTEX, (i64)&fx, 9 | 128, 0, (i64)t, 0, -1);
	ms = ms_desde(a);
	/* (con REALTIME, si la hora se ajusta en medio —al arrancar, el núcleo
	 * la afina en el borde del segundo del CMOS—, el plazo ya puede estar en
	 * el pasado: entonces se repite una vez, como haría un programa) */
	for (k = 0; k < 2; k++) {
		i64 d0, d1;
		sis(S_CLOCK_GETTIME, 0, t, 0);
		sis(S_CLOCK_GETTIME, 1, a, 0);
		d0 = (i64)(t[0] - a[0]) * 1000000000 + (i64)t[1] - (i64)a[1];
		t[1] += 200000000;
		if (t[1] >= 1000000000) { t[0]++; t[1] -= 1000000000; }
		r2 = sis6(S_FUTEX, (i64)&fx, 9 | 128 | 256, 0, (i64)t, 0, -1);
		ms2 = ms_desde(a);
		sis(S_CLOCK_GETTIME, 0, t, 0);
		sis(S_CLOCK_GETTIME, 1, b2, 0);
		d1 = (i64)(t[0] - b2[0]) * 1000000000 + (i64)t[1] - (i64)b2[1];
		if (d1 - d0 < 50000000 && d0 - d1 < 50000000)
			break;
	}
	pon("  futex: FUTEX_WAIT_BITSET con plazo absoluto de 200 ms: "); pon_n(ms); pon(" ms (CLOCK_MONOTONIC), ");
	pon_n(ms2); pon(" ms (CLOCK_REALTIME)\n");
	mira(r == -ETIMEDOUT && ms >= 190 && ms < 1500, "futex: FUTEX_WAIT_BITSET con plazo absoluto (CLOCK_MONOTONIC)");
	mira(r2 == -ETIMEDOUT && ms2 >= 190 && ms2 < 1500, "futex: FUTEX_WAIT_BITSET con plazo absoluto (CLOCK_REALTIME)");
	/* timerfd con un plazo de 18.446.744.074 s: antes, s * 10^9 daba la
	 * vuelta (290 ms); ahora, tope en KTIME_MAX (unos 292 años) */
	fd = sis(S_TIMERFD_CREATE, 1, 0, 0);
	its[0] = 0; its[1] = 0; its[2] = 18446744074ul; its[3] = 0;
	r = sis6(S_TIMERFD_SETTIME, fd, 0, (i64)its, 0, 0, 0);
	cur[2] = 0;
	sis(S_TIMERFD_GETTIME, fd, cur, 0);
	pon("  timerfd: 18.446.744.074 s, le faltan "); pon_n((i64)cur[2]); pon(" s\n");
	mira(fd >= 0 && r == 0 && cur[2] > 9000000000ul, "timerfd: un plazo enorme no da la vuelta");
	sis(S_CLOSE, fd, 0, 0);
	/* epoll_pwait: el tamaño de la máscara, 8; con 4, EINVAL */
	fd = sis(S_EPOLL_CREATE1, 0, 0, 0);
	r = sis6(S_EPOLL_PWAIT, fd, (i64)its, 1, 0, (i64)&m, 4);
	pon("  epoll_pwait con sigsetsize 4: "); pon_n(r); pon("\n");
	mira(fd >= 0 && r == -EINVAL && sis6(S_EPOLL_PWAIT, fd, (i64)its, 1, 0, (i64)&m, 8) == 0, "epoll_pwait: sigsetsize");
	sis(S_CLOSE, fd, 0, 0);
	/* TERMO_MSR_LISTA (solo el administrador): lo que no se ha pedido vuelve a
	 * cero (antes, 124 octetos de la pila del núcleo) */
	fd = sis(S_OPEN, "/dev/cpu/0/msr", 0, 0);
	if (fd == -EACCES) {
		/* (corrido por un usuario: SSH, ENTRAR) */
		pon("  /dev/cpu/0/msr: EACCES (no soy el administrador), como debe\n");
		mira(1, "");
	} else {
		memset(q, 0xAA, sizeof q);
		*(unsigned *)q = 1; *(unsigned *)(q + 8) = 0x19C;
		r = sis(S_IOCTL, fd, 0x544D0001, q);
		for (ceros = 0, k = 80; k < 200; k++) ceros += q[k] == 0;
		for (k = 204; k < 208; k++) ceros += q[k] == 0;
		pon("  /dev/cpu/0/msr, TERMO_MSR_LISTA de 1: "); pon_n(r); pon(", "); pon_n(ceros); pon(" de 124 octetos sin pedir a cero\n");
		mira(fd >= 0 && r == 0 && ceros == 124, "TERMO_MSR_LISTA: lo no pedido, a cero");
		if (fd >= 0) sis(S_CLOSE, fd, 0, 0);
	}
}

int principal(i64 *sp)
{
	i64 argc = sp[0], i, r, fd;
	char **argv = (char **)(sp + 1);
	char **envp = argv + argc + 1;
	u64 *aux, pagesz = 0, entry = 0, phdr = 0, phnum = 0, rnd = 0;
	u64 ts[2], ts2[2], fs = 0, iov[6];
	char nombre[390], t[200];
	volatile double d = 0;

	pon("Hola desde el anillo 3: soy HOLA, un programa en C (ELF64 est\xc3\xa1tico, sin biblioteca)\n");
	pon("  argc = "); pon_n(argc); pon(":");
	for (i = 0; i < argc; i++) { pon(" "); pon(argv[i]); }
	pon("\n");
	while (*envp) envp++;
	for (aux = (u64 *)(envp + 1); aux[0]; aux += 2) {
		if (aux[0] == 6) pagesz = aux[1];
		if (aux[0] == 9) entry = aux[1];
		if (aux[0] == 3) phdr = aux[1];
		if (aux[0] == 5) phnum = aux[1];
		if (aux[0] == 25) rnd = aux[1];
	}
	mira(((u64)sp & 15) == 0, "la pila no empieza alineada a 16");
	mira(pagesz == 4096, "AT_PAGESZ");
	mira(entry == (u64)_start, "AT_ENTRY");
	mira(phdr != 0 && phnum > 0 && *(unsigned *)phdr <= 6, "AT_PHDR");
	mira(rnd != 0 && (((u64 *)rnd)[0] | ((u64 *)rnd)[1]) != 0, "AT_RANDOM");
	pon("  el vector auxiliar: AT_PAGESZ "); pon_n(pagesz); pon(", AT_ENTRY "); pon_hex(entry);
	pon(", AT_PHDR con "); pon_n(phnum); pon(" segmentos, AT_RANDOM "); pon(rnd ? "s\xc3\xad" : "no"); pon("\n");
	r = sis(S_GETPID, 0, 0, 0);
	pon("  getpid: "); pon_n(r); pon("\n");
	mira(r > 0, "getpid");
	mira(sis(S_SET_TID, &fd, 0, 0) == r, "set_tid_address");
	mira(sis(S_UNAME, nombre, 0, 0) == 0, "uname");
	pon("  uname: "); pon(nombre); pon(" "); pon(nombre + 130); pon(" "); pon(nombre + 260); pon("\n");
	sis(S_CLOCK_GETTIME, 1, ts, 0);
	ts2[0] = 0; ts2[1] = 20000000;
	mira(sis(S_NANOSLEEP, ts2, 0, 0) == 0, "nanosleep");
	sis(S_CLOCK_GETTIME, 1, ts2, 0);
	r = (i64)((ts2[0] - ts[0]) * 1000000000 + ts2[1] - ts[1]) / 1000000;
	pon("  nanosleep de 20 ms: han pasado "); pon_n(r); pon(" ms\n");
	mira(r >= 20 && r < 1000, "nanosleep: el tiempo");
	mira(sis(S_CLOCK_GETTIME, 0, ts, 0) == 0 && ts[0] > 1700000000, "CLOCK_REALTIME");
	pon("  la hora (CLOCK_REALTIME): "); pon_n(ts[0]); pon(" segundos de Unix (a\xc3\xb1o ");
	pon_n(1970 + (i64)(ts[0] / 31556952)); pon(")\n");
	mira(sis(S_CLOCK_GETTIME, 99, ts, 0) == -EINVAL, "clock_gettime de un reloj que no hay");
	mira(sis(S_ARCH_PRCTL, 0x1002, bloque_tls + 1, 0) == 0, "arch_prctl(ARCH_SET_FS)");
	__asm__ volatile ("mov %%fs:0, %0" : "=r"(fs));
	sis(S_ARCH_PRCTL, 0x1003, &ts[0], 0);
	pon("  arch_prctl: FS en "); pon_hex(ts[0]); pon("; %fs:0 da "); pon_hex(fs); pon("\n");
	mira(fs == 0x1234 && ts[0] == (u64)(bloque_tls + 1), "arch_prctl: FS");
	fd = sis(S_OPEN, "/SALUDO.TXT", 0, 0);
	mira(fd >= 3, "open de SALUDO.TXT");
	r = sis(S_READ, fd, t, sizeof t - 1);
	if (r < 0) r = 0;
	t[r] = 0;
	while (r > 0 && t[r - 1] == '\n') t[--r] = 0;
	pon("  la unidad en memoria: SALUDO.TXT dice \xc2\xab"); pon(t); pon("\xc2\xbb\n");
	mira(r > 10, "read de SALUDO.TXT");
	mira(sis(S_LSEEK, fd, 0, 2) > 10, "lseek al final");
	mira(sis(S_LSEEK, fd, 5, 0) == 5 && sis(S_READ, fd, t, 4) == 4, "lseek y read");
	mira(sis(S_LSEEK, 1, 0, 0) == -ESPIPE, "lseek de la consola");
	mira(sis(S_CLOSE, fd, 0, 0) == 0 && sis(S_CLOSE, fd, 0, 0) == -EBADF, "close dos veces");
	mira(sis(S_OPEN, "NOESTA.TXT", 0, 0) == -ENOENT, "open de uno que no est\xc3\xa1");
	mira(sis(S_OPEN, "SALUDO.TXT", 1, 0) == -EROFS, "open para escribir");
	fd = sis6(S_OPENAT, -100, (i64)"saludo.txt", 0, 0, 0, 0);
	mira(fd >= 3, "openat (sin mirar may\xc3\xbasculas)");
	mira(sis(S_IOCTL, fd, 0x5413, t) == -ENOTTY, "ioctl de un archivo (no es una terminal)");
	iov[0] = (u64)"  writev: "; iov[1] = 10;
	iov[2] = (u64)"en tres "; iov[3] = 8;
	iov[4] = (u64)"trozos\n"; iov[5] = 7;
	mira(sis(S_WRITEV, 1, iov, 3) == 25, "writev");
	mira(sis(S_YIELD, 0, 0, 0) == 0, "sched_yield");
	mira(sis(400, 0, 0, 0) == -ENOSYS, "una llamada que no existe");
	for (i = 1; i <= 1000; i++) d += 1.0 / (double)(i * (i + 1));
	pon("  coma flotante (SSE): la suma de 1/(n(n+1)) hasta 1000, por un mill\xc3\xb3n: "); pon_n((i64)(d * 1000000.0)); pon("\n");
	mira((i64)(d * 1000000.0) == 999000, "la coma flotante");
	bajos();
	if (fallos == 0) { pon("HOLA: todo bien ("); pon_n(pruebas); pon(" pruebas)\n"); }
	else { pon("HOLA: "); pon_n(fallos); pon(" MAL\n"); }
	return fallos;
}
