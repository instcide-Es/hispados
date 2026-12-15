/* mando.c - (Bluetooth-4, MANDOS-1) «Probar mandos» (BT /MANDO): cada mando
 * del núcleo en vivo, en su dibujo, y el asistente «Configurar mando» con
 * \HISPA\MANDOS.INI (la llamada 250, 8: amandos.cas). Va dentro de ventana.c
 * (sus ayudas de dibujo y sus zonas).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define MAN_AN 760
#define MAN_AL 520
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

/* (MANDOS-1) «Ver números»: los botones numerados, las palancas, la cruceta
 * y los gatillos tal cual (sin la configuración): lo de antes */
static void pinta_numeros(const u32 *d)
{
	char t[160];
	int i, n, x, y;
	static const char *const dir8[9] = { "arriba", "arriba-derecha", "derecha", "abajo-derecha", "abajo", "abajo-izquierda", "izquierda",
					     "arriba-izquierda", "suelta" };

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
}

/* ============================================ (MANDOS-1) el dibujo del mando
 * Tres dibujos, nuestros (formas sencillas, sin marcas): «estilo
 * PlayStation» (cruz, círculo, cuadrado y triángulo; L1, R1, L2, R2; Share y
 * Options; las dos palancas a la misma altura), «estilo Xbox» (A, B, X, Y;
 * LB, RB, LT, RT; View y Menu; la palanca izquierda arriba y la cruceta
 * abajo) y «sencillo» (la cruceta y botones numerados, sin palancas ni
 * gatillos: los de NES o los de los PC viejos). Cada control es uno del
 * orden de dentro del núcleo (usbhid.cas, «configs»): 0 A ... 13 Captura,
 * 14-17 la cruceta, 18-25 las palancas. Lo pulsado: relleno oscuro y borde
 * grueso (no solo el color: Carlos es daltónico). */
enum { E_PS, E_XBOX, E_SENCILLO };
enum { C_NORMAL, C_PULSADO, C_PEDIDO, C_HECHO, C_NO_TIENE };
#define T_CRUCETA 1
#define T_GATILLOS 2
#define T_LR 4
#define T_CENTRALES 8
#define T_HOME 16
#define N_CONTROLES 26
#define DX 12			/* dónde va el dibujo */
#define DY 90
#define DAN 480
#define DAL 330

struct pos { short x, y, an, al; u8 forma; };	/* forma: 0 redondo, 1 cuadrado, 2 gatillo */
static const struct pos pos_xbox[14] = {
	{ 336, 152, 32, 32, 0 }, { 372, 116, 32, 32, 0 }, { 300, 116, 32, 32, 0 }, { 336, 80, 32, 32, 0 },
	{ 56, 40, 110, 22, 1 }, { 314, 40, 110, 22, 1 }, { 70, 2, 80, 34, 2 }, { 330, 2, 80, 34, 2 },
	{ 192, 122, 40, 20, 1 }, { 248, 122, 40, 20, 1 }, { 114, 118, 28, 28, 0 }, { 278, 200, 28, 28, 0 },
	{ 226, 76, 28, 28, 0 }, { 224, 154, 32, 16, 1 } };
static const struct pos pos_ps[14] = {
	{ 336, 152, 32, 32, 0 }, { 372, 116, 32, 32, 0 }, { 300, 116, 32, 32, 0 }, { 336, 80, 32, 32, 0 },
	{ 56, 40, 110, 22, 1 }, { 314, 40, 110, 22, 1 }, { 70, 2, 80, 34, 2 }, { 330, 2, 80, 34, 2 },
	{ 160, 92, 34, 20, 1 }, { 286, 92, 34, 20, 1 }, { 166, 212, 28, 28, 0 }, { 286, 212, 28, 28, 0 },
	{ 228, 194, 24, 24, 0 }, { 198, 80, 84, 50, 1 } };
static const struct pos pos_senc[14] = {
	{ 302, 182, 36, 36, 0 }, { 362, 182, 36, 36, 0 }, { 302, 128, 36, 36, 0 }, { 362, 128, 36, 36, 0 },
	{ 50, 56, 110, 22, 1 }, { 320, 56, 110, 22, 1 }, { 0, 0, 0, 0, 1 }, { 0, 0, 0, 0, 1 },
	{ 186, 196, 48, 20, 1 }, { 246, 196, 48, 20, 1 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 },
	{ 220, 132, 40, 40, 0 }, { 0, 0, 0, 0, 1 } };
/* la cruceta (su centro) y las palancas (su centro y radio), por dibujo */
static const short cruz_x[3] = { 128, 188, 130 }, cruz_y[3] = { 132, 214, 175 };
static const short pal_x[3][2] = { { 180, 300 }, { 128, 292 }, { 0, 0 } }, pal_y[3][2] = { { 226, 226 }, { 132, 214 }, { 0, 0 } };
#define PAL_R 40

static const char *const corto[3][14] = {
	{ "", "", "", "", "L1", "R1", "L2", "R2", "Share", "Opt.", "L3", "R3", "PS", "Panel" },
	{ "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "View", "Menu", "L3", "R3", "Home", "Cap." },
	{ "1", "2", "3", "4", "L", "R", "L2", "R2", "Select", "Start", "L3", "R3", "Home", "Extra" } };
static const char *const largo[3][14] = {
	{ "Cruz", "Círculo", "Cuadrado", "Triángulo", "L1", "R1", "L2", "R2", "Share", "Options", "L3", "R3", "PS", "Panel" },
	{ "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "View", "Menu", "L3", "R3", "Home", "Captura" },
	{ "botón 1", "botón 2", "botón 3", "botón 4", "L", "R", "L2", "R2", "Select", "Start", "L3", "R3", "Home", "Extra" } };
static const char *const estilo_nombre[3] = { "Estilo PlayStation", "Estilo Xbox", "Sencillo" };

static void rect_grueso(int x, int y, int an, int al, int g, u32 c)
{
	rect(x, y, an, g, c);
	rect(x, y + al - g, an, g, c);
	rect(x, y, g, al, c);
	rect(x + an - g, y, g, al, c);
}

static void linea_gruesa(int x1, int y1, int x2, int y2, int g, u32 c)
{
	int i;

	for (i = 0; i < g; i++) {
		linea(x1 + i, y1, x2 + i, y2, c);
		linea(x1, y1 + i, x2, y2 + i, c);
	}
}

/* una marca «sí» (la palomita) o «no» (la X), de lado s */
static void marca_si(int x, int y, int s, u32 c)
{
	linea_gruesa(x + s / 8, y + s / 2, x + s * 3 / 8, y + s - s / 8, 3, c);
	linea_gruesa(x + s * 3 / 8, y + s - s / 8, x + s - s / 8, y + s / 8, 3, c);
}

static void marca_no(int x, int y, int s, u32 c)
{
	linea_gruesa(x + s / 6, y + s / 6, x + s - s / 6 - 2, y + s - s / 6 - 2, 3, c);
	linea_gruesa(x + s - s / 6 - 2, y + s / 6, x + s / 6, y + s - s / 6 - 2, 3, c);
}

/* una flecha (un triángulo relleno) hacia dir: 0 derecha, 1 izquierda, 2 abajo, 3 arriba */
static void flecha(int cx, int cy, int dir, int s, u32 c)
{
	int i;

	for (i = 0; i <= s; i++) {
		int a = (s - i) / 2;
		if (dir == 0)
			linea(cx - s / 2 + i, cy - a, cx - s / 2 + i, cy + a, c);
		else if (dir == 1)
			linea(cx + s / 2 - i, cy - a, cx + s / 2 - i, cy + a, c);
		else if (dir == 2)
			linea(cx - a, cy - s / 2 + i, cx + a, cy - s / 2 + i, c);
		else
			linea(cx - a, cy + s / 2 - i, cx + a, cy + s / 2 - i, c);
	}
}

/* las formas de los botones del estilo PlayStation (geométricas) */
static void simbolo_ps(int id, int cx, int cy, u32 c)
{
	switch (id) {
	case 0:
		linea_gruesa(cx - 7, cy - 7, cx + 6, cy + 6, 2, c);
		linea_gruesa(cx + 6, cy - 7, cx - 7, cy + 6, 2, c);
		break;
	case 1:
		redondo(cx - 8, cy - 8, 16, 16, 8, c, c);
		redondo(cx - 5, cy - 5, 10, 10, 5, BLANCO, BLANCO);
		break;
	case 2:
		rect_grueso(cx - 7, cy - 7, 14, 14, 2, c);
		break;
	case 3:
		linea_gruesa(cx, cy - 8, cx - 8, cy + 6, 2, c);
		linea_gruesa(cx, cy - 8, cx + 8, cy + 6, 2, c);
		linea_gruesa(cx - 8, cy + 6, cx + 8, cy + 6, 2, c);
		break;
	}
}

/* el estado de cada control y cuánto (los gatillos), y si se ve */
static u8 c_est[N_CONTROLES];
static int c_cuanto[2];		/* LT y RT: de 0 a 100 */
static int c_pal[2][2];		/* las palancas: x e y, de -32768 a 32767 */
static int parpadeo;		/* (el control pedido: el borde, sí y no) */
static const u32 *c_mapa;	/* (configurado: lo que no tiene, no se dibuja) */
#define TIENE(id) (!c_mapa || c_mapa[id])

static int se_ve(int estilo, int tiene, int pal, int id, int captura)
{
	if (id >= 14 && id <= 17)
		return tiene & T_CRUCETA;
	if (id <= 3)
		return 1;
	if (id == 4 || id == 5)
		return tiene & T_LR;
	if (id == 6 || id == 7)
		return estilo != E_SENCILLO && (tiene & T_GATILLOS);
	if (id == 8 || id == 9)
		return tiene & T_CENTRALES;
	if (id == 12)
		return tiene & T_HOME;
	if (id == 13)
		return captura && estilo != E_SENCILLO;
	if (id == 10 || (id >= 18 && id <= 21))
		return estilo != E_SENCILLO && pal >= 1;
	if (id == 11 || (id >= 22 && id <= 25))
		return estilo != E_SENCILLO && pal >= 2;
	return 0;
}

/* el fondo y el borde de un control según su estado */
static void caja(int x, int y, int an, int al, int r, int est, u32 *tinta)
{
	*tinta = TINTA;
	switch (est) {
	case C_PULSADO:
		redondo(x - 3, y - 3, an + 6, al + 6, r + 3, TINTA, TINTA);
		redondo(x + 1, y + 1, an - 2, al - 2, r, 0x1D4ED8, 0x1D4ED8);
		*tinta = BLANCO;
		break;
	case C_PEDIDO:
		if (parpadeo) {
			redondo(x - 6, y - 6, an + 12, al + 12, r + 6, TINTA, TINTA);
			redondo(x - 1, y - 1, an + 2, al + 2, r + 1, 0xFFE08A, 0xFFD24A);
		} else {
			redondo(x - 2, y - 2, an + 4, al + 4, r + 2, 0x7E97BA, 0x7E97BA);
			redondo(x, y, an, al, r, 0xFFF4CC, 0xFFF4CC);
		}
		break;
	case C_HECHO:
		redondo(x - 1, y - 1, an + 2, al + 2, r + 1, VERDE, VERDE);
		redondo(x + 1, y + 1, an - 2, al - 2, r, 0xDDEFDF, 0xC9E6CD);
		break;
	case C_NO_TIENE:
		redondo(x, y, an, al, r, 0xB8C2D0, 0xB8C2D0);
		redondo(x + 1, y + 1, an - 2, al - 2, r, 0xE4E9F0, 0xE4E9F0);
		*tinta = SUAVE;
		break;
	default:
		redondo(x - 1, y - 1, an + 2, al + 2, r + 1, 0x7E97BA, 0x7E97BA);
		redondo(x, y, an, al, r, BLANCO, 0xE8EEF6);
	}
}

/* lo que va encima según el estado: la palomita o la X */
static void encima(int x, int y, int an, int al, int est)
{
	int s = an < al ? an : al;

	if (s > 22)
		s = 22;
	if (est == C_HECHO)
		marca_si(x + an - s / 2 - 2, y - s / 2 + 2, s, VERDE);
	else if (est == C_NO_TIENE)
		marca_no(x + (an - s) / 2, y + (al - s) / 2, s, 0x9AAAC0);
}

static void un_control(int estilo, int id)
{
	const struct pos *p = (estilo == E_PS ? pos_ps : estilo == E_XBOX ? pos_xbox : pos_senc) + id;
	int x = DX + p->x, y = DY + p->y, est = c_est[id];
	u32 t;
	const char *n = corto[estilo][id];

	if (!p->an)
		return;
	caja(x, y, p->an, p->al, p->forma == 0 ? p->an / 2 : 5, est, &t);
	if (p->forma == 2 && est != C_PEDIDO) {
		/* el gatillo: lo apretado, de abajo arriba */
		int h = c_cuanto[id - 6] * (p->al - 4) / 100;
		if (h > 0)
			rect(x + 2, y + p->al - 2 - h, p->an - 4, h, est == C_PULSADO ? 0x0B2A6B : 0x9DB7E0);
	}
	if (estilo == E_PS && id <= 3)
		simbolo_ps(id, x + p->an / 2, y + p->al / 2, t);
	else if (est == C_PULSADO || est == C_PEDIDO)
		negrita(x + p->an / 2 - (int)strlen(n) * 4, y + p->al / 2 - 8, n, t);
	else
		texto(x + p->an / 2 - (int)strlen(n) * 4, y + p->al / 2 - 8, n, t);
	if (estilo == E_SENCILLO && (id == 8 || id == 9))
		;		/* (Select y Start: su nombre ya va dentro) */
	encima(x, y, p->an, p->al, est);
}

static void la_cruceta(int estilo)
{
	int cx = DX + cruz_x[estilo], cy = DY + cruz_y[estilo], i;
	static const short ax[4] = { -12, -12, -40, 14 }, ay[4] = { -40, 14, -12, -12 };
	static const u8 dirs[4] = { 3, 2, 1, 0 };
	u32 t;

	redondo(cx - 12, cy - 12, 24, 24, 3, 0x7E97BA, 0xC9D3E2);
	for (i = 0; i < 4; i++) {
		int x = cx + ax[i], y = cy + ay[i];
		if (!TIENE(14 + i))
			continue;
		caja(x, y, 26, 26, 4, c_est[14 + i], &t);
		flecha(x + 13, y + 13, dirs[i], 12, t);
		encima(x, y, 26, 26, c_est[14 + i]);
	}
}

static void una_palanca(int estilo, int cual)
{
	int cx = DX + pal_x[estilo][cual], cy = DY + pal_y[estilo][cual], i, px, py, base = cual ? 22 : 18;
	static const short fx[4] = { 1, -1, 0, 0 }, fy[4] = { 0, 0, 1, -1 };
	u32 t;

	redondo(cx - PAL_R - 1, cy - PAL_R - 1, 2 * PAL_R + 2, 2 * PAL_R + 2, PAL_R + 1, 0x5A6E8C, 0x5A6E8C);
	redondo(cx - PAL_R + 2, cy - PAL_R + 2, 2 * PAL_R - 4, 2 * PAL_R - 4, PAL_R - 2, 0xDCE4EF, 0xBFCCDD);
	/* sus 4 direcciones: flechas fuera del círculo */
	for (i = 0; i < 4; i++) {
		int x = cx + fx[i] * (PAL_R + 12) - 9, y = cy + fy[i] * (PAL_R + 12) - 9, e = c_est[base + i];
		if (e == C_NORMAL) {
			flecha(x + 9, y + 9, i, 10, 0x9AAAC0);
			continue;
		}
		caja(x, y, 18, 18, 4, e, &t);
		flecha(x + 9, y + 9, i, 10, t);
		encima(x, y, 18, 18, e);
	}
	/* el botón (hundirla), donde esté la palanca */
	px = c_pal[cual][0] * (PAL_R - 16) / 32768;
	py = c_pal[cual][1] * (PAL_R - 16) / 32768;
	{
		int id = cual ? 11 : 10, x = cx + px - 14, y = cy + py - 14;
		caja(x, y, 28, 28, 14, c_est[id], &t);
		texto(x + 14 - 8, y + 6, cual ? "R3" : "L3", t);
		encima(x, y, 28, 28, c_est[id]);
	}
}

static void dibujo(int estilo, int tiene, int pal, int captura)
{
	int id;

	rect(DX, DY, DAN, DAL, 0xF7FAFE);
	rect_grueso(DX, DY, DAN, DAL, 1, 0xB8C2D0);
	/* el cuerpo */
	if (estilo == E_SENCILLO) {
		redondo(DX + 30, DY + 84, 420, 186, 26, 0x5A6E8C, 0x5A6E8C);
		redondo(DX + 33, DY + 87, 414, 180, 24, 0xE9EEF5, 0xD3DCE8);
	} else {
		redondo(DX + 40, DY + 150, 150, 170, 70, 0x5A6E8C, 0x5A6E8C);
		redondo(DX + 290, DY + 150, 150, 170, 70, 0x5A6E8C, 0x5A6E8C);
		redondo(DX + 32, DY + 58, 416, 190, 80, 0x5A6E8C, 0x5A6E8C);
		redondo(DX + 43, DY + 153, 144, 164, 68, 0xE9EEF5, 0xD3DCE8);
		redondo(DX + 293, DY + 153, 144, 164, 68, 0xE9EEF5, 0xD3DCE8);
		redondo(DX + 35, DY + 61, 410, 184, 78, 0xE9EEF5, 0xD3DCE8);
	}
	for (id = 0; id < 14; id++)
		if (se_ve(estilo, tiene, pal, id, captura) && id != 10 && id != 11 && TIENE(id))
			un_control(estilo, id);
	if ((tiene & T_CRUCETA) && (TIENE(14) || TIENE(15) || TIENE(16) || TIENE(17)))
		la_cruceta(estilo);
	if (estilo != E_SENCILLO && pal >= 1 && (TIENE(18) || TIENE(20) || TIENE(10)))
		una_palanca(estilo, 0);
	if (estilo != E_SENCILLO && pal >= 2 && (TIENE(22) || TIENE(24) || TIENE(11)))
		una_palanca(estilo, 1);
}

/* ===================================== (MANDOS-1) «Configurar mando»: los pasos */
static const char *nombre_control(int estilo, int id, char *t, int cabe)
{
	static const char *const cruz[4] = { "arriba", "abajo", "izquierda", "derecha" };
	static const char *const dir[4] = { "derecha", "izquierda", "abajo", "arriba" };

	if (id < 14)
		formatear(t, cabe, "%s", largo[estilo][id]);
	else if (id < 18)
		formatear(t, cabe, "Cruceta: %s", cruz[id - 14]);
	else
		formatear(t, cabe, "Palanca %s: %s", id < 22 ? "izq." : "der.", dir[(id - 18) & 3]);
	return t;
}

static const char *pide_control(int estilo, int id, char *t, int cabe)
{
	static const char *const cruz[4] = { "ARRIBA", "ABAJO", "IZQUIERDA", "DERECHA" };
	static const char *const dir[4] = { "la DERECHA", "la IZQUIERDA", "ABAJO", "ARRIBA" };
	static const char *const cara[3][4] = {
		{ "la Cruz (el botón de abajo)", "el Círculo (el de la derecha)", "el Cuadrado (el de la izquierda)", "el Triángulo (el de arriba)" },
		{ "A (el botón de abajo)", "B (el de la derecha)", "X (el de la izquierda)", "Y (el de arriba)" },
		{ "el botón 1 (el principal)", "el botón 2", "el botón 3", "el botón 4" } };
	static const char *const centro[3][2] = { { "SHARE (el del centro a la izquierda)", "OPTIONS (el del centro a la derecha)" },
						  { "VIEW (el del centro a la izquierda)", "MENU (el del centro a la derecha)" },
						  { "SELECT", "START" } };

	if (id <= 3)
		formatear(t, cabe, "Pulse %s", cara[estilo][id]);
	else if (id == 4 || id == 5)
		formatear(t, cabe, "Pulse %s (el de arriba a la %s)", largo[estilo][id], id == 4 ? "izquierda" : "derecha");
	else if (id == 6 || id == 7)
		formatear(t, cabe, "Pulse el gatillo %s (%s)", id == 6 ? "izquierdo" : "derecho", largo[estilo][id]);
	else if (id == 8 || id == 9)
		formatear(t, cabe, "Pulse %s", centro[estilo][id - 8]);
	else if (id == 10 || id == 11)
		formatear(t, cabe, "Hunda la palanca %s (púlsela como un botón)", id == 10 ? "izquierda" : "derecha");
	else if (id == 12)
		formatear(t, cabe, estilo == E_PS ? "Pulse el botón PS (el del centro)" : "Pulse el botón HOME (el del centro)");
	else if (id < 18)
		formatear(t, cabe, "Pulse %s en la cruceta", cruz[id - 14]);
	else
		formatear(t, cabe, "Mueva la palanca %s hacia %s", id < 22 ? "izquierda" : "derecha", dir[(id - 18) & 3]);
	return t;
}

static const char *fuente_texto(u32 f, char *t, int cabe)
{
	static const char *const ej[8] = { "X", "Y", "Z", "Rx", "Ry", "Rz", "deslizador", "dial" };

	if (f >> 8 == 1)
		formatear(t, cabe, "botón %u", (f & 31) + 1);
	else if (f >> 8 == 2)
		formatear(t, cabe, "eje %s%s", ej[(f >> 1) & 7], f & 1 ? " (al revés)" : "");
	else if (f >> 8 == 3)
		formatear(t, cabe, "cruceta %u", f & 7);
	else
		formatear(t, cabe, "no tiene");
	return t;
}

/* lo de cada mando: la configuración (la 250, 7), el dibujo elegido y lo que tiene */
struct conf { char ident[48]; u32 f[32]; };
static struct conf cf[4];
static int cf_estado[4];	/* 0 no está, 1 sin configurar, 2 MANDOS.INI, 3 de fábrica */
static int estilo_de[4] = { -1, -1, -1, -1 }, tiene_de[4], pal_de[4];
static u32 mc[4][16];		/* tal cual (la 250, 6) */
static int numeros;		/* «Ver números» */
static char aviso_mando[120];

enum { P_VISTA, P_CASILLAS, P_ASISTE };
static int pantalla;

/* el asistente */
static u8 plan[N_CONTROLES];
static int n_plan, paso;
static u32 fuente[N_CONTROLES];
static u8 hecho[N_CONTROLES];		/* 0 aún no; C_HECHO o C_NO_TIENE */
static int suelto;			/* 0: esperando a que suelte todo */
static int reposo[8];
static u32 cand, cand_t;		/* (gatillos) un botón visto: si en 0,4 s se mueve un eje, el eje */
static u32 paso_desde;

enum { Z_ESTILO = Z_PESTANA + 4, Z_CONFIGURAR = Z_ESTILO + 3, Z_NUMEROS, Z_CASILLA, Z_PALANCAS = Z_CASILLA + 8, Z_EMPEZAR = Z_PALANCAS + 3,
       Z_VOLVER, Z_SALTAR, Z_NO_MAS, Z_REEMPIEZA, Z_QUE_TIENE, Z_FIN };

/* (AUDITORÍA 0.8.29, AP3-1) el estilo, en 0..2, y las palancas, en 0..2: si la
 * 250, 7 falla con el mando puesto, estilo_de se quedaba en -1 y se usaba de
 * índice (estilo_nombre[-1], largo[-1][...], cara[-1][...]) al pulsar «Configurar
 * mando»; y una configuración guardada con palancas 3 daba pal_nom[3]. Así: un
 * mando de los de siempre (Xbox, con todo) */
static void estilo_sano(int k)
{
	if (estilo_de[k] < 0 || estilo_de[k] > 2) {
		estilo_de[k] = E_XBOX;
		tiene_de[k] = 0x1F;
		pal_de[k] = 2;
	}
	if (pal_de[k] < 0 || pal_de[k] > 2)
		pal_de[k] = 2;
}

static void lee_conf(int k)
{
	cf_estado[k] = md[k][0] ? (int)sc(SC_MULTIMEDIA, 7, k, (u32)&cf[k]) : 0;
	if (ES_ERROR((u32)cf_estado[k]))
		cf_estado[k] = 0;
	cf[k].ident[sizeof cf[k].ident - 1] = 0;	/* (AP3-1: se escribe con %s) */
	if (cf_estado[k] && estilo_de[k] < 0) {
		u32 f31 = cf[k].f[31];
		const u32 *d = mc[k];
		u32 m = (d[0] >> 8) & 0xFF;
		if (f31) {
			estilo_de[k] = (f31 >> 12) & 3;
			if (estilo_de[k] > 2)
				estilo_de[k] = E_XBOX;
			tiene_de[k] = f31 & 0x1F;
			pal_de[k] = (f31 >> 8) & 3;
		} else {
			/* sin configurar: por el fabricante y por lo que tiene */
			pal_de[k] = (m & 3) == 3 ? (((m & 0x24) == 0x24 || (m & 0x18) == 0x18) ? 2 : 1) : 0;
			estilo_de[k] = d[4] == 0x054C ? E_PS : (d[4] == 0x057E || d[4] == 0x045E || pal_de[k]) ? E_XBOX : E_SENCILLO;
			tiene_de[k] = estilo_de[k] == E_SENCILLO ? T_CRUCETA | T_CENTRALES : 0x1F;
		}
	}
	if (md[k][0])
		estilo_sano(k);
}

static void haz_plan(int k)
{
	int e = estilo_de[k], t = tiene_de[k], p = e == E_SENCILLO ? 0 : pal_de[k], i;

	n_plan = 0;
	if (t & T_CRUCETA)
		for (i = 14; i < 18; i++)
			plan[n_plan++] = i;
	for (i = 0; i < 4; i++)
		plan[n_plan++] = i;
	if (t & T_LR)
		plan[n_plan++] = 4, plan[n_plan++] = 5;
	if ((t & T_GATILLOS) && e != E_SENCILLO)
		plan[n_plan++] = 6, plan[n_plan++] = 7;
	if (t & T_CENTRALES)
		plan[n_plan++] = 8, plan[n_plan++] = 9;
	if (t & T_HOME)
		plan[n_plan++] = 12;
	if (p >= 1) {
		for (i = 18; i < 22; i++)
			plan[n_plan++] = i;
		plan[n_plan++] = 10;
	}
	if (p >= 2) {
		for (i = 22; i < 26; i++)
			plan[n_plan++] = i;
		plan[n_plan++] = 11;
	}
}

static void dice_paso(void)
{
	char t[100];

	if (paso < n_plan)
		h_apunta("mando: paso %u de %u: %s\n", paso + 1, n_plan, pide_control(estilo_de[md_elegido], plan[paso], t, sizeof t));
}

static void empieza_asistente(void)
{
	int k = md_elegido, i;

	estilo_sano(k);
	haz_plan(k);
	memset(fuente, 0, sizeof fuente);
	memset(hecho, 0, sizeof hecho);
	for (i = 0; i < 8; i++)
		reposo[i] = (int)mc[k][8 + i];
	paso = 0;
	suelto = 0;
	cand = 0;
	paso_desde = h_tics();
	pantalla = P_ASISTE;
	h_apunta("mando: «Configurar mando» (%s, %s): %u pasos\n", cf[k].ident, estilo_nombre[estilo_de[k]], n_plan);
	dice_paso();
}

static void guarda_asistente(void)
{
	int k = md_elegido, i, hechos = 0;
	u32 f[33];
	u32 r;

	memset(f, 0, sizeof f);
	for (i = 0; i < N_CONTROLES; i++) {
		f[i] = hecho[i] == C_HECHO ? fuente[i] : 0;
		if (f[i])
			hechos++;
	}
	/* (la Captura o el panel no se piden: los de antes se quedan) */
	if (cf_estado[k] >= 2)
		f[13] = cf[k].f[13];
	f[31] = (u32)tiene_de[k] | (u32)(estilo_de[k] == E_SENCILLO ? 0 : pal_de[k]) << 8 | (u32)estilo_de[k] << 12;
	r = sc(SC_MULTIMEDIA, 8, k, (u32)f);
	if (r == 0)
		formatear(aviso_mando, sizeof aviso_mando, "Guardado en MANDOS.INI: los juegos verán sus botones en su sitio.");
	else if (r == 1)
		formatear(aviso_mando, sizeof aviso_mando, "Puesto, pero MANDOS.INI no se ha podido guardar (¿solo lectura?).");
	else
		formatear(aviso_mando, sizeof aviso_mando, "No se ha podido poner la configuración.");
	h_apunta("mando: configuración guardada (%s): %u controles; resultado %u\n", cf[k].ident, hechos, r);
	lee_conf(k);
	pantalla = P_VISTA;
	numeros = 0;
}

static void siguiente_paso(void)
{
	paso++;
	while (paso < n_plan && hecho[plan[paso]])
		paso++;
	suelto = 0;
	cand = 0;
	paso_desde = h_tics();
	if (paso >= n_plan)
		guarda_asistente();
	else
		dice_paso();
}

/* lo que se ha tocado del mando k (tal cual): un botón, la cruceta o un
 * eje lejos de donde estaba; 0 si nada. Primero lo que más se parece a lo
 * que se pide */
static u32 que_toca(const u32 *d, int id)
{
	u32 m = (d[0] >> 8) & 0xFF, b = d[6], hat = d[7], fb = 0, fh = 0, fe = 0;
	int i, mejor = 0;

	if (b)
		for (i = 0; i < 32; i++)
			if ((b >> i) & 1) {
				fb = 0x100 | i;
				break;
			}
	if (d[3] && hat < 8)
		fh = 0x300 | hat;
	for (i = 0; i < 8; i++)
		if ((m >> i) & 1) {
			int dif = (int)d[8 + i] - reposo[i];
			if ((dif > 20000 || dif < -20000) && (dif > 0 ? dif : -dif) > mejor) {
				mejor = dif > 0 ? dif : -dif;
				fe = 0x200 | i << 1 | (dif < 0);
			}
		}
	if (id >= 18 || id == 6 || id == 7)
		return fe ? fe : fb ? fb : fh;
	return fb ? fb : fh ? fh : fe;
}

static int todo_suelto(const u32 *d)
{
	u32 m = (d[0] >> 8) & 0xFF;
	int i;

	if (d[6] || (d[3] && d[7] < 8))
		return 0;
	for (i = 0; i < 8; i++)
		if ((m >> i) & 1) {
			int dif = (int)d[8 + i] - reposo[i];
			if (dif > 12000 || dif < -12000)
				return 0;
		}
	return 1;
}

/* una vuelta del asistente: 1 si ha cambiado algo */
static int mira_asistente(void)
{
	const u32 *d = mc[md_elegido];
	int id;
	u32 f;
	char t[60], u[40];

	if (paso >= n_plan || !d[0])
		return 0;
	id = plan[paso];
	if (!suelto) {
		if (todo_suelto(d))
			suelto = 1;
		return 0;
	}
	f = que_toca(d, id);
	if (!f)
		return 0;
	if ((id == 6 || id == 7) && f >> 8 != 2) {
		/* (un gatillo: con botón y con eje, el eje; se le da un poco) */
		if (!cand) {
			cand = f;
			cand_t = h_tics();
			return 0;
		}
		if (h_tics() - cand_t < (u32)h_hz * 4 / 10)
			return 0;
		f = cand;
	}
	fuente[id] = f;
	hecho[id] = C_HECHO;
	h_apunta("mando: hecho: %s = %s\n", nombre_control(estilo_de[md_elegido], id, t, sizeof t), fuente_texto(f, u, sizeof u));
	siguiente_paso();
	return 1;
}

static void salta(int todos)
{
	char t[60];

	if (paso >= n_plan)
		return;
	if (todos) {
		int i;
		for (i = paso; i < n_plan; i++)
			if (!hecho[plan[i]])
				hecho[plan[i]] = C_NO_TIENE;
		h_apunta("mando: «Mi mando no tiene más» en el paso %u\n", paso + 1);
		paso = n_plan;
		guarda_asistente();
		return;
	}
	hecho[plan[paso]] = C_NO_TIENE;
	h_apunta("mando: saltado: %s (no lo tiene)\n", nombre_control(estilo_de[md_elegido], plan[paso], t, sizeof t));
	siguiente_paso();
}

/* ============================================ (MANDOS-1) las tres pantallas */
static void boton_elegido(int x, int y, int an, int al, const char *t, int que, int elegido)
{
	char u[48];

	if (elegido) {
		formatear(u, sizeof u, "[ %s ]", t);
		rect_grueso(x - 3, y - 3, an + 6, al + 6, 3, TINTA);
		boton(x, y, an, al, u, que, 1);
	} else
		boton(x, y, an, al, t, que, 1);
}

/* una casilla grande: con la palomita (sí) o la X (no), y su texto */
static void casilla(int x, int y, const char *t, int si, int que, int vale)
{
	rect(x, y, 30, 30, vale ? TINTA : 0x9AAAC0);
	rect(x + 3, y + 3, 24, 24, vale ? BLANCO : 0xE4E9F0);
	if (si)
		marca_si(x + 3, y + 3, 24, vale ? TINTA : 0x9AAAC0);
	else
		marca_no(x + 5, y + 5, 20, vale ? 0x8A97AA : 0xB8C2D0);
	(si ? negrita : texto)(x + 40, y + 7, t, vale ? TINTA : SUAVE);
	if (vale)
		zona(x, y, 40 + (int)strlen(t) * 8, 30, que, 0);
}

static void estado_dibujo(int k, int vivo)
{
	const u32 *d = md[k];
	int i;

	memset(c_est, 0, sizeof c_est);
	c_cuanto[0] = c_cuanto[1] = 0;
	memset(c_pal, 0, sizeof c_pal);
	if (pantalla == P_ASISTE) {
		for (i = 0; i < N_CONTROLES; i++)
			c_est[i] = hecho[i];
		if (paso < n_plan)
			c_est[plan[paso]] = C_PEDIDO;
		return;
	}
	if (!vivo)
		return;
	for (i = 0; i < 14; i++)
		if ((d[6] >> i) & 1)
			c_est[i] = C_PULSADO;
	if (d[3] && d[7] < 8) {
		u32 h = d[7];
		if (h == 7 || h <= 1)
			c_est[14] = C_PULSADO;
		if (h >= 3 && h <= 5)
			c_est[15] = C_PULSADO;
		if (h >= 5 && h <= 7)
			c_est[16] = C_PULSADO;
		if (h >= 1 && h <= 3)
			c_est[17] = C_PULSADO;
	}
	c_pal[0][0] = (int)d[8], c_pal[0][1] = (int)d[9];
	c_pal[1][0] = (int)d[11], c_pal[1][1] = (int)d[12];
	for (i = 0; i < 2; i++) {
		int x = c_pal[i][0], y = c_pal[i][1], b = i ? 22 : 18;
		if (x > 16384)
			c_est[b] = C_PULSADO;
		if (x < -16384)
			c_est[b + 1] = C_PULSADO;
		if (y > 16384)
			c_est[b + 2] = C_PULSADO;
		if (y < -16384)
			c_est[b + 3] = C_PULSADO;
	}
	c_cuanto[0] = (int)(((long long)(int)d[10] + 32768) * 100 / 65535);
	c_cuanto[1] = (int)(((long long)(int)d[13] + 32768) * 100 / 65535);
}

static void pinta_vista(void)
{
	int k = md_elegido, e, i, n;
	const u32 *d = md[k];
	char t[200];
	int conf = (d[0] >> 17) & 3;

	estilo_sano(k);	/* (AP3-1) */
	e = estilo_de[k];
	if (conf) {
		formatear(t, sizeof t, conf == 1 ? "Configurado por usted (MANDOS.INI)" : "Con la configuración de fábrica de este mando");
		texto(16, 66, t, VERDE);
	} else
		texto(16, 66, "Sin configurar: los juegos lo ven tal cual. Pulse «Configurar mando».", ROJO);
	if (numeros || !conf) {
		pinta_numeros(mc[k]);
		boton(504, 400, 244, 30, numeros ? "Ver el dibujo" : "Ver números", Z_NUMEROS, conf != 0);
		boton(504, 436, 244, 30, "Configurar mando", Z_CONFIGURAR, 1);
		if (aviso_mando[0])
			negrita(16, 440, aviso_mando, VERDE);
		return;
	}
	estado_dibujo(k, 1);
	c_mapa = cf_estado[k] >= 2 ? cf[k].f : 0;
	dibujo(e, tiene_de[k], pal_de[k], cf[k].f[13] != 0);
	c_mapa = 0;
	for (i = 0; i < 3; i++)
		boton_elegido(507, 94 + i * 40, 238, 30, estilo_nombre[i], Z_ESTILO + i, e == i);
	boton(504, 222, 244, 30, "Configurar mando", Z_CONFIGURAR, 1);
	boton(504, 258, 244, 30, "Ver números", Z_NUMEROS, 1);
	/* en texto: lo pulsado, las palancas, los gatillos y la cruceta */
	n = formatear(t, sizeof t, "Pulsados:");
	for (i = 0; i < 14 && n < (int)sizeof t - 24; i++)
		if ((d[6] >> i) & 1)
			n += formatear(t + n, sizeof t - n, " %s", largo[e][i]);
	if (!(d[6] & 0x3FFF))
		formatear(t + n, sizeof t - n, " ninguno");
	negrita(16, 428, t, TINTA);
	if (e != E_SENCILLO && pal_de[k]) {
		formatear(t, sizeof t, "Palancas: izq. %d, %d   der. %d, %d", (int)d[8] * 100 / 32768, (int)d[9] * 100 / 32768,
			  (int)d[11] * 100 / 32768, (int)d[12] * 100 / 32768);
		texto(504, 300, t, TINTA);
		formatear(t, sizeof t, "Gatillos: %s %u %%, %s %u %%", largo[e][6], c_cuanto[0], largo[e][7], c_cuanto[1]);
		texto(504, 320, t, TINTA);
	}
	if (aviso_mando[0])
		negrita(16, 450, aviso_mando, VERDE);
}

static void pinta_casillas(void)
{
	int k = md_elegido, e, t, i;
	static const char *const pal_nom[3] = { "Ninguna", "Una", "Dos" };
	char u[80];

	estilo_sano(k);	/* (AP3-1) */
	e = estilo_de[k], t = tiene_de[k];
	negrita(16, 66, "¿Qué tiene su mando? Marque lo que tiene: el asistente solo pedirá eso.", TINTA);
	texto(16, 96, "Su dibujo:", TINTA);
	for (i = 0; i < 3; i++)
		casilla(120 + i * 210, 90, estilo_nombre[i], e == i, Z_ESTILO + i, 1);
	formatear(u, sizeof u, "Tiene cruceta");
	casilla(16, 146, u, t & T_CRUCETA, Z_CASILLA + 0, 1);
	formatear(u, sizeof u, "Tiene botones de arriba (%s y %s)", largo[e][4], largo[e][5]);
	casilla(16, 190, u, t & T_LR, Z_CASILLA + 2, 1);
	formatear(u, sizeof u, e == E_SENCILLO ? "Tiene gatillos (no en el sencillo)" : "Tiene gatillos (%s y %s)", largo[e][6], largo[e][7]);
	casilla(16, 234, u, (t & T_GATILLOS) && e != E_SENCILLO, Z_CASILLA + 1, e != E_SENCILLO);
	formatear(u, sizeof u, "Tiene botones centrales (%s y %s)", largo[e][8], largo[e][9]);
	casilla(16, 278, u, t & T_CENTRALES, Z_CASILLA + 3, 1);
	formatear(u, sizeof u, "Tiene botón %s", e == E_PS ? "PS (Home)" : "Home");
	casilla(16, 322, u, t & T_HOME, Z_CASILLA + 4, 1);
	texto(16, 374, e == E_SENCILLO ? "Palancas (no en el sencillo):" : "Palancas:", e == E_SENCILLO ? SUAVE : TINTA);
	for (i = 0; i < 3; i++)
		casilla(260 + i * 150, 366, pal_nom[i], (e == E_SENCILLO ? 0 : pal_de[k]) == i, Z_PALANCAS + i, e != E_SENCILLO);
	boton(16, MAN_AL - 46, 200, 32, "Empezar", Z_EMPEZAR, 1);
	boton(232, MAN_AL - 46, 140, 32, "Cancelar", Z_VOLVER, 1);
}

static void pinta_asistente(void)
{
	int k = md_elegido, e, i, y;
	char t[120], u[60];

	estilo_sano(k);	/* (AP3-1) */
	e = estilo_de[k];
	if (paso < n_plan) {
		formatear(t, sizeof t, "Paso %u de %u: %s", paso + 1, n_plan, pide_control(e, plan[paso], u, sizeof u));
		negrita(16, 44, t, TINTA);
		texto(16, 66, suelto ? "Si su mando no lo tiene: «Saltar». Si no tiene más: «Mi mando no tiene más»." :
		      "Suelte todos los botones y las palancas...", SUAVE);
	}
	estado_dibujo(k, 0);
	dibujo(e, tiene_de[k], pal_de[k], 0);
	/* la lista: lo hecho, tachado y con la palomita; lo que no tiene, con la X */
	for (i = 0, y = 92; i < n_plan; i++, y += 15) {
		int id = plan[i], w;
		nombre_control(e, id, u, sizeof u);
		if (i == paso) {
			rect(504, y - 1, 244, 16, 0xFFE08A);
			flecha(512, y + 7, 0, 10, TINTA);
			negrita(522, y, u, TINTA);
		} else if (hecho[id] == C_HECHO) {
			marca_si(504, y + 1, 13, VERDE);
			texto(522, y, u, SUAVE);
			w = (int)strlen(u) * 8;
			rect(520, y + 7, w + 4, 2, TINTA);
		} else if (hecho[id] == C_NO_TIENE) {
			marca_no(505, y + 2, 11, SUAVE);
			formatear(t, sizeof t, "%s: no tiene", u);
			texto(522, y, t, SUAVE);
		} else
			texto(522, y, u, TINTA);
	}
	boton(12, MAN_AL - 44, 100, 32, "Saltar", Z_SALTAR, paso < n_plan);
	boton(120, MAN_AL - 44, 200, 32, "Mi mando no tiene más", Z_NO_MAS, paso < n_plan);
	boton(328, MAN_AL - 44, 150, 32, "Volver a empezar", Z_REEMPIEZA, 1);
	boton(486, MAN_AL - 44, 120, 32, "Qué tiene", Z_QUE_TIENE, 1);
	boton(614, MAN_AL - 44, 134, 32, "Cancelar", Z_VOLVER, 1);
}

static void pinta_mando(void)
{
	char t[160];
	int k, hay = 0, x;

	n_zonas = 0;
	degr(0, 0, MAN_AN, MAN_AL, 0xF4F8FE, 0xD6E6FA);
	negrita(16, 12, pantalla == P_VISTA ? "Probar mandos" : "Configurar mando", TINTA);
	for (k = 0; k < 4; k++)
		if (md[k][0])
			hay++;
	if (!hay) {
		pantalla = P_VISTA;
		negrita(16, 60, "No hay ningún mando conectado.", ROJO);
		texto(16, 96, "Por USB: enchúfelo; sale aquí solo en uno o dos segundos.", TINTA);
		texto(16, 120, "Por Bluetooth: Configuración > Bluetooth, ponga el mando a", TINTA);
		texto(16, 140, "sincronizar (las luces parpadeando), «Buscar aparatos»,", TINTA);
		texto(16, 160, "elíjalo y «Emparejar».", TINTA);
		texto(16, 192, "(El puerto de juegos de los PC antiguos no lo lleva Hispa-Pentium.)", SUAVE);
		boton(MAN_AN - 114, MAN_AL - 44, 100, 32, "Cerrar", Z_CERRAR, 1);
		return;
	}
	if (!md[md_elegido][0]) {
		for (md_elegido = 0; md_elegido < 3 && !md[md_elegido][0]; md_elegido++)
			;
		pantalla = P_VISTA;
	}
	if (pantalla == P_VISTA)
		for (k = 0, x = 200; k < 4; k++)
			if (md[k][0]) {
				formatear(t, sizeof t, k == md_elegido ? "[Mando %u]" : "Mando %u", k + 1);
				boton(x, 8, 104, 28, t, Z_PESTANA + k, 1);
				x += 112;
			}
	negrita(pantalla == P_ASISTE ? 200 : 16, pantalla == P_ASISTE ? 12 : 44, nombre_mando(md_elegido, t, sizeof t), pantalla == P_ASISTE ? SUAVE : TINTA);
	if (pantalla == P_CASILLAS)
		pinta_casillas();
	else if (pantalla == P_ASISTE)
		pinta_asistente();
	else {
		pinta_vista();
		boton(MAN_AN - 114, MAN_AL - 44, 100, 32, "Cerrar", Z_CERRAR, 1);
	}
}

int ventana_mando(void)
{
	struct suceso s;
	int k, dato, cambia, z;
	u32 ult = 0, ult_parpadeo = 0;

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
			int antes = md[k][0] != 0;
			if (ES_ERROR(sc(SC_MULTIMEDIA, 5, k, (u32)md[k])) || !md[k][0])
				memset(md[k], 0, sizeof md[k]);
			if (ES_ERROR(sc(SC_MULTIMEDIA, 6, k, (u32)mc[k])) || !mc[k][0])
				memset(mc[k], 0, sizeof mc[k]);
			if (!antes && md[k][0]) {
				estilo_de[k] = -1;
				lee_conf(k);
			} else if (!md[k][0])
				cf_estado[k] = 0;
			if (memcmp(md[k], md_antes[k], sizeof md[k]))
				cambia = 1;
		}
		if (pantalla == P_ASISTE) {
			if (mira_asistente())
				cambia = 1;
			if (h_tics() - ult_parpadeo > (u32)h_hz * 4 / 10) {
				ult_parpadeo = h_tics();
				parpadeo = !parpadeo;
				cambia = 1;
			}
			{
				/* (suelto o no: el texto de arriba cambia) */
				static int suelto_antes = -1;
				if (suelto != suelto_antes)
					suelto_antes = suelto, cambia = 1;
			}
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
		if (s.clase == EV_CERRAR || (s.clase == EV_TECLA && s.a == 27 && pantalla == P_VISTA))
			break;
		if (s.clase == EV_TECLA && s.a == 27) {
			pantalla = P_VISTA;
			pinta_mando();
			continue;
		}
		if (s.clase != EV_RATON_BAJA)
			continue;
		z = zona_en(s.a, s.b, &dato);
		k = md_elegido;
		if (z == Z_CERRAR)
			break;
		if (z >= Z_PESTANA && z < Z_PESTANA + 4) {
			md_elegido = z - Z_PESTANA;
			aviso_mando[0] = 0;
		} else if (z >= Z_ESTILO && z < Z_ESTILO + 3) {
			estilo_de[k] = z - Z_ESTILO;
			if (estilo_de[k] == E_SENCILLO)
				tiene_de[k] &= ~T_GATILLOS;
		} else if (z == Z_NUMEROS)
			numeros = !numeros;
		else if (z == Z_CONFIGURAR) {
			aviso_mando[0] = 0;
			pantalla = P_CASILLAS;
			h_apunta("mando: «¿Qué tiene su mando?» (%s)\n", cf[k].ident);
		} else if (z >= Z_CASILLA && z < Z_CASILLA + 5)
			tiene_de[k] ^= 1 << (z - Z_CASILLA);
		else if (z >= Z_PALANCAS && z < Z_PALANCAS + 3)
			pal_de[k] = z - Z_PALANCAS;
		else if (z == Z_EMPEZAR || z == Z_REEMPIEZA)
			empieza_asistente();
		else if (z == Z_VOLVER) {
			if (pantalla == P_ASISTE)
				h_apunta("mando: «Configurar mando», cancelado\n");
			pantalla = P_VISTA;
		} else if (z == Z_QUE_TIENE)
			pantalla = P_CASILLAS;
		else if (z == Z_SALTAR)
			salta(0);
		else if (z == Z_NO_MAS)
			salta(1);
		else
			continue;
		pinta_mando();
	}
	sc(SC_CERRAR_VENTANA, vn, 0, 0);
	return 0;
}
