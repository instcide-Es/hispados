/* =============================================================================
 *  descargas/motor.h - EL MOTOR COMÚN DE LAS DESCARGAS de Hispa-Pentium, para
 *  los programas en C (docs/PENTIUM.md, «El motor de las descargas»).
 *  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 *  Quien baja de verdad es DESCARGA.BIN (udescarg.cas: HTTP y HTTPS con
 *  TLS.BIN, las redirecciones acotadas, seguir con «Range» lo cortado, los
 *  reintentos cuando la red se va, max=, pausar y cancelar). Esto es lo de
 *  este lado: la COLA de un programa (varios trabajos, N a la vez), el
 *  progreso, cancelar, pausar y reanudar, los reintentos de más, dejar un
 *  trabajo al motor para que siga aunque se cierre el programa, y los nombres
 *  saneados. Lo usan el Navegador («Guardar imagen/enlace como...», y lo
 *  grande, que deja al motor), el «Abrir» de los programas con una dirección
 *  web (oficina/comun/abre_url.c) y lo usará el gestor de descargas.
 *
 *  Cada trabajo es un archivo NOMBRE.TRA en la carpeta del motor del usuario
 *  (dsc_carpeta: X:\USUARIOS\<suya>\AJUSTES\DESCARGAS; sin usuarios,
 *  X:\DESCARGA\TRABAJOS) con «url=», «destino=», «max=» y, si hace falta,
 *  «galleta=»; a su lado DESCARGA deja NOMBRE.AVA (el avance: «hecho total
 *  texto»), NOMBRE.INF (cómo ha acabado) y REGISTRO.TXT (una línea por
 *  descarga); y mira NOMBRE.CAN (cancelar) y NOMBRE.PAU (pausar). Así otro
 *  programa (el gestor) puede ver y seguir lo que este ha dejado.
 *
 *  Todo en UTF-8 (rutas incluidas: se pasan a la 437 del núcleo por dentro).
 *  Sin la biblioteca de C: solo las llamadas al sistema (vale para el
 *  Navegador, la oficina y lo que venga).
 * ============================================================================= */
#ifndef DESCARGAS_MOTOR_H
#define DESCARGAS_MOTOR_H

#define DSC_MAX 16			/* trabajos de un programa a la vez (en su cola) */
#define DSC_RUTA 264			/* lo más largo de una ruta (MAX_RUTA del núcleo: 260) */
#define DSC_URL 2048			/* lo más largo de una dirección */
#define DSC_MAX_DEFECTO (256u * 1024 * 1024)	/* lo que se deja bajar si no se dice (256 MB) */

enum dsc_estado {
	DSC_LIBRE = 0,		/* (el hueco no se usa) */
	DSC_ESPERA,		/* en la cola */
	DSC_BAJANDO,
	DSC_PAUSADA,		/* lo bajado está en DESTINO.PAR: dsc_reanuda sigue desde ahí */
	DSC_HECHA,
	DSC_FALLIDA,		/* error: por qué, en dsc_info.error */
	DSC_CANCELADA,
	DSC_SUELTA		/* se ha dejado al motor (sigue aunque se cierre el programa) */
};

typedef struct {
	int estado;		/* DSC_* */
	unsigned hecho, total;	/* octetos (total 0: no se sabe) */
	int codigo;		/* el de DESCARGA.BIN al acabar (0 bien, 1 fallo, 3 cancelada, 4 404, 5 en uso, 6 en pausa, 7 demasiado grande) */
	int http;		/* lo último que dijo el servidor */
	int intentos;		/* las veces que se ha lanzado */
	char url[DSC_URL];
	char destino[DSC_RUTA];	/* UTF-8 */
	char tipo[64];		/* su Content-Type («image/png») */
	char nombre[208];	/* el nombre que da el servidor (Content-Disposition), ya saneado (UTF-8) */
	char texto[200];	/* lo que dice el avance («Bajando», «Reintentando (2 de 5)»...), UTF-8 */
	char error[260];	/* por qué no se ha podido, en español (UTF-8) */
} dsc_info;

/* la carpeta del motor del usuario (UTF-8); 0 bien */
int dsc_carpeta(char *d, int cabe);
/* la carpeta de las descargas del usuario (UTF-8): con usuarios,
 * X:\USUARIOS\<suya>\DOCUMENT\Descargas (se hace si no está); sin ellos,
 * X:\DESCARGA. 0 bien */
int dsc_carpeta_descargas(char *d, int cabe);
/* la carpeta de paso del usuario (lo que se abre desde una dirección web):
 * X:\USUARIOS\<suya>\TEMP\WEB.TMP; sin usuarios, X:\WEB.TMP. 0 bien; si no
 * se puede hacer, -1 (se falla CERRADO: nunca a una carpeta de todos) */
int dsc_carpeta_paso(char *d, int cabe);

/* un trabajo nuevo, a la cola: la dirección (solo http:// y https://), el
 * archivo de destino (UTF-8, ruta entera), lo más que se deja bajar (0:
 * DSC_MAX_DEFECTO), la galleta (Cookie, o NULL: solo va al servidor de la
 * dirección) y DSC_ESCUDO si, al acabar bien, DESCARGA se lo tiene que dar a
 * Escudo (ESCUDO /DESCARGA: lo que sigue el motor solo, sin el programa que
 * lo pidió). Da su número (>= 0) o -1 (con el porqué en dsc_ultimo_error) */
#define DSC_ESCUDO 1
int dsc_nueva(const char *url, const char *destino, unsigned max, const char *galleta, int banderas);
/* sin esperar: arranca lo que toque de la cola y mira lo que va; llamarlo a
 * menudo (en el bucle de sucesos: cada vez cuesta poco) */
void dsc_atiende(void);
/* cómo va el trabajo n; 0 bien, -1 si no existe */
int dsc_info_de(int n, dsc_info *i);
int dsc_estado(int n);
int dsc_cancela(int n);		/* lo bajado a medias se borra */
int dsc_pausa(int n);		/* se queda en DESTINO.PAR */
int dsc_reanuda(int n);		/* sigue desde ahí («Range»: si el servidor no lo deja, desde el principio) */
/* lo bajado a medias (DESTINO.PAR y .PAI) de uno fallido o en pausa, fuera */
void dsc_borra_a_medias(int n);
/* que lo siga el motor aunque se cierre este programa (DESCARGA suelta, con
 * el mismo trabajo); el gestor de descargas lo verá en dsc_carpeta */
int dsc_suelta(int n);
/* se olvida (y se borran su .TRA, .AVA e .INF; no el destino) */
void dsc_olvida(int n);
/* cuántos a la vez (1 a 4; de serie, 2) y cuántas veces más se lanza uno que
 * ha fallado por la red (de serie, 2) */
void dsc_pon_simultaneas(int n);
void dsc_pon_reintentos(int n);
const char *dsc_ultimo_error(void);

/* ---- los nombres (todo UTF-8) ---- */
/* un nombre de archivo que vale y no hace daño: sin carpetas («../», «C:\»),
 * sin letras de control ni las que no valen en un nombre (\ / : * ? " < > |),
 * sin puntos ni espacios al principio ni al final, sin los nombres del DOS
 * (CON, PRN, AUX, NUL, COM1..9, LPT1..9), hasta 120 letras (con la extensión
 * a salvo); si no queda nada, «descarga» */
void dsc_nombre_seguro(const char *nombre, char *d, int cabe);
/* el nombre de una dirección: lo último del camino, sin «?» ni «#», con los
 * %XX descodificados y saneado; si no hay, «descarga» */
void dsc_nombre_de_url(const char *url, char *d, int cabe);
/* la extensión que toca a un Content-Type («image/png» -> «png»), o NULL */
const char *dsc_ext_de_tipo(const char *tipo);
/* ¿es un programa, o algo que se ejecuta? (.BIN .EXE .COM .BAT .CMD .PIF .SCR
 * .MSI .JS .VBS .WSF .LNK .HPQ .HTA .JAR .PS1 .REG .CPL .DLL .SYS .DRV) */
int dsc_es_programa(const char *nombre);
/* si ya hay un archivo con ese nombre, «foto (2).jpg», «foto (3).jpg»...
 * (en la misma ruta, UTF-8); 0 bien, -1 si no se encuentra uno libre */
int dsc_unico(char *ruta, int cabe);
/* lo bajado, a Escudo (ESCUDO /DESCARGA, el del sistema), esperando a que
 * acabe: 1 si ha encontrado algo malo, 0 si no, -1 si no hay Escudo */
int dsc_escudo(const char *ruta8);
/* ¿es una dirección web (http:// o https://)? */
int dsc_es_url(const char *t);

/* ---- de la 437 del núcleo a UTF-8 y al revés (para quien lo necesite) ---- */
int dsc_utf8_a_437(const char *t, char *d, int cabe);
int dsc_437_a_utf8(const char *t, char *d, int cabe);

/* =============================================================================
 *  (GESTOR, 22/12/2026) Lo que necesita el gestor de descargas (GESTDESC.BIN,
 *  castel/nucleo32/gestdesc) y lo que usan los demás para mandarle algo
 * ============================================================================= */
/* el límite de velocidad de un trabajo, en K por segundo (0: sin límite):
 * deja NOMBRE.VEL junto al .TRA, y DESCARGA lo mira cada segundo (vale
 * también para uno que ya baja). 0 bien */
int dsc_pon_velocidad(int n, unsigned kbs);
/* los archivos, con las rutas en UTF-8 (como los del motor): leer entero
 * (cuántos, o -1), escribir entero (0 bien), ¿existe?, borrar, cambiar de
 * nombre (0 bien), el largo (o -1) y hacer una carpeta (1 si está) */
int dsc_lee_todo(const char *ruta8, char *d, int cabe);
int dsc_escribe_todo(const char *ruta8, const char *t, unsigned n);
int dsc_existe(const char *ruta8);
void dsc_borra(const char *ruta8);
int dsc_renombra(const char *viejo8, const char *nuevo8);
int dsc_largo(const char *ruta8);
int dsc_haz_carpeta(const char *ruta8);
/* lo bajado a medias de un destino: DESTINO con otra extensión («.PAR» o
 * «.PAI»: foto.jpg -> foto.PAR, como lo hace DESCARGA) */
void dsc_a_medias(const char *destino8, const char *ext, char *d, int cabe);
/* Escudo sin esperar: lanza ESCUDO /DESCARGA (el del sistema) con lo bajado
 * y da su tarea; -1 si no hay Escudo, -2 si no se puede lanzar. Y si una
 * tarea hija ha acabado: su código, o -1 si sigue */
int dsc_escudo_lanza(const char *ruta8);
int dsc_tarea_acabada(unsigned t);

/* El gestor de descargas: el cerrojo que toma mientras está abierto (la
 * llamada 239), si está instalado (X:\HISPA\GESTDESC.BIN o X:\GESTDESC.BIN)
 * y si está abierto */
#define DSC_CERROJO_GESTOR "GESTDESC"
int dsc_gestor_instalado(void);
int dsc_gestor_abierto(void);
/* manda una descarga a la lista del gestor: deja un GXXXXXXX.ENT en la
 * carpeta del motor (lo recoge en cuanto lo ve) y, si no está abierto y hay
 * escritorio, lo abre. destino (el archivo, ruta entera: se baja con ese
 * nombre) o carpeta (adonde: el nombre, el de la dirección o el del
 * servidor); galleta, sha (la huella SHA-256 en hexadecimal) y paquete (el
 * nombre de un paquete de enlaces), o NULL. Da 0 si se ha dejado y el gestor
 * está o se abre; 1 si se ha dejado pero no hay escritorio para abrirlo (la
 * bajará al abrirlo); -1 si no hay gestor o no se ha podido (quien llama la
 * baja él, como antes) */
int dsc_al_gestor(const char *url, const char *destino, const char *carpeta, unsigned max,
		  const char *galleta, const char *sha, const char *paquete);

#endif
