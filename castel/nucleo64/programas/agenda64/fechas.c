/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/agenda64/fechas.c - Agenda 64: el calendario (los días
 * desde 1970, el día de la semana, la Pascua de Meeus/Butcher) y los
 * festivos: los nacionales de España, los de la comunidad elegida (de
 * serie, Cataluña) y los locales (de serie, Albinyana) con las listas
 * oficiales de 2026 y 2027 (BOE y DOGC) y, para los otros años, las reglas
 * de siempre («~»); y los del usuario (FESTIVOS.TXT). La tabla y las reglas
 * son las de festivos.cas de Hispa-Pentium (sus fuentes, en docs/PENTIUM.md,
 * 14 vicies, «Los festivos»). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include "agenda.h"

const char *const DIAS[7] = { "lunes", "martes", "miércoles", "jueves", "viernes", "sábado", "domingo" };
const char *const DIAS_CORTOS[7] = { "lu", "ma", "mi", "ju", "vi", "sá", "do" };
const char *const MESES[12] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre",
				"octubre", "noviembre", "diciembre" };

int bisiesto(int a)
{
	return (a % 4 == 0 && a % 100 != 0) || a % 400 == 0;
}

int dias_del_mes(int m, int a)
{
	static const int d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

	if (m < 1 || m > 12)
		return 30;
	return m == 2 && bisiesto(a) ? 29 : d[m - 1];
}

/* (la cuenta de H. Hinnant, también antes de 1970: con signo) */
int numero_de_dia(int d, int m, int a)
{
	int y = a - (m <= 2), era = (y >= 0 ? y : y - 399) / 400;
	int yoe = y - era * 400, mp = m > 2 ? m - 3 : m + 9;
	int doy = (153 * mp + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;

	return era * 146097 + doe - 719468;
}

void de_numero(int n, int *d, int *m, int *a)
{
	int z = n + 719468, era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
	int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, y = yoe + era * 400;
	int doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;

	*d = doy - (153 * mp + 2) / 5 + 1;
	*m = mp < 10 ? mp + 3 : mp - 9;
	*a = y + (*m <= 2);
}

int dsem(int n)
{
	int r = (n + 3) % 7;

	return r < 0 ? r + 7 : r;
}

int dia_de_pascua(int a)
{
	int aa = a % 19, b = a / 100, c = a % 100, dd = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
	int h = (19 * aa + b - dd - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7;
	int x = (aa + 11 * h + 22 * l) / 451, m = (h + l - 7 * x + 114) / 31, d = (h + l - 7 * x + 114) % 31 + 1;

	return numero_de_dia(d, m, a);
}

void fecha_larga(int n, char *t, int cabe)
{
	int d, m, a;
	char ds[16];

	de_numero(n, &d, &m, &a);
	snprintf(ds, sizeof ds, "%s", DIAS[dsem(n)]);
	ds[0] = (char)(ds[0] - 32);
	snprintf(t, (size_t)cabe, "%s, %d de %s de %d", ds, d, MESES[m - 1], a);
}

i64 local_a_utc(int a, int m, int d, int h, int mi, int s)
{
	struct tm t;

	memset(&t, 0, sizeof t);
	t.tm_year = a - 1900;
	t.tm_mon = m - 1;
	t.tm_mday = d;
	t.tm_hour = h;
	t.tm_min = mi;
	t.tm_sec = s;
	t.tm_isdst = -1;
	return (i64)mktime(&t);
}

void utc_a_local(i64 t, int *a, int *m, int *d, int *h, int *mi, int *s)
{
	time_t x = (time_t)t;
	struct tm r;

	localtime_r(&x, &r);
	if (a) *a = r.tm_year + 1900;
	if (m) *m = r.tm_mon + 1;
	if (d) *d = r.tm_mday;
	if (h) *h = r.tm_hour;
	if (mi) *mi = r.tm_min;
	if (s) *s = r.tm_sec;
}

int dia_local(i64 t)
{
	int a, m, d;

	utc_a_local(t, &a, &m, &d, NULL, NULL, NULL);
	return numero_de_dia(d, m, a);
}

i64 inicio_dia(int n)
{
	int d, m, a;

	de_numero(n, &d, &m, &a);
	return local_a_utc(a, m, d, 0, 0, 0);
}

i64 ahora(void)
{
	const char *e = getenv("AGENDA_AHORA");

	return e && e[0] ? strtoll(e, NULL, 10) : (i64)time(NULL);
}

int lee_fecha(const char *t)
{
	int d, m, a;

	if (sscanf(t, "%d/%d/%d", &d, &m, &a) != 3)
		return -1;
	if (a < 100)
		a += 2000;
	if (m < 1 || m > 12 || d < 1 || d > dias_del_mes(m, a) || a < 1900 || a > 2200)
		return -1;
	return numero_de_dia(d, m, a);
}

int lee_hora(const char *t)
{
	int h, mi = 0;

	if (sscanf(t, "%d:%d", &h, &mi) < 1 && sscanf(t, "%d.%d", &h, &mi) < 1)
		return -1;
	if (h < 0 || h > 24 || mi < 0 || mi > 59 || (h == 24 && mi))
		return -1;
	return h * 60 + mi;
}

/* ===================================================================== */
/*  Los festivos                                                          */
/* ===================================================================== */
const char *const COMUNIDADES = "Solo los nacionales|Andalucía|Aragón|Asturias|Illes Balears|Canarias|Cantabria|Castilla-La Mancha|"
				"Castilla y León|Cataluña|Comunitat Valenciana|Extremadura|Galicia|Comunidad de Madrid|"
				"Región de Murcia|Navarra|País Vasco|La Rioja|Ceuta|Melilla";
static const char *const CODIGOS[20] = { "ES", "AN", "AR", "AS", "IB", "CN", "CB", "CM", "CL", "CT", "VC", "EX", "GA",
					 "MD", "MC", "NC", "PV", "RI", "CE", "ML" };
const char *const MUNICIPIOS = "Ninguno|Albinyana (Baix Penedès)";
static const char *const CODIGOS_MUNI[2] = { "-", "ALBINYANA" };

static const char *const reglas[] = {
	"ES|01/01|Año Nuevo",
	"ES|06/01|Epifanía del Señor (Reyes)",
	"ES|P-2|Viernes Santo",
	"ES|01/05|Fiesta del Trabajo",
	"ES|15/08|Asunción de la Virgen",
	"ES|12/10|Fiesta Nacional de España",
	"ES|01/11|Todos los Santos",
	"ES|06/12|Día de la Constitución",
	"ES|08/12|Inmaculada Concepción",
	"ES|25/12|Navidad",
	"AN|~P-3|Jueves Santo",
	"AN|~28/02|Día de Andalucía",
	"AN|28/02/2026|Día de Andalucía",
	"AN|02/04/2026|Jueves Santo",
	"AN|02/11/2026|Lunes siguiente a Todos los Santos",
	"AN|07/12/2026|Lunes siguiente a la Constitución",
	"AN|01/03/2027|Día de Andalucía (lunes siguiente)",
	"AN|25/03/2027|Jueves Santo",
	"AN|16/08/2027|Lunes siguiente a la Asunción",
	"AR|~P-3|Jueves Santo",
	"AR|~23/04|San Jorge, Día de Aragón",
	"AR|02/04/2026|Jueves Santo",
	"AR|23/04/2026|San Jorge, Día de Aragón",
	"AR|02/11/2026|Lunes siguiente a Todos los Santos",
	"AR|07/12/2026|Lunes siguiente a la Constitución",
	"AR|25/03/2027|Jueves Santo",
	"AR|23/04/2027|San Jorge, Día de Aragón",
	"AR|16/08/2027|Lunes siguiente a la Asunción",
	"AS|~P-3|Jueves Santo",
	"AS|~08/09|Día de Asturias",
	"AS|02/04/2026|Jueves Santo",
	"AS|08/09/2026|Día de Asturias",
	"AS|02/11/2026|Lunes siguiente a Todos los Santos",
	"AS|07/12/2026|Lunes siguiente a la Constitución",
	"AS|25/03/2027|Jueves Santo",
	"AS|16/08/2027|Lunes siguiente a la Asunción",
	"AS|08/09/2027|Día de Asturias",
	"IB|~P-3|Jueves Santo",
	"IB|~P+1|Lunes de Pascua",
	"IB|~01/03|Día de las Illes Balears",
	"IB|02/03/2026|Lunes siguiente al Día de las Illes Balears",
	"IB|02/04/2026|Jueves Santo",
	"IB|06/04/2026|Lunes de Pascua",
	"IB|26/12/2026|Segunda fiesta de Navidad",
	"IB|01/03/2027|Día de las Illes Balears",
	"IB|25/03/2027|Jueves Santo",
	"IB|29/03/2027|Lunes de Pascua",
	"CN|~P-3|Jueves Santo",
	"CN|~30/05|Día de Canarias",
	"CN|02/04/2026|Jueves Santo",
	"CN|30/05/2026|Día de Canarias",
	"CN|02/11/2026|Lunes siguiente a Todos los Santos",
	"CN|25/03/2027|Jueves Santo",
	"CN|16/08/2027|Lunes siguiente a la Asunción",
	"CB|~P-3|Jueves Santo",
	"CB|~28/07|Día de las Instituciones de Cantabria",
	"CB|~15/09|La Bien Aparecida",
	"CB|02/04/2026|Jueves Santo",
	"CB|28/07/2026|Día de las Instituciones de Cantabria",
	"CB|15/09/2026|La Bien Aparecida",
	"CB|07/12/2026|Lunes siguiente a la Constitución",
	"CB|25/03/2027|Jueves Santo",
	"CB|28/07/2027|Día de las Instituciones de Cantabria",
	"CB|15/09/2027|La Bien Aparecida",
	"CM|~P-3|Jueves Santo",
	"CM|~31/05|Día de Castilla-La Mancha",
	"CM|02/04/2026|Jueves Santo",
	"CM|06/04/2026|Lunes de Pascua",
	"CM|04/06/2026|Corpus Christi",
	"CM|02/11/2026|Lunes siguiente a Todos los Santos",
	"CM|25/03/2027|Jueves Santo",
	"CM|27/05/2027|Corpus Christi",
	"CM|31/05/2027|Día de Castilla-La Mancha",
	"CL|~P-3|Jueves Santo",
	"CL|~23/04|Fiesta de Castilla y León",
	"CL|02/04/2026|Jueves Santo",
	"CL|23/04/2026|Fiesta de Castilla y León",
	"CL|02/11/2026|Lunes siguiente a Todos los Santos",
	"CL|07/12/2026|Lunes siguiente a la Constitución",
	"CL|25/03/2027|Jueves Santo",
	"CL|23/04/2027|Fiesta de Castilla y León",
	"CL|16/08/2027|Lunes siguiente a la Asunción",
	"CT|~P+1|Lunes de Pascua",
	"CT|~24/06|Sant Joan",
	"CT|~11/09|Diada Nacional de Catalunya",
	"CT|~26/12|Sant Esteve",
	"CT|06/04/2026|Lunes de Pascua",
	"CT|24/06/2026|Sant Joan",
	"CT|11/09/2026|Diada Nacional de Catalunya",
	"CT|26/12/2026|Sant Esteve",
	"CT|29/03/2027|Lunes de Pascua",
	"CT|24/06/2027|Sant Joan",
	"CT|11/09/2027|Diada Nacional de Catalunya",
	"VC|~19/03|San José",
	"VC|~P+1|Lunes de Pascua",
	"VC|~24/06|San Juan",
	"VC|~09/10|Día de la Comunitat Valenciana",
	"VC|19/03/2026|San José",
	"VC|06/04/2026|Lunes de Pascua",
	"VC|24/06/2026|San Juan",
	"VC|09/10/2026|Día de la Comunitat Valenciana",
	"VC|19/03/2027|San José",
	"VC|29/03/2027|Lunes de Pascua",
	"VC|09/10/2027|Día de la Comunitat Valenciana",
	"EX|~P-3|Jueves Santo",
	"EX|~08/09|Día de Extremadura",
	"EX|02/04/2026|Jueves Santo",
	"EX|08/09/2026|Día de Extremadura",
	"EX|02/11/2026|Lunes siguiente a Todos los Santos",
	"EX|07/12/2026|Lunes siguiente a la Constitución",
	"EX|25/03/2027|Jueves Santo",
	"EX|08/09/2027|Día de Extremadura",
	"EX|11/10/2027|Fiesta de Extremadura (por el 15 de agosto)",
	"GA|~P-3|Jueves Santo",
	"GA|~17/05|Día de las Letras Gallegas",
	"GA|~25/07|Día Nacional de Galicia",
	"GA|19/03/2026|San José",
	"GA|02/04/2026|Jueves Santo",
	"GA|24/06/2026|San Juan",
	"GA|25/07/2026|Día Nacional de Galicia",
	"GA|19/03/2027|San José",
	"GA|25/03/2027|Jueves Santo",
	"GA|17/05/2027|Día de las Letras Gallegas",
	"MD|~P-3|Jueves Santo",
	"MD|~02/05|Fiesta de la Comunidad de Madrid",
	"MD|02/04/2026|Jueves Santo",
	"MD|02/05/2026|Fiesta de la Comunidad de Madrid",
	"MD|02/11/2026|Lunes siguiente a Todos los Santos",
	"MD|07/12/2026|Lunes siguiente a la Constitución",
	"MD|19/03/2027|San José",
	"MD|25/03/2027|Jueves Santo",
	"MD|16/08/2027|Lunes siguiente a la Asunción",
	"MC|~19/03|San José",
	"MC|~P-3|Jueves Santo",
	"MC|~09/06|Día de la Región de Murcia",
	"MC|19/03/2026|San José",
	"MC|02/04/2026|Jueves Santo",
	"MC|09/06/2026|Día de la Región de Murcia",
	"MC|07/12/2026|Lunes siguiente a la Constitución",
	"MC|19/03/2027|San José",
	"MC|25/03/2027|Jueves Santo",
	"MC|09/06/2027|Día de la Región de Murcia",
	"NC|~19/03|San José",
	"NC|~P-3|Jueves Santo",
	"NC|~P+1|Lunes de Pascua",
	"NC|19/03/2026|San José",
	"NC|02/04/2026|Jueves Santo",
	"NC|06/04/2026|Lunes de Pascua",
	"NC|02/11/2026|Lunes siguiente a Todos los Santos",
	"NC|19/03/2027|San José",
	"NC|25/03/2027|Jueves Santo",
	"NC|29/03/2027|Lunes de Pascua",
	"PV|~P-3|Jueves Santo",
	"PV|~P+1|Lunes de Pascua",
	"PV|19/03/2026|San José",
	"PV|02/04/2026|Jueves Santo",
	"PV|06/04/2026|Lunes de Pascua",
	"PV|25/07/2026|Santiago Apóstol",
	"PV|25/03/2027|Jueves Santo",
	"PV|29/03/2027|Lunes de Pascua",
	"PV|07/10/2027|Aniversario del primer Gobierno Vasco",
	"RI|~P-3|Jueves Santo",
	"RI|~P+1|Lunes de Pascua",
	"RI|~09/06|Día de La Rioja",
	"RI|02/04/2026|Jueves Santo",
	"RI|06/04/2026|Lunes de Pascua",
	"RI|09/06/2026|Día de La Rioja",
	"RI|07/12/2026|Lunes siguiente a la Constitución",
	"RI|25/03/2027|Jueves Santo",
	"RI|29/03/2027|Lunes de Pascua",
	"RI|09/06/2027|Día de La Rioja",
	"CE|~P-3|Jueves Santo",
	"CE|~05/08|Nuestra Señora de África",
	"CE|~02/09|Día de Ceuta",
	"CE|02/04/2026|Jueves Santo",
	"CE|27/05/2026|Fiesta del Sacrificio (Eid al-Adha)",
	"CE|05/08/2026|Nuestra Señora de África",
	"CE|02/09/2026|Día de Ceuta",
	"CE|25/03/2027|Jueves Santo",
	"CE|17/05/2027|Fiesta del Sacrificio (Eid al-Adha)",
	"CE|05/08/2027|Nuestra Señora de África",
	"ML|~P-3|Jueves Santo",
	"ML|~17/09|Día de Melilla",
	"ML|20/03/2026|Fiesta del Fin del Ramadán (Eid Fitr)",
	"ML|02/04/2026|Jueves Santo",
	"ML|27/05/2026|Fiesta del Sacrificio (Eid al-Adha)",
	"ML|07/12/2026|Lunes siguiente a la Constitución",
	"ML|10/03/2027|Fiesta del Fin del Ramadán (Eid Fitr)",
	"ML|25/03/2027|Jueves Santo",
	"ML|17/05/2027|Fiesta del Sacrificio (Eid al-Adha)",
	"L:ALBINYANA|~16/07|Mare de Déu del Carme (fiesta local)",
	"L:ALBINYANA|~24/08|Sant Bartomeu (fiesta local)",
	"L:ALBINYANA|14/07/2023|Mare de Déu del Carme (fiesta local)",
	"L:ALBINYANA|24/08/2023|Sant Bartomeu (fiesta local)",
	"L:ALBINYANA|16/07/2024|Mare de Déu del Carme (fiesta local)",
	"L:ALBINYANA|23/08/2024|Sant Bartomeu (fiesta local)",
	"L:ALBINYANA|16/07/2025|Mare de Déu del Carme (fiesta local)",
	"L:ALBINYANA|25/08/2025|Sant Bartomeu (fiesta local)",
	"L:ALBINYANA|16/07/2026|Mare de Déu del Carme (fiesta local)",
	"L:ALBINYANA|24/08/2026|Sant Bartomeu (fiesta local)",
};
#define N_REGLAS ((int)(sizeof reglas / sizeof reglas[0]))

static int comunidad = 9, municipio = 1;
static char *propios;

#define MAX_ANO 64
typedef struct {
	int ano, n;
	int dia[MAX_ANO];
	int clase[MAX_ANO];
	const char *nombre[MAX_ANO];
} Ano;
static Ano hechos[3];
static int turno;

static void olvida(void)
{
	hechos[0].ano = hechos[1].ano = hechos[2].ano = 0;
}

void festivos_elige(int c, int mu)
{
	if (c >= 0 && c < 20)
		comunidad = c;
	if (mu >= 0 && mu < 2)
		municipio = mu;
	olvida();
}

void festivos_cual(int *c, int *mu)
{
	*c = comunidad;
	*mu = municipio;
}

void festivos_propios(const char *t)
{
	free(propios);
	propios = t ? strdup(t) : NULL;
	olvida();
}

static int numero_en(const char **p)
{
	int n = 0;

	while (**p >= '0' && **p <= '9')
		n = n * 10 + *(*p)++ - '0';
	return n;
}

/* una regla para el año a: su día; 0 si no cae ese año */
static int dia_de_regla(const char *r, int a, int *n, int *quita)
{
	int d, m;

	*quita = 0;
	if (*r == '-' && r[1] != '-') {
		*quita = 1;
		r++;
	}
	if (*r == 'P' || *r == 'p') {
		int menos, k;

		r++;
		menos = *r == '-';
		if (*r == '-' || *r == '+')
			r++;
		k = numero_en(&r);
		*n = dia_de_pascua(a) + (menos ? -k : k);
		return 1;
	}
	if (*r < '0' || *r > '9')
		return 0;
	d = numero_en(&r);
	if (*r++ != '/')
		return 0;
	m = numero_en(&r);
	if (m < 1 || m > 12 || d < 1 || d > dias_del_mes(m, a))
		return 0;
	if (*r == '/') {
		r++;
		if (numero_en(&r) != a)
			return 0;
	}
	*n = numero_de_dia(d, m, a);
	return 1;
}

static void apunta(Ano *h, int n, int clase, const char *nombre, int quita)
{
	int i;

	for (i = 0; i < h->n; i++)
		if (h->dia[i] == n) {
			if (quita) {
				memmove(&h->dia[i], &h->dia[i + 1], (size_t)(h->n - i - 1) * sizeof h->dia[0]);
				memmove(&h->clase[i], &h->clase[i + 1], (size_t)(h->n - i - 1) * sizeof h->clase[0]);
				memmove(&h->nombre[i], &h->nombre[i + 1], (size_t)(h->n - i - 1) * sizeof h->nombre[0]);
				h->n--;
			}
			return;		/* (manda el primero) */
		}
	if (quita || h->n >= MAX_ANO)
		return;
	h->dia[h->n] = n;
	h->clase[h->n] = clase;
	h->nombre[h->n] = nombre;
	h->n++;
}

/* ¿tiene ese ámbito su lista del año a («ÁMBITO|dd/mm/aaaa|...»)? */
static int tiene_lista(const char *amb, int a)
{
	int i;
	size_t n = strlen(amb);
	char t[8];

	snprintf(t, sizeof t, "%04d", a);
	for (i = 0; i < N_REGLAS; i++) {
		const char *p = reglas[i], *q;

		if (strncmp(p, amb, n) || p[n] != '|' || p[n + 1] == '~')
			continue;
		p += n + 1;
		q = strchr(p, '|');
		if (q && q - p == 10 && p[5] == '/' && !memcmp(p + 6, t, 4))
			return 1;
	}
	return 0;
}

static void mira_linea(Ano *h, const char *l, int propio)
{
	char amb[16];
	const char *p = l, *regla, *nombre;
	int clase = F_LOCAL, n, quita, k = 0;

	if (*p == ';' || *p == '#')
		return;
	amb[0] = 0;
	if (!propio) {
		while (*p && *p != '|' && k < 15)
			amb[k++] = *p++;
		amb[k] = 0;
		if (*p++ != '|')
			return;
		if (!strcmp(amb, "ES"))
			clase = F_NACIONAL;
		else if (!strncmp(amb, "L:", 2)) {
			if (strcasecmp(amb + 2, CODIGOS_MUNI[municipio]))
				return;
			clase = F_LOCAL;
		} else {
			if (strcmp(amb, CODIGOS[comunidad]))
				return;
			clase = F_COMUNIDAD;
		}
	}
	if (*p == '~') {
		if (!propio && tiene_lista(amb, h->ano))
			return;
		p++;
	}
	regla = p;
	while (*p && *p != '|' && *p != '\n')
		p++;
	if (*p != '|')
		return;
	nombre = p + 1;
	if (!dia_de_regla(regla, h->ano, &n, &quita))
		return;
	apunta(h, n, clase, nombre, quita);
}

static Ano *del_ano(int a)
{
	int i;
	Ano *h;
	const char *p;

	for (i = 0; i < 3; i++)
		if (hechos[i].ano == a)
			return &hechos[i];
	h = &hechos[turno];
	turno = (turno + 1) % 3;
	h->ano = a;
	h->n = 0;
	for (i = 0; i < N_REGLAS; i++)
		mira_linea(h, reglas[i], 0);
	for (p = propios; p && *p;) {
		mira_linea(h, p, 1);
		while (*p && *p != '\n')
			p++;
		if (*p)
			p++;
	}
	return h;
}

const char *festivo(int n, int *clase)
{
	static char nom[4][96];
	static int k;
	int d, m, a, i;
	Ano *h;

	de_numero(n, &d, &m, &a);
	h = del_ano(a);
	for (i = 0; i < h->n; i++)
		if (h->dia[i] == n) {
			const char *p = h->nombre[i];
			size_t j = 0;
			char *t = nom[k = (k + 1) & 3];

			while (p[j] && p[j] != '\r' && p[j] != '\n' && j + 1 < sizeof nom[0]) {
				t[j] = p[j];
				j++;
			}
			t[j] = 0;
			if (!j)
				snprintf(t, sizeof nom[0], "Festivo local");
			if (clase)
				*clase = h->clase[i];
			return t;
		}
	if (clase)
		*clase = 0;
	return NULL;
}
