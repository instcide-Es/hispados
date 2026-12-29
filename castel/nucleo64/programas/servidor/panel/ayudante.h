/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/ayudante.h - el Panel Hispa: lo común de
 * las partes del AYUDANTE (uid 0; docs/64/PANEL.md, §1 y §4). */
#ifndef PANEL_AYUDANTE_H
#define PANEL_AYUDANTE_H
#include "comun.h"

#define UID_WEB 130
#define UID_DATOS 140
#define UID_NADIE 65534

/* la respuesta: estado («bien», «mal», «entra»: hace falta entrar, «2fa»: hace
 * falta el 2FA reciente), el texto para la persona y los datos (JSON); y si
 * hace falta, la galleta nueva o un archivo para bajar */
typedef struct {
	const char *estado;
	char texto[600];
	jb j;
	char galleta[80];
	char *cuerpo;
	size_t n_cuerpo;
	char nombre[200];
} resp;

struct sesion;
typedef struct {
	const msg *m;
	const char *accion, *ip, *nav;
	/* (mTLS) el certificado de cliente con el que ha llegado (lo dice el nginx
	 * del panel; vacío si no trae): su serie (hexadecimal, sin ceros delante),
	 * la cuenta y el aparato de su CN («cuenta.aparato») */
	char cli_serie[72], cli_cuenta[24], cli_aparato[24];
	struct sesion *s;
} pet;

void r_bien(resp *r, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void r_mal(resp *r, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
const char *arg(const pet *p, const char *clave);		/* "" si no está */
const char *arg_n(const pet *p, const char *clave, uint32_t *n);
const char *ses_usuario(const pet *p);
int ayudante_fresco(const pet *p);	/* el 2FA, en los últimos 10 minutos */
void auditoria(const pet *p, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

/* ejecutar un programa (sin intérprete), con su usuario, su carpeta y plazo;
 * la salida (stdout y stderr juntos) en sal; el código (o -1) */
int ejecuta(const char *const *argv, uid_t uid, const char *carpeta, char *sal, size_t cabe, int plazo_s);
/* hacer fn en un hijo con el uid dado (las pruebas: sin cambiarlo); lo que
 * escribe en «sal» y su texto de error vuelven al padre; el código de fn */
int en_hijo(uid_t uid, int (*fn)(void *a, jb *sal, char *err, size_t cabe), void *a, jb *sal, char *err, size_t cabe);
int carpeta_servicio(const char *nombre, uid_t uid);	/* /casa/.servicios/NOMBRE, de su uid */
const char *prog(const char *nombre);	/* la ruta del programa (HISPA_PROGS/NOMBRE) */
int hay_prog(const char *nombre);
/* el gestor de servicios: la orden «linea»; su respuesta (sin BIEN/MAL) en d; 0 BIEN, 1 MAL, -1 no contesta */
int gestor(const char *linea, char *d, size_t cabe);
/* las tareas largas: arranca una (argv: hasta 4 órdenes seguidas, separadas
 * por NULL; acaba en dos NULL); su número, o -1 */
int tarea_lanza(const char *titulo, const char *const *argvs, uid_t uid, const char *carpeta, void (*al_acabar)(int codigo, const char *dato), const char *dato);
void tareas_mira(void);

/* las acciones, por partes */
void a_estado(pet *p, resp *r);
void a_servicios(pet *p, resp *r);
void a_servicio(pet *p, resp *r);
void a_registro_servicio(pet *p, resp *r);
void a_cortafuegos(pet *p, resp *r);
void a_abre(pet *p, resp *r);
void a_cierra(pet *p, resp *r);
void a_veta(pet *p, resp *r);
void a_perdona(pet *p, resp *r);
void a_registros(pet *p, resp *r);
void a_registro(pet *p, resp *r);
void a_actualizaciones(pet *p, resp *r);
void a_actualiza(pet *p, resp *r);
void a_tarea_mira(pet *p, resp *r);
void a_webs(pet *p, resp *r);
void a_web_crea(pet *p, resp *r);
void a_web_cambia(pet *p, resp *r);
void a_web_borra(pet *p, resp *r);
void a_web_ssl(pet *p, resp *r);
void a_archivos(pet *p, resp *r);
void a_archivo_lee(pet *p, resp *r);
void a_archivo_baja(pet *p, resp *r);
void a_archivo_escribe(pet *p, resp *r);
void a_archivo_sube(pet *p, resp *r);
void a_archivo_borra(pet *p, resp *r);
void a_carpeta_crea(pet *p, resp *r);
void a_archivo_renombra(pet *p, resp *r);
void a_tareas(pet *p, resp *r);
void a_tarea_pon(pet *p, resp *r);
void a_tarea_quita(pet *p, resp *r);
void a_bases(pet *p, resp *r);
void a_base_crea(pet *p, resp *r);
void a_base_borra(pet *p, resp *r);
void a_base_copia(pet *p, resp *r);
void a_base_restaura(pet *p, resp *r);
void a_copias(pet *p, resp *r);
void a_copia_pon(pet *p, resp *r);
void a_copia_quita(pet *p, resp *r);
void a_copia_ya(pet *p, resp *r);
void a_copia_llave(pet *p, resp *r);
void a_importa(pet *p, resp *r);
void a_panel_nginx(pet *p, resp *r);
void a_panel_dominio(pet *p, resp *r);
/* [auditoría A1] el nginx del panel (fuera de las webs) y el open_basedir de cada web */
const char *panel_cert(void);		/* /casa/.servicios/nginx-panel/fullchain.pem */
const char *panel_clave(void);		/* /casa/.servicios/nginx-panel/clave.pem */
void panel_huella_publica(void);		/* (VPS) /casa/.conf/nginx-panel/huella.txt, la huella a la vista */
int panel_huella_lee(char *h, size_t cabe);	/* (PV-3) la de huella.txt, solo si es de root, sin permisos de más y bien formada */
void panel_conf_al_arrancar(void);	/* (VPS) la configuración del nginx del panel, al día al arrancar */
void panel_viejo_fuera(void);		/* webs/_panel (lo de antes), fuera */
int php_webs_ini(void);	/* 0 bien; -1 si no se ha podido (o php-fpm no se reinicia) */		/* /casa/.conf/php/webs.ini: [PATH=] con el open_basedir de cada web */
void asegura_puerto(int al_arrancar);
void webs_sitios_al_arrancar(void);	/* (ayu_webs.c) las webs de antes, y sus «server» mirados */
int panel_puerto_publico(void);		/* el de nginx (8443) */
/* [fase 3] abrir un puerto en el cortafuegos (cf_abrir, con SEGURIDAD): 0 bien (sal: lo que dice) */
int cortafuegos_abre(int puerto, const char *proto, const char *desde, char *sal, size_t cabe);
/* [fase 3] la primera entrada guiada (primera.c) y lo que deja pendiente para el ayudante */
int primera_main(int argc, char **argv);
int primera_nginx(void);
int equipo_energia(const char *que, char *d, size_t cabe);	/* «apagar» o «reiniciar-equipo»: /dev/energia */
void ayudante_pendiente(void);
void ayudante_pendiente_tic(void);
void pendiente_pon(const char *clave, const char *valor);	/* valor nulo: la quita */
int ayudante_2fa_primera(const char *cuenta);
int ayudante_desde(const char *desde, char *msg, size_t cabe);
const char *panel_desde(void);		/* tunel|local|todos */
int desde_valido(const char *d);	/* tunel, local o todos */
const char *desde_texto(const char *d);	/* «solo por Tailscale (o WireGuard)»... */
int cf_abierto_desde(int puerto, char *de, size_t cabe);	/* lo que dice /dev/cortafuegos: 1 abierto, 0 cerrado, -1 no se lee */

/* ---- (mTLS, 28/12/2026) entrar al panel con certificado de cliente (ayu_cliente.c) ----
 * la autoridad de los clientes del panel, en /casa/.hispa/panel/clientes (de
 * root, 0700; la clave, 0600); su certificado y su lista de revocados, a la
 * vista del nginx del panel en /casa/.conf/nginx-panel (de root, 644) */
const char *panel_cliente(void);		/* apagado|exigido|fuera (panel.txt «cliente=») */
int cliente_modo_valido(const char *m);
int panel_cliente_pon(const char *m);	/* guarda panel.txt con ese modo: 0 o -1 */
void ayudante_ajustes_al_dia(void);	/* panel.txt otra vez si ha cambiado (lo cambia la consola) */
int cliente_ip_exenta(const char *ip);	/* «fuera»: desde el túnel, y solo con el puerto NO abierto a todos, no hace falta */
int cliente_fuera_vale(void);		/* el puerto del panel NO está abierto a todos (ajustes y cortafuegos): «fuera» exime */
int cliente_hace_falta(const char *ip);	/* según el modo y la IP: ¿hace falta el certificado? */
int cliente_vale_serie(const char *serie);	/* 1 si es de un certificado emitido aquí, sin revocar y sin caducar */
void cliente_conf_http(jb *j);		/* lo del bloque http de la configuración del nginx del panel */
void cliente_conf_server(jb *j);	/* lo del server del 8443 (según el modo) */
const char *cliente_ca_publica(void);	/* /casa/.conf/nginx-panel/clientes-ca.pem */
const char *cliente_crl_publica(void);	/* /casa/.conf/nginx-panel/clientes.crl */
void cliente_tic(void);			/* (cada segundo, en el bucle del ayudante) la lista de revocados al día */
void cliente_al_arrancar(void);		/* lo publicado, igual que lo de la autoridad; la lista, al día */
int cliente_consola(int argc, char **argv);	/* ADMIN PANEL cliente ... */
int panel_nginx_al_dia(char *msg, size_t cabe);	/* (ayu_webs.c) configuración, nginx -t y recarga; 0, 1 sin nginx, -1 */
int panel_nginx_si_va(char *msg, size_t cabe);	/* lo mismo, solo si ya está en marcha */
int panel_puerto_reto(void);		/* 8089 (las pruebas del anfitrión lo cambian) */
#endif
