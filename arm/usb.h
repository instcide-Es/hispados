/* usb.h - el USB de Hispa-ARM (etapa 4, adelantada en la 0.0.3): el
 * controlador DWC2 del BCM2837 en modo anfitrión (dwc2.c), la enumeración y
 * los concentradores (usb.c) y lo que cuelga de ellos: la red del LAN9514
 * (lan9514.c), la red CDC-ECM de QEMU (cdcecm.c) y el teclado de arranque
 * HID (teclado.c).
 *
 * De dónde sale: la especificación USB 2.0 (capítulo 9, los descriptores y
 * las peticiones estándar; capítulo 11, los concentradores y las
 * transferencias divididas), las especificaciones de clase de usb.org (HID
 * 1.11, CDC 1.2 y su ECM), y los registros del DWC2 según los manuales
 * públicos que lo documentan (ver dwc2.c).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_USB_H
#define HISPA_USB_H
#include "hispa.h"

enum { USB_ALTA = 0, USB_COMPLETA = 1, USB_BAJA = 2 };	/* 480, 12, 1,5 Mbit/s */
enum { EP_CONTROL = 0, EP_ISOCRONO = 1, EP_GRANEL = 2, EP_INTERRUPCION = 3 };

/* lo que devuelven las transferencias, si va mal (negativo) */
#define USB_NAK     (-1)	/* el aparato no tiene nada (interrupción) */
#define USB_ATASCO  (-2)	/* STALL: el aparato no quiere */
#define USB_FALLO   (-3)	/* errores de la línea, repetidos */
#define USB_TIEMPO  (-4)	/* no acabó a tiempo */
#define USB_NOHAY   (-5)	/* no hay controlador o aparato */

#define USB_MAX_APARATOS 16
#define USB_CONF_MAX     512

typedef struct UsbAparato UsbAparato;

/* un extremo (endpoint) por el que se transfiere */
typedef struct {
	UsbAparato *ap;
	u8 num, entrada, tipo, intervalo;
	u16 mps;		/* tamaño máximo del paquete */
	u8 pid;			/* el siguiente DATA0/DATA1 (para granel e interrupción) */
} UsbExtremo;

struct UsbAparato {
	int usado, dir, vel;		/* dirección 1..127 y velocidad */
	int padre, puerto;		/* el concentrador del que cuelga (0: el puerto raíz) */
	int tt_hub, tt_puerto;		/* el concentrador de alta velocidad que traduce (divididas) */
	int profundidad;
	u16 mps0;			/* el paquete del extremo 0 */
	u16 vid, pid, version;
	u8 clase, subclase, protocolo, nconf;
	u8 conf_valor;			/* la configuración puesta */
	u8 conf[USB_CONF_MAX];		/* el descriptor de la configuración, entero */
	u16 conf_largo;
	char producto[40];
	const char *controlador;	/* quién lo atiende («concentrador», «red LAN9514»…) */
	int es_hub, hub_puertos;
};

extern UsbAparato usb_aparatos[USB_MAX_APARATOS];

/* dwc2.c: el controlador */
int  dwc2_inicia(int variante);		/* 1 si está y se ha puesto en modo anfitrión */
int  dwc2_variantes(void);		/* cuántas formas de ponerlo en marcha se prueban */
int  dwc2_variante_phy(int v);
const char *dwc2_variante(void);	/* la letra de la que está puesta */
void dwc2_registros(u32 *r);		/* 8: GSNPSID GUSBCFG GAHBCFG GINTSTS HCFG HFNUM HPRT GOTGCTL */
u32  dwc2_fallos_control(void);
int  dwc2_puerto(void);			/* enciende y reinicia el puerto raíz: velocidad, o -1 */
int  dwc2_hay_conexion(void);
const char *dwc2_estado(void);
u32  dwc2_version(void);
int  dwc2_canales(void);
/* una transferencia que espera a acabar (de control o a granel); devuelve
 * los octetos o un USB_* negativo */
int  dwc2_control(UsbAparato *ap, u8 tipo, u8 peticion, u16 valor, u16 indice,
		  u16 largo, void *datos);
int  dwc2_granel(UsbExtremo *ex, void *datos, u32 largo, u32 tope_ms);
/* un pedido que se deja en marcha (recibir de la red, el teclado) en su
 * propio canal: se arma y se mira desde el bucle */
typedef struct {
	int canal;
	UsbExtremo *ex;
	u8 *buf;		/* alineado a 4; de tam octetos (múltiplo del paquete) */
	u32 tam;
	int armado;
	u32 pedido;		/* lo pedido al armarlo */
	u32 vueltas_nak, fallos;
} UsbPedido;
void dwc2_arma(UsbPedido *p);
int  dwc2_mira(UsbPedido *p);		/* -1: sigue; >=0 octetos; USB_* si fue mal */
int  dwc2_interrupcion(UsbExtremo *ex, void *datos, u32 largo);  /* un intento: octetos, USB_NAK… */
u32  dwc2_errores(void);

/* los canales del DWC2: el 0, lo que espera; cada pedido armado, el suyo */
#define CANAL_LAN9514 1
#define CANAL_TECLADO 2
#define CANAL_CDCECM  3

/* usb.c: el DIARIO del USB (0.0.4): cada paso de la puesta en marcha y cada
 * fallo, en un texto que sale por la serie («USB: …»), en la pantalla (sin
 * teclado no se puede pedir nada) y con la orden «usb» */
void usb_anota(const char *f, ...);
const char *usb_diario(void);		/* las líneas, separadas por \n */
const char *usb_ultimo(void);		/* la última */
u32  usb_diario_cambios(void);		/* sube con cada línea */
extern void (*usb_al_anotar)(void);	/* quien pinta (principal.c) */
void usb_resumen(char *b, int n);	/* una línea: qué hay o dónde se quedó */

/* usb.c: enumerar, los concentradores, a quién se le da cada aparato */
int  usb_inicia(void);			/* todo: controlador, puerto raíz, árbol */
void usb_vigila(void);			/* cada segundo: lo que se enchufa en los concentradores */
int  usb_control(UsbAparato *ap, u8 tipo, u8 peticion, u16 valor, u16 indice,
		 u16 largo, void *datos);
int  usb_pon_interfaz(UsbAparato *ap, int interfaz, int variante);
int  usb_texto(UsbAparato *ap, int indice, char *b, int n);	/* un descriptor de texto, en UTF-8 */
/* recorre los descriptores de la configuración: devuelve el siguiente del
 * tipo pedido a partir de *pos (o 0) */
const u8 *usb_descriptor(UsbAparato *ap, int *pos, int tipo);
int  usb_extremo(UsbAparato *ap, int interfaz, int variante, int tipo, int entrada, UsbExtremo *ex);
/* usbpura.c (0.0.7): lo que vale como tamaño de paquete */
int  usb_mps0(int dicho, int vel, int *raro);	/* U-2: el del extremo 0, o el seguro */
int  usb_mps_vale(int mps, int vel);		/* CE-1/TE-1: el de un extremo */
int  usb_cuantos(void);
const char *usb_velocidad(int v);
void usb_lista(void);			/* la orden «usb» */

/* los controladores de clase: cada uno mira si el aparato es suyo */
int lan9514_prueba(UsbAparato *ap);
int cdcecm_prueba(UsbAparato *ap);
int teclado_prueba(UsbAparato *ap);
void teclado_sondea(void);		/* desde el bucle: las teclas, a la consola */
int  teclado_hay(void);
const char *teclado_nombre(void);

#endif
