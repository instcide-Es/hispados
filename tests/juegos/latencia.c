/* LATENCIA.EXE - (0.8.27) lo que espera otro programa por el disco mientras
 * uno trabaja mucho con él (el ratón congelado de Carlos: el escritorio
 * esperaba al cerrojo de los archivos lo que tardaba en escribirse un trozo
 * de 8 MB de unarc.dll).
 *
 *   LATENCIA ARCHIVO PROGRAMA [ARGUMENTOS...]
 *
 * Lanza PROGRAMA (CreateProcess, sin esperar) y, mientras corre, cada 20 ms
 * abre ARCHIVO, lee sus primeros 4 K y lo cierra, como el escritorio al
 * abrir el menú Inicio (sus accesos e iconos). Al acabar el programa dice
 * cuántas veces lo ha hecho, lo que más ha tardado una y la suma de lo que
 * ha pasado de 1 s:
 *   latencia: N lecturas, la peor X ms, Y por encima de 1 s, el programa acabo con C
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "j.h"

typedef struct { u32 cb; char *r, *escritorio, *titulo; u32 x, y, an, al, cx, cy, relleno, fl; u16 ver, r2; void *r3; HANDLE ent, sal, err; } SI;
typedef struct { HANDLE proceso, hilo; u32 pid, tid; } PI;
BOOL WINAPI CreateProcessA(const char *, char *, void *, void *, BOOL, u32, void *, const char *, SI *, PI *);
BOOL WINAPI GetExitCodeProcess(HANDLE, u32 *);
char *strcat(char *, const char *);

int main(int argc, char **argv)
{
	static char linea[600], buf[4096];
	SI si;
	PI pi;
	u32 n = 0, peor = 0, lentas = 0, c = 0, k;
	int i;
	if (argc < 3) {
		printf("uso: LATENCIA ARCHIVO PROGRAMA [ARGUMENTOS...]\n");
		return 1;
	}
	linea[0] = 0;
	for (i = 2; i < argc; i++) {
		if (i > 2)
			strcat(linea, " ");
		strcat(linea, argv[i]);
	}
	memset(&si, 0, sizeof si);
	si.cb = sizeof si;
	memset(&pi, 0, sizeof pi);
	if (!CreateProcessA(0, linea, 0, 0, 0, 0, 0, 0, &si, &pi)) {
		printf("latencia: no se ha podido lanzar %s\n", linea);
		return 2;
	}
	while (WaitForSingleObject(pi.proceso, 20) != 0) {
		u32 t = GetTickCount(), d;
		HANDLE h = CreateFileA(argv[1], 0x80000000u, 1, 0, 3, 0, 0);
		if (h != (HANDLE)-1) {
			ReadFile(h, buf, sizeof buf, &k, 0);
			CloseHandle(h);
		}
		d = GetTickCount() - t;
		n++;
		if (d > peor)
			peor = d;
		if (d > 1000)
			lentas++;
	}
	GetExitCodeProcess(pi.proceso, &c);
	printf("latencia: %u lecturas, la peor %u ms, %u por encima de 1 s, el programa acabo con %u\n", n, peor, lentas, c);
	fflush(stdout);
	return 0;
}
