/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/calculadora.c - CALCULADORA, la
 * Calculadora de Hispa-64 (docs/64/HISPA-64.md, «Los accesorios de
 * Hispa-64»): la de Hispa-Pentium (ucalc.cas) hecha otra vez en C con la
 * cara de hoy, y con más:
 *
 *   Estándar    las cuatro cuentas, %, √, x², 1/x, ± y la memoria; de
 *               izquierda a derecha, como las de bolsillo (2 + 3 × 4 = 20)
 *   Científica  seno, coseno y tangente (y sus inversas, con Inv) en grados
 *               o radianes, log, ln, 10^x, e^x, x^y, la raíz y-ésima, n!,
 *               |x|, π, e, paréntesis y el exponente (Exp); con la prioridad
 *               de siempre (2 + 3 × 4 = 14), y la cuenta entera a la vista
 *   Oficina     los euros con dos decimales bien redondeados, la cinta (cada
 *               número con su operación; se copia, se guarda en Documentos
 *               y se borra), el IVA (21, 10, 4 o 0 %: «+IVA» se lo pone a
 *               una base y «−IVA» saca la base de un total, con la cuota a
 *               la vista) y la retención del IRPF (15 o 7 %)
 *   Conversor   de unidades: longitud, superficie, volumen y cocina, masa,
 *               temperatura, velocidad, tiempo, datos, energía, potencia,
 *               presión, ángulo y consumo; el valor en todas las unidades a
 *               la vez
 *
 * Y el historial (cada «=», con su cuenta: se pulsa para volver a ese
 * número, se copia entero). Las cuentas son decimales (decimal.c): 0,1 +
 * 0,2 = 0,3. Todo con el teclado (las teclas, en la ayuda: F1); nada solo
 * por el color: cada tecla lleva su nombre, la memoria se dice con su
 * valor, Inv y los grados con su rótulo.
 *
 *   CALCULADORA [--oficina | --cientifica | --conversor]
 *   CALCULADORA --teclas SECUENCIA [--oficina | --cientifica] [--rad]
 *       (sin ventana, para las pruebas: las teclas tal cual, y las demás
 *       entre llaves: {raiz} {cuad} {inv1x} {pot} {raizn} {sen} {cos} {tan}
 *       {inv} {log} {ln} {exp10} {expe} {pi} {e} {fact} {abs} {exp} {signo}
 *       {mmas} {mmenos} {mr} {mc} {ms} {masiva} {menosiva} {tipoiva}
 *       {retencion} {ce} {c} {retro}; dice la pantalla, la cinta y el
 *       historial)
 *   CALCULADORA --convierte MAGNITUD DE A VALOR   (sin ventana: el conversor)
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ap.h"
#include "decimal.h"
#include "unidades.h"

const char ofi_programa[] = "CALCULADORA";

enum { M_ESTANDAR, M_CIENTIFICA, M_OFICINA, M_CONVERSOR };

enum {
	K_NADA, K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9, K_COMA, K_00,
	K_SUMA, K_RESTA, K_MUL, K_DIV, K_POT, K_RAIZN, K_IGUAL, K_PORC, K_CE, K_C, K_RETRO, K_SIGNO,
	K_INV1X, K_CUAD, K_RAIZ, K_MC, K_MR, K_MMAS, K_MMENOS, K_MS,
	K_SEN, K_COS, K_TAN, K_INV, K_GRAD, K_ABRE, K_CIERRA, K_LOG, K_LN, K_EXP10, K_EXPE,
	K_PI, K_E, K_FACT, K_ABS, K_EXP, K_MASIVA, K_MENOSIVA, K_TIPOIVA, K_RETENCION, K_N
};

static const char *const NOMBRE_K[K_N] = {
	"", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "coma", "00",
	"suma", "resta", "mul", "div", "pot", "raizn", "igual", "porc", "ce", "c", "retro", "signo",
	"inv1x", "cuad", "raiz", "mc", "mr", "mmas", "mmenos", "ms",
	"sen", "cos", "tan", "inv", "grad", "abre", "cierra", "log", "ln", "exp10", "expe",
	"pi", "e", "fact", "abs", "exp", "masiva", "menosiva", "tipoiva", "retencion"
};

typedef struct {
	const char *rot, *rot_inv;
	int k;
	int col, fila, an, al;
	int estilo;		/* AB_* */
	const char *ayuda;
} tecla_t;

#define T(r, k, c, f, e, a) { r, NULL, k, c, f, 1, 1, e, a }
static const tecla_t t_estandar[] = {
	T("MC", K_MC, 0, 0, AB_SUAVE, "Borrar la memoria (Ctrl+L)"), T("MR", K_MR, 1, 0, AB_SUAVE, "Sacar lo de la memoria (Ctrl+R)"),
	T("M+", K_MMAS, 2, 0, AB_SUAVE, "Sumar a la memoria (Ctrl+P)"), T("M\xe2\x88\x92", K_MMENOS, 3, 0, AB_SUAVE, "Restar de la memoria (Ctrl+Q)"),
	T("%", K_PORC, 0, 1, AB_NORMAL, "Tanto por ciento (%): 200 + 10 % = 220"), T("CE", K_CE, 1, 1, AB_NORMAL, "Borrar el número (Supr)"),
	T("C", K_C, 2, 1, AB_NORMAL, "Borrarlo todo (Esc)"), T("\xe2\x8c\xab", K_RETRO, 3, 1, AB_NORMAL, "Borrar la última cifra (Retroceso)"),
	T("1/x", K_INV1X, 0, 2, AB_NORMAL, "Uno partido por el número (R)"), T("x\xc2\xb2", K_CUAD, 1, 2, AB_NORMAL, "Al cuadrado (Q)"),
	T("\xe2\x88\x9a", K_RAIZ, 2, 2, AB_NORMAL, "Raíz cuadrada (@)"), T("\xc3\xb7", K_DIV, 3, 2, AB_NORMAL, "Dividir (/)"),
	T("7", K_7, 0, 3, AB_FUERTE, NULL), T("8", K_8, 1, 3, AB_FUERTE, NULL), T("9", K_9, 2, 3, AB_FUERTE, NULL),
	T("\xc3\x97", K_MUL, 3, 3, AB_NORMAL, "Multiplicar (* o x)"),
	T("4", K_4, 0, 4, AB_FUERTE, NULL), T("5", K_5, 1, 4, AB_FUERTE, NULL), T("6", K_6, 2, 4, AB_FUERTE, NULL),
	T("\xe2\x88\x92", K_RESTA, 3, 4, AB_NORMAL, "Restar (-)"),
	T("1", K_1, 0, 5, AB_FUERTE, NULL), T("2", K_2, 1, 5, AB_FUERTE, NULL), T("3", K_3, 2, 5, AB_FUERTE, NULL),
	T("+", K_SUMA, 3, 5, AB_NORMAL, "Sumar (+)"),
	T("\xc2\xb1", K_SIGNO, 0, 6, AB_NORMAL, "Cambiar el signo (F9)"), T("0", K_0, 1, 6, AB_FUERTE, NULL),
	T(",", K_COMA, 2, 6, AB_FUERTE, "La coma decimal (, o el punto del teclado numérico)"), T("=", K_IGUAL, 3, 6, AB_PRINCIPAL, "Igual (Intro o =)"),
};
static const tecla_t t_cientifica[] = {
	T("MC", K_MC, 0, 0, AB_SUAVE, "Borrar la memoria (Ctrl+L)"), T("MR", K_MR, 1, 0, AB_SUAVE, "Sacar lo de la memoria (Ctrl+R)"),
	T("M+", K_MMAS, 2, 0, AB_SUAVE, "Sumar a la memoria (Ctrl+P)"), T("M\xe2\x88\x92", K_MMENOS, 3, 0, AB_SUAVE, "Restar de la memoria (Ctrl+Q)"),
	T("MS", K_MS, 4, 0, AB_SUAVE, "Guardar en la memoria (Ctrl+M)"), T("Exp", K_EXP, 5, 0, AB_SUAVE, "El exponente: 1,5 Exp 3 = 1500 (E)"),
	T("Inv", K_INV, 0, 1, AB_NORMAL, "Las inversas: arcoseno, arcocoseno, arcotangente (I)"), T("Grados", K_GRAD, 1, 1, AB_NORMAL, "Los ángulos en grados o en radianes"),
	T("(", K_ABRE, 2, 1, AB_NORMAL, "Abrir paréntesis"), T(")", K_CIERRA, 3, 1, AB_NORMAL, "Cerrar paréntesis"),
	T("C", K_C, 4, 1, AB_NORMAL, "Borrarlo todo (Esc)"), T("\xe2\x8c\xab", K_RETRO, 5, 1, AB_NORMAL, "Borrar la última cifra (Retroceso)"),
	{ "sen", "sen\xe2\x81\xbb\xc2\xb9", K_SEN, 0, 2, 1, 1, AB_NORMAL, "Seno (S); con Inv, arcoseno" },
	{ "cos", "cos\xe2\x81\xbb\xc2\xb9", K_COS, 1, 2, 1, 1, AB_NORMAL, "Coseno (C); con Inv, arcocoseno" },
	{ "tan", "tan\xe2\x81\xbb\xc2\xb9", K_TAN, 2, 2, 1, 1, AB_NORMAL, "Tangente (T); con Inv, arcotangente" },
	T("n!", K_FACT, 3, 2, AB_NORMAL, "Factorial (!)"), T("CE", K_CE, 4, 2, AB_NORMAL, "Borrar el número (Supr)"),
	T("\xc3\xb7", K_DIV, 5, 2, AB_NORMAL, "Dividir (/)"),
	T("x\xc2\xb2", K_CUAD, 0, 3, AB_NORMAL, "Al cuadrado (Q)"), T("x\xca\xb8", K_POT, 1, 3, AB_NORMAL, "Elevado a (^ o Y)"),
	T("7", K_7, 2, 3, AB_FUERTE, NULL), T("8", K_8, 3, 3, AB_FUERTE, NULL), T("9", K_9, 4, 3, AB_FUERTE, NULL),
	T("\xc3\x97", K_MUL, 5, 3, AB_NORMAL, "Multiplicar (* o x)"),
	T("\xe2\x88\x9a", K_RAIZ, 0, 4, AB_NORMAL, "Raíz cuadrada (@)"), T("\xca\xb8\xe2\x88\x9ax", K_RAIZN, 1, 4, AB_NORMAL, "La raíz y-ésima: 27 ʸ√x 3 = 3"),
	T("4", K_4, 2, 4, AB_FUERTE, NULL), T("5", K_5, 3, 4, AB_FUERTE, NULL), T("6", K_6, 4, 4, AB_FUERTE, NULL),
	T("\xe2\x88\x92", K_RESTA, 5, 4, AB_NORMAL, "Restar (-)"),
	T("log", K_LOG, 0, 5, AB_NORMAL, "Logaritmo decimal (L)"), T("ln", K_LN, 1, 5, AB_NORMAL, "Logaritmo neperiano (N)"),
	T("1", K_1, 2, 5, AB_FUERTE, NULL), T("2", K_2, 3, 5, AB_FUERTE, NULL), T("3", K_3, 4, 5, AB_FUERTE, NULL),
	T("+", K_SUMA, 5, 5, AB_NORMAL, "Sumar (+)"),
	T("10\xcb\xa3", K_EXP10, 0, 6, AB_NORMAL, "Diez elevado a"), T("e\xcb\xa3", K_EXPE, 1, 6, AB_NORMAL, "e elevado a"),
	T("\xc2\xb1", K_SIGNO, 2, 6, AB_NORMAL, "Cambiar el signo (F9)"), T("0", K_0, 3, 6, AB_FUERTE, NULL),
	T(",", K_COMA, 4, 6, AB_FUERTE, "La coma decimal"), T("=", K_IGUAL, 5, 6, AB_PRINCIPAL, "Igual (Intro o =)"),
	T("\xcf\x80", K_PI, 0, 7, AB_SUAVE, "Pi (P)"), T("e", K_E, 1, 7, AB_SUAVE, "El número e"),
	T("1/x", K_INV1X, 2, 7, AB_SUAVE, "Uno partido por el número (R)"), T("|x|", K_ABS, 3, 7, AB_SUAVE, "El valor absoluto"),
	T("%", K_PORC, 4, 7, AB_SUAVE, "Tanto por ciento"),
};
static const tecla_t t_oficina[] = {
	T("+IVA", K_MASIVA, 0, 0, AB_NORMAL, "Ponerle el IVA a una base (I)"), T("\xe2\x88\x92IVA", K_MENOSIVA, 1, 0, AB_NORMAL, "Sacar la base de un total con IVA (B)"),
	T("IVA 21 %", K_TIPOIVA, 2, 0, AB_NORMAL, "El tipo de IVA: 21, 10, 4 o 0 % (T)"), T("Retención", K_RETENCION, 3, 0, AB_NORMAL, "La retención del IRPF (15 %) de una base"),
	T("%", K_PORC, 4, 0, AB_NORMAL, "Tanto por ciento (%)"),
	T("MC", K_MC, 0, 1, AB_SUAVE, "Borrar la memoria (Ctrl+L)"), T("MR", K_MR, 1, 1, AB_SUAVE, "Sacar lo de la memoria (Ctrl+R)"),
	T("M+", K_MMAS, 2, 1, AB_SUAVE, "Sumar a la memoria (Ctrl+P)"), T("M\xe2\x88\x92", K_MMENOS, 3, 1, AB_SUAVE, "Restar de la memoria (Ctrl+Q)"),
	T("C", K_C, 4, 1, AB_NORMAL, "Borrarlo todo (Esc)"),
	T("7", K_7, 0, 2, AB_FUERTE, NULL), T("8", K_8, 1, 2, AB_FUERTE, NULL), T("9", K_9, 2, 2, AB_FUERTE, NULL),
	T("\xe2\x8c\xab", K_RETRO, 3, 2, AB_NORMAL, "Borrar la última cifra (Retroceso)"), T("CE", K_CE, 4, 2, AB_NORMAL, "Borrar el número (Supr)"),
	T("4", K_4, 0, 3, AB_FUERTE, NULL), T("5", K_5, 1, 3, AB_FUERTE, NULL), T("6", K_6, 2, 3, AB_FUERTE, NULL),
	T("\xc3\x97", K_MUL, 3, 3, AB_NORMAL, "Multiplicar (* o x)"), T("\xc3\xb7", K_DIV, 4, 3, AB_NORMAL, "Dividir (/)"),
	T("1", K_1, 0, 4, AB_FUERTE, NULL), T("2", K_2, 1, 4, AB_FUERTE, NULL), T("3", K_3, 2, 4, AB_FUERTE, NULL),
	T("\xe2\x88\x92", K_RESTA, 3, 4, AB_NORMAL, "Restar (-)"),
	{ "=", NULL, K_IGUAL, 4, 4, 1, 2, AB_PRINCIPAL, "Igual: el total (Intro o =)" },
	T("0", K_0, 0, 5, AB_FUERTE, NULL), T("00", K_00, 1, 5, AB_FUERTE, "Dos ceros"), T(",", K_COMA, 2, 5, AB_FUERTE, "La coma decimal"),
	T("+", K_SUMA, 3, 5, AB_NORMAL, "Sumar (+)"),
};
#undef T
#define NT(a) ((int)(sizeof a / sizeof a[0]))

/* ---- el estado ---- */
static int modo;
static char entrada[64];		/* lo que se está escribiendo («12,5»; «» si no) */
static dec valor;			/* lo que se ve (si no se escribe) */
static int nuevo = 1;			/* lo próximo que se escriba empieza otro número */
static dec memoria;
static int hay_memoria;
static int inv, radianes;
static int tipo_iva;			/* 0 21 %, 1 10 %, 2 4 %, 3 0 % */
static const int IVAS[] = { 21, 10, 4, 0 };
/* la de bolsillo (estándar y oficina): lo que va acumulado, la operación pendiente y la última (para repetir «=») */
static dec acum;
static int op_pend;			/* K_SUMA... o 0 */
static int ult_op;
static dec ult_num;
/* la científica: la cuenta entera, en piezas */
#define MAX_PZ 128
typedef struct {
	int clase;			/* 0 número, 1 operación, 2 abre, 3 cierra */
	int op;
	dec v;
	char txt[48];			/* cómo se ve en la cuenta (el número, «sen(30)»...) */
} pieza;
static pieza pz[MAX_PZ];
static int n_pz;
static char func_txt[48];		/* el número de ahora, si sale de una función («sen(30)») */
static int tras_igual;			/* lo de la pantalla es el resultado de «=» */
static char cuenta_txt[400];		/* la cuenta que se ve encima del número */
/* el historial y la cinta */
#define MAX_HIST 200
static char hist_cuenta[MAX_HIST][160];
static dec hist_res[MAX_HIST];
static int n_hist, hist_primera;
#define MAX_CINTA 1000
static char cinta_l[MAX_CINTA][64];
static int n_cinta, cinta_primera;
static char error_txt[80];
/* el conversor */
static int mag, u_de, u_a;
static char conv_entrada[64] = "1";
static int conv_nuevo = 1;			/* lo próximo que se escriba, en vez de lo de ahora */
/* la ventana */
static int encima = -1, pulsada = -1, foco_k = -1;
static struct { int x, y, an, al; } tk[64];
static int n_tk;
static int px_panel, py_panel, an_panel, al_panel;	/* el historial o la cinta */
static int y_panel_lista, fila_panel;
static int px_conv[2][4];			/* (conversor) las dos unidades: x y an al */
static int conv_mag_x, conv_mag_y, conv_mag_an, conv_mag_fila;
static int conv_swap[4], conv_copia[4];
static int btn_panel[3][4];			/* Copiar, Borrar, Guardar */
static int solo_texto;				/* --teclas: sin ventana */

static const tecla_t *teclas(int *n)
{
	switch (modo) {
	case M_CIENTIFICA: *n = NT(t_cientifica); return t_cientifica;
	case M_OFICINA: *n = NT(t_oficina); return t_oficina;
	default: *n = NT(t_estandar); return t_estandar;
	}
}

static int decimales_modo(void)
{
	return modo == M_OFICINA ? 2 : -1;
}

/* el número de ahora */
static dec actual(void)
{
	dec d;

	if (entrada[0]) {
		char t[80];

		copia(t, entrada, sizeof t);
		if (t[largo(t) - 1] == 'E')
			t[largo(t) - 1] = 0;
		if (dec_lee(t, &d))
			return d;
		return dec_cero();
	}
	return valor;
}

static void texto_num(dec v, char *d, int cabe)
{
	dec_texto(v, d, cabe, 16, 1, decimales_modo());
}

/* lo escrito, con los puntos de los miles */
static void texto_entrada(char *d, int cabe)
{
	const char *c = strchr(entrada, ','), *e = strchr(entrada, 'E');
	const char *fin = c ? c : e ? e : entrada + largo(entrada);
	int n = 0, k = 0, i;
	const char *p = entrada;

	if (*p == '-') {
		d[k++] = '-';
		p++;
	}
	n = (int)(fin - p);
	for (i = 0; i < n && k < cabe - 2; i++) {
		d[k++] = p[i];
		if ((n - 1 - i) % 3 == 0 && i < n - 1)
			d[k++] = '.';
	}
	d[k] = 0;
	anade(d, fin, (u32)cabe);
}

static void pon_error(dec v)
{
	if (v.error) {
		dec_texto(v, error_txt, sizeof error_txt, 16, 1, -1);
		dice("calculadora: error: %s", error_txt);
	}
}

static void a_cinta(const char *f, ...)
{
	va_list a;

	if (n_cinta >= MAX_CINTA) {
		memmove(cinta_l[0], cinta_l[100], (size_t)(MAX_CINTA - 100) * sizeof cinta_l[0]);
		n_cinta -= 100;
	}
	va_start(a, f);
	vfmt(cinta_l[n_cinta], sizeof cinta_l[0], f, a);
	va_end(a);
	dice("calculadora: cinta: %s", cinta_l[n_cinta]);
	n_cinta++;
	cinta_primera = 1 << 20;	/* (al final) */
}

static void a_historial(const char *cuenta, dec r)
{
	char t[80];

	if (n_hist >= MAX_HIST) {
		memmove(hist_cuenta[0], hist_cuenta[1], (size_t)(MAX_HIST - 1) * sizeof hist_cuenta[0]);
		memmove(&hist_res[0], &hist_res[1], (size_t)(MAX_HIST - 1) * sizeof hist_res[0]);
		n_hist--;
	}
	copia(hist_cuenta[n_hist], cuenta, sizeof hist_cuenta[0]);
	hist_res[n_hist] = r;
	n_hist++;
	hist_primera = 1 << 20;
	texto_num(r, t, sizeof t);
	dice("calculadora: historial: %s %s", cuenta, t);
}

static const char *simbolo(int op)
{
	switch (op) {
	case K_SUMA: return "+";
	case K_RESTA: return "\xe2\x88\x92";
	case K_MUL: return "\xc3\x97";
	case K_DIV: return "\xc3\xb7";
	case K_POT: return "^";
	case K_RAIZN: return "\xca\xb8\xe2\x88\x9a";
	}
	return "?";
}

static dec opera(dec a, int op, dec b)
{
	switch (op) {
	case K_SUMA: return dec_suma(a, b);
	case K_RESTA: return dec_resta(a, b);
	case K_MUL: return dec_mul(a, b);
	case K_DIV: return dec_div(a, b);
	case K_POT: return dec_pot(a, b);
	case K_RAIZN: return dec_raiz_n(a, b);
	}
	return b;
}

static dec en_euros(dec v)
{
	return modo == M_OFICINA ? dec_redondea(v, 2) : v;
}

static void muestra(dec v)
{
	entrada[0] = 0;
	valor = v;
	nuevo = 1;
	pon_error(v);
}

static void limpia_todo(void)
{
	entrada[0] = 0;
	valor = dec_cero();
	nuevo = 1;
	acum = dec_cero();
	op_pend = 0;
	ult_op = 0;
	n_pz = 0;
	func_txt[0] = 0;
	cuenta_txt[0] = 0;
	error_txt[0] = 0;
	tras_igual = 0;
}

/* ---- la científica: la cuenta con prioridad ---- */
static int prioridad(int op)
{
	return op == K_POT || op == K_RAIZN ? 3 : op == K_MUL || op == K_DIV ? 2 : 1;
}

static void rehace_cuenta(void)
{
	int i;

	cuenta_txt[0] = 0;
	for (i = 0; i < n_pz; i++) {
		if (i)
			anade(cuenta_txt, " ", sizeof cuenta_txt);
		anade(cuenta_txt, pz[i].txt, sizeof cuenta_txt);
	}
}

/* evalúa pz[a..b) (sin recursión sin tope: la pila de los paréntesis, a mano) */
static dec evalua(int *ok)
{
	dec nums[MAX_PZ];
	int ops[MAX_PZ], nn = 0, no = 0, i;

	*ok = 1;
	for (i = 0; i < n_pz; i++) {
		pieza *p = &pz[i];

		if (p->clase == 0)
			nums[nn++] = p->v;
		else if (p->clase == 2)
			ops[no++] = -1;
		else if (p->clase == 3) {
			while (no > 0 && ops[no - 1] != -1) {
				if (nn < 2) {
					*ok = 0;
					return dec_cero();
				}
				nums[nn - 2] = opera(nums[nn - 2], ops[no - 1], nums[nn - 1]);
				nn--;
				no--;
			}
			if (no > 0)
				no--;
		} else {
			int pr = prioridad(p->op);

			while (no > 0 && ops[no - 1] != -1 &&
			       (prioridad(ops[no - 1]) > pr || (prioridad(ops[no - 1]) == pr && pr != 3))) {
				if (nn < 2) {
					*ok = 0;
					return dec_cero();
				}
				nums[nn - 2] = opera(nums[nn - 2], ops[no - 1], nums[nn - 1]);
				nn--;
				no--;
			}
			ops[no++] = p->op;
		}
	}
	while (no > 0) {
		if (ops[no - 1] != -1) {
			if (nn < 2) {
				*ok = 0;
				return dec_cero();
			}
			nums[nn - 2] = opera(nums[nn - 2], ops[no - 1], nums[nn - 1]);
			nn--;
		}
		no--;
	}
	if (nn != 1) {
		*ok = 0;
		return dec_cero();
	}
	return nums[0];
}

/* el número de ahora, a la cuenta (si lo que hay antes lo pide) */
static int ultima_clase(void)
{
	return n_pz ? pz[n_pz - 1].clase : -1;
}

static void pz_numero(void)
{
	pieza *p;
	int c = ultima_clase();

	if (n_pz >= MAX_PZ - 1 || c == 0 || c == 3)
		return;
	p = &pz[n_pz++];
	p->clase = 0;
	p->v = actual();
	if (func_txt[0])
		copia(p->txt, func_txt, sizeof p->txt);
	else if (entrada[0])
		texto_entrada(p->txt, sizeof p->txt);
	else
		texto_num(valor, p->txt, sizeof p->txt);
	func_txt[0] = 0;
}

static void cientifica_op(int op)
{
	int c = ultima_clase();

	if (tras_igual) {
		n_pz = 0;
		tras_igual = 0;
		c = -1;
	}
	if (c == 1 && nuevo && !entrada[0]) {
		/* otra operación: cambia la de antes */
		pz[n_pz - 1].op = op;
		copia(pz[n_pz - 1].txt, simbolo(op), sizeof pz[0].txt);
		rehace_cuenta();
		return;
	}
	pz_numero();
	if (n_pz < MAX_PZ - 1) {
		pieza *p = &pz[n_pz++];

		p->clase = 1;
		p->op = op;
		copia(p->txt, simbolo(op), sizeof p->txt);
	}
	{
		/* lo que ya se puede saber (sin lo que espera la última operación) */
		int ok, n = n_pz;
		dec r;

		n_pz--;
		r = evalua(&ok);
		n_pz = n;
		if (ok)
			valor = r;
	}
	entrada[0] = 0;
	nuevo = 1;
	rehace_cuenta();
}

static void cientifica_igual(void)
{
	int ok, i, abiertos = 0;
	dec r;

	if (tras_igual)
		return;
	if (ultima_clase() != 3 || !nuevo || entrada[0])
		pz_numero();
	for (i = 0; i < n_pz; i++)
		abiertos += pz[i].clase == 2 ? 1 : pz[i].clase == 3 ? -1 : 0;
	while (abiertos-- > 0 && n_pz < MAX_PZ) {
		pz[n_pz].clase = 3;
		copia(pz[n_pz].txt, ")", sizeof pz[0].txt);
		n_pz++;
	}
	rehace_cuenta();
	r = evalua(&ok);
	if (!ok) {
		copia(error_txt, "La cuenta está incompleta", sizeof error_txt);
		dice("calculadora: error: %s", error_txt);
		return;
	}
	anade(cuenta_txt, " =", sizeof cuenta_txt);
	a_historial(cuenta_txt, r);
	muestra(r);
	tras_igual = 1;
}

/* ---- la de bolsillo ---- */
static void bolsillo_op(int op)
{
	dec x = actual();
	char t[80];

	if (op_pend && !nuevo) {
		acum = en_euros(opera(acum, op_pend, x));
		ult_num = x;
	} else if (!op_pend || !nuevo || entrada[0])
		acum = x;
	if (modo == M_OFICINA && (!nuevo || entrada[0] || !op_pend)) {
		texto_num(x, t, sizeof t);
		a_cinta("%s %s", t, simbolo(op));
	}
	{
		char a[80];

		texto_num(acum, a, sizeof a);
		fmt(cuenta_txt, sizeof cuenta_txt, "%s %s", a, simbolo(op));
	}
	op_pend = op;
	muestra(acum);
}

static void bolsillo_igual(void)
{
	dec x = actual(), r;
	char a[80], b[80], c[80];

	if (op_pend) {
		texto_num(acum, a, sizeof a);
		texto_num(x, b, sizeof b);
		r = en_euros(opera(acum, op_pend, x));
		if (modo == M_OFICINA) {
			a_cinta("%s %s", b, "=");
			texto_num(r, c, sizeof c);
			a_cinta("\xe2\x80\x94\xe2\x80\x94 %s *", c);
		}
		fmt(cuenta_txt, sizeof cuenta_txt, "%s %s %s =", a, simbolo(op_pend), b);
		ult_op = op_pend;
		ult_num = x;
		op_pend = 0;
	} else if (ult_op) {
		/* repetir la última (5 + 2 = = = da 7, 9, 11) */
		texto_num(x, a, sizeof a);
		texto_num(ult_num, b, sizeof b);
		r = en_euros(opera(x, ult_op, ult_num));
		fmt(cuenta_txt, sizeof cuenta_txt, "%s %s %s =", a, simbolo(ult_op), b);
		if (modo == M_OFICINA) {
			texto_num(r, c, sizeof c);
			a_cinta("%s %s %s = %s", a, simbolo(ult_op), b, c);
		}
	} else {
		r = en_euros(x);
		texto_num(r, a, sizeof a);
		fmt(cuenta_txt, sizeof cuenta_txt, "%s =", a);
	}
	if (!r.error)
		a_historial(cuenta_txt, r);
	acum = r;
	muestra(r);
}

/* el tanto por ciento: 200 + 10 % = 220 (el 10 % de 200); 200 × 10 % = 20 */
static void porcentaje(void)
{
	dec x = actual(), r;

	if (modo == M_CIENTIFICA || !op_pend)
		r = dec_div(x, dec_ent(100));
	else if (op_pend == K_SUMA || op_pend == K_RESTA)
		r = dec_div(dec_mul(acum, x), dec_ent(100));
	else
		r = dec_div(x, dec_ent(100));
	entrada[0] = 0;
	valor = r;
	nuevo = 0;	/* (cuenta como escrito: lo toma la operación pendiente) */
	pon_error(r);
}

/* las de un número: lo cambian al momento */
static void unaria(int k)
{
	dec x = actual(), r = x;
	char a[48], f[48];
	const char *nom = NULL;

	texto_num(x, a, sizeof a);
	if (func_txt[0])
		copia(a, func_txt, sizeof a);
	switch (k) {
	case K_SIGNO:
		if (entrada[0]) {
			/* mientras se escribe, solo el signo de lo escrito */
			if (entrada[0] == '-')
				memmove(entrada, entrada + 1, largo(entrada));
			else if (largo(entrada) + 1 < sizeof entrada) {
				memmove(entrada + 1, entrada, largo(entrada) + 1);
				entrada[0] = '-';
			}
			return;
		}
		r = dec_opuesto(x);
		nom = "\xe2\x88\x92";
		break;
	case K_INV1X: r = dec_div(dec_ent(1), x); nom = "1/"; break;
	case K_CUAD: r = dec_mul(x, x); nom = "sqr"; break;
	case K_RAIZ: r = dec_raiz(x); nom = "\xe2\x88\x9a"; break;
	case K_FACT: r = dec_fact(x); nom = "fact"; break;
	case K_ABS: r = dec_abs(x); nom = "abs"; break;
	case K_LOG: r = dec_fun(F_LOG, x, 0); nom = "log"; break;
	case K_LN: r = dec_fun(F_LN, x, 0); nom = "ln"; break;
	case K_EXP10: r = dec_fun(F_EXP10, x, 0); nom = "10^"; break;
	case K_EXPE: r = dec_fun(F_EXP, x, 0); nom = "e^"; break;
	case K_SEN: r = dec_fun(inv ? F_ASEN : F_SEN, x, !radianes); nom = inv ? "asen" : "sen"; break;
	case K_COS: r = dec_fun(inv ? F_ACOS : F_COS, x, !radianes); nom = inv ? "acos" : "cos"; break;
	case K_TAN: r = dec_fun(inv ? F_ATAN : F_TAN, x, !radianes); nom = inv ? "atan" : "tan"; break;
	case K_PI: r = dec_pi(); nom = NULL; copia(a, "\xcf\x80", sizeof a); break;
	case K_E: r = dec_e(); nom = NULL; copia(a, "e", sizeof a); break;
	}
	if (k == K_PI || k == K_E)
		copia(f, a, sizeof f);
	else
		fmt(f, sizeof f, "%s(%s)", nom ? nom : "", a);
	if (tras_igual) {
		n_pz = 0;
		tras_igual = 0;
		cuenta_txt[0] = 0;
	}
	if (modo == M_CIENTIFICA && (k == K_PI || k == K_E || ultima_clase() != 0))
		copia(func_txt, f, sizeof func_txt);
	else
		func_txt[0] = 0;
	if (modo != M_CIENTIFICA)
		fmt(cuenta_txt, sizeof cuenta_txt, "%s", f);
	if ((k == K_SEN || k == K_COS || k == K_TAN) && inv)
		inv = 0;	/* (Inv vale para una) */
	entrada[0] = 0;
	valor = en_euros(r);
	nuevo = 0;	/* (lo toma la operación de después, como lo escrito) */
	pon_error(r);
}

/* el IVA (oficina): base y total */
static void iva(int k)
{
	dec x = actual(), t = dec_ent(IVAS[tipo_iva]), cien = dec_ent(100), base, cuota, total;
	char a[64], b[64], c[64];

	if (k == K_MASIVA) {
		base = dec_redondea(x, 2);
		cuota = dec_redondea(dec_div(dec_mul(base, t), cien), 2);
		total = dec_suma(base, cuota);
		texto_num(base, a, sizeof a);
		texto_num(cuota, b, sizeof b);
		texto_num(total, c, sizeof c);
		a_cinta("%s base", a);
		a_cinta("%s IVA %d %%", b, IVAS[tipo_iva]);
		a_cinta("\xe2\x80\x94\xe2\x80\x94 %s total", c);
		fmt(cuenta_txt, sizeof cuenta_txt, "%s + IVA %d %% (%s) =", a, IVAS[tipo_iva], b);
		a_historial(cuenta_txt, total);
		muestra(total);
	} else {
		total = dec_redondea(x, 2);
		base = dec_redondea(dec_div(dec_mul(total, cien), dec_suma(cien, t)), 2);
		cuota = dec_resta(total, base);
		texto_num(total, a, sizeof a);
		texto_num(base, b, sizeof b);
		texto_num(cuota, c, sizeof c);
		a_cinta("%s total", a);
		a_cinta("%s IVA %d %%", c, IVAS[tipo_iva]);
		a_cinta("\xe2\x80\x94\xe2\x80\x94 %s base", b);
		fmt(cuenta_txt, sizeof cuenta_txt, "%s sin IVA %d %% (%s) =", a, IVAS[tipo_iva], c);
		a_historial(cuenta_txt, base);
		muestra(base);
	}
	op_pend = 0;
	acum = valor;
}

static void retencion(void)
{
	dec base = dec_redondea(actual(), 2), r = dec_redondea(dec_div(dec_mul(base, dec_ent(15)), dec_ent(100)), 2), liq;
	char a[64], b[64], c[64];

	liq = dec_resta(base, r);
	texto_num(base, a, sizeof a);
	texto_num(r, b, sizeof b);
	texto_num(liq, c, sizeof c);
	a_cinta("%s base", a);
	a_cinta("%s retención 15 %%", b);
	a_cinta("\xe2\x80\x94\xe2\x80\x94 %s líquido", c);
	fmt(cuenta_txt, sizeof cuenta_txt, "%s \xe2\x88\x92 retención 15 %% (%s) =", a, b);
	a_historial(cuenta_txt, liq);
	op_pend = 0;
	muestra(liq);
	acum = liq;
}

static void escribe_cifra(const char *c)
{
	if (nuevo || tras_igual) {
		if (tras_igual) {
			n_pz = 0;
			tras_igual = 0;
			cuenta_txt[0] = 0;
		}
		entrada[0] = 0;
		nuevo = 0;
		func_txt[0] = 0;
		error_txt[0] = 0;
	}
	if (!strcmp(c, ",")) {
		if (strchr(entrada, ',') || strchr(entrada, 'E'))
			return;
		if (!entrada[0] || !strcmp(entrada, "-"))
			anade(entrada, "0", sizeof entrada);
	} else {
		/* sin ceros a la izquierda; hasta 16 cifras */
		int cifras = 0;
		const char *p;

		for (p = entrada; *p; p++)
			cifras += *p >= '0' && *p <= '9';
		if (cifras + (int)largo(c) > 16 && !strchr(entrada, 'E'))
			return;
		if (modo == M_OFICINA && strchr(entrada, ',') && (int)largo(strchr(entrada, ',')) - 1 + (int)largo(c) > 4)
			return;
		if (!strcmp(entrada, "0") || !strcmp(entrada, "-0"))
			entrada[largo(entrada) - 1] = 0;
		if (!entrada[0] && !strcmp(c, "00")) {
			anade(entrada, "0", sizeof entrada);
			return;
		}
	}
	anade(entrada, c, sizeof entrada);
}

static void memoria_op(int k)
{
	dec x = actual();
	char t[64];

	switch (k) {
	case K_MC: hay_memoria = 0; memoria = dec_cero(); break;
	case K_MR:
		if (!hay_memoria)
			return;
		entrada[0] = 0;
		valor = memoria;
		nuevo = 0;
		if (modo == M_CIENTIFICA) {
			texto_num(memoria, func_txt, sizeof func_txt);
		}
		break;
	case K_MMAS: memoria = dec_suma(hay_memoria ? memoria : dec_cero(), x); hay_memoria = 1; nuevo = 1; break;
	case K_MMENOS: memoria = dec_resta(hay_memoria ? memoria : dec_cero(), x); hay_memoria = 1; nuevo = 1; break;
	case K_MS: memoria = x; hay_memoria = 1; nuevo = 1; break;
	}
	if (hay_memoria) {
		texto_num(memoria, t, sizeof t);
		dice("calculadora: memoria %s", t);
	}
}

static void pulsa(int k)
{
	error_txt[0] = 0;
	if (k >= K_0 && k <= K_9) {
		char c[2] = { (char)('0' + k - K_0), 0 };

		escribe_cifra(c);
	} else
		switch (k) {
		case K_00: escribe_cifra("00"); break;
		case K_COMA: escribe_cifra(","); break;
		case K_EXP:
			if (modo == M_CIENTIFICA) {
				if (nuevo || !entrada[0])
					escribe_cifra("1");
				if (!strchr(entrada, 'E'))
					anade(entrada, "E", sizeof entrada);
			}
			break;
		case K_SUMA:
		case K_RESTA:
		case K_MUL:
		case K_DIV:
		case K_POT:
		case K_RAIZN:
			if (modo == M_CIENTIFICA)
				cientifica_op(k);
			else if (k != K_POT && k != K_RAIZN)
				bolsillo_op(k);
			break;
		case K_IGUAL:
			if (modo == M_CIENTIFICA)
				cientifica_igual();
			else
				bolsillo_igual();
			break;
		case K_PORC: porcentaje(); break;
		case K_CE:
			entrada[0] = 0;
			valor = dec_cero();
			func_txt[0] = 0;
			nuevo = 1;
			break;
		case K_C:
			if (modo == M_OFICINA && (op_pend || n_cinta))
				a_cinta("\xe2\x80\x94\xe2\x80\x94 C");
			limpia_todo();
			break;
		case K_RETRO:
			if (entrada[0] && !nuevo) {
				u32 n = largo(entrada);

				entrada[n - 1] = 0;
				if (!strcmp(entrada, "-"))
					entrada[0] = 0;
			}
			break;
		case K_INV: inv = !inv; break;
		case K_GRAD: radianes = !radianes; break;
		case K_ABRE:
			if (modo == M_CIENTIFICA) {
				if (tras_igual) {
					n_pz = 0;
					tras_igual = 0;
				}
				if (n_pz < MAX_PZ - 2 && (ultima_clase() == 1 || ultima_clase() == 2 || ultima_clase() < 0)) {
					pz[n_pz].clase = 2;
					copia(pz[n_pz].txt, "(", sizeof pz[0].txt);
					n_pz++;
					entrada[0] = 0;
					nuevo = 1;
					rehace_cuenta();
				}
			}
			break;
		case K_CIERRA:
			if (modo == M_CIENTIFICA) {
				int i, abiertos = 0;

				for (i = 0; i < n_pz; i++)
					abiertos += pz[i].clase == 2 ? 1 : pz[i].clase == 3 ? -1 : 0;
				if (abiertos > 0 && n_pz < MAX_PZ - 2) {
					pz_numero();
					pz[n_pz].clase = 3;
					copia(pz[n_pz].txt, ")", sizeof pz[0].txt);
					n_pz++;
					rehace_cuenta();
					entrada[0] = 0;
					nuevo = 1;
				}
			}
			break;
		case K_MC:
		case K_MR:
		case K_MMAS:
		case K_MMENOS:
		case K_MS:
			memoria_op(k);
			break;
		case K_MASIVA:
		case K_MENOSIVA:
			iva(k);
			break;
		case K_TIPOIVA:
			tipo_iva = (tipo_iva + 1) % 4;
			ap_avisa("El IVA, al %d %%", IVAS[tipo_iva]);
			break;
		case K_RETENCION: retencion(); break;
		default:
			unaria(k);
			break;
		}
	A.sucio = 1;
	if (!solo_texto) {
		char t[80];

		if (error_txt[0])
			copia(t, error_txt, sizeof t);
		else if (entrada[0])
			texto_entrada(t, sizeof t);
		else
			texto_num(valor, t, sizeof t);
		dice("calculadora: pantalla %s", t);
	}
}

static void pon_modo(int m)
{
	if (m == modo)
		return;
	if (m != M_CONVERSOR && modo != M_CONVERSOR) {
		dec x = actual();

		limpia_todo();
		valor = en_euros(x);
		if (m == M_OFICINA)
			valor = dec_redondea(x, 2);
	}
	modo = m;
	A.cinta.activa = m;
	encima = pulsada = -1;
	A.sucio = 1;
	{
		char nom[40];

		ui_sin_amp(A.cinta.p[m].nombre, nom, sizeof nom, NULL);
		dice("calculadora: modo %s", nom);
	}
}

/* ---- copiar y pegar ---- */
static void copia_numero(void)
{
	char t[80], u[80];
	u32 i, k = 0;

	if (entrada[0])
		copia(t, entrada, sizeof t);
	else
		dec_texto(valor, t, sizeof t, 18, 0, decimales_modo());
	for (i = 0; t[i] && k + 1 < sizeof u; i++)
		u[k++] = t[i];
	u[k] = 0;
	so_al_portapapeles(u, largo(u));
	ap_avisa("Copiado: %s", u);
}

static void pega_numero(void)
{
	u32 n;
	char *t = so_del_portapapeles(&n);
	dec d;

	if (!t)
		return;
	if (n > 60)
		t[60] = 0;
	if (dec_lee(t, &d)) {
		if (tras_igual) {
			n_pz = 0;
			tras_igual = 0;
		}
		entrada[0] = 0;
		valor = en_euros(d);
		nuevo = 0;
		func_txt[0] = 0;
		ap_avisa("Pegado");
	} else
		ap_avisa("Lo del portapapeles no es un número");
	so_suelta(t);
}

static void copia_lista(int cinta)
{
	bufer b = { 0 };
	int i;

	if (cinta)
		for (i = 0; i < n_cinta; i++) {
			buf_txt(&b, cinta_l[i]);
			buf_txt(&b, "\n");
		}
	else
		for (i = 0; i < n_hist; i++) {
			char t[80];

			texto_num(hist_res[i], t, sizeof t);
			buf_fmt(&b, "%s %s\n", hist_cuenta[i], t);
		}
	if (b.n) {
		so_al_portapapeles((char *)b.d, b.n);
		ap_avisa(cinta ? "La cinta, copiada (%d líneas)" : "El historial, copiado (%d cuentas)", cinta ? n_cinta : n_hist);
	}
	buf_suelta(&b);
}

static void guarda_cinta(void)
{
	char r[300];
	struct tm m;
	void *f;
	const char *err = NULL;
	int i;

	ap_local(ap_ahora(), &m);
	fmt(r, sizeof r, "%c:\\DOCUMENT\\Cinta %04d-%02d-%02d %02d%02d.txt", so_unidad_sistema(), m.tm_year + 1900, m.tm_mon + 1, m.tm_mday, m.tm_hour, m.tm_min);
	f = so_crea(r, &err);
	if (!f) {
		ap_avisa("No se puede guardar la cinta: %s", err ? err : "?");
		return;
	}
	for (i = 0; i < n_cinta; i++) {
		so_escribe(f, cinta_l[i], largo(cinta_l[i]));
		so_escribe(f, "\n", 1);
	}
	so_cierra(f);
	ap_avisa("La cinta, en Documentos: %s", sin_carpeta(r));
	dice("calculadora: cinta guardada %s", r);
}

/* ---- el conversor ---- */
static long double conv_valor(int *ok)
{
	dec d;

	*ok = dec_lee(conv_entrada, &d);
	return *ok ? dec_real(d) : 0;
}

static void conv_texto(long double v, char *t, int cabe)
{
	dec d = dec_de_real(v, 12);

	dec_texto(d, t, cabe, 12, 1, -1);
}

static void conv_pon_mag(int m)
{
	mag = m;
	u_de = magnitudes[m].de;
	u_a = magnitudes[m].a;
	conv_nuevo = 1;
	A.sucio = 1;
	dice("calculadora: conversor %s", magnitudes[m].nombre);
}

static void conv_dice(void)
{
	int ok;
	long double v = conv_valor(&ok), r;
	char a[80], b[80];

	if (ok && convierte(mag, u_de, u_a, v, &r)) {
		conv_texto(v, a, sizeof a);
		conv_texto(r, b, sizeof b);
		dice("calculadora: convierte %s %s = %s %s", a, magnitudes[mag].u[u_de].simbolo, b, magnitudes[mag].u[u_a].simbolo);
	}
}

static void conv_tecla(u32 t)
{
	u32 n = largo(conv_entrada);

	if ((t >= '0' && t <= '9') || t == ',' || t == '.' || t == '-') {
		if (conv_nuevo && t != '-') {
			copia(conv_entrada, "0", sizeof conv_entrada);
			n = 1;
		}
		conv_nuevo = 0;
		if (t == '.')
			t = ',';
		if (t == ',' && strchr(conv_entrada, ','))
			return;
		if (t == '-') {
			if (conv_entrada[0] == '-')
				memmove(conv_entrada, conv_entrada + 1, n);
			else if (n + 1 < sizeof conv_entrada) {
				memmove(conv_entrada + 1, conv_entrada, n + 1);
				conv_entrada[0] = '-';
			}
		} else if (n + 1 < sizeof conv_entrada && n < 20) {
			if (!strcmp(conv_entrada, "0") && t != ',')
				conv_entrada[0] = 0;
			n = largo(conv_entrada);
			conv_entrada[n] = (char)t;
			conv_entrada[n + 1] = 0;
		}
	} else if (t == SO_RETROCESO) {
		if (n)
			conv_entrada[n - 1] = 0;
		if (!conv_entrada[0])
			copia(conv_entrada, "0", sizeof conv_entrada);
	} else if (t == SO_ESC || t == SO_T_SUPR) {
		copia(conv_entrada, "0", sizeof conv_entrada);
	} else if (t == SO_T_ARRIBA || t == SO_T_ABAJO) {
		int m = mag + (t == SO_T_ABAJO ? 1 : -1);

		if (m >= 0 && m < n_magnitudes)
			conv_pon_mag(m);
	} else
		return;
	A.sucio = 1;
	conv_dice();
}

/* ---- pintar ---- */
static int numero_grande(lienzo *l, int x, int y, int an, int al, const char *t, u32 c)
{
	int p = al * 3 / 4 * 72 / 96;	/* (los puntos de la letra que caben de alto) */

	if (p > ui_esc(44))
		p = ui_esc(44);
	while (p > 10 && ap_ancho_grande(t, p, 0) > an)
		p--;
	ap_texto_grande(l, x + an - ap_ancho_grande(t, p, 0), y + al - al / 5, t, p, c, 0);
	return p;
}

static void pinta_pantalla(int x, int y, int an, int al)
{
	lienzo *l = &A.l;
	char t[120], ind[200];
	int U = lz_ui_alto(), pad = ui_esc(12);

	lz_redondeado(l, x, y, an, al, ui_esc(8), ui_t->campo);
	lz_marco_redondeado(l, x, y, an, al, ui_esc(8), ui_t->raya_fuerte);
	/* los indicadores (con su texto) a la izquierda, la cuenta a la derecha */
	ind[0] = 0;
	if (hay_memoria) {
		char m[64];

		texto_num(memoria, m, sizeof m);
		fmt(ind, sizeof ind, "M = %s", m);
	}
	if (modo == M_CIENTIFICA) {
		anade(ind, ind[0] ? "  \xc2\xb7  " : "", sizeof ind);
		anade(ind, radianes ? "Radianes" : "Grados", sizeof ind);
		if (inv)
			anade(ind, "  \xc2\xb7  Inv", sizeof ind);
	}
	if (modo == M_OFICINA) {
		char iv[40];

		fmt(iv, sizeof iv, "%sIVA %d %%  \xc2\xb7  euros", ind[0] ? "  \xc2\xb7  " : "", IVAS[tipo_iva]);
		anade(ind, iv, sizeof ind);
	}
	lz_ui(l, x + pad, y + pad / 2 + lz_ui_base(), ind, UI_TINTA_GRIS);
	{
		const char *ct = cuenta_txt;
		char cc[420];

		copia(cc, ct, sizeof cc);
		if (op_pend && modo != M_CIENTIFICA && !tras_igual) {
			/* (la de bolsillo: lo de antes y la operación) */
		}
		while (cc[0] && lz_ui_ancho(cc) > an - 2 * pad - lz_ui_ancho(ind) - ui_esc(20)) {
			/* lo del principio, fuera (con «…») */
			u32 k = 1;

			while (cc[k] && ((u8)cc[k] & 0xC0) == 0x80)
				k++;
			memmove(cc, cc + k, largo(cc + k) + 1);
			if (largo(cc) > 3 && !empieza(cc, "\xe2\x80\xa6")) {
				char z[420];

				fmt(z, sizeof z, "\xe2\x80\xa6%s", cc + 3);
				copia(cc, z, sizeof cc);
			}
		}
		lz_ui(l, x + an - pad - lz_ui_ancho(cc), y + pad / 2 + U + lz_ui_base() + ui_esc(2), cc, UI_TINTA_GRIS);
	}
	if (error_txt[0])
		copia(t, error_txt, sizeof t);
	else if (entrada[0])
		texto_entrada(t, sizeof t);
	else
		texto_num(valor, t, sizeof t);
	numero_grande(l, x + pad, y + pad / 2 + 2 * U + ui_esc(4), an - 2 * pad, al - 2 * U - pad - ui_esc(4), t, UI_TINTA);
}

static void pinta_teclas(int x, int y, int an, int al)
{
	int n, i, cols = 0, filas = 0, g = ui_esc(6);
	const tecla_t *t = teclas(&n);

	for (i = 0; i < n; i++) {
		if (t[i].col + t[i].an > cols)
			cols = t[i].col + t[i].an;
		if (t[i].fila + t[i].al > filas)
			filas = t[i].fila + t[i].al;
	}
	n_tk = n;
	for (i = 0; i < n; i++) {
		int cw = (an - g * (cols - 1)), ch = (al - g * (filas - 1));
		int kx = x + t[i].col * cw / cols + t[i].col * g, ky = y + t[i].fila * ch / filas + t[i].fila * g;
		int kw = t[i].an * cw / cols + (t[i].an - 1) * g, kh = t[i].al * ch / filas + (t[i].al - 1) * g;
		const char *rot = inv && t[i].rot_inv ? t[i].rot_inv : t[i].rot;
		char r[40];
		int act = (t[i].k == K_INV && inv) || (t[i].k == K_GRAD && radianes);

		if (t[i].k == K_GRAD)
			rot = radianes ? "Radianes" : "Grados";
		if (t[i].k == K_TIPOIVA) {
			fmt(r, sizeof r, "IVA %d %%", IVAS[tipo_iva]);
			rot = r;
		}
		tk[i].x = kx;
		tk[i].y = ky;
		tk[i].an = kw;
		tk[i].al = kh;
		ap_boton(&A.l, kx, ky, kw, kh, rot, t[i].estilo, i == encima, i == pulsada, i == foco_k, act);
	}
}

static void pinta_panel(void)
{
	lienzo *l = &A.l;
	int x = px_panel, y = py_panel, an = an_panel, al = al_panel, U = lz_ui_alto(), i, n, cinta = modo == M_OFICINA;
	int vis, bh = ui_alto_control(), bw;
	const char *bt[3] = { "Copiar", "Borrar", "Guardar" };

	if (an <= 0)
		return;
	lz_rect(l, x, y, an, al, UI_FONDO);
	lz_raya_v(l, x, y, al, UI_RAYA);
	lz_ui_negrita(l, x + ui_esc(14), y + ui_esc(10) + lz_ui_base(), cinta ? "Cinta" : "Historial", UI_TINTA);
	lz_rect(l, x + ui_esc(14), y + ui_esc(10) + U + ui_esc(3), lz_ui_ancho_negrita(cinta ? "Cinta" : "Historial"), ui_esc(3), UI_ACENTO);
	y_panel_lista = y + U + ui_esc(24);
	fila_panel = cinta ? U + ui_esc(4) : 2 * U + ui_esc(10);
	vis = (al - (y_panel_lista - y) - bh - ui_esc(20)) / fila_panel;
	n = cinta ? n_cinta : n_hist;
	{
		int *prim = cinta ? &cinta_primera : &hist_primera;

		if (*prim > n - vis)
			*prim = n - vis;
		if (*prim < 0)
			*prim = 0;
		lz_recorte(l, x + 1, y_panel_lista, an - 1, vis * fila_panel);
		for (i = 0; i < vis && *prim + i < n; i++) {
			int k = *prim + i, ry = y_panel_lista + i * fila_panel;

			if (cinta) {
				/* la cinta: alineada a la derecha, como en papel, con letra de máquina */
				const char *ln = cinta_l[k];
				int w = lz_ancho(ap_cara_mono(0), ui_esc(13) * 4, 0, ln);

				lz_texto(l, ap_cara_mono(0), ui_esc(13) * 4, 0, x + an - ui_esc(14) - w, ry + lz_ui_base(), ln, empieza(ln, "\xe2\x80\x94") ? UI_TINTA : UI_TINTA);
				if (empieza(ln, "\xe2\x80\x94"))
					lz_raya_h(l, x + ui_esc(14), ry - 1, an - ui_esc(28), UI_RAYA_FUERTE);
			} else {
				char r[80];

				texto_num(hist_res[k], r, sizeof r);
				lz_ui(l, x + an - ui_esc(14) - lz_ui_ancho(hist_cuenta[k]), ry + lz_ui_base(), hist_cuenta[k], UI_TINTA_GRIS);
				lz_ui_negrita(l, x + an - ui_esc(14) - lz_ui_ancho_negrita(r), ry + U + ui_esc(2) + lz_ui_base(), r, UI_TINTA);
				lz_raya_h(l, x + ui_esc(14), ry + fila_panel - ui_esc(4), an - ui_esc(28), UI_RAYA);
			}
		}
		lz_sin_recorte(l);
		if (!n)
			lz_ui(l, x + ui_esc(14), y_panel_lista + lz_ui_base(), cinta ? "(vacía)" : "(aún no hay cuentas)", UI_TINTA_GRIS);
	}
	/* los botones de abajo */
	bw = (an - ui_esc(28) - 2 * ui_esc(8)) / (cinta ? 3 : 2);
	for (i = 0; i < (cinta ? 3 : 2); i++) {
		int bx = x + ui_esc(14) + i * (bw + ui_esc(8)), by = y + al - bh - ui_esc(12);

		btn_panel[i][0] = bx;
		btn_panel[i][1] = by;
		btn_panel[i][2] = bw;
		btn_panel[i][3] = bh;
		ap_boton(l, bx, by, bw, bh, bt[i], AB_NORMAL, encima == 100 + i, pulsada == 100 + i, 0, 0);
	}
	if (!cinta)
		btn_panel[2][2] = 0;
}

static void pinta_conversor(int x, int y, int an, int al)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), i, lw = ui_esc(190), fila = U + ui_esc(12), ok;
	int cx = x + lw + ui_esc(16), cw = an - lw - ui_esc(32), cy = y + ui_esc(16), hcampo = 2 * U + ui_esc(24);
	const magnitud *g = &magnitudes[mag];
	long double v = conv_valor(&ok), r;
	char a[80], b[80];

	/* las magnitudes, a la izquierda (la elegida, en negrita y con su raya) */
	lz_rect(l, x, y, lw, al, UI_FONDO);
	lz_raya_v(l, x + lw, y, al, UI_RAYA);
	conv_mag_x = x;
	conv_mag_y = y + ui_esc(8);
	conv_mag_an = lw;
	conv_mag_fila = fila;
	for (i = 0; i < n_magnitudes; i++) {
		int ry = conv_mag_y + i * fila;

		if (i == mag) {
			lz_redondeado(l, x + ui_esc(6), ry, lw - ui_esc(12), fila - ui_esc(2), ui_esc(6), UI_PULSADO);
			lz_rect(l, x + ui_esc(6), ry + ui_esc(4), ui_esc(4), fila - ui_esc(10), UI_ACENTO);
			lz_ui_negrita(l, x + ui_esc(18), ry + (fila - U) / 2 + lz_ui_base(), magnitudes[i].nombre, UI_TINTA);
		} else {
			if (encima == 200 + i)
				lz_redondeado(l, x + ui_esc(6), ry, lw - ui_esc(12), fila - ui_esc(2), ui_esc(6), UI_ENCIMA);
			lz_ui(l, x + ui_esc(18), ry + (fila - U) / 2 + lz_ui_base(), magnitudes[i].nombre, UI_TINTA);
		}
	}
	/* de y a: el campo (lo escrito) y la unidad (un botón con ▾) */
	for (i = 0; i < 2; i++) {
		int fy = cy + i * (hcampo + U + ui_esc(18)), uw = cw * 2 / 5;
		const unidad *u = &g->u[i ? u_a : u_de];
		char ut[120];

		lz_ui(l, cx, fy + lz_ui_base(), i ? "Es igual a" : "Valor (escríbalo)", UI_TINTA_GRIS);
		fy += U + ui_esc(4);
		lz_redondeado(l, cx, fy, cw - uw - ui_esc(10), hcampo, ui_esc(8), ui_t->campo);
		lz_marco_redondeado(l, cx, fy, cw - uw - ui_esc(10), hcampo, ui_esc(8), i ? UI_RAYA_FUERTE : UI_ACENTO);
		if (!i)
			lz_marco_redondeado(l, cx + 1, fy + 1, cw - uw - ui_esc(10) - 2, hcampo - 2, ui_esc(7), UI_ACENTO);
		if (!i)
			copia(a, conv_entrada, sizeof a);
		else if (ok && convierte(mag, u_de, u_a, v, &r))
			conv_texto(r, a, sizeof a);
		else
			copia(a, ok ? "No se puede" : "\xe2\x80\x94", sizeof a);
		numero_grande(l, cx + ui_esc(12), fy, cw - uw - ui_esc(34), hcampo, a, UI_TINTA);
		fmt(ut, sizeof ut, "%s (%s)", u->nombre, u->simbolo);
		px_conv[i][0] = cx + cw - uw;
		px_conv[i][1] = fy;
		px_conv[i][2] = uw;
		px_conv[i][3] = hcampo;
		ap_boton(l, cx + cw - uw, fy, uw - ui_esc(22), hcampo, ut, AB_NORMAL, encima == 300 + i, 0, 0, 0);
		lz_linea(l, (cx + cw - ui_esc(18)) * 16, (fy + hcampo / 2 - ui_esc(2)) * 16, (cx + cw - ui_esc(13)) * 16, (fy + hcampo / 2 + ui_esc(3)) * 16, 24, UI_TINTA);
		lz_linea(l, (cx + cw - ui_esc(13)) * 16, (fy + hcampo / 2 + ui_esc(3)) * 16, (cx + cw - ui_esc(8)) * 16, (fy + hcampo / 2 - ui_esc(2)) * 16, 24, UI_TINTA);
	}
	/* cambiar de lado y copiar */
	{
		int by = cy + 2 * (hcampo + U + ui_esc(18)), bw = ui_esc(176), bh = ui_alto_control();

		conv_swap[0] = cx;
		conv_swap[1] = by;
		conv_swap[2] = bw;
		conv_swap[3] = bh;
		ap_boton(l, cx, by, bw, bh, "\xe2\x87\x85 Al revés", AB_NORMAL, encima == 310, 0, 0, 0);
		conv_copia[0] = cx + bw + ui_esc(10);
		conv_copia[1] = by;
		conv_copia[2] = bw;
		conv_copia[3] = bh;
		ap_boton(l, cx + bw + ui_esc(10), by, bw, bh, "Copiar el resultado", AB_NORMAL, encima == 311, 0, 0, 0);
	}
	/* el valor en todas las unidades */
	{
		int ty = cy + 2 * (hcampo + U + ui_esc(18)) + ui_alto_control() + ui_esc(16), k, col2 = cx + cw / 2;

		lz_ui_negrita(l, cx, ty + lz_ui_base(), "En todas las unidades", UI_TINTA);
		ty += U + ui_esc(10);
		for (k = 0; k < g->n && ty + U < y + al; k++) {
			if (ok && convierte(mag, u_de, k, v, &r))
				conv_texto(r, b, sizeof b);
			else
				copia(b, "\xe2\x80\x94", sizeof b);
			fmt(a, sizeof a, "%s", g->u[k].nombre);
			if (k == u_a || k == u_de)
				lz_ui_negrita(l, cx, ty + lz_ui_base(), a, UI_TINTA);
			else
				lz_ui(l, cx, ty + lz_ui_base(), a, UI_TINTA_GRIS);
			fmt(a, sizeof a, "%s %s", b, g->u[k].simbolo);
			lz_ui(l, col2 + cw / 2 - lz_ui_ancho(a), ty + lz_ui_base(), a, UI_TINTA);
			lz_punteada_h(l, cx, ty + U + ui_esc(1), cw, UI_RAYA);
			ty += U + ui_esc(6);
		}
	}
}

static void pinta(void)
{
	lienzo *l = &A.l;
	int y0, y1, an = l->an, x, w, g = ui_esc(14);
	char est[200];

	lz_sin_recorte(l);
	lz_rect(l, 0, 0, l->an, l->al, ui_t->fondo2);
	y0 = ap_cinta_pinta();
	y1 = l->al - ap_estado_alto();
	an_panel = 0;
	if (modo == M_CONVERSOR) {
		pinta_conversor(0, y0, an, y1 - y0);
		fmt(est, sizeof est, "%s|Conversor", magnitudes[mag].nombre);
	} else {
		/* el panel del historial o de la cinta, a la derecha si cabe */
		w = an;
		if (an >= ui_esc(620)) {
			an_panel = an * 34 / 100;
			if (an_panel < ui_esc(230))
				an_panel = ui_esc(230);
			w = an - an_panel;
			px_panel = w;
			py_panel = y0;
			al_panel = y1 - y0;
		}
		x = g;
		{
			int alp = (y1 - y0) * 26 / 100;

			if (alp < 3 * lz_ui_alto() + ui_esc(30))
				alp = 3 * lz_ui_alto() + ui_esc(30);
			pinta_pantalla(x, y0 + g, w - 2 * g, alp);
			pinta_teclas(x, y0 + 2 * g + alp, w - 2 * g, y1 - y0 - alp - 3 * g);
		}
		pinta_panel();
		{
			char nom[40];

			ui_sin_amp(A.cinta.p[modo].nombre, nom, sizeof nom, NULL);
			fmt(est, sizeof est, "%s|%s", modo == M_OFICINA ? "Euros con dos decimales" : modo == M_CIENTIFICA ? "Con la prioridad de siempre" : "De izquierda a derecha", nom);
		}
	}
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
}

/* ---- el ratón y el teclado ---- */
static int tecla_en(int x, int y)
{
	int i;

	if (modo == M_CONVERSOR) {
		if (ap_en(x, y, conv_mag_x, conv_mag_y, conv_mag_an, n_magnitudes * conv_mag_fila))
			return 200 + (y - conv_mag_y) / conv_mag_fila;
		for (i = 0; i < 2; i++)
			if (ap_en(x, y, px_conv[i][0], px_conv[i][1], px_conv[i][2], px_conv[i][3]))
				return 300 + i;
		if (ap_en(x, y, conv_swap[0], conv_swap[1], conv_swap[2], conv_swap[3]))
			return 310;
		if (ap_en(x, y, conv_copia[0], conv_copia[1], conv_copia[2], conv_copia[3]))
			return 311;
		return -1;
	}
	for (i = 0; i < n_tk; i++)
		if (ap_en(x, y, tk[i].x, tk[i].y, tk[i].an, tk[i].al))
			return i;
	if (an_panel > 0) {
		for (i = 0; i < 3; i++)
			if (btn_panel[i][2] > 0 && ap_en(x, y, btn_panel[i][0], btn_panel[i][1], btn_panel[i][2], btn_panel[i][3]))
				return 100 + i;
		if (modo != M_OFICINA && x >= px_panel && y >= y_panel_lista && fila_panel > 0) {
			int k = hist_primera + (y - y_panel_lista) / fila_panel;

			if (k >= 0 && k < n_hist)
				return 1000 + k;
		}
	}
	return -1;
}

static void menu_unidades(int lado)
{
	char t[2000];
	int i;
	const magnitud *g = &magnitudes[mag];

	t[0] = 0;
	for (i = 0; i < g->n; i++) {
		char x[120];

		fmt(x, sizeof x, "%s%s (%s)", i ? "|" : "", g->u[i].nombre, g->u[i].simbolo);
		anade(t, x, sizeof t);
	}
	so_menu(A.v, px_conv[lado][0], px_conv[lado][1] + px_conv[lado][3], t, 0, 0x6100 + (u32)lado);
}

static void accion(int e)
{
	int n;
	const tecla_t *t = teclas(&n);

	if (e >= 0 && e < n && modo != M_CONVERSOR) {
		pulsa(t[e].k);
		return;
	}
	if (e >= 100 && e < 103) {
		int cinta = modo == M_OFICINA;

		if (e == 100)
			copia_lista(cinta);
		else if (e == 101) {
			if (cinta)
				n_cinta = 0;
			else
				n_hist = 0;
			ap_avisa(cinta ? "La cinta, borrada" : "El historial, borrado");
		} else if (e == 102 && cinta)
			guarda_cinta();
	} else if (e >= 200 && e < 200 + n_magnitudes) {
		conv_pon_mag(e - 200);
		conv_dice();
	} else if (e == 300 || e == 301)
		menu_unidades(e - 300);
	else if (e == 310) {
		int k = u_de, ok;
		long double v = conv_valor(&ok), r;

		u_de = u_a;
		u_a = k;
		if (ok && convierte(mag, u_a, u_de, v, &r)) {
			char b[80];
			dec d = dec_de_real(r, 12);

			dec_texto(d, b, sizeof b, 12, 0, -1);
			copia(conv_entrada, b, sizeof conv_entrada);
		}
		conv_dice();
	} else if (e == 311) {
		int ok;
		long double v = conv_valor(&ok), r;

		if (ok && convierte(mag, u_de, u_a, v, &r)) {
			char b[80];

			dec_texto(dec_de_real(r, 12), b, sizeof b, 12, 0, -1);
			so_al_portapapeles(b, largo(b));
			ap_avisa("Copiado: %s", b);
		}
	} else if (e >= 1000 && e < 1000 + n_hist) {
		/* el historial: ese número, otra vez a la pantalla */
		entrada[0] = 0;
		valor = hist_res[e - 1000];
		nuevo = 0;
		func_txt[0] = 0;
		if (tras_igual) {
			n_pz = 0;
			tras_igual = 0;
		}
		ap_avisa("Del historial");
	}
	A.sucio = 1;
}

static void ayuda(void)
{
	ap_aviso_cuadro("Las teclas de la Calculadora", "Las cifras, + − * (o x) /, la coma (o el punto del teclado numérico), Intro o = (igual), Retroceso (borrar una cifra), Supr (CE), Esc (C), % y F9 (±). R: 1/x, @: raíz, Q: x².\nCientífica: S C T (seno, coseno, tangente), I (Inv), L (log), N (ln), ^ o Y (x^y), ! (n!), P (π), E (Exp), ( y ).\nOficina: I (+IVA), B (−IVA), T (el tipo de IVA).\nCtrl+C copia el número y Ctrl+V lo pega; Ctrl+L, Ctrl+R, Ctrl+P, Ctrl+Q y Ctrl+M: MC, MR, M+, M− y MS. Ctrl+Tab: el modo siguiente. Tab y la barra espaciadora, para ir por las teclas.");
}

static void raton(const so_suceso *s)
{
	int id, e;

	if (ap_raton_cinta(s, &id)) {
		if (id == AP_PESTANA)
			pon_modo(A.cinta.activa);
		else if (id == AP_AYUDA)
			ayuda();
		else if (id >= 0)
			ap_orden_comun(id);
		return;
	}
	e = tecla_en(s->x, s->y);
	if (s->clase == SO_MUEVE) {
		if (e != encima) {
			int n;
			const tecla_t *t = teclas(&n);

			encima = e;
			A.ayuda_encima = (modo != M_CONVERSOR && e >= 0 && e < n) ? t[e].ayuda : NULL;
			A.sucio = 1;
		}
	} else if (s->clase == SO_BAJA && (s->botones & SO_BOTON_IZQ)) {
		pulsada = e;
		foco_k = -1;
		A.sucio = 1;
	} else if (s->clase == SO_SUBE) {
		if (pulsada >= 0 && pulsada == e)
			accion(e);
		pulsada = -1;
		A.sucio = 1;
	}
}

static void rueda(const so_suceso *s)
{
	if (an_panel > 0 && s->x >= px_panel) {
		if (modo == M_OFICINA)
			cinta_primera -= s->pasos * 3;
		else
			hist_primera -= s->pasos;
		A.sucio = 1;
	}
}

static int k_de_letra(u32 c)
{
	switch (c) {
	case '+': return K_SUMA;
	case '-': return K_RESTA;
	case '*': case 'x': case 'X': return K_MUL;
	case '/': return K_DIV;
	case '=': case SO_INTRO: return K_IGUAL;
	case ',': case '.': return K_COMA;
	case '%': return K_PORC;
	case SO_RETROCESO: return K_RETRO;
	case SO_ESC: return K_C;
	case SO_T_SUPR: return K_CE;
	case SO_T_F9: return K_SIGNO;
	case 'r': case 'R': return K_INV1X;
	case '@': return K_RAIZ;
	case 'q': case 'Q': return K_CUAD;
	}
	if (c >= '0' && c <= '9')
		return K_0 + (int)(c - '0');
	if (modo == M_CIENTIFICA)
		switch (c) {
		case 's': case 'S': return K_SEN;
		case 'c': case 'C': return K_COS;
		case 't': case 'T': return K_TAN;
		case 'i': case 'I': return K_INV;
		case 'l': case 'L': return K_LOG;
		case 'n': case 'N': return K_LN;
		case '^': case 'y': case 'Y': return K_POT;
		case '!': return K_FACT;
		case 'p': case 'P': return K_PI;
		case 'e': case 'E': return K_EXP;
		case '(': return K_ABRE;
		case ')': return K_CIERRA;
		}
	if (modo == M_OFICINA)
		switch (c) {
		case 'i': case 'I': return K_MASIVA;
		case 'b': case 'B': return K_MENOSIVA;
		case 't': case 'T': return K_TIPOIVA;
		}
	return K_NADA;
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;
	int k;

	if (ap_tecla_cinta(s)) {
		pon_modo(A.cinta.activa);
		return;
	}
	if (t == SO_T_F1) {
		ayuda();
		return;
	}
	if (s->mods & SO_CON_CONTROL) {
		switch (t) {
		case 3: copia_numero(); return;			/* Ctrl+C */
		case 22: pega_numero(); A.sucio = 1; return;	/* Ctrl+V */
		case 12: pulsa(K_MC); return;			/* Ctrl+L */
		case 18: pulsa(K_MR); return;			/* Ctrl+R */
		case 16: pulsa(K_MMAS); return;			/* Ctrl+P */
		case 17: pulsa(K_MMENOS); return;		/* Ctrl+Q */
		case 13: pulsa(K_MS); return;			/* Ctrl+M */
		}
		return;
	}
	if (modo == M_CONVERSOR) {
		conv_tecla(t);
		return;
	}
	/* (el teclado hasta los botones: Tab, las flechas y la barra) */
	if (t == SO_TAB || t == SO_T_MAYUS_TAB) {
		int n;

		teclas(&n);
		foco_k = foco_k < 0 ? 0 : (foco_k + (t == SO_TAB && !(s->mods & SO_CON_MAYUS) ? 1 : n - 1)) % n;
		A.sucio = 1;
		return;
	}
	if (t == ' ' && foco_k >= 0) {
		accion(foco_k);
		return;
	}
	k = k_de_letra(t);
	if (k != K_NADA)
		pulsa(k);
}

/* ---- sin ventana: --teclas ---- */
static int k_de_nombre(const char *n, u32 len)
{
	int k;

	for (k = 1; k < K_N; k++)
		if (largo(NOMBRE_K[k]) == len && !strncmp(NOMBRE_K[k], n, len))
			return k;
	return K_NADA;
}

static int por_teclas(const char *s)
{
	char t[80];
	int i;

	solo_texto = 1;
	while (*s) {
		int k = K_NADA;

		if (*s == '{') {
			const char *e = strchr(s, '}');

			if (!e)
				break;
			k = k_de_nombre(s + 1, (u32)(e - s - 1));
			if (k == K_NADA)
				dice("calculadora: no sé qué es {%s}", s + 1);
			s = e + 1;
		} else {
			k = k_de_letra((u8)*s);
			s++;
		}
		if (k != K_NADA)
			pulsa(k);
	}
	if (error_txt[0])
		copia(t, error_txt, sizeof t);
	else if (entrada[0])
		texto_entrada(t, sizeof t);
	else
		texto_num(valor, t, sizeof t);
	printf("pantalla: %s\n", t);
	if (hay_memoria) {
		texto_num(memoria, t, sizeof t);
		printf("memoria: %s\n", t);
	}
	for (i = 0; i < n_cinta; i++)
		printf("cinta: %s\n", cinta_l[i]);
	for (i = 0; i < n_hist; i++) {
		texto_num(hist_res[i], t, sizeof t);
		printf("historial: %s %s\n", hist_cuenta[i], t);
	}
	return 0;
}

static int por_convierte(const char *m, const char *de, const char *a, const char *v)
{
	int im = -1, i, j = -1, k = -1, n;
	dec d;
	long double r;
	char t[80];

	for (i = 0; i < n_magnitudes; i++)
		if (iguales_sin_caja(magnitudes[i].nombre, m) || (largo(m) >= 4 && !strncmp(magnitudes[i].nombre, m, largo(m))))
			im = i;
	if (im < 0) {
		printf("no hay esa magnitud: %s\n", m);
		return 1;
	}
	n = magnitudes[im].n;
	for (i = 0; i < n; i++) {
		if (iguales(magnitudes[im].u[i].simbolo, de))
			j = i;
		if (iguales(magnitudes[im].u[i].simbolo, a))
			k = i;
	}
	if (j < 0 || k < 0 || !dec_lee(v, &d)) {
		printf("no sé qué unidad es «%s» o «%s», o «%s» no es un número\n", de, a, v);
		return 1;
	}
	if (!convierte(im, j, k, dec_real(d), &r)) {
		printf("no se puede\n");
		return 1;
	}
	dec_texto(dec_de_real(r, 12), t, sizeof t, 12, 1, -1);
	printf("%s %s = %s %s\n", v, de, t, a);
	return 0;
}

/* ---- el programa ---- */
static ui_pestana pestanas[] = {
	{ "&Estándar", NULL, 0 }, { "&Científica", NULL, 0 }, { "&Oficina", NULL, 0 }, { "Con&versor", NULL, 0 },
};
static ui_boton rapidos[8];

static void menu_elegido(const so_suceso *s)
{
	if (s->etiqueta == 0x6100 || s->etiqueta == 0x6101) {
		if (s->opcion >= 0 && s->opcion < magnitudes[mag].n) {
			if (s->etiqueta == 0x6100)
				u_de = s->opcion;
			else
				u_a = s->opcion;
			conv_dice();
		}
		A.sucio = 1;
		return;
	}
	if (s->etiqueta == AP_ETIQ_MENU) {
		switch (s->opcion) {
		case 0: copia_numero(); break;
		case 1: pega_numero(); break;
		case 2: copia_lista(modo == M_OFICINA); break;
		case 3: ap_acerca("Las cuentas de cada día, la científica, la de oficina con los euros, el IVA y la cinta, y el conversor de unidades. Las cuentas son decimales: 0,1 + 0,2 = 0,3."); break;
		}
		A.sucio = 1;
	}
}

int ofi_principal(const char *args)
{
	so_suceso s;
	char a[400], *p;
	int n;

	ap_mira_args(args);

	copia(a, args ? args : "", sizeof a);
	if (empieza(a, "--teclas ")) {
		p = a + 9;
		if (busca(p, " --oficina"))
			modo = M_OFICINA;
		else if (busca(p, " --cientifica"))
			modo = M_CIENTIFICA;
		if (busca(p, " --rad"))
			radianes = 1;
		{
			char *q = strstr(p, " --");

			if (q)
				*q = 0;
		}
		/* (las comillas de so_argumentos, fuera) */
		if (p[0] == '"') {
			p++;
			if (largo(p) && p[largo(p) - 1] == '"')
				p[largo(p) - 1] = 0;
		}
		return por_teclas(p);
	}
	if (empieza(a, "--convierte ")) {
		char *w[5];
		int k = 0;

		for (p = strtok(a + 12, " "); p && k < 4; p = strtok(NULL, " "))
			w[k++] = p;
		if (k < 4) {
			printf("uso: CALCULADORA --convierte MAGNITUD DE A VALOR\n");
			return 2;
		}
		return por_convierte(w[0], w[1], w[2], w[3]);
	}
	if (busca(a, "--oficina"))
		modo = M_OFICINA;
	else if (busca(a, "--cientifica"))
		modo = M_CIENTIFICA;
	else if (busca(a, "--conversor"))
		modo = M_CONVERSOR;
	memset(rapidos, 0, sizeof rapidos);
	n = ap_rapidos(rapidos, 0);
	if (!ap_inicia("calculadora", "Calculadora", 760, 560))
		return 1;
	A.con_cinta = 1;
	A.cinta.p = pestanas;
	A.cinta.n = 4;
	A.cinta.activa = modo;
	A.cinta.rapidos = rapidos;
	A.cinta.n_rapidos = n;
	A.cinta.plegada = 1;
	A.menu = "Copiar el número (Ctrl+C)|Pegar un número (Ctrl+V)|Copiar el historial o la cinta|Acerca de la Calculadora";
	limpia_todo();
	conv_pon_mag(0);
	{
		char nom[40];

		ui_sin_amp(pestanas[modo].nombre, nom, sizeof nom, NULL);
		dice("calculadora: lista (%dx%d), modo %s, tema %s", A.l.an, A.l.al, nom, ui_t->nombre);
	}
	while (!A.sale) {
		if (!ap_espera(&s, 0)) {
			if (A.sucio)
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
		case SO_RUEDA: rueda(&s); break;
		case SO_MENU:
			if (s.etiqueta == AP_ETIQ_FUERA)
				break;
			menu_elegido(&s);
			break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_SALE:
			if (encima != -1 || A.ayuda_encima) {
				encima = -1;
				A.ayuda_encima = NULL;
				A.c_encima = A.c_encima_p = A.c_encima_r = -1;
				A.sucio = 1;
			}
			break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR: A.sale = 1; break;
		}
	}
	dice("calculadora: adiós");
	ap_fin();
	return 0;
}
