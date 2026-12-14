/* prueba.c - (BLUETOOTH) la pila de BT.BIN (castel/nucleo32/bt/: hci.c,
 * l2cap.c, intel.c, claves.c) en Linux, contra el modelo de adaptador y
 * aparatos de tests/bt/modelo.c: buscar (BR/EDR y BLE, con el nombre por
 * EIR y preguntado), emparejar con SSP (el código tecleado en el teclado,
 * Just Works con el ratón, la comparación numérica con el teléfono; y mal:
 * el código equivocado y el «no»), con el PIN de antes, SDP, HID (el
 * protocolo de arranque del teclado y el de informes del ratón, con su
 * descriptor), lo que teclea y lo que mueve, BT.INI (y uno cambiado a
 * mano), reconectar al «arrancar otra vez» (el aparato que se despierta y
 * el que se llama), olvidar; y los Intel: el 0A2A sin parche y con uno, y
 * el 0AAA en su cargador, con su firmware (de mentira) y sin él.
 *   build/bt_prueba [CARPETA]     (CARPETA: donde dejar los firmwares de mentira)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <strings.h>
#include "bt.h"
#include "modelo.h"
#include "h5_sim.h"

int claves_texto(char *t, int cabe, const u8 llv[16], int encendido);
int claves_lee(const char *t, const u8 llv[16], int *encendido);

static u32 reloj;
static int fallos, compr, guardados, estados;
static const char *carpeta_fw = "/tmp";
static char ultimo_log[400];
static char reg_todo[65536];
static int reg_n;
static const char *bt_registro_texto(void) { return reg_todo; }

/* ================================================= lo que pone la plataforma */
u32 bt_tics(void) { return reloj; }

int tr_envia(int clase, const u8 *d, int n)
{
	if (bt.uart)
		return h5_envia(clase, d, n);
	mod_recibe(clase, d, n);
	return n;
}

/* (BT-UART) la UART, con la RTL8723BS de mentira (h5_sim.c) al otro lado */
static u32 ua_baudios = 115200;
static int ua_flujo, ua_reinicios;
int ua_envia(const u8 *d, int n)
{
	h5s_recibe(d, n, ua_baudios);
	return n;
}

int ua_recibe(u8 *d, int cabe, u32 espera)
{
	int n;

	h5s_tic(reloj);
	n = h5s_saca(d, cabe, ua_baudios);
	if (n > 0)
		return n;
	espera &= 0xFFFF;
	reloj += espera ? espera : 1;
	h5s_tic(reloj);
	return h5s_saca(d, cabe, ua_baudios);
}

int ua_velocidad(u32 b, int f)
{
	ua_baudios = b, ua_flujo = f;
	return 0;
}

static int ua_no_apaga;	/* (BT-REINICIO) las patillas no apagan el chip (reinicio en caliente) */
int ua_reinicia(void)
{
	ua_baudios = 115200, ua_flujo = 0;
	ua_reinicios++;
	if (!ua_no_apaga)
		h5s_reinicia();
	return 0;
}

int tr_recibe(u8 *d, int cabe, int *de, u32 espera)
{
	int n;

	if (bt.uart)
		return h5_recibe(d, cabe, de, espera);

	mod_tic(reloj);
	n = mod_saca(d, cabe, de, 16, 64);
	if (n > 0)
		return n;
	espera &= 0xFFFF;
	reloj += espera ? espera : 0;
	if (!espera)
		reloj++;
	mod_tic(reloj);
	return mod_saca(d, cabe, de, 16, 64);
}

void bt_log(const char *f, ...)
{
	va_list va;

	va_start(va, f);
	vsnprintf(ultimo_log, sizeof ultimo_log, f, va);
	{
		/* (todo el registro, para buscar en él: el último trozo) */
		int l = strlen(ultimo_log);
		if (reg_n + l >= (int)sizeof reg_todo - 1)
			reg_n = 0;
		memcpy(reg_todo + reg_n, ultimo_log, l + 1);
		reg_n += l;
	}
	va_end(va);
	printf("bt: %s", ultimo_log);
}

int bt_firmware(const char *nombre, u8 *d, u32 cabe)
{
	char r[512];
	FILE *f;
	int n;

	snprintf(r, sizeof r, "%s/%s", carpeta_fw, nombre);
	if (!(f = fopen(r, "rb"))) {
		bt_log("Firmware %s: no está (mirado en %s/)\n", nombre, carpeta_fw);
		return -1;
	}
	n = fread(d, 1, cabe, f);
	fclose(f);
	return n;
}

/* (BT-REINICIO) como el de servicio.c: por el nombre y, si no, cualquiera de
 * su extensión que «vale» dé por bueno (los nombres cortos de INSTALAR) */
static int fw_por_contenido;
int bt_firmware_vale(const char *nombre, u8 *d, u32 cabe, int (*vale)(const u8 *, int))
{
	const char *ext = strrchr(nombre, '.');
	char r[1024];
	struct dirent *e;
	DIR *c;
	FILE *f;
	int n = bt_firmware(nombre, d, cabe), l;

	if (n >= 0 && (!vale || vale(d, n)))
		return n;
	if (!vale || !ext || !(c = opendir(carpeta_fw)))
		return -1;
	while ((e = readdir(c))) {
		l = strlen(e->d_name);
		if (l < 5 || strcasecmp(e->d_name + l - 4, ext))
			continue;
		snprintf(r, sizeof r, "%s/%s", carpeta_fw, e->d_name);
		if (!(f = fopen(r, "rb")))
			continue;
		n = fread(d, 1, cabe, f);
		fclose(f);
		if (vale(d, n)) {
			bt_log("Firmware %s: %s, reconocido por lo que lleva\n", nombre, r);
			fw_por_contenido++;
			closedir(c);
			return n;
		}
	}
	closedir(c);
	return -1;
}

/* lo que el núcleo recibe para los teclados y los ratones */
static int hid_altas[4], hid_clase[4], hid_n;
static u8 hid_ult[4][16];	/* (los 16 primeros) */
static int hid_ult_n[4], hid_desc_n[4];
static char hid_nombre[4][48];	/* (MANDOS-1) quién es (HID_NOMBRE) */

void bt_hid(int op, int r, int clase, const u8 *d, int n)
{
	if (r < 0 || r > 3) {
		printf("prueba: HID con la ranura %d\n", r);
		fallos++;
		return;
	}
	if (op == HID_ALTA) {
		hid_altas[r]++;
		hid_clase[r] = clase;
		hid_desc_n[r] = n;
		printf("prueba: HID alta %d (%s, descriptor de %d)\n", r, clase == HID_TECLADO ? "teclado" : clase == HID_MANDO ? "mando" : "ratón", n);
	} else if (op == HID_INFORME) {
		hid_n++;
		memcpy(hid_ult[r], d, n > 16 ? 16 : n);
		hid_ult_n[r] = n;
	} else if (op == HID_BAJA) {
		hid_altas[r] = 0;
		printf("prueba: HID baja %d\n", r);
	} else if (op == HID_NOMBRE) {
		snprintf(hid_nombre[r], sizeof hid_nombre[r], "%.*s", n, (const char *)d);
		printf("prueba: HID %d se llama «%s»\n", r, hid_nombre[r]);
	}
}

void bt_azar(void *d, u32 n)
{
	u8 *p = d;

	while (n--)
		*p++ = rand();
}

void bt_guarda(void) { guardados++; }
void bt_a_437(char *d, const u8 *s, int n, int cabe)
{
	int i;

	for (i = 0; i < n && i < cabe - 1; i++)
		d[i] = s[i] < 32 ? '?' : s[i];
	d[i] = 0;
}
void bt_estado_cambia(void) { estados++; }
int bt_antena(u32 v[9]) { return -1; }	/* (sin WIFI.BIN) */

int formatear(char *d, int cabe, const char *p, ...)
{
	va_list va;
	int r;

	va_start(va, p);
	r = vsnprintf(d, cabe, p, va);
	va_end(va);
	return r < cabe ? r : cabe - 1;
}

/* ================================================================ ayudas */
static void mira(int bien, const char *que)
{
	compr++;
	if (bien)
		printf("prueba: BIEN: %s\n", que);
	else {
		fallos++;
		printf("prueba: MAL: %s\n", que);
	}
}

/* da vueltas (hasta «s» segundos de los simulados) hasta que «cond» */
#define HASTA(s, cond) do { u32 _t = reloj; while (!(cond) && reloj - _t < (s) * 100u) bt_vuelta(); } while (0)

static struct aparato *ap(int r)
{
	u8 d[6] = { 0, 0x10, 0xBE, 0xBA, 0xAD, 0xDE };

	d[0] = r + 1;
	d[1] = 0x10 + r;
	return bt_aparato(d, 0);
}

static const u8 *dir_de(int r)
{
	static u8 d[6];

	d[0] = r + 1, d[1] = 0x10 + r, d[2] = 0xBE, d[3] = 0xBA, d[4] = 0xAD, d[5] = 0xDE;
	return d;
}

static void reinicia_pila(void)
{
	memset(aparatos, 0, sizeof aparatos);
	memset(&bt, 0, sizeof bt);
	strcpy(bt.nombre, "Hispa-Pentium (prueba)");
}

static int arranca(int clase)
{
	mod_inicia(clase, carpeta_fw);
	reinicia_pila();
	return bt_arranca(mod_vid(), mod_pid());
}

/* =============================================================== pruebas */
static void prueba_generico(void)
{
	struct aparato *a;
	char ini[16384];
	u8 llv[16] = "llave de prueba";
	int enc = 0, n;

	printf("== el adaptador genérico (0A12:0001) y los aparatos ==\n");
	mira(arranca(MOD_GENERICO) == 0 && bt.listo, "arranca: reset, versión, dirección, lo que sabe, los sucesos, SSP");
	mira(bt.dir[0] == 0x21 && bt.dir[5] == 0x22 && bt.acl_mtu == 310 && bt.acl_max == 10, "la dirección y el tamaño de los ACL");
	mira(bt.rasgos[6] & 0x08 && bt.rasgos[4] & 0x40, "sabe SSP y BLE");
	mira(bt_enciende() == 0 && bt.encendido, "encender (se deja conectar)");
	/* buscar: el teclado en modo de emparejar, el ratón, el teléfono, el antiguo y el BLE */
	mod_emparejable(R_TECLADO, 1);
	mod_emparejable(R_RATON, 1);
	mod_emparejable(R_TELEFONO, 1);
	mod_emparejable(R_ANTIGUO, 1);
	mod_emparejable(R_BLE, 1);
	bt_busca();
	mira(bt.buscando, "buscar");
	HASTA(20, !bt.buscando);
	HASTA(5, ap(R_RATON) && ap(R_RATON)->nombre[0]);
	a = ap(R_TECLADO);
	mira(a && a->visto && !strcmp(a->nombre, "Teclado de prueba") && ((a->clase >> 8) & 0x1F) == 5, "visto el teclado, con su nombre por EIR");
	a = ap(R_RATON);
	mira(a && a->visto && !strcmp(a->nombre, "Ratón de prueba"), "visto el ratón, y su nombre preguntado (Remote Name Request)");
	a = ap(R_TELEFONO);
	mira(a && a->visto, "visto el teléfono");
	a = ap(R_BLE);
	mira(a && a->le && a->hid_le && a->aspecto == 0x03C2 && !strcmp(a->nombre, "Ratón BLE"), "visto el ratón BLE (HID por GATT, apariencia de ratón)");
	{
		struct bt_estado e;
		memset(&e, 0, sizeof e);
		bt_lista(&e);
		mira(e.n >= 5, "la lista para la ventana");
	}

	/* el teclado: el código, a teclear en él */
	mira(bt_empareja(dir_de(R_TECLADO)) == 0, "emparejar el teclado: empieza");
	HASTA(10, bt.em == EM_TECLEAR);
	mira(bt.em == EM_TECLEAR && bt.em_codigo >= 100000, "pide teclear el código en el teclado (User Passkey Notification)");
	mira(mod_teclea_codigo(R_TECLADO, bt.em_codigo) == 0, "la persona teclea el código y pulsa Intro");
	HASTA(10, bt.em_tecleados == 6 || bt.em == EM_BIEN);
	HASTA(20, ap(R_TECLADO)->estado == A_LISTO);
	a = ap(R_TECLADO);
	mira(a->emparejado && a->tipo_clave == 5, "emparejado: la clave de enlace guardada");
	mira(a->es_hid && a->boot && a->desc_n == 65 && a->hid_clase == HID_TECLADO, "SDP: es HID, con su descriptor (65 octetos, en dos respuestas) y el protocolo de arranque");
	mira(a->estado == A_LISTO && mod_protocolo(R_TECLADO) == 0, "HID: los dos canales abiertos y el protocolo de arranque puesto");
	mira(mod_tecla(R_TECLADO, 0x02, 0x04) == 0, "el teclado manda Mayús+A");
	HASTA(2, hid_n > 0);
	mira(hid_altas[0] == 1 && hid_clase[0] == HID_TECLADO && hid_ult_n[0] == 8 && hid_ult[0][0] == 0x02 && hid_ult[0][2] == 0x04,
	     "al núcleo: un teclado (la ranura 0) y su informe de 8 octetos (Mayús, A)");
	mod_tecla(R_TECLADO, 0, 0);
	HASTA(2, hid_ult[0][2] == 0);
	mira(hid_ult[0][2] == 0, "y al soltar, el informe vacío");

	/* el ratón: Just Works y su descriptor */
	mira(bt_empareja(dir_de(R_RATON)) == 0, "emparejar el ratón: empieza");
	HASTA(20, ap(R_RATON)->estado == A_LISTO);
	a = ap(R_RATON);
	mira(a->emparejado && a->tipo_clave == 4 && bt.em != EM_TECLEAR && bt.em != EM_COMPARAR, "el ratón, emparejado con Just Works (sin preguntar nada)");
	mira(a->es_hid && !a->boot && a->desc_n == 54 && mod_protocolo(R_RATON) == 1, "el ratón: sin protocolo de arranque: el de informes, con su descriptor");
	mod_mueve(R_RATON, 5, -3, 1, 1);
	HASTA(2, hid_altas[1]);
	HASTA(2, hid_ult_n[1]);
	mira(hid_altas[1] == 1 && hid_clase[1] == HID_RATON && hid_desc_n[1] == 54 && hid_ult_n[1] == 5 && hid_ult[1][0] == 2 && hid_ult[1][1] == 1 &&
	     hid_ult[1][2] == 5 && hid_ult[1][3] == (u8)-3, "al núcleo: un ratón con su descriptor y su informe (el 2: botón, +5, -3, la rueda)");

	/* el teléfono: comparación numérica; primero «no» y luego «sí» */
	bt_empareja(dir_de(R_TELEFONO));
	HASTA(10, bt.em == EM_COMPARAR);
	mira(bt.em == EM_COMPARAR, "el teléfono: pregunta si sale el mismo número (comparación numérica)");
	bt_responde(0);
	mod_acepta(R_TELEFONO, 1);
	HASTA(10, bt.em == EM_MAL);
	mira(bt.em == EM_MAL && !ap(R_TELEFONO)->emparejado, "con «No», no se empareja");
	HASTA(20, bt.em == EM_NADA && ap(R_TELEFONO)->estado == A_NADA);
	mod_emparejable(R_TELEFONO, 1);
	bt_empareja(dir_de(R_TELEFONO));
	HASTA(10, bt.em == EM_COMPARAR);
	bt_responde(1);
	mod_acepta(R_TELEFONO, 1);
	HASTA(20, ap(R_TELEFONO)->estado == A_LISTO);
	a = ap(R_TELEFONO);
	mira(a->emparejado && !a->es_hid, "con «Sí», emparejado; y no es un teclado ni un ratón (no se usa)");

	/* el antiguo: el PIN, a teclear */
	bt_empareja(dir_de(R_ANTIGUO));
	HASTA(10, bt.em == EM_PIN);
	mira(bt.em == EM_PIN && bt.em_codigo >= 100000, "el teclado antiguo: un PIN a teclear en él");
	mod_teclea_codigo(R_ANTIGUO, bt.em_codigo);
	HASTA(20, ap(R_ANTIGUO)->estado == A_LISTO);
	mira(ap(R_ANTIGUO)->emparejado && mod_protocolo(R_ANTIGUO) == 0, "emparejado con el PIN; HID con el de arranque");

	/* lo que se guarda */
	n = claves_texto(ini, sizeof ini, llv, 1);
	mira(n > 0 && strstr(ini, "Encendido=SI") && strstr(ini, "; Teclado de prueba (teclado)") && strstr(ini, "Descriptor=011"),
	     "BT.INI: los emparejados, con su nombre a la vista y su descriptor");
	{
		char h[40];
		int i;
		for (i = 0; i < 16; i++)
			sprintf(h + 2 * i, "%02X", ap(R_TECLADO)->clave[i]);
		mira(!strstr(ini, h), "BT.INI: la clave no está a la vista");
	}

	/* arrancar otra vez: los aparatos, desconectados (el adaptador se reinicia) */
	printf("== arrancar otra vez ==\n");
	mod_inicia(MOD_GENERICO, 0);
	/* (el modelo se ha puesto como nuevo: los aparatos tienen que recordar la clave) */
	reinicia_pila();
	mira(claves_lee(ini, llv, &enc) == 4 && enc, "BT.INI leído: 4 emparejados y encendido");
	mira(bt_arranca(mod_vid(), mod_pid()) == 0 && bt_enciende() == 0, "arranca otra vez");
	printf("prueba: (el modelo se ha olvidado de las claves al rehacerse: se las vuelve a dar)\n");
	return;
}

/* el modelo, como nuevo, no recuerda las claves: esta prueba empareja y
 * reconecta en el mismo modelo, con la pila rehecha (lo que pasa al apagar
 * y encender el equipo: el aparato sigue con su clave) */
static void prueba_reconectar(void)
{
	char ini[16384], malo[16384];
	u8 llv[16] = "llave de prueba", otra[16] = "otra llave mala";
	int enc = 0;
	struct aparato *a;
	char *p;

	printf("== reconectar al arrancar otra vez ==\n");
	arranca(MOD_GENERICO);
	bt_enciende();
	mod_emparejable(R_TECLADO, 1);
	mod_emparejable(R_RATON, 1);
	bt_busca();
	HASTA(20, !bt.buscando);
	bt_empareja(dir_de(R_TECLADO));
	HASTA(10, bt.em == EM_TECLEAR);
	mod_teclea_codigo(R_TECLADO, bt.em_codigo);
	HASTA(20, ap(R_TECLADO)->estado == A_LISTO);
	bt_empareja(dir_de(R_RATON));
	HASTA(20, ap(R_RATON)->estado == A_LISTO);
	mira(ap(R_TECLADO)->estado == A_LISTO && ap(R_RATON)->estado == A_LISTO, "emparejados el teclado y el ratón");
	claves_texto(ini, sizeof ini, llv, 1);
	/* «apagar»: se cortan las conexiones (el modelo sigue, con los aparatos y sus claves) */
	bt_apaga();
	mira(!mod_conectado(R_TECLADO) && !mod_conectado(R_RATON), "apagar: se desconectan");
	memset(hid_altas, 0, sizeof hid_altas);
	hid_n = 0;
	reinicia_pila();
	mira(claves_lee(ini, llv, &enc) == 2, "BT.INI leído: los dos");
	mira(bt_arranca(mod_vid(), mod_pid()) == 0 && bt_enciende() == 0, "arranca otra vez (reset)");
	/* el teclado se despierta (una tecla): se conecta él y abre sus canales antes de cifrar */
	mod_despierta(R_TECLADO);
	HASTA(20, ap(R_TECLADO)->estado == A_LISTO && mod_conectado(R_TECLADO));
	HASTA(3, 0);
	mira(mod_conectado(R_TECLADO) && ap(R_TECLADO)->cifrado, "el teclado se conecta solo: aceptado, con la clave guardada, cifrado");
	mira(mod_protocolo(R_TECLADO) == 0, "sus canales (pedidos antes de cifrar: «pendiente» y luego sí) y el protocolo de arranque");
	mira(mod_tecla(R_TECLADO, 0, 0x1E) == 0, "teclea un 1");
	HASTA(2, hid_n > 0);
	mira(hid_n > 0 && hid_ult[0][2] == 0x1E, "al núcleo, el 1");
	/* el ratón no se despierta: se le llama al arrancar */
	bt_reconecta_todos();
	HASTA(30, ap(R_RATON)->estado == A_LISTO);
	mira(ap(R_RATON)->estado == A_LISTO && mod_protocolo(R_RATON) == 1, "el ratón: se le llama (reconectar al arrancar), sin volver a preguntar su SDP");
	/* uno que no está: no se queda colgado */
	/* BT.INI cambiado a mano: la clave del teclado, con un octeto de otro */
	strcpy(malo, ini);
	p = strstr(malo, "Aparato=01");
	if (p) {
		p = strchr(p, '\r') - 3;
		*p = *p == 'A' ? 'B' : 'A';
	}
	reinicia_pila();
	mira(claves_lee(malo, llv, &enc) == 1, "BT.INI con la clave del teclado cambiada: esa no se usa (la firma)");
	reinicia_pila();
	mira(claves_lee(ini, otra, &enc) == 0, "BT.INI con otra BT.LLV: ninguna se usa");
	/* olvidar el teclado: VIRTUAL_CABLE_UNPLUG y se borra su clave */
	reinicia_pila();
	claves_lee(ini, llv, &enc);
	bt_arranca(mod_vid(), mod_pid());
	bt_enciende();
	mod_despierta(R_TECLADO);
	HASTA(20, ap(R_TECLADO)->estado == A_LISTO);
	a = ap(R_TECLADO);
	mira(bt_olvida(a->dir) == 0 && !a->emparejado, "olvidar el teclado");
	HASTA(5, !mod_conectado(R_TECLADO));
	mira(!mod_emparejado(R_TECLADO) && !mod_conectado(R_TECLADO), "el teclado se entera («virtual cable unplug») y se desconecta");
	HASTA(2, strstr(reg_todo, "Desconectado de xx:xx:xx:xx:10:01: lo ha pedido el usuario (olvidarlo)"));
	mira(!!strstr(reg_todo, "Desconectado de xx:xx:xx:xx:10:01: lo ha pedido el usuario (olvidarlo) (motivo 16"),
	     "(MANDOS-1) BT.LOG: «Desconectado de ...: lo ha pedido el usuario» (el 16h que hemos pedido no es un fallo)");
	claves_texto(ini, sizeof ini, llv, 1);
	mira(!strstr(ini, "Aparato=011"), "y ya no está en BT.INI");
	mod_despierta(R_TECLADO);
	HASTA(5, 0);
	mira(!mod_conectado(R_TECLADO), "ya no se le deja conectar");
}

static void prueba_malos(void)
{
	printf("== lo que sale mal ==\n");
	arranca(MOD_GENERICO);
	bt_enciende();
	mod_emparejable(R_TECLADO, 1);
	bt_busca();
	HASTA(20, !bt.buscando);
	bt_empareja(dir_de(R_TECLADO));
	HASTA(10, bt.em == EM_TECLEAR);
	mod_teclea_codigo(R_TECLADO, (bt.em_codigo + 1) % 1000000);
	HASTA(10, bt.em == EM_MAL);
	mira(bt.em == EM_MAL && !ap(R_TECLADO)->emparejado, "el código mal tecleado: no se empareja y se dice");
	mira(strstr(bt.aviso, "no se ha aceptado el código") != 0, "el aviso: «no se ha aceptado el código»");
	/* uno que no está en modo de emparejar */
	HASTA(20, bt.em == EM_NADA);
	mod_emparejable(R_TECLADO, 0);
	mod_apaga(R_TECLADO);
	bt_empareja(dir_de(R_TECLADO));
	HASTA(15, bt.em == EM_MAL);
	mira(bt.em == EM_MAL && strstr(bt.aviso, "no contesta"), "uno que no contesta: «no contesta (¿está en modo de emparejar?)»");
}

static int escribe(const char *nombre, const u8 *d, int n)
{
	char r[512];
	FILE *f;

	snprintf(r, sizeof r, "%s/%s", carpeta_fw, nombre);
	if (!(f = fopen(r, "wb")))
		return -1;
	fwrite(d, 1, n, f);
	fclose(f);
	return 0;
}

static void borra(const char *nombre)
{
	char r[512];

	snprintf(r, sizeof r, "%s/%s", carpeta_fw, nombre);
	remove(r);
}

static void prueba_intel(void)
{
	static u8 sfi[300000];
	int n = 0, i, k;

	printf("== Intel ==\n");
	borra("ibt-hw-37.8.10-fw-1.10.3.11.e.bseq");
	borra("ibt-hw-37.8.bseq");
	mira(arranca(MOD_INTEL_ROM) == 0 && bt.listo && mod_parche == 0, "8087:0A2A (de ROM): arranca sin parche, como Linux");
	{
		/* un parche: 0xFC8E con su Command Complete (01 8E FC 00) */
		u8 b[] = { 0x01, 0x8E, 0xFC, 0x02, 0x11, 0x22, 0x02, 0x0E, 0x04, 0x01, 0x8E, 0xFC, 0x00 };
		escribe("ibt-hw-37.8.10-fw-1.10.3.11.e.bseq", b, sizeof b);
		mira(arranca(MOD_INTEL_ROM) == 0 && bt.listo && mod_parche >= 3, "con su parche (ibt-hw-37.8.10-fw-1.10.3.11.e.bseq): modo de fabricante, la orden y fuera");
		borra("ibt-hw-37.8.10-fw-1.10.3.11.e.bseq");
	}
	/* el 0AAA, en su cargador: sin firmware */
	borra("ibt-17-16-1.sfi");
	borra("ibt-17-16-1.ddc");
	mira(arranca(MOD_INTEL_CARGADOR) < 0 && strstr(bt.aviso, "ibt-17-16-1.sfi"), "8087:0AAA sin su firmware: no arranca y dice cuál falta (ibt-17-16-1.sfi)");
	/* con uno de mentira: la cabecera (644) y órdenes con su NOP para el múltiplo de 4 */
	for (i = 0; i < 644; i++)
		sfi[n++] = i * 7;
	/* la de arranque (0xFC0E): la dirección 0x00A55A00 */
	sfi[n++] = 0x0E, sfi[n++] = 0xFC, sfi[n++] = 7;
	sfi[n++] = 0x00, sfi[n++] = 0x5A, sfi[n++] = 0xA5, sfi[n++] = 0x00, sfi[n++] = 1, sfi[n++] = 2, sfi[n++] = 3;
	sfi[n++] = 0x02, sfi[n++] = 0xFC, sfi[n++] = 2, sfi[n++] = 0, sfi[n++] = 0;	/* (10 + 5 = 15... + NOP) */
	sfi[n++] = 0x02, sfi[n++] = 0xFC, sfi[n++] = 2, sfi[n++] = 0, sfi[n++] = 0;
	for (k = 0; k < 600; k++) {
		int pl = 20 + k % 200, m = 3 + pl;
		sfi[n++] = 0x8E, sfi[n++] = 0xFC, sfi[n++] = pl;
		for (i = 0; i < pl; i++)
			sfi[n++] = k + i;
		/* un NOP que deja el trozo en múltiplo de 4 */
		m = (4 - (m + 3) % 4) % 4;
		sfi[n++] = 0x02, sfi[n++] = 0xFC, sfi[n++] = m;
		for (i = 0; i < m; i++)
			sfi[n++] = 0;
	}
	escribe("ibt-17-16-1.sfi", sfi, n);
	{
		u8 ddc[] = { 3, 0x01, 0x02, 0x33, 4, 0x05, 0x00, 0x01, 0x02 };
		escribe("ibt-17-16-1.ddc", ddc, sizeof ddc);
	}
	printf("prueba: firmware de mentira de %d octetos\n", n);
	i = arranca(MOD_INTEL_CARGADOR);
	mira(mod_firmware_bien, "8087:0AAA: el firmware (ibt-17-16-1.sfi) llega entero y en orden, por el extremo a granel, con la cabecera, la llave y la firma");
	mira(i == 0 && bt.listo, "arranca su firmware (0xFC01 con la dirección de la 0xFC0E) y luego el reset de siempre");
	mira(mod_ddc == 2, "su configuración (ibt-17-16-1.ddc: 2 partes)");
	borra("ibt-17-16-1.sfi");
	borra("ibt-17-16-1.ddc");
}

/* (BLE) el ratón y el teclado de bajo consumo: el SMP (Just Works y el
 * código tecleado), el GATT del servicio HID con el protocolo de arranque,
 * lo que mueven y teclean, BT.INI y reconectar cuando se anuncian */
static void prueba_ble(void)
{
	struct aparato *a;
	char ini[16384];
	u8 llv[16] = "llave de prueba";
	int enc = 0;

	printf("== BLE: el ratón y el teclado de bajo consumo (SMP, GATT, HID) ==\n");
	arranca(MOD_GENERICO);
	bt_enciende();
	mod_emparejable(R_BLE, 1);
	mod_emparejable(R_BLE_TECLADO, 1);
	bt_busca();
	HASTA(20, !bt.buscando);
	a = ap(R_BLE_TECLADO);
	mira(a && a->le && a->hid_le && a->aspecto == 0x03C1 && !strcmp(a->nombre, "Teclado BLE"), "visto el teclado BLE (HID por GATT, apariencia de teclado)");
	memset(hid_altas, 0, sizeof hid_altas);
	memset(hid_ult_n, 0, sizeof hid_ult_n);
	hid_n = 0;
	/* el ratón: Just Works (y, como en el Acer, la primera vez no llega a
	 * conectar: 3Eh; se intenta otra vez) */
	mod_le_falla = 1;
	reg_n = 0, reg_todo[0] = 0;	/* (AP2-3: para mirar BT.LOG desde aquí) */
	mira(bt_empareja(dir_de(R_BLE)) == 0, "emparejar el ratón BLE: empieza (LE Create Connection)");
	HASTA(20, ap(R_BLE)->estado == A_LISTO);
	mira(mod_le_falla == 0 && strstr(ultimo_log, "") != 0, "(Bluetooth-3) la primera conexión no llega a hacerse (3Eh): otra vez, y sin mandar Disconnect a un enlace que ya no está");
	a = ap(R_BLE);
	mira(a->emparejado && a->le_clave && mod_le_emparejados == 1 && bt.em != EM_TECLEAR, "el ratón BLE: emparejado con Just Works (el SMP de antes), con su LTK");
	mira(a->estado == A_LISTO && mod_le_avisos(R_BLE) && mod_le_protocolo(R_BLE) == 0 && a->h_ms == 0x0005 && a->h_cccd == 0x0006,
	     "su GATT: el servicio HID, la entrada de arranque del ratón (2A33h), el protocolo de arranque y los avisos encendidos");
	HASTA(2, mod_mueve(R_BLE, 7, -2, 1, 0) == 0);
	HASTA(2, hid_ult_n[0] || hid_ult_n[1]);
	{
		int r = a->r_rat;
		mira(r >= 0 && hid_altas[r] && hid_clase[r] == HID_RATON && hid_desc_n[r] == 0 && hid_ult_n[r] == 3 && hid_ult[r][0] == 1 &&
		     hid_ult[r][1] == 7 && hid_ult[r][2] == (u8)-2, "lo que mueve llega al núcleo: un ratón de arranque (el botón, +7, -2)");
	}
	HASTA(3, mod_le_param >= 1);
	mira(mod_le_param >= 1, "(Bluetooth-4) el ratón pide otros parámetros (L2CAP LE 12h): se le contesta que sí y se pide al adaptador (2013h); los ACL por LE, con la frontera 00");
	/* el teclado: el código, a teclear en él (y mal la primera vez) */
	mira(bt_empareja(dir_de(R_BLE_TECLADO)) == 0, "emparejar el teclado BLE: empieza");
	HASTA(10, bt.em == EM_TECLEAR);
	mira(bt.em == EM_TECLEAR && bt.em_codigo >= 100000, "el teclado BLE: pide teclear el código en él (Passkey Entry)");
	mod_teclea_codigo(R_BLE_TECLADO, (bt.em_codigo + 7) % 1000000);
	HASTA(10, bt.em == EM_MAL);
	mira(bt.em == EM_MAL && !ap(R_BLE_TECLADO)->emparejado && strstr(bt.aviso, "no se ha aceptado el código"), "con el código mal tecleado: no se empareja y se dice");
	HASTA(20, bt.em == EM_NADA && !ap(R_BLE_TECLADO)->conectado);
	/* (auditoría 02/12/2026: KNOB) una clave de 1 octeto: no se empareja */
	mod_le_clave_tam = 1;
	mod_emparejable(R_BLE_TECLADO, 1);
	bt_empareja(dir_de(R_BLE_TECLADO));
	HASTA(10, bt.em == EM_MAL || ap(R_BLE_TECLADO)->emparejado);
	mira(!ap(R_BLE_TECLADO)->emparejado && strstr(bt_registro_texto(), "demasiado corta"), "(auditoría: KNOB) si propone una clave de 1 octeto, no se empareja y se dice");
	mod_le_clave_tam = 16;
	HASTA(20, bt.em == EM_NADA && !ap(R_BLE_TECLADO)->conectado);
	mod_emparejable(R_BLE_TECLADO, 1);
	bt_empareja(dir_de(R_BLE_TECLADO));
	HASTA(10, bt.em == EM_TECLEAR);
	mod_teclea_codigo(R_BLE_TECLADO, bt.em_codigo);
	HASTA(20, ap(R_BLE_TECLADO)->estado == A_LISTO);
	a = ap(R_BLE_TECLADO);
	mira(a->emparejado && a->le_clave && a->estado == A_LISTO && a->h_kb == 0x0005 && mod_le_avisos(R_BLE_TECLADO),
	     "con el código bien: emparejado, y su entrada de arranque del teclado (2A22h) con los avisos");
	HASTA(2, mod_tecla(R_BLE_TECLADO, 0x02, 0x05) == 0);
	HASTA(2, a->r_tec >= 0 && hid_ult_n[a->r_tec]);
	mira(a->r_tec >= 0 && hid_clase[a->r_tec] == HID_TECLADO && hid_ult_n[a->r_tec] == 8 && hid_ult[a->r_tec][0] == 0x02 && hid_ult[a->r_tec][2] == 0x05,
	     "lo que teclea llega al núcleo: un teclado de arranque (Mayús+B, 8 octetos)");
	/* (AUDITORÍA 0.8.29, AP2-3) BT.LOG lo lee cualquiera: ni lo tecleado (los avisos
	 * del teclado, en hexadecimal) ni trozos de las LTK (la Encryption Information
	 * del SMP, en el volcado de los ACL) */
	{
		char h[40];
		int i, k, sin_ltk = 1;
		for (k = 0; k < 2; k++) {
			const u8 *l = ap(k ? R_BLE_TECLADO : R_BLE)->le_ltk;
			for (i = 0; i + 3 <= 16; i++) {
				sprintf(h, "%02X %02X %02X", l[i], l[i + 1], l[i + 2]);
				if (strstr(reg_todo, h))
					sin_ltk = 0;
			}
		}
		mira(reg_n > 0 && strstr(reg_todo, "SMP") && strstr(reg_todo, "BLE: ACL de") && sin_ltk,
		     "(auditoría 0.8.29, AP2-3) BT.LOG: ni un trozo de las LTK del ratón y del teclado (antes, 3 octetos en el ACL del SMP)");
		mira(strstr(reg_todo, "BLE: aviso de xx:xx:xx:xx:15:06") && !strstr(reg_todo, "020005") && !strstr(reg_todo, "1B 05 00 02") &&
		     strstr(reg_todo, "8 octetos: (callados)"),
		     "(auditoría 0.8.29, AP2-3) BT.LOG: los avisos del teclado, sin lo tecleado (solo el asa y el largo)");
	}
	/* BT.INI: los dos, con su LTK cifrada */
	claves_texto(ini, sizeof ini, llv, 1);
	mira(strstr(ini, "AparatoLE=0514BEBAADDE,1,3c2,2,") && strstr(ini, "AparatoLE=0615BEBAADDE,1,3c1,1,") && strstr(ini, "; Teclado BLE (teclado, BLE)"),
	     "BT.INI: los dos BLE («AparatoLE=»: la dirección, su tipo, qué son y su nombre)");
	{
		char h[40];
		int i;
		for (i = 0; i < 16; i++)
			sprintf(h + 2 * i, "%02X", ap(R_BLE)->le_ltk[i]);
		mira(!strstr(ini, h), "BT.INI: su LTK no está a la vista");
	}
	/* arrancar otra vez: se conectan cuando se anuncian (la lista de aceptados) */
	printf("== BLE: arrancar otra vez ==\n");
	bt_apaga();
	HASTA(2, !mod_le_cifrado(R_BLE) && !mod_le_cifrado(R_BLE_TECLADO));
	reinicia_pila();
	mira(claves_lee(ini, llv, &enc) == 2 && ap(R_BLE)->le_clave && ap(R_BLE)->le, "BT.INI leído: los dos BLE, con su LTK");
	mira(bt_arranca(mod_vid(), mod_pid()) == 0 && bt_enciende() == 0, "arranca otra vez (reset)");
	HASTA(3, 0);
	memset(hid_altas, 0, sizeof hid_altas);
	memset(hid_ult_n, 0, sizeof hid_ult_n);
	mod_despierta(R_BLE);
	HASTA(20, ap(R_BLE)->estado == A_LISTO);
	mira(ap(R_BLE)->estado == A_LISTO && mod_le_cifrado(R_BLE) && mod_le_emparejados == 2,
	     "el ratón se despierta y se anuncia: se conecta solo, cifrado con su LTK (sin emparejar otra vez) y con sus avisos");
	HASTA(2, mod_mueve(R_BLE, 1, 1, 0, 0) == 0);
	HASTA(2, ap(R_BLE)->r_rat >= 0 && hid_ult_n[ap(R_BLE)->r_rat]);
	mira(ap(R_BLE)->r_rat >= 0 && hid_ult_n[ap(R_BLE)->r_rat] == 3, "y lo que mueve llega");
	mod_despierta(R_BLE_TECLADO);
	HASTA(20, ap(R_BLE_TECLADO)->estado == A_LISTO);
	mira(ap(R_BLE_TECLADO)->estado == A_LISTO && mod_le_cifrado(R_BLE_TECLADO), "y el teclado, también");
	/* (auditoría 02/12/2026, CRÍTICO) alguien con la dirección del teclado BLE
	 * llama por BR/EDR: su clave de BR/EDR es de ceros; no se acepta */
	mod_n_acepta = mod_n_rechaza = 0;
	mod_suplanta(R_BLE_TECLADO);
	HASTA(2, mod_n_acepta + mod_n_rechaza > 0);
	mira(mod_n_rechaza == 1 && mod_n_acepta == 0, "con la dirección del teclado BLE, una llamada por BR/EDR se rechaza (su clave de BR/EDR sería de ceros)");
	/* olvidar el ratón */
	a = ap(R_BLE);
	mira(bt_olvida(a->dir) == 0 && !a->emparejado && !a->le_clave, "olvidar el ratón BLE");
	HASTA(5, !mod_le_cifrado(R_BLE));
	claves_texto(ini, sizeof ini, llv, 1);
	mira(!strstr(ini, "AparatoLE=0514") && !mod_le_cifrado(R_BLE), "desconectado y fuera de BT.INI");
}

/* (AUDITORÍA 0.8.29, AP2-2) un aparato BLE que pide seguridad (Security Request) en
 * cuanto conecta, como muchos teclados y ratones: solo se empareja si se ha pedido.
 * Antes: al cancelar el emparejar (antes de conectar o con la conexión pendiente) la
 * LE Create Connection seguía; el aparato conectaba, se quedaba sin clave (A_NADA) y
 * su Security Request lo emparejaba con Just Works; y al olvidar uno, la lista de
 * aceptados pendiente lo seguía dejando conectar, y se emparejaba otra vez */
static void corre(u32 tics)
{
	u32 t0 = reloj;

	while (reloj - t0 < tics)
		bt_vuelta();
}

/* (AUDITORÍA 0.8.29, AP2-6) por BR/EDR, lo que empieza el otro: una Link Key
 * Notification para uno que solo se ha visto (antes: se guardaba la clave y quedaba
 * emparejado sin que nadie lo pidiera) y un IO Capability Request de uno emparejado
 * sin que se haya pedido emparejarlo otra vez (antes se contestaba que sí) */
static void prueba_sin_pedir_brdr(void)
{
	struct aparato *t, *r;

	printf("== BR/EDR: emparejar solo si se pide (Link Key Notification, IO Capability Request) ==\n");
	arranca(MOD_GENERICO);
	bt_enciende();
	mod_emparejable(R_RATON, 1);
	mod_emparejable(R_TECLADO, 1);
	bt_busca();
	HASTA(20, !bt.buscando);
	HASTA(5, ap(R_RATON) && ap(R_RATON)->nombre[0]);
	bt_empareja(dir_de(R_RATON));
	HASTA(20, ap(R_RATON)->estado == A_LISTO);
	r = ap(R_RATON);
	t = ap(R_TECLADO);
	mira(r && r->emparejado && r->estado == A_LISTO && t && t->visto && !t->emparejado, "el ratón, emparejado; el teclado, solo visto");
	if (!r || !t)
		return;
	guardados = 0;
	mod_clave_sin_pedir(R_TECLADO);
	HASTA(1, 0);
	mira(!t->emparejado && t->clave[0] != 0xA0 && !guardados,
	     "(auditoría 0.8.29, AP2-6) una Link Key Notification del teclado, que solo se ha visto: ni se guarda la clave ni queda emparejado");
	mod_io_si = mod_io_no = 0;
	mod_io_sin_pedir(R_RATON);
	HASTA(1, 0);
	mira(mod_io_no == 1 && mod_io_si == 0,
	     "(auditoría 0.8.29, AP2-6) un IO Capability Request del ratón emparejado, sin pedir emparejarlo otra vez: se contesta que no");
	mod_clave_sin_pedir(R_RATON);
	HASTA(1, 0);
	mira(r->emparejado && r->clave[0] == 0xA0, "una clave nueva del ratón emparejado (cambio de clave): se guarda, como antes");
	/* (AUDITORÍA 0.8.29, AP2-7) sucesos más cortos de lo que deben (Link Key Request, PIN,
	 * IO Capability, User Confirmation, User Passkey): antes se leía la dirección de lo que
	 * quedara en el búfer y se contestaba a ella; ahora no se hace nada */
	{
		static const int cortos[] = { 0x17, 0x16, 0x31, 0x33, 0x34 };
		u32 antes;
		int k;
		HASTA(1, 0);
		antes = mod_ordenes;
		for (k = 0; k < 5; k++)
			mod_suceso_corto(cortos[k]);
		HASTA(1, 0);
		mira(mod_ordenes == antes, "(auditoría 0.8.29, AP2-7) sucesos sin sus octetos (17h, 16h, 31h, 33h, 34h): no se contesta nada");
	}
}

/* (AUDITORÍA 0.8.29, AP2-9) un GATT que contesta con asas de antes de lo preguntado:
 * antes se volvía a preguntar desde ahí sin fin (y cada respuesta alargaba el plazo) */
static void prueba_gatt_atras(void)
{
	int modo;

	for (modo = 1; modo <= 2; modo++) {
		printf("== BLE: un GATT que vuelve atrás (%s) ==\n", modo == 1 ? "las características" : "los servicios");
		arranca(MOD_GENERICO);
		bt_enciende();
		mod_emparejable(R_BLE, 1);
		bt_busca();
		HASTA(20, !bt.buscando);
		mod_le_gatt_atras = modo;
		mod_le_gatt_preguntas = 0;
		bt_empareja(dir_de(R_BLE));
		HASTA(15, ap(R_BLE) && ap(R_BLE)->estado == A_LISTO);
		mira(ap(R_BLE) && ap(R_BLE)->emparejado && ap(R_BLE)->estado == A_LISTO && ap(R_BLE)->le_paso == 0 && mod_le_gatt_preguntas < 10,
		     modo == 1 ? "(auditoría 0.8.29, AP2-9) las características vuelven atrás: se acaba la búsqueda (pocas preguntas) y no se queda dando vueltas"
			       : "(auditoría 0.8.29, AP2-9) los servicios vuelven atrás: se acaba la búsqueda (sin servicio HID) y no se queda dando vueltas");
		printf("prueba: %d búsquedas del GATT\n", mod_le_gatt_preguntas);
		mod_le_gatt_atras = 0;
	}
}

static void prueba_ble_sin_pedir(void)
{
	struct aparato *a;
	int antes;

	printf("== BLE: emparejar solo si se pide (Security Request; cancelar; olvidar) ==\n");
	arranca(MOD_GENERICO);
	bt_enciende();
	mod_emparejable(R_BLE, 1);
	bt_busca();
	HASTA(20, !bt.buscando);
	mod_le_pide_seguridad = 1;
	mod_le_peticiones = 0;
	antes = mod_le_emparejados;
	/* cancelar antes de que salga la LE Create Connection (1,5 s) */
	mira(bt_empareja(dir_de(R_BLE)) == 0, "emparejar el ratón BLE (que pide seguridad al conectar) y cancelar enseguida");
	bt_cancela();
	HASTA(20, 0);
	a = ap(R_BLE);
	mira(!a->emparejado && !a->le_clave && !a->conectado && mod_le_peticiones == 0 && mod_le_emparejados == antes,
	     "(auditoría 0.8.29, AP2-2) cancelado antes de conectar: no se conecta y no se le manda ningún Pairing Request");
	/* cancelar con la conexión ya pedida (a los 1,55 s; el aparato contesta a los 0,2 s) */
	mod_emparejable(R_BLE, 1);
	mira(bt_empareja(dir_de(R_BLE)) == 0, "emparejarlo otra vez y cancelar con la LE Create Connection ya mandada");
	corre(155);
	bt_cancela();
	HASTA(20, 0);
	mira(!a->emparejado && !a->le_clave && !a->conectado && mod_le_peticiones == 0 && mod_le_emparejados == antes,
	     "(auditoría 0.8.29, AP2-2) cancelado con la conexión pendiente: se cancela y no se empareja");
	/* con el Security Request y pidiéndolo: se empareja como siempre */
	mod_emparejable(R_BLE, 1);
	mira(bt_empareja(dir_de(R_BLE)) == 0, "emparejarlo de verdad (con su Security Request)");
	HASTA(20, a->estado == A_LISTO);
	mira(a->emparejado && a->le_clave && a->estado == A_LISTO && mod_le_emparejados == antes + 1, "pedido: emparejado (Just Works), con su LTK y listo");
	/* olvidarlo mientras se espera a los emparejados (la lista de aceptados) */
	bt_apaga();
	HASTA(2, !mod_le_cifrado(R_BLE));
	bt_enciende();
	HASTA(3, 0);
	mod_le_peticiones = 0;
	mira(bt_olvida(a->dir) == 0 && !a->le_clave, "apagado y encendido (esperando a que se anuncie) y olvidado");
	mod_despierta(R_BLE);
	HASTA(10, 0);
	mira(!a->emparejado && !a->le_clave && !a->conectado && mod_le_peticiones == 0 && mod_le_emparejados == antes + 1,
	     "(auditoría 0.8.29, AP2-2) olvidado: aunque se anuncie, no se le deja conectar ni se empareja otra vez");
	mod_le_pide_seguridad = 0;
}

/* (Bluetooth-5) el ratón BLE con su mapa de informes (el «BT5.0 Mouse» del
 * Acer no mandaba nada por la entrada de arranque): como hogp de Linux, el
 * mapa entero (Read Blob), el protocolo de informes, los avisos de su Report
 * de entrada (con su Report Reference) y sus informes, al núcleo con su mapa */
static void prueba_ble_informes(void)
{
	struct aparato *a;
	int r;

	printf("== BLE: el ratón con su mapa de informes (como hogp de Linux) ==\n");
	arranca(MOD_GENERICO);
	mod_le_informes = 1;
	bt_enciende();
	mod_emparejable(R_BLE, 1);
	bt_busca();
	HASTA(20, !bt.buscando);
	memset(hid_altas, 0, sizeof hid_altas);
	memset(hid_ult_n, 0, sizeof hid_ult_n);
	memset(hid_desc_n, 0, sizeof hid_desc_n);
	mira(bt_empareja(dir_de(R_BLE)) == 0, "emparejar el ratón BLE (con mapa de informes)");
	HASTA(20, ap(R_BLE) && ap(R_BLE)->estado == A_LISTO);
	a = ap(R_BLE);
	mira(a && a->estado == A_LISTO && a->protocolo == 1 && mod_le_protocolo(R_BLE) == 1 && a->desc_n == mod_le_mapa_n() && mod_le_blobs(R_BLE) >= 3,
	     "su mapa, leído entero (Read y Read Blob) y el protocolo de informes (no el de arranque)");
	mira(mod_le_avisos_informe(R_BLE) && !mod_le_avisos(R_BLE), "los avisos de su Report de entrada (2A4Dh), no los de la entrada de arranque");
	HASTA(2, mod_mueve(R_BLE, 300, -2, 1, 1) == 0);
	HASTA(2, a->r_rat >= 0 && hid_ult_n[a->r_rat]);
	r = a->r_rat;
	mira(r >= 0 && hid_clase[r] == HID_RATON && hid_desc_n[r] == mod_le_mapa_n() && hid_ult_n[r] == 7 && hid_ult[r][0] == 1 && hid_ult[r][1] == 1 &&
	     hid_ult[r][2] == 0x2C && hid_ult[r][3] == 0x01 && hid_ult[r][4] == 0xFE && hid_ult[r][5] == 0xFF && hid_ult[r][6] == 1,
	     "al núcleo: un ratón con su mapa; el informe con su número (1) delante, los ejes de 16 bits (+300, -2) y la rueda");
	mira(strstr(bt_registro_texto(), "2A4Dh Report") && strstr(bt_registro_texto(), "Report 000A: informe 1, de entrada") &&
	     strstr(bt_registro_texto(), "asa 000A (Report"), "BT.LOG: la tabla de sus características, su Report Reference y sus avisos");
	/* (MANDOS-1) BT.LOG no se inunda: los 20 primeros ACL del enlace y luego,
	 * cada 10 s, cuántos */
	{
		int i, n = 0;
		const char *q;
		reg_n = 0, reg_todo[0] = 0;
		for (i = 0; i < 60; i++)
			HASTA(1, mod_mueve(R_BLE, 1, 1, 0, 0) == 0);
		HASTA(12, 0);
		for (q = reg_todo; (q = strstr(q, "BLE: ACL de xx:xx:xx:xx:14:05")); q++)
			n++;
		mira(n < 20 && strstr(reg_todo, "más en estos 10 s"), "BT.LOG: solo los 20 primeros ACL de cada enlace; luego, cada 10 s, cuántos");
		for (q = reg_todo, n = 0; (q = strstr(q, "BLE: aviso de xx:xx:xx:xx:14:05")); q++)
			n++;
		mira(n < 20 && strstr(reg_todo, " avisos más en estos 10 s") && !strstr(reg_todo, " 0 avisos más"),
		     "BT.LOG: lo mismo los «aviso de...» (los 20 primeros y luego cuántos)");
	}
	/* (MANDOS-1) el ratón de verdad del Acer: X e Y de 12 bits con signo, en 3 octetos */
	printf("== BLE: el ratón del Acer (X e Y de 12 bits) ==\n");
	arranca(MOD_GENERICO);
	mod_le_informes = 1;
	mod_le_acer = 1;
	bt_enciende();
	mod_emparejable(R_BLE, 1);
	bt_busca();
	HASTA(20, !bt.buscando);
	memset(hid_ult_n, 0, sizeof hid_ult_n);
	bt_empareja(dir_de(R_BLE));
	HASTA(20, ap(R_BLE) && ap(R_BLE)->estado == A_LISTO);
	a = ap(R_BLE);
	mira(a->protocolo == 1 && a->desc_n == mod_le_mapa_n() && a->hid_clase == HID_RATON, "su mapa (98 octetos, con el informe 3 de consumo): un ratón, con el protocolo de informes");
	HASTA(2, mod_mueve(R_BLE, 1, -1, 0, 0) == 0);
	HASTA(2, a->r_rat >= 0 && hid_ult_n[a->r_rat]);
	r = a->r_rat;
	mira(r >= 0 && hid_ult_n[r] == 7 && hid_ult[r][0] == 1 && hid_ult[r][1] == 0 && hid_ult[r][2] == 0x01 && hid_ult[r][3] == 0xF0 && hid_ult[r][4] == 0xFF,
	     "+1 y -1: al núcleo, «01 00 01F0FF 00 00» (el informe 1, como lo manda el de verdad)");
	mod_le_informes = 0;
	mod_le_acer = 0;
}

/* (Bluetooth-3) un mando barato (el «Pro Controller» del Acer): su SDP no
 * dice HID, pero es un periférico de la clase de los mandos: se abren sus
 * canales HID igual, se queda conectado y sus informes van a BT.LOG, no al
 * núcleo */
/* (auditoría 02/12/2026) un SDP con el descriptor HID de largo inflado: no se
 * copia lo de detrás de sdp.b (antes, desc_n salía E0h con lo que hubiera) */
static void prueba_sdp_inflado(void)
{
	struct aparato *a;

	printf("== un mando cuyo SDP dice largos de más ==\n");
	arranca(MOD_GENERICO);
	bt_enciende();
	mod_mando_sdp(R_MANDO, 3);
	mod_emparejable(R_MANDO, 1);
	bt_busca();
	HASTA(20, !bt.buscando);
	bt_empareja(dir_de(R_MANDO));
	HASTA(20, ap(R_MANDO)->estado == A_LISTO);
	a = ap(R_MANDO);
	mira(a && a->desc_n != 0xE0 && a->desc_n <= 66, "(auditoría) el descriptor HID con un largo de más que lo que hay: no se copia lo de detrás");
	/* (AUDITORÍA 0.8.29, AP2-5) un atributo con largo de 32 bits (7FFFFFF0h): antes la suma
	 * con signo daba la vuelta y se leía fuera de sdp.b (con ASan: el fallo; sin él, a ciegas) */
	bt_olvida(dir_de(R_MANDO));
	HASTA(3, !ap(R_MANDO)->conectado);
	mod_mando_sdp(R_MANDO, 4);
	mod_emparejable(R_MANDO, 1);
	bt_empareja(dir_de(R_MANDO));
	HASTA(20, ap(R_MANDO)->estado == A_LISTO);
	a = ap(R_MANDO);
	mira(a && a->estado == A_LISTO && a->es_hid && a->desc_n == 66 && strstr(bt_registro_texto(), "buscado a ojo"),
	     "(auditoría 0.8.29, AP2-5) SDP con un largo de 32 bits (7FFFFFF0h): el registro no se deja recorrer y el descriptor se busca a ojo, sin leer fuera");
	mod_mando_sdp(R_MANDO, 1);
}

static void prueba_mando(void)
{
	struct aparato *a;
	int modo;

	for (modo = 1; modo <= 2; modo++) {
		printf("== un mando cuyo SDP %s ==\n", modo == 1 ? "no dice HID" : "no se deja recorrer (con su 0206h)");
		arranca(MOD_GENERICO);
		bt_enciende();
		mod_mando_sdp(R_MANDO, modo);
		mod_emparejable(R_MANDO, 1);
		bt_busca();
		HASTA(20, !bt.buscando);
		a = ap(R_MANDO);
		mira(a && a->visto && ((a->clase >> 8) & 0x1F) == 5, "visto el mando (clase 002508)");
		memset(hid_altas, 0, sizeof hid_altas);
		memset(hid_clase, 0, sizeof hid_clase);
		memset(hid_ult_n, 0, sizeof hid_ult_n);
		bt_empareja(dir_de(R_MANDO));
		HASTA(20, ap(R_MANDO)->estado == A_LISTO);
		a = ap(R_MANDO);
		if (modo == 1)
			mira(a->emparejado && a->es_hid && a->mando && a->estado == A_LISTO && mod_protocolo(R_MANDO) == -1,
			     "emparejado; sin HID en su SDP, sus canales HID se abren igual (como Linux), sin cambiarle el protocolo");
		else
			mira(a->emparejado && a->es_hid && a->mando && a->desc_n == 66, "su 0206h, buscado a ojo: el descriptor (66 octetos) y que es un mando");
		HASTA(2, mod_mando(R_MANDO, 0x0005, 2, 0x1234, 0xFFFF) == 0);
		HASTA(2, a->r_rat >= 0 && hid_ult_n[a->r_rat]);
		mira(a->r_rat >= 0 && hid_altas[a->r_rat] && hid_clase[a->r_rat] == HID_MANDO && hid_desc_n[a->r_rat] == 66 && hid_ult_n[a->r_rat] == 12 &&
		     hid_ult[a->r_rat][0] == 0x3F && hid_ult[a->r_rat][1] == 5, "al núcleo, como mando de juegos: el descriptor del informe 3Fh de Switch y sus informes");
		mira(mod_conectado(R_MANDO), "y sigue conectado");
		mira(a->r_rat >= 0 && !strncmp(hid_nombre[a->r_rat], "BT DEADBABE1607 Pro Controller", 30),
		     "(MANDOS-1) al núcleo, quién es el mando: su dirección y su nombre (para MANDOS.INI)");
		if (modo == 2) {
			/* (Bluetooth-5) el mando del Acer se cortaba a los 77 s (motivo
			 * 16h: lo cortábamos aquí) y, al despertarse, no abría sus canales */
			int ok = 1, s, enc = 0;
			static char ini[16384];
			u8 llv[16] = "llave de prueba";
			claves_texto(ini, sizeof ini, llv, 1);
			for (s = 0; s < 40; s++) {
				HASTA(1, 0);
				if (!mod_conectado(R_MANDO) || ap(R_MANDO)->estado != A_LISTO)
					ok = 0;
			}
			mira(ok && !strstr(bt_registro_texto(), "se ha quedado en el paso"), "40 s después, sigue conectado y listo (nada lo corta)");
			bt_apaga();
			HASTA(2, !mod_conectado(R_MANDO));
			reinicia_pila();
			mira(claves_lee(ini, llv, &enc) >= 1 && bt_arranca(mod_vid(), mod_pid()) == 0 && bt_enciende() == 0, "arranca otra vez, con el mando en BT.INI");
			HASTA(3, 0);
			memset(hid_altas, 0, sizeof hid_altas);
			memset(hid_ult_n, 0, sizeof hid_ult_n);
			mod_no_abre(R_MANDO, 1);
			mod_despierta(R_MANDO);
			HASTA(20, ap(R_MANDO)->estado == A_LISTO && mod_conectado(R_MANDO));
			a = ap(R_MANDO);
			mira(a->estado == A_LISTO && mod_conectado(R_MANDO) && strstr(bt_registro_texto(), "no abre sus canales HID: se abren desde aquí"),
			     "el mando se despierta y se conecta él (con su clave), pero no abre sus canales: se abren desde aquí, como una consola");
			mira(strstr(bt_registro_texto(), "L2CAP: de ") != 0, "BT.LOG: cada señal L2CAP que llega del enlace de siempre");
			HASTA(2, mod_mando(R_MANDO, 0x00C0, 8, 0x8000, 0x8000) == 0);
			HASTA(2, a->r_rat >= 0 && hid_ult_n[a->r_rat]);
			mira(a->r_rat >= 0 && hid_clase[a->r_rat] == HID_MANDO && hid_ult[a->r_rat][1] == 0xC0 && hid_ult[a->r_rat][3] == 8,
			     "y sus informes llegan otra vez al núcleo (ZL y ZR, la cruceta suelta: 08)");
			mod_no_abre(R_MANDO, 0);
		}
	}
	mod_mando_sdp(R_MANDO, 1);
}

/* (BT-UART) la Realtek RTL8723BS por la UART (el Acer One 10): el H5, su
 * firmware (de mentira: nunca el de verdad en el repositorio) y luego lo de
 * siempre: buscar, emparejar el teclado y el ratón y lo que teclean y mueven */
static void escribe_fw_rtl(int sin_cfg)
{
	static u8 f[20000];
	/* (la configuración, de mentira: la forma de la de linux-firmware —su
	 * firma, su largo y sus entradas—, con la de la UART, 000Ch, a 1.500.000
	 * baudios (04928002h) y RTS/CTS) */
	static const u8 cfg[] = { 0x55, 0xab, 0x23, 0x87, 0x20, 0x00, 0x2b, 0x00, 0x06, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x0c, 0x00, 0x10, 0x02, 0x80, 0x92, 0x04, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x04, 0x09, 0x0a, 0x0b, 0xe3, 0x01, 0x01, 0x00 };
	int ncfg = sizeof cfg, n = 0, i, l1 = 1200, l2 = 3010, o1, o2;

	memcpy(f, "Realtech", 8), n = 8;
	f[n++] = 0x2e, f[n++] = 0x46, f[n++] = 0x5d, f[n++] = 0x36;	/* la versión */
	f[n++] = 2, f[n++] = 0;					/* 2 parches */
	f[n++] = 1, f[n++] = 0, f[n++] = 2, f[n++] = 0;		/* chip_id 1 y 2 */
	f[n++] = l1, f[n++] = l1 >> 8, f[n++] = l2, f[n++] = l2 >> 8;
	o1 = n + 8, o2 = o1 + l1;
	f[n++] = o1, f[n++] = o1 >> 8, f[n++] = 0, f[n++] = 0;
	f[n++] = o2, f[n++] = o2 >> 8, f[n++] = 0, f[n++] = 0;
	for (i = 0; i < l1; i++)
		f[n++] = 0x11;
	for (i = 0; i < l2; i++)
		f[n++] = (i * 13 + 7) ^ (i >> 5);	/* (con C0h y DBh por medio: el SLIP) */
	f[n++] = 0xff, f[n++] = 0x01, f[n++] = 0x01, f[n++] = 0x00;	/* el proyecto: 1 (la 8723B) */
	f[n++] = 0x51, f[n++] = 0x04, f[n++] = 0xfd, f[n++] = 0x77;
	escribe("rtl8723bs_fw.bin", f, n);
	if (!sin_cfg)
		escribe("rtl8723bs_config-OBDA8723.bin", cfg, ncfg);
}

/* (con BT_FW_REAL=carpeta, una vez más con el firmware de verdad de
 * linux-firmware, que no está en el repositorio: rtl8723bs_fw.bin y
 * rtl8723bs_config-OBDA8723.bin de esa carpeta) */
static void prueba_uart_real(const char *carpeta)
{
	const char *antes = carpeta_fw;

	printf("== la RTL8723BS por la UART, con el firmware de verdad (%s) ==\n", carpeta);
	carpeta_fw = carpeta;
	h5s_inicia(carpeta);
	reinicia_pila();
	bt.uart = 1;
	mira(bt_arranca(0x0BDA, 0x8723) == 0 && h5s_firmware_bien && h5s_baudios == 1500000 && ua_flujo,
	     "con el firmware de verdad: el parche de la ROM 1 (chip_id 2) y la configuración de linux-firmware (1.500.000 baudios, RTS/CTS)");
	printf("prueba: %d trozos (FC20h)\n", h5s_trozos);
	bt.uart = 0;
	carpeta_fw = antes;
}

static void prueba_uart(void)
{
	struct aparato *a;
	u32 e, rc, re, m;

	printf("== la Realtek RTL8723BS por la UART (H5, su firmware) ==\n");
	borra("rtl8723bs_fw.bin");
	borra("rtl8723bs_config-OBDA8723.bin");
	borra("rtl8723bs_config.bin");
	h5s_inicia(carpeta_fw);
	reinicia_pila();
	bt.uart = 1;
	mira(bt_arranca(0x0BDA, 0x8723) < 0 && h5s_enlazado && strstr(bt.aviso, "rtl8723bs_fw.bin"),
	     "sin su firmware: el enlace H5 sí (SYNC, CONFIG), pero no arranca y dice cuál falta (rtl8723bs_fw.bin)");
	escribe_fw_rtl(0);
	h5s_inicia(carpeta_fw);
	reinicia_pila();
	bt.uart = 1;
	ua_reinicios = 0;
	mira(bt_arranca(0x0BDA, 0x8723) == 0 && bt.listo, "con su firmware (de mentira): arranca");
	mira(ua_reinicios == 1 && h5s_enlazado, "el chip, reiniciado por sus patillas, y el enlace H5");
	mira(h5s_firmware_bien && h5s_trozos == (3010 + 38) / 252 + 1,
	     "el firmware: el parche de su ROM (la 1: chip_id 2) con la versión detrás y la configuración, a trozos de 252 (FC20h), en orden");
	mira(h5s_baudios == 1500000 && ua_baudios == 1500000 && ua_flujo, "la velocidad de la configuración (FC17h): el chip y la UART, a 1.500.000 baudios con RTS/CTS");
	mira(bt.fabricante_lmp == 93 && bt.lmp_sub == 0x365d, "luego, el reset de siempre: la Realtek (93) con la versión del firmware");
	mira(bt_enciende() == 0, "encender");
	mod_emparejable(R_TECLADO, 1);
	mod_emparejable(R_RATON, 1);
	bt_busca();
	HASTA(20, !bt.buscando);
	HASTA(5, ap(R_RATON) && ap(R_RATON)->nombre[0]);
	mira(ap(R_TECLADO) && ap(R_TECLADO)->visto && ap(R_RATON) && ap(R_RATON)->visto, "buscar: el teclado y el ratón, por la UART");
	memset(hid_altas, 0, sizeof hid_altas);
	hid_n = 0;
	bt_empareja(dir_de(R_TECLADO));
	HASTA(10, bt.em == EM_TECLEAR);
	mod_teclea_codigo(R_TECLADO, bt.em_codigo);
	HASTA(20, ap(R_TECLADO)->estado == A_LISTO);
	a = ap(R_TECLADO);
	mira(a->emparejado && a->estado == A_LISTO && mod_protocolo(R_TECLADO) == 0, "el teclado: emparejado (el código tecleado), SDP y HID");
	mod_tecla(R_TECLADO, 0x00, 0x0B);
	HASTA(2, hid_n > 0);
	mira(hid_n > 0 && hid_ult[0][2] == 0x0B, "lo que teclea (una H) llega al núcleo");
	/* el ratón, con paquetes perdidos por el camino: el H5 los manda otra vez */
	h5s_pierde(5);
	bt_empareja(dir_de(R_RATON));
	HASTA(30, ap(R_RATON)->estado == A_LISTO);
	h5_cuenta(&e, &rc, &re, &m);
	mira(ap(R_RATON)->estado == A_LISTO && h5s_perdidos > 0 && re > 0,
	     "el ratón, perdiéndose uno de cada 5 paquetes: emparejado igual (el H5 los manda otra vez)");
	printf("prueba: H5: %u mandados, %u recibidos, %u otra vez, %u malos; el chip ha tirado %d y visto %d repetidos\n", e, rc, re, m,
	       h5s_perdidos, h5s_repetidos);
	h5s_pierde(0);
	if (getenv("BT_TRAZA"))
		bt_registro_todo = 1;
	hid_ult_n[1] = 0;
	memset(hid_ult[1], 0, sizeof hid_ult[1]);
	/* (lo que quedaba por el camino, que llegue) */
	HASTA(3, mod_mueve(R_RATON, 3, 4, 0, 0) == 0);
	HASTA(3, hid_ult_n[1]);
	mira(hid_altas[1] == 1 && hid_ult_n[1] == 5 && hid_ult[1][2] == 3, "lo que mueve el ratón llega al núcleo");
	/* (AUDITORÍA 0.8.29, AP2-1) un ACL de 600 octetos (más que los 512 de antes en
	 * hci_recoge): antes llegaba recortado sin avisar, junta() cogía lo que le faltaba
	 * del paquete siguiente y desde ahí todo descuadrado; ahora entero, y lo de detrás bien */
	{
		int k, bien = 0;
		for (k = 0; k < 3; k++) {
			hid_ult_n[1] = 0;
			memset(hid_ult[1], 0, sizeof hid_ult[1]);
			mod_l2_grande(R_RATON, 596);
			HASTA(3, mod_mueve(R_RATON, 5 + k, 2, 0, 0) == 0);
			HASTA(3, hid_ult_n[1]);
			bien += hid_ult_n[1] == 5 && hid_ult[1][2] == 5 + k && hid_ult[1][3] == 2;
		}
		mira(bien == 3, "(auditoría 0.8.29, AP2-1) por la UART, tras un ACL de 600 octetos (tres veces), lo que mueve el ratón sigue llegando bien");
	}
	/* el chip se reinicia solo (como al volver de dormir): BT.BIN lo pone en marcha otra vez */
	reinicia_pila();
	bt.uart = 1;
	mira(bt_arranca(0x0BDA, 0x8723) == 0 && h5s_firmware_bien, "otra vez desde el principio (el chip de ROM de nuevo): firmware y arranca");
	/* (BT-REINICIO, el Acer One 10 de Carlos) reiniciado en caliente: las
	 * patillas no lo apagan y sigue con su firmware a 1.500.000 con RTS/CTS */
	ua_no_apaga = 1;
	reinicia_pila();
	bt.uart = 1;
	mira(bt_arranca(0x0BDA, 0x8723) == 0 && bt.listo && h5s_baudios == 1500000 && ua_baudios == 1500000 && ua_flujo,
	     "reiniciado en caliente (sigue a 1.500.000 con su firmware): no contesta a 115200, se prueba a 1.500.000 con RTS/CTS y arranca");
	ua_no_apaga = 0;
	/* (BT-REINICIO) lo instalado: X:\FIRMWARE copiado sin nombres largos */
	{
		char a[600], b[600];
		const char *antes = carpeta_fw;
		static char corto[520];
		snprintf(corto, sizeof corto, "%s/corto", antes);
		snprintf(a, sizeof a, "mkdir -p '%s'", corto);
		if (system(a)) {}
		snprintf(a, sizeof a, "%s/rtl8723bs_fw.bin", antes), snprintf(b, sizeof b, "%s/RTL872~2.BIN", corto), rename(a, b);
		snprintf(a, sizeof a, "%s/rtl8723bs_config-OBDA8723.bin", antes), snprintf(b, sizeof b, "%s/RTL872~1.BIN", corto);
		{
			FILE *x = fopen(a, "rb"), *y = fopen(b, "wb");
			u8 t[4096];
			int k = x ? fread(t, 1, sizeof t, x) : 0;
			if (y) fwrite(t, 1, k, y), fclose(y);
			if (x) fclose(x);
		}
		snprintf(b, sizeof b, "%s/LICENC~1.TXT", corto);
		{ FILE *y = fopen(b, "wb"); if (y) fputs("licencia", y), fclose(y); }
		/* (el chip de mentira sigue leyendo el de verdad de «antes» para saber qué esperar) */
		snprintf(a, sizeof a, "cp '%s/RTL872~2.BIN' '%s/rtl8723bs_fw.bin'", corto, antes);
		if (system(a)) {}
		carpeta_fw = corto;
		fw_por_contenido = 0;
		reinicia_pila();
		bt.uart = 1;
		mira(bt_arranca(0x0BDA, 0x8723) == 0 && h5s_firmware_bien && fw_por_contenido == 2,
		     "el firmware con los nombres cortos de INSTALAR (RTL872~2.BIN, RTL872~1.BIN): se reconoce por dentro y arranca");
		snprintf(a, sizeof a, "rm -rf '%s'", corto);
		if (system(a)) {}
		carpeta_fw = antes;
	}
	printf("prueba: el chip ha visto %d cosas mal hechas\n", h5s_fallos);
	mira(!h5s_fallos, "la RTL8723BS de mentira no ha visto nada mal hecho");
	bt.uart = 0;
	borra("rtl8723bs_fw.bin");
	borra("rtl8723bs_config-OBDA8723.bin");
}

int main(int argc, char **argv)
{
	if (argc > 1)
		carpeta_fw = argv[1];
	setvbuf(stdout, 0, _IONBF, 0);
	prueba_generico();
	prueba_reconectar();
	prueba_malos();
	prueba_intel();
	prueba_ble();
	prueba_ble_informes();
	prueba_ble_sin_pedir();
	prueba_sin_pedir_brdr();
	prueba_gatt_atras();
	prueba_sdp_inflado();
	prueba_mando();
	prueba_uart();
	if (getenv("BT_FW_REAL"))
		prueba_uart_real(getenv("BT_FW_REAL"));
	printf("prueba: el modelo ha visto %d cosas mal hechas\n", mod_fallos);
	if (mod_fallos)
		fallos++;
	printf("Bluetooth en el anfitrión: %d comprobaciones, %d fallos\n", compr, fallos);
	return fallos != 0;
}
