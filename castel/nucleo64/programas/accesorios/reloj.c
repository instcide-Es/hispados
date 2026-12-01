/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/reloj.c - RELOJ, el Reloj de Hispa-64
 * (docs/64/HISPA-64.md, «Los accesorios de Hispa-64»): el de Hispa-Pentium
 * (ureloj.cas) hecho otra vez en C con la cara de hoy, y con más:
 *
 *   Reloj         la hora en grande (con agujas y en cifras), la fecha larga,
 *                 la semana, el festivo de hoy o el próximo, la alarma que
 *                 viene
 *   Calendario    el mes con la semana del año, los festivos de España (los
 *                 nacionales, los de la comunidad y los locales: con su letra
 *                 N, C o L en el día, no solo el color) y su lista; la
 *                 comunidad y el municipio se eligen; los propios, en
 *                 festivos.txt de la carpeta del Reloj
 *   Alarmas       las que se quieran, con su nombre, a una hora y unos días (o
 *                 una vez); suenan aunque el Reloj esté cerrado: las vigila
 *                 «RELOJ --vigia», un programa pequeño sin ventana que se
 *                 queda mientras haya alarmas encendidas y avisa con una
 *                 notificación (oficina/comun/avisa.c: [0.14] el globo
 *                 del escritorio, «Parar» o «Posponer 10 min»)
 *   Cronómetro    con vueltas (cada una y su diferencia), que se copian
 *   Cuenta atrás  con lo de siempre a un clic (1, 3, 5, 10, 15, 30 min y 1 h)
 *                 y el anillo que se vacía; avisa al acabar (también si se ha
 *                 cerrado el Reloj: la sigue el vigía)
 *   Mundo         la hora de otras ciudades (zonas.c: su horario de verano),
 *                 con la diferencia, si allí es hoy, mañana o ayer, y si es de
 *                 día o de noche (con su dibujo y su palabra)
 *
 *   RELOJ [--calendario | --alarmas | --cronometro | --cuenta | --mundo]
 *   RELOJ --vigia                 el vigía (lo arranca el Reloj solo)
 *   RELOJ --festivos AÑO [COMUNIDAD]   (sin ventana) los festivos de ese año
 *   RELOJ --mundo-ahora            (sin ventana) la hora de las ciudades
 * Los ajustes (la comunidad, el municipio, las ciudades), las alarmas y los
 * festivos propios, en $HOME/.config/reloj/.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include "ap.h"
#include "avisa.h"
#include "festivos.h"
#include "zonas.h"

const char ofi_programa[] = "RELOJ";

enum { P_RELOJ, P_CALENDARIO, P_ALARMAS, P_CRONO, P_CUENTA, P_MUNDO, P_N };

/* ---- las alarmas ---- */
#define MAX_AL 32
typedef struct {
	int h, m;
	int dias;		/* bit 0 lunes ... bit 6 domingo; 0: una vez */
	int activa;
	char nombre[80];
} alarma;
static alarma al[MAX_AL];
static int n_al;

static void lee_alarmas(void)
{
	char *t = ap_lee("alarmas.txt"), *p;

	n_al = 0;
	if (!t)
		return;
	for (p = t; *p && n_al < MAX_AL;) {
		char *e = strchr(p, '\n');
		alarma *a = &al[n_al];
		int h, m, act, k;
		char d[16];

		if (e)
			*e = 0;
		if (sscanf(p, "%d:%d|%7[01]|%d|%n", &h, &m, d, &act, &k) == 4 && h >= 0 && h < 24 && m >= 0 && m < 60) {
			int i;

			a->h = h;
			a->m = m;
			a->dias = 0;
			for (i = 0; i < 7 && d[i]; i++)
				if (d[i] == '1')
					a->dias |= 1 << i;
			a->activa = act != 0;
			copia(a->nombre, p + k, sizeof a->nombre);
			n_al++;
		}
		p = e ? e + 1 : p + largo(p);
	}
	so_suelta(t);
}

static void guarda_alarmas(void)
{
	bufer b = { 0 };
	int i, k;

	for (i = 0; i < n_al; i++) {
		char d[8];

		for (k = 0; k < 7; k++)
			d[k] = (al[i].dias >> k & 1) ? '1' : '0';
		d[7] = 0;
		buf_fmt(&b, "%02d:%02d|%s|%d|%s\n", al[i].h, al[i].m, d, al[i].activa, al[i].nombre);
	}
	ap_guarda("alarmas.txt", b.d ? (char *)b.d : "", b.n);
	buf_suelta(&b);
}

/* los días, en palabras («lun. a vie.», «todos los días», «una vez») */
static void dias_texto(int dias, char *t, u32 cabe)
{
	static const char *const c[7] = { "lun.", "mar.", "mié.", "jue.", "vie.", "sáb.", "dom." };
	int k;

	t[0] = 0;
	if (!dias) {
		copia(t, "Una vez", cabe);
		return;
	}
	if (dias == 0x7F) {
		copia(t, "Todos los días", cabe);
		return;
	}
	if (dias == 0x1F) {
		copia(t, "De lunes a viernes", cabe);
		return;
	}
	if (dias == 0x60) {
		copia(t, "Fines de semana", cabe);
		return;
	}
	for (k = 0; k < 7; k++)
		if (dias >> k & 1) {
			if (t[0])
				anade(t, ", ", cabe);
			anade(t, c[k], cabe);
		}
}

/* el instante (UTC) de la hora local d/m/a h:mi (con el horario de verano de TZ) */
static i64 local_a_utc(int d, int m, int a, int h, int mi)
{
	struct tm x;

	memset(&x, 0, sizeof x);
	x.tm_mday = d;
	x.tm_mon = m - 1;
	x.tm_year = a - 1900;
	x.tm_hour = h;
	x.tm_min = mi;
	x.tm_isdst = -1;
	return (i64)mktime(&x);
}

/* la próxima vez que suena la alarma, después de «desde» (0 si no está encendida) */
static i64 proxima(const alarma *a, i64 desde)
{
	struct tm l;
	long n;
	int k;

	if (!a->activa)
		return 0;
	ap_local(desde, &l);
	n = numero_de_dia(l.tm_mday, l.tm_mon + 1, l.tm_year + 1900);
	for (k = 0; k <= 8; k++) {
		int d, m, y;
		i64 t;

		de_numero(n + k, &d, &m, &y);
		if (a->dias && !(a->dias >> dia_semana(d, m, y) & 1))
			continue;
		t = local_a_utc(d, m, y, a->h, a->m);
		if (t > desde)
			return t;
	}
	return 0;
}

static int proxima_alarma(i64 ahora, i64 *t)
{
	int i, mejor = -1;

	*t = 0;
	for (i = 0; i < n_al; i++) {
		i64 p = proxima(&al[i], ahora);

		if (p && (!*t || p < *t)) {
			*t = p;
			mejor = i;
		}
	}
	return mejor;
}

/* «dentro de 7 h 12 min» */
static void falta_texto(i64 s, char *t, u32 cabe)
{
	if (s < 60)
		copia(t, "dentro de menos de un minuto", cabe);
	else if (s < 3600)
		fmt(t, cabe, "dentro de %d min", (int)(s / 60));
	else if (s < 86400)
		fmt(t, cabe, "dentro de %d h %d min", (int)(s / 3600), (int)(s % 3600 / 60));
	else
		fmt(t, cabe, "dentro de %d días y %d h", (int)(s / 86400), (int)(s % 86400 / 3600));
}

/* ---- los ajustes ---- */
#define MAX_MUNDO 12
static int mundo[MAX_MUNDO], n_mundo;

static void lee_ajustes(void)
{
	char *t = ap_lee("ajustes.txt"), v[600];
	int c = 9, m = 1;

	n_mundo = 0;
	if (t) {
		if (ap_valor(t, "comunidad", v, sizeof v))
			c = atoi(v);
		if (ap_valor(t, "municipio", v, sizeof v))
			m = atoi(v);
		if (ap_valor(t, "mundo", v, sizeof v)) {
			char *p, *sv = NULL;

			for (p = strtok_r(v, ",", &sv); p && n_mundo < MAX_MUNDO; p = strtok_r(NULL, ",", &sv)) {
				int z = zona_de(p);

				if (z >= 0)
					mundo[n_mundo++] = z;
			}
		} else {
			static const char *const serie[] = { "Londres", "Nueva York", "Buenos Aires", "Ciudad de México", "Tokio" };
			int i;

			for (i = 0; i < 5; i++)
				mundo[n_mundo++] = zona_de(serie[i]);
		}
		so_suelta(t);
	} else {
		static const char *const serie[] = { "Londres", "Nueva York", "Buenos Aires", "Ciudad de México", "Tokio" };
		int i;

		for (i = 0; i < 5; i++)
			mundo[n_mundo++] = zona_de(serie[i]);
	}
	festivos_elige(c, m);
	t = ap_lee("festivos.txt");
	festivos_propios(t ? t : "");
	if (t)
		so_suelta(t);
}

static void guarda_ajustes(void)
{
	bufer b = { 0 };
	int i;

	buf_fmt(&b, "comunidad=%d\nmunicipio=%d\nmundo=", festivos_comunidad(), festivos_municipio());
	for (i = 0; i < n_mundo; i++)
		buf_fmt(&b, "%s%s", i ? "," : "", zonas[mundo[i]].ciudad);
	buf_txt(&b, "\n");
	ap_guarda("ajustes.txt", (char *)b.d, b.n);
	buf_suelta(&b);
}

/* ---- la cuenta atrás que sigue el vigía (cuenta.txt: «fin=SEGUNDOS») ---- */
static i64 cuenta_del_vigia(void)
{
	char *t = ap_lee("cuenta.txt"), v[40];
	i64 r = 0;

	if (t) {
		if (ap_valor(t, "fin", v, sizeof v))
			r = atoll(v);
		so_suelta(t);
	}
	return r;
}

static void quita_cuenta(void)
{
	char r[600];

	fmt(r, sizeof r, "%s/cuenta.txt", ap_carpeta());
	unlink(r);
}

/* [0.14] la notificación del Reloj, con las de todo el sistema
 * (oficina/comun/avisa.c, el globo de VENTANAS): fija (no se va sola y sale
 * también con «No molestar»), con el sonido que insiste cada 5 s y, con un
 * clic en ella, el Reloj. Con «segundos» (el vigía), espera el botón hasta
 * entonces: 0 el primero, 1 el segundo, -1 cerrada sin elegir, -2 sin
 * respuesta o sin escritorio. Sin «segundos» (la ventana), no espera: -2 */
static int aviso_reloj(const char *tit, const char *txt, const char *b1, const char *b2, int segundos)
{
	avisa_dato d;
	int fd, r;

	memset(&d, 0, sizeof d);
	d.programa = "Reloj";
	d.icono = AV_RELOJ;
	d.titulo = tit;
	d.texto = txt;
	d.boton[0] = b1;
	d.boton[1] = b2;
	d.orden[2] = "/RELOJ";
	d.fijo = 1;
	d.insiste = 1;
	fd = avisa_envia(&d, segundos > 0);
	if (fd < 0) {
		dice("aviso: «%s»: sin escritorio", tit);
		return -2;
	}
	if (segundos <= 0)
		return -2;
	r = avisa_respuesta(fd, segundos * 1000);
	if (r == -1)
		close(fd);
	dice("aviso: «%s»: %s", tit, r == 1 ? b1 : r == 2 && b2 ? b2 : r == 0 ? "cerrada sin elegir" : "sin respuesta");
	return r == 1 ? 0 : r == 2 ? 1 : r == 0 ? -1 : -2;
}

/* ---- el vigía (RELOJ --vigia): sin ventana hasta que hay que avisar ---- */
static int vive(int pid)
{
	return pid > 1 && kill(pid, 0) == 0;
}

static int vigia(void)
{
	char r[600], t[32];
	char *pid_t_;
	i64 revisado, pos_t = 0;
	char pos_nombre[80] = "";
	int prueba = getenv("RELOJ_VIGIA_PRUEBA") != NULL, avisos = 0;

	A.prog = "reloj";
	ap_reloj_inicia();
	letras_inicia();
	hoy_inicia("reloj");
	if (!ui_hoy())
		ui_tema_pon(TEMA_HOY_CLARO);
	pid_t_ = ap_lee("vigia.pid");
	if (pid_t_) {
		int p = atoi(pid_t_);

		so_suelta(pid_t_);
		if (p != getpid() && vive(p)) {
			dice("reloj: vigía: ya hay uno (proceso %d)", p);
			return 0;
		}
	}
	fmt(t, sizeof t, "%d\n", (int)getpid());
	ap_guarda("vigia.pid", t, largo(t));
	revisado = ap_ahora();
	dice("reloj: vigía en marcha (proceso %d)", (int)getpid());
	for (;;) {
		i64 ahora = ap_ahora(), siguiente = 0, ta = 0, tc;
		int cual;

		lee_alarmas();
		cual = proxima_alarma(revisado, &ta);
		tc = cuenta_del_vigia();
		if (ta)
			siguiente = ta;
		if (tc && (!siguiente || tc < siguiente))
			siguiente = tc;
		if (pos_t && (!siguiente || pos_t < siguiente))
			siguiente = pos_t;
		if (!siguiente) {
			dice("reloj: vigía: no hay alarmas encendidas; fuera");
			break;
		}
		if (siguiente > ahora) {
			i64 espera = siguiente - ahora;

			if (prueba) {
				/* (las pruebas: el reloj salta hasta la siguiente) */
				ap_adelanta(espera);
				continue;
			}
			if (espera > 20)
				espera = 20;	/* (otra mirada a las alarmas: pueden haber cambiado) */
			sleep((unsigned)espera);
			continue;
		}
		/* ¡ahora! */
		{
			struct tm l;
			char txt[300], tit[120];
			int r;

			ap_local(siguiente, &l);
			if (pos_t && siguiente == pos_t) {
				copia(tit, pos_nombre, sizeof tit);
				pos_t = 0;
			} else if (tc && siguiente == tc) {
				copia(tit, "Se acabó la cuenta atrás", sizeof tit);
				quita_cuenta();
			} else
				fmt(tit, sizeof tit, "Alarma: %s", al[cual].nombre[0] ? al[cual].nombre : "sin nombre");
			fmt(txt, sizeof txt, "Son las %02d:%02d del %s, %d de %s.", l.tm_hour, l.tm_min, DIAS[(l.tm_wday + 6) % 7], l.tm_mday, MESES[l.tm_mon]);
			dice("reloj: vigía: suena «%s» (%02d:%02d)", tit, l.tm_hour, l.tm_min);
			r = aviso_reloj(tit, txt, "Parar", "Posponer 10 min", 600);
			if (r == 1) {
				pos_t = ap_ahora() + 600;
				copia(pos_nombre, tit, sizeof pos_nombre);
				dice("reloj: vigía: pospuesta 10 min");
			}
			/* las de una vez, apagadas */
			if (!empieza(tit, "Se acabó") && cual >= 0 && ta == siguiente && !al[cual].dias) {
				al[cual].activa = 0;
				guarda_alarmas();
			}
			revisado = siguiente;
			if (prueba && ++avisos > 8)
				break;
		}
	}
	fmt(r, sizeof r, "%s/vigia.pid", ap_carpeta());
	unlink(r);
	return 0;
}

/* que haya un vigía si hay algo que vigilar */
static void asegura_vigia(void)
{
	char *p = ap_lee("vigia.pid");
	i64 t;
	int pid = 0;

	if (p) {
		pid = atoi(p);
		so_suelta(p);
	}
	if (vive(pid))
		return;
	if (proxima_alarma(ap_ahora(), &t) < 0 && !cuenta_del_vigia())
		return;
	so_lanza("RELOJ", "--vigia");
	dice("reloj: arranca el vigía de las alarmas");
}

/* ---- el estado de la ventana ---- */
static int pest;
static int cal_mes, cal_ano;			/* el mes del calendario */
static int crono_va;
static u64 crono_ini, crono_acum;		/* milésimas */
#define MAX_VUELTAS 99
static u64 vueltas[MAX_VUELTAS];
static int n_vueltas;
static int cuenta_va, cuenta_total = 300;	/* segundos */
static u64 cuenta_fin_ms, cuenta_queda_ms = 300000;
static int encima = -1, pulsado = -1;
/* las zonas que se pulsan: id y rectángulo */
#define MAX_ZONAS 128
static struct { int id, x, y, an, al; } zn[MAX_ZONAS];
static int n_zn;
static int y_cont, al_cont;			/* lo de dentro (debajo de la cinta, encima de la barra) */

enum {
	Z_MES_ANT = 1, Z_MES_SIG, Z_HOY, Z_COMUNIDAD, Z_MUNICIPIO, Z_AL_NUEVA, Z_CRONO_VA, Z_CRONO_VUELTA, Z_CRONO_CERO,
	Z_CRONO_COPIA, Z_CUENTA_VA, Z_CUENTA_CERO, Z_CUENTA_MAS, Z_CUENTA_MENOS, Z_MUNDO_NUEVA,
	Z_AL_FILA = 100, Z_AL_INTERR = 200, Z_AL_QUITA = 300, Z_CUENTA_PRESET = 400, Z_MUNDO_QUITA = 500, Z_DIA = 1000
};

static void marca(int id, int x, int y, int an, int al_)
{
	if (n_zn < MAX_ZONAS) {
		zn[n_zn].id = id;
		zn[n_zn].x = x;
		zn[n_zn].y = y;
		zn[n_zn].an = an;
		zn[n_zn].al = al_;
		n_zn++;
	}
}

static int zona_en(int x, int y)
{
	int i;

	for (i = n_zn - 1; i >= 0; i--)
		if (ap_en(x, y, zn[i].x, zn[i].y, zn[i].an, zn[i].al))
			return zn[i].id;
	return -1;
}

static void boton(int id, int x, int y, int an, int al_, const char *t, int estilo, int activo)
{
	ap_boton(&A.l, x, y, an, al_, t, estilo, encima == id, pulsado == id, 0, activo);
	marca(id, x, y, an, al_);
}

static int boton_ancho(const char *t)
{
	return lz_ui_ancho_negrita(t) + ui_esc(36);
}

/* ---- dibujos ---- */
static void sol(lienzo *l, int cx, int cy, int r, u32 c)
{
	int k;

	lz_circulo(l, cx * 16, cy * 16, r * 9, c);
	for (k = 0; k < 8; k++) {
		static const int dx[8] = { 16, 11, 0, -11, -16, -11, 0, 11 }, dy[8] = { 0, 11, 16, 11, 0, -11, -16, -11 };

		lz_linea(l, cx * 16 + dx[k] * r * 12 / 16, cy * 16 + dy[k] * r * 12 / 16, cx * 16 + dx[k] * r, cy * 16 + dy[k] * r, 28, c);
	}
}

static void luna(lienzo *l, int cx, int cy, int r, u32 c, u32 fondo)
{
	lz_circulo(l, cx * 16, cy * 16, r * 16, c);
	lz_circulo(l, (cx + r / 2) * 16, (cy - r / 3) * 16, r * 14, fondo);
}

static void esfera(lienzo *l, int cx, int cy, int r, int h, int m, int s)
{
	int k;
	double a;

	lz_circulo(l, cx * 16, cy * 16, r * 16, UI_RAYA_FUERTE);
	lz_circulo(l, cx * 16, cy * 16, r * 16 - 32, ui_t->campo);
	for (k = 0; k < 60; k++) {
		int largo_ = k % 5 ? r / 14 : r / 6, g = k % 5 ? 16 : 40;
		double an = k * 3.14159265358979 / 30;
		int x0 = (int)(cx * 16 + sin(an) * (r - 6) * 16), y0 = (int)(cy * 16 - cos(an) * (r - 6) * 16);
		int x1 = (int)(cx * 16 + sin(an) * (r - 6 - largo_) * 16), y1 = (int)(cy * 16 - cos(an) * (r - 6 - largo_) * 16);

		lz_linea(l, x0, y0, x1, y1, g, k % 5 ? UI_TINTA_GRIS : UI_TINTA);
	}
	/* las agujas: la hora gruesa y corta, los minutos largos, los segundos finos (y del acento) */
	a = ((h % 12) + m / 60.0) * 3.14159265358979 / 6;
	lz_linea(l, cx * 16, cy * 16, (int)(cx * 16 + sin(a) * r * 0.5 * 16), (int)(cy * 16 - cos(a) * r * 0.5 * 16), ui_esc(6) * 16 / 2 + 24, UI_TINTA);
	a = (m + s / 60.0) * 3.14159265358979 / 30;
	lz_linea(l, cx * 16, cy * 16, (int)(cx * 16 + sin(a) * r * 0.78 * 16), (int)(cy * 16 - cos(a) * r * 0.78 * 16), ui_esc(4) * 16 / 2 + 16, UI_TINTA);
	a = s * 3.14159265358979 / 30;
	lz_linea(l, cx * 16, cy * 16, (int)(cx * 16 + sin(a) * r * 0.85 * 16), (int)(cy * 16 - cos(a) * r * 0.85 * 16), 20, UI_ACENTO);
	lz_circulo(l, cx * 16, cy * 16, ui_esc(5) * 16, UI_TINTA);
	lz_circulo(l, cx * 16, cy * 16, ui_esc(2) * 16, UI_ACENTO);
}

/* el anillo de la cuenta atrás: lo que queda, grueso; lo pasado, fino */
static void anillo(lienzo *l, int cx, int cy, int r, int milesimas_de_1)
{
	int k, n = 120, g = ui_esc(10);

	for (k = 0; k < n; k++) {
		double a0 = k * 2 * 3.14159265358979 / n, a1 = (k + 1) * 2 * 3.14159265358979 / n;
		int lleno = k * 1000 / n < milesimas_de_1;

		lz_linea(l, (int)(cx * 16 + sin(a0) * r * 16), (int)(cy * 16 - cos(a0) * r * 16),
			 (int)(cx * 16 + sin(a1) * r * 16), (int)(cy * 16 - cos(a1) * r * 16),
			 lleno ? g * 16 : 3 * 16, lleno ? UI_ACENTO : UI_RAYA_FUERTE);
	}
}

/* ---- las pestañas ---- */
static void titulo_seccion(int x, int y, const char *t)
{
	lz_ui_negrita(&A.l, x, y + lz_ui_base(), t, UI_TINTA);
	lz_rect(&A.l, x, y + lz_ui_alto() + ui_esc(3), lz_ui_ancho_negrita(t), ui_esc(3), UI_ACENTO);
}

static void pinta_reloj(int x, int y, int an, int al_)
{
	lienzo *l = &A.l;
	i64 ahora = ap_ahora();
	struct tm m;
	char t[200], f[120];
	int r = al_ * 36 / 100, U = lz_ui_alto(), tx, ty, p;
	i64 ta;
	int c;

	ap_local(ahora, &m);
	if (r > an / 5)
		r = an / 5;
	esfera(l, x + ui_esc(30) + r, y + al_ / 2 - ui_esc(10), r, m.tm_hour, m.tm_min, m.tm_sec);
	tx = x + ui_esc(30) + 2 * r + ui_esc(40);
	ty = y + al_ / 2 - r;
	fmt(t, sizeof t, "%02d:%02d", m.tm_hour, m.tm_min);
	p = ui_esc(54);
	while (p > 16 && ap_ancho_grande(t, p, 1) + ap_ancho_grande(":00", p / 2, 0) > x + an - tx - ui_esc(20))
		p--;
	ap_texto_grande(l, tx, ty + p * 96 / 72, t, p, UI_TINTA, 1);
	fmt(f, sizeof f, ":%02d", m.tm_sec);
	ap_texto_grande(l, tx + ap_ancho_grande(t, p, 1) + ui_esc(4), ty + p * 96 / 72, f, p / 2, UI_TINTA_GRIS, 0);
	ty += p * 96 / 72 + ui_esc(22);
	fecha_larga(m.tm_mday, m.tm_mon + 1, m.tm_year + 1900, t, sizeof t);
	ap_texto_grande(l, tx, ty + ui_esc(20), t, ui_esc(18), UI_TINTA, 0);
	ty += ui_esc(36);
	{
		int off = ap_desfase(ahora) / 60;

		fmt(t, sizeof t, "Semana %d  \xc2\xb7  día %d del año  \xc2\xb7  UTC%c%d%s", semana_iso(m.tm_mday, m.tm_mon + 1, m.tm_year + 1900), m.tm_yday + 1,
		    off < 0 ? '-' : '+', (off < 0 ? -off : off) / 60, m.tm_isdst > 0 ? " (horario de verano)" : "");
	}
	lz_ui(l, tx, ty + lz_ui_base(), t, UI_TINTA_GRIS);
	ty += U + ui_esc(20);
	/* el festivo de hoy, o el próximo (el nombre en una línea, la fecha en otra) */
	c = festivo(m.tm_mday, m.tm_mon + 1, m.tm_year + 1900, f, sizeof f);
	if (c) {
		lz_ui(l, tx, ty + lz_ui_base(), "Hoy es festivo", UI_TINTA_GRIS);
		lz_ui_negrita(l, tx, ty + U + ui_esc(2) + lz_ui_base(), f, UI_TINTA);
	} else {
		long n = numero_de_dia(m.tm_mday, m.tm_mon + 1, m.tm_year + 1900), k;

		for (k = 1; k < 400; k++) {
			int d, mm, a;

			de_numero(n + k, &d, &mm, &a);
			if (festivo(d, mm, a, f, sizeof f)) {
				lz_ui(l, tx, ty + lz_ui_base(), "Próximo festivo", UI_TINTA_GRIS);
				lz_ui_negrita(l, tx, ty + U + ui_esc(2) + lz_ui_base(), f, UI_TINTA);
				fmt(t, sizeof t, "%s, %d de %s  \xc2\xb7  dentro de %ld día%s", DIAS[dia_semana(d, mm, a)], d, MESES[mm - 1], k, k == 1 ? "" : "s");
				lz_ui(l, tx, ty + 2 * U + ui_esc(4) + lz_ui_base(), t, UI_TINTA);
				ty += U + ui_esc(2);
				break;
			}
		}
	}
	ty += 2 * U + ui_esc(18);
	c = proxima_alarma(ahora, &ta);
	if (c >= 0) {
		char fa[80];

		falta_texto(ta - ahora, fa, sizeof fa);
		lz_ui(l, tx, ty + lz_ui_base(), "Próxima alarma", UI_TINTA_GRIS);
		fmt(t, sizeof t, "%02d:%02d  \xc2\xb7  %s  \xc2\xb7  %s", al[c].h, al[c].m, al[c].nombre[0] ? al[c].nombre : "sin nombre", fa);
		lz_ui(l, tx, ty + U + ui_esc(2) + lz_ui_base(), t, UI_TINTA);
	} else
		lz_ui(l, tx, ty + lz_ui_base(), "Sin alarmas encendidas", UI_TINTA_GRIS);
}

static void pinta_calendario(int x, int y, int an, int al_)
{
	lienzo *l = &A.l;
	i64 ahora = ap_ahora();
	struct tm hoy;
	int U = lz_ui_alto(), pad = ui_esc(18), lista_an = an * 34 / 100, gx, gy, gw, gh, cw, ch, d, k, fila, col;
	int dias = dias_del_mes(cal_mes, cal_ano), primero = dia_semana(1, cal_mes, cal_ano), filas, bh = ui_alto_control();
	char t[200];

	ap_local(ahora, &hoy);
	if (lista_an < ui_esc(220))
		lista_an = ui_esc(220);
	/* la cabecera: ‹ mes año › Hoy, y la comunidad */
	fmt(t, sizeof t, "%s de %d", MESES[cal_mes - 1], cal_ano);
	t[0] = (char)(t[0] - 32);
	boton(Z_MES_ANT, x + pad, y + pad, bh + ui_esc(8), bh, "\xe2\x80\xb9", AB_NORMAL, 0);
	ap_texto_grande(l, x + pad + bh + ui_esc(20), y + pad + bh - ui_esc(6), t, ui_esc(19), UI_TINTA, 1);
	gx = x + pad + bh + ui_esc(20) + ap_ancho_grande(t, ui_esc(19), 1) + ui_esc(16);
	boton(Z_MES_SIG, gx, y + pad, bh + ui_esc(8), bh, "\xe2\x80\xba", AB_NORMAL, 0);
	boton(Z_HOY, gx + bh + ui_esc(16), y + pad, boton_ancho("Hoy"), bh, "Hoy", AB_NORMAL, 0);
	/* la cuadrícula */
	gx = x + pad + ui_esc(34);
	gy = y + pad + bh + ui_esc(18);
	gw = an - lista_an - 2 * pad - ui_esc(34);
	filas = (primero + dias + 6) / 7;
	gh = al_ - (gy - y) - pad - U - ui_esc(10);
	cw = gw / 7;
	ch = (gh - U - ui_esc(8)) / 6;
	for (k = 0; k < 7; k++) {
		static const char *const cab[7] = { "lu", "ma", "mi", "ju", "vi", "sá", "do" };

		ap_centrado(l, gx + k * cw + cw / 2, gy + lz_ui_base(), cab[k], k >= 5 ? UI_TINTA_GRIS : UI_TINTA, 1);
	}
	gy += U + ui_esc(8);
	for (fila = 0; fila < filas; fila++) {
		int dl = 1 - primero + fila * 7 + 0, dd = dl < 1 ? 1 : dl;

		/* el número de la semana, a la izquierda */
		fmt(t, sizeof t, "%d", semana_iso(dd > dias ? dias : dd, cal_mes, cal_ano));
		lz_ui(l, x + pad, gy + fila * ch + ui_esc(6) + lz_ui_base(), t, UI_TINTA_GRIS);
	}
	lz_ui(l, x + pad, gy - U - ui_esc(8) + lz_ui_base(), "sem", UI_TINTA_GRIS);
	for (d = 1; d <= dias; d++) {
		int i = primero + d - 1, cx, cy, es_hoy = d == hoy.tm_mday && cal_mes == hoy.tm_mon + 1 && cal_ano == hoy.tm_year + 1900;
		char nf[80];
		int c = festivo(d, cal_mes, cal_ano, nf, sizeof nf), finde = i % 7 >= 5;
		u32 fondo = c ? ui_mezcla(UI_FONDO2, UI_ACENTO, ui_t->oscuro ? 70 : 40) : finde ? UI_FONDO : ui_t->campo;

		col = i % 7;
		fila = i / 7;
		cx = gx + col * cw;
		cy = gy + fila * ch;
		lz_redondeado(l, cx + 2, cy + 2, cw - 4, ch - 4, ui_esc(6), fondo);
		if (encima == Z_DIA + d)
			lz_marco_redondeado(l, cx + 2, cy + 2, cw - 4, ch - 4, ui_esc(6), UI_RAYA_FUERTE);
		if (es_hoy) {
			/* hoy: un marco grueso del acento (la forma) */
			lz_marco_grueso(l, cx + 2, cy + 2, cw - 4, ch - 4, ui_esc(3), UI_ACENTO);
		}
		fmt(t, sizeof t, "%d", d);
		if (c || es_hoy)
			lz_ui_negrita(l, cx + ui_esc(10), cy + ui_esc(6) + lz_ui_base(), t, UI_TINTA);
		else
			lz_ui(l, cx + ui_esc(10), cy + ui_esc(6) + lz_ui_base(), t, finde ? UI_TINTA_GRIS : UI_TINTA);
		if (c) {
			/* la letra de la clase: N, C o L (en una píldora) */
			const char *le = c == F_NACIONAL ? "N" : c == F_COMUNIDAD ? "C" : "L";
			int pw = lz_ui_ancho_negrita(le) + ui_esc(10);

			lz_redondeado(l, cx + cw - pw - ui_esc(8), cy + ui_esc(6), pw, U, U / 2, UI_ACENTO);
			lz_ui_negrita(l, cx + cw - pw - ui_esc(8) + ui_esc(5), cy + ui_esc(6) + lz_ui_base(), le, ui_t->sobre_acento);
			/* y el nombre, si cabe */
			if (ch > 2 * U + ui_esc(16)) {
				lz_recorte(l, cx + ui_esc(6), cy, cw - ui_esc(12), ch - 4);
				lz_texto(l, ap_cara_sans(0), ui_esc(11) * 4, 0, cx + ui_esc(10), cy + ch - ui_esc(10), nf, UI_TINTA);
				lz_sin_recorte(l);
			}
		}
		marca(Z_DIA + d, cx + 2, cy + 2, cw - 4, ch - 4);
	}
	/* la leyenda (las letras, no los colores) */
	lz_ui(l, gx, y + al_ - pad - U + lz_ui_base() + ui_esc(4), "N: nacional  \xc2\xb7  C: de la comunidad  \xc2\xb7  L: local  \xc2\xb7  el marco grueso: hoy", UI_TINTA_GRIS);
	/* la lista de los festivos del mes, a la derecha */
	{
		int lx = x + an - lista_an, ly = y + pad, n = 0;
		char cm[80], mu[80];

		lz_rect(l, lx, y, lista_an, al_, UI_FONDO);
		lz_raya_v(l, lx, y, al_, UI_RAYA);
		lx += ui_esc(16);
		titulo_seccion(lx, ly, "Festivos del mes");
		ly += U + ui_esc(16);
		for (d = 1; d <= dias; d++) {
			char nf[80];
			int c = festivo(d, cal_mes, cal_ano, nf, sizeof nf);

			if (!c)
				continue;
			fmt(t, sizeof t, "%d %s", d, DIAS[dia_semana(d, cal_mes, cal_ano)]);
			lz_ui_negrita(l, lx, ly + lz_ui_base(), t, UI_TINTA);
			fmt(t, sizeof t, "%s (%s)", nf, c == F_NACIONAL ? "nacional" : c == F_COMUNIDAD ? "comunidad" : "local");
			lz_recorte(l, lx, ly, lista_an - ui_esc(24), 2 * U + 4);
			lz_ui(l, lx, ly + U + lz_ui_base(), t, UI_TINTA_GRIS);
			lz_sin_recorte(l);
			ly += 2 * U + ui_esc(10);
			n++;
		}
		if (!n) {
			lz_ui(l, lx, ly + lz_ui_base(), "Ninguno este mes", UI_TINTA_GRIS);
			ly += U + ui_esc(10);
		}
		ly = y + al_ - pad - 2 * (bh + U + ui_esc(10));
		copia(cm, COMUNIDADES[festivos_comunidad()], sizeof cm);
		copia(mu, MUNICIPIOS[festivos_municipio()], sizeof mu);
		lz_ui(l, lx, ly + lz_ui_base(), "Comunidad", UI_TINTA_GRIS);
		boton(Z_COMUNIDAD, lx, ly + U + ui_esc(2), lista_an - ui_esc(32), bh, cm, AB_NORMAL, 0);
		ly += bh + U + ui_esc(10);
		lz_ui(l, lx, ly + lz_ui_base(), "Festivos locales", UI_TINTA_GRIS);
		boton(Z_MUNICIPIO, lx, ly + U + ui_esc(2), lista_an - ui_esc(32), bh, mu, AB_NORMAL, 0);
	}
}

static void pinta_alarmas(int x, int y, int an, int al_)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), pad = ui_esc(18), i, fy, fh = 2 * U + ui_esc(26), bh = ui_alto_control();
	i64 ahora = ap_ahora(), ta;
	char t[200];
	int c;

	boton(Z_AL_NUEVA, x + pad, y + pad, boton_ancho("+ Nueva alarma"), bh, "+ Nueva alarma", AB_PRINCIPAL, 0);
	c = proxima_alarma(ahora, &ta);
	if (c >= 0) {
		char fa[80];

		falta_texto(ta - ahora, fa, sizeof fa);
		fmt(t, sizeof t, "La próxima: %02d:%02d, %s", al[c].h, al[c].m, fa);
	} else
		copia(t, n_al ? "Todas apagadas" : "Aún no hay alarmas", sizeof t);
	lz_ui(l, x + pad + boton_ancho("+ Nueva alarma") + ui_esc(18), y + pad + (bh - U) / 2 + lz_ui_base(), t, UI_TINTA_GRIS);
	fy = y + pad + bh + ui_esc(18);
	for (i = 0; i < n_al && fy + fh < y + al_; i++, fy += fh + ui_esc(10)) {
		alarma *a = &al[i];
		int sw = ui_esc(64), sh = ui_esc(30), sx = x + an - pad - sw - boton_ancho("Quitar") - ui_esc(14), sy = fy + (fh - sh) / 2;
		char d[80];

		lz_redondeado(l, x + pad, fy, an - 2 * pad, fh, ui_esc(10), encima == Z_AL_FILA + i ? UI_ENCIMA : ui_t->campo);
		lz_marco_redondeado(l, x + pad, fy, an - 2 * pad, fh, ui_esc(10), UI_RAYA);
		marca(Z_AL_FILA + i, x + pad, fy, sx - x - pad - ui_esc(10), fh);
		fmt(t, sizeof t, "%02d:%02d", a->h, a->m);
		ap_texto_grande(l, x + pad + ui_esc(18), fy + fh / 2 + ui_esc(11), t, ui_esc(24), a->activa ? UI_TINTA : UI_TINTA_GRIS, 1);
		dias_texto(a->dias, d, sizeof d);
		fmt(t, sizeof t, "%s", a->nombre[0] ? a->nombre : "Alarma");
		lz_ui_negrita(l, x + pad + ui_esc(130), fy + ui_esc(10) + lz_ui_base(), t, a->activa ? UI_TINTA : UI_TINTA_GRIS);
		lz_ui(l, x + pad + ui_esc(130), fy + ui_esc(14) + U + lz_ui_base(), d, UI_TINTA_GRIS);
		/* el interruptor: la bola a un lado o al otro, y la palabra (no solo el color) */
		lz_redondeado(l, sx, sy, sw, sh, sh / 2, a->activa ? UI_ACENTO : UI_FONDO);
		lz_marco_redondeado(l, sx, sy, sw, sh, sh / 2, a->activa ? UI_ACENTO : UI_RAYA_FUERTE);
		lz_circulo(l, (a->activa ? sx + sw - sh / 2 : sx + sh / 2) * 16, (sy + sh / 2) * 16, (sh / 2 - ui_esc(4)) * 16, a->activa ? ui_t->sobre_acento : UI_TINTA_GRIS);
		lz_ui_negrita(l, a->activa ? sx + ui_esc(8) : sx + sh, sy + (sh - U) / 2 + lz_ui_base(), a->activa ? "Sí" : "No", a->activa ? ui_t->sobre_acento : UI_TINTA);
		marca(Z_AL_INTERR + i, sx, sy, sw, sh);
		boton(Z_AL_QUITA + i, x + an - pad - boton_ancho("Quitar") - ui_esc(8), fy + (fh - bh) / 2, boton_ancho("Quitar"), bh, "Quitar", AB_NORMAL, 0);
	}
	lz_ui(l, x + pad, y + al_ - ui_esc(10) - U + lz_ui_base(), "Suenan aunque el Reloj esté cerrado. Pulse una para cambiarla.", UI_TINTA_GRIS);
}

static u64 crono_ms(void)
{
	return crono_acum + (crono_va ? ap_ms() - crono_ini : 0);
}

static void tiempo_texto(u64 ms, char *t, u32 cabe, int centesimas)
{
	u64 s = ms / 1000;

	if (s >= 3600)
		fmt(t, cabe, centesimas ? "%u:%02u:%02u,%02u" : "%u:%02u:%02u", (u32)(s / 3600), (u32)(s / 60 % 60), (u32)(s % 60), (u32)(ms % 1000 / 10));
	else
		fmt(t, cabe, centesimas ? "%02u:%02u,%02u" : "%02u:%02u", (u32)(s / 60), (u32)(s % 60), (u32)(ms % 1000 / 10));
}

static void pinta_crono(int x, int y, int an, int al_)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), pad = ui_esc(18), bh = ui_alto_control() + ui_esc(8), bw = ui_esc(150), cx = x + an * 30 / 100, p, i;
	char t[64];
	u64 ms = crono_ms();

	tiempo_texto(ms, t, sizeof t, 1);
	p = ui_esc(60);
	while (p > 16 && ap_ancho_grande(t, p, 0) > an * 55 / 100)
		p--;
	ap_texto_grande(l, cx - ap_ancho_grande(t, p, 0) / 2, y + al_ / 3, t, p, UI_TINTA, 0);
	{
		int by = y + al_ / 3 + ui_esc(40), bx = cx - (3 * bw + 2 * ui_esc(12)) / 2;

		boton(Z_CRONO_VA, bx, by, bw, bh, crono_va ? "Parar" : ms ? "Seguir" : "Empezar", AB_PRINCIPAL, 0);
		boton(Z_CRONO_VUELTA, bx + bw + ui_esc(12), by, bw, bh, "Vuelta", AB_NORMAL, 0);
		boton(Z_CRONO_CERO, bx + 2 * (bw + ui_esc(12)), by, bw, bh, "A cero", AB_NORMAL, 0);
		lz_ui(l, bx, by + bh + ui_esc(16) + lz_ui_base(), "Barra espaciadora: empezar y parar  \xc2\xb7  V: vuelta  \xc2\xb7  R: a cero", UI_TINTA_GRIS);
	}
	/* las vueltas, a la derecha */
	{
		int lx = x + an * 62 / 100, ly = y + pad, lw = an - (lx - x) - pad;
		u64 antes = 0, mejor = 0, peor = 0;

		for (i = 0; i < n_vueltas; i++) {
			u64 d = vueltas[i] - (i ? vueltas[i - 1] : 0);

			if (!i || d < mejor)
				mejor = d;
			if (d > peor)
				peor = d;
		}
		lz_rect(l, lx - ui_esc(16), y, an - (lx - x) + ui_esc(16), al_, UI_FONDO);
		lz_raya_v(l, lx - ui_esc(16), y, al_, UI_RAYA);
		titulo_seccion(lx, ly, "Vueltas");
		ly += U + ui_esc(16);
		for (i = n_vueltas - 1; i >= 0 && ly + U < y + al_ - bh - pad; i--) {
			u64 d = vueltas[i] - (i ? vueltas[i - 1] : 0);
			char a[40], b[40];

			tiempo_texto(d, a, sizeof a, 1);
			tiempo_texto(vueltas[i], b, sizeof b, 1);
			fmt(t, sizeof t, "%d", i + 1);
			lz_ui_negrita(l, lx, ly + lz_ui_base(), t, UI_TINTA);
			/* la mejor y la peor, con su palabra */
			if (n_vueltas > 1 && (d == mejor || d == peor))
				lz_ui(l, lx + ui_esc(32), ly + lz_ui_base(), d == mejor ? "la mejor" : "la peor", UI_TINTA_GRIS);
			lz_texto(l, ap_cara_mono(0), lz_ui_alto() * 3, 0, lx + lw - ui_esc(210), ly + lz_ui_base(), a, UI_TINTA);
			lz_texto(l, ap_cara_mono(0), lz_ui_alto() * 3, 0, lx + lw - ui_esc(100), ly + lz_ui_base(), b, UI_TINTA_GRIS);
			ly += U + ui_esc(8);
			antes = vueltas[i];
		}
		(void)antes;
		if (!n_vueltas)
			lz_ui(l, lx, ly + lz_ui_base(), "(ninguna)", UI_TINTA_GRIS);
		boton(Z_CRONO_COPIA, lx, y + al_ - bh - pad, ui_esc(150), bh, "Copiar", AB_NORMAL, 0);
	}
}

static u64 cuenta_ms(void)
{
	if (cuenta_va) {
		u64 a = ap_ms();

		return cuenta_fin_ms > a ? cuenta_fin_ms - a : 0;
	}
	return cuenta_queda_ms;
}

static void pinta_cuenta(int x, int y, int an, int al_)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), pad = ui_esc(18), r = al_ * 30 / 100, cx = x + an / 3, cy = y + al_ / 2 - ui_esc(20), p, i;
	int bh = ui_alto_control() + ui_esc(8), bw = ui_esc(140);
	u64 q = cuenta_ms();
	char t[64];
	static const int pre[7] = { 60, 180, 300, 600, 900, 1800, 3600 };
	static const char *const pre_t[7] = { "1 min", "3 min", "5 min", "10 min", "15 min", "30 min", "1 hora" };

	if (r > an / 5)
		r = an / 5;
	anillo(l, cx, cy, r, cuenta_total ? (int)(q * 1000 / ((u64)cuenta_total * 1000)) : 0);
	tiempo_texto(q + 999, t, sizeof t, 0);
	p = r * 2 / 3;
	while (p > 12 && ap_ancho_grande(t, p, 0) > r * 3 / 2)
		p--;
	ap_texto_grande(l, cx - ap_ancho_grande(t, p, 0) / 2, cy + p * 96 / 72 / 3, t, p, UI_TINTA, 0);
	ap_centrado(l, cx, cy + r / 2 + lz_ui_base(), cuenta_va ? "en marcha" : q ? (q < (u64)cuenta_total * 1000 ? "parada" : "lista") : "acabada", UI_TINTA_GRIS, 0);
	{
		int bx = cx - (3 * bw + 2 * ui_esc(12)) / 2, by = cy + r + ui_esc(24);

		boton(Z_CUENTA_MENOS, bx, by, bw, bh, "\xe2\x88\x92 1 min", AB_NORMAL, 0);
		boton(Z_CUENTA_VA, bx + bw + ui_esc(12), by, bw, bh, cuenta_va ? "Parar" : "Empezar", AB_PRINCIPAL, 0);
		boton(Z_CUENTA_MAS, bx + 2 * (bw + ui_esc(12)), by, bw, bh, "+ 1 min", AB_NORMAL, 0);
		boton(Z_CUENTA_CERO, bx + bw + ui_esc(12), by + bh + ui_esc(10), bw, bh, "Otra vez", AB_NORMAL, 0);
	}
	/* lo de siempre, a la derecha */
	{
		int lx = x + an * 64 / 100, ly = y + pad, lw = an - (lx - x) - pad;

		lz_rect(l, lx - ui_esc(16), y, an - (lx - x) + ui_esc(16), al_, UI_FONDO);
		lz_raya_v(l, lx - ui_esc(16), y, al_, UI_RAYA);
		titulo_seccion(lx, ly, "A un clic");
		ly += U + ui_esc(16);
		for (i = 0; i < 7; i++) {
			boton(Z_CUENTA_PRESET + i, lx, ly, lw, bh, pre_t[i], AB_NORMAL, !cuenta_va && cuenta_total == pre[i]);
			ly += bh + ui_esc(8);
		}
		lz_ui(l, lx, ly + ui_esc(6) + lz_ui_base(), "Avisa aunque se cierre el Reloj.", UI_TINTA_GRIS);
	}
}

static void pinta_mundo(int x, int y, int an, int al_)
{
	lienzo *l = &A.l;
	i64 ahora = ap_ahora();
	int U = lz_ui_alto(), pad = ui_esc(18), cols = an >= ui_esc(820) ? 3 : 2, cw = (an - 2 * pad - (cols - 1) * ui_esc(12)) / cols;
	int chh = 3 * U + ui_esc(46), i, bh = ui_alto_control();
	int loc = ap_desfase(ahora);
	struct tm lm;
	long hoy_n;

	ap_local(ahora, &lm);
	hoy_n = numero_de_dia(lm.tm_mday, lm.tm_mon + 1, lm.tm_year + 1900);
	boton(Z_MUNDO_NUEVA, x + pad, y + pad, boton_ancho("+ Otra ciudad"), bh, "+ Otra ciudad", AB_PRINCIPAL, 0);
	lz_ui(l, x + pad + boton_ancho("+ Otra ciudad") + ui_esc(18), y + pad + (bh - U) / 2 + lz_ui_base(), "La hora de aquí y la de otros sitios, con su horario de verano", UI_TINTA_GRIS);
	for (i = -1; i < n_mundo; i++) {
		int k = i + 1, cx = x + pad + (k % cols) * (cw + ui_esc(12)), cy = y + pad + bh + ui_esc(18) + (k / cols) * (chh + ui_esc(12));
		int off = i < 0 ? loc : zona_desfase(mundo[i], ahora);
		i64 t = ahora + off;
		int h = (int)((t % 86400 + 86400) % 86400 / 3600), m = (int)((t % 3600 + 3600) % 3600 / 60);
		long n = (long)((t - ((t % 86400 + 86400) % 86400)) / 86400);
		char a[120], b[160];
		int dia = h >= 7 && h < 20;

		if (cy + chh > y + al_)
			break;
		lz_redondeado(l, cx, cy, cw, chh, ui_esc(10), ui_t->campo);
		lz_marco_redondeado(l, cx, cy, cw, chh, ui_esc(10), i < 0 ? UI_ACENTO : UI_RAYA);
		if (i < 0)
			lz_marco_redondeado(l, cx + 1, cy + 1, cw - 2, chh - 2, ui_esc(9), UI_ACENTO);
		lz_ui_negrita(l, cx + ui_esc(16), cy + ui_esc(12) + lz_ui_base(), i < 0 ? "Aquí" : zonas[mundo[i]].ciudad, UI_TINTA);
		fmt(a, sizeof a, "%02d:%02d", h, m);
		ap_texto_grande(l, cx + ui_esc(16), cy + ui_esc(16) + U + ui_esc(30), a, ui_esc(26), UI_TINTA, 0);
		{
			int dif = (off - loc) / 60;
			const char *cuando = n == hoy_n ? "hoy" : n > hoy_n ? "mañana" : "ayer";

			if (i < 0)
				fmt(b, sizeof b, "hoy  \xc2\xb7  %s", dia ? "de día" : "de noche");
			else if (dif % 60)
				fmt(b, sizeof b, "%s  \xc2\xb7  %c%d h %d min  \xc2\xb7  %s", cuando, dif < 0 ? '-' : '+', (dif < 0 ? -dif : dif) / 60, (dif < 0 ? -dif : dif) % 60, dia ? "de día" : "de noche");
			else
				fmt(b, sizeof b, "%s  \xc2\xb7  %s%d h  \xc2\xb7  %s", cuando, dif < 0 ? "\xe2\x88\x92" : dif ? "+" : "\xc2\xb1", (dif < 0 ? -dif : dif) / 60, dia ? "de día" : "de noche");
		}
		lz_ui(l, cx + ui_esc(16), cy + chh - ui_esc(12) - U + lz_ui_base(), b, UI_TINTA_GRIS);
		/* de día, un sol; de noche, una luna (la forma) */
		if (dia)
			sol(l, cx + cw - ui_esc(36), cy + chh / 2, ui_esc(13), UI_TINTA);
		else
			luna(l, cx + cw - ui_esc(36), cy + chh / 2, ui_esc(13), UI_TINTA, ui_t->campo);
		if (i >= 0) {
			int qx = cx + cw - ui_esc(30), qy = cy + ui_esc(6), qw = ui_esc(24);

			if (encima == Z_MUNDO_QUITA + i)
				lz_redondeado(l, qx, qy, qw, qw, ui_esc(6), UI_ENCIMA);
			ap_centrado(l, qx + qw / 2, qy + (qw - U) / 2 + lz_ui_base(), "\xc3\x97", UI_TINTA, 0);
			marca(Z_MUNDO_QUITA + i, qx, qy, qw, qw);
		}
	}
}

static ui_pestana pestanas[] = {
	{ "&Reloj", NULL, 0 }, { "C&alendario", NULL, 0 }, { "A&larmas", NULL, 0 }, { "&Cronómetro", NULL, 0 }, { "Cuen&ta atrás", NULL, 0 }, { "&Mundo", NULL, 0 },
};
static ui_boton rapidos[8];

static void pinta(void)
{
	lienzo *l = &A.l;
	int y0;
	char est[200], nom[40];

	lz_sin_recorte(l);
	lz_rect(l, 0, 0, l->an, l->al, ui_t->fondo2);
	n_zn = 0;
	y0 = ap_cinta_pinta();
	y_cont = y0;
	al_cont = l->al - ap_estado_alto() - y0;
	switch (pest) {
	case P_RELOJ: pinta_reloj(0, y0, l->an, al_cont); break;
	case P_CALENDARIO: pinta_calendario(0, y0, l->an, al_cont); break;
	case P_ALARMAS: pinta_alarmas(0, y0, l->an, al_cont); break;
	case P_CRONO: pinta_crono(0, y0, l->an, al_cont); break;
	case P_CUENTA: pinta_cuenta(0, y0, l->an, al_cont); break;
	case P_MUNDO: pinta_mundo(0, y0, l->an, al_cont); break;
	}
	ui_sin_amp(pestanas[pest].nombre, nom, sizeof nom, NULL);
	{
		struct tm m;

		ap_local(ap_ahora(), &m);
		fmt(est, sizeof est, "%s|%02d:%02d", nom, m.tm_hour, m.tm_min);
	}
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
}

/* ---- el cuadro de una alarma ---- */
static ui_control ca_c[20];
static ui_cuadro ca_q;
static int ca_cual;		/* la que se cambia (-1: nueva) */

enum { CA_HORA = 1, CA_MIN, CA_NOMBRE, CA_DIA = 10, CA_GUARDAR = 30, CA_CANCELAR, CA_BORRAR };

static void al_cuadro_alarma(int id)
{
	alarma a;
	int k;

	if (id == CA_BORRAR && ca_cual >= 0) {
		memmove(&al[ca_cual], &al[ca_cual + 1], (size_t)(n_al - ca_cual - 1) * sizeof al[0]);
		n_al--;
		guarda_alarmas();
		ap_avisa("Alarma quitada");
		return;
	}
	if (id != CA_GUARDAR)
		return;
	memset(&a, 0, sizeof a);
	a.h = ui_numero(ui_control_id(&ca_q, CA_HORA)) / 10;
	a.m = ui_numero(ui_control_id(&ca_q, CA_MIN)) / 10;
	copia(a.nombre, ui_control_id(&ca_q, CA_NOMBRE)->valor, sizeof a.nombre);
	{
		/* (sin «|» ni saltos en el nombre) */
		char *p;

		for (p = a.nombre; *p; p++)
			if (*p == '|' || *p == '\n' || *p == '\r')
				*p = ' ';
	}
	for (k = 0; k < 7; k++)
		if (ui_control_id(&ca_q, CA_DIA + k)->marcado)
			a.dias |= 1 << k;
	a.activa = 1;
	if (ca_cual >= 0)
		al[ca_cual] = a;
	else if (n_al < MAX_AL)
		al[n_al++] = a;
	guarda_alarmas();
	asegura_vigia();
	{
		i64 t = proxima(&a, ap_ahora());
		char fa[80];

		falta_texto(t - ap_ahora(), fa, sizeof fa);
		ap_avisa("Alarma a las %02d:%02d: sonará %s", a.h, a.m, fa);
	}
}

static ui_control *nc(int *n, int tipo, int id, int x, int y, int an, const char *r)
{
	ui_control *c = &ca_c[(*n)++];

	c->tipo = tipo;
	c->id = id;
	c->x = x;
	c->y = y;
	c->an = an;
	c->rotulo = r;
	return c;
}

static void cuadro_alarma(int cual)
{
	int U = lz_ui_alto(), H = ui_alto_control(), an = ui_esc(470), y = ui_esc(14), k, n = 0, x0 = ui_esc(110);
	static const char *const d[7] = { "Lu", "Ma", "Mi", "Ju", "Vi", "Sá", "Do" };
	alarma a = { 7, 30, 0x1F, 1, "" };
	ui_control *c;

	if (cual >= 0)
		a = al[cual];
	ca_cual = cual;
	memset(&ca_q, 0, sizeof ca_q);
	memset(ca_c, 0, sizeof ca_c);
#define NC(t_, id_, x_, y_, an_, r_) nc(&n, (t_), (id_), (x_), (y_), (an_), (r_))
	NC(UC_ROTULO, 0, ui_esc(16), y + (H - U) / 2, x0, "&Hora:");
	c = NC(UC_NUMERO, CA_HORA, x0, y, ui_esc(80), NULL);
	c->min = 0;
	c->max = 230;
	c->paso = 10;
	ui_pon_numero(c, a.h * 10);
	NC(UC_ROTULO, 0, x0 + ui_esc(88), y + (H - U) / 2, ui_esc(14), ":");
	c = NC(UC_NUMERO, CA_MIN, x0 + ui_esc(104), y, ui_esc(80), NULL);
	c->min = 0;
	c->max = 590;
	c->paso = 10;
	ui_pon_numero(c, a.m * 10);
	y += H + ui_esc(12);
	NC(UC_ROTULO, 0, ui_esc(16), y + (H - U) / 2, x0, "&Nombre:");
	c = NC(UC_CAMPO, CA_NOMBRE, x0, y, an - x0 - ui_esc(16), NULL);
	copia(c->valor, a.nombre, sizeof c->valor);
	y += H + ui_esc(12);
	NC(UC_ROTULO, 0, ui_esc(16), y + (H - U) / 2, x0, "Días:");
	for (k = 0; k < 7; k++) {
		c = NC(UC_CASILLA, CA_DIA + k, x0 + k * ui_esc(48), y, ui_esc(46), d[k]);
		c->marcado = a.dias >> k & 1;
	}
	y += H + ui_esc(4);
	NC(UC_ROTULO, 0, x0, y, an - x0, "(sin ningún día: suena una vez)");
	y += U + ui_esc(16);
	c = NC(UC_BOTON, CA_GUARDAR, an - ui_esc(16) - 2 * ui_esc(110) - ui_esc(10), y, ui_esc(110), "&Guardar");
	c->principal = 1;
	c = NC(UC_BOTON, CA_CANCELAR, an - ui_esc(16) - ui_esc(110), y, ui_esc(110), "Cancelar");
	c->cancela = 1;
	if (cual >= 0)
		NC(UC_BOTON, CA_BORRAR, ui_esc(16), y, ui_esc(110), "&Quitar");
#undef NC
	ca_q.titulo = cual >= 0 ? "Cambiar la alarma" : "Nueva alarma";
	ca_q.an = an;
	ca_q.al = y + H + ui_esc(14);
	ca_q.c = ca_c;
	ca_q.n = n;
	ap_cuadro_abre(&ca_q, al_cuadro_alarma);
	ca_q.foco = 1;
}

/* ---- lo que hace cada cosa ---- */
static void crono_pulsa(void)
{
	if (crono_va) {
		crono_acum += ap_ms() - crono_ini;
		crono_va = 0;
	} else {
		crono_ini = ap_ms();
		crono_va = 1;
	}
	{
		char t[40];

		tiempo_texto(crono_ms(), t, sizeof t, 1);
		dice("reloj: cronómetro %s %s", crono_va ? "en marcha" : "parado", t);
	}
}

static void crono_vuelta(void)
{
	char t[40];

	if (!crono_va || n_vueltas >= MAX_VUELTAS)
		return;
	vueltas[n_vueltas++] = crono_ms();
	tiempo_texto(vueltas[n_vueltas - 1], t, sizeof t, 1);
	dice("reloj: vuelta %d: %s", n_vueltas, t);
}

static void crono_cero(void)
{
	crono_va = 0;
	crono_acum = 0;
	n_vueltas = 0;
}

static void crono_copia(void)
{
	bufer b = { 0 };
	int i;

	for (i = 0; i < n_vueltas; i++) {
		char a[40], c[40];

		tiempo_texto(vueltas[i] - (i ? vueltas[i - 1] : 0), a, sizeof a, 1);
		tiempo_texto(vueltas[i], c, sizeof c, 1);
		buf_fmt(&b, "%d\t%s\t%s\n", i + 1, a, c);
	}
	if (b.n) {
		so_al_portapapeles((char *)b.d, b.n);
		ap_avisa("Las vueltas, copiadas");
	}
	buf_suelta(&b);
}

static void cuenta_pulsa(void)
{
	if (cuenta_va) {
		cuenta_queda_ms = cuenta_ms();
		cuenta_va = 0;
	} else {
		if (!cuenta_queda_ms)
			cuenta_queda_ms = (u64)cuenta_total * 1000;
		cuenta_fin_ms = ap_ms() + cuenta_queda_ms;
		cuenta_va = 1;
	}
	dice("reloj: cuenta atrás %s (%u s)", cuenta_va ? "en marcha" : "parada", (u32)(cuenta_ms() / 1000));
}

static void cuenta_pon(int s)
{
	if (s < 10)
		s = 10;
	if (s > 99 * 3600)
		s = 99 * 3600;
	cuenta_total = s;
	cuenta_queda_ms = (u64)s * 1000;
	if (cuenta_va)
		cuenta_fin_ms = ap_ms() + cuenta_queda_ms;
}

static void cuenta_acaba(void)
{
	char t[80];

	cuenta_va = 0;
	cuenta_queda_ms = 0;
	tiempo_texto((u64)cuenta_total * 1000, t, sizeof t, 0);
	dice("reloj: se acabó la cuenta atrás");
	pinta();
	{
		char x[160];

		fmt(x, sizeof x, "Han pasado %s.", t);
		aviso_reloj("Se acabó la cuenta atrás", x, "Parar", NULL, 0);
	}
	cuenta_queda_ms = (u64)cuenta_total * 1000;
	A.sucio = 1;
}

static void menu_comunidad(void)
{
	char t[1200];
	int i;

	t[0] = 0;
	for (i = 0; i < N_COMUNIDADES; i++) {
		if (i)
			anade(t, "|", sizeof t);
		anade(t, COMUNIDADES[i], sizeof t);
	}
	for (i = 0; i < n_zn; i++)
		if (zn[i].id == Z_COMUNIDAD)
			so_menu(A.v, zn[i].x, zn[i].y + zn[i].al, t, 0, 0x6200);
}

static void menu_municipio(void)
{
	char t[400];
	int i;

	t[0] = 0;
	for (i = 0; i < N_MUNICIPIOS; i++) {
		if (i)
			anade(t, "|", sizeof t);
		anade(t, MUNICIPIOS[i], sizeof t);
	}
	for (i = 0; i < n_zn; i++)
		if (zn[i].id == Z_MUNICIPIO)
			so_menu(A.v, zn[i].x, zn[i].y + zn[i].al, t, 0, 0x6201);
}

/* las ciudades que no están, para el menú */
static int ciudades_fuera[128], n_fuera;

static void menu_ciudades(void)
{
	static char t[6000];
	int i, k;

	t[0] = 0;
	n_fuera = 0;
	for (i = 0; i < n_zonas && n_fuera < 128; i++) {
		int esta = 0;
		char x[120];

		for (k = 0; k < n_mundo; k++)
			esta |= mundo[k] == i;
		if (esta)
			continue;
		fmt(x, sizeof x, "%s%s (%s)", n_fuera ? "|" : "", zonas[i].ciudad, zonas[i].pais);
		anade(t, x, sizeof t);
		ciudades_fuera[n_fuera++] = i;
	}
	for (i = 0; i < n_zn; i++)
		if (zn[i].id == Z_MUNDO_NUEVA)
			so_menu(A.v, zn[i].x, zn[i].y + zn[i].al, t, 0, 0x6202);
}

static void accion(int id)
{
	if (id == Z_MES_ANT || id == Z_MES_SIG) {
		cal_mes += id == Z_MES_SIG ? 1 : -1;
		if (cal_mes > 12) {
			cal_mes = 1;
			cal_ano++;
		} else if (cal_mes < 1) {
			cal_mes = 12;
			cal_ano--;
		}
		dice("reloj: calendario %s de %d", MESES[cal_mes - 1], cal_ano);
	} else if (id == Z_HOY) {
		struct tm m;

		ap_local(ap_ahora(), &m);
		cal_mes = m.tm_mon + 1;
		cal_ano = m.tm_year + 1900;
	} else if (id == Z_COMUNIDAD)
		menu_comunidad();
	else if (id == Z_MUNICIPIO)
		menu_municipio();
	else if (id == Z_AL_NUEVA)
		cuadro_alarma(-1);
	else if (id >= Z_AL_FILA && id < Z_AL_FILA + n_al)
		cuadro_alarma(id - Z_AL_FILA);
	else if (id >= Z_AL_INTERR && id < Z_AL_INTERR + n_al) {
		alarma *a = &al[id - Z_AL_INTERR];

		a->activa = !a->activa;
		guarda_alarmas();
		if (a->activa)
			asegura_vigia();
		ap_avisa("La alarma de las %02d:%02d, %s", a->h, a->m, a->activa ? "encendida" : "apagada");
	} else if (id >= Z_AL_QUITA && id < Z_AL_QUITA + n_al) {
		int k = id - Z_AL_QUITA;

		ap_avisa("Quitada la alarma de las %02d:%02d", al[k].h, al[k].m);
		memmove(&al[k], &al[k + 1], (size_t)(n_al - k - 1) * sizeof al[0]);
		n_al--;
		guarda_alarmas();
	} else if (id == Z_CRONO_VA)
		crono_pulsa();
	else if (id == Z_CRONO_VUELTA)
		crono_vuelta();
	else if (id == Z_CRONO_CERO)
		crono_cero();
	else if (id == Z_CRONO_COPIA)
		crono_copia();
	else if (id == Z_CUENTA_VA)
		cuenta_pulsa();
	else if (id == Z_CUENTA_CERO) {
		cuenta_va = 0;
		cuenta_queda_ms = (u64)cuenta_total * 1000;
	} else if (id == Z_CUENTA_MAS || id == Z_CUENTA_MENOS) {
		int q = (int)((cuenta_ms() + 999) / 1000) + (id == Z_CUENTA_MAS ? 60 : -60);

		cuenta_pon(q);
	} else if (id >= Z_CUENTA_PRESET && id < Z_CUENTA_PRESET + 7) {
		static const int pre[7] = { 60, 180, 300, 600, 900, 1800, 3600 };

		cuenta_va = 0;
		cuenta_pon(pre[id - Z_CUENTA_PRESET]);
		dice("reloj: cuenta atrás de %d s", cuenta_total);
	} else if (id == Z_MUNDO_NUEVA)
		menu_ciudades();
	else if (id >= Z_MUNDO_QUITA && id < Z_MUNDO_QUITA + n_mundo) {
		int k = id - Z_MUNDO_QUITA;

		ap_avisa("Quitada %s", zonas[mundo[k]].ciudad);
		memmove(&mundo[k], &mundo[k + 1], (size_t)(n_mundo - k - 1) * sizeof mundo[0]);
		n_mundo--;
		guarda_ajustes();
	} else if (id > Z_DIA && id <= Z_DIA + 31) {
		char nf[80], t[200];
		int d = id - Z_DIA, c = festivo(d, cal_mes, cal_ano, nf, sizeof nf);

		fecha_larga(d, cal_mes, cal_ano, t, sizeof t);
		if (c)
			ap_avisa("%s: %s (%s)", t, nf, c == F_NACIONAL ? "festivo nacional" : c == F_COMUNIDAD ? "festivo de la comunidad" : "festivo local");
		else
			ap_avisa("%s (semana %d)", t, semana_iso(d, cal_mes, cal_ano));
	}
	A.sucio = 1;
}

static void ayuda(void)
{
	ap_aviso_cuadro("Las teclas del Reloj", "Ctrl+Tab: la pestaña siguiente (y Alt con la letra subrayada).\nCalendario: ← y → (o RePág y AvPág) el mes de antes y el de después; Inicio, hoy.\nAlarmas: N, una nueva.\nCronómetro: la barra espaciadora empieza y para; V, una vuelta; R, a cero.\nCuenta atrás: la barra espaciadora; + y − un minuto más o menos; R, otra vez.\nLas alarmas y la cuenta atrás avisan aunque el Reloj esté cerrado.");
}

static void cambia_pestana(int p)
{
	char nom[40];

	pest = p;
	A.cinta.activa = p;
	encima = -1;
	ui_sin_amp(pestanas[p].nombre, nom, sizeof nom, NULL);
	dice("reloj: pestaña %s", nom);
	A.sucio = 1;
}

static void raton(const so_suceso *s)
{
	int id, z;

	if (ap_raton_cinta(s, &id)) {
		if (id == AP_PESTANA)
			cambia_pestana(A.cinta.activa);
		else if (id == AP_AYUDA)
			ayuda();
		else if (id >= 0)
			ap_orden_comun(id);
		return;
	}
	z = zona_en(s->x, s->y);
	if (s->clase == SO_MUEVE) {
		if (z != encima) {
			encima = z;
			A.sucio = 1;
		}
	} else if (s->clase == SO_BAJA && (s->botones & SO_BOTON_IZQ)) {
		pulsado = z;
		A.sucio = 1;
	} else if (s->clase == SO_SUBE) {
		if (pulsado >= 0 && pulsado == z)
			accion(z);
		pulsado = -1;
		A.sucio = 1;
	}
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;

	if (ap_tecla_cinta(s)) {
		cambia_pestana(A.cinta.activa);
		return;
	}
	if (t == SO_T_F1) {
		ayuda();
		return;
	}
	switch (pest) {
	case P_CALENDARIO:
		if (t == SO_T_IZQUIERDA || t == SO_T_RE_PAG)
			accion(Z_MES_ANT);
		else if (t == SO_T_DERECHA || t == SO_T_AV_PAG)
			accion(Z_MES_SIG);
		else if (t == SO_T_INICIO)
			accion(Z_HOY);
		break;
	case P_ALARMAS:
		if (t == 'n' || t == 'N')
			accion(Z_AL_NUEVA);
		break;
	case P_CRONO:
		if (t == ' ')
			accion(Z_CRONO_VA);
		else if (t == 'v' || t == 'V')
			accion(Z_CRONO_VUELTA);
		else if (t == 'r' || t == 'R')
			accion(Z_CRONO_CERO);
		break;
	case P_CUENTA:
		if (t == ' ')
			accion(Z_CUENTA_VA);
		else if (t == '+')
			accion(Z_CUENTA_MAS);
		else if (t == '-')
			accion(Z_CUENTA_MENOS);
		else if (t == 'r' || t == 'R')
			accion(Z_CUENTA_CERO);
		break;
	}
}

static void menu_elegido(const so_suceso *s)
{
	if (s->opcion < 0)
		return;
	if (s->etiqueta == 0x6200 || s->etiqueta == 0x6201) {
		if (s->etiqueta == 0x6200)
			festivos_elige(s->opcion, -1);
		else
			festivos_elige(-1, s->opcion);
		guarda_ajustes();
		ap_avisa("Los festivos de %s%s%s", COMUNIDADES[festivos_comunidad()], festivos_municipio() ? " y de " : "", festivos_municipio() ? MUNICIPIOS[festivos_municipio()] : "");
	} else if (s->etiqueta == 0x6202) {
		if (s->opcion < n_fuera && n_mundo < MAX_MUNDO) {
			mundo[n_mundo++] = ciudades_fuera[s->opcion];
			guarda_ajustes();
			ap_avisa("Añadida %s", zonas[mundo[n_mundo - 1]].ciudad);
		}
	} else if (s->etiqueta == AP_ETIQ_MENU) {
		if (s->opcion == 0) {
			char r[600];

			fmt(r, sizeof r, "Los festivos propios van en %s/festivos.txt, uno por línea: «dd/mm|nombre» (todos los años), «dd/mm/aaaa|nombre» (ese año) o «-dd/mm/aaaa|» (quitar uno).", ap_carpeta());
			ap_aviso_cuadro("Festivos propios", r);
		} else if (s->opcion == 1)
			ap_acerca("La hora, el calendario con los festivos de España, las alarmas (que suenan aunque esté cerrado), el cronómetro, la cuenta atrás y la hora de otras ciudades.");
	}
	A.sucio = 1;
}

/* ---- sin ventana ---- */
static int por_festivos(int a, int c)
{
	int m, d;

	festivos_elige(c, 0);
	for (m = 1; m <= 12; m++)
		for (d = 1; d <= dias_del_mes(m, a); d++) {
			char n[80], t[100];
			int k = festivo(d, m, a, n, sizeof n);

			if (k) {
				fecha_larga(d, m, a, t, sizeof t);
				printf("%s: %s (%s)\n", t, n, k == F_NACIONAL ? "nacional" : k == F_COMUNIDAD ? "comunidad" : "local");
			}
		}
	return 0;
}

static int por_mundo(void)
{
	i64 t = getenv("OFI_FECHA_FIJA") ? (i64)1795339200 : (i64)time(NULL);
	int i;

	for (i = 0; i < n_zonas; i++) {
		i64 x = t + zona_desfase(i, t);

		printf("%s: %02d:%02d%s\n", zonas[i].ciudad, (int)((x % 86400 + 86400) % 86400 / 3600), (int)((x % 3600 + 3600) % 3600 / 60), zona_en_verano(i, t) ? " (verano)" : "");
	}
	return 0;
}

int ofi_principal(const char *args)
{
	so_suceso s;
	char a[300];
	int n;
	struct tm m;

	ap_mira_args(args);

	copia(a, args ? args : "", sizeof a);
	if (empieza(a, "--vigia"))
		return vigia();
	if (empieza(a, "--festivos")) {
		int an = atoi(a + 10), c = 9;
		const char *p = strchr(a + 11, ' ');

		if (p)
			c = atoi(p + 1);
		return por_festivos(an ? an : 2026, c);
	}
	if (empieza(a, "--mundo-ahora"))
		return por_mundo();
	if (busca(a, "--calendario"))
		pest = P_CALENDARIO;
	else if (busca(a, "--alarmas"))
		pest = P_ALARMAS;
	else if (busca(a, "--cronometro"))
		pest = P_CRONO;
	else if (busca(a, "--cuenta"))
		pest = P_CUENTA;
	else if (busca(a, "--mundo"))
		pest = P_MUNDO;
	memset(rapidos, 0, sizeof rapidos);
	n = ap_rapidos(rapidos, 0);
	if (!ap_inicia("reloj", "Reloj", 900, 600))
		return 1;
	A.con_cinta = 1;
	A.cinta.p = pestanas;
	A.cinta.n = P_N;
	A.cinta.activa = pest;
	A.cinta.rapidos = rapidos;
	A.cinta.n_rapidos = n;
	A.cinta.plegada = 1;
	A.menu = "Festivos propios…|Acerca del Reloj";
	lee_ajustes();
	lee_alarmas();
	ap_local(ap_ahora(), &m);
	cal_mes = m.tm_mon + 1;
	cal_ano = m.tm_year + 1900;
	/* una cuenta atrás que dejó en marcha otra vez: sigue aquí */
	{
		i64 f = cuenta_del_vigia();

		if (f > ap_ahora()) {
			cuenta_total = (int)(f - ap_ahora());
			cuenta_queda_ms = (u64)cuenta_total * 1000;
			cuenta_fin_ms = ap_ms() + cuenta_queda_ms;
			cuenta_va = 1;
			quita_cuenta();
		}
	}
	asegura_vigia();
	dice("reloj: lista (%dx%d), tema %s; %d alarmas, %s", A.l.an, A.l.al, ui_t->nombre, n_al, COMUNIDADES[festivos_comunidad()]);
	while (!A.sale) {
		u32 plazo = 0;
		int hay;

		if (crono_va && pest == P_CRONO)
			plazo = 47;
		else if (cuenta_va) {
			u64 q = cuenta_ms();

			if (!q) {
				cuenta_acaba();
				continue;
			}
			plazo = pest == P_CUENTA ? 200 : (u32)(q < 1000 ? q : 1000);
		} else if (pest == P_RELOJ || pest == P_MUNDO || pest == P_ALARMAS)
			plazo = (u32)(1000 - ap_ms() % 1000) + 5;
		else
			plazo = 30000;
		hay = ap_espera(&s, plazo);
		if (!hay) {
			if (A.sucio || plazo)
				pinta();
			continue;
		}
		if (ap_cuadro_suceso(&s))
			continue;
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA:
		case SO_SUBE:
		case SO_MUEVE: raton(&s); break;
		case SO_MENU: menu_elegido(&s); break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_SALE:
			encima = -1;
			A.ayuda_encima = NULL;
			A.c_encima = A.c_encima_p = A.c_encima_r = -1;
			A.sucio = 1;
			break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR: A.sale = 1; break;
		}
	}
	/* la cuenta atrás en marcha: que la siga el vigía */
	if (cuenta_va) {
		char t[64];

		fmt(t, sizeof t, "fin=%lld\n", (long long)(ap_ahora() + (i64)(cuenta_ms() / 1000)));
		ap_guarda("cuenta.txt", t, largo(t));
		asegura_vigia();
		dice("reloj: la cuenta atrás, al vigía");
	}
	dice("reloj: adiós");
	ap_fin();
	return 0;
}
