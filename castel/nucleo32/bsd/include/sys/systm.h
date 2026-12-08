/* sys/systm.h - (CAPA-BSD) lo que un controlador de BSD usa del núcleo:
 * escribir (va al registro del servicio), los textos, la memoria, las
 * esperas. Los nombres los resuelve el cargador de módulos (bsd/modulo.c)
 * contra la tabla de la capa (bsd/exporta.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_SYS_SYSTM_H_
#define _HISPA_BSD_SYS_SYSTM_H_
#include <sys/types.h>
#include <sys/time.h>

int printf(const char *, ...) __attribute__((__format__(__printf__, 1, 2)));
int snprintf(char *, size_t, const char *, ...) __attribute__((__format__(__printf__, 3, 4)));
int vsnprintf(char *, size_t, const char *, va_list);
void panic(const char *, ...) __dead;
void log(int, const char *, ...);

void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
size_t strlen(const char *);
int strcmp(const char *, const char *);
int strncmp(const char *, const char *, size_t);
size_t strlcpy(char *, const char *, size_t);
size_t strlcat(char *, const char *, size_t);
#define bzero(p, n) memset((p), 0, (n))
#define bcopy(o, d, n) memmove((d), (o), (n))
#define bcmp(a, b, n) memcmp((a), (b), (n))
#define explicit_bzero(p, n) memset((p), 0, (n))

void delay(int);			/* microsegundos, espera ocupada */
#define DELAY(n) delay(n)
int tsleep(const void *, int, const char *, int);
int tsleep_nsec(const void *, int, const char *, uint64_t);
void wakeup(const void *);
#define MSEC_TO_NSEC(ms) ((uint64_t)(ms) * 1000000ULL)
#define USEC_TO_NSEC(us) ((uint64_t)(us) * 1000ULL)
#define SEC_TO_NSEC(s) ((uint64_t)(s) * 1000000000ULL)

extern int hz;				/* los tics por segundo que ve BSD (100) */
extern volatile int ticks;
extern int cold;

#define KASSERT(c) do { if (!(c)) panic("KASSERT: %s (%s:%d)", #c, __FILE__, __LINE__); } while (0)
#define KASSERTMSG(c, ...) KASSERT(c)
#define KDASSERT(c) do { } while (0)
#define assertwaitok() do { } while (0)
#define LOG_ERR 3
#define LOG_INFO 6

/* el microcódigo del fabricante: de la carpeta \FIRMWARE del usuario,
 * nunca de la imagen de Hispa (bsd/LEEME.md) */
int loadfirmware(const char *, u_char **, size_t *);
#endif
