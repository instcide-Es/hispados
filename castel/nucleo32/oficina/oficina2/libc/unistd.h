/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/libc: la biblioteca de C pequeña de la oficina 2 de
 * Hispa-Pentium (libc_pentium.c), sobre so.h. */
#ifndef OFI2_UNISTD_H
#define OFI2_UNISTD_H
#include <stddef.h>
#define R_OK 4
#define W_OK 2
#define F_OK 0
int getpid(void);
int getuid(void);
int unlink(const char *);
int access(const char *, int);
#endif
