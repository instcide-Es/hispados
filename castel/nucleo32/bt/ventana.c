/* ventana.c - (BLUETOOTH) la ventana del Bluetooth («BT /VENTANA»: el
 * Panel de control > Bluetooth) y la orden BT de la Consola. Las dos le
 * piden las cosas al servicio, BT.BIN (la llamada 246; si no está, el
 * núcleo lo pone en marcha).
 *
 * La ventana: arriba, cómo está (en texto: «Encendido», «Apagado», «Sin
 * adaptador»..., nunca solo con un color), con el adaptador; «Encender» o
 * «Apagar» y «Buscar aparatos»; la lista (los emparejados primero, cada uno
 * con lo que es y cómo está: «emparejado, conectado»; el elegido, con un
 * borde y una flecha); «Emparejar», «Conectar», «Olvidar» y «Cerrar». Al
 * emparejar, el código en grande: «Escriba este código en el teclado y
 * pulse Intro», o «¿Sale este número en el otro aparato?» con «Sí» y «No».
 * Con el teclado: las flechas, Intro (emparejar o conectar), Supr
 * (olvidar), B (buscar) y Esc.
 *
 * La orden: BT (cómo está y la lista), BT /BUSCAR, BT /EMPAREJAR n,
 * BT /CONECTAR n, BT /OLVIDAR n, BT /ENCENDER, BT /APAGAR, BT /VENTANA
 * (n: el número de la lista, o la dirección entera).
 *
 * (Bluetooth-4) «BT /MANDO»: la ventana «Probar mandos» (Configuración >
 * Mandos de juego, y el botón «Probar mando» de la del Bluetooth): cada
 * mando que tiene el núcleo (USB o Bluetooth: la 250, 5), en vivo: sus
 * botones numerados, que al pulsarlos se rellenan (no solo cambian de
 * color: Carlos es daltónico) y se dicen con su número; las dos palancas,
 * una cruz con su punto; la cruceta, con sus 8 direcciones y en texto; los
 * gatillos, como barras; su nombre y de dónde viene.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../hispac/hispa.h"
#include "bt.h"

#define EV_RATON_SUBE 3
#define TINTA 0x14294A
#define SUAVE 0x5A7396
#define BLANCO 0xFFFFFF
#define AZUL1 0x5AA6F4
#define AZUL2 0x2468C8
#define VERDE 0x1C7A30
#define ROJO 0xB42318

static struct bt_estado e;
static int hay_servicio, ocupado;

/* ---- hablar con el servicio ---- */
static u32 pide(u32 op, u32 a, const u8 *dir)
{
	struct bt_pedido p;
	u32 r = 0, n;

	memset(&p, 0, sizeof p);
	p.largo = sizeof p;
	p.op = op, p.a = a;
	if (dir)
		memcpy(p.dir, dir, 6);
	n = sc(SC_BT_PEDIR, (u32)&p, (u32)&r, 4);
	if (ES_ERROR(n))
		return 0xFFFFFFFF;
	return r;
}

static int lee(void)
{
	struct bt_pedido p;
	u32 n;

	memset(&p, 0, sizeof p);
	p.largo = sizeof p;
	p.op = BO_ESTADO;
	n = sc(SC_BT_PEDIR, (u32)&p, (u32)&e, sizeof e);
	hay_servicio = !ES_ERROR(n) && n == sizeof e;
	ocupado = n == 0xFFFFFFF6u;
	if (!hay_servicio) {
		memset(&e, 0, sizeof e);
		e.estado = BTE_NADA;
		if (ocupado)
			formatear(e.aviso, sizeof e.aviso, "Poniendo en marcha el adaptador (con el firmware de Intel, hasta dos minutos)...");
	}
	return hay_servicio;
}

static const char *estado_texto(void)
{
	switch (e.estado) {
	case BTE_ENCENDIDO: return "Encendido";
	case BTE_APAGADO: return "Apagado";
	case BTE_SIN_ADAPTADOR: return "Sin adaptador Bluetooth";
	case BTE_FALLO: return "No se ha podido poner en marcha";
	}
	return ocupado ? "Ocupado: poniendo en marcha el adaptador" : "El servicio Bluetooth no está en marcha";
}

static const char *que_es(struct bt_fila *f)
{
	u32 mayor = (f->clase >> 8) & 0x1F, menor = (f->clase >> 2) & 0x3F;

	if (f->hid == 3 || (mayor == 5 && (menor >> 4) == 3))
		return "teclado y ratón";
	if (f->hid == HID_TECLADO || (mayor == 5 && (menor >> 4) == 1) || f->aspecto == 0x03C1)
		return "teclado";
	if (f->hid == HID_RATON || (mayor == 5 && (menor >> 4) == 2) || f->aspecto == 0x03C2)
		return "ratón";
	switch (mayor) {
	case 1: return "ordenador";
	case 2: return "teléfono";
	case 4: return "sonido";
	case 5: return "aparato de entrada";
	}
	return f->banderas & BL_LE ? "aparato BLE" : "aparato";
}

static void como_esta(struct bt_fila *f, char *t, int cabe)
{
	int k = 0;

	/* (BLE) los de bajo consumo, igual, con «BLE» delante */
	if (f->banderas & BL_LE && !f->clase)
		k = formatear(t, cabe, "BLE%s, ", f->banderas & BL_HID_LE ? " (HID)" : "");
	t += k, cabe -= k, k = 0;
	if (f->banderas & BL_CONECTADO)
		k = formatear(t, cabe, "emparejado, conectado");
	else if (f->banderas & BL_CONECTANDO)
		k = formatear(t, cabe, "%s, conectando...", f->banderas & BL_EMPAREJADO ? "emparejado" : "sin emparejar");
	else if (f->banderas & BL_EMPAREJADO)
		k = formatear(t, cabe, "emparejado, sin conectar");
	else
		k = formatear(t, cabe, "sin emparejar");
	if (f->banderas & BL_VISTO && k < cabe - 24)
		formatear(t + k, cabe - k, "; visto ahora (%d dBm)", f->rssi);
}

static const char *nombre_fila(struct bt_fila *f)
{
	static char t[64];

	if (f->nombre[0])
		return f->nombre;
	formatear(t, sizeof t, "(sin nombre: %s)", bt_dir_texto(f->dir));
	return t;
}

/* ============================================================= la orden */
static int numero(const char *a, u8 *dir)
{
	int n = 0, i, k = 0;

	while (*a == ' ')
		a++;
	if (strlen(a) >= 17 && a[2] == ':') {
		for (i = 0; i < 6; i++) {
			u8 b[1];
			if (!h_de_hex(a + 3 * i, b, 1))
				return -1;
			dir[5 - i] = b[0];
		}
		return 0;
	}
	while (*a >= '0' && *a <= '9')
		n = n * 10 + *a++ - '0', k++;
	if (!k || n < 1 || n > (int)e.n)
		return -1;
	memcpy(dir, e.fila[n - 1].dir, 6);
	return 0;
}

static void lista(void)
{
	u32 i;
	char t[100];

	h_escribef("Bluetooth: %s", estado_texto());
	if (e.adaptador[0])
		h_escribef(" (%s, %s)", e.adaptador, bt_dir_texto(e.dir));
	h_escribe(e.buscando ? "; buscando...\n" : ".\n");
	if (e.aviso[0])
		h_escribef("  %s\n", e.aviso);
	for (i = 0; i < e.n; i++) {
		como_esta(&e.fila[i], t, sizeof t);
		h_escribef("%2u. %s (%s), %s: %s\n", i + 1, nombre_fila(&e.fila[i]), que_es(&e.fila[i]), bt_dir_texto(e.fila[i].dir), t);
	}
	if (!e.n)
		h_escribe("  (ningún aparato: BT /BUSCAR)\n");
}

static void mensaje_codigo(void)
{
	switch (e.em) {
	case EM_TECLEAR:
		h_escribef("Escriba %06u en el teclado «%s» y pulse Intro (llevan %u de 6).\n", e.codigo, e.em_nombre, e.tecleados);
		break;
	case EM_PIN:
		h_escribef("Escriba %u en el teclado «%s» y pulse Intro.\n", e.codigo, e.em_nombre);
		break;
	case EM_COMPARAR:
		h_escribef("¿Sale %06u en «%s»? (S/N) ", e.codigo, e.em_nombre);
		break;
	}
}

static int empareja_texto(const u8 *dir)
{
	u32 r = pide(BO_EMPAREJAR, 0, dir), t0 = h_tics(), em = 0xFFFF, tec = 0xFFFF;

	if (r == 1) {
		h_escribe("Para emparejar hace falta ser administrador.\n");
		return 1;
	}
	if (r) {
		lee();
		h_escribef("No se puede emparejar%s%s\n", e.aviso[0] ? ": " : ".", e.aviso);
		return 1;
	}
	h_escribe("Emparejando (ponga el aparato en modo de emparejar)...\n");
	while (h_tics() - t0 < 90 * h_hz) {
		lee();
		if (e.em != em || e.tecleados != tec) {
			em = e.em, tec = e.tecleados;
			if (em == EM_COMPARAR) {
				u32 k;
				mensaje_codigo();
				k = h_tecla(1);
				while (!k && e.em == EM_COMPARAR && h_tics() - t0 < 90 * h_hz) {
					h_dormir(5);
					k = h_tecla(0) ;
				}
				h_escribe(k == 's' || k == 'S' ? "S\n" : "N\n");
				pide(BO_RESPONDER, k == 's' || k == 'S', 0);
				continue;
			}
			mensaje_codigo();
			if (em == EM_BIEN || em == EM_MAL || em == EM_NADA) {
				h_escribef("%s\n", e.aviso);
				return em == EM_BIEN ? 0 : 1;
			}
		}
		if (sc(SC_HUBO_CORTE, 0, 0, 0) == 1) {
			pide(BO_CANCELAR, 0, 0);
			h_escribe("Cancelado.\n");
			return 1;
		}
		h_dormir(10);
	}
	pide(BO_CANCELAR, 0, 0);
	h_escribe("Se ha pasado el tiempo.\n");
	return 1;
}

int ventana(void);
int ventana_mando(void);

int cliente(const char *a)
{
	u8 dir[6];
	u32 r;

	sc(SC_ATENDER_CORTE, 1, 0, 0);
	while (*a == ' ')
		a++;
	if (h_empieza(a, "/VENTANA"))
		return ventana();
	if (h_empieza(a, "/MANDO"))
		return ventana_mando();
	if (h_empieza(a, "/?")) {
		h_escribe("BT: el Bluetooth (los teclados y los ratones).\n"
			  "  BT              cómo está, y los aparatos (los emparejados y los vistos)\n"
			  "  BT /BUSCAR      buscar aparatos (10 segundos)\n"
			  "  BT /EMPAREJAR n emparejar el número n de la lista (o su dirección)\n"
			  "  BT /CONECTAR n  conectar uno emparejado\n"
			  "  BT /OLVIDAR n   olvidar uno emparejado\n"
			  "  BT /ENCENDER    BT /APAGAR    BT /VENTANA\n"
			  "  BT /MANDO       probar los mandos de juegos (USB y Bluetooth), en una ventana\n");
		return 0;
	}
	if (!lee()) {
		h_escribe(ocupado ? "Bluetooth: ocupado, poniendo en marcha el adaptador (con el firmware de Intel, hasta dos minutos).\n"
			  : "Bluetooth: el servicio no está en marcha (¿hay un adaptador Bluetooth?).\n");
		return 1;
	}
	if (h_empieza(a, "/BUSCAR")) {
		u32 t0 = h_tics();
		pide(BO_BUSCAR, 0, 0);
		h_escribe("Buscando aparatos...\n");
		h_dormir(h_hz);
		while (lee() && e.buscando && h_tics() - t0 < 20 * h_hz && sc(SC_HUBO_CORTE, 0, 0, 0) != 1)
			h_dormir(h_hz / 2);
		h_dormir(2 * h_hz);	/* (los nombres que falten) */
		lee();
		lista();
		return 0;
	}
	if (h_empieza(a, "/EMPAREJAR")) {
		if (numero(a + 10, dir) < 0) {
			h_escribe("¿Cuál? BT /EMPAREJAR n (el número de la lista de BT o BT /BUSCAR)\n");
			return 1;
		}
		return empareja_texto(dir);
	}
	if (h_empieza(a, "/OLVIDAR") || h_empieza(a, "/CONECTAR")) {
		int olvida = h_empieza(a, "/OLVIDAR");
		if (numero(a + (olvida ? 8 : 9), dir) < 0) {
			h_escribe("¿Cuál? (el número de la lista de BT)\n");
			return 1;
		}
		r = pide(olvida ? BO_OLVIDAR : BO_CONECTAR, 0, dir);
		h_escribe(r == 1 ? "Para olvidar un aparato hace falta ser administrador.\n" : r ? "No se puede.\n" : olvida ? "Olvidado.\n" : "Conectando...\n");
		return r != 0;
	}
	if (h_empieza(a, "/ENCENDER") || h_empieza(a, "/APAGAR")) {
		r = pide(h_empieza(a, "/ENCENDER") ? BO_ENCENDER : BO_APAGAR, 0, 0);
		lee();
		h_escribef("Bluetooth: %s.\n", estado_texto());
		return r != 0;
	}
	lista();
	return 0;
}

/* ============================================================ la ventana */
struct orden { u32 op; int x, y, ancho, alto; u32 tinta, tinta2; const void *datos; int n; };
static u32 vn;

static void dib(u32 op, int x, int y, int an, int al, u32 t1, u32 t2, const void *d, int n)
{
	struct orden o = { op, x, y, an, al, t1, t2, d, n };

	sc(SC_DIBUJAR, vn, (u32)&o, 0);
}
static void rect(int x, int y, int an, int al, u32 c) { dib(1, x, y, an, al, c, 0, 0, 0); }
static void degr(int x, int y, int an, int al, u32 a, u32 b) { dib(2, x, y, an, al, a, b, 0, 0); }
static void borde(int x, int y, int an, int al, u32 c) { dib(3, x, y, an, al, c, 0, 0, 0); }
static void redondo(int x, int y, int an, int al, int r, u32 a, u32 b) { dib(9, x, y, an, al, a, b, 0, r); }
static void texto(int x, int y, const char *t, u32 c) { dib(5, x, y, 0, 0, c, 0, t, strlen(t)); }
static void negrita(int x, int y, const char *t, u32 c) { dib(10, x, y, 0, 0, c, 0, t, strlen(t)); }
static void linea(int x1, int y1, int x2, int y2, u32 c) { dib(4, x1, y1, x2, y2, c, 0, 0, 0); }

enum { Z_NADA, Z_ENCENDER, Z_BUSCAR, Z_FILA, Z_EMPAREJAR, Z_CONECTAR, Z_OLVIDAR, Z_CERRAR, Z_SI, Z_NO, Z_CANCELAR, Z_MANDO, Z_PESTANA };
#define MAX_ZONAS 40
static struct { int x, y, an, al, que, dato; } zonas[MAX_ZONAS];
static int n_zonas;

static void zona(int x, int y, int an, int al, int que, int dato)
{
	if (n_zonas < MAX_ZONAS) {
		zonas[n_zonas].x = x, zonas[n_zonas].y = y, zonas[n_zonas].an = an, zonas[n_zonas].al = al;
		zonas[n_zonas].que = que, zonas[n_zonas].dato = dato;
		n_zonas++;
	}
}

static int zona_en(int x, int y, int *dato)
{
	int i;

	for (i = n_zonas - 1; i >= 0; i--)
		if (x >= zonas[i].x && x < zonas[i].x + zonas[i].an && y >= zonas[i].y && y < zonas[i].y + zonas[i].al) {
			*dato = zonas[i].dato;
			return zonas[i].que;
		}
	return Z_NADA;
}

static void boton(int x, int y, int an, int al, const char *t, int que, int vale)
{
	int tx = x + (an - (int)strlen(t) * 8) / 2;

	if (!vale) {
		/* (sin poder usarse: gris y con el texto suave; no se apunta su zona) */
		redondo(x, y, an, al, 6, 0x9AAAC0, 0x9AAAC0);
		redondo(x + 1, y + 1, an - 2, al - 2, 5, 0xDDE3EC, 0xC9D1DD);
		texto(tx, y + (al - 16) / 2, t, 0x7A8699);
		return;
	}
	redondo(x, y, an, al, 6, 0x184A90, 0x184A90);
	redondo(x + 1, y + 1, an - 2, al - 2, 5, AZUL1, AZUL2);
	negrita(tx + 1, y + (al - 16) / 2 + 1, t, 0x10305C);
	negrita(tx, y + (al - 16) / 2, t, BLANCO);
	zona(x, y, an, al, que, 0);
}

/* la runa del Bluetooth (de «lado» de alto) */
static void runa(int x, int y, int lado, u32 c)
{
	int a = lado / 4, m = x + lado / 2 - lado / 8, i;

	for (i = 0; i < 2; i++) {
		linea(m + i, y, m + i, y + lado, c);
		linea(m + i, y, m + a + i, y + a, c);
		linea(m + a + i, y + a, m - a + i, y + 3 * a, c);
		linea(m + i, y + lado, m + a + i, y + 3 * a, c);
		linea(m + a + i, y + 3 * a, m - a + i, y + a, c);
	}
}

/* las cifras en grande (5 x 7, en cuadraditos de «t» puntos) */
static const u8 cifras[10][7] = {
	{ 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E }, { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E },
	{ 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F }, { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E },
	{ 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 }, { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E },
	{ 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E }, { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 },
	{ 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E }, { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C },
};

static void grande(int x, int y, const char *t, int g, u32 c, int hechas)
{
	int i, f, k;

	for (i = 0; t[i]; i++) {
		int d = t[i] - '0';
		u32 col = i < hechas ? VERDE : c;
		if (d < 0 || d > 9)
			continue;
		for (f = 0; f < 7; f++)
			for (k = 0; k < 5; k++)
				if (cifras[d][f] & (0x10 >> k))
					rect(x + i * 6 * g + k * g, y + f * g, g, g, col);
		/* (las ya tecleadas, subrayadas: no solo de otro color) */
		if (i < hechas)
			rect(x + i * 6 * g, y + 8 * g, 5 * g, g / 2 + 1, VERDE);
	}
}

#define AN 600
#define AL 470
#define LISTA_Y 112
#define FILA_AL 38
#define FILAS 7
static int elegida, primera;

static void panel_emparejar(void)
{
	char t[120], c[12];
	int x = 40, y = 120, an = AN - 80, al = 250;

	redondo(x - 2, y - 2, an + 4, al + 4, 10, 0x184A90, 0x184A90);
	redondo(x, y, an, al, 9, 0xFFFFFF, 0xEAF2FD);
	runa(x + 16, y + 16, 28, AZUL2);
	formatear(t, sizeof t, "Emparejar con «%s»", e.em_nombre);
	negrita(x + 56, y + 22, t, TINTA);
	switch (e.em) {
	case EM_TECLEAR:
	case EM_PIN:
		texto(x + 20, y + 60, e.em == EM_PIN ? "Escriba este PIN en el teclado y pulse Intro:" : "Escriba este código en el teclado y pulse Intro:", TINTA);
		formatear(c, sizeof c, e.em == EM_PIN ? "%u" : "%06u", e.codigo);
		grande(x + (an - (int)strlen(c) * 48 + 8) / 2, y + 96, c, 8, TINTA, e.em == EM_TECLEAR ? (int)e.tecleados : 0);
		if (e.em == EM_TECLEAR) {
			formatear(t, sizeof t, "Tecleadas: %u de 6", e.tecleados);
			texto(x + 20, y + 180, t, SUAVE);
		}
		boton(x + an - 130, y + al - 44, 110, 30, "Cancelar", Z_CANCELAR, 1);
		break;
	case EM_COMPARAR:
		texto(x + 20, y + 60, "¿Sale este mismo número en el otro aparato?", TINTA);
		formatear(c, sizeof c, "%06u", e.codigo);
		grande(x + (an - 6 * 48 + 8) / 2, y + 96, c, 8, TINTA, 0);
		boton(x + 20, y + al - 44, 160, 30, "Sí, es el mismo", Z_SI, 1);
		boton(x + 196, y + al - 44, 160, 30, "No", Z_NO, 1);
		break;
	case EM_EN_CURSO:
		texto(x + 20, y + 70, "Emparejando... (el aparato tiene que estar en modo de", TINTA);
		texto(x + 20, y + 88, "emparejar: suele ser un botón que hay que dejar pulsado)", TINTA);
		boton(x + an - 130, y + al - 44, 110, 30, "Cancelar", Z_CANCELAR, 1);
		break;
	case EM_BIEN:
		negrita(x + 20, y + 80, "BIEN: emparejado.", VERDE);
		texto(x + 20, y + 104, e.aviso, TINTA);
		break;
	case EM_MAL:
		negrita(x + 20, y + 80, "NO se ha podido emparejar.", ROJO);
		texto(x + 20, y + 104, e.aviso, TINTA);
		break;
	}
}

static void pinta(void)
{
	char t[160];
	u32 i;
	int y, sel_vale;
	struct bt_fila *f = elegida >= 0 && elegida < (int)e.n ? &e.fila[elegida] : 0;

	n_zonas = 0;
	degr(0, 0, AN, AL, 0xF4F8FE, 0xD6E6FA);
	redondo(14, 12, 40, 40, 8, 0x2E6FD0, 0x1C4FA0);
	runa(20, 18, 28, BLANCO);
	negrita(66, 12, "Bluetooth", TINTA);
	if (e.adaptador[0])
		formatear(t, sizeof t, "%s: %s%s", estado_texto(), e.adaptador, e.buscando ? "; buscando..." : "");
	else
		formatear(t, sizeof t, "%s", estado_texto());
	/* (el estado, en texto; y una marca con su forma: ● encendido, ○ apagado) */
	texto(66, 32, t, e.estado == BTE_FALLO ? ROJO : TINTA);
	boton(14, 64, 120, 30, e.estado == BTE_ENCENDIDO ? "Apagar" : "Encender", Z_ENCENDER, e.estado == BTE_ENCENDIDO || e.estado == BTE_APAGADO);
	boton(144, 64, 170, 30, e.buscando ? "Buscando..." : "Buscar aparatos", Z_BUSCAR, e.estado == BTE_ENCENDIDO && !e.buscando);
	boton(AN - 164, 64, 150, 30, "Probar mando", Z_MANDO, 1);	/* (Bluetooth-4) */
	/* la lista */
	rect(14, LISTA_Y - 6, AN - 28, FILAS * FILA_AL + 12, 0x7E97BA);
	rect(15, LISTA_Y - 5, AN - 30, FILAS * FILA_AL + 10, BLANCO);
	if (!e.n)
		texto(30, LISTA_Y + 10, e.estado == BTE_ENCENDIDO ? "Ningún aparato: ponga el suyo en modo de emparejar y pulse «Buscar aparatos»." : "", SUAVE);
	if (elegida >= (int)e.n)
		elegida = e.n - 1;
	if (primera > elegida)
		primera = elegida < 0 ? 0 : elegida;
	if (elegida >= primera + FILAS)
		primera = elegida - FILAS + 1;
	for (i = primera, y = LISTA_Y; i < e.n && y < LISTA_Y + FILAS * FILA_AL; i++, y += FILA_AL) {
		struct bt_fila *g = &e.fila[i];
		if ((int)i == elegida) {
			rect(18, y - 2, AN - 36, FILA_AL - 2, 0x1D4ED8);
			rect(21, y + 1, AN - 42, FILA_AL - 8, 0xDBEAFE);
			negrita(26, y + 9, ">", TINTA);
		}
		formatear(t, sizeof t, "%s (%s)", nombre_fila(g), que_es(g));
		negrita(42, y + 1, t, TINTA);
		como_esta(g, t, sizeof t);
		texto(42, y + 18, t, g->banderas & BL_CONECTADO ? VERDE : SUAVE);
		zona(18, y - 2, AN - 36, FILA_AL - 2, Z_FILA, i);
	}
	if (e.n > FILAS) {
		formatear(t, sizeof t, "%u-%u de %u (las flechas)", primera + 1, primera + FILAS < (int)e.n ? primera + FILAS : (int)e.n, e.n);
		texto(AN - 230, LISTA_Y + FILAS * FILA_AL + 10, t, SUAVE);
	}
	y = AL - 48;
	sel_vale = f != 0;	/* (BLE) también los de bajo consumo */
	boton(14, y, 120, 30, f && f->banderas & BL_EMPAREJADO ? "Emparejar" : "Emparejar", Z_EMPAREJAR, sel_vale && e.estado == BTE_ENCENDIDO);
	boton(144, y, 110, 30, "Conectar", Z_CONECTAR, f && f->banderas & BL_EMPAREJADO && !(f->banderas & (BL_CONECTADO | BL_CONECTANDO)) && e.estado == BTE_ENCENDIDO);
	boton(264, y, 100, 30, "Olvidar", Z_OLVIDAR, f && f->banderas & BL_EMPAREJADO);
	boton(AN - 114, y, 100, 30, "Cerrar", Z_CERRAR, 1);
	texto(14, y - 24, e.aviso, TINTA);
	if (e.em != EM_NADA)
		panel_emparejar();
}

static int distinto(struct bt_estado *a)
{
	return memcmp(a, &e, sizeof e) != 0;
}

static void haz(int que)
{
	struct bt_fila *f = elegida >= 0 && elegida < (int)e.n ? &e.fila[elegida] : 0;
	u32 r = 0;

	switch (que) {
	case Z_ENCENDER:
		r = pide(e.estado == BTE_ENCENDIDO ? BO_APAGAR : BO_ENCENDER, 0, 0);
		break;
	case Z_BUSCAR:
		pide(BO_BUSCAR, 0, 0);
		break;
	case Z_EMPAREJAR:
		if (f)
			r = pide(BO_EMPAREJAR, 0, f->dir);
		break;
	case Z_CONECTAR:
		if (f)
			r = pide(BO_CONECTAR, 0, f->dir);
		break;
	case Z_OLVIDAR:
		if (f)
			r = pide(BO_OLVIDAR, 0, f->dir);
		break;
	case Z_SI:
	case Z_NO:
		pide(BO_RESPONDER, que == Z_SI, 0);
		break;
	case Z_CANCELAR:
		pide(BO_CANCELAR, 0, 0);
		break;
	case Z_MANDO:
		/* (Bluetooth-4) la ventana «Probar mandos», aparte */
		sc(SC_LANZAR_SUELTO, (u32)"\\BT.BIN", (u32)"/MANDO", 0);
		break;
	}
	lee();
	if (r == 1)
		formatear(e.aviso, sizeof e.aviso, "Hace falta ser administrador (Configuración > Usuarios)");
	pinta();
}

int ventana(void)
{
	struct suceso s;
	int dato, k;
	u32 ult = h_tics();
	static struct bt_estado a;

	if (!h_hay_escritorio()) {
		h_escribe("BT /VENTANA: solo con el escritorio.\n");
		return 1;
	}
	vn = h_ventana("Bluetooth", AN, AL);
	if (ES_ERROR(vn))
		return 1;
	sc(80, vn, 0xFFFFFFFF, 0);		/* en el centro */
	lee();
	elegida = e.n ? 0 : -1;
	pinta();
	for (;;) {
		if (!h_suceso(vn, &s, 0)) {
			if (h_tics() - ult > h_hz / 2) {
				a = e;
				ult = h_tics();
				lee();
				if (elegida < 0 && e.n)
					elegida = 0;
				if (distinto(&a))
					pinta();
			}
			h_dormir(2);
			continue;
		}
		if (s.clase == EV_CERRAR)
			break;
		if (s.clase == EV_TECLA) {
			if (s.a == 27) {
				if (e.em != EM_NADA && e.em != EM_BIEN && e.em != EM_MAL) {
					haz(Z_CANCELAR);
					continue;
				}
				break;
			}
			if (e.em == EM_COMPARAR && (s.a == 's' || s.a == 'S' || s.a == 'n' || s.a == 'N')) {
				haz(s.a == 's' || s.a == 'S' ? Z_SI : Z_NO);
				continue;
			}
			if (s.a == T_ABAJO && elegida + 1 < (int)e.n)
				elegida++;
			else if (s.a == T_ARRIBA && elegida > 0)
				elegida--;
			else if (s.a == '\n' || s.a == '\r') {
				struct bt_fila *f = elegida >= 0 && elegida < (int)e.n ? &e.fila[elegida] : 0;
				if (f)
					haz(f->banderas & BL_EMPAREJADO ? Z_CONECTAR : Z_EMPAREJAR);
				continue;
			} else if (s.a == T_SUPR) {
				haz(Z_OLVIDAR);
				continue;
			} else if (s.a == 'b' || s.a == 'B') {
				haz(Z_BUSCAR);
				continue;
			}
			pinta();
			continue;
		}
		if (s.clase != EV_RATON_BAJA)
			continue;
		k = zona_en(s.a, s.b, &dato);
		if (k == Z_CERRAR)
			break;
		if (k == Z_FILA) {
			elegida = dato;
			pinta();
		} else if (k != Z_NADA)
			haz(k);
	}
	sc(SC_CERRAR_VENTANA, vn, 0, 0);
	return 0;
}

/* ===================================================== (Bluetooth-4) mandos */
#define MAN_AN 620
#define MAN_AL 470
static u32 md[4][16], md_antes[4][16];
static int md_elegido;

static const char *nombre_mando(int k, char *t, int cabe)
{
	u32 *d = md[k];
	u32 i;

	if (d[0] & 0x10000) {
		/* Bluetooth: el nombre del mando conectado, de la lista del servicio */
		for (i = 0; i < e.n; i++)
			if ((e.fila[i].banderas & BL_CONECTADO) && !strcmp(que_es(&e.fila[i]), "mando de juegos")) {
				formatear(t, cabe, "%s (Bluetooth)", nombre_fila(&e.fila[i]));
				return t;
			}
		formatear(t, cabe, "Mando Bluetooth");
		return t;
	}
	if (d[4] == 0x054C)
		formatear(t, cabe, "Sony DualShock 4 (USB %04X:%04X)", d[4], d[5]);
	else if (d[4] == 0x045E)
		formatear(t, cabe, "Microsoft Xbox (USB %04X:%04X)", d[4], d[5]);
	else if (d[4] == 0x057E)
		formatear(t, cabe, "Nintendo (USB %04X:%04X)", d[4], d[5]);
	else
		formatear(t, cabe, "Mando USB %04X:%04X", d[4], d[5]);
	return t;
}

/* una palanca: un cuadro con la cruz y el punto (x e y, de -32768 a 32767) */
static void palanca(int x, int y, int lado, int ex, int ey, const char *nombre, int hay)
{
	char t[48];
	int px, py;

	rect(x, y, lado, lado, 0x7E97BA);
	rect(x + 1, y + 1, lado - 2, lado - 2, hay ? BLANCO : 0xE4E9F0);
	linea(x + lado / 2, y + 6, x + lado / 2, y + lado - 6, 0x9AAAC0);
	linea(x + 6, y + lado / 2, x + lado - 6, y + lado / 2, 0x9AAAC0);
	if (hay) {
		px = x + lado / 2 + ex * (lado / 2 - 8) / 32768;
		py = y + lado / 2 + ey * (lado / 2 - 8) / 32768;
		rect(px - 6, py - 6, 12, 12, TINTA);
		rect(px - 3, py - 3, 6, 6, BLANCO);
	}
	texto(x, y + lado + 4, nombre, TINTA);
	if (hay)
		formatear(t, sizeof t, "%d, %d", ex * 100 / 32768, ey * 100 / 32768);
	else
		formatear(t, sizeof t, "no tiene");
	texto(x, y + lado + 22, t, SUAVE);
}

/* (Bluetooth-5) los mandos conocidos: el nombre de cada botón, en su orden, y
 * si sus gatillos son botones (sin eje). El informe sencillo de Switch (3Fh):
 * B, A, Y, X, L, R, ZL, ZR, -, +, las palancas, Home y Captura (el núcleo le
 * pone 057E:2009 al de Bluetooth); el DualShock 4 por USB, el suyo */
static const char *const *botones_conocidos(const u32 *d, int *gat1, int *gat2)
{
	static const char *const sw[16] = { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "-", "+", "P.izq", "P.der", "Home", "Capt.", 0, 0 };
	static const char *const ds4[16] = { "Cuad.", "Cruz", "Círc.", "Triá.", "L1", "R1", "L2", "R2", "Share", "Opt.", "L3", "R3", "PS", "Panel", 0, 0 };

	*gat1 = *gat2 = -1;
	if (d[4] == 0x057E && (d[5] == 0x2009 || d[5] == 0x2006 || d[5] == 0x2007)) {
		*gat1 = 6, *gat2 = 7;	/* (ZL y ZR: botones) */
		return sw;
	}
	if (d[4] == 0x054C && (d[5] == 0x05C4 || d[5] == 0x09CC || d[5] == 0x0BA0))
		return ds4;
	return 0;
}

static void pinta_mando(void)
{
	char t[160];
	int k, i, n, hay = 0, x, y;
	u32 *d;
	static const char *const dir8[9] = { "arriba", "arriba-derecha", "derecha", "abajo-derecha", "abajo", "abajo-izquierda", "izquierda",
					     "arriba-izquierda", "suelta" };

	n_zonas = 0;
	degr(0, 0, MAN_AN, MAN_AL, 0xF4F8FE, 0xD6E6FA);
	negrita(16, 12, "Probar mandos", TINTA);
	for (k = 0; k < 4; k++)
		if (md[k][0])
			hay++;
	if (!hay) {
		negrita(16, 60, "No hay ningún mando conectado.", ROJO);
		texto(16, 96, "Por USB: enchúfelo; sale aquí solo en uno o dos segundos.", TINTA);
		texto(16, 120, "Por Bluetooth: Configuración > Bluetooth, ponga el mando a", TINTA);
		texto(16, 140, "sincronizar (las luces parpadeando), «Buscar aparatos»,", TINTA);
		texto(16, 160, "elíjalo y «Emparejar».", TINTA);
		texto(16, 192, "(El puerto de juegos de los PC antiguos no lo lleva Hispa-Pentium.)", SUAVE);
		boton(MAN_AN - 114, MAN_AL - 48, 100, 30, "Cerrar", Z_CERRAR, 1);
		return;
	}
	if (!md[md_elegido][0])
		for (md_elegido = 0; md_elegido < 3 && !md[md_elegido][0]; md_elegido++)
			;
	for (k = 0, x = 180; k < 4; k++)
		if (md[k][0]) {
			formatear(t, sizeof t, k == md_elegido ? "[Mando %u]" : "Mando %u", k + 1);
			boton(x, 8, 104, 28, t, Z_PESTANA + k, 1);
			x += 112;
		}
	d = md[md_elegido];
	negrita(16, 48, nombre_mando(md_elegido, t, sizeof t), TINTA);
	formatear(t, sizeof t, "%u ejes, %u botones%s", d[1], d[2], d[3] ? ", cruceta" : "");
	texto(16, 68, t, SUAVE);
	/* los botones: numerados; pulsado = relleno oscuro y su número en blanco;
	 * (Bluetooth-5) en los conocidos, su nombre debajo del número */
	n = d[2] > 24 ? 24 : (int)d[2];
	{
		int gat1, gat2;
		const char *const *nb = botones_conocidos(d, &gat1, &gat2);
		int alto = nb ? 40 : 32;
		for (i = 0; i < n; i++) {
			int bx = 16 + (i % 12) * 49, by = 92 + (i / 12) * 44, on = (d[6] >> i) & 1;
			const char *nom = nb && i < 16 ? nb[i] : 0;
			formatear(t, sizeof t, "%u", i + 1);
			if (on) {
				rect(bx, by, 44, alto, TINTA);
				rect(bx + 3, by + 3, 38, alto - 6, 0x1D4ED8);
				negrita(bx + 22 - (int)strlen(t) * 4, by + (nom ? 4 : 8), t, BLANCO);
				if (nom)
					negrita(bx + 22 - (int)strlen(nom) * 4, by + 21, nom, BLANCO);
			} else {
				rect(bx, by, 44, alto, 0x7E97BA);
				rect(bx + 1, by + 1, 42, alto - 2, BLANCO);
				texto(bx + 22 - (int)strlen(t) * 4, by + (nom ? 4 : 8), t, TINTA);
				if (nom)
					texto(bx + 22 - (int)strlen(nom) * 4, by + 21, nom, SUAVE);
			}
		}
	}
	{
		int k2 = 0;
		k2 = formatear(t, sizeof t, "Pulsados:");
		int gat1, gat2;
		const char *const *nb = botones_conocidos(d, &gat1, &gat2);
		for (i = 0; i < (int)d[2] && i < 32 && k2 < (int)sizeof t - 14; i++)
			if ((d[6] >> i) & 1) {
				if (nb && i < 16 && nb[i])
					k2 += formatear(t + k2, sizeof t - k2, " %u (%s)", i + 1, nb[i]);
				else
					k2 += formatear(t + k2, sizeof t - k2, " %u", i + 1);
			}
		if (!(d[6] & ((d[2] >= 32) ? 0xFFFFFFFFu : ((1u << d[2]) - 1))))
			formatear(t + k2, sizeof t - k2, " ninguno");
		texto(16, 182, t, TINTA);
	}
	/* las palancas: la izquierda X e Y; la derecha, Rx/Ry o Z/Rz */
	{
		u32 m = (d[0] >> 8) & 0xFF;
		int rx = 3, ry = 4, g1 = -1, g2 = -1;
		if ((m & 0x24) == 0x24) {	/* Z y Rz: la derecha (y Rx, Ry, gatillos) */
			rx = 2, ry = 5;
			if (m & 8)
				g1 = 3;
			if (m & 16)
				g2 = 4;
		} else if ((m & 0x18) != 0x18) {
			rx = 2, ry = 5;
		}
		palanca(16, 212, 130, (int)d[8], (int)d[9], "Palanca izquierda", (m & 3) == 3);
		palanca(166, 212, 130, (int)d[8 + rx], (int)d[8 + ry], "Palanca derecha", ((m >> rx) & 1) && ((m >> ry) & 1));
		/* los gatillos: barras (de -32768, suelto, a 32767, a fondo); (Bluetooth-5)
		 * en un mando conocido cuyos gatillos son botones (ZL y ZR del 3Fh de
		 * Switch), vacía o llena del todo */
		int bg1, bg2;
		botones_conocidos(d, &bg1, &bg2);
		for (i = 0; i < 2; i++) {
			int g = i ? g2 : g1, h, bg = i ? bg2 : bg1;
			if (g < 0 && bg >= 0) {
				int gx = 480 + i * 60, on = (d[6] >> bg) & 1;
				if (!i)
					texto(gx, 194, "Gatillos", TINTA);
				texto(gx + 4, 212, i ? "der." : "izq.", TINTA);
				rect(gx, 232, 40, 110, on ? TINTA : 0x7E97BA);
				rect(gx + 1, 233, 38, 108, BLANCO);
				if (on)
					rect(gx + 3, 235, 34, 104, TINTA);
				formatear(t, sizeof t, "%s %u %%", i ? "ZR" : "ZL", on ? 100 : 0);
				texto(gx, 348, t, SUAVE);
				continue;
			}
			int gx = 480 + i * 60;
			if (!i)
				texto(gx, 194, "Gatillos", TINTA);
			texto(gx + 4, 212, i ? "der." : "izq.", TINTA);
			rect(gx, 232, 40, 110, 0x7E97BA);
			rect(gx + 1, 233, 38, 108, g >= 0 ? BLANCO : 0xE4E9F0);
			if (g >= 0) {
				h = ((int)d[8 + g] + 32768) * 106 / 65535;
				if (h > 0)
					rect(gx + 3, 233 + 106 - h + 1, 34, h, TINTA);
				formatear(t, sizeof t, "%u %%", ((int)d[8 + g] + 32768) * 100 / 65535);
			} else
				formatear(t, sizeof t, "no");
			texto(gx, 348, t, SUAVE);
		}
	}
	/* la cruceta: 3 x 3, la dirección rellena y en texto */
	x = 316, y = 212;
	texto(x, y - 2, "Cruceta", TINTA);
	{
		static const int cx[8] = { 1, 2, 2, 2, 1, 0, 0, 0 }, cy[8] = { 0, 0, 1, 2, 2, 2, 1, 0 };
		u32 c = d[7] > 8 ? 8 : d[7];
		for (i = 0; i < 8; i++) {
			int on = d[3] && c == (u32)i;
			rect(x + cx[i] * 46, y + 18 + cy[i] * 36, 42, 32, on ? TINTA : 0x7E97BA);
			rect(x + cx[i] * 46 + 3, y + 21 + cy[i] * 36, 36, 26, on ? 0x1D4ED8 : (d[3] ? BLANCO : 0xE4E9F0));
		}
		formatear(t, sizeof t, "%s", d[3] ? dir8[c] : "no tiene");
		negrita(x, y + 130, t, TINTA);
	}
	boton(MAN_AN - 114, MAN_AL - 48, 100, 30, "Cerrar", Z_CERRAR, 1);
}

int ventana_mando(void)
{
	struct suceso s;
	int k, dato, cambia;
	u32 ult = 0;

	if (!h_hay_escritorio()) {
		h_escribe("BT /MANDO: solo con el escritorio.\n");
		return 1;
	}
	vn = h_ventana("Probar mandos", MAN_AN, MAN_AL);
	if (ES_ERROR(vn))
		return 1;
	sc(80, vn, 0xFFFFFFFF, 0);
	memset(md_antes, 0xFF, sizeof md_antes);
	for (;;) {
		cambia = 0;
		for (k = 0; k < 4; k++) {
			if (ES_ERROR(sc(SC_MULTIMEDIA, 5, k, (u32)md[k])) || !md[k][0])
				memset(md[k], 0, sizeof md[k]);
			if (memcmp(md[k], md_antes[k], sizeof md[k]))
				cambia = 1;
		}
		if (h_tics() - ult > h_hz) {
			ult = h_tics();
			lee();		/* (los nombres de los Bluetooth) */
		}
		if (cambia) {
			memcpy(md_antes, md, sizeof md);
			pinta_mando();
		}
		if (!h_suceso(vn, &s, 0)) {
			h_dormir(3);
			continue;
		}
		if (s.clase == EV_CERRAR || (s.clase == EV_TECLA && s.a == 27))
			break;
		if (s.clase != EV_RATON_BAJA)
			continue;
		k = zona_en(s.a, s.b, &dato);
		if (k == Z_CERRAR)
			break;
		if (k >= Z_PESTANA && k < Z_PESTANA + 4) {
			md_elegido = k - Z_PESTANA;
			pinta_mando();
		}
	}
	sc(SC_CERRAR_VENTANA, vn, 0, 0);
	return 0;
}
