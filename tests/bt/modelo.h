/* modelo.h - (BLUETOOTH) el modelo de adaptador Bluetooth (HCI por USB) con
 * aparatos de mentira al otro lado (tests/bt/modelo.c): lo usan la prueba
 * en el anfitrión (tests/bt/prueba.c, con la pila de BT.BIN) y el adaptador
 * USB de mentira para QEMU (tests/bt/usbredir_bt.c, por usb-redir).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef MODELO_BT_H
#define MODELO_BT_H
#include <stdint.h>

/* las clases de adaptador */
#define MOD_GENERICO 0		/* uno cualquiera (0A12:0001, como un CSR) */
#define MOD_INTEL_ROM 1		/* 8087:0A2A (la 7265: sin firmware) */
#define MOD_INTEL_CARGADOR 2	/* 8087:0AAA en su cargador (pide ibt-17-16-1.sfi) */

/* los aparatos del otro lado */
#define R_TECLADO 0		/* «Teclado de prueba»: SSP, solo teclado (el código se teclea) */
#define R_RATON 1		/* «Ratón de prueba»: SSP sin nada (Just Works), sin protocolo de arranque */
#define R_TELEFONO 2		/* «Teléfono de prueba»: comparación numérica; no es HID */
#define R_ANTIGUO 3		/* «Teclado antiguo»: sin SSP (el PIN) */
#define R_BLE 4			/* «Ratón BLE»: HID por GATT, SMP Just Works, el protocolo de arranque */
#define R_BLE_TECLADO 5		/* «Teclado BLE»: HID por GATT, SMP con el código tecleado en él */
#define R_MANDO 6		/* «Pro Controller»: un mando (clase 002508) cuyo SDP no dice HID */
#define N_REMOTOS 7

void mod_inicia(int clase, const char *carpeta_fw);	/* (la carpeta donde está el .sfi de mentira, para comprobarlo) */
void mod_recibe(int clase, const uint8_t *d, int n);	/* lo que manda el anfitrión (TR_ORDEN, TR_ACL, TR_ORDEN_GRANEL) */
int mod_saca(uint8_t *d, int cabe, int *de, int paquete_int, int paquete_granel);	/* lo siguiente: un trozo (como el USB) */
void mod_tic(uint32_t t);				/* el reloj (centésimas) */
uint16_t mod_vid(void), mod_pid(void);

/* lo que hace «la persona» con los aparatos */
void mod_emparejable(int r, int si);			/* el aparato, en modo de emparejar (se deja ver) */
int mod_teclea_codigo(int r, uint32_t codigo);		/* teclea el código en el teclado y pulsa Intro */
void mod_acepta(int r, int si);				/* (el teléfono) «sí, es el mismo número» */
int mod_tecla(int r, uint8_t mods, uint8_t uso);	/* pulsa (uso 0: suelta todo); 0 si ha ido */
int mod_mueve(int r, int dx, int dy, int botones, int rueda);
int mod_mando(int r, uint16_t botones, int cruceta, uint16_t lx, uint16_t ly);	/* (Bluetooth-4) el informe 3Fh de Switch */
void mod_mando_sdp(int r, int modo);			/* (Bluetooth-4) 1: SDP vacío; 2: un registro que no se deja recorrer, con su 0206h; 3: (auditoría) el 2, con largos inflados */
void mod_suplanta(int r);				/* (auditoría) su dirección llama por BR/EDR */
extern int mod_n_acepta, mod_n_rechaza;	/* (auditoría) Accept/Reject_Connection */
void mod_despierta(int r);				/* (encendido) se conecta él solo, como al pulsar una tecla */
void mod_apaga(int r);					/* se apaga (o se va lejos) */
int mod_conectado(int r);
int mod_protocolo(int r);				/* el que le han puesto (0 arranque, 1 informes, -1 ninguno) */
int mod_emparejado(int r);
extern int mod_fallos;					/* lo que el anfitrión ha hecho mal */
extern int mod_firmware_bien;				/* (Intel) el firmware ha llegado entero y en orden */
extern int mod_ddc;					/* (Intel) las partes de su configuración que han llegado */
extern int mod_parche;					/* (Intel ROM) órdenes del parche */
extern uint32_t mod_ordenes;				/* las órdenes HCI que han llegado */

/* (QEMU, usbredir_bt.c) «la persona» hace sola lo que toca: teclea el código
 * de emparejar en el teclado, y cuando el teclado y el ratón están listos,
 * teclea «texto» y mueve el ratón; si el aparato ya estaba emparejado (de
 * un arranque anterior: mod_lee), se despierta solo a los pocos segundos */
void mod_auto(const char *texto_teclado);
int mod_en_cargador(void);
int mod_guarda(const char *archivo);			/* las claves de los aparatos */
int mod_lee(const char *archivo);
extern int mod_cambio_claves;				/* (sube cuando hay que guardarlas) */
extern int mod_tecleado, mod_movido;			/* lo que ha mandado «la persona» */
/* (BLE) */
int mod_le_cifrado(int r);				/* conectado por BLE y cifrado */
int mod_le_avisos(int r);				/* el anfitrión ha encendido los avisos (CCCD) */
int mod_le_protocolo(int r);				/* el modo de protocolo: 0 arranque, 1 informes */
extern int mod_le_emparejados;				/* los SMP que han acabado bien */
extern int mod_le_falla;
extern int mod_le_pide_seguridad, mod_le_peticiones;	/* (AUDITORÍA 0.8.29, AP2-2) el Security Request al conectar; los Pairing Request llegados */
void mod_l2_grande(int r, int n);	/* (AUDITORÍA 0.8.29, AP2-1) un L2CAP de n octetos en un solo ACL */
extern int mod_io_si, mod_io_no;			/* (AUDITORÍA 0.8.29, AP2-6) lo que contesta al IO Capability Request */
void mod_io_sin_pedir(int r);				/* un IO Capability Request que el anfitrión no ha pedido */
void mod_clave_sin_pedir(int r);
void mod_suceso_corto(int code);				/* (AP2-7) un suceso sin sus octetos */			/* una Link Key Notification que el anfitrión no ha pedido */
extern int mod_le_gatt_atras, mod_le_gatt_preguntas;	/* (AP2-9) un GATT que vuelve atrás; las búsquedas llegadas */
extern int mod_le_clave_tam;			/* (auditoría: KNOB) 16 de siempre; 1, la clave corta */
extern int mod_le_informes;
extern int mod_le_acer;
int mod_le_mapa_n(void);
int mod_le_avisos_informe(int i);
int mod_le_blobs(int i);
void mod_no_abre(int i, int si);
extern int mod_le_param;				/* (Bluetooth-4) las peticiones de parámetros (L2CAP LE 12h) contestadas */				/* (Bluetooth-3) las próximas conexiones BLE que no llegan a hacerse (3Eh) */
#endif
