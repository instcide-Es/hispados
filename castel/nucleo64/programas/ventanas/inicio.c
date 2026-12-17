/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/inicio.c - Hispa-64: el menú Inicio del
 * escritorio (docs/64/HISPA-64.md, sección 65). Diseño propio:
 *
 *  - arriba, el usuario: su inicial en un círculo, su nombre y el día; a la
 *    derecha, «Mi carpeta», «Configuración» e «Instalar…» o «Actualizar…»;
 *  - el cuadro de BUSCAR: lo que se escribe con el menú abierto va ahí (no
 *    hace falta pulsarlo) y busca en los programas (el nombre, lo que hacen,
 *    palabras sueltas: «textos», «música», «wifi»), en los ajustes (cada
 *    sección de AJUSTES) y en los archivos de su carpeta (por el nombre);
 *  - a la izquierda, «Fijados» (una rejilla de iconos grandes: se fijan y
 *    se quitan con el botón derecho, y se ordenan) y «Usados hace poco»;
 *  - a la derecha, «Todos los programas», por categorías (Oficina,
 *    Internet, Multimedia, Juegos, Accesorios, Sistema, Herramientas), que
 *    se pliegan y se despliegan con un clic en su nombre;
 *  - abajo, botones con icono Y palabra: Consola, [h64-acerca-de] Ayuda
 *    (su menú: «Acerca de Hispa-64», el cuadro del sistema, ACERCA; y
 *    «Acerca de este equipo», en Ajustes), Bloquear y Cerrar la sesión (con
 *    cuentas), Suspender (si el equipo sabe), Reiniciar y Apagar (estos dos
 *    preguntan antes).
 *
 * Lo fijado, lo usado y las categorías plegadas se guardan en la carpeta
 * del usuario ($CASA/.config/inicio.txt): cada uno el suyo, y siguen ahí al
 * volver a arrancar.
 *
 * El teclado: lo escrito busca; las flechas van de una cosa a la que tiene
 * al lado (también en la rejilla y entre columnas); Tab y Mayús+Tab, de una
 * zona a otra (buscar, la cabecera, fijados, usados, todos, los botones de
 * abajo); Intro abre; Esc borra lo buscado y, sin nada buscado, cierra;
 * Mayús+F10 (o la tecla del menú) es el botón derecho. Con el ratón y con
 * el dedo: todo mide al menos 34 puntos de alto (a la escala).
 *
 * Nada se distingue solo por el color (Carlos es daltónico): lo elegido
 * lleva un borde y la letra en negrita, cada programa su dibujo y su
 * nombre, cada botón su palabra. La letra va a la escala de la pantalla o
 * a la que el usuario ha elegido en Ajustes (Pantalla y aspecto: «letra=»
 * de $CASA/.config/oficina/ajustes.txt), igual que el tema claro u oscuro.
 *
 * Rápido en un equipo modesto o en QEMU sin KVM: nada se lee del disco al
 * abrir salvo inicio.txt y ajustes.txt (los archivos, solo al buscar, y una
 * vez por apertura, con tope), y al mover el ratón solo se vuelve a
 * componer lo que cambia. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"
#include "inicio.h"

static ini_entorno E;
static ini_sesion S;
#define L_ (E.L)

/* ---------------------------------------------------------------- lo que hay */
enum { C_OFICINA, C_INTERNET, C_MULTIMEDIA, C_JUEGOS, C_ACCESORIOS, C_SISTEMA, C_HERRAMIENTAS, N_CAT };
static const char *const CAT_NOMBRE[N_CAT] = { "Oficina", "Internet", "Multimedia", "Juegos", "Accesorios", "Sistema", "Herramientas" };
static const char *const CAT_CLAVE[N_CAT] = { "oficina", "internet", "multimedia", "juegos", "accesorios", "sistema", "herramientas" };

/* los dibujos (ic) */
enum {
	IC_NADA, IC_GLOBO, IC_SOBRE, IC_CLICGEST, IC_WIFI, IC_PAGINA, IC_REJILLA, IC_PDF, IC_CALENDARIO, IC_BLOC,
	IC_NOTA, IC_CALCULADORA, IC_RELOJ, IC_CARACTERES, IC_TERMINAL, IC_CARPETA, IC_ENGRANAJE, IC_FOTO, IC_PALETA,
	IC_PLAY, IC_ESCUDO, IC_MANDO, IC_DISCO, IC_BLUETOOTH, IC_TERMO,
	IC_PANTALLA, IC_FOLLETO, IC_BASE, IC_FACTURA, IC_CAMARA,
	/* los de una tinta (los botones) */
	IM_APAGAR, IM_REINICIAR, IM_SUSPENDER, IM_CANDADO, IM_SALIR, IM_CONSOLA, IM_CARPETA, IM_ENGRANAJE, IM_INSTALAR,
	IM_LUPA, IM_AJUSTE, IM_ARCHIVO, IM_AYUDA
};

typedef struct {
	const char *ruta, *nombre, *explica, *claves;
	int cat, ic;
	u32 color;
} programa;

/* (las rutas, las de siempre: lo que dice a las pruebas es «la opción «RUTA sin /»») */
static const programa PR[] = {
	{ "/PLUMA", "Pluma", "Procesador de textos", "textos documentos cartas escribir word", C_OFICINA, IC_PAGINA, 0x2457A8 },
	{ "/CUENTAS", "Cuentas", "Hojas de cálculo", "hojas calculo tablas numeros excel", C_OFICINA, IC_REJILLA, 0x2E7D32 },
	{ "/PRESENTA", "Presentaciones", "Diapositivas para enseñar en pantalla", "diapositivas presentacion laminas proyector charla powerpoint impress odp pptx", C_OFICINA, IC_PANTALLA, 0xB8471A },
	{ "/PUBLICA", "Publicaciones", "Carteles, folletos y boletines", "carteles folletos boletines tarjetas invitaciones revista maquetar publisher", C_OFICINA, IC_FOLLETO, 0x5E35B1 },
	{ "/DATOS", "Datos", "Base de datos sencilla", "base de datos fichas listas tablas consultas formularios access sqlite", C_OFICINA, IC_BASE, 0x8E2453 },
	{ "/FACTURAS", "Facturas", "Facturas con IVA, clientes y productos", "facturas iva irpf clientes productos presupuestos rectificativas cobros", C_OFICINA, IC_FACTURA, 0x00695C },
	{ "/LECTOR", "Lector de PDF", "Leer y rellenar PDF", "pdf documentos leer formularios", C_OFICINA, IC_PDF, 0xB3261E },
	{ "/AGENDA", "Agenda", "Calendario y contactos", "calendario citas contactos direcciones", C_OFICINA, IC_CALENDARIO, 0xB7410E },
	{ "/NAVEGADOR", "Navegador", "Páginas web", "internet web paginas navegar", C_INTERNET, IC_GLOBO, 0x1565C0 },
	{ "/CORREO", "Correo", "Mensajes de correo electrónico", "correo email mensajes cartas", C_INTERNET, IC_SOBRE, 0x0B6E86 },
	{ "/NAVEGADOR=--app=https://clicgest.es/", "ClicGest", "Gestión de asociaciones", "asociacion socios gestion web", C_INTERNET, IC_CLICGEST, 0x1E8E3E },
	{ "/REDWIFI", "Wi-Fi", "Las redes sin cables", "wifi red redes conectar internet", C_INTERNET, IC_WIFI, 0x3949AB },
	{ "/MIRADOR", "Mirador", "Fotos e imágenes", "fotos imagenes ver", C_MULTIMEDIA, IC_FOTO, 0x00727F },
	{ "/PINTURA", "Pintura", "Dibujo", "dibujar pintar dibujo", C_MULTIMEDIA, IC_PALETA, 0xAD1457 },
	{ "/CAMARA", "Cámara", "Verse, hacer fotos y grabar vídeo", "camara webcam foto fotos video grabar verse espejo", C_MULTIMEDIA, IC_CAMARA, 0x283593 },
	{ "/GRABADISCO", "Grabar disco", "Grabar CD, DVD y Blu-ray", "grabar disco cd dvd bluray blu-ray iso imagen grabadora quemar regrabable borrar", C_MULTIMEDIA, IC_DISCO, 0x37474F },
	{ "/REPRODUC", "Reproductor", "Música, radio y vídeo", "musica radio video sonido peliculas", C_MULTIMEDIA, IC_PLAY, 0xC23A0E },
	{ "/JUEGOS", "Juegos", "Juegos y consolas", "jugar juegos consolas mandos", C_JUEGOS, IC_MANDO, 0x7B1FA2 },
	{ "/CALCULADORA", "Calculadora", "Sumas y cuentas", "calcular sumar cuentas", C_ACCESORIOS, IC_CALCULADORA, 0x37474F },
	{ "/RELOJ", "Reloj y calendario", "La hora, alarmas y cuenta atrás", "hora alarma despertador cronometro", C_ACCESORIOS, IC_RELOJ, 0x6A1B9A },
	{ "/CARACTERES", "Mapa de caracteres", "Letras y símbolos", "simbolos letras caracteres acentos", C_ACCESORIOS, IC_CARACTERES, 0x455A64 },
	{ "/BLOC", "Bloc de notas", "Textos sencillos", "notas texto txt", C_ACCESORIOS, IC_BLOC, 0x5A6878 },
	{ "/NOTAS", "Notas", "Las notas rápidas", "notas rapidas apuntes", C_ACCESORIOS, IC_NOTA, 0x8A5A00 },
	{ "/EQUIPO", "Archivos", "Documentos y discos", "archivos carpetas documentos explorador discos", C_SISTEMA, IC_CARPETA, 0x9A6700 },
	{ "/AJUSTES", "Ajustes", "Configuración del sistema", "configuracion ajustes opciones sistema", C_SISTEMA, IC_ENGRANAJE, 0x4F6370 },
	{ "/SEGURIDAD=--ventana", "Seguridad", "Cortafuegos, Escudo y SSH", "seguridad cortafuegos escudo ssh tailscale", C_SISTEMA, IC_ESCUDO, 0x1B5E20 },
	{ "/BLUETOOTH", "Bluetooth", "Auriculares, ratones y mandos", "bluetooth auriculares altavoz", C_SISTEMA, IC_BLUETOOTH, 0x0D47A1 },
	{ "/DISCOS", "Discos", "Particiones y formato", "discos particiones formatear usb", C_SISTEMA, IC_DISCO, 0x4E5D6C },
	{ "/TERMINAL", "Terminal", "Las órdenes, en una ventana", "terminal ordenes consola comandos", C_HERRAMIENTAS, IC_TERMINAL, 0x1E262E },
	{ "/TERMO", "Termómetro", "Temperaturas y salud del equipo", "temperatura salud sensores ventilador", C_HERRAMIENTAS, IC_TERMO, 0xC62828 },
};
#define NP ((int)(sizeof PR / sizeof PR[0]))
static int hay_[NP];

/* los ajustes que se buscan (las secciones de AJUSTES) */
static const struct {
	const char *nombre, *explica, *claves, *ruta;
} AJ[] = {
	{ "Pantalla y aspecto", "Tema claro u oscuro, tamaño de la letra, brillo", "pantalla tema oscuro claro letra escala brillo aspecto resolucion", "/AJUSTES=pantalla" },
	{ "Red y Wi-Fi", "Las redes, con cable y sin cables", "red wifi internet conexion ip", "/AJUSTES=red" },
	{ "Sonido", "El volumen y probar el sonido", "sonido volumen altavoz silencio", "/AJUSTES=sonido" },
	{ "Fecha y hora", "La zona horaria y la hora", "fecha hora zona reloj", "/AJUSTES=fecha" },
	{ "Teclado", "La distribución del teclado", "teclado distribucion idioma", "/AJUSTES=teclado" },
	{ "Usuarios", "Las cuentas y las contraseñas", "usuarios cuentas contrasena", "/AJUSTES=usuarios" },
	{ "Energía", "La batería y suspender", "energia bateria suspender apagar", "/AJUSTES=energia" },
	{ "Actualizaciones", "Tener Hispa-64 al día", "actualizar actualizaciones version", "/AJUSTES=actualizaciones" },
	{ "Acerca de este equipo", "La versión, el procesador y la memoria", "acerca version equipo procesador memoria", "/AJUSTES=acerca" },
	/* [h64-acerca-de] el «Acerca de Hispa-64» del sistema (ACERCA) */
	{ "Acerca de Hispa-64", "La versión, el equipo y los derechos", "acerca hispa version derechos copyright licencia gpl carlos ayuda winver", "/ACERCA" },
};
#define NA ((int)(sizeof AJ / sizeof AJ[0]))

/* --------------------------------------------------- lo del usuario (guardado) */
#define MAX_FIJ 16
#define MAX_REC 8
static char fij[MAX_FIJ][64], rec[MAX_REC][64];
static int n_fij, n_rec;
static unsigned plegadas;		/* las categorías plegadas (un bit cada una) */
static char archivo[300];		/* $CASA/.config/inicio.txt («» sin casa: solo mientras está en marcha) */

/* ---------------------------------------------------------------- el aspecto */
typedef struct {
	u32 fondo, panel, raya, tinta, gris, cab_a, cab_b, cab_tinta, cab_gris, sel, borde, campo, campo_borde, boton,
	    boton_borde, sombra, peligro;
} paleta;
static const paleta CLARO = { 0xF6F7F9, 0xECEFF3, 0xD3D9E0, 0x1A1E24, 0x4F5965, 0x1B3656, 0x25507C, 0xFFFFFF, 0xD7E3F0,
			      0xDCE8F7, 0x1F5FAF, 0xFFFFFF, 0x6F7A87, 0xFFFFFF, 0x9AA4B0, 0x000000, 0xA4211A };
static const paleta OSCURO = { 0x1F2329, 0x262B32, 0x3A414A, 0xECEFF3, 0xB3BBC5, 0x132538, 0x1C3654, 0xFFFFFF, 0xC6D4E3,
			       0x2B3D56, 0x8AB8F0, 0x15181C, 0x8A95A2, 0x2A3038, 0x5A636E, 0x000000, 0xF59A90 };
static paleta P;
static int K = 14;			/* la letra (puntos de pantalla; 14 es el 100 %) */
#define Z(v) ((v) * K / 14)

/* ---------------------------------------------------------------- el estado */
enum { Z_BUSCA, Z_CAB, Z_FIJ, Z_REC, Z_TODOS, Z_RES, Z_PIE, N_ZONA };
enum { E_PROG, E_CAT, E_BOTON, E_AJUSTE, E_ARCHIVO, E_BUSCA };
enum { B_CARPETA, B_CONFIG, B_SISTEMA, B_CONSOLA, B_BLOQUEAR, B_SESION, B_SUSPENDER, B_REINICIAR, B_APAGAR, B_AYUDA };
typedef struct {
	int x, y, an, al;		/* (en Z_TODOS y Z_RES, sin lo corrido) */
	int clase, dato, zona;
} elemento;
#define MAX_EL 160
static elemento el[MAX_EL];
static int n_el;
static int abierto, sel = -1, con_teclado;
static int MX, MY, MW, MH;		/* el menú */
static int cab_al, pie_y, cuerpo_y, cuerpo_al;
static int col_x, col_an;		/* la columna de la izquierda */
static int todos_x, todos_an;		/* «Todos los programas» (o lo buscado: todo el cuerpo) */
static int panel_y, panel_al;		/* lo que se corre (Z_TODOS o Z_RES) */
static int desp, alto_contenido;
static char buscado[128];
static int n_resultados;
static char hoy_txt[64];

/* lo de buscar en los archivos (una vez por apertura) */
#define MAX_ARCH 1500
static char *arch_buf;
static int *arch_ini, n_arch, arch_leidos;
#define MAX_RES_ARCH 8
static int res_arch[MAX_RES_ARCH], n_res_arch;

/* el menú del botón derecho */
static int ctx_abierto, ctx_x, ctx_y, ctx_an, ctx_n, ctx_sel, ctx_prog;
static const char *ctx_txt[5];
static int ctx_cod[5];
enum { X_ABRIR, X_FIJAR, X_QUITAR, X_ANTES, X_DESPUES, X_ACERCA, X_EQUIPO };

/* lo que se pregunta (apagar, reiniciar) o se avisa */
static int pre_que;			/* IA_APAGAR, IA_REINICIAR, -1 un aviso; 0 nada */
static int pre_sel = 1;			/* 0 «Cancelar», 1 lo que se hace */
static char pre_tit[80], pre_txt[400];
static int PX, PY, PW, PH;

/* --------------------------------------------------------------- las letras */
static int cara(int negrita)
{
	return letra_cara(FAM_SANS, negrita, 0, NULL);
}

static void texto(int x, int y, const char *t, u32 c, int tam, int neg)
{
	lz_texto(L_, cara(neg), tam * 4, 0, x, y, t, c);
}

static int ancho(const char *t, int tam, int neg)
{
	return lz_ancho(cara(neg), tam * 4, 0, t);
}

/* lo que quepa en «max» puntos (con «…» si no cabe entero) */
static void texto_corto(int x, int y, int max, const char *t, u32 c, int tam, int neg)
{
	char b[300];
	int n;

	if (max <= 0)
		return;
	if (ancho(t, tam, neg) <= max) {
		texto(x, y, t, c, tam, neg);
		return;
	}
	copia(b, t, sizeof b - 4);
	n = (int)strlen(b);
	while (n > 0) {
		do
			n--;
		while (n > 0 && (b[n] & 0xC0) == 0x80);
		memcpy(b + n, "\xe2\x80\xa6", 4);
		if (ancho(b, tam, neg) <= max)
			break;
	}
	texto(x, y, b, c, tam, neg);
}

/* en el centro de an (lo que quepa) */
static void texto_centrado(int x, int an, int y, const char *t, u32 c, int tam, int neg)
{
	int w = ancho(t, tam, neg);

	if (w > an)
		texto_corto(x, y, an, t, c, tam, neg);
	else
		texto(x + (an - w) / 2, y, t, c, tam, neg);
}

/* ---------------------------------------------------- el recorte, a ratos */
static int rc[4];
static void recorta(int x, int y, int an, int al)
{
	lienzo *l = L_;

	rc[0] = l->rx0, rc[1] = l->ry0, rc[2] = l->rx1, rc[3] = l->ry1;
	if (x > l->rx0) l->rx0 = x;
	if (y > l->ry0) l->ry0 = y;
	if (x + an < l->rx1) l->rx1 = x + an;
	if (y + al < l->ry1) l->ry1 = y + al;
	if (l->rx1 < l->rx0) l->rx1 = l->rx0;
	if (l->ry1 < l->ry0) l->ry1 = l->ry0;
}

static void sin_recorta(void)
{
	L_->rx0 = rc[0], L_->ry0 = rc[1], L_->rx1 = rc[2], L_->ry1 = rc[3];
}

/* ---------------------------------------------------------------- los dibujos */
/* (en una rejilla de 32: U(v), los puntos; C(v), los dieciseisavos de lz_circulo) */
#define U(v) ((v) * t / 32)
#define C16(v) ((v) * t / 2)

static void anillo(int cx16, int cy16, int r16, int g16, u32 tinta, u32 fondo)
{
	lz_circulo(L_, cx16, cy16, r16, tinta);
	lz_circulo(L_, cx16, cy16, r16 - g16, fondo);
}

/* (lz_linea, en dieciseisavos: los extremos en la rejilla de 32 y lo grueso en puntos) */
static void linea(int x, int y, int t, int x0, int y0, int x1, int y1, int g, u32 c)
{
	lz_linea(L_, x * 16 + x0 * t / 2, y * 16 + y0 * t / 2, x * 16 + x1 * t / 2, y * 16 + y1 * t / 2, (g < 1 ? 1 : g) * 16, c);
}

/* el dibujo de un programa: un cuadrado redondeado de su color, con el
 * dibujo en blanco, de t puntos, arriba a la izquierda en (x, y) */
static void icono(int ic, u32 col, int x, int y, int t)
{
	u32 b = 0xFFFFFF;
	int g = t / 14 > 1 ? t / 14 : 1;		/* lo grueso de las rayas */
	int cx = x * 16 + C16(16), cy = y * 16 + C16(16);

	lz_redondeado(L_, x, y, t, t, t * 22 / 100, col);
	switch (ic) {
	case IC_GLOBO:
		anillo(cx, cy, C16(11), C16(2), b, col);
		lz_rect(L_, x + U(6), y + U(15), U(20), g, b);
		lz_rect(L_, x + U(15), y + U(5), g, U(22), b);
		lz_rect(L_, x + U(9), y + U(10), U(14), g, b);
		lz_rect(L_, x + U(9), y + U(21), U(14), g, b);
		anillo(cx, cy, C16(6), C16(2), b, col);
		lz_rect(L_, x + U(15), y + U(5), g, U(22), b);
		lz_rect(L_, x + U(6), y + U(15), U(20), g, b);
		break;
	case IC_SOBRE:
		lz_rect(L_, x + U(6), y + U(9), U(20), U(14), b);
		linea(x, y, t, 6, 9, 16, 17, g, col);
		linea(x, y, t, 26, 9, 16, 17, g, col);
		break;
	case IC_CLICGEST: {
		int f[] = { 0, 0, 0, 10, 3, 7, 5, 12, 7, 11, 5, 6, 9, 6 }, i;

		for (i = 0; i < 14; i += 2) {
			f[i] = (x + U(11) + f[i] * t / 20) * 16;
			f[i + 1] = (y + U(9) + f[i + 1] * t / 20) * 16;
		}
		lz_poligono(L_, f, 7, b);
		lz_rect(L_, x + U(20), y + U(6), g, U(4), b);
		lz_rect(L_, x + U(23), y + U(7), g, U(5), b);
		break;
	}
	case IC_WIFI: {
		int p[10];

		recorta(x + U(3), y + U(4), U(26), U(23));
		lz_circulo(L_, cx, y * 16 + C16(25), C16(17), b);
		lz_circulo(L_, cx, y * 16 + C16(25), C16(14), col);
		lz_circulo(L_, cx, y * 16 + C16(25), C16(11), b);
		lz_circulo(L_, cx, y * 16 + C16(25), C16(8), col);
		lz_circulo(L_, cx, y * 16 + C16(25), C16(5), b);
		sin_recorta();
		p[0] = cx, p[1] = y * 16 + C16(26);
		p[2] = (x + U(3)) * 16, p[3] = (y + U(10)) * 16;
		p[4] = (x + U(3)) * 16, p[5] = (y + U(28)) * 16;
		p[6] = (x + U(29)) * 16, p[7] = (y + U(28)) * 16;
		p[8] = (x + U(29)) * 16, p[9] = (y + U(10)) * 16;
		lz_poligono(L_, p, 5, col);
		lz_circulo(L_, cx, y * 16 + C16(23), C16(3), b);
		break;
	}
	case IC_PAGINA:
		lz_rect(L_, x + U(9), y + U(5), U(14), U(22), b);
		lz_rect(L_, x + U(12), y + U(10), U(8), g, col);
		lz_rect(L_, x + U(12), y + U(14), U(8), g, col);
		lz_rect(L_, x + U(12), y + U(18), U(5), g, col);
		linea(x, y, t, 17, 26, 27, 14, g + 1, 0xF2C14E);
		break;
	case IC_REJILLA:
		lz_rect(L_, x + U(6), y + U(7), U(20), U(18), b);
		lz_rect(L_, x + U(6), y + U(7), U(20), U(5), 0xC8E6C9);
		lz_rect(L_, x + U(12), y + U(7), g, U(18), col);
		lz_rect(L_, x + U(19), y + U(7), g, U(18), col);
		lz_rect(L_, x + U(6), y + U(12), U(20), g, col);
		lz_rect(L_, x + U(6), y + U(18), U(20), g, col);
		break;
	case IC_PDF:
		lz_rect(L_, x + U(6), y + U(4), U(20), U(24), b);
		{
			int tam = t * 24 / 100 > 6 ? t * 24 / 100 : 6, w = ancho("PDF", tam, 1);

			texto(x + (t - w) / 2, y + U(20), "PDF", col, tam, 1);
		}
		break;
	case IC_CALENDARIO: {
		char d[4];
		time_t s = time(NULL);
		struct tm m;

		localtime_r(&s, &m);
		fmt(d, sizeof d, "%d", m.tm_mday);
		lz_rect(L_, x + U(6), y + U(8), U(20), U(18), b);
		lz_rect(L_, x + U(6), y + U(8), U(20), U(5), lz_mezcla_color(col, 0, 90));
		lz_rect(L_, x + U(10), y + U(5), g + 1, U(5), b);
		lz_rect(L_, x + U(21), y + U(5), g + 1, U(5), b);
		texto_centrado(x + U(6), U(20), y + U(24), d, col, t * 30 / 100 > 6 ? t * 30 / 100 : 6, 1);
		break;
	}
	case IC_BLOC: {
		int k;

		lz_rect(L_, x + U(8), y + U(6), U(16), U(21), b);
		for (k = 0; k < 4; k++)
			lz_rect(L_, x + U(11), y + U(12 + 4 * k), U(10), g, col);
		for (k = 0; k < 3; k++)
			lz_rect(L_, x + U(10 + 5 * k), y + U(4), g + 1, U(4), b);
		break;
	}
	case IC_NOTA: {
		int p[6];

		lz_rect(L_, x + U(7), y + U(7), U(18), U(18), 0xFFE680);
		p[0] = (x + U(25)) * 16, p[1] = (y + U(17)) * 16;
		p[2] = (x + U(25)) * 16, p[3] = (y + U(25)) * 16;
		p[4] = (x + U(17)) * 16, p[5] = (y + U(25)) * 16;
		lz_poligono(L_, p, 3, col);
		lz_rect(L_, x + U(10), y + U(11), U(11), g, 0x5A4500);
		lz_rect(L_, x + U(10), y + U(15), U(8), g, 0x5A4500);
		break;
	}
	case IC_CALCULADORA: {
		int i, j;

		lz_redondeado(L_, x + U(8), y + U(4), U(16), U(24), U(3), b);
		lz_rect(L_, x + U(10), y + U(6), U(12), U(5), col);
		for (i = 0; i < 3; i++)
			for (j = 0; j < 3; j++)
				lz_rect(L_, x + U(10 + 4 * i), y + U(13 + 4 * j), U(3), U(3), col);
		break;
	}
	case IC_RELOJ:
		lz_circulo(L_, cx, cy, C16(11), b);
		linea(x, y, t, 16, 16, 16, 8, g + 1, col);
		linea(x, y, t, 16, 16, 22, 18, g + 1, col);
		lz_circulo(L_, cx, cy, C16(2), col);
		break;
	case IC_CARACTERES:
		texto_centrado(x, t, y + U(25), "Ñ", b, t * 58 / 100 > 7 ? t * 58 / 100 : 7, 1);
		break;
	case IC_TERMINAL:
		linea(x, y, t, 8, 10, 15, 16, g + 1, b);
		linea(x, y, t, 15, 16, 8, 22, g + 1, b);
		lz_rect(L_, x + U(17), y + U(21), U(8), g + 1, b);
		break;
	case IC_CARPETA:
		lz_redondeado(L_, x + U(5), y + U(8), U(10), U(6), U(2), b);
		lz_redondeado(L_, x + U(5), y + U(11), U(22), U(14), U(2), b);
		lz_rect(L_, x + U(5), y + U(13), U(22), g, lz_mezcla_color(col, 0xFFFFFF, 140));
		break;
	case IC_ENGRANAJE:
		linea(x, y, t, 16, 5, 16, 27, g * 3, b);
		linea(x, y, t, 5, 16, 27, 16, g * 3, b);
		linea(x, y, t, 8, 8, 24, 24, g * 3, b);
		linea(x, y, t, 24, 8, 8, 24, g * 3, b);
		lz_circulo(L_, cx, cy, C16(8), b);
		lz_circulo(L_, cx, cy, C16(4), col);
		break;
	case IC_FOTO: {
		int m[10];

		lz_rect(L_, x + U(5), y + U(8), U(22), U(16), b);
		lz_rect(L_, x + U(7), y + U(10), U(18), U(12), lz_mezcla_color(col, 0xFFFFFF, 60));
		m[0] = (x + U(7)) * 16, m[1] = (y + U(22)) * 16;
		m[2] = (x + U(13)) * 16, m[3] = (y + U(14)) * 16;
		m[4] = (x + U(17)) * 16, m[5] = (y + U(19)) * 16;
		m[6] = (x + U(20)) * 16, m[7] = (y + U(16)) * 16;
		m[8] = (x + U(25)) * 16, m[9] = (y + U(22)) * 16;
		lz_poligono(L_, m, 5, col);
		lz_circulo(L_, (x + U(21)) * 16, (y + U(13)) * 16, C16(2), 0xFFE680);
		break;
	}
	case IC_PALETA:
		lz_circulo(L_, cx, cy, C16(11), b);
		lz_circulo(L_, (x + U(11)) * 16, (y + U(12)) * 16, C16(2), 0xD32F2F);
		lz_circulo(L_, (x + U(17)) * 16, (y + U(9)) * 16, C16(2), 0xF9A825);
		lz_circulo(L_, (x + U(22)) * 16, (y + U(13)) * 16, C16(2), 0x1E88E5);
		lz_circulo(L_, (x + U(10)) * 16, (y + U(18)) * 16, C16(2), 0x43A047);
		lz_circulo(L_, (x + U(19)) * 16, (y + U(21)) * 16, C16(3), col);
		break;
	case IC_PLAY: {
		int p[6];

		lz_circulo(L_, cx, cy, C16(11), b);
		p[0] = (x + U(13)) * 16, p[1] = (y + U(10)) * 16;
		p[2] = (x + U(13)) * 16, p[3] = (y + U(22)) * 16;
		p[4] = (x + U(23)) * 16, p[5] = (y + U(16)) * 16;
		lz_poligono(L_, p, 3, col);
		break;
	}
	case IC_ESCUDO: {
		int p[] = { 16, 4, 26, 8, 25, 18, 16, 28, 7, 18, 6, 8 }, i;

		for (i = 0; i < 12; i += 2) {
			p[i] = (x + U(p[i])) * 16;
			p[i + 1] = (y + U(p[i + 1])) * 16;
		}
		lz_poligono(L_, p, 6, b);
		linea(x, y, t, 11, 16, 15, 20, g + 1, col);
		linea(x, y, t, 15, 20, 21, 12, g + 1, col);
		break;
	}
	case IC_MANDO:
		lz_redondeado(L_, x + U(4), y + U(10), U(24), U(14), U(6), b);
		lz_rect(L_, x + U(8), y + U(16), U(7), U(2) > g ? U(2) : g, col);
		lz_rect(L_, x + U(10), y + U(14), U(2) > g ? U(2) : g, U(7), col);
		lz_circulo(L_, (x + U(21)) * 16, (y + U(15)) * 16, C16(2), col);
		lz_circulo(L_, (x + U(24)) * 16, (y + U(19)) * 16, C16(2), col);
		break;
	case IC_DISCO:
		lz_redondeado(L_, x + U(6), y + U(6), U(20), U(20), U(3), b);
		lz_circulo(L_, cx, (y + U(14)) * 16, C16(5), col);
		lz_circulo(L_, cx, (y + U(14)) * 16, C16(1) + 8, b);
		lz_rect(L_, x + U(9), y + U(22), U(5), g, col);
		break;
	case IC_BLUETOOTH:
		linea(x, y, t, 10, 11, 21, 21, g + 1, b);
		linea(x, y, t, 21, 21, 16, 26, g + 1, b);
		linea(x, y, t, 16, 26, 16, 6, g + 1, b);
		linea(x, y, t, 16, 6, 21, 11, g + 1, b);
		linea(x, y, t, 21, 11, 10, 21, g + 1, b);
		break;
	case IC_CAMARA:		/* la Cámara: la caja, el visor y el objetivo */
		lz_redondeado(L_, x + U(5), y + U(10), U(22), U(15), U(3), b);
		lz_rect(L_, x + U(9), y + U(7), U(7), U(4), b);
		lz_circulo(L_, cx, (y + U(17)) * 16, C16(5), col);
		lz_circulo(L_, cx, (y + U(17)) * 16, C16(3), b);
		lz_circulo(L_, (x + U(23)) * 16, (y + U(13)) * 16, C16(1), col);
		break;
	case IC_PANTALLA: {	/* Presentaciones: la pantalla en su pie, con las barras */
		lz_rect(L_, x + U(5), y + U(6), U(22), U(15), b);
		lz_rect(L_, x + U(4), y + U(5), U(24), g + 1, b);
		lz_rect(L_, x + U(9), y + U(14), U(3), U(5), col);
		lz_rect(L_, x + U(14), y + U(11), U(3), U(8), col);
		lz_rect(L_, x + U(19), y + U(9), U(3), U(10), 0xF2C14E);
		lz_rect(L_, x + U(16) - g / 2, y + U(21), g, U(4), b);
		linea(x, y, t, 16, 23, 11, 28, g, b);
		linea(x, y, t, 16, 23, 21, 28, g, b);
		break;
	}
	case IC_FOLLETO:	/* Publicaciones: la hoja con el titular, la foto y dos columnas */
		lz_rect(L_, x + U(7), y + U(4), U(18), U(24), b);
		lz_rect(L_, x + U(10), y + U(7), U(12), U(3), col);
		lz_rect(L_, x + U(10), y + U(12), U(12), U(6), 0xF2C14E);
		lz_rect(L_, x + U(10), y + U(20), U(5), g, col);
		lz_rect(L_, x + U(10), y + U(23), U(5), g, col);
		lz_rect(L_, x + U(17), y + U(20), U(5), g, col);
		lz_rect(L_, x + U(17), y + U(23), U(5), g, col);
		break;
	case IC_BASE: {		/* Datos: el cilindro de los discos (tres rodajas) */
		int k;

		for (k = 0; k < 3; k++)
			lz_redondeado(L_, x + U(7), y + U(5 + 7 * k), U(18), U(8), U(4), b);
		lz_redondeado(L_, x + U(9), y + U(6), U(14), U(3), U(1) + 1, lz_mezcla_color(0xFFFFFF, col, 90));
		for (k = 1; k < 3; k++)
			lz_rect(L_, x + U(7), y + U(5 + 7 * k), U(18), g, col);
		break;
	}
	case IC_FACTURA: {	/* Facturas: el tique con el borde de sierra y el euro */
		int p[16], k, tam = t * 40 / 100 > 7 ? t * 40 / 100 : 7;

		lz_rect(L_, x + U(8), y + U(4), U(16), U(21), b);
		for (k = 0; k < 4; k++) {	/* los dientes de abajo */
			p[0] = (x + U(8 + 4 * k)) * 16, p[1] = (y + U(25)) * 16;
			p[2] = (x + U(10 + 4 * k)) * 16, p[3] = (y + U(28)) * 16;
			p[4] = (x + U(12 + 4 * k)) * 16, p[5] = (y + U(25)) * 16;
			lz_poligono(L_, p, 3, b);
		}
		lz_rect(L_, x + U(11), y + U(8), U(10), g, col);
		lz_rect(L_, x + U(11), y + U(11), U(6), g, col);
		texto_centrado(x + U(8), U(16), y + U(24), "€", col, tam, 1);
		break;
	}
	case IC_TERMO:
		lz_redondeado(L_, x + U(13), y + U(4), U(7), U(18), U(3), b);
		lz_circulo(L_, cx, (y + U(22)) * 16, C16(6), b);
		lz_rect(L_, x + U(15), y + U(9), U(3), U(13), col);
		lz_circulo(L_, cx, (y + U(22)) * 16, C16(4), col);
		lz_rect(L_, x + U(22), y + U(7), U(4), g, b);
		lz_rect(L_, x + U(22), y + U(11), U(4), g, b);
		lz_rect(L_, x + U(22), y + U(15), U(4), g, b);
		break;
	}
}

/* los de una tinta (los botones): t puntos, en c sobre el fondo f */
static void marca(int ic, int x, int y, int t, u32 c, u32 f)
{
	int g = t / 10 > 1 ? t / 10 : 1;
	int cx = x * 16 + C16(16), cy = y * 16 + C16(16);

	switch (ic) {
	case IM_APAGAR:
		anillo(cx, cy + C16(1), C16(11), C16(3), c, f);
		lz_rect(L_, x + U(11), y + U(2), U(10), U(12), f);
		lz_rect(L_, x + U(16) - g, y + U(3), g * 2, U(13), c);
		break;
	case IM_REINICIAR: {
		int p[6];

		anillo(cx, cy, C16(11), C16(3), c, f);
		lz_rect(L_, x + U(16), y + U(2), U(12), U(10), f);
		p[0] = (x + U(15)) * 16, p[1] = (y + U(1)) * 16;
		p[2] = (x + U(24)) * 16, p[3] = (y + U(7)) * 16;
		p[4] = (x + U(15)) * 16, p[5] = (y + U(13)) * 16;
		lz_poligono(L_, p, 3, c);
		break;
	}
	case IM_SUSPENDER:
		lz_circulo(L_, cx, cy, C16(11), c);
		lz_circulo(L_, cx + C16(6), cy - C16(5), C16(9), f);
		break;
	case IM_CANDADO:
		anillo(cx, y * 16 + C16(12), C16(8), C16(3), c, f);
		lz_redondeado(L_, x + U(6), y + U(13), U(20), U(16), U(3), c);
		lz_rect(L_, x + U(15), y + U(18), U(3), U(6), f);
		break;
	case IM_SALIR: {
		int p[6];

		lz_marco_grueso(L_, x + U(4), y + U(4), U(14), U(24), g, c);
		lz_rect(L_, x + U(14), y + U(10), U(8), U(12), f);
		lz_rect(L_, x + U(11), y + U(15), U(13), g * 2, c);
		p[0] = (x + U(21)) * 16, p[1] = (y + U(9)) * 16;
		p[2] = (x + U(29)) * 16, p[3] = (y + U(16)) * 16 + g * 16;
		p[4] = (x + U(21)) * 16, p[5] = (y + U(23)) * 16;
		lz_poligono(L_, p, 3, c);
		break;
	}
	case IM_CONSOLA:
		lz_marco_grueso(L_, x + U(2), y + U(5), U(28), U(22), g, c);
		linea(x, y, t, 8, 11, 13, 16, g + 1, c);
		linea(x, y, t, 13, 16, 8, 21, g + 1, c);
		lz_rect(L_, x + U(15), y + U(20), U(8), g + 1, c);
		break;
	case IM_CARPETA:
		lz_redondeado(L_, x + U(3), y + U(6), U(11), U(6), U(2), c);
		lz_redondeado(L_, x + U(3), y + U(9), U(26), U(18), U(2), c);
		lz_rect(L_, x + U(3), y + U(12), U(26), g, f);
		break;
	case IM_ENGRANAJE:
		linea(x, y, t, 16, 3, 16, 29, g * 3, c);
		linea(x, y, t, 3, 16, 29, 16, g * 3, c);
		linea(x, y, t, 7, 7, 25, 25, g * 3, c);
		linea(x, y, t, 25, 7, 7, 25, g * 3, c);
		lz_circulo(L_, cx, cy, C16(9), c);
		lz_circulo(L_, cx, cy, C16(4), f);
		break;
	case IM_INSTALAR: {
		int p[6];

		lz_rect(L_, x + U(14), y + U(3), U(4), U(13), c);
		p[0] = (x + U(8)) * 16, p[1] = (y + U(14)) * 16;
		p[2] = (x + U(24)) * 16, p[3] = (y + U(14)) * 16;
		p[4] = (x + U(16)) * 16, p[5] = (y + U(22)) * 16;
		lz_poligono(L_, p, 3, c);
		lz_rect(L_, x + U(4), y + U(25), U(24), U(3), c);
		break;
	}
	case IM_LUPA:
		anillo(x * 16 + C16(13), y * 16 + C16(13), C16(9), C16(3), c, f);
		linea(x, y, t, 19, 19, 28, 28, g * 3, c);
		break;
	case IM_AJUSTE:
		lz_rect(L_, x + U(4), y + U(9), U(24), g + 1, c);
		lz_rect(L_, x + U(4), y + U(21), U(24), g + 1, c);
		lz_circulo(L_, x * 16 + C16(11), y * 16 + C16(9) + 8, C16(4), c);
		lz_circulo(L_, x * 16 + C16(21), y * 16 + C16(21) + 8, C16(4), c);
		break;
	case IM_AYUDA:	/* [h64-acerca-de] la «i» en su círculo */
		anillo(cx, cy, C16(12), C16(3), c, f);
		lz_circulo(L_, cx, y * 16 + C16(10), C16(2), c);
		lz_rect(L_, x + U(16) - g, y + U(14), g * 2 + 1, U(10), c);
		break;
	case IM_ARCHIVO: {
		int p[6];

		lz_rect(L_, x + U(7), y + U(3), U(18), U(26), c);
		lz_rect(L_, x + U(7) + g, y + U(3) + g, U(18) - 2 * g, U(26) - 2 * g, f);
		p[0] = (x + U(18)) * 16, p[1] = (y + U(3)) * 16;
		p[2] = (x + U(25)) * 16, p[3] = (y + U(3)) * 16;
		p[4] = (x + U(25)) * 16, p[5] = (y + U(10)) * 16;
		lz_poligono(L_, p, 3, c);
		lz_rect(L_, x + U(11), y + U(15), U(10), g, c);
		lz_rect(L_, x + U(11), y + U(20), U(10), g, c);
		break;
	}
	}
}
#undef U
#undef C16

/* ------------------------------------------------------- buscar sin tildes */
/* a minúsculas y sin tildes (para comparar): en d (UTF-8) */
static void llano(const char *s, char *d, int cabe)
{
	int n = 0;

	while (*s && n + 4 < cabe) {
		u32 c;
		int k = utf8_lee((const u8 *)s, 4, &c);

		if (k <= 0)
			k = 1, c = (u8)*s;
		s += k;
		c = sin_tilde(minuscula(c));
		n += utf8_pon(c, d + n);
	}
	d[n] = 0;
}

/* cuánto se parece (0: nada): el nombre que empieza así, más */
static int parecido(const char *pregunta, const char *nombre, const char *explica, const char *claves)
{
	char q[128], a[300];
	const char *p;

	llano(pregunta, q, sizeof q);
	if (!q[0])
		return 0;
	llano(nombre, a, sizeof a);
	if (!strncmp(a, q, strlen(q)))
		return 100;
	for (p = a; (p = strstr(p, q)); p++)
		if (p == a || p[-1] == ' ' || p[-1] == '-')
			return 80;
	if (strstr(a, q))
		return 60;
	if (claves) {
		llano(claves, a, sizeof a);
		for (p = a; (p = strstr(p, q)); p++)
			if (p == a || p[-1] == ' ')
				return 50;
	}
	if (explica) {
		llano(explica, a, sizeof a);
		if (strstr(a, q))
			return 40;
	}
	return 0;
}

/* --------------------------------------------------------- lo guardado */
static int prog_de(const char *ruta)
{
	int k;

	for (k = 0; k < NP; k++)
		if (!strcmp(PR[k].ruta, ruta))
			return k;
	return -1;
}

static int esta_fijado(int p)
{
	int k;

	for (k = 0; k < n_fij; k++)
		if (!strcmp(fij[k], PR[p].ruta))
			return k;
	return -1;
}

static void haz_carpeta(const char *r)
{
	if (mkdir(r, 0700) == 0 && S.con_uid)
		if (chown(r, S.uid, S.uid)) {
		}
}

static void guarda(void)
{
	char t[340], d[260];
	FILE *f;
	int k;

	if (!archivo[0])
		return;
	fmt(d, sizeof d, "%s/.config", S.casa);
	haz_carpeta(d);
	fmt(t, sizeof t, "%s.nuevo", archivo);
	f = fopen(t, "w");
	if (!f) {
		E.di("menú Inicio: no se puede guardar en %s", archivo);
		return;
	}
	fprintf(f, "# El menú Inicio de Hispa-64: lo fijado, lo usado y las categorías plegadas\nversion=1\n");
	for (k = 0; k < n_fij; k++)
		fprintf(f, "fijado=%s\n", fij[k]);
	for (k = 0; k < n_rec; k++)
		fprintf(f, "reciente=%s\n", rec[k]);
	for (k = 0; k < N_CAT; k++)
		if (plegadas >> k & 1)
			fprintf(f, "plegada=%s\n", CAT_CLAVE[k]);
	if (fclose(f) == 0) {
		if (S.con_uid && chown(t, S.uid, S.uid)) {
		}
		if (rename(t, archivo) == 0)
			E.di("menú Inicio: guardado en %s (%d fijados, %d recientes)", archivo, n_fij, n_rec);
	}
}

static void por_omision(void)
{
	static const char *const de_serie[] = { "/NAVEGADOR", "/EQUIPO", "/PLUMA", "/CUENTAS", "/CORREO", "/TERMINAL",
						"/CALCULADORA", "/AJUSTES", "/LECTOR", NULL };
	int k, p;

	n_fij = 0;
	for (k = 0; de_serie[k] && n_fij < 9; k++)
		if ((p = prog_de(de_serie[k])) >= 0 && hay_[p])
			copia(fij[n_fij++], de_serie[k], sizeof fij[0]);
}

static void lee(void)
{
	char l[200];
	FILE *f;
	int version = 0;

	n_fij = n_rec = 0;
	plegadas = 0;
	archivo[0] = 0;
	if (S.casa[0]) {
		struct stat st;

		if (stat(S.casa, &st) == 0 && S_ISDIR(st.st_mode))
			fmt(archivo, sizeof archivo, "%s/.config/inicio.txt", S.casa);
	}
	f = archivo[0] ? fopen(archivo, "r") : NULL;
	if (f) {
		while (fgets(l, sizeof l, f)) {
			l[strcspn(l, "\r\n")] = 0;
			if (!strncmp(l, "version=", 8))
				version = 1;
			else if (!strncmp(l, "fijado=", 7) && n_fij < MAX_FIJ && l[7] == '/')
				copia(fij[n_fij++], l + 7, sizeof fij[0]);
			else if (!strncmp(l, "reciente=", 9) && n_rec < MAX_REC && l[9] == '/')
				copia(rec[n_rec++], l + 9, sizeof rec[0]);
			else if (!strncmp(l, "plegada=", 8)) {
				int k;

				for (k = 0; k < N_CAT; k++)
					if (!strcmp(l + 8, CAT_CLAVE[k]))
						plegadas |= 1u << k;
			}
		}
		fclose(f);
	}
	if (!version)
		por_omision();
	E.di("menú Inicio: %s %s (%d fijados, %d recientes)", version ? "leído" : "lo de serie, sin", archivo[0] ? archivo : "casa", n_fij,
	     n_rec);
}

static void usado(int p)
{
	int k, j;

	for (k = 0; k < n_rec && strcmp(rec[k], PR[p].ruta); k++)
		;
	if (k == n_rec && n_rec < MAX_REC)
		n_rec++;
	if (k >= MAX_REC)
		k = MAX_REC - 1;
	for (j = k; j > 0; j--)
		copia(rec[j], rec[j - 1], sizeof rec[0]);
	copia(rec[0], PR[p].ruta, sizeof rec[0]);
}

/* ------------------------------------------------- los archivos de la casa */
static void arch_mete(const char *r)
{
	static int usado_;
	int n = (int)strlen(r) + 1;

	if (n_arch >= MAX_ARCH || usado_ + n > MAX_ARCH * 96)
		return;
	if (n_arch == 0)
		usado_ = 0;
	memcpy(arch_buf + usado_, r, (size_t)n);
	arch_ini[n_arch++] = usado_;
	usado_ += n;
}

static void arch_recorre(const char *d, int hondo)
{
	DIR *o;
	struct dirent *e;
	char r[512];

	if (hondo > 4 || arch_leidos > 4000 || n_arch >= MAX_ARCH)
		return;
	o = opendir(d);
	if (!o)
		return;
	while ((e = readdir(o)) && n_arch < MAX_ARCH && arch_leidos < 4000) {
		struct stat st;

		arch_leidos++;
		if (e->d_name[0] == '.' || strchr(e->d_name, '='))
			continue;
		fmt(r, sizeof r, "%s/%s", d, e->d_name);
		if (stat(r, &st))
			continue;
		if (S_ISDIR(st.st_mode))
			arch_recorre(r, hondo + 1);
		else if (S_ISREG(st.st_mode))
			arch_mete(r);
	}
	closedir(o);
}

static void arch_lee(void)
{
	if (arch_leidos || !S.casa[0])
		return;
	if (!arch_buf) {
		arch_buf = malloc(MAX_ARCH * 96);
		arch_ini = malloc(MAX_ARCH * sizeof(int));
		if (!arch_buf || !arch_ini)
			return;
	}
	n_arch = 0;
	arch_leidos = 1;
	arch_recorre(S.casa, 0);
	E.di("menú Inicio: %d archivos de %s, para buscar", n_arch, S.casa);
}

/* ---------------------------------------------------------------- la maqueta */
static elemento *mete(int clase, int dato, int zona, int x, int y, int an, int al)
{
	elemento *e;

	if (n_el >= MAX_EL)
		return NULL;
	e = &el[n_el++];
	e->clase = clase, e->dato = dato, e->zona = zona;
	e->x = x, e->y = y, e->an = an, e->al = al;
	return e;
}

static int corre_zona(int z)
{
	return z == Z_TODOS || z == Z_RES;
}

/* dónde se ve (con lo corrido) */
static void donde(const elemento *e, int *x, int *y)
{
	*x = e->x;
	*y = e->y - (corre_zona(e->zona) ? desp : 0);
}

static int se_ve(const elemento *e)
{
	int x, y;

	donde(e, &x, &y);
	if (!corre_zona(e->zona))
		return 1;
	return y + e->al > panel_y && y < panel_y + panel_al;
}

static const char *nombre_boton(int b)
{
	switch (b) {
	case B_CARPETA: return "Mi carpeta";
	case B_CONFIG: return "Configuración";
	case B_SISTEMA: return S.sistema == 1 ? "Instalar…" : "Actualizar…";
	case B_CONSOLA: return "Consola";
	case B_BLOQUEAR: return "Bloquear";
	case B_SESION: return "Cerrar la sesión";
	case B_SUSPENDER: return "Suspender";
	case B_REINICIAR: return "Reiniciar";
	case B_APAGAR: return "Apagar";
	case B_AYUDA: return "Ayuda";
	}
	return "";
}

static int marca_boton(int b)
{
	static const int m[] = { IM_CARPETA, IM_ENGRANAJE, IM_INSTALAR, IM_CONSOLA, IM_CANDADO, IM_SALIR, IM_SUSPENDER, IM_REINICIAR, IM_APAGAR, IM_AYUDA };

	return m[b];
}

static int boton_an(int b)
{
	return Z(14) + Z(18) + Z(8) + ancho(nombre_boton(b), K, 0) + Z(14);
}

static int pocas_palabras(void);

/* las categorías de «lista» (n, en su orden, de largo[...]) en nc columnas
 * seguidas: la columna de cada una (col_de[categoría]) */
static void reparte(const int *largo, const int *lista, int n, int nc, int *col_de)
{
	int f[4][N_CAT + 1], de[4][N_CAT + 1], c, i, j, suma;

	if (nc > n)
		nc = n > 0 ? n : 1;
	for (i = 0, suma = 0; i <= n; i++) {
		f[1][i] = suma;
		de[1][i] = 0;
		if (i < n)
			suma += largo[lista[i]];
	}
	for (c = 2; c <= nc; c++)
		for (i = 0; i <= n; i++) {
			f[c][i] = f[c - 1][i];
			de[c][i] = i;
			for (j = 0, suma = 0; j <= i; j++) {
				int s = 0, k, m;

				for (k = j; k < i; k++)
					s += largo[lista[k]];
				m = f[c - 1][j] > s ? f[c - 1][j] : s;
				if (m < f[c][i]) {
					f[c][i] = m;
					de[c][i] = j;
				}
			}
			(void)suma;
		}
	/* de atrás adelante */
	for (c = nc, i = n; c >= 1; c--) {
		j = de[c][i];
		for (; i > j; i--)
			col_de[lista[i - 1]] = c - 1;
	}
}
static void dice_lista(void);

static void maqueta(void)
{
	int pad, x, y, k, col_n, tile_an, tile_al, filas_fij, rh, ch, nc, cw, gap, total, c, top_y;
	int largo_cat[N_CAT], n_cat_prog[N_CAT];

	n_el = 0;
	pad = Z(16);
	rh = Z(36);
	ch = Z(32);
	/* el menú: abajo a la izquierda, encima de la barra */
	MW = Z(1000);
	if (MW > E.an - 16)
		MW = E.an - 16;
	MH = Z(700);
	if (MH > E.al - E.barra - 16)
		MH = E.al - E.barra - 16;
	MX = 8;
	MY = E.al - E.barra - 8 - MH;
	cab_al = Z(78);
	pie_y = MY + MH - Z(60);
	/* la cabecera: los botones de la derecha */
	x = MX + MW - pad;
	{
		int bs[3], nb = 0, i;

		bs[nb++] = B_CONFIG;
		bs[nb++] = B_CARPETA;
		if (S.sistema)
			bs[nb++] = B_SISTEMA;
		for (i = 0; i < nb; i++) {
			int w = boton_an(bs[i]);

			x -= w;
			mete(E_BOTON, bs[i], Z_CAB, x, MY + (cab_al - Z(38)) / 2, w, Z(38));
			x -= Z(8);
		}
	}
	/* buscar */
	y = MY + cab_al + Z(12);
	mete(E_BUSCA, 0, Z_BUSCA, MX + pad, y, MW - 2 * pad, Z(40));
	cuerpo_y = y + Z(40) + Z(12);
	cuerpo_al = pie_y - cuerpo_y - Z(4);
	/* abajo: Consola a la izquierda; lo demás, a la derecha */
	{
		int bs[6], nb = 0, i, bx = MX + MW - pad;

		mete(E_BOTON, B_CONSOLA, Z_PIE, MX + pad, pie_y + Z(11), boton_an(B_CONSOLA), Z(40));
		bs[nb++] = B_APAGAR;
		bs[nb++] = B_REINICIAR;
		if (S.suspender)
			bs[nb++] = B_SUSPENDER;
		if (S.cuentas) {
			bs[nb++] = B_SESION;
			bs[nb++] = B_BLOQUEAR;
		}
		for (i = 0; i < nb; i++) {
			int w = boton_an(bs[i]);

			bx -= w;
			mete(E_BOTON, bs[i], Z_PIE, bx, pie_y + Z(11), w, Z(40));
			bx -= Z(8);
		}
		/* [h64-acerca-de] «Ayuda» (Acerca de Hispa-64...), al lado de Consola
		 * si cabe; si no, arriba, con «Configuración» */
		{
			int ax = MX + pad + boton_an(B_CONSOLA) + Z(8), aw = boton_an(B_AYUDA);

			if (ax + aw + Z(8) <= bx)
				mete(E_BOTON, B_AYUDA, Z_PIE, ax, pie_y + Z(11), aw, Z(40));
			else {
				x -= aw;
				mete(E_BOTON, B_AYUDA, Z_CAB, x, MY + (cab_al - Z(38)) / 2, aw, Z(38));
				x -= Z(8);
			}
		}
	}
	if (buscado[0]) {
		/* lo buscado: todo el cuerpo, una lista (programas, ajustes, archivos) */
		int puntos[NP], orden[NP], n = 0, i, j;

		todos_x = MX + pad;
		todos_an = MW - 2 * pad;
		panel_y = cuerpo_y + Z(28);
		panel_al = cuerpo_y + cuerpo_al - panel_y;
		y = panel_y + Z(24);
		n_resultados = 0;
		for (k = 0; k < NP; k++)
			if (hay_[k] && (puntos[k] = parecido(buscado, PR[k].nombre, PR[k].explica, PR[k].claves)) > 0)
				orden[n++] = k;
		for (i = 1; i < n; i++)			/* (los que más se parecen, antes; si no, como en la tabla) */
			for (j = i; j > 0 && puntos[orden[j]] > puntos[orden[j - 1]]; j--) {
				int t = orden[j];

				orden[j] = orden[j - 1];
				orden[j - 1] = t;
			}
		for (i = 0; i < n; i++, y += Z(44))
			mete(E_PROG, orden[i], Z_RES, todos_x, y, todos_an, Z(42));
		n_resultados += n;
		if (n)
			y += Z(34);
		n = 0;
		for (k = 0; k < NA && n < 6; k++)
			if (parecido(buscado, AJ[k].nombre, AJ[k].explica, AJ[k].claves) > 0) {
				mete(E_AJUSTE, k, Z_RES, todos_x, y, todos_an, Z(42));
				y += Z(44);
				n++;
			}
		n_resultados += n;
		if (n)
			y += Z(34);
		n_res_arch = 0;
		if (pocas_palabras()) {
			char q[128], a[300];

			arch_lee();
			llano(buscado, q, sizeof q);
			for (k = 0; k < n_arch && n_res_arch < MAX_RES_ARCH; k++) {
				const char *r = arch_buf + arch_ini[k];

				llano(sin_carpeta(r), a, sizeof a);
				if (strstr(a, q)) {
					res_arch[n_res_arch] = k;
					mete(E_ARCHIVO, n_res_arch++, Z_RES, todos_x, y, todos_an, Z(42));
					y += Z(44);
				}
			}
		}
		n_resultados += n_res_arch;
		alto_contenido = y - cuerpo_y;
		return;
	}
	/* la columna de la izquierda: fijados y usados */
	col_x = MX + pad;
	col_an = Z(330);
	if (col_an > MW / 2)
		col_an = MW / 2;
	col_n = 3;
	tile_an = col_an / col_n;
	tile_al = Z(92);
	y = cuerpo_y + Z(30);
	filas_fij = 0;
	{
		int vis = 0, max_filas = (cuerpo_al - Z(30) - Z(36) - 3 * rh) / tile_al;

		for (k = 0; k < n_fij; k++) {
			int p = prog_de(fij[k]);

			if (p < 0 || !hay_[p])
				continue;
			if (vis / col_n >= max_filas)
				break;
			mete(E_PROG, p, Z_FIJ, col_x + (vis % col_n) * tile_an, y + (vis / col_n) * tile_al, tile_an - Z(4), tile_al - Z(4));
			vis++;
		}
		filas_fij = (vis + col_n - 1) / col_n;
		if (!vis)
			filas_fij = 1;		/* (el sitio de lo que dice que no hay ninguno) */
	}
	y += filas_fij * tile_al + Z(36);
	for (k = 0; k < n_rec && y + rh <= cuerpo_y + cuerpo_al; k++) {
		int p = prog_de(rec[k]);

		if (p < 0 || !hay_[p])
			continue;
		mete(E_PROG, p, Z_REC, col_x, y, col_an - Z(4), rh - Z(2));
		y += rh;
	}
	/* «Todos los programas»: las categorías, en columnas (las que quepan) */
	todos_x = col_x + col_an + pad + Z(8);
	todos_an = MX + MW - pad - todos_x;
	gap = Z(14);
	nc = todos_an >= Z(560) ? 3 : todos_an >= Z(380) ? 2 : 1;
	cw = (todos_an - (nc - 1) * gap) / nc;
	panel_y = cuerpo_y + Z(28);
	panel_al = cuerpo_y + cuerpo_al - panel_y;
	total = 0;
	for (c = 0; c < N_CAT; c++) {
		n_cat_prog[c] = 0;
		for (k = 0; k < NP; k++)
			n_cat_prog[c] += hay_[k] && PR[k].cat == c;
		largo_cat[c] = n_cat_prog[c] ? ch + (plegadas >> c & 1 ? 0 : n_cat_prog[c] * rh) + Z(6) : 0;
		total += largo_cat[c];
	}
	/* (se reparten, en su orden, para que la columna más larga sea lo más
	 * corta posible: con 7 categorías y 3 columnas, se prueba todo) */
	top_y = 0;
	{
		int cx = 0, altura = 0, lista[N_CAT], n = 0, col_de[N_CAT];

		for (c = 0; c < N_CAT; c++)
			if (largo_cat[c])
				lista[n++] = c;
		reparte(largo_cat, lista, n, nc, col_de);
		for (c = 0; c < N_CAT; c++) {
			int i;

			if (!largo_cat[c])
				continue;
			if (col_de[c] != cx) {
				cx = col_de[c];
				altura = 0;
			}
			y = panel_y + altura;
			mete(E_CAT, c, Z_TODOS, todos_x + cx * (cw + gap), y, cw, ch - Z(2));
			y += ch;
			if (!(plegadas >> c & 1))
				for (i = 0; i < NP; i++)
					if (hay_[i] && PR[i].cat == c) {
						mete(E_PROG, i, Z_TODOS, todos_x + cx * (cw + gap), y, cw, rh - Z(2));
						y += rh;
					}
			altura += largo_cat[c];
			if (altura > top_y)
				top_y = altura;
		}
	}
	alto_contenido = top_y;
}

static int pocas_palabras(void)
{
	return (int)strlen(buscado) >= 2;
}

/* ------------------------------------------------------------- pintar */
static void sombra(int x, int y, int an, int al)
{
	int k;

	for (k = 1; k <= 6; k++)
		lz_rect_a(L_, x - k + 2, y - k + 4, an + 2 * k - 4, al + 2 * k - 4, 0, 10);
}

static void pinta_elegido(int x, int y, int an, int al, int r)
{
	lz_redondeado(L_, x, y, an, al, r, P.sel);
	lz_marco_redondeado(L_, x, y, an, al, r, P.borde);
	lz_marco_redondeado(L_, x + 1, y + 1, an - 2, al - 2, r > 1 ? r - 1 : r, P.borde);
}

static void pinta_elemento(int i)
{
	elemento *e = &el[i];
	int x, y, es = i == sel, t;

	donde(e, &x, &y);
	switch (e->clase) {
	case E_PROG: {
		const programa *p = &PR[e->dato];

		if (e->zona == Z_FIJ) {
			if (es)
				pinta_elegido(x, y, e->an, e->al, Z(10));
			t = Z(40);
			icono(p->ic, p->color, x + (e->an - t) / 2, y + Z(12), t);
			texto_centrado(x + Z(4), e->an - Z(8), y + Z(12) + t + Z(22), p->nombre, P.tinta, K - 1, es);
		} else if (e->zona == Z_RES) {
			if (es)
				pinta_elegido(x, y, e->an, e->al, Z(8));
			t = Z(30);
			icono(p->ic, p->color, x + Z(8), y + (e->al - t) / 2, t);
			texto(x + Z(50), y + Z(27), p->nombre, P.tinta, K, 1);
			texto_corto(x + Z(50) + ancho(p->nombre, K, 1) + Z(12), y + Z(27), e->an - Z(70) - ancho(p->nombre, K, 1), p->explica,
				    P.gris, K - 1, 0);
			if (es)
				texto(x + e->an - Z(12) - ancho("Intro: abrir", K - 2, 0), y + Z(27), "Intro: abrir", P.gris, K - 2, 0);
		} else {
			int nx;

			if (es)
				pinta_elegido(x, y, e->an, e->al, Z(8));
			t = Z(26);
			icono(p->ic, p->color, x + Z(6), y + (e->al - t) / 2, t);
			nx = x + Z(6) + t + Z(10);
			texto_corto(nx, y + e->al / 2 + K * 36 / 100, e->an - (nx - x) - Z(6), p->nombre, P.tinta, K, es);
			if (e->zona == Z_REC) {
				int w = ancho(p->nombre, K, es) + Z(10);

				texto_corto(nx + w, y + e->al / 2 + K * 36 / 100, e->an - (nx - x) - w - Z(6), p->explica, P.gris, K - 2, 0);
			}
		}
		break;
	}
	case E_CAT: {
		int plegada = plegadas >> e->dato & 1, cx = x + Z(10), cyy = y + e->al / 2, p[6], n = 0, k;
		char t2[48];

		if (es)
			pinta_elegido(x, y, e->an, e->al, Z(6));
		/* el triángulo: ▸ plegada, ▾ abierta */
		if (plegada) {
			p[0] = (cx - Z(3)) * 16, p[1] = (cyy - Z(6)) * 16;
			p[2] = (cx + Z(5)) * 16, p[3] = cyy * 16;
			p[4] = (cx - Z(3)) * 16, p[5] = (cyy + Z(6)) * 16;
		} else {
			p[0] = (cx - Z(6)) * 16, p[1] = (cyy - Z(3)) * 16;
			p[2] = (cx + Z(6)) * 16, p[3] = (cyy - Z(3)) * 16;
			p[4] = cx * 16, p[5] = (cyy + Z(5)) * 16;
		}
		lz_poligono(L_, p, 3, P.tinta);
		for (k = 0; k < NP; k++)
			n += hay_[k] && PR[k].cat == e->dato;
		texto(x + Z(24), y + e->al / 2 + K * 36 / 100, CAT_NOMBRE[e->dato], P.tinta, K, 1);
		fmt(t2, sizeof t2, plegada ? "%d, plegada" : "%d", n);
		texto(x + Z(24) + ancho(CAT_NOMBRE[e->dato], K, 1) + Z(8), y + e->al / 2 + K * 36 / 100, t2, P.gris, K - 2, 0);
		lz_raya_h(L_, x + Z(4), y + e->al - 1, e->an - Z(8), P.raya);
		break;
	}
	case E_BOTON: {
		int cab = e->zona == Z_CAB, peligro = e->dato == B_APAGAR;
		u32 fondo = cab ? lz_mezcla_color(P.cab_b, 0xFFFFFF, es ? 70 : 28) : es ? P.sel : P.boton;
		u32 tinta = cab ? P.cab_tinta : peligro ? P.peligro : P.tinta;

		lz_redondeado(L_, x, y, e->an, e->al, Z(8), fondo);
		lz_marco_redondeado(L_, x, y, e->an, e->al, Z(8), cab ? (es ? 0xFFFFFF : lz_mezcla_color(P.cab_b, 0xFFFFFF, 110)) : es ? P.borde : P.boton_borde);
		if (es)
			lz_marco_redondeado(L_, x + 1, y + 1, e->an - 2, e->al - 2, Z(7), cab ? 0xFFFFFF : P.borde);
		marca(marca_boton(e->dato), x + Z(14), y + (e->al - Z(18)) / 2, Z(18), tinta, fondo);
		texto(x + Z(14) + Z(18) + Z(8), y + e->al / 2 + K * 36 / 100, nombre_boton(e->dato), tinta, K, es);
		break;
	}
	case E_AJUSTE:
		if (es)
			pinta_elegido(x, y, e->an, e->al, Z(8));
		lz_redondeado(L_, x + Z(8), y + (e->al - Z(30)) / 2, Z(30), Z(30), Z(7), lz_mezcla_color(P.fondo, P.tinta, 30));
		marca(IM_AJUSTE, x + Z(13), y + (e->al - Z(20)) / 2, Z(20), P.tinta, lz_mezcla_color(P.fondo, P.tinta, 30));
		texto(x + Z(50), y + Z(27), AJ[e->dato].nombre, P.tinta, K, 1);
		texto_corto(x + Z(50) + ancho(AJ[e->dato].nombre, K, 1) + Z(12), y + Z(27), e->an - Z(70) - ancho(AJ[e->dato].nombre, K, 1),
			    AJ[e->dato].explica, P.gris, K - 1, 0);
		break;
	case E_ARCHIVO: {
		const char *r = arch_buf + arch_ini[res_arch[e->dato]];
		char d[300];
		int w;

		if (es)
			pinta_elegido(x, y, e->an, e->al, Z(8));
		lz_redondeado(L_, x + Z(8), y + (e->al - Z(30)) / 2, Z(30), Z(30), Z(7), lz_mezcla_color(P.fondo, P.tinta, 30));
		marca(IM_ARCHIVO, x + Z(13), y + (e->al - Z(20)) / 2, Z(20), P.tinta, lz_mezcla_color(P.fondo, P.tinta, 30));
		texto_corto(x + Z(50), y + Z(27), e->an / 2, sin_carpeta(r), P.tinta, K, 1);
		w = ancho(sin_carpeta(r), K, 1);
		if (w > e->an / 2)
			w = e->an / 2;
		copia(d, r, sizeof d);
		if (strrchr(d, '/'))
			*strrchr(d, '/') = 0;
		{
			size_t nc = strlen(S.casa);

			if (nc && !strncmp(d, S.casa, nc) && (d[nc] == '/' || !d[nc])) {
				char e[300];

				fmt(e, sizeof e, d[nc] ? "en %s" : "en su carpeta", d + nc + (d[nc] ? 1 : 0));
				copia(d, e, sizeof d);
			}
		}
		texto_corto(x + Z(50) + w + Z(12), y + Z(27), e->an - Z(70) - w, d, P.gris, K - 1, 0);
		break;
	}
	case E_BUSCA: {
		int foco = sel < 0 || es;

		lz_redondeado(L_, x, y, e->an, e->al, e->al / 2, P.campo);
		lz_marco_redondeado(L_, x, y, e->an, e->al, e->al / 2, foco ? P.borde : P.campo_borde);
		if (foco)
			lz_marco_redondeado(L_, x + 1, y + 1, e->an - 2, e->al - 2, e->al / 2 - 1, P.borde);
		marca(IM_LUPA, x + Z(14), y + (e->al - Z(20)) / 2, Z(20), P.gris, P.campo);
		if (buscado[0]) {
			texto_corto(x + Z(44), y + e->al / 2 + K * 38 / 100, e->an - Z(60), buscado, P.tinta, K + 1, 0);
			lz_rect(L_, x + Z(44) + ancho(buscado, K + 1, 0) + 2, y + Z(9), 2, e->al - Z(18), P.tinta);
		} else {
			texto(x + Z(44), y + e->al / 2 + K * 38 / 100, "Buscar programas, ajustes y archivos", P.gris, K + 1, 0);
			if (foco)
				lz_rect(L_, x + Z(43), y + Z(9), 2, e->al - Z(18), P.tinta);
			texto(x + e->an - Z(16) - ancho("Escriba para buscar", K - 2, 0), y + e->al / 2 + K * 36 / 100, "Escriba para buscar", P.gris,
			      K - 2, 0);
		}
		break;
	}
	}
}

static void pinta_cabecera(void)
{
	int d = Z(50), ax = MX + Z(16), ay = MY + (cab_al - d) / 2;
	static const u32 avatar[] = { 0x2F6FB5, 0x2E7D32, 0x8E3A9E, 0xB3541E, 0x00796B, 0xA4313D };
	u32 h = 0, ac;
	const char *nom = S.visible[0] ? S.visible : "Hispa-64";
	char ini[8];
	u32 c;
	int k, n;

	lz_degradado(L_, MX, MY, MW, cab_al, P.cab_a, P.cab_b);
	/* (las esquinas de arriba, redondas: lo de fuera, con el fondo del menú no; se
	 * pinta el menú entero redondeado y la cabecera encima con su rectángulo) */
	for (k = 0; nom[k]; k++)
		h = h * 31 + (u8)nom[k];
	ac = avatar[h % 6];
	lz_circulo(L_, (ax + d / 2) * 16, (ay + d / 2) * 16, d * 8, 0xFFFFFF);
	lz_circulo(L_, (ax + d / 2) * 16, (ay + d / 2) * 16, d * 8 - 32, ac);
	n = utf8_lee((const u8 *)nom, 4, &c);
	if (n <= 0)
		c = 'H';
	ini[utf8_pon(mayuscula(c), ini)] = 0;
	texto_centrado(ax, d, ay + d / 2 + Z(9), ini, 0xFFFFFF, Z(24), 1);
	texto_corto(ax + d + Z(14), MY + cab_al / 2 - Z(3), MW / 2 - d, nom, P.cab_tinta, Z(19), 1);
	texto_corto(ax + d + Z(14), MY + cab_al / 2 + Z(18), MW / 2 - d, hoy_txt, P.cab_gris, K - 1, 0);
}

static void pinta_menu(void)
{
	int k, pad = Z(16);

	sombra(MX, MY, MW, MH);
	lz_redondeado(L_, MX, MY, MW, MH, Z(14), P.fondo);
	recorta(MX, MY, MW, MH);
	pinta_cabecera();
	sin_recorta();
	/* (las esquinas de arriba de la cabecera, redondas) */
	lz_marco_redondeado(L_, MX, MY, MW, MH, Z(14), lz_mezcla_color(P.fondo, P.tinta, 80));
	/* abajo, una franja algo más oscura con su raya */
	lz_rect(L_, MX + 1, pie_y, MW - 2, MY + MH - pie_y - Z(10), P.panel);
	lz_redondeado(L_, MX + 1, MY + MH - Z(20), MW - 2, Z(19), Z(13), P.panel);
	lz_raya_h(L_, MX + 1, pie_y, MW - 2, P.raya);
	if (buscado[0]) {
		char t[200];
		int antes = -1;

		if (n_resultados)
			fmt(t, sizeof t, "Lo encontrado con «%s»: %d", buscado, n_resultados);
		else
			fmt(t, sizeof t, "No hay nada con «%s». Pruebe con otra palabra.", buscado);
		texto_corto(todos_x, cuerpo_y + Z(18), todos_an, t, P.tinta, K, 1);
		if (n_resultados)
			texto(MX + MW - pad - ancho("↑ ↓ elegir · Intro abrir · Esc volver", K - 2, 0), cuerpo_y + Z(18),
			      "↑ ↓ elegir · Intro abrir · Esc volver", P.gris, K - 2, 0);
		/* el nombre de cada grupo, encima del primero */
		recorta(MX, panel_y, MW, panel_al);
		for (k = 0; k < n_el; k++)
			if (el[k].zona == Z_RES && el[k].clase != antes) {
				int x, y;

				antes = el[k].clase;
				donde(&el[k], &x, &y);
				texto(x + Z(4), y - Z(10), antes == E_PROG ? "Programas" : antes == E_AJUSTE ? "Ajustes" : "En sus archivos", P.gris, K - 1, 1);
			}
		sin_recorta();
	} else {
		/* la columna de la izquierda, en su panel */
		lz_redondeado(L_, col_x - Z(8), cuerpo_y - Z(4), col_an + Z(12), cuerpo_al + Z(4), Z(10), P.panel);
		texto(col_x, cuerpo_y + Z(20), "Fijados", P.tinta, K, 1);
		{
			int hay = 0, uy = 0, hay_rec = 0;

			for (k = 0; k < n_el; k++) {
				hay += el[k].zona == Z_FIJ;
				hay_rec += el[k].zona == Z_REC;
			}
			if (!hay)
				texto_corto(col_x, cuerpo_y + Z(56), col_an - Z(8), "Clic derecho en un programa: «Fijar en el menú».", P.gris, K - 2, 0);
			/* («Usados hace poco»: debajo de la rejilla) */
			uy = cuerpo_y + Z(30);
			for (k = 0; k < n_el; k++)
				if (el[k].zona == Z_FIJ && el[k].y + el[k].al > uy)
					uy = el[k].y + el[k].al;
			if (!hay)
				uy += Z(88);
			texto(col_x, uy + Z(26), "Usados hace poco", P.tinta, K, 1);
			if (!hay_rec)
				texto_corto(col_x, uy + Z(52), col_an - Z(8), "Aún no ha abierto nada desde aquí.", P.gris, K - 2, 0);
		}
		texto(todos_x, cuerpo_y + Z(20), "Todos los programas", P.tinta, K, 1);
		{
			const char *ay = "Clic en una categoría: plegar";
			texto(MX + MW - pad - ancho(ay, K - 2, 0), cuerpo_y + Z(20), ay, P.gris, K - 2, 0);
		}
	}
	/* lo que no se corre */
	for (k = 0; k < n_el; k++)
		if (!corre_zona(el[k].zona))
			pinta_elemento(k);
	/* lo que se corre, recortado a su panel */
	recorta(MX, panel_y, MW, panel_al);
	for (k = 0; k < n_el; k++)
		if (corre_zona(el[k].zona) && se_ve(&el[k]))
			pinta_elemento(k);
	sin_recorta();
	/* la barra de desplazamiento, si no cabe */
	if (alto_contenido > panel_al) {
		int bx = MX + MW - Z(8), al = panel_al * panel_al / alto_contenido, by = panel_y + (panel_al - al) * desp / (alto_contenido - panel_al);

		lz_redondeado(L_, bx, panel_y, Z(4), panel_al, Z(2), P.raya);
		lz_redondeado(L_, bx, by, Z(4), al, Z(2), P.gris);
	}
	/* el menú del botón derecho */
	if (ctx_abierto) {
		int i, fy = ctx_y + Z(4);

		sombra(ctx_x, ctx_y, ctx_an, ctx_n * Z(36) + Z(8));
		lz_redondeado(L_, ctx_x, ctx_y, ctx_an, ctx_n * Z(36) + Z(8), Z(8), P.boton);
		lz_marco_redondeado(L_, ctx_x, ctx_y, ctx_an, ctx_n * Z(36) + Z(8), Z(8), P.campo_borde);
		for (i = 0; i < ctx_n; i++, fy += Z(36)) {
			if (i == ctx_sel)
				pinta_elegido(ctx_x + Z(4), fy, ctx_an - Z(8), Z(34), Z(6));
			texto(ctx_x + Z(16), fy + Z(23), ctx_txt[i], P.tinta, K, i == ctx_sel);
		}
	}
}

static void pinta_pregunta(void)
{
	int k, bx, by = PY + PH - Z(60), y;
	const char *si = pre_que == IA_APAGAR ? "Apagar" : pre_que == IA_REINICIAR ? "Reiniciar" : "Aceptar";
	char t[400], *p, *q;

	lz_rect_a(L_, 0, 0, E.an, E.al, 0, 110);
	sombra(PX, PY, PW, PH);
	lz_redondeado(L_, PX, PY, PW, PH, Z(14), P.fondo);
	lz_marco_redondeado(L_, PX, PY, PW, PH, Z(14), lz_mezcla_color(P.fondo, P.tinta, 80));
	if (pre_que > 0)
		marca(pre_que == IA_APAGAR ? IM_APAGAR : IM_REINICIAR, PX + Z(24), PY + Z(22), Z(28), P.tinta, P.fondo);
	texto(PX + Z(64), PY + Z(44), pre_tit, P.tinta, Z(18), 1);
	/* el texto, en renglones */
	copia(t, pre_txt, sizeof t);
	y = PY + Z(80);
	for (p = t; *p && y < by - Z(8); y += Z(24)) {
		char r[400];
		int n = 0;

		while (*p == ' ')
			p++;
		for (q = p;; ) {
			char *s = strchr(q, ' ');
			int m = s ? (int)(s - p) : (int)strlen(p);

			memcpy(r, p, (size_t)m);
			r[m] = 0;
			if (ancho(r, K, 0) > PW - Z(88) && n)
				break;
			n = m;
			if (!s)
				break;
			q = s + 1;
		}
		memcpy(r, p, (size_t)n);
		r[n] = 0;
		texto(PX + Z(64), y, r, P.tinta, K, 0);
		p += n;
	}
	/* los botones: «Cancelar» y lo que se hace (o «Aceptar» solo) */
	bx = PX + PW - Z(24);
	for (k = 1; k >= (pre_que > 0 ? 0 : 1); k--) {
		const char *b = k ? si : "Cancelar";
		int w = ancho(b, K, 1) + Z(48) + (k && pre_que > 0 ? Z(26) : 0), es = pre_sel == k;
		u32 fondo = k ? (pre_que == IA_APAGAR ? P.peligro : P.borde) : P.boton, tinta = k ? (P.fondo == OSCURO.fondo ? 0x101418 : 0xFFFFFF) : P.tinta;

		bx -= w;
		lz_redondeado(L_, bx, by, w, Z(42), Z(8), fondo);
		lz_marco_redondeado(L_, bx, by, w, Z(42), Z(8), k ? fondo : P.boton_borde);
		if (es) {
			lz_marco_redondeado(L_, bx - Z(4), by - Z(4), w + Z(8), Z(50), Z(11), P.borde);
			lz_marco_redondeado(L_, bx - Z(3), by - Z(3), w + Z(6), Z(48), Z(10), P.borde);
		}
		if (k && pre_que > 0) {
			marca(pre_que == IA_APAGAR ? IM_APAGAR : IM_REINICIAR, bx + Z(16), by + Z(12), Z(18), tinta, fondo);
			texto(bx + Z(42), by + Z(28), b, tinta, K, 1);
		} else
			texto_centrado(bx, w, by + Z(28), b, tinta, K, es || k);
		bx -= Z(12);
	}
}

void ini_pinta(void)
{
	if (abierto)
		pinta_menu();
	if (pre_que)
		pinta_pregunta();
}

/* ----------------------------------------------------- dañar lo que cambia */
static void dana_menu(void)
{
	E.dana(MX - 8, MY - 8, MW + 16, MH + 16);
}

static void dana_el(int i)
{
	int x, y;

	if (i < 0 || i >= n_el)
		return;
	if (el[i].clase == E_BUSCA || ctx_abierto) {
		dana_menu();
		return;
	}
	donde(&el[i], &x, &y);
	if (corre_zona(el[i].zona)) {
		/* (dentro de su panel) */
		int y0 = y < panel_y ? panel_y : y, y1 = y + el[i].al > panel_y + panel_al ? panel_y + panel_al : y + el[i].al;

		if (y1 > y0)
			E.dana(x - 2, y0, el[i].an + 4, y1 - y0);
		return;
	}
	E.dana(x - 2, y - 2, el[i].an + 4, el[i].al + 4);
}

static void elige(int i, int teclado)
{
	if (i == sel)
		return;
	dana_el(sel);
	if (sel >= 0 && el[sel].clase == E_BUSCA)
		dana_menu();
	sel = i;
	con_teclado = teclado;
	if (sel < 0)
		dana_menu();
	/* que se vea (lo corrido) */
	if (teclado && sel >= 0 && corre_zona(el[sel].zona)) {
		int y = el[sel].y - desp;

		if (y < panel_y) {
			desp -= panel_y - y + Z(4);
			dana_menu();
		} else if (y + el[sel].al > panel_y + panel_al) {
			desp += y + el[sel].al - (panel_y + panel_al) + Z(4);
			dana_menu();
		}
		if (desp < 0)
			desp = 0;
	}
	dana_el(sel);
}

/* ------------------------------------------------------- lo que dice a las pruebas */
static void dice_donde(void)
{
	int k, dicho[NP];
	int z, orden_z[] = { Z_TODOS, Z_RES, Z_FIJ, Z_REC };

	memset(dicho, 0, sizeof dicho);
	for (z = 0; z < 4; z++)
		for (k = 0; k < n_el; k++) {
			elemento *e = &el[k];
			int x, y;

			if (e->clase != E_PROG || e->zona != orden_z[z] || dicho[e->dato] || !se_ve(e))
				continue;
			donde(e, &x, &y);
			if (corre_zona(e->zona) && (y < panel_y || y + e->al > panel_y + panel_al))
				continue;
			dicho[e->dato] = 1;
			E.di("menú Inicio: la opción «%s» en y=%d x=%d", PR[e->dato].ruta + 1, y + e->al / 2, x + e->an / 2);
		}
	for (k = 0; k < n_el; k++) {
		elemento *e = &el[k];
		int x, y;

		donde(e, &x, &y);
		if (e->clase == E_BOTON && e->dato != B_SISTEMA)
			E.di("menú Inicio: la opción «%s» en y=%d x=%d", nombre_boton(e->dato), y + e->al / 2, x + e->an / 2);
		else if (e->clase == E_PROG && e->zona == Z_FIJ)
			E.di("menú Inicio: el fijado «%s» en y=%d x=%d", PR[e->dato].ruta + 1, y + e->al / 2, x + e->an / 2);
		else if (e->clase == E_CAT && se_ve(e) && y >= panel_y && y + e->al <= panel_y + panel_al)
			E.di("menú Inicio: la categoría «%s» en y=%d x=%d", CAT_NOMBRE[e->dato], y + e->al / 2, x + e->an / 2);
	}
}

/* (lo fijado, lo usado y lo plegado, en una línea cada uno: lo miran las pruebas) */
static void dice_lista(void)
{
	char t[600];
	int k;

	t[0] = 0;
	for (k = 0; k < n_fij; k++)
		anade(t, " ", sizeof t), anade(t, fij[k] + 1, sizeof t);
	E.di("menú Inicio: fijados:%s", t[0] ? t : " (ninguno)");
	t[0] = 0;
	for (k = 0; k < n_rec; k++)
		anade(t, " ", sizeof t), anade(t, rec[k] + 1, sizeof t);
	E.di("menú Inicio: recientes:%s", t[0] ? t : " (ninguno)");
	t[0] = 0;
	for (k = 0; k < N_CAT; k++)
		if (plegadas >> k & 1)
			anade(t, " ", sizeof t), anade(t, CAT_CLAVE[k], sizeof t);
	E.di("menú Inicio: plegadas:%s", t[0] ? t : " (ninguna)");
}

/* ------------------------------------------------------------- abrir y cerrar */
void ini_pantalla(const ini_entorno *e)
{
	E = *e;
}

void ini_inicia(const ini_entorno *e)
{
	E = *e;
	P = CLARO;
}

static void lee_aspecto(void)
{
	char r[300], l[80];
	FILE *f;
	int letra = 0, oscuro = 0, auto_ = E.al <= 999 ? 14 : E.al <= 1299 ? 16 : E.al <= 1799 ? 20 : 26;

	if (S.casa[0]) {
		fmt(r, sizeof r, "%s/.config/oficina/ajustes.txt", S.casa);
		f = fopen(r, "r");
		if (f) {
			while (fgets(l, sizeof l, f)) {
				if (!strncmp(l, "tema=oscuro", 11))
					oscuro = 1;
				else if (!strncmp(l, "letra=", 6))
					letra = atoi(l + 6);
			}
			fclose(f);
		}
	}
	P = oscuro ? OSCURO : CLARO;
	K = letra >= 10 && letra <= 32 ? letra : auto_;
	/* (que quepa: el menú, como mucho, la pantalla) */
	if (K > (E.an - 16) * 14 / 760)
		K = (E.an - 16) * 14 / 760;
	if (K > (E.al - E.barra - 16) * 14 / 560)
		K = (E.al - E.barra - 16) * 14 / 560;
	if (K < 11)
		K = 11;
}

void ini_abre(const ini_sesion *s)
{
	static const char *const DIAS[] = { "domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado" };
	static const char *const MESES[] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre",
					     "octubre", "noviembre", "diciembre" };
	time_t t = time(NULL);
	struct tm m;
	int k;

	S = *s;
	for (k = 0; k < NP; k++) {
		/* (la ruta, sin los argumentos de detrás de «=») */
		char r[300], *e;

		copia(r, PR[k].ruta, sizeof r);
		e = strchr(r, '=');
		if (e)
			*e = 0;
		if (getenv("INICIO_PROGRAMAS")) {	/* (en Linux, para mirarlo: los de esa carpeta) */
			char q[400];

			fmt(q, sizeof q, "%s%s", getenv("INICIO_PROGRAMAS"), r);
			hay_[k] = access(q, F_OK) == 0;
		} else
			hay_[k] = access(r, F_OK) == 0;
	}
	lee_aspecto();
	lee();
	localtime_r(&t, &m);
	/* (sin nombre, arriba ya pone «Hispa-64»: aquí, solo el día) */
	fmt(hoy_txt, sizeof hoy_txt, "%s%s, %d de %s", S.visible[0] ? "Hispa-64 · " : "", DIAS[m.tm_wday], m.tm_mday, MESES[m.tm_mon]);
	buscado[0] = 0;
	desp = 0;
	sel = -1;
	con_teclado = 0;
	ctx_abierto = 0;
	pre_que = 0;
	arch_leidos = 0;
	n_arch = 0;
	abierto = 1;
	maqueta();
	E.di("menú Inicio: «%s»", S.titulo);
	for (k = 0; k < n_el; k++)
		if (el[k].clase == E_BOTON && el[k].dato == B_SISTEMA)
			E.di("menú Inicio: «%s» en x=%d y=%d", nombre_boton(B_SISTEMA), el[k].x + el[k].an / 2, el[k].y + el[k].al / 2);
	E.di("menú Inicio: la cabecera en y=%d (filas de %d) x=%d an=%d al=%d", MY, Z(36), MX, MW, cab_al);
	dice_lista();
	dice_donde();
	dana_menu();
	E.di("menú Inicio abierto (letra %d, %s)", K, P.fondo == OSCURO.fondo ? "oscuro" : "claro");
}

void ini_cierra(void)
{
	if (abierto)
		dana_menu();
	abierto = 0;
	ctx_abierto = 0;
}

int ini_abierto(void)
{
	return abierto || pre_que;
}

int ini_menu_abierto(void)
{
	return abierto;
}

int ini_dentro(int x, int y)
{
	if (pre_que)
		return 1;
	return abierto && x >= MX && x < MX + MW && y >= MY && y < MY + MH;
}

/* ----------------------------------------------------------- lo que se pregunta */
static void pregunta(int que)
{
	pre_que = que;
	pre_sel = 1;
	if (que == IA_APAGAR || que == IA_REINICIAR) {
		copia(pre_tit, que == IA_APAGAR ? "¿Apagar el equipo?" : "¿Reiniciar el equipo?", sizeof pre_tit);
		if (S.ventanas > 0)
			fmt(pre_txt, sizeof pre_txt,
			    "Hay %d %s abiertas: se cerrarán. Si alguna tiene cambios sin guardar, preguntará antes y no se %s hasta que conteste.",
			    S.ventanas, S.ventanas == 1 ? "ventana" : "ventanas", que == IA_APAGAR ? "apagará" : "reiniciará");
		else
			fmt(pre_txt, sizeof pre_txt, "No hay ninguna ventana abierta. Lo que haya en los discos queda guardado.");
	}
	PW = Z(520);
	if (PW > E.an - 32)
		PW = E.an - 32;
	PH = Z(230);
	PX = (E.an - PW) / 2;
	PY = (E.al - PH) / 2;
	E.dana(0, 0, E.an, E.al);
	E.di("menú Inicio: pregunta «%s» (%d ventanas abiertas)", pre_tit, S.ventanas);
	{
		int k, bx = PX + PW - Z(24), by = PY + PH - Z(60);

		for (k = 1; k >= (pre_que > 0 ? 0 : 1); k--) {
			const char *b = k ? (pre_que == IA_APAGAR ? "Apagar" : pre_que == IA_REINICIAR ? "Reiniciar" : "Aceptar") : "Cancelar";
			int w = ancho(b, K, 1) + Z(48) + (k && pre_que > 0 ? Z(26) : 0);

			bx -= w;
			E.di("menú Inicio: en la pregunta, «%s» en y=%d x=%d", b, by + Z(21), bx + w / 2);
			bx -= Z(12);
		}
	}
}

void ini_aviso(const char *titulo, const char *t)
{
	copia(pre_tit, titulo, sizeof pre_tit);
	copia(pre_txt, t, sizeof pre_txt);
	pregunta(-1);
}

static int pre_boton(int x, int y)
{
	int k, bx = PX + PW - Z(24), by = PY + PH - Z(60);

	for (k = 1; k >= (pre_que > 0 ? 0 : 1); k--) {
		const char *b = k ? (pre_que == IA_APAGAR ? "Apagar" : pre_que == IA_REINICIAR ? "Reiniciar" : "Aceptar") : "Cancelar";
		int w = ancho(b, K, 1) + Z(48) + (k && pre_que > 0 ? Z(26) : 0);

		bx -= w;
		if (x >= bx && x < bx + w && y >= by && y < by + Z(42))
			return k;
		bx -= Z(12);
	}
	return -1;
}

static int pre_responde(int k, ini_accion *a)
{
	int q = pre_que;

	pre_que = 0;
	E.dana(0, 0, E.an, E.al);
	if (k == 1 && q > 0) {
		a->que = q;
		E.di("menú Inicio: «%s»: sí", pre_tit);
	} else
		E.di("menú Inicio: «%s»: %s", pre_tit, q > 0 ? "no" : "visto");
	return 1;
}

/* ----------------------------------------------------------------- hacer */
static void abre_ctx(int i, int x, int y)
{
	int p = el[i].dato, w, k, f = esta_fijado(p);

	ctx_prog = p;
	ctx_n = 0;
	ctx_txt[ctx_n] = "Abrir", ctx_cod[ctx_n++] = X_ABRIR;
	if (f >= 0) {
		ctx_txt[ctx_n] = "Quitar del menú", ctx_cod[ctx_n++] = X_QUITAR;
		if (f > 0)
			ctx_txt[ctx_n] = "Mover antes", ctx_cod[ctx_n++] = X_ANTES;
		if (f < n_fij - 1)
			ctx_txt[ctx_n] = "Mover después", ctx_cod[ctx_n++] = X_DESPUES;
	} else
		ctx_txt[ctx_n] = "Fijar en el menú", ctx_cod[ctx_n++] = X_FIJAR;
	ctx_an = 0;
	for (k = 0; k < ctx_n; k++) {
		w = ancho(ctx_txt[k], K, 1) + Z(32);
		if (w > ctx_an)
			ctx_an = w;
	}
	ctx_x = x;
	ctx_y = y;
	if (ctx_x + ctx_an > MX + MW - 4)
		ctx_x = MX + MW - 4 - ctx_an;
	if (ctx_y + ctx_n * Z(36) + Z(8) > MY + MH - 4)
		ctx_y = MY + MH - 4 - ctx_n * Z(36) - Z(8);
	ctx_sel = con_teclado ? 0 : -1;
	ctx_abierto = 1;
	dana_menu();
	E.di("menú Inicio: el menú de «%s» (%s)", PR[p].nombre, f >= 0 ? "fijado" : "sin fijar");
	for (k = 0; k < ctx_n; k++)
		E.di("menú Inicio: «%s» en y=%d x=%d", ctx_txt[k], ctx_y + Z(4) + k * Z(36) + Z(17), ctx_x + ctx_an / 2);
}

/* [h64-acerca-de] «Ayuda»: su menú, encima del botón (como el de la
 * derecha: con el ratón, las flechas e Intro) */
static void abre_ayuda(int i)
{
	int w, k;

	ctx_prog = -1;
	ctx_n = 0;
	ctx_txt[ctx_n] = "Acerca de Hispa-64", ctx_cod[ctx_n++] = X_ACERCA;
	ctx_txt[ctx_n] = "Acerca de este equipo (Ajustes)", ctx_cod[ctx_n++] = X_EQUIPO;
	ctx_an = 0;
	for (k = 0; k < ctx_n; k++) {
		w = ancho(ctx_txt[k], K, 1) + Z(32);
		if (w > ctx_an)
			ctx_an = w;
	}
	ctx_x = el[i].x;
	if (el[i].zona == Z_PIE)
		ctx_y = el[i].y - ctx_n * Z(36) - Z(8) - Z(4);
	else
		ctx_y = el[i].y + el[i].al + Z(4);
	if (ctx_x + ctx_an > MX + MW - 4)
		ctx_x = MX + MW - 4 - ctx_an;
	if (ctx_y < MY + 4)
		ctx_y = MY + 4;
	ctx_sel = con_teclado ? 0 : -1;
	ctx_abierto = 1;
	dana_menu();
	E.di("menú Inicio: el menú de «Ayuda»");
	for (k = 0; k < ctx_n; k++)
		E.di("menú Inicio: «%s» en y=%d x=%d", ctx_txt[k], ctx_y + Z(4) + k * Z(36) + Z(17), ctx_x + ctx_an / 2);
}

static void relee_maqueta(void)
{
	int antes = sel >= 0 ? el[sel].clase : -1, dato = sel >= 0 ? el[sel].dato : 0, zona = sel >= 0 ? el[sel].zona : 0, k;

	maqueta();
	sel = -1;
	if (antes >= 0)
		for (k = 0; k < n_el; k++)
			if (el[k].clase == antes && el[k].dato == dato && el[k].zona == zona)
				sel = k;
	if (desp > alto_contenido - panel_al)
		desp = alto_contenido - panel_al;
	if (desp < 0)
		desp = 0;
	dana_menu();
}

static void ctx_hace(int k, ini_accion *a)
{
	int p = ctx_prog, f, j;
	char t[64];

	ctx_abierto = 0;
	dana_menu();
	if (k < 0 || k >= ctx_n)
		return;
	/* [h64-acerca-de] los de «Ayuda» (sin programa) */
	if (ctx_cod[k] == X_ACERCA || ctx_cod[k] == X_EQUIPO) {
		a->que = IA_LANZA;
		copia(a->ruta, ctx_cod[k] == X_ACERCA ? "/ACERCA" : "/AJUSTES=acerca", sizeof a->ruta);
		E.di("menú Inicio: «%s»", ctx_txt[k]);
		ini_cierra();
		return;
	}
	if (p < 0)
		return;
	f = esta_fijado(p);
	switch (ctx_cod[k]) {
	case X_ABRIR:
		a->que = IA_LANZA;
		copia(a->ruta, PR[p].ruta, sizeof a->ruta);
		usado(p);
		guarda();
		ini_cierra();
		return;
	case X_FIJAR:
		if (n_fij >= MAX_FIJ) {
			E.di("menú Inicio: ya hay %d fijados", n_fij);
			return;
		}
		copia(fij[n_fij++], PR[p].ruta, sizeof fij[0]);
		E.di("menú Inicio: fijado «%s»", PR[p].ruta + 1);
		break;
	case X_QUITAR:
		for (j = f; j < n_fij - 1; j++)
			copia(fij[j], fij[j + 1], sizeof fij[0]);
		n_fij--;
		E.di("menú Inicio: quitado «%s»", PR[p].ruta + 1);
		break;
	case X_ANTES:
	case X_DESPUES:
		j = ctx_cod[k] == X_ANTES ? f - 1 : f + 1;
		copia(t, fij[j], sizeof t);
		copia(fij[j], fij[f], sizeof fij[0]);
		copia(fij[f], t, sizeof fij[0]);
		E.di("menú Inicio: «%s», ahora el %d.º de los fijados", PR[p].ruta + 1, j + 1);
		break;
	}
	guarda();
	relee_maqueta();
	dice_lista();
	dice_donde();
}

static void hace(int i, ini_accion *a)
{
	elemento *e;

	if (i < 0 || i >= n_el)
		return;
	e = &el[i];
	switch (e->clase) {
	case E_PROG:
		a->que = IA_LANZA;
		copia(a->ruta, PR[e->dato].ruta, sizeof a->ruta);
		usado(e->dato);
		guarda();
		ini_cierra();
		break;
	case E_AJUSTE:
		a->que = IA_LANZA;
		copia(a->ruta, AJ[e->dato].ruta, sizeof a->ruta);
		ini_cierra();
		break;
	case E_ARCHIVO:
		a->que = IA_LANZA;
		fmt(a->ruta, sizeof a->ruta, "/EQUIPO=/ABRIR=%s", arch_buf + arch_ini[res_arch[e->dato]]);
		ini_cierra();
		break;
	case E_CAT:
		plegadas ^= 1u << e->dato;
		E.di("menú Inicio: «%s», %s", CAT_NOMBRE[e->dato], plegadas >> e->dato & 1 ? "plegada" : "desplegada");
		guarda();
		relee_maqueta();
		dice_lista();
		dice_donde();
		break;
	case E_BUSCA:
		elige(-1, 0);
		break;
	case E_BOTON:
		switch (e->dato) {
		case B_CARPETA:
			a->que = IA_LANZA;
			copia(a->ruta, "/EQUIPO", sizeof a->ruta);
			break;
		case B_CONFIG:
			a->que = IA_LANZA;
			copia(a->ruta, "/AJUSTES", sizeof a->ruta);
			break;
		case B_SISTEMA: a->que = IA_SISTEMA; break;
		case B_CONSOLA: a->que = IA_CONSOLA; break;
		case B_AYUDA:	/* [h64-acerca-de] su menú (el menú Inicio sigue abierto) */
			abre_ayuda(i);
			return;
		case B_BLOQUEAR: a->que = IA_BLOQUEAR; break;
		case B_SESION: a->que = IA_SESION; break;
		case B_SUSPENDER: a->que = IA_SUSPENDER; break;
		case B_APAGAR:
		case B_REINICIAR:
			ini_cierra();
			pregunta(e->dato == B_APAGAR ? IA_APAGAR : IA_REINICIAR);
			return;
		}
		ini_cierra();
		break;
	}
}

static int el_en(int x, int y)
{
	int k;

	for (k = 0; k < n_el; k++) {
		int ex, ey;

		donde(&el[k], &ex, &ey);
		if (corre_zona(el[k].zona) && (y < panel_y || y >= panel_y + panel_al))
			continue;
		if (x >= ex && x < ex + el[k].an && y >= ey && y < ey + el[k].al)
			return k;
	}
	return -1;
}

void ini_mueve(int x, int y)
{
	if (pre_que) {
		int b = pre_boton(x, y);

		if (b >= 0 && b != pre_sel) {
			pre_sel = b;
			E.dana(PX - 8, PY - 8, PW + 16, PH + 16);
		}
		return;
	}
	if (!abierto)
		return;
	if (ctx_abierto) {
		int s = -1;

		if (x >= ctx_x && x < ctx_x + ctx_an && y >= ctx_y + Z(4) && y < ctx_y + Z(4) + ctx_n * Z(36))
			s = (y - ctx_y - Z(4)) / Z(36);
		if (s != ctx_sel) {
			ctx_sel = s;
			dana_menu();
		}
		return;
	}
	{
		int i = el_en(x, y);

		if (i >= 0 && el[i].clase == E_BUSCA)
			i = -2;
		if (i >= 0)
			elige(i, 0);
		else if (!con_teclado && sel >= 0)
			elige(-1, 0);
	}
}

int ini_pulsa(int x, int y, int boton, ini_accion *a)
{
	int i;

	a->que = IA_NADA;
	if (pre_que) {
		int b = pre_boton(x, y);

		if (b >= 0)
			pre_responde(b, a);
		return 1;			/* (lo de fuera, nada: espera la respuesta) */
	}
	if (!abierto)
		return 0;
	if (ctx_abierto) {
		if (x >= ctx_x && x < ctx_x + ctx_an && y >= ctx_y && y < ctx_y + ctx_n * Z(36) + Z(8)) {
			int k = (y - ctx_y - Z(4)) / Z(36);

			if (y >= ctx_y + Z(4) && k < ctx_n)
				ctx_hace(k, a);
			return 1;
		}
		ctx_abierto = 0;
		dana_menu();
		if (ini_dentro(x, y))
			return 1;
	}
	if (!ini_dentro(x, y)) {
		ini_cierra();
		return 0;
	}
	i = el_en(x, y);
	if (i < 0)
		return 1;
	if (boton == 2) {
		if (el[i].clase == E_PROG) {
			elige(i, 0);
			abre_ctx(i, x, y);
		}
		return 1;
	}
	hace(i, a);
	return 1;
}

int ini_rueda(int x, int y, int pasos)
{
	int antes = desp;

	if (!abierto || ctx_abierto || pre_que)
		return abierto || pre_que;
	if (alto_contenido <= panel_al)
		return 1;
	desp -= pasos * Z(36) * 2;
	if (desp > alto_contenido - panel_al + Z(8))
		desp = alto_contenido - panel_al + Z(8);
	if (desp < 0)
		desp = 0;
	if (desp != antes)
		dana_menu();
	(void)x, (void)y;
	return 1;
}

/* --------------------------------------------------------------- el teclado */
/* el de al lado en esa dirección (dx, dy: -1, 0, 1) */
static int vecino(int de, int dx, int dy)
{
	int k, mejor = -1;
	long mp = 0;
	int ax, ay, cx, cy;

	if (de < 0)
		return -1;
	donde(&el[de], &ax, &ay);
	cx = ax + el[de].an / 2;
	cy = ay + el[de].al / 2;
	for (k = 0; k < n_el; k++) {
		int bx, by, ex, ey;
		long dir, per, p;

		if (k == de || el[k].clase == E_BUSCA)
			continue;
		donde(&el[k], &bx, &by);
		ex = bx + el[k].an / 2;
		ey = by + el[k].al / 2;
		dir = dx ? (long)(ex - cx) * dx : (long)(ey - cy) * dy;
		per = dx ? labs(ey - cy) : labs(ex - cx);
		/* (lo que está en esa dirección; si se solapa en lo otro, mucho mejor) */
		if (dir <= 0)
			continue;
		if (dx && (by + el[k].al <= ay || by >= ay + el[de].al))
			per += 2000;
		if (dy && (bx + el[k].an <= ax || bx >= ax + el[de].an))
			per += 2000;
		p = dir + per * 3;
		if (mejor < 0 || p < mp) {
			mejor = k;
			mp = p;
		}
	}
	return mejor;
}

static int primero_de(int z, int ultimo)
{
	int k, r = -1;

	for (k = 0; k < n_el; k++)
		if (el[k].zona == z) {
			r = k;
			if (!ultimo)
				break;
		}
	return r;
}

static void zona_siguiente(int paso)
{
	static const int menu_z[] = { Z_BUSCA, Z_CAB, Z_FIJ, Z_REC, Z_TODOS, Z_PIE };
	static const int busca_z[] = { Z_BUSCA, Z_RES, Z_PIE };
	const int *zs = buscado[0] ? busca_z : menu_z;
	int nz = buscado[0] ? 3 : 6, z = sel < 0 ? Z_BUSCA : el[sel].zona, i, k;

	for (i = 0; i < nz && zs[i] != z; i++)
		;
	for (k = 0; k < nz; k++) {
		i = (i + paso + nz) % nz;
		if (zs[i] == Z_BUSCA) {
			elige(-1, 1);
			return;
		}
		if (primero_de(zs[i], 0) >= 0) {
			elige(primero_de(zs[i], 0), 1);
			return;
		}
	}
}

int ini_tecla(u32 t, int mods, ini_accion *a)
{
	a->que = IA_NADA;
	if (pre_que) {
		if (pre_que > 0 && (t == SO_T_IZQUIERDA || t == SO_T_DERECHA)) {
			pre_sel = !pre_sel;
			E.dana(PX - 8, PY - 8, PW + 16, PH + 16);
		}
		return 1;
	}
	if (!abierto)
		return 0;
	if (ctx_abierto) {
		if (t == SO_T_ARRIBA || t == SO_T_ABAJO) {
			ctx_sel = ctx_sel < 0 ? 0 : (ctx_sel + (t == SO_T_ABAJO ? 1 : ctx_n - 1)) % ctx_n;
			dana_menu();
		}
		return 1;
	}
	if ((t == SO_T_F10 && (mods & SO_CON_MAYUS)) || t == 0xFFFFFFFFu) {
		if (sel >= 0 && el[sel].clase == E_PROG) {
			int x, y;

			donde(&el[sel], &x, &y);
			con_teclado = 1;
			abre_ctx(sel, x + el[sel].an / 2, y + el[sel].al / 2);
		}
		return 1;
	}
	switch (t) {
	case SO_T_ARRIBA:
	case SO_T_ABAJO:
	case SO_T_IZQUIERDA:
	case SO_T_DERECHA: {
		int dx = t == SO_T_IZQUIERDA ? -1 : t == SO_T_DERECHA ? 1 : 0, dy = t == SO_T_ARRIBA ? -1 : t == SO_T_ABAJO ? 1 : 0, v;

		if (sel < 0) {
			/* desde buscar: abajo, lo primero (lo buscado, o los fijados) */
			if (dy > 0) {
				v = primero_de(buscado[0] ? Z_RES : Z_FIJ, 0);
				if (v < 0)
					v = primero_de(buscado[0] ? Z_PIE : Z_TODOS, 0);
				elige(v, 1);
			}
			return 1;
		}
		v = vecino(sel, dx, dy);
		if (v < 0 && dy < 0 && el[sel].zona != Z_CAB)
			elige(-1, 1);		/* (arriba del todo: buscar) */
		else if (v >= 0)
			elige(v, 1);
		return 1;
	}
	case SO_T_INICIO:
	case SO_T_FIN:
		if (sel >= 0)
			elige(primero_de(el[sel].zona, t == SO_T_FIN), 1);
		return 1;
	case SO_T_RE_PAG:
	case SO_T_AV_PAG:
		ini_rueda(0, 0, t == SO_T_RE_PAG ? 3 : -3);
		return 1;
	}
	return 1;
}

int ini_letra(u32 u, int mods, ini_accion *a)
{
	a->que = IA_NADA;
	if (pre_que) {
		if (u == 27)
			pre_responde(0, a);
		else if (u == 13)
			pre_responde(pre_que > 0 ? pre_sel : 1, a);
		else if (u == 9 && pre_que > 0) {
			pre_sel = !pre_sel;
			E.dana(PX - 8, PY - 8, PW + 16, PH + 16);
		}
		return 1;
	}
	if (!abierto)
		return 0;
	if (ctx_abierto) {
		if (u == 27) {
			ctx_abierto = 0;
			dana_menu();
		} else if (u == 13)
			ctx_hace(ctx_sel, a);
		return 1;
	}
	if (u == 27) {
		if (buscado[0]) {
			buscado[0] = 0;
			desp = 0;
			sel = -1;
			relee_maqueta();
			E.di("menú Inicio: sin buscar");
			dice_donde();
		} else {
			ini_cierra();
			E.di("menú Inicio cerrado (Esc)");
		}
		return 1;
	}
	if (u == 13) {
		if (sel >= 0)
			hace(sel, a);
		else if (buscado[0] && n_resultados)
			hace(primero_de(Z_RES, 0), a);
		return 1;
	}
	if (u == 9) {
		zona_siguiente(mods & SO_CON_MAYUS ? -1 : 1);
		return 1;
	}
	if (u == 8 || u == 127) {
		int n = (int)strlen(buscado);

		if (!n)
			return 1;
		while (n > 0 && (buscado[n - 1] & 0xC0) == 0x80)
			n--;
		if (n > 0)
			n--;
		buscado[n] = 0;
	} else if (u >= 32 && !(mods & SO_CON_CONTROL)) {
		int n = (int)strlen(buscado);

		if (n + 5 >= (int)sizeof buscado)
			return 1;
		n += utf8_pon(u, buscado + n);
		buscado[n] = 0;
	} else
		return 1;
	/* lo buscado ha cambiado: otra vez, y elegido el primero (Intro lo abre) */
	desp = 0;
	sel = -1;
	maqueta();
	if (buscado[0] && n_resultados)
		sel = primero_de(Z_RES, 0), con_teclado = 1;
	dana_menu();
	if (buscado[0]) {
		int k = primero_de(Z_RES, 0);
		const char *pri = "";

		if (k >= 0)
			pri = el[k].clase == E_PROG ? PR[el[k].dato].ruta + 1 : el[k].clase == E_AJUSTE ? AJ[el[k].dato].ruta + 1 : "un archivo";
		E.di("menú Inicio: buscar «%s»: %d resultados (el primero «%s»)", buscado, n_resultados, pri);
	} else
		E.di("menú Inicio: sin buscar");
	dice_donde();
	return 1;
}
