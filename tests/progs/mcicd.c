/* mcicd.c - prueba del CD de sonido de WINMM en Hispa-486 (MCI «cdaudio», como
 * lo usan los juegos para la música): abre el CD, pregunta cuántas pistas hay
 * y cuánto mide cada una, toca la pista 2 entera («from 2 to 2», en TMSF: en
 * el WINMM de Hispa, «to pista» es hasta que acaba; con «wait») y lo apunta todo en C:\MCICD.TXT. Programa de ventanas (WINMM
 * mezcla dentro de Hispa Ventanas). tests/run_reproductor486_tests.sh, E.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "win32min.h"
u32 WINAPI mciSendStringA(const char *, char *, u32, HANDLE);
static HANDLE f;
static void apunta(const char *t)
{
  u32 k;
  WriteFile(f, t, lstrlenA(t), &k, NULL);
  WriteFile(f, "\r\n", 2, &k, NULL);
}
static void orden(const char *o)
{
  char r[128], t[300];
  u32 e;
  r[0] = 0;
  e = mciSendStringA(o, r, sizeof r, NULL);
  wsprintfA(t, "%s -> %u [%s]", o, e, r);
  apunta(t);
}
void inicio(void)
{
  f = CreateFileA("C:\\MCICD.TXT", 0x40000000, 0, NULL, 2, 0x80, NULL);
  orden("open cdaudio");
  orden("set cdaudio time format tmsf");
  orden("status cdaudio number of tracks");
  orden("status cdaudio length track 2");
  orden("status cdaudio type track 1");
  orden("play cdaudio from 2 to 2 wait");
  orden("status cdaudio mode");
  orden("close cdaudio");
  apunta("FIN");
  CloseHandle(f);
  ExitProcess(0);
}
