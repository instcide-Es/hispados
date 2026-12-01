/* remota.c - (REMOTA) «Dejar entrar a Claude»: la consola remota de
 * Hispa-Pentium (SSHD /REMOTA), la de CONSOLA de Hispa-DOS 386/486 pasada a
 * Pentium y cifrada: es el servidor SSH de SSHD.BIN (curve25519,
 * ssh-ed25519, chacha20-poly1305), pero
 *
 *   - solo escucha MIENTRAS SU VENTANA ESTÁ ABIERTA (en el puerto 2323, el
 *     de la consola de Hispa-486: el mismo reenvío del router); al cerrarla,
 *     el puerto se cierra (las escuchas de un programa acaban con él);
 *   - la «contraseña» es un CÓDIGO DE 6 CIFRAS que solo se ve en la
 *     pantalla, de un solo uso (una conexión) y que vale 60 s; sin código
 *     vigente no entra nadie. (REMOTA-SEGURA) Los fallos se cuentan seguidos
 *     (no vuelven a 0 con un código nuevo, ni al caducar) y por origen (la
 *     IP): cada tres seguidos, otro código y una pausa sin aceptar a nadie
 *     (30 s, y el doble cada vez, hasta 16 min); tres desde una misma IP, y
 *     esa IP no entra en la pausa suya (igual). Una conexión que no da el
 *     código en 20 s cuenta como un fallo de su IP (que no ocupe la puerta);
 *   - (REMOTA-SEGURA) abrirla pide SIEMPRE, en su ventana, el nombre y la
 *     contraseña de un administrador (la comprueba el núcleo); sin usuarios,
 *     lo confirma el que está delante en la ventanita del núcleo (la 157).
 *     Sin escritorio (sin su ventana a la vista) no se abre;
 *   - (REMOTA-SEGURA) quien entra es una VISITA (Tarea.visita, en el núcleo):
 *     sin sello, sin el modo administrador ni nada de administrador; solo lee
 *     los registros y C:\REMOTA (la carpeta de intercambio: lo que el dueño
 *     quiera enseñar), y solo escribe en C:\REMOTA (permisos.cas). Nada de
 *     \HISPA (las llaves, AUTORIZA.TXT, las contraseñas, CORTAFUE.INI...).
 *     «Echar», salir o cerrar la ventana acaba todo lo que lanzó la visita
 *     (también lo suelto): al cerrar no queda ninguna puerta;
 *   - (REMOTA-SEGURA) el cortafuegos (rcorta.cas) solo deja entrar sin regla
 *     a esta tarea, y solo mientras la ventana está abierta (la 202, 4);
 *   - (REMOTA-SEGURA) la huella de la llave del equipo se ve GRANDE en la
 *     ventana: el cliente (tools/remota_pentium.py abrir ... --huella) la
 *     comprueba ANTES de mandar el código, y sin ella no lo manda;
 *   - quien entra, cuándo y lo que hace se apunta en \HISPA\REMOTA.LOG, y en
 *     la ventana se ve quién está dentro, con un botón «Echar».
 *
 * Dentro: la Consola (ORDENES), órdenes sueltas (ssh ... orden) y copiar
 * archivos (remota:leer RUTA y remota:escribir RUTA, en sshd.c, con las
 * mismas reglas de la visita). El cliente del otro lado:
 * tools/remota_pentium.py (OpenSSH con ControlMaster: un código para toda
 * una visita). docs/PENTIUM.md, «La consola remota».
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ssh.h"
#include "remota.h"
#include "cripto.h"
#include "monocypher.h"

#ifndef SC_ADMIN
#define SC_ADMIN 157		/* el modo administrador: 0 pedirlo (lo pregunta el núcleo), 1 dejarlo */
#endif
#ifndef SC_DIBUJAR
#define SC_DIBUJAR 34
#endif

int remota;

#define V_ANCHO 600
#define V_ALTO 560
#define FONDO 0xF4F8FE
#define TINTA 0x1A2A44
#define SUAVE 0x5A6E8C
#define AZUL 0x2F74D0
#define ROJO 0xC0504D
#define VERDE 0x3FA24C

static u32 puerto = 2323, caduca = 60;
static u32 v;				/* la ventana (0: en texto) */
static char codigo[8];			/* el vigente («» si no hay) */
static u32 cod_desde, previo;
static int fallos;			/* (REMOTA-SEGURA) seguidos, sin acertar: no vuelven a 0 con un código nuevo */
static u32 pausa_hasta, pausa_s;	/* sin aceptar a nadie hasta ese tic */
static int en_pausa, pausa_avisada;
/* (REMOTA-SEGURA) los fallos de cada origen (las últimas IP que han llegado) */
struct origen {
	u32 ip, fallos, pausa_hasta, pausa_s, visto;
	int en_pausa, avisado;
};
#define N_ORIGENES 32	/* (0.8.15, R5) antes 8: con 9 IP se desalojaba una en pausa */
static struct origen origenes[N_ORIGENES];
static u32 ip_ahora;			/* la de la conexión que se atiende */
static int echar, cerrar, echado;
static int dentro;			/* hay alguien conectado */
static char dentro_txt[120];
static u32 dentro_desde;
static char ip_txt[24];
static struct ficha_u adm;		/* el administrador que la abrió */
static int con_adm;
static char huella[64];
static char eventos[4][96];
static u32 ult_pinta;
static u32 ult_ip;
static char ip_local[20], ip_ts[20];

/* ---- la hora y el registro ---- */
static void hora(char *t, int cabe, int con_fecha)
{
	u32 f = sc(SC_DATO, DATO_FECHA, 0, 0), d = f >> 16, h = f & 0xFFFF;

	if (con_fecha)
		formatear(t, cabe, "%02u/%02u/%04u %02u:%02u:%02u", d & 31, d >> 5 & 15, (d >> 9) + 1980, h >> 11, h >> 5 & 63, (h & 31) * 2);
	else
		formatear(t, cabe, "%02u:%02u", h >> 11, h >> 5 & 63);
}

static int al_final(const char *ruta, const char *t, u32 n)
{
	u32 a = sc(SC_ABRIR, (u32)ruta, 3, 0), r;

	if (ES_ERROR(a))
		a = sc(SC_ABRIR, (u32)ruta, 2, 0);
	if (ES_ERROR(a))
		return -1;
	r = sc(SC_ESCRIBIR_ARCHIVO, a, (u32)t, n);
	sc(SC_CERRAR, a, 0, 0);
	return r == n ? 0 : -1;
}

static void pinta(void);

/* una línea en REMOTA.LOG (\HISPA; con una base de antes, que no lo deja,
 * en \HISPA\SSH), en la lista de la ventana y en el registro */
static void apunta(const char *f, ...)
{
	char l[300], t[360], r[80], hh[24];
	__builtin_va_list va;
	int i;

	__builtin_va_start(va, f);
	vformatear(l, sizeof l, f, va);
	__builtin_va_end(va);
	h_apunta("remota: %s", l);
	hora(hh, sizeof hh, 1);
	formatear(t, sizeof t, "%s  %s\r\n", hh, l);
	h_ruta(r, sizeof r, "REMOTA.LOG");
	if (al_final(r, t, strlen(t)) < 0) {
		h_ruta(r, sizeof r, "SSH\\REMOTA.LOG");
		al_final(r, t, strlen(t));
	}
	for (i = 0; i < 3; i++)
		memcpy(eventos[i], eventos[i + 1], sizeof eventos[0]);
	hora(hh, sizeof hh, 0);
	formatear(eventos[3], sizeof eventos[3], "%s %s", hh, l);
}

/* ---- el código ---- */
static void nuevo_codigo(const char *por_que)
{
	u32 x, lim = 0xFFFFFFFFu - (0xFFFFFFFFu % 900000u) - 1;

	do {
		do
			h_azar(&x, 4);
		while (x > lim);
		x = 100000 + x % 900000;
	} while (x == previo);
	previo = x;
	formatear(codigo, sizeof codigo, "%06u", x);
	x = 0;
	cod_desde = h_tics();
	(void)por_que;		/* (REMOTA-SEGURA) los fallos seguidos, no: siguen contando */
	pinta();
}

static void sin_codigo(void)
{
	crypto_wipe(codigo, sizeof codigo);
	codigo[0] = 0;
}

/* (REMOTA-SEGURA) la ficha de un origen (la IP); si no la tiene, la más
 * vieja que no está en pausa */
static struct origen *origen_de(u32 ip)
{
	int i, k = -1;

	for (i = 0; i < N_ORIGENES; i++)
		if (origenes[i].ip == ip)
			return &origenes[i];
	for (i = 0; i < N_ORIGENES; i++)
		if (!origenes[i].en_pausa && (k < 0 || origenes[i].visto < origenes[k].visto))
			k = i;
	if (k < 0) {
		/* (0.8.15, R5) todas en pausa: la que llega no echa a ninguna (antes,
		 * la 0: su pausa se olvidaba); entra en una de sobra, ya en pausa */
		static struct origen sobra;
		memset(&sobra, 0, sizeof sobra);
		sobra.ip = ip;
		sobra.visto = h_tics();
		sobra.en_pausa = 1;
		sobra.avisado = 1;
		sobra.pausa_s = 30;
		sobra.pausa_hasta = h_tics() + 30 * h_hz;
		return &sobra;
	}
	memset(&origenes[k], 0, sizeof origenes[k]);
	origenes[k].ip = ip;
	return &origenes[k];
}

/* ¿está ese origen en su pausa? (y, si ya ha pasado, deja de estarlo) */
static int origen_en_pausa(struct origen *o)
{
	if (o->en_pausa && (int)(o->pausa_hasta - h_tics()) <= 0) {
		o->en_pausa = 0;
		o->avisado = 0;
	}
	return o->en_pausa;
}

/* un fallo del origen de la conexión que se atiende: al tercero, su pausa */
static void falla_origen(void)
{
	struct origen *o = origen_de(ip_ahora);

	o->visto = h_tics();
	if (++o->fallos < 3)
		return;
	o->fallos = 0;
	o->pausa_s = o->pausa_s ? o->pausa_s * 2 : 30;
	if (o->pausa_s > 960)
		o->pausa_s = 960;
	o->pausa_hasta = h_tics() + o->pausa_s * h_hz;
	o->en_pausa = 1;
	o->avisado = 0;
	apunta("tres fallos desde %s: ese origen no entra en %u s", ip_txt, o->pausa_s);
}

/* (REMOTA-SEGURA) una conexión que no ha dado el código a tiempo (o se ha
 * quedado a medias): un fallo de su IP, para que no ocupe la puerta */
void remota_lenta(void)
{
	apunta("conexión de %s sin código a tiempo: cuenta como un fallo de ese origen", ip_txt);
	falla_origen();
}

int remota_codigo(const char *usuario, const u8 *c, u32 n)
{
	char d[8];
	u32 i, k = 0, dif = 0;
	int de3;

	if (!codigo[0] || en_pausa)
		return -1;
	if ((h_tics() - cod_desde) >= caduca * h_hz) {
		apunta("código caducado desde %s (%s)", ip_txt, usuario);
		h_dormir(2 * h_hz);
		return 0;
	}
	for (i = 0; i < n && k < 7; i++)
		if (c[i] >= '0' && c[i] <= '9')
			d[k++] = c[i];
		else if (c[i] != ' ' && c[i] != '-')
			k = 7;		/* (lo que no es una cifra: no vale) */
	if (k != 6)
		dif = 1;
	/* las 6 enteras, sin pararse en la primera distinta */
	for (i = 0; i < 6; i++)
		dif |= (u32)(u8)(i < k ? d[i] : 0) ^ (u8)codigo[i];
	crypto_wipe(d, sizeof d);
	if (!dif) {
		sin_codigo();	/* (gastado: uno por conexión) */
		return 1;
	}
	/* (REMOTA-SEGURA) seguidos (con este código o con los de antes) y por
	 * origen: esperar a que caduque el código ya no los pone a 0 */
	fallos++;
	de3 = (fallos - 1) % 3 + 1;
	apunta("código erróneo desde %s (%d de 3; %d seguidos sin acertar)", ip_txt, de3, fallos);
	h_dormir(2 * h_hz);
	falla_origen();
	if (de3 == 3) {
		pausa_s = pausa_s ? pausa_s * 2 : 30;
		if (pausa_s > 960)
			pausa_s = 960;
		pausa_hasta = h_tics() + pausa_s * h_hz;
		en_pausa = 1;
		pausa_avisada = 0;
		sin_codigo();
		apunta("tres códigos erróneos: otro código dentro de %u s (mientras, no entra nadie)", pausa_s);
		pinta();
		return -1;
	}
	return 0;
}

/* ---- quién está dentro ---- */
void remota_entra(const char *usuario)
{
	char hh[8], u[25], cli[61];

	h_copia(u, usuario[0] ? usuario : "(sin nombre)", sizeof u);
	h_copia(cli, S.v_cli, sizeof cli);
	pausa_s = 0;
	fallos = 0;		/* (REMOTA-SEGURA) ha acertado: los seguidos, a 0 (y los de su origen) */
	{
		struct origen *o = origen_de(ip_ahora);
		o->fallos = 0;
		o->pausa_s = 0;
	}
	dentro = 1;
	dentro_desde = h_tics();
	hora(hh, sizeof hh, 0);
	formatear(dentro_txt, sizeof dentro_txt, "%s desde %s (a las %s)", u, ip_txt, hh);
	apunta("ENTRA %s desde %s (%s)", u, ip_txt, cli);
	pinta();
}

void remota_hace(const char *que)
{
	char t[201];

	h_copia(t, que, sizeof t);
	apunta("  hace: %s", t);
}

/* (REMOTA-SEGURA) lo que se lanza para quien ha entrado es una VISITA (el
 * núcleo: Tarea.visita): sin sello, sin administrador, solo lee los
 * registros y C:\REMOTA y solo escribe en C:\REMOTA. Ya no es del
 * administrador que la abrió */
void remota_lanza(void)
{
	sc(SC_ENTRAR_SSH, 2, 0, 0);
}

/* (REMOTA-SEGURA) ¿puede la visita leer (o escribir) esa ruta? (remota:leer
 * y remota:escribir, que hace SSHD con su sello: las mismas reglas) */
int remota_deja(const char *ruta, int escribir)
{
	return sc(SC_ENTRAR_SSH, 3, (u32)ruta, escribir ? 1 : 0) == 1;
}

/* (REMOTA-SEGURA) acaba todo lo que lanzó la visita (también lo suelto) */
static void acaba_visita(const char *por_que)
{
	u32 n = sc(SC_ENTRAR_SSH, 5, 0, 0);

	if (!ES_ERROR(n) && n > 0)
		apunta("se acaban %u programas que dejó la visita (%s)", n, por_que);
}

/* ---- las IP ---- */
static void mira_ips(void)
{
	char r[80], e[24];
	static char t[4096];
	u32 ip = h_mi_ip();
	int n;

	if (ip)
		h_ip_a_texto(ip, ip_local);
	else
		h_copia(ip_local, "(sin red todavía)", sizeof ip_local);
	ip_ts[0] = 0;
	h_ruta(r, sizeof r, "TS\\ESTADO.TXT");
	n = h_lee_archivo(r, t, sizeof t - 1);
	if (n > 0) {
		t[n] = 0;
		if (h_ini(t, "estado", e, sizeof e) && !strcmp(e, "conectado"))
			h_ini(t, "ip", ip_ts, sizeof ip_ts);
	}
}

/* ---- la ventana ---- */
struct boton { int x, y, an, al, accion; };
static struct boton botones[3];
static int n_botones;

static void texto(int x, int y, const char *t, u32 tinta)
{
	h_texto_fondo(v, x, y, t, strlen(t), tinta, FONDO);
}

static void boton(int x, int y, int an, const char *t, int accion, u32 color)
{
	int n = strlen(t);

	h_rectangulo(v, x, y, an, 28, 0x2468C8);
	h_rectangulo(v, x + 1, y + 1, an - 2, 26, color);
	h_texto_fondo(v, x + (an - n * 8) / 2, y + 6, t, n, 0xFFFFFF, color);
	if (n_botones < 3)
		botones[n_botones++] = (struct boton){ x, y, an, 28, accion };
}

/* las cifras grandes: 5 x 7 cuadros */
static const u8 cifras[10][7] = {
	{ 14, 17, 19, 21, 25, 17, 14 }, { 4, 12, 4, 4, 4, 4, 14 }, { 14, 17, 1, 2, 4, 8, 31 }, { 31, 2, 4, 2, 1, 17, 14 },
	{ 2, 6, 10, 18, 31, 2, 2 }, { 31, 16, 30, 1, 1, 17, 14 }, { 6, 8, 16, 30, 17, 17, 14 }, { 31, 1, 2, 4, 8, 8, 8 },
	{ 14, 17, 17, 14, 17, 17, 14 }, { 14, 17, 17, 15, 1, 2, 12 },
};

static void cifra_grande(int x, int y, int c, int e, u32 color)
{
	int f, k;

	for (f = 0; f < 7; f++)
		for (k = 0; k < 5; k++)
			if (cifras[c][f] >> (4 - k) & 1)
				h_rectangulo(v, x + k * e, y + f * e, e, e, color);
}

/* ---- (REMOTA-SEGURA) la huella, grande: las letras de la huella (el
 * alfabeto de base64) de la letra del sistema (letra437.cas, 8 x 16), al
 * doble; la «l» con su pie para no confundirla con la «I» ----
 * (las mayúsculas en tinta, las minúsculas en azul y las cifras y los
 * signos en verde: así tampoco se confunden la O y el 0, ni la I y la l) */
static const u8 letras_huella[64][16] = {
	{ 0x00, 0x00, 0x00, 0x30, 0x48, 0x84, 0x84, 0x84, 0xFC, 0x84, 0x84, 0x84, 0x00, 0x00, 0x00, 0x00 },	/* A */
	{ 0x00, 0x00, 0x00, 0xF8, 0x84, 0x84, 0x84, 0xF8, 0x84, 0x84, 0x84, 0xF8, 0x00, 0x00, 0x00, 0x00 },	/* B */
	{ 0x00, 0x00, 0x00, 0x78, 0x84, 0x80, 0x80, 0x80, 0x80, 0x80, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* C */
	{ 0x00, 0x00, 0x00, 0xF0, 0x88, 0x84, 0x84, 0x84, 0x84, 0x84, 0x88, 0xF0, 0x00, 0x00, 0x00, 0x00 },	/* D */
	{ 0x00, 0x00, 0x00, 0xFC, 0x80, 0x80, 0x80, 0xF8, 0x80, 0x80, 0x80, 0xFC, 0x00, 0x00, 0x00, 0x00 },	/* E */
	{ 0x00, 0x00, 0x00, 0xFC, 0x80, 0x80, 0x80, 0xF8, 0x80, 0x80, 0x80, 0x80, 0x00, 0x00, 0x00, 0x00 },	/* F */
	{ 0x00, 0x00, 0x00, 0x78, 0x84, 0x80, 0x80, 0x9C, 0x84, 0x84, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* G */
	{ 0x00, 0x00, 0x00, 0x84, 0x84, 0x84, 0x84, 0xFC, 0x84, 0x84, 0x84, 0x84, 0x00, 0x00, 0x00, 0x00 },	/* H */
	{ 0x00, 0x00, 0x00, 0x70, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x70, 0x00, 0x00, 0x00, 0x00 },	/* I */
	{ 0x00, 0x00, 0x00, 0x1C, 0x08, 0x08, 0x08, 0x08, 0x08, 0x88, 0x88, 0x70, 0x00, 0x00, 0x00, 0x00 },	/* J */
	{ 0x00, 0x00, 0x00, 0x84, 0x88, 0x90, 0xA0, 0xC0, 0xA0, 0x90, 0x88, 0x84, 0x00, 0x00, 0x00, 0x00 },	/* K */
	{ 0x00, 0x00, 0x00, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xFC, 0x00, 0x00, 0x00, 0x00 },	/* L */
	{ 0x00, 0x00, 0x00, 0x82, 0xC6, 0xAA, 0x92, 0x92, 0x82, 0x82, 0x82, 0x82, 0x00, 0x00, 0x00, 0x00 },	/* M */
	{ 0x00, 0x00, 0x00, 0x84, 0xC4, 0xA4, 0xA4, 0x94, 0x94, 0x8C, 0x8C, 0x84, 0x00, 0x00, 0x00, 0x00 },	/* N */
	{ 0x00, 0x00, 0x00, 0x78, 0x84, 0x84, 0x84, 0x84, 0x84, 0x84, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* O */
	{ 0x00, 0x00, 0x00, 0xF8, 0x84, 0x84, 0x84, 0xF8, 0x80, 0x80, 0x80, 0x80, 0x00, 0x00, 0x00, 0x00 },	/* P */
	{ 0x00, 0x00, 0x00, 0x78, 0x84, 0x84, 0x84, 0x84, 0x84, 0x94, 0x88, 0x74, 0x00, 0x00, 0x00, 0x00 },	/* Q */
	{ 0x00, 0x00, 0x00, 0xF8, 0x84, 0x84, 0x84, 0xF8, 0xA0, 0x90, 0x88, 0x84, 0x00, 0x00, 0x00, 0x00 },	/* R */
	{ 0x00, 0x00, 0x00, 0x78, 0x84, 0x80, 0x80, 0x78, 0x04, 0x04, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* S */
	{ 0x00, 0x00, 0x00, 0xFE, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x00, 0x00, 0x00, 0x00 },	/* T */
	{ 0x00, 0x00, 0x00, 0x84, 0x84, 0x84, 0x84, 0x84, 0x84, 0x84, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* U */
	{ 0x00, 0x00, 0x00, 0x84, 0x84, 0x84, 0x84, 0x48, 0x48, 0x48, 0x30, 0x30, 0x00, 0x00, 0x00, 0x00 },	/* V */
	{ 0x00, 0x00, 0x00, 0x82, 0x82, 0x82, 0x82, 0x92, 0x92, 0xAA, 0xC6, 0x82, 0x00, 0x00, 0x00, 0x00 },	/* W */
	{ 0x00, 0x00, 0x00, 0x84, 0x84, 0x48, 0x48, 0x30, 0x48, 0x48, 0x84, 0x84, 0x00, 0x00, 0x00, 0x00 },	/* X */
	{ 0x00, 0x00, 0x00, 0x82, 0x82, 0x44, 0x28, 0x10, 0x10, 0x10, 0x10, 0x10, 0x00, 0x00, 0x00, 0x00 },	/* Y */
	{ 0x00, 0x00, 0x00, 0xFC, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x80, 0xFC, 0x00, 0x00, 0x00, 0x00 },	/* Z */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x04, 0x7C, 0x84, 0x84, 0x7C, 0x00, 0x00, 0x00, 0x00 },	/* a */
	{ 0x00, 0x00, 0x00, 0x80, 0x80, 0x80, 0xB8, 0xC4, 0x84, 0x84, 0xC4, 0xB8, 0x00, 0x00, 0x00, 0x00 },	/* b */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x84, 0x80, 0x80, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* c */
	{ 0x00, 0x00, 0x00, 0x04, 0x04, 0x04, 0x74, 0x8C, 0x84, 0x84, 0x8C, 0x74, 0x00, 0x00, 0x00, 0x00 },	/* d */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x84, 0xFC, 0x80, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* e */
	{ 0x00, 0x00, 0x00, 0x38, 0x40, 0x40, 0xF0, 0x40, 0x40, 0x40, 0x40, 0x40, 0x00, 0x00, 0x00, 0x00 },	/* f */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x74, 0x8C, 0x84, 0x84, 0x8C, 0x74, 0x04, 0x84, 0x78, 0x00 },	/* g */
	{ 0x00, 0x00, 0x00, 0x80, 0x80, 0x80, 0xB8, 0xC4, 0x84, 0x84, 0x84, 0x84, 0x00, 0x00, 0x00, 0x00 },	/* h */
	{ 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x60, 0x20, 0x20, 0x20, 0x20, 0x70, 0x00, 0x00, 0x00, 0x00 },	/* i */
	{ 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x30, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x90, 0x60, 0x00 },	/* j */
	{ 0x00, 0x00, 0x00, 0x80, 0x80, 0x80, 0x88, 0x90, 0xE0, 0x90, 0x88, 0x84, 0x00, 0x00, 0x00, 0x00 },	/* k */
	{ 0x00, 0x00, 0x00, 0x60, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x18, 0x00, 0x00, 0x00, 0x00 },	/* l (con su pie: no es la I) */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xEC, 0x92, 0x92, 0x92, 0x92, 0x92, 0x00, 0x00, 0x00, 0x00 },	/* m */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xB8, 0xC4, 0x84, 0x84, 0x84, 0x84, 0x00, 0x00, 0x00, 0x00 },	/* n */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x84, 0x84, 0x84, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* o */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xB8, 0xC4, 0x84, 0x84, 0xC4, 0xB8, 0x80, 0x80, 0x80, 0x00 },	/* p */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x74, 0x8C, 0x84, 0x84, 0x8C, 0x74, 0x04, 0x04, 0x04, 0x00 },	/* q */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xB8, 0xC4, 0x80, 0x80, 0x80, 0x80, 0x00, 0x00, 0x00, 0x00 },	/* r */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7C, 0x80, 0x78, 0x04, 0x04, 0xF8, 0x00, 0x00, 0x00, 0x00 },	/* s */
	{ 0x00, 0x00, 0x00, 0x00, 0x40, 0x40, 0xF0, 0x40, 0x40, 0x40, 0x48, 0x30, 0x00, 0x00, 0x00, 0x00 },	/* t */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x84, 0x84, 0x84, 0x84, 0x8C, 0x74, 0x00, 0x00, 0x00, 0x00 },	/* u */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x84, 0x84, 0x48, 0x48, 0x30, 0x30, 0x00, 0x00, 0x00, 0x00 },	/* v */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x82, 0x92, 0x92, 0x92, 0xAA, 0x44, 0x00, 0x00, 0x00, 0x00 },	/* w */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x84, 0x48, 0x30, 0x30, 0x48, 0x84, 0x00, 0x00, 0x00, 0x00 },	/* x */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x84, 0x84, 0x84, 0x84, 0x8C, 0x74, 0x04, 0x84, 0x78, 0x00 },	/* y */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFC, 0x08, 0x10, 0x20, 0x40, 0xFC, 0x00, 0x00, 0x00, 0x00 },	/* z */
	{ 0x00, 0x00, 0x00, 0x78, 0x84, 0x8C, 0x94, 0xA4, 0xC4, 0x84, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* 0 */
	{ 0x00, 0x00, 0x00, 0x20, 0x60, 0xA0, 0x20, 0x20, 0x20, 0x20, 0x20, 0xF8, 0x00, 0x00, 0x00, 0x00 },	/* 1 */
	{ 0x00, 0x00, 0x00, 0x78, 0x84, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0xFC, 0x00, 0x00, 0x00, 0x00 },	/* 2 */
	{ 0x00, 0x00, 0x00, 0x78, 0x84, 0x04, 0x04, 0x38, 0x04, 0x04, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* 3 */
	{ 0x00, 0x00, 0x00, 0x08, 0x18, 0x28, 0x48, 0x88, 0xFC, 0x08, 0x08, 0x08, 0x00, 0x00, 0x00, 0x00 },	/* 4 */
	{ 0x00, 0x00, 0x00, 0xFC, 0x80, 0x80, 0xF8, 0x04, 0x04, 0x04, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* 5 */
	{ 0x00, 0x00, 0x00, 0x38, 0x40, 0x80, 0xF8, 0x84, 0x84, 0x84, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* 6 */
	{ 0x00, 0x00, 0x00, 0xFC, 0x04, 0x08, 0x08, 0x10, 0x10, 0x20, 0x20, 0x20, 0x00, 0x00, 0x00, 0x00 },	/* 7 */
	{ 0x00, 0x00, 0x00, 0x78, 0x84, 0x84, 0x84, 0x78, 0x84, 0x84, 0x84, 0x78, 0x00, 0x00, 0x00, 0x00 },	/* 8 */
	{ 0x00, 0x00, 0x00, 0x78, 0x84, 0x84, 0x84, 0x84, 0x7C, 0x04, 0x08, 0x70, 0x00, 0x00, 0x00, 0x00 },	/* 9 */
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x20, 0xF8, 0x20, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00 },	/* + */
	{ 0x00, 0x00, 0x00, 0x04, 0x08, 0x08, 0x10, 0x10, 0x20, 0x20, 0x40, 0x80, 0x00, 0x00, 0x00, 0x00 },	/* / */
};

struct orden_mapa { u32 op; int x, y, ancho, alto; u32 tinta, tinta2; const void *datos; int n; };
#define HU_ESC 2			/* al doble */
#define HU_AN 8 * HU_ESC
#define HU_GRUPO 8			/* el hueco entre grupos de 4 */
#define HU_FONDO 0xFFF8DC
#define HU_MAX (24 * HU_AN + 6 * HU_GRUPO)
#define HU_FILAS 12			/* las filas 3 a 14 de la letra: con los rabos de la g, la j, la p... */
#define HU_ALTO (HU_FILAS * HU_ESC)
static u32 hu_mapa[HU_MAX * HU_ALTO];

static int letra_b64(char c)
{
	if (c >= 'A' && c <= 'Z')
		return c - 'A';
	if (c >= 'a' && c <= 'z')
		return 26 + c - 'a';
	if (c >= '0' && c <= '9')
		return 52 + c - '0';
	return c == '+' ? 62 : c == '/' ? 63 : -1;
}

/* una línea de la huella (hasta 24 letras, en grupos de 4) en (x, y) */
static int huella_linea(int x, int y, const char *t, int n)
{
	int an = n * HU_AN + ((n - 1) / 4) * HU_GRUPO, al = HU_ALTO, i, f, k, px;
	struct orden_mapa o;

	if (n <= 0 || an > HU_MAX)
		return 0;
	for (i = 0; i < an * al; i++)
		hu_mapa[i] = HU_FONDO;
	for (i = 0; i < n; i++) {
		int g = letra_b64(t[i]);
		u32 color = t[i] >= 'A' && t[i] <= 'Z' ? TINTA : t[i] >= 'a' && t[i] <= 'z' ? AZUL : 0x1E7A32;
		if (g < 0)
			continue;
		px = i * HU_AN + (i / 4) * HU_GRUPO;
		for (f = 3; f < 3 + HU_FILAS; f++)
			for (k = 0; k < 8; k++)
				if (letras_huella[g][f] >> (7 - k) & 1) {
					int dy, dx;
					for (dy = 0; dy < HU_ESC; dy++)
						for (dx = 0; dx < HU_ESC; dx++)
							hu_mapa[((f - 3) * HU_ESC + dy) * an + px + k * HU_ESC + dx] = color;
				}
	}
	o.op = 7, o.x = x, o.y = y, o.ancho = an, o.alto = HU_ALTO, o.tinta = o.tinta2 = 0, o.datos = hu_mapa, o.n = 0;
	sc(SC_DIBUJAR, v, (u32)&o, 0);
	return an;
}

#define Y_COD 96
static void pinta_cuenta(void)
{
	char t[80];
	u32 pasa, queda, ancho = 400;

	if (!v)
		return;
	h_rectangulo(v, 100, Y_COD + 70, ancho, 32, FONDO);
	if (en_pausa) {
		queda = (int)(pausa_hasta - h_tics()) > 0 ? (pausa_hasta - h_tics()) / h_hz + 1 : 0;
		formatear(t, sizeof t, "Demasiados códigos erróneos: otro dentro de %u s", queda);
		h_texto_fondo(v, (V_ANCHO - strlen(t) * 8) / 2, Y_COD + 74, t, strlen(t), ROJO, FONDO);
		return;
	}
	if (!codigo[0])
		return;
	pasa = (h_tics() - cod_desde) / h_hz;
	queda = pasa < caduca ? caduca - pasa : 0;
	h_rectangulo(v, 100, Y_COD + 70, ancho, 8, 0xD8E2F0);
	h_rectangulo(v, 100, Y_COD + 70, ancho * queda / caduca, 8, queda > 10 ? VERDE : ROJO);
	formatear(t, sizeof t, "Caduca en %u s", queda);
	h_texto_fondo(v, (V_ANCHO - strlen(t) * 8) / 2, Y_COD + 84, t, strlen(t), SUAVE, FONDO);
}

#define Y_HU (Y_COD + 178)
static void pinta(void)
{
	char t[160];
	int i, x, n;

	if (!v)
		return;
	n_botones = 0;
	h_rectangulo(v, 0, 0, V_ANCHO, V_ALTO, FONDO);
	h_rectangulo(v, 0, 0, V_ANCHO, 40, AZUL);
	h_texto_fondo(v, 16, 12, "Dejar entrar a Claude (consola remota)", 38, 0xFFFFFF, AZUL);
	texto(16, 52, "Mientras esta ventana esté abierta, quien tenga el código puede entrar", TINTA);
	texto(16, 70, "en la Consola de este equipo. Al cerrarla, nadie más puede entrar.", TINTA);
	/* el código, grande */
	h_rectangulo(v, 90, Y_COD - 6, V_ANCHO - 180, 66, 0xFFFFFF);
	if (codigo[0] && !dentro) {
		x = (V_ANCHO - (6 * 42 + 18)) / 2;
		for (i = 0; i < 6; i++)
			cifra_grande(x + i * 42 + (i >= 3 ? 18 : 0), Y_COD, codigo[i] - '0', 7, TINTA);
	} else if (dentro)
		texto((V_ANCHO - 30 * 8) / 2, Y_COD + 20, "(el código ya se ha usado)", SUAVE);
	else if (!en_pausa)
		texto((V_ANCHO - 18 * 8) / 2, Y_COD + 20, "(preparando...)", SUAVE);
	pinta_cuenta();
	texto(16, Y_COD + 108, "Dígale el código a Claude: vale 60 segundos y para una sola conexión.", TINTA);
	formatear(t, sizeof t, "Este equipo: %s   puerto %u", ip_local, puerto);
	if (ip_ts[0])
		formatear(t, sizeof t, "Este equipo: %s (Tailscale: %s)   puerto %u", ip_local, ip_ts, puerto);
	texto(16, Y_COD + 128, t, TINTA);
	/* (REMOTA-SEGURA) la huella, grande: Claude la tiene que dar igual
	 * ANTES de mandar el código (si no es esta, hay alguien en medio) */
	texto(16, Y_COD + 152, "Huella de este equipo: Claude debe decir esta misma antes de entrar", TINTA);
	h_rectangulo(v, 16, Y_HU - 6, V_ANCHO - 32, 2 * HU_ALTO + 20, HU_FONDO);
	if (strlen(huella) > 7) {
		const char *b = huella + 7;
		int nb = strlen(b), n1 = nb > 24 ? 24 : nb;
		h_texto_fondo(v, 24, Y_HU + 4, "SHA256:", 7, SUAVE, HU_FONDO);
		huella_linea(88, Y_HU, b, n1);
		if (nb > n1)
			huella_linea(88, Y_HU + HU_ALTO + 8, b + n1, nb - n1 > 24 ? 24 : nb - n1);
	}
	/* (REMOTA-SEGURA) lo que puede hacer quien entra */
	n = formatear(t, sizeof t, "Quien entra solo lee los registros y %c:\\REMOTA, y solo escribe ahí.", h_sistema);
	(void)n;
	texto(16, Y_HU + 2 * HU_ALTO + 22, t, SUAVE);
	/* quién está dentro */
	h_rectangulo(v, 16, Y_HU + 2 * HU_ALTO + 44, V_ANCHO - 32, 1, 0xA9C6EC);
#define Y_DEN (Y_HU + 2 * HU_ALTO + 56)
	if (dentro) {
		h_rectangulo(v, 16, Y_DEN + 3, 10, 10, 0x2ECC40);
		texto(32, Y_DEN, "CONECTADO:", TINTA);
		texto(120, Y_DEN, dentro_txt, TINTA);
		boton(V_ANCHO - 136, Y_DEN + 22, 120, "Echar", 1, ROJO);
	} else {
		h_rectangulo(v, 16, Y_DEN + 3, 10, 10, 0x9AA8B8);
		texto(32, Y_DEN, "Nadie conectado.", TINTA);
	}
	for (i = 1; i < 4; i++)
		if (eventos[i][0])
			h_texto_fondo(v, 16, Y_DEN + 56 + (i - 1) * 18, eventos[i], strlen(eventos[i]) > 70 ? 70 : strlen(eventos[i]), SUAVE, FONDO);
	boton(V_ANCHO - 136, V_ALTO - 40, 120, "Cerrar", 2, AZUL);
	ult_pinta = h_tics();
}

int remota_vigila(void)
{
	struct suceso e;

	if (v) {
		while (h_suceso(v, &e, 0)) {
			if (e.clase == EV_CERRAR || (e.clase == EV_TECLA && e.a == 27))
				cerrar = 1;
			if (e.clase == EV_TECLA && (e.a == 'e' || e.a == 'E') && dentro)
				echar = 1;		/* (Alt+E no hace falta: la E sola, como el botón) */
			if (e.clase == EV_RATON_BAJA) {
				int i;
				for (i = 0; i < n_botones; i++) {
					struct boton *b = &botones[i];
					if ((int)e.a >= b->x && (int)e.a < b->x + b->an && (int)e.b >= b->y && (int)e.b < b->y + b->al) {
						if (b->accion == 1 && dentro)
							echar = 1;
						if (b->accion == 2)
							cerrar = 1;
					}
				}
			}
		}
	} else {
		u32 k;
		while ((k = h_tecla(0)) != 0) {
			if (k == 27)
				cerrar = 1;
			if ((k == 'e' || k == 'E') && dentro)
				echar = 1;
		}
	}
	/* lo que pasa con el tiempo */
	if (en_pausa && (int)(pausa_hasta - h_tics()) <= 0) {
		en_pausa = 0;
		apunta("pasada la pausa: otro código");
		nuevo_codigo("Ya ha pasado la pausa.");
	}
	if (!dentro && codigo[0] && h_tics() - cod_desde >= caduca * h_hz) {
		apunta("el código ha caducado sin usarse: otro");
		nuevo_codigo("El código anterior ha caducado. El nuevo:");
	}
	if (h_tics() - ult_pinta >= h_hz) {
		u32 ip = h_mi_ip();
		if (ip != ult_ip) {
			ult_ip = ip;
			mira_ips();
			pinta();
		} else {
			ult_pinta = h_tics();
			pinta_cuenta();
		}
	}
	if (echar && dentro) {
		echar = 0;
		echado = 1;
		apunta("ECHADO por el dueño del equipo");
		return 1;
	}
	return cerrar;
}

/* ---- solo un administrador (USUARIOS) ---- */
static int busca_yo(struct ficha_u *f)
{
	u32 i;

	for (i = 0; i < 16 && sc(SC_USUARIOS, 1, i, (u32)f) == 1; i++)
		if (f->es_yo)
			return 1;
	return 0;
}

/* (0.8.15) ¿hay algún administrador con contraseña? */
static int hay_admin_con_clave(void)
{
	struct ficha_u f;
	u32 i;

	for (i = 0; i < 16 && sc(SC_USUARIOS, 1, i, (u32)&f) == 1; i++)
		if (f.admin && f.con_clave)
			return 1;
	return 0;
}

/* comprueba el nombre y la contraseña (en la página 437) de un administrador */
static int vale_admin(const char *nom437, const char *cla437)
{
	char nu[80];
	u8 cu[240];
	int i, k = 0;

	for (i = 0; nom437[i] && k < 70; i++)
		k += h_utf8_de_437((u8)nom437[i], nu + k);
	nu[k] = 0;
	if (!busca_usuario(nu, &adm) || !adm.admin)
		return 0;
	for (i = 0, k = 0; cla437[i] && k < 230; i++)
		k += h_utf8_de_437((u8)cla437[i], (char *)cu + k);
	i = entra_usuario(&adm, 0, cu, k);
	crypto_wipe(cu, sizeof cu);
	return i;
}

/* en la ventana: el nombre y la contraseña de un administrador.
 * (REMOTA-SEGURA) SIEMPRE, también si quien la abre ya es administrador: un
 * programa suyo no la abre sin que la persona de delante la escriba (el
 * nombre ya puesto, si es administrador; la comprueba el núcleo) */
static int pide_admin_ventana(void)
{
	char nom[24] = "", cla[64] = "", t[80];
	int campo = 0, nn = 0, nc = 0, fallo = 0, i, ver = 0;
	struct suceso e;
	struct ficha_u yo;

	if (busca_yo(&yo) && yo.admin) {
		h_copia(nom, yo.nombre, sizeof nom);
		nn = strlen(nom);
		campo = 1;
	}
	h_apunta("remota: pide la contraseña de un administrador en su ventana");
	for (;;) {
		h_rectangulo(v, 0, 0, V_ANCHO, V_ALTO, FONDO);
		h_rectangulo(v, 0, 0, V_ANCHO, 40, AZUL);
		h_texto_fondo(v, 16, 12, "Dejar entrar a Claude (consola remota)", 38, 0xFFFFFF, AZUL);
		texto(16, 60, "Para abrirla hace falta, cada vez, la contraseña de un administrador.", TINTA);
		texto(16, 80, "Escriba el nombre y la contraseña de un administrador:", TINTA);
		texto(40, 124, "Nombre:", TINTA);
		texto(40, 164, "Contraseña:", TINTA);
		h_rectangulo(v, 150, 118, 260, 28, campo == 0 ? AZUL : 0xA9C6EC);
		h_rectangulo(v, 152, 120, 256, 24, 0xFFFFFF);
		h_texto_fondo(v, 158, 124, nom, nn, TINTA, 0xFFFFFF);
		h_rectangulo(v, 150, 158, 260, 28, campo == 1 ? AZUL : 0xA9C6EC);
		h_rectangulo(v, 152, 160, 256, 24, 0xFFFFFF);
		/* (CLAVES, 0.8.17) «Mostrar la contraseña» (una casilla con su X:
		 * no depende del color; con un clic) y el aviso de Bloq Mayús */
		for (i = 0; i < nc && i < 30; i++)
			t[i] = ver ? cla[nc > 30 ? nc - 30 + i : i] : '*';
		h_texto_fondo(v, 158, 164, t, i, TINTA, 0xFFFFFF);
		h_rectangulo(v, 150, 196, 16, 16, TINTA);
		h_rectangulo(v, 152, 198, 12, 12, 0xFFFFFF);
		if (ver)
			h_texto_fondo(v, 154, 196, "X", 1, TINTA, 0xFFFFFF);
		texto(174, 196, "Mostrar la contraseña", TINTA);
		h_rectangulo(v, 420, 158, 176, 28, FONDO);
		if (campo == 1 && sc(SC_DATO, 19, 0, 0) == 1) {
			h_rectangulo(v, 420, 158, 176, 28, 0xB45309);
			h_rectangulo(v, 422, 160, 172, 24, 0xFEF3C7);
			h_texto_fondo(v, 428, 164, "Bloq May\xa3s est\xa0 puesto", 21, TINTA, 0xFEF3C7);
		}
		if (fallo)
			texto(40, 226, "Ese no es un administrador, o la contraseña no es esa.", ROJO);
		texto(40, 256, "Tab: el otro campo. Intro: aceptar. Esc: no abrirla.", SUAVE);
		{
			int k = 0, hay, mayus = sc(SC_DATO, 19, 0, 0) == 1;

			/* (Bloq Mayús no manda tecla: se mira cada cuarto de segundo) */
			while (!(hay = h_suceso(v, &e, 0))) {
				h_dormir(2);
				if (++k % 12 == 0 && (sc(SC_DATO, 19, 0, 0) == 1) != mayus)
					break;
			}
			if (!hay)
				continue;
		}
		if (e.clase == EV_CERRAR)
			return 0;
		if (e.clase == EV_RATON_BAJA) {
			if ((int)e.b >= 192 && (int)e.b < 216 && (int)e.a >= 146 && (int)e.a < 360)
				ver = !ver;
			else
				campo = (int)e.b >= 154;
		}
		if (e.clase != EV_TECLA)
			continue;
		if (e.a == 27)
			return 0;
		if (e.a == 9) {
			campo = !campo;
		} else if (e.a == 10 || e.a == 13) {
			if (campo == 0) {
				campo = 1;
				continue;
			}
			nom[nn] = cla[nc] = 0;
			texto(40, 204, "Un momento...                                          ", SUAVE);
			if (vale_admin(nom, cla)) {
				crypto_wipe(cla, sizeof cla);
				return 1;
			}
			crypto_wipe(cla, sizeof cla);
			nc = 0;
			fallo = 1;
			h_apunta("remota: contraseña de administrador que no vale: no se abre");
		} else if (e.a == 8) {
			if (campo == 0 && nn > 0)
				nn--;
			if (campo == 1 && nc > 0)
				nc--;
		} else if (e.a >= ' ' && e.a < 256) {
			if (campo == 0 && nn < 23)
				nom[nn++] = e.a;
			if (campo == 1 && nc < 63)
				cla[nc++] = e.a;
		}
	}
}

/* ---- la consola remota ---- */
static u32 numero(const char *a, const char *clave, u32 si_no)
{
	u32 p = 0;
	int i, n = strlen(clave);

	for (; *a; a++)
		if (h_empieza(a, clave)) {
			for (i = n; a[i] >= '0' && a[i] <= '9'; i++)
				p = p * 10 + a[i] - '0';
			return p;
		}
	return si_no;
}

int remota_principal(const char *args)
{
	u32 l, c, ip, pu, t;
	int r = 0;

	remota = 1;
	puerto = numero(args, "/PUERTO=", 2323);
	caduca = numero(args, "/CADUCA=", 60);
	if (!puerto || puerto > 65535)
		puerto = 2323;
	if (caduca < 5 || caduca > 3600)
		caduca = 60;
	/* el terminal del núcleo para el intérprete de dentro: uno por programa
	 * (desde la Consola del escritorio no se puede: ya está en uno), así que
	 * entonces se abre aparte, en su ventana */
	if (!h_hay_escritorio()) {
		h_escribe("«Dejar entrar a Claude» (la consola remota) va en el escritorio: ábrala desde el\n"
			  "menú Inicio (Sistema) o con su icono del tapiz.\n");
		return 1;
	}
	t = sc(SC_TERMINAL, 0, 0, 0);
	if (ES_ERROR(t) || t == 0) {
		char ru[40], ar[40];
		if (h_hay_escritorio()) {
			formatear(ru, sizeof ru, "%c:\\HISPA\\SSHD.BIN", h_sistema);
			formatear(ar, sizeof ar, "/REMOTA /PUERTO=%u /CADUCA=%u", puerto, caduca);
			if (!ES_ERROR(sc(SC_LANZAR_SUELTO, (u32)ru, (u32)ar, 0))) {
				h_escribe("La consola remota se abre en su ventana.\n");
				return 0;
			}
		}
		h_escribe("No queda ningún terminal del núcleo libre para la consola remota.\n");
		return 1;
	}
	/* (solo en el escritorio: lo que escribe el dueño de un terminal va a su
	 * tubo, así que en la pantalla de texto no se vería el código) */
	v = h_hay_escritorio() ? h_ventana("Dejar entrar a Claude", V_ANCHO, V_ALTO) : NO_VALE;
	if (ES_ERROR(v)) {
		h_apunta("remota: sin escritorio, no se abre");
		return 1;
	}
	/* (REMOTA-SEGURA) SIEMPRE la contraseña de un administrador, en su
	 * ventana (la comprueba el núcleo); sin usuarios (no hay contraseñas),
	 * que lo confirme el que está delante en la ventanita del núcleo: sin
	 * el modo administrador heredado, la 157 se lo pregunta a él */
	if (con_usuarios() && hay_admin_con_clave()) {
		if (pide_admin_ventana())
			con_adm = 1;
		else {
			h_apunta("remota: no la abre un administrador");
			sc(SC_CERRAR_VENTANA, v, 0, 0);
			return 1;
		}
	} else if (con_usuarios()) {
		/* (0.8.15) con usuarios, pero sin un administrador con contraseña
		 * (solo usuarios normales, como el HP Mini con Biblio2, o un
		 * administrador sin ella, como el Acer): no hay contraseña que
		 * pedir; lo confirma quien está delante de la pantalla, en la
		 * ventanita del núcleo (la 157 con el motivo 3: solo SSHD /REMOTA, sin
		 * dar el modo administrador). Antes: «la contraseña no es esa» y
		 * nadie podía abrirla */
		u32 r;

		texto(16, 60, "Confirme en la ventanita del sistema que quiere abrirla.", TINTA);
		h_apunta("remota: sin un administrador con contraseña: pide la confirmación del núcleo");
		r = sc(SC_ADMIN, 0, 3, 0);
		if (r != 1) {
			h_apunta("remota: no se ha confirmado: no se abre");
			sc(SC_CERRAR_VENTANA, v, 0, 0);
			return 1;
		}
	} else {
		sc(SC_ADMIN, 1, 0, 0);
		texto(16, 60, "Confirme en la ventanita del sistema que quiere abrirla.", TINTA);
		h_apunta("remota: pide la confirmación del núcleo (sin usuarios)");
		if (sc(SC_ADMIN, 0, 0, 0) != 1) {
			h_apunta("remota: no se ha confirmado: no se abre");
			sc(SC_CERRAR_VENTANA, v, 0, 0);
			return 1;
		}
		sc(SC_ADMIN, 1, 0, 0);	/* (y la consola, sin él) */
	}
	if (llave_equipo(1) < 0) {
		h_escribe("No se puede hacer la llave del equipo (\\HISPA\\SSH).\n");
		if (v)
			sc(SC_CERRAR_VENTANA, v, 0, 0);
		return 1;
	}
	huella_equipo(huella);
	/* (REMOTA-SEGURA) la carpeta de intercambio: lo único que escribe la visita */
	{
		char r[16];
		formatear(r, sizeof r, "%c:\\REMOTA", h_sistema);
		h_carpeta(r);
	}
	mira_ips();
	ult_ip = h_mi_ip();
	pinta();
	/* (REMOTA-SEGURA) el cortafuegos le deja recibir a ella (por la tarea, no
	 * por el puerto) desde ahora y hasta que se cierre */
	sc(SC_ENTRAR_SSH, 4, 1, 0);
	l = h_escuchar(puerto);
	while (ES_ERROR(l) && !cerrar) {
		/* (aún sin red: se vuelve a probar) */
		u32 hasta = h_tics() + 2 * h_hz;
		while ((int)(hasta - h_tics()) > 0 && !remota_vigila())
			h_dormir(h_hz / 10);
		l = h_escuchar(puerto);
	}
	if (!cerrar) {
		apunta("ABIERTA la consola remota (puerto %u)%s%s; huella %s", puerto, con_adm ? " por " : "", con_adm ? adm.nombre : "", huella);
		nuevo_codigo(0);
	}
	while (!cerrar) {
		if (remota_vigila())
			break;
		c = h_aceptar(l, h_hz / 5, &ip, &pu);
		if (ES_ERROR(c)) {
			if (c != TIEMPO)
				h_dormir(h_hz / 5);
			continue;
		}
		h_ip_a_texto(ip, ip_txt);
		ip_ahora = ip;
		{
			/* (REMOTA-SEGURA) un origen con tres fallos, en su pausa: fuera
			 * sin ocupar la puerta (y se apunta una vez por pausa) */
			struct origen *o = origen_de(ip);
			o->visto = h_tics();
			if (origen_en_pausa(o)) {
				if (!o->avisado)
					apunta("conexión de %s rechazada: demasiados fallos desde ese origen (otra vez dentro de %u s)", ip_txt,
					       (o->pausa_hasta - h_tics()) / h_hz + 1);
				o->avisado = 1;
				h_cerrar_red(c);
				continue;
			}
		}
		if (en_pausa || !codigo[0]) {
			if (!pausa_avisada)
				apunta("conexión de %s rechazada: no hay código vigente (la pausa)", ip_txt);
			pausa_avisada = 1;
			h_cerrar_red(c);
			continue;
		}
		r = atiende(c, ip, pu);
		/* (REMOTA-SEGURA) haya entrado o no, que no quede nada de la visita */
		acaba_visita(echado ? "echada" : cerrar ? "se cierra" : "ha salido");
		echado = 0;
		if (r) {
			u32 s = (h_tics() - dentro_desde) / h_hz;
			apunta("SALE %s (%u min %u s dentro)", ip_txt, s / 60, s % 60);
			dentro = 0;
			echar = 0;
			if (!cerrar)
				nuevo_codigo("El código anterior ya se ha usado. Para la próxima conexión:");
		} else if (!codigo[0] && !en_pausa && !cerrar)
			nuevo_codigo(0);
		pinta();
	}
	h_cerrar_red(l);
	sc(SC_ENTRAR_SSH, 4, 0, 0);	/* (REMOTA-SEGURA) el cortafuegos, ya no */
	acaba_visita("se cierra");
	sin_codigo();
	r = 0;
	apunta("CERRADA la consola remota: ya no entra nadie");
	sc(SC_CERRAR_VENTANA, v, 0, 0);
	return r;
}
