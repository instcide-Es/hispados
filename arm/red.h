/* red.h - la red de Hispa-ARM (0.0.3): la tarjeta (el LAN9514 o la CDC-ECM
 * de QEMU, por USB), la pila IPv4 mínima (ARP, IP, ICMP, UDP, DHCP y TCP de
 * un servidor) y la consola remota por TCP (puerto 2323).
 *
 * De dónde sale: RFC 826 (ARP), 791 (IP), 792 (ICMP), 768 (UDP), 793 y 1122
 * (TCP), 6298 (el plazo de repetición de TCP), 2131 y 2132 (DHCP y sus
 * opciones), 1918 (las direcciones privadas), 854 y 855 (telnet: IAC, DO,
 * DONT, WILL, WONT), 1071 (la suma de comprobación). El diseño (no el
 * código: aquel es Castel x86-64) sigue la pila de Hispa-64
 * (castel/nucleo64/ip64.cas, tcp64.cas, usbred64.cas).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_RED_H
#define HISPA_RED_H
#include "hispa.h"

#define REMOTO_PUERTO 2323

/* ---- la tarjeta ---- */
typedef struct {
	const char *nombre;
	u8 mac[6];
	int enlace;			/* 1: hay cable (o no se sabe y se supone) */
	int mbps, duplex;		/* 10/100; 1 = completo */
	int (*envia)(const u8 *trama, int n);
	void (*sondea)(void);		/* lo llegado, a red_recibe() */
	void (*vigila)(void);		/* cada segundo: el enlace */
	u32 tx, rx, tx_mal, rx_mal;
} RedNic;
void red_nic(RedNic *n);		/* la registra el controlador */
void red_recibe(const u8 *t, int n);	/* una trama Ethernet llegada */

/* ---- la configuración y el estado ---- */
typedef struct {
	RedNic *nic;
	u32 ip, mascara, puerta, dns;	/* en orden del anfitrión: 10.0.2.15 = 0x0A00020F */
	const char *origen;		/* «DHCP», «fija», «esperando a DHCP»… */
	u32 dhcp_servidor, concesion;	/* segundos */
	u64 concedida;			/* segundo en que se concedió */
	u32 fija_ip, fija_mascara, fija_puerta;	/* de cmdline.txt (hispa.ip=…) */
	int sin_dhcp;			/* con hispa.ip= no se hace DHCP */
	u32 ping_enviados, ping_recibidos, eco_contestados;
	u32 arp_rx, ip_rx, tcp_rx, udp_rx, descartados;
} Red;
extern Red red;

void red_inicia(void);			/* lee cmdline.txt y arranca DHCP */
void red_sondea(void);			/* desde el bucle, muchas veces por segundo */
void red_segundo(void);			/* cada segundo */
int  red_lista(void);			/* hay tarjeta */
int  red_con_ip(void);
void red_orden(int narg, char **arg);	/* la orden «red» */
void red_ping(int narg, char **arg);	/* la orden «ping» */
void ip_texto(char *b, int n, u32 ip);
void mac_texto(char *b, int n, const u8 *mac, int completa);
u64  red_ms(void);
u32  red_azar(void);

/* lo de dentro de la pila */
int  red_envia_ip(u32 destino, u8 proto, const u8 *datos, int n);
void udp_envia(u32 destino, u16 origen_p, u16 destino_p, const u8 *datos, int n);
void dhcp_inicia(void);
void dhcp_recibe(const u8 *d, int n);
void dhcp_segundo(void);
const char *dhcp_estado(void);

/* ---- TCP: unas pocas conexiones, para servidores de un puerto ---- */
#define TCP_CONEXIONES 3
#define TCP_RX 2048
#define TCP_TX 16384
typedef struct TcpConexion TcpConexion;
typedef struct {
	u16 puerto;
	/* ¿se acepta esta conexión? (si no, RST) */
	int (*acepta)(u32 ip, u16 puerto);
	void (*abierta)(TcpConexion *c);
	void (*llega)(TcpConexion *c, const u8 *d, int n);
	void (*cerrada)(TcpConexion *c);
	/* cuánto cabe ahora de lo que llega (la ventana que se anuncia; 0.0.6,
	 * H-4); sin ella, TCP_RX */
	int (*libre)(TcpConexion *c);
} TcpServidor;
struct TcpConexion {
	int estado;
	u32 ip; u16 puerto, local;
	u32 snd_una, snd_nxt, snd_wnd, iss;
	u32 rcv_nxt, irs;
	u32 rcv_wnd;			/* la última ventana anunciada */
	u16 mss;
	u8 tx[TCP_TX];
	u32 tx_ini, tx_n;		/* lo que falta por confirmar desde snd_una */
	int fin_pedido, fin_enviado;
	u64 rto_ms, plazo_ms, espera_ms;
	int repeticiones;
	u64 ultima_ms;
	const TcpServidor *srv;
	void *dato;			/* para quien la use */
};
void tcp_escucha(const TcpServidor *s);
void tcp_recibe(u32 origen, u32 destino, const u8 *seg, int n);
int  tcp_escribe(TcpConexion *c, const u8 *d, int n);	/* lo que cupo */
int  tcp_libre(TcpConexion *c);
void tcp_cierra(TcpConexion *c);			/* FIN tras lo que quede */
void tcp_suelta(TcpConexion *c);			/* igual, y el servidor no sabe más */
void tcp_corta(TcpConexion *c);				/* RST */
void tcp_sondea(void);					/* las repeticiones */
void tcp_ventana(TcpConexion *c);			/* el servidor ha leído: abrir la ventana */
int  tcp_abiertas(void);
void tcp_lista(void);
const char *tcp_estado_nombre(int e);

/* ---- la consola remota (remoto.c) ---- */
void remoto_inicia(void);
void remoto_segundo(void);
void remoto_sondea(void);
const char *remoto_estado(char *b, int n);	/* para la pantalla y «red» */
int  remoto_abierta(void);
int  remoto_conectado(void);			/* alguien dentro (con la clave) */
void remoto_sal(void);				/* la orden «salir» */
void remoto_vacia(void);
/* 0.0.6: los mensajes */
void remoto_aviso(const char *s);		/* un aviso en la remota, si hay alguien dentro */
const char *remoto_ip(char *b, int n);		/* la dirección de quien está dentro */
void remoto_tapa_clave(char *s, int n);	/* cambia la clave, si sale, por «clave» */
int  remoto_cola_clave(const char *s, int n, int minimo);	/* D-1: el final de s que es comienzo de la clave */
void remoto_apunta_orden(const char *linea);	/* lo que se ejecuta desde la red, a la serie */			/* que salga lo pendiente (antes de reiniciar) */

/* ---- cmdline.c: lo que el firmware pasa de cmdline.txt ---- */
void arranque_lee(u64 dtb);
int  arranque_valor(const char *nombre, char *b, int n);	/* 1 si está */
const char *arranque_origen(void);

/* ---- redpura.c: lo que no toca el hierro (se prueba en el anfitrión) ---- */
u32  suma_parcial(const u8 *d, int n, u32 s);
u16  suma_final(u32 s);
static inline u16 lee16(const u8 *p) { return (u16)((p[0] << 8) | p[1]); }
static inline u32 lee32be(const u8 *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
static inline void pon16(u8 *p, u16 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
static inline void pon32be(u8 *p, u32 v) { p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v; }
int  iguales(const void *a, const void *b, usize n);
int  ip_privada(u32 ip);
int  ip_permitida(u32 origen, u32 mia, u32 mascara, int fija);
u32  mascara_valida(u32 m);		/* la del DHCP: de /16 a /30, o /24 */
int  ip_lee(const char *s, u32 *ip, int *prefijo);
u32  mascara_de(int prefijo);
int  clave_igual(const char *a, const char *b);
int  clave_valida(const char *c);
void clave_tapa(char *s, int n, const char *clave);	/* la clave, si sale en s, por «clave» */
int  clave_cola(const char *s, int n, const char *clave, int minimo);
int  arranque_busca(const char *linea, const char *nombre, char *b, int n);
int  dtb_bootargs(const u8 *dtb, u32 tope, char *linea, usize n);
/* el LAN9514/LAN95xx: las tramas de un pedido a granel recibido (cabecera
 * de estado de 4 octetos, la trama con su CRC, relleno hasta 4) */
typedef void (*TramaFn)(const u8 *t, int n, void *dato);
int  lan95xx_trocea(const u8 *b, int n, TramaFn f, void *dato, int *malas);
int  lan95xx_cabecera_tx(u8 *b, int n);		/* pone las 2 órdenes delante */
/* telnet: lo que no es texto se quita; a DO/WILL se contesta WONT/DONT */
/* nuestras: las opciones que el servidor ha ofrecido (bit = opción < 32):
 * a su DO no se contesta (aceptado) y su DONT las quita (0.0.6, H-5) */
typedef struct { int fase; u8 orden; u32 nuestras; } Telnet;
#define TELNET_ECO 1		/* RFC 857 */
#define TELNET_SGA 3		/* RFC 858: sin «go ahead» (letra a letra) */
int  telnet_filtra(Telnet *t, u8 c, u8 *resp, int *nresp);	/* el octeto, o -1 */

#endif
