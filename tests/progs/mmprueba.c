/* mmprueba.c - (MULTIMEDIA) la prueba de la API multimedia de Hispa-Pentium
 * (docs/MULTIMEDIA.md) desde un programa de Windows: lo que mide, por
 * OutputDebugStringA (con HISPA32=TRAZA sale por el puerto serie, «MM ...»),
 * y lo mira castel/pruebas.sh (SOLO=multimedia):
 *  1. el reloj: QueryPerformanceCounter a 1 MHz, que nunca va hacia atrás y
 *     cuadra con GetTickCount;
 *  2. dormir: con timeBeginPeriod(1), Sleep(1) y Sleep(3) duermen eso (no
 *     10 ms); sin pedirlo, de tic en tic, como Windows;
 *  3. el sonido: el cursor de lectura de DirectSound (GetCurrentPosition)
 *     avanza al ritmo de lo que suena (44.100 octetos por segundo con 22.050
 *     Hz, 16 bits, mono), sin ir hacia atrás, y el de escritura va por
 *     delante;
 *  4. el refresco: Flip y WaitForVerticalBlank a pantalla completa esperan
 *     al refresco (el retrazo de verdad o el ritmo fijo de 60 Hz, que dice
 *     HispaDXPantalla 9), y GetMonitorFrequency;
 *  5. la hora de los sucesos: las teclas que se pulsan mientras el programa
 *     no mira (lee una vez por segundo) llegan por DirectInput y por los
 *     mensajes con la hora en que se pulsaron: crecen, no pasan de ahora y
 *     entre una y otra va lo que se tardó en pulsarlas.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * Se compila con gcc -m32 y tools/elf2pe.py --gui (ver el Makefile). */
#include "win32min.h"
#include "win32gdi.h"
#include "../../w32/dx/dxapi.h"
typedef unsigned long long u64;
typedef int i32;
void *memset(void *, int, u32);
void *memcpy(void *, const void *, u32);
double sin(double);
int WINAPI QueryPerformanceCounter(u64 *);
int WINAPI QueryPerformanceFrequency(u64 *);
void WINAPI OutputDebugStringA(const char *);
int WINAPI GetMessageTime(void);
int WINAPI HispaDXPantalla(int, u32, u32, u32);
#define DD_GetMonitorFrequency(o, p) C1(o, 15, p)

static HANDLE ven;
static char t[400];
static void di(void) { OutputDebugStringA(t); }

static u64 us(void) { u64 c; QueryPerformanceCounter(&c); return c; }
static u32 dif(u64 a, u64 b) { return (u32)(b - a); }

static void bombea(u32 ms) {
  MSG msg;
  u32 t0 = timeGetTime();
  do {
    while (PeekMessageA(&msg, NULL, 0, 0, 1)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    Sleep(10);
  } while (timeGetTime() - t0 < ms);
}

/* ---- 1. el reloj ---- */
static void reloj(void) {
  u64 f = 0, a, b, ant;
  u32 k, atras = 0, ta, tb;
  QueryPerformanceFrequency(&f);
  ant = us();
  for (k = 0; k < 20000; k++) { a = us(); if (a < ant) atras++; ant = a; }
  ta = GetTickCount(); a = us();
  Sleep(300);
  tb = GetTickCount(); b = us();
  wsprintfA(t, "MM reloj: frecuencia=%u atras=%u qpc_ms=%u tick_ms=%u", (u32)f, atras, dif(a, b) / 1000, tb - ta);
  di();
}

/* ---- 2. dormir ---- */
static void dormir(void) {
  u32 k, s1 = 0, s1max = 0, s3 = 0, g = 0, d;
  u64 a;
  timeBeginPeriod(1);
  for (k = 0; k < 40; k++) { a = us(); Sleep(1); d = dif(a, us()); s1 += d; if (d > s1max) s1max = d; }
  for (k = 0; k < 20; k++) { a = us(); Sleep(3); s3 += dif(a, us()); }
  timeEndPeriod(1);
  for (k = 0; k < 10; k++) { a = us(); Sleep(1); g += dif(a, us()); }
  wsprintfA(t, "MM dormir: s1_media=%u s1_max=%u s3_media=%u grueso_media=%u", s1 / 40, s1max, s3 / 20, g / 10);
  di();
}

/* ---- 3. el sonido ---- */
static void sonido(void) {
  void *ds = NULL, *b = NULL;
  WAVEFORMATEX f = { 1, 1, 22050, 44100, 2, 16, 0 };
  DSBUFFERDESC d = { 20, DSBCAPS_CTRLVOLUME, 44100, 0, &f };
  short *p1, *p2;
  u32 n1, n2, k, jug, esc, ant = 0, total = 0, atras = 0, adel_max = 0, adel_min = 0xFFFFFFFF, ad, pasos = 0;
  u64 t0 = 0, t1, base = 0;
  u32 total0 = 0;
  if (DirectSoundCreate(NULL, &ds, NULL) != 0 || !ds) { wsprintfA(t, "MM sonido: sin tarjeta"); di(); return; }
  DS_SetCooperativeLevel(ds, ven, DSSCL_NORMAL);
  if (DS_CreateSoundBuffer(ds, &d, &b) != 0 || !b) { wsprintfA(t, "MM sonido: sin búfer"); di(); return; }
  if (B_Lock(b, 0, 44100, &p1, &n1, &p2, &n2, 0) == 0) {
    for (k = 0; k < n1 / 2; k++) p1[k] = (short)(8000 * sin(k * 2 * 3.14159265358979 * 440 / 22050));
    B_Unlock(b, p1, n1, p2, n2);
  }
  B_Play(b, DSBPLAY_LOOPING);
  base = us();
  while (dif(base, us()) < 3000000) {
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, 1)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    Sleep(15);
    B_GetCurrentPosition(b, &jug, &esc);
    t1 = us();
    { u32 a = (jug + 44100 - ant) % 44100;
      if (a > 30000) atras++;       /* (hacia atrás: más de 2/3 de vuelta en 15 ms no puede ser) */
      else total += a;
      ant = jug; }
    ad = (esc + 44100 - jug) % 44100;
    if (dif(base, t1) > 500000) {
      if (!t0) { t0 = t1; total0 = total; }
      if (ad > adel_max) adel_max = ad;
      if (ad < adel_min) adel_min = ad;
      pasos++;
    }
  }
  B_Stop(b);
  wsprintfA(t, "MM sonido: ritmo=%u atras=%u adelanto_min_ms=%u adelanto_max_ms=%u pasos=%u",
            (total - total0) * 1000 / (dif(t0, t1) / 1000 ? dif(t0, t1) / 1000 : 1), atras, adel_min * 1000 / 44100, adel_max * 1000 / 44100, pasos);
  di();
  Release(b);
  Release(ds);
}

/* ---- 4. el refresco ---- */
static void refresco(void) {
  void *dd = NULL, *prim = NULL, *atras = NULL;
  DDSURFACEDESC d;
  u32 caps[4] = { DDSCAPS_BACKBUFFER, 0, 0, 0 };
  u32 k, fmin = 0xFFFFFFFF, fmax = 0, ftot = 0, wtot = 0, hz = 0, r[6], d0;
  u64 a;
  DDBLTFX fx;
  if (DirectDrawCreate(NULL, &dd, NULL) != 0 || !dd) { wsprintfA(t, "MM refresco: sin DirectDraw"); di(); return; }
  DD_SetCooperativeLevel(dd, ven, DDSCL_FULLSCREEN | DDSCL_EXCLUSIVE);
  DD_SetDisplayMode(dd, 320, 240, 8);
  memset(&d, 0, sizeof d);
  d.tam = sizeof d; d.flags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT; d.traseros = 1;
  d.caps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
  if (DD_CreateSurface(dd, &d, &prim) != 0 || S_GetAttachedSurface(prim, caps, &atras) != 0) { wsprintfA(t, "MM refresco: sin superficies"); di(); return; }
  bombea(300);
  memset(&fx, 0, sizeof fx); fx.tam = sizeof fx;
  S_Flip(prim, NULL, DDFLIP_WAIT);
  for (k = 0; k < 40; k++) {
    fx.relleno = k & 7;
    S_Blt(atras, NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
    a = us();
    S_Flip(prim, NULL, DDFLIP_WAIT);
    d0 = dif(a, us());
    if (k >= 2) { ftot += d0; if (d0 < fmin) fmin = d0; if (d0 > fmax) fmax = d0; }
  }
  a = us();
  for (k = 0; k < 30; k++) DD_WaitForVerticalBlank(dd, DDWAITVB_BLOCKBEGIN);
  wtot = dif(a, us());
  DD_GetMonitorFrequency(dd, &hz);
  memset(r, 0, sizeof r);
  HispaDXPantalla(9, (u32)r, 0, 0);
  wsprintfA(t, "MM refresco: flip_media_us=%u flip_min_us=%u flip_max_us=%u espera_media_us=%u hz=%u verdad=%u periodo_us=%u",
            ftot / 38, fmin, fmax, wtot / 30, hz, r[0] & 1, r[1]);
  di();
  DD_RestoreDisplayMode(dd);
  Release(prim);
  DD_SetCooperativeLevel(dd, ven, DDSCL_NORMAL);
  Release(dd);
}

/* ---- 5. la hora de los sucesos ---- */
static DIOBJECTDATAFORMAT obj_tec[256];
static DIDATAFORMAT df_tec = { 24, 16, 2, 256, 256, obj_tec };
static u32 msg_hora[32], msg_n;
static int WINAPI proc(HANDLE w, u32 m, u32 wp, u32 lp) {
  if (m == WM_KEYDOWN && msg_n < 32 && !(lp & 0x40000000)) msg_hora[msg_n++] = (u32)GetMessageTime();
  if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
  return DefWindowProcA(w, m, wp, lp);
}
static DIOBJECTDATAFORMAT obj_rat[7];
static DIDATAFORMAT df_rat = { 24, 16, 2, 16, 7, obj_rat };
static const GUID GUID_XAxis = { 0xA36D02E0, 0xC9F3, 0x11CF, { 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0 } };
static const GUID GUID_YAxis = { 0xA36D02E1, 0xC9F3, 0x11CF, { 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0 } };
static const GUID GUID_ZAxis = { 0xA36D02E2, 0xC9F3, 0x11CF, { 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0 } };
static void *raton_dev(void *dinp) {   /* el ratón por búfer, relativo (c_dfDIMouse a mano) */
  void *r = NULL;
  DIPROPDWORD p = { 20, 16, 0, 0, 64 };
  u32 k;
  obj_rat[0].g = &GUID_XAxis; obj_rat[0].ofs = 0; obj_rat[0].tipo = 0x00FFFF03;
  obj_rat[1].g = &GUID_YAxis; obj_rat[1].ofs = 4; obj_rat[1].tipo = 0x00FFFF03;
  obj_rat[2].g = &GUID_ZAxis; obj_rat[2].ofs = 8; obj_rat[2].tipo = 0x80FFFF03;
  for (k = 0; k < 4; k++) { obj_rat[3 + k].g = NULL; obj_rat[3 + k].ofs = 12 + k; obj_rat[3 + k].tipo = 0x00FFFF0C | (k == 3 ? 0x80000000 : 0); }
  if (DI_CreateDevice(dinp, &GUID_SysMouse, &r) != 0 || DV_SetDataFormat(r, &df_rat) != 0 ||
      DV_SetCooperativeLevel(r, ven, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND) != 0 || DV_SetProperty(r, 1, &p) != 0 || DV_Acquire(r) != 0) return NULL;
  return r;
}
static void sucesos(void) {
  void *dinp = NULL, *tec = NULL, *rat = NULL;
  u32 rn = 0, rcrecen = 1, rcuadran = 1, rant = 0;
  int rdx = 0, rdy = 0;
  DIPROPDWORD p = { 20, 16, 0, 0, 64 };
  DIDEVICEOBJECTDATA e[64];
  u32 k, n, hora[32], nh = 0, ant = 0, crecen = 1, cuadran = 1, ahora, j;
  char *q;
  for (k = 0; k < 256; k++) { obj_tec[k].g = &GUID_Key; obj_tec[k].ofs = k; obj_tec[k].tipo = 0x8000000C | (k << 8); }
  if (DirectInputCreateA(GetModuleHandleA(NULL), 0x0700, &dinp, NULL) != 0 || DI_CreateDevice(dinp, &GUID_SysKeyboard, &tec) != 0 ||
      DV_SetDataFormat(tec, &df_tec) != 0 || DV_SetCooperativeLevel(tec, ven, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND) != 0 ||
      DV_SetProperty(tec, 1, &p) != 0 || DV_Acquire(tec) != 0) { wsprintfA(t, "MM teclas: sin DirectInput"); di(); return; }
  rat = raton_dev(dinp);
  bombea(200);
  { DIDEVICEOBJECTDATA x[64]; u32 m = 64; DV_GetDeviceData(tec, sizeof(DIDEVICEOBJECTDATA), x, &m, 0); if (rat) { m = 64; DV_GetDeviceData(rat, sizeof(DIDEVICEOBJECTDATA), x, &m, 0); } }
  msg_n = 0;
  wsprintfA(t, "MM teclas: listo");
  di();
  /* (se mira una vez por segundo: lo de entremedias tiene que llegar con su hora) */
  for (j = 0; j < 11; j++) {
    MSG msg;
    Sleep(1000);
    while (PeekMessageA(&msg, NULL, 0, 0, 1)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    n = 64;
    if (DV_GetDeviceData(tec, sizeof(DIDEVICEOBJECTDATA), e, &n, 0) < 0) n = 0;
    ahora = timeGetTime();
    for (k = 0; k < n; k++) {
      if (e[k].hora < ant) crecen = 0;
      if ((i32)(ahora - e[k].hora) < 0) cuadran = 0;
      ant = e[k].hora;
      if ((e[k].dato & 0x80) && nh < 32) hora[nh++] = e[k].hora;
    }
    if (rat) {
      n = 64;
      if (DV_GetDeviceData(rat, sizeof(DIDEVICEOBJECTDATA), e, &n, 0) < 0) n = 0;
      ahora = timeGetTime();
      for (k = 0; k < n; k++) {
        if (e[k].hora < rant) rcrecen = 0;
        if ((i32)(ahora - e[k].hora) < 0) rcuadran = 0;
        rant = e[k].hora;
        if (e[k].ofs == 0) rdx += (int)e[k].dato;
        if (e[k].ofs == 4) rdy += (int)e[k].dato;
        rn++;
      }
    }
  }
  q = t;
  wsprintfA(q, "MM teclas: di_n=%u crecen=%u cuadran=%u di_dif=", nh, crecen, cuadran);
  for (k = 1; k < nh; k++) { q += lstrlenA(q); wsprintfA(q, "%u,", hora[k] - hora[k - 1]); }
  q += lstrlenA(q); wsprintfA(q, " msg_n=%u msg_dif=", msg_n);
  for (k = 1; k < msg_n; k++) { q += lstrlenA(q); wsprintfA(q, "%u,", msg_hora[k] - msg_hora[k - 1]); }
  di();
  wsprintfA(t, "MM raton: n=%u crecen=%u cuadran=%u dx=%d dy=%d", rn, rcrecen, rcuadran, rdx, rdy);
  di();
  if (rat) { DV_Unacquire(rat); Release(rat); }
  DV_Unacquire(tec);
  Release(tec);
  Release(dinp);
}

void inicio(void) {
  WNDCLASSA c;
  memset(&c, 0, sizeof c);
  c.lpfnWndProc = proc;
  c.hInstance = GetModuleHandleA(NULL);
  c.hbrBackground = GetStockObject(WHITE_BRUSH);
  c.lpszClassName = "PruebaMM";
  RegisterClassA(&c);
  ven = CreateWindowExA(0, "PruebaMM", "Multimedia de Hispa-Pentium", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                        10, 30, 600, 300, NULL, NULL, c.hInstance, NULL);
  bombea(300);
  reloj();
  dormir();
  sonido();
  refresco();
  bombea(500);
  sucesos();
  wsprintfA(t, "MM fin");
  di();
  ExitProcess(0);
}
