/* anfitrion.c - lo que en Hispa da tls/libc.c, para las pruebas en el anfitrión.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdarg.h>
int formatear(char *d, int cabe, const char *p, ...)
{
	va_list va;
	int r;
	va_start(va, p);
	r = vsnprintf(d, (size_t)cabe, p, va);
	va_end(va);
	return r < cabe ? r : cabe - 1;
}
