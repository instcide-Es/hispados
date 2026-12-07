/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo32/ssh/mlkem768.h - ML-KEM-768 (FIPS 203): mlkem768.c */
#ifndef MLKEM768_H
#define MLKEM768_H
#include <stdint.h>
#define MLKEM_EK 1184		/* la clave pública (de encapsular) */
#define MLKEM_DK 2400		/* la secreta (de desencapsular) */
#define MLKEM_CT 1088		/* el texto cifrado */
/* las claves a partir de d y z (32 octetos al azar cada uno) */
void mlkem_claves_de(const uint8_t d[32], const uint8_t z[32], uint8_t ek[MLKEM_EK], uint8_t dk[MLKEM_DK]);
/* 1 si la clave pública vale (todos sus coeficientes < q) */
int mlkem_ek_vale(const uint8_t ek[MLKEM_EK]);
/* 1 si la secreta vale (FIPS 203, 7.3: el H(ek) que lleva es el de su ek);
 * solo hace falta con una que venga de fuera (la propia, siempre vale) */
int mlkem_dk_vale(const uint8_t dk[MLKEM_DK]);
/* encapsular con m (32 al azar): c y la clave compartida; -1 si ek no vale */
int mlkem_encapsula_de(const uint8_t ek[MLKEM_EK], const uint8_t m[32], uint8_t c[MLKEM_CT], uint8_t ss[32]);
/* desencapsular (con el rechazo implícito: si c no es el bueno, otra clave) */
void mlkem_desencapsula(const uint8_t dk[MLKEM_DK], const uint8_t c[MLKEM_CT], uint8_t ss[32]);
/* una vuelta de prueba: 0 bien */
int mlkem_prueba(void);
#endif
