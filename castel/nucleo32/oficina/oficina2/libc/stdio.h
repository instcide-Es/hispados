/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/libc: la biblioteca de C pequeña de la oficina 2 de
 * Hispa-Pentium (libc_pentium.c), sobre so.h. */
#ifndef OFI2_STDIO_H
#define OFI2_STDIO_H
#include <stddef.h>
#include <stdarg.h>
typedef struct ofi_FILE FILE;
extern FILE *stdin, *stdout, *stderr;
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
FILE *fopen(const char *ruta, const char *modo);
int fclose(FILE *f);
size_t fread(void *d, size_t t, size_t n, FILE *f);
size_t fwrite(const void *d, size_t t, size_t n, FILE *f);
char *fgets(char *d, int n, FILE *f);
int fgetc(FILE *f);
int fputs(const char *s, FILE *f);
int fputc(int c, FILE *f);
int putchar(int c);
int puts(const char *s);
int fflush(FILE *f);
int feof(FILE *f);
int ferror(FILE *f);
int fseek(FILE *f, long d, int desde);
long ftell(FILE *f);
int printf(const char *f, ...) __attribute__((format(printf, 1, 2)));
int fprintf(FILE *f, const char *fm, ...) __attribute__((format(printf, 2, 3)));
int vfprintf(FILE *f, const char *fm, va_list a);
int sprintf(char *d, const char *f, ...) __attribute__((format(printf, 2, 3)));
int snprintf(char *d, size_t n, const char *f, ...) __attribute__((format(printf, 3, 4)));
int vsnprintf(char *d, size_t n, const char *f, va_list a);
int vsprintf(char *d, const char *f, va_list a);
int sscanf(const char *s, const char *f, ...);
int remove(const char *ruta);
int rename(const char *de, const char *a);
#endif
