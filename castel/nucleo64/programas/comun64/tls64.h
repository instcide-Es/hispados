/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/comun64/tls64.h - Hispa-64: las conexiones de los
 * programas de hoy (Correo, Agenda): TCP con plazo (IPv4 e IPv6, por nombre
 * con getaddrinfo) y TLS 1.2 encima con BearSSL (terceros/bearssl, MIT), con
 * el certificado y el nombre comprobados contra las autoridades de siempre
 * (w32/tls/anclas.h) y las que el usuario ha dado por buenas
 * ($HOME/.config/autoridades.pem, o /tmp/autoridades-UID.pem sin casa:
 * «Confiar en este certificado», para un servidor propio con su
 * certificado hecho en casa, o importadas de un PEM).
 *
 * Lo mismo vale en Linux (las pruebas, con ASan) y en Hispa-64 (musl).
 * Nada de estado escondido salvo las autoridades (cargadas una vez) y el
 * último certificado rechazado (para ofrecer confiar en él).
 */
#ifndef TLS64_H
#define TLS64_H
#include <stddef.h>
#include <stdint.h>

/* los errores (negativos), los mismos números que so.h del Correo */
#define TLS64_ESPERA (-2)	/* (tls64_recibe) aún no ha llegado nada */
#define TLS64_E_RED (-3)
#define TLS64_E_NOMBRE (-4)	/* no se encuentra el servidor */
#define TLS64_E_CONEXION (-5)	/* no contesta o rechaza */
#define TLS64_E_CERTIFICADO (-6)
#define TLS64_E_TLS (-7)
#define TLS64_E_CORTADA (-9)
#define TLS64_E_OTRO (-10)
/* (además de TLS64_E_CERTIFICADO) el certificado es de una autoridad que no se
 * conoce: se puede ofrecer «Confiar en este certificado» (tls64_confia) */
#define TLS64_E_DESCONOCIDO (-11)

typedef struct tls64 tls64;

/* una conexión TCP (bloqueante, con O_CLOEXEC) a servidor:puerto en
 * plazo_ms; el descriptor o un error (con el porqué en español) */
int red64_tcp(const char *servidor, unsigned puerto, int plazo_ms, char *error, int cabe);

/* TLS 1.2 encima de «fd» (ya conectado): el apretón de manos entero, con
 * «nombre» en el SNI y comprobado en el certificado. NULL si no (y en
 * *codigo el error: TLS64_E_CERTIFICADO, TLS64_E_DESCONOCIDO o TLS64_E_TLS;
 * el descriptor queda abierto: lo cierra quien lo abrió) */
tls64 *tls64_abre(int fd, const char *nombre, int plazo_ms, int *codigo, char *error, int cabe);
/* 0 si se ha mandado todo */
int tls64_envia(tls64 *t, const void *d, size_t n);
/* lo que haya llegado, esperando como mucho espera_ms: n > 0, 0 si el otro
 * ha cerrado, TLS64_ESPERA o un error */
int tls64_recibe(tls64 *t, void *d, size_t cabe, int espera_ms);
/* ¿queda algo descifrado sin leer? */
int tls64_pendiente(tls64 *t);
/* cierra el TLS (close_notify) y el descriptor; suelta la memoria */
void tls64_cierra(tls64 *t);
/* «TLS 1.2, ECDHE, ChaCha20-Poly1305» */
const char *tls64_cifrado(const tls64 *t);

/* las autoridades de más: un archivo PEM (o DER) con certificados; las de
 * un CA son autoridades, las otras se aceptan tal cual (confianza directa).
 * Da cuántas ha añadido. Las de $HOME/.config/autoridades.pem y las de
 * $HISPA_CA (las pruebas) se cargan solas la primera vez */
int tls64_autoridades(const char *ruta);
/* importar las autoridades de un PEM (las de una empresa, un servidor de
 * casa): se añaden a las del usuario. Cuántas, o -1 */
int tls64_importa(const char *ruta);
/* el último certificado rechazado por desconocido: su huella SHA-256
 * («AB:CD:...», 95 letras) y de quién dice ser; 0 si no hay */
int tls64_rechazado(char *huella, int cabe_h, char *sujeto, int cabe_s);
/* confiar en él desde ahora (se añade a $HOME/.config/autoridades.pem, o al
 * archivo «ruta» si no es NULL): 0 si se ha guardado */
int tls64_confia(const char *ruta);

/* el azar del sistema (getrandom o /dev/urandom): 0 si va */
int tls64_azar(void *d, size_t n);
#endif
