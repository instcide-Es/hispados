/* servicio64.c - BTD, el servicio Bluetooth de Hispa-64 (docs/64/HISPA-64.md,
 * sección 51): la pila de Hispa-Pentium (castel/nucleo32/bt: hci.c, l2cap.c,
 * le.c, intel.c, claves.c, aes.c; la pila «no sabe dónde corre», bt.h) con
 * lo que pone la plataforma, aquí: el USB por las llamadas 620 a 629 del
 * núcleo (usbbt64.cas), el reloj, el registro, los archivos, el azar.
 *
 * Lo lanza el núcleo (uid 0) cuando hay un adaptador Bluetooth USB (la clase
 * E0/01/01: el Intel 8087:0A2A de la Wireless 7265 del ASUS GL553VD): se
 * apunta (la 620), espera a su adaptador (la 621), lo pone en marcha
 * (hci.c, y antes intel.c con los de Intel), y en cada vuelta recoge lo que
 * llega (la 623), atiende lo que piden la orden BT y la ventana BLUETOOTH
 * (la 627 y la 628) y le dice al núcleo cómo está (la 625). Lo que teclean
 * y mueven los teclados y ratones (y los mandos) va al núcleo por la 624,
 * como los USB.
 *
 * Lo suyo, en /casa/.hispa/bt (si no hay casa, /tmp/bt: no se recuerda):
 *   BT.INI  los emparejados y si está encendido (las claves, cifradas)
 *   BT.LLV  la llave de este equipo para ellas (16 octetos al azar)
 *   BT.LOG  lo que pasa, nuevo en cada arranque, SIN claves ni códigos y con
 *           las direcciones recortadas a sus dos últimos octetos
 * Con «--registro=CARPETA», BT.LOG va también ahí (la memoria USB de las
 * pruebas del taller). El firmware de Intel (ibt-*, de linux-firmware: no
 * es libre, no va con el sistema) se busca donde WIFID busca el suyo:
 * /casa/firmware, /sistema/firmware, «firmware» y «EFI/HISPA64/firmware» de
 * cada partición (sin cuentas de usuario) y la unidad; el 0A2A funciona con
 * lo de su ROM si falta su parche (ibt-hw-37.8.*.bseq), y se dice.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/random.h>
#include "bt.h"
#include "bt64.h"

int claves_texto(char *t, int cabe, const u8 llv[16], int encendido);
int claves_lee(const char *t, const u8 llv[16], int *encendido);

static int quiere_encendido = 1;
static u8 llv[16];
static int guardar, cambio_estado, por_serie;
static u32 guardar_desde;
static char adaptador[64];
static int estado_bt = BTE_SIN_ADAPTADOR;
static char carpeta[64] = "/tmp/bt";
static char registro_extra[200];
static volatile sig_atomic_t acabar;

/* ============================================================ formatear */
int formatear(char *d, int cabe, const char *p, ...)
{
	va_list va;
	int r;

	va_start(va, p);
	r = vsnprintf(d, cabe, p, va);
	va_end(va);
	if (r >= cabe)
		r = cabe - 1;
	return r < 0 ? 0 : r;
}

/* ============================================================== el reloj */
static unsigned long long ns0;
static unsigned long long ns(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (unsigned long long)t.tv_sec * 1000000000ull + t.tv_nsec;
}

u32 bt_tics(void) { return (u32)((ns() - ns0) / 10000000ull); }

/* =============================================================== el USB */
int tr_envia(int clase, const u8 *d, int n)
{
	long r = bt_sc(SYS_BT_ENVIA, clase, (long)d, n);

	return r < 0 ? -1 : (int)r;
}

/* espera: en tics (centésimas); el bit 31 (en Hispa-Pentium, sin dormir) no hace falta aquí */
int tr_recibe(u8 *d, int cabe, int *de, u32 espera)
{
	long r = bt_sc(SYS_BT_RECIBE, (long)d, cabe, (long)(espera & 0xFFFF) * 10);

	if (r == -4)
		return 0;
	if (r < 0)
		return -1;
	*de = (int)(r >> 16);
	return (int)(r & 0xFFFF);
}

/* (la UART de las tabletas Bay Trail: no hay en Hispa-64) */
int ua_envia(const u8 *d, int n) { return -1; }
int ua_recibe(u8 *d, int cabe, u32 espera) { return -1; }
int ua_velocidad(u32 baudios, int flujo) { return -1; }
int ua_reinicia(void) { return -1; }
int bt_antena(u32 v[9]) { return -1; }

void bt_hid(int op, int ranura, int clase, const u8 *d, int n)
{
	bt_sc(SYS_BT_HID, op | ranura << 8 | clase << 16, (long)d, n);
}

void bt_azar(void *d, u32 n)
{
	u8 *p = d;

	while (n) {
		long k = getrandom(p, n > 256 ? 256 : n, 0);
		if (k <= 0) {
			u32 i;
			unsigned long long t = ns();
			for (i = 0; i < n; i++)
				p[i] = (u8)((t >> (8 * (i & 7))) ^ (i * 131));
			return;
		}
		p += k, n -= k;
	}
}

void bt_guarda(void)
{
	guardar = 1;
	guardar_desde = bt_tics();
}

void bt_estado_cambia(void) { cambio_estado = 1; }

/* un nombre que llega (UTF-8): tal cual, sin lo de control ni lo que no sea UTF-8 */
void bt_a_437(char *d, const u8 *s, int n, int cabe)
{
	int i = 0, k = 0;

	while (i < n && s[i] && k < cabe - 1) {
		u8 c = s[i];
		int l = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0, j;
		if (!l || i + l > n || k + l > cabe - 1) {
			d[k++] = '?';
			i++;
			continue;
		}
		for (j = 1; j < l; j++)
			if ((s[i + j] & 0xC0) != 0x80)
				break;
		if (j < l) {
			d[k++] = '?';
			i++;
			continue;
		}
		if (l == 1 && c < 32)
			d[k++] = '?';
		else
			memcpy(d + k, s + i, l), k += l;
		i += l;
	}
	d[k] = 0;
}

/* ============================================================ los archivos */
static void ruta(char *d, int cabe, const char *nombre) { snprintf(d, cabe, "%s/%s", carpeta, nombre); }

static long lee_archivo(const char *r, void *d, long cabe)
{
	int f = open(r, O_RDONLY);
	long n, t = 0;

	if (f < 0)
		return -1;
	while (t < cabe && (n = read(f, (char *)d + t, cabe - t)) > 0)
		t += n;
	close(f);
	return t;
}

static int escribe_en(const char *r, const void *d, long n, int al_final)
{
	int f = open(r, O_WRONLY | O_CREAT | (al_final ? O_APPEND : O_TRUNC), 0600);
	long e = 0;

	if (f < 0)
		return -1;
	if (n > 0)
		e = write(f, d, n);
	if (!al_final)
		fsync(f);
	close(f);
	return e == n ? 0 : -1;
}

static int escribe(const char *nombre, const void *d, long n, int al_final)
{
	char r[128];

	ruta(r, sizeof r, nombre);
	return escribe_en(r, d, n, al_final);
}

/* ============================================================== BT.LOG */
static char pend[16384];
static int pend_n, cada_linea = 1;

static void vuelca(void)
{
	if (pend_n) {
		escribe("BT.LOG", pend, pend_n, 1);
		if (registro_extra[0])
			escribe_en(registro_extra, pend, pend_n, 1);
		pend_n = 0;
	}
}

void bt_log(const char *f, ...)
{
	char l[400], s[440];
	va_list va;
	u32 t = bt_tics();
	int n, k;

	va_start(va, f);
	n = vsnprintf(l, sizeof l, f, va);
	va_end(va);
	if (n >= (int)sizeof l)
		n = sizeof l - 1;
	while (n > 0 && (l[n - 1] == '\n' || l[n - 1] == '\r'))
		l[--n] = 0;
	if (por_serie) {
		k = snprintf(s, sizeof s, "bt: %s\n", l);
		if (k > 0)
			write(1, s, k < (int)sizeof s ? k : (int)sizeof s - 1);
	}
	k = snprintf(s, sizeof s, "%5u,%02u  %s\n", t / 100, t % 100, l);
	if (k >= (int)sizeof s)
		k = sizeof s - 1;
	if (pend_n + k > (int)sizeof pend)
		vuelca();
	memcpy(pend + pend_n, s, k);
	pend_n += k;
	if (cada_linea)
		vuelca();
}

/* ======================================================== los firmwares */
static int hay_cuentas(void)
{
	return access("/casa/.hispa/usuarios", F_OK) == 0;
}

int bt_firmware(const char *nombre, u8 *d, u32 cabe)
{
	static char c[24][80];
	char r[200], mirado[600];
	int nc = 0, i, k = 0;
	long n = -1;

	snprintf(c[nc++], sizeof c[0], "/casa/firmware");
	snprintf(c[nc++], sizeof c[0], "/sistema/firmware");
	if (!hay_cuentas()) {
		/* (sin cuentas: también la memoria USB y las demás particiones; con
		 * ellas, no: el firmware lo lee un servicio de uid 0, y lo de una
		 * memoria lo pondría cualquiera) */
		DIR *dd = opendir("/");
		struct dirent *e;
		while (dd && (e = readdir(dd)) && nc < 22) {
			if (e->d_type != DT_DIR || e->d_name[0] == '.' || !strcmp(e->d_name, "casa") || !strcmp(e->d_name, "sistema") || !strcmp(e->d_name, "proc") ||
			    !strcmp(e->d_name, "dev") || !strcmp(e->d_name, "tmp") || !strcmp(e->d_name, "etc") || !strcmp(e->d_name, "lib") ||
			    !strcmp(e->d_name, "sys") || strlen(e->d_name) > 40)
				continue;
			snprintf(c[nc++], sizeof c[0], "/%s/firmware", e->d_name);
			snprintf(c[nc++], sizeof c[0], "/%s/EFI/HISPA64/firmware", e->d_name);
		}
		if (dd)
			closedir(dd);
	}
	c[nc++][0] = 0;		/* la unidad */
	mirado[0] = 0;
	for (i = 0; i < nc && n < 0; i++) {
		snprintf(r, sizeof r, "%s/%s", c[i], nombre);
		n = lee_archivo(r, d, cabe);
		if (k < (int)sizeof mirado - 90)
			k += snprintf(mirado + k, sizeof mirado - k, "%s%s/", k ? ", " : "", c[i][0] ? c[i] : "(la unidad)");
	}
	if (n < 0)
		bt_log("Firmware %s: no está (mirado en %s)\n", nombre, mirado);
	else
		bt_log("Firmware %s: %ld octetos (%s)\n", nombre, n, r);
	return (int)n;
}

/* ============================================================== BT.INI */
static void lee_llave(void)
{
	char r[128];

	ruta(r, sizeof r, "BT.LLV");
	if (lee_archivo(r, llv, 16) == 16)
		return;
	bt_azar(llv, 16);
	if (escribe("BT.LLV", llv, 16, 0) < 0)
		bt_log("BT.LLV: no se puede guardar la llave: las claves no se recordarán\n");
	else
		bt_log("BT.LLV: llave nueva para cifrar las claves de BT.INI\n");
}

static void lee_ini(void)
{
	static char t[20000];
	char r[128];
	long n;
	int k;

	ruta(r, sizeof r, "BT.INI");
	n = lee_archivo(r, t, sizeof t - 1);
	if (n <= 0)
		return;
	t[n] = 0;
	k = claves_lee(t, llv, &quiere_encendido);
	if (strstr(t, "\nRegistro=TODO") || !strncmp(t, "Registro=TODO", 13))
		bt_registro_todo = 1;
	bt_log("BT.INI: %u emparejados; %s%s\n", k, quiere_encendido ? "encendido" : "apagado", bt_registro_todo ? "; registro de todo" : "");
}

static void guarda_ini(void)
{
	static char t[20000];
	int n;

	guardar = 0;
	n = claves_texto(t, sizeof t, llv, quiere_encendido);
	if (bt_registro_todo && n + 20 < (int)sizeof t)
		n += snprintf(t + n, sizeof t - n, "Registro=TODO\r\n");
	if (escribe("BT.INI", t, n, 0) < 0)
		bt_log("BT.INI: no se puede guardar\n");
	memset(t, 0, sizeof t);
}

/* ============================================= lo que piden la orden y la ventana */
static void dice_estado(void)
{
	char t[80];
	int i, emp = 0, con = 0, con2 = 0;

	cambio_estado = 0;
	for (i = 0; i < MAX_APARATOS; i++) {
		if (aparatos[i].usado && aparatos[i].emparejado)
			emp++;
		if (aparatos[i].usado && aparatos[i].estado == A_LISTO && aparatos[i].es_hid)
			con++;
		if (aparatos[i].usado && aparatos[i].conectado)
			con2 = 1;
	}
	if (estado_bt == BTE_ENCENDIDO || estado_bt == BTE_APAGADO)
		snprintf(t, sizeof t, "%s; %u emparejados, %u conectados", estado_bt == BTE_ENCENDIDO ? "encendido" : "apagado", emp, con);
	else if (estado_bt == BTE_FALLO)
		snprintf(t, sizeof t, "no se ha podido poner en marcha (BT.LOG)");
	else
		snprintf(t, sizeof t, "sin adaptador");
	bt_sc(SYS_BT_ESTADO, estado_bt | (bt.buscando || bt.buscando_le || bt.em == EM_EN_CURSO || bt.em == EM_TECLEAR || bt.em == EM_COMPARAR ||
					  bt.em == EM_PIN ? 0x100 : 0) | (con2 ? 0x200 : 0) |
	      (bt.em == EM_EN_CURSO || bt.em == EM_TECLEAR || bt.em == EM_COMPARAR || bt.em == EM_PIN ? 0x400 : 0), (long)t, 0);
}

static struct bt_estado est;

static void atiende(struct bt_pedido *p)
{
	u32 r = 0;

	switch (p->op) {
	case BO_ESTADO:
		memset(&est, 0, sizeof est);
		est.estado = estado_bt;
		memcpy(est.adaptador, adaptador, sizeof est.adaptador);
		bt_lista(&est);
		if (estado_bt == BTE_FALLO && !est.aviso[0])
			snprintf(est.aviso, sizeof est.aviso, "No se ha podido poner en marcha: lo dice BT.LOG");
		bt_sc(SYS_BT_CONTESTA, (long)&est, sizeof est, 0);
		return;
	case BO_ENCENDER:
		quiere_encendido = 1;
		r = bt_enciende() < 0;
		if (!r)
			estado_bt = BTE_ENCENDIDO;
		bt_guarda();
		break;
	case BO_APAGAR:
		quiere_encendido = 0;
		bt_apaga();
		if (bt.listo)
			estado_bt = BTE_APAGADO;
		bt_guarda();
		break;
	case BO_BUSCAR:
		bt_busca();
		break;
	case BO_EMPAREJAR:
		r = !p->admin ? 1 : bt_empareja(p->dir) < 0 ? 2 : 0;
		break;
	case BO_OLVIDAR:
		r = !p->admin ? 1 : bt_olvida(p->dir) < 0 ? 2 : 0;
		break;
	case BO_RESPONDER:
		bt_responde(p->a);
		break;
	case BO_CANCELAR:
		bt_cancela();
		break;
	case BO_CONECTAR:
		r = bt_conecta(p->dir) < 0 ? 2 : 0;
		break;
	case BO_DESCONECTAR:
		r = 2;
		break;
	default:
		r = 2;
	}
	dice_estado();
	bt_sc(SYS_BT_CONTESTA, (long)&r, 4, 0);
}

/* ============================================================ el bucle */
static void nombre_adaptador(struct bt_info *i)
{
	const char *q = "";

	if (i->fabricante == 0x8087)
		switch (i->producto) {
		case 0x07DC: q = " (Wireless 7260)"; break;
		case 0x0A2A: q = " (Wireless 7265/3165)"; break;
		case 0x0A2B: q = " (Wireless 8260/8265)"; break;
		case 0x0AAA: q = " (Wireless 9460/9560)"; break;
		case 0x0025: q = " (Wireless 9160/9260)"; break;
		case 0x0026: q = " (Wi-Fi 6 AX201)"; break;
		case 0x0029: q = " (Wi-Fi 6 AX200)"; break;
		case 0x0032: q = " (Wi-Fi 6E AX210)"; break;
		case 0x0033: q = " (Wi-Fi 6E AX211)"; break;
		}
	snprintf(adaptador, sizeof adaptador, "%s %04X:%04X%s",
		 i->fabricante == 0x8087 ? "Intel" : i->fabricante == 0x0A12 ? "CSR" : i->fabricante == 0x0BDA ? "Realtek" :
		 i->fabricante == 0x13D3 ? "IMC Networks" : i->fabricante == 0x0A5C ? "Broadcom" : i->fabricante == 0x0CF3 ? "Qualcomm Atheros" : "USB",
		 i->fabricante, i->producto, q);
}

static void al_cortar(int s) { acabar = 1; }

static int carpeta_buena(const char *c)
{
	char r[128];
	int f;

	snprintf(r, sizeof r, "%s/.prueba", c);
	f = open(r, O_WRONLY | O_CREAT | O_TRUNC, 0600);
	if (f < 0)
		return 0;
	close(f);
	unlink(r);
	return 1;
}

static int servicio(void)
{
	struct bt_info info;
	u32 visto = 0xFFFFFFFF, ult, arrancado;
	static u8 pedido[320];
	long r;

	if (bt_sc(SYS_BT_APUNTA, 0, 0, 0) != 0) {
		fprintf(stderr, "BTD: el núcleo no deja apuntarse como el servicio Bluetooth (¿ya hay otro? ¿no es el administrador?)\n");
		return 1;
	}
	signal(SIGTERM, al_cortar);
	signal(SIGINT, al_cortar);
	mkdir("/casa/.hispa", 0700);
	mkdir("/casa/.hispa/bt", 0700);
	if (carpeta_buena("/casa/.hispa/bt") || hay_cuentas())
		snprintf(carpeta, sizeof carpeta, "/casa/.hispa/bt");
	else {
		mkdir("/tmp/bt", 0700);
		snprintf(carpeta, sizeof carpeta, "/tmp/bt");
	}
	ult = arrancado = bt_tics();
	escribe("BT.LOG", "", 0, 0);
	bt_log("Hispa-64: el servicio Bluetooth (BTD, la pila %s de Hispa-Pentium), pid %d; lo suyo en %s. Sin claves ni códigos en este archivo; de las direcciones, solo los 2 últimos octetos.\n",
	       BT_VERSION, (int)getpid(), carpeta);
	if (registro_extra[0])
		bt_log("BT.LOG va también a %s\n", registro_extra);
	{
		/* el nombre del equipo (el de la red, si lo tiene) */
		char h[64] = "";
		if (gethostname(h, sizeof h) < 0 || !h[0] || !strcmp(h, "localhost"))
			snprintf(h, sizeof h, "Hispa-64");
		snprintf(bt.nombre, sizeof bt.nombre, "%s", h);
	}
	lee_llave();
	lee_ini();
	dice_estado();
	while (!acabar) {
		long n = bt_sc(SYS_BT_INFO, 0, (long)&info, 0);
		if (n <= 0) {
			if (estado_bt != BTE_SIN_ADAPTADOR) {
				bt_log("Sin adaptador Bluetooth\n");
				estado_bt = BTE_SIN_ADAPTADOR;
				bt.listo = 0;
				adaptador[0] = 0;
				dice_estado();
			}
			visto = 0xFFFFFFFF;
		} else if (info.cambios != visto) {
			visto = info.cambios;
			nombre_adaptador(&info);
			bt_log("Adaptador: %s (aparato USB %u)\n", adaptador, info.aparato);
			cada_linea = 1;
			if (bt_arranca(info.fabricante, info.producto) < 0) {
				estado_bt = BTE_FALLO;
				bt_log("DIAGNOSTICO: el adaptador %s no se ha podido poner en marcha. Mande este archivo (BT.LOG) para arreglarlo.\n", adaptador);
			} else {
				estado_bt = BTE_APAGADO;
				if (quiere_encendido && bt_enciende() == 0) {
					estado_bt = BTE_ENCENDIDO;
					bt_reconecta_todos();
				}
				bt_log("Listo: %s\n", estado_bt == BTE_ENCENDIDO ? "encendido" : "apagado (se enciende desde la ventana del Bluetooth)");
			}
			dice_estado();
		}
		if (bt.listo)
			bt_vuelta();
		else {
			struct timespec t = { 0, estado_bt == BTE_SIN_ADAPTADOR ? 200000000 : 100000000 };
			nanosleep(&t, 0);
		}
		r = bt_sc(SYS_BT_SIGUIENTE, (long)pedido, 0, 0);
		if (r >= (long)sizeof(struct bt_pedido))
			atiende((struct bt_pedido *)pedido);
		if (guardar && bt_tics() - guardar_desde > 100)
			guarda_ini();
		if (cambio_estado)
			dice_estado();
		/* (tras el primer minuto, BT.LOG se vuelca cada segundo y no en cada línea) */
		if (cada_linea && bt_tics() - arrancado > 6000)
			cada_linea = 0;
		if (bt_tics() - ult > 100) {
			ult = bt_tics();
			vuelca();
		}
	}
	if (guardar)
		guarda_ini();
	bt_log("BTD se acaba\n");
	vuelca();
	return 0;
}

int main(int argc, char **argv)
{
	int k;

	ns0 = ns();
	for (k = 1; k < argc; k++) {
		if (!strcmp(argv[k], "--serie"))
			por_serie = 1;
		else if (!strncmp(argv[k], "--registro=", 11))
			snprintf(registro_extra, sizeof registro_extra, "%s/BT.LOG", argv[k] + 11);
		else {
			printf("BTD: el servicio Bluetooth de Hispa-64 (lo arranca el núcleo si hay un adaptador).\n"
			       "  BTD [--serie] [--registro=CARPETA]\n"
			       "Lo que hace se ve con la orden BT y en la ventana Bluetooth del escritorio.\n");
			return 0;
		}
	}
	/* (con «btlog=CARPETA» en la línea del núcleo, el núcleo lo lanza con «--registro=CARPETA») */
	return servicio();
}
