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
/* lo que llama FreeArcExtract: «total», «filename», «read», «write», «error»... */
static int WINAPI paso(const char *que, int a, int b, const char *t)
{
	if (pasos++ < 12)
		printf("isd_paso: %s %d %s\n", que, a, !strcmp(que, "filename") || !strcmp(que, "error") ? t : "-");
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
	x = f((void *)paso, "x", "-o+", dp, "--", arc, (char *)0);
	printf("isd_extrae: %d\n", x);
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
