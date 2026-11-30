/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/festivos.c - el calendario y los festivos
 * (festivos.h). La tabla es la de festivos.cas de Hispa-Pentium (sus
 * fuentes, en docs/PENTIUM.md, «Los festivos»): las listas del BOE de 2026
 * y 2027 y las de cada comunidad, y las reglas de siempre para los demás
 * años. */
#include <string.h>
#include <stdio.h>
#include "festivos.h"

const char *const DIAS[7] = { "lunes", "martes", "miércoles", "jueves", "viernes", "sábado", "domingo" };
const char *const MESES[12] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };
const char *const COMUNIDADES[] = {
	"Solo los nacionales", "Andalucía", "Aragón", "Asturias", "Illes Balears", "Canarias", "Cantabria", "Castilla-La Mancha",
	"Castilla y León", "Cataluña", "Comunitat Valenciana", "Extremadura", "Galicia", "Comunidad de Madrid", "Región de Murcia",
	"Navarra", "País Vasco", "La Rioja", "Ceuta", "Melilla"
};
static const char *const CODIGOS[] = { "ES", "AN", "AR", "AS", "IB", "CN", "CB", "CM", "CL", "CT", "VC", "EX", "GA", "MD", "MC", "NC", "PV", "RI", "CE", "ML" };
const int N_COMUNIDADES = 20;
const char *const MUNICIPIOS[] = { "Ninguno", "Albinyana (Baix Penedès)" };
static const char *const CODIGOS_MUNI[] = { "-", "ALBINYANA" };
const int N_MUNICIPIOS = 2;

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
};
#define N_REGLAS ((int)(sizeof reglas / sizeof reglas[0]))

static int comunidad = 9, municipio = 1;	/* de serie: Cataluña y Albinyana (como la de Pentium) */
static char propios[8192];

/* ---- las fechas ---- */
int bisiesto(int a)
{
	return (a % 4 == 0 && a % 100 != 0) || a % 400 == 0;
}

int dias_del_mes(int m, int a)
{
	if (m == 2)
		return bisiesto(a) ? 29 : 28;
	return m == 4 || m == 6 || m == 9 || m == 11 ? 30 : 31;
}

/* los días desde el 1-1-1970 (la cuenta de H. Hinnant) */
long numero_de_dia(int d, int m, int a)
{
	long y = a - (m <= 2), era = (y >= 0 ? y : y - 399) / 400;
	long yoe = y - era * 400, mm = m > 2 ? m - 3 : m + 9;
	long doy = (153 * mm + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;

	return era * 146097 + doe - 719468;
}

void de_numero(long n, int *d, int *m, int *a)
{
	long z = n + 719468, era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
	long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, y = yoe + era * 400;
	long doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;

	*d = (int)(doy - (153 * mp + 2) / 5 + 1);
	*m = (int)(mp < 10 ? mp + 3 : mp - 9);
	*a = (int)(y + (*m <= 2));
}

int dia_semana(int d, int m, int a)
{
	long n = numero_de_dia(d, m, a) + 3;

	return (int)(((n % 7) + 7) % 7);
}

void pascua(int a, int *d, int *m)
{
	int aa = a % 19, b = a / 100, c = a % 100, dd = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
	int h = (19 * aa + b - dd - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7;
	int x = (aa + 11 * h + 22 * l) / 451;

	*m = (h + l - 7 * x + 114) / 31;
	*d = (h + l - 7 * x + 114) % 31 + 1;
}

void fecha_larga(int d, int m, int a, char *t, int cabe)
{
	char ds[16];

	snprintf(ds, sizeof ds, "%s", DIAS[dia_semana(d, m, a)]);
	ds[0] = (char)(ds[0] - 32);
	snprintf(t, (size_t)cabe, "%s, %d de %s de %d", ds, d, MESES[m - 1], a);
}

int semana_iso(int d, int m, int a)
{
	long n = numero_de_dia(d, m, a);
	int ds = dia_semana(d, m, a), dj, mj, aj;
	long jueves = n - ds + 3, primero;

	de_numero(jueves, &dj, &mj, &aj);
	primero = numero_de_dia(1, 1, aj);
	return (int)((jueves - primero) / 7 + 1);
}

/* ---- los festivos ---- */
void festivos_elige(int c, int mu)
{
	if (c >= 0 && c < N_COMUNIDADES)
		comunidad = c;
	if (mu >= 0 && mu < N_MUNICIPIOS)
		municipio = mu;
}

int festivos_comunidad(void)
{
	return comunidad;
}

int festivos_municipio(void)
{
	return municipio;
}

void festivos_propios(const char *t)
{
	snprintf(propios, sizeof propios, "%s", t ? t : "");
}

static int num(const char **p)
{
	int n = 0;

	while (**p >= '0' && **p <= '9')
		n = n * 10 + *(*p)++ - '0';
	return n;
}

/* una regla para el año a: el número de día (1 si cae ese año) */
static int dia_de_regla(const char *r, int a, long *n, int *quita)
{
	int d, m;

	*quita = 0;
	if (r[0] == '-' && r[1] != '-') {
		*quita = 1;
		r++;
	}
	if (*r == 'P' || *r == 'p') {
		int menos, k, pd, pm;

		r++;
		menos = *r == '-';
		if (*r == '-' || *r == '+')
			r++;
		k = num(&r);
		pascua(a, &pd, &pm);
		*n = numero_de_dia(pd, pm, a) + (menos ? -k : k);
		return 1;
	}
	if (*r < '0' || *r > '9')
		return 0;
	d = num(&r);
	if (*r++ != '/')
		return 0;
	m = num(&r);
	if (m < 1 || m > 12 || d < 1 || d > dias_del_mes(m, a))
		return 0;
	if (*r == '/') {
		r++;
		if (num(&r) != a)
			return 0;
	}
	*n = numero_de_dia(d, m, a);
	return 1;
}

/* ¿tiene ese ámbito su lista del año a? */
static int tiene_lista(const char *amb, int a)
{
	int i;
	char an[8];
	size_t k = strlen(amb);

	snprintf(an, sizeof an, "%04d", a);
	for (i = 0; i < N_REGLAS; i++) {
		const char *p = reglas[i];

		if (!strncmp(p, amb, k) && p[k] == '|' && p[k + 1] != '~') {
			const char *r = p + k + 1, *e = strchr(r, '|');

			if (e && e - r == 10 && r[5] == '/' && !strncmp(r + 6, an, 4))
				return 1;
		}
	}
	return 0;
}

/* lo de un año: los días y sus nombres (lo primero que se apunta, manda) */
#define MAX_ANO 64
typedef struct {
	int ano, n;
	long dia[MAX_ANO];
	int clase[MAX_ANO];
	char nombre[MAX_ANO][80];
	int comunidad, municipio;
	unsigned firma;
} ano_hecho;
static ano_hecho hechos[3];
static int turno;

static void apunta(ano_hecho *h, long n, int clase, const char *nombre, int quita)
{
	int i;

	for (i = 0; i < h->n; i++)
		if (h->dia[i] == n) {
			if (quita) {
				memmove(&h->dia[i], &h->dia[i + 1], (size_t)(h->n - i - 1) * sizeof h->dia[0]);
				memmove(&h->clase[i], &h->clase[i + 1], (size_t)(h->n - i - 1) * sizeof h->clase[0]);
				memmove(h->nombre[i], h->nombre[i + 1], (size_t)(h->n - i - 1) * sizeof h->nombre[0]);
				h->n--;
			}
			return;
		}
	if (quita || h->n >= MAX_ANO)
		return;
	h->dia[h->n] = n;
	h->clase[h->n] = clase;
	{
		size_t k = strcspn(nombre, "\r\n");

		if (k >= sizeof h->nombre[0])
			k = sizeof h->nombre[0] - 1;
		memcpy(h->nombre[h->n], nombre, k);
		h->nombre[h->n][k] = 0;
		if (!k)
			snprintf(h->nombre[h->n], sizeof h->nombre[0], "Festivo local");
	}
	h->n++;
}

static void mira_linea(ano_hecho *h, const char *l, int propio)
{
	char amb[24];
	const char *p = l, *regla;
	int clase = F_LOCAL, quita;
	long n;

	if (*p == ';' || *p == '#')
		return;
	amb[0] = 0;
	if (!propio) {
		size_t k = strcspn(p, "|");

		if (!p[k] || k >= sizeof amb)
			return;
		memcpy(amb, p, k);
		amb[k] = 0;
		p += k + 1;
		if (!strcmp(amb, "ES"))
			clase = F_NACIONAL;
		else if (!strncmp(amb, "L:", 2)) {
			if (strcmp(amb + 2, CODIGOS_MUNI[municipio]))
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
	if (!dia_de_regla(regla, h->ano, &n, &quita))
		return;
	apunta(h, n, clase, p + 1, quita);
}

static unsigned firma_propios(void)
{
	unsigned h = 2166136261u;
	const char *p;

	for (p = propios; *p; p++)
		h = (h ^ (unsigned char)*p) * 16777619u;
	return h;
}

static ano_hecho *del_ano(int a)
{
	int i;
	unsigned f = firma_propios();
	ano_hecho *h;
	const char *p;

	for (i = 0; i < 3; i++)
		if (hechos[i].ano == a && hechos[i].comunidad == comunidad && hechos[i].municipio == municipio && hechos[i].firma == f)
			return &hechos[i];
	h = &hechos[turno];
	turno = (turno + 1) % 3;
	memset(h, 0, sizeof *h);
	h->ano = a;
	h->comunidad = comunidad;
	h->municipio = municipio;
	h->firma = f;
	for (i = 0; i < N_REGLAS; i++)
		mira_linea(h, reglas[i], 0);
	for (p = propios; *p;) {
		mira_linea(h, p, 1);
		p += strcspn(p, "\n");
		if (*p == '\n')
			p++;
	}
	return h;
}

int festivo(int d, int m, int a, char *nombre, int cabe)
{
	ano_hecho *h = del_ano(a);
	long n = numero_de_dia(d, m, a);
	int i;

	for (i = 0; i < h->n; i++)
		if (h->dia[i] == n) {
			if (nombre)
				snprintf(nombre, (size_t)cabe, "%s", h->nombre[i]);
			return h->clase[i];
		}
	if (nombre && cabe)
		nombre[0] = 0;
	return F_NINGUNO;
}
