/* sys/param.h - (CAPA-BSD) lo general del núcleo de BSD visto desde un
 * controlador. Escrito para Hispa-Pentium.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_SYS_PARAM_H_
#define _HISPA_BSD_SYS_PARAM_H_
#include <sys/types.h>
#include <sys/errno.h>

#define _KERNEL 1
#define PAGE_SHIFT 12
#define PAGE_SIZE 4096
#define PAGE_MASK (PAGE_SIZE - 1)
#define NBPG PAGE_SIZE
#define MAXPATHLEN 1024
#define LITTLE_ENDIAN 1234
#define BIG_ENDIAN 4321
#define BYTE_ORDER LITTLE_ENDIAN
#define _LITTLE_ENDIAN 1234
#define _BIG_ENDIAN 4321
#define _BYTE_ORDER _LITTLE_ENDIAN

#define nitems(_a) (sizeof((_a)) / sizeof((_a)[0]))
#define howmany(x, y) (((x) + ((y) - 1)) / (y))
#define roundup(x, y) ((((x) + ((y) - 1)) / (y)) * (y))
#define rounddown(x, y) (((x) / (y)) * (y))
#define round_page(x) (((x) + PAGE_MASK) & ~PAGE_MASK)
#define trunc_page(x) ((x) & ~PAGE_MASK)
#define powerof2(x) ((((x) - 1) & (x)) == 0)
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#define ISSET(t, f) ((t) & (f))
#define SET(t, f) ((t) |= (f))
#define CLR(t, f) ((t) &= ~(f))

#define htole16(x) ((uint16_t)(x))
#define htole32(x) ((uint32_t)(x))
#define letoh16(x) ((uint16_t)(x))
#define letoh32(x) ((uint32_t)(x))
#define le16toh(x) ((uint16_t)(x))
#define le32toh(x) ((uint32_t)(x))
#define swap16(x) __builtin_bswap16(x)
#define swap32(x) __builtin_bswap32(x)
#define htobe16(x) swap16(x)
#define htobe32(x) swap32(x)
#define betoh16(x) swap16(x)
#define betoh32(x) swap32(x)

/* las prioridades de dormir (tsleep) */
#define PWAIT 32
#define PCATCH 0x100
#define INFSLP 0xffffffffffffffffULL
#endif
