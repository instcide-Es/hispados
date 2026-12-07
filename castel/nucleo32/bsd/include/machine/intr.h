/* machine/intr.h - (CAPA-BSD) las prioridades de interrupción. Aquí no
 * hay: las interrupciones del aparato se atienden por sondeo (bsd_tic).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_MACHINE_INTR_H_
#define _HISPA_BSD_MACHINE_INTR_H_
#define IPL_NONE 0
#define IPL_BIO 3
#define IPL_NET 4
#define IPL_TTY 5
#define IPL_VM 6
#define IPL_AUDIO 7
#define IPL_CLOCK 8
#define IPL_HIGH 9
#define IPL_MPSAFE 0x100
static inline int splraise(int s) { (void)s; return 0; }
#define splbio() 0
#define splnet() 0
#define spltty() 0
#define splvm() 0
#define splaudio() 0
#define splclock() 0
#define splhigh() 0
#define splsoftnet() 0
#define spl0() 0
#define splx(s) ((void)(s))
#define splassert(i) do { } while (0)
#endif
