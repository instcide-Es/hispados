/* h5_sim.h - (BT-UART) la Realtek RTL8723BS de mentira por la UART, con el
 * HCI de 3 hilos (H5): tests/bt/h5_sim.c. Lo usan la prueba en el anfitrión
 * (tests/bt/prueba.c, con h5.c y rtl.c de BT.BIN) y el programa que hace de
 * chip para QEMU (tests/bt/uart_bt.c, por el puerto serie COM2). Detrás del
 * firmware, el modelo de adaptador y aparatos de siempre (modelo.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef H5_SIM_H
#define H5_SIM_H
#include <stdint.h>

/* la carpeta con rtl8723bs_fw.bin y rtl8723bs_config-OBDA8723.bin (los de
 * mentira de la prueba: para comprobar lo que llega) */
void h5s_inicia(const char *carpeta_fw);
/* lo que manda el anfitrión, a «baudios» (si no son los del chip, llega mal) */
void h5s_recibe(const uint8_t *d, int n, uint32_t baudios);
/* lo que manda el chip (los octetos), a los baudios de «baudios»: si el chip
 * va a otros, el anfitrión lo recibe mal */
int h5s_saca(uint8_t *d, int cabe, uint32_t baudios);
void h5s_tic(uint32_t t);
void h5s_reinicia(void);	/* sus patillas: como recién encendido (de ROM) */
void h5s_pierde(int cada);	/* (las pruebas) tira un paquete de cada «cada» de los del anfitrión */

extern int h5s_fallos;		/* lo que el anfitrión ha hecho mal */
extern int h5s_firmware_bien;	/* el firmware ha llegado entero, en orden y con su configuración */
extern int h5s_trozos;		/* las FC20h que han llegado */
extern uint32_t h5s_baudios;	/* a cuántos va el chip */
extern int h5s_enlazado;	/* el H5 está activo */
extern int h5s_perdidos, h5s_repetidos;
#endif
