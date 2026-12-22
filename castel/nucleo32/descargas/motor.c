/* =============================================================================
 *  descargas/motor.c - el motor común de las descargas, el lado de los
 *  programas en C (descargas/motor.h; docs/PENTIUM.md, «El motor de las
 *  descargas»). Quien baja es DESCARGA.BIN con /TRABAJO= (udescarg.cas).
 *  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 *  Sin la biblioteca de C (ni stdio ni string.h): lo poco que hace falta va
 *  aquí, y las llamadas al sistema con int 0x80 (con DSC_ANFITRION, las da
 *  la prueba: descargas/prueba_motor.c).
 * ============================================================================= */
#include "motor.h"

typedef unsigned int u32;
typedef unsigned char u8;
typedef unsigned long up;	/* lo que cabe en un puntero (en Hispa-Pentium, 32 bits) */

#ifdef DSC_ANFITRION
u32 dsc_sc_prueba(u32 n, up a, up b, up c);
static u32 sc4(u32 n, up a, up b, up c) { return dsc_sc_prueba(n, a, b, c); }
static char letra_sistema(void) { return 'C'; }
#else
static u32 sc4(u32 n, up a, up b, up c)
{
	u32 r;
	__asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory");
	return r;
}
#include "../hispac/letra_sistema.h"
static char letra_sistema(void) { return hl_letra_sistema(); }
#endif

/* las llamadas (usuario.cas) */
#define L_TICS 4
#define L_ABRIR 7
#define L_LEER 8
#define L_CERRAR 9
#define L_LANZAR 10
#define L_ESPERAR 11		/* EBX la tarea; ECX 1: ¿ha acabado? (sin esperar); 2: acabarla */
#define L_DATO 15
#define L_ESCRIBIR 18
#define L_BORRAR 21
#define L_RENOMBRAR 22
#define L_CARPETA 23
#define L_LARGO 13
#define L_SUELTO 41
#define L_USUARIOS 200
#define L_CERROJO 239		/* (GESTOR) los cerrojos con nombre: 2, de quién es */
#define DATO_ESCRITORIO 13
#define M_LEER 0
#define M_CREAR 2
#define DATO_HZ 9
#define SIGUE 0xFFFFFF00u
#define ES_ERROR(r) ((u32)(r) >= 0xFFFFFFF0u)

/* ---- lo poco de la biblioteca de C ---- */
static u32 lg(const char *t) { u32 n = 0; while (t[n]) n++; return n; }
static void cp(char *d, const char *t, int cabe)
{
	int k = 0;
	if (cabe <= 0) return;
	while (t[k] && k < cabe - 1) { d[k] = t[k]; k++; }
	d[k] = 0;
}
static void cat(char *d, const char *t, int cabe) { u32 n = lg(d); if ((int)n < cabe) cp(d + n, t, cabe - (int)n); }
static void num(char *d, u32 v, int cabe)
{
	char t[12];
	int k = 0;
	do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11);
	{ int i = 0; while (k && i < cabe - 1) d[i++] = t[--k]; d[i] = 0; }
}
static int minus(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int empieza_sin_caja(const char *t, const char *p)
{
	while (*p) { if (minus((u8)*t) != minus((u8)*p)) return 0; t++; p++; }
	return 1;
}
static int iguales_sin_caja(const char *a, const char *b)
{
	while (*a && *b && minus((u8)*a) == minus((u8)*b)) { a++; b++; }
	return !*a && !*b;
}
static void pon0(void *p, u32 n) { u8 *q = p; while (n--) *q++ = 0; }

static const char *error_ult = "";
const char *dsc_ultimo_error(void) { return error_ult; }

static int existe(const char *ruta8);
/* (ABRIR-URL) lo bajado, a Escudo, esperando: el del SISTEMA (X:\HISPA o
 * X:\, nunca uno de otra unidad ni de la carpeta de trabajo). 1 si ha
 * encontrado algo malo; 0 si lo ha mirado y está limpio; -1 si no hay Escudo
 * o no se ha podido lanzar.
 * (N-1 de Claude 1, 22/12/2026) Y lo que no es ni 0 ni 1 NO es «limpio»: 3 si
 * Escudo dice que no lo ha podido mirar entero (cifrado, muy grande: su 4) y
 * 2 con cualquier otra cosa (no lo ha podido abrir, revisar las descargas
 * está apagado, Escudo ha caído...): «no revisado», y quien llama pregunta.
 * La ruta va entre comillas: con un espacio («Cuentas año.csv», que el nombre
 * lo pone el servidor) Escudo recibía solo el primer trozo, no lo abría, daba
 * 0 y aquí se tomaba por limpio. Las comillas no pueden estar dentro de la
 * ruta (prohibida(), y no valen en FAT); si estuvieran, no se revisa (2) */
int dsc_escudo(const char *ruta8)
{
	char p[40], a[DSC_RUTA + 16], r[DSC_RUTA + 8];
	u32 t;
	int k;
	for (k = 0; k < 2; k++) {
		p[0] = letra_sistema(); p[1] = 0;
		cat(p, k ? ":\\ESCUDO.BIN" : ":\\HISPA\\ESCUDO.BIN", sizeof p);
		if (existe(p)) break;
	}
	if (k == 2) return -1;
	dsc_utf8_a_437(ruta8, r, sizeof r);
	for (k = 0; r[k]; k++) if (r[k] == '"') return 2;
	if (lg(r) + 14 >= sizeof a) return 2;		/* (no cabe entera: no se le da un trozo) */
	cp(a, "/DESCARGA \"", sizeof a);
	cat(a, r, sizeof a);
	cat(a, "\"", sizeof a);
	t = sc4(L_LANZAR, (up)p, (up)a, 0);
	if (ES_ERROR(t) || !t) return -1;
	t = sc4(L_ESPERAR, t, 0, 0);
	/* (J-3 de Claude 1) el 5 de Escudo, «revisar las descargas» apagado: 4,
	 * para que quien llama diga POR QUÉ no se ha revisado */
	return t == 0 ? 0 : t == 1 ? 1 : t == 4 ? 3 : t == 5 ? 4 : 2;
}

/* =============================================================================
 *  La 437 de Hispa (la del núcleo: los nombres de los archivos) y UTF-8
 *  (la misma tabla que navega/frontal.c y tools/hispa437.py)
 * ============================================================================= */
static const unsigned short alto437[128] = {
  0xC7, 0xFC, 0xE9, 0xE2, 0xE4, 0xE0, 0xE5, 0xE7, 0xEA, 0xEB, 0xE8, 0xEF, 0xEE, 0xEC, 0xC4, 0xC5,
  0xC9, 0xE6, 0xC6, 0xF4, 0xF6, 0xF2, 0xFB, 0xF9, 0xFF, 0xD6, 0xDC, 0xA2, 0xA3, 0xA5, 0x20A7, 0x192,
  0xE1, 0xED, 0xF3, 0xFA, 0xF1, 0xD1, 0xAA, 0xBA, 0xBF, 0x2310, 0xAC, 0xBD, 0xBC, 0xA1, 0xAB, 0xBB,
  0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0xC0, 0xC1, 0xC2, 0xC3, 0x2563, 0x2551, 0x2557, 0x255D, 0xC8, 0xCA, 0x2510,
  0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0xCB, 0xCC, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0xCD,
  0xCE, 0xCF, 0xD2, 0xD3, 0xD4, 0xD5, 0xD9, 0xDA, 0xDB, 0x2518, 0x250C, 0x2588, 0x2584, 0xE3, 0xF5, 0x2580,
  0x3B1, 0xDF, 0x152, 0x3C0, 0x3A3, 0x153, 0xB5, 0xA9, 0xAE, 0x398, 0x3A9, 0x3B4, 0x221E, 0x3C6, 0x3B5, 0x2229,
  0x2261, 0xB1, 0x2265, 0x2264, 0x20AC, 0x2026, 0xF7, 0x2248, 0xB0, 0x2219, 0xB7, 0x221A, 0x207F, 0xB2, 0x25A0, 0xA0 };

/* una letra de UTF-8 (u: Unicode); da cuántos octetos (0 al final). Lo mal
 * formado cuenta como una letra U+FFFD de un octeto */
static int lee8(const char *t, u32 *u)
{
	const u8 *s = (const u8 *)t;
	if (!s[0]) return 0;
	if (s[0] < 0x80) { *u = s[0]; return 1; }
	if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) { *u = (u32)(s[0] & 0x1F) << 6 | (s[1] & 0x3F); if (*u >= 0x80) return 2; }
	else if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
		*u = (u32)(s[0] & 0x0F) << 12 | (u32)(s[1] & 0x3F) << 6 | (s[2] & 0x3F);
		if (*u >= 0x800) return 3;
	} else if ((s[0] & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
		*u = (u32)(s[0] & 0x07) << 18 | (u32)(s[1] & 0x3F) << 12 | (u32)(s[2] & 0x3F) << 6 | (s[3] & 0x3F);
		if (*u >= 0x10000 && *u < 0x110000) return 4;
	}
	*u = 0xFFFD;
	return 1;
}
static int pon8(u32 c, char *d)
{
	if (c < 0x80) { d[0] = (char)c; return 1; }
	if (c < 0x800) { d[0] = (char)(0xC0 | c >> 6); d[1] = (char)(0x80 | (c & 63)); return 2; }
	if (c < 0x10000) { d[0] = (char)(0xE0 | c >> 12); d[1] = (char)(0x80 | (c >> 6 & 63)); d[2] = (char)(0x80 | (c & 63)); return 3; }
	d[0] = (char)(0xF0 | c >> 18); d[1] = (char)(0x80 | (c >> 12 & 63)); d[2] = (char)(0x80 | (c >> 6 & 63)); d[3] = (char)(0x80 | (c & 63));
	return 4;
}
static int a437(u32 u)
{
	int k;
	if (u < 0x80) return (int)u;
	for (k = 0; k < 128; k++) if (alto437[k] == u) return 0x80 + k;
	return '_';
}
int dsc_utf8_a_437(const char *t, char *d, int cabe)
{
	int l = 0, n;
	u32 u;
	while ((n = lee8(t, &u)) && l < cabe - 1) { d[l++] = (char)a437(u); t += n; }
	if (cabe > 0) d[l] = 0;
	return l;
}
int dsc_437_a_utf8(const char *t, char *d, int cabe)
{
	int l = 0;
	while (*t && l + 5 < cabe) {
		u8 c = (u8)*t++;
		l += pon8(c < 0x80 ? c : alto437[c - 0x80], d + l);
	}
	if (cabe > 0) d[l < cabe ? l : cabe - 1] = 0;
	return l;
}

/* =============================================================================
 *  Los archivos (con las rutas en UTF-8)
 * ============================================================================= */
static u32 abre(const char *ruta8, u32 modo)
{
	char r[DSC_RUTA + 8];
	dsc_utf8_a_437(ruta8, r, sizeof r);
	return sc4(L_ABRIR, (up)r, modo, 0);
}
static int existe(const char *ruta8)
{
	u32 m = abre(ruta8, M_LEER);
	if (ES_ERROR(m)) return 0;
	sc4(L_CERRAR, m, 0, 0);
	return 1;
}
static void borra(const char *ruta8)
{
	char r[DSC_RUTA + 8];
	dsc_utf8_a_437(ruta8, r, sizeof r);
	sc4(L_BORRAR, (up)r, 0, 0);
}
static int haz_carpeta(const char *ruta8)
{
	char r[DSC_RUTA + 8];
	u32 e;
	dsc_utf8_a_437(ruta8, r, sizeof r);
	e = sc4(L_CARPETA, (up)r, 0, 0);
	return !ES_ERROR(e) || e == 0xFFFFFFF7u /* ya existe */;
}
/* escribe un archivo entero (en la 437, como lo lee DESCARGA); 0 bien */
static int escribe_todo(const char *ruta8, const char *t, u32 n)
{
	u32 m = abre(ruta8, M_CREAR), r;
	if (ES_ERROR(m)) return -1;
	r = sc4(L_ESCRIBIR, m, (up)t, n);
	sc4(L_CERRAR, m, 0, 0);
	return r == n ? 0 : -1;
}
/* lee hasta cabe-1 octetos; da cuántos (-1 si no está) */
static int lee_todo(const char *ruta8, char *d, int cabe)
{
	u32 m = abre(ruta8, M_LEER), r;
	if (ES_ERROR(m)) return -1;
	r = sc4(L_LEER, m, (up)d, (u32)(cabe - 1));
	sc4(L_CERRAR, m, 0, 0);
	if (ES_ERROR(r)) return -1;
	d[r] = 0;
	return (int)r;
}
/* el valor de «clave=» en un texto de renglones (hasta el fin de línea) */
static int valor_de(const char *t, const char *clave, char *d, int cabe)
{
	u32 n = lg(clave);
	while (*t) {
		if (empieza_sin_caja(t, clave) && t[n] == '=') {
			int k = 0;
			t += n + 1;
			while (*t && *t != '\r' && *t != '\n' && k < cabe - 1) d[k++] = *t++;
			d[k] = 0;
			return 1;
		}
		while (*t && *t != '\n') t++;
		if (*t) t++;
	}
	if (cabe > 0) d[0] = 0;
	return 0;
}
static u32 a_num(const char *t) { u32 v = 0; while (*t >= '0' && *t <= '9') v = v * 10 + (u32)(*t++ - '0'); return v; }

/* =============================================================================
 *  Las carpetas del usuario
 * ============================================================================= */
/* «X:\USUARIOS\ANA» (UTF-8) o 0 si no hay usuarios */
static int casa(char *d, int cabe)
{
	char t[DSC_RUTA], u[DSC_RUTA];
	u32 r = sc4(L_USUARIOS, 0, 0, 0);
	if (ES_ERROR(r) || r == 0 || r >= 1000) return 0;
	r = sc4(L_USUARIOS, 4, (up)t, sizeof t - 1);
	if (ES_ERROR(r) || r <= 2 || r >= sizeof t - 1 || t[0] != '\\') return -1;
	t[r] = 0;
	while (r > 3 && t[r - 1] == '\\') t[--r] = 0;
	dsc_437_a_utf8(t, u, sizeof u);
	d[0] = letra_sistema(); d[1] = ':'; d[2] = 0;
	cat(d, u, cabe);
	return 1;
}
int dsc_carpeta(char *d, int cabe)
{
	int c = casa(d, cabe);
	if (c < 0) return -1;
	if (c == 0) {
		/* (sin usuarios: \HISPA es del sistema y un programa no escribe ahí) */
		d[0] = letra_sistema(); d[1] = 0;
		cat(d, ":\\DESCARGA", cabe);
		haz_carpeta(d);
		cat(d, "\\TRABAJOS", cabe);
		return haz_carpeta(d) ? 0 : -1;
	}
	cat(d, "\\AJUSTES", cabe);
	haz_carpeta(d);
	cat(d, "\\DESCARGAS", cabe);
	return haz_carpeta(d) ? 0 : -1;
}
int dsc_carpeta_descargas(char *d, int cabe)
{
	int c = casa(d, cabe);
	if (c < 0) return -1;
	if (c == 0) {
		d[0] = letra_sistema(); d[1] = 0;
		cat(d, ":\\DESCARGA", cabe);
		return haz_carpeta(d) ? 0 : -1;
	}
	cat(d, "\\DOCUMENT", cabe);
	haz_carpeta(d);
	cat(d, "\\Descargas", cabe);
	return haz_carpeta(d) ? 0 : -1;
}
int dsc_carpeta_paso(char *d, int cabe)
{
	int c = casa(d, cabe);
	if (c < 0) { cp(d, "?", cabe); return -1; }
	if (c == 0) {
		d[0] = letra_sistema(); d[1] = 0;
		cat(d, ":\\WEB.TMP", cabe);
		return haz_carpeta(d) ? 0 : -1;
	}
	cat(d, "\\TEMP", cabe);
	haz_carpeta(d);
	cat(d, "\\WEB.TMP", cabe);
	return haz_carpeta(d) ? 0 : -1;
}

/* =============================================================================
 *  Los nombres
 * ============================================================================= */
int dsc_es_url(const char *t)
{
	while (*t == ' ') t++;
	return empieza_sin_caja(t, "http://") || empieza_sin_caja(t, "https://");
}

static const char *extension(const char *n)
{
	const char *p = 0;
	for (; *n; n++) { if (*n == '.') p = n + 1; else if (*n == '\\' || *n == '/') p = 0; }
	return p ? p : "";
}
int dsc_es_programa(const char *nombre)
{
	/* (P-1 de Claude 1) y las propias de Hispa que se ejecutan (o instalan) al
	 * abrirlas desde Mi equipo: .BIN, .HVP (los programas de Hispa Ventanas,
	 * con HVPRUN: faltaba), .BAT y .COM (ORDENES), .HPQ (PAQUETES); y .MNU
	 * (un acceso: nombra un programa y sus argumentos) */
	static const char *const ext[] = { "bin", "exe", "com", "bat", "cmd", "pif", "scr", "msi", "js", "jse", "vbs", "vbe", "wsf", "wsh",
		"lnk", "hpq", "hvp", "mnu", "hta", "jar", "ps1", "reg", "cpl", "dll", "sys", "drv", "ocx", "inf", "scf", "url", 0 };
	char e[16];
	const char *x;
	int k;
	/* (también «foto.jpg.exe»: lo que manda es la última; y con espacios o
	 * puntos detrás, que el disco quita: «virus.exe .») */
	cp(e, "", sizeof e);
	{
		char t[DSC_RUTA];
		int n;
		cp(t, nombre, sizeof t);
		n = (int)lg(t);
		while (n > 0 && (t[n - 1] == ' ' || t[n - 1] == '.')) t[--n] = 0;
		x = extension(t);
		cp(e, x, sizeof e);
	}
	for (k = 0; ext[k]; k++) if (iguales_sin_caja(e, ext[k])) return 1;
	/* (N-7 de Claude 1) el alias 8.3: «x.exe_» (lo que queda de «x.exe» y una
	 * letra rara) se llama también X~1.EXE: con una extensión de más de tres
	 * letras, se miran además las tres primeras */
	if (lg(e) > 3) {
		e[3] = 0;
		for (k = 0; ext[k]; k++) if (lg(ext[k]) == 3 && iguales_sin_caja(e, ext[k])) return 1;
	}
	return 0;
}

static int prohibida(u32 u)
{
	return u < 0x20 || u == 0x7F || u == '\\' || u == '/' || u == ':' || u == '*' || u == '?' || u == '"' || u == '<' || u == '>' || u == '|'
	       || u == 0xFFFD || (u >= 0x80 && u < 0xA0) || u == 0x200E || u == 0x200F || (u >= 0x202A && u <= 0x202E) || (u >= 0x2066 && u <= 0x2069);
}
void dsc_nombre_seguro(const char *nombre, char *d, int cabe)
{
	static const char *const dos[] = { "con", "prn", "aux", "nul", "clock$", "conin$", "conout$", 0 };
	char t[600], base[16];
	const char *p = nombre, *q;
	int l = 0, n, letras = 0, k;
	u32 u;
	if (cabe <= 0) return;
	/* sin carpetas: lo de detrás de la última barra */
	for (q = nombre; *q; q++) if (*q == '/' || *q == '\\') p = q + 1;
	while ((n = lee8(p, &u)) && l < (int)sizeof t - 5 && letras < 120) {
		p += n;
		if (prohibida(u)) { if (l && t[l - 1] != '_') { t[l++] = '_'; letras++; } continue; }
		if (u == ' ' && (!l || t[l - 1] == ' ')) continue;	/* (sin espacios al principio ni dos seguidos) */
		l += pon8(u, t + l);
		letras++;
	}
	t[l] = 0;
	/* sin puntos, espacios ni «_» al principio; sin puntos ni espacios al final */
	for (k = 0; t[k] == '.' || t[k] == ' ' || t[k] == '_'; k++) ;
	if (k) { int i = 0; while (t[k + i]) { t[i] = t[k + i]; i++; } t[i] = 0; l = i; }
	while (l > 0 && (t[l - 1] == '.' || t[l - 1] == ' ' || t[l - 1] == '_')) t[--l] = 0;
	if (!l) cp(t, "descarga", sizeof t);
	/* los nombres del DOS, con o sin extensión: «con.txt» es la consola */
	for (k = 0; k < 15 && t[k] && t[k] != '.'; k++) base[k] = (char)minus((u8)t[k]);
	base[k] = 0;
	{
		int malo = 0, i;
		for (i = 0; dos[i]; i++) if (iguales_sin_caja(base, dos[i])) malo = 1;
		if ((lg(base) == 4) && (empieza_sin_caja(base, "com") || empieza_sin_caja(base, "lpt")) && base[3] >= '0' && base[3] <= '9') malo = 1;
		if (malo) {
			char v[600];
			cp(v, "_", sizeof v);
			cat(v, t, sizeof v);
			cp(t, v, sizeof t);
		}
	}
	cp(d, t, cabe);
	/* (si no cabe: se corta por una letra entera, sin dejar media)
	 * (N-2 de Claude 1) se mira en t el octeto que SEGUÍA al corte (d[cabe - 1]
	 * ya es el 0 del final): si es de continuación, la letra quedaba a medias */
	if ((int)lg(t) >= cabe) {
		int i = cabe - 1;
		while (i > 0 && ((u8)t[i] & 0xC0) == 0x80) i--;
		d[i] = 0;
		while (i > 0 && (d[i - 1] == '.' || d[i - 1] == ' ')) d[--i] = 0;	/* (y sin punto ni espacio al final tras cortar) */
	}
}
static int hexv(int c) { c = minus(c); return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
void dsc_nombre_de_url(const char *url, char *d, int cabe)
{
	char t[600];
	const char *p = url, *ini, *fin;
	int l = 0;
	while (*p == ' ') p++;
	if (empieza_sin_caja(p, "https://")) p += 8;
	else if (empieza_sin_caja(p, "http://")) p += 7;
	/* el camino: tras el servidor */
	while (*p && *p != '/' && *p != '?' && *p != '#') p++;
	ini = p;
	for (fin = p; *fin && *fin != '?' && *fin != '#'; fin++) if (*fin == '/') ini = fin + 1;
	for (p = ini; p < fin && l < (int)sizeof t - 1; p++) {
		if (*p == '%' && p + 2 < fin && hexv((u8)p[1]) >= 0 && hexv((u8)p[2]) >= 0) {
			t[l++] = (char)(hexv((u8)p[1]) * 16 + hexv((u8)p[2]));
			p += 2;
		} else if (*p == '+') t[l++] = ' ';
		else t[l++] = *p;
	}
	t[l] = 0;
	dsc_nombre_seguro(l ? t : "descarga", d, cabe);
}
const char *dsc_ext_de_tipo(const char *tipo)
{
	static const char *const t[] = {
		"image/png", "png", "image/jpeg", "jpg", "image/jpg", "jpg", "image/gif", "gif", "image/bmp", "bmp", "image/x-ms-bmp", "bmp",
		"image/webp", "webp", "image/svg+xml", "svg", "image/x-icon", "ico", "image/vnd.microsoft.icon", "ico", "image/tiff", "tif",
		"application/pdf", "pdf", "text/plain", "txt", "text/html", "htm", "text/csv", "csv", "text/markdown", "md", "application/rtf", "rtf", "text/rtf", "rtf",
		"application/zip", "zip", "application/json", "json", "application/xml", "xml", "text/xml", "xml",
		"application/vnd.oasis.opendocument.text", "odt", "application/vnd.oasis.opendocument.spreadsheet", "ods",
		"application/vnd.oasis.opendocument.presentation", "odp",
		"application/vnd.openxmlformats-officedocument.wordprocessingml.document", "docx",
		"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet", "xlsx",
		"application/vnd.openxmlformats-officedocument.presentationml.presentation", "pptx",
		"application/msword", "doc", "application/vnd.ms-excel", "xls", "audio/mpeg", "mp3", "audio/ogg", "ogg", "audio/wav", "wav",
		"audio/x-wav", "wav", "audio/flac", "flac", 0 };
	int k;
	if (!tipo) return 0;
	for (k = 0; t[k]; k += 2) if (iguales_sin_caja(tipo, t[k])) return t[k + 1];
	return 0;
}
int dsc_unico(char *ruta, int cabe)
{
	char base[DSC_RUTA], ext[40], t[DSC_RUTA + 16], nn[12];
	const char *e;
	int k, n;
	if (!existe(ruta)) return 0;
	cp(base, ruta, sizeof base);
	e = extension(base);
	ext[0] = 0;
	if (*e && lg(e) < 30) { cp(ext, e - 1, sizeof ext); base[lg(base) - lg(ext)] = 0; }
	for (k = 2; k < 1000; k++) {
		cp(t, base, sizeof t);
		cat(t, " (", sizeof t);
		num(nn, (u32)k, sizeof nn);
		cat(t, nn, sizeof t);
		cat(t, ")", sizeof t);
		cat(t, ext, sizeof t);
		n = (int)lg(t);
		if (n >= cabe || n >= DSC_RUTA - 6) return -1;
		if (!existe(t)) { cp(ruta, t, cabe); return 0; }
	}
	return -1;
}

/* =============================================================================
 *  La cola
 * ============================================================================= */
typedef struct {
	dsc_info i;
	char tra[DSC_RUTA];	/* NOMBRE.TRA (UTF-8); los de al lado, con otra extensión */
	u32 tarea;		/* la de DESCARGA mientras baja (0: ninguna) */
	u32 desde;		/* (tics) cuándo se pidió parar, o cuándo vuelve a probar */
	int parando;		/* 1 cancelar, 2 pausar, 3 pausar para soltarla */
	unsigned max;
	u32 visto;		/* (tics) cuándo se miró el avance */
} trabajo;
static trabajo cola[DSC_MAX];
static int simultaneas = 2, reintentos = 2;

void dsc_pon_simultaneas(int n) { simultaneas = n < 1 ? 1 : n > 4 ? 4 : n; }
void dsc_pon_reintentos(int n) { reintentos = n < 0 ? 0 : n > 5 ? 5 : n; }

static u32 tics(void) { return sc4(L_TICS, 0, 0, 0); }
static u32 hz(void) { u32 h = sc4(L_DATO, DATO_HZ, 0, 0); return ES_ERROR(h) || !h ? 100 : h; }

/* t := el .TRA del trabajo con otra extensión */
static void al_lado(const trabajo *w, const char *ext, char *t, int cabe)
{
	int n;
	cp(t, w->tra, cabe);
	n = (int)lg(t);
	if (n > 4) t[n - 4] = 0;
	cat(t, ext, cabe);
}
/* el destino con otra extensión (DESTINO.PAR, DESTINO.PAI: como con_extensión de udescarg.cas) */
static void destino_con(const trabajo *w, const char *ext, char *t, int cabe)
{
	int i;
	cp(t, w->i.destino, cabe);
	i = (int)lg(t);
	while (i > 0 && t[i - 1] != '.' && t[i - 1] != '\\' && t[i - 1] != ':') i--;
	if (i > 0 && t[i - 1] == '.') t[i - 1] = 0;
	cat(t, ext, cabe);
}

/* la dirección, como va en el .TRA: solo ASCII visible (lo demás, %XX).
 * (N-3 de Claude 1) 0 si no cabe entera: con muchas letras que no son ASCII
 * (cada una, tres) se RECORTABA sin decirlo y se habría pedido otra dirección */
static int url_a_trabajo(const char *u, char *d, int cabe)
{
	static const char hx[] = "0123456789ABCDEF";
	int l = 0;
	for (; *u && l < cabe - 4; u++) {
		u8 c = (u8)*u;
		if (c > ' ' && c < 0x7F) d[l++] = (char)c;
		else { d[l++] = '%'; d[l++] = hx[c >> 4]; d[l++] = hx[c & 15]; }
	}
	d[l] = 0;
	return !*u;
}

int dsc_nueva(const char *url, const char *destino, unsigned max, const char *galleta, int banderas)
{
	char carpeta[DSC_RUTA], t[DSC_URL * 2 + DSC_RUTA + 200], x[DSC_URL + 8], d437[DSC_RUTA], nn[16];
	trabajo *w = 0;
	int k, l;
	u32 s;
	if (!url || !dsc_es_url(url)) { error_ult = "solo se bajan direcciones http:// o https://"; return -1; }
	while (*url == ' ') url++;
	if (lg(url) >= DSC_URL - 1) { error_ult = "la dirección es demasiado larga"; return -1; }
	if (!destino || !destino[0] || lg(destino) >= DSC_RUTA - 8) { error_ult = "falta el archivo de destino (o la ruta es demasiado larga)"; return -1; }
	/* (N-6 de Claude 1) ni un control en el destino: un salto de línea metería
	 * líneas en el .TRA (max=, quitar escudo=1). Hoy siempre llega saneado */
	for (k = 0; destino[k]; k++) if ((u8)destino[k] < 0x20 || destino[k] == 0x7F) { error_ult = "el nombre del archivo de destino no vale"; return -1; }
	if (!url_a_trabajo(url, x, sizeof x)) { error_ult = "la dirección es demasiado larga"; return -1; }	/* (N-3) antes de coger sitio en la cola */
	for (k = 0; k < DSC_MAX; k++) if (cola[k].i.estado == DSC_LIBRE) { w = &cola[k]; break; }
	if (!w) { error_ult = "hay demasiadas descargas a la vez"; return -1; }
	if (dsc_carpeta(carpeta, sizeof carpeta)) { error_ult = "no se puede hacer la carpeta de las descargas del usuario"; return -1; }
	pon0(w, sizeof *w);
	/* un nombre libre para el trabajo: D y ocho cifras hexadecimales */
	s = tics() * 2654435761u ^ (u32)k;
	for (l = 0; l < 64; l++, s += 0x9E3779B9u) {
		static const char hx[] = "0123456789ABCDEF";
		int i;
		nn[0] = 'D';
		for (i = 0; i < 7; i++) nn[1 + i] = hx[(s >> (i * 4)) & 15];
		nn[8] = 0;
		cp(w->tra, carpeta, sizeof w->tra);
		cat(w->tra, "\\", sizeof w->tra);
		cat(w->tra, nn, sizeof w->tra);
		cat(w->tra, ".TRA", sizeof w->tra);
		if (!existe(w->tra)) break;
	}
	if (l == 64) { error_ult = "no se encuentra un nombre libre para el trabajo"; return -1; }
	cp(w->i.url, url, sizeof w->i.url);
	cp(w->i.destino, destino, sizeof w->i.destino);
	w->max = max ? max : DSC_MAX_DEFECTO;
	/* el .TRA: en la 437 (el destino) y en ASCII (la dirección) */
	cp(t, "url=", sizeof t);
	cat(t, x, sizeof t);
	cat(t, "\r\ndestino=", sizeof t);
	dsc_utf8_a_437(destino, d437, sizeof d437);
	cat(t, d437, sizeof t);
	cat(t, "\r\nmax=", sizeof t);
	num(nn, w->max, sizeof nn);
	cat(t, nn, sizeof t);
	cat(t, "\r\n", sizeof t);
	if (banderas & DSC_ESCUDO) cat(t, "escudo=1\r\n", sizeof t);
	if (galleta && galleta[0]) {
		char g[DSC_URL];
		int i, j = 0;
		for (i = 0; galleta[i] && j < (int)sizeof g - 1; i++) if ((u8)galleta[i] >= ' ') g[j++] = galleta[i];
		g[j] = 0;
		cat(t, "galleta=", sizeof t);
		cat(t, g, sizeof t);
		cat(t, "\r\n", sizeof t);
	}
	if (escribe_todo(w->tra, t, lg(t))) { error_ult = "no se puede escribir el trabajo de la descarga"; return -1; }
	w->i.estado = DSC_ESPERA;
	cp(w->i.texto, "En espera", sizeof w->i.texto);
	return k;
}

static int lanza(trabajo *w, int suelto)
{
	char a[DSC_RUTA + 16], r[DSC_RUTA + 16];
	u32 t;
	char p[DSC_RUTA];
	/* lo de antes (una pausa o un «cancelar» ya atendidos), fuera: así no se para nada más empezar */
	al_lado(w, ".PAU", p, sizeof p); borra(p);
	al_lado(w, ".CAN", p, sizeof p); borra(p);
	dsc_utf8_a_437(w->tra, r, sizeof r);
	cp(a, "/TRABAJO=", sizeof a);
	cat(a, r, sizeof a);
	/* («\DESCARGA.BIN»: con la raíz, el núcleo mira antes \HISPA; nunca el de la carpeta de trabajo) */
	t = sc4(suelto ? L_SUELTO : L_LANZAR, (up)"\\DESCARGA.BIN", (up)a, 0);
	if (ES_ERROR(t) || !t) {
		w->i.estado = DSC_FALLIDA;
		cp(w->i.error, "no se puede poner en marcha DESCARGA.BIN (el motor de las descargas)", sizeof w->i.error);
		return -1;
	}
	w->i.intentos++;
	if (suelto) { w->tarea = 0; w->i.estado = DSC_SUELTA; return 0; }
	w->tarea = t;
	w->i.estado = DSC_BAJANDO;
	w->visto = 0;
	cp(w->i.texto, "Conectando", sizeof w->i.texto);
	return 0;
}

/* el avance: «hecho total texto nombre» */
static void lee_avance(trabajo *w)
{
	char a[DSC_RUTA], t[320], *p;
	int k = 0;
	al_lado(w, ".AVA", a, sizeof a);
	if (lee_todo(a, t, sizeof t) <= 0) return;
	p = t;
	w->i.hecho = a_num(p);
	while (*p && *p != ' ') p++;
	while (*p == ' ') p++;
	w->i.total = a_num(p);
	while (*p && *p != ' ') p++;
	while (*p == ' ') p++;
	/* el texto (sin el nombre del final: lo de detrás de su último espacio) */
	{
		char *fin = p + lg(p);
		while (fin > p && (fin[-1] == '\r' || fin[-1] == '\n')) *--fin = 0;
		while (fin > p && fin[-1] != ' ') fin--;
		if (fin > p) fin[-1] = 0;
		k = 1;
	}
	if (k) dsc_437_a_utf8(p, w->i.texto, sizeof w->i.texto);
}

/* el .INF: cómo ha acabado */
static void lee_info(trabajo *w)
{
	char a[DSC_RUTA], t[1200], v[600];
	al_lado(w, ".INF", a, sizeof a);
	w->i.http = 0;
	w->i.tipo[0] = w->i.nombre[0] = 0;
	if (lee_todo(a, t, sizeof t) <= 0) return;
	if (valor_de(t, "http", v, sizeof v)) w->i.http = (int)a_num(v);
	if (valor_de(t, "tipo", v, sizeof v)) cp(w->i.tipo, v, sizeof w->i.tipo);
	if (valor_de(t, "nombre", v, sizeof v) && v[0]) dsc_nombre_seguro(v, w->i.nombre, sizeof w->i.nombre);
	if (valor_de(t, "total", v, sizeof v) && a_num(v)) w->i.total = a_num(v);
	if (valor_de(t, "hecho", v, sizeof v)) w->i.hecho = a_num(v);
	if (valor_de(t, "error", v, sizeof v) && v[0]) dsc_437_a_utf8(v, w->i.error, sizeof w->i.error);
}

static void borra_a_medias(trabajo *w)
{
	char p[DSC_RUTA];
	destino_con(w, ".PAR", p, sizeof p); borra(p);
	destino_con(w, ".PAI", p, sizeof p); borra(p);
}

static void ha_acabado(trabajo *w, u32 codigo)
{
	w->tarea = 0;
	w->i.codigo = (int)codigo;
	lee_avance(w);
	lee_info(w);
	switch (codigo) {
	case 0:
		w->i.estado = DSC_HECHA;
		cp(w->i.texto, "Hecha", sizeof w->i.texto);
		w->i.error[0] = 0;
		break;
	case 3:
		w->i.estado = DSC_CANCELADA;
		borra_a_medias(w);
		cp(w->i.texto, "Cancelada", sizeof w->i.texto);
		break;
	case 6:
		if (w->parando == 3) { w->parando = 0; lanza(w, 1); return; }	/* (soltarla: sigue el motor, desde ahí) */
		w->i.estado = DSC_PAUSADA;
		cp(w->i.texto, "En pausa", sizeof w->i.texto);
		break;
	default:
		/* (la red: otra vez, un poco después; DESCARGA ya lo ha intentado él) */
		if (codigo == 1 && w->i.http == 0 && w->parando == 0 && w->i.intentos <= reintentos) {
			w->i.estado = DSC_ESPERA;
			w->desde = tics() + hz() * 2 * (u32)w->i.intentos;
			cp(w->i.texto, "Esperando para reintentar", sizeof w->i.texto);
			return;
		}
		w->i.estado = DSC_FALLIDA;
		if (!w->i.error[0]) {
			const char *e = codigo == 4 ? "el servidor no lo tiene (404)" : codigo == 5 ? "ya lo está bajando otro programa"
				      : codigo == 7 ? "es más grande de lo que se deja bajar" : codigo == 255 ? "DESCARGA.BIN se ha parado de golpe"
				      : "no se ha podido bajar";
			cp(w->i.error, e, sizeof w->i.error);
		}
		cp(w->i.texto, "No se ha podido", sizeof w->i.texto);
		break;
	}
	w->parando = 0;
}

void dsc_atiende(void)
{
	int k, activos = 0;
	u32 ahora = tics(), h = hz();
	for (k = 0; k < DSC_MAX; k++) {
		trabajo *w = &cola[k];
		u32 r;
		if (w->i.estado != DSC_BAJANDO || !w->tarea) continue;
		r = sc4(L_ESPERAR, w->tarea, 1, 0);
		if (r != SIGUE) { ha_acabado(w, r); continue; }
		activos++;
		if (!w->visto || ahora - w->visto >= h / 4) { w->visto = ahora ? ahora : 1; lee_avance(w); }
		/* si se le ha pedido parar y no para (esperando a una red que no
		 * contesta...), se le acaba: 1,5 s al cancelar, 3 s al pausar */
		if (w->parando && ahora - w->desde > (w->parando == 1 ? h * 3 / 2 : h * 3)) {
			sc4(L_ESPERAR, w->tarea, 2, 0);
			r = sc4(L_ESPERAR, w->tarea, 0, 0);	/* (recogerla) */
			ha_acabado(w, w->parando == 1 ? 3 : 6);
			activos--;
		}
	}
	for (k = 0; k < DSC_MAX && activos < simultaneas; k++) {
		trabajo *w = &cola[k];
		if (w->i.estado != DSC_ESPERA) continue;
		if (w->desde && (int)(w->desde - ahora) > 0) continue;
		w->desde = 0;
		if (!lanza(w, 0)) activos++;
	}
}

int dsc_info_de(int n, dsc_info *i)
{
	if (n < 0 || n >= DSC_MAX || cola[n].i.estado == DSC_LIBRE) return -1;
	*i = cola[n].i;
	return 0;
}
int dsc_estado(int n) { return n < 0 || n >= DSC_MAX ? DSC_LIBRE : cola[n].i.estado; }

static int pide_parar(int n, int como)
{
	trabajo *w;
	char p[DSC_RUTA];
	if (n < 0 || n >= DSC_MAX) return -1;
	w = &cola[n];
	if (w->i.estado == DSC_ESPERA || (w->i.estado == DSC_PAUSADA && como == 1)) {
		if (como == 1) { w->i.estado = DSC_CANCELADA; borra_a_medias(w); cp(w->i.texto, "Cancelada", sizeof w->i.texto); }
		else if (como == 2) { w->i.estado = DSC_PAUSADA; cp(w->i.texto, "En pausa", sizeof w->i.texto); }
		else return lanza(w, 1);
		return 0;
	}
	if (w->i.estado == DSC_PAUSADA && como == 3) return lanza(w, 1);
	if (w->i.estado != DSC_BAJANDO) return -1;
	al_lado(w, como == 1 ? ".CAN" : ".PAU", p, sizeof p);
	escribe_todo(p, "1\r\n", 3);
	w->parando = como;
	w->desde = tics();
	cp(w->i.texto, como == 1 ? "Cancelando" : "Parando", sizeof w->i.texto);
	return 0;
}
int dsc_cancela(int n) { return pide_parar(n, 1); }
/* (ABRIR-URL) lo bajado a medias de un trabajo que ya no baja (fallido o en
 * pausa), fuera: quien no lo va a reanudar */
void dsc_borra_a_medias(int n)
{
	if (n < 0 || n >= DSC_MAX || cola[n].i.estado == DSC_LIBRE || cola[n].i.estado == DSC_BAJANDO || cola[n].i.estado == DSC_SUELTA) return;
	borra_a_medias(&cola[n]);
}
int dsc_pausa(int n) { return pide_parar(n, 2); }
int dsc_suelta(int n) { return pide_parar(n, 3); }
int dsc_reanuda(int n)
{
	if (n < 0 || n >= DSC_MAX) return -1;
	if (cola[n].i.estado != DSC_PAUSADA && cola[n].i.estado != DSC_FALLIDA) return -1;
	cola[n].i.estado = DSC_ESPERA;
	cola[n].i.error[0] = 0;
	cola[n].desde = 0;
	cola[n].i.intentos = 0;
	cp(cola[n].i.texto, "En espera", sizeof cola[n].i.texto);
	return 0;
}
void dsc_olvida(int n)
{
	trabajo *w;
	char p[DSC_RUTA];
	if (n < 0 || n >= DSC_MAX || cola[n].i.estado == DSC_LIBRE) return;
	w = &cola[n];
	if (w->i.estado == DSC_BAJANDO) {
		/* (aún baja: se le acaba, y lo bajado a medias, fuera) */
		sc4(L_ESPERAR, w->tarea, 2, 0);
		sc4(L_ESPERAR, w->tarea, 0, 0);
		borra_a_medias(w);
	}
	if (w->i.estado != DSC_SUELTA) {
		al_lado(w, ".AVA", p, sizeof p); borra(p);
		al_lado(w, ".INF", p, sizeof p); borra(p);
		al_lado(w, ".CAN", p, sizeof p); borra(p);
		al_lado(w, ".PAU", p, sizeof p); borra(p);
		al_lado(w, ".VEL", p, sizeof p); borra(p);	/* (GESTOR) */
		borra(w->tra);
	}
	pon0(w, sizeof *w);
}

/* =============================================================================
 *  (GESTOR, 22/12/2026) Para el gestor de descargas (castel/nucleo32/gestdesc)
 *  y para quien le manda algo (el Navegador, la orden DESCARGA de la consola)
 * ============================================================================= */
int dsc_pon_velocidad(int n, unsigned kbs)
{
	char p[DSC_RUTA], t[16];
	if (n < 0 || n >= DSC_MAX || cola[n].i.estado == DSC_LIBRE) return -1;
	al_lado(&cola[n], ".VEL", p, sizeof p);
	if (!kbs) { borra(p); return 0; }
	num(t, kbs, sizeof t);
	cat(t, "\r\n", sizeof t);
	return escribe_todo(p, t, lg(t));
}
int dsc_lee_todo(const char *ruta8, char *d, int cabe) { return lee_todo(ruta8, d, cabe); }
int dsc_escribe_todo(const char *ruta8, const char *t, unsigned n) { return escribe_todo(ruta8, t, n); }
int dsc_existe(const char *ruta8) { return existe(ruta8); }
void dsc_borra(const char *ruta8) { borra(ruta8); }
int dsc_haz_carpeta(const char *ruta8) { return haz_carpeta(ruta8); }
int dsc_renombra(const char *viejo8, const char *nuevo8)
{
	char a[DSC_RUTA + 8], b[DSC_RUTA + 8];
	dsc_utf8_a_437(viejo8, a, sizeof a);
	dsc_utf8_a_437(nuevo8, b, sizeof b);
	return ES_ERROR(sc4(L_RENOMBRAR, (up)a, (up)b, 0)) ? -1 : 0;
}
int dsc_largo(const char *ruta8)
{
	u32 m = abre(ruta8, M_LEER), r;
	if (ES_ERROR(m)) return -1;
	r = sc4(L_LARGO, m, 0, 0);
	sc4(L_CERRAR, m, 0, 0);
	return ES_ERROR(r) ? -1 : (int)r;
}
void dsc_a_medias(const char *destino8, const char *ext, char *d, int cabe)
{
	trabajo w;
	cp(w.i.destino, destino8, sizeof w.i.destino);
	destino_con(&w, ext, d, cabe);
}

/* ¿está GESTDESC.BIN en el sistema? (como Escudo: X:\HISPA o X:\) */
int dsc_gestor_instalado(void)
{
	char p[40];
	p[0] = letra_sistema(); p[1] = 0;
	cat(p, ":\\HISPA\\GESTDESC.BIN", sizeof p);
	if (existe(p)) return 1;
	p[0] = letra_sistema(); p[1] = 0;
	cat(p, ":\\GESTDESC.BIN", sizeof p);
	return existe(p);
}
int dsc_gestor_abierto(void)
{
	u32 r = sc4(L_CERROJO, 2, (up)DSC_CERROJO_GESTOR, 0);
	return !ES_ERROR(r) && r != 0;
}
/* lo que va en un valor de la entrada: sin saltos de línea ni letras de control */
static int con_control(const char *v)
{
	for (; v && *v; v++) if ((u8)*v < ' ' || *v == 0x7F) return 1;
	return 0;
}
static void pon_valor(char *t, int cabe, const char *clave, const char *v)
{
	int n, k;
	if (!v || !v[0]) return;
	cat(t, clave, cabe);
	cat(t, "=", cabe);
	n = (int)lg(t);
	for (k = 0; v[k] && n < cabe - 3; k++) if ((u8)v[k] >= ' ' && v[k] != 0x7F) t[n++] = v[k];
	t[n] = 0;
	cat(t, "\r\n", cabe);
}
int dsc_al_gestor(const char *url, const char *destino, const char *carpeta, unsigned max,
		  const char *galleta, const char *sha, const char *paquete)
{
	static char t[DSC_URL * 2 + DSC_RUTA * 2 + 400];
	char c[DSC_RUTA], tmp[DSC_RUTA], ent[DSC_RUTA], nn[16];
	u32 s, r;
	int l, i;
	if (!url || !dsc_es_url(url) || lg(url) >= DSC_URL - 1) { error_ult = "solo se mandan direcciones http:// o https://"; return -1; }
	if (!dsc_gestor_instalado()) { error_ult = "el gestor de descargas no está instalado"; return -1; }
	/* (nada se recorta ni se limpia en silencio: si no vale, se dice) */
	if (con_control(url) || con_control(destino) || con_control(carpeta) || con_control(paquete)) { error_ult = "lleva letras de control"; return -1; }
	if ((destino && lg(destino) >= DSC_RUTA - 12) || (carpeta && lg(carpeta) >= DSC_RUTA - 12)) { error_ult = "la ruta es demasiado larga"; return -1; }
	if (galleta && lg(galleta) >= DSC_URL - 1) { error_ult = "la galleta es demasiado larga"; return -1; }
	/* (GD-8) el nombre del paquete tiene su tope aquí arriba, con su error
	 * (el del gestor: 95 letras); así pon_valor no recorta nada en silencio */
	if (paquete && lg(paquete) > 95) { error_ult = "el nombre del paquete es demasiado largo (95 letras como mucho)"; return -1; }
	if (sha && lg(sha) > 64) { error_ult = "la huella es demasiado larga"; return -1; }
	if (dsc_carpeta(c, sizeof c)) { error_ult = "no se puede hacer la carpeta de las descargas del usuario"; return -1; }
	while (*url == ' ') url++;
	t[0] = 0;
	pon_valor(t, sizeof t, "url", url);
	pon_valor(t, sizeof t, "destino", destino);
	pon_valor(t, sizeof t, "carpeta", carpeta);
	if (max) { num(nn, max, sizeof nn); pon_valor(t, sizeof t, "max", nn); }
	pon_valor(t, sizeof t, "galleta", galleta);
	pon_valor(t, sizeof t, "sha", sha);
	pon_valor(t, sizeof t, "paquete", paquete);
	/* un nombre libre: G y siete cifras hexadecimales; se escribe como .TMP y
	 * se le cambia el nombre a .ENT ya entero (el gestor nunca ve uno a medias) */
	s = tics() * 2654435761u ^ (u32)lg(url);
	for (l = 0; l < 64; l++, s += 0x9E3779B9u) {
		static const char hx[] = "0123456789ABCDEF";
		nn[0] = 'G';
		for (i = 0; i < 7; i++) nn[1 + i] = hx[(s >> (i * 4)) & 15];
		nn[8] = 0;
		cp(ent, c, sizeof ent); cat(ent, "\\", sizeof ent); cat(ent, nn, sizeof ent);
		cp(tmp, ent, sizeof tmp);
		cat(ent, ".ENT", sizeof ent);
		cat(tmp, ".TMP", sizeof tmp);
		if (!existe(ent) && !existe(tmp)) break;
	}
	if (l == 64) { error_ult = "no se encuentra un nombre libre para la entrada"; return -1; }
	if (escribe_todo(tmp, t, lg(t)) || dsc_renombra(tmp, ent)) { borra(tmp); error_ult = "no se puede dejar la descarga al gestor"; return -1; }
	if (dsc_gestor_abierto()) return 0;
	r = sc4(L_DATO, DATO_ESCRITORIO, 0, 0);
	if (r != 1) return 1;
	/* («\GESTDESC.BIN»: con la raíz, el núcleo mira antes \HISPA) */
	r = sc4(L_SUELTO, (up)"\\GESTDESC.BIN", (up)"", 0);
	return ES_ERROR(r) ? 1 : 0;
}
