/* hispa.h (Hispa-64) - la capa de Hispa-64 de lo común de los programas en
 * C de Hispa-Pentium (castel/nucleo32/hispac/hispa.h): las mismas funciones
 * h_* (el registro, los archivos, el azar, la red, TLS), hechas con POSIX y
 * musl en hispa_posix.c, para compilar sin tocarlos los núcleos de SSH
 * (ssh/ssh.c), WireGuard (wg/wg.c) y Tailscale (tailscale/control.c,
 * derp.c, json.c) y la criptografía de hispac/cripto.c.
 *
 * Se mete delante de todo con «-include .../comun/hispa.h»: define
 * HISPA_C_H, así que la hispa.h de Pentium (la que encuentran cripto.h y los
 * demás en su carpeta) ya no hace nada.
 *
 * Lo de 64 bits: los «sockets» de h_* son descriptores (u32); los de TLS,
 * de PRIMERA_SEGURA en adelante. sc() solo existe para las llamadas que no
 * llevan punteros (la fecha y los tics por segundo, que pide wg.c): las de
 * Pentium con punteros en u32 no caben en 64 bits.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_C_H
#define HISPA_C_H
#define HISPA_64 1
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef uint64_t u64;

#define SC_DATO 15
#define DATO_VERSION 3
#define DATO_HZ 9
#define DATO_FECHA 10

#define SIGUE 0xFFFFFF00u
#define ES_ERROR(r) ((u32)(r) >= 0xFFFFFFE0u)

/* los errores de la red (los de redes.cas de Pentium: los mismos números) */
#define SIN_RED 0xFFFFFFEFu
#define SIN_TARJETA 0xFFFFFFEEu
#define SIN_CABLE 0xFFFFFFEDu
#define SIN_IP 0xFFFFFFECu
#define TIEMPO 0xFFFFFFEBu
#define RECHAZADA 0xFFFFFFEAu
#define NO_RESUELVE 0xFFFFFFE9u
#define CORTADA_RED 0xFFFFFFE8u
#define NO_CONEXION 0xFFFFFFE7u
#define INALCANZABLE 0xFFFFFFE6u
#define TLS_CERTIFICADO 0xFFFFFFE5u
#define TLS_FALLO 0xFFFFFFE4u
#define SIN_TLS 0xFFFFFFE3u
#define TLS_SIN_HORA 0xFFFFFFE2u
#define NO_VALE 0xFFFFFFF9u
#define NO_HAY 0xFFFFFFFFu
#define PRIMERA_SEGURA 0x1000
#define MAX_DATOS 8192

/* (solo lo que no lleva punteros: en 64 bits no caben en un u32) */
u32 h64_sc(u32 n, u32 a, u32 b, u32 c);
static inline u32 sc(u32 n, u32 a, u32 b, u32 c) { return h64_sc(n, a, b, c); }

int formatear(char *d, int cabe, const char *p, ...);
int vformatear(char *d, int cabe, const char *p, __builtin_va_list va);

extern u32 h_hz;			/* los tics por segundo (100) */
extern char h_nombre_prog[16];
extern int h_registro_serie;		/* el registro, también por la salida de errores (1, si no lo cambia el programa) */
void h_inicia(const char *nombre);
u32 h_tics(void);
void h_dormir(u32 tics);
void h_escribe(const char *t);
void h_escribef(const char *f, ...);
void h_apunta(const char *f, ...);
extern char h_registro[];
extern u32 h_registro_largo;
void h_salir(int codigo) __attribute__((noreturn));
void *h_memoria(u32 n);
int h_es_ascii_igual(const char *a, const char *b);
int h_empieza(const char *t, const char *p);
void h_copia(char *d, const char *o, int cabe);
int h_hex(const u8 *d, int n, char *t);
int h_de_hex(const char *t, u8 *d, int n);
int h_base64(const u8 *d, int n, char *t, int cabe);
int h_de_base64(const char *t, int n, u8 *d, int cabe);

int h_lee_archivo(const char *ruta, void *d, u32 cabe);
int h_escribe_archivo(const char *ruta, const void *d, u32 n);	/* (0600, y por un temporal: o todo o nada) */
int h_existe(const char *ruta);
void h_carpeta(const char *ruta);
int h_ini(const char *texto, const char *clave, char *valor, int cabe);

void h_azar(void *d, u32 n);		/* getrandom */
void h_ruido(void);

const char *h_texto_error_red(u32 e);
int h_texto_a_ip(const char *t, u32 *ip);	/* (en el orden de la red: el de in_addr) */
void h_ip_a_texto(u32 ip, char *t);	/* (t: 16) */
u32 h_resolver(const char *nombre, u32 *ip);
u32 h_conectar(u32 ip, u32 puerto, u32 espera);
u32 h_enviar(u32 s, const void *d, u32 n);
u32 h_recibir(u32 s, void *d, u32 cabe, u32 espera);	/* n; 0 cerrada; TIEMPO */
void h_cerrar_red(u32 s);
u32 h_escuchar(u32 puerto);
u32 h_aceptar(u32 l, u32 espera, u32 *ip, u32 *puerto);
u32 h_udp_abrir(u32 puerto);
u32 h_udp_enviar(u32 s, u32 ip, u32 puerto, const void *d, u32 n);
u32 h_udp_recibir(u32 s, void *d, u32 cabe, u32 espera, u32 *ip, u32 *puerto);
u32 h_mi_ip(void);
/* TLS 1.2 con BearSSL y las autoridades de w32/tls/anclas.h (y las de
 * HISPA_CA=archivo.pem, para las pruebas) */
u32 h_conectar_seguro(const char *nombre, u32 ip, u32 puerto, u32 espera);
int h_descriptor(u32 s);		/* el descriptor de verdad (para poll), o -1 */
int h_pendiente(u32 s);			/* lo que TLS ya tiene descifrado y sin leer (para no dormirse en poll) */

/* ---- lo que piden los programas de Pentium que se compilan enteros (wg/wgmain.c,
 * tailscale/ts.c: los incluyen red/wg64.c y red/ts64.c, que les ponen su
 * main): los archivos de su carpeta (h_ruta: «\» vale como «/»), los
 * argumentos y el túnel (h_red con O_TUNEL*: /dev/net/tun de Hispa-64). Lo
 * de sus ventanas de Pentium no se llama nunca en 64 (los programas de 64
 * tienen las suyas): aquí solo para que compile ---- */
#define SC_LANZAR 10
#define SC_ESPERAR 11
#define SC_BORRAR 21
#define SC_ATENDER_CORTE 29
#define SC_HUBO_CORTE 30
#define SC_CERRAR_VENTANA 33
#define SC_AJUSTES 68
#define SC_LANZAR_SUELTO 41
#define O_TUNEL 22
#define O_TUNEL_LEER 23
#define O_TUNEL_ENTRA 24
#define O_TUNEL_QUITAR 25
#define O_TUNEL_DNS 26
#define EV_TECLA 1
#define EV_RATON_BAJA 2
#define EV_CERRAR 5
#define T_ESPECIAL 0x100
#define T_ARRIBA 0x148
#define T_ABAJO 0x150
struct suceso { u32 clase, a, b, c; };
extern char h_sistema;
extern u32 h_cab[8];
extern int h_tunel_espera_ms;		/* lo que espera O_TUNEL_LEER si no hay nada (0: nada) */
extern int h_cortado;			/* (Ctrl+C o SIGTERM: lo que miraba SC_HUBO_CORTE) */
extern char h_args[600];		/* los argumentos (h_argumentos), juntos con espacios */
void h_pon_carpeta(const char *carpeta);	/* la de h_ruta (si no: /casa/.hispa, o /tmp/.hispa) */
void h_ruta(char *d, int cabe, const char *dentro);
int h_argumentos(char *d, int cabe);
u32 h_red(u32 orden, u32 a, u32 b, u32 c, const void *d, u32 largo, void *dest, u32 cabe);
int h_hay_escritorio(void);
u32 h_ventana(const char *nombre, u32 ancho, u32 alto);
int h_suceso(u32 v, struct suceso *s, int espera);
void h_rectangulo(u32 v, int x, int y, int ancho, int alto, u32 color);
void h_texto_fondo(u32 v, int x, int y, const char *t, int n, u32 tinta, u32 fondo);
void h_titulo(u32 v, const char *t);
int h_437_de_unicode(u32 u);
u32 h_tecla(int espera);
int h_tun_fd(void);			/* el descriptor del túnel (o -1) */
#endif
