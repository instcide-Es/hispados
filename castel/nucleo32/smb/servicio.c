/* servicio.c - SMB.BIN, el servicio de las unidades de red de Hispa-Pentium
 * (docs/PENTIUM.md, «Las unidades de red (SMB)»). Un programa del anillo 3
 * con su sello (SELLO_SMB): se apunta con la llamada 91, coge los pedidos
 * con la 92 y los contesta con la 93, como TLS.BIN. Habla SMB 2/3 (smb2.c)
 * con los servidores, por las conexiones TCP de RED.BIN (la llamada 90).
 *
 * Dos clases de pedidos:
 *  - los de los programas (la llamada 270; relleno[1] = 0): conectar una
 *    unidad (P_USAR), quitarla, la lista, buscar equipos en la red local
 *    (P_BUSCAR: mDNS, NetBIOS, WS-Discovery y, si se pide, un sondeo suave
 *    del puerto 445 en la propia red), los recursos de un equipo
 *    (P_RECURSOS), las conexiones recordadas...
 *  - los del núcleo (relleno[1] = 1; unired.cas): abrir, leer, escribir,
 *    listar... en una unidad de red. Solo el núcleo las puede dar.
 * El usuario de quien pide lo pone el núcleo (relleno[0]): cada unidad es
 * del usuario que la conecta.
 *
 * Las contraseñas: llegan en P_USAR o P_RECURSOS, se pasan enseguida a su
 * resumen NT (MD4, lo que pide NTLMv2: [MS-NLMP] 3.3.2) y se borran (el
 * núcleo borra además el hueco del pedido); nunca van al registro. Para
 * volver a entrar si se cae la conexión se guarda solo el resumen. Si se
 * pide «recordar», el resumen va cifrado (AES-GCM, con una llave al azar de
 * \HISPA\SMB\SMB.LLV) en \HISPA\SMB\U<usuario>.INI: secretos que solo lee
 * SMB.BIN (permisos.cas). Nunca se mandan credenciales a un equipo que no
 * se ha pedido: buscar en la red no conecta a nadie, y la lista de
 * recursos va sin usuario salvo que se dé uno.
 *
 * Escrito aquí a partir de las normas públicas (nada copiado ni traducido de
 * Samba, cifs de Linux, libsmb2, ReactOS, Wine ni otros): [MS-SMB2] (las
 * órdenes, a través de smb2.c), [MS-FSCC] 2.4 y 2.5 (FileDirectoryInformation,
 * FileBasicInformation, FileRenameInformation, FileDispositionInformation,
 * FileEndOfFileInformation, FileFsFullSizeInformation), [MS-DTYP] 2.3.3
 * (FILETIME), [MS-ERREF] 2.3 (los NTSTATUS), RFC 1002 (la pregunta de
 * NetBIOS por un nombre), RFC 6762 5.5 (las preguntas de mDNS de una vez) y
 * NIST SP 800-38D (AES-GCM, lo recordado).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../tls/tls.h"
#include "smb2.h"
#include "nombres.h"
#include "descubre.h"
#include "rpc.h"
#include "inner.h"

/* ---- las órdenes (las mismas de redes.cas, SMB_..., y de unired.cas, K_...) ---- */
#define P_USAR 1
#define P_QUITAR 2
#define P_LISTA 3
#define P_BUSCAR 4
#define P_RECURSOS 5
#define P_REGISTRO 6
#define P_RECONECTAR 7
#define P_OLVIDAR 8
#define P_RECORDADAS 9
#define K_ABRIR 0x101
#define K_LEER 0x102
#define K_ESCRIBIR 0x103
#define K_CERRAR 0x104
#define K_ENTRADA 0x105
#define K_CORTAR 0x106
#define K_CAMBIA 0x107
#define K_LIBRES 0x108

/* los errores de fat.cas (lo que entiende un programa) */
#define E_NO_HAY 0xFFFFFFFFu
#define E_SIN_DISCO 0xFFFFFFFEu
#define E_LLENO 0xFFFFFFFDu
#define E_MAL 0xFFFFFFFCu
#define E_DISCO_LLENO 0xFFFFFFF8u
#define E_YA_EXISTE 0xFFFFFFF7u
#define E_EN_USO 0xFFFFFFF6u
#define E_PROTEGIDO 0xFFFFFFF5u
#define E_NO_VACIA 0xFFFFFFF4u
#define E_NOMBRE_MALO 0xFFFFFFF3u
#define E_ES_CARPETA 0xFFFFFFF2u
#define E_NO_CARPETA 0xFFFFFFF1u
#define E_DENEGADO 0xFFFFFFF0u

#define RECHAZADA_RED 0xFFFFFFEAu	/* (redes.cas) nadie en ese puerto */
#define NO_RESUELVE_RED 0xFFFFFFE9u
#define INALCANZABLE_RED 0xFFFFFFE6u
#define SC_AZAR 210
#define SC_SMB 271
#define SC_CREAR_CARPETA 23
#define O_UDP 8
#define O_UDP_ENVIAR 9

#define MAX_MONTAJES 8
#define MAX_ABIERTOS 32
#define MAX_RUTA 260
/* «\\servidor:puerto\recurso»: 2 + 63 + 6 + 1 + 80 = 152 y su cero; con sitio */
#define MAX_RUTA_RED 160
#define N_CACHE 4
#define TAM_CACHE 65536
#define TAM_LISTA 8192

static u32 hz = 100;
/* (SMB.INI: lee_ajustes) */
static struct {
	int exigir_firma;
	u32 descubrir;
	u32 p_mdns, p_nbns, p_wsd;
} ajustes = { 0, 0, 5353, 137, 3702 };
static u8 pedido[64 + MAX_DATOS];
static u8 resp[MAX_DATOS];

/* ------------------------------------------------------------------ */
/*  El registro (sin contraseñas: nunca se le pasa una)                */
/* ------------------------------------------------------------------ */
/* (SM-15) Cada línea lleva delante dos letras con su dueño: el usuario del
 * pedido que se atendía al apuntarla (su número, 0 a 255, en hexadecimal), o
 * «--» si no se atendía ninguno (buscar en la red, el arranque). RED REGISTRO da a cada
 * usuario sus líneas y las de todos; al sistema (uid 0), todas: las rutas,
 * los equipos y las letras de un usuario no los ve otro.
 * Cuentas: una línea ocupa 2 + n + 2 con n <= sizeof l - 1 = 399 (vformatear,
 * tls/libc.c, da lo ESCRITO, nunca más de cabe - 1: no es vsnprintf); antes
 * de escribirla se hace sitio (se tira la mitad vieja, hasta un fin de
 * línea), así que registro_largo + 403 <= CABE_REG siempre. */
#define CABE_REG 6000
#define DE_TODOS 0xFFFFFFFFu
static u8 registro[CABE_REG];
static u32 registro_largo;
static u32 uid_atendido = DE_TODOS;		/* (el usuario del pedido que se atiende; DE_TODOS: ninguno) */

static void apunta(const char *f, ...)
{
	char l[400], s[410];	/* (vformatear da lo escrito, nunca más de sizeof l - 1) */
	__builtin_va_list va;
	int vformatear(char *, int, const char *, __builtin_va_list);
	u32 n, i;

	__builtin_va_start(va, f);
	n = (u32)vformatear(l, sizeof l, f, va);
	__builtin_va_end(va);
	if (n > sizeof l - 1)		/* (no pasa: por si vformatear cambiara) */
		n = sizeof l - 1;
	l[n] = 0;
	for (i = 0; i < n; i++)		/* (una línea es una línea: nada de saltos ni de control dentro) */
		if ((u8)l[i] < 0x20)
			l[i] = '?';
	if (registro_largo + n + 4 > CABE_REG) {
		u32 q = CABE_REG / 2;
		while (q < registro_largo && registro[q - 1] != '\n')
			q++;
		memmove(registro, registro + q, registro_largo - q);
		registro_largo -= q;
	}
	registro[registro_largo++] = uid_atendido == DE_TODOS ? '-' : (u8)"0123456789ABCDEF"[(uid_atendido >> 4) & 15];
	registro[registro_largo++] = uid_atendido == DE_TODOS ? '-' : (u8)"0123456789ABCDEF"[uid_atendido & 15];
	memcpy(registro + registro_largo, l, n);
	registro_largo += n;
	registro[registro_largo++] = '\r';
	registro[registro_largo++] = '\n';
	n = (u32)formatear(s, sizeof s, "smb: %s\r\n", l);
	sc(SC_SERIE, (u32)s, n, 0);
}

static u32 tics(void) { return sc(SC_TICS, 0, 0, 0); }

static void *mas_memoria(u32 n)
{
	u32 r = sc(SC_MAS_MEMORIA, (n + 15) & ~15u, 0, 0);
	return ES_ERROR(r) ? 0 : (void *)r;
}

/* ------------------------------------------------------------------ */
/*  El azar: el pozo del núcleo (la llamada 210) y el contador de      */
/*  ciclos, pasados por SHA-256                                        */
/* ------------------------------------------------------------------ */

static u32 tsc(void)
{
	u32 a, d;
	__asm__ __volatile__("rdtsc" : "=a"(a), "=d"(d));
	return a ^ d;
}

/* (SM-19) el pozo propio (cripto.c, pozo_saca): lo del núcleo, el contador
 * de ciclos y los tics, más todo lo removido antes (lo que manda cada
 * servidor, el número de cada conexión) y un contador que no vuelve atrás */
static struct pozo_smb pozo;

static void azar(u8 *d, u32 n)
{
	u8 k[32];

	memset(k, 0, sizeof k);
	sc(SC_AZAR, (u32)k, 32, 0);
	pozo_saca(&pozo, k, tsc(), tics(), d, n);
	borra(k, sizeof k);
}

static void remueve(const u8 *d, u32 n)
{
	u32 t[2];

	pozo_remueve(&pozo, d, n);
	t[0] = tsc(), t[1] = tics();		/* (y cuándo ha llegado) */
	pozo_remueve(&pozo, t, sizeof t);
}

/* ------------------------------------------------------------------ */
/*  La hora: FILETIME (UTC) y segundos desde 1980                      */
/* ------------------------------------------------------------------ */
/* n / d (64 entre 32, sin la biblioteca de gcc) */
static u64 divide(u64 n, u32 d, u32 *resto)
{
	u64 q = 0;
	u32 r = 0;
	int i;

	for (i = 63; i >= 0; i--) {
		u64 rr = ((u64)r << 1) | ((n >> i) & 1);
		if (rr >= d) {
			rr -= d;
			q |= (u64)1 << i;
		}
		r = (u32)rr;
	}
	if (resto)
		*resto = r;
	return q;
}

#define FT_1980 119600064000000000ull	/* el 1/1/1980 en FILETIME */

static u32 seg_1980(u64 ft)
{
	u64 s;

	if (ft < FT_1980)
		return 0;
	s = divide(ft - FT_1980, 10000000, 0);
	return s > 0xFFFFFFFEull ? 0xFFFFFFFE : (u32)s;
}

static int bisiesto(u32 a) { return (a % 4 == 0 && a % 100 != 0) || a % 400 == 0; }

/* la hora del reloj del PC (DATO_FECHA, como la FAT: la de aquí) en FILETIME.
 * Solo vale para la marca de NTLMv2 si el servidor no da la suya (casi
 * todos la dan: [MS-NLMP] 3.1.5.1.2, MsvAvTimestamp) */
static u64 hora_ft(void)
{
	u32 f = sc(SC_DATO, DATO_FECHA, 0, 0), a, m, d, dias = 0, s, i;
	static const u8 md[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

	a = 1980 + (f >> 25), m = (f >> 21) & 15, d = (f >> 16) & 31;
	if (m < 1 || m > 12 || d < 1)
		return FT_1980 + 26ull * 365 * 86400 * 10000000ull;
	for (i = 1980; i < a; i++)
		dias += bisiesto(i) ? 366 : 365;
	for (i = 1; i < m; i++)
		dias += md[i - 1] + (i == 2 && bisiesto(a));
	dias += d - 1;
	s = dias * 86400u + ((f >> 11) & 31) * 3600 + ((f >> 5) & 63) * 60 + (f & 31) * 2;
	return FT_1980 + (u64)s * 10000000ull;
}

/* ------------------------------------------------------------------ */
/*  RED.BIN (la llamada 90)                                            */
/* ------------------------------------------------------------------ */
static u32 red_cab[8];

static u32 red_pide(u32 orden, u32 a, u32 b, u32 c, const void *d, u32 largo, void *dest, u32 cabe)
{
	u32 *k = red_cab;

	k[0] = orden, k[1] = a, k[2] = b, k[3] = c;
	k[4] = k[5] = k[6] = 0;
	k[7] = largo;
	if (largo && dest && dest != d)
		memcpy(dest, d, largo);
	return sc(SC_RED, (u32)k, (u32)(dest ? dest : (void *)d), cabe);
}

static int de_red(u32 r)
{
	if (r == RECHAZADA_RED)
		return SMB_E_RECHAZADA;
	if (r == INALCANZABLE_RED || r == NO_RESUELVE_RED)
		return SMB_E_INALCANZABLE;
	if (r == TIEMPO)
		return SMB_E_TIEMPO;
	return SMB_E_RED;
}

/* un pedido que necesita la red puesta: si aún se está poniendo en marcha
 * (el enlace, el DHCP), se espera hasta 10 s (sin cable, 6) y se vuelve a
 * pedir, como Redes.pide_con_red */
static u32 con_red(u32 orden, u32 a, u32 b, u32 c, const void *d, u32 largo, void *dest, u32 cabe)
{
	u32 r = red_pide(orden, a, b, c, d, largo, dest, cabe), i;

	for (i = 0; (r == SIN_IP || r == SIN_CABLE) && i < 100; i++) {
		if (r == SIN_CABLE && i >= 60)
			break;
		sc(SC_DORMIR, hz / 10 + 1, 0, 0);
		r = red_pide(orden, a, b, c, d, largo, dest, cabe);
	}
	return r;
}

static int t_conectar(void *ctx, u32 ip, u32 puerto, u32 espera)
{
	u32 r = con_red(O_CONECTAR, ip, puerto, espera * hz / 1000 + 1, 0, 0, 0, 0);
	(void)ctx;
	if (ES_ERROR(r))
		return de_red(r);
	return (int)r;
}

static int t_enviar(void *ctx, int h, const u8 *d, u32 n)
{
	static u8 trozo[MAX_DATOS];
	int vueltas = 0;

	(void)ctx;
	while (n) {
		u32 k = n > MAX_DATOS ? MAX_DATOS : n, r;
		memcpy(trozo, d, k);
		r = red_pide(O_ENVIAR, (u32)h, 0, 0, trozo, k, 0, 0);
		if (ES_ERROR(r))
			return SMB_E_RED;
		if (r == 0 && ++vueltas > 200)
			return SMB_E_TIEMPO;
		if (r > k)
			return SMB_E_RED;
		d += r, n -= r;
	}
	return 0;
}

static int t_recibir(void *ctx, int h, u8 *d, u32 cabe, u32 espera)
{
	u32 r;

	(void)ctx;
	if (cabe > MAX_DATOS)
		cabe = MAX_DATOS;
	r = red_pide(O_RECIBIR, (u32)h, espera * hz / 1000 + 1, 0, 0, 0, d, cabe);
	if (r == TIEMPO)
		return SMB_E_TIEMPO;
	if (ES_ERROR(r))
		return SMB_E_RED;
	return (int)r;
}

static void t_cerrar(void *ctx, int h)
{
	(void)ctx;
	red_pide(O_CERRAR, (u32)h, 0, 0, 0, 0, 0, 0);
}

static const struct smb_transporte RT = { 0, t_conectar, t_enviar, t_recibir, t_cerrar, azar, hora_ft, remueve };

/* la IP de un texto «a.b.c.d» (0 si no lo es) */
static u32 ip_de_texto(const char *t)
{
	u32 ip = 0, v = 0, k = 0, cifras = 0;

	for (;; t++) {
		if (*t >= '0' && *t <= '9') {
			v = v * 10 + (u32)(*t - '0');
			if (v > 255 || ++cifras > 3)
				return 0;
		} else if (*t == '.' || *t == 0) {
			if (!cifras || k > 3)
				return 0;
			ip |= v << (8 * k++);
			v = cifras = 0;
			if (*t == 0)
				break;
		} else
			return 0;
	}
	return k == 4 ? ip : 0;
}

static struct entorno entorno;
static u32 mi_ip, mi_mascara;

static void mira_red(void)
{
	u32 info[32], i;

	for (i = 0; i < 100; i++) {
		memset(info, 0, sizeof info);
		if (ES_ERROR(red_pide(1, 0, 0, 0, 0, 0, info, sizeof info)) || info[3])
			break;
		sc(SC_DORMIR, hz / 10 + 1, 0, 0);		/* (sin IP aún: el DHCP) */
	}

	memset(info, 0, sizeof info);
	if (!ES_ERROR(red_pide(1, 0, 0, 0, 0, 0, info, sizeof info)))
		mi_ip = info[3], mi_mascara = info[4];
}

/* un nombre de equipo: «a.b.c.d»; lo visto en la red; DNS (RED.BIN); y
 * NetBIOS (la pregunta de difusión) */
static u32 resuelve(const char *nombre)
{
	u32 ip = ip_de_texto(nombre), r, k, h;
	int i;
	u8 q[64];

	if (ip)
		return ip;
	for (i = 0; i < entorno.n; i++)
		if (iguales_437(entorno.e[i].nombre, nombre))
			return entorno.e[i].ip;
	r = con_red(O_RESOLVER, 0, 0, 0, nombre, (u32)strlen(nombre) + 1, resp, 64);
	if (!ES_ERROR(r) && red_cab[1])
		return red_cab[1];
	/* NetBIOS */
	if (strlen(nombre) <= 15) {
		u16 id = (u16)tics();
		int n = nbns_busca(q, sizeof q, id, nombre);
		h = red_pide(O_UDP, 0, 0, 0, 0, 0, 0, 0);
		if (n > 0 && !ES_ERROR(h)) {
			mira_red();
			for (k = 0; k < 3; k++) {
				u32 dif = mi_ip ? (mi_ip | ~mi_mascara) : 0xFFFFFFFFu;
				red_pide(O_UDP_ENVIAR, h, ajustes.descubrir ? ajustes.descubrir : dif, ajustes.p_nbns, q, (u32)n, 0, 0);
				r = red_pide(O_RECIBIR, h, hz / 2, 0, 0, 0, resp, sizeof resp);
				if (!ES_ERROR(r) && r > 0 && nbns_busca_lee(resp, (int)r, id, &ip) == 0)
					break;
				ip = 0;
			}
			red_pide(O_CERRAR, h, 0, 0, 0, 0, 0, 0);
		}
	}
	return ip;
}

/* ------------------------------------------------------------------ */
/*  Los montajes (cada unidad de red conectada) y lo abierto           */
/* ------------------------------------------------------------------ */
struct montaje {
	int usado;
	u32 id;				/* su número (el del núcleo: unired.cas) */
	u32 uid;			/* de quién es */
	char letra;
	int recordar;
	u32 generacion;			/* sube cada vez que se vuelve a entrar (lo abierto antes, se vuelve a abrir) */
	int caida;			/* la conexión se ha cortado y no se ha podido volver */
	char ruta[MAX_RUTA_RED];	/* «\\servidor\recurso», como se escribió (entera: p_usar no admite una más larga) */
	struct smb_conex *c;
};

struct abierto {
	int usado;
	u32 num;
	struct montaje *m;
	u32 tarea;			/* la tarea que lo abrió (su aviso de que acaba lo cierra) */
	u32 generacion;
	u8 fid[16];
	int carpeta, escribe;
	u32 modo;
	u64 tam;
	char ruta[MAX_RUTA];		/* (para volver a abrirlo si se cae la conexión) */
	/* (carpetas) la lista: lo último que dio el servidor y por dónde va */
	u8 *lista;
	u32 lista_n, lista_p, indice;
	int lista_fin;
	int avisado;			/* (ya se ha apuntado que da nombres que no valen) */
	/* (archivos) qué trozo del caché lleva (-1: ninguno) */
	int cache;
};

static struct montaje montajes[MAX_MONTAJES];
static struct abierto abiertos[MAX_ABIERTOS];
static struct smb_conex *conexiones[MAX_MONTAJES];
static u32 sig_montaje = 1, sig_num = 1;
static u8 listas[MAX_ABIERTOS][TAM_LISTA];
static struct { u8 *d; u32 n; u64 pos; struct abierto *a; u32 uso; } cache[N_CACHE];
static u32 uso_cache;

static struct montaje *montaje_de(u32 id)
{
	int i;

	for (i = 0; i < MAX_MONTAJES; i++)
		if (montajes[i].usado && montajes[i].id == id)
			return &montajes[i];
	return 0;
}

static struct abierto *abierto_de(u32 num)
{
	int i;

	for (i = 0; i < MAX_ABIERTOS; i++)
		if (abiertos[i].usado && abiertos[i].num == num)
			return &abiertos[i];
	return 0;
}

static void suelta_cache(struct abierto *a)
{
	int i;

	for (i = 0; i < N_CACHE; i++)
		if (cache[i].a == a)
			cache[i].a = 0, cache[i].n = 0;
	a->cache = -1;
}

/* NTSTATUS (y los fallos de la red) -> los errores de fat.cas */
static u32 error_de(struct smb_conex *c, int r)
{
	if (r != SMB_E_ESTADO)
		return E_MAL;
	switch (c->estado) {
	case ST_NO_HAY: case ST_NO_ARCHIVO: case ST_SIN_CAMINO: case 0xC00000CFu:
		return E_NO_HAY;
	case ST_YA_ESTA:
		return E_YA_EXISTE;
	case ST_DENEGADO: case 0xC0000061u:
		return E_DENEGADO;
	case ST_COMPARTIDO: case ST_BORRANDO: case 0xC0000054u:
		return E_EN_USO;
	case ST_NO_BORRAR: case ST_PROTEGIDO:
		return E_PROTEGIDO;
	case ST_NO_VACIA:
		return E_NO_VACIA;
	case ST_NOMBRE: case 0xC000003Bu: case 0xC0000039u:
		return E_NOMBRE_MALO;
	case ST_ES_CARPETA:
		return E_ES_CARPETA;
	case ST_NO_CARPETA:
		return E_NO_CARPETA;
	case ST_LLENO: case ST_CUOTA:
		return E_DISCO_LLENO;
	}
	return E_MAL;
}

/* la conexión de un montaje se ha caído: se vuelve a entrar (una vez). Lo
 * abierto se volverá a abrir al usarlo (la generación) */
static int vuelve(struct montaje *m)
{
	int r;

	apunta("%s: la conexión se ha cortado; se vuelve a entrar", m->ruta);
	r = smb_entra(m->c);
	if (r) {
		apunta("%s: no se puede volver a entrar (%s)", m->ruta, m->c->texto);
		m->caida = 1;
		return r;
	}
	m->caida = 0;
	m->generacion++;
	return 0;
}

/* «\A\B.TXT» (en la 437) -> UTF-16 sin la barra del principio */
static int a_ruta(const char *r, u8 *u, int cabe)
{
	return ruta_utf16(r, u, cabe);
}

static void info_a(struct abierto *a, const struct smb_info *i)
{
	a->tam = i->tam;
	a->carpeta = (i->atributos & FA_CARPETA) != 0;
}

/* abre (CREATE) según el modo de fat.cas */
static int crea(struct smb_conex *c, const char *ruta, u32 modo, struct smb_info *inf, u8 fid[16])
{
	static u8 u[2 * MAX_RUTA + 4];
	u32 acc = ACC_LEER, disp = DISP_ABRIR, opc = 0;
	int n = a_ruta(ruta, u, sizeof u);

	if (n < 0)
		return SMB_E_PROTOCOLO;
	switch (modo) {
	case 1: acc = ACC_ESCRIBIR, disp = DISP_ABRIR, opc = OPC_NO_CARPETA; break;
	case 2: acc = ACC_ESCRIBIR, disp = DISP_SOBRESCRIBIR_O_CREAR, opc = OPC_NO_CARPETA; break;
	case 3: acc = ACC_ESCRIBIR, disp = DISP_ABRIR_O_CREAR, opc = OPC_NO_CARPETA; break;
	case 4: acc = ACC_ESCRIBIR, disp = DISP_CREAR, opc = OPC_NO_CARPETA; break;
	case 0x10: acc = ACC_BORRAR, disp = DISP_ABRIR, opc = OPC_NO_CARPETA; break;	/* (borrar un archivo) */
	case 0x11: acc = ACC_BORRAR, disp = DISP_ABRIR, opc = OPC_CARPETA; break;	/* (borrar una carpeta) */
	case 0x12: acc = 0x00110080u, disp = DISP_ABRIR, opc = 0; break;		/* (cambiar de nombre) */
	case 0x13: acc = ACC_ATRIBUTOS, disp = DISP_ABRIR, opc = 0; break;		/* (los atributos) */
	case 0x14: acc = ACC_LISTAR, disp = DISP_CREAR, opc = OPC_CARPETA; break;	/* (crear una carpeta) */
	case 0x15: acc = 0x80u, disp = DISP_ABRIR, opc = 0; break;			/* (solo mirar) */
	}
	return smb_crear(c, u, (u32)n, acc, disp, opc, inf, fid);
}

/* un nombre corto (con «~», de un programa de DOS) -> el largo, buscándolo
 * en su carpeta. 1 si se ha cambiado algo */
static int del_corto(struct smb_conex *c, char *ruta)
{
	static char nueva[MAX_RUTA], nom[300];
	static u8 buf[TAM_LISTA];
	u32 i = 0, k = 0, n;
	int cambiado = 0;

	nueva[0] = 0;
	while (ruta[i]) {
		u32 ini, fin;
		int tilde = 0;
		while (ruta[i] == '\\')
			i++;
		ini = i;
		while (ruta[i] && ruta[i] != '\\') {
			if (ruta[i] == '~')
				tilde = 1;
			i++;
		}
		fin = i;
		if (fin == ini)
			break;
		if (tilde) {
			u8 fid[16];
			int r, hallado = 0, vueltas = 0;
			char corto[16], este[16];
			if (fin - ini > 12)
				return 0;
			memcpy(este, ruta + ini, fin - ini);
			este[fin - ini] = 0;
			r = crea(c, nueva[0] ? nueva : "\\", 0, 0, fid);
			if (r)
				return 0;
			r = smb_listar(c, fid, 1, buf, sizeof buf, &n);
			while (r == 0 && !hallado) {
				u32 p = 0;
				for (;;) {
					u32 sig, ln;
					if (p + 64 > n)
						break;
					sig = buf[p] | buf[p + 1] << 8 | buf[p + 2] << 16 | (u32)buf[p + 3] << 24;
					ln = buf[p + 60] | buf[p + 61] << 8;
					if (ln > n - p - 64)
						break;
					utf16_a_437(buf + p + 64, (int)ln, nom, sizeof nom);
					hazcorto(nom, corto);
					/* (SM-9: un nombre que no vale no se pone en la ruta) */
					if (nombre_vale(buf + p + 64, ln) && iguales_437(corto, este) && strlen(nom) + k + 2 < MAX_RUTA) {
						hallado = 1;
						break;
					}
					if (!sig || sig < 64 || sig > n - p)
						break;
					p += sig;
				}
				/* (un tope: un servidor que no acaba nunca la lista, o que da
				 * listas sin ninguna entrada entera, no deja colgado el servicio,
				 * que es uno para todas las unidades. 4.096 listas de 8 K son
				 * más de 300.000 nombres) */
				if (!hallado && (++vueltas >= 4096 || n < 64)) {
					apunta("una carpeta que no acaba de listarse: se deja de buscar el nombre corto");
					break;
				}
				if (!hallado)
					r = smb_listar(c, fid, 0, buf, sizeof buf, &n);
			}
			smb_cerrar(c, fid, 0);
			if (!hallado)
				return 0;
			nueva[k++] = '\\';
			memcpy(nueva + k, nom, strlen(nom));
			k += (u32)strlen(nom);
			cambiado = 1;
		} else {
			if (k + 1 + (fin - ini) + 1 > MAX_RUTA)
				return 0;
			nueva[k++] = '\\';
			memcpy(nueva + k, ruta + ini, fin - ini);
			k += fin - ini;
		}
		nueva[k] = 0;
	}
	if (cambiado)
		memcpy(ruta, nueva, k + 1);
	return cambiado;
}

/* abre a (otra vez, si hace falta: tras volver a entrar) */
static int reabre(struct abierto *a)
{
	struct smb_info inf;
	u32 modo = a->modo;
	int r;

	if (a->generacion == a->m->generacion)
		return 0;
	if (modo == 2 || modo == 4)
		modo = 1;		/* (ya está creado: no se vacía otra vez) */
	r = crea(a->m->c, a->ruta, modo, &inf, a->fid);
	if (r)
		return r;
	a->generacion = a->m->generacion;
	a->lista_n = a->lista_p = 0;
	a->lista_fin = 0;
	a->indice = 0;
	suelta_cache(a);
	return 0;
}

/* lo de antes de cada orden de un archivo abierto: la conexión, viva */
static int listo(struct abierto *a)
{
	if (a->m->caida || !a->m->c->listo) {
		if (vuelve(a->m))
			return SMB_E_RED;
	}
	return reabre(a);
}

/* ------------------------------------------------------------------ */
/*  Las órdenes del núcleo                                             */
/* ------------------------------------------------------------------ */
static u32 k_abrir(struct pedido *p, u8 *d, u32 *c1, u32 *c2, u32 *c3, u32 *c4, u32 *c5)
{
	struct montaje *m = montaje_de(p->cab[1]);
	struct abierto *a = 0;
	struct smb_info inf;
	u8 fid[16];
	char ruta[MAX_RUTA];
	int i, r;

	if (!m)
		return E_SIN_DISCO;
	if (p->largo < 2 || p->largo > MAX_RUTA)
		return E_NOMBRE_MALO;
	memcpy(ruta, d, p->largo);
	ruta[p->largo - 1] = 0;
	for (i = 0; i < MAX_ABIERTOS; i++)
		if (!abiertos[i].usado) {
			a = &abiertos[i];
			break;
		}
	if (!a)
		return E_LLENO;
	if (m->caida || !m->c->listo)
		if (vuelve(m))
			return E_MAL;
	r = crea(m->c, ruta, p->cab[2], &inf, fid);
	if (r && smb_caida(m->c, r) && !vuelve(m))
		r = crea(m->c, ruta, p->cab[2], &inf, fid);
	if (r == SMB_E_ESTADO && (m->c->estado == ST_NO_HAY || m->c->estado == ST_SIN_CAMINO) && del_corto(m->c, ruta))
		r = crea(m->c, ruta, p->cab[2], &inf, fid);
	/* (una carpeta pedida para escribir: lo que diría la FAT) */
	if (r)
		return error_de(m->c, r);
	memset(a, 0, sizeof *a);
	a->usado = 1;
	a->num = sig_num++;
	if (!a->num)
		a->num = sig_num++;
	a->m = m;
	a->tarea = p->tarea;
	a->generacion = m->generacion;
	memcpy(a->fid, fid, 16);
	a->modo = p->cab[2];
	a->escribe = p->cab[2] != 0;
	memcpy(a->ruta, ruta, sizeof ruta);
	info_a(a, &inf);
	a->lista = listas[a - abiertos];
	a->cache = -1;
	*c1 = a->num;
	*c2 = (u32)a->tam;
	*c3 = (u32)(a->tam >> 32);
	*c4 = inf.atributos;
	*c5 = a->carpeta;
	return 0;
}

static u32 k_leer(struct pedido *p, u8 *d, u32 *n_d)
{
	struct abierto *a = abierto_de(p->cab[1]);
	u64 pos = p->cab[2] | (u64)p->cab[3] << 32;
	u32 n = p->cab[4], hechos = 0;
	int i, r, k;

	*n_d = 0;
	if (!a || a->carpeta)
		return E_MAL;
	if (n > MAX_DATOS)
		n = MAX_DATOS;
	if (n > p->cabe)
		n = p->cabe;
	while (hechos < n) {
		/* ¿en el caché? */
		k = a->cache;
		if (k >= 0 && cache[k].a == a && pos >= cache[k].pos && pos < cache[k].pos + cache[k].n) {
			u32 desde = (u32)(pos - cache[k].pos), cuantos = cache[k].n - desde;
			if (cuantos > n - hechos)
				cuantos = n - hechos;
			memcpy(d + hechos, cache[k].d + desde, cuantos);
			hechos += cuantos;
			pos += cuantos;
			cache[k].uso = ++uso_cache;
			continue;
		}
		if (k >= 0 && cache[k].a == a && cache[k].n < TAM_CACHE && pos == cache[k].pos + cache[k].n)
			break;		/* (lo leído acababa antes: el final del archivo) */
		/* un trozo del caché (el menos usado) y se lee de una vez */
		if (k < 0 || cache[k].a != a) {
			k = 0;
			for (i = 1; i < N_CACHE; i++)
				if (cache[i].uso < cache[k].uso)
					k = i;
			if (cache[k].a)
				cache[k].a->cache = -1;
			cache[k].a = a;
			a->cache = k;
		}
		cache[k].n = 0;
		cache[k].pos = pos;
		if ((r = listo(a)) != 0)
			return error_de(a->m->c, r);
		r = smb_leer(a->m->c, a->fid, pos, cache[k].d, TAM_CACHE);
		if (r < 0 && smb_caida(a->m->c, r) && !vuelve(a->m) && !reabre(a))
			r = smb_leer(a->m->c, a->fid, pos, cache[k].d, TAM_CACHE);
		if (r < 0) {
			if (hechos)
				break;
			return error_de(a->m->c, r);
		}
		cache[k].n = (u32)r;
		cache[k].uso = ++uso_cache;
		if (r == 0)
			break;
	}
	*n_d = hechos;
	return hechos;
}

static u32 k_escribir(struct pedido *p, const u8 *d, u32 *c1)
{
	struct abierto *a = abierto_de(p->cab[1]);
	u64 pos = p->cab[2] | (u64)p->cab[3] << 32;
	u32 n = p->largo, hechos = 0;
	int r;

	if (!a || a->carpeta || !a->escribe)
		return E_MAL;
	suelta_cache(a);
	if ((r = listo(a)) != 0)
		return error_de(a->m->c, r);
	while (hechos < n) {
		r = smb_escribir(a->m->c, a->fid, pos + hechos, d + hechos, n - hechos);
		if (r < 0 && smb_caida(a->m->c, r) && !vuelve(a->m) && !reabre(a))
			r = smb_escribir(a->m->c, a->fid, pos + hechos, d + hechos, n - hechos);
		if (r < 0) {
			if (hechos)
				break;
			return error_de(a->m->c, r);
		}
		if (r == 0)
			break;
		hechos += (u32)r;
	}
	if (pos + hechos > a->tam)
		a->tam = pos + hechos;
	*c1 = (u32)a->tam;
	return hechos;
}

static void cierra(struct abierto *a)
{
	if (!a->usado)
		return;
	suelta_cache(a);
	if (a->m && a->generacion == a->m->generacion && a->m->c && a->m->c->listo)
		smb_cerrar(a->m->c, a->fid, 0);
	a->usado = 0;
}

/* la entrada «cual» de la carpeta abierta: en d, la Entrada_red de unired.cas */
struct entrada_red {
	u32 atributos, tam_bajo, tam_alto, escrito, creado, leido;
	char nombre[256];
};

static u32 k_entrada(struct pedido *p, u8 *d, u32 *n_d)
{
	struct abierto *a = abierto_de(p->cab[1]);
	struct entrada_red *e = (struct entrada_red *)d;
	u32 cual = p->cab[2];
	int r, vueltas = 0;

	*n_d = 0;
	if (!a || !a->carpeta || p->cabe < sizeof *e)
		return E_MAL;
	if ((r = listo(a)) != 0)
		return error_de(a->m->c, r);
	if (cual < a->indice || (cual == 0 && (a->indice != 0 || a->lista_n))) {
		/* desde el principio */
		a->indice = 0;
		a->lista_n = a->lista_p = 0;
		a->lista_fin = 0;
		r = smb_listar(a->m->c, a->fid, 1, a->lista, TAM_LISTA, &a->lista_n);
		if (r < 0)
			return error_de(a->m->c, r);
		if (r == 1)
			a->lista_fin = 1;
	}
	while (vueltas++ < 100000) {
		u32 q, sig, ln, at;
		u8 *x;
		if (a->lista_p + 64 > a->lista_n) {
			if (a->lista_fin)
				return 0;
			a->lista_p = 0;
			r = smb_listar(a->m->c, a->fid, 0, a->lista, TAM_LISTA, &a->lista_n);
			if (r < 0)
				return error_de(a->m->c, r);
			if (r == 1) {
				a->lista_fin = 1;
				return 0;
			}
			continue;
		}
		/* una FILE_DIRECTORY_INFORMATION ([MS-FSCC] 2.4.10), mirada */
		q = a->lista_p;
		x = a->lista + q;
		sig = x[0] | x[1] << 8 | x[2] << 16 | (u32)x[3] << 24;
		ln = x[60] | x[61] << 8;
		if (ln > a->lista_n - q - 64 || (sig && (sig < 64 + ln || sig > a->lista_n - q || (sig & 7)))) {
			apunta("una lista de carpeta que no cuadra: se deja");
			a->lista_fin = 1;
			a->lista_n = 0;
			return E_MAL;
		}
		a->lista_p = sig ? q + sig : a->lista_n;
		/* «.» y «..» no se dan; y (SM-9) tampoco la entrada con un nombre
		 * que un disco no podría traer («..\\X», «A/B», «C:D», acabado en
		 * espacio...): se salta, y se apunta una vez por carpeta abierta */
		if ((ln == 2 && x[64] == '.' && x[65] == 0) || (ln == 4 && x[64] == '.' && x[65] == 0 && x[66] == '.' && x[67] == 0))
			continue;
		if (!nombre_vale(x + 64, ln)) {
			if (!a->avisado) {
				a->avisado = 1;
				apunta("%c: el servidor da nombres que no valen (con \\ / : * ? \" < > |, o acabados en espacio o punto): no se enseñan", a->m->letra);
			}
			continue;
		}
		if (a->indice++ < cual)
			continue;
		memset(e, 0, sizeof *e);
		at = x[56] | x[57] << 8 | x[58] << 16 | (u32)x[59] << 24;
		e->atributos = at & 0x37;
		{
			u64 tam = (u64)(x[40] | x[41] << 8 | x[42] << 16 | (u32)x[43] << 24) | (u64)(x[44] | x[45] << 8 | x[46] << 16 | (u32)x[47] << 24) << 32;
			u64 cr = (u64)(x[8] | x[9] << 8 | x[10] << 16 | (u32)x[11] << 24) | (u64)(x[12] | x[13] << 8 | x[14] << 16 | (u32)x[15] << 24) << 32;
			u64 ac = (u64)(x[16] | x[17] << 8 | x[18] << 16 | (u32)x[19] << 24) | (u64)(x[20] | x[21] << 8 | x[22] << 16 | (u32)x[23] << 24) << 32;
			u64 es = (u64)(x[24] | x[25] << 8 | x[26] << 16 | (u32)x[27] << 24) | (u64)(x[28] | x[29] << 8 | x[30] << 16 | (u32)x[31] << 24) << 32;
			if (at & FA_CARPETA)
				tam = 0;
			e->tam_bajo = (u32)tam;
			e->tam_alto = (u32)(tam >> 32);
			e->creado = seg_1980(cr);
			e->leido = seg_1980(ac);
			e->escrito = seg_1980(es);
		}
		utf16_a_437(x + 64, (int)ln, e->nombre, sizeof e->nombre);
		*n_d = sizeof *e;
		return 1;
	}
	return E_MAL;
}

static u32 k_cortar(struct pedido *p)
{
	struct abierto *a = abierto_de(p->cab[1]);
	u8 eof[8];
	int r;

	if (!a || a->carpeta || !a->escribe)
		return E_MAL;
	suelta_cache(a);
	if ((r = listo(a)) != 0)
		return error_de(a->m->c, r);
	memset(eof, 0, 8);
	eof[0] = (u8)p->cab[2], eof[1] = (u8)(p->cab[2] >> 8), eof[2] = (u8)(p->cab[2] >> 16), eof[3] = (u8)(p->cab[2] >> 24);
	r = smb_poner(a->m->c, a->fid, 20, eof, 8);		/* FileEndOfFileInformation */
	if (r)
		return error_de(a->m->c, r);
	a->tam = p->cab[2];
	return 0;
}

static u32 k_cambia(struct pedido *p, const u8 *d)
{
	struct montaje *m = montaje_de(p->cab[1]);
	u32 que = p->cab[2], nuevos = p->cab[3], l1, l2;
	char ruta[MAX_RUTA], ruta2[MAX_RUTA];
	struct smb_info inf;
	u8 fid[16], b[600];
	int r, vez;

	if (!m)
		return E_SIN_DISCO;
	/* «ruta\0ruta2\0», mirado */
	for (l1 = 0; l1 < p->largo && d[l1]; l1++) ;
	if (l1 == 0 || l1 >= p->largo || l1 >= MAX_RUTA)
		return E_NOMBRE_MALO;
	memcpy(ruta, d, l1 + 1);
	for (l2 = 0; l1 + 1 + l2 < p->largo && d[l1 + 1 + l2]; l2++) ;
	if (l2 >= MAX_RUTA)
		return E_NOMBRE_MALO;
	memcpy(ruta2, d + l1 + 1, l2);
	ruta2[l2] = 0;
	if (m->caida || !m->c->listo)
		if (vuelve(m))
			return E_MAL;
	for (vez = 0; vez < 2; vez++) {
		switch (que) {
		case 0:
		case 4:
			r = crea(m->c, ruta, que == 0 ? 0x10 : 0x11, 0, fid);
			if (!r) {
				u8 uno = 1;
				r = smb_poner(m->c, fid, 13, &uno, 1);	/* FileDispositionInformation */
				smb_cerrar(m->c, fid, 0);
			}
			break;
		case 1: {
			int n;
			if (!l2)
				return E_NOMBRE_MALO;
			r = crea(m->c, ruta, 0x12, 0, fid);
			if (r)
				break;
			n = a_ruta(ruta2, b + 20, sizeof b - 20);
			if (n < 0) {
				smb_cerrar(m->c, fid, 0);
				return E_NOMBRE_MALO;
			}
			memset(b, 0, 20);			/* FileRenameInformation: sin reemplazar */
			b[16] = (u8)n, b[17] = (u8)(n >> 8);
			r = smb_poner(m->c, fid, 10, b, 20 + (u32)n);
			smb_cerrar(m->c, fid, 0);
			break;
		}
		case 2:
			r = crea(m->c, ruta, nuevos == 0xFFFFFFFFu ? 0x15 : 0x13, &inf, fid);
			if (r)
				break;
			if (nuevos != 0xFFFFFFFFu) {
				u32 at = (nuevos & 0x27) | (inf.atributos & FA_CARPETA);
				if (!at)
					at = 0x80;		/* FILE_ATTRIBUTE_NORMAL: sin ninguno */
				memset(b, 0, 40);		/* FileBasicInformation: las fechas, sin tocar */
				b[32] = (u8)at, b[33] = (u8)(at >> 8);
				r = smb_poner(m->c, fid, 4, b, 40);
			}
			smb_cerrar(m->c, fid, 0);
			if (!r && nuevos == 0xFFFFFFFFu)
				return inf.atributos & 0x37;
			break;
		case 3:
			r = crea(m->c, ruta, 0x14, 0, fid);
			if (!r)
				smb_cerrar(m->c, fid, 0);
			break;
		default:
			return E_MAL;
		}
		if (r && smb_caida(m->c, r) && vez == 0 && !vuelve(m))
			continue;
		if (r == SMB_E_ESTADO && vez == 0 && (m->c->estado == ST_NO_HAY || m->c->estado == ST_SIN_CAMINO) && del_corto(m->c, ruta))
			continue;
		break;
	}
	return r ? error_de(m->c, r) : 0;
}

static u32 k_libres(struct pedido *p, u32 *total, u32 *libre)
{
	struct montaje *m = montaje_de(p->cab[1]);
	u8 fid[16], b[64];
	u32 n = 0;
	int r;

	if (!m)
		return E_SIN_DISCO;
	if (m->caida || !m->c->listo)
		if (vuelve(m))
			return E_MAL;
	r = crea(m->c, "\\", 0x15, 0, fid);
	if (r)
		return error_de(m->c, r);
	r = smb_info_fs(m->c, fid, 7, b, sizeof b, &n);		/* FileFsFullSizeInformation */
	smb_cerrar(m->c, fid, 0);
	if (r || n < 32)
		return E_MAL;
	{
		u64 tot = (u64)(b[0] | b[1] << 8 | b[2] << 16 | (u32)b[3] << 24) | (u64)(b[4] | b[5] << 8 | b[6] << 16 | (u32)b[7] << 24) << 32;
		u64 lib = (u64)(b[8] | b[9] << 8 | b[10] << 16 | (u32)b[11] << 24) | (u64)(b[12] | b[13] << 8 | b[14] << 16 | (u32)b[15] << 24) << 32;
		u32 spu = b[24] | b[25] << 8 | b[26] << 16 | (u32)b[27] << 24;
		u32 bps = b[28] | b[29] << 8 | b[30] << 16 | (u32)b[31] << 24;
		u64 por = (u64)spu * bps;
		if (por == 0 || por > 0x100000000ull)
			return E_MAL;
		/* en K, sin pasar de 32 bits */
		tot = (tot >> 10) * por + (((tot & 1023) * por) >> 10);
		lib = (lib >> 10) * por + (((lib & 1023) * por) >> 10);
		*total = tot > 0xFFFFFFFEull ? 0xFFFFFFFE : (u32)tot;
		*libre = lib > 0xFFFFFFFEull ? 0xFFFFFFFE : (u32)lib;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/*  Lo recordado: \HISPA\SMB\U<uid>.INI (y la llave, SMB.LLV)          */
/* ------------------------------------------------------------------ */
static char carpeta[16] = "?:\\HISPA\\SMB";

static char unidad_del_sistema(void)
{
	struct { u8 letra, clase, medio, solo; u32 total, libre, sistema; char nombre[41], etiqueta[12]; u8 quitable, relleno[2]; } i;
	u32 k;

	for (k = 0; k < 32; k++) {
		if (sc(SC_INFO_UNIDAD, k, (u32)&i, 0) != 1)
			break;
		if (i.sistema == 1 && i.letra)
			return (char)i.letra;
	}
	return 0;
}

static int lee_de(const char *nombre, void *d, u32 cabe)
{
	char r[48];
	u32 m, n;

	formatear(r, sizeof r, "%s\\%s", carpeta, nombre);
	m = sc(SC_ABRIR, (u32)r, 0, 0);
	if (ES_ERROR(m))
		return -1;
	n = sc(SC_LEER, m, (u32)d, cabe);
	sc(SC_CERRAR, m, 0, 0);
	return ES_ERROR(n) ? -1 : (int)n;
}

static int escribe_en(const char *nombre, const void *d, u32 n)
{
	char r[48];
	u32 m, k;

	sc(SC_CREAR_CARPETA, (u32)carpeta, 0, 0);
	formatear(r, sizeof r, "%s\\%s", carpeta, nombre);
	m = sc(SC_ABRIR, (u32)r, 2, 0);
	if (ES_ERROR(m))
		return -1;
	k = sc(SC_ESCRIBIR_ARCHIVO, m, (u32)d, n);
	sc(SC_CERRAR, m, 0, 0);
	return k == n ? 0 : -1;
}

static u8 llave[16];
static int hay_llave;

static int pon_llave(void)
{
	if (hay_llave)
		return 0;
	if (lee_de("SMB.LLV", llave, 16) == 16) {
		hay_llave = 1;
		return 0;
	}
	azar(llave, 16);
	if (escribe_en("SMB.LLV", llave, 16))
		return -1;
	hay_llave = 1;
	return 0;
}

static void hex(char *d, const u8 *b, u32 n)
{
	u32 i;
	for (i = 0; i < n; i++) {
		d[2 * i] = "0123456789ABCDEF"[b[i] >> 4];
		d[2 * i + 1] = "0123456789ABCDEF"[b[i] & 15];
	}
	d[2 * n] = 0;
}

static int de_hex(const char *t, u8 *b, u32 n)
{
	u32 i;
	for (i = 0; i < 2 * n; i++) {
		char c = t[i];
		u32 v;
		if (c >= '0' && c <= '9') v = (u32)(c - '0');
		else if (c >= 'A' && c <= 'F') v = (u32)(c - 'A' + 10);
		else return -1;
		if (i & 1) b[i / 2] |= (u8)v;
		else b[i / 2] = (u8)(v << 4);
	}
	return 0;
}

/* una línea: «Z|\\servidor\recurso|usuario|dominio|NONCE.CIFRADO.MARCA» */
#define CABE_REC 4096
static char rec[CABE_REC];

static int lee_recordadas(u32 uid)
{
	char n[16];
	int k;

	formatear(n, sizeof n, "U%u.INI", uid);
	k = lee_de(n, rec, CABE_REC - 1);
	if (k < 0)
		k = 0;
	rec[k] = 0;
	return k;
}

/* quita la línea de esa letra (y, con «linea», pone esa). -2: no cabe (el
 * fichero es de 4.095 octetos como mucho: unas diez unidades de las más
 * largas, más de cuarenta de las corrientes); no se toca lo guardado */
static int cambia_recordada(u32 uid, char letra, const char *linea)
{
	static char nuevo[CABE_REC];
	char n[16];
	u32 k = 0, i = 0;

	lee_recordadas(uid);
	while (rec[i]) {
		u32 j = i;
		while (rec[j] && rec[j] != '\n')
			j++;
		if (!(rec[i] == letra && rec[i + 1] == '|') && j > i) {
			if (k + (j - i) + 2 >= CABE_REC)
				return -2;
			memcpy(nuevo + k, rec + i, j - i);
			k += j - i;
			nuevo[k++] = '\n';
		}
		i = rec[j] ? j + 1 : j;
	}
	if (linea) {
		/* (SM-11) si no cabe, no se guarda a medias ni se corta: se dice */
		if (k + strlen(linea) + 2 >= CABE_REC)
			return -2;
		memcpy(nuevo + k, linea, strlen(linea));
		k += (u32)strlen(linea);
		nuevo[k++] = '\n';
	}
	formatear(n, sizeof n, "U%u.INI", uid);
	return escribe_en(n, nuevo, k);
}

static int recuerda(struct montaje *m)
{
	char linea[400], h[2 * (12 + 16 + 16) + 1];
	u8 caja[12 + 16 + 16];

	if (pon_llave())
		return -1;
	azar(caja, 12);
	memcpy(caja + 12, m->c->hash_nt, 16);
	gcm_cifra(llave, caja, (const u8 *)m->ruta, strlen(m->ruta), caja + 12, 16, caja + 28);
	hex(h, caja, sizeof caja);
	formatear(linea, sizeof linea, "%c|%s|%s|%s|%s", m->letra, m->ruta, m->c->usuario, m->c->dominio, m->c->anonimo ? "-" : h);
	borra(caja, sizeof caja);
	return cambia_recordada(m->uid, m->letra, linea);
}

/* ------------------------------------------------------------------ */
/*  Conectar una unidad                                                */
/* ------------------------------------------------------------------ */
/* «\\servidor[:puerto]\recurso» -> sus partes */
static int parte_ruta(const char *t, char *srv, u32 *puerto, char *recurso)
{
	u32 i = 0, k = 0;

	while (*t == ' ')
		t++;
	if (t[0] != '\\' || t[1] != '\\')
		return -1;
	t += 2;
	*puerto = 445;
	while (t[i] && t[i] != '\\' && t[i] != ':' && k < 63)
		srv[k++] = t[i++];
	srv[k] = 0;
	if (!k)
		return -1;
	if (t[i] == ':') {
		u32 v = 0;
		i++;
		while (t[i] >= '0' && t[i] <= '9')
			v = v * 10 + (u32)(t[i++] - '0');
		if (!v || v > 65535)
			return -1;
		*puerto = v;
	}
	if (t[i] != '\\')
		return -1;
	i++;
	k = 0;
	while (t[i] && t[i] != '\\' && k < 80)
		recurso[k++] = t[i++];
	recurso[k] = 0;
	while (t[i] == '\\')
		i++;
	if (!k || t[i])
		return -1;
	return 0;
}

static struct smb_conex *conex_libre(int i)
{
	if (!conexiones[i])
		conexiones[i] = mas_memoria(sizeof(struct smb_conex));
	return conexiones[i];
}

/* los campos «a\0b\0c\0...» de los octetos de un pedido */
static const char *campo(const u8 *d, u32 n, int cual)
{
	u32 i = 0;
	int k = 0;

	while (i < n) {
		u32 j = i;
		while (j < n && d[j])
			j++;
		if (j >= n)
			return 0;
		if (k++ == cual)
			return (const char *)d + i;
		i = j + 1;
	}
	return 0;
}

static u32 texto(u8 *d, u32 cabe, const char *t)
{
	u32 n = (u32)strlen(t);
	if (!cabe)		/* (quien pide no deja sitio para el texto: «cabe - 1» sería 4 GB) */
		return 0;
	if (n >= cabe)
		n = cabe - 1;
	memcpy(d, t, n);
	d[n] = 0;
	return n + 1;
}

/* la conexión: con el usuario (o sin él) y el resumen de la contraseña */
static int conecta(struct smb_conex *c, const char *ruta, const char *usuario, const char *dominio, const u8 hash[16])
{
	char srv[64], recurso[81];
	u32 puerto, ip;
	const char *barra;

	memset(c, 0, sizeof *c);
	if (parte_ruta(ruta, srv, &puerto, recurso))
		return -1;
	ip = resuelve(srv);
	formatear(c->servidor, sizeof c->servidor, "%s", srv);
	formatear(c->recurso, sizeof c->recurso, "%s", recurso);
	if (!ip) {
		formatear(c->texto, sizeof c->texto, "no se encuentra el equipo «%s»", srv);
		return SMB_E_INALCANZABLE;
	}
	c->ip = ip;
	c->puerto = puerto;
	/* «DOMINIO\usuario» */
	barra = usuario;
	while (*barra && *barra != '\\')
		barra++;
	/* (el usuario y el dominio, enteros o nada: recortados serían los de otro) */
	if (*barra ? ((u32)(barra - usuario) >= sizeof c->dominio || strlen(barra + 1) >= sizeof c->usuario)
		   : (strlen(usuario) >= sizeof c->usuario || (dominio && strlen(dominio) >= sizeof c->dominio))) {
		formatear(c->texto, sizeof c->texto, "el usuario o el dominio son demasiado largos (63 letras como mucho)");
		return SMB_E_NTLM;
	}
	if (*barra) {
		u32 l = (u32)(barra - usuario);
		memcpy(c->dominio, usuario, l);
		c->dominio[l] = 0;
		formatear(c->usuario, sizeof c->usuario, "%s", barra + 1);
	} else {
		formatear(c->usuario, sizeof c->usuario, "%s", usuario);
		formatear(c->dominio, sizeof c->dominio, "%s", dominio ? dominio : "");
	}
	formatear(c->estacion, sizeof c->estacion, "HISPA");
	c->anonimo = !c->usuario[0];
	memcpy(c->hash_nt, hash, 16);
	{
		/* (SM-19) cada conexión, su número y a quién va, al azar: ninguna
		 * empieza como otra aunque el núcleo diera lo mismo */
		static u32 conexiones_hechas;
		u32 t[3];
		t[0] = ++conexiones_hechas, t[1] = ip, t[2] = puerto;
		remueve((const u8 *)t, sizeof t);
	}
	smb_prepara(c, &RT);
	c->exigir_firma = ajustes.exigir_firma;
	return smb_entra(c);
}

static const char *dialecto_texto(u16 d)
{
	switch (d) {
	case 0x202: return "2.0.2";
	case 0x210: return "2.1";
	case 0x300: return "3.0";
	case 0x302: return "3.0.2";
	case 0x311: return "3.1.1";
	}
	return "?";
}

static u32 p_usar(struct pedido *p, u8 *d, u32 *n_d, u32 *c1)
{
	const char *ruta = campo(d, p->largo, 0), *usuario = campo(d, p->largo, 1), *dominio = campo(d, p->largo, 2), *clave = campo(d, p->largo, 3);
	struct montaje *m = 0;
	struct { u32 letra, montaje, uid, solo; char nombre[64], recurso[24]; } pon;
	u8 hash[16];
	int i, r;
	u32 letra;

	*n_d = 0;
	if (!ruta || !usuario || !clave) {
		*n_d = texto(resp, p->cabe, "el pedido no vale");
		return NO_VALE;
	}
	r = ntlm_hash_nt(clave, (u32)strlen(clave), hash);
	borra((void *)clave, (u32)strlen(clave));	/* (la contraseña, fuera: solo queda el resumen) */
	if (r) {
		*n_d = texto(resp, p->cabe, "la contraseña es demasiado larga (256 letras como mucho)");
		return NO_VALE;
	}
	for (i = 0; i < MAX_MONTAJES; i++)
		if (!montajes[i].usado) {
			m = &montajes[i];
			break;
		}
	if (!m) {
		borra(hash, 16);
		*n_d = texto(resp, p->cabe, "no caben más unidades de red");
		return E_LLENO;
	}
	/* (SM-11) en U<usuario>.INI los campos van separados por «|», uno por
	 * línea: ni «|» ni letras de control en la ruta, el usuario o el dominio */
	{
		const char *cs[3] = { ruta, usuario, dominio ? dominio : "" };
		int j;		/* (no «i»: es el sitio del montaje, y de su conexión, más abajo) */
		for (j = 0; j < 3; j++) {
			const u8 *q = (const u8 *)cs[j];
			for (; *q; q++)
				if (*q == '|' || *q < 0x20) {
					borra(hash, 16);
					*n_d = texto(resp, p->cabe, "la carpeta, el usuario o el dominio llevan signos que no valen (| o saltos de línea)");
					return NO_VALE;
				}
		}
	}
	/* (la ruta se guarda entera en el montaje y en lo recordado: no se recorta) */
	if (strlen(ruta) >= sizeof m->ruta) {
		borra(hash, 16);
		*n_d = texto(resp, p->cabe, "la ruta es demasiado larga: se escribe \\\\equipo\\recurso");
		return NO_VALE;
	}
	memset(m, 0, sizeof *m);
	m->c = conex_libre((int)(m - montajes));	/* (la conexión de ESE sitio: nunca la de otra unidad) */
	if (!m->c) {
		borra(hash, 16);
		*n_d = texto(resp, p->cabe, "no queda memoria");
		return SIN_MEMORIA;
	}
	r = conecta(m->c, ruta, (p->cab[2] & 2) ? "" : usuario, dominio, hash);
	borra(hash, 16);
	if (r) {
		apunta("%s: no se conecta (%s)", ruta, m->c->texto[0] ? m->c->texto : "la ruta no vale");
		*n_d = texto(resp, p->cabe, r == -1 ? "la ruta no vale: se escribe \\\\equipo\\recurso" : m->c->texto[0] ? m->c->texto : "no se ha podido conectar");
		borra(m->c->hash_nt, 16);
		return (u32)(r == -1 ? SMB_E_PROTOCOLO : r);
	}
	m->usado = 1;
	m->id = sig_montaje++;
	m->uid = p->relleno[0];
	formatear(m->ruta, sizeof m->ruta, "%s", ruta);
	memset(&pon, 0, sizeof pon);
	pon.letra = p->cab[1];
	pon.montaje = m->id;
	pon.uid = m->uid;
	formatear(pon.nombre, sizeof pon.nombre, "\\\\%s\\%s", m->c->servidor, m->c->recurso);
	formatear(pon.recurso, sizeof pon.recurso, "%s", m->c->recurso);
	letra = sc(SC_SMB, 0, (u32)&pon, 0);
	if (ES_ERROR(letra)) {
		smb_sale(m->c);
		borra(m->c->hash_nt, 16);
		m->usado = 0;
		*n_d = texto(resp, p->cabe, p->cab[1] ? "esa letra ya está cogida" : "no queda ninguna letra libre");
		return E_YA_EXISTE;
	}
	m->letra = (char)letra;
	apunta("%c: es %s (SMB %s%s%s%s)", m->letra, m->ruta, dialecto_texto(m->c->dialecto),
	       m->c->firmar ? ", firmado" : "", m->c->cifrar ? ", cifrado" : "", m->c->invitado ? ", como invitado" : "");
	if (p->cab[2] & 1) {
		r = recuerda(m);
		m->recordar = r == 0;
		if (r)
			apunta("%c: no se ha podido recordar%s", m->letra, r == -2 ? ": demasiadas unidades recordadas" : "");
	}
	*c1 = letra;
	{
		char t[330];
		formatear(t, sizeof t, "%c: es %s (SMB %s%s%s%s)%s", m->letra, m->ruta, dialecto_texto(m->c->dialecto),
			  m->c->firmar ? ", firmado" : "", m->c->cifrar ? ", cifrado" : "", m->c->invitado ? ", como invitado" : "",
			  !(p->cab[2] & 1) || r == 0 ? "" : r == -2 ? ". No se ha recordado: demasiadas unidades recordadas (RED OLVIDAR quita una)"
								   : ". No se ha podido recordar");
		*n_d = texto(resp, p->cabe, t);
	}
	return 0;
}

static void quita(struct montaje *m)
{
	int i;

	for (i = 0; i < MAX_ABIERTOS; i++)
		if (abiertos[i].usado && abiertos[i].m == m)
			cierra(&abiertos[i]);
	sc(SC_SMB, 1, (u32)(u8)m->letra, m->id);
	smb_sale(m->c);
	borra(m->c->hash_nt, 16);
	apunta("%c: desconectada (%s)", m->letra, m->ruta);
	m->usado = 0;
}

static struct montaje *de_letra(u32 uid, u32 letra)
{
	int i;

	if (letra >= 'a' && letra <= 'z')
		letra -= 32;
	for (i = 0; i < MAX_MONTAJES; i++)
		if (montajes[i].usado && (u32)(u8)montajes[i].letra == letra && (montajes[i].uid == uid || uid == 0))
			return &montajes[i];
	return 0;
}

/* las recordadas de un usuario: se conectan las que no lo estén */
static int reconecta(u32 uid)
{
	u32 i = 0;
	int hechas = 0;

	lee_recordadas(uid);
	while (rec[i]) {
		char linea[400], *cam[5];
		u32 j = i, k, nc = 0;
		while (rec[j] && rec[j] != '\n')
			j++;
		k = j - i < sizeof linea - 1 ? j - i : sizeof linea - 1;
		memcpy(linea, rec + i, k);
		linea[k] = 0;
		i = rec[j] ? j + 1 : j;
		cam[nc++] = linea;
		for (k = 0; linea[k] && nc < 5; k++)
			if (linea[k] == '|') {
				linea[k] = 0;
				cam[nc++] = linea + k + 1;
			}
		if (nc != 5 || !cam[0][0] || de_letra(uid, (u8)cam[0][0]))
			continue;
		{
			struct montaje *m = 0;
			struct { u32 letra, montaje, uid, solo; char nombre[64], recurso[24]; } pon;
			u8 hash[16], caja[44];
			int mi, r;
			memset(hash, 0, 16);
			if (cam[4][0] != '-') {
				if (pon_llave() || strlen(cam[4]) != 88 || de_hex(cam[4], caja, 44) ||
				    gcm_abre(llave, caja, (const u8 *)cam[1], (u32)strlen(cam[1]), caja + 12, 16, caja + 28)) {
					apunta("%c: lo recordado no se puede leer", cam[0][0]);
					continue;
				}
				memcpy(hash, caja + 12, 16);
				borra(caja, sizeof caja);
			}
			for (mi = 0; mi < MAX_MONTAJES; mi++)
				if (!montajes[mi].usado) {
					m = &montajes[mi];
					break;
				}
			if (!m || !conex_libre(mi))
				break;
			if (strlen(cam[1]) >= sizeof m->ruta)
				continue;
			memset(m, 0, sizeof *m);	/* (como en p_usar: nada del montaje que hubo antes en este sitio) */
			m->c = conex_libre(mi);
			r = conecta(m->c, cam[1], cam[4][0] == '-' ? "" : cam[2], cam[3], hash);
			borra(hash, 16);
			if (r) {
				apunta("%c: %s no se conecta (%s)", cam[0][0], cam[1], m->c->texto);
				borra(m->c->hash_nt, 16);
				continue;
			}
			m->usado = 1;
			m->id = sig_montaje++;
			m->uid = uid;
			m->recordar = 1;
			formatear(m->ruta, sizeof m->ruta, "%s", cam[1]);
			memset(&pon, 0, sizeof pon);
			pon.letra = (u8)cam[0][0];
			pon.montaje = m->id;
			pon.uid = uid;
			formatear(pon.nombre, sizeof pon.nombre, "\\\\%s\\%s", m->c->servidor, m->c->recurso);
			formatear(pon.recurso, sizeof pon.recurso, "%s", m->c->recurso);
			r = (int)sc(SC_SMB, 0, (u32)&pon, 0);
			if (ES_ERROR((u32)r)) {
				smb_sale(m->c);
				m->usado = 0;
				continue;
			}
			m->letra = (char)r;
			apunta("%c: vuelve a ser %s", m->letra, m->ruta);
			hechas++;
		}
	}
	return hechas;
}

/* ------------------------------------------------------------------ */
/*  Buscar en la red local                                             */
/* ------------------------------------------------------------------ */
/* SMB.INI (en la carpeta de SMB.BIN; de las pruebas, o de quien sepa):
 *   ExigirFirma=SI        firmar siempre, aunque el servidor no lo pida
 *   Descubrir=a.b.c.d     (las pruebas) las preguntas de buscar, a esa IP
 *                         (de una en una, unicast, como permite RFC 6762
 *                         5.5) y no a los grupos de multidifusión
 *   PuertoMDNS=, PuertoNBNS=, PuertoWSD=   (las pruebas) sus puertos */

static u32 numero(const char *t)
{
	u32 v = 0;
	while (*t >= '0' && *t <= '9' && v < 100000)
		v = v * 10 + (u32)(*t++ - '0');
	return v;
}

static void lee_ajustes(void)
{
	static char t[1024];
	int n = lee_de("SMB.INI", t, sizeof t - 1), i = 0;

	if (n <= 0)
		return;
	t[n] = 0;
	while (i < n) {
		char *l = t + i, *v;
		int j = i;
		while (j < n && t[j] != '\n' && t[j] != '\r')
			j++;
		t[j] = 0;
		i = j + 1;
		v = l;
		while (*v && *v != '=')
			v++;
		if (!*v)
			continue;
		*v++ = 0;
		if (iguales_437(l, "ExigirFirma"))
			ajustes.exigir_firma = (*v == 'S' || *v == 's' || *v == '1');
		else if (iguales_437(l, "Descubrir"))
			ajustes.descubrir = ip_de_texto(v);
		else if (iguales_437(l, "PuertoMDNS") && numero(v) && numero(v) < 65536)
			ajustes.p_mdns = numero(v);
		else if (iguales_437(l, "PuertoNBNS") && numero(v) && numero(v) < 65536)
			ajustes.p_nbns = numero(v);
		else if (iguales_437(l, "PuertoWSD") && numero(v) && numero(v) < 65536)
			ajustes.p_wsd = numero(v);
	}
	if (ajustes.descubrir)
		apunta("SMB.INI: buscar, solo preguntando a %u.%u.%u.%u (las pruebas)", ajustes.descubrir & 255, (ajustes.descubrir >> 8) & 255,
		       (ajustes.descubrir >> 16) & 255, ajustes.descubrir >> 24);
}

static struct {
	int activo;
	u32 sig;			/* la IP siguiente que se mira (el último octeto) */
	u32 base;
	u32 ultimo;			/* tic de la última */
} sondeo;

static void busca(u32 espera_ms)
{
	static u8 q[1200];
	u32 hm = red_pide(O_UDP, 0, 0, 0, 0, 0, 0, 0), hn = red_pide(O_UDP, 0, 0, 0, 0, 0, 0, 0), hw = red_pide(O_UDP, 0, 0, 0, 0, 0, 0, 0);
	u32 fin, r, dif;
	int n, i;
	char uuid[40];
	u8 u[16];

	mira_red();
	dif = mi_ip ? (mi_ip | ~mi_mascara) : 0xFFFFFFFFu;
	n = mdns_pregunta(q, sizeof q);
	if (!ES_ERROR(hm) && n > 0)
		red_pide(O_UDP_ENVIAR, hm, ajustes.descubrir ? ajustes.descubrir : 0xFB0000E0u, ajustes.p_mdns, q, (u32)n, 0, 0);
	n = nbns_pregunta(q, sizeof q, (u16)tics());
	if (!ES_ERROR(hn) && n > 0)
		red_pide(O_UDP_ENVIAR, hn, ajustes.descubrir ? ajustes.descubrir : dif, ajustes.p_nbns, q, (u32)n, 0, 0);
	azar(u, 16);
	u[6] = (u8)((u[6] & 0x0F) | 0x40), u[8] = (u8)((u[8] & 0x3F) | 0x80);
	formatear(uuid, sizeof uuid, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
		  u[0], u[1], u[2], u[3], u[4], u[5], u[6], u[7], u[8], u[9], u[10], u[11], u[12], u[13], u[14], u[15]);
	n = wsd_pregunta(q, sizeof q, uuid);
	if (!ES_ERROR(hw) && n > 0)
		red_pide(O_UDP_ENVIAR, hw, ajustes.descubrir ? ajustes.descubrir : 0xFAFFFFEFu, ajustes.p_wsd, q, (u32)n, 0, 0);
	if (espera_ms > 8000)
		espera_ms = 8000;
	fin = tics() + espera_ms * hz / 1000 + 1;
	while ((int)(tics() - fin) < 0) {
		int algo = 0;
		u32 hs[3] = { hm, hn, hw };
		for (i = 0; i < 3; i++) {
			if (ES_ERROR(hs[i]))
				continue;
			r = red_pide(O_RECIBIR, hs[i], 1, 0, 0, 0, resp, sizeof resp);
			if (ES_ERROR(r) || r == 0)
				continue;
			algo = 1;
			if (i == 0)
				mdns_lee(&entorno, red_cab[1], resp, (int)r);
			else if (i == 1)
				nbns_lee(&entorno, red_cab[1], resp, (int)r);
			else
				wsd_lee(&entorno, red_cab[1], resp, (int)r);
		}
		if (!algo)
			sc(SC_DORMIR, 1, 0, 0);
	}
	/* los que no tienen nombre: su nombre de NetBIOS (a cada uno) */
	for (i = 0; i < entorno.n && !ES_ERROR(hn); i++) {
		if (entorno.e[i].nombre[0])
			continue;
		n = nbns_pregunta(q, sizeof q, (u16)(tics() + i));
		red_pide(O_UDP_ENVIAR, hn, entorno.e[i].ip, ajustes.p_nbns, q, (u32)n, 0, 0);
		r = red_pide(O_RECIBIR, hn, hz / 4, 0, 0, 0, resp, sizeof resp);
		if (!ES_ERROR(r) && r > 0)
			nbns_lee(&entorno, red_cab[1], resp, (int)r);
	}
	if (!ES_ERROR(hm)) red_pide(O_CERRAR, hm, 0, 0, 0, 0, 0, 0);
	if (!ES_ERROR(hn)) red_pide(O_CERRAR, hn, 0, 0, 0, 0, 0, 0);
	if (!ES_ERROR(hw)) red_pide(O_CERRAR, hw, 0, 0, 0, 0, 0, 0);
	apunta("buscar: %d equipos", entorno.n);
}

/* un paso del sondeo suave: un equipo de la propia red (/24 como mucho),
 * el puerto 445, cada medio segundo como poco */
static void un_sondeo(void)
{
	u32 ip, r;

	if (!sondeo.activo || tics() - sondeo.ultimo < hz / 5)
		return;
	sondeo.ultimo = tics();
	if (sondeo.sig > 254) {
		sondeo.activo = 0;
		apunta("sondeo: hecho (%d equipos)", entorno.n);
		return;
	}
	ip = sondeo.base | (sondeo.sig << 24);
	sondeo.sig++;
	if (ip == mi_ip)
		return;
	r = red_pide(O_CONECTAR, ip, 445, hz / 3 + 1, 0, 0, 0, 0);
	if (!ES_ERROR(r)) {
		struct equipo *e = entorno_pon(&entorno, ip);
		red_pide(O_CERRAR, r, 0, 0, 0, 0, 0, 0);
		if (e)
			e->que |= EQ_SMB | EQ_SONDEO, e->puerto_smb = 445;
	}
}

static u32 p_buscar(struct pedido *p, u8 *d, u32 *n_d, u32 *c1)
{
	u32 k = 0;
	int i;

	busca(p->cab[2] ? p->cab[2] : 2500);
	if ((p->cab[1] & 1) && !sondeo.activo) {
		mira_red();
		if (mi_ip && mi_mascara) {
			/* solo la propia red, y como mucho una /24 (la de la IP) */
			sondeo.activo = 1;
			sondeo.base = mi_ip & 0x00FFFFFFu;
			sondeo.sig = 1;
			sondeo.ultimo = 0;
			apunta("sondeo: el puerto 445 de %u.%u.%u.1-254, despacio", mi_ip & 255, (mi_ip >> 8) & 255, (mi_ip >> 16) & 255);
		}
	}
	for (i = 0; i < entorno.n; i++) {
		struct equipo *e = &entorno.e[i];
		char l[200];
		int n = formatear(l, sizeof l, "%u.%u.%u.%u\t%s\t%s\t%u\t%u\n", e->ip & 255, (e->ip >> 8) & 255, (e->ip >> 16) & 255, e->ip >> 24,
				  e->nombre, e->grupo, e->que, e->puerto_smb ? e->puerto_smb : 445);
		if (k + (u32)n + 1 > p->cabe)
			break;
		memcpy(d + k, l, (u32)n);
		k += (u32)n;
	}
	*n_d = k;
	*c1 = sondeo.activo;
	return (u32)entorno.n;
}

static u32 p_recursos(struct pedido *p, u8 *d, u32 *n_d)
{
	const char *srv = campo(d, p->largo, 0), *usuario = campo(d, p->largo, 1), *dominio = campo(d, p->largo, 2), *clave = campo(d, p->largo, 3);
	static struct recurso rr[RPC_MAX];
	static struct smb_conex *c;
	char ruta[100];
	u8 hash[16];
	int r, i;
	u32 k = 0;

	*n_d = 0;
	if (!srv || !usuario || !clave)
		return NO_VALE;
	if (!c)
		c = mas_memoria(sizeof *c);
	if (!c)
		return SIN_MEMORIA;
	r = ntlm_hash_nt(clave, (u32)strlen(clave), hash);
	borra((void *)clave, (u32)strlen(clave));
	if (r) {
		*n_d = texto(resp, p->cabe, "la contraseña es demasiado larga (256 letras como mucho)");
		return NO_VALE;
	}
	while (*srv == '\\')
		srv++;
	formatear(ruta, sizeof ruta, "\\\\%s\\IPC$", srv);
	r = conecta(c, ruta, usuario, dominio, hash);
	borra(hash, 16);
	if (r) {
		*n_d = texto(resp, p->cabe, r == -1 ? "la ruta no vale" : c->texto);
		borra(c->hash_nt, 16);
		return (u32)(r == -1 ? SMB_E_PROTOCOLO : r);
	}
	r = rpc_recursos(c, rr, RPC_MAX);
	smb_sale(c);
	borra(c->hash_nt, 16);
	if (r < 0) {
		*n_d = texto(resp, p->cabe, "el equipo no da la lista de sus recursos: escriba el nombre del recurso a mano");
		return (u32)r;
	}
	for (i = 0; i < r; i++) {
		char l[200];
		static const char *tipos[4] = { "carpeta", "impresora", "aparato", "IPC" };
		int n = formatear(l, sizeof l, "%s\t%s%s\t%s\n", rr[i].nombre, tipos[rr[i].tipo & 3], (rr[i].tipo & 0x80000000u) ? " (especial)" : "", rr[i].comentario);
		if (k + (u32)n + 1 > p->cabe)
			break;
		memcpy(resp + k, l, (u32)n);
		k += (u32)n;
	}
	*n_d = k;
	return (u32)r;
}

/* ------------------------------------------------------------------ */
/*  Atender                                                            */
/* ------------------------------------------------------------------ */
static void contesta(u32 hueco, u32 serie, u32 r, u32 uno, u32 dos, u32 tres, u32 cuatro, u32 cinco, const void *d, u32 n)
{
	struct respuesta x;

	if (hueco == 0xFFFFFFFFu)
		return;
	memset(&x, 0, sizeof x);
	x.serie = serie;
	x.datos = (u32)d;
	x.cab[0] = r, x.cab[1] = uno, x.cab[2] = dos, x.cab[3] = tres, x.cab[4] = cuatro, x.cab[5] = cinco;
	x.cab[7] = n;
	sc(SC_CONTESTAR, hueco, (u32)&x, 0);
}

static void atiende(struct pedido *p, u8 *d)
{
	u32 r = NO_VALE, c1 = 0, c2 = 0, c3 = 0, c4 = 0, c5 = 0, n = 0, uid = p->relleno[0];
	int del_nucleo = p->relleno[1] == 1, i;

	uid_atendido = uid;		/* (SM-15: de quién es lo que se apunte mientras) */

	if (p->largo > MAX_DATOS)
		p->largo = MAX_DATOS;
	if (p->cabe > MAX_DATOS)
		p->cabe = MAX_DATOS;
	if (p->cab[0] == AVISO_ACABO) {
		/* ha acabado la tarea p->tarea: lo que tenía abierto, cerrado */
		for (i = 0; i < MAX_ABIERTOS; i++)
			if (abiertos[i].usado && abiertos[i].tarea == p->tarea)
				cierra(&abiertos[i]);
		uid_atendido = DE_TODOS;
		return;
	}
	if (p->cab[0] >= 0x100 && !del_nucleo) {
		/* las órdenes de los archivos, solo del núcleo */
		uid_atendido = DE_TODOS;
		contesta(p->hueco, p->serie, NO_VALE, 0, 0, 0, 0, 0, 0, 0);
		return;
	}
	switch (p->cab[0]) {
	case K_ABRIR:
		r = k_abrir(p, d, &c1, &c2, &c3, &c4, &c5);
		break;
	case K_LEER:
		r = k_leer(p, resp, &n);
		break;
	case K_ESCRIBIR:
		r = k_escribir(p, d, &c1);
		break;
	case K_CERRAR: {
		struct abierto *a = abierto_de(p->cab[1]);
		r = a ? 0 : E_MAL;
		if (a)
			cierra(a);
		break;
	}
	case K_ENTRADA:
		r = k_entrada(p, resp, &n);
		break;
	case K_CORTAR:
		r = k_cortar(p);
		break;
	case K_CAMBIA:
		r = k_cambia(p, d);
		break;
	case K_LIBRES:
		r = k_libres(p, &c1, &c2);
		break;
	case P_USAR:
		r = p_usar(p, d, &n, &c1);
		memset(d, 0, p->largo);			/* (lo que llegó, con la contraseña: fuera) */
		break;
	case P_QUITAR: {
		struct montaje *m = de_letra(uid, p->cab[1]);
		r = m ? 0 : E_NO_HAY;
		if (m)
			quita(m);
		break;
	}
	case P_LISTA:
		for (i = 0; i < MAX_MONTAJES; i++) {
			struct montaje *m = &montajes[i];
			char l[320];	/* (3 + 159 de la ruta + 64 del usuario + 21 + 10 y los tabuladores) */
			int k;
			if (!m->usado || (m->uid != uid && uid != 0))
				continue;
			k = formatear(l, sizeof l, "%c:\t%s\t%s\t%s\t%s\n", m->letra, m->ruta, m->c->anonimo ? "(invitado)" : m->c->usuario,
				      m->caida ? "sin conexión" : m->c->cifrar ? "conectada, cifrada" : m->c->firmar ? "conectada, firmada" : "conectada",
				      m->recordar ? "recordada" : "");
			if (n + (u32)k + 1 > p->cabe)
				break;
			memcpy(resp + n, l, (u32)k);
			n += (u32)k;
		}
		r = 0;
		break;
	case P_BUSCAR:
		r = p_buscar(p, resp, &n, &c1);
		break;
	case P_RECURSOS:
		r = p_recursos(p, d, &n);
		memset(d, 0, p->largo);
		break;
	case P_REGISTRO: {
		/* (SM-15) las líneas de quien pide y las de todos (al sistema,
		 * todas), sin las dos letras del dueño; si no caben, las últimas:
		 * primero se cuenta, luego se copia desde donde quepan */
		u32 q, total = 0, salta;
		int pasada;
		for (pasada = 0; pasada < 2; pasada++) {
			salta = total > p->cabe ? total - p->cabe : 0;
			total = 0;
			for (q = 0; q + 2 <= registro_largo;) {
				u32 e = q + 2, mio = uid == 0 || registro[q] == '-' ||
					(registro[q] == (u8)"0123456789ABCDEF"[(uid >> 4) & 15] && registro[q + 1] == (u8)"0123456789ABCDEF"[uid & 15]);
				while (e < registro_largo && registro[e] != '\n')
					e++;
				if (e < registro_largo)
					e++;		/* (con su fin de línea) */
				if (mio) {
					u32 k;
					for (k = q + 2; k < e; k++, total++)
						if (pasada && total >= salta && n < p->cabe)
							resp[n++] = registro[k];
				}
				q = e;
			}
		}
		r = n;
		break;
	}
	case P_RECONECTAR:
		r = (u32)reconecta(uid);
		break;
	case P_OLVIDAR: {
		char l = (char)p->cab[1];
		struct montaje *m;
		if (l >= 'a' && l <= 'z')
			l -= 32;
		r = cambia_recordada(uid, l, 0) ? E_MAL : 0;
		m = de_letra(uid, (u8)l);
		if (m)
			m->recordar = 0;
		break;
	}
	case P_RECORDADAS: {
		u32 j = 0;
		lee_recordadas(uid);
		/* sin la parte cifrada */
		while (rec[j] && n + 2 < p->cabe) {
			u32 e = j, barras = 0;
			while (rec[e] && rec[e] != '\n')
				e++;
			for (; j < e && n + 2 < p->cabe; j++) {
				if (rec[j] == '|' && ++barras == 4)
					break;
				resp[n++] = rec[j] == '|' ? '\t' : (u8)rec[j];
			}
			resp[n++] = '\n';
			j = rec[e] ? e + 1 : e;
		}
		r = 0;
		break;
	}
	}
	uid_atendido = DE_TODOS;
	contesta(p->hueco, p->serie, r, c1, c2, c3, c4, c5, resp, n);
}

int servicio_smb(void)
{
	struct pedido *p = (struct pedido *)pedido;
	int i;
	char u;

	sc(SC_CORTE, 1, 0, 0);
	if (sc(SC_APUNTARSE, 0, 0, 0) != 0)
		return 1;
	hz = sc(SC_DATO, DATO_HZ, 0, 0);
	if (!hz || ES_ERROR(hz))
		hz = 100;
	/* \HISPA\SMB de la unidad del sistema (o \SMB, sin \HISPA: arrancado
	 * de la memoria); sin unidad del sistema, «?:»: nada se guarda */
	u = unidad_del_sistema();
	{
		char r[12];
		u32 m;
		if (!u)
			u = '?';
		formatear(r, sizeof r, "%c:\\HISPA", u);
		formatear(carpeta, sizeof carpeta, "%c:\\SMB", u);
		m = sc(SC_ABRIR, (u32)r, 0, 0);
		if (!ES_ERROR(m)) {
			sc(SC_CERRAR, m, 0, 0);
			formatear(carpeta, sizeof carpeta, "%c:\\HISPA\\SMB", u);
		}
	}
	for (i = 0; i < N_CACHE; i++) {
		cache[i].d = mas_memoria(TAM_CACHE);
		if (!cache[i].d)
			return 2;
	}
	lee_ajustes();
	apunta("Hispa-Pentium: el servicio de las unidades de red (SMB.BIN: SMB 2.0.2 a 3.1.1, NTLMv2)");
	for (;;) {
		u32 espera = sondeo.activo ? 0 : hz;
		if (sc(SC_SIGUIENTE, (u32)p, espera, 0) == 1)
			atiende(p, pedido + 64);
		else
			un_sondeo();
	}
}
