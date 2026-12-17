/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/camara/jgira.h - Hispa-64, la cámara: girar 180° una
 * imagen JPEG sin perder nada y casi sin gastar (docs/64/HISPA-64.md,
 * sección 75, «Girar 180°»).
 *
 * Para las cámaras montadas al revés: la foto y cada imagen del vídeo se
 * guardan giradas. Descomprimir, girar y comprimir otra vez cada imagen
 * costaría (en el vídeo a 1280 × 720, más de un procesador entero) y la
 * dejaría peor; aquí no se descomprime: un JPEG son bloques de 8 × 8 con sus
 * coeficientes (la DCT de ITU-T T.81), y girar 180° es poner los bloques en
 * el orden de atrás adelante y cambiar el signo de los coeficientes de
 * frecuencia impar (u + v impar): cos((2(7−x)+1)uπ/16) = (−1)^u cos((2x+1)uπ/16).
 * Solo se deshace y se rehace la codificación de Huffman (T.81, F.1.2 y
 * F.2.2), con las mismas tablas. La imagen girada es la misma, punto a
 * punto, que la de la cámara dada la vuelta.
 *
 * Vale para lo que mandan las cámaras: JPEG «baseline» o secuencial de 8
 * bits con Huffman (SOF0 o SOF1), un solo barrido con todos los colores,
 * cualquier submuestreo del color y con o sin marcas de reinicio (DRI). Si
 * la imagen no mide un número entero de MCU (los bloques del borde llevan
 * relleno, que al girar quedaría a la vista) o no es de esas, lo dice y quien
 * la usa la gira a mano (descomprimir, girar, comprimir). */
#ifndef HISPA_CAMARA_JGIRA_H
#define HISPA_CAMARA_JGIRA_H
#include <stddef.h>
#include <stdint.h>

#define JG_NO_SE -1             /* no es un JPEG de los que se saben girar así (progresivo, aritmético, 12 bits...) */
#define JG_NO_CABE -2           /* la salida no cabe en lo dado (con n + n / 8 + 1.024 cabe siempre) */
#define JG_BORDES -3            /* no mide un número entero de MCU: girada, el relleno de los bordes quedaría a la vista */
#define JG_ROTA -4              /* los datos están rotos */
#define JG_TABLA -5             /* a sus tablas de Huffman les falta un código que hace falta al girarla */
#define JG_MEMORIA -6

/* el sitio de trabajo (los coeficientes): crece con realloc y se reaprovecha de una imagen a la siguiente */
struct jgira_sitio { int16_t *coef; size_t cabe; };
void jgira_suelta(struct jgira_sitio *w);

/* La imagen e (n octetos), girada 180°, en s (caben «cabe»). Lo que mide, o JG_... */
long jgira_180(const uint8_t *e, size_t n, uint8_t *s, size_t cabe, struct jgira_sitio *w);

/* Lo mismo, pero también sin girar (gira = 0: la misma imagen, codificada otra vez) y con otras marcas de reinicio
 * (reinicio >= 0: cada tantas MCU, 0 ninguna; -1, las suyas). Para las pruebas (MCAMARA): una imagen con marcas
 * de reinicio sin tener un programa de fuera que las ponga. */
long jgira_recodifica(const uint8_t *e, size_t n, uint8_t *s, size_t cabe, struct jgira_sitio *w, int gira, int reinicio);

#endif
