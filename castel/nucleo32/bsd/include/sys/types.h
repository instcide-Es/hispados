/* sys/types.h - (CAPA-BSD) los tipos que esperan los controladores de BSD
 * (docs: castel/nucleo32/bsd/LEEME.md). Escrito para Hispa-Pentium.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_SYS_TYPES_H_
#define _HISPA_BSD_SYS_TYPES_H_
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

typedef uint8_t u_int8_t;
typedef uint16_t u_int16_t;
typedef uint32_t u_int32_t;
typedef uint64_t u_int64_t;
typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;
typedef char *caddr_t;
typedef unsigned long paddr_t;
typedef unsigned long psize_t;
typedef unsigned long vaddr_t;
typedef unsigned long vsize_t;
typedef long ssize_t;
typedef int32_t pid_t;
typedef int64_t off_t;
typedef int32_t dev_t;
typedef int64_t time_t;
typedef u_char uchar;

#define __packed __attribute__((__packed__))
#define __aligned(x) __attribute__((__aligned__(x)))
#define __unused __attribute__((__unused__))
#define __dead __attribute__((__noreturn__))
#ifndef __inline
#define __inline inline
#endif
#define __BEGIN_DECLS
#define __END_DECLS
#endif
