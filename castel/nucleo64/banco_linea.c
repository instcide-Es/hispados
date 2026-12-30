/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/banco_linea.c - Hispa-64, la línea de la consola (docs/64/HISPA-64.md,
 * sección 78): castel_linea_ini y castel_linea_fin, las del núcleo tal cual
 * salen del compilador (banco_linea.sh las saca de hispa64.asm), en un
 * programa de Linux con dos hilos: el dueño de la línea y el que la espera.
 * Lo que se mira: si el que espera vuelve de castel_linea_ini CON la línea o
 * SIN ella (a media línea de otro). En un programa las interrupciones están
 * puestas (IF = 1): es el camino de un hilo del núcleo, no el de un pánico.
 *   banco CASO [quieta]     (quieta: el octeto C_linea_car+3, lo de antes)
 *   casos: 0, sola (tomar y soltar); 1, el dueño tarda 240 ms pero avanza (una
 *   letra cada 0,3 ms); 2, el dueño parado 800 ms; 3, un chorro de 16000
 *   letras; 4, la línea abierta (sin salto de línea); 5, una letra cada
 *   20 ms durante 3 s; 6, la abierta con el sello «del futuro». Los ratos, bastante más
 *   largos que 2.000.000 de vueltas (decenas de ms, según el procesador).
 */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
extern void castel_linea_ini(void), castel_linea_fin(void);
extern volatile uint64_t C_linea, C_linea_abierta, C_linea_pasos;
extern volatile unsigned char C_linea_car[8];
static volatile int a_tiene, a_hecho;
static int caso;
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static void rato(double m) { double t0 = ms(); while (ms() - t0 < m) __builtin_ia32_pause(); }
static void letra(int c) { C_linea_car[0] = (unsigned char)c; C_linea_pasos++; }
/* (ini y fin, desde la misma función y sin nada en la pila entre medias: el mismo RSP) */
static __attribute__((noinline)) void *duenno(void *x) {
  int i;
  (void)x;
  castel_linea_ini();
  a_tiene = 1;
  switch (caso) {
  case 1: for (i = 0; i < 800; i++) { rato(0.3); letra('x'); } break;        /* avanza: 240 ms, una letra cada 0,3 ms */
  case 2: rato(800); break;                                                   /* parado: 800 ms sin una letra */
  case 3: for (i = 0; i < 16000; i++) { rato(0.05); letra('x'); } break;      /* un chorro: 16000 letras en 800 ms */
  case 4: case 6: letra('a'); letra('b'); break;                                      /* la deja abierta (sin salto de línea) */
  case 5: for (i = 0; i < 150; i++) { rato(20); letra('x'); } break;          /* una letra de tarde en tarde: 150 en 3 s */
  }
  if (caso != 4 && caso != 6) letra(10);
  castel_linea_fin();
  if (caso == 6) C_linea_abierta += 1ull << 40;                                /* el sello, «del futuro» (el TSC de otro procesador, por delante) */
  a_hecho = 1;
  if (caso == 4 || caso == 6) rato(800);
  return 0;
}
static __attribute__((noinline)) void *espera(void *x) {
  double t0;
  uint64_t p0, l, p1;
  int hecho;
  (void)x;
  while (!a_tiene) __builtin_ia32_pause();
  rato(2);
  t0 = ms(); p0 = C_linea_pasos;
  castel_linea_ini();
  hecho = a_hecho; l = C_linea; p1 = C_linea_pasos;
  letra('B'); letra(10);
  castel_linea_fin();
  printf("caso %d: el que espera vuelve a los %.1f ms, tras %llu letras del otro; el dueño %s; la línea al volver: %s; al acabar: %s\n",
         caso, ms() - t0, (unsigned long long)(p1 - p0), hecho ? "había acabado" : "NO había acabado",
         l == 0 ? "libre (SIN ella)" : (hecho || caso == 4 || caso == 6) ? "tomada (suya)" : "del otro (SIN ella)",
         C_linea == 0 ? "libre" : "sin soltar");
  return 0;
}
int main(int n, char **a) {
  pthread_t ta, tb;
  uint64_t v;
  caso = n > 1 ? atoi(a[1]) : 1;
  if (n > 2 && !strcmp(a[2], "quieta")) C_linea_car[3] = 1;
  if (caso == 0) {   /* sin nadie más: tomar y soltar; y lo anidado */
    castel_linea_ini(); v = C_linea; letra('a'); letra(10); castel_linea_fin();
    printf("caso 0: sola: tomada %s, soltada %s\n", v ? "sí" : "NO", C_linea == 0 ? "sí" : "NO");
    return !(v && C_linea == 0);
  }
  pthread_create(&ta, 0, duenno, 0);
  pthread_create(&tb, 0, espera, 0);
  pthread_join(ta, 0); pthread_join(tb, 0);
  return 0;
}
