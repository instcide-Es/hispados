/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/datos.h - Datos, la base de datos sencilla de
 * la Oficina 64 (docs/64/HISPA-64.md, «La Oficina 64, tanda 3»): el motor
 * (datos_motor.c, sin ventana: SQLite por debajo), el CSV (datos_csv.c), los
 * informes en PDF (datos_informe.c) y la ventana (datos.c).
 *
 * El archivo es una base de SQLite de verdad (.sqlite, .db): la abren
 * también las herramientas libres de siempre. Lo propio de Datos va en dos
 * tablas escondidas: _hispa_campos (el tipo de cada campo: texto, número,
 * fecha, sí/no, moneda) y _hispa_consultas (las consultas con nombre). Cada
 * cambio queda en la base al momento: no hay «Guardar».
 *
 * Cómo se guarda cada tipo (para que otros programas lo lean bien):
 *   texto   TEXT              tal cual
 *   número  REAL              1234.5      (se ve «1.234,5»)
 *   fecha   TEXT              2026-12-04  (se ve «04/12/2026»)
 *   sí/no   INTEGER           1 o 0       (se ve «Sí» o «No»)
 *   moneda  REAL              1234.5      (se ve «1.234,50 €»)
 */
#ifndef DATOS_H
#define DATOS_H
#include "so.h"

enum { TC_TEXTO, TC_NUMERO, TC_FECHA, TC_SINO, TC_MONEDA, TC_N };
extern const char *const dm_tipo_nombre[TC_N];	/* «Texto», «Número»... */

#define DM_NOMBRE 64
#define DM_MAX_CAMPOS 64
#define DM_MAX_TABLAS 128
#define DM_MAX_FILTROS 6

typedef struct {
	char nombre[DM_NOMBRE];
	int tipo;		/* TC_* */
} dm_campo;

typedef struct {
	char nombre[DM_NOMBRE];
	dm_campo c[DM_MAX_CAMPOS];
	int n;
} dm_tabla;

enum { CO_IGUAL, CO_DISTINTO, CO_CONTIENE, CO_EMPIEZA, CO_MAYOR, CO_MENOR, CO_ENTRE, CO_VACIO, CO_NO_VACIO, CO_N };
extern const char *const dm_cond_nombre[CO_N];	/* «es igual a», «contiene»... */

typedef struct {
	char campo[DM_NOMBRE];
	int cond;
	char valor[128], valor2[128];
} dm_filtro;

typedef struct {
	char nombre[DM_NOMBRE];	/* («» si no está guardada) */
	char tabla[DM_NOMBRE];
	dm_filtro f[DM_MAX_FILTROS];
	int nf;
	char orden[DM_NOMBRE];	/* el campo («» el orden de entrada) */
	int desc;
} dm_consulta;

/* lo que sale de una consulta: los registros, con lo que se ve de cada campo */
typedef struct {
	dm_tabla t;
	int n, cabe;
	i64 *id;		/* el rowid de cada uno */
	char **v;		/* n × t.n textos (ya con su formato) */
	double *num;		/* n × t.n: el valor de los números y las cantidades (NAN si no lo es) */
	i64 *ent;		/* (vuelta del 10/12/2026) n × t.n: el entero de verdad de un INTEGER */
	unsigned char *es_ent;	/* n × t.n: 1 si el valor es un INTEGER (y ent lo dice exacto) */
} dm_resultado;

/* ---- la base ---- */
/* abre (o crea, con «crear») la base; 0 si va bien, y en *error por qué */
int dm_abre(const char *ruta, int crear, const char **error);
void dm_cierra(void);
int dm_abierta(void);
const char *dm_ruta(void);
const char *dm_error(void);
/* (cada cambio ya se guarda solo; esto lo vuelve a intentar si falló) */
int dm_guarda(void);
int dm_sin_guardar(void);		/* 1 si lo último no se pudo escribir */		/* el último error de SQLite, en español si se puede */

/* ---- las tablas y su estructura ---- */
int dm_tablas(char nombres[][DM_NOMBRE], int max);
int dm_lee_tabla(const char *nombre, dm_tabla *t);	/* 0 si está */
int dm_cuenta(const char *tabla);			/* cuántos registros */
int dm_nombre_valido(const char *n);			/* sin comillas ni «_hispa_» */
int dm_crea_tabla(const dm_tabla *t);			/* 0 si va bien */
int dm_anade_campo(const char *tabla, const char *campo, int tipo);
int dm_renombra_campo(const char *tabla, const char *de, const char *a);
int dm_quita_campo(const char *tabla, const char *campo);
int dm_cambia_tipo(const char *tabla, const char *campo, int tipo);	/* (convierte lo que se pueda) */
int dm_renombra_tabla(const char *de, const char *a);
int dm_borra_tabla(const char *tabla);

/* ---- los registros ---- */
int dm_ejecuta(const dm_consulta *q, dm_resultado *r);	/* 0 si va bien */
void dm_suelta(dm_resultado *r);
const char *dm_celda(const dm_resultado *r, int fila, int campo);
/* el número de una celda de número o cantidad (1; 0 si no lo es o está
 * vacía), el de la base: nunca el texto formateado, que no se vuelve a leer */
int dm_celda_numero(const dm_resultado *r, int fila, int campo, double *v);
/* lo de una celda para cambiarlo (F2): los números, sin millares y con la
 * coma («1234,5»); lo demás, lo que se ve */
void dm_celda_editable(const dm_resultado *r, int fila, int campo, char *d, u32 cabe);
/* lo escrito por el usuario («1.234,5», «4/12/26», «sí») al campo; 0 si
 * va bien (si no, en *error por qué: «no es una fecha») */
int dm_pon_valor(const char *tabla, i64 id, const char *campo, const char *texto, const char **error);
i64 dm_nuevo_registro(const char *tabla);	/* el rowid; -1 si no se puede */
int dm_borra_registro(const char *tabla, i64 id);

/* deshacer y rehacer (las ediciones de los registros; cambiar la estructura
 * no se deshace: se pregunta antes) */
int dm_deshace(char *que, u32 cabe);	/* 1 si se ha deshecho; en «que», qué */
int dm_rehace(char *que, u32 cabe);
int dm_puede_deshacer(void);
int dm_puede_rehacer(void);
void dm_olvida_deshacer(void);
/* (para agrupar varios cambios en un paso: el CSV, borrar varios) */
void dm_grupo_empieza(void);
void dm_grupo_acaba(void);

/* ---- las consultas guardadas ---- */
int dm_consultas(char nombres[][DM_NOMBRE], int max);
int dm_guarda_consulta(const dm_consulta *q);
int dm_lee_consulta(const char *nombre, dm_consulta *q);
int dm_borra_consulta(const char *nombre);
/* la consulta en palabras («Ciudad contiene «ali» · por Nombre ↑») */
void dm_describe(const dm_consulta *q, char *d, u32 cabe);
/* de «Ciudad~ali», «Edad>30», «Alta=entre 1/1/2026 y 31/3/2026», «Nota=» (vacío)... */
int dm_filtro_de_texto(const char *s, dm_filtro *f);

/* ---- los formatos de España ---- */
void dm_formatea_numero(double v, int decimales_fijos, char *d, u32 cabe);	/* «1.234,5» */
void dm_formatea_entero(i64 v, int millares, char *d, u32 cabe);	/* «1.234.567» (o «1234567» sin millares) */
int dm_lee_entero(const char *s, i64 *v);	/* «1.234», «−12», «1234567890123456789»: 1 si es un entero que cabe */
int dm_lee_numero(const char *s, double *v);	/* «1.234,5», «1234.5», «12 €» */
int dm_lee_fecha(const char *s, char iso[11]);	/* «4/12/26» → «2026-12-04» */
int dm_lee_sino(const char *s, int *v);

/* ---- el CSV (datos_csv.c) ---- */
/* importar: una tabla nueva con lo de la primera fila de nombres y los
 * tipos adivinados; en *filas cuántas. 0 si va bien */
int dm_importa_csv(const char *ruta, const char *tabla, int *filas, const char **error);
/* exportar lo de una consulta: «sep» ';' (con la coma decimal, como lo
 * abre la hoja de cálculo en España) o ',' (con el punto) */
int dm_exporta_csv(const dm_consulta *q, const char *ruta, char sep, int *filas, const char **error);

/* ---- las bases de Datos de Hispa-386 y Hispa-486 (datos_bdd.c) ---- */
/* ¿es un .BDD? (por lo de dentro) */
int dm_es_bdd(const u8 *d, u32 n);
/* lo de un .BDD (y de su diario .BDJ, si lo hay: dj puede ser NULL) a la
 * base abierta, recién hecha: todas sus tablas con sus registros. 0 si va
 * bien; si no, en *error por qué */
int dm_importa_bdd(const u8 *d, u32 n, const u8 *dj, u32 ndj, int *tablas, int *registros, const char **error);
/* el .BDD de «ruta» (con el .BDJ que tenga al lado) a una base nueva en
 * «nueva» (no tiene que existir), que queda abierta; el .BDD no se toca. Si
 * falla, no queda base nueva */
int dm_convierte_bdd(const char *ruta, const char *nueva, int *tablas, int *registros, const char **error);

/* ---- los informes (datos_informe.c) ---- */
typedef struct {
	char titulo[128];
	char agrupa[DM_NOMBRE];		/* «» sin grupos */
	int totales;			/* sumar los números y las monedas */
	int apaisado;
} dm_informe;
/* el informe de la consulta en PDF; en *paginas cuántas. 0 si va bien */
int dm_informe_pdf(const dm_consulta *q, const dm_informe *inf, const char *ruta, int *paginas, const char **error);

#endif
