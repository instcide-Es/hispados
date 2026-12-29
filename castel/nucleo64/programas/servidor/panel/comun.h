/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/comun.h - el Panel Hispa
 * (docs/64/PANEL.md): lo común de PANELD, el AYUDANTE y CRON. */
#ifndef PANEL_COMUN_H
#define PANEL_COMUN_H
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define PANEL_UID 150			/* «panel» (fijo en SERVICIO, como web o datos) */
#define PANEL_PUERTO 8090		/* PANELD por TCP en 127.0.0.1: SOLO en las pruebas (--puerto); en la edición de verdad, solo el socket de Unix */
#define PANEL_PUERTO_RETO 8089		/* el reto de acme de panel.DOMINIO (el nginx del panel, en 127.0.0.1) */
#define PANEL_MAX_MSG (34u << 20)	/* un mensaje entre PANELD y el ayudante */
#define PANEL_MAX_SUBIDA (32u << 20)	/* un archivo que se sube */
#define PANEL_MAX_CAMPOS 64
/* los campos fijos de cada mensaje de PANELD al ayudante: la acción, la galleta,
 * el CSRF, la IP, el navegador y (mTLS, 28/12/2026) el certificado de cliente
 * que dice el nginx del panel («SERIE;CN=cuenta.aparato», o vacío); detrás,
 * los argumentos «clave=valor» */
#define PANEL_CAMPOS_FIJOS 6

/* ---- las rutas (todas se pueden cambiar para las pruebas en el anfitrión) ---- */
const char *p_casa(void);		/* HISPA_CASA o /casa */
const char *p_dir_panel(void);		/* /casa/.hispa/panel */
const char *p_sock(void);		/* /casa/.servicios/panel/ayudante.sock (HISPA_PANEL_SOCK) */
const char *p_webs(void);		/* /casa/.servicios/nginx/webs (HISPA_PANEL_WEBS) */
const char *p_registros(void);		/* /casa/.hispa/registro (HISPA_SERV_REGISTRO) */
const char *p_progs(void);		/* HISPA_PROGS o «/» */
/* [auditoría A1] el nginx del panel (otro nginx, uid 150), fuera de las webs */
const char *p_sock_nginx(void);		/* /casa/.servicios/panel/nginx.sock: nginx del panel → PANELD */
const char *p_nginx_panel(void);	/* /casa/.servicios/nginx-panel: su carpeta (uid 150): la clave, el certificado */
const char *p_conf(void);		/* /casa/.conf: lo que escribe root y leen los servicios */
int p_prueba(void);			/* HISPA_PANEL_PRUEBA=1 y sin uid 0 (el anfitrión) */
const char *p_env(const char *e);	/* getenv, solo en el modo de prueba (si no, NULL) */
void p_apunta(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* ---- lo de siempre ---- */
void copia(char *d, const char *s, size_t cabe);
int lee_todo(int fd, void *d, size_t n);	/* 0 o -1 */
int escribe_todo(int fd, const void *d, size_t n);
int64_t ahora_s(void);
int64_t ahora_mono_ms(void);
int iguales_ct(const char *a, const char *b);	/* en tiempo constante (y la misma longitud) */
int azar(void *d, size_t n);			/* getrandom; 0 o -1 */
void azar_hex(char *d, size_t octetos);		/* 2*octetos+1 */
char *lee_archivo(const char *ruta, size_t max, size_t *n);	/* malloc, con 0 al final */
int escribe_archivo(const char *ruta, const void *d, size_t n, int modo);	/* aparte y renombrar, con fsync */
int nombre_valido(const char *s, size_t max);	/* a-z 0-9 - _ */
int dominio_valido(const char *s);		/* ejemplo.es, sub.ejemplo.es */
int nombre_valido_archivo(const char *s);	/* sin «/», «..» ni control */
/* «sftp:USUARIO@EQUIPO:PUERTO:/ruta» (panel.c); us, eq, ru pueden ser NULL */
int destino_valido(const char *d, char *us, char *eq, int *pu, char *ru);

/* ---- texto JSON ---- */
typedef struct { char *d; size_t n, cabe; int mal; } jb;
void jb_ini(jb *j);
void jb_lib(jb *j);
void jb_pon(jb *j, const char *s, size_t n);
void jb_txt(jb *j, const char *s);			/* tal cual */
void jb_fmt(jb *j, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void jb_cad(jb *j, const char *s);			/* "s" escapado */
void jb_cadn(jb *j, const char *s, size_t n);
void jb_clave(jb *j, const char *k);			/* "k": (con coma si hace falta) */
void jb_kc(jb *j, const char *k, const char *v);	/* "k":"v" */
void jb_kn(jb *j, const char *k, long long v);		/* "k":v */
void jb_abre(jb *j, char c);				/* { o [ (con coma si hace falta) */
void jb_cierra(jb *j, char c);

/* ---- los mensajes entre PANELD y el ayudante ----
 * u32 (LE) longitud, y campos: u32 (LE) longitud + octetos */
typedef struct {
	int n;
	const char *v[PANEL_MAX_CAMPOS];
	uint32_t l[PANEL_MAX_CAMPOS];
	char *buf;
} msg;
int msg_manda(int fd, int n, const char **v, const uint32_t *l);
int msg_lee(int fd, msg *m, uint32_t max, int plazo_ms);	/* 0, o -1 */
int manda_fd(int sock, int fd);			/* SCM_RIGHTS; 0 o -1 */
int recibe_fd(int sock, int plazo_ms);		/* el descriptor, o -1 */
void msg_lib(msg *m);
const char *msg_arg(const msg *m, int desde, const char *clave, uint32_t *l);	/* «clave=valor»: el valor */

/* ---- TOTP (RFC 6238), HMAC-SHA1 (RFC 2104), SHA-1 (FIPS 180-4), base32 (RFC 4648) ---- */
void sha1(const void *d, size_t n, uint8_t r[20]);
void hmac_sha1(const uint8_t *k, size_t nk, const void *d, size_t n, uint8_t r[20]);
int base64_cod(const uint8_t *d, size_t n, char *s, size_t cabe);	/* RFC 4648, con «=» */
int base64_dec(const char *s, uint8_t *d, size_t cabe);			/* octetos o -1 */
void sha256(const void *d, size_t n, uint8_t r[32]);
/* la huella SHA-256 del primer certificado de un PEM («AB:CD:...», 96 letras); 0 o -1 */
int huella_pem(const char *pem, char *d, size_t cabe);
int base32_cod(const uint8_t *d, size_t n, char *s, size_t cabe);	/* sin «=» */
int base32_dec(const char *s, uint8_t *d, size_t cabe);			/* octetos o -1 */
uint32_t hotp(const uint8_t *k, size_t nk, uint64_t c, int cifras);
uint32_t totp(const uint8_t *k, size_t nk, int64_t t, int paso, int cifras);
/* el paso que vale (t-1, t, t+1), mayor que «ultimo»; o -1 */
int64_t totp_comprueba(const uint8_t *k, size_t nk, const char *codigo, int64_t t, int64_t ultimo);

/* ---- QR (ISO/IEC 18004), modo de octetos, corrección M ---- */
#define QR_MAX 57			/* hasta la versión 10 */
int qr_haz(const char *texto, uint8_t m[QR_MAX][QR_MAX]);	/* el lado, o 0 */
char *qr_svg(const char *texto);					/* malloc */
char *qr_texto(const char *texto);					/* con ▀▄█ (la consola) */

/* ---- HTTP ---- */
typedef struct {
	char metodo[8], ruta[1024], consulta[2048];
	char galleta[160], csrf[80], origen[200], sitio[32], real_ip[64], navegador[160], host[200], tipo[100], upgrade[32], ws_proto[200], ws_clave[64], ws_version[8];
	char cliente[200];		/* (mTLS) X-Hispa-Cliente, la pone el nginx del panel */
	int n_cliente;			/* cuántas veces viene (más de una: 400) */
	size_t largo;			/* Content-Length */
	int cerrar;			/* Connection: close (o HTTP/1.0) */
	int hay_largo;
} http_pet;
/* mira las cabeceras (de «cab», n octetos, hasta la línea vacía incluida);
 * 0 bien, o el código de error HTTP (400, 405, 411, 413, 414, 431, 501, 505) */
int http_analiza(const char *cab, size_t n, http_pet *p, size_t max_cuerpo);
int url_dec(const char *s, size_t n, char *d, size_t cabe);	/* longitud o -1 */
/* «a=1&b=2»: el valor de clave (decodificado) en d; 1 si está */
int form_val(const char *f, size_t n, const char *clave, char *d, size_t cabe);
/* (mTLS) «SERIE;CN=cuenta.aparato» (lo que pone el nginx del panel: la serie en
 * hexadecimal de mayúsculas, 2-64; la cuenta, a-z 0-9 - _ hasta 23; el aparato,
 * a-z 0-9 - hasta 16): 1 si vale (y sus partes; la serie, sin ceros delante), 0 si no */
int cliente_valido(const char *s, char *serie, size_t cs, char *cuenta, size_t cc, char *aparato, size_t ca);
int aparato_valido(const char *s);		/* a-z 0-9 «-» (no al principio), 1-16 */

/* ---- las rutas de Archivos: dentro de base, sin «..» ---- */
/* rel: lo que pide el panel («ejemplo.es/publico/a.txt»); deja en d la ruta
 * entera; 0 bien, -1 no vale */
int ruta_dentro(const char *base, const char *rel, char *d, size_t cabe);

/* ---- el crontab ---- */
typedef struct {
	uint64_t min;		/* bits 0-59 */
	uint32_t hora;		/* 0-23 */
	uint32_t dia;		/* 1-31 */
	uint16_t mes;		/* 1-12 */
	uint8_t sem;		/* 0-6 (el 7 es el 0) */
	uint8_t dia_todos, sem_todos;
} cron_cuando;
int cron_analiza(const char *s, cron_cuando *c, const char **resto);	/* 0 o -1 */
int cron_toca(const cron_cuando *c, int min, int hora, int dia, int mes, int sem);
#endif
