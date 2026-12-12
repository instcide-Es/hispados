/* comctl32.c - COMCTL32.DLL de Hispa-486 (fase 3d, docs/486/HISPA-486.md):
 * los controles comunes de Windows 95 que usan los programas sencillos de la
 * época, hechos sobre el USER32 y el GDI32 de Hispa Ventanas:
 *  - la barra de estado (msctls_statusbar32, CreateStatusWindowA): partes
 *    (SB_SETPARTS), textos (SB_SETTEXTA), modo sencillo (SB_SIMPLE); se pega
 *    abajo de su madre cuando esta cambia de tamaño;
 *  - las pestañas (SysTabControl32): TCM_INSERTITEMA, TCM_SETITEMA,
 *    TCM_GETITEMA (con los octetos de más: TCM_SETITEMEXTRA), TCM_DELETEITEM,
 *    TCM_GETCURSEL, TCM_SETCURSEL, TCM_ADJUSTRECT, TCM_GETITEMRECT,
 *    TCM_HITTEST; con un clic, TCN_SELCHANGING y TCN_SELCHANGE (WM_NOTIFY);
 *    arriba o abajo (TCS_BOTTOM);
 *  - la barra de progreso (msctls_progress32): PBM_SETRANGE, PBM_SETPOS,
 *    PBM_DELTAPOS, PBM_SETSTEP, PBM_STEPIT;
 *  - las listas de imágenes (ImageList_Create, _Add, _Draw...), lo justo;
 *  - InitCommonControls (el número 17, por el que la importan muchos) e
 *    InitCommonControlsEx.
 * Con el aspecto de Hispa Ventanas (los colores del sistema de su USER32).
 * Sala limpia: hecho a partir de la documentación pública del API.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * Se compila con gcc -m32 y tools/elf2pe.py --dll (ver el Makefile). */
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef void *HANDLE;
#define WINAPI __attribute__((stdcall))
#define NULL ((void *)0)
typedef struct { int left, top, right, bottom; } RECT;
typedef struct { int x, y; } POINT;
typedef struct { HANDLE hdc; int fErase; RECT rcPaint; int fRestore, fIncUpdate; char rgbReserved[32]; } PAINTSTRUCT;
typedef int WINAPI (*WNDPROC)(HANDLE, u32, u32, u32);
typedef struct {
  u32 style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HANDLE hInstance, hIcon, hCursor, hbrBackground;
  const char *lpszMenuName, *lpszClassName;
} WNDCLASSA;
typedef struct { HANDLE hwndFrom; u32 idFrom; int code; } NMHDR;
typedef struct { void *lpCreateParams; HANDLE hInstance, hMenu, hwndParent; int cy, cx, y, x; u32 style;
  const char *lpszName, *lpszClass; u32 dwExStyle; } CREATESTRUCTA;
typedef struct { u32 mask, dwState, dwStateMask; char *pszText; int cchTextMax, iImage; u32 lParam; } TCITEMA;
typedef struct { int bmType, bmWidth, bmHeight, bmWidthBytes; u16 bmPlanes, bmBitsPixel; void *bmBits; } BITMAP;

HANDLE WINAPI GetProcessHeap(void);
void *WINAPI HeapAlloc(HANDLE, u32, u32);
void *WINAPI HeapReAlloc(HANDLE, u32, void *, u32);
int WINAPI HeapFree(HANDLE, u32, void *);
u32 WINAPI RegisterClassA(const WNDCLASSA *);
HANDLE WINAPI CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
int WINAPI DefWindowProcA(HANDLE, u32, u32, u32);
int WINAPI SendMessageA(HANDLE, u32, u32, u32);
int WINAPI GetClientRect(HANDLE, RECT *);
int WINAPI InvalidateRect(HANDLE, const RECT *, int);
int WINAPI MoveWindow(HANDLE, int, int, int, int, int);
HANDLE WINAPI GetParent(HANDLE);
int WINAPI GetWindowLongA(HANDLE, int);
int WINAPI SetWindowLongA(HANDLE, int, int);
int WINAPI GetDlgCtrlID(HANDLE);
HANDLE WINAPI BeginPaint(HANDLE, PAINTSTRUCT *);
int WINAPI EndPaint(HANDLE, const PAINTSTRUCT *);
int WINAPI FillRect(HANDLE, const RECT *, HANDLE);
int WINAPI DrawEdge(HANDLE, RECT *, u32, u32);
int WINAPI DrawTextA(HANDLE, const char *, int, RECT *, u32);
HANDLE WINAPI GetSysColorBrush(int);
u32 WINAPI GetSysColor(int);
int WINAPI SetBkMode(HANDLE, int);
u32 WINAPI SetTextColor(HANDLE, u32);
HANDLE WINAPI SelectObject(HANDLE, HANDLE);
int WINAPI GetObjectA(HANDLE, int, void *);
HANDLE WINAPI CreateCompatibleDC(HANDLE);
int WINAPI DeleteDC(HANDLE);
HANDLE WINAPI CreateCompatibleBitmap(HANDLE, int, int);
int WINAPI DeleteObject(HANDLE);
int WINAPI BitBlt(HANDLE, int, int, int, int, HANDLE, int, int, u32);
HANDLE WINAPI GetDC(HANDLE);
int WINAPI ReleaseDC(HANDLE, HANDLE);

#define WM_CREATE 0x0001
#define WM_DESTROY 0x0002
#define WM_SIZE 0x0005
#define WM_SETTEXT 0x000C
#define WM_PAINT 0x000F
#define WM_NOTIFY 0x004E
#define WM_LBUTTONDOWN 0x0201
#define WM_USER 0x0400
#define GWL_USERDATA (-21)
#define COLOR_BTNFACE 15
#define COLOR_BTNTEXT 18
#define COLOR_WINDOW 5
#define COLOR_HIGHLIGHT 13
#define BDR_SUNKENOUTER 2
#define BDR_RAISEDINNER 4
#define EDGE_RAISED 5
#define BF_RECT 15
#define BF_LEFT 1
#define BF_TOP 2
#define BF_RIGHT 4
#define BF_BOTTOM 8
#define DT_LEFT 0
#define DT_CENTER 1
#define DT_RIGHT 2
#define DT_VCENTER 4
#define DT_SINGLELINE 0x20
#define DT_NOPREFIX 0x800
#define DT_END_ELLIPSIS 0x8000
#define TRANSPARENT 1
#define CCS_TOP 1
#define CCS_NOPARENTALIGN 8
#define CCS_NORESIZE 4

static HANDLE monton;
static void *pide(u32 n)
{
  if (!monton) monton = GetProcessHeap();
  return HeapAlloc(monton, 8, n);       /* HEAP_ZERO_MEMORY */
}
static void suelta(void *p) { if (p) HeapFree(monton, 0, p); }
static int largo(const char *s) { int n = 0; if (s) while (s[n]) n++; return n; }
static char *copia(const char *s)
{
  int n = largo(s), i;
  char *d = pide(n + 1);
  if (d) { for (i = 0; i < n; i++) d[i] = s[i]; d[n] = 0; }
  return d;
}
static void *datos(HANDLE w) { return (void *)GetWindowLongA(w, GWL_USERDATA); }
static char *copia_w(const u16 *s);                 /* (los textos en Unicode, abajo) */
static int a_w_(u16 *d, const char *s, int cabe);
static void de_w_(char *d, const u16 *s, int cabe);

/* ---- la barra de estado ---- */
#define SB_SETTEXTA (WM_USER + 1)
#define SB_GETTEXTA (WM_USER + 2)
#define SB_GETTEXTLENGTHA (WM_USER + 3)
#define SB_SETPARTS (WM_USER + 4)
#define SB_GETPARTS (WM_USER + 6)
#define SB_GETBORDERS (WM_USER + 7)
#define SB_SETMINHEIGHT (WM_USER + 8)
#define SB_SIMPLE (WM_USER + 9)
#define SB_GETRECT (WM_USER + 10)
#define SB_ISSIMPLE (WM_USER + 14)
#define SB_SETTEXTW (WM_USER + 11)
#define SB_GETTEXTLENGTHW (WM_USER + 12)
#define SB_GETTEXTW (WM_USER + 13)
#define SB_PARTES 16
#define SB_ALTO 24
typedef struct { int n, simple; int bordes[SB_PARTES]; char *texto[SB_PARTES + 1]; } ESTADO;

static void sb_colocar(HANDLE w)
{
  RECT r; HANDLE m = GetParent(w);
  u32 st = GetWindowLongA(w, -16);
  if (!m || (st & (CCS_NOPARENTALIGN | CCS_NORESIZE))) return;
  GetClientRect(m, &r);
  if (st & CCS_TOP) MoveWindow(w, 0, 0, r.right, SB_ALTO, 1);
  else MoveWindow(w, 0, r.bottom - SB_ALTO, r.right, SB_ALTO, 1);
}
static void sb_rect(HANDLE w, ESTADO *e, int i, RECT *r)
{
  RECT c; GetClientRect(w, &c);
  r->top = 2; r->bottom = c.bottom - 1;
  r->left = i == 0 ? 2 : e->bordes[i - 1] + 2;
  r->right = (e->simple || e->bordes[i] < 0 || e->bordes[i] > c.right) ? c.right - 2 : e->bordes[i];
}
static int WINAPI sb_proc(HANDLE w, u32 m, u32 wp, u32 lp)
{
  ESTADO *e = datos(w);
  switch (m) {
  case WM_CREATE: {
    CREATESTRUCTA *cs = (CREATESTRUCTA *)lp;
    e = pide(sizeof *e);
    if (!e) return -1;
    e->n = 1; e->bordes[0] = -1;
    SetWindowLongA(w, GWL_USERDATA, (int)e);
    if (cs->lpszName) e->texto[0] = copia(cs->lpszName);
    sb_colocar(w);
    return 0;
  }
  case WM_DESTROY: {
    int i;
    if (e) { for (i = 0; i <= SB_PARTES; i++) suelta(e->texto[i]); suelta(e); }
    SetWindowLongA(w, GWL_USERDATA, 0);
    return 0;
  }
  case WM_SIZE:
    sb_colocar(w);
    return 0;
  case SB_SETPARTS: {
    int i, *p = (int *)lp;
    if (!e || wp < 1 || wp > SB_PARTES) return 0;
    e->n = wp;
    for (i = 0; i < (int)wp; i++) e->bordes[i] = p[i];
    InvalidateRect(w, NULL, 1);
    return 1;
  }
  case SB_GETPARTS: {
    int i, *p = (int *)lp;
    if (!e) return 0;
    if (p) for (i = 0; i < e->n && i < (int)wp; i++) p[i] = e->bordes[i];
    return e->n;
  }
  case WM_SETTEXT:
    wp = 0; /* (sigue) */
  case SB_SETTEXTA: {
    int i = wp & 0xFF;
    if (i == 0xFF) i = SB_PARTES;
    if (!e || i > SB_PARTES) return 0;
    suelta(e->texto[i]);
    e->texto[i] = copia((const char *)lp);
    InvalidateRect(w, NULL, 1);
    return 1;
  }
  case SB_SETTEXTW: {                     /* (en Unicode) */
    int i = wp & 0xFF;
    if (i == 0xFF) i = SB_PARTES;
    if (!e || i > SB_PARTES) return 0;
    suelta(e->texto[i]);
    e->texto[i] = copia_w((const u16 *)lp);
    InvalidateRect(w, NULL, 1);
    return 1;
  }
  case SB_GETTEXTW:
  case SB_GETTEXTLENGTHW: {
    int i = wp & 0xFF, n;
    if (!e || i > SB_PARTES) return 0;
    n = largo(e->texto[i]);
    if (m == SB_GETTEXTW && lp) a_w_((u16 *)lp, e->texto[i] ? e->texto[i] : "", n + 1);
    return n;
  }
  case SB_GETTEXTA:
  case SB_GETTEXTLENGTHA: {
    int i = wp & 0xFF, n;
    if (!e || i > SB_PARTES) return 0;
    n = largo(e->texto[i]);
    if (m == SB_GETTEXTA && lp) { int k; for (k = 0; k <= n; k++) ((char *)lp)[k] = k < n ? e->texto[i][k] : 0; }
    return n;
  }
  case SB_SIMPLE:
    if (e) { e->simple = wp != 0; InvalidateRect(w, NULL, 1); }
    return 1;
  case SB_ISSIMPLE:
    return e ? e->simple : 0;
  case SB_GETRECT:
    if (!e || (int)wp >= e->n) return 0;
    sb_rect(w, e, wp, (RECT *)lp);
    return 1;
  case SB_GETBORDERS: {
    int *p = (int *)lp;
    p[0] = 0; p[1] = 2; p[2] = 2;
    return 1;
  }
  case SB_SETMINHEIGHT:
    return 1;
  case WM_PAINT: {
    PAINTSTRUCT ps; RECT c, r; int i, n;
    HANDLE dc = BeginPaint(w, &ps);
    GetClientRect(w, &c);
    FillRect(dc, &c, GetSysColorBrush(COLOR_BTNFACE));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    n = e ? (e->simple ? 1 : e->n) : 0;
    for (i = 0; i < n; i++) {
      sb_rect(w, e, i, &r);
      DrawEdge(dc, &r, BDR_SUNKENOUTER, BF_RECT);
      r.left += 4; r.right -= 2;
      {
        const char *t = e->simple ? e->texto[SB_PARTES] : e->texto[i];
        u32 al = DT_LEFT;               /* un tabulador delante: centrado; dos: a la derecha */
        if (t && *t == '\t') { t++; al = DT_CENTER; if (*t == '\t') { t++; al = DT_RIGHT; } }
        if (t) DrawTextA(dc, t, -1, &r, al | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      }
    }
    EndPaint(w, &ps);
    return 0;
  }
  }
  return DefWindowProcA(w, m, wp, lp);
}

HANDLE WINAPI CreateStatusWindowA(int estilo, const char *texto, HANDLE madre, u32 id)
{
  return CreateWindowExA(0, "msctls_statusbar32", texto, estilo, 0, 0, 0, 0, madre, (HANDLE)id, NULL, NULL);
}
void WINAPI DrawStatusTextA(HANDLE dc, RECT *r, const char *t, u32 f)
{
  RECT q = *r;
  DrawEdge(dc, &q, BDR_SUNKENOUTER, BF_RECT);
  q.left += 4;
  SetBkMode(dc, TRANSPARENT);
  if (t) DrawTextA(dc, t, -1, &q, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

HANDLE WINAPI CreateStatusWindowW(int estilo, const u16 *texto, HANDLE madre, u32 id)
{
  char *t = copia_w(texto);
  HANDLE w = CreateWindowExA(0, "msctls_statusbar32", t, estilo, 0, 0, 0, 0, madre, (HANDLE)id, NULL, NULL);
  suelta(t);
  return w;
}
void WINAPI DrawStatusTextW(HANDLE dc, RECT *r, const u16 *t, u32 f)
{
  char *a = copia_w(t);
  DrawStatusTextA(dc, r, a, f);
  suelta(a);
}

/* ---- las listas de imágenes ----
 * Las imágenes, una detrás de otra en una tira de 32 bits (una sección DIB
 * de cx * cap por cy, de arriba abajo: se leen y se escriben sus puntos a
 * mano); con ILC_MASK, otra tira igual con la máscara (0 = se ve; 0xFFFFFF
 * = transparente). Al dibujar se compone en un mapa aparte con lo que ya
 * había debajo (así valen la transparencia, el color de fondo, las mezclas
 * del 25 % y el 50 % y la máscara sola), y se lleva de una vez. */
typedef struct {
  u32 magia;
  int cx, cy, n, cap, crece;
  u32 flags, bk;
  HANDLE img, msk;              /* las dos tiras (secciones DIB) */
  u32 *pimg, *pmsk;             /* sus puntos: 0x00RRGGBB */
  int ovl[4];                   /* ImageList_SetOverlayImage */
} LISTA;
#define MAGIA_IL 0x4C494861
#define ILC_MASK 1
#define ILC_COLOR32 0x20
#define CLR_NONE 0xFFFFFFFFu
#define CLR_DEFAULT 0xFF000000u
#define ILD_NORMAL 0
#define ILD_TRANSPARENT 1
#define ILD_MASK 0x10
#define ILD_IMAGE 0x20
#define ILD_ROP 0x40
#define ILD_BLEND25 2
#define ILD_BLEND50 4
#define ILD_OVERLAYMASK 0xF00
#define SRCCOPY 0x00CC0020
typedef struct { u32 tam; int an, al; u16 planos, bpp; u32 comp, tamimg; int xpm, ypm; u32 usados, imp; } BIH;
typedef struct { HANDLE hbmImage, hbmMask; int r1, r2; RECT rc; } IMAGEINFO;
typedef struct { u32 cbSize; HANDLE himl; int i; HANDLE hdcDst; int x, y, cx, cy, xBitmap, yBitmap; u32 rgbBk, rgbFg, fStyle, dwRop; } IMAGELISTDRAWPARAMS;
HANDLE WINAPI CreateDIBSection(HANDLE, const void *, u32, void **, HANDLE, u32);
u32 WINAPI SetBkColor(HANDLE, u32);
int WINAPI DrawIconEx(HANDLE, int, int, HANDLE, int, int, u32, HANDLE, u32);
HANDLE WINAPI LoadImageA(HANDLE, const char *, u32, int, int, u32);
int WINAPI GetWindowRect(HANDLE, RECT *);
int WINAPI ClientToScreen(HANDLE, POINT *);
int WINAPI IsWindow(HANDLE);
int WINAPI GetSystemMetrics(int);
HANDLE WINAPI GetModuleHandleA(const char *);
void *WINAPI GetProcAddress(HANDLE, const char *);

static void copia_m(void *d, const void *s, u32 n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; }
static LISTA *il(HANDLE h) { LISTA *l = h; return l && l->magia == MAGIA_IL ? l : NULL; }
static u32 rgb_de(u32 c) { return ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF); }   /* COLORREF -> 0x00RRGGBB */
static HANDLE dib32(int an, int al, u32 **bits)
{
  BIH b;
  int i; char *p = (char *)&b;
  for (i = 0; i < (int)sizeof b; i++) p[i] = 0;
  b.tam = sizeof b; b.an = an > 0 ? an : 1; b.al = -(al > 0 ? al : 1); b.planos = 1; b.bpp = 32;
  *bits = NULL;
  return CreateDIBSection(NULL, &b, 0, (void **)bits, NULL, 0);
}
static u32 *pi(LISTA *l, int i, int x, int y) { return l->pimg + y * l->cx * l->cap + i * l->cx + x; }
static u32 *pm(LISTA *l, int i, int x, int y) { return l->pmsk + y * l->cx * l->cap + i * l->cx + x; }
/* (AUDITORÍA 0.8.25) con topes, en 64 bits: cx * cap daba la vuelta
 * (ImageList_SetImageCount(0x7FFFFFFF), una ImageList_Read con 32767 x
 * 32767) y se pedía una tira pequeña que luego se escribía entera */
#define IL_LADO 4096                    /* el lado de una imagen, como mucho */
#define IL_MAX 0x10000                  /* las imágenes de una lista */
#define IL_PUNTOS 0x1000000u            /* los puntos de una tira (64 MB) */
static int il_cabe(LISTA *l, int cuantas)
{
  HANDLE ni, nm = NULL; u32 *bi, *bm = NULL; int cap, y;
  if (cuantas < 0 || cuantas > IL_MAX) return 0;
  if (cuantas <= l->cap && l->img) return 1;
  cap = cuantas + (l->crece > 0 && l->crece < IL_MAX ? l->crece : 4);
  if ((unsigned long long)l->cx * cap * l->cy > IL_PUNTOS) {
    cap = cuantas;
    if ((unsigned long long)l->cx * cap * l->cy > IL_PUNTOS) return 0;
  }
  ni = dib32(l->cx * cap, l->cy, &bi);
  if (!ni || !bi) { if (ni) DeleteObject(ni); return 0; }
  if (l->flags & ILC_MASK) {
    nm = dib32(l->cx * cap, l->cy, &bm);
    if (!nm || !bm) { DeleteObject(ni); if (nm) DeleteObject(nm); return 0; }
  }
  for (y = 0; y < l->cy; y++) {
    if (l->pimg) copia_m(bi + y * l->cx * cap, l->pimg + y * l->cx * l->cap, 4 * l->cx * l->n);
    if (bm && l->pmsk) copia_m(bm + y * l->cx * cap, l->pmsk + y * l->cx * l->cap, 4 * l->cx * l->n);
  }
  if (l->img) DeleteObject(l->img);
  if (l->msk) DeleteObject(l->msk);
  l->img = ni; l->pimg = bi; l->msk = nm; l->pmsk = bm; l->cap = cap;
  return 1;
}
static void il_vacia(LISTA *l, int i)        /* una imagen en blanco (negra y que se ve) */
{
  int x, y;
  for (y = 0; y < l->cy; y++)
    for (x = 0; x < l->cx; x++) { *pi(l, i, x, y) = 0; if (l->pmsk) *pm(l, i, x, y) = 0; }
}
/* un mapa de GDI cualquiera (de cualquier profundidad) a k casillas desde la i */
static void il_pon_mapa(LISTA *l, int i, int k, HANDLE mapa, HANDLE mascara)
{
  HANDLE dc = GetDC(NULL), a = CreateCompatibleDC(dc), b = CreateCompatibleDC(dc), va, vb;
  va = SelectObject(a, mapa); vb = SelectObject(b, l->img);
  BitBlt(b, l->cx * i, 0, l->cx * k, l->cy, a, 0, 0, SRCCOPY);
  SelectObject(b, vb);
  if (l->msk) {
    int x, y;
    if (mascara) {
      SelectObject(a, mascara); vb = SelectObject(b, l->msk);
      SetTextColor(b, 0); SetBkColor(b, 0xFFFFFF);         /* de un bit: 0 negro, 1 blanco */
      BitBlt(b, l->cx * i, 0, l->cx * k, l->cy, a, 0, 0, SRCCOPY);
      SelectObject(b, vb);
      for (y = 0; y < l->cy; y++)
        for (x = 0; x < l->cx * k; x++) { u32 *p = pm(l, i, x, y); *p = (*p & 0xFFFFFF) >= 0x808080 ? 0xFFFFFF : 0; }
    } else
      for (y = 0; y < l->cy; y++)
        for (x = 0; x < l->cx * k; x++) *pm(l, i, x, y) = 0;
  }
  SelectObject(a, va); DeleteDC(a); DeleteDC(b); ReleaseDC(NULL, dc);
}
static int il_casillas(LISTA *l, HANDLE mapa)
{
  BITMAP bm;
  int k;
  if (!mapa || !GetObjectA(mapa, sizeof bm, &bm)) return 0;
  k = bm.bmWidth / (l->cx ? l->cx : 1);
  return k < 1 ? 1 : k;
}

HANDLE WINAPI ImageList_Create(int cx, int cy, u32 flags, int n, int crece)
{
  LISTA *l;
  if (cx <= 0 || cy <= 0 || cx > IL_LADO || cy > IL_LADO) return NULL;   /* (AUDITORÍA 0.8.25) */
  l = pide(sizeof *l);
  if (!l) return NULL;
  l->magia = MAGIA_IL; l->cx = cx; l->cy = cy; l->flags = flags; l->bk = CLR_NONE;
  l->crece = crece > 0 ? crece : 4;
  l->ovl[0] = l->ovl[1] = l->ovl[2] = l->ovl[3] = -1;
  if (!il_cabe(l, n > 0 ? n : 1)) { suelta(l); return NULL; }
  return l;
}
int WINAPI ImageList_Destroy(HANDLE h)
{
  LISTA *l = il(h);
  if (!l) return 0;
  if (l->img) DeleteObject(l->img);
  if (l->msk) DeleteObject(l->msk);
  l->magia = 0;
  suelta(l);
  return 1;
}
int WINAPI ImageList_Add(HANDLE h, HANDLE mapa, HANDLE mascara)
{
  LISTA *l = il(h); int k, i;
  if (!l || !(k = il_casillas(l, mapa)) || !il_cabe(l, l->n + k)) return -1;
  i = l->n;
  il_pon_mapa(l, i, k, mapa, mascara);
  l->n += k;
  return i;
}
int WINAPI ImageList_AddMasked(HANDLE h, HANDLE mapa, u32 color)
{
  LISTA *l = il(h); int i, x, y, k; u32 c;
  if (!l || !(k = il_casillas(l, mapa))) return -1;
  i = ImageList_Add(h, mapa, NULL);
  if (i < 0 || !l->pmsk) return i;
  if (color == CLR_DEFAULT) c = *pi(l, i, 0, 0) & 0xFFFFFF;   /* el del punto de arriba a la izquierda */
  else c = rgb_de(color);
  for (y = 0; y < l->cy; y++)
    for (x = 0; x < l->cx * k; x++)
      if ((*pi(l, i, x, y) & 0xFFFFFF) == c) { *pm(l, i, x, y) = 0xFFFFFF; *pi(l, i, x, y) = 0; }   /* como en Windows: ese color pasa a negro */
  return i;
}
int WINAPI ImageList_Replace(HANDLE h, int i, HANDLE mapa, HANDLE mascara)
{
  LISTA *l = il(h);
  if (!l || i < 0 || i >= l->n || !mapa) return 0;
  il_pon_mapa(l, i, 1, mapa, mascara);
  return 1;
}
/* un icono: se pinta sobre negro y sobre blanco; lo que cambia es lo transparente */
int WINAPI ImageList_ReplaceIcon(HANDLE h, int i, HANDLE icono)
{
  LISTA *l = il(h);
  HANDLE dc, a, va, t1, t2; u32 *b1, *b2; int x, y;
  if (!l || !icono || i >= l->n || i < -1) return -1;
  if (i == -1) { if (!il_cabe(l, l->n + 1)) return -1; i = l->n++; }
  t1 = dib32(l->cx, l->cy, &b1); t2 = dib32(l->cx, l->cy, &b2);
  if (!t1 || !t2 || !b1 || !b2) { if (t1) DeleteObject(t1); if (t2) DeleteObject(t2); return -1; }
  for (x = 0; x < l->cx * l->cy; x++) { b1[x] = 0; b2[x] = 0xFFFFFF; }
  dc = GetDC(NULL); a = CreateCompatibleDC(dc);
  va = SelectObject(a, t1); DrawIconEx(a, 0, 0, icono, l->cx, l->cy, 0, NULL, 3);
  SelectObject(a, t2); DrawIconEx(a, 0, 0, icono, l->cx, l->cy, 0, NULL, 3);
  SelectObject(a, va); DeleteDC(a); ReleaseDC(NULL, dc);
  for (y = 0; y < l->cy; y++)
    for (x = 0; x < l->cx; x++) {
      u32 p1 = b1[y * l->cx + x] & 0xFFFFFF, p2 = b2[y * l->cx + x] & 0xFFFFFF;
      int tr = p1 != p2;
      *pi(l, i, x, y) = tr ? 0 : p1;
      if (l->pmsk) *pm(l, i, x, y) = tr ? 0xFFFFFF : 0;
    }
  DeleteObject(t1); DeleteObject(t2);
  return i;
}
int WINAPI ImageList_Remove(HANDLE h, int i)
{
  LISTA *l = il(h); int x, y;
  if (!l || i >= l->n) return 0;
  if (i < 0) { l->n = 0; return 1; }
  for (y = 0; y < l->cy; y++)
    for (x = i * l->cx; x < (l->n - 1) * l->cx; x++) {
      l->pimg[y * l->cx * l->cap + x] = l->pimg[y * l->cx * l->cap + x + l->cx];
      if (l->pmsk) l->pmsk[y * l->cx * l->cap + x] = l->pmsk[y * l->cx * l->cap + x + l->cx];
    }
  l->n--;
  return 1;
}
int WINAPI ImageList_GetImageCount(HANDLE h) { LISTA *l = il(h); return l ? l->n : 0; }
int WINAPI ImageList_SetImageCount(HANDLE h, u32 n)
{
  LISTA *l = il(h); int k;
  if (!l || n > IL_MAX || !il_cabe(l, (int)n)) return 0;      /* (AUDITORÍA 0.8.25) */
  for (k = l->n; k < (int)n; k++) il_vacia(l, k);
  l->n = n;
  return 1;
}
int WINAPI ImageList_GetIconSize(HANDLE h, int *cx, int *cy)
{
  LISTA *l = il(h);
  if (!l || !cx || !cy) return 0;
  *cx = l->cx; *cy = l->cy;
  return 1;
}
/* como en Windows: cambiar el tamaño quita todas las imágenes */
int WINAPI ImageList_SetIconSize(HANDLE h, int cx, int cy)
{
  LISTA *l = il(h);
  if (!l || cx <= 0 || cy <= 0 || cx > IL_LADO || cy > IL_LADO) return 0;
  if (l->img) DeleteObject(l->img);
  if (l->msk) DeleteObject(l->msk);
  l->img = l->msk = NULL; l->pimg = l->pmsk = NULL;
  l->cx = cx; l->cy = cy; l->n = 0; l->cap = 0;
  return il_cabe(l, 1);
}
u32 WINAPI ImageList_SetBkColor(HANDLE h, u32 c) { LISTA *l = il(h); u32 a; if (!l) return CLR_NONE; a = l->bk; l->bk = c; return a; }
u32 WINAPI ImageList_GetBkColor(HANDLE h) { LISTA *l = il(h); return l ? l->bk : CLR_NONE; }
int WINAPI ImageList_SetOverlayImage(HANDLE h, int i, int n)
{
  LISTA *l = il(h);
  if (!l || n < 1 || n > 4 || i >= l->n) return 0;
  l->ovl[n - 1] = i;
  return 1;
}
int WINAPI ImageList_GetImageInfo(HANDLE h, int i, IMAGEINFO *ii)
{
  LISTA *l = il(h);
  if (!l || !ii || i < 0 || i >= l->n) return 0;
  ii->hbmImage = l->img; ii->hbmMask = l->msk; ii->r1 = ii->r2 = 0;
  ii->rc.left = i * l->cx; ii->rc.top = 0; ii->rc.right = (i + 1) * l->cx; ii->rc.bottom = l->cy;
  return 1;
}
/* ILCF_MOVE (0): copiar la imagen; ILCF_SWAP (1): cambiarlas */
int WINAPI ImageList_Copy(HANDLE hd, int id, HANDLE hs, int is, u32 fl)
{
  LISTA *d = il(hd), *s = il(hs); int x, y;
  if (!d || !s || d->cx != s->cx || d->cy != s->cy || id < 0 || id >= d->n || is < 0 || is >= s->n) return 0;
  for (y = 0; y < d->cy; y++)
    for (x = 0; x < d->cx; x++) {
      u32 a = *pi(s, is, x, y), am = s->pmsk ? *pm(s, is, x, y) : 0;
      if (fl & 1) { *pi(s, is, x, y) = *pi(d, id, x, y); if (s->pmsk) *pm(s, is, x, y) = d->pmsk ? *pm(d, id, x, y) : 0; }
      *pi(d, id, x, y) = a;
      if (d->pmsk) *pm(d, id, x, y) = am;
    }
  return 1;
}
HANDLE WINAPI ImageList_Duplicate(HANDLE h)
{
  LISTA *l = il(h), *n; int y;
  if (!l || !(n = ImageList_Create(l->cx, l->cy, l->flags, l->n, l->crece)) || !il_cabe(n, l->n)) return NULL;
  for (y = 0; y < l->cy; y++) {
    copia_m(n->pimg + y * n->cx * n->cap, l->pimg + y * l->cx * l->cap, 4 * l->cx * l->n);
    if (n->pmsk && l->pmsk) copia_m(n->pmsk + y * n->cx * n->cap, l->pmsk + y * l->cx * l->cap, 4 * l->cx * l->n);
  }
  n->n = l->n; n->bk = l->bk;
  for (y = 0; y < 4; y++) n->ovl[y] = l->ovl[y];
  return n;
}
/* una lista nueva de una imagen: la i1 de la primera y, encima, la i2 de la
 * segunda desplazada (dx, dy); se ve lo que se ve en cualquiera de las dos */
HANDLE WINAPI ImageList_Merge(HANDLE h1, int i1, HANDLE h2, int i2, int dx, int dy)
{
  LISTA *a = il(h1), *b = il(h2), *n; int x0, y0, an, al, x, y;
  if (!a || !b || i1 < 0 || i1 >= a->n || i2 < 0 || i2 >= b->n) return NULL;
  if (dx < -IL_LADO || dx > IL_LADO || dy < -IL_LADO || dy > IL_LADO) return NULL;   /* (AUDITORÍA 0.8.25) sin vueltas */
  x0 = dx < 0 ? dx : 0; y0 = dy < 0 ? dy : 0;
  an = (a->cx > dx + b->cx ? a->cx : dx + b->cx) - x0;
  al = (a->cy > dy + b->cy ? a->cy : dy + b->cy) - y0;
  n = ImageList_Create(an, al, ILC_MASK | (a->flags & ~ILC_MASK), 1, 1);
  if (!n) return NULL;
  n->n = 1;
  for (y = 0; y < al; y++)
    for (x = 0; x < an; x++) { *pi(n, 0, x, y) = 0; *pm(n, 0, x, y) = 0xFFFFFF; }
  for (y = 0; y < a->cy; y++)
    for (x = 0; x < a->cx; x++)
      if (!a->pmsk || !*pm(a, i1, x, y)) { *pi(n, 0, x - x0, y - y0) = *pi(a, i1, x, y); *pm(n, 0, x - x0, y - y0) = 0; }
  for (y = 0; y < b->cy; y++)
    for (x = 0; x < b->cx; x++)
      if (!b->pmsk || !*pm(b, i2, x, y)) { *pi(n, 0, x + dx - x0, y + dy - y0) = *pi(b, i2, x, y); *pm(n, 0, x + dx - x0, y + dy - y0) = 0; }
  return n;
}

/* dibujar: se compone en un mapa aparte con lo que había debajo */
static u32 mezcla(u32 c, u32 f, int cuartos)  /* cuartos de f */
{
  u32 r = (((c >> 16) & 0xFF) * (4 - cuartos) + ((f >> 16) & 0xFF) * cuartos) / 4;
  u32 g = (((c >> 8) & 0xFF) * (4 - cuartos) + ((f >> 8) & 0xFF) * cuartos) / 4;
  u32 b = ((c & 0xFF) * (4 - cuartos) + (f & 0xFF) * cuartos) / 4;
  return (r << 16) | (g << 8) | b;
}
static int il_dibuja(LISTA *l, int i, HANDLE dc, int x, int y, int an, int al, int xb, int yb, u32 bk, u32 fg, u32 estilo, u32 rop)
{
  HANDLE t, a, va; u32 *b; int px, py, cuartos;
  if (!l || i < 0 || i >= l->n || !dc) return 0;
  if (xb < 0 || yb < 0 || xb >= l->cx || yb >= l->cy) return 0;   /* (AUDITORÍA 0.8.25) un xBitmap negativo leía fuera */
  if (an <= 0 || an > l->cx - xb) an = l->cx - xb;
  if (al <= 0 || al > l->cy - yb) al = l->cy - yb;
  if (an <= 0 || al <= 0) return 0;
  if (estilo & ILD_ROP) {           /* el mapa tal cual, con la operación que diga */
    a = CreateCompatibleDC(dc); va = SelectObject(a, l->img);
    BitBlt(dc, x, y, an, al, a, i * l->cx + xb, yb, rop);
    SelectObject(a, va); DeleteDC(a);
    return 1;
  }
  t = dib32(an, al, &b);
  if (!t || !b) { if (t) DeleteObject(t); return 0; }
  a = CreateCompatibleDC(dc); va = SelectObject(a, t);
  BitBlt(a, 0, 0, an, al, dc, x, y, SRCCOPY);            /* lo de debajo */
  if (bk == CLR_DEFAULT) bk = l->bk;
  if (fg == CLR_DEFAULT) fg = GetSysColor(COLOR_HIGHLIGHT);
  cuartos = (estilo & ILD_BLEND50) ? 2 : (estilo & ILD_BLEND25) ? 1 : 0;
  if (fg == CLR_NONE) cuartos = 0;
  for (py = 0; py < al; py++)
    for (px = 0; px < an; px++) {
      u32 c = *pi(l, i, px + xb, py + yb) & 0xFFFFFF, *d = b + py * an + px;
      int tr = l->pmsk && (*pm(l, i, px + xb, py + yb) & 0xFFFFFF);
      if (estilo & ILD_MASK) { *d = tr ? 0xFFFFFF : 0; continue; }
      if (tr) {
        if ((estilo & ILD_TRANSPARENT) || bk == CLR_NONE) continue;   /* se ve lo de debajo */
        c = rgb_de(bk);
      }
      if (cuartos) c = mezcla(c, rgb_de(fg), cuartos);
      *d = c;
    }
  BitBlt(dc, x, y, an, al, a, 0, 0, SRCCOPY);
  SelectObject(a, va); DeleteDC(a); DeleteObject(t);
  if ((estilo & ILD_OVERLAYMASK) && !(estilo & ILD_MASK)) {       /* la imagen de encima (INDEXTOOVERLAYMASK) */
    int o = ((estilo & ILD_OVERLAYMASK) >> 8) - 1;
    if (o >= 0 && o < 4 && l->ovl[o] >= 0 && l->ovl[o] != i)
      il_dibuja(l, l->ovl[o], dc, x, y, an, al, xb, yb, CLR_NONE, CLR_NONE, ILD_TRANSPARENT, 0);
  }
  return 1;
}
int WINAPI ImageList_Draw(HANDLE h, int i, HANDLE dc, int x, int y, u32 estilo)
{
  return il_dibuja(il(h), i, dc, x, y, 0, 0, 0, 0, CLR_DEFAULT, CLR_DEFAULT, estilo, 0);
}
int WINAPI ImageList_DrawEx(HANDLE h, int i, HANDLE dc, int x, int y, int an, int al, u32 bk, u32 fg, u32 estilo)
{
  return il_dibuja(il(h), i, dc, x, y, an, al, 0, 0, bk, fg, estilo, 0);
}
int WINAPI ImageList_DrawIndirect(IMAGELISTDRAWPARAMS *p)
{
  if (!p || p->cbSize < 56) return 0;
  return il_dibuja(il(p->himl), p->i, p->hdcDst, p->x, p->y, p->cx, p->cy, p->xBitmap, p->yBitmap, p->rgbBk, p->rgbFg, p->fStyle, p->dwRop);
}

/* ImageList_LoadImage: un mapa de los recursos, partido en casillas de cx */
HANDLE WINAPI ImageList_LoadImageA(HANDLE inst, const char *nombre, int cx, int crece, u32 mascara, u32 tipo, u32 fl)
{
  HANDLE b, h; BITMAP bm;
  if (tipo != 0) return NULL;                         /* solo IMAGE_BITMAP */
  b = LoadImageA(inst, nombre, 0, 0, 0, fl);
  if (!b || !GetObjectA(b, sizeof bm, &bm)) { if (b) DeleteObject(b); return NULL; }
  if (cx <= 0) cx = bm.bmHeight;
  h = ImageList_Create(cx, bm.bmHeight, (mascara != CLR_NONE ? ILC_MASK : 0) | 0x18, bm.bmWidth / cx, crece);
  if (h) {
    if (mascara != CLR_NONE) ImageList_AddMasked(h, b, mascara);
    else ImageList_Add(h, b, NULL);
  }
  DeleteObject(b);
  return h;
}
static void de_w_(char *d, const u16 *s, int cabe);
HANDLE WINAPI ImageList_LoadImageW(HANDLE inst, const u16 *nombre, int cx, int crece, u32 mascara, u32 tipo, u32 fl)
{
  char n[260];
  if ((u32)nombre < 0x10000) return ImageList_LoadImageA(inst, (const char *)nombre, cx, crece, mascara, tipo, fl);
  de_w_(n, nombre, sizeof n);
  return ImageList_LoadImageA(inst, n, cx, crece, mascara, tipo, fl);
}

/* ---- arrastrar una imagen (ImageList_BeginDrag...) ----
 * Una lista propia con la imagen (y su punto caliente); al enseñarla se
 * guarda lo que hay debajo y se pinta con transparencia; al moverla o
 * esconderla se repone. Las coordenadas, como en Windows: desde la esquina
 * de arriba a la izquierda de la ventana bloqueada (la de DragEnter), o de
 * la pantalla si es NULL. */
static struct { LISTA *l; int dx, dy; HANDLE w; int x, y, visible, dentro; HANDLE fondo; int fx, fy; } arr;
static HANDLE arr_dc(int *ox, int *oy)
{
  *ox = *oy = 0;
  if (arr.w) {
    RECT r; POINT p = { 0, 0 };
    GetWindowRect(arr.w, &r); ClientToScreen(arr.w, &p);
    *ox = p.x - r.left; *oy = p.y - r.top;   /* lo de fuera: el DC es el de dentro */
  }
  return GetDC(arr.w);
}
static void arr_esconde(void)
{
  HANDLE dc, a, va; int ox, oy;
  if (!arr.visible || !arr.fondo) { arr.visible = 0; return; }
  dc = arr_dc(&ox, &oy); a = CreateCompatibleDC(dc); va = SelectObject(a, arr.fondo);
  BitBlt(dc, arr.fx - ox, arr.fy - oy, arr.l->cx, arr.l->cy, a, 0, 0, SRCCOPY);
  SelectObject(a, va); DeleteDC(a); ReleaseDC(arr.w, dc);
  arr.visible = 0;
}
static void arr_ensena(void)
{
  HANDLE dc, a, va; int ox, oy; u32 *b;
  if (arr.visible || !arr.l || !arr.dentro) return;
  if (!arr.fondo) arr.fondo = dib32(arr.l->cx, arr.l->cy, &b);
  if (!arr.fondo) return;
  arr.fx = arr.x - arr.dx; arr.fy = arr.y - arr.dy;
  dc = arr_dc(&ox, &oy); a = CreateCompatibleDC(dc); va = SelectObject(a, arr.fondo);
  BitBlt(a, 0, 0, arr.l->cx, arr.l->cy, dc, arr.fx - ox, arr.fy - oy, SRCCOPY);
  SelectObject(a, va); DeleteDC(a);
  il_dibuja(arr.l, 0, dc, arr.fx - ox, arr.fy - oy, 0, 0, 0, 0, CLR_NONE, CLR_NONE, ILD_TRANSPARENT, 0);
  ReleaseDC(arr.w, dc);
  arr.visible = 1;
}
static void arr_suelta(void)
{
  arr_esconde();
  if (arr.l) ImageList_Destroy(arr.l);
  if (arr.fondo) DeleteObject(arr.fondo);
  arr.l = NULL; arr.fondo = NULL; arr.dentro = 0; arr.w = NULL;
}
int WINAPI ImageList_BeginDrag(HANDLE h, int i, int dx, int dy)
{
  LISTA *l = il(h), *n;
  if (!l || i < 0 || i >= l->n) return 0;
  arr_suelta();
  n = ImageList_Create(l->cx, l->cy, l->flags | ILC_MASK, 1, 1);
  if (!n) return 0;
  n->n = 1;
  {
    int x, y;
    for (y = 0; y < l->cy; y++)
      for (x = 0; x < l->cx; x++) { *pi(n, 0, x, y) = *pi(l, i, x, y); *pm(n, 0, x, y) = l->pmsk ? *pm(l, i, x, y) : 0; }
  }
  arr.l = n; arr.dx = dx; arr.dy = dy; arr.visible = 0; arr.dentro = 0;
  return 1;
}
void WINAPI ImageList_EndDrag(void) { arr_suelta(); }
int WINAPI ImageList_DragEnter(HANDLE w, int x, int y)
{
  if (!arr.l || (w && !IsWindow(w))) return 0;
  arr_esconde();
  arr.w = w; arr.x = x; arr.y = y; arr.dentro = 1;
  arr_ensena();
  return 1;
}
int WINAPI ImageList_DragLeave(HANDLE w)
{
  if (!arr.l) return 0;
  (void)w;
  arr_esconde();
  arr.dentro = 0;
  return 1;
}
int WINAPI ImageList_DragMove(int x, int y)
{
  int v;
  if (!arr.l) return 0;
  v = arr.visible;
  arr_esconde();
  arr.x = x; arr.y = y;
  if (v) arr_ensena();
  return 1;
}
int WINAPI ImageList_DragShowNolock(int ver)
{
  if (!arr.l) return 0;
  if (ver) arr_ensena(); else arr_esconde();
  return 1;
}
HANDLE WINAPI ImageList_GetDragImage(POINT *p, POINT *caliente)
{
  if (!arr.l) return NULL;
  if (p) { p->x = arr.x; p->y = arr.y; }
  if (caliente) { caliente->x = arr.dx; caliente->y = arr.dy; }
  return arr.l;
}
/* el cursor de arrastre: se junta con la imagen que se arrastra (Merge) */
int WINAPI ImageList_SetDragCursorImage(HANDLE h, int i, int dx, int dy)
{
  LISTA *n, *viejo = arr.l; int v;
  if (!arr.l || !il(h)) return 0;
  n = ImageList_Merge(arr.l, 0, h, i, dx, dy);
  if (!n) return 0;
  v = arr.visible;
  arr_esconde();
  if (arr.fondo) { DeleteObject(arr.fondo); arr.fondo = NULL; }
  arr.l = n;
  ImageList_Destroy(viejo);
  if (v) arr_ensena();
  return 1;
}

/* ---- ImageList_Write y ImageList_Read: el formato de Windows en un IStream ----
 * La cabecera ILHEAD (28 octetos: 'IL', 0x0101, cuántas, cuántas caben,
 * cuánto crece, cx, cy, el color de fondo, las banderas y las cuatro de
 * encima) y, detrás, un BMP con las imágenes de cuatro en cuatro por fila
 * y, con ILC_MASK, otro de un bit con la máscara. */
typedef int (WINAPI *ST_RW)(void *, void *, u32, u32 *);
static int st_es(void *st, const void *p, u32 n) { u32 h = 0; return ((ST_RW)((void **)*(void **)st)[4])(st, (void *)p, n, &h) >= 0 && h == n; }
static int st_le(void *st, void *p, u32 n) { u32 h = 0; return ((ST_RW)((void **)*(void **)st)[3])(st, p, n, &h) >= 0 && h == n; }
static void pon16(u8 *p, u32 v) { p[0] = v; p[1] = v >> 8; }
static void pon32(u8 *p, u32 v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static u32 lee16(const u8 *p) { return p[0] | p[1] << 8; }
static u32 lee32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
#define IL_FILA 4
static int il_bmp_es(void *st, LISTA *l, int masc)
{
  int filas = (l->n + IL_FILA - 1) / IL_FILA, an = l->cx * IL_FILA, al, bpp = masc ? 1 : ((l->flags & 0xFE) == ILC_COLOR32 ? 32 : 24);
  u32 paso, tam, cab = 14 + 40 + (masc ? 8 : 0), y, x, ok = 1;
  u8 h[62], *fila;
  if (filas < 1) filas = 1;
  al = filas * l->cy;
  paso = ((an * bpp + 31) / 32) * 4;
  tam = paso * al;
  for (x = 0; x < sizeof h; x++) h[x] = 0;
  h[0] = 'B'; h[1] = 'M'; pon32(h + 2, cab + tam); pon32(h + 10, cab);
  pon32(h + 14, 40); pon32(h + 18, an); pon32(h + 22, al); pon16(h + 26, 1); pon16(h + 28, bpp); pon32(h + 34, tam);
  if (masc) { pon32(h + 46, 2); pon32(h + 58, 0xFFFFFF); }    /* la paleta: negro y blanco */
  if (!st_es(st, h, cab)) return 0;
  fila = pide(paso);
  if (!fila) return 0;
  for (y = al; ok && y-- > 0;) {               /* de abajo arriba */
    for (x = 0; x < paso; x++) fila[x] = 0;
    for (x = 0; x < (u32)an; x++) {
      int i = (y / l->cy) * IL_FILA + x / l->cx;
      u32 c = 0;
      if (i < l->n) c = masc ? *pm(l, i, x % l->cx, y % l->cy) : *pi(l, i, x % l->cx, y % l->cy);
      if (masc) { if (c & 0xFFFFFF) fila[x / 8] |= 0x80 >> (x % 8); }
      else if (bpp == 32) pon32(fila + 4 * x, c & 0xFFFFFF);
      else { fila[3 * x] = c; fila[3 * x + 1] = c >> 8; fila[3 * x + 2] = c >> 16; }
    }
    ok = st_es(st, fila, paso);
  }
  suelta(fila);
  return ok;
}
int WINAPI ImageList_Write(HANDLE h, void *st)
{
  LISTA *l = il(h); u8 c[28]; int k;
  if (!l || !st) return 0;
  pon16(c, 0x4C49); pon16(c + 2, 0x101); pon16(c + 4, l->n); pon16(c + 6, l->cap); pon16(c + 8, l->crece);
  pon16(c + 10, l->cx); pon16(c + 12, l->cy); pon32(c + 14, l->bk); pon16(c + 18, l->flags);
  for (k = 0; k < 4; k++) pon16(c + 20 + 2 * k, (u16)l->ovl[k]);
  if (!st_es(st, c, 28) || !il_bmp_es(st, l, 0)) return 0;
  if (l->pmsk && !il_bmp_es(st, l, 1)) return 0;
  return 1;
}
/* un BMP del flujo: se leen sus puntos (1, 4, 8, 16, 24 o 32 bits) y se
 * reparten por las casillas */
static int il_bmp_le(void *st, LISTA *l, int masc)
{
  u8 h[54], *pal = NULL, *bits = NULL; u32 off, an, bpp, comp, npal, paso, y, x, tam; int al, abajo = 1, ok = 0;
  if (!st_le(st, h, 54) || h[0] != 'B' || h[1] != 'M' || lee32(h + 14) < 40) return 0;
  off = lee32(h + 10); an = lee32(h + 18); al = (int)lee32(h + 22); bpp = lee16(h + 28); comp = lee32(h + 30); npal = lee32(h + 46);
  if (al < 0) { al = -al; abajo = 0; }
  if (!an || !al || an > 16384 || al > 16384 || (comp != 0 && comp != 3) || off < 54 || off - 54 > 1024 + 12) return 0;
  /* (AUDITORÍA 0.8.25) solo las profundidades que se saben leer: con otra
   * (2, 64...) la fila medía menos de lo que se leía de ella */
  if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) return 0;
  if (l->cx <= 0 || l->cy <= 0) return 0;
  if (bpp <= 8 && !npal) npal = 1u << bpp;
  if (off > 54) {                               /* la paleta (o las máscaras de BI_BITFIELDS) y lo que haya */
    pal = pide(off - 54);
    if (!pal || !st_le(st, pal, off - 54)) goto fin;
  }
  paso = ((an * bpp + 31) / 32) * 4;
  tam = paso * al;
  bits = pide(tam);
  if (!bits || !st_le(st, bits, tam)) goto fin;
  for (y = 0; y < (u32)al; y++) {
    const u8 *f = bits + (abajo ? (al - 1 - y) : y) * paso;
    for (x = 0; x < an; x++) {
      u32 c, ix = 0; int i = (y / l->cy) * (an / l->cx) + x / l->cx;
      if (i >= l->n || x / l->cx >= an / l->cx) continue;
      switch (bpp) {
      case 1: ix = (f[x / 8] >> (7 - x % 8)) & 1; break;
      case 4: ix = (f[x / 2] >> (x % 2 ? 0 : 4)) & 15; break;
      case 8: ix = f[x]; break;
      }
      if (bpp <= 8) c = pal && 4 * ix + 3 < off - 54 ? lee32(pal + 4 * ix) & 0xFFFFFF : (ix ? 0xFFFFFF : 0);
      else if (bpp == 16) { u32 v = lee16(f + 2 * x); c = ((v >> 10 & 31) * 255 / 31) << 16 | ((v >> 5 & 31) * 255 / 31) << 8 | (v & 31) * 255 / 31; }
      else if (bpp == 24) c = f[3 * x] | f[3 * x + 1] << 8 | f[3 * x + 2] << 16;
      else c = lee32(f + 4 * x) & 0xFFFFFF;
      if (masc) *pm(l, i, x % l->cx, y % l->cy) = (c & 0xFFFFFF) >= 0x808080 ? 0xFFFFFF : 0;
      else *pi(l, i, x % l->cx, y % l->cy) = c;
    }
  }
  ok = 1;
fin:
  suelta(pal); suelta(bits);
  return ok;
}
HANDLE WINAPI ImageList_Read(void *st)
{
  u8 c[28]; LISTA *l; int k;
  if (!st || !st_le(st, c, 28) || lee16(c) != 0x4C49 || lee16(c + 2) != 0x101) return NULL;
  l = ImageList_Create((short)lee16(c + 10), (short)lee16(c + 12), lee16(c + 18), lee16(c + 6), lee16(c + 8));
  if (!l) return NULL;
  if (!il_cabe(l, lee16(c + 4))) { ImageList_Destroy(l); return NULL; }
  l->n = lee16(c + 4);
  l->bk = lee32(c + 14);
  for (k = 0; k < 4; k++) l->ovl[k] = (short)lee16(c + 20 + 2 * k);
  for (k = 0; k < l->n; k++) il_vacia(l, k);
  if (!il_bmp_le(st, l, 0) || (l->pmsk && !il_bmp_le(st, l, 1))) { ImageList_Destroy(l); return NULL; }
  return l;
}

/* ---- las barras planas (FlatSB_...) ----
 * Las barras de desplazamiento «planas» de la Internet Explorer 4: se dibujan
 * como las normales (como en Windows XP y después, con los estilos visuales)
 * y van sobre las de USER32; sus propiedades (WSB_PROP_...) se guardan y se
 * devuelven por ventana. */
#define FSB_MAX 32
#define WSB_PROPS 13
static struct { HANDLE w; int v[WSB_PROPS]; } fsb[FSB_MAX];
static int fsb_de(HANDLE w)
{
  int k;
  for (k = 0; k < FSB_MAX; k++)
    if (fsb[k].w == w && w) return k;
  return -1;
}
int WINAPI InitializeFlatSB(HANDLE w)
{
  int k, libre = -1;
  if (!w || !IsWindow(w)) return 0;
  for (k = 0; k < FSB_MAX; k++) {
    if (fsb[k].w && !IsWindow(fsb[k].w)) fsb[k].w = NULL;   /* (de ventanas que ya no están) */
    if (fsb[k].w == w) return 1;
    if (!fsb[k].w && libre < 0) libre = k;
  }
  if (libre < 0) return 0;
  fsb[libre].w = w;
  /* CYVSCROLL, CXHSCROLL, CYHSCROLL, CXVSCROLL, CXHTHUMB, CYVTHUMB, VBKGCOLOR, HBKGCOLOR, VSTYLE, HSTYLE, WINSTYLE, PALETTE, GUTTER */
  fsb[libre].v[0] = GetSystemMetrics(20); fsb[libre].v[1] = GetSystemMetrics(21);
  fsb[libre].v[2] = GetSystemMetrics(3); fsb[libre].v[3] = GetSystemMetrics(2);
  fsb[libre].v[4] = GetSystemMetrics(10); fsb[libre].v[5] = GetSystemMetrics(9);
  fsb[libre].v[6] = fsb[libre].v[7] = GetSysColor(0);         /* COLOR_SCROLLBAR */
  fsb[libre].v[8] = fsb[libre].v[9] = 0;                      /* FSB_REGULAR_MODE */
  fsb[libre].v[10] = GetWindowLongA(w, -16) & 0x00300000;     /* WS_HSCROLL | WS_VSCROLL */
  fsb[libre].v[11] = 0; fsb[libre].v[12] = 2;
  return 1;
}
u32 WINAPI UninitializeFlatSB(HANDLE w)
{
  int k = fsb_de(w);
  if (k < 0) return 1;              /* S_FALSE: no estaba */
  fsb[k].w = NULL;
  return 0;                         /* S_OK */
}
static int fsb_bit(int p) { int k; for (k = 0; k < WSB_PROPS; k++) if (p == 1 << k) return k; return -1; }
int WINAPI FlatSB_GetScrollProp(HANDLE w, int p, int *v)
{
  int k = fsb_de(w), b = fsb_bit(p);
  if (k < 0 || b < 0 || !v) return 0;
  *v = b == 10 ? (GetWindowLongA(w, -16) & 0x00300000) : fsb[k].v[b];
  return 1;
}
int WINAPI FlatSB_SetScrollProp(HANDLE w, u32 p, int v, int pinta)
{
  int k = fsb_de(w), b = fsb_bit(p);
  if (k < 0 || b < 0 || b == 10) return 0;     /* (WINSTYLE solo se lee) */
  fsb[k].v[b] = v;
  if (pinta) InvalidateRect(w, NULL, 1);
  return 1;
}
int WINAPI GetScrollInfo(HANDLE, int, void *);
int WINAPI SetScrollInfo(HANDLE, int, const void *, int);
int WINAPI GetScrollPos(HANDLE, int);
int WINAPI SetScrollPos(HANDLE, int, int, int);
int WINAPI GetScrollRange(HANDLE, int, int *, int *);
int WINAPI SetScrollRange(HANDLE, int, int, int, int);
int WINAPI ShowScrollBar(HANDLE, int, int);
int WINAPI EnableScrollBar(HANDLE, u32, u32);
int WINAPI FlatSB_GetScrollInfo(HANDLE w, int n, void *si) { return GetScrollInfo(w, n, si); }
int WINAPI FlatSB_SetScrollInfo(HANDLE w, int n, const void *si, int p) { return SetScrollInfo(w, n, si, p); }
int WINAPI FlatSB_GetScrollPos(HANDLE w, int n) { return GetScrollPos(w, n); }
int WINAPI FlatSB_SetScrollPos(HANDLE w, int n, int pos, int p) { return SetScrollPos(w, n, pos, p); }
int WINAPI FlatSB_GetScrollRange(HANDLE w, int n, int *a, int *b) { return GetScrollRange(w, n, a, b); }
int WINAPI FlatSB_SetScrollRange(HANDLE w, int n, int a, int b, int p) { return SetScrollRange(w, n, a, b, p); }
int WINAPI FlatSB_ShowScrollBar(HANDLE w, int n, int s) { return ShowScrollBar(w, n, s); }
int WINAPI FlatSB_EnableScrollBar(HANDLE w, int n, u32 a) { return EnableScrollBar(w, n, a); }

/* ---- _TrackMouseEvent: la de USER32 (si la tiene; la de Hispa Ventanas, no) ---- */
int WINAPI _TrackMouseEvent(void *t)
{
  static int (WINAPI *f)(void *);
  if (!f) {
    HANDLE u = GetModuleHandleA("USER32.DLL");
    f = u ? (int (WINAPI *)(void *))GetProcAddress(u, "TrackMouseEvent") : NULL;
  }
  return f ? f(t) : 0;
}

/* ---- textos en Unicode: UTF-16 <-> la página 1252 ---- */
static const u16 cp80[32] = { 0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F,
  0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178 };
static char de_uni_(u16 w)
{
  int k;
  if (w < 0x80 || (w >= 0xA0 && w < 0x100)) return (char)w;
  for (k = 0; k < 32; k++) if (cp80[k] == w) return (char)(0x80 + k);
  return '?';
}
static u16 a_uni_(u8 c) { return c >= 0x80 && c < 0xA0 ? cp80[c - 0x80] : c; }
static void de_w_(char *d, const u16 *s, int cabe)
{
  int k;
  for (k = 0; s && s[k] && k + 1 < cabe; k++) d[k] = de_uni_(s[k]);
  d[k] = 0;
}
static char *copia_w(const u16 *s)          /* un texto de UTF-16 a uno nuevo de 1252 */
{
  int n = 0; char *d;
  if (!s) return NULL;
  while (s[n]) n++;
  d = pide(n + 1);
  if (d) de_w_(d, s, n + 1);
  return d;
}
static int a_w_(u16 *d, const char *s, int cabe)   /* lo que cabe, con el 0 */
{
  int k;
  if (cabe <= 0) return 0;
  for (k = 0; s && s[k] && k + 1 < cabe; k++) d[k] = a_uni_((u8)s[k]);
  d[k] = 0;
  return k;
}

/* ---- las pestañas ---- */
#define TCM_FIRST 0x1300
#define TCM_GETIMAGELIST (TCM_FIRST + 2)
#define TCM_SETIMAGELIST (TCM_FIRST + 3)
#define TCM_GETITEMCOUNT (TCM_FIRST + 4)
#define TCM_GETITEMA (TCM_FIRST + 5)
#define TCM_SETITEMA (TCM_FIRST + 6)
#define TCM_INSERTITEMA (TCM_FIRST + 7)
#define TCM_DELETEITEM (TCM_FIRST + 8)
#define TCM_DELETEALLITEMS (TCM_FIRST + 9)
#define TCM_GETITEMRECT (TCM_FIRST + 10)
#define TCM_GETCURSEL (TCM_FIRST + 11)
#define TCM_SETCURSEL (TCM_FIRST + 12)
#define TCM_HITTEST (TCM_FIRST + 13)
#define TCM_SETITEMEXTRA (TCM_FIRST + 14)
#define TCM_ADJUSTRECT (TCM_FIRST + 40)
#define TCM_GETITEMW (TCM_FIRST + 60)
#define TCM_SETITEMW (TCM_FIRST + 61)
#define TCM_INSERTITEMW (TCM_FIRST + 62)
#define TCM_SETITEMSIZE (TCM_FIRST + 41)
#define TCM_GETROWCOUNT (TCM_FIRST + 44)
#define TCM_GETCURFOCUS (TCM_FIRST + 47)
#define TCM_SETCURFOCUS (TCM_FIRST + 48)
#define TCIF_TEXT 1
#define TCIF_IMAGE 2
#define TCIF_PARAM 8
#define TCS_BOTTOM 2
#define TCN_SELCHANGE (-551)
#define TCN_SELCHANGING (-552)
#define TAB_ALTO 24
#define TAB_MAX 64
typedef struct { char *texto; int imagen; u32 extra[8]; } PESTANA;
typedef struct { int n, sel, nextra; LISTA *imagenes; PESTANA p[TAB_MAX]; } PESTANAS;

static int tab_ancho(PESTANAS *t, int i)
{
  int w = largo(t->p[i].texto) * 8 + 16;
  if (t->imagenes && t->p[i].imagen >= 0) w += t->imagenes->cx + 4;
  return w;
}
static void tab_rect(HANDLE w, PESTANAS *t, int i, RECT *r)
{
  RECT c; int k, x = 2;
  GetClientRect(w, &c);
  for (k = 0; k < i; k++) x += tab_ancho(t, k);
  r->left = x; r->right = x + tab_ancho(t, i);
  if (GetWindowLongA(w, -16) & TCS_BOTTOM) { r->top = c.bottom - TAB_ALTO; r->bottom = c.bottom; }
  else { r->top = 0; r->bottom = TAB_ALTO; }
}
static void tab_avisa(HANDLE w, int codigo, int *r)
{
  NMHDR n;
  n.hwndFrom = w; n.idFrom = GetDlgCtrlID(w); n.code = codigo;
  *r = SendMessageA(GetParent(w), WM_NOTIFY, n.idFrom, (u32)&n);
}
static void tab_dar(PESTANAS *t, int i, TCITEMA *it)
{
  if (it->mask & TCIF_TEXT && it->pszText && it->cchTextMax > 0) {
    int k, n = largo(t->p[i].texto);
    if (n >= it->cchTextMax) n = it->cchTextMax - 1;
    for (k = 0; k < n; k++) it->pszText[k] = t->p[i].texto[k];
    it->pszText[n] = 0;
  }
  if (it->mask & TCIF_IMAGE) it->iImage = t->p[i].imagen;
  if (it->mask & TCIF_PARAM) {
    int k; u32 *d = &it->lParam;
    if (t->nextra <= 4) d[0] = t->p[i].extra[0];
    else for (k = 0; k < t->nextra / 4 && k < 8; k++) d[k] = t->p[i].extra[k];
  }
}
static void tab_poner(PESTANAS *t, int i, TCITEMA *it)
{
  if (it->mask & TCIF_TEXT) { suelta(t->p[i].texto); t->p[i].texto = copia(it->pszText); }
  if (it->mask & TCIF_IMAGE) t->p[i].imagen = it->iImage;
  if (it->mask & TCIF_PARAM) {
    int k; u32 *d = &it->lParam;
    if (t->nextra <= 4) t->p[i].extra[0] = d[0];
    else for (k = 0; k < t->nextra / 4 && k < 8; k++) t->p[i].extra[k] = d[k];
  }
}
static int WINAPI tab_proc(HANDLE w, u32 m, u32 wp, u32 lp)
{
  PESTANAS *t = datos(w);
  switch (m) {
  case WM_CREATE:
    t = pide(sizeof *t);
    if (!t) return -1;
    t->sel = -1; t->nextra = 4;
    SetWindowLongA(w, GWL_USERDATA, (int)t);
    return 0;
  case WM_DESTROY: {
    int i;
    if (t) { for (i = 0; i < t->n; i++) suelta(t->p[i].texto); suelta(t); }
    SetWindowLongA(w, GWL_USERDATA, 0);
    return 0;
  }
  case TCM_INSERTITEMW:                   /* (en Unicode: el texto, a 1252, y como las A) */
  case TCM_SETITEMW: {
    TCITEMA a = *(TCITEMA *)lp; int r;
    char *txt = (a.mask & TCIF_TEXT) ? copia_w((const u16 *)a.pszText) : NULL;
    a.pszText = txt;
    if (a.mask & TCIF_PARAM && t && t->nextra > 4) {      /* los octetos de más van detrás: se copian */
      u32 buf[16]; int k; u8 *o = (u8 *)lp, *dd = (u8 *)buf;
      for (k = 0; k < (int)sizeof(TCITEMA) + t->nextra - 4 && k < (int)sizeof buf; k++) dd[k] = o[k];
      ((TCITEMA *)buf)->pszText = txt;
      r = tab_proc(w, m == TCM_INSERTITEMW ? TCM_INSERTITEMA : TCM_SETITEMA, wp, (u32)buf);
    } else
      r = tab_proc(w, m == TCM_INSERTITEMW ? TCM_INSERTITEMA : TCM_SETITEMA, wp, (u32)&a);
    suelta(txt);
    return r;
  }
  case TCM_GETITEMW: {
    TCITEMA *a = (TCITEMA *)lp; u16 *wt = (u16 *)a->pszText; int n = a->cchTextMax, r;
    char tmp[260];
    if ((a->mask & TCIF_TEXT) && wt && n > 0) { a->pszText = tmp; a->cchTextMax = n < (int)sizeof tmp ? n : (int)sizeof tmp; }
    r = tab_proc(w, TCM_GETITEMA, wp, lp);
    if ((a->mask & TCIF_TEXT) && wt && n > 0) {
      a->pszText = (char *)wt; a->cchTextMax = n;
      a_w_(wt, r ? tmp : "", n);
    }
    return r;
  }
  case TCM_SETITEMEXTRA:
    if (!t || t->n || wp > 32) return 0;
    t->nextra = wp;
    return 1;
  case TCM_GETITEMCOUNT:
    return t ? t->n : 0;
  case TCM_INSERTITEMA: {
    int i = wp, k;
    if (!t || t->n >= TAB_MAX) return -1;
    if (i < 0 || i > t->n) i = t->n;
    for (k = t->n; k > i; k--) t->p[k] = t->p[k - 1];
    t->p[i].texto = NULL; t->p[i].imagen = -1;
    for (k = 0; k < 8; k++) t->p[i].extra[k] = 0;
    t->n++;
    tab_poner(t, i, (TCITEMA *)lp);
    if (t->sel >= i && t->sel >= 0 && t->n > 1) t->sel++;
    if (t->sel < 0) t->sel = 0;
    InvalidateRect(w, NULL, 1);
    return i;
  }
  case TCM_SETITEMA:
    if (!t || (int)wp < 0 || (int)wp >= t->n) return 0;
    tab_poner(t, wp, (TCITEMA *)lp);
    InvalidateRect(w, NULL, 1);
    return 1;
  case TCM_GETITEMA:
    if (!t || (int)wp < 0 || (int)wp >= t->n) return 0;
    tab_dar(t, wp, (TCITEMA *)lp);
    return 1;
  case TCM_DELETEITEM: {
    int k;
    if (!t || (int)wp < 0 || (int)wp >= t->n) return 0;
    suelta(t->p[wp].texto);
    for (k = wp; k < t->n - 1; k++) t->p[k] = t->p[k + 1];
    t->n--;
    if (t->sel >= t->n) t->sel = t->n - 1;
    InvalidateRect(w, NULL, 1);
    return 1;
  }
  case TCM_DELETEALLITEMS: {
    int k;
    if (!t) return 0;
    for (k = 0; k < t->n; k++) suelta(t->p[k].texto);
    t->n = 0; t->sel = -1;
    InvalidateRect(w, NULL, 1);
    return 1;
  }
  case TCM_GETCURSEL:
  case TCM_GETCURFOCUS:
    return t ? t->sel : -1;
  case TCM_SETCURSEL:
  case TCM_SETCURFOCUS: {
    int antes;
    if (!t || (int)wp >= t->n) return -1;
    antes = t->sel; t->sel = wp;
    InvalidateRect(w, NULL, 1);
    return antes;
  }
  case TCM_GETITEMRECT:
    if (!t || (int)wp < 0 || (int)wp >= t->n) return 0;
    tab_rect(w, t, wp, (RECT *)lp);
    return 1;
  case TCM_HITTEST: {
    POINT *p = (POINT *)lp; int i; RECT r;
    if (!t) return -1;
    for (i = 0; i < t->n; i++) {
      tab_rect(w, t, i, &r);
      if (p->x >= r.left && p->x < r.right && p->y >= r.top && p->y < r.bottom) return i;
    }
    return -1;
  }
  case TCM_ADJUSTRECT: {
    RECT *r = (RECT *)lp; int abajo = GetWindowLongA(w, -16) & TCS_BOTTOM;
    if (wp) {                   /* de lo de dentro a todo */
      if (abajo) r->bottom += TAB_ALTO; else r->top -= TAB_ALTO;
      r->left -= 2; r->right += 2;
    } else {
      if (abajo) r->bottom -= TAB_ALTO; else r->top += TAB_ALTO;
      r->left += 2; r->right -= 2;
    }
    return 0;
  }
  case TCM_SETIMAGELIST: {
    LISTA *a = t ? t->imagenes : NULL;
    if (t) t->imagenes = (LISTA *)lp;
    return (int)a;
  }
  case TCM_GETIMAGELIST:
    return t ? (int)t->imagenes : 0;
  case TCM_GETROWCOUNT:
    return 1;
  case TCM_SETITEMSIZE:
    return 0;
  case WM_LBUTTONDOWN: {
    POINT p; int i, r;
    p.x = (short)(lp & 0xFFFF); p.y = (short)(lp >> 16);
    i = tab_proc(w, TCM_HITTEST, 0, (u32)&p);
    if (i >= 0 && t && i != t->sel) {
      tab_avisa(w, TCN_SELCHANGING, &r);
      if (r) return 0;
      t->sel = i;
      InvalidateRect(w, NULL, 1);
      tab_avisa(w, TCN_SELCHANGE, &r);
    }
    return 0;
  }
  case WM_PAINT: {
    PAINTSTRUCT ps; RECT c, r; int i, abajo = GetWindowLongA(w, -16) & TCS_BOTTOM;
    HANDLE dc = BeginPaint(w, &ps);
    GetClientRect(w, &c);
    r = c;
    if (abajo) r.bottom -= TAB_ALTO - 1; else r.top += TAB_ALTO - 1;
    FillRect(dc, &c, GetSysColorBrush(COLOR_BTNFACE));
    DrawEdge(dc, &r, EDGE_RAISED, BF_RECT);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    for (i = 0; t && i < t->n; i++) {
      tab_rect(w, t, i, &r);
      if (i != t->sel) { if (abajo) r.bottom -= 2; else r.top += 2; }
      else FillRect(dc, &r, GetSysColorBrush(COLOR_BTNFACE));
      DrawEdge(dc, &r, EDGE_RAISED, abajo ? BF_LEFT | BF_RIGHT | BF_BOTTOM : BF_LEFT | BF_RIGHT | BF_TOP);
      r.left += 6;
      if (t->imagenes && t->p[i].imagen >= 0) {
        ImageList_Draw(t->imagenes, t->p[i].imagen, dc, r.left, r.top + (r.bottom - r.top - t->imagenes->cy) / 2, 0);
        r.left += t->imagenes->cx + 4;
      }
      if (t->p[i].texto) DrawTextA(dc, t->p[i].texto, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    EndPaint(w, &ps);
    return 0;
  }
  }
  return DefWindowProcA(w, m, wp, lp);
}

/* ---- la barra de progreso ---- */
#define PBM_SETRANGE (WM_USER + 1)
#define PBM_SETPOS (WM_USER + 2)
#define PBM_DELTAPOS (WM_USER + 3)
#define PBM_SETSTEP (WM_USER + 4)
#define PBM_STEPIT (WM_USER + 5)
#define PBM_SETRANGE32 (WM_USER + 6)
#define PBM_GETRANGE (WM_USER + 7)
#define PBM_GETPOS (WM_USER + 8)
typedef struct { int min, max, pos, paso; } PROGRESO;
static int WINAPI pb_proc(HANDLE w, u32 m, u32 wp, u32 lp)
{
  PROGRESO *p = datos(w);
  int antes;
  switch (m) {
  case WM_CREATE:
    p = pide(sizeof *p);
    if (!p) return -1;
    p->max = 100; p->paso = 10;
    SetWindowLongA(w, GWL_USERDATA, (int)p);
    return 0;
  case WM_DESTROY:
    suelta(p);
    SetWindowLongA(w, GWL_USERDATA, 0);
    return 0;
  }
  if (!p) return DefWindowProcA(w, m, wp, lp);
  antes = p->pos;
  switch (m) {
  case PBM_SETRANGE:
    antes = p->min | (p->max << 16);
    p->min = lp & 0xFFFF; p->max = lp >> 16;
    break;
  case PBM_SETRANGE32:
    antes = p->min | (p->max << 16);
    p->min = wp; p->max = lp;
    break;
  case PBM_GETRANGE:
    return wp ? p->min : p->max;
  case PBM_SETPOS: p->pos = wp; break;
  case PBM_DELTAPOS: p->pos += wp; break;
  case PBM_SETSTEP: antes = p->paso; p->paso = wp; break;
  case PBM_STEPIT: p->pos += p->paso; if (p->pos > p->max) p->pos = p->min; break;
  case PBM_GETPOS: return p->pos;
  case WM_PAINT: {
    PAINTSTRUCT ps; RECT c, r;
    HANDLE dc = BeginPaint(w, &ps);
    GetClientRect(w, &c);
    FillRect(dc, &c, GetSysColorBrush(COLOR_BTNFACE));
    DrawEdge(dc, &c, BDR_SUNKENOUTER, BF_RECT);
    r = c; r.left += 2; r.top += 2; r.bottom -= 2;
    if (p->max > p->min) {
      int x = p->pos < p->min ? p->min : p->pos > p->max ? p->max : p->pos;
      r.right = r.left + (c.right - 4) * (x - p->min) / (p->max - p->min);
      FillRect(dc, &r, GetSysColorBrush(COLOR_HIGHLIGHT));
    }
    EndPaint(w, &ps);
    return 0;
  }
  default:
    return DefWindowProcA(w, m, wp, lp);
  }
  if (p->pos < p->min) p->pos = p->min;
  if (p->pos > p->max) p->pos = p->max;
  InvalidateRect(w, NULL, 0);
  return antes;
}

/* ---- inicio ---- */
static HANDLE yo;
static int hechas;
static void registra(const char *nombre, WNDPROC f)
{
  WNDCLASSA c;
  int i; char *p = (char *)&c;
  for (i = 0; i < (int)sizeof c; i++) p[i] = 0;
  c.style = 8;                          /* CS_DBLCLKS */
  c.lpfnWndProc = f; c.hInstance = yo;
  c.hbrBackground = (HANDLE)(COLOR_BTNFACE + 1);
  c.lpszClassName = nombre;
  RegisterClassA(&c);
}
static void registra_todas(void)
{
  if (hechas) return;
  hechas = 1;
  registra("msctls_statusbar32", sb_proc);
  registra("SysTabControl32", tab_proc);
  registra("msctls_progress32", pb_proc);
}
void WINAPI InitCommonControls(void) { registra_todas(); }
int WINAPI InitCommonControlsEx(const void *p) { registra_todas(); return 1; }
int WINAPI DllMain(HANDLE inst, u32 por, void *r)
{
  if (por == 1) { yo = inst; registra_todas(); }
  return 1;
}
