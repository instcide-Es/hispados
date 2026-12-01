/* cod/config.h - lo que LAME (terceros/lame, LGPL-2.0+) pregunta a su
 * «configure», para el Reproductor de Hispa-Pentium y del anfitrión: el C de
 * siempre (inc/ en Pentium, la libc de Linux en el anfitrión), sin el
 * decodificador (mpglib) ni lo de SSE (el Pentium de verdad no lo tiene).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef REPRO_LAME_CONFIG_H
#define REPRO_LAME_CONFIG_H
#define STDC_HEADERS 1
#define HAVE_STDINT_H 1
#define HAVE_LIMITS_H 1
#define HAVE_STRCHR 1
#define HAVE_MEMCPY 1
#define TAKEHIRO_IEEE754_HACK 1
#define USE_FAST_LOG 1
#define DECODE_ON_THE_FLY 0
#define PACKAGE "lame"
#define VERSION "3.100"
#define SIZEOF_SHORT 2
#define SIZEOF_INT 4
#define SIZEOF_LONG 4
#define SIZEOF_FLOAT 4
#define SIZEOF_DOUBLE 8
#define HAVE_INT8_T 1
#define HAVE_INT16_T 1
#define HAVE_INT32_T 1
#define HAVE_INT64_T 1
#define HAVE_UINT8_T 1
#define HAVE_UINT16_T 1
#define HAVE_UINT32_T 1
#define HAVE_UINT64_T 1
#define A_UINT32_T unsigned int
#define A_UINT64_T unsigned long long
#define ieee754_float32_t float
#endif
