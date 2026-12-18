/* prueba_sonada.c - (MEZCLA-80) sonada.h en el anfitrión: el cursor de lo que
 * suena no va hacia atrás por el redondeo, y un avance de verdad (en bucle,
 * aunque sea de más de media vuelta) no se queda clavado (R-3 de Claude 1).
 *   gcc -Wall prueba_sonada.c -o p && ./p
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include "sonada.h"

static int bien, mal;
static void mira(const char *q, int c) { printf("%s %s\n", c ? "OK" : "MAL", q); if (c) bien++; else mal++; }

int main(void)
{
  unsigned u = 0, r, k, ant;
  int con = 0, clavado = 0;

  /* en bucle, 200 ms a 22.050 Hz (4.410 tramas) */
  r = hx_sin_atras(&u, &con, 1, 4410, 1000);
  mira("la primera, tal cual", r == 1000);
  r = hx_sin_atras(&u, &con, 1, 4410, 998);
  mira("dos tramas por detrás (el redondeo): se queda en la de antes", r == 1000);
  r = hx_sin_atras(&u, &con, 1, 4410, 1100);
  mira("hacia delante, tal cual", r == 1100);
  r = hx_sin_atras(&u, &con, 1, 4410, 30);
  mira("dar la vuelta (de 1.100 a 30), tal cual", r == 30);
  r = hx_sin_atras(&u, &con, 1, 4410, 4400);
  mira("en la vuelta, 40 tramas por detrás (de 30 a 4.400): se queda en 30", r == 30);
  /* (R-3) mirado cada 135 ms: avanza 2.977 tramas cada vez (más de media vuelta) */
  u = 0; con = 0; ant = 0;
  for (k = 0; k < 20; k++) {
    unsigned real = (k * 2977) % 4410;
    r = hx_sin_atras(&u, &con, 1, 4410, real);
    if (k && r == ant) clavado++;
    if (r != real) clavado++;
    ant = r;
  }
  mira("(R-3) un búfer en bucle mirado cada 135 ms (más de media vuelta cada vez): nunca se queda clavado", !clavado);
  /* (R-4) búferes cortos en bucle: avanzando 7 tramas por lectura, 200 lecturas */
  {
    static const unsigned largos[] = { 4, 32, 64, 100, 128, 4410 };
    unsigned i, m;
    char q[120];

    for (i = 0; i < sizeof largos / sizeof largos[0]; i++) {
      u = 0; con = 0; m = 0;
      for (k = 0; k < 200; k++) {
        unsigned real = (k * 7) % largos[i];
        if (hx_sin_atras(&u, &con, 1, largos[i], real) != real) m++;
      }
      snprintf(q, sizeof q, "(R-4) búfer en bucle de %u tramas, avanzando 7 por lectura: nunca clavado (%u mal de 200)", largos[i], m);
      mira(q, m == 0);
    }
    u = 0; con = 0;
    hx_sin_atras(&u, &con, 1, 64, 40);
    mira("(R-4) y en uno de 64 tramas, 3 por detrás (el redondeo) sigue siendo la de antes", hx_sin_atras(&u, &con, 1, 64, 37) == 40);
  }
  /* sin bucle */
  u = 0; con = 0;
  hx_sin_atras(&u, &con, 0, 100000, 5000);
  r = hx_sin_atras(&u, &con, 0, 100000, 4990);
  mira("sin bucle, 10 tramas por detrás: la de antes", r == 5000);
  r = hx_sin_atras(&u, &con, 0, 100000, 9000);
  mira("sin bucle, hacia delante: tal cual", r == 9000);
  printf("prueba_sonada: %d bien, %d mal\n", bien, mal);
  return mal != 0;
}
