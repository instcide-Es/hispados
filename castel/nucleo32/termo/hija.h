/* hija.h - (TERMO) lo que comparten el Termómetro y sus tareas hijas
 * (TERMO.BIN /MIDE, /RAM y /DISCO) para hablarse por archivos de TERMO
 * (MIDE.EST, RAM.EST, DISCOS.EST y los resultados).
 *
 * El MSI GT80 (20/12/2026, 1.2.1, una memoria USB lenta: 8,5 MB/s y atascos
 * de 2 a 8 s al escribir): «Rendimiento ... no ha dicho nada en 5 minutos: se
 * da por perdida», con la medida acabada y en RENDIMIE.TXT desde hacía dos
 * minutos. La FAT del núcleo no deja abrir para escribir un archivo que otro
 * tiene abierto (EN_USO), y el Termómetro abre el .EST cada 2 s para leerlo:
 * con la memoria lenta lo tiene abierto mucho rato, la hija topaba con él y
 * su aviso (también el último, «Hecho») se perdía sin decir nada. Ahora:
 *  - la hija insiste (hija_escribe): lo que va diciendo, hasta 1 s; lo
 *    último y los resultados, hasta 1 min;
 *  - el Termómetro mira además si la hija sigue viva (hija_viva): acabada
 *    sin su aviso, se mira si dejó el resultado, y se usa.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HIJA_H
#define HIJA_H

#define HIJA_EN_USO 0xFFFFFFF6u	/* (fat.cas) está abierto por otro */
#define HIJA_PASO 10		/* (décimas de s) lo que insiste con lo que va diciendo */
#define HIJA_FIN 600		/* y con lo último y los resultados */

/* crea el archivo con eso, insistiendo hasta «decimas» décimas de segundo si
 * otro lo tiene abierto (con «todo», también con cualquier otro fallo: lo
 * que no se puede perder). 1 si ha quedado escrito */
static int hija_escribe(const char *ruta, const void *t, u32 n, u32 hz, u32 decimas, int todo) __attribute__((unused));
static int hija_escribe(const char *ruta, const void *t, u32 n, u32 hz, u32 decimas, int todo)
{
	u32 paso = hz >= 10 ? hz / 10 : 1, k;

	for (k = 0;; k++) {
		u32 m = sc(SC_ABRIR, (u32)ruta, PARA_CREAR, 0);

		if (!ES_ERROR(m)) {
			u32 x = sc(SC_ESCRIBIR_ARCHIVO, m, (u32)t, n), c = sc(SC_CERRAR, m, 0, 0);

			if (x == n && !ES_ERROR(c))
				return 1;
			if (!todo)
				return 0;
		} else if (m != HIJA_EN_USO && !todo)
			return 0;
		if (k >= decimas)
			return 0;
		sc(SC_DORMIR, paso, 0, 0);
	}
}

/* ¿sigue viva la tarea «id» (lo que dio SC_LANZAR_SUELTO)? 1 sí, 0 no (ha
 * acabado: todo lo que escribió está ya cerrado), -1 no se sabe (un núcleo
 * de antes de la llamada 224 con 7, la de «en qué se va el procesador») */
static int hija_viva(u32 id) __attribute__((unused));
static int hija_viva(u32 id)
{
	static struct {
		u32 c[8];	/* (c[5]: los tics) */
		struct { u32 id, tics, estado; char nombre[12]; } t[32];
	} u;
	u32 r, i;

	u.c[5] = 0;
	r = sc(224, 7, (u32)&u, sizeof u);
	if (ES_ERROR(r) || r > 32 || u.c[5] == 0)
		return -1;
	for (i = 0; i < r; i++)
		if (u.t[i].id == id)
			return 1;
	return 0;
}

/* lo que mide un archivo (0 si no está o no se puede abrir ahora) */
static u32 hija_mide_archivo(const char *ruta) __attribute__((unused));
static u32 hija_mide_archivo(const char *ruta)
{
	u32 m = sc(SC_ABRIR, (u32)ruta, PARA_LEER, 0), n;

	if (ES_ERROR(m))
		return 0;
	n = sc(SC_MOVER, m, 0, 2);
	sc(SC_CERRAR, m, 0, 0);
	return ES_ERROR(n) ? 0 : n;
}
#endif
