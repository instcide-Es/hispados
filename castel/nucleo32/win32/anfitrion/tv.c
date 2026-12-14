/* anfitrion/tv.c - (AUDITORÍA 0.8.26) el árbol SysTreeView32 de COMCTL32
 * (w32/comctl32.c) en Linux, con ASan y UBSan: la madre que, desde sus
 * avisos, quita nodos o destruye el árbol (TVN_DELETEITEM, TVN_SELCHANGING,
 * TVN_ITEMEXPANDING, TVN_GETDISPINFO al pintar), un nodo de otro árbol, y la
 * lista de imágenes destruida con el árbol aún usándola. Se incluye
 * comctl32.c; USER32 y GDI, de mentira (las ventanas, un número; los avisos,
 * a la función de abajo).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "comctl32.c"

int printf(const char *, ...);
int fflush(void *);
void *malloc(unsigned long);
void *calloc(unsigned long, unsigned long);
void free(void *);
void *memset(void *, int, unsigned long);

HANDLE WINAPI GetProcessHeap(void) { return (HANDLE)1; }
void *WINAPI HeapAlloc(HANDLE h, u32 f, u32 n) { (void)h; (void)f; return calloc(1, n ? n : 1); }
int WINAPI HeapFree(HANDLE h, u32 f, void *p) { (void)h; (void)f; free(p); return 1; }
HANDLE WINAPI CreateDIBSection(HANDLE dc, const void *b, u32 u, void **bits, HANDLE s, u32 o)
{
	const BIH *h = b;
	int al = h->al < 0 ? -h->al : h->al;
	(void)dc; (void)u; (void)s; (void)o;
	*bits = calloc((unsigned long)h->an * al, 4);
	return *bits;
}
int WINAPI DeleteObject(HANDLE h) { (void)h; return 1; }
static int uso_bits;
int WINAPI BitBlt(HANDLE a, int b, int c, int d, int e, HANDLE f, int g, int h, u32 i) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)i; return 1; }

/* ---- las ventanas: 1 y 2 son árboles; 9, la madre ---- */
static u32 datos_de[3];
static int destruir_en, quitar_en, quitar_que, al_quitar_padre;
static HANDLE w_madre = (HANDLE)9;
int WINAPI GetWindowLongA(HANDLE w, int i) { return i == GWL_USERDATA && (u32)w < 3 ? (int)datos_de[(u32)w] : 0; }
int WINAPI SetWindowLongA(HANDLE w, int i, int v) { int o = GetWindowLongA(w, i); if (i == GWL_USERDATA && (u32)w < 3) datos_de[(u32)w] = v; return o; }
HANDLE WINAPI GetParent(HANDLE w) { (void)w; return w_madre; }
int WINAPI GetDlgCtrlID(HANDLE w) { return (int)w; }
int WINAPI IsWindowUnicode(HANDLE w) { (void)w; return 0; }
int WINAPI InvalidateRect(HANDLE w, const RECT *r, int b) { (void)w; (void)r; (void)b; return 1; }
int WINAPI GetClientRect(HANDLE w, RECT *r) { (void)w; r->left = r->top = 0; r->right = 200; r->bottom = 300; return 1; }
int WINAPI SetScrollInfo(HANDLE w, int b, const void *s, int r) { (void)w; (void)b; (void)s; (void)r; return 0; }
static int WINAPI arbol_proc(HANDLE w, u32 m, u32 wp, u32 lp);
static void *nodo_a, *nodo_b;

/* la madre: según el caso, quita (o destruye) desde el aviso */
int WINAPI SendMessageA(HANDLE w, u32 m, u32 wp, u32 lp)
{
	(void)wp;
	if (w != w_madre || m != WM_NOTIFY)
		return 0;
	{
		NMHDR *h = (NMHDR *)lp;
		if ((int)h->code == destruir_en) {
			destruir_en = 0;
			arbol_proc(h->hwndFrom, WM_DESTROY, 0, 0);
		}
		if ((int)h->code == quitar_en) {
			quitar_en = 0;
			arbol_proc(h->hwndFrom, TVM_DELETEITEM, 0, (u32)(quitar_que ? nodo_b : nodo_a));
		}
	}
	return 0;
}
static HANDLE dc_falso = (HANDLE)7;
HANDLE WINAPI BeginPaint(HANDLE w, PAINTSTRUCT *p) { (void)w; (void)p; return dc_falso; }
int WINAPI EndPaint(HANDLE w, const PAINTSTRUCT *p) { (void)w; (void)p; return 1; }
int WINAPI FillRect(HANDLE d, const RECT *r, HANDLE b) { (void)d; (void)r; (void)b; return 1; }
HANDLE WINAPI GetSysColorBrush(int i) { (void)i; return (HANDLE)1; }
u32 WINAPI GetSysColor(int i) { (void)i; return 0; }
HANDLE WINAPI SelectObject(HANDLE d, HANDLE o) { (void)d; (void)o; return 0; }
HANDLE WINAPI CreatePen(int a, int b, u32 c) { (void)a; (void)b; (void)c; return (HANDLE)3; }
HANDLE WINAPI CreateSolidBrush(u32 c) { (void)c; return (HANDLE)3; }
int WINAPI SetBkMode(HANDLE d, int m) { (void)d; (void)m; return 0; }
u32 WINAPI SetTextColor(HANDLE d, u32 c) { (void)d; (void)c; return 0; }
int WINAPI DrawTextA(HANDLE d, const char *t, int n, RECT *r, u32 f) { (void)d; (void)t; (void)n; (void)r; (void)f; return 1; }
int WINAPI DrawFocusRect(HANDLE d, const RECT *r) { (void)d; (void)r; return 1; }
int WINAPI GetTextExtentPoint32A(HANDLE d, const char *t, int n, POINT *s) { (void)d; (void)t; s->x = 8 * n; s->y = 16; return 1; }
int WINAPI MoveToEx(HANDLE d, int x, int y, POINT *p) { (void)d; (void)x; (void)y; (void)p; return 1; }
int WINAPI LineTo(HANDLE d, int x, int y) { (void)d; (void)x; (void)y; return 1; }
HANDLE WINAPI GetFocus(void) { return 0; }
HANDLE WINAPI GetDC(HANDLE w) { (void)w; return dc_falso; }
int WINAPI ReleaseDC(HANDLE w, HANDLE d) { (void)w; (void)d; return 1; }
HANDLE WINAPI CreateCompatibleDC(HANDLE d) { (void)d; return (HANDLE)3; }
int WINAPI DeleteDC(HANDLE d) { (void)d; return 1; }
int WINAPI DefWindowProcA(HANDLE w, u32 m, u32 wp, u32 lp) { (void)w; (void)m; (void)wp; (void)lp; return 0; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}
static void *mete(HANDLE w, void *padre, const char *t)
{
	TVINS in;
	memset(&in, 0, sizeof in);
	in.hParent = padre;
	in.hInsertAfter = TVI_LAST;
	in.item.mask = TVIF_TEXT;
	in.item.pszText = (void *)t;
	return (void *)arbol_proc(w, TVM_INSERTITEMA, 0, (u32)&in);
}
static void nuevo(HANDLE w)
{
	arbol_proc(w, WM_CREATE, 0, 0);
	nodo_a = mete(w, 0, "padre");
	nodo_b = mete(w, nodo_a, "hijo");
	mete(w, nodo_a, "otro hijo");
	mete(w, 0, "segundo");
}

/* (AUDITORÍA rel-0828) la comparación de TVM_SORTCHILDRENCB mete un nodo
 * tras el que se está colocando, u ordena otra vez */
unsigned alarm(unsigned);
static void *hs[8], *metido;
static int cmp_modo, otro_orden = -1;
static int WINAPI compara(u32 x, u32 y, u32 lp)
{
	(void)lp;
	if (cmp_modo == 1) {
		TVINS in;
		cmp_modo = 0;
		memset(&in, 0, sizeof in);
		in.hInsertAfter = hs[y];
		in.item.mask = TVIF_TEXT | TVIF_PARAM;
		in.item.pszText = "intruso";
		in.item.lParam = 7;
		metido = (void *)arbol_proc((HANDLE)1, TVM_INSERTITEMA, 0, (u32)&in);
	} else if (cmp_modo == 2) {
		cmp_modo = 0;
		otro_orden = arbol_proc((HANDLE)1, TVM_SORTCHILDREN, 0, 0);
	}
	return (int)y - (int)x;          /* (al revés: hay que mover) */
}
static int hermanos(HANDLE w)
{
	void *n = (void *)arbol_proc(w, TVM_GETNEXTITEM, TVGN_ROOT, 0);
	int k = 0;
	while (n && k < 100) {
		k++;
		n = (void *)arbol_proc(w, TVM_GETNEXTITEM, TVGN_NEXT, (u32)n);
	}
	return k;
}
static void prueba_orden(HANDLE w)
{
	int k;
	TVSORTCB_ s;
	arbol_proc(w, WM_CREATE, 0, 0);
	for (k = 0; k < 4; k++) {
		TVINS in;
		memset(&in, 0, sizeof in);
		in.hInsertAfter = TVI_LAST;
		in.item.mask = TVIF_TEXT | TVIF_PARAM;
		in.item.pszText = "n";
		in.item.lParam = k;
		hs[k] = (void *)arbol_proc(w, TVM_INSERTITEMA, 0, (u32)&in);
	}
	s.hParent = 0; s.f = compara; s.lp = 0;
	alarm(20);                       /* (con el de antes se cuelga: el ciclo) */
	cmp_modo = 1;
	arbol_proc(w, TVM_SORTCHILDRENCB, 0, (u32)&s);
	dice(metido == 0 && hermanos(w) == 4 && arbol_proc(w, TVM_GETCOUNT, 0, 0) == 4, "tv: (rel-0828) TVM_INSERTITEM desde la comparación de TVM_SORTCHILDRENCB: no (antes, la lista en ciclo y el árbol colgado)");
	cmp_modo = 2;
	arbol_proc(w, TVM_SORTCHILDRENCB, 0, (u32)&s);
	dice(otro_orden == 0 && hermanos(w) == 4, "tv: (rel-0828) TVM_SORTCHILDREN dentro de otro orden: no");
	alarm(0);
	arbol_proc(w, WM_DESTROY, 0, 0);
}

int main(void)
{
	HANDLE w = (HANDLE)1, w2 = (HANDLE)2, l;
	/* 1. TVN_DELETEITEM del hijo: la madre quita el padre */
	nuevo(w);
	quitar_en = TVN_DELETEITEMA; quitar_que = 0;
	dice(arbol_proc(w, TVM_DELETEITEM, 0, (u32)nodo_b) == 1, "tv: TVN_DELETEITEM del hijo y la madre quita el padre desde el aviso");
	dice(arbol_proc(w, TVM_GETCOUNT, 0, 0) == 1, "tv: ... quedan las cuentas bien (1)");
	arbol_proc(w, WM_DESTROY, 0, 0);
	/* 2. TVN_DELETEITEM: la madre destruye el árbol */
	nuevo(w);
	destruir_en = TVN_DELETEITEMA;
	arbol_proc(w, TVM_DELETEITEM, 0, (u32)nodo_b);
	dice(datos_de[1] == 0, "tv: TVN_DELETEITEM y la madre destruye el árbol desde el aviso");
	/* 3. TVN_SELCHANGING: la madre quita el que se va a elegir */
	nuevo(w);
	quitar_en = TVN_SELCHANGINGA; quitar_que = 1;
	dice(arbol_proc(w, TVM_SELECTITEM, TVGN_CARET, (u32)nodo_b) == 0, "tv: TVN_SELCHANGING y la madre quita el que se elegía: no se elige");
	dice(arbol_proc(w, TVM_GETNEXTITEM, TVGN_CARET, 0) == 0, "tv: ... y no queda elegido nada");
	arbol_proc(w, WM_DESTROY, 0, 0);
	/* 4. TVN_ITEMEXPANDING: la madre quita el que se despliega */
	nuevo(w);
	quitar_en = TVN_ITEMEXPANDINGA; quitar_que = 0;
	dice(arbol_proc(w, TVM_EXPAND, TVE_EXPAND, (u32)nodo_a) == 0, "tv: TVN_ITEMEXPANDING y la madre lo quita: no se despliega");
	arbol_proc(w, WM_DESTROY, 0, 0);
	/* 5. un nodo de otro árbol */
	nuevo(w);
	{
		void *de_1 = nodo_b;
		arbol_proc(w2, WM_CREATE, 0, 0);
		mete(w2, 0, "del dos");
		dice(arbol_proc(w2, TVM_DELETEITEM, 0, (u32)de_1) == 0 && arbol_proc(w, TVM_GETCOUNT, 0, 0) == 4, "tv: TVM_DELETEITEM con un nodo de otro árbol: no (antes, lo quitaba del otro)");
		dice(mete(w2, de_1, "x") == 0, "tv: TVM_INSERTITEM con el padre de otro árbol: no");
		arbol_proc(w2, WM_DESTROY, 0, 0);
	}
	/* 6. la lista de imágenes destruida y el árbol pinta */
	l = ImageList_Create(16, 16, ILC_COLOR32, 4, 4);
	ImageList_SetImageCount(l, 2);
	arbol_proc(w, TVM_SETIMAGELIST, 0, (u32)l);
	ImageList_Destroy(l);
	arbol_proc(w, WM_PAINT, 0, 0);
	dice(arbol_proc(w, TVM_GETIMAGELIST, 0, 0) == 0, "tv: la lista de imágenes destruida: el árbol pinta sin ella y TVM_GETIMAGELIST da nulo");
	dice(!ImageList_GetImageCount(l), "tv: ... y ImageList_GetImageCount de la destruida no lee su memoria");
	arbol_proc(w, WM_DESTROY, 0, 0);
	prueba_orden(w);
	printf("tv: %d mal\n", mal);
	return mal != 0;
}
