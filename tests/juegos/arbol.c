/* ARBOL.EXE - (0.8.25) el árbol de COMCTL32 (SysTreeView32), como lo usa el
 * «Examinar...» de Inno Setup: una ventana de Unicode con un árbol
 * (TVS_HASBUTTONS, HASLINES, LINESATROOT, SHOWSELALWAYS) con las unidades
 * de verdad (GetLogicalDrives) y, al desplegar (TVN_ITEMEXPANDINGW), sus
 * carpetas de verdad (FindFirstFileW), con los hijos «de vuelta»
 * (I_CHILDRENCALLBACK y TVN_GETDISPINFOW). La prueba lo maneja con el
 * teclado (flechas, + y -, Intro) y el ratón; con F2, lo que ve (TVM_GETITEMW,
 * GETNEXTITEM, GETCOUNT, HITTEST, GETITEMRECT, SORTCHILDREN, DELETEITEM y lo
 * que le ha avisado) queda en ARBOL.TXT de su carpeta, y acaba.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ins.h"
i32 WINAPI SendMessageW(HWND, u32, u32, i32);
BOOL WINAPI GetMessageW(MSG *, HWND, u32, u32);
i32 WINAPI DispatchMessageW(const MSG *);
u32 WINAPI GetLogicalDrives(void);
typedef struct { u32 at; u32 c[6]; u32 alto, bajo, r0, r1; WCHAR nombre[260]; WCHAR corto[14]; } FINDW;
HANDLE WINAPI FindFirstFileW(const WCHAR *, FINDW *);
BOOL WINAPI FindNextFileW(HANDLE, FINDW *);
BOOL WINAPI FindClose(HANDLE);
void WINAPI InitCommonControls(void);

typedef struct { u32 mask; void *h; u32 state, smask; WCHAR *texto; int cch, img, simg, hijos; u32 lp; } TVI;
typedef struct { void *padre, *tras; TVI it; } TVINS;
typedef struct { HWND de; u32 id; int code; } NMH;
typedef struct { NMH h; u32 accion; TVI viejo, nuevo; POINT pt; } NMTV;
typedef struct { NMH h; TVI it; } NMDI;
typedef struct { POINT pt; u32 fl; void *h; } HIT;
#define TVM_INSERTITEMW 0x1132
#define TVM_DELETEITEM 0x1101
#define TVM_EXPAND 0x1102
#define TVM_GETITEMRECT 0x1104
#define TVM_GETCOUNT 0x1105
#define TVM_GETNEXTITEM 0x110A
#define TVM_SELECTITEM 0x110B
#define TVM_GETITEMW 0x113E
#define TVM_HITTEST 0x1111
#define TVM_SORTCHILDREN 0x1113
#define TVM_ENSUREVISIBLE 0x1114
#define WM_NOTIFY 0x4E

static HWND arbol;
static FILE *sal;
static int n_expanding, n_selchanged, n_dispinfo, n_delete;
static WCHAR ruta_de[64][200];          /* la ruta de cada elemento (su lParam) */
static int n_rutas;
static void *mete(void *padre, const WCHAR *texto, const WCHAR *ruta, int hijos)
{
	TVINS in;
	memset(&in, 0, sizeof in);
	in.padre = padre;
	in.tras = (void *)0xFFFF0002u;      /* TVI_LAST */
	in.it.mask = 0x1 | 0x4 | 0x40;      /* TEXT, PARAM, CHILDREN */
	in.it.texto = (WCHAR *)texto;
	in.it.hijos = hijos;
	if (n_rutas < 64) {
		lstrcpynW(ruta_de[n_rutas], ruta, 200);
		in.it.lp = n_rutas++;
	}
	return (void *)SendMessageW(arbol, TVM_INSERTITEMW, 0, (i32)&in);
}
static void a8(char *d, const WCHAR *s, int cabe) { int k; for (k = 0; s[k] && k + 1 < cabe; k++) d[k] = s[k] < 128 ? (char)s[k] : '?'; d[k] = 0; }
static void texto_de(void *h, char *d, int cabe)
{
	TVI it;
	WCHAR w[200];
	memset(&it, 0, sizeof it);
	it.mask = 1 | 0x10;
	it.h = h;
	it.texto = w;
	it.cch = 200;
	w[0] = 0;
	if (!h || !SendMessageW(arbol, TVM_GETITEMW, 0, (i32)&it))
		w[0] = 0;
	a8(d, w, cabe);
}
static void fin(void)
{
	char t[200], u[200];
	void *sel = (void *)SendMessageW(arbol, TVM_GETNEXTITEM, 9, 0), *raiz = (void *)SendMessageW(arbol, TVM_GETNEXTITEM, 0, 0), *h;
	HIT ht;
	RECT r;
	int k;
	texto_de(sel, t, sizeof t);
	fprintf(sal, "elegido: [%s]\n", t);
	h = sel ? (void *)SendMessageW(arbol, TVM_GETNEXTITEM, 3, (i32)sel) : 0;
	texto_de(h, u, sizeof u);
	fprintf(sal, "su_padre: [%s]\n", u);
	fprintf(sal, "cuenta: %d | avisos: expanding %d selchanged %d dispinfo %s delete %d\n", SendMessageW(arbol, TVM_GETCOUNT, 0, 0), n_expanding, n_selchanged, n_dispinfo ? "si" : "no", n_delete);
	/* la primera fila, con HITTEST y GETITEMRECT */
	ht.pt.x = 25; ht.pt.y = 5; ht.fl = 0; ht.h = 0;
	SendMessageW(arbol, TVM_HITTEST, 0, (i32)&ht);
	*(void **)&r = raiz;
	k = SendMessageW(arbol, TVM_GETITEMRECT, 1, (i32)&r);
	fprintf(sal, "hittest: %s %x | rect: %d %d %s\n", ht.h == raiz ? "la_primera" : "OTRA", ht.fl, k, r.top, r.right > r.left ? "con_ancho" : "SIN_ANCHO");
	/* ordenar los hijos de la raíz (al revés de como se metieron) */
	{
		void *x = mete(0, W("ZZZ"), W("-"), 0), *y = mete(0, W("AAA"), W("-"), 0);
		(void)y;
		SendMessageW(arbol, TVM_SORTCHILDREN, 0, 0);
		texto_de((void *)SendMessageW(arbol, TVM_GETNEXTITEM, 0, 0), t, sizeof t);
		h = raiz;
		while ((void *)SendMessageW(arbol, TVM_GETNEXTITEM, 1, (i32)h)) h = (void *)SendMessageW(arbol, TVM_GETNEXTITEM, 1, (i32)h);
		texto_de(h, u, sizeof u);
		fprintf(sal, "ordenados: [%s] ... [%s]\n", t, u);
		k = SendMessageW(arbol, TVM_DELETEITEM, 0, (i32)x);
		fprintf(sal, "borrar: %d %d\n", k, n_delete);
	}
	SendMessageW(arbol, TVM_DELETEITEM, 0, 0xFFFF0000u);
	fprintf(sal, "vacio: %d\nFIN ARBOL\n", SendMessageW(arbol, TVM_GETCOUNT, 0, 0));
	fclose(sal);
	PostQuitMessage(0);
}
static i32 WINAPI proc(HWND h, u32 m, u32 wp, i32 lp)
{
	if (m == WM_NOTIFY) {
		NMH *n = (NMH *)lp;
		if (n->code == -454) {                  /* TVN_ITEMEXPANDINGW: sus carpetas, de verdad */
			NMTV *v = (NMTV *)lp;
			n_expanding++;
			if (v->accion == 2 && !SendMessageW(arbol, TVM_GETNEXTITEM, 4, (i32)v->nuevo.h)) {
				WCHAR patron[220];
				FINDW f;
				HANDLE b;
				int k = 0;
				lstrcpynW(patron, ruta_de[v->nuevo.lp], 200);
				while (patron[k]) k++;
				patron[k++] = '*'; patron[k] = 0;
				b = FindFirstFileW(patron, &f);
				if (b != (HANDLE)-1) {
					do
						if ((f.at & 0x10) && f.nombre[0] != '.') {
							WCHAR r[200];
							int j = 0, i = 0;
							while (ruta_de[v->nuevo.lp][j] && j < 180) { r[j] = ruta_de[v->nuevo.lp][j]; j++; }
							while (f.nombre[i] && j < 197) r[j++] = f.nombre[i++];
							r[j++] = '\\'; r[j] = 0;
							mete(v->nuevo.h, f.nombre, r, -1);     /* (I_CHILDRENCALLBACK) */
						}
					while (FindNextFileW(b, &f));
					FindClose(b);
				}
				SendMessageW(arbol, TVM_SORTCHILDREN, 0, (i32)v->nuevo.h);
			}
			fprintf(sal, "expanding: %s\n", v->accion == 2 ? "desplegar" : "plegar");
			return 0;
		}
		if (n->code == -451) {                  /* TVN_SELCHANGEDW */
			NMTV *v = (NMTV *)lp;
			char t[200];
			n_selchanged++;
			texto_de(v->nuevo.h, t, sizeof t);
			fprintf(sal, "selchanged: [%s] %s\n", t, v->accion == 1 ? "raton" : v->accion == 2 ? "teclado" : "programa");
			return 0;
		}
		if (n->code == -452) {                  /* TVN_GETDISPINFOW: los hijos de una carpeta, sí */
			NMDI *d = (NMDI *)lp;
			n_dispinfo++;
			if (d->it.mask & 0x40)
				d->it.hijos = 1;
			return 0;
		}
		if (n->code == -458) {                  /* TVN_DELETEITEMW */
			n_delete++;
			return 0;
		}
		if (n->code == -4) {                    /* NM_RETURN */
			fprintf(sal, "intro\n");
			return 0;
		}
		return 0;
	}
	return DefWindowProcW(h, m, wp, lp);
}
int main(void)
{
	WNDCLASSW c;
	HWND v;
	MSG msg;
	u32 u, k;
	sal = fopen("C:\\JUEGOS\\ARBOL.TXT", "w");
	if (!sal)
		return 1;
	InitCommonControls();
	memset(&c, 0, sizeof c);
	c.proc = proc;
	c.clase = W("Arbol");
	RegisterClassW(&c);
	v = CreateWindowExW(0, W("Arbol"), W("Árbol de carpetas"), 0x10CF0000, 20, 20, 500, 400, 0, 0, 0, 0);
	arbol = CreateWindowExW(0x200, W("SysTreeView32"), W(""), 0x50200000 | 0x1 | 0x2 | 0x4 | 0x20, 10, 10, 460, 340, v, (HANDLE)1, 0, 0);
	fprintf(sal, "arbol: %s\n", arbol ? "si" : "no");
	u = GetLogicalDrives();
	for (k = 0; k < 26; k++)
		if ((u & (1u << k)) && k >= 2) {
			WCHAR t[4] = { (WCHAR)('A' + k), ':', 0 }, r[4] = { (WCHAR)('A' + k), ':', '\\', 0 };
			mete(0, t, r, 1);
		}
	SendMessageW(arbol, TVM_SELECTITEM, 9, SendMessageW(arbol, TVM_GETNEXTITEM, 0, 0));
	SetFocus(arbol);
	fprintf(sal, "unidades: %d\n", SendMessageW(arbol, TVM_GETCOUNT, 0, 0));
	while (GetMessageW(&msg, 0, 0, 0) > 0) {
		if (msg.message == 0x100 && msg.wParam == 0x71) {
			fin();
			continue;
		}
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
	return 0;
}
