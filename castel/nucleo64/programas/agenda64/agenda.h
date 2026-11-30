/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/agenda64/agenda.h - Agenda 64 (Hispa-64): lo que
 * comparten sus piezas, sin nada de pintar:
 *   fechas.c    el calendario y los festivos (de festivos.cas de Pentium)
 *   ical.c      leer y escribir iCalendar (RFC 5545) y las repeticiones
 *   vcard64.c   los contactos (vCard 3.0, guardando lo que no se entiende)
 *   almacen.c   dónde se guarda todo: un «vdir» por calendario
 *   dav.c       CalDAV y CardDAV (HTTP/1.1 con Basic sobre TLS, tls64.h)
 *   vigia.c     AGENDA --vigia: los avisos aunque la Agenda esté cerrada
 *   orden.c     AGENDA --orden ...: lo de la consola y las pruebas
 *   ventana.c   la ventana de hoy (la cinta, Día, Semana, Mes, Contactos)
 * Las horas: segundos desde 1970 en UTC; lo de pintar, en la hora del
 * equipo (TZ, la de Madrid). Las citas de todo el día van por días (el
 * número de día desde el 1/1/1970), sin hora: no se mueven con el cambio
 * de hora ni de zona. */
#ifndef AGENDA_H
#define AGENDA_H
#include <stdint.h>
#include <stddef.h>

typedef int64_t i64;

#define AGENDA_VERSION "1.1.0"
#define AGENDA_PROGRAMA "Agenda 1.1.0 (Hispa-64)"

/* ---- las fechas (fechas.c) ---- */
int bisiesto(int a);
int dias_del_mes(int m, int a);
int numero_de_dia(int d, int m, int a);			/* desde el 1/1/1970 */
void de_numero(int n, int *d, int *m, int *a);
int dsem(int n);					/* 0 el lunes ... 6 el domingo */
int dia_de_pascua(int a);
extern const char *const DIAS[7], *const DIAS_CORTOS[7], *const MESES[12];
/* «Lunes, 30 de noviembre de 2026» */
void fecha_larga(int n, char *d, int cabe);
/* lo de la hora local */
i64 local_a_utc(int a, int m, int d, int h, int mi, int s);
void utc_a_local(i64 t, int *a, int *m, int *d, int *h, int *mi, int *s);
int dia_local(i64 t);					/* el número de día (local) de esa hora */
i64 inicio_dia(int n);					/* la medianoche local de ese día, en UTC */
i64 ahora(void);					/* (AGENDA_AHORA en las pruebas) */
/* «dd/mm/aaaa» y «hh:mm» a número: -1 si no vale */
int lee_fecha(const char *t);
int lee_hora(const char *t);				/* minutos desde la medianoche */

/* ---- los festivos ---- */
#define F_NACIONAL 1
#define F_COMUNIDAD 2
#define F_LOCAL 3
extern const char *const COMUNIDADES;	/* «Solo los nacionales|Andalucía|...» (para un desplegable) */
extern const char *const MUNICIPIOS;
void festivos_elige(int comunidad, int municipio);
void festivos_cual(int *comunidad, int *municipio);
/* los del usuario (FESTIVOS.TXT: «dd/mm|nombre», «dd/mm/aaaa|nombre»,
 * «P+n|nombre», «-dd/mm/aaaa|»), de un texto */
void festivos_propios(const char *t);
/* el nombre del festivo de ese día (NULL si no lo es) y su clase */
const char *festivo(int n, int *clase);

/* ---- las citas (ical.c) ---- */
#define MAX_EX 64
typedef struct {
	char uid[160];
	char calendario[64];	/* la carpeta del calendario */
	char archivo[200];	/* el .ics (sin la carpeta) */
	char titulo[256], lugar[256];
	char *notas;		/* (malloc) */
	int todo_dia;
	int en_utc;		/* el DTSTART venía en UTC («Z»): las repeticiones guardan la hora UTC */
	i64 ini, fin;		/* (con hora) UTC */
	int dia_ini, dia_fin;	/* (todo el día) [dia_ini, dia_fin) */
	char rrule[256];	/* tal cual («FREQ=WEEKLY;BYDAY=MO,WE») */
	i64 ex[MAX_EX];		/* EXDATE (con hora: UTC; todo el día: el número de día) */
	int n_ex;
	i64 recur_id;		/* RECURRENCE-ID (0 si no lo es): la vez de la repetida que cambia */
	int aviso;		/* minutos antes; -1 sin aviso */
	i64 modificado;		/* LAST-MODIFIED (o DTSTAMP) */
	char estado[16];	/* STATUS (CANCELLED...) */
	char *otras;		/* (malloc) los renglones que no se entienden, para volver a escribirlos */
	int cumple;		/* (de un contacto: no se guarda) */
} Cita;

/* una vez de una cita en el tiempo (las repetidas, una por vez) */
typedef struct {
	const Cita *c;
	i64 ini, fin;		/* UTC (las de todo el día: sus medianoches locales) */
	int dia_ini, dia_fin;	/* (todo el día) */
	i64 id_vez;		/* lo que identifica esa vez (su inicio original; días si todo el día) */
} Vez;

void cita_limpia(Cita *c);			/* suelta lo de dentro */
void cita_copia(Cita *d, const Cita *o);	/* (con copia de lo de dentro) */
/* lee las VEVENT de un .ics (todas): cuántas en *v (malloc); -1 si no es iCalendar */
int ical_lee(const char *d, size_t n, Cita **v);
/* escribe un VCALENDAR con esas citas (las de un archivo: la principal y sus
 * cambios), en memoria nueva (malloc) */
char *ical_escribe(const Cita *v, int n, size_t *largo);
/* las veces de las citas entre [desde, hasta): cuántas (en *v, malloc);
 * ordenadas por el principio */
int veces_entre(const Cita *c, int n, i64 desde, i64 hasta, Vez **v);
/* un uid nuevo */
void uid_nuevo(char *d, int cabe);

/* ---- los contactos (vcard64.c) ---- */
#define VC_MAX 4
typedef struct {
	char uid[160];
	char archivo[200];
	char nombre[160];	/* FN */
	char apellidos[96], nombre_pila[96];	/* de N */
	char correo[VC_MAX][128];
	char correo_par[VC_MAX][64];	/* sus parámetros (TYPE=work...), tal cual */
	char telefono[VC_MAX][48];
	char telefono_par[VC_MAX][64];
	char direccion[256];	/* ADR, en una línea */
	char adr_crudo[300];	/* el ADR de antes (con sus «;»), si no se ha cambiado */
	char adr_par[64];
	char organizacion[128];
	int cumple_d, cumple_m, cumple_a;	/* BDAY (a 0 si no lo dice) */
	char *notas;		/* (malloc) */
	char *otras;		/* (malloc) lo que no se entiende (PHOTO...), tal cual */
	i64 modificado;		/* REV */
} Contacto;
void contacto_limpia(Contacto *c);
int vcard_lee64(const char *d, size_t n, Contacto **v);
char *vcard_escribe64(const Contacto *c, size_t *largo);

/* ---- el almacén (almacen.c) ---- */
#define MAX_CALENDARIOS 16
typedef struct {
	char carpeta[64];	/* su carpeta («personal») */
	char nombre[96];	/* el que se ve */
	uint32_t color;
	char simbolo[8];	/* una letra o un signo (UTF-8): se ve también sin color */
	char href[400];		/* la colección en el servidor («» si es solo de aquí) */
	char ctag[128];
	int visible;
} Calendario;
extern Calendario cals[MAX_CALENDARIOS];
extern int n_cals;
extern Cita *citas;
extern int n_citas;
extern Contacto *contactos;
extern int n_contactos;
/* las carpetas: $HOME/.config/agenda y $HOME/.config/contactos (o /tmp/...) */
const char *carpeta_agenda(void);
const char *carpeta_contactos(void);
int almacen_lee(void);			/* calendarios, citas y contactos; los ajustes */
void almacen_suelta(void);
int almacen_cal(const char *carpeta);	/* su índice en cals (-1) */
int almacen_nuevo_cal(const char *carpeta, const char *nombre);
int almacen_guarda_cal(int k);		/* calendario.txt */
/* guarda la cita (y las que comparten su uid en el mismo archivo); la pone
 * en citas[] si es nueva. 0 si va */
int almacen_guarda_cita(const Cita *c);
int almacen_borra_cita(const char *uid, const char *calendario);
/* quitar una vez de una repetida (EXDATE) */
int almacen_quita_vez(const char *uid, const char *calendario, i64 id_vez);
int almacen_guarda_contacto(const Contacto *c);
int almacen_borra_contacto(const char *uid);
/* los ajustes de la agenda (ajustes.txt): comunidad, municipio, vista */
void ajustes_agenda_guarda(void);
extern int vista_guardada;
/* las citas de los cumpleaños de los contactos (en citas[], marcadas) */
void almacen_cumples(void);
/* un archivo entero (malloc, con 0 detrás); NULL si no */
char *lee_archivo(const char *ruta, size_t *n);
int escribe_archivo(const char *ruta, const char *d, size_t n);	/* (a uno .nuevo y renombra) */

/* ---- la sincronización (dav.c) ---- */
typedef struct {
	char url[400];		/* lo que escribió el usuario («https://nube.ejemplo/») */
	char usuario[128];
	char clave[128];
	char cal_home[400], libreta[400];	/* lo descubierto */
	char cert_dudoso[200];	/* (se ha rechazado por desconocido) */
} CuentaDav;
extern CuentaDav cuenta;
int cuenta_lee(void);
int cuenta_guarda(void);
/* lo que va pasando (lo dice la ventana o la consola) */
extern void (*dav_dice)(const char *t);
/* descubrir y sincronizar todo: 0 si va; en «resumen», lo hecho */
int dav_sincroniza(char *resumen, int cabe);
/* el último error (en español) y si fue un certificado desconocido */
extern char dav_error[400];
extern int dav_cert_desconocido;

/* ---- el vigía y las órdenes ---- */
int vigia(void);
int agenda_orden(int n, char **v);
int pospon(const char *uid, const char *vez, int minutos);
int hecho(const char *uid, const char *vez);
int agenda_ventana(int n, char **v);
#endif
