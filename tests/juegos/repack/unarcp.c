/* UNARC.DLL de mentira - (REPACK) la de la prueba, sin bajar nada: exporta
 * lo mismo que la de FreeArc (FreeArcExtract y UnloadDLL) y hace lo que hace
 * ella al cargarse y al extraer, en pequeño:
 *  - su DllMain carga los códecs cls-*.dll de su carpeta (LoadLibrary dentro
 *    de una DllMain, y la DllMain del códec dentro de esa) y les pide ClsMain;
 *  - FreeArcExtract pide 300 semáforos a la vez (unarc.dll pide más de 200
 *    para los búferes de cada método: con la tabla de 96 HANDLE no cabían) y
 *    «extrae» un archivo de mentira (PRUEBA.ARC: el nombre en la primera
 *    línea, la suma de comprobación en la segunda y el contenido detrás),
 *    comprobando la suma con _lrotr de MSVCRT y diciendo cada paso como
 *    unarc.dll (total, filename, write; error con -12 si no cuadra);
 *  - (0.8.27) y lo hace con sus hilos, como ella: el trabajo, en un hilo
 *    aparte; cada paso se lo pide al hilo que llamó a FreeArcExtract (un
 *    suceso «hay un paso», otro «hecho»), que es quien llama a la función
 *    de vuelta: así la función de ISDone (y el guion de Inno detrás) corre
 *    en el hilo del instalador mientras el otro espera.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdarg.h>
#include "../j.h"
#define TRUE 1
int strncmp(const char *, const char *, u32);
typedef int (WINAPI *PASO)(const char *, int, int, const char *);
typedef int (*CLS)(int, void *, void *);
typedef struct { u32 at; u32 t[6]; u32 alto, bajo, r0, r1; char nombre[260]; char corto[14]; } FIND_A;
HANDLE WINAPI FindFirstFileA(const char *, FIND_A *);
BOOL WINAPI FindNextFileA(HANDLE, FIND_A *);
BOOL WINAPI FindClose(HANDLE);
HANDLE WINAPI CreateSemaphoreW(void *, i32, i32, const void *);
BOOL WINAPI CharToOemW(const u16 *, char *);
unsigned long _lrotr(unsigned long, int);
static int codecs;
static HANDLE yo;
/* la suma de la prueba: girar y mezclar (la misma en juegos.sh) */
u32 suma_prueba(const u8 *p, u32 n)
{
	u32 s = 0x12345678, k;
	for (k = 0; k < n; k++)
		s = _lrotr(s, 3) ^ p[k];
	return s;
}
static void busca_codecs(void)
{
	char r[300];
	u32 n, k;
	FIND_A d;
	HANDLE f;
	n = GetModuleFileNameA(yo, r, sizeof r);
	for (k = n; k && r[k - 1] != '\\'; k--)
		;
	strcpy(r + k, "cls-*.dll");
	f = FindFirstFileA(r, &d);
	if (f == (HANDLE)-1)
		return;
	do {
		HANDLE h;
		strcpy(r + k, d.nombre);
		h = LoadLibraryA(r);
		if (h && GetProcAddress(h, "ClsMain"))
			codecs++;
	} while (FindNextFileA(f, &d));
	FindClose(f);
}
int UnloadDLL(void) { return 0; }
/* lo que se le pide al hilo de quien llama: un paso, o que acabe */
static struct { PASO paso; HANDLE hay, hecho; const char *que, *t, *dest, *arc; int a, b, r, fin; } ped;
static int pide(const char *que, int a, int b, const char *t)
{
	if (!ped.paso)
		return 0;
	ped.que = que; ped.a = a; ped.b = b; ped.t = t;
	SetEvent(ped.hay);
	WaitForSingleObject(ped.hecho, INFINITE);
	return ped.r;
}
static u32 WINAPI trabaja(void *x)
{
	const char *dest = ped.dest, *arc = ped.arc;
	char sal[300], *b;
	HANDLE sem[300];
	int k, malos = 0, r = 0;
	FILE *f;
	u32 tam, suma, l1, l2;
	(void)x;
	for (k = 0; k < 300; k++)
		if (!(sem[k] = CreateSemaphoreW(0, 0, 1, 0)))
			malos++;
	printf("unarcp: codecs %d, semaforos %d de 300\n", codecs, 300 - malos);
	f = arc ? fopen(arc, "rb") : 0;
	if (!f || malos) {
		pide("error", malos ? -2 : -1, 0, malos ? "ERROR: no hay memoria (semaforos)" : "ERROR: no se abre el archivo");
		r = -1;
		goto fin;
	}
	fseek(f, 0, 2);
	tam = ftell(f);
	fseek(f, 0, 0);
	b = malloc(tam + 1);
	fread(b, 1, tam, f);
	fclose(f);
	b[tam] = 0;
	for (l1 = 0; l1 < tam && b[l1] != '\n'; l1++)
		;
	for (l2 = l1 + 1; l2 < tam && b[l2] != '\n'; l2++)
		;
	b[l1] = 0;
	if (l1 && b[l1 - 1] == '\r')
		b[l1 - 1] = 0;
	sscanf(b + l1 + 1, "%x", &suma);
	pide("total", 0, (int)tam, "");
	{
		u16 w[64];
		char oem[64];
		for (k = 0; b[k] && k < 63; k++)
			w[k] = (u8)b[k];
		w[k] = 0;
		CharToOemW(w, oem);     /* (como unarc.dll, el nombre para la consola) */
	}
	pide("filename", 0, (int)(tam - l2 - 1), b);
	pide("read", 0, 0, "");
	if (suma_prueba((u8 *)b + l2 + 1, tam - l2 - 1) != suma) {
		sprintf(sal, "ERROR: file %s\\%s failed CRC check", dest, b);
		pide("error", -12, 0, sal);
		r = -12;
	} else {
		sprintf(sal, "%s\\%s", dest, b);
		f = fopen(sal, "wb");
		if (f) {
			fwrite(b + l2 + 1, 1, tam - l2 - 1, f);
			fclose(f);
			pide("write", (int)(tam - l2 - 1), 0, "");
		} else
			r = -6;
	}
	free(b);
fin:
	for (k = 0; k < 300; k++)
		if (sem[k])
			CloseHandle(sem[k]);
	ped.fin = 1;
	SetEvent(ped.hay);
	return (u32)r;
}
int FreeArcExtract(PASO paso, ...)
{
	const char *a[16];
	va_list va;
	int n = 0, k;
	u32 r = (u32)-1, id;
	HANDLE h;
	va_start(va, paso);
	while (n < 16 && (a[n] = va_arg(va, const char *)) && a[n][0])
		n++;
	va_end(va);
	memset(&ped, 0, sizeof ped);
	ped.paso = paso;
	ped.dest = "";
	for (k = 0; k < n; k++)
		if (!strncmp(a[k], "-dp", 3))
			ped.dest = a[k] + 3;
	if (n)
		ped.arc = a[n - 1];
	ped.hay = CreateEventA(0, 0, 0, 0);
	ped.hecho = CreateEventA(0, 0, 0, 0);
	h = CreateThread(0, 0, trabaja, 0, 0, &id);
	if (!h || !ped.hay || !ped.hecho)
		return -2;
	/* el bucle de unarc.dll: esperar un paso, decirlo, y que siga el otro */
	for (;;) {
		WaitForSingleObject(ped.hay, INFINITE);
		if (ped.fin)
			break;
		ped.r = paso(ped.que, ped.a, ped.b, ped.t);
		SetEvent(ped.hecho);
	}
	WaitForSingleObject(h, INFINITE);
	GetExitCodeThread(h, &r);
	CloseHandle(h);
	CloseHandle(ped.hay);
	CloseHandle(ped.hecho);
	return (int)r;
}
BOOL WINAPI DllMain(HANDLE h, u32 r, void *x)
{
	(void)x;
	if (r == 1) {
		yo = h;
		busca_codecs();
	}
	return TRUE;
}
