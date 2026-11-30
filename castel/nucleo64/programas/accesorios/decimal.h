/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/decimal.h - las cuentas decimales de la
 * Calculadora de Hispa-64 (como decimal.cas de la de Hispa-Pentium, más
 * ancho): un número es m × 10^e con m de hasta 18 cifras (las cuentas, con
 * 128 bits por dentro). Así 0,1 + 0,2 da 0,3 y los euros salen exactos.
 * Lo que no es de sumar, restar, multiplicar y dividir (los senos, los
 * logaritmos...) se hace con long double (64 bits de mantisa) y se vuelve a
 * decimal con 16 cifras: sen 30° da 0,5.
 * El redondeo es el comercial (la mitad, hacia fuera: 2,345 € -> 2,35 €).
 */
#ifndef DECIMAL_H
#define DECIMAL_H
#include <stdint.h>

#define DEC_CIFRAS 18

enum { DEC_BIEN, DEC_DIV0, DEC_GRANDE, DEC_MAL };

typedef struct {
	int64_t m;		/* la mantisa (con signo) */
	int e;			/* el exponente (de 10) */
	int error;		/* DEC_* */
} dec;

dec dec_ent(int64_t v);
dec dec_cero(void);
int dec_es_cero(dec a);
int dec_neg(dec a);
dec dec_opuesto(dec a);
dec dec_abs(dec a);
dec dec_suma(dec a, dec b);
dec dec_resta(dec a, dec b);
dec dec_mul(dec a, dec b);
dec dec_div(dec a, dec b);
int dec_compara(dec a, dec b);		/* -1, 0, 1 */
/* redondeado a «dec» decimales (comercial) */
dec dec_redondea(dec a, int decimales);
/* a «cifras» cifras significativas */
dec dec_significativas(dec a, int cifras);
/* sin ceros de sobra a la derecha */
dec dec_limpia(dec a);
/* de y a long double */
dec dec_de_real(long double x, int cifras);
long double dec_real(dec a);
/* ¿es entero? y su valor */
int dec_entero(dec a, int64_t *v);

/* de texto: «1.234,5», «-0,25», «1,5E-3» (con coma o punto decimal: si hay
 * coma, el punto es de los miles). 1 si es un número */
int dec_lee(const char *s, dec *a);
/* a texto español: la coma decimal y el punto de los miles (si «miles»);
 * con más de «max» cifras (o muy pequeño), en notación científica
 * («1,2345E+25»). Con «fijos» >= 0, siempre esos decimales (los euros: 2) */
void dec_texto(dec a, char *d, int cabe, int max, int miles, int fijos);
/* sin los miles y con punto: lo que se copia para otros programas no;
 * el portapapeles lleva la forma española sin los miles («1234,5») */

/* lo que no es exacto: con long double. «grados»: los ángulos en grados */
dec dec_pot(dec a, dec b);
dec dec_raiz_n(dec a, dec n);
dec dec_raiz(dec a);
dec dec_fact(dec a);
dec dec_fun(int cual, dec a, int grados);
enum { F_SEN, F_COS, F_TAN, F_ASEN, F_ACOS, F_ATAN, F_LOG, F_LN, F_EXP10, F_EXP, F_SENH, F_COSH, F_TANH };
dec dec_pi(void);
dec dec_e(void);

#endif
