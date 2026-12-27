/* charla.c - hablar en los dos sentidos entre la pantalla de la Pi (el
 * teclado USB o el cable serie: la consola «de la pantalla») y la consola
 * remota (0.0.6):
 *
 *  - «mensaje <texto>» (o «msg»): desde la pantalla, el texto le llega al
 *    momento a quien esté en la consola remota; desde la remota, sale
 *    destacado en la pantalla. Los dos se guardan en un buzón en memoria
 *    (los 32 últimos, con la hora y de dónde vienen);
 *  - «mensajes»: el buzón, de las dos partes;
 *  - «diario [N]»: las últimas N líneas (30, hasta 200) de lo que ha pasado
 *    en la consola de la pantalla: lo escrito, lo contestado y los avisos.
 *
 * Lo destacado no va solo por el color (hay usuarios daltónicos): va en un
 * marco, con «MENSAJE …» en mayúsculas, y en vídeo inverso (la tinta de
 * la consola de fondo y el fondo de tinta: el mismo contraste, 13,6:1, que
 * el texto normal). Lo que llega por mensaje es solo texto: se quitan los
 * controles (ESC incluido, para que no pueda mover el cursor ni pintar) y
 * nunca se ejecuta. La clave de la consola remota no se guarda en el
 * diario ni en el buzón aunque se escriba (sale ««clave»»), y la línea de
 * arranque (cmdline.txt) no se escribe entera en ninguna parte.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "red.h"

#define MENSAJES       32
#define MENSAJE_LARGO  200	/* octetos de texto (la línea de la consola da menos) */
#define DIARIO_LINEAS  200
#define DIARIO_LARGO   160
#define MARCO_ANCHO    64	/* columnas del recuadro (cabe en 640 x 480: 78) */
#define MARCO_TEXTO    (MARCO_ANCHO - 4)

typedef struct {
	u64 s;			/* segundo desde el encendido */
	u8 red;			/* 0: la pantalla; 1: la consola remota */
	u8 entregado;		/* el de la pantalla, ¿lo ha visto la remota? */
	char ip[16];
	char t[MENSAJE_LARGO];
} Mensaje;

static Mensaje buzon[MENSAJES];
static int buzon_n, buzon_sig;	/* cuántos hay; dónde va el siguiente */

typedef struct {
	u64 s;
	char t[DIARIO_LARGO];
} Linea;

static Linea diario[DIARIO_LINEAS];
static int diario_n, diario_sig;
int diario_captura;		/* consola.c: 1 mientras una orden de la pantalla contesta */
static char cap[DIARIO_LARGO];
static int cap_n, cap_esc;

/* ---- texto ---- */

/* octetos de la letra UTF-8 que empieza en p (1 si no es válida) */
static int letra_largo(const u8 *p)
{
	if (*p < 0x80)
		return 1;
	int f = *p >= 0xF0 ? 3 : *p >= 0xE0 ? 2 : *p >= 0xC2 ? 1 : 0;
	if (!f || *p > 0xF4)
		return -1;
	for (int i = 1; i <= f; i++)
		if ((p[i] & 0xC0) != 0x80)
			return -1;
	return f + 1;
}

/* copia s en d (n octetos con el cero) solo con letras que se ven: sin
 * controles C0 ni C1 ni DEL (nada de ESC), UTF-8 bien formado, sin cortar
 * una letra por la mitad y sin espacios a los lados */
static void limpia(char *d, int n, const char *s)
{
	const u8 *p = (const u8 *)s;
	int k = 0;
	while (*p == ' ')
		p++;
	while (*p) {
		int l = letra_largo(p);
		if (l < 0) {
			p++;
			continue;
		}
		if (l == 1 && (*p < 0x20 || *p == 0x7F)) {
			p++;
			continue;
		}
		if (l == 2 && p[0] == 0xC2 && p[1] < 0xA0) {	/* U+0080..U+009F */
			p += 2;
			continue;
		}
		if (k + l > n - 1)
			break;
		for (int i = 0; i < l; i++)
			d[k++] = (char)p[i];
		p += l;
	}
	while (k > 0 && d[k - 1] == ' ')
		k--;
	d[k] = 0;
}

static int letras(const char *s)
{
	int n = 0;
	for (const u8 *p = (const u8 *)s; *p; p++)
		if ((*p & 0xC0) != 0x80)
			n++;
	return n;
}

static void hace(char *b, int n, u64 s)
{
	u64 ahora = segundos_encendido();
	u64 d = ahora > s ? ahora - s : 0;
	if (d >= 86400)
		formato(b, n, "hace %lu d %02lu:%02lu:%02lu", d / 86400, (d / 3600) % 24, (d / 60) % 60, d % 60);
	else
		formato(b, n, "hace %02lu:%02lu:%02lu", d / 3600, (d / 60) % 60, d % 60);
}

/* ---- el diario ---- */

void diario_apunta(const char *s)
{
	char b[DIARIO_LARGO];
	const char *p = s;
	for (;;) {
		/* una línea (hasta \n): limpia, sin la clave, al anillo */
		char l[DIARIO_LARGO * 2];
		int k = 0;
		while (*p && *p != '\n') {
			if (k < (int)sizeof l - 1)
				l[k++] = *p;
			p++;
		}
		l[k] = 0;
		/* D-1: la clave se tapa ANTES de cortar la línea a 159 octetos
		 * (limpia); y, por si acaso, si lo que queda acaba en el comienzo
		 * de la clave (4 letras o más), ese final se quita */
		remoto_tapa_clave(l, sizeof l);
		limpia(b, sizeof b, l);
		int cola = remoto_cola_clave(b, (int)largo(b), 4);
		if (cola)
			b[largo(b) - (usize)cola] = 0;
		if (b[0]) {
			Linea *d = &diario[diario_sig];
			d->s = segundos_encendido();
			memcpy(d->t, b, sizeof d->t);
			diario_sig = (diario_sig + 1) % DIARIO_LINEAS;
			if (diario_n < DIARIO_LINEAS)
				diario_n++;
		}
		memset(l, 0, sizeof l);
		if (!*p)
			break;
		p++;
	}
	memset(b, 0, sizeof b);
}

static void cap_vacia(void)
{
	cap[cap_n] = 0;
	if (cap_n)
		diario_apunta(cap);
	cap_n = 0;
	memset(cap, 0, sizeof cap);
}

/* lo que contesta una orden en la consola de la pantalla, letra a letra:
 * sin las secuencias ESC [ … ni \r ni \b (la edición de la línea) */
void diario_letra(char ch)
{
	u8 c = (u8)ch;
	if (cap_esc == 1) {
		cap_esc = c == '[' ? 2 : 0;
		return;
	}
	if (cap_esc == 2) {
		if (c >= 0x40 && c <= 0x7E)
			cap_esc = 0;
		return;
	}
	if (c == 0x1B) {
		cap_esc = 1;
		return;
	}
	if (c == '\n') {
		cap_vacia();
		return;
	}
	if (c < 0x20 || c == 0x7F)
		return;
	if (cap_n >= DIARIO_LARGO - 1) {
		/* la línea no cabe: se parte y sigue. D-1 (0.0.7): antes de partir
		 * se tapa la clave si está entera, y lo del final que sea el
		 * COMIENZO de la clave se lleva a la línea siguiente (si no, la
		 * clave quedaría en dos trozos, sin tapar). Tampoco se corta una
		 * letra UTF-8 por la mitad. */
		char resto[68];
		cap[cap_n] = 0;
		remoto_tapa_clave(cap, sizeof cap);
		cap_n = (int)largo(cap);
		int r = remoto_cola_clave(cap, cap_n, 1);
		if (!r) {
			int k = cap_n;
			while (k > 0 && ((u8)cap[k - 1] & 0xC0) == 0x80)
				k--;
			if (k > 0 && (u8)cap[k - 1] >= 0xC0) {
				u8 p = (u8)cap[k - 1];
				int quiere = p >= 0xF0 ? 4 : p >= 0xE0 ? 3 : 2;
				if (cap_n - (k - 1) < quiere)
					r = cap_n - (k - 1);	/* a medias: a la siguiente */
			}
		}
		if (r > (int)sizeof resto)
			r = 0;
		memcpy(resto, cap + cap_n - r, (usize)r);
		cap_n -= r;
		cap_vacia();
		memcpy(cap, resto, (usize)r);
		cap_n = r;
		memset(resto, 0, sizeof resto);
	}
	cap[cap_n++] = (char)c;
}

void diario_fin(void)
{
	cap_esc = 0;
	cap_vacia();
}

/* ---- el buzón de mensajes ---- */

static Mensaje *guarda(const char *t, int red, const char *ip)
{
	Mensaje *m = &buzon[buzon_sig];
	memset(m, 0, sizeof *m);
	m->s = segundos_encendido();
	m->red = (u8)red;
	m->entregado = (u8)red;
	formato(m->ip, sizeof m->ip, "%s", ip);
	formato(m->t, sizeof m->t, "%s", t);
	buzon_sig = (buzon_sig + 1) % MENSAJES;
	if (buzon_n < MENSAJES)
		buzon_n++;
	return m;
}

/* una fila del recuadro: «| texto… |», con el texto a lo ancho (el marco,
 * con letras ASCII: la letra 8x16 de la familia no tiene las de caja) */
static int fila(char *b, int n, const char *t)
{
	int k = formato(b, n, "\x1b[7m| %s", t);
	for (int i = letras(t); i < MARCO_TEXTO && k < n - 4; i++)
		b[k++] = ' ';
	b[k] = 0;
	k += formato(b + k, n - k, " |\x1b[0m\n");
	return k;
}

/* la raya de arriba o de abajo: «+- título ---+» o «+- pie ---+» */
static int raya(char *b, int n, const char *esq_i, const char *t, const char *esq_d)
{
	int k = formato(b, n, "\x1b[7m%s- %s ", esq_i, t);
	for (int i = 3 + letras(t) + 1; i < MARCO_ANCHO - 1 && k < n - 12; i++)
		b[k++] = '-';
	k += formato(b + k, n - k, "%s\x1b[0m\n", esq_d);
	return k;
}

/* el recuadro entero (sin el último \n, que pone consola_aviso) */
static void recuadro(char *b, int n, const char *titulo, const char *t, const char *pie)
{
	int k = raya(b, n, "+", titulo, "+");
	const char *p = t;
	while (*p && k < n - 200) {
		/* hasta MARCO_TEXTO letras, cortando por un espacio si lo hay */
		const char *q = p, *corte = 0;
		int l = 0;
		while (*q && l < MARCO_TEXTO) {
			if (*q == ' ')
				corte = q;
			q++;
			while (((u8)*q & 0xC0) == 0x80)
				q++;
			l++;
		}
		if (*q && corte && corte > p)
			q = corte;
		char trozo[MARCO_TEXTO * 4 + 1];
		int m = (int)(q - p);
		memcpy(trozo, p, (usize)m);
		trozo[m] = 0;
		k += fila(b + k, n - k, trozo);
		p = q;
		while (*p == ' ')
			p++;
	}
	k += raya(b + k, n - k, "+", pie, "+");
	if (k > 0 && b[k - 1] == '\n')
		b[k - 1] = 0;
}

/* la orden «mensaje»: con_actual dice de qué lado viene */
void charla_mensaje(const char *crudo)
{
	char t[MENSAJE_LARGO], b[2400], tit[64], ip[20];
	limpia(t, sizeof t, crudo);
	remoto_tapa_clave(t, sizeof t);
	if (!t[0]) {
		con_dice("Escriba «mensaje» y el texto; por ejemplo:  mensaje hola, ¿me ves?");
		return;
	}
	if (con_actual->remota) {
		remoto_ip(ip, sizeof ip);
		guarda(t, 1, ip);
		formato(tit, sizeof tit, "MENSAJE REMOTO (%s)", ip);
		recuadro(b, sizeof b, tit, t, "para contestar: mensaje <texto>");
		consola_aviso_crudo(&con_serie, b);
		formato(b, sizeof b, "Mensaje remoto (%s): %s", ip, t);
		diario_apunta(b);
		terminal_refresca();
		con_dice("Mensaje puesto en la pantalla de la Pi (y guardado: «mensajes»).");
		return;
	}
	Mensaje *m = guarda(t, 0, "");
	if (remoto_conectado()) {
		remoto_ip(ip, sizeof ip);
		recuadro(b, sizeof b, "MENSAJE DE LA PANTALLA", t, "para contestar: mensaje <texto>");
		remoto_aviso(b);
		m->entregado = 1;
		con_dice("Mensaje enviado a la consola remota (%s), y guardado («mensajes»).", ip);
	} else
		con_dice("Guardado: no hay nadie en la consola remota; lo verá al entrar («mensajes»).");
	memset(b, 0, sizeof b);
}

void charla_mensajes(void)
{
	int cap_antes = diario_captura;
	diario_captura = 0;		/* lo que ya está guardado, no otra vez al diario */
	if (!buzon_n) {
		con_dice("No hay mensajes. Para mandar uno:  mensaje <texto>");
	} else {
		con_dice("Mensajes (los %d últimos; caben %d; el más nuevo, abajo):", buzon_n, MENSAJES);
		for (int i = 0; i < buzon_n; i++) {
			Mensaje *m = &buzon[(buzon_sig - buzon_n + i + MENSAJES) % MENSAJES];
			char h[32], o[32];
			hace(h, sizeof h, m->s);
			if (m->red)
				formato(o, sizeof o, "red (%s)", m->ip);
			else
				formato(o, sizeof o, "pantalla");
			con_dice("  %s  %-20s %s", h, o, m->t);
			if (con_actual->remota)
				m->entregado = 1;
		}
	}
	diario_captura = cap_antes;
}

/* cuántos de la pantalla no ha visto aún la remota (al entrar) */
int charla_sin_leer(void)
{
	int k = 0;
	for (int i = 0; i < buzon_n; i++) {
		Mensaje *m = &buzon[(buzon_sig - buzon_n + i + MENSAJES) % MENSAJES];
		if (!m->red && !m->entregado)
			k++;
	}
	return k;
}

void charla_diario(int narg, char **arg)
{
	int n = 30;
	if (narg > 1) {
		n = 0;
		for (const char *p = arg[1]; *p; p++) {
			if (*p < '0' || *p > '9') {
				con_dice("Escriba «diario» o «diario N» (N, de 1 a %d líneas).", DIARIO_LINEAS);
				return;
			}
			if (n < 10000)
				n = n * 10 + (*p - '0');
		}
		if (n < 1)
			n = 1;
	}
	if (n > DIARIO_LINEAS)
		n = DIARIO_LINEAS;
	int cap_antes = diario_captura;
	diario_captura = 0;		/* el diario no se apunta a sí mismo */
	if (!diario_n)
		con_dice("El diario está vacío: en la consola de la pantalla aún no ha pasado nada.");
	else {
		if (n > diario_n)
			n = diario_n;
		con_dice("Diario de la consola de la pantalla (las %d últimas de %d líneas; caben %d):",
			 n, diario_n, DIARIO_LINEAS);
		for (int i = diario_n - n; i < diario_n; i++) {
			Linea *d = &diario[(diario_sig - diario_n + i + DIARIO_LINEAS) % DIARIO_LINEAS];
			char h[32];
			hace(h, sizeof h, d->s);
			con_dice("  %s  %s", h, d->t);
		}
	}
	diario_captura = cap_antes;
}
