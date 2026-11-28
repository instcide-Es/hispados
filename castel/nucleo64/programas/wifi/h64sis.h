/* h64sis.h - Las llamadas al sistema de Hispa-64 (las de Linux x86-64) que
 * usa WIFID, el servicio Wi-Fi, que va sin biblioteca (como Linux: el núcleo
 * Wi-Fi de wifi/ trae sus memcpy, snprintf...).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA64_H64SIS_H
#define HISPA64_H64SIS_H

static inline long sc3(long n, long a, long b, long c)
{
	long r;
	__asm__ __volatile__("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
	return r;
}

#define S_READ 0
#define S_WRITE 1
#define S_OPEN 2
#define S_CLOSE 3
#define S_LSEEK 8
#define S_NANOSLEEP 35
#define S_GETPID 39
#define S_EXIT 60
#define S_FSYNC 74
#define S_RENAME 82
#define S_MKDIR 83
#define S_UNLINK 87
#define S_GETDENTS64 217
#define S_CLOCK_GETTIME 228
#define S_GETRANDOM 318

#define O_RDONLY 0
#define O_WRONLY 1
#define O_CREAT 0x40
#define O_TRUNC 0x200
#define O_APPEND 0x400
#define O_DIRECTORY 0x10000

static inline long s_open(const char *r, long marcas, long modo) { return sc3(S_OPEN, (long)r, marcas, modo); }
static inline long s_read(long fd, void *d, long n) { return sc3(S_READ, fd, (long)d, n); }
static inline long s_write(long fd, const void *d, long n) { return sc3(S_WRITE, fd, (long)d, n); }
static inline long s_close(long fd) { return sc3(S_CLOSE, fd, 0, 0); }
static inline long s_lseek(long fd, long d, long desde) { return sc3(S_LSEEK, fd, d, desde); }
static inline long s_mkdir(const char *r, long modo) { return sc3(S_MKDIR, (long)r, modo, 0); }
static inline long s_rename(const char *a, const char *b) { return sc3(S_RENAME, (long)a, (long)b, 0); }
static inline long s_unlink(const char *r) { return sc3(S_UNLINK, (long)r, 0, 0); }
static inline long s_fsync(long fd) { return sc3(S_FSYNC, fd, 0, 0); }
static inline long s_getdents(long fd, void *d, long n) { return sc3(S_GETDENTS64, fd, (long)d, n); }
static inline long s_getpid(void) { return sc3(S_GETPID, 0, 0, 0); }
static inline long s_getrandom(void *d, long n) { return sc3(S_GETRANDOM, (long)d, n, 0); }
static inline void s_exit(long c) { for (;;) sc3(S_EXIT, c, 0, 0); }

struct s_tiempo { long s, ns; };
static inline unsigned long long s_ns(void)
{
	struct s_tiempo t;
	sc3(S_CLOCK_GETTIME, 1, (long)&t, 0);		/* CLOCK_MONOTONIC */
	return (unsigned long long)t.s * 1000000000ull + (unsigned long long)t.ns;
}
static inline void s_duerme_ms(long ms)
{
	struct s_tiempo t = { ms / 1000, (ms % 1000) * 1000000L };
	sc3(S_NANOSLEEP, (long)&t, 0, 0);
}

/* una entrada de getdents64 */
struct s_dirent {
	unsigned long long ino;
	long long off;
	unsigned short reclen;
	unsigned char tipo;		/* 4 carpeta, 8 archivo */
	char nombre[];
};
#endif
