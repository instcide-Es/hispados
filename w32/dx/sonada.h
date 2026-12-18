/* sonada.h - (MEZCLA-80) lo que suena de una voz de la mezcla de WINMM nunca
 * va hacia atrás por el redondeo: «pos» y «dadas» suben a trozos y redondean
 * cada uno por su lado y, si «sonadas» se queda quieta un momento, un trozo
 * nuevo podía dejar el cursor unas tramas por detrás (Claude 1: DirectSound
 * con AC'97, «1 veces hacia atrás»). Solo eso: un poco por detrás (hasta
 * HX_SONADA_TOPE tramas) se queda en lo de antes; cualquier otra cosa vale tal
 * cual. En bucle, un avance de más de media vuelta (el programa ha tardado
 * en mirar) es un avance de verdad (R-3 de Claude 1: con «más de media vuelta
 * es atrás», un búfer de 200 ms mirado cada 135 ms se quedaba clavado).
 * En bucle, el tope es como mucho un cuarto de la vuelta (R-4: con un búfer
 * de 64 tramas o menos, todo avance parecía un retroceso pequeño).
 * Puro, sin llamadas: se prueba en el anfitrión (prueba_sonada.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HX_SONADA_H
#define HX_SONADA_H
#define HX_SONADA_TOPE 64

/* r: lo calculado ahora; *ult y *con: lo último dicho (y si lo hay) */
static inline unsigned hx_sin_atras(unsigned *ult, int *con, int bucle, unsigned tramas, unsigned r)
{
  if (*con) {
    unsigned atras;

    unsigned tope = HX_SONADA_TOPE;

    if (bucle && tramas) {
      atras = (*ult + tramas - r) % tramas;
      /* (R-4) en un búfer corto el tope no puede ser toda la vuelta: como
       * mucho un cuarto; con menos de 8 tramas, sin corregir */
      if (tope > tramas / 4) tope = tramas / 4;
      if (tramas < 8) tope = 0;
    } else atras = *ult > r ? *ult - r : 0;
    if (atras > 0 && atras <= tope) r = *ult;
  }
  *ult = r;
  *con = 1;
  return r;
}
#endif
