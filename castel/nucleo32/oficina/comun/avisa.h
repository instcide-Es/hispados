/* avisa.h - Hispa-64: las notificaciones del sistema (el lado de los
 * programas; el de VENTANAS, nucleo64/programas/ventanas/avisos.c). Un API
 * pequeño para que cualquier programa avise (Agenda, Correo, Reloj, Escudo,
 * Programas, la batería, la captura de pantalla...): un globo abajo a la
 * derecha con un icono (de forma propia: no depende del color), el título,
 * el texto y hasta dos botones, y la lista de los de hoy en la barra (la
 * campana, con cuántos hay sin ver, y «No molestar»).
 *
 * [0.14] Es el único sistema de avisos de Hispa-64: el de h64-terminal (el
 * socket), con lo que traía el de Correo y Agenda (las órdenes de los
 * botones, los avisos fijos y la clave que sustituye) y lo del Reloj (el
 * sonido que insiste). Docs: docs/64/HISPA-64.md, «Las notificaciones».
 *
 * El protocolo: un datagrama a un socket de Unix con nombre abstracto
 * («\0hispa-avisos», AF_UNIX y SOCK_DGRAM; AVISA_NOMBRE=otro, en las
 * pruebas), en texto, «clave=valor» por línea, detrás de «HAV1»; hasta 2 KB:
 *   programa, icono, titulo, texto, boton1, boton2, tema, id;
 *   fijo=1      no se va solo (se queda hasta que se pulsa);
 *   insiste=1   el sonido otra vez cada 5 s mientras se ve (hasta 12);
 *   clave=K     uno nuevo con la misma clave (del mismo usuario) sustituye
 *               al de antes;
 *   sesion=1    [h64-aviso-actualizar] (solo los del sistema, uid 0) si llega
 *               con la pantalla de entrada, VENTANAS lo guarda y lo enseña
 *               cuando entra alguien (si no, se perdería al entrar: la lista
 *               empieza de cero con cada sesión);
 *   orden, orden1, orden2: lo que VENTANAS lanza (como el usuario) con un
 *               clic en el aviso y con cada botón, aunque el programa que
 *               avisó ya no esté; solo las órdenes de la lista de VENTANAS
 *               (los programas de la casa, y «posponer» y «hecho» de la
 *               Agenda).
 * «HAV1Q» con «clave=K»: quitar los de esa clave. Si lleva id (botones con
 * respuesta), VENTANAS contesta a quien lo manda («HAV1R», «id=», «boton=N»:
 * 1 o 2, o 0 si se cierra sin elegir). VENTANAS sabe quién lo manda (su uid,
 * con SO_PASSCRED): solo enseña los del usuario que ha entrado y los del
 * sistema (uid 0). Sin VENTANAS, avisa() da -1 y el programa sigue.
 * Con AVISA_ARCHIVO=ruta (las pruebas en Linux) se apunta cada aviso en ese
 * archivo, una línea: programa|icono|fijo|clave|titulo|texto|b1|b2|orden1|
 * orden2|orden.
 * Solo con OFI_HOY o en Hispa-64 (usa POSIX).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_AVISA_H
#define OFI_AVISA_H

#define AVISOS_NOMBRE "hispa-avisos"	/* (abstracto: con un 0 delante) */
#define AVISOS_MAX 2048

/* los iconos: cada uno con su forma (y su nombre en el mensaje) */
enum { AV_INFO, AV_HECHO, AV_AVISO, AV_ERROR, AV_CORREO, AV_CALENDARIO, AV_DESCARGA, AV_CAPTURA, AV_BATERIA, AV_RELOJ, AV_ESCUDO, AV_N };
extern const char *const avisa_iconos[AV_N];	/* «info», «hecho», «aviso»... */
int avisa_icono_de(const char *nombre);		/* (-1 si no es ninguno) */

/* un aviso completo (lo que no se quiera, NULL o 0) */
typedef struct {
	const char *programa, *titulo, *texto;
	int icono;			/* AV_* */
	const char *boton[2];		/* hasta dos («Posponer 10 min», «Hecho») */
	const char *orden[3];		/* la de cada botón y la del clic en el aviso */
	const char *clave;		/* uno nuevo con la misma clave sustituye al de antes */
	int fijo;			/* no se va solo */
	int insiste;			/* el sonido, otra vez cada 5 s */
	int sesion;			/* [h64-aviso-actualizar] (uid 0) con la pantalla de entrada, guardado hasta que entre alguien */
} avisa_dato;

/* manda el aviso. Sin «respuesta»: 0 si lo ha recibido VENTANAS, -1 si no.
 * Con «respuesta» (y botones): un descriptor para avisa_respuesta, o -1 */
int avisa_envia(const avisa_dato *d, int respuesta);
/* quita los avisos de esa clave (los del mismo usuario): 0 si se ha mandado */
int avisa_quita_clave(const char *clave);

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
int avisa_mensaje_dato(char *d, int cabe, const avisa_dato *a, unsigned id, const char *tema);
int avisa_mensaje(char *d, int cabe, const char *programa, int icono, const char *titulo, const char *texto,
		  const char *boton1, const char *boton2, unsigned id, const char *tema);
#endif
