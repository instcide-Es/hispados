/* sms.h - (CONSOLAS) lo de Hispa-System que va además de consola.h: para el
 * frontal (la partida guardada antes del primer cuadro, la RAM para decir el
 * estado del juego en las pruebas) y para las pruebas en el anfitrión.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef SMS_H
#define SMS_H
#include "consola.h"

/* la RAM del cartucho (32 KB), siempre, tras cargar(): el frontal la llena
 * con el .SAV justo después de cargar y antes del primer cuadro (cargar()
 * la deja a cero) */
c_u8 *sms_pila_dentro(c_u32 *largo);
/* marcarla como encendida: pila() la da ya (y se vuelve a guardar) */
void sms_pila_usada(void);
/* un octeto de la RAM de la consola (C000h-DFFFh), sin efectos */
c_u8 sms_ram(c_u16 dir);

/* (las pruebas) la RAM de la consola y la del cartucho, tal cual */
c_u8 *sms_ram_entera(void);	/* 8 KB */
/* (las pruebas) un programa de CP/M: memoria plana de 64 KB, el programa en
 * 100h y las funciones 2 y 9 del sistema, que salen por «letra»; acaba al
 * saltar a 0. Da 0 si ha acabado bien */
int sms_cpm(const c_u8 *prog, c_u32 largo, void (*letra)(char c), unsigned long long tope_ciclos);
#endif
