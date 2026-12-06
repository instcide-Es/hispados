/* ole32.c - OLE32.DLL mínima de Hispa-486 (fase 5, docs/486/HISPA-486.md):
 * lo que piden de COM los programas de la época que no usan objetos de
 * otros (los juegos de DirectX la importan por CoInitialize): CoInitialize,
 * CoInitializeEx, CoUninitialize, CoTaskMemAlloc/Realloc/Free y
 * CoCreateInstance, que dice que esa clase no está registrada (no hay
 * registro). DirectDraw, DirectSound y DirectInput se crean con sus
 * funciones (DirectDrawCreate...), que es lo que hacen casi todos.
 * Sala limpia: hecho a partir de la documentación pública del API.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "dx.h"
#define REGDB_E_CLASSNOTREG ((HRESULT)0x80040154)
static int iniciado, ole_iniciado;
HRESULT WINAPI CoInitialize(void *r) { (void)r; return iniciado++ ? S_FALSE : S_OK; }
HRESULT WINAPI CoInitializeEx(void *r, u32 f) { (void)f; return CoInitialize(r); }
HRESULT WINAPI OleInitialize(void *r) { ole_iniciado++; return CoInitialize(r); }
void WINAPI CoUninitialize(void) { if (iniciado) iniciado--; }
void WINAPI OleUninitialize(void) { if (ole_iniciado) ole_iniciado--; CoUninitialize(); }
void *WINAPI CoTaskMemAlloc(u32 n) { return HeapAlloc(GetProcessHeap(), 0, n ? n : 1); }
void *WINAPI CoTaskMemRealloc(void *p, u32 n) { return p ? HeapReAlloc(GetProcessHeap(), 0, p, n ? n : 1) : CoTaskMemAlloc(n); }
void WINAPI CoTaskMemFree(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
HRESULT WINAPI CoCreateInstance(const GUID *c, void *u, u32 ctx, const GUID *i, void **p) {
  (void)c; (void)u; (void)ctx; (void)i;
  if (p) *p = NULL;
  return REGDB_E_CLASSNOTREG;
}
HRESULT WINAPI CoGetClassObject(const GUID *c, u32 ctx, void *s, const GUID *i, void **p) { (void)c; (void)ctx; (void)s; (void)i; if (p) *p = NULL; return REGDB_E_CLASSNOTREG; }
HRESULT WINAPI CoCreateGuid(GUID *g) {
  static u32 n = 0x48495350;
  if (!g) return E_INVALIDARG;
  hx_cero(g, sizeof *g);
  g->d1 = n++ ^ GetTickCount(); g->d2 = 0x4853; g->d3 = 0x4100;
  return S_OK;
}

/* ===========================================================================
 * (HL-ANTOLOGÍA) Lo que pedían vgui2.dll y SDL2.dll del Half-Life 1 de
 * Carlos (WIN32 COMPRUEBA, 06/12/2026), también de la documentación pública.
 * ========================================================================= */
int WINAPI IsWindow(HWND);
HANDLE WINAPI GlobalFree(HANDLE);
#define DRAGDROP_E_NOTREGISTERED ((HRESULT)0x80040100)
#define DRAGDROP_E_ALREADYREGISTERED ((HRESULT)0x80040101)
#define DRAGDROP_E_INVALIDHWND ((HRESULT)0x80040102)
/* lo de un objeto COM: su tabla (QueryInterface, AddRef, Release...) */
typedef HRESULT (WINAPI *QI)(void *, const GUID *, void **);
typedef u32 (WINAPI *AR)(void *);
#define VT(o, n) (((void **)*(void **)(o))[n])
/* RegisterDragDrop: la ventana apunta quién recibe lo que se le suelte
 * encima (OLE: arrastrar y soltar entre programas). Se apunta de verdad;
 * en Hispa-Pentium nadie arrastra datos de OLE a un programa de Windows,
 * así que no le llegará ninguno */
#define MAX_DESTINOS 32
static struct { HWND w; void *d; } destinos[MAX_DESTINOS];
HRESULT WINAPI RegisterDragDrop(HWND w, void *d)
{
  int k, libre = -1;
  if (!ole_iniciado) return E_OUTOFMEMORY;          /* (sin OleInitialize, como dice MSDN) */
  if (!d) return E_INVALIDARG;
  if (!w || !IsWindow(w)) return DRAGDROP_E_INVALIDHWND;
  for (k = 0; k < MAX_DESTINOS; k++) {
    if (destinos[k].w == w) return DRAGDROP_E_ALREADYREGISTERED;
    if (!destinos[k].w && libre < 0) libre = k;
  }
  if (libre < 0) return E_OUTOFMEMORY;
  destinos[libre].w = w;
  destinos[libre].d = d;
  ((AR)VT(d, 1))(d);                                 /* AddRef */
  return S_OK;
}
HRESULT WINAPI RevokeDragDrop(HWND w)
{
  int k;
  if (!w || !IsWindow(w)) return DRAGDROP_E_INVALIDHWND;
  for (k = 0; k < MAX_DESTINOS; k++)
    if (destinos[k].w == w) {
      void *d = destinos[k].d;
      destinos[k].w = NULL;
      destinos[k].d = NULL;
      ((AR)VT(d, 2))(d);                             /* Release */
      return S_OK;
    }
  return DRAGDROP_E_NOTREGISTERED;
}
/* ReleaseStgMedium: suelta lo que lleva un STGMEDIUM según su tipo; si trae
 * pUnkForRelease, es él quien lo suelta (su Release) */
typedef struct { u32 tymed; void *dato; void *suelta; } STGMEDIUM_;
void WINAPI ReleaseStgMedium(STGMEDIUM_ *m)
{
  if (!m) return;
  switch (m->tymed) {
  case 1: case 32:                                   /* TYMED_HGLOBAL, TYMED_MFPICT */
    if (!m->suelta && m->dato) GlobalFree(m->dato);
    break;
  case 2:                                            /* TYMED_FILE: el nombre */
    if (!m->suelta && m->dato) CoTaskMemFree(m->dato);
    break;
  case 4: case 8:                                    /* TYMED_ISTREAM, TYMED_ISTORAGE */
    if (m->dato) ((AR)VT(m->dato, 2))(m->dato);
    break;
  case 16:                                           /* TYMED_GDI */
    if (!m->suelta && m->dato) DeleteObject(m->dato);
    break;
  }
  if (m->suelta) ((AR)VT(m->suelta, 2))(m->suelta);
  m->tymed = 0;                                      /* TYMED_NULL */
  m->dato = NULL;
  m->suelta = NULL;
}
/* CoSetProxyBlanket: la seguridad de un «proxy» de COM: se le pide su
 * IClientSecurity y se le dice SetBlanket. Un objeto que no es un proxy
 * (aquí no hay objetos de otros procesos) no la tiene: E_NOINTERFACE */
static const GUID IID_IClientSecurity = { 0x0000013D, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
HRESULT WINAPI CoSetProxyBlanket(void *p, u32 a, u32 b, void *n, u32 c, u32 d, void *e, u32 f)
{
  void *cs = NULL;
  HRESULT r;
  if (!p) return E_INVALIDARG;
  r = ((QI)VT(p, 0))(p, &IID_IClientSecurity, &cs);
  if (r < 0 || !cs) return E_NOINTERFACE;
  r = ((HRESULT (WINAPI *)(void *, void *, u32, u32, void *, u32, u32, void *, u32))VT(cs, 4))(cs, p, a, b, n, c, d, e, f);
  ((AR)VT(cs, 2))(cs);
  return r;
}
