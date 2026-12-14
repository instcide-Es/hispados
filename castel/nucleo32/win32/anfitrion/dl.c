/* anfitrion/dl.c - (AUDITORÍA rel-0828, C5) las plantillas de los cuadros de
 * diálogo de un recurso (dialogos.c: CreateDialogParam, DLGTEMPLATE y
 * DLGTEMPLATEEX) en Linux, con ASan: una que dice tener 200 controles y se
 * acaba tras el primero, y una con el texto del título sin acabar justo al
 * final de sus octetos. Se incluye dialogos.c; las ventanas, de mentira.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../dialogos.c"

int printf(const char *, ...);
int fflush(void *);
void *malloc(unsigned long);
void *calloc(unsigned long, unsigned long);
void free(void *);
Wnd *foco, *activa, *captura;
int pantalla_an = 800, pantalla_al = 600;
void pon_error(u32 e) { (void)e; }
void traza(const char *f, ...) { (void)f; }
u8 de_uni(u16 w) { return w < 256 ? (u8)w : '?'; }
Wnd *wnd(HWND h) { return (Wnd *)h; }
static int controles;
static Wnd *el_cuadro;
HWND WINAPI CreateWindowExA(u32 ex, const char *c, const char *t, u32 e, i32 x, i32 y, i32 an, i32 al, HWND p, HMENU m, HINSTANCE i, void *d)
{
	(void)ex; (void)c; (void)t; (void)e; (void)x; (void)y; (void)an; (void)al; (void)m; (void)i; (void)d;
	if (!p || !el_cuadro) {
		el_cuadro = calloc(1, sizeof(Wnd));
		return (HWND)el_cuadro;
	}
	controles++;
	return 0;
}
BOOL WINAPI AdjustWindowRectEx(RECT *r, u32 e, BOOL m, u32 ex) { (void)r; (void)e; (void)m; (void)ex; return 1; }
HFONT WINAPI CreateFontA(i32 al, i32 an, i32 esc, i32 ori, i32 peso, u32 cur, u32 sub, u32 tach, u32 juego, u32 ps, u32 pr, u32 cal, u32 pf, const char *cara) { return (HFONT)1; }
BOOL WINAPI SetPropA(HWND h, const char *n, HANDLE v) { (void)h; (void)n; (void)v; return 1; }
LRESULT WINAPI SendMessageA(HWND h, u32 m, WPARAM w, LPARAM l) { (void)h; (void)m; (void)w; (void)l; return 0; }
BOOL WINAPI ShowWindow(HWND h, i32 c) { (void)h; (void)c; return 1; }
static u8 *rec;
static u32 rec_tam;
void *recurso(HMODULE h, const char *tipo, const char *nombre, u32 *tam) { (void)h; (void)tipo; (void)nombre; *tam = rec_tam; return rec; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}
/* una DLGTEMPLATE: estilo, ex, n, x, y, cx, cy, menú 0, clase 0, título «T» */
static u32 cabecera(u16 *p, u16 n)
{
	*(u32 *)p = 0x80000000; *(u32 *)(p + 2) = 0;
	p[4] = n; p[5] = 0; p[6] = 0; p[7] = 100; p[8] = 50;
	p[9] = 0; p[10] = 0; p[11] = 'T'; p[12] = 0;
	return 13;
}
int main(void)
{
	HWND h;
	/* 1. lo normal: un control (BUTTON «Bien», id 1) */
	{
		u16 *p = calloc(1, 64);
		u32 k = cabecera(p, 1);
		if (k & 1) k++;                       /* (DWORD) */
		*(u32 *)(p + k) = 0x50010000; *(u32 *)(p + k + 2) = 0; p[k + 4] = 5; p[k + 5] = 5; p[k + 6] = 40; p[k + 7] = 14; p[k + 8] = 1;
		p[k + 9] = 0xFFFF; p[k + 10] = 0x80; p[k + 11] = 'B'; p[k + 12] = 0; p[k + 13] = 0;
		rec = (u8 *)p; rec_tam = (k + 14) * 2;
		controles = 0; el_cuadro = 0;
		h = CreateDialogParamA(0, (const char *)1, 0, 0, 0);
		dice(h && controles == 1, "dl: lo normal, un cuadro con un botón");
		free(p);
	}
	/* 2. dice 200 controles y se acaba tras el primero (ASan: lo de detrás) */
	{
		u32 k, t;
		u16 *p = calloc(1, 64);
		k = cabecera(p, 200);
		if (k & 1) k++;
		*(u32 *)(p + k) = 0x50010000; p[k + 8] = 1; p[k + 9] = 0xFFFF; p[k + 10] = 0x80; p[k + 11] = 0; p[k + 12] = 0;
		t = (k + 13) * 2;
		rec = malloc(t); memcpy(rec, p, t); rec_tam = t;
		controles = 0; el_cuadro = 0;
		h = CreateDialogParamA(0, (const char *)1, 0, 0, 0);
		dice(h && controles == 1, "dl: (C5) una plantilla que dice 200 controles y trae 1: uno, sin leer detrás");
		free(rec); free(p);
	}
	/* 3. el título sin acabar, pegado al final */
	{
		u16 *p = calloc(1, 64);
		u32 t;
		cabecera(p, 0);
		p[11] = 'T'; p[12] = 'T';
		t = 13 * 2;
		rec = malloc(t); memcpy(rec, p, t); rec_tam = t;
		el_cuadro = 0;
		h = CreateDialogParamA(0, (const char *)1, 0, 0, 0);
		dice(h == 0, "dl: (C5) el título sin acabar al final de la plantilla: no se crea (sin leer detrás)");
		free(rec); free(p);
	}
	printf("dl: %d mal\n", mal);
	return mal != 0;
}
