/* avisa.h - Hispa-64: las notificaciones del sistema (el lado de los
 * programas; el de VENTANAS, nucleo64/programas/ventanas/avisos.c). Un API
 * pequeño para que cualquier programa avise (Agenda, Correo, Reloj, Escudo,
 * Programas, la batería, la captura de pantalla...): un globo abajo a la
 * derecha con un icono (de forma propia: no depende del color), el título,
 * el texto y hasta dos botones, y la lista de los de hoy en la barra (la
 * campana, con cuántos hay sin ver, y «No molestar»).
 *
 * El protocolo (docs/64/HISPA-64.md, «Las notificaciones»): un datagrama a
 * un socket de Unix con nombre abstracto («\0hispa-avisos», AF_UNIX y
 * SOCK_DGRAM: no hace falta el protocolo de las ventanas), en texto,
 * «clave=valor» por línea, detrás de «HAV1»; hasta 2 KB. Si lleva botones,
 * VENTANAS contesta a quien lo manda («HAV1R», «id=», «boton=N»: 1 o 2, o
 * 0 si se cierra sin elegir). Sin VENTANAS, avisa() da -1 y el programa
 * sigue (lo dice por su salida, si quiere).
 * Solo con OFI_HOY (Hispa-64 y el anfitrión): usa POSIX.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_AVISA_H
#define OFI_AVISA_H

#define AVISOS_NOMBRE "hispa-avisos"	/* (abstracto: con un 0 delante) */
#define AVISOS_MAX 2048

/* los iconos: cada uno con su forma (y su nombre en el mensaje) */
enum { AV_INFO, AV_HECHO, AV_AVISO, AV_ERROR, AV_CORREO, AV_CALENDARIO, AV_DESCARGA, AV_CAPTURA, AV_BATERIA, AV_RELOJ, AV_ESCUDO, AV_N };
extern const char *const avisa_iconos[AV_N];	/* «info», «hecho», «aviso»... */
int avisa_icono_de(const char *nombre);		/* (-1 si no es ninguno) */

/* un aviso: el programa que lo da («Agenda»), su icono, el título y el
 * texto (UTF-8; el texto puede ser NULL). 0 si lo ha recibido VENTANAS */
int avisa(const char *programa, int icono, const char *titulo, const char *texto);

/* con botones (hasta dos; NULL si no): da un descriptor para esperar la
 * respuesta con avisa_respuesta (que lo cierra al contestar), o -1 */
int avisa_con_botones(const char *programa, int icono, const char *titulo, const char *texto, const char *boton1,
		      const char *boton2);
/* espera la respuesta hasta «ms» (-1: sin plazo): 1 o 2 el botón, 0 si se
 * ha cerrado sin elegir (o ha caducado), -1 si aún no (el descriptor sigue
 * abierto), -2 si falla (y se cierra) */
int avisa_respuesta(int fd, int ms);

/* (para VENTANAS y las pruebas) el mensaje de un aviso en d (cabe octetos);
 * su largo. «tema»: «claro» u «oscuro» (o NULL: el de los ajustes del usuario) */
int avisa_mensaje(char *d, int cabe, const char *programa, int icono, const char *titulo, const char *texto,
		  const char *boton1, const char *boton2, unsigned id, const char *tema);
#endif
