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
/* CoCreateInstance y CoGetClassObject: abajo, con la única clase que hay (el acceso directo) */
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

/* ===========================================================================
 * (INSTALADOR) Lo que pedía el SETUP.EXE de Carlos (un instalador de Delphi,
 * Asistente de compatibilidad, 11/12/2026): los GUID en texto, los ProgID
 * del registro, IMalloc, y el «acceso directo» de Windows (CLSID_ShellLink
 * con IShellLinkA, IShellLinkW e IPersistFile), que es como un instalador
 * pone su programa en el menú Inicio y en el escritorio. El .LNK se escribe
 * con el formato público de Microsoft ([MS-SHLLINK]) y, si cae en el menú
 * Inicio o en el escritorio que da SHGetFolderPathW, además un acceso de
 * Hispa-Pentium (.MNU, castel/nucleo32/accesos.cas) en la carpeta MENU del
 * usuario. De la documentación pública de COM y del Shell.
 * ========================================================================= */
typedef u16 WCHAR;
HANDLE WINAPI LoadLibraryA(const char *);
void *WINAPI GetProcAddress(HANDLE, const char *);
int WINAPI WriteFile(HANDLE, const void *, u32, u32 *, void *);
int WINAPI CreateDirectoryA(const char *, void *);
int WINAPI DeleteFileA(const char *);
u32 WINAPI HeapSize(HANDLE, u32, const void *);
int WINAPI WideCharToMultiByte(u32, u32, const WCHAR *, int, char *, int, const char *, int *);
int WINAPI MultiByteToWideChar(u32, u32, const char *, int, WCHAR *, int);
u32 WINAPI GetWindowsDirectoryA(char *, u32);
#define CO_E_CLASSSTRING ((HRESULT)0x800401F3)
#define CO_E_IIDSTRING ((HRESULT)0x800401F4)
#define STG_E_FILENOTFOUND ((HRESULT)0x80030002)
#define STG_E_WRITEFAULT ((HRESULT)0x8003001D)
#define STG_E_READFAULT ((HRESULT)0x8003001E)
#define HKCR ((HANDLE)0x80000000)

/* lo de otra DLL que no todas las capas tienen (Hispa-486): por su nombre */
static void *de_otra(const char *dll, const char *f)
{
  HANDLE m = LoadLibraryA(dll);
  return m ? GetProcAddress(m, f) : NULL;
}
static u32 wlen(const WCHAR *s) { u32 n = 0; while (s && s[n]) n++; return n; }
static void wcopia(WCHAR *d, const WCHAR *s, u32 cabe)
{
  u32 k = 0;
  if (!cabe) return;
  while (s && s[k] && k + 1 < cabe) { d[k] = s[k]; k++; }
  d[k] = 0;
}
static void w_a(char *d, const WCHAR *s, u32 cabe)
{
  if (!cabe) return;
  d[0] = 0;
  if (s && !WideCharToMultiByte(0, 0, s, -1, d, (int)cabe, NULL, NULL)) d[cabe - 1] = 0;
}
static void a_w2(WCHAR *d, const char *s, u32 cabe)
{
  if (!cabe) return;
  d[0] = 0;
  if (s && !MultiByteToWideChar(0, 0, s, -1, d, (int)cabe)) d[cabe - 1] = 0;
}
static WCHAR *w_dup(const WCHAR *s)
{
  u32 n = wlen(s);
  WCHAR *d = CoTaskMemAlloc((n + 1) * 2);
  if (d) { hx_copia(d, s, n * 2); d[n] = 0; }
  return d;
}

/* ---- los GUID en texto: {XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX} ---- */
int WINAPI IsEqualGUID(const GUID *a, const GUID *b)
{
  const u8 *x = (const u8 *)a, *y = (const u8 *)b;
  u32 k;
  if (a == b) return 1;
  if (!a || !b) return 0;
  for (k = 0; k < 16; k++) if (x[k] != y[k]) return 0;
  return 1;
}
static int hexv(WCHAR c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
static int hexn(const WCHAR *s, u32 n, u32 *v)
{
  u32 k;
  *v = 0;
  for (k = 0; k < n; k++) {
    int h = hexv(s[k]);
    if (h < 0) return 0;
    *v = (*v << 4) | (u32)h;
  }
  return 1;
}
static int guid_de(const WCHAR *s, GUID *g)
{
  u32 v, k;
  static const u8 pos4[8] = { 20, 22, 25, 27, 29, 31, 33, 35 };
  if (!s || wlen(s) != 38 || s[0] != '{' || s[9] != '-' || s[14] != '-' || s[19] != '-' || s[24] != '-' || s[37] != '}') return 0;
  if (!hexn(s + 1, 8, &v)) return 0;
  g->d1 = v;
  if (!hexn(s + 10, 4, &v)) return 0;
  g->d2 = (u16)v;
  if (!hexn(s + 15, 4, &v)) return 0;
  g->d3 = (u16)v;
  for (k = 0; k < 8; k++) {
    if (!hexn(s + pos4[k], 2, &v)) return 0;
    g->d4[k] = (u8)v;
  }
  return 1;
}
int WINAPI StringFromGUID2(const GUID *g, WCHAR *d, int cabe)
{
  static const char hx[] = "0123456789ABCDEF";
  WCHAR t[39];
  int o = 0, k, b;
  if (!g || !d || cabe < 39) return 0;
  t[o++] = '{';
  for (b = 28; b >= 0; b -= 4) t[o++] = hx[(g->d1 >> b) & 15];
  t[o++] = '-';
  for (b = 12; b >= 0; b -= 4) t[o++] = hx[(g->d2 >> b) & 15];
  t[o++] = '-';
  for (b = 12; b >= 0; b -= 4) t[o++] = hx[(g->d3 >> b) & 15];
  t[o++] = '-';
  for (k = 0; k < 8; k++) {
    if (k == 2) t[o++] = '-';
    t[o++] = hx[g->d4[k] >> 4];
    t[o++] = hx[g->d4[k] & 15];
  }
  t[o++] = '}';
  t[o++] = 0;
  hx_copia(d, t, sizeof t);
  return 39;
}
HRESULT WINAPI StringFromCLSID(const GUID *g, WCHAR **r)
{
  WCHAR *d;
  if (!r) return E_INVALIDARG;
  *r = NULL;
  if (!g) return E_INVALIDARG;
  d = CoTaskMemAlloc(39 * 2);
  if (!d) return E_OUTOFMEMORY;
  StringFromGUID2(g, d, 39);
  *r = d;
  return S_OK;
}
HRESULT WINAPI StringFromIID(const GUID *g, WCHAR **r) { return StringFromCLSID(g, r); }

/* el registro de WIN32 (HKCR), por ADVAPI32 */
typedef i32 (WINAPI *ROPEN)(HANDLE, const char *, u32, u32, HANDLE *);
typedef i32 (WINAPI *RQUERY)(HANDLE, const char *, u32 *, u32 *, u8 *, u32 *);
typedef i32 (WINAPI *RCLOSE)(HANDLE);
static int lee_hkcr(const char *clave, char *d, u32 cabe)
{
  ROPEN abre = (ROPEN)de_otra("ADVAPI32.DLL", "RegOpenKeyExA");
  RQUERY lee = (RQUERY)de_otra("ADVAPI32.DLL", "RegQueryValueExA");
  RCLOSE cierra = (RCLOSE)de_otra("ADVAPI32.DLL", "RegCloseKey");
  HANDLE k;
  u32 t = 0, n = cabe;
  int r;
  if (!abre || !lee || !cierra || abre(HKCR, clave, 0, 0x20019 /* KEY_READ */, &k)) return 0;
  r = lee(k, NULL, NULL, &t, (u8 *)d, &n) == 0 && (t == 1 || t == 2) && n > 0;
  cierra(k);
  if (r) d[cabe - 1] = 0;
  return r;
}
HRESULT WINAPI CLSIDFromProgID(const WCHAR *p, GUID *g)
{
  char c[300], v[64];
  WCHAR w[64];
  if (!p || !g) return E_INVALIDARG;
  hx_cero(g, sizeof *g);
  w_a(c, p, 250);
  {
    u32 l = 0; while (c[l]) l++;
    hx_copia(c + l, "\\CLSID", 7);
  }
  if (!lee_hkcr(c, v, sizeof v)) return CO_E_CLASSSTRING;
  a_w2(w, v, 64);
  return guid_de(w, g) ? S_OK : CO_E_CLASSSTRING;
}
HRESULT WINAPI CLSIDFromProgIDEx(const WCHAR *p, GUID *g) { return CLSIDFromProgID(p, g); }
HRESULT WINAPI CLSIDFromString(const WCHAR *s, GUID *g)
{
  if (!g) return E_INVALIDARG;
  hx_cero(g, sizeof *g);
  if (!s || !s[0]) return S_OK;                     /* (nulo o vacío: CLSID_NULL) */
  if (s[0] == '{') return guid_de(s, g) ? S_OK : CO_E_CLASSSTRING;
  return CLSIDFromProgID(s, g) == S_OK ? S_OK : CO_E_CLASSSTRING;
}
HRESULT WINAPI IIDFromString(const WCHAR *s, GUID *g)
{
  if (!g) return E_INVALIDARG;
  hx_cero(g, sizeof *g);
  if (!s) return S_OK;
  return guid_de(s, g) ? S_OK : E_INVALIDARG;
}
HRESULT WINAPI ProgIDFromCLSID(const GUID *g, WCHAR **r)
{
  WCHAR w[40];
  char c[80], v[200];
  WCHAR *d;
  if (!r) return E_INVALIDARG;
  *r = NULL;
  if (!g) return E_INVALIDARG;
  StringFromGUID2(g, w, 40);
  hx_copia(c, "CLSID\\", 6);
  w_a(c + 6, w, 40);
  {
    u32 l = 0; while (c[l]) l++;
    hx_copia(c + l, "\\ProgID", 8);
  }
  if (!lee_hkcr(c, v, sizeof v)) return REGDB_E_CLASSNOTREG;
  d = CoTaskMemAlloc(200 * 2);
  if (!d) return E_OUTOFMEMORY;
  a_w2(d, v, 200);
  *r = d;
  return S_OK;
}
/* no hay DLL de COM cargadas por CoCreateInstance: nada que soltar */
void WINAPI CoFreeUnusedLibraries(void) { }
void WINAPI CoFreeUnusedLibrariesEx(u32 espera, u32 r) { (void)espera; (void)r; }
void WINAPI CoFreeAllLibraries(void) { }
/* no hay otros procesos conectados a los objetos: nada que cortar */
HRESULT WINAPI CoDisconnectObject(void *o, u32 r) { (void)r; return o ? S_OK : E_INVALIDARG; }

/* ---- IMalloc (la memoria de las tareas de COM: la de CoTaskMem*) ---- */
static const GUID IID_IUnknown_ = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IMalloc_ = { 0x00000002, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static HRESULT WINAPI ma_qi(void *o, const GUID *i, void **p)
{
  if (!p) return E_POINTER;
  if (IsEqualGUID(i, &IID_IUnknown_) || IsEqualGUID(i, &IID_IMalloc_)) { *p = o; return S_OK; }
  *p = NULL;
  return E_NOINTERFACE;
}
static u32 WINAPI ma_ref(void *o) { (void)o; return 1; }
static void *WINAPI ma_alloc(void *o, u32 n) { (void)o; return CoTaskMemAlloc(n); }
static void *WINAPI ma_realloc(void *o, void *p, u32 n) { (void)o; return CoTaskMemRealloc(p, n); }
static void WINAPI ma_free(void *o, void *p) { (void)o; CoTaskMemFree(p); }
static u32 WINAPI ma_size(void *o, void *p) { (void)o; return p ? HeapSize(GetProcessHeap(), 0, p) : (u32)-1; }
static int WINAPI ma_did(void *o, void *p) { (void)o; return p ? -1 : 0; }   /* (no se sabe: -1) */
static void WINAPI ma_min(void *o) { (void)o; }
static void *const ma_vt[] = { ma_qi, ma_ref, ma_ref, ma_alloc, ma_realloc, ma_free, ma_size, ma_did, ma_min };
static void *const ma_obj = (void *)ma_vt;
HRESULT WINAPI CoGetMalloc(u32 ctx, void **p)
{
  if (!p) return E_INVALIDARG;
  if (ctx != 1) { *p = NULL; return E_INVALIDARG; }   /* MEMCTX_TASK */
  *p = (void *)&ma_obj;
  return S_OK;
}

/* ---- el acceso directo: CLSID_ShellLink ---- */
static const GUID CLSID_ShellLink_ = { 0x00021401, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IShellLinkA_ = { 0x000214EE, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IShellLinkW_ = { 0x000214F9, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IPersistFile_ = { 0x0000010B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IPersist_ = { 0x0000010C, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IClassFactory_ = { 0x00000001, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
#define LARGO 260
typedef struct {
  const void *vt_a, *vt_w, *vt_pf;       /* las tres caras (IShellLinkA, IShellLinkW, IPersistFile) */
  u32 refs;
  WCHAR ruta[LARGO], args[LARGO], dir[LARGO], desc[LARGO], icono[LARGO], rel[LARGO], archivo[LARGO];
  int icono_i, mostrar, sucio;
  u16 tecla;
} Enlace;
#define DE_A(p) ((Enlace *)(p))
#define DE_W(p) ((Enlace *)((u8 *)(p) - 4))
#define DE_PF(p) ((Enlace *)((u8 *)(p) - 8))
static HRESULT en_qi(Enlace *e, const GUID *i, void **p)
{
  if (!p) return E_POINTER;
  if (IsEqualGUID(i, &IID_IUnknown_) || IsEqualGUID(i, &IID_IShellLinkA_)) *p = &e->vt_a;
  else if (IsEqualGUID(i, &IID_IShellLinkW_)) *p = &e->vt_w;
  else if (IsEqualGUID(i, &IID_IPersistFile_) || IsEqualGUID(i, &IID_IPersist_)) *p = &e->vt_pf;
  else { *p = NULL; return E_NOINTERFACE; }
  e->refs++;
  return S_OK;
}
static u32 en_suelta(Enlace *e) { if (--e->refs) return e->refs; hx_soltar(e); return 0; }

/* -- IShellLinkW -- */
static HRESULT WINAPI lw_qi(void *o, const GUID *i, void **p) { return en_qi(DE_W(o), i, p); }
static u32 WINAPI lw_ref(void *o) { return ++DE_W(o)->refs; }
static u32 WINAPI lw_rel(void *o) { return en_suelta(DE_W(o)); }
/* WIN32_FIND_DATAW: atributos, tres horas, tamaño, dos reservados y el nombre (en el 44) */
static HRESULT WINAPI lw_getpath(void *o, WCHAR *d, int n, u8 *fd, u32 fl)
{
  Enlace *e = DE_W(o);
  (void)fl;
  if (!d || n <= 0) return E_INVALIDARG;
  wcopia(d, e->ruta, (u32)n);
  if (fd) {
    const WCHAR *f = e->ruta, *q;
    hx_cero(fd, 592);
    for (q = e->ruta; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') f = q + 1;
    wcopia((WCHAR *)(fd + 44), f, 260);
  }
  return e->ruta[0] ? S_OK : S_FALSE;
}
static HRESULT WINAPI lw_getidlist(void *o, void **l) { (void)o; if (l) *l = NULL; return S_FALSE; }   /* (no hay ITEMIDLIST guardado) */
static HRESULT WINAPI lw_setidlist(void *o, const void *l)
{
  /* una lista de SHELL32: su ruta (SHGetPathFromIDListW), si la sabe */
  int (WINAPI *ruta_de)(const void *, WCHAR *) = (int (WINAPI *)(const void *, WCHAR *))de_otra("SHELL32.DLL", "SHGetPathFromIDListW");
  WCHAR b[LARGO];
  if (!l) return E_INVALIDARG;
  if (!ruta_de || !ruta_de(l, b)) return E_INVALIDARG;
  wcopia(DE_W(o)->ruta, b, LARGO);
  DE_W(o)->sucio = 1;
  return S_OK;
}
static HRESULT da_w(WCHAR *d, int n, const WCHAR *s) { if (!d || n <= 0) return E_INVALIDARG; wcopia(d, s, (u32)n); return S_OK; }
static HRESULT pon_w(Enlace *e, WCHAR *d, const WCHAR *s) { wcopia(d, s, LARGO); e->sucio = 1; return S_OK; }
static HRESULT WINAPI lw_getdesc(void *o, WCHAR *d, int n) { return da_w(d, n, DE_W(o)->desc); }
static HRESULT WINAPI lw_setdesc(void *o, const WCHAR *s) { return pon_w(DE_W(o), DE_W(o)->desc, s); }
static HRESULT WINAPI lw_getdir(void *o, WCHAR *d, int n) { return da_w(d, n, DE_W(o)->dir); }
static HRESULT WINAPI lw_setdir(void *o, const WCHAR *s) { return pon_w(DE_W(o), DE_W(o)->dir, s); }
static HRESULT WINAPI lw_getargs(void *o, WCHAR *d, int n) { return da_w(d, n, DE_W(o)->args); }
static HRESULT WINAPI lw_setargs(void *o, const WCHAR *s) { return pon_w(DE_W(o), DE_W(o)->args, s); }
static HRESULT WINAPI lw_gethotkey(void *o, u16 *k) { if (!k) return E_INVALIDARG; *k = DE_W(o)->tecla; return S_OK; }
static HRESULT WINAPI lw_sethotkey(void *o, u16 k) { DE_W(o)->tecla = k; DE_W(o)->sucio = 1; return S_OK; }
static HRESULT WINAPI lw_getshow(void *o, int *k) { if (!k) return E_INVALIDARG; *k = DE_W(o)->mostrar; return S_OK; }
static HRESULT WINAPI lw_setshow(void *o, int k) { DE_W(o)->mostrar = k; DE_W(o)->sucio = 1; return S_OK; }
static HRESULT WINAPI lw_geticon(void *o, WCHAR *d, int n, int *i) { if (i) *i = DE_W(o)->icono_i; return da_w(d, n, DE_W(o)->icono); }
static HRESULT WINAPI lw_seticon(void *o, const WCHAR *s, int i) { DE_W(o)->icono_i = i; return pon_w(DE_W(o), DE_W(o)->icono, s); }
static HRESULT WINAPI lw_setrel(void *o, const WCHAR *s, u32 r) { (void)r; return pon_w(DE_W(o), DE_W(o)->rel, s); }
static HRESULT WINAPI lw_resolve(void *o, HWND w, u32 f) { (void)o; (void)w; (void)f; return S_OK; }
static HRESULT WINAPI lw_setpath(void *o, const WCHAR *s) { if (!s) return E_INVALIDARG; return pon_w(DE_W(o), DE_W(o)->ruta, s); }
static void *const vt_lw[] = { lw_qi, lw_ref, lw_rel, lw_getpath, lw_getidlist, lw_setidlist, lw_getdesc, lw_setdesc,
  lw_getdir, lw_setdir, lw_getargs, lw_setargs, lw_gethotkey, lw_sethotkey, lw_getshow, lw_setshow, lw_geticon, lw_seticon,
  lw_setrel, lw_resolve, lw_setpath };

/* -- IShellLinkA: lo mismo, con los textos en la página del sistema -- */
static HRESULT WINAPI la_qi(void *o, const GUID *i, void **p) { return en_qi(DE_A(o), i, p); }
static u32 WINAPI la_ref(void *o) { return ++DE_A(o)->refs; }
static u32 WINAPI la_rel(void *o) { return en_suelta(DE_A(o)); }
static HRESULT da_a(char *d, int n, const WCHAR *s) { if (!d || n <= 0) return E_INVALIDARG; w_a(d, s, (u32)n); return S_OK; }
static HRESULT pon_a(Enlace *e, WCHAR *d, const char *s) { a_w2(d, s ? s : "", LARGO); e->sucio = 1; return S_OK; }
static HRESULT WINAPI la_getpath(void *o, char *d, int n, u8 *fd, u32 fl)
{
  Enlace *e = DE_A(o);
  (void)fl;
  if (!d || n <= 0) return E_INVALIDARG;
  w_a(d, e->ruta, (u32)n);
  if (fd) {                                         /* WIN32_FIND_DATAA: el nombre en el 44 */
    const WCHAR *f = e->ruta, *q;
    hx_cero(fd, 320);
    for (q = e->ruta; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') f = q + 1;
    w_a((char *)(fd + 44), f, 260);
  }
  return e->ruta[0] ? S_OK : S_FALSE;
}
static HRESULT WINAPI la_getidlist(void *o, void **l) { return lw_getidlist(&DE_A(o)->vt_w, l); }
static HRESULT WINAPI la_setidlist(void *o, const void *l) { return lw_setidlist(&DE_A(o)->vt_w, l); }
static HRESULT WINAPI la_getdesc(void *o, char *d, int n) { return da_a(d, n, DE_A(o)->desc); }
static HRESULT WINAPI la_setdesc(void *o, const char *s) { return pon_a(DE_A(o), DE_A(o)->desc, s); }
static HRESULT WINAPI la_getdir(void *o, char *d, int n) { return da_a(d, n, DE_A(o)->dir); }
static HRESULT WINAPI la_setdir(void *o, const char *s) { return pon_a(DE_A(o), DE_A(o)->dir, s); }
static HRESULT WINAPI la_getargs(void *o, char *d, int n) { return da_a(d, n, DE_A(o)->args); }
static HRESULT WINAPI la_setargs(void *o, const char *s) { return pon_a(DE_A(o), DE_A(o)->args, s); }
static HRESULT WINAPI la_gethotkey(void *o, u16 *k) { return lw_gethotkey(&DE_A(o)->vt_w, k); }
static HRESULT WINAPI la_sethotkey(void *o, u16 k) { return lw_sethotkey(&DE_A(o)->vt_w, k); }
static HRESULT WINAPI la_getshow(void *o, int *k) { return lw_getshow(&DE_A(o)->vt_w, k); }
static HRESULT WINAPI la_setshow(void *o, int k) { return lw_setshow(&DE_A(o)->vt_w, k); }
static HRESULT WINAPI la_geticon(void *o, char *d, int n, int *i) { if (i) *i = DE_A(o)->icono_i; return da_a(d, n, DE_A(o)->icono); }
static HRESULT WINAPI la_seticon(void *o, const char *s, int i) { DE_A(o)->icono_i = i; return pon_a(DE_A(o), DE_A(o)->icono, s); }
static HRESULT WINAPI la_setrel(void *o, const char *s, u32 r) { (void)r; return pon_a(DE_A(o), DE_A(o)->rel, s); }
static HRESULT WINAPI la_resolve(void *o, HWND w, u32 f) { (void)o; (void)w; (void)f; return S_OK; }
static HRESULT WINAPI la_setpath(void *o, const char *s) { if (!s) return E_INVALIDARG; return pon_a(DE_A(o), DE_A(o)->ruta, s); }
static void *const vt_la[] = { la_qi, la_ref, la_rel, la_getpath, la_getidlist, la_setidlist, la_getdesc, la_setdesc,
  la_getdir, la_setdir, la_getargs, la_setargs, la_gethotkey, la_sethotkey, la_getshow, la_setshow, la_geticon, la_seticon,
  la_setrel, la_resolve, la_setpath };

/* -- el .LNK ([MS-SHLLINK]) -- */
typedef struct { u8 *d; u32 n, cabe; } Buf;
static void b_pon(Buf *b, const void *s, u32 n)
{
  if (b->n + n > b->cabe) return;
  hx_copia(b->d + b->n, s, n);
  b->n += n;
}
static void b_u32(Buf *b, u32 v) { b_pon(b, &v, 4); }
static void b_u16(Buf *b, u16 v) { b_pon(b, &v, 2); }
static void b_cadena(Buf *b, const WCHAR *s)        /* StringData: cuántas (16 bits) y las letras, sin 0 */
{
  u32 n = wlen(s);
  b_u16(b, (u16)n);
  b_pon(b, s, n * 2);
}
#define SLDF_HAS_LINK_INFO 0x2
#define SLDF_HAS_NAME 0x4
#define SLDF_HAS_RELPATH 0x8
#define SLDF_HAS_WORKINGDIR 0x10
#define SLDF_HAS_ARGS 0x20
#define SLDF_HAS_ICONLOCATION 0x40
#define SLDF_UNICODE 0x80
static u32 lnk_hace(Enlace *e, u8 *d, u32 cabe)
{
  Buf b = { d, 0, cabe };
  u32 fl = SLDF_UNICODE, k;
  char local[LARGO];
  u32 nl;
  if (e->ruta[0]) fl |= SLDF_HAS_LINK_INFO;
  if (e->desc[0]) fl |= SLDF_HAS_NAME;
  if (e->rel[0]) fl |= SLDF_HAS_RELPATH;
  if (e->dir[0]) fl |= SLDF_HAS_WORKINGDIR;
  if (e->args[0]) fl |= SLDF_HAS_ARGS;
  if (e->icono[0]) fl |= SLDF_HAS_ICONLOCATION;
  /* ShellLinkHeader (0x4C) */
  b_u32(&b, 0x4C);
  b_pon(&b, &CLSID_ShellLink_, 16);
  b_u32(&b, fl);
  b_u32(&b, 0x20);                                 /* FILE_ATTRIBUTE_ARCHIVE */
  for (k = 0; k < 6; k++) b_u32(&b, 0);            /* las tres horas */
  b_u32(&b, 0);                                    /* FileSize */
  b_u32(&b, (u32)e->icono_i);
  b_u32(&b, e->mostrar ? (u32)e->mostrar : 1);     /* SW_SHOWNORMAL */
  b_u16(&b, e->tecla);
  b_u16(&b, 0);
  b_u32(&b, 0);
  b_u32(&b, 0);
  if (fl & SLDF_HAS_LINK_INFO) {
    /* LinkInfo: cabecera (0x1C), VolumeID (0x10 y la etiqueta vacía), LocalBasePath y CommonPathSuffix vacío */
    w_a(local, e->ruta, sizeof local);
    nl = 0;
    while (local[nl]) nl++;
    b_u32(&b, 0x1C + 0x11 + nl + 1 + 1);
    b_u32(&b, 0x1C);
    b_u32(&b, 1);                                  /* VolumeIDAndLocalBasePath */
    b_u32(&b, 0x1C);                               /* VolumeIDOffset */
    b_u32(&b, 0x1C + 0x11);                        /* LocalBasePathOffset */
    b_u32(&b, 0);                                  /* CommonNetworkRelativeLinkOffset */
    b_u32(&b, 0x1C + 0x11 + nl + 1);               /* CommonPathSuffixOffset */
    b_u32(&b, 0x11);                               /* VolumeIDSize */
    b_u32(&b, 3);                                  /* DRIVE_FIXED */
    b_u32(&b, 0x48495350);                         /* (el número de serie: «HISP») */
    b_u32(&b, 0x10);                               /* VolumeLabelOffset */
    b_pon(&b, "", 1);
    b_pon(&b, local, nl + 1);
    b_pon(&b, "", 1);
  }
  if (fl & SLDF_HAS_NAME) b_cadena(&b, e->desc);
  if (fl & SLDF_HAS_RELPATH) b_cadena(&b, e->rel);
  if (fl & SLDF_HAS_WORKINGDIR) b_cadena(&b, e->dir);
  if (fl & SLDF_HAS_ARGS) b_cadena(&b, e->args);
  if (fl & SLDF_HAS_ICONLOCATION) b_cadena(&b, e->icono);
  b_u32(&b, 0);                                    /* TerminalBlock */
  return b.n < cabe ? b.n : 0;
}
static u32 r32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u32 r16(const u8 *p) { return p[0] | p[1] << 8; }
static int lnk_lee(Enlace *e, const u8 *d, u32 n)
{
  u32 fl, o, k;
  WCHAR *destinos[5];
  if (n < 0x4C || r32(d) != 0x4C || !IsEqualGUID((const GUID *)(d + 4), &CLSID_ShellLink_)) return 0;
  fl = r32(d + 0x14);
  e->icono_i = (int)r32(d + 0x38);
  e->mostrar = (int)r32(d + 0x3C);
  e->tecla = (u16)r16(d + 0x40);
  e->ruta[0] = e->args[0] = e->dir[0] = e->desc[0] = e->icono[0] = e->rel[0] = 0;
  o = 0x4C;
  if (fl & 1) {                                     /* HasLinkTargetIDList: se salta */
    if (o + 2 > n) return 0;
    o += 2 + r16(d + o);
  }
  if (fl & SLDF_HAS_LINK_INFO) {
    u32 tam, bas, suf;
    char r[LARGO];
    if (o + 0x1C > n) return 0;
    tam = r32(d + o);
    /* (AUDITORÍA 0.8.25, B6) restando: con LinkInfoSize 0xFFFFFFF0, «o + tam» daba la vuelta y se leía fuera */
    if (tam < 0x1C || tam > n - o) return 0;
    if (r32(d + o + 8) & 1) {
      u32 l = 0, j;
      bas = r32(d + o + 0x10);
      suf = r32(d + o + 0x18);
      for (j = bas; j < tam && d[o + j] && l < LARGO - 1; j++) r[l++] = (char)d[o + j];
      for (j = suf; j < tam && d[o + j] && l < LARGO - 1; j++) r[l++] = (char)d[o + j];
      r[l] = 0;
      a_w2(e->ruta, r, LARGO);
    }
    o += tam;
  }
  destinos[0] = e->desc; destinos[1] = e->rel; destinos[2] = e->dir; destinos[3] = e->args; destinos[4] = e->icono;
  for (k = 0; k < 5; k++)
    if (fl & (SLDF_HAS_NAME << k)) {
      u32 c, j;
      if (o + 2 > n) return 0;
      c = r16(d + o);
      o += 2;
      if (fl & SLDF_UNICODE) {
        if (o + c * 2 > n) return 0;
        for (j = 0; j < c && j < LARGO - 1; j++) destinos[k][j] = (WCHAR)r16(d + o + 2 * j);
        destinos[k][j < LARGO - 1 ? j : LARGO - 1] = 0;
        o += c * 2;
      } else {
        char t[LARGO];
        if (o + c > n) return 0;
        for (j = 0; j < c && j < LARGO - 1; j++) t[j] = (char)d[o + j];
        t[j] = 0;
        a_w2(destinos[k], t, LARGO);
        o += c;
      }
    }
  return 1;
}

/* -- el acceso de Hispa-Pentium (.MNU) de un .LNK del menú Inicio o del escritorio -- */
typedef HRESULT (WINAPI *CARPETA)(HWND, int, HANDLE, u32, WCHAR *);
static int empieza_por(const WCHAR *s, const WCHAR *p)
{
  u32 k, n = wlen(p);
  if (!n) return 0;
  for (k = 0; k < n; k++) {
    WCHAR a = s[k], b = p[k];
    if (a >= 'a' && a <= 'z') a -= 32;
    if (b >= 'a' && b <= 'z') b -= 32;
    if (a == '/') a = '\\';
    if (b == '/') b = '\\';
    if (a != b) return 0;
  }
  return s[n] == '\\';
}
/* ¿cae en una de esas carpetas? 1 el menú, 2 el escritorio, 0 no */
static int donde_cae(const WCHAR *lnk)
{
  static const int menu[] = { 0x02, 0x17, 0x0B, 0x16 }, escr[] = { 0x10, 0x19, 0x00 };
  CARPETA f = (CARPETA)de_otra("SHELL32.DLL", "SHGetFolderPathW");
  WCHAR c[LARGO];
  u32 k;
  if (!f) return 0;
  for (k = 0; k < 4; k++) if (f(NULL, menu[k], NULL, 0, c) == S_OK && empieza_por(lnk, c)) return 1;
  for (k = 0; k < 3; k++) if (f(NULL, escr[k], NULL, 0, c) == S_OK && empieza_por(lnk, c)) return 2;
  return 0;
}
/* la carpeta MENU del usuario (la de su perfil: CSIDL_PROFILE) */
static int carpeta_mnu(char *d, u32 cabe)
{
  CARPETA f = (CARPETA)de_otra("SHELL32.DLL", "SHGetFolderPathW");
  WCHAR c[LARGO];
  u32 l;
  if (!f || f(NULL, 0x28, NULL, 0, c) != S_OK || !c[0]) return 0;
  w_a(d, c, cabe - 8);
  l = 0;
  while (d[l]) l++;
  if (l && d[l - 1] == '\\') l--;
  hx_copia(d + l, "\\MENU", 6);
  CreateDirectoryA(d, NULL);
  return 1;
}
/* el nombre del .MNU (8.3): «W» y 7 cifras de la suma de la ruta del .LNK */
static void nombre_mnu(const WCHAR *lnk, char *d)
{
  static const char hx[] = "0123456789ABCDEF";
  u32 h = 2166136261u, k;
  for (; *lnk; lnk++) {
    WCHAR c = *lnk;
    if (c >= 'a' && c <= 'z') c -= 32;
    h = (h ^ c) * 16777619u;
  }
  d[0] = 'W';
  for (k = 0; k < 7; k++) d[1 + k] = hx[(h >> (4 * (6 - k))) & 15];
  hx_copia(d + 8, ".MNU", 5);
}
static void ruta_mnu(const WCHAR *lnk, char *d, u32 cabe)
{
  u32 l;
  if (!carpeta_mnu(d, cabe - 14)) { d[0] = 0; return; }
  l = 0;
  while (d[l]) l++;
  d[l++] = '\\';
  nombre_mnu(lnk, d + l);
}
/* una línea «clave=valor» en la página 437 (la de los .MNU), cortada a lo que cabe */
static u32 linea(char *d, const char *k, const WCHAR *v, u32 max)
{
  typedef int (WINAPI *A_OEM)(const char *, char *, u32);
  A_OEM oem = (A_OEM)de_otra("USER32.DLL", "CharToOemBuffA");   /* (la Buff: letra a letra; la otra es de rutas y cambia «/» por «\\») */
  char t[LARGO], o[LARGO];
  u32 n = 0, j;
  w_a(t, v, max);
  for (j = 0; t[j]; j++) ;
  if (!oem || !oem(t, o, j + 1)) hx_copia(o, t, LARGO);
  for (j = 0; k[j]; j++) d[n++] = k[j];
  d[n++] = '=';
  /* (AUDITORÍA 0.8.25, B6) sin saltos de línea ni otros de control: unos
   * argumentos (SetArguments) con «\r\nprograma=...» añadían líneas al .MNU */
  for (j = 0; o[j]; j++) d[n++] = (u8)o[j] < 0x20 ? ' ' : o[j];
  d[n++] = '\r';
  d[n++] = '\n';
  return n;
}
static void haz_mnu(Enlace *e, const WCHAR *lnk)
{
  int donde = donde_cae(lnk);
  char r[LARGO], t[1200], sis[LARGO];
  WCHAR nombre[64], prog[LARGO];
  const WCHAR *p = lnk, *q;
  u32 n = 0, k;
  HANDLE f;
  if (!donde || !e->ruta[0]) return;
  /* (INSTALA) solo de un programa (.EXE, .COM, .BAT): el menú de Hispa lanza
   * «programa=» tal cual; un documento o una carpeta se quedan en su .LNK */
  {
    u32 l = wlen(e->ruta);
    WCHAR x0, x1, x2;
    if (l < 4 || e->ruta[l - 4] != '.') return;
    x0 = e->ruta[l - 3] | 32; x1 = e->ruta[l - 2] | 32; x2 = e->ruta[l - 1] | 32;
    if (!((x0 == 'e' && x1 == 'x' && x2 == 'e') || (x0 == 'c' && x1 == 'o' && x2 == 'm') || (x0 == 'b' && x1 == 'a' && x2 == 't'))) return;
  }
  ruta_mnu(lnk, r, sizeof r);
  if (!r[0]) return;
  /* el nombre: el del .LNK sin carpeta ni «.lnk» (lo que enseña Windows) */
  for (q = lnk; *q; q++) if (*q == '\\' || *q == '/') p = q + 1;
  wcopia(nombre, p, 64);
  k = wlen(nombre);
  if (k > 4 && nombre[k - 4] == '.') nombre[k - 4] = 0;
  /* el programa: sin la letra si es la unidad del sistema (los .MNU dicen «\X\Y.EXE») */
  wcopia(prog, e->ruta, LARGO);
  if (GetWindowsDirectoryA(sis, sizeof sis) && prog[1] == ':' && prog[2] == '\\' && (prog[0] | 32) == (sis[0] | 32))
    wcopia(prog, e->ruta + 2, LARGO);
  n += linea(t + n, "nombre", nombre, 32);
  n += linea(t + n, "programa", prog, 80);
  if (e->args[0]) n += linea(t + n, "argumentos", e->args, 80);
  n += linea(t + n, "escritorio", donde == 2 ? (const WCHAR *)u"si" : (const WCHAR *)u"no", 4);
  n += linea(t + n, "tipo", (const WCHAR *)u"Programas de Windows", 32);
  n += linea(t + n, "lnk", lnk, 250);              /* (de qué .LNK sale: para quitarlo con él) */
  f = CreateFileA(r, 0x40000000, 0, NULL, 2 /* CREATE_ALWAYS */, 0x80, NULL);
  if (f == (HANDLE)-1) return;
  WriteFile(f, t, n, &k, NULL);
  CloseHandle(f);
}

/* -- IPersistFile -- */
static HRESULT WINAPI pf_qi(void *o, const GUID *i, void **p) { return en_qi(DE_PF(o), i, p); }
static u32 WINAPI pf_ref(void *o) { return ++DE_PF(o)->refs; }
static u32 WINAPI pf_rel(void *o) { return en_suelta(DE_PF(o)); }
static HRESULT WINAPI pf_classid(void *o, GUID *g) { (void)o; if (!g) return E_POINTER; *g = CLSID_ShellLink_; return S_OK; }
static HRESULT WINAPI pf_isdirty(void *o) { return DE_PF(o)->sucio ? S_OK : S_FALSE; }
static HRESULT WINAPI pf_load(void *o, const WCHAR *n, u32 modo)
{
  Enlace *e = DE_PF(o);
  char a[LARGO];
  u8 *d;
  u32 t, l;
  HANDLE f;
  int bien;
  (void)modo;
  if (!n) return E_INVALIDARG;
  w_a(a, n, sizeof a);
  f = CreateFileA(a, 0x80000000, 1, NULL, 3 /* OPEN_EXISTING */, 0x80, NULL);
  if (f == (HANDLE)-1) return STG_E_FILENOTFOUND;
  t = GetFileSize(f, NULL);
  if (t > 65536) t = 65536;
  d = hx_pedir(t);
  if (!d) { CloseHandle(f); return E_OUTOFMEMORY; }
  bien = ReadFile(f, d, t, &l, NULL) && l == t;
  CloseHandle(f);
  bien = bien && lnk_lee(e, d, t);
  hx_soltar(d);
  if (!bien) return E_FAIL;
  wcopia(e->archivo, n, LARGO);
  e->sucio = 0;
  return S_OK;
}
static HRESULT WINAPI pf_save(void *o, const WCHAR *n, int recuerda)
{
  Enlace *e = DE_PF(o);
  char a[LARGO];
  u8 *d;
  u32 t, l;
  HANDLE f;
  int bien;
  if (!n) { n = e->archivo; recuerda = 1; }
  if (!n[0]) return E_INVALIDARG;
  d = hx_pedir(8192);
  if (!d) return E_OUTOFMEMORY;
  t = lnk_hace(e, d, 8192);
  w_a(a, n, sizeof a);
  f = CreateFileA(a, 0x40000000, 0, NULL, 2 /* CREATE_ALWAYS */, 0x80, NULL);
  if (f == (HANDLE)-1) { hx_soltar(d); return STG_E_WRITEFAULT; }
  bien = t && WriteFile(f, d, t, &l, NULL) && l == t;
  CloseHandle(f);
  hx_soltar(d);
  if (!bien) return STG_E_WRITEFAULT;
  haz_mnu(e, n);
  if (recuerda) {
    if (n != e->archivo) wcopia(e->archivo, n, LARGO);
    e->sucio = 0;
  }
  return S_OK;
}
static HRESULT WINAPI pf_savecompleted(void *o, const WCHAR *n) { (void)o; (void)n; return S_OK; }
static HRESULT WINAPI pf_getcurfile(void *o, WCHAR **r)
{
  Enlace *e = DE_PF(o);
  if (!r) return E_POINTER;
  *r = w_dup(e->archivo[0] ? e->archivo : (const WCHAR *)u"*.lnk");
  if (!*r) return E_OUTOFMEMORY;
  return e->archivo[0] ? S_OK : S_FALSE;
}
static void *const vt_pf[] = { pf_qi, pf_ref, pf_rel, pf_classid, pf_isdirty, pf_load, pf_save, pf_savecompleted, pf_getcurfile };

static HRESULT enlace_nuevo(void *fuera, const GUID *i, void **p)
{
  Enlace *e;
  HRESULT r;
  if (!p) return E_POINTER;
  *p = NULL;
  if (fuera) return CLASS_E_NOAGGREGATION;
  e = hx_pedir(sizeof *e);
  if (!e) return E_OUTOFMEMORY;
  e->vt_a = vt_la;
  e->vt_w = vt_lw;
  e->vt_pf = vt_pf;
  e->mostrar = 1;
  e->refs = 1;
  r = en_qi(e, i, p);
  en_suelta(e);
  return r;
}
/* su fábrica (CoGetClassObject) */
static HRESULT WINAPI cf_qi(void *o, const GUID *i, void **p)
{
  if (!p) return E_POINTER;
  if (IsEqualGUID(i, &IID_IUnknown_) || IsEqualGUID(i, &IID_IClassFactory_)) { *p = o; return S_OK; }
  *p = NULL;
  return E_NOINTERFACE;
}
static u32 WINAPI cf_ref(void *o) { (void)o; return 1; }
static HRESULT WINAPI cf_create(void *o, void *fuera, const GUID *i, void **p) { (void)o; return enlace_nuevo(fuera, i, p); }
static HRESULT WINAPI cf_lock(void *o, int b) { (void)o; (void)b; return S_OK; }
static void *const vt_cf[] = { cf_qi, cf_ref, cf_ref, cf_create, cf_lock };
static void *const cf_obj = (void *)vt_cf;

/* CoCreateInstance: la única clase de aquí es el acceso directo; las demás
 * no están registradas (no hay servidores de COM) */
HRESULT WINAPI CoCreateInstance(const GUID *c, void *u, u32 ctx, const GUID *i, void **p)
{
  (void)ctx;
  if (!p) return E_POINTER;
  *p = NULL;
  if (c && IsEqualGUID(c, &CLSID_ShellLink_)) return enlace_nuevo(u, i, p);
  return REGDB_E_CLASSNOTREG;
}
HRESULT WINAPI CoGetClassObject(const GUID *c, u32 ctx, void *s, const GUID *i, void **p)
{
  (void)ctx; (void)s;
  if (!p) return E_POINTER;
  *p = NULL;
  if (c && IsEqualGUID(c, &CLSID_ShellLink_)) return cf_qi((void *)&cf_obj, i, p);
  return REGDB_E_CLASSNOTREG;
}
