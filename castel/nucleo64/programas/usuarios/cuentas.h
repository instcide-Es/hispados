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
 *    se ve desde fuera: nadie escribe lo que leyó hace un rato. */
#ifndef CUENTAS_H
#define CUENTAS_H
#include <stddef.h>

#ifndef CU_CASA		/* (las pruebas del anfitrión las cambian al compilar: nunca el entorno) */
#define CU_CASA "/casa"
#endif
#ifndef CU_BASE		/* (las pruebas del panel en el anfitrión la cambian al compilar) */
#define CU_BASE CU_CASA "/.hispa/usuarios"
#endif
#define CU_MAX 32
#define CU_PRIMER_UID 1000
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
typedef int (*cu_cambio)(cu_usuario *u, int *n, void *dato);
int cu_cambia(cu_cambio f, void *dato);
const char *cu_porque(int r);
int cu_busca(const cu_usuario *u, int n, const char *nombre);	/* su índice o -1 */
int cu_busca_uid(const cu_usuario *u, int n, unsigned uid);
int cu_admins(const cu_usuario *u, int n);	/* cuántos administradores */
int cu_puede_poner(const cu_usuario *u, int n, int k);	/* [etapa 13, U5] su primera contraseña, al entrar */
int cu_nombre_valido(const char *n);		/* 1 si vale para una cuenta */
void cu_cuenta_de(const char *visible, char *cuenta);	/* «Ana María» → «anamaria» (24) */
unsigned cu_uid_libre(const cu_usuario *u, int n);
int cu_crea_casa(const char *nombre);		/* /casa/NOMBRE y sus carpetas; 0 o -1 */

int cu_hash(const char *clave, char *phc, size_t cabe);	/* 0, o -1 (sin memoria) */
int cu_comprueba(const char *clave, const char *phc);	/* 1 buena, 0 mala, -1 no se puede */
int cu_prueba_argon2(char *hex65);		/* RFC 9106, 5.3: 1 si sale el de la norma */

int cu_entra(const cu_usuario *u);		/* el proceso pasa a ser el usuario (y HOME); 0 o -1 */
int cu_lee_clave(const char *pregunta, char *d, size_t cabe);	/* en la consola, sin eco; 0 o -1 */
int cu_lee_linea(const char *pregunta, char *d, size_t cabe);
void cu_borra(void *p, size_t n);		/* lo secreto, a cero */
#endif
