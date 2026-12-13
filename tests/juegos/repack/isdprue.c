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
int WINAPI lstrlenA(const char *);
u32 WINAPI CharUpperBuffA(char *, u32);
static HANDLE yo;
static int pasos;
/* (0.8.27, RENDIMIENTO) el reloj, para medir la extracción de un .arc
 * grande (haz_arc_grande.py): cada 4 MB leídos del archivo, cuánto lleva */
static u32 t0, mb_visto, mb_escrito, t_ultimo, peor;
/* (0.8.27) las llamadas a WIN32 desde la función de vuelta (como el guion
 * de Inno, al que ISDone llama desde aquí mismo y que llama a KERNEL32 y a
 * USER32) y las que no han dado lo que debían */
static u32 v_llamadas, v_mal, v_tics;
/* unas cuantas de las nuestras: sin cerrojo (GetTickCount, Get/SetLastError)
 * y por el trampolín del cerrojo grande (lstrlenA, GetModuleHandleA,
 * GetModuleFileNameA, CharUpperBuffA de USER32). Da cuántas van mal */
static u32 como_inno(const char *que)
{
	char m[300];
	u32 mal = 0, t = GetTickCount(), n;
	if ((i32)(t - v_tics) < 0)
		mal++;
	v_tics = t;
	if (lstrlenA(que) != (int)strlen(que))
		mal++;
	if (!GetModuleHandleA(0))
		mal++;
	n = GetModuleFileNameA(yo, m, sizeof m);
	if (n < 12 || strcmp(m + n - 12, "\\ISDPRUE.DLL"))
		mal++;
	strcpy(m, "vuelta");
	if (CharUpperBuffA(m, 6) != 6 || strcmp(m, "VUELTA"))
		mal++;
	SetLastError(1234);
	if (GetLastError() != 1234)
		mal++;
	return mal;
}
/* la suma de su sección de código (con los saltos a lo importado, «jmp
 * [iat]»): nadie tiene que escribir ahí */
static u32 suma_codigo(void)
{
	u8 *p = (u8 *)yo, *s = p + *(u32 *)(p + 0x3C) + 24 + *(u16 *)(p + *(u32 *)(p + 0x3C) + 20);
	u32 k, x = 0, va = *(u32 *)(s + 12), n = *(u32 *)(s + 8);
	for (k = 0; k < n; k++)
		x = x * 31 + p[va + k];
	return x;
}
/* lo que llama FreeArcExtract: «total», «filename», «read», «write», «error»... */
static int WINAPI paso(const char *que, int a, int b, const char *t)
{
	if (pasos++ < 12)
		printf("isd_paso: %s %d %s\n", que, a, !strcmp(que, "filename") || !strcmp(que, "error") ? t : "-");
	v_llamadas++;
	v_mal += como_inno(que);
	if (!strcmp(que, "write") && a > (int)mb_escrito)
		mb_escrito = a;
	if (!strcmp(que, "read") && a >= (int)mb_visto + 4) {
		u32 ahora = GetTickCount();
		if (ahora - t_ultimo > peor)
			peor = ahora - t_ultimo;
		mb_visto = a - a % 4;
		printf("isd_avance: %u MB leidos, %u MB escritos, %u ms\n", mb_visto, mb_escrito, ahora - t0);
		t_ultimo = ahora;
	}
	fflush(stdout);
	return 0;
}
typedef int (*FAE)(void *, ...);
int WINAPI Extrae(const char *arc, const char *dest)
{
	char r[300], dp[300];
	u32 n, k, suma, tam = *(u32 *)((u8 *)yo + *(u32 *)((u8 *)yo + 0x3C) + 24 + 56), despues;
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
	fflush(stdout);
	suma = suma_codigo();
	t0 = t_ultimo = v_tics = GetTickCount();
	x = f((void *)paso, "x", "-o+", dp, "--", arc, (char *)0);
	printf("isd_extrae: %d\n", x);
	fflush(stdout);
	printf("isd_tiempo: %u ms, %u MB escritos, el peor tramo de 4 MB leidos %u ms\n", GetTickCount() - t0, mb_escrito, peor);
	/* (0.8.27) y después de volver de FreeArcExtract, las mismas (aquí
	 * fallaba un GetTickCount: «al leer de 0x208c», su salto pisado por el
	 * fflush(stdout) de la función de vuelta, que tomaba por FILE los
	 * saltos de la DLL: j.h y elf2pe.py) */
	despues = como_inno("despues") + (GetProcAddress(h, "FreeArcExtract") != (void *)f);
	printf("isd_vuelta: %s llamadas a WIN32 desde la funcion de vuelta, %u mal; despues, %u mal; su codigo, %s; stdout, %s\n",
	       v_llamadas ? "con" : "sin", v_mal, despues, suma_codigo() == suma ? "intacto" : "PISADO",
	       (u32)stdout - (u32)yo < tam ? "DENTRO DE LA DLL" : "el de MSVCRT");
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
