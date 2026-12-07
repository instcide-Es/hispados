/* sys/time.h - (CAPA-BSD) la hora desde el arranque.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_SYS_TIME_H_
#define _HISPA_BSD_SYS_TIME_H_
#include <sys/types.h>
struct timeval { time_t tv_sec; long tv_usec; };
struct timespec { time_t tv_sec; long tv_nsec; };
void microuptime(struct timeval *);
void getmicrouptime(struct timeval *);
#endif
