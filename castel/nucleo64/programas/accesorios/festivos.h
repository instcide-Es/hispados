/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/festivos.h - el calendario y los festivos
 * de España para el Reloj de Hispa-64 (y la Agenda, cuando llegue): la
 * tabla y las reglas de festivos.cas de Hispa-Pentium, en C.
 *
 *   - las fechas: bisiesto, los días del mes, el número del día (desde el
 *     1-1-1970) y al revés, el día de la semana (0 el lunes ... 6 el
 *     domingo), la Pascua (Meeus/Butcher), la fecha larga en español;
 *   - los festivos: los nacionales, los de la comunidad elegida y los
 *     locales (de un municipio de la tabla o los del usuario). Las reglas:
 *     fecha fija («dd/mm»), de un año («dd/mm/aaaa»), desde la Pascua
 *     («P-3» el Jueves Santo, «P+1» el Lunes de Pascua), quitar uno de un
 *     año («-dd/mm/aaaa»); «~» delante: la de siempre, si ese año no trae
 *     su lista (las del BOE y de cada comunidad, que mueven alguno al lunes).
 *   Los del usuario: «dd/mm|nombre», una por línea, en festivos.txt de la
 *   carpeta del Reloj; la comunidad y el municipio, en ajustes.txt.
 */
#ifndef FESTIVOS_H
#define FESTIVOS_H

enum { F_NINGUNO, F_NACIONAL, F_COMUNIDAD, F_LOCAL };

extern const char *const DIAS[7];		/* «lunes»... */
extern const char *const MESES[12];		/* «enero»... */
extern const char *const COMUNIDADES[];		/* «Solo los nacionales», «Andalucía»... */
extern const int N_COMUNIDADES;
extern const char *const MUNICIPIOS[];		/* «Ninguno», «Albinyana (Baix Penedès)» */
extern const int N_MUNICIPIOS;

int bisiesto(int a);
int dias_del_mes(int m, int a);
long numero_de_dia(int d, int m, int a);
void de_numero(long n, int *d, int *m, int *a);
int dia_semana(int d, int m, int a);	/* 0 lunes ... 6 domingo */
void pascua(int a, int *d, int *m);
void fecha_larga(int d, int m, int a, char *t, int cabe);	/* «Domingo, 22 de noviembre de 2026» */
/* el número de la semana (ISO 8601) */
int semana_iso(int d, int m, int a);

/* la comunidad y el municipio (y los propios: el texto de festivos.txt) */
void festivos_elige(int comunidad, int municipio);
int festivos_comunidad(void);
int festivos_municipio(void);
void festivos_propios(const char *texto);
/* el festivo de ese día: su clase (F_*) y su nombre en «nombre» (0 si no lo es) */
int festivo(int d, int m, int a, char *nombre, int cabe);

#endif
