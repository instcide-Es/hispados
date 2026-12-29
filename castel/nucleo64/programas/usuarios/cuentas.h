/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/usuarios/cuentas.h - Hispa-64, etapa 13
 * (docs/64/HISPA-64.md, sección 31): las cuentas de los usuarios, lo común
 * de USUARIOS, ADMIN, ENTRAR, VENTANAS e INSTALAR.
 *
 * La base es /casa/.hispa/usuarios (solo la lee y la escribe uid 0: el
 * núcleo lo niega a los demás), una línea por usuario:
 *     nombre:uid:administrador:nombre visible:contraseña
 * La contraseña, en Argon2id (monocypher), con el formato PHC, que lleva sus
 * parámetros (así se pueden cambiar sin estropear las de antes):
 *     $argon2id$v=19$m=65536,t=3,p=1$SAL$HASH      (base64 sin «=»)
 * Vacía: aún sin poner (el primer usuario de una casa de antes; la pone al
 * entrar la primera vez). Los uid, desde 1000; el gid, el mismo; los
 * administradores, también en el grupo 10.
 *
 * [E0, 29/12/2026] Escribir la base:
 *  - Solo con cu_cambia: toma el cerrojo de la base (flock en
 *    usuarios.cerrojo), la lee OTRA VEZ, llama a la función que hace el cambio
 *    sobre lo recién leído (y que vuelve a mirar lo que haga falta: que la
 *    cuenta siga ahí, que quede un administrador...) y la escribe. Lo lento
 *    (pedir contraseñas, Argon2id) va ANTES, sin el cerrojo. cu_escribe ya no
 *    se ve desde fuera: nadie escribe lo que leyó hace un rato.
 *  - Si la base no se ha leído entera (una línea que no se entiende, o más
 *    cuentas de las que caben), no se escribe: lo no leído se perdería.
 *  - Nada se escribe con campos que rompan el formato: el nombre de la cuenta
 *    (cu_nombre_valido), el uid (de 1000 a 59999, como el núcleo), el nombre
 *    visible (cu_visible_valido: UTF-8 entero, sin caracteres de control, sin
 *    «:», de 1 a 63 octetos), la contraseña (PHC o vacía), sin nombres ni uid
 *    repetidos, y con un administrador al menos.
 * Leer (cu_lee): una línea es una cuenta solo si tiene sus cinco campos y
 * valen; las demás se saltan y se cuentan (cu_lee_e). Un nombre
 * visible que no vale (de una base de antes) se lee como el de la cuenta.
 * El mismo cerrojo vale para lo que cuelga del nombre de una cuenta fuera de
 * la base (el 2FA del Panel: cu_olvida; el ayudante del Panel también lo toma
 * para escribir 2fa.txt). */
#ifndef CUENTAS_H
#define CUENTAS_H
#include <stddef.h>

#ifndef CU_CASA		/* (las pruebas del anfitrión las cambian al compilar: nunca el entorno) */
#define CU_CASA "/casa"
#endif
#ifndef CU_BASE		/* (las pruebas del panel en el anfitrión la cambian al compilar) */
#define CU_BASE CU_CASA "/.hispa/usuarios"
#endif
/* [cuentas E0] «aquí hubo cuentas»: una marca al lado de la base, que se pone al
 * escribirla (y al leerla, si aún no estaba y hay algo en su sitio, con cuentas
 * o dañado: las de antes; si no se puede, cu_leida.marca_mal). Si la
 * base DESAPARECE y la marca sigue, no es «sin cuentas» (el escritorio abierto,
 * la casa pasada otra vez «al primer usuario»): es una base dañada. Solo se
 * quita a mano, como uid 0 (o con la casa entera, al formatear) */
#define CU_HUBO CU_BASE ".hubo"
#define CU_MAX 32
#define CU_PRIMER_UID 1000
#define CU_TOPE_UID 60000	/* (los del núcleo, Casa64.carga_usuarios: de 1000 a 59999) */
#define CU_GRUPO_ADMIN 10
/* los parámetros de ahora (64 MB y 3 pasadas: en un equipo viejo, uno o dos
 * segundos; se guardan con cada contraseña) */
#define CU_ARGON2_M 65536
#define CU_ARGON2_T 3
#define CU_ARGON2_P 1

typedef struct {
	char nombre[24];	/* la cuenta: a-z, 0-9, «-», «_» (/casa/NOMBRE) */
	unsigned uid;
	int admin;
	char visible[64];	/* como se ve («Ana María») */
	char clave[160];	/* PHC de Argon2id, o vacía */
} cu_usuario;

/* la llamada 601 del núcleo: 1 la tabla otra vez, 2 la casa de antes al
 * primer usuario (nombre o NULL), 3 cuántos (o -1 con errno ENODEV: sin casa) */
long cu_nucleo(long op, const char *nombre);

int cu_lee(cu_usuario *u, int max);		/* cuántos; -1 (errno) si no hay base */

/* [E0] cómo ha ido leer la base: entera si no hay líneas raras ni sobran */
typedef struct {
	int raras;		/* líneas que no son ni cuenta, ni comentario, ni vacías */
	int linea_rara;		/* la primera (desde 1), o 0 */
	int sobran;		/* cuentas buenas que no han cabido en «max» */
	int marca_mal;		/* (cu_hay) el errno de no poder poner la marca CU_HUBO; 0, puesta o no tocaba */
} cu_leida;
int cu_lee_e(cu_usuario *u, int max, cu_leida *e);	/* como cu_lee, y en e (o NULL) cómo ha ido */
/* [E0-1] para quien decide «¿hay cuentas?» (ENTRAR, VENTANAS, USUARIOS, SSHD):
 * tres casos, no dos. Devuelve
 *   n >= 1        hay cuentas (en e, si además hay líneas raras o sobran);
 *   0             NO EXISTE el archivo: el equipo sin cuentas, de verdad;
 *   CU_MAL_ROTA   el archivo existe pero no da ninguna cuenta (vacío, solo
 *                 líneas que no se entienden) o no se puede leer: la base
 *                 está DAÑADA. No es «sin cuentas»: quien llama FALLA
 *                 CERRADO (ni primera cuenta, ni intérprete sin contraseña).
 * cu_hay_porque: el motivo, para decirlo (en t) */
int cu_hay(cu_usuario *u, int max, cu_leida *e);
const char *cu_hay_porque(const cu_leida *e, int err, char *t, size_t cabe);
/* [E0-1] con cuentas pero con líneas raras o de más: una línea de aviso para
 * el registro (en t), o NULL si la base está entera */
const char *cu_aviso_tocada(const cu_leida *e, char *t, size_t cabe);
#define cu_entera(e) ((e)->raras == 0 && (e)->sobran == 0)

/* [E0] el cerrojo de la base (flock; anidable). Espera como mucho lo de
 * cu_paciencia (20 s de por omisión). 0, o -1: errno EWOULDBLOCK si sigue
 * ocupada; otro, si no se puede tomar (y entonces NO se sigue) */
int cu_cierra(void);
void cu_abre(void);
void cu_paciencia(int ms);

/* [E0] cambiar la base: con el cerrojo, leída otra vez. «f» cambia u[0..*n-1]
 * (y *n) y devuelve 0 (que se escriba) o un número mayor que 0 (no se hace:
 * cu_cambia devuelve ese número y no escribe). Devuelve 0 (escrita), lo de f,
 * o uno de los CU_MAL_* (cu_porque lo dice en español) */
#define CU_MAL_ES (-1)		/* no se puede leer o escribir (errno) */
#define CU_MAL_OCUPADA (-2)	/* el cerrojo, de otra orden */
#define CU_MAL_ROTA (-3)	/* no se ha leído entera: no se escribe */
#define CU_MAL_CAMPO (-4)	/* algún campo rompería el formato: no se escribe */
typedef int (*cu_cambio)(cu_usuario *u, int *n, void *dato);
int cu_cambia(cu_cambio f, void *dato);
const char *cu_porque(int r);
/* [E0-c] lo que cuelga del NOMBRE de una cuenta fuera de la base (el 2FA del
 * Panel y sus códigos de alta, en panel/2fa.txt; sus IP de siempre, en
 * panel/conocidas.txt): fuera, con el cerrojo de la base. Para que una cuenta
 * nueva con el nombre de una de antes no herede su segundo factor. Cuántas
 * líneas ha quitado, o -1 (errno) */
int cu_olvida(const char *nombre);
int cu_visible_valido(const char *v);		/* 1 si vale de nombre visible */
int cu_clave_valida(const char *phc);		/* 1 si es un PHC (o vacía) que cabe en su campo */
int cu_busca(const cu_usuario *u, int n, const char *nombre);	/* su índice o -1 */
int cu_busca_uid(const cu_usuario *u, int n, unsigned uid);
int cu_admins(const cu_usuario *u, int n);	/* cuántos administradores */
int cu_puede_poner(const cu_usuario *u, int n, int k);	/* [etapa 13, U5] su primera contraseña, al entrar */
int cu_nombre_valido(const char *n);		/* 1 si vale para una cuenta */
/* [E0] nombres que no se dan a una cuenta NUEVA (los usa el Panel en 2fa.txt:
 * «alta»). Solo al crear: una cuenta de antes que se llame así sigue valiendo */
int cu_nombre_reservado(const char *n);
void cu_cuenta_de(const char *visible, char *cuenta);	/* «Ana María» → «anamaria» (24) */
/* [E0-4] un uid nuevo: el mayor de la base, o el último dado si es mayor
 * (un contador que no baja, en usuarios.uid, al lado de la base), más uno; y
 * queda apuntado. Así, borrar la última cuenta y crear otra no reutiliza su
 * uid. Con el cerrojo tomado (dentro de cu_cambia). 0 si no quedan o no se
 * puede apuntar (errno). cu_uid_apunta: que el contador no quede por debajo */
unsigned cu_uid_libre(const cu_usuario *u, int n);
int cu_uid_apunta(unsigned uid);
/* ¿se entiende el contador? 0 sí (o no lo hay: una base de antes); -1 si está
 * pero no se puede leer o no trae un uid, con el porqué en t: así se cuenta
 * solo desde el mayor de la base, y el uid de una cuenta borrada podría darse
 * otra vez. Para avisar (antes de cu_uid_libre o cu_uid_apunta, que lo rehacen) */
int cu_uid_contador(char *t, size_t cabe);
int cu_crea_casa(const char *nombre);		/* /casa/NOMBRE y sus carpetas; 0 o -1 */

int cu_hash(const char *clave, char *phc, size_t cabe);	/* 0, o -1 (sin memoria) */
int cu_comprueba(const char *clave, const char *phc);	/* 1 buena, 0 mala, -1 no se puede */
int cu_prueba_argon2(char *hex65);		/* RFC 9106, 5.3: 1 si sale el de la norma */

int cu_entra(const cu_usuario *u);		/* el proceso pasa a ser el usuario (y HOME); 0 o -1 */
int cu_lee_clave(const char *pregunta, char *d, size_t cabe);	/* en la consola, sin eco; 0 o -1 */
int cu_lee_linea(const char *pregunta, char *d, size_t cabe);
void cu_borra(void *p, size_t n);		/* lo secreto, a cero */
#endif
