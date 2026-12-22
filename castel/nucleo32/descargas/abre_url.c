/* =============================================================================
 *  abre_url.c - (ABRIR-URL, 22/12/2026) abrir una dirección web desde el
 *  cuadro de Abrir (abre_url.h). Sin biblioteca de C (como motor.c): las
 *  llamadas al sistema con int 0x80 y la ventana con las órdenes de dibujo
 *  del núcleo (rectángulos, redondeados y su letra de 8 x 16, en la 437).
 *
 *  Lo que hace, por orden:
 *    1. la dirección: solo http:// y https:// (el motor no acepta otra);
 *    2. un trabajo del motor (dsc_nueva) a TEMP\WEB.TMP del usuario (si no se
 *       puede hacer esa carpeta, no se baja: nunca a una carpeta de todos),
 *       con el límite de tamaño; la ventana dice lo que lleva, y Cancelar (o
 *       Esc, o cerrarla) lo para y borra lo bajado;
 *    3. al acabar, el nombre bueno: el de Content-Disposition si lo hay, o
 *       el de la dirección, con la extensión de su Content-Type si no trae
 *       (los programas eligen cómo leer por la extensión);
 *    4. si es un programa (por el nombre o por lo de dentro: MZ, HPU3, #!),
 *       NO se abre: se pasa a Descargas y se dice;
 *    5. Escudo, esperando: si encuentra algo, se borra y se dice; si no hay
 *       Escudo, se pregunta si se abre igual.
 *  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * ============================================================================= */
#include "motor.h"
#include "abre_url.h"

typedef unsigned int u32;
typedef unsigned long up;
#define ES_ERROR(x) ((u32)(x) >= 0xFFFFFF00u)

static u32 sc(u32 n, up a, up b, up c)
{
	u32 r;
	__asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory");
	return r;
}
#define S_DORMIR 3
#define S_ABRIR 7
#define S_LEER 8
#define S_CERRAR 9
#define S_RENOMBRAR 22
#define S_BORRAR 21
#define S_VENTANA 32
#define S_CERRAR_VENTANA 33
#define S_DIBUJAR 34
#define S_SUCESO 35
#define S_COLOCAR 80
#define EV_TECLA 1
#define EV_RATON_SUBE 3
#define EV_RATON_MUEVE 4
#define EV_CERRAR 5
#define OP_RECT 1
#define OP_TEXTO 5
#define OP_REDONDEADO 9
#define OP_NEGRITA 10

struct suceso { u32 clase, a, b, c; };
struct orden { u32 op; int x, y, ancho, alto; u32 tinta, tinta2; const void *datos; int n; };

/* ---- textos ---- */
static int largo(const char *t) { int n = 0; while (t[n]) n++; return n; }
static void cp(char *d, const char *o, int cabe) { int k = 0; if (cabe <= 0) return; while (o[k] && k < cabe - 1) { d[k] = o[k]; k++; } d[k] = 0; }
static void cat(char *d, const char *o, int cabe) { int n = largo(d); if (n < cabe) cp(d + n, o, cabe - n); }
static int min_c(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int empieza(const char *t, const char *p) { while (*p) if (min_c((unsigned char)*t++) != min_c((unsigned char)*p++)) return 0; return 1; }
static void num(char *d, unsigned v) { char b[12]; int k = 0, j = 0; do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v); while (k) d[j++] = b[--k]; d[j] = 0; }
static void cantidad(char *d, unsigned v)		/* «340 KB», «2,5 MB» */
{
	char n[12];
	if (v < 1024u * 1024u) { num(d, (v + 1023) / 1024); cat(d, " KB", 40); return; }
	num(d, v >> 20);
	n[0] = ','; num(n + 1, (unsigned)(((v & 0xFFFFF) * 10ull) >> 20));
	cat(d, n, 40); cat(d, " MB", 40);
}
/* al puerto serie (la 61), una línea: «abre_url: a b c» (en la 437) */
static void dice(const char *a, const char *b, const char *c)
{
	char l[700], t[700];
	cp(l, "abre_url: ", sizeof l); cat(l, a, sizeof l);
	if (b) cat(l, b, sizeof l);
	if (c) cat(l, c, sizeof l);
	cat(l, "\n", sizeof l);
	dsc_utf8_a_437(l, t, sizeof t);
	sc(61, (up)t, (up)largo(t), 0);
}

int au_es_url(const char *t)
{
	while (*t == ' ') t++;
	return empieza(t, "http://") || empieza(t, "https://");
}

/* ---- la ventana ---- */
#define AN 500
#define AL 176
enum { V_AVANCE, V_AVISO, V_PREGUNTA };
static u32 vent;
static int modo, sobre = -1;
static char linea[4][72];		/* en la 437 */
static int fuerte[4];			/* (las del primer párrafo, en negrita) */
static unsigned v_hecho, v_total;
static char v_texto[80];
typedef struct { int x, y, w, h; } caja;
static caja boton[2];
static const char *rotulo[2];

static void ord(u32 op, int x, int y, int w, int h, u32 c, u32 c2, const void *d, int n)
{
	struct orden o;
	o.op = op; o.x = x; o.y = y; o.ancho = w; o.alto = h; o.tinta = c; o.tinta2 = c2; o.datos = d; o.n = n;
	sc(S_DIBUJAR, vent, (up)&o, 0);
}
static void txt(int x, int y, const char *t, u32 c, int negrita) { ord(negrita ? OP_NEGRITA : OP_TEXTO, x, y, 0, 0, c, 0, t, largo(t)); }
static int dentro(int x, int y, const caja *b) { return x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h; }
static void pinta(void)
{
	int k, nb = modo == V_PREGUNTA ? 2 : 1;
	if (!vent) return;
	ord(OP_RECT, 0, 0, AN, AL, 0xFFFFFF, 0, 0, 0);
	for (k = 0; k < 4; k++) if (linea[k][0]) txt(20, 16 + k * 20, linea[k], fuerte[k] ? 0x14294A : 0x4A5568, fuerte[k]);
	if (modo == V_AVANCE) {
		int w = AN - 40, hecho = 0;
		char t[120];
		ord(OP_REDONDEADO, 20, 74, w, 14, 0xDCE5F2, 0xDCE5F2, 0, 7);
		if (v_total) hecho = (int)((unsigned long long)w * (v_hecho > v_total ? v_total : v_hecho) / v_total);
		else if (v_hecho) hecho = (int)((v_hecho / 16384u) % (unsigned)w);	/* (sin tamaño: se mueve) */
		if (hecho > 14) ord(OP_REDONDEADO, 20, 74, hecho, 14, 0x2F6FD0, 0x2F6FD0, 0, 7);
		t[0] = 0;
		if (v_hecho || v_total) {
			cantidad(t, v_hecho);
			if (v_total) { char b[40]; cat(t, " de ", sizeof t); cantidad(b, v_total); cat(t, b, sizeof t); }
			cat(t, "  ", sizeof t);
		}
		cat(t, v_texto, sizeof t);
		txt(20, 96, t, 0x4A5568, 0);
	}
	ord(OP_RECT, 0, AL - 50, AN, 50, 0xEAF3FE, 0, 0, 0);
	ord(OP_RECT, 0, AL - 50, AN, 1, 0xDCE5F2, 0, 0, 0);
	for (k = 0; k < nb; k++) {
		int prim = k == 0 && modo != V_AVANCE;
		u32 c = prim ? (sobre == k ? 0x2563B8 : 0x2F6FD0) : (sobre == k ? 0xC8D9F0 : 0xDCE7F6);
		ord(OP_REDONDEADO, boton[k].x, boton[k].y, boton[k].w, boton[k].h, c, c, 0, 8);
		txt(boton[k].x + (boton[k].w - 8 * largo(rotulo[k])) / 2, boton[k].y + 6, rotulo[k], prim ? 0xFFFFFF : 0x14294A, 1);
	}
}
/* una línea (UTF-8) en la 437, cortada con «...» si no cabe */
static void pon_linea(int k, const char *t8)
{
	char b[400];
	int n;
	dsc_utf8_a_437(t8, b, sizeof b);
	n = largo(b);
	if (n > (AN - 40) / 8) { b[(AN - 40) / 8 - 3] = 0; cat(b, "...", sizeof b); }
	cp(linea[k], b, sizeof linea[k]);
	fuerte[k] = k == 0;
}
/* un párrafo (UTF-8) desde la línea k, partido por las palabras (lo que no
 * quepa en las 4 líneas, cortado con «...»); da la línea siguiente */
static int pon_parrafo(int k, const char *t8, int negrita)
{
	char b[400];
	const int cabe = (AN - 40) / 8;
	int i = 0, n;
	dsc_utf8_a_437(t8, b, sizeof b);
	n = largo(b);
	while (k < 4 && i < n) {
		int m = n - i, j;
		if (m > cabe) {
			if (k == 3) m = cabe;		/* (la última: «...») */
			else {
				for (j = cabe; j > cabe / 2 && b[i + j] != ' '; j--) ;
				m = b[i + j] == ' ' ? j : cabe;
			}
		}
		if (k == 3 && n - i > cabe) { cp(linea[k], b + i, cabe - 2); cat(linea[k], "...", sizeof linea[k]); }
		else { cp(linea[k], b + i, m + 1 < (int)sizeof linea[k] ? m + 1 : (int)sizeof linea[k]); }
		fuerte[k] = negrita;
		i += m;
		while (i < n && b[i] == ' ') i++;
		k++;
	}
	return k;
}
static void pon_texto(const char *l1, const char *l2, const char *l3)
{
	int k;
	for (k = 0; k < 4; k++) { linea[k][0] = 0; fuerte[k] = 0; }
	k = pon_parrafo(0, l1, 1);
	if (l2 && l2[0]) k = pon_parrafo(k, l2, 0);
	if (l3 && l3[0]) pon_parrafo(k, l3, 0);
}
static void botones(int m, const char *a, const char *b)
{
	modo = m;
	rotulo[0] = a; rotulo[1] = b;
	boton[0].w = boton[1].w = 116; boton[0].h = boton[1].h = 30; boton[0].y = boton[1].y = AL - 40;
	if (m == V_PREGUNTA) { boton[1].x = AN - 20 - 116; boton[0].x = boton[1].x - 10 - 116; }
	else boton[0].x = AN - 20 - 116;
	sobre = -1;
}
static int abre_ventana(void)
{
	vent = sc(S_VENTANA, (up)"Abrir desde Internet", AN, AL);
	if (ES_ERROR(vent)) { vent = 0; return 0; }
	sc(S_COLOCAR, vent, 0xFFFFFFFFu, 0);
	return 1;
}
/* los sucesos que haya (sin esperar, o esperando uno): 1 Aceptar / el
 * primero; 2 el segundo, Cancelar, Esc o cerrar; 0 nada */
static int sucesos(int espera)
{
	struct suceso s;
	int k;
	while (vent && sc(S_SUCESO, vent, (up)&s, espera ? 1 : 0) == 1) {
		int nb = modo == V_PREGUNTA ? 2 : 1;
		switch (s.clase) {
		case EV_CERRAR: return 2;
		case EV_TECLA:
			if (s.a == 27) return modo == V_AVISO ? 1 : 2;
			if ((s.a == '\n' || s.a == '\r') && modo != V_AVANCE) return 1;
			break;
		case EV_RATON_MUEVE: {
			int n = -1;
			for (k = 0; k < nb; k++) if (dentro((int)s.a, (int)s.b, &boton[k])) n = k;
			if (n != sobre) { sobre = n; pinta(); }
			break;
		}
		case EV_RATON_SUBE:
			for (k = 0; k < nb; k++)
				if (dentro((int)s.a, (int)s.b, &boton[k]))
					return modo == V_AVANCE ? 2 : k + 1;
			break;
		}
		espera = 0;
	}
	return 0;
}
/* un aviso (dos líneas, UTF-8) con Aceptar, hasta que se acepte */
static void aviso(const char *l1, const char *l2, const char *l3)
{
	pon_texto(l1, l2, l3);
	dice("aviso: ", l1, l2 && l2[0] ? " " : "");
	if (l2 && l2[0]) dice("aviso: ... ", l2, l3 && l3[0] ? " " : "");
	botones(V_AVISO, "Aceptar", 0);
	pinta();
	while (vent && !sucesos(1)) ;
}
static int pregunta(const char *l1, const char *l2, const char *si, const char *no)
{
	int r;
	pon_texto(l1, l2, 0);
	botones(V_PREGUNTA, si, no);
	pinta();
	while (vent && !(r = sucesos(1))) ;
	return vent && r == 1;
}

/* ---- los archivos ---- */
static void borra8(const char *r8) { char r[DSC_RUTA + 8]; dsc_utf8_a_437(r8, r, sizeof r); sc(S_BORRAR, (up)r, 0, 0); }
static int renombra8(const char *de8, const char *a8)
{
	char a[DSC_RUTA + 8], b[DSC_RUTA + 8];
	dsc_utf8_a_437(de8, a, sizeof a);
	dsc_utf8_a_437(a8, b, sizeof b);
	return ES_ERROR(sc(S_RENOMBRAR, (up)a, (up)b, 0)) ? -1 : 0;
}
/* ¿lo de dentro es un programa? (MZ de DOS y Windows, HPU3 de Hispa, #! de un guion, ELF) */
static int dentro_programa(const char *r8)
{
	char r[DSC_RUTA + 8];
	unsigned char c[4] = { 0, 0, 0, 0 };
	u32 m;
	dsc_utf8_a_437(r8, r, sizeof r);
	m = sc(S_ABRIR, (up)r, 0, 0);
	if (ES_ERROR(m)) return 0;
	sc(S_LEER, m, (up)c, 4);
	sc(S_CERRAR, m, 0, 0);
	return (c[0] == 'M' && c[1] == 'Z') || (c[0] == 'Z' && c[1] == 'M') || (c[0] == 'H' && c[1] == 'P' && c[2] == 'U')
	       || (c[0] == '#' && c[1] == '!') || (c[0] == 0x7F && c[1] == 'E' && c[2] == 'L' && c[3] == 'F');
}
static const char *nombre_de(const char *r8) { const char *b = r8, *p; for (p = r8; *p; p++) if (*p == '\\') b = p + 1; return b; }

int au_baja(const char *url, char *ruta, int cabe, unsigned max)
{
	char paso[DSC_RUTA], dest[DSC_RUTA], nom[220], t[400], u[DSC_URL];
	dsc_info i;
	int n, r, fin = 0, estado;
	u32 ult = 0;
	if (cabe > 0) ruta[0] = 0;
	while (*url == ' ') url++;
	cp(u, url, sizeof u);
	for (n = largo(u); n > 0 && (u[n - 1] == ' ' || u[n - 1] == '\r' || u[n - 1] == '\n'); n--) u[n - 1] = 0;
	if (!abre_ventana()) return 0;
	if (!au_es_url(u)) { aviso("No es una direcci\xc3\xb3n web.", "Solo se abren las que empiezan por http:// o https://.", 0); goto acaba; }
	if (dsc_carpeta_paso(paso, sizeof paso) != 0) {
		aviso("No se puede preparar la carpeta de paso de su usuario (TEMP\\WEB.TMP).", "No se baja nada a una carpeta de todos.", 0);
		goto acaba;
	}
	dsc_nombre_de_url(u, nom, sizeof nom);
	cp(dest, paso, sizeof dest); cat(dest, "\\", sizeof dest); cat(dest, nom, sizeof dest);
	if (dsc_unico(dest, sizeof dest) != 0) { aviso("Hay demasiados archivos con ese nombre en la carpeta de paso.", nom, 0); goto acaba; }
	n = dsc_nueva(u, dest, max ? max : AU_MAX_DEFECTO, 0, 0);
	if (n < 0) { aviso("No se puede bajar esa direcci\xc3\xb3n:", dsc_ultimo_error(), 0); goto acaba; }
	cp(t, "Bajando \xc2\xab", sizeof t); cat(t, nom, sizeof t); cat(t, "\xc2\xbb", sizeof t);
	pon_linea(0, t); pon_linea(1, u); linea[2][0] = linea[3][0] = 0;
	v_hecho = v_total = 0; cp(v_texto, "Conectando", sizeof v_texto);
	botones(V_AVANCE, "Cancelar", 0);
	pinta();
	dice("bajando ", u, 0);
	/* el bucle: el motor, los sucesos y la ventana (cada 1/4 s, o si cambia) */
	for (;;) {
		dsc_atiende();
		estado = dsc_estado(n);
		if (estado == DSC_HECHA || estado == DSC_FALLIDA || estado == DSC_CANCELADA) break;
		if (sucesos(0) == 2 && !fin) {
			fin = 1;
			dsc_cancela(n);
			cp(v_texto, "Cancelando...", sizeof v_texto);
			pinta();
		}
		if (dsc_info_de(n, &i) == 0 && (i.hecho != v_hecho || i.total != v_total || ult++ % 25 == 0)) {
			v_hecho = (unsigned)i.hecho; v_total = (unsigned)i.total;
			dsc_utf8_a_437(i.texto, v_texto, sizeof v_texto);
			pinta();
		}
		sc(S_DORMIR, 1, 0, 0);
	}
	dsc_info_de(n, &i);
	if (estado == DSC_FALLIDA) dsc_borra_a_medias(n);	/* (aquí no se reanuda: fuera lo de a medias) */
	dsc_olvida(n);
	if (estado == DSC_CANCELADA) { dice("cancelado", 0, 0); goto acaba; }
	if (estado == DSC_FALLIDA) {
		dice("no se ha podido: ", i.error, 0);
		aviso("No se ha podido abrir la direcci\xc3\xb3n:", i.error[0] ? i.error : "no se sabe por qu\xc3\xa9", u);
		goto acaba;
	}
	/* 3. el nombre bueno (el del servidor, y la extensión de su tipo) */
	{
		char bueno[220], otro[DSC_RUTA];
		const char *ext, *p, *punto = 0;
		cp(bueno, i.nombre[0] ? i.nombre : nom, sizeof bueno);
		for (p = bueno; *p; p++) if (*p == '.') punto = p;
		if (!punto && (ext = dsc_ext_de_tipo(i.tipo))) { cat(bueno, ".", sizeof bueno); cat(bueno, ext, sizeof bueno); }
		if (!(largo(bueno) == largo(nombre_de(dest)) && empieza(nombre_de(dest), bueno))) {
			cp(otro, paso, sizeof otro); cat(otro, "\\", sizeof otro); cat(otro, bueno, sizeof otro);
			if (dsc_unico(otro, sizeof otro) == 0 && renombra8(dest, otro) == 0) cp(dest, otro, sizeof dest);
		}
	}
	/* 4. un programa no se abre nunca: a Descargas, y se dice */
	if (dsc_es_programa(nombre_de(dest)) || dentro_programa(dest)) {
		char des[DSC_RUTA];
		dice("es un programa: no se abre: ", dest, 0);
		if (dsc_carpeta_descargas(des, sizeof des) == 0) {
			cat(des, "\\", sizeof des); cat(des, nombre_de(dest), sizeof des);
			if (dsc_unico(des, sizeof des) == 0 && renombra8(dest, des) == 0) {
				aviso("Es un programa: no se abre desde aqu\xc3\xad (nunca se ejecuta nada bajado).", "Se ha guardado en:", des);
				goto acaba;
			}
		}
		borra8(dest);
		aviso("Es un programa: no se abre desde aqu\xc3\xad (nunca se ejecuta nada bajado).", "No se ha podido guardar en Descargas: se ha borrado.", 0);
		goto acaba;
	}
	/* 5. Escudo, esperando */
	pon_linea(0, "Escudo est\xc3\xa1 revisando lo bajado..."); linea[1][0] = 0;
	cp(v_texto, "", sizeof v_texto);
	pinta();
	r = dsc_escudo(dest);
	if (r == 1) {
		borra8(dest);
		dice("Escudo ha encontrado algo: borrado ", dest, 0);
		aviso("Escudo (el antivirus) ha encontrado algo malo en lo bajado.", "Se ha borrado y no se abre.", 0);
		goto acaba;
	}
	/* (N-1 de Claude 1) Escudo está pero NO lo ha revisado (no lo ha podido
	 * abrir, lo tiene apagado, ha caído) o no lo ha podido mirar entero: no
	 * es «limpio»; la misma pregunta que sin Escudo */
	if (r == 2 || r == 3 || r == 4) {
		/* (J-3 de Claude 1) con «revisar las descargas» apagado en Escudo se
		 * dice eso, para que se sepa por qué se pregunta cada vez */
		dice(r == 3 ? "Escudo no lo ha podido mirar entero: se pregunta si se abre igual"
		     : r == 4 ? "Escudo tiene apagado revisar las descargas: se pregunta si se abre igual" : "Escudo no lo ha revisado: se pregunta si se abre igual", dest, 0);
		if (!pregunta(r == 3 ? "Escudo (el antivirus) no ha podido mirar entero lo bajado (cifrado o muy grande)."
		              : r == 4 ? "Escudo (el antivirus) tiene apagado revisar las descargas: lo bajado no se ha revisado."
		                       : "Escudo (el antivirus) no ha podido revisar lo bajado.", "\xc2\xbf" "Abrirlo igual?", "Abrirlo", "No")) {
			borra8(dest);
			goto acaba;
		}
	}
	if (r < 0)
		dice("sin Escudo: se pregunta si se abre igual", 0, 0);
	if (r < 0 && !pregunta("Escudo (el antivirus) no est\xc3\xa1 instalado: lo bajado no se ha revisado.", "\xc2\xbf" "Abrirlo igual?", "Abrirlo", "No")) {
		borra8(dest);
		goto acaba;
	}
	cp(ruta, dest, cabe);
	dice("listo ", dest, 0);
acaba:
	if (vent) sc(S_CERRAR_VENTANA, vent, 0, 0);
	vent = 0;
	return cabe > 0 && ruta[0] != 0;
}
