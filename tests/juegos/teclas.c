/* TECLAS.EXE - (0.8.25) Alt Gr en los programas de Windows: una ventana de
 * Unicode con tres cajas, un EDIT de Unicode, uno de ANSI y un RichEdit20W.
 * Con F2 el foco pasa a la siguiente (la prueba escribe en cada una ñ \ @
 * € | # ~ [ ] { } con Alt Gr, y lo mismo como lo manda VirtualBox: Ctrl
 * izquierdo + Alt derecho); al acabar, lo que tiene cada una, en números
 * (los puntos de código), en TECLAS.TXT de su carpeta. En el Hispa-Pentium
 * 0.8.24, con VirtualBox, Alt Gr + º no escribía «\» (lo pedía el
 * instalador de Inno Setup para escribir una ruta).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ins.h"
i32 WINAPI SendMessageW(HWND, u32, u32, i32);
BOOL WINAPI GetMessageW(MSG *, HWND, u32, u32);
i32 WINAPI DispatchMessageW(const MSG *);
int WINAPI GetWindowTextW(HWND, WCHAR *, int);
int WINAPI GetWindowTextA(HWND, char *, int);

static HWND cajas[3];
static int fase;
static FILE *sal;
static void escribe(const char *q, const WCHAR *w)
{
	u32 k;
	fprintf(sal, "%s:", q);
	for (k = 0; w[k]; k++)
		fprintf(sal, " %x", w[k]);
	fprintf(sal, "\n");
}
static void siguiente(void)
{
	{
		fase++;
		if (fase < 3) {
			SetFocus(cajas[fase]);
			fprintf(sal, "foco: %d\n", fase);
		} else {
			WCHAR w[200];
			char a[200];
			u32 k;
			GetWindowTextW(cajas[0], w, 200);
			escribe("edit_w", w);
			GetWindowTextA(cajas[1], a, 200);
			for (k = 0; a[k]; k++)
				w[k] = (u8)a[k];
			w[k] = 0;
			escribe("edit_a (1252)", w);
			GetWindowTextW(cajas[2], w, 200);
			escribe("rico", w);
			fprintf(sal, "FIN TECLAS\n");
			fclose(sal);
			PostQuitMessage(0);
		}
	}
}
static i32 WINAPI proc(HWND h, u32 m, u32 wp, i32 lp) { return DefWindowProcW(h, m, wp, lp); }
int main(void)
{
	WNDCLASSW c;
	HWND v;
	MSG msg;
	sal = fopen("C:\\JUEGOS\\TECLAS.TXT", "w");
	if (!sal)
		return 1;
	memset(&c, 0, sizeof c);
	c.proc = proc;
	c.clase = W("Teclas");
	RegisterClassW(&c);
	v = CreateWindowExW(0, W("Teclas"), W("Teclas"), 0x10CF0000, 20, 20, 600, 300, 0, 0, 0, 0);
	cajas[0] = CreateWindowExW(0x200, W("EDIT"), W(""), 0x50000080, 10, 10, 560, 24, v, (HANDLE)1, 0, 0);
	cajas[1] = CreateWindowExA(0x200, "EDIT", "", 0x50000080, 10, 50, 560, 24, v, (HANDLE)2, 0, 0);
	LoadLibraryW(W("RICHED20.DLL"));
	cajas[2] = CreateWindowExW(0x200, W("RichEdit20W"), W(""), 0x50000080, 10, 90, 560, 24, v, (HANDLE)3, 0, 0);
	SetFocus(cajas[0]);
	fprintf(sal, "cajas: %s %s %s\nfoco: 0\n", cajas[0] ? "si" : "no", cajas[1] ? "si" : "no", cajas[2] ? "si" : "no");
	while (GetMessageW(&msg, 0, 0, 0) > 0) {
		if (msg.message == 0x100 && msg.wParam == 0x71) {      /* F2: la caja siguiente */
			siguiente();
			continue;
		}
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
	return 0;
}
