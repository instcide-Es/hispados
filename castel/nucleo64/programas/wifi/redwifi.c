/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/wifi/redwifi.c - Hispa-64, etapa 13: REDWIFI, la
 * ventana del Wi-Fi (docs/64/HISPA-64.md, sección 30), con la capa «so» de
 * la oficina (como NOTAS). La abre VENTANAS (el icono del Wi-Fi de la barra
 * o Inicio › «Wi-Fi»). Le pide todo al servicio WIFID por la llamada 610:
 *  - arriba, cómo está: conectado a qué red, la señal y la IP de wlan0, o
 *    lo último que ha dicho el servicio (la contraseña mal, falta el
 *    firmware...);
 *  - la lista de las redes que se ven (la de más señal arriba): el nombre,
 *    con candado o abierta, las barras, si es la conectada o una recordada;
 *  - debajo, la contraseña (se ve con puntos; con «Ver», en claro), «Conectar
 *    sola» y «Recordar la red», y los botones Buscar, Conectar, Desconectar
 *    y Olvidar.
 * Las teclas: arriba y abajo eligen, Intro conecta, lo que se escribe va a la
 * contraseña (con la ñ, @, € y \ del teclado español), F5 busca, Esc sale.
 */
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"
#include "wifi64.h"

#define AN_V 560
#define AL_V 470
#define FILA 30
#define LISTA_Y 64
#define N_FILAS 8

static lienzo L;
static int v, sucio = 1;
static struct w_estado_ui est;
static int hay_est, sin_serv;
static struct w_red_ui redes[64];
static int n_redes, sel = -1, arriba_;
static char clave[72];
static int n_clave, ver_clave, sola = 1, recordar = 1;
static char aviso[200], ip[32];
static u32 t_estado, t_lista;

struct boton { int x, y, an, al; const char *t; };
static struct boton b_buscar, b_conectar, b_desconectar, b_olvidar, b_ver, c_sola, c_recordar;

static void avisa(const char *t)
{
	copia(aviso, t, sizeof aviso);
	dice("REDWIFI: %s", t);
	sucio = 1;
}

static void lee_ip(void)
{
	struct ifreq q;
	int s = socket(AF_INET, SOCK_DGRAM, 0);

	ip[0] = 0;
	if (s < 0)
		return;
	memset(&q, 0, sizeof q);
	copia(q.ifr_name, "wlan0", sizeof q.ifr_name);
	if (ioctl(s, SIOCGIFADDR, &q) == 0) {
		struct sockaddr_in *a = (struct sockaddr_in *)&q.ifr_addr;
		if (a->sin_addr.s_addr)
			copia(ip, inet_ntoa(a->sin_addr), sizeof ip);
	}
	close(s);
}

static void lee_estado(void)
{
	unsigned n;
	long r = hw_pide(WO_ESTADO, NULL, 0, NULL, 0, &est, sizeof est, &n);

	hay_est = r >= 0;
	sin_serv = r == -19;
	lee_ip();
	sucio = 1;
}

static const char *seg_txt(unsigned s);

static void lee_lista(void)
{
	unsigned n;
	char nombre[40] = "";
	long r, k;

	if (sel >= 0 && sel < n_redes)
		fmt(nombre, sizeof nombre, "%.*s", (int)redes[sel].ssid_n, redes[sel].ssid);
	r = hw_pide(WO_REDES, NULL, 0, NULL, 0, redes, sizeof redes, &n);
	n_redes = r > 0 ? (int)(r < (long)(n / sizeof redes[0]) ? r : (long)(n / sizeof redes[0])) : 0;
	/* la que estaba elegida, otra vez (la lista se ordena por la señal) */
	sel = n_redes ? 0 : -1;
	for (k = 0; k < n_redes; k++)
		if (nombre[0] && largo(nombre) == redes[k].ssid_n && !memcmp(nombre, redes[k].ssid, redes[k].ssid_n))
			sel = (int)k;
	/* (para las pruebas: la lista, si ha cambiado, por la salida) */
	{
		static char dicha[600];
		char t[600];
		int q = 0;
		for (k = 0; k < n_redes && q < 500; k++)
			q += fmt(t + q, sizeof t - q, "%s%ld «%.*s» %s", k ? ", " : "", k + 1, (int)redes[k].ssid_n, redes[k].ssid, seg_txt(redes[k].seguridad));
		t[q] = 0;
		if (strcmp(t, dicha)) {
			copia(dicha, t, sizeof dicha);
			dice("REDWIFI: la lista: %s", n_redes ? t : "(vacía)");
		}
	}
	sucio = 1;
}

static void buscar(void)
{
	long r = hw_pide(WO_BUSCAR, NULL, 0, NULL, 0, NULL, 0, NULL);

	if (r == -19)
		avisa("no hay servicio Wi-Fi en este equipo");
	else if (r == W_R_SIN_RADIO)
		avisa("no hay radio");
	else
		avisa("buscando redes...");
	t_lista = so_tics() + so_hz() * 3;
}

static const char *seg_txt(unsigned s)
{
	return s == WS_ABIERTA ? "abierta" : s == WS_WPA2 || s == WS_WPA2_TKIP ? "WPA2" : s == WS_WEP ? "WEP (no se admite)" :
	       s == WS_WPA ? "WPA (no se admite)" : "no se admite";
}

static void conectar(void)
{
	static const char *mal[] = { "", "esta red pide contraseña: escríbala abajo", "esta red usa una seguridad que no se admite",
		"esa red ya no se ve: busque otra vez", "no hay radio", "la contraseña de WPA2 tiene de 8 a 63 letras",
		"hay una red abierta con el nombre de una WPA2 recordada: puede ser falsa y no se usa" };
	struct w_red_ui *r;
	char d[120];
	unsigned cab[3];
	long x;
	char t[200];

	if (sel < 0 || sel >= n_redes) {
		avisa("elija una red de la lista");
		return;
	}
	r = &redes[sel];
	memcpy(d, r->ssid, r->ssid_n);
	memcpy(d + r->ssid_n, clave, n_clave);
	cab[0] = r->ssid_n;
	cab[1] = n_clave;
	cab[2] = (sola ? 1 : 0) | (recordar ? 0 : 2) | ((r->seguridad + 1) << 8);
	x = hw_pide(WO_CONECTAR, cab, 3, d, r->ssid_n + n_clave, NULL, 0, NULL);
	memset(d, 0, sizeof d);
	if (x == W_R_BIEN) {
		fmt(t, sizeof t, "conectando con «%.*s»...", (int)r->ssid_n, r->ssid);
		avisa(t);
		memset(clave, 0, sizeof clave);
		n_clave = 0;
	} else if (x < 0) {
		avisa(x == -19 ? "no hay servicio Wi-Fi" : "el servicio Wi-Fi no contesta");
	} else {
		avisa(x < 7 ? mal[x] : "no se puede conectar");
	}
	t_estado = so_tics();
}

static void desconectar(void)
{
	hw_pide(WO_DESCONECTAR, NULL, 0, NULL, 0, NULL, 0, NULL);
	avisa("desconectado (no se conecta sola hasta que se pida)");
	t_estado = so_tics();
}

static void olvidar(void)
{
	char t[200];
	long x;

	if (sel < 0 || sel >= n_redes)
		return;
	x = hw_pide(WO_OLVIDAR, NULL, 0, redes[sel].ssid, redes[sel].ssid_n, NULL, 0, NULL);
	fmt(t, sizeof t, x == 0 ? "«%.*s», olvidada" : "«%.*s» no estaba recordada", (int)redes[sel].ssid_n, redes[sel].ssid);
	avisa(t);
	t_lista = so_tics();
}

static int dentro(const struct boton *b, int x, int y)
{
	return x >= b->x && x < b->x + b->an && y >= b->y && y < b->y + b->al;
}

static void boton(struct boton *b, int x, int y, const char *t, int activo)
{
	b->x = x;
	b->y = y;
	b->an = lz_ui_ancho(t) + 24;
	b->al = 28;
	b->t = t;
	lz_redondeado(&L, x, y, b->an, b->al, 5, activo ? 0xE8ECF2 : 0xF4F5F7);
	lz_marco_redondeado(&L, x, y, b->an, b->al, 5, activo ? 0x8A94A2 : 0xC8CCD2);
	lz_ui(&L, x + 12, y + 19, t, activo ? 0x1A1E24 : 0x9AA0A8);
}

static void casilla(struct boton *b, int x, int y, const char *t, int marcada)
{
	b->x = x;
	b->y = y;
	b->an = 20 + lz_ui_ancho(t);
	b->al = 20;
	lz_rect(&L, x, y + 3, 14, 14, 0xFFFFFF);
	lz_marco(&L, x, y + 3, 14, 14, 0x6A7480);
	if (marcada) {
		/* (lz_linea, en dieciseisavos de punto) */
		lz_linea(&L, (x + 3) * 16, (y + 10) * 16, (x + 6) * 16, (y + 14) * 16, 32, 0x1E6FD0);
		lz_linea(&L, (x + 6) * 16, (y + 14) * 16, (x + 12) * 16, (y + 6) * 16, 32, 0x1E6FD0);
	}
	lz_ui(&L, x + 20, y + 15, t, 0x1A1E24);
}

/* las barras de la señal: 4 rayitas de alto creciente */
static void barras(int x, int y, int senal, u32 c)
{
	int b = senal >= -55 ? 4 : senal >= -67 ? 3 : senal >= -75 ? 2 : 1, k;

	for (k = 0; k < 4; k++)
		lz_rect(&L, x + k * 5, y + 12 - (k + 1) * 3, 3, (k + 1) * 3, k < b ? c : 0xD0D4DA);
}

static void pinta(void)
{
	char t[300];
	int k, y;

	lz_sin_recorte(&L);
	lz_rect(&L, 0, 0, L.an, L.al, 0xF7F8FA);
	/* arriba: cómo está */
	if (sin_serv)
		copia(t, "Este equipo no tiene una tarjeta Wi-Fi de las que sabe llevar Hispa-64.", sizeof t);
	else if (!hay_est)
		copia(t, "El servicio Wi-Fi no contesta.", sizeof t);
	else if (!est.radio)
		fmt(t, sizeof t, "%s: la radio no está en marcha", est.tarjeta);
	else if (est.calculando)
		fmt(t, sizeof t, "Preparando la clave de «%.*s»...", (int)est.ssid_n, est.ssid);
	else if (est.estado == WE_CONECTADO)
		fmt(t, sizeof t, "Conectado a «%.*s» (%s), canal %u, %d dBm%s%s", (int)est.ssid_n, est.ssid, seg_txt(est.seguridad),
		    est.canal, est.senal, ip[0] ? " · IP " : " · sin IP aún", ip);
	else if (est.estado != WE_PARADO)
		fmt(t, sizeof t, "Conectando con «%.*s»...", (int)est.ssid_n, est.ssid);
	else
		fmt(t, sizeof t, "Sin conectar · %s", est.tarjeta);
	lz_ui_negrita(&L, 14, 24, t, 0x1A1E24);
	if (hay_est && est.aviso[0])
		lz_ui(&L, 14, 46, est.aviso, est.estado == WE_CONECTADO ? 0x2A6A30 : 0x8A4A10);
	/* la lista */
	lz_rect(&L, 10, LISTA_Y - 4, L.an - 20, N_FILAS * FILA + 8, 0xFFFFFF);
	lz_marco(&L, 10, LISTA_Y - 4, L.an - 20, N_FILAS * FILA + 8, 0xB8BEC6);
	if (!n_redes)
		lz_ui(&L, 24, LISTA_Y + 20, hay_est && est.barriendo ? "Buscando redes..." : "No se ve ninguna red: pulse «Buscar».", 0x6A7480);
	for (k = 0; k < N_FILAS && arriba_ + k < n_redes; k++) {
		struct w_red_ui *r = &redes[arriba_ + k];
		int yy = LISTA_Y + k * FILA;
		u32 c = 0x1A1E24;
		if (arriba_ + k == sel) {
			lz_rect(&L, 12, yy, L.an - 24, FILA, 0x2F6FD0);
			c = 0xFFFFFF;
		}
		fmt(t, sizeof t, "%.*s", (int)r->ssid_n, r->ssid);
		if (!r->ssid_n)
			copia(t, "(red sin nombre)", sizeof t);
		lz_ui_negrita(&L, 22, yy + 20, t, c);
		fmt(t, sizeof t, "%s%s%s", seg_txt(r->seguridad), (r->marcas & WR_CONECTADA) ? " · conectada" : "",
		    (r->marcas & WR_RECORDADA) ? ((r->marcas & WR_AUTO) ? " · recordada, sola" : " · recordada") : "");
		{
			lienzo b = L;	/* (sin pisar las barras) */
			if (b.rx1 > L.an - 56)
				b.rx1 = L.an - 56;
			lz_ui(&b, 240, yy + 20, t, arriba_ + k == sel ? 0xE8F0FF : 0x5A6470);
		}
		barras(L.an - 48, yy + 9, r->senal, arriba_ + k == sel ? 0xFFFFFF : 0x2A8A40);
	}
	/* abajo: la contraseña, las casillas y los botones */
	y = LISTA_Y + N_FILAS * FILA + 16;
	lz_ui(&L, 14, y + 18, "Contraseña:", 0x1A1E24);
	lz_rect(&L, 100, y, 300, 26, 0xFFFFFF);
	lz_marco(&L, 100, y, 300, 26, 0x6A7480);
	if (ver_clave) {
		copia(t, clave, sizeof t);
	} else {
		int i, n = 0;
		for (i = 0; i < n_clave && n < (int)sizeof t - 4; i++)
			if ((clave[i] & 0xC0) != 0x80) {
				memcpy(t + n, "\xE2\x80\xA2", 3);	/* • */
				n += 3;
			}
		t[n] = 0;
	}
	lz_ui(&L, 106, y + 18, t, 0x1A1E24);
	lz_rect(&L, 106 + lz_ui_ancho(t) + 1, y + 5, 2, 16, 0x1A1E24);
	boton(&b_ver, 410, y - 1, ver_clave ? "Ocultar" : "Ver", 1);
	casilla(&c_sola, 14, y + 34, "Conectar sola", sola);
	casilla(&c_recordar, 170, y + 34, "Recordar la red", recordar);
	y += 66;
	boton(&b_buscar, 14, y, "Buscar", 1);
	boton(&b_conectar, b_buscar.x + b_buscar.an + 10, y, "Conectar", sel >= 0);
	boton(&b_desconectar, b_conectar.x + b_conectar.an + 10, y, "Desconectar", hay_est && est.estado != WE_PARADO);
	boton(&b_olvidar, b_desconectar.x + b_desconectar.an + 10, y, "Olvidar", sel >= 0 && (redes[sel].marcas & WR_RECORDADA));
	lz_ui(&L, 14, L.al - 10, aviso, 0x3A4450);
	so_mapa(v, 0, 0, L.an, L.al, L.p, L.paso);
	sucio = 0;
}

static void mete_letra(u32 t)
{
	char u[5];
	int n = 0;

	if (t < 0x80) {
		u[n++] = (char)t;
	} else if (t < 0x800) {
		u[n++] = (char)(0xC0 | (t >> 6));
		u[n++] = (char)(0x80 | (t & 63));
	} else if (t < 0x10000) {
		u[n++] = (char)(0xE0 | (t >> 12));
		u[n++] = (char)(0x80 | ((t >> 6) & 63));
		u[n++] = (char)(0x80 | (t & 63));
	} else {
		return;
	}
	if (n_clave + n > 63)
		return;
	memcpy(clave + n_clave, u, n);
	n_clave += n;
	clave[n_clave] = 0;
}

static void tecla(so_suceso *s)
{
	u32 t = s->tecla;

	if (t == SO_ESC) {
		v = -v;
		return;
	}
	if (t == SO_INTRO) {
		conectar();
	} else if (t == SO_T_ARRIBA) {
		if (sel > 0)
			sel--;
		if (sel < arriba_)
			arriba_ = sel;
	} else if (t == SO_T_ABAJO) {
		if (sel + 1 < n_redes)
			sel++;
		if (sel >= arriba_ + N_FILAS)
			arriba_ = sel - N_FILAS + 1;
	} else if (t == SO_RETROCESO) {
		while (n_clave > 0 && (clave[n_clave - 1] & 0xC0) == 0x80)
			n_clave--;
		if (n_clave > 0)
			n_clave--;
		clave[n_clave] = 0;
	} else if (t == SO_T_F5) {
		buscar();
	} else if (t >= 32 && t < SO_T_BASE && !(s->mods & SO_CON_CONTROL)) {
		mete_letra(t);
	} else {
		return;
	}
	sucio = 1;
}

static void clic(so_suceso *s)
{
	int x = s->x, y = s->y;

	if (y >= LISTA_Y && y < LISTA_Y + N_FILAS * FILA && x > 10 && x < L.an - 10) {
		int k = arriba_ + (y - LISTA_Y) / FILA;
		if (k < n_redes) {
			sel = k;
			if (s->veces >= 2)
				conectar();
		}
	} else if (dentro(&b_buscar, x, y)) {
		buscar();
	} else if (dentro(&b_conectar, x, y)) {
		conectar();
	} else if (dentro(&b_desconectar, x, y)) {
		desconectar();
	} else if (dentro(&b_olvidar, x, y)) {
		olvidar();
	} else if (dentro(&b_ver, x, y)) {
		ver_clave = !ver_clave;
	} else if (dentro(&c_sola, x, y)) {
		sola = !sola;
	} else if (dentro(&c_recordar, x, y)) {
		recordar = !recordar;
	}
	sucio = 1;
}

int ofi_principal(const char *args)
{
	so_suceso s;
	int visto = -1;
	static char aviso_dicho[160];

	letras_inicia();
	v = so_ventana("Wi-Fi", AN_V, AL_V);
	if (!v)
		return 1;
	if (!lz_nuevo(&L, AN_V, AL_V))
		return 1;
	so_centra(v);
	lee_estado();
	lee_lista();
	if (!n_redes && hay_est && est.radio)
		buscar();
	dice("REDWIFI: lista (%d redes; %s)", n_redes, sin_serv ? "sin servicio" : hay_est ? est.tarjeta : "el servicio no contesta");
	while (v > 0) {
		u32 ahora = so_tics();
		if ((int)(ahora - t_estado) >= 0) {
			lee_estado();
			t_estado = ahora + so_hz();
			if (hay_est && strcmp(est.aviso, aviso_dicho)) {
				copia(aviso_dicho, est.aviso, sizeof aviso_dicho);
				if (aviso_dicho[0])
					dice("REDWIFI: el servicio dice: %s", aviso_dicho);
			}
			if (hay_est && (int)est.estado != visto) {
				if (est.estado == WE_CONECTADO) {
					char t[120];
					fmt(t, sizeof t, "conectado a «%.*s»", (int)est.ssid_n, est.ssid);
					avisa(t);
				}
				visto = est.estado;
				t_lista = ahora;
			}
		}
		if ((int)(ahora - t_lista) >= 0) {
			lee_lista();
			t_lista = ahora + so_hz() * (hay_est && est.barriendo ? 1 : 5);
		}
		if (sucio)
			pinta();
		if (!so_lee_suceso(v, &s, 0)) {
			so_duerme(so_hz() / 20 ? so_hz() / 20 : 1);
			continue;
		}
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA: clic(&s); break;
		case SO_RUEDA:
			arriba_ -= s.pasos;
			if (arriba_ > n_redes - N_FILAS)
				arriba_ = n_redes - N_FILAS;
			if (arriba_ < 0)
				arriba_ = 0;
			sucio = 1;
			break;
		case SO_FOCO: sucio = 1; break;
		case SO_CERRAR:
		case SO_SALE: v = -v; break;
		}
	}
	memset(clave, 0, sizeof clave);
	so_cierra_ventana(-v);
	dice("REDWIFI: fuera");
	return 0;
}
