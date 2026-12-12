/* hermes_modelo.h - El modelo de la Lucent WaveLAN/ORiNOCO (Hermes I) para
 * probar wifi/nucleo/radio_hermes.c sin la tarjeta (tests/wifi/hermes_modelo.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HERMES_MODELO_H
#define HERMES_MODELO_H
#include "nucleo.h"

#define HM_IO 0x100			/* el puerto base del modelo */

/* las redes de mentira que «se oyen» */
enum { HM_ABIERTA, HM_WEP, HM_WPA2 };
struct hm_red {
	const char *ssid;
	o8 bssid[6];
	int canal;
	int nivel;			/* unidades de Agere (dBm + 149) */
	int tipo;
	o8 clave[13];
	int clave_n;			/* WEP: 5 o 13 */
	int solo_compartida;		/* WEP: el punto de acceso solo admite la autenticación de clave compartida */
};

void hm_inicia(int fw_mayor, int fw_menor);	/* la tarjeta recién metida; 7.52 (Silver vieja) o 9.48 (búsqueda extendida) */
void hm_redes(const struct hm_red *r, int n);
p16 hm_lee(d32 puerto);
void hm_escribe(d32 puerto, p16 v);
extern int hm_quejas;			/* lo que el controlador ha hecho mal (el modelo se queja en el registro) */
extern int hm_sacada;			/* la tarjeta «se saca»: todo lee FFFFh */
extern int hm_difusiones;		/* cada cuántos ms manda el punto de acceso una difusión (ARP de otro equipo); 0 nunca */
extern d32 hm_tx_bien, hm_rx_dadas;
extern int hm_wep_puesto, hm_auth_puesta;	/* lo último que se le ha configurado */
#endif
