/* sys/malloc.h - (CAPA-BSD) malloc(9) y free(9) de OpenBSD (con el tipo y,
 * en free, el tamaño).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_SYS_MALLOC_H_
#define _HISPA_BSD_SYS_MALLOC_H_
#include <sys/types.h>
#define M_WAITOK 0x0001
#define M_NOWAIT 0x0002
#define M_CANFAIL 0x0004
#define M_ZERO 0x0008
#define M_DEVBUF 2
#define M_TEMP 127
void *malloc(size_t, int, int);
void *mallocarray(size_t, size_t, int, int);
void free(void *, int, size_t);
#endif
