/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/libc: la biblioteca de C pequeña de la oficina 2 de
 * Hispa-Pentium (libc_pentium.c), sobre so.h. */
#ifndef OFI2_STAT_H
#define OFI2_STAT_H
struct stat { int st_mode; long st_size; };
#define S_ISDIR(m) ((m) == 2)
#define S_ISREG(m) ((m) == 1)
int stat(const char *, struct stat *);
int mkdir(const char *, int);
#endif
