/* sys/timeout.h - (CAPA-BSD) timeout(9): una función para dentro de un
 * rato. Las lanza bsd_tic() (bsd/nucleo.c) desde el bucle del servicio.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_SYS_TIMEOUT_H_
#define _HISPA_BSD_SYS_TIMEOUT_H_
#include <sys/types.h>
struct timeout {
	struct timeout *to_sig;
	void (*to_func)(void *);
	void *to_arg;
	uint64_t to_cuando;		/* en microsegundos del reloj del sistema */
	int to_flags;
};
#define TIMEOUT_ONQUEUE 2
#define TIMEOUT_INITIALIZED 4
void timeout_set(struct timeout *, void (*)(void *), void *);
int timeout_add(struct timeout *, int);
int timeout_add_sec(struct timeout *, int);
int timeout_add_msec(struct timeout *, uint64_t);
int timeout_add_usec(struct timeout *, uint64_t);
int timeout_add_nsec(struct timeout *, uint64_t);
int timeout_del(struct timeout *);
#define timeout_pending(to) ((to)->to_flags & TIMEOUT_ONQUEUE)
#define timeout_initialized(to) ((to)->to_flags & TIMEOUT_INITIALIZED)
#endif
