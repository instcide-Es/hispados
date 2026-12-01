/* tp_pentium.c - (TABLETA) lo de tp.h en Hispa-Pentium: las llamadas 260 a
 * 263 del núcleo (tecladop.cas) y la 174 (los ajustes), con int 0x80.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "tp.h"

#define ES_ERROR(r) ((u32)(r) >= 0xFFFFFFF0u)

static u32 llamada(u32 n, u32 a, u32 b, u32 c)
{
	u32 r;

	__asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory");
	return r;
}

int tp_estado(int d[TP_N])
{
	return ES_ERROR(llamada(261, 0, (u32)d, 0)) ? -1 : 0;
}

int tp_teclea(u32 k)
{
	return ES_ERROR(llamada(262, k, 0, 0)) ? -1 : 0;
}

int tp_ventana_nueva(int alto)
{
	u32 v = llamada(263, 0, (u32)alto, 0);

	return ES_ERROR(v) ? 0 : (int)v;
}

void tp_ventana_ve(int si)
{
	llamada(263, 1, si ? 1 : 0, 0);
}

void tp_ventana_alto(int alto)
{
	llamada(263, 2, (u32)alto, 0);
}

u32 tp_ajuste(u32 k)
{
	return llamada(174, k, 0xFFFFFFFFu, 0);
}
