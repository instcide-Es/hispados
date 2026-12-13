/* ISDPRUE.DLL - (REPACK) hace con unarc.dll lo mismo que ISDone.dll de los
 * instaladores «repack» de Inno Setup: la busca junto a sí misma (su ruta,
 * con GetModuleFileName de su HINSTANCE, el que le da su DllMain), la carga
 * con LoadLibrary, saca FreeArcExtract y UnloadDLL con GetProcAddress y
 * extrae con FreeArcExtract (cdecl, con sus órdenes como las de la línea de
 * unarc y una función a la que llama por cada paso). La carga el programa
 * de prueba como Inno («files:», desde la carpeta temporal, con
 * LoadLibraryEx y LOAD_WITH_ALTERED_SEARCH_PATH). Código propio, hecho con
 * lo que dice de unarc.dll la documentación de FreeArc (unarcdll.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../j.h"
#define TRUE 1
static HANDLE yo;
static int pasos;
/* (0.8.27, RENDIMIENTO) el reloj, para medir la extracción de un .arc
 * grande (haz_arc_grande.py): cada 4 MB leídos del archivo, cuánto lleva */
static u32 t0, mb_visto, mb_escrito, t_ultimo, peor;
static unsigned long long tsc0;
static u32 tsc_ms;      /* los ciclos de 1 ms, /16384 */
static u32 mseg(void)
{
	unsigned long long t;
	__asm__ volatile("rdtsc" : "=A"(t));
	return tsc_ms ? (u32)((t - tsc0) >> 14) / tsc_ms : 0;
}
/* lo que llama FreeArcExtract: «total», «filename», «read», «write», «error»... */
static int WINAPI paso(const char *que, int a, int b, const char *t)
{
	if (pasos++ < 12)
		printf("isd_paso: %s %d %s\n", que, a, !strcmp(que, "filename") || !strcmp(que, "error") ? t : "-");
	if (!strcmp(que, "write") && a > (int)mb_escrito)
		mb_escrito = a;
	if (!strcmp(que, "read") && a >= (int)mb_visto + 4) {
		/* (el reloj del procesador, sin llamar a WIN32 desde aquí: ver
		 * WIN32.md, «Una llamada desde la función de vuelta») */
		u32 ahora = mseg();
		if (ahora - t_ultimo > peor)
			peor = ahora - t_ultimo;
		mb_visto = a - a % 4;
		printf("isd_avance: %u MB leidos, %u MB escritos, %u ms\n", mb_visto, mb_escrito, ahora - t0);
		fflush(stdout);
		t_ultimo = ahora;
	}
	return 0;
}
typedef int (*FAE)(void *, ...);
int WINAPI Extrae(const char *arc, const char *dest)
{
	char r[300], dp[300];
	u32 n, k;
	HANDLE h;
	FAE f;
	void *u;
	int x;
	n = GetModuleFileNameA(yo, r, sizeof r);
	for (k = n; k && r[k - 1] != '\\'; k--)
		;
	strcpy(r + k, "unarc.dll");
	h = LoadLibraryA(r);
	f = (FAE)GetProcAddress(h, "FreeArcExtract");
	u = GetProcAddress(h, "UnloadDLL");
	printf("isd_carga: %s %s %s\n", h ? "si" : "no", f ? "FreeArcExtract" : "-", u ? "UnloadDLL" : "-");
	if (!f)
		return -100;
	sprintf(dp, "-dp%s", dest);
	{
		/* los ciclos de un milisegundo: los de 200 ms de GetTickCount */
		unsigned long long a, b;
		u32 g = GetTickCount(), h;
		while ((h = GetTickCount()) == g)
			;
		__asm__ volatile("rdtsc" : "=A"(a));
		while (GetTickCount() - h < 200)
			;
		__asm__ volatile("rdtsc" : "=A"(b));
		tsc_ms = ((u32)(b - a) / (GetTickCount() - h)) >> 14;
		tsc0 = b;
	}
	t0 = t_ultimo = 0;
	x = f((void *)paso, "x", "-o+", dp, "--", arc, (char *)0);
	printf("isd_extrae: %d\n", x);
	fflush(stdout);
	printf("isd_tiempo: %u ms, %u MB escritos, el peor tramo de 4 MB leidos %u ms\n", mseg(), mb_escrito, peor);
	fflush(stdout);
	return x;
}
BOOL WINAPI DllMain(HANDLE h, u32 r, void *x)
{
	(void)x;
	if (r == 1)
		yo = h;
	return TRUE;
}
