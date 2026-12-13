/* sys.c - WIN32.BIN: las llamadas al sistema de Hispa-Pentium (int 0x80,
 * docs/PENTIUM.md sección 6), con los punteros pasados a direcciones de
 * verdad (LIN): los segmentos de WIN32.BIN tienen base 0x40000000.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "w32.h"

void sys_salir(u32 c)
{
	for (;;)
		sc(2, c, 0, 0);
}
u32 sys_escribir(const void *p, u32 n) { return sc(1, LIN(p), n, 0); }
u32 sys_tics(void) { return sc(4, 0, 0, 0); }
/* (JUEGOS) las que esperan sueltan el cerrojo grande mientras tanto (hilos.c) */
void sys_dormir(u32 t) { u32 n = gc_suelta_todo(); sc(3, t, 0, 0); gc_retoma(n); }
u32 sys_tarea(void) { return sc(5, 0, 0, 0); }
u32 sys_tecla(int espera)
{
	u32 n, r;
	if (!espera)
		return sc(6, 1, 0, 0);
	n = gc_suelta_todo();
	r = sc(6, 0, 0, 0);
	gc_retoma(n);
	return r;
}
u32 sys_abrir(const char *nombre, u32 modo) { return sc(7, LIN(nombre), modo, 0); }
u32 sys_leer(u32 m, void *d, u32 n) { return sc(8, m, LIN(d), n); }
u32 sys_escribir_archivo(u32 m, const void *p, u32 n) { return sc(18, m, LIN(p), n); }
void sys_cerrar(u32 m) { sc(9, m, 0, 0); }
u32 sys_mover(u32 m, i32 cuanto, u32 origen) { return sc(19, m, (u32)cuanto, origen); }
/* (0.8.29, ARCHIVOS GRANDES) a la posición «pos» desde el principio, sin
 * signo: la llamada 19 toma el desplazamiento con signo (más de 2 GB desde
 * el principio sería «antes del principio»), así que lo de 2 GB en adelante
 * va en dos pasos (2 GB - 1 desde el principio y el resto desde ahí). El
 * núcleo lleva las posiciones en 32 bits sin signo, hasta 0xFFFFFFEF. */
u32 sys_mover_a(u32 m, u32 pos)
{
	u32 r;
	if (pos < 0x80000000u)
		return sc(19, m, pos, 0);
	r = sc(19, m, 0x7FFFFFFFu, 0);
	if (ES_ERROR(r))
		return r;
	return sc(19, m, pos - 0x7FFFFFFFu, 1);
}
u32 sys_cortar(u32 m) { return sc(20, m, 0, 0); }
u32 sys_largo(u32 m) { return sc(13, m, 0, 0); }
u32 sys_entrada_larga(u32 m, Entrada *e, char *largo) { return sc(28, m, LIN(e), LIN(largo)); }
u32 sys_argumentos(char *d, u32 cabe) { return sc(14, LIN(d), cabe, 0); }
u32 sys_dato(u32 cual) { return sc(15, cual, 0, 0); }
u32 sys_borrar(const char *n) { return sc(21, LIN(n), 0, 0); }
u32 sys_renombrar(const char *a, const char *b) { return sc(22, LIN(a), LIN(b), 0); }
u32 sys_crear_carpeta(const char *n) { return sc(23, LIN(n), 0, 0); }
u32 sys_borrar_carpeta(const char *n) { return sc(24, LIN(n), 0, 0); }
u32 sys_cambiar_carpeta(const char *n) { return sc(25, LIN(n), 0, 0); }
u32 sys_carpeta_actual(char *d, u32 cabe) { return sc(26, LIN(d), cabe, 0); }
u32 sys_unidad(u32 letra) { return sc(42, letra, 0, 0); }
u32 sys_lanzar(const char *n, const char *args, int suelto)
{
	u32 k = suelto ? 0 : gc_suelta_todo(), r;
	r = sc(suelto ? 41 : 10, LIN(n), args ? LIN(args) : 0, 0);
	gc_retoma(k);
	return r;
}
u32 sys_esperar(u32 t, int sin_quedarse)
{
	u32 k = sin_quedarse ? 0 : gc_suelta_todo(), r;
	r = sc(11, t, sin_quedarse ? 1 : 0, 0);
	gc_retoma(k);
	return r;
}
u32 sys_memoria(u32 dir, u32 n, int quitar) { return sc(180, LIN(dir), n, quitar ? 1 : 0); }
u32 sys_teclas(u32 *mapa) { return sc(181, LIN(mapa), 64, 0); }   /* (0.8.7) mapa: 16 u32 (64 octetos, los dos mapas) */
u32 sys_ventana_op(u32 op, u32 id, u32 dato) { return sc(182, op, id, dato); }

/* la 182, 0 y 1: lo que se pide (win32.cas, Pide_ventana) */
static struct { u32 nombre; i32 x, y, an, al; u32 marcas; } pv;

u32 sys_ventana_nueva(const char *nombre, i32 x, i32 y, i32 an, i32 al, u32 marcas)
{
	pv.nombre = LIN(nombre);
	pv.x = x; pv.y = y; pv.an = an; pv.al = al; pv.marcas = marcas;
	return sc(182, 0, 0, LIN(&pv));
}
u32 sys_cerrar_ventana(u32 v) { return sc(33, v, 0, 0); }
u32 sys_titulo(u32 v, const char *t) { return sc(36, v, LIN(t), 0); }
u32 sys_suceso(u32 v, Suceso *s) { return sc(35, v, LIN(s), 0); }

/* ---- (MULTIMEDIA) la llamada 250 ---- */
int sys_mm(void)
{
	static int hay = -1;
	if (hay < 0)
		hay = !ES_ERROR(sc(250, 0, 0, 0));
	return hay;
}
u64 sys_reloj_us(void)
{
	u32 v[2];
	sc(250, 0, LIN(v), 0);
	return ((u64)v[1] << 32) | v[0];
}
void sys_dormir_us(u32 us)
{
	u32 n = gc_suelta_todo();
	sc(250, 1, us, 0);
	gc_retoma(n);
}
u32 sys_refresco(int componer)
{
	u32 n, r;
	if (!sys_mm())
		return 0;
	n = gc_suelta_todo();
	r = sc(250, 2, componer ? 1 : 0, 0);
	gc_retoma(n);
	return ES_ERROR(r) ? 0 : r;
}
u32 sys_info_refresco(u32 *d)
{
	if (!sys_mm())
		return 0;
	return sc(250, 3, LIN(d), 0) == 1;
}
u32 sys_sucesos_mm(u32 *desde, SucesoMM *d, u32 caben, u32 *perdidos)
{
	u32 p[4], r;
	if (!sys_mm())
		return 0;
	p[0] = *desde;
	p[1] = caben;
	p[2] = LIN(d);
	p[3] = 0;
	r = sc(250, 4, LIN(p), 0);
	if (ES_ERROR(r))
		return 0;
	*desde = p[0];
	if (perdidos)
		*perdidos = p[3];
	return r;
}
u32 sys_suceso_hora(u32 v, Suceso *s, u64 *hora_us)
{
	u32 t[6], r;
	if (!sys_mm()) {
		r = sys_suceso(v, s);
		*hora_us = (u64)sys_tics() * 10000;
		return r;
	}
	r = sc(35, v, LIN(t), 2);
	if (r == 1) {
		s->clase = t[0];
		s->a = t[1];
		s->b = t[2];
		s->c = t[3];
		*hora_us = ((u64)t[5] << 32) | t[4];
	}
	return r;
}

static Orden ord;
u32 sys_mapa(u32 v, i32 x, i32 y, i32 an, i32 al, const u32 *puntos)
{
	ord.op = 7;
	ord.x = x; ord.y = y; ord.ancho = an; ord.alto = al;
	ord.datos = LIN(puntos);
	return sc(34, v, LIN(&ord), 0);
}

static struct { i32 x, y; u32 opciones, inactivas, etiqueta; } pm;
u32 sys_menu(u32 v, i32 x, i32 y, const char *opciones, u32 inactivas, u32 etiqueta)
{
	u32 n, r;
	pm.x = x; pm.y = y; pm.opciones = LIN(opciones); pm.inactivas = inactivas; pm.etiqueta = etiqueta;
	n = gc_suelta_todo();           /* (JUEGOS) el menú espera a que se elija */
	r = sc(39, v, LIN(&pm), 0);
	gc_retoma(n);
	return r;
}
u32 sys_portapapeles(u32 que, void *p, u32 n) { return sc(40, que, p ? LIN(p) : 0, n); }
void sys_serie(const char *t) { sc(61, LIN(t), strlen(t), 0); }
u32 sys_atender_corte(int si) { return sc(29, si ? 1 : 0, 0, 0); }
u32 sys_hay_corte(void) { return sc(30, 0, 0, 0); }
