/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/avisos_v.c - Hispa-64 (Correo y Agenda 64):
 * las notificaciones en el escritorio (avisos.h). Va dentro de ventanas.c
 * (#include, con sus estáticos: el lienzo L, AN, AL, BARRA, dana, lanza,
 * suena, sesion y ses), en archivo aparte para no tocar más de lo justo:
 *
 *   avisos_mira()    en cada vuelta: lo nuevo, lo que caduca y, al entrar
 *                    alguien, los programas de fondo (CORREO --bandeja y
 *                    AGENDA --vigia, si los hay y si tiene correo o agenda)
 *   avisos_pinta()   al componer, encima de todo menos el puntero
 *   avisos_pulsa()   un clic: 1 si era en un aviso (su botón, cerrar o él)
 *
 * Cómo se ven: tarjetas planas abajo a la derecha (encima de la barra y del
 * aviso de la batería), la más nueva abajo, como mucho 3 (y «+N más»); el
 * icono de una tinta (el sobre, el calendario...: la forma dice qué es),
 * el programa en pequeño, el título en negrita, el texto en dos renglones,
 * los botones con su marco y una «×» para quitarla. Las que no son fijas
 * se van solas a los 8 segundos (siguen en la memoria como vistas); las
 * fijas (las citas), cuando se pulsan. */
#include "avisos.h"

#define AVV_AN 380
#define AVV_MAX_VISTAS 3
static av_zona *avz;
static uint32_t avz_visto = 0xFFFFFFFFu;
static time_t avz_hasta[AV_MAX];	/* hasta cuándo se ve (0: sin límite) */
static int avz_x0, avz_y0;		/* lo que ocupan ahora (para repintar) */
static int avz_n_vistas;
static struct {
	int k;				/* en avz->a */
	int x, y, an, al;
	int bx[2], by, ban[2], bal;	/* los botones */
	int cx, cy;			/* la «×» */
} avz_v[AVV_MAX_VISTAS];
static int avz_mas;			/* los que no caben */
static int avz_arrancado = -2;		/* la sesión para la que se han lanzado los de fondo */
static void avz_sanea(av_aviso *a);

/* (las rayas y los polígonos del lienzo van en dieciseisavos de punto) */
static void avz_ln(lienzo *l_, int x0, int y0, int x1, int y1, int g, u32 c)
{
	lz_linea(l_, x0 * 16 + 8, y0 * 16 + 8, x1 * 16 + 8, y1 * 16 + 8, g * 16, c);
}

static void avz_pol(lienzo *l_, const int *xy, int n, u32 c)
{
	int v[40], i;

	for (i = 0; i < 2 * n && i < 40; i++)
		v[i] = xy[i] * 16 + 8;
	lz_poligono(l_, v, n, c);
}

static void avisos_inicia(void)
{
	int fd;

	shm_unlink(AV_NOMBRE);
	fd = shm_open(AV_NOMBRE, O_CREAT | O_EXCL | O_RDWR | O_CLOEXEC, 0666);
	if (fd < 0 || ftruncate(fd, sizeof(av_zona))) {
		di("avisos: no se puede hacer %s", AV_NOMBRE);
		if (fd >= 0)
			close(fd);
		avz = MAP_FAILED;
		return;
	}
	fchmod(fd, 0666);
	avz = mmap(0, sizeof(av_zona), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (avz == MAP_FAILED)
		return;
	memset(avz, 0, sizeof *avz);
	avz->version = 1;
	__sync_synchronize();
	avz->magia = AV_MAGIA;
	di("avisos: en /dev/shm%s (%d KB)", AV_NOMBRE, (int)(sizeof(av_zona) / 1024));
}

static int avz_es_suyo(const av_aviso *a)
{
	return sesion < 0 || a->uid == ses.uid;
}

/* lo alto de una tarjeta */
static int avz_alto(const av_aviso *a)
{
	int u = lz_ui_alto(), h = 14 + u + 2 + u + 4;

	if (a->texto[0])
		h += (lz_ui_ancho(a->texto) > AVV_AN - 56 - 16 ? 2 : 1) * u;	/* (dos renglones solo si hacen falta) */
	if (a->boton[0][0] || a->boton[1][0])
		h += u + 18;
	return h + 10;
}

/* parte «t» en dos renglones de «an» puntos como mucho (con «…» si sobra) */
static void avz_renglones(const char *t, int an, char *r1, char *r2, int cabe)
{
	int n = (int)strlen(t), corte = n, i;
	char b[300];

	r1[0] = r2[0] = 0;
	copia(b, t, sizeof b);
	if (lz_ui_ancho(b) <= an) {
		copia(r1, b, (size_t)cabe);
		return;
	}
	/* el último espacio que deja caber lo de antes */
	for (i = 0; i < n && i < (int)sizeof b - 1; i++)
		if (t[i] == ' ') {
			b[i] = 0;
			if (lz_ui_ancho(b) > an)
				break;
			corte = i;
			b[i] = ' ';
		}
	if (corte >= n)
		corte = n / 2;
	copia(b, t, sizeof b);
	b[corte < (int)sizeof b ? corte : (int)sizeof b - 1] = 0;
	copia(r1, b, (size_t)cabe);
	copia(b, t + corte + (t[corte] == ' '), sizeof b);
	while (b[0] && lz_ui_ancho(b) > an) {
		int k = (int)strlen(b) - 1;

		while (k > 0 && ((unsigned char)b[k] & 0xC0) == 0x80)
			k--;
		b[k] = 0;
		if (k > 3) {
			b[k - 1] = 0;
			strcat(b, "…");
		}
	}
	copia(r2, b, (size_t)cabe);
}

/* los iconos: dibujos de una tinta (la forma dice qué es) */
static void avz_icono(int ic, int x, int y, int t, u32 c)
{
	int g = t / 12 + 1;

	switch (ic) {
	case AV_IC_SOBRE:
		lz_marco_grueso(&L, x, y + t / 5, t, t * 3 / 5 + 1, g, c);
		avz_ln(&L, x, y + t / 5, x + t / 2, y + t / 2 + 2, g, c);
		avz_ln(&L, x + t - 1, y + t / 5, x + t / 2, y + t / 2 + 2, g, c);
		break;
	case AV_IC_CALENDARIO:
		lz_marco_grueso(&L, x, y + t / 6, t, t * 5 / 6, g, c);
		lz_rect(&L, x, y + t / 6, t, t / 4, c);
		lz_rect(&L, x + t / 4, y, g + 1, t / 3, c);
		lz_rect(&L, x + t * 3 / 4 - g, y, g + 1, t / 3, c);
		lz_rect(&L, x + t / 4, y + t * 3 / 5, t / 5, t / 5, c);
		break;
	case AV_IC_ESCUDO: {
		int p[] = { x + t / 2, y, x + t, y + t / 5, x + t - 2, y + t * 3 / 5, x + t / 2, y + t, x + 2, y + t * 3 / 5, x, y + t / 5 };

		avz_pol(&L, p, 6, c);
		break;
	}
	case AV_IC_INFO:
		lz_circulo(&L, (x + t / 2) * 16, (y + t / 2) * 16, t / 2 * 16, c);
		lz_rect(&L, x + t / 2 - g, y + t * 2 / 5, 2 * g, t * 2 / 5, 0xFFFFFF);
		lz_rect(&L, x + t / 2 - g, y + t / 5, 2 * g, 2 * g, 0xFFFFFF);
		break;
	default: {	/* la campana */
		int p[] = { x + t / 2, y + 2, x + t * 4 / 5, y + t / 4, x + t * 5 / 6, y + t * 3 / 4, x + t, y + t * 5 / 6,
			    x, y + t * 5 / 6, x + t / 6, y + t * 3 / 4, x + t / 5, y + t / 4 };

		avz_pol(&L, p, 7, c);
		lz_circulo(&L, (x + t / 2) * 16, (y + t - 2) * 16, (t / 8 + 1) * 16, c);
	}
	}
}

/* dónde va cada una (las de abajo arriba; la más nueva, abajo) */
static void avz_coloca(void)
{
	int orden[AV_MAX], n = 0, i, j, y;
	time_t ahora = time(NULL);

	avz_n_vistas = 0;
	avz_mas = 0;
	if (!avz || avz == MAP_FAILED || entrada)
		return;
	for (i = 0; i < AV_MAX; i++) {
		av_aviso *a = &avz->a[i];

		if ((a->estado == AV_NUEVO || a->estado == AV_VISTO) && avz_es_suyo(a) && (!avz_hasta[i] || ahora < avz_hasta[i]) &&
		    !avz->no_molestar)
			orden[n++] = i;
	}
	/* de más nuevo a más viejo */
	for (i = 1; i < n; i++)
		for (j = i; j > 0 && avz->a[orden[j]].id > avz->a[orden[j - 1]].id; j--) {
			int t = orden[j];

			orden[j] = orden[j - 1];
			orden[j - 1] = t;
		}
	y = AL - BARRA - 10;
	if (aviso_visible())
		y -= AVISO_AL + 10;
	for (i = 0; i < n && i < AVV_MAX_VISTAS; i++) {
		av_aviso *a = &avz->a[orden[i]];
		int h = avz_alto(a), u = lz_ui_alto(), bx;

		y -= h;
		avz_v[i].k = orden[i];
		avz_v[i].x = AN - AVV_AN - 10;
		avz_v[i].y = y;
		avz_v[i].an = AVV_AN;
		avz_v[i].al = h;
		avz_v[i].cx = avz_v[i].x + AVV_AN - 26;
		avz_v[i].cy = y + 8;
		avz_v[i].bal = u + 10;
		avz_v[i].by = y + h - 10 - avz_v[i].bal;
		bx = avz_v[i].x + 56;
		for (j = 0; j < 2; j++) {
			avz_v[i].ban[j] = a->boton[j][0] ? lz_ui_ancho_negrita(a->boton[j]) + 28 : 0;
			avz_v[i].bx[j] = bx;
			bx += avz_v[i].ban[j] + 8;
		}
		y -= 8;
		avz_n_vistas++;
	}
	avz_mas = n - avz_n_vistas;
	if (avz_mas > 0)
		y -= lz_ui_alto() + 6;
	avz_y0 = y;
	avz_x0 = AN - AVV_AN - 10;
}

static void avz_dana(void)
{
	int y0 = avz_y0;

	if (avz_n_vistas || y0 < AL)
		dana(AN - AVV_AN - 20, y0 - 10, AVV_AN + 20, AL - BARRA - y0 + 10);
	avz_coloca();
	if (avz_n_vistas)
		dana(AN - AVV_AN - 20, avz_y0 - 10, AVV_AN + 20, AL - BARRA - avz_y0 + 10);
}

static void avz_lanza_fondo(void)
{
	/* los programas de fondo del que entra (como él, con lanza): solo si
	 * los hay y si tiene algo que vigilar */
	char casa[160], r[260];

	if (sesion >= 0)
		fmt(casa, sizeof casa, "/casa/%s", ses.nombre);
	else
		copia(casa, getenv("HOME") ? getenv("HOME") : "", sizeof casa);
	if (!casa[0])
		return;
	fmt(r, sizeof r, "%s/.config/correo/CUENTAS.INI", casa);
	if (access("/CORREO", X_OK) == 0 && access(r, F_OK) == 0)
		lanza("/CORREO=--bandeja");
	fmt(r, sizeof r, "%s/.config/agenda", casa);
	if (access("/AGENDA", X_OK) == 0 && access(r, F_OK) == 0)
		lanza("/AGENDA=--vigia");
}

static void avisos_mira(void)
{
	time_t ahora = time(NULL);
	int i, cambia = 0;

	if (!avz)
		avisos_inicia();
	if (avz == MAP_FAILED)
		return;
	if (entrada)
		avz_arrancado = -2;
	else if (avz_arrancado != sesion) {
		avz_arrancado = sesion;
		avz_lanza_fondo();
	}
	if (avz->cambio != avz_visto) {
		int nuevos = 0;

		avz_visto = avz->cambio;
		hv_toma(&avz->cerrojo);
		for (i = 0; i < AV_MAX; i++) {
			av_aviso *a = &avz->a[i];

			if (a->estado == AV_NUEVO) {
				avz_sanea(a);
				a->estado = AV_VISTO;
				avz_hasta[i] = a->fijo ? 0 : ahora + 8;
				if (avz_es_suyo(a)) {
					nuevos++;
					di("aviso de %s (proceso %d): «%s» — «%s»%s", a->programa, a->pid, a->titulo, a->texto, a->fijo ? " (fijo)" : "");
				}
			}
		}
		hv_suelta(&avz->cerrojo);
		if (nuevos && !avz->no_molestar)
			suena("AVISO.WAV");
		cambia = 1;
	}
	for (i = 0; i < avz_n_vistas; i++)
		if (avz_hasta[avz_v[i].k] && ahora >= avz_hasta[avz_v[i].k])
			cambia = 1;
	if (cambia)
		avz_dana();
}

static void avisos_pinta(void)
{
	int i, j;
	u32 fondo = 0xFFFFFF, borde = 0x767F8C, tinta = 0x1A212B, gris = 0x5D6876, acento = 0x1F5FC4;

	if (!avz || avz == MAP_FAILED || entrada)
		return;
	hv_toma(&avz->cerrojo);
	for (i = 0; i < avz_n_vistas; i++)
		avz_sanea(&avz->a[avz_v[i].k]);
	hv_suelta(&avz->cerrojo);
	for (i = 0; i < avz_n_vistas; i++) {
		av_aviso *a = &avz->a[avz_v[i].k];
		int x = avz_v[i].x, y = avz_v[i].y, an = avz_v[i].an, al = avz_v[i].al, u = lz_ui_alto(), ty;
		char r1[200], r2[200];

		for (j = 5; j >= 1; j--)
			lz_rect_a(&L, x - j + 2, y - j + 4, an + 2 * j - 4 + 2, al + 2 * j - 4 + 2, 0x000000, 14);
		lz_redondeado(&L, x, y, an, al, 10, fondo);
		lz_marco_redondeado(&L, x, y, an, al, 10, borde);
		lz_rect(&L, x + 1, y + 10, 4, al - 20, acento);
		avz_icono((int)a->icono, x + 16, y + 16, 26, acento);
		ty = y + 12 + lz_ui_base();
		lz_ui(&L, x + 56, ty, a->programa, gris);
		ty += u + 2;
		avz_renglones(a->titulo, an - 56 - 34, r1, r2, sizeof r1);
		lz_ui_negrita(&L, x + 56, ty, r1, tinta);
		ty += u + 4;
		if (a->texto[0]) {
			avz_renglones(a->texto, an - 56 - 16, r1, r2, sizeof r1);
			lz_ui(&L, x + 56, ty, r1, tinta);
			lz_ui(&L, x + 56, ty + u, r2, tinta);
		}
		/* la «×» (dos rayas) */
		avz_ln(&L, avz_v[i].cx + 4, avz_v[i].cy + 4, avz_v[i].cx + 14, avz_v[i].cy + 14, 2, tinta);
		avz_ln(&L, avz_v[i].cx + 14, avz_v[i].cy + 4, avz_v[i].cx + 4, avz_v[i].cy + 14, 2, tinta);
		for (j = 0; j < 2; j++) {
			int bx = avz_v[i].bx[j], by = avz_v[i].by;

			if (!avz_v[i].ban[j])
				continue;
			lz_redondeado(&L, bx, by, avz_v[i].ban[j], avz_v[i].bal, 6, j == 0 ? acento : 0xFBFCFD);
			lz_marco_redondeado(&L, bx, by, avz_v[i].ban[j], avz_v[i].bal, 6, j == 0 ? acento : borde);
			lz_ui_negrita(&L, bx + 14, by + (avz_v[i].bal - u) / 2 + lz_ui_base(), a->boton[j], j == 0 ? 0xFFFFFF : tinta);
		}
	}
	if (avz_mas > 0 && avz_n_vistas) {
		char t[60];
		int w;

		fmt(t, sizeof t, "+%d más", avz_mas);
		w = lz_ui_ancho_negrita(t) + 20;
		lz_redondeado(&L, AN - 10 - w, avz_y0, w, lz_ui_alto() + 4, 8, 0x2C3946);
		lz_ui_negrita(&L, AN - w, avz_y0 + 2 + lz_ui_base(), t, 0xFFFFFF);
	}
}

/* lo que se puede lanzar desde un aviso: solo los programas de la casa (la
 * memoria de los avisos la puede escribir cualquier programa: que no pueda
 * hacer que se arranque otra cosa, como ADMIN o INSTALAR, con un clic) */
static int avz_vale_orden(const char *o)
{
	/* los programas, sin nada detrás; y las dos órdenes de los avisos de la
	 * Agenda (posponer y hecho: números y letras de un UID). Nada más: así
	 * un aviso no puede hacer que se importe una autoridad (--importa) ni
	 * se abra un archivo cualquiera */
	static const char *const vale[] = { "/CORREO", "/AGENDA", "/PLUMA", "/CUENTAS", "/NOTAS", "/NAVEGADOR", "/REDWIFI" };
	unsigned i;
	const char *p;

	for (i = 0; i < sizeof vale / sizeof vale[0]; i++)
		if (!strcmp(o, vale[i]))
			return 1;
	if (strncmp(o, "/AGENDA=--pospon=", 17) && strncmp(o, "/AGENDA=--hecho=", 16))
		return 0;
	for (p = strchr(o + 9, '=') + 1; *p; p++)
		if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '-' || *p == '_' ||
		      *p == '.' || *p == '@' || *p == '='))
			return 0;
	return 1;
}

/* las cadenas de un aviso, acabadas en su sitio (las escribe cualquiera) */
static void avz_sanea(av_aviso *a)
{
	int j;

	a->programa[sizeof a->programa - 1] = 0;
	a->clave[sizeof a->clave - 1] = 0;
	a->titulo[sizeof a->titulo - 1] = 0;
	a->texto[sizeof a->texto - 1] = 0;
	for (j = 0; j < 2; j++)
		a->boton[j][sizeof a->boton[j] - 1] = 0;
	for (j = 0; j < 3; j++)
		a->orden[j][sizeof a->orden[j] - 1] = 0;
}

static int avisos_pulsa(int x, int y)
{
	int i, j;

	if (!avz || avz == MAP_FAILED || entrada)
		return 0;
	for (i = 0; i < avz_n_vistas; i++) {
		av_aviso *a = &avz->a[avz_v[i].k];
		const char *orden = NULL;
		char copia_o[200], tit[96];

		if (x < avz_v[i].x || x >= avz_v[i].x + avz_v[i].an || y < avz_v[i].y || y >= avz_v[i].y + avz_v[i].al)
			continue;
		if (x >= avz_v[i].cx - 4 && x < avz_v[i].cx + 22 && y >= avz_v[i].cy - 4 && y < avz_v[i].cy + 22) {
			di("aviso «%s»: quitado", a->titulo);
		} else {
			for (j = 0; j < 2; j++)
				if (avz_v[i].ban[j] && x >= avz_v[i].bx[j] && x < avz_v[i].bx[j] + avz_v[i].ban[j] && y >= avz_v[i].by &&
				    y < avz_v[i].by + avz_v[i].bal)
					break;
			orden = j < 2 ? a->orden[j] : a->orden[2];
			di("aviso «%s»: %s%s%s", a->titulo, j < 2 ? "el botón «" : "un clic", j < 2 ? a->boton[j] : "", j < 2 ? "»" : "");
		}
		/* la orden, copiada con el cerrojo (y luego se mira y se lanza la copia) */
		hv_toma(&avz->cerrojo);
		avz_sanea(a);
		copia(copia_o, orden ? orden : "", sizeof copia_o);
		copia(tit, a->titulo, sizeof tit);
		a->estado = AV_QUITADO;
		hv_suelta(&avz->cerrojo);
		if (copia_o[0] && avz_vale_orden(copia_o))
			lanza(copia_o);
		else if (copia_o[0])
			di("aviso «%s»: «%s» no se lanza (no es una orden de las de los avisos)", tit, copia_o);
		avz_dana();
		return 1;
	}
	return 0;
}
