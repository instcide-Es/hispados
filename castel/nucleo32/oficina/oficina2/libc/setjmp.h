/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/libc: la biblioteca de C pequeña de la oficina 2 de
 * Hispa-Pentium (libc_pentium.c), sobre so.h. */
#ifndef OFI2_SETJMP_H
#define OFI2_SETJMP_H
/* (el salto de so_pentium.c: so_marca y so_salta) */
typedef unsigned int jmp_buf[8];
int so_marca(jmp_buf s) __attribute__((returns_twice));
void so_salta(jmp_buf s, int v) __attribute__((noreturn));
#define setjmp(s) so_marca(s)
#define longjmp(s, v) so_salta(s, v)
#endif
