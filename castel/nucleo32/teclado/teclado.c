/* teclado.c - (TABLETA) TECLADO.BIN, el teclado en pantalla de
 * Hispa-Pentium: sale solo al tocar un campo de texto (si no hay un teclado
 * de verdad) y se va al terminar. Diseño propio:
 *
 *   - la distribución española QWERTY con la Ñ, teclas grandes (unos 10 mm
 *     de alto en una pantalla de 10 pulgadas), Mayús (una vez; dos seguidas,
 *     fijas: «BLOQ»), los números y los signos en otras dos páginas, la @ y
 *     la \ en la de las letras (abajo, a la vista) y los acentos manteniendo
 *     la tecla (a: á à ä â; e: é è ë ê €; n: ñ; c: ç; ?: ¿; !: ¡...);
 *   - encima, la barra de las palabras: tres propuestas grandes (completar
 *     la palabra y corregirla, con el corrector de Pluma: oficina/comun/
 *     orto.c y orto_usuario.c, el mismo DICCIO.DAT y el mismo PROPIAS.TXT);
 *     tocar una la pone con un espacio. Y a la derecha, «Ocultar»;
 *   - la corrección automática, solo de lo muy seguro (al pulsar el espacio
 *     o un signo): dos letras vecinas trocadas («qeu» -> «que»), solo las
 *     tildes («telefono» -> «teléfono») o una sola propuesta. Lo que lleva
 *     mayúsculas por dentro («aÑo») o cifras, nunca. Se deshace con la
 *     tecla de borrar justo después o tocando «Deshacer» en la barra: la
 *     palabra se queda como estaba y se aprende (PROPIAS.TXT);
 *   - la mayúscula al empezar una frase y el doble espacio: punto y espacio.
 *   Todo eso se apaga en Configuración > Forma de uso (el corrector y la
 *   corrección automática).
 *
 * Nada depende solo del color: Mayús puesta va rellena, con borde grueso y
 * «MAYÚS» (o «BLOQ»); la tecla pulsada se ve más oscura y con borde.
 * El núcleo (tecladop.cas) dice dónde está el campo y si hay un teclado de
 * verdad, y mete lo que se teclea en su cola (la llamada 262).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"
#include "orto.h"
#include "orto_usuario.h"
#include "tp.h"
#include "teclado.h"

const char ofi_programa[] = "TECLADO.BIN";

/* ---- las teclas ---- */
enum { K_LETRA, K_MAYUS, K_BORRA, K_INTRO, K_ESPACIO, K_NUM, K_ABC, K_SIM, K_IZQ, K_DER, K_TAB, K_TAB_ATRAS };

typedef struct {
	const char *et;		/* lo que se ve (UTF-8) */
	const char *nombre;	/* el de las pruebas (por el puerto serie) */
	int clase;
	u32 c;			/* la letra (Unicode) */
	int ancho;		/* en décimas de una tecla normal */
	const char *variantes;	/* manteniendo la tecla (UTF-8, sin separar) */
} tecla_def;

#define FILAS 4
#define MAX_FILA 12

static const tecla_def letras_[FILAS][MAX_FILA] = {
	{ { "q", "q", K_LETRA, 'q', 10, 0 }, { "w", "w", K_LETRA, 'w', 10, 0 }, { "e", "e", K_LETRA, 'e', 10, "\xc3\xa9\xc3\xa8\xc3\xab\xc3\xaa\xe2\x82\xac" },
	  { "r", "r", K_LETRA, 'r', 10, 0 }, { "t", "t", K_LETRA, 't', 10, 0 }, { "y", "y", K_LETRA, 'y', 10, 0 },
	  { "u", "u", K_LETRA, 'u', 10, "\xc3\xba\xc3\xbc\xc3\xb9\xc3\xbb" }, { "i", "i", K_LETRA, 'i', 10, "\xc3\xad\xc3\xaf\xc3\xac\xc3\xae" },
	  { "o", "o", K_LETRA, 'o', 10, "\xc3\xb3\xc3\xb2\xc3\xb6\xc3\xb4\xc2\xba" }, { "p", "p", K_LETRA, 'p', 10, 0 }, { 0 } },
	{ { "a", "a", K_LETRA, 'a', 10, "\xc3\xa1\xc3\xa0\xc3\xa4\xc3\xa2\xc2\xaa" }, { "s", "s", K_LETRA, 's', 10, 0 }, { "d", "d", K_LETRA, 'd', 10, 0 },
	  { "f", "f", K_LETRA, 'f', 10, 0 }, { "g", "g", K_LETRA, 'g', 10, 0 }, { "h", "h", K_LETRA, 'h', 10, 0 },
	  { "j", "j", K_LETRA, 'j', 10, 0 }, { "k", "k", K_LETRA, 'k', 10, 0 }, { "l", "l", K_LETRA, 'l', 10, 0 },
	  { "\xc3\xb1", "enye", K_LETRA, 0xF1, 10, 0 }, { 0 } },
	{ { "May\xc3\xbas", "mayus", K_MAYUS, 0, 15, 0 }, { "z", "z", K_LETRA, 'z', 10, 0 }, { "x", "x", K_LETRA, 'x', 10, 0 },
	  { "c", "c", K_LETRA, 'c', 10, "\xc3\xa7" }, { "v", "v", K_LETRA, 'v', 10, 0 }, { "b", "b", K_LETRA, 'b', 10, 0 },
	  { "n", "n", K_LETRA, 'n', 10, "\xc3\xb1" }, { "m", "m", K_LETRA, 'm', 10, 0 }, { "Borrar", "borra", K_BORRA, 0, 15, 0 }, { 0 } },
	{ { "123", "num", K_NUM, 0, 14, 0 }, { "@", "arroba", K_LETRA, '@', 10, 0 }, { "\\", "barra", K_LETRA, '\\', 10, "|" },
	  { "espacio", "esp", K_ESPACIO, ' ', 36, 0 }, { ",", "coma", K_LETRA, ',', 10, ";" }, { ".", "punto", K_LETRA, '.', 10, ":\xe2\x80\xa6" },
	  { "Intro", "intro", K_INTRO, 0, 16, 0 }, { 0 } },
};

static const tecla_def numeros_[FILAS][MAX_FILA] = {
	{ { "1", "1", K_LETRA, '1', 10, 0 }, { "2", "2", K_LETRA, '2', 10, 0 }, { "3", "3", K_LETRA, '3', 10, 0 }, { "4", "4", K_LETRA, '4', 10, 0 },
	  { "5", "5", K_LETRA, '5', 10, 0 }, { "6", "6", K_LETRA, '6', 10, 0 }, { "7", "7", K_LETRA, '7', 10, 0 }, { "8", "8", K_LETRA, '8', 10, 0 },
	  { "9", "9", K_LETRA, '9', 10, 0 }, { "0", "0", K_LETRA, '0', 10, 0 }, { 0 } },
	{ { "@", "arroba", K_LETRA, '@', 10, 0 }, { "#", "almohadilla", K_LETRA, '#', 10, 0 }, { "\xe2\x82\xac", "euro", K_LETRA, 0x20AC, 10, "$" },
	  { "%", "porciento", K_LETRA, '%', 10, 0 }, { "&", "y", K_LETRA, '&', 10, 0 }, { "-", "guion", K_LETRA, '-', 10, "_" },
	  { "+", "mas", K_LETRA, '+', 10, 0 }, { "(", "abre", K_LETRA, '(', 10, 0 }, { ")", "cierra", K_LETRA, ')', 10, 0 },
	  { "/", "divide", K_LETRA, '/', 10, 0 }, { 0 } },
	{ { "#+=", "sim", K_SIM, 0, 15, 0 }, { "*", "por", K_LETRA, '*', 10, 0 }, { "\"", "comillas", K_LETRA, '"', 10, "\xc2\xab\xc2\xbb" },
	  { "'", "apostrofo", K_LETRA, '\'', 10, 0 }, { ":", "dospuntos", K_LETRA, ':', 10, 0 }, { ";", "puntoycoma", K_LETRA, ';', 10, 0 },
	  { "!", "exclama", K_LETRA, '!', 10, "\xc2\xa1" }, { "?", "pregunta", K_LETRA, '?', 10, "\xc2\xbf" }, { "Borrar", "borra", K_BORRA, 0, 15, 0 }, { 0 } },
	{ { "ABC", "abc", K_ABC, 0, 14, 0 }, { "\\", "barra", K_LETRA, '\\', 10, "|" }, { "_", "subraya", K_LETRA, '_', 10, 0 },
	  { "espacio", "esp", K_ESPACIO, ' ', 36, 0 }, { ",", "coma", K_LETRA, ',', 10, 0 }, { ".", "punto", K_LETRA, '.', 10, 0 },
	  { "Intro", "intro", K_INTRO, 0, 16, 0 }, { 0 } },
};

static const tecla_def signos_[FILAS][MAX_FILA] = {
	{ { "~", "tilde", K_LETRA, '~', 10, 0 }, { "|", "palo", K_LETRA, '|', 10, 0 }, { "^", "circunflejo", K_LETRA, '^', 10, 0 },
	  { "`", "grave", K_LETRA, '`', 10, 0 }, { "{", "abrellave", K_LETRA, '{', 10, 0 }, { "}", "cierrallave", K_LETRA, '}', 10, 0 },
	  { "[", "abrecorchete", K_LETRA, '[', 10, 0 }, { "]", "cierracorchete", K_LETRA, ']', 10, 0 }, { "<", "menor", K_LETRA, '<', 10, 0 },
	  { ">", "mayor", K_LETRA, '>', 10, 0 }, { 0 } },
	{ { "\xc2\xa1", "abreexclama", K_LETRA, 0xA1, 10, 0 }, { "\xc2\xbf", "abrepregunta", K_LETRA, 0xBF, 10, 0 },
	  { "\xc2\xba", "ordinal", K_LETRA, 0xBA, 10, 0 }, { "\xc2\xaa", "ordinala", K_LETRA, 0xAA, 10, 0 }, { "$", "dolar", K_LETRA, '$', 10, 0 },
	  { "\xc2\xb0", "grados", K_LETRA, 0xB0, 10, 0 }, { "\xc2\xab", "abrecomillas", K_LETRA, 0xAB, 10, 0 },
	  { "\xc2\xbb", "cierracomillas", K_LETRA, 0xBB, 10, 0 }, { "=", "igual", K_LETRA, '=', 10, 0 }, { "\xc3\xa7", "cedilla", K_LETRA, 0xE7, 10, 0 }, { 0 } },
	{ { "123", "num", K_NUM, 0, 15, 0 }, { "\xe2\x97\x80", "izq", K_IZQ, 0, 15, 0 }, { "\xe2\x96\xb6", "der", K_DER, 0, 15, 0 },
	  { "Tab", "tab", K_TAB, 0, 12, 0 }, { "\xe2\x97\x80Tab", "tabatras", K_TAB_ATRAS, 0, 12, 0 },	/* (TAB, 0.8.19) el completado de la Consola */
	  { "\xc2\xb7", "punto_medio", K_LETRA, 0xB7, 10, 0 }, { "\xc2\xbd", "medio", K_LETRA, 0xBD, 10, 0 }, { "Borrar", "borra", K_BORRA, 0, 15, 0 }, { 0 } },
	{ { "ABC", "abc", K_ABC, 0, 14, 0 }, { "@", "arroba", K_LETRA, '@', 10, 0 }, { "\\", "barra", K_LETRA, '\\', 10, 0 },
	  { "espacio", "esp", K_ESPACIO, ' ', 36, 0 }, { ",", "coma", K_LETRA, ',', 10, 0 }, { ".", "punto", K_LETRA, '.', 10, 0 },
	  { "Intro", "intro", K_INTRO, 0, 16, 0 }, { 0 } },
};

/* ---- lo que se ve ahora ---- */
typedef struct {
	const tecla_def *d;
	int x, y, an, al;
} tecla_puesta;

#define MAX_PUESTAS (FILAS * MAX_FILA)
static tecla_puesta puestas[MAX_PUESTAS];
static int n_puestas;
static int pagina;		/* 0 letras, 1 números, 2 signos */
static int mayus;		/* 0 no, 1 una vez, 2 fijas */
static int mayus_sola;		/* la puso el teclado (al empezar una frase) */
static int an_v, al_v;		/* lo que mide la ventana */
static int alto_tecla, alto_barra_s, hueco;
static int letra_t;
static int tam_letra, tam_barra;	/* en cuartos de punto */
static int cara, cara_n;
static int pulsada = -1;	/* la tecla que se ve pulsada */
static u32 pulsada_hasta;

/* las variantes (manteniendo una tecla) */
static u32 var_c[8];
static int n_var, var_x, var_y, var_an, var_al, var_de = -1;

/* ---- la palabra que se escribe y el corrector ---- */
static u32 pal[ORTO_LARGO + 1];
static u32 n_pal;
static u32 antes1, antes2;	/* las dos últimas letras tecleadas */
static int corrector = 1, autocorrige = 1;
static u32 sug[3][ORTO_LARGO + 1];
static int n_sug;
static int sug_x[4], sug_an[4];
/* la última corrección automática (para deshacerla) */
static u32 corr_de[ORTO_LARGO + 1], corr_a[ORTO_LARGO + 1];
static u32 n_corr_de, n_corr_a, corr_sep;
static int hay_corr;

/* lo tecleado (en las pruebas del anfitrión, lo que llega al «campo») */
static void dice_tecla(u32 k)
{
	tp_teclea(k);
}

static void teclea_u(u32 u)
{
	dice_tecla(a437(u));
}

static void borra_n(u32 n)
{
	while (n--)
		dice_tecla(TP_RETROCESO);
}

static void teclea_pal(const u32 *p, u32 n)
{
	u32 i;

	for (i = 0; i < n; i++)
		teclea_u(p[i]);
}

static int es_de_palabra(u32 c)
{
	return orto_de_palabra(c);
}

static u32 u32_n(const u32 *p)
{
	u32 n = 0;

	while (p[n])
		n++;
	return n;
}

/* ---- las propuestas ---- */
static void propone(void)
{
	u32 t[ORTO_SUG][ORTO_LARGO + 1];
	int m, k, j;

	n_sug = 0;
	if (!corrector || !orto_hay() || n_pal < 1 || hay_corr)
		return;
	if (n_pal >= 2 && !orto_bien(pal, n_pal)) {
		m = orto_sugiere(pal, n_pal, t, 3);
		for (k = 0; k < m && n_sug < 3; k++) {
			memcpy(sug[n_sug], t[k], sizeof sug[0]);
			n_sug++;
		}
	}
	m = orto_completa(pal, n_pal, t, 3);
	for (k = 0; k < m && n_sug < 3; k++) {
		for (j = 0; j < n_sug; j++)
			if (u32_n(sug[j]) == u32_n(t[k]) && !memcmp(sug[j], t[k], u32_n(t[k]) * 4))
				break;
		if (j < n_sug)
			continue;
		memcpy(sug[n_sug], t[k], sizeof sug[0]);
		n_sug++;
	}
}

/* ¿son la misma palabra con dos letras vecinas trocadas? */
static int trocadas(const u32 *a, u32 na, const u32 *b, u32 nb)
{
	u32 i, d = 0, p = 0;

	if (na != nb || na < 2)
		return 0;
	for (i = 0; i < na; i++)
		if (minuscula(a[i]) != minuscula(b[i])) {
			if (!d)
				p = i;
			d++;
		}
	return d == 2 && p + 1 < na && minuscula(a[p]) == minuscula(b[p + 1]) && minuscula(a[p + 1]) == minuscula(b[p]);
}

/* ¿solo cambian las tildes? */
static int solo_tildes(const u32 *a, u32 na, const u32 *b, u32 nb)
{
	u32 i;

	if (na != nb)
		return 0;
	for (i = 0; i < na; i++)
		if (sin_tilde(minuscula(a[i])) != sin_tilde(minuscula(b[i])))
			return 0;
	return 1;
}

/* ¿mayúsculas por dentro, o cifras? (eso no se toca) */
static int rara(const u32 *p, u32 n)
{
	u32 i;

	for (i = 0; i < n; i++) {
		if (p[i] >= '0' && p[i] <= '9')
			return 1;
		if (i > 0 && mayuscula(p[i]) == p[i] && minuscula(p[i]) != p[i])
			return 1;
	}
	return 0;
}

/* la corrección muy segura de la palabra (en *a); 1 si la hay */
int tk_segura(const u32 *p, u32 n, u32 *a)
{
	u32 t[ORTO_SUG][ORTO_LARGO + 1];
	int m, k;

	if (!orto_hay() || n < 3 || rara(p, n) || orto_bien(p, n))
		return 0;
	m = orto_sugiere(p, n, t, ORTO_SUG);
	if (m <= 0)
		return 0;
	for (k = 0; k < m && k < 3; k++) {
		u32 nk = u32_n(t[k]);

		if (trocadas(p, n, t[k], nk) || solo_tildes(p, n, t[k], nk) || m == 1) {
			memcpy(a, t[k], (nk + 1) * 4);
			return 1;
		}
	}
	return 0;
}

/* antes de un espacio o un signo: la corrección automática, si es segura */
static void corrige(u32 sep)
{
	u32 a[ORTO_LARGO + 1];

	hay_corr = 0;
	if (!corrector || !autocorrige || n_pal < 3)
		return;
	if (!tk_segura(pal, n_pal, a))
		return;
	borra_n(n_pal);
	teclea_pal(a, u32_n(a));
	memcpy(corr_de, pal, (n_pal + 1) * 4);
	n_corr_de = n_pal;
	memcpy(corr_a, a, (u32_n(a) + 1) * 4);
	n_corr_a = u32_n(a);
	corr_sep = sep;
	hay_corr = 1;
	{
		char *x = utf8_de_u32(corr_de, n_corr_de), *y = utf8_de_u32(corr_a, n_corr_a);

		dice("teclado: corrige %s -> %s", x ? x : "?", y ? y : "?");
		so_suelta(x);
		so_suelta(y);
	}
}

/* deshacer la corrección (con la tecla de borrar o con «Deshacer»): la
 * palabra como estaba, y se aprende (no se vuelve a corregir) */
static void deshace(int con_sep)
{
	const char *e;
	char *x;

	if (!hay_corr)
		return;
	borra_n(n_corr_a + 1);
	teclea_pal(corr_de, n_corr_de);
	if (con_sep)
		teclea_u(corr_sep);
	orto_aprende(corr_de, n_corr_de, &e);
	x = utf8_de_u32(corr_de, n_corr_de);
	dice("teclado: deshecho: %s (aprendida%s%s)", x ? x : "?", e ? ": no se ha podido guardar: " : "", e ? e : "");
	so_suelta(x);
	hay_corr = 0;
	if (con_sep) {
		n_pal = 0;
		antes1 = corr_sep;
	} else {
		memcpy(pal, corr_de, (n_corr_de + 1) * 4);
		n_pal = n_corr_de;
		antes1 = corr_de[n_corr_de - 1];
	}
}

/* ¿empieza una frase? */
static int empieza_frase(void)
{
	return (antes1 == ' ' && (antes2 == '.' || antes2 == '?' || antes2 == '!')) || antes1 == '\n' || antes1 == 0;
}

static void mira_mayus_sola(void)
{
	if (!corrector)
		return;
	if (mayus == 0 && empieza_frase()) {
		mayus = 1;
		mayus_sola = 1;
	} else if (mayus == 1 && mayus_sola && !empieza_frase()) {
		mayus = 0;
		mayus_sola = 0;
	}
}

/* una letra (o signo) tecleada */
static void letra(u32 c)
{
	if (mayus && c < 0x10000)
		c = mayuscula(c);
	if (es_de_palabra(c)) {
		if (n_pal < ORTO_LARGO)
			pal[n_pal++] = c;
		pal[n_pal] = 0;
		hay_corr = 0;
		teclea_u(c);
	} else {
		/* el doble espacio: punto y espacio */
		if (c == ' ' && corrector && antes1 == ' ' && es_de_palabra(antes2)) {
			borra_n(1);
			teclea_u('.');
			teclea_u(' ');
			antes2 = '.';
			antes1 = ' ';
			n_pal = 0;
			hay_corr = 0;
			if (mayus == 1)
				mayus = 0;
			mira_mayus_sola();
			propone();
			return;
		}
		if (n_pal > 0)
			corrige(c);
		else
			hay_corr = 0;
		n_pal = 0;
		pal[0] = 0;
		teclea_u(c);
	}
	antes2 = antes1;
	antes1 = c;
	if (mayus == 1) {
		mayus = 0;
		mayus_sola = 0;
	}
	mira_mayus_sola();
	propone();
}

static void borra(void)
{
	if (hay_corr) {
		deshace(0);
		propone();
		return;
	}
	dice_tecla(TP_RETROCESO);
	if (n_pal > 0) {
		n_pal--;
		pal[n_pal] = 0;
		antes1 = n_pal ? pal[n_pal - 1] : ' ';
	} else {
		antes1 = antes2;
		antes2 = 0;
	}
	propone();
}

/* tocar una propuesta: la palabra (en lugar de lo tecleado) y un espacio */
static void elige_propuesta(int k)
{
	if (hay_corr && k == 0) {
		deshace(1);
		propone();
		return;
	}
	if (k < 0 || k >= n_sug)
		return;
	{
		char *x = utf8_de_u32(sug[k], u32_n(sug[k]));

		dice("teclado: propuesta %s", x ? x : "?");
		so_suelta(x);
	}
	borra_n(n_pal);
	teclea_pal(sug[k], u32_n(sug[k]));
	teclea_u(' ');
	antes2 = sug[k][u32_n(sug[k]) - 1];
	antes1 = ' ';
	n_pal = 0;
	pal[0] = 0;
	hay_corr = 0;
	if (mayus == 1)
		mayus = 0;
	mira_mayus_sola();
	propone();
}

/* un campo nuevo: se empieza (con mayúscula, si se ayuda) */
void tk_campo_nuevo(void)
{
	n_pal = 0;
	pal[0] = 0;
	antes1 = antes2 = 0;
	hay_corr = 0;
	n_var = 0;
	if (mayus != 2) {
		mayus = 0;
		mayus_sola = 0;
	}
	pagina = 0;
	mira_mayus_sola();
	propone();
}

void tk_ajustes(int corr, int auto_)
{
	corrector = corr;
	autocorrige = auto_;
	if (!corrector && mayus_sola) {
		mayus = 0;
		mayus_sola = 0;
	}
}

/* ---- la medida y el dibujo ---- */
static const tecla_def (*pag_de(int p))[MAX_FILA]
{
	return p == 1 ? numeros_ : p == 2 ? signos_ : letras_;
}

/* lo que mide el teclado para una pantalla de an x al */
int tk_alto(int an, int al, int letra)
{
	int corto = an < al ? an : al;
	int u = corto * 15 / 136, k;

	if (u < 48)
		u = 48;
	k = u * (8 + letra * 2) / 12;	/* el alto de una tecla: unos 10 mm, más con la letra grande */
	if (k * FILAS + k * 4 / 5 + 8 > al * 45 / 100)
		k = (al * 45 / 100 - 8) * 5 / (FILAS * 5 + 4);
	return k * FILAS + k * 4 / 5 + 8;
}

static int geometria;		/* sube cuando cambia dónde están las teclas */

int tk_geometria(void)
{
	return geometria;
}

static void coloca(void)
{
	const tecla_def (*p)[MAX_FILA] = pag_de(pagina);
	int f, i, x, y, w, total;

	n_puestas = 0;
	geometria++;
	y = alto_barra_s + 4;
	for (f = 0; f < FILAS; f++) {
		total = 0;
		for (i = 0; p[f][i].et; i++)
			total += p[f][i].ancho;
		w = (an_v - 2 * hueco) * 10 / (total < 100 ? 100 : total);	/* el ancho de una tecla normal */
		x = (an_v - w * total / 10) / 2;
		for (i = 0; p[f][i].et; i++) {
			tecla_puesta *t = &puestas[n_puestas++];

			t->d = &p[f][i];
			t->x = x;
			t->y = y;
			t->an = w * p[f][i].ancho / 10;
			t->al = alto_tecla;
			x += t->an;
		}
		y += alto_tecla;
	}
}

/* la barra de las propuestas: tres y «Ocultar» */
static void coloca_barra(void)
{
	int ow = an_v / 7, w, k;

	if (ow < alto_barra_s * 2)
		ow = alto_barra_s * 2;
	sug_x[3] = an_v - ow;
	sug_an[3] = ow;
	w = (an_v - ow) / 3;
	for (k = 0; k < 3; k++) {
		sug_x[k] = k * w;
		sug_an[k] = w;
	}
}

/* lo que mide la ventana y la letra */
void tk_prepara(int an, int al, int letra)
{
	int total;

	letras_inicia();
	cara = letra_cara(FAM_SANS, 0, 0, NULL);
	cara_n = letra_cara(FAM_SANS, 1, 0, NULL);
	letra_t = letra;
	total = tk_alto(an, al, letra);
	alto_tecla = (total - 8) * 5 / (FILAS * 5 + 4);
	alto_barra_s = total - 8 - alto_tecla * FILAS;
	an_v = an;
	al_v = total;
	hueco = 4;
	tam_letra = alto_tecla * 4 * 42 / 100;
	tam_barra = alto_barra_s * 4 * 46 / 100;
	coloca();
	coloca_barra();
}

int tk_alto_ventana(void)
{
	return al_v;
}

static const char *etiqueta(const tecla_def *d, char *b)
{
	if (d->clase == K_LETRA && mayus && d->c < 0x10000 && pagina == 0) {
		u32 u;

		utf8_lee((const u8 *)d->et, largo(d->et), &u);
		b[utf8_pon(mayuscula(u), b)] = 0;
		return b;
	}
	if (d->clase == K_MAYUS && mayus == 2)
		return "BLOQ";
	if (d->clase == K_MAYUS && mayus == 1)
		return "MAY\xc3\x9aS";
	return d->et;
}

static void centra_txt(lienzo *l, int x, int y, int an, int al, const char *t, u32 c, int negrita, int tam)
{
	int cr = negrita ? cara_n : cara, w = lz_ancho(cr, tam, 0, t);

	/* (que quepa: más pequeña) */
	while (w > an - 8 && tam > 24) {
		tam = tam * 9 / 10;
		w = lz_ancho(cr, tam, 0, t);
	}
	lz_texto(l, cr, tam, 0, x + (an - w) / 2, y + al / 2 + tam / 4 * 35 / 100, t, c);
}

/* la barra de las propuestas: tres (o «Deshacer: ...») y «Ocultar» */
static void pinta_barra(lienzo *l)
{
	int w, k, x, ow;
	char b[ORTO_LARGO * 4 + 16];

	lz_rect(l, 0, 0, an_v, alto_barra_s, 0xE9EEF4);
	lz_raya_h(l, 0, alto_barra_s - 1, an_v, 0xA9B6C4);
	ow = sug_an[3];
	/* «Ocultar», a la derecha */
	lz_raya_v(l, an_v - ow, 4, alto_barra_s - 8, 0xA9B6C4);
	centra_txt(l, an_v - ow, 0, ow, alto_barra_s, "Ocultar", 0x23415F, 0, tam_barra * 3 / 4);
	w = sug_an[0];
	for (k = 0; k < 3; k++) {
		x = sug_x[k];
		if (k > 0)
			lz_raya_v(l, x, 6, alto_barra_s - 12, 0xC2CCD8);
		if (hay_corr && k == 0) {
			char *o = utf8_de_u32(corr_de, n_corr_de);

			fmt(b, sizeof b, "Deshacer: %s", o ? o : "");
			so_suelta(o);
			lz_marco_redondeado(l, x + 6, 5, w - 12, alto_barra_s - 10, 8, 0x23415F);
			centra_txt(l, x, 0, w, alto_barra_s, b, 0x10263F, 1, tam_barra * 4 / 5);
			continue;
		}
		if (k < n_sug) {
			char *o = utf8_de_u32(sug[k], u32_n(sug[k]));

			centra_txt(l, x, 0, w, alto_barra_s, o ? o : "", 0x10263F, k == 0, tam_barra);
			so_suelta(o);
		}
	}
}

void tk_pinta(lienzo *l)
{
	int i;
	char b[8];

	lz_rect(l, 0, 0, an_v, al_v, 0xCBD4DE);
	pinta_barra(l);
	for (i = 0; i < n_puestas; i++) {
		tecla_puesta *t = &puestas[i];
		const tecla_def *d = t->d;
		int especial = d->clase != K_LETRA && d->clase != K_ESPACIO;
		int activa = (d->clase == K_MAYUS && mayus) || i == pulsada;
		u32 fondo = especial ? 0xA9B8C9 : 0xFFFFFF, tinta = 0x10263F;
		const char *et = etiqueta(d, b);

		if (activa) {
			fondo = 0x23415F;
			tinta = 0xFFFFFF;
		}
		lz_redondeado(l, t->x + 3, t->y + 3, t->an - 6, t->al - 6, 7, 0x8796A8);
		lz_redondeado(l, t->x + 3, t->y + 3, t->an - 6, t->al - 8, 7, fondo);
		if (activa)
			lz_marco_grueso(l, t->x + 3, t->y + 3, t->an - 6, t->al - 8, 3, 0x0A1828);
		if (d->clase == K_MAYUS && mayus == 2)
			lz_rect(l, t->x + t->an / 4, t->y + t->al - 14, t->an / 2, 4, tinta);	/* (fijas: la raya de abajo) */
		/* las que tienen variantes: un puntito arriba a la derecha */
		if (d->variantes && pagina == 0)
			lz_rect(l, t->x + t->an - 14, t->y + 8, 4, 4, activa ? 0xFFFFFF : 0x5A7396);
		centra_txt(l, t->x, t->y, t->an, t->al - 2, et, tinta, especial, especial ? tam_letra * 3 / 4 : tam_letra);
	}
	/* las variantes, encima de su tecla */
	if (n_var) {
		lz_redondeado(l, var_x - 4, var_y - 4, var_an * n_var + 8, var_al + 8, 9, 0x0A1828);
		for (i = 0; i < n_var; i++) {
			char t[8];

			t[utf8_pon(var_c[i], t)] = 0;
			lz_redondeado(l, var_x + i * var_an + 2, var_y + 2, var_an - 4, var_al - 4, 7, 0xFFFFFF);
			centra_txt(l, var_x + i * var_an, var_y, var_an, var_al, t, 0x10263F, 1, tam_letra);
		}
	}
}

/* dice dónde está cada tecla (y cada variante): para las pruebas (y para
 * saber qué ve quien usa el teclado), por el puerto serie */
void tk_dice_teclas(int ox, int oy)
{
	int i;

	dice("teclado: p\xc3\xa1gina %d, %d teclas, alto %d (barra %d, tecla %d)", pagina, n_puestas, al_v, alto_barra_s, alto_tecla);
	for (i = 0; i < n_puestas; i++)
		dice("teclado: tecla %s %d %d", puestas[i].d->nombre, ox + puestas[i].x + puestas[i].an / 2, oy + puestas[i].y + puestas[i].al / 2);
	for (i = 0; i < 4; i++)
		dice("teclado: propuesta %d %d %d", i, ox + sug_x[i] + sug_an[i] / 2, oy + alto_barra_s / 2);
	for (i = 0; i < n_var; i++)
		dice("teclado: variante %d %d %d", i, ox + var_x + i * var_an + var_an / 2, oy + var_y + var_al / 2);
}

static int tecla_en(int x, int y)
{
	int i;

	for (i = 0; i < n_puestas; i++)
		if (x >= puestas[i].x && x < puestas[i].x + puestas[i].an && y >= puestas[i].y && y < puestas[i].y + puestas[i].al)
			return i;
	return -1;
}

/* las variantes de la tecla i (manteniéndola) */
static int abre_variantes(int i)
{
	const tecla_def *d = puestas[i].d;
	u32 n = 0, k = 0, u;

	if (d->clase != K_LETRA || !d->variantes)
		return 0;
	n_var = 0;
	var_c[n_var++] = mayus ? mayuscula(d->c) : d->c;
	n = largo(d->variantes);
	while (k < n && n_var < 8) {
		k += (u32)utf8_lee((const u8 *)d->variantes + k, n - k, &u);
		var_c[n_var++] = mayus ? mayuscula(u) : u;
	}
	var_an = puestas[i].an;
	var_al = puestas[i].al;
	var_x = puestas[i].x + puestas[i].an / 2 - var_an * n_var / 2;
	if (var_x < 4)
		var_x = 4;
	if (var_x + var_an * n_var > an_v - 4)
		var_x = an_v - 4 - var_an * n_var;
	var_y = puestas[i].y - var_al;
	if (var_y < 2)
		var_y = 2;
	var_de = i;
	geometria++;
	return 1;
}

/* ¿qué hay en (x, y)? Hace lo que toque. «largo»: se ha mantenido (el
 * botón secundario: las variantes). 1 si hay que volver a pintar; 2 si
 * hay que esconder el teclado */
int tk_toque(int x, int y, int largo_)
{
	int i, k;

	if (n_var) {
		/* con las variantes abiertas: una de ellas, o nada */
		if (y >= var_y && y < var_y + var_al && x >= var_x && x < var_x + var_an * n_var) {
			k = (x - var_x) / var_an;
			n_var = 0;
			letra(var_c[k]);
			if (mayus == 1 && !mayus_sola)
				mayus = 0;
			return 1;
		}
		n_var = 0;
		return 1;
	}
	if (y < alto_barra_s) {
		for (k = 0; k < 4; k++)
			if (x >= sug_x[k] && x < sug_x[k] + sug_an[k]) {
				if (k == 3)
					return 2;
				elige_propuesta(k);
				return 1;
			}
		return 0;
	}
	i = tecla_en(x, y);
	if (i < 0)
		return 0;
	pulsada = i;
	pulsada_hasta = so_tics() + 12;
	if (largo_ && abre_variantes(i))
		return 1;
	switch (puestas[i].d->clase) {
	case K_LETRA:
		letra(puestas[i].d->c);
		break;
	case K_ESPACIO:
		letra(' ');
		break;
	case K_MAYUS:
		mayus_sola = 0;
		if (mayus == 0)
			mayus = 1;
		else if (mayus == 1)
			mayus = 2;
		else
			mayus = 0;
		break;
	case K_BORRA:
		borra();
		break;
	case K_INTRO:
		if (n_pal > 0)
			corrige('\n');
		n_pal = 0;
		dice_tecla(TP_INTRO);
		antes2 = antes1;
		antes1 = '\n';
		mira_mayus_sola();
		propone();
		break;
	case K_NUM:
		pagina = 1;
		n_pal = 0;
		coloca();
		break;
	case K_ABC:
		pagina = 0;
		coloca();
		break;
	case K_SIM:
		pagina = 2;
		coloca();
		break;
	case K_IZQ:
		n_pal = 0;
		dice_tecla(TP_IZQUIERDA);
		propone();
		break;
	case K_DER:
		n_pal = 0;
		dice_tecla(TP_DERECHA);
		propone();
		break;
	case K_TAB:			/* (TAB, 0.8.19) Tab y Mayús+Tab, como en un teclado de verdad */
		n_pal = 0;
		dice_tecla(TP_TAB);
		propone();
		break;
	case K_TAB_ATRAS:
		n_pal = 0;
		dice_tecla(TP_MAYUS_TAB);
		propone();
		break;
	}
	return 1;
}

int tk_pagina(void)
{
	return pagina;
}

/* las propuestas de ahora, en UTF-8 (para las pruebas) */
void tk_propuestas(char *d, u32 cabe)
{
	int k;

	d[0] = 0;
	if (hay_corr) {
		char *o = utf8_de_u32(corr_de, n_corr_de);

		anade(d, "Deshacer: ", cabe);
		anade(d, o ? o : "", cabe);
		so_suelta(o);
		return;
	}
	for (k = 0; k < n_sug; k++) {
		char *o = utf8_de_u32(sug[k], u32_n(sug[k]));

		if (k)
			anade(d, "|", cabe);
		anade(d, o ? o : "", cabe);
		so_suelta(o);
	}
}

/* lo de la pulsada: se suelta sola */
int tk_mira_pulsada(void)
{
	if (pulsada >= 0 && (int)(so_tics() - pulsada_hasta) >= 0) {
		pulsada = -1;
		return 1;
	}
	return 0;
}

/* (las pruebas) el centro de la tecla «nombre» (1 si está en esta página),
 * de la propuesta k (nombre «propuesta», k) o de la variante k («variante») */
int tk_donde(const char *nombre, int k, int *x, int *y)
{
	int i;

	if (iguales(nombre, "propuesta")) {
		if (k < 0 || k > 3)
			return 0;
		*x = sug_x[k] + sug_an[k] / 2;
		*y = alto_barra_s / 2;
		return 1;
	}
	if (iguales(nombre, "variante")) {
		if (k < 0 || k >= n_var)
			return 0;
		*x = var_x + k * var_an + var_an / 2;
		*y = var_y + var_al / 2;
		return 1;
	}
	for (i = 0; i < n_puestas; i++)
		if (iguales(puestas[i].d->nombre, nombre)) {
			*x = puestas[i].x + puestas[i].an / 2;
			*y = puestas[i].y + puestas[i].al / 2;
			return 1;
		}
	return 0;
}
